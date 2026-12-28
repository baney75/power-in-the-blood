// Content-addressed entries keep the previous worker usable throughout an upgrade.
const scope = self.registration.scope, name = "pib:" + scope;
const routes = new Map(files.concat(optional).map(entry => [new URL(entry[0], scope).href, entry]));
routes.set(scope, routes.get(scope + "home.html"));
const key = hash => scope + "offline/" + hash;
async function valid(response, integrity) {
  if (response?.status !== 200) return false;
  const hash = await crypto.subtle.digest("SHA-256", await response.clone().arrayBuffer());
  return "sha256-" + btoa(String.fromCharCode(...new Uint8Array(hash))) === integrity;
}
async function verified([path, integrity], sheet) {
  const cache = await caches.open(name), address = key(integrity);
  const hit = await cache.match(address);
  if (await valid(hit, integrity)) return hit;
  if (sheet) {
    const bytes = new Uint8Array(await sheet.arrayBuffer());
    const parts = a4Parts.map(part => typeof part === "string"
      ? Uint8Array.from(atob(part), c => c.charCodeAt(0))
      : bytes.subarray(part[0],part[0]+part[1]));
    const made = new Response(new Blob(parts,{type:"application/pdf"}));
    if (await valid(made, integrity)) {
      await cache.put(address, made.clone());
      return made;
    }
  }
  const response = await fetch(new URL(path, scope), {integrity, cache:"no-cache", redirect:"error"});
  if (response.status !== 200) throw Error(path);
  await cache.put(address, response.clone());
  return response;
}
async function keep() {
  const paper = size => routes.get(scope+"page/the-whole-bible-no-internet-"+size+".pdf");
  const reader = routes.get(scope+"read.html");
  await verified(reader);
  await Promise.all(files.filter(entry => entry !== reader && entry !== paper("letter") && entry !== paper("a4"))
    .map(entry => verified(entry)));
  await verified(paper("a4"), await verified(paper("letter")));
}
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
