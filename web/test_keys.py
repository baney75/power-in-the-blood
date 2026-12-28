"""Exercise a served release with real keys, taps and an offline manifest launch."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
import json
import os
from urllib.parse import urljoin
from playwright.sync_api import sync_playwright


class Site(SimpleHTTPRequestHandler):
    def __init__(self,*args):
        super().__init__(*args,directory="build/site")

    def log_message(self,*args):
        pass


def exercise(b, origin):
    context=b.new_context(viewport={"width":320,"height":620},has_touch=True)
    p=context.new_page()
    p.set_default_timeout(6500)
    p.goto(origin+"home.html")
    p.wait_for_selector("#save.ready",timeout=30000)
    p.focus("#install summary")
    p.keyboard.press("Enter")
    assert p.locator("#install p").is_visible()
    assert p.locator("#addApp").is_hidden()
    p.evaluate("""()=>{
      const event=new Event("beforeinstallprompt",{cancelable:true});
      event.prompt=()=>window.prompted=(window.prompted||0)+1;
      dispatchEvent(event)
    }""")
    p.tap("#addApp")
    assert p.evaluate("window.prompted") == 1 and p.locator("#addApp").is_hidden()
    p.evaluate("dispatchEvent(new Event('appinstalled'))")
    assert not p.locator("#install").is_visible()
    manifest=json.loads(Path("build/site/manifest.json").read_text())
    assert {i["sizes"] for i in manifest["icons"]} >= {"192x192","512x512"}
    start=urljoin(p.eval_on_selector("[rel=manifest]","a=>a.href"),manifest["start_url"])
    p.close()
    context.set_offline(True)
    p=context.new_page()
    p.set_default_timeout(7000)
    # Hold the first offline lookup until after the shortcut, including cancellation.
    p.add_init_script("""if (location.pathname === "/") {
      const digest=crypto.subtle.digest.bind(crypto.subtle);
      const wait=new Promise(resolve=>window.proceed=resolve);
      crypto.subtle.digest=async(...args)=>{ await wait; return digest(...args); };
    }""")
    p.goto(start)
    p.keyboard.press("Enter")
    p.keyboard.press("Escape")
    p.evaluate("proceed()")
    p.wait_for_selector("#read")
    assert p.url == start
    p.reload()
    p.keyboard.press("Enter")
    p.evaluate("proceed()")
    p.wait_for_url(origin+"holy-bible.html",timeout=30000)
    p.wait_for_selector("body[data-now=read]",timeout=150000)
    p.goto(start)
    p.focus("#terminal")
    p.keyboard.press("Enter")
    p.wait_for_url(origin+"read.html")
    p.wait_for_function("document.activeElement.id==='t'")
    press=p.keyboard.press
    def text(value):
        p.wait_for_function("s=>t.innerText.replace(/\\s+/g,' ').includes(s)",arg=value)
    for key in ["Tab","Tab","Tab","Tab"]:
        press(key)
    assert p.evaluate("document.activeElement.dataset.k")== "w"
    press("Enter")
    text("The way to be saved")
    press("Enter")
    text("for all have sinned")
    press("Escape")
    press("ArrowDown")
    press("Enter")
    text("Hebrews 9:22")
    p.click("[data-k=w]")
    press("Enter")
    text("for all have sinned")
    p.tap("[data-k=b]")
    press("Enter")
    text("type a number")
    press("Enter")
    p.wait_for_function("document.activeElement.id==='t'")
    p.tap("#g")
    press("Escape")
    p.wait_for_function("!document.querySelector('#give').open && document.activeElement.id==='t'")
    requests=[]
    p.on("request",lambda r: requests.append(r.url))
    url=p.url
    # The terminal menu can open search without the Find button.
    press("h")
    text("Search")
    press("Home")
    press("ArrowDown")
    press("ArrowDown")
    press("Enter")
    p.wait_for_selector("#q")
    assert p.evaluate("document.activeElement.id==='q'")
    p.keyboard.type("John 3:16")
    press("Tab")
    assert p.evaluate("document.activeElement.type==='submit'")
    press("x")
    press("Backspace")
    assert p.evaluate("document.activeElement.type==='submit'")
    assert p.input_value("#q") == "John 3:16"
    p.tap("#g")
    press("Escape")
    p.wait_for_function("!document.querySelector('#give').open && document.activeElement.id==='q'")
    press("Enter")
    text("For God so loved")
    press("/")
    p.evaluate("""() => {
      q.value = '道'.repeat(21);
      q.dispatchEvent(new InputEvent('input',{isComposing:true}));
      if (q.value.length !== 21) throw Error('interrupted composition');
      q.dispatchEvent(new CompositionEvent('compositionend'));
    }""")
    assert p.input_value("#q") == "道"*20
    p.evaluate("""() => {
      q.value = 'John' + String.fromCharCode(27) + '3:15';
      q.dispatchEvent(new InputEvent('input',{inputType:'insertFromPaste'}));
    }""")
    assert p.input_value("#q") == "John 3:15"
    press("Control+a")
    assert p.evaluate("q.selectionStart===0 && q.selectionEnd===9")
    press("End")
    press("Backspace")
    press("6")
    press("Enter")
    text("For God so loved")
    p.tap('[data-k="/"]')
    p.fill("#q","private-canary-914")
    p.tap("#find button[type=submit]")
    assert p.locator("#miss").is_visible()
    p.fill("#q","living water")
    text("living water")
    p.wait_for_function("document.querySelector('#miss').textContent.includes('14 verses')")
    for submit in ("keyboard", "touch"):
        if submit == "keyboard":
            for _ in range(8):
                if p.evaluate("document.activeElement.id==='t'"):
                    break
                press("Shift+Tab")
            assert p.evaluate("document.activeElement.id==='t'")
        else:
            press("/")
            p.fill("#q","living water")
        press("ArrowDown")
        text("› Jeremiah 17:13")
        if submit == "keyboard":
            press("Enter")
        else:
            p.tap("#find button[type=submit]")
        p.wait_for_selector("#find",state="hidden")
        text("O LORD, the hope of Israel")
        text("Jeremiah 17")
    p.tap('[data-k="/"]')
    p.fill("#q","Psalm 23")
    p.tap("#cancel")
    p.wait_for_selector("#find",state="hidden")
    press("/")
    p.fill("#q","private-canary-914")
    press("Enter")
    press("Escape")
    p.wait_for_selector("#find",state="hidden")
    assert p.url==url and not requests, requests
    for width,height in [(280,640),(720,320),(820,1180),(1180,820)]:
        p.set_viewport_size(dict(width=width,height=height))
        p.tap('[data-k="/"]')
        if height == 320:
            p.fill("#q","living water")
            p.wait_for_function("document.querySelector('#miss').textContent.includes('14 verses')")
        assert p.evaluate("document.querySelector('#bar').scrollWidth<=innerWidth && document.querySelector('#find').scrollWidth<=innerWidth")
        press("Escape")
        p.wait_for_selector("#find",state="hidden")
    p.goto(start)
    press("/")
    p.evaluate("proceed()")
    p.wait_for_url(origin+"holy-bible.html#find",timeout=30000)
    p.wait_for_selector("#q",timeout=150000)
    assert p.evaluate("document.activeElement.id==='q'")
    context.close()
    # A shortcut before the first paint is applied when the terminal starts.
    p=b.new_page()
    p.add_init_script("""const instantiate=WebAssembly.instantiate;
      WebAssembly.instantiate=(...args)=>new Promise(resolve=>{
        window.resumeReader=()=>resolve(instantiate(...args))
      })""")
    p.goto(origin+"read.html")
    p.wait_for_function("!!window.resumeReader")
    p.keyboard.press("/")
    p.evaluate("resumeReader()")
    p.wait_for_function("document.activeElement.id==='q'")
    p.close()


with ThreadingHTTPServer(("127.0.0.1",0),Site) as server, sync_playwright() as pw:
    Thread(target=server.serve_forever,daemon=True).start()
    for engine in (pw.chromium,pw.webkit):
        browser=engine.launch(executable_path=os.environ.get("WEBKIT_EXECUTABLE") if engine==pw.webkit else None)
        exercise(browser, f"http://127.0.0.1:{server.server_port}/")
        print(engine.name,"offline launch, keyboard, touch, search, privacy and install controls passed")
        browser.close()
    server.shutdown()
