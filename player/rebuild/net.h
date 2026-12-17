/* net.h - one HTTP(S) stack for the whole app, and the two shapes a caller
 * needs: fetch a document, or stream a body.
 *
 * Written 2026-11-29. Before this, the only network code was remote.c's log
 * push and update download, each with its own copy of the init order. The
 * repositories need the same stack for text and for audio, so the stack moved
 * here and remote.c calls net_boot().
 *
 * The order is the one the project's net notes require and is not negotiable:
 * sceNetInit, sceNetPoolCreate, sceSslInit(bytes), sceHttpInit(pool, ssl, bytes).
 * The host build has no stack: it answers from fixtures so the parsers and the
 * screens can be exercised without a console, and says so in the log.
 */
#ifndef NET_H
#define NET_H

#include <stddef.h>

typedef struct {
    int  code;        /* HTTP status, or the negative sceHttp return */
    int  ms;          /* wall time for the whole request */
    int  bytes;       /* body bytes read */
    char err[64];     /* "" on success, else why not */
} NetMeta;

/* 0 when the stack is up (or the host build is answering), -1 otherwise. */
int net_boot(void);
int net_ready(void);
/* The sceHttp context, so remote.c can create its own templates on the same
 * stack instead of initialising a second one (-1 on the host). */
int net_http_id(void);

/* GET `url` into `out` (NUL-terminated, at most cap-1 bytes). `hdr` is an
 * optional extra header line, e.g. "X-Plex-Token: abc". Returns bytes, or -1. */
int net_get(const char *url, const char *hdr, char *out, int cap, NetMeta *m);

/* A body read in pieces: for audio, where waiting for the whole file would
 * mean a silent screen for a minute. */
typedef struct NetStream NetStream;

NetStream *net_stream_open(const char *url);
/* >0 bytes read, 0 at end, -1 on error. Blocks until something arrives. */
int        net_stream_read(NetStream *s, void *buf, int n);
void       net_stream_close(NetStream *s);
int        net_stream_code(const NetStream *s);

/* Test hook: the host build maps a URL to a fixture file. No effect on console. */
void net_set_fixture_dir(const char *dir);

#endif
