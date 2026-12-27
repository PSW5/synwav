/* SPDX-License-Identifier: GPL-3.0-only */
/* The page's side: several of these units in one page, on one air. What a unit sends on its channel is kept here and the
 * page hands it to the others (web_air_out*, web_air_in); each gets an identity of its own before web_boot (web_unit). */
#define WEB_AIR_Q 64u
static struct { uint8_t f[AIR_FRAME]; uint32_t n, ch; } wa_q[WEB_AIR_Q];
static uint32_t wa_r, wa_w;
static uint8_t wa_in[AIR_FRAME];
static uint32_t wa_last_n;
static int web_air_tx(const uint8_t *f, uint32_t len, uint32_t wcid, uint32_t ack)
{
    (void)wcid, (void)ack;
    if (len <= AIR_FRAME && wa_w - wa_r < WEB_AIR_Q) {
        memcpy(wa_q[wa_w % WEB_AIR_Q].f, f, len);
        wa_q[wa_w % WEB_AIR_Q].n = len, wa_q[wa_w % WEB_AIR_Q].ch = fm1_fake_ch;
        wa_w++;
    }
    return 0;
}
#define EX __attribute__((used, visibility("default")))
/* (the simulator's random numbers are the same in every instance: moved on, or two units take one Link id) */
EX void web_unit(uint32_t n) { uint8_t b[250]; uint32_t i; for (i = 0; i < n; i++) own_rand(b, (uint8_t)(97u * (i + 1u))); web_uid[3] ^= (uint8_t)(n * 91u), web_uid[4] ^= (uint8_t)(n * 37u), web_uid[5] ^= (uint8_t)(n * 11u); web_tx_hook = web_air_tx; }
EX uint32_t web_air_out_len(void) { return wa_r == wa_w ? 0u : wa_q[wa_r % WEB_AIR_Q].n; }
EX uint32_t web_air_out_ch(void) { return wa_q[wa_r % WEB_AIR_Q].ch; }
EX uint8_t *web_air_out(void) { return wa_q[wa_r % WEB_AIR_Q].f; }
EX void web_air_out_pop(void) { if (wa_r != wa_w) wa_r++; }
EX uint8_t *web_air_in_buf(void) { return wa_in; }
EX void web_air_in(uint32_t n, uint32_t ch)
{
    if (ch != fm1_fake_ch) return;
    air.ch = (uint8_t)ch;
    air_queue(wa_in, n);
}
EX void web_batt(uint32_t v) { web_bat = (int32_t)v; }        /* what the battery shows: 0 to 3 bars, 4 USB */
/* give.c's screen as it looks with an FM-1 at the other end (tests/give_screens.js) */
EX void web_give(uint32_t st, uint32_t pct, uint32_t err, uint32_t who)
{
    static const char *const ID[] = {"FM-1_016", "FM-1_6837001800", "ota-FM-1_6837001900", "FM-1_12345678901234", "FM-1_900", "FM-1_6837002001"};
    uint32_t i;
    gv_open(), gv.st = (uint8_t)st, gv.pct = (uint8_t)pct, gv.err = (uint8_t)err, gv.same = who == 9u, gv.resume = who == 8u, gv.way = (uint8_t)(st == GV_MENU ? err : who == 5u);
    for (i = 0; who < 6u && ID[who][i]; i++) gv.id[i] = ID[who][i];
}
/* what the page writes beside the unit */
EX uint32_t web_st(uint32_t i)
{
    switch (i) {
    case 0: return K.linked;
    case 1: return K.phase;
    case 2: return (F[0].mo + MO_STEP / 2u) / MO_STEP & 3u;                                /* the nearest of the four */
    case 3: return (F[1].mo + MO_STEP / 2u) / MO_STEP & 3u;
    case 4: return k_count(F[0].alive);
    case 5: return k_count(F[1].alive);
    case 6: return K.hwins[seat(0)];
    case 7: return K.hwins[seat(1)];
    case 8: return F[0].ready;
    case 9: return F[0].store;
    case 10: { uint32_t k, n = 0; for (k = 0; k < NM; k++) n += F[0].m[k].on; return n; }
    case 11: return pc_aim.on ? pc_aim.key : 255u;                                /* for the page's player: which column now, */
    case 12: return (uint32_t)(int32_t)(pc_aim.t * 1000.0f);                      /* and how long to hold it */
    case 13: return kj_mode;
    case 14: return F[0].kills;
    case 15: return F[1].alive;
    case 16: return K.me;
    case 17: return swap16(lut[K.me][0][12][0]);                                     /* my colour, RGB565 */
    case 18: return co.hue[K.me];
    case 19: return K.n;
    case 20: return F[2].alive;                                                   /* the right one's forms (three) */
    case 21: return swap16(lut[seat(1)][0][12][0]);
    case 22: return K.n > 2u ? swap16(lut[seat(2)][0][12][0]) : 0u;
    case 23: return K.n > 2u ? K.hwins[seat(2)] : 0u;
    case 24: return pc.env > 0.0f ? (uint32_t)(int32_t)(pc.env * 1000.0f) : 0u;      /* the envelope as it is drawn, and as it is heard */
    case 25: return (uint32_t)(int32_t)(en[0].lv * 1000.0f);
    case 26: return F[0].mo;                                                       /* and where between them, 0..63 */
    case 27: return F[1].mo;
    case 28: return K.n > 2u ? F[2].mo : 0u;
    case 29: return kj_lv + 1u;                                                    /* the machine's level */
    case 30: return F[0].al;                                                      /* what bends the wave */
    case 31: return F[1].al;
    default: return K.n_rx;
    }
}
EX uint32_t web_radio(void) { return (uint32_t)plat_wifi_jank(); }
/* one sound by itself (the page's table): 0: a material eaten, in a chain, bursting, lost. 1 grow, 2 throw, 3 show, 4 out, 5 join, 6 a missile by itself (of: whose, 0 to 2) */
EX void web_try(uint32_t kind, uint32_t mv, uint32_t of)
{
    uint8_t was = bs_f[0].mo;
    struct bs_ev e = {0, SE_KILL, (uint8_t)(MO_STEP * (of & 3u)), 160, 1, 128};
    if (kind == 6u) { dm.t = 0.0f, dm.on = 1, dm.col = (uint8_t)(of % 3u), dm.mo = (uint8_t)(MO_STEP * (mv & 3u)); return; }
    if (kind == 1u) e.ev = SE_GROW;
    else if (kind == 2u) e.ev = SE_THROW, e.a = 220;
    else if (kind >= 3u) e.ev = kind == 3u ? SE_SHOW : kind == 4u ? SE_OUT : SE_JOIN, e.a = 255;
    else if ((mv &= 3u) == 1u) e.a = 230, e.b = 5;
    else if (mv == 2u) e.ev = SE_BURST, e.mv = (uint8_t)(k_rnd() % 4u), e.b = (uint8_t)(5u + k_rnd() % 17u);
    else if (mv == 3u) e.ev = SE_LOST, e.a = 255;
    bs_f[0].mo = (uint8_t)(MO_STEP * (of & 3u));
    bs_on(&e);
    bs_f[0].mo = was;
}
