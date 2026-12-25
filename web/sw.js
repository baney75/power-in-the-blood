// Keeps the page on the device, so that it opens with no network. New versions arrive in the background.
const CACHE = "power";
self.addEventListener("install", e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(["./", "manifest.json", "icon.png"])).then(() => self.skipWaiting())));
self.addEventListener("activate", e => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", e => {
  const page = e.request.mode === "navigate" && new URL(e.request.url).pathname === new URL("./", self.location).pathname;
  if (e.request.method !== "GET" || !(page || /\/(manifest\.json|icon\.png)$/.test(e.request.url))) return;
  const fresh = fetch(e.request).then(r => { if (r.ok) { const copy = r.clone(); caches.open(CACHE).then(c => c.put(page ? "./" : e.request, copy)); } return r; });
  e.respondWith(caches.match(page ? "./" : e.request).then(hit => hit || fresh));
  e.waitUntil(fresh.catch(() => {}));
});
