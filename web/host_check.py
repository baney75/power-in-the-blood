"""Exercise two GitHub Pages-style installations on one origin, with a changing release."""
from base64 import b64encode
from hashlib import sha256
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread, Event
from tempfile import TemporaryDirectory
from zipfile import ZipFile
from subprocess import run
import sys

ES, FR, ZH = [f"editions/{id}/holy-bible.html" for id in ("es", "fr", "zh-Hant")]


UPDATE = """async automatic => {
  const r = await navigator.serviceWorker.ready;
  return new Promise((ok,no) => {
    function observe(w) {
      if (!w) return;
      const changed = () => {
        if (['installed','redundant'].includes(w.state)) ok(w.state);
      };
      w.onstatechange = changed;
      changed();
    }
    r.onupdatefound = () => observe(r.installing);
    if (automatic) {
      const now = Date.now;
      Date.now = () => now() + 1800001;
      dispatchEvent(new Event("online"));
      Date.now = now;
    } else r.update().then(() => observe(r.installing), no);
    setTimeout(()=>no(Error('no update: '+r.installing?.state+' / '+r.waiting?.state)),30000);
  })
}"""


def digest(data):
    return b64encode(sha256(data).digest())


def check_editions(browser):
    run([sys.executable, "web/export.py"], check=True)
    with TemporaryDirectory() as temp, ZipFile("build/bible-site.zip") as archive:
        archive.extractall(temp)
        exercise(browser, Path(temp))


def exercise(browser, root):
    changed = {file: (root / file).read_bytes() + b"\n" for file in ("home.html", ES, FR, ZH)}
    worker = (root / "sw.js").read_bytes()
    catalog = (root / "editions.js").read_bytes()
    for path, data in changed.items():
        before = digest(data[:-1])+b'",'+str(len(data)-1).encode()
        catalog = catalog.replace(before, digest(data)+b'",'+str(len(data)).encode())
    changed["editions.js"] = catalog
    for path, data in changed.items():
        worker = worker.replace(digest((root / path).read_bytes()), digest(data))
    # Fail the first promotion write. The activated worker must recover offline.
    worker = b"""
    const put = Cache.prototype.put;
    Cache.prototype.put = async function(key, value) {
      if (String(key).includes("/offline/sha256-") && await (await caches.open("injected")).match("full"))
        throw new DOMException("full", "QuotaExceededError");
      if (String(key).endsWith("/offline/selection")) {
        const proof = await caches.open("injected");
        if (!await proof.match("failed")) {
          await put.call(proof, "failed", new Response("once"));
          throw Error("promotion interrupted");
        }
      }
      return put.call(this, key, value);
    };
    self.addEventListener("message", e => {
      if (e.data?.stage?.join() === "fr") e.waitUntil(caches.open("injected").then(c=>c.put("retry",new Response("yes"))));
    });
    const keys = Cache.prototype.keys;
    Cache.prototype.keys = async function() {
      const proof = await caches.open("injected");
      if (!await proof.match("armed")) return keys.call(this);
      await put.call(proof, "cleanup", new Response("skipped"));
      return [];
    };
    """ + worker
    requests = []
    paused, resume = Event(), Event()
    stalled, fail = Event(), Event()
    slow, finish = Event(), Event()
    fetching, release_fetch = Event(), Event()

    class Host(SimpleHTTPRequestHandler):
        newer = False
        old_upgrade = False
        removed = False
        locks = True
        failure = None
        stall = False
        recovering = False
        delayed = None

        def __init__(self, *args):
            super().__init__(*args, directory=root)

        def log_message(self, *args):
            pass

        def end_headers(self):
            # Only the worker cache should supply the bytes during recovery.
            if self.path.endswith("holy-bible.html"):
                self.send_header("Cache-Control", "no-store")
            super().end_headers()

        def do_GET(self):
            request = self.path
            requests.append(request)
            first = not self.path.startswith(("/b/", "/old/"))
            path = self.path = (request[1:] if first else request.split("/",2)[2]) or "index.html"
            if request == "/old/sw.js":
                if self.old_upgrade:
                    paused.set()
                    assert resume.wait(15)
                self.send_response(200)
                self.send_header("Content-Type", "text/javascript")
                self.end_headers()
                if not self.locks:
                    self.wfile.write(b"Object.defineProperty(navigator,'locks',{value:undefined});\n")
                self.wfile.write((root / "sw.js").read_bytes() + (b"\n" if self.old_upgrade else b""))
                return
            if first and path == self.delayed:
                fetching.set()
                assert release_fetch.wait(55)
                if self.delayed:
                    self.send_error(503)
                    return
            if first and path == FR and self.recovering:
                slow.set()
                assert finish.wait(20)
            if first and path == ZH and self.stall:
                stalled.set()
                assert fail.wait(70)
                self.send_error(503)
                return
            if first and path == ES and self.failure:
                if self.failure == "redirect":
                    self.send_response(302)
                    self.send_header("Location", "/b/" + ES)
                    self.end_headers()
                    return
                if self.failure == "drop":
                    self.send_response(200)
                    self.send_header("Content-Length", str(len(changed[ES])))
                    self.end_headers()
                    self.wfile.write(changed[ES][:8192])
                    self.close_connection = True
                    return
                self.send_response(self.failure)
                self.end_headers()
                self.wfile.write(b"wrong file")
                return
            if first and self.newer and (path in changed or path == "sw.js"):
                self.send_response(200)
                self.send_header("Content-Type", self.guess_type(path))
                self.end_headers()
                script = worker.replace(ES.encode(), b"editions/xx/holy-bible.html") if self.removed else worker
                self.wfile.write(script if path == "sw.js" else changed[path])
                return
            super().do_GET()

    with ThreadingHTTPServer(("127.0.0.1", 0), Host) as server:
        Thread(target=server.serve_forever, daemon=True).start()
        origin = f"http://127.0.0.1:{server.server_port}/"
        context = browser.new_context()
        context.set_default_timeout(12000)

        external = []
        context.on("request", lambda req: external.append(req.url) if req.url.startswith(("http:", "https:")) and not req.url.startswith(origin) else None)

        def opened(prefix):
            tab = context.new_page()
            tab.goto(origin + prefix)
            tab.wait_for_selector("#save.ready", state="attached")
            return tab

        def check(tab, ids, new=False):
            assert tab.evaluate("keptEditions()") == ids
            for file in ["home.html"] + [("holy-bible.html" if id=="en" else f"editions/{id}/holy-bible.html") for id in ids]:
                expected = changed[file] if new and file in changed else (root / file).read_bytes()
                assert tab.evaluate("""async file => {
                  const raw = await (await fetch(file)).arrayBuffer();
                  return btoa(String.fromCharCode(...new Uint8Array(await crypto.subtle.digest("SHA-256", raw))));
                }""", file) == digest(expected).decode()

        def keep(tab, ids, status="Saved offline"):
            for box in tab.locator("#editions input").all():
                box.set_checked(box.input_value() in ids)
            tab.locator("#keepSet").press("Enter")
            tab.wait_for_function("!document.querySelector('#keepSet').disabled")
            assert status in tab.inner_text("#keptState"), tab.inner_text("#keptState")

        a, b = opened(""), opened("b/")
        assert not [p for p in requests if "/editions/" in p]
        reject = "ids => keepEditions(ids).then(() => false, () => true)"
        for ids in [[], ["es", "es"], ["../fr"], ["en"] * 6, ["unknown"], "fr"]:
            assert a.evaluate(reject, ids)
        # A failed first save must survive a successful read of an empty record.
        Host.failure=503
        a.evaluate("""() => {
          const submit=window.keepEditions, read=window.keptEditions;
          window.keptEditions=async groups=>{
            const result=await read(groups); if(groups) window.restored=result; return result;
          };
          window.keepEditions=ids=>{ dispatchEvent(new Event("offlineverified")); return submit(ids); };
        }""")
        keep(a, ["es"], "Retry")
        a.wait_for_function("window.restored?.active.length===0")
        assert "Retry" in a.inner_text("#keptState")
        a.select_option("#locale","fr")
        assert "Réessayez" in a.inner_text("#keptState")
        a.select_option("#locale","en")
        Host.failure=None
        a.reload()
        a.wait_for_selector("#save.ready", state="attached")
        print("Empty saved group did not erase the failed first Keep")
        keep(a, ["fr"])
        keep(b, ["zh-Hant"])
        assert {p for p in requests if "/editions/" in p} == {"/" + ES, "/" + FR, "/b/" + ZH}
        # The selection write can finish after its client reply port expires.
        delay=context.new_page()
        delay.add_init_script("""{
          const send=ServiceWorker.prototype.postMessage, timer=window.setTimeout;
          window.setTimeout=(fn,ms,...args)=>timer(fn,window.shorten && ms===60000?100:ms,...args);
          ServiceWorker.prototype.postMessage=function(msg,ports){
            if (msg?.keep) {
              window.shorten=!!window.expireBoth; window.posted=true;
              if(window.expireBoth) msg.until=0;
              if(window.deadlineOnly) msg.until=window.deadline=Date.now()+250;
              if (window.rejectWrite) {
                msg.until=0;
                ports=[new MessageChannel().port2]; // lose the reply, force a readback
              }
            }
            if ((msg==="groups" || msg==="confirm") && window.rejectWrite) window.readbacks=(window.readbacks||0)+1;
            if ((msg==="groups" || msg==="confirm") && window.retryRead) {
              ports[0].postMessage({active:["en","fr"],pending:null,retry:true});
              return;
            }
            return send.call(this,msg,ports);
          };
        }""")
        delay.goto(origin)
        delay.wait_for_selector("#save.ready", state="attached")
        delay.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        # Same-size replacement must not pass a length-only readback.
        for count,(wanted,retry) in enumerate([(["en"],False),(["en","fr"],False),(["en","fr"],True)],1):
            for box in delay.locator("#editions input").all():
                box.set_checked(box.input_value() in wanted)
            delay.evaluate("""retry=>{
              window.shorten=window.rejectWrite=true; window.retryRead=retry;
              document.querySelector("#keepSet").click();
            }""",retry)
            delay.wait_for_function("!document.querySelector('#keepSet').disabled")
            assert "Retry" in delay.inner_text("#keptState")
            assert delay.evaluate("window.readbacks")==count
            delay.evaluate("window.retryRead=window.rejectWrite=window.posted=false")
            check(delay, ["fr"])
        context.set_offline(True)
        observer=opened("")
        check(observer, ["fr"])
        observer.close()
        # Keep the identical French group but lose a required shell file and
        # drop the failure reply. Intact readers alone cannot confirm the save.
        delay.locator('#editions input[value=en]').uncheck()
        assert delay.locator('#editions input[value=fr]').is_checked()
        delay.evaluate("""async hash=>{
          const scope=new URL("./",location.href).href, key=scope+"offline/sha256-"+hash;
          const c=await caches.open("pib:"+scope), original=await c.match(key);
          if (!original || !await c.delete(key)) throw Error("missing shell fixture");
          window.restoreFile=()=>c.put(key,original);
          window.shorten=window.rejectWrite=true;
          document.querySelector("#keepSet").click();
        }""",digest((root/"languages.js").read_bytes()).decode())
        delay.wait_for_function("!document.querySelector('#keepSet').disabled")
        assert "Retry" in delay.inner_text("#keptState"), "missing shell confirmed"
        assert delay.evaluate("window.readbacks")==4
        delay.evaluate("""() => {
          window.rejectWrite=window.posted=false;
          const read=window.keptEditions;
          window.keptEditions=async (flag,...args)=>{
            try { return await read(flag,...args); }
            finally { if (flag) window.refreshed=true; }
          };
        }""")
        def resume_picker(event):
            delay.evaluate("""event=>{
              window.refreshed=false;
              if(event==="pageshow") dispatchEvent(new PageTransitionEvent(event,{persisted:true}));
              else document.dispatchEvent(new Event(event));
            }""",event)
            delay.wait_for_function("window.refreshed")
        def unavailable():
            delay.wait_for_selector("#retry:not([hidden])", state="attached")
            assert not delay.locator("#save.ready").count()
            assert "Saved offline" not in delay.inner_text("#save")
        def remove_shell(tab,shell):
            tab.evaluate("""async hash=>{
                  const scope=new URL("./",location.href).href, key=scope+"offline/sha256-"+hash;
                  const c=await caches.open("pib:"+scope), original=await c.match(key);
                  if(!original || !await c.delete(key)) throw Error("missing home fixture");
                  window.restoreFile=()=>c.put(key,original);
                }""",digest((root/shell).read_bytes()).decode())
        for shell in ["languages.js","home.html","holy-bible.html"]:
            if shell!="languages.js":
                remove_shell(delay,shell)
                if shell=="home.html": keep(delay,["fr"],"Retry")
                else: resume_picker("visibilitychange")
            unavailable()
            for event in ["visibilitychange","pageshow"]:
                resume_picker(event)
                assert "Retry" in delay.inner_text("#keptState"), "resume confirmed missing "+shell
                unavailable()
            delay.evaluate("restoreFile()")
            resume_picker("pageshow")
            delay.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
            delay.wait_for_selector("#save.ready", state="attached")
            assert delay.locator("#retry").is_hidden()
            observer=opened("")
            check(observer,["fr"])
            observer.close()
        print("Both statuses refused all three damaged files on resume and recovered offline")
        delay.locator('#editions input[value=en]').check()
        print("Missing shell refused despite identical saved readers")
        context.set_offline(False)
        print("Uncommitted and unverified late writes refused, earlier group reopened offline")
        # Hold the real repair beyond the accelerated groups deadline, then fail it.
        for event,shell in [("visibilitychange","home.html"),("pageshow","holy-bible.html")]:
            delay.wait_for_function("navigator.onLine")
            fetching.clear()
            release_fetch.clear()
            Host.delayed=shell
            remove_shell(delay,shell)
            delay.evaluate("window.shorten=true")
            try:
                resume_picker(event)
                assert fetching.wait(5)
                assert "Retry" in delay.inner_text("#keptState")
                assert not delay.locator("#save.ready").count(), "expired groups left ready"
            finally:
                delay.evaluate("window.shorten=false")
                release_fetch.set()
            unavailable()
            Host.delayed=None
            resume_picker(event)
            delay.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
            delay.wait_for_selector("#save.ready",state="attached")
        print("Expired groups withdrew readiness, failed and recovered on both resume paths")
        fetching.clear()
        release_fetch.clear()
        Host.delayed="home.html"
        remove_shell(delay,Host.delayed)
        delay.evaluate("window.shorten=true")
        try:
            resume_picker("pageshow")
            assert fetching.wait(5)
            resume_picker("visibilitychange")
            assert "Retry" in delay.inner_text("#keptState")
            assert not delay.locator("#save.ready").count()
        finally:
            delay.evaluate("window.shorten=false")
            Host.delayed=None
            release_fetch.set()
        delay.wait_for_selector("#save.ready",state="attached")
        delay.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        assert delay.locator("#keptState span").count()==1
        assert delay.locator("#editions input[value=fr]").is_checked()
        assert delay.locator("#editions input[value=en]").is_checked()  # preserve edits
        print("Late active repair restored both statuses after overlapping timeouts")
        # Expire only the worker deadline. Leave the real reply port open.
        for match in [True,False]:
            delay.locator("#editions input[value=en]").set_checked(not match)
            fetching.clear()
            release_fetch.clear()
            Host.delayed="home.html"
            remove_shell(delay,Host.delayed)
            try:
                delay.evaluate("""() => {
                  window.refreshed=false;
                  window.deadlineOnly=true;
                  addEventListener("pickerverified",()=>{
                    document.querySelector("#editions input[value=es]").click();
                  },{once:true});
                }""")
                delay.locator("#keepSet").press("Enter")
                assert fetching.wait(5)
                delay.wait_for_function("Date.now()>window.deadline")
                assert delay.locator("#keepSet").is_disabled()
            finally:
                Host.delayed=None
                release_fetch.set()
            delay.wait_for_function("!document.querySelector('#keepSet').disabled")
            delay.wait_for_function("window.refreshed && document.querySelector('#save.ready')")
            assert ("Français" in delay.inner_text("#keptState"))==match
            assert ("Retry" in delay.inner_text("#keptState"))!=match
            assert delay.locator("#editions input[value=es]").is_checked()
            assert delay.locator("#editions input[value=en]").is_checked()!=match
            check(delay,["fr"])
            delay.evaluate("window.deadlineOnly=false")
            delay.locator("#editions input[value=es]").uncheck()
        print("Worker deadline expired before the Keep reply without committing or erasing edits")
        # A timed-out write can repair bytes even though its commit expired.
        # Only the already durable selection can be confirmed by a later read.
        for match in [True,False]:
            delay.locator("#editions input[value=en]").set_checked(not match)
            fetching.clear()
            release_fetch.clear()
            Host.delayed="home.html"
            remove_shell(delay,Host.delayed)
            try:
                delay.evaluate("""() => {
                  window.refreshed=false;
                  window.shorten=window.expireBoth=true;
                  document.querySelector("#keepSet").click();
                }""")
                assert fetching.wait(5)
                delay.wait_for_function("!document.querySelector('#keepSet').disabled")
                assert "Retry" in delay.inner_text("#keptState")
                assert not delay.locator("#save.ready").count()
            finally:
                delay.evaluate("window.expireBoth=window.shorten=false")
                Host.delayed=None
                release_fetch.set()
            delay.wait_for_selector("#save.ready",state="attached")
            delay.wait_for_function("window.refreshed")
            assert ("Français" in delay.inner_text("#keptState"))==match
            assert ("Retry" in delay.inner_text("#keptState"))!=match
            assert delay.locator("#editions input[value=en]").is_checked()!=match
            check(delay,["fr"])
        print("Expired Keep and readback recovered only the exact durable selection")
        keep(delay,["fr"])
        delay.locator("#editions input[value=en]").check()
        # A silent groups port gets one automatic retry per external resume.
        delay.evaluate("""() => {
          const send=ServiceWorker.prototype.postMessage;
          window.shorten=true; window.silentReads=0; window.probes=0;
          ServiceWorker.prototype.postMessage=function(msg,ports){
            if(msg==="groups"){ window.silentReads++; return; }
            if(msg==="save") window.probes++;
            return send.call(this,msg,ports);
          };
          window.resetPorts=()=>{ ServiceWorker.prototype.postMessage=send; window.shorten=false; };
        }""")
        for n,event in enumerate(["pageshow","visibilitychange"],1):
            resume_picker(event)
            delay.wait_for_function("n=>window.probes>=2*n && document.querySelector('#save.ready')",arg=n)
            assert delay.evaluate("window.silentReads")==2*n
            assert "Retry" in delay.inner_text("#keptState")
        delay.evaluate("resetPorts()")
        resume_picker("visibilitychange")
        delay.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        print("Silent worker retries were bounded and each explicit resume could recover")
        delay.evaluate("""async () => {
          const scope=new URL("./",location.href).href;
          await new Promise(ready=>navigator.locks.request("pib:"+scope,()=>new Promise(release=>{
            window.releaseWrite=release; ready();
          })));
          window.shorten=true;
          document.querySelector("#keepSet").click();
        }""")
        delay.wait_for_function("window.posted")
        delay.wait_for_function("""() => {
          if (!window.checkingLock) {
            window.checkingLock=true;
            navigator.locks.query().then(({pending})=>{
              window.queued=pending.filter(l=>l.name==="pib:"+new URL("./",location.href).href).length;
              window.checkingLock=false;
            });
          }
          return window.queued>=2;
        }""")
        delay.evaluate("releaseWrite()")
        delay.wait_for_function("document.querySelectorAll('#keptState span').length===2")
        check(delay, ["en","fr"])
        context.set_offline(True)
        delay.close()
        delay=opened("")
        check(delay, ["en","fr"])
        keep(delay, ["fr"])
        delay.close()
        context.set_offline(False)
        print("Late write reconciled under lock and verified after offline reopen")
        context.set_offline(True)  # No other tab can repair the fixture during eviction.
        # Both tabs lose a saved reader. Replacing it in one repairs both
        # status lines in the other without a network connection or a click.
        assert a.evaluate("""async hash=>{
          const scope=new URL("./",location.href).href;
          return (await caches.open("pib:"+scope)).delete(scope+"offline/sha256-"+hash);
        }""",digest((root/FR).read_bytes()).decode())
        lost, fix=context.new_page(), context.new_page()
        for tab in [lost,fix]:
            tab.goto(origin)
            tab.wait_for_selector("#retry:not([hidden])",state="attached")
            tab.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
        keep(fix, ["en"])
        for tab in [lost,fix]:
            tab.wait_for_function("document.querySelector('#keptState').textContent.includes('English')")
            tab.wait_for_selector("#save.ready",state="attached")
            assert tab.locator("#retry").is_hidden()
            check(tab,["en"])
            tab.close()
        reopened=opened("")
        check(reopened,["en"])
        reopened.close()
        context.set_offline(False)
        keep(a,["fr"])
        print("Both tabs recovered the offline shell after replacing a missing reader")
        context.set_offline(True)  # No other tab can repair the fixture during eviction.
        # A stored preference can differ from the actual, verified group.
        a.evaluate("""async hash => {
          localStorage.setItem("/pibEditions","es");
          const scope=new URL("./",location.href).href;
          await (await caches.open("pib:"+scope)).delete(scope+"offline/sha256-"+hash);
        }""", digest((root/FR).read_bytes()).decode())
        lost=context.new_page()
        lost.goto(origin)
        lost.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
        assert lost.locator('#editions input[value=es]').is_checked()
        context.set_offline(False)
        lost.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        assert lost.locator('#editions input[value=fr]').is_checked()
        lost.wait_for_selector("#save.ready", state="attached")
        check(lost, ["fr"])
        lost.close()
        print("Active reader restored after reconnect without navigation")
        # Hold a real repair past the picker deadline, without a reconnect.
        assert a.evaluate("""async hash => {
          localStorage.setItem("/pibEditions","es");
          const scope=new URL("./",location.href).href;
          return (await caches.open("pib:"+scope)).delete(scope+"offline/sha256-"+hash);
        }""", digest((root/FR).read_bytes()).decode())
        slow_tab=context.new_page()
        slow_tab.add_init_script("""{
          const timer=window.setTimeout;
          window.setTimeout=(fn,ms,...args)=>timer(fn,ms===60000?1500:ms,...args);
        }""")
        Host.recovering=True
        try:
            slow_tab.goto(origin)
            assert slow.wait(10)
            slow_tab.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
            assert slow_tab.locator('#editions input[value=es]').is_checked()
            assert not slow_tab.locator("#save.ready").count()
        finally:
            Host.recovering=False
            finish.set()
        slow_tab.wait_for_selector("#save.ready", state="attached")
        slow_tab.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        assert slow_tab.locator('#editions input[value=fr]').is_checked()
        assert not slow_tab.locator('#editions input[value=es]').is_checked()
        slow_tab.close()
        print("Initial slow verification restored the picker without a reconnect")
        # The parent scope also prefixes /b/. A nested page cannot modify the root selection.
        assert b.evaluate("""async () => {
          const parent=await navigator.serviceWorker.getRegistration("/");
          const ch = new MessageChannel();
          const reply = new Promise(resolve=>ch.port1.onmessage=e=>resolve(e.data));
          parent.active.postMessage({keep:["en"],until:Date.now()+5000},[ch.port2]);
          return await reply;
        }""") == 0
        check(a, ["fr"])
        check(b, ["zh-Hant"])

        # WebKit can re-fetch sw.js offline when an older registration used
        # different cache options. Only the exact installed controller may answer.
        context.set_offline(True)
        for wrong in ("scope", "script", "controller", ""):
            tab = context.new_page()
            tab.add_init_script("""{
              const sw = navigator.serviceWorker, get = sw.getRegistration.bind(sw);
              sw.register = async () => { throw TypeError("offline"); };
              const wrong = "%s";
              if (wrong) sw.getRegistration = async url => {
                const reg = await get(url);
                if (wrong === "scope") Object.defineProperty(reg, "scope", {value:location.origin + "/"});
                if (wrong === "script") Object.defineProperty(reg.active, "scriptURL", {value:location.origin + "/other.js"});
                if (wrong === "controller") Object.defineProperty(sw, "controller", {value:null});
                return reg;
              };
            }""" % wrong)
            tab.goto(origin + "b/")
            if wrong:
                tab.wait_for_selector("#retry:not([hidden])", state="attached")
                assert not tab.locator("#save.ready").count()
            else:
                tab.wait_for_selector("#save.ready", state="attached")
                check(tab, ["zh-Hant"])
            tab.close()
        context.set_offline(False)

        for fault in ["redirect", 206, 503, 200, "drop"]:
            Host.failure = fault
            assert a.evaluate(reject, ["es"]), fault
            check(a, ["fr"])
        assert "/b/" + ES not in requests
        Host.failure = None
        def damage(raw):
            a.evaluate("""async raw=>{
              const scope = new URL("./",location.href).href;
              await (await caches.open("pib:"+scope)).put(scope+"offline/selection",new Response(raw));
            }""", raw)
            assert a.evaluate("keptEditions()") == {"damaged": True}

        # Corrupt metadata blocks upgrades until the user explicitly replaces the group.
        for damaged in ["{", '["xx"]']:
            damage(damaged)
            a.reload()
            a.wait_for_function("document.querySelector('#keptState').textContent.includes('save again')")
            a.wait_for_selector("#retry:not([hidden])", state="attached")
            context.set_offline(True)
            a.evaluate("""() => {
              const submit=window.keepEditions, read=window.keptEditions;
              window.keepEditions=ids=>{ dispatchEvent(new Event("online")); return submit(ids); };
              window.keptEditions=async flag=>{
                const groups=await read(flag); if(flag) window.rechecked=groups; return groups;
              };
            }""")
            keep(a, ["es"], "Retry")
            a.wait_for_function("window.rechecked?.damaged")
            assert "Retry" in a.inner_text("#keptState")
            assert "save again" in a.inner_text("#keptState")
            a.select_option("#locale","fr")
            assert "Réessayez" in a.inner_text("#keptState")
            assert "enregistrez à nouveau" in a.inner_text("#keptState")
            a.select_option("#locale","en")
            assert "save again" in a.inner_text("#keptState")
            keep(a, ["fr"])
            a.wait_for_selector("#save.ready", state="attached")
            assert a.locator("#retry").is_hidden()
            check(a, ["fr"])
            context.set_offline(False)
        print("Failed replacement reported and both offline statuses recovered")
        print("Damaged selection instructions survived language changes until replacement")
        # Change languages during a real Keep request on both outcomes.
        for fault in [503, None]:
            Host.failure=fault
            a.locator('#editions input[value=es]').check()
            a.evaluate("""() => {
              const submit=window.keepEditions;
              window.keepEditions=ids=>new Promise((ok,no)=>{
                window.resumeKeep=()=>{ window.keepEditions=submit; submit(ids).then(ok,no); };
              });
              document.querySelector('#keepSet').click();
            }""")
            a.select_option("#locale","fr")
            assert a.inner_text("#keptState")=="Enregistrement…"
            a.evaluate("resumeKeep()")
            a.wait_for_function("!document.querySelector('#keepSet').disabled")
            assert ("Réessayez" if fault else "Enregistré hors ligne") in a.inner_text("#keptState")
            a.select_option("#locale","en")
            check(a, ["fr"] if fault else ["es","fr"])
        print("Saving stayed localized until failure and success")
        old = opened("old/")
        # A saved reader must survive loss of Web Locks, even during install.
        keep(old, ["en","fr"])
        check(old, ["en","fr"])
        Host.locks = False
        assert old.evaluate(UPDATE) == "installed"
        old.close()
        old = opened("old/")
        check(old, ["en","fr"])
        terminal_link = old.locator('#downloads a[download][href="read.html"]')
        old.evaluate("""() => {
          const read=window.readerBytes;
          window.readerBytes=id=>new Promise((ok,no)=>{
            window.releaseDownload=()=>id==="fr"?no(Error("damaged")):read(id).then(ok,no);
          });
        }""")
        french=old.locator('[data-edition="fr"]')
        french.click()
        old.select_option("#locale","fr")
        assert "Vérification" in french.inner_text()
        old.evaluate("releaseDownload()")
        old.wait_for_function("""document.querySelector('[data-edition="fr"]').textContent.includes('Réessayez')""")
        terminal_link.click()
        old.select_option("#locale","es")
        assert "Verificando" in terminal_link.inner_text()
        with old.expect_download() as old_copy:
            old.evaluate("releaseDownload()")
        assert old_copy.value.path().read_bytes() == (root / "read.html").read_bytes()
        assert terminal_link.inner_text()=="Lector de terminal · inglés"
        assert "Inténtalo" in french.inner_text()
        old.select_option("#locale","en")
        print("Download progress, failure and success stayed localized")
        assert old.evaluate(reject, ["es"])
        # Only the nested installation is updating during this check.
        Host.old_upgrade = True
        old.evaluate("()=>{window.updateResult=("+UPDATE+")()}")
        assert paused.wait(10)
        try:
            check(old, ["en","fr"])
            assert old.evaluate(reject, ["es"])
        finally:
            resume.set()
        assert old.evaluate("updateResult") == "installed"
        old.locator("#keepSet").click()
        old.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
        check(old, ["en","fr"])
        context.set_offline(True)
        old.close()
        reopened = opened("old/")
        check(reopened, ["en","fr"])
        reopened.close()
        context.set_offline(False)
        Host.removed = Host.newer = True
        a.bring_to_front()
        assert a.evaluate(UPDATE, True) == "redundant"
        Host.removed, Host.failure = False, "drop"
        home, script = changed["home.html"], worker
        for variant in [b"first",b"second",b"third"]:
            changed["home.html"] = home+variant
            worker = script.replace(digest(home),digest(home+variant))
            result = a.evaluate(UPDATE)
            assert result == "redundant", (variant, result, requests[-10:])
            # No orphan shell or reserve after repeated interrupted installations.
            assert not a.evaluate("""async hash => {
              const scope = new URL("./",location.href).href;
              const c=await caches.open("pib:"+scope);
              return !!await c.match(scope+"offline/sha256-"+hash) ||
                     !!await c.match(scope+"offline/reserve/sha256-"+hash);
            }""", digest(changed["home.html"]).decode())
        changed["home.html"], worker = home, script
        print("Reclaimed three abandoned releases without touching active readers")
        context.set_offline(True)
        a.close()
        a = opened("")
        check(a, ["es","fr"])
        check(b, ["zh-Hant"])
        context.set_offline(False)
        Host.failure = None
        assert a.evaluate(UPDATE) == "installed"
        check(a, ["es","fr"])
        # Add another edition while the update waits, then close the last old client.
        ids = ["en","es","fr","zh-Hans","zh-Hant"]
        # ZH was never requested by the root. The old digest no longer exists on the host.
        assert "/"+ZH not in requests
        damage('{"v":1,"active":["es","fr"],"pending":["xx"]}')
        a.reload()
        a.wait_for_selector("#retry:not([hidden])", state="attached")
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('save again')")
        keep(a, ["fr"], "Ready after closing")
        a.wait_for_selector("#save.ready", state="attached")
        assert a.locator("#retry").is_hidden()
        other=opened("home.html")
        other.wait_for_function("document.querySelector('#keptState').textContent.includes('Français')")
        keep(other, ["es"], "Ready after closing")
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('Español')")
        assert "Français" not in a.inner_text("#keptState")
        assert a.locator('#editions input[value=fr]').is_checked()
        assert not a.locator('#editions input[value=es]').is_checked()
        # Simulate a suspended client that missed the next worker notification.
        other.evaluate("""() => {
          window.silence=e=>e.stopImmediatePropagation();
          navigator.serviceWorker.addEventListener("message",window.silence,true);
        }""")
        keep(a, ["zh-Hans"], "Ready after closing")
        assert a.locator("#need").is_hidden()
        keep(a, ids, "Ready after closing")
        other.evaluate("""() => {
          navigator.serviceWorker.removeEventListener("message",window.silence,true);
          dispatchEvent(new PageTransitionEvent("pageshow",{persisted:true}));
        }""")
        other.wait_for_function("document.querySelectorAll('#keptState span').length===5")
        assert other.locator('#editions input:checked').count()==1
        assert other.locator('#editions input[value=es]').is_checked()
        other.close()
        print("Pending replacement notified other tabs and restored suspended tabs without changing edits")
        check(a, ["es","fr"])
        # Damage only the waiting manifest's copy. Offline, keep the working
        # readers and withhold the promise until the waiting worker verifies it.
        def corrupt(path):
            a.evaluate("""async hash => {
              const scope = new URL("./",location.href).href;
              const cache = await caches.open("pib:"+scope);
              const key = scope+"offline/sha256-"+hash;
              if (!await cache.match(key)) throw Error("missing staged file");
              await cache.put(key, new Response("damaged"));
            }""", digest(changed[path]).decode())

        # Staging can finish after its own 30-second port has closed, while
        # the active copy is still usable. Preserve the untouched pending set.
        fetching.clear()
        release_fetch.clear()
        Host.delayed=ES
        corrupt(ES)
        try:
            a.evaluate("dispatchEvent(new PageTransitionEvent('pageshow',{persisted:true}))")
            assert fetching.wait(8)
            a.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')",timeout=45000)
        finally:
            Host.delayed=None
            release_fetch.set()
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('Ready after closing')")
        assert a.locator("#keptState span").count()==5
        a.wait_for_selector("#save.ready",state="attached")
        check(a,["es","fr"])
        print("Late waiting reader verified after staging timeout without another event")
        # A direct Keep has its own stage deadline. Recovery must compare
        # the previously committed pending group, never the active group.
        keep(a,["fr"],"Ready after closing")
        a.evaluate("""() => {
          const send=ServiceWorker.prototype.postMessage;
          window.readCount=0;
          ServiceWorker.prototype.postMessage=function(msg,ports){
            if(msg==="groups") window.readCount++;
            return send.call(this,msg,ports);
          };
          window.restoreSend=()=>{ ServiceWorker.prototype.postMessage=send; };
        }""")
        for wanted in [["fr"],["es","fr"]]:
            for box in a.locator("#editions input").all():
                box.set_checked(box.input_value() in wanted)
            fetching.clear()
            release_fetch.clear()
            Host.delayed=FR
            corrupt(FR)
            try:
                a.evaluate("window.readCount=0")
                a.locator("#keepSet").press("Enter")
                assert fetching.wait(8)
                a.wait_for_function("!document.querySelector('#keepSet').disabled",timeout=45000)
                assert "Retry" in a.inner_text("#keptState")
                a.locator("#editions input[value=en]").check()
            finally:
                Host.delayed=None
                release_fetch.set()
            a.wait_for_selector("#save.ready",state="attached")
            a.wait_for_function("window.readCount===1")
            assert a.evaluate("async()=>{await keptEditions();return window.readCount}") == 1
            if wanted==["fr"]:
                a.wait_for_function("document.querySelector('#keptState').textContent.includes('Ready after closing')")
                assert a.locator("#keptState span").all_inner_texts()==["Français"]
            else:
                assert "Retry" in a.inner_text("#keptState")
                assert not a.locator("#keptState span").count()
            assert a.locator("#editions input[value=en]").is_checked()
            assert a.locator("#editions input[value=es]").is_checked()==("es" in wanted)
            assert a.evaluate("async()=> (await keptEditions(true)).pending")==["fr"]
            check(a,["es","fr"])
        a.evaluate("restoreSend()")
        keep(a,ids,"Ready after closing")
        print("Direct Keep confirmed only matching pending French after late staging and preserved edits")
        corrupt(ES)
        Host.failure = 503
        context.set_offline(True)
        another = opened("home.html")
        another.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
        assert "Ready after closing" not in another.inner_text("#keptState")
        check(another, ["es","fr"])
        keep(a, ["zh-Hans", "zh-Hant", "es"], "Retry")
        a.wait_for_selector("#save.ready",state="attached")
        assert a.locator("#retry").is_hidden() and "Retry" in a.inner_text("#keptState")
        print("Damaged waiting reader left the active shell ready")
        for event in ["visibilitychange","pageshow"]:
            def resume():
                another.evaluate("""event=>{
                  if(event==="pageshow") dispatchEvent(new PageTransitionEvent(event,{persisted:true}));
                  else document.dispatchEvent(new Event(event));
                }""",event)
            remove_shell(another,"home.html")
            resume()
            another.wait_for_selector("#retry:not([hidden])",state="attached")
            assert "Retry" in another.inner_text("#keptState")
            another.evaluate("restoreFile()")
            resume()
            another.wait_for_selector("#save.ready",state="attached")
            assert another.locator("#retry").is_hidden() and "Retry" in another.inner_text("#keptState")
        print("Active copy recovered independently of damaged waiting reader on both resume paths")
        a.locator('#editions input[value=es]').uncheck()
        assert a.locator("#need").is_visible()
        keep(a, ids, "Retry")
        a.select_option("#locale", "fr")
        assert "Réessayez" in a.inner_text("#keptState")
        a.select_option("#locale", "en")
        assert "Retry" in a.inner_text("#keptState")
        another.locator('#editions input[value=fr]').uncheck()
        another.evaluate("""() => {
          window.printEditions=()=>new Promise(resolve=>window.finishPrint=resolve);
          document.getElementById("printSet").click();
        }""")
        a.evaluate("""() => {
          window.keepEditions=()=>new Promise((_,reject)=>window.failKeep=reject);
          document.getElementById("keepSet").click();
        }""")
        Host.failure = None
        context.set_offline(False)
        for client in [another,a]:
            client.wait_for_function("navigator.onLine")
        another.evaluate("finishPrint()")
        a.evaluate("failKeep()")
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('Ready after closing')")
        another.wait_for_function("document.querySelector('#keptState').textContent.includes('Ready after closing')")
        assert another.locator("#editions input:checked").count() == 4
        assert another.locator("#keptState span").count() == 5
        check(another, ["es","fr"])
        another.close()
        print("Reconnected during print and failed Keep without losing edits")
        print("Damaged waiting reader refused offline and repaired on reconnect")
        print("Pending group restored separately from active readers")
        context.set_offline(True)
        # Close without reconnecting after losing both reader and shell entries.
        damaged_files=("home.html", "editions.js", ES)
        for path in damaged_files:
            corrupt(path)
            assert a.evaluate("async () => (await keptEditions(true)).retry") is True
            context.set_offline(False)
            assert not a.evaluate("async () => !!(await keptEditions(true)).retry")
            context.set_offline(True)
            assert not a.evaluate("async () => !!(await keptEditions(true)).retry")
        print("Each waiting file independently rejected and reverified offline")
        for path in damaged_files:
            corrupt(path)
        a.close()
        b.close()
        a = opened("")
        check(a, ids, new=True)
        assert a.evaluate("""async () => {
          const scope = new URL("./", location.href).href;
          const cache = await caches.open("pib:" + scope);
          const entry = await (await cache.match(scope + "offline/selection")).json();
          return !!await (await caches.open("injected")).match("failed") && entry.pending === null;
        }""")
        print("Failed activation write recovered offline")
        print("Waiting shell, catalogue and reader restored offline from verified copies")
        a.wait_for_function("document.querySelectorAll('#editions input:checked').length === 5")
        a.set_viewport_size({"width":280, "height":650})
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('繁體中文')")
        assert a.evaluate("document.body.scrollWidth<=innerWidth")
        with a.expect_download() as out:
            a.locator('[data-edition="fr"]').click()
        assert out.value.path().read_bytes() == changed[FR]
        with a.expect_download() as out:
            a.locator('#downloads a[download][href="read.html"]').press("Enter")
        assert out.value.path().read_bytes() == (root / "read.html").read_bytes()
        # After the interrupted activation, a new save wins over the earlier group.
        keep(a, ["es"])
        check(a, ["es"], new=True)
        context.set_offline(False)
        Host.newer = False
        assert a.evaluate(UPDATE) == "installed"
        a.close()
        context.set_offline(True)
        a = opened("")
        check(a, ["es"])
        print("Interrupted promotion, newer selection and offline upgrade passed")
        context.set_offline(False)
        for raw in ["{", '{"v":1,"active":["es"],"pending":["xx"]}']:
            damage(raw)
            Host.newer = True
            assert a.evaluate(UPDATE) == "redundant"
            Host.newer = False
            keep(a, ["es"])
            check(a, ["es"])
        Host.newer = True
        assert a.evaluate(UPDATE) == "installed"
        # A timed-out request still owns its staging writes. Retry just French
        # while the other reader is stalled, then let the first batch fail.
        Host.stall = True
        a.evaluate("""async () => {
          const proof=await caches.open("injected");
          await proof.delete("retry");
          await proof.delete("cleanup");
          await proof.put("armed",new Response("yes"));
        }""")
        try:
            a.evaluate("() => { window.firstSave = keepEditions(['fr','zh-Hant']).then(()=>false,()=>true); }")
            assert stalled.wait(10)
            assert a.evaluate("firstSave")
            a.evaluate("() => { window.nextSave = keepEditions(['fr']); }")
            assert a.evaluate("""async () => {
              const proof=await caches.open("injected");
              const ours=lock=>lock.name==="pib:"+location.href+":staging";
              for (let i=0;i<200;i++) {
                const {held,pending}=await navigator.locks.query();
                if (held.some(ours) && pending.some(ours) && await proof.match("retry")) return true;
                await new Promise(resolve=>setTimeout(resolve,25));
              }
              return false;
            }"""), "French retry never queued behind the stalled transfer"
        finally:
            Host.stall = False
            fail.set()
        assert a.evaluate("nextSave") == {"pending":["fr"]}
        a.close()
        context.set_offline(True)
        a = opened("")
        check(a, ["fr"], new=True)
        assert a.evaluate("""async hash => {
          const proof=await caches.open("injected"), cache=await caches.open("pib:"+location.href);
          const entry=await (await cache.match(location.href+"offline/selection")).json();
          const retained=await cache.match(location.href+"offline/sha256-"+hash);
          await proof.delete("armed");
          return !!await proof.match("cleanup") && !!retained && entry.active.join()==="fr" && entry.pending===null;
        }""",digest((root/"home.html").read_bytes()).decode())
        print("Timed out two-reader stage, retried French and verified interrupted cleanup")
        keep(a, ["es"])
        check(a, ["es"], new=True)
        context.set_offline(False)
        Host.newer = False
        assert a.evaluate(UPDATE) == "installed"
        a.close()
        context.set_offline(True)
        a = opened("")
        check(a, ["es"])
        print("Spanish survived a further update after interrupted cleanup")
        print("Damaged metadata repaired before fresh installation")
        context.set_offline(False)
        Host.newer = True
        assert a.evaluate(UPDATE) == "installed"
        context.set_offline(True)
        corrupt(ES)
        snapshot = a.evaluate("keptEditions(true)")
        assert snapshot["retry"] and snapshot["pending"] is None
        check(a, ["es"])
        corrupt("home.html")
        a.evaluate('localStorage.setItem("/pibEditions","fr")')
        a.evaluate('async () => (await caches.open("injected")).put("full",new Response("yes"))')
        a.close()
        a = context.new_page()
        a.goto(origin)
        a.wait_for_selector("#retry:not([hidden])", state="attached")
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('Retry')")
        assert a.locator('#editions input[value=fr]').is_checked()
        for path in ["home.html", ES]:
            raw = a.evaluate("""async p => (await fetch(p)).text()""", path)
            assert raw.encode() == changed[path]
        a.evaluate('async () => (await caches.open("injected")).delete("full")')
        a.locator("#retry").click()
        a.wait_for_selector("#save.ready", state="attached")
        a.wait_for_function("document.querySelector('#keptState').textContent.includes('Español')")
        assert a.locator('#editions input[value=es]').is_checked()
        assert not a.locator('#editions input[value=fr]').is_checked()
        print("Manual shell retry restored the verified Spanish picker")
        check(a, ["es"], new=True)
        assert not a.evaluate("""async () => {
          const c=await caches.open("pib:"+location.href);
          return (await c.keys()).some(k=>k.url.includes("/reserve/"));
        }""")
        print("Unchanged group recovered despite a damaged replacement offline")
        print("Full storage served verified reserves until durable cleanup")
        context.set_offline(False)
        Host.newer = False
        assert a.evaluate(UPDATE) == "installed"
        context.set_offline(True)
        for path in ["home.html", ES]:
            a.evaluate("""async hash=>{
              const c=await caches.open("pib:"+location.href);
              for(const prefix of ["","reserve/"]) {
                const k=location.href+"offline/"+prefix+"sha256-"+hash;
                const bytes=new Uint8Array(await (await c.match(k)).arrayBuffer());
                bytes[0]^=1; await c.put(k,new Response(bytes));
              }
            }""",digest((root/path).read_bytes()).decode())
        a.close()
        a = context.new_page()
        a.goto(origin+"boards/")
        for path in ["home.html", ES]:
            assert a.evaluate('p=>fetch("/"+p).then(()=>false,()=>true)', path)
        assert a.evaluate("""async hash=>{
          const scope=new URL("../",location.href).href;
          return !!await (await caches.open("pib:"+scope)).match(scope+"offline/sha256-"+hash);
        }""",digest(changed[ES]).decode())
        context.set_offline(False)
        a.goto(origin)
        a.wait_for_selector("#save.ready",state="attached")
        context.set_offline(True)
        check(a,["es"])
        print("Wrong same-size reserves rejected, previous entries preserved and retry verified")
        check(opened("b/"), ["zh-Hant"])
        assert not external, external
        context.close()
        server.shutdown()
        print("Kept editions, two scopes, interrupted update and offline activation passed")
