(function(){
const rootURL = new URL("./", document.currentScript.src);
const statusLine = document.getElementById("save"), retry = document.getElementById("retry");
function report(message, again = false, ready = false, suffix = "") {
  statusLine.dataset.message = message;
  const base = window.localStatus ? window.localStatus(message) : message;
  statusLine.textContent = suffix ? base + " " + suffix : base;
  statusLine.className = ready ? "ready" : "";
  retry.hidden = !again;
  if (again) {
    retry.dataset.label = message.startsWith("Data saver") ? "Save offline" : "Try again";
    retry.textContent = window.localStatus ? window.localStatus(retry.dataset.label) : retry.dataset.label;
  }
}
function metered() {
  const c = navigator.connection || navigator.mozConnection || navigator.webkitConnection;
  return !!(c && (c.saveData || c.effectiveType === "slow-2g" || c.effectiveType === "2g"));
}
if (window.setMeteredReading) {
  const update = () => window.setMeteredReading(metered());
  update();
  const c = navigator.connection || navigator.mozConnection || navigator.webkitConnection;
  if (c && c.addEventListener) c.addEventListener("change", update);
}
function persistStorage() {
  try {
    if (navigator.storage && navigator.storage.persist) navigator.storage.persist().catch(() => {});
  } catch (e) {}
}
let registration, connected, deferred = false;
function active(reg) {
  const worker = reg.active || reg.installing || reg.waiting;
  return new Promise((resolve, reject) => {
    function ready() {
      if (!worker || worker.state === "redundant") reject(Error("Offline save unavailable"));
      else if (worker.state === "activated") resolve(worker);
      else worker.addEventListener("statechange", ready, {once:true});
    }
    ready();
  });
}
function ask(message) {
  if (!connected) return Promise.reject(Error("Offline save unavailable"));
  return new Promise((resolve, reject) => {
    const channel = new MessageChannel();
    const finish = (data,error) => {
      clearTimeout(timer);
      channel.port1.close();
      if (data) resolve(data); else reject(error||Error("Offline save unavailable"));
    };
    const timer = setTimeout(() => finish(0,new DOMException("Save unconfirmed","TimeoutError")), message==="save" ? 300000 : 60000);
    channel.port1.onmessage = e => finish(e.data);
    connected.then(worker => worker.postMessage(message, [channel.port2])).catch(() => finish(0));
  });
}
async function keep(ids) {
  if (!connected && deferred) await save(true);
  try { return await ask({keep:ids, until:Date.now()+55000}); }
  catch (error) {
    if (error.name!=="TimeoutError") throw error;
    // The write can outlive its reply port. Read back under the same worker lock.
    const groups=await readGroups(true), actual=groups.pending||groups.active;
    if (groups.retry || !actual || !actual.length || actual.length!==ids.length || !actual.every(id=>ids.includes(id))) throw error;
    return groups.pending?{pending:actual}:actual;
  }
}
window.keepEditions = async ids => {
  try {
    const result=await keep(ids);
    if (result.expired) {
      // The write did not commit. After rollback or repair, compare the
      // authoritative group with the requested one before clearing Retry.
      refreshPicker=true;
      throw Error("Save unconfirmed");
    }
    // Finish outstanding active-worker verification before inviting the
    // reader to close the last tab and activate the pending edition.
    if (result.pending) await recheck();
    return result;
  } catch (error) {
    // An optional reader or a waiting update can fail independently of the
    // active copy. Ask its worker before changing the main readiness claim.
    recheck();
    throw error;
  }
};
let refreshPicker=false;
// A Keep readback and a resumed picker can both outlive their reply port.
// The waiting worker has a separate, shorter deadline for staging.
async function readGroups(mayRetry) {
  try {
    const groups=await ask("groups");
    if (mayRetry && groups.staging) refreshPicker=true;
    return groups;
  } catch (error) {
    if (mayRetry && error.name==="TimeoutError") refreshPicker=true;
    throw error;
  }
}
window.keptEditions = async (groups,mayRetry=true) => {
  if (!connected && deferred) return groups ? {active:[], pending:null} : [];
  if (!groups) return ask("kept");
  let result;
  try { result=await readGroups(mayRetry); }
  catch (error) { recheck(); throw error; }
  if (result.unavailable || result.damaged) {
    if (statusLine.classList.contains("ready") || rechecking) {
      ++attempt;
      rechecking=false;
      unavailable();
    }
    if (result.unavailable) throw Error("Offline save unavailable");
  } else if (refreshPicker || !retry.hidden || rechecking) {
    // Even when the waiting release needs retry, the active copy may be back.
    recheck();
  }
  return result;
};
function unavailable() {
  report("Couldn’t save offline. Check your connection or storage.", true);
}
let attempt = 0, lastProgress = 0, reconnect = 0, rechecking = false;
async function verify(current) {
  if (await ask("save") !== 2) throw Error();
  if (current!==attempt) return false;
  report("Saved offline · Bible, Bluetooth, paper", false, true);
  persistStorage();
  return true;
}
// Do not re-register or signal a new connection while checking a failed Keep.
async function recheck() {
  if (!connected || (retry.hidden && !rechecking && !statusLine.classList.contains("ready"))) return;
  const current=++attempt;
  rechecking=true;
  lastProgress = 0;
  report("Saving for offline use…");
  try {
    // A newer check may have superseded us. Only the winner consumes the request.
    if (await verify(current) && refreshPicker) {
      refreshPicker=false;
      dispatchEvent(new Event("pickerverified"));
    }
  } catch (e) { if (current===attempt) unavailable(); }
  finally { if (current===attempt) rechecking=false; }
}
async function save(force = false) {
  rechecking=false;
  const current=++attempt, started=reconnect;
  if (!navigator.serviceWorker || rootURL.origin !== location.origin || !isSecureContext)
    return report("To read offline, download the HTML file below.");
  if (!force && metered() && !navigator.serviceWorker.controller) {
    deferred = true;
    return report("Data saver on · Offline kit uses about 5 MB.", true);
  }
  deferred = false;
  lastProgress = 0;
  report("Saving for offline use…");
  try {
    const sw = navigator.serviceWorker, script = new URL("sw.js", rootURL);
    connected = sw.register(script, {updateViaCache:"none"}).catch(async error => {
      // Changing cache options can trigger a network fetch on the first offline reopen.
      const reg = await sw.getRegistration(rootURL);
      if (!reg || reg.scope !== rootURL.href || !reg.active || reg.active.scriptURL !== script.href ||
          reg.active !== sw.controller) throw error;
      return reg;
    }).then(reg => { registration = reg; return active(reg); });
    if (!await verify(current)) return;
    refreshPicker=false;
    dispatchEvent(new Event("offlineverified"));
    navigator.serviceWorker.getRegistration(new URL("page/",rootURL)).then(old => {
      if (old && old.scope === new URL("page/",rootURL).href) old.unregister();
    });
  } catch (e) {
    if (current !== attempt) return;
    if (started !== reconnect) return save(force);
    unavailable();
  }
}
if (navigator.serviceWorker) navigator.serviceWorker.addEventListener("message", e => {
  if (!e.source || e.source.scriptURL !== new URL("sw.js", rootURL).href) return;
  if (e.data && e.data.type === "saveprogress" && e.data.done > lastProgress && e.data.done <= e.data.total && retry.hidden && !statusLine.classList.contains("ready")) {
    lastProgress = e.data.done;
    report("Saving for offline use…", false, false, e.data.done + "/" + e.data.total);
  }
});
retry.onclick = () => save(true);
addEventListener("editionssaved",()=>{ if (!retry.hidden) save(true); });
addEventListener("online",()=>{ reconnect++; if(!retry.hidden && !metered())save(); });
save();

// Check long-lived sessions without reloading a passage or replacing an active worker.
const interval = 30 * 60 * 1000;
let checked = Date.now();
function refresh() {
  if (registration && navigator.onLine && !document.hidden && Date.now() - checked >= interval) {
    checked = Date.now();
    registration.update().catch(() => {});
  }
}
setInterval(refresh, interval);
document.addEventListener("visibilitychange", refresh);
addEventListener("online", refresh);

// Only a user-chosen fragment carries a place between the two origins.
const transfer = document.getElementById("transfer");
if (transfer) addEventListener("pageshow", () => { try {
  transfer.hidden = true;
  const valid = s => /^\d{1,4} \d{1,3} [01]$/.test(s) && +s.split(" ")[0] < 1189 && +s.split(" ")[1] <= 176;
  const saved = (localStorage.power || "").trim();
  if (location.hostname === "baney75.github.io" && valid(saved)) {
    transfer.href = "https://blood.helives.dev/#place=" + encodeURIComponent(saved);
    transfer.hidden = false;
  }
  if (location.hash.startsWith("#place=")) {
    const hash = location.hash.slice(7);
    history.replaceState(null, "", location.pathname);
    const place = decodeURIComponent(hash);
    if (valid(place) && place !== saved && confirm((window.localStatus && window.localStatus("Use this saved reading place?")) || "Use this saved reading place?")) localStorage.power = place;
  }
} catch (e) {} });
})();
