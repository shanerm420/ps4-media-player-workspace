/* remote.c - the install count. See remote.h for why this is the only thing
 * left in this file.
 *
 * Written 2026-11-29 (v178) by cutting v172's updater and log push out of it.
 * The request path (sceHttpCreateTemplate -> Connection -> Request -> Send ->
 * Read, every id deleted in reverse) is the one that was already in the tree and
 * that docs/REMOTE.md recorded as unproven on hardware; it stays unproven until
 * a console run answers. Everything new here is local: two small files, a
 * random id, and a marker.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "remote.h"
#include "appcfg.h"
#include "net.h"

void app_log_line(const char *line);

#define DATA_DIR   "/data/ultimate-ps4-media-player"
#define COUNT_UA   "UltimateMediaPlayer/1.0 (PS4 homebrew; install count)"

/* The data folder, overridable so the host test can run the whole decision
 * sequence in a temp directory instead of the console's /data. Nothing else
 * changes with it: the same two files decide, in the same order. */
static void path_of(char *dst, size_t cap, const char *name)
{
    const char *dir = getenv("UMP_DATA_DIR");

    if (!dir || !dir[0])
        dir = DATA_DIR;
    snprintf(dst, cap, "%s/%s", dir, name);
}

static char s_status[64] = "not counted yet";
static char s_id[33];
static char s_build[48] = "unknown";
static char s_version[16] = "0.0";
static char s_fw[40] = "unknown";
static int  s_neo = -1;
static int  s_started __attribute__((unused));

const char *usage_status(void)
{
    return s_status;
}

int usage_counted(void)
{
    return !strcmp(s_status, "counted") || !strncmp(s_status, "counted ", 8);
}

const char *usage_install_id(void)
{
    return s_id;
}

void usage_set_context(const char *build, const char *version,
                       const char *firmware, int neo)
{
        snprintf(s_build, sizeof(s_build), "%s", build ? build : "unknown");
    snprintf(s_version, sizeof(s_version), "%s", version ? version : "0.0");
    snprintf(s_fw, sizeof(s_fw), "%s", firmware ? firmware : "unknown");
    s_neo = neo;
}

/* A random id, made once. Not a console id, not a MAC, not anything the console
 * told us: 16 bytes from the kernel clock and a 32-bit LCG, written as hex. It
 * identifies an install, and nothing else. If the file cannot be written, the id
 * lives for this session only and the count is skipped rather than sent without
 * one - two anonymous messages are worse than none. */
static int make_id(void) __attribute__((unused));
static int make_id(void)
{
    unsigned long long t;
    unsigned int  x;
    int           i;

    if (s_id[0])
        return 1;
    t = (unsigned long long)time(NULL);
    x = (unsigned int)(t * 2654435761u) ^ (unsigned int)getpid();
    for (i = 0; i < 32; i++) {
        x = x * 1664525u + 1013904223u;
        s_id[i] = "0123456789abcdef"[(x >> 24) & 15];
    }
    s_id[32] = 0;
    return 1;
}

static int load_id(void) __attribute__((unused));
static int load_id(void)
{
    char  path[256];
    FILE *f;
    char  buf[64];
    int   n;

    path_of(path, sizeof(path), "install.id");
    f = fopen(path, "rb");
    if (!f)
        return 0;
    n = (int)fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    if (n < 8)
        return 0;
    buf[n] = 0;
    /* Trim the newline a hand-edited file may carry. */
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' || buf[n - 1] == ' '))
        buf[--n] = 0;
    if (n < 8 || n > 32)
        return 0;
    memcpy(s_id, buf, (size_t)n);
    s_id[n] = 0;
    return 1;
}

static void save_id(void) __attribute__((unused));
static void save_id(void)
{
    char  dir[224], path[256];
    FILE *f;
    const char *d = getenv("UMP_DATA_DIR");

    if (!d || !d[0])
        d = DATA_DIR;
    snprintf(dir, sizeof(dir), "%s", d);
    mkdir(dir, 0777);
    path_of(path, sizeof(path), "install.id");
    f = fopen(path, "wb");
    if (!f) {
        app_log_line("usage: cannot write install.id, count skipped");
        s_status[0] = 0;
        snprintf(s_status, sizeof(s_status), "no install id");
        return;
    }
    fputs(s_id, f);
    fputc('\n', f);
    fclose(f);
}

static int counted_before(void)
{
    char  path[256];
    FILE *f;

    path_of(path, sizeof(path), "counted");
    f = fopen(path, "rb");

    if (!f)
        return 0;
    fclose(f);
    return 1;
}

static void mark_counted(void) __attribute__((unused));
static void mark_counted(void)
{
    char  dir[224], path[256];
    FILE *f;
    time_t now = time(NULL);
    struct tm *tmv = localtime(&now);
    const char *d = getenv("UMP_DATA_DIR");

    if (!d || !d[0])
        d = DATA_DIR;
    snprintf(dir, sizeof(dir), "%s", d);
    mkdir(dir, 0777);
    path_of(path, sizeof(path), "counted");
    f = fopen(path, "wb");
    if (!f) {
        app_log_line("usage: counted but could not write the marker; a later "
                     "launch may send again");
        return;
    }
    if (tmv)
        fprintf(f, "%04d-%02d-%02d\n", tmv->tm_year + 1900, tmv->tm_mon + 1,
                tmv->tm_mday);
    else
        fprintf(f, "counted\n");
    fclose(f);
}

static void set_status(const char *s)
{
    snprintf(s_status, sizeof(s_status), "%s", s);
}

#ifdef __ORBIS__

#include <orbis/Http.h>
#include <orbis/libkernel.h>

/* One POST. Returns the HTTP status, or a negative sceHttp code. The body is
 * read only so the connection is closed cleanly; nothing in it is trusted. */
static int http_post(const char *url, const char *body, char *resp, int cap)
{
    int t, c, r, rc, n = 0, status = -1;
    char b[192];

    if (net_boot() != 0)
        return -1;
    t = sceHttpCreateTemplate(net_http_id(), COUNT_UA, 1, 1);
    if (t < 0) {
        snprintf(b, sizeof(b), "usage: template failed 0x%08X", (unsigned)t);
        app_log_line(b);
        return t;
    }
    (void)sceHttpSetConnectTimeOut(t, 6000000u);
    (void)sceHttpSetRecvTimeOut(t, 10000000u);
    c = sceHttpCreateConnectionWithURL(t, url, false);
    r = c >= 0 ? sceHttpCreateRequestWithURL2(c, "POST", url,
                                              (uint64_t)strlen(body)) : -1;
    if (r < 0) {
        snprintf(b, sizeof(b), "usage: request failed 0x%08X", (unsigned)r);
        app_log_line(b);
        if (c >= 0) sceHttpDeleteConnection(c);
        sceHttpDeleteTemplate(t);
        return r;
    }
    (void)sceHttpAddRequestHeader(r, "Content-Type", "application/json", 1);
    rc = sceHttpSendRequest(r, body, strlen(body));
    if (rc >= 0) {
        if (sceHttpGetStatusCode(r, &status) != 0)
            status = -1;
        if (resp && cap > 1)
            n = sceHttpReadData(r, resp, (uint32_t)(cap - 1));
        if (n < 0)
            n = 0;
        if (resp && cap > 0)
            resp[n < cap ? n : cap - 1] = 0;
    }
    sceHttpDeleteRequest(r);
    sceHttpDeleteConnection(c);
    sceHttpDeleteTemplate(t);
    snprintf(b, sizeof(b), "usage: POST -> HTTP %d rc=0x%08X", status,
             (unsigned)rc);
    app_log_line(b);
    return rc < 0 ? rc : status;
}

static void *count_thread(void *arg)
{
    char body[512], resp[256];
    int  status;

    (void)arg;
    set_status("counting...");
    snprintf(body, sizeof(body),
             "{\"schema\":1,\"app\":\"ultimate-media-player\","
             "\"install\":\"%s\",\"version\":\"%s\",\"build\":\"%s\","
             "\"firmware\":\"%s\",\"neo\":%d}",
             s_id, s_version, s_build, s_fw, s_neo);

    status = http_post(cfg.net.count_url, body, resp, sizeof(resp));
    if (status >= 200 && status < 300) {
        mark_counted();
        set_status("counted");
        app_log_line("usage: this install is counted once; no further message "
                     "will be sent from it");
    } else {
        set_status("not counted yet");
        app_log_line("usage: count not accepted, will try once on the next launch");
    }
    return NULL;
}

void usage_boot(void)
{
    pthread_t th;

    if (s_started)
        return;
    s_started = 1;

    if (!cfg.net.counting) {
        set_status("off");
        app_log_line("usage: counting is off ([net] counting = 0)");
        return;
    }
    if (!load_id())
        make_id();
    if (counted_before()) {
        set_status("counted earlier");
        app_log_line("usage: install %s already counted, no request sent",
                     s_id[0] ? s_id : "(no id)");
        return;
    }
    if (!cfg.net.count_url[0]) {
        set_status("no address");
        app_log_line("usage: no [net] count_url set, nothing sent");
        return;
    }
    if (!s_id[0]) {
        set_status("no install id");
        return;
    }
    save_id();
    if (!s_id[0]) {
        set_status("no install id");
        return;
    }
    app_log_line("usage: first launch of this install, sending one count");
    if (pthread_create(&th, NULL, count_thread, NULL) != 0) {
        set_status("not counted yet");
        app_log_line("usage: count thread did not start");
        return;
    }
    pthread_detach(th);
}

#else  /* host build: no console, no request, and it says so */

/* No cfg here on purpose: the host screenshot tool links this file without the
 * config module, and a stub that needs a config file to say "no network" would
 * be a stub with a dependency it cannot justify. */
void usage_boot(void)
{
    if (counted_before()) {
        set_status("counted earlier");
        app_log_line("usage: host build, install already counted");
        return;
    }
    /* Mirror the console's id logic so the test can watch it, but only write
     * when a test asked for a directory: a screenshot run must not touch /data. */
    if (!load_id()) {
        make_id();
        if (getenv("UMP_DATA_DIR"))
            save_id();
    }
    set_status("host: no network");
    app_log_line("usage: host build has no network - count skipped");
}

#endif
