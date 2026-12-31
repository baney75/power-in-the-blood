"""Run after the site build. Check the actual offline entry and isolated reading controls."""
import os
from test_signal import Site, ThreadingHTTPServer, Thread, Path, sync_playwright

# Inject only the decoded chapter fixture for repeatable typography and position checks.
# The saved-site test below opens the compressed English reader itself.
sample = r"""(() => {
  const data=Array(1189).fill('p\t\x05First\x01Footnote\x02 \x05Second\nq1\t\x05Third\nq2\t\x05Fourth');
  data[starts[18]+118]=Array.from({length:176},(_,i)=>'p\t\x05'+(i===165?'anchorword':'Verse')+' '+(i+1)).join('\n');
  start(data.join('\x07'));
})();"""
open_text = 'if (text) start(text); else { done = true; openFile(); }'


def fixture(browser):
    p=browser.new_page(is_mobile=True,has_touch=True,viewport={"width":280,"height":650})
    p.set_default_timeout(8000)
    errors=[]
    p.on("pageerror",lambda error: errors.append(str(error)))
    def route(r):
        path=Path("build/site")/r.request.url.split("reader.test/")[1]
        if path.name!="holy-bible.html":
            return r.abort()
        html=path.read_text()
        assert html.count(open_text)==1
        r.fulfill(content_type="text/html",body=html.replace(open_text,sample))
    p.route("**/*",route)
    def size():
        return p.locator("#text").evaluate("e=>getComputedStyle(e).fontSize")
    for lang in ["en","es","fr","zh-Hans","zh-Hant"]:
        p.goto("https://reader.test/"+("" if lang=="en" else "editions/"+lang+"/")+"holy-bible.html")
        p.tap("#locate")
        assert p.evaluate("Array.from(document.querySelectorAll('[id]'),e=>e.id).length===new Set(Array.from(document.querySelectorAll('[id]'),e=>e.id)).size")
        assert p.locator("#type button").evaluate_all("els=>els.every(e=>e.clientHeight>=42 && e.clientWidth>=42 && e.scrollWidth<=e.clientWidth)")
        assert size()=="20px"
        p.tap("#quietText")
        p.tap("#larger")
        assert p.locator("#text p").all_inner_texts()==["First Second","Third","Fourth"]
        assert p.locator("#text sup:visible").count()==0
        assert size()=="24px"
        p.reload()
        p.locator("#find").wait_for()
        assert size()=="24px" and p.get_attribute("#quietText","aria-pressed")=="true"
        p.tap("#locate")
        p.tap("#resetSize")
        assert p.locator("#text sup:visible").count()==4 and size()=="20px"
        p.reload()
        p.locator("#find").wait_for()
        assert size()=="20px" and p.get_attribute("#quietText","aria-pressed")=="false"
    for value in ["99","old","-1","1.5"]:
        p.evaluate("v=>localStorage.pibType=v",value)
        p.reload()
        p.locator("#find").wait_for()
        assert size()=="20px"
    p.add_init_script("Object.defineProperty(window,'localStorage',{get(){throw Error('denied')}})")
    p.reload()
    p.tap("#locate")
    p.tap("#quietText")
    p.tap("#find")
    p.fill("#q","anchorword")
    p.press("#q","Enter")
    p.locator("#text a").first.tap()
    assert p.locator("#text p").nth(165).evaluate("e=>e.getBoundingClientRect().top>60 && e.getBoundingClientRect().bottom<innerHeight")
    p.tap("#locate")
    p.tap("#larger")
    assert p.locator("#text p").nth(165).evaluate("e=>e.getBoundingClientRect().bottom<innerHeight")
    for _ in range(2):
        p.tap("#larger")
    assert p.is_disabled("#larger")
    for w,h in [(280,650),(568,280),(768,1024),(1024,768)]:
        p.set_viewport_size(dict(width=w,height=h))
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth")
    assert not errors,errors
    p.close()


def saved(browser,url):
    c=browser.new_context(is_mobile=True,has_touch=True,viewport={"width":390,"height":844})
    p=c.new_page()
    p.goto(url+"home.html#editions=en")
    p.wait_for_selector("#save.ready")
    p.close()
    c.set_offline(True)
    p=c.new_page()
    p.goto(url+"home.html#editions=en")
    p.tap("#read")
    p.wait_for_selector("#find",timeout=240000)
    assert p.inner_text("#where")=="John 1"
    p.tap("#locate")
    p.tap("#quietText")
    p.tap("#locate")
    assert "In the beginning" in p.inner_text("#text")
    p.tap("#find")
    p.fill("#q","Psalm 119:105")
    p.press("#q","Enter")
    assert "lamp" in p.inner_text("#text")
    c.close()


if __name__=="__main__":
    with ThreadingHTTPServer(("127.0.0.1",0),Site) as server,sync_playwright() as pw:
        Thread(target=server.serve_forever,daemon=True).start()
        for kind in (pw.chromium,pw.webkit):
            b=kind.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if kind==pw.webkit else None)
            fixture(b)
            print(kind.name,"layout, settings, reset, storage errors and search position passed")
            saved(b,f"http://127.0.0.1:{server.server_port}/")
            print(kind.name,"offline main reading link and Psalm 119:105 passed")
            b.close()
        server.shutdown()
