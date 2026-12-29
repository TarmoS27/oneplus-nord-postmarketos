#!/bin/sh
# Builds the patched hexagonrpcd (sensor file server). Run on the phone, or cross-compile with CC=...
set -eu
HERE=$(cd "$(dirname "$0")" && pwd); W=$HERE/work; OUT=$HERE/out; mkdir -p "$W" "$OUT"
[ -d "$W/hexagonrpc" ] || git clone https://github.com/linux-msm/hexagonrpc "$W/hexagonrpc"
cd "$W/hexagonrpc"; git checkout -q 3702396f3ef64a9e56af3aabc4d926f7007dd7ea
git diff --quiet && git apply "$HERE/../patches/hexagonrpc.patch"
D=hexagonrpcd; L=libhexagonrpc
${CC:-cc} -O2 -Wall -Wno-unused-parameter -D_GNU_SOURCE -Iinclude -Ihexagonrpcd -o "$OUT/hexagonrpcd-avicii" \
  $D/apps_mem.c $D/apps_std.c $D/interface/adsp_default_listener.c $D/interface/adsp_listener.c $D/interface/apps_mem.c \
  $D/interface/apps_std.c $D/hexagonfs.c $D/hexagonfs_mapped.c $D/hexagonfs_plat_subtype_name.c $D/hexagonfs_virt_dir.c \
  $D/iobuffer.c $D/listener.c $D/localctl.c $D/rpcd.c $D/rpcd_builder.c \
  $L/error.c $L/handle.c $L/hexagonrpc.c $L/interface/remotectl.c $L/session.c
ls -la "$OUT/hexagonrpcd-avicii"
