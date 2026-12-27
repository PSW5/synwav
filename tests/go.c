/* SPDX-License-Identifier: GPL-3.0-only */
/* From the upper end of the health bars on a shot goes over, whether its key is still held or not (since 0.22). Lets go at
 * every 10 ms of the climb, for five settings of ATTACK, and looks what became of it. No sound, no picture.
 *   cc -O1 -w -I <fm1-base>/include -I app tests/go.c -lm -o /tmp/go && /tmp/go */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fastmath.h"
#define PLAT_RAM_CODE
#define PLAT_FAR(f) f
#define PLAT_POOL
#define SR 44100.0f
#include "surge.c"
#include "matter.c"
#include "sky.c"
static int send0(const uint8_t *p, uint32_t n) { (void)p; return (int)n; }
int main(void)
{
    uint32_t a, held, now = 1000, bad = 0, i, n = 0;
    for (a = 0; a <= 100u; a += 25u) {
        uint32_t last_burst = 0, first_over = 0;
        for (held = 10; held < 1700u; held += 10u, n++) {
            uint32_t t; int over = 0, burst = 0, y44 = 0; float y = 0.0f;
            memset(F, 0, sizeof F), kj_init(1000u, send0), K.now = now += 100000u, K.n = 2u, K.phase = PH_FIGHT, K.ph_t = K.now, F[0].alive = F[1].alive = 63u;
            F[0].body[0] = (uint8_t)a;
            kj_key(0, 13, 1);
            for (t = 0; t < 2000u; t += 10u) {
                if (t == held) { y = F[0].s[0].y, y44 = F[0].s[0].on == 1u && y > GO_Y; kj_key(0, 13, 0); for (i = 0; i < NB; i++) burst |= F[0].b[i].on && F[0].b[i].kind == 0u; }
                k_sky(0, 10), K.now += 10u;
                over |= F[0].s[0].on == 2u;
            }
            if (burst == over || burst != y44 || (F[0].env_g)) bad++, printf("  FAIL attack %u, held %u ms, y %.0f: burst %d, over %d\n", a, held, y, burst, over);
            if (burst) last_burst = held; else if (!first_over) first_over = held;
        }
        printf("  attack %3u: bursts up to %4u ms, goes over from %4u ms\n", a, last_burst, first_over);
    }
    printf("%s: %u tries, %u wrong\n", bad ? "FAIL" : "ok", n, bad);
    return bad != 0;
}
