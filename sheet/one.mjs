// Puts everything in one file: node sheet/one.mjs FOLDER ENGINE.wasm BIBLE.pw
// reader.html reads a printed page. holy-bible.html is the same with the whole Bible already in it.
import { readFileSync, writeFileSync } from "node:fs";
const [at, engine, bible] = process.argv.slice(2), text = f => readFileSync(at + "/" + f, "utf8");
import { code } from "./back/code.mjs";
import { block } from "./back/block.mjs";
import { drawBack } from "./back/print.mjs";
// Strip indentation and whole source comment lines, before any Scripture, preformatted art or packed data.
const trimCss = s => s.replace(/<style>([\s\S]*?)<\/style>/g, (_, css) => "<style>" + css.replace(/\/\*[\s\S]*?\*\//g, "").replace(/\s*([{;,}])\s*/g, "$1").replace(/:\s+/g, ":").replace(/;}/g, "}").replace(/\n+/g, "").trim() + "</style>");
const trim = s => trimCss(s.replace(/^[ \t]*(?:\/\/.*|\/\*(?:(?!\*\/)[^])*\*\/)\n/gm,"").replace(/[ \t]+\/\/[^\n]*$/gm,"").replace(/^[ \t]+/gm,"").replace(/\n{2,}/g,"\n"));
const source = trim(text("index.html"));
const lang = source.includes("const EDITION = null;") ? "en" : JSON.parse(source.match(/^const EDITION = (.*);$/m)[1]).lang;
// Only the English reader offers the small URL QR. Every edition keeps the full offline QR.
const pdf = text("paper.js");
const layout = lang === "en" ? pdf : pdf.replace(/function square\(text\) \{[^]*?\n\}/, "function square(){return null}");
// The translated print guide is already part of each edition's mask.
const guide = lang === "en" ? drawBack : String(drawBack).replace(/  line\("F1", 17, 15, "Offline Bible[^]*?\n};/, '  throw Error("Missing guide");\n};');
const paper = trim(layout) + trim([code, block, guide].join("\n"));
writeFileSync(at + "/paper.js", paper);
const { seven, unseven, sum, part, PARTS } = new Function(paper + "; return { seven, unseven, sum, part, PARTS };")();
const pack = f => { const b = new Uint8Array(readFileSync(f)), t = seven(b); if (Buffer.compare(Buffer.from(unseven(t)), Buffer.from(b))) throw Error(f + " doesn't come back the same"); return t; };
// Links to files beside the page mean nothing in a file that travels alone.
const labels = {
  en:"Print a poster|Print|Chapter|From verse|To verse|Style|Landscape|Text only|New art|May print on several pages. Choose fewer verses for a poster.|Poster|Card|Image|Black & white|Format|Choose fewer verses or print a poster.",
  es:"Imprimir cartel|Imprimir|Capítulo|Desde el versículo|Hasta el versículo|Estilo|Paisaje|Solo texto|Cambiar dibujo|Puede ocupar varias páginas. Elige menos versículos para un cartel.|Cartel|Tarjeta|Imagen|Blanco y negro|Formato|Elige menos versículos o imprime un cartel.",
  fr:"Imprimer une affiche|Imprimer|Chapitre|Du verset|Au verset|Style|Paysage|Texte seul|Changer de dessin|Plusieurs pages possibles. Choisissez moins de versets pour une affiche.|Affiche|Carte|Image|Noir et blanc|Format|Choisissez moins de versets ou imprimez une affiche.",
  "zh-Hans":"打印经文海报|打印|整章|起始节|结束节|样式|山水|纯文字|换一幅画|可能需要多页。制作海报时请少选几节。|海报|卡片|图片|黑白|格式|请少选几节，或改用海报。",
  "zh-Hant":"列印經文海報|列印|整章|起始節|結束節|樣式|山水|純文字|換一幅畫|可能需要多頁。製作海報時請少選幾節。|海報|卡片|圖片|黑白|格式|請少選幾節，或改用海報。"
};
const ascii = values => JSON.stringify(values).replace(/[^\x00-\x7f]/g,c=>"\\u"+c.charCodeAt().toString(16).padStart(4,"0"));
const video = {
  "en":["Use a video", "Reading video", "Some dots are missing. Add another video or photos.", "Can't read this video. Try another or use photos.", "No dots found. Record closer to the screen.", "Filmed the screen? Choose video"],
  "es":["Usar un video", "Leyendo el video", "Faltan puntos. Agrega otro video o fotos.", "No se pudo leer el video. Prueba otro o usa fotos.", "No se ven puntos. Graba más cerca.", "¿Grabaste la pantalla? Elige el vídeo"],
  "fr":["Utiliser une vidéo", "Lecture de la vidéo", "Ajoutez une autre vidéo ou des photos.", "Vidéo illisible. Essayez une autre vidéo ou des photos.", "Aucun point détecté. Filmez de plus près.", "Écran filmé ? Choisissez la vidéo"],
  "zh-Hans":["使用视频", "正在读取视频", "还缺一些点。请添加视频或照片。", "视频无法读取。请换一个视频或使用照片。", "未找到点。请靠近拍摄。", "已录制屏幕画面？选择视频"],
  "zh-Hant":["使用影片", "正在讀取影片", "還缺一些點。請加入影片或照片。", "無法讀取影片。請換一段影片或使用照片。", "找不到點。請靠近拍攝。", "已錄下螢幕畫面？選擇影片"],
};
const words = ascii(labels[lang].split("|"));
const poster = trim(text("poster.html")).replace("/* labels */[]", () => words);
const local = lang === "en" ? source : source.replace(/^const NAMES = .*;$/m,"const NAMES = EDITION.books;");
// Keep just the chosen UI language in a standalone reader.
const reading=trim(text("reading.html")).replace(/^"?(es|fr|zh-Hans|zh-Hant)"?:\[.*$/gm,(row,id)=>id===lang?row:"");
const scan = local.replace("/* video */[]", () => ascii(video[lang])).replace("<!-- poster -->", () => poster).replace("<!-- reading -->", () => reading.replace("<!-- give -->", '<button id="giveOpen">Give</button>'));
writeFileSync(at + "/index.html", scan);
const standaloneTheme = '<style>:root[data-mode=light]{color-scheme:light;--paper:#fffaf0;--ink:#1f1914;--muted:#5c5247;--rule:#d6cab6;--bg:var(--paper);--fg:var(--ink);--dim:var(--muted);--line:var(--rule);--deep:#b52019;--red:#b52019;--gold:#80550b}:root[data-mode=dark]{color-scheme:dark;--bg:#101111;--fg:#f6f2e8;--dim:#b6b5ad;--red:#ff6258;--line:#323431;--gold:#ffc483}#mode{background:none;color:inherit;border:1px solid var(--line);border-radius:8px;padding:8px 12px;cursor:pointer;min-height:44px;width:auto;flex:none}main>#mode{float:right}@media print{#mode{display:none}}</style><script>(function(){var r=document.documentElement,b=document.getElementById("mode");function s(m){r.dataset.mode=m;b.textContent=m==="dark"?"Light":"Dark";var t=document.querySelector(\'meta[name="theme-color"]\');if(t)t.content=m==="dark"?"#101111":"#fffaf0"}var l=false;try{l=localStorage.pibMode==="light"}catch(e){}s(l?"light":"dark");b.onclick=function(){s(r.dataset.mode==="light"?"dark":"light");try{localStorage.pibMode=r.dataset.mode}catch(e){}dispatchEvent(new Event("theme"))}})();</script>';
export const bare = scan.replace('<link rel="icon" href="../icon.png">', "")
  .replace(/<!-- hosted -->.*?<!-- end -->/g, "")
  .replace('<button id="mode" type="button">Light</button>', m => m + standaloneTheme)
  .replace('<link rel="stylesheet" href="../terminal.css">', "").replace(/<a class="crumb".*?<\/a>/, "")
  .replace('<script src="paper.js"></script>\n', () => "<script>\n" + paper + "</script>\n")
  .replace(/href="(the-whole-bible[^"]*)"/g, 'href="https://blood.helives.dev/page/$1"')
  .replace(PARTS, () => PARTS + part("worker", trim(text("worker.js"))));
const reader = bare.replace(PARTS, () => PARTS + part("engine", pack(engine)));
const b = new Uint8Array(readFileSync(bible)), whole = reader.replace(PARTS, () => PARTS + part("bible", pack(bible), sum(b)));
if (/[^\x00-\x7f]/.test(whole)) throw Error("not plain ASCII");
writeFileSync(at + "/reader.html", reader);
writeFileSync(at + "/holy-bible.html", whole);
