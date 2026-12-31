"""Run after the site build. No internet or live host required."""
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlparse
import re
from subprocess import check_output
from PIL import Image
from playwright.sync_api import sync_playwright
import zxingcpp

ROOT = Path("build/site").resolve()
HOST = "https://blood.helives.dev/"
IDS = ["en", "es", "fr", "zh-Hans", "zh-Hant"]


def images(path):
    pdf = path.read_bytes()
    for match in re.finditer(rb"/Subtype/Image/Width .*?/Length (\d+)>>\nstream\n", pdf):
        yield pdf[match.end():match.end()+int(match[1])]


def route(request):
    url = request.request.url
    path = (ROOT / urlparse(url).path.lstrip("/")).resolve()
    if url.startswith(HOST) and ROOT in path.parents and path.is_file():
        return request.fulfill(path=path)
    request.abort()


def rendered(path):
    # At 72 dpi the raster includes the page size in points, in addition to its contents.
    return check_output(["pdftoppm", "-r", "72", "-gray", str(path)])


with TemporaryDirectory() as temp, sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(locale="zh-TW", service_workers="block", viewport={"width":320,"height":780})
    page.route("**/*", route)
    page.goto(HOST+"home.html")
    assert page.locator("html").get_attribute("lang") == "zh-Hant"
    assert page.locator("#editionFiles").is_hidden()
    page.evaluate("localStorage.pibLocale='es'; localStorage.pibEditions='fr'")
    page.reload()
    assert page.locator("#locale").input_value() == "es"
    assert page.locator("#editions input:checked").input_value() == "fr"
    url = HOST+"home.html#editions="+",".join(IDS)
    page.goto(url)
    page.reload()
    assert page.locator("html").get_attribute("lang") == "es"
    assert page.locator("#editions input:checked").count() == len(IDS)
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    assert page.evaluate("localStorage.pibEditions==='fr' && !localStorage.getItem('/pibEditions')")
    # A proxy can rewrite a direct HTML download. Reject a modified fetch and let Enter retry.
    for path, selector, filename in [
        ("editions/fr/holy-bible.html", '[data-edition="fr"]', "holy-bible-fr.html"),
        ("read.html", '#downloads a[download][href="read.html"]', "Power in the Blood.html")
    ]:
        original = (ROOT / path).read_bytes()
        link = page.locator(selector)
        received = []
        page.on("download", received.append)
        page.route("**/"+path, lambda r: r.fulfill(body=original[:-1]+b"X"), times=1)
        link.click()
        page.wait_for_function("s=>document.querySelector(s).textContent.includes('Error de descarga')", arg=selector)
        assert not received
        with page.expect_download() as clean:
            link.press("Enter")
        assert clean.value.suggested_filename == filename
        assert clean.value.path().read_bytes() == original
    # A mirror may include a private folder or invitation query in its address.
    page.evaluate("history.replaceState(null,'','/private-test/home.html?sender=private-test'+location.hash)")
    page.locator("#shareEditions summary").click()
    page.wait_for_function("document.getElementById('shareURL').textContent.length>0",timeout=3000)
    assert page.inner_text("#shareURL")==url,page.inner_text("#shareURL")
    page.evaluate("history.replaceState(null,'','/home.html'+location.hash)")
    with page.expect_download() as download:
        page.locator("#saveQR").click()
    assert zxingcpp.read_barcode(Image.open(download.value.path())).text == url
    names = page.locator("#editionLinks a[download]").evaluate_all("links=>links.map(a=>a.download)")
    assert len(names) == len(set(names)) == 2*len(IDS)
    for size, group in [("letter", IDS), ("a4", IDS), ("a4", ["fr"]), ("letter", ["es","zh-Hant"])]:
        page.goto(HOST+"home.html#editions="+",".join(group))
        page.wait_for_function("ids=>Array.from(document.querySelectorAll('#editions input:checked'),e=>e.value).join(',')===ids", arg=",".join(group))
        page.locator("#printSize").select_option(size)
        with page.expect_download() as download:
            page.locator("#printSet").click()
        result = Path(temp) / (size+".pdf")
        download.value.save_as(result)
        originals = [ROOT / ("page" if lang=="en" else "editions/"+lang) /
                     f"the-whole-bible-no-internet-{size}.pdf" for lang in group]
        assert list(images(result)) == [image for pdf in originals for image in images(pdf)]
        assert int(re.search(rb"Pages:\s+(\d+)", check_output(["pdfinfo", str(result)]))[1]) == 2*len(group)
        assert rendered(result) == b"".join(map(rendered, originals))
    page.route("**/*.pdf", lambda request: request.fulfill(body=b"damaged"))
    page.locator("#printSet").click()
    page.wait_for_function('!document.getElementById("printSet").disabled')
    assert page.locator("#printStatus").inner_text()
    page.unroute("**/*.pdf")
    with page.expect_download():
        page.locator("#printSet").click()
    for invalid in ["fr,fr", "fr,en,es,zh-Hans,zh-Hant,ru", "xx", "a"*65]:
        page.goto(HOST+"home.html#editions="+invalid)
        page.wait_for_function("document.querySelector('#read').getAttribute('href')==='editions/es/holy-bible.html'")
        assert page.locator("#editions input:checked").count() == 1
    page.goto(HOST+"home.html#editions=fr")
    page.reload()
    assert page.locator("#install summary").inner_text() == "Instalar en este dispositivo"
    box = page.locator('#editions input[value="fr"]')
    box.uncheck()
    page.evaluate("document.activeElement.blur()")
    page.keyboard.press("Enter")
    assert page.locator("#read").is_hidden() and page.url.endswith("home.html")
    box.check()
    page.evaluate("document.activeElement.blur()")
    page.keyboard.press("/")
    page.wait_for_function("document.activeElement.id==='q'", timeout=200000)
    assert "/editions/fr/holy-bible.html#find" in page.url
    page.fill("#q", "Jean 3:16")
    page.keyboard.press("Enter")
    assert page.locator("#chapter").input_value() == "3"
    page.close()
    browser.close()
print("Selection, QR, every duplex image and recovery passed")
