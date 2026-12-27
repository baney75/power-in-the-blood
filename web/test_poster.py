"""Run after the site build with Playwright, Chromium, WebKit and Poppler."""
import os
import re
import io
from PIL import Image
import subprocess
from pathlib import Path
from playwright.sync_api import sync_playwright

root = Path("build/site").resolve()
editions = {
    "en": ("John", "For God so loved", "New art"),
    "es": ("Juan", "Porque de tal manera", "Cambiar dibujo"),
    "fr": ("Jean", "Car Dieu a tant", "Changer de dessin"),
    "zh-Hans": ("约翰福音", "神爱世人", "换一幅画"),
    "zh-Hant": ("約翰福音", "上帝愛世人", "換一幅畫"),
}


def compact(text):
    return re.sub(r"\s", "", text)


def pdf(page, form, single=True):
    data = page.pdf(format=form)
    text = subprocess.check_output(["pdftotext", "-", "-"], input=data).decode()
    assert (text.count("\f") == 1) == single, (form, text.count("\f"))
    # Ignore only the leading landscape of ASCII punctuation, never words.
    if page.is_visible("#letters"):
        text = text.lstrip(" \n~.:@+#*%-")
    expected=page.inner_text("#passage")+page.inner_text("#sheet footer")
    if not single:
        expected=page.inner_text("#sheet footer")+page.locator("#passage div").evaluate_all(
            "els=>els.map(e=>e.dataset.v+e.textContent).join('')")
    assert compact(text)==compact(expected), (form,len(compact(text)),len(compact(expected)))


def check(browser, lang, chromium):
    book, phrase, shuffle = editions[lang]
    file = (root if lang == "en" else root/"editions"/lang)/"holy-bible.html"
    assert file.stat().st_size < 1000000
    page = browser.new_page(offline=True, is_mobile=True, has_touch=True, viewport=dict(width=390,height=844))
    errors = []
    page.on("pageerror", lambda err: errors.append(str(err)))
    page.on("request", lambda r: errors.append(r.url) if r.url.startswith("http") else None)
    page.goto(file.as_uri())
    page.locator("#find").wait_for(timeout=210000)
    page.set_default_timeout(9000)
    page.evaluate("""() => {
        let seed=4;
        Math.random=()=> (seed=Math.imul(1664525,seed)+1013904223>>>0)/4294967296;
        window.calls=0; window.print=()=>window.calls++;
        const ctx=$("post").getContext("2d"), original=ctx.fillText;
        window.paint=[];
        ctx.fillText=function(...args){
            paint.push([args[0],ctx.fillStyle]);
            return original.apply(ctx,args);
        };
    }""")

    def search(q):
        page.tap("#find")
        page.fill("#q",q)
        page.press("#q","Enter")

    def open_print():
        assert page.is_hidden("#fresh")
        page.tap("#giveOpen")
        page.tap("#posterOpen")

    search(book+" 3:16")
    verse = page.inner_text("#text p").replace("*","")
    open_print()
    assert phrase in verse and compact(page.inner_text("#passage")) == compact(verse)
    assert page.inner_text("#sheet b") == book+" 3:16"
    assert page.get_attribute("#shuffle","aria-label") == shuffle
    for mode in range(3):
        page.select_option("#style",index=mode)
        for w,h in [(280,650),(568,280),(768,1024),(1024,768),(390,844)]:
            page.set_viewport_size(dict(width=w,height=h))
            assert page.evaluate("document.documentElement.scrollWidth<=innerWidth"), (lang,w,h)
        if chromium:
            for form in ("Letter","A4"):
                pdf(page,form)
        if mode == 2:
            assert page.is_hidden("#scene") and page.is_hidden("#shuffle")
            page.check("#mono")
            assert page.evaluate("""() => {
                const sheet=getComputedStyle($("sheet"));
                return sheet.borderTopStyle==="none" && sheet.outlineStyle==="none" &&
                  getComputedStyle(document.querySelector("#sheet footer"),":before").display==="none" &&
                  ["#passage","#sheet b","#sheet span"].every(q=>
                    getComputedStyle(document.querySelector(q)).color==="rgb(0, 0, 0)");
            }""")
            if chromium:
                pdf(page,"Letter")
            continue
        def position():
            return page.evaluate("""() => {
              const range=document.createRange();range.selectNodeContents($("passage"));
              return [getComputedStyle($("passage")).fontSize,$("sheet").querySelector("b").offsetTop,
                      ...Array.from(range.getClientRects(),r=>[r.x,r.y,r.width,r.height])];
            }""")
        before = position()
        art = page.text_content("#letters")
        assert art.isascii() and "##########" in art
        for _ in range(3):
            page.tap("#shuffle")
            assert position() == before and page.text_content("#letters") != art
            art = page.text_content("#letters")
        if chromium:
            pdf(page,"Letter")
    page.select_option("#style", index=0)
    page.select_option("#format", index=1)
    page.check("#mono")
    if chromium:
        data=page.pdf(prefer_css_page_size=True)
        info=subprocess.check_output(["pdfinfo","-"],input=data).decode()
        assert re.search(r"Pages: +1\n", info) and "288 x 432 pts" in info
        assert compact(verse) in compact(subprocess.check_output(["pdftotext","-","-"],input=data).decode())
        rendered=subprocess.check_output(["pdftoppm","-singlefile","-scale-to","640","-png","-"],input=data)
        with Image.open(io.BytesIO(rendered)) as im:
            assert im.convert("L").convert("RGB").tobytes()==im.convert("RGB").tobytes()
    page.select_option("#format",index=2)
    for mode in range(3):
        page.evaluate("paint.length=0")
        page.select_option("#style",index=mode)
        assert page.is_visible("#post")
        if mode==2:
            rows=page.evaluate("paint")
            assert compact("".join(s for s,_ in rows))==compact(verse+page.text_content("#sheet footer"))
            assert all(c=="#000000" for _,c in rows)
        with page.expect_download() as download:
            page.tap("#press")
        assert download.value.suggested_filename=="verse.png"
        with Image.open(download.value.path()) as im:
            assert im.size==(1080,1350)
            assert im.convert("L").convert("RGB").tobytes()==im.convert("RGB").tobytes()
            assert im.convert("L").getextrema()==(0,255)
            if mode==2:
                assert im.convert("L").crop((0,0,1080,45)).getextrema()==(255,255)
            assert not set(im.info).intersection({"exif","Author","Comment","Software"})
    page.uncheck("#mono")
    page.select_option("#format",index=0)
    page.tap("#press")
    assert page.evaluate("calls") == 1
    page.tap("#returnRead")
    assert page.inner_text("#where") == book+" 3:16"
    open_print()
    page.select_option("#first","3")
    page.select_option("#last","5")
    expected = page.evaluate("""() => [3,4,5].map(v=>{
        const part=lay(starts[42]+2,v);
        part.querySelectorAll("button").forEach(e=>e.remove());
        return part.textContent;
    }).join("")""")
    assert compact(page.inner_text("#passage")) == compact(expected)
    assert page.inner_text("#sheet b") == book+" 3:3–5"
    if chromium:
        pdf(page,"A4")
    page.keyboard.press("Escape")
    search(book+" 3:999")
    page.tap("#giveOpen")
    assert page.is_hidden("#posterOpen")
    page.tap("#closeGive")
    if lang=="en":
        search("Genesis 1:1")
        open_print()
        page.select_option("#style",index=1)
        if chromium:
            for form in ("Letter","A4"):
                pdf(page,form)
        page.tap("#returnRead")
        search("Psalm 23:1")
        open_print()
        assert page.inner_text("#passage") == "The LORD is my shepherd; I shall not want."
        page.select_option("#style",index=0)
        page.select_option("#first","0")
        assert page.inner_text("#passage").endswith("forever.")
        if chromium:
            pdf(page,"Letter")
        page.tap("#returnRead")
        search("Psalm 119")
        open_print()
        assert page.locator("#first option").count()==177
        assert page.inner_text("#lengthNote")
        assert page.locator("#passage div").count()==176
        assert page.locator("#passage").evaluate("e=>parseFloat(getComputedStyle(e).fontSize)>=18")
        for mode in (1,2):
            page.select_option("#format",index=mode)
            assert page.is_disabled("#press") and page.is_hidden("#post")
            page.select_option("#first","105")
            assert page.is_enabled("#press")
            page.select_option("#first","0")
        page.select_option("#format",index=0)
        if chromium:
            pdf(page,"A4",False)
        page.tap("#returnRead")
        search("Jude 1:3-5")
        open_print()
        assert page.inner_text("#sheet b")=="Jude 3–5"
        page.tap("#returnRead")
        search("shepherd")
        page.tap("#giveOpen")
        assert page.is_hidden("#posterOpen")
        page.tap("#closeGive")
    page.tap("#giveOpen")
    page.tap("#fresh")
    assert page.is_visible("#start") and page.is_hidden("#give")
    assert not errors,errors
    page.close()


if __name__=="__main__":
    with sync_playwright() as pw:
        for engine in (pw.chromium,pw.webkit):
            browser=engine.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if engine==pw.webkit else None)
            for lang in editions:
                check(browser,lang,engine==pw.chromium)
                print(engine.name,lang,"passed")
            browser.close()
