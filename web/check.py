"""Run after build.sh with Python Playwright and Chromium. No internet or hardware needed."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright
from host_check import UPDATE, check_editions

class Site(SimpleHTTPRequestHandler):
    broken = None
    disconnected = False
    newer = False
    fail_pdf = False
    def __init__(self, *args):
        super().__init__(*args, directory="build/site")
    def log_message(self, *args):
        pass
    def do_GET(self):
        if self.disconnected:
            self.send_error(503)
            return
        if self.newer and self.path in ["/sw.js", "/page/the-whole-bible-no-internet-letter.pdf"]:
            import base64, hashlib
            pdf = Path("build/site/page/the-whole-bible-no-internet-letter.pdf").read_bytes()
            digest = lambda data: base64.b64encode(hashlib.sha256(data).digest())
            if self.path == "/sw.js":
                self.send_response(200)
                self.send_header("Content-Type", "text/javascript")
                self.end_headers()
                self.wfile.write(Path("build/site/sw.js").read_bytes().replace(digest(pdf),digest(pdf+b" ")))
            else:
                self.send_response(503 if self.fail_pdf else 200)
                self.end_headers()
                self.wfile.write(pdf+b" ")
        elif self.path == "/read.html" and self.broken:
            self.send_response(self.broken)
            self.end_headers()
            self.wfile.write(b"partial")
        else:
            super().do_GET()

with ThreadingHTTPServer(("127.0.0.1", 0), Site) as server, sync_playwright() as pw:
    Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_port}/"
    browser = pw.chromium.launch()
    for status in [206, 503, 200]:
        context = browser.new_context(viewport={"width": 390, "height": 844}, has_touch=True)
        page = context.new_page()
        page.set_default_timeout(10000)
        Site.broken = status
        page.goto(url + "home.html")
        page.locator("#retry").wait_for()
        assert page.evaluate("navigator.serviceWorker.controller === null")
        Site.broken = None
        page.locator("#retry").tap()
        page.locator("#save.ready").wait_for()
        context.set_offline(True)
        page.reload()
        page.locator("#save.ready").wait_for()
        assert not page.locator("#retry").is_visible()
        page.locator("#mode").tap()
        # The plain link is in the HTML. Offline selection verifies the saved reader before showing it.
        page.locator("#read").wait_for(state="visible")
        assert page.locator("#read").get_attribute("href") == "holy-bible.html"
        page.locator("#terminal").tap()
        page.get_by_text("The Beginning", exact=True).first.wait_for()
        assert page.evaluate('document.documentElement.dataset.mode') == 'light'
        page.keyboard.press("n")
        page.locator("#home").tap()
        page.locator("#read").wait_for(state="visible")
        assert page.locator("#read").get_attribute("href") == "holy-bible.html"
        page.locator("#terminal").tap()
        page.get_by_text("John 2:1", exact=False).first.wait_for()
        for path in ["boards/", "bluetooth/", "page/", "page/fast.wasm", "page/plain.wasm",
                     "page/the-whole-bible-no-internet-letter.pdf", "page/the-whole-bible-no-internet-a4.pdf"]:
            data = page.evaluate("async p => (await (await fetch(p)).arrayBuffer()).byteLength", path)
            assert data == (Path("build/site") / path / ("index.html" if path.endswith("/") else "")).stat().st_size
        context.close()
        print("Recovered from", status, "and reopened offline")
    # Check that direct visits also install, including when the original tab closes.
    for entry in ["page/", "read.html", "boards/", "bluetooth/"]:
        context = browser.new_context()
        page = context.new_page()
        page.goto(url+entry)
        page.wait_for_selector("#save.ready", state="attached", timeout=10000)
        context.set_offline(True)
        page.goto(url)
        page.locator("#save.ready").wait_for(timeout=10000)
        if entry != "bluetooth/":
            context.close()
    context.set_offline(False)
    page.evaluate("caches.open('other-app')")
    Site.newer = Site.fail_pdf = True
    assert page.evaluate(UPDATE) == "redundant"
    context.set_offline(True)
    page.reload()
    page.locator("#save.ready").wait_for()
    context.set_offline(False)
    Site.fail_pdf = False
    assert page.evaluate(UPDATE) == "installed"
    context.set_offline(True)
    size = "async()=> (await (await fetch('page/the-whole-bible-no-internet-letter.pdf')).arrayBuffer()).byteLength"
    original = page.evaluate(size)
    assert original > 900000
    page.close()
    page = context.new_page()
    page.goto(url)
    page.wait_for_function("async()=> (await navigator.serviceWorker.ready).waiting === null", timeout=10000)
    assert page.evaluate(size) == original + 1
    assert page.evaluate("caches.has('other-app')")
    page.locator("#save.ready").wait_for()
    context.set_offline(False)
    for name in ["home.html", "save.js"]:
        page.evaluate("""async name=>{
          const cache=await caches.open('pib:'+location.href);
          for(const key of await cache.keys()) if((await cache.match(key)).url.endsWith('/'+name))
            await cache.put(key,new Response('truncated'));
        }""", name)
        page.reload()
        page.locator("#save.ready").wait_for()
    Site.disconnected = True
    page.evaluate("""async()=>{
      const cache=await caches.open('pib:'+location.href);
      const key=(await cache.keys())[0];await cache.put(key,new Response('truncated'))
    }""")
    page.evaluate("()=>{document.getElementById('retry').click()}")
    page.locator("#retry").wait_for(timeout=8000)
    assert "Couldn’t" in page.locator("#save").inner_text()
    print("Direct entry, failed upgrade, successful retry and cache damage passed")
    check_editions(browser)
    browser.close()
    server.shutdown()
