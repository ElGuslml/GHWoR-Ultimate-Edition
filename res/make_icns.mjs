// Builds res/icon.icns, the macOS app's icon, from the same vector sources as res/icon.ico (make_icon.mjs):
// res/icon_small.svg up to 32 px, res/icon.svg above, rendered into an .iconset and joined by iconutil.
//
// Needs @resvg/resvg-js, installed anywhere outside the repository, and macOS's iconutil:
//   npm install --prefix <dir> @resvg/resvg-js@2.6.2
//   node res/make_icns.mjs <dir>
import { createRequire } from 'node:module';
import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

if (process.argv.length < 3) {
  console.error('usage: node res/make_icns.mjs <npm prefix with @resvg/resvg-js>');
  process.exit(1);
}
const { Resvg } = createRequire(path.resolve(process.argv[2], 'package.json'))('@resvg/resvg-js');

const res = path.dirname(fileURLToPath(import.meta.url));
const large = fs.readFileSync(path.join(res, 'icon.svg'), 'utf8');
const small = fs.readFileSync(path.join(res, 'icon_small.svg'), 'utf8');
const SMALL_MAX = 32;

// The iconset's entries: each point size at 1x and 2x.
const iconset = fs.mkdtempSync(path.join(os.tmpdir(), 'tbrb-')) + '/icon.iconset';
fs.mkdirSync(iconset);
for (const points of [16, 32, 128, 256, 512]) {
  for (const scale of [1, 2]) {
    const pixels = points * scale;
    const svg = pixels <= SMALL_MAX ? small : large;
    const png = new Resvg(svg, { fitTo: { mode: 'width', value: pixels } }).render().asPng();
    fs.writeFileSync(path.join(iconset, `icon_${points}x${points}${scale === 2 ? '@2x' : ''}.png`), png);
  }
}
const out = path.join(res, 'icon.icns');
execFileSync('iconutil', ['-c', 'icns', iconset, '-o', out]);
fs.rmSync(path.dirname(iconset), { recursive: true });
console.log(`${out}: ${fs.statSync(out).size} bytes`);
