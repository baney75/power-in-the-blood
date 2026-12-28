"""Exercise automatic and explicit languages on a real locally built release."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from threading import Thread
from playwright.sync_api import sync_playwright
import os


class Site(SimpleHTTPRequestHandler):
    def __init__(self, *args):
        super().__init__(*args, directory="build/site")

    def log_message(self, *args):
        pass


def changed(page, *tags):
    page.evaluate("""tags=>{
      Object.defineProperty(navigator,'languages',{value:tags,configurable:true});
      dispatchEvent(new Event('languagechange'))
    }""", tags)


def verify(page, language, edition):
    assert page.locator("html").get_attribute("lang") == language, (language,page.locator("html").get_attribute("lang"))
    path = ("" if edition=="en" else f"editions/{edition}/")+"holy-bible.html"
    page.wait_for_function("""path=>!document.querySelector('#read').hidden &&
      document.querySelector('#read').getAttribute('href')===path""", arg=path, timeout=5000)
    assert page.evaluate("document.documentElement.scrollWidth<=innerWidth")


with ThreadingHTTPServer(("127.0.0.1",0), Site) as server, sync_playwright() as pw:
    Thread(target=server.serve_forever,daemon=True).start()
    url=f"http://127.0.0.1:{server.server_port}/home.html"
    for engine in (pw.chromium,pw.webkit):
        path=os.environ.get("WEBKIT_EXECUTABLE") if engine==pw.webkit else None
        b=engine.launch(executable_path=path)
        p=b.new_page(locale="fr-CA",viewport={"width":320,"height":640})
        p.goto(url)
        verify(p,"fr","fr")
        assert p.locator("#home #install").count()==1
        assert p.evaluate("document.querySelector('#install').getBoundingClientRect().top < document.querySelector('#paper').getBoundingClientRect().top")
        p.click("#install summary")
        assert p.evaluate("document.documentElement.scrollWidth<=innerWidth")
        assert p.inner_text("#install summary")=="Installer sur cet appareil"
        assert "Safari" in p.inner_text("#install p") and not p.is_visible("#addApp")
        p.evaluate("""()=>{
          const e=new Event("beforeinstallprompt",{cancelable:true});
          e.prompt=()=>window.calls=(window.calls||0)+1;
          dispatchEvent(e)
        }""")
        p.click("#addApp")
        p.evaluate("document.getElementById('addApp').click()")
        assert p.evaluate("window.calls")==1 and p.is_hidden("#addApp")
        assert p.is_visible("#install p")
        p.evaluate("dispatchEvent(new Event('appinstalled'))")
        assert not p.is_visible("#install")
        for tag, want in [("zh-HK","zh-Hant"),("zh-Hans-TW","zh-Hans"),("zh-Hant-CN","zh-Hant"),
                          ("es-MX","es"),("en-IN","en"),("de-DE","en")]:
            changed(p,"und",tag)
            verify(p,want,want)
        changed(p,"de","es-AR")
        verify(p,"es","es")
        p.select_option("#locale","fr")
        changed(p,"zh-TW")
        verify(p,"fr","fr")
        p.reload()
        verify(p,"fr","fr")
        changed(p,"zh-TW")
        p.select_option("#locale","auto")
        verify(p,"zh-Hant","zh-Hant")
        p.check('#editions input[value="es"]')
        changed(p,"fr-CA")
        verify(p,"fr","es")
        p.reload()
        verify(p,"fr","es")
        p.goto(url+"#editions=zh-Hans")
        changed(p,"en-US")
        verify(p,"en","zh-Hans")
        p.wait_for_selector("#save.ready")
        assert p.evaluate('keepEditions(["es"])')==["es"]
        p.context.set_offline(True)
        p.goto(url+"#editions=fr")
        verify(p,"en","es")
        assert p.locator('#editions input[value="fr"]').is_checked()
        p.evaluate("""async()=>{
          const root=new URL('.',location.href).href, cache=await caches.open('pib:'+root);
          const key=id=>root+"offline/"+readerInfo(id)[1];
          await cache.put(key('es'),new Response(new Uint8Array(readerInfo('es')[2])));
          dispatchEvent(new Event("offline"));
        }""")
        verify(p,"en","en")
        p.evaluate("""async()=>{
          const root=new URL('.',location.href).href, cache=await caches.open('pib:'+root);
          await cache.delete(root+"offline/"+readerInfo('en')[1]);
          dispatchEvent(new Event("offline"));
        }""")
        p.wait_for_function("document.getElementById('editionTitle').textContent.includes('Reconnect')")
        assert p.locator("#read").is_hidden()
        p.context.close()
        p=b.new_page(locale="es-MX",service_workers="block")
        p.add_init_script("Object.defineProperty(window,'localStorage',{get(){throw Error()}})")
        p.goto(url)
        verify(p,"es","es")
        p.select_option("#locale","fr")
        verify(p,"fr","fr")
        p.goto(url)
        p.focus("#locale")
        p.keyboard.press("/")
        assert p.url==url
        p.evaluate("document.activeElement.blur()")
        p.keyboard.press("/")
        p.wait_for_url("**/editions/es/holy-bible.html#find")
        p.goto(url)
        p.keyboard.press("Enter")
        p.wait_for_url("**/editions/es/holy-bible.html")
        b.close()
        print(engine.name,"regional matching, manual override, saved choices and offline damage passed")
    server.shutdown()
