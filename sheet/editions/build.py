"""Build one offline edition from a reviewed eBible verse-per-line file."""
from collections import Counter
from messages import localize
import base64
import hashlib
import json
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

BOOKS = """GEN EXO LEV NUM DEU JOS JDG RUT 1SA 2SA 1KI 2KI 1CH 2CH EZR NEH EST JOB PSA PRO ECC SOL
ISA JER LAM EZE DAN HOS JOE AMO OBA JON MIC NAH HAB ZEP HAG ZEC MAL MAT MAR LUK JOH ACT ROM 1CO 2CO
GAL EPH PHI COL 1TH 2TH 1TI 2TI TIT PHM HEB JAM 1PE 2PE 1JO 2JO 3JO JUD REV""".split()


def encode(data, counts, characters):
    chapters = iter((b, i) for b, n in zip(BOOKS, counts, strict=True) for i in range(1, n + 1))
    dump, plain, prev = [], [], None
    for line in data.decode("utf-8-sig").splitlines():
        book, ref, text = line.split(" ", 2)
        ch, v = map(int, ref.split(":"))
        if (text and not text.strip()) or re.search(r"[\x00-\x1f<>|\\]", text):
            raise ValueError(f"Invalid text at {book} {ref}")
        if (book, ch) != prev:
            if (book, ch) != next(chapters, None):
                raise ValueError(f"Unexpected chapter {book} {ch}")
            if prev:
                dump.append("<7>\n")
                plain.append("\x07")
            prev, last = (book, ch), 0
        if not last < v <= 255:
            raise ValueError(f"Unexpected verse {book} {ref}")
        if not text:  # Some VPL files explicitly number a skipped verse.
            dump.append("<6>" * (v-last))
            plain.append("\x06" * (v-last))
            last = v
            continue
        # Preserve punctuation, spaces and skipped numbers. The codec folds Latin capitals.
        tokens = text if characters else re.findall(r"[\w\u064b-\u065f\u0670]+|.", text)
        if not characters:
            # bible.c inserts a space automatically between two Latin words.
            def word(token):
                return token[0].isascii() and token[0].isalnum() or 192 <= ord(token[0]) <= 255
            tokens = [t for i, t in enumerate(tokens) if not (
                t == " " and 0 < i < len(tokens)-1 and word(tokens[i-1]) and word(tokens[i+1]))]
        dump.append("<6>" * (v-last-1) + "<8><5>" + "".join(t + "|" for t in tokens))
        plain.append("\x06" * (v-last-1) + "\np\t\x05" + text)
        last = v
    if next(chapters, None) is not None:
        raise ValueError("Missing chapters")
    return "".join(dump) + "<7>\n", ("".join(plain) + "\x07").encode()


def run(*args):
    subprocess.run(args, check=True)


def compress(manifest, source, out):
    spec = json.loads(manifest.read_text())
    data = source.read_bytes()
    if hashlib.sha256(data).hexdigest() != spec["sha256"]:
        raise ValueError("Unexpected source. Review this translation before changing its digest.")
    html = Path("web/page/index.html").read_text()
    counts = json.loads(re.search(r"const COUNTS = (\[.*?\]);", html)[1])
    dump, expected = encode(data, counts, spec["characters"])
    if hashlib.sha256(expected).hexdigest() != spec["decoded"]:
        raise ValueError("Decoded text differs from the reviewed source")
    if out.exists():
        raise FileExistsError(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        work = Path(tmp).resolve()
        (work / "dump").write_text(dump)
        run("c++", "-O2", "sheet/kinds.cpp", "-o", work/"kinds")
        run("cc", "-O3", "-ffp-contract=off", "sheet/squeeze.c", "sheet/press.c", "-o", work/"squeeze")
        run(sys.executable, "sheet/words.py", work/"dump", "-", work/"words")
        vocab, tokens = struct.unpack("<II", (work/"words").read_bytes()[:8])
        if not 256 <= vocab < 1 << 20 or tokens >= 1 << 21:
            raise ValueError("Outside the word classifier's supported range")
        run(work/"kinds", work/"words", work/"classes")
        # Each leaf count has 12 bits. Move overflow to the smallest classes.
        classes = work/"classes"
        tree, ids = classes.read_text().splitlines()[:257], classes.read_text().splitlines()[257:]
        freq = Counter(ids)
        for missing in sorted(set(map(str, range(256))) - set(ids)):
            old = max(freq, key=freq.get)
            ids[ids.index(old)] = missing
            freq[missing] += 1
            freq[old] -= 1
        for i in reversed(range(len(ids))):
            if freq[ids[i]] >= 4096:
                freq[ids[i]] -= 1
                ids[i] = min(freq, key=freq.get)
                freq[ids[i]] += 1
        classes.write_text("\n".join(tree + ids) + "\n")
        run(sys.executable, "sheet/words.py", work/"dump", classes, work/"input")
        header = (work/"input").read_bytes()
        lengths = struct.unpack_from("<256I", header, 12)
        if max(lengths) >= 4096 or any(len(word) > 254 for word in header[1548:-4*tokens].split(b"\0")):
            raise ValueError("Dictionary exceeds the paper codec limits")
        run(work/"squeeze", work/"input", work/"raw")
        raw = (work/"raw").read_bytes()
        # Decode with the exact WebAssembly reader shipped on the sheet.
        (work/"expected").write_bytes(expected)
        run("node", "sheet/editions/verify.mjs", work/"raw", work/"expected")
        front = b"PL" + raw
        check_size(front)
        with out.open("xb") as f:
            f.write(front)
        print(spec["title"], len(front), hashlib.sha256(front).hexdigest())


def check_size(front):
    if not front.startswith(b"PLPW\x01") or len(front) > Path("sheet/bible.pw").stat().st_size:
        raise ValueError("Bad format or insufficient repair space")


def verify_front(front, digest):
    with tempfile.TemporaryDirectory(dir="build") as tmp:
        raw = Path(tmp)/"raw"
        raw.write_bytes(front[2:])
        run("node", "sheet/editions/verify.mjs", raw, "--digest", digest)


def publish(manifest):
    spec = json.loads(manifest.read_text())
    lang = manifest.stem
    if lang != spec["lang"] or not re.fullmatch(r"[a-z]{2,3}(-[A-Za-z]+)?", lang):
        raise ValueError("Invalid edition name")
    names = spec["books"]
    if len(names) != 66 or len(set(names)) != 66 or not all(names):
        raise ValueError("Expected 66 distinct book names")
    front = manifest.with_suffix(".bin").read_bytes()
    check_size(front)
    if hashlib.sha256(front).hexdigest() != spec.pop("packed"):
        raise ValueError("Unexpected compressed edition")
    verify_front(front, spec.pop("decoded"))
    mask = manifest.with_suffix(".mask").read_bytes()
    if hashlib.sha256(mask).hexdigest() != spec.pop("guide"):
        raise ValueError("Wrong print guide for this edition")
    out = Path("build/site/editions") / lang
    html = Path("web/page/index.html").read_text()
    with tempfile.TemporaryDirectory(dir="build") as tmp:
        work = Path(tmp).resolve()
        spec["sum"] = zlib.adler32(front)
        spec.pop("steps")
        spec["mask"] = base64.b64encode(mask).decode()
        page = work/"page"
        shutil.copytree("web/page", page)
        mark = "const EDITION = null;"
        if html.count(mark) != 1:
            raise ValueError("Missing edition slot")
        html = localize(html, lang)
        payload = json.dumps(spec, ensure_ascii=True).replace("<", r"\u003c")
        (page/"index.html").write_text(html.replace(mark, f"const EDITION = {payload};"))
        engine = "build/paper/engine.wasm"
        (work/"front").write_bytes(front)
        run("build/make", work/"front", work/"one", "1")
        run("node", "sheet/one.mjs", page, engine, work/"front")
        run("node", "sheet/back/back.mjs", work/"one-1.pbm", page, engine, work, lang)
        out.mkdir(parents=True, exist_ok=True)
        for path in [page/"holy-bible.html", *page.glob("*-no-internet-*.pdf")]:
            path.replace(out/path.name)
        (work/"starter.txt").replace(Path("build/paper") / (lang + ".txt"))


if __name__ == "__main__":
    if sys.argv[1:] == ["--publish"]:
        for manifest in sorted(Path("sheet/editions").glob("*.json")):
            publish(manifest)
    else:
        compress(*map(Path, sys.argv[1:]))
