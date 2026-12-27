#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Builds the same firmware for a web page (WebAssembly). Needs emscripten, with emcc on the PATH.
# Usage: bash build-web.sh   ->   dist/app.wasm and dist/fw-synwav.js
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
W="${SYNWAV_WEB_WORK:-$HOME/synwav-web-build}"
command -v emcc >/dev/null || { echo "emcc not found"; exit 1; }
[ -d "$W/.git" ] || git clone https://github.com/charlesvestal/fm1-base "$W"
cd "$W"
git checkout -q -f f5a9d4f89765a285c2d32b9acdf99bae33dc76ec
git submodule update --init --recursive
git apply "$HERE/web/fm1-base-web.patch"
rm -rf synwav && cp -R "$HERE/app" synwav
[ -x .venv-web/bin/python ] || python3 -m venv .venv-web
.venv-web/bin/python -m pip -q install "pillow==12.2.0" ziglang
.venv-web/bin/python tools/build.py synwav --web
mkdir -p "$HERE/dist"; cp synwav/build/emu/app.wasm "$HERE/dist/"
python3 - "$HERE/dist" <<'P'
import base64, sys
d = sys.argv[1]
b = base64.b64encode(open(d + "/app.wasm", "rb").read()).decode()
open(d + "/fw-synwav.js", "w").write('window.FW=window.FW||{};window.FW.synwav="' + b + '";\n')
P
