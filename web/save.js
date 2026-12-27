const rootURL = new URL("./", document.currentScript.src);
const statusLine = document.getElementById("save"), retry = document.getElementById("retry");
function report(message, again = false, ready = false) {
  statusLine.textContent = message;
  statusLine.className = ready ? "ready" : "";
  retry.hidden = !again;
}
async function save() {
  report("Saving for offline use…");
  if (!navigator.serviceWorker) return report("To read offline, download the HTML file below.");
  const failed = () => report("Couldn’t save offline. Check your connection or storage.", true);
  let timer = setTimeout(failed, 45000);
  try {
    const registration = await navigator.serviceWorker.register(new URL("sw.js", rootURL));
    const worker = navigator.serviceWorker.controller || registration.active || registration.installing || registration.waiting;
    if (!worker) throw Error();
    function connect() {
      if (worker.state === "redundant") { clearTimeout(timer); failed(); }
      if (worker.state !== "activated") return;
      const channel = new MessageChannel();
      channel.port1.onmessage = ({data}) => {
        clearTimeout(timer);
        if (data === "printing") {
          report("Bible and scanner saved. Saving print files…");
          timer = setTimeout(() => report("Bible and scanner saved. Retry print files.", true), 45000);
        } else if (data === 2) report("Saved offline · Bible, Bluetooth, paper", false, true);
        else if (data === 1) report("Bible and scanner saved. Retry print files.", true);
        else failed();
      };
      worker.postMessage("save", [channel.port2]);
    }
    worker.addEventListener("statechange", connect);
    connect();
  } catch { clearTimeout(timer); failed(); }
}
retry.onclick = save;
save();

// Only a user-chosen fragment carries a place between the two origins.
const transfer = document.getElementById("transfer");
if (transfer) try {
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
    if (valid(place) && place !== saved && confirm("Use this saved reading place?")) localStorage.power = place;
  }
} catch {}
