// Checks the words on the page against the program's own: node sheet/check.mjs READER.wasm BIBLE.pw ALL.txt
import { readFileSync } from "node:fs";
const [wasm, file, all] = process.argv.slice(2).map(f => readFileSync(f));
const app = (await WebAssembly.instantiate(wasm, { env: { tell() {} } })).instance.exports;
app._initialize();
const at = app.take(file.length);
new Uint8Array(app.memory.buffer).set(file, at);
const text = app.words(at, file.length);
if (!text) { console.log("The page's file didn't open"); process.exit(1); }
const words = Buffer.from(app.memory.buffer, text, app.words_size()).toString();
let verse, verses = 0, red = 0, notes = 0;
const plain = words.split("\x07").slice(0, 1189).map(c => {
  verse = 0;
  notes += c.split("\x01").length - 1;
  red += c.split("\x03").length - 1;
  return c.replace(/\x01[^\x02]*\x02/g, "").replace(/[\x03\x04]/g, "").replace(/(^|\n)[a-z]+\d?\t/g, "\n")
    .replace(/[\x05\x06]/g, x => { verse++; if (x === "\x06") return ""; verses++; return verse + " "; });
});
// `pib all` puts the chapter's name on a line of its own above each chapter; the page has only the chapters.
const name = /^(?:[1-3] )?[A-Z][A-Za-z ]*?(?: \d+)?$/;
const want = all.toString().split(/\s+/).join(" ").trim();
let from = 0;
const squash = s => s.split(/\s+/).join(" ").trim();
for (let i = 0; i < plain.length; i++) {
  const c = squash(plain[i]), found = want.indexOf(c, from), title = want.slice(from, found).trim();
  if (found < 0 || !name.test(title)) { console.log(`Chapter ${i + 1} is different`, JSON.stringify(title.slice(0, 80)), c.slice(0, 80)); process.exit(1); }
  from = found + c.length;
}
if (plain.length !== 1189 || want.slice(from).trim()) { console.log("Something is missing at the end"); process.exit(1); }
console.log(`The page says the same: ${plain.length} chapters, ${verses} verses, ${red} red-letter spans, ${notes} footnotes`);
