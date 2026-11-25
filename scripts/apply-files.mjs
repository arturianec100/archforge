#!/usr/bin/env node
// usage: wl-paste | ./scripts/apply-files.mjs [--dry-run]
//        ./scripts/apply-files.mjs [--dry-run] delta.txt
// Saves whole files from a Delta (docs/lifecycle.md, section 5).
// Block: "=== FILE <path> ===" ... "=== END FILE ===". Text outside blocks is ignored.
// Token @@FENCE@@ stands for three backticks. Lines that start with three backticks are ignored.
// All blocks are parsed and checked before anything is written. Writes into .git/ are refused.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ROOT = path.resolve(__dirname, '..');
const FENCE = '`'.repeat(3);

function fail(msg) {
    process.stderr.write(`apply-files: ${msg}\n`);
    process.exit(1);
}

const argv = process.argv.slice(2);
const dryRun = argv.includes('--dry-run');
const fileArg = argv.find(a => a !== '--dry-run');
const input = fileArg ? fs.readFileSync(fileArg, 'utf8') : fs.readFileSync(0, 'utf8');

// 1. Parse
const blocks = [];
let current = null;
const lines = input.split(/\r?\n/);
for (let i = 0; i < lines.length; i++) {
    const raw = lines[i];
    if (raw.startsWith(FENCE)) continue;
    const line = raw.trim();

    const open = /^=== FILE (.+?) ===$/.exec(line);
    if (open) {
        if (current) fail(`line ${i + 1}: FILE ${current.path} is not closed before ${open[1]}`);
        current = { path: open[1].trim(), start: i + 1, body: [] };
        continue;
    }
    if (line === '=== END FILE ===') {
        if (!current) fail(`line ${i + 1}: END FILE without FILE`);
        blocks.push(current);
        current = null;
        continue;
    }
    if (current) current.body.push(raw.replaceAll('@@FENCE@@', FENCE));
}
if (current) fail(`FILE ${current.path} (line ${current.start}) is not closed`);
if (blocks.length === 0) fail('no FILE blocks found');

// 2. Check everything before writing anything
const seen = new Set();
const plan = [];
for (const b of blocks) {
    const rel = path.posix.normalize(b.path.replace(/\\/g, '/'));
    if (!rel || rel === '.' || path.posix.isAbsolute(rel) || rel === '..' || rel.startsWith('../')) {
        fail(`line ${b.start}: bad path "${b.path}" (must be relative, inside the repository)`);
    }
    if (rel.split('/').includes('.git')) {
        fail(`line ${b.start}: writing into .git is refused: ${rel}`);
    }
    if (seen.has(rel)) fail(`line ${b.start}: path given twice in one Delta: ${rel}`);
    seen.add(rel);

    const abs = path.join(ROOT, rel);
    if (!abs.startsWith(ROOT + path.sep)) fail(`line ${b.start}: path leaves the repository: ${rel}`);
    const exists = fs.existsSync(abs);
    if (exists && fs.statSync(abs).isDirectory()) fail(`line ${b.start}: ${rel} is a directory`);

    const content = b.body.length > 0 ? b.body.join('\n') + '\n' : '';
    const unchanged = exists && fs.readFileSync(abs, 'utf8') === content;
    plan.push({
        rel,
        abs,
        content,
        lines: content.split('\n').length - 1,
        status: !exists ? 'new' : unchanged ? 'unchanged' : 'overwrite',
    });
}

// 3. Report, then write (unless --dry-run)
for (const p of plan) {
    const verb = dryRun ? 'would write' : 'write';
    process.stdout.write(`${verb.padEnd(12)} ${p.rel} (${p.lines} lines, ${p.status})\n`);
}
if (dryRun) {
    process.stdout.write(`dry run: ${plan.length} file(s), nothing written\n`);
    process.exit(0);
}

const written = [];
for (const p of plan) {
    try {
        fs.mkdirSync(path.dirname(p.abs), { recursive: true });
        fs.writeFileSync(p.abs, p.content, 'utf8');
        written.push(p.rel);
    } catch (e) {
        fail(`failed on ${p.rel}: ${e.message}. Written before it: ${written.join(', ') || 'none'}. Nothing is rolled back; git diff shows the state.`);
    }
}

process.stdout.write(`done: ${written.length} file(s) written\n`);
