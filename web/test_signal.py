"""Exercise the actual sender at phone widths, including a cold offline receiver."""
import base64
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from threading import Thread

from PIL import Image
from playwright.sync_api import sync_playwright
import zxingcpp


class Site(SimpleHTTPRequestHandler):
    def __init__(self, *args):
        super().__init__(*args, directory="build/site")

    def log_message(self, *args):
        pass


steps = {
    "en": ("Copy the QR", "Reader", "Take a sharp", "Record a close", "Play"),
    "es": ("Copia el texto", "Lector", "Toma una", "Graba de cerca", "Iniciar"),
    "fr": ("Copiez le texte", "Lecteur", "Photographiez", "Filmez", "Lecture"),
    "zh-Hant": ("複製行動條碼", "讀取器", "每幅圖", "先近距離", "播放"),
    "zh-Hans": ("复制二维码", "读取器", "每幅图", "先近距离", "播放"),
}


def languages(p, screenshots=None):
    p.locator("#sendSet").click()
    assert p.locator("#sending").input_value() == "es"
    for lang, (start, reader, panels, video, play) in steps.items():
        p.locator("#sending").select_option(lang)
        p.locator("#runBeam:enabled").wait_for()
        assert p.locator("#beam").get_attribute("lang") == lang
        assert p.inner_text("#guide").startswith(start)
        assert p.inner_text("#beamTitle") == "01 / QR"
        assert p.inner_text("#runBeam").endswith(reader)
        assert "3" in p.inner_text("#frame") and p.is_hidden("#meter") and p.is_hidden("#nextPanel")
        if screenshots:
            p.screenshot(path=screenshots/f"correct-{lang}.png", scale="css")
        p.locator("#runBeam").click()
        assert p.inner_text("#guide").startswith(panels)
        assert p.is_visible("#meter") and p.is_visible("#nextPanel")
        p.locator("#runBeam").click()
        assert p.inner_text("#guide").startswith(video)
        assert p.inner_text("#runBeam") == play
        assert p.locator("#beam").evaluate("d => d.scrollWidth <= d.clientWidth")
    p.locator("#beamClose").click()
    for lang, hint in zip(steps, ["Shortcuts", "Atajos", "Raccourcis", "捷徑", "快捷指令"]):
        p.select_option("#locale",lang)
        p.click("#keepSet")
        p.locator("#keepSet:enabled").wait_for()
        assert hint in p.inner_text("#paperHelp")
        assert hint not in p.inner_text("#keptState")
        p.click("#sendSet")
        assert p.locator("#sending").input_value() == lang
        p.click("#beamClose")
        assert hint in p.inner_text("#paperHelp")
    p.select_option("#locale","es")
    print("All five editions passed all three steps and iPhone help after saving")


def sender(browser, url, root):
    c = browser.new_context(viewport={"width":320,"height":780}, is_mobile=True, has_touch=True)
    p = c.new_page()
    p.goto(url)
    p.locator("#locale").select_option("es")
    p.locator("#save.ready").wait_for()
    p.locator("#keepSet").click()
    p.locator("#keepSet:enabled").wait_for()
    assert set(p.evaluate("keptEditions()")) == set(steps)
    p.close()
    c.set_offline(True)
    p = c.new_page()
    p.goto(url)
    languages(p)
    p.goto(url.split("=")[0]+"=zh-Hans")
    p.locator("#sendSet").click()
    p.locator("#runBeam:enabled").wait_for()
    assert p.inner_text("#guide").startswith(steps["zh-Hans"][0])

    def capture(name):
        data = p.locator("#panel").evaluate('c=>c.toDataURL().split(",")[1]')
        (root/name).write_bytes(base64.b64decode(data))

    capture("starter.png")
    p.locator("#runBeam").click()
    for i in range(6):
        if i:
            p.locator("#nextPanel").click()
        capture(f"pack{i}.png")
    p.locator("#runBeam").click()
    p.locator("#runBeam").click()
    p.wait_for_function("document.getElementById('frame').textContent !== '1 / 48'")
    p.locator("#runBeam").click()
    frame = p.inner_text("#frame")
    p.wait_for_timeout(550)
    assert frame == p.inner_text("#frame")
    while p.locator("#prevPanel").is_enabled():
        p.locator("#prevPanel").click()
    for i in range(48):
        if i:
            p.locator("#nextPanel").click()
        capture(f"part{i:02}.png")
    c.close()


def receive(browser, root):
    subprocess.run(["ffmpeg","-loglevel","error","-framerate","5/2","-i",str(root/"part%02d.png"),
                    "-vf","scale=1080:1080:flags=lanczos,fps=10","-c:v","libvpx-vp9","-b:v","0",
                    "-crf","18","-threads","3","-row-mt","1","-speed","5","-pix_fmt","yuv420p",
                    str(root/"dots.webm")], check=True)
    qr = zxingcpp.read_barcode(Image.open(root/"starter.png")).bytes
    assert len(qr) <= 2953
    p = browser.new_page(offline=True, viewport={"width":390,"height":844}, is_mobile=True, has_touch=True)
    p.goto(qr.decode())
    p.wait_for_function("!!document.querySelector('input').onchange")
    # Count tries at unpacking the reader. A partial photo cannot hold enough bits.
    p.evaluate("""() => {
        window.tries=0;
        Object.defineProperty(window,"PACK",{
            set(bytes){this.tries++; this.lastPack=bytes},get(){return this.lastPack}
        });
    }""")
    photos=sorted(root.glob("pack?.png"))
    p.locator("input").set_input_files(photos[0])
    p.wait_for_function("!document.querySelector('input').disabled")
    assert p.evaluate("tries")==0
    p.locator("input").set_input_files(photos[1:])
    p.locator("#useClip").wait_for(timeout=90000)
    assert p.evaluate("tries")==1
    p.locator("#clip").set_input_files(root/"dots.webm")
    p.wait_for_function("done || (!movie && document.body.dataset.now==='scan')", timeout=360000)
    assert p.evaluate("done"), p.inner_text("#say")
    assert bytes(p.evaluate("Array.from(file)")) == Path("sheet/editions/zh-Hans.bin").read_bytes()
    print("Offline starter, six reader panels and video recovered the exact Bible")


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1",0),Site) as server, sync_playwright() as pw, TemporaryDirectory() as temp:
        Thread(target=server.serve_forever, daemon=True).start()
        b = pw.chromium.launch()
        sender(b, f"http://127.0.0.1:{server.server_port}/home.html#editions="+",".join(steps), Path(temp))
        server.shutdown()
        receive(b, Path(temp))
        b.close()
