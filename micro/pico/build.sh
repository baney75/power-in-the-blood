#!/bin/sh
# Builds build/firmware/bible.uf2, one file for every Pico: drop it on the board's drive.
# Needs PICO_SDK_PATH (2.3.1), arm-none-eabi-gcc, cmake, ninja, and build/micro from `./build.sh micro`.
set -eu
cd "$(dirname "$0")/../.."
mkdir -p build/firmware
for board in pico_w pico2_w; do
  cmake -S build/micro/pico -B "build/$board" -G Ninja -DPICO_BOARD=$board -DCMAKE_BUILD_TYPE=MinSizeRel >"build/$board.log" || { cat "build/$board.log" >&2; exit 1; }
  cmake --build "build/$board"
done
# Each chip takes only the blocks marked for it, so both can share a file.
python3 build/micro/pico/join.py build/firmware/bible.uf2 build/pico_w/bible.uf2 build/pico2_w/bible.uf2
