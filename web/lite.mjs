// Static HTML for browsers that can't run the interactive reader. Nothing is
// downloaded by a normal reader. Each visited file uses the usual pinned cache.
import {mkdirSync, readFileSync as read, writeFileSync} from "node:fs";
import {createHash} from "node:crypto";

const labels = {
  en:["Books","Plain text","English"], es:["Libros","Texto sencillo","Español"],
  fr:["Livres","Texte simple","Français"], "zh-Hans":["目录","纯文本","简体中文"],
  "zh-Hant":["目錄","純文字","繁體中文"]
};
const escape = s => s.replaceAll("&","&amp;").replaceAll("<","&lt;").replaceAll(">","&gt;");
const link = (url, text) => '<a href="'+url+'">'+escape(text)+'</a>';
const css = `body{font:20px/1.62 Georgia,serif;max-width:32em;margin:auto;padding:0 5% 2em;color:#24231f;background:#fffcf5;overflow-wrap:anywhere}
a{display:inline-block;padding:.55em .45em;color:#854024}a:focus{outline:3px solid}
nav,footer{font:1rem/1.6 system-ui,sans-serif;border-bottom:1px solid #8887;padding:.5em 0}
footer{border-top:1px solid #8887;border-bottom:0}h1,h2{font-weight:normal;line-height:1.3}
p{margin:.58em 0}sup{font:600 .63em system-ui,sans-serif;color:#854024}
@media(prefers-color-scheme:dark){body{color:#efece4;background:#141513}a,sup{color:#ffbb91}}`;

// Match the reader's Scripture view. Keep gaps in the original verse numbering.
function verses(chapter) {
  const lines = chapter.split("\n").filter(l=>!/^(s1|s2|ms|r|qa)\t/.test(l))
    .map(l=>l.startsWith("d\t") ? l.replace(/[^\x05\x06]/g,"") : l.slice(l.indexOf("\t")+1));
  const parts = lines.join(" ").replace(/\x01[^\x02]*\x02/g,"").replace(/[\x03\x04]/g,"")
    .split(/(?=[\x05\x06])/).filter(p=>/^[\x05\x06]/.test(p));
  if (!parts.length) throw Error("Missing verse markers");
  return parts.map((p,i)=>p[0]==="\x05" ? "<p><sup>"+(i+1)+"</sup> "+escape(p.slice(1).trim())+"</p>" : "").join("");
}

export async function lite(root, ids, optional) {
  const source = read("web/page/index.html","utf8");
  const counts = JSON.parse(source.match(/const COUNTS = (\[.*?\]);/)[1]);
  const names = JSON.parse(source.match(/const NAMES = .*?\|\| (\[.*?\]);/)[1]);
  const engine = await WebAssembly.compile(read("build/paper/engine.wasm"));
  for (const id of ids) {
    const spec = id==="en" ? {books:names,title:"Berean Standard Bible"} :
      JSON.parse(read("sheet/editions/"+id+".json"));
    const data = id==="en" ? read("sheet/bible.pw") : read("sheet/editions/"+id+".bin").subarray(2);
    const app = (await WebAssembly.instantiate(engine,{env:{tell(){}}})).exports;
    app._initialize();
    const at = app.take(data.length);
    new Uint8Array(app.memory.buffer).set(data,at);
    const text = app.words(at,data.length);
    if (!text) throw Error("Invalid edition "+id);
    const bytes = Buffer.from(app.memory.buffer,text,app.words_size());
    if (id!=="en" && createHash("sha256").update(bytes).digest("hex")!==spec.decoded)
      throw Error("Unexpected edition "+id);
    const chapters = new TextDecoder("utf-8",{fatal:true}).decode(bytes).split("\x07");
    if (chapters.pop()!=="" || chapters.length!==1189 || counts.length!==66 || spec.books.length!==66)
      throw Error("Incomplete Bible "+id);
    const dir = "lite/"+id+"/", books = labels[id][0];
    mkdirSync(root+dir,{recursive:true});
    function page(file,title,body) {
      const html = '<!doctype html><html lang="'+id+'"><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1">'+
        '<meta name=referrer content=no-referrer><title>'+escape(title+" · "+spec.title)+'</title><style>'+css+'</style><body>'+body+'</body></html>';
      if (Buffer.byteLength(html)>81920) throw Error("Oversize reading page "+dir+file);
      writeFileSync(root+dir+file,html);
      optional.push([dir+file,"sha256-"+createHash("sha256").update(html).digest("base64")]);
    }
    let n=0, index="<h1>"+escape(spec.title)+"</h1>";
    const pages=[];
    for (const [b,name] of spec.books.entries()) {
      index+="<h2>"+escape(name)+"</h2>";
      let group;
      for(let c=1;c<=counts[b];c++) {
        const title=name+" "+c;
        const part='<h2 id="c'+c+'">'+escape(title)+'</h2>'+verses(chapters[n++]);
        if(!group || (b===42 && c===2) || Buffer.byteLength(group.body+part)>72000) {
          group={file:b+(c===1?"":"-"+c)+".html",title,body:""};
          pages.push(group);
        }
        index+=link(group.file+"#c"+c,String(c))+" ";
        group.body+=part;
        group.last = {title,url:group.file+"#c"+c};
      }
    }
    if(n!==chapters.length) throw Error("Wrong chapter count");
    const languages=ids.map(key=>link("../"+key+"/books.html",labels[key][2])).join(" ");
    page("books.html",books,"<nav>"+link("../../home.html","⌂")+" "+languages+"</nav>"+index);
    pages.forEach(({file,title,body},i)=>{
      const prev=pages[i-1], next=pages[i+1];
      const nav=(prev?link(prev.last.url,"‹ "+prev.last.title):"")+" "+link("books.html",books)+" "+
        (next?link(next.file,next.title+" ›"):"");
      page(file,title,"<nav>"+nav+"</nav>"+body+"<footer>"+nav+"<br>"+escape(spec.title)+"</footer>");
    });
  }
}

// Run before the large inline payload. Never redirect local copies, the QR
// reader, or a chapter that has already opened. Slow transfers have no deadline.
export function guard(html,id,terminal=false) {
  const url=(id==="en"?"":"../../")+"lite/"+id+"/42.html";
  const anchor='<a id="simple" href="'+url+'">'+labels[id][1]+' →</a>';
  const test=terminal?'document.getElementById("simple")&&/\\/read\\.html$/.test(location.pathname)':'!window.__pibReady&&(document.body.getAttribute("data-now")==="open"||document.body.getAttribute("data-now")==="read")';
  const missing='!window.WebAssembly||!window.TextDecoder'+(terminal?'':'||!window.Worker||!window.DecompressionStream');
  const script=`<script>
function plainReader(){
 if(!(${test})||!/^https?:$/.test(location.protocol))return;
 var a=document.getElementById("simple");
 if(navigator.onLine!==false)location.replace(a.href);
 else if(window.fetch)fetch(a.href).then(function(r){if(r.ok&&(${test}))location.replace(a.href)},function(){});
}
if(${missing})plainReader();
else addEventListener("error",plainReader);
</script>`;
  if(terminal) {
    // The first painted terminal frame removes the entire opening, including the fallback.
    const guarded = html.replace('<a href="">Retry</a>', match=>anchor+match)
      .replace('<div id="tools"',()=>script+'<div id="tools"')
      .replace('}).catch(failed);','}).catch(()=>{ failed(); plainReader(); });');
    const opening=guarded.slice(guarded.indexOf('<main id="opening">'),guarded.indexOf('</main>'));
    if (!opening.includes(anchor) || !guarded.includes(script) ||
        !guarded.includes('failed(); plainReader();') || !guarded.includes('opening.remove();'))
      throw Error("Missing terminal startup hooks");
    return guarded;
  }
  const result = html.replace(/<noscript>.*?<\/noscript>/s,"")
    .replace("</article>",()=>anchor+"</article>"+script)
    .replace('readingBar($, EDITION); chapter();','readingBar($, EDITION); chapter(); window.__pibReady=1; removeEventListener("error",plainReader); plainReader=function(){};')
    .replace('const w = new Worker(url);','const w = new Worker(url); if(w.addEventListener)w.addEventListener("error",plainReader);')
    .replace('m.kind === "trouble") {','m.kind === "trouble") { plainReader();')
    .replace('})();\n$("photos").onclick', '})().catch(plainReader);\n$("photos").onclick');
  if (!result.includes("catch(plainReader)") || !result.includes("plainReader=function(){}") ||
      !result.includes('if(w.addEventListener)w.addEventListener("error",plainReader);') || !result.includes('m.kind === "trouble") { plainReader();') || !result.slice(0,16000).includes('id="simple"'))
    throw Error("Missing reader startup hooks");
  return result;
}
