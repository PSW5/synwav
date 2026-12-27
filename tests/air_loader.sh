#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# air_loader.sh <fm1-base> <build command...>: runs the build with app/loader_air.c (copied to <fm1-base>/synwav) as the update
# loader and puts the ordinary one back. The package it makes is only for its loader (tests/give_pack.py --air).
set -eu
L="$1/bsp/loader"; A="$1/synwav"; shift
grep -q usb_cstart "$L/loader.c" && { [ -f "$L/loader_usb.c" ] && cp "$L/loader_usb.c" "$L/loader.c"; }
cp "$L/loader.c" "$L/loader_usb.c"; cp "$A/loader_air.c" "$L/loader.c"; cp "$A/air_core.h" "$L/air_core.h"
trap 'cp "$L/loader_usb.c" "$L/loader.c"; rm -f "$L/loader_usb.c" "$L/air_core.h"' EXIT
"$@"
