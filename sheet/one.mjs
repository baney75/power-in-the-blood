// Puts everything in one file: node sheet/one.mjs FOLDER ENGINE.wasm BIBLE.pw
// reader.html reads a printed page. holy-bible.html is the same with the whole Bible already in it.
import { readFileSync, writeFileSync } from "node:fs";
const [at, engine, bible] = process.argv.slice(2), text = f => readFileSync(at + "/" + f, "utf8");
const paper = text("paper.js"), { seven, unseven, sum, part, PARTS } = new Function(paper + "; return { seven, unseven, sum, part, PARTS };")();
const pack = f => { const b = new Uint8Array(readFileSync(f)), t = seven(b); if (Buffer.compare(Buffer.from(unseven(t)), Buffer.from(b))) throw Error(f + " doesn't come back the same"); return t; };
// Links to files beside the page mean nothing in a file that travels alone.
export const bare = text("index.html").replace('<link rel="icon" href="../icon.png">', "")
  .replace(/<!-- hosted -->.*?<!-- end -->/, "")
  .replace('<button id="mode" type="button">Light</button>', "")
  .replace('<link rel="stylesheet" href="../terminal.css">', "").replace(/<a class="crumb".*?<\/a>/, "")
  .replace('<script src="paper.js"></script>\n', () => "<script>\n" + paper + "</script>\n")
  .replace(/href="(the-whole-bible[^"]*)"/g, 'href="https://baney75.github.io/power-in-the-blood/page/$1"')
  .replace(PARTS, () => PARTS + part("worker", text("worker.js")));
const reader = bare.replace(PARTS, () => PARTS + part("engine", pack(engine)));
const b = new Uint8Array(readFileSync(bible)), whole = reader.replace(PARTS, () => PARTS + part("bible", pack(bible), sum(b)));
if (/[^\x00-\x7f]/.test(whole)) throw Error("not plain ASCII");
writeFileSync(at + "/reader.html", reader);
writeFileSync(at + "/holy-bible.html", whole);
