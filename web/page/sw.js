// Keep the legacy scanner cache read-only until the verified root worker takes over.
self.addEventListener("fetch", e => {
  if (e.request.method !== "GET") return;
  e.respondWith(fetch(e.request).then(response => {
    if (response.status !== 200) throw Error();
    return response;
  }).catch(async () => (await caches.open("page")).match(e.request, {ignoreSearch:true})));
});
