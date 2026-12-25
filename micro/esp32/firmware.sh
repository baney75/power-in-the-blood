#!/bin/sh
# Builds build/firmware/CHIP.bin, one file that goes at address 0 of the chip's flash:
#   micro/esp32/firmware.sh esp32s3
# Needs arduino-cli with the esp32 core, and build/micro, which `./build.sh micro` makes.
set -eu
cd "$(dirname "$0")/../.."
chip=$1
# The slowest, plainest flash settings, since those work on every board.
case $chip in
  esp32) more=FlashMode=dio,FlashFreq=40 ;;
  esp32s3) more=FlashMode=dio,CDCOnBoot=cdc ;;
  esp32s2 | esp32c3 | esp32c5 | esp32c6) more=FlashMode=dio,FlashFreq=40,CDCOnBoot=cdc ;;
  *) echo "not a chip this knows: $chip" >&2; exit 1 ;;
esac
out=build/firmware/$chip
mkdir -p "$out"
arduino-cli compile --fqbn "esp32:esp32:$chip:PartitionScheme=huge_app,FlashSize=4M,$more" --output-dir "$out" build/micro/esp32/power
# The end of the 4 MB is blank, so leave it off.
python3 - "$out/power.ino.merged.bin" "build/firmware/$chip.bin" <<'P'
import sys
image = open(sys.argv[1], 'rb').read().rstrip(b'\xff')
image += b'\xff' * (-len(image) % 4096)
open(sys.argv[2], 'wb').write(image)
print(sys.argv[2], len(image), 'bytes')
P
