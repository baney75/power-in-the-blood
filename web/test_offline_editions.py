"""Use the actual service worker and a cold browser profile after building the site."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright

ROOT = Path("build/site").resolve()
IDS = ["en", "es", "fr", "zh-Hans", "zh-Hant"]


class Site(SimpleHTTPRequestHandler):
    requested = []

    def do_GET(self):
        self.requested.append(self.path)
        super().do_GET()

    def __init__(self, *args):
        super().__init__(*args, directory=str(ROOT))

    def log_message(self, *args):
        pass


def offline(browser):
    with ThreadingHTTPServer(("127.0.0.1", 0), Site) as server, browser.new_context() as context:
        Thread(target=server.serve_forever, daemon=True).start()
        origin = f"http://127.0.0.1:{server.server_port}/"
        page = context.new_page()
        page.goto(origin+"home.html")
        page.locator("#save.ready").wait_for()
        assert not any(path.startswith("/editions/") for path in Site.requested)
        page.wait_for_function("!!navigator.serviceWorker.controller")

        def reader(lang):
            return origin+("" if lang=="en" else "editions/"+lang+"/")+"holy-bible.html"

        for lang in IDS[1:]:
            page.evaluate("async url => (await (await fetch(url)).arrayBuffer()).byteLength", reader(lang))
        context.set_offline(True)
        for lang in IDS+[IDS[0]]:
            page.goto(reader(lang)+"#find")
            page.wait_for_function("document.activeElement.id==='q'", timeout=200000)
            spec = json.loads(Path(f"sheet/editions/{lang}.json").read_text()) if lang!="en" else None
            book = spec["books"][42] if spec else "John"
            page.fill("#q", book+" 3:16")
            page.keyboard.press("Enter")
            assert page.locator("#text h2").inner_text() == book+" 3:16"
            page.click("#giveOpen")
            with page.expect_download() as export:
                page.click("#plain")
            text = export.value.path().read_text()
            assert text.startswith(spec["credit"] if spec else "The Holy Bible, Berean Standard Bible")
            assert book+" 3\n" in text
            print(lang, book, "3:16 and plain text passed offline", flush=True)
        server.shutdown()


with sync_playwright() as pw:
    browser = pw.chromium.launch()
    offline(browser)
    browser.close()
