// The back of a page that needs no internet: node sheet/back/back.mjs ONE.pbm FOLDER ENGINE.wasm WORK
// At the top, a QR code with a whole small program in it (starter.js). Under it, big dots with the reader in them.
import { readFileSync, writeFileSync } from "node:fs";
import { deflateSync } from "node:zlib";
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
export const starter = `data:text/html,<body/style=zoom:4><p>Photograph%20big%20dots</p><input/multiple/type=file><script>fetch('data:;base64,${deflateSync(small, { level: 9 }).toString("base64")}').then(r=>new(Response)(r.body.pipeThrough(new(DecompressionStream)('deflate'))).text()).then(eval)</script>`;
writeFileSync(`${work}/small.js`, small);
const square = code(starter);
console.log(`the reader packs to ${file.length} bytes, with ${Math.round(cells.repairs * 100)}% for repairs; the starter is ${starter.length} of 2953`);

/* Shorter names and no spaces or notes. The program is small, so this needn't be clever. */
function squash(js) {
  js = js.replace(/\/\*[^]*?\*\//g, "").replace(/\n\s*/g, "\n");
  const names = new Map(), letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ".split("");
  const strings = []; js = js.replace(/"[^"\n]*"/g, s => `\u0001${strings.push(s) - 1}\u0001`);
  for (const [, n] of js.matchAll(/(?:const|let|,)\s*([a-zA-Z]\w+)\s*=(?!=)/g)) if (!names.has(n)) names.set(n, "");
  for (const n of ["value", "x"]) names.delete(n);
  const used = new Set(js.match(/[A-Za-z_]\w*/g));
  const spare = letters.concat(letters.map(l => "$" + l)).filter(l => !used.has(l));
  for (const n of names.keys()) { const to = spare.shift(); js = js.replace(new RegExp(`(?<![.\\w$])${n}(?![\\w$])`, "g"), to); }
  js = js.replace(/\s*([-+*/%=<>!&|^?:;,(){}[\]])\s*/g, "$1").replace(/;}/g, "}").replace(/\n/g, "\n");
  return js.replace(/\u0001(\d+)\u0001/g, (_, i) => strings[i]).trim();
}
const bits = (rows, w) => { const step = (w + 7) >> 3, out = new Uint8Array(step * rows.length); rows.forEach((r, y) => r.forEach((on, x) => { if (on) out[y * step + (x >> 3)] |= 128 >> (x & 7); })); return out; };
const save = (name, rows, w) => writeFileSync(`${work}/${name}.pbm`, Buffer.concat([Buffer.from(`P4\n${w} ${rows.length}\n`), bits(rows, w)]));
save("starter", square, 177); save("block", cells.rows, cells.width); writeFileSync(`${work}/starter.txt`, starter);

const squeeze = b => new Uint8Array(deflateSync(b, { level: 9 }));
const back = ({ add, n, pw, ph, squeeze }) => {
  const W = pw * .24, H = ph * .24, dot = .54, one = 1.44; // points: the starter's squares are 1/50 inch, the big dots 1/133
  const images = [], draw = [], put = (rows, w, size, x, y) => {
    const i = images.length, at = add(`<</Type/XObject/Subtype/Image/Width ${w}/Height ${rows.length}/ImageMask true/BitsPerComponent 1/Decode[1 0]/Interpolate false/Filter/FlateDecode>>`, squeeze(bits(rows, w)));
    images.push(`/D${i} ${at} 0 R`); draw.push(`q 0 g ${n(w * size)} 0 0 ${n(rows.length * size)} ${n(x)} ${n(y)} cm /D${i} Do Q`);
  };
  const wide = cells.width * dot, tall = cells.height * dot, side = 177 * one, left = (W - wide) / 2, top = H - (H - tall - side - 18) / 2;
  put(square, 177, one, left, top - side); put(cells.rows, cells.width, dot, left, top - side - 18 - tall);
  const x = left + side + 20, line = (font, size, y, words) => draw.push(`BT /${font} ${size} Tf ${n(x)} ${n(top - y)} Td (${words.replace(/[()\\]/g, "\\$&")}) Tj ET`);
  line("F1", 20, 15, "No internet? Start here.");
  let y = 37;
  for (const [head, ...lines] of [
    ["1. Scan the square code with your camera.", "It isn't a link. It's a small program. Copy its text."],
    ["2. Paste it into your browser's address bar, and go.", "On Android, use Chrome. One button appears."],
    ["3. Photograph the big dots below.", "One or two close, sharp photos. They hold the reader,", "which then opens by itself."],
    ["4. Turn the page over, and photograph the small dots.", "Six to nine close photos. They hold the whole Bible."],
    ["5. Pass it on.", "Under \"Give it to someone\", your phone can now give", "the whole Bible away as one small file."],
  ]) { line("F1", 11, y, head); y += 13; for (const l of lines) { line("F2", 10, y, l); y += 12; } y += 6; }
  for (const l of ["If your camera won't show the text (many iPhones won't),", "use a code scanner app that can copy text, or ask someone", "to send you the file."]) { line("F2", 9, y, l); y += 11; }
  return { draw: draw.join("\n"), images: images.join(" ") };
};
for (const paper of ["letter", "a4"]) writeFileSync(`${folder}/the-whole-bible-no-internet-${paper}.pdf`, pdf([picture(front)], { paper, squeeze, back }));
