#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""air_real.py <ldr> <airloader.bin> <flash from AIR_KEEP> <new package> <old package>: the compiled loader itself in fm1-emu's
machine (ldr: a small program that starts it as the SPL does), whole, cut off at many places and gone on with, and with what waits damaged."""
import os
import random
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import give_pack as g  # noqa: E402

ldr, img = os.path.abspath(sys.argv[1]), sys.argv[2]
S, N, O = open(sys.argv[3], "rb").read(), *(g.parts(open(p, "rb").read())[0] for p in sys.argv[4:6])
W = tempfile.TemporaryDirectory()


def run(n, d, cut=0, ms=40000):
    a, b = f"{W.name}/{n}.a", f"{W.name}/{n}.b"
    open(a, "wb").write(d)
    e = dict(os.environ, **({"FM1_FLASH_CUT": str(cut)} if cut else {}))
    r = subprocess.run([ldr, img, a, b, f"{W.name}/{n}.ppm", str(ms)], capture_output=True, text=True, env=e)
    return r.stdout.strip(), open(b, "rb").read()


def good(f, app):
    return f[0x4000:0x93000] == app[0x4000:] and f[:0x4000] == S[:0x4000] and f[0x93000:0x97000] == S[0x93000:0x97000] and f[0xDA000:0xE0000] == S[0xDA000:0xE0000] and f[0xE5000:] == S[0xE5000:]


def done(f):
    return f[0xE4F00:0xE4F50] == b"\xff" * 80


ok = True
STUCK = 420                                      # ms: the screen is set up, the count is made, no sector is written yet


def want(c, t):
    global ok
    ok &= bool(c)
    print("ok  " if c else "FAIL", t)


r, f = run("whole", S)
want("reset" in r and good(f, N) and done(f), f"installs the new one: {r}")
rnd = random.Random(3)


def cuts(i):
    f, c, k = S, [1, 2, 9, 18][i] if i < 4 else rnd.randrange(1, 1000), 0
    while True:
        r, f = run(f"c{i}", f, c)
        if "cut" not in r:
            return "reset" in r and good(f, N) and done(f), k
        k, c = k + 1, rnd.randrange(1, 800) if k < 1 else 0


with ThreadPoolExecutor(6) as e:
    z = list(e.map(cuts, range(24)))
want(all(x for x, _ in z), f"the power cut {sum(k for _, k in z)} times in 24 installs: each one finished right")
d = bytearray(S)
d[0x97000 + 0x5432] ^= 8
r, f = run("spoilt", bytes(d))
want("reset" in r and good(f, O) and done(f), f"what waits is spoilt: the old one goes on ({r})")
d[0x30000] ^= 8
r, f = run("both", bytes(d), ms=15000)
want("time is up" in r and f[0x4000:0x93000] == bytes(d[0x4000:0x93000]) and not done(f), f"the old one is broken too: it stays the update loader ({r})")
# hangs: the FM-1 is stopped after its screen is up and before a sector is written, as often as the watchdog would start it again
f, seen = S, []
for i in range(6):
    r, f = run("hang", f, ms=STUCK if i < 3 else 40000)
    seen.append(r.split(" at")[0])
    if "reset" in r:
        break
want(len(seen) == 4 and good(f, O) and done(f), f"stuck three times: the fourth start gives the old one back ({', '.join(seen)})")
f = bytearray(S)
f[0x30000] ^= 8
broken = bytes(f[0x4000:0x93000])
for i in range(6):
    r, f = run("hang2", bytes(f), ms=STUCK if i < 3 else 9000)
want("time is up" in r and bytes(f[0x4000:0x93000]) == broken, "stuck, and the old one is broken: it waits for the cable, and stays so")
print("all right" if ok else "FAILED")
sys.exit(not ok)
