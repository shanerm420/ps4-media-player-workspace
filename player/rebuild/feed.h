/* feed.h - turn one provider's answer into rows the player can show and play.
 *
 * Written 2026-11-29. The rule this file exists to hold: the screens never see
 * a provider. They see FeedItems, and every provider -- Radio Browser, an RSS
 * podcast, archive.org, Plex, Jellyfin, a plain HTTP folder -- is one function
 * with the same signature and the same output. A new provider is a case in the
 * switch, not a new screen.
 *
 * Items are fixed size on purpose: sixty rows of 84 bytes fit in one heap
 * block, survive a screen change, and cannot fragment the pool.
 */
#ifndef FEED_H
#define FEED_H

#include <stddef.h>

#define FEED_MAX 60
#define FEED_TITLE 92
#define FEED_SUB   56
#define FEED_URL   320

typedef enum {
    FEED_AUDIO = 0,     /* play it */
    FEED_VIDEO,         /* play it, through the film path */
    FEED_DIR,           /* open it: fetch this URL and parse the same way */
    FEED_ARCHIVE        /* an archive.org identifier: resolve to a file first */
} FeedKind;

typedef struct {
    char     title[FEED_TITLE];
    char     sub[FEED_SUB];
    char     url[FEED_URL];
    int      sec;             /* 0 unknown */
    FeedKind kind;
} FeedItem;

/* The provider vocabulary, shared with catalog.c and app.c. */
typedef enum {
    P_RADIO = 0,        /* Radio Browser /stations JSON */
    P_ICECAST_JSON,     /* somafm-style {"channels":[{"playlists":[{"url":...}]}]} */
    P_RSS,              /* RSS 2.0 or Atom, enclosure/link is the media */
    P_ARCHIVE,          /* archive.org advancedsearch JSON -> FEED_ARCHIVE rows */
    P_ARCHIVE_META,     /* archive.org metadata JSON -> the first playable file */
    P_PLEX,             /* Plex XML: sections, or a section's videos */
    P_JELLYFIN,         /* Jellyfin /Items JSON */
    P_INDEX,            /* an HTML directory listing */
    P_STREAM,           /* one URL, already playable */
    P_COUNT
} Provider;

const char *feed_provider_name(int p);

/* Parse `len` bytes at `buf`. Returns the row count, or -1 with `err` set.
 * A response that parses but holds nothing returns 0 and a reason. */
int feed_parse(int provider, const char *base_url, const char *buf, size_t len,
               FeedItem *out, int cap, char *err, size_t errcap);

/* archive.org: pick the best file from a metadata JSON document. Returns 1 and
 * fills `url`/`kind` on success, 0 when there is nothing playable. */
int feed_archive_resolve(const char *meta, size_t len, char *url, size_t urlcap,
                         int *kind);

/* RSS without a parser: the text scanners below are used by feed_parse and are
 * exposed because the host tests check them directly on awkward markup. */
int feed_text_between(const char *buf, size_t len, const char *open,
                      const char *close, char *out, size_t cap);
void feed_strip_tags(const char *in, char *out, size_t cap);
void feed_unescape(const char *in, char *out, size_t cap);
/* Plex/XML attribute in the tag that starts at `p`. */
int feed_attr(const char *p, const char *name, char *out, size_t cap);

#endif
