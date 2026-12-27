"""Run after ./build.sh wasm with pdftoppm, Pillow, zxing-cpp and Playwright Chromium."""
import base64
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from PIL import Image
import zxingcpp
from playwright.sync_api import sync_playwright


def scan(browser, folder, pdf):
    images = []
    for side, dpi in [(1, 600), (2, 350)]:
        prefix = folder / f"side{side}"
        run(["pdftoppm", "-png", "-singlefile", "-r", str(dpi), "-f", str(side),
             "-l", str(side), str(pdf), str(prefix)], check=True)
        images.append(prefix.with_suffix(".png"))
    with Image.open(images[1]) as rear:
        qr = zxingcpp.read_barcode(rear).bytes
    assert qr.startswith(b"data:text/html,") and len(qr) <= 2953
    page = fresh(browser, qr.decode("ascii"))
    page.wait_for_function("!!document.querySelector('input').onchange")
    page.locator("input").set_input_files(images[1])
    page.locator("#photos").wait_for()
    page.locator("#files").set_input_files(images[0])
    check(page)
    assert page.evaluate("back.qr") == qr.decode("ascii")
    assert 22 * 15 * 2175 >= 1.3 * 8 * page.evaluate("back.pack.length")
    print("Offline scan passed", pdf.name, flush=True)
    return page


def fresh(browser, url):
    tab = browser.new_page(offline=True, viewport={"width": 360, "height": 780}, has_touch=True)
    tab.set_default_timeout(120000)
    tab.on("request", lambda r: requests.append(r.url) if r.url.startswith(("http:", "https:")) else None)
    tab.goto(url)
    return tab


def check(page):
    page.wait_for_selector("body[data-now=read]")
    encoded = page.evaluate("""() => new Promise(ok => {
      const r = new FileReader(); r.onload = () => ok(r.result.split(',')[1]);
      r.readAsDataURL(new Blob([file]));
    })""")
    assert base64.b64decode(encoded) == Path("sheet/bible.pw").read_bytes()
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    page.locator("#mode").tap()
    assert page.evaluate("""['find','before','next'].every(id =>
        getComputedStyle(document.getElementById(id)).color !== 'rgb(255, 255, 255)')""")
    page.locator("#find").tap()
    page.locator("#q").fill("John 3:16")
    page.locator("#q").press("Enter")
    page.locator("#text").get_by_text("For God so loved", exact=False).first.wait_for()
    page.locator("#giveOpen").tap()
    assert page.locator("#size").input_value() == "offline"


def download(page, action, dest):
    with page.expect_download() as event:
        page.locator(action).tap()
    event.value.save_as(dest)
    assert 0 < dest.stat().st_size < 1000000


def test_paper():
    requests.clear()
    with TemporaryDirectory() as temp, sync_playwright() as pw:
        browser = pw.chromium.launch()
        folder = Path(temp)
        first = scan(browser, folder, Path("build/site/page/the-whole-bible-no-internet-letter.pdf"))
        original, copy = folder / "first.html", folder / "copy.html"
        assert first.locator("#send").is_hidden()
        download(first, "#copy", original)
        first.close()
        reader = fresh(browser, original.as_uri())
        reader.evaluate("""() => {
          navigator.canShare = () => true;
          navigator.share = async data => {window.sent = data; throw Error("denied")};
        }""")
        check(reader)
        reader.locator("#send").tap()
        reader.get_by_text("Can't share here", exact=False).wait_for()
        assert reader.evaluate("!sent.url && sent.files[0].size < 1000000")
        download(reader, "#copy", copy)
        reader.locator("#give summary").tap()
        for size in ("letter", "a4"):
            reader.locator("#paper").select_option(size)
            pdf = folder / (size + ".pdf")
            download(reader, "#print", pdf)
            scan(browser, folder, pdf).close()
        reader.close()
        received = fresh(browser, copy.as_uri())
        check(received)
        received.close()
        damaged = folder / "damaged.html"
        damaged.write_bytes(copy.read_bytes().replace(b'id="part-pack" data-sum="', b'id="part-pack" data-sum="9', 1))
        fresh(browser, damaged.as_uri()).get_by_text("Damaged copy.", exact=False).wait_for()
        assert not requests, requests
        browser.close()


requests = []
if __name__ == "__main__":
    test_paper()
