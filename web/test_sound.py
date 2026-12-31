"""Only replace the audio hardware path. Use the real digest, cache and save link."""
from test_signal import Site, Thread, ThreadingHTTPServer, sync_playwright, Path, steps
from hashlib import sha256
import sys


def exercise(b, url, shots=None):
    c = b.new_context(viewport={"width":320,"height":750},accept_downloads=True)
    p = c.new_page()
    p.goto(url)
    p.locator("#save.ready").wait_for()
    p.evaluate("keepEditions(['zh-Hans'])")
    p.close()
    c.set_offline(True)
    p = c.new_page()
    p.goto(url)
    p.locator("#bySound").click()
    for lang, text in zip(steps, ["Receive", "Recibir", "Recevoir", "接收", "接收"]):
        p.select_option("#soundLang", lang)
        assert p.inner_text("#listen") == text
        reader = Path("build/site") / ("" if lang == "en" else "editions/"+lang) / "holy-bible.html"
        assert p.inner_text("#soundVersion") == "#"+sha256(reader.read_bytes()).hexdigest()[:8].upper()
        assert p.locator("#sound").evaluate("d=>d.scrollWidth<=d.clientWidth && d.lang===d.querySelector('select').value")
        if shots:
            p.screenshot(path=shots/f"audio-{lang}.png")
    p.evaluate("""async () => {
        const reader = await readerBytes('zh-Hans');
        modem.receive=async()=>{ const b=reader.slice(); b[10]^=1; return b; };
        modem.send=async(b,progress,signal,n)=>{
            if(!b.every((byte,i)=>byte===reader[i])) throw Error();
            window.packet=n; progress(9,10,9);
        };
        window.good=()=>reader;
    }""")
    p.click("#listen")
    p.wait_for_function("document.querySelector('#soundState').textContent.includes('损坏')")
    assert p.get_attribute("#received","href") is None
    p.click("#speak")
    p.locator("#replay").fill("23")
    p.click("#speak")
    assert p.evaluate("window.packet") == 22
    p.evaluate("modem.receive=window.good")
    p.click("#listen")
    with p.expect_download() as save:
        p.click("#received")
    assert save.value.path().read_bytes() == Path("build/site/editions/zh-Hans/holy-bible.html").read_bytes()
    p.evaluate("""() => { modem.receive=(n,progress,signal)=>new Promise((_,reject)=>{
      progress(7,10,3); signal.onabort=()=>{window.cancelled=true;reject(signal.reason)};
    }); }""")
    p.click("#listen")
    assert p.is_hidden("#received") and p.inner_text("#soundState").endswith(" 4")
    p.click("#soundClose")
    p.wait_for_function("window.cancelled")
    c.close()
    print("Offline languages, damaged file, replay, verified download and cancellation passed")


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1",0), Site) as server, sync_playwright() as pw:
        Thread(target=server.serve_forever, daemon=True).start()
        for engine in [pw.chromium, pw.webkit]:
            options = {"executable_path":sys.argv[1]} if engine == pw.webkit and len(sys.argv)>1 else {}
            b = engine.launch(**options)
            exercise(b, f"http://127.0.0.1:{server.server_port}/home.html#editions="+",".join(steps),
                     Path(sys.argv[2]) if len(sys.argv)>2 else None)
            b.close()
        server.shutdown()
