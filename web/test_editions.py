"""Run after the site build. No internet or live host required."""
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.parse import urlparse
import re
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


with TemporaryDirectory() as temp, sync_playwright() as pw:
    browser = pw.chromium.launch()
    page = browser.new_page(locale="zh-TW", service_workers="block", viewport={"width":320,"height":780})
    page.route("**/*", route)
    page.goto(HOST+"home.html")
    assert page.locator("html").get_attribute("lang") == "zh-Hant"
    assert page.locator("#editionFiles").is_hidden()
    page.locator("#locale").select_option("es")
    url = HOST+"home.html#editions="+",".join(IDS)
    page.goto(url)
    page.reload()
    assert page.locator("html").get_attribute("lang") == "es"
    assert page.locator("#editions input:checked").count() == len(IDS)
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    page.locator("#shareEditions summary").click()
    with page.expect_download() as download:
        page.locator("#saveQR").click()
    assert zxingcpp.read_barcode(Image.open(download.value.path())).text == url
    for size in ("letter", "a4"):
        page.locator("#printSize").select_option(size)
        with page.expect_download() as download:
            page.locator("#printSet").click()
        result = Path(temp) / (size+".pdf")
        download.value.save_as(result)
        pairs = [list(images(ROOT / ("page" if lang=="en" else "editions/"+lang) /
                             f"the-whole-bible-no-internet-{size}.pdf")) for lang in IDS]
        assert all(len(pair) >= 3 for pair in pairs)
        assert list(images(result)) == sum(pairs, [])
    page.route("**/*.pdf", lambda request: request.fulfill(body=b"damaged"))
    page.locator("#printSet").click()
    page.wait_for_function('!document.getElementById("printSet").disabled')
    assert page.locator("#printStatus").inner_text()
    page.unroute("**/*.pdf")
    with page.expect_download():
        page.locator("#printSet").click()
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
    browser.close()
print("Selection, QR, every duplex image and recovery passed")
