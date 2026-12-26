"""Makes one file for a board out of what Arduino built: join.py CHIP FOLDER PACKED OUT"""
import sys

chip, folder, packed, out = sys.argv[1:]
if chip == 'esp8266':
    # This chip sees only the first 1 MB of its flash. The packed text goes after that.
    program = open(f'{folder}/power.ino.bin', 'rb').read()
    assert program[0] == 0xE9 and len(program) <= 0xFF000, len(program)
    image = program.ljust(0x100000, b'\xff') + open(packed, 'rb').read()
else:
    # The end of the 4 MB is blank, so leave it off.
    image = open(f'{folder}/power.ino.merged.bin', 'rb').read().rstrip(b'\xff')
    # Both programs in it, the boot loader and the Bible, must be for this chip.
    number = {'esp32': 0, 'esp32s2': 2, 'esp32c3': 5, 'esp32s3': 9, 'esp32c6': 13, 'esp32h2': 16, 'esp32c5': 23}[chip]
    boot = {'esp32': 0x1000, 'esp32s2': 0x1000, 'esp32c5': 0x2000}.get(chip, 0)
    for at in boot, 0x10000:
        assert image[at] == 0xE9 and image[at + 12] == number, f'no {chip} program at {at:#x}'
image += b'\xff' * (-len(image) % 4096)
open(out, 'wb').write(image)
print(out, len(image), 'bytes')
