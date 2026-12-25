// xmas.conf: running order, scene lengths and radio station.
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "demo.h"

char g_station[1024] = "http://listen.181fm.com/181-xmix_128k.mp3";   // 181.FM Christmas Mix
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
static void setting(const char *fn, int line, const char *key, const char *val, bool *listed) {
    if (!strcasecmp(key, "radio")) {
        if (strncasecmp(val, "http://", 7) && strncasecmp(val, "https://", 8)) warn(fn, line, "radio needs an http link");
        else if (strlen(val) >= sizeof g_station) warn(fn, line, "radio link is too long");
        else strcpy(g_station, val);
        return;
    }
    int sc = 0; while (sc < SC_COUNT && strcasecmp(key, SECT[sc].name)) sc++;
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
        // A comment starts at the beginning of a line or after a space, so links may contain '#'.
        for (char *p = s; *p; p++) if (*p == '#' && (p == s || isspace((unsigned char)p[-1]))) { *p = 0; break; }
        s = trim(s); if (!*s) continue;
        char *eq = strchr(s, '='); if (!eq) { warn(fn, line, "expected name = value"); continue; }
        *eq = 0; setting(fn, line, trim(s), trim(eq + 1), &listed);
    }
    if (ferror(f)) { warn(fn, 0, "%s", strerror(errno)); ok = false; }
    else if (listed && !SHOW_N) warn(fn, 0, "no screens left, showing all");
    free(l); fclose(f); return ok;
}
