#!/usr/bin/env node
// usage: ./scripts/task-pack.mjs <skill: implement | write-tests | review-task | revise> <task-id> [extra text]
import fs from 'node:fs';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { ROOT, emitFile, emitBlock, reportTotal, getTaskBlock, getTaskField } from './lib.mjs';

const args = process.argv.slice(2);
const skill = args[0];
const id = args[1];
const extraArgs = args.slice(2).join(' ');

if (!['implement', 'write-tests', 'review-task', 'revise'].includes(skill) || !id) {
    process.stderr.write("error: skill: implement | write-tests | review-task | revise, and task-id required\n");
    process.exit(1);
}

const skillFile = path.join(ROOT, '.agents', 'skills', skill, 'SKILL.md');
if (!fs.existsSync(skillFile)) {
    process.stderr.write(`error: no skill ${skill}\n`);
    process.exit(1);
}

if (!getTaskBlock(id)) {
    process.stderr.write(`error: task ${id} not found\n`);
    process.exit(1);
}

const readPaths = getTaskField(id, 'Read');
const touchPaths = getTaskField(id, 'Touch');

for (const val of [readPaths, touchPaths]) {
    if (!val || val.startsWith('TODO')) {
        const stagePrefix = id.split('-')[0];
        process.stderr.write(`error: task ${id} is not prepared (Read or Touch is empty or TODO): run /prepare-stage ${stagePrefix} first\n`);
        process.exit(1);
    }
}

process.stdout.write(`You replace a coding agent, but you cannot run commands or see the repository.
Everything you need is below. These rules win over the request text when they conflict:
- Send every file you create or change COMPLETE (never a diff), as:
  <file path="relative/path">complete content</file>
- Send only files from the task's "Touch" field. If the request says to change
  no files, send none.
- Ignore any request text about reading a pack file or other files: everything is below.
- You cannot build or run tests. In the report write "not run" for Build and Tests,
  and check acceptance criteria by reading the code.
- After the files, give the report in the format of reports.md.

`);

emitFile('AGENTS.md');
emitFile('docs/conventions.md');
emitFile('docs/reports.md');

for (const f of readPaths.split(',')) {
    const trimmed = f.trim();
    if (trimmed) emitFile(trimmed);
}

for (const f of touchPaths.split(',')) {
    const trimmed = f.trim();
    if (trimmed) emitFile(trimmed, true);
}

if (skill === 'review-task' || skill === 'revise') {
    const diffRes = spawnSync('git', ['-C', ROOT, 'diff', 'HEAD'], { encoding: 'utf8' });
    emitBlock('diff', diffRes.stdout || '');
}

emitBlock('task', getTaskBlock(id));

const skillContent = fs.readFileSync(skillFile, 'utf8');
const skillParts = skillContent.split('---');
let body = skillParts.length >= 3 ? skillParts.slice(2).join('---').trim() : skillContent;

const taskArgs = `${id}${extraArgs ? ' ' + extraArgs : ''}`;
body = body.replaceAll('$ARGUMENTS', taskArgs);
emitBlock('request', body);

reportTotal();
