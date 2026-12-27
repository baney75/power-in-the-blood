#!/bin/sh
# Builds everything into build/dist. Needs: blood 0.0.22, binaryen (wasm-opt), wabt (wasm2c), musl-dev, zip and zig
# (set ZIG if it isn't on the PATH). `./build.sh wasm` stops after the web page, the EPUB and the WebAssembly modules;
# `./build.sh TARGET...` builds only those programs, and `./build.sh micro` the C
# files for small chips.
set -eu
cd "$(dirname "$0")"
ZIG=${ZIG:-zig}
D=build/dist
attempt=${GITHUB_RUN_ATTEMPT:-1}
[ "$attempt" -gt 0 ] && [ "$attempt" -lt 1000 ] || exit 1
release=0
if [ -n "${GITHUB_RUN_NUMBER:-}" ]; then release=$((GITHUB_RUN_NUMBER * 1000 + attempt)); fi
mkdir -p "$D"

wasm() {
  BLOOD_CPU=-mno-simd128 blood build wasm --emit cdylib --target wasm32-unknown-unknown --opt z -o build/raw.wasm
  F="--enable-bulk-memory --enable-sign-ext --enable-mutable-globals --enable-nontrapping-float-to-int"
  # shellcheck disable=SC2086
  wasm-opt -Oz $F build/raw.wasm -o build/power.wasm &
  # In a page the reader can't wait for a key, so this one can put its stack aside and return.
  # shellcheck disable=SC2086
  wasm-opt -Oz $F --asyncify --pass-arg=asyncify-imports@env.pw_read build/raw.wasm -o build/web.wasm
  wait
  wasm2c -n power build/power.wasm -o build/power.c
  sed -f host/wasm2c.sed build/power.c >build/power.tmp
  # Stop here if wasm2c has changed and the repairs no longer fit.
  [ "$(grep -c 'PLACE(' build/power.tmp)" = 3 ]
  mv build/power.tmp build/power.c
}

# The web page, whole in one file, and the site around it.
site() {
  mkdir -p build/site
  {
    sed '/@WASM@/,$d' web/index.html
    printf 'var WASM = "'
    base64 <build/web.wasm | tr -d '\n'
    printf '";\n'
    sed '1,/@WASM@/d' web/index.html
  } >build/site/read.html
  cp web/home.html build/site/home.html
  cp web/save.js web/terminal.css web/manifest.json assets/icon.png install.sh install.ps1 pi.sh build/site/
  # The pages for boards, and what they write, if micro/arduino/firmware.sh and micro/pico/build.sh have made it.
  mkdir -p build/site/esp32 build/site/boards build/site/bluetooth
  cp web/esp32/* build/site/esp32/
  cp web/boards/* build/site/boards/
  cp web/bluetooth/* build/site/bluetooth/
  for f in build/firmware/*.bin; do [ ! -f "$f" ] || cp "$f" build/site/esp32/; done
  [ ! -f build/firmware/bible.uf2 ] || cp build/firmware/bible.uf2 build/site/boards/
}

# The Bible for devices that can't run programs.
press() {
  blood build press.main -o build/press
  build/press assets/cover.png build/site
  find build/site -maxdepth 1 -type f -exec chmod 644 {} +
}

# The version for small chips: C files, and the Arduino sketch with them inside.
micro() {
  M=build/micro
  blood build pack.main -o build/pack
  rm -rf $M
  mkdir -p $M
  cp -R micro/* $M/
  build/pack c >$M/tables.h
  build/pack data >$M/packed.bin
  ${CC:-cc} -O2 -DPW_MEASURING -DPW_NO_DISK $M/measure.c $M/book.c $M/power.c -o build/measure
  build/measure >$M/sizes.h
  for f in power.h power.c book.h book.c site.c look.h store.h tables.h sizes.h; do cp $M/$f $M/arduino/power/; done
}

# The whole Bible as dots on one sheet of paper, and the reader for it. sheet/README.md says how it works.
paper() {
  P=build/site/page
  mkdir -p $P build/paper
  cp web/page/* $P/
  R="-target wasm32-wasi -mexec-model=reactor -ffp-contract=off -Wl,--strip-all sheet/app.c sheet/look.c sheet/code.c sheet/draw.c sheet/press.c sheet/bible.c"
  # shellcheck disable=SC2086
  $ZIG cc -O3 $R -msimd128 -o $P/fast.wasm
  # shellcheck disable=SC2086
  $ZIG cc -O3 $R -o $P/plain.wasm
  chmod 644 $P/*.wasm
  ${CC:-cc} -O2 sheet/make.c sheet/draw.c sheet/code.c -o build/make -lm
  build/make sheet/bible.pw build/paper/one 1
  build/make sheet/bible.pw build/paper/two 2
  build/make sheet/bible.pw build/paper/big 6 big
  node sheet/pdf.mjs build/paper/one-1.pbm build/paper/two-1.pbm build/paper/two-2.pbm $P build/paper/big-?.pbm
  # What travels alone is built small.
  # shellcheck disable=SC2086
  $ZIG cc -Oz $R -o build/paper/small.wasm
  wasm-opt -Oz --enable-bulk-memory --enable-sign-ext --enable-mutable-globals --enable-nontrapping-float-to-int build/paper/small.wasm -o build/paper/engine.wasm
  node sheet/one.mjs $P build/paper/engine.wasm sheet/bible.pw
  node sheet/back/back.mjs build/paper/one-1.pbm $P build/paper/engine.wasm build/paper
  mv $P/holy-bible.html build/site/
  python3 sheet/editions/build.py --publish
}

# A floppy that starts any old PC straight into the Bible. Needs ld.lld and python3.
# shellcheck disable=SC2086
floppy() {
  F=build/floppy
  mkdir -p $F
  C="$ZIG cc -target x86-freestanding-none -mcpu=i386 -ffreestanding -fno-pic -fno-stack-protector -fno-sanitize=all -fno-asynchronous-unwind-tables -Os -w -c"
  python3 floppy/image.py link build/power.c $F/program.ld
  $C -Ifloppy floppy/boot.S -o $F/boot.o
  $C floppy/unpack.c -o $F/unpack.o
  $C floppy/entry.S -o $F/entry.o
  W="-Ifloppy/include -Ihost/rt -Ibuild -DNDEBUG -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 -DWASM_RT_USE_STACK_DEPTH_COUNT=0 -fdata-sections -ffunction-sections"
  $C $W floppy/main.c -o $F/main.o
  $C $W build/power.c -o $F/power.o
  ld.lld -m elf_i386 -T floppy/boot.ld --oformat binary $F/boot.o $F/unpack.o -o $F/boot.bin
  ld.lld -m elf_i386 -T $F/program.ld --gc-sections $F/entry.o $F/main.o $F/power.o -o $F/program.elf
  ld.lld -m elf_i386 -T $F/program.ld --gc-sections --oformat binary $F/entry.o $F/main.o $F/power.o -o $F/program.bin
  python3 floppy/image.py pack $F/boot.bin $F/program.bin "$D/power-floppy.img" "$(python3 floppy/image.py size $F/program.elf)" floppy/README.txt
}

# Everything a release holds: each program, the kit for a USB drive, and checksums.
pack_up() {
  micro
  floppy
  K="build/kit/Power in the Blood"
  rm -rf build/kit
  rm -f "$D"/Power* "$D"/*.zip
  mkdir -p "$K/programs"
  cp "$D"/power-* "$K/programs/"
  cp kit/* install.sh install.ps1 pi.sh LICENSE "$K/"
  [ ! -f build/firmware/bible.uf2 ] || cp build/firmware/bible.uf2 "$K/For a Raspberry Pi Pico.uf2"
  cp build/site/read.html "$K/Power in the Blood.html"
  cp build/site/bible.epub "$K/Power in the Blood.epub"
  cp build/site/bible.pdf "$K/Power in the Blood.pdf"
  cp build/site/holy-bible.html "$K/The whole Bible in one small file.html"
  mkdir -p "$K/The whole Bible on one page"
  cp build/site/page/*.pdf "$K/The whole Bible on one page/"
  cp build/site/page/reader.html "$K/The whole Bible on one page/Open this to read a page.html"
  cp "$K"/Power*.html "$K"/Power*.epub "$K"/Power*.pdf "$D/"
  cp build/site/bible.html "$D/Power in the Blood (no scripts).html"
  (cd build/kit && zip -qr -9 "../dist/Power in the Blood - USB kit.zip" "Power in the Blood")
  (cd build/micro && zip -qr -9 "../dist/power-small-chips.zip" .)
  # GitHub turns spaces in file names into dots, so name them that way from the start.
  for f in "$D"/*\ *; do mv "$f" "$D/$(basename "$f" | sed 's/ - /-/g; s/[() ]\{1,\}/-/g; s/-\././')"; done
  (cd "$D" && rm -f SHA256SUMS && sha256sum ./* | sed 's#\./##' >SHA256SUMS)
  # The site hands out the downloads too, so installing needs nothing else.
  rm -rf build/site/get
  cp -R "$D" build/site/get
  for platform in $ALL; do
    file=power-$platform
    case $platform in windows-*) file=$file.exe ;; esac
    hash=$(sha256sum "$D/$file")
    printf '%s %s %s\n' "$release" "$file" "${hash%% *}" >"build/site/get/$file.release"
  done
  chmod -R a+rX build/site
}

# program NAME ZIG_TARGET [flags]: the C route, for every system but 64-bit Linux
program() {
  name=$1 target=$2 NET=
  shift 2
  case $target in *windows*) NET=-lws2_32 ;; esac

  $ZIG cc -target "$target" -Os -s -DNDEBUG -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 \
    -Ihost/rt -Ibuild -I"build/tmp-$name" "$@" host/host.c build/power.c host/rt/wasm-rt-impl.c -lm $NET -o "build/tmp-$name/$name" 2>"build/tmp-$name/log" ||
    { cat "build/tmp-$name/log" >&2; echo "FAILED $name" >&2; return 1; }
  mv "build/tmp-$name/$name" "$D/$name"
  echo "built $name"
}

one() {
  file=power-$1
  case $1 in windows-*) file=$file.exe ;; esac
  case $1 in *[!a-z0-9-]*|"") exit 1 ;; esac
  mkdir -p "build/tmp-$file"
  python3 update/embed.py "$file" "$release" "build/tmp-$file/release.h"
  case $1 in
    linux-x64) BLOOD_CPU=generic blood build native.main --target x86_64-unknown-linux-musl --opt z --lto thin -o "$D/power-linux-x64" && echo "built power-linux-x64" ;;
    linux-arm64) program power-linux-arm64 aarch64-linux-musl ;;
    linux-armv6) program power-linux-armv6 arm-linux-musleabihf -mcpu=arm1176jzf_s ;;
    linux-x86) program power-linux-x86 x86-linux-musl -mcpu=i686 ;;
    linux-riscv64) program power-linux-riscv64 riscv64-linux-musl ;;
    linux-ppc64le) program power-linux-ppc64le powerpc64le-linux-musl ;;
    linux-loong64) program power-linux-loong64 loongarch64-linux-musl ;;
    linux-s390x) program power-linux-s390x s390x-linux-musl -DWABT_BIG_ENDIAN=1 ;;
    linux-armv5) program power-linux-armv5 arm-linux-musleabi -mcpu=arm926ej_s ;;
    linux-mips) program power-linux-mips mips-linux-musleabi -mcpu=mips32 -DWABT_BIG_ENDIAN=1 ;;
    linux-mipsel) program power-linux-mipsel mipsel-linux-musleabi -mcpu=mips32 ;;
    freebsd-x64) program power-freebsd-x64 x86_64-freebsd ;;
    mac-arm64) program power-mac-arm64 aarch64-macos.11.0 ;;
    mac-x64) program power-mac-x64 x86_64-macos.10.15 ;;
    windows-x64) program power-windows-x64.exe x86_64-windows-gnu ;;
    windows-arm64) program power-windows-arm64.exe aarch64-windows-gnu ;;
    windows-x86) program power-windows-x86.exe x86-windows-gnu ;;
    *) echo "no such target: $1" >&2; return 1 ;;
  esac
}
ALL="linux-x64 linux-arm64 linux-armv6 linux-x86 linux-riscv64 linux-ppc64le linux-loong64 linux-s390x linux-armv5 linux-mips linux-mipsel freebsd-x64 mac-arm64 mac-x64 windows-x64 windows-arm64 windows-x86"

if [ "${1:-}" = one ]; then one "$2"; exit; fi
if [ "${1:-}" = micro ]; then micro; exit; fi
if [ "${1:-}" = floppy ]; then floppy; exit; fi
if [ "${1:-}" = paper ]; then paper; exit; fi
wasm
site
press
paper
node web/offline.mjs
[ "${1:-}" = wasm ] && exit
[ $# -gt 0 ] || all=yes
# shellcheck disable=SC2086
[ $# -gt 0 ] || set -- $ALL
printf '%s\n' "$@" | xargs -P "${JOBS:-4}" -I{} "$0" one {}
if [ "${all:-}" = yes ]; then pack_up; fi
