/* net.c - the stack, one request shape, one stream shape. See net.h.
 *
 * Written 2026-11-29. Everything here was proved in remote.c first (log push,
 * update download) except two things: sceHttpAddRequestHeader on a GET with a
 * token, and streaming reads over a live body. Both are marked unverified in
 * docs/NETWORK.md until a console run says otherwise.
 */
#include "net.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void app_log_line(const char *line);

#define NET_UA "Mozilla/5.0 (PlayStation; PlayStation 4/12.52) AppleWebKit/605.1.15 " \
               "(KHTML, like Gecko) Version/15.4 Safari/605.1.15"

static const char *s_fixtures = "fixtures";
static int s_host_calls;

void net_set_fixture_dir(const char *dir)
{
    if (dir && dir[0])
        s_fixtures = dir;
}

static void nlog(const char *fmt, ...)
{
    char b[256];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    app_log_line(b);
}

#ifdef __ORBIS__

#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Http.h>
#include <orbis/libkernel.h>

static int s_pool = -1, s_ssl = -1, s_http = -1;

int net_boot(void)
{
    int rc;

    if (s_http >= 0)
        return 0;

    rc = sceNetInit();
    if (!rc)
        nlog("net: sceNetInit ok");
    s_pool = sceNetPoolCreate("ump-http", 64 * 1024, 0);
    if (s_pool < 0) {
        nlog("net: pool create failed 0x%08X", (unsigned)s_pool);
        return -1;
    }
    s_ssl = sceSslInit(128 * 1024);
    if (s_ssl < 0) {
        nlog("net: ssl init failed 0x%08X", (unsigned)s_ssl);
        return -1;
    }
    s_http = sceHttpInit(s_pool, s_ssl, 512 * 1024);
    if (s_http < 0) {
        nlog("net: http init failed 0x%08X", (unsigned)s_http);
        return -1;
    }
    nlog("net: stack up (pool, ssl, http)");
    return 0;
}

int net_ready(void)
{
    return s_http >= 0 || net_boot() == 0;
}

int net_http_id(void)
{
    return s_http;
}

typedef struct NetStream {
    int  t, c, r;
    int  code;
    int  eof;
} NetStream;

static int open_ids(const char *url, const char *hdr, NetStream *s, int streaming)
{
    int         t, c, r, rc;

    if (net_boot() != 0)
        return -1;
    t = sceHttpCreateTemplate(s_http, NET_UA, 1, 1);
    if (t < 0) {
        nlog("net: template failed 0x%08X", (unsigned)t);
        return -1;
    }
    /* Timeouts are microseconds. A dead mirror must reach an error code rather
     * than a UI that waits forever; the header declares these without
     * prototypes, so the comment is the contract. */
    (void)sceHttpSetConnectTimeOut(t, 8000000u);
    (void)sceHttpSetRecvTimeOut(t, streaming ? 20000000u : 15000000u);
    c = sceHttpCreateConnectionWithURL(t, url, false);
    if (c < 0) {
        nlog("net: connection failed 0x%08X for %.120s", (unsigned)c, url);
        sceHttpDeleteTemplate(t);
        return -1;
    }
    r = sceHttpCreateRequestWithURL2(c, "GET", url, 0);
    if (r < 0) {
        nlog("net: request failed 0x%08X", (unsigned)r);
        sceHttpDeleteConnection(c);
        sceHttpDeleteTemplate(t);
        return -1;
    }
    /* Some hosts (archive.org, podcast CDNs) refuse a client that will not say
     * what it accepts; the others ignore it. The caller's extra header -- a
     * Plex token, a Jellyfin key -- has to be present before the send. */
    (void)sceHttpAddRequestHeader(r, "Accept", "*/*", 1);
    if (hdr && hdr[0]) {
        /* "Name: value" in one line: split so the API gets the pair it wants. */
        const char *colon = strchr(hdr, ':');

        if (colon) {
            char name[64];
            size_t n = (size_t)(colon - hdr);

            if (n >= sizeof(name))
                n = sizeof(name) - 1;
            memcpy(name, hdr, n);
            name[n] = 0;
            while (colon[1] == ' ')
                colon++;
            (void)sceHttpAddRequestHeader(r, name, colon + 1, 1);
        }
    }
    rc = sceHttpSendRequest(r, NULL, 0);
    if (rc < 0) {
        nlog("net: send failed 0x%08X for %.120s", (unsigned)rc, url);
        sceHttpDeleteRequest(r);
        sceHttpDeleteConnection(c);
        sceHttpDeleteTemplate(t);
        return -1;
    }
    s->t = t;
    s->c = c;
    s->r = r;
    {
        int status = 0;

        if (sceHttpGetStatusCode(r, &status) == 0)
            s->code = status;
    }
    return 0;
}

int net_get(const char *url, const char *hdr, char *out, int cap, NetMeta *m)
{
    NetStream s;
    int       n = 0, got, t0;
    char      b[192];

    if (m)
        memset(m, 0, sizeof(*m));
    if (!url || !out || cap < 2)
        return -1;

    memset(&s, 0, sizeof(s));
    s.code = -1;
    t0 = (int)(sceKernelGetProcessTime() / 1000ULL);
    if (open_ids(url, hdr, &s, 0) != 0) {
        if (m) {
            snprintf(m->err, sizeof(m->err), "connect failed");
            m->code = -1;
        }
        return -1;
    }
    while (n < cap - 1) {
        got = sceHttpReadData(s.r, out + n, (uint32_t)(cap - 1 - n));
        if (got <= 0)
            break;
        n += got;
    }
    out[n] = 0;
    sceHttpDeleteRequest(s.r);
    sceHttpDeleteConnection(s.c);
    sceHttpDeleteTemplate(s.t);

    if (m) {
        m->code  = s.code;
        m->bytes = n;
        m->ms    = (int)(sceKernelGetProcessTime() / 1000ULL) - t0;
        if (n <= 0)
            snprintf(m->err, sizeof(m->err), "empty body (HTTP %d)", s.code);
        else if (s.code >= 400)
            snprintf(m->err, sizeof(m->err), "HTTP %d", s.code);
    }
    snprintf(b, sizeof(b), "net: GET %.90s -> %d in %d ms (%d bytes)", url,
             s.code, m ? m->ms : 0, n);
    nlog(b);
    return n > 0 ? n : -1;
}

NetStream *net_stream_open(const char *url)
{
    NetStream *s = calloc(1, sizeof(*s));

    if (!s)
        return NULL;
    s->t = s->c = s->r = -1;
    if (!url || open_ids(url, NULL, s, 1) != 0) {
        free(s);
        return NULL;
    }
    nlog("net: stream open %.110s (HTTP %d)", url, s->code);
    return s;
}

int net_stream_read(NetStream *s, void *buf, int n)
{
    int got;

    if (!s || s->eof)
        return 0;
    got = sceHttpReadData(s->r, buf, (uint32_t)n);
    if (got <= 0) {
        s->eof = 1;
        return 0;
    }
    return got;
}

int net_stream_code(const NetStream *s)
{
    return s ? s->code : -1;
}

void net_stream_close(NetStream *s)
{
    if (!s)
        return;
    if (s->r >= 0) sceHttpDeleteRequest(s->r);
    if (s->c >= 0) sceHttpDeleteConnection(s->c);
    if (s->t >= 0) sceHttpDeleteTemplate(s->t);
    free(s);
}

#else  /* host: fixtures, so the screens and parsers run without a console */

static const char *fixture_for(const char *url)
{
    if (!url)
        return "index.html";
    if (strstr(url, "radio-browser"))
        return "radio.json";
    if (strstr(url, "somafm"))
        return "somafm.json";
    if (strstr(url, "advancedsearch"))
        return "archive.json";
    if (strstr(url, "archive.org/metadata"))
        return "archive_meta.json";
    if (strstr(url, "plex") || strstr(url, "sections"))
        return "plex_sections.xml";
    if (strstr(url, "Items"))
        return "jellyfin.json";
    if (strstr(url, "rss") || strstr(url, ".xml"))
        return "podcast.xml";
    if (strstr(url, "download.blender.org"))
        return "index.html";
    return "index.html";
}

int net_boot(void)
{
    return 0;
}

int net_ready(void)
{
    return 1;
}

int net_http_id(void)
{
    return -1;
}

int net_get(const char *url, const char *hdr, char *out, int cap, NetMeta *m)
{
    char  path[512];
    FILE *f;
    int   n;
    const char *name = fixture_for(url);

    (void)hdr;
    if (m)
        memset(m, 0, sizeof(*m));
    if (!out || cap < 2)
        return -1;
    snprintf(path, sizeof(path), "%s/%s", s_fixtures, name);
    f = fopen(path, "rb");
    if (!f) {
        if (m) {
            m->code = -1;
            snprintf(m->err, sizeof(m->err), "fixture %s missing", name);
        }
        return -1;
    }
    n = (int)fread(out, 1, (size_t)(cap - 1), f);
    fclose(f);
    out[n > 0 ? n : 0] = 0;
    s_host_calls++;
    if (m) {
        m->code  = 200;
        m->bytes = n;
        m->ms    = 3 + n / 4096;
    }
    nlog("net: host fixture %.40s -> %d bytes (%s)", url, n, name);
    return n > 0 ? n : -1;
}

typedef struct NetStream {
    FILE *f;
    int   code;
} NetStream;

NetStream *net_stream_open(const char *url)
{
    char       path[512];
    NetStream *s = calloc(1, sizeof(*s));

    (void)url;
    if (!s)
        return NULL;
    /* A stream on the host is a silent second of "audio": the walk proves the
     * state machine, not the sound. */
    snprintf(path, sizeof(path), "%s/podcast.xml", s_fixtures);
    s->f = fopen(path, "rb");
    s->code = 200;
    if (!s->f) {
        free(s);
        return NULL;
    }
    return s;
}

int net_stream_read(NetStream *s, void *buf, int n)
{
    if (!s || !s->f)
        return 0;
    return (int)fread(buf, 1, (size_t)n, s->f);
}

int net_stream_code(const NetStream *s)
{
    return s ? s->code : -1;
}

void net_stream_close(NetStream *s)
{
    if (!s)
        return;
    if (s->f)
        fclose(s->f);
    free(s);
}

#endif
