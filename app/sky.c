/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNWAV's rules : two skies, one above the other.
 * what comes down flies straight at an even speed, so where a shot meets it is solved, not steered.
 * The ground is six forms in a row. A key sends a shot up its own column. Let go, and it bursts there: the burst eats what
 * it touches, and what it eats bursts too. Held, it leaves by the top of this screen and comes in at the top of the other's,
 * in the same line (the two lie head to head: left is right), and falls. Nothing falls that the other did not send (since
 * 0.5). What was eaten is stored; OCT+ sends the store over at once, side by side.
 * Three (since 0.9) lie in a Y, tops to the middle: the left half of my top edge is the right half of the left one's, and the
 * right half the left half of the right one's, so a column still comes in at 240 - x. When one is out, the two that are left
 * have the whole edge between them again. The middle key goes to whichever of the two has more left.
 * Each unit decides its own sky and nobody else's; a packet has the sender's whole state and its last events, so a lost
 * one costs a moment. The units there are sorted by id: that is their seat, the same on every screen. The lowest seat still
 * there keeps the rounds. Sides are as seen from here: 0 mine, 1 the left (or only) one, 2 the right one. Alone, 1 and 2 are
 * played here, by the machine. Lengths px, times ms.
 * Since 0.10 a key held is a note held: the envelope starts as it goes down. How high the envelope stands when the key is let
 * go is how wide the shot bursts. ATTACK long: slower up, and wider at its peak. DECAY long: wide for longer; short: what is
 * sent breaks in two more often. SUSTAIN high: wide however late, and what is sent falls faster, but it is missed here for
 * longer. RELEASE long: the burst hangs, and the next shot has to wait. */
enum { PH_PICK, PH_INTRO, PH_FIGHT, PH_KO, PH_OVER };
enum { EV_NONE, EV_UP, EV_BURST, EV_KILL, EV_LOST, EV_THROW, EV_GROW, EV_SHOW, EV_TAP, EV_CROSS };
#define EVN 8u
#define ROUND_MS 75000
#define KJ_PORT 20811u
#define KJ_LEN (32u + EVN * 4u)
#define NP 3u
#define EVEN 3u                                  /* K.last_w: nobody */
#define GONE_MS 2500u
#define NC 6u                                    /* cells */
#define NM 24u
#define NS 3u
#define NB 14u
#define NG 8u
#define STORE 8u
#define GROW_COST 4u
#define HIT_Y 197.0f
#define SHOT_Y 190.0f
#define GO_Y 44.0f                               /* the upper end of the health bars (app.c bar): above it a shot goes over, held or not */
#define EDGE_Y -6.0f                             /* past the top: out of here, and in there */
#define AWAY_MS(f) (1500u + (f)->body[2] * 8u)   /* (SUSTAIN) */                            /* one sent over is missed here for so long: three in all, to guard and to send */
/* the sky is 216 px, 12 in from either side (since 0.8: the two health bars stand there): 27 columns of 8, six forms of 36 */
#define SKY_X 12.0f
#define COL_W 8.0f
#define CELL_W 36.0f
static float cell_x(uint32_t c) { return SKY_X + CELL_W * ((float)(int32_t)c + 0.5f); }
static float key_x(uint32_t k) { return SKY_X + COL_W * ((float)(int32_t)k + 0.5f); }
static int32_t x_cell(float x) { return (int32_t)((x - SKY_X) / CELL_W); }
static int32_t x_key(float x) { int32_t k = (int32_t)((x - SKY_X) / COL_W); return k < 0 ? 0 : k > 26 ? 26 : k; }
static uint32_t key_cell(uint32_t k) { uint32_t c = (uint32_t)x_cell(key_x(k)); return c < NC ? c : NC - 1u; }
struct ms { uint8_t on, foe /* whose: side + 1 */, split, taken; float x, y, vx, vy, sx, sy; };
struct shot { uint8_t on /* 1: here, 2: over there */, key; float y; uint32_t t0; };
struct blast { uint8_t on, kind, chain, by; float x, y, age, life, max; };            /* kind 0: ours, 1: what we ate, 2: a hit on us, by whom */
struct ghost { uint8_t on; float x, y, vx, vy, sx, sy; int32_t wait; };
struct side {
    uint8_t mo /* the wave, 0..63 (matter.c) */, al /* what bends it, 0..6 */, hue /* chosen: 1..72 by 5 degrees, 0: never */, body[4], alive, store, ready, on, key, rok_round, chain, chg, agree, gone, fresh, rseq, out;
    struct ms m[NM]; struct shot s[NS]; struct blast b[NB]; struct ghost g[NG];
    struct { uint8_t n, key, seed, half, from; uint32_t at; } q[4];              /* thrown at us, still between the two screens */
    uint32_t env_t0, env_t1; uint8_t env_g, env_i;            /* the newest shot's envelope: from when, let go when; still held; which */
    uint32_t shot_t, chain_t, lost_t[NC], grow_t[NC], kills, id, heard, cpu_t, cpu_rel[NS];
};
static struct side F[NP];
struct ev { uint8_t t, a, b, c; };
static struct {
    uint32_t id, now, tx_t, ph_t, seed, pid[NP]; uint8_t phase, round, linked, seq, hwins[NP], last_w /* seats */, n, me /* my seat */, full; uint16_t left;
    struct ev win[EVN]; struct { uint32_t id, t; } kn[6];     /* who is on the pick screen near here */
    uint32_t n_rx, n_tx, n_bad, n_lost, n_ev; uint8_t said;
} K;
static uint8_t kj_mode;                          /* 0: whoever is on the air, 1: the machine, 2: two of them */
/* how good the machine is (since 0.18): LV1 to LV5, from LV1 when the unit is switched on. A round won against it: one up; lost:
 * one down. LV4 is what it was before. tests/levels.c plays made-up players against each of them */
#define LEVELS 5u
static uint8_t kj_lv;                            /* 0..4 */
static const struct { uint16_t wait, var, rest /* ms: between two things it does, up to so much more, and after sending one over */; uint8_t skip /* % it does not see to */, send /* % it sends one over all the same */, t0, tn /* how many are stored before it throws them */, dec, sus; float off /* s early or late */; } CPU[LEVELS] = {
    {1600, 1400, 6000, 65, 0, 2, 1, 100, 0, 1.00f}, {950, 700, 1900, 30, 8, 3, 2, 100, 0, 0.55f}, {700, 550, 1050, 14, 14, 3, 3, 80, 22, 0.44f}, {420, 380, 350, 0, 22, 3, 5, 50, 50, 0.30f}, {280, 280, 180, 0, 35, 3, 5, 40, 65, 0.18f}};
static int (*kj_send)(const uint8_t *p, uint32_t n);
static uint32_t k_rnd(void) { K.seed = K.seed * 1664525u + 1013904223u; return K.seed >> 16; }
static int32_t k_clamp(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
static int k_after(uint32_t a, uint32_t b) { return (int32_t)(a - b) >= 0; }
static int k_mine(uint32_t s) { return !s || !K.linked; }
static int k_free(void) { return K.phase == PH_FIGHT || K.phase == PH_PICK; }
static uint32_t k_count(uint32_t m) { uint32_t n = 0; for (; m; m &= m - 1u) n++; return n; }
static uint32_t seat(uint32_t s) { return (K.me + s) % K.n; }
static uint32_t side_of(uint32_t st) { return (st % K.n + K.n - K.me) % K.n; }
static float bodyf(const struct side *f, uint32_t i) { return (float)f->body[i] * 0.01f; }
static float shot_v(const struct side *f) { return 190.0f - 65.0f * bodyf(f, 0); }          /* the big burst wide, and rise slowly */
static float burst_r(const struct side *f) { return 22.0f + 12.0f * bodyf(f, 0); }

static float shot_env(const struct side *f, uint32_t ms) { return env_lv(f->body[0], f->body[1], f->body[2], (float)(int32_t)ms); }
static int shot_gone(const struct shot *s) { return K.phase == PH_FIGHT && s->y <= GO_Y; }
static void env_end(struct side *f) { if (f->env_g) f->env_g = 0, f->env_t1 = K.now; }

/* when a shot sent up now, at speed u, is level with a warhead: SHOT_Y - u t = y + vy t. Exact, as both are straight */
static float meet_t(const struct ms *m, float u) { return (SHOT_Y - m->y) / (u + m->vy); }

static void k_event(uint32_t s, uint32_t t, uint32_t a, uint32_t b, uint32_t c);
/* where side s's column goes. half: 1 the left, 2 the right half of its edge is that one's; 0 all of it */
static uint32_t k_to(uint32_t s, uint32_t key, uint32_t *half)
{
    uint32_t l = (s + 1u) % K.n, r = (s + 2u) % K.n, a, b, t;
    *half = 0;
    if (K.n < 3u) return l;
    a = k_count(F[l].alive), b = k_count(F[r].alive);
    if (!a || !b) return a || !b ? l : r;
    t = key == 13u ? b > a : key > 13u;
    *half = 1u + t;
    return t ? r : l;
}
static void k_over(uint32_t s, uint32_t from, uint32_t key, uint32_t i, uint32_t n, uint32_t half, uint32_t seed);
static void k_emit(uint32_t s, uint32_t t, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t i;
    if (!s) {
        for (i = 1; i < EVN; i++) K.win[i - 1u] = K.win[i];
        K.win[EVN - 1u].t = (uint8_t)t, K.win[EVN - 1u].a = (uint8_t)a, K.win[EVN - 1u].b = (uint8_t)b, K.win[EVN - 1u].c = (uint8_t)c;
        K.seq++, K.tx_t = K.now - 1000u;
    }
    k_event(s, t, a, b, c);
}
static float px_of(uint32_t s, float x) { return !s ? x : K.n < 3u ? 240.0f - x : s == 1u ? 0.5f * (240.0f - x) : 240.0f - 0.5f * x; }
static uint32_t x8(uint32_t s, float x) { return (uint32_t)k_clamp((int32_t)(px_of(s, x) * 255.0f / 240.0f), 0, 255); }   /* where it is heard */
/* what an event does here: the sound, and a throw's way across */
static void k_event(uint32_t s, uint32_t t, uint32_t a, uint32_t b, uint32_t c)
{
    struct side *f = &F[s], *o;
    uint32_t i, w;
    switch (t) {
    case EV_UP: f->key = (uint8_t)(a % 27u), bs_put3(s, SE_RISE, 0, 0, a, x8(s, key_x(a % 27u))); break;
    case EV_BURST: bs_put3(s, SE_BURST, (a % 27u) * 4u / 27u, b, a, x8(s, key_x(a % 27u))); break;
    case EV_KILL: bs_put3(s, SE_KILL, a < MO_N ? a : MO_NOBODY, 90u + 18u * (b < 9u ? b : 9u), b, x8(s, (float)(int32_t)c * (240.0f / 255.0f))); break;     /* a: what of, b: how long the chain */
    case EV_LOST: bs_put3(s, SE_LOST, 0, 255, 0, x8(s, cell_x(a % NC))); break;
    case EV_GROW: bs_put3(s, SE_GROW, 0, 160, 0, x8(s, cell_x(a % NC))); break;
    case EV_SHOW: bs_put(s, SE_SHOW, 0, 255, 0); break;
    case EV_TAP: bs_put(s, SE_TAP, a & 1u, 0, 0); break;
    case EV_CROSS:                               /* a: which of the sender's columns, b: to which seat, c: seed */
        bs_put(s, SE_THROW, 0, 40u, 0);
        w = side_of(b);
        if (w != s && k_mine(w) && K.phase == PH_FIGHT) k_over(w, s, a % 27u, 0, 1, 0, c);
        break;
    case EV_THROW:                               /* a: how many, half << 4, to which seat << 6; b: round which of the sender's columns, c: seed */
        w = side_of(a >> 6), i = a >> 4 & 3u, a &= 15u;
        bs_put(s, SE_THROW, 0, 100u + 19u * (a < 8u ? a : 8u), 0);
        if (w == s || !k_mine(w) || K.phase != PH_FIGHT) break;
        for (o = &F[w], w = i, i = 0; i < 4u; i++) if (!o->q[i].n) {
            o->q[i].n = (uint8_t)(a < STORE ? a : STORE), o->q[i].key = (uint8_t)(b % 27u), o->q[i].seed = (uint8_t)c, o->q[i].half = (uint8_t)w, o->q[i].from = (uint8_t)s, o->q[i].at = K.now + 455u;      /* (as long as they take to the edge) */
            break;
        }
        break;
    default: break;
    }
}

/* ---- one sky */
static int near_cell(const struct side *f, uint32_t c, uint32_t alive)            /* the closest cell that is (not) there; -1: none */
{
    int32_t d;
    for (d = 0; d < (int32_t)NC; d++) {
        int32_t a = (int32_t)c - d, b = (int32_t)c + d;
        if (a >= 0 && (f->alive >> a & 1u) == alive) return a;
        if (b < (int32_t)NC && (f->alive >> b & 1u) == alive) return b;
    }
    return -1;
}
static struct ms *warhead(struct side *f, float x, float y, uint32_t cell, float v, uint32_t foe)
{
    uint32_t i;
    int c = near_cell(f, cell, 1);
    float dx, dy, l;
    for (i = 0; i < NM; i++) if (!f->m[i].on) {
        struct ms *m = &f->m[i];
        dx = cell_x(c < 0 ? cell : (uint32_t)c) - x, dy = HIT_Y - y, l = fm_sqrtf(dx * dx + dy * dy);
        memset(m, 0, sizeof *m), m->on = 1, m->foe = (uint8_t)foe, m->x = m->sx = x, m->y = m->sy = y, m->vx = dx / l * v, m->vy = dy / l * v;
        return m;
    }
    return 0;
}
/* the i-th of n sent side by side round a column: where it goes up, and so where it comes down */
static float fan_x(uint32_t key, uint32_t i, uint32_t n, uint32_t half)          /* half an edge: closer together, and all on that half */
{
    float g = half ? 13.0f : 26.0f, w = g * (float)(int32_t)(n - 1u);
    if (n < 2u) return key_x(key);
    return fm_clampf(key_x(key) - 0.5f * w, half == 2u ? 126.0f : SKY_X + 3.0f, (half == 1u ? 114.0f : 237.0f - SKY_X) - w) + g * (float)(int32_t)i;
}
static void k_over(uint32_t s, uint32_t from, uint32_t key, uint32_t i, uint32_t n, uint32_t half, uint32_t seed)      /* s: whose sky it comes into. Straight on, the other way up */
{
    struct side *f = &F[s], *o = &F[from];
    uint32_t k;
    for (k = 0; k < NM; k++) if (!f->m[k].on) {
        struct ms *m = &f->m[k];
        memset(m, 0, sizeof *m), m->on = 1, m->foe = (uint8_t)(from + 1u), m->x = m->sx = 240.0f - fan_x(key, i, n, half), m->y = m->sy = EDGE_Y - 9.0f * (float)(int32_t)i;
        m->vy = 50.0f + 28.0f * bodyf(o, 2) + (float)(int32_t)((K.now - K.ph_t) / 2400u);
        m->split = ((seed * 2654435761u >> 8) + i * 37u) % 100u < (100u - o->body[1]) * 35u / 100u;
        return;
    }
}
static void blast(struct side *f, float x, float y, float max, float life, uint32_t kind, uint32_t chain, uint32_t by)
{
    uint32_t i, w = 0;
    for (i = 0; i < NB; i++) { if (!f->b[i].on) { w = i; break; } if (f->b[i].age / f->b[i].life > f->b[w].age / f->b[w].life) w = i; }
    f->b[w].on = 1, f->b[w].kind = (uint8_t)kind, f->b[w].chain = (uint8_t)chain, f->b[w].by = (uint8_t)by, f->b[w].x = x, f->b[w].y = y, f->b[w].age = 0.0f, f->b[w].life = life, f->b[w].max = max;
}
/* open in a third of its life, then it hangs, and goes to fog; it eats until it is mostly fog */
static float blast_r(const struct blast *b) { float u = b->age / b->life; return b->max * (u < 0.35f ? fm_sin_turns(u / 1.4f) : 1.0f); }
static float blast_s(const struct blast *b) { float u = fm_clampf((b->age / b->life - 0.55f) / 0.45f, 0.0f, 1.0f); return 1.0f - u * u * (3.0f - 2.0f * u); }
static int blast_eats(const struct blast *b) { return b->kind < 2u && b->age < b->life * 0.8f; }

static void kj_key(uint32_t s, uint32_t key, int down)
{
    struct side *f = &F[s];
    uint32_t i, n = 0;
    int gone = 0;
    float r;
    if (!k_free()) return;
    if (down) {
        if (!f->alive) return;                   /* out */
        f->key = (uint8_t)key;
        if (K.now - f->shot_t < 90u + (uint32_t)f->body[3] * 2u) return;          /* (RELEASE: the bursts hang longer, the shots are further apart) */
        for (i = 0; i < NS; i++) if (!f->s[i].on) {
            f->s[i].on = 1, f->s[i].key = (uint8_t)key, f->s[i].y = SHOT_Y, f->s[i].t0 = K.now, f->shot_t = K.now, f->env_t0 = K.now, f->env_g = 1, f->env_i = (uint8_t)i;
            k_emit(s, EV_UP, key, 0, 0);
            return;
        }
        return;
    }
    for (i = 0; i < NS; i++) if (f->s[i].on == 1u && f->s[i].key == key) { if (!shot_gone(&f->s[i])) n = i + 1u; else if (i == f->env_i) gone = 1; }
    if (!n) { if (gone) env_end(f); return; }                                  /* (let go too late to burst: the note ends, the shot flies on) */
    n--, f->s[n].on = 0;
    if (n == f->env_i) env_end(f);
    r = burst_r(f) * (0.45f + 0.55f * shot_env(f, K.now - f->s[n].t0));          /* as wide as the note is loud */
    blast(f, key_x(key), f->s[n].y, r, 560.0f + 0.7f * env_r(f->body[3]), 0, 0, s);
    k_emit(s, EV_BURST, key, (uint32_t)k_clamp((int32_t)(SHOT_Y - f->s[n].y) * 255 / 176, 0, 255), 0);
}
static void kj_throw(uint32_t s)
{
    struct side *f = &F[s];
    uint32_t i, n = f->store, half, to = k_to(s, f->key, &half);
    if (K.phase != PH_FIGHT || !n || !f->alive) return;
    for (i = 0; i < n && i < NG; i++) {
        struct ghost *g = &f->g[i];
        g->on = 1, g->wait = (int32_t)i * 45, g->sx = g->x = fan_x(f->key, i, n, half), g->sy = g->y = SHOT_Y, g->vy = -430.0f, g->vx = 0.0f;
    }
    f->store = 0;
    k_emit(s, EV_THROW, n | half << 4 | seat(to) << 6, f->key, k_rnd() & 255u);
}
static void kj_grow(uint32_t s)
{
    struct side *f = &F[s];
    int c = near_cell(f, key_cell(f->key), 0);
    if (K.phase != PH_FIGHT || f->store < GROW_COST || c < 0 || !f->alive) return;
    f->store = (uint8_t)(f->store - GROW_COST), f->alive |= (uint8_t)(1u << c), f->grow_t[c] = K.now;
    k_emit(s, EV_GROW, (uint32_t)c, 0, 0);
}
static void k_arrive(uint32_t s)                 /* a store thrown over, at the top edge */
{
    struct side *f = &F[s];
    uint32_t i, k;
    for (i = 0; i < 4u; i++) if (f->q[i].n && k_after(K.now, f->q[i].at)) {
        for (k = 0; k < f->q[i].n; k++) k_over(s, f->q[i].from, f->q[i].key, k, f->q[i].n, f->q[i].half, f->q[i].seed);
        f->q[i].n = 0;
    }
}
static void k_kill(uint32_t s, struct ms *m, uint32_t chain)
{
    struct side *f = &F[s];
    uint32_t of = m->foe ? F[m->foe - 1u].mo : MO_NOBODY;
    m->on = 0, chain = chain < 9u ? chain + 1u : 9u;
    blast(f, m->x, m->y, 0.66f * burst_r(f), 560.0f, 1, chain, s);
    f->store = (uint8_t)k_clamp(f->store + (chain > 1u ? 2 : 1), 0, (int32_t)STORE), f->kills++;
    f->chain = (uint8_t)chain, f->chain_t = K.now;
    k_emit(s, EV_KILL, of, chain, (uint32_t)k_clamp((int32_t)(m->x * 255.0f / 240.0f), 0, 255));
}
static void k_sky(uint32_t s, uint32_t ms)
{
    struct side *f = &F[s];
    float dt = (float)(int32_t)ms * 0.001f, u = shot_v(f), hi = SHOT_Y;
    uint32_t i, k, half;
    for (i = 0; i < NS; i++) if (f->s[i].on == 2u) { if (K.phase != PH_FIGHT || K.now - f->s[i].t0 > AWAY_MS(f)) f->s[i].on = 0; }
    else if (f->s[i].on) {
        f->s[i].y -= u * dt;
        if (K.phase == PH_FIGHT) {
            if (f->s[i].y < EDGE_Y) { f->s[i].on = 2, f->s[i].t0 = K.now, k = seat(k_to(s, f->s[i].key, &half)), k_emit(s, EV_CROSS, f->s[i].key, k, k_rnd() & 255u); continue; }
        } else if (f->s[i].y < 14.0f || !k_free()) { if (k_free()) kj_key(s, f->s[i].key, 0); else f->s[i].on = 0; continue; }     /* as high as it goes */
        if (f->s[i].y < hi) hi = f->s[i].y;
    }
    if (f->s[f->env_i].on != 1u) env_end(f);
    f->chg = (uint8_t)k_clamp((int32_t)((SHOT_Y - hi) * 255.0f / 176.0f), 0, 255);
    for (i = 0; i < NG; i++) if (f->g[i].on) {
        struct ghost *g = &f->g[i];
        if ((g->wait -= (int32_t)ms) > 0) continue;
        g->x += g->vx * dt, g->y += g->vy * dt;
        if (g->y < -8.0f) g->on = 0;
    }
    if (K.phase == PH_FIGHT) k_arrive(s);
    for (i = 0; i < NM; i++) {
        struct ms *m = &f->m[i];
        if (!m->on) continue;
        m->x += m->vx * dt, m->y += m->vy * dt;
        if (m->split && m->y > 62.0f)            /* one is two */
            m->split = 0, (void)warhead(f, m->x, m->y, (uint32_t)k_clamp(x_cell(m->x) + (i & 1u ? 2 : -2), 0, 5), fm_sqrtf(m->vx * m->vx + m->vy * m->vy), m->foe);
        for (k = 0; k < NB && m->on; k++) if (f->b[k].on && blast_eats(&f->b[k])) {
            float dx = m->x - f->b[k].x, dy = m->y - f->b[k].y, r = blast_r(&f->b[k]) + 3.0f;
            if (dx * dx + dy * dy <= r * r) k_kill(s, m, f->b[k].chain);
        }
        if (m->on && m->y >= HIT_Y) {
            int32_t c = k_clamp(x_cell(m->x), 0, (int32_t)NC - 1);
            m->on = 0, blast(f, m->x, m->y + 4.0f, 30.0f, 900.0f, 2, 0, m->foe ? m->foe - 1u : s);
            if (K.phase == PH_FIGHT && (f->alive >> c & 1u)) f->alive &= (uint8_t)~(1u << c), f->lost_t[c] = K.now, k_emit(s, EV_LOST, (uint32_t)c, 0, 0);
        }
    }
    for (i = 0; i < NB; i++) if (f->b[i].on && (f->b[i].age += (float)(int32_t)ms) >= f->b[i].life) f->b[i].on = 0;
}

/* ---- the machine: it solves what is lowest and not yet seen to, and is a little off */
static uint32_t k_at(uint32_t s)                 /* a column that goes over to a form still there, on one of the others */
{
    uint32_t l = (s + 1u) % K.n, half, t = k_rnd() % 26u, w = k_to(s, t < 13u ? t : t + 1u, &half);
    int c = near_cell(&F[w], !half ? k_rnd() % NC : w == l ? 3u + k_rnd() % 3u : k_rnd() % 3u, 1);
    return (uint32_t)k_clamp(x_key(240.0f - cell_x(c < 0 ? 2u : (uint32_t)c)) + (int32_t)(k_rnd() % 3u) - 1, 0, 26);
}
static void k_cpu(uint32_t s)
{
    struct side *f = &F[s];
    uint32_t i, sl, n = 0, fr = 0, key;
    float u = shot_v(f), best = -100.0f, t, off;
    struct ms *m = 0;
    for (i = 0; i < NS; i++) if (f->s[i].on == 1u && k_after(K.now, f->cpu_rel[i])) kj_key(s, f->s[i].key, 0);
    if (K.phase != PH_FIGHT || !f->alive || !k_after(K.now, f->cpu_t)) return;
    f->cpu_t = K.now + CPU[kj_lv].wait + k_rnd() % CPU[kj_lv].var;
    for (i = 0; i < NM; i++) if (f->m[i].on && f->m[i].y > 4.0f) { n++; if (!f->m[i].taken && f->m[i].y > best) best = f->m[i].y, m = &f->m[i]; }
    if (f->store >= GROW_COST && k_count(f->alive) < 4u && k_rnd() % 3u) { kj_grow(s); return; }
    if (f->store >= CPU[kj_lv].t0 + k_rnd() % CPU[kj_lv].tn && n < 5u) { f->key = (uint8_t)k_at(s), kj_throw(s); return; }
    for (sl = 0; sl < NS; sl++) if (!f->s[sl].on) break;
    for (i = 0; i < NS; i++) fr += !f->s[i].on;
    if (fr > 1u && (!m || k_rnd() % 100u < CPU[kj_lv].send)) {                /* send one over; one is kept to guard with */
        kj_key(s, k_at(s), 1), f->cpu_rel[sl] = K.now + 60000u, f->cpu_t += CPU[kj_lv].rest;
        return;
    }
    if (!m || sl == NS || (t = meet_t(m, u)) < 0.05f) return;
    if (k_rnd() % 100u < CPU[kj_lv].skip) { m->taken = 1; return; }
    off = (float)((int32_t)(k_rnd() % 201u) - 100) * 0.01f * CPU[kj_lv].off;
    key = (uint32_t)x_key(m->x + m->vx * t);
    kj_key(s, key, 1);
    if (f->s[sl].on) m->taken = 1, f->cpu_rel[sl] = K.now + (uint32_t)k_clamp((int32_t)((t + off) * 1000.0f), 40, (int32_t)((SHOT_Y - GO_Y - 4.0f) * 1000.0f / u));      /* (never so late that it goes over) */
}

/* ---- the rounds */
static void k_reset(uint32_t s)
{
    struct side *f = &F[s];
    memset(f->m, 0, sizeof f->m), memset(f->s, 0, sizeof f->s), memset(f->b, 0, sizeof f->b), memset(f->g, 0, sizeof f->g), memset(f->q, 0, sizeof f->q);
    memset(f->lost_t, 0, sizeof f->lost_t), memset(f->grow_t, 0, sizeof f->grow_t);
    f->out = 0, f->env_g = 0, f->env_t0 = f->env_t1 = 0;
    f->alive = 63, f->store = 0, f->chain = 0, f->chg = 0, f->key = 13;
}
static void k_phase(uint32_t ph)
{
    uint32_t s;
    K.phase = (uint8_t)ph, K.ph_t = K.now, K.said = 0;
    if (ph == PH_INTRO) {
        for (s = 0; s < NP; s++) k_reset(s);
        F[0].ready = 0;
        if (!K.linked) F[1].ready = F[2].ready = 0;
        k_emit(0, EV_SHOW, 0, 0, 0);
    } else if (ph == PH_FIGHT) {
        bs_put(0, SE_BELL, 0, 0, 0);
        for (s = 0; s < NP; s++) memset(F[s].m, 0, sizeof F[s].m);
    } else if (ph == PH_KO) bs_slow_ms = 1100u;
    else if (ph == PH_PICK) {
        for (s = 0; s < NP; s++) if (k_mine(s)) k_reset(s), F[s].ready = 0;
        memset(K.hwins, 0, sizeof K.hwins), K.round = 0;
    }
}
static int k_keeps(void)                         /* are the rounds ours to keep: nobody there with a lower seat (alone: always) */
{
    uint32_t s;
    if (K.linked) for (s = 1; s < K.n; s++) if (seat(s) < K.me && !F[s].gone) return 0;
    return 1;
}
static uint32_t k_standing(void) { uint32_t s, n = 0; for (s = 0; s < K.n; s++) n += F[s].alive != 0; return n; }
static void k_rounds(void)
{
    uint32_t t = K.now - K.ph_t, s, a, up = 0, top = 0, nt = 0, w = 0;
    switch (K.phase) {
    case PH_PICK:
        for (s = 0; s < K.n; s++) if (!F[s].ready || (s && K.linked && !F[s].agree)) return;
        memset(K.hwins, 0, sizeof K.hwins), K.round++, k_phase(PH_INTRO);
        break;
    case PH_INTRO: if (t > 2600u) k_phase(PH_FIGHT); break;
    case PH_FIGHT:
        for (s = 0; s < K.n; s++) {              /* (one whose packets are not of this round yet still has all six) */
            a = s && K.linked && F[s].gone ? 0u : s && K.linked && !F[s].rok_round ? 6u : k_count(F[s].alive);
            up += a != 0u;
            if (a > top) top = a, nt = 1, w = s; else if (a == top) nt++;
        }
        if (t < 500u || (up > 1u && t < ROUND_MS)) break;
        K.last_w = (uint8_t)(top && nt == 1u ? seat(w) : EVEN);
        if (K.last_w < EVEN) {
            K.hwins[K.last_w]++;
            if (!K.linked) kj_lv = (uint8_t)k_clamp(kj_lv + (K.last_w == seat(0) ? 1 : -1), 0, (int32_t)LEVELS - 1);
        }
        k_phase(PH_KO);
        break;
    case PH_KO:
        if (t < 4200u) break;
        if (K.hwins[0] >= 2u || K.hwins[1] >= 2u || K.hwins[2] >= 2u || K.round % 16u >= (K.n > 2u ? 7u : 5u)) k_phase(PH_OVER);
        else K.round++, k_phase(PH_INTRO);
        break;
    default: if (t > 6000u) k_phase(PH_PICK); break;
    }
}
static void k_ends(void)
{
    uint32_t s, t = K.now - K.ph_t;
    if (K.phase == PH_FIGHT && K.n > 2u && t > 500u && k_standing() > 1u)        /* one is out, and the other two go on */
        for (s = 0; s < K.n; s++) if (!F[s].alive && !F[s].out) F[s].out = 1, bs_put(s, SE_OUT, 0, 255, 0);
    if (K.phase == PH_KO && !(K.said & 1u)) for (K.said |= 1u, s = 0; s < K.n; s++) if (K.last_w != EVEN && seat(s) != K.last_w && !F[s].out) bs_put(s, SE_OUT, 0, 255, 0);
    if (K.phase == PH_KO && t > 1500u && !(K.said & 2u)) for (K.said |= 2u, s = 0; s < K.n; s++) if (K.last_w == seat(s)) bs_put(s, SE_JOIN, 0, 0, 0);
    if (K.phase == PH_INTRO && !K.linked) for (s = 1; s < K.n; s++) if (t > 400u + 700u * s && !(K.said >> s & 1u)) K.said |= (uint8_t)(1u << s), k_emit(s, EV_SHOW, 0, 0, 0);
}

/* ---- the air */
static void k_w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24), p[1] = (uint8_t)(v >> 16), p[2] = (uint8_t)(v >> 8), p[3] = (uint8_t)v; }
static uint32_t k_r32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
/* version 6: 5's bytes, but the wave is a place between two, 0..63, and what was eaten goes by the same (5 and 6 do not hear each other) */
static void k_tx(void)
{
    uint8_t b[KJ_LEN], i;
    const struct side *f = &F[0];
    memset(b, 0, sizeof b);
    b[0] = 'K', b[1] = 'J', b[2] = 6, b[3] = K.seq;
    k_w32(b + 4, K.id);
    if (K.linked) k_w32(b + 8, F[1].id), k_w32(b + 12, K.n > 2u ? F[2].id : 0u);
    b[16] = (uint8_t)(f->mo | f->ready << 7);
    for (i = 0; i < 4u; i++) b[17u + i] = f->body[i];
    b[21] = f->alive, b[22] = f->store, b[23] = f->chg, b[24] = f->key, b[25] = f->hue;
    b[26] = (uint8_t)(K.phase | K.last_w << 4), b[27] = K.round, b[28] = (uint8_t)(K.hwins[0] | K.hwins[1] << 2 | K.hwins[2] << 4), b[29] = f->al;      /* (0 from a unit that does not know of it) */
    for (i = 0; i < EVN; i++) b[32u + 4u * i] = K.win[i].t, b[33u + 4u * i] = K.win[i].a, b[34u + 4u * i] = K.win[i].b, b[35u + 4u * i] = K.win[i].c;
    (void)kj_send(b, sizeof b);
    K.n_tx++, K.tx_t = K.now;
}
/* who is in it: ids, sorted, mine among them. One: alone, against one machine or two */
static void k_party(const uint32_t *id, uint32_t n)
{
    uint32_t s, i;
    memset(K.pid, 0, sizeof K.pid), K.me = 0, K.linked = n > 1u;
    for (i = 0; i < n; i++) { K.pid[i] = id[i]; if (id[i] == K.id) K.me = (uint8_t)i; }
    K.n = (uint8_t)(n > 1u ? n : kj_mode == 2u ? 3u : 2u);
    for (s = 0; s < NP; s++) {
        struct side *f = &F[s];
        k_reset(s), f->ready = f->agree = f->gone = 0, f->fresh = 1, f->heard = K.now, f->on = s < K.n, f->rok_round = 1;
        if (!s) continue;
        f->id = K.linked && s < K.n ? K.pid[seat(s)] : 0u;
        if (!K.linked) f->body[0] = 40, f->body[1] = 50, f->body[2] = 50, f->body[3] = 45;
    }
    k_phase(PH_PICK);
}
static void k_alone(void) { memset(K.kn, 0, sizeof K.kn), k_party(&K.id, 1); }
/* on the pick screen: whoever is heard is in, the lowest three ids if there are more. Every unit works it out the same way */
static void k_roster(void)
{
    uint32_t id[7], n = 1, i, j, t, in = 0;
    id[0] = K.id;
    for (i = 0; i < 6u; i++) if (K.kn[i].id && K.now - K.kn[i].t <= GONE_MS) id[n++] = K.kn[i].id;
    for (i = 1; i < n; i++) for (j = i; j && id[j - 1u] > id[j]; j--) t = id[j], id[j] = id[j - 1u], id[j - 1u] = t;
    if (n > NP) n = NP;
    for (i = 0; i < n; i++) in |= id[i] == K.id;
    K.full = !in;
    if (!in) id[0] = K.id, n = 1;
    if ((n > 1u) == K.linked && (n < 2u || (n == K.n && !memcmp(id, K.pid, n * sizeof id[0])))) return;
    k_party(id, n);
}
static int k_same(uint32_t id, uint32_t a, uint32_t b)           /* is the party that one names ours */
{
    uint32_t i, n = 1u + (a != 0u) + (b != 0u), m = 0;
    for (i = 0; i < K.n; i++) m += K.pid[i] == id || (a && K.pid[i] == a) || (b && K.pid[i] == b);
    return K.linked && n == K.n && m == K.n;
}
static void kj_rx(const uint8_t *p, uint32_t n)
{
    struct side *f;
    uint32_t id, gap, i, ph, s, w;
    if (n != KJ_LEN || p[0] != 'K' || p[1] != 'J' || p[2] != 6u || p[17] > 100u || p[18] > 100u || p[19] > 100u || p[20] > 100u || (p[26] & 15u) > PH_OVER || p[21] > 63u || p[22] > STORE || p[25] > 72u) { K.n_bad++; return; }
    id = k_r32(p + 4), ph = p[26] & 15u;
    if (id == K.id || !id || kj_mode) return;
    for (s = 1; s < K.n; s++) if (K.linked && F[s].id == id) break;
    if (s < K.n || (K.phase == PH_PICK && ph == PH_PICK)) {                       /* (one in a match elsewhere is left alone) */
        for (w = 0, i = 0; i < 6u; i++) {
            if (K.kn[i].id == id) { w = i; break; }
            if (K.kn[i].t < K.kn[w].t) w = i;
        }
        K.kn[w].id = id, K.kn[w].t = K.now;
    }
    if (s >= K.n) return;
    f = &F[s], K.n_rx++;
    f->agree = (uint8_t)k_same(id, k_r32(p + 8), k_r32(p + 12));
    if (K.phase != PH_PICK && !f->agree) return;  /* it has left: not heard, and so gone in a while */
    f->heard = K.now, f->gone = 0;
    if (f->fresh) f->fresh = 0, f->rseq = p[3];
    gap = (uint8_t)(p[3] - f->rseq);
    if (gap > 127u) return;                      /* overtaken */
    f->mo = p[16] & (MO_N - 1u), f->hue = p[25], f->ready = p[16] >> 7, f->al = p[29] < AL_N ? p[29] : 0u;
    for (i = 0; i < 4u; i++) f->body[i] = p[17u + i];
    if (gap > EVN) K.n_lost += gap - EVN, gap = EVN;
    f->rseq = p[3];
    if (f->agree && seat(s) < K.me) {            /* the lowest seat that is there keeps the rounds: ours follow */
        for (i = 0, w = 1; i < seat(s); i++) if (!F[side_of(i)].gone) w = 0;
        if (w) {
            K.round = p[27], K.last_w = p[26] >> 4 & 3u;
            if (ph != K.phase) k_phase(ph);
            for (i = 0; i < NP; i++) K.hwins[i] = p[28] >> 2u * i & 3u;
            K.round = p[27];
        }
    }
    for (i = EVN - gap; i < EVN; i++) K.n_ev++, k_event(s, p[32u + 4u * i], p[33u + 4u * i], p[34u + 4u * i], p[35u + 4u * i]);
    f->rok_round = p[27] == K.round && (ph == PH_FIGHT || ph == PH_KO) == (K.phase == PH_FIGHT || K.phase == PH_KO);
    f->chg = p[23], f->key = p[24] % 27u;
    if (f->rok_round) f->alive = p[21], f->store = p[22];
}
static void kj_init(uint32_t id, int (*send)(const uint8_t *, uint32_t))
{
    uint32_t s;
    memset(&K, 0, sizeof K), memset(F, 0, sizeof F);
    K.id = id ? id : 1u, K.seed = id ^ 0x9e3779b9u, K.n = 2, kj_send = send;
    for (s = 0; s < NP; s++) F[s].body[0] = F[s].body[1] = F[s].body[2] = 50, F[s].body[3] = 25;
    F[1].mo = (uint8_t)(MO_STEP * (1u + (id >> 3) % 3u)), F[1].al = (uint8_t)((id >> 7) % AL_N);
    k_alone();
}
static void kj_poll(uint32_t now)                /* every pass of the main loop */
{
    uint32_t ms = now - K.now, s, i, k;
    if (!ms) return;
    if (ms > 50u) ms = 50u;
    K.now = now;
    if (kj_mode) { if (K.linked || K.n != kj_mode + 1u) k_alone(); }
    else if (K.phase == PH_PICK) k_roster();
    if (K.linked && K.phase != PH_PICK) {        /* one that went away is out of this match, unless it is heard again; the rest go on */
        for (s = 1, k = 0; s < K.n; s++) { if (now - F[s].heard > GONE_MS) F[s].gone = 1, F[s].alive = 0; k += F[s].gone; }
        if (k == K.n - 1u) k_alone();
    }
    if (!K.linked) {
        if (K.n != (kj_mode == 2u ? 3u : 2u)) k_alone();
        for (s = 1; s < K.n; s++) {
            F[s].body[1] = CPU[kj_lv].dec, F[s].body[2] = CPU[kj_lv].sus;             /* (what it sends falls slower, and breaks in two less often) */
            if (K.phase == PH_PICK && F[0].ready && !F[s].ready) F[s].mo = (uint8_t)((F[0].mo + MO_STEP * (K.n > 2u ? s : 1u + k_rnd() % 3u)) % MO_N), F[s].al = (uint8_t)(((now >> 4) + 3u * s) % AL_N), F[s].ready = 1;
            k_cpu(s);
        }
    }
    for (s = 0; s < K.n; s++) if (k_mine(s)) k_sky(s, ms);
    if (k_keeps()) k_rounds();
    else if (K.phase == PH_OVER && now - K.ph_t > 7500u) k_phase(PH_PICK);       /* (the one that kept them left first) */
    k_ends();
    if (K.phase == PH_FIGHT) K.left = (uint16_t)k_clamp((ROUND_MS + 999 - (int32_t)(now - K.ph_t)) / 1000, 0, 75);
    else if (K.phase == PH_INTRO) K.left = 75;
    if (!kj_mode && now - K.tx_t >= (K.linked ? (K.phase == PH_FIGHT ? 25u : 60u) : 200u)) k_tx();
    bs_three = K.n > 2u;
    for (s = 0; s < NP; s++) {                   /* to the sound */
        bs_f[s].mo = F[s].mo, bs_f[s].al = F[s].al, bs_f[s].gate = k_mine(s) ? F[s].env_g : F[s].chg != 0u, bs_f[s].hp = (uint8_t)(k_count(F[s].alive) * 100u / NC), bs_f[s].chg = F[s].chg, bs_f[s].col = (uint8_t)(s < K.n ? seat(s) : s), bs_f[s].on = s < K.n && (K.phase != PH_PICK || !s || K.linked);
        for (i = 0; i < 4u; i++) bs_f[s].body[i] = F[s].body[i];
        bs_f[s].x = px_of(s, key_x(F[s].key)) / 240.0f;
    }
    for (k = 0; k < NFALL; k++) {                /* the lowest four are heard falling */
        float best = -1.0f;
        uint32_t w = 0, j, had;
        for (i = 0; i < NM; i++) if (F[0].m[i].on && F[0].m[i].y > best) {
            for (j = 0, had = 0; j < k; j++) had |= bs_fall[j].id == i + 1u;
            if (!had) best = F[0].m[i].y, w = i + 1u;
        }
        bs_fall[k].id = (uint8_t)w;
        if (w) bs_fall[k].x = F[0].m[w - 1u].x / 240.0f, bs_fall[k].y = fm_clampf(best / HIT_Y, 0.0f, 1.0f), bs_fall[k].who = F[0].m[w - 1u].foe ? F[0].m[w - 1u].foe - 1u : 0u;
    }
    bs_fight = K.phase == PH_FIGHT;
}
