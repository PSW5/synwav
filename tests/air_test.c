/* SPDX-License-Identifier: GPL-3.0-only */
/* app/air.c both ways, two processes with a flash file each and datagrams between them, some of them lost; then the loader's half
 * (app/air_core.h on fm1-base's own ldr_core.c), with the power cut at any erase or write.
 *   air_test give|take <flash> <fd> <loss %> <case> <identity>
 *   air_test load <flash> <the giver's flash> <cut at write N, 0 none> */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#define PLAT_HOST 1
static const char *ident;
static uint8_t *nor;
static uint32_t writes, cut_at, loader_side;
#ifdef AIR_LOADER
#define FELUCCA_LOADER 1
#define FELUCCA_ID "ota-FM-1_900"
#define OTA_FRAME_MAX 4800u
#define LDR_FAST_CHUNK 4096u
#else
#define FELUCCA_ID AIR_ID
#endif
#define FELUCCA_OTA_DRYRUN 0
static uint32_t ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
static int bad_range(uint32_t off, uint32_t n)
{
    if (loader_side) return !((off >= 0x4000u && off + n <= 0x93000u) || (off >= 0xE0000u && off + n <= 0xE5000u));
    return !(off >= 0x97000u && off + n <= 0xDA000u) && !(off >= 0xE0000u && off + n <= 0xE5000u);
}
static void power(uint8_t *p, uint32_t n, const uint8_t *s) { uint32_t i; if (!cut_at || ++writes != cut_at) return; for (i = 0; i < n / 2; i++) p[i] = s ? p[i] & s[i] : 0xFF; for (; !s && i < n; i++) p[i] &= (uint8_t)(i * 37u); exit(77); }
static int nor_erase(uint32_t off) { if (bad_range(off, 0x1000)) { printf("FAIL an erase at %05x\n", off); exit(9); } power(nor + off, 0x1000, 0); memset(nor + off, 0xFF, 0x1000); return 0; }
static int nor_prog(uint32_t off, const void *p, uint32_t n) { uint32_t i; if (bad_range(off, n)) { printf("FAIL a write at %05x\n", off); exit(9); } power(nor + off, n, p); for (i = 0; i < n; i++) nor[off + i] &= ((const uint8_t *)p)[i]; return 0; }
static int nor_read(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ota_wire_send(const uint8_t *p, uint32_t n) { (void)p, (void)n; return 0; }
static int ota_frame_get(const uint8_t **p, uint32_t *n) { (void)p, (void)n; return 0; }
static void ota_frame_done(void) { }
static uint32_t ota_now_ms(void) { return ms(); }
static void ota_idle(void) { }
static int ota_erase(uint32_t off) { return nor_erase(off); }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { return nor_prog(off, p, n); }
static int ota_fread(uint32_t off, void *p, uint32_t n) { return nor_read(off, p, n); }
static void ota_show(uint32_t s, int32_t c) { (void)s, (void)c; }
static void ota_commit(const uint8_t *parm) { (void)parm; exit(10); }
#include "chip/ota.c"
#ifdef AIR_LOADER
static int ldr_fread(uint32_t off, void *p, uint32_t n) { return nor_read(off, p, n); }
static int ldr_erase(uint32_t off) { return nor_erase(off); }
static int ldr_prog(uint32_t off, const void *p, uint32_t n) { return nor_prog(off, p, n); }
static void ldr_record_clear(void) { }
static int ldr_erase_begin(uint32_t off) { return ldr_erase(off); }
static int ldr_erase_end(void) { return 0; }
static void ldr_progress(uint32_t a, uint32_t b) { if (a > b) printf("FAIL the bar: %u of %u\n", a, b), exit(9); }
static void ldr_res_window(uint32_t a, uint32_t b) { (void)a, (void)b; }
#include "loader/ldr_core.c"
#include "../app/air_core.h"
#else
enum { USBH_OFF, USBH_LOOKING, USBH_CONNECTED };
enum { USBH_MSG_NONE, USBH_MSG_ON, USBH_MSG_OFF, USBH_MSG_MIDI, USBH_MSG_NOMIDI, USBH_MSG_LOW, USBH_MSG_LOST };
#define TO_USB 1u
static uint32_t plat_ms(void) { return ms(); }
static int plat_dev_id(void) { return (int)getpid(); }
static uint32_t plat_ticks24(void) { return ms() * 24000u & 0xFFFFFFu; }
static void plat_usb_host(int on) { (void)on; }
static int plat_usb_host_state(void) { return 0; }
static int plat_usb_host_msg(void) { return 0; }
static void plat_usb_host_raw(int on) { (void)on; }
static int plat_usb_host_rx(uint32_t *p) { (void)p; return 0; }
static uint32_t plat_midi_out_room(uint32_t x) { (void)x; return 0; }
static uint32_t plat_midi_out_link(void) { return 0; }
static void plat_midi_send(uint32_t p, uint32_t x) { (void)p, (void)x; }
#define GV_READ(off, d, n) nor_read((off), (d), (n))
static uint32_t slow;
static int ar_erase(uint32_t off) { usleep(slow); return nor_erase(off); }
#define AR_ERASE(o) ar_erase(o)
#define AR_PROG(o, p, n) nor_prog((o), (p), (n))
#include "air_pack.h"
#include "../app/give.c"
static int fd, loss, evil;
static uint32_t sent, lost;
static int tx(const uint8_t *p, uint32_t n)
{
    static uint8_t b[600];
    sent++;
    if (rand() % 100 < loss) { lost++; return 0; }
    memcpy(b, p, n);
    if (evil && p[4] == AK_DATA && gv_r16(p + 6) == (20u << 4 | 3u)) b[40] ^= 1;           /* a byte changed on the way: the signature must catch it */
    return send(fd, b, n, MSG_DONTWAIT) == (ssize_t)n ? 0 : -1;
}
#endif
static uint8_t *map(const char *p) { const int f = open(p, O_RDWR); uint8_t *m = f < 0 ? MAP_FAILED : mmap(0, 0x100000, PROT_READ | PROT_WRITE, MAP_SHARED, f, 0); if (m == MAP_FAILED) { printf("no %s\n", p); exit(2); } return m; }
int main(int argc, char **argv)
{
    if (argc < 5) return 2;
    nor = map(argv[2]), ident = argc > 6 ? argv[6] : "";
#ifdef AIR_LOADER
    {
        int rc;
        loader_side = 1, cut_at = (uint32_t)atoi(argv[4]);
        rc = air_begin();
        if (rc == 1) { printf("  not installed, the old one starts\n"); return 20; }
        if (rc) { printf("  not installed, it waits for a cable\n"); return 21; }
        return 0;
    }
#else
    {
        const int give = !strcmp(argv[1], "give");
        const char *c = argv[5];
        uint32_t t0 = ms(), was = 99, i, n, end;
        uint8_t b[600];
        srand((unsigned)(give ? 5 : 9)), fd = atoi(argv[3]), loss = atoi(argv[4]), ar_send = tx, slow = 45000;
        evil = give && !strcmp(c, "changed");
        setvbuf(stdout, 0, _IOLBF, 0);
        gv_open(), gv.way = give ? GW_GIVE : GW_TAKE, gv_yes(), end = t0 + 70000u;
        while (gv.st != GV_DONE && gv.st != GV_FAIL && ms() < end) {
            while ((n = (uint32_t)recv(fd, b, sizeof b, MSG_DONTWAIT)) < 600u) ar_rx(b, n);
            gv_step();
            if (gv.st != was) { was = gv.st; printf("  %6.2f s  %s state %u  %s%s\n", (ms() - t0) / 1e3, give ? "gives" : "takes", was, gv.id, gv.same ? " (the same)" : ""); if (was == AG_ASK || was == AT_WAIT) printf("            %s number %u\n", give ? "gives" : "takes", ar_code()); }
            if (give && gv.st == AG_ASK && strcmp(c, "refused")) gv_yes();
            if (give && gv.st == AG_ASK && !strcmp(c, "refused") && gv_past(500)) { gv_close(); return 30; }
            if (!give && (gv.st == AT_OK || gv.st == AT_ROOM)) { if (gv.st == AT_ROOM) printf("            it asks before it erases another firmware's data\n"); gv_yes(); }
            if (give && !strcmp(c, "gone") && gv.st == AG_SEND && gv.pct > 30) return 31;
            if (!give && !strcmp(c, "left") && gv.st == AT_TAKE && gv.pct > 30) { gv_close(); return 32; }
            usleep(400);
        }
        for (i = 0; i < 4 && give; i++) usleep(1000);
        printf("  %6.2f s  %s: state %u, error %u, %u datagrams, %u lost\n", (ms() - t0) / 1e3, give ? "gives" : "takes", gv.st, gv.err, sent, lost);
        return gv.st == GV_DONE ? 0 : 40 + gv.err;
    }
#endif
}
