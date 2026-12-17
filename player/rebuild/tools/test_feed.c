/* test_feed.c - the parsers against fixtures and against rubbish.
 *
 * Written 2026-11-29. This is the pass that has to hold when the network does
 * not: every parser gets a realistic fixture and then the four things a real
 * server does on a bad day - an empty body, truncated JSON, an HTML error page
 * where JSON was promised, and a list of rows with no URLs. Each must return a
 * count or -1 and never crash, never overflow a title, never emit a dead row.
 *
 * Usage: test_feed <fixtures-dir>
 */
#include "feed.h"
#include "json.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures, checks;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static char *slurp(const char *dir, const char *name, size_t *len)
{
    char  path[512];
    FILE *f;
    long  n;
    char *buf;

    snprintf(path, sizeof(path), "%s/%s", dir, name);
    f = fopen(path, "rb");
    if (!f)
        return NULL;
    fseek(f, 0, SEEK_END);
    n = ftell(f);
    rewind(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    buf = malloc((size_t)n + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    buf[n] = 0;
    if (len)
        *len = (size_t)n;
    return buf;
}

static FeedItem items[FEED_MAX];
static char     err[128];

/* Run one parse and assert the invariants every list must hold. */
static int run(int provider, const char *base, const char *buf, size_t len,
               const char *what)
{
    int n, i;

    memset(items, 0, sizeof(items));
    n = feed_parse(provider, base, buf, len, items, FEED_MAX, err, sizeof(err));
    printf("  %-22s -> %2d rows%s%s\n", what, n,
           n > 0 ? "  first: " : "", n > 0 ? items[0].title : "");
    ok(n >= -1, what);
    for (i = 0; i < n && i < FEED_MAX; i++) {
        ok(items[i].url[0] != 0, "every row has a URL");
        ok(strlen(items[i].title) < FEED_TITLE, "title is bounded");
        ok(strlen(items[i].url) < FEED_URL, "url is bounded");
        ok(items[i].kind >= FEED_AUDIO && items[i].kind <= FEED_ARCHIVE,
           "kind is in range");
    }
    return n;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "fixtures";
    char       *buf;
    size_t      len;
    int         n;

    printf("feed: parsers against fixtures\n");

    if ((buf = slurp(dir, "radio.json", &len)) != NULL) {
        n = run(P_RADIO, "https://de1.api.radio-browser.info/json/stations/topclick/30",
                buf, len, "radio-browser");
        ok(n > 0, "radio list has rows");
        free(buf);
    } else {
        ok(0, "radio.json is readable");
    }

    if ((buf = slurp(dir, "somafm.json", &len)) != NULL) {
        n = run(P_ICECAST_JSON, "https://somafm.com/channels.json", buf, len, "somafm");
        ok(n > 0, "somafm has channels");
        free(buf);
    } else {
        ok(0, "somafm.json is readable");
    }

    if ((buf = slurp(dir, "archive.json", &len)) != NULL) {
        n = run(P_ARCHIVE, "https://archive.org/advancedsearch.php", buf, len, "archive search");
        ok(n > 0, "archive search has rows");
        if (n > 0) {
            ok(!strncmp(items[0].url, "archive:", 8), "archive row is an identifier");
            ok(items[0].kind == FEED_ARCHIVE, "archive row kind");
        }
        free(buf);
    } else {
        ok(0, "archive.json is readable");
    }

    if ((buf = slurp(dir, "archive_meta.json", &len)) != NULL) {
        char url[512];
        int  kind = FEED_AUDIO;

        ok(feed_archive_resolve(buf, len, url, sizeof(url), &kind) == 1,
           "archive metadata resolves to a file");
        ok(strstr(url, "https://") == url, "resolved URL is absolute");
        ok(strstr(url, ".mp3") != NULL, "resolved URL is the mp3, not the cover");
        printf("  %-22s -> %s\n", "archive resolve", url);
        free(buf);
    } else {
        ok(0, "archive_meta.json is readable");
    }

    if ((buf = slurp(dir, "podcast.xml", &len)) != NULL) {
        n = run(P_RSS, "https://feeds.npr.org/500005/podcast.xml", buf, len, "podcast rss");
        ok(n == 2, "rss drops the item with no media");
        if (n >= 1)
            ok(strstr(items[0].url, "http") == items[0].url, "rss enclosure is absolute");
        free(buf);
    } else {
        ok(0, "podcast.xml is readable");
    }

    if ((buf = slurp(dir, "plex_sections.xml", &len)) != NULL) {
        n = run(P_PLEX, "https://192.168.1.20:32400/library/sections?X-Plex-Token=abc",
                buf, len, "plex sections");
        ok(n == 2, "plex reads both sections");
        if (n >= 1)
            ok(items[0].kind == FEED_DIR, "plex section opens as a folder");
        if (n >= 1)
            ok(strstr(items[0].url, "X-Plex-Token=abc") != NULL,
               "plex token survives into the child URL");
        free(buf);
    } else {
        ok(0, "plex_sections.xml is readable");
    }

    if ((buf = slurp(dir, "jellyfin.json", &len)) != NULL) {
        n = run(P_JELLYFIN, "https://jf.example:8096/Items?api_key=k1", buf, len,
                "jellyfin items");
        ok(n == 2, "jellyfin reads both items");
        if (n >= 1)
            ok(strstr(items[0].url, "api_key=k1") != NULL,
               "jellyfin key survives into the stream URL");
        free(buf);
    } else {
        ok(0, "jellyfin.json is readable");
    }

    if ((buf = slurp(dir, "index.html", &len)) != NULL) {
        n = run(P_INDEX, "https://example.test/media/", buf, len, "html index");
        ok(n >= 2, "index reads links");
        free(buf);
    } else {
        ok(0, "index.html is readable");
    }

    printf("feed: parsers against rubbish\n");
    run(P_RADIO, "x", "", 0, "empty body");
    run(P_RADIO, "x", "{\"broken\": [1,2,", 15, "truncated json");
    run(P_RADIO, "x", "<html><body>502 Bad Gateway</body></html>", 37, "html error page");
    run(P_RSS, "x", "<rss><channel></channel></rss>", 29, "rss with no items");
    run(P_RSS, "x", "<rss><item><title>No media</title></item></rss>", 44,
        "rss item without enclosure");
    run(P_PLEX, "x", "<MediaContainer></MediaContainer>", 33, "plex empty container");
    run(P_JELLYFIN, "x", "{\"Items\":[]}", 12, "jellyfin empty list");
    run(P_INDEX, "x", "<html></html>", 13, "index with no links");
    run(P_ARCHIVE_META, "x", "{}", 2, "archive metadata with no files");

    /* Deep nesting and a huge array: the parser must refuse, not blow the stack. */
    {
        static char deep[4096];
        int i, k = 0;

        for (i = 0; i < 200 && k + 2 < (int)sizeof(deep); i++)
            deep[k++] = '[';
        for (i = 0; i < 200 && k + 2 < (int)sizeof(deep); i++)
            deep[k++] = ']';
        deep[k] = 0;
        run(P_RADIO, "x", deep, (size_t)k, "200-deep nesting");
    }

    /* Unescape correctness on the cases that show up in every feed. */
    {
        char out[128];

        feed_unescape("Tom &amp; Jerry &#39;toon&#39; &quot;x&quot;", out, sizeof(out));
        ok(!strcmp(out, "Tom & Jerry 'toon' \"x\""), "entities unescape");
        feed_strip_tags("<b>Bold</b>  <i>title</i>", out, sizeof(out));
        ok(!strcmp(out, "Bold title"), "tags strip to text");
    }

    printf("feed: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
