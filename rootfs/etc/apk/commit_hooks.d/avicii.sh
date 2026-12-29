#!/bin/sh
# apk commit hook: pärast iga paketimuudatust taasta OnePlus Nordi Phoshi seansifail (GPU, 90 Hz, OSK, Restart).
[ "$1" = post-commit ] || exit 0
F=/usr/share/wayland-sessions/phosh.desktop
[ -f "$F" ] || exit 0
grep -q '^Exec=/usr/local/bin/phosh-pixman$' "$F" && exit 0
sed -i 's#^Exec=.*#Exec=/usr/local/bin/phosh-pixman#' "$F" && echo "avicii: Phoshi seansifail taastatud"
exit 0
