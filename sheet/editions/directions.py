"""Render the short print guide once. Reprints need no installed fonts."""
from pathlib import Path
import json
import zlib
from PIL import Image, ImageDraw, ImageFont

for p in Path("sheet/editions").glob("*.json"):
    spec = json.loads(p.read_text())
    i = {"zh-Hans": 2, "zh-Hant": 3}.get(p.stem, 0)
    font = ImageFont.truetype("NotoSansCJK-Regular.ttc" if i else "NotoSans-Regular.ttf", 22 if i else 20, index=i)
    canvas = Image.new("1", (568, 444))
    pen = ImageDraw.Draw(canvas)
    y = 0
    for line in spec["steps"]:
        if not line:
            y += 12
            continue
        if pen.textlength(line, font=font) > canvas.width:
            raise ValueError(line)
        pen.text((0, y), line, font=font, fill=1, anchor="lt")
        y += 31
    if y > canvas.height:
        raise ValueError(y)
    data = zlib.compress(canvas.tobytes(), 9)
    print(p.stem, len(data), y)
    p.with_suffix(".mask").write_bytes(data)
