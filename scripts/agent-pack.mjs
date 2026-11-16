#!/usr/bin/env node
// usage: ./scripts/agent-pack.mjs <implement | write-tests | revise | review-task> <task-id>
// Writes everything the skill needs into ONE file, /tmp/agent/pack-<skill>-<task-id>.md,
// and prints its path. The skill then does a single Read instead of many.
import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { ROOT, setOutput, emitFile, emitBlock, reportTotal, getTaskBlock, getTaskField } from './lib.mjs';

const OUT_DIR = '/tmp/agent';
const SKILLS = ['implement', 'write-tests', 'revise', 'review-task'];

const [skill, id] = process.argv.slice(2);
if (!SKILLS.includes(skill) || !/^[A-Za-z0-9]+-T\d+$/.test(id || '')) {
    process.stderr.write(`error: usage: agent-pack.mjs <${SKILLS.join(' | ')}> <task-id, e.g. S1-T03>\n`);
    process.exit(1);
}

const taskBlock = getTaskBlock(id);
if (!taskBlock) {
    process.stderr.write(`error: task ${id} not found\n`);
    process.exit(1);
}

const rawRead = getTaskField(id, 'Read');
const rawTouch = getTaskField(id, 'Touch');
for (const val of [rawRead, rawTouch]) {
    if (!val || val.startsWith('TODO')) {
        process.stderr.write(`error: task ${id} is not prepared (Read or Touch is empty or TODO): run /prepare-stage ${id.split('-')[0]} first\n`);
        process.exit(1);
    }
}
const split = (s) => s.split(',').map((p) => p.trim()).filter(Boolean);
const readPaths = split(rawRead);
const touchPaths = split(rawTouch);

// Collect the pack in memory, write it to a file at the end.
const chunks = [];
setOutput((s) => chunks.push(s));

emitBlock('pack-info', [
    `skill: ${skill}`,
    `task: ${id}`,
    `generated: ${new Date().toISOString()}`,
    'AGENTS.md is not included: the harness loads it.',
].join('\n'));

emitFile('docs/conventions.md');
emitFile('docs/reports.md');
for (const p of readPaths) emitFile(p);
// A review reads the diff, not the whole "Touch" files: the diff already shows every change.
if (skill !== 'review-task') for (const p of touchPaths) emitFile(p, true);

const newFiles = skill === 'review-task' ? [] : touchPaths.filter((p) => !fs.existsSync(path.join(ROOT, p)));
if (newFiles.length) {
    emitBlock('new-files', 'Listed in "Touch", do not exist yet, create them:\n' + newFiles.join('\n'));
}

if (skill === 'revise' || skill === 'review-task') {
    const diffRes = spawnSync('git', ['-C', ROOT, 'diff', 'HEAD'], { encoding: 'utf8' });
    emitBlock('diff', diffRes.stdout || '');
}

emitBlock('task', taskBlock);

fs.mkdirSync(OUT_DIR, { recursive: true });
const outFile = path.join(OUT_DIR, `pack-${skill}-${id}.md`);
fs.writeFileSync(outFile, chunks.join(''), 'utf8');
reportTotal();
process.stdout.write(outFile + '\n');
