#!/bin/sh
# Builds the two camera helpers against the Android chroot made by ehita-juur.sh (./juur). PC with gcc-aarch64-linux-gnu.
set -eu
cd "$(dirname "$0")"; J=${1:-juur}
F="-O2 -nostdlib -fno-stack-protector -fno-builtin -mno-outline-atomics -Wl,--hash-style=both -Wl,-z,max-page-size=4096"
B=$J/apex/com.android.runtime/lib64/bionic/libc.so; K=$J/apex/com.android.vndk.v30/lib64
aarch64-linux-gnu-gcc $F -shared -fPIC -Wl,--no-undefined -o libavicii-props.so props.c "$B"
aarch64-linux-gnu-gcc $F -fPIE -pie -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -Wall -Wno-unused-parameter \
  -Wl,-dynamic-linker,/system/bin/linker64 -Wl,--allow-shlib-undefined -Wl,-z,now -o avicii-foto foto.c \
  "$B" "$K/libhardware.so" "$K/libcamera_metadata.so" "$J/system/lib64/libnativewindow.so" "$K/libz.so"
