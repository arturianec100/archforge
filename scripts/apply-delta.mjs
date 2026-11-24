#!/usr/bin/env node
// usage: wl-paste | ./scripts/apply-delta.mjs     or: ./scripts/apply-delta.mjs patch.diff
// the token @@FENCE@@ in the input stands for three backticks (docs/lifecycle.md, section 5)
import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..');
process.chdir(ROOT);

const arg = process.argv[2];
let inputData = '';

if (arg) {
    inputData = fs.readFileSync(arg, 'utf8');
} else {
    inputData = fs.readFileSync(process.stdin.fd, 'utf8');
}

// Очистка от маркдаун-фенсов без конкатенации больших строк
const cleanedLines = inputData.split('\n').filter(line => !line.startsWith('```'));
let cleaned = cleanedLines.join('\n');
if (!cleaned.endsWith('\n')) cleaned += '\n';

const tmp = path.join(os.tmpdir(), `patch_${Math.random().toString(36).slice(2)}.diff`);
const fence = String.fromCharCode(96).repeat(3);
fs.writeFileSync(tmp, cleaned.replaceAll('@@FENCE@@', fence), 'utf8');

try {
    const opts = ['--recount', '--ignore-whitespace', '--whitespace=nowarn'];
    
    const checkRes = spawnSync('git', ['apply', ...opts, '--check', tmp], { stdio: 'inherit' });
    if (checkRes.status !== 0) {
        process.exit(checkRes.status);
    }

    const applyRes = spawnSync('git', ['apply', ...opts, tmp], { stdio: 'inherit' });
    if (applyRes.status !== 0) {
        process.exit(applyRes.status);
    }

    spawnSync('git', ['status', '--short'], { stdio: 'inherit' });
    process.stderr.write("Applied. No commit needed yet; read 'git diff' when all parts are applied.\n");
} finally {
    fs.rmSync(tmp, { force: true });
}
