/* Lays the dots out on paper as a PDF. The build uses this, and so does a phone that has read a page and wants
 * to make another. Every dot is exactly 1/300 inch and starts on a 1/600 inch line, so a printer never splits one. */
const CELL = 72 / 300, HEAD = 170; // HEAD is cells above the dots
const PAPER = { letter: [2550, 3300], a4: [2480, 3508] };

/* A small ordinary QR code, for the camera app. As rows of true and false; null if the text is over 106 bytes. */
function square(text) {
  const bytes = new TextEncoder().encode(text), ROOM = [0, 19, 34, 55, 80, 108], FIX = [0, 7, 10, 15, 20, 26];
  let v = 1;
  while (v < 6 && ROOM[v] - 2 < bytes.length) v++;
  if (v > 5) return null;
  const n = 17 + 4 * v, bits = [], push = (x, count) => { while (count--) bits.push(x >> count & 1); };
  push(4, 4); push(bytes.length, 8); bytes.forEach(b => push(b, 8)); push(0, 4);
  const data = [];
  for (let i = 0; i < bits.length; i += 8) data.push(parseInt(bits.slice(i, i + 8).join("").padEnd(8, "0"), 2));
  for (let i = 0; data.length < ROOM[v]; i++) data.push(i % 2 ? 0x11 : 0xEC);
  // Reed-Solomon
  const mul = (a, b) => { let r = 0; for (; b; b >>= 1) { if (b & 1) r ^= a; a = a << 1 ^ (a & 128 ? 0x11D : 0); } return r; };
  let poly = [1], root = 1;
  for (let i = 0; i < FIX[v]; i++) { const next = poly.concat(0); poly.forEach((c, j) => { next[j + 1] ^= mul(c, root); }); poly = next; root = mul(root, 2); }
  const rest = data.concat(new Array(FIX[v]).fill(0));
  for (let i = 0; i < data.length; i++) { const f = rest[i]; if (f) poly.forEach((c, j) => { rest[i + j] ^= mul(c, f); }); }
  const all = data.concat(rest.slice(data.length)), stream = [];
  all.forEach(b => { for (let i = 7; i >= 0; i--) stream.push(b >> i & 1); });
  // The fixed parts; null is still free
  const m = Array.from({ length: n }, () => new Array(n).fill(null)), set = (y, x, on) => { if (y >= 0 && x >= 0 && y < n && x < n) m[y][x] = !!on; };
  const eye = (y, x) => { for (let i = -4; i <= 4; i++) for (let j = -4; j <= 4; j++) { const d = Math.max(Math.abs(i), Math.abs(j)); set(y + i, x + j, d !== 2 && d !== 4); } };
  for (let i = 0; i < n; i++) { set(6, i, i % 2 === 0); set(i, 6, i % 2 === 0); }
  eye(3, 3); eye(3, n - 4); eye(n - 4, 3);
  if (v > 1) for (let i = -2; i <= 2; i++) for (let j = -2; j <= 2; j++) set(n - 7 + i, n - 7 + j, Math.max(Math.abs(i), Math.abs(j)) !== 1);
  const format = (g, mask) => {
    let r = 8 | mask, x = r << 10;
    for (let i = 14; i >= 10; i--) if (x >> i & 1) x ^= 0x537 << (i - 10);
    x = (r << 10 | x) ^ 0x5412;
    const b = i => !!(x >> i & 1);
    for (let i = 0; i < 6; i++) { g[i][8] = b(i); g[8][5 - i] = b(9 + i); }
    g[7][8] = b(6); g[8][8] = b(7); g[8][7] = b(8);
    for (let i = 0; i < 8; i++) g[8][n - 1 - i] = b(i);
    for (let i = 8; i < 15; i++) g[n - 15 + i][8] = b(i);
    g[n - 8][8] = true;
  };
  format(m, 0);
  const MASK = [(y, x) => (y + x) % 2, y => y % 2, (y, x) => x % 3, (y, x) => (y + x) % 3, (y, x) => ((y >> 1) + (x / 3 | 0)) % 2, (y, x) => y * x % 2 + y * x % 3, (y, x) => (y * x % 2 + y * x % 3) % 2, (y, x) => ((y + x) % 2 + y * x % 3) % 2];
  let best, least = Infinity;
  MASK.forEach((mask, number) => {
    const g = m.map(r => r.slice()); let k = 0;
    for (let x = n - 1, up = true; x > 0; x -= 2, up = !up) {
      if (x === 6) x--;
      for (let i = 0; i < n; i++) for (let j = 0; j < 2; j++) { const y = up ? n - 1 - i : i; if (m[y][x - j] === null) g[y][x - j] = !!stream[k++] !== !mask(y, x - j); }
    }
    format(g, number);
    let bad = 0, dark = 0;
    const turned = g.map((r, y) => r.map((c, x) => g[x][y]));
    for (const side of [g, turned]) for (const r of side) { const t = r.map(Number).join(""); (t.match(/0{5,}|1{5,}/g) || []).forEach(q => { bad += q.length - 2; }); bad += 40 * (t.split("00001011101").length + t.split("10111010000").length - 2); }
    for (let y = 0; y < n; y++) for (let x = 0; x < n; x++) { dark += g[y][x]; if (y && x && g[y][x] === g[y - 1][x] && g[y][x] === g[y][x - 1] && g[y][x] === g[y - 1][x - 1]) bad += 3; }
    bad += 10 * Math.floor(Math.abs(dark * 20 / (n * n) - 10));
    if (bad < least) { least = bad; best = g; }
  });
  return best;
}

/* Bytes as plain text that can sit inside a web page: 7 bits to a letter. It's a seventh smaller than base64, and it
 * comes through any website, chat or disk unchanged, since it has no line ends, no "<" and nothing past ASCII. */
const AWKWARD = [0, 10, 13, 60, 92];
function seven(bytes) {
  const out = []; let hold = 0, n = 0, part = [];
  const put = v => { const i = AWKWARD.indexOf(v); if (i < 0) part.push(v); else part.push(92, 48 + i); if (part.length > 8000) { out.push(String.fromCharCode.apply(null, part)); part = []; } };
  for (const b of bytes) { hold = (hold << 8 | b) & 0x7fff; n += 8; while (n > 6) { n -= 7; put(hold >> n & 127); } }
  if (n) put(hold << (7 - n) & 127);
  return out.join("") + String.fromCharCode.apply(null, part);
}
function unseven(text) {
  const out = new Uint8Array(text.length * 7 >> 3); let hold = 0, n = 0, k = 0;
  for (let i = 0; i < text.length; i++) {
    let v = text.charCodeAt(i); if (v === 92) v = AWKWARD[text.charCodeAt(++i) - 48];
    hold = (hold << 7 | v) & 0x7fff; n += 7; if (n > 7) { n -= 8; out[k++] = hold >> n; }
  }
  return out.slice(0, k);
}
/* A short sum, to tell a copy that was damaged on the way. */
function sum(bytes) { let a = 1, b = 0; for (const v of bytes) { a = (a + v) % 65521; b = (b + a) % 65521; } return b * 65536 + a; }
const part = (id, text, check = "") => `<script type="text/plain" id="part-${id}" data-sum="${check}">${text}<\/script>\n`;
const PARTS = "<!--" + "parts-->\n"; // where they go in the page

/* Is this cell in the big cross? */
function cross(x, y, w, h) {
  const arm = w * .30, half = w * .062, top = h * .12, bottom = h * .88, bar = h * .36;
  return (Math.abs(x - w / 2) < half && top < y && y < bottom) || (Math.abs(y - bar) < half && Math.abs(x - w / 2) < arm);
}

const READER = "https://baney75.github.io/power-in-the-blood/page/";

/* pages: [{ width, height, bits }], one bit to a cell, 1 for ink. The square code leads to `address`.
 * squeeze, if given, is zlib's deflate. */
function pdf(pages, { paper = "letter", red = false, address = READER, squeeze = null, back = null, edition = "en" } = {}) {
  const code = back ? [] : square(address) || square(READER), module = back ? 0 : Math.floor(145 / code.length);
  const [pw, ph] = PAPER[paper], objects = [null, null], text = new TextEncoder(), n = v => +v.toFixed(4);
  const join = parts => { parts = parts.map(p => typeof p === "string" ? text.encode(p) : p); const out = new Uint8Array(parts.reduce((s, p) => s + p.length, 0)); let at = 0; for (const p of parts) { out.set(p, at); at += p.length; } return out; };
  const add = (head, data) => objects.push(data ? join([head.slice(0, -2) + `/Length ${data.length}>>\nstream\n`, data, "\nendstream"]) : head);
  const bold = add("<</Type/Font/Subtype/Type1/BaseFont/Times-Bold/Encoding/WinAnsiEncoding>>");
  const plain = add("<</Type/Font/Subtype/Type1/BaseFont/Times-Roman/Encoding/WinAnsiEncoding>>");
  const kids = [];
  pages.forEach(({ width, height, bits }, number) => {
    const big = width < 1500 ? 2 : 1, w = width * big, h = height * big; // big dots are 1/150 inch
    const left = (pw - w) >> 1, low = (ph - h - HEAD) >> 1, top = low + h + HEAD, stride = (width + 7) >> 3;
    let layers = [[bits, "0 g"]];
    if (red) {
      const black = bits.slice(), blood = new Uint8Array(bits.length);
      for (let y = 0; y < height; y++) for (let x = 0; x < width; x++) if (cross(x, y, width, height)) {
        const at = y * stride + (x >> 3), bit = 128 >> (x & 7);
        if (bits[at] & bit) { black[at] &= ~bit; blood[at] |= bit; }
      }
      layers = [[black, "0 g"], [blood, "1 0 0 rg"]];
    }
    const draw = [], images = [];
    layers.forEach(([b, ink], i) => {
      const image = add(`<</Type/XObject/Subtype/Image/Width ${width}/Height ${height}/ImageMask true/BitsPerComponent 1/Decode[1 0]/Interpolate false${squeeze ? "/Filter/FlateDecode" : ""}>>`, squeeze ? squeeze(b) : b);
      images.push(`/D${i} ${image} 0 R`);
      draw.push(`q ${ink} ${n(w * CELL)} 0 0 ${n(h * CELL)} ${n(left * CELL)} ${n(low * CELL)} cm /D${i} Do Q`);
    });
    code.forEach((row, y) => row.forEach((on, x) => {
      if (!on || (x && row[x - 1])) return;
      let run = 1; while (row[x + run]) run++;
      draw.push(`${n((left + x * module) * CELL)} ${n((top - (y + 1) * module) * CELL)} ${n(run * module * CELL)} ${n(module * CELL)} re`);
    }));
    draw.push("0 g f");
    const x = n((left + code.length * module + 44) * CELL), y = top * CELL, side = pages.length > 1 ? `  ${pages.length > 2 ? "Page" : "Side"} ${number + 1} of ${pages.length}.` : "";
    draw.push(`BT /F1 21 Tf ${x} ${n(y - 15.5)} Td (The Whole Bible / ${edition}) Tj ET`,
      back ? `BT /F2 9 Tf ${x} ${n(y - 26)} Td 10 TL (Start on the back. The reader is there. All 66 books are here.) Tj T* (When the reader opens, take 6 to 9 close, overlapping photos of these dots.) Tj ET` :
      `BT /F2 8.6 Tf ${x} ${n(y - 25.5)} Td 10.2 TL (All 66 books, 31,086 verses, are in the dots ${pages.length > 2 ? "on these pages" : "below"}. No internet is needed to read them, only the reader.) Tj T* (Scan the square code to open the reader, then ${width < 1500 ? "take a photo of each page" : "take a few close photos of the dots"}.${side}) Tj ET`);
    const cx = (left + w - 40) * CELL, cy = (top - 145) * CELL, u = 145 * CELL / 8;
    draw.push(`${red ? "1 0 0 rg" : "0 g"} ${n(cx - u * .75)} ${n(cy)} ${n(u * 1.5)} ${n(u * 8)} re ${n(cx - u * 2.6)} ${n(cy + u * 4.5)} ${n(u * 5.2)} ${n(u * 1.5)} re f 0 g`);
    const content = add("<<>>", text.encode(draw.join("\n")));
    kids.push(add(`<</Type/Page/Parent 2 0 R/MediaBox[0 0 ${n(pw * CELL)} ${n(ph * CELL)}]/Contents ${content} 0 R/Resources<</Font<</F1 ${bold} 0 R/F2 ${plain} 0 R>>/XObject<<${images.join(" ")}>>>>>>`));
  });
  if (back) { /* another side, which the build draws */
    const { draw, images } = back({ add, n, pw, ph, squeeze }), content = add("<<>>", text.encode(draw));
    kids.push(add(`<</Type/Page/Parent 2 0 R/MediaBox[0 0 ${n(pw * CELL)} ${n(ph * CELL)}]/Contents ${content} 0 R/Resources<</Font<</F1 ${bold} 0 R/F2 ${plain} 0 R>>/XObject<<${images}>>>>>>`));
  }
  // Ask the print window for actual size, since shrinking to fit would spoil the dots.
  objects[0] = `<</Type/Catalog/Pages 2 0 R/ViewerPreferences<</PrintScaling/None${kids.length > 1 ? "/Duplex/DuplexFlipLongEdge" : ""}>>>>`;
  objects[1] = `<</Type/Pages/Count ${kids.length}/Kids[${kids.map(k => k + " 0 R").join(" ")}]>>`;
  add(`<</Title(The Whole Bible${pages.length > 2 ? "" : " on One Page"})/Subject(${edition === "en" ? "Berean Standard Bible" : edition}, public domain)>>`);
  const parts = [join(["%PDF-1.4\n%", new Uint8Array([0xe2, 0xe3, 0xcf, 0xd3, 10])])], places = [];
  let at = parts[0].length;
  objects.forEach((o, i) => { places.push(at); const b = join([`${i + 1} 0 obj\n`, o, "\nendobj\n"]); parts.push(b); at += b.length; });
  parts.push(`xref\n0 ${objects.length + 1}\n0000000000 65535 f \n` + places.map(p => String(p).padStart(10, "0") + " 00000 n \n").join("")
    + `trailer\n<</Size ${objects.length + 1}/Root 1 0 R/Info ${objects.length} 0 R>>\nstartxref\n${at}\n%%EOF\n`);
  return join(parts);
}
