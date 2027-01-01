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
async function valid(response, integrity) {
  if (!response || response.status !== 200) return false;
  const hash = await crypto.subtle.digest("SHA-256", await response.clone().arrayBuffer());
  return "sha256-" + btoa(String.fromCharCode(...new Uint8Array(hash))) === integrity;
}
async function fetchTimed(url, integrity) {
  const fetchOnce = async () => {
    const controller = typeof AbortController === "function" ? new AbortController() : null;
    const timer = controller ? setTimeout(() => controller.abort(), 240000) : null;
    try {
      const opts = {integrity, mode:"same-origin", cache:"no-cache", redirect:"error"};
      if (controller) opts.signal = controller.signal;
      return await fetch(url, opts);
    } finally { if (timer) clearTimeout(timer); }
  };
  try { return await fetchOnce(); }
  catch (error) {
    // One brief retry recovers transient 2G/3G drops without delaying offline failures.
    if (error && error.name === "TypeError" && self.navigator && self.navigator.onLine !== false) {
      await new Promise(r => setTimeout(r, 600));
      return await fetchOnce();
    }
    throw error;
  }
}
async function verified([path, integrity], sheet, recover=true, serve=false) {
  const cache = await caches.open(name), address = key(integrity);
  async function persist(response) {
    try { await cache.put(address, response.clone()); }
    catch (error) { if (!serve) throw error; }
    return response;
  }
  const hit = await cache.match(address);
  if (await valid(hit, integrity)) return hit;
  // Restore only bytes authenticated by this worker's own manifest.
  if (recover) {
    const copy = await cache.match(key("reserve/"+integrity));
    if (await valid(copy, integrity)) {
      return persist(copy);
    }
  }
  if (sheet) {
    const bytes = new Uint8Array(await sheet.arrayBuffer());
    const parts = a4Parts.map(part => typeof part === "string"
      ? Uint8Array.from(atob(part), c => c.charCodeAt(0))
      : bytes.subarray(part[0],part[0]+part[1]));
    const made = new Response(new Blob(parts,{type:"application/pdf"}));
    if (await valid(made, integrity)) {
      return persist(made);
    }
  }
  const response = await fetchTimed(new URL(path, scope), integrity);
  if (!await valid(response, integrity)) throw Error(path);
  return persist(response);
}
function selection(ids) {
  if (!Array.isArray(ids) || !ids.length || ids.length > 5 || new Set(ids).size !== ids.length ||
      [...ids].some(id => !readers.has(id))) throw Error("Unknown edition");
  return ids.map(id => readers.get(id));
}
// Commit both lists in one cache entry. A restart can never pair a newly
// confirmed selection with an older pending update.
async function saved(replacePending=false) {
  const hit = await (await caches.open(name)).match(key("selection"));
  if (!hit) return {active:[], pending:null};
  const text = await hit.text();
  let active = [];
  try {
    const record = JSON.parse(text);
    if (Array.isArray(record)) { selection(record); return {active:record, pending:null}; }
    if (record.v !== 1 || !Array.isArray(record.active)) throw Error("Unknown save");
    if (record.active.length || !record.pending) selection(record.active);
    active = record.active;
    if (record.pending !== null) selection(record.pending);
    return {active, pending:record.pending};
  } catch (error) {
    // Only an explicit replacement can repair metadata. Keep any valid active list.
    if (!replacePending) throw error;
    return {active, pending:null};
  }
}
const commit = (cache, active, pending=null) =>
  cache.put(key("selection"), new Response(JSON.stringify({v:1, active, pending})));
// Keep an independent, temporary copy while replacing an active release.
// No extra network request and no duplicate on a fresh installation.
function allSettled(tasks) {
  return Promise.all(tasks.map(p => Promise.resolve(p).then(
    value => ({status:"fulfilled", value}),
    reason => ({status:"rejected", reason})
  )));
}
async function notifyProgress(done, total) {
  try {
    const clients = await self.clients.matchAll({includeUncontrolled:true, type:"window"});
    for (const client of clients) {
      if (client.url && client.url.startsWith(scope)) {
        try { client.postMessage({type:"saveprogress", done, total}); } catch (e) {}
      }
    }
  } catch (e) {}
}
async function together(tasks) {
  const failed = (await allSettled(tasks)).find(item => item.status === "rejected");
  if (failed) throw failed.reason;
}
async function release(ids, reserve=false) {
  const cache = await caches.open(name);
  const extra = ids.filter(id => id !== "en");
  const total = files.length + extra.length;
  let done = 0;
  async function check(entry, sheet) {
    const file = await verified(entry, sheet, !reserve);
    if (reserve) {
      const address = key("reserve/"+entry[1]);
      if (!await valid(await cache.match(address), entry[1])) await cache.put(address, file.clone());
    }
    done++;
    if (!reserve) notifyProgress(done, total);
    return file;
  }
  const paper = size => routes.get(scope+"page/the-whole-bible-no-internet-"+size+".pdf");
  const reader = routes.get(scope+"read.html");
  await check(reader);
  await together(files.filter(entry => entry !== reader && entry !== paper("letter") && entry !== paper("a4"))
    .map(entry => check(entry)));
  await check(paper("a4"), await check(paper("letter")));
  await together(extra.map(id => check(readers.get(id))));
}
// Serialize the install snapshot with changes to the saved list, across workers.
const locked = task => navigator.locks ? navigator.locks.request(name, task) : task();
// The caller can time out before a waiting worker finishes its writes.
// Never reuse the caller's lock here. Install and activation also wait for rollback.
const staging = task => navigator.locks ? navigator.locks.request(name+":staging", task) : task();
const stage = ids => Promise.all(selection(ids).map(entry => verified(entry)));
// Called under the selection lock. A writer may have failed during activation.
async function currentGroups(record=undefined) {
  if (!record) record = await saved();
  const {pending} = record;
  if (!pending || self.registration.installing || self.registration.waiting) return record;
  await release(pending);
  await commit(await caches.open(name), pending);
  return {active:pending, pending:null};
}
// Only the waiting worker knows the expected digests for its readers.
function stageNext(next, ids) {
  return new Promise((resolve, reject) => {
    const channel = new MessageChannel();
    const finish = ok => {
      clearTimeout(timer);
      channel.port1.close();
      if (ok && self.registration.waiting === next && !self.registration.installing) resolve();
      else if (ok===undefined) reject(new DOMException("Stage unconfirmed","TimeoutError"));
      else reject(Error("Waiting release unavailable"));
    };
    const timer = setTimeout(() => finish(), 30000);
    channel.port1.onmessage = ({data}) => finish(data === 1);
    next.postMessage({stage:ids}, [channel.port2]);
  });
}
async function choose(ids, until, sender) {
  // An install could snapshot a stale list between the last check and cache.put.
  if (!navigator.locks) throw Error("Offline selection unavailable");
  return locked(async () => {
    selection(ids);
    if (self.registration.installing) throw Error("Update in progress");
    const next = self.registration.waiting;
    const previous = next ? await saved(true) : null;
    // A waiting release may have taken its snapshot before this selection.
    if (next) {
      try { await stageNext(next, ids); }
      catch (error) {
        // The worker may still repair files. Never commit this request.
        if (error.name==="TimeoutError") return {expired:true};
        throw error;
      }
    } else await release(ids);
    const cache = await caches.open(name);
    // A successful repair can miss the write deadline while its reply port
    // is still open. Reconcile the old selection without writing a new one.
    if (Date.now() >= until) return {expired:true};
    if (self.registration.installing || self.registration.waiting !== next) throw Error("Update in progress");
    // Leave the active release untouched until the verified replacement takes control.
    if (next) await commit(cache, previous.active, ids);
    else await commit(cache, ids);
    // Send no selection data. Other controlled windows re-read under the lock.
    const windows = await self.clients.matchAll({type:"window"}).catch(() => []);
    for (const client of windows) {
      if (client.id !== sender) try { client.postMessage("editionschanged"); } catch (e) {}
    }
    return next ? {pending:ids} : ids;
  });
}
// Record only keys absent before staging. Wait for every write before rollback.
async function prepare(ids, reserve) {
  const cache = await caches.open(name), added = [];
  for (const [,hash] of files.concat(ids.map(id => readers.get(id)))) {
    for (const address of reserve ? [key(hash),key("reserve/"+hash)] : [key(hash)]) {
      if (!await cache.match(address)) added.push(address);
    }
  }
  try { await release(ids, reserve); }
  catch (error) {
    await allSettled(added.map(address => cache.delete(address)));
    throw error;
  }
}
self.addEventListener("install", e => e.waitUntil(locked(async () => {
  const {active, pending} = await saved();
  await staging(() => prepare(pending || active, !!self.registration.active));
})));
const confirm = () => staging(verifyRelease);
async function verifyRelease() {
  const record = await currentGroups();
  await release(record.active);
  if (record.pending || self.registration.installing || self.registration.waiting) return;
  const cache = await caches.open(name), current = new Set(files.concat(optional).map(([,hash]) => key(hash)));
  current.add(key("selection"));
  for (const request of await cache.keys()) if (!current.has(request.url)) await cache.delete(request);
}
self.addEventListener("activate", e => e.waitUntil(locked(async () => {
  // A failed durable write keeps the authenticated reserve for fetch and retry.
  try { await confirm(); } catch (err) { return; }
  await self.clients.claim();
})));
self.addEventListener("message", e => {
  const port = e.ports[0];
  if (!port) return;
  const task = async () => {
    if (e.source && e.source.scriptURL === self.location.href && e.data && e.data.stage) {
      if (!navigator.locks) return 0;
      selection(e.data.stage);
      await staging(() => prepare(e.data.stage, true));
      return 1;
    }
    if (!e.source || !e.source.url || !e.source.url.startsWith(scope)) return 0;
    if (e.data === "save") {
      const url = e.source.url.split(/[?#]/)[0].replace(/\/index\.html$/, "/");
      if (!routes.has(url)) return 0;
      // A timed-out stage can still own its rollback lock. Wait outside
      // the selection lock so a retry can queue with the waiting worker.
      if (self.registration.waiting) await staging(() => {});
      await locked(confirm);
      return 2;
    }
    // A nested mirror can also address the parent registration. Only its own
    // controller may read or change a selection.
    const source = e.source.url.split(/[?#]/)[0];
    if (![scope, scope+"index.html", scope+"home.html"].includes(source)) return 0;
    if (!(await self.clients.matchAll({type:"window"})).some(c => c.id === e.source.id)) return 0;
    if (e.data === "kept" || e.data === "groups") {
      return locked(async () => {
        const record = await saved().catch(() => null);
        if (!record) return {damaged:true};
        let groups;
        try {
          groups = await currentGroups(record);
          if (e.data === "groups") await release(groups.active);
        } catch (error) {
          if (e.data === "groups") return {unavailable:true};
          throw error;
        }
        if (e.data === "kept") {
          if (groups.active.length) await stage(groups.active);
          return groups.active;
        }
        const ids = groups.pending || groups.active;
        const next = self.registration.waiting;
        if (ids.length && (next || groups.pending)) {
          if (!next || self.registration.installing) return Object.assign({},groups,{retry:true});
          try { await stageNext(next, ids); }
          catch (error) { return Object.assign({},groups,{retry:true, staging:error.name==="TimeoutError"}); }
        }
        return groups;
      });
    }
    if (e.data && e.data.keep) return choose(e.data.keep, e.data.until, e.source.id);
    return 0;
  };
  e.waitUntil(task().then(result => port.postMessage(result), () => port.postMessage(0)));
});
self.addEventListener("fetch", e => {
  const url = new URL(e.request.url);
  url.search = url.hash = "";
  const entry = routes.get(url.href.replace(/\/index\.html$/, "/"));
  if (entry && e.request.method === "GET") e.respondWith(verified(entry, null, true, true));
});
