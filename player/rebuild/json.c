/* json.c - see json.h. Arena bump allocation, recursive descent, bounded. */
#include "json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char  *p;
    size_t left;
    int    oom;
} Arena;

static void *take(Arena *a, size_t n)
{
    void *r;

    n = (n + 7u) & ~(size_t)7u;
    if (n > a->left) {
        a->oom = 1;
        return NULL;
    }
    r = a->p;
    a->p += n;
    a->left -= n;
    memset(r, 0, n);
    return r;
}

typedef struct {
    const char *s;
    size_t      n, i;
    Arena      *a;
    char       *err;
    size_t      errcap;
    int         depth;
} P;

static void fail(P *p, const char *why)
{
    if (p->err && p->errcap && !p->err[0])
        snprintf(p->err, p->errcap, "%s at byte %lu", why, (unsigned long)p->i);
}

static void skip_ws(P *p)
{
    while (p->i < p->n) {
        char c = p->s[p->i];

        if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
            p->i++;
        else
            break;
    }
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Copies a string literal into the arena, decoding the escapes that matter for
 * titles. Invalid escapes are kept literally rather than failing the document:
 * a stray backslash in one title must not cost the whole list. */
static char *read_string(P *p)
{
    size_t start, out_len = 0, cap;
    char  *out;

    if (p->i >= p->n || p->s[p->i] != '"') {
        fail(p, "expected string");
        return NULL;
    }
    p->i++;
    start = p->i;
    /* Worst case is the same length; escapes only ever shorten. */
    while (p->i < p->n && p->s[p->i] != '"') {
        if (p->s[p->i] == '\\' && p->i + 1 < p->n)
            p->i++;
        p->i++;
    }
    if (p->i >= p->n) {
        fail(p, "unterminated string");
        return NULL;
    }
    cap = p->i - start + 1;
    out = take(p->a, cap);
    if (!out) {
        fail(p, "out of arena");
        return NULL;
    }

    p->i = start;
    while (p->i < p->n && p->s[p->i] != '"') {
        char c = p->s[p->i];

        if (c == '\\' && p->i + 1 < p->n) {
            char e = p->s[p->i + 1];

            p->i += 2;
            switch (e) {
            case 'n': out[out_len++] = '\n'; break;
            case 't': out[out_len++] = '\t'; break;
            case 'r': out[out_len++] = '\r'; break;
            case 'b': out[out_len++] = '\b'; break;
            case 'f': out[out_len++] = '\f'; break;
            case 'u': {
                /* BMP only; a surrogate pair is emitted as two bytes so a title
                 * with an emoji does not swallow the rest of the string. */
                int v = 0, k;

                if (p->i + 4 > p->n)
                    break;
                for (k = 0; k < 4; k++) {
                    int h = hexval(p->s[p->i + k]);

                    if (h < 0) { v = -1; break; }
                    v = v * 16 + h;
                }
                p->i += 4;
                if (v < 0)
                    break;
                if (v < 0x80) {
                    out[out_len++] = (char)v;
                } else if (v < 0x800) {
                    out[out_len++] = (char)(0xC0 | (v >> 6));
                    out[out_len++] = (char)(0x80 | (v & 0x3F));
                } else {
                    out[out_len++] = (char)(0xE0 | (v >> 12));
                    out[out_len++] = (char)(0x80 | ((v >> 6) & 0x3F));
                    out[out_len++] = (char)(0x80 | (v & 0x3F));
                }
                break;
            }
            default: out[out_len++] = e; break;
            }
        } else {
            out[out_len++] = c;
            p->i++;
        }
    }
    out[out_len] = 0;
    p->i++;                       /* closing quote */
    return out;
}

static JVal *parse_value(P *p);

static JVal *new_val(P *p, JKind k)
{
    JVal *v = take(p->a, sizeof(*v));

    if (!v) {
        fail(p, "out of arena");
        return NULL;
    }
    v->k = k;
    return v;
}

static JVal *parse_array(P *p)
{
    JVal *a = new_val(p, J_ARR);
    JVal *tail = NULL;

    if (!a)
        return NULL;
    p->i++;                       /* '[' */
    skip_ws(p);
    if (p->i < p->n && p->s[p->i] == ']') {
        p->i++;
        return a;
    }
    for (;;) {
        JVal *v = parse_value(p);

        if (!v)
            return NULL;
        if (tail)
            tail->next = v;
        else
            a->child = v;
        tail = v;
        a->len++;
        skip_ws(p);
        if (p->i < p->n && p->s[p->i] == ',') {
            p->i++;
            skip_ws(p);
            continue;
        }
        if (p->i < p->n && p->s[p->i] == ']') {
            p->i++;
            return a;
        }
        fail(p, "expected , or ]");
        return NULL;
    }
}

static JVal *parse_object(P *p)
{
    JVal *o = new_val(p, J_OBJ);
    JVal *tail = NULL;

    if (!o)
        return NULL;
    p->i++;                       /* '{' */
    skip_ws(p);
    if (p->i < p->n && p->s[p->i] == '}') {
        p->i++;
        return o;
    }
    for (;;) {
        char *key;
        JVal *v;

        skip_ws(p);
        key = read_string(p);
        if (!key)
            return NULL;
        skip_ws(p);
        if (p->i >= p->n || p->s[p->i] != ':') {
            fail(p, "expected :");
            return NULL;
        }
        p->i++;
        skip_ws(p);
        v = parse_value(p);
        if (!v)
            return NULL;
        v->key = key;
        if (tail)
            tail->next = v;
        else
            o->child = v;
        tail = v;
        o->len++;
        skip_ws(p);
        if (p->i < p->n && p->s[p->i] == ',') {
            p->i++;
            continue;
        }
        if (p->i < p->n && p->s[p->i] == '}') {
            p->i++;
            return o;
        }
        fail(p, "expected , or }");
        return NULL;
    }
}

static JVal *parse_value(P *p)
{
    JVal *v;

    if (p->depth++ > 24) {
        fail(p, "nesting too deep");
        return NULL;
    }
    skip_ws(p);
    if (p->i >= p->n) {
        fail(p, "unexpected end");
        return NULL;
    }

    switch (p->s[p->i]) {
    case '{': v = parse_object(p); break;
    case '[': v = parse_array(p); break;
    case '"':
        v = new_val(p, J_STR);
        if (v) {
            v->s = read_string(p);
            if (!v->s)
                v = NULL;
            else
                v->len = (int)strlen(v->s);
        }
        break;
    case 't':
        if (p->n - p->i >= 4 && !memcmp(p->s + p->i, "true", 4)) {
            v = new_val(p, J_BOOL);
            if (v) v->b = 1;
            p->i += 4;
        } else {
            fail(p, "bad literal");
            return NULL;
        }
        break;
    case 'f':
        if (p->n - p->i >= 5 && !memcmp(p->s + p->i, "false", 5)) {
            v = new_val(p, J_BOOL);
            if (v) v->b = 0;
            p->i += 5;
        } else {
            fail(p, "bad literal");
            return NULL;
        }
        break;
    case 'n':
        if (p->n - p->i >= 4 && !memcmp(p->s + p->i, "null", 4)) {
            v = new_val(p, J_NULL);
            p->i += 4;
        } else {
            fail(p, "bad literal");
            return NULL;
        }
        break;
    default: {
        char  tmp[64];
        size_t k = 0;
        int   started = 0;

        while (p->i < p->n && k + 1 < sizeof(tmp)) {
            char c = p->s[p->i];

            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' ||
                c == 'e' || c == 'E') {
                tmp[k++] = c;
                started = 1;
                p->i++;
            } else {
                break;
            }
        }
        if (!started) {
            fail(p, "unexpected character");
            return NULL;
        }
        tmp[k] = 0;
        v = new_val(p, J_NUM);
        if (v)
            v->n = strtod(tmp, NULL);
        break;
    }
    }
    p->depth--;
    return v;
}

JVal *json_parse(const char *buf, size_t len, char *arena, size_t cap,
                 char *err, size_t errcap)
{
    Arena a;
    P     p;
    JVal *root;

    if (err && errcap)
        err[0] = 0;
    if (!buf || !arena || !cap)
        return NULL;

    a.p    = arena;
    a.left = cap;
    a.oom  = 0;

    memset(&p, 0, sizeof(p));
    p.s      = buf;
    p.n      = len;
    p.a      = &a;
    p.err    = err;
    p.errcap = errcap;

    root = parse_value(&p);
    if (!root)
        return NULL;
    skip_ws(&p);
    while (p.i < p.n && p.s[p.i] == 0)
        p.i++;                        /* a stray NUL from a fixed buffer */
    if (p.i < p.n)
        return NULL;                  /* trailing rubbish is a bad document */
    return root;
}

const JVal *json_get(const JVal *o, const char *key)
{
    const JVal *v;

    if (!o || o->k != J_OBJ || !key)
        return NULL;
    for (v = o->child; v; v = v->next)
        if (v->key && !strcmp(v->key, key))
            return v;
    return NULL;
}

const JVal *json_at(const JVal *a, int i)
{
    const JVal *v;

    if (!a || a->k != J_ARR || i < 0)
        return NULL;
    for (v = a->child; v && i > 0; v = v->next)
        i--;
    return v;
}

int json_count(const JVal *a)
{
    return (a && (a->k == J_ARR || a->k == J_OBJ)) ? a->len : 0;
}

const char *json_str(const JVal *v, const char *def)
{
    return (v && v->k == J_STR && v->s) ? v->s : def;
}

double json_num(const JVal *v, double def)
{
    return (v && v->k == J_NUM) ? v->n : def;
}

int json_bool(const JVal *v, int def)
{
    return (v && v->k == J_BOOL) ? v->b : def;
}

const char *json_gets(const JVal *o, const char *key, const char *def)
{
    return json_str(json_get(o, key), def);
}

double json_getn(const JVal *o, const char *key, double def)
{
    return json_num(json_get(o, key), def);
}
