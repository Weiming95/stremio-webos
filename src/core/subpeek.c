/* A stream's subtitles before it plays (subpeek.h). */
#include "core/subpeek.h"
#include "core/best.h"
#include "core/hproxy.h"
#include "core/i18n.h"
#include "core/p2p.h"
#include "core/store.h"
#include "core/subs.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#define KEEP 64
#define LANGS 6         /* a format's languages named, the viewer's own first; the rest are counted */
#define GIVE_UP_S 25.0
#define GIVE_UP_P2P_S 90.0 /* (finding peers, the file list, the first pieces) */
#define HOLD_S 20.0      /* a torrent whose tracks are known: kept this long for a play of it */
typedef struct { unsigned long long h; int st; char line[400]; } Peek;
static Peek peeks[KEEP]; static int npeek, peekAt;
static struct { int on; MkvSession *m; unsigned long long h; double at; int p2p; unsigned gen; double heldAt; char err[200]; } R; /* the one being read; p2p: its torrent is open (gen: which resolve was ours), heldAt: known, kept for a play */
static unsigned tok; static int changed;
static double mono(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }
static unsigned long long key_of(const Stream *s) { unsigned long long h = 14695981039346656037ull; for (const char *u = s->url[0] ? s->url : s->ext; *u && !(s->p2p && *u == '?'); u++) h = (h ^ (unsigned char)*u) * 1099511628211ull; return h; } /* (a torrent: its hash and file, whatever trackers an addon names) */
static Peek *find(unsigned long long h) { for (int i = 0; i < npeek; i++) if (peeks[i].h == h) return &peeks[i]; return NULL; }
static void put(unsigned long long h, int st, const char *line) {
  Peek *p = find(h); if (!p) { p = &peeks[peekAt]; peekAt = (peekAt + 1) % KEEP; if (npeek < KEEP) npeek++; }
  p->h = h; p->st = st; snprintf(p->line, sizeof p->line, "%s", line); }

/* ---- the words ---- */
static const char *format_of(const char *c) {
  if (strstr(c, "ASS") || strstr(c, "SSA")) return "ASS";
  if (strstr(c, "UTF8") || strstr(c, "ASCII")) return "SRT";
  return strstr(c, "WEBVTT") ? "WebVTT" : strstr(c, "PGS") ? "PGS" : strstr(c, "VOBSUB") ? "VobSub" : strstr(c, "DVBSUB") ? "DVB" : !strncmp(c, "S_TEXT/", 7) ? c + 7 : !strncmp(c, "S_", 2) ? c + 2 : c; }
static int same_lang(const MkvTrack *a, const MkvTrack *b) { return !strcmp(a->lang, b->lang) || subs_lang_match(a->lang, b->lang); }
void subpeek_words(const MkvTrack *t, int n, const char *prefLang, char *out, size_t cap) {
  size_t o = 0; out[0] = 0; const char *seen[16]; int ns = 0;
  for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) { /* ASS first, then the others as the file has them */
    const char *f = format_of(t[i].codec); if (!strcmp(f, "ASS") != !pass) continue;
    int dup = 0; for (int k = 0; k < ns; k++) if (!strcmp(seen[k], f)) dup = 1; if (dup || ns >= 16) continue; seen[ns++] = f;
    if (o + 1 < cap) o += snprintf(out + o, cap - o, "%s%s", o ? " \xc2\xb7 " : "", f);
    int named = 0, more = 0;
    for (int pref = 1; pref >= 0; pref--) for (int j = 0; j < n; j++) {
      if (strcmp(format_of(t[j].codec), f) || (prefLang && *prefLang && subs_lang_match(t[j].lang, prefLang)) != pref) continue;
      int first = 1, full = !t[j].forced; /* a language once; forced only when none of its tracks is a whole one */
      for (int k = 0; k < n; k++) if (k != j && !strcmp(format_of(t[k].codec), f) && same_lang(&t[k], &t[j])) { if (k < j) first = 0; if (!t[k].forced) full = 1; }
      if (!first) continue;
      const char *ln = subs_lang_name(t[j].lang); char nm[96]; if (ln) snprintf(nm, sizeof nm, "%s", T(ln)); else if (t[j].lang[0] && strcmp(t[j].lang, "und")) snprintf(nm, sizeof nm, "%s", t[j].lang); else continue;
      if (named >= LANGS) { more++; continue; }
      if (o + 1 < cap) o += snprintf(out + o, cap - o, "%s%s", named ? ", " : " ", nm); named++;
      if (!full && o + 1 < cap) o += snprintf(out + o, cap - o, " (%s)", T("Forced")); }
    if (more && o + 1 < cap) o += snprintf(out + o, cap - o, " +%d", more);
    if (o >= cap) o = cap - 1; } }

/* ---- the reading ---- */
static int not_mkv(const Stream *s) { static const char *X[] = { ".mp4", ".m4v", ".mov", ".avi", ".ts", ".m2ts", ".wmv" }; const char *d = strrchr(s->filename, '.'); /* (its name says so: no torrent opened to learn it) */
  if (d) for (unsigned i = 0; i < sizeof X / sizeof *X; i++) if (!strcasecmp(d, X[i])) return 1; return 0; }
int subpeek_can(const Stream *s) { return s->p2p ? p2p_available() : !strncmp(s->url, "http", 4) && !best_uncached(s); }
static void let_go(void) { /* the reader first, then its torrent (unless another one took its place since) */
  if (R.m) mkv_close(R.m); if (R.p2p && p2p_gen() == R.gen) p2p_player_closed();
  memset(&R, 0, sizeof R); tok++; }
static void done(int st, const char *line) { put(R.h, st, line); changed = 1; if (R.m) mkv_close(R.m); R.m = NULL;
  if (R.p2p && st == SUBPEEK_KNOWN) R.heldAt = mono(); else let_go(); }
static void on_file(void *ud, const char *url, const char *err, uint64_t size) { (void)size; if (!R.on || (unsigned)(uintptr_t)ud != tok) return;
  if (url) R.m = mkv_open_tracks(url); if (!R.m) snprintf(R.err, sizeof R.err, "%s", err ? err : T("Couldn’t check the subtitles")); } /* (said at the next tick: the engine is still in its own call) */
int subpeek_start(const Stream *s) {
  unsigned long long h = key_of(s); Peek *p = find(h); if (p && (p->st == SUBPEEK_KNOWN || p->st == SUBPEEK_BUSY)) return 0;
  subpeek_stop();
  if (!subpeek_can(s) || (s->p2p && (not_mkv(s) || !p2p_idle()))) { put(h, SUBPEEK_FAILED, s->p2p && !p2p_available() ? T("Couldn’t start the torrent engine") : best_uncached(s) ? T("Not cached yet: subtitles not checked") : T("Couldn’t check the subtitles")); return 1; }
  R.on = 1; R.h = h; R.at = mono(); put(h, SUBPEEK_BUSY, T("Checking subtitles…"));
  if (s->p2p) { R.p2p = 1; R.gen = p2p_gen() + 1; p2p_resolve(s->url, on_file, (void *)(uintptr_t)tok); return 1; }
  char via[SB_URL_MAX]; const char *u = s->url; if (s->hdrs[0] || s->rhdrs[0]) { hproxy_url(s->url, s->hdrs, s->rhdrs, via, sizeof via); u = via; } /* (with the stream's own headers, as the player asks) */
  if (!(R.m = mkv_open_tracks(u))) done(SUBPEEK_FAILED, T("Couldn’t check the subtitles")); return 1; }
void subpeek_stop(void) { if (!R.on) return; if (R.heldAt <= 0) { put(R.h, SUBPEEK_NONE, ""); changed = 1; } let_go(); }
void subpeek_play(const Stream *s) {
  if (R.on && R.p2p && p2p_gen() == R.gen && key_of(s) == R.h) { if (R.m) mkv_close(R.m); R.m = NULL; p2p_player_switching(); R.p2p = 0; }
  subpeek_stop(); }
int subpeek_tick(const Stream *focus) {
  if (R.on && (!focus || key_of(focus) != R.h)) subpeek_stop();
  if (R.on && R.heldAt > 0) { if (mono() - R.heldAt > HOLD_S) let_go(); }
  else if (R.on) { double took = mono() - R.at;
    if (R.m && mkv_listed(R.m)) { MkvTrack t[64]; int n = mkv_tracks(R.m, t, 64); char w[300], l[400]; subpeek_words(t, n, store_get("subsLang", "eng"), w, sizeof w);
      if (n) snprintf(l, sizeof l, "%s: %s", T("Subtitles"), w); else snprintf(l, sizeof l, "%s", T("No subtitles in the file"));
      fprintf(stderr, "[subpeek] %d track(s) in %.1f s\n", n, took); done(SUBPEEK_KNOWN, l); }
    else if (R.err[0] || (R.m && mkv_state(R.m) == MKV_FALLBACK) || took > (R.p2p ? GIVE_UP_P2P_S : GIVE_UP_S)) { char l[200]; snprintf(l, sizeof l, "%s", R.err[0] ? R.err : T("Couldn’t check the subtitles"));
      fprintf(stderr, "[subpeek] not read after %.1f s (%s)\n", took, R.err[0] ? "torrent" : R.m ? mkv_error(R.m) : "no file"); done(SUBPEEK_FAILED, l); }
    else if (R.p2p && !R.m) { const char *w = p2p_status(), *ck = T("Checking subtitles…"); char l[400]; snprintf(l, sizeof l, "%s%s%s", ck, w[0] ? " " : "", w); const Peek *p = find(R.h); /* why it is slow, once it is */
      if (p && strcmp(p->line, l)) { put(R.h, SUBPEEK_BUSY, l); changed = 1; } } }
  int c = changed; changed = 0; return c; }
int subpeek_line(const Stream *s, const char **line) { if (!npeek) { *line = ""; return SUBPEEK_NONE; } const Peek *p = find(key_of(s)); *line = p ? p->line : ""; return p ? p->st : SUBPEEK_NONE; }
