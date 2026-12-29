#!/bin/sh
# Installs the avicii services and settings into an EXISTING postmarketOS (Phosh, OpenRC) on a OnePlus Nord.
#   sh install.sh --user NAME            only shows what would be done
#   sudo sh install.sh --user NAME --apply   does it
# Never writes partitions. Every file that gets replaced is first copied to /var/lib/avicii-backup/<date>/.
# ROOT=/some/dir installs into a directory instead (for testing; skips groups and services).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=${ROOT:-}; U=; GO=0
while [ $# -gt 0 ]; do case "$1" in
  --user) [ $# -ge 2 ] || { echo "--user needs a name"; exit 2; }; U=$2; shift 2;;
  --apply) GO=1; shift;;
  *) echo "usage: install.sh --user NAME [--apply]"; exit 2;;
esac; done
case "$U" in ''|root|*[!a-z0-9_-]*) echo "Give your phone user: --user NAME"; exit 2;; esac
if [ -z "$ROOT" ]; then
  id "$U" >/dev/null 2>&1 || { echo "No such user: $U"; exit 1; }
  [ -d /home/"$U" ] || { echo "/home/$U is missing"; exit 1; }
  case "$(uname -r)" in 4.19.*) ;; *) echo "This is not the 4.19 kernel of this port ($(uname -r)). Stopping."; exit 1;; esac
  [ $GO = 0 ] || [ "$(id -u)" = 0 ] || { echo "--apply needs root"; exit 1; }
fi
B=$ROOT/var/lib/avicii-backup/$(date +%Y%m%d-%H%M%S)
MISSING=
for f in avicii-bt libavicii-faccess.so libavicii-glfinish.so libavicii-fastrpc-tolk.so hexagonrpcd-avicii pd-mapper-debug qrtr-ns-custom tqftpserv-wlan; do
  [ -s "$HERE/build/out/$f" ] || MISSING="$MISSING $f"
done
if [ -n "$MISSING" ]; then
  echo "Not built yet (see docs/INSTALL.md):$MISSING"
  [ $GO = 0 ] || { echo "Nothing was changed."; exit 1; }
fi
if [ -z "$ROOT" ]; then for c in python3 qrtr-lookup rmtfs amixer pactl gdbus dbus-monitor bluetoothctl iptables-legacy ip6tables-legacy; do
  command -v $c >/dev/null 2>&1 || [ -x /usr/sbin/$c ] || { echo "Missing program: $c"; [ $GO = 0 ] || { echo "Nothing was changed."; exit 1; }; }
done; fi

save() { # keep a copy of the file that is about to change
  [ -e "$ROOT$1" ] || return 0
  mkdir -p "$B$(dirname "$1")"; [ -e "$B$1" ] || cp -p "$ROOT$1" "$B$1"
}
put() { # put SOURCE TARGET MODE
  echo "  $2"; [ $GO = 1 ] || return 0
  save "$2"; mkdir -p "$ROOT$(dirname "$2")"
  sed "s/@USER@/$U/g" "$1" > "$ROOT$2.new"; chmod "$3" "$ROOT$2.new"; mv "$ROOT$2.new" "$ROOT$2"
}
bin() { # binaries are copied unchanged
  echo "  $2"; [ $GO = 1 ] || return 0
  save "$2"; mkdir -p "$ROOT$(dirname "$2")"; cp "$HERE/build/out/$1" "$ROOT$2.new"; chmod "$3" "$ROOT$2.new"; mv "$ROOT$2.new" "$ROOT$2"
}
run() { printf "  $ %s\n" "$*"; [ $GO = 1 ] && [ -z "$ROOT" ] || return 0; "$@"; }

echo "== files"
cd "$HERE/rootfs"
for f in $(find . -type f | sed 's/^\.//' | sort); do
  case "$f" in /etc/init.d/*|/usr/local/bin/*|/usr/local/sbin/*|/etc/apk/commit_hooks.d/*|*.py) m=755;; *) m=644;; esac
  put "$HERE/rootfs$f" "$f" $m
done
bin avicii-bt /usr/local/lib/avicii-bt/avicii-bt 755
for f in libavicii-faccess.so libavicii-glfinish.so libavicii-fastrpc-tolk.so; do bin $f /usr/local/lib/$f 755; done
bin hexagonrpcd-avicii /usr/local/sbin/hexagonrpcd-avicii 755
for f in pd-mapper-debug qrtr-ns-custom tqftpserv-wlan; do bin $f /usr/local/bin/$f 755; done
put "$HERE/rootfs-user/.config/pulse/default.pa" "/home/$U/.config/pulse/default.pa" 644
run chown "$U:$U" "/home/$U/.config" "/home/$U/.config/pulse" "/home/$U/.config/pulse/default.pa"

echo "== session file"
S=/usr/share/wayland-sessions/phosh.desktop
echo "  $S -> /usr/local/bin/phosh-pixman"
if [ $GO = 1 ] && [ -f "$ROOT$S" ]; then save $S; sed -i 's#^Exec=.*#Exec=/usr/local/bin/phosh-pixman#' "$ROOT$S"; fi

echo "== groups (kernel 4.19 only lets group 3003 use the network)"
if [ $GO = 1 ] && [ -z "$ROOT" ]; then save /etc/group; save /etc/passwd; fi
if [ -n "$ROOT" ] || ! grep -q '^[^:]*:[^:]*:3003:' /etc/group; then run addgroup -g 3003 aid_inet; fi
for g in aid_inet video feedbackd; do run addgroup "$U" $g; done
for u in chrony geoclue; do if [ -n "$ROOT" ] || id $u >/dev/null 2>&1; then run addgroup $u aid_inet; fi; done
# chronyd drops its extra groups, so 3003 has to be its primary group
run sed -i 's/^\(chrony:[^:]*:[0-9]*:\)[0-9]*:/\13003:/' /etc/passwd

echo "== services"
for s in avicii-qrtr avicii-pd-mapper avicii-rmtfs avicii-tqftp avicii-modem; do run rc-update add $s boot; done
for s in avicii-modem-online avicii-wifi avicii-heli avicii-bt avicii-puude avicii-riist avicii-andurid iio-sensor-proxy avicii-gps avicii-aku avicii-tulemyyr; do run rc-update add $s default; done
if [ -n "$ROOT" ] || [ -e /etc/runlevels/default/nftables ]; then run rc-update del nftables default; fi

if [ $GO = 1 ]; then echo "DONE. Backup of replaced files: $B"; echo "Check docs/FIRMWARE.md before you reboot."
else echo "Nothing was changed. Add --apply to do it."; fi
