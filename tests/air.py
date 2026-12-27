#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""air.py <fm1-base> <signed new package> <old package> <air_pack.h>: app/air.c and app/air_core.h, every case. See air_test.c.
AIR_KEEP=FILE: only the first case, and the taker's flash as it is when its loader is started, into FILE."""
import os
import random
import socket
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

H = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, H)
sys.dont_write_bytecode = True
import give_pack as g  # noqa: E402

base, new, old, air = sys.argv[1:5]
W = tempfile.TemporaryDirectory()
w = W.name
raw = open(new, "rb").read()
N, O = g.parts(raw)[0], g.parts(open(old, "rb").read())[0]
open(w + "/give_pack.h", "w").write(g.text(raw))
open(w + "/air_pack.h", "w").write(open(air).read())
ident = "".join(chr((raw[i * 0x30 + 0x2F] - i - 1) & 255) for i in range(20) if raw[i * 0x30 + 0x2F] != 0x7D)
F = ["cc", "-std=gnu11", "-O1", "-g", "-Wall", "-Wextra", "-Wno-unused-function", "-Wno-unused-variable", "-fsanitize=address,undefined",
     "-I" + base + "/bsp", "-I" + w, "-DFL_APP_END=0x93000u", H + "/air_test.c", "-o"]
B = [subprocess.Popen(F + [w + "/new", f'-DAIR_ID="{ident}"']), subprocess.Popen(F + [w + "/old", '-DAIR_ID="FM-1_6837001200"']), subprocess.Popen(F + [w + "/load", "-DAIR_LOADER"])]
assert not any(p.wait() for p in B)


def flash(name, fl, mine):
    d = bytearray(b"\xff" * 0x100000)
    d[:0x93000] = fl
    for i in range(0x93000, 0x100000):
        if not 0x97000 <= i < 0xE5000 or 0xDA000 <= i < 0xE0000:
            d[i] = i * 31 >> 3 & 255
    if mine:
        d[0x97000:0xD8000] = random.Random(4).randbytes(0x41000)
    open(f"{w}/{name}", "wb").write(d)
    return bytes(d)


def pair(case, loss=0, same=False, dirty=False, spoil=None):
    out = [case]
    a, b = f"{case}.a", f"{case}.b"
    A = flash(a, N, False)
    if spoil:
        d = bytearray(A)
        d[spoil] ^= 4
        open(f"{w}/{a}", "wb").write(d)
    T = flash(b, N if same else O, dirty)
    s = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
    for x in s:
        x.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 18)
    P = [subprocess.Popen([w + "/" + e, m, f"{w}/{f}", str(k.fileno()), str(loss), case], pass_fds=[k.fileno()], stdout=subprocess.PIPE, text=True)
         for e, m, f, k in (("new", "give", a, s[0]), ("new" if same else "old", "take", b, s[1]))]
    for x in s:
        x.close()
    R = [p.communicate()[0] for p in P]
    return out + R, [p.returncode for p in P], T, open(f"{w}/{b}", "rb").read(), b


def want(o, ok, what):
    o.append(f"  {'ok  ' if ok else 'FAIL'} {what}")
    return ok


def load(name, cut=0):
    return subprocess.run([w + "/load", "load", f"{w}/{name}", "-", str(cut)], capture_output=True, text=True)


def right(f, t):
    return f[0x4000:0x93000] == N[0x4000:] and f[:0x4000] == t[:0x4000] and f[0x93000:0x97000] == t[0x93000:0x97000] and f[0xDA000:0xE0000] == t[0xDA000:0xE0000] and f[0xE5000:] == t[0xE5000:] and f[0xE4F00:0xE4F50] == b"\xff" * 80


def whole(case, **k):
    o, rc, t, f, n = pair(case, **k)
    ok = want(o, rc == [0, 10], f"given, taken, and the loader starts {rc}")
    ok &= want(o, f[:0x97000] == t[:0x97000] and f[0xDA000:0xE0000] == t[0xDA000:0xE0000], "what it ran and its settings untouched until then")
    r = load(n)
    ok &= want(o, r.returncode == 0 and right(open(f"{w}/{n}", "rb").read(), t), "installed: the app area is the giver's, all else as it was" + r.stdout)
    if case != "plain":
        return o, ok
    # the power cut at any of the loader's erases and writes, more than once
    total = 0
    rnd = random.Random(1)
    cuts = [1, 2, 3, 17, 18, 19] + [rnd.randrange(1, 1100) for _ in range(54)]

    def one(i):
        p = f"cut{i}"
        open(f"{w}/{p}", "wb").write(f)
        c, tries = cuts[i], 0
        while (r := load(p, c)).returncode == 77:
            tries += 1
            c = rnd.randrange(1, 900) if tries < 3 else 0
        return r.returncode == 0 and right(open(f"{w}/{p}", "rb").read(), t), tries
    with ThreadPoolExecutor(6) as e:
        z = list(e.map(one, range(len(cuts))))
    total = sum(x[1] for x in z)
    ok &= want(o, all(x[0] for x in z) and total > 60, f"the power cut {total} times in {len(cuts)} installs: each one finished right")
    # what waits is spoilt before the loader runs: the old one goes on
    for at, what in ((0x97000 + 0x1234, "a bit of it"), (0xD9010, "its list")):
        d = bytearray(f)
        d[at] ^= 1
        open(f"{w}/bad", "wb").write(d)
        r = load("bad")
        x = open(f"{w}/bad", "rb").read()
        ok &= want(o, r.returncode == 20 and x[:0x93000] == t[:0x93000] and x[0xE4F00:0xE4F50] == b"\xff" * 80, f"{what} spoilt in the flash: refused, the old firmware goes on")
    d = bytearray(f)
    d[0x97000 + 0x1234] ^= 1
    d[0x20000] ^= 1
    open(f"{w}/bad2", "wb").write(d)
    ok &= want(o, load("bad2").returncode == 21, "and if the old one is broken as well: it waits for a cable")
    return o, ok


def no(case, codes, what, **k):
    o, rc, t, f, _ = pair(case, **k)
    ok = want(o, rc == codes, f"{what} {rc}")
    return o, ok & want(o, f[:0x97000] == t[:0x97000] and f[0xDA000:] == t[0xDA000:], "nothing it runs or keeps was touched")


J = [lambda: whole("plain"), lambda: whole("lossy", loss=25), lambda: whole("same", same=True), lambda: whole("data", dirty=True),
     lambda: no("changed", [40 + 13, 40 + 15], "a byte changed on the way: not genuine, and the giver is told"), lambda: no("gone", [31, 40 + 13], "the giver goes away: said, 15 s later"),
     lambda: no("left", [40 + 13, 32], "the taker goes back: the giver says so"), lambda: no("refused", [30, 40 + 13], "PLAY not pressed on the giver: nothing sent"),
     lambda: no("damaged", None, "", spoil=0x23456), lambda: no("unsigned", None, "", spoil=0x92E20)]
# (a damaged or unsigned giver never offers: its taker looks on until the test stops it)


def alone(case, spoil, code, what):
    A = bytearray(flash(case, N, False))
    A[spoil] ^= 4
    open(f"{w}/{case}", "wb").write(A)
    s = socket.socketpair(socket.AF_UNIX, socket.SOCK_DGRAM)
    p = subprocess.run([w + "/new", "give", f"{w}/{case}", str(s[0].fileno()), "0", case], pass_fds=[s[0].fileno()], capture_output=True, text=True)
    s[1].setblocking(False)
    try:
        heard = s[1].recv(600)
    except BlockingIOError:
        heard = b""
    o = [case, p.stdout]
    return o, want(o, p.returncode == code and not heard, what)


J[8:] = [lambda: alone("damaged", 0x23456, 41, "its own copy is damaged: never offered"), lambda: alone("unsigned", 0x92E20, 40 + 12, "its signature is not right: never offered")]
if os.environ.get("AIR_KEEP"):
    _, rc, _, f, _ = pair("keep")
    open(os.environ["AIR_KEEP"], "wb").write(f)
    print("kept" if rc == [0, 10] else "FAILED")
    sys.exit(rc != [0, 10])
with ThreadPoolExecutor(5) as e:
    R = list(e.map(lambda f: f(), J))
for o, _ in R:
    print("\n".join(x.rstrip() for x in o if x))
print("all right" if all(k for _, k in R) else "FAILED")
sys.exit(not all(k for _, k in R))
