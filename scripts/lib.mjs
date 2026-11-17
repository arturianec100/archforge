import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { spawnSync } from 'node:child_process';

export const __dirname = path.dirname(fileURLToPath(import.meta.url));
export const ROOT = path.resolve(__dirname, '..');

let totalChars = 0;
const seen = new Set();
const budget = parseInt(process.env.BRIEF_BUDGET || '20000', 10);

// Where emitFile and emitBlock write. Default: stdout. agent-pack.mjs redirects it to a file.
let out = (s) => process.stdout.write(s);
export function setOutput(fn) {
    out = fn;
}

export function emitFile(relPath, optional = false) {
    if (seen.has(relPath)) return;
    seen.add(relPath);

    const absPath = path.join(ROOT, relPath);
    if (!fs.existsSync(absPath)) {
        if (!optional) {
            process.stderr.write(`warning: missing ${relPath}\n`);
        }
        return;
    }

    const content = fs.readFileSync(absPath, 'utf8');
    const chars = Buffer.byteLength(content, 'utf8');
    totalChars += chars;
    
    process.stderr.write(`~${Math.round(chars / 4)} tokens  ${relPath}\n`);

    out(`<file path="${relPath}">\n`);
    out(content);
    out('\n</file>\n\n');
}

// All files of a directory, recursively, sorted by name. Each file goes through emitFile.
export function emitDir(relDir, optional = false) {
    const absDir = path.join(ROOT, relDir);
    if (!fs.existsSync(absDir)) {
        if (!optional) {
            process.stderr.write(`warning: missing ${relDir}\n`);
        }
        return;
    }
    const files = [];
    const walk = (dir) => {
        for (const e of fs.readdirSync(dir, { withFileTypes: true }).sort((a, b) => a.name.localeCompare(b.name))) {
            const p = path.join(dir, e.name);
            if (e.isDirectory()) walk(p);
            else files.push(path.relative(ROOT, p).split(path.sep).join('/'));
        }
    };
    walk(absDir);
    for (const f of files) emitFile(f, optional);
}

export function emitBlock(label, text) {
    totalChars += text.length;
    process.stderr.write(`~${Math.round(text.length / 4)} tokens  ${label}\n`);

    out(`<${label}>\n`);
    out(text);
    out(`\n</${label}>\n\n`);
}

export function reportTotal() {
    const tokens = Math.round(totalChars / 4);
    process.stderr.write(`TOTAL ~${tokens} tokens (budget ${budget}; estimate = chars/4)\n`);
    if (tokens > budget) {
        process.stderr.write('warning: over budget\n');
    }
}

export function emitStageIndex() {
    const roadmapDir = path.join(ROOT, 'docs', 'roadmap');
    if (!fs.existsSync(roadmapDir)) return;

    const files = fs.readdirSync(roadmapDir)
        .filter(f => f.endsWith('.md') && !f.startsWith('_'))
        .sort();

    let blockContent = '';
    for (const f of files) {
        const content = fs.readFileSync(path.join(roadmapDir, f), 'utf8');
        const lines = content.split('\n');
        let title = '';
        let doneWhen = '';

        for (const line of lines) {
            if (!title && line.startsWith('# ')) title = line;
            if (!doneWhen && line.startsWith('**Done when:**')) doneWhen = line;
            if (title && doneWhen) break;
        }
        blockContent += `${f}: ${title}\n${doneWhen}\n`;
    }
    emitBlock('stage-index', blockContent.trim());
}

export function getTaskBlock(id) {
    const stagePrefix = id.split('-')[0];
    const f = path.join(ROOT, 'docs', 'roadmap', `${stagePrefix}.md`);
    if (!fs.existsSync(f)) {
        process.stderr.write(`error: ${f} not found\n`);
        return null;
    }

    const content = fs.readFileSync(f, 'utf8');
    const lines = content.split('\n');
    let on = false;
    const res = [];

    for (const line of lines) {
        if (line.startsWith('## ')) {
            on = line.startsWith(`## ${id}:`);
        }
        if (on) res.push(line);
    }
    return res.join('\n');
}

export function getTaskField(id, fieldName) {
    const block = getTaskBlock(id);
    if (!block) return '';
    const prefix = `**${fieldName}:**`;
    for (const line of block.split('\n')) {
        if (line.startsWith(prefix)) {
            return line.slice(prefix.length).trim();
        }
    }
    return '';
}

// One line per text file of the repository: "<line count> <path>". Contents are not read into the brief.
export function emitFileSizes() {
    const res = spawnSync('git', ['-C', ROOT, 'ls-files', '--cached', '--others', '--exclude-standard'], { encoding: 'utf8' });
    if (res.status !== 0) {
        process.stderr.write('warning: git ls-files failed, no file-sizes block\n');
        return;
    }
    const rows = [];
    for (const rel of res.stdout.split('\n').sort()) {
        if (!rel || !/\.(md|txt|mjs)$/.test(rel)) continue;
        if (rel.includes('/') && !/^(docs|scripts|\.agents)\//.test(rel)) continue;
        const abs = path.join(ROOT, rel);
        if (!fs.existsSync(abs)) continue;
        const lines = fs.readFileSync(abs, 'utf8').split('\n').length - 1;
        rows.push(`${lines} ${rel}`);
    }
    emitBlock('file-sizes', rows.join('\n'));
}
