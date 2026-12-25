// SID-inspired synth: pulse lead with PWM, 50 Hz chord arpeggio, filtered bass, noise drums, echo.
#include <string.h>
#include "demo.h"

typedef struct { double ph; float env; bool gate; int stage; float f; } Osc;
static int64_t pos; static int sec = -1, loop; static bool faded;
static Osc lead, arp, bass;
static int ni, step; static int arpnote[4]; static float lead_mul;
static float kick, kickph, snare, hat, tick, ring_t;
static uint32_t lfsr = 0x7ffff8;
static float bp, lp, hp_z, clicks;
#define EL 32768
static float echo[2][EL]; static int ew;
static Levels lev;

static float mtof(float m) { return 440 * powf(2, (m - 69) / 12); }
static float noise(void) { // the 23-bit shift register idea used by the SID noise waveform
    uint32_t b = ((lfsr >> 22) ^ (lfsr >> 17)) & 1;
    lfsr = ((lfsr << 1) | b) & 0x7fffff;
    return (float)(lfsr & 0xffff) / 32768.f - 1;
}
static float blep(double t, double dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1; }
    if (t > 1 - dt) { t = (t - 1) / dt; return t * t + t + t + 1; }
    return 0;
}
static float pulse(Osc *o, float w) {
    double dt = o->f / SR; o->ph += dt; if (o->ph >= 1) o->ph -= 1;
    double p2 = o->ph + 1 - w; if (p2 >= 1) p2 -= 1;
    return (o->ph < w ? 1 : -1) + blep(o->ph, dt) - blep(p2, dt) - (2 * w - 1);
}
static float saw(Osc *o) {
    double dt = o->f / SR; o->ph += dt; if (o->ph >= 1) o->ph -= 1;
    return 2 * o->ph - 1 - blep(o->ph, dt);
}
static float triw(Osc *o) { o->ph += o->f / SR; if (o->ph >= 1) o->ph -= 1; return 4 * fabs(o->ph - .5) - 1; }
static float adsr(Osc *o, float a, float d, float s, float r) {
    if (!o->gate) o->env -= o->env / (r * SR);
    else if (o->stage == 0) { o->env += 1 / (a * SR); if (o->env >= 1) { o->env = 1; o->stage = 1; } }
    else o->env += (s - o->env) / (d * SR);
    return o->env;
}
static void on(Osc *o, float f) { o->f = f; o->gate = true; o->stage = 0; }

void synth_seek(double t) {
    t = fmod(t, SHOW_LEN); if (t < 0) t += SHOW_LEN;
    pos = (int64_t)(t * SR); sec = -1; faded = false;
    memset(echo, 0, sizeof echo); bp = lp = hp_z = clicks = 0;
    memset(&lead, 0, sizeof lead); memset(&arp, 0, sizeof arp); memset(&bass, 0, sizeof bass);
    kick = snare = hat = tick = 0;
}
double synth_time(void) { return (double)pos / SR; }
Levels synth_levels(void) { return lev; }

static const Chord *chord_at(const Song *s, float b) {
    for (int i = 0; i < s->nc; i++) if (b < s->c[i].start + s->c[i].dur) return &s->c[i];
    return &s->c[s->nc - 1];
}
static void steps(const Section *S, const Song *g, int st) { // called once per half beat
    const Chord *c = chord_at(g, st * .5f); int beat = st / 2, half = st & 1, tr = S->transpose;
    int root = c->root + tr, third = c->minor ? 3 : 4;
    int lo = 36 + root; if (lo > 43) lo -= 12;
    int a0 = 60 + root; if (a0 > 67) a0 -= 12;
    arpnote[0] = a0; arpnote[1] = a0 + third; arpnote[2] = a0 + 7; arpnote[3] = a0 + 12;
    int bar3 = beat % 3, bar4 = beat % 4;
    switch (S->style) {
    case ST_BOUNCE:
        if (!half && !(bar4 & 1)) on(&bass, mtof(lo + (bar4 == 2 ? 7 : 0))); else if (!half) bass.gate = false;
        if (!half && (bar4 & 1)) { on(&arp, 0); snare = .45f; } else if (half) arp.gate = false;
        if (!half && bar4 == 0) { kick = .8f; kickph = 0; }
        if (!half) ring_t = 1; else ring_t = .5f;
        break;
    case ST_WALTZ: case ST_PARTY:
        if (!half && bar3 == 0) { on(&bass, mtof(lo)); kick = .8f; kickph = 0; } else if (!half && bar3 == 2) bass.gate = false;
        if (!half && bar3) { on(&arp, 0); snare = S->style == ST_PARTY ? .6f : .3f; } else if (half) arp.gate = false;
        if (S->style == ST_PARTY) { hat = .5f; if (!half && bar3 == 2) on(&bass, mtof(lo + 7)); }
        if (!half) ring_t = .8f;
        break;
    case ST_DANCE:
        on(&bass, mtof(lo + (half ? 12 : 0)));
        if (st % 4 == 0) { kick = 1; kickph = 0; }
        if (st % 8 == 4) snare = .8f;
        if (st % 4 == 2) hat = .8f;
        if (st % 4 == 1 || st % 4 == 2) on(&arp, 0); else arp.gate = false;
        break;
    case ST_GENTLE: {
        static const int pat[6] = {0, 1, 2, 3, 2, 1};
        if (st % 6 == 0) on(&bass, mtof(lo));
        arp.f = 0; on(&arp, mtof(arpnote[pat[st % 6]] + 12)); break; }
    }
}
void synth_render(float *out, int n) {
    int64_t end = (int64_t)(SHOW_LEN * SR);
    for (int i = 0; i < n; i++, pos++) {
        if (pos >= end) { pos = 0; sec = -1; }
        double t = (double)pos / SR; int q = timeline_at(t);
        const Item *I = &SHOW[q]; const Section *S = &SECT[I->sc]; const Song *g = song_get(S->song);
        double lt = t - I->start, len = section_len(I->sc);
        int lp_n = (int)(lt / len); if (lp_n >= I->loops) lp_n = I->loops - 1;     // the tune repeats in a long scene
        float beat = (float)(lt * S->bpm / 60 - (double)lp_n * S->beats);
        if (q != sec) {
            if (faded) lead.env = arp.env = bass.env = kick = snare = hat = ring_t = bp = lp = 0;   // stay silent after a fade
            sec = q; loop = lp_n; faded = I->cut; step = (int)floorf(beat * 2) - 1; lead.gate = arp.gate = bass.gate = false; ni = 0;
            while (ni < g->nn && g->n[ni].start < beat - .02f) ni++;
        }
        if (lp_n != loop) { loop = lp_n; ni = 0; lead.gate = false; }
        bool gentle = S->style == ST_GENTLE, boot = I->sc == SC_BOOT;
        int st = (int)floorf(beat * 2);
        if (st != step) { step = st; if (!boot && st * .5f < g->beats) steps(S, g, st); else arp.gate = bass.gate = false; }
        if (ni < g->nn && beat >= g->n[ni].start) { on(&lead, mtof(g->n[ni].note + S->transpose + (gentle ? 12 : 0))); lead_mul = 1; ni++; }
        else if (ni > 0 && lead.gate && beat > g->n[ni-1].start + g->n[ni-1].dur * .88f) lead.gate = false;

        float frame = floorf(t * 50), m = 0, L = 0, R = 0, no = noise();
        if (boot) {
            double bt = lt * (len / I->dur);                    // boot time, stretched to the scene's length
            int ty = boot_typed(bt);
            if (ty != (int)clicks) { if (ty > (int)clicks) tick = 1; clicks = ty; }
            float ld = (bt > 4.8 && bt < 9.4) ? .05f : 0;     // tape-style loader chatter
            if (ld > 0) { float r = hash1((int)(lt * 90)); arp.f = 250 + 1900 * r * r; m += ld * pulse(&arp, .5f); }
            if (bt > BOOT_TEAR - .6) {                          // riser into the first scene
                float k = (bt - BOOT_TEAR + .6) / 4.1; static const int up[4] = {0, 4, 7, 12};
                lead.f = mtof(48 + up[(int)frame & 3] + 12 * (((int)frame >> 2) & 1) + 5 * floorf(k * 3)); lead.env = k;
                m += .11f * k * pulse(&lead, .5f - .3f * k) + .06f * k * k * no;
            } else lead.env = 0;
            m += tick * .12f * no; tick *= .9975f;
            L = R = m;
        } else {
            float vib = 1 + .005f * sinf(t * 34) * (lead.stage ? 1 : 0), f0 = lead.f;
            lead.f = f0 * vib;
            float le, ae, be, l, a, b;
            if (gentle) {
                le = adsr(&lead, .03f, .5f, .6f, .25f); l = (triw(&lead) * .85f + .15f * sinf(TAU * lead.ph * 2)) * le * .34f;
                ae = adsr(&arp, .004f, .22f, 0, .1f); a = triw(&arp) * ae * .12f;
                be = adsr(&bass, .02f, .9f, .4f, .3f); b = triw(&bass) * be * .24f;
            } else {
                le = adsr(&lead, .004f, .16f, .55f, .06f); l = pulse(&lead, .5f + .3f * sinf(t * 2.3f)) * le * .15f;
                arp.f = mtof(arpnote[(int)frame % (S->style == ST_DANCE ? 4 : 3)] + (S->style == ST_DANCE ? 0 : 0));
                ae = adsr(&arp, .003f, .12f, .35f, .05f); a = pulse(&arp, .25f + .1f * sinf(t * 1.1f)) * ae * .085f;
                be = adsr(&bass, .003f, .18f, .5f, .05f); b = saw(&bass) * be * .3f;
            }
            lead.f = f0;
            float cut = gentle ? 1800 : 350 + 1500 * be * be + 500 * sinf(t * .7f), fc = 2 * sinf(PIf * clampf(cut, 80, 6000) / SR);
            lp += fc * bp; float h = b - lp - .55f * bp; bp += fc * h; b = lp;    // resonant low-pass
            float d = 0;
            if (!gentle) {
                kick *= .99982f; kickph += (45 + 130 * kick * kick * kick) / SR; d += sinf(TAU * kickph) * kick * kick * .4f;
                snare *= .9995f; hat *= .9985f; ring_t *= .9990f;
                float hi = no - hp_z; hp_z = no;
                d += no * snare * snare * .13f + hi * (hat * hat * .07f + ring_t * ring_t * .035f);
            } else kick = snare = hat = ring_t = 0;
            m = l + a * .8f; L = m * .95f + b + d + a * .25f; R = m * .95f + b + d - a * .1f;
            float dr = kick * kick + snare * .6f;
            lev.lead += (le - lev.lead) * .002f; lev.arp += (ae - lev.arp) * .002f; lev.bass += (be - lev.bass) * .002f; lev.drum += (dr - lev.drum) * .004f;
        }
        if (I->cut) { float k = clampf(I->dur - lt, 0, 1); m *= k; L *= k; R *= k; }     // stopped in mid-tune: fade out
        if (boot) { lev.lead = lead.env; lev.arp = lev.bass = lev.drum = 0; }
        int dl = (int)(SR * 60 / S->bpm * (gentle ? .75f : 1.5f)); while (dl >= EL) dl /= 2;
        float eL = echo[0][(ew - dl) & (EL-1)], eR = echo[1][(ew - dl * 2 / 3) & (EL-1)];
        echo[0][ew] = m * .5f + eR * .42f; echo[1][ew] = m * .5f + eL * .42f; ew = (ew + 1) & (EL-1);
        float w = gentle ? .55f : .34f;
        out[2*i] = tanhf((L + eL * w) * 1.5f) * .8f; out[2*i+1] = tanhf((R + eR * w) * 1.5f) * .8f;
    }
}
