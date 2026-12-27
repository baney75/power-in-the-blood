"""Exercise two GitHub Pages-style installations on one origin, with a changing release."""
from base64 import b64encode
from hashlib import sha256
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread

ROOT = Path("build/site")
ES, FR, ZH = [f"editions/{id}/holy-bible.html" for id in ("es", "fr", "zh-Hant")]


UPDATE = """async automatic => {
  const r = await navigator.serviceWorker.ready;
  return new Promise((ok,no) => {
    r.onupdatefound=()=>{const w=r.installing; w.onstatechange=()=>{
      if(['installed','redundant'].includes(w.state)) ok(w.state)
    }};
    if (automatic) {
      const now = Date.now;
      Date.now = () => now() + 1800001;
      dispatchEvent(new Event("online"));
      Date.now = now;
    } else r.update().catch(no);
    setTimeout(()=>no(Error('no update')),10000);
  })
}"""


def digest(data):
    return b64encode(sha256(data).digest())


def check_editions(browser):
    changed = {file: (ROOT / file).read_bytes() + b"\n" for file in ("home.html", ES, FR, ZH)}
    worker = (ROOT / "sw.js").read_bytes()
    for path, data in changed.items():
        worker = worker.replace(digest(data[:-1]), digest(data))
    requests = []

    class Host(SimpleHTTPRequestHandler):
        newer = False
        removed = False
        failure = None

        def __init__(self, *args):
            super().__init__(*args, directory=ROOT)

        def log_message(self, *args):
            pass

        def do_GET(self):
            if not self.path.startswith(("/a/", "/b/")):
                return self.send_error(404)
            requests.append(self.path)
            first = self.path.startswith("/a/")
            path = self.path = self.path[3:]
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

        def opened(prefix):
            tab = context.new_page()
            tab.goto(origin + prefix + "/home.html")
            tab.wait_for_selector("#save.ready", state="attached")
            return tab

        def check(tab, ids, new=False):
            assert tab.evaluate("keptEditions()") == ids
            for file in ["home.html"] + [f"editions/{id}/holy-bible.html" for id in ids if id != "en"]:
                expected = changed[file] if new and file in changed else (ROOT / file).read_bytes()
                assert tab.evaluate("""async file => {
                  const raw = await (await fetch(file)).arrayBuffer();
                  return btoa(String.fromCharCode(...new Uint8Array(await crypto.subtle.digest("SHA-256", raw))));
                }""", file) == digest(expected).decode()

        a, b = opened("a"), opened("b")
        assert not [p for p in requests if "/editions/" in p]
        reject = "ids => keepEditions(ids).then(() => false, () => true)"
        for ids in [[], ["es", "es"], ["../fr"], ["en"] * 6, ["unknown"], "fr"]:
            assert a.evaluate(reject, ids)
        assert a.evaluate("keepEditions(['fr'])") == ["fr"]
        assert b.evaluate("keepEditions(['zh-Hant'])") == ["zh-Hant"]
        assert {p for p in requests if "/editions/" in p} == {"/a/" + FR, "/b/" + ZH}
        for fault in ["redirect", 206, 503, 200, "drop"]:
            Host.failure = fault
            assert a.evaluate(reject, ["es"]), fault
            check(a, ["fr"])
        assert "/b/" + ES not in requests
        Host.failure = None
        # Have the old copy available when the server starts returning the next release.
        assert a.evaluate("keepEditions(['zh-Hant'])") == ["zh-Hant"]
        assert a.evaluate("keepEditions(['es','fr'])") == ["es", "fr"]
        Host.newer = Host.removed = True
        a.bring_to_front()
        assert a.evaluate(UPDATE, True) == "redundant"
        Host.removed, Host.failure = False, "drop"
        assert a.evaluate(UPDATE) == "redundant"
        # The new shell was staged before the interrupted edition. It must remain invisible.
        assert a.evaluate("""async hash => {
          const scope = new URL("./",location.href).href;
          return !!await (await caches.open("pib:"+scope)).match(scope+"offline/sha256-"+hash);
        }""", digest(changed["home.html"]).decode())
        context.set_offline(True)
        a.close()
        a = opened("a")
        check(a, ["es","fr"])
        check(b, ["zh-Hant"])
        context.set_offline(False)
        Host.failure = None
        assert a.evaluate(UPDATE) == "installed"
        check(a, ["es","fr"])
        # Add another edition while the update waits, then close the last old client.
        ids = ["en","es","fr","zh-Hans","zh-Hant"]
        assert a.evaluate("ids => keepEditions(ids)", ids) == ids
        context.set_offline(True)
        a.close()
        b.close()
        check(opened("a"), ids, new=True)
        check(opened("b"), ["zh-Hant"])
        context.close()
        server.shutdown()
        print("Kept editions, two scopes, interrupted update and offline activation passed")
