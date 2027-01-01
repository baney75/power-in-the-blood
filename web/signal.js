// Optical transfer uses the same checked, repairable codes as the printed sheet.
(() => {
const $ = id => document.getElementById(id), site = window.editionText, modal = $("beam"), canvas = $("panel");
const t = line => site(line, $("sending").value || undefined);
const guides = [
  "Copy the QR text. Paste it into the other phone's browser and tap Go. Only use a trusted sender.|Copia el texto del QR. Pégalo en el navegador del otro teléfono y pulsa Ir. Solo con un emisor de confianza.|复制二维码内容，粘贴到另一部手机的浏览器地址栏，点前往。仅接受可信来源。|複製行動條碼內容，貼到另一支手機的瀏覽器網址列，點前往。僅接受可信來源。|Copiez le texte du QR dans la barre d’adresse du téléphone et validez. Utilisez une source de confiance.",
  "Take a sharp photo of each panel. Choose them all in the first screen. Wait for the reader to open.|Toma una foto nítida de cada panel. Elígelas todas en la primera pantalla. Espera a que se abra el lector.|每幅图拍一张清晰照片。在初始页面选取全部照片，等待读取器打开。|每幅圖拍一張清晰照片。在初始頁面選取全部照片，等候讀取器開啟。|Photographiez chaque cadre. Sélectionnez toutes les photos dans le premier écran. Attendez le lecteur.",
  "Record a close, steady video before pressing Play. Fill the view with the square. Import the video into the reader. Replay to fill gaps.|Graba de cerca antes de pulsar Iniciar. Llena la imagen con el cuadro. Importa el vídeo y repite si falta algo.|先近距离对准方框录制视频，再点播放。将视频导入读取器，缺失时重播。|先近距離對準方框錄製影片，再點播放。將影片匯入讀取器，缺失時重播。|Filmez le carré de près avant de lancer la séquence. Importez la vidéo dans le lecteur. Rejouez si nécessaire."
];
const titles = ["01 / QR", "02 / Reader|02 / Lector|02 / 读取器|02 / 讀取器|02 / Lecteur", "03 / Bible|03 / Biblia|03 / 圣经|03 / 聖經|03 / Bible"];
const error = translate => translate("Unavailable. Reconnect and retry.|No disponible. Conéctate e inténtalo de nuevo.|暂不可用，请联网重试。|暫時無法使用，請連線重試。|Indisponible. Reconnectez-vous et réessayez.");
const selected = () => [...document.querySelectorAll("#editions input:checked")].map(e=>e.value);
function labels(){
  $("sendSet").textContent=site("Send by screen|Enviar por pantalla|屏幕传送|螢幕傳送|Transfert par écran");

}
labels(); addEventListener("editions",labels);
let layout, panels, stage=0, index=0, timer, revision=0, worker;
function pause(){ clearTimeout(timer); timer=null; }
function cancel(){ ++revision; pause(); if(worker) worker.terminate(); worker=null; layout=panels=null; }
function buttons(){
  $("prevPanel").disabled=!index;
  $("nextPanel").disabled=index+1===panels[stage].length;
  $("runBeam").textContent=stage<2?t(titles[stage+1]):timer?t("Pause|Pausa|暂停|暫停|Pause"):t("Play|Iniciar|播放|播放|Lecture");
  $("beamStage").hidden=!stage;
  $("beamStage").textContent=t(titles[Math.max(0,stage-1)]);
  $("steady").parentElement.hidden=stage!==2;
}
function paint(){
  const list=panels[stage], [side,read]=list[index], edge=stage?12:6, width=side+edge*2;
  const scratch=document.createElement("canvas");
  scratch.width=scratch.height=width;
  const pen=scratch.getContext("2d"), data=pen.createImageData(width,width);
  data.data.fill(255);
  for(let y=0;y<side;y++) for(let x=0;x<side;x++) if(read(x,y)){
    const offset=((y+edge)*width+x+edge)*4;
    data.data[offset]=data.data[offset+1]=data.data[offset+2]=0;
  }
  pen.putImageData(data,0,0);
  canvas.width=canvas.height=width*(stage?3:6);
  // Whole physical pixels keep the grid intact, including the white margin.
  const ratio=devicePixelRatio||1, wide=innerWidth>=360&&innerWidth>innerHeight;
  const room=wide?Math.min(modal.clientWidth*(innerWidth<=510?.45:.47),modal.clientHeight-14):Math.min(modal.clientWidth-34,Math.max(286,innerHeight*.55));
  const exact=width*Math.max(1,Math.floor(Math.max(1,room)*ratio/width))/ratio;
  canvas.style.width=exact>=Math.min(240,innerWidth*.43)&&exact<=room?exact+"px":"";
  const ctx=canvas.getContext("2d");
  ctx.imageSmoothingEnabled=false; ctx.drawImage(scratch,0,0,canvas.width,canvas.height);
  $("beamTitle").textContent=t(titles[stage]);
  $("frame").textContent=stage?(index+1)+" / "+list.length:t("Step 1 of 3|Paso 1 de 3|第 1 步，共 3 步|第 1 步，共 3 步|Étape 1 sur 3");
  $("meter").hidden=$("prevPanel").hidden=$("nextPanel").hidden=!stage;
  $("meter").max=list.length; $("meter").value=index+1;
  $("guide").textContent=t(guides[stage]);
  buttons();
}
function move(step){pause(); stage+=step; index=0; paint();}
function tick(){
  if(index===panels[stage].length-1){pause(); buttons(); return;}
  index++; paint(); schedule();
}
function schedule(){timer=setTimeout(tick,$("steady").checked?900:400);}
function grid(cols,rows,tiles,pitch,read){
  const frames=[];
  // The last mark needs its five-column position tag. Overlap one tile on small displays.
  const compact=pitch===81 && tiles===3, step=compact?2:tiles;
  for(let y=0;y<rows;y+=tiles) for(let x=0;x<cols-tiles+step;x+=step){
    const left=Math.min(x,cols-tiles)*pitch, top=Math.min(y,rows-tiles)*pitch;
    const size=tiles*pitch+9;
    frames.push([size+(compact?5:0),(u,v)=>v<size && left+u<cols*pitch+9 && read(left+u,top+v)]);
  }
  return frames;
}
async function load(){
  cancel(); const key=revision;
  modal.lang=$("sending").value;
  $("slowLabel").textContent=t("Slow|Lento|慢速|慢速|Lent");
  $("beamClose").ariaLabel=t("Close|Cerrar|关闭|關閉|Fermer");
  $("sending").ariaLabel=t("Edition|Edición|版本|版本|Édition");
  $("steady").parentElement.hidden=true; $("meter").value=0;
  $("meter").hidden=$("prevPanel").hidden=$("nextPanel").hidden=true;
  $("runBeam").textContent="…"; $("beamStage").hidden=true;
  canvas.hidden=true; $("beamTitle").textContent="01 / QR"; $("guide").textContent="…"; $("frame").textContent="";
  for(const button of modal.querySelectorAll("button:not(#beamClose)")) button.disabled=true;
  try {
    const bytes=await readerBytes($("sending").value);
    if(key!==revision) return;
    const doc=new DOMParser().parseFromString(new TextDecoder().decode(bytes),"text/html");
    const part=id=>doc.getElementById("part-"+id).textContent;
    const qr=code(atob(part("qr"))), dots=block(unseven(part("pack")),22,15).rows;
    const raw=unseven(part("bible"));
    const page=await new Promise((yes,no)=>{
      worker=new Worker("page/worker.js");
      worker.onerror=no;
      worker.onmessage=({data})=>{
        if(data.kind==="pages") yes(data.pages[0]);
        if(data.kind==="trouble") no(Error(data.why));
      };
      worker.postMessage({kind:"start",fast:"fast.wasm",plain:"plain.wasm"});
      worker.postMessage({kind:"draw",file:raw,sheets:1,big:false});
    });
    if(key!==revision) return;
    worker.terminate(); worker=null;
    const stride=(page.width+7)>>3;
    let compact;
    layout=()=>{
      const wide=innerWidth>=360&&innerWidth>innerHeight;
      const room=wide?Math.min(modal.clientWidth*(innerWidth<=510?.45:.47),modal.clientHeight-14):Math.min(modal.clientWidth-34,Math.max(286,innerHeight*.55));
      const small=room*(devicePixelRatio||1)<438;
      if(small!==compact){
        compact=small; pause(); index=0;
        panels=[[[qr.length,(x,y)=>qr[y][x]]],grid(22,15,small?5:8,48,(x,y)=>dots[y][x]),
          grid(29,37,small?3:5,81,(x,y)=>page.bits[y*stride+(x>>3)]&(128>>(x&7)))];
      }
      paint();
    };
    $("runBeam").disabled=$("beamStage").disabled=false; canvas.hidden=false; stage=0; layout();
  } catch (e) {
    if(key===revision){cancel(); $("guide").textContent=error(t);}
  }
}
$("sendSet").onclick=()=>{
  const sending = $("sending");
  sending.textContent = "";
  for (const id of selected()) sending.appendChild(new Option(document.querySelector('#editions input[value="'+id+'"]').parentElement.textContent,id));
  if(selected().includes(document.documentElement.lang)) sending.value=document.documentElement.lang;
  if(typeof modal.showModal==="function") modal.showModal(); else modal.setAttribute("open","");
  load();
};
$("sending").onchange=load;
$("beamClose").onclick=()=>{ if(typeof modal.close==="function") modal.close(); else { modal.removeAttribute("open"); cancel(); } };
modal.onclose=cancel;
addEventListener("resize",()=>{if(modal.hasAttribute("open") && layout) layout();});
$("prevPanel").onclick=()=>{pause();index--;paint();};
$("nextPanel").onclick=()=>{pause();index++;paint();};
$("beamStage").onclick=()=>move(-1);
$("runBeam").onclick=()=>{
  if(stage<2) return move(1);
  if(timer) pause();
  else { if(index===panels[stage].length-1) index=0; schedule(); }
  paint();
};
document.addEventListener("visibilitychange",()=>{if(document.hidden&&timer){pause();buttons();}});
})();
