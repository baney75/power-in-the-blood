"""Run after building the site. Set SLOW_SAVE=50 to exercise the old 45s limit."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread, Event
from time import sleep, monotonic
import os
from hashlib import sha256
from playwright.sync_api import sync_playwright

root = Path("build/site")
resume = Event()
sent = []


class Site(SimpleHTTPRequestHandler):
    def __init__(self, *args):
        super().__init__(*args, directory=str(root))

    def log_message(self, *args):
        pass

    def translate_path(self, path):
        return super().translate_path(path.removeprefix("/mirror"))

    def copyfile(self, f, out):
        sent.append((self.path, os.fstat(f.fileno()).st_size))
        if self.path == "/read.html" and not resume.is_set():
            out.write(f.read(8192))
            out.flush()
            resume.wait(12)
        if self.path == "/sw.js" and getattr(Site,"damage",False):
            data = f.read()
            marker = b'const a4Parts = ["'
            pos = data.index(marker)+len(marker)
            out.write(data[:pos]+b"A"+data[pos+1:])
            return
        if self.path.endswith("letter.pdf") and not getattr(Site,"damage",False):
            sleep(float(os.environ.get("SLOW_SAVE", "0")))
        super().copyfile(f, out)


with ThreadingHTTPServer(("127.0.0.1", 0), Site) as server, sync_playwright() as pw:
    Thread(target=server.serve_forever, daemon=True).start()
    origin = f"http://127.0.0.1:{server.server_port}/"
    for engine in [pw.chromium, pw.webkit]:
        path = os.environ.get("WEBKIT_EXECUTABLE") if engine == pw.webkit else None
        browser = engine.launch(executable_path=path)
        resume.clear()
        page = browser.new_page(viewport=dict(width=320, height=568), service_workers="block")
        start = monotonic()
        page.goto(origin+"read.html", wait_until="commit")
        page.locator("#opening p").first.wait_for(timeout=4000)
        print(engine.name, "readable at 8192 bytes in", round(monotonic()-start, 3), "s")
        assert not page.locator("#bar").is_visible()
        assert page.locator("#opening strong").is_visible()
        assert page.evaluate("document.querySelector('#opening').scrollWidth <= innerWidth")
        assert "the Word was God" in page.inner_text("#opening")
        assert page.locator("#opening a").last.is_visible()
        resume.set()
        page.locator("#opening").wait_for(state="detached")
        page.wait_for_function("document.activeElement.id==='t' && t.innerText.includes('Beginning')")
        page.keyboard.press("n")
        page.wait_for_function("t.innerText.includes('John 2:1')")
        page.reload()
        page.wait_for_function("t.innerText.includes('John 2:1')")
        page.close()
        for scripts in (False, True):
            page = browser.new_page(java_script_enabled=scripts, service_workers="block")
            if scripts:
                page.add_init_script("window.WebAssembly=undefined")
            page.goto(origin+"mirror/read.html")
            if scripts:
                page.wait_for_url(origin+"mirror/lite/en/42.html")
                assert page.inner_text("h2") == "John 1"
                page.close()
                continue
            plain = page.get_by_role("link", name="Read the Bible as a plain page")
            assert plain.is_visible() and not page.locator("#bar").is_visible()
            assert not page.get_by_text("Opening the full Bible…").is_visible()
            assert page.locator("#opening footer").is_visible() == scripts
            assert plain.evaluate("a=>a.href") == origin+"mirror/bible.html"
            page.close()
        if engine == pw.chromium:
            sent.clear()
            page = browser.new_page()
            page.goto(origin+"home.html")
            page.wait_for_selector("#save.ready, #retry:not([hidden])", timeout=100000)
            assert page.locator("#save.ready").count() == 1
            assert sum(n for _, n in sent) <= 5151967 - 900000
            paths = [p for p, _ in sent]
            assert not any(p.endswith("a4.pdf") for p in paths)
            assert paths.count("/read.html") == 1
            assert paths.index("/read.html") < paths.index("/holy-bible.html")
            print("cold save including home, scripts and worker", sum(n for _, n in sent), "bytes")
            page.context.set_offline(True)
            for size in ("a4", "letter"):
                path = "page/the-whole-bible-no-internet-" + size + ".pdf"
                digest = page.evaluate("""async path=>{
                  const pdf = await fetch(path);
                  if (!pdf.ok || !pdf.headers.get('Content-Type').includes('application/pdf')) return [];
                  return [...new Uint8Array(await crypto.subtle.digest('SHA-256',await pdf.arrayBuffer()))]
                }""", path)
                assert bytes(digest) == sha256((root/path).read_bytes()).digest()
            page.context.close()
            Site.damage = True
            sent.clear()
            page = browser.new_page()
            page.goto(origin+"home.html")
            page.locator("#save.ready").wait_for()
            assert any(path.endswith("a4.pdf") for path, _ in sent)
            Site.damage = False
        browser.close()
    server.shutdown()
