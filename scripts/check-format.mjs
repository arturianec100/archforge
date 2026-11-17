#!/usr/bin/env node
// ---------------------------------------------------------------------------
// check-format.mjs: verify C++ formatting with clang-format WITHOUT modifying files.
//
// Usage:
//   scripts/check-format.mjs              check all C++ sources of the repo
//   scripts/check-format.mjs FILE...      check only the given files
//
// Environment:
//   CLANG_FORMAT         clang-format binary to use (default: clang-format)
//   AF_FORMAT_EXCLUDE    regular expression of repo-relative paths to skip
//                        (default: vendored and build directories)
//
// Exit codes:
//   0  all files are formatted
//   1  at least one file violates the style (clang-format diagnostics on stderr)
//   2  environment/usage error (no clang-format, no .clang-format, bad file)
//
// The script only reads files (clang-format --dry-run); to fix violations run
// `clang-format -i` yourself. Needs only Node and clang-format (>= 14).
// ---------------------------------------------------------------------------
import { spawnSync } from "node:child_process";
import { existsSync, readdirSync, statSync } from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const clangFormat = process.env.CLANG_FORMAT || "clang-format";
const excludeRe = new RegExp(
  process.env.AF_FORMAT_EXCLUDE || "^(thirdparty|third_party|build|cmake-build-[^/]*)/",
);
const sourceRe = /\.(c|cc|cpp|cxx|h|hh|hpp|hxx|inl|ipp)$/;
const config = path.join(root, ".clang-format");
const CHUNK = 200; // files per clang-format invocation (keeps the command line short)

function die(message) {
  console.error(`check-format: ${message}`);
  process.exit(2);
}

// Repo-relative (posix) paths of all candidate files: git index + untracked
// non-ignored files; plain directory walk when git is unavailable.
function listRepoFiles() {
  const git = spawnSync(
    "git",
    ["ls-files", "-z", "--cached", "--others", "--exclude-standard"],
    { cwd: root, encoding: "utf8", maxBuffer: 1 << 28 },
  );
  if (git.status === 0) return git.stdout.split("\0").filter(Boolean);

  const out = [];
  const walk = (dir) => {
    for (const entry of readdirSync(path.join(root, dir), { withFileTypes: true })) {
      if (entry.name === ".git" || entry.name === "node_modules") continue;
      const rel = dir ? `${dir}/${entry.name}` : entry.name;
      if (entry.isDirectory()) walk(rel);
      else if (entry.isFile()) out.push(rel);
    }
  };
  walk("");
  return out;
}

const version = spawnSync(clangFormat, ["--version"], { encoding: "utf8" });
if (version.error || version.status !== 0) {
  die(`'${clangFormat}' not found (install clang-format or set CLANG_FORMAT)`);
}
if (!existsSync(config)) die(`missing ${config}`);

let files;
const args = process.argv.slice(2);
if (args.length > 0) {
  files = args.map((f) => {
    const abs = path.resolve(f);
    if (!existsSync(abs) || !statSync(abs).isFile()) die(`no such file: ${f}`);
    return abs;
  });
} else {
  files = listRepoFiles()
    .filter((f) => sourceRe.test(f) && !excludeRe.test(f))
    .filter((f) => existsSync(path.join(root, f))) // tracked but deleted in the work tree
    .map((f) => path.join(root, f));
}

if (files.length === 0) {
  console.log("check-format: no C++ files to check");
  process.exit(0);
}

// --dry-run never writes; --Werror turns formatting violations into errors.
// Explicit config path, so files outside the repo use the same style.
let failed = false;
for (let i = 0; i < files.length; i += CHUNK) {
  const run = spawnSync(
    clangFormat,
    ["--dry-run", "--Werror", `--style=file:${config}`, "--", ...files.slice(i, i + CHUNK)],
    { stdio: "inherit" },
  );
  if (run.error) die(`failed to run '${clangFormat}': ${run.error.message}`);
  if (run.status !== 0) failed = true;
}

if (failed) {
  console.error(
    `check-format: FAILED, formatting violations found (fix with: ${clangFormat} -i <file>)`,
  );
  process.exit(1);
}
console.log(`check-format: OK (${files.length} files, ${version.stdout.trim().split("\n")[0]})`);
