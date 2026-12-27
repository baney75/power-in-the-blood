"""Run after ./build.sh wasm with pdftoppm, Pillow, zxing-cpp and Playwright Chromium and WebKit."""
import base64
import os
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory
from urllib.parse import quote, unquote

from PIL import Image, ImageOps
import zxingcpp
from playwright.sync_api import sync_playwright


def scan(browser, folder, pdf, *, camera=False, starter=Path("build/paper/starter.txt"), verify=None, wrong=None):
    images = []
    for side, dpi in [(1, 600), (2, 350)]:
        prefix = folder / f"side{side}"
        run(["pdftoppm", "-png", "-singlefile", "-r", str(dpi), "-f", str(side),
             "-l", str(side), str(pdf), str(prefix)], check=True)
        images.append(prefix.with_suffix(".png"))
    with Image.open(images[1]) as rear:
        qr = zxingcpp.read_barcode(rear, formats=zxingcpp.BarcodeFormat.QRCode).bytes
        if camera:
            # A phone-sized close-up, including the full block below the QR on Letter.
            photo = ImageOps.pad(rear.crop((50, 1730, 2925, 3850)), (4032, 3024), color="white")
            images[1] = folder / "camera.jpg"
            photo.save(images[1], quality=94)
    assert qr == starter.read_bytes()  # including every reprint
    assert qr.startswith(b"data:text/html,") and len(qr) <= 2953
    address = qr.decode("ascii")
    assert quote(unquote(address), safe=":/,;=*+()'") == address
    if pdf.name.startswith("the-whole") and not camera:
        prefix, markup = address.split(",", 1)
        address = prefix + "," + quote(unquote(markup), safe="")
        assert len(address) > 2953  # Same starter, too long to reprint verbatim.
    page = fresh(browser, address)
    page.wait_for_function("!!document.querySelector('input').onchange")
    picker = page.locator("input")
    assert picker.get_attribute("accept") == "image/*"
    if camera:
        picker.set_input_files({"name":"bad.jpg", "mimeType":"image/jpeg", "buffer":b"broken"})
        page.get_by_text("Try another photo").wait_for()
        assert picker.is_enabled() and not picker.input_value()
    picker.set_input_files(images[1])
    page.locator("#photos").wait_for()
    if wrong:
        page.locator("#files").set_input_files(wrong)
        page.wait_for_function("done && !reading && !file && document.body.dataset.now === 'start'")
        assert not page.locator("#text").inner_text()
    page.locator("#files").set_input_files(images[0])
    (verify or check)(page)
    assert page.evaluate("back.qr") == qr.decode("ascii")
    assert 22 * 15 * 2175 >= 1.3 * 8 * page.evaluate("back.pack.length")
    print("Offline scan passed", pdf.name, flush=True)
    return page


def fresh(browser, url):
    tab = browser.new_page(offline=True, viewport={"width": 360, "height": 780}, has_touch=True, is_mobile=True)
    tab.set_default_timeout(120000)
    tab.context.on("request", lambda r: requests.append(r.url) if r.url.startswith(("http:", "https:")) else None)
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
    assert page.locator("#chapter").input_value() == "3"
    assert page.locator("#book option:checked").inner_text() == "John"
    page.locator("#giveOpen").tap()
    assert page.locator("#size").input_value() == "offline"


def download(page, action, dest):
    with page.expect_download() as event:
        page.locator(action).tap()
    event.value.save_as(dest)
    assert 0 < dest.stat().st_size < 1000000


def check_terminal(browser, folder):
    # Exercise the first visit, before a service worker can protect downloads.
    root = Path("build/site")
    tab = browser.new_page(service_workers="block", has_touch=True)
    tab.set_default_timeout(5000)
    tab.add_init_script("""navigator.canShare = () => true;
        navigator.share = async data => window.sent = data.files[0];""")
    portable = (root / "holy-bible.html").read_bytes()
    replies = iter([None, b"<html>Unavailable</html>", b"x" * len(portable), portable])
    def route(request):
        name = request.request.url.split("/")[-1]
        if name == "holy-bible.html":
            data = next(replies)
            if data is None:
                return request.abort()
            return request.fulfill(body=data, content_type="text/html")
        if name in ("read.html", "save.js", "reader.html", "index.html", "paper.js"):
            return request.fulfill(path=root / ("page" if name not in ("read.html", "save.js") else "") / name)
        request.abort()
    tab.route("**/*", route)
    downloads = []
    tab.on("download", lambda d: downloads.append(d))
    tab.goto("https://reader.test/read.html")
    tab.locator("#g").click()
    for button in ("#download", "#send", "#download"):
        tab.evaluate("document.getElementById('shareStatus').textContent = ''")
        tab.locator(button).click()
        tab.get_by_text("Offline file unavailable", exact=False).wait_for()
        assert not downloads and not tab.evaluate("!!window.sent")
    download(tab, "#download", folder / "terminal.html")
    assert (folder / "terminal.html").read_bytes() == portable
    tab.goto("https://reader.test/page/index.html")
    tab.get_by_text("Photo tips").click()
    download(tab, "#saveScanner", folder / "scanner.html")
    tab.close()
    scanner = fresh(browser, (folder / "scanner.html").as_uri())
    scanner.locator("#photos").wait_for()
    scanner.close()
    terminal = browser.new_page(offline=True)
    terminal.add_init_script("""navigator.canShare = () => true;
        navigator.share = async data => { window.sent = data };""")
    terminal.goto((root / "read.html").resolve().as_uri())
    terminal.locator("#g").click()
    terminal.get_by_text("Share terminal edition").click()
    assert terminal.evaluate("!sent.url && sent.files[0].name === 'Power in the Blood.html'")
    terminal.close()


def share(page, dest):
    page.evaluate("window.sent = null; navigator.share = async data => { window.sent = data }")
    page.locator("#send").tap()
    page.wait_for_function("!!window.sent", timeout=3000)
    encoded = page.evaluate("""async () => {
      if (sent.url || sent.files.length !== 1) throw Error("expected one file");
      return new Promise(ok => {
        const r = new FileReader(); r.onload = () => ok(r.result.split(',')[1]);
        r.readAsDataURL(sent.files[0]);
      });
    }""")
    dest.write_bytes(base64.b64decode(encoded))
    assert 0 < dest.stat().st_size < 1000000


def test_paper():
    requests.clear()
    with TemporaryDirectory() as temp, sync_playwright() as pw:
        browser = pw.chromium.launch()
        folder = Path(temp)
        check_terminal(browser, folder)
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
        download(reader, "#copy", folder / "fallback.html")
        share(reader, copy)
        assert copy.read_bytes() == (folder / "fallback.html").read_bytes()
        reader.close()
        reader = fresh(browser, copy.as_uri())
        reader.evaluate("navigator.canShare = () => true; navigator.share = async () => {}")
        check(reader)
        share(reader, folder / "again.html")
        reader.locator("#give summary").tap()
        # Interrupt a draw, then reuse this document. The next print must finish.
        reader.evaluate("""() => {
            const data = file, text = chapters.join("\\x07");
            $("print").click(); $("give").close(); $("fresh").click();
            file = data; start(text); $("giveOpen").click();
        }""")
        reader.wait_for_function("!document.querySelector('#print').disabled")
        for size in ("letter", "a4"):
            reader.locator("#paper").select_option(size)
            pdf = folder / (size + ".pdf")
            download(reader, "#print", pdf)
            data = pdf.read_bytes()
            assert b"(The Whole Bible / en)" in data
            assert b"(Offline Bible / en / Start here)" in data
            assert b"/Subject(Berean Standard Bible, public domain)" in data
            scan(browser, folder, pdf).close()
        reader.close()
        received = fresh(browser, (folder / "again.html").as_uri())
        check(received)
        received.close()
        damaged = folder / "damaged.html"
        damaged.write_bytes(copy.read_bytes().replace(b'id="part-pack" data-sum="', b'id="part-pack" data-sum="9', 1))
        fresh(browser, damaged.as_uri()).get_by_text("Damaged copy.", exact=False).wait_for()
        assert not requests, requests
        browser.close()


def test_mobile_webkit():
    # Starts at the decoded QR text. Native Camera and Safari UI need a real phone.
    requests.clear()
    with TemporaryDirectory() as temp, sync_playwright() as pw:
        browser = pw.webkit.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE"))
        folder = Path(temp)
        for size in ("letter", "a4"):
            pdf = Path(f"build/site/page/the-whole-bible-no-internet-{size}.pdf")
            page = scan(browser, folder, pdf, camera=size == "letter")
            if size == "a4":
                saved = folder / "bible.html"
                download(page, "#copy", saved)
                page.close()
                page = fresh(browser, saved.as_uri())
                check(page)
                page.locator("#give summary").tap()
                page.locator("#paper").select_option(size)
                reprint = folder / "reprint.pdf"
                download(page, "#print", reprint)
                scan(browser, folder, reprint).close()
            page.close()
        assert not requests, requests
        browser.close()


requests = []
if __name__ == "__main__":
    test_paper()
    test_mobile_webkit()
