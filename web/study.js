// Runs only when the user opens Study on the hosted or saved site.
(() => {
"use strict";
const links = /* links */0, editions = /* editions */0;
const lang = EDITION ? EDITION.lang : "en", root = new URL(".",document.currentScript.src);
const t = s => s.split("|")[["en","es","fr","zh-Hans","zh-Hant"].indexOf(lang)];
const study = t("Study|Estudiar|Étudier|研读|研讀");
const missing = t("Not numbered here|Sin número en esta versión|Absent de cette version|本译本未列此节|本譯本未列此節");
const other = t("Compare|Comparar|Comparer|对照|對照");
const again = t("Unavailable. Try again.|No disponible. Reintenta.|Indisponible. Réessayez.|无法读取，请重试。|無法讀取，請重試。");
const notes = {
  "1.1.1":["H1254","bara","Create|Crear|Créer|创造|創造","ברא"],
  "19.23.1":["H7462","ra'ah","Shepherd|Pastorear|Faire paître|牧养|牧養","רעה"],
  "19.119.105":["H5216","ner","Lamp|Lámpara|Lampe|灯|燈","נר"],
  "20.3.5":["H982","batach","Trust|Confiar|Se confier|倚靠|倚靠","בטח"],
  "23.53.5":["H7965","shalom","Peace, well-being|Paz, bienestar|Paix, bien-être|平安|平安","שלום"],
  "27.3.17":["H7804","shezab","Rescue|Librar|Délivrer|拯救|拯救","שזב"],
  "40.28.19":["G3100","matheteuo","Make disciples|Hacer discípulos|Faire des disciples|使人作门徒|使人作門徒","μαθητεύω"],
  "41.5.41":["G5008","talitha","Little girl|Niña|Jeune fille|小女孩|小女孩","ταλιθά"],
  "43.1.1":["G3056","logos","Word|Verbo|Parole|道|道","λόγος"],
  "43.3.16":["G25","agapao","To love|Amar|Aimer|爱|愛","ἀγαπάω"],
  "44.2.42":["G2842","koinonia","Fellowship|Comunión|Communion|团契|團契","κοινωνία"],
  "45.3.25":["G2435","hilasterion","Means of atonement|Propiciación|Expiation|挽回祭|挽回祭","ἱλαστήριον"],
  "45.8.1":["G2631","katakrima","Condemnation|Condenación|Condamnation|定罪|定罪","κατάκριμα"],
  "46.13.4":["G3114","makrothymeo","Be patient|Ser paciente|Être patient|忍耐|忍耐","μακροθυμέω"],
  "49.2.8":["G5485","charis","Grace|Gracia|Grâce|恩典|恩典","χάρις"],
  "55.2.2":["G3908","paratithemi","Entrust|Encomendar|Confier|交托|交託","παρατίθημι"],
  "58.9.22":["G859","aphesis","Forgiveness|Perdón|Pardon|赦免|赦免","ἄφεσις"],
  "62.1.7":["G129","haima","Blood|Sangre|Sang|血|血","αἷμα"]
};
function number(i) {
  return (links.charCodeAt(i*3)-48)*1024+(links.charCodeAt(i*3+1)-48)*32+links.charCodeAt(i*3+2)-48;
}
function related(n,v) {
  if (v < 1 || v > number(n+1)-number(n)) return [];
  const at = number(n)+v-1, result = new Set();
  const add = i => { if (i>=0 && i<number(1189) && i!==at) result.add(i); };
  add(number(1190+at)-1);
  for(let i=0;i<number(1189) && result.size<5;i++) if(number(1190+i)===at+1) add(i);
  return [...result].map(i=>{ let j=0; while(number(j+1)<=i) j++; return [j,1+i-number(j)]; });
}
function reference(n,v) {
  const [b,ch]=where(n);
  return title(b,ch)+(COUNTS[b]===1?" ":":")+v;
}
function textAt(data,n,v) {
  const line=data[n].split("\n").filter(s=>! /^(s1|s2|ms|r|d|qa)\t/.test(s))
    .map(s=>s.slice(s.indexOf("\t")+1)).join(" ").replace(/\x01[^\x02]*\x02/g,"").replace(/[\x03\x04]/g,"");
  const verse=line.split(/(?=[\x05\x06])/).filter(s=>s[0]==="\x05"||s[0]==="\x06")[v-1];
  return verse && verse[0]==="\x05" ? verse.slice(1).trim() : "";
}
let current, cache;
async function compare(id, job) {
  if (cache && cache.id===id) return cache.data;
  const url = new URL(id==="en"?"holy-bible.html":"editions/"+id+"/holy-bible.html",root);
  const response = await fetch(url,{redirect:"error",signal:job.signal});
  if(response.status!==200 || !response.body) throw Error();
  const reader=response.body.getReader(), target=new Uint8Array(999999);
  let used=0;
  for(;;) {
    const {done,value}=await reader.read();
    if(done) break;
    if(used+value.length>target.length) { await reader.cancel(); throw Error(); }
    target.set(value,used); used+=value.length;
  }
  const match=/<script type="text\/plain" id="part-bible" data-sum="\d+">([^<]+)<\/script>/.exec(new TextDecoder().decode(target.subarray(0,used)));
  if(!match) throw Error();
  const raw=unseven(match[1]);
  const digest=new Uint8Array(await crypto.subtle.digest("SHA-256",raw));
  if(job.signal.aborted || Array.from(digest,b=>b.toString(16).padStart(2,"0")).join("")!==editions[id][1]) throw Error();
  cache=null;
  const data=await new Promise((resolve,reject)=>{
    const w=newWorker();
    function end(text){w.terminate();job.signal.removeEventListener("abort",abort);text?resolve(text.split("\x07")):reject(Error());}
    const abort=()=>end();
    job.signal.addEventListener("abort",abort,{once:true});
    w.onerror=abort;
    w.onmessage=({data:m})=>{
      if(m.kind==="words") end(m.text);
      if(m.kind==="strange"||m.kind==="trouble") abort();
      if(m.kind==="opening" && current===job) status.textContent=Math.round(m.part*100)+"%";
    };
    w.postMessage({kind:"open",file:id==="en"?raw:raw.subarray(2)});
  });
  if(job.signal.aborted) throw Error();
  cache={id,data};
  return data;
}
const modal=make("dialog"), status=make("p"), body=make("div"), stack=[];
modal.id="study";modal.setAttribute("aria-label",study);
const style=make("style","",`
#study{color:var(--fg);background:var(--bg);border:1px solid var(--line);border-radius:14px;width:min(44em,96vw);max-height:92vh;max-height:92dvh;overflow:auto;padding:0 16px 12px;overflow-wrap:anywhere;font:15px/1.45 system-ui}
#study::backdrop{background:#0009}
#study h3{margin:12px 0 4px;color:var(--dim);font:500 14px/1.4 system-ui}
#study p{font:19px/1.55 Georgia,serif;margin:6px 0 12px}
#study .actions{display:flex;gap:6px;flex-wrap:wrap;align-items:center}
#study header{position:sticky;top:0;padding:8px 0;background:var(--bg);border-bottom:1px solid var(--line);z-index:1}
#study header strong{font:600 20px Georgia,serif;flex:1}
body[data-now=read] dialog#study button,#read #turn #studyOpen{font:500 15px system-ui;color:var(--fg);border:1px solid var(--line);border-radius:9px;min-width:44px;min-height:44px;width:auto;background:none;padding:6px 11px}
body[data-now=read] dialog#study button:is(:hover,[aria-pressed=true]){border-color:var(--red);color:var(--red)}
#study small{display:block;color:var(--dim);margin:12px 0 4px}
#study .columns{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,245px),1fr));gap:0 18px}
#study p:empty{display:none}
#study select{width:100%;max-width:100%;height:44px;padding:0 9px;font:16px system-ui;border-radius:9px;margin:10px 0 4px}
#study select:valid{border-color:var(--red)}
#study .columns>*{min-width:0}
body[data-now=read] dialog#study .refs button{border:0;padding:4px 6px;text-decoration:underline;text-decoration-color:var(--dim);text-underline-offset:4px}
#text sup[role]{cursor:pointer;padding:8px 7px;margin:-3px;text-decoration:underline;text-underline-offset:3px}
#read #turn #studyOpen{flex:none;margin:auto;text-align:center}
#study svg{margin:0 auto;width:19px;height:19px;filter:none}
#study form{margin-top:8px}
#study input{flex:1;min-width:6em;height:44px;font:16px system-ui}
#study>div>button{margin-top:14px}
`);
function button(name,fn) {const b=make("button","",name);b.onclick=fn;return b;}
const backButton=button("←",()=>display(...stack.pop()));
const closeButton=button("×",()=>modal.close()), heading=make("strong"), header=make("header","actions");
backButton.setAttribute("aria-label",t("Back|Volver|Retour|返回|返回"));
closeButton.setAttribute("aria-label",t("Close|Cerrar|Fermer|关闭|關閉"));
const lookup = button("",()=>{
  const form=body.querySelector("form");
  form.hidden=!form.hidden;
  lookup.setAttribute("aria-expanded",!form.hidden);
  if(!form.hidden) { modal.scrollTop=0; form.firstChild.focus(); }
});
lookup.setAttribute("aria-label",t("Verse or words|Versículo o palabras|Verset ou mots|经文或词语|經文或詞語"));

header.append(backButton,heading,lookup,closeButton);modal.append(header,body);document.body.append(style,modal);
status.setAttribute("role","status");
function stop() { if(current) current.abort();current=null; }
modal.onclose=()=>{ stop();stack.length=0; };
function display(n,v) {
  stop();backButton.hidden=!stack.length;lookup.setAttribute("aria-expanded","false");
  const [b,ch]=where(n), ref=reference(n,v);
  heading.textContent=ref;
  const cols=make("div","columns"), original=make("div"), parallel=make("div");
  original.append(make("h3","",editions[lang][0]),make("p","",textAt(chapters,n,v)||missing));
  cols.append(original);fill(body,cols);
  const note=notes[[b+1,ch,v].join(".")];
  if(note) {
    const language=["H7804","G5008"].includes(note[0])?"Aramaic|Arameo|Araméen|亚兰语|亞蘭語":
      note[0][0]==="H"?"Hebrew|Hebreo|Hébreu|希伯来语|希伯來語":"Greek|Griego|Grec|希腊语|希臘語";
    body.append(make("h3","",t(language)+" · "+note[0]),make("p","",note[3]+" · "+note[1]+" · "+t(note[2])));
  }
  function follow(i,j) {
    if(stack.length>=50)stack.shift();
    stack.push([n,v]);display(i,j);
  }
  const refs=make("div","actions refs");
  for(const [i,j] of related(n,v)) if(textAt(chapters,i,j))
    refs.append(button(reference(i,j),()=>follow(i,j)));
  if(refs.childElementCount) body.append(make("h3","",t("Related verses|Referencias|Renvois|串珠|串珠")),refs);
  const choices=make("select"), feedback=make("div");
  choices.required=true;choices.setAttribute("aria-label",other);choices.add(new Option(other,""));
  let selected=[];
  try { selected=localStorage.getItem(root.pathname+"pibEditions").split(","); } catch {}
  for(const id of Object.keys(editions)) if(id!==lang && selected.includes(id)) choices.add(new Option(editions[id][0],id));
  if(choices.length>1) {
    parallel.append(choices,feedback,make("small","",t("Numbering can vary.|La numeración puede variar.|La numérotation peut varier.|各译本节号可能不同。|各譯本節號可能不同。")));cols.append(parallel);
    choices.onchange=async()=>{
      stop();fill(feedback);
      const id=choices.value;
      if(!id || !Object.prototype.hasOwnProperty.call(editions,id))return;
      const job=current=new AbortController();
      status.lang=lang;status.textContent="…";feedback.append(status);
      parallel.style.scrollMarginTop=(header.offsetHeight+4)+"px";
      parallel.scrollIntoView({block:"start"});
      const timer=setTimeout(()=>job.abort(),120000);
      try {
        const data=await compare(id,job);
        if(current===job){status.lang=id;status.textContent=textAt(data,n,v)||missing;}
      } catch {
        if(current===job) {
          status.textContent=again;
          feedback.append(button(t("Retry|Reintentar|Réessayer|重试|重試"),choices.onchange));
        }
      } finally {clearTimeout(timer);}
    };
  } else {
    const a=make("a","",t("Choose editions to compare|Elegir versiones para comparar|Choisir les versions à comparer|选择对照译本|選擇對照譯本"));
    a.href=new URL("home.html#paper",root);body.append(make("small"));body.lastChild.append(a);
  }
  const input=make("input"), form=make("form","actions"), label=t("Verse or words|Versículo o palabras|Verset ou mots|经文或词语|經文或詞語");
  input.type="text";input.placeholder=label+" · G25";input.setAttribute("aria-label",label);
  form.append(input,button(t("Search|Buscar|Rechercher|搜索|搜尋")));
  form.onsubmit=e=>{e.preventDefault();const q=input.value.trim();if(!q)return;
    const word=Object.keys(notes).find(key=>[notes[key][0],notes[key][1],notes[key][3]].some(w=>w.toLowerCase()===q.toLowerCase()));
    if(word) {
      const [book,chapter,verse]=word.split(".").map(Number);
      follow(starts[book-1]+chapter-1,verse);
      return;
    }
    const at=place(q);
    if(at && at.v && at.to===at.v && textAt(chapters,starts[at.b]+at.ch-1,at.v)){
      follow(starts[at.b]+at.ch-1,at.v);return;
    }
    modal.close();$("q").value=q;$("ask").requestSubmit();
  };
  form.hidden=true; lookup.setAttribute("aria-expanded","false"); body.prepend(form);
  const read=button(t("Read chapter|Leer capítulo|Lire le chapitre|阅读本章|閱讀本章"),()=>{
    modal.close();k=b;c=ch;chapter();
  });
  const credit=make("small","","OpenBible.info · CC BY 4.0 · "+t("Selected links|Selección|Sélection|精选|精選"));
  body.append(read,credit);
  if(!modal.open)modal.showModal();
  modal.scrollTop=0;
}
function update() {
  for(const sup of $("text").querySelectorAll("sup")) {
    const verse=+sup.textContent;
    if(!verse)continue;
    sup.tabIndex=0;sup.setAttribute("role","button");sup.setAttribute("aria-label",study+" "+verse);
    sup.onclick=()=>display(starts[k]+c-1,verse);
    sup.onkeydown=e=>{if(e.key==="Enter"||e.key===" "){e.preventDefault();sup.click();}};
  }
}
function attach(){
  if(document.body.dataset.now!=="read")return;
  ready.disconnect();
  lookup.append($("find").querySelector("svg").cloneNode(true));
  const trigger=button(study,()=>{
    const q=place($("where").textContent);
    display(starts[k]+c-1,q&&q.v||1);
  });
  trigger.id="studyOpen";
  $("turn").insertBefore(trigger,$("next"));
  new MutationObserver(update).observe($("text"),{childList:true});
  update();trigger.click();
}
const ready=new MutationObserver(attach);
ready.observe(document.body,{attributes:true,attributeFilter:["data-now"]});attach();
})();
