#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the FM-1 package (.fwsc) on a Mac. Downloads and compiles only; it never touches an FM-1.
# Needs git, Python 3.11 or later and curl. Usage: bash build.sh [release version, e.g. 0.8]
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
W="${SYNWAV_WORK:-$HOME/synwav-build}"
BASE=f5a9d4f89765a285c2d32b9acdf99bae33dc76ec
V=23.1.8-3
case "$(uname -s)-$(uname -m)" in
  Darwin-arm64) A=macos-arm64 ;;
  Darwin-x86_64) A=macos-x64 ;;
  *) echo "This script is for macOS. Elsewhere, put app/ into fm1-base as synwav/ and use its tools/build.py."; exit 1 ;;
esac
T="pi32v2-llvm-$V-$A"
for t in git python3 curl; do command -v $t >/dev/null || { echo "Missing: $t"; exit 1; }; done
P3=""; for p in python3 python3.14 python3.13 python3.12 python3.11; do command -v $p >/dev/null && $p -c 'import sys; sys.exit(sys.version_info < (3, 11))' && { P3=$p; break; }; done
[ -n "$P3" ] || { echo "Python 3.11 or later is needed. This one is $(python3 --version)."; exit 1; }
[ -d "$W/.git" ] || git clone https://github.com/charlesvestal/fm1-base "$W"
cd "$W"
git checkout -q -f $BASE
git submodule update --init --recursive
if [ ! -x ".tc/$T/bin/clang" ]; then
  mkdir -p .tc; cd .tc
  U="https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-$V"
  curl -fsSLO "$U/$T.tar.xz"; curl -fsSLO "$U/SHA256SUMS"
  python3 - "$T.tar.xz" <<'P'
import hashlib, sys
f = sys.argv[1]
want = [l.split()[0] for l in open("SHA256SUMS") if l.split()[1:] and l.split()[1].lstrip("*") == f]
sys.exit(0 if want == [hashlib.sha256(open(f, "rb").read()).hexdigest()] else "The compiler's SHA-256 does not match. Stopped.")
P
  tar -xJf "$T.tar.xz"; cd "$W"
fi
# fm1-base names only Apple silicon here; this download does not depend on the processor and is still checked by SHA-256
sed -i.bak 's/Darwin-arm64) PLATFORM/Darwin-*) PLATFORM/' tools/setup_toolchain.sh
sh tools/setup_toolchain.sh --only ac79-sdk
[ -x .venv-synwav/bin/python ] || "$P3" -m venv .venv-synwav
.venv-synwav/bin/python -m pip -q install "pillow==12.2.0"
rm -rf synwav && cp -R "$HERE/app" synwav && mkdir -p synwav/docs && cp "$HERE/docs/card.png" synwav/docs/
export FM1B_TOOLCHAIN=open FM1B_OPEN_TC="$W/.tc/$T/bin"
PY="$W/.venv-synwav/bin/python"; REL=""; [ $# -gt 0 ] && REL="--release $1"
# three times: app/air.c carries a loader of its own (app/loader_air.c), and app/give.c the boot area and the update loader of its
# own package; the first two builds make them. The result is not signed (tests/sign_pack.py): it can be given by cable, not over the air
rm -f synwav/build/*.fwsc; bash "$HERE/tests/air_loader.sh" . "$PY" tools/build.py synwav $REL; "$PY" "$HERE/tests/give_pack.py" --air synwav/build/*.fwsc air_pack.tmp
"$PY" tools/build.py synwav $REL; .venv-synwav/bin/python "$HERE/tests/give_pack.py" synwav/build/*.fwsc synwav/give_pack.h
mv air_pack.tmp synwav/air_pack.h; "$PY" tools/build.py synwav $REL; .venv-synwav/bin/python "$HERE/tests/give_pack.py" --check synwav/build/*.fwsc synwav/give_pack.h
mkdir -p "$HERE/dist"; cp synwav/build/*.fwsc "$HERE/dist/"
cd "$HERE/dist"; shasum -a 256 *.fwsc
