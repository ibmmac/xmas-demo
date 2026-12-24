// Internet radio: a worker thread downloads (libcurl), decodes MP3 (libmpg123) and fills a ring buffer.
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "demo.h"

#ifndef HAVE_RADIO
bool radio_available(void) { return false; }
void radio_start(const char *u) { (void)u; }
void radio_stop(void) {}
RadioState radio_state(void) { return RADIO_OFF; }
int radio_read(float *o, int n) { (void)o; (void)n; return 0; }
void radio_info(char *t, int tn, char *e, int en) { if (tn) *t = 0; if (en) *e = 0; }
#else
#include <curl/curl.h>
#include <mpg123.h>

#define RING (1u << 18)                       // frames; about 6 seconds
#define PREBUF (SR * 2)
static float ring[RING * 2];
static atomic_uint head, tail;                // written by worker / read by audio thread
static atomic_int state, stop_flag;
static SDL_Thread *th; static SDL_mutex *mx;
static char url[1024], title[256], err[160];
static mpg123_handle *mh;
static char *plist; static size_t plen;       // set while a playlist is being fetched
static bool is_list; static long metaint; static size_t until_meta; static int meta_left; static char meta[4096]; static int meta_n;

bool radio_available(void) { return true; }
RadioState radio_state(void) { return atomic_load(&state); }
int radio_read(float *o, int n) {
    unsigned t = atomic_load_explicit(&tail, memory_order_relaxed), a = atomic_load_explicit(&head, memory_order_acquire) - t;
    if ((unsigned)n > a) n = (int)a;
    for (int i = 0; i < n; i++, t++) { o[2*i] = ring[2*(t & (RING-1))]; o[2*i+1] = ring[2*(t & (RING-1)) + 1]; }
    atomic_store_explicit(&tail, t, memory_order_release);
    return n;
}
void radio_info(char *t, int tn, char *e, int en) {
    if (!mx) { *t = *e = 0; return; }
    SDL_LockMutex(mx); snprintf(t, tn, "%s", title); snprintf(e, en, "%s", err); SDL_UnlockMutex(mx);
}
static void fail(const char *m) { SDL_LockMutex(mx); snprintf(err, sizeof err, "%s", m); SDL_UnlockMutex(mx); }

static bool decode(const unsigned char *d, size_t n) {
    if (mpg123_feed(mh, d, n) != MPG123_OK) return false;
    for (;;) {
        short pcm[4096]; size_t got = 0;
        int r = mpg123_read(mh, (unsigned char *)pcm, sizeof pcm, &got);
        unsigned fr = (unsigned)(got / 4), h = atomic_load_explicit(&head, memory_order_relaxed);
        while (RING - (h - atomic_load_explicit(&tail, memory_order_acquire)) < fr) {   // full: wait for playback
            if (atomic_load(&stop_flag)) return false;
            SDL_Delay(20);
        }
        for (unsigned i = 0; i < fr; i++, h++) { ring[2*(h & (RING-1))] = pcm[2*i] / 32768.f; ring[2*(h & (RING-1)) + 1] = pcm[2*i+1] / 32768.f; }
        atomic_store_explicit(&head, h, memory_order_release);
        if (atomic_load(&state) == RADIO_CONNECTING && h - atomic_load(&tail) >= PREBUF) atomic_store(&state, RADIO_PLAYING);
        if (r == MPG123_NEED_MORE) return true;
        if (r != MPG123_OK && r != MPG123_NEW_FORMAT) return r != MPG123_ERR || got > 0;
    }
}
static void parse_meta(void) {
    meta[meta_n] = 0;
    char *s = strstr(meta, "StreamTitle='"); if (!s) return;
    s += 13; char *e = strstr(s, "';"); if (e) *e = 0;
    SDL_LockMutex(mx);
    size_t k = 0;                                // keep printable ASCII, which is all the font has
    for (; *s && k < sizeof title - 1; s++) if ((unsigned char)*s >= 32 && (unsigned char)*s < 127) title[k++] = *s;
    title[k] = 0; SDL_UnlockMutex(mx);
}
static size_t on_body(char *p, size_t sz, size_t nm, void *u) {
    (void)u; size_t n = sz * nm, i = 0;
    if (atomic_load(&stop_flag)) return 0;
    if (is_list) {
        if (plen + n > 65536) return 0;
        char *q = realloc(plist, plen + n + 1); if (!q) return 0;
        plist = q; memcpy(plist + plen, p, n); plen += n; plist[plen] = 0; return n;
    }
    while (i < n) {
        if (metaint > 0 && until_meta == 0) {        // ICY metadata block: length byte, then text
            if (meta_left < 0) { meta_left = (unsigned char)p[i++] * 16; meta_n = 0; }
            while (meta_left > 0 && i < n) { if (meta_n < (int)sizeof meta - 1) meta[meta_n++] = p[i]; i++; meta_left--; }
            if (meta_left == 0) { if (meta_n) parse_meta(); until_meta = metaint; meta_left = -1; }
            continue;
        }
        size_t k = n - i; if (metaint > 0 && k > until_meta) k = until_meta;
        if (!decode((unsigned char *)p + i, k)) return 0;
        i += k; if (metaint > 0) until_meta -= k;
    }
    return n;
}
static size_t on_header(char *p, size_t sz, size_t nm, void *u) {
    (void)u; size_t n = sz * nm; char l[256]; snprintf(l, sizeof l, "%.*s", (int)n, p);
    if (!strncasecmp(l, "icy-metaint:", 12)) { metaint = atol(l + 12); if (metaint < 0) metaint = 0; until_meta = metaint; meta_left = -1; }
    return n;
}
static int on_progress(void *u, curl_off_t a, curl_off_t b, curl_off_t c, curl_off_t d) {
    (void)u; (void)a; (void)b; (void)c; (void)d; return atomic_load(&stop_flag);
}
static bool fetch(const char *u, bool list) {
    CURL *c = curl_easy_init(); if (!c) { fail("CURL INIT FAILED"); return false; }
    struct curl_slist *h = list ? NULL : curl_slist_append(NULL, "Icy-MetaData: 1");
    is_list = list; metaint = 0; until_meta = 0; meta_left = -1;
    curl_easy_setopt(c, CURLOPT_URL, u); curl_easy_setopt(c, CURLOPT_HTTPHEADER, h);
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, "http,https"); curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, "http,https");
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L); curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L); curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "xmas-demo/1.0"); curl_easy_setopt(c, CURLOPT_HTTP09_ALLOWED, 1L);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 8L); curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 1L); curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 15L);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, on_body); curl_easy_setopt(c, CURLOPT_HEADERFUNCTION, on_header);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L); curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, on_progress); curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    CURLcode r = curl_easy_perform(c); long code = 0; curl_easy_getinfo(c, CURLINFO_RESPONSE_CODE, &code);
    if (r == CURLE_HTTP_RETURNED_ERROR) { char m[64]; snprintf(m, sizeof m, "SERVER SAID HTTP %ld", code); fail(m); }
    else if (r != CURLE_OK) fail(r == CURLE_WRITE_ERROR ? "NOT AN MP3 STREAM" : curl_easy_strerror(r));
    else if (!list) fail(atomic_load(&head) ? "STREAM ENDED" : "NOT AN MP3 STREAM");
    curl_slist_free_all(h); curl_easy_cleanup(c);
    return r == CURLE_OK;
}
static bool ends(const char *s, const char *e) {
    size_t n = strcspn(s, "?#"), k = strlen(e); return n >= k && !strncasecmp(s + n - k, e, k);
}
static int SDLCALL worker(void *u) {
    (void)u; char target[1024]; snprintf(target, sizeof target, "%s", url); bool ok = true;
    if (ends(url, ".pls") || ends(url, ".m3u")) {
        ok = fetch(url, true);
        if (ok) {
            char *h = plist ? strstr(plist, "http") : NULL;
            if (h) snprintf(target, sizeof target, "%.*s", (int)strcspn(h, "\r\n \t"), h);
            else { fail("EMPTY PLAYLIST"); ok = false; }
        }
        free(plist); plist = NULL; plen = 0;
    }
    if (ok) {
        int e; mh = mpg123_new(NULL, &e);
        if (mh) {
            mpg123_param(mh, MPG123_ADD_FLAGS, MPG123_QUIET, 0); mpg123_param(mh, MPG123_FORCE_RATE, SR, 0);
            mpg123_format_none(mh); mpg123_format(mh, SR, MPG123_STEREO, MPG123_ENC_SIGNED_16);
            if (mpg123_open_feed(mh) == MPG123_OK) fetch(target, false); else fail("DECODER ERROR");
            mpg123_delete(mh); mh = NULL;
        } else fail("DECODER ERROR");
    }
    // Let whatever is buffered finish playing; the audio thread hands back to the synth when it runs dry.
    if (!atomic_load(&stop_flag)) atomic_store(&state, RADIO_ERROR);
    return 0;
}
void radio_start(const char *u) {
    static bool init;
    if (!init) { curl_global_init(CURL_GLOBAL_DEFAULT); mpg123_init(); mx = SDL_CreateMutex(); init = true; }
    radio_stop();
    snprintf(url, sizeof url, "%s", u); title[0] = err[0] = 0;
    atomic_store(&head, 0); atomic_store(&tail, 0); atomic_store(&stop_flag, 0); atomic_store(&state, RADIO_CONNECTING);
    th = SDL_CreateThread(worker, "radio", NULL);
    if (!th) { fail("THREAD ERROR"); atomic_store(&state, RADIO_ERROR); }
}
void radio_stop(void) {
    if (th) { atomic_store(&stop_flag, 1); SDL_WaitThread(th, NULL); th = NULL; }
    atomic_store(&state, RADIO_OFF);
}
#endif
