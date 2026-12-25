#!/bin/sh
# Installs `pib`, the whole Bible in your terminal. One file, no account, nothing running after.
#   curl -fsSL https://baney75.github.io/power-in-the-blood/install.sh | sh
# From a USB kit, run it with no internet: it uses the programs beside it.
# POWER_DIR chooses the folder. To remove: rm the file it names at the end.
set -eu
URL=https://baney75.github.io/power-in-the-blood/get

os=$(uname -s) cpu=$(uname -m)
case $cpu in
  x86_64 | amd64) cpu=x64 ;;
  aarch64 | arm64) cpu=arm64 ;;
  armv4* | armv5*) cpu=armv5 ;;
  armv6* | armv7* | armv8l | arm) cpu=armv6 ;;
  i?86) cpu=x86 ;;
  loongarch64) cpu=loong64 ;;
  mips*)
    # Both byte orders call themselves mips. The shell's own file says which this is.
    cpu=mips
    if [ "$(dd if=/bin/sh bs=1 skip=5 count=1 2>/dev/null)" = "$(printf '\001')" ]; then cpu=mipsel; fi ;;
esac
# A 32-bit system on a 64-bit chip runs only 32-bit programs.
if [ "$os" = Linux ] && [ "$(getconf LONG_BIT 2>/dev/null || echo 64)" = 32 ]; then
  case $cpu in x64) cpu=x86 ;; arm64) cpu=armv6 ;; esac
fi
case $os in
  Linux | Android) os=linux ;;
  Darwin) os=mac ;;
  FreeBSD) os=freebsd ;;
  *) echo "There's no program for $os yet. Open https://baney75.github.io/power-in-the-blood/ instead." >&2; exit 1 ;;
esac
# A Mac terminal running under Rosetta reports the wrong chip.
if [ "$os" = mac ] && [ "$(sysctl -n hw.optional.arm64 2>/dev/null || true)" = 1 ]; then cpu=arm64; fi
name=power-$os-$cpu

if [ -n "${POWER_DIR:-}" ]; then dir=$POWER_DIR
elif [ -n "${TERMUX_VERSION:-}" ] && [ -n "${PREFIX:-}" ]; then dir=$PREFIX/bin
elif [ -w /usr/local/bin ]; then dir=/usr/local/bin
else dir=$HOME/.local/bin
fi
mkdir -p "$dir"
tmp=$dir/.power.$$
trap 'rm -f "$tmp" "$tmp.sums"' EXIT

get() {
  if command -v curl >/dev/null 2>&1; then curl -fsSL "$1" -o "$2"
  elif command -v wget >/dev/null 2>&1; then wget -qO "$2" "$1"
  else echo "This needs curl or wget." >&2; return 1
  fi
}
sum() {
  if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1"
  elif command -v shasum >/dev/null 2>&1; then shasum -a 256 "$1"
  elif command -v sha256 >/dev/null 2>&1; then echo "$(sha256 -q "$1") x"
  else echo "none x"
  fi | cut -d' ' -f1
}

here=$(dirname "$0")
if [ -f "$here/programs/$name" ]; then
  cp "$here/programs/$name" "$tmp"
else
  get "$URL/$name" "$tmp" || { echo "Couldn't download $name. Open https://baney75.github.io/power-in-the-blood/ instead." >&2; exit 1; }
  get "$URL/SHA256SUMS" "$tmp.sums"
  want=$(awk -v n="$name" '$2 == n { print $1 }' "$tmp.sums")
  got=$(sum "$tmp")
  if [ -z "$want" ] || { [ "$got" != none ] && [ "$got" != "$want" ]; }; then
    echo "The download doesn't match its checksum, so nothing was installed. Try again." >&2
    exit 1
  fi
fi
chmod 755 "$tmp"
"$tmp" --version >/dev/null || { echo "$name doesn't run on this machine." >&2; exit 1; }
mv -f "$tmp" "$dir/pib"
# The command was called power at first. Take that one away, if it's ours.
if [ -f "$dir/power" ] && grep -q 'github.io/power-in-the-blood' "$dir/power" 2>/dev/null; then rm -f "$dir/power"; fi

echo "Installed $dir/pib"
"$dir/pib" john 3:16
case :$PATH: in
  *":$dir:"*) echo; echo "Type pib to read." ;;
  *) echo; echo "Type $dir/pib to read, or add $dir to your PATH." ;;
esac
