// Content-addressed entries keep the previous worker usable throughout an upgrade.
const scope = self.registration.scope;
const name = "pib:" + scope;
const routes = new Map(files.map(([path, hash]) => [new URL(path, scope).href, scope + "offline/" + hash]));
routes.set(scope, routes.get(scope + "home.html"));
async function keep(list) {
  const cache = await caches.open(name);
  await Promise.all(list.map(async ([path, integrity]) => {
    const key = routes.get(new URL(path, scope).href);
    const hit = await cache.match(key);
    if (hit && hit.status === 200) {
      const hash = await crypto.subtle.digest("SHA-256", await hit.arrayBuffer());
      if ("sha256-" + btoa(String.fromCharCode(...new Uint8Array(hash))) === integrity) return;
      await cache.delete(key);
    }
    const response = await fetch(new URL(path, scope), {integrity, cache:"no-cache", redirect:"error"});
    if (response.status !== 200) throw Error(path);
    await cache.put(key, response);
  }));
}
self.addEventListener("install", e => e.waitUntil(keep(files)));
self.addEventListener("activate", e => e.waitUntil((async () => {
  const cache = await caches.open(name), current = new Set(routes.values());
  for (const request of await cache.keys()) if (!current.has(request.url)) await cache.delete(request);
  // A scanner-only registration must keep serving until the complete root cache exists.
  await self.clients.claim();
})()));
self.addEventListener("message", e => {
  if (e.data !== "save" || !e.ports[0]) return;
  e.waitUntil((async () => {
    let stage = 0;
    try {
      await keep(files);
      stage = 2;
    } finally { e.ports[0].postMessage(stage); }
  })());
});
self.addEventListener("fetch", e => {
  const url = new URL(e.request.url);
  url.search = url.hash = "";
  const key = routes.get(url.href.replace(/\/index\.html$/, "/"));
  if (key && e.request.method === "GET") e.respondWith(
    caches.open(name).then(c => c.match(key)).then(r => r || fetch(e.request)));
});
