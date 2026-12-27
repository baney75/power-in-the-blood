"""Local phone, tablet, split view and landscape checks. No live device required."""
import io
import os
from test_signal import Site, ThreadingHTTPServer, Thread, Path, sync_playwright, Image, zxingcpp

sizes = [(280,650), (320,360), (360,280), (480,320), (320,568), (390,844), (568,280), (568,320), (667,375),
         (844,390), (768,1024), (1024,768), (1366,1024)]
phone = dict(is_mobile=True, has_touch=True, device_scale_factor=3, viewport={"width":390,"height":844})


def resize(p, w, h):
    p.set_viewport_size({"width":w, "height":h})
    p.evaluate("() => new Promise(r => requestAnimationFrame(() => requestAnimationFrame(r)))")
    assert p.evaluate("document.documentElement.scrollWidth <= innerWidth"), (w,h)


def transfer(browser, url):
    p = browser.new_page(**phone)
    p.goto(url)
    p.select_option("#locale","fr")
    for w,h in sizes:
        resize(p,w,h)
    p.tap("#sendSet")
    p.locator("#runBeam:enabled").wait_for()
    for stage in range(3):
        if stage:
            p.tap("#runBeam")
        for w,h in sizes:
            resize(p,w,h)
            if (w,h)==(320,360):
                p.locator("#panel").evaluate("c=>c.scrollIntoView({block:'center'})")
                p.locator("#runBeam").scroll_into_view_if_needed()
            for target in ["#panel","#runBeam"]:
                box = p.locator(target).bounding_box()
                assert box and box["x"] >= 0 and box["y"] >= 0, (stage,w,h,target,box)
                assert box["x"]+box["width"] <= w+1 and box["y"]+box["height"] <= h+1, (stage,w,h,target,box)
                if target == "#panel":
                    assert abs(box["width"]-box["height"]) < 1 and box["width"] >= min(240, w*.43), box
            if not stage and (w,h) in [(320,360), (360,280), (320,568), (568,280), (768,1024)]:
                png = p.locator("#panel").screenshot()
                qr = zxingcpp.read_barcode(Image.open(io.BytesIO(png)))
                assert qr and qr.bytes == Path("build/paper/fr.txt").read_bytes(), (w,h)
    p.tap("#runBeam")
    p.wait_for_function("document.getElementById('frame').textContent !== '1 / 48'")
    p.tap("#runBeam")
    p.tap("#beamClose")
    p.close()


def terminal(browser):
    p = browser.new_page(offline=True, **phone)
    p.goto(Path("build/site/read.html").resolve().as_uri())
    p.wait_for_function("document.getElementById('t').innerText.trim().length>0")
    for w,h in sizes:
        resize(p,w,h)
        assert p.locator("#bar").evaluate("""b=>b.scrollWidth<=b.clientWidth &&
            [...b.children].every(button=>button.offsetWidth>=44 && button.offsetHeight>=44)""")
        p.tap("#g")
        p.tap("#back")
    p.close()


def read(browser):
    p = browser.new_page(offline=True, **phone)
    p.goto(Path("build/site/editions/fr/holy-bible.html").resolve().as_uri())
    p.locator("#find").wait_for(timeout=120000)
    p.tap("#find")
    p.fill("#q","Jean 3:16")
    p.press("#q","Enter")
    p.get_by_text("Car Dieu a tant",exact=False).first.wait_for()
    for w,h in sizes:
        resize(p,w,h)
        assert p.input_value("#chapter") == "3"
        assert p.inner_text("#where") == "Jean 3:16"
        assert p.locator("#giveOpen").get_attribute("aria-label") == "Partager"
        assert p.locator("#reading").bounding_box()["height"] <= 68
        for target in ["#locate","#find","#giveOpen","#mode"]:
            box = p.locator(target).bounding_box()
            assert box["width"] >= (88 if target=="#locate" else 44) and box["height"] >= 44, (w,h,target,box)
        p.tap("#find")
        assert p.locator("#q").is_visible() and not p.is_visible("#tools")
        assert p.locator("#reading").bounding_box()["height"] <= 68
        p.press("#q","Escape")
        p.tap("#locate")
        for target in ["#book","#chapter"]:
            box = p.locator(target).bounding_box()
            assert box["height"] >= 44 and box["width"] >= (88 if target=="#book" else 44)
        p.tap("#locate")
        p.tap("#giveOpen")
        assert p.locator("#give").evaluate("d=>d.scrollWidth<=d.clientWidth")
        p.tap("#closeGive")
    # The reference must be ready as soon as submit returns, before a repaint.
    resize(p,280,650)
    assert p.evaluate("""() => ["Psaumes 119:105", "Jean 3:16", "1 Corinthiens 13:4"].every(ref=>{
      $("find").click(); $("q").value=ref; $("ask").requestSubmit();
      const name=$("where"), title=$("text").querySelector("h2");
      return title.textContent===ref && (name.scrollWidth>name.clientWidth)===(title.clientHeight>1);
    })""")
    for query in ["Psaumes 119:105", "1 Corinthiens 13:4", "1 Thessaloniciens 5:16"]:
        resize(p,280,650)
        p.tap("#find")
        p.fill("#q",query)
        p.press("#q","Enter")
        assert p.inner_text("#where") == query
        assert p.evaluate("""() => {
          const h=document.querySelector("#text h2"), name=document.getElementById("where");
          return name.scrollWidth <= name.clientWidth || (h.textContent===name.textContent &&
            h.clientHeight > 10 && h.scrollWidth <= h.clientWidth);
        }""")
        resize(p,768,1024)
        assert p.locator("#text h2").evaluate("h=>h.clientHeight===1")
    p.tap("#locate")
    p.select_option("#book", "18")
    p.select_option("#chapter", "119")
    assert p.inner_text("#where") == "Psaumes 119" and p.is_hidden("#places")
    p.tap("#locate")
    p.select_option("#book", "42")
    p.select_option("#chapter", "3")
    p.tap("#mode")
    assert p.locator("#mode svg").is_visible()
    assert p.evaluate("""()=>['locate','find','giveOpen','mode'].every(id =>
      getComputedStyle(document.getElementById(id)).color === getComputedStyle(document.body).color)""")
    p.tap("#next")
    assert p.input_value("#chapter") == "4"
    p.tap("#before")
    assert p.input_value("#chapter") == "3"
    p.close()


with ThreadingHTTPServer(("127.0.0.1",0),Site) as server, sync_playwright() as pw:
    Thread(target=server.serve_forever, daemon=True).start()
    for engine in (pw.chromium,pw.webkit):
        browser = engine.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if engine==pw.webkit else None)
        transfer(browser, f"http://127.0.0.1:{server.server_port}/home.html#editions=fr")
        print(engine.name, "all panels and rendered phone/tablet QRs passed")
        terminal(browser)
        read(browser)
        print(engine.name, "offline rotation, search, share, theme and page turns passed")
        browser.close()
    server.shutdown()
