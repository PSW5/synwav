/* SPDX-License-Identifier: GPL-3.0-only */
/* This FM-1's own firmware put on another FM-1 over a USB cable. This one is the USB host and does what the install page
 * does on a computer (docs/GIVE.md): it says who it asks for, sends the upgrade command and answers the other's reads of
 * the package. The other one needs nothing new: any FM-1 firmware that takes an M-UPGRADE package will do.
 *
 * The package is put together as it is read, nothing of it is kept in RAM:
 *   0x00000  the package's header and its two entries          made here (gv_head)
 *   0x00400  flash.bin [0, 0x4000): the boot area              GP_HEAD, from the build (never written by the loader)
 *   0x04400  flash.bin [0x4000, GP_APP_END): the app area      this FM-1's flash, as stored
 *   then     ota.bin: the update loader                        GP_OTA, from the build
 * The app area is checked against its own CRC before anything is offered: a damaged copy is not passed on.
 *
 * Main loop only. gv_step does a few ms of work a call. GP_* come from give_pack.h (tests/give_pack.py makes it from a
 * first build's package); a build without that file, and the page, can open the screen but not send. */
#ifdef __has_include
#if __has_include("give_pack.h") && !defined PLAT_WEB && (!defined PLAT_HOST || defined GV_READ)
#include "give_pack.h"
#define GV_ON 1
#endif
#endif
#ifndef GV_ON
#define GV_ON 0
#endif
enum { GV_OFF, GV_MENU, GV_CHECK, GV_LOOK, GV_ASK, GV_OK, GV_ONE, GV_WAIT, GV_TWO, GV_BACK, GV_DONE, GV_FAIL,
       AG_READ, AG_SIGN, AG_OFFER, AG_ASK, AG_SEND, AT_LOOK, AT_OK, AT_ROOM, AT_WAIT, AT_TAKE, AT_CHECK, AT_PUT };          /* over the air (air.c): AG_ gives, AT_ takes */
enum { GE_NONE, GE_COPY, GE_NOTHING, GE_NOANSWER, GE_OTHER, GE_OPEN, GE_STOPPED, GE_CUT, GE_LOADER, GE_RETURN, GE_MISMATCH, GE_PAGE, GE_NOSIGN, GE_AWAY, GE_FLASH, GE_SIGN };
enum { GW_CABLE, GW_GIVE, GW_TAKE, GW_N };      /* the page's three ways */
static struct {
    uint8_t st, err, pct, resume, same, tries, full, way;
    uint32_t t, till, link;
    char id[28];                                 /* what the other one says it is */
} gv;
static uint32_t gv_len(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }
static int gv_is(const char *p) { uint32_t i; for (i = 0; p[i]; i++) if (gv.id[i] != p[i]) return 0; return 1; }
static int gv_loader(void) { return gv_is("ota-"); }
static int gv_busy(void) { return (gv.st >= GV_ONE && gv.st <= GV_BACK) || gv.st == AT_PUT; }        /* the other one is being written: no way out by hand */
static void gv_go(uint32_t st, uint32_t ms) { gv.st = (uint8_t)st, gv.same = 0, gv.t = plat_ms(), gv.till = gv.t + ms, gv.tries = 0; }
static int gv_past(uint32_t ms) { return (int32_t)(plat_ms() - gv.t) > (int32_t)ms; }        /* (gv.t may be newer than a time read before it) */
static void gv_fail(uint32_t e) { gv.err = (uint8_t)e, gv_go(GV_FAIL, 0), plat_usb_host_raw(0), plat_usb_host(0); }
static void ar_close(void);
static void ar_open(uint32_t give);
static void ar_step(void);
static void ar_yes(void);
static const uint8_t p_none[1] = {0};
static void gv_close(void) { ar_close(), gv.st = GV_OFF, plat_usb_host_raw(0), plat_usb_host(0); }
static void gv_open(void) { const uint8_t w = gv.way; memset(&gv, 0, sizeof gv), gv.way = w, gv_go(GV_MENU, 0); }

#if GV_ON
#ifndef GV_READ
#define GV_READ(off, dst, n) st_read((off), (dst), (n))                       /* (unity.c: the flash as stored, not the decrypted window) */
#endif
#define GV_FL 0x400u                             /* flash.bin in the package */
#define GV_OTA ((GV_FL + GP_APP_END + 0xFFu) & ~0xFFu)
#define GV_LEN (GV_OTA + (uint32_t)sizeof GP_OTA)
#define GV_SEC (GP_APP_END >> 12)
#define GV_TABLE 0xD0000000u                     /* the fast install's table of flash.bin's sectors */
#define GV_STAGED 0xE0000000u                    /* read when the loader is in place, */
#define GV_WRITTEN 0xF0000000u                   /* and when the firmware is */
static struct { uint8_t hd[0xE0], tbl[GV_SEC * 6u], b[256]; uint32_t at, k, crc, area; uint16_t acrc, want, key; } gi;      /* the package */
static struct { uint8_t on, src, end; uint8_t sm[32]; uint32_t n, i, addr, len, acc, nb, sum, wait; uint8_t f[256]; uint32_t f_at, f_n; } gx;       /* the message going out */
static struct { uint8_t b[72]; uint32_t n; uint8_t in; } gin;                   /* the one coming in */

static uint32_t gv_c16(const uint8_t *p, uint32_t n, uint32_t c)
{
    uint32_t i;
    while (n--) for (c ^= (uint32_t)*p++ << 8, i = 0; i < 8u; i++) c = (c << 1 ^ (c & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu;
    return c;
}
static uint32_t gv_c32(const uint8_t *p, uint32_t n, uint32_t c)
{
    uint32_t i;
    while (n--) for (c ^= *p++, i = 0; i < 8u; i++) c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u);
    return c;
}
static uint32_t gv_enc(uint8_t *p, uint32_t n, uint32_t k) { while (n--) *p++ ^= (uint8_t)k, k = (k << 1 ^ (k & 0x8000u ? 0x1021u : 0u)) & 0xFFFFu; return k; }
static void gv_w16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static void gv_w32(uint8_t *p, uint32_t v) { gv_w16(p, v), gv_w16(p + 2, v >> 16); }
static uint32_t gv_r16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t gv_r32(const uint8_t *p) { return gv_r16(p) | gv_r16(p + 2) << 16; }

/* ---- the package */
static int gv_read(uint32_t at, uint8_t *d, uint32_t n)
{
    while (n) {
        uint32_t k, a;
        if (at < GV_FL) { k = GV_FL - at, k = k > n ? n : k; for (a = 0; a < k; a++) d[a] = at + a < sizeof gi.hd ? gi.hd[at + a] : 0xFFu; }
        else if (at < GV_FL + 0x4000u) { k = GV_FL + 0x4000u - at, k = k > n ? n : k; for (a = 0; a < k; a++) d[a] = at - GV_FL + a < sizeof GP_HEAD ? GP_HEAD[at - GV_FL + a] : 0xFFu; }
        else if (at < GV_FL + GP_APP_END) { k = GV_FL + GP_APP_END - at, k = k > n ? n : k; if (GV_READ(at - GV_FL, d, k)) return -1; }
        else { k = n; for (a = 0; a < k; a++) d[a] = at + a - GV_OTA < sizeof GP_OTA ? GP_OTA[at + a - GV_OTA] : 0xFFu; }
        at += k, d += k, n -= k;
    }
    return 0;
}
static void gv_entry(uint32_t i, uint32_t type, uint32_t crc, uint32_t off, uint32_t len, const char *name)
{
    uint8_t *e = gi.hd + 0x40u + i * 0x50u;
    gv_w16(e, type), gv_w16(e + 2, i), gv_w16(e + 4, crc), gv_w32(e + 8, off), gv_w32(e + 12, len), gv_w32(e + 16, (len + 31u) & ~31u);
    for (i = 0; name[i]; i++) e[0x40u + i] = (uint8_t)name[i];
    gv_enc(e, 0x50u, 0xFFFFu);
}
static void gv_head(void)                        /* as fm1pkg_make.py writes it */
{
    uint8_t *h = gi.hd;
    memset(h, 0, sizeof gi.hd);
    gv_entry(0, 0, gi.crc, GV_FL, GP_APP_END, "flash.bin"), gv_entry(1, 100, gv_c16(GP_OTA, sizeof GP_OTA, 0), GV_OTA, sizeof GP_OTA, "ota.bin");
    gv_w32(h + 4, GV_LEN), gv_w16(h + 8, 2), gv_w16(h + 10, 4), gv_w16(h + 12, 0x200), memcpy(h + 16, "AC791N", 6);
    gv_w16(h + 2, gv_c16(h + 0x40, 0xA0u, 0)), gv_w16(h, gv_c16(h + 2, 0x3Eu, 0)), gv_enc(h, 0x40u, 0xFFFFu);
}
/* flash.bin once through, 256 bytes a call: its CRC, its sectors' table, and the app area against the CRC its first 32 bytes
 * give (they and all behind them are stored ciphered, by blocks of 32). 1 done, 0 more, -1 no good */
static int gv_look(void)
{
    const uint32_t at = gi.at, s = at >> 12;
    uint8_t *t = gi.tbl + s * 6u;
    uint32_t i, j;
    if (gv_read(GV_FL + at, gi.b, 256u)) return -1;
    gi.crc = gv_c16(gi.b, 256u, gi.crc);
    if (!(at & 0xFFFu)) gi.k = 0xFFFFFFFFu, gv_w16(t, 0);
    gv_w16(t, gv_c16(gi.b, 256u, gv_r16(t))), gi.k = gv_c32(gi.b, 256u, gi.k);
    if ((at & 0xFFFu) == 0xF00u) gv_w32(t + 2, ~gi.k);
    if (at >= 0x4000u) {
        const uint32_t o = at - 0x4000u;
        for (i = 0; i < 256u; i += 32u) gv_enc(gi.b + i, 32u, (GP_KEY ^ (o + i) >> 2) & 0xFFFFu);
        if (!o) {
            gi.area = gv_r32(gi.b + 8), gi.want = (uint16_t)gv_r16(gi.b + 2);
            if (gv_c16(gi.b + 2, 30u, 0) != gv_r16(gi.b) || gi.area < 0x120u || gi.area > GP_APP_END - 0x4000u) return -1;
        }
        i = o ? 0u : 32u, j = o + 256u > gi.area ? gi.area > o ? gi.area - o : 0u : 256u;
        if (j > i) gi.acrc = (uint16_t)gv_c16(gi.b + i, j - i, gi.acrc);
    }
    if ((gi.at += 256u) < GP_APP_END) return 0;
    if (gi.acrc != gi.want) return -1;
    gv_head();
    return 1;
}

/* ---- messages: F0, the bytes 00 59 cmd len24 body ~sum in sevens, F7; made as they go out, three to a USB-MIDI packet */
enum { GX_SMALL, GX_PKG, GX_TABLE };
static void gx_start(uint32_t src, uint32_t addr, uint32_t len) { gx.src = (uint8_t)src, gx.addr = addr, gx.len = len, gx.i = gx.acc = gx.nb = gx.sum = gx.f_n = 0, gx.end = 0, gx.on = 1, gx.wait = plat_ms(); }
static void gv_msg(uint32_t cmd, const uint8_t *b, uint32_t n)
{
    uint32_t i;
    gx.sm[0] = 0, gx.sm[1] = 0x59, gx.sm[2] = (uint8_t)cmd, gx.sm[3] = (uint8_t)n, gx.sm[4] = gx.sm[5] = 0;
    for (i = 0; i < n; i++) gx.sm[6u + i] = b[i];
    gx.n = 6u + n, gx_start(GX_SMALL, 0, 0);
}
static void gv_answer(uint32_t src, uint32_t fl, uint32_t addr, uint32_t at, uint32_t len)      /* cmd 0x30: what was asked for, and its len bytes from at */
{
    uint8_t *s = gx.sm;
    s[0] = 0, s[1] = 0x59, s[2] = 0x30, gv_w16(s + 3, len + 8u), s[5] = 0, s[6] = (uint8_t)fl, gv_w32(s + 7, addr), gv_w16(s + 11, len), s[13] = 0;
    gx.n = 14, gx_start(src, at, len);
}
static uint32_t gx_byte(void)                    /* the next one before it is packed; i runs over the small part, the data, the sum */
{
    uint32_t v;
    if (gx.i < gx.n) v = gx.sm[gx.i];
    else if (gx.i < gx.n + gx.len) {
        const uint32_t o = gx.i - gx.n;
        if (gx.src == GX_TABLE) v = gi.tbl[gx.addr + o];
        else {
            if (!gx.f_n || o - gx.f_at >= gx.f_n) {
                gx.f_at = o, gx.f_n = gx.len - o > sizeof gx.f ? sizeof gx.f : gx.len - o;
                if (gv_read(gx.addr + o, gx.f, gx.f_n)) memset(gx.f, 0, gx.f_n);              /* (the other one's check refuses it) */
            }
            v = gx.f[o - gx.f_at];
        }
    } else v = ~gx.sum & 0xFFu;
    if (gx.i >= 6u) gx.sum += v;
    gx.i++;
    return v;
}
static int gx_seven(void)                        /* the next one on the wire, -1 after the last */
{
    uint32_t v;
    if (!gx.end) { gx.end = 1; return 0xF0; }
    if (gx.end == 3u) return -1;
    if (gx.nb < 7u && gx.i < gx.n + gx.len + 1u) gx.acc |= gx_byte() << gx.nb, gx.nb += 8u;
    if (!gx.nb) { gx.end = 3; return 0xF7; }
    v = gx.acc & 0x7Fu, gx.acc >>= 7, gx.nb = gx.nb > 7u ? gx.nb - 7u : 0u;
    return (int)v;
}
static void gx_step(void)
{
    uint32_t room;
    if (!gx.on || (int32_t)(plat_ms() - gx.wait) < 0) return;
    for (room = plat_midi_out_room(TO_USB); room && gx.on; room--) {
        uint32_t p = 0, n = 0;
        int c;
        while (n < 3u && (c = gx_seven()) >= 0) p |= (uint32_t)c << (8u + 8u * n), n++;
        if (gx.end == 3u) gx.on = 0;
        if (n) plat_midi_send(p | (gx.on ? 4u : 4u + n), TO_USB);
    }
}
static void gv_upgrade(void) { plat_midi_send(0x2422F004u, TO_USB), plat_midi_send(0xF77F3507u, TO_USB); }       /* F0 22 24 35 7F F7 */
static uint32_t gin_step(uint8_t *d)              /* a whole message in, unpacked and its sum right: its length; else 0 */
{
    static const uint8_t LEN[16] = {0, 0, 0, 0, 3, 1, 2, 3};
    uint32_t p, i, n, acc, nb, s;
    while (plat_usb_host_rx(&p)) for (i = 0; i < LEN[p & 15u]; i++) {
        const uint8_t c = (uint8_t)(p >> (8u + 8u * i));
        if (c == 0xF0u) { gin.in = 1, gin.n = 0; continue; }
        if (!gin.in) continue;
        if (c < 0x80u) { if (gin.n < sizeof gin.b) gin.b[gin.n++] = c; else gin.in = 0; continue; }
        gin.in = 0;
        if (c != 0xF7u) continue;
        for (n = acc = nb = s = i = 0; i < gin.n; i++) { acc |= (uint32_t)gin.b[i] << nb, nb += 7u; if (nb >= 8u) d[n++] = (uint8_t)acc, acc >>= 8, nb -= 8u; }
        if (n < 7u || d[0] || d[1] != 0x59u || gv_r16(d + 3) + 7u != n || d[5]) return 0;
        for (i = 6; i < n; i++) s += d[i];
        return (s & 0xFFu) == 0xFFu ? n : 0u;
    }
    return 0;
}

/* ---- who is there */
static int gv_all(const char *p) { return gv_len(gv.id) == gv_len(p) && gv_is(p); }
static uint32_t gv_who(void)                     /* what stands in the way, or nothing */
{
    if (gv_is("FM1_OFFICIAL_OPEN") || gv_is("FM1_COMMUNITY_") || (gv_is("FM-1_80000") && gv_len(gv.id) == 12u)) return GE_OPEN;            /* (M-VAVE's Open firmware takes a package only once it was told its SHA-256) */
    if (gv_is("ota-FM1C_") || (gv_is("ota-FM-1_0") && gv_len(gv.id) == 12u)) return GE_OPEN;                           /* (it waits for M-VAVE's own) */
    return gv_is("FM-1_") || gv_is("ota-FM-1_") ? GE_NONE : GE_OTHER;
}
static void gv_ask(void) { static const uint8_t ONE[1] = {1}; gv_msg(0x11, ONE, gv.full); }
static int gv_named(const uint8_t *d, uint32_t n)       /* its answer: 1 all of its name is known now */
{
    char t[28] = "";
    uint32_t i;
    if (d[2] != 0x11u || n != 34u) return 0;
    for (i = 0; i < 24u && d[6u + i]; i++) t[i] = d[6u + i] >= 32u && d[6u + i] < 127u ? (char)d[6u + i] : '?';
    t[i] = 0;
    if (gv.full && !gv_is("ota-") && gv_len(t) < gv_len(gv.id)) return 0;
    memcpy(gv.id, t, sizeof gv.id);
    if (gv.full || gv_loader() || !gv_is("FM-1_") || gv_len(gv.id) != 8u) return 1;
    gv.full = 1, gv.tries = 0, gv.t = plat_ms() - 10000u;          /* a name and three digits: there may be more to it, asked for once more */
    return 0;
}
/* asks once a second. 1 its name is known, 0 not yet, -1 nothing but silence */
static int gv_asking(const uint8_t *d, uint32_t n, uint32_t most)
{
    if (n && gv_named(d, n)) return 1;
    if (!gv_past(1000u)) return 0;
    if (gv.full && gv.tries >= 2u) return 1;                                   /* (the short one is all it says: M-VAVE's) */
    if (gv.tries >= most) return -1;
    gv.tries++, gv.t = plat_ms(), gv_ask();
    return 0;
}

/* ---- the reads. 1: it says it has all of it */
static int gv_serve(const uint8_t *d, uint32_t n, uint32_t last)
{
    uint32_t a, l, k;
    if (n == 11u && d[2] == 0x32u && gv.st == GV_TWO) {                        /* how far it compared: sectors, of so many */
        gv.t = plat_ms(), l = gv_r16(d + 8), k = l ? gv_r16(d + 6) * 100u / l : 0u;
        if (k > gv.pct && k <= 100u) gv.pct = (uint8_t)k;
        return 0;
    }
    if (n != 15u || d[2] != 0x30u) return 0;
    a = gv_r32(d + 7), l = gv_r16(d + 11), gv.t = plat_ms(), gv.tries = 1;
    if (a == GV_STAGED || a == GV_WRITTEN) {
        static const uint8_t OK[8] = "success";
        gv_answer(GX_SMALL, d[6], a, 0, 0);
        gv_w16(gx.sm + 3, 16u), gv_w16(gx.sm + 11, 8u), memcpy(gx.sm + 14, OK, 8), gx.n = 22;
        return a == last;
    }
    if (a >= GV_TABLE && a < GV_STAGED) {
        a -= GV_TABLE + GV_FL;
        if ((a & 0xFFFu) || (a >> 12) * 6u + l > sizeof gi.tbl) return 0;      /* (not in it: no answer, it gives up by itself) */
        gv_answer(GX_TABLE, d[6], gv_r32(d + 7), (a >> 12) * 6u, l);
        return 0;
    }
    if (d[13] || !l || l > 4096u || a > GV_LEN || l > GV_LEN - a) return 0;
    gv_answer(GX_PKG, d[6], a, a, l);
    if (gv.st == GV_ONE) gx.wait = plat_ms() + 10u, gv.pct = (uint8_t)(a >= GV_OTA ? (a - GV_OTA) * 10u / (uint32_t)sizeof GP_OTA : 0u);          /* (10 ms before each answer, as the install page) */
    else if (l < 4096u) gx.wait = plat_ms() + 2u;
    return 0;
}
static void gv_pass(void)
{
    uint8_t d[64];
    uint32_t n = 0;
    const uint32_t now = plat_ms();
    const int up = plat_usb_host_state() == USBH_CONNECTED && (gv.st < GV_ASK || plat_midi_out_link() == gv.link);
    int r;
    if (gv.st >= GV_LOOK && gv.st < GV_DONE) {
        n = gin_step(d);
        if (!up && gv.st != GV_LOOK && gv.st != GV_WAIT && gv.st != GV_BACK) {              /* the cable out, or it started again */
            gx.on = 0;
            if (gv.st == GV_ONE) { gv_fail(GE_CUT); return; }
            if (gv.st == GV_TWO) gv.resume = 1;                                /* (it stays in its loader until it has all of it: plugged in again it goes on) */
            gv_go(GV_LOOK, 180000u);
        }
        gx_step();
    }
    switch (gv.st) {
    case GV_CHECK:
        r = gv_look();
        gv.pct = (uint8_t)(gi.at * 100u / GP_APP_END);
        if (r < 0) gv_fail(GE_COPY);
        else if (r) plat_usb_host(1), plat_usb_host_raw(1), gv_go(GV_LOOK, 180000u);
        break;
    case GV_LOOK:
        if (plat_usb_host_state() == USBH_CONNECTED) gv.link = plat_midi_out_link(), gin.in = 0, gx.on = 0, gv.full = 0, gv.id[0] = 0, gv_go(GV_ASK, 0), gv.t = now - 700u;
        else if (plat_usb_host_msg() == USBH_MSG_NOMIDI) gv.same = 1;              /* (there is something, without MIDI: said, and looked for on) */
        else if ((int32_t)(now - gv.till) > 0) gv_fail(gv.resume ? GE_CUT : GE_NOTHING);
        break;
    case GV_ASK:
        if ((r = gv_asking(d, n, 6)) < 0) gv_fail(GE_NOANSWER);
        else if (r) {
            if ((n = gv_who()) != 0) { gv_fail(n); break; }
            if (gv.resume && gv_all(FELUCCA_ID)) gv_go(GV_DONE, 0);                       /* (it was done after all) */
            else if (gv.resume && gv_loader()) gv_go(GV_TWO, 0), gv.tries = 0, gv.err = 0;
            else gv.resume = 0, gv_go(GV_OK, 0), gv.same = gv_all(FELUCCA_ID);
        }
        break;
    case GV_ONE:                                 /* what it runs now takes the loader */
        if (gv_serve(d, n, GV_STAGED)) gv_go(GV_WAIT, 40000u);
        else if (gv_past(gv.tries ? 8000u : 12000u)) gv_fail(GE_STOPPED);
        break;
    case GV_WAIT:                                /* it starts again, in its loader */
    case GV_BACK:                                /* it starts again, as we are */
        if (gx.on) break;                        /* (the last answer goes out first) */
        if ((int32_t)(now - gv.till) > 0) { gv_fail(gv.st == GV_WAIT ? GE_LOADER : gv.id[0] && !gv_loader() ? GE_MISMATCH : GE_RETURN); break; }
        if (plat_usb_host_state() != USBH_CONNECTED) { gv.resume = 0; break; }
        if (gv.link != plat_midi_out_link()) gv.link = plat_midi_out_link(), gin.in = 0, gv.id[0] = 0, gv.full = 0, gv.tries = 0, gv.t = now - 700u, gv.resume = 0;
        else if (gv.st == GV_WAIT && gv_asking(d, n, 60) == 1 && gv_loader()) gv_go(GV_TWO, 0);
        else if (gv.st == GV_BACK && gv_asking(d, n, 60) == 1 && !gv_loader()) {
            if (gv_all(FELUCCA_ID)) gv_go(GV_DONE, 0);
            else gv.full = 0, gv.tries = 0, gv.t = now;                        /* (a first start can be slow to say all of its name) */
        }
        break;
    case GV_TWO:                                 /* its loader takes the rest. err: 0 the word for the fast way not said, 1 said, 2 on its way */
        if (gv.err == 0u) { static const uint8_t FAST[3] = {1, 0, 16}; if (!gx.on) gv_msg(0x31, FAST, 3), gv.err = 1, gv.t = now; }
        else if (gv.err == 1u) { if ((n == 10u && d[2] == 0x31u) || gv_past(600u)) gv.err = 2, gv.t = now, gv_upgrade(); }
        else if (gv_serve(d, n, GV_WRITTEN)) gv.pct = 100, gv.err = 0, gv_go(GV_BACK, 60000u);
        else if (!gv.tries && gv_past(6000u)) { if (++gv.full > 4u) gv_fail(GE_STOPPED); else gv.err = 0; }          /* (it did not hear: once more) */
        else if (gv.tries && gv_past(17000u)) { if (++gv.full > 4u) gv_fail(GE_CUT); else gv.err = 0, gv.tries = 0; }     /* (it gave up on a read, three times 5 s: from where it was) */
        break;
    default: break;
    }
    if (gv.st >= GV_LOOK && gv.st < GV_DONE) gx_step();
}
static void gv_step(void) { const uint32_t t = plat_ms(); if (gv.st > GV_FAIL) { ar_step(); return; } if (gv.st < GV_CHECK || gv.st >= GV_DONE) return; do gv_pass(); while (gv.st >= GV_CHECK && gv.st < GV_DONE && plat_ms() - t < 6u); }
static void gv_yes(void)
{
    if (gv.st > GV_FAIL) ar_yes();
    else if (gv.st == GV_MENU && gv.way) ar_open(gv.way == GW_GIVE);
    else if (gv.st == GV_MENU) memset(&gi, 0, sizeof gi), gx.on = 0, gv.resume = 0, gv_go(GV_CHECK, 0);
    else if (gv.st == GV_OK && gv_loader()) gv.pct = 0, gv.err = 0, gv.full = 0, gv_go(GV_TWO, 0);
    else if (gv.st == GV_OK) gv.pct = 0, gv.err = 0, gv_go(GV_ONE, 0), gv_upgrade();
    else if (gv.st == GV_DONE || gv.st == GV_FAIL) gv_open();
}
#else
static void gv_step(void) { }
static void gv_yes(void) { if (gv.st == GV_MENU && gv.way) ar_open(gv.way == GW_GIVE); else if (gv.st == GV_MENU) gv_fail(GE_PAGE); else if (gv.st == GV_FAIL) gv_open(); }
#endif
#include "air.c"
