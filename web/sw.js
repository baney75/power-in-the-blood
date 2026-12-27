// Content-addressed entries keep the previous worker usable throughout an upgrade.
const scope = self.registration.scope;
const name = "pib:" + scope;
const routes = new Map(files.map(([path, hash]) => [new URL(path, scope).href, scope + "offline/" + hash]));
const core = files.filter(([p]) => !p.endsWith(".pdf"));
const paper = files.filter(([p]) => p.endsWith(".pdf"));
async function keep(list) {
  const cache = await caches.open(name);
  await Promise.all(list.map(async ([path, integrity]) => {
    const key = routes.get(new URL(path, scope).href);
    if (await cache.match(key)) return;
    const response = await fetch(new URL(path, scope), {integrity, cache:"no-cache", redirect:"error"});
    if (response.status !== 200) throw Error(path);
    await cache.put(key, response);
  }));
}
self.addEventListener("install", e => e.waitUntil(keep(core)));
self.addEventListener("activate", e => e.waitUntil((async () => {
  const cache = await caches.open(name), current = new Set(routes.values());
  for (const request of await cache.keys()) if (!current.has(request.url)) await cache.delete(request);
  await self.clients.claim();
})()));
self.addEventListener("message", e => {
  if (e.data !== "save" || !e.ports[0]) return;
  e.waitUntil((async () => {
    let stage = 0;
    try {
      await keep(core);
      stage = 1;
      e.ports[0].postMessage("printing");
      await keep(paper);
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
