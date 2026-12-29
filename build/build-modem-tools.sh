#!/bin/sh
# Builds qrtr-ns, pd-mapper and tqftpserv as static aarch64 binaries on a Debian/Ubuntu PC.
# Needs: gcc-aarch64-linux-gnu libc6-dev-arm64-cross make git, plus arm64 static liblzma and libzstd
# (packages liblzma-dev:arm64 and libzstd-dev:arm64).
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); W=$HERE/work; OUT=$HERE/out; mkdir -p "$W" "$OUT"
X=aarch64-linux-gnu; L=/usr/lib/$X
get() { [ -d "$W/$1" ] || git clone "https://github.com/andersson/$1.git" "$W/$1"; git -C "$W/$1" checkout -q "$2"; }
get qrtr      9dc7a88548c27983e06465d3fbba2ba27d4bc050
get pd-mapper 34ae9570a7ab70850c84ba65bcc6994a73eabc79
get tqftpserv b31de6db4f31d09119293203d39636b827f16321
for p in pd-mapper tqftpserv; do
  git -C "$W/$p" diff --quiet && git -C "$W/$p" apply "$HERE/../patches/$p.patch"
done
cd "$W/qrtr"
make CROSS_COMPILE=$X- LDFLAGS="-static" qrtr-ns; cp qrtr-ns "$OUT/qrtr-ns-custom"
make CROSS_COMPILE=$X- libqrtr.so
rm -f libqrtr.a; $X-ar rcs libqrtr.a out/obj/lib/logging.o out/obj/lib/qrtr.o out/obj/lib/qmi.o
cd "$W/pd-mapper"; make clean >/dev/null 2>&1 || true
make CC=$X-gcc CFLAGS="-Wall -g -O2 -I$W/qrtr/lib" LDFLAGS="-static $W/qrtr/libqrtr.a $L/liblzma.a"
cp pd-mapper "$OUT/pd-mapper-debug"
cd "$W/tqftpserv"
$X-gcc -O2 -Wall -D_GNU_SOURCE -DHAVE_XZ -DHAVE_ZSTD -I"$W/qrtr/lib" translate.c tqftpserv.c xz-decompress.c zstd-decompress.c \
  -static "$W/qrtr/libqrtr.a" $L/liblzma.a $L/libzstd.a -pthread -o "$OUT/tqftpserv-wlan"
ls -la "$OUT"
