#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "demo.h"

static SDL_Window *win; static SDL_GLContext ctx;
static bool no_audio;

static void usage(void) {
    puts("usage: xmas [options]\n"
         "  -f, --fullscreen     start fullscreen\n"
         "  --size WxH           window size (default 1280x720)\n"
         "  --scale S            3D resolution factor 0.3-1 (default: automatic)\n"
         "  --msaa N             antialiasing samples (default 4, 0 = off)\n"
         "  --no-shadows         turn off shadows (faster)\n"
         "  --start T            start at T seconds\n"
         "  --config FILE        settings: screens, times and radio station\n"
         "                       (default: xmas.conf beside the program)\n"
         "  --radio URL          station for the M key, instead of the one in the settings\n"
         "  --no-audio           run silently\n"
         "  --exit-after N       quit after N seconds\n"
         "  --shot T FILE.bmp    render the frame at T seconds and exit (can be repeated)\n"
         "  --wav FILE.wav N     render N seconds of music and exit\n"
         "  --bench              sample every scene unsynchronised and report frame times\n"
         "keys: space pause, left/right scene, M synth/radio, +/- volume, F fullscreen, Esc quit");
}
static void die(const char *m) { fprintf(stderr, "xmas: %s\n", m); exit(1); }
static int write_wav(const char *fn, double secs) {
    FILE *f = fopen(fn, "wb"); if (!f) { perror(fn); return 1; }
    uint32_t n = (uint32_t)(secs * SR), bytes = n * 4, v; uint16_t h;
#define W4(x) v = (x), fwrite(&v, 4, 1, f)
#define W2(x) h = (x), fwrite(&h, 2, 1, f)
    fwrite("RIFF", 1, 4, f); W4(36 + bytes); fwrite("WAVEfmt ", 1, 8, f); W4(16); W2(1); W2(2); W4(SR); W4(SR * 4); W2(4); W2(16); fwrite("data", 1, 4, f); W4(bytes);
    float b[2048]; short s[2048];
    while (n) {
        int k = n > 1024 ? 1024 : (int)n; synth_render(b, k);
        for (int i = 0; i < k * 2; i++) s[i] = (short)(clampf(b[i], -1, 1) * 32767);
        fwrite(s, 4, k, f); n -= k;
    }
    return fclose(f) ? 1 : 0;
}
static Levels levels_at(double t) {      // run the synth up to t, so stills show the right lights
    double from = SHOW[timeline_at(t)].start; if (from < t - 3) from = t - 3;
    synth_seek(from); float b[2048];
    for (int n = (int)((t - from) * SR); n > 0; n -= 1024) synth_render(b, n > 1024 ? 1024 : n);
    return synth_levels();
}
static int shot(double t, const char *fn) {
    Levels l = levels_at(t); unsigned fbo = gfx_capture_fbo();
    timeline_draw(t, l, NULL, NULL, fbo);
    uint8_t *px = malloc((size_t)g_w * g_h * 3), *fl = malloc((size_t)g_w * g_h * 3); if (!px || !fl) die("out of memory");
    gfx_read(px);
    for (int y = 0; y < g_h; y++) memcpy(fl + (size_t)y * g_w * 3, px + (size_t)(g_h - 1 - y) * g_w * 3, (size_t)g_w * 3);
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom(fl, g_w, g_h, 24, g_w * 3, SDL_PIXELFORMAT_RGB24);
    int r = s ? SDL_SaveBMP(s, fn) : -1; if (r) fprintf(stderr, "%s: %s\n", fn, SDL_GetError());
    SDL_FreeSurface(s); free(px); free(fl); return r ? 1 : 0;
}
static void bench(void) {                 // samples the show evenly: a fixed number of frames per scene
    enum { PER_SCENE = 8 };
    double sum[MAX_SHOW] = {0}, mx[MAX_SHOW] = {0}; double fq = SDL_GetPerformanceFrequency();
    unsigned fbo = gfx_capture_fbo(); Levels l = {.5f, .5f, .5f, .5f};
    for (int i = 0; i < 3; i++) { timeline_draw(fmod(20, SHOW_LEN), l, NULL, NULL, fbo); gfx_finish(); }   // warm up
    for (int k = 0; k < SHOW_N * PER_SCENE; k++) {
        int s = k / PER_SCENE; const Item *c = &SHOW[s]; double t = c->start + c->dur * (k % PER_SCENE + .5) / PER_SCENE;
        uint64_t a = SDL_GetPerformanceCounter();
        timeline_draw(t, l, NULL, NULL, fbo); gfx_finish();
        double ms = (SDL_GetPerformanceCounter() - a) * 1000 / fq;
        sum[s] += ms; if (ms > mx[s]) mx[s] = ms;
        SDL_PumpEvents();
    }
    printf("%dx%d, 3D scale %.2f, msaa %d\n%-10s %8s %8s\n", g_w, g_h, g_scale, g_msaa, "scene", "avg ms", "max ms");
    for (int i = 0; i < SHOW_N; i++) printf("%-10s %8.2f %8.2f\n", SECT[SHOW[i].sc].name, sum[i] / PER_SCENE, mx[i]);
}
int main(int argc, char **argv) {
    int w = 1280, h = 720, nshots = 0; bool fs = false, dobench = false, autoscale = true;
    double start = 0, limit = 0, wavn = 0; const char *wav = NULL, *station = NULL, *config = NULL;
    struct { double t; const char *f; } shots[64];
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
#define ARG(n) (i + (n) < argc ? (void)0 : die("missing value; try --help"))
        if (!strcmp(a, "-f") || !strcmp(a, "--fullscreen")) fs = true;
        else if (!strcmp(a, "--size")) { ARG(1); if (sscanf(argv[++i], "%dx%d", &w, &h) != 2 || w < 160 || h < 100 || w > 16384 || h > 16384) die("bad --size"); }
        else if (!strcmp(a, "--scale")) { ARG(1); g_scale = clampf(atof(argv[++i]), .3f, 1); autoscale = false; }
        else if (!strcmp(a, "--no-shadows")) g_shadows = false;
        else if (!strcmp(a, "--msaa")) { ARG(1); g_msaa = atoi(argv[++i]); }
        else if (!strcmp(a, "--start")) { ARG(1); start = atof(argv[++i]); }
        else if (!strcmp(a, "--config")) { ARG(1); config = argv[++i]; }
        else if (!strcmp(a, "--radio")) { ARG(1); station = argv[++i]; }
        else if (!strcmp(a, "--no-audio")) no_audio = true;
        else if (!strcmp(a, "--exit-after")) { ARG(1); limit = atof(argv[++i]); }
        else if (!strcmp(a, "--shot")) { ARG(2); if (nshots == 64) die("too many --shot"); shots[nshots].t = atof(argv[i+1]); shots[nshots++].f = argv[i+2]; i += 2; }
        else if (!strcmp(a, "--wav")) { ARG(2); wav = argv[i+1]; wavn = atof(argv[i+2]); i += 2; }
        else if (!strcmp(a, "--bench")) dobench = true;
        else { usage(); return strcmp(a, "-h") && strcmp(a, "--help"); }
    }
    if (!config_load(config) && config) return 1;
    if (!station) station = g_station;
    songs_init(); timeline_init(); start = fmod(fmax(start, 0), SHOW_LEN); synth_seek(start);
    if (wav) return write_wav(wav, wavn > 0 ? wavn : SHOW_LEN);

    bool offline = nshots || dobench;
    SDL_SetHint(SDL_HINT_VIDEO_HIGHDPI_DISABLED, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER)) die(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    win = SDL_CreateWindow("XMAS 64", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
        (offline ? SDL_WINDOW_HIDDEN : 0) | (fs && !offline ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    if (!win || !(ctx = SDL_GL_CreateContext(win))) die(SDL_GetError());
    if (!gfx_init()) return 1;
    text_init();
    if (offline) {
        int r = 0; SDL_GL_SetSwapInterval(0); gfx_resize(w, h);
        for (int i = 0; i < nshots; i++) r |= shot(shots[i].t, shots[i].f);
        if (dobench) bench();
        SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit(); return r;
    }
    if (SDL_GL_SetSwapInterval(-1)) SDL_GL_SetSwapInterval(1);
    if (fs) SDL_ShowCursor(0);
    bool audio = !no_audio && audio_open();
    if (!audio && !no_audio) fprintf(stderr, "no audio device (%s); running silently\n", SDL_GetError());

    bool run = true, paused = false; float vol = .8f; char status[200] = "", title[256] = "", err[160] = ""; double status_until = 0, clock = start, elapsed = 0;
    bool radio_on = false, radio_live = false; double radio_stop_at = 0;
    uint64_t last = SDL_GetPerformanceCounter(); double fq = SDL_GetPerformanceFrequency(), slow = 0, slow_n = 0; int cw = 0, ch = 0;
#define SAY(...) (snprintf(status, sizeof status, __VA_ARGS__), status_until = elapsed + 4)
    if (*g_config_msg) { SAY("%s", g_config_msg); status_until = 10; }
    while (run) {
        uint64_t now = SDL_GetPerformanceCounter(); double dt = (now - last) / fq; last = now; elapsed += dt;
        double seek = -1; SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            if (e.type != SDL_KEYDOWN || e.key.repeat) continue;
            int sc = timeline_at(clock);
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE: case SDLK_q: run = false; break;
            case SDLK_SPACE: paused = !paused; if (audio) audio_pause(paused); if (paused) SAY("PAUSED"); else status_until = 0; break;
            case SDLK_RIGHT: seek = SHOW[(sc + 1) % SHOW_N].start; break;
            case SDLK_LEFT: seek = SHOW[clock - SHOW[sc].start > 2 ? sc : (sc + SHOW_N - 1) % SHOW_N].start; break;
            case SDLK_f: case SDLK_F11: fs = !fs; SDL_SetWindowFullscreen(win, fs ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); SDL_ShowCursor(!fs); break;
            case SDLK_PLUS: case SDLK_EQUALS: case SDLK_KP_PLUS: case SDLK_MINUS: case SDLK_KP_MINUS: {
                bool dn = e.key.keysym.sym == SDLK_MINUS || e.key.keysym.sym == SDLK_KP_MINUS;
                vol = clampf(vol + (dn ? -.1f : .1f), 0, 1); audio_volume(vol); SAY("VOLUME %d", (int)(vol * 10 + .5f)); break; }
            case SDLK_m:
                if (!radio_available()) SAY("RADIO NOT BUILT IN - SEE README");
                else if (!audio) SAY("NO AUDIO DEVICE");
                else if (radio_on) { audio_use_radio(false); radio_on = radio_live = false; radio_stop_at = elapsed + 1.2; SAY("SYNTH"); }
                else { audio_use_radio(false); radio_start(station); radio_on = true; radio_stop_at = 0; SAY("TUNING IN ..."); }
                break;
            }
        }
        if (radio_stop_at > 0 && elapsed > radio_stop_at) { radio_stop(); radio_stop_at = 0; }
        if (radio_on) {
            RadioState rs = radio_state(); radio_info(title, sizeof title, err, sizeof err);
            if (!radio_live && rs == RADIO_PLAYING) { audio_use_radio(true); radio_live = true; SAY("RADIO"); }
            else if (!radio_live && rs == RADIO_CONNECTING) status_until = elapsed + 1;
            if ((!radio_live && rs == RADIO_ERROR) || (radio_live && audio_radio_lost())) {
                SAY("RADIO LOST: %.120s", *err ? err : "NO DATA"); radio_on = radio_live = false; radio_stop_at = elapsed + 1.2;
            }
        }
        // The audio device is the master clock; the visual clock glides towards it to stay smooth.
        if (seek >= 0) { clock = seek; if (audio) audio_seek(seek); else synth_seek(seek); }
        else if (!paused) {
            clock += dt;
            if (audio) { double d = audio_time() - clock; if (d > SHOW_LEN / 2) d -= SHOW_LEN; if (d < -SHOW_LEN / 2) d += SHOW_LEN; clock += fabs(d) > .15 ? d : d * .05; }
            else { float b[2048]; int n = (int)(clampf(dt, 0, .5f) * SR); for (; n > 0; n -= 1024) synth_render(b, n > 1024 ? 1024 : n); }
            clock = fmod(clock + SHOW_LEN, SHOW_LEN);
        }
        int dw, dh; SDL_GL_GetDrawableSize(win, &dw, &dh);
        if (dw != cw || dh != ch) { gfx_resize(cw = dw, ch = dh); slow = slow_n = 0; }
        timeline_draw(clock, audio ? audio_levels() : synth_levels(), radio_live ? title : NULL, elapsed < status_until ? status : NULL, 0);
        SDL_GL_SwapWindow(win);
        // Lower the 3D resolution if this GPU cannot hold about 50 fps. Text stays sharp.
        if (autoscale && elapsed > 2 && dt < .5) {
            slow += dt; slow_n++;
            if (slow > 1.5) {
                if (slow / slow_n > .0205 && (g_scale > .4f || g_shadows)) {
                    if (g_scale > .4f) g_scale = fmaxf(.4f, g_scale * .78f); else g_shadows = false;
                    if (g_scale < .6f && g_msaa > 2) g_msaa = 2;
                    gfx_resize(cw, ch); fprintf(stderr, "slow GPU: 3D scale %.2f, shadows %s\n", g_scale, g_shadows ? "on" : "off");
                }
                slow = slow_n = 0;
            }
        }
        if (limit > 0 && elapsed > limit) run = false;
    }
    if (audio) audio_close();
    radio_stop();
    SDL_GL_DeleteContext(ctx); SDL_DestroyWindow(win); SDL_Quit();
    return 0;
}
