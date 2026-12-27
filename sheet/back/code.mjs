// The biggest QR code there is (version 40, level L), for the starter: up to 2,953 bytes. As rows of true and false.
export function code(text) {
const SIZE = 177, DATA = 2956, FIX = 30, BLOCKS = [...Array(19).fill(118), ...Array(6).fill(119)], PLACES = [6, 30, 58, 86, 114, 142, 170];
const mul = (a, b) => { let r = 0; for (; b; b >>= 1) { if (b & 1) r ^= a; a = a << 1 ^ (a & 128 ? 0x11D : 0); } return r; };
const MASK = [(y, x) => (y + x) % 2, y => y % 2, (y, x) => x % 3, (y, x) => (y + x) % 3, (y, x) => ((y >> 1) + (x / 3 | 0)) % 2, (y, x) => y * x % 2 + y * x % 3, (y, x) => (y * x % 2 + y * x % 3) % 2, (y, x) => ((y + x) % 2 + y * x % 3) % 2];
/* The remainder that lets a scanner check the size and format. */
const check = (value, by, bits) => { let x = value << bits; for (let i = 31 - Math.clz32(x); x >> bits; i = 31 - Math.clz32(x)) x ^= by << (i - bits); return value << bits | x; };

  const bytes = new TextEncoder().encode(text), bits = [], push = (x, n) => { while (n--) bits.push(x >> n & 1); };
  if (bytes.length > DATA - 3) throw Error(`the starter is ${bytes.length - DATA + 3} bytes too long`);
  push(4, 4); push(bytes.length, 16); bytes.forEach(b => push(b, 8)); push(0, 4);
  const data = [];
  for (let i = 0; i < bits.length; i += 8) data.push(parseInt(bits.slice(i, i + 8).join(""), 2));
  for (let i = 0; data.length < DATA; i++) data.push(i % 2 ? 0x11 : 0xEC);
  let poly = [1], root = 1;
  for (let i = 0; i < FIX; i++) { const next = poly.concat(0); poly.forEach((c, j) => { next[j + 1] ^= mul(c, root); }); poly = next; root = mul(root, 2); }
  let at = 0;
  const blocks = BLOCKS.map(n => { const b = data.slice(at, at += n), rest = b.concat(Array(FIX).fill(0)); for (let i = 0; i < n; i++) { const f = rest[i]; if (f) poly.forEach((c, j) => { rest[i + j] ^= mul(c, f); }); } return [b, rest.slice(n)]; });
  const stream = [], say = b => { for (let i = 7; i >= 0; i--) stream.push(b >> i & 1); };
  for (let i = 0; i < 119; i++) for (const [b] of blocks) if (i < b.length) say(b[i]);
  for (let i = 0; i < FIX; i++) for (const [, r] of blocks) say(r[i]);

  const m = Array.from({ length: SIZE }, () => Array(SIZE).fill(null)), set = (y, x, on) => { if (y >= 0 && x >= 0 && y < SIZE && x < SIZE) m[y][x] = !!on; };
  for (let i = 0; i < SIZE; i++) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  for (const [y, x] of [[3, 3], [3, SIZE - 4], [SIZE - 4, 3]]) for (let i = -4; i <= 4; i++) for (let j = -4; j <= 4; j++) { const d = Math.max(Math.abs(i), Math.abs(j)); set(y + i, x + j, d !== 2 && d !== 4); }
  for (const y of PLACES) for (const x of PLACES) if (!((y === 6 && (x === 6 || x === 170)) || (y === 170 && x === 6))) for (let i = -2; i <= 2; i++) for (let j = -2; j <= 2; j++) set(y + i, x + j, Math.max(Math.abs(i), Math.abs(j)) !== 1);
  const version = check(40, 0x1F25, 12);
  for (let i = 0; i < 18; i++) { const on = version >> i & 1, a = i / 3 | 0, b = SIZE - 11 + i % 3; set(a, b, on); set(b, a, on); }
  const format = (g, mask) => {
    const x = check(8 | mask, 0x537, 10) ^ 0x5412, b = i => !!(x >> i & 1);
    for (let i = 0; i < 6; i++) { g[i][8] = b(i); g[8][5 - i] = b(9 + i); }
    g[7][8] = b(6); g[8][8] = b(7); g[8][7] = b(8);
    for (let i = 0; i < 8; i++) g[8][SIZE - 1 - i] = b(i);
    for (let i = 8; i < 15; i++) g[SIZE - 15 + i][8] = b(i);
    g[SIZE - 8][8] = true;
  };
  format(m, 0);
  let best, least = Infinity;
  MASK.forEach((mask, number) => {
    const g = m.map(r => r.slice()); let k = 0;
    for (let x = SIZE - 1, up = true; x > 0; x -= 2, up = !up) {
      if (x === 6) x--;
      for (let i = 0; i < SIZE; i++) for (let j = 0; j < 2; j++) { const y = up ? SIZE - 1 - i : i; if (m[y][x - j] === null) g[y][x - j] = !!stream[k++] !== !mask(y, x - j); }
    }
    format(g, number);
    let bad = 0;
    for (const side of [g, g.map((r, y) => r.map((c, x) => g[x][y]))]) for (const r of side) { const t = r.map(Number).join(""); (t.match(/0{5,}|1{5,}/g) || []).forEach(q => { bad += q.length - 2; }); bad += 40 * (t.split("00001011101").length + t.split("10111010000").length - 2); }
    for (let y = 1; y < SIZE; y++) for (let x = 1; x < SIZE; x++) if (g[y][x] === g[y - 1][x] && g[y][x] === g[y][x - 1] && g[y][x] === g[y - 1][x - 1]) bad += 3;
    if (bad < least) { least = bad; best = g; }
  });
  return best;
}
