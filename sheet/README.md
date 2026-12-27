# The page of dots

This folder puts a file of up to about 840 KB on one side of one sheet of paper, and reads it back with a phone. The page this project prints holds the whole Bible.

## What's on the paper

- **Cells.** The page is a grid of black and white cells, 300 to the inch, so each is a 2 x 2 square of dots on a 600 dpi printer. Pages with big dots use 150 to the inch.
- **Marks.** Every 81 cells there's a mark: a black 5 x 5 square with two white cells around it. A page has 30 across and 38 down (15 and 19 with big dots).
- **Tags.** The 5 x 9 cells to the right of each mark say where on the page it is, in 36 cells, and carry a piece of a 63-bit word in the other 9. That word gives the size of the grid, which page this is, how many there are, how much data they hold, and a CRC-16 of all that. So any piece of the page a few marks wide says what it is and where it belongs, whichever way up it is.
- **Everything else is data.** It works out to 868 KB of cells on a page.

## Repairs

The data and its repairs are one big error-correcting code (an LDPC code of the "repeat-accumulate" kind) over all the pages together, with neighbors in the code spread far apart on the paper. A stain costs a little everywhere and never a whole chapter. Reading gives each cell a belief instead of a yes or no, and beliefs from several photos add up.

With the Bible on it, one side has 19% for repairs, two sides have 59%, and the six big-dot pages 43%.

The file in the code starts with `PAGE`, its length and its CRC-32, 12 bytes in all, and is scrambled so that no data can look like a mark. Nothing counts as read until that CRC-32 agrees.

## Reading

`look.c` finds the marks at any size and angle, walks the grid, reads the tags, and settles each mark on its known pattern. Then for every square between four marks it follows the bend of the paper, works out how the ink and the lens have smeared the cells together there, and undoes it.

It wants about 2 pixels to a cell. That's a phone held about a hand's width away.

## The Bible itself

`bible.pw` is the text with its headings, verse numbers, footnotes and red letters, in 704 KB. `press.c` guesses each word from the ones before it, seventeen ways at once, and a small network learns as it goes which guesses to trust. The reader makes the same guesses in step, so only the surprises are stored. All of its arithmetic is plain floats in a fixed order, which is why `-ffp-contract=off` matters: every machine has to get the same answer.

The first three bytes are `PW` and a version number. Paper lasts, so a reader should keep opening every version that was ever printed.

To make `bible.pw` again after the text changes:

```sh
build/pack dump > build/dump.txt
python3 sheet/words.py build/dump.txt - build/words.bin
c++ -O2 sheet/kinds.cpp -o build/kinds
build/kinds build/words.bin build/kinds.txt
python3 sheet/words.py build/dump.txt build/kinds.txt build/squeeze.bin
cc -O3 -ffp-contract=off sheet/squeeze.c sheet/press.c -o build/squeeze
build/squeeze build/squeeze.bin sheet/bible.pw
```

## Files

| File | What it does |
| --- | --- |
| `code.c`, `draw.c`, `make.c` | the layout, the repairs, and drawing pages |
| `look.c` | reading a picture |
| `press.c`, `bible.c` | the squeezed text |
| `app.c` | what the web page calls |
| `pdf.mjs`, `one.mjs`, `check.mjs` | the PDFs, the one-file reader, and the check that the page's text is the program's text |
| `back/` | the back of the page that needs no internet |

The reader's web page is in `web/page/`.

## The back

A new phone can't read the dots, so the back of the "no internet" page carries the reader:

1. The QR code (version 40, level L) holds one `data:text/html,` address with all of `starter.js` in it. `code.mjs` makes it. It has to stay under 2,953 characters, and the build stops if it doesn't.
2. The big dots are 22 x 15 squares of 48 x 48 cells at 133 cells an inch, with a mark like a QR code's corner at each crossing. Each square starts with 48 cells that say which one it is. `block.mjs` makes them, with a simple repeat-accumulate code over the whole block, and `starter.js` undoes it.
3. Inside is the reader's page and its engine, packed with gzip. The starter opens the page, and the page takes it from there.

`one.mjs` also writes `holy-bible.html`: the same reader with `bible.pw` in it. Both are kept as text, 7 bits to a letter, so any website, chat or disk passes them on unchanged.

## One edition per sheet

Each edition has its own printed reader. Start on the back of that same sheet. The two-byte PL prefix keeps older English readers from silently labeling another translation as English. The matching reader checks the front before opening it and keeps a separate offline store. The starter still needs a camera that can copy a data address. For iPhone, the printed Shortcuts procedure is experimental.

The [Spanish](https://ebible.org/spaRV1909/), [French](https://ebible.org/fraLSG/), [Simplified Chinese](https://ebible.org/cmn-cu89s/) and [Traditional Chinese](https://ebible.org/cmn-cu89t/) texts come from public domain eBible.org verse-per-line editions. These editions contain the publisher's verse text without study notes. Each manifest pins the publisher file, the exact decoded text and the compressed bytes. Publication decodes the front with the same WebAssembly reader and checks its text against the reviewed digest. The normal build needs no translation download.

To reproduce an edition, extract the named VPL text from the source ZIP in its manifest. With the matching source, a C and C++ compiler, Python 3.10 or newer and the usual paper tools, run the following from the repository root.

```sh
./build.sh paper
python3 sheet/editions/build.py sheet/editions/es.json spaRV1909_vpl.txt build/es.bin
cmp build/es.bin sheet/editions/es.bin
python3 sheet/editions/check_release.py
PYTHONPATH=web python3 sheet/editions/check.py build/site/editions/zh-Hans
```

Only use a translation after reviewing redistribution rights, all 66 books, numbering, local book names and instructions. The encoder requires the same chapter structure as the English edition. It checks every decoded byte and rejects files that reduce the front's repair margin. A source change needs a new review. To regenerate the print guides, use Pillow with Noto Sans and Noto Sans CJK and run `python3 sheet/editions/directions.py`. Each mask is a compressed one-bit picture so printing again needs no fonts.
