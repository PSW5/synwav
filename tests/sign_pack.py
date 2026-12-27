#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""sign_pack.py <key.pem> <package.fwsc> <identity>: the author's Ed25519 signature into the package, where app/air.c looks for it.
--new <key.pem> <sign_key.h> makes a key; --check <sign_key.h> <package.fwsc> <identity> checks one. Needs python3's cryptography.
Signed: "SYNWAV-FW-1\\0", the identity (24 bytes), a length, and the SHA-512 of that much of the flash from 0x4000 on, as stored."""
import hashlib
import os
import re
import struct
import sys

from cryptography.hazmat.primitives import serialization as ser
from cryptography.hazmat.primitives.asymmetric import ed25519

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import give_pack as g  # noqa: E402

SIG, MAGIC, MAX = 0x92E00, 0x47535753, 0xD9000 - 0x97000


def area_of(fl):
    n = SIG - 0x4000
    if fl[SIG + 72:].strip(b"\xff"):
        raise SystemExit("sign_pack: something behind the signature's place")
    k = g.key_of(fl[0x4000:])
    used = sum(any(g.enc(fl[0x4000 + a:0x4020 + a], (k ^ a >> 2) & 0xFFFF) != b"\xff" * 32 for a in range(s, min(s + 0x1000, n), 32)) for s in range(0, n, 0x1000))
    if used > MAX >> 12:
        raise SystemExit(f"sign_pack: the firmware has {used} sectors, over the {MAX >> 12} there is room for on the other FM-1")
    print(f"sign_pack: {used} sectors of {MAX >> 12}")
    rest = fl[0x4000 + n:SIG] + fl[SIG + 72:]
    if rest.strip(b"\xff"):
        raise SystemExit("sign_pack: something behind the app area")
    return n


def message(fl, ident):
    n = area_of(fl)
    return n, b"SYNWAV-FW-1\0" + ident.encode().ljust(24, b"\0") + struct.pack("<I", n) + hashlib.sha512(fl[0x4000:0x4000 + n]).digest()


if __name__ == "__main__":
    if sys.argv[1] == "--new":
        k = ed25519.Ed25519PrivateKey.generate()
        fd = os.open(sys.argv[2], os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600)
        os.write(fd, k.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.PKCS8, ser.NoEncryption())), os.close(fd)
        pk = k.public_key().public_bytes(ser.Encoding.Raw, ser.PublicFormat.Raw)
        open(sys.argv[3], "w").write("/* SPDX-License-Identifier: GPL-3.0-only */\n/* the public half of the key SYNWAV's releases are signed with (tests/sign_pack.py). A fork puts its own here */\n"
                                     "static const uint8_t SG_PK[32] = {" + ", ".join(map(str, pk)) + "};\n")
    elif sys.argv[1] == "--check":
        pk = bytes(map(int, re.search(r"\{(.*)\}", open(sys.argv[2]).read())[1].split(",")))
        fl = g.parts(open(sys.argv[3], "rb").read())[0]
        n, m = message(fl, sys.argv[4])
        assert struct.unpack_from("<II", fl, SIG) == (MAGIC, n), "not signed"
        ed25519.Ed25519PublicKey.from_public_bytes(pk).verify(fl[SIG + 8:SIG + 72], m)
        print(f"sign_pack: signed, {n} bytes")
    else:
        raw = open(sys.argv[2], "rb").read()
        img, (fl, _) = bytearray(g.logical(raw)), g.parts(raw)
        n, m = message(fl, sys.argv[3])
        sig = ser.load_pem_private_key(open(sys.argv[1], "rb").read(), None).sign(m)
        fl = bytearray(fl)
        assert fl[SIG:SIG + 72] == b"\xff" * 72, "the signature's place is not free (or the package is signed already)"
        fl[SIG:SIG + 72] = struct.pack("<II", MAGIC, n) + sig
        h, e = bytearray(g.enc(img[:0x40])), [bytearray(g.enc(img[0x40 + i * 0x50:0x90 + i * 0x50])) for i in (0, 1)]
        x = next(x for x in e if struct.unpack_from("<H", x)[0] == 0)
        off = struct.unpack_from("<I", x, 8)[0]
        struct.pack_into("<H", x, 4, g.crc16(fl)), img.__setitem__(slice(off, off + len(fl)), fl)
        lst = b"".join(g.enc(x) for x in e)
        struct.pack_into("<H", h, 2, g.crc16(lst)), struct.pack_into("<H", h, 0, g.crc16(h[2:]))
        img[:0x40], img[0x40:0xE0] = g.enc(h), lst
        out = b"".join(bytes(img[i * 0x2F:i * 0x2F + 0x2F]) + raw[i * 0x30 + 0x2F:i * 0x30 + 0x30] for i in range(20)) + bytes(img[20 * 0x2F:])
        assert len(out) == len(raw)
        open(sys.argv[2], "wb").write(out)
