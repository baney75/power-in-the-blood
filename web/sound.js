// The receiver trusts only the exact reader named in its own installed catalogue.
(() => {
const $ = id => document.getElementById(id), dialog=$("sound"), pick=$("soundLang");
const state=$("soundState"), meter=$("soundMeter"), link=$("received"), replay=$("replay");
const t=line=>editionText(line,pick.value);
const title="Sound|Sonido|声音传输|聲音傳輸|Son";
const label=()=>{ $("bySound").textContent=editionText(title); };
label(); addEventListener("editions",label);
let job, prepared;
function controls(active){
  $("listen").hidden=$("speak").hidden=pick.disabled=active;
  $("silence").hidden=!active;
  replay.parentElement.hidden=active || !prepared;
  $("speak").textContent=prepared?t("Play tones|Reproducir tonos|播放声音|播放聲音|Émettre"):t("Prepare to send|Preparar envío|准备发送|準備傳送|Préparer l’envoi");
}
function discard(){
  if(link.hasAttribute("href")) URL.revokeObjectURL(link.href);
  link.removeAttribute("href"); link.hidden=true;
}
function stop(){
  if(job) job.abort(); job=null; controls(false);
}
function reset(){
  stop(); discard(); prepared=null;
  replay.value=1; meter.value=0; state.textContent="";
  dialog.lang=pick.value;
  pick.ariaLabel=t("Edition|Edición|版本|版本|Édition");
  $("soundClose").ariaLabel=t("Close|Cerrar|关闭|關閉|Fermer");
  $("soundTitle").textContent=t(title)+" · "+t("Experimental|Experimental|试验功能|實驗功能|Expérimental");
  const [,integrity,size]=readerInfo(pick.value);
  const minutes=Math.ceil(modem.seconds(size)/60);
  $("soundVersion").textContent="#"+Array.from(atob(integrity.slice(7)).slice(0,4),ch=>ch.charCodeAt(0).toString(16).padStart(2,"0")).join("").toUpperCase();
  $("soundHelp").textContent="≈ "+minutes+" "+t("min. Match the edition and # code on both phones. Tap Receive first. Keep screens on. Use a speaker at low volume, no headphones.|min. Comprueba que coincidan la edición y el código #. Pulsa Recibir primero. Mantén las pantallas encendidas. Usa el altavoz a bajo volumen, sin auriculares.|分钟。请确认两部手机的译本和 # 编号相同。先点接收，保持亮屏。用扬声器小声播放，请勿使用耳机。|分鐘。請確認兩支手機的譯本和 # 編號相同。先點接收，保持螢幕開啟。用喇叭小聲播放，請勿使用耳機。|min. Vérifiez que l’édition et le code # correspondent. Appuyez sur Recevoir en premier. Gardez les écrans allumés. Haut-parleur à faible volume, sans écouteurs.");
  $("listen").textContent=t("Receive|Recibir|接收|接收|Recevoir");
  $("silence").textContent=t("Stop|Parar|停止|停止|Arrêter");
  $("fromLabel").textContent=t("Start at packet|Empezar en el paquete|起始数据包|起始封包|Partir du paquet");
  link.textContent=t("Save verified reader|Guardar lector verificado|保存已验证的阅读器|儲存已驗證的閱讀器|Enregistrer le lecteur vérifié");
  controls(false);
}
function stopped(){stop(); state.textContent=t("Stopped|Detenido|已停止|已停止|Arrêté");}
async function run(send){
  if(job) return;
  const id=pick.value, [,hash,size]=readerInfo(id);
  const session=job=new AbortController(), {signal}=session;
  const current=()=>job===session && dialog.hasAttribute("open");
  discard(); controls(true); meter.value=0; state.textContent="…";
  function progress(n,total,next){
    if(!current()) return;
    meter.max=total; meter.value=n;
    state.textContent=n+" / "+total;
    if(!send && next<total) state.textContent+=" · "+t("First missing|Primero que falta|首个缺失包|第一個缺少的封包|Premier manquant")+" "+(next+1);
  }
  try {
    if(send && !prepared){
      const bytes=await readerBytes(id);
      if(current()){ prepared=bytes; state.textContent=t("Ready|Listo|已就绪|已就緒|Prêt"); }
    } else if(send){
      await modem.send(prepared,progress,signal,replay.valueAsNumber-1);
      if(current()) state.textContent=t("Sent. Replay from the first missing packet if needed.|Enviado. Repite desde el primer paquete que falte.|发送完毕。如有缺失，从首个缺失包重播。|傳送完畢。如有缺漏，從第一個缺少的封包重播。|Envoi terminé. Si nécessaire, reprenez au premier paquet manquant.");
    } else {
      const bytes=await modem.receive(size,progress,signal);
      const digest=new Uint8Array(await crypto.subtle.digest("SHA-256",bytes));
      if(!current()) return;
      if(bytes.length!==size || "sha256-"+btoa(String.fromCharCode(...digest))!==hash){
        state.textContent=t("Wrong or damaged reader. Check versions and retry.|Archivo incorrecto o dañado. Comprueba las versiones y repite.|文件不符或损坏，请检查版本并重试。|檔案不符或損壞，請檢查版本並重試。|Fichier incorrect ou endommagé. Vérifiez les versions et réessayez.");
        return;
      }
      link.download="holy-bible-"+id+".html";
      link.href=URL.createObjectURL(new Blob([bytes],{type:"text/html"})); link.hidden=false;
      state.textContent="✓ SHA-256";
    }
  } catch(error) {
    if(current()) {
      if(error.name==="AbortError") stopped();
      else state.textContent=send?t("Check offline copy and start packet. Retry.|Comprueba la copia y el paquete inicial. Reintenta.|请检查离线副本和起始数据包后重试。|請檢查離線副本和起始封包後重試。|Vérifiez la copie et le paquet initial. Réessayez."):t("Check microphone access and retry.|Comprueba el micrófono y vuelve a intentarlo.|请检查麦克风权限后重试。|請檢查麥克風權限後重試。|Vérifiez le micro et réessayez.");
    }
  } finally { if(current()){job=null; controls(false);} }
}
$("bySound").onclick=()=>{
  pick.textContent="";
  for (const box of document.querySelectorAll("#editions input:checked")) pick.appendChild(new Option(box.parentElement.textContent,box.value));
  if([...pick.options].some(o=>o.value===document.documentElement.lang)) pick.value=document.documentElement.lang;
  reset(); if(typeof dialog.showModal==="function") dialog.showModal(); else dialog.setAttribute("open","");
};
pick.onchange=reset;
$("listen").onclick=()=>run(false);
$("speak").onclick=()=>run(true);
$("silence").onclick=stopped;
$("soundClose").onclick=()=>{ if(typeof dialog.close==="function") dialog.close(); else { dialog.removeAttribute("open"); stop(); discard(); prepared=null; } };
dialog.onclose=()=>{stop(); discard(); prepared=null;};
})();
