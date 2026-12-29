#!/bin/bash
# Ehitab Androidi kaamerakeskkonna juurkausta: GSI süsteem + flattened APEX-id + telefoni vendor/odm. Ainult arvutis, ei puuduta telefoni.
set -e
cd "$(dirname "$0")"; R=$PWD/juur; rm -rf $R; mkdir -p $R
IMG=system-vanilla.img; file $IMG | grep -q sparse && { simg2img $IMG system-raw.img; IMG=system-raw.img; }
debugfs -R "rdump / $R" $IMG 2>&1 | grep -v "^debugfs" | head -3
mkdir -p $R/apex A; rm -rf A/*
for a in $R/system/apex/*.apex $R/system/apex/*.capex; do
  [ -f "$a" ] || continue; n=$(basename "$a"); n=${n%.*}; d=A/$n; mkdir -p $d
  (cd $d && unzip -qo "$a")
  if [ -f $d/original_apex ]; then (cd $d && mkdir o && cd o && unzip -qo ../original_apex); P=$d/o/apex_payload.img; else P=$d/apex_payload.img; fi
  m=$(cd $(dirname $P) && unzip -p "$a" apex_manifest.json 2>/dev/null | python3 -c "import json,sys;print(json.load(sys.stdin)['name'])" 2>/dev/null || true)
  [ -n "$m" ] || m=$(strings $(dirname $P)/apex_manifest.pb 2>/dev/null | grep -m1 -E "^com\.android" || echo $n)
  mkdir -p $R/apex/$m; debugfs -R "rdump / $R/apex/$m" $P >/dev/null 2>&1 || echo "APEX viga $n"
done
# apex kaustad on rdump'iga 'lost+found' + sisu; nimetan ümber versioonita nimed
ls $R/apex
rm -rf A
cp -a ../stock-fw/vendor $R/vendor_; rm -rf $R/vendor; mv $R/vendor_ $R/vendor 2>/dev/null || true
rm -rf $R/odm; cp -a ../stock-fw/odm $R/odm
mkdir -p $R/data $R/dev $R/proc $R/sys $R/linkerconfig $R/mnt $R/tmp
du -sh $R
