// Content-addressed entries keep the previous worker usable throughout an upgrade.
const scope = self.registration.scope, name = "pib:" + scope;
const routes = new Map(files.concat(optional).map(entry => [new URL(entry[0], scope).href, entry]));
routes.set(scope, routes.get(scope + "home.html"));
const key = hash => scope + "offline/" + hash;
async function verified([path, integrity]) {
  const cache = await caches.open(name), address = key(integrity);
  const hit = await cache.match(address);
  if (hit && hit.status === 200) {
    const hash = await crypto.subtle.digest("SHA-256", await hit.clone().arrayBuffer());
    if ("sha256-" + btoa(String.fromCharCode(...new Uint8Array(hash))) === integrity) return hit;
  }
  const response = await fetch(new URL(path, scope), {integrity, cache:"no-cache", redirect:"error"});
  if (response.status !== 200) throw Error(path);
  await cache.put(address, response.clone());
  return response;
}
const keep = () => Promise.all(files.map(verified));
self.addEventListener("install", e => e.waitUntil(keep()));
self.addEventListener("activate", e => e.waitUntil((async () => {
  const cache = await caches.open(name), current = new Set(files.concat(optional).map(([,hash]) => key(hash)));
  for (const request of await cache.keys()) if (!current.has(request.url)) await cache.delete(request);
  await self.clients.claim();
})()));
self.addEventListener("message", e => {
  if (e.data === "save" && e.ports[0]) e.waitUntil(keep().then(
    () => e.ports[0].postMessage(2), () => e.ports[0].postMessage(0)));
});
self.addEventListener("fetch", e => {
  const url = new URL(e.request.url);
  url.search = url.hash = "";
  const entry = routes.get(url.href.replace(/\/index\.html$/, "/"));
  if (entry && e.request.method === "GET") e.respondWith(verified(entry));
});
