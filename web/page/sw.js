// Keeps the reader on the device, so that a page can be read with no network.
const CACHE = "page", FILES = ["./", "worker.js", "paper.js", "fast.wasm", "plain.wasm", "reader.html", "../icon.png"];
self.addEventListener("install", e => e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES)).then(() => self.skipWaiting())));
self.addEventListener("activate", e => e.waitUntil(self.clients.claim()));
self.addEventListener("fetch", e => {
  const here = new URL("./", self.location).pathname, path = new URL(e.request.url).pathname;
  if (e.request.method !== "GET" || !FILES.some(f => new URL(f, self.location).pathname === path)) return;
  // The network first, so the parts always belong together; the kept copy when there is none.
  e.respondWith(fetch(e.request).then(r => { if (r.ok) { const copy = r.clone(); caches.open(CACHE).then(c => c.put(path === here ? "./" : e.request, copy)); } return r; })
    .catch(() => caches.match(path === here ? "./" : e.request)));
});
