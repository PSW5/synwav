/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNWAV's picture: solids on black. Each form (disc, triangle, diamond, square; one to a wave, and since 0.17 all that lies between two) has a run of near hues of its
 * own, laid its own way, so two that touch are told apart by colour and by which is in front: there is no line between them.
 * Round them a halo set in 2 px dots by a 4 x 4 Bayer matrix, and what fades goes to the same dots. When a form of the ground is
 * lost the whole ground lights up, and goes out in those dots, back to where it was hit.
 * A form is worked out a 2 x 2 dot at a time, along an edge a pixel at a time, front to back, and what is covered is left out. */
#define NBALL 72u
#define PAL 6u
#define P_RAIN 4u
#define P_NEW 5u
#define HALO 16.0f
#define VARS 4u
#define RIMS 4u
enum { FM_DISC, FM_TRI, FM_DIAMOND, FM_SQUARE };        /* sine, triangle, saw, square: the form of the wave. A ball's form is in 64ths of the way from one to the next */
struct ball { float x, y, r, fr, tone; uint8_t pal, form, var; };           /* fr, tone: its fog, how far and how thick */
static struct ball fb_b[NBALL];
static uint32_t fb_n;
static uint8_t fb_var;                           /* which run, and which way it lies: set before a form is put */
static const uint8_t PALC[PAL][3] = {{255, 150, 90}, {120, 170, 255}, {240, 140, 190}, {160, 220, 190}, {200, 200, 196}, {255, 255, 252}};
static uint16_t lut[PAL][VARS][32][RIMS];        /* (as they lie on the canvas) */
static uint16_t dot_c[PAL], halo_t[64];
#define C_BG RGB(0, 0, 0)
#define C_LIT RGB(238, 238, 232)                 /* the ground as it is hit */
#define C_INK RGB(238, 238, 232)
#define C_PAPER RGB(12, 12, 12)                  /* on ink */
#define C_SOFT RGB(148, 148, 144)
#define C_PALE RGB(72, 72, 72)
#define C_ACC RGB(255, 84, 24)                   /* the one loud colour: what to look at now */
static uint32_t c8(float v) { return (uint32_t)(int32_t)fm_clampf(v, 0.0f, 255.0f); }
/* 0 to 2 are the players', made from a hue they choose and from their knobs (pal_player). q: four stops, deep to pale;
 * a run takes three of them, in an order of its own */
static void pal_make(uint32_t p, float q[4][3])
{
    static const uint8_t ORD[VARS][3] = {{0, 1, 2}, {3, 2, 1}, {1, 0, 2}, {2, 3, 1}};
    static const float MILK[RIMS] = {0.0f, 0.10f, 0.22f, 0.36f};
    uint32_t v, i, j, m;
    dot_c[p] = swap16(RGB(c8(q[1][0] * 0.84f), c8(q[1][1] * 0.84f), c8(q[1][2] * 0.84f)));
    for (v = 0; v < VARS; v++) for (i = 0; i < 32u; i++) for (m = 0; m < RIMS; m++) {
        float u = (float)(int32_t)i / 15.5f, c[3];
        const float *a = q[ORD[v][u < 1.0f ? 0 : 1]], *b = q[ORD[v][u < 1.0f ? 1 : 2]];
        if (u >= 1.0f) u -= 1.0f;
        u = u * u * (3.0f - 2.0f * u);
        for (j = 0; j < 3u; j++) c[j] = a[j] + (b[j] - a[j]) * u, c[j] += (253.0f - c[j]) * MILK[m];
        lut[p][v][i][m] = swap16(RGB(c8(c[0]), c8(c[1]), c8(c[2])));
    }
}
static void hsl(float h, float s, float l, float *q)             /* h in degrees; q: 0..255 */
{
    float c = (1.0f - fm_fabsf(2.0f * l - 1.0f)) * s, m = l - 0.5f * c;
    uint32_t j;
    for (j = 0; j < 3u; j++) {
        float t = (h + (j == 0u ? 0.0f : j == 1u ? 240.0f : 120.0f)) * (1.0f / 360.0f);
        t = fm_fabsf((t - fm_floorf(t)) * 6.0f - 3.0f) - 1.0f;       /* a trapezium round red, green, blue */
        q[j] = (m + c * fm_clampf(t, 0.0f, 1.0f)) * 255.0f;
    }
}
/* the sound's knobs on the colour: HOLD the saturation, RELEASE the lightness, DECAY how far apart the run's two hues are.
 * None goes so far that a player is grey, black or the other's colour */
#define HUES 72u
#define HUE_DEF 8u                               /* 35 degrees: 0.6's orange */
static float hsl_s(const uint8_t *body) { float u = 1.0f - 0.01f * (float)body[2]; return 1.0f - 0.5f * u * u; }
static float hsl_l(const uint8_t *body) { return 0.56f + 0.0018f * (float)body[3]; }
static void pal_player(uint32_t p, uint32_t hue, const uint8_t *body)
{
    const float h = 5.0f * (float)(int32_t)hue, d = 9.0f + 0.2f * (float)body[1], s = hsl_s(body), l = hsl_l(body);
    float q[4][3];
    hsl(h - d, s, l - 0.03f, q[0]), hsl(h, s, l + 0.03f, q[1]), hsl(h + d, s, l + 0.10f, q[2]), hsl(h + 1.7f * d, s, l + 0.17f, q[3]);
    pal_make(p, q);
}
static uint32_t hue_i(uint32_t v) { return (v ? v - 1u : HUE_DEF - 1u) % HUES; }
/* two too close to tell apart (under 75 degrees): the second goes to the other side of the circle */
static uint32_t hue_apart(uint32_t a, uint32_t b) { uint32_t d = (b + HUES - a) % HUES; return d < 15u || d > HUES - 15u ? (a + HUES / 2u) % HUES : b; }
/* a third: its own if that is far enough from both, else the middle of the wider way round between them */
static uint32_t hue_third(uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t d = (b + HUES - a) % HUES;
    if (hue_apart(a, c) == c && hue_apart(b, c) == c) return c;
    return d > HUES / 2u ? (a + d / 2u) % HUES : (b + (HUES - d) / 2u) % HUES;
}
static void look_init(void)
{
    uint32_t p, i, j;
    for (p = 0; p < PAL; p++) {
        float q[4][3];
        for (i = 0; i < 4u; i++) for (j = 0; j < 3u; j++) q[i][j] = (float)PALC[p][j];
        pal_make(p, q);
    }
    for (i = 0; i < 64u; i++) halo_t[i] = (uint16_t)(int32_t)(256.0f * fm_exp2f(-(float)(int32_t)i * 0.25f / 4.6f) * (1.0f - (float)(int32_t)i / 64.0f));
}
static uint16_t pal_c(uint32_t p) { return swap16(lut[p][0][12][0]); }
/* s: 1 solid .. 0 gone, all fog between */
static void form(float x, float y, float r, float s, uint32_t pal, uint32_t kind)
{
    struct ball *b = &fb_b[fb_n];
    if (fb_n >= NBALL || r < 0.6f || s <= 0.03f) return;
    b->x = x, b->y = y, b->r = r, b->pal = (uint8_t)pal, b->form = (uint8_t)kind, b->fr = b->tone = 0.0f, b->var = r < 9.0f ? 0u : fb_var & 3u;
    if (s < 0.99f) b->r = r * s * (1.5f - 0.5f * s), b->fr = r * (1.35f - 0.25f * s), b->tone = 300.0f * s * (1.3f - 0.5f * s);
    fb_n++;
}
static void ball(float x, float y, float r, float s, uint32_t pal) { form(x, y, r, s, pal, FM_DISC); }
struct cand { float x, dy, r, fr2, tone, rs, m, gx, gy, t, rim, cor; uint8_t pal, a, b, var; };       /* form a, t of the way to form b; rim: how milky; cor: how much of it has corners to go round */
static inline float shape_d(uint32_t form, float r, float dx, float dy)           /* how far from its edge; below 0 inside */
{
    float ax, ay, m;
    if (form == FM_DISC) return fm_sqrtf(dx * dx + dy * dy) - r;
    ax = fm_fabsf(dx), ay = fm_fabsf(dy);
    if (form == FM_TRI) return fm_maxf(ax * 0.86603f - dy * 0.5f, dy) - r * 0.5f;                 /* on its base; r: middle to corner */
    if (form == FM_DIAMOND) return (ax + ay - r) * 0.70711f;
    ax -= r * 0.88f - 2.0f, ay -= r * 0.88f - 2.0f, m = fm_maxf(ax, ay);      /* (corners of 2 px) */
    return (m <= 0.0f || ax <= 0.0f || ay <= 0.0f ? m : fm_sqrtf(ax * ax + ay * ay)) - 2.0f;
}
static inline float form_d(const struct cand *c, float dx, float dy) { float d = shape_d(c->a, c->r, dx, dy); return c->t > 0.0f ? d + (shape_d(c->b, c->r, dx, dy) - d) * c->t : d; }
/* its colour at a point: along its run, milky near the edge on the far side from the light; g: the grain, which hides the steps (0 to 255, by the dot) */
static inline uint16_t form_c(const struct cand *c, float dx, float dy, float d, int32_t g)
{
    float e = 1.0f + d * c->rim * c->rs, side = 0.5f + (0.55f * dx + 0.83f * dy) * c->rs;
    int32_t i = (int32_t)((0.5f + (c->gx * dx + c->gy * dy) * c->rs) * 31.0f + 0.5f) + ((g >> 4 & 7) - 3) / 2, m = 0;
    if (e > 0.0f) m = ((int32_t)(e * (0.25f + 0.75f * side) * 48.0f) + (g >> 4 & 15)) >> 4;
    return lut[c->pal][c->var][i < 0 ? 0 : i > 31 ? 31 : i][m < 0 ? 0 : m > 3 ? 3 : m];
}
/* the envelope, on the ground, in the middle: four parts of one width, A D S R, a thin bar every 4 px. Attack climbs to the end of
 * its part, decay falls from the start of its own, release from the start of the last: the longer it is set, the more bars.
 * Grey: as it is set. In the player's colour: the note that is held now, or was last, up to now, and the bar of now filled from
 * below. Where the note is lower than what was set, the rest stays over it, grey */
#define EV_P 13u                                 /* bars in a part */
#define EV_N (4u * EV_P)
#define EV_X 17u
#define EV_H 48u
static uint8_t ev_on, ev_y, ev_a[EV_N], ev_n[EV_N];      /* how high in a column, px: the set one, the note */
static uint16_t ev_ink;
static uint8_t ev_h(float lv) { return (uint8_t)(2u + 2u * (uint32_t)(int32_t)(22.0f * fm_clampf(lv, 0.0f, 1.0f) + 0.5f)); }      /* (at the least a dot) */
/* the ground: black, and in a match a fine grid of dots, on which what is left of the round stands in large ones */
static uint8_t bg_on;
static uint16_t bg_big[7];                       /* a row of the grid each, bit n: a large dot in the n-th of the eleven columns in the middle */
static inline uint16_t back(uint32_t x, uint32_t y)
{
    static const uint8_t DOT[8] = {0x00, 0x3C, 0x7E, 0x7E, 0x7E, 0x7E, 0x3C, 0x00};
    static const uint16_t bg = (uint16_t)((C_BG & 255) << 8 | C_BG >> 8), pale = (uint16_t)((RGB(52, 52, 52) & 255) << 8 | RGB(52, 52, 52) >> 8), dot = (uint16_t)((RGB(72, 72, 72) & 255) << 8 | RGB(72, 72, 72) >> 8), thin = (uint16_t)((RGB(96, 96, 96) & 255) << 8 | RGB(96, 96, 96) >> 8);
    uint32_t cx, cy, fx, fy;
    if (ev_on && y - ev_y < EV_H && x - EV_X < 4u * EV_N) {
        const uint32_t i = (x - EV_X) >> 2, up = EV_H - 1u - (y - ev_y), n = ev_n[i], a = ev_a[i], from = n ? n + 2u : 0u;
        if (up < (n > a ? n : a)) return (x - EV_X) & 2u ? bg : up < n ? ev_ink : up >= from ? thin : bg;
        if (!bg_on) return bg;
    }
    if (!bg_on || x < 4u || x >= 236u || y < 4u || y >= 236u) return bg;
    x -= 4u, y -= 4u, cx = x >> 3, cy = y >> 3, fx = x & 7u, fy = y & 7u;
    if (cx >= 9u && cx < 20u && cy >= 5u && cy < 12u && bg_big[cy - 5u] >> (cx - 9u) & 1u) return DOT[fy] >> fx & 1u ? pale : bg;
    return fx == 3u && fy == 3u ? dot : bg;
}
static const uint8_t BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
static struct { float x, y, all, out; } fl;      /* the flash: from where; how bright everywhere (256: all of it), less by so much a px */
/* a pixel along an edge: from the front one back until nothing shows through; then laid back to front */
static inline uint16_t point(const struct cand *c, uint32_t n, float x, float oy, uint16_t o, int32_t g)
{
    uint16_t col[4];
    uint8_t al[4];
    uint32_t k = 0;
    while (n-- && k < 4u) {
        const struct cand *e = &c[n];
        float dx = x - e->x, dy = e->dy + oy, d;
        if (dx > e->m || dx < -e->m) continue;
        d = form_d(e, dx, dy);
        if (d >= 0.47f) continue;
        col[k] = form_c(e, dx, dy, fm_minf(d, 0.0f), g);
        if (d <= -0.47f) { o = col[k]; break; }
        al[k++] = (uint8_t)(int32_t)((0.5f - d) * 32.0f);
    }
    while (k--) o = dw_mix(o, swap16(col[k]), al[k]);
    return o;
}
static void field_strip(void)
{
    static const float GD[VARS][2] = {{0.50f, 0.78f}, {0.80f, -0.42f}, {-0.66f, 0.62f}, {-0.45f, -0.80f}};
    static const float RIM[4] = {2.4f, 4.0f, 2.4f, 2.4f}, COR[4] = {0.0f, 1.0f, 1.0f, 0.0f};
    static const uint16_t lit = (uint16_t)((C_LIT & 255) << 8 | C_LIT >> 8);
    struct cand c[NBALL];
    uint32_t y, x, i, n;
    for (y = 0; y < STRIP; y += 2u) {
        const uint32_t ay = (uint32_t)dw_y0 + y;
        uint16_t *p = cv_px + y * 240u;
        const uint8_t *by = BAYER[ay >> 1 & 3u];
        const float cy = (float)(int32_t)ay + 1.0f;
        float lo = 240.0f, hi = 0.0f;
        for (n = 0, i = 0; i < fb_n; i++) {
            const struct ball *b = &fb_b[i];
            float dy = cy - b->y, m = fm_maxf(b->r + HALO, b->fr);
            if (dy > m || dy < -m) continue;
            c[n].x = b->x, c[n].dy = dy, c[n].r = b->r, c[n].fr2 = b->fr * b->fr, c[n].tone = b->tone, c[n].rs = 0.5f / fm_maxf(b->r, 1.0f), c[n].m = m, c[n].gx = GD[b->var][0], c[n].gy = GD[b->var][1];
            c[n].pal = b->pal, c[n].var = b->var, c[n].a = b->form >> 6, c[n].b = (c[n].a + 1u) & 3u, c[n].t = (float)(b->form & 63) * (1.0f / 64.0f);
            c[n].rim = sx_mix(RIM[c[n].a], RIM[c[n].b], c[n].t), c[n].cor = sx_mix(COR[c[n].a], COR[c[n].b], c[n].t), n++;
            lo = fm_minf(lo, b->x - m), hi = fm_maxf(hi, b->x + m);
        }
        for (x = 0; x < 240u; x += 2u) {
            const float fx = (float)(int32_t)x + 1.0f;
            const uint32_t t = by[x >> 1 & 3u] * 16u + 8u;
            const int32_t g = (int32_t)(t >> 4 << 4 | t >> 5);           /* (the steps of a run in the same dots) */
            uint16_t b[4], o;
            float dm = 99.0f, fog = 0.0f;
            uint32_t w = 0, fw = 0, v;
            int edge = 0, in = 0;
            if (fl.all > 0.0f && (fl.all >= 256.0f || fl.all - fl.out * fm_sqrtf((fx - fl.x) * (fx - fl.x) + (cy - fl.y) * (cy - fl.y)) > (float)(int32_t)t)) b[0] = b[1] = b[2] = b[3] = lit;
            else b[0] = back(x, ay), b[1] = back(x + 1u, ay), b[2] = back(x, ay + 1u), b[3] = back(x + 1u, ay + 1u);
            if (fx >= lo && fx <= hi) {
                for (i = n; i--;) {
                    const float dx = fx - c[i].x;
                    float d;
                    if (dx > c[i].m || dx < -c[i].m) continue;
                    if (c[i].fr2 > 0.0f && (d = dx * dx + c[i].dy * c[i].dy) < c[i].fr2) { d = 1.0f - d / c[i].fr2, d *= d * c[i].tone; if (d > fog) fog = d, fw = i; }
                    d = form_d(&c[i], dx, c[i].dy);
                    if (d < 1.3f) edge |= d > -1.3f;
                    if (d > 1.3f && c[i].cor > 0.0f) d += c[i].cor * fm_maxf(0.0f, fm_sqrtf(dx * dx + c[i].dy * c[i].dy) - c[i].r - d);      /* (round a corner, not along it) */
                    if (d < dm) dm = d, w = i;
                    if (d <= -1.3f) { in = 1; if (!edge) b[0] = b[1] = b[2] = b[3] = form_c(&c[i], dx, c[i].dy, d, g); break; }
                }
                if (!in) {                       /* on the ground: the halo of the nearest, or a fog that has come this far */
                    v = dm >= 15.75f ? 0u : dm <= 0.0f ? 256u : halo_t[(uint32_t)(int32_t)(dm * 4.0f)];
                    if (fog > (float)(int32_t)v) v = (uint32_t)(int32_t)fog, w = fw;
                    if (v > t) b[0] = b[1] = b[2] = b[3] = fog > 150.0f ? lut[c[w].pal][c[w].var][16][0] : dot_c[c[w].pal];
                    else if (v > 24u) for (i = 0; i < 4u; i++) b[i] = dw_mix(b[i], swap16(dot_c[c[w].pal]), (v > 255u ? 255u : v) * v >> 13);
                }
                if (edge) for (i = 0; i < 4u; i++) o = point(c, n, fx + (i & 1u ? 0.5f : -0.5f), i & 2u ? 0.5f : -0.5f, b[i], g), b[i] = o;
            }
            p[x] = b[0], p[x + 1u] = b[1], p[x + 240u] = b[2], p[x + 241u] = b[3];
        }
    }
}
/* a missile's way: the wave its player chose, drawn as it went. Along y a pixel at a time, x to the side by the wave; per: a
 * wave's length, px (a high key's is short); amp: at a distance from where it began (a note's own envelope, or even) */
static float wave_1(uint32_t w, float p)         /* (as they are heard: all four begin at 0 and go up) */
{
    if (w == W_SINE) return fm_sin_turns(p);
    if (w == W_TRI) return p < 0.25f ? 4.0f * p : p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f;
    if (w == W_SAW) return p < 0.5f ? 2.0f * p : 2.0f * p - 2.0f;
    return p < 0.5f ? 1.0f : -1.0f;
}
static float wave_at(struct morph m, float p, uint32_t al, float lv)           /* al, lv: what bends it, and how much (blow.c msl_run) */
{
    float s = 0.0f, k = 0.0f, o;
    if (al && lv > 0.0f) o = al_pm(al, 0.5f * p), k = al_jump(m) * lv, s = k > 0.0f ? fm_sin_turns(p + AL_DEEP[al] * o) : 0.0f, p += lv * al_deep(al, m, 0.0f) * o;
    p -= fm_floorf(p);
    return (m.t > 0.0f ? sx_mix(wave_1(m.a, p), wave_1(m.b, p), m.t) : wave_1(m.a, p)) * (1.0f - AL_LESS * k) + s * k * 0.8f;
}
static float key_per(uint32_t key) { return 26.0f * fm_exp2f(-(float)(int32_t)key * (1.4f / 26.0f)); }
static void trail(float x0, float y0, float x1, float y1, float wave, float per, float len, uint32_t pal, const struct side *env)     /* env: the amplitude is this one's envelope as it rose; 0: even */
{
    const float dy = y1 - y0, l = fm_fabsf(dy), sx = l > 1.0f ? (x1 - x0) / l : 0.0f, dir = dy < 0.0f ? -1.0f : 1.0f, ms = env ? 1000.0f / shot_v(env) : 0.0f;
    const uint32_t c = pal_c(pal);
    const struct morph mo = mo_at(wave);
    int32_t r, last = 0, any = 0;
    if (l < 8.0f) return;
    for (r = -1; r < STRIP; r++) {
        const float s = ((float)(dw_y0 + r) + 0.5f - y0) * dir, old = l - s;
        float a;
        int32_t x, from, to;
        uint32_t al;
        uint16_t *p;
        if (s < 0.0f || old < 5.0f || old > len) { any = 0; continue; }
        a = env ? 0.6f + 5.4f * env_lv(env->body[0], env->body[1], env->body[2], s * ms) : 4.0f;
        x = (int32_t)(x0 + sx * s + a * wave_at(mo, s / per, 0u, 0.0f));
        from = any ? (last < x ? last : x) : x, to = any ? (last > x ? last : x) : x, last = x, any = 1;      /* (a jump is a line across) */
        if (r < 0) continue;
        al = (uint32_t)(int32_t)(30.0f * (1.0f - 0.8f * old / len));
        p = cv_px + (uint32_t)r * 240u;
        for (x = from; x <= to + 1; x++) if (x >= 0 && x < 240) p[x] = dw_mix(p[x], c, al);
    }
}
