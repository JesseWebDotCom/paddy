// Turns the SVG that web/qr.js makes back into a PNG, so an independent QR
// decoder can read it. Usage: node tools/qrpng.js out-dir  (reads strings from
// tools/qrverify.json). Writes out-dir/<n>.png and out-dir/expected.json.
'use strict';
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const { qrSvg } = require('../web/qr.js');

function crc32(buf) {
  let c, crc = 0xFFFFFFFF;
  for (let i = 0; i < buf.length; i++) {
    c = (crc ^ buf[i]) & 0xFF;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320 ^ (c >>> 1) : c >>> 1;
    crc = (crc >>> 8) ^ c;
  }
  return (crc ^ 0xFFFFFFFF) >>> 0;
}
function chunk(type, data) {
  const len = Buffer.alloc(4); len.writeUInt32BE(data.length);
  const body = Buffer.concat([Buffer.from(type), data]);
  const crc = Buffer.alloc(4); crc.writeUInt32BE(crc32(body));
  return Buffer.concat([len, body, crc]);
}
function png(w, h, gray) { // 8-bit grayscale
  const raw = Buffer.alloc((w + 1) * h);
  for (let y = 0; y < h; y++) { raw[y * (w + 1)] = 0; gray.copy(raw, y * (w + 1) + 1, y * w, (y + 1) * w); }
  const ihdr = Buffer.alloc(13); ihdr.writeUInt32BE(w, 0); ihdr.writeUInt32BE(h, 4); ihdr[8] = 8; ihdr[9] = 0;
  return Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', ihdr), chunk('IDAT', zlib.deflateSync(raw)), chunk('IEND', Buffer.alloc(0))]);
}

// Reads the svg text only (viewBox and the "M x,y h1v1h-1z" cells), not the encoder's matrix.
function render(svg, scale) {
  const dim = +/viewBox="0 0 (\d+) \d+"/.exec(svg)[1];
  const w = dim * scale, gray = Buffer.alloc(w * w, 255);
  for (const m of svg.matchAll(/M(\d+),(\d+)h1v1h-1z/g)) {
    for (let dy = 0; dy < scale; dy++) for (let dx = 0; dx < scale; dx++) gray[(+m[2] * scale + dy) * w + +m[1] * scale + dx] = 0;
  }
  return { w, png: png(w, w, gray) };
}

const out = process.argv[2];
const strings = JSON.parse(fs.readFileSync(path.join(__dirname, 'qrverify.json'), 'utf8'));
// Lengths at the edge of every version's capacity (14, 26, 42, 62, 84, 106, 122, 152, 180, 213 bytes),
// so every version from 1 to 10 is checked, including the ones that carry version info (7 and up).
for (const n of [14, 15, 26, 27, 42, 43, 62, 63, 84, 85, 106, 107, 122, 123, 152, 153, 180, 181]) {
  let s = '';
  for (let i = 0; s.length < n; i++) s += String.fromCharCode(33 + ((i * 37 + n * 11) % 90));
  strings.push(s);
}
fs.mkdirSync(out, { recursive: true });
strings.forEach((s, i) => fs.writeFileSync(path.join(out, i + '.png'), render(qrSvg(s, 300), 8).png));
fs.writeFileSync(path.join(out, 'expected.json'), JSON.stringify(strings));
console.log('wrote ' + strings.length + ' images to ' + out);
