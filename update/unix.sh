set -eu
PATH=/usr/bin:/bin:/usr/local/bin:/data/data/com.termux/files/usr/bin
export PATH
exe=$1 target=$2 current=$3 mode=$4
url=https://baney75.github.io/power-in-the-blood/get
fail() { echo "pib: $*" >&2; exit 1; }
umask 077
tmp=$(mktemp -d)
trap 'rm -f "$tmp/ok" "$tmp/meta"; rmdir "$tmp"' EXIT
get() {
  # Also bound chunked transfers on older curl versions. Require both ends of the pipe.
  rm -f "$tmp/ok"
  (curl -q -fsS --proto '=https' --connect-timeout 8 --max-time 60 --retry 2 --max-filesize "$3" -o - "$url/$1" && : >"$tmp/ok") |
    head -c "$(($3 + 1))" >"$2" || return 1
  [ -f "$tmp/ok" ] && [ "$(wc -c <"$2")" -le "$3" ]
}
digest() {
  if command -v sha256sum >/dev/null; then d=$(sha256sum <"$1")
  elif command -v shasum >/dev/null; then d=$(shasum -a 256 <"$1")
  elif command -v sha256 >/dev/null; then d=$(sha256 -q <"$1")
  else fail "A SHA-256 tool is required."; fi
  echo "${d%% *}"
}
command -v curl >/dev/null || fail "Install curl to update."
old=$(digest "$exe")
get "$target.release" "$tmp/meta" 256 || fail "Cannot check for updates. Try again later."
meta=$(cat "$tmp/meta")
[ "$(wc -c <"$tmp/meta")" -eq "$((${#meta}+1))" ] || fail "Invalid metadata length."
build=${meta%% *} want=${meta##* }
case $build in ''|0*|*[!0-9]*|?????????????*) fail "Invalid build.";; esac
case $want in *[!0-9a-f]*) fail "Invalid digest.";; esac
[ "${#want}" = 64 ] && [ "$meta" = "$build $target $want" ] || fail "Invalid release."
[ "$build" -ge "$current" ] || fail "Refusing an older build."
if [ "$build" = "$current" ]; then
  [ "$want" = "$old" ] || fail "Conflicting builds."
  echo "Already up to date (build $current)."; exit 0
fi
echo "Update available: $current -> $build"
[ "$mode" = apply ] || exit 0
lock=$exe.update-lock
mkdir -m 700 "$lock" || fail "Directory is read-only or another update holds $lock."
trap 'rm -f "$tmp/ok" "$tmp/meta"; rmdir "$tmp"; rm -f "$lock/new" "$lock/old"; rmdir "$lock"' EXIT
trap 'exit 1' HUP INT TERM
[ "$(digest "$exe")" = "$old" ] || fail "Installation changed."
identity=$("$exe" --build) || fail "Cannot identify installed reader."
[ "$identity" = "$current $target" ] || fail "Installation changed."
get "$target" "$lock/new" 8388608
[ "$(digest "$lock/new")" = "$want" ] || fail "Download checksum mismatch."
# Require the same native container and CPU before trying a candidate.
format() {
  od -An -v -tx1 -N20 "$1" | awk '{for(i=1;i<=NF;i++) b[++n]=$i}
    END {if(n==20) print b[1] b[2] b[3] b[4] b[5] b[6] b[7] b[8] (b[1]=="7f"?b[19] b[20]:"")}'
}
native=$(format "$exe")
[ -n "$native" ] && [ "$native" = "$(format "$lock/new")" ] || fail "Wrong executable format."
chmod 755 "$lock/new"
identity=$("$lock/new" --build) || fail "Cannot identify candidate."
[ "$identity" = "$build $target" ] || fail "Wrong reader."
verse=$("$lock/new" john 3:16) || fail "Reader test failed."
case $verse in *"For God so loved the world"*) ;; *) fail "Empty reader.";; esac
[ ! -d "$exe.previous" ] && [ ! -L "$exe.previous" ] || fail "Cannot store backup."
cp -p "$exe" "$lock/old"
[ "$(digest "$lock/old")" = "$old" ] && [ "$(digest "$lock/new")" = "$want" ] || fail "Files changed."
mv -f "$lock/old" "$exe.previous"
[ "$(digest "$exe")" = "$old" ] && [ ! -L "$exe" ] || fail "Installation changed."
mv -f "$lock/new" "$exe"
echo "Installed build $build. Backup: $exe.previous"
