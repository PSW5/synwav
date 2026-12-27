/* SPDX-License-Identifier: GPL-3.0-only */
/* The other FM-1, for tests/give_test.c: fm1-base's own update code (felucca-bsp chip/ota.c, loader/ldr_core.c) on a pipe,
 * SysEx bytes in on stdin and out on stdout, its 1 MiB flash a file. Built three ways: the firmware it runs (TARGET_ID),
 * the same answering as M-VAVE's does (TARGET_SHORT: only the short name), and the update loader (FELUCCA_LOADER).
 * Exit: 10 the loader is staged and it restarts, 0 the loader is done, 11 refused, 3 the cable is out.
 * After fm1-base's bsp/tests/ldr_pipe.c (MPL-2.0, Charles Vestal, Henri David). */
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <time.h>
#include <unistd.h>
#define FELUCCA_ID TARGET_ID
#define FELUCCA_OTA_DRYRUN 0
#define NOR 0x100000u
static uint8_t *nor, in[8192], frame[8192];
static uint32_t in_n, full, frame_n, req, eof;
static void poll_port(void)
{
    fd_set r;
    struct timeval tv = {0, 0};
    uint8_t b[4096];
    ssize_t n, i;
    FD_ZERO(&r), FD_SET(0, &r);
    if (eof || select(1, &r, 0, 0, &tv) <= 0) return;
    if ((n = read(0, b, sizeof b)) <= 0) { eof = 1; return; }
    for (i = 0; i < n; i++) {
        if (b[i] == 0xF0) in_n = 0;
        if (in_n < sizeof in) in[in_n++] = b[i];
        if (b[i] != 0xF7 || in[0] != 0xF0) continue;
        if (in_n == 6 && !memcmp(in, "\xF0\x22\x24\x35\x7F\xF7", 6)) req = 1;
        else if (!full && in_n > 2 && in_n - 2 <= OTA_FRAME_MAX) memcpy(frame, in + 1, frame_n = in_n - 2), full = 1;
        in_n = 0;
    }
}
static int ota_wire_send(const uint8_t *p, uint32_t n) { return write(1, p, n) == (ssize_t)n ? 0 : -1; }
static int ota_frame_get(const uint8_t **p, uint32_t *n) { poll_port(); if (!full) return 0; *p = frame, *n = frame_n; return 1; }
static void ota_frame_done(void) { full = 0; }
static uint32_t ota_now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000); }
static void ota_idle(void) { if (eof) exit(3); poll_port(); usleep(50); }
static int put(uint32_t off, const void *p, uint32_t n) { uint32_t i; for (i = 0; i < n; i++) nor[off + i] &= ((const uint8_t *)p)[i]; return 0; }
static int stage(uint32_t off, uint32_t n) { return off >= 0xE0000u && off + n <= 0xE5000u; }
static int ota_erase(uint32_t off) { if (!stage(off, 0x1000)) return -1; usleep(2000); memset(nor + off, 0xFF, 0x1000); return 0; }
static int ota_prog(uint32_t off, const void *p, uint32_t n) { return stage(off, n) ? put(off, p, n) : -1; }
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static void ota_show(uint32_t step, int32_t code) { if (step == 9u) fprintf(stderr, "  target: refused, %d\n", code); }
static void ota_commit(const uint8_t *parm) { (void)parm; exit(10); }
#include "chip/ota.c"
#ifdef FELUCCA_LOADER
static uint32_t wrote;
static int ok(uint32_t off, uint32_t n) { return (off >= 0x4000u && off + n <= 0x93000u) || (off >= 0xE0000u && off + n <= 0xFC000u); }
static int ldr_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int ldr_erase(uint32_t off) { if (!ok(off, 0x1000)) return -1; usleep(3000); memset(nor + off, 0xFF, 0x1000); wrote += off < 0x93000u; return 0; }
static int ldr_prog(uint32_t off, const void *p, uint32_t n) { return ok(off, n) ? put(off, p, n) : -1; }
static void ldr_record_clear(void) { }
static int ldr_erase_begin(uint32_t off) { return ldr_erase(off); }
static int ldr_erase_end(void) { return 0; }
static void ldr_progress(uint32_t a, uint32_t b) { (void)a, (void)b; poll_port(); }
static void ldr_res_window(uint32_t a, uint32_t b) { (void)a, (void)b; }
#include "loader/ldr_core.c"
#endif
int main(int argc, char **argv)
{
    int fd = argc > 1 ? open(argv[1], O_RDWR) : -1;
    if (fd < 0 || (nor = mmap(0, NOR, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0)) == MAP_FAILED) return 2;
    ota_try_ms = 500;                            /* (5 s on the FM-1) */
    for (;;) {
        poll_port();
        if (eof) return 3;
#ifdef TARGET_SHORT
        if (full && frame_n == 10u) full = 0;    /* (the longer question: not known there) */
#endif
#ifdef FELUCCA_LOADER
#ifdef LDR_FAST_CHUNK
        if (ota_service() == 10u && ota_dec[2] == LDR_FAST_CMD) ldr_fast_hello();
#else
        const int ldr_fast_on = 0;               /* (from before the fast install) */
        (void)ota_service();
#endif
        if (req) { int rc, f = ldr_fast_on; req = 0, rc = ldr_session(); fprintf(stderr, "  target: loader %s, %d, sectors written %u\n", f ? "fast" : "classic", rc, wrote); if (!rc) return 0; }
#else
        (void)ota_service();
        if (req) { req = 0; if (ota_session()) return 11; }
#endif
        usleep(100);
    }
}
