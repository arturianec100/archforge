#!/usr/bin/env node
// usage: ./scripts/set-limit.mjs <soft|hard> <lines> [--dry-run]
// Sets the file-size limit of one kind everywhere it is written in the documents:
//   "N lines, hard" (tables) and "Hard limit: N lines" (headers) get the new number.
// Then reads the Files table of docs/README.md and reports every file over its limit.
// Lines such as "Max N lines" do not say which kind they mean: they are listed, not changed.
// Run with --dry-run first. Changes files in the working tree, does not commit.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

function fail(msg) {
    process.stderr.write(`set-limit: ${msg}\n`);
    process.exit(2);
}

const args = process.argv.slice(2);
const dryRun = args.includes('--dry-run');
const [kind, numText] = args.filter(a => a !== '--dry-run');
if (kind !== 'soft' && kind !== 'hard') fail('first argument must be soft or hard');
const limit = Number(numText);
if (!Number.isInteger(limit) || limit < 1) fail('second argument must be a positive whole number');
const Kind = kind[0].toUpperCase() + kind.slice(1);

function listMarkdown(dir) {
    if (!fs.existsSync(dir)) return [];
    const out = [];
    for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
        const p = path.join(dir, e.name);
        if (e.isDirectory()) out.push(...listMarkdown(p));
        else if (e.name.endsWith('.md')) out.push(p);
    }
    return out;
}

const files = [
    ...listMarkdown(path.join(ROOT, 'docs')),
    ...listMarkdown(path.join(ROOT, '.agents', 'skills')),
    path.join(ROOT, 'AGENTS.md'),
].filter(p => fs.existsSync(p));

// Explicit forms: the kind is named, so the number is certainly a limit.
const explicit = [
    [new RegExp(`\\d+ lines, ${kind}\\b`, 'g'), `${limit} lines, ${kind}`],
    [new RegExp(`${Kind} limit: \\d+ lines`, 'g'), `${Kind} limit: ${limit} lines`],
];

const contents = new Map(); // repo-relative path -> text after this run
const changed = [];
const check = [];
for (const file of files) {
    const rel = path.relative(ROOT, file).split(path.sep).join('/');
    const before = fs.readFileSync(file, 'utf8');
    let after = before;
    for (const [re, to] of explicit) after = after.replace(re, to);

    after.split('\n').forEach((line, i) => {
        if (/\b(soft|hard)\b/i.test(line)) return; // already names its kind
        if (/\b(max|limit)\b.*\b\d+ lines\b/i.test(line)) {
            check.push(`${rel}:${i + 1}  ${line.trim()}`);
        }
    });

    contents.set(rel, after);
    if (after !== before) {
        changed.push(rel);
        if (!dryRun) fs.writeFileSync(file, after, 'utf8');
    }
}

// Files over their limit, judged by the Files table of docs/README.md.
const readme = contents.get('docs/README.md');
if (readme === undefined) fail('docs/README.md not found');
const escape = s => s.replace(/[.*+?^${}()|[\]\\]/g, '\\$&');
const over = [];
for (const line of readme.split('\n')) {
    if (!line.startsWith('|')) continue;
    const cells = line.split('|').slice(1, -1).map(c => c.trim());
    if (cells.length < 2) continue;
    const m = /^(\d+) lines, (soft|hard)\b/.exec(cells[1]);
    if (!m) continue;
    for (const raw of cells[0].split(',')) {
        const pattern = raw.trim().replace(/`/g, '');
        if (!pattern.endsWith('.md')) continue;
        // "<name>" stands for one path segment, so "docs/modules/<name>.md" matches every module doc.
        const re = new RegExp('^' + pattern.split(/(<[^>]+>)/)
            .map(part => (part.startsWith('<') ? '[^/]+' : escape(part))).join('') + '$');
        for (const [rel, text] of contents) {
            if (!re.test(rel)) continue;
            const lines = text.split('\n').length - 1;
            if (lines > Number(m[1])) over.push(`over limit  ${rel}: ${lines} lines, limit ${m[1]} (${m[2]})`);
        }
    }
}

for (const rel of changed) console.log(`${dryRun ? 'would change' : 'changed    '}  ${rel}`);
for (const c of check) console.log(`check by hand  ${c}`);
for (const o of over) console.log(o);
console.log(`set-limit: ${kind} = ${limit}; ${changed.length} file(s) ${dryRun ? 'would change' : 'changed'}; ` +
    `${check.length} line(s) to check by hand; ${over.length} file(s) over limit`);
