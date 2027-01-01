(() => {
"use strict";
const $ = id => document.getElementById(id);
const titles = new Map([["en","Berean Standard Bible"],["es","Reina Valera 1909"],["zh-Hans","新标点和合本"],["zh-Hant","新標點和合本"],["fr","Louis Segond 1910"]]);
const names = {en:"English",es:"Español","zh-Hans":"简体中文","zh-Hant":"繁體中文",fr:"Français"};
const available = [...new Set(window.editionIds || [])].filter(id => titles.has(id));
if (!available.includes("en")) return;
const locales = ["en","es","zh-Hans","zh-Hant","fr"];
const labels = {
  "nav a[href='#paper']":"One sheet|Imprimir|打印|列印|Imprimer",
  "nav a[href='boards/']":"Boards|Placas|开发板|開發板|Cartes",
  "nav a[href='#keep']":"Downloads|Descargas|下载|下載|Télécharger",
  "#home div>p:first-of-type":"All 66 books. Read and search offline. Free to keep and give away.|Los 66 libros. Lee y busca sin conexión. Guarda y comparte gratis.|圣经全书共66卷，可离线阅读、搜索、保存和免费分享。|聖經全書共66卷，可離線閱讀、搜尋、儲存和免費分享。|Les 66 livres. Lisez et recherchez hors ligne. Gardez et partagez la Bible gratuitement.",
  "#learn":"Study|Estudiar|研读|研讀|Étudier",
  "#read":"Read the Bible ↵|Leer la Biblia ↵|阅读圣经 ↵|閱讀聖經 ↵|Lire la Bible ↵",

  "#paper .tag":"01 / Print & scan|01 / Imprimir y escanear|01 / 打印与扫描|01 / 列印與掃描|01 / Imprimer et scanner",
  "#paper h2":"One Bible per sheet.|Una Biblia por hoja.|每张纸，一本圣经。|每張紙，一本聖經。|Une Bible par feuille.",
  "#paper p":"Choose up to five editions. Print one double-sided sheet per edition at 100% on a 600 dpi laser printer.|Elige hasta cinco ediciones. Imprime una hoja por edición, a doble cara y al 100 %, en una impresora láser de 600 ppp.|最多选择五个版本。每版一张纸，用600 dpi激光打印机按原尺寸双面打印。|最多選擇五個版本。每版一張紙，用600 dpi雷射印表機依原尺寸雙面列印。|Choisissez jusqu’à cinq éditions. Imprimez une feuille recto verso par édition à 100 % sur une imprimante laser de 600 ppp.",
  "#paperHelp":"Start on the back. Paste the QR text into your browser. On iPhone, try Shortcuts if Camera cannot copy it.|Empieza por el reverso. Pega el texto del QR en el navegador. En iPhone usa Atajos si Cámara no permite copiarlo.|从背面开始，把二维码文本粘贴到浏览器地址栏。若iPhone相机无法复制，请试用快捷指令。|從背面開始，把行動條碼文字貼到瀏覽器網址列。若iPhone相機無法複製，請試用捷徑。|Commencez au verso. Collez le texte du QR dans la barre d’adresse. Sur iPhone, utilisez Raccourcis si l’appareil photo ne permet pas de le copier.",
  "#keep .tag":"02 / Keep a copy|02 / Guardar una copia|02 / 保存副本|02 / 儲存副本|02 / Garder une copie",
  "#keep h2":"Take it with you.|Llévala contigo.|随身携带。|隨身攜帶。|Emportez-la.",
  "#keep p":"Download one HTML file per language, each under 1 MB. Keep a copy even if your browser clears its storage.|Descarga un archivo HTML por idioma de menos de 1 MB. Conservarás tu copia aunque se borre la caché.|每种语言下载一个不到1 MB的HTML文件。即使浏览器清除缓存，仍可保留副本。|每種語言下載一個不到1 MB的HTML檔案。即使瀏覽器清除快取，仍可保留副本。|Téléchargez un fichier HTML de moins de 1 Mo par langue. Vous garderez votre copie même si le navigateur vide son cache.",
  "#terminal":"Open terminal reader|Abrir lector de terminal|打开终端阅读器|開啟終端閱讀器|Ouvrir le lecteur terminal",
  "#downloads a[download][href='read.html']":"Terminal reader · English|Lector de terminal · inglés|终端阅读器 · 英语|終端閱讀器 · 英語|Lecteur en mode terminal · anglais",
  "#transfer":"Move my saved place to blood.helives.dev|Transferir mi posición a blood.helives.dev|将阅读进度转移到 blood.helives.dev|將閱讀進度轉移到 blood.helives.dev|Transférer ma position de lecture à blood.helives.dev",
  "#downloads summary":"More downloads · English|Más descargas en inglés|更多英文下载|更多英文下載|Autres fichiers en anglais",
  "#downloads a[href='bible.epub']":"EPUB for e-readers|EPUB para lectores|电子书 EPUB|電子書 EPUB|EPUB pour liseuses",
  "#downloads a[href='bible.pdf']":"Bible PDF|Biblia en PDF|圣经 PDF|聖經 PDF|Bible en PDF",
  "#downloads a[href$='#get-it']":"Install the terminal app|Instalar en la terminal|安装终端程序|安裝終端程式|Installer dans le terminal",
  "#downloads a[href$='.zip']":"USB kit|Kit USB|USB套件|USB套件|Kit USB",
  "main section:last-child .tag":"03 / Share over Wi-Fi|03 / Compartir por Wi-Fi|03 / 通过 Wi-Fi 分享|03 / 透過 Wi-Fi 分享|03 / Partager par Wi-Fi",
  "main section:last-child h2":"Give a Bible to everyone nearby.|Comparte la Biblia con quienes te rodean.|与身边的人分享圣经。|與身邊的人分享聖經。|Partagez la Bible autour de vous.",
  "main section:last-child p":"A tiny board lets anyone on its Wi-Fi read the English Bible without internet.|Con una placa pequeña, cualquiera en su red Wi-Fi puede leer la Biblia en inglés sin internet.|连接开发板的Wi-Fi即可离线阅读英文圣经。|連接開發板的Wi-Fi即可離線閱讀英文聖經。|Une carte miniature permet à tous ceux qui se connectent à son Wi-Fi de lire la Bible en anglais sans Internet.",
  "main section:last-child a":"Choose a board →|Elegir una placa →|选择开发板 →|選擇開發板 →|Choisir une carte →"
};
const words = {
  install:"Install on this device|Instalar en este dispositivo|安装到此设备|安裝到此裝置|Installer sur cet appareil",
  addApp:"Install|Instalar|安装|安裝|Installer",
  installHelp:"In Safari on iPhone or iPad, tap Share, then Add to Home Screen. In other browsers, look for Install in the menu. Save your Bible for offline reading.|En Safari para iPhone o iPad, pulsa Compartir y Añadir a pantalla de inicio. En otros navegadores, busca Instalar en el menú. Guarda tu Biblia para leer sin conexión.|在 iPhone 或 iPad 上，打开 Safari，轻点共享，再选添加到主屏幕。其他浏览器可在菜单中查找安装。请保存圣经以便离线阅读。|在 iPhone 或 iPad 的 Safari 點選分享，再選加入主畫面。其他瀏覽器請在選單中尋找安裝。請儲存聖經以便離線閱讀。|Dans Safari sur iPhone ou iPad, touchez Partager puis Sur l’écran d’accueil. Dans les autres navigateurs, cherchez Installer dans le menu. Enregistrez votre Bible pour la lire hors ligne.",
  basic:"Plain text · Open pages online first|Texto sencillo · Abre las páginas con conexión|纯文本 · 请先联网打开页面|純文字 · 請先連線開啟頁面|Texte simple · Ouvrez les pages en ligne d’abord",
  unavailable:"Reconnect to save a Bible.|Vuelve a conectarte para guardar una Biblia.|请联网保存圣经。|請連線儲存聖經。|Reconnectez-vous pour enregistrer une Bible.",
  fallback:"Available offline|Disponible sin conexión|离线可读|可離線閱讀|Disponible hors ligne",
  choose:"Bible languages|Idiomas de la Biblia|圣经语言|聖經語言|Langues de la Bible",print:"Save print PDF|Guardar PDF para imprimir|保存打印版 PDF|儲存列印版 PDF|Enregistrer le PDF",
  share:"Share an online QR link|Compartir enlace web por QR|分享在线二维码链接|分享線上行動條碼連結|Partager le lien Web par QR",
  online:"This QR opens the selection online. The first visit requires internet.|Este QR abre la selección en línea. La primera visita requiere internet.|此二维码打开所选版本的网页，首次访问需联网。|此行動條碼開啟所選版本的網頁，首次瀏覽需連網。|Ce QR ouvre la sélection en ligne. La première visite nécessite Internet.",
  saveQR:"Save QR image|Guardar imagen QR|保存二维码|儲存行動條碼|Enregistrer le QR",read:"Read|Leer|阅读|閱讀|Lire",download:"Download|Descargar|下载|下載|Télécharger",
  scan:"Scan a page|Escanear hoja|扫描纸张|掃描紙張|Scanner une feuille",back:"Start on the back|Empezar por el reverso|从背面开始|從背面開始|Commencer au verso",
  light:"Light|Claro|浅色|淺色|Clair",dark:"Dark|Oscuro|深色|深色|Sombre",
  lightRead:"Read John 1 · under 8 KB|Leer Juan 1 · menos de 8 KB|阅读约翰福音 1 · 不到 8 KB|閱讀約翰福音 1 · 不到 8 KB|Lire Jean 1 · moins de 8 Ko",
  fullRead:"Full Bible · under 1 MB|Biblia completa · menos de 1 MB|全本圣经 · 不到 1 MB|全本聖經 · 不到 1 MB|Bible complète · moins de 1 Mo",
  plainLink:"Low-data text|Texto ligero|省流量纯文本|省流量純文字|Texte léger",
  auto:"Auto|Automático|自动|自動|Auto",locale:"Site language|Idioma del sitio|网站语言|網站語言|Langue du site",size:"Paper size|Tamaño de papel|纸张大小|紙張大小|Format du papier",
  keepSet:"Keep offline|Guardar sin conexión|离线保存|離線儲存|Garder hors ligne",
  keeping:"Saving…|Guardando…|正在保存…|正在儲存…|Enregistrement…",
  kept:"Saved offline|Guardado sin conexión|已离线保存|已離線儲存|Enregistré hors ligne",
  terminal:"Terminal|Terminal|终端|終端|Terminal",
  pending:"Ready after closing all Bible tabs and reopening.|Cierra las pestañas de la Biblia y vuelve a abrirla.|关闭所有圣经标签页后重新打开即可使用。|關閉所有聖經分頁後重新開啟即可使用。|Fermez tous les onglets de la Bible puis rouvrez-la.",
  checkFile:"Checking…|Verificando…|正在验证…|正在驗證…|Vérification…",
  repair:"Choose your languages and save again.|Elige los idiomas y vuelve a guardar.|请重新选择语言并保存。|請重新選擇語言並儲存。|Choisissez les langues et enregistrez à nouveau.",
  keepFailed:"Save unconfirmed. Retry or download the files below.|Guardado sin confirmar. Reintenta o descarga los archivos de abajo.|未能确认保存。请重试或下载下方文件。|未能確認儲存。請重試或下載下方檔案。|Enregistrement non confirmé. Réessayez ou téléchargez les fichiers ci-dessous.",
  retryDownload:"Failed. Retry|Error de descarga. Inténtalo de nuevo.|下载失败，请重试。|下載失敗，請重試。|Échec du téléchargement. Réessayez.",
  busy:"Making PDF…|Preparando el PDF…|正在生成 PDF…|正在產生 PDF…|Création du PDF…",fail:"PDF unavailable. Check your connection and retry.|No se pudo crear el PDF. Revisa la conexión e inténtalo de nuevo.|无法生成 PDF，请检查网络后重试。|無法產生 PDF，請檢查網路後重試。|PDF indisponible. Vérifiez la connexion et réessayez.",
  empty:"Select at least one edition.|Elige al menos una edición.|请至少选择一个版本。|請至少選擇一個版本。|Sélectionnez au moins une édition.",
  need:"Download your edition to keep it offline.|Descarga tu edición para leer sin conexión.|请下载所选版本，以便离线阅读。|請下載所選版本，以便離線閱讀。|Téléchargez votre édition pour la lire hors ligne.",
  "Saving for offline use…":"Saving English for offline use…|Guardando la Biblia en inglés…|正在保存英文离线版…|正在儲存英文離線版…|Enregistrement de la Bible en anglais…",
  "To read offline, download the HTML file below.":"Download the HTML file below to read offline.|Descarga el archivo HTML para leer sin conexión.|下载下方HTML文件即可离线阅读。|下載下方HTML檔案即可離線閱讀。|Téléchargez le fichier HTML pour lire hors ligne.",
  "Couldn’t save offline. Check your connection or storage.":"Couldn’t save English offline. Check your connection or storage.|No se guardó la edición en inglés. Revisa la conexión o el espacio.|英文版保存失败，请检查网络或存储空间。|英文版儲存失敗，請檢查網路或儲存空間。|Échec de l’enregistrement en anglais. Vérifiez la connexion et l’espace disponible.",
  "Saved offline · Bible, Bluetooth, paper":"Saved offline · English Bible, Bluetooth, paper|Sin conexión · Biblia en inglés, Bluetooth y hojas|已离线保存 · 英文圣经、蓝牙和纸张|已離線儲存 · 英文聖經、藍牙和紙張|Hors ligne · Bible en anglais, Bluetooth et papier",
  "Data saver on · Offline kit uses about 5 MB.":"Data saver on · Offline kit uses about 5 MB.|Ahorro de datos · La copia sin conexión ocupa unos 5 MB.|省流量模式 · 离线包约占 5 MB。|省流量模式 · 離線包約佔 5 MB。|Économiseur de données · Environ 5 Mo pour la copie hors ligne.",
  "Save offline":"Save offline|Guardar sin conexión|离线保存|離線儲存|Enregistrer hors ligne",
  "Try again":"Try again|Reintentar|重试|重試|Réessayer",
  "Use this saved reading place?":"Use this saved reading place?|¿Usar esta posición de lectura?|使用此阅读进度？|使用此閱讀進度？|Reprendre à cette position de lecture ?"
};
const scope = new URL(".",location.href).pathname;
function get(key) {
  try {
    // Only the original installations used unscoped preferences.
    const legacy = scope === "/" || scope === "/power-in-the-blood/";
    const scoped = localStorage.getItem(scope+key);
    if (scoped !== null) return scoped;
    if (legacy) { const old = localStorage.getItem(key); if (old !== null) return old; }
    return "";
  } catch (e) { return ""; }
}
function put(key,value) { try { localStorage.setItem(scope+key,value); } catch (e) {} }
function detect() {
  const list = navigator.languages && navigator.languages.length ? navigator.languages : [navigator.language];
  for (const raw of list) {
    const tag = (raw || "").replace(/_/g,"-");
    if (/^(zh|cmn|yue)(-|$)/i.test(tag)) {
      if (/-Hans(-|$)/i.test(tag)) return "zh-Hans";
      return /^yue|-(Hant|TW|HK|MO)(-|$)/i.test(tag) ? "zh-Hant" : "zh-Hans";
    }
    if (/^(es|en|fr)(-|$)/i.test(tag)) return tag.slice(0,2).toLowerCase();
  }
  return "en";
}
const locale = $("locale"), group = $("editions"), share = $("shareEditions");
locale.value = locales.includes(get("pibLocale")) ? get("pibLocale") : "auto";
const lang = () => locale.value === "auto" ? detect() : locale.value;
const translate = (line, locale = lang()) => {
  const part = line.split("|")[locales.indexOf(locale)];
  return part !== undefined ? part : line;
};
window.editionText = translate;
const t = key => words[key] ? translate(words[key]) : key;
window.localStatus = key => simple && key.startsWith("Saved offline") ? t("basic") : t(key);
const selected = () => [...group.querySelectorAll("input:checked")].map(box=>box.value);
const folder = id => id==="en" ? "" : "editions/"+id+"/";
const reader = id => folder(id)+"holy-bible.html";
const simple = !window.WebAssembly || !window.Worker || !window.DecompressionStream || !window.TextDecoder;
const openReader = id => simple ? "lite/"+id+"/42.html" : reader(id);
function link(url,label,download=false) {
  const a=document.createElement("a"); a.href=url; a.textContent=label;
  if(download) a.download=download===true?"":download;
  return a;
}
function qr() {
  if (!share.open) return;
  const url="https://blood.helives.dev/home.html#editions="+selected().filter(id=>editionIds.includes(id)).join(",");
  const rows=typeof window.square==="function"?window.square(url):null, canvas=$("editionQR");
  $("shareURL").href=$("shareURL").textContent=url;
  canvas.hidden=$("saveQR").hidden=!rows;
  if (!rows) return;
  canvas.width=canvas.height=(rows.length+8)*10; canvas.setAttribute("aria-label",t("share"));
  const pen=canvas.getContext("2d"); pen.fillStyle="white"; pen.fillRect(0,0,canvas.width,canvas.height); pen.fillStyle="black";
  rows.forEach((row,y)=>row.forEach((v,x)=>{ if(v) pen.fillRect((x+4)*10,(y+4)*10,10,10); }));
  $("saveQR").href=canvas.toDataURL();
}
const downloadLinks=new Map();
function verifyLink(file,id) {
  function refresh() {
    const name=id==="terminal"?t("terminal"):names[id];
    file.textContent=file.dataset.state ? name+" · "+t(file.dataset.state) :
      id==="terminal"?translate(labels["#downloads a[download][href='read.html']"]):t("download")+" · "+name;
  }
  refresh();
  // Direct HTML downloads can be rewritten by a hosting proxy, even with an active worker.
  file.setAttribute("aria-live","polite");
  file.onclick=async event=>{
    event.preventDefault();
    if(file.hasAttribute("aria-busy")) return;
    file.setAttribute("aria-busy","true");
    file.dataset.state="checkFile"; refresh();
    try {
      const bytes=await readerBytes(id);
      const url=URL.createObjectURL(new Blob([bytes],{type:"text/html;charset=utf-8"}));
      const copy=link(url,"",file.download);
      document.body.append(copy); copy.click(); copy.remove();
      setTimeout(()=>URL.revokeObjectURL(url),60000);
      delete file.dataset.state;
    } catch (e) { file.dataset.state="retryDownload"; }
    finally { file.removeAttribute("aria-busy"); refresh(); }
  };
}
// Distribution choices remain intact when only a different Bible is available offline.
let meteredReading = false, revision = 0, checking = false, shortcut = "", shownId = "";
function cancelShortcut() { shortcut = ""; }
for (const event of ["focusin","pointerdown","pagehide","hashchange"]) addEventListener(event,cancelShortcut);
function openShortcut() {
  if (shortcut && !$("read").hidden && document.activeElement===document.body)
    location.href=shortcut==="/" && !simple ? reader(shownId)+"#find" : $("read").href;
  cancelShortcut();
}
addEventListener("keydown", e => {
  cancelShortcut();
  if (e.target!==document.body || e.ctrlKey || e.metaKey || e.altKey || e.isComposing) return;
  if (e.key!=="Enter" && e.key!=="/") return;
  if (!checking && $("read").hidden) return;
  e.preventDefault();
  shortcut=e.key;
  if (!checking) openShortcut();
});
async function cached(ids) {
  try {
    if (!navigator.serviceWorker || !navigator.serviceWorker.controller) return;
    const base = new URL(".",location.href).href;
    const cache = await caches.open("pib:"+base);
    const saved = await cache.match(base+"offline/selection");
    const record = saved ? await saved.json().catch(()=>[]) : null;
    const kept = record && record.v === 1 ? record.active : record;
    const choices = Array.isArray(kept) ? kept.filter(id=>available.includes(id)) : [];
    for (const id of new Set([...ids,...choices,...available])) {
      if (simple) {
        try { if ((await fetch(openReader(id))).ok) return id; } catch (e) {}
        continue;
      }
      const [,hash,size] = readerInfo(id);
      const hit = await cache.match(base+"offline/"+hash);
      if (!hit || hit.status !== 200) continue;
      const bytes = await hit.arrayBuffer();
      if (bytes.byteLength !== size) continue;
      const digest = await crypto.subtle.digest("SHA-256",bytes);
      if ("sha256-"+btoa(String.fromCharCode(...new Uint8Array(digest))) === hash) return id;
    }
  } catch (e) {}
}
const keptOffline = id => id==="en" || saved.includes(id) || (!retryPending && pending.includes(id));
async function reading(ids) {
  const token = ++revision, first = ids.includes(lang()) ? lang() : ids[0];
  const title = $("editionTitle"), need = $("need");
  const hide = () => { $("learn").hidden=$("read").hidden=$("scanEdition").hidden=need.hidden=true; if ($("plainLink")) $("plainLink").hidden=true; shownId=""; };
  if (!first) { hide(); title.textContent=t("choose"); checking=false; cancelShortcut(); return; }
  checking = navigator.onLine===false;
  if (!shownId) { hide(); title.textContent=titles.get(first); }
  else if (!simple && !keptOffline(first)) { need.hidden=false; need.textContent=t("need"); }
  const id = checking ? await cached([first,...ids]) : first;
  if (token !== revision) return;
  checking=false;
  if (!id) { hide(); cancelShortcut(); title.textContent=t("unavailable"); return; }
  shownId=id;
  title.textContent=titles.get(id);
  $("learn").hidden=$("read").hidden=$("scanEdition").hidden=false;
  need.hidden=navigator.onLine ? keptOffline(id) : first===id && keptOffline(id);
  need.textContent=navigator.onLine || first===id ? t("need") : t("fallback")+" · "+names[id];
  $("learn").href=reader(id)+"#study";
  const lite = "lite/"+id+"/42.html", alt = $("plainLink");
  const light = !simple && meteredReading && navigator.onLine !== false &&
    !($("save").classList.contains("ready") && (id==="en" || saved.includes(id)));
  $("read").href=light ? lite : openReader(id);
  $("read").textContent=light ? t("lightRead") : translate(labels["#read"]);
  if (alt) {
    alt.href=light ? reader(id) : lite;
    alt.textContent=t(light ? "fullRead" : "plainLink");
    alt.classList.toggle("full", light);
    alt.parentNode.classList.toggle("lowData", light);
    alt.hidden=simple;
  }
  if (simple) {
    $("learn").hidden=true;
    need.hidden=navigator.onLine || first===id;
  }
  $("scanEdition").textContent=t(id==="en"?"scan":"back");
  $("scanEdition").href=id==="en"?"page/":"#paper";
  openShortcut();
}
function render() {
  const ids=selected(), english=ids.includes("en");
  $("editionLinks").textContent=""; $("editionActions").hidden=!ids.length;
  $("downloads").querySelectorAll("[data-edition]").forEach(a=>a.remove());
  $("terminal").hidden=$("downloads").querySelector("details").hidden=$("downloads").querySelector("a[download][href='read.html']").hidden=!english;
  reading(ids);
  if(!ids.length) { window.dispatchEvent(new CustomEvent("editions", {detail:[]})); $("editionLinks").textContent=t("empty"); return; }
  for (const id of ids) {
    const row=document.createElement("div"), name=document.createElement("strong"), base=id==="en"?"page/":folder(id);
    row.className="row"; name.lang=id; name.textContent=names[id];
    row.append(name,link(openReader(id),t("read")), ...["letter","a4"].map(size=>{
      const file="the-whole-bible-no-internet-"+size+".pdf";
      return link(base+file,size==="a4"?"↓ A4":"↓ Letter",id+"-"+file);
    }));
    $("editionLinks").append(row);
    const file=downloadLinks.get(id)||link(reader(id),"","holy-bible-"+id+".html");
    file.dataset.edition=id; downloadLinks.set(id,file);
    verifyLink(file,id);
    $("downloads").insertBefore(file,$("downloads").querySelector("a[download][href='read.html']"));
  }
  window.dispatchEvent(new CustomEvent("editions", {detail:ids}));
  qr();
}
function mode(){
  const label=t(document.documentElement.dataset.mode==="light"?"dark":"light");
  if (typeof window.setThemeButton==="function") window.setThemeButton(label);
  else $("mode").textContent=label;
}
function localize() {
  document.documentElement.lang=lang(); locale.hidden=false;
  document.title="Power in the Blood · "+translate(labels["#read"]).replace(" ↵","");
  if (!explicit) choose("");
  for(const [selector,line] of Object.entries(labels)) document.querySelector(selector).textContent=translate(line);
  for(const e of document.querySelectorAll("[data-label]")) e.textContent=t(e.dataset.label);
  locale.options[0].textContent=t("auto"); locale.setAttribute("aria-label",t("locale")); $("printSize").setAttribute("aria-label",t("size"));
  $("save").textContent=window.localStatus($("save").dataset.message||"Saving for offline use…");
  $("retry").textContent=t($("retry").dataset.label||"Try again");
  const terminal=$("downloads").querySelector("a[download][href='read.html']");
  verifyLink(terminal,"terminal");
  mode(); render(); showSaved();
}
let explicit = false;
function choose(raw) {
  const ids=raw.length<=64 ? raw.split(",") : [];
  const valid=ids.length>0 && ids.length<=5 && new Set(ids).size===ids.length && ids.every(id=>available.includes(id));
  const picked=valid?ids:[available.includes(lang())?lang():"en"];
  for(const box of group.querySelectorAll("input")) box.checked=picked.includes(box.value);
  explicit = valid;
}
for(const id of available) {
  const label=document.createElement("label"), box=document.createElement("input");
  box.type="checkbox"; box.value=id; label.lang=id; label.append(box,names[id]); group.append(label);
}
const keep=$("keepSet"), kept=$("keptState");
let touched=false, saved=[], pending=[], keeping=false, failedSelection=null, damaged=false, retryPending=false, saveRevision=0, reconnects=0, checked=0;
function showSaved() {
  if (keeping) { kept.textContent=t("keeping"); return; }
  if (damaged) {
    kept.textContent=(failedSelection||retryPending?t("keepFailed")+" ":"")+t("repair");
    return;
  }
  if (failedSelection||retryPending) { kept.textContent=t("keepFailed"); return; }
  const ids=pending.length?pending:saved;
  kept.textContent=ids.length ? t(pending.length?"pending":"kept")+" · " : "";
  for(const id of ids) {
    const name=document.createElement("span");
    name.style.whiteSpace="nowrap";
    name.textContent=names[id]+(id===ids[ids.length-1]?"":",");
    kept.append(name," ");
  }
}
let refreshPending=false;
function refreshSelection() {
  refreshPending="resume";
  retryRestore();
}
// Coalesce late confirmations without displacing a user request. An
// automatic read may time out too, but cannot schedule another read.
addEventListener("pickerverified",()=>{
  if (!retryPending) return;
  if (!refreshPending) refreshPending = "retry";
  retryRestore();
});
function retryRestore() {
  if (!keep.disabled && (refreshPending || ((failedSelection||retryPending) && checked!==reconnects))) restore();
}
async function restore() {
  const mayRetry=refreshPending!=="retry";
  refreshPending=false; checked=reconnects;
  const request=++saveRevision;
  try {
    const groups=await window.keptEditions(true,mayRetry);
    if (request!==saveRevision) return;
    const repairing=damaged||retryPending;
    damaged=!!groups.damaged;
    if (damaged) {
      saved=[]; pending=[]; retryPending=false;
      showSaved(); render(); return;
    }
    if (repairing && !groups.retry) dispatchEvent(new Event("editionssaved"));
    saved=groups.active||groups;
    pending=groups.pending||[];
    retryPending=!!groups.retry;
    const ids=pending.length?pending:saved;
    if (!retryPending && failedSelection && failedSelection.length===ids.length && ids.every(id=>failedSelection.includes(id))) failedSelection=null;
    showSaved();
    if (ids.length) {
      if(!touched && !linked()) choose(ids.join(","));
      render();
    }
  } catch (e) {
    if (request===saveRevision && navigator.serviceWorker) { retryPending=true; showSaved(); render(); }
  } finally { if (request===saveRevision) retryRestore(); }
}
addEventListener("DOMContentLoaded",restore);
if (navigator.serviceWorker) navigator.serviceWorker.addEventListener("message",event=>{
  if (event.source===navigator.serviceWorker.controller && event.data==="editionschanged") refreshSelection();
});
addEventListener("pageshow",event=>{ if (event.persisted) refreshSelection(); });
document.addEventListener("visibilitychange",()=>{ if (!document.hidden) refreshSelection(); });
for (const event of ["online","offlineverified"]) addEventListener(event,()=>{ reconnects++; retryRestore(); });
keep.onclick=async()=>{
  touched=true; saveRevision++; checked=reconnects;
  const ids=selected();
  keep.disabled=group.disabled=$("printSet").disabled=true;
  keeping=true; showSaved();
  try {
    const result=await window.keepEditions(ids);
    failedSelection=null; damaged=retryPending=false;
    pending=result.pending||[];
    if(!pending.length) saved=result;
    put("pibEditions",ids.join(",")); render();
    dispatchEvent(new Event("editionssaved"));
  } catch (e) { failedSelection=ids; retryPending=true; render(); }
  finally {
    keeping=false; showSaved();
    keep.disabled=group.disabled=$("printSet").disabled=false; retryRestore();
  }
};
const linked=()=>location.hash.startsWith("#editions=");
choose(linked()?location.hash.slice(10):get("pibEditions"));
localize();
$("downloads").querySelector("a[download][href='holy-bible.html']").remove();
$("editionFiles").hidden=$("englishFallback").hidden=true;
$("chooser").hidden=false;
if(linked()) $("paper").scrollIntoView();
addEventListener("hashchange",()=>{
  if (linked()) { choose(location.hash.slice(10));render();$("paper").scrollIntoView(); }
});
window.setMeteredReading = value => { meteredReading=value; reading(selected()); };
addEventListener("offlineverified",()=>reading(selected()));
addEventListener("theme",mode);
addEventListener("languagechange",()=>{ if(locale.value==="auto") localize(); });
for (const event of ["online","offline","pageshow"]) addEventListener(event,()=>reading(selected()));
locale.onchange=()=>{put("pibLocale",locale.value);localize();};
group.onchange=()=>{
  touched=explicit=true;
  const ids=selected(); if(ids.length) put("pibEditions",ids.join(","));
  if(linked()) history.replaceState(null,"",ids.length?"#editions="+ids.join(","):location.pathname);
  $("printStatus").textContent=""; render();
};
share.ontoggle=qr;
$("printSet").onclick=async()=>{
  const button=$("printSet"), status=$("printStatus");
  button.disabled=keep.disabled=true; status.textContent=t("busy"); group.disabled=$("printSize").disabled=true;
  try { await window.printEditions(selected(),$("printSize").value); status.textContent=""; }
  catch (e) { status.textContent=t("fail"); }
  finally { button.disabled=keep.disabled=group.disabled=$("printSize").disabled=false; retryRestore(); }
};
})();
