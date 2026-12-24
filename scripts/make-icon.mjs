// Writes src-tauri/icons/icon.png (256 x 256 RGBA). Run: node scripts/make-icon.mjs
import { deflateSync, crc32 } from 'node:zlib';
import { writeFileSync } from 'node:fs';
const N = 256, px = Buffer.alloc((N * 4 + 1) * N);
const rect = (x0, y0, x1, y1, c) => {
  for (let y = y0; y < y1; y++) for (let x = x0; x < x1; x++) {
    const i = y * (N * 4 + 1) + 1 + x * 4;
    px[i] = c >> 16; px[i + 1] = (c >> 8) & 255; px[i + 2] = c & 255; px[i + 3] = 255;
  }
};
rect(0, 0, N, N, 0x12307c);
rect(40, 36, 216, 56, 0xff9000);
rect(48, 56, 208, 150, 0xb9c2ca);
for (const y of [70, 86, 102]) rect(48, y, 208, y + 6, 0x55606a);
rect(112, 120, 144, 224, 0xeef2f5);
rect(92, 200, 164, 232, 0xeef2f5);
rect(116, 208, 140, 224, 0x12307c);
const chunk = (t, d) => {
  const b = Buffer.concat([Buffer.from(t), d]), l = Buffer.alloc(4), c = Buffer.alloc(4);
  l.writeUInt32BE(d.length); c.writeUInt32BE(crc32(b));
  return Buffer.concat([l, b, c]);
};
const h = Buffer.alloc(13); h.writeUInt32BE(N, 0); h.writeUInt32BE(N, 4); h[8] = 8; h[9] = 6;
writeFileSync(new URL('../src-tauri/icons/icon.png', import.meta.url),
  Buffer.concat([Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]), chunk('IHDR', h), chunk('IDAT', deflateSync(px)), chunk('IEND', Buffer.alloc(0))]));
