"""Exercise real Web Audio callbacks using only an in-memory MediaStream."""
from pathlib import Path
from playwright.sync_api import sync_playwright
import sys

# Substitute the two hardware endpoints only. No device permission or audio file.
# AudioNodes in different contexts cannot connect directly, so create the
# MediaStream destination inside the sender's context.
setup = """
const Native = AudioContext;
let sending = false, release;
const wire = new Promise(ok => release=ok);
navigator.mediaDevices.getUserMedia = () => wire;
window.AudioContext = class extends Native {
    constructor(options) {
        super(options);
        if (sending) { this.cable=this.createMediaStreamDestination(); release(this.cable.stream); }
    }
    get destination() { return this.cable || super.destination; }
};
document.querySelector("button").onclick = async () => {
  const controller=new AbortController(), signal=controller.signal;
  const payload=Uint8Array.from({length:2783},(_,i)=>i*73+i%17);
  try {
    const got=modem.receive(payload.length,(n,t,i)=>{window.progress=[n,t,i];},signal);
    sending=true;
    await modem.send(payload,()=>{},signal);
    const data=await got;
    window.test=data.length===payload.length && data.every((v,i)=>v===payload[i]);
  } catch(error) { window.test=error.toString(); }
};
"""
with sync_playwright() as pw:
    for engine in [pw.chromium, pw.webkit]:
        options = {"executable_path": sys.argv[1]} if engine == pw.webkit and len(sys.argv)>1 else {}
        browser=engine.launch(**options)
        page=browser.new_page(offline=True)
        page.on("pageerror",lambda error: print("page error",error))
        page.route("**/*",lambda route: route.fulfill(body="<button>Test</button>",content_type="text/html"))
        page.goto("https://test.invalid/")
        page.add_script_tag(content=Path(__file__).with_name("modem.js").read_text())
        page.add_script_tag(content=setup)
        page.click("button")
        try:
            page.wait_for_function("window.test!==undefined",timeout=12000)
            assert page.evaluate('window.test') is True, page.evaluate("window.test")
            print(engine.name, "offline Web Audio loopback passed")
        finally:
            print(engine.name,page.evaluate("window.progress"))
            browser.close()
