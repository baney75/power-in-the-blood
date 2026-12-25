#!/bin/sh
# Hands the Bible on. Run it from the kit's folder:
#   ./give.sh /Volumes/STICK /media/usb2     copies the whole kit to each folder or drive
#   ./give.sh pi@10.0.0.5 root@server2       installs `power` on each machine over ssh
# It only touches what you name, says what it did, and carries on if one fails.
set -u
cd "$(dirname "$0")" || exit 1
[ $# -gt 0 ] || { sed -n '2,5s/^# \{0,1\}//p' "$0"; exit 2; }
failed=0
for to in "$@"; do
  if [ -d "$to" ]; then
    if mkdir -p "$to/Power in the Blood" && cp -R ./* "$to/Power in the Blood/"; then echo "Copied to $to"
    else echo "FAILED $to" >&2; failed=1; fi
  else
    case $to in
      -*) echo "Not a place: $to" >&2; failed=1 ;;
      *@*)
        # Send only what this machine needs: the installer and the program for its chip.
        kind=$(ssh "$to" 'uname -s; uname -m' | tr '\n' ' ') || { echo "FAILED $to" >&2; failed=1; continue; }
        case $kind in
          Linux\ x86_64*) p=linux-x64 ;; Linux\ aarch64*) p='linux-arm64 linux-armv6' ;; Linux\ armv[45]*) p=linux-armv5 ;;
          Linux\ arm*) p=linux-armv6 ;; Linux\ mips*) p='linux-mips linux-mipsel' ;; Linux\ s390x*) p=linux-s390x ;;
          Linux\ i?86*) p=linux-x86 ;; Linux\ riscv64*) p=linux-riscv64 ;; Linux\ ppc64le*) p=linux-ppc64le ;;
          Linux\ loongarch64*) p=linux-loong64 ;; Darwin*) p='mac-arm64 mac-x64' ;; FreeBSD\ amd64*) p=freebsd-x64 ;;
          *) echo "No program for $to ($kind)" >&2; failed=1; continue ;;
        esac
        set -- install.sh
        for one in $p; do set -- "$@" "programs/power-$one"; done
        if tar cf - "$@" | ssh "$to" 'd=$(mktemp -d) && tar xf - -C "$d" && sh "$d/install.sh"; r=$?; rm -rf "$d"; exit $r'; then echo "Installed on $to"
        else echo "FAILED $to" >&2; failed=1; fi ;;
      *) echo "Not a folder or user@machine: $to" >&2; failed=1 ;;
    esac
  fi
done
exit $failed
