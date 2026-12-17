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

// Names of the .md files of the given directories (not recursive, _template.md excluded) that this
// brief does NOT contain. Names and status only, no contents. Call it after all emitFile calls.
// A file marked NOT in brief exists in the repository; it is only not included.
export function emitIndex(relDirs) {
    const rows = ['# Files of these directories. NOT in brief = the file exists in the repository and is not in this brief; it is not missing. Ask for it if you need its content.'];
    for (const relDir of relDirs) {
        const absDir = path.join(ROOT, relDir);
        if (!fs.existsSync(absDir)) {
            rows.push(`# missing directory ${relDir}`);
            continue;
        }
        for (const name of fs.readdirSync(absDir).sort()) {
            if (!name.endsWith('.md') || name === '_template.md') continue;
            const rel = `${relDir}/${name}`;
            if (!fs.statSync(path.join(ROOT, rel)).isFile()) continue;
            rows.push(`${seen.has(rel) ? 'in brief     ' : 'NOT in brief '}  ${rel}`);
        }
    }
    emitBlock('index', rows.join('\n'));
}

export function reportTotal() {
    const tokens = Math.round(totalChars / 4);
    process.stderr.write(`TOTAL ~${tokens} tokens (budget ${budget}; estimate = chars/4)\n`);
    if (tokens > budget) {
        process.stderr.write('warning: over budget\n');
    }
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
