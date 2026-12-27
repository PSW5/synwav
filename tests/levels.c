/* SPDX-License-Identifier: GPL-3.0-only */
/* How hard the machine is, level by level: three made-up players against it, some hundred rounds each. The rules are the
 * firmware's own (app/sky.c), without sound or picture.
 *   cc -O2 -w -I <fm1-base>/include -I app tests/levels.c -lm -o /tmp/levels && /tmp/levels [rounds] [machines 1|2]
 * A player looks every so often (react ms, up to as much again), goes for the lowest one, lets go up to `off` seconds early or
 * late and up to `col` columns beside it, and sends one over now and then. */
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
#ifndef SKY
#define SKY "sky.c"
#endif
#include SKY
#ifndef SETLV                                    /* (to measure an older sky.c: -DSKY= -DLEVELS= -DLV0= -DSETLV= ) */
#define SETLV(l) kj_lv = (uint8_t)(l)
#define LV0 1u
#endif
static const struct { const char *name; uint32_t react, col, send, thr; float off; } P[] = {
    {"new    ", 1100, 2, 25, 8, 0.45f}, {"used   ", 650, 1, 40, 5, 0.25f}, {"good   ", 380, 0, 55, 4, 0.12f}};
static uint32_t R = 1u, rel[NS], next;
static uint32_t rnd(void) { R ^= R << 13, R ^= R >> 17, R ^= R << 5; return R; }
static float rf(void) { return (float)(int32_t)(rnd() % 2001u) * 0.001f - 1.0f; }
static int send0(const uint8_t *p, uint32_t n) { (void)p; return (int)n; }
static void play(uint32_t w)
{
    struct side *f = &F[0];
    struct ms *m = 0;
    uint32_t i, fr = 0, sl = NS;
    float t, best = -100.0f;
    int32_t k;
    for (i = 0; i < NS; i++) if (f->s[i].on == 1u && k_after(K.now, rel[i])) kj_key(0, f->s[i].key, 0);
    if (K.phase != PH_FIGHT || !f->alive || !k_after(K.now, next)) return;
    next = K.now + P[w].react + rnd() % P[w].react;
    for (i = 0; i < NS; i++) if (!f->s[i].on) fr++, sl = sl == NS ? i : sl;
    if (f->store >= GROW_COST && k_count(f->alive) < 5u && w) { kj_grow(0); return; }
    if (f->store >= P[w].thr) { kj_throw(0); return; }
    if (!fr) return;
    for (i = 0; i < NM; i++) if (f->m[i].on && f->m[i].y > 4.0f && !f->m[i].taken && f->m[i].y > best) best = f->m[i].y, m = &f->m[i];
    if (!m) { if (fr > 1u && rnd() % 100u < P[w].send) kj_key(0, rnd() % 27u, 1), rel[sl] = K.now + 60000u; return; }
    if ((t = meet_t(m, shot_v(f))) < 0.05f) return;
    k = x_key(m->x + m->vx * t) + (int32_t)(rnd() % (2u * P[w].col + 1u)) - (int32_t)P[w].col;
    kj_key(0, (uint32_t)k_clamp(k, 0, 26), 1);
    if (f->s[sl].on) m->taken = 1, rel[sl] = K.now + (uint32_t)k_clamp((int32_t)((t + P[w].off * rf()) * 1000.0f), 40, 2500);
}
int main(int argc, char **argv)
{
    uint32_t N = argc > 1 ? (uint32_t)atoi(argv[1]) : 400u, w, lv, i, now = 1000;
    kj_mode = argc > 2 ? (uint8_t)atoi(argv[2]) : 1;
    printf("rounds %u, machines %u: won / lost / even, a round's length, my ground left, sent to me per 10 s\n", N, kj_mode);
    for (w = 0; w < 4u; w++) for (lv = 0; lv < LEVELS; lv++) {
        uint32_t won = 0, lost = 0, even = 0, left = 0, in = 0; double len = 0;
        for (i = 0; i < N; i++) {
            uint32_t s, k, was = 0, c;
            R = 77u + i * 7919u, kj_init(1000u + i * 31u, send0), K.now = now, K.seed ^= i * 2654435761u;
            F[0].body[0] = 40, F[0].body[1] = 50, F[0].body[2] = 50, F[0].body[3] = 45;
            SETLV(lv);
            kj_poll(++now);
            F[0].ready = 1, next = 0;
            while (K.phase != PH_KO && K.phase != PH_OVER) {
                now += 5u, kj_poll(now);
                if (w < 3u) play(w);
                for (c = k = 0; k < NM; k++) c += F[0].m[k].on;
                if (c > was) in += c - was;
                was = c, bs_q.r = bs_q.w;
                if (K.phase == PH_FIGHT) len += 0.005;
            }
            if (K.last_w == EVEN) even++; else if (K.last_w == seat(0)) won++; else lost++;
            left += k_count(F[0].alive);
        }
        printf("%s LV%u  %3u%% / %3u%% / %3u%%   %4.1f s   %.1f   %.1f\n", w < 3u ? P[w].name : "nobody ", lv + LV0, won * 100u / N, lost * 100u / N, even * 100u / N, len / N, (double)left / N, in / len * 10.0);
    }
    return 0;
}
