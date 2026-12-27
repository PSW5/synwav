/* SPDX-License-Identifier: GPL-3.0-only */
/* Is this firmware one its author signed? SHA-512 and the checking half of Ed25519, after TweetNaCl 20140427 (public domain:
 * Bernstein, van Gastel, Janssen, Lange, Schwabe, Smetsers). Checking only: nothing here is secret, so nothing here needs to
 * take the same time every time. */
#include <stdint.h>
typedef int64_t sg_gf[16];
struct sg_hash { uint64_t h[8]; uint8_t b[128]; uint32_t n, all; };
static const uint64_t SG_K[80] = {
    0x428a2f98d728ae22ull, 0x7137449123ef65cdull, 0xb5c0fbcfec4d3b2full, 0xe9b5dba58189dbbcull, 0x3956c25bf348b538ull, 0x59f111f1b605d019ull, 0x923f82a4af194f9bull, 0xab1c5ed5da6d8118ull,
    0xd807aa98a3030242ull, 0x12835b0145706fbeull, 0x243185be4ee4b28cull, 0x550c7dc3d5ffb4e2ull, 0x72be5d74f27b896full, 0x80deb1fe3b1696b1ull, 0x9bdc06a725c71235ull, 0xc19bf174cf692694ull,
    0xe49b69c19ef14ad2ull, 0xefbe4786384f25e3ull, 0x0fc19dc68b8cd5b5ull, 0x240ca1cc77ac9c65ull, 0x2de92c6f592b0275ull, 0x4a7484aa6ea6e483ull, 0x5cb0a9dcbd41fbd4ull, 0x76f988da831153b5ull,
    0x983e5152ee66dfabull, 0xa831c66d2db43210ull, 0xb00327c898fb213full, 0xbf597fc7beef0ee4ull, 0xc6e00bf33da88fc2ull, 0xd5a79147930aa725ull, 0x06ca6351e003826full, 0x142929670a0e6e70ull,
    0x27b70a8546d22ffcull, 0x2e1b21385c26c926ull, 0x4d2c6dfc5ac42aedull, 0x53380d139d95b3dfull, 0x650a73548baf63deull, 0x766a0abb3c77b2a8ull, 0x81c2c92e47edaee6ull, 0x92722c851482353bull,
    0xa2bfe8a14cf10364ull, 0xa81a664bbc423001ull, 0xc24b8b70d0f89791ull, 0xc76c51a30654be30ull, 0xd192e819d6ef5218ull, 0xd69906245565a910ull, 0xf40e35855771202aull, 0x106aa07032bbd1b8ull,
    0x19a4c116b8d2d0c8ull, 0x1e376c085141ab53ull, 0x2748774cdf8eeb99ull, 0x34b0bcb5e19b48a8ull, 0x391c0cb3c5c95a63ull, 0x4ed8aa4ae3418acbull, 0x5b9cca4f7763e373ull, 0x682e6ff3d6b2b8a3ull,
    0x748f82ee5defb2fcull, 0x78a5636f43172f60ull, 0x84c87814a1f0ab72ull, 0x8cc702081a6439ecull, 0x90befffa23631e28ull, 0xa4506cebde82bde9ull, 0xbef9a3f7b2c67915ull, 0xc67178f2e372532bull,
    0xca273eceea26619cull, 0xd186b8c721c0c207ull, 0xeada7dd6cde0eb1eull, 0xf57d4f7fee6ed178ull, 0x06f067aa72176fbaull, 0x0a637dc5a2c898a6ull, 0x113f9804bef90daeull, 0x1b710b35131c471bull,
    0x28db77f523047d84ull, 0x32caab7b40c72493ull, 0x3c9ebe0a15c9bebcull, 0x431d67c49c100d4cull, 0x4cc5d4becb3e42b6ull, 0x597f299cfc657e2aull, 0x5fcb6fab3ad6faecull, 0x6c44198c4a475817ull};
static uint64_t sg_r(uint64_t x, uint32_t c) { return x >> c | x << (64u - c); }
static void sg_block(struct sg_hash *s, const uint8_t *m)
{
    static uint64_t w[16], a[8];
    uint64_t t, u;
    uint32_t i, j;
    for (i = 0; i < 16u; i++) for (w[i] = 0, j = 0; j < 8u; j++) w[i] = w[i] << 8 | m[8u * i + j];
    for (i = 0; i < 8u; i++) a[i] = s->h[i];
    for (i = 0; i < 80u; i++) {
        t = a[7] + (sg_r(a[4], 14) ^ sg_r(a[4], 18) ^ sg_r(a[4], 41)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) + SG_K[i] + w[i & 15u];
        u = t + (sg_r(a[0], 28) ^ sg_r(a[0], 34) ^ sg_r(a[0], 39)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
        for (j = 7; j; j--) a[j] = a[j - 1u];
        a[4] += t, a[0] = u;
        if ((i & 15u) == 15u) for (j = 0; j < 16u; j++) {
            const uint64_t x = w[(j + 1u) & 15u], y = w[(j + 14u) & 15u];
            w[j] += w[(j + 9u) & 15u] + (sg_r(x, 1) ^ sg_r(x, 8) ^ x >> 7) + (sg_r(y, 19) ^ sg_r(y, 61) ^ y >> 6);
        }
    }
    for (i = 0; i < 8u; i++) s->h[i] += a[i];
}
static void sg_init(struct sg_hash *s)
{
    static const uint64_t H[8] = {0x6a09e667f3bcc908ull, 0xbb67ae8584caa73bull, 0x3c6ef372fe94f82bull, 0xa54ff53a5f1d36f1ull, 0x510e527fade682d1ull, 0x9b05688c2b3e6c1full, 0x1f83d9abfb41bd6bull, 0x5be0cd19137e2179ull};
    uint32_t i;
    for (i = 0; i < 8u; i++) s->h[i] = H[i];
    s->n = s->all = 0;
}
static void sg_add(struct sg_hash *s, const uint8_t *p, uint32_t n)
{
    s->all += n;
    while (n--) { s->b[s->n++] = *p++; if (s->n == 128u) sg_block(s, s->b), s->n = 0; }
}
static void sg_end(struct sg_hash *s, uint8_t *o)        /* 64 bytes; at most 2^29 went in */
{
    const uint32_t bits = s->all * 8u;
    uint32_t i;
    s->b[s->n++] = 0x80;
    if (s->n > 112u) { while (s->n < 128u) s->b[s->n++] = 0; sg_block(s, s->b), s->n = 0; }
    while (s->n < 124u) s->b[s->n++] = 0;
    for (i = 0; i < 4u; i++) s->b[124u + i] = (uint8_t)(bits >> (24u - 8u * i));
    sg_block(s, s->b);
    for (i = 0; i < 64u; i++) o[i] = (uint8_t)(s->h[i >> 3] >> (56u - 8u * (i & 7u)));
}

static const sg_gf SG_0 = {0}, SG_1 = {1},
    SG_D = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203},
    SG_D2 = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0, 0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406},
    SG_X = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169},
    SG_Y = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666},
    SG_I = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43, 0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};
/* the multiplies, each in a function of its own: among loads the FM-1's CPU now and then gets a 64-bit one wrong (felucca-bsp docs/CPU.md) */
#define SG_ALONE __attribute__((noinline))
static SG_ALONE int64_t sg_mac(int64_t t, int32_t a, int32_t b) { return t + (int64_t)a * b; }
static SG_ALONE int64_t sg_times(int64_t a, int32_t b) { return a * b; }
static void sg_set(sg_gf o, const sg_gf a) { uint32_t i; for (i = 0; i < 16u; i++) o[i] = a[i]; }
static void sg_car(sg_gf o)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) {
        int64_t c;
        o[i] += (int64_t)1 << 16, c = o[i] >> 16;
        if (i < 15u) o[i + 1u] += c - 1; else o[0] += sg_times(c - 1, 38);
        o[i] -= c * 65536;
    }
}
static void sg_swap(sg_gf p, sg_gf q, uint32_t b) { uint32_t i; if (b) for (i = 0; i < 16u; i++) { const int64_t t = p[i]; p[i] = q[i], q[i] = t; } }
static void sg_pack(uint8_t *o, const sg_gf n)
{
    sg_gf m, t;
    uint32_t i, j, b;
    sg_set(t, n), sg_car(t), sg_car(t), sg_car(t);
    for (j = 0; j < 2u; j++) {
        m[0] = t[0] - 0xffed;
        for (i = 1; i < 15u; i++) m[i] = t[i] - 0xffff - (m[i - 1u] >> 16 & 1), m[i - 1u] &= 0xffff;
        m[15] = t[15] - 0x7fff - (m[14] >> 16 & 1), b = (uint32_t)(m[15] >> 16 & 1), m[14] &= 0xffff;
        sg_swap(t, m, 1u - b);
    }
    for (i = 0; i < 16u; i++) o[2u * i] = (uint8_t)t[i], o[2u * i + 1u] = (uint8_t)(t[i] >> 8);
}
static int sg_neq(const sg_gf a, const sg_gf b) { uint8_t c[32], d[32]; uint32_t i, x = 0; sg_pack(c, a), sg_pack(d, b); for (i = 0; i < 32u; i++) x |= (uint32_t)(c[i] ^ d[i]); return x != 0; }
static uint32_t sg_par(const sg_gf a) { uint8_t d[32]; sg_pack(d, a); return d[0] & 1u; }
static void sg_a(sg_gf o, const sg_gf a, const sg_gf b) { uint32_t i; for (i = 0; i < 16u; i++) o[i] = a[i] + b[i]; }
static void sg_z(sg_gf o, const sg_gf a, const sg_gf b) { uint32_t i; for (i = 0; i < 16u; i++) o[i] = a[i] - b[i]; }
static void sg_m(sg_gf o, const sg_gf a, const sg_gf b)
{
    static int64_t t[31];
    uint32_t i, j;
    for (i = 0; i < 31u; i++) t[i] = 0;
    for (i = 0; i < 16u; i++) { const int32_t x = (int32_t)a[i]; for (j = 0; j < 16u; j++) t[i + j] = sg_mac(t[i + j], x, (int32_t)b[j]); }       /* (every limb here is below 2^19) */
    for (i = 0; i < 15u; i++) t[i] += sg_times(t[i + 16u], 38);
    for (i = 0; i < 16u; i++) o[i] = t[i];
    sg_car(o), sg_car(o);
}
static void sg_pow(sg_gf o, const sg_gf i, uint32_t inv)     /* inv: 1/i, else i^((p-5)/8) */
{
    sg_gf c;
    int32_t a;
    sg_set(c, i);
    for (a = inv ? 253 : 250; a >= 0; a--) { sg_m(c, c, c); if (inv ? a != 2 && a != 4 : a != 1) sg_m(c, c, i); }
    sg_set(o, c);
}
static void sg_add_p(sg_gf p[4], sg_gf q[4])
{
    static sg_gf a, b, c, d, t, e, f, g, h;
    sg_z(a, p[1], p[0]), sg_z(t, q[1], q[0]), sg_m(a, a, t), sg_a(b, p[0], p[1]), sg_a(t, q[0], q[1]), sg_m(b, b, t);
    sg_m(c, p[3], q[3]), sg_m(c, c, SG_D2), sg_m(d, p[2], q[2]), sg_a(d, d, d);
    sg_z(e, b, a), sg_z(f, d, c), sg_a(g, d, c), sg_a(h, b, a);
    sg_m(p[0], e, f), sg_m(p[1], h, g), sg_m(p[2], g, f), sg_m(p[3], e, h);
}
static void sg_mul(sg_gf p[4], sg_gf q[4], const uint8_t *s)
{
    int32_t i;
    uint32_t j;
    sg_set(p[0], SG_0), sg_set(p[1], SG_1), sg_set(p[2], SG_1), sg_set(p[3], SG_0);
    for (i = 255; i >= 0; i--) {
        const uint32_t b = s[i / 8] >> (i & 7) & 1u;
        for (j = 0; j < 4u; j++) sg_swap(p[j], q[j], b);
        sg_add_p(q, p), sg_add_p(p, p);
        for (j = 0; j < 4u; j++) sg_swap(p[j], q[j], b);
    }
}
static const uint8_t SG_L[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10};
static void sg_mod(uint8_t *r, const uint8_t *h)              /* 64 bytes mod the group's order */
{
    static int64_t x[64];
    int64_t c;
    int32_t i, j;
    for (i = 0; i < 64; i++) x[i] = h[i];
    for (i = 63; i >= 32; i--) {
        for (c = 0, j = i - 32; j < i - 12; j++) x[j] += c - sg_times(x[i], 16 * SG_L[j - (i - 32)]), c = (x[j] + 128) >> 8, x[j] -= c * 256;
        x[j] += c, x[i] = 0;
    }
    for (c = 0, j = 0; j < 32; j++) x[j] += c - sg_times(x[31] >> 4, SG_L[j]), c = x[j] >> 8, x[j] &= 255;
    for (j = 0; j < 32; j++) x[j] -= sg_times(c, SG_L[j]);
    for (i = 0; i < 32; i++) x[i + 1] += x[i] >> 8, r[i] = (uint8_t)x[i];
}
static int sg_point(sg_gf r[4], const uint8_t *p)             /* minus the point these 32 bytes name; -1 none */
{
    static sg_gf t, chk, num, den, d2, d4, d6;
    uint32_t i;
    sg_set(r[2], SG_1);
    for (i = 0; i < 16u; i++) r[1][i] = p[2u * i] + ((int64_t)p[2u * i + 1u] << 8);
    r[1][15] &= 0x7fff;
    sg_m(num, r[1], r[1]), sg_m(den, num, SG_D), sg_z(num, num, r[2]), sg_a(den, r[2], den);
    sg_m(d2, den, den), sg_m(d4, d2, d2), sg_m(d6, d4, d2), sg_m(t, d6, num), sg_m(t, t, den);
    sg_pow(t, t, 0), sg_m(t, t, num), sg_m(t, t, den), sg_m(t, t, den), sg_m(r[0], t, den);
    sg_m(chk, r[0], r[0]), sg_m(chk, chk, den);
    if (sg_neq(chk, num)) sg_m(r[0], r[0], SG_I);
    sg_m(chk, r[0], r[0]), sg_m(chk, chk, den);
    if (sg_neq(chk, num)) return -1;
    if (sg_par(r[0]) == p[31] >> 7) sg_z(r[0], SG_0, r[0]);
    sg_m(r[3], r[0], r[1]);
    return 0;
}
/* 0: sig (64 bytes) is the signature of m by the key pk */
static int sg_check(const uint8_t *sig, const uint8_t *m, uint32_t n, const uint8_t *pk)
{
    static sg_gf p[4], q[4], g[4];
    static struct sg_hash s;
    uint8_t h[64], k[32], t[32];
    sg_gf z, x, y;
    uint32_t i, d = 0;
    for (i = 32; i-- && sig[32u + i] == SG_L[i];) { }
    if (i >= 32u || sig[32u + i] > SG_L[i]) return -1;                           /* (one signature a message, not several) */
    if (sg_point(q, pk)) return -1;
    sg_init(&s), sg_add(&s, sig, 32), sg_add(&s, pk, 32), sg_add(&s, m, n), sg_end(&s, h), sg_mod(k, h);
    sg_mul(p, q, k);
    sg_set(g[0], SG_X), sg_set(g[1], SG_Y), sg_set(g[2], SG_1), sg_m(g[3], SG_X, SG_Y);
    sg_mul(q, g, sig + 32);
    sg_add_p(p, q);
    sg_pow(z, p[2], 1), sg_m(x, p[0], z), sg_m(y, p[1], z), sg_pack(t, y), t[31] ^= (uint8_t)(sg_par(x) << 7);
    for (i = 0; i < 32u; i++) d |= (uint32_t)(t[i] ^ sig[i]);
    return d ? -1 : 0;
}
