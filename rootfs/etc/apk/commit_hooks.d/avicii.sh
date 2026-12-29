#!/bin/sh
# apk commit hook: after every package change, restore the OnePlus Nord's Phosh session file (GPU, 90 Hz, OSK, Restart).
[ "$1" = post-commit ] || exit 0
F=/usr/share/wayland-sessions/phosh.desktop
[ -f "$F" ] || exit 0
grep -q '^Exec=/usr/local/bin/phosh-pixman$' "$F" && exit 0
sed -i 's#^Exec=.*#Exec=/usr/local/bin/phosh-pixman#' "$F" && echo "avicii: Phosh session file restored"
exit 0
