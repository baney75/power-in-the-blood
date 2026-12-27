// Run after making the paper editions. A new worker is published whenever any file changes.
import {readFileSync, writeFileSync} from "node:fs";
import {createHash} from "node:crypto";
const root = "build/site/";
// Inline the switch so portable HTML files also work without the site.
const theme = readFileSync("web/theme.html", "utf8");
for (const file of ["home.html","read.html","boards/index.html","page/index.html","esp32/index.html","bluetooth/index.html"]) {
  const path = root + file;
  let html = readFileSync(path,"utf8");
  if (file === "bluetooth/index.html") html = html.replace('<link rel="stylesheet" href="../terminal.css">', () => "<style>" + readFileSync("web/terminal.css","utf8") + "</style>");
  writeFileSync(path, html.replace('<button id="mode" type="button">Light</button>', match => match + theme));
}
// The original worker refreshes "/" in place. Its response must remain a complete Bible
// even if this visit loses the network halfway through migration.
const original = readFileSync(root + "read.html", "utf8");
writeFileSync(root + "index.html", original.replace("<head>", `<head><script>
if (!navigator.serviceWorker?.controller) location.replace("home.html"+location.hash);
else fetch("home.html").then(r=>{if(r.ok)location.replace("home.html"+location.hash)}).catch(()=>{});
</script>`));
const files = ["home.html", "save.js", "terminal.css", "read.html", "manifest.json", "icon.png", "boards/", "bluetooth/", "page/",
  "page/paper.js", "page/worker.js", "page/fast.wasm", "page/plain.wasm", "page/reader.html",
  ...["letter", "a4"].map(size => "page/the-whole-bible-no-internet-" + size + ".pdf")];
const entries = files.map(path => {
  const bytes = readFileSync(root + path + (path.endsWith("/") ? "index.html" : ""));
  if (!bytes.length) throw Error(path);
  return [path, "sha256-" + createHash("sha256").update(bytes).digest("base64")];
});
writeFileSync(root + "sw.js", "const files = " + JSON.stringify(entries) + ";\n" + readFileSync("web/sw.js"));
