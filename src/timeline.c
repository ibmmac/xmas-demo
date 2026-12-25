// The running order, transitions and overlays.
#include <stdio.h>
#include <string.h>
#include "demo.h"

// Unless xmas.conf sets a time, scene lengths come from the music, so every cut lands on the end of a tune.
const Section SECT[SC_COUNT] = {
    [SC_BOOT]      = {"boot",      SONG_NONE,          120, 30,  0, ST_BOOT},
    [SC_TREE]      = {"tree",      SONG_JINGLE,        208, 128, 0, ST_BOUNCE},
    [SC_VILLAGE]   = {"village",   SONG_DECK,          210, 128, -2, ST_BOUNCE},
    [SC_ORNAMENTS] = {"ornaments", SONG_WISH,          144, 75,  0, ST_WALTZ},
    [SC_TUNNEL]    = {"tunnel",    SONG_JINGLE_CHORUS, 248, 128, 2, ST_DANCE},
    [SC_MANGER]    = {"manger",    SONG_SILENT,        108, 72,  -2, ST_GENTLE},
    [SC_FINALE]    = {"finale",    SONG_WISH,          150, 75,  2, ST_PARTY},
};
Item SHOW[MAX_SHOW]; int SHOW_N;
double SHOW_LEN;
static const char *SCROLL[SC_COUNT] = {
    "", "SEASON'S GREETINGS FROM THE LAND OF 38911 BASIC BYTES ...   EVERY NOTE AND EVERY POLYGON IS MADE IN CODE ...   WATCH THE LIGHTS: EACH COLOUR FOLLOWS ONE VOICE OF THE SYNTH \\",
    "SNOW IS FALLING ON THE VILLAGE ...   KEEP AN EYE ON THE MOON ...   SOMEONE HAS A LOT OF DELIVERIES TO MAKE TONIGHT \\",
    "RASTER BARS!   NO CHRISTMAS DEMO IS COMPLETE WITHOUT THEM ...   NOW IN REFLECTIVE 3D ...   PLEASE DO NOT SHAKE THE PRESENTS \\",
    "HOLD ON TIGHT ...   CANDY CANE WARP DRIVE ENGAGED ...   NO SPRITES WERE HARMED IN THE MAKING OF THIS TUNNEL \\",
    "SILENT NIGHT, HOLY NIGHT ...   ALL IS CALM, ALL IS BRIGHT ...   PEACE ON EARTH AND GOODWILL TO ALL",
    "GREETINGS TO ALL SCENERS OLD AND NEW, TO EVERYONE WHO WAITED FOR A TAPE TO LOAD, AND TO YOU \\ ...   MERRY CHRISTMAS! \\" };

double section_len(int sc) { return SECT[sc].beats * 60 / SECT[sc].bpm; }
bool timeline_add(int sc, double secs) {
    if (SHOW_N == MAX_SHOW) return false;
    SHOW[SHOW_N++] = (Item){.sc = sc, .dur = secs > 0 ? secs : section_len(sc)};
    return true;
}
void timeline_init(void) {
    if (!SHOW_N) for (int i = 0; i < SC_COUNT; i++) timeline_add(i, 0);
    double t = 0;
    for (int i = 0; i < SHOW_N; i++) {
        Item *I = &SHOW[i]; double len = section_len(I->sc);
        I->start = t; t += I->dur;
        I->loops = 1; while (I->dur - I->loops * len >= 2) I->loops++;   // do not restart the tune for a last moment
        I->cut = I->sc != SC_BOOT && I->loops * len > I->dur + .05;
    }
    SHOW_LEN = t;
}
int timeline_at(double t) {
    int i = SHOW_N - 1;
    while (i > 0 && t < SHOW[i].start) i--;
    return i;
}
static bool quiet(int sc) { return sc == SC_BOOT || sc == SC_MANGER || sc == SC_FINALE; }   // these fade; the rest use raster bars
void timeline_draw(double t, Levels l, const char *radio, const char *status, unsigned fbo) {
    int it = timeline_at(t), sc = SHOW[it].sc, prev = SHOW[(it + SHOW_N - 1) % SHOW_N].sc; const Item *next = &SHOW[(it + 1) % SHOW_N];
    float dur = (float)SHOW[it].dur, lt = (float)(t - SHOW[it].start), left = dur - lt;
    bool boot = sc == SC_BOOT; Post p = {0};
    int draw = sc; float st = lt, sdur = dur, bt = 0;
    if (boot) {                        // tears open into whatever comes next
        float len = (float)section_len(SC_BOOT); bt = lt * (len / dur);
        p.boot = 1; p.tear = bt < BOOT_TEAR ? 0 : (bt - BOOT_TEAR) / (len - BOOT_TEAR);
        draw = next->sc; sdur = (float)next->dur; st = lt - dur;
        if (draw == SC_BOOT) { draw = SC_TREE; sdur = (float)section_len(SC_TREE); }
        gfx_boot_target(); text_boot(bt);
    }
    if (!boot || bt >= BOOT_TEAR) {
        Frame f; gfx_begin();
        scene_draw(draw, st, sdur, (float)(st * SECT[draw].bpm / 60), l, &f);
        gfx_scene(&f, (float)t, l);
    }
    if (!boot) {
        const float W = .55f;
        if (prev != SC_BOOT) {
            if (quiet(sc) || quiet(prev)) p.fade = 1 - sstep(0, sc == SC_MANGER ? 2.2f : 1, lt);
            else p.bars = clampf(1 - lt / W, 0, 1);
        }
        if (quiet(sc) || quiet(next->sc)) p.fade = fmaxf(p.fade, sstep(quiet(sc) ? 1.8f : 1.0f, 0, left));
        else p.bars = fmaxf(p.bars, clampf(1 - left / W, 0, 1));
    }
    gfx_composite(p, (float)t, fbo);
    if (!boot) {
        float a = sstep(.6f, 1.6f, lt) * sstep(.3f, 1.2f, left);
        bool calm = sc == SC_MANGER;
        static char title[400]; const char *msg = g_message[sc] ? g_message[sc] : SCROLL[sc];
        if (radio && *radio) { snprintf(title, sizeof title, "ON THE RADIO: %s", radio); msg = title; }
        if (*msg && !calm) text_copper((float)t, a);
        if (*msg) text_scroller(msg, lt, calm, a);
        if (sc == SC_FINALE) text_greeting(lt, dur);
    }
    if (status && *status) {
        float s = floorf(g_h / 360.f); if (s < 1) s = 1;
        float w = strlen(status) * 8 * s;
        text_rect(12*s, 12*s, w + 12*s, 20*s, PAL[6], .85f); text_str(18*s, 18*s, s, status, PAL[3], 1);
    }
    text_flush(g_w, g_h);
}
