"""Run after ./build.sh paper. Test mislabeled releases and offline reader messages."""
import json
from pathlib import Path
from subprocess import CalledProcessError
from tempfile import TemporaryDirectory

from build import publish
from playwright.sync_api import sync_playwright

source = Path("sheet/editions")
with TemporaryDirectory(dir="build") as tmp:
    manifest = Path(tmp)/"es.json"
    spec = json.loads((source/"es.json").read_text())
    spec["packed"] = json.loads((source/"fr.json").read_text())["packed"]
    manifest.write_text(json.dumps(spec))
    manifest.with_suffix(".bin").write_bytes((source/"fr.bin").read_bytes())
    try:
        publish(manifest)
    except CalledProcessError as error:
        assert error.cmd[1] == "sheet/editions/verify.mjs"
    else:
        raise AssertionError("Published a French Bible as Spanish")

html = Path("web/page/index.html").read_text()
assert "?." not in html and "??" not in html and r"/[^\p" not in html
with sync_playwright() as pw:
    browser = pw.chromium.launch()
    for enabled in (True, False):
        home = browser.new_page(java_script_enabled=enabled, offline=True, viewport={"width":280,"height":640})
        if enabled:
            home.route("**/languages.js", lambda route: route.abort())
        built = Path("build/site/home.html")
        home.goto((built if built.exists() else Path("web/home.html")).resolve().as_uri())
        home.click("#editionFiles summary")
        assert home.evaluate("document.body.scrollWidth <= innerWidth")
        for lang in ("es", "fr", "zh-Hans", "zh-Hant"):
            for name in ("holy-bible.html", "the-whole-bible-no-internet-letter.pdf", "the-whole-bible-no-internet-a4.pdf"):
                href = "editions/" + lang + "/" + name
                assert home.locator(f'#editionFiles a[download][href="{href}"]').is_visible()
                assert (Path("build/site") / href).is_file()
        home.close()
    page = browser.new_page(offline=True)
    page.set_default_timeout(120000)
    for lang, miss, failure in [
        ("es", "No se encontraron", "No se pudo"),
        ("fr", "Aucun verset", "Création impossible"),
        ("zh-Hans", "未找到经文", "生成失败"),
        ("zh-Hant", "找不到經文", "產生失敗"),
    ]:
        page.goto((Path("build/site/editions")/lang/"holy-bible.html").resolve().as_uri())
        page.click("#find")
        jude = page.evaluate("NAMES[64]")
        for ref in (jude + "5", jude + " 1:5"):
            page.fill("#q", ref)
            page.press("#q", "Enter")
            assert page.input_value("#book") == "64" and page.input_value("#chapter") == "1"
            assert page.inner_text("#text h2") == jude + " 5"
            page.click("#find")
        page.fill("#q", "qzzzzmissing")
        page.press("#q", "Enter")
        assert page.inner_text("#state").startswith(miss)
        page.click("#giveOpen")
        page.click("#give summary")
        page.evaluate("() => { if (worker) worker.terminate(); worker = {postMessage(){throw Error('offline')}} }")
        page.click("#print")
        assert page.inner_text("#made").startswith(failure) and page.is_enabled("#print")
        print(lang, "search miss and failed print passed")
    browser.close()
