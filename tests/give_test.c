/* SPDX-License-Identifier: GPL-3.0-only */
/* app/give.c against the update code of the FM-1 at the other end of the cable (tests/give_target.c), over USB-MIDI packets
 * at USB's pace: 16 of them each half ms, 64 waiting at most either way.
 *   give_test <new package's flash.bin> <its logical image> <old flash.bin> <dir with the targets> <case> */
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#define PLAT_HOST 1
#define GV_NO_AIR 1
#define FELUCCA_ID "FM-1_6837001900"
enum { USBH_OFF, USBH_LOOKING, USBH_CONNECTED };
enum { USBH_MSG_NONE, USBH_MSG_ON, USBH_MSG_OFF, USBH_MSG_MIDI, USBH_MSG_NOMIDI, USBH_MSG_LOW, USBH_MSG_LOST };
#define TO_USB 1u
static uint8_t *own;                             /* this one's flash */
static uint32_t read_own(uint32_t off, void *d, uint32_t n) { memcpy(d, own + off, n); return 0; }
#define GV_READ(off, d, n) read_own((off), (d), (n))
static uint64_t us(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u; }
static uint32_t plat_ms(void) { return (uint32_t)(us() / 1000u); }
static const char *dir, *tflash = "target.nor", *now_is, *next_is = "old", *loader = "loader";
static int to = -1, from = -1, host, conn, plugged = 1, last_rc = -1, runs;
static pid_t pid;
static uint32_t oq[64], ow, or_, iq[64], iw, ir, links, sent, drop, acc_n, seen_f0;
static uint8_t acc[3];
static uint64_t t_poll, t_up;
static int kill_two, kill_one;
static void spawn(void)
{
    int a[2], b[2];
    char path[600];
    if (pipe(a) || pipe(b)) exit(2);
    snprintf(path, sizeof path, "%s/target_%s", dir, now_is = next_is);
    if (!(pid = fork())) { dup2(a[0], 0), dup2(b[1], 1), close(a[0]), close(a[1]), close(b[0]), close(b[1]), execl(path, path, tflash, (char *)0), _exit(99); }
    close(a[0]), close(b[1]), to = a[1], from = b[0], fcntl(from, F_SETFL, O_NONBLOCK), runs++;
}
static void gone(int out)                        /* it went off the bus: why, and what the FM-1 starts next */
{
    int st = 0;
    if (out) kill(pid, SIGKILL);
    waitpid(pid, &st, 0), close(to), close(from), pid = 0, conn = 0, ow = or_ = iw = ir = acc_n = 0, t_up = us() + 300000u;
    last_rc = WIFEXITED(st) ? WEXITSTATUS(st) : -1;
    if (last_rc == 10) next_is = loader; else if (last_rc == 0) next_is = "new"; else if (!out) printf("  target %s ended with %d\n", now_is, last_rc);
}
static void bus(void)
{
    static const uint8_t LEN[8] = {0, 0, 0, 0, 3, 1, 2, 3};
    uint32_t k, n, i;
    int st;
    if (us() - t_poll < 500u) return;
    t_poll = us();
    if (!pid && plugged && us() > t_up) spawn(), t_up = us() + 150000u;
    if (pid && !conn && host && us() > t_up) conn = 1, links++;
    if (!pid || !conn) return;
    if (waitpid(pid, &st, WNOHANG | WNOWAIT) == 0) { }
    { siginfo_t s; s.si_pid = 0; if (!waitid(P_PID, (id_t)pid, &s, WEXITED | WNOHANG | WNOWAIT) && s.si_pid == pid) { gone(0); return; } }
    for (k = 0; k < 16u && or_ != ow; k++, or_++) {
        uint8_t b[3] = {(uint8_t)(oq[or_ % 64u] >> 8), (uint8_t)(oq[or_ % 64u] >> 16), (uint8_t)(oq[or_ % 64u] >> 24)};
        n = LEN[oq[or_ % 64u] & 7u];
        if (b[0] == 0xF0) seen_f0++;
        if (drop && (uint32_t)rand() % drop == 0u) continue;
        if (n && write(to, b, n) != (ssize_t)n) { gone(0); return; }
        sent += n;
    }
    while (64u - (iw - ir) >= 16u) {
        for (k = 0; k < 16u; k++) {
            uint8_t c;
            uint32_t end = 0;
            while (acc_n < 3u && !end && read(from, &c, 1) == 1) acc[acc_n++] = c, end = c == 0xF7;
            if (acc_n < 3u && !end) break;
            for (i = 0, n = end ? 4u + acc_n : 4u; i < acc_n; i++) n |= (uint32_t)acc[i] << (8u + 8u * i);
            acc_n = 0, iq[iw++ % 64u] = n;
        }
        if (k < 16u) break;
    }
}
static void plat_usb_host(int on) { host = on; if (!on) conn = 0; else t_up = us() + 150000u; }
static int plat_usb_host_state(void) { bus(); return !host ? USBH_OFF : conn ? USBH_CONNECTED : USBH_LOOKING; }
static int plat_usb_host_msg(void) { return USBH_MSG_NONE; }
static void plat_usb_host_raw(int on) { (void)on; ir = iw; }
static int plat_usb_host_rx(uint32_t *p) { bus(); if (ir == iw) return 0; *p = iq[ir++ % 64u]; return 1; }
static uint32_t plat_midi_out_room(uint32_t x) { (void)x; bus(); return conn ? 64u - (ow - or_) : 0u; }
static uint32_t plat_midi_out_link(void) { return links; }
static void plat_midi_send(uint32_t p, uint32_t x) { (void)x; if (conn && ow - or_ < 64u) oq[ow++ % 64u] = p; else printf("FAIL a packet lost: no room\n"); }
#include "../app/give.c"

static uint8_t *load(const char *p, uint32_t want, uint32_t *n)
{
    FILE *f = fopen(p, "rb");
    uint8_t *b = malloc(want);
    memset(b, 0xFF, want);
    if (!f) { printf("no %s\n", p); exit(2); }
    *n = (uint32_t)fread(b, 1, want, f), fclose(f);
    return b;
}
static int bad;
static void want(int ok, const char *what) { printf("  %s %s\n", ok ? "ok  " : "FAIL", what), bad += !ok; }
int main(int argc, char **argv)
{
    static const char *const ST[] = {"off", "menu", "check", "look", "ask", "ok?", "one", "wait", "two", "back", "done", "fail"};
    uint32_t n, i, was = 99, pct = 0, most = 110000u, cut = 0;
    uint8_t *img, *old, *t0, *t1;
    const char *c = argc > 5 ? argv[5] : "";
    char tf[600];
    uint64_t t;
    FILE *f;
    if (argc < 6) return 2;
    signal(SIGPIPE, SIG_IGN), setvbuf(stdout, 0, _IOLBF, 0), srand(7);
    own = load(argv[1], 0x100000u, &n), img = load(argv[2], 700000u, &n), old = load(argv[3], 0x100000u, &i), dir = argv[4];
    snprintf(tf, sizeof tf, "%s/%s.nor", dir, c), tflash = tf;
    if (!strcmp(c, "same")) memcpy(old, own, 0x93000u), next_is = "new";
    if (!strcmp(c, "stock") || !strcmp(c, "open") || !strcmp(c, "other") || !strcmp(c, "mvave")) next_is = c;
    if (!strcmp(c, "other")) for (i = 0x4000u; i < 0x93000u; i++) old[i] = (uint8_t)(rand() >> 7);         /* another maker's firmware: not a sector alike */
    for (i = 0x93000u; i < 0x100000u; i++) if (i < 0xE0000u || i >= 0xE5000u) old[i] = (uint8_t)(i * 31u >> 3);      /* what it keeps */
    if (!strcmp(c, "damaged")) own[0x23456] ^= 4u;
    if (!strcmp(c, "classic")) loader = "classic";
    if (!strcmp(c, "drop")) drop = 6000u;
    if (!strcmp(c, "cut1")) kill_one = 1;
    if (!strcmp(c, "cut2") || !strcmp(c, "waiting")) kill_two = 1;
    if (!strcmp(c, "nobody")) plugged = 0;
    t0 = malloc(0x100000u), memcpy(t0, old, 0x100000u);
    f = fopen(tf, "wb"), fwrite(old, 1, 0x100000u, f), fclose(f);
    printf("%s\n", c), t = us();
    gv_open(), gv_yes();
    while (gv.st != GV_DONE && gv.st != GV_FAIL && us() - t < (uint64_t)most * 1000u) {
        gv_step();
        if (gv.st != was) printf("  %6.2f s  %-5s %s\n", (double)(us() - t) / 1e6, ST[gv.st], gv.id), was = gv.st;
        if (gv.pct < pct && gv.st == GV_TWO && !cut) printf("  (the bar went back: %u to %u)\n", pct, gv.pct);
        pct = gv.pct;
        if (gv.st == GV_OK) gv_yes();
        if (kill_one && gv.st == GV_ONE && gv.pct > 4u) kill_one = 0, cut = 1, plugged = 0, gone(1);
        if (kill_two && gv.st == GV_TWO && gv.pct > 20u) {                     /* the cable out in the middle, and in again */
            kill_two = 0, cut = 1, gone(1), t_up = us() + 1500000u, next_is = loader;
            if (!strcmp(c, "waiting")) gv_close(), gv_open(), gv_yes(), was = 99;           /* (given up here, and begun anew) */
        }
        if (!strcmp(c, "nobody") && us() - t > 3000000u) break;
        usleep(300);
    }
    printf("  %6.2f s  %s, error %u, %u bytes sent, it started %d times\n", (double)(us() - t) / 1e6, ST[gv.st], gv.err, sent, runs);
    t1 = load(tf, 0x100000u, &i);
    if (!strcmp(c, "damaged")) want(gv.st == GV_FAIL && gv.err == GE_COPY && !sent, "a damaged copy of its own is not offered");
    else if (!strcmp(c, "nobody")) want(gv.st == GV_LOOK && !sent, "nobody there: it goes on looking");
    else if (!strcmp(c, "open")) want(gv.st == GV_FAIL && gv.err == GE_OPEN && !memcmp(t0, t1, 0x100000u), "M-VAVE's Open firmware: left alone");
    else if (!strcmp(c, "mvave")) want(gv.st == GV_FAIL && gv.err == GE_OPEN && !memcmp(t0, t1, 0x100000u), "waiting in M-VAVE's own update loader: left alone");
    else if (!strcmp(c, "cut1")) want(gv.st == GV_FAIL && gv.err == GE_CUT && !memcmp(t0, t1, 0xE0000u), "cut in the first part: it says so, the firmware there untouched");
    else {
        uint8_t *all = malloc(GV_LEN);
        gv_read(0, all, GV_LEN);
        want(GV_LEN == n && !memcmp(all, img, n), "the package it made is the released one, byte for byte");
        want(gv.st == GV_DONE, "done");
        want(!memcmp(t1 + 0x4000, own + 0x4000, 0x8F000u), "the other one's app area is this one's");
        want(!memcmp(t1, t0, 0x4000u), "its boot area untouched");
        want(!memcmp(t1 + 0x93000, t0 + 0x93000, 0xE0000u - 0x93000u) && !memcmp(t1 + 0xE5000, t0 + 0xE5000, 0x1B000u), "its data untouched");
        want(t1[0xE4F06] != 0x41 || t1[0xE4F07] != 0x54, "no update record left");
        want(!strcmp(now_is, "new"), "it runs the new one");
    }
    if (pid) kill(pid, SIGKILL);
    printf(bad ? "  FAILED\n" : "  passed\n");
    return bad != 0;
}
