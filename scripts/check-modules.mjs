#!/usr/bin/env node
// usage: ./scripts/check-modules.mjs
// Checks the module list (docs/modules/README.md) against the module docs and drafts.
// Errors (exit 1): a module doc with no row in the list; a duplicate row.
// Warnings (exit 0): a row with no module doc yet (named, not designed); a draft still present
//   for a module that has a doc (git rm the draft, docs/lifecycle.md section 2).
// Libraries and dependencies are not checked here: the architecture and code chats judge them.
// Reads only; changes nothing. Needs Node only.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const MODULES = path.join(ROOT, 'docs/modules');
const DRAFTS = path.join(MODULES, 'drafts');

const errors = [];
const warnings = [];

function mdNames(dir, skip) {
    if (!fs.existsSync(dir)) return [];
    return fs.readdirSync(dir)
        .filter(f => f.endsWith('.md') && !skip.includes(f))
        .map(f => f.slice(0, -3))
        .sort();
}

// Rows of the module list: | name | purpose | depends on |
const readme = path.join(MODULES, 'README.md');
if (!fs.existsSync(readme)) {
    process.stderr.write('check-modules: missing docs/modules/README.md\n');
    process.exit(2);
}
const rows = [];
for (const line of fs.readFileSync(readme, 'utf8').split('\n')) {
    if (!line.startsWith('|')) continue;
    const cells = line.split('|').slice(1, -1).map(c => c.trim());
    if (cells.length < 3) continue;
    if (cells[0] === 'name' || /^-+$/.test(cells[0])) continue; // header and separator rows
    rows.push(cells[0]);
}

const moduleSet = new Set(rows);
const docs = mdNames(MODULES, ['_template.md', 'README.md']);
const drafts = mdNames(DRAFTS, ['_template.md', '_INDEX.md']);

for (const d of new Set(rows.filter((n, i) => rows.indexOf(n) !== i))) {
    errors.push(`duplicate row in docs/modules/README.md: ${d}`);
}
for (const d of docs) {
    if (!moduleSet.has(d)) errors.push(`docs/modules/${d}.md has no row in docs/modules/README.md`);
}
for (const n of rows) {
    if (!docs.includes(n)) warnings.push(`row "${n}" has no docs/modules/${n}.md yet (named, not designed)`);
}
for (const d of drafts) {
    if (docs.includes(d)) {
        warnings.push(`draft docs/modules/drafts/${d}.md is still here, but docs/modules/${d}.md exists: git rm the draft`);
    }
}

for (const e of errors) process.stdout.write(`ERROR   ${e}\n`);
for (const w of warnings) process.stdout.write(`warning ${w}\n`);
process.stdout.write(
    `check-modules: ${rows.length} rows, ${docs.length} module docs, ${drafts.length} drafts; ` +
    `${errors.length} error(s), ${warnings.length} warning(s)\n`,
);
process.exit(errors.length ? 1 : 0);
