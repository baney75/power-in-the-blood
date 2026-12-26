"""Joins UF2 files for different chips into one: join.py OUT IN..."""
import struct
import sys

names = {0xE48BFF56: 'RP2040', 0xE48BFF59: 'RP2350', 0xE48BFF57: 'any address (a fix the RP2350 needs)'}
out = b''
for path in sys.argv[2:]:
    data = open(path, 'rb').read()
    assert data and len(data) % 512 == 0
    ends = {}
    for at in range(0, len(data), 512):
        magic, second, flags, address, size, number, count, family = struct.unpack_from('<8I', data, at)
        assert (magic, second) == (0x0A324655, 0x9E5D5157) and flags & 0x2000
        ends[family] = max(ends.get(family, 0), address + size)
    for family, end in ends.items():
        print(f'{path}: {names[family]}, up to {end:#x}')
    # A Pico has 2 MB, and Bluetooth keeps its notes in the last two blocks of 4 KB.
    if 0xE48BFF56 in ends:
        assert ends[0xE48BFF56] <= 0x10000000 + 0x200000 - 0x2000, 'too big for a Pico'
    out += data
open(sys.argv[1], 'wb').write(out)
print(sys.argv[1], len(out), 'bytes')
