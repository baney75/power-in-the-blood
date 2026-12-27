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
assert "?." not in html and "??" not in html
with sync_playwright() as pw:
    browser = pw.chromium.launch()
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
        page.fill("#q", "qzzzzmissing")
        page.press("#q", "Enter")
        assert page.inner_text("#state").startswith(miss)
        page.click("#giveOpen")
        page.evaluate("() => { if (worker) worker.terminate(); worker = {postMessage(){throw Error('offline')}} }")
        page.click("#print")
        assert page.inner_text("#made").startswith(failure) and page.is_enabled("#print")
        print(lang, "search miss and failed print passed")
    browser.close()
