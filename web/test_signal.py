"""Exercise the actual sender at phone widths, including a cold offline receiver."""
import time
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
        path = root/name
        p.locator("#panel").screenshot(path=path, scale="device")
        # Simulate a close camera crop from actual display pixels, never the backing bitmap.
        with Image.open(path) as image:
            assert abs(image.width-image.height) <= 1 and max(image.size) <= 286
            image.resize((image.width*3, image.height*3), Image.Resampling.NEAREST).save(path)

    capture("starter.png")
    p.click("#runBeam")
    assert p.inner_text("#frame") == "1 / 15"
    for i in range(15):
        if i:
            p.click("#nextPanel")
        capture(f"pack{i:02}.png")
    p.click("#runBeam")
    p.check("#steady")
    p.click("#runBeam")
    p.wait_for_timeout(550)
    assert p.inner_text("#frame") == "1 / 182"
    p.wait_for_function("document.getElementById('frame').textContent === '2 / 182'", timeout=2500)
    p.click("#runBeam")
    p.wait_for_timeout(1050)
    assert p.inner_text("#frame") == "2 / 182"
    p.click("#prevPanel")
    p.uncheck("#steady")
    start = time.monotonic()
    p.click("#runBeam")
    for i in range(182):
        p.wait_for_function("i => document.getElementById('frame').textContent === i+' / 182'", arg=i+1, timeout=2500)
        capture(f"part{i:03}.png")
    assert 70 < time.monotonic()-start < 96
    c.close()


def receive(browser, root):
    for i in (0,91):
        subprocess.run(["ffmpeg","-loglevel","error","-framerate","5/2","-start_number",str(i),"-i",str(root/"part%03d.png"),
                        "-vf","fps=10","-frames:v","364","-c:v","libvpx-vp9","-b:v","0",
                        "-crf","18","-threads","3","-row-mt","1","-speed","5","-pix_fmt","yuv420p",
                        str(root/f"{i}.webm")], check=True)
    qr = zxingcpp.read_barcode(Image.open(root/"starter.png")).bytes
    assert len(qr) <= 2953
    p = browser.new_page(offline=True, viewport={"width":390,"height":844}, is_mobile=True, has_touch=True)
    p.goto(qr.decode())
    p.wait_for_function("!!document.querySelector('input').onchange")
    p.locator("input").set_input_files(sorted(root.glob("pack??.png")))
    p.locator("#useClip").wait_for(timeout=240000)
    def clip(n):
        p.locator("#clip").set_input_files(root/f"{n}.webm")
        p.wait_for_function("done || !movie", timeout=360000)
    clip(0)
    assert p.evaluate("!done && last.have > .25")
    p.evaluate("""() => {
        const target=worker;
        target.postMessage = () => setTimeout(()=>target.onerror({message:'test failure'}), 5);
    }""")
    clip(91)
    assert p.evaluate("!done && !busy && !worker && !movie")
    clip(91)
    p.wait_for_function("done || (!movie && document.body.dataset.now==='scan')", timeout=360000)
    assert p.evaluate("done"), p.inner_text("#say")
    assert bytes(p.evaluate("Array.from(file)")) == Path("sheet/editions/zh-Hans.bin").read_bytes()
    print("Offline starter, 15 rendered reader panels and two clips after decoder failure recovered the exact Bible")


if __name__ == "__main__":
    with ThreadingHTTPServer(("127.0.0.1",0),Site) as server, sync_playwright() as pw, TemporaryDirectory() as temp:
        Thread(target=server.serve_forever, daemon=True).start()
        b = pw.chromium.launch()
        sender(b, f"http://127.0.0.1:{server.server_port}/home.html#editions="+",".join(steps), Path(temp))
        server.shutdown()
        receive(b, Path(temp))
        b.close()
