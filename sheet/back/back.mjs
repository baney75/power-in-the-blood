// The back of a page that needs no internet: node sheet/back/back.mjs ONE.pbm FOLDER ENGINE.wasm WORK
// At the top, a QR code with a whole small program in it (starter.js). Under it, big dots with the reader in them.
import { readFileSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { deflateSync } from "node:zlib";
import { drawBack } from "./print.mjs";
import { code } from "./code.mjs";
import { pack, block } from "./block.mjs";
import { pdf, picture } from "../pdf.mjs";
const ACROSS = 22, DOWN = 15, [front, folder, engine, work] = process.argv.slice(2);
const text = f => readFileSync(new URL(f, import.meta.url), "utf8"), look = f => readFileSync(folder + "/" + f, "utf8");

/* The reader without its engine, which goes beside it: it packs better that way. */
const page = look("reader.html").replace(/<script type="text\/plain" id="part-engine"[^]*?<\/script>\n/, "");
const file = pack(page, readFileSync(engine)), cells = block(file, ACROSS, DOWN);

/* The starter as one long address. Spaces would be lost on the way through some phones, so it has none. */
const small = squash(text("starter.js").replace(/\bBYTES\b/g, file.length).replace(/\bACROSS\b/g, ACROSS).replace(/\bDOWN\b/g, DOWN));
export const starter = `data:text/html,<body/style=zoom:3.5><p/id=info>Photograph big dots</p><input/multiple id=pick type=file accept=image/*><script>fetch('data:;base64,${deflateSync(small, { level: 9 }).toString("base64")}').then(r=>new(Response)(r.body.pipeThrough(new(DecompressionStream)('deflate'))).text()).then(eval)</script>`.replace(/[ <>]/g, encodeURIComponent);
writeFileSync(`${work}/small.js`, small);
const square = code(starter);
// Carry the exact compressed bytes. Recompressing in a browser can change their length,
// which is part of the printed starter and its error correction code.
const { seven, sum, part } = new Function(look("paper.js") + "; return {seven,sum,part}")();
const payload = part("pack", seven(file), sum(file)) + part("qr", btoa(starter), sum(Buffer.from(starter)));
for (const name of ["reader.html", "holy-bible.html"]) {
  const html = look(name).replace(/<script type="text\/plain" id="part-engine"[^]*?<\/script>\n/, () => payload);
  if (Buffer.byteLength(html) >= 1000000 || !html.includes(payload)) throw Error("portable reader size or parts");
  writeFileSync(folder + "/" + name, html);
}
const integrity = "sha256-" + createHash("sha256").update(look("reader.html")).digest("base64");
writeFileSync(folder + "/index.html", look("index.html").replace("@READER_HASH@", integrity));
console.log(`the reader packs to ${file.length} bytes, with ${Math.round(cells.repairs * 100)}% for repairs; the starter is ${starter.length} of 2953`);

/* Shorter names and no spaces or notes. The program is small, so this needn't be clever. */
function squash(js) {
  js = js.replace(/\/\*[^]*?\*\//g, "").replace(/\n\s*/g, "\n");
  const names = new Map(), letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ".split("");
  const strings = []; js = js.replace(/"[^"\n]*"/g, s => `\u0001${strings.push(s) - 1}\u0001`);
  for (const [, n] of js.matchAll(/(?:const|let|,)\s*([a-zA-Z]\w+)\s*=(?!=)/g)) if (!names.has(n)) names.set(n, "");
  for (const n of ["value", "x"]) names.delete(n);
  const used = new Set(js.match(/[A-Za-z_]\w*/g));
  const spare = letters.concat(letters.map(l => "a" + l)).filter(l => !used.has(l));
  for (const n of names.keys()) { const to = spare.shift(); js = js.replace(new RegExp(`(?<![.\\w$])${n}(?![\\w$])`, "g"), to); }
  js = js.replace(/\bconst /g, "let ").replace(/\s*([-+*/%=<>!&|^?:;,(){}[\]])\s*/g, "$1").replace(/;}/g, "}").replace(/\n/g, "\n");
  return js.replace(/\u0001(\d+)\u0001/g, (_, i) => strings[i]).trim();
}
const bits = (rows, w) => { const step = (w + 7) >> 3, out = new Uint8Array(step * rows.length); rows.forEach((r, y) => r.forEach((on, x) => { if (on) out[y * step + (x >> 3)] |= 128 >> (x & 7); })); return out; };
const save = (name, rows, w) => writeFileSync(`${work}/${name}.pbm`, Buffer.concat([Buffer.from(`P4\n${w} ${rows.length}\n`), bits(rows, w)]));
save("starter", square, 177); save("block", cells.rows, cells.width); writeFileSync(`${work}/starter.txt`, starter);

const squeeze = b => new Uint8Array(deflateSync(b, { level: 9 }));
const edition = process.argv[6] || "en", back = drawBack(square, cells, edition, process.argv[6] && readFileSync("sheet/editions/" + edition + ".mask", "base64"));
for (const paper of ["letter", "a4"]) writeFileSync(`${folder}/the-whole-bible-no-internet-${paper}.pdf`, pdf([picture(front)], { paper, squeeze, back, edition }));
