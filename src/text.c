// 8x8 home-computer style font (drawn for this demo), boot screen, scroller, copper bars, greeting.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo.h"

static const uint8_t FONT[64][8] = {
 {0},{0x18,0x18,0x18,0x18,0x00,0x18,0x18,0},{0x66,0x66,0x66,0,0,0,0,0},{0x36,0x7f,0x36,0x36,0x7f,0x36,0,0},           // sp ! " #
 {0x18,0x3e,0x60,0x3c,0x06,0x7c,0x18,0},{0x63,0x66,0x0c,0x18,0x33,0x63,0,0},{0x38,0x6c,0x38,0x76,0xdc,0xcc,0x76,0},{0x0c,0x18,0x30,0,0,0,0,0}, // $ % & '
 {0x0c,0x18,0x30,0x30,0x30,0x18,0x0c,0},{0x30,0x18,0x0c,0x0c,0x0c,0x18,0x30,0},{0,0x66,0x3c,0xff,0x3c,0x66,0,0},{0,0x18,0x18,0x7e,0x18,0x18,0,0}, // ( ) * +
 {0,0,0,0,0,0x18,0x18,0x30},{0,0,0,0x7e,0,0,0,0},{0,0,0,0,0,0x18,0x18,0},{0x03,0x06,0x0c,0x18,0x30,0x60,0,0},          // , - . /
 {0x3c,0x66,0x6e,0x7e,0x76,0x66,0x3c,0},{0x18,0x38,0x78,0x18,0x18,0x18,0x7e,0},{0x3c,0x66,0x06,0x1c,0x30,0x60,0x7e,0},{0x7e,0x0c,0x18,0x0c,0x06,0x66,0x3c,0},
 {0x0c,0x1c,0x3c,0x6c,0x7e,0x0c,0x0c,0},{0x7e,0x60,0x7c,0x06,0x06,0x66,0x3c,0},{0x1c,0x30,0x60,0x7c,0x66,0x66,0x3c,0},{0x7e,0x06,0x0c,0x18,0x30,0x30,0x30,0},
 {0x3c,0x66,0x66,0x3c,0x66,0x66,0x3c,0},{0x3c,0x66,0x66,0x3e,0x06,0x0c,0x38,0},{0,0x18,0x18,0,0x18,0x18,0,0},{0,0x18,0x18,0,0x18,0x18,0x30,0},
 {0x0c,0x18,0x30,0x60,0x30,0x18,0x0c,0},{0,0,0x7e,0,0x7e,0,0,0},{0x30,0x18,0x0c,0x06,0x0c,0x18,0x30,0},{0x3c,0x66,0x06,0x0c,0x18,0,0x18,0},
 {0x3c,0x66,0x6e,0x6a,0x6e,0x60,0x3c,0},{0x18,0x3c,0x66,0x66,0x7e,0x66,0x66,0},{0x7c,0x66,0x66,0x7c,0x66,0x66,0x7c,0},{0x3c,0x66,0x60,0x60,0x60,0x66,0x3c,0}, // @ A B C
 {0x78,0x6c,0x66,0x66,0x66,0x6c,0x78,0},{0x7e,0x60,0x60,0x7c,0x60,0x60,0x7e,0},{0x7e,0x60,0x60,0x7c,0x60,0x60,0x60,0},{0x3c,0x66,0x60,0x6e,0x66,0x66,0x3e,0},
 {0x66,0x66,0x66,0x7e,0x66,0x66,0x66,0},{0x7e,0x18,0x18,0x18,0x18,0x18,0x7e,0},{0x1e,0x06,0x06,0x06,0x66,0x66,0x3c,0},{0x66,0x6c,0x78,0x70,0x78,0x6c,0x66,0},
 {0x60,0x60,0x60,0x60,0x60,0x60,0x7e,0},{0x63,0x77,0x7f,0x6b,0x63,0x63,0x63,0},{0x66,0x76,0x7e,0x7e,0x6e,0x66,0x66,0},{0x3c,0x66,0x66,0x66,0x66,0x66,0x3c,0},
 {0x7c,0x66,0x66,0x7c,0x60,0x60,0x60,0},{0x3c,0x66,0x66,0x66,0x6a,0x6c,0x36,0},{0x7c,0x66,0x66,0x7c,0x78,0x6c,0x66,0},{0x3e,0x60,0x60,0x3c,0x06,0x06,0x7c,0},
 {0x7e,0x18,0x18,0x18,0x18,0x18,0x18,0},{0x66,0x66,0x66,0x66,0x66,0x66,0x3c,0},{0x66,0x66,0x66,0x66,0x66,0x3c,0x18,0},{0x63,0x63,0x63,0x6b,0x7f,0x77,0x63,0},
 {0x66,0x66,0x3c,0x18,0x3c,0x66,0x66,0},{0x66,0x66,0x66,0x3c,0x18,0x18,0x18,0},{0x7e,0x06,0x0c,0x18,0x30,0x60,0x7e,0},{0x3c,0x30,0x30,0x30,0x30,0x30,0x3c,0},
 {0x36,0x7f,0x7f,0x7f,0x3e,0x1c,0x08,0},{0x3c,0x0c,0x0c,0x0c,0x0c,0x0c,0x3c,0},{0x18,0x3c,0x7e,0x18,0x18,0x18,0x18,0},{0,0,0,0,0,0,0,0xff}, // '\' is a heart
};
static float *buf; static int nb, cb;

void text_init(void) {
    static uint8_t px[128 * 32];
    for (int g = 0; g < 64; g++) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++)
        px[((g / 16) * 8 + y) * 128 + (g % 16) * 8 + x] = FONT[g][y] & (0x80 >> x) ? 255 : 0;
    gfx_font(px, 128, 32);
}
static void vert(float x, float y, float u, float v, vec3 c, float a) {
    if (nb + 8 > cb) buf = realloc(buf, sizeof(float) * (cb = cb ? cb * 2 : 8192));
    float d[8] = {x, y, u, v, c.x, c.y, c.z, a};
    memcpy(buf + nb, d, sizeof d); nb += 8;
}
static void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, vec3 t, vec3 b, float a) {
    vert(x, y, u0, v0, t, a); vert(x + w, y, u1, v0, t, a); vert(x + w, y + h, u1, v1, b, a);
    vert(x, y, u0, v0, t, a); vert(x + w, y + h, u1, v1, b, a); vert(x, y + h, u0, v1, b, a);
}
void text_rect(float x, float y, float w, float h, vec3 c, float a) { quad(x, y, w, h, -1, 0, -1, 0, c, c, a); }
void text_char(float x, float y, float s, char ch, vec3 t, vec3 b, float a) {
    int g = toupper((unsigned char)ch) - 32;
    if (g <= 0 || g > 63) { if (g == 0) return; g = '?' - 32; }
    float u = (g % 16) / 16.f, v = (g / 16) / 4.f;
    quad(x, y, 8 * s, 8 * s, u, v, u + 1 / 16.f, v + 1 / 4.f, t, b, a);
}
void text_str(float x, float y, float s, const char *p, vec3 c, float a) {
    for (; *p; p++, x += 8 * s) text_char(x, y, s, *p, c, c, a);
}
void text_flush(int w, int h) { gfx_text_draw(buf, nb / 8, w, h); nb = 0; }

// ---------------------------------------------------------------- boot screen, 384x272 with a 320x200 centre
static const char LOADCMD[] = "LOAD\"XMAS\",8,1";
int boot_typed(float t) {
    int n = (int)((t - 1.4f) / .13f), full = (int)sizeof LOADCMD - 1;
    n = n < 0 ? 0 : n > full ? full : n;
    int r = (int)((t - 9.9f) / .17f);
    return n + (r < 0 ? 0 : r > 3 ? 3 : r);
}
void text_boot(float t) {
    vec3 bg = PAL[6], fg = PAL[14];
    text_rect(0, 0, 384, 272, fg, 1);
    if ((t > 4.8f && t < 9.4f) || t > 10.9f) {      // loader stripes in the border
        float y = 0; int k = (int)(t * 50) * 131;
        while (y < 272) {
            float h = 2 + floorf(hash1(k + (int)y * 7) * (t > 10.9f ? 20 : 11));
            text_rect(0, y, 384, h, PAL[(int)(hash1(k * 3 + (int)y) * 15.99f)], 1); y += h;
        }
    }
    text_rect(32, 36, 320, 200, bg, 1);
#define LINE(r, s) text_str(32, 36 + (r) * 8, 1, s, fg, 1)
    LINE(1, "    **** CHRISTMAS 64 BASIC V25 ****");
    LINE(3, " 64K RAM SYSTEM  24DEC BASIC BYTES FREE");
    LINE(5, "READY.");
    char b[48]; int n = boot_typed(t), full = (int)sizeof LOADCMD - 1, l = n > full ? full : n;
    memcpy(b, LOADCMD, l); b[l] = 0; LINE(6, b);
    int row = 6, col = l;
    if (t > 3.5f) { LINE(8, "SEARCHING FOR XMAS"); row = -1; }
    if (t > 4.8f) LINE(9, "LOADING");
    if (t > 9.4f) { LINE(10, "READY."); row = 11; col = n - full; char r[4] = "RUN"; r[col] = 0; LINE(11, r); }
    if (t > 10.9f) row = -1;
    if (row >= 0 && fractf(t * 1.5f) < .5f) text_rect(32 + col * 8, 36 + row * 8, 8, 8, fg, 1);
    text_flush(384, 272);
}

// ---------------------------------------------------------------- overlays at native resolution
void text_scroller(const char *msg, float t, float calm, float alpha) {
    float s = floorf(g_h / 200.f); if (s < 1) s = 1;
    float cw = 8 * s, x0 = g_w - t * g_h * .27f; int n = (int)strlen(msg);
    float total = n * cw + g_w;
    x0 = g_w - fmodf(t * g_h * .27f, total);
    for (int i = 0; i < n; i++) {
        float x = x0 + i * cw;
        if (x < -cw || x > g_w) continue;
        float y = g_h * .895f + sinf(x / g_h * 5 + t * 2.6f) * g_h * .028f * (1 - calm);
        text_char(x + s, y + s, s, msg[i], v3(0,0,0), v3(0,0,0), .6f * alpha);
        int k = (int)(i * .25f + t * 3) & 3; static const int hi[4] = {3, 13, 7, 1}, lo[4] = {14, 5, 10, 3};
        vec3 a = mix3(PAL[hi[k]], PAL[7], calm), b = mix3(PAL[lo[k]], PAL[8], calm);
        text_char(x, y, s, msg[i], a, b, alpha);
    }
}
void text_copper(float t, float alpha) {
    static const int c[2][7] = {{6,14,3,1,3,14,6},{2,10,7,1,7,10,2}};
    float h = floorf(g_h / 360.f); if (h < 1) h = 1;
    for (int b = 0; b < 2; b++) {
        float y = b ? g_h * .985f - 7 * h : g_h * .835f;
        for (int i = 0; i < 7; i++)
            for (int x = 0; x < 48; x++) {              // colour ramps slide along the bar
                float q = .5f + .5f * sinf(x * .26f + t * (b ? -3 : 3));
                text_rect(floorf(x * g_w / 48.f), floorf(y + i * h), ceilf(g_w / 48.f), h, mulf(PAL[c[b][i]], .35f + .65f * q), alpha * .9f);
            }
    }
}
void text_greeting(float t, float dur) {
    static const char *L[2] = {"MERRY CHRISTMAS", "AND A HAPPY NEW YEAR"};
    float end = sstep(.3f, 1.2f, dur - t);
    if (dur < 12) t *= 12 / dur;                        // hurry in a short scene, repeat in a long one
    else { float n = floorf(t / 30); if (n > 0 && dur - n * 30 < 8) return; t -= n * 30; }
    float a = sstep(3, 4.5f, t) * sstep(17.5f, 16, t) * end;
    if (a <= 0) return;
    for (int r = 0; r < 2; r++) {
        int n = (int)strlen(L[r]); float s = floorf(g_w * (r ? .62f : .84f) / (n * 8)); if (s < 1) s = 1;
        float x0 = (g_w - n * 8 * s) / 2, y0 = g_h * (r ? .27f : .11f);
        for (int i = 0; i < n; i++) {
            float in = sstep(0, 1, (t - 3 - r * 1.2f) * 1.6f - i * .09f);
            float y = y0 + sinf(t * 2.4f + i * .45f) * g_h * .014f - (1 - in) * g_h * .5f, x = x0 + i * 8 * s;
            static const int ramp[6] = {10, 7, 13, 3, 14, 4};
            float q = i * .35f + t * 2; int k = (int)q; float f = fractf(q);
            vec3 c = mix3(PAL[ramp[k % 6]], PAL[ramp[(k + 1) % 6]], f);
            text_char(x + s * .8f, y + s * .8f, s, L[r][i], v3(.02f,.02f,.08f), v3(.02f,.02f,.08f), a * .75f);
            text_char(x, y, s, L[r][i], mix3(c, v3(1,1,1), .65f), c, a);
        }
    }
}
