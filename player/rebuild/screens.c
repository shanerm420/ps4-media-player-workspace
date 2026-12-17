/* screens.c - the rebuilt player's screens, drawn with the small rasterizer.
 *
 * One accent per section, one thing for the eye to land on, and prompts that are
 * only for keys that actually do something on that screen. Everything is
 * authored at 1920x1080 and scaled by g->s, so the 960x540 floor gets the same
 * layout, not a second one.
 */
#include "screens.h"
#include "layers.h"
#include "decor.h"
#include "theme.h"
#include "remote.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The shell has no colours of its own: every role is the current skin's. */
#define C_BG_TOP (theme_current()->bg_top)
#define C_BG_BOT (theme_current()->bg_bot)
#define C_SURF   (theme_current()->surf)
#define C_SURF2  (theme_current()->surf2)
#define C_RAISE  (theme_current()->raise)
#define C_TXT    (theme_current()->txt)
#define C_SUB    (theme_current()->sub)
#define C_MUTE   (theme_current()->mute)
#define C_ACC    (theme_current()->acc)
#define C_ACC_D  (theme_current()->acc_d)
#define C_ACC2   (theme_current()->acc2)
#define C_ACC3   (theme_current()->acc3)
#define C_LIP    (theme_current()->lip)
#define C_BLACK  RGB(0, 0, 0)

#define M      72
#define RAIL   300
#define TOPBAR 96
#define BOTBAR 96
#define RAD    20

static int D(const Gfx *g, float v)
{
    return (int)(v * g->s + 0.5f);
}

/* ---- pointer targets ---------------------------------------------------- */

/* Every control a click can land on is recorded as it is drawn. The app reads
 * this list on a mouse click, so the pointer acts on the control under it.
 * Rebuilt every frame; zones never outlive the screen that drew them. */
static Hot s_hot[HOT_MAX];
static int s_hot_n;

void screens_hot_begin(void)
{
    s_hot_n = 0;
}

static void hot(int kind, int a, int b, int x, int y, int w, int h)
{
    if (s_hot_n >= HOT_MAX || w <= 0 || h <= 0)
        return;
    s_hot[s_hot_n].kind = kind;
    s_hot[s_hot_n].a = a;
    s_hot[s_hot_n].b = b;
    s_hot[s_hot_n].x = x;
    s_hot[s_hot_n].y = y;
    s_hot[s_hot_n].w = w;
    s_hot[s_hot_n].h = h;
    s_hot_n++;
}

int screens_hot_count(void)
{
    return s_hot_n;
}

const Hot *screens_hot(int i)
{
    return (i >= 0 && i < s_hot_n) ? &s_hot[i] : NULL;
}

int screens_hot_at(int x, int y, Hot *out)
{
    int i;

    /* last drawn wins: a prompt on top of a card is the thing the pointer is
     * over, not the card behind it */
    for (i = s_hot_n - 1; i >= 0; i--) {
        const Hot *z = &s_hot[i];

        if (x >= z->x && x < z->x + z->w && y >= z->y && y < z->y + z->h) {
            if (out) *out = *z;
            return 1;
        }
    }
    return 0;
}

static void txt(Canvas *c, const Gfx *g, const Font *f, int x, int y, float px,
                const char *s, uint32_t col, int a)
{
    cv_text(c, f, x, y, D(g, px), s, col, a);
}

static void txt_t(Canvas *c, const Gfx *g, const Font *f, int x, int y, float px,
                  const char *s, uint32_t col, int a, float track)
{
    cv_text_t(c, f, x, y, D(g, px), s, col, a, D(g, track));
}

static void txt_w(Canvas *c, const Gfx *g, const Font *f, int x, int y, float px,
                  int maxw, const char *s, uint32_t col, int a)
{
    cv_text_ellipsis(c, f, x, y, D(g, px), maxw, s, col, a);
}

static int tw(const Gfx *g, const Font *f, float px, const char *s)
{
    return cv_text_w(f, D(g, px), s);
}

static const char *num(long v, char *b)
{
    char raw[24];
    int n, i, o = 0;

    snprintf(raw, sizeof(raw), "%ld", v);
    n = (int)strlen(raw);
    for (i = 0; i < n; i++) {
        if (i && (n - i) % 3 == 0)
            b[o++] = ',';
        b[o++] = raw[i];
    }
    b[o] = 0;
    return b;
}

static void card(Canvas *c, const Gfx *g, int x, int y, int w, int h, int r)
{
    cv_rrect_grad(c, x, y, w, h, D(g, r), C_SURF2, C_SURF, 255);
    cv_rrect_line(c, x, y, w, h, D(g, r), C_LIP, 13);
}

static void hairline(Canvas *c, int x, int y, int w, int a)
{
    cv_hline(c, x, y, w, C_LIP, a);
}

/* ---- small icons: line drawings, no glyph set needed --------------------- */

static void tri(Canvas *c, int x, int y, int w, int h, int dir, uint32_t col, int a)
{
    int r;

    for (r = 0; r < h; r++) {
        float t = h > 1 ? (float)r / (h - 1) : 0.5f;
        int ww = (int)(w * (1.0f - fabsf(2.0f * t - 1.0f)) + 0.5f);
        int x0 = dir > 0 ? x : x + w - ww;

        if (ww > 0)
            cv_fill_a(c, x0, y + r, ww, 1, col, a);
    }
}

static void icon(Canvas *c, const Gfx *g, int kind, int x, int y, int sz, uint32_t col, int a)
{
    int h = sz / 2;

    (void)g;

    switch (kind) {
    case 0:   /* play */
        tri(c, x + sz / 6, y, sz * 2 / 3, sz, 1, col, a);
        break;
    case 1:   /* pause */
        cv_fill_a(c, x + sz * 28 / 100, y, sz * 14 / 100, sz, col, a);
        cv_fill_a(c, x + sz * 58 / 100, y, sz * 14 / 100, sz, col, a);
        break;
    case 2:   /* previous */
        cv_fill_a(c, x, y, sz / 8 + 1, sz, col, a);
        tri(c, x + sz / 7, y, sz * 3 / 4, sz, -1, col, a);
        break;
    case 3:   /* next */
        cv_fill_a(c, x + sz - sz / 8 - 1, y, sz / 8 + 1, sz, col, a);
        tri(c, x + sz / 6, y, sz * 3 / 4, sz, 1, col, a);
        break;
    case 4:   /* note */
        cv_fill_a(c, x + sz * 62 / 100, y + sz * 4 / 100, sz * 8 / 100, sz * 62 / 100, col, a);
        cv_fill_a(c, x + sz * 62 / 100, y + sz * 4 / 100, sz * 26 / 100, sz * 10 / 100, col, a);
        cv_circle(c, x + sz * 52 / 100, y + sz * 76 / 100, sz * 16 / 100, col, a);
        break;
    case 5:   /* folder */
        cv_fill_a(c, x, y + sz * 22 / 100, sz, sz * 62 / 100, col, a);
        cv_fill_a(c, x, y + sz * 12 / 100, sz * 44 / 100, sz * 16 / 100, col, a);
        break;
    case 6:   /* gear */
        cv_circle(c, x + h, y + h, sz * 34 / 100, col, a);
        cv_circle(c, x + h, y + h, sz * 14 / 100, C_SURF, 255);
        for (int i = 0; i < 6; i++) {
            float an = (float)i * 3.14159f / 3.0f;

            cv_circle(c, x + h + (int)(cosf(an) * sz * 40 / 100),
                      y + h + (int)(sinf(an) * sz * 40 / 100), sz * 7 / 100, col, a);
        }
        break;
    case 7:   /* search */
        cv_circle(c, x + h - sz / 10, y + h - sz / 10, sz * 28 / 100, col, a);
        cv_circle(c, x + h - sz / 10, y + h - sz / 10, sz * 20 / 100, C_SURF, 255);
        cv_fill_a(c, x + sz * 64 / 100, y + sz * 64 / 100, sz * 26 / 100, sz * 7 / 100, col, a);
        break;
    case 8:   /* queue: three lines */
        for (int i = 0; i < 3; i++)
            cv_fill_a(c, x, y + sz * (16 + i * 30) / 100, sz, sz * 9 / 100, col, a);
        break;
    case 9:   /* drive */
        cv_rrect(c, x, y + sz * 20 / 100, sz, sz * 56 / 100, sz / 8, col, a);
        cv_fill_a(c, x + sz * 68 / 100, y + sz * 56 / 100, sz * 12 / 100, sz * 10 / 100,
                  C_SURF, 255);
        break;
    case 10:  /* picture */
        cv_rrect(c, x, y + sz * 12 / 100, sz, sz * 72 / 100, sz / 10, col, a);
        cv_circle(c, x + sz * 28 / 100, y + sz * 34 / 100, sz * 8 / 100, C_SURF, 255);
        break;
    case 11:  /* video */
        cv_rrect(c, x + sz * 8 / 100, y + sz * 8 / 100, sz * 84 / 100, sz * 80 / 100,
                 sz / 10, col, a);
        cv_fill_a(c, x + sz * 40 / 100, y + sz * 34 / 100, sz * 24 / 100, sz * 30 / 100,
                  C_SURF, 255);
        break;
    case 12:  /* home */
        for (int r = 0; r < sz / 2; r++)
            cv_hline(c, x + r, y + r, sz - 2 * r, col, a);
        cv_fill_a(c, x + sz * 20 / 100, y + sz * 46 / 100, sz * 60 / 100, sz * 42 / 100,
                  col, a);
        break;
    default:  /* volume */
        cv_fill_a(c, x, y + sz * 34 / 100, sz * 24 / 100, sz * 32 / 100, col, a);
        for (int r = 0; r < sz / 2; r++)
            cv_hline(c, x + sz * 24 / 100 + r, y + sz * 34 / 100 - r * 3 / 2,
                     sz - r * 2, col, a);
        break;
    }
}

/* ---- shared chrome ------------------------------------------------------ */

/* The decorations. They sit between the room and the cards, at a low alpha, so
 * they are scenery rather than a second interface: nothing here can cover a
 * label, and turning them off restores exactly the old plate. Motion is slow on
 * purpose - a drift of a few pixels a second, never a flash - and the pack is
 * the person's own, so "scary" and "cute" never arrive uninvited. */
static void decor_layer(Canvas *c, const Gfx *g, const Model *m)
{
    /* The sticker stack is drawn from the editor's own model (layers.c), so what
     * the user places is exactly what the menus wear - no second copy, no
     * "preview only" difference. */
    lay_draw(c, m->t, C_ACC, c->w, c->h, g->s);
}

void screens_background(Canvas *c, const Gfx *g, const Model *m)
{
    cv_vgrad(c, 0, 0, c->w, c->h, C_BG_TOP, C_BG_BOT, 255);
    /* one soft accent wash at the top left so the plate is not a flat slab */
    cv_vgrad(c, 0, 0, c->w, c->h / 2, C_ACC, C_BG_TOP, 16);
    decor_layer(c, g, m);
}

static void topbar(Canvas *c, const Gfx *g, const Model *m)
{
    const Track *t = &m->tr[m->now];
    int y = D(g, 34);

    txt_t(c, g, g->tiny, D(g, M), y, 15, "ULTIMATE", C_SUB, 255, 5.5f);
    txt_t(c, g, g->tiny,
          D(g, M) + cv_text_w_t(g->tiny, D(g, 15), "ULTIMATE", D(g, 5.5f)) + D(g, 18),
          y, 15, "PS4 MEDIA PLAYER", C_MUTE, 255, 3.0f);

    /* status chip, right */
    {
        int cw = D(g, 336), ch = D(g, 44);
        int cx = c->w - D(g, M) - cw;
        int cy = y - D(g, 8);

        cv_rrect(c, cx, cy, cw, ch, ch / 2, C_SURF2, 235);
        cv_rrect_line(c, cx, cy, cw, ch, ch / 2, C_LIP, 14);
        /* The chip tells the truth before anything has been picked. A green
         * PLAYING dot over a library that has never started wearing it is the
         * first lie the app would tell (idle since 2026-12-02). */
        cv_circle(c, cx + D(g, 26), cy + ch / 2, D(g, 4),
                  (!m->played || m->ended) ? C_MUTE : m->paused ? C_MUTE : C_ACC,
                  255);
        txt(c, g, g->tiny, cx + D(g, 40), cy + D(g, 13), 14,
            !m->played ? "READY"
            : m->ended ? "ENDED" : m->paused ? "PAUSED" : "PLAYING",
            !m->played ? C_SUB : m->ended ? C_MUTE
            : m->paused ? C_SUB : C_ACC, 255);
        txt_w(c, g, g->tiny, cx + D(g, 108), cy + D(g, 13), 14,
              cw - D(g, 122), m->played ? t->title : "no track yet",
              C_TXT, 210);
    }
    hairline(c, 0, D(g, TOPBAR), c->w, 16);
}

/* ---- PlayStation symbols -------------------------------------------------
 * The controller has no letter X and no letter O on it. The v160 console run
 * showed a bar reading "X RESUME / T LIBRARY / S SOURCES / O BACK", which is
 * four letters that are not on a DualShock 4 - the owner's words: "letters
 * that aren't even on the controller". Every pad prompt is now a drawn shape:
 * cross, ring, triangle, square; and L1 / R1 / OPTIONS keep their real labels
 * because those are printed on the pad. */
/* The four marks, drawn as strokes instead of stacked bars.
 *
 * History, because this is the third drawing of the same thing: the prompts
 * used to be the letters X O T S - the owner's words, "letters that aren't even
 * on the controller"; v150 replaced them with runs of square dots and stacked
 * bars, which still read as steps at the 13-15 px a prompt uses. This one
 * measures every pixel against the stroke's centre line and blends its own
 * fraction of the colour, so the edges are soft and the ring is round at any
 * size. One weight for all four, one corner radius, the pad's proportions -
 * four marks of a family, because that is what they are. */
static float seg_dist(float px, float py, float ax, float ay, float bx, float by)
{
    float vx = bx - ax, vy = by - ay;
    float wx = px - ax, wy = py - ay;
    float l2 = vx * vx + vy * vy;
    float t = l2 > 0.0f ? (wx * vx + wy * vy) / l2 : 0.0f;
    float dx, dy;

    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    dx = wx - vx * t;
    dy = wy - vy * t;
    return sqrtf(dx * dx + dy * dy);
}

/* pts holds `segs` independent segments: x0 y0 x1 y1, x0 y0 x1 y1, ... */
static void strokes(Canvas *c, int cx, int cy, int sz, uint32_t col, int a,
                    const float *pts, int segs, float thick)
{
    float half = thick * 0.5f;
    int x, y, i;

    for (y = -sz / 2; y <= sz / 2; y++) {
        for (x = -sz / 2; x <= sz / 2; x++) {
            float px = (float)x + 0.5f, py = (float)y + 0.5f;
            float best = 1e9f, cov;

            for (i = 0; i < segs; i++) {
                float d = seg_dist(px, py, pts[i * 4], pts[i * 4 + 1],
                                   pts[i * 4 + 2], pts[i * 4 + 3]);

                if (d < best)
                    best = d;
            }
            cov = half + 0.5f - best;     /* one pixel of soft edge */
            if (cov <= 0.0f)
                continue;
            if (cov > 1.0f)
                cov = 1.0f;
            cv_blend(c, cx + x, cy + y, col, (int)(a * cov + 0.5f));
        }
    }
}

static void padshape(Canvas *c, const Gfx *g, char key, int cx, int cy, int sz,
                     uint32_t col, int a)
{
    float s, t;

    (void)g;
    if (sz < 8)
        sz = 8;
    t = (float)sz / 8.0f;                 /* the stroke weight, all four */
    if (t < 1.7f)
        t = 1.7f;
    s = (float)sz * 0.44f;                /* half the mark, with air round it */

    switch (key) {
    case 'X': {                           /* two diagonals, rounded caps */
        float p[] = {-s, -s, s, s,  s, -s, -s, s};

        strokes(c, cx, cy, sz, col, a, p, 2, t);
        break;
    }
    case 'O': {                           /* ring: distance from the circle */
        float rad = s + t * 0.5f;
        int x, y;

        for (y = -sz / 2; y <= sz / 2; y++) {
            for (x = -sz / 2; x <= sz / 2; x++) {
                float px = (float)x + 0.5f, py = (float)y + 0.5f;
                float cov = t * 0.5f + 0.5f -
                            fabsf(sqrtf(px * px + py * py) - rad);

                if (cov <= 0.0f)
                    continue;
                if (cov > 1.0f)
                    cov = 1.0f;
                cv_blend(c, cx + x, cy + y, col, (int)(a * cov + 0.5f));
            }
        }
        break;
    }
    case 'T': {                           /* triangle, point up, equal sides */
        float h = s * 1.02f, w = s * 1.12f, b = s * 0.66f;
        float p[] = {0, -h, w, b,  w, b, -w, b,  -w, b, 0, -h};

        strokes(c, cx, cy, sz, col, a, p, 3, t);
        break;
    }
    case 'S': {                           /* square, corners rounded by the join */
        float p[] = {-s, -s, s, -s,  s, -s, s, s,  s, s, -s, s,  -s, s, -s, -s};

        strokes(c, cx, cy, sz, col, a, p, 4, t);
        break;
    }
    default:
        break;
    }
}

static void prompt(Canvas *c, const Gfx *g, int x, int y, const char *key,
                   const char *label, int on)
{
    int kw = tw(g, g->tiny, 12, key) + D(g, 20);
    int kh = D(g, 32);

    if (kw < kh) kw = kh;
    cv_rrect(c, x, y, kw, kh, kh / 2, C_SURF2, on ? 255 : 190);
    cv_rrect_line(c, x, y, kw, kh, kh / 2, C_LIP, on ? 30 : 16);
    if (key[0] && !key[1] && strchr("XOTS", key[0]) != NULL)
        padshape(c, g, key[0], x + kw / 2, y + kh / 2, D(g, 15),
                 on ? C_TXT : C_SUB, 255);
    else
        cv_text_c(c, g->tiny, x + kw / 2, y + D(g, 9), D(g, 12), key,
                  on ? C_TXT : C_SUB, 255);
    txt(c, g, g->tiny, x + kw + D(g, 10), y + D(g, 9), 13, label,
        on ? C_TXT : C_MUTE, 220);

    /* The prompt is a button: a mouse can press the one it is pointing at. */
    {
        int b = -1;

        if (!key[1] && strchr("XOTS", key[0]))
            b = key[0] == 'X' ? 0 : key[0] == 'O' ? 1 : key[0] == 'S' ? 2 : 3;
        else if (!strcmp(key, "L1")) b = 4;
        else if (!strcmp(key, "R1")) b = 5;
        else if (!strcmp(key, "L2")) b = 6;
        else if (!strcmp(key, "R2")) b = 7;
        else if (!strcmp(key, "OPT") || !strcmp(key, "OPTIONS")) b = 9;
        else if (!strcmp(key, "L3")) b = 10;
        if (b >= 0)
            hot(HIT_PROMPT, b, 0, x, y - D(g, 6),
                kw + D(g, 10) + tw(g, g->tiny, 13, label), kh + D(g, 12));
    }
}

static void bottom_bar(Canvas *c, const Gfx *g, const char *const *keys,
                       const char *const *labels, int n, const char *right,
                       const char *right2)
{
    int y = c->h - D(g, BOTBAR);
    int i, x;

    hairline(c, 0, y, c->w, 16);
    x = D(g, M);
    for (i = 0; i < n; i++) {
        prompt(c, g, x, y + D(g, 30), keys[i], labels[i], i == 0);
        x += tw(g, g->tiny, 12, keys[i]) + D(g, 20);
        if (x < D(g, M) + 0) x = D(g, M);
        x += tw(g, g->tiny, 13, labels[i]) + D(g, 46);
    }
    /* The note is drawn with 2 px of tracking, which cv_text_w does not count;
     * without it the note grew into the chip on its right. */
    {
        int nw = right ? tw(g, g->tiny, 13, right) +
                 (right[0] && right[1] ? (int)(strlen(right) - 1) * D(g, 2) : 0)
                       : 0;

    if (right2) {
        int rw = tw(g, g->tiny, 13, right2) + D(g, 40);

        txt_t(c, g, g->tiny, c->w - D(g, M) - rw - D(g, 18) - nw,
              y + D(g, 38), 13, right, C_MUTE, 255, 2.0f);
        cv_rrect(c, c->w - D(g, M) - rw, y + D(g, 30), rw, D(g, 32), D(g, 16),
                 C_SURF2, 235);
        txt(c, g, g->tiny, c->w - D(g, M) - rw + D(g, 20), y + D(g, 39), 13,
            right2, C_ACC, 255);
    } else if (right) {
        txt_t(c, g, g->tiny, c->w - D(g, M) - nw,
              y + D(g, 38), 13, right, C_MUTE, 255, 2.0f);
    }
    }
}

/* ---- the rail ----------------------------------------------------------- */

/* The six places, drawn the same way on every screen that has one. It used to
 * exist only on Music and had no handler at all: the owner could see it and
 * could not reach it. The lit row is either the place the screen belongs to or,
 * while it has the pad, the row the pointer and d-pad are on. */
static const char *const RAIL_NAME[6] = {"Home", "Music", "Videos", "Pictures",
                                         "Queue", "Settings"};
static const int RAIL_ICON[6] = {12, 4, 11, 10, 8, 6};

static void app_rail(Canvas *c, const Gfx *g, const Model *m)
{
    int lx = D(g, RAIL);
    int i;

    cv_fill_a(c, 0, D(g, TOPBAR) + 1, lx, c->h - D(g, TOPBAR) - 1, C_SURF, 150);
    hairline(c, lx, D(g, TOPBAR) + 1, 1, 14);
    for (i = 0; i < 6; i++) {
        int ny = D(g, 152) + i * D(g, 62);
        int on = m->rail_focus == i;
        int here = m->rail_focus < 0 && m->place == i;

        if (on) {
            /* the rail has the pad: the full capsule, the same one the old
             * Home rail used, so focus and place cannot be confused */
            cv_rrect(c, D(g, 20), ny - D(g, 8), lx - D(g, 40), D(g, 50), D(g, 12),
                     C_RAISE, 255);
            cv_fill_a(c, D(g, 20), ny + D(g, 2), D(g, 3), D(g, 30), C_ACC, 255);
        } else if (here) {
            /* the place this screen belongs to: a marker, not a focus ring */
            cv_fill_a(c, D(g, 20), ny + D(g, 8), D(g, 3), D(g, 18), C_ACC, 140);
        }
        icon(c, g, RAIL_ICON[i], D(g, 44), ny - D(g, 4), D(g, 20),
             on ? C_ACC : here ? C_ACC : C_MUTE, 255);
        txt(c, g, g->body, D(g, 82), ny - D(g, 1), 19, RAIL_NAME[i],
            on ? C_TXT : here ? C_SUB : C_MUTE, 255);
        hot(HIT_RAIL, i, 0, D(g, 12), ny - D(g, 10), lx - D(g, 24), D(g, 54));
    }
    {
        int y = c->h - D(g, 156);

        hairline(c, D(g, 20), y - D(g, 24), lx - D(g, 40), 16);
        txt_t(c, g, g->tiny, D(g, 44), y, 12, "SOURCES", C_MUTE, 255, 2.6f);
        {
            char n[64];

            if (m->scan_done) {
                int here = 0;

                for (i = 0; i < m->place_n; i++)
                    if (m->places[i].present)
                        here++;
                snprintf(n, sizeof(n), "%d %s", here, here == 1 ? "place" : "places");
            } else {
                snprintf(n, sizeof(n), "scanning...");
            }
            txt(c, g, g->tiny, D(g, 44), y + D(g, 24), 14, n, C_SUB, 255);
            snprintf(n, sizeof(n), "%d tracks", m->total_tracks);
            txt(c, g, g->tiny, D(g, 44), y + D(g, 46), 14, n, C_MUTE, 255);
        }
    }
}

/* The note on the right of a bar on a screen with a rail. */
static const char *rail_note(const Model *m)
{
    return m->rail_focus >= 0 ? "X OPEN  ·  O CLOSE" : "LEFT  PLACES";
}

/* ---- cover art ---------------------------------------------------------- */

static void cover(Canvas *c, const Gfx *g, int x, int y, int w, int h, unsigned seed,
                  uint32_t edge)
{
    static const uint32_t hues[6][2] = {
        {RGB(28, 84, 96), RGB(10, 24, 38)},
        {RGB(64, 40, 96), RGB(16, 18, 40)},
        {RGB(96, 56, 30), RGB(22, 18, 24)},
        {RGB(28, 62, 92), RGB(10, 20, 34)},
        {RGB(30, 88, 70), RGB(10, 26, 28)},
        {RGB(78, 34, 60), RGB(20, 14, 30)},
    };
    const uint32_t *hp = hues[seed % 6];
    int cx = x + w / 2, cy = y + h / 2;

    cv_vgrad(c, x, y, w, h, hp[0], hp[1], 255);
    cv_circle(c, cx + w / 8, cy - h / 6, w * 34 / 100, C_LIP, 16);
    cv_circle(c, cx - w / 5, cy + h / 5, w * 22 / 100, C_BLACK, 40);
    /* a wide arc: reads as a printed sleeve at thumbnail size */
    for (int i = 0; i < 3; i++) {
        int rr = w * (30 + i * 11) / 100;

        cv_ring(c, cx - w / 6, cy + h / 7, rr, D(g, 2.0f), C_LIP, 22 - i * 5);
    }
    cv_rrect_line(c, x, y, w, h, 0, edge, 26);
}

/* ---- rows --------------------------------------------------------------- */

static void eq_bars(Canvas *c, int x, int y, int h, uint32_t col, float t)
{
    int i;

    for (i = 0; i < 3; i++) {
        int bh = h * (40 + (int)(22 * (0.5f + 0.5f * sinf(t * 6.0f + i * 1.7f)))) / 100;

        cv_fill_a(c, x + i * (h / 3 + 2), y + h - bh, h / 6, bh, col, 255);
    }
}

/* The sample rate and bitrate are the open file's, not a guess: "MP3" alone
 * when nothing has opened yet, never a number nobody measured. */
static void fmt_audio(char *out, size_t n, const Model *m)
{
    if (m->hz > 0)
        snprintf(out, n, "MP3 %d.%d kHz", m->hz / 1000, (m->hz % 1000) / 100);
    else
        snprintf(out, n, "MP3");
}

static void list_row(Canvas *c, const Gfx *g, const Model *m, const Track *t,
                     int i, int x, int y, int w, int h, int selected, int playing)
{
    int pad = D(g, 22);
    char num[16];
    char dur[16];
    int tcol = selected ? C_TXT : C_SUB;

    if (selected) {
        cv_rrect(c, x - D(g, 12), y, w + D(g, 24), h, D(g, 12), C_RAISE, 255);
        cv_fill(c, x - D(g, 12), y + D(g, 10), D(g, 3), h - D(g, 20), C_ACC);
    }
    if (playing) {
        eq_bars(c, x + pad, y + h / 2 - D(g, 9), D(g, 18), C_ACC, m->t);
        tcol = C_ACC;
    } else {
        snprintf(num, sizeof(num), "%02d", i + 1);
        txt(c, g, g->body, x + pad, y + (h - D(g, 18)) / 2, 17, num,
            selected ? C_SUB : C_MUTE, 255);
    }
    txt_w(c, g, g->body, x + D(g, 78), y + (h - D(g, 20)) / 2, 20,
          w - D(g, 460), t->title, tcol, 255);
    txt_w(c, g, g->tiny, x + w - D(g, 370), y + (h - D(g, 16)) / 2, 15,
          D(g, 240), t->artist, selected ? C_SUB : C_MUTE, 255);
    snprintf(dur, sizeof(dur), "%d:%02d", t->sec / 60, t->sec % 60);
    cv_text_r(c, g->body, x + w, y + (h - D(g, 18)) / 2, D(g, 17), dur,
              selected ? C_SUB : C_MUTE, 255);
}

/* ---- Now Playing, the hero ---------------------------------------------- */

/* The look is the music: these are the bands the analyser produced from the
 * samples that are about to be heard, never a shape invented for the picture. */
static void look_audio(LookAudio *la, const Model *m, int w, int h)
{
    int i;

    for (i = 0; i < LOOK_BANDS; i++)
        la->band[i] = m->bands[i];
    la->level = m->level;
    la->beat = m->beat;
    la->t = m->t;
    (void)w;
    (void)h;
}

void screen_now_thumb(Canvas *c, const Gfx *g, const Model *m, int x, int y, int w, int h)
{
    LookAudio la;
    uint32_t *buf;
    int bw = w / 3, bh = h / 3;

    if (bw < 8 || bh < 8)
        return;
    look_audio(&la, m, bw, bh);
    buf = look_render(m->look_i, bw, bh, &la);
    if (!buf)
        return;
    look_blit(c, buf, bw, bh, x, y, w, h);
    cv_rrect_line(c, x, y, w, h, D(g, 10), C_LIP, 20);
}

/* Leave the pill on screen, but at `a` of its coverage. The canvas is straight
 * alpha and the cover art has no alpha argument, so scaling the finished pixels
 * is the one way the whole pill - art included - leaves as one object. */
static void now_pill_fade(Canvas *c, int x, int y, int w, int h, int a)
{
    int x0 = x < 0 ? 0 : x, y0 = y < 0 ? 0 : y;
    int x1 = x + w > c->w ? c->w : x + w;
    int y1 = y + h > c->h ? c->h : y + h;
    int i, j;

    for (j = y0; j < y1; j++) {
        uint32_t *p = c->px + (size_t)j * (size_t)c->w;

        for (i = x0; i < x1; i++) {
            uint32_t d = p[i];

            p[i] = (d & 0x00FFFFFFu) |
                   ((uint32_t)(((d >> 24) & 255u) * (uint32_t)a / 255u) << 24);
        }
    }
}

/* The pill on its own, over a transparent canvas: the app hands the look to the
 * renderer to scale, so the console never runs a 1080p software upscale, and
 * composites this on top of it. */
void screen_now_overlay(Canvas *c, const Gfx *g, const Model *m)
{
    const Track *t = &m->tr[m->now];
    /* the decoder's length once the track is open, the row's estimate before */
    int total = m->len_sec > 0 ? m->len_sec : t->sec;
    int elapsed = (int)(m->frac * total + 0.5f);
    int a = 255;

    /* The pill is a guest like the video chrome: awake for 2.6 s after it is
     * answered, gone by 3.3, so nothing sits on the look while it plays. */
    if (m->now_ui > 2.6f) {
        float f = 1.0f - (m->now_ui - 2.6f) / 0.7f;

        if (f < 0.0f) f = 0.0f;
        a = (int)(255.0f * f + 0.5f);
    }
    if (a <= 0)
        return;

    {
        int x = D(g, 160), y = D(g, 872), w = c->w - D(g, 320), h = D(g, 148);
        int cov = D(g, 120);
        char line[64];

        cv_rrect_grad(c, x, y, w, h, D(g, 28), RGB(16, 22, 30), RGB(10, 14, 20), 236);
        cv_rrect_line(c, x, y, w, h, D(g, 28), C_LIP, 26);

        cover(c, g, x + D(g, 22), y + D(g, 22), cov, cov, 1, C_LIP);

        txt_w(c, g, g->disp, x + D(g, 166), y + D(g, 26), 30,
              w - D(g, 500), t->title, C_TXT, 255);
        txt_w(c, g, g->tiny, x + D(g, 166), y + D(g, 74), 15,
              w - D(g, 500), t->artist, C_SUB, 255);

        /* progress */
        {
            int px = x + D(g, 166), pw = w - D(g, 620), py = y + D(g, 108);
            int pw_used = (int)(pw * m->frac);

            cv_rrect(c, px, py, pw, D(g, 4), D(g, 2), C_LIP, 34);
            cv_rrect(c, px, py, pw_used, D(g, 4), D(g, 2), C_ACC, 255);
            cv_circle(c, px + pw_used, py + D(g, 2), D(g, 6), C_TXT, 255);
            snprintf(line, sizeof(line), "%d:%02d", elapsed / 60, elapsed % 60);
            txt(c, g, g->tiny, px, py + D(g, 12), 13, line, C_SUB, 255);
            snprintf(line, sizeof(line), "-%d:%02d",
                     (total - elapsed) / 60, (total - elapsed) % 60);
            cv_text_r(c, g->tiny, px + pw, py + D(g, 12), D(g, 13), line, C_SUB, 255);
        }

        /* look name, top right of the pill */
        {
            int rx = x + w - D(g, 30);

            cv_text_r(c, g->tiny, rx, y + D(g, 28), D(g, 14), "LOOK", C_MUTE, 255);
            cv_text_r(c, g->disp, rx, y + D(g, 46), D(g, 22), m->look, C_ACC, 255);
            cv_text_r(c, g->tiny, rx, y + D(g, 88), D(g, 12), "L1  HIDE", C_MUTE, 255);
            /* the ring, not just the word: every other prompt on every other
             * screen names its key with the shape printed on the pad */
            padshape(c, g, 'O', rx - cv_text_w(g->tiny, D(g, 12), "BACK") - D(g, 14),
                     y + D(g, 114), D(g, 11), C_MUTE, 255);
            cv_text_r(c, g->tiny, rx, y + D(g, 108), D(g, 12), "BACK", C_MUTE, 255);
        }

        if (a < 255)
            now_pill_fade(c, x, y, w, h, a);
    }
}

/* The console uploads the pill as its own transparent texture and lets the
 * renderer put it over the look. A still has one canvas, so it has to do the
 * same compositing in software; drawing the pill straight onto the opaque look
 * would throw its alpha away and hide the fade in every saved frame. */
static void now_overlay_compose(Canvas *c, const Gfx *g, const Model *m)
{
    uint32_t *px = calloc((size_t)c->w * (size_t)c->h, sizeof(*px));
    Canvas ov;
    int x, y;

    if (!px) {
        screen_now_overlay(c, g, m);
        return;
    }
    cv_init(&ov, px, c->w, c->h);
    cv_clear(&ov, 0);
    screen_now_overlay(&ov, g, m);
    for (y = 0; y < c->h; y++) {
        uint32_t *row = ov.px + (size_t)y * (size_t)ov.w;

        for (x = 0; x < c->w; x++) {
            uint32_t s = row[x];
            int sa = (int)(s >> 24);

            if (sa)
                cv_blend(c, x, y, s | 0xFF000000u, sa);
        }
    }
    free(px);
}

/* The whole frame in software, for the host renderer and the thumbnail: the
 * look at a third of the canvas, scaled up, then the pill. */
void screen_now(Canvas *c, const Gfx *g, const Model *m, int osd)
{
    LookAudio la;
    uint32_t *buf;
    int bw = c->w / 3, bh = c->h / 3;

    look_audio(&la, m, bw, bh);
    buf = look_render(m->look_i, bw, bh, &la);
    if (buf)
        look_blit(c, buf, bw, bh, 0, 0, c->w, c->h);
    if (osd)
        now_overlay_compose(c, g, m);
}

/* ---- Home --------------------------------------------------------------- */

void screen_home(Canvas *c, const Gfx *g, const Model *m)
{
    const Track *t = &m->tr[m->now];
    int cx = D(g, RAIL) + D(g, 36);
    int usable = c->w - cx - D(g, M);
    int hx = cx, hy = D(g, 132), hw = usable * 64 / 100, hh = D(g, 552);
    int rx = hx + hw + D(g, 32), rw = usable - hw - D(g, 32);
    int i;

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    /* --- the one thing this screen is for: resume what you were playing --- */
    card(c, g, hx, hy, hw, hh, RAD);

    {
        int cs = D(g, 372), cx = hx + D(g, 36), cy = hy + D(g, 86);

        cover(c, g, cx, cy, cs, cs, 1, C_LIP);
    }

    {
        int tx = hx + D(g, 456);
        int maxw = hw - D(g, 456) - D(g, 32);
        char meta[160];
        int elapsed = (int)(m->frac * t->sec);

        /* Nothing has been chosen yet: the card invites instead of claiming a
         * track is in progress. (Owner, 2026-12-02: the player sits idle until
         * a file is picked - so the first screen has to look like an
         * invitation, not a paused track 1.) */
        /* A card that says CONTINUE has to be offering something real: either
         * a track that is on, or the one [last] restored from the config. */
        txt_t(c, g, g->tiny, tx, hy + D(g, 64), 13,
              (m->played || m->resume) ? "CONTINUE" : "START HERE",
              C_ACC, 255, 3.4f);
        txt_w(c, g, g->disp, tx, hy + D(g, 92), 42, maxw,
              (m->played || m->resume) ? t->title : "Pick a track",
              C_TXT, 255);
        txt_w(c, g, g->body, tx, hy + D(g, 152), 22, maxw,
              m->played ? t->artist
                        : m->resume ? "Carry on where you stopped"
                                    : "Nothing plays until you ask for it",
              C_SUB, 255);
        {
            char fmt[32];

            fmt_audio(fmt, sizeof(fmt), m);
            if (m->played)
                snprintf(meta, sizeof(meta), "%s  ·  %s  ·  TRACK %d OF %d",
                         t->album, fmt, m->now + 1, m->n);
            else if (m->resume)
                snprintf(meta, sizeof(meta), "RESUME AT %d:%02d  ·  TRACK %d OF %d",
                         (int)m->resume_pos / 60, (int)m->resume_pos % 60,
                         m->now + 1, m->n);
            else
                snprintf(meta, sizeof(meta), "%d TRACKS READY  ·  X OPENS MUSIC",
                         m->n);
        }
        txt_w(c, g, g->tiny, tx, hy + D(g, 190), 15, maxw, meta, C_MUTE, 255);

        {
            int py = hy + D(g, 290), pw = maxw - D(g, 40);
            int used = (int)(pw * m->frac);
            char a[16], b[16];

            cv_rrect(c, tx, py, pw, D(g, 5), D(g, 3), C_LIP, 36);
            cv_rrect(c, tx, py, used, D(g, 5), D(g, 3), C_ACC, 255);
            cv_circle(c, tx + used, py + D(g, 2), D(g, 7), C_TXT, 255);
            if (m->played) {
                snprintf(a, sizeof(a), "%d:%02d", elapsed / 60, elapsed % 60);
                snprintf(b, sizeof(b), "%d:%02d", t->sec / 60, t->sec % 60);
                txt(c, g, g->tiny, tx, py + D(g, 16), 14, a, C_SUB, 255);
                cv_text_r(c, g->tiny, tx + pw, py + D(g, 16), D(g, 14), b, C_SUB, 255);
            }
        }

        /* transport, sized so the play button is the biggest thing on the row */
        {
            int by = hy + D(g, 368);
            int px = tx + D(g, 30);

            cv_circle(c, px - D(g, 74), by + D(g, 26), D(g, 22), C_SURF2, 255);
            cv_circle(c, px - D(g, 74), by + D(g, 26), D(g, 22), C_LIP, 20);
            icon(c, g, 2, px - D(g, 84), by + D(g, 16), D(g, 20), C_SUB, 255);

            cv_circle(c, px + D(g, 26), by + D(g, 26), D(g, 32), C_ACC, 255);
            if (m->paused || !m->played)   /* nothing playing: it offers play */
                icon(c, g, 0, px + D(g, 16), by + D(g, 12), D(g, 28), RGB(6, 20, 16), 255);
            else
                icon(c, g, 1, px + D(g, 16), by + D(g, 12), D(g, 28), RGB(6, 20, 16), 255);

            cv_circle(c, px + D(g, 128), by + D(g, 26), D(g, 22), C_SURF2, 255);
            cv_circle(c, px + D(g, 128), by + D(g, 26), D(g, 22), C_LIP, 20);
            icon(c, g, 3, px + D(g, 120), by + D(g, 16), D(g, 20), C_SUB, 255);

            txt(c, g, g->tiny, px + D(g, 172), by + D(g, 20), 14,
                !m->played ? (m->resume ? "RESUME" : "PLAY")
                           : (m->paused ? "RESUME" : "PAUSE"),
                C_MUTE, 255);
        }
    }

    /* --- library at a glance --------------------------------------------- */
    card(c, g, rx, hy, rw, D(g, 210), RAD);
    {
        char big[32];

        txt_t(c, g, g->tiny, rx + D(g, 28), hy + D(g, 26), 13, "LIBRARY", C_MUTE, 255, 3.0f);
        num(m->total_tracks, big);
        txt(c, g, g->disp, rx + D(g, 26), hy + D(g, 54), 44, big, C_TXT, 255);
        txt(c, g, g->body, rx + D(g, 32) + tw(g, g->disp, 44, big), hy + D(g, 74), 16,
            "tracks", C_SUB, 255);
        {
            char sub[96];

            snprintf(sub, sizeof(sub), "%d albums  ·  %d folders  ·  %d places",
                     m->total_albums, m->total_folders, m->place_n);
            txt(c, g, g->tiny, rx + D(g, 28), hy + D(g, 130), 15, sub, C_SUB, 255);
        }
        /* a source bar: one segment per place that has music */
        {
            int bx = rx + D(g, 28), by = hy + D(g, 164), bw = rw - D(g, 56);
            int used = 0;

            cv_rrect(c, bx, by, bw, D(g, 6), D(g, 3), C_LIP, 24);
            for (i = 0; i < m->place_n && i < 3; i++) {
                int seg = 0;

                if (m->places[i].present)
                    seg = (int)((float)bw * m->places[i].tracks / (m->total_tracks + 1));
                if (seg > 0 && used + seg <= bw) {
                    cv_fill_a(c, bx + used, by, seg, D(g, 6), i ? C_SUB : C_ACC, 255);
                    used += seg + D(g, 4);
                }
            }
        }
    }

    /* --- up next ---------------------------------------------------------- */
    {
        int uy = hy + D(g, 236), uh = hh - D(g, 236);
        int row = D(g, 58);

        card(c, g, rx, uy, rw, uh, RAD);
        txt_t(c, g, g->tiny, rx + D(g, 28), uy + D(g, 22), 13, "UP NEXT", C_MUTE, 255, 3.0f);
        {
            char q[48];

            snprintf(q, sizeof(q), "%d IN QUEUE", m->queue_n);
            cv_text_r(c, g->tiny, rx + rw - D(g, 28), uy + D(g, 22), D(g, 13), q,
                      C_ACC, 255);
        }
        hairline(c, rx + D(g, 24), uy + D(g, 54), rw - D(g, 48), 18);
        for (i = 0; i < 4 && m->ord && m->ord_n > 0 &&
                    m->ord_pos + 1 + i < m->ord_n; i++) {
            int k = m->ord[m->ord_pos + 1 + i];
            const Track *u;
            int ry = uy + D(g, 66) + i * row;
            char dur[16];

            if (k < 0 || k >= m->n)
                continue;
            u = &m->tr[k];

            txt(c, g, g->tiny, rx + D(g, 28), ry + D(g, 20), 14, "—", C_MUTE, 255);
            txt_w(c, g, g->body, rx + D(g, 54), ry + D(g, 12), 19,
                  rw - D(g, 170), u->title, C_TXT, 225);
            txt_w(c, g, g->tiny, rx + D(g, 54), ry + D(g, 38), 14,
                  rw - D(g, 170), u->artist, C_MUTE, 255);
            snprintf(dur, sizeof(dur), "%d:%02d", u->sec / 60, u->sec % 60);
            cv_text_r(c, g->tiny, rx + rw - D(g, 28), ry + D(g, 22), D(g, 13), dur,
                      C_MUTE, 255);
        }
    }

    /* --- the rest of the player: one card each, so a feature has a door --- */
    {
        static const char *const nm[] = {"Music", "Videos", "Pictures"};
        static const char *const sub[] = {"Songs, albums and looks", "MP4 and MOV",
                                          "JPEG, PNG and BMP"};
        static const int ic[] = {4, 11, 10};
        const uint32_t col[] = {C_ACC, C_ACC2, C_ACC3};
        int lay = layout_get();
        int gap = D(g, 24);
        int cw2 = (usable - gap * 2) / 3;
        int cy2 = hy + hh + D(g, 32);
        int ch2 = c->h - D(g, BOTBAR) - D(g, 24) - cy2;

        /* The layout setting is not a label. Classic is three upright cards,
         * Compact is the same row with shorter cards, and Wide turns each door
         * into a full-width band with its words on one line - three different
         * shapes that all stay readable at 960. */
        if (lay == 2)
            ch2 = ch2 * 2 / 3;

        for (i = 0; i < 3; i++) {
            int bx = lay == 1 ? hx : hx + i * (cw2 + gap);
            int by = lay == 1 ? cy2 + i * ((ch2 - gap * 2) / 3 + gap) : cy2;
            int bw = lay == 1 ? usable : cw2;
            int bh = lay == 1 ? (ch2 - gap * 2) / 3 : ch2;
            int n = i == 0 ? m->total_tracks : i == 1 ? m->vid_n : m->pic_n;
            const char *unit = i == 0 ? (n == 1 ? "track" : "tracks")
                             : i == 1 ? (n == 1 ? "video" : "videos")
                             : (n == 1 ? "picture" : "pictures");
            char b[32];

            card(c, g, bx, by, bw, bh, RAD);
            hot(HIT_HOME_CARD, i, 0, bx, by, bw, bh);
            /* the card under the focus carries the accent line, so the three
             * doors read as one choice rather than three pictures */
            if (i == m->home_card)
                cv_rrect_line(c, bx, by, bw, bh, RAD, C_ACC, 210);
            num(n, b);

            if (lay == 1) {
                /* one line per band: icon, name, subtitle, count */
                icon(c, g, ic[i], bx + D(g, 30), by + bh / 2 - D(g, 13), D(g, 26),
                     col[i], 255);
                txt(c, g, g->disp, bx + D(g, 90), by + bh / 2 - D(g, 16), 24,
                    nm[i], C_TXT, 255);
                txt(c, g, g->tiny, bx + D(g, 300), by + bh / 2 - D(g, 8), 14,
                    sub[i], C_MUTE, 255);
                {
                    char line[48];

                    snprintf(line, sizeof(line), "%s %s", b, unit);
                    cv_text_r(c, g->tiny, bx + bw - D(g, 30), by + bh / 2 - D(g, 8),
                              D(g, 14), line, C_SUB, 255);
                }
                cv_fill(c, bx + bw - D(g, 200), by + bh - D(g, 16), D(g, 44),
                        D(g, 2), col[i]);
            } else if (lay == 2) {
                /* Compact: the shortest card that still says what it opens and
                 * how much is in there. Nothing is placed below its own edge. */
                icon(c, g, ic[i], bx + D(g, 28), by + D(g, 26), D(g, 24), col[i], 255);
                txt(c, g, g->disp, bx + D(g, 74), by + D(g, 26), 23, nm[i],
                    C_TXT, 255);
                txt(c, g, g->tiny, bx + D(g, 74), by + D(g, 62), 14, sub[i],
                    C_MUTE, 255);
                txt(c, g, g->tiny, bx + D(g, 28), by + bh - D(g, 34), 15, b,
                    C_SUB, 255);
                txt(c, g, g->tiny, bx + D(g, 28) + tw(g, g->tiny, 15, b) + D(g, 6),
                    by + bh - D(g, 34), 15, unit, C_MUTE, 255);
                cv_fill(c, bx + D(g, 28), by + bh - D(g, 14), D(g, 44), D(g, 2),
                        col[i]);
            } else {
                icon(c, g, ic[i], bx + D(g, 30), by + D(g, 30), D(g, 26), col[i], 255);
                txt(c, g, g->disp, bx + D(g, 30), by + D(g, 74), 26, nm[i],
                    C_TXT, 255);
                txt(c, g, g->tiny, bx + D(g, 30), by + D(g, 116), 14, sub[i],
                    C_MUTE, 255);
                txt(c, g, g->tiny, bx + D(g, 30), by + D(g, 158), 15, b, C_SUB, 255);
                txt(c, g, g->tiny, bx + D(g, 30) + tw(g, g->tiny, 15, b) + D(g, 6),
                    by + D(g, 158), 15, unit, C_MUTE, 255);
                cv_fill(c, bx + D(g, 30), by + D(g, 190), D(g, 44), D(g, 2), col[i]);
            }
        }
    }

    {
        /* No BACK on Home: this is where backing out ends, and Circle here has
         * nothing to do. A prompt for a key that does nothing is the defect
         * this round exists to remove. */
        static const char *const k[] = {"X", "T", "S", "OPT", "L1", "R1"};
        static const char *const l[] = {"OPEN", "LIBRARY", "SOURCES", "UP NEXT",
                                        "HELP", "SETTINGS"};

        bottom_bar(c, g, k, l, 6,
                   m->rail_focus >= 0 ? "X OPEN  ·  O CLOSE"
                                      : "LEFT/RIGHT  CARDS", m->look);
    }
}

/* ---- Library ------------------------------------------------------------ */

void screen_library(Canvas *c, const Gfx *g, const Model *m)
{
    int i;
    int lx = D(g, RAIL), cx = lx + D(g, 36);
    int cw = c->w - cx - D(g, M) - D(g, 428);
    int px = c->w - D(g, M) - D(g, 404);

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    /* heading + tabs */
    txt(c, g, g->disp, cx, D(g, 126), 34, "Music", C_TXT, 255);
    {
        char n[48];

        snprintf(n, sizeof(n), "%d %s  ·  %d %s",
                 m->total_tracks, m->total_tracks == 1 ? "track" : "tracks",
                 m->total_albums, m->total_albums == 1 ? "album" : "albums");
        txt(c, g, g->tiny, cx, D(g, 176), 15, n, C_MUTE, 255);
    }

    /* No tab strip and no search field here any more. Both were drawn and
     * neither did anything - a control that looks pressable and is not is
     * worse than no control at all. What is left is the one true thing about
     * this list: the order it is in. */
    txt_t(c, g, g->tiny, cx, D(g, 218), 12,
          "SORTED BY ARTIST, THEN ALBUM, THEN TRACK", C_MUTE, 255, 2.2f);

    /* list header */
    {
        int hy = D(g, 286);

        txt_t(c, g, g->tiny, cx + D(g, 78), hy, 11, "TITLE", C_MUTE, 255, 2.2f);
        txt_t(c, g, g->tiny, cx + cw - D(g, 370), hy, 11, "ARTIST", C_MUTE, 255, 2.2f);
        cv_text_r(c, g->tiny, cx + cw, hy, D(g, 11), "TIME", C_MUTE, 255);
        hairline(c, cx - D(g, 12), hy + D(g, 24), cw + D(g, 24), 14);
    }

    {
        int row = D(g, 62), count = 9;
        int y0 = D(g, 322);

        cv_clip(c, cx - D(g, 16), y0 - D(g, 4), cw + D(g, 32), count * row);
        for (i = 0; i < count && m->top + i < m->n; i++) {
            int k = m->top + i;

            list_row(c, g, m, &m->tr[k], k, cx, y0 + i * row, cw, row,
                     k == m->sel, k == m->now);
            hot(HIT_ROW, k, SCR_LIBRARY, cx, y0 + i * row, cw, row);
        }
        cv_clip_all(c);
    }

    /* now playing panel */
    {
        int y = D(g, 126), h = D(g, 470);

        card(c, g, px, y, D(g, 404), h, RAD);
        screen_now_thumb(c, g, m, px + D(g, 20), y + D(g, 20), D(g, 364), D(g, 210));
        {
            const Track *t = &m->tr[m->now];
            char meta[96];

            txt_w(c, g, g->body, px + D(g, 24), y + D(g, 250), 22, D(g, 356),
                  m->played ? t->title : "Nothing playing", C_TXT, 255);
            txt_w(c, g, g->tiny, px + D(g, 24), y + D(g, 282), 15, D(g, 356),
                  m->played ? t->artist : "Pick a row and press X", C_SUB, 255);
            {
                int py = y + D(g, 320), pw = D(g, 356);
                int used = (int)(pw * m->frac);

                cv_rrect(c, px + D(g, 24), py, pw, D(g, 4), D(g, 2), C_LIP, 30);
                cv_rrect(c, px + D(g, 24), py, used, D(g, 4), D(g, 2), C_ACC, 255);
            }
            int total = m->len_sec > 0 ? m->len_sec : t->sec;
            int elapsed = (int)(m->frac * total + 0.5f);

            if (!m->played)
                snprintf(meta, sizeof(meta),
                         "NOTHING PLAYING  ·  X PLAY  ·  T FULL SCREEN");
            else
                snprintf(meta, sizeof(meta), "%d:%02d  ·  %d IN QUEUE  ·  %s",
                         elapsed / 60, elapsed % 60, m->queue_n, m->look);
            txt(c, g, g->tiny, px + D(g, 24), y + D(g, 336), 13, meta, C_MUTE, 255);
        }
    }

    card(c, g, px, D(g, 620), D(g, 404), D(g, 190), RAD);
    {
        static const char *const lab[] = {"FORMAT", "SAMPLE RATE", "BITRATE", "VOLUME"};
        char v[4][48];
        int i2;

        snprintf(v[0], sizeof(v[0]), "MP3");
        if (m->hz > 0)
            snprintf(v[1], sizeof(v[1]), "%d Hz %s", m->hz,
                     m->ch == 1 ? "mono" : "stereo");
        else
            snprintf(v[1], sizeof(v[1]), "-- Hz");
        if (m->kbps > 0)
            snprintf(v[2], sizeof(v[2]), "%d kbps", m->kbps);
        else
            snprintf(v[2], sizeof(v[2]), "-- kbps");
        snprintf(v[3], sizeof(v[3]), "%d dB", (int)(-30 + m->vol * 30));
        for (i2 = 0; i2 < 4; i2++) {
            int ry = D(g, 644) + i2 * D(g, 40);

            txt_t(c, g, g->tiny, px + D(g, 24), ry, 11, lab[i2], C_MUTE, 255, 2.0f);
            cv_text_r(c, g->body, px + D(g, 380), ry - D(g, 4), D(g, 16), v[i2],
                      C_SUB, 255);
        }
    }

    {
        static const char *const k[] = {"X", "T", "S", "L1", "OPT", "L2", "R2", "O"};
        static const char *const l[] = {"PLAY", "NOW", "RESCAN", "SEARCH", "QUEUE",
                                        "PAGE", "PAGE", "BACK"};

        bottom_bar(c, g, k, l, 8, rail_note(m), m->look);
    }
}

/* ---- Search ------------------------------------------------------------- */

/* The board is the player's own keyboard: 6 x 5, A-Z and then SPACE, DEL,
 * CLEAR and GO. No system keyboard is involved, so it works the same on the
 * desk and on the console. */
static const char *key_label(int k, char *buf, size_t n)
{
    static const char *const tail[] = {"SPACE", "DEL", "CLEAR", "GO"};

    if (k < 26) {
        snprintf(buf, n, "%c", 'A' + k);
        return buf;
    }
    return tail[k - 26];
}

void screen_search(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, M), y = D(g, 132);
    int full = c->w - D(g, M) * 2;
    int qy = y + D(g, 106), qh = D(g, 84);
    int ry = qy + qh + D(g, 26);
    int rh = c->h - D(g, 118) - ry;
    int kw2 = D(g, 648), lw = full - kw2 - D(g, 36);
    int kx = x + lw + D(g, 36);
    int cw = (kw2 - 5 * D(g, 8)) / 6, chh = (rh - 4 * D(g, 8)) / 5;
    int i;
    char n[96], key[12];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Search", C_TXT, 255);
    snprintf(n, sizeof(n), "%s",
             m->srch_res ? "The rows have the pad. X plays, R1 goes back to the keys."
                         : "Spell a song, an artist or an album. X types a letter.");
    txt(c, g, g->tiny, x, y + D(g, 50), 15, n, C_MUTE, 255);

    /* the field, with a caret after the last letter */
    card(c, g, x, qy, full, qh, RAD);
    txt_t(c, g, g->tiny, x + D(g, 26), qy + D(g, 14), 11, "LOOKING FOR",
          C_ACC, 255, 2.2f);
    if (m->query && m->query[0]) {
        int qw = tw(g, g->disp, 26, m->query);

        txt(c, g, g->disp, x + D(g, 26), qy + D(g, 34), 26, m->query, C_TXT, 255);
        cv_fill(c, x + D(g, 30) + qw, qy + D(g, 32), D(g, 2), D(g, 32), C_ACC);
    } else {
        txt(c, g, g->body, x + D(g, 26), qy + D(g, 36), 20,
            "Type with the board on the right", C_MUTE, 255);
    }
    snprintf(n, sizeof(n), "%d %s", m->res_n, m->res_n == 1 ? "row" : "rows");
    cv_text_r(c, g->tiny, x + full - D(g, 26), qy + D(g, 34), D(g, 14), n,
              m->res_n ? C_ACC : C_MUTE, 255);

    /* the rows that matched */
    card(c, g, x, ry, lw, rh, RAD);
    txt_t(c, g, g->tiny, x + D(g, 26), ry + D(g, 20), 12, "RESULTS", C_ACC, 255, 2.6f);
    for (i = 0; i < 7 && m->res_top + i < m->res_n; i++) {
        int k = m->res_top + i;
        int ry2 = ry + D(g, 52) + i * D(g, 68);
        const Track *t = &m->res[k];
        int on = m->srch_res && k == m->res_sel;

        if (on) {
            cv_rrect(c, x + D(g, 12), ry2, lw - D(g, 24), D(g, 60), D(g, 10),
                     C_RAISE, 255);
            cv_fill(c, x + D(g, 12), ry2 + D(g, 12), D(g, 3), D(g, 36), C_ACC);
        }
        txt_w(c, g, g->body, x + D(g, 32), ry2 + D(g, 7), 19, lw - D(g, 300),
              t->title ? t->title : "", on ? C_TXT : C_SUB, 255);
        txt_w(c, g, g->tiny, x + D(g, 32), ry2 + D(g, 32), 14, lw - D(g, 300),
              t->artist ? t->artist : "", C_MUTE, 255);
        snprintf(n, sizeof(n), "%d:%02d", t->sec / 60, t->sec % 60);
        cv_text_r(c, g->tiny, x + lw - D(g, 26), ry2 + D(g, 18), D(g, 14), n,
                  C_MUTE, 255);
    }
    if (m->res_n == 0) {
        txt(c, g, g->body, x + D(g, 32), ry + D(g, 70), 20,
            m->query && m->query[0] ? "Nothing in the library matches that."
                                    : "Nothing typed yet.",
            m->query && m->query[0] ? C_SUB : C_MUTE, 255);
        txt(c, g, g->tiny, x + D(g, 32), ry + D(g, 108), 15,
            "DEL removes a letter. CLEAR starts again.", C_MUTE, 255);
    }

    /* the board */
    for (i = 0; i < 30; i++) {
        int r = i / 6, col = i % 6;
        int bx = kx + col * (cw + D(g, 8)), by = ry + r * (chh + D(g, 8));
        int on = !m->srch_res && r == m->kb_r && col == m->kb_c;
        int act = i >= 26;
        int px = act ? 15 : 26;

        cv_rrect(c, bx, by, cw, chh, D(g, 12), on ? C_ACC : C_SURF2, 255);
        if (!on && act)
            cv_rrect_line(c, bx, by, cw, chh, D(g, 12), C_LIP, 26);
        cv_text_c(c, act ? g->tiny : g->disp, bx + cw / 2,
                  by + chh / 2 - D(g, px) / 2, D(g, px),
                  key_label(i, key, sizeof(key)), on ? C_BLACK : C_TXT, 255);
    }

    {
        static const char *const k[] = {"X", "R1", "T", "O"};
        const char *l[4];

        l[0] = m->srch_res ? "PLAY" : "TYPE";
        l[1] = m->srch_res ? "KEYS" : "ROWS";
        l[2] = "BACKSPACE";
        l[3] = "BACK";
        bottom_bar(c, g, k, l, 4, m->query && m->query[0] ? "TYPED" : NULL,
                   m->query && m->query[0] ? m->query : NULL);
    }
}

/* ---- Queue -------------------------------------------------------------- */

void screen_queue(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, RAIL) + D(g, 36);
    int w = c->w - x - D(g, M) - D(g, 400);
    int y = D(g, 132);
    int i;
    char n[96];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Up next", C_TXT, 255);
    snprintf(n, sizeof(n), "%d %s after this one  ·  repeat %s  ·  shuffle %s",
             m->queue_n, m->queue_n == 1 ? "track" : "tracks",
             m->repeat == 0 ? "off" : m->repeat == 2 ? "one" : "all",
             m->shuffle ? "on" : "off");
    txt(c, g, g->tiny, x, y + D(g, 50), 15, n, C_MUTE, 255);

    {
        int row = D(g, 64), y0 = y + D(g, 96);

        /* What is *coming*, in the order it will actually play: the play order
         * from the track after this one to its end. With shuffle on this is the
         * shuffled order, not a second copy of the library in disk order. */
        const int *ord = m->ord;
        int have = ord && m->ord_n > 0;

        card(c, g, x, y0, w, row * 9 + D(g, 20), RAD);
        for (i = 0; i < 9 && have && m->ord_pos + 1 + i < m->ord_n; i++) {
            int k = ord[m->ord_pos + 1 + i];

            if (k < 0 || k >= m->n)
                continue;
            list_row(c, g, m, &m->tr[k], m->ord_pos + 1 + i, x + D(g, 24),
                     y0 + D(g, 10) + i * row, w - D(g, 48), row, 0, 0);
            hot(HIT_ROW, k, SCR_QUEUE, x + D(g, 12),
                y0 + D(g, 4) + i * row, w - D(g, 24), row);
        }
        if (!have || m->ord_pos + 1 >= m->ord_n)
            txt(c, g, g->body, x + D(g, 28), y0 + D(g, 32), 19,
                m->repeat == 1 ? "Nothing after this one yet."
                               : "Nothing after this track.", C_MUTE, 255);
    }

    /* the right column explains what is coming, not a second copy of the list */
    {
        int px = c->w - D(g, M) - D(g, 372), py = y;

        card(c, g, px, py, D(g, 372), D(g, 300), RAD);
        txt_t(c, g, g->tiny, px + D(g, 24), py + D(g, 24), 12, "PLAYING NOW",
              C_ACC, 255, 2.6f);
        screen_now_thumb(c, g, m, px + D(g, 24), py + D(g, 52), D(g, 324), D(g, 180));
        {
            const Track *t = &m->tr[m->now];

            txt_w(c, g, g->body, px + D(g, 24), py + D(g, 246), 18, D(g, 300),
                  t->title, C_TXT, 255);
        }

        card(c, g, px, py + D(g, 324), D(g, 372), D(g, 150), RAD);
        txt_t(c, g, g->tiny, px + D(g, 24), py + D(g, 348), 12, "TIME LEFT",
              C_MUTE, 255, 2.4f);
        {
            int total = 0, k;
            const int *ord = m->ord;

            if (ord && m->ord_n > 0) {
                for (k = m->ord_pos; k < m->ord_n; k++)
                    if (ord[k] >= 0 && ord[k] < m->n)
                        total += m->tr[ord[k]].sec;
            } else {
                for (k = m->now; k < m->n; k++)
                    total += m->tr[k].sec;
            }
            snprintf(n, sizeof(n), "%d min", total / 60);
            txt(c, g, g->disp, px + D(g, 24), py + D(g, 374), 34, n, C_TXT, 255);
            txt(c, g, g->tiny, px + D(g, 24), py + D(g, 424), 13,
                "to the end of the queue", C_MUTE, 255);
        }
    }

    {
        /* The two prompts that used to be painted text and nothing else. They
         * now change the order this list is drawn from, and the state chip on
         * the right is the same number the player is using. */
        static const char *const k[] = {"S", "T", "O"};
        static const char *const l[] = {"SHUFFLE", "REPEAT", "BACK"};

        bottom_bar(c, g, k, l, 3,
                   m->rail_focus >= 0 ? "X OPEN  ·  O CLOSE" : "LEFT  PLACES",
                   m->repeat == 0 ? "REPEAT  OFF"
                   : m->repeat == 2 ? "REPEAT  ONE" : "REPEAT  ALL");
    }
}

/* ---- Sources ------------------------------------------------------------ */

void screen_sources(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, RAIL) + D(g, 36);
    int w = c->w - x - D(g, M);
    int y = D(g, 132);
    int i;
    char n[96], nb[24];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Sources", C_TXT, 255);
    txt(c, g, g->tiny, x, y + D(g, 50), 15,
        "Every place the player looked, and what it found there.", C_MUTE, 255);

    {
        int ty = y + D(g, 96);
        int row = D(g, 64);

        card(c, g, x, ty, w, row * (m->place_n + 1) + D(g, 20), RAD);
        hairline(c, x + D(g, 24), ty + D(g, 52), w - D(g, 48), 16);
        txt_t(c, g, g->tiny, x + D(g, 28), ty + D(g, 24), 11, "PLACE", C_MUTE, 255, 2.2f);
        txt_t(c, g, g->tiny, x + D(g, 640), ty + D(g, 24), 11, "STATUS", C_MUTE, 255, 2.2f);
        cv_text_r(c, g->tiny, x + w - D(g, 220), ty + D(g, 24), D(g, 11), "TRACKS",
                  C_MUTE, 255);
        cv_text_r(c, g->tiny, x + w - D(g, 28), ty + D(g, 24), D(g, 11), "FOLDERS",
                  C_MUTE, 255);

        for (i = 0; i < m->place_n; i++) {
            int ry = ty + D(g, 64) + i * row;
            const Place *p = &m->places[i];
            char t[24], f[24];

            if (i % 2 == 0)
                cv_fill_a(c, x + D(g, 12), ry - D(g, 8), w - D(g, 24), row, C_LIP, 6);
            txt(c, g, g->body, x + D(g, 28), ry + D(g, 8), 19, p->place,
                p->present ? C_TXT : C_MUTE, 255);
            cv_circle(c, x + D(g, 652), ry + D(g, 22), D(g, 4),
                      p->present ? C_ACC : C_MUTE, 255);
            txt(c, g, g->tiny, x + D(g, 668), ry + D(g, 12), 14,
                p->present ? (p->tracks ? "scanned" : "empty") : "not present",
                p->present ? C_SUB : C_MUTE, 255);
            if (p->present && p->tracks) {
                num(p->tracks, t);
                snprintf(f, sizeof(f), "%d", p->folders);
                cv_text_r(c, g->disp, x + w - D(g, 220), ry + D(g, 2), D(g, 20), t,
                          C_TXT, 255);
                cv_text_r(c, g->body, x + w - D(g, 28), ry + D(g, 8), D(g, 17), f,
                          C_SUB, 255);
            } else {
                cv_text_r(c, g->body, x + w - D(g, 220), ry + D(g, 8), D(g, 15), "—",
                          C_MUTE, 255);
                cv_text_r(c, g->body, x + w - D(g, 28), ry + D(g, 8), D(g, 15), "—",
                          C_MUTE, 255);
            }
        }
    }

    {
        int fy = y + D(g, 96) + D(g, 64) * (m->place_n + 1) + D(g, 44);

        if (m->scan_ms > 0)
            snprintf(n, sizeof(n), "%s tracks  ·  %d folders  ·  scan %.1f s",
                     num(m->total_tracks, nb), m->total_folders,
                     (double)m->scan_ms / 1000.0);
        else
            snprintf(n, sizeof(n), "%s tracks  ·  %d folders  ·  not scanned yet",
                     num(m->total_tracks, nb), m->total_folders);
        txt(c, g, g->tiny, x, fy, 15, n, C_SUB, 255);
        txt(c, g, g->tiny, x, fy + D(g, 28), 14,
            "If a drive is missing here, the player cannot see it either.", C_MUTE, 255);
    }

    {
        static const char *const k[] = {"T", "O"};
        static const char *const l[] = {"RESCAN", "BACK"};

        bottom_bar(c, g, k, l, 2, rail_note(m), NULL);
    }
}

/* ---- Settings ----------------------------------------------------------- */

static void setting_row(Canvas *c, const Gfx *g, int x, int y, int w,
                        const char *label, const char *value, int on, int last,
                        int focus)
{
    if (focus) {
        /* The row the pad is on: the same capsule the rail uses, so "where am
         * I" never needs a second language. */
        cv_rrect(c, x - D(g, 12), y - D(g, 2), w + D(g, 24), D(g, 52), D(g, 10),
                 C_RAISE, 255);
        cv_fill_a(c, x - D(g, 12), y + D(g, 8), D(g, 3), D(g, 28), C_ACC, 255);
    }
    if (!last)
        hairline(c, x, y + D(g, 56), w, 12);
    txt(c, g, g->body, x, y + D(g, 16), 19, label, on ? C_TXT : C_SUB, 255);
    cv_text_r(c, g->body, x + w, y + D(g, 18), D(g, 17), value,
              on ? C_SUB : C_MUTE, 255);
}

/* Every row here is state the player actually has, read out of the model, and
 * the one row the pad changes - volume - is changed with the same up/down the
 * Now screen uses and is written to config.ini when the app closes.
 *
 * The previous version of this screen listed a dozen settings that did not
 * exist (crossfade, ReplayGain, a theme picker, a safe-area control) under a
 * line claiming they were all saved to config.ini. That is the defect this
 * project keeps having to unwind: a label with nothing behind it. */
void screen_settings(Canvas *c, const Gfx *g, const Model *m)
{
    int y = D(g, 132);
    int lx = D(g, RAIL) + D(g, 36);
    int colw = (c->w - lx - D(g, M) - D(g, 40)) / 2;
    int rx = lx + colw + D(g, 40);
    char v[64];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    txt(c, g, g->disp, lx, y, 34, "Settings", C_TXT, 255);
    /* One line at 960 as well as 1920: the status of the install count lives in
     * the DISPLAY card, where every other piece of real state lives, instead of
     * floating under a caption that wraps at the smaller canvas. */
    txt(c, g, g->tiny, lx, y + D(g, 50), 15,
        "Up and down pick a row; Cross and Square change it. Triangle opens Style.",
        C_MUTE, 255);

    /* left column */
    {
        int cy = y + D(g, 96), ch = D(g, 56) * 3 + D(g, 64);

        card(c, g, lx, cy, colw, ch, RAD);
        txt_t(c, g, g->tiny, lx + D(g, 24), cy + D(g, 22), 12, "PLAYBACK",
              C_ACC, 255, 2.8f);
        setting_row(c, g, lx + D(g, 24), cy + D(g, 52), colw - D(g, 48),
                    "Repeat", m->repeat == 0 ? "Off"
                              : m->repeat == 2 ? "One" : "All", 1, 0,
                    m->sett_sel == 0);
        hot(HIT_ROW, 0, SCR_SETTINGS, lx + D(g, 24), cy + D(g, 50),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, lx + D(g, 24), cy + D(g, 108), colw - D(g, 48),
                    "Shuffle", m->shuffle ? "On" : "Off", 1, 0,
                    m->sett_sel == 1);
        hot(HIT_ROW, 1, SCR_SETTINGS, lx + D(g, 24), cy + D(g, 106),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, lx + D(g, 24), cy + D(g, 164), colw - D(g, 48),
                    "Auto-advance", "On", 1, 1, 0);
    }
    {
        int cy = y + D(g, 96) + D(g, 56) * 3 + D(g, 88);
        int ch = D(g, 56) * 4 + D(g, 64);

        card(c, g, lx, cy, colw, ch, RAD);
        txt_t(c, g, g->tiny, lx + D(g, 24), cy + D(g, 22), 12, "AUDIO",
              C_ACC, 255, 2.8f);
        snprintf(v, sizeof(v), "%d dB", (int)(-30 + m->vol * 30));
        setting_row(c, g, lx + D(g, 24), cy + D(g, 52), colw - D(g, 48),
                    "Volume", v, 1, 0, m->sett_sel == 2);
        hot(HIT_ROW, 2, SCR_SETTINGS, lx + D(g, 24), cy + D(g, 50),
            colw - D(g, 48), D(g, 52));
        /* The equaliser was compiled into the build from the start and never
         * reached the samples; the row and the curve are what make it real, so
         * both of them have to be visible here rather than in a config file. */
        setting_row(c, g, lx + D(g, 24), cy + D(g, 108), colw - D(g, 48),
                    "Equaliser", m->eq_on ? "On" : "Off", 1, 0,
                    m->sett_sel == 6);
        hot(HIT_ROW, 6, SCR_SETTINGS, lx + D(g, 24), cy + D(g, 106),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, lx + D(g, 24), cy + D(g, 164), colw - D(g, 48),
                    "EQ preset", m->eq_preset, 1, 0, m->sett_sel == 7);
        hot(HIT_ROW, 7, SCR_SETTINGS, lx + D(g, 24), cy + D(g, 162),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, lx + D(g, 24), cy + D(g, 220), colw - D(g, 48),
                    "Limiter", "On", 1, 1, 0);
    }

    /* right column */
    {
        int cy = y + D(g, 96), ch = D(g, 56) * 3 + D(g, 64);

        card(c, g, rx, cy, colw, ch, RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "VISUALIZER",
              C_ACC, 255, 2.8f);
        setting_row(c, g, rx + D(g, 24), cy + D(g, 52), colw - D(g, 48),
                    "Look", m->look, 1, 0, m->sett_sel == 5);
        hot(HIT_ROW, 5, SCR_SETTINGS, rx + D(g, 24), cy + D(g, 50),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, rx + D(g, 24), cy + D(g, 108), colw - D(g, 48),
                    "Quality", "look at 1/3, scaled", 1, 0, 0);
        setting_row(c, g, rx + D(g, 24), cy + D(g, 164), colw - D(g, 48),
                    "Overlay", "L1 hides it", 1, 1, 0);
    }
    {
        int cy = y + D(g, 96) + D(g, 56) * 3 + D(g, 88);
        int ch = D(g, 56) * 5 + D(g, 64);

        card(c, g, rx, cy, colw, ch, RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "DISPLAY",
              C_ACC, 255, 2.8f);
        /* One setting, one job: the whole room's colour walks the spectrum on
         * its own, slowly, with nothing to tune but how fast. */
        setting_row(c, g, rx + D(g, 24), cy + D(g, 52), colw - D(g, 48),
                    "RGB cycle", m->rgb == 0 ? "Off"
                              : m->rgb == 1 ? "Slow" : "Fast", 1, 0,
                    m->sett_sel == 3);
        hot(HIT_ROW, 3, SCR_SETTINGS, rx + D(g, 24), cy + D(g, 50),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, rx + D(g, 24), cy + D(g, 108), colw - D(g, 48),
                    "Colour", theme_current()->name, 1, 0, m->sett_sel == 4);
        hot(HIT_ROW, 4, SCR_SETTINGS, rx + D(g, 24), cy + D(g, 106),
            colw - D(g, 48), D(g, 52));
        setting_row(c, g, rx + D(g, 24), cy + D(g, 164), colw - D(g, 48),
                    "Library order", "Artist, album", 1, 0, 0);
        setting_row(c, g, rx + D(g, 24), cy + D(g, 220), colw - D(g, 48),
                    "Picture slide", "5 s a picture", 1, 0, 0);
        /* The count's own state, in the app's own words: off, not yet, or the
         * day it was accepted. A setting nobody can see is not transparent. */
        setting_row(c, g, rx + D(g, 24), cy + D(g, 276), colw - D(g, 48),
                    "Install count", usage_status(), 1, 1, 0);
    }
    {
        int cy = y + D(g, 96) + D(g, 56) * 3 + D(g, 88) + D(g, 56) * 5 +
                 D(g, 64) + D(g, 30);
        char line[200];

        snprintf(line, sizeof(line), "%s  ·  log %s",
                 g->build_id ? g->build_id : "no build id",
                 g->log_path ? g->log_path : "no log path");
        txt(c, g, g->tiny, rx, cy, 13, line, C_MUTE, 255);
    }

    {
        /* Every chip here is a key that does something. Square stays off this
         * bar because it has no job on this screen. */
        static const char *const k[] = {"X", "S", "T", "OPT", "O"};
        static const char *const l[] = {"NEXT", "PREVIOUS", "STYLE", "UP NEXT",
                                        "BACK"};

        bottom_bar(c, g, k, l, 5,
                   m->rail_focus >= 0 ? "X OPEN  ·  O CLOSE"
                                      : "UP/DOWN  ROW  ·  LEFT  PLACES",
                   NULL);
    }
}

/* ---- the colour wheel ---------------------------------------------------- */

#define PI_D 3.14159265358979323846

/* Angle is hue, distance from the centre is strength. Drawn a pixel at a time:
 * at 1920 that is one pass over the disc only when the marker moves, and it
 * needs no triangle primitive the rasterizer does not have. */
static void wheel_disc(Canvas *c, int cx, int cy, int r)
{
    int x, y, x0 = cx - r, x1 = cx + r, y0 = cy - r, y1 = cy + r;
    long rr = (long)r * r;

    if (x0 < c->cx0) x0 = c->cx0;
    if (y0 < c->cy0) y0 = c->cy0;
    if (x1 > c->cx1) x1 = c->cx1;
    if (y1 > c->cy1) y1 = c->cy1;

    for (y = y0; y <= y1; y++) {
        int dy = y - cy;

        for (x = x0; x <= x1; x++) {
            int  dx = x - cx;
            long d2 = (long)dx * dx + (long)dy * dy;
            double ang;
            int  hue, sat;

            if (d2 > rr)
                continue;
            ang = atan2((double)-dy, (double)dx) * 180.0 / PI_D;
            hue = (int)(ang + 360.0) % 360;
            sat = (int)(sqrt((double)d2) * 100.0 / (double)r + 0.5);
            if (sat > 100) sat = 100;
            c->px[(long)y * c->w + x] = theme_wheel_rgb(hue, sat);
        }
    }
}

/* The wheel over Settings. What the marker lands on is already what the screen
 * behind it is wearing: the pick is live, so the panel is a preview and the two
 * swatches beside it are the colours after the readability rule has run. */
void screen_colour(Canvas *c, const Gfx *g, const Model *m)
{
    int pw = D(g, 1240), ph = D(g, 700);
    int px = (c->w - pw) / 2, py = (c->h - ph) / 2;
    int r  = D(g, 246);
    int cx = px + D(g, 330), cy = py + ph / 2 + D(g, 30);
    int tx = px + D(g, 648);
    int ty = py + D(g, 62);
    int hue = m->colour_hue, sat = m->colour_sat;
    double a = hue * PI_D / 180.0;
    int mx = cx + (int)(cos(a) * (double)r * sat / 100.0 + 0.5);
    int my = cy - (int)(sin(a) * (double)r * sat / 100.0 + 0.5);
    char line[160];

    cv_fill_a(c, 0, 0, c->w, c->h, C_BLACK, 200);
    card(c, g, px, py, pw, ph, 24);

    txt_t(c, g, g->tiny, tx, ty, 12, "COLOUR", C_ACC, 255, 2.8f);
    txt(c, g, g->disp, tx, ty + D(g, 26), 34, "Every colour", C_TXT, 255);
    txt(c, g, g->tiny, tx, ty + D(g, 72), 15,
        "Turn the wheel: angle is hue, distance is strength.", C_SUB, 255);
    txt(c, g, g->tiny, tx, ty + D(g, 96), 14,
        "Brightness stays the app's: each accent is lifted or lowered", C_MUTE, 255);
    txt(c, g, g->tiny, tx, ty + D(g, 118), 14,
        "until it clears 4.5:1 on the cards it is drawn on.", C_MUTE, 255);

    {
        int by = ty + D(g, 168);

        snprintf(line, sizeof(line), "%d", hue);
        txt(c, g, g->tiny, tx, by, 12, "HUE  0-359", C_MUTE, 255);
        txt(c, g, g->disp, tx, by + D(g, 20), 40, line, C_TXT, 255);

        snprintf(line, sizeof(line), "%d %%", sat);
        txt(c, g, g->tiny, tx + D(g, 300), by, 12, "STRENGTH  0-100", C_MUTE, 255);
        txt(c, g, g->disp, tx + D(g, 300), by + D(g, 20), 40, line, C_TXT, 255);
    }

    /* what the shell will actually draw, after the readability rule */
    {
        static const char *const names[] = {"ACCENT", "SECOND", "THIRD"};
        const uint32_t cols[] = {theme_current()->acc, theme_current()->acc2,
                                 theme_current()->acc3};
        int i, sy = ty + D(g, 268);

        for (i = 0; i < 3; i++) {
            int sx = tx + i * D(g, 168);

            cv_rrect(c, sx, sy, D(g, 140), D(g, 52), D(g, 12), cols[i], 255);
            cv_rrect_line(c, sx, sy, D(g, 140), D(g, 52), D(g, 12), C_LIP, 40);
            snprintf(line, sizeof(line), "%s  %06X", names[i],
                     (unsigned)(cols[i] & 0xFFFFFFu));
            txt(c, g, g->tiny, sx, sy + D(g, 64), 12, line, C_MUTE, 255);
        }
    }

    {
        int sy = ty + D(g, 396);

        snprintf(line, sizeof(line), "Room: %s", theme_at(theme_index())->name);
        txt(c, g, g->tiny, tx, sy, 15, line, C_SUB, 255);
        txt(c, g, g->tiny, tx, sy + D(g, 24), 14,
            theme_hue() == THEME_PRESET ? "The room's own accents"
                                        : "Custom pick, kept in config.ini",
            C_MUTE, 255);
    }

    wheel_disc(c, cx, cy, r);
    cv_ring(c, cx, cy, r, D(g, 3), C_LIP, 60);
    cv_ring(c, cx, cy, D(g, 34), D(g, 2), C_LIP, 70);
    cv_circle(c, cx, cy, D(g, 26), theme_current()->acc, 255);
    cv_ring(c, mx, my, D(g, 16), D(g, 4), C_BLACK, 160);
    cv_ring(c, mx, my, D(g, 14), D(g, 3), C_LIP, 255);

    {
        int y = py + ph - D(g, 62);

        hairline(c, px + D(g, 40), y - D(g, 16), pw - D(g, 80), 16);
        txt(c, g, g->tiny, px + D(g, 40), y, 13,
            "D-PAD LEFT/RIGHT  HUE      UP/DOWN  STRENGTH      L1/R1  PRESET",
            C_SUB, 255);
        txt(c, g, g->tiny, px + D(g, 40), y + D(g, 24), 13,
            "X  KEEP      O  CANCEL", C_ACC, 255);
    }
}

/* ---- Style: the theme's own page ---------------------------------------- */

/* Everything that makes the shell look like the person rather than the default
 * lives here, one row per idea, and every row is a real setting written to
 * config.ini. There is no nested menu deeper than this and no row that needs a
 * paragraph: the value is on the right, left and right change it, Cross opens
 * the row that has a screen behind it. */
/* ---- Style: the editor --------------------------------------------------- */

/* One screen, six categories down the left, one pane of real settings on the
 * right. The owner's brief was an emblem editor for the whole look, and the
 * thing that makes an editor usable rather than a mess is that every control
 * lives in exactly one category: Theme, Stickers, Presets, Builds, Layout,
 * Reset. Nothing is more than two presses from the front page.
 *
 * Editing rules, the same on every row:
 *   left/right  change the value
 *   Cross       open the thing behind the row (gallery, library, a layer)
 *   Square      reset THIS row (undoable)
 *   L2          undo the last edit
 *   Triangle    reset the whole category
 */
static const char *const k_cats[] = {
    "Theme", "Stickers", "Presets", "Builds", "Layout", "Reset"
};

#define STYLE_CATS 6

static int cat_rows(int cat)
{
    switch (cat) {
    case 0: return 4;              /* room, color, drift, scope */
    case 1: return LY_MAX + 3;     /* six layers, clear, freeze, Custom */
    case 2: return 4;              /* library, three quick picks */
    case 3: return LY_SLOTS;       /* four build slots */
    case 4: return 1 + ACT_COUNT + 2; /* layout, buttons, cursor, size */
    default: return 1;             /* reset everything */
    }
}

static void style_value(int cat, int row, char *out, size_t cap, const Model *m)
{
    out[0] = 0;
    switch (cat) {
    case 0:
        if (row == 0)
            snprintf(out, cap, "%s", theme_at(theme_index())->name);
        else if (row == 1)
            snprintf(out, cap, "%s", theme_hue() == THEME_PRESET
                     ? "Room's own" : "Wheel");
        else if (row == 3)
            snprintf(out, cap, "%s", lay_scope_get()
                     ? lay_screen_name(lay_screen_get()) : "Whole app");
        else
            snprintf(out, cap, "%s", m->rgb == 0 ? "Off"
                     : m->rgb == 1 ? "Slow" : "Faster");
        break;
    case 1: {
        const Layer *l = lay_at(row);

        if (row == LY_MAX) {
            snprintf(out, cap, "%d used", lay_used());
            break;
        }
        if (row == LY_MAX + 1) {
            snprintf(out, cap, "%d parts", lay_used());
            break;
        }
        if (row > LY_MAX + 1) {
            snprintf(out, cap, "%d saved", decor_custom_count());
            break;
        }
        if (!l || l->shape < 0)
            snprintf(out, cap, "Empty");
        else
            snprintf(out, cap, "%s  ·  %s", decor_name(l->shape),
                     l->motion == 0 ? "still" : l->motion == 1 ? "drift"
                     : l->motion == 2 ? "bob" : "spin");
        break;
    }
    case 2:
        if (row == 0)
            snprintf(out, cap, "%d presets", preset_count());
        else
            snprintf(out, cap, "%s", preset_name(row - 1));
        break;
    case 3:
        snprintf(out, cap, "%s", slot_used(row) ? slot_name(row) : "Empty");
        break;
    case 4:
        if (row == 0)
            snprintf(out, cap, "%s", layout_name(layout_get()));
        else if (row > ACT_COUNT) {
            static const char *const cur[] = {
                "Arrow", "Dot", "Ring", "Crosshair"
            };

            if (row == ACT_COUNT + 1)
                snprintf(out, cap, "%s", cur[m->cursor_style & 3]);
            else
                snprintf(out, cap, "%d px",
                         m->cursor_size > 0 ? m->cursor_size : 22);
        }
        else
            snprintf(out, cap, "%s", button_name(button_get(row - 1)));
        break;
    default:
        snprintf(out, cap, "Everything back to default");
        break;
    }
}

static const char *style_row_label(int cat, int row)
{
    static const char *const theme_rows[] = {
        "Room", "Color", "Color drift", "Apply to"
    };
    static char buf[32];

    switch (cat) {
    case 0: return theme_rows[row];
    case 1:
        if (row == LY_MAX) return "Clear all stickers";
        if (row == LY_MAX + 1) return "Save stage as a shape";
        if (row > LY_MAX + 1) return "Custom shapes";
        snprintf(buf, sizeof(buf), "Sticker %d", row + 1);
        return buf;
    case 2:
        if (row == 0) return "Open the preset library";
        snprintf(buf, sizeof(buf), "Quick pick: %s", preset_name(row - 1));
        return buf;
    case 3: return slot_name(row);
    case 4:
        if (row == 0) return "Layout";
        if (row == ACT_COUNT + 1) return "Cursor";
        if (row == ACT_COUNT + 2) return "Cursor size";
        return action_name(row - 1);
    default: return "Reset everything";
    }
}

void screen_style(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, M), w = c->w - D(g, M) * 2, y = D(g, 132);
    int railw = D(g, 440);
    int px = x + railw + D(g, 28), pw = w - railw - D(g, 28);
    int top = y + D(g, 104);
    int cat = m->style_cat, rows = cat_rows(cat), i;
    int rowstep = D(g, cat == 1 ? 50 : 58);
    int stage = (cat == 1) ? D(g, 118) : 0;
    int ph = D(g, 84) + rows * rowstep + D(g, 96) + stage;
    char v[128];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Theme editor", C_TXT, 255);
    txt(c, g, g->tiny, x, y + D(g, 50), 15,
        "Everything here is saved as you go. Square resets one row, L2 undoes, "
        "Triangle resets a whole page.", C_MUTE, 255);

    /* the rail */
    card(c, g, x, top, railw, D(g, 64) * STYLE_CATS + D(g, 20), RAD);
    for (i = 0; i < STYLE_CATS; i++) {
        int ry = top + D(g, 10) + i * D(g, 64);
        int on = (i == cat);

        if (on) {
            cv_rrect(c, x + D(g, 10), ry, railw - D(g, 20), D(g, 56), D(g, 12),
                     C_RAISE, 255);
            cv_fill(c, x + D(g, 10), ry + D(g, 10), D(g, 3), D(g, 36), C_ACC);
        }
        txt(c, g, g->body, x + D(g, 30), ry + D(g, 16), 19, k_cats[i],
            on ? C_TXT : C_SUB, 255);
        if (i == 1) {
            char n[16];

            snprintf(n, sizeof(n), "%d", lay_used());
            cv_text_r(c, g->tiny, x + railw - D(g, 26), ry + D(g, 20),
                      D(g, 13), n, on ? C_ACC : C_MUTE, 255);
        }
    }

    /* the pane */
    card(c, g, px, top, pw, ph, RAD);
    txt_t(c, g, g->tiny, px + D(g, 24), top + D(g, 24), 11, k_cats[cat],
          C_ACC, 255, 2.8f);

    for (i = 0; i < rows; i++) {
        int ry = top + D(g, 56) + i * rowstep;
        int on = (i == m->style_row);
        int rh = rowstep - D(g, 8);

        if (on) {
            cv_rrect(c, px + D(g, 14), ry, pw - D(g, 28), rh, D(g, 10),
                     C_RAISE, 255);
            cv_fill(c, px + D(g, 14), ry + D(g, 8), D(g, 3), rh - D(g, 16), C_ACC);
        }
        style_value(cat, i, v, sizeof(v), m);
        txt(c, g, g->body, px + D(g, 34), ry + (rh - D(g, 18)) / 2, 18,
            style_row_label(cat, i), on ? C_TXT : C_SUB, 255);
        cv_text_r(c, g->body, px + pw - D(g, 34), ry + (rh - D(g, 16)) / 2,
                  D(g, 15), v, on ? C_ACC : C_MUTE, 255);
    }

    /* The stage: the same six stickers drawn by the same code the shell uses,
     * at a size where the composition can be judged without leaving the pane.
     * It is clipped to its own box so a sticker at the edge cannot spill. */
    if (cat == 1) {
        int sx = px + D(g, 24), sy = top + D(g, 84) + rows * rowstep + D(g, 4);
        int sw = pw - D(g, 48), shh = D(g, 96);

        cv_rrect(c, sx, sy, sw, shh, D(g, 12), C_SURF, 255);
        cv_rrect_line(c, sx, sy, sw, shh, D(g, 12), C_LIP, 40);
        cv_clip(c, sx, sy, sw, shh);
        lay_draw_at(c, m->t, C_ACC, sx, sy, sw, shh);
        cv_clip_all(c);
        txt(c, g, g->tiny, sx + D(g, 14), sy + shh - D(g, 26), 13, "STAGE",
            C_MUTE, 255);
        {
            char n[32];

            snprintf(n, sizeof(n), "%d OF %d PLACED", lay_used(), LY_MAX);
            cv_text_r(c, g->tiny, sx + sw - D(g, 14), sy + shh - D(g, 26),
                      D(g, 13), n, lay_used() ? C_ACC : C_MUTE, 255);
        }
    }

    /* the one sentence that explains the highlighted row */
    {
        const char *help = "";

        switch (cat) {
        case 0:
            help = m->style_row == 0 ? "Eight rooms. Left and right change the room under the whole app."
                 : m->style_row == 1 ? "Cross opens the color wheel; the room behind it turns live."
                 : m->style_row == 3 ?
                   (lay_scope_get()
                    ? "Each screen keeps its own build. Left and right choose which one you are dressing; Cross puts one build everywhere."
                    : "One build is worn by every screen. Cross gives each screen its own.")
                 : "The color drift turns the hue slowly enough to read, and never flashes.";
            break;
        case 1:
            if (m->style_row == LY_MAX)
                help = "Removes every sticker at once. Undo with L2 if that was a mistake.";
            else if (m->style_row == LY_MAX + 1)
                help = "Freezes the stickers on the stage into one new shape and files it under Custom.";
            else if (m->style_row > LY_MAX + 1)
                help = "The Custom pack: every shape you saved, ready to place like any other.";
            else
                help = "Cross picks a shape from the gallery, left and right change its motion, Square resets it.";
            break;
        case 2:
            help = m->style_row == 0
                 ? "Cross opens the library: 28 looks across music, theatre, holidays and more."
                 : "Cross applies this look. L2 undoes it, including the room and colour.";
            break;
        case 3:
            help = "Cross saves your build here. L1 loads it back, Square empties the slot.";
            break;
        case 4:
            help = m->style_row == 0
                 ? "Three layouts for the home cards. Every change is saved."
                 : "Left and right choose the button. If another action has it, the two swap.";
            break;
        default:
            help = "Puts the room, colours, stickers, layout and buttons back. Undoable with L2.";
            break;
        }
        txt_w(c, g, g->tiny, px + D(g, 24), top + ph - D(g, 84), 14,
              pw - D(g, 48), help, C_MUTE, 255);
    }

    if (m->style_msg && m->style_msg[0] && m->style_msg_age < 150)
        txt(c, g, g->tiny, px + D(g, 24), top + ph + D(g, 22), 14, m->style_msg,
            C_ACC, 255);

    {
        char undo[64];
        static const char *const k[] = {"S", "L2", "T", "L1/R1", "O"};
        static const char *const l[] = {"RESET ROW", "UNDO", "RESET PAGE",
                                        "PAGE", "BACK"};

        snprintf(undo, sizeof(undo), "%d undo", lay_undo_depth());
        bottom_bar(c, g, k, l, 5, NULL, undo);
    }
}

/* ---- Decorations: the gallery -------------------------------------------- */

/* ---- The shape gallery --------------------------------------------------- */

/* About three hundred shapes need pages, not a scroll: 4 columns by 3 rows, a
 * pack at a time, L1/R1 to change pack, L2/R2 to page. Tile 0 is "clear this
 * sticker" so removing one is as easy as adding one. */
void screen_decor(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, M), w = c->w - D(g, M) * 2, y = D(g, 132);
    int cols = 4, rows = 3, per = cols * rows;
    int gap = D(g, 20);
    int tw = (w - gap * (cols - 1)) / cols;
    int th = D(g, 210);
    int top = y + D(g, 118);
    int pack = m->decor_pack;
    int count = decor_pack_items(pack);
    int sel = m->decor_sel;
    int page = sel / per, last = (count + per) / per;
    int i;
    char head[128];

    if (page >= last)
        page = last - 1;
    if (page < 0)
        page = 0;

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    txt(c, g, g->disp, x, y, 34, "Stickers", C_TXT, 255);
    snprintf(head, sizeof(head), "%s  ·  %d shapes  ·  page %d of %d  ·  %s",
             decor_pack_name(pack), count, page + 1, last,
             decor_pack_hint(pack));
    txt(c, g, g->tiny, x, y + D(g, 50), 15, head, C_MUTE, 255);
    txt(c, g, g->tiny, x, y + D(g, 74), 14,
        "Cross puts it on the highlighted sticker. Square empties that sticker.",
        C_MUTE, 255);

    for (i = 0; i < per; i++) {
        int idx = page * per + i;
        int r = i / cols, col = i % cols;
        int tx = x + col * (tw + gap), ty = top + r * (th + gap);
        int on = (idx == sel);

        if (idx > count) {
            continue;
        }
        cv_rrect_grad(c, tx, ty, tw, th, D(g, 16),
                      on ? C_RAISE : C_SURF2, C_SURF, 255);
        cv_rrect_line(c, tx, ty, tw, th, D(g, 16), on ? C_ACC : C_LIP,
                      on ? 200 : 30);
        if (idx == 0) {
            txt(c, g, g->body, tx + D(g, 16), ty + th / 2 - D(g, 12), 17,
                "Clear", on ? C_TXT : C_SUB, 255);
            continue;
        }
        {
            int id = decor_pack_at(pack, idx - 1);
            DecorDraw d;

            if (id < 0)
                continue;
            d.id = id;
            d.cx = tx + tw / 2;
            d.cy = ty + th / 2 - D(g, 18);
            d.size = D(g, 108);
            d.rgb = on ? C_ACC : C_SUB;
            d.alpha = on ? 255 : 200;
            d.spin = (m->decor_motion == 3) ? (float)m->t * 0.2f + (float)i : 0.0f;
            decor_draw(c, &d);
            txt_w(c, g, g->tiny, tx + D(g, 14), ty + th - D(g, 40), 14,
                  tw - D(g, 28), decor_name(id), on ? C_TXT : C_MUTE, 255);
        }
    }

    {
        /* The note used to say "L2/R2 PAGE". L2 undoes here and R2 turns the
         * page: a bar that names the wrong button is the defect this project
         * keeps having to unwind, so every chip and the note now match the
         * handlers in app.c one for one. */
        static const char *const k[] = {"X", "S", "L2", "L1", "R1", "O"};
        static const char *const l[] = {"PUT ON", "CLEAR", "UNDO", "PACK", "PACK",
                                        "BACK"};
        char pg[32];

        snprintf(pg, sizeof(pg), "%d/%d", page + 1, last);
        bottom_bar(c, g, k, l, 6, "R2  PAGE", pg);
    }
}

/* ---- The preset library -------------------------------------------------- */

void screen_presets(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, M), w = c->w - D(g, M) * 2, y = D(g, 132);
    int cols = 3, rows = 5, per = cols * rows;
    int gap = D(g, 18);
    int tw = (w - gap * (cols - 1)) / cols;
    int th = D(g, 132);
    int top = y + D(g, 112);
    int n = preset_count();
    int sel = m->preset_sel;
    int page = sel / per, last = (n + per - 1) / per, i;

    if (page >= last)
        page = last - 1;
    if (page < 0)
        page = 0;

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    txt(c, g, g->disp, x, y, 34, "Preset looks", C_TXT, 255);
    {
        char head[96];

        snprintf(head, sizeof(head),
                 "%d built-in looks across ten genres  ·  page %d of %d",
                 n, page + 1, last);
        txt(c, g, g->tiny, x, y + D(g, 50), 15, head, C_MUTE, 255);
    }
    txt(c, g, g->tiny, x, y + D(g, 74), 14,
        "Cross puts one on. It changes the room, the colour and the stickers, and "
        "L2 undoes all of it.", C_MUTE, 255);

    for (i = 0; i < per; i++) {
        int idx = page * per + i;
        int r = i / cols, col = i % cols;
        int tx, ty, on;

        if (idx >= n)
            break;
        tx = x + col * (tw + gap);
        ty = top + r * (th + gap);
        on = (idx == sel);
        cv_rrect_grad(c, tx, ty, tw, th, D(g, 14),
                      on ? C_RAISE : C_SURF2, C_SURF, 255);
        cv_rrect_line(c, tx, ty, tw, th, D(g, 14), on ? C_ACC : C_LIP,
                      on ? 200 : 30);
        txt(c, g, g->body, tx + D(g, 18), ty + D(g, 20), 18,
            preset_name(idx), on ? C_TXT : C_SUB, 255);
        txt(c, g, g->tiny, tx + D(g, 18), ty + D(g, 52), 13,
            preset_genre(idx), C_ACC, 255);
        {
            /* A three-dot sample of the preset's own stickers, so the grid says
             * what it does instead of asking the user to try it to find out. */
            int k;

            for (k = 0; k < 3; k++) {
                int id = preset_shape(idx, k);
                DecorDraw d;

                if (id < 0)
                    continue;
                d.id = id;
                d.cx = tx + tw - D(g, 40) - k * D(g, 34);
                d.cy = ty + th - D(g, 40);
                d.size = D(g, 44);
                d.rgb = on ? C_ACC : C_SUB;
                d.alpha = 140;
                d.spin = 0.0f;
                decor_draw(c, &d);
            }
        }
    }

    {
        static const char *const k[] = {"X", "L2", "L1", "R1", "O"};
        static const char *const l[] = {"APPLY", "UNDO", "PAGE", "PAGE", "BACK"};
        char pg[32];

        snprintf(pg, sizeof(pg), "%d/%d", page + 1, last);
        bottom_bar(c, g, k, l, 5, NULL, pg);
    }
}

/* ---- Videos ------------------------------------------------------------- */

/* A row for a file that is not a song: name, and the folder it came from.
 * There is no length here on purpose - a video's length is only known once
 * the console's decoder opens it, and a made-up number is worse than none. */
static void media_row(Canvas *c, const Gfx *g, const MediaFile *f, int i, int x,
                      int y, int w, int h, int selected)
{
    char n[16];

    if (selected) {
        cv_rrect(c, x - D(g, 12), y, w + D(g, 24), h, D(g, 12), C_RAISE, 255);
        cv_fill(c, x - D(g, 12), y + D(g, 10), D(g, 3), h - D(g, 20), C_ACC);
    }
    snprintf(n, sizeof(n), "%02d", i + 1);
    txt(c, g, g->body, x + D(g, 22), y + (h - D(g, 18)) / 2, 17, n,
        selected ? C_SUB : C_MUTE, 255);
    txt_w(c, g, g->body, x + D(g, 78), y + (h - D(g, 20)) / 2, 20,
          w - D(g, 300), f->name, selected ? C_TXT : C_SUB, 255);
    txt_w(c, g, g->tiny, x + w - D(g, 250), y + (h - D(g, 16)) / 2, 15,
          D(g, 200), f->folder, selected ? C_SUB : C_MUTE, 255);
}

void screen_videos(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, RAIL) + D(g, 36);
    int w = c->w - x - D(g, M);
    int y = D(g, 132);
    int i;
    char n[96];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Videos", C_TXT, 255);
    snprintf(n, sizeof(n), "%d %s  ·  MP4 and MOV play through the console's decoder",
             m->vid_n, m->vid_n == 1 ? "video" : "videos");
    txt(c, g, g->tiny, x, y + D(g, 50), 15, n, C_MUTE, 255);

    {
        int row = D(g, 62), y0 = y + D(g, 96);

        card(c, g, x, y0, w, row * 9 + D(g, 24), RAD);
        for (i = 0; i < 9 && m->vid_top + i < m->vid_n; i++) {
            int k = m->vid_top + i;

            media_row(c, g, &m->vids[k], k, x + D(g, 24),
                      y0 + D(g, 12) + i * row, w - D(g, 48), row, k == m->vid_sel);
            hot(HIT_ROW, k, SCR_VIDEOS, x + D(g, 12),
                y0 + D(g, 6) + i * row, w - D(g, 24), row);
        }
        if (m->vid_n == 0) {
            txt(c, g, g->body, x + D(g, 28), y0 + D(g, 30), 20,
                "No videos found yet.", C_TXT, 255);
            txt(c, g, g->tiny, x + D(g, 28), y0 + D(g, 66), 15,
                m->scan_done ? "Put MP4 or MOV files in /data or on a USB drive, then press SQUARE."
                             : "Still looking through your drives...",
                C_MUTE, 255);
        }
    }

    {
        static const char *const k[] = {"X", "S", "L2", "R2", "O"};
        static const char *const l[] = {"PLAY", "RESCAN", "PAGE", "PAGE", "BACK"};

        bottom_bar(c, g, k, l, 5, rail_note(m), m->vid_n ? "MP4  MOV" : NULL);
    }
}

/* The controls over a playing picture. They arrive on any input and leave the
 * frame alone a couple of seconds later - which is the whole trick a good video
 * player uses: the film is the interface, and the chrome is a guest. Every
 * pixel here is drawn on a transparent canvas above the decoder's own texture. */
void screen_video(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, 160), w = c->w - D(g, 320), h = D(g, 184), y = c->h - D(g, 248);
    int a = 255;
    char t1[32], t2[32];

    if (!m->clip_ok) {
        cv_text_c(c, g->disp, c->w / 2, c->h / 2 - D(g, 70), D(g, 34),
                  m->clip && m->clip[0] ? m->clip : "Video", C_TXT, 255);
        cv_text_c(c, g->body, c->w / 2, c->h / 2 - D(g, 14), D(g, 20),
                  m->clip_note && m->clip_note[0] ? m->clip_note : "No picture yet.",
                  C_SUB, 255);
    }

    /* Subtitles sit above the chrome and stay when the chrome has gone: text
     * is the one overlay a film should never lose while it is being read. */
    if (m->clip_ok && m->sub && m->sub[0]) {
        char line[240];
        const char *p = m->sub;
        int  ln = 0;
        /* While the chrome is up it owns the bottom 248 px, so a subtitle sits
         * above it rather than behind it; with the chrome gone it drops to the
         * usual lower-third position. Three lines still clear the pill. */
        int  y = c->h - (m->vid_ui > 2.6f ? D(g, 150) : D(g, 410));

        while (*p && ln < 3) {
            size_t len = strcspn(p, "\n");
            int dx, dy;

            if (len >= sizeof(line))
                len = sizeof(line) - 1;
            memcpy(line, p, len);
            line[len] = 0;
            for (dx = -1; dx <= 1; dx += 2)
                for (dy = -1; dy <= 1; dy += 2)
                    cv_text_c(c, g->body, c->w / 2 + dx * D(g, 3),
                              y + dy * D(g, 3), D(g, 28), line,
                              RGB(0, 0, 0), 235);
            cv_text_c(c, g->body, c->w / 2, y, D(g, 28), line,
                      RGB(250, 250, 248), 255);
            y += D(g, 38);
            p += len;
            if (*p == '\n') p++;
            ln++;
        }
    }

    /* the picture mode answers in the corner when it changes */
    if (m->aspect_flash > 0.01f) {
        static const char *const nm[] = {"FIT", "FILL", "STRETCH"};
        int al = (int)(255.0f * m->aspect_flash + 0.5f);
        int bw = D(g, 360), bx = c->w / 2 - bw / 2, by = D(g, 104);

        cv_rrect(c, bx, by, bw, D(g, 64), D(g, 18), RGB(8, 11, 16),
                 180 * al / 255);
        cv_text_c(c, g->tiny, c->w / 2, by + D(g, 12), D(g, 12), "PICTURE",
                  C_MUTE, al);
        cv_text_c(c, g->body, c->w / 2, by + D(g, 28), D(g, 22),
                  nm[m->aspect >= 0 && m->aspect < 3 ? m->aspect : 0],
                  C_TXT, al);
    }

    /* the chrome fades out after 2.6 s of quiet and is gone by 3.3 */
    if (m->vid_ui > 2.6f) {
        float f = 1.0f - (m->vid_ui - 2.6f) / 0.7f;

        if (f < 0.0f) f = 0.0f;
        a = (int)(255.0f * f + 0.5f);
    }

    if (a > 0) {
        cv_rrect_grad(c, x, y, w, h, D(g, 28), RGB(16, 22, 30), RGB(10, 14, 20),
                      236 * a / 255);
        cv_rrect_line(c, x, y, w, h, D(g, 28), C_LIP, 26 * a / 255);
        txt_w(c, g, g->disp, x + D(g, 28), y + D(g, 24), 26, w - D(g, 60),
              m->clip ? m->clip : "", C_TXT, a);

        {
            int px = x + D(g, 28), pw = w - D(g, 60), py = y + D(g, 96);
            int used = (int)(pw * m->clip_frac);

            snprintf(t1, sizeof(t1), "%d:%02d", m->clip_pos / 60, m->clip_pos % 60);
            snprintf(t2, sizeof(t2), "-%d:%02d",
                     (m->clip_len > m->clip_pos ? m->clip_len - m->clip_pos : 0) / 60,
                     (m->clip_len > m->clip_pos ? m->clip_len - m->clip_pos : 0) % 60);
            cv_rrect(c, px, py, pw, D(g, 4), D(g, 2), C_LIP, 34 * a / 255);
            if (used > 0)
                cv_rrect(c, px, py, used, D(g, 4), D(g, 2), C_ACC, a);
            /* where the picture was last left: the one mark a decoder can
             * honestly offer, because it knows its own position and nothing
             * about what is buffered ahead */
            if (m->clip_resume > 0 && m->clip_total > 0) {
                int rx = px + (int)(pw * (float)m->clip_resume / (float)m->clip_total);

                cv_fill(c, rx, py - D(g, 6), D(g, 3), D(g, 16), C_SUB);
            }
            txt(c, g, g->tiny, px, py + D(g, 14), 13, t1, C_SUB, a);
            cv_text_r(c, g->tiny, px + pw, py + D(g, 14), D(g, 13), t2, C_SUB, a);
        }

        {
            int kx = x + D(g, 28), ky = y + h - D(g, 26);

            padshape(c, g, 'X', kx + D(g, 8), ky, D(g, 13),
                     m->clip_paused ? C_ACC : C_TXT, a);
            txt(c, g, g->tiny, kx + D(g, 24), ky - D(g, 7), 13,
                m->clip_paused ? "RESUME" : "PAUSE", m->clip_paused ? C_ACC : C_SUB, a);
            kx += D(g, 170);
            txt(c, g, g->tiny, kx, ky - D(g, 7), 13, "LEFT / RIGHT   10 SEC", C_SUB, a);
            kx += D(g, 250);
            txt(c, g, g->tiny, kx, ky - D(g, 7), 13, "UP / DOWN   VOLUME", C_SUB, a);
            kx += D(g, 250);
            padshape(c, g, 'S', kx + D(g, 8), ky, D(g, 13),
                     m->sub_on ? C_ACC : C_SUB, a);
            txt(c, g, g->tiny, kx + D(g, 24), ky - D(g, 7), 13,
                m->sub_on ? "SUBTITLES ON" : "SUBTITLES",
                m->sub_on ? C_ACC : C_SUB, a);
            kx += D(g, 210);
            padshape(c, g, 'T', kx + D(g, 8), ky, D(g, 13), C_SUB, a);
            txt(c, g, g->tiny, kx + D(g, 24), ky - D(g, 7), 13, "PICTURE", C_SUB, a);
            kx += D(g, 160);
            padshape(c, g, 'O', kx + D(g, 8), ky, D(g, 13), C_SUB, a);
            txt(c, g, g->tiny, kx + D(g, 24), ky - D(g, 7), 13, "BACK", C_SUB, a);
        }
    }

    /* a jump is answered where the eyes are: in the middle of the picture */
    if (m->seek_flash > 0.01f) {
        int al = (int)(255.0f * m->seek_flash + 0.5f);
        int cy = c->h / 2 - D(g, 60);

        snprintf(t1, sizeof(t1), "%d:%02d", m->clip_pos / 60, m->clip_pos % 60);
        cv_rrect(c, c->w / 2 - D(g, 170), cy, D(g, 340), D(g, 132), D(g, 26),
                 RGB(8, 11, 16), 170 * al / 255);
        cv_text_c(c, g->tiny, c->w / 2, cy + D(g, 22), D(g, 15),
                  m->seek_dir < 0 ? "10 SECONDS BACK" : "10 SECONDS FORWARD",
                  C_ACC, al);
        cv_text_c(c, g->disp, c->w / 2, cy + D(g, 44), D(g, 48), t1, C_TXT, al);
    }

    /* the volume answers in the corner while it moves */
    if (m->vol_flash > 0.01f) {
        int al = (int)(255.0f * m->vol_flash + 0.5f);
        int vx = c->w - D(g, 340), vy = D(g, 108);

        snprintf(t1, sizeof(t1), "%d dB", m->vol_db);
        cv_rrect(c, vx, vy, D(g, 260), D(g, 64), D(g, 18), RGB(8, 11, 16),
                 180 * al / 255);
        cv_text_c(c, g->tiny, vx + D(g, 130), vy + D(g, 12), D(g, 12), "VOLUME",
                  C_MUTE, al);
        cv_text_c(c, g->body, vx + D(g, 130), vy + D(g, 30), D(g, 22), t1, C_TXT, al);
    }

    /* the end of a film is a door, not a wall: the next one is offered and then
     * opens by itself, the way a video site does it */
    if (m->next_in > 0.0f) {
        int cw = D(g, 560), cx = x + w - cw, cy2 = y - D(g, 140);
        int al = 255;

        cv_rrect_grad(c, cx, cy2, cw, D(g, 116), D(g, 22), RGB(20, 27, 37),
                      RGB(12, 17, 24), 244);
        cv_rrect_line(c, cx, cy2, cw, D(g, 116), D(g, 22), C_ACC, 60);
        txt_t(c, g, g->tiny, cx + D(g, 22), cy2 + D(g, 16), 11, "UP NEXT",
              C_ACC, al, 2.6f);
        txt_w(c, g, g->body, cx + D(g, 22), cy2 + D(g, 38), 20, cw - D(g, 120),
              m->next_name ? m->next_name : "the next film", C_TXT, al);
        snprintf(t1, sizeof(t1), "starts in %d s", (int)(m->next_in + 1.0f));
        txt(c, g, g->tiny, cx + D(g, 22), cy2 + D(g, 70), 14, t1, C_SUB, al);
        cv_text_r(c, g->tiny, cx + cw - D(g, 22), cy2 + D(g, 70), D(g, 14),
                  "X  START NOW      O  BACK", C_MUTE, al);
    }
}

/* ---- Pictures ----------------------------------------------------------- */

void screen_pictures(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, RAIL) + D(g, 36);
    int w = c->w - x - D(g, M);
    int y = D(g, 132);
    int i;
    char n[96];

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);
    app_rail(c, g, m);

    txt(c, g, g->disp, x, y, 34, "Pictures", C_TXT, 255);
    snprintf(n, sizeof(n), "%d %s  ·  JPEG, PNG and BMP",
             m->pic_n, m->pic_n == 1 ? "picture" : "pictures");
    txt(c, g, g->tiny, x, y + D(g, 50), 15, n, C_MUTE, 255);

    {
        int row = D(g, 62), y0 = y + D(g, 96);

        card(c, g, x, y0, w, row * 9 + D(g, 24), RAD);
        for (i = 0; i < 9 && m->pic_top + i < m->pic_n; i++) {
            int k = m->pic_top + i;

            media_row(c, g, &m->pics[k], k, x + D(g, 24),
                      y0 + D(g, 12) + i * row, w - D(g, 48), row, k == m->pic_sel);
            hot(HIT_ROW, k, SCR_PICTURES, x + D(g, 12),
                y0 + D(g, 6) + i * row, w - D(g, 24), row);
        }
        if (m->pic_n == 0) {
            txt(c, g, g->body, x + D(g, 28), y0 + D(g, 30), 20,
                "No pictures found yet.", C_TXT, 255);
            txt(c, g, g->tiny, x + D(g, 28), y0 + D(g, 66), 15,
                m->scan_done ? "Put JPEG, PNG or BMP files in /data or on a USB drive, then press SQUARE."
                             : "Still looking through your drives...",
                C_MUTE, 255);
        }
    }

    {
        static const char *const k[] = {"X", "S", "L2", "R2", "O"};
        static const char *const l[] = {"OPEN", "RESCAN", "PAGE", "PAGE", "BACK"};

        bottom_bar(c, g, k, l, 5, rail_note(m), m->pic_n ? "JPEG  PNG" : NULL);
    }
}

/* Fit, letterboxed, nearest sample. A still picture is drawn once into the
 * canvas, so the cost is paid on the frame the picture opens and not again. */
static void photo_blit(Canvas *c, const uint8_t *px, int sw, int sh)
{
    const uint32_t *src = (const uint32_t *)px;
    int dw, dh, x0, y0, y;

    if (!px || sw <= 0 || sh <= 0)
        return;
    dw = c->w;
    dh = (int)((long long)c->w * sh / sw);
    if (dh > c->h) {
        dh = c->h;
        dw = (int)((long long)c->h * sw / sh);
    }
    if (dw < 1 || dh < 1)
        return;
    x0 = (c->w - dw) / 2;
    y0 = (c->h - dh) / 2;
    for (y = 0; y < dh; y++) {
        const uint32_t *s = src + (size_t)(((long long)y * sh / dh) * sw);
        uint32_t       *d = c->px + (size_t)(y0 + y) * (size_t)c->w + (size_t)x0;
        int x;

        for (x = 0; x < dw; x++)
            d[x] = s[(int)((long long)x * sw / dw)];
    }
}

void screen_picture(Canvas *c, const Gfx *g, const Model *m)
{
    cv_clear(c, RGB(0, 0, 0));
    photo_blit(c, m->photo_px, m->photo_w, m->photo_h);

    if (!m->photo_px) {
        cv_text_c(c, g->disp, c->w / 2, c->h / 2 - D(g, 44), D(g, 34),
                  m->photo && m->photo[0] ? m->photo : "Picture", C_TXT, 255);
        cv_text_c(c, g->body, c->w / 2, c->h / 2 + D(g, 4), D(g, 20),
                  "This file could not be opened.", C_SUB, 255);
    }

    /* a slideshow says so, even over a picture whose bar is hidden */
    if (m->slide_on) {
        int cw2 = D(g, 320), cx2 = c->w - D(g, 64) - cw2;

        cv_rrect(c, cx2, D(g, 48), cw2, D(g, 56), D(g, 16), RGB(8, 11, 16), 190);
        cv_text_c(c, g->tiny, cx2 + cw2 / 2, D(g, 66), D(g, 13),
                  "SLIDESHOW  ·  5 SEC", C_ACC, 255);
    }

    if (!m->photo_bar)
        return;

    {
        int h = D(g, 128), y = c->h - h;
        char pos[32];

        cv_vgrad(c, 0, y, c->w, h, RGB(0, 0, 0), RGB(0, 0, 0), 200);
        txt_w(c, g, g->disp, D(g, 64), y + D(g, 26), 26, c->w - D(g, 420),
              m->photo ? m->photo : "", C_TXT, 255);
        snprintf(pos, sizeof(pos), "%d / %d", m->photo_i, m->photo_n);
        cv_text_r(c, g->body, c->w - D(g, 64), y + D(g, 32), D(g, 17), pos,
                  C_TXT, 255);
        {
            int kx = D(g, 64), ky = y + D(g, 92);

            padshape(c, g, 'O', kx + D(g, 8), ky, D(g, 13), C_TXT, 255);
            txt(c, g, g->tiny, kx + D(g, 24), ky - D(g, 7), 13, "BACK", C_TXT, 255);
            kx += D(g, 110);
            txt(c, g, g->tiny, kx, ky - D(g, 7), 13,
                "LEFT / RIGHT   PREVIOUS / NEXT", C_TXT, 255);
            kx += D(g, 330);
            txt(c, g, g->tiny, kx, ky - D(g, 7), 13, "L1   HIDE THIS BAR", C_TXT, 255);
            kx += D(g, 300);
            txt(c, g, g->tiny, kx, ky - D(g, 7), 13,
                m->slide_on ? "OPTIONS   SLIDESHOW ON" : "OPTIONS   SLIDESHOW",
                C_TXT, 255);
        }
    }
}

/* ---- Help: the manual, inside the player -------------------------------- */

/* One line of the manual: the key drawn the way the pad prints it, then what
 * it does. If a prompt exists on a screen, it has a row here. */
static void help_row(Canvas *c, const Gfx *g, const char *key, const char *what,
                     int x, int y, int w)
{
    int kw = tw(g, g->tiny, 12, key) + D(g, 20);
    int kh = D(g, 32);

    if (kw < kh) kw = kh;
    cv_rrect(c, x, y, kw, kh, kh / 2, C_SURF2, 220);
    if (key[0] && !key[1] && strchr("XOTS", key[0]) != NULL)
        padshape(c, g, key[0], x + kw / 2, y + kh / 2, D(g, 15), C_TXT, 255);
    else
        cv_text_c(c, g->tiny, x + kw / 2, y + D(g, 9), D(g, 12), key, C_TXT, 255);
    txt_w(c, g, g->body, x + kw + D(g, 16), y + D(g, 4), 18, w - kw - D(g, 16),
          what, C_SUB, 255);
}

void screen_help(Canvas *c, const Gfx *g, const Model *m)
{
    int x = D(g, M), y = D(g, 132);
    int colw = (c->w - D(g, M) * 2 - D(g, 40)) / 2;
    int rx = x + colw + D(g, 40);
    int cy = y + D(g, 96);
    char n[96];   /* was 64: the longest page caption is 54 chars plus the page
                   * number, and -Wformat-truncation proved it could be cut */

    screens_hot_begin();
    screens_background(c, g, m);
    topbar(c, g, m);

    txt(c, g, g->disp, x, y, 34, "How to use this player", C_TXT, 255);
    snprintf(n, sizeof(n), "Page %d of 4  ·  %s", m->help_page + 1,
             m->help_page == 1 ? "where the files go" :
             m->help_page == 2 ? "playing a film" :
             m->help_page == 3 ? "shapes, themes, and every way to drive them" :
                                 "every control, and where everything is");
    txt(c, g, g->tiny, x, y + D(g, 50), 15, n, C_MUTE, 255);

    if (m->help_page == 0) {
        /* left: the pad, in the pad's own order */
        card(c, g, x, cy, colw, D(g, 660), RAD);
        txt_t(c, g, g->tiny, x + D(g, 24), cy + D(g, 22), 12, "THE PAD",
              C_ACC, 255, 2.8f);
        {
            static const char *const k[] = {
                "X", "O", "T", "S", "L1", "R1", "OPTIONS",
                "L2", "R2", "UP", "DOWN", "LEFT", "RIGHT", "L3", "TOUCH"
            };
            static const char *const w[] = {
                "Play or pause. Open the framed card. Play the selected row.",
                "Back one screen. It never quits the player.",
                "Library from Home. Next track. On a film: fit, fill, stretch.",
                "Previous track, or search again. On a film: subtitles.",
                "Search the library. Hide the overlay. On Home: this page.",
                "Settings.",
                "Up next, where shuffle and repeat live. On a picture: slideshow.",
                "Page back through a long list.",
                "Page forward through a long list.",
                "Volume on the look and in Settings. Move a list otherwise.",
                "Volume, or the next row down.",
                "10 seconds back. Previous picture. Choose a Home card.",
                "10 seconds forward. Next picture. Page the list.",
                "Mute.",
                "Save the frame as a BMP beside the log."
            };
            int i;

            for (i = 0; i < 15; i++)
                help_row(c, g, k[i], w[i], x + D(g, 24),
                         cy + D(g, 60) + i * D(g, 38), colw - D(g, 48));
        }

        /* right: the screens, and what each one is for */
        card(c, g, rx, cy, colw, D(g, 660), RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "THE SCREENS",
              C_ACC, 255, 2.8f);
        {
            static const char *const k[] = {
                "Home", "Music", "Search", "Videos", "Pictures", "Up next",
                "Sources", "Settings"
            };
            static const char *const w[] = {
                "Three doors. The framed one opens with X.",
                "Every MP3 found, in artist, album, track order.",
                "Spell a name on the pad's own board, then play a match.",
                "MP4, MOV and M4V, played by the console's decoder.",
                "JPEG, PNG and BMP, full screen, left and right to step.",
                "The tracks after the one playing.",
                "Every place searched, and what was found there.",
                "Volume, the look, and the player's real state."
            };
            int i;

            for (i = 0; i < 8; i++) {
                int ry = cy + D(g, 60) + i * D(g, 62);

                txt(c, g, g->body, rx + D(g, 24), ry, 19, k[i], C_TXT, 255);
                txt_w(c, g, g->tiny, rx + D(g, 24), ry + D(g, 26), 15,
                      colw - D(g, 48), w[i], C_MUTE, 255);
            }
            txt(c, g, g->tiny, rx + D(g, 24), cy + D(g, 60) + 8 * D(g, 62),
                14, "Left and right on Home choose one of the three doors.",
                C_SUB, 255);
        }
    } else if (m->help_page == 3) {
        /* page four: the editor, and the ways in that are easy to miss */
        card(c, g, x, cy, colw, D(g, 556), RAD);
        txt_t(c, g, g->tiny, x + D(g, 24), cy + D(g, 22), 12, "THE THEME EDITOR",
              C_ACC, 255, 2.8f);
        {
            static const char *const k[] = {
                "Theme", "Stickers", "Presets", "Builds",
                "Layout", "Reset", "Apply to"
            };
            static const char *const w[] = {
                "Eight rooms, a color wheel, color drift, and the scope.",
                "Six stickers, their shape, motion and color; the stage shows the result.",
                "Twenty-nine ready looks, one press each, undoable.",
                "Four slots of your own; X saves or loads, Square empties.",
                "Three home layouts, four actions on any button, and the cursor.",
                "Triangle clears a page, L2 takes it back, Square resets one row.",
                "One build everywhere, or one per screen - Home, Music, Videos, Pictures, Settings."
            };
            int i;

            for (i = 0; i < 7; i++)
                help_row(c, g, k[i], w[i], x + D(g, 24),
                         cy + D(g, 60) + i * D(g, 46), colw - D(g, 48));
        }
        help_row(c, g, "Save stage",
                 "Freezes the six stickers into one new shape, named and kept.",
                 x + D(g, 24), cy + D(g, 386), colw - D(g, 48));
        help_row(c, g, "Custom",
                 "Every shape you saved, ready to place like any other.",
                 x + D(g, 24), cy + D(g, 432), colw - D(g, 48));
        txt(c, g, g->tiny, x + D(g, 24), cy + D(g, 506), 13,
            "The build lives in style.txt; settings live in config.ini.", C_MUTE, 255);
        txt(c, g, g->tiny, x + D(g, 24), cy + D(g, 528), 13,
            "Copy both to carry a look to another console.", C_MUTE, 255);

        card(c, g, rx, cy, colw, D(g, 536), RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "WAYS IN",
              C_ACC, 255, 2.8f);
        {
            static const char *const k[] = {
                "LEFT STICK", "RIGHT STICK", "TOUCHPAD", "KEYBOARD",
                "MOUSE", "L2 / L1", "TRIANGLE", "SQUARE", "HOME", "OPTIONS"
            };
            static const char *const w[] = {
                "The d-pad. Up and down rows, left and right values.",
                "Turns the focused value: room, hue, sticker, preset, size.",
                "A fresh shape on a sticker, or a fresh pick in a library.",
                "Arrows move, Enter opens, Backspace backs out. F1 help, F2 editor, M mute.",
                "Left click is X, right click is O. The pointer style is on Layout.",
                "Undo the last change, or page a long list while a list has focus.",
                "Reset the page you are on, or cycle a film's fit.",
                "Reset the focused row - one sticker, one value, never the rest.",
                "Three doors; left and right choose, X opens the framed one.",
                "Up next, where shuffle and repeat live, on any screen."
            };
            int i;

            for (i = 0; i < 10; i++)
                help_row(c, g, k[i], w[i], rx + D(g, 24),
                         cy + D(g, 56) + i * D(g, 38), colw - D(g, 48));
        }
        txt_w(c, g, g->tiny, rx + D(g, 24), cy + D(g, 446), 14, colw - D(g, 48),
              "Every one of these is saved as you go. Nothing here needs a restart.",
              C_MUTE, 255);
        txt(c, g, g->tiny, rx + D(g, 24), cy + D(g, 490), 13,
            "Triangle on this page is a page turn, not a reset.", C_MUTE, 255);
    } else if (m->help_page == 2) {
        /* page three: how a film behaves, which is where most of the manners are */
        card(c, g, x, cy, colw, D(g, 470), RAD);
        txt_t(c, g, g->tiny, x + D(g, 24), cy + D(g, 22), 12, "WHILE A FILM PLAYS",
              C_ACC, 255, 2.8f);
        {
            static const char *const w[] = {
                "The controls arrive with any button and leave after a few seconds, so the picture is the whole screen.",
                "X pauses and resumes. The bar says PAUSE or RESUME, and the time stops with it.",
                "Left and right jump 10 seconds and answer in the middle of the picture with the time you landed on.",
                "Up and down move the volume; the corner shows the dB while it moves.",
                "SQUARE shows subtitles from a .srt or .vtt file sitting beside the film, and cycles onto the next one.",
                "TRIANGLE changes the picture: fit, fill or stretch.",
                "Circle goes back to the list, and the film remembers where you were."
            };
            int i;

            for (i = 0; i < 7; i++)
                txt_w(c, g, g->body, x + D(g, 24), cy + D(g, 56) + i * D(g, 58),
                      18, colw - D(g, 48), w[i], i == 0 ? C_TXT : C_SUB, 255);
        }

        card(c, g, rx, cy, colw, D(g, 470), RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "WHEN IT ENDS",
              C_ACC, 255, 2.8f);
        {
            static const char *const w[] = {
                "The next film is offered in the corner and starts by itself in five seconds.",
                "X starts it now. Circle goes back to the list instead.",
                "Come back to a film and it resumes where you were, unless you were under five seconds in.",
                "A film that will not open says why on screen, in the words the decoder gave."
            };
            int i;

            for (i = 0; i < 4; i++)
                txt_w(c, g, g->body, rx + D(g, 24), cy + D(g, 60) + i * D(g, 80),
                      18, colw - D(g, 48), w[i], i == 0 ? C_TXT : C_SUB, 255);
        }
    } else {
        /* page two: the only thing that ever goes wrong - a file not there */
        card(c, g, x, cy, colw, D(g, 424), RAD);
        txt_t(c, g, g->tiny, x + D(g, 24), cy + D(g, 22), 12, "WHERE YOUR FILES GO",
              C_ACC, 255, 2.8f);
        {
            static const char *const k[] = { "Music", "Videos", "Pictures" };
            static const char *const w[] = {
                "Any folder under /data or on a USB drive. MP3.",
                "MP4, MOV or M4V, H.264 or HEVC. A .srt or .vtt beside it becomes subtitles.",
                "JPEG, PNG or BMP, any size up to 2560 x 1600."
            };
            int i;

            for (i = 0; i < 3; i++) {
                int ry = cy + D(g, 60) + i * D(g, 66);

                txt(c, g, g->body, x + D(g, 24), ry, 19, k[i], C_TXT, 255);
                txt_w(c, g, g->tiny, x + D(g, 24), ry + D(g, 26), 15,
                      colw - D(g, 48), w[i], C_MUTE, 255);
            }
        }
        txt(c, g, g->body, x + D(g, 24), cy + D(g, 276), 19,
            "Copy the files over FTP into /data,", C_SUB, 255);
        txt(c, g, g->body, x + D(g, 24), cy + D(g, 306), 19,
            "then press SQUARE on the screen you want them in.", C_SUB, 255);
        txt(c, g, g->tiny, x + D(g, 24), cy + D(g, 356), 15,
            "Nothing is copied or changed by the player itself.", C_MUTE, 255);

        card(c, g, rx, cy, colw, D(g, 424), RAD);
        txt_t(c, g, g->tiny, rx + D(g, 24), cy + D(g, 22), 12, "IF SOMETHING IS MISSING",
              C_ACC, 255, 2.8f);
        {
            static const char *const w[] = {
                "Press SQUARE on Music, Videos or Pictures to search again.",
                "Sources lists every place searched and whether it exists.",
                "A drive plugged in after launch needs that rescan.",
                "A film that stays black is a codec the console cannot decode.",
                "A photo that will not open is more than 2560 x 1600, or not JPEG, PNG or BMP."
            };
            int i;

            for (i = 0; i < 5; i++)
                txt_w(c, g, g->body, rx + D(g, 24),
                      cy + D(g, 60) + i * D(g, 62), 18, colw - D(g, 48),
                      w[i], C_SUB, 255);
        }
        /* Transparency, where the owner asked for it: in the manual, not in a
         * web page nobody opens. The same words are in docs/PRIVACY.md. */
        card(c, g, x, cy + D(g, 448), colw * 2 + D(g, 40), D(g, 300), RAD);
        txt_t(c, g, g->tiny, x + D(g, 24), cy + D(g, 470), 12,
              "WHAT THIS APP SENDS, AND WHEN", C_ACC, 255, 2.8f);
        {
            static const char *const w[] = {
                "Once per install: one anonymous message that this copy is in use - a random install id, the version, the firmware, and whether the console is a Pro.",
                "Nothing else. No name, no files, no library, no addresses, no log. It goes the first time the app runs, and never again: a marker on this console records that it was accepted, so a relaunch or a reinstall over itself does not count twice.",
                "Turn it off with [net] counting = 0 in config.ini, or leave [net] count_url empty for nothing to be sent at all.",
                "Updates are new packages you install yourself. The app never downloads or installs anything."
            };
            int i;

            for (i = 0; i < 4; i++)
                txt_w(c, g, g->tiny, x + D(g, 24),
                      cy + D(g, 500) + i * D(g, 56), 14,
                      colw * 2 + D(g, 40) - D(g, 48), w[i],
                      i == 0 ? C_SUB : C_MUTE, 255);
            {
                char st[96];

                snprintf(st, sizeof(st), "On this console: %s", usage_status());
                txt(c, g, g->tiny, x + D(g, 24), cy + D(g, 726), 13, st,
                    C_ACC, 255);
            }
        }

        {
            char line[200];

            snprintf(line, sizeof(line), "The log: %s",
                     g->log_path ? g->log_path : "not known");
            txt(c, g, g->tiny, rx + D(g, 24), cy + D(g, 352), 14, line, C_MUTE, 255);
            txt(c, g, g->tiny, rx + D(g, 24), cy + D(g, 390), 14,
                "It names every place and every file that would not open.", C_MUTE, 255);
        }
    }

    {
        static const char *const k[] = {"O", "L1", "R2"};
        static const char *const l[] = {"BACK", "PAGE", "PAGE"};

        bottom_bar(c, g, k, l, 3, NULL, NULL);
    }
}
