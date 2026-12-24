// Public-domain carols, arranged for this demo. "e5:1.5" = note:beats, "-" = rest; chords "Am:3".
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo.h"

#define JV "g4:1 e5:1 d5:1 c5:1 g4:3 g4:.5 g4:.5 g4:1 e5:1 d5:1 c5:1 a4:4 a4:1 f5:1 e5:1 d5:1 b4:4 g5:1 g5:1 f5:1 d5:1 e5:4 " \
           "g4:1 e5:1 d5:1 c5:1 g4:4 g4:1 e5:1 d5:1 c5:1 a4:3 a4:1 a4:1 f5:1 e5:1 d5:1 g5:1 g5:1 g5:1 g5:1 a5:1 g5:1 f5:1 d5:1 c5:2 g5:2 "
#define JVc "C:4 C:4 C:4 F:4 Dm:4 G:4 G:4 C:4 C:4 C:4 C:4 F:4 F:4 G:4 G:4 C:4 "
#define JC "e5:1 e5:1 e5:2 e5:1 e5:1 e5:2 e5:1 g5:1 c5:1.5 d5:.5 e5:4 f5:1 f5:1 f5:1.5 f5:.5 f5:1 e5:1 e5:1 e5:.5 e5:.5 e5:1 d5:1 d5:1 e5:1 d5:2 g5:2 " \
           "e5:1 e5:1 e5:2 e5:1 e5:1 e5:2 e5:1 g5:1 c5:1.5 d5:.5 e5:4 f5:1 f5:1 f5:1.5 f5:.5 f5:1 e5:1 e5:1 e5:.5 e5:.5 g5:1 g5:1 f5:1 d5:1 c5:4 "
#define JCc "C:4 C:4 C:4 C:4 F:4 C:4 D:4 G:4 C:4 C:4 C:4 C:4 F:4 C:4 G:4 C:4 "
#define DA "g5:1.5 f5:.5 e5:1 d5:1 c5:1 d5:1 e5:1 c5:1 d5:.5 e5:.5 f5:.5 d5:.5 e5:1.5 d5:.5 c5:1 b4:1 c5:2 "
#define DAc "C:4 C:4 G:2 C:2 G:2 C:2 "
#define DECK DA DA "d5:1.5 e5:.5 f5:1 d5:1 e5:1.5 f5:.5 g5:1 d5:1 e5:.5 f#5:.5 g5:1 a5:.5 b5:.5 c6:1 b5:1 a5:1 g5:2 " \
             "g5:1.5 f5:.5 e5:1 d5:1 c5:1 d5:1 e5:1 c5:1 a5:.5 a5:.5 a5:.5 a5:.5 g5:1.5 f5:.5 e5:1 d5:1 c5:2 "
#define DECKc DAc DAc "G:4 C:2 G:2 C:2 Am:2 D:2 G:2 C:4 C:4 F:2 C:2 G:2 C:2 "
#define WR "c5:1 c5:.5 d5:.5 c5:.5 b4:.5 a4:1 a4:1 a4:1 d5:1 d5:.5 e5:.5 d5:.5 c5:.5 b4:1 g4:1 g4:1 " \
           "e5:1 e5:.5 f5:.5 e5:.5 d5:.5 c5:1 a4:1 g4:.5 g4:.5 a4:1 d5:1 b4:1 c5:2 g4:1 "
#define WRc "C:3 F:3 D:3 G:3 E:3 Am:3 F:1 G:2 C:3 "
#define WISH "-:2 g4:1 " WR "c5:1 c5:1 c5:1 b4:2 b4:1 c5:1 b4:1 a4:1 g4:2 d5:1 e5:1 d5:1 c5:1 g5:1 g4:1 g4:.5 g4:.5 a4:1 d5:1 b4:1 c5:2 g4:1 " WR
#define WISHc "C:3 " WRc "C:3 G:3 D:3 G:3 C:3 C:3 F:1 G:2 C:3 " WRc
#define SIL "g4:1.5 a4:.5 g4:1 e4:3 g4:1.5 a4:.5 g4:1 e4:3 d5:2 d5:1 b4:3 c5:2 c5:1 g4:3 " \
            "a4:2 a4:1 c5:1.5 b4:.5 a4:1 g4:1.5 a4:.5 g4:1 e4:3 a4:2 a4:1 c5:1.5 b4:.5 a4:1 g4:1.5 a4:.5 g4:1 e4:3 " \
            "d5:2 d5:1 f5:1.5 d5:.5 b4:1 c5:3 e5:3 c5:1 g4:1 e4:1 g4:1.5 f4:.5 d4:1 c4:6 "
#define SILc "C:3 C:3 C:3 C:3 G:3 G:3 C:3 C:3 F:3 F:3 C:3 C:3 F:3 F:3 C:3 C:3 G:3 G:3 C:3 C:3 C:3 G:3 C:3 C:3 "

static Song songs[SONG_COUNT];

static int pitch(const char **p, bool octave) {
    static const int st[7] = {9, 11, 0, 2, 4, 5, 7};
    int n = st[(**p | 32) - 'a']; (*p)++;
    if (**p == '#') { n++; (*p)++; }
    return octave ? n + 12 * (*(*p)++ - '0' + 1) : n;
}
static void parse(int id, const char *mel, const char *ch) {
    Song *s = &songs[id];
    Note *N = calloc(strlen(mel) / 4 + 1, sizeof *N); Chord *C = calloc(strlen(ch) / 3 + 1, sizeof *C);
    float t = 0; char *e;
    for (const char *p = mel; *p;) {
        if (*p == ' ') { p++; continue; }
        int k = -1;
        if (*p == '-') p++; else k = pitch(&p, true);
        float d = strtof(p + 1, &e); p = e;
        if (k >= 0) N[s->nn++] = (Note){t, d, k};
        t += d;
    }
    s->beats = t; t = 0;
    for (const char *p = ch; *p;) {
        if (*p == ' ') { p++; continue; }
        int k = pitch(&p, false); bool m = *p == 'm'; if (m) p++;
        float d = strtof(p + 1, &e); p = e;
        C[s->nc++] = (Chord){t, d, k, m}; t += d;
    }
    if (fabsf(t - s->beats) > .01f) fprintf(stderr, "song %d: melody has %g beats but chords have %g\n", id, s->beats, t);
    s->n = N; s->c = C;
}
void songs_init(void) {
    parse(SONG_JINGLE, JV JC, JVc JCc);
    parse(SONG_DECK, DECK DECK, DECKc DECKc);
    parse(SONG_WISH, WISH, WISHc);
    parse(SONG_JINGLE_CHORUS, JC JC, JCc JCc);
    parse(SONG_SILENT, SIL, SILc);
}
const Song *song_get(int id) { return &songs[id]; }
