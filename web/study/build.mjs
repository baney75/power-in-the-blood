// The printed reader and camera starter never need this web-only study layer.
import {readFileSync as read, writeFileSync as write} from "node:fs";
import {guard} from "../lite.mjs";
import {createHash} from "node:crypto";

// The complete decoded chapter is the source of truth. test_first.py compares each verse.
const john = {
  "en": [
    "John",
    "In the beginning was the Word, and the Word was with God, and the Word was God.",
    "He was with God in the beginning.",
    "Through Him all things were made, and without Him nothing was made that has been made."
  ],
  "es": [
    "Juan",
    "EN el principio era el Verbo, y el Verbo era con Dios, y el Verbo era Dios.",
    "Este era en el principio con Dios.",
    "Todas las cosas por él fueron hechas; y sin él nada de lo que es hecho, fué hecho."
  ],
  "fr": [
    "Jean",
    "Au commencement était la Parole, et la Parole était avec Dieu, et la Parole était Dieu.",
    "Elle était au commencement avec Dieu.",
    "Toutes choses ont été faites par elle, et rien de ce qui a été fait n’a été fait sans elle."
  ],
  "zh-Hans": [
    "约翰福音",
    "太初有道，道与　神同在，道就是　神。",
    "这道太初与　神同在。",
    "万物是借着他造的；凡被造的，没有一样不是借着他造的。"
  ],
  "zh-Hant": [
    "約翰福音",
    "太初有道，道與上帝同在，道就是上帝。",
    "這道太初與上帝同在。",
    "萬物是藉着他造的；凡被造的，沒有一樣不是藉着他造的。"
  ]
};
function opening(html,id) {
  const [book,...text] = john[id], title = book+" 1";
  const first = '<style>body[data-now=open] main>#mode{display:none}</style><article id="preface" style="text-align:left;font:21px/1.6 Georgia,serif;margin-bottom:1.5em">'+
    '<b>'+title+'</b><div style="margin-top:1em">'+text.map((v,i)=>'<sup>'+(i+1)+'</sup> '+v).join(" ")+'</div></article>';
  return html.replace('lang="en"', 'lang="'+id+'"')
    .replace(/<title>.*?<\/title>/, '<title>'+title+'</title>')
    .replace('data-now="start"', 'data-now="open"')
    .replace("That's all of it. Opening the Bible.", "Opening the Bible")
    .replace('<section id="open">', '<section id="open">'+first)
    .replace("readingBar($, EDITION); chapter();", `readingBar($, EDITION); chapter();
if(location.hash==="#find")$("find").click();`)
    .replace("</body>", `<script>addEventListener("keydown",e=>{
if(e.key==="/"&&!e.isComposing&&!e.ctrlKey&&!e.metaKey&&!e.altKey&&e.target===document.body&&document.body.dataset.now==="read"&&!document.querySelector("dialog[open]")){
e.preventDefault();document.getElementById("find").click()}
})</script></body>`);
}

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
    // The offline Share action reproduces the portable build, without site-only code.
    if (id === "en") write("build/paper/portable.sha256",hash(html).toString("hex"));
    const page = guard(opening(html,id),id);
    if (!page.slice(0,15500).includes('id="preface"') || !page.includes('location.hash==="#find"'))
      throw Error("Missing opening passage");
    write(path,page.replace("</body>", () => loader+"</body>"));
    overhead += loader.length;
  }
  if (overhead > 149000) throw Error("Study layer is too large");
  console.log("Study script and all loader bytes:",overhead);
}
