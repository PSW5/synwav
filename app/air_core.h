/* SPDX-License-Identifier: GPL-3.0-only */
/* A firmware that came over the air, waiting in this FM-1's own flash (docs/GIVE.md), and the loader's half of installing it.
 *   0x97000  its app area as an FM-1 stores it, the sectors in air_man.map one behind the other    AIR_LO ..
 *   0xD9000  AIR_MAN: struct air_man, written last by app/air.c, once the signature is right
 * The app area is the slot's whole length, most of it blank: a sector that is not in the map is 0xFF ciphered as any other, and is
 * made here, not sent. The signature is over all of it. Behind the signature, at AIR_SIG, the flash is erased.
 * air_install needs felucca-bsp's loader/ldr_core.c before it. */
#ifndef AIR_CORE_H
#define AIR_CORE_H
#include <stdint.h>
#define AIR_LO 0x97000u
#define AIR_MAN 0xD9000u                         /* (SYNWAV's own settings start at 0xDA000: app.h APP_STORE_MAP) */
#define AIR_MAX (AIR_MAN - AIR_LO)
#define AIR_SECS (AIR_MAX >> 12)
#define AIR_APP 0x4000u
#define AIR_SIG 0x92E00u                         /* in the app area's last sector: "SWSG", its length, the signature */
#define AIR_SIG_N 72u
#define AIR_LEN (AIR_SIG - AIR_APP)              /* what is signed and sent: all of the slot before it (the app area and the small directory behind it) */
#define AIR_SIG_MAGIC 0x47535753u
#define AIR_MAN_MAGIC 0x314E4D41u                /* "AMN1" */
#define AIR_MAP_N 20u
struct air_man { uint32_t magic, area; uint8_t sig[AIR_SIG_N], map[AIR_MAP_N]; uint32_t crc[AIR_SECS], sum; };      /* crc: CRC-32 of each kept sector; sum: of all before it */
static int air_has(const uint8_t *map, uint32_t s) { return map[s >> 3] >> (s & 7u) & 1; }
static uint32_t air_slot(const uint8_t *map, uint32_t s) { uint32_t n = 0; while (s--) n += (uint32_t)air_has(map, s); return n; }       /* where sector s is kept */
static int air_fits(const uint8_t *map, uint32_t area)      /* the map and the length: ones there is a place for */
{
    uint32_t s;
    if (area != AIR_LEN || !air_has(map, 0) || !air_has(map, (area - 1u) >> 12)) return 0;
    for (s = (area + 0xFFFu) >> 12; s < AIR_MAP_N * 8u; s++) if (air_has(map, s)) return 0;
    return air_slot(map, AIR_MAP_N * 8u) <= AIR_SECS;
}
#ifdef LDR_APP_LO
static struct air_man air_m;
static int air_same(uint32_t n, uint8_t *b) { return !ldr_fread(AIR_LO + (n << 12), b, 0x1000u) && ldr_crc32(b, 0x1000u) == air_m.crc[n]; }
/* what waits: whole, and for this chip's key. Nothing is written here */
static int air_ready(void)
{
    uint32_t s, n, key;
    if (ldr_fread(AIR_MAN, &air_m, sizeof air_m) || air_m.magic != AIR_MAN_MAGIC || air_m.sum != ldr_crc32((const uint8_t *)&air_m, sizeof air_m - 4u)) return -1;
    if (!air_fits(air_m.map, air_m.area) || ota_rd32(air_m.sig) != AIR_SIG_MAGIC || ota_rd32(air_m.sig + 4) != air_m.area) return -1;
    for (s = 0, n = air_slot(air_m.map, AIR_MAP_N * 8u); s < n; s++) { if (!air_same(s, ldr_sec)) return -2; ldr_progress(s, 4u * LDR_NSEC); }
    if (ldr_chip_key(&key) || ldr_fread(AIR_LO, ldr_sec, 32)) return -3;
    ldr_sfc(ldr_sec, 32, 0, key);
    return ota_crc16(ldr_sec + 2, 30, 0) == ota_rd16(ldr_sec) && ota_rd32(ldr_sec + 8) <= air_m.area ? 0 : -3;
}
/* the app that is installed: whole by its own CRC? */
static int air_app_whole(void)
{
    uint32_t key, area, want, at, n, crc = 0;
    if (ldr_chip_key(&key) || ldr_fread(LDR_APP_LO, ldr_cur, 32)) return 0;
    ldr_sfc(ldr_cur, 32, 0, key), area = ota_rd32(ldr_cur + 8), want = ota_rd16(ldr_cur + 2);
    if (ota_crc16(ldr_cur + 2, 30, 0) != ota_rd16(ldr_cur) || area < 0x120u || area > LDR_APP_HI - LDR_APP_LO) return 0;
    for (at = 0; at < area; at += n) {
        n = area - at > 0x1000u ? 0x1000u : area - at;
        if (ldr_fread(LDR_APP_LO + at, ldr_cur, (n + 31u) & ~31u)) return 0;
        ldr_sfc(ldr_cur, (n + 31u) & ~31u, at, key);
        crc = at ? ota_crc16(ldr_cur, n, crc) : ota_crc16(ldr_cur + 32, n - 32u, 0);
        ldr_progress(0, 1);
    }
    return crc == want;
}
/* Starts are counted, a byte each behind the update's record: 0xF0 begun, 0x00 it wrote a sector. What hangs or crashes at the same
 * place every time (the watchdog starts it again) must not keep the FM-1 from its old app, or from the cable, for good */
#define AIR_TRY (OTA_RES + 0x80u)
#define AIR_TRY_N 64u
static uint32_t air_try_at;
static void air_mark(uint8_t v) { static uint8_t b[1]; b[0] = v; if (air_try_at < AIR_TRY_N) (void)ldr_prog(AIR_TRY + air_try_at, b, 1); }
static uint32_t air_tries(void)                  /* how many starts in a row wrote nothing; this one is not counted yet */
{
    static uint8_t b[AIR_TRY_N];
    uint32_t i, n = 0;
    if (ldr_fread(AIR_TRY, b, sizeof b)) return 99;
    for (i = 0; i < AIR_TRY_N && b[i] != 0xFFu; i++) n = b[i] ? n + 1u : 0u;
    air_try_at = i;
    return i < AIR_TRY_N ? n : 99u;
}
static void air_forget(void) { ldr_record_clear(), (void)ldr_erase(OTA_RES & ~0xFFFu); }       /* the update's record: the next start is the app's */
/* sector by sector, as a cable's install; a sector that is right already is left. 0 done, -1.. -3 nothing written, else in the middle */
static int air_install(void)
{
    uint32_t s, k, i, key;
    uint32_t wrote = 0;
    int rc = air_ready();
    if (rc) return rc;
    if (ldr_chip_key(&key)) return -3;
    for (s = LDR_APP_LO; s < LDR_APP_HI; s += 0x1000u) {
        k = (s - LDR_APP_LO) >> 12;
        if (air_has(air_m.map, k)) { if (!air_same(air_slot(air_m.map, k), ldr_sec)) return -7; }
        else { for (i = 0; i < 0x1000u; i++) ldr_sec[i] = 0xFFu; if (k << 12 < air_m.area) ldr_sfc(ldr_sec, 0x1000u, k << 12, key); }
        if (s == (AIR_SIG & ~0xFFFu)) for (i = 0; i < AIR_SIG_N; i++) ldr_sec[(AIR_SIG & 0xFFFu) + i] = air_m.sig[i];
        if (ldr_fread(s, ldr_cur, 0x1000u)) return -8;
        if (!ota_memeq(ldr_sec, ldr_cur, 0x1000u)) {
            if ((rc = ldr_write_sector(s, ldr_sec, ldr_cur, 0)) != 0) return rc;
            if (!wrote++) air_mark(0x00);
        }
        ldr_progress(LDR_NSEC + 3u * ((s - LDR_APP_LO) >> 12), 4u * LDR_NSEC);
    }
    if (!air_app_whole()) return -12;
    air_forget();
    return 0;
}
/* a start of this loader: 0 installed, 1 the old app goes on, 2 only a cable helps */
static int air_begin(void)
{
    const uint32_t n = air_tries();
    if (n >= 4u) return 2;
    air_mark(0xF0);
    if (n < 3u && !air_install()) return 0;
    if (!air_app_whole()) return 2;
    air_forget();
    return 1;
}
#endif
#endif
