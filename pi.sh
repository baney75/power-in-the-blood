#!/bin/sh
# Turns a Raspberry Pi, or any Linux computer with Wi-Fi, into a free Bible hotspot.
#   curl -fsSL https://baney75.github.io/power-in-the-blood/pi.sh | sudo sh
# It makes an open Wi-Fi network called FREE BIBLE. Phones that join get the whole Bible in their
# browser, with no internet. It starts by itself whenever the computer has power.
# From a USB kit, run it with no internet: sudo sh pi.sh
#
#   --yes   go ahead even if this computer uses the same Wi-Fi to get online
#   --ssh   let people on FREE BIBLE reach this computer's ssh too
#   --undo  take it all away again (sudo free-bible-off does the same)
#
# Visitors can reach the Bible and nothing else: not your home network, not the internet.
# Needs systemd and NetworkManager, which Raspberry Pi OS has had since 2023 (Bookworm).
set -eu
NAME="FREE BIBLE" IP=10.42.0.1
URL=https://baney75.github.io/power-in-the-blood
UNITS=/etc/systemd/system
OFF=/usr/local/bin/free-bible-off

say() { printf '%s\n' "$*"; }
stop() { printf '%s\n' "$*" >&2; exit 1; }
has() { command -v "$1" >/dev/null 2>&1; }

undo() {
  systemctl disable --now free-bible.service free-bible-net.service >/dev/null 2>&1 || true
  nmcli connection delete free-bible >/dev/null 2>&1 || true
  rm -f "$UNITS/free-bible.service" "$UNITS/free-bible-net.service" /etc/free-bible.nft "$OFF"
  systemctl daemon-reload
}

yes='' ssh=''
for a in "$@"; do
  case $a in
    --yes) yes=1 ;;
    --ssh) ssh=1 ;;
    --undo) [ "$(id -u)" = 0 ] || stop "Run it with sudo."; undo; say "The hotspot is gone. pib is still installed."; exit ;;
    *) stop "Don't know $a. The choices are --yes, --ssh and --undo." ;;
  esac
done

[ "$(id -u)" = 0 ] || stop "This changes the computer's Wi-Fi, so it needs sudo:
  curl -fsSL $URL/pi.sh | sudo sh"
has systemctl && has nmcli && nmcli -t general status >/dev/null 2>&1 ||
  stop "This needs systemd and NetworkManager, and this computer isn't using them.
You can still share the Bible on the network it's on: install pib, then run  pib serve"

wifi=$(nmcli -t -f DEVICE,TYPE device | awk -F: '$2 == "wifi" { print $1; exit }')
[ -n "$wifi" ] || stop "This computer has no Wi-Fi, or it's switched off. pib serve still works on a cable."

# One radio can't be on two networks. Say so before cutting anyone off.
if [ -z "$yes" ] && ip route show default 2>/dev/null | grep -q "dev $wifi " && ! ip route show default | grep -qv "dev $wifi "; then
  stop "This computer gets online through $wifi, the same Wi-Fi the hotspot needs.
Going ahead will take it offline, and if you're here over ssh you'll be cut off.
Plug in a network cable first, or if that's fine, run it again with --yes:
  curl -fsSL $URL/pi.sh | sudo sh -s -- --yes"
fi

# Everything that needs the internet comes first.
here=$(dirname "$0")
if [ -f "$here/install.sh" ] && [ -d "$here/programs" ]; then
  POWER_DIR=/usr/local/bin sh "$here/install.sh" >/dev/null
else
  if has curl; then i=$(curl -fsSL "$URL/install.sh"); else i=$(wget -qO- "$URL/install.sh"); fi || stop "Couldn't download the installer."
  printf '%s\n' "$i" | POWER_DIR=/usr/local/bin sh >/dev/null
fi
need=''
has dnsmasq || need="$need dnsmasq-base"
has nft || need="$need nftables"
if [ -n "$need" ]; then
  has apt-get || stop "Install these first:$need"
  say "Installing$need"
  # shellcheck disable=SC2086
  DEBIAN_FRONTEND=noninteractive apt-get install -y -qq $need >/dev/null || stop "Couldn't install$need."
fi

undo
ports=80; [ -z "$ssh" ] || ports='22, 80'
cat >/etc/free-bible.nft <<RULES
# What people on the open Wi-Fi may reach: an address, a name, and the Bible.
table inet free_bible
delete table inet free_bible
table inet free_bible {
  chain in {
    type filter hook input priority -10; policy accept;
    iifname != "$wifi" accept
    ct state established,related accept
    udp dport { 53, 67 } accept
    tcp dport { 53, $ports } accept
    meta l4proto { icmp, ipv6-icmp } accept
    drop
  }
  chain through {
    type filter hook forward priority -10; policy accept;
    iifname "$wifi" drop
    oifname "$wifi" drop
  }
}
RULES

cat >"$UNITS/free-bible.service" <<UNIT
[Unit]
Description=The Bible, for anyone on this network
After=network.target

[Service]
ExecStart=/usr/local/bin/pib serve 80
Restart=always
RestartSec=3
DynamicUser=yes
AmbientCapabilities=CAP_NET_BIND_SERVICE
CapabilityBoundingSet=CAP_NET_BIND_SERVICE
NoNewPrivileges=yes
ProtectSystem=strict
ProtectHome=yes
PrivateDevices=yes

[Install]
WantedBy=multi-user.target
UNIT

# Gives each phone an address, and answers every name with this computer, so the Bible opens by itself.
cat >"$UNITS/free-bible-net.service" <<UNIT
[Unit]
Description=Addresses and names for the $NAME Wi-Fi
After=NetworkManager.service

[Service]
ExecStartPre=$(command -v nft) -f /etc/free-bible.nft
ExecStart=$(command -v dnsmasq) --keep-in-foreground --conf-file=/dev/null --interface=$wifi --except-interface=lo --bind-dynamic --no-resolv --no-hosts --address=/#/$IP --local=/#/ --dhcp-range=10.42.0.10,10.42.0.250,1h --dhcp-authoritative --dhcp-leasefile=/run/free-bible.leases
ExecStopPost=-$(command -v nft) delete table inet free_bible
Restart=always
RestartSec=3

[Install]
WantedBy=multi-user.target
UNIT

cat >"$OFF" <<'DONE'
#!/bin/sh
# Takes away the FREE BIBLE hotspot and leaves pib installed.
[ "$(id -u)" = 0 ] || { echo "Run it with sudo." >&2; exit 1; }
systemctl disable --now free-bible.service free-bible-net.service >/dev/null 2>&1
nmcli connection delete free-bible >/dev/null 2>&1
rm -f /etc/systemd/system/free-bible.service /etc/systemd/system/free-bible-net.service /etc/free-bible.nft "$0"
systemctl daemon-reload
echo "The hotspot is gone. To get back on your own Wi-Fi: sudo nmtui"
DONE
chmod 755 "$OFF"

systemctl daemon-reload
systemctl enable --now free-bible.service free-bible-net.service >/dev/null 2>&1 || { undo; stop "The Bible's service didn't start, so everything was put back."; }
has rfkill && rfkill unblock wifi || true
nmcli connection add type wifi ifname "$wifi" con-name free-bible ssid "$NAME" autoconnect yes connection.autoconnect-priority 100 \
  802-11-wireless.mode ap 802-11-wireless.band bg 802-11-wireless.channel 6 \
  ipv4.method manual ipv4.addresses "$IP/24" ipv4.never-default yes ipv6.method ignore >/dev/null ||
  { undo; stop "NetworkManager wouldn't make the network, so everything was put back."; }
say "Starting the Wi-Fi network"
nmcli connection up free-bible >/dev/null ||
  { undo; stop "This Wi-Fi couldn't start a network, so everything was put back.
On a new Raspberry Pi, set the Wi-Fi country first: sudo raspi-config"; }

say "
Done. Join the open Wi-Fi called $NAME on any phone, and the Bible opens.
If it doesn't, type  $IP  in the browser.

It starts by itself from now on, so you can unplug this and plug it in anywhere.
To take it away: sudo free-bible-off"
