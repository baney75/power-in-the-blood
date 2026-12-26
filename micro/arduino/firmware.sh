#!/bin/sh
# Builds build/firmware/CHIP.bin, one file that goes at address 0 of the chip's flash:
#   micro/arduino/firmware.sh esp32s3
# Needs arduino-cli with the esp32 or esp8266 core, and build/micro, which `./build.sh micro` makes.
set -eu
cd "$(dirname "$0")/../.."
chip=$1
# The slowest, plainest flash settings, since those work on every board.
three=PartitionScheme=huge_app,FlashSize=4M,FlashMode=dio
case $chip in
  esp32) board=esp32:esp32:esp32:$three,FlashFreq=40 ;;
  # These two can be a USB drive.
  esp32s3) board=esp32:esp32:esp32s3:$three,USBMode=default ;;
  esp32s2) board=esp32:esp32:esp32s2:$three,FlashFreq=40 ;;
  esp32c3 | esp32c5 | esp32c6) board=esp32:esp32:$chip:$three,FlashFreq=40,CDCOnBoot=cdc ;;
  esp32h2) board=esp32:esp32:esp32h2:$three,CDCOnBoot=cdc ;;
  esp8266) board=esp8266:esp8266:generic:eesz=4M1M,FlashMode=dout,FlashFreq=40,ResetMethod=nodemcu,mmu=3232,ip=lm2f ;;
  *) echo "not a chip this knows: $chip" >&2; exit 1 ;;
esac
out=build/firmware/$chip
mkdir -p "$out"
arduino-cli compile --fqbn "$board" --output-dir "$out" build/micro/arduino/power
python3 micro/arduino/join.py "$chip" "$out" build/micro/packed.bin "build/firmware/$chip.bin"
