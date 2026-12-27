"""Read the actual first three verses before and after an interrupted transfer."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread, Event
from playwright.sync_api import sync_playwright
import os

release=Event()
root=Path("build/site")
editions=["en","es","fr","zh-Hans","zh-Hant"]


class Site(SimpleHTTPRequestHandler):
    def __init__(self,*args):
        super().__init__(*args,directory=str(root))

    def log_message(self,*args):
        pass

    def copyfile(self,f,out):
        if self.path.endswith("holy-bible.html"):
            out.write(f.read(16384))
            out.flush()
            release.wait(12)
        super().copyfile(f,out)


def check(engine, browser, origin, lang):
    page=browser.new_page(viewport={"width":320,"height":640},has_touch=True,service_workers="block")
    page.set_default_timeout(7000)
    path=("" if lang=="en" else "editions/"+lang+"/")+"holy-bible.html"
    assert (root/path).stat().st_size < 1000000
    release.clear()
    page.goto(origin+path+"#find",wait_until="commit")
    page.wait_for_selector("#preface")
    assert page.locator("html").get_attribute("lang")==lang
    assert page.locator("#bar").is_visible() and not page.locator("#start").is_visible()
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth && !window.waiting && !document.querySelector('#part-bible')")
    if engine=="chromium" and os.environ.get("SAMPLES"):
        page.screenshot(path=Path(os.environ["SAMPLES"])/f"{engine}-{lang}.png")
    preview=page.locator("#preface div").text_content()
    heading=page.locator("#preface b").text_content()
    release.set()
    page.wait_for_selector("#q",timeout=240000)
    assert page.evaluate("document.activeElement.id==='q'")
    assert not page.locator("#preface").is_visible()
    assert page.evaluate("NAMES[42]+' 1'")==heading
    expected=page.evaluate(r"""()=>lines(chapters[starts[42]]).split('\x05').slice(1,4)
        .map((v,i)=>(i+1)+' '+v.trim()).join(' ')""")
    assert preview==expected,(lang,preview,expected)
    page.keyboard.press("Escape")
    page.evaluate("document.activeElement.blur()")
    page.keyboard.press("/")
    page.fill("#q",heading+":3")
    page.keyboard.press("Enter")
    assert page.locator("#where").text_content()==heading+":3"
    print(engine,lang,"first 16 KiB, exact verses and keyboard lookup passed",flush=True)
    page.close()


with ThreadingHTTPServer(("127.0.0.1",0),Site) as server,sync_playwright() as pw:
    Thread(target=server.serve_forever,daemon=True).start()
    origin=f"http://127.0.0.1:{server.server_port}/"
    for engine in (pw.chromium,pw.webkit):
        if os.environ.get("ENGINE",engine.name)!=engine.name:
            continue
        b=engine.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if engine==pw.webkit else None)
        for lang in editions:
            check(engine.name,b,origin,lang)
        b.close()
    server.shutdown()
