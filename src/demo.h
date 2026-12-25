#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <SDL.h>
#include "vecmath.h"

// ---- mesh.c
typedef struct { float p[3], n[3], uv[2]; } Vertex;
typedef struct { Vertex *v; int nv; unsigned *i; int ni; } MeshData;
typedef enum { M_CUBE, M_SPHERE, M_BALL, M_DOT, M_CYL, M_CONE, M_NEEDLE, M_PRISM, M_TORUS, M_BOW, M_HALO,
               M_STAR, M_ROBE, M_CANE, M_FIR, M_PINE, M_STRAWBED, M_CRIBSTRAW, M_FLEECE, M_TERRAIN, M_COUNT } Mesh;
MeshData mesh_build(Mesh m);
float terrain(float x, float z);

// ---- gfx.c
enum { P_PLAIN, P_STRIPE, P_SNOW, P_WOOD, P_NOFOG, P_SAND, P_STRAW, P_BAKED };   // P_BAKED: colour comes from uv.x, see mesh.c
enum { SKY_NIGHT, SKY_BARS, SKY_SPACE };
typedef struct {                       // everything a scene decides about one frame
    vec3 eye, at; float fov, roll;
    int sky; vec3 top, hor, moon; float moonsize, stars, aurora;
    vec3 sundir, suncol, ambup, ambdn; float fog;
    vec3 shcenter; float shradius;     // shadow volume; radius 0 = no shadows
    int snow; float exposure;
    struct { vec3 p; float r; vec3 c; } light[4]; int nlights;
} Frame;
typedef struct { float boot, tear, bars, fade; } Post;
typedef struct { float lead, arp, bass, drum; } Levels;
extern const vec3 PAL[16];             // C64-inspired palette, sRGB
extern int g_w, g_h;                   // output size in pixels
extern float g_scale;                  // internal 3D resolution factor
extern int g_msaa;
extern bool g_shadows;

bool gfx_init(void);
void gfx_resize(int w, int h);
void gfx_begin(void);
void put(Mesh m, mat4 M, vec3 col, float emis, float refl, int pat, float param);
void glow(vec3 p, float size, vec3 col);
void beam(vec3 a, vec3 b, float wa, float wb, vec3 col);
void gfx_scene(const Frame *f, float t, Levels l);
void gfx_boot_target(void);            // direct text drawing at the 384x272 boot screen
void gfx_composite(Post p, float t, unsigned fbo);
unsigned gfx_capture_fbo(void);
void gfx_read(uint8_t *rgb);
void gfx_finish(void);
void gfx_text_draw(const float *v, int nverts, int w, int h);
void gfx_font(const uint8_t *px, int w, int h);

// ---- text.c
void text_init(void);
void text_rect(float x, float y, float w, float h, vec3 c, float a);
void text_char(float x, float y, float s, char ch, vec3 top, vec3 bot, float a);
void text_str(float x, float y, float s, const char *str, vec3 c, float a);
void text_flush(int w, int h);
void text_boot(float t);
void text_scroller(const char *msg, float t, float calm, float alpha);
void text_copper(float t, float alpha);
void text_greeting(float t, float dur);

// ---- timeline.c
enum { SC_BOOT, SC_TREE, SC_VILLAGE, SC_ORNAMENTS, SC_TUNNEL, SC_MANGER, SC_FINALE, SC_COUNT };
#define MAX_SHOW 64
typedef struct { const char *name; int song; double bpm; int beats, transpose, style; } Section;
typedef struct { int sc; double start, dur; int loops; bool cut; } Item;   // one screen of the show; cut = ends in mid-tune
extern const Section SECT[SC_COUNT];
extern Item SHOW[MAX_SHOW];
extern int SHOW_N;
extern double SHOW_LEN;
bool timeline_add(int sc, double secs);   // secs 0 = as long as the tune; false when full
void timeline_init(void);              // works out start times; adds every scene if none was added
double section_len(int sc);            // length of the tune in seconds
int timeline_at(double t);             // index into SHOW
void timeline_draw(double t, Levels l, const char *radio_title, const char *status, unsigned fbo);
#define BOOT_TEAR 11.5f                // in the boot screen's own time, before it is stretched to its length
int boot_typed(float t);               // how many characters have been typed

// ---- scenes.c
void scene_draw(int sc, float t, float dur, float beat, Levels l, Frame *f);

// ---- config.c
#define MAX_MESSAGE 1000
extern char g_station[1024], g_config_msg[100];
extern const char *g_message[SC_COUNT];   // scroll text set in xmas.conf; NULL = built in, "" = none
extern float g_tunnel_speed;
bool config_load(const char *path);    // NULL = xmas.conf beside the program, if there is one

// ---- songs.c
typedef struct { float start, dur; int note; } Note;            // beats; note = MIDI number
typedef struct { float start, dur; int root; bool minor; } Chord;
typedef struct { const Note *n; int nn; const Chord *c; int nc; float beats; } Song;
enum { SONG_NONE, SONG_JINGLE, SONG_DECK, SONG_WISH, SONG_JINGLE_CHORUS, SONG_SILENT, SONG_COUNT };
void songs_init(void);
const Song *song_get(int id);

// ---- synth.c
#define SR 44100
enum { ST_BOOT, ST_BOUNCE, ST_WALTZ, ST_DANCE, ST_GENTLE, ST_PARTY };
void synth_seek(double t);
double synth_time(void);
void synth_render(float *stereo, int frames);
Levels synth_levels(void);

// ---- radio.c
typedef enum { RADIO_OFF, RADIO_CONNECTING, RADIO_PLAYING, RADIO_ERROR } RadioState;
bool radio_available(void);
void radio_start(const char *url);
void radio_stop(void);
RadioState radio_state(void);
int radio_read(float *stereo, int frames);   // audio thread; never blocks
void radio_info(char *title, int tn, char *err, int en);

// ---- audio.c
bool audio_open(void);
void audio_close(void);
void audio_pause(bool p);
void audio_seek(double t);
double audio_time(void);
Levels audio_levels(void);
void audio_volume(float v);
void audio_use_radio(bool on);
bool audio_radio_lost(void);           // true once if radio ran dry and synth took over
