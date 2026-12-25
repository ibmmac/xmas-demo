// The scenes. Each one fills a Frame (camera, light, sky) and pushes mesh instances and glows.
#include <stdlib.h>
#include "demo.h"

#define WHITE v3(.95f, .96f, 1)
static vec3 rgb(int h) { return v3((h >> 16 & 255) / 255.f, (h >> 8 & 255) / 255.f, (h & 255) / 255.f); }
static void light(Frame *f, vec3 p, float r, vec3 c) {
    if (f->nlights < 4) { f->light[f->nlights].p = p; f->light[f->nlights].r = r; f->light[f->nlights++].c = c; }
}
static void rod(mat4 M, vec3 a, vec3 b, float r, vec3 c, int pat) { put(M_CYL, mul(M, seg(a, b, r)), c, 0, 0, pat, 0); }
static void ball(mat4 M, vec3 p, vec3 s, vec3 c) { put(M_BALL, mul3(M, T(p.x, p.y, p.z), S(s.x, s.y, s.z)), c, 0, 0, 0, 0); }
static void box(mat4 M, vec3 p, vec3 s, vec3 c, int pat) { put(M_CUBE, mul3(M, T(p.x, p.y, p.z), S(s.x, s.y, s.z)), c, 0, 0, pat, 0); }
static void night(Frame *f) {
    f->sky = SKY_NIGHT; f->top = v3(.006f,.010f,.045f); f->hor = v3(.035f,.055f,.15f);
    f->moon = v3(-.45f,.42f,-.8f); f->moonsize = .045f; f->stars = 1; f->aurora = .5f;
    f->sundir = v3(-.45f,.8f,.45f); f->suncol = v3(.42f,.52f,.85f); f->ambup = v3(.10f,.14f,.28f); f->ambdn = v3(.05f,.06f,.11f);
    f->fog = .011f; f->exposure = 1.15f; f->fov = .85f;
}
static const int BULB[4] = {0xff3a2e, 0x3dff5a, 0xffc22e, 0x4a8bff};
static float lvl(Levels l, int k) { return k == 0 ? l.lead : k == 1 ? l.arp : k == 2 ? l.bass : clampf(l.drum, 0, 1.2f); }

// ---------------------------------------------------------------- shared props
static void present(mat4 M, vec3 s, vec3 c, vec3 rib) {   // sits on the ground at the origin of M
    float r = .14f * fminf(s.x, s.z);
    put(M_CUBE, mul3(M, T(0, s.y/2, 0), S(s.x, s.y, s.z)), c, .04f, .12f, 0, 0);
    put(M_CUBE, mul3(M, T(0, s.y/2, 0), S(s.x*1.015f, s.y*1.015f, r)), rib, .05f, .25f, 0, 0);
    put(M_CUBE, mul3(M, T(0, s.y/2, 0), S(r, s.y*1.015f, s.z*1.015f)), rib, .05f, .25f, 0, 0);
    for (int i = 0; i < 4; i++) {
        mat4 B = mul4(M, T(0, s.y, 0), RY(i*PIf/2 + PIf/4), T(s.x*.17f, s.x*.09f, 0));
        put(M_BOW, mul3(B, RZ(.35f), S(s.x*.16f, s.x*.09f, s.x*.35f)), rib, .05f, .25f, 0, 0);
    }
}
static void bigtree(mat4 M, float h, float beat, float t, Levels l, bool sprites) {
    float R = h * .36f;
    rod(M, v3(0,0,0), v3(0, h*.9f, 0), h*.022f, rgb(0x5a3a1e), P_WOOD);
    put(M_FIR, mul(M, S(h, h, h)), WHITE, 0, 0, P_BAKED, 0);
    int nb = 170;
    for (int i = 0; i < nb; i++) {                            // light spiral; each colour follows one voice
        float k = (i + .5f) / nb, y = h * (.1f + .84f * k), q = 1 - k, a = k * TAU * 8 + .1f;
        float tier = fractf((1 - (y/h - .09f) / .91f) * 7.5f), r = R * q * (.80f + .34f * tier) + .1f;
        vec3 p = v3(cosf(a)*r, y - .1f*r, sinf(a)*r), c = rgb(BULB[i & 3]);
        float e = .5f + 2.6f * lvl(l, i & 3) + 1.4f * powf(.5f + .5f*sinf(beat*PIf - k*22), 8);
        put(M_DOT, mul3(M, T(p.x, p.y, p.z), S(h*.0105f, h*.0125f, h*.0105f)), c, e, 0, 0, 0);
        if (sprites) glow(xform(M, p), h * .058f, mulf(c, .16f * e));
    }
    for (int i = 0; i < 46; i++) {                            // baubles
        float k = (i + .7f) / 46, y = h * (.12f + .74f * k), a = i * 2.39996f + 1, r = R * (1 - k*.98f) * 1.0f + .06f;
        static const int col[5] = {0xd81e2c, 0xe8b030, 0x2a62d8, 0xc8ccd8, 0xa02ad0};
        put(M_BALL, mul3(M, T(cosf(a)*r, y - .15f*r - h*.02f, sinf(a)*r), S(h*.021f, h*.021f, h*.021f)), rgb(col[i % 5]), .05f, .6f, 0, 0);
    }
    vec3 top = v3(0, h * 1.035f, 0); float p = 1 + .25f * l.lead;
    put(M_STAR, mul4(M, T(top.x, top.y, top.z), RY(t * .9f), S(h*.06f, h*.06f, h*.06f)), rgb(0xffd24a), 1.6f * p, .2f, 0, 0);
    if (sprites) glow(xform(M, top), h * .34f * p, v3(.75f, .52f, .18f));
}
static void pine(float x, float z, float h, int seed) {
    put(M_PINE, mul3(T(x, terrain(x, z) - .1f, z), RY(seed), S(h, h, h)), WHITE, 0, 0, P_BAKED, 0);
}
static void forest(float r0, float r1, int n, bool gapfront) {
    for (int i = 0; i < n; i++) {
        float a = i * 2.39996f, r = mixf(r0, r1, sqrtf((i + .5f) / n)) + hash1(i*5) * 3, x = cosf(a)*r, z = sinf(a)*r;
        if (gapfront && z > 0 && fabsf(x) < 5 + z*.25f) continue;
        pine(x, z, 3.5f + 3.5f * hash1(i*9), i + 1);
    }
}
static void window(mat4 M, float x, float y, float z, float w, float h, float e) {
    vec3 c = rgb(0xffb347);
    put(M_CUBE, mul3(M, T(x,y,z), S(w,h,.06f)), c, e, 0, 0, 0);
    box(M, v3(x,y,z+.03f), v3(.05f,h,.05f), rgb(0x3a2616), 0); box(M, v3(x,y,z+.03f), v3(w,.05f,.05f), rgb(0x3a2616), 0);
    box(M, v3(x,y-h/2-.04f,z+.06f), v3(w+.2f,.1f,.2f), WHITE, P_SNOW);
    glow(xform(M, v3(x,y,z+.25f)), w*1.5f, mulf(c, .16f*e));
}
static void house(float x, float z, float ry, vec3 s, vec3 col, int seed, float t, Levels l) {
    mat4 M = mul(T(x, terrain(x,z), z), RY(ry)); float e = 1.1f + .35f * l.bass + .1f * sinf(t*7 + seed*3), rh = s.x * .55f;
    box(M, v3(0,s.y/2,0), s, col, P_WOOD);
    for (int i = -1; i <= 1; i += 2) for (int j = -1; j <= 1; j += 2) box(M, v3(i*s.x/2, s.y/2, j*s.z/2), v3(.16f,s.y,.16f), rgb(0x4a2f1c), P_WOOD);
    put(M_PRISM, mul3(M, T(0,s.y,0), S(s.x*1.0f,rh,s.z)), col, 0, 0, P_WOOD, 0);
    put(M_PRISM, mul3(M, T(0,s.y-.02f,0), S(s.x*1.24f,rh*1.12f,s.z*.985f)), rgb(0x6b2a22), 0, 0, 0, 0);
    for (int k = -1; k <= 1; k += 2) {                          // thick snow on both roof slopes
        float a = atan2f(rh*1.12f, s.x*.62f), L = sqrtf(rh*rh*1.25f + s.x*s.x*.385f);
        put(M_CUBE, mul4(M, T(k*s.x*.315f, s.y + rh*.56f + .09f, 0), RZ(-k*a), S(L*1.02f,.2f,s.z*1.16f)), WHITE, 0, 0, P_SNOW, 0);
    }
    box(M, v3(s.x*.27f, s.y + rh*.75f, -s.z*.2f), v3(.45f,rh*.9f,.45f), rgb(0x7a3c30), 0);
    box(M, v3(s.x*.27f, s.y + rh*1.22f, -s.z*.2f), v3(.55f,.14f,.55f), WHITE, P_SNOW);
    for (int i = 0; i < 5; i++) {
        float k = fractf(t*.16f + i*.2f + hash1(seed)); vec3 p = v3(s.x*.27f + k*.8f + .2f*sinf(t+i), s.y + rh*1.3f + k*2.6f, -s.z*.2f);
        glow(xform(M, p), .35f + k*1.1f, mulf(v3(.10f,.11f,.15f), (1-k)*sstep(0,.15f,k)));
    }
    float f = s.z/2 + .02f;
    box(M, v3(0,.62f,f), v3(.72f,1.24f,.08f), hash1(seed*3) < .5f ? rgb(0x8a2020) : rgb(0x1f5a3a), P_WOOD);
    put(M_BOW, mul3(M, T(0,.9f,f+.08f), S(.19f,.19f,.4f)), rgb(0x1f7a38), .1f, 0, 0, 0);
    ball(M, v3(.24f,.6f,f+.07f), v3(.04f,.04f,.04f), rgb(0xd8b040));
    window(M, -s.x*.31f, s.y*.52f, f, .62f, .75f, e); window(M, s.x*.31f, s.y*.52f, f, .62f, .75f, e);
    window(M, 0, s.y + rh*.34f, f, .5f, .5f, e*.8f);
    mat4 Q = mul(M, RY(PIf/2)); window(Q, 0, s.y*.52f, s.x/2 + .02f, .7f, .75f, e);
    Q = mul(M, RY(-PIf/2)); window(Q, 0, s.y*.52f, s.x/2 + .02f, .7f, .75f, e);
    for (int i = 0; i < 9; i++) {                              // coloured lights along the eaves
        float u = i/8.f*2 - 1; vec3 p = v3(u*s.x*.62f, s.y - .08f + (1-fabsf(u))*rh*1.12f, s.z*.58f + .04f), c = rgb(BULB[(i+seed)&3]);
        float b = .6f + 2.2f*lvl(l, (i+seed)&3);
        put(M_DOT, mul3(M, T(p.x,p.y,p.z), S(.07f,.07f,.07f)), c, b, 0, 0, 0); glow(xform(M, p), .34f, mulf(c, .16f*b));
    }
}
static void church(float x, float z, float ry, float t) {
    mat4 M = mul(T(x, terrain(x,z), z), RY(ry)); vec3 wall = rgb(0xb8b0a4);
    box(M, v3(0,1.7f,-2), v3(3.4f,3.4f,5.4f), wall, 0);
    put(M_PRISM, mul3(M, T(0,3.4f,-2), S(3.9f,2.1f,5.7f)), WHITE, 0, 0, P_SNOW, 0);
    box(M, v3(0,3,1.2f), v3(1.9f,6,1.9f), wall, 0);
    put(M_CONE, mul3(M, T(0,6,1.2f), S(1.5f,4,1.5f)), WHITE, 0, 0, P_SNOW, 0);
    box(M, v3(0,10.35f,1.2f), v3(.09f,.9f,.09f), rgb(0xe0b040), 0); box(M, v3(0,10.45f,1.2f), v3(.5f,.09f,.09f), rgb(0xe0b040), 0);
    box(M, v3(0,.85f,2.17f), v3(.95f,1.7f,.08f), rgb(0x5a3018), P_WOOD);
    window(M, 0, 4.6f, 2.17f, .6f, 1.1f, 1.3f + .1f*sinf(t*3)); window(M, 0, 2.6f, 2.17f, .7f, .8f, 1.3f);
}
static void lamp(float x, float z) {
    mat4 M = T(x, terrain(x,z), z);
    rod(M, v3(0,0,0), v3(0,2.5f,0), .055f, rgb(0x20242c), 0); rod(M, v3(0,0,0), v3(0,.3f,0), .13f, rgb(0x20242c), 0);
    put(M_CUBE, mul3(M, T(0,2.7f,0), S(.26f,.36f,.26f)), rgb(0xffc070), 2.6f, 0, 0, 0);
    put(M_CONE, mul3(M, T(0,2.88f,0), S(.27f,.24f,.27f)), WHITE, 0, 0, P_SNOW, 0);
    glow(v3(x, terrain(x,z) + 2.7f, z), 1.9f, v3(.55f,.34f,.12f));
}
static void snowman(float x, float z, float ry, float t) {
    mat4 M = mul3(T(x, terrain(x,z), z), RY(ry), RZ(.04f*sinf(t*2)));
    float r[3] = {.72f,.52f,.36f}, y[3] = {.6f,1.5f,2.2f};
    for (int i = 0; i < 3; i++) put(M_SPHERE, mul3(M, T(0,y[i],0), S(r[i],r[i]*.94f,r[i])), WHITE, 0, 0, P_SNOW, 0);
    for (int i = -1; i <= 1; i += 2) {
        ball(M, v3(i*.12f,2.3f,.32f), v3(.045f,.045f,.045f), rgb(0x101010));
        rod(M, v3(i*.45f,1.6f,0), v3(i*1.15f,2.0f + .1f*sinf(t*4+i),.1f), .035f, rgb(0x4a2f1c), 0);
    }
    for (int i = 0; i < 3; i++) ball(M, v3(0,1.25f+i*.22f,.50f-.03f*abs(i-1)), v3(.05f,.05f,.05f), rgb(0x101010));
    put(M_CONE, mul4(M, T(0,2.2f,.33f), RX(PIf/2), S(.055f,.38f,.055f)), rgb(0xff7a1a), .2f, 0, 0, 0);
    put(M_TORUS, mul4(M, T(0,1.93f,0), RX(PIf/2), S(.36f,.36f,.9f)), rgb(0xc02028), 0, 0, 0, 0);
    box(M, v3(.18f,1.65f,.46f), v3(.14f,.5f,.06f), rgb(0xc02028), 0);
    rod(M, v3(0,2.48f,0), v3(0,2.53f,0), .44f, rgb(0x15161c), 0); rod(M, v3(0,2.5f,0), v3(0,2.98f,0), .28f, rgb(0x15161c), 0);
    rod(M, v3(0,2.53f,0), v3(0,2.63f,0), .29f, rgb(0xc02028), 0);
}
static void sleigh(mat4 M, float t) {                          // pure silhouette, flies towards +x
    vec3 k = v3(0,0,0);
#define SIL(m, X) put(m, mul(M, X), k, 0, 0, P_NOFOG, 0)
    for (int i = 0; i < 4; i++) {
        float x = 2.1f + i*1.55f, y = .18f*sinf(t*5 - i*.9f), g = t*9 + i*1.7f;
        SIL(M_BALL, mul(T(x,y+.95f,0), S(.5f,.23f,.2f)));
        SIL(M_CYL, seg(v3(x+.38f,y+1.05f,0), v3(x+.66f,y+1.5f,0), .09f)); SIL(M_BALL, mul3(T(x+.8f,y+1.55f,0), RZ(-.3f), S(.23f,.11f,.1f)));
        for (int s = -1; s <= 1; s += 2) {
            SIL(M_CYL, seg(v3(x+.66f,y+1.62f,s*.05f), v3(x+.5f,y+2.05f,s*.28f), .025f)); SIL(M_CYL, seg(v3(x+.58f,y+1.85f,s*.15f), v3(x+.82f,y+2.1f,s*.25f), .022f));
            float a = sinf(g + s)*.5f;
            SIL(M_CYL, seg(v3(x+.36f,y+.85f,s*.1f), v3(x+.36f+.65f*sinf(.6f+a),y+.85f-.65f*cosf(.6f+a),s*.1f), .04f));
            SIL(M_CYL, seg(v3(x-.36f,y+.85f,s*.1f), v3(x-.36f+.65f*sinf(-.6f+a),y+.85f-.65f*cosf(-.6f+a),s*.1f), .04f));
        }
    }
    SIL(M_CYL, seg(v3(.8f,.8f,0), v3(6.8f,1.05f,0), .02f));
    SIL(M_CUBE, mul(T(0,.75f,0), S(1.7f,.55f,.8f))); SIL(M_CUBE, mul3(T(-.8f,1.15f,0), RZ(.2f), S(.2f,.95f,.8f))); SIL(M_CUBE, mul3(T(.85f,.95f,0), RZ(-.5f), S(.15f,.6f,.8f)));
    SIL(M_CYL, seg(v3(-1.1f,.2f,0), v3(1.2f,.2f,0), .05f)); SIL(M_CYL, seg(v3(1.2f,.2f,0), v3(1.5f,.6f,0), .05f));
    SIL(M_CYL, seg(v3(-.6f,.2f,0), v3(-.6f,.6f,0), .04f)); SIL(M_CYL, seg(v3(.6f,.2f,0), v3(.6f,.6f,0), .04f));
    SIL(M_BALL, mul(T(-.55f,1.45f,0), S(.42f,.5f,.4f)));      // the sack
    SIL(M_BALL, mul(T(.25f,1.35f,0), S(.33f,.42f,.3f))); SIL(M_BALL, mul(T(.3f,1.9f,0), S(.2f,.2f,.2f)));
    SIL(M_CONE, mul3(T(.27f,2,0), RZ(.5f), S(.19f,.42f,.19f))); SIL(M_CYL, seg(v3(.35f,1.5f,0), v3(.8f,1.4f,0), .07f));
#undef SIL
    vec3 nose = xform(M, v3(2.1f + 3*1.55f + 1.03f, 1.5f + .18f*sinf(t*5 - 2.7f), 0)); glow(nose, .8f, v3(1.4f,.10f,.06f));
}
static void village(float t, Levels l) {
    put(M_TERRAIN, ident(), WHITE, 0, 0, P_SNOW, 0);
    static const float h[11][6] = { // x, z, facing, width, height, depth
        {-9.5f,3.5f,1.35f,3.4f,2.3f,3.6f}, {-11,-3.5f,1.1f,3.8f,2.6f,3.8f}, {-7.8f,-10,.6f,3.6f,2.4f,3.4f}, {-1.8f,-13.5f,.1f,3.4f,2.5f,3.4f},
        {9.8f,3,-1.35f,3.6f,2.5f,3.6f}, {11,-4,-1.15f,3.4f,2.3f,3.6f}, {-15.5f,-9.5f,.9f,3.8f,2.7f,4}, {15.5f,-10,-.9f,3.8f,2.5f,3.6f},
        {-15,3,1.5f,3.4f,2.4f,3.4f}, {15.8f,3.5f,-1.5f,3.4f,2.4f,3.4f}, {2.8f,-19,-.1f,3.8f,2.4f,3.4f} };
    static const int c[5] = {0xb5723c, 0x9a4a3a, 0xc9a26a, 0x8a5a38, 0x6f7f96};
    for (int i = 0; i < 11; i++) house(h[i][0], h[i][1], h[i][2], v3(h[i][3], h[i][4], h[i][5]), rgb(c[i % 5]), i + 1, t, l);
    church(6.8f, -11.5f, -.45f, t);
    static const float lp[6][2] = {{-4.6f,5.2f},{4.6f,5.2f},{-5,-3.6f},{5,-3.6f},{-3.6f,11},{3.6f,11}};
    for (int i = 0; i < 6; i++) lamp(lp[i][0], lp[i][1]);
    forest(21, 58, 110, true);
}

// ---------------------------------------------------------------- scenes
static float cam;                      // scene time for one-way camera moves, paced to fit the scene's length
static float length, stretch;          // seconds this scene lasts, and that relative to its tune
static void sc_tree(float t, float beat, Levels l, Frame *f) {
    night(f);
    float a = .5f + t * .17f, d = 17.0f - 2.2f * sstep(0, 14, t) + 1.5f * sinf(t * .21f);
    f->eye = v3(sinf(a)*d, 3.4f + 2.3f*sinf(t*.19f + .4f), cosf(a)*d); f->at = v3(0, 4.5f, 0); f->fov = .80f;
    f->shcenter = v3(0, 4, 0); f->shradius = 11; f->snow = 3200; f->aurora = .9f;
    light(f, v3(0, 10, 0), 16, v3(1.0f,.7f,.25f));
    light(f, v3(4.5f, 1.8f, 2), 8, mulf(v3(1,.25f,.2f), .5f + l.lead)); light(f, v3(-4, 1.8f, 3), 8, mulf(v3(.3f,.5f,1), .5f + l.arp)); light(f, v3(0, 1.8f, -4.8f), 8, mulf(v3(.3f,1,.4f), .4f + l.bass));
    put(M_TERRAIN, ident(), WHITE, 0, 0, P_SNOW, 0);
    bigtree(T(0, 0, 0), 9.3f, beat, t, l, true);
    static const int pc[6] = {0xc41e2a, 0x1f8a48, 0x2a56c8, 0x8a2ab0, 0xe0a82a, 0xd8dce6};
    for (int i = 0; i < 11; i++) {
        float q = i * TAU / 11 + .3f*hash1(i), r = 2.9f + 1.3f*hash1(i*3), s = .6f + .55f*hash1(i*5), hop = powf(fabsf(sinf(beat*PIf/2 + i)), 6) * .16f * l.drum;
        present(mul(T(cosf(q)*r, terrain(cosf(q)*r, sinf(q)*r) + hop, sinf(q)*r), RY(i*1.3f)), v3(s*1.2f, s*(.6f + .7f*hash1(i*7)), s), rgb(pc[i % 6]), rgb(pc[(i + 4) % 6]));
    }
    snowman(-5.6f, 3.2f, -.4f, t); snowman(5.4f, -3.8f, 2.2f, t + 1);
    for (int i = 0; i < 6; i++) { float q = i*TAU/6 + .5f; put(M_CANE, mul3(T(cosf(q)*6.4f, 0, sinf(q)*6.4f), RY(-q), S(.75f,.75f,.75f)), rgb(0xd0141e), .1f, .1f, P_STRIPE, 2); }
    forest(17, 52, 90, false);
}
static void sc_village(float t, float beat, Levels l, Frame *f) {
    (void)beat; night(f);
    float k = sstep(0, 36, cam);
    f->eye = v3(-5.5f + 9.5f*k, 7.6f - 3.2f*sinf(k*PIf*.5f), 27 - 9.5f*k); f->at = v3(-1 + 1.5f*k, 4.6f + 1.6f*k, -6); f->fov = .92f;
    f->moon = v3(.06f, .33f, -1); f->moonsize = .125f; f->aurora = .25f; f->fog = .009f;
    f->sundir = v3(.35f, .75f, -.45f); f->suncol = v3(.36f,.46f,.80f); f->shcenter = v3(0, 1, -2); f->shradius = 24; f->snow = 4500;
    light(f, v3(-4.6f,2.7f,5.2f), 9, v3(1.5f,.85f,.32f)); light(f, v3(4.6f,2.7f,5.2f), 9, v3(1.5f,.85f,.32f));
    light(f, v3(-5,2.7f,-3.6f), 9, v3(1.5f,.85f,.32f)); light(f, v3(5,2.7f,-3.6f), 9, v3(1.5f,.85f,.32f));
    village(t, l);
    mat4 X = T(0, 0, 1); bigtree(X, 5.2f, beat, t, l, true); snowman(-2.9f, 7.6f, .2f, t);
    // Keep the sleigh between camera and moon when it crosses.
    vec3 m = norm(f->moon), p = add(f->eye, mulf(m, 62)); float x = (t - 19 * stretch) * 2.0f;
    if (fabsf(x) < 60) sleigh(mul3(T(p.x + x - 6, p.y - 1.5f + 2.2f*sinf(x*.045f + .4f), p.z), RZ(.08f), S(1.5f,1.5f,1.5f)), t);
}
static void sc_ornaments(float t, float beat, Levels l, Frame *f) {
    night(f); f->sky = SKY_BARS; f->hor = v3(.02f,.015f,.05f); f->fog = .001f; f->fov = .8f;
    f->eye = v3(2.4f*sinf(t*.31f), .5f*sinf(t*.43f), 13.5f - 1.6f*sinf(t*.17f)); f->at = v3(0, 0, 0); f->roll = .05f*sinf(t*.37f);
    f->sundir = v3(.5f,.8f,.9f); f->suncol = v3(1.5f,1.4f,1.3f); f->ambup = v3(.30f,.30f,.38f); f->ambdn = v3(.16f,.10f,.18f); f->exposure = 1;
    static const int col[8] = {0xe01c2c, 0xf0b428, 0x2468e8, 0x18a850, 0xd8dce8, 0xb030d8, 0xf06a1c, 0x20c0d0};
    float bounce = .35f * expf(-3 * fractf(beat / 3)) ;
    for (int i = 0; i < 9; i++) {                               // baubles on strings, swinging
        float x = (i - 4) * 2.35f, sw = .10f*sinf(t*1.4f + i*.8f), L = 6 + 1.5f*sinf(i*2.1f + t*.5f), r = .82f + .22f*hash1(i*5+2);
        mat4 M = mul4(T(x, 7.6f, -1.2f + 1.6f*sinf(i*1.9f)), RZ(sw), RX(.06f*sinf(t*1.1f+i)), T(0, -L, 0));
        rod(M, v3(0,r,0), v3(0,L+3,0), .018f, rgb(0xd8b050), 0);
        put(M_SPHERE, mul3(M, RY(t*.5f + i), S(r,r,r)), rgb(col[i % 8]), .03f, .85f, 0, 0);
        put(M_CYL, mul3(M, T(0,r*.95f,0), S(.17f,.2f,.17f)), rgb(0xe8c050), .1f, .6f, 0, 0);
        put(M_HALO, mul3(M, T(0,r+.27f,0), S(.12f,.12f,.5f)), rgb(0xe8c050), .1f, .5f, 0, 0);
        put(M_TORUS, mul3(M, RX(PIf/2), S(r*1.0f,r*1.0f,r*.5f)), rgb(0xfff0c0), .15f, .5f, 0, 0);
    }
    for (int i = 0; i < 7; i++) {                               // ring of presents
        float a = t*.42f + i*TAU/7; vec3 p = v3(cosf(a)*6.6f, -2.35f + bounce*(i & 1 ? 1 : .4f) + .3f*sinf(t*1.3f+i), sinf(a)*3.6f);
        float s = 1.15f; present(mul3(T(p.x,p.y,p.z), RY(t*.9f + i), RX(.25f*sinf(t + i))), v3(s*1.1f,s*.9f,s*1.1f), rgb(col[(i+3) % 8]), rgb(col[(i + 1) % 8]));
    }
    float s = 1.25f * (1 + .18f*l.lead); mat4 C = mul3(T(0, 3.1f, -2.8f), RY(sinf(t*.7f)*.8f), S(s,s,s));
    put(M_STAR, C, rgb(0xffc83a), .9f + l.lead, .4f, 0, 0); glow(v3(0,3.1f,-2.8f), 3.4f, mulf(v3(.8f,.5f,.15f), .4f + .5f*l.lead));
    for (int i = 0; i < 50; i++) {
        float k = fractf(t*.12f + hash1(i)); vec3 p = v3((hash1(i*3)-.5f)*18, 6 - 12*k, (hash1(i*7)-.5f)*8);
        glow(p, .22f, mulf(rgb(BULB[i & 3]), .6f*sstep(0,.1f,k)*powf(.5f+.5f*sinf(t*6+i*2.f), 3)));
    }
}
static vec3 path(float z) { return v3(2.6f*sinf(z*.045f) + 1.2f*sinf(z*.021f+2), 1.9f*sinf(z*.037f+1) + sinf(z*.063f), -z); }
static void sc_tunnel(float t, float beat, Levels l, Frame *f) {
    t *= g_tunnel_speed;
    night(f); f->sky = SKY_SPACE; f->hor = v3(.018f,.006f,.035f); f->fog = .017f; f->fov = 1.15f + .06f*l.drum; f->exposure = 1.1f;
    float z = t * 13; f->eye = path(z); f->at = path(z + 9); f->roll = .35f*sinf(t*.5f);
    f->sundir = v3(.3f,.7f,.7f); f->suncol = v3(.5f,.5f,.55f); f->ambup = v3(.34f,.32f,.42f); f->ambdn = v3(.22f,.14f,.24f);
    vec3 a = path(z + 8), b = path(z + 26);
    light(f, a, 14, mulf(v3(1.4f,.9f,.6f), .7f + l.lead)); light(f, b, 18, mulf(v3(.5f,.8f,1.6f), .6f + l.bass));
    int first = (int)floorf(z / 2.2f) - 1;
    for (int i = first; i < first + 46; i++) {
        float zz = i*2.2f; vec3 p = path(zz), q = path(zz + .5f); float yaw = atan2f(q.x - p.x, .5f), pit = atan2f(q.y - p.y, .5f);
        mat4 M = mul3(T(p.x,p.y,p.z), RY(-yaw), RX(pit)); float spin = i*.19f + t*(i & 1 ? .7f : -.7f), r = 3.9f + .25f*l.drum*sinf(i*.8f - beat*PIf);
        static const int rc[4] = {0xd8101c, 0xd8101c, 0x10a040, 0xd8101c};
        put(M_TORUS, mul3(M, RZ(spin), S(r,r,3.4f)), rgb(rc[i & 3]), .14f, .12f, P_STRIPE, 2.2282f);   // 14 stripes per turn
        for (int k = 0; k < 6; k++) {
            float g = k*TAU/6 + i*.35f + t*.5f; vec3 o = xform(M, v3(cosf(g)*(r+.05f), sinf(g)*(r+.05f), 1.1f)), c = rgb(BULB[(i+k) & 3]);
            float e = .8f + 2.6f*lvl(l, (i+k) & 3);
            put(M_DOT, mul(T(o.x,o.y,o.z), S(.11f,.11f,.11f)), c, e, 0, 0, 0); glow(o, .55f, mulf(c, .15f*e));
        }
        if (i % 3 == 0) {                                       // things floating by, off the flight line
            float g = i*1.7f; mat4 O = mul4(M, T(cosf(g)*2.5f, sinf(g)*2.3f, 0), RY(t*1.3f+i), RZ(.5f*sinf(t+i)));
            int w = (i / 3) & 3; vec3 c = rgb(BULB[(i/3) % 4]);
            if (w == 0) put(M_CANE, mul3(O, S(.62f,.62f,.62f), T(-.4f,-1.2f,0)), rgb(0xd8101c), .15f, .1f, P_STRIPE, 2);
            else if (w == 1) present(mul(O, S(.8f,.8f,.8f)), v3(1,.8f,1), rgb(0x2458d0), rgb(0xf0c030));
            else if (w == 2) { put(M_STAR, mul(O, S(.6f,.6f,.6f)), rgb(0xffc83a), 1, .3f, 0, 0); glow(xform(O, v3(0,0,0)), 1.4f, v3(.4f,.26f,.08f)); }
            else put(M_SPHERE, mul(O, S(.5f,.5f,.5f)), c, .06f, .7f, 0, 0);
        }
    }
}

// ---- manger
enum { ARMS_PRAY, ARMS_GIFT, ARMS_STAFF };
static void person(mat4 M, vec3 robe, vec3 cloth, vec3 skin, bool kneel, int arms, bool crown, vec3 beard, bool hasbeard) {
    float k = kneel ? .72f : 1, sh = 1.0f*k, hy = 1.24f*k + .13f;
    put(M_ROBE, mul(M, S(.92f,k,.86f)), robe, 0, 0, 0, 0);
    if (kneel) put(M_SPHERE, mul3(M, T(0,.17f,-.36f), S(.33f,.19f,.5f)), robe, 0, 0, 0, 0);
    put(M_SPHERE, mul3(M, T(0,hy,.02f), S(.145f,.175f,.155f)), skin, 0, 0, 0, 0);
    for (int s = -1; s <= 1; s += 2) {
        ball(M, v3(s*.052f,hy+.03f,.166f), v3(.016f,.02f,.012f), rgb(0x1a100c));
        vec3 hand = arms == ARMS_PRAY ? v3(s*.035f, sh-.05f, .40f) : arms == ARMS_GIFT ? v3(s*.11f, sh-.14f, .42f) : s > 0 ? v3(.40f, sh+.02f, .30f) : v3(-.10f, sh-.2f, .33f);
        vec3 so = v3(s*.24f, sh, 0), el = v3(s*.31f, sh-.24f, .17f);
        rod(M, so, el, .085f, robe, 0); ball(M, el, v3(.085f,.085f,.085f), robe); ball(M, so, v3(.1f,.1f,.1f), robe);
        rod(M, el, hand, .068f, robe, 0); ball(M, hand, v3(.05f,.055f,.05f), skin);
        if (arms == ARMS_STAFF && s > 0) {                    // shepherd's crook
            rod(M, v3(.42f,0,.34f), v3(.42f,1.62f,.34f), .022f, rgb(0x7a4e28), P_WOOD);
            vec3 p = v3(.42f,1.62f,.34f);
            for (int i = 1; i <= 7; i++) { float a = PIf - i*PIf*1.25f/7; vec3 q = v3(.42f + .12f + .12f*cosf(a), 1.62f + .14f*sinf(a), .34f); rod(M, p, q, .022f, rgb(0x7a4e28), 0); p = q; }
        }
    }
    ball(M, v3(0,hy-.02f,.178f), v3(.018f,.026f,.02f), skin);
    if (hasbeard) put(M_SPHERE, mul3(M, T(0,hy-.115f,.085f), S(.105f,.11f,.085f)), beard, 0, 0, 0, 0);
    put(M_SPHERE, mul3(M, T(0,hy+.045f,-.05f), S(.178f,.19f,.168f)), cloth, 0, 0, 0, 0);   // head covering
    put(M_ROBE, mul3(M, T(0,sh-.10f,-.10f), S(.62f,.33f,.46f)), cloth, 0, 0, 0, 0);
    if (crown) {
        vec3 g = rgb(0xf0b830);
        rod(M, v3(0,hy+.14f,-.02f), v3(0,hy+.22f,-.02f), .15f, g, 0);
        for (int i = 0; i < 7; i++) { float a = i*TAU/7; put(M_CONE, mul3(M, T(.128f*cosf(a), hy+.21f, -.02f+.128f*sinf(a)), S(.04f,.11f,.04f)), g, .25f, .3f, 0, 0); }
    }
}
static void beast(mat4 M, vec3 c, vec3 muzzle, bool ox, float t) {  // ox or donkey, facing +z
    float nod = .04f*sinf(t*1.1f + ox); vec3 dark = mulf(c, .55f);
    put(M_SPHERE, mul3(M, T(0,.92f,0), S(ox ? .43f : .34f, ox ? .42f : .35f, .78f)), c, 0, 0, 0, 0);
    for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) {
        rod(M, v3(s*.2f,.85f,e*.5f), v3(s*.2f,.06f,e*.52f), .085f, c, 0); rod(M, v3(s*.2f,0,e*.52f), v3(s*.2f,.13f,e*.52f), .095f, dark, 0);
    }
    vec3 hd = v3(0, (ox ? 1.38f : 1.62f) + nod, 1.02f);
    rod(M, v3(0,1.0f,.5f), hd, ox ? .22f : .15f, c, 0);
    put(M_SPHERE, mul4(M, T(hd.x,hd.y,hd.z), RX(.6f), S(ox ? .2f : .15f, ox ? .2f : .16f, .32f)), c, 0, 0, 0, 0);
    vec3 mz = add(hd, v3(0,-.17f,.25f)); ball(M, mz, v3(ox ? .15f : .115f,.12f,.13f), muzzle);
    for (int s = -1; s <= 1; s += 2) {
        ball(M, add(hd, v3(s*(ox ? .17f : .125f),.07f,.10f)), v3(.03f,.035f,.03f), rgb(0x120c08));
        ball(M, add(mz, v3(s*.05f,.02f,.115f)), v3(.018f,.018f,.018f), dark);
        if (ox) {
            put(M_BALL, mul4(M, T(s*.30f,hd.y+.06f,hd.z-.08f), RZ(s*-.3f), S(.14f,.06f,.04f)), c, 0, 0, 0, 0);
            rod(M, add(hd, v3(s*.13f,.14f,-.04f)), add(hd, v3(s*.33f,.22f,-.02f)), .045f, rgb(0xe0d4b4), 0);
            put(M_CONE, mul(M, seg(add(hd, v3(s*.32f,.21f,-.02f)), add(hd, v3(s*.42f,.46f,.03f)), .045f)), rgb(0xe0d4b4), 0, 0, 0, 0);
        } else put(M_BALL, mul4(M, T(s*.10f,hd.y+.30f,hd.z-.09f), RZ(s*-.22f), S(.055f,.23f,.035f)), c, 0, 0, 0, 0);
    }
    rod(M, v3(0,1.1f,-.72f), v3(0,.5f,-.86f), .03f, c, 0); ball(M, v3(0,.45f,-.87f), v3(.06f,.12f,.06f), dark);
}
static void sheep(mat4 M, int seed, float t) {
    vec3 w = rgb(0xe6dfd0), d = rgb(0x3a3028);
    put(M_FLEECE, M, WHITE, 0, 0, P_BAKED, 0);
    for (int s = -1; s <= 1; s += 2) for (int e = -1; e <= 1; e += 2) rod(M, v3(s*.11f,0,e*.2f), v3(s*.11f,.35f,e*.2f), .035f, d, 0);
    float n = .03f*sinf(t*1.7f + seed); vec3 h = v3(0,.62f+n,.44f);
    put(M_BALL, mul4(M, T(h.x,h.y,h.z), RX(.5f), S(.085f,.09f,.14f)), d, 0, 0, 0, 0); ball(M, v3(0,.70f+n,.39f), v3(.095f,.07f,.09f), w);
    for (int s = -1; s <= 1; s += 2) { put(M_BALL, mul4(M, T(s*.12f,.65f+n,.40f), RZ(s*-.5f), S(.07f,.025f,.035f)), d, 0, 0, 0, 0); ball(M, v3(s*.06f,.65f+n,.52f), v3(.014f,.014f,.014f), rgb(0xf0e0b0)); }
}
static void palm(float x, float z, float h, int seed, float t) {
    mat4 M = mul(T(x, terrain(x,z), z), RY(seed*1.9f)); vec3 p = v3(0,0,0);
    for (int i = 1; i <= 8; i++) { float k = i/8.f; vec3 q = v3(k*k*h*.2f, k*h, 0); rod(M, p, q, .17f - .07f*k, rgb(0x7a5a38), P_WOOD); p = q; }
    for (int i = 0; i < 11; i++) {
        float a = i*TAU/11, sw = .06f*sinf(t*.9f + i + seed); vec3 b = p;
        for (int j = 1; j <= 5; j++) {
            float r = j*.36f, y = .34f*r - .30f*r*r + sw*r; vec3 q = add(p, v3(cosf(a)*r, y, sinf(a)*r)); mat4 G = seg(b, q, 1);
            put(M_CUBE, mul4(M, G, T(0,.5f,0), S(.34f - .055f*j,1.08f,.03f)), rgb(0x2f6a3a), 0, 0, 0, 0); b = q;
        }
    }
}
static void sc_manger(float t, float beat, Levels l, Frame *f) {
    (void)beat; night(f);
    float k = sstep(0, 38, cam);
    f->eye = v3(-3.4f + 4.2f*k, 2.7f - .55f*k, 14.2f - 5.0f*k); f->at = v3(0, 3.35f - .45f*k, -.5f); f->fov = .80f - .06f*k;
    f->top = v3(.005f,.010f,.05f); f->hor = v3(.05f,.05f,.13f); f->moonsize = 0; f->aurora = 0; f->stars = 1.5f; f->fog = .010f; f->exposure = 1.2f;
    f->sundir = v3(-.45f,.75f,.65f); f->suncol = v3(.30f,.36f,.60f); f->ambup = v3(.10f,.12f,.24f); f->ambdn = v3(.07f,.06f,.08f);
    f->shcenter = v3(0,1,0); f->shradius = 10;
    float fl = 1 + .06f*sinf(t*9) + .04f*sinf(t*23);
    light(f, v3(-.9f,2.62f,.9f), 9, mulf(v3(2.3f,1.25f,.45f), fl)); light(f, v3(0,1.35f,.75f), 4.5f, v3(1.7f,1.15f,.55f));
    light(f, v3(3.6f,3,5.2f), 8, v3(.75f,.48f,.26f)); light(f, v3(-3.6f,3,5.2f), 8, v3(.75f,.48f,.26f));
    put(M_TERRAIN, ident(), rgb(0xc8a878), 0, 0, P_SAND, 0);
    // stable: posts, plank walls, gabled thatch roof
    mat4 I = ident(); vec3 wood = rgb(0x8a5a32), dk = rgb(0x60401f); const float W = 3.5f, D = 2.1f, H = 2.75f, RH = 1.5f;
    for (int s = -1; s <= 1; s += 2) {
        rod(I, v3(s*W,0,D), v3(s*W,H,D), .13f, dk, P_WOOD); rod(I, v3(s*W,0,-D), v3(s*W,H,-D), .13f, dk, P_WOOD);
        rod(I, v3(s*W,H-.75f,D), v3(s*(W-.75f),H,D), .07f, dk, P_WOOD);
        for (int i = 0; i < 9; i++) box(I, v3(s*(W+.02f), .16f + i*.29f, 0), v3(.07f,.27f,2*D), mulf(wood, .8f + .3f*hash1(i+s*20)), P_WOOD);
        float a = atan2f(RH, W + .5f), L = sqrtf(RH*RH + (W+.5f)*(W+.5f));
        put(M_CUBE, mul4(I, T(s*(W+.5f)/2, H + RH/2 + .06f, 0), RZ(-s*a), S(L+.1f,.10f,2*D+1.0f)), dk, 0, 0, P_WOOD, 0);
        for (int i = 0; i < 6; i++) put(M_CUBE, mul4(I, T(s*(W+.5f)*(1-(i+.5f)/6), H + RH*(i+.5f)/6 + .17f + .02f*i, 0), RZ(-s*(a-.07f)), S(L/6*1.35f,.13f,2*D+1.15f)), rgb(0xb8934a), 0, 0, P_STRAW, 0);
        rod(I, v3(s*(W+.5f),H-.02f,D+.35f), v3(0,H+RH+.02f,D+.35f), .09f, dk, P_WOOD);
    }
    rod(I, v3(-W-.3f,H,D), v3(W+.3f,H,D), .11f, dk, P_WOOD); rod(I, v3(0,H,D), v3(0,H+RH,D), .08f, dk, P_WOOD);
    for (int i = 0; i < 22; i++) {
        float x = -W + (i+.5f)*2*W/22, h = H + RH*(1 - fabsf(x)/(W+.5f)); box(I, v3(x,h/2,-D), v3(2*W/22-.015f,h,.07f), mulf(wood, .75f + .35f*hash1(i*3)), P_WOOD);
    }
    put(M_CUBE, mul(T(0,.03f,0), S(2*W-.2f,.10f,2*D)), rgb(0xa8823e), 0, 0, P_STRAW, 0);
    put(M_STRAWBED, T(0,.09f,.4f), WHITE, 0, 0, P_BAKED, 0);
    // lantern
    rod(I, v3(-.9f,3.5f,.9f), v3(-.9f,2.84f,.9f), .012f, dk, 0); put(M_CYL, mul(T(-.9f,2.5f,.9f), S(.10f,.26f,.10f)), rgb(0xffb860), 3*fl, 0, 0, 0);
    put(M_CONE, mul(T(-.9f,2.76f,.9f), S(.15f,.12f,.15f)), dk, 0, 0, 0, 0); rod(I, v3(-.9f,2.45f,.9f), v3(-.9f,2.5f,.9f), .13f, dk, 0);
    glow(v3(-.9f,2.62f,.95f), 1.5f, mulf(v3(.55f,.30f,.10f), fl));
    // manger and child
    mat4 G = T(0, .06f, .75f);
    for (int e = -1; e <= 1; e += 2) { rod(G, v3(-.36f,0,e*.42f), v3(.30f,.78f,e*.42f), .04f, dk, P_WOOD); rod(G, v3(.36f,0,e*.42f), v3(-.30f,.78f,e*.42f), .04f, dk, P_WOOD); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++)
        put(M_CUBE, mul4(G, T(s*(.13f + i*.075f), .44f + i*.115f, 0), RZ(s*-.55f), S(.035f,.125f,1.15f)), mulf(wood, 1.0f + .1f*i), 0, 0, P_WOOD, 0);
    put(M_SPHERE, mul3(G, T(0,.60f,0), S(.27f,.13f,.54f)), rgb(0xd8b050), .05f, 0, P_STRAW, 0); put(M_CRIBSTRAW, mul(G, T(0,.62f,0)), WHITE, .04f, 0, P_BAKED, 0);
    // The child lies across the view, slightly raised, so the face can be seen.
    mat4 B = mul4(G, T(0,.80f,0), RY(-.5f), RX(-.32f)); float br = 1 + .02f*sinf(t*1.8f); vec3 cl = rgb(0xf6f0e2), skin = rgb(0xc98f66);
    put(M_SPHERE, mul3(B, T(0,-.01f,.10f), S(.125f*br,.115f*br,.27f)), cl, .10f, 0, 0, 0); put(M_SPHERE, mul3(B, T(0,.05f,-.23f), S(.095f,.095f,.10f)), skin, .08f, 0, 0, 0);
    put(M_SPHERE, mul3(B, T(0,.045f,-.262f), S(.108f,.108f,.098f)), cl, .08f, 0, 0, 0);
    for (int i = 0; i < 3; i++) put(M_TORUS, mul4(B, T(0,-.01f,-.02f+i*.11f), RX(.25f), S(.118f,.108f,.12f)), rgb(0xe0d4b8), .05f, 0, 0, 0);
    float hp = .75f + .15f*l.lead; put(M_HALO, mul3(B, T(0,.06f,-.36f), S(.18f,.18f,.18f)), rgb(0xffd878), 1.3f*hp, 0, 0, 0);
    glow(v3(0,1.0f,.78f), 1.25f, mulf(v3(.42f,.29f,.11f), hp));
    // the family
    float bow = .02f*sinf(t*.8f);
    person(mul4(T(-1.02f,.08f,.62f), RY(PIf*.40f), RX(.08f+bow), S(1.18f,1.18f,1.18f)), rgb(0xb8455a), rgb(0x2f62c8), rgb(0xc08a62), true, ARMS_PRAY, false, v3(0,0,0), false);
    person(mul4(T(1.08f,.08f,.30f), RY(-PIf*.34f), RX(.05f-bow), S(1.24f,1.24f,1.24f)), rgb(0x7a5230), rgb(0xb89a68), rgb(0xb27c54), false, ARMS_STAFF, false, rgb(0x3a2416), true);
    // animals
    beast(mul(T(-2.45f,.06f,-.95f), RY(.75f)), rgb(0x8a5230), rgb(0xd8b898), true, t); beast(mul(T(2.45f,.06f,-1.0f), RY(-.75f)), rgb(0x7c7a80), rgb(0xd8d4cc), false, t);
    static const float sp[5][3] = {{-2.1f,2.9f,2.3f},{-1.5f,3.9f,2.8f},{-5.3f,2.4f,1.6f},{-4.5f,4.5f,2.0f},{2.0f,3.0f,-2.4f}};
    for (int i = 0; i < 5; i++) sheep(mul3(T(sp[i][0], terrain(sp[i][0],sp[i][1]), sp[i][1]), RY(sp[i][2]), S(1.05f,1.05f,1.05f)), i*31, t);
    // shepherds, then three kings with their gifts
    person(mul3(T(-3.5f,0,3.1f), RY(2.05f), S(1.22f,1.22f,1.22f)), rgb(0x8c7450), rgb(0xd0c0a0), rgb(0xa8704a), false, ARMS_STAFF, false, rgb(0x5a4636), true);
    person(mul3(T(-4.7f,0,3.3f), RY(1.95f), S(1.1f,1.1f,1.1f)), rgb(0x56704e), rgb(0xb0683c), rgb(0xc8946a), false, ARMS_STAFF, false, v3(0,0,0), false);
    static const int kr[3] = {0x9a1f34, 0x5a2a9a, 0x1a7a5c}, kc[3] = {0xe8c060, 0xe0d8f0, 0xf0a030}, ks[3] = {0xd8a47c, 0x5a3824, 0xb07a4e}, kb[3] = {0xd8d4cc, 0x17100c, 0x4a2c18};
    static const float kp[3][3] = {{3.1f,3.0f,-2.15f},{4.15f,2.75f,-1.95f},{5.15f,2.35f,-1.85f}};
    for (int i = 0; i < 3; i++) {
        mat4 K = mul3(T(kp[i][0], terrain(kp[i][0],kp[i][1]), kp[i][1]), RY(kp[i][2]), S(1.25f,1.25f,1.25f));
        person(K, rgb(kr[i]), rgb(kc[i]), rgb(ks[i]), i == 0, ARMS_GIFT, true, rgb(kb[i]), true);
        float y = i == 0 ? .66f : .94f; vec3 gold = rgb(0xf0b830);
        if (i == 0) box(K, v3(0,y,.45f), v3(.24f,.16f,.16f), gold, 0); else rod(K, v3(0,y-.09f,.45f), v3(0,y+.10f,.45f), .085f, i == 1 ? rgb(0xd0d4e0) : gold, 0);
        ball(K, v3(0,y+.11f,.45f), v3(.05f,.05f,.05f), gold); glow(xform(K, v3(0,y+.08f,.55f)), .3f, v3(.25f,.17f,.05f));
    }
    static const float pp[7][3] = {{-8.2f,-3,5.6f},{-10.8f,1,4.8f},{8.6f,-3.6f,6},{11,-.5f,4.9f},{-13,-9,6},{14,-11,6.4f},{6.8f,-9,5.2f}};
    for (int i = 0; i < 7; i++) palm(pp[i][0], pp[i][1], pp[i][2], i + 1, t);
    // little town on the horizon
    for (int i = 0; i < 16; i++) {
        float x = -30 + i*4 + 2*hash1(i*3), z = -34 - 7*hash1(i), h = 1.6f + 2*hash1(i*7), y = terrain(x,z); if (fabsf(x) < 5) continue;
        box(I, v3(x,y+h/2,z), v3(2.6f+hash1(i),h,2.6f), rgb(0xa08868), 0); if (i % 4 == 1) put(M_SPHERE, mul(T(x,y+h,z), S(1,1,1)), rgb(0xa08868), 0, 0, 0, 0);
        put(M_CUBE, mul(T(x+.4f,y+h*.55f,z+1.32f), S(.3f,.45f,.06f)), rgb(0xffb050), 1.5f, 0, 0, 0);
    }
    // Star of Bethlehem with its long beam down to the stable
    vec3 s = v3(0, 9.2f, -8); float p = (.9f + .12f*sinf(t*1.6f) + .12f*l.arp) * sstep(0, 4, t); vec3 c = v3(1,.92f,.70f);
    put(M_STAR, mul3(T(s.x,s.y,s.z), RZ(.0f), S(.34f,.34f,.2f)), c, 4*p, 0, P_NOFOG, 0);
    glow(s, 5.5f, mulf(c, .55f*p)); glow(s, 1.7f, mulf(c, 1.6f*p));
    beam(s, add(s, v3(0,2.7f,0)), .13f, .0f, mulf(c, 1.5f*p)); beam(s, add(s, v3(2.1f,0,0)), .10f, 0, mulf(c, 1.5f*p)); beam(s, add(s, v3(-2.1f,0,0)), .10f, 0, mulf(c, 1.5f*p));
    for (int i = 0; i < 4; i++) { float a = PIf/4 + i*PIf/2; beam(s, add(s, v3(cosf(a)*1.1f, sinf(a)*1.1f, 0)), .07f, 0, mulf(c, .9f*p)); }
    beam(s, v3(0, 4.1f, -2.75f), .16f, 1.5f, mulf(c, .55f*p)); beam(s, v3(0, 4.1f, -2.75f), .10f, .35f, mulf(c, .5f*p));
    for (int i = 0; i < 26; i++) {                             // dust drifting in the lantern light
        float q = hash1(i*3)*TAU; vec3 d = v3(2.6f*(hash1(i)-.5f)*2 + .3f*sinf(t*.3f+q), .5f + 2.1f*fractf(hash1(i*5) + t*.018f), 1.6f*(hash1(i*7)-.2f) + .2f*cosf(t*.4f+q));
        glow(d, .035f, mulf(v3(1,.7f,.3f), .5f + .5f*sinf(t*1.3f + q)));
    }
}
static void fireworks(float t, float dur, Frame *f) {
    const float every = .62f;
    for (int b = (int)fmaxf(0, (t - 5.5f) / every); b*every < t; b++) {
        float t0 = 2.2f + b*every, a = t - t0; if (a < -1 || a > 3 || t0 > dur - 1) continue;
        vec3 c = v3((hash1(b*3)-.5f)*36, 13 + 8*hash1(b*5), -16 - 8*hash1(b*7)), k = mix3(rgb(BULB[b & 3]), v3(1,.9f,.8f), .12f);
        if (a < 0) { float q = 1 + a; vec3 p = v3(c.x, c.y*(1-(1-q)*(1-q)), c.z); glow(p, .7f, v3(1,.75f,.4f)); beam(p, sub(p, v3(0,2,0)), .06f, 0, v3(.7f,.4f,.15f)); continue; }
        if (a < .35f) { glow(c, 9*(1-a), mulf(k, 1.2f*(1 - a/.35f))); if (f->nlights < 4) light(f, v3(c.x*.5f, 14, 0), 40, mulf(k, 1.2f*(1-a/.35f))); }
        float spread = 7.5f + 3.5f*hash1(b*11); bool ring = b % 5 == 3;
        for (int i = 0; i < 84; i++) {
            float y = ring ? .15f*sinf(i) : 1 - 2*(i+.5f)/84, r = sqrtf(1 - y*y), q = i*2.39996f + b, s = spread * (ring ? 1 : .82f + .3f*hash1(i+b*100)), e = 1 - expf(-2.4f*a);
            vec3 d = v3(cosf(q)*r, y, sinf(q)*r), p = add(c, mulf(d, s*e)); p.y -= .75f*a*a;
            float e2 = 1 - expf(-2.4f*fmaxf(a - .16f, 0)); vec3 o = add(c, mulf(d, s*e2)); o.y -= .75f*powf(fmaxf(a - .16f, 0), 2);
            float fade = sstep(3, .8f, a) * (a > 1.3f ? .45f + .55f*sinf(a*34 + i*5) : 1); if (fade <= .01f) continue;
            glow(p, .62f, mulf(k, 2.4f*fade)); beam(p, o, .10f, 0, mulf(k, 1.6f*fade));
        }
    }
}
static void sc_finale(float t, float beat, Levels l, Frame *f) {
    night(f); float a = -.32f + .022f*cam;
    f->eye = v3(sinf(a)*23, 5.2f + .06f*cam, cosf(a)*23); f->at = v3(0, 7.2f, 0); f->fov = .98f; f->moonsize = 0; f->aurora = .8f; f->fog = .009f;
    f->shcenter = v3(0, 2, 0); f->shradius = 22; f->snow = 2600;
    light(f, v3(0, 9.5f, 1), 15, v3(1,.68f,.25f)); light(f, v3(-4.6f,2.7f,5.2f), 9, v3(1.5f,.85f,.32f)); light(f, v3(4.6f,2.7f,5.2f), 9, v3(1.5f,.85f,.32f));
    fireworks(t, length, f); village(t, l); bigtree(T(0, 0, 1), 8.4f, beat, t, l, true);
    snowman(-3.4f, 7.4f, .1f, t); snowman(3.5f, 7.8f, -.2f, t*1.1f);
}
void scene_draw(int sc, float t, float dur, float beat, Levels l, Frame *f) {
    static void (*const fn[SC_COUNT])(float, float, Levels, Frame *) = {sc_tree, sc_tree, sc_village, sc_ornaments, sc_tunnel, sc_manger, sc_finale};
    length = dur; stretch = dur / (float)section_len(sc); cam = t / stretch;
    *f = (Frame){0}; fn[sc](t, beat, l, f);
}
