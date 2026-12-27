/* SPDX-License-Identifier: GPL-3.0-only */
/* SYNWAV's hard shapes (letters, marks) over the field */
#define STRIP 40
static int32_t dw_y0;                            /* the strip being drawn */
static inline uint16_t dw_mix(uint16_t back, uint32_t c, uint32_t a)             /* a: 0..32 */
{
    uint32_t b = swap16(back), br = (b | b << 16) & 0x07E0F81Fu, cr = (c | c << 16) & 0x07E0F81Fu;
    br = (br + ((cr - br) * a >> 5)) & 0x07E0F81Fu;
    return swap16((br | br >> 16) & 0xFFFFu);
}
/* the time left, in dots, 5 x 7: a column a byte, the lowest bit on top */
static const uint8_t DM_09[10][5] = {{0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36}, {0x06, 0x49, 0x49, 0x29, 0x1E}};
static void rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t a = y - dw_y0, b = a + h;
    a = a < 0 ? 0 : a, b = b > STRIP ? STRIP : b;
    if (b > a && w > 0) cv_rect(x, a, w, b - a, c);
}
static void pill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)         /* round at the ends */
{
    int32_t i;
    const float r = 0.5f * (float)(h < w ? h : w);
    for (i = 0; i < h; i++) {
        float t = fm_minf((float)i + 0.5f, (float)h - (float)i - 0.5f), k = r - fm_minf(t, r);
        int32_t in = (int32_t)(r - fm_sqrtf(r * r - k * k) + 0.5f);
        rect(x + in, y + i, w - 2 * in, 1, c);
    }
}
/* text in square pixels (glyphs.h), k px each: 2 for what is said small, 4 for what is said loud. Six of them high, one between
 * letters. What is on, or a value, stands in a filled box, black on it; its name plain beside it */
#include "glyphs.h"
typedef const uint8_t px_font[7];
static const uint8_t *px_gl(px_font *f, char c) { return f[c >= 'a' && c <= 'z' ? c - 64 : c >= ' ' && c <= 'Z' ? c - 32 : '?' - 32]; }
static int32_t px_w(px_font *f, int32_t k, const char *s) { int32_t w = 0; for (; *s; s++) w += (px_gl(f, *s)[0] + 1) * k; return w ? w - k : 0; }
static void px_text(int32_t x, int32_t y, px_font *f, int32_t k, const char *s, uint16_t c, int align)      /* 0 from x, 1 round x, 2 to x */
{
    int32_t i, j, n;
    if (y + 6 * k <= dw_y0 || y >= dw_y0 + STRIP) return;
    if (align) x -= align == 1 ? px_w(f, k, s) / 2 : px_w(f, k, s);
    for (; *s; s++) {
        const uint8_t *g = px_gl(f, *s);
        for (j = 0; j < 6; j++) for (i = 0; i < g[0]; i += n + 1) {
            for (n = 0; g[1 + j] >> (i + n) & 1; n++) { }
            if (n) rect(x + i * k, y + j * k, n * k, k, c);
        }
        x += (g[0] + 1) * k;
    }
}
static void px_box(int32_t x, int32_t y, px_font *f, int32_t k, const char *s, uint16_t c, uint16_t on, int align)     /* on a box of its own; x, y: the letters' */
{
    const int32_t w = px_w(f, k, s);
    if (align) x -= align == 1 ? w / 2 : w;
    rect(x - k, y - k, w + 2 * k, 8 * k, on), px_text(x, y, f, k, s, c, 0);
}
