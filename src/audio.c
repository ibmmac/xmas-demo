// SDL audio output. The synth always runs, since it is the show clock; radio is crossfaded on top.
#include <string.h>
#include "demo.h"

static SDL_AudioDeviceID dev; static SDL_AudioSpec spec;
static double base_t; static uint64_t stamp;         // show time of the buffer that is starting to play
static float vol = .8f, mix_r; static bool want_radio, lost, paused;
static Levels lev; static float lo, mid;

static void SDLCALL callback(void *u, Uint8 *stream, int bytes) {
    (void)u;
    static float rb[2 * 8192]; float *o = (float *)stream; int n = bytes / 8;
    base_t = synth_time(); stamp = SDL_GetPerformanceCounter();
    synth_render(o, n);
    lev = synth_levels();
    int got = 0;
    if (n > 8192) n = 8192;
    if (want_radio || mix_r > 0) {
        got = radio_read(rb, n);
        memset(rb + 2 * got, 0, sizeof(float) * 2 * (n - got));
        if (got < n && want_radio) { want_radio = false; lost = true; }
    }
    float el = 0, em = 0, eh = 0, target = want_radio ? 1 : 0;
    for (int i = 0; i < n; i++) {
        mix_r += clampf(target - mix_r, -1.f / SR, 1.f / SR);     // one second crossfade
        float m = (rb[2*i] + rb[2*i+1]) * .5f;
        if (got) { lo += (m - lo) * .02f; mid += (m - mid) * .25f; el += lo * lo; em += (mid-lo)*(mid-lo); eh += (m-mid)*(m-mid); }
        float a = sqrtf(1 - mix_r), b = mix_r > 0 ? sqrtf(mix_r) : 0;
        for (int c = 0; c < 2; c++) o[2*i+c] = clampf((o[2*i+c] * a + (b > 0 ? rb[2*i+c] * b : 0)) * vol, -1, 1);
    }
    if (mix_r > 0 && n) {
        Levels r = {clampf(sqrtf(em/n)*5, 0, 1), clampf(sqrtf(eh/n)*9, 0, 1), clampf(sqrtf(el/n)*5, 0, 1), clampf(sqrtf(el/n)*6 - .4f, 0, 1)};
        lev.lead = mixf(lev.lead, r.lead, mix_r); lev.arp = mixf(lev.arp, r.arp, mix_r);
        lev.bass = mixf(lev.bass, r.bass, mix_r); lev.drum = mixf(lev.drum, r.drum, mix_r);
    }
}
bool audio_open(void) {
    SDL_AudioSpec w = {.freq = SR, .format = AUDIO_F32SYS, .channels = 2, .samples = 1024, .callback = callback};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) || !(dev = SDL_OpenAudioDevice(NULL, 0, &w, &spec, 0))) return false;
    stamp = SDL_GetPerformanceCounter(); base_t = synth_time();
    SDL_PauseAudioDevice(dev, 0);
    return true;
}
void audio_close(void) { if (dev) SDL_CloseAudioDevice(dev); dev = 0; }
void audio_pause(bool p) { paused = p; if (dev) SDL_PauseAudioDevice(dev, p); }
void audio_seek(double t) {
    SDL_LockAudioDevice(dev); synth_seek(t); base_t = synth_time(); stamp = SDL_GetPerformanceCounter(); SDL_UnlockAudioDevice(dev);
}
double audio_time(void) {
    SDL_LockAudioDevice(dev);
    double e = (double)(SDL_GetPerformanceCounter() - stamp) / SDL_GetPerformanceFrequency(), len = (double)spec.samples / SR;
    double t = base_t + (paused ? 0 : e < len * 2 ? e : len * 2) - len;    // what is audible now, about one buffer late
    SDL_UnlockAudioDevice(dev);
    return t < 0 ? t + SHOW_LEN : fmod(t, SHOW_LEN);
}
Levels audio_levels(void) { SDL_LockAudioDevice(dev); Levels l = lev; SDL_UnlockAudioDevice(dev); return l; }
void audio_volume(float v) { SDL_LockAudioDevice(dev); vol = v; SDL_UnlockAudioDevice(dev); }
void audio_use_radio(bool on) { SDL_LockAudioDevice(dev); want_radio = on; lost = false; SDL_UnlockAudioDevice(dev); }
bool audio_radio_lost(void) { SDL_LockAudioDevice(dev); bool l = lost; lost = false; SDL_UnlockAudioDevice(dev); return l; }
