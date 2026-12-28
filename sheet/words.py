"""Gets the Bible ready for press.c: words.py DUMP KINDS OUT, or words.py DUMP - OUT to write what kinds.cpp reads.

DUMP is what `build/pack dump` prints. Capitals are set apart from words ("The" is "the" with a note), and the words
are put in order of kind, common ones first."""
import collections
import math
import re
import struct
import sys

PARA = 'p q1 q2 b li1 li2 qr d s1 s2 r lf ms qa pc'.split()
CONTROL = {0: '', 1: '\1', 2: '\2', 3: '\3', 4: '\4', 5: 'V', 6: 'SKIP', 7: '\\end'}
CONTROL.update({i + 8: '\\' + p for i, p in enumerate(PARA)})


def fold(w):
    low = w.lower()
    if w == low or not w[:1].isalpha() or ord(w[0]) > 255:
        return w, 0
    if w == low[0].upper() + low[1:]:
        return low, 1
    return (low, 2) if w == low.upper() else (w, 0)


tokens = []
for m in re.finditer(r'<(\d+)>|([^|\n]*)\|', open(sys.argv[1], encoding='utf-8').read()):
    tokens.append((CONTROL[int(m[1])], 0) if m[1] else fold(m[2]))
count = collections.Counter(w for w, _ in tokens)
words = [w for w, _ in sorted(count.items(), key=lambda x: (-x[1], x[0]))]
if sys.argv[2] == '-':
    at = {w: i for i, w in enumerate(words)}
    open(sys.argv[3], 'wb').write(struct.pack('<II%dI' % len(tokens), len(words), len(tokens), *[at[w] << 2 | c for w, c in tokens]))
    sys.exit()
lines = open(sys.argv[2]).read().split()
codes, kind = lines[1:257], list(map(int, lines[257:]))
shape, order = [], []


def walk(code):
    if code in codes:
        shape.append(0)
        order.append(codes.index(code))
    else:
        shape.append(1)
        walk(code + '0')
        walk(code + '1')


walk('')
members = collections.defaultdict(list)
for w, k in zip(words, kind):
    members[k].append(w)
out = [sorted(members[k], key=lambda w: (-int(math.log2(count[w]) / 2 + .01), w)) for k in order]
flat = [w for group in out for w in group]
at = {w: i for i, w in enumerate(flat)}
text = '\0'.join(flat).encode() + b'\0'
with open(sys.argv[3], 'wb') as f:
    f.write(struct.pack('<III256i', len(flat), len(tokens), len(text), *map(len, out)) + bytes(shape) + b'\0' + text)
    f.write(struct.pack('<%dI' % len(tokens), *[at[w] << 2 | c for w, c in tokens]))
print(len(tokens), 'tokens,', len(flat), 'words')
