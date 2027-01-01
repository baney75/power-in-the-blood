"""Offline saved-site study, both mobile engines. Run after building the site."""
import os
from test_signal import Site, ThreadingHTTPServer, Thread, Path, sync_playwright


def check(browser, origin):
    context = browser.new_context(is_mobile=True, has_touch=True, viewport={"width":390,"height":844})
    context.set_default_timeout(150000)
    page = context.new_page()
    requests, errors = [], []
    context.on("request", lambda r: requests.append(r.url))
    context.on("page", lambda p: p.on("pageerror", lambda err: errors.append(str(err))))
    url = origin+"home.html#editions=en,fr,es"
    page.goto(url)
    page.wait_for_selector("#save.ready")
    assert not any("editions/" in x for x in requests)
    page.click("#keepSet")
    page.wait_for_selector("#keepSet:enabled")
    assert set(page.evaluate("keptEditions()")) == {"en","fr","es"}
    page.close()
    context.set_offline(True)
    page = context.new_page()
    page.goto(url)
    page.wait_for_selector("#learn")
    widths = [(280,650),(320,480),(568,280),(390,844),(844,390),(768,1024),(1024,768),(1366,1024)]
    for w,h in widths:
        page.set_viewport_size(dict(width=w,height=h))
        assert page.evaluate("document.documentElement.scrollWidth<=innerWidth"), (w,h)
        assert page.locator("#learn").is_visible()
    page.set_viewport_size(dict(width=390,height=844))
    page.click("#learn")
    page.locator("#study[open]").wait_for()
    print("Opened offline", page.inner_text("#study header"))
    def search(q):
        page.locator("#study header button").nth(1).click()
        page.fill("#study input", q)
        page.press("#study input","Enter")
    search("John 3:16")
    assert "agapao" in page.inner_text("#study")
    search("H7965")
    assert "shalom" in page.inner_text("#study")
    search("ἀγαπάω")
    assert "agapao" in page.inner_text("#study")
    assert "For God so loved" in page.inner_text("#study")
    page.get_by_role("button",name="Romans 5:8",exact=True).click()
    assert page.inner_text("#study strong") == "Romans 5:8"
    page.locator("#study header button").first.click()
    assert page.inner_text("#study strong") == "John 3:16"
    def fit():
        for w,h in widths:
            page.set_viewport_size(dict(width=w,height=h))
            assert page.locator("#study").evaluate("""e=> e.scrollWidth<=e.clientWidth &&
                e.getBoundingClientRect().width<=innerWidth && e.clientHeight<=innerHeight"""), (w,h)
    fit()
    print("Study orientation, word and return passed")
    # A bad transfer must not display or execute content. A retry still uses the verified decoder.
    page.evaluate("""() => {
      window.realFetch=window.fetch;
      window.fetch=async()=>new Response('<script>window.injected=true</script>');
    }""")
    select=page.locator("#study select")
    page.set_viewport_size(dict(width=568,height=280))
    select.select_option("es")
    page.locator("#study").get_by_text("Unavailable.",exact=False).wait_for()
    assert not page.evaluate("!!window.injected")
    assert page.locator("#study [role=status]").evaluate("""e=>{
        const modal=e.closest("dialog");
        const r=e.getBoundingClientRect();
        return r.top>=modal.querySelector("header").getBoundingClientRect().bottom &&
            r.top<modal.getBoundingClientRect().bottom;
    }""")
    page.evaluate("""() => {
      window.fetch=async()=>new Response(new ReadableStream({
        start(c){ c.enqueue(new Uint8Array(1000000)); }, cancel(){ window.capped=true; }
      }));
    }""")
    page.get_by_role("button",name="Retry").click()
    page.wait_for_function("window.capped")
    page.get_by_role("button",name="Retry").wait_for()
    page.evaluate("""() => {
      window.fetch=(url,opts)=>String(url).includes('/es/') ?
        new Promise(resolve=>{window.releaseOld=()=>resolve(new Response('invalid'))}) : realFetch(url,opts);
    }""")
    page.get_by_role("button",name="Retry").click()
    page.wait_for_function("!!window.releaseOld")
    select.select_option("fr")
    page.evaluate("() => { releaseOld(); window.fetch=realFetch; }")
    page.locator("#study .columns").get_by_text("Car Dieu a tant",exact=False).wait_for()
    assert "Porque de tal manera" not in page.inner_text("#study")
    fit()
    assert not page.locator("#study").get_by_text("Unavailable.",exact=False).count()
    print("Verified offline comparison and stale-response recovery")
    page.locator("#study header button").last.click()
    style = page.evaluate("""() => { const s = getComputedStyle(document.getElementById("studyOpen")); return {flex: s.flexGrow, pad: s.paddingLeft, align: s.textAlign}; }""")
    assert style["flex"] == "0" and style["pad"] == "11px" and style["align"] == "center", style
    page.locator("#studyOpen").click()
    search("Psalm 23:1")
    assert "The LORD is my shepherd" in page.inner_text("#study")
    page.locator("#study").get_by_role("button",name="Print a poster").click()
    assert page.inner_text("#sheet b")=="Psalm 23:1"
    assert page.inner_text("#passage")=="The LORD is my shepherd; I shall not want."
    page.tap("#returnRead")
    page.locator("#text sup").first.click()
    search("shepherd")
    assert page.locator("#study").is_hidden()
    assert page.locator("#text h3").count() > 0
    assert not errors,errors
    assert all(x.startswith(origin) or x.startswith(("blob:", "data:")) for x in requests)
    assert not any("shepherd" in x or "zh-Han" in x for x in requests)
    context.close()


if __name__ == "__main__":
    payload = Path("build/site/study.js").read_bytes()
    assert len(payload)<149000
    base=Path("build/site")
    assert all(p.stat().st_size<1000000 for p in base.rglob("holy-bible.html"))
    with ThreadingHTTPServer(("127.0.0.1",0),Site) as server,sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        for kind in (pw.chromium,pw.webkit):
            browser = kind.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if kind==pw.webkit else None)
            check(browser, f"http://127.0.0.1:{server.server_port}/")
            print(kind.name,"passed")
            browser.close()
        server.shutdown()
