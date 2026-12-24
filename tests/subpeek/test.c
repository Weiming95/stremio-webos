/* core/subpeek.c against a fake file reader: the words (ASS first, the viewer's language first, forced-only tracks
   said, many languages counted), and when a read starts, is refused, is kept and is let go */
#include "core/subpeek.h"
#include <stdio.h>
#include <string.h>
#include "core/p2p.h"
static int fails;
#define CHECK(c, what) do { if (!(c)) { fails++; printf("FAIL: %s\n", what); } } while (0)
#define SAYS(got, want) do { if (strcmp(got, want)) { fails++; printf("FAIL: \"%s\", not \"%s\"\n", got, want); } } while (0)
/* ---- the fakes ---- */
struct MkvSession { int dummy; };
static MkvSession fake; static int opens, closes, listed, state; static MkvTrack tr[70]; static int ntr; static char lastUrl[64];
const char *T(const char *s) { return s; }
const char *store_get(const char *k, const char *d) { (void)k; (void)d; return "eng"; }
static const char *L[][2] = { { "eng", "English" }, { "en", "English" }, { "ara", "Arabic" }, { "jpn", "Japanese" }, { "fre", "French" }, { "ger", "German" }, { "spa", "Spanish" }, { "ita", "Italian" }, { "por", "Portuguese" }, { "rus", "Russian" } };
const char *subs_lang_name(const char *c) { for (unsigned i = 0; i < sizeof L / sizeof *L; i++) if (!strcmp(L[i][0], c)) return L[i][1]; return NULL; }
int subs_lang_match(const char *a, const char *b) { const char *x = subs_lang_name(a), *y = subs_lang_name(b); return x && y && !strcmp(x, y); }
int best_uncached(const Stream *s) { return !s->p2p && strstr(s->name, "download]") != NULL; }
int hproxy_url(const char *u, const char *a, const char *b, char *out, size_t cap) { (void)u; (void)a; (void)b; snprintf(out, cap, "relay"); return 1; }
MkvSession *mkv_open_tracks(const char *u) { opens++; listed = 0; state = MKV_STARTING; snprintf(lastUrl, sizeof lastUrl, "%s", u); return &fake; }
void mkv_close(MkvSession *s) { (void)s; closes++; }
int mkv_state(MkvSession *s) { (void)s; return state; }
int mkv_listed(MkvSession *s) { (void)s; return listed; }
const char *mkv_error(MkvSession *s) { (void)s; return "fake"; }
int mkv_tracks(MkvSession *s, MkvTrack *out, int max) { (void)s; int n = ntr < max ? ntr : max; memcpy(out, tr, (size_t)n * sizeof *tr); return n; }
static int avail = 1, idle = 1, closedP, switched, resolves; static unsigned gen; static P2pCb pcb; static void *pud; static const char *pst = "";
int p2p_available(void) { return avail; }
int p2p_idle(void) { return idle; }
unsigned p2p_gen(void) { return gen; }
const char *p2p_status(void) { return pst; }
void p2p_resolve(const char *u, P2pCb cb, void *ud) { (void)u; gen++; resolves++; pcb = cb; pud = ud; }
void p2p_player_closed(void) { closedP++; pcb = NULL; }
void p2p_player_switching(void) { switched++; pcb = NULL; }
static void add(const char *c, const char *l, int forced) { MkvTrack *t = &tr[ntr]; memset(t, 0, sizeof *t); t->n = ntr++; snprintf(t->codec, sizeof t->codec, "%s", c); snprintf(t->lang, sizeof t->lang, "%s", l); t->forced = forced; }
static Stream mk(const char *url, const char *name) { Stream s; memset(&s, 0, sizeof s); snprintf(s.url, sizeof s.url, "%s", url); snprintf(s.name, sizeof s.name, "%s", name); return s; }
#define A "S_TEXT/ASS"
#define U "S_TEXT/UTF8"
int main(void) {
  char o[300]; const char *l;
  ntr = 0; add(U, "fre", 0); add("S_HDMV/PGS", "jpn", 0); add(A, "ara", 0); add(A, "eng", 1); add(A, "en", 0); subpeek_words(tr, ntr, "eng", o, sizeof o); SAYS(o, "ASS English, Arabic · SRT French · PGS Japanese");
  ntr = 0; add(A, "eng", 1); add(U, "eng", 0); subpeek_words(tr, ntr, "eng", o, sizeof o); SAYS(o, "ASS English (Forced) · SRT English"); /* (signs only: said) */
  ntr = 0; const char *m[] = { "ara", "jpn", "fre", "ger", "spa", "ita", "por", "eng" }; for (int i = 0; i < 8; i++) add(U, m[i], 0); subpeek_words(tr, ntr, "eng", o, sizeof o); SAYS(o, "SRT English, Arabic, Japanese, French, German, Spanish +2");
  ntr = 0; add("S_SSA", "und", 0); add("S_VOBSUB", "", 0); add("S_TEXT/WEBVTT", "xyz", 0); add("S_ODD", "eng", 0); subpeek_words(tr, ntr, "", o, sizeof o); SAYS(o, "ASS · VobSub · WebVTT xyz · ODD English");
  for (int i = 0; i < 64; i++) { subpeek_words(tr, ntr, "eng", o, (size_t)i + 1); CHECK(strlen(o) <= (size_t)i, "cut to its room"); }
  Stream a = mk("http://x/a", "[RD+]"), b = mk("http://x/b", "[RD+]"), un = mk("http://x/c", "[RD download]"), h = mk("http://x/h", "H"); snprintf(h.hdrs, sizeof h.hdrs, "X: y");
  CHECK(subpeek_line(&a, &l) == SUBPEEK_NONE && !*l, "nothing said before it is asked");
  CHECK(subpeek_start(&a) && opens == 1 && subpeek_line(&a, &l) == SUBPEEK_BUSY, "asked"); CHECK(!subpeek_start(&a) && opens == 1, "asked twice: once");
  CHECK(!subpeek_tick(&a), "still reading"); CHECK(subpeek_tick(&b) && closes == 1 && subpeek_line(&a, &l) == SUBPEEK_NONE && !*l, "another row: let go, no line left");
  subpeek_start(&a); listed = 1; ntr = 0; add(A, "eng", 0); CHECK(subpeek_tick(&a) && closes == 2 && subpeek_line(&a, &l) == SUBPEEK_KNOWN, "read"); SAYS(l, "Subtitles: ASS English"); CHECK(!subpeek_start(&a) && opens == 2, "known: not read again");
  subpeek_start(&b); listed = 1; ntr = 0; subpeek_tick(&b); subpeek_line(&b, &l); SAYS(l, "No subtitles in the file");
  CHECK(subpeek_start(&un) && opens == 3 && !subpeek_can(&un), "uncached: never opened"); CHECK(subpeek_line(&un, &l) == SUBPEEK_FAILED, "and said");
  subpeek_start(&h); CHECK(!strcmp(lastUrl, "relay"), "its own headers: through the relay"); state = MKV_FALLBACK; CHECK(subpeek_tick(&h) && subpeek_line(&h, &l) == SUBPEEK_FAILED, "not readable: said"); CHECK(subpeek_start(&h) && opens == 5, "a failed one can be asked again");
  subpeek_stop(); CHECK(opens == closes, "every read closed"); CHECK(subpeek_tick(NULL) && !subpeek_tick(NULL), "a line gone: said once, then nothing on its way");
  /* torrents */
  Stream t = mk("p2p://aa/1?tr=x", "T"), t2 = mk("p2p://aa/1?tr=y", "T"), t3 = mk("p2p://aa/2?tr=x", "T"); t.p2p = t2.p2p = t3.p2p = 1; int o0 = opens;
  CHECK(subpeek_start(&t) && resolves == 1 && opens == o0, "a torrent: the engine first"); pst = "Finding peers…"; subpeek_tick(&t); subpeek_line(&t, &l); SAYS(l, "Checking subtitles… Finding peers…"); pst = "";
  CHECK(subpeek_tick(&t3) && closedP == 1 && subpeek_line(&t, &l) == SUBPEEK_NONE, "another row: the torrent let go");
  { P2pCb late = pcb; subpeek_start(&t); (void)late; void *old = pud; P2pCb cb = pcb; subpeek_stop(); cb(old, "http://e/1", NULL, 1); CHECK(opens == o0, "an answer come late: not opened"); }
  subpeek_start(&t); pcb(pud, "http://e/1", NULL, 1); listed = 1; ntr = 0; add(A, "eng", 0); int c0 = closedP; subpeek_tick(&t); subpeek_line(&t2, &l); SAYS(l, "Subtitles: ASS English"); CHECK(closedP == c0, "known: kept a while"); /* (the same file named by another addon: known too) */
  CHECK(subpeek_line(&t3, &l) == SUBPEEK_NONE, "another file of the pack: not known");
  subpeek_play(&t); CHECK(switched == 1 && closedP == c0 && subpeek_line(&t, &l) == SUBPEEK_KNOWN, "played: its torrent left to the player"); subpeek_stop(); CHECK(closedP == c0, "and not taken back");
  subpeek_start(&t3); subpeek_play(&a); CHECK(switched == 1 && closedP == c0 + 1, "another one played: let go");
  subpeek_start(&t3); pcb(pud, NULL, "No peers", 0); subpeek_tick(&t3); CHECK(subpeek_line(&t3, &l) == SUBPEEK_FAILED, "no peers"); SAYS(l, "No peers");
  c0 = closedP; subpeek_start(&t3); gen++; subpeek_stop(); CHECK(closedP == c0, "another torrent took its place: not touched");
  subpeek_start(&t3); subpeek_play(&t3); CHECK(switched == 2 && subpeek_line(&t3, &l) == SUBPEEK_NONE, "played while checking: handed over");
  int r0 = resolves; idle = 0; subpeek_start(&t3); idle = 1; avail = 0; subpeek_start(&t3); subpeek_line(&t3, &l); SAYS(l, "Couldn’t start the torrent engine"); avail = 1; snprintf(t3.filename, sizeof t3.filename, "x.MP4"); subpeek_start(&t3); CHECK(resolves == r0, "one playing, no engine, not an MKV: never opened");
  CHECK(opens == closes, "every torrent's read closed");
  for (int i = 0; i < 200; i++) { char u[40]; snprintf(u, sizeof u, "http://y/%d", i); Stream s = mk(u, ""); subpeek_start(&s); listed = 1; subpeek_tick(&s); CHECK(subpeek_line(&s, &l) == SUBPEEK_KNOWN, "kept"); }
  printf("subpeek: %s\n", fails ? "FAILED" : "ok"); return fails != 0;
}
