"""Tests third-world network, low-storage, light-mode contrast, and legacy-browser resilience."""
import re
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
import time
from playwright.sync_api import sync_playwright

RUNTIME_FILES = [
    "web/save.js",
    "web/sw.js",
    "web/languages.js",
    "web/signal.js",
    "web/sound.js",
    "web/modem.js",
    "web/home.html",
    "web/theme.html",
    "web/index.html",
    "web/bluetooth/index.html",
    "web/esp32/index.html",
]


def check_es2017_compat():
    # Reject syntax/APIs unsupported on Android 6-9 WebView (Chrome <66/<86), KaiOS 2.5, and iOS 12-13.
    bad = re.compile(r"\?\.(?!\d)|\?\?|\|\|=|&&=|\.replaceAll\(|catch\s*\{|\.replaceChildren\(|Promise\.allSettled")
    for rel in RUNTIME_FILES:
        text = Path(rel).read_text(encoding="utf-8")
        hits = bad.findall(text)
        assert not hits, f"{rel} contains unsupported syntax/API for legacy WebViews: {hits}"
    print("Legacy browser ES2017 syntax and API check passed across", len(RUNTIME_FILES), "runtime files")


class Site(SimpleHTTPRequestHandler):
    delay = 0.0

    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory="build/site", **kwargs)

    def do_GET(self):
        if self.delay and (self.path.endswith(".pdf") or self.path.endswith(".wasm") or self.path.endswith(".html")):
            time.sleep(self.delay)
        super().do_GET()

    def log_message(self, *args):
        pass


def check_resilience():
    with ThreadingHTTPServer(("127.0.0.1", 0), Site) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        url = f"http://127.0.0.1:{server.server_port}/home.html"
        browser = pw.chromium.launch()

        # 1. Data Saver / 2G guard: do not silently download megabytes on cold load; direct #keepSet works.
        ctx = browser.new_context(viewport={"width": 390, "height": 844})
        page = ctx.new_page()
        page.add_init_script("""
          Object.defineProperty(navigator, 'connection', {
            configurable: true,
            get: () => ({ saveData: true, effectiveType: '2g' })
          });
          window.__persistCalls = 0;
          if (navigator.storage) {
            const orig = navigator.storage.persist && navigator.storage.persist.bind(navigator.storage);
            navigator.storage.persist = () => { window.__persistCalls++; return orig ? orig() : Promise.resolve(true); };
          }
        """)
        requests = []
        page.on("request", lambda r: requests.append(r.url))
        page.goto(url, wait_until="networkidle")
        page.wait_for_timeout(400)
        assert page.locator("#retry").is_visible(), "Retry/save button should be visible in Data Saver mode"
        assert "Data saver" in page.locator("#save").inner_text(), page.locator("#save").inner_text()
        assert page.locator("#retry").inner_text() == "Save offline"
        page.select_option("#locale", "es")
        assert page.locator("#retry").inner_text() == "Guardar sin conexión"
        page.select_option("#locale", "en")
        assert not any(r.endswith("/read.html") or r.endswith(".pdf") for r in requests), f"Data Saver downloaded heavy assets: {requests}"
        for width in (320, 390):
            page.set_viewport_size({"width":width, "height":844})
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")
            assert page.get_attribute("#plainLink", "href") == "holy-bible.html"
            page.click("#read")
            assert page.url.endswith("/lite/en/42.html")
            assert "In the beginning" in page.inner_text("body")
            assert not any(r.endswith(("holy-bible.html", "read.html", ".pdf")) for r in requests)
            page.goto(url)
        # Clicking #keepSet directly under Data Saver (without clicking #retry first) initializes SW and saves.
        page.locator("#keepSet").click()
        page.wait_for_function("!document.getElementById('keepSet').disabled", timeout=30000)
        page.locator("#save.ready").wait_for(timeout=30000)
        assert page.get_attribute("#read","href") == "holy-bible.html"
        assert page.evaluate("window.__persistCalls >= 1"), "navigator.storage.persist() was not requested"
        print("Data Saver guard, direct #keepSet save, and navigator.storage.persist() passed")

        # 2. Light mode button contrast check (outline buttons must never render white text on #fffaf0 linen).
        page.locator("#mode").click()
        assert page.locator("html").get_attribute("data-mode") == "light"
        for sel in ["#printSet", "#keepSet", "#sendSet", "#bySound"]:
            color = page.locator(sel).evaluate("e => getComputedStyle(e).color")
            assert color != "rgb(255, 255, 255)", f"Light mode outline button {sel} rendered invisible white text: {color}"
        print("Light mode button contrast passed")

        # 3. Legacy <dialog> fallback without showModal/close/open or Element.prototype.replaceChildren.
        page.evaluate("""() => {
          Element.prototype.replaceChildren = undefined;
          for (const id of ['beam', 'sound']) {
            const d = document.getElementById(id);
            d.showModal = undefined;
            d.close = undefined;
            Object.defineProperty(d, 'open', { configurable: true, get: () => undefined });
          }
        }""")
        errors = []
        page.on("pageerror", lambda e: errors.append(str(e)))
        page.locator("#sendSet").click()
        assert page.locator("#beam").get_attribute("open") is not None
        page.evaluate("dispatchEvent(new Event('resize'))")
        page.locator("#beamClose").click()
        assert page.locator("#beam").get_attribute("open") is None
        page.locator("#bySound").click()
        assert page.locator("#sound").get_attribute("open") is not None
        page.locator("#soundClose").click()
        assert page.locator("#sound").get_attribute("open") is None
        assert not errors, f"Legacy dialog fallback threw errors: {errors}"
        print("Legacy <dialog> fallback passed")
        ctx.close()

        # Switching from 2G to Wi-Fi must not strand the initial deferral.
        switched = browser.new_context()
        page = switched.new_page()
        page.add_init_script("Object.defineProperty(navigator,'connection',{configurable:true,value:{effectiveType:'2g'}})")
        page.goto(url)
        assert page.inner_text("#retry") == "Save offline"
        page.evaluate("Object.defineProperty(navigator, 'connection', {value: {saveData:false,effectiveType:'4g'}})")
        assert page.evaluate("keptEditions(true)") == {"active": [], "pending": None}
        page.click("#keepSet")
        page.wait_for_selector("#save.ready")
        page.wait_for_selector("#keepSet:enabled")
        assert page.evaluate("keptEditions()") == ["en"]
        switched.close()
        print("Direct Keep after switching from 2G to Wi-Fi passed")

        # 4. Cold-install progress streaming during throttled download (without breaking MessagePort RPC).
        Site.delay = 0.08
        ctx2 = browser.new_context(viewport={"width": 390, "height": 844})
        p2 = ctx2.new_page()
        p2.add_init_script("""
          window.__seenProgress = [];
          const orig = Object.getOwnPropertyDescriptor(Node.prototype, 'textContent').set;
          Object.defineProperty(Node.prototype, 'textContent', {
            set(v) {
              if (this && this.id === 'save' && /\\d+\\/\\d+/.test(String(v))) window.__seenProgress.push(String(v));
              return orig.call(this, v);
            }
          });
        """)
        p2.goto(url)
        p2.locator("#save.ready").wait_for(timeout=45000)
        seen = p2.evaluate("window.__seenProgress")
        assert len(seen) >= 1, f"Expected live cold-install progress updates during throttled download, got: {seen}"
        steps = [int(x.split()[-1].split("/")[0]) for x in seen]
        assert steps == sorted(set(steps)), steps
        size = p2.evaluate("""async () => {
          const c = await caches.open("pib:" + location.origin + "/");
          const files = await c.matchAll();
          return (await Promise.all(files.map(async f => (await f.arrayBuffer()).byteLength))).reduce((a,b)=>a+b,0);
        }""")
        assert 4500000 <= size < 5500000, f"Update offline size estimate: {size}"
        Site.delay = 0.0
        ctx2.close()
        print("Cold-install live progress streaming passed:", seen[:3])

        browser.close()
        server.shutdown()


if __name__ == "__main__":
    chapters = list(Path("build/site/lite").glob("*/42.html"))
    assert len(chapters) == 5 and all(c.stat().st_size < 8000 for c in chapters)
    check_es2017_compat()
    check_resilience()
