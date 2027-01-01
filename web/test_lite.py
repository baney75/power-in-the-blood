"""Run after the site build. Test a scoped static mirror without external requests."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from tempfile import TemporaryDirectory
from threading import Thread
from playwright.sync_api import sync_playwright, Error
import os
import re

root = Path("build/site").resolve()
names = {"en":"John", "es":"Juan", "fr":"Jean", "zh-Hans":"约翰福音", "zh-Hant":"約翰福音"}


class Site(SimpleHTTPRequestHandler):
    def __init__(self,*args):
        super().__init__(*args,directory=folder)

    def log_message(self,*args):
        pass

    def end_headers(self):
        if "blocked" in self.path:
            self.send_header("Content-Security-Policy","script-src 'none'")
        super().end_headers()

    def copyfile(self, f, out):
        if self.path.endswith("lite/en/1.html"):
            out.write(b"wrong book")
        else:
            try:
                super().copyfile(f,out)
            except (ConnectionResetError,BrokenPipeError):
                pass


def open_page(p, route, target=None):
    try:
        p.goto(origin+route)
    except Error:
        if not target:
            raise
    if target:
        p.wait_for_url(origin+target)


def check(browser, engine):
    def tab(script="",js=True):
        p=browser.new_page(viewport={"width":280,"height":520},java_script_enabled=js,
                           has_touch=True,locale="fr-CA",service_workers="block")
        p.set_default_timeout(10000)
        if script:
            p.add_init_script(script)
        return p

    p=tab(js=False)
    open_page(p,"","home.html")
    p.tap("#read")
    p.wait_for_url(origin+"lite/en/42.html")
    assert p.inner_text("h2")=="John 1"
    p.tap('nav a[href="books.html"]')
    p.tap('a[href="../es/books.html"]')
    p.locator('a[href$="#c3"][href^="42-"]').first.focus()
    p.keyboard.press("Enter")
    p.wait_for_url("**/42-2.html#c3")
    assert p.locator("#c3").inner_text()=="Juan 3"
    p.close()

    for route in ("", "read.html", "editions/es/holy-bible.html"):
        p=tab()
        open_page(p,route+"?blocked")
        p.tap("#simple")
        p.wait_for_url("**/lite/*/42.html")
        p.close()

    p=tab("window.WebAssembly=undefined")
    open_page(p,"home.html")
    assert p.get_attribute("#read","href")=="lite/fr/42.html"
    p.tap("#read")
    p.wait_for_url(origin+"lite/fr/42.html")
    for lang,name in names.items():
        route=("" if lang=="en" else "editions/"+lang+"/")+"holy-bible.html"
        open_page(p,route,"lite/"+lang+"/42.html")
        assert p.inner_text("h2")==name+" 1"
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth")
        assert not p.locator("script").count()
        assert p.locator("p").count()==51
        if os.getenv("SAMPLES"):
            p.screenshot(path=Path(os.environ["SAMPLES"])/f"{engine}-{lang}.png")
    open_page(p,"read.html","lite/en/42.html")
    p.close()
    for script, route in [
        ("WebAssembly.instantiate=()=>Promise.reject(Error())","read.html"),
        ("window.Worker=function(){throw Error('blocked')}","holy-bible.html"),
        ("""window.Worker=class {postMessage(){setTimeout(()=>this.onmessage({
            data:{kind:'trouble'}}),10)}}""","holy-bible.html")
    ]:
        p=tab(script)
        open_page(p,route,"lite/en/42.html")
        p.close()

    p=tab("window.WebAssembly=undefined")
    requests=[]
    p.on("request",lambda r:requests.append(r.url))
    p.goto((root/"holy-bible.html").as_uri())
    assert p.url.startswith("file:") and not any("/lite/" in u for u in requests)
    p.close()

    p=tab()
    sent=[]
    p.on("request",lambda r:sent.append(r.url))
    open_page(p,"holy-bible.html")
    p.wait_for_selector("body[data-now=read]",timeout=240000)
    p.evaluate("window.dispatchEvent(new ErrorEvent('error'))")
    assert p.url==origin+"holy-bible.html" and not any("/lite/" in u for u in sent)
    assert p.locator("#text").inner_text()
    p.close()
    print(engine,"no JS, blocked scripts, five editions, worker and WASM failure, healthy startup passed",flush=True)


def offline(browser):
    p=browser.new_page()
    p.add_init_script("window.Worker=undefined")
    p.goto(origin+"home.html")
    p.wait_for_selector("#save.ready",timeout=120000)
    p.wait_for_function("!!navigator.serviceWorker.controller")
    p.context.set_offline(True)
    p.reload()
    p.wait_for_function("document.querySelector('#editionTitle').textContent.includes('Reconnect')")
    assert p.is_hidden("#read")
    p.context.set_offline(False)
    p.click("#read")
    p.wait_for_url(origin+"lite/en/42.html")
    assert p.evaluate("fetch('1.html').then(()=>false,()=>true)")
    p.context.set_offline(True)
    p.reload()
    assert p.inner_text("h2")=="John 1"
    open_page(p,"holy-bible.html","lite/en/42.html")
    p.close()
    # Async Worker error event without a trouble message still opens the plain reader.
    e = b.new_page()
    e.add_init_script("""
      window.Worker = function() {
        const w = new EventTarget();
        w.postMessage = () => setTimeout(() => w.dispatchEvent(new Event("error")), 10);
        w.terminate = () => {};
        return w;
      };
    """)
    open_page(e, "holy-bible.html", "lite/en/42.html")
    e.close()
    print("Corrupt page rejected and verified offline reopening passed")


if __name__=="__main__":
    for lang in names:
        directory=root/"lite"/lang
        toc=(directory/"books.html").read_text()
        assert len(re.findall(r'href="[^"]+#c\d+"',toc))==1189
        for file in directory.glob("*.html"):
            assert file.stat().st_size<=81920
            text=file.read_text()
            assert "<script" not in text and "\x05" not in text and "\x06" not in text
            for href in re.findall('href="([^"]+)"',text):
                assert (directory/href.split("#")[0]).is_file(),href
    with TemporaryDirectory() as folder, ThreadingHTTPServer(("127.0.0.1",0),Site) as server,sync_playwright() as pw:
        (Path(folder)/"mirror").symlink_to(root,target_is_directory=True)
        Thread(target=server.serve_forever,daemon=True).start()
        origin=f"http://127.0.0.1:{server.server_port}/mirror/"
        for engine in (pw.chromium,pw.webkit):
            if os.getenv("ENGINE",engine.name)!=engine.name:
                continue
            executable = os.getenv("WEBKIT_EXECUTABLE") if engine==pw.webkit else None
            b=engine.launch(executable_path=executable)
            check(b,engine.name)
            if engine==pw.chromium:
                offline(b)
            b.close()
        server.shutdown()
