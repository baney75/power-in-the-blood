"""Tests third-world network, low-storage, and legacy-browser resilience."""
import os
import re
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright

RUNTIME_FILES = [
    "web/save.js",
    "web/sw.js",
    "web/languages.js",
    "web/signal.js",
    "web/sound.js",
    "web/modem.js",
    "web/index.html",
    "web/bluetooth/index.html",
    "web/esp32/index.html",
]


def check_es2017_compat():
    # Reject optional chaining, nullish coalescing, logical assignment, and replaceAll
    # in browser runtime scripts so older Android WebViews (Chrome <85) and iOS <14 parse cleanly.
    bad = re.compile(r"\?\.(?!\d)|\?\?|\|\|=|&&=|\.replaceAll\(")
    for rel in RUNTIME_FILES:
        text = Path(rel).read_text(encoding="utf-8")
        hits = bad.findall(text)
        assert not hits, f"{rel} contains unsupported syntax for legacy WebViews: {hits}"
    print("Legacy browser syntax check passed across", len(RUNTIME_FILES), "runtime files")


class Site(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory="build/site", **kwargs)

    def log_message(self, *args):
        pass


def check_resilience():
    with ThreadingHTTPServer(("127.0.0.1", 0), Site) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{server.server_port}/home.html"
        browser = pw.chromium.launch()

        # 1. Data Saver / 2G guard: do not silently download megabytes on cold load.
        ctx = browser.new_context(viewport={"width": 390, "height": 844})
        page = ctx.new_page()
        page.add_init_script("""
          Object.defineProperty(navigator, 'connection', {
            configurable: true,
            get: () => ({ saveData: true, effectiveType: '2g' })
          });
          window.__persistCalls = 0;
          if (navigator.storage) {
            const orig = navigator.storage.persist?.bind(navigator.storage);
            navigator.storage.persist = () => { window.__persistCalls++; return orig ? orig() : Promise.resolve(true); };
          }
        """)
        requests = []
        page.on("request", lambda r: requests.append(r.url))
        page.goto(url, wait_until="networkidle")
        page.wait_for_timeout(400)
        assert page.locator("#retry").is_visible(), "Retry/save button should be visible in Data Saver mode"
        assert "Data saver" in page.locator("#save").inner_text(), page.locator("#save").inner_text()
        assert not any(r.endswith("/read.html") or r.endswith(".pdf") for r in requests), f"Data Saver downloaded heavy assets: {requests}"
        # Explicit user tap on Retry/Save proceeds and requests persistent storage.
        page.locator("#retry").click()
        page.locator("#save.ready").wait_for(timeout=30000)
        assert page.evaluate("window.__persistCalls >= 1"), "navigator.storage.persist() was not requested"
        print("Data Saver guard, explicit save, and navigator.storage.persist() passed")

        # 2. Legacy <dialog> fallback without showModal/close (iOS 12-15.3 / old WebViews).
        page.evaluate("""() => {
          for (const id of ['beam', 'sound']) {
            const d = document.getElementById(id);
            d.showModal = undefined;
            d.close = undefined;
          }
        }""")
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.locator("#sendSet").click()
        assert page.locator("#beam").get_attribute("open") is not None
        page.locator("#beamClose").click()
        assert page.locator("#beam").get_attribute("open") is None
        page.locator("#bySound").click()
        assert page.locator("#sound").get_attribute("open") is not None
        page.locator("#soundClose").click()
        assert page.locator("#sound").get_attribute("open") is None
        assert not errors, f"Legacy dialog fallback threw errors: {errors}"
        print("Legacy <dialog> fallback passed")
        ctx.close()
        browser.close()
        server.shutdown()


if __name__ == "__main__":
    check_es2017_compat()
    check_resilience()
