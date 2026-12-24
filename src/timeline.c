// The running order, transitions and overlays.
#include <stdio.h>
#include <string.h>
#include "demo.h"

// Scene lengths come from the music, so every cut lands on the end of a tune.
Section SECT[SC_COUNT] = {
    [SC_BOOT]      = {"boot",      SONG_NONE,          120, 30,  0, ST_BOOT,   0, 0},
    [SC_TREE]      = {"tree",      SONG_JINGLE,        208, 128, 0, ST_BOUNCE, 0, 0},
    [SC_VILLAGE]   = {"village",   SONG_DECK,          210, 128, -2, ST_BOUNCE, 0, 0},
    [SC_ORNAMENTS] = {"ornaments", SONG_WISH,          144, 75,  0, ST_WALTZ,  0, 0},
    [SC_TUNNEL]    = {"tunnel",    SONG_JINGLE_CHORUS, 248, 128, 2, ST_DANCE,  0, 0},
    [SC_MANGER]    = {"manger",    SONG_SILENT,        108, 72,  -2, ST_GENTLE, 0, 0},
    [SC_FINALE]    = {"finale",    SONG_WISH,          150, 75,  2, ST_PARTY,  0, 0},
};
double SHOW_LEN;
static const char *SCROLL[SC_COUNT] = {
    "", "SEASON'S GREETINGS FROM THE LAND OF 38911 BASIC BYTES ...   EVERY NOTE AND EVERY POLYGON IS MADE IN CODE ...   WATCH THE LIGHTS: EACH COLOUR FOLLOWS ONE VOICE OF THE SYNTH \\",
    "SNOW IS FALLING ON THE VILLAGE ...   KEEP AN EYE ON THE MOON ...   SOMEONE HAS A LOT OF DELIVERIES TO MAKE TONIGHT \\",
    "RASTER BARS!   NO CHRISTMAS DEMO IS COMPLETE WITHOUT THEM ...   NOW IN REFLECTIVE 3D ...   PLEASE DO NOT SHAKE THE PRESENTS \\",
    "HOLD ON TIGHT ...   CANDY CANE WARP DRIVE ENGAGED ...   NO SPRITES WERE HARMED IN THE MAKING OF THIS TUNNEL \\",
    "SILENT NIGHT, HOLY NIGHT ...   ALL IS CALM, ALL IS BRIGHT ...   PEACE ON EARTH AND GOODWILL TO ALL",
    "GREETINGS TO ALL SCENERS OLD AND NEW, TO EVERYONE WHO WAITED FOR A TAPE TO LOAD, AND TO YOU \\ ...   MERRY CHRISTMAS! \\" };

void timeline_init(void) {
    double t = 0;
    for (int i = 0; i < SC_COUNT; i++) { SECT[i].start = t; SECT[i].dur = SECT[i].beats * 60 / SECT[i].bpm; t += SECT[i].dur; }
    SHOW_LEN = t;
}
int timeline_at(double t) {
    int i = SC_COUNT - 1;
    while (i > 0 && t < SECT[i].start) i--;
    return i;
}
void timeline_draw(double t, Levels l, const char *radio, const char *status, unsigned fbo) {
    int sc = timeline_at(t); float lt = (float)(t - SECT[sc].start), left = (float)SECT[sc].dur - lt;
    bool boot = sc == SC_BOOT; Post p = {0};
    int draw = sc; float st = lt;
    if (boot) {
        p.boot = 1; p.tear = lt < BOOT_TEAR ? 0 : (lt - BOOT_TEAR) / ((float)SECT[0].dur - BOOT_TEAR);
        draw = SC_TREE; st = lt - (float)SECT[0].dur;
        gfx_boot_target(); text_boot(lt);
    }
    if (!boot || lt >= BOOT_TEAR) {
        Frame f; gfx_begin();
        scene_draw(draw, st, (float)(st * SECT[draw].bpm / 60), l, &f);
        gfx_scene(&f, (float)t, l);
    }
    if (!boot) {
        const float W = .55f;
        bool fin = sc == SC_MANGER || sc == SC_TREE, fout = sc == SC_TUNNEL || sc == SC_MANGER || sc == SC_FINALE;
        if (fin && sc == SC_MANGER) p.fade = 1 - sstep(0, 2.2f, lt); else if (sc != SC_TREE) { if (sc == SC_FINALE) p.fade = 1 - sstep(0, 1, lt); else p.bars = clampf(1 - lt / W, 0, 1); }
        if (fout) p.fade = fmaxf(p.fade, sstep(sc == SC_TUNNEL ? 1.0f : 1.8f, 0, left)); else p.bars = fmaxf(p.bars, clampf(1 - left / W, 0, 1));
    }
    gfx_composite(p, (float)t, fbo);
    if (!boot) {
        float a = sstep(.6f, 1.6f, lt) * sstep(.3f, 1.2f, left);
        bool calm = sc == SC_MANGER;
        if (!calm) text_copper((float)t, a);
        static char msg[400];
        if (radio && *radio) { snprintf(msg, sizeof msg, "ON THE RADIO: %s", radio); text_scroller(msg, lt, calm, a); }
        else text_scroller(SCROLL[sc], lt, calm, a);
        if (sc == SC_FINALE) text_greeting(lt);
    }
    if (status && *status) {
        float s = floorf(g_h / 360.f); if (s < 1) s = 1;
        float w = strlen(status) * 8 * s;
        text_rect(12*s, 12*s, w + 12*s, 20*s, PAL[6], .85f); text_str(18*s, 18*s, s, status, PAL[3], 1);
    }
    text_flush(g_w, g_h);
}
