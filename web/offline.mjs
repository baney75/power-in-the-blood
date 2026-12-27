// Run after making the paper editions. A new worker is published whenever any file changes.
import {readFileSync, writeFileSync, readdirSync} from "node:fs";
import {lite,guard} from "./lite.mjs";
import {study} from "./study/build.mjs";
import {createHash} from "node:crypto";
const root = "build/site/";
const integrity = bytes => "sha256-" + createHash("sha256").update(bytes).digest("base64");
// Read offsets from our PDF writer once so the phone never has to parse a PDF.
const editions = {}, optional = [];
const ids = ["en", ...readdirSync("sheet/editions").filter(f => f.endsWith(".json")).sort().map(f => f.slice(0,-5))];
study(root, ids);
await lite(root, ids, optional);
for (const id of ids) {
  editions[id] = {};
  const html = (id === "en" ? "" : "editions/" + id + "/") + "holy-bible.html";
  const data = readFileSync(root + html);
  if (data.length >= 1000000) throw Error(html);
  editions[id].reader = [html, integrity(data), data.length];
  if (id !== "en") optional.push([html, editions[id].reader[1]]);
  for (const size of ["letter", "a4"]) {
    const url = (id === "en" ? "page/" : "editions/" + id + "/") + "the-whole-bible-no-internet-" + size + ".pdf";
    const file = readFileSync(root + url);
    const offsets = [0, ...Array.from(file.toString("latin1").matchAll(/^(\d{10}) 00000 n /gm), m => +m[1])];
    if (![13,14].includes(offsets.length) || ![7,offsets.length-2].every(i => file.subarray(offsets[i], offsets[i]+40).toString().includes("/Type/Page/Parent 2 0 R")))
      throw Error("Unexpected duplex layout: " + url);
    editions[id][size] = [url, integrity(file), offsets];
    if (id !== "en") optional.push([url, editions[id][size][1]]);
  }
}
writeFileSync(root+"editions.js", readFileSync("web/editions.js","utf8").replace("/* catalogue */ {}",JSON.stringify(editions)));
const scripts = ["languages.js", "signal.js", "modem.js", "sound.js"];
for (const script of scripts) writeFileSync(root+script, readFileSync("web/"+script));
const portable = readFileSync(root + "holy-bible.html");
// Inline the switch so portable HTML files also work without the site.
const theme = readFileSync("web/theme.html", "utf8");
for (const file of ["home.html","read.html","boards/index.html","page/index.html","esp32/index.html","bluetooth/index.html"]) {
  const path = root + file;
  let html = readFileSync(path,"utf8");
  if (file === "read.html") html = html.replace("@BIBLE_HASH@", integrity(portable)).replace("@BIBLE_SIZE@", portable.length);
  if (file === "bluetooth/index.html") html = html.replace("<!-- reading -->", () => readFileSync("web/page/reading.html", "utf8")).replace('<link rel="stylesheet" href="../terminal.css">', () => "<style>" + readFileSync("web/terminal.css","utf8") + "</style>");
  html = html.replace('<button id="mode" type="button">Light</button>', match => match + theme);
  if (file === "read.html") {
    html=guard(html,"en",true);
    // Store just the public shell. The inline script already contains the entire terminal.
    const start=html.lastIndexOf("<script>"), end=html.lastIndexOf("</script>");
    if(start<0 || end<start || !html.slice(start,end).includes("/* frame */null")) throw Error("Invalid terminal shell");
    const frame=JSON.stringify([html.slice(0,start+8),html.slice(end)]).replaceAll("<","\\u003c");
    html=html.replace("/* frame */null",()=>frame);
  }
  writeFileSync(path, html);
}
// The original worker refreshes "/" in place. Its response must remain a complete Bible
// even if this visit loses the network halfway through migration.
const original = readFileSync(root + "read.html", "utf8");
writeFileSync(root + "index.html", original.replace("<head>", `<head><noscript><meta http-equiv="refresh" content="0;url=home.html"></noscript><script>
if (!navigator.serviceWorker || !navigator.serviceWorker.controller) location.replace("home.html"+location.hash);

</script>`));
const files = ["home.html", "study.js", "editions.js", ...scripts, "save.js", "terminal.css", "read.html", "manifest.json", "icon.png", "boards/", "bluetooth/", "page/",
  "holy-bible.html", "page/paper.js", "page/worker.js", "page/fast.wasm", "page/plain.wasm", "page/reader.html",
  ...["letter", "a4"].map(size => "page/the-whole-bible-no-internet-" + size + ".pdf")];
const entries = files.map(path => {
  const bytes = readFileSync(root + path + (path.endsWith("/") ? "index.html" : ""));
  if (!bytes.length) throw Error(path);
  return [path, integrity(bytes)];
});
writeFileSync(root + "sw.js", "const files = " + JSON.stringify(entries) + ", optional = " + JSON.stringify(optional) + ";\n" + readFileSync("web/sw.js"));
