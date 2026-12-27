/* SPDX-License-Identifier: GPL-3.0-only */
/* Parts of Surge XT's engine (Surge Synth Team, GPL-3.0-or-later: surge, sst-filters, sst-waveshapers, sst-basic-blocks,
 * sst-effects), written again in C: one voice, single precision, no SSE, for the FM-1. Named after where each is from.
 * Changed from Surge: 44.1 kHz with no oversampling, one voice at a time, tables and block sizes; the reverb is our own. */
#define SR 44100.0f
#ifdef SX_TEST
#define SX_POOL
#else
#define SX_POOL PLAT_POOL
#endif
static uint32_t sx_seed = 0x1234567u;
static inline __attribute__((always_inline)) float sx_rnd(void) { sx_seed = sx_seed * 1664525u + 1013904223u; return (float)(int32_t)sx_seed * (1.0f / 2147483648.0f); }   /* -1..1 */
static float sx_hz(float note) { return 440.0f * fm_exp2f((note - 69.0f) * (1.0f / 12.0f)); }
static float sx_mix(float a, float b, float t) { return a + (b - a) * t; }

/* sst-basic-blocks OscillatorDriftUnisonCharacter.h drift_noise: a slow random walk; called once a control block */
static float sx_drift(float *v) { *v = *v * (1.0f - 0.0004f) + sx_rnd() * 0.0004f; return *v * 50.0f; }

/* ModernOscillator.cpp dpwSawComp: a saw as the second difference of (p^3 - p) / 6, the cubes only near the wrap */
static inline float sx_dpw_g(float p01) { float p = (p01 - 0.5f) * 2.0f; return (p * p * p - p) * (1.0f / 6.0f); }
static inline float sx_saw(float p, float dp)
{
    float p1, p2;
    if (p >= 3.0f * dp) return (p - dp - 0.5f) * 2.0f;
    p1 = p - dp, p1 += p1 < 0.0f ? 1.0f : 0.0f;
    p2 = p - 2.0f * dp, p2 += p2 < 0.0f ? 1.0f : 0.0f;
    return (sx_dpw_g(p) + sx_dpw_g(p2) - 2.0f * sx_dpw_g(p1)) * (0.25f / (dp * dp));
}
static inline float sx_adv(float *p, float dp) { *p += dp; if (*p >= 1.0f) *p -= 1.0f; return *p; }

/* FM2Oscillator.cpp: a carrier, two modulators at whole ratios pulled apart by an offset, feedback averaged over two samples */
struct sx_fm2 { float ph, m1, m2, o1, o2; };
static inline float sx_fm2(struct sx_fm2 *s, float dp, float r1, float r2, float off, float d1, float d2, float fb)
{
    float a = (s->o1 + s->o2) * 0.5f, f = fb < 0.0f ? a * a * -fb : a * fb, x;
    sx_adv(&s->m1, fm_minf(dp * r1 + off, 0.49f)), sx_adv(&s->m2, fm_minf(fm_maxf(dp * r2 - off, 0.0f), 0.49f));
    x = s->ph + d1 * fm_sin_turns(s->m1) + d2 * fm_sin_turns(s->m2) + f;
    x -= fm_floorf(x);
    s->o2 = s->o1, s->o1 = fm_sin_turns(x);
    sx_adv(&s->ph, dp);
    return s->o1;
}

/* AliasOscillator.cpp, the sine: an 8-bit phase XORed with a mask, wrapped, cut at a threshold, read from an 8-bit table */
static uint8_t sx_sin8[256];
static inline float sx_alias(uint32_t *ph, uint32_t inc, uint32_t mask, float wrap, uint32_t thr)
{
    uint32_t r = (*ph >> 24) ^ mask;
    *ph += inc;
    r = (uint32_t)(int32_t)((float)(int32_t)r * wrap) & 255u;
    if (r > thr) r = (r + 127u - thr) & 255u;
    return ((float)(int32_t)sx_sin8[255u - r] - 127.0f) * (1.0f / 255.0f) * 2.0f;
}

/* Wavefolders.h westCoastFoldADAA (Buchla 259, DAFX-17) with ADAA.h: a line in pieces and its integral */
#define FOLDN 14
static const float fold_x[FOLDN] = {-10, -2, -1.0919091909f, -0.8158815882f, -0.5986598660f, -0.3598359836f, -0.1198119812f,
    0.1198119812f, 0.3598359836f, 0.5986598660f, 0.8158815882f, 1.0919091909f, 2, 10};
static const float fold_y[FOLDN] = {1, 0.9f, -0.6797656195f, 0.5309659972f, -0.6255506632f, 0.5991799180f, -0.5990599059f,
    0.5990599059f, -0.5991799180f, 0.6255506632f, -0.5309659972f, 0.6797656195f, -0.9f, -1};
static float fold_m[FOLDN], fold_c[FOLDN];
struct sx_fold { float x, ad; uint32_t i; };
static inline float sx_fold(struct sx_fold *s, float x)
{
    uint32_t i = s->i;
    float ox, f, ad, dx, r;
    x = fm_clampf(x, -9.9f, 9.9f);
    while (x < fold_x[i]) i--;
    while (x >= fold_x[i + 1u]) i++;
    s->i = i, ox = x - fold_x[i];
    f = fold_m[i] * ox + fold_y[i];
    ad = ox * ox * fold_m[i] * 0.5f + fold_y[i] * x + fold_c[i];
    dx = x - s->x;
    r = fm_fabsf(dx) < 0.002f ? f : (ad - s->ad) / dx;     /* (Surge: 0.0001; single precision needs more room) */
    s->x = x, s->ad = ad;
    return r;
}

static void sx_fold_init(struct sx_fold *s)          /* at rest at 0: its integral there, not 0 (else the first sample is a spike) */
{
    s->x = 0.0f, s->i = 6u, s->ad = fold_x[6] * fold_x[6] * fold_m[6] * 0.5f + fold_c[6];
}

/* CytomicSVF.h: g and k straight (setCoeffGK), so a resonator may ring as long as it likes */
struct sx_svf { float s1, s2, a1, a2, a3, k; };
static void sx_svf_set(struct sx_svf *f, float hz, float k)
{
    float g = fm_tanf(FM_PI * fm_clampf(hz * (1.0f / SR), 0.0002f, 0.45f));
    f->k = k, f->a1 = 1.0f / (1.0f + g * (g + k)), f->a2 = g * f->a1, f->a3 = g * f->a2;
}
static inline float sx_svf_run(struct sx_svf *f, float x, float *lp)
{
    float v3 = x - f->s2, v1 = f->a1 * f->s1 + f->a2 * v3, v2 = f->s2 + f->a2 * f->s1 + f->a3 * v3;
    f->s1 = 2.0f * v1 - f->s1, f->s2 = 2.0f * v2 - f->s2;
    if (lp) *lp = v2;
    return v1;                                   /* the band; high = x - k band - low */
}

static inline float sx_tanh(float x) { x = fm_clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x); }

/* StringOscillator.cpp: a delay line a period long, tone filter and feedback (0.9375 + 0.0625 decay) in the loop */
#define STRN 1024u
struct sx_str { float d[STRN]; uint32_t w; float len, fb, z, tone; };
static inline float sx_str(struct sx_str *s, float in)
{
    float r = (float)(int32_t)s->w + (float)STRN - s->len, fl = fm_floorf(r), a, b, y;
    uint32_t i = (uint32_t)(int32_t)fl;
    a = s->d[i % STRN], b = s->d[(i + 1u) % STRN], y = a + (b - a) * (r - fl);
    s->z += (y - s->z) * s->tone;
    s->d[s->w] = in + s->z * s->fb;
    s->w = (s->w + 1u) % STRN;
    return y;
}

/* ---- our own: a small room (4 diffusers, 4 crossed lines, a walk on their lengths) */
#define RV_LEN 16384u
static int16_t rv_mem[RV_LEN] SX_POOL;
static const uint16_t RV_AP[4] = {142, 107, 379, 277}, RV_LN[4] = {2657, 3083, 3557, 4099};
static struct { uint32_t w; float lp[4], fb, damp, dc; } rv;
static inline float rv_rd(uint32_t base, uint32_t len) { return (float)rv_mem[(rv.w + base + RV_LEN - len) % RV_LEN] * (1.0f / 8192.0f); }
static inline void rv_wr(uint32_t base, float v) { rv_mem[(rv.w + base) % RV_LEN] = (int16_t)(int32_t)fm_clampf(v * 8192.0f, -32700.0f, 32700.0f); }
static inline void rv_run(float in, float *l, float *r)
{
    uint32_t i, base = 0;
    float x = in, o[4], s;
    for (i = 0; i < 4u; i++) {                   /* each line has its own stretch of the one ring */
        float d = rv_rd(base, RV_AP[i]), y = x - 0.62f * d;
        rv_wr(base, y), x = d + 0.62f * y, base += RV_AP[i] + 8u;
    }
    for (s = 0.0f, i = 0; i < 4u; i++) {
        o[i] = rv_rd(base + (i ? (i == 1u ? 2670u : i == 2u ? 5770u : 9340u) : 0u), RV_LN[i]);
        rv.lp[i] += (o[i] - rv.lp[i]) * rv.damp, s += rv.lp[i];
    }
    for (i = 0; i < 4u; i++)
        rv_wr(base + (i ? (i == 1u ? 2670u : i == 2u ? 5770u : 9340u) : 0u), x + (rv.lp[i] - 0.5f * s) * rv.fb);
    rv.w = (rv.w + 1u) % RV_LEN;
    *l = o[0] + o[2], *r = o[1] - o[3];
}

static void sx_init(void)
{
    uint32_t i;
    for (i = 0; i < 256u; i++) sx_sin8[i] = (uint8_t)(int32_t)(127.5f + 127.4f * fm_sin_turns((float)(int32_t)i / 256.0f));
    fold_c[0] = -fold_x[0] * fold_y[0];
    for (i = 0; i + 1u < FOLDN; i++) {
        float d = fold_x[i + 1u] - fold_x[i], m = (fold_y[i + 1u] - fold_y[i]) / d;
        fold_m[i] = m;
        fold_c[i + 1u] = m * d * d * 0.5f + fold_y[i] * fold_x[i + 1u] + fold_c[i] - fold_y[i + 1u] * fold_x[i + 1u];
    }
    memset(rv_mem, 0, sizeof rv_mem), memset(&rv, 0, sizeof rv);
    rv.fb = 0.78f, rv.damp = 0.42f;
}
