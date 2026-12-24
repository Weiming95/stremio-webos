/* A stream's subtitles before it plays: the file's own list of tracks, read from its first bytes when the viewer asks
   (the streams sheet, Right on a row). One at a time. A debrid file not in the cloud yet is never opened (that starts its
   download). A torrent is opened in the engine, its first pieces read, then let go: at once when the viewer moves on, else
   after a short while, so that playing it goes on with the same one. Main thread. */
#ifndef SB_SUBPEEK_H
#define SB_SUBPEEK_H
#include "core/stremio.h"
#include "core/mkvsubs.h"
enum { SUBPEEK_NONE = 0, SUBPEEK_BUSY, SUBPEEK_KNOWN, SUBPEEK_FAILED };
int  subpeek_can(const Stream *s);                     /* a link it can read */
int  subpeek_start(const Stream *s);                   /* 1: asked (or refused with a reason in its line), 0: known or on its way already */
void subpeek_stop(void);                               /* the one being read let go, its line gone (a known one keeps it) */
void subpeek_play(const Stream *s);                    /* this one plays now: its torrent, if it is the one open, is left to the player */
int  subpeek_tick(const Stream *focus);                /* every frame, with the row in focus: another one ends the read; 1 when a line changed */
int  subpeek_line(const Stream *s, const char **line); /* its state, and the words to show (kept for this run) */
void subpeek_words(const MkvTrack *t, int n, const char *prefLang, char *out, size_t cap); /* "ASS English, Arabic · PGS Japanese" */
#endif
