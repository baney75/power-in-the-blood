// Puts everything in one file: node sheet/one.mjs FOLDER ENGINE.wasm BIBLE.pw
// reader.html reads a printed page. holy-bible.html is the same with the whole Bible already in it.
import { readFileSync, writeFileSync } from "node:fs";
const [at, engine, bible] = process.argv.slice(2), text = f => readFileSync(at + "/" + f, "utf8");
import { code } from "./back/code.mjs";
import { block } from "./back/block.mjs";
import { drawBack } from "./back/print.mjs";
const paper = text("paper.js") + [code, block, drawBack].join("\n");
writeFileSync(at + "/paper.js", paper);
const { seven, unseven, sum, part, PARTS } = new Function(paper + "; return { seven, unseven, sum, part, PARTS };")();
const pack = f => { const b = new Uint8Array(readFileSync(f)), t = seven(b); if (Buffer.compare(Buffer.from(unseven(t)), Buffer.from(b))) throw Error(f + " doesn't come back the same"); return t; };
// Links to files beside the page mean nothing in a file that travels alone.
const scan = text("index.html").replace("<!-- reading -->", () => text("reading.html").replace("<!-- give -->", '<button id="giveOpen">Give</button>'));
writeFileSync(at + "/index.html", scan);
export const bare = scan.replace('<link rel="icon" href="../icon.png">', "")
  .replace(/<!-- hosted -->.*?<!-- end -->/g, "")
  .replace('<button id="mode" type="button">Light</button>', m => m + readFileSync(new URL("../web/theme.html", import.meta.url), "utf8").replace("☀ Light","Light").replace("☾ Dark","Dark"))
  .replace('<link rel="stylesheet" href="../terminal.css">', "").replace(/<a class="crumb".*?<\/a>/, "")
  .replace('<script src="paper.js"></script>\n', () => "<script>\n" + paper + "</script>\n")
  .replace(/href="(the-whole-bible[^"]*)"/g, 'href="https://baney75.github.io/power-in-the-blood/page/$1"')
  .replace(PARTS, () => PARTS + part("worker", text("worker.js")));
const reader = bare.replace(PARTS, () => PARTS + part("engine", pack(engine)));
const b = new Uint8Array(readFileSync(bible)), whole = reader.replace(PARTS, () => PARTS + part("bible", pack(bible), sum(b)));
if (/[^\x00-\x7f]/.test(whole)) throw Error("not plain ASCII");
writeFileSync(at + "/reader.html", reader);
writeFileSync(at + "/holy-bible.html", whole);
