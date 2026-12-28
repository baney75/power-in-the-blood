"""PYTHONPATH=web python3 sheet/editions/check.py build/site/editions/zh-Hans"""
import os
import sys
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

import test_paper as paper
from playwright.sync_api import sync_playwright

root = Path(sys.argv[1]).resolve()
front = Path("sheet/editions/zh-Hans.bin")
english = Path("build/site/page/the-whole-bible-no-internet-letter.pdf")
chinese = root / english.name


def search(page, query):
    page.locator("#find").tap()
    page.locator("#q").fill(query)
    page.locator("#q").press("Enter")


def verify(page):
    page.wait_for_selector("body[data-now=read]")
    assert page.title() == "新标点和合本"
    assert page.evaluate("document.body.scrollWidth <= innerWidth")
    assert page.evaluate("file.length") == front.stat().st_size
    search(page, "约翰福音3:16")
    assert page.locator("#chapter").input_value() == "3"
    assert "神爱世人" in page.locator("#text").inner_text()
    assert page.locator("#book option:checked").inner_text() == "约翰福音"
    search(page, "爱世人")
    assert "约翰福音 3:16" in page.locator("#text").inner_text()
    page.locator("#giveOpen").tap()
    assert page.locator("#size option").count() == 1


def picture(pdf, name):
    run(["pdftoppm", "-png", "-singlefile", "-r", "600", str(pdf), str(folder/name)], check=True)
    return folder / (name + ".png")


with TemporaryDirectory() as tmp, sync_playwright() as pw:
    folder = Path(tmp)
    browser = pw.webkit.launch(executable_path=os.getenv("WEBKIT_EXECUTABLE"))
    page = paper.scan(browser, folder, chinese, camera=True, starter=Path("build/paper/zh-Hans.txt"),
                      verify=verify, wrong=picture(english, "wrong-en"))
    saved = folder/"copy.html"
    paper.download(page, "#copy", saved)
    page.close()
    page = paper.fresh(browser, saved.as_uri())
    verify(page)
    with page.expect_download() as event:
        page.locator("#plain").tap()
    text = event.value.path().read_text()
    assert text.startswith("新标点和合本") and "16 「　神爱世人" in text
    page.locator("#give summary").tap()
    page.locator("#paper").select_option("a4")
    paper.download(page, "#print", folder/"reprint.pdf")
    page.close()
    paper.scan(browser, folder, folder/"reprint.pdf", starter=Path("build/paper/zh-Hans.txt"), verify=verify).close()
    paper.scan(browser, folder, english, wrong=picture(chinese, "wrong-zh")).close()
    assert not paper.requests, paper.requests
    browser.close()
print("Offline Chinese reader, mixed sheets, export and reprint passed")
