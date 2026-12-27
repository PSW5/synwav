/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNWAV's blows (with matter.c): what a struck thing rings like, bursts, crumbs, what is thrown and what falls, the
 * room; and the mix. Every blow is put together as it lands, and no two are the same. */
/* ---- what a struck body rings like. Ratios, then ms of ring */
#define NMOD 6u
static const struct { float f, r[NMOD], ms[NMOD], glide, crumb, crumb_f; } MATR[NSP + 1u] = {
    {92.0f, {1.0f, 1.52f, 2.38f, 3.13f, 4.31f, 5.87f}, {210, 150, 105, 80, 52, 34}, 1.0f, 1.0f, 900.0f},          /* rock */
    {118.0f, {1.0f, 1.31f, 1.93f, 2.71f, 3.40f, 4.90f}, {240, 190, 130, 90, 70, 50}, 1.9f, 0.6f, 620.0f},         /* water: it closes up again, rising */
    {310.0f, {1.0f, 1.86f, 2.59f, 3.77f, 5.12f, 7.31f}, {70, 58, 44, 36, 26, 18}, 1.0f, 0.9f, 3100.0f},           /* shell */
    {168.0f, {1.0f, 1.483f, 2.093f, 2.564f, 3.917f, 5.203f}, {1300, 1050, 820, 610, 480, 320}, 1.0f, 0.55f, 2300.0f},   /* plate */
    {236.0f, {1.0f, 1.71f, 2.23f, 3.44f, 4.57f, 6.02f}, {120, 95, 70, 50, 36, 24}, 1.0f, 0.8f, 1700.0f},          /* a stone from nowhere */
};
enum { HK_HIT, HK_BELL };
struct hit {                                     /* one blow, all its layers */
    uint8_t on, mv, kind; float t, pan_l, pan_r, gain, pow, crumb_f, gk, glide;              /* gk: how fast its grains go out */
    float bp, bf, bt, be, bk;                    /* the body: phase, frequency now and to, level, seconds */
    float cr, crt, nfz, nfm; struct sx_svf nf; struct sx_fold fold;              /* the crunch: noise, folded */
    float cl[3], clt[3];                         /* cracks: levels and when */
    float mp[NMOD], mf[NMOD], ma[NMOD], mk[NMOD], mg;
    uint32_t zp; float zi, ze, zk;               /* a beam's charge running off */
    float crumb, crumbt;
};
#define NHIT 5u
static struct hit hits[NHIT];
struct grain { float p, f, a, k, l, r; };
#define NGR 14u
static struct grain gr[NGR];
static uint32_t gr_w;

static inline __attribute__((always_inline)) void pan_of(float x, float *l, float *r) { x = fm_clampf(x, 0.0f, 1.0f) * 0.7f + 0.15f; *l = fm_sin_turns(0.25f - 0.25f * x), *r = fm_sin_turns(0.25f * x); }
static float side_gain(uint32_t s, float foe) { return s && bs_split ? foe : 1.0f; }
static float ring_k(float ms) { return fm_exp2f(-BLKF * 10.0f / (ms * 0.001f * SR)); }        /* 60 dB in so many ms */
static void lay(struct hit *h, float f0, float f1, float lvl, float len, float cr, float crt, float hi, float lo)
{
    h->bf = f0 / SR, h->bt = f1 / SR, h->be = lvl, h->bk = len, h->cr = cr, h->crt = crt, h->nfz = hi, h->nfm = lo;
}
static int hx_mo = -1;                           /* a blow somewhere else than on the body: what is struck, where, how high */
static float hx_x = -1.0f, hx_tune = 1.0f;
static float grain_k(uint32_t sp) { return sp == SP_STEEL ? 0.0016f : sp == SP_DEEP ? 0.0022f : 0.0065f; }
static void hit_new(uint32_t s, uint32_t kind, uint32_t mv, float pow, uint32_t combo)
{
    struct hit *h = &hits[0];
    const uint32_t at = hx_mo >= 0 ? (uint32_t)hx_mo : bs_f[s].mo;
    const struct morph mo = at < MO_N ? mo_at(mo_f(at)) : (struct morph){4u, 4u, 0.0f};
    const uint32_t sa = BODY_OF[mo.a], sb = BODY_OF[mo.b];
    uint32_t i;
    float hold = (float)bs_f[s].body[3] * 0.01f, v = 1.0f + 0.08f * sx_rnd(), ts = v * hx_tune, up;
    for (i = 0; i < (bs_three ? 3u : NHIT); i++) {     /* a free one, else the oldest */
        if (!hits[i].on) { h = &hits[i]; break; }
        if (hits[i].t > h->t) h = &hits[i];
    }
#ifndef PLAT_WEB
    if (bs_three) { uint32_t n = 0; for (i = 0; i < NHIT; i++) n += hits[i].on != 0; if (n > 1u) bs_tight = fm_maxf(bs_tight, 0.10f); }      /* (a third at once, three playing: make room before it is late) */
#endif
    memset(h, 0, sizeof *h);
    h->on = 1, h->mv = (uint8_t)mv, h->kind = (uint8_t)kind, h->pow = pow, sx_fold_init(&h->fold);
    h->gain = side_gain(s, 0.22f), pan_of((hx_x >= 0.0f ? hx_x : bs_f[s].x) + 0.05f * sx_rnd(), &h->pan_l, &h->pan_r);
    h->clt[1] = h->clt[2] = 9.0f;
    h->crumb_f = sx_mix(MATR[sa].crumb_f, MATR[sb].crumb_f, mo.t), h->gk = sx_mix(grain_k(sa), grain_k(sb), mo.t), h->glide = 0.0016f / 0.9f * (sx_mix(MATR[sa].glide, MATR[sb].glide, mo.t) - 1.0f);
    up = fm_exp2f((float)(int32_t)(combo > 8u ? 8u : combo) * (2.0f / 12.0f));                   /* a run of hits climbs in whole tones */
    for (i = 0; i < NMOD; i++) {
        h->mf[i] = fm_minf(sx_mix(MATR[sa].f, MATR[sb].f, mo.t) * sx_mix(MATR[sa].r[i], MATR[sb].r[i], mo.t) * ts * up * (1.0f + 0.012f * sx_rnd()) / SR, 0.35f);
        h->mk[i] = ring_k(sx_mix(MATR[sa].ms[i], MATR[sb].ms[i], mo.t) * (0.55f + 0.9f * hold));
        h->ma[i] = (0.55f + 0.15f * sx_rnd()) / (1.0f + 0.35f * (float)(int32_t)i);
    }
    h->mg = 0.40f + 0.35f * pow;
    if (kind == HK_HIT) {
        h->crumb = sx_mix(MATR[sa].crumb, MATR[sb].crumb, mo.t) * (0.35f + 0.65f * pow);
        if (mv == MV_DROP) {                    /* weight, and the ground giving */
            lay(h, 155.0f * v, 33.0f, 1.0f, 0.42f + 0.25f * pow, 0.75f, 0.17f, 1500.0f, 160.0f), h->cl[0] = 0.8f, h->crumb *= 1.7f;
            for (i = 3; i < NMOD; i++) h->ma[i] *= 0.4f;
        } else if (mv == MV_SLICE) {              /* three cuts, close together */
            lay(h, 260.0f * v, 88.0f, 0.42f, 0.12f, 0.85f, 0.055f, 6800.0f, 2100.0f), h->cl[0] = 0.8f, h->cl[1] = 0.9f, h->cl[2] = 1.0f, h->clt[1] = 0.032f * v, h->clt[2] = 0.061f * v;
            for (i = 0; i < 2u; i++) h->ma[i] *= 0.5f;
        } else if (mv == MV_CRUSH)                /* two cracks, and what gives between them */
            lay(h, 190.0f * v, 62.0f, 0.7f, 0.18f, 1.0f, 0.12f, 2600.0f, 420.0f), h->cl[0] = 1.0f, h->cl[1] = 0.75f, h->clt[1] = 0.047f * v;
        else                                     /* a charge running off over it */
            lay(h, 120.0f * v, 41.0f, 0.75f, 0.35f, 0.6f, 0.26f, 9000.0f, 700.0f), h->cl[0] = 0.6f, h->ze = 0.55f, h->zi = 2300.0f * v, h->zk = 0.30f + 0.25f * pow;
        h->be *= 0.6f + 0.4f * pow, h->cr *= 0.55f + 0.45f * pow;
        bs_shake = fm_maxf(bs_shake, 0.35f + 0.65f * pow * (mv == MV_DROP ? 1.0f : 0.7f));
    } else {                                     /* the round's bell */
        for (i = 0; i < NMOD; i++) h->mf[i] = 415.0f * MATR[SP_STEEL].r[i] / SR, h->mk[i] = ring_k(2600.0f - 350.0f * (float)(int32_t)i), h->ma[i] = 0.42f;
        h->mg = 0.42f, h->cl[0] = 0.25f, h->gk = grain_k(SP_STEEL), h->crumb_f = MATR[SP_STEEL].crumb_f, h->glide = 0.0f, h->gain = 1.0f, h->pan_l = h->pan_r = 0.7f;
    }
}
static void grain_new(const struct hit *h)
{
    struct grain *g = &gr[gr_w++ % NGR];
    float sp = 0.5f + 0.5f * sx_rnd();
    g->p = 0.0f, g->f = fm_minf(h->crumb_f * fm_exp2f(1.3f * sx_rnd()) / SR, 0.4f), g->a = h->gain * (0.10f + 0.16f * h->pow) * (0.4f + 0.6f * sp) * fm_minf(h->crumb, 1.0f);
    g->k = 1.0f - h->gk * (0.7f + 0.6f * sp);
    pan_of(0.5f + 0.5f * sx_rnd(), &g->l, &g->r);
}
static HOT void hit_run(struct hit *h, float *l, float *r, float *send, uint32_t modes)
{
    uint32_t i, m;
    const float w = bs_warp, u = fm_minf(h->t / fm_maxf(h->crt, 0.001f), 6.0f), gl = h->gain * h->pan_l, gr_ = h->gain * h->pan_r;
    float be0 = h->be, be1, cr = h->cr > 0.0f ? h->cr * fm_exp2f(-3.2f * u) : 0.0f, any = 0.0f, ze0 = h->ze;
    if (cr > 0.0005f) sx_svf_set(&h->nf, sx_mix(h->nfm, h->nfz, fm_exp2f(-2.4f * u)), h->mv == MV_CRUSH ? 0.45f : 0.9f);
    h->bf += (h->bt - h->bf) * 0.030f * w, be1 = h->t > 0.012f ? h->be * fm_exp2f(-BLKF * 6.0f / (fm_maxf(h->bk, 0.02f) * SR) * w) : h->be;
    if (h->ze > 0.0f) h->ze *= fm_exp2f(-BLKF * 7.0f / (h->zk * SR) * w), h->zi *= 1.0f - 0.011f * w;
    if (h->crumb > 0.02f) {                      /* what falls off: thick at first, then stragglers */
        h->crumbt -= CDT * w;
        if (h->crumbt <= 0.0f) grain_new(h), h->crumb *= 0.90f, h->crumbt = 0.004f + 0.016f * (sx_rnd() + 1.0f) * (1.4f - fm_minf(h->crumb, 1.0f));
    }
    if (be0 > 0.0005f || cr > 0.0005f || h->ze > 0.002f || h->t < 0.2f)
        for (i = 0; i < BLK; i++) {
            float t = (float)(int32_t)i / BLKF, x, n = sx_rnd();
            x = sx_tanh(fm_sin_turns(sx_adv(&h->bp, h->bf * w)) * sx_mix(be0, be1, t) * 1.7f) * 0.72f;
            if (cr > 0.0005f) {
                float c = sx_svf_run(&h->nf, n, 0);
                c = sx_mix(c, sx_fold(&h->fold, c * 2.4f), h->mv == MV_SLICE ? 0.15f : 0.5f);
                if (h->mv == MV_CRUSH && h->kind == HK_HIT) c *= (sx_seed & 0x30000u) ? 0.55f : 1.6f;
                x += c * cr * 0.55f;
            }
            for (m = 0; m < 3u; m++)
                if (h->cl[m] > 0.001f && h->t + t * CDT >= h->clt[m]) x += n * h->cl[m] * 0.62f, h->cl[m] *= h->mv == MV_SLICE ? 0.9955f : 0.978f;
            if (h->ze > 0.002f) x += sx_alias(&h->zp, inc32(h->zi / SR), (uint32_t)(int32_t)(h->t * 90.0f) * 13u & 255u, 3.0f, 255u) * sx_mix(ze0, h->ze, t) * 0.5f;
            l[i] += x * gl, r[i] += x * gr_, send[i] += x * h->gain * 0.20f;
        }
    for (m = modes; m < NMOD; m++) h->ma[m] = 0.0f;                              /* (what was taken away does not come back) */
    for (m = 0; m < modes; m++) {
        float a0 = h->ma[m] * h->mg, a1, f, ql = m & 1u ? 0.82f : 1.18f, qr = 2.0f - ql;
        if (a0 < 0.0004f) continue;
        h->ma[m] *= sx_mix(1.0f, h->mk[m], w);
        if (h->glide > 0.0f && h->t < 0.5f) h->mf[m] *= 1.0f + h->glide * w;
        a1 = h->ma[m] * h->mg, f = h->mf[m] * w, any += a1, ql *= gl * 0.42f, qr *= gr_ * 0.42f;
        for (i = 0; i < BLK; i++) {
            float x = fm_sin_turns(sx_adv(&h->mp[m], f)) * sx_mix(a0, a1, (float)(int32_t)i / BLKF);
            l[i] += x * ql, r[i] += x * qr, send[i] += x * 0.19f * h->gain;
        }
    }
    h->be = be1, h->t += CDT * w;
    if (h->t > 0.15f && any < 0.002f && h->be < 0.002f && cr < 0.001f && h->ze < 0.003f && h->crumb < 0.03f) h->on = 0;
}

/* ---- a missile's voice. What it is (since 0.10) is the wave its player chose; whose it is, how high it lies: orange low,
 * blue high and coming down in pulses, the third in the middle, trilling. The same on every unit. Between two waves (since 0.17)
 * both are heard, in one phase, so what they have in common adds up and nothing cancels. */
struct msl { float a, f, p /* over two turns: 0..2 */, q, w, env, d, m; uint8_t al; struct sx_svf sv; };      /* d: how far it is bent, m: by how much just now */
static const float MSL_G[4] = {0.72f, 0.80f, 0.62f, 0.34f};
/* the four, all in one phase: up from 0. SINE a little warm (a small speaker loses a pure low one); SAW two, a hair apart, dulled */
#define W1(p) sx_tanh(fm_sin_turns(p) * 1.15f)
#define W2(p) (4.0f * fm_fabsf(((p) < 0.25f ? (p) + 0.75f : (p) - 0.25f) - 0.5f) - 1.0f)
#define HALF(p) sx_saw((p) < 0.5f ? (p) + 0.5f : (p) - 0.5f, ds[i])
#define W3(y, half) do { (void)sx_svf_run(&v->sv, (half) + 0.25f * sx_saw(sx_adv(&v->q, sf * 1.007f), sf * 1.007f), &(y)); (y) *= 0.8f; } while (0)
static HOT void msl_run(struct msl *v, float wave, uint32_t al, uint32_t col, float hz, float rate, float br, float to, float *x)     /* rate: trembles or pulses a second, 0 none; br: 0..1 */
{
    const float a0 = v->a, f = fm_clampf(hz * (col == 2u && rate > 0.0f && v->w > 0.5f ? 1.5f : 1.0f) * bs_warp / SR, 0.0005f, 0.2f), dw = rate * bs_warp / SR;
    const struct morph mo = mo_at(wave);
    const float ga = MSL_G[mo.a] * (1.0f - mo.t), gb = MSL_G[mo.b] * mo.t;
    const uint32_t way = mo.t > 0.0f ? 4u + mo.a : mo.a, pulse = col == 1u && rate > 0.0f, shake = !col && rate > 0.0f;
    float g, dg, sf, pp[BLK], ds[BLK], ex[BLK], d0 = v->d, dd, q = v->p, last = v->m;
    uint32_t i;
    v->a += (to - a0) * 0.12f;
    for (i = 0; i < BLK; i++) x[i] = 0.0f;
    if (a0 < 0.0006f && to < 0.0006f) { v->a = v->f = v->d = v->m = 0.0f, v->al = (uint8_t)al; return; }
    v->f = v->f > 0.0f ? v->f + (f - v->f) * (col == 1u ? 0.6f : col ? 0.35f : 0.05f) : f;
    if (way == W_SAW || way == 4u + W_TRI || way == 4u + W_SAW) sx_svf_set(&v->sv, fm_minf(v->f * SR * (4.0f + 8.0f * br), 11000.0f), 0.7f);
    sf = v->f, g = a0, dg = (v->a - a0) / BLKF;
    if (v->al != al && d0 < 0.004f) v->al = (uint8_t)al, d0 = 0.0f;              /* (another way to connect them: out, then in again) */
    v->d += ((v->al == al ? al_deep(al, mo, v->f * SR) * fm_minf(br, 1.0f) : 0.0f) - v->d) * 0.25f;
    if (v->al != al && v->d < 0.004f) v->d = 0.0f;
    dd = (v->d - d0) / BLKF;
    const float jm = al_jump(mo), dj = al_deep(v->al, mo, v->f * SR), far = AL_DEEP[v->al] * al_top(v->al, v->f * SR) * jm, one = dj > 0.0f ? jm / dj : 0.0f, less = AL_LESS * one, more = AL_SINE * one;
    /* where in its wave each sample is, and how far it went since the last (what a jump needs) */
#define ONE(k, at) { const float o = at, m = d0 * o; float y = (q >= 1.0f ? q - 1.0f : q) + m; \
        ex[k] = jm > 0.0f ? more * d0 * fm_sin_turns(q + far * o) : 0.0f; \
        if (y >= 1.0f) y -= 1.0f; else if (y < 0.0f) y += 1.0f; \
        pp[k] = y, ds[k] = fm_maxf(sf + m - last, 0.05f * sf), last = m, d0 += dd; }
#define BEND(n) case n: { float o1 = al_pm(n, 0.5f * q), o2, e; for (i = 0; i < BLK; i += 2u) {      /* what bends it is worked out at every other sample: three units at once leave no time for more */ \
        e = q + 2.0f * sf; if (e >= 2.0f) e -= 2.0f; \
        o2 = al_pm(n, 0.5f * e); \
        q += sf; if (q >= 2.0f) q -= 2.0f; \
        ONE(i, 0.5f * (o1 + o2)) q = e; ONE(i + 1u, o2) o1 = o2; } } break;
    switch (v->al) { BEND(1) BEND(2) BEND(3) BEND(4) BEND(5) BEND(6)
    default: for (i = 0; i < BLK; i++) { q += sf; if (q >= 2.0f) q -= 2.0f; pp[i] = q >= 1.0f ? q - 1.0f : q, ds[i] = sf, ex[i] = 0.0f; }
    }
#undef BEND
#undef ONE
    v->p = q, v->m = last;
    const float keep = less * v->d;
    /* a loop for each of the eight: there is no time to ask which at every sample */
#define RUN(what) { for (i = 0; i < BLK; i++, g += dg) { \
        float y, p = pp[i], w = sx_adv(&v->w, dw), e; \
        what; \
        y += ex[i] - y * keep; \
        if (pulse) e = w < 0.55f ? 1.0f - w * (1.0f / 0.55f) : 0.0f, v->env += (e * e - v->env) * 0.02f, y *= v->env * 1.4f;      /* (about a ms: no click) */ \
        else if (shake) y *= 0.8f + 0.2f * fm_sin_turns(w); \
        x[i] = y * g; } break; }
    switch (way) {
    case W_SINE: RUN(y = ga * W1(p));
    case W_TRI: RUN(y = ga * W2(p));
    case W_SAW: RUN(W3(y, HALF(p)); y *= ga);
    case W_SQR: RUN(y = ga * (HALF(p) - sx_saw(p, ds[i])));
    case 4u + W_SINE: RUN(y = ga * W1(p) + gb * W2(p));
    case 4u + W_TRI: RUN(W3(y, HALF(p)); y = ga * W2(p) + gb * y);
    case 4u + W_SAW: RUN(float z = HALF(p); W3(y, z); y = ga * y + gb * (z - sx_saw(p, ds[i])));
    default: RUN(y = ga * (HALF(p) - sx_saw(p, ds[i])) + gb * W1(p));
    }
}
#undef RUN
#undef W1
#undef W2
#undef W3
#undef HALF
static float whole(float n) { return fm_floorf(n * 0.5f + 0.5f) * 2.0f; }
static struct msl up_v[3], over_v[3];
static float up_key[3], up_n[3];
static const float UP_F[3] = {146.8f, 587.3f, 293.7f}, DOWN_F[3] = {330.0f, 1318.5f, 659.3f};
static void up_run(uint32_t s, float *l, float *r, float *send)         /* on its way up: its key's note, and higher as it climbs */
{
    const uint32_t c = bs_f[s].col % 3u;
    const float k = (float)(int32_t)bs_f[s].chg * (1.0f / 255.0f), n = bs_f[s].chg ? (up_n[s] = up_key[s] + 12.0f * k) : up_n[s];         /* (let go: it rings on where it was) */
    float x[BLK], pl, pr;
    uint32_t i;
    PLAT_FAR(msl_run)(&up_v[s], bs_mo[s], bs_f[s].al, c, UP_F[c] * fm_exp2f(n * (1.0f / 12.0f)), 0.0f, en[s].lv, 0.60f * en[s].lv * side_gain(s, 0.25f), x);      /* as loud, and as bright, as the envelope says */
    pan_of(bs_f[s].x, &pl, &pr);
    for (i = 0; i < BLK; i++) l[i] += x[i] * pl, r[i] += x[i] * pr, send[i] += x[i] * 0.04f;     /* (nearly dry: a climbing note and its own echo cancel in turns, and the envelope is not heard) */
}

/* ---- a throw: the air it moves, and a line across it */
static struct { float t, dur, pow; uint8_t on; struct sx_svf f; } wh[3];
static struct { float t, dur, pow, x0, x1; uint8_t on; } bm[3];
static float over_x(uint32_t s) { return bs_three ? (bs_f[s].x < 0.5f ? 0.0f : 1.0f) : bs_f[s ? 0 : 1].x; }      /* where a throw goes, by ear */
static void whoosh_run(uint32_t s, float *l, float *r, float *send)
{
    float u, e, pl, pr, g, x;
    uint32_t i;
    if (!wh[s].on) return;
    u = wh[s].t / wh[s].dur;
    if (u >= 1.0f) { wh[s].on = 0; return; }
    e = fm_sin_turns(0.5f * u * u);
    sx_svf_set(&wh[s].f, sx_mix(600.0f, 2600.0f, e) * (1.3f - 0.006f * (float)bs_f[s].body[0]), 0.42f);
    pan_of(sx_mix(bs_f[s].x, over_x(s), u), &pl, &pr);
    g = e * e * (0.5f + 0.5f * wh[s].pow) * 0.45f * side_gain(s, 0.25f);
    for (i = 0; i < BLK; i++) x = sx_svf_run(&wh[s].f, sx_rnd(), 0) * g, l[i] += x * pl, r[i] += x * pr, send[i] += x * 0.2f;
    wh[s].t += CDT * bs_warp;
}
static void beam_run(uint32_t s, float *l, float *r, float *send)       /* over the edge: an octave up, sliding or in three steps */
{
    const uint32_t c = bs_f[s].col % 3u;
    float u = bm[s].on ? bm[s].t / bm[s].dur : 1.0f, n, pl, pr, x[BLK];
    uint32_t i;
    if (u >= 1.0f) bm[s].on = 0, u = 1.0f;
    n = c == 1u ? (u < 0.33f ? 0.0f : u < 0.66f ? 5.0f : 12.0f) : 12.0f * u;
    PLAT_FAR(msl_run)(&over_v[s], bs_mo[s], bs_f[s].al, c, UP_F[c] * 1.5f * fm_exp2f(n * (1.0f / 12.0f)), 20.0f, 0.7f, bm[s].on ? (0.20f + 0.22f * bm[s].pow) * (1.0f - u * u) * side_gain(s, 0.25f) : 0.0f, x);
    pan_of(sx_mix(bm[s].x0, bm[s].x1, u), &pl, &pr);
    for (i = 0; i < BLK; i++) l[i] += x[i] * pl, r[i] += x[i] * pr, send[i] += x[i] * 0.4f;
    bm[s].t += CDT * bs_warp;
}

/* ---- the room */
static struct { float p[3], env, bt, w; struct sx_svf f, wf; } ar;
static HOT void arena_run(float *l, float *r)
{
    float low = 1.0f - (float)bs_f[0].hp * 0.01f, to = bs_fight ? 0.055f + 0.05f * low : 0.022f, e;
    uint32_t i;
    ar.env += (to * bs_duck - ar.env) * 0.004f;
    sx_adv(&ar.w, CDT * 0.07f);
    sx_svf_set(&ar.f, 90.0f + 160.0f * low + 40.0f * fm_sin_turns(ar.w), 0.7f), sx_svf_set(&ar.wf, 420.0f + 260.0f * fm_sin_turns(ar.w), 0.5f);
    ar.bt += ((bs_fight && bs_f[0].hp ? 0.24f + 5.5f * low * low : 0.24f) - ar.bt) * 0.002f;      /* few left: the two low waves drift apart and beat faster */
    e = 36.71f + ar.bt;
    for (i = 0; i < BLK; i++) {
        float lo, x = sx_saw(sx_adv(&ar.p[0], 36.71f / SR), 36.71f / SR) + sx_saw(sx_adv(&ar.p[1], e / SR), e / SR) + 0.6f * sx_saw(sx_adv(&ar.p[2], 55.2f / SR), 55.2f / SR);
        (void)sx_svf_run(&ar.f, x, &lo);
        lo = lo * ar.env * 1.6f;
        x = sx_svf_run(&ar.wf, sx_rnd(), 0) * ar.env * 0.4f;
        l[i] += lo + x, r[i] += lo - x * 0.6f;
    }
}

/* ---- what comes down, in the voice of who sent it: sinking as it nears, trembling (or pulsing) faster */
static struct { struct msl v; uint8_t id, who; } fv[NFALL];
static void fall_run(float *l, float *r, float *send)
{
    float x[BLK], pl, pr;
    uint32_t k, i;
    for (k = 0; k < NFALL; k++) {
        const uint32_t id = bs_fall[k].id, who = fv[k].who % 3u, c = bs_f[who].col % 3u;
        const float y = bs_fall[k].y, n = (c == 1u ? -14.0f : -20.0f) * y + 2.0f * (float)(int32_t)(id % 5u);
        float to = id ? (0.045f + 0.15f * y * y) * (0.4f + 0.6f * bs_duck) : 0.0f;
        if (bs_tight > 0.0f && k > 1u) to = 0.0f;                 /* (the two lowest are enough) */
        if (id != fv[k].id) {                    /* (out, then in again as the next one) */
            to = 0.0f;
            if (fv[k].v.a < 0.002f) fv[k].id = (uint8_t)id, fv[k].who = bs_fall[k].who, fv[k].v.f = 0.0f;
        }
        PLAT_FAR(msl_run)(&fv[k].v, bs_mo[who], bs_f[who].al, c, DOWN_F[c] * fm_exp2f((c == 1u ? whole(n) : n) * (1.0f / 12.0f)), 5.0f + 17.0f * y * y, 0.4f + 0.3f * y, to, x);
        if (fv[k].v.a <= 0.0f) continue;
        pan_of(bs_fall[k].x, &pl, &pr);
        for (i = 0; i < BLK; i++) l[i] += x[i] * pl, r[i] += x[i] * pr, send[i] += x[i] * 0.35f;
    }
}
#ifdef PLAT_WEB                                  /* the page's table: one missile by itself, up, over and down */
static struct { struct msl v; float t; uint8_t on, col, mo; } dm;
static void demo_run(float *l, float *r, float *send)
{
    const uint32_t c = dm.col % 3u;
    float u = dm.t, y = fm_clampf((u - 1.25f) / 1.6f, 0.0f, 1.0f), k = fm_minf(u / 0.95f, 1.0f), n, x[BLK];
    uint32_t i;
    if (!dm.on && dm.v.a <= 0.0f) return;
    if (u > 2.85f) dm.on = 0;
    n = u < 1.1f ? 12.0f * k : (c == 1u ? -14.0f : -20.0f) * y;
    PLAT_FAR(msl_run)(&dm.v, mo_f(dm.mo), 0u, c, (u < 1.1f ? UP_F[c] : DOWN_F[c]) * fm_exp2f((c == 1u ? whole(n) : n) * (1.0f / 12.0f)), u < 1.1f ? 8.0f + 12.0f * k : 5.0f + 17.0f * y * y, u < 1.1f ? 0.15f + 0.6f * k : 0.42f + 0.3f * y, !dm.on || (u > 0.95f && u < 1.25f) ? 0.0f : u < 1.1f ? 0.17f + 0.10f * k : 0.045f + 0.15f * y * y, x);
    for (i = 0; i < BLK; i++) l[i] += x[i] * 0.7f, r[i] += x[i] * 0.7f, send[i] += x[i] * 0.3f;
    dm.t += CDT;
}
#endif
static void at(const struct bs_ev *e, int mo, float semis) { hx_mo = mo, hx_x = (float)e->c * (1.0f / 255.0f), hx_tune = fm_exp2f(semis * (1.0f / 12.0f)); }
static void at_body(void) { hx_mo = -1, hx_x = -1.0f, hx_tune = 1.0f; }
static void bs_on(const struct bs_ev *e)
{
    uint32_t s = e->side % 3u, mv = e->mv & 3u;
    struct matter *v = &mt[s];
    float p = (float)e->a * (1.0f / 255.0f), key = (float)(int32_t)e->b - 13.0f;                 /* the 27 keys are its notes */
    switch (e->ev) {
    case SE_RISE: up_key[s] = up_n[s] = key, en[s].t = en[s].tap = 0.0f, mt_go(v, A_RISE, 1.0f, p, key); break;
    case SE_BURST:                               /* a shot let go: at the key's own pitch, wider the higher it got */
        at(e, -1, key), hit_new(s, HK_HIT, mv, 0.35f + 0.45f * p, 0), at_body();
        mt_go(v, A_BURST, 0.20f + 0.16f * p, 0.3f + 0.6f * p, key), bs_duck = fm_minf(bs_duck, 0.6f);
        break;
    case SE_KILL: at(e, e->mv, 0.0f), hit_new(s, HK_HIT, e->b & 1u ? MV_CRUSH : MV_SLICE, 0.1f + 0.4f * p, e->b), at_body(); break;   /* a chain climbs in whole tones */
    case SE_LOST:
        at(e, -1, -5.0f), hit_new(s, HK_HIT, MV_DROP, 1.0f, 0), at_body();
        mt_go(v, A_LOST, 0.75f, 1.0f, 0.0f), bs_duck = fm_minf(bs_duck, 0.2f);
        break;
    case SE_GROW: mt_go(v, A_GROW, 0.6f, 0.6f, 0.0f); break;
    case SE_THROW:
        mt_go(v, A_THROW, 0.70f * (0.8f + 0.4f * p), p, 0.0f);
        wh[s].on = 1, wh[s].t = 0.0f, wh[s].dur = 0.30f, wh[s].pow = p;
        bm[s].on = 1, bm[s].t = 0.0f, bm[s].dur = 0.55f, bm[s].pow = p, bm[s].x0 = bs_f[s].x, bm[s].x1 = over_x(s);
        break;
    case SE_SHOW: mt_go(v, A_SHOW, 1.5f + 0.005f * (float)bs_f[s].body[0], 1.0f, 0.0f); break;
    case SE_OUT: v->a = A_REST, mt_go(v, A_OUT, 2.0f, 1.0f, 0.0f); break;
    case SE_JOIN: v->a = A_REST, mt_go(v, A_JOIN, 2.6f, 1.0f, 0.0f); break;
    case SE_TAP:                                 /* a note of the wave as it is set: up, down, held a little, let go. mv: the wave is being turned, the note stays on through it */
        if (mv && en[s].tap > 0.0f) { en[s].tap = fm_maxf(en[s].tap, 450.0f); break; }
        up_key[s] = up_n[s] = 0.0f, en[s].t = 0.0f, en[s].tap = env_a(bs_f[s].body[0]) + env_d(bs_f[s].body[1]) + 220.0f, mt_go(v, A_TAP, 0.6f, 0.25f, 0.0f);
        break;
    case SE_BELL: hit_new(s, HK_BELL, 0, 1.0f, 0); break;
    default: break;
    }
}
static void bs_init(void)
{
    uint32_t i;
    sx_init(), memset(mt, 0, sizeof mt), memset(hits, 0, sizeof hits), memset(gr, 0, sizeof gr), memset(wh, 0, sizeof wh), memset(bm, 0, sizeof bm), memset(fv, 0, sizeof fv), memset(up_v, 0, sizeof up_v), memset(over_v, 0, sizeof over_v), memset(mt_str, 0, sizeof mt_str), memset(en, 0, sizeof en);
    for (i = 0; i < 3u; i++) mt[i].str = &mt_str[i], sx_fold_init(&mt[i].fold), mt[i].str->len = 200.0f, mt[i].dur = 1.0f, mt[i].damp = 1.0f, bs_f[i].hp = 100, bs_f[i].col = (uint8_t)i, bs_f[i].x = i ? 0.75f : 0.25f;
}
/* the grains, the room, and all of it within -1..1 */
static HOT void mix_run(float *l, float *r, float *send)
{
    uint32_t i, s;
    for (s = 0; s < NGR; s++) {
        struct grain *q = &gr[s];
        if (q->a < 0.0006f) continue;
        for (i = 0; i < BLK; i++) {
            float x = fm_sin_turns(sx_adv(&q->p, q->f * bs_warp)) * q->a;
            q->a *= q->k, l[i] += x * q->l, r[i] += x * q->r, send[i] += x * 0.3f;
        }
    }
    for (i = 0; i < BLK; i++) {
        float a, b;
        rv_run(send[i], &a, &b);
        l[i] = sx_tanh((l[i] + a * 0.55f) * 1.05f), r[i] = sx_tanh((r[i] + b * 0.55f) * 1.05f);
    }
}
static float bs_hold;
/* a control block, stereo, within -1..1 */
static void bs_run(float *l, float *r)
{
    float v[BLK], send[BLK], pl, pr, g;
    uint32_t i, s;
    for (; bs_q.r != bs_q.w; bs_q.r++) bs_on(&bs_q.q[bs_q.r % 64u]);
    if (bs_slow_ms) bs_hold = (float)(int32_t)bs_slow_ms * 0.001f, bs_slow_ms = 0;
    if (bs_hold > 0.0f) bs_hold -= CDT;
    bs_warp += ((bs_hold > 0.0f ? 0.42f : 1.0f) - bs_warp) * 0.012f;
    bs_duck += (1.0f - bs_duck) * 0.0045f;
    for (i = 0; i < BLK; i++) l[i] = r[i] = send[i] = 0.0f;
    PLAT_FAR(arena_run)(l, r);
    for (s = 0; s < 3u; s++) en_run(s), mo_go(&bs_mo[s], bs_f[s].mo, 0.03f);     /* (24 ms: no step is heard) */
    for (s = 0; s < 3u; s++) {
        if ((!bs_f[s].on || (s && bs_three)) && mt[s].a0 < 0.0005f && mt[s].lvl < 0.0005f && mt[s].a == A_REST) {
            bs_open[s] = 0.0f;
            if (bs_f[s].on) whoosh_run(s, l, r, send), up_run(s, l, r, send), beam_run(s, l, r, send);
            continue;
        }
        PLAT_FAR(mt_run)(&mt[s], s, v);
        pan_of(bs_f[s].x, &pl, &pr), g = 0.62f * side_gain(s, 0.13f) * (mt[s].a == A_LOST || mt[s].a == A_OUT ? 1.0f : 0.45f + 0.55f * bs_duck);
        for (i = 0; i < BLK; i++) l[i] += v[i] * g * pl, r[i] += v[i] * g * pr, send[i] += v[i] * g * 0.16f;
        whoosh_run(s, l, r, send), up_run(s, l, r, send), beam_run(s, l, r, send);
    }
    fall_run(l, r, send);
#ifdef PLAT_WEB
    demo_run(l, r, send);
#endif
    if (bs_tight > 0.0f) {                       /* short of time: the last blow whole, those before it let go, quickly */
        struct hit *q = 0;
        bs_tight -= CDT;
        for (i = 0; i < NHIT; i++) if (hits[i].on && (!q || hits[i].t < q->t)) q = &hits[i];
        for (i = 0; i < NHIT; i++) if (hits[i].on && &hits[i] != q) { hits[i].gain *= bs_three ? 0.70f : 0.86f; if (hits[i].gain < 0.002f) hits[i].on = 0; }
    }
    for (i = 0; i < NHIT; i++) if (hits[i].on) PLAT_FAR(hit_run)(&hits[i], l, r, send, bs_tight > 0.0f ? 4u : NMOD);
    PLAT_FAR(mix_run)(l, r, send);
    bs_shake *= 0.985f;
}
