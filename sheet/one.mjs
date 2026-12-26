// Puts the whole reader in one file: node sheet/one.mjs FOLDER writes FOLDER/reader.html
import { readFileSync, writeFileSync } from "node:fs";
const at = process.argv[2] + "/", text = f => readFileSync(at + f, "utf8"), pack = f => readFileSync(at + f).toString("base64");
const part = (id, body) => `<script type="text/plain" id="part-${id}">${body}</script>\n`;
let page = text("index.html").replace('<link rel="icon" href="../icon.png">', "");
const parts = part("worker", text("worker.js")) + part("fast", pack("fast.wasm")) + part("plain", pack("plain.wasm"));
page = page.replace('<script src="paper.js"></script>\n', () => parts + "<script>\n" + text("paper.js") + "</script>\n");
// Links to files beside the page mean nothing in a file that travels alone.
page = page.replace(/href="(the-whole-bible[^"]*)"/g, 'href="https://baney75.github.io/power-in-the-blood/page/$1"');
writeFileSync(at + "reader.html", page);
