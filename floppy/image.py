#!/usr/bin/env python3
"""Puts the bare-PC Bible on a 1.44 MB disk image: image.py link POWER.C OUT.ld, then
image.py pack BOOT.bin PROGRAM.bin OUT.img [README]. The disk is also a normal FAT one, so any
computer can look inside it."""
import lzma, re, struct, sys, zlib

SECTOR, DISK = 512, 2880
if sys.argv[1] == 'link':
    # The packed text can't be packed again, so it stays as it is, in place at 1 MB.
    best = (0, '')
    name, size = '', 0
    for line in open(sys.argv[2]):
        m = re.match(r'static const u8 (data_segment_data_\w+)\[\]', line)
        if m: name, size = m[1], 0
        elif name:
            size += line.count('0x')
            if '}' in line:
                best = max(best, (size, name)); name = ''
    open(sys.argv[3], 'w').write('''ENTRY(entry)
SECTIONS {
  . = 0x100000;
  .bible : { *(.rodata.%s) . = ALIGN(512); }
  .rest : { *(.entry) *(.text .text.*) *(.rodata .rodata.*) . = ALIGN(4096); *(.data .data.*) }
  . = ALIGN(4096);
  .bss (NOLOAD) : { bss_start = .; *(.bss .bss.* COMMON) . = ALIGN(4); bss_end = .; }
  . = ALIGN(65536);
  heap_start = .;
  ASSERT(heap_start <= 0x400000, "the program runs into its own packed copy")
  /DISCARD/ : { *(.eh_frame .comment .note* .llvm*) }
}
''' % best[1])
    print(best[0], best[1])
    sys.exit()

if sys.argv[1] == 'size':
    # How much of the program is the .bible section, from its ELF header.
    e = open(sys.argv[2], 'rb').read()
    at, = struct.unpack_from('<I', e, 32)
    width, count, names = struct.unpack_from('<3H', e, 46)
    heads = [struct.unpack_from('<10I', e, at + i * width) for i in range(count)]
    text = e[heads[names][4]:]
    print(next(h[5] for h in heads if text[h[0]:].startswith(b'.bible\0')))
    sys.exit()

boot, program, out = (open(sys.argv[2], 'rb').read(), open(sys.argv[3], 'rb').read(), sys.argv[4])
raw = int(sys.argv[5])
assert raw % SECTOR == 0 and len(boot) <= 17 * SECTOR and boot[510:512] == b'\x55\xaa'
packed = lzma.compress(program[raw:], lzma.FORMAT_RAW, filters=[{'id': lzma.FILTER_LZMA1, 'preset': 9 | lzma.PRESET_EXTREME, 'lc': 3, 'lp': 0, 'pb': 0, 'dict_size': 1 << 22}])
pad = lambda b: b + bytes(-len(b) % SECTOR)
data = pad(program[:raw]) + pad(packed)
first = 17 + 2 * 9 + 14
boot = bytearray(boot.ljust(17 * SECTOR, b'\0'))
at = boot.index(b'INFO') + 4
struct.pack_into('<5I', boot, at, first, raw // SECTOR, len(pad(packed)) // SECTOR, len(packed), zlib.crc32(data))

files = [(b'BIBLE   BIN', data)]
if len(sys.argv) > 6: files.append((b'README  TXT', open(sys.argv[6], 'rb').read()))
fat, root, area, cluster = [0xFF0, 0xFFF], b'', b'', 2
root += struct.pack('<11sB10sHHHI', b'HOLY BIBLE ', 8, b'', 0, 0x5D99, 0, 0)
for name, body in files:
    n = -(-len(body) // SECTOR)
    root += struct.pack('<11sB10sHHHI', name, 1, b'', 0, 0x5D99, cluster, len(body))
    fat += [cluster + i + 1 for i in range(n - 1)] + [0xFFF]
    cluster += n
    area += pad(body)
fat += [0] * (len(fat) % 2)
table = b''.join(struct.pack('<I', a | b << 12)[:3] for a, b in zip(fat[::2], fat[1::2])).ljust(9 * SECTOR, b'\0')
image = bytes(boot) + table * 2 + root.ljust(14 * SECTOR, b'\0') + area
free = DISK * SECTOR - len(image)
assert free >= 0, f'{-free} bytes too big for a floppy'
open(out, 'wb').write(image.ljust(DISK * SECTOR, b'\0'))
print(f'{out}: {len(area)} bytes used, {free} free')
