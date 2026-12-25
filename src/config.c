// xmas.conf: running order, scene lengths, messages, tunnel speed and radio station.
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "demo.h"

char g_station[1024] = "http://listen.181fm.com/181-xmix_128k.mp3";   // 181.FM Christmas Mix
const char *g_message[SC_COUNT];
float g_tunnel_speed = .5f;
char g_config_msg[100];                // first problem found, for showing in the window

static void warn(const char *fn, int line, const char *fmt, ...) {
    char m[64]; va_list ap; va_start(ap, fmt); vsnprintf(m, sizeof m, fmt, ap); va_end(ap);
    if (line) fprintf(stderr, "%s:%d: %s\n", fn, line, m); else fprintf(stderr, "%s: %s\n", fn, m);
    if (*g_config_msg) return;
    if (line) snprintf(g_config_msg, sizeof g_config_msg, "CONFIG LINE %d: %s", line, m);
    else snprintf(g_config_msg, sizeof g_config_msg, "CONFIG: %s", m);
}
static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s); while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}
// Turns UTF-8 into what the font can draw ('\\' is its heart). Returns false if the text had to be shortened.
static bool font_text(const char *s, char *out, size_t size) {
    static const char latin[] = "AAAAAA*CEEEEIIIIDNOOOOOxOUUUUYT*aaaaaa*ceeeeiiiidnooooo/ouuuuyty";   // U+00C0-00FF, * = two letters
    size_t n = 0;
    while (*s) {
        unsigned c = (unsigned char)*s++; char one[2] = {0}; const char *r = one;
        int more = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
        if (more) { c &= 0x3f >> more; while (more && (*s & 0xc0) == 0x80) { c = c << 6 | (*s++ & 0x3f); more--; } if (more) c = '?'; }
        if (c == '<' && *s == '3') { s++; r = "\\"; }
        else if (c == 0x2665 || c == 0x2764) r = "\\";
        else if (c == 0xfe0f) r = "";                       // follows an emoji heart
        else if (c == 0x2018 || c == 0x2019) r = "'";
        else if (c >= 0x201c && c <= 0x201e) r = "\"";
        else if (c >= 0x2010 && c <= 0x2015) r = "-";
        else if (c == 0x2026) r = "...";
        else if (c == 0xa0 || c == '\t') r = " ";
        else if (c == 0xc6 || c == 0xe6) r = "AE";
        else if (c == 0xdf) r = "SS";
        else if (c >= 0xc0 && c <= 0xff) one[0] = latin[c - 0xc0];
        else one[0] = c < ' ' || c > '~' || c == '\\' ? '?' : (char)c;
        size_t k = strlen(r); if (n + k >= size) { out[n] = 0; return false; }
        memcpy(out + n, r, k); n += k;
    }
    out[n] = 0; return true;
}
static int scene_named(const char *s) { int sc = 0; while (sc < SC_COUNT && strcasecmp(s, SECT[sc].name)) sc++; return sc; }
static bool is_message(const char *key) { size_t n = strlen(key); return n > 8 && isspace((unsigned char)key[n - 8]) && !strcasecmp(key + n - 7, "message"); }
static void message(const char *fn, int line, char *key, const char *val) {
    static char text[SC_COUNT][MAX_MESSAGE + 1];
    key[strlen(key) - 7] = 0; key = trim(key); int sc = scene_named(key);
    if (sc == SC_COUNT) { warn(fn, line, "unknown screen \"%.20s\"", key); return; }
    if (sc == SC_BOOT) { warn(fn, line, "boot has no scrolling message"); return; }
    if (!font_text(val, text[sc], sizeof text[sc])) warn(fn, line, "message shortened to %d letters", MAX_MESSAGE);
    g_message[sc] = text[sc];
}
static void setting(const char *fn, int line, const char *key, const char *val, bool *listed) {
    if (!strcasecmp(key, "radio")) {
        if (strncasecmp(val, "http://", 7) && strncasecmp(val, "https://", 8)) warn(fn, line, "radio needs an http link");
        else if (strlen(val) >= sizeof g_station) warn(fn, line, "radio link is too long");
        else strcpy(g_station, val);
        return;
    }
    char a[16], b[16], c;
    if (sscanf(key, "%15s %15s %c", a, b, &c) == 2 && !strcasecmp(a, "tunnel") && !strcasecmp(b, "speed")) {
        char *e; double v = strtod(val, &e);
        if (e == val || *e || !(v >= .1 && v <= 3)) warn(fn, line, "tunnel speed must be 0.1 to 3"); else g_tunnel_speed = (float)v;
        return;
    }
    int sc = scene_named(key);
    if (sc == SC_COUNT) { warn(fn, line, "unknown name \"%.20s\"", key); return; }
    *listed = true;
    if (!strcasecmp(val, "off")) return;
    double secs = 0;                   // 0 = as long as the tune
    if (strcasecmp(val, "auto")) {
        char *e; secs = strtod(val, &e);
        if (e == val || *e || !(secs >= 5 && secs <= 3600)) { warn(fn, line, "%s must be auto, off or 5-3600", SECT[sc].name); secs = 0; }
    }
    if (!timeline_add(sc, secs)) warn(fn, line, "too many screens, limit is %d", MAX_SHOW);
}
bool config_load(const char *path) {
    char fn[4096]; FILE *f;
    if (path) snprintf(fn, sizeof fn, "%s", path);
    else {
        char *b = SDL_GetBasePath(); snprintf(fn, sizeof fn, "%sxmas.conf", b ? b : ""); SDL_free(b);
    }
    char *l = NULL; size_t cap = 0; int line = 0; bool listed = false, ok = true;
    if (!(f = fopen(fn, "r"))) {
        if (!path && errno == ENOENT) return true;
        warn(fn, 0, "%s", strerror(errno)); return false;
    }
    while (getline(&l, &cap, f) >= 0) {
        char *s = l; line++;
        if (line == 1 && !strncmp(s, "\xef\xbb\xbf", 3)) s += 3;
        s = trim(s); char *eq = strchr(s, '=');
        if (*s != '#' && eq) {             // messages are taken whole, '#' included
            char key[64]; snprintf(key, sizeof key, "%.*s", (int)(eq - s), s); char *k = trim(key);
            if (is_message(k)) { message(fn, line, k, trim(eq + 1)); continue; }
        }
        // A comment starts at the beginning of a line or after a space, so links may contain '#'.
        for (char *p = s; *p; p++) if (*p == '#' && (p == s || isspace((unsigned char)p[-1]))) { *p = 0; break; }
        s = trim(s); if (!*s) continue;
        eq = strchr(s, '='); if (!eq) { warn(fn, line, "expected name = value"); continue; }
        *eq = 0; setting(fn, line, trim(s), trim(eq + 1), &listed);
    }
    if (ferror(f)) { warn(fn, 0, "%s", strerror(errno)); ok = false; }
    else if (listed && !SHOW_N) warn(fn, 0, "no screens left, showing all");
    free(l); fclose(f); return ok;
}
