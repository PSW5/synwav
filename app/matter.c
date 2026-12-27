/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNWAV's sound since 0.4: matter, and nothing that lives. A material is a body of five resonances (surge.c's SVFs, left to
 * ring) that is struck, rubbed, or left alone; what differs is where the five lie, how long they ring and what rubs them:
 * STONE grinds, DEEP is a hollow with a standing tone in it, SHELL is scraped over a comb, STEEL is bowed. No vowels, no
 * breath, no sliding voice: a pitch moves only because the shot is higher, or in steps. Nothing is sampled.
 * Side 0 is this unit's, 1 and 2 the others'. Events come from the main loop through a ring (bs_put). blow.c: the blows. */
/* what runs all the time runs from RAM, with all it calls inside it: three players' sound is more than the flash's cache can
 * keep up with (plat.h PLAT_RAM_CODE; called with PLAT_FAR) */
#define HOT PLAT_RAM_CODE __attribute__((flatten, noinline))
#define BLK 32u                                   /* the control block: 0.73 ms */
#define BLKF 32.0f
#define CDT (BLKF / SR)
enum { SP_STONE, SP_DEEP, SP_SHELL, SP_STEEL, NSP };
/* what a player chooses (since 0.10) is a wave; each has the body that sounds most like it: SINE the hollow with its one
 * standing tone, TRI the stone, SAW the bowed plate (a bow sticks and slips: a saw), SQR the comb's even teeth */
enum { W_SINE, W_TRI, W_SAW, W_SQR };
static const uint8_t BODY_OF[5] = {SP_DEEP, SP_STONE, SP_STEEL, SP_SHELL, 4};
static const float WAVE_TONE[4] = {0.15f, 0.40f, 0.85f, 0.65f};
/* since 0.17 it may stand anywhere between two of them. The four lie in a ring, MO_STEP steps from one to the next (0 SINE,
 * 16 TRI, 32 SAW, 48 SQR, and on to SINE), and all that a wave is lies as far between its two: what is heard, the line behind
 * a shot, the form. As a number it is 0..4, a whole one for a wave by itself */
#define MO_STEP 16u
#define MO_N (4u * MO_STEP)
#define MO_NOBODY MO_N                           /* (what is eaten was nobody's) */
struct morph { uint32_t a, b; float t; };        /* so far (0..1) from wave a to wave b */
static struct morph mo_at(float v)
{
    struct morph m;
    m.a = (uint32_t)(int32_t)v, m.t = v - (float)(int32_t)m.a, m.a &= 3u, m.b = (m.a + 1u) & 3u;
    return m;
}
static float mo_f(uint32_t mo) { return (float)(int32_t)(mo % MO_N) * (1.0f / (float)MO_STEP); }
static void mo_go(float *v, uint32_t mo, float k)                                /* there by the shorter way round, a part k of what is left at a time */
{
    float d = mo_f(mo) - *v;
    if (d > 2.0f) d -= 4.0f; else if (d < -2.0f) d += 4.0f;
    if (fm_fabsf(d) < 0.002f) { *v = mo_f(mo); return; }
    *v += d * k;
    if (*v < 0.0f) *v += 4.0f;
    if (*v >= 4.0f) *v -= 4.0f;
}
/* since 0.23 a wave may be bent by sines before it is heard: FM, the wave the carrier (ALGORITHM). Six ways to connect them, 0: none.
 * All run on the carrier's own phase, counted over two of its turns (u, 0..1), so each note begins alike and what is drawn is what
 * is heard. How far they bend it goes with the envelope */
#define AL_N 7u
static const float AL_DEEP[AL_N] = {0.0f, 0.30f, 0.26f, 0.26f, 0.22f, 0.17f, 0.30f};     /* turns, on a smooth wave */
static const float AL_JUMP[AL_N] = {0.0f, 0.14f, 0.072f, 0.040f, 0.055f, 0.042f, 0.20f}; /* on one that jumps: never so far that its phase runs back (the jump would come twice, and alias) */
static const float AL_TOP[AL_N] = {1.0f, 1.0f, 2.0f, 4.0f, 5.0f, 3.5f, 1.0f};            /* the highest of them, times the note */
static inline __attribute__((always_inline)) float al_pm(uint32_t al, float u)
{
    switch (al) {
    case 1: return fm_sin_turns(2.0f * u);
    case 2: return fm_sin_turns(4.0f * u);
    case 3: return fm_sin_turns(4.0f * u + 0.12f * fm_sin_turns(6.0f * u));
    case 4: return 0.6f * fm_sin_turns(2.0f * u) + 0.4f * fm_sin_turns(10.0f * u);
    case 5: return fm_sin_turns(7.0f * u);
    case 6: return 0.8f * fm_sin_turns(u) + 0.2f * fm_sin_turns(3.0f * u);
    default: return 0.0f;
    }
}
static inline __attribute__((always_inline)) float al_jump(struct morph m) { return fm_minf(4.0f * ((m.a >= W_SAW ? 1.0f - m.t : 0.0f) + (m.b >= W_SAW ? m.t : 0.0f)), 1.0f); }      /* does it jump, 0..1 */
static inline __attribute__((always_inline)) float al_top(uint32_t al, float hz) { return fm_minf(1.0f, 3600.0f / (hz * AL_TOP[al] + 1.0f)); }      /* less for a high note */
static inline __attribute__((always_inline)) float al_deep(uint32_t al, struct morph m, float hz) { return sx_mix(AL_DEEP[al], AL_JUMP[al], al_jump(m)) * al_top(al, hz); }
/* what cannot be bent far has a sine beside it that is, as much as the envelope says: so much of the wave gives way, so much sine */
#define AL_LESS 0.55f
#define AL_SINE 0.62f
enum { MV_DROP, MV_SLICE, MV_CRUSH, MV_RUN, NMV };
enum { SE_RISE, SE_BURST, SE_KILL, SE_LOST, SE_GROW, SE_THROW, SE_SHOW, SE_TAP, SE_OUT, SE_JOIN, SE_BELL };
struct bs_ev { uint8_t side, ev, mv, a, b, c; }; /* a: power, b: key or chain (0..255) */
static struct { struct bs_ev q[64]; volatile uint32_t r, w; } bs_q;
static void bs_put3(uint32_t side, uint32_t ev, uint32_t mv, uint32_t a, uint32_t b, uint32_t c)       /* c: where, 0 left .. 255 right */
{
    struct bs_ev *e = &bs_q.q[bs_q.w % 64u];
    if (bs_q.w - bs_q.r >= 64u) return;
    e->side = (uint8_t)side, e->ev = (uint8_t)ev, e->mv = (uint8_t)mv, e->a = (uint8_t)a, e->b = (uint8_t)b, e->c = (uint8_t)c;
    __asm__ volatile("" ::: "memory");
    bs_q.w++;
}
static void bs_put(uint32_t side, uint32_t ev, uint32_t mv, uint32_t a, uint32_t b) { bs_put3(side, ev, mv, a, b, 128u); }
#define NFALL 4u
static volatile struct { uint8_t id, who; float x, y; } bs_fall[NFALL];            /* what is coming down: 0 the top .. 1 the ground */
/* what the main loop keeps up to date */
static volatile struct { uint8_t mo, al, body[4], hp, chg, gate, on, col; float x; } bs_f[3];   /* body: ATTACK DECAY SUSTAIN RELEASE, 0..100; gate: a shot is held; x: 0 left .. 1 right; col: whose, 0, 1 or 2 */
static volatile uint8_t bs_three;                /* a match of three: a throw goes off to one side */
static volatile float bs_tight;                 /* seconds left of saving time: the last half took too long (the FM-1 only) */
static volatile uint8_t bs_split, bs_fight;      /* the other's sounds left to the other unit; a round is on */
static volatile uint32_t bs_slow_ms;             /* slow motion asked for */
static volatile float bs_open[3], bs_shake;      /* back to the picture: how loud a material is, how the ground shakes */

/* ---- the envelope (since 0.10). One and the same for what is heard, what is drawn, and how wide a burst opens.
 * Up in a straight line, down to the sustain level and to nothing on a curve. ms in, 0..1 out */
static float env_a(uint32_t v) { float u = (float)(int32_t)v * 0.01f; return 8.0f + 900.0f * u * u; }
static float env_d(uint32_t v) { float u = (float)(int32_t)v * 0.01f; return 30.0f + 900.0f * u * u; }
static float env_r(uint32_t v) { float u = (float)(int32_t)v * 0.01f; return 60.0f + 1100.0f * u * u; }
static float env_lv(uint32_t a, uint32_t d, uint32_t s, float t)              /* while it is held, for t ms */
{
    const float ta = env_a(a), td = env_d(d), sl = (float)(int32_t)s * 0.01f;
    float u;
    if (t < ta) return t / ta;
    u = (t - ta) / td;
    return u < 1.0f ? sl + (1.0f - sl) * (1.0f - u) * (1.0f - u) : sl;
}
static float env_rel(uint32_t r, float from, float t) { float u = 1.0f - t / env_r(r); return u > 0.0f ? from * u * u : 0.0f; }
static struct { float t, rt, from, tap, lv; } en[3];
static void en_run(uint32_t s)                  /* a control block of it. tap: held by nobody, to hear a setting */
{
    const int g = bs_f[s].gate || en[s].tap > 0.0f;
    en[s].t += CDT * 1000.0f, en[s].tap -= CDT * 1000.0f;
    if (g) en[s].lv = en[s].from = env_lv(bs_f[s].body[0], bs_f[s].body[1], bs_f[s].body[2], en[s].t), en[s].rt = 0.0f;
    else en[s].rt += CDT * 1000.0f, en[s].lv = env_rel(bs_f[s].body[3], en[s].from, en[s].rt);
}

/* the five: where they lie (ratios), how long each rings (seconds), how loud */
#define NRES 5u
static const float RS_F[NSP] = {82.0f, 98.0f, 277.0f, 147.0f};
static const float RS_R[NSP][NRES] = {{1.0f, 1.52f, 2.38f, 3.71f, 6.13f}, {1.0f, 1.006f, 2.76f, 3.02f, 5.40f}, {1.0f, 1.86f, 2.59f, 4.37f, 7.31f}, {1.0f, 1.483f, 2.564f, 3.917f, 5.203f}};
static const float RS_T[NSP][NRES] = {{0.30f, 0.22f, 0.15f, 0.09f, 0.05f}, {1.1f, 1.1f, 0.55f, 0.45f, 0.22f}, {0.16f, 0.13f, 0.10f, 0.07f, 0.05f}, {2.6f, 2.2f, 1.7f, 1.2f, 0.8f}};
static const float RS_A[NSP][NRES] = {{1.0f, 0.9f, 0.75f, 0.6f, 0.45f}, {0.8f, 0.8f, 0.45f, 0.35f, 0.2f}, {0.8f, 0.9f, 0.8f, 0.6f, 0.45f}, {0.75f, 0.8f, 0.7f, 0.55f, 0.4f}};
static const float RS_JOIN[NRES] = {1.0f, 1.5f, 2.0f, 3.0f, 4.0f};               /* a round won: the five move to where they agree */

enum { A_REST, A_RISE, A_BURST, A_LOST, A_GROW, A_THROW, A_SHOW, A_TAP, A_OUT, A_JOIN };
struct matter {
    uint32_t a, step; float t, dur, pow, key;    /* what is being done to it */
    float rub, note, join, damp, a0;             /* smoothed: how hard it is rubbed, semitones, how far to RS_JOIN, the hold on it */
    struct sx_svf f[NRES]; float g[NRES], gt[NRES], rk[NRES], kk[NRES];          /* a level for each; what noise and what a tone need to rub it as loud */
    float ph[3], dr[2], ex, exk, tick, snap, dc, lvl, dropa, dropf, dropp;
    struct sx_fm2 fm; struct sx_fold fold; struct sx_str *str;
};
static struct matter mt[3];
static struct sx_str mt_str[3] SX_POOL;
static float bs_warp = 1.0f, bs_duck = 1.0f, bs_mo[3];                   /* bs_mo: the wave as it is heard now, on its way to bs_f's */

static float smooth(float u) { u = fm_clampf(u, 0.0f, 1.0f); return u * u * (3.0f - 2.0f * u); }
static uint32_t inc32(float turns) { return (uint32_t)(int32_t)(fm_minf(turns, 0.49f) * 2147483647.0f) * 2u; }   /* a phase step in 32 bits */

/* a blow: it goes straight into what rings (which: a bit each), and the touch itself is a few ms of noise */
static void mt_strike(struct matter *v, float p, uint32_t which)
{
    uint32_t i;
    for (i = 0; i < NRES; i++) if (which >> i & 1u) v->f[i].s1 += p * (1.0f + 0.15f * sx_rnd());
    v->snap = fm_maxf(v->snap, p * 0.7f);
}
static void mt_go(struct matter *v, uint32_t a, float dur, float pow, float key)
{
    uint32_t i;
    if (v->a == A_OUT && v->t < v->dur && a != A_SHOW) return;                   /* (what is over is over) */
    if (bs_three && v != &mt[0] && (a == A_RISE || a == A_BURST || a == A_GROW)) return;     /* of three, the other two are heard by their missiles: no time for more */
    v->a = a, v->t = 0.0f, v->dur = dur, v->pow = pow, v->key = key, v->step = 0;
    for (i = 0; i < NRES; i++) v->gt[i] = a == A_JOIN ? 0.0f : 1.0f;
}

/* a pitch as a material can take it: STEEL has no in-between, SHELL climbs in twos */
static float mt_note(uint32_t sp, float n, int rise) { return sp == SP_STEEL ? fm_floorf(n + 0.5f) : sp == SP_SHELL && rise ? fm_floorf(n * 0.5f + 0.5f) * 2.0f : n; }
/* one control block of a material, or of what lies between two */
static HOT void mt_run(struct matter *v, uint32_t s, float *out)
{
    const struct morph mo = mo_at(bs_mo[s]);
    const uint32_t sp = BODY_OF[mo.a], sb = BODY_OF[mo.b];
    const float size = 0.5f, hold = (float)bs_f[s].body[3] * 0.01f, tone = sx_mix(WAVE_TONE[mo.a], WAVE_TONE[mo.b], mo.t), chaos = 0.2f;
    float is[NSP] = {0.0f, 0.0f, 0.0f, 0.0f}, ra[NRES], u = v->t / v->dur, rub = 0.0f, n = 0.0f, join = 0.0f, damp = 1.0f, k, f0, dp, rate, da, a1, mix, drv;
    uint32_t i, st, on;
    if (u >= 1.0f && v->a != A_RISE && v->a != A_REST) mt_go(v, A_REST, 1.0f, 0.0f, 0.0f), v->a = A_REST, u = 0.0f;
    switch (v->a) {
    case A_REST: rub = bs_f[s].on && !(s && bs_three) ? 0.05f + 0.025f * fm_sin_turns(v->ph[2]) : 0.0f, sx_adv(&v->ph[2], CDT * 0.11f); break;       /* nearly nothing; of three, the other two lie still: no time for them */
    case A_RISE:                                 /* rubbed harder and tighter the higher the shot is */
        k = (float)(int32_t)bs_f[s].chg * (1.0f / 255.0f), rub = (0.05f + 0.13f * k) * en[s].lv, n = v->key - 4.0f + 15.0f * k;
        if (v->t > 0.1f && !bs_f[s].chg) mt_go(v, A_REST, 1.0f, 0.0f, 0.0f);
        break;
    case A_BURST: if (!v->step) v->step = 1, mt_strike(v, 0.35f + 0.4f * v->pow, 31u); n = v->key, rub = 0.25f * (1.0f - u); break;
    case A_LOST:                                 /* the hardest blow, and a hand on it at once: it does not ring */
        if (!v->step) v->step = 1, mt_strike(v, 1.1f, 31u);
        n = -5.0f, damp = 0.22f, rub = 0.35f * (1.0f - u) * (1.0f - u);
        break;
    case A_GROW:                                 /* a blow backwards: it swells, and is cut */
        rub = 0.95f * u * u * u, n = 7.0f;
        if (!v->step && u > 0.94f) v->step = 1, mt_strike(v, 0.3f, 1u);
        break;
    case A_THROW:                                /* three steps up */
        st = (uint32_t)(int32_t)(u * 3.0f), n = st ? st == 1u ? 5.0f : 12.0f : 0.0f, rub = 0.7f * (1.0f - 0.5f * u);
        if (v->step <= st) v->step = st + 1u, mt_strike(v, 0.35f + 0.25f * v->pow, 31u);
        break;
    case A_SHOW:                                 /* its five, one at a time from the lowest; then all of them, rubbed */
        st = (uint32_t)(int32_t)(u * 9.0f);
        if (v->step <= st && st < NRES) v->step = st + 1u, mt_strike(v, 0.75f, 1u << st);
        rub = u < 0.55f ? 0.0f : 0.95f * fm_sin_turns((u - 0.55f) / 0.9f);
        break;
    case A_TAP: if (!v->step) v->step = 1, mt_strike(v, 0.55f, 31u); rub = 0.4f * fm_sin_turns(u * 0.5f); break;
    case A_OUT:                                  /* the five taken away, the highest first; the lowest is left, and stops */
        if (!v->step) v->step = 1, mt_strike(v, 0.9f, 31u);
        for (i = 0; i < NRES; i++) v->gt[i] = u > 0.18f * (float)(int32_t)(NRES - i) ? 0.0f : 1.0f;
        rub = 0.6f * (1.0f - u);
        break;
    default:                                     /* A_JOIN: they come in one by one, and lie where they agree */
        st = (uint32_t)(int32_t)(u * 8.0f), join = 1.0f, damp = 1.6f, n = 5.0f;
        if (v->step <= st && st < NRES) v->step = st + 1u, v->gt[st] = 1.0f, v->g[st] = 1.0f, mt_strike(v, 0.7f, 1u << st);
        rub = u < 0.6f ? 0.12f : 0.12f + 0.4f * fm_sin_turns((u - 0.6f) / 0.8f);
        break;
    }
    v->t += CDT * bs_warp;
    is[sp] = 1.0f - mo.t, is[sb] = mo.t;    /* (STONE and SHELL are never next to each other: they share ex and tick) */
    on = (is[SP_STONE] > 0.0f ? 1u : 0u) | (is[SP_DEEP] > 0.0f ? 2u : 0u) | (is[SP_SHELL] > 0.0f ? 4u : 0u) | (is[SP_STEEL] > 0.0f ? 8u : 0u);
    n = sx_mix(mt_note(sp, n, v->a == A_RISE), mt_note(sb, n, v->a == A_RISE), mo.t);
    v->rub += (rub - v->rub) * (rub > v->rub ? 0.05f : 0.012f), v->note += (n - v->note) * 0.35f, v->join += (join - v->join) * 0.25f, v->damp += (damp - v->damp) * 0.2f;
    f0 = sx_mix(RS_F[sp], RS_F[sb], mo.t) * fm_exp2f(((0.5f - size) * 16.0f + v->note + sx_drift(&v->dr[0]) * (0.1f + 1.2f * chaos)) * (1.0f / 12.0f)) * (0.5f + 0.5f * bs_warp);
    dp = fm_clampf(f0 / SR, 0.0002f, 0.2f);
    for (i = 0; i < NRES; i++) {
        float r = sx_mix(sx_mix(RS_R[sp][i], RS_R[sb][i], mo.t) * (1.0f + 0.05f * chaos * (float)(int32_t)i * (i & 1u ? 1.0f : -0.6f)), RS_JOIN[i], v->join);
        float hz = fm_minf(f0 * r, 9000.0f), t60 = sx_mix(RS_T[sp][i], RS_T[sb][i], mo.t) * (0.4f + 1.5f * hold) * v->damp;
        k = fm_clampf(2.2f / (hz * t60), 0.0006f, 0.5f), sx_svf_set(&v->f[i], hz, k);
        v->rk[i] = fm_sqrtf(k * SR / (FM_PI * hz)), v->kk[i] = k, v->g[i] += (v->gt[i] - v->g[i]) * 0.02f;
        ra[i] = sx_mix(RS_A[sp][i], RS_A[sb][i], mo.t) * (i > 1u ? 0.55f + 0.9f * tone : 1.0f);
    }
    a1 = v->rub, da = (a1 - v->a0) / BLKF, drv = 0.7f + 1.6f * chaos + 0.6f * v->rub, mix = 0.15f + 0.45f * chaos;
    rate = on & 1u ? 55.0f + 520.0f * v->rub * v->rub : v->rub < 0.2f ? 27.0f : v->rub < 0.5f ? 54.0f : 108.0f;      /* (the comb: slow, twice, four times; no sweep) */
    v->exk = on & 1u ? 0.62f - 0.25f * tone : 0.55f;
    if (on & 4u) v->str->len = fm_clampf(SR / (f0 * 1.86f), 24.0f, 900.0f), v->str->fb = 0.86f + 0.09f * hold, v->str->tone = 0.35f + 0.55f * tone;
    for (i = 0; i < BLK; i++) {
        float nz = sx_rnd(), x = 0.0f, w = 0.0f, y = 0.0f, am = v->a0 + da * (float)(int32_t)i, d = 0.0f, e, p = sx_adv(&v->ph[0], dp), sw = 0.0f;
        uint32_t m;
        if (on & 1u) {                  /* grains let go at no fixed time, each a click; more of them when it is pressed */
            v->tick -= rate / SR * bs_warp, v->ex *= v->exk;
            if (v->tick <= 0.0f) v->tick = 0.25f + 1.5f * fm_fabsf(sx_rnd()), v->ex = (0.35f + 0.65f * nz * nz) * (nz < 0.0f ? -7.0f : 7.0f);
            x += is[SP_STONE] * (v->ex + nz * 0.22f), d += is[SP_STONE] * (4.0f * fm_fabsf(p - 0.5f) - 1.0f) * 0.30f * am;
        }
        if (on & 2u) {                /* a tone standing in a hollow, two of its waves a hair apart; now and then a drop */
            e = sx_fm2(&v->fm, dp, 1.0f, 2.0f, 0.7f / SR, 0.05f + 0.16f * tone, 0.03f + 0.22f * am * chaos, 0.02f + 0.12f * am) * 0.55f + 0.35f * fm_sin_turns(sx_adv(&v->ph[1], dp * 1.006f));
            x += is[SP_DEEP] * nz * 0.75f;
            if ((sx_seed >> 8) % 1000000u < (uint32_t)(int32_t)(40.0f + 260.0f * am)) v->dropa = 0.5f, v->dropf = f0 * (5.0f + 4.0f * nz) / SR, v->dropp = 0.0f;
            v->dropa *= 0.9987f, e += fm_sin_turns(sx_adv(&v->dropp, fm_minf(v->dropf, 0.3f))) * v->dropa, d += is[SP_DEEP] * e;
        }
        if (on & 12u) sw = sx_saw(p, dp);
        if (on & 4u) {               /* an edge over the teeth of a comb: even ticks into a short string */
            v->ex *= v->exk;
            if (sx_adv(&v->tick, rate / SR * bs_warp) < rate / SR * bs_warp) v->ex = 1.6f + 0.8f * chaos * nz;
            e = sx_str(v->str, v->ex * (0.6f + 0.4f * nz)) * 0.55f + (sw - sx_saw(p < 0.5f ? p + 0.5f : p - 0.5f, dp)) * 0.12f * am;
            x += is[SP_SHELL] * (v->ex * 2.6f + nz * 0.10f), d += is[SP_SHELL] * e;
        }
        if (on & 8u) {                               /* a bow: it sticks and slips, at the plate's own lowest */
            w = is[SP_STEEL] * sw, x += is[SP_STEEL] * nz * (0.45f + 0.35f * am), d += w * 0.14f * am;
        }
        v->snap *= 0.985f;
        if (v->snap < 0.0003f) v->snap = 0.0f;
        for (m = 0; m < NRES; m++) y += sx_svf_run(&v->f[m], (x * v->rk[m] + w * v->kk[m]) * am, 0) * v->g[m] * ra[m];
        y += d * am * 0.9f + nz * v->snap * 0.35f;
        y = sx_mix(y, sx_fold(&v->fold, y * drv) * 0.8f, mix * am);
        y = sx_tanh(y * 0.85f);
        v->dc += (y - v->dc) * 0.0025f, y -= v->dc;
        v->lvl += (fm_fabsf(y) > v->lvl ? 0.02f : 0.0008f) * (fm_fabsf(y) - v->lvl);
        out[i] = y;
    }
    v->a0 = a1;
    bs_open[s] = fm_clampf(v->lvl * 3.0f, 0.0f, 1.0f);
}
