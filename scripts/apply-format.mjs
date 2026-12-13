#!/usr/bin/env node
// ---------------------------------------------------------------------------
// apply-format.mjs: format C++ sources in place with clang-format.
//
// Usage:
//   scripts/apply-format.mjs              format all C++ sources of the repo
//   scripts/apply-format.mjs FILE...      format only the given files
//
// Selects the same files as check-format.mjs. If one changes, change the other.
//
// Environment:
//   CLANG_FORMAT         clang-format binary to use (default: clang-format)
//   AF_FORMAT_EXCLUDE    regular expression of repo-relative paths to skip
//                        (default: vendored and build directories)
//
// Exit codes:
//   0  done (changed files are listed on stdout)
//   1  clang-format failed on at least one file
//   2  environment/usage error (no clang-format, no .clang-format, bad file)
//
// Changes files in the working tree only; it does not commit.
// Review the result with `git diff`. Needs only Node and clang-format (>= 14).
// ---------------------------------------------------------------------------
import { spawnSync } from "node:child_process";
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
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
  console.error(`apply-format: ${message}`);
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
  console.log("apply-format: no C++ files to format");
  process.exit(0);
}

// Remember the content before formatting, to list only the files that changed.
const before = new Map(files.map((f) => [f, readFileSync(f, "utf8")]));

// -i formats in place. Explicit config path, so files outside the repo use the same style.
let failed = false;
for (let i = 0; i < files.length; i += CHUNK) {
  const run = spawnSync(
    clangFormat,
    ["-i", `--style=file:${config}`, "--", ...files.slice(i, i + CHUNK)],
    { stdio: "inherit" },
  );
  if (run.error) die(`failed to run '${clangFormat}': ${run.error.message}`);
  if (run.status !== 0) failed = true;
}

const changed = files.filter((f) => readFileSync(f, "utf8") !== before.get(f));
for (const f of changed) console.log(`changed  ${path.relative(root, f)}`);
console.log(`apply-format: ${changed.length} of ${files.length} files changed`);

if (failed) {
  console.error("apply-format: FAILED on at least one file (see clang-format output above)");
  process.exit(1);
}
