/* SPDX-License-Identifier: GPL-3.0-only */
/* This firmware to another FM-1 over the air (docs/GIVE.md). Both must run SYNWAV 0.20 or later, both be in the same group, and
 * someone must press PLAY on each. The one that takes asks for one flash sector at a time (of those that are not blank), 9 pieces of 456 bytes, and asks
 * again for what did not come; it keeps the sectors in flash its game does not use, and what it runs is not touched until all of it is
 * there and the author's signature on it is right. Then loader_air.c, which this firmware carries, puts it in place.
 * Main loop only, but for ar_rx (the main loop's network poll). Datagrams, little-endian:
 *   0 "SWF1"  4 kind  5 0  6 n  8 from  12 to (0 all)  16 the rest */
#include "air_core.h"
#define AR_PORT 20812u
#define AR_MAGIC 0x31465753u
#define AR_PIECE 456u
#define AR_ALL 0x1FFu
enum { AK_OFFER = 1, AK_WANT, AK_GO, AK_GET, AK_DATA, AK_HAVE, AK_BYE };
static struct {
    uint32_t me, you, area, hear, sent, due;     /* due: when a sector not whole yet is asked for again */
    uint32_t sec, got, todo;                     /* the sector on its way, its pieces here, its pieces to send */
    uint32_t again;                              /* pieces sent once more */
    uint8_t has, map[AIR_MAP_N];                 /* the sectors there is something in */
    char id[24];
    uint8_t sig[AIR_SIG_N], buf[4104];
} wx;
static int (*ar_send)(const uint8_t *p, uint32_t n);
static uint32_t ar_code(void) { uint32_t x = wx.me ^ wx.you; x = (x ^ x >> 15) * 0x2C1B3C6Du, x = (x ^ x >> 12) * 0x297A2D39u; return (x ^ x >> 15) % 9000u + 1000u; }     /* the same on both screens */

#if GV_ON && !defined GV_NO_AIR             /* (tests/give_test.c: the cable alone) */
#include "sign.c"
#include "sign_key.h"                            /* SG_PK, the author's public key */
#ifndef AR_ERASE
#include "air_pack.h"                            /* GP_AIR, the loader (tests/give_pack.py --air) */
#define AR_ERASE(o) st_erase(o)
#define AR_PROG(o, p, n) st_prog((o), (p), (n))
#endif
static struct sg_hash ar_h;
static struct air_man ar_man;
static uint32_t ar_at;
static void ar_msg(uint32_t kind, uint32_t to, uint32_t v, const uint8_t *b, uint32_t n)
{
    static uint8_t p[16 + AR_PIECE];
    gv_w32(p, AR_MAGIC), p[4] = (uint8_t)kind, p[5] = 0, gv_w16(p + 6, v), gv_w32(p + 8, wx.me), gv_w32(p + 12, to);
    memcpy(p + 16, b, n);
    (void)ar_send(p, 16u + n);
}
static void ar_fail(uint32_t e) { if (wx.you) ar_msg(AK_BYE, wx.you, 0, p_none, 0); gv.err = (uint8_t)e, gv_go(GV_FAIL, 0); }
static void ar_hash(void) { sg_init(&ar_h), ar_at = 0; }
static void ar_blank_at(uint32_t off, uint8_t *b) { uint32_t i; memset(b, 0xFF, 256u); for (i = 0; i < 256u; i += 32u) gv_enc(b + i, 32u, (GP_KEY ^ (off + i) >> 2) & 0xFFFFu); }
/* the wx.area bytes from AIR_APP through the hash, 4 KiB a call, then its signature: 1 right, 0 more, -1 not. Its own as it runs, the map
 * made on the way (own); or the one that came: its sectors at AIR_LO, the others blank */
static int ar_look(int own)
{
    static uint8_t b[256], e[256], m[104], h[64], used;
    uint32_t i, n;
    for (i = 0; i < 16u && ar_at < wx.area; i++, ar_at += n) {
        n = wx.area - ar_at > 256u ? 256u : wx.area - ar_at;
        const uint32_t s = ar_at >> 12;
        if (own) {
            if (GV_READ(AIR_APP + ar_at, b, 256u)) return -1;
            if (!(ar_at & 0xFFFu)) used = 0;
            ar_blank_at(ar_at, e);
            if (n < 256u || memcmp(b, e, 256u)) used = 1;
            if (used) wx.map[s >> 3] |= (uint8_t)(1u << (s & 7u));
        }
        else if (!air_has(wx.map, s)) ar_blank_at(ar_at, b);
        else if (GV_READ(AIR_LO + (air_slot(wx.map, s) << 12) + (ar_at & 0xFFFu), b, 256u)) return -1;
        sg_add(&ar_h, b, n);
    }
    if (ar_at < wx.area) return 0;
    sg_end(&ar_h, h);
    memcpy(m, "SYNWAV-FW-1", 12), memcpy(m + 12, wx.id, 24), gv_w32(m + 36, wx.area), memcpy(m + 40, h, 64);
    return gv_r32(wx.sig) == AIR_SIG_MAGIC && gv_r32(wx.sig + 4) == wx.area && !sg_check(wx.sig + 8, m, 104, SG_PK) ? 1 : -1;
}
static void ar_rx(const uint8_t *p, uint32_t n)
{
    uint32_t from, k, v;
    if (n < 16u || n > 16u + AR_PIECE || gv_r32(p) != AR_MAGIC || gv.st < AG_OFFER) return;
    from = gv_r32(p + 8), k = p[4], v = gv_r16(p + 6);
    if (from == wx.me || !from) return;
    if (gv_r32(p + 12) != (k == AK_OFFER ? 0u : wx.me)) return;
    if (gv.st == AT_LOOK && k == AK_OFFER && n == 16u + 28u + AIR_SIG_N + AIR_MAP_N) {
        const uint32_t area = gv_r32(p + 40);
        if (p[39] || !air_fits(p + 44 + AIR_SIG_N, area)) return;
        wx.you = from, wx.area = area, memcpy(wx.id, p + 16, 24), memcpy(wx.sig, p + 44, AIR_SIG_N), memcpy(wx.map, p + 44 + AIR_SIG_N, AIR_MAP_N);
        memset(gv.id, 0, sizeof gv.id), memcpy(gv.id, wx.id, 24), gv_go(AT_OK, 0), gv.same = gv_all(FELUCCA_ID), wx.hear = plat_ms();
        return;
    }
    if (gv.st == AG_OFFER && k == AK_WANT && n == 40u && !p[39]) {
        wx.you = from, memset(gv.id, 0, sizeof gv.id), memcpy(gv.id, p + 16, 24), gv_go(AG_ASK, 0), gv.same = gv_all(FELUCCA_ID), wx.hear = plat_ms();
        return;
    }
    if (from != wx.you) return;
    wx.hear = plat_ms();
    if (k == AK_BYE) { wx.you = 0, ar_fail(GE_AWAY); return; }
    if (gv.st == AT_WAIT && k == AK_GO) { gv.pct = 0, wx.sec = wx.got = 0, wx.due = plat_ms(), gv_go(AT_TAKE, 0); return; }
    if (gv.st == AG_SEND && k == AK_GET && n == 20u && v <= AR_ALL && gv_r16(p + 16) << 12 < wx.area && air_has(wx.map, gv_r16(p + 16))) {
        if (wx.sec != gv_r16(p + 16) || !wx.has) wx.sec = gv_r16(p + 16), wx.todo = 0, wx.got = 0;
        wx.todo |= v, gv.pct = p[18] > 100u ? 100u : p[18];
        return;
    }
    if (gv.st == AG_SEND && k == AK_HAVE) { gv.pct = 100, wx.you = 0, gv_go(GV_DONE, 0); return; }
    if (gv.st == AT_TAKE && k == AK_DATA && n == 16u + AR_PIECE && v >> 4 == wx.sec && (v & 15u) < 9u && !(wx.got >> (v & 15u) & 1u)) {
        memcpy(wx.buf + (v & 15u) * AR_PIECE, p + 16, AR_PIECE), wx.got |= 1u << (v & 15u), wx.due = plat_ms() + 50u;
    }
}
static void ar_say(uint32_t kind, uint32_t every)  /* the same thing again now and then: any of them may be lost */
{
    static uint8_t b[28 + AIR_SIG_N + AIR_MAP_N];
    if (plat_ms() - wx.sent < every) return;
    wx.sent = plat_ms(), memset(b, 0, sizeof b), memcpy(b, FELUCCA_ID, sizeof FELUCCA_ID);
    if (kind == AK_OFFER) gv_w32(b + 24, wx.area), memcpy(b + 28, wx.sig, AIR_SIG_N), memcpy(b + 28 + AIR_SIG_N, wx.map, AIR_MAP_N), ar_msg(kind, 0, 0, b, sizeof b);
    else ar_msg(kind, wx.you, 0, b, kind == AK_WANT ? 24u : 0u);
}
static int ar_blank(void)                        /* the place for it: 1 free or ours, 0 something of another firmware's */
{
    static uint8_t b[256];
    uint32_t a, i;
    if (GV_READ(AIR_MAN, b, 4u)) return 0;
    if (gv_r32(b) == AIR_MAN_MAGIC || gv_r32(b) == ~AIR_MAN_MAGIC) return 1;
    for (a = AIR_LO; a < AIR_MAN + 0x1000u; a += 256u) { if (GV_READ(a, b, 256u)) return 0; for (i = 0; i < 256u; i++) if (b[i] != 0xFFu) return 0; }
    return 1;
}
static int ar_put(uint32_t off, const uint8_t *b)
{
    uint32_t i;
    if (AR_ERASE(off)) return -1;
    for (i = 0; i < 4096u; i += 256u) if (AR_PROG(off + i, b + i, 256u)) return -1;
    return 0;
}
/* the loader into its place as chip/ota.c's ota_stage does, then its record, and it starts. Returns only if that failed */
static int ar_start(void)
{
    static uint8_t b[256], parm[112];
    const uint32_t len = ota_rd32(GP_AIR + 8);
    uint32_t i, k, n, crc = 0;
    if (len + 32u != sizeof GP_AIR || len > OTA_AREA_LEN - 0x200u) return -1;
    for (i = 0; i < OTA_AREA_LEN; i += 0x1000u) if (ota_erase(OTA_AREA + i)) return -1;
    for (i = 0; i < len; i += n) {
        n = len - i > 256u ? 256u : len - i;
        for (k = 0; k < n; k++) b[k] = GP_AIR[32u + i + k];                    /* (the driver takes it from RAM only) */
        if (ota_prog(OTA_AREA + 32u + i, b, n)) return -1;
    }
    for (i = 0; i < len; i += n) { n = len - i > 256u ? 256u : len - i; if (ota_fread(OTA_AREA + 32u + i, b, n)) return -1; crc = ota_crc16(b, n, crc); }
    if (crc != ota_rd16(GP_AIR + 2) || ota_stage_head(len)) return -1;
    ota_record(parm, sizeof parm);
    if (ota_prog(OTA_RES, parm, sizeof parm) || ota_fread(OTA_RES, b, sizeof parm) || !ota_memeq(b, parm, sizeof parm)) return -1;
    ota_commit(parm);
    return -1;
}
static void ar_step(void)
{
    const uint32_t now = plat_ms();
    uint32_t i;
    int r;
    switch (gv.st) {
    case AG_READ:                                /* its own copy: whole, then signed */
        for (i = 0, r = 0; i < 8u && !r && gi.at < GP_APP_END; i++) r = gv_look();
        gv.pct = (uint8_t)(gi.at * 100u / GP_APP_END);
        if (r < 0) ar_fail(GE_COPY);
        else if (r) { wx.area = AIR_LEN, memset(wx.id, 0, sizeof wx.id), memcpy(wx.id, FELUCCA_ID, sizeof FELUCCA_ID), ar_hash(); memset(wx.map, 0, sizeof wx.map); if (GV_READ(AIR_SIG, wx.sig, AIR_SIG_N)) ar_fail(GE_NOSIGN); else gv_go(AG_SIGN, 0); }
        break;
    case AG_SIGN:
        if ((r = ar_look(1)) < 0 || (r && !air_fits(wx.map, wx.area))) ar_fail(GE_NOSIGN); else if (r) gv_go(AG_OFFER, 0);
        break;
    case AG_OFFER: ar_say(AK_OFFER, 250u); break;
    case AG_ASK: if (now - wx.hear > 3000u) wx.you = 0, gv_go(AG_OFFER, 0); break;               /* (it went back) */
    case AG_SEND:
        if (now - wx.hear > 15000u) { ar_fail(GE_AWAY); break; }
        if (!wx.has) { if (wx.todo) wx.has = 1; else { ar_say(AK_GO, 200u); break; } }
        if (wx.todo && now - wx.sent >= 6u) {
            static uint8_t b[AR_PIECE];
            for (i = 0; !(wx.todo >> i & 1u); i++) { }
            memset(b, 0xFF, sizeof b);
            if (GV_READ(AIR_APP + (wx.sec << 12) + i * AR_PIECE, b, i == 8u ? 4096u - 8u * AR_PIECE : AR_PIECE)) { ar_fail(GE_COPY); break; }
            wx.again += wx.got >> i & 1u, wx.got |= 1u << i;
            wx.sent = now, wx.todo &= ~(1u << i), ar_msg(AK_DATA, wx.you, wx.sec << 4 | i, b, AR_PIECE);
        }
        break;
    case AT_OK: case AT_ROOM: break;
    case AT_WAIT:
        if (now - wx.hear > 60000u && gv_past(60000u)) ar_fail(GE_AWAY); else ar_say(AK_WANT, 300u);
        break;
    case AT_TAKE:
        if (now - wx.hear > 15000u) { ar_fail(GE_AWAY); break; }
        if (wx.got == AR_ALL) {
            for (i = wx.area - (wx.sec << 12); i < 4096u; i++) wx.buf[i] = 0xFF;           /* (past its end: not signed, not kept) */
            if (ar_put(AIR_LO + (air_slot(wx.map, wx.sec) << 12), wx.buf)) { ar_fail(GE_FLASH); break; }
            do wx.sec++; while (wx.sec << 12 < wx.area && !air_has(wx.map, wx.sec));
            wx.got = 0, wx.due = plat_ms(), gv.pct = (uint8_t)(air_slot(wx.map, wx.sec) * 100u / air_slot(wx.map, AIR_MAP_N * 8u));
            if (wx.sec << 12 >= wx.area) { ar_hash(), gv_go(AT_CHECK, 0); break; }
        }
        if ((int32_t)(plat_ms() - wx.due) >= 0) {
            uint8_t b[4] = {(uint8_t)wx.sec, 0, gv.pct, 0};
            uint32_t n = 0;
            for (i = 0; i < 9u; i++) n += !(wx.got >> i & 1u);
            ar_msg(AK_GET, wx.you, AR_ALL & ~wx.got, b, 4), wx.due = plat_ms() + 60u + 8u * n;
        }
        break;
    case AT_CHECK:                               /* what is in the flash now, read back from there */
        if ((r = ar_look(0)) < 0) { ar_fail(GE_SIGN); break; }
        if (!r) break;
        memset(&ar_man, 0, sizeof ar_man), ar_man.magic = AIR_MAN_MAGIC, ar_man.area = wx.area, memcpy(ar_man.sig, wx.sig, AIR_SIG_N), memcpy(ar_man.map, wx.map, AIR_MAP_N);
        for (i = 0; i < air_slot(wx.map, AIR_MAP_N * 8u); i++) { if (GV_READ(AIR_LO + (i << 12), wx.buf, 4096u)) { ar_fail(GE_FLASH); return; } ar_man.crc[i] = ~gv_c32(wx.buf, 4096u, 0xFFFFFFFFu); }
        ar_man.sum = ~gv_c32((const uint8_t *)&ar_man, sizeof ar_man - 4u, 0xFFFFFFFFu);
        memset(wx.buf, 0xFF, 4096u), memcpy(wx.buf, &ar_man, sizeof ar_man);
        if (ar_put(AIR_MAN, wx.buf)) { ar_fail(GE_FLASH); break; }
        wx.has = 0, gv_go(AT_PUT, 0);
        break;
    case AT_PUT:                                 /* the other one is told a few times, then this one restarts */
        if (wx.has < 5u) { if (now - wx.sent >= 60u) wx.sent = now, wx.has++, ar_msg(AK_HAVE, wx.you, 0, p_none, 0); break; }
        if (gv_past(900u)) { wx.you = 0; if (ar_start()) ota_unstage(), ar_fail(GE_FLASH); }
        break;
    default: break;
    }
}
static void ar_open(uint32_t give)
{
    memset(&wx, 0, sizeof wx), memset(&gi, 0, sizeof gi), gv.pct = 0;
    wx.me = (plat_dev_id() * 2654435761u ^ plat_ticks24() << 8 ^ plat_ms()) | 1u;
    gv_go(give ? AG_READ : AT_LOOK, 0);
}
static void ar_yes(void)
{
    wx.sent = plat_ms() - 1000u, wx.hear = plat_ms();
    if (gv.st == AG_ASK) wx.has = 0, wx.todo = 0, gv.pct = 0, gv_go(AG_SEND, 0);
    else if (gv.st == AT_OK && !ar_blank()) gv_go(AT_ROOM, 0);
    else if (gv.st == AT_OK || gv.st == AT_ROOM) { memset(wx.buf, 0xFF, 4096u), gv_w32(wx.buf, ~AIR_MAN_MAGIC); if (ar_put(AIR_MAN, wx.buf)) ar_fail(GE_FLASH); else gv_go(AT_WAIT, 0); }       /* (the place is ours from now on, and nothing whole in it) */
}
static void ar_close(void) { if (gv.st >= AG_OFFER && wx.you) ar_msg(AK_BYE, wx.you, 0, p_none, 0); }
#else
static void ar_rx(const uint8_t *p, uint32_t n) { (void)p, (void)n; }
static void ar_step(void) { }
static void ar_yes(void) { }
static void ar_open(uint32_t give) { (void)give, gv.err = GE_PAGE, gv_go(GV_FAIL, 0); }
static void ar_close(void) { }
#endif
