# Checks that the EPUB, the PDF and the web page say exactly what the program prints, red letters too:
#   power all > all.txt && python3 check.py all.txt SITE_DIR
# Compares every character but spaces. The PDF has no Hebrew letters or macrons, so those are set aside.
import html, re, sys, zipfile, zlib
want, site = open(sys.argv[1], encoding='utf-8').read(), sys.argv[2]
squeeze = lambda s: re.sub(r'\s', '', s)
words = lambda s: squeeze(html.unescape(re.sub(r'<[^>]+>', '', s)))
bad = 0
def same(name, a, b):
    global bad
    if a == b: print(f'{name}: {len(a)} characters, the same')
    else:
        bad += 1
        i = next((i for i in range(min(len(a), len(b))) if a[i] != b[i]), min(len(a), len(b)))
        print(f'{name}: DIFFERENT at {i}: {a[i-30:i+30]!r} / {b[i-30:i+30]!r}')

page = open(site + '/bible.html', encoding='utf-8').read()
page = page[page.index('<h1 id="b0">'):page.rindex('<p class="r">')]
book = zipfile.ZipFile(site + '/bible.epub')
assert book.testzip() is None
key = lambda n: [int(x) for x in re.findall(r'\d+', n)]
epub = ''.join(re.search(r'<body>(.*)</body>', book.read(n).decode(), re.S)[1] for n in sorted((n for n in book.namelist() if re.search(r'/b\d+-\d+\.xhtml', n)), key=key))

# The program prints no book titles, chapter links or footnotes.
def bare(s):
    s = re.sub(r'<h1.*?</h1>|<p class="toc">.*?</p>|<p class="c"><a href="#top">.*?</p>|<h3>Notes</h3>|<p class="n">.*?</p>', '', s, flags=re.S)
    return re.sub(r'<a class="f".*?</a>', '', s, flags=re.S)
same('web page', words(bare(page)), squeeze(want))
same('EPUB', words(bare(epub)), squeeze(want))
red = lambda s: words(''.join(re.findall(r'<b class="w">(.*?)</b>', s, re.S)))
same('red letters, EPUB against page', red(bare(epub)), red(bare(page)))

# The PDF's pages in order, without the running heads, against the web page with its footnotes.
data = open(site + '/bible.pdf', 'rb').read()
obj = {}
for m in re.finditer(rb'(?<=\n)(\d+) 0 obj\n(.*?)\nendobj\n', data, re.S): obj[int(m[1])] = m[2]
text, reds = [], []
for kid in re.findall(rb'(\d+) 0 R', re.search(rb'/Kids\[(.*?)\]', obj[2])[1])[1:]:
    body = obj[int(re.search(rb'/Contents (\d+)', obj[int(kid)])[1])]
    for line in zlib.decompress(body[body.index(b'stream\n') + 7:body.rindex(b'\nendstream')]).split(b'\n'):
        if re.match(rb'BT [\d.]+ 578\.0 ', line): continue
        for color, s in re.findall(rb'([\d. ]+r?g) (?:3\.4 Ts )?\(((?:\\.|[^\\)])*)\)Tj', line):
            s = re.sub(rb'\\(.)', rb'\1', s).decode('cp1252')
            text.append(s)
            if color.strip() == b'.78 .06 .18 rg': reds.append(s)
plain = lambda s: re.sub(r'[\u0590-\u05ff]', '', s).replace('ē', 'e').replace('ō', 'o')
full = re.sub(r'<p class="toc">.*?</p>|<p class="c"><a href="#top">.*?</p>', '', page, flags=re.S)
# A book of one chapter doesn't repeat its name over the text.
for one in ('Obadiah', 'Philemon', '2 John', '3 John', 'Jude'): full = re.sub(rf'<h2 id="c\d+">{one}</h2>', '', full)
same('PDF with footnotes', squeeze(''.join(text)), plain(words(full)))
same('red letters, PDF against page', squeeze(''.join(reds)), plain(red(bare(full))))
sys.exit(bad > 0)
