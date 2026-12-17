/* draw.c - software rasterizer: rects, rounded rects, gradients, text.
 * No SDL, no GPU: the same code fills a uint32 buffer on the console and in the
 * host renderer, so a frame here is the frame the console draws. */
#include "draw.h"

#include <math.h>
#include <string.h>

static inline uint32_t *at(Canvas *c, int x, int y)
{
    return &c->px[(size_t)y * c->w + x];
}

static inline int in_clip(Canvas *c, int x, int y)
{
    return x >= c->cx0 && x < c->cx1 && y >= c->cy0 && y < c->cy1;
}

void cv_init(Canvas *c, uint32_t *px, int w, int h)
{
    c->px = px;
    c->w = w;
    c->h = h;
    cv_clip_all(c);
}

void cv_clip(Canvas *c, int x, int y, int w, int h)
{
    c->cx0 = x < 0 ? 0 : x;
    c->cy0 = y < 0 ? 0 : y;
    c->cx1 = x + w > c->w ? c->w : x + w;
    c->cy1 = y + h > c->h ? c->h : y + h;
}

void cv_clip_all(Canvas *c)
{
    c->cx0 = c->cy0 = 0;
    c->cx1 = c->w;
    c->cy1 = c->h;
}

void cv_clear(Canvas *c, uint32_t rgb)
{
    int y, x;

    for (y = 0; y < c->h; y++)
        for (x = 0; x < c->w; x++)
            *at(c, x, y) = rgb;
}

void cv_blend(Canvas *c, int x, int y, uint32_t rgb, int a)
{
    uint32_t d, sr, sg, sb, dr, dg, db;

    if (a <= 0 || !in_clip(c, x, y))
        return;
    if (a >= 255) {
        *at(c, x, y) = rgb;
        return;
    }
    d = *at(c, x, y);
    {
        int da = (int)((d >> 24) & 255);
        int outa = a + da * (255 - a) / 255;

        /* Over a transparent canvas (the Now screen's overlay) the pixel is the
         * color it was drawn in, at that coverage: blending from black would
         * put a dark fringe around every glyph once the look is composited
         * underneath. */
        if (da == 0) {
            *at(c, x, y) = (rgb & 0x00FFFFFFu) | ((uint32_t)outa << 24);
            return;
        }
        sr = (rgb >> 16) & 255; sg = (rgb >> 8) & 255; sb = rgb & 255;
        dr = (d >> 16) & 255;   dg = (d >> 8) & 255;   db = d & 255;
        dr = (dr * (255 - a) + sr * a) / 255;
        dg = (dg * (255 - a) + sg * a) / 255;
        db = (db * (255 - a) + sb * a) / 255;
        *at(c, x, y) = ((uint32_t)outa << 24) | ((uint32_t)dr << 16) |
                       ((uint32_t)dg << 8) | (uint32_t)db;
    }
}

void cv_fill(Canvas *c, int x, int y, int w, int h, uint32_t rgb)
{
    cv_fill_a(c, x, y, w, h, rgb, 255);
}

void cv_fill_a(Canvas *c, int x, int y, int w, int h, uint32_t rgb, int a)
{
    int i, j, x0 = x, y0 = y, x1 = x + w, y1 = y + h;

    if (x0 < c->cx0) x0 = c->cx0;
    if (y0 < c->cy0) y0 = c->cy0;
    if (x1 > c->cx1) x1 = c->cx1;
    if (y1 > c->cy1) y1 = c->cy1;
    if (x1 <= x0 || y1 <= y0)
        return;
    if (a >= 255) {
        for (j = y0; j < y1; j++) {
            uint32_t *p = at(c, x0, j);
            for (i = x0; i < x1; i++)
                *p++ = rgb;
        }
        return;
    }
    for (j = y0; j < y1; j++) {
        uint32_t *p = at(c, x0, j);
        for (i = x0; i < x1; i++, p++) {
            uint32_t d = *p;
            int da = (int)((d >> 24) & 255);
            int dr = (d >> 16) & 255, dg = (d >> 8) & 255, db = d & 255;

            if (da == 0) {
                *p = (rgb & 0x00FFFFFFu) | ((uint32_t)a << 24);
                continue;
            }
            dr = (dr * (255 - a) + ((rgb >> 16) & 255) * a) / 255;
            dg = (dg * (255 - a) + ((rgb >> 8) & 255) * a) / 255;
            db = (db * (255 - a) + (rgb & 255) * a) / 255;
            *p = ((uint32_t)(a + da * (255 - a) / 255) << 24) |
                 ((uint32_t)dr << 16) | ((uint32_t)dg << 8) | (uint32_t)db;
        }
    }
}

void cv_vgrad(Canvas *c, int x, int y, int w, int h, uint32_t top, uint32_t bot, int a)
{
    int j;

    if (h <= 0)
        return;
    for (j = 0; j < h; j++) {
        uint32_t col = cv_mix(top, bot, (j * 255) / (h > 1 ? h - 1 : 1));

        cv_fill_a(c, x, y + j, w, 1, col, a);
    }
}

void cv_hline(Canvas *c, int x, int y, int w, uint32_t rgb, int a)
{
    cv_fill_a(c, x, y, w, 1, rgb, a);
}

void cv_rrect(Canvas *c, int x, int y, int w, int h, int r, uint32_t rgb, int a)
{
    cv_rrect_grad(c, x, y, w, h, r, rgb, rgb, a);
}

/* Rows through a rounded rect are easy: the middle of a row is solid, and only
 * the two columns at the edge need coverage. Doing it this way instead of one
 * distance test per pixel is the difference between a full-screen panel costing
 * 1.6 M sqrt() calls and costing a few hundred. */
void cv_rrect_grad(Canvas *c, int x, int y, int w, int h, int r,
                   uint32_t top, uint32_t bot, int a)
{
    int j;
    float hh, cy;

    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    hh = h / 2.0f;
    cy = y + hh;

    for (j = y; j < y + h; j++) {
        float dy = fabsf((j + 0.5f) - cy) - (hh - r);
        float inset;
        int i0, i1;
        uint32_t col;

        if (dy > r + 1)
            continue;
        col = cv_mix(top, bot, h > 1 ? ((j - y) * 255) / (h - 1) : 0);
        if (dy <= 0) {
            cv_fill_a(c, x, j, w, 1, col, a);
            continue;
        }
        inset = r - sqrtf(r * r - dy * dy);
        i0 = (int)ceilf(x + inset - 0.5f);
        i1 = (int)floorf(x + w - inset - 0.5f);
        if (i0 > x) {
            float cov = (x + inset) - i0;

            if (cov > 0) cv_blend(c, i0 - 1, j, col, (int)(a * (1 - cov)));
        }
        if (i1 < x + w - 1) {
            float cov = (x + w - inset) - i1;

            if (cov > 0) cv_blend(c, i1 + 1, j, col, (int)(a * (1 - cov)));
        }
        if (i1 >= i0)
            cv_fill_a(c, i0, j, i1 - i0 + 1, 1, col, a);
    }
}

void cv_rrect_line(Canvas *c, int x, int y, int w, int h, int r, uint32_t rgb, int a)
{
    /* four straight edges plus four quarter-circle corners: exact at 1 px and
     * cheap, which matters when every card carries a lit lip */
    int k;

    if (w <= 0 || h <= 0)
        return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    cv_hline(c, x + r, y, w - 2 * r, rgb, a);
    cv_hline(c, x + r, y + h - 1, w - 2 * r, rgb, a);
    cv_fill_a(c, x, y + r, 1, h - 2 * r, rgb, a);
    cv_fill_a(c, x + w - 1, y + r, 1, h - 2 * r, rgb, a);
    for (k = 0; k < r; k++) {
        float d0, d1, cov;
        int i;

        /* corner row k: how far in the arc sits */
        d0 = (float)(r - 1 - k) + 0.5f;
        d1 = sqrtf((float)(r * r) - d0 * d0);
        i = (int)(r - d1);
        cov = d1 - floorf(d1);
        cv_blend(c, x + i, y + k, rgb, (int)(a * cov));
        cv_blend(c, x + w - 1 - i, y + k, rgb, (int)(a * cov));
        cv_blend(c, x + i, y + h - 1 - k, rgb, (int)(a * cov));
        cv_blend(c, x + w - 1 - i, y + h - 1 - k, rgb, (int)(a * cov));
        if (i > 0)
            cv_blend(c, x + i - 1, y + k, rgb, (int)(a * (1 - cov) * 0.5f));
    }
}

void cv_circle(Canvas *c, int cx, int cy, int r, uint32_t rgb, int a)
{
    int i, j;

    for (j = cy - r - 1; j <= cy + r + 1; j++) {
        for (i = cx - r - 1; i <= cx + r + 1; i++) {
            float dx = (i + 0.5f) - cx, dy = (j + 0.5f) - cy;
            float d = sqrtf(dx * dx + dy * dy) - r;
            float cov = 0.5f - d;

            if (cov <= 0.002f) continue;
            if (cov > 1) cov = 1;
            cv_blend(c, i, j, rgb, (int)(a * cov));
        }
    }
}

void cv_ring(Canvas *c, int cx, int cy, int r, int thick, uint32_t rgb, int a)
{
    int i, j;
    int r0 = r - thick / 2, r1 = r + thick / 2;

    for (j = cy - r1 - 1; j <= cy + r1 + 1; j++) {
        for (i = cx - r1 - 1; i <= cx + r1 + 1; i++) {
            float dx = (i + 0.5f) - cx, dy = (j + 0.5f) - cy;
            float d = sqrtf(dx * dx + dy * dy);
            float cov;

            /* A ring was a disc until v189: the inner-edge coverage was
             * r0 + 0.5 - d, which rises as d falls, so the middle filled in
             * and every Circle emblem rendered as a blob. Coverage now ramps
             * from 0 at r0 - 0.5 to 1 at r0 + 0.5, and out again past r1. */
            if (d >= r1 + 0.5f || d <= r0 - 0.5f)
                continue;
            cov = 1.0f;
            if (d > r1 - 0.5f)
                cov = r1 + 0.5f - d;
            else if (d < r0 + 0.5f)
                cov = d - (r0 - 0.5f);
            if (cov <= 0.002f) continue;
            if (cov > 1) cov = 1;
            cv_blend(c, i, j, rgb, (int)(a * cov));
        }
    }
}

void cv_soft_dot(Canvas *c, int cx, int cy, int r, uint32_t rgb, int a)
{
    int i, j;
    float rr = (float)(r * r);

    for (j = cy - r; j <= cy + r; j++) {
        for (i = cx - r; i <= cx + r; i++) {
            float dx = i - cx, dy = j - cy;
            float d2 = dx * dx + dy * dy;
            float f;

            if (d2 > rr) continue;
            f = 1.0f - d2 / rr;
            cv_blend(c, i, j, rgb, (int)(a * f * f));
        }
    }
}

uint32_t cv_mix(uint32_t a, uint32_t b, int t)
{
    int ar = (a >> 16) & 255, ag = (a >> 8) & 255, ab = a & 255;
    int br = (b >> 16) & 255, bg = (b >> 8) & 255, bb = b & 255;

    if (t < 0) t = 0;
    if (t > 255) t = 255;
    return RGB(ar + (br - ar) * t / 255,
               ag + (bg - ag) * t / 255,
               ab + (bb - ab) * t / 255);
}

uint32_t cv_scale(uint32_t c, int t)
{
    return cv_mix(RGB(0, 0, 0), c, t);
}

/* ---- text ---------------------------------------------------------------- */

static float sample_alpha(const Font *f, float x, float y)
{
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    float fx = x - x0, fy = y - y0;
    float a00, a10, a01, a11;

    if (x0 < 0 || y0 < 0 || x0 + 1 >= f->aw || y0 + 1 >= f->ah)
        return 0;
    if (x0 + 1 >= f->aw) fx = 0;
    if (y0 + 1 >= f->ah) fy = 0;
    a00 = f->alpha[(size_t)y0 * f->aw + x0];
    a10 = f->alpha[(size_t)y0 * f->aw + x0 + 1];
    a01 = f->alpha[(size_t)(y0 + 1) * f->aw + x0];
    a11 = f->alpha[(size_t)(y0 + 1) * f->aw + x0 + 1];
    return (a00 * (1 - fx) + a10 * fx) * (1 - fy) +
           (a01 * (1 - fx) + a11 * fx) * fy;
}

void cv_text_t(Canvas *c, const Font *f, int x, int y, int px, const char *s,
               uint32_t rgb, int a, int track)
{
    float sc = (float)px / f->base_h;
    int baseline = y + (int)(f->ascent * sc + 0.5f);
    float pen = (float)x;

    if (a <= 0 || !s)
        return;
    for (; *s; s++) {
        int code = (unsigned char)*s;

        if (code < f->first || code >= f->first + f->count) {
            pen += px * 0.5f;
            continue;
        }
        {
            const Glyph *g = &f->g[code - f->first];
            int gw = (int)(g->w * sc + 0.5f);
            int gh = (int)(g->h * sc + 0.5f);
            int gx = (int)(pen + 0.5f);
            int gy = baseline + (int)(g->oy * sc + 0.5f);
            int i, j;

            for (j = 0; j < gh; j++) {
                for (i = 0; i < gw; i++) {
                    float al = 0;
                    int oy, ox;

                    /* four samples per destination pixel: at the sizes this
                     * UI uses, one bilinear tap thickens or drops stems. The
                     * samples also stay inside the glyph's own rect, so the
                     * gap between atlas entries can never bleed in.
                     *
                     * At one atlas pixel per device pixel the atlas is already
                     * the antialiased shape, so the four taps all land on the
                     * same texel and cost four times as much for the same
                     * answer: one tap is exact there. */
                    if (sc >= 0.99f) {
                        al = sample_alpha(f, g->x + i, g->y + j);
                    } else {
                        for (oy = 0; oy < 2; oy++) {
                            for (ox = 0; ox < 2; ox++) {
                                float sx = g->x + (i + 0.25f + ox * 0.5f) / sc - 0.5f;
                                float sy = g->y + (j + 0.25f + oy * 0.5f) / sc - 0.5f;

                                if (sx < g->x) sx = g->x;
                                if (sy < g->y) sy = g->y;
                                if (sx > g->x + g->w - 1) sx = g->x + g->w - 1;
                                if (sy > g->y + g->h - 1) sy = g->y + g->h - 1;
                                al += sample_alpha(f, sx, sy);
                            }
                        }
                        al *= 0.25f;
                    }
                    if (al <= 0.5f) continue;
                    {
                        int aa = (int)(al * a / 255.0f);

                        if (aa > 0)
                            cv_blend(c, gx + i, gy + j, rgb, aa);
                    }
                }
            }
            pen += g->adv * sc + track;
        }
    }
}

void cv_text(Canvas *c, const Font *f, int x, int y, int px, const char *s,
             uint32_t rgb, int a)
{
    cv_text_t(c, f, x, y, px, s, rgb, a, 0);
}

int cv_text_w_t(const Font *f, int px, const char *s, int track)
{
    float sc = (float)px / f->base_h;
    float w = 0;

    for (; s && *s; s++) {
        int code = (unsigned char)*s;

        if (code < f->first || code >= f->first + f->count) {
            w += px * 0.5f;
            continue;
        }
        w += f->g[code - f->first].adv * sc + track;
    }
    return (int)(w + 0.5f);
}

int cv_text_w(const Font *f, int px, const char *s)
{
    return cv_text_w_t(f, px, s, 0);
}

void cv_text_c(Canvas *c, const Font *f, int cx, int y, int px, const char *s,
               uint32_t rgb, int a)
{
    cv_text(c, f, cx - cv_text_w(f, px, s) / 2, y, px, s, rgb, a);
}

void cv_text_r(Canvas *c, const Font *f, int rx, int y, int px, const char *s,
               uint32_t rgb, int a)
{
    cv_text(c, f, rx - cv_text_w(f, px, s), y, px, s, rgb, a);
}

void cv_text_ellipsis(Canvas *c, const Font *f, int x, int y, int px, int maxw,
                      const char *s, uint32_t rgb, int a)
{
    char buf[256];
    size_t n;

    if (cv_text_w(f, px, s) <= maxw) {
        cv_text(c, f, x, y, px, s, rgb, a);
        return;
    }
    n = strlen(s);
    if (n > sizeof(buf) - 4)
        n = sizeof(buf) - 4;
    memcpy(buf, s, n);
    buf[n] = 0;
    while (n > 1 && cv_text_w(f, px, buf) > maxw - cv_text_w(f, px, "...")) {
        buf[--n] = 0;
    }
    strcat(buf, "...");
    cv_text(c, f, x, y, px, buf, rgb, a);
}
