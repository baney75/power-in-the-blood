"""Compare local exports and native share payloads using two clean browser profiles."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile
from playwright.sync_api import sync_playwright
import os
from hashlib import sha256

root=Path("build/site").resolve()
canary="private-test-314159"


def native(p,name):
    p.wait_for_function("!!window.sent")
    assert p.evaluate("Object.keys(sent)") == ["files"]
    assert p.evaluate("sent.files.map(f=>[f.name,f.type,f.lastModified])") == [[name,"text/html",0]]
    return p.evaluate("sent.files[0].text()").encode()


def check(browser,mode):
    tab=browser.new_page(offline=True,has_touch=True)
    tab.set_default_timeout(12000)
    tab.add_init_script("""(mode=>{
      try{localStorage.pibMode=mode;localStorage.page='[18,23]';}catch{}
      navigator.canShare=()=>true;
      navigator.share=async data=>{window.sent=data};
      new MutationObserver((_,watch)=>{
        if(document.documentElement){
          document.documentElement.dataset.private="private-test-314159";
          watch.disconnect();
        }
      }).observe(document,{childList:true});
    })('MODE')""".replace("MODE",mode))
    terminal=root/"read.html"
    tab.goto(terminal.as_uri()+"?sender="+canary)
    tab.click("#g")
    tab.click("#send")
    assert native(tab,"Power in the Blood.html")==terminal.read_bytes()
    with TemporaryDirectory() as tmp:
        src=Path(tmp)/(canary+".html")
        path=root/"holy-bible.html"
        src.write_bytes(path.read_bytes())
        tab.goto(src.as_uri()+"?name="+canary+"#"+canary)
        tab.locator("#find").wait_for(timeout=200000)
        tab.click("#find")
        tab.fill("#q",canary)
        tab.click("#cancelFind")
        tab.click("#giveOpen")
        downloads=[]
        tab.on("download",lambda d:downloads.append(d))
        for target in ("file","back.pack"):
            tab.evaluate(target+"[0]^=1")
            for button in ("send","copy"):
                tab.evaluate("async id=>$(id).onclick({currentTarget:$(id)})",button)
                assert tab.inner_text("#made") and not tab.evaluate("!!window.sent")
                assert not downloads
            tab.evaluate(target+"[0]^=1")
        tab.click("#send")
        data=native(tab,"holy-bible.html")
        # Compare all bytes to the build before the hosted opening and Study script.
        expected=Path("build/paper/portable.sha256").read_text()
        assert sha256(data).hexdigest()==expected and canary.encode() not in data
        for button in ("copy","plain"):
            with tab.expect_download() as dl:
                tab.click("#"+button)
            result=dl.value.path().read_bytes()
            assert canary.encode() not in result
            if button=="copy":
                assert result==data
        tab.close()
        return data,result


if __name__=="__main__":
    with ZipFile("build/bible-site.zip") as z:
        assert all(i.date_time==(1980,1,1,0,0,0) and not i.extra and not i.comment for i in z.infolist())
    copies=[]
    with sync_playwright() as pw:
        for kind,mode in [(pw.chromium,"light"),(pw.webkit,"dark")]:
            browser=kind.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE") if kind==pw.webkit else None)
            copies.append(check(browser,mode))
            print(kind.name,"verified")
            browser.close()
    assert copies[0]==copies[1]
    # Verify paper starter QR sanitization strips trailing queries, fake closing tags, and comments.
    idx_src = Path("web/page/index.html").read_text()
    assert "</script>" not in idx_src.split('const url = location.href.split("#")[0]')[1].split("function remember")[0]
    starter_raw = Path("build/paper/starter.txt").read_text()
    assert starter_raw.endswith("</script>") or starter_raw.endswith("%3C/script%3E")
    with sync_playwright() as pw:
        b = pw.chromium.launch()
        p = b.new_page()
        cleaned = p.evaluate("""([base]) => {
          const url = base + "?sender=private-test%3C/script%3E<!--canary-->";
          const raw = decodeURIComponent(url.slice(url.indexOf(",") + 1)).replace(/<!--[\s\S]*?-->/g, "");
          const closeTag = "<" + "/script>", stop = raw.indexOf(closeTag);
          const clean = (stop > 0 ? raw.slice(0, stop + 9) : raw.split("?")[0]);
          return "data:text/html," + clean.replace(/[ <>]/g, encodeURIComponent);
        }""", [starter_raw])
        assert cleaned == starter_raw and "private-test" not in cleaned and "canary" not in cleaned
        b.close()
    print("Identical stock readers and plain text across both offline profiles")
