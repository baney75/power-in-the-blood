// Packs the reader and draws the block of big dots that holds it. The other half of starter.js: the two must agree.
import { gzipSync } from "node:zlib";

/* One file: the length of the page, the page, then its engine. */
export function pack(page, engine) {
  const text = Buffer.from(page), size = Buffer.alloc(4);
  size.writeUInt32BE(text.length);
  return gzipSync(Buffer.concat([size, text, engine]), { level: 9 });
}
/* Cells as rows of 0 and 1, ACROSS x DOWN squares. */
export function block(file, across, down) {
  const K = file.length * 8, T = across * down, N = T * 2175, M = N - K, bits = new Uint8Array(N);
  if (M < K * .3) throw Error(`${file.length} bytes is too much for ${across} x ${down}`);
  for (let i = 0; i < K; i++) bits[i] = file[i >> 3] >> (7 - i % 8) & 1;
  let seed = 7;
  const next = () => (seed = Math.imul(seed, 1664525) + 1013904223 >>> 0) >>> 9;
  for (let e = 0; e < 3 * K; e++) bits[K + next() % M] ^= bits[e / 3 | 0];
  for (let c = 1; c < M; c++) bits[K + c] ^= bits[K + c - 1];
  const cells = [];
  for (let i = 0; i < 2304; i++) { const x = i % 48, y = i / 48 | 0; if ((x > 4 && x < 44) || (y > 4 && y < 44)) cells.push([x, y]); }
  const name = (t, i) => (t = Math.imul(t * 48 + i + 9, 2654435761), Math.imul(t ^ t >>> 15, 2246822519) >>> 13 & 1);
  const width = across * 48 + 9, height = down * 48 + 9, out = Array.from({ length: height }, () => new Uint8Array(width));
  for (let r = 0; r <= down; r++) for (let c = 0; c <= across; c++) for (let y = -3; y <= 3; y++) for (let x = -3; x <= 3; x++)
    out[r * 48 + 4 + y][c * 48 + 4 + x] = Math.max(Math.abs(x), Math.abs(y)) === 2 ? 0 : 1;
  for (let t = 0; t < T; t++) cells.forEach(([x, y], i) => {
    out[(t / across | 0) * 48 + 4 + y][t % across * 48 + 4 + x] = i < 48 ? name(t, i) : bits[(t * 2175 + i - 48) * 7919 % N];
  });
  return { width, height, rows: out, repairs: M / N };
}
