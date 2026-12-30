#!/usr/bin/env node
// usage: wl-paste | ./scripts/apply-edits.mjs [--dry-run]
//        ./scripts/apply-edits.mjs [--dry-run] delta.txt
// Applies an edit Delta (format: docs/delta-edit.md). All blocks of all files are checked in
// memory first. If any block fails, nothing is written and every error is printed at once.
// Exit: 0 saved (or checked with --dry-run), 1 refused.
// Content tokens (docs/lifecycle.md, section 5) are restored here.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const FENCE = '`'.repeat(3);
const TOK_FENCE = ['@@', 'FENCE', '@@'].join('');
const TOK_ARROW = ['@@', 'ARROW', '@@'].join('');
const SIMILAR = 0.6; // hints: windows at or above this similarity
const MAX_HINTS = 3; // hints per failed anchor

function fail(msg) {
    process.stderr.write(`apply-edits: ${msg}\n`);
    process.exit(1);
}

// ---- parse ----------------------------------------------------------------

function parse(text, errors) {
    const sections = [];
    let section = null; // { path, line, blocks }
    let block = null; // { op, line, anchor, news, hasNew }

    const lines = text.split(/\r?\n/);
    for (let i = 0; i < lines.length; i++) {
        const n = i + 1;
        const raw = lines[i];
        if (raw.startsWith(FENCE)) continue;
        const t = raw.trim();

        const open = /^=== EDIT (.+?) ===$/.exec(t);
        if (open) {
            if (block) errors.push(`line ${n}: ${block.op} block from line ${block.line} is not closed`);
            if (section) errors.push(`line ${n}: EDIT ${section.path} is not closed`);
            section = { path: open[1].trim(), line: n, blocks: [] };
            sections.push(section);
            block = null;
            continue;
        }
        if (t === '=== END EDIT ===') {
            if (block) errors.push(`line ${n}: ${block.op} block from line ${block.line} is not closed`);
            if (!section) errors.push(`line ${n}: END EDIT without EDIT`);
            section = null;
            block = null;
            continue;
        }
        if (/^=== FILE /.test(t)) {
            errors.push(`line ${n}: FILE block in an edit Delta (new or rewritten files go to apply-files.mjs)`);
            continue;
        }
        if (t.startsWith('>>>')) {
            const m = /^>>> (OLD|AFTER|BEFORE|NEW|END)$/.exec(t);
            if (!m) {
                errors.push(`line ${n}: unknown marker: ${t}`);
                continue;
            }
            const kw = m[1];
            if (!section) {
                errors.push(`line ${n}: ${kw} outside an EDIT section`);
                continue;
            }
            if (kw === 'NEW') {
                if (!block) errors.push(`line ${n}: NEW without OLD, AFTER or BEFORE`);
                else if (block.hasNew) errors.push(`line ${n}: second NEW in the block from line ${block.line}`);
                else block.hasNew = true;
                continue;
            }
            if (kw === 'END') {
                if (!block) {
                    errors.push(`line ${n}: END without a block`);
                    continue;
                }
                checkBlock(block, n, errors);
                section.blocks.push(block);
                block = null;
                continue;
            }
            if (block) errors.push(`line ${n}: ${kw} while the block from line ${block.line} is open`);
            block = { op: kw, line: n, anchor: [], news: [], hasNew: false };
            continue;
        }
        if (!section) continue; // text outside EDIT sections is ignored, as in apply-files.mjs
        if (!block) {
            if (t !== '') errors.push(`line ${n}: text outside a block: ${t.slice(0, 60)}`);
            continue;
        }
        const line = raw.replaceAll(TOK_FENCE, FENCE).replaceAll(TOK_ARROW, '>>>');
        (block.hasNew ? block.news : block.anchor).push(line);
    }
    if (block) errors.push(`line ${block.line}: ${block.op} block is not closed`);
    if (section) errors.push(`EDIT ${section.path} (line ${section.line}) is not closed`);
    return sections;
}

function checkBlock(b, n, errors) {
    if (!b.hasNew) errors.push(`line ${n}: ${b.op} block from line ${b.line} has no NEW`);
    if (b.anchor.length === 0) errors.push(`line ${b.line}: ${b.op} has no lines`);
    if (b.op !== 'OLD' && b.news.length === 0) errors.push(`line ${b.line}: ${b.op} with an empty NEW inserts nothing`);
    if (b.op === 'OLD' && b.news.length > 0 && same(b.anchor, b.news)) errors.push(`line ${b.line}: NEW is identical to OLD`);
}

function same(a, b) {
    return a.length === b.length && a.every((x, i) => x === b[i]);
}

// ---- match and hints --------------------------------------------------------

function toLines(text) {
    if (text === '') return [];
    const parts = text.split('\n');
    if (parts[parts.length - 1] === '') parts.pop();
    return parts;
}

function findAll(lines, pat) {
    const hits = [];
    for (let i = 0; i + pat.length <= lines.length; i++) {
        if (pat.every((p, j) => lines[i + j] === p)) hits.push(i);
    }
    return hits;
}

function levenshtein(a, b) {
    let prev = Array.from({ length: b.length + 1 }, (_, j) => j);
    for (let i = 1; i <= a.length; i++) {
        const cur = [i];
        for (let j = 1; j <= b.length; j++) {
            cur[j] = Math.min(prev[j] + 1, cur[j - 1] + 1, prev[j - 1] + (a[i - 1] === b[j - 1] ? 0 : 1));
        }
        prev = cur;
    }
    return prev[b.length];
}

function similarity(a, b) {
    const x = a.trim();
    const y = b.trim();
    const max = Math.max(x.length, y.length);
    return max === 0 ? 1 : 1 - levenshtein(x, y) / max;
}

// Up to MAX_HINTS windows of the file whose lines look like the anchor, best first.
// Shown only in error messages; never applied.
function hints(lines, pat) {
    const n = pat.length;
    const scored = [];
    for (let i = 0; i + n <= lines.length; i++) {
        let sum = 0;
        for (let j = 0; j < n; j++) sum += similarity(lines[i + j], pat[j]);
        if (sum / n >= SIMILAR) scored.push({ at: i, score: sum / n });
    }
    scored.sort((a, b) => b.score - a.score || a.at - b.at);
    const picked = [];
    for (const c of scored) {
        if (picked.length === MAX_HINTS) break;
        if (picked.some(p => Math.abs(p.at - c.at) < n)) continue; // overlaps a better hint
        picked.push(c);
    }
    if (picked.length === 0) return `    no lines similar to the anchor (threshold ${SIMILAR})`;
    return picked
        .map(c => `    file line ${c.at + 1}, similarity ${c.score.toFixed(2)}:\n` +
            lines.slice(c.at, c.at + n).map(l => `      | ${l}`).join('\n'))
        .join('\n');
}

// ---- apply, in memory -------------------------------------------------------

function applySection(sec, errors, plan, seen) {
    const where = `EDIT ${sec.path} (line ${sec.line})`;
    const rel = path.posix.normalize(sec.path.replace(/\\/g, '/'));
    if (!rel || rel === '.' || path.posix.isAbsolute(rel) || rel === '..' || rel.startsWith('../')) {
        errors.push(`${where}: bad path (must be relative, inside the repository)`);
        return;
    }
    if (rel.split('/').includes('.git')) {
        errors.push(`${where}: writing into .git is refused`);
        return;
    }
    if (seen.has(rel)) {
        errors.push(`${where}: ${rel} is given twice in one Delta`);
        return;
    }
    seen.add(rel);

    const abs = path.join(ROOT, rel);
    if (!abs.startsWith(ROOT + path.sep)) {
        errors.push(`${where}: path leaves the repository`);
        return;
    }
    if (!fs.existsSync(abs) || !fs.statSync(abs).isFile()) {
        errors.push(`${where}: ${rel} is not an existing file (new files go to apply-files.mjs)`);
        return;
    }
    const text = fs.readFileSync(abs, 'utf8');
    if (text.includes('\r')) {
        errors.push(`${where}: ${rel} has CR characters (CRLF line endings); edit refused`);
        return;
    }

    const lines = toLines(text);
    sec.blocks.forEach((b, k) => {
        const tag = `${rel} block ${k + 1} (${b.op}, delta line ${b.line})`;
        const hits = findAll(lines, b.anchor);
        if (hits.length === 0) {
            errors.push(`${tag}: anchor not found. Similar lines in the file:\n${hints(lines, b.anchor)}`);
            return;
        }
        if (hits.length > 1) {
            errors.push(`${tag}: anchor matches ${hits.length} times (file lines ${hits.map(h => h + 1).join(', ')}); add context lines to make it unique`);
            return;
        }
        const at = hits[0];
        const size = b.anchor.length;
        if (b.op === 'OLD') lines.splice(at, size, ...b.news);
        else if (b.op === 'AFTER') lines.splice(at + size, 0, ...b.news);
        else lines.splice(at, 0, ...b.news); // BEFORE
        plan.log.push(`  ok   ${tag}: at file line ${at + 1}`);
    });

    plan.writes.push({
        rel,
        abs,
        blocks: sec.blocks.length,
        content: lines.length > 0 ? lines.join('\n') + '\n' : '',
    });
}

// ---- main -------------------------------------------------------------------

const argv = process.argv.slice(2);
const dryRun = argv.includes('--dry-run');
const fileArg = argv.find(a => a !== '--dry-run');
const input = fileArg ? fs.readFileSync(fileArg, 'utf8') : fs.readFileSync(0, 'utf8');

const errors = [];
const sections = parse(input, errors);
if (sections.length === 0 && errors.length === 0) fail('no EDIT sections found');

const plan = { writes: [], log: [] };
const seen = new Set();
for (const sec of sections) applySection(sec, errors, plan, seen);

if (errors.length > 0) {
    for (const e of errors) process.stderr.write(`error: ${e}\n`);
    fail(`${errors.length} error(s); nothing written`);
}

for (const line of plan.log) process.stdout.write(line + '\n');
const blocks = plan.writes.reduce((sum, w) => sum + w.blocks, 0);

if (dryRun) {
    for (const w of plan.writes) process.stdout.write(`would write ${w.rel} (${w.blocks} block(s))\n`);
    process.stdout.write(`dry run: ${plan.writes.length} file(s), ${blocks} block(s), nothing written\n`);
    process.exit(0);
}

const written = [];
for (const w of plan.writes) {
    try {
        fs.writeFileSync(w.abs, w.content, 'utf8');
        written.push(w.rel);
    } catch (e) {
        fail(`failed on ${w.rel}: ${e.message}. Written before it: ${written.join(', ') || 'none'}. Nothing is rolled back; git diff shows the state.`);
    }
}
process.stdout.write(`done: ${written.length} file(s), ${blocks} block(s) applied\n`);
