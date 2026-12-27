// Run after making the paper editions. A new worker is published whenever any file changes.
import {readFileSync, writeFileSync} from "node:fs";
import {createHash} from "node:crypto";
const root = "build/site/";
const integrity = bytes => "sha256-" + createHash("sha256").update(bytes).digest("base64");
const portable = readFileSync(root + "holy-bible.html");
// Inline the switch so portable HTML files also work without the site.
const theme = readFileSync("web/theme.html", "utf8");
for (const file of ["home.html","read.html","boards/index.html","page/index.html","esp32/index.html","bluetooth/index.html"]) {
  const path = root + file;
  let html = readFileSync(path,"utf8");
  if (file === "read.html") html = html.replace("@BIBLE_HASH@", integrity(portable)).replace("@BIBLE_SIZE@", portable.length);
  if (file === "bluetooth/index.html") html = html.replace("<!-- reading -->", () => readFileSync("web/page/reading.html", "utf8")).replace('<link rel="stylesheet" href="../terminal.css">', () => "<style>" + readFileSync("web/terminal.css","utf8") + "</style>");
  writeFileSync(path, html.replace('<button id="mode" type="button">Light</button>', match => match + theme));
}
// The original worker refreshes "/" in place. Its response must remain a complete Bible
// even if this visit loses the network halfway through migration.
const original = readFileSync(root + "read.html", "utf8");
writeFileSync(root + "index.html", original.replace("<head>", `<head><script>
if (!navigator.serviceWorker?.controller) location.replace("home.html"+location.hash);

</script>`));
writeFileSync(root+"icon-192.png", readFileSync("web/icon-192.png"));
const files = ["icon-192.png", "home.html", "save.js", "terminal.css", "read.html", "manifest.json", "icon.png", "boards/", "bluetooth/", "page/",
  "holy-bible.html", "page/paper.js", "page/worker.js", "page/fast.wasm", "page/plain.wasm", "page/reader.html",
  ...["letter", "a4"].map(size => "page/the-whole-bible-no-internet-" + size + ".pdf")];
const entries = files.map(path => {
  const bytes = readFileSync(root + path + (path.endsWith("/") ? "index.html" : ""));
  if (!bytes.length) throw Error(path);
  return [path, integrity(bytes)];
});
// Both sheets embed the same images. Only ship the different page commands twice.
const pdf = size => readFileSync(root + "page/the-whole-bible-no-internet-" + size + ".pdf");
const letter = pdf("letter"), a4 = pdf("a4"), parts = [];
let offset = 0, reused = 0;
for (const match of a4.toString("latin1").matchAll(/\nstream\n([\s\S]*?)\nendstream/g)) {
  const start = match.index + 8, end = start + match[1].length;
  if (end - start < 1024) continue;
  const at = letter.indexOf(a4.subarray(start,end));
  if (at < 0) continue;
  parts.push(a4.subarray(offset,start).toString("base64"), [at, end-start]);
  reused += end-start;
  offset = end;
}
parts.push(a4.subarray(offset).toString("base64"));
if (reused - JSON.stringify(parts).length < 920000) throw Error("Excess paper download");
writeFileSync(root + "sw.js", "const files = " + JSON.stringify(entries) + ";\n" + "const a4Parts = " + JSON.stringify(parts) + ";\n" + readFileSync("web/sw.js"));
