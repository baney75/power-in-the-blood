// The printed reader and camera starter never need this web-only study layer.
import {readFileSync as read, writeFileSync as write} from "node:fs";
import {createHash} from "node:crypto";

export function study(root, ids) {
  const hash = data => createHash("sha256").update(data).digest();
  const links = read("web/study/links.txt","ascii").trimEnd();
  if (hash(links).toString("hex") !== "5d80f9882bcecaf1de7ae4f4d5fbebf1cdd6a64ac97e9cd4d55540f02a9892a2")
    throw Error("Review the cross-reference source before updating");
  const editions = {};
  for (const id of ids) {
    const file = id === "en" ? "sheet/bible.pw" : "sheet/editions/"+id+".bin";
    const title = id === "en" ? "Berean Standard Bible" : JSON.parse(read(file.replace(".bin",".json"))).title;
    editions[id] = [title,hash(read(file)).toString("hex")];
  }
  const script = read("web/study.js","utf8").replace("/* links */0", () => JSON.stringify(links))
    .replace("/* editions */0", () => JSON.stringify(editions));
  let overhead = Buffer.byteLength(script);
  write(root+"study.js",script);
  for(const id of ids) {
    const path = root+(id === "en" ? "" : "editions/"+id+"/")+"holy-bible.html";
    const html = read(path,"utf8");
    const loader = '<script>if(location.hash==="#study"&&/^https?:$/.test(location.protocol)){' +
      'const s=document.createElement("script");s.src="'+(id==="en"?"":"../../")+'study.js";' +
      's.integrity="sha256-'+hash(script).toString("base64")+'";document.head.append(s)}</script>';
    if (!html.includes("</body>") || html.includes('s.src="study.js"')) throw Error("Expected a fresh reader");
    write(path,html.replace("</body>", () => loader+"</body>"));
    overhead += loader.length;
  }
  if (overhead > 149000) throw Error("Study layer is too large");
  console.log("Study script and all loader bytes:",overhead);
}
