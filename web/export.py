"""Pack the web reader from a clean build. No firmware or native installers."""
from base64 import b64encode
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED
import json
import re


root = Path("build/site")
worker = (root / "sw.js").read_bytes()
match = re.fullmatch(rb"const files = (.+), optional = (.+);", worker.splitlines()[0])
if not match:
    raise ValueError("Missing offline manifest")
files = {"index.html", "bible.html", "bible.epub", "bible.pdf", "page/sw.js"}
files.update(str(p.relative_to(root)) for p in (root/"page").glob("the-whole-bible-*.pdf"))
hashes = {}
for group in match.groups():
    for route, integrity in json.loads(group):
        path = route + ("index.html" if route.endswith("/") else "")
        files.add(path)
        hashes[path] = integrity.encode()


def digest(data):
    return b"sha256-" + b64encode(sha256(data).digest())


# Optional hardware and USB downloads stay on the project's public site.
online = {"home.html": ["get/Power-in-the-Blood-USB-kit.zip"],
          "boards/index.html": ["../esp32/", "../boards/bible.uf2", "../get/power-small-chips.zip"]}
target = Path("build/bible-site.zip")
with ZipFile(target.with_suffix(".tmp"), "w", ZIP_DEFLATED) as archive:
    def write(name, data):
        entry = ZipInfo(name)
        entry.create_system = 0
        archive.writestr(entry, data, compress_type=ZIP_DEFLATED)

    write(".nojekyll", b"")
    for name in sorted(files):
        path = (root / name).resolve()
        if root.resolve() not in path.parents or ".." in Path(name).parts:
            raise ValueError(name)
        data = path.read_bytes()
        if name in hashes and digest(data) != hashes[name]:
            raise ValueError("Stale or damaged build at " + name)
        if name in online:
            for link in online[name]:
                url = "https://blood.helives.dev/" + link.removeprefix("../")
                data = data.replace(f'href="{link}"'.encode(), f'href="{url}"'.encode())
            worker = worker.replace(hashes[name], digest(data))
        write(name, data)
    write("sw.js", worker)
target.with_suffix(".tmp").replace(target)
print(target, target.stat().st_size, "bytes")
