"""Run after build.sh with Python Playwright and Chromium. No internet or hardware needed."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright

class Site(SimpleHTTPRequestHandler):
    broken = None
    def __init__(self, *args):
        super().__init__(*args, directory="build/site")
    def log_message(self, *args):
        pass
    def do_GET(self):
        if self.path == "/read.html" and self.broken:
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
        page.goto(url)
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
        page.locator("#read").tap()
        page.get_by_text("The Beginning", exact=True).first.wait_for()
        assert page.evaluate('document.documentElement.dataset.mode') == 'light'
        page.keyboard.press("n")
        page.locator("#home").tap()
        page.locator("#read").tap()
        page.get_by_text("John 2:1", exact=False).first.wait_for()
        for path in ["boards/", "bluetooth/", "page/", "page/fast.wasm", "page/plain.wasm",
                     "page/the-whole-bible-no-internet-letter.pdf", "page/the-whole-bible-no-internet-a4.pdf"]:
            data = page.evaluate("async p => (await (await fetch(p)).arrayBuffer()).byteLength", path)
            assert data == (Path("build/site") / path / ("index.html" if path.endswith("/") else "")).stat().st_size
        context.close()
        print("Recovered from", status, "and reopened offline")
    browser.close()
    server.shutdown()
