#!/usr/bin/env node
// usage: ./scripts/brief.mjs <type> [names...]   (types = files in scripts/recipes/)
import fs from 'node:fs';
import path from 'node:path';
import { __dirname, ROOT, emitFile, emitDir, emitFileSizes, emitIndex, reportTotal } from './lib.mjs';

const args = process.argv.slice(2);
const type = args[0];

const recipesDir = path.join(__dirname, 'recipes');
const types = fs.readdirSync(recipesDir)
    .filter(f => f.endsWith('.txt'))
    .map(f => f.slice(0, -4))
    .sort();
if (!types.includes(type)) {
    process.stderr.write(`error: type: ${types.join(' | ')}\n`);
    process.exit(1);
}
const recipePath = path.join(recipesDir, `${type}.txt`);

const recipeContent = fs.readFileSync(recipePath, 'utf8');
const names = args.slice(1);

for (let line of recipeContent.split('\n')) {
    line = line.replace(/#.*/, '').trim();
    if (!line) continue;

    let optional = false;
    if (line.startsWith('?')) {
        optional = true;
        line = line.slice(1);
    }

    if (line === '@file-sizes') {
        emitFileSizes();
        continue;
    }

    // Must come before the '@' check below: "@index" would otherwise be read as a name placeholder.
    if (line.startsWith('@index ')) {
        emitIndex(line.slice('@index'.length).trim().split(/\s+/));
        continue;
    }

    if (line.endsWith('/')) {
        emitDir(line.slice(0, -1), optional);
        continue;
    }

    if (line.includes('@')) {
        for (const name of names) {
            emitFile(line.replaceAll('@', name), optional);
        }
    } else {
        emitFile(line, optional);
    }
}

reportTotal();
