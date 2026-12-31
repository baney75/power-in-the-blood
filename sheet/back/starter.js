/* The starter: a program small enough for one QR code. It reads the block of dots on the back of the page, which
 * holds the real reader, and runs it. BYTES, ACROSS and DOWN are filled in when the page is made.
 *
 * The block is squares of 48 x 48 cells between marks like a QR code's corners. Every square says which one it is,
 * so photos can come in any order and at any angle, and what they show adds up. */
const K = BYTES * 8, T = ACROSS * DOWN, N = T * 2175, M = N - K, belief = new Float32Array(N), say = t => { info.textContent = t; };
let seed = 7, seen = new Set();
const next = () => (seed = seed * 1664525 + 1013904223 >>> 0) >>> 9;
/* The cells of a square, without its corners. The first 48 name the square, the rest are data. */
const cells = [];
for (let i = 0; i < 2304; i++) { const x = i % 48, y = i / 48 | 0; if ((x > 4 && x < 44) || (y > 4 && y < 44)) cells.push([x, y]); }
const name = (t, i) => (t = Math.imul(t * 48 + i + 9, 2654435761), Math.imul(t ^ t >>> 15, 2246822519) >>> 13 & 1);

/* Which checks cover which bits */
const E = 3 * K + 2 * M, bit = new Int32Array(E), link = new Int32Array(E), head = new Int32Array(M).fill(-1), note = new Float32Array(E);
for (let e = 0; e < E; e++) {
  const p = e - 3 * K, c = p < 0 ? next() % M : p >> 1;
  bit[e] = p < 0 ? e / 3 : K + c - (p & 1);
  if (p !== 1) { link[e] = head[c]; head[c] = e; }
}
const mend = () => {
  const b = belief.slice(); note.fill(0);
  for (let round = 0; round < 40; round++)
    for (let c = 0; c < M; c++) {
      let sign = 1, least = 99, second = 99, e;
      for (e = head[c]; e >= 0; e = link[e]) {
        const x = b[bit[e]] - note[e], a = Math.abs(x);
        if (x < 0) sign = -sign;
        if (a < least) { second = least; least = a; } else if (a < second) second = a;
      }
      for (e = head[c]; e >= 0; e = link[e]) {
        const x = b[bit[e]] - note[e];
        b[bit[e]] = x + (note[e] = .8 * (Math.abs(x) === least ? second : least) * (x < 0 ? -sign : sign));
      }
    }
  const out = new Uint8Array(BYTES);
  for (let i = 0; i < K; i++) out[i >> 3] |= (b[i] < 0) << (7 - i % 8);
  return out;
};

const look = async file => {
  const image = await createImageBitmap(file);
  const small = Math.min(1, 4000 / Math.max(image.width, image.height)), W = image.width * small | 0, H = image.height * small | 0, canvas = document.createElement("canvas");
  canvas.width = W; canvas.height = H;
  const pen = canvas.getContext("2d"); pen.drawImage(image, 0, 0, W, H);
  image.close();
  /* Even a white 4000 x 4000 photo sums to less than 2^32. Use the spare red channel for ink. */
  const d = pen.getImageData(0, 0, W, H).data, sum = new Uint32Array((W + 1) * (H + 1));
  canvas.width = 0;
  for (let y = 0; y < H; y++) for (let x = 0, run = 0; x < W; x++) sum[(y + 1) * (W + 1) + x + 1] = sum[y * (W + 1) + x + 1] + (run += d[(y * W + x) * 4 + 1]);
  /* Ink is whatever is darker than its surroundings */
  const R = 40, at = (i, j) => sum[j * (W + 1) + i], dark = (x, y) => d[(y * W + x) * 4];
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const a = Math.max(0, x - R), b = Math.min(W, x + R), c = Math.max(0, y - R), e = Math.min(H, y + R);
    d[(y * W + x) * 4] = d[(y * W + x) * 4 + 1] * (b - a) * (e - c) < at(b, e) - at(a, e) - at(b, c) + at(a, c);
  }
  /* Dark, light, dark, light, dark, as 1 1 3 1 1, across and down */
  const marks = [], ends = [], through = (x, y, dx, dy) => { /* the runs both ways from a dark cell: the middle, and how wide a cell is */
    ends.length = 0;
    for (const way of [1, -1]) for (let k = 0, at = 0; at < 3 && k < 99; k++) if (dark(x + dx * k * way, y + dy * k * way) == at % 2) { ends.push(k); at++; }
    const [p, q, o, P, Q, O] = ends, m = (o + O - 1) / 7;
    return m > 1.5 && [p + P - 1, 3 * (q - p), 3 * (Q - P), 3 * (o - q), 3 * (O - Q)].every(v => Math.abs(v / m - 3) < 1.8) && [(p - P) / 2, m];
  };
  for (let y = 0; y < H; y += 3) for (let x = 1; x < W; x++) if (dark(x, y) && !dark(x - 1, y)) {
    const a = through(x, y, 1, 0), X = a && Math.round(x + a[0]), v = a && through(X, y, 0, 1), Y = v && Math.round(y + v[0]), h = v && through(X, Y, 1, 0), m = h && [X + h[0], y + v[0], (h[1] + v[1]) / 2];
    if (m && !marks.some(o => Math.hypot(o[0] - m[0], o[1] - m[1]) < 4 * m[2])) marks.push(m);
  }
  const near = (x, y, r) => { let best; for (const m of marks) { const q = Math.hypot(m[0] - x, m[1] - y); if (q < r) { r = q; best = m; } } return best; };
  for (const a of marks) for (const b of marks) {
    const dx = b[0] - a[0], dy = b[1] - a[1], far = Math.hypot(dx, dy) / a[2];
    const c = far > 36 && far < 60 && near(a[0] - dy, a[1] + dx, far * a[2] / 4), e = c && near(b[0] + c[0] - a[0], b[1] + c[1] - a[1], far * a[2] / 8);
    if (!e) continue;
    /* The flat square as the camera sees it from this angle */
    const px = b[0] - e[0], py = b[1] - e[1], qx = c[0] - e[0], qy = c[1] - e[1], sx = a[0] - b[0] + e[0] - c[0], sy = a[1] - b[1] + e[1] - c[1], det = px * qy - qx * py, g = (sx * qy - qx * sy) / det, h = (px * sy - sx * py) / det;
    let mean = 0, wide = 0;
    const p = cells.map(([u, v]) => {
      u /= 48; v /= 48;
      const w = 1 + g * u + h * v, at = i => ((b[i] - a[i] + g * b[i]) * u + (c[i] - a[i] + h * c[i]) * v + a[i]) / w, X = at(0), Y = at(1), i = X | 0, j = Y | 0, f = X - i, k = Y - j, o = (j * W + i) * 4 + 1, z = W * 4;
      const val = (d[o] * (1 - f) + d[o + 4] * f) * (1 - k) + (d[o + z] * (1 - f) + d[o + z + 4] * f) * k; mean += val / 2223; return val;
    });
    p.forEach(v => { wide += Math.abs(v - mean) / 2223; });
    let which = -1;
    for (let t = 0; t < T; t++) { let s = 0; for (let i = 0; i < 48; i++) s += (p[i] < mean) == name(t, i); if (s > 41) seen.add(which = t); }
    if (which >= 0) for (let i = 48; i < 2223; i++) belief[(which * 2175 + i - 48) * 7919 % N] += (p[i] - mean) / wide * 2;
  }
};

pick.onchange = async () => {
  const files = [...pick.files];
  pick.disabled = true;
  pick.value = "";
  for (const f of files) {
    say("Looking");
    try { await look(f); } catch { say("Try another photo"); continue; }
    say(Math.round(seen.size / T * 100) + "%. Get closer");
  }
  /* Each identified square carries 2175 bits. Accumulate the whole selection
   * before repairing, and wait for more photos if even perfect data cannot fit. */
  if (seen.size * 2175 >= K) try {
    const all = await new Response(new Blob([self.PACK=mend()]).stream().pipeThrough(new DecompressionStream("gzip"))).arrayBuffer(), cut = new DataView(all).getUint32(0);
    document.write(new TextDecoder().decode(all.slice(4, 4 + cut))); document.close();
    return;
  } catch {}
  pick.disabled = false;
};
