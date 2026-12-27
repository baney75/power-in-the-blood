// A release only becomes active once its shell and all kept readers verify.
const scope = self.registration.scope, name = "pib:" + scope;
const routes = new Map(), readers = new Map();
for (const entry of files.concat(optional)) {
  const url = new URL(entry[0], scope);
  if (!url.href.startsWith(scope) || url.search || url.hash) throw Error("Outside installation");
  routes.set(url.href, entry);
  if (entry[0] === "holy-bible.html") readers.set("en", entry);
  const match = /^editions\/([\w-]+)\/holy-bible\.html$/.exec(entry[0]);
  if (match) readers.set(match[1], entry);
}
routes.set(scope, routes.get(scope + "home.html"));
const key = hash => scope + "offline/" + hash;
async function verified([path, integrity]) {
  const cache = await caches.open(name), address = key(integrity);
  const hit = await cache.match(address);
  if (hit && hit.status === 200) {
    const hash = await crypto.subtle.digest("SHA-256", await hit.clone().arrayBuffer());
    if ("sha256-" + btoa(String.fromCharCode(...new Uint8Array(hash))) === integrity) return hit;
  }
  const response = await fetch(new URL(path, scope), {
    integrity, mode:"same-origin", cache:"no-cache", redirect:"error", signal:AbortSignal.timeout?.(30000)
  });
  if (response.status !== 200) throw Error(path);
  await cache.put(address, response.clone());
  return response;
}
function selection(ids) {
  if (!Array.isArray(ids) || !ids.length || ids.length > 5 || new Set(ids).size !== ids.length ||
      [...ids].some(id => !readers.has(id))) throw Error("Unknown edition");
  return ids.map(id => readers.get(id));
}
async function kept() {
  const hit = await (await caches.open(name)).match(key("selection"));
  if (!hit) return [];
  const ids = await hit.json();
  selection(ids);
  return ids;
}
async function keep() {
  const ids = await kept();
  await Promise.all(files.map(verified));
  await Promise.all(ids.filter(id => id !== "en").map(id => verified(readers.get(id))));
}
// Serialize the install snapshot with changes to the saved list, across workers.
const locked = task => navigator.locks ? navigator.locks.request(name, task) : task();
const stage = ids => Promise.all(selection(ids).map(verified));
async function choose(ids, until) {
  return locked(async () => {
    await stage(ids);
    if (self.registration.installing) throw Error("Update in progress");
    const next = self.registration.waiting;
    // A waiting release may have taken its snapshot before this selection.
    if (next) await new Promise((resolve, reject) => {
      const channel = new MessageChannel();
      const timer = setTimeout(reject, 30000);
      channel.port1.onmessage = ({data}) => { clearTimeout(timer); data ? resolve() : reject(); };
      next.postMessage({stage:ids}, [channel.port2]);
    });
    const cache = await caches.open(name);
    if (Date.now() >= until) throw Error("Save timed out");
    await cache.put(key("selection"), new Response(JSON.stringify(ids)));
    return ids;
  });
}
self.addEventListener("install", e => e.waitUntil(locked(keep)));
self.addEventListener("activate", e => e.waitUntil((async () => {
  const cache = await caches.open(name), current = new Set(files.concat(optional).map(([,hash]) => key(hash)));
  current.add(key("selection"));
  for (const request of await cache.keys()) if (!current.has(request.url)) await cache.delete(request);
  await self.clients.claim();
})()));
self.addEventListener("message", e => {
  const port = e.ports[0];
  if (!port) return;
  const task = async () => {
    if (e.source?.scriptURL === self.location.href && e.data?.stage) { await stage(e.data.stage); return 1; }
    if (!e.source?.url?.startsWith(scope)) return 0;
    if (e.data === "save") { await keep(); return 2; }
    if (e.data === "kept") { const ids = await kept(); if (ids.length) await stage(ids); return ids; }
    if (e.data?.keep) return choose(e.data.keep, e.data.until);
    return 0;
  };
  e.waitUntil(task().then(result => port.postMessage(result), () => port.postMessage(0)));
});
self.addEventListener("fetch", e => {
  const url = new URL(e.request.url);
  url.search = url.hash = "";
  const entry = routes.get(url.href.replace(/\/index\.html$/, "/"));
  if (entry && e.request.method === "GET") e.respondWith(verified(entry));
});
