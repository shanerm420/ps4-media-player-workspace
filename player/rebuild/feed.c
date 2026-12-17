/* feed.c - the provider parsers. See feed.h for the contract.
 *
 * Written 2026-11-29. Each parser is defensive in the same three ways, because
 * the network is the one input this app does not control:
 *   1. every copy is bounded (cp() truncates, never overruns);
 *   2. a missing field means the row is skipped, not the list;
 *   3. a row without a usable URL is dropped, so nothing on screen is dead.
 */
#include "feed.h"
#include "json.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

/* ---------------------------------------------------------------- helpers */

static void cp(char *dst, size_t cap, const char *src)
{
    size_t n;

    if (!dst || !cap)
        return;
    if (!src)
        src = "";
    n = strlen(src);
    if (n >= cap)
        n = cap - 1;
    memcpy(dst, src, n);
    dst[n] = 0;
}

/* Build a URL through a roomy scratch buffer: the bounded copy happens once,
 * at the end, instead of the compiler proving every concatenation short. */
static void make_url(char *dst, size_t cap, const char *fmt, ...)
{
    char    tmp[1024];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    cp(dst, cap, tmp);
}

static int lower(int c)
{
    return (c >= 'A' && c <= 'Z') ? c + 32 : c;
}

/* Case-insensitive needle search over a sized buffer. */
static const char *find_ci(const char *buf, const char *end, const char *needle)
{
    size_t nl = strlen(needle);
    const char *p;

    if (!nl || (size_t)(end - buf) < nl)
        return NULL;
    for (p = buf; p + nl <= end; p++) {
        size_t i;

        for (i = 0; i < nl; i++)
            if (lower((unsigned char)p[i]) != lower((unsigned char)needle[i]))
                break;
        if (i == nl)
            return p;
    }
    return NULL;
}

void feed_unescape(const char *in, char *out, size_t cap)
{
    size_t o = 0;

    if (!out || !cap)
        return;
    if (!in)
        in = "";
    while (*in && o + 1 < cap) {
        if (*in == '&') {
            struct { const char *name; char ch; } e[] = {
                { "&amp;", '&' }, { "&quot;", '"' }, { "&apos;", '\'' },
                { "&lt;", '<' }, { "&gt;", '>' }, { "&nbsp;", ' ' }
            };
            size_t i;
            int hit = 0;

            for (i = 0; i < sizeof(e) / sizeof(e[0]); i++) {
                size_t n = strlen(e[i].name);

                if (!strncmp(in, e[i].name, n)) {
                    out[o++] = e[i].ch;
                    in += n;
                    hit = 1;
                    break;
                }
            }
            if (hit)
                continue;
            if (in[1] == '#') {
                long v = 0;
                const char *q = in + 2;

                if (*q == 'x' || *q == 'X') {
                    q++;
                    while (isxdigit((unsigned char)*q)) {
                        v = v * 16 + (isdigit((unsigned char)*q)
                                      ? *q - '0'
                                      : (lower((unsigned char)*q) - 'a' + 10));
                        q++;
                    }
                } else {
                    while (isdigit((unsigned char)*q)) {
                        v = v * 10 + (*q - '0');
                        q++;
                    }
                }
                if (*q == ';' && v > 0 && v < 0x80) {
                    out[o++] = (char)v;
                    in = q + 1;
                    continue;
                }
            }
        }
        out[o++] = *in++;
    }
    out[o] = 0;
}

/* Text out of markup, with runs of whitespace collapsed to one space and the
 * ends trimmed. A tag boundary counts as a space, which is what stops
 * `<b>Bold</b><i>title</i>` becoming one word and `<b>Bold</b> <i>t</i>`
 * becoming two spaces. */
void feed_strip_tags(const char *in, char *out, size_t cap)
{
    size_t o = 0;
    int    in_tag = 0, pending = 0;

    if (!out || !cap)
        return;
    if (!in)
        in = "";
    for (; *in && o + 1 < cap; in++) {
        if (*in == '<') {
            in_tag = 1;
            continue;
        }
        if (*in == '>') {
            in_tag = 0;
            pending = 1;
            continue;
        }
        if (in_tag)
            continue;
        if (*in == ' ' || *in == '\n' || *in == '\r' || *in == '\t') {
            pending = 1;
            continue;
        }
        if (pending && o > 0)
            out[o++] = ' ';
        pending = 0;
        out[o++] = *in;
    }
    out[o] = 0;
}

int feed_text_between(const char *buf, size_t len, const char *open,
                      const char *close, char *out, size_t cap)
{
    const char *end = buf + len;
    const char *p, *q, *e;

    if (out && cap)
        out[0] = 0;
    if (!buf || !open || !close)
        return 0;
    p = find_ci(buf, end, open);
    if (!p)
        return 0;
    p += strlen(open);
    /* Skip anything up to the end of the opening tag, so `<title id="x">T`
     * reads T and not ` id="x">T`. */
    if (strchr(open, '<') && !strchr(open, '>')) {
        const char *gt = memchr(p, '>', (size_t)(end - p));

        if (gt)
            p = gt + 1;
    }
    q = find_ci(p, end, close);
    if (!q)
        return 0;
    e = q;
    while (e > p && (e[-1] == ' ' || e[-1] == '\n' || e[-1] == '\r' ||
                     e[-1] == '\t'))
        e--;
    if (out && cap) {
        size_t n = (size_t)(e - p);

        if (n >= cap)
            n = cap - 1;
        memcpy(out, p, n);
        out[n] = 0;
    }
    return 1;
}

int feed_attr(const char *p, const char *name, char *out, size_t cap)
{
    size_t nl = strlen(name);

    if (out && cap)
        out[0] = 0;
    if (!p || !name)
        return 0;
    while (*p) {
        if (*p == '>')
            return 0;
        if (lower((unsigned char)p[0]) == lower((unsigned char)name[0]) &&
            !strncasecmp(p, name, nl)) {
            const char *q = p + nl;
            char        quote;

            while (*q == ' ')
                q++;
            if (*q != '=') {
                p++;
                continue;
            }
            q++;
            while (*q == ' ')
                q++;
            quote = *q;
            if (quote != '"' && quote != '\'')
                return 0;
            q++;
            {
                const char *e = strchr(q, quote);
                size_t n;
                char   raw[512];

                if (!e)
                    return 0;
                n = (size_t)(e - q);
                if (n >= sizeof(raw))
                    n = sizeof(raw) - 1;
                memcpy(raw, q, n);
                raw[n] = 0;
                feed_unescape(raw, out, cap);
            }
            return 1;
        }
        p++;
    }
    return 0;
}

static int add_row(FeedItem *out, int cap, int n, const char *title,
                   const char *sub, const char *url, int sec, FeedKind kind)
{
    if (n >= cap)
        return n;
    if (!url || !url[0])
        return n;
    memset(&out[n], 0, sizeof(out[n]));
    cp(out[n].title, sizeof(out[n].title), title && title[0] ? title : "Untitled");
    cp(out[n].sub, sizeof(out[n].sub), sub);
    cp(out[n].url, sizeof(out[n].url), url);
    out[n].sec = sec;
    out[n].kind = kind;
    return n + 1;
}

/* Origin (scheme://host:port) of a URL, for building sibling paths. */
static void origin_of(const char *url, char *out, size_t cap)
{
    const char *p;
    const char *slash;

    out[0] = 0;
    if (!url)
        return;
    p = strstr(url, "://");
    if (!p)
        return;
    p += 3;
    slash = strchr(p, '/');
    if (!slash)
        slash = url + strlen(url);
    {
        size_t n = (size_t)(slash - url);

        if (n >= cap)
            n = cap - 1;
        memcpy(out, url, n);
        out[n] = 0;
    }
}

/* The token/api key a Plex or Jellyfin URL carries, so a built URL keeps it. */
static void query_of(const char *url, char *out, size_t cap)
{
    const char *q = url ? strchr(url, '?') : NULL;

    out[0] = 0;
    if (q)
        cp(out, cap, q + 1);
}

/* ------------------------------------------------------------------ JSON */

typedef struct {
    char  *arena;
    size_t cap;
} Pool;

static const JVal *parse_json(const char *buf, size_t len, Pool *pool,
                              char *err, size_t errcap)
{
    return json_parse(buf, len, pool->arena, pool->cap, err, errcap);
}

static int parse_radio(const char *buf, size_t len, FeedItem *out, int cap,
                       char *err, size_t errcap)
{
    static char arena[192 * 1024];
    Pool        pool = { arena, sizeof(arena) };
    const JVal *root, *st;
    int         n = 0, i;

    root = parse_json(buf, len, &pool, err, errcap);
    if (!root || root->k != J_ARR) {
        if (!err[0])
            snprintf(err, errcap, "not a station list");
        return -1;
    }
    for (i = 0; i < json_count(root) && n < cap; i++) {
        const char *name, *url, *country, *codec;
        char        sub[FEED_SUB];

        st = json_at(root, i);
        name    = json_gets(st, "name", NULL);
        url     = json_gets(st, "url_resolved", NULL);
        if (!url)
            url = json_gets(st, "url", NULL);
        country = json_gets(st, "country", "");
        codec   = json_gets(st, "codec", "");
        if (!name || !url)
            continue;
        snprintf(sub, sizeof(sub), "%s%s%s%s", country,
                 country[0] ? "  ·  " : "", codec,
                 json_getn(st, "bitrate", 0) > 0 ? "  ·  live" : "");
        n = add_row(out, cap, n, name, sub, url, 0, FEED_AUDIO);
    }
    if (!n)
        snprintf(err, errcap, "no stations in the answer");
    return n;
}

/* SomaFM: {"channels":[{"title":..,"description":..,"playlists":[{"url":..}]}]} */
static int parse_icecast_json(const char *buf, size_t len, FeedItem *out, int cap,
                              char *err, size_t errcap)
{
    static char arena[192 * 1024];
    Pool        pool = { arena, sizeof(arena) };
    const JVal *root, *ch, *pl;
    int         n = 0, i, j;

    root = parse_json(buf, len, &pool, err, errcap);
    ch = root ? json_get(root, "channels") : NULL;
    if (!ch || ch->k != J_ARR) {
        if (!err[0])
            snprintf(err, errcap, "not a channel list");
        return -1;
    }
    for (i = 0; i < json_count(ch) && n < cap; i++) {
        const JVal *c = json_at(ch, i);
        const char *title = json_gets(c, "title", NULL);
        const char *desc  = json_gets(c, "description", "");

        pl = json_get(c, "playlists");
        for (j = 0; j < json_count(pl) && n < cap; j++) {
            const char *url = json_gets(json_at(pl, j), "url", NULL);

            if (title && url)
                n = add_row(out, cap, n, title, desc, url, 0, FEED_AUDIO);
        }
    }
    if (!n)
        snprintf(err, errcap, "no channels in the answer");
    return n;
}

/* archive.org advancedsearch: response.docs[] -> identifiers to resolve. */
static int parse_archive(const char *buf, size_t len, FeedItem *out, int cap,
                         char *err, size_t errcap)
{
    static char arena[256 * 1024];
    Pool        pool = { arena, sizeof(arena) };
    const JVal *root, *resp, *docs, *d;
    int         n = 0, i;

    root = parse_json(buf, len, &pool, err, errcap);
    resp = root ? json_get(root, "response") : NULL;
    docs = resp ? json_get(resp, "docs") : NULL;
    if (!docs || docs->k != J_ARR) {
        if (!err[0])
            snprintf(err, errcap, "not an archive search answer");
        return -1;
    }
    for (i = 0; i < json_count(docs) && n < cap; i++) {
        const char *id, *title, *year, *media;
        char        url[FEED_URL], sub[FEED_SUB];

        d = json_at(docs, i);
        id    = json_gets(d, "identifier", NULL);
        title = json_gets(d, "title", NULL);
        year  = json_gets(d, "year", "");
        media = json_gets(d, "mediatype", "");
        if (!id || !title)
            continue;
        snprintf(url, sizeof(url), "archive:%s", id);
        snprintf(sub, sizeof(sub), "%s%s%s", year, year[0] ? "  ·  " : "", media);
        n = add_row(out, cap, n, title, sub, url, 0, FEED_ARCHIVE);
    }
    if (!n)
        snprintf(err, errcap, "no results for this collection");
    return n;
}

int feed_archive_resolve(const char *meta, size_t len, char *url, size_t urlcap,
                         int *kind)
{
    static char arena[512 * 1024];
    Pool        pool = { arena, sizeof(arena) };
    char        err[96], server[128] = "", dir[192] = "", id[128] = "";
    const JVal *root, *files, *f, *md;
    int         i, best = -1, bestscore = 0;

    url[0] = 0;
    *kind = FEED_AUDIO;
    root = parse_json(meta, len, &pool, err, sizeof(err));
    if (!root)
        return 0;

    md = json_get(root, "metadata");
    cp(id, sizeof(id), json_gets(md, "identifier", ""));
    cp(server, sizeof(server), json_gets(root, "server", ""));
    cp(dir, sizeof(dir), json_gets(root, "dir", ""));

    files = json_get(root, "files");
    for (i = 0; i < json_count(files); i++) {
        const char *name, *fmt;
        char        lower_name[256];
        int         score = 0, k;
        size_t      ln;

        f = json_at(files, i);
        name = json_gets(f, "name", NULL);
        fmt  = json_gets(f, "format", "");
        if (!name)
            continue;
        ln = strlen(name);
        if (ln + 1 > sizeof(lower_name))
            continue;
        for (k = 0; k <= (int)ln; k++)
            lower_name[k] = (char)lower((unsigned char)name[k]);

        if (strstr(lower_name, ".mp3"))             score = 100;
        else if (strstr(lower_name, ".m4a"))        score = 95;
        else if (strstr(lower_name, ".ogg"))        score = 90;
        else if (strstr(lower_name, ".mp4"))        score = 80;
        else if (strstr(lower_name, ".m4v"))        score = 75;
        else if (strstr(lower_name, ".webm"))       score = 70;
        else if (strstr(lower_name, ".flac"))       score = 60;
        else if (strstr(fmt, "MP3"))                score = 55;
        else if (strstr(lower_name, ".wav"))        score = 10;
        else                                        score = 0;

        if (strstr(lower_name, "_spectrogram") || strstr(lower_name, "_thumb") ||
            strstr(lower_name, ".png") || strstr(lower_name, ".jpg") ||
            strstr(lower_name, ".txt") || strstr(lower_name, ".xml") ||
            strstr(lower_name, ".json") || strstr(lower_name, ".zip") ||
            strstr(lower_name, ".pdf") || strstr(lower_name, ".gz"))
            score = 0;

        if (score > bestscore) {
            bestscore = score;
            best = i;
        }
    }
    if (best < 0)
        return 0;

    f = json_at(files, best);
    {
        const char *name = json_gets(f, "name", "");
        char        enc[512];
        size_t      i2, o = 0;

        /* Percent-encode the parts of a file name a URL cannot carry raw. */
        for (i2 = 0; name[i2] && o + 4 < sizeof(enc); i2++) {
            unsigned char c = (unsigned char)name[i2];

            if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~' ||
                c == '/') {
                enc[o++] = (char)c;
            } else if (c == ' ') {
                enc[o++] = '%';
                enc[o++] = '2';
                enc[o++] = '0';
            } else {
                static const char hex[] = "0123456789ABCDEF";

                enc[o++] = '%';
                enc[o++] = hex[c >> 4];
                enc[o++] = hex[c & 15];
            }
        }
        enc[o] = 0;

        if (server[0] && dir[0])
            snprintf(url, urlcap, "https://%s%s/%s", server, dir, enc);
        else
            snprintf(url, urlcap, "https://archive.org/download/%s/%s", id, enc);
    }
    if (bestscore >= 80)
        *kind = FEED_VIDEO;
    return url[0] ? 1 : 0;
}

static int parse_jellyfin(const char *base, const char *buf, size_t len,
                          FeedItem *out, int cap, char *err, size_t errcap)
{
    static char arena[256 * 1024];
    Pool        pool = { arena, sizeof(arena) };
    const JVal *root, *items, *it;
    char        origin[192], key[256];
    int         n = 0, i;

    root = parse_json(buf, len, &pool, err, errcap);
    items = root ? json_get(root, "Items") : NULL;
    if (!items || items->k != J_ARR) {
        if (!err[0])
            snprintf(err, errcap, "not a Jellyfin item list");
        return -1;
    }
    origin_of(base, origin, sizeof(origin));
    query_of(base, key, sizeof(key));

    for (i = 0; i < json_count(items) && n < cap; i++) {
        const char *id, *name, *type, *series;
        char        url[FEED_URL], sub[FEED_SUB];
        double      ticks;

        it = json_at(items, i);
        id     = json_gets(it, "Id", NULL);
        name   = json_gets(it, "Name", NULL);
        type   = json_gets(it, "Type", "Audio");
        series = json_gets(it, "SeriesName", "");
        if (!id || !name)
            continue;
        /* Jellyfin wants the key on every request; `static=true` asks for the
         * file itself rather than a transcoded stream. */
        make_url(url, sizeof(url), "%s/Videos/%s/stream?static=true%s%s",
                 origin, id, key[0] ? "&" : "", key);
        ticks = json_getn(it, "RunTimeTicks", 0.0);
        snprintf(sub, sizeof(sub), "%s%s%s", type,
                 series[0] ? "  ·  " : "", series);
        n = add_row(out, cap, n, name, sub, url,
                    ticks > 0 ? (int)(ticks / 10000000.0) : 0,
                    strcmp(type, "Audio") == 0 ? FEED_AUDIO : FEED_VIDEO);
    }
    if (!n)
        snprintf(err, errcap, "the server returned nothing");
    return n;
}

/* ------------------------------------------------------------------- Plex */

static int parse_plex(const char *base, const char *buf, size_t len,
                      FeedItem *out, int cap, char *err, size_t errcap)
{
    const char *end = buf + len;
    const char *p = buf;
    char        origin[192], token[256];
    int         n = 0;

    origin_of(base, origin, sizeof(origin));
    query_of(base, token, sizeof(token));

    /* Sections first: they are the tree a Plex server shows at the top. */
    while ((p = find_ci(p, end, "<Directory ")) != NULL && n < cap) {
        char key[64], title[FEED_TITLE], type[32], url[FEED_URL];
        const char *tag = p;

        p++;                       /* whatever happens next, move on */
        if (!feed_attr(tag, "key", key, sizeof(key)) ||
            !feed_attr(tag, "title", title, sizeof(title)))
            continue;
        feed_attr(tag, "type", type, sizeof(type));
        make_url(url, sizeof(url), "%s/library/sections/%s/all%s%s", origin,
                 key, token[0] ? "?" : "", token);
        {
            FeedItem row;

            memset(&row, 0, sizeof(row));
            cp(row.title, sizeof(row.title), title);
            cp(row.sub, sizeof(row.sub), type);
            cp(row.url, sizeof(row.url), url);
            row.kind = FEED_DIR;
            out[n++] = row;
        }
    }
    if (n)
        return n;

    /* Otherwise a media list. Plex's <Video>/<Track> carry the rating key and
     * a child <Part key="/library/parts/...">; the part is what plays. */
    p = buf;
    for (p = find_ci(buf, end, "<Video "); p && n < cap;
         p = find_ci(p + 1, end, "<Video ")) {
        const char *close = find_ci(p, end, "</Video>");
        const char *next  = find_ci(p + 1, end, "<Video ");
        const char *part;
        char        title[FEED_TITLE], type[32], partkey[256], url[FEED_URL];
        char        sub[FEED_SUB];

        if (!feed_attr(p, "title", title, sizeof(title)))
            continue;
        feed_attr(p, "type", type, sizeof(type));
        part = find_ci(p, close ? close : end, "<Part ");
        if (part && feed_attr(part, "key", partkey, sizeof(partkey))) {
            make_url(url, sizeof(url), "%s%s%s%s", origin, partkey,
                     token[0] ? "?" : "", token);
            snprintf(sub, sizeof(sub), "%s", type);
            n = add_row(out, cap, n, title, sub, url, 0,
                        strcmp(type, "movie") == 0 ? FEED_VIDEO : FEED_AUDIO);
        }
        (void)next;
    }

    /* Tracks live in <Track ...> with their own <Part>. */
    p = buf;
    while ((p = find_ci(p, end, "<Track ")) != NULL) {
        const char *close = find_ci(p, end, "</Track>");
        const char *part;
        char        title[FEED_TITLE], partkey[256], url[FEED_URL];

        if (n >= cap)
            break;
        part = find_ci(p, close ? close : end, "<Part ");
        if (feed_attr(p, "title", title, sizeof(title)) && part &&
            feed_attr(part, "key", partkey, sizeof(partkey))) {
            make_url(url, sizeof(url), "%s%s%s%s", origin, partkey,
                     token[0] ? "?" : "", token);
            n = add_row(out, cap, n, title, "track", url, 0, FEED_AUDIO);
        }
        p = close ? close + 8 : end;
        if (p >= end)
            break;
    }

    if (!n)
        snprintf(err, errcap, "no sections or media in this Plex answer");
    return n;
}

/* -------------------------------------------------------------- RSS/Atom */

static int parse_rss(const char *buf, size_t len, FeedItem *out, int cap,
                     char *err, size_t errcap)
{
    const char *end = buf + len;
    const char *p = buf;
    int         n = 0, atom = 0;

    if (find_ci(buf, end, "<item") == NULL && find_ci(buf, end, "<entry"))
        atom = 1;

    while (n < cap) {
        const char *open = atom ? "<entry" : "<item";
        const char *close_tag = atom ? "</entry>" : "</item>";
        const char *start = find_ci(p, end, open);
        const char *close;
        const char *seg_end;
        char        raw[1024], title[FEED_TITLE], url[FEED_URL], sub[FEED_SUB];

        if (!start)
            break;
        close = find_ci(start, end, close_tag);
        seg_end = close ? close : end;

        /* Title, tags stripped after unescaping: feeds put markup in titles. */
        if (feed_text_between(start, (size_t)(seg_end - start), "<title", "</title>",
                              raw, sizeof(raw))) {
            char un[1024];

            feed_unescape(raw, un, sizeof(un));
            feed_strip_tags(un, title, sizeof(title));
        } else {
            cp(title, sizeof(title), "Untitled");
        }

        /* Enclosure, then link. Atom puts the media in <link href="...">. */
        url[0] = 0;
        {
            const char *enc = find_ci(start, seg_end, "<enclosure");
            const char *lnk = find_ci(start, seg_end, "<link");

            if (enc)
                feed_attr(enc, "url", url, sizeof(url));
            if (!url[0] && atom && lnk)
                feed_attr(lnk, "href", url, sizeof(url));
            if (!url[0] && lnk)
                feed_text_between(lnk, (size_t)(seg_end - lnk), "", "</link>",
                                  url, sizeof(url));
        }

        /* Date as the subtitle; it is what a podcast list needs to sort by eye. */
        sub[0] = 0;
        if (feed_text_between(start, (size_t)(seg_end - start), "<pubDate", "</pubDate>",
                              raw, sizeof(raw))) {
            feed_unescape(raw, sub, sizeof(sub));
        } else if (feed_text_between(start, (size_t)(seg_end - start),
                                     "<published", "</published>", raw,
                                     sizeof(raw))) {
            feed_unescape(raw, sub, sizeof(sub));
        }

        if (url[0])
            n = add_row(out, cap, n, title, sub, url, 0, FEED_AUDIO);

        p = close ? close + strlen(close_tag) : end;
        if (p >= end)
            break;
    }
    if (!n)
        snprintf(err, errcap, "no items with media in this feed");
    return n;
}

/* ------------------------------------------------------------ HTML index */

static int parse_index(const char *buf, size_t len, FeedItem *out, int cap,
                       char *err, size_t errcap)
{
    const char *end = buf + len;
    const char *p = buf;
    int         n = 0;

    while ((p = find_ci(p, end, "<a ")) != NULL && n < cap) {
        const char *gt = memchr(p, '>', (size_t)(end - p));
        char        href[FEED_URL], title[FEED_TITLE], raw[512];

        if (!gt) {
            p++;
            continue;
        }
        if (!feed_attr(p, "href", href, sizeof(href))) {
            p++;
            continue;
        }
        if (!strcmp(href, "../") || !strcmp(href, "..") || href[0] == '#') {
            p = gt + 1;
            continue;
        }
        /* A link's own text is the title: from the tag's '>' to '</a>'. The
         * empty-needle form of a search cannot express that, so it is done by
         * hand - and a link with no text is skipped rather than shown blank. */
        {
            const char *atext = gt + 1;
            const char *aend  = find_ci(atext, end, "</a>");
            size_t      n;

            if (!aend)
                aend = atext;
            n = (size_t)(aend - atext);
            if (n >= sizeof(raw))
                n = sizeof(raw) - 1;
            memcpy(raw, atext, n);
            raw[n] = 0;
            feed_unescape(raw, title, sizeof(title));
            feed_strip_tags(title, raw, sizeof(raw));
        }
        if (!raw[0]) {
            p = gt + 1;
            continue;
        }
        n = add_row(out, cap, n, raw, "", href, 0,
                    href[strlen(href) - 1] == '/' ? FEED_DIR : FEED_AUDIO);
        p = gt + 1;
    }
    if (!n)
        snprintf(err, errcap, "no links in this page");
    return n;
}

const char *feed_provider_name(int p)
{
    switch (p) {
    case P_RADIO:       return "radio";
    case P_ICECAST_JSON:return "channels";
    case P_RSS:         return "podcast";
    case P_ARCHIVE:     return "archive";
    case P_ARCHIVE_META:return "archive file";
    case P_PLEX:        return "plex";
    case P_JELLYFIN:    return "jellyfin";
    case P_INDEX:       return "folder";
    case P_STREAM:      return "stream";
    default:            return "?";
    }
}

int feed_parse(int provider, const char *base_url, const char *buf, size_t len,
               FeedItem *out, int cap, char *err, size_t errcap)
{
    if (err && errcap)
        err[0] = 0;
    if (!buf || !out || cap <= 0) {
        if (err && errcap)
            snprintf(err, errcap, "nothing to parse");
        return -1;
    }
    if (!len) {
        if (err && errcap)
            snprintf(err, errcap, "empty answer");
        return -1;
    }

    switch (provider) {
    case P_RADIO:        return parse_radio(buf, len, out, cap, err, errcap);
    case P_ICECAST_JSON: return parse_icecast_json(buf, len, out, cap, err, errcap);
    case P_ARCHIVE:      return parse_archive(buf, len, out, cap, err, errcap);
    case P_PLEX:         return parse_plex(base_url ? base_url : "", buf, len,
                                          out, cap, err, errcap);
    case P_JELLYFIN:     return parse_jellyfin(base_url ? base_url : "", buf, len,
                                               out, cap, err, errcap);
    case P_RSS:          return parse_rss(buf, len, out, cap, err, errcap);
    case P_INDEX:        return parse_index(buf, len, out, cap, err, errcap);
    case P_STREAM:
        memset(&out[0], 0, sizeof(out[0]));
        cp(out[0].title, sizeof(out[0].title),
           base_url && base_url[0] ? base_url : "Stream");
        cp(out[0].url, sizeof(out[0].url), base_url ? base_url : "");
        out[0].kind = FEED_AUDIO;
        return out[0].url[0] ? 1 : 0;
    default:
        if (err && errcap)
            snprintf(err, errcap, "unknown provider");
        return -1;
    }
}
