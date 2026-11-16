#!/usr/bin/env node
// Size report for wasm build outputs: raw and brotli (q11) sizes.
//
// Usage: scripts/size-report.mjs [--json] <file.wasm | file.js | file.html>...
// A .js/.html argument (the emcc loader) is mapped to the .wasm next to it.
// Report only: no budgets. Exit code is non-zero only for bad usage or a missing file.

import { readFileSync, existsSync } from "node:fs";
import { basename } from "node:path";
import { brotliCompressSync, constants } from "node:zlib";

const args = process.argv.slice(2);
const json = args.includes("--json");
const inputs = args.filter((a) => a !== "--json");

if (inputs.length === 0) {
  console.error("usage: size-report.mjs [--json] <file.wasm|.js|.html>...");
  process.exit(2);
}

// emcc loader -> the wasm module next to it
const toWasm = (p) => p.replace(/\.(js|mjs|html)$/, ".wasm");

const brotliSize = (data) =>
  brotliCompressSync(data, {
    params: {
      [constants.BROTLI_PARAM_QUALITY]: constants.BROTLI_MAX_QUALITY,
      [constants.BROTLI_PARAM_LGWIN]: constants.BROTLI_MAX_WINDOW_BITS,
      [constants.BROTLI_PARAM_SIZE_HINT]: data.length,
    },
  }).length;

const rows = [];
for (const input of inputs) {
  const path = toWasm(input);
  if (!existsSync(path)) {
    console.error(`size-report: ${path} not found (build the target first)`);
    process.exit(1);
  }
  const data = readFileSync(path);
  rows.push({ file: path, raw: data.length, brotli: brotliSize(data) });
}

const fmt = (n) =>
  `${String(n).padStart(9)} B  ${(n / 1024).toFixed(1).padStart(8)} KB`;

if (json) {
  console.log(JSON.stringify(rows, null, 2));
} else {
  const width = Math.max(4, ...rows.map((r) => basename(r.file).length));
  console.log(`${"file".padEnd(width)}  ${"raw".padStart(15)}      ${"brotli".padStart(15)}`);
  for (const r of rows) {
    console.log(`${basename(r.file).padEnd(width)}  ${fmt(r.raw)}  ${fmt(r.brotli)}`);
  }
}
