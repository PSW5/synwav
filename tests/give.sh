#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# give.sh <fm1-base> <new package> <old package>: app/give.c against fm1-base's own update code, every case at once.
# what give.c carries (give_pack.h) is made here from the new package
set -eu
H="$(cd "$(dirname "$0")" && pwd)"; B="$1/bsp"; W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
PY="${PYTHON:-python3}"
"$PY" - "$H" "$2" "$3" "$W" <<'P'
import sys
sys.path.insert(0, sys.argv[1]); sys.dont_write_bytecode = True
import give_pack as g
n, o, w = open(sys.argv[2], "rb").read(), open(sys.argv[3], "rb").read(), sys.argv[4]
open(w + "/give_pack.h", "w").write(g.text(n)); open(w + "/new.img", "wb").write(g.logical(n)); open(w + "/new.bin", "wb").write(g.parts(n)[0]); open(w + "/old.bin", "wb").write(g.parts(o)[0])
P
F="-std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-function -I$B -I$W"; S="-fsanitize=address,undefined"
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"FM-1_6837001200"' "$H/give_target.c" -o "$W/target_old" & A=$!
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"FM-1_6837001900"' "$H/give_target.c" -o "$W/target_new" & A="$A $!"
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"FM-1_016"' -DTARGET_SHORT "$H/give_target.c" -o "$W/target_stock" & A="$A $!"
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"FM-1_8000014"' "$H/give_target.c" -o "$W/target_open" & A="$A $!"
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"FM-1_11000100"' "$H/give_target.c" -o "$W/target_other" & A="$A $!"
cc $F -DOTA_FRAME_MAX=640u -DTARGET_ID='"ota-FM-1_016"' "$H/give_target.c" -o "$W/target_mvave" & A="$A $!"
cc $F -DOTA_FRAME_MAX=4800u -DLDR_FAST_CHUNK=4096u -DFELUCCA_LOADER=1 -DFL_APP_END=0x93000u -DTARGET_ID='"ota-FM-1_6837001900"' "$H/give_target.c" -o "$W/target_loader" & A="$A $!"
cc $F -DOTA_FRAME_MAX=640u -DFELUCCA_LOADER=1 -DFL_APP_END=0x93000u -DTARGET_ID='"ota-FM-1_900"' "$H/give_target.c" -o "$W/target_classic" & A="$A $!"
cc $F ${SAN-$S} "$H/give_test.c" -o "$W/give_test" & A="$A $!"
for p in $A; do wait $p; done
R=0; A=""
for c in old same stock other open mvave damaged nobody cut1 cut2 waiting classic drop; do (r=0; "$W/give_test" "$W/new.bin" "$W/new.img" "$W/old.bin" "$W" $c > "$W/$c.txt" 2>&1 || r=1; exit $r) & A="$A $!"; done
for p in $A; do wait $p || R=1; done
for c in old same stock other open mvave damaged nobody cut1 cut2 waiting classic drop; do cat "$W/$c.txt"; done
exit $R
