#!/usr/bin/env node
// ---------------------------------------------------------------------------
// check-sanitizer-preset.mjs: verify that a sanitizer configure preset really
// turns on -fsanitize=address,undefined (S1-T03 test).
//
// Usage:  scripts/check-sanitizer-preset.mjs [PRESET...]
//         (default: gcc-asan-ubsan clang-asan-ubsan)
//
// For each preset: `cmake --preset <p>`, then checks that
//   - CMakeCache.txt has address+undefined in the compiler and linker flags;
//   - every entry of compile_commands.json (if produced) compiles with them.
// The build directory is taken from `binaryDir` of the preset (CMakePresets.json
// and CMakeUserPresets.json, following `inherits`), not hardcoded.
//
// Exit codes: 0 all checks passed, 1 a check failed, 2 configure/environment error.
// ---------------------------------------------------------------------------
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const requested = process.argv.slice(2);
const presets = requested.length > 0 ? requested : ["gcc-asan-ubsan", "clang-asan-ubsan"];

function die(message) {
  console.error(`check-sanitizer-preset: ${message}`);
  process.exit(2);
}

// --- presets ---------------------------------------------------------------
const configurePresets = new Map();
for (const file of ["CMakePresets.json", "CMakeUserPresets.json"]) {
  const p = path.join(root, file);
  if (!existsSync(p)) continue;
  for (const preset of JSON.parse(readFileSync(p, "utf8")).configurePresets ?? []) {
    configurePresets.set(preset.name, preset);
  }
}

// binaryDir of a preset or of the nearest ancestor that defines one
function findBinaryDir(name, seen = new Set()) {
  const preset = configurePresets.get(name);
  if (!preset || seen.has(name)) return undefined;
  seen.add(name);
  if (preset.binaryDir) return preset.binaryDir;
  for (const parent of [preset.inherits ?? []].flat()) {
    const found = findBinaryDir(parent, seen);
    if (found) return found;
  }
  return undefined;
}

function binaryDirOf(name) {
  const raw = findBinaryDir(name);
  if (!raw) die(`preset '${name}' not found or has no binaryDir`);
  return path.resolve(
    raw.replaceAll("${sourceDir}", root).replaceAll("${presetName}", name),
  );
}

// --- checks ----------------------------------------------------------------
// true if the flag string enables both address and undefined sanitizers
function hasSanitizers(flags) {
  const enabled = new Set();
  for (const m of flags.matchAll(/-fsanitize=(\S+)/g)) {
    for (const s of m[1].split(",")) enabled.add(s);
  }
  return enabled.has("address") && enabled.has("undefined");
}

function readCache(file) {
  const vars = new Map();
  for (const line of readFileSync(file, "utf8").split("\n")) {
    const m = /^([A-Za-z0-9_]+):[A-Z]+=(.*)$/.exec(line);
    if (m) vars.set(m[1], m[2]);
  }
  return vars;
}

let failed = false;
function check(ok, okMessage, failMessage) {
  if (ok) {
    console.log(`   ok   ${okMessage}`);
  } else {
    console.error(`   FAIL ${failMessage}`);
    failed = true;
  }
}

for (const preset of presets) {
  console.log(`== ${preset}`);
  const bindir = binaryDirOf(preset);

  const configure = spawnSync("cmake", ["--preset", preset], {
    cwd: root,
    stdio: ["ignore", "ignore", "inherit"],
  });
  if (configure.error) die(`cannot run cmake: ${configure.error.message}`);
  if (configure.status !== 0) die(`configure of '${preset}' failed`);

  const cachePath = path.join(bindir, "CMakeCache.txt");
  if (!existsSync(cachePath)) die(`no ${cachePath}`);
  const cache = readCache(cachePath);
  for (const variable of ["CMAKE_CXX_FLAGS", "CMAKE_EXE_LINKER_FLAGS"]) {
    check(
      hasSanitizers(cache.get(variable) ?? ""),
      `${variable} enables -fsanitize=address,undefined`,
      `${variable} does not enable -fsanitize=address,undefined`,
    );
  }

  const ccPath = path.join(bindir, "compile_commands.json");
  if (existsSync(ccPath)) {
    const entries = JSON.parse(readFileSync(ccPath, "utf8"));
    const missing = entries.filter(
      (e) => !hasSanitizers(e.command ?? (e.arguments ?? []).join(" ")),
    );
    check(
      entries.length > 0 && missing.length === 0,
      `compile_commands.json: all ${entries.length} commands use the sanitizers`,
      `compile_commands.json: ${missing.length} of ${entries.length} commands lack the sanitizers` +
        (missing[0] ? ` (e.g. ${missing[0].file})` : ""),
    );
  }
}

process.exit(failed ? 1 : 0);
