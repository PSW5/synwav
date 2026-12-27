#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""give_pack.py <package.fwsc> <give_pack.h>: what app/give.c cannot read from the flash of a running FM-1: the package's
boot area and update loader. Build once, run this on the package, build again; --check compares a package with the file."""
import struct
import sys

T = [0] * 256
for i in range(256):
    c = i << 8
    for _ in range(8):
        c = (c << 1 ^ (0x1021 if c & 0x8000 else 0)) & 0xFFFF
    T[i] = c


def crc16(d, c=0):
    for b in d:
        c = (c << 8 & 0xFFFF) ^ T[c >> 8 ^ b]
    return c


def enc(d, k=0xFFFF):
    out = bytearray(d)
    for i in range(len(out)):
        out[i] ^= k & 0xFF
        k = (k << 1 ^ (0x1021 if k & 0x8000 else 0)) & 0xFFFF
    return bytes(out)


def logical(raw):
    """the package without the identity's marker bytes (one after each of the first 20 blocks of 0x2F)"""
    return b"".join(raw[i * 0x30:i * 0x30 + 0x2F] for i in range(20)) + raw[20 * 0x30:]


def parts(raw):
    img = logical(raw)
    h, got = enc(img[:0x40]), {}
    n = struct.unpack_from("<H", h, 8)[0]
    for i in range(n):
        t, _, crc, _, off, size = struct.unpack_from("<HHHHII", enc(img[0x40 + i * 0x50:0x90 + i * 0x50]))
        assert crc16(img[off:off + size]) == crc, "a damaged package"
        got[t] = (off, img[off:off + size])
    assert n == 2 and set(got) == {0, 100}, "give.c makes a package of flash.bin and ota.bin only"
    return got[0][1], got[100][1]


def key_of(area):
    """the chip key the app area's first 32 bytes were ciphered with"""
    for k in range(0x10000):
        b = enc(area[:4], k)
        if b[2:4] and (e := enc(area[:32], k)) and crc16(e[2:]) == struct.unpack_from("<H", e)[0] and e[16:29] == b"app_area_head":
            return k
    raise SystemExit("give_pack: no key fits the app area")


def arr(name, d):
    return f"static const uint8_t {name}[{len(d)}] = {{\n" + "".join(" " + ",".join(map(str, d[i:i + 32])) + ",\n" for i in range(0, len(d), 32)) + "};\n"


def text(raw):
    fl, ota = parts(raw)
    head = fl[:0x4000].rstrip(b"\xff")

    return ("/* made by tests/give_pack.py from a package; not kept in the repository */\n"
            f"#define GP_APP_END 0x{len(fl):X}u\n#define GP_KEY 0x{key_of(fl[0x4000:]):04X}u\n" + arr("GP_HEAD", head) + arr("GP_OTA", ota))


if __name__ == "__main__":
    if sys.argv[1] == "--air":                       # the package whose loader is loader/loader_air.c: that loader alone
        d = parts(open(sys.argv[2], "rb").read())[1]
        open(sys.argv[3], "w").write("/* made by tests/give_pack.py --air; not kept in the repository */\n" + arr("GP_AIR", d))
        print(f"give_pack: the loader for the air, {len(d)} bytes")
        sys.exit()
    check = sys.argv[1] == "--check"
    src, out = sys.argv[1 + check:3 + check]
    t = text(open(src, "rb").read())
    if check:
        if open(out).read() != t:
            raise SystemExit("give_pack: the package's boot area or loader is not the one built in: build again")
        print("give_pack: the firmware carries its own package's boot area and loader")
    else:
        open(out, "w").write(t)
        print(f"give_pack: {out}: {len(t)} characters")
