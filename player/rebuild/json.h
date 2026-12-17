/* json.h - the smallest JSON reader this app needs, and no more.
 *
 * Written 2026-11-29 for the network layer. Every media API we talk to (Radio
 * Browser, archive.org, Jellyfin, Openverse) answers in JSON, and the toolchain
 * has no parser. This one is a recursive-descent reader over a caller-owned
 * arena: it never allocates, never frees, and a malformed document returns NULL
 * instead of walking off the end.
 *
 * What it does not do: numbers outside double, \u escapes beyond BMP-adjacent
 * pass-through, duplicate-key resolution, or DOM mutation. None of the APIs
 * need them.
 */
#ifndef JSON_H
#define JSON_H

#include <stddef.h>

typedef enum {
    J_NULL = 0,
    J_BOOL,
    J_NUM,
    J_STR,
    J_ARR,
    J_OBJ
} JKind;

typedef struct JVal JVal;

struct JVal {
    JKind        k;
    int          b;        /* J_BOOL */
    double       n;        /* J_NUM */
    char        *s;        /* J_STR, NUL-terminated in the arena */
    int          len;      /* J_STR length in bytes, before unescaping */
    JVal        *child;    /* J_ARR / J_OBJ first child */
    JVal        *next;     /* next sibling */
    char        *key;      /* J_OBJ member name, NUL-terminated */
};

/* Parse `len` bytes at `buf`. Returns the root, or NULL with `err` set. The
 * arena must outlive every value returned; 4x the document size is generous. */
JVal       *json_parse(const char *buf, size_t len, char *arena, size_t cap,
                       char *err, size_t errcap);

/* Object member by name. NULL when absent or when `o` is not an object. */
const JVal *json_get(const JVal *o, const char *key);
/* Array element by index, and its length (0 for anything but an array). */
const JVal *json_at(const JVal *a, int i);
int         json_count(const JVal *a);

const char *json_str(const JVal *v, const char *def);
double      json_num(const JVal *v, double def);
int         json_bool(const JVal *v, int def);
/* Convenience: member string/number with a default. */
const char *json_gets(const JVal *o, const char *key, const char *def);
double      json_getn(const JVal *o, const char *key, double def);

#endif
