#!/bin/sh
# Builds everything into build/dist. Needs: blood 0.0.22, binaryen (wasm-opt), wabt (wasm2c), musl-dev, zip and zig
# (set ZIG if it isn't on the PATH). `./build.sh wasm` stops after the web page, the EPUB and the WebAssembly modules;
# `./build.sh TARGET...` builds only those programs, and `./build.sh micro` the C
# files for small chips.
set -eu
cd "$(dirname "$0")"
ZIG=${ZIG:-zig}
D=build/dist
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
  } >build/site/index.html
  cp web/sw.js web/manifest.json assets/icon.png install.sh install.ps1 build/site/
}

# The Bible for devices that can't run programs.
press() {
  blood build press.main -o build/press
  build/press assets/cover.png build/site
  chmod 644 build/site/*
}

# The version for small chips: C files, and the ESP32 sketch with them inside.
micro() {
  blood build pack.main -o build/pack
  mkdir -p build/micro/esp32/power
  build/pack c >build/micro/tables.h
  cp micro/power.h micro/power.c micro/stdio.c build/micro/
  cp micro/esp32/power/power.ino micro/power.h micro/power.c build/micro/tables.h build/micro/esp32/power/
}

# Everything a release holds: each program, the kit for a USB drive, and checksums.
pack_up() {
  micro
  K="build/kit/Power in the Blood"
  rm -rf build/kit
  rm -f "$D"/Power* "$D"/*.zip
  mkdir -p "$K/programs"
  cp "$D"/power-* "$K/programs/"
  cp kit/* install.sh install.ps1 LICENSE "$K/"
  cp build/site/index.html "$K/Power in the Blood.html"
  cp build/site/bible.epub "$K/Power in the Blood.epub"
  cp build/site/bible.pdf "$K/Power in the Blood.pdf"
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
  chmod -R a+rX build/site
}

# program NAME ZIG_TARGET [flags]: the C route, for every system but 64-bit Linux
program() {
  name=$1 target=$2
  shift 2
  mkdir -p "build/tmp-$name"
  $ZIG cc -target "$target" -Os -s -DNDEBUG -DWASM_RT_USE_MMAP=0 -DWASM_RT_MEMCHECK_BOUNDS_CHECK=1 \
    -Ihost/rt -Ibuild "$@" host/host.c build/power.c host/rt/wasm-rt-impl.c -lm -o "build/tmp-$name/$name" 2>"build/tmp-$name/log" ||
    { cat "build/tmp-$name/log" >&2; echo "FAILED $name" >&2; return 1; }
  mv "build/tmp-$name/$name" "$D/$name"
  echo "built $name"
}

one() {
  case $1 in
    linux-x64) BLOOD_CPU=generic blood build native.main --target x86_64-unknown-linux-musl --opt z --lto thin -o "$D/power-linux-x64" && echo "built power-linux-x64" ;;
    linux-arm64) program power-linux-arm64 aarch64-linux-musl ;;
    linux-armv6) program power-linux-armv6 arm-linux-musleabihf -mcpu=arm1176jzf_s ;;
    linux-x86) program power-linux-x86 x86-linux-musl -mcpu=i686 ;;
    linux-riscv64) program power-linux-riscv64 riscv64-linux-musl ;;
    linux-ppc64le) program power-linux-ppc64le powerpc64le-linux-musl ;;
    linux-loong64) program power-linux-loong64 loongarch64-linux-musl ;;
    freebsd-x64) program power-freebsd-x64 x86_64-freebsd ;;
    mac-arm64) program power-mac-arm64 aarch64-macos.11.0 ;;
    mac-x64) program power-mac-x64 x86_64-macos.10.15 ;;
    windows-x64) program power-windows-x64.exe x86_64-windows-gnu ;;
    windows-arm64) program power-windows-arm64.exe aarch64-windows-gnu ;;
    windows-x86) program power-windows-x86.exe x86-windows-gnu ;;
    *) echo "no such target: $1" >&2; return 1 ;;
  esac
}
ALL="linux-x64 linux-arm64 linux-armv6 linux-x86 linux-riscv64 linux-ppc64le linux-loong64 freebsd-x64 mac-arm64 mac-x64 windows-x64 windows-arm64 windows-x86"

if [ "${1:-}" = one ]; then one "$2"; exit; fi
if [ "${1:-}" = micro ]; then micro; exit; fi
wasm
site
press
[ "${1:-}" = wasm ] && exit
[ $# -gt 0 ] || all=yes
# shellcheck disable=SC2086
[ $# -gt 0 ] || set -- $ALL
printf '%s\n' "$@" | xargs -P "${JOBS:-4}" -I{} "$0" one {}
if [ "${all:-}" = yes ]; then pack_up; fi
