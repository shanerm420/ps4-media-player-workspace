/* vis_art.c - the painted visualizations.
 *
 * The simple looks in ui.c are built from rectangles, which is fine for a bar
 * graph and wrong for a wave, a flag or a body: the console's software renderer
 * has no shapes, so every curve ends up as a staircase. These looks are painted
 * into a pixel canvas instead - one buffer, real alpha, real edges - and handed
 * to the renderer as a single texture. On the console that is both smoother and
 * cheaper than the thousands of little fills it replaces.
 */

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>
#include <SDL2/SDL.h>

#include "vis_art.h"
#include <stdlib.h>
#include "gpu_vis.h"
#include "appcfg.h"
#include "applog.h"
#include "ps_mark.h"
#include "stb_image.h"

/* The look's settings live in config.ini (see src/appcfg.c for the defaults
 * and ranges); the quality ladder reports through the one log. */

#define ART_PI 3.14159265358979

static double band_at(const UiModel *m, double u);
static double band_group(const UiModel *m, double lo, double hi);
static double band_hit(const UiModel *m, double lo, double hi);
static double band_lin(const float *v, double u);
static double bkm_clamp(double v, double lo, double hi);
static double wave_at(const UiModel *m, double u);
static void   art_col(double v, int *r, int *g, int *b);

/* ------------------------------------------------------------------ canvas -- */

typedef struct {
    unsigned char *p;         /* r,g,b,a per pixel (ABGR8888 in memory) */
    int            w, h;
} Cv;

static void cv_ell_soft(Cv *c, double cx, double cy, double rx, double ry,
                        int r, int g, int b, int a);

static unsigned char *cv_alloc(int w, int h)
{
    return (unsigned char *)malloc((size_t)w * (size_t)h * 4);
}

/* The canvas is kept between frames. Allocating a few megabytes every frame
 * was pointless work at best, and at worst it is what a heap that is already
 * fragmented needs least. */
static unsigned char *s_cv;
static size_t         s_cv_cap;
static size_t         s_cv_peak;

size_t vis_art_mem_peak(void)
{
    return s_cv_peak;
}

static unsigned char *cv_get(int w, int h)
{
    size_t need = (size_t)w * (size_t)h * 4;

    if (!s_cv || s_cv_cap < need) {
        free(s_cv);
        s_cv = cv_alloc(w, h);
        s_cv_cap = s_cv ? need : 0;
        if (s_cv_cap > s_cv_peak)
            s_cv_peak = s_cv_cap;      /* the paint buffer is the app's biggest
                                        * allocation, so its high-water mark is
                                        * the number worth reporting */
    }
    return s_cv;
}

/* Opaque write with no blending and no coverage maths: the hot loops - water,
 * cloth, the LED wall - write a million of these a frame. */
static void cv_put(Cv *c, int x, int y, int r, int g, int b)
{
    unsigned char *q;

    if (x < 0 || y < 0 || x >= c->w || y >= c->h)
        return;
    q = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4;
    q[0] = (unsigned char)(r < 0 ? 0 : r > 255 ? 255 : r);
    q[1] = (unsigned char)(g < 0 ? 0 : g > 255 ? 255 : g);
    q[2] = (unsigned char)(b < 0 ? 0 : b > 255 ? 255 : b);
    q[3] = 255;
}

/* A table sine. Every painted look calls sine per pixel - the water twice, the
 * cloth once, the floor mirror once - and the libm call was the single largest
 * cost in all of them. 4096 entries is far more resolution than a 1080p frame
 * can show. */
static float s_sin[4096];
static int   s_sin_ready;

static void sin_build(void)
{
    int i;

    for (i = 0; i < 4096; i++)
        s_sin[i] = (float)sin((double)i * 6.283185307179586 / 4096.0);
    s_sin_ready = 1;
}

static double fsind(double a)
{
    int i;

    if (!s_sin_ready)
        sin_build();
    i = (int)(a * 651.8986469044033);          /* 4096 / 2pi */
    return (double)s_sin[i & 4095];
}

static double fcosd(double a)
{
    return fsind(a + 1.5707963267948966);
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

/* A projected point can land thousands of pixels off the canvas, and a polygon
 * with one corner behind the eye used to be walked row by row across that whole
 * off-screen extent - the row loop and the line's bounding box both did, which
 * is where the first 3D build spent 350 ms a frame. Everything is clamped to
 * the canvas before it is walked, and a wild coordinate is brought into range
 * before the cast so the clamp itself cannot overflow. */
static int cv_i(double v)
{
    if (!(v == v))
        return 0;                        /* NaN */
    if (v >  1000000.0) return  1000000;
    if (v < -1000000.0) return -1000000;
    return (int)v;
}

static void cv_set(Cv *c, int x, int y, int r, int g, int b, int a)
{
    unsigned char *q;

    if (!c->p || x < 0 || y < 0 || x >= c->w || y >= c->h || a <= 0)
        return;
    q = c->p + ((size_t)y * c->w + x) * 4;
    if (a >= 255) {
        q[0] = (unsigned char)clampi(r, 0, 255);
        q[1] = (unsigned char)clampi(g, 0, 255);
        q[2] = (unsigned char)clampi(b, 0, 255);
        q[3] = 255;
        return;
    }
    q[0] = (unsigned char)((r * a + q[0] * (255 - a)) / 255);
    q[1] = (unsigned char)((g * a + q[1] * (255 - a)) / 255);
    q[2] = (unsigned char)((b * a + q[2] * (255 - a)) / 255);
    q[3] = 255;
}

/* Additive light: adds to the frame instead of covering it.
 *
 * Everything in the club's air is additive - beam cores, the glow round a
 * laser, flecks off the mirror ball, dust - because two crossing beams have to
 * be brighter where they cross, and src-over can only paint the second one over
 * the first. Nothing outside the club calls this, so no other look changes. */
static void cv_add(Cv *c, int x, int y, int r, int g, int b, int a)
{
    unsigned char *q;
    unsigned dr, dg, db;
    int      vr, vg, vb;

    if (!c->p || x < 0 || y < 0 || x >= c->w || y >= c->h || a <= 0)
        return;
    if (a > 255)
        a = 255;
    /* What a pixel gains does not depend on the pixel: these three products
     * divide by 255 for every write, and the club's air alone writes a million
     * and a half of them a frame. Worked out once per call instead - the same
     * integers, so the picture cannot move. */
    dr = (unsigned)((r * a) / 255);
    dg = (unsigned)((g * a) / 255);
    db = (unsigned)((b * a) / 255);
    q = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4;
    vr = (int)q[0] + (int)dr;
    vg = (int)q[1] + (int)dg;
    vb = (int)q[2] + (int)db;
    q[0] = (unsigned char)(vr < 0 ? 0 : vr > 255 ? 255 : vr);
    q[1] = (unsigned char)(vg < 0 ? 0 : vg > 255 ? 255 : vg);
    q[2] = (unsigned char)(vb < 0 ? 0 : vb > 255 ? 255 : vb);
}

/* An additive beam sheet: a quad filled by scanline.
 *
 * This is the primitive the club's whole atmosphere is built from - a beam is
 * three of these at widening widths and falling strength, a laser core is one
 * at a couple of pixels. It is a *quad* and not a capsule on purpose: the
 * capsule version needs a square root per pixel for its round ends, and at
 * forty beams a frame that alone measured twelve milliseconds. A beam of light
 * in smoke does not need a round end; it needs an edge you cannot see, which
 * the two one-pixel feathers below give it. The far end is faded so a beam
 * thins as it travels instead of stopping dead at the floor. */
static void cv_beam_add(Cv *c, double x0, double y0, double x1, double y1,
                        double hw0, double hw1, int r, int g, int b, int a)
{
    double xs[4], ys[4], miny, maxy, invh;
    int    y, i, y_lo, y_hi;

    if (!c->p || a <= 0)
        return;
    xs[0] = x0 - hw0; ys[0] = y0;
    xs[1] = x0 + hw0; ys[1] = y0;
    xs[2] = x1 + hw1; ys[2] = y1;
    xs[3] = x1 - hw1; ys[3] = y1;

    miny = ys[0]; maxy = ys[0];
    for (i = 1; i < 4; i++) {
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    invh = maxy > miny ? 1.0 / (maxy - miny) : 0.0;
    y_lo = cv_i(miny);
    y_hi = cv_i(maxy) + 1;
    if (y_lo < 0) y_lo = 0;
    if (y_hi > c->h) y_hi = c->h;

    for (y = y_lo; y < y_hi; y++) {
        double yy = (double)y + 0.5, lo = 1e9, hi = -1e9, aa, inv;
        int    x_lo, x_hi, x;

        for (i = 0; i < 4; i++) {
            int    j  = (i + 1) & 3;
            double ay2 = ys[i], by2 = ys[j];

            if ((ay2 <= yy && by2 > yy) || (by2 <= yy && ay2 > yy)) {
                double t  = (yy - ay2) / (by2 - ay2);
                double xx = xs[i] + (xs[j] - xs[i]) * t;

                if (xx < lo) lo = xx;
                if (xx > hi) hi = xx;
            }
        }
        if (hi - lo < 0.6)
            continue;
        aa = (double)a * (1.0 - 0.45 * (yy - miny) * invh);
        if (aa < 1.0)
            continue;
        /* Across the beam it falls off toward both edges. Without this a beam
         * is a translucent rectangle with two visible sides - which is exactly
         * what it looked like - and with it the same pixels read as light. */
        inv = 1.0 / (hi - lo);
        x_lo = cv_i(lo);
        x_hi = cv_i(hi) + 1;
        if (x_lo < 0) x_lo = 0;
        if (x_hi > c->w) x_hi = c->w;
        for (x = x_lo; x < x_hi; x++) {
            double u  = ((double)x + 0.5 - lo) * inv;
            double prof = 1.0 - fabs(u * 2.0 - 1.0);

            if (prof <= 0.02)
                continue;
            cv_add(c, x, y, r, g, b, (int)(aa * prof * 1.45));
        }
    }
}

static void cv_fill(Cv *c, int r, int g, int b)
{
    int i, n;

    if (!c->p)
        return;
    n = c->w * c->h;
    for (i = 0; i < n; i++) {
        c->p[i * 4 + 0] = (unsigned char)clampi(r, 0, 255);
        c->p[i * 4 + 1] = (unsigned char)clampi(g, 0, 255);
        c->p[i * 4 + 2] = (unsigned char)clampi(b, 0, 255);
        c->p[i * 4 + 3] = 255;
    }
}

static void cv_vgrad(Cv *c, int x, int y, int w, int h,
                     int r0, int g0, int b0, int r1, int g1, int b1)
{
    int j, i;

    for (j = 0; j < h; j++) {
        double u = h > 1 ? (double)j / (double)(h - 1) : 0.0;
        int cr = (int)(r0 + (r1 - r0) * u);
        int cg = (int)(g0 + (g1 - g0) * u);
        int cb = (int)(b0 + (b1 - b0) * u);

        for (i = 0; i < w; i++)
            cv_set(c, x + i, y + j, cr, cg, cb, 255);
    }
}

static void cv_rect(Cv *c, int x, int y, int w, int h, int r, int g, int b, int a)
{
    int i, j;

    for (j = 0; j < h; j++)
        for (i = 0; i < w; i++)
            cv_set(c, x + i, y + j, r, g, b, a);
}

/* soft round falloff: haze, lamps, bloom, and the light a body throws on a floor */
/* One block of a soft stamp, written the way the shape loops actually use it.
 *
 * cv_soft alone used to account for two thirds of every cv_set call in a Rave
 * frame - 161 million in sixty frames - because a stamp called it once per
 * pixel of the block, and each of those calls re-tested the bounds, re-clamped
 * the three colour channels and then threw the colour away. This does the
 * bounds test once for the whole block and the clamp once per stamp, and writes
 * row by row through a pointer. The arithmetic is cv_set's, digit for digit, so
 * the picture cannot move; anything that is not wholly inside the canvas still
 * goes through cv_set so clipping behaves exactly as it did. */
static inline void cv_blk(Cv *c, int x, int y, int block,
                          int r, int g, int b, int al)
{
    int by, bx;
    int xe = x + block, ye = y + block;

    if (x >= 0 && y >= 0 && xe <= c->w && ye <= c->h) {
        if (al >= 255) {
            uint32_t v = (uint32_t)r | ((uint32_t)g << 8)
                       | ((uint32_t)b << 16) | 0xFF000000u;

            for (by = y; by < ye; by++) {
                unsigned char *q = c->p + ((size_t)by * (size_t)c->w + x) * 4;

                for (bx = 0; bx < block; bx++, q += 4)
                    *(uint32_t *)q = v;
            }
        } else {
            for (by = y; by < ye; by++) {
                unsigned char *q = c->p + ((size_t)by * (size_t)c->w + x) * 4;

                const int ia = 255 - al;

                for (bx = 0; bx < block; bx++, q += 4) {
                    uint32_t v0, v1;
                    int      dr, dg, db;

                    memcpy(&v0, q, 4);
                    dr = (int)(v0 & 0xFFu);
                    dg = (int)((v0 >> 8) & 0xFFu);
                    db = (int)((v0 >> 16) & 0xFFu);
                    v1 = (uint32_t)((r * al + dr * ia) / 255)
                       | ((uint32_t)((g * al + dg * ia) / 255) << 8)
                       | ((uint32_t)((b * al + db * ia) / 255) << 16)
                       | 0xFF000000u;
                    memcpy(q, &v1, 4);
                }
            }
        }
        return;
    }

    for (by = 0; by < block; by++)
        for (bx = 0; bx < block; bx++)
            cv_set(c, x + bx, y + by, r, g, b, al);
}

static void cv_soft(Cv *c, double cx, double cy, double rad,
                    int r, int g, int b, int a)
{
    int x, y, block = 1;

    /* A wide falloff is smooth by nature, so it is computed on a coarse grid
     * and stamped: at full resolution a big haze would otherwise cost more
     * than the rest of the frame put together. */
    if (rad > 170.0)
        block = 4;
    else if (rad > 90.0)
        block = 3;
    else if (rad > 34.0)
        block = 2;

    r = clampi(r, 0, 255);
    g = clampi(g, 0, 255);
    b = clampi(b, 0, 255);

    int y_lo = cv_i(cy - rad), y_hi = cv_i(cy + rad);
    int x_lo = cv_i(cx - rad), x_hi = cv_i(cx + rad);

    if (y_lo < -4) y_lo = -4;
    if (x_lo < -4) x_lo = -4;
    if (y_hi > c->h + 4) y_hi = c->h + 4;
    if (x_hi > c->w + 4) x_hi = c->w + 4;
    for (y = y_lo; y <= y_hi; y += block) {
        for (x = x_lo; x <= x_hi; x += block) {
            double dx = (x + block * 0.5 - cx) / rad;
            double dy = (y + block * 0.5 - cy) / rad;
            double d = dx * dx + dy * dy;
            int    al;

            if (d >= 1.0)
                continue;
            d = 1.0 - sqrt(d);
            al = (int)(a * d * d);
            if (al <= 1)
                continue;
            cv_blk(c, x, y, block, r, g, b, al);
        }
    }
}

/* a shaded sphere: body color under a light from the upper left */
static void cv_ball(Cv *c, double cx, double cy, double rad,
                    int br, int bg, int bl, int lr, int lg, int lb)
{
    int x, y;

    if (rad < 0.6)
        return;
    for (y = (int)(cy - rad - 1); y <= (int)(cy + rad + 1); y++) {
        for (x = (int)(cx - rad - 1); x <= (int)(cx + rad + 1); x++) {
            double dx = (x + 0.5 - cx) / rad, dy = (y + 0.5 - cy) / rad;
            double d2 = dx * dx + dy * dy, d, lam, sh, spec, cov;

            if (d2 > 1.4)
                continue;
            d = sqrt(d2);
            cov = (1.0 - d) * rad + 0.6;
            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            if (d2 > 1.0)
                d2 = 1.0;
            lam = (-dx * 0.50) + (-dy * 0.62) + sqrt(1.0 - d2) * 0.62;
            if (lam < 0.0)
                lam = 0.0;
            sh = 0.24 + 0.76 * lam;
            spec = pow(lam, 14.0);
            cv_set(c, x, y,
                   (int)(br * sh + lr * spec),
                   (int)(bg * sh + lg * spec),
                   (int)(bl * sh + lb * spec),
                   (int)(255 * cov));
        }
    }
}

static void cv_ring(Cv *c, double cx, double cy, double rad, double thick,
                    int r, int g, int b, int a)
{
    int x, y;
    double outer = rad + thick / 2.0 + 1.0;

    for (y = (int)(cy - outer); y <= (int)(cy + outer); y++) {
        for (x = (int)(cx - outer); x <= (int)(cx + outer); x++) {
            double dx = x + 0.5 - cx, dy = y + 0.5 - cy;
            double d = sqrt(dx * dx + dy * dy);
            double cov = thick / 2.0 + 0.6 - fabs(d - rad);

            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            cv_set(c, x, y, r, g, b, (int)(a * cov));
        }
    }
}

static void cv_line(Cv *c, double x0, double y0, double x1, double y1,
                    double thick, int r, int g, int b, int a)
{
    double half = thick / 2.0;
    double vx = x1 - x0, vy = y1 - y0;
    double len2 = vx * vx + vy * vy;
    double inv2 = len2 > 0.0001 ? 1.0 / len2 : 0.0;
    int    x, y;

    if (thick <= 0.0 || a <= 0)
        return;

    /* The scan follows the line instead of boxing it.
     *
     * This used to walk the whole bounding rectangle of the segment and ask,
     * per pixel, whether it was inside the line. For a diagonal that rectangle
     * is the entire canvas, so one edge cost a quarter of a million square
     * roots - and with four thousand edges a frame that was most of the frame
     * time. Walking the long axis and stepping across the line only as far as
     * its own width reaches touches the pixels that can possibly be lit, which
     * is the band plus the two round ends. The coverage maths is unchanged, so
     * the edges are exactly as smooth as they were. */
    if (fabs(vx) >= fabs(vy)) {
        double slope = vx != 0.0 ? vy / vx : 0.0;
        double dyh   = half * sqrt(1.0 + slope * slope) + 1.0;
        int    lo = cv_i((x0 < x1 ? x0 : x1) - half - 2.0);
        int    hi = cv_i((x0 > x1 ? x0 : x1) + half + 2.0);

        if (lo < 0) lo = 0;
        if (hi > c->w - 1) hi = c->w - 1;
        for (x = lo; x <= hi; x++) {
            double xc = x + 0.5;
            double t  = vx != 0.0 ? (xc - x0) / vx : 0.0;
            double yc;
            int    y_lo, y_hi;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            yc   = y0 + vy * t;
            y_lo = cv_i(yc - dyh - 1.0);
            y_hi = cv_i(yc + dyh + 1.0);
            if (y_lo < 0) y_lo = 0;
            if (y_hi > c->h - 1) y_hi = c->h - 1;
            for (y = y_lo; y <= y_hi; y++) {
                double px_ = xc - x0, py_ = y + 0.5 - y0;
                double u = (px_ * vx + py_ * vy) * inv2;
                double ax, ay, d, cov;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px_ - vx * u;
                ay = py_ - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                cov = half + 0.6 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                cv_set(c, x, y, r, g, b, (int)(a * cov));
            }
        }
    } else {
        double slope = vy != 0.0 ? vx / vy : 0.0;
        double dxh   = half * sqrt(1.0 + slope * slope) + 1.0;
        int    lo = cv_i((y0 < y1 ? y0 : y1) - half - 2.0);
        int    hi = cv_i((y0 > y1 ? y0 : y1) + half + 2.0);

        if (lo < 0) lo = 0;
        if (hi > c->h - 1) hi = c->h - 1;
        for (y = lo; y <= hi; y++) {
            double yc = y + 0.5;
            double t  = vy != 0.0 ? (yc - y0) / vy : 0.0;
            double xc;
            int    x_lo, x_hi;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            xc   = x0 + vx * t;
            x_lo = cv_i(xc - dxh - 1.0);
            x_hi = cv_i(xc + dxh + 1.0);
            if (x_lo < 0) x_lo = 0;
            if (x_hi > c->w - 1) x_hi = c->w - 1;
            for (x = x_lo; x <= x_hi; x++) {
                double px_ = x + 0.5 - x0, py_ = yc - y0;
                double u = (px_ * vx + py_ * vy) * inv2;
                double ax, ay, d, cov;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px_ - vx * u;
                ay = py_ - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                cov = half + 0.6 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                cv_set(c, x, y, r, g, b, (int)(a * cov));
            }
        }
    }
}

/* A limb that changes thickness along its length: wide at the shoulder, narrow
 * at the wrist. This single primitive is what stopped every figure looking
 * like sticks pushed together. */
static void cv_taper(Cv *c, double x0, double y0, double x1, double y1,
                     double w0, double w1, int r, int g, int b, int a)
{
    double vx = x1 - x0, vy = y1 - y0;
    double len2 = vx * vx + vy * vy;
    double inv2 = len2 > 0.0001 ? 1.0 / len2 : 0.0;
    double maxr = (w0 > w1 ? w0 : w1) + 2.0;
    int    x, y;

    if (a <= 0 || maxr <= 0.0)
        return;

    /* Swept along the long axis for the same reason as cv_line: the old
     * rectangle scan paid for the empty corners of every limb. */
    if (fabs(vx) >= fabs(vy)) {
        int lo = cv_i((x0 < x1 ? x0 : x1) - maxr);
        int hi = cv_i((x0 > x1 ? x0 : x1) + maxr);

        if (lo < 0) lo = 0;
        if (hi > c->w - 1) hi = c->w - 1;
        for (x = lo; x <= hi; x++) {
            double xc = x + 0.5;
            double t  = vx != 0.0 ? (xc - x0) / vx : 0.0;
            double rad, yc, dyh;
            int    y_lo, y_hi;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            rad = w0 + (w1 - w0) * t;
            yc  = y0 + vy * t;
            dyh = rad * (1.0 + fabs(vy / (vx != 0.0 ? vx : 1.0))) + 2.0;
            y_lo = cv_i(yc - dyh);
            y_hi = cv_i(yc + dyh);
            if (y_lo < 0) y_lo = 0;
            if (y_hi > c->h - 1) y_hi = c->h - 1;
            for (y = y_lo; y <= y_hi; y++) {
                double px_ = xc - x0, py_ = y + 0.5 - y0;
                double u = (px_ * vx + py_ * vy) * inv2;
                double ax, ay, d, rr, cov;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px_ - vx * u;
                ay = py_ - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                rr = w0 + (w1 - w0) * u;
                cov = rr + 0.7 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                cv_set(c, x, y, r, g, b, (int)(a * cov));
            }
        }
    } else {
        int lo = cv_i((y0 < y1 ? y0 : y1) - maxr);
        int hi = cv_i((y0 > y1 ? y0 : y1) + maxr);

        if (lo < 0) lo = 0;
        if (hi > c->h - 1) hi = c->h - 1;
        for (y = lo; y <= hi; y++) {
            double yc = y + 0.5;
            double t  = vy != 0.0 ? (yc - y0) / vy : 0.0;
            double rad, xc, dxh;
            int    x_lo, x_hi;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            rad = w0 + (w1 - w0) * t;
            xc  = x0 + vx * t;
            dxh = rad * (1.0 + fabs(vx / (vy != 0.0 ? vy : 1.0))) + 2.0;
            x_lo = cv_i(xc - dxh);
            x_hi = cv_i(xc + dxh);
            if (x_lo < 0) x_lo = 0;
            if (x_hi > c->w - 1) x_hi = c->w - 1;
            for (x = x_lo; x <= x_hi; x++) {
                double px_ = x + 0.5 - x0, py_ = yc - y0;
                double u = (px_ * vx + py_ * vy) * inv2;
                double ax, ay, d, rr, cov;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px_ - vx * u;
                ay = py_ - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                rr = w0 + (w1 - w0) * u;
                cov = rr + 0.7 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                cv_set(c, x, y, r, g, b, (int)(a * cov));
            }
        }
    }
}

/* filled polygon with edge coverage, for cloth, sails, stars and hair */
static void cv_poly(Cv *c, const double *xs, const double *ys, int n,
                    int r, int g, int b, int a)
{
    double miny = ys[0], maxy = ys[0];
    double xc[32];
    int y, i;

    for (i = 1; i < n; i++) {
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    {
    int y_lo = cv_i(miny), y_hi = cv_i(maxy) + 1;

    if (y_lo < 0) y_lo = 0;
    if (y_hi > c->h) y_hi = c->h;
    for (y = y_lo; y < y_hi; y++) {
        int nc = 0, k;

        for (i = 0; i < n; i++) {
            int    j = (i + 1) % n;
            double yy = y + 0.5;

            if ((ys[i] <= yy && ys[j] > yy) || (ys[j] <= yy && ys[i] > yy)) {
                double t = (yy - ys[i]) / (ys[j] - ys[i]);

                if (nc < 30)
                    xc[nc++] = xs[i] + t * (xs[j] - xs[i]);
            }
        }
        for (k = 1; k < nc; k++) {         /* insertion sort, tiny arrays */
            double v = xc[k];
            int    m = k - 1;

            while (m >= 0 && xc[m] > v) {
                xc[m + 1] = xc[m];
                m--;
            }
            xc[m + 1] = v;
        }
        for (k = 0; k + 1 < nc; k += 2) {
            int x0, x1;

            if (xc[k + 1] < 0.0 || xc[k] > (double)c->w)
                continue;
            x0 = xc[k] < 0.0 ? 0 : (int)floor(xc[k]);
            x1 = xc[k + 1] > (double)c->w ? c->w : (int)ceil(xc[k + 1]);
            if (x1 > c->w) x1 = c->w;

            for (i = x0; i < x1; i++) {
                double l = i > xc[k] ? (double)i : xc[k];
                double rr = i + 1 < xc[k + 1] ? (double)(i + 1) : xc[k + 1];
                double cov = rr - l;

                if (cov > 1.0)
                    cov = 1.0;
                if (cov > 0.0)
                    cv_set(c, i, y, r, g, b, (int)(a * cov));
            }
        }
    }
    }
}

/* A point inside a quad, given its two texture coordinates. The corners must
 * arrive in winding order: c0 (0,0), c1 (1,0), c2 (1,1), c3 (0,1). */
static void quad_pt(const double *xs, const double *ys, double u, double v,
                    double *ox, double *oy)
{
    double w0 = (1.0 - u) * (1.0 - v), w1 = u * (1.0 - v);
    double w2 = u * v, w3 = (1.0 - u) * v;

    *ox = xs[0] * w0 + xs[1] * w1 + xs[2] * w2 + xs[3] * w3;
    *oy = ys[0] * w0 + ys[1] * w1 + ys[2] * w2 + ys[3] * w3;
}

/* A quad filled like a panel instead of a sheet of tint.
 *
 * The tesseract's glass faces used to be one flat alpha wash, which at full
 * resolution reads as a sheet of colored plastic and nothing more. This fills
 * the same quad with a depth gradient - darker where the glass turns away from
 * the eye - and then lays a fine grid of seams across it, so each face reads as
 * panelled glass with structure behind it. The fill walks scanlines and takes
 * the two edge crossings, so it costs the pane's own area rather than the
 * bounding box of a rotated square. */
static void cv_quad_tex(Cv *c, const double *xs, const double *ys,
                        int r0, int g0, int b0, int r1, int g1, int b1,
                        int a, int seam_a, int cells)
{
    double miny = ys[0], maxy = ys[0];
    int    y, i, k, y_lo, y_hi;

    if (!c->p || a <= 0)
        return;
    for (i = 1; i < 4; i++) {
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    y_lo = cv_i(miny);
    y_hi = cv_i(maxy) + 1;
    if (y_lo < 0) y_lo = 0;
    if (y_hi > c->h) y_hi = c->h;
    if (y_hi <= y_lo || maxy - miny < 1.0)
        return;

    for (y = y_lo; y < y_hi; y++) {
        double yy = y + 0.5, lo = 1e9, hi = -1e9, v, inv;
        int    rr, gg, bb, x0, x1;

        for (i = 0; i < 4; i++) {
            int    j  = (i + 1) & 3;
            double ay = ys[i], by = ys[j];

            if ((ay <= yy && by > yy) || (by <= yy && ay > yy)) {
                double t = (yy - ay) / (by - ay);
                double x = xs[i] + (xs[j] - xs[i]) * t;

                if (x < lo) lo = x;
                if (x > hi) hi = x;
            }
        }
        if (hi - lo < 0.6)
            continue;

        v   = (yy - miny) / (maxy - miny);
        inv = 1.0 / (hi - lo);
        rr  = (int)(r0 + (double)(r1 - r0) * v);
        gg  = (int)(g0 + (double)(g1 - g0) * v);
        bb  = (int)(b0 + (double)(b1 - b0) * v);

        x0 = lo < 0.0 ? 0 : (int)lo;
        x1 = hi > (double)c->w ? c->w : (int)ceil(hi);
        if (x1 > c->w) x1 = c->w;
        for (i = x0; i < x1; i++) {
            double u  = ((double)i + 0.5 - lo) * inv;
            double ef = u < 0.035 ? 0.40 + u * 17.0
                      : u > 0.965 ? 0.40 + (1.0 - u) * 17.0 : 1.0;

            if (ef > 1.0)
                ef = 1.0;
            cv_set(c, i, y, rr, gg, bb, (int)((double)a * ef));
        }
    }

    /* the seams: fine panel lines, laid with the same bilinear map the fill
     * used, so they follow the quad however it is turned */
    for (k = 1; k < cells; k++) {
        double u = (double)k / (double)cells;
        double ax, ay, bx, by;

        quad_pt(xs, ys, u, 0.0, &ax, &ay);
        quad_pt(xs, ys, u, 1.0, &bx, &by);
        cv_line(c, ax, ay, bx, by, 0.8, 150, 205, 250, seam_a);

        quad_pt(xs, ys, 0.0, u, &ax, &ay);
        quad_pt(xs, ys, 1.0, u, &bx, &by);
        cv_line(c, ax, ay, bx, by, 0.8, 150, 205, 250, seam_a);
    }
}

static void star_shape(Cv *c, double cx, double cy, double rad, double rot,
                       int r, int g, int b, int a)
{
    double xs[10], ys[10];
    int    i;

    for (i = 0; i < 10; i++) {
        double an = rot + (double)i * ART_PI / 5.0 - ART_PI / 2.0;
        double rr = (i & 1) ? rad * 0.44 : rad;

        xs[i] = cx + cos(an) * rr;
        ys[i] = cy + sin(an) * rr;
    }
    cv_poly(c, xs, ys, 10, r, g, b, a);
}

/* ------------------------------------------------------------------ shared -- */

static SDL_Texture *s_tex;
static int          s_tex_w, s_tex_h;
#ifdef VIS_SOFT_UPSCALE
static unsigned char *s_up;
static size_t         s_up_cap;
#endif

/* Bilinear expansion of the canvas to the frame.
 *
 * The reduced-quality path paints at half or a third of the frame, and a
 * nearest-neighbour expansion of that is exactly what "boxy" means: each
 * painted pixel becomes a hard square four or nine times its size, so every
 * curve turns into a staircase and every glow into a grid. This filter reads
 * four neighbours and blends, which is what the eye expects, and it is done
 * separably - one vertical blend of two source rows per output row, then a
 * horizontal pass - so the cost stays around the price of the copy it
 * replaces. */
static int  *s_col0, *s_col1, *s_colf;
static int   s_col_w, s_col_sw;
static unsigned char *s_vrow;
static size_t s_vrow_cap;

static void col_table(int w, int sw)
{
    int x;

    if (s_col_w == w && s_col_sw == sw && s_col0)
        return;
    free(s_col0);
    free(s_col1);
    free(s_colf);
    s_col0 = (int *)malloc(sizeof(int) * (size_t)w);
    s_col1 = (int *)malloc(sizeof(int) * (size_t)w);
    s_colf = (int *)malloc(sizeof(int) * (size_t)w);
    s_col_w = s_col0 && s_col1 && s_colf ? w : 0;
    s_col_sw = sw;
    if (!s_col_w)
        return;
    for (x = 0; x < w; x++) {
        long num = (long)x * sw;

        s_col0[x] = (int)(num / w);
        s_col1[x] = s_col0[x] + 1 < sw ? s_col0[x] + 1 : sw - 1;
        s_colf[x] = (int)(((num % w) * 256) / w);
    }
}

#ifdef VIS_SOFT_UPSCALE
static int upscale_bilinear(const Cv *src, unsigned char *dst, int w, int h)
{
    int x, y, c, sw = src->w, sh = src->h;
    size_t need = (size_t)sw * 3;

    if (!src->p || sw < 1 || sh < 1)
        return 0;
    col_table(w, sw);
    if (!s_col_w)
        return 0;
    if (!s_vrow || s_vrow_cap < need) {
        free(s_vrow);
        s_vrow = (unsigned char *)malloc(need);
        s_vrow_cap = s_vrow ? need : 0;
    }
    if (!s_vrow)
        return 0;

    for (y = 0; y < h; y++) {
        long   num = (long)y * sh;
        int    sy0 = (int)(num / h);
        int    sy1 = sy0 + 1 < sh ? sy0 + 1 : sh - 1;
        int    fy  = (int)(((num % h) * 256) / h);
        const unsigned char *ra = src->p + (size_t)sy0 * (size_t)sw * 4;
        const unsigned char *rb = src->p + (size_t)sy1 * (size_t)sw * 4;
        unsigned char *drow = dst + (size_t)y * (size_t)w * 4;

        for (x = 0; x < sw; x++) {
            for (c = 0; c < 3; c++) {
                int a = ra[x * 4 + c], b = rb[x * 4 + c];

                s_vrow[x * 3 + c] = (unsigned char)(a + (((b - a) * fy) >> 8));
            }
        }
        for (x = 0; x < w; x++) {
            int    i0 = s_col0[x] * 3, i1 = s_col1[x] * 3;
            int    f  = s_colf[x];

            drow[x * 4 + 0] = (unsigned char)(s_vrow[i0] + (((s_vrow[i1] - s_vrow[i0]) * f) >> 8));
            drow[x * 4 + 1] = (unsigned char)(s_vrow[i0 + 1] + (((s_vrow[i1 + 1] - s_vrow[i0 + 1]) * f) >> 8));
            drow[x * 4 + 2] = (unsigned char)(s_vrow[i0 + 2] + (((s_vrow[i1 + 2] - s_vrow[i0 + 2]) * f) >> 8));
            drow[x * 4 + 3] = 255;
        }
    }
    return 1;
}
#endif /* VIS_SOFT_UPSCALE */

/* the present-time expansion buffer (see art_present) */
static unsigned char *s_sc;
static size_t  s_sc_cap;
static int    *s_xmap;
static int     s_xmap_w, s_xmap_d;

/* Puts the canvas on screen at the frame's own pixel size.
 *
 * When the canvas is smaller than the frame - which is what happens when the
 * quality step below has reduced it - the expansion is done here, in software,
 * because the blit must be 1:1: a scaled blit is the renderer's slow path, the
 * same one that was costing the background 45 ms a frame. */
static int art_present(SDL_Renderer *r, Cv *c, int x, int y, int w, int h)
{
    SDL_Rect dst, src;
    Cv       out;

    if (!c->p || w < 1 || h < 1)
        return 0;

    /* v128: upload the canvas at its own size and let the GPU scale it.
     *
     * The console log of 2026-11-25 measured two costs that this removes: a
     * full-frame software bilinear upscale of 640x360 to 1920x1080 on the CPU
     * (inside `paint`), and an 8.29 MB RGBA upload of the result (`flush`,
     * 24-42 ms in every style). Uploading the canvas and scaling in
     * SDL_RenderCopy is the same picture for a ninth of the bytes and none of
     * the CPU upscale. `VIS_SOFT_UPSCALE` restores the old path exactly.
     */
    out = *c;
#ifdef VIS_SOFT_UPSCALE
    if (c->w != w || c->h != h) {
        size_t need = (size_t)w * (size_t)h * 4;

        if (!s_up || s_up_cap < need) {
            free(s_up);
            s_up = cv_alloc(w, h);
            s_up_cap = s_up ? need : 0;
        }
        if (!s_up || !upscale_bilinear(c, s_up, w, h))
            return 0;
        out.p = s_up;
        out.w = w;
        out.h = h;
    }
#endif

    /* The SDL-PS4 renderer is the *software* one (`SDL_RENDERER_SOFTWARE`; its
     * PS4 accelerated driver is compiled out), so a RenderCopy whose destination
     * is larger than the texture runs SDL_BlitScaled on the CPU and
     * `SDL_HINT_RENDER_SCALE_QUALITY` does nothing there. v128's "the GPU scales
     * it" was wrong. Measured 2026-11-25: replacing that blit with an integer
     * nearest-neighbour expansion and a 1:1 copy cost 11.3 ms against 10.4 ms at
     * step 3 - no win, and a blockier picture - so the blit stays. What v128 did
     * buy is real and is kept: the upload is canvas-sized instead of 1080p. */
    /* ---- the texture the canvas actually reaches the screen through -------
     * `s_tex` was declared at the top of this file, used below, and created
     * nowhere. `SDL_RenderCopy` with a NULL texture draws nothing and fails,
     * and this function ignored the failure and answered 1 anyway - so from the
     * day this present replaced the old path, every look has been painted into
     * a canvas and thrown away. Found 2026-11-25 by rendering the full-screen
     * visualizer on the host and counting bright pixels inside the box: zero
     * of 918,400, with the plate color showing through instead.
     *
     * ABGR8888 is r,g,b,a in memory on a little-endian chip, which is exactly
     * what the canvas holds. */
    if (!s_tex || s_tex_w != out.w || s_tex_h != out.h) {
        if (s_tex)
            SDL_DestroyTexture(s_tex);
        s_tex   = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888,
                                    SDL_TEXTUREACCESS_STREAMING, out.w, out.h);
        s_tex_w = s_tex ? out.w : 0;
        s_tex_h = s_tex ? out.h : 0;
    }
    if (!s_tex || SDL_UpdateTexture(s_tex, NULL, out.p, out.w * 4) != 0)
        return 0;

    dst.x = x; dst.y = y; dst.w = w; dst.h = h;
    src.x = 0; src.y = 0; src.w = out.w; src.h = out.h;
    if (src.w > w) src.w = w;
    if (src.h > h) src.h = h;
    SDL_RenderCopy(r, s_tex, &src, &dst);
    return 1;
}

/* -------------------------------------------------------------- finish kit -- */

/* Mirrors everything above a line into the floor below it, dimmed and, if
 * wanted, wobbling - which is most of what makes a flat drawing look like a
 * lit room. */
static void fx_reflect(Cv *c, double horizon, double strength, double wobble)
{
    int y0 = (int)horizon, x, y;

    if (y0 <= 0 || y0 >= c->h || !c->p)
        return;
    for (y = y0 + 1; y < c->h; y++) {
        int    src = 2 * y0 - y;
        double d = (double)(y - y0) / (double)(c->h - y0);
        int    a = (int)(strength * (1.0 - d) * (1.0 - d) * 255.0);

        if (src < 0)
            break;
        if (a <= 0)
            continue;
        for (x = 0; x < c->w; x++) {
            double wsh = fsind((double)y * 0.09 + (double)x * 0.006) * wobble * 3.0;
            int    base_x = x + (int)wsh;
            int    r3 = 0, g3 = 0, b3 = 0, n = 0, d3;
            unsigned char *dp = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4;

            /* three taps, so the mirror blurs instead of tearing */
            for (d3 = -2; d3 <= 2; d3 += 2) {
                int sx = base_x + d3;
                unsigned char *sp;

                if (sx < 0) sx = 0;
                if (sx >= c->w) sx = c->w - 1;
                sp = c->p + ((size_t)src * (size_t)c->w + (size_t)sx) * 4;
                r3 += sp[0]; g3 += sp[1]; b3 += sp[2]; n++;
            }
            r3 /= n; g3 /= n; b3 /= n;
            r3 = (int)(r3 * 0.86 + 6); g3 = (int)(g3 * 0.86 + 8); b3 = (int)(b3 * 0.86 + 14);
            dp[0] = (unsigned char)((r3 * a + dp[0] * (255 - a)) / 255);
            dp[1] = (unsigned char)((g3 * a + dp[1] * (255 - a)) / 255);
            dp[2] = (unsigned char)((b3 * a + dp[2] * (255 - a)) / 255);
        }
    }
}

/* a sky of small stars, twinkling, thinning toward the ground */
static void fx_stars(Cv *c, double t, int n, double horizon)
{
    int i;

    for (i = 0; i < n; i++) {
        double sx = fmod((double)i * 97.31 + (double)(i * i) * 0.017, (double)c->w);
        double sy = fmod((double)i * 43.77, horizon > 0.0 ? horizon : (double)c->h);
        double tw = 0.5 + 0.5 * sin(t * (0.8 + (double)(i % 7) * 0.3) + (double)i);

        cv_soft(c, sx, sy, 0.9 + (double)(i % 3) * 0.55, 210, 230, 255,
                (int)(22 + 78 * tw));
    }
}

/* a faint grid, for looks that want structure behind them */
static void fx_grid_hint(Cv *c, int r, int g, int b, int a)
{
    int k;

    for (k = 1; k < 14; k++)
        cv_line(c, 0.0, (double)c->h * (double)k / 14.0,
                (double)c->w, (double)c->h * (double)k / 14.0, 1.0, r, g, b, a);
    for (k = 1; k < 20; k++)
        cv_line(c, (double)c->w * (double)k / 20.0, 0.0,
                (double)c->w * (double)k / 20.0, (double)c->h, 1.0, r, g, b, a);
}

/* ---- the room's clock ----------------------------------------------------
 * Everything in a club moves on one downbeat, so the crowd, the DJ, the dancers
 * and the beams all read the same phase. That phase is the music's: spectrum.c
 * resets it on a detected beat and advances it at the measured tempo, and lets
 * it come to rest when the beats stop. This used to be a made-up clock whose
 * tempo rose with the volume, so two different tracks at the same level moved
 * identically. */
static double beat_phase(const UiModel *m)
{
    return (double)m->vis_beat_phase;
}

/* One on the beat, falling to zero before the next: the snap an arm hits on. */
static double beat_pulse(const UiModel *m)
{
    return (double)m->vis_beat_pulse;
}

/* The same pulse, a fraction of a beat late. A pit does not land all at once:
 * the front of the room hears the drop a hair after the back does, and that
 * small lag, spread across the width of the floor, is the surge. */
static double beat_shift(const UiModel *m, double sh)
{
    double ph = fmod(beat_phase(m) + sh + 4.0, 1.0);
    double p  = 1.0 - ph;

    return p * p * p;
}

/* Embers drifting in the air over a light: they cost a soft dot each, and they
 * do more for depth than a hundred extra polygons. */
static void art_sparks(Cv *c, const UiModel *m, double x0, double x1,
                       double y0, double y1, int n, int r, int g, int b)
{
    double t  = m->elapsed_sec;
    double lv = (double)m->vis_level;
    double bp = beat_pulse(m);
    double sw = x1 - x0 > 1.0 ? x1 - x0 : 1.0;
    double sh = y1 - y0 > 1.0 ? y1 - y0 : 1.0;
    int    i;

    for (i = 0; i < n; i++) {
        double sx = x0 + fmod((double)i * 137.5 + t * (7.0 + (double)(i % 5) * 2.2), sw);
        double sy = y1 - fmod((double)i * 71.3 + t * (10.0 + (double)(i % 4) * 3.0), sh);
        double tw = (0.35 + 0.65 * fsind(t * 2.6 + (double)i * 1.7))
                  * (0.35 + 0.85 * lv);

        cv_soft(c, sx, sy, 1.0 + (double)(i % 3) * 0.7 + bp * 1.3,
                r, g, b, (int)(8 + 26 * tw));
    }
}

/* a far wall of panels, receding - depth behind a bar chart */
static void fx_wall(Cv *c, int r, int g, int b, int a)
{
    int k;

    for (k = 1; k < 10; k++) {
        double u = (double)k / 10.0;

        cv_line(c, (double)c->w * u, 0.0, (double)c->w * u, (double)c->h,
                1.0, r, g, b, a);
    }
    for (k = 1; k < 6; k++) {
        double u = (double)k / 6.0;

        cv_line(c, 0.0, (double)c->h * u, (double)c->w, (double)c->h * u,
                1.0, r, g, b, a);
    }
}

/* the panel hardware around the LED matrix: a frame and the unlit cells */
static void fx_bezel(Cv *c)
{
    int i, j;
    double cell = (double)c->w / 24.0;

    for (i = 0; i < 24; i++)
        for (j = 0; j < 12; j++)
            cv_soft(c, ((double)i + 0.5) * cell,
                    ((double)j + 0.5) * ((double)c->h / 12.0),
                    cell * 0.24, 60, 90, 130, 26);
    cv_rect(c, 0, 0, c->w, 2, 40, 60, 90, 160);
    cv_rect(c, 0, c->h - 2, c->w, 2, 40, 60, 90, 160);
}

/* a graticule: the small ticks along the edges of a scope face */
static void fx_ticks(Cv *c, int r, int g, int b, int a)
{
    int i;

    for (i = 0; i < c->w; i += 12) {
        int tall = (i % 60 == 0) ? 7 : 3;

        cv_rect(c, i, 0, 1, tall, r, g, b, a);
        cv_rect(c, i, c->h - tall, 1, tall, r, g, b, a);
    }
    for (i = 0; i < c->h; i += 12) {
        int wide = (i % 60 == 0) ? 7 : 3;

        cv_rect(c, 0, i, wide, 1, r, g, b, a);
        cv_rect(c, c->w - wide, i, wide, 1, r, g, b, a);
    }
}

/* the club's lasers: thin beams sweeping over the crowd */
static void fx_lasers(Cv *c, double t, double lv, double floor_y)
{
    int i;

    for (i = 0; i < 5; i++) {
        double a = -1.5708 + 0.55 * sin(t * (0.7 + 0.2 * (double)i) + (double)i * 1.7);
        double x0 = (double)c->w * (0.16 + 0.17 * (double)i);
        double x1 = x0 + cos(a) * (double)c->h * 1.6;
        double y1 = sin(a) * (double)c->h * 1.6 + floor_y;

        cv_line(c, x0, 0.0, x1, y1, 6.0, 120, 60, 200, (int)(10 + 16 * lv));
        cv_line(c, x0, 0.0, x1, y1, 2.2, 190, 130, 255, (int)(26 + 40 * lv));
        cv_line(c, x0, 0.0, x1, y1, 0.9, 240, 220, 255, (int)(30 + 50 * lv));
    }
}

/* ------------------------------------------------------------------ light -- */

static unsigned char *s_bloom;
static unsigned char *s_bloom_tmp;
static int            s_bloom_w, s_bloom_h;

/* Extra bloom a single look can ask for. Only the club sets it (RV_BLOOM_GAIN);
 * every other look gets exactly the bloom it always had. */
static double s_bloom_boost = 1.0;

/* The lighting pass every look gets for free. Bright areas bleed into their
 * neighbours, the frame is graded toward the app's blue, and the corners fall
 * away - which is most of what separates a diagram from a photograph. It runs
 * on a quarter-size copy, so it costs almost nothing. */
/* 4x4 ordered dither offsets in -2..+1, which is about one step of the 8-bit
 * output once the vignette has scaled it. Symmetric around zero so the picture
 * does not drift brighter or darker. */
static const signed char s_dith[16] = {
    -2,  0, -1,  1,
     1, -1,  0, -2,
    -1,  1, -2,  0,
     0, -2,  1, -1
};
static int *s_bsum;
static int  s_bsum_n;


/* --------------------------------------------------- plate effects (S3) -- */

/* Ported from tools/vis_motion.py, which is the reviewed reference. Every one of
 * these is compiled only with VIS_PLATE_FX defined, so a build without it is
 * byte-for-byte the build that shipped: the flag is how a look gets tried on the
 * console without any chance of reaching a package by accident. */
#ifdef VIS_PLATE_FX

/* xorshift, so every frame of a look is reproducible from one seed */
static double fx_rand(unsigned *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (double)(*s % 100000u) / 100000.0;
}

/* one pixel, additive, straight into the ABGR8888 canvas */
static void fx_add(Cv *c, int x, int y, int r, int g, int b, int a)
{
    unsigned char *q;

    if (x < 0 || y < 0 || x >= c->w || y >= c->h || a <= 0)
        return;
    q = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4;
    q[0] = (unsigned char)(q[0] + (r * a) / 255 > 255 ? 255 : q[0] + (r * a) / 255);
    q[1] = (unsigned char)(q[1] + (g * a) / 255 > 255 ? 255 : q[1] + (g * a) / 255);
    q[2] = (unsigned char)(q[2] + (b * a) / 255 > 255 ? 255 : q[2] + (b * a) / 255);
}

/* F3 - water reflection: mirror everything above the waterline into the water,
 * ripple it a few pixels per row, fade it with depth. */
static void fx_reflection(Cv *c, double waterline)
{
    int y, x, wl = (int)((double)c->h * waterline), depth = c->h - wl;

    if (!c->p || depth < 8)
        return;
    for (y = 0; y < depth; y++) {
        int src = wl - y - 1;
        int off = (int)(2.0 * sin((double)y * 0.045));
        int fade = 150 - (150 * y) / depth;

        if (src < 0)
            break;
        for (x = 0; x < c->w; x++) {
            unsigned char *s = c->p + ((size_t)src * (size_t)c->w + (size_t)x) * 4;
            int dx = x + off;

            if (dx < 0 || dx >= c->w)
                continue;
            fx_add(c, dx, wl + y, s[0], s[1], s[2], fade);
        }
    }
}

/* F4 - particles: near ones bigger and brighter, far ones grit. */
static void fx_particles(Cv *c, int count, unsigned *seed,
                         double y0, double y1, int cr, int cg, int cb)
{
    int i;

    for (i = 0; i < count; i++) {
        double d = fx_rand(seed);
        double x = (double)c->w * d;
        double y = y0 + (y1 - y0) * fx_rand(seed);
        double r = 0.6 + 1.9 * d;
        int a = (int)(45 + 150 * (1.0 - d));

        cv_ell_soft(c, x, y, r, r, cr, cg, cb, a);
    }
}

/* F2 - volumetric cone: additive, soft-edged, brighter at the source. */
static void fx_cone(Cv *c, double cx, double top, double bottom, double spread, int a)
{
    int i, steps = 28;

    for (i = 0; i < steps; i++) {
        double t = (double)i / (double)(steps - 1);
        double y = top + (bottom - top) * t;
        double half = (double)c->w * spread * (0.16 + t);
        int aa = (int)((double)a * (1.0 - t) * (1.0 - t));

        cv_ell_soft(c, cx, y, half, (bottom - top) / (double)steps * 1.6, 210, 226, 255, aa);
    }
}

/* F6 - the icon's arc language, held to the frame rails. */
static void fx_plasma(Cv *c, int band, unsigned *seed, int arcs)
{
    int i, k;

    for (i = 0; i < arcs; i++) {
        double x = 40.0 + fx_rand(seed) * (double)(c->w - 200);
        double y = (double)band;
        double px = x, py = y;

        for (k = 0; k < 7; k++) {
            double nx = px + 8.0 + fx_rand(seed) * 20.0;
            double ny = y + (fx_rand(seed) - 0.5) * 10.0;      /* +-5 px */

            cv_line(c, px, py, nx, ny, 1.4, 215, 238, 255, 190);
            cv_line(c, px, py + 1.0, nx, ny + 1.0, 3.0, 80, 150, 250, 70);
            px = nx;
            py = ny;
        }
    }
}

/* F7 - fine grain, matched to the plates. */
static void fx_grain(Cv *c, unsigned *seed)
{
    size_t i, n = (size_t)c->w * (size_t)c->h * 4;

    if (!c->p)
        return;
    for (i = 0; i < n; i += 4) {
        int g = (int)(fx_rand(seed) * 9.0) - 4;
        int k;

        for (k = 0; k < 3; k++) {
            int v = (int)c->p[i + k] + g;

            c->p[i + k] = (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
        }
    }
}
#endif /* VIS_PLATE_FX */

/* the quality step the current frame is being painted at; declared here
 * because the finish pass reads it and art_finish comes first in the file */
static int s_paint_step = 1;

static void art_finish(Cv *c, const UiModel *m)
{
    int    bw, bh, x, y, k;

    double lv = (double)m->vis_level;
    double gain = (0.58 + 0.80 * lv) * s_bloom_boost;

    if (!c->p || c->w < 64 || c->h < 48)
        return;

    bw = c->w / 4;
    bh = c->h / 4;
    if (bw < 8 || bh < 6)
        return;

    if (s_bloom_w != bw || s_bloom_h != bh) {
        free(s_bloom);
        free(s_bloom_tmp);
        s_bloom = (unsigned char *)malloc((size_t)bw * (size_t)bh * 3);
        s_bloom_tmp = (unsigned char *)malloc((size_t)bw * (size_t)bh * 3);
        s_bloom_w = bw;
        s_bloom_h = bh;
    }
    if (!s_bloom || !s_bloom_tmp)
        return;

    /* bright pass: only what is already lit gets to glow */
    for (y = 0; y < bh; y++) {
        for (x = 0; x < bw; x++) {
            unsigned char *q = c->p + (((size_t)(y * 4) * (size_t)c->w) + (size_t)(x * 4)) * 4;
            int r = q[0], g = q[1], b = q[2];
            int lum = (r * 77 + g * 151 + b * 28) >> 8;
            unsigned char *o = s_bloom + ((size_t)y * (size_t)bw + (size_t)x) * 3;
            int over = lum - 62;

            if (over < 0) {
                o[0] = o[1] = o[2] = 0;
            } else {
                int sc = over * 255 / (255 - 62);

                if (sc > 255) sc = 255;
                o[0] = (unsigned char)(r * sc / 255);
                o[1] = (unsigned char)(g * sc / 255);
                o[2] = (unsigned char)(b * sc / 255);
            }
        }
    }

    /* Two separable blurs: a tight one that hugs the shape, then a wide one
     * that lays a real halo around it. A single radius either looks like a
     * smudge or does not read at all.
     *
     * Each direction keeps a running sum and slides it, so a pixel costs three
     * adds instead of a fresh seventeen-tap pass: same box average, a fraction
     * of the work. This was the second largest single cost in the look. */
    /* the canvas changes size with the quality step, so this has to follow it:
     * a buffer sized for a third of the frame would be overflowed the moment the
     * step went back up */
    if (!s_bsum || s_bsum_n < bw * 3) {
        free(s_bsum);
        s_bsum = (int *)malloc(sizeof(int) * (size_t)bw * 3);
        s_bsum_n = s_bsum ? bw * 3 : 0;
        if (!s_bsum)
            return;
    }
    /* When the ladder has already stepped the canvas down, the frame is going to
     * be scaled up by the GPU, which softens it anyway - so the wide halo pass
     * buys nothing there and is skipped. Measured at 1080p on the host: the
     * finish pass is 6-10 ms of a 35-51 ms frame, and the wide pass is most of
     * that. */
    const int nk = (s_paint_step >= 2) ? 1 : 2;

    for (k = 0; k < nk; k++) {
        const int rad = (k == 0) ? 3 : 8;
        const int n   = rad * 2 + 1;
        int       ix, d;

        for (y = 0; y < bh; y++) {
            unsigned char *row = s_bloom + (size_t)y * (size_t)bw * 3;
            unsigned char *o   = s_bloom_tmp + (size_t)y * (size_t)bw * 3;
            int            sr = 0, sg = 0, sb = 0;

            for (d = -rad; d <= rad; d++) {
                int c0 = (d < 0 ? 0 : (d >= bw ? bw - 1 : d)) * 3;

                sr += row[c0]; sg += row[c0 + 1]; sb += row[c0 + 2];
            }
            for (x = 0; x < bw; x++) {
                int a, b2;

                o[x * 3]     = (unsigned char)(sr / n);
                o[x * 3 + 1] = (unsigned char)(sg / n);
                o[x * 3 + 2] = (unsigned char)(sb / n);
                a  = (x - rad < 0 ? 0 : x - rad) * 3;
                b2 = (x + rad + 1 >= bw ? bw - 1 : x + rad + 1) * 3;
                sr += row[b2] - row[a];
                sg += row[b2 + 1] - row[a + 1];
                sb += row[b2 + 2] - row[a + 2];
            }
        }
        /* the vertical half slides a sum per column, held in s_bsum */
        for (ix = 0; ix < bw * 3; ix++)
            s_bsum[ix] = 0;
        for (d = -rad; d <= rad; d++) {
            unsigned char *q = s_bloom_tmp
                             + (size_t)(d < 0 ? 0 : (d >= bh ? bh - 1 : d))
                             * (size_t)bw * 3;

            for (ix = 0; ix < bw * 3; ix++)
                s_bsum[ix] += q[ix];
        }
        for (y = 0; y < bh; y++) {
            unsigned char *o = s_bloom + (size_t)y * (size_t)bw * 3;
            unsigned char *add, *sub;

            for (ix = 0; ix < bw * 3; ix++)
                o[ix] = (unsigned char)(s_bsum[ix] / n);
            add = s_bloom_tmp
                + (size_t)(y + rad + 1 >= bh ? bh - 1 : y + rad + 1)
                * (size_t)bw * 3;
            sub = s_bloom_tmp
                + (size_t)(y - rad < 0 ? 0 : y - rad) * (size_t)bw * 3;
            for (ix = 0; ix < bw * 3; ix++)
                s_bsum[ix] += add[ix] - sub[ix];
        }
    }

    /* Composite: bloom, grade, vignette, in one pass.
     *
     * This is the one loop that runs over every pixel of a full-screen look, so
     * it is integer arithmetic and the vignette is tabulated per column instead
     * of being a square root and two multiplies per pixel. Same picture, a
     * fraction of the work. */
    {
        int *vcol = (int *)malloc(sizeof(int) * (size_t)c->w);
        int  gr = (int)(gain * 1.15 * 256.0 / 255.0);
        int  gg = (int)(gain * 1.10 * 256.0 / 255.0);
        int  gb = (int)(gain * 1.05 * 256.0 / 255.0);

        if (!vcol)
            return;
        for (x = 0; x < c->w; x++) {
            double nx = ((double)x / (double)c->w) * 2.0 - 1.0;

            vcol[x] = (int)(1024.0 * (1.0 - 0.2550 * nx * nx));
        }

        for (y = 0; y < c->h; y++) {
            double ny = ((double)y / (double)c->h) * 2.0 - 1.0;
            int    vy = (int)(1024.0 * 0.3000 * ny * ny);
            unsigned char *row  = c->p + (size_t)y * (size_t)c->w * 4;
            /* The bloom buffer is the canvas divided by four, rounded down, so
             * its last row and column cover a few pixels further than it does.
             * The index has to be clamped to it: at step 3 the canvas is 546x186
             * and x/4 reached 136 of the 136 columns that exist, reading one
             * past the end of the buffer. */
            int            by   = y / 4 < bh ? y / 4 : bh - 1;
            unsigned char *brow = s_bloom + (size_t)by * (size_t)bw * 3;

            for (x = 0; x < c->w; x++) {
                unsigned char *q  = row + (size_t)x * 4;
                int            bx = x / 4 < bw ? x / 4 : bw - 1;
                unsigned char *bq = brow + (size_t)bx * 3;
                int v  = vcol[x] - vy;
                /* Ordered 4x4 dither, added before the vignette multiplies the
                 * value down and before it is cut to eight bits. A big dark
                 * gradient on a TV banded without it, and the old pseudo-random
                 * grain only moved the bands around: this scatters the rounding
                 * error instead, which is what a dither is for. */
                int dt = s_dith[((y & 3) << 2) | (x & 3)];
                int r  = q[0] + ((bq[0] * gr) >> 8) + dt;
                int g  = q[1] + ((bq[1] * gg) >> 8) + dt;
                int b  = q[2] + ((bq[2] * gb) >> 8) + dt;

                r = ((r * v) >> 10) + 2;
                g = ((g * v) >> 10) + 3;
                b = ((b * v) >> 10) + 6;
                /* shadows lean blue */
                if (r < 96)
                    b += (96 - r) >> 4;
                q[0] = (unsigned char)(r < 0 ? 0 : r > 255 ? 255 : r);
                q[1] = (unsigned char)(g < 0 ? 0 : g > 255 ? 255 : g);
                q[2] = (unsigned char)(b < 0 ? 0 : b > 255 ? 255 : b);
            }
        }
        free(vcol);
    }

#ifdef VIS_PLATE_FX
    /* the icon's arc language, held to the two chrome rails of the frame, then
     * grain last over everything, matched to the plates */
    {
        static unsigned fx_seed = 0x9e3779b9u;

        fx_plasma(c, (int)((double)c->h * 0.035), &fx_seed, 3);
        fx_plasma(c, (int)((double)c->h * 0.965), &fx_seed, 3);
        fx_grain(c, &fx_seed);
    }
#endif
}

/* --------------------------------------------------------------- liquid -- */

/* The quality step the frame is being painted at: 1 full canvas, 2 half, 3
 * third. Set once per frame by art_draw_style() before the style is called, and
 * read by every pass that has a cheaper form at a lower step. */

/* =========================================== liquid: tweakable settings ====
 * Every knob the water answers to, kept in one place so the look can be
 * retuned from config.ini without touching the paint code:
 *
 *   damping      velocity kept per 1/480 s substep - how long a swell lives
 *   shakers      how hard the three stacks hit, and how late the right wall
 *                stack lands (that lag is the surge crossing the tank)
 *   gain         pixels of surface height per metre
 *   crest        metres of height that count as a full crest
 *   chop         the fine texture, and which bands drive each octave
 *   air/floor    the water line and the tank floor, as frame fractions
 *   glass        the wall shading, the meniscus and the floor line
 */
#define LQ_DAMP        (cfg.liquid.damp)
#define LQ_BREAK_SLOPE (cfg.liquid.break_slope)
#define LQ_SHAKE_MUL   (cfg.liquid.shake_mul)
#define LQ_WALL_DELAY  (cfg.liquid.wall_delay)
#define LQ_SELF_LIMIT  (cfg.liquid.self_limit)
#define LQ_GAIN        (cfg.liquid.gain)
#define LQ_GAIN_LVL    (cfg.liquid.gain_level)
#define LQ_CREST_M     (cfg.liquid.crest_m)
#define LQ_GLOW        (cfg.liquid.glow)
#define LQ_SHEEN       (cfg.liquid.sheen)
#define LQ_REFLECT     (cfg.liquid.reflect)
#define LQ_CHOP_MID    (cfg.liquid.chop_mid)
#define LQ_CHOP_HIGH   (cfg.liquid.chop_high)
#define LQ_WOBBLE      (cfg.liquid.wave_wobble)
#define LQ_FOAM        (cfg.liquid.foam)
#define LQ_AIR         (cfg.liquid.air)
#define LQ_FLOOR       (cfg.liquid.floor_y)
#define LQ_GLASS       (cfg.liquid.glass)
#define LQ_LIFT        (cfg.liquid.surface_lift)

/* A height field across the tank, stepped on a fixed 480 Hz clock by the
 * nonlinear shallow-water equation
 *
 *     h_tt = g (D + h) h_xx - 2 h_x h_t - loss h_t
 *
 * so crests travel at the local wave speed, steepen into the water ahead of
 * them, break when they are too steep to hold and reflect off the glass. No
 * wave in the frame is an animation curve: the surface is whatever the last two
 * seconds of record pushed into the tank. Three stacks drive it - the pair at
 * the walls land a fraction of a beat apart, which is what makes the surge
 * travel across the tank instead of the whole surface rising at once - and
 * every downbeat drops a ring in the middle, the splash the ear hears.
 *
 * The look is then painted only from that field: the surface line, its slope
 * and curvature, the white water it leaves behind, and the light it focuses
 * down through the body. Nothing is drawn at a height the water is not at.
 */

#define LQ_N     256                  /* cells across the tank */
#define LQ_MAXW  4096                 /* widest canvas the look maps onto (4K) */
#define LQ_TANK  1.85                 /* metres of glass, for the physics */
#define LQ_DEPTH 0.46                 /* still water over the floor, m */

static double lq2_h[LQ_N];            /* surface elevation, m */
static double lq2_v[LQ_N];            /* its vertical velocity, m/s */
static double lq2_foam[LQ_N];         /* white water left by a break */

static double lq2_sy[LQ_MAXW];        /* surface row, per canvas column */
static double lq2_spec[LQ_MAXW];      /* the spectrum's share of it, m */
static double lq2_bprof[97];          /* the spectrum, read wide enough for water */
static double lq2_bmin;               /* its quietest sample, the water's sill */
static double lq2_sl[LQ_MAXW];        /* its slope, rows per column */
static double lq2_fo[LQ_MAXW];        /* white water, per canvas column */
static double lq2_cr[LQ_MAXW];        /* 0 trough, 1 crest, per canvas column */
static double lq2_ph[LQ_MAXW];        /* caustic phase, per canvas column */
static double lq2_shaft[LQ_MAXW];     /* light carried down this column */
static double lq2_inv[LQ_MAXW];       /* 1 / (floor - surface) */
static double lq2_wall[LQ_MAXW];      /* the glass edge shadow */

static double lq2_acc;                /* simulated time not yet stepped */
static double lq2_last = -1.0;
static double lq2_phase;
static int    lq2_ready;
static double lq2_mid = 0.5;          /* mean of the middle bands, 0..1 */
static double lq2_hi  = 0.5;          /* mean of the top bands, 0..1 */

static unsigned char lq2_pal[192][3];
static int           lq2_pal_ok;

static double lq2_rnd[96];
static int    lq2_rnd_ok;

static void lq2_pal_build(void)
{
    /* depth 0 is the water just under the crest, depth 1 the tank floor. Red
     * gives out first and blue holds on longest, which is what makes the body
     * read as water with a bottom rather than as a tinted rectangle. */
    /* The sheet's brightest pixel is 135 and it has no specular at all: the
     * body just under the line is around (58,146,150), not the 234 the top
     * anchor used to be. A palette brighter than its comp cannot be fixed by
     * dimming the lights drawn on top of it. */
    static const double anchor[8][3] = {
        {  54, 138, 156 }, {  38, 118, 148 }, {  28,  98, 136 },
        {  22,  84, 146 }, {  14,  60, 134 }, {   9,  40, 108 },
        {   6,  25,  78 }, {   4,  15,  50 }
    };
    int i, k;

    for (i = 0; i < 192; i++) {
        double u = (double)i / 191.0 * 7.0;
        int    a = (int)u;
        double f = u - (double)a;

        if (a > 6) {
            a = 6;
            f = 1.0;
        }
        for (k = 0; k < 3; k++)
            lq2_pal[i][k] = (unsigned char)(anchor[a][k] * (1.0 - f)
                                          + anchor[a + 1][k] * f + 0.5);
    }
    lq2_pal_ok = 1;
}

/* A fixed table of seeded numbers: every droplet and every fleck is placed from
 * it, so the spray is identical from frame to frame at the same time and a
 * still cannot catch it mid-teleport. */
static void lq2_rnd_build(void)
{
    unsigned s = 0x9e3779b9u;
    int      i;

    for (i = 0; i < 96; i++) {
        s = s * 1664525u + 1013904223u;
        lq2_rnd[i] = (double)((s >> 8) & 0xffffu) / 65535.0;
    }
    lq2_rnd_ok = 1;
}

static void lq2_reset(void)
{
    int i;

    for (i = 0; i < LQ_N; i++) {
        lq2_h[i] = 0.0;
        lq2_v[i] = 0.0;
        lq2_foam[i] = 0.0;
    }
    lq2_acc = 0.0;
}

static void lq2_step(const UiModel *m)
{
    const double dx = LQ_TANK / (double)(LQ_N - 1);
    const double dt = 1.0 / 480.0;
    const double g  = 9.81;
    const double t  = m->elapsed_sec;
    const double lv = (double)m->vis_level;
    const double pulse = beat_pulse(m);
    const double phase = beat_phase(m);
    double bass = 0.0, midb = 0.0, hib = 0.0, lim = 1.0;
    int    subs, i, k, d, drop = 0;

    for (i = 0; i < 6; i++)
        bass += (double)m->vis_bands[i];
    bass /= 6.0;
    for (i = 6; i < 18; i++)
        midb += (double)m->vis_bands[i];
    midb /= 12.0;
    for (i = 18; i < VIS_BANDS; i++)
        hib += (double)m->vis_bands[i];
    hib /= (double)(VIS_BANDS - 18);
    lq2_mid = midb;
    lq2_hi  = hib;

    if (!lq2_ready) {
        lq2_reset();
        lq2_last  = t;
        lq2_phase = phase;
        lq2_ready = 1;
    }
    if (t < lq2_last - 0.10 || t > lq2_last + 1.00) {   /* a seek, or a stall */
        lq2_reset();
        lq2_last  = t;
        lq2_phase = phase;
    }
    {
        double fdt = t - lq2_last;

        if (fdt < 0.0)
            fdt = 0.0;
        if (fdt > 0.10)
            fdt = 0.10;
        lq2_last = t;
        lq2_acc += fdt;
    }
    subs = (int)(lq2_acc / dt);
    if (subs > 12) {
        subs = 12;
        lq2_acc = 0.0;
    } else if (subs > 0) {
        lq2_acc -= (double)subs * dt;
    }

    if (phase < lq2_phase - 0.5)
        drop = 1;
    lq2_phase = phase;

    /* How hard the tank is already moving. The stacks push against this, so a
     * loud passage saturates instead of driving the surface into its clamp. */
    {
        double sum = 0.0;

        for (i = 0; i < LQ_N; i++)
            sum += lq2_h[i] * lq2_h[i];
        lim = 1.0 / (1.0 + LQ_SELF_LIMIT * sqrt(sum / (double)LQ_N));
        if (lim < 0.15)
            lim = 0.15;
    }

    for (k = 0; k < subs; k++) {
        for (i = 1; i < LQ_N - 1; i++) {
            double lap = lq2_h[i - 1] - 2.0 * lq2_h[i] + lq2_h[i + 1];
            double sl  = (lq2_h[i + 1] - lq2_h[i - 1]) * 0.5 / dx;
            double acc = g * (LQ_DEPTH + lq2_h[i]) * lap / (dx * dx)
                       - 1.15 * sl * lq2_v[i];

            lq2_v[i] += acc * dt;
        }

        /* The three stacks, one band group each: the left wall is the low end,
         * the middle the mids and the right wall the top end, so a bass record
         * shakes the tank from the left and a hats record from the right. All
         * three were fed the same bass average before, which is why a track
         * with no low end still made the full tank move. */
        for (d = 0; d < 3; d++) {
            int    ctr = d == 0 ? LQ_N / 5 : (d == 1 ? LQ_N / 2 : LQ_N - LQ_N / 5);
            double hit = d == 0 ? (double)m->vis_bass_hit
                       : d == 1 ? (double)m->vis_mid_hit
                                : (double)m->vis_high_hit;
            double g   = d == 0 ? (double)m->vis_bass
                       : d == 1 ? (double)m->vis_mid : (double)m->vis_high;
            double pd  = d == 2 ? 0.45 * beat_shift(m, LQ_WALL_DELAY) + 0.55 * hit
                                : 0.45 * pulse + 0.55 * hit;
            double amp = (d == 1 ? 0.55 : 0.85) * (0.30 + 0.70 * pd)
                       * (0.10 + 0.90 * g) * (0.40 + 0.60 * lv)
                       * 11.0 * LQ_SHAKE_MUL * lim;
            int    a = ctr - 14 < 1 ? 1 : ctr - 14;
            int    b = ctr + 14 > LQ_N - 2 ? LQ_N - 2 : ctr + 14;
            int    j;

            for (j = a; j <= b; j++) {
                double q = (double)(j - ctr) / 6.0;

                lq2_v[j] += amp * dt / (1.0 + q * q * q * q);
            }
        }

        /* the downbeat: one ring dropped in the middle */
        if (drop && k == 0) {
            int j;

            for (j = LQ_N / 2 - 18; j <= LQ_N / 2 + 18; j++) {
                double q = (double)(j - LQ_N / 2) / 7.0;

                lq2_v[j] -= (0.36 + 0.30 * lv) * (0.45 + 0.55 * bass)
                          / (1.0 + q * q * q * q);
            }
        }

        for (i = 1; i < LQ_N - 1; i++) {
            double sl   = (lq2_h[i + 1] - lq2_h[i - 1]) * 0.5 / dx;
            double loss = LQ_DAMP;

            /* too steep to hold: the crest spills, its energy goes into white
             * water, and the water behind it calms */
            if (fabs(sl) > LQ_BREAK_SLOPE) {
                double ex = fabs(sl) - LQ_BREAK_SLOPE;

                loss -= 0.0006 + ex * 0.0025;
                lq2_foam[i] += ex * 0.90;
            }
            lq2_foam[i] *= 0.9994;
            lq2_v[i] *= loss;
            lq2_h[i] += lq2_v[i] * dt;
            if (lq2_h[i] > 0.13) {
                lq2_h[i] = 0.13;
                if (lq2_v[i] > 0.0)
                    lq2_v[i] *= 0.25;
            }
            if (lq2_h[i] < -0.13) {
                lq2_h[i] = -0.13;
                if (lq2_v[i] < 0.0)
                    lq2_v[i] *= 0.25;
            }
        }
    }
}

/* The tank's bounds, bending instead of cutting. The waterline at rest sits
 * close under the top of the box, so a hard clamp there turned the loudest
 * band into a flat cut across the water - which reads as glass, not as water
 * standing up. Past the bound each pixel of swell is worth 0.28 of one, so a
 * crest compresses into the headroom and stays inside the frame. */
static double lq_sy_clamp(double sy, double h)
{
    const double top = h * 0.075, bot = h * 0.50;

    if (sy < top)
        sy = top + (sy - top) * 0.28;
    if (sy > bot)
        sy = bot + (sy - bot) * 0.28;
    return sy;
}

/* the surface row at a fractional column, for anything drawn on it */
static double lq2_at(double xf, int w)
{
    int    i = (int)xf;
    double f;

    if (i < 0)
        i = 0;
    if (i > w - 2)
        i = w - 2;
    f = xf - (double)i;
    if (f < 0.0)
        f = 0.0;
    return lq2_sy[i] * (1.0 - f) + lq2_sy[i + 1] * f;
}

/* One splash crown standing out of the water: nine tongues thrown up from a
 * point on the surface, each with its own height, and the droplets they shed.
 * It grows out of the downbeat and falls back inside half a beat, so the eye
 * reads it as the water answering the record and not as a decoration. */
static void lq2_crown(Cv *c, const UiModel *m, double x0, double by, double amp)
{
    double t = m->elapsed_sec;
    int    i, k;

    /* One sheet of water standing out of the surface with a broken top - not
     * a bundle of lines. It is filled and translucent, and the light is on its
     * top edge, because that is the edge facing the room. */
    {
        /* Five tongues standing out of the crest in a ring, thrown by the water
         * that bulges up under them. Each is thick at its root and drawn to a
         * point, and brighter than the water it comes out of, because the light
         * is behind it - that is the whole reason a splash reads as water. */
        double tips[5][2];
        int    j;

        cv_ell_soft(c, x0, by + 4.0, amp * 0.78, amp * 0.40,
                    108, 200, 198, 46);
        for (i = 0; i < 5; i++) {
            double f    = (double)i / 4.0 * 2.0 - 1.0;
            double hh   = amp * (0.70 + 0.30 * fcosd(f * 1.6 + t * 1.1))
                        * (0.92 + 0.08 * fcosd((double)i * 2.3 - t * 2.0));
            double tipx = x0 + f * amp * 0.52;
            double tipy = by - hh;
            double cxp  = x0 + f * amp * 0.42;
            double cyp  = by - hh * 0.80;
            double px   = x0 + f * amp * 0.26, py = by + 1.0;
            double lastx = px, lasty = py;

            tips[i][0] = tipx;
            tips[i][1] = tipy;
            for (j = 1; j <= 7; j++) {
                double u  = (double)j / 7.0;
                double nx = (1.0 - u) * (1.0 - u) * px
                          + 2.0 * (1.0 - u) * u * cxp + u * u * tipx;
                double ny = (1.0 - u) * (1.0 - u) * py
                          + 2.0 * (1.0 - u) * u * cyp + u * u * tipy;
                double wd = 4.4 * (1.0 - u) * (1.0 - u) + 0.5;

                cv_taper(c, lastx, lasty, nx, ny, wd, wd * 0.90,
                         84, 190, 200, 190);
                cv_taper(c, lastx - wd * 0.60, lasty - 0.4,
                         nx - wd * 0.55, ny - 0.4, 0.5, 0.35, 224, 248, 246, 70);
                lastx = nx;
                lasty = ny;
            }
        }

        /* the droplets the tips throw, each on its own parabola */
        for (i = 0; i < 5; i++) {
            int j;

            for (j = 0; j < 3; j++) {
                double ph = fmod(t * (0.70 + 0.50 * lq2_rnd[(i * 3 + j) & 63])
                               + lq2_rnd[(i * 3 + j + 40) & 63], 1.0);
                ph = 0.16 + 0.84 * ph;      /* already off the tip when it shows */
                double vx = ((double)i - 2.0) * amp * 0.09;
                double vy = -amp * (0.70 + 0.90 * lq2_rnd[(i + j + 13) & 63]);
                double dx = tips[i][0] + vx * ph;
                double dy = tips[i][1] + vy * ph + 4.6 * amp * ph * ph;
                double rr = (1.8 - 1.1 * ph)
                          * (0.7 + 0.5 * lq2_rnd[(i + j + 27) & 63]);

                if (ph < 0.95 && rr > 0.4)
                    cv_ball(c, dx, dy, rr, 48, 138, 158, 195, 242, 242);
            }
        }

        /* the mist the sheet sheds, and the water standing at its feet */
        for (k = 0; k < 9; k++)
            cv_add(c, cv_i(x0 + ((double)k - 4.0) * amp * 0.13),
                   cv_i(by - amp * (0.62 + 0.22 * fsind((double)k + t))),
                   60, 150, 164, 22);

    }
}

/* spray: fine droplets in the air over the tank, thrown by the crown and left
 * hanging where the beat put them */
static void lq2_spray(Cv *c, const UiModel *m, double x0, double by, double amp)
{
    double t  = m->elapsed_sec;
    double lv = (double)m->vis_level;
    int    i;

    for (i = 0; i < 26; i++) {
        double ph = fmod(t * (0.40 + 0.70 * lq2_rnd[i & 63])
                       + lq2_rnd[(i + 31) & 63], 1.0);
        double dx = x0 + (lq2_rnd[(i + 7) & 63] - 0.5) * amp * 1.5 + ph * amp * 0.20;
        double dy = by - ph * (amp * (1.10 + 0.9 * lq2_rnd[(i + 13) & 63]))
                  + 2.2 * amp * ph * ph;
        double a  = (1.0 - ph) * (0.35 + 0.65 * lv) * 110.0;

        if (a > 4.0)
            cv_add(c, cv_i(dx), cv_i(dy), 150, 240, 235, (int)a);
    }
}

/* the ripples the crown leaves: three flattened rings running out from where it
 * stands, drawn as arcs of the surface they bend */
static void lq2_ripples(Cv *c, const UiModel *m, double x0, double by)
{
    double ph = beat_phase(m);
    int    k, i;

    for (k = 0; k < 3; k++) {
        double p  = fmod(ph + (double)k * 0.33, 1.0);
        double rx = 22.0 + p * 120.0;
        double ry = 4.0 + p * 9.0;
        int    a  = (int)((1.0 - p) * 105.0);

        if (a < 5)
            continue;
        for (i = 0; i <= 24; i++) {
            double ang = 3.3416 + (double)i * 0.0873;   /* the near half only */
            double dx  = x0 + fcosd(ang) * rx;
            double dy  = by + 2.0 + fsind(ang) * ry;

            cv_add(c, cv_i(dx), cv_i(dy), 120, 210, 210, a);
        }
    }
}

static void art_liquid(Cv *c, const UiModel *m)
{
    const double w     = (double)c->w;
    const double h     = (double)c->h;
    const double t     = m->elapsed_sec;
    const double lv    = (double)m->vis_level;
    const double pulse = beat_pulse(m);
    /* the water line, lifted above the raw setting by the configured amount -
     * on a 16:9 box the old line left a third of the frame as empty room */
    double base  = h * (LQ_AIR - LQ_LIFT);

    /* The sheet puts the waterline at a fifth of the box and leaves the air
     * above it dark but never black; the configured line sat low enough that
     * the black air was half the frame. */
    if (base > h * 0.215)
        base = h * 0.215;
    /* how many pixels a metre of surface is worth: the shading reads the wave,
     * so the wave has to be big enough on screen to be read */
    const double gain  = h * (LQ_GAIN * 1.45 + LQ_GAIN_LVL * lv);
    const double crestPx = gain * LQ_CREST_M > 4.0 ? gain * LQ_CREST_M : 4.0;
    const int    yf    = cv_i(h * LQ_FLOOR);
    double sy_min = 1e9;
    double x0;
    int    x, y, i;

    if (c->w > LQ_MAXW || c->w < 8 || c->h < 8)
        return;
    if (!lq2_pal_ok)
        lq2_pal_build();
    if (!lq2_rnd_ok)
        lq2_rnd_build();

    lq2_step(m);

    /* A wide, smooth read of the spectrum. The bands are 32 steps and a
     * waterline cannot have a step in it: each of the 97 samples here is the
     * band profile averaged under a raised-cosine window about a fifth of the
     * tank wide, so a bass-only record lifts a broad swell against the left
     * wall instead of cutting a cliff at the edge of band 6. */
    {
        int    s;
        double mn = 1e9;

        for (s = 0; s < 97; s++) {
            double v = (double)s / 96.0, sum = 0.0, wsum = 0.0;
            int    d;

            for (d = -8; d <= 8; d++) {
                double uu  = v + (double)d * 0.0125;
                double wgt = 1.0 + cos(ART_PI * (double)d / 9.0);

                if (uu < 0.0)
                    uu = 0.0;
                if (uu > 1.0)
                    uu = 1.0;
                sum  += band_lin(m->vis_bands_agc, uu) * wgt;
                wsum += wgt;
            }
            lq2_bprof[s] = sum / wsum;
            if (lq2_bprof[s] < mn)
                mn = lq2_bprof[s];
        }
        lq2_bmin = mn;
    }

    /* --- the surface, column by column ------------------------------------ */
    for (x = 0; x < c->w; x++) {
        double u  = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
        double fi = u * (double)(LQ_N - 1);
        int    i0 = (int)fi;
        double fr = fi - (double)i0;
        int    i1 = i0 + 1 < LQ_N ? i0 + 1 : LQ_N - 1;
        double hh, cap, edge, spec, sv;

        if (i0 < 0)
            i0 = 0;
        hh = lq2_h[i0] * (1.0 - fr) + lq2_h[i1] * fr;
        /* The surface carries the spectrum. The tank gives the motion, but its
         * shape used to come from three paddles all fed the same bass average,
         * so every track drew the same wave at a different size. The line now
         * also stands up where its own band is loud - the low end against the
         * left wall, the top end at the right - lifts where that band is
         * spiking over its own average, and jumps at its onset. */
        {
            double fv = u * 96.0;
            int    s0 = (int)fv;
            double sf = fv - (double)s0;

            if (s0 < 0)
                s0 = 0;
            if (s0 > 95)
                s0 = 95;
            sv = lq2_bprof[s0] * (1.0 - sf) + lq2_bprof[s0 + 1] * sf;
        }
        /* Measured from the spectrum's own quietest sample, so the water is
         * only ever pushed up where the record is loud and a silent track is
         * still water at its base instead of a surface pushed away from it. */
        spec = (sv - lq2_bmin) * 0.009 * (0.35 + 0.65 * lv)
             + 0.008 * bkm_clamp(band_lin(m->vis_rel, u) - 1.0, 0.0, 1.5)
             + 0.010 * band_lin(m->vis_onsets, u);
        lq2_spec[x] = spec;
        lq2_fo[x] = lq2_foam[i0] * (1.0 - fr) + lq2_foam[i1] * fr;
        lq2_sl[x] = (lq2_h[i1] - lq2_h[i0]) / (LQ_TANK / (double)(LQ_N - 1));

        /* Capillary chop: four octaves, each answering a different part of the
         * record - the long one the low end, the middle two the mids, the fine
         * one the top - and the waveform a slow wobble under all of it. Slow
         * enough to be sampled properly at 1080p, small enough to be texture. */
        cap = (0.0013 + 0.0017 * lv) * fsind(u * 6.0 + t * 1.2)
            + (0.0010 + 0.0013 * lv) * fsind(u * 11.0 - t * 2.1)
            + (0.0006 + 0.0010 * lv) * LQ_CHOP_MID * (0.35 + 0.65 * lq2_mid)
              * fsind(u * 27.0 + t * 3.4)
            + (0.0003 + 0.0006 * lv) * LQ_CHOP_HIGH * (0.30 + 0.70 * lq2_hi)
              * fsind(u * 43.0 - t * 4.7)
            + 0.0014 * LQ_WOBBLE * (0.4 + 0.6 * lv) * wave_at(m, u);

        lq2_sy[x] = lq_sy_clamp(base - (hh + cap) * gain, h);

        /* the glass edge: a soft shadow inside the wall, and no waterline at all
         * in the last two columns */
        edge = (u < 1.0 - u ? u : 1.0 - u) / 0.055;
        if (edge > 1.0) edge = 1.0;
        /* the glass wall: a dark strip at the edge of the tank, and the water
         * bright again a few centimetres in. It is what gives the volume sides
         * instead of running off the frame. */
        lq2_wall[x] = (0.26 + 0.74 * edge) * (1.0 - 0.55 * (1.0 - LQ_GLASS) * (1.0 - edge));
    }

    for (x = 0; x < c->w; x++)
        lq2_sy[x] = lq_sy_clamp(lq2_sy[x] - lq2_spec[x] * gain, h);

    /* two soft passes, so a crest is a curve and not a row of steps */
    {
        int pass;

        for (pass = 0; pass < 2; pass++) {
            double prev = lq2_sy[0];

            for (x = 1; x < c->w - 1; x++) {
                double cur = lq2_sy[x];

                lq2_sy[x] = (prev + 2.0 * cur + lq2_sy[x + 1]) * 0.25;
                prev = cur;
            }
        }
    }

    /* now the derived tables: curvature, crest height, the light each column
     * carries down, and the caustic phase that makes two neighbouring columns
     * focus differently */
    const double midv = (double)m->vis_mid;

    for (x = 0; x < c->w; x++) {
        int    xa = x > 0 ? x - 1 : x;
        int    xb = x < c->w - 1 ? x + 1 : x;
        double sl = (lq2_sy[xb] - lq2_sy[xa]) * 0.5;
        double cu = lq2_sy[xa] - 2.0 * lq2_sy[x] + lq2_sy[xb];
        double u  = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
        double pool, band, cr;

        lq2_sl[x] = sl;
        /* how much of a crest this column is: the water pushed up, plus the
         * curvature, because a thin crest concentrates light */
        cr = (base - lq2_sy[x]) / crestPx + (-cu) * 0.055;
        if (cr < 0.0) cr = 0.0;
        if (cr > 1.4) cr = 1.4;
        lq2_cr[x] = cr;

        /* The light hanging under the surface. A broad pool toward the left of
         * centre - the lamp the design shows through the water - crossed by
         * slower bands, so the shafts are not a single gaussian. */
        pool = (u - 0.42) / 0.30;
        pool = 1.0 / (1.0 + pool * pool * 1.6);
        band = 0.58 + 0.36 * fsind(u * 5.0 + t * 0.25)
                    + 0.22 * fsind(u * 13.0 - t * 0.45);
        /* the light in the water is the mids': they carry it down from the
         * surface, and a mid that is spiking makes its own stretch brighter */
        lq2_shaft[x] = (0.82 + (0.34 + 0.24 * pool) * band * LQ_GLOW)
                     * (0.62 + 0.38 * cr) * lq2_wall[x]
                     * (0.98 + 0.55 * midv
                        + 0.30 * bkm_clamp(band_lin(m->vis_rel, u) - 1.0, 0.0, 1.5));
        if (lq2_shaft[x] < 0.20)
            lq2_shaft[x] = 0.20;

        lq2_ph[x] = fsind(u * 5.0) * 2.4 + fsind(u * 17.0 + 1.3) * 1.1;

        if (lq2_sy[x] < sy_min) sy_min = lq2_sy[x];
    }

    for (x = 0; x < c->w; x++) {
        double bh = (double)yf - lq2_sy[x];

        lq2_inv[x] = bh > 4.0 ? 1.0 / bh : 0.25;
    }

    /* --- the air, and the body of the water ------------------------------- */
    {
        int ytop = cv_i(sy_min) - 1;

        if (ytop < 0)
            ytop = 0;
        for (y = 0; y < ytop; y++) {
            double u = (double)y / (h > 1.0 ? h - 1.0 : 1.0);
            /* L1: the air over the tank is dark navy, not a void - the comp's
             * whole box is mid-key and 28 % of it is near-black, where this
             * frame was 49 % */
            int    r = (int)(12.0 + 16.0 * u * u);
            int    g = (int)(20.0 + 34.0 * u * u);
            int    b = (int)(32.0 + 58.0 * u * u);

            for (x = 0; x < c->w; x++) {
                double wl = lq2_wall[x];

                cv_put(c, x, y, (int)(r * wl), (int)(g * wl), (int)(b * wl));
            }
        }
    }

    {
        int ytop = cv_i(sy_min) - 1;

        if (ytop < 0)
            ytop = 0;
        for (y = ytop; y < yf; y++) {
            double yy = (double)y + 0.5;
            double ua = (double)y / (h > 1.0 ? h - 1.0 : 1.0);
            int    ar = (int)(5.0 + 11.0 * ua * ua);
            int    ag = (int)(7.0 + 17.0 * ua * ua);
            int    ab = (int)(14.0 + 30.0 * ua * ua);

            for (x = 0; x < c->w; x++) {
                double d, lit, s, e;
                int    di, r, g, b;

                if (yy < lq2_sy[x]) {
                    double wl = lq2_wall[x];

                    cv_put(c, x, y, (int)(ar * wl), (int)(ag * wl), (int)(ab * wl));
                    continue;
                }
                d = (yy - lq2_sy[x]) * lq2_inv[x];
                if (d > 1.0)
                    d = 1.0;
                di = (int)(d * 191.0);
                if (di > 191)
                    di = 191;
                if (di < 0)
                    di = 0;

                /* the light from the surface, falling off with depth. The gain
                 * is capped: past about 1.2 a blue would clip on its own blue
                 * channel and the body would turn cyan wherever it is lit. */
                /* L1: light dies fast with depth. The comp is bright in the top
                 * tenth of the water and navy by a third of the way down; a
                 * shallow linear falloff made the body one lit plate. */
                lit = lq2_shaft[x] * (0.34 + 0.66 * expf(-4.2 * d));
                if (lit > 1.20)
                    lit = 1.20;

                /* Caustics: the surface focuses the light into threads that hang
                 * almost straight down the body and drift sideways as the wave
                 * moves. They are fine on purpose - broad diagonal bands read as
                 * a pattern, and water has no pattern. */
                s = fsind((double)x * 0.026 + (double)y * 0.008
                          + lq2_ph[x] * 0.8 + t * 0.85)
                  + 0.50 * fsind((double)x * 0.058 - (double)y * 0.014
                                 - lq2_ph[x] + t * 1.3);
                if (s > 0.86) {
                    e = (s - 0.86) / 0.64;
                    lit += e * e * 0.20 * lq2_shaft[x]
                         * (d < 0.45 ? 1.0 - d * 2.0 : 0.10);
                }

                /* the light does not reach the last few centimetres: the body
                 * goes dark into the floor instead of stopping at a line */
                if (d > 0.90)
                    lit *= 1.0 - (d - 0.90) * 4.4;

                /* ...and the floor throws some of it back up, which is why the
                 * bottom of the water is lighter than the middle in the design */
                if (d > 0.72) {
                    int up = (int)((d - 0.72) * 190.0 * (0.45 + 0.55 * lv));

                    r += up / 4;
                    g += up * 2 / 3;
                    b += up;
                }

                r = (int)((double)lq2_pal[di][0] * lit);
                g = (int)((double)lq2_pal[di][1] * lit);
                b = (int)((double)lq2_pal[di][2] * lit);

                /* L2: depth haze. The far water is not a darker copy of the near
                 * water, it is a hazier one - without this the body's only depth
                 * cue was the vertical gradient, which is why it read as a
                 * painted panel instead of a volume. */
                {
                    double hz = (0.50 + 0.50 * d) * (9.0 + 22.0 * lv);

                    r += (int)(hz * 0.40);
                    g += (int)(hz * 0.85);
                    b += (int)(hz * 1.25);
                }

                /* the sheen just under the crest: the water is thinnest there
                 * and the rim light comes through it, so the top of the body is
                 * a lit teal band rather than the same blue as the bottom */
                if (d < 0.078) {
                    int add = (int)(LQ_SHEEN * 0.50 * (1.0 - d * 12.8)
                                  * (0.15 + 0.85 * lq2_cr[x])
                                  * (0.70 + 0.45 * fsind((double)x * 0.010 + t * 0.4)));

                    r += add / 3;
                    g += add;
                    b += add * 9 / 10;
                }
                cv_put(c, x, y, r, g, b);
            }
        }
    }

    /* the mirror glow under the surface: the light that came off the underside
     * of the crest and is on its way back down */
    for (x = 0; x < c->w; x++) {
        double a = LQ_REFLECT * 34.0 * (0.25 + 0.75 * lq2_cr[x]);

        if (a < 3.0)
            continue;
        for (y = 4; y <= 13; y++) {
            double f = 1.0 - (double)(y - 4) / 9.0;

            cv_add(c, x, cv_i(lq2_sy[x]) + y, 40, 120, 130, (int)(a * f * f));
        }
    }

    /* the floor's own gradient goes down before the light does, or the light
     * lands under the paint and the net reads as nothing */
    if (yf < c->h - 2)
        cv_vgrad(c, 0, yf, c->w, c->h - yf, 22, 40, 76, 5, 8, 17);

    /* --- L3: the shafts ---------------------------------------------------
     * Light coming down through the surface, widening as it goes: cones of
     * additive haze, one per stretch of the spectrum, so the mids carry the
     * light and the bands fan it out. The references all have this and the look
     * had none - a few drawn lines instead of volumes of light. */
    {
        int s, n;

        for (s = 0; s < 7; s++) {
            double u0 = (double)s / 6.0;
            double sx = w * (0.05 + 0.90 * u0)
                      + fsind(t * 0.19 + (double)s * 1.7) * w * 0.022;
            double sy0 = lq2_at(sx, c->w);
            /* The lamp is on whatever the record is doing: a quiet passage is
             * still a lit tank, and gating the shafts on the mids turned the
             * quiet frame into a void. The mids and the punch ride on top. */
            double inten = (0.55 + 0.45 * band_lin(m->vis_bands_agc, u0))
                         * (0.55 + 0.45 * midv)
                         * (0.75 + 0.45 * band_lin(m->vis_rel, u0));
            double span = (double)yf - sy0;

            if (inten <= 0.02 || span < 8.0)
                continue;
            for (n = 0; n < 22; n++) {
                double f   = (double)n / 21.0;
                double yy  = sy0 + f * span;
                double rx  = w * (0.010 + 0.055 * f) * (0.85 + 0.30 * u0);
                double off = fsind(t * 0.33 + (double)s * 2.1 + f * 3.4) * w * 0.014 * f;

                cv_ell_soft(c, sx + off, yy, rx, h * 0.016,
                            78, 178, 198,
                            (int)(10.0 * inten * (1.0 - 0.30 * f)));
            }
        }
    }

    /* --- L3: the caustic net on the floor ---------------------------------
     * Thin filaments of focused light, with a chromatic edge where two of them
     * cross - the single most recognisable cue in every water reference and the
     * thing this look was missing. */
    if (yf < c->h - 2) {
        double band = (double)c->h - (double)yf;
        int    yy;

        for (yy = 0; yy < cv_i(band); yy += 1) {
            double d = (double)yy / (band > 1.0 ? band : 1.0);
            double fade = (1.0 - 0.60 * d) * (0.30 + 0.70 * lv);

            if (fade <= 0.01)
                continue;
            for (x = 0; x < c->w; x++) {
                double u = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
                /* A caustic is a cell, not a stripe: the product of two crossing
                 * wave trains gives walls between pockets, which is what the
                 * references show. One train alone drew horizontal streaks and
                 * always read as a light band rather than as refracted light. */
                double n = fsind(u * 30.0 + (double)yy * 0.45 + t * 1.10
                                 + lq2_ph[x] * 0.18)
                         * fsind(u * 15.0 - (double)yy * 0.30 - t * 1.45);

                if (n <= 0.52)
                    continue;
                {
                    double e = (n - 0.52) / 0.48;
                    int    a = (int)(e * e * 120.0 * fade);

                    if (a < 3)
                        continue;
                    cv_add(c, x, yf + yy, 78, 172, 172, a);
                    if (e > 0.82)
                        cv_add(c, x, yf + yy, 196, 236, 196, a / 2);
                }
            }
        }
    }

    /* --- L2: what gives the water a size ----------------------------------
     * Motes rising through the volume, near ones bigger and brighter. Without a
     * small thing in the frame, a body of water has no scale at all. */
    {
        int n = (int)(30.0 + 40.0 * (double)m->vis_high);

        for (i = 0; i < n; i++) {
            double ph = fmod(lq2_rnd[i % 96]
                           + t * (0.010 + 0.028 * lq2_rnd[(i + 11) % 96]), 1.0);
            double xu = lq2_rnd[(i + 31) % 96];
            double yy = (double)yf - ph * ((double)yf - h * 0.14);
            double nr = lq2_rnd[(i + 57) % 96];

            cv_add(c, cv_i(xu * w), cv_i(yy), 148, 216, 220,
                   (int)((16.0 + 40.0 * nr) * (0.35 + 0.65 * lv)));
            if (nr > 0.72) {
                cv_add(c, cv_i(xu * w) + 1, cv_i(yy), 140, 200, 208, 10);
                cv_add(c, cv_i(xu * w) - 1, cv_i(yy) + 1, 120, 180, 190, 8);
            }
        }
    }

    /* --- the crest rim ---------------------------------------------------- */
    for (x = 0; x < c->w; x++) {
        double sy  = lq2_sy[x];
        double cr  = lq2_cr[x];
        double sh  = 0.72 + 0.28 * fsind((double)x * 0.017 - t * 2.1);
        double wht = cr * cr > 1.0 ? 1.0 : cr * cr;
        double uv  = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
        /* The comp's brightest 1 % is 135: there is no specular anywhere in the
         * sheet, and a 255 rim was the last thing keeping this frame from
         * matching its value structure. */
        /* One light in the frame. The rim was the brightest thing at x 0.63
         * where the comp puts its brightest at x 0.45, so the window and the
         * rim were fighting for the eye; the rim goes down a stop. */
        int    a   = (int)((66.0 + 46.0 * cr) * sh);
        int    r   = (int)(46.0 + 70.0 * wht);
        int    g   = (int)(132.0 + 26.0 * wht);
        int    b   = (int)(132.0 + 32.0 * wht);
        int    y0  = cv_i(sy);
        double fr  = sy - (double)y0;
        int    k;

        if (a > 255)
            a = 255;
        /* the crest itself: a bright band a few pixels deep, so it reads as the
         * lip of the water and not as a drawn line */
        cv_set(c, x, y0 - 1, (int)(r * 0.50), (int)(g * 0.66), (int)(b * 0.66),
               (int)(a * 0.22));
        cv_set(c, x, y0, r, g, b, (int)(a * (1.0 - fr)));
        cv_set(c, x, y0 + 1, (int)(r * 0.88), g, b, (int)(a * (0.40 + 0.60 * fr)));
        cv_set(c, x, y0 + 2, (int)(r * 0.45), (int)(g * 0.72), (int)(b * 0.72),
               (int)(a * 0.30));

        /* light spills up into the air over the crest, which is the only thing
         * keeping the top of the frame from being a black band */
        for (k = 1; k <= 9; k++)
            cv_add(c, x, y0 - k, r / 3, g / 3, b / 3, (int)(a * 0.12 / (double)k));

        /* white water where a crest has broken, or where this column's band
         * has just hit: the low end throws it at the left wall, the top end at
         * the right one */
        if (lq2_fo[x] * LQ_FOAM + 0.55 * band_lin(m->vis_onsets, uv) > 0.035) {
            double fa = lq2_fo[x] * LQ_FOAM + 0.55 * band_lin(m->vis_onsets, uv);
            int    n  = (int)(fa * 4.0);
            int    j;

            if (n > 3)
                n = 3;
            for (j = 0; j < n; j++) {
                double ox = fsind((double)x * 0.7 + (double)j * 2.1 + t) * 7.0;
                double oy = 1.0 + (double)j * 2.4;

                cv_add(c, cv_i((double)x + ox), cv_i(sy - oy),
                       172, 206, 202, (int)(fa * 74.0));
            }
        }
    }

    /* --- the tank floor --------------------------------------------------- */
    if (yf < c->h - 2) {

        /* the floor line, catching the body's light */
        for (x = 0; x < c->w; x++) {
            double a = (0.30 + 0.70 * lq2_cr[x]) * 60.0 * LQ_GLASS;

            cv_add(c, x, yf, 60, 150, 170, (int)a);
            cv_add(c, x, yf + 1, 40, 96, 120, (int)(a * 0.55));
        }

        /* the caustic net: the surface's own light, come down to the bottom and
         * broken into the moving lines the design shows under the water */
        {
            int k;

            /* Two ribbons of light folded down off the surface: their shape is
             * the crest's own, squashed into the band, so what lands on the
             * floor is the water that is over it and not an unrelated pattern. */
            {
                double band = h - (double)yf;
                int    k;

                for (k = 0; k < 3; k++) {
                    double off = band * (0.30 + 0.20 * (double)k);
                    double sc  = 0.62 - 0.14 * (double)k;

                    /* soft blobs along the ribbon, close enough to merge into
                     * a mottled sheet of light: the design's bottom is lit that
                     * way, in patches, not in drawn lines */
                    for (x = 0; x < c->w; x += 9) {
                        double uu = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
                        double yy = (double)yf + off
                                  + (lq2_sy[x] - base) * sc
                                  + fsind(uu * (5.0 + 3.0 * (double)k)
                                          + t * (0.5 + 0.25 * (double)k)
                                          + (double)k * 2.3) * band * 0.10;
                        double br = (0.62 + 0.38 * lq2_cr[x])
                                  * (0.30 + 0.70 * fabs(fsind(uu * (11.0 + 4.0 * (double)k)
                                                             + t * 1.1 + (double)k)));
                        int    a  = (int)(44.0 * br * (0.55 + 0.45 * lv));

                        if (a < 3)
                            continue;
                        cv_ell_soft(c, (double)x, yy, 30.0, 9.0,
                                    96, 200, 220, a);
                    }
                }
            }

            /* and three fine lines of the same light, crossing the ribbons */
            for (k = 0; k < 3; k++) {
                double band = (h - (double)yf);
                double f1   = 5.0 + 4.0 * (double)k;
                double f2   = 13.0 + 6.0 * (double)k;
                double wa   = band * (0.08 + 0.030 * (double)k);
                double base2 = (double)yf + band * (0.14 + 0.26 * (double)k);

                for (x = 0; x < c->w; x++) {
                    double u  = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
                    double yy = base2
                              + fsind(u * f1 + t * (0.6 + 0.20 * (double)k)
                                      + (double)k * 2.1) * wa
                              + fsind(u * f2 - t * (1.1 + 0.30 * (double)k))
                                * wa * 0.55;
                    double br = fsind(u * (9.0 + 3.0 * (double)k) + t * 1.3
                                      + (double)k * 1.7);
                    int    a, yc;

                    if (br < 0.10)
                        continue;
                    br = (br - 0.10) / 0.90;
                    a = (int)(64.0 * br * br * (0.45 + 0.55 * lv));
                    if (a < 4)
                        continue;
                    yc = cv_i(yy);
                    cv_add(c, x, yc, 76, 180, 206, a / 2);
                    cv_add(c, x, yc - 1, 62, 150, 180, a / 4);
                    cv_add(c, x, yc + 1, 62, 150, 180, a / 4);
                }
            }

            /* the light pooling on the bottom, so the band is not a flat area */
            for (x = 0; x < c->w; x++) {
                double u = (double)x / (double)(c->w > 1 ? c->w - 1 : 1);
                int    a = (int)(22.0 + 13.0 * fsind(u * 6.0 - t * 0.6)
                               + 10.0 * fsind(u * 15.0 + t * 0.9));

                for (y = yf + 2; y < yf + (c->h - yf) / 2; y++)
                    cv_add(c, x, y, 30, 78, 118, a);
            }

            /* one reflected crest, far down, so the floor is not a flat band */
            for (x = 0; x < c->w; x++) {
                double yy = (double)yf + (h - (double)yf)
                          * (0.62 - 0.16 * lq2_cr[x]);

                cv_add(c, x, cv_i(yy), 40, 110, 140, 34);
            }
        }

        /* the tank's bottom corner shadow, so the water sits in a vessel */
        cv_ell_soft(c, w * 0.5, h + h * 0.10, w * 0.62, h * 0.20, 0, 0, 0, 200);
        cv_ell_soft(c, w * 0.5, h + h * 0.14, w * 0.70, h * 0.22, 0, 0, 0, 190);
    }

    /* --- L3: the window ---------------------------------------------------
     * What the tank is looking at through its own surface, and the lightest
     * thing in the design: its brightest 1 % sits at x 0.46, just above a
     * waterline at y 0.18. Two soft ellipses, one inside the other, because a
     * flat disc reads as a lamp. Drawn after the water, so it can spill onto
     * the surface instead of sitting underneath it. */
    {
        double wxc = w * 0.46;
        double wy  = lq2_at(wxc, c->w);
        double wr  = w * 0.150 * (0.88 + 0.12 * fsind(t * 0.63));
        int    a   = (int)(28.0 + 26.0 * lv);

        cv_ell_soft(c, wxc, wy - h * 0.020, wr, h * 0.075, 82, 148, 168, a);
        cv_ell_soft(c, wxc, wy - h * 0.006, wr * 0.55, h * 0.040, 126, 186, 198, a);
        cv_ell_soft(c, wxc, wy + h * 0.030, wr * 0.80, h * 0.055, 62, 128, 148, a / 2);
        /* Next round's first question, recorded so it is not re-derived: a
         * 150,202,210 core at alpha a was added here and changed not one
         * measured number (mean, p99, brightest block all identical), so the
         * window's own region is being overwritten by a layer drawn after it.
         * Find what draws over x 0.45 before tuning the window again. */
    }

    /* --- the splash crown, its spray and the ripples it leaves ------------- */
    x0 = w * 0.33 + fsind(t * 0.31) * w * 0.035;
    {
        double by  = lq2_at(x0, c->w);
        double env = (0.22 + 0.78 * pulse) * (0.35 + 0.65 * lv);
        double amp = h * (0.022 + 0.082 * env);

        if (amp > 2.0) {
            lq2_crown(c, m, x0, by, amp);
            lq2_spray(c, m, x0, by, amp);
            lq2_ripples(c, m, x0, by);
        }
    }

    /* a second, smaller splash near the right wall, the scale the design has
     * there: a few droplets coming off the waterline and falling back */
    {
        double bx = w * 0.945 + fsind(t * 0.43 + 2.0) * w * 0.012;
        double by = lq2_at(bx, c->w);
        int    j;

        for (j = 0; j < 7; j++) {
            double ph = fmod(t * (0.35 + 0.35 * lq2_rnd[(j + 5) & 63])
                           + lq2_rnd[(j + 61) & 63], 1.0);
            double dx = bx + (lq2_rnd[(j + 17) & 63] - 0.5) * 26.0;
            double dy = by - (1.0 - ph) * 12.0 - ph * ph * 26.0 + 26.0 * ph;

            if (ph < 0.92)
                cv_ball(c, dx, dy, 1.3 + 0.9 * lq2_rnd[(j + 33) & 63],
                        50, 130, 150, 180, 235, 235);
        }
        cv_add(c, cv_i(bx), cv_i(by) - 1, 180, 240, 235, 60);
    }

    /* --- caustic glints inside the body ----------------------------------- */
    /* the top end is the small bright things: more of them, moving faster, the
     * brighter the treble is, where they used to be a fixed 44 driven only by
     * the level */
    {
    const double hi   = (double)m->vis_high;
    const int    ngl  = (int)(18.0 + 34.0 * hi);

    for (i = 0; i < ngl; i++) {
        double u  = fmod(lq2_rnd[i % 64] * 1.7
                       + t * (0.020 + 0.040 * lq2_rnd[(i + 26) % 64]) * (0.35 + 1.6 * hi), 1.0);
        double v  = fmod(lq2_rnd[(i + 52) & 63]
                       + t * (0.045 + 0.030 * lq2_rnd[(i + 70) & 63]) * (0.40 + 1.4 * hi), 1.0);
        int    gx = cv_i(u * w);
        double gy = lq2_sy[gx < 0 ? 0 : gx > c->w - 1 ? c->w - 1 : gx];
        double a  = fsind(t * 2.0 + (double)i * 1.7);

        if (a < 0.25 || gy >= (double)yf - 2.0)
            continue;
        cv_add(c, gx, cv_i(gy + v * ((double)yf - gy)),
               150, 240, 232,
               (int)((a - 0.25) * 72.0 * (0.4 + 0.6 * lv) * (0.30 + 0.90 * hi)));
    }
    }

    /* --- the glass itself ------------------------------------------------- */
    {
        double lx = w * 0.055, rx = w - w * 0.055;
        double a  = 78.0 * LQ_GLASS;
        int    k;

        /* The wall shading is laid over the finished picture, not multiplied
         * into each pass: every pass that painted near the edge had its own
         * idea of how dark the glass was, and the floor band painted straight
         * over it. One pass at the end cannot disagree with itself. */
        for (k = 0; k < cv_i(w * 0.055); k++) {
            double f = 1.0 - (double)k / (w * 0.055);
            int    al = (int)(120.0 * f * f * LQ_GLASS);

            if (al <= 0)
                continue;
            for (y = 0; y < c->h; y++) {
                cv_set(c, k, y, 0, 0, 0, al);
                cv_set(c, c->w - 1 - k, y, 0, 0, 0, al);
            }
        }

        /* the inner edge of the glass catches the body's light: one bright
         * line down each side, strongest where the water is */
        for (y = 0; y < c->h; y++) {
            double f = (double)y < lq2_sy[0] ? 0.55 : 1.0;

            cv_add(c, cv_i(lx), y, 96, 168, 186, (int)(a * f));
            cv_add(c, cv_i(rx), y, 96, 168, 186, (int)(a * f));
            cv_add(c, cv_i(lx) + 1, y, 60, 110, 130, (int)(a * 0.35 * f));
            cv_add(c, cv_i(rx) - 1, y, 60, 110, 130, (int)(a * 0.35 * f));
        }
        /* the meniscus where the water meets the glass on each side */
        for (x = 0; x < cv_i(w * 0.055); x++) {
            double f = (double)x / (w * 0.055);

            cv_add(c, x, cv_i(lq2_sy[0]) - 1, 170, 236, 230, (int)(110.0 * (1.0 - f)));
            cv_add(c, c->w - 1 - x, cv_i(lq2_sy[c->w - 1]) - 1,
                   170, 236, 230, (int)(110.0 * (1.0 - f)));
        }
    }

    /* the air is not empty: a little dust hangs over the water */
    art_sparks(c, m, 0.0, w, h * 0.04, base - h * 0.01, 16, 150, 220, 230);
}

/* ------------------------------------------------------------------ flag -- */

/* A wall of silk in a black room, lit from behind. The folds are what you see:
 * each one is brighter where the cloth is thin and darker in the crease, and
 * the hem drags the whole sheet. The bands drive the fold amplitude, so the
 * cloth breathes with the record. */
/* ------------------------------------------------------------------ flag --- */

/* The crimson flag, airborne in one spotlight over a dark stage.
 *
 * The cloth is a real surface: a 44 by 22 mesh displaced by three travelling
 * waves, with a normal per cell taken from its own tangents, so the folds are
 * shaded by where they turn and the spotlight rakes across them. The stars sit
 * on that surface and move with it. Where the cloth turns away from the lamp it
 * is lit from behind instead, which is the glow the design shows through the
 * thin places, and the rim is cool against the warm red. The floor takes the
 * whole thing down again, and the beam and the dust are the only things in the
 * air. */

#define FG2_U 44
#define FG2_V 22

static double fg2_rand(double x)
{
    double s = fsind(x * 31.7) * 43758.5453;

    return s - floor(s);
}

/* the cloth: the free edge travels further than the hoist, as a flag does */
static double fg2_h(double u, double v, double t)
{
    double amp = 0.10 + 0.90 * u;

    return amp * (0.78 * fsind(u * 2.6 - t * 1.05 + v * 2.3)
                + 0.30 * fsind(u * 5.1 + v * 1.1 - t * 0.60)
                + 0.14 * fsind(u * 10.0 - t * 1.9 + v * 3.4));
}

static void art_flag(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double fx0 = w * 0.300, fy0 = h * 0.150;
    double fw  = w * 0.380, fh  = h * 0.500;
    double floor_y = h * 0.795;
    static double px[FG2_U + 1][FG2_V + 1];
    static double py[FG2_U + 1][FG2_V + 1];
    static double pz[FG2_U + 1][FG2_V + 1];
    const double lx = -0.34, ly = -0.72, lz = 0.60;
    int    i, j;

    /* the stage: black, with a cold breath at the back so the cloth has an
     * edge to sit against */
    cv_vgrad(c, 0, 0, c->w, c->h, 7, 8, 11, 3, 3, 5);
    cv_ell_soft(c, w * 0.52, h * 0.30, w * 0.30, h * 0.34, 30, 36, 48, 58);
    cv_ell_soft(c, w * 0.50, h * 0.06, w * 0.26, h * 0.28, 60, 70, 92, 46);

    /* the beam the flag hangs in */
    cv_poly(c, (double[]){ w * 0.470, w * 0.570, w * 0.740, w * 0.300 },
               (double[]){ -h * 0.02, -h * 0.02, floor_y, floor_y }, 4,
            208, 216, 238, 9);
    cv_beam_add(c, w * 0.520, -h * 0.02, w * 0.480, floor_y,
                w * 0.016, w * 0.105, 226, 232, 250, 14);
    cv_beam_add(c, w * 0.520, -h * 0.02, w * 0.500, floor_y,
                w * 0.008, w * 0.048, 240, 244, 255, 18);
    cv_ell_soft(c, w * 0.520, h * 0.02, w * 0.075, h * 0.055, 232, 238, 252, 40);

    /* the mesh, once, and then its cells */
    for (j = 0; j <= FG2_V; j++) {
        for (i = 0; i <= FG2_U; i++) {
            double u = (double)i / FG2_U, v = (double)j / FG2_V;
            double z = fg2_h(u, v, t) * 0.90;

            px[i][j] = fx0 + u * fw + z * w * 0.026;
            py[i][j] = fy0 + v * fh + z * h * 0.052;
            pz[i][j] = z;
        }
    }

    for (j = 0; j < FG2_V; j++) {
        for (i = 0; i < FG2_U; i++) {
            double u0 = (double)i / FG2_U, u1 = (double)(i + 1) / FG2_U;
            double v0 = (double)j / FG2_V, v1 = (double)(j + 1) / FG2_V;
            double zx = (fg2_h(u1, v0, t) - fg2_h(u0, v0, t)) * 0.90;
            double zy = (fg2_h(u0, v1, t) - fg2_h(u0, v0, t)) * 0.90;
            double nx, ny, nz, nl, diff, spec, trans, rim, cr, cg, cb;
            double xs[4], ys[4];

            /* the cell's own normal, from its tangents across and down */
            nx = -zx * 26.0;
            ny = -zy * 20.0;
            nz = 1.0;
            nl = sqrt(nx * nx + ny * ny + nz * nz);
            nx /= nl; ny /= nl; nz /= nl;

            diff  = nx * lx + ny * ly + nz * lz;
            rim   = 1.0 - fabs(nz);
            if (diff < 0.0) {
                trans = -diff;
                trans = trans * trans;
                diff  = 0.0;
            } else {
                trans = 0.0;
            }
            spec = diff * diff;
            spec = spec * spec;                 /* silken, not glossy */
            spec *= 0.55;

            /* The cloth is the flag, sampled where this cell sits: thirteen
             * stripes and the blue canton in the top hoist corner. Before this
             * the sheet was dyed one crimson and carried sixteen stars
             * anywhere on it, so a look called FLAG had no canton and no
             * stripes at all - which is how the American flag went missing
             * from its own look (owner, 2026-11-27). */
            {
                double um2 = (u0 + u1) * 0.5, vm2 = (v0 + v1) * 0.5;
                double ar, ag, ab;
                int    stripe = (int)(vm2 * 13.0);
                int    canton = (um2 < 0.40 && vm2 < 7.0 / 13.0);

                if (canton) {
                    ar = 44.0; ag = 52.0; ab = 122.0;      /* the union blue */
                } else if (stripe & 1) {
                    ar = 178.0; ag = 28.0; ab = 44.0;      /* old glory red */
                } else {
                    ar = 236.0; ag = 232.0; ab = 226.0;    /* the white */
                }
                /* The cloth is thin, so what is behind it comes through, and
                 * the white stripes glow hardest because they let the most
                 * light past. */
                {
                    double lit = 0.16 + 1.02 * diff;
                    double g2  = trans * 0.55 * (0.35 + 0.65 * (ar / 236.0));

                    cr = ar * lit + 210.0 * g2 + 42.0 * rim * rim + 210.0 * spec;
                    cg = ag * lit + 198.0 * g2 + 58.0 * rim * rim + 196.0 * spec;
                    cb = ab * lit + 176.0 * g2 + 96.0 * rim * rim + 190.0 * spec;
                }
                if (cr > 255.0) cr = 255.0;
                if (cg > 255.0) cg = 255.0;
                if (cb > 255.0) cb = 255.0;
            }

            xs[0] = px[i][j];     ys[0] = py[i][j];
            xs[1] = px[i + 1][j]; ys[1] = py[i + 1][j];
            xs[2] = px[i + 1][j + 1]; ys[2] = py[i + 1][j + 1];
            xs[3] = px[i][j + 1]; ys[3] = py[i][j + 1];
            cv_poly(c, xs, ys, 4, (int)cr, (int)cg, (int)cb, 255);

            /* the cool rim along the silhouette, and the crease shadow where a
             * fold turns away from the lamp */
            if (rim > 0.34)
                cv_line(c, xs[3], ys[3], xs[2], ys[2], 1.2,
                        132, 168, 220, (int)(150.0 * rim));
            if (diff < 0.10)
                cv_line(c, xs[0], ys[0], xs[1], ys[1], 1.6,
                        24, 4, 8, (int)(90.0 * (0.10 - diff) * 10.0));
            (void)u0; (void)v0;
        }
    }

    /* Fifty stars: nine rows of six and five in the canton, on the cloth and
     * carried by it. Sixteen stars scattered wherever the noise put them is
     * what the old sheet had; a flag's field is a grid, and the grid is the
     * part the eye recognises at a glance. */
    {
        int row, coln;

        for (row = 0; row < 9; row++) {
            int cols = (row & 1) ? 5 : 6;

            for (coln = 0; coln < cols; coln++) {
                double u = 0.034 + (double)coln * 0.0667
                         + ((row & 1) ? 0.0334 : 0.0);
                double v = 0.030 + (double)row * 0.0595;
                double z = fg2_h(u, v, t) * 0.42;
                double s = 1.0 + z * 1.30;
                double sx = fx0 + u * fw * s + z * w * 0.010;
                double sy = fy0 + v * fh * s + z * h * 0.045;

                star_shape(c, sx, sy, h * 0.0072, 0.0, 246, 242, 236, 245);
                cv_soft(c, sx, sy, h * 0.011, 255, 246, 238,
                        (int)(18.0 + 24.0 * lv));
            }
        }
    }

    /* the pole, its cap, and the ring the cloth is seized to */
    cv_rect(c, cv_i(fx0) - 9, cv_i(h * 0.055), 9, cv_i(floor_y - h * 0.055),
            30, 30, 34, 255);
    cv_rect(c, cv_i(fx0) - 8, cv_i(h * 0.055), 3, cv_i(floor_y - h * 0.055),
            96, 98, 106, 255);
    cv_rect(c, cv_i(fx0) - 2, cv_i(h * 0.055), 2, cv_i(floor_y - h * 0.055),
            12, 12, 14, 255);
    cv_ball(c, fx0 - 5, h * 0.052, h * 0.016, 60, 62, 68, 210, 214, 224);
    for (j = 0; j < 9; j++)
        cv_rect(c, cv_i(fx0) - 9, cv_i(h * (0.10 + 0.08 * (double)j)), 9, 2,
                14, 14, 16, 255);

    /* the floor: a polished dark slab, the cast shadow, and the whole flag
     * taken down into it upside down */
    cv_rect(c, 0, cv_i(floor_y), c->w, c->h - cv_i(floor_y), 6, 7, 9, 255);
    cv_ell_soft(c, w * 0.50, floor_y + h * 0.020, w * 0.26, h * 0.030,
                2, 2, 3, 180);
    cv_ell_soft(c, w * 0.50, floor_y + h * 0.006, w * 0.34, h * 0.010,
                120, 126, 150, 18);

    fx_reflect(c, floor_y, 1.00, 2.2);
    for (j = 0; j < 26; j++) {
        double d = (double)j / 25.0;
        int    y = cv_i(floor_y + (double)j * (h - floor_y) / 26.0);

        cv_rect(c, 0, y, c->w, 2, 2, 2, 3, (int)(10.0 + 96.0 * d));
    }
    cv_ell_soft(c, w * 0.52, floor_y + h * 0.010, w * 0.20, h * 0.012,
                150, 60, 70, 18);

    /* dust in the beam */
    art_sparks(c, m, w * 0.30, w * 0.74, h * 0.02, floor_y, 34, 236, 232, 240);
    for (i = 0; i < 16; i++) {
        double dx = w * (0.34 + 0.32 * fg2_rand((double)i * 7.0));
        double dy = h * fmod(fg2_rand((double)i * 3.0) + t * 0.012, 0.80);
        double fl = 0.4 + 0.6 * fsind(t * 2.4 + (double)i * 1.7);

        cv_soft(c, dx, dy, h * 0.004 * (1.0 + fl), 244, 240, 236,
                (int)(18.0 + 60.0 * fl));
    }
}

/* ------------------------------------------------------------ world plates -- */

/* A world drawn by hand measured flat beside its design: 95% of neighbouring
 * pixels within three levels of each other, a third of the fine detail, no
 * highlight above 125 against the design's 154. Fills cannot invent what a lens
 * gives for free, so every look's world arrives as a generated photograph and
 * this is the one path that brings one in: load once, crop to the canvas
 * aspect, scale, grade, vignette, and hand the frame a plate it can copy.
 *
 * The files live in assets/vis (the Makefile's assets/** rule already stages
 * them into the package; the console mounts them at /app0), and the host
 * preview runs either from preview/ or from the project root. */

typedef struct {
    unsigned char *px;      /* RGB, three bytes a pixel */
    int            w, h;
    int            tried;   /* a missing file is remembered, not retried */
} VisPlate;

static int vp_load(VisPlate *v, const char *name)
{
    char cand[3][160];
    int  i;

    if (v->px)
        return 1;
    if (v->tried)
        return 0;
    v->tried = 1;
    snprintf(cand[0], sizeof cand[0], "assets/vis/%s", name);
    snprintf(cand[1], sizeof cand[1], "../assets/vis/%s", name);
    snprintf(cand[2], sizeof cand[2], "/app0/assets/vis/%s", name);
    for (i = 0; i < 3; i++) {
        int           n = 0;
        unsigned char *d = stbi_load(cand[i], &v->w, &v->h, &n, 3);

        if (d && v->w > 0 && v->h > 0) {
            v->px = d;
            return 1;
        }
        if (d)
            stbi_image_free(d);
    }
    v->w = v->h = 0;
    return 0;
}

/* Crop the source to the canvas aspect (anchor 0 top, 1 bottom), scale it in,
 * grade it and vignette it. Once per canvas size, never per frame. */
static void vp_bake(Cv *d, const VisPlate *v, double anchor)
{
    int   *cx, *cy;
    double oa = (double)d->w / (double)d->h;
    double ia = (double)v->w / (double)v->h;
    int    cw, ch, x0, y0, x, y;

    if (!v->px || d->w < 1 || d->h < 1)
        return;
    if (ia > oa) { cw = (int)((double)v->h * oa); ch = v->h;
                   x0 = (v->w - cw) / 2;           y0 = 0; }
    else         { cw = v->w;                      ch = (int)((double)v->w / oa);
                   x0 = 0; y0 = (int)((double)(v->h - ch) * anchor); }
    cx = (int *)malloc(sizeof(int) * (size_t)d->w);
    cy = (int *)malloc(sizeof(int) * (size_t)d->h);
    if (!cx || !cy) {
        free(cx);
        free(cy);
        return;
    }
    for (x = 0; x < d->w; x++)
        cx[x] = (x0 + (int)((double)x * cw / d->w)) * 3;
    for (y = 0; y < d->h; y++)
        cy[y] = y0 + (int)((double)y * ch / d->h);
    for (y = 0; y < d->h; y++) {
        const unsigned char *row = v->px + (size_t)cy[y] * (size_t)v->w * 3;
        unsigned char       *dst = d->p + (size_t)y * (size_t)d->w * 4;
        double vy = ((double)y / d->h - 0.5) * 2.0;

        for (x = 0; x < d->w; x++) {
            const unsigned char *q = row + cx[x];
            double vx = ((double)x / d->w - 0.5) * 2.0;
            double vig = 1.0 - 0.42 * (vx * vx * 0.55 + vy * vy * 0.55);
            int    rr, gg, bb;

            if (vig < 0.35) vig = 0.35;
            /* cold shadows, the highlights left where the light put them */
            rr = (int)(q[0] * vig * 0.94) + 2;
            gg = (int)(q[1] * vig * 1.00) + 3;
            bb = (int)(q[2] * vig * 1.06) + 5;
            dst[0] = (unsigned char)(rr > 255 ? 255 : rr);
            dst[1] = (unsigned char)(gg > 255 ? 255 : gg);
            dst[2] = (unsigned char)(bb > 255 ? 255 : bb);
            dst[3] = 255;
            dst += 4;
        }
    }
    free(cx);
    free(cy);
}

/* Bilinear luminance sample: u wraps, v clamps. This is how a material gets
 * onto a surface the frame draws - the shell under the creature's shading. */
static double vp_sample(const VisPlate *v, double u, double w)
{
    double fx, fy, a, b, c2, d2;
    int    x0, y0, x1, y1;
    const unsigned char *r0, *r1;

    if (!v->px || v->w < 2 || v->h < 2)
        return 0.72;
    if (!(u == u) || !(w == w))                  /* NaN: the caller had no radius */
        return 0.72;
    u = u - floor(u);
    u = u < 0.5 ? u * 2.0 : (1.0 - u) * 2.0;     /* mirrored, so no seam */
    if (w < 0.0) w = 0.0;
    if (w > 1.0) w = 1.0;
    fx = u * (double)(v->w - 1);
    fy = w * (double)(v->h - 1);
    x0 = (int)fx;
    y0 = (int)fy;
    x1 = x0 + 1 < v->w ? x0 + 1 : 0;
    y1 = y0 + 1 < v->h ? y0 + 1 : v->h - 1;
    if (x0 >= v->w) x0 = v->w - 1;
    fx -= (double)x0;
    fy -= (double)y0;
    r0 = v->px + (size_t)y0 * (size_t)v->w * 3;
    r1 = v->px + (size_t)y1 * (size_t)v->w * 3;
    a = (0.2126 * r0[x0 * 3] + 0.7152 * r0[x0 * 3 + 1] + 0.0722 * r0[x0 * 3 + 2]) / 255.0;
    b = (0.2126 * r0[x1 * 3] + 0.7152 * r0[x1 * 3 + 1] + 0.0722 * r0[x1 * 3 + 2]) / 255.0;
    c2 = (0.2126 * r1[x0 * 3] + 0.7152 * r1[x0 * 3 + 1] + 0.0722 * r1[x0 * 3 + 2]) / 255.0;
    d2 = (0.2126 * r1[x1 * 3] + 0.7152 * r1[x1 * 3 + 1] + 0.0722 * r1[x1 * 3 + 2]) / 255.0;
    return (a + (b - a) * fx) + ((c2 + (d2 - c2) * fx) - (a + (b - a) * fx)) * fy;
}

/* Film grain over the whole frame. The plate has the texture a lens gives; the
 * drawn parts did not, so the composite read as two pictures stacked. Four
 * tiles of noise, cycled, cost a lookup per pixel. */
static unsigned char s_vp_grain[4][256 * 256];
static int           s_vp_grain_ok;

static void vp_grain_build(void)
{
    unsigned int seed = 0x9E3779B9u;
    int          k, i;

    for (k = 0; k < 4; k++) {
        for (i = 0; i < 256 * 256; i++) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            s_vp_grain[k][i] = (unsigned char)(seed >> 24);
        }
    }
    s_vp_grain_ok = 1;
}

static void vp_grain(Cv *c, int phase)
{
    int                  x, y;
    unsigned char       *d = c->p;
    const unsigned char *t;

    if (!s_vp_grain_ok)
        vp_grain_build();
    t = s_vp_grain[phase & 3];
    for (y = 0; y < c->h; y++) {
        const unsigned char *tr = t + ((y & 255) << 8);

        for (x = 0; x < c->w; x++) {
            int g = (int)(tr[x & 255] & 15) - 7;

            if (g) {
                int rr = d[0] + g, gg = d[1] + g, bb = d[2] + g;

                d[0] = (unsigned char)(rr < 0 ? 0 : rr > 255 ? 255 : rr);
                d[1] = (unsigned char)(gg < 0 ? 0 : gg > 255 ? 255 : gg);
                d[2] = (unsigned char)(bb < 0 ? 0 : bb > 255 ? 255 : bb);
            }
            d += 4;
        }
    }
}

/* ------------------------------------------------------------------ worm -- */

/* The trench, and the thing crossing it.
 *
 * A tube: a path from the silt at the lower left up into the dark at the upper
 * right, swept with a cross-section that is shaded like a cylinder - the light
 * from the surface catches the top-left of every section, the underside falls
 * away to nothing - so the body has volume instead of being an outlined shape.
 *
 * Between the sections sit the seams: thin rings of its own light, drawn where
 * two plates meet, brightest where they turn away from the eye. Under it the
 * silt takes a long contact shadow; above it a shaft comes down through the
 * water and the marine snow drifts through the beam.
 *
 * The world is a photograph and the shell is one too: the body's light is
 * modulated by a generated macro texture of wet chitin, so the plates carry
 * scratches and droplets and put real specular cores on the surface instead of
 * one smooth gradient across it. */

static VisPlate       s_wm2_world;
static VisPlate       s_wm2_shell;
static unsigned char *s_wm2_plate;
static size_t         s_wm2_cap;
static int            s_wm2_w, s_wm2_h;
static double         s_wm2_shade[65];

/* the shell: 0..1 luminance of the material under a point on the body */
static double wm2_tex(double s, double un, double t)
{
    double tex;

    if (!vp_load(&s_wm2_shell, "12-worm-shell.jpg"))
        return 0.72;                          /* no material: a flat shell */
    tex = vp_sample(&s_wm2_shell, s * 2.4 + un * 0.05 + t * 0.015,
                    (un + 1.0) * 0.5);
    return tex * tex;
}

static int wm2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i;

    if (s_wm2_plate && s_wm2_w == c->w && s_wm2_h == c->h)
        return 1;
    if (!s_wm2_plate || s_wm2_cap < need) {
        free(s_wm2_plate);
        s_wm2_plate = cv_alloc(c->w, c->h);
        s_wm2_cap   = s_wm2_plate ? need : 0;
        s_wm2_w = 0;
        s_wm2_h = 0;
    }
    if (!s_wm2_plate)
        return 0;
    s_wm2_w = c->w;
    s_wm2_h = c->h;

    p.p = s_wm2_plate;
    p.w = c->w;
    p.h = c->h;

    if (vp_load(&s_wm2_world, "12-worm.jpg")) {
        vp_bake(&p, &s_wm2_world, 0.55);
        return 1;
    }

    /* No plate on disk: the procedural trench stands in, so a build without
     * the asset still has WORM instead of a black screen. */
    cv_vgrad(&p, 0, 0, p.w, p.h, 6, 12, 18, 8, 20, 26);
    cv_soft(&p, w * 0.46, h * 0.10, w * 0.26, 60, 130, 150, 40);
    cv_beam_add(&p, w * 0.42, -h * 0.05, w * 0.30, h * 0.95,
                w * 0.05, w * 0.20, 120, 200, 210, 26);
    for (i = 0; i < 26; i++) {
        double f = (double)i / 26.0;
        double y = h * (0.02 + 0.98 * f);

        cv_soft(&p, w * (0.02 + 0.05 * fsind(f * 5.0)), y, w * (0.10 + 0.03 * fsind(f * 7.0)),
                2, 5, 7, 200);
        cv_soft(&p, w * (0.98 - 0.05 * fsind(f * 4.0 + 1.0)), y,
                w * (0.10 + 0.03 * fsind(f * 6.0)), 2, 5, 8, 190);
    }
    cv_vgrad(&p, 0, cv_i(h * 0.80), p.w, cv_i(h * 0.20), 24, 30, 30, 8, 12, 14);
    for (i = 0; i < 900; i++) {
        double x = w * (double)((i * 7919) % 1000) / 1000.0;
        double y = h * (0.805 + 0.19 * (double)((i * 104729) % 991) / 991.0);
        int    a = 18 + (i * 13) % 40;

        cv_add(&p, cv_i(x), cv_i(y), a, (int)(a * 1.2), (int)(a * 1.2), 120);
    }
    cv_soft(&p, w * 0.42, h * 0.86, w * 0.34, 40, 70, 70, 40);
    return 1;
}

/* the cross-section shading: 0 at the silhouette, 1 where the light lands */
static void wm2_shade_build(void)
{
    int i;

    for (i = 0; i < 65; i++) {
        double u = (double)i / 64.0 * 2.0 - 1.0;     /* -1 top, +1 bottom */
        double z = 1.0 - u * u;
        double band, lit;

        if (z < 0.0)
            z = 0.0;
        /* one band of light across the upper surface, not a gradient over the
         * whole section: the shell is near black and only the top catches the
         * shaft */
        band = 1.0 - fabs(u + 0.42) / 0.72;
        if (band < 0.0)
            band = 0.0;
        band = band * band * (3.0 - 2.0 * band);      /* smoothstep */
        lit = 0.07 + 0.93 * band * (0.30 + 0.70 * z);
        if (lit > 1.0)
            lit = 1.0;
        s_wm2_shade[i] = lit;
    }
}

/* the body follows this path: silt at the lower left, dark at the upper right,
 * with a slow bow that breathes with the level */
static void wm2_pt(double w, double h, double s, double t, double bp,
                   double *x, double *y, double *r)
{
    *x = w * (0.10 + 0.70 * s);
    *y = h * (0.845 - 0.585 * s + 0.05 * fsind(s * 2.6 + t * 0.4));
    *r = h * (0.105 - 0.030 * s) * (0.94 + 0.10 * bp)
       * (0.975 + 0.035 * fabs(fsind(s * 28.0)));
    if (s > 0.945) {                       /* the head, rounded off */
        double d = (s - 0.945) / 0.055;

        *r *= sqrt(1.0 - d * d > 0.0 ? 1.0 - d * d : 0.0);
    }
    if (s < 0.030) {                       /* the tail, sinking into the silt */
        double d = (0.030 - s) / 0.030;

        *r *= sqrt(1.0 - d * d > 0.0 ? 1.0 - d * d : 0.0);
    }
}

/* WORM - rebuilt from the word, 2026-11-27.
 *
 * The word is the whole brief: a worm, on the ground, flopping about because
 * music is playing. What was here before was one upright tube with a rounded
 * end, and the owner's note on 2026-11-27 was exact about what that reads as.
 * An earthworm does not read as anything else if it has the three things an
 * earthworm actually has: a long body of visible rings, a pale saddle band a
 * third of the way down from the head, and a head that is a mouth more than a
 * face. Every one of those is geometry here, not a texture.
 *
 * The body is a spine of 72 samples from tail to head. The tail lies on the
 * ground; from two thirds along, the head lifts and holds itself up, and that
 * is where the dancing happens - it sways with the bass and dips on the beat.
 * Rings are drawn as dark arcs perpendicular to the spine at every third
 * sample, so they bend with the body instead of sliding over it. The saddle is
 * four pale rings. The head is a small ball with a mouth line and two eyes.
 */
static void art_worm(Cv *c, const UiModel *m)
{
    double t    = m->elapsed_sec;
    double lv   = (double)m->vis_level;
    double bass = (double)m->vis_bass;
    double hit  = (double)m->vis_bass_hit;
    double bp   = beat_pulse(m);
    double w    = (double)c->w, h = (double)c->h;
    double gy   = h * 0.840;
    enum { N = 72 };
    double sx[N + 1], sy[N + 1], sr[N + 1];
    int    i;

    /* ---- the ground: damp earth under one warm lamp ---------------------- */
    cv_vgrad(c, 0, 0, c->w, c->h, 16, 14, 13, 4, 3, 3);
    cv_ell_soft(c, w * 0.44, h * 0.30, w * 0.46, h * 0.30, 46, 34, 26, 40);
    cv_ell_soft(c, w * 0.40, h * 0.10, w * 0.24, h * 0.20, 84, 58, 40, 26);

    /* the soil itself, below the horizon line: a dark plane with grit in it */
    cv_rect(c, 0, cv_i(gy), c->w, c->h - cv_i(gy), 0, 0, 0, 0);
    {
        int x, y;

        for (y = cv_i(gy); y < c->h; y++) {
            double d = ((double)y - gy) / (h - gy);

            cv_rect(c, 0, y, c->w, 1,
                    (int)(10 + 6 * d), (int)(9 + 5 * d), (int)(8 + 4 * d), 255);
        }
        for (i = 0; i < 150; i++) {
            double gx = fmod((double)i * 97.13, w);
            double gd = fmod((double)i * 41.7, 1.0);
            int    yy = cv_i(gy + 4.0 + gd * (h - gy - 6.0));

            cv_add(c, cv_i(gx), yy, 70, 60, 48,
                   (int)(16.0 + 34.0 * fmod((double)i * 13.3, 1.0)));
            if (i % 7 == 0)
                cv_soft(c, gx, (double)yy, 1.6 + 2.0 * gd, 120, 96, 70,
                        (int)(10 + 20 * lv));
        }
    }

    /* ---- the spine ------------------------------------------------------- */
    {
        double swing = h * (0.030 + 0.030 * bass + 0.020 * hit);

        for (i = 0; i <= N; i++) {
            double s  = (double)i / (double)N;
            double up = s < 0.62 ? 0.0 : (s - 0.62) / 0.38;
            double lift = up * up * 0.300 * h;      /* the head comes up */
            double wave = fsind(s * 5.4 - t * 2.05) * swing * (0.30 + 0.70 * s)
                        + fsind(s * 11.0 + t * 1.30) * swing * 0.22;
            double dip  = bp * h * 0.026 * up;

            sx[i] = w * (0.105 + 0.780 * s);
            sy[i] = gy - h * 0.030 - lift - wave - dip;
            /* thick in the middle, thin at the tail, a head with some mass */
            sr[i] = h * (0.008 + 0.030 * sin(3.14159 * pow(s, 0.72)));
            if (s > 0.90)
                sr[i] *= 1.0 + (s - 0.90) * 2.6;   /* the head is a knob */
            /* peristalsis: the body swells and thins in a wave that travels
             * tail to head, which is the one motion a worm always has */
            sr[i] *= 1.0 + 0.085 * fsind(s * 17.0 - t * 4.6);
        }
    }

    /* ---- the shadow it throws, before the body is laid over it ----------- */
    for (i = 0; i <= N; i += 2) {
        double d = (gy - sy[i]) / (h * 0.30);

        if (d < 0.0) d = 0.0;
        if (d > 1.0) d = 1.0;
        cv_ell_soft(c, sx[i] + d * w * 0.020, gy + h * 0.012 + d * h * 0.010,
                    sr[i] * (1.9 - d * 0.5), sr[i] * (0.42 - d * 0.10),
                    0, 0, 0, (int)(150 - 90 * d));
    }

    /* ---- the body, tail first so the head sits over everything ---------- */
    for (i = 0; i <= N; i++) {
        double s   = (double)i / (double)N;
        double lit = 0.30 + 0.70 * s;
        int    br  = (int)(150 + 46 * lit);
        int    bg  = (int)(72 + 62 * lit);
        int    bb  = (int)(72 + 62 * lit);

        /* a damp skin, so every ring gets its own highlight */
        cv_ball(c, sx[i], sy[i], sr[i], br, bg, bb,
                (int)(150 + 90 * lit), (int)(96 + 90 * lit),
                (int)(94 + 86 * lit));
        /* the dark line between rings, every third sample, drawn across the
         * body so it follows the bend */
        if (i > 0 && i < N && i % 3 == 0) {
            double nx = sy[i - 1] - sy[i + 1];
            double ny = sx[i + 1] - sx[i - 1];
            double nl = sqrt(nx * nx + ny * ny);
            double k  = sr[i] * 0.96;

            if (nl > 0.0001) {
                nx /= nl;
                ny /= nl;
                cv_line(c, sx[i] - nx * k, sy[i] - ny * k,
                        sx[i] + nx * k, sy[i] + ny * k,
                        sr[i] * 0.20, 74, 34, 38,
                        (int)(70 + 40 * (1.0 - s)));
            }
        }
    }

    /* ---- the saddle: the pale band that says earthworm, not anything else */
    {
        int a = (int)(N * 0.68), b = (int)(N * 0.79);

        for (i = a; i <= b; i++) {
            cv_ball(c, sx[i], sy[i], sr[i] * 1.10, 214, 176, 170,
                    236, 214, 206);
        }
        cv_ell_soft(c, (sx[a] + sx[b]) * 0.5, (sy[a] + sy[b]) * 0.5,
                    (sx[b] - sx[a]) * 0.60, sr[a] * 0.55,
                    255, 232, 224, 40);
    }

    /* ---- the head -------------------------------------------------------- */
    {
        double hx = sx[N], hy = sy[N], hr = sr[N];
        double sway = fsind(t * 1.6) * hr * 0.16;

        cv_ball(c, hx, hy, hr * 1.06, 196, 128, 124, 244, 198, 186);
        /* the mouth: a curved slot on the leading edge of the head */
        cv_line(c, hx + hr * 0.30, hy + hr * 0.42,
                hx + hr * 0.92, hy + hr * 0.10, hr * 0.26, 84, 40, 44, 230);
        cv_line(c, hx + hr * 0.92, hy + hr * 0.10,
                hx + hr * 0.98, hy - hr * 0.34, hr * 0.20, 84, 40, 44, 200);
        cv_ell_soft(c, hx + hr * 0.70, hy + hr * 0.34, hr * 0.30, hr * 0.16,
                    255, 214, 200, 110);
        /* two eyes, set high and close, so it looks like it is looking down */
        {
            int e;

            for (e = 0; e < 2; e++) {
                double ex = hx + hr * (e ? 0.56 : 0.20) + sway * 0.4;
                double ey = hy - hr * (e ? 0.46 : 0.34);

                cv_ball(c, ex, ey, hr * 0.20, 246, 244, 238, 255, 255, 255);
                cv_ball(c, ex + hr * 0.05, ey + hr * 0.04, hr * 0.10,
                        20, 16, 20, 70, 60, 70);
                cv_soft(c, ex - hr * 0.05, ey - hr * 0.06, hr * 0.06,
                        255, 255, 255, 200);
            }
        }
        /* the wet sheen along the top of the head */
        cv_ell_soft(c, hx - hr * 0.20, hy - hr * 0.72, hr * 0.52, hr * 0.20,
                    255, 236, 226, (int)(90 + 60 * lv));
    }

    /* ---- the lamp, the grit it lifts, and the floor it pools on --------- */
    cv_ell_soft(c, w * 0.50, gy + h * 0.020, w * 0.40, h * 0.030,
                120, 86, 58, (int)(16 + 20 * lv));
    art_sparks(c, m, w * 0.12, w * 0.88, h * 0.10, gy - h * 0.02, 26,
               255, 210, 176);
    for (i = 0; i < 18; i++) {
        double dx = w * (0.10 + 0.80 * fmod((double)i * 0.611, 1.0));
        double dy = h * fmod((double)i * 0.377 + t * 0.010, 0.80);
        double fl = 0.4 + 0.6 * fsind(t * 2.0 + (double)i * 1.3);

        cv_soft(c, dx, dy, h * 0.004 * (0.6 + fl), 240, 206, 170,
                (int)(10 + 40 * fl * (0.5 + lv)));
    }
}


/* -------------------------------------------------------------- windmill -- */

/* A mill standing in a photographed field.
 *
 * The sky, the hills, the treeline and the grass are a generated plate; the
 * mill is built on it. The tower is swept one row at a time and its light is
 * modulated by a generated stone photograph, so the brickwork reads at the size
 * the box gives it instead of being a gradient. The sails are linen sampled the
 * same way, hung on a wooden lattice, and they pass behind the tower on the
 * left and in front of it on the right, which is what makes the rotor turn in
 * depth rather than spin on the glass.
 */

static VisPlate       s_wm3_world;
static VisPlate       s_wm3_stone;
static VisPlate       s_wm3_cloth;
static unsigned char *s_wm3_plate;
static size_t         s_wm3_cap;
static int            s_wm3_w, s_wm3_h;

static int wm3_plate(Cv *c)
{
    Cv     p;
    size_t need = (size_t)c->w * (size_t)c->h * 4;

    if (s_wm3_plate && s_wm3_w == c->w && s_wm3_h == c->h)
        return 1;
    if (!s_wm3_plate || s_wm3_cap < need) {
        free(s_wm3_plate);
        s_wm3_plate = cv_alloc(c->w, c->h);
        s_wm3_cap   = s_wm3_plate ? need : 0;
        s_wm3_w = 0;
        s_wm3_h = 0;
    }
    if (!s_wm3_plate)
        return 0;
    s_wm3_w = c->w;
    s_wm3_h = c->h;
    p.p = s_wm3_plate;
    p.w = c->w;
    p.h = c->h;

    if (vp_load(&s_wm3_world, "13-windmill.jpg")) {
        vp_bake(&p, &s_wm3_world, 0.55);
        return 1;
    }

    /* no plate on disk: a painted dusk, so the mill still has a sky */
    cv_vgrad(&p, 0, 0, p.w, (int)(p.h * 0.62), 16, 20, 50, 120, 66, 54);
    cv_vgrad(&p, 0, (int)(p.h * 0.62), p.w, p.h - (int)(p.h * 0.62),
             26, 20, 18, 7, 8, 8);
    cv_ell_soft(&p, p.w * 0.16, p.h * 0.58, p.w * 0.20, p.h * 0.10,
                255, 176, 96, 120);
    return 1;
}

static double wm3_stone_tex(double s, double v)
{
    if (!vp_load(&s_wm3_stone, "13-windmill-stone.jpg"))
        return 0.72;
    /* a brick is about 1/40 of the tower's width: sample a small patch of the
     * material, or the courses vanish into noise at this size */
    return vp_sample(&s_wm3_stone, s * 0.16 + 0.52, v * 0.55 + 0.10);
}

static double wm3_cloth_tex(double s, double v)
{
    if (!vp_load(&s_wm3_cloth, "13-windmill-cloth.jpg"))
        return 0.80;
    return vp_sample(&s_wm3_cloth, s * 0.70 + 0.15, v * 0.85);
}

/* the tower: a tapered sweep, lit from the low sun on the left, with the cool
 * sky rim on the right edge and the stone's own grain across it */
static void wm3_tower(Cv *c, double mx, double base, double top,
                      double hbw, double htw, double lit)
{
    int y;

    for (y = (int)top; y <= (int)base; y++) {
        double v  = ((double)y - top) / (base - top);
        double hw = htw + (hbw - htw) * v;
        int    x;

        for (x = (int)(mx - hw - 2.0); x <= (int)(mx + hw + 2.0); x++) {
            double s  = ((double)x + 0.5 - mx) / hw;
            double cov = (hw + 0.55) - fabs((double)x + 0.5 - mx);
            double nz, key, rim, tex, sh;
            int    rr, gg, bb;

            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            if (s < -1.0) s = -1.0;
            if (s >  1.0) s =  1.0;
            nz  = sqrt(1.0 - s * s);
            key = nz * 0.46 - s * 0.70;
            if (key < 0.0)
                key = 0.0;
            rim = s > 0.68 ? (s - 0.68) / 0.32 : 0.0;
            tex = wm3_stone_tex(s * 0.5 + 0.5, v + 0.02 * fsind(v * 60.0));
            tex = tex * tex;
            sh  = (0.10 + 0.92 * key) * (0.26 + 1.50 * tex);
            sh *= (0.62 + 0.55 * lit) * 0.82;
            rr = (int)(208 * sh + 74 * rim * rim);
            gg = (int)(180 * sh + 84 * rim * rim);
            bb = (int)(150 * sh + 120 * rim * rim);
            cv_set(c, x, y, rr, gg, bb, (int)(255.0 * cov));
        }
    }
}

/* the cap: a quarter ellipse of tarred boards, and its iron finial */
static void wm3_cap(Cv *c, double mx, double top, double hw, double chh)
{
    int y;

    for (y = (int)(top - chh); y <= (int)top; y++) {
        double u  = ((double)y - (top - chh)) / chh;     /* 0 crown, 1 eaves */
        double hwd = hw * sqrt(1.0 - (1.0 - u) * (1.0 - u));
        int    x;

        for (x = (int)(mx - hwd - 2.0); x <= (int)(mx + hwd + 2.0); x++) {
            double s   = (hwd > 1.0) ? ((double)x + 0.5 - mx) / hwd : 0.0;
            double cov = (hwd + 0.55) - fabs((double)x + 0.5 - mx);
            double key, sh;
            int    rr, gg, bb;

            if (cov <= 0.0)
                continue;
            if (cov > 1.0) cov = 1.0;
            if (s < -1.0) s = -1.0;
            if (s >  1.0) s =  1.0;
            key = 0.52 - s * 0.62;
            if (key < 0.0) key = 0.0;
            sh = 0.16 + 0.92 * key;
            rr = (int)(58 * sh + 40 * (1.0 - u));
            gg = (int)(56 * sh + 38 * (1.0 - u));
            bb = (int)(62 * sh + 44 * (1.0 - u));
            cv_set(c, x, y, rr, gg, bb, (int)(255.0 * cov));
        }
    }
    /* tarred boards: the seams run from the crown down to the eaves */
    {
        int k;

        for (k = -4; k <= 4; k++) {
            double s = (double)k / 4.0;

            cv_line(c, mx, top - chh,
                    mx + s * hw * 0.98, top,
                    0.9, 18, 17, 20, 120);
        }
    }
    cv_line(c, mx - hw, top, mx + hw, top, 1.4, 40, 34, 30, 210);
    cv_line(c, mx, top - chh - c->h * 0.018, mx, top - chh, 2.0, 26, 24, 26, 255);
    cv_ball(c, mx, top - chh - c->h * 0.020, c->h * 0.007, 38, 36, 38, 190, 178, 160);
}

/* the gallery: a boardwalk round the tower with its railing, the one place the
 * eye can judge how big the mill is */
static void wm3_gallery(Cv *c, double mx, double y, double hw, double th)
{
    int k;

    /* th is a *detail* unit, not the frame: the first cut passed the frame
     * height here and the railing posts ran a third of the way up the canvas,
     * which read as a picket fence hung over the mill. */
    cv_rect(c, (int)(mx - hw * 1.16), (int)y, (int)(hw * 2.32), (int)(th * 0.22),
            44, 33, 24, 255);
    cv_rect(c, (int)(mx - hw * 1.16), (int)y, (int)(hw * 2.32), 1,
            138, 102, 66, 180);
    for (k = 0; k <= 12; k++) {
        double x = mx - hw * 1.12 + (hw * 2.24) * (double)k / 12.0;

        cv_line(c, x, y, x, y - th * 1.25, 1.0, 30, 24, 18, 235);
    }
    cv_line(c, mx - hw * 1.14, y - th * 1.25, mx + hw * 1.14, y - th * 1.25,
            1.4, 92, 70, 48, 235);
    cv_line(c, mx - hw * 1.14, y - th * 1.25, mx + hw * 1.14, y - th * 1.25,
            0.6, 168, 136, 96, 110);
}

/* one sail: a wooden spar and whip, nine bays of linen between them, and the
 * crossbars that hold the cloth. `front` is 0 behind the tower, 1 in front, so
 * the two halves get different weight and the rotor has depth. */
static void wm3_sail(Cv *c, double hx, double hy, double R, double a,
                     double wid, double lit, double hit, double t, int front)
{
    double ca = cos(a), sa = sin(a);
    double ux = -sa, uy = ca;              /* across the sail */
    int    i;

    cv_line(c, hx + ca * R * 0.12, hy + sa * R * 0.12, hx + ca * R, hy + sa * R,
            2.0 + 0.8 * front, 24, 18, 14, 245);
    cv_line(c, hx + ca * R * 0.12, hy + sa * R * 0.12, hx + ca * R, hy + sa * R,
            0.9, 168, 124, 78, (int)(60 + 60 * lit));

    /* the cloth is one sheet, not one panel per bay: filling each bay on its
     * own left a dark line between every pair and the sail read as a venetian
     * blind. The sheet is laid down in narrow strips along its length, and the
     * lattice is drawn over it afterwards as shadow, the way cloth hangs. */
    for (i = 0; i < 26; i++) {
        double ua = 0.16 + 0.0300 * (double)i;
        double ub = ua + 0.0315;
        double wa = wid * (0.20 + 0.80 * ua) * (0.94 + 0.06 * fsind(ua * 9.0));
        double wb = wid * (0.20 + 0.80 * ub) * (0.94 + 0.06 * fsind(ub * 9.0));
        double xa = hx + ca * R * ua, ya = hy + sa * R * ua;
        double xb = hx + ca * R * ub, yb = hy + sa * R * ub;
        double tex = wm3_cloth_tex(ua + 0.06 * fsind(t * 1.1 + (double)i * 0.3)
                                      + 0.20 * hit,
                                   0.20 + 0.60 * ua);
        double sh  = (0.16 + 0.54 * lit + 0.20 * hit) * (0.50 + 0.62 * tex);
        double xs[4], ys[4];
        int    rr, gg, bb, al;

        xs[0] = xa;           ys[0] = ya;
        xs[1] = xb;           ys[1] = yb;
        wa *= 1.0 + 0.07 * hit;        /* the cloth fills on the band's hit */
        wb *= 1.0 + 0.07 * hit;
        xs[2] = xb + ux * wb; ys[2] = yb + uy * wb;
        xs[3] = xa + ux * wa; ys[3] = ya + uy * wa;
        rr = (int)(232 * sh);
        gg = (int)(214 * sh);
        bb = (int)(184 * sh);
        al = front ? 246 : 232;
        cv_poly(c, xs, ys, 4, rr, gg, bb, al);
    }

    /* the lattice: seven crossbars behind the cloth, a shadow rather than a
     * black bar, and the leading edge catching the last of the sun */
    for (i = 0; i < 7; i++) {
        double u = 0.24 + 0.115 * (double)i;
        double wv = wid * (0.20 + 0.80 * u);
        double bx = hx + ca * R * u, by = hy + sa * R * u;

        cv_line(c, bx, by, bx + ux * wv, by + uy * wv, 1.5,
                46, 34, 24, (int)(86 + 30 * lit));
        cv_line(c, bx, by, bx + ux * wv, by + uy * wv, 0.6,
                222, 186, 132, 70);
    }
    {
        double xe = hx + ca * R * 0.95 + ux * wid * 1.0;
        double ye = hy + sa * R * 0.95 + uy * wid * 1.0;

        cv_line(c, hx + ca * R * 0.16 + ux * wid * 0.30,
                hy + sa * R * 0.16 + uy * wid * 0.30, xe, ye,
                1.5, 240, 196, 132, (int)(70 + 70 * lit));
    }

    /* the whip along the outer edge, and the tip */
    cv_line(c, hx + ca * R * 0.18 + ux * wid * 0.34,
            hy + sa * R * 0.18 + uy * wid * 0.34,
            hx + ca * R + ux * wid, hy + sa * R + uy * wid,
            1.3, 30, 23, 17, 240);
    cv_ball(c, hx + ca * R, hy + sa * R, c->h * 0.004, 40, 32, 24, 190, 176, 150);
    cv_soft(c, hx + ca * R, hy + sa * R, c->h * 0.012, 255, 220, 170,
            (int)(10 + 90 * hit));
}

/* WINDMILL - rebuilt from the word, 2026-11-27.
 *
 * A windmill, at dusk, turning because the music is blowing. The previous
 * drawing is gone; the owner's note was that it is broken, and a drawing that
 * has to be explained is broken.
 *
 * What makes a windmill read at a glance is the order of its parts: a tapered
 * tower, a cap on top, a hub in front of the cap, and four sails whose frames
 * are lattice - a spar with a rectangular sail latched to one side of it, not
 * a solid blade. The sails sit in front of the tower because that is where a
 * windmill's sails are; drawing them through the masonry is what makes one
 * look wrong. Rotation is continuous and its speed follows the music, so the
 * machine is doing something on every frame rather than standing in a picture.
 */
static void wm_sail(Cv *c, double hx, double hy, double a, double L,
                    double dim, double ripple)
{
    double ux = fcosd(a * 57.29578), uy = fsind(a * 57.29578);
    double nx = -uy, ny = ux;
    int    r, i;
    int    cloth_a = (int)(150 * dim);
    int    bar_a   = (int)(235 * dim);

    /* the spar: the one structural member, and it runs the whole way out */
    cv_taper(c, hx, hy, hx + ux * L, hy + uy * L,
             L * 0.030, L * 0.012,
             (int)(96 * dim), (int)(70 * dim), (int)(52 * dim), bar_a);

    /* the sail is a grid: two rails and six crossbars, with cloth between */
    {
        double r0 = 0.24, r1 = 0.96;
        double o1 = 0.02, o2 = 0.30;
        double x0a = hx + ux * L * r0 + nx * L * o1;
        double y0a = hy + uy * L * r0 + ny * L * o1;
        double x1a = hx + ux * L * r1 + nx * L * o1;
        double y1a = hy + uy * L * r1 + ny * L * o1;
        double wob = L * 0.018 * ripple;
        double x0b = hx + ux * L * r0 + nx * (L * o2 + wob);
        double y0b = hy + uy * L * r0 + ny * (L * o2 + wob);
        double x1b = hx + ux * L * r1 + nx * (L * o2 + wob);
        double y1b = hy + uy * L * r1 + ny * (L * o2 + wob);

        /* the cloth, one quad per bay so the ripple is per bay */
        for (r = 0; r < 6; r++) {
            double f0 = (double)r / 6.0, f1 = (double)(r + 1) / 6.0;
            double ax = x0a + (x1a - x0a) * f0, ay = y0a + (y1a - y0a) * f0;
            double bx = x0a + (x1a - x0a) * f1, by = y0a + (y1a - y0a) * f1;
            double cx2 = x0b + (x1b - x0b) * f1, cy2 = y0b + (y1b - y0b) * f1;
            double dx2 = x0b + (x1b - x0b) * f0, dy2 = y0b + (y1b - y0b) * f0;
            double lite = 0.55 + 0.45 * fabs(fsind(a * 57.29578 + 1.2));

            cv_poly(c, (double[]){ ax, bx, cx2, dx2 },
                       (double[]){ ay, by, cy2, dy2 }, 4,
                    (int)(226 * lite * dim + 30),
                    (int)(196 * lite * dim + 24),
                    (int)(158 * lite * dim + 20), cloth_a);
        }

        /* rails, crossbars and the outer edge, darker than the cloth */
        cv_line(c, x0a, y0a, x1a, y1a, L * 0.014, (int)(120 * dim),
                (int)(92 * dim), (int)(64 * dim), bar_a);
        cv_line(c, x0b, y0b, x1b, y1b, L * 0.016, (int)(120 * dim),
                (int)(92 * dim), (int)(64 * dim), bar_a);
        for (i = 0; i <= 6; i++) {
            double f = (double)i / 6.0;
            cv_line(c, x0a + (x1a - x0a) * f, y0a + (y1a - y0a) * f,
                    x0b + (x1b - x0b) * f, y0b + (y1b - y0b) * f,
                    L * 0.011, (int)(108 * dim), (int)(84 * dim),
                    (int)(58 * dim), bar_a);
        }
    }
}

static void art_windmill(Cv *c, const UiModel *m)
{
    double t    = m->elapsed_sec;
    double lv   = (double)m->vis_level;
    double bass = (double)m->vis_bass;
    double bp   = beat_pulse(m);
    double w    = (double)c->w, h = (double)c->h;
    double gy   = h * 0.815;                 /* ground line */
    double twx  = w * 0.50;                  /* tower centre */
    double tbh  = h * 0.430;                 /* tower height */
    double base = h * 0.190;                 /* half-width at the foot */
    double top  = h * 0.100;                 /* half-width under the cap */
    double hubx, huby, L;
    int    i, k;

    /* ---- dusk ------------------------------------------------------------ */
    cv_vgrad(c, 0, 0, c->w, c->h, 16, 20, 44, 6, 8, 16);
    {
        int y, y0 = 0, y1 = cv_i(gy);

        for (y = y0; y < y1; y++) {
            double d = (double)y / (double)(y1 > 0 ? y1 : 1);
            double e = d * d;

            cv_rect(c, 0, y, c->w, 1,
                    (int)(18 + 190 * e * e),
                    (int)(22 + 104 * e * e),
                    (int)(52 + 40 * e * e), 255);
        }
    }
    cv_ell_soft(c, w * 0.74, gy - h * 0.020, w * 0.40, h * 0.140,
                255, 168, 96, 70);
    cv_ell_soft(c, w * 0.74, gy - h * 0.010, w * 0.16, h * 0.055,
                255, 206, 150, 90);

    /* stars, thinning toward the lit horizon */
    for (i = 0; i < 46; i++) {
        double sx = w * fmod((double)i * 0.6180339, 1.0);
        double sd = fmod((double)i * 0.377, 1.0);
        double sy = h * 0.52 * sd * sd;
        double tw = 0.5 + 0.5 * fsind(t * 1.4 + (double)i * 2.1);

        cv_soft(c, sx, sy, 1.2 + 1.8 * fmod((double)i * 0.913, 1.0),
                236, 240, 255, (int)((24 + 60 * tw) * (1.0 - sd * 0.85)));
    }

    /* the moon, low and cold, with its halo */
    cv_soft(c, w * 0.155, h * 0.150, h * 0.075, 200, 214, 246, 26);
    cv_ball(c, w * 0.155, h * 0.150, h * 0.030, 226, 232, 246, 255, 255, 255);
    cv_ell_soft(c, w * 0.165, h * 0.144, h * 0.012, h * 0.010,
                190, 198, 220, 90);

    /* ---- the field ------------------------------------------------------- */
    cv_rect(c, 0, cv_i(gy), c->w, c->h - cv_i(gy), 10, 14, 10, 255);
    for (i = 0; i < 9; i++) {
        double d = (double)i / 8.0;
        int    y = cv_i(gy + d * (h - gy));

        cv_rect(c, 0, y, c->w, 2, 16, 22, 14,
                (int)(40 + 40 * d));
    }
    /* furrows running to the horizon, so the ground has a direction */
    for (i = -6; i <= 6; i++) {
        double x0 = w * 0.5 + (double)i * w * 0.020;
        double x1 = w * 0.5 + (double)i * w * 0.190;

        cv_line(c, x0, gy, x1, h, 1.6, 30, 38, 26, 60);
    }
    cv_ell_soft(c, w * 0.5, gy, w * 0.55, h * 0.030, 40, 46, 40, 90);

    /* ---- the tower ------------------------------------------------------- */
    {
        double yb = gy + h * 0.012, yt = gy - tbh;

        /* body: a trapezoid, lit on the left, sinking to the right */
        cv_poly(c, (double[]){ twx - base, twx + base, twx + top, twx - top },
                   (double[]){ yb, yb, yt, yt }, 4, 44, 40, 44, 255);
        for (k = 0; k < 26; k++) {
            double f = (double)k / 26.0;
            double xa = twx - base + (base - top) * f;
            double xb = twx + base - (base - top) * f;
            double ya = yb + (yt - yb) * f;
            double yb2 = yb + (yt - yb) * (f + 1.0 / 26.0);
            double sh = 0.30 + 0.70 * (1.0 - f);

            cv_poly(c, (double[]){ xa, xb, xb - (base - top) / 26.0,
                                   xa + (base - top) / 26.0 },
                       (double[]){ ya, ya, yb2, yb2 }, 4,
                    (int)(30 + 40 * sh), (int)(26 + 34 * sh),
                    (int)(30 + 36 * sh), 255);
        }
        /* the lit left edge, and the dark right one */
        cv_line(c, twx - base, yb, twx - top, yt, h * 0.012, 196, 166, 132, 150);
        cv_line(c, twx - base + h * 0.010, yb, twx - top + h * 0.010, yt,
                h * 0.004, 226, 198, 160, 90);
        cv_line(c, twx + base, yb, twx + top, yt, h * 0.010, 6, 6, 8, 150);

        /* stone courses */
        for (k = 1; k < 12; k++) {
            double f = (double)k / 12.0;
            double xa = twx - base + (base - top) * f;
            double xb = twx + base - (base - top) * f;
            double yy = yb + (yt - yb) * f;

            cv_line(c, xa, yy, xb, yy, 1.2, 20, 18, 20, 90);
        }

        /* door and the lit window above it */
        cv_poly(c, (double[]){ twx - h * 0.026, twx + h * 0.026,
                               twx + h * 0.021, twx - h * 0.021 },
                   (double[]){ yb, yb, yb - h * 0.075, yb - h * 0.075 }, 4,
                14, 12, 14, 255);
        cv_ell_soft(c, twx, yb - h * 0.040, h * 0.012, h * 0.024,
                    255, 186, 110, 40);

        /* the cap: a cone with an overhang */
        cv_poly(c, (double[]){ twx - top * 1.22, twx + top * 1.22, twx },
                   (double[]){ yt + h * 0.004, yt + h * 0.004,
                               yt - h * 0.072 }, 3, 26, 24, 28, 255);
        cv_line(c, twx - top * 1.22, yt + h * 0.004,
                twx, yt - h * 0.072, h * 0.006, 120, 106, 92, 110);
        cv_poly(c, (double[]){ twx - top * 1.24, twx + top * 1.24,
                               twx + top * 1.16, twx - top * 1.16 },
                   (double[]){ yt + h * 0.004, yt + h * 0.004,
                               yt + h * 0.020, yt + h * 0.020 }, 4,
                18, 16, 18, 255);
    }

    /* ---- the sails ------------------------------------------------------- */
    hubx = twx;
    huby = gy - tbh * 0.86;
    /* the sails are the point of the picture: they are half the height of the
     * box, because a windmill whose sails are shorter than its tower reads as a
     * water tower */
    L    = h * 0.380;
    {
        double omega = 0.42 + 0.55 * lv + 0.25 * bass;
        double phase = t * omega;

        for (k = 0; k < 4; k++) {
            /* the arm that is climbing away from the viewer is a little
             * shorter and dimmer: depth without a second model */
            double a    = phase + (double)k * 1.5707963;
            double dep  = cos(a - 1.5707963);        /* +1 near, -1 far */
            double dim  = 0.66 + 0.34 * (0.5 + 0.5 * dep);
            double rip  = fsind(t * 2.6 + (double)k * 1.7) * (0.4 + 0.8 * lv)
                        + bp * 0.6;

            wm_sail(c, hubx, huby, a, L * (0.90 + 0.10 * (0.5 + 0.5 * dep)),
                    dim, rip);
        }

        /* the hub, in front of the roots */
        cv_ball(c, hubx, huby, h * 0.026, 62, 48, 38, 190, 160, 120);
        cv_ring(c, hubx, huby, h * 0.034, h * 0.007, 40, 32, 26, 235);
        cv_soft(c, hubx, huby, h * 0.070, 255, 196, 130,
                (int)(26 + 40 * bp + 20 * lv));
    }

    /* ---- what the light does to the field -------------------------------- */
    cv_ell_soft(c, hubx, gy + h * 0.010, w * 0.20, h * 0.026,
                200, 140, 90, (int)(14 + 20 * lv));
    for (i = 0; i < 14; i++) {
        double dx = w * fmod((double)i * 0.713, 1.0);
        double dy = gy - h * 0.02 - fmod((double)i * 0.311 + t * 0.02, 0.30) * h;
        double fl = 0.5 + 0.5 * fsind(t * 1.8 + (double)i * 2.3);

        cv_soft(c, dx, dy, h * 0.004 * (0.6 + fl), 255, 214, 160,
                (int)(12 + 34 * fl * (0.4 + lv)));
    }
    art_sparks(c, m, w * 0.20, w * 0.82, h * 0.12, gy, 18, 255, 222, 180);
}



/* ------------------------------------------------------------- the humans -- */

/* A pose is a skeleton; the drawing adds thickness where a body has it. */
typedef struct {
    double px, py;             /* pelvis */
    double cx, cy;             /* chest centre */
    double nx, ny;             /* neck */
    double hx, hy, hr;         /* head */
    double ex[2], ey[2];       /* elbows */
    double wx[2], wy[2];       /* wrists */
    double kx[2], ky[2];       /* knees */
    double ax[2], ay[2];       /* ankles */
    double sw;                 /* shoulder half width */
    double hw;                 /* hip half width */
    double th;                 /* body scale: thickness unit */
} Pose;

static void pose_default(Pose *p, double cx, double ground, double H)
{
    memset(p, 0, sizeof(*p));
    p->th = H * 0.058;
    p->sw = H * 0.110;
    p->hw = H * 0.090;
    p->hr = H * 0.076;
    p->px = cx;
    p->py = ground - H * 0.470;
    p->cx = cx;
    p->cy = ground - H * 0.715;
    p->nx = cx;
    p->ny = ground - H * 0.795;
    p->hx = cx;
    p->hy = ground - H * 0.912;
}

static void pose_legs(Pose *p, double k0x, double k0y, double a0x, double a0y,
                      double k1x, double k1y, double a1x, double a1y)
{
    p->kx[0] = k0x; p->ky[0] = k0y; p->ax[0] = a0x; p->ay[0] = a0y;
    p->kx[1] = k1x; p->ky[1] = k1y; p->ax[1] = a1x; p->ay[1] = a1y;
}

static void pose_arms(Pose *p, double e0x, double e0y, double w0x, double w0y,
                      double e1x, double e1y, double w1x, double w1y)
{
    p->ex[0] = e0x; p->ey[0] = e0y; p->wx[0] = w0x; p->wy[0] = w0y;
    p->ex[1] = e1x; p->ey[1] = e1y; p->wx[1] = w1x; p->wy[1] = w1y;
}

static void bg_grad(Cv *c, int y0, int y1, int r0, int g0, int b0,
                    int r1, int g1, int b1)
{
    int y, x, n;

    if (!c->p)
        return;
    if (y0 < 0) y0 = 0;
    if (y1 > c->h) y1 = c->h;
    n = y1 - y0;
    if (n <= 0)
        return;
    for (y = y0; y < y1; y++) {
        double u = n > 1 ? (double)(y - y0) / (double)(n - 1) : 0.0;
        unsigned char *q = c->p + (size_t)y * (size_t)c->w * 4;
        unsigned char cr = (unsigned char)clampi((int)(r0 + (r1 - r0) * u), 0, 255);
        unsigned char cg = (unsigned char)clampi((int)(g0 + (g1 - g0) * u), 0, 255);
        unsigned char cb = (unsigned char)clampi((int)(b0 + (b1 - b0) * u), 0, 255);

        for (x = 0; x < c->w; x++) {
            q[0] = cr;
            q[1] = cg;
            q[2] = cb;
            q[3] = 255;
            q += 4;
        }
    }
}

static void bg_rect(Cv *c, int x, int y, int w, int h, int r, int g, int b)
{
    int i, j;

    if (!c->p)
        return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > c->w) w = c->w - x;
    if (y + h > c->h) h = c->h - y;
    if (w <= 0 || h <= 0)
        return;
    r = clampi(r, 0, 255);
    g = clampi(g, 0, 255);
    b = clampi(b, 0, 255);
    for (j = 0; j < h; j++) {
        unsigned char *q = c->p + ((size_t)(y + j) * (size_t)c->w + (size_t)x) * 4;

        for (i = 0; i < w; i++) {
            q[0] = (unsigned char)r;
            q[1] = (unsigned char)g;
            q[2] = (unsigned char)b;
            q[3] = 255;
            q += 4;
        }
    }
}

/* A hard-edged ellipse: eyes, irises, lips, platters, shadow pools. The circle
 * primitives could not do any of those, and a circle is not a jaw. */
static void cv_ell(Cv *c, double cx, double cy, double rx, double ry,
                   int r, int g, int b, int a)
{
    int x, y;

    if (rx < 0.7 || ry < 0.7 || a <= 0)
        return;
    for (y = cv_i(cy - ry - 1.0); y <= cv_i(cy + ry + 1.0); y++) {
        double ny = ((double)y + 0.5 - cy) / ry;
        double hw;

        if (ny <= -1.0 || ny >= 1.0)
            continue;
        hw = rx * sqrt(1.0 - ny * ny);
        for (x = cv_i(cx - hw - 1.0); x <= cv_i(cx + hw + 1.0); x++) {
            double cov = hw + 0.6 - fabs((double)x + 0.5 - cx);

            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            cv_set(c, x, y, r, g, b, (int)(a * cov));
        }
    }
}

/* The soft version, block stamped like cv_soft: shadows on a floor are wide
 * and smooth, and a wide smooth thing should not cost a pixel at a time. */
static void cv_ell_soft(Cv *c, double cx, double cy, double rx, double ry,
                        int r, int g, int b, int a)
{
    int x, y, block = 1;
    double big = rx > ry ? rx : ry;

    if (rx < 0.7 || ry < 0.7 || a <= 0)
        return;
    if (big > 170.0)
        block = 4;
    else if (big > 90.0)
        block = 3;
    else if (big > 34.0)
        block = 2;

    r = clampi(r, 0, 255);
    g = clampi(g, 0, 255);
    b = clampi(b, 0, 255);

    for (y = cv_i(cy - ry); y <= cv_i(cy + ry); y += block) {
        for (x = cv_i(cx - rx); x <= cv_i(cx + rx); x += block) {
            double dx = ((double)x + block * 0.5 - cx) / rx;
            double dy = ((double)y + block * 0.5 - cy) / ry;
            double d = dx * dx + dy * dy;
            int    al;

            if (d >= 1.0)
                continue;
            d = 1.0 - sqrt(d);
            al = (int)(a * d * d);
            if (al <= 1)
                continue;
            cv_blk(c, x, y, block, r, g, b, al);
        }
    }
}

/* ---- the light rig the performers are drawn with ------------------------ */

/* Two lights, one rig. A stage key comes down cool from the upper left and the
 * LED wall throws a second, coloured light from behind. One light is what made
 * the old figures read as cut-outs: every limb had one flat fill and no
 * terminator, so nothing looked round. */
typedef struct {
    int    kr, kg, kb;      /* key tint, 0-255 */
    int    fr, fg, fb;      /* fill / wall tint */
    double sheen;           /* specular strength */
} Rig;

/* One point of a lit cylinder or torso. nx is where the surface faces across
 * the body: -1 its left edge, 0 straight at the camera, +1 its right edge. Two
 * half-lambert terms do the lighting and the highlight is key^8 rather than a
 * pow() call, because this runs across a million pixels. */
static void art_shade(Cv *c, int x, int y, double nx, double cov,
                      int r, int g, int b, int a, const Rig *rig)
{
    double nz, key, fill, sp, rim, sh;
    double kk, gk, bk, ff, fg2, fb2;
    int    cr, cg, cb;

    if (nx < -1.0) nx = -1.0;
    if (nx >  1.0) nx =  1.0;
    nz   = sqrt(1.0 - nx * nx);
    key  = nz * 0.84 - nx * 0.46;
    fill = nz * 0.50 + nx * 0.66;
    if (key  < 0.0) key  = 0.0;
    if (fill < 0.0) fill = 0.0;

    sp = key * key;
    sp *= sp;
    sp *= sp;                                   /* key^8 */

    sh = 0.135 + 0.72 * key;
    kk = 0.58 + 0.49 * (double)rig->kr / 255.0;
    gk = 0.58 + 0.49 * (double)rig->kg / 255.0;
    bk = 0.58 + 0.49 * (double)rig->kb / 255.0;
    ff = 0.34 * fill * (double)rig->fr / 255.0;
    fg2 = 0.34 * fill * (double)rig->fg / 255.0;
    fb2 = 0.34 * fill * (double)rig->fb / 255.0;

    cr = (int)((double)r * (sh * kk + ff) + sp * rig->sheen * 168.0);
    cg = (int)((double)g * (sh * gk + fg2) + sp * rig->sheen * 178.0);
    cb = (int)((double)b * (sh * bk + fb2) + sp * rig->sheen * 190.0);

    /* The rim is the wall behind the performer, so it is coldest on the key
     * side and takes the wall's colour on the other. Three pixels of it is
     * what separates a body from the backdrop it stands in front of. */
    rim = 1.0 - nz;
    rim *= rim;
    cr += (int)(rim * (nx < 0.0 ? 62.0 * kk
                                : 96.0 * (double)rig->fr / 255.0));
    cg += (int)(rim * (nx < 0.0 ? 62.0 * gk
                                : 96.0 * (double)rig->fg / 255.0));
    cb += (int)(rim * (nx < 0.0 ? 62.0 * bk
                                : 96.0 * (double)rig->fb / 255.0));

    cv_set(c, x, y, cr, cg, cb, (int)(a * cov));
}

/* A limb as a lit capsule: wide at one end, narrow at the other, shaded across
 * its own axis. The normal handed to art_shade is the real perpendicular
 * offset from the limb's axis, so the terminator follows a bent arm instead of
 * always falling down the middle of the screen. */
static void art_limb(Cv *c, double x0, double y0, double x1, double y1,
                     double w0, double w1, int r, int g, int b, int a,
                     const Rig *rig)
{
    double vx = x1 - x0, vy = y1 - y0;
    double len2 = vx * vx + vy * vy;
    double inv2 = len2 > 0.0001 ? 1.0 / len2 : 0.0;
    double maxr = (w0 > w1 ? w0 : w1) + 2.0;
    double plen = sqrt(len2);
    double pxn = plen > 0.0001 ? vy / plen : 1.0;
    double pyn = plen > 0.0001 ? -vx / plen : 0.0;
    int    axis;

    if (a <= 0 || maxr <= 0.0)
        return;
    /* the perpendicular is kept pointing up the screen, so the lit side of a
     * horizontal arm is its top no matter which way the arm runs */
    if (pyn > 0.0) {
        pxn = -pxn;
        pyn = -pyn;
    }

    axis = fabs(vx) >= fabs(vy) ? 0 : 1;

    if (axis == 1) {
        int lo = cv_i((y0 < y1 ? y0 : y1) - maxr);
        int hi = cv_i((y0 > y1 ? y0 : y1) + maxr);

        if (lo < 0) lo = 0;
        if (hi > c->h - 1) hi = c->h - 1;
        for (; lo <= hi; lo++) {
            double yc = (double)lo + 0.5;
            double t = vy != 0.0 ? (yc - y0) / vy : 0.0;
            double rad, xc, dxh;
            int    x_lo, x_hi, x;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            rad = w0 + (w1 - w0) * t;
            if (rad < 0.35)
                continue;
            xc  = x0 + vx * t;
            dxh = rad * (1.0 + fabs(vx / (vy != 0.0 ? vy : 1.0))) + 2.0;
            x_lo = cv_i(xc - dxh);
            x_hi = cv_i(xc + dxh);
            if (x_lo < 0) x_lo = 0;
            if (x_hi > c->w - 1) x_hi = c->w - 1;
            for (x = x_lo; x <= x_hi; x++) {
                double px2 = (double)x + 0.5 - x0, py2 = yc - y0;
                double u = (px2 * vx + py2 * vy) * inv2;
                double ax, ay, d, rr, cov, nx;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px2 - vx * u;
                ay = py2 - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                rr = w0 + (w1 - w0) * u;
                cov = rr + 0.7 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                nx = (ax * pxn + ay * pyn) / rr;
                art_shade(c, x, lo, nx, cov, r, g, b, a, rig);
            }
        }
    } else {
        int lo = cv_i((x0 < x1 ? x0 : x1) - maxr);
        int hi = cv_i((x0 > x1 ? x0 : x1) + maxr);

        if (lo < 0) lo = 0;
        if (hi > c->w - 1) hi = c->w - 1;
        for (; lo <= hi; lo++) {
            double xc = (double)lo + 0.5;
            double t = vx != 0.0 ? (xc - x0) / vx : 0.0;
            double rad, yc, dyh;
            int    y_lo, y_hi, y;

            if (t < 0.0) t = 0.0;
            if (t > 1.0) t = 1.0;
            rad = w0 + (w1 - w0) * t;
            if (rad < 0.35)
                continue;
            yc  = y0 + vy * t;
            dyh = rad * (1.0 + fabs(vy / (vx != 0.0 ? vx : 1.0))) + 2.0;
            y_lo = cv_i(yc - dyh);
            y_hi = cv_i(yc + dyh);
            if (y_lo < 0) y_lo = 0;
            if (y_hi > c->h - 1) y_hi = c->h - 1;
            for (y = y_lo; y <= y_hi; y++) {
                double px2 = xc - x0, py2 = (double)y + 0.5 - y0;
                double u = (px2 * vx + py2 * vy) * inv2;
                double ax, ay, d, rr, cov, nx;

                if (u < 0.0) u = 0.0;
                if (u > 1.0) u = 1.0;
                ax = px2 - vx * u;
                ay = py2 - vy * u;
                d  = sqrt(ax * ax + ay * ay);
                rr = w0 + (w1 - w0) * u;
                cov = rr + 0.7 - d;
                if (cov <= 0.0)
                    continue;
                if (cov > 1.0)
                    cov = 1.0;
                nx = (ax * pxn + ay * pyn) / rr;
                art_shade(c, lo, y, nx, cov, r, g, b, a, rig);
            }
        }
    }
}

/* A column of body between two heights, with its own centre line and width
 * profile. Used for the dancer's torso and the DJ's back, which is why it takes
 * the profile rather than reading it off a Pose. */
static void art_col_shade(Cv *c, double top, double bot, double cxt, double cxb,
                          double wtop, double wmid, double wbot,
                          int r, int g, int b, int a, const Rig *rig)
{
    int y;

    if (bot <= top + 1.0)
        return;
    for (y = cv_i(top); y <= cv_i(bot); y++) {
        double u = ((double)y - top) / (bot - top);
        double hw, cxx;
        int    x;

        if (u < 0.45) {
            double k = u / 0.45;
            hw = wtop + (wmid - wtop) * (k * k * (3.0 - 2.0 * k));
        } else {
            double k = (u - 0.45) / 0.55;
            hw = wmid + (wbot - wmid) * (k * k * (3.0 - 2.0 * k));
        }
        cxx = cxt + (cxb - cxt) * (u * u * (3.0 - 2.0 * u));
        if (hw < 1.0)
            continue;
        for (x = cv_i(cxx - hw - 1.0); x <= cv_i(cxx + hw + 1.0); x++) {
            double cov = hw + 0.6 - fabs((double)x + 0.5 - cxx);

            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            art_shade(c, x, y, ((double)x + 0.5 - cxx) / hw, cov,
                      r, g, b, a, rig);
        }
    }
}

/* A sneaker: white upper over a dark sole, pointing away from the hip. */

/* A head with a face on it.
 *
 * The old head was a lit sphere with a hair blob over one side, which reads as
 * a mannequin at any size. This is an egg with a jaw, a brow ridge, sockets,
 * eyes with catchlights, a nose shadow and lips - and because a real performer
 * turns their head while they move, the whole face slides left and right with
 * the turn value instead of being glued to the centre. */

/* The performer, built from lit volumes instead of a silhouette.
 *
 * Order matters and is painter's order, because the painter's is the only one
 * available: the far leg and far arm go down first, then the body over them,
 * then the near limbs, then the head. Cloth, skin and shoe are three different
 * materials now, so the figure reads as a dressed person under stage light and
 * not as a dark shape with a belt. */

/* ----------------------------------------------------------------- dance -- */

/* Three dancers on a lit club stage.
 *
 * The stage is a baked plate: the grid wall, its seams, the polished floor and
 * the cans along the lip. Everything that moves - the light column, the beams,
 * the haze and the dancers - is painted on top of it each frame.
 *
 * A dancer is a skeleton, not a sprite: fourteen joints placed from the beat,
 * with every limb a tapered stroke between two of them. That is what lets the
 * rim light follow the arm and the reflection under the feet be the same figure
 * turned upside down. */

#define DN2_JOINTS 14
enum {
    DN2_HEAD = 0, DN2_NECK, DN2_SHL, DN2_SHR, DN2_ELL, DN2_ELR,
    DN2_WRL, DN2_WRR, DN2_HIPL, DN2_HIPR, DN2_KNL, DN2_KNR,
    DN2_FTL, DN2_FTR
};

typedef struct {
    int    top[3];          /* the crop top */
    int    skin[3];
    int    hair[3];
    int    tights[3];
} Dn2Kit;

static double         dn2_t;
static unsigned char *s_dn2_plate;
static size_t         s_dn2_cap;
static int            s_dn2_w, s_dn2_h;

static int dn2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double yf = h * 0.795;               /* the wall meets the floor here */
    double yl = h * 0.935;               /* the stage lip */
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, r, k;

    if (s_dn2_plate && s_dn2_w == c->w && s_dn2_h == c->h)
        return 1;
    if (!s_dn2_plate || s_dn2_cap < need) {
        free(s_dn2_plate);
        s_dn2_plate = cv_alloc(c->w, c->h);
        s_dn2_cap   = s_dn2_plate ? need : 0;
        s_dn2_w = 0;
        s_dn2_h = 0;
    }
    if (!s_dn2_plate)
        return 0;
    s_dn2_w = c->w;
    s_dn2_h = c->h;

    p.p = s_dn2_plate;
    p.w = c->w;
    p.h = c->h;

    /* the room: near-black, cooler at the back */
    cv_vgrad(&p, 0, 0, p.w, p.h, 5, 7, 13, 3, 4, 8);

    /* the wall of lit panels, three bays wide and four panes tall */
    cv_rect(&p, 0, cv_i(h * 0.10), p.w, cv_i(yf - h * 0.10), 9, 14, 30, 255);
    for (k = 0; k < 3; k++) {
        double x0 = w * (0.06 + 0.30 * (double)k);
        double x1 = w * (0.32 + 0.30 * (double)k);

        for (r = 0; r < 4; r++) {
            double y0 = h * (0.135 + 0.155 * (double)r);
            double y1 = y0 + h * 0.140;

            cv_rect(&p, cv_i(x0), cv_i(y0), cv_i(x1 - x0), cv_i(y1 - y0),
                    14, 26, 52, 255);
            /* the pane's own glow: brighter at its top edge */
            cv_vgrad(&p, cv_i(x0), cv_i(y0), cv_i(x1 - x0), cv_i((y1 - y0) * 0.35),
                     22, 44, 82, 16, 30, 58);
            /* the frame round it */
            cv_rect(&p, cv_i(x0) + cv_i((x1 - x0) / 3), cv_i(y0), 2,
                    cv_i(y1 - y0), 20, 36, 62, 190);
            cv_rect(&p, cv_i(x0) + cv_i((x1 - x0) * 2 / 3), cv_i(y0), 2,
                    cv_i(y1 - y0), 20, 36, 62, 190);
            cv_rect(&p, cv_i(x0), cv_i(y0), cv_i(x1 - x0), 2, 46, 84, 132, 210);
            cv_rect(&p, cv_i(x0), cv_i(y1) - 2, cv_i(x1 - x0), 2, 26, 50, 84, 190);
            cv_rect(&p, cv_i(x0), cv_i(y0), 2, cv_i(y1 - y0), 38, 70, 112, 190);
            cv_rect(&p, cv_i(x1) - 2, cv_i(y0), 2, cv_i(y1 - y0), 20, 40, 70, 170);
        }
    }
    /* the bright seam between the bays, and the darker one at each side */
    for (k = 1; k < 3; k++) {
        double x = w * (0.06 + 0.30 * (double)k) - 4.0;

        cv_line(&p, x, h * 0.10, x, yf, 5.0, 16, 28, 46, 255);
        cv_line(&p, x + 1.0, h * 0.10, x + 1.0, yf, 1.6, 84, 140, 190, 120);
    }

    /* where the wall meets the floor: the stage's back edge, lit */
    cv_line(&p, 0, yf, w, yf, 2.2, 58, 96, 140, 210);
    cv_line(&p, 0, yf + 2.0, w, yf + 2.0, 6.0, 20, 34, 58, 130);

    /* the floor: dark polished panels in perspective */
    cv_vgrad(&p, 0, cv_i(yf), p.w, cv_i(yl - yf), 13, 19, 36, 7, 10, 20);
    for (k = -6; k <= 6; k++) {
        double xb = w * 0.5 + (double)k * w * 0.085;
        double xt = w * 0.5 + (double)k * w * 0.055;

        cv_line(&p, xt, yf, xb, yl, 1.4, 30, 44, 74, 150);
    }
    for (k = 1; k < 4; k++) {
        double y = yf + (yl - yf) * (double)k * (double)k / 16.0;

        cv_line(&p, 0, y, w, y, 1.2, 26, 38, 64, 120);
    }

    /* the lip of the stage, and the cans standing on it */
    cv_rect(&p, 0, cv_i(yl), p.w, p.h - cv_i(yl), 4, 6, 11, 255);
    cv_line(&p, 0, yl, w, yl, 1.6, 40, 60, 92, 190);
    for (i = 0; i < 5; i++) {
        double cx = w * (0.12 + 0.19 * (double)i);

        cv_ell_soft(&p, cx, yl - h * 0.006, w * 0.010, h * 0.008, 10, 14, 22, 255);
        cv_ball(&p, cx, yl - h * 0.005, w * 0.008, 22, 26, 34, 60, 90, 130);
        cv_ring(&p, cx, yl - h * 0.008, w * 0.008, 1.6, 76, 118, 160, 200);
    }

    return 1;
}

/* the joints of a dancer, in screen pixels */
static void dn2_pose(double *px, double *py, double cx, double floorY, double H,
                     const UiModel *m, int role)
{
    double b    = beat_phase(m);
    double lv   = (double)m->vis_level;
    double bob  = fabs(fcosd(3.14159265 * b));
    double sway = fsind(3.14159265 * b * 2.0);
    double arm  = fsind(3.14159265 * b) * 0.5 + fsind(6.2831853 * b) * 0.5;
    double hipx, hipy, neckx, necky;

    hipy = floorY - H * (0.520 + 0.014 * bob * (0.6 + 0.4 * lv));
    hipx = cx + sway * H * 0.022;
    neckx = hipx + sway * H * 0.012;
    necky = hipy - H * 0.330;

    px[DN2_HEAD] = neckx + sway * H * 0.014;
    py[DN2_HEAD] = necky - H * 0.070;
    px[DN2_NECK] = neckx;
    py[DN2_NECK] = necky;

    px[DN2_SHL] = neckx - H * 0.075;
    py[DN2_SHL] = necky + H * 0.020;
    px[DN2_SHR] = neckx + H * 0.075;
    py[DN2_SHR] = necky + H * 0.020;

    px[DN2_HIPL] = hipx - H * 0.044;
    py[DN2_HIPL] = hipy;
    px[DN2_HIPR] = hipx + H * 0.044;
    py[DN2_HIPR] = hipy;

    /* legs: one knee lifts on the off beat, the other stays planted */
    {
        double lift = fmax(0.0, fsind(3.14159265 * b * 2.0 + 1.2));
        double kick = fmax(0.0, fsind(3.14159265 * b * 2.0 + 3.9));

        px[DN2_KNL] = hipx - H * (0.060 + 0.012 * kick);
        py[DN2_KNL] = floorY - H * (0.268 + 0.045 * lift);
        px[DN2_KNR] = hipx + H * (0.060 + 0.012 * lift);
        py[DN2_KNR] = floorY - H * (0.268 + 0.045 * kick);
        px[DN2_FTL] = hipx - H * (0.080 + 0.026 * kick);
        py[DN2_FTL] = floorY - H * (0.020 + 0.055 * lift);
        px[DN2_FTR] = hipx + H * (0.080 + 0.026 * lift);
        py[DN2_FTR] = floorY - H * (0.020 + 0.055 * kick);
    }

    /* Arms. Every dancer has one hand up, the pose the design shows, and the
     * other folded in toward the chest; the sides mirror the middle. The beat
     * rides through the elbow angle, so the hands move and the shoulders do not
     * have to. */
    {
        double a_l, a_r, b_l, b_r;
        double bend = 0.30 * arm;

        if (role == 1) {
            a_l = -2.30; b_l = 0.30;
            a_r = -0.55; b_r = 0.95;
        } else if (role == 2) {
            a_l = -2.30; b_l = 0.95;
            a_r = -0.55; b_r = 0.30;
        } else {
            a_l = -2.05; b_l = 0.55;
            a_r = -1.05; b_r = 1.95;
        }

        px[DN2_ELL] = px[DN2_SHL] + H * 0.150 * fcosd(a_l + bend);
        py[DN2_ELL] = py[DN2_SHL] + H * 0.150 * fsind(a_l + bend);
        px[DN2_WRL] = px[DN2_ELL] + H * 0.145 * fcosd(a_l + b_l + bend * 1.3);
        py[DN2_WRL] = py[DN2_ELL] + H * 0.145 * fsind(a_l + b_l + bend * 1.3);

        px[DN2_ELR] = px[DN2_SHR] + H * 0.150 * fcosd(a_r - bend);
        py[DN2_ELR] = py[DN2_SHR] + H * 0.150 * fsind(a_r - bend);
        px[DN2_WRR] = px[DN2_ELR] + H * 0.145 * fcosd(a_r + b_r - bend * 1.2);
        py[DN2_WRR] = py[DN2_ELR] + H * 0.145 * fsind(a_r + b_r - bend * 1.2);
        if (role == 0) {
            /* the hand resting on the chest, the pose the design has */
            px[DN2_ELR] = px[DN2_SHR] + H * 0.070;
            py[DN2_ELR] = py[DN2_SHR] + H * 0.115;
            px[DN2_WRR] = neckx + H * 0.035;
            py[DN2_WRR] = necky + H * 0.135;
        }
    }
}

static void dn2_limb(Cv *c, double x0, double y0, double x1, double y1,
                     double w0, double w1, const int col[3], int a, double dim)
{
    cv_taper(c, x0, y0, x1, y1, w0, w1,
             (int)(col[0] * dim), (int)(col[1] * dim), (int)(col[2] * dim), a);
}

/* One dancer. `dim` darkens every colour, which is how the reflection under the
 * floor is drawn; `rim` is the strength of the cool edge light. */
static void dn2_figure(Cv *c, const double *px, const double *py, double H,
                       const Dn2Kit *kit, double dim, double rim)
{
    double hx = px[DN2_HEAD], hy = py[DN2_HEAD];
    double waistY = (py[DN2_SHL] + py[DN2_HIPL]) * 0.5 + H * 0.020;
    double xo = -H * 0.010, yo = -H * 0.009;
    int    i;

    /* the far leg, then the far arm: the torso is painted over both roots */
    dn2_limb(c, px[DN2_HIPR], py[DN2_HIPR], px[DN2_KNR], py[DN2_KNR],
             H * 0.058, H * 0.040, kit->tights, 255, dim);
    dn2_limb(c, px[DN2_KNR], py[DN2_KNR], px[DN2_FTR], py[DN2_FTR],
             H * 0.040, H * 0.024, kit->tights, 255, dim);
    dn2_limb(c, px[DN2_SHR], py[DN2_SHR], px[DN2_ELR], py[DN2_ELR],
             H * 0.029, H * 0.022, kit->skin, 255, dim);
    dn2_limb(c, px[DN2_ELR], py[DN2_ELR], px[DN2_WRR], py[DN2_WRR],
             H * 0.022, H * 0.015, kit->skin, 255, dim);

    /* the near leg */
    dn2_limb(c, px[DN2_HIPL], py[DN2_HIPL], px[DN2_KNL], py[DN2_KNL],
             H * 0.060, H * 0.041, kit->tights, 255, dim);
    dn2_limb(c, px[DN2_KNL], py[DN2_KNL], px[DN2_FTL], py[DN2_FTL],
             H * 0.041, H * 0.025, kit->tights, 255, dim);

    /* the body: shoulders taper to a waist and flare again at the hips, so the
     * silhouette is a person and not a box */
    {
        double xs[8], ys[8];
        double hipx = (px[DN2_HIPL] + px[DN2_HIPR]) * 0.5;
        double cropY = py[DN2_HIPL] - H * 0.085;     /* where the top ends */

        xs[0] = px[DN2_SHL] - H * 0.006; ys[0] = py[DN2_SHL] - H * 0.008;
        xs[1] = px[DN2_SHR] + H * 0.006; ys[1] = py[DN2_SHR] - H * 0.008;
        xs[2] = hipx + H * 0.048;        ys[2] = waistY;
        xs[3] = hipx + H * 0.050;        ys[3] = py[DN2_HIPL] + H * 0.012;
        xs[4] = hipx + H * 0.044;        ys[4] = py[DN2_HIPL] + H * 0.058;
        xs[5] = hipx - H * 0.044;        ys[5] = py[DN2_HIPL] + H * 0.058;
        xs[6] = hipx - H * 0.050;        ys[6] = py[DN2_HIPL] + H * 0.012;
        xs[7] = hipx - H * 0.048;        ys[7] = waistY;
        cv_poly(c, xs, ys, 8,
                (int)(kit->skin[0] * dim * 0.96), (int)(kit->skin[1] * dim * 0.96),
                (int)(kit->skin[2] * dim * 0.96), 255);

        /* the crop top over the chest, ending above the waist */
        xs[0] = px[DN2_SHL] - H * 0.008; ys[0] = py[DN2_SHL] - H * 0.010;
        xs[1] = px[DN2_SHR] + H * 0.008; ys[1] = py[DN2_SHR] - H * 0.010;
        xs[2] = hipx + H * 0.050;        ys[2] = cropY;
        xs[3] = hipx - H * 0.050;        ys[3] = cropY;
        cv_poly(c, xs, ys, 4,
                (int)(kit->top[0] * dim), (int)(kit->top[1] * dim),
                (int)(kit->top[2] * dim), 255);

        /* the hips: the tights come up over them */
        xs[0] = hipx - H * 0.052; ys[0] = py[DN2_HIPL] - H * 0.034;
        xs[1] = hipx + H * 0.052; ys[1] = py[DN2_HIPR] - H * 0.034;
        xs[2] = hipx + H * 0.048; ys[2] = py[DN2_HIPL] + H * 0.056;
        xs[3] = hipx - H * 0.048; ys[3] = py[DN2_HIPL] + H * 0.056;
        cv_poly(c, xs, ys, 4,
                (int)(kit->tights[0] * dim), (int)(kit->tights[1] * dim),
                (int)(kit->tights[2] * dim), 255);
    }

    /* the neck */
    cv_line(c, px[DN2_NECK], py[DN2_NECK] + H * 0.010,
            hx, hy + H * 0.020, H * 0.030,
            (int)(kit->skin[0] * dim * 0.85), (int)(kit->skin[1] * dim * 0.85),
            (int)(kit->skin[2] * dim * 0.85), 255);

    /* the near arm */
    dn2_limb(c, px[DN2_SHL], py[DN2_SHL], px[DN2_ELL], py[DN2_ELL],
             H * 0.030, H * 0.023, kit->skin, 255, dim);
    dn2_limb(c, px[DN2_ELL], py[DN2_ELL], px[DN2_WRL], py[DN2_WRL],
             H * 0.023, H * 0.015, kit->skin, 255, dim);

    /* the head: face first, then the hair over the top and back of it, so the
     * face is not swallowed by a second ball */
    cv_ball(c, hx, hy, H * 0.056,
            (int)(kit->skin[0] * dim), (int)(kit->skin[1] * dim),
            (int)(kit->skin[2] * dim),
            (int)(kit->skin[0] * dim * 1.10), (int)(kit->skin[1] * dim * 1.10),
            (int)(kit->skin[2] * dim * 1.10));
    cv_ell_soft(c, hx - H * 0.004, hy - H * 0.030, H * 0.062, H * 0.034,
                (int)(kit->hair[0] * dim), (int)(kit->hair[1] * dim),
                (int)(kit->hair[2] * dim), 255);
    cv_ell_soft(c, hx - H * 0.042, hy + H * 0.004, H * 0.026, H * 0.038,
                (int)(kit->hair[0] * dim), (int)(kit->hair[1] * dim),
                (int)(kit->hair[2] * dim), 255);
    /* the face, just enough of it to read as a face */
    cv_set(c, cv_i(hx - H * 0.012), cv_i(hy + H * 0.006), 40, 30, 28, 190);
    cv_set(c, cv_i(hx + H * 0.014), cv_i(hy + H * 0.004), 40, 30, 28, 190);
    cv_line(c, hx - H * 0.006, hy + H * 0.028, hx + H * 0.008, hy + H * 0.028,
            H * 0.005, 130, 80, 74, 150);
    {
        double sw = fsind(dn2_t * 0.9 + hx * 0.01) * H * 0.016;

        cv_taper(c, hx - H * 0.034, hy - H * 0.028,
                 hx - H * 0.082 + sw, hy + H * 0.070,
                 H * 0.020, H * 0.009,
                 (int)(kit->hair[0] * dim), (int)(kit->hair[1] * dim),
                 (int)(kit->hair[2] * dim), 255);
    }

    /* the shoes, and the shadow they cast on the floor */
    for (i = 0; i < 2; i++) {
        double fx = i ? px[DN2_FTR] : px[DN2_FTL];
        double fy = i ? py[DN2_FTR] : py[DN2_FTL];

        cv_ell_soft(c, fx + H * 0.010, fy + H * 0.014, H * 0.056, H * 0.018,
                    10, 12, 20, 255);
        cv_ell_soft(c, fx + H * 0.010, fy + H * 0.006, H * 0.054, H * 0.021,
                    (int)(226 * dim), (int)(231 * dim), (int)(240 * dim), 255);
    }

    /* The rim: a cool line on the light side of every limb, drawn over the
     * fill. At this size it is what makes a dark figure legible in a dark
     * room. */
    if (rim > 0.02) {
        int rr = (int)(120 * rim * dim + 26), rg = (int)(170 * rim * dim + 28);
        int rb = (int)(212 * rim * dim + 32);
        int ra = (int)(40 + 74 * rim);

        cv_line(c, px[DN2_SHL] + xo, py[DN2_SHL] + yo, px[DN2_ELL] + xo * 0.6,
                py[DN2_ELL] + yo * 0.6, H * 0.008, rr, rg, rb, ra);
        cv_line(c, px[DN2_ELL] + xo * 0.6, py[DN2_ELL] + yo * 0.6,
                px[DN2_WRL] + xo * 0.4, py[DN2_WRL] + yo * 0.4, H * 0.006,
                rr, rg, rb, ra);
        cv_line(c, px[DN2_SHR] + xo, py[DN2_SHR] + yo, px[DN2_ELR] + xo * 0.6,
                py[DN2_ELR] + yo * 0.6, H * 0.008, rr, rg, rb, (int)(ra * 0.75));
        cv_line(c, px[DN2_ELR] + xo * 0.6, py[DN2_ELR] + yo * 0.6,
                px[DN2_WRR] + xo * 0.4, py[DN2_WRR] + yo * 0.4, H * 0.006,
                rr, rg, rb, (int)(ra * 0.75));
        cv_line(c, px[DN2_HIPL] + xo, py[DN2_HIPL] + yo, px[DN2_KNL] + xo * 0.5,
                py[DN2_KNL] + yo * 0.5, H * 0.008, rr, rg, rb, (int)(ra * 0.5));
        cv_line(c, px[DN2_KNL] + xo * 0.5, py[DN2_KNL] + yo * 0.5,
                px[DN2_FTL] + xo * 0.3, py[DN2_FTL] + yo * 0.3, H * 0.006,
                rr, rg, rb, (int)(ra * 0.40));
        cv_ring(c, hx, hy, H * 0.056, H * 0.006, rr, rg, rb, (int)(ra * 0.7));
        cv_line(c, px[DN2_SHL], py[DN2_SHL] - H * 0.004,
                px[DN2_SHR], py[DN2_SHR] - H * 0.004, H * 0.006,
                rr, rg, rb, (int)(ra * 0.5));
    }
}

static void art_dance(Cv *c, const UiModel *m)
{
    static const Dn2Kit kits[3] = {
        { { 178,  62,  66 }, { 198, 152, 120 }, { 42, 30, 28 }, { 34, 37, 58 } },
        { {  40, 132, 152 }, { 200, 156, 124 }, { 48, 34, 30 }, { 32, 35, 56 } },
        { {  44, 126, 148 }, { 192, 146, 116 }, { 38, 28, 26 }, { 30, 33, 54 } }
    };
    double t   = m->elapsed_sec;
    double w   = (double)c->w, h = (double)c->h;
    double yf  = h * 0.795;
    double bp  = beat_pulse(m);
    int    i;

    dn2_t = t;

    if (!dn2_plate(c))
        return;
    memcpy(c->p, s_dn2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* --- the light in the room ------------------------------------------- */
    /* the column over the middle dancer: the design has her standing in it */
    cv_beam_add(c, w * 0.50 - w * 0.014, 0.0, w * 0.50, yf + h * 0.06,
                w * 0.012, w * 0.095, 80, 136, 200, 92);
    cv_beam_add(c, w * 0.50 - w * 0.002, 0.0, w * 0.50 + w * 0.004, yf + h * 0.02,
                w * 0.004, w * 0.034, 140, 200, 245, 74);
    /* two more crossing the back wall */
    cv_beam_add(c, w * 0.20, -h * 0.05, w * 0.42, yf,
                w * 0.007, w * 0.080, 46, 88, 150, 44);
    cv_beam_add(c, w * 0.82, -h * 0.05, w * 0.62, yf,
                w * 0.007, w * 0.070, 46, 88, 150, 38);

    /* haze: a soft fog bank across the stage, brighter where the light is */
    cv_soft(c, w * 0.50, yf - h * 0.20, w * 0.30, 40, 70, 120, 26);
    cv_soft(c, w * 0.32, yf - h * 0.06, w * 0.24, 30, 54, 96, 20);

    /* --- the dancers ------------------------------------------------------ */
    {
        double base[3]  = { 0.5, 0.285, 0.735 };
        double hgt[3]   = { 0.60, 0.40, 0.395 };
        int    order[3] = { 1, 2, 0 };        /* far ones first */
        int    k;

        /* the reflections first, so the floor's gloss can lie over all three */
        for (k = 0; k < 3; k++) {
            int    who = order[k];
            double cx  = w * base[who] + fsind(t * 0.23 + (double)who) * w * 0.006;
            double H   = h * hgt[who];
            double px[DN2_JOINTS], py[DN2_JOINTS], mp[DN2_JOINTS];

            dn2_pose(px, py, cx, yf + h * 0.028, H, m, who);
            cv_ell_soft(c, cx, yf + h * 0.030, H * 0.20, H * 0.030, 0, 0, 0, 130);
            for (i = 0; i < DN2_JOINTS; i++)
                mp[i] = yf + h * 0.030 + (yf + h * 0.030 - py[i]) * 0.50;
            dn2_figure(c, px, mp, H * 0.94, &kits[who], 0.20, 0.26);
        }
        /* the floor's polish over them: translucent, so they fade downward */
        cv_rect(c, 0, cv_i(yf + h * 0.030), c->w, cv_i(h * 0.10), 9, 13, 26, 88);

        for (k = 0; k < 3; k++) {
            int    who = order[k];
            double cx  = w * base[who] + fsind(t * 0.23 + (double)who) * w * 0.006;
            double H   = h * hgt[who];
            double px[DN2_JOINTS], py[DN2_JOINTS];
            double rim = (who == 0 ? 0.95 : 0.55) * (0.55 + 0.45 * bp);

            dn2_pose(px, py, cx, yf + h * 0.028, H, m, who);
            dn2_figure(c, px, py, H, &kits[who], 1.0, rim);
        }
    }

    /* --- the cans throw their light up the wall --------------------------- */
    for (i = 0; i < 5; i++) {
        double cx = w * (0.12 + 0.19 * (double)i);
        double a  = (18.0 + 26.0 * (0.5 + 0.5 * fsind(t * 1.7 + (double)i)));

        cv_soft(c, cx, h * 0.905, w * 0.022, 90, 150, 200, (int)a);
        cv_beam_add(c, cx, h * 0.90, cx + (cx - w * 0.5) * 0.10, h * 0.995,
                    3.0, w * 0.020, 70, 120, 180, (int)a);
    }

    /* a little dust in the beams */
    art_sparks(c, m, 0.0, w, h * 0.06, yf, 26, 150, 200, 240);
}

/* --------------------------------------------------------------- dance 2 -- */

/* Three machines dancing in a basement gym.
 *
 * The room is a baked plate: the wall bars down the back, the painted floor
 * with its yellow line, the darker skirting. The dancers are built from the
 * same fourteen joints as the club's, but every part of them is a machine -
 * a box head with a visor and an antenna, a barrel body, jointed rods - and
 * their moves are snapped to the beat rather than eased through it. */

static unsigned char *s_d22_plate;
static size_t         s_d22_cap;
static int            s_d22_w, s_d22_h;

static void d22_box(Cv *c, double cx, double cy, double hw, double hh,
                    int r, int g, int b, int a)
{
    cv_rect(c, cv_i(cx - hw), cv_i(cy - hh), cv_i(hw * 2.0), cv_i(hh * 2.0),
            r, g, b, a);
    cv_ell_soft(c, cx - hw, cy - hh, hw * 0.30, hh * 0.30, r, g, b, a);
    cv_ell_soft(c, cx + hw, cy - hh, hw * 0.30, hh * 0.30, r, g, b, a);
    cv_ell_soft(c, cx - hw, cy + hh, hw * 0.30, hh * 0.30, r, g, b, a);
    cv_ell_soft(c, cx + hw, cy + hh, hw * 0.30, hh * 0.30, r, g, b, a);
}

static int d22_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double yf = h * 0.80;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, k;

    if (s_d22_plate && s_d22_w == c->w && s_d22_h == c->h)
        return 1;
    if (!s_d22_plate || s_d22_cap < need) {
        free(s_d22_plate);
        s_d22_plate = cv_alloc(c->w, c->h);
        s_d22_cap   = s_d22_plate ? need : 0;
        s_d22_w = 0;
        s_d22_h = 0;
    }
    if (!s_d22_plate)
        return 0;
    s_d22_w = c->w;
    s_d22_h = c->h;

    p.p = s_d22_plate;
    p.w = c->w;
    p.h = c->h;

    /* the basement: a wall of painted board, darker at the floor */
    cv_vgrad(&p, 0, 0, p.w, p.h, 12, 15, 19, 6, 7, 10);
    cv_vgrad(&p, 0, cv_i(h * 0.10), p.w, cv_i(yf - h * 0.10),
             16, 19, 23, 9, 11, 14);

    /* the wall bars: four banks of slats between uprights */
    for (k = 0; k < 4; k++) {
        double x0 = w * (0.055 + 0.225 * (double)k);
        double x1 = x0 + w * 0.195;

        cv_rect(&p, cv_i(x0), cv_i(h * 0.12), cv_i(x1 - x0), cv_i(yf - h * 0.12),
                10, 12, 15, 255);
        for (i = 0; i < 10; i++) {
            double y = h * (0.150 + 0.058 * (double)i);

            cv_line(&p, x0 + 3.0, y, x1 - 3.0, y, 5.5, 42, 48, 57, 255);
            cv_line(&p, x0 + 3.0, y - 2.6, x1 - 3.0, y - 2.6, 1.8, 78, 88, 100, 220);
            cv_line(&p, x0 + 3.0, y + 2.4, x1 - 3.0, y + 2.4, 1.4, 22, 26, 32, 200);
        }
        /* the uprights either side */
        cv_rect(&p, cv_i(x0) - 5, cv_i(h * 0.115), 5, cv_i(yf - h * 0.115),
                22, 27, 34, 255);
        cv_rect(&p, cv_i(x0) - 5, cv_i(h * 0.115), 2, cv_i(yf - h * 0.115),
                48, 58, 70, 200);
    }

    /* the skirting, and the polished floor */
    cv_rect(&p, 0, cv_i(yf - h * 0.020), p.w, cv_i(h * 0.022), 18, 21, 26, 255);
    cv_vgrad(&p, 0, cv_i(yf), p.w, cv_i(h * 0.94 - yf), 26, 31, 40, 12, 14, 19);
    for (k = -8; k <= 8; k++) {
        double xb = w * 0.5 + (double)k * w * 0.080;
        double xt = w * 0.5 + (double)k * w * 0.050;

        cv_line(&p, xt, yf, xb, h * 0.94, 1.3, 40, 48, 60, 150);
    }
    for (k = 1; k < 5; k++) {
        double y = yf + (h * 0.94 - yf) * (double)k * (double)k / 25.0;

        cv_line(&p, 0, y, w, y, 1.2, 36, 44, 56, 140);
    }

    /* the yellow line painted across the floor, dashed in perspective */
    for (i = 0; i < 26; i++) {
        double u0 = (double)i / 26.0, u1 = u0 + 0.022;

        cv_line(&p, w * u0, yf + h * 0.052, w * u1, yf + h * 0.052,
                2.6, 190, 164, 60, 210);
    }

    return 1;
}

/* the joints of a machine, in screen pixels. `snap` hard-quantises the arm
 * angles: the robot does not ease into a pose, it arrives. */
static void d22_pose(double *px, double *py, double cx, double floorY, double H,
                     const UiModel *m, int role)
{
    double b    = beat_phase(m);
    double step = (b < 0.5) ? 0.0 : 1.0;              /* two poses a beat */
    double bob  = (b < 0.5) ? fabs(fcosd(3.14159 * b)) : 1.0;
    double hipx, hipy, neckx, necky;
    double a_l, a_r;

    hipy = floorY - H * (0.470 + 0.020 * bob);
    hipx = cx + (step ? 1.0 : -1.0) * H * 0.020;
    neckx = hipx;
    necky = hipy - H * 0.300;

    px[DN2_HEAD] = neckx;
    py[DN2_HEAD] = necky - H * 0.078;
    px[DN2_NECK] = neckx;
    py[DN2_NECK] = necky;

    px[DN2_SHL] = neckx - H * 0.075;
    py[DN2_SHL] = necky + H * 0.012;
    px[DN2_SHR] = neckx + H * 0.075;
    py[DN2_SHR] = necky + H * 0.012;

    px[DN2_HIPL] = hipx - H * 0.055;
    py[DN2_HIPL] = hipy;
    px[DN2_HIPR] = hipx + H * 0.055;
    py[DN2_HIPR] = hipy;

    px[DN2_KNL] = hipx - H * 0.075;
    py[DN2_KNL] = floorY - H * 0.245;
    px[DN2_KNR] = hipx + H * 0.075;
    py[DN2_KNR] = floorY - H * 0.245;
    px[DN2_FTL] = hipx - H * (0.090 + (step ? 0.010 : 0.0));
    py[DN2_FTL] = floorY - H * 0.014;
    px[DN2_FTR] = hipx + H * (0.090 + (step ? 0.0 : 0.010));
    py[DN2_FTR] = floorY - H * 0.014;

    /* the arms: one out and one folded, swapped on the second half of the beat */
    a_l = step ? -0.30 : -1.45;
    a_r = step ? -1.90 : -0.45;
    if (role == 0) {
        a_l = step ? -0.55 : -2.10;
        a_r = step ? -2.20 : -0.55;
    }
    px[DN2_ELL] = px[DN2_SHL] + H * 0.140 * fcosd(a_l);
    py[DN2_ELL] = py[DN2_SHL] + H * 0.140 * fsind(a_l);
    px[DN2_WRL] = px[DN2_ELL] + H * 0.130 * fcosd(a_l + (step ? 0.9 : -0.6));
    py[DN2_WRL] = py[DN2_ELL] + H * 0.130 * fsind(a_l + (step ? 0.9 : -0.6));
    px[DN2_ELR] = px[DN2_SHR] + H * 0.140 * fcosd(a_r);
    py[DN2_ELR] = py[DN2_SHR] + H * 0.140 * fsind(a_r);
    px[DN2_WRR] = px[DN2_ELR] + H * 0.130 * fcosd(a_r - (step ? 0.9 : -0.6));
    py[DN2_WRR] = py[DN2_ELR] + H * 0.130 * fsind(a_r - (step ? 0.9 : -0.6));
}

static void d22_rod(Cv *c, double x0, double y0, double x1, double y1,
                    double w0, double w1, double dim)
{
    int r = (int)(118 * dim), g = (int)(128 * dim), b = (int)(140 * dim);

    cv_taper(c, x0, y0, x1, y1, w0, w1, r, g, b, 255);
    /* the machined highlight down the near side of every rod */
    cv_line(c, x0 - w0 * 0.45, y0 - w0 * 0.3, x1 - w1 * 0.45, y1 - w1 * 0.3,
            w1 * 0.45, (int)(190 * dim), (int)(205 * dim), (int)(220 * dim), 190);
}

static void d22_figure(Cv *c, const double *px, const double *py, double H,
                       double dim, double visor, int role)
{
    double hx = px[DN2_HEAD], hy = py[DN2_HEAD];
    double hipx = (px[DN2_HIPL] + px[DN2_HIPR]) * 0.5;
    double hipy = (py[DN2_HIPL] + py[DN2_HIPR]) * 0.5;
    int    i;

    /* legs: two rods per leg, with a knee ball and a round hip disc */
    d22_rod(c, px[DN2_HIPR], py[DN2_HIPR], px[DN2_KNR], py[DN2_KNR],
            H * 0.026, H * 0.020, dim);
    d22_rod(c, px[DN2_KNR], py[DN2_KNR], px[DN2_FTR], py[DN2_FTR],
            H * 0.020, H * 0.015, dim);
    d22_rod(c, px[DN2_HIPL], py[DN2_HIPL], px[DN2_KNL], py[DN2_KNL],
            H * 0.028, H * 0.021, dim);
    d22_rod(c, px[DN2_KNL], py[DN2_KNL], px[DN2_FTL], py[DN2_FTL],
            H * 0.021, H * 0.015, dim);
    for (i = 0; i < 2; i++) {
        double fx = i ? px[DN2_FTR] : px[DN2_FTL];
        double fy = i ? py[DN2_FTR] : py[DN2_FTL];

        cv_ell_soft(c, fx, fy + H * 0.006, H * 0.040, H * 0.013,
                    (int)(116 * dim), (int)(126 * dim), (int)(138 * dim), 255);
    }
    cv_ball(c, px[DN2_KNL], py[DN2_KNL], H * 0.024,
            (int)(104 * dim), (int)(114 * dim), (int)(126 * dim),
            (int)(180 * dim), (int)(194 * dim), (int)(208 * dim));
    cv_ball(c, px[DN2_KNR], py[DN2_KNR], H * 0.022,
            (int)(96 * dim), (int)(106 * dim), (int)(118 * dim),
            (int)(170 * dim), (int)(184 * dim), (int)(198 * dim));

    /* the hip disc, the shape the design has at the waist */
    cv_ball(c, hipx, hipy + H * 0.020, H * 0.055,
            (int)(96 * dim), (int)(106 * dim), (int)(118 * dim),
            (int)(186 * dim), (int)(200 * dim), (int)(214 * dim));
    cv_ring(c, hipx, hipy + H * 0.020, H * 0.055, H * 0.006,
            (int)(70 * dim), (int)(80 * dim), (int)(92 * dim), 190);

    /* the barrel: a body that tapers at the waist and again at the neck */
    {
        double xs[8], ys[8];

        xs[0] = px[DN2_SHL] - H * 0.012; ys[0] = py[DN2_SHL] - H * 0.010;
        xs[1] = px[DN2_SHR] + H * 0.012; ys[1] = py[DN2_SHR] - H * 0.010;
        xs[2] = hipx + H * 0.062;        ys[2] = hipy - H * 0.060;
        xs[3] = hipx + H * 0.050;        ys[3] = hipy + H * 0.010;
        xs[4] = hipx + H * 0.034;        ys[4] = hipy + H * 0.048;
        xs[5] = hipx - H * 0.034;        ys[5] = hipy + H * 0.048;
        xs[6] = hipx - H * 0.050;        ys[6] = hipy + H * 0.010;
        xs[7] = hipx - H * 0.062;        ys[7] = hipy - H * 0.060;
        cv_poly(c, xs, ys, 8,
                (int)(92 * dim), (int)(102 * dim), (int)(116 * dim), 255);
        /* the lit side of the barrel, and its shade */
        cv_line(c, hipx - H * 0.050, hipy - H * 0.040,
                hipx - H * 0.030, hipy + H * 0.030,
                H * 0.030, (int)(150 * dim), (int)(164 * dim), (int)(180 * dim), 150);
        cv_line(c, hipx + H * 0.048, hipy - H * 0.040,
                hipx + H * 0.028, hipy + H * 0.030,
                H * 0.022, (int)(48 * dim), (int)(54 * dim), (int)(64 * dim), 170);
        /* the rounded bottom of the barrel, and the rim light down its left */
        cv_ell_soft(c, hipx, hipy + H * 0.026, H * 0.050, H * 0.030,
                    (int)(96 * dim), (int)(106 * dim), (int)(120 * dim), 255);
        cv_line(c, hipx - H * 0.058, hipy - H * 0.060,
                hipx - H * 0.044, hipy + H * 0.030,
                H * 0.007, (int)(196 * dim), (int)(212 * dim), (int)(228 * dim), 170);
    }

    /* arms */
    d22_rod(c, px[DN2_SHR], py[DN2_SHR], px[DN2_ELR], py[DN2_ELR],
            H * 0.021, H * 0.017, dim);
    d22_rod(c, px[DN2_ELR], py[DN2_ELR], px[DN2_WRR], py[DN2_WRR],
            H * 0.017, H * 0.013, dim);
    cv_ball(c, px[DN2_ELR], py[DN2_ELR], H * 0.018,
            (int)(104 * dim), (int)(114 * dim), (int)(126 * dim),
            (int)(180 * dim), (int)(194 * dim), (int)(208 * dim));
    d22_rod(c, px[DN2_SHL], py[DN2_SHL], px[DN2_ELL], py[DN2_ELL],
            H * 0.022, H * 0.018, dim);
    d22_rod(c, px[DN2_ELL], py[DN2_ELL], px[DN2_WRL], py[DN2_WRL],
            H * 0.018, H * 0.013, dim);
    cv_ball(c, px[DN2_ELL], py[DN2_ELL], H * 0.019,
            (int)(110 * dim), (int)(120 * dim), (int)(132 * dim),
            (int)(190 * dim), (int)(204 * dim), (int)(218 * dim));

    /* the head: a box, a visor and an antenna */
    d22_box(c, hx, hy, H * 0.062, H * 0.052,
            (int)(96 * dim), (int)(106 * dim), (int)(120 * dim), 255);
    cv_rect(c, cv_i(hx - H * 0.062), cv_i(hy - H * 0.052),
            cv_i(H * 0.124), 2, (int)(150 * dim), (int)(164 * dim),
            (int)(180 * dim), 200);
    /* the visor: the only light on the machine */
    {
        int a = (int)(120 + 130 * visor);
        int r = (int)(70 * dim), g = (int)(210 * dim), b = (int)(230 * dim);

        cv_line(c, hx - H * 0.044, hy + H * 0.004, hx + H * 0.044, hy + H * 0.004,
                H * 0.016, r, g, b, a);
        cv_line(c, hx - H * 0.044, hy + H * 0.004, hx + H * 0.044, hy + H * 0.004,
                H * 0.030, r, g, b, a / 5);
        cv_soft(c, hx, hy + H * 0.004, H * 0.090, r, g, b, a / 6);
    }
    cv_line(c, hx, hy - H * 0.052, hx, hy - H * 0.090, 1.6,
            (int)(120 * dim), (int)(130 * dim), (int)(144 * dim), 220);
    cv_soft(c, hx, hy - H * 0.092, H * 0.010, 230, 90, 70, (int)(160 * visor));

    /* the neck joint */
    cv_ball(c, hx, py[DN2_NECK] + H * 0.020, H * 0.024,
            (int)(88 * dim), (int)(98 * dim), (int)(110 * dim),
            (int)(170 * dim), (int)(184 * dim), (int)(198 * dim));
}

static void art_dance2(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double yf  = h * 0.80;
    double bp  = beat_pulse(m);
    int    i;

    if (!d22_plate(c))
        return;
    memcpy(c->p, s_d22_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the light: one soft column from above and a raking beam from the left */
    cv_beam_add(c, w * 0.44, -h * 0.04, w * 0.50, yf + h * 0.04,
                w * 0.020, w * 0.11, 130, 140, 158, 62);
    cv_beam_add(c, w * 0.05, -h * 0.02, w * 0.55, yf,
                w * 0.010, w * 0.14, 110, 120, 140, 26);
    cv_soft(c, w * 0.50, yf - h * 0.16, w * 0.26, 60, 68, 82, 30);

    {
        double base[3]  = { 0.50, 0.275, 0.725 };
        double hgt[3]   = { 0.56, 0.38, 0.375 };
        int    order[3] = { 1, 2, 0 };
        int    k;

        for (k = 0; k < 3; k++) {
            int    who = order[k];
            double cx  = w * base[who];
            double H   = h * hgt[who];
            double px[DN2_JOINTS], py[DN2_JOINTS], mp[DN2_JOINTS];

            d22_pose(px, py, cx, yf + h * 0.030, H, m, who);
            cv_ell_soft(c, cx, yf + h * 0.032, H * 0.22, H * 0.028, 0, 0, 0, 120);
            for (i = 0; i < DN2_JOINTS; i++)
                mp[i] = yf + h * 0.032 + (yf + h * 0.032 - py[i]) * 0.50;
            d22_figure(c, px, mp, H * 0.94, 0.22, 0.25, who);
        }
        cv_rect(c, 0, cv_i(yf + h * 0.032), c->w, cv_i(h * 0.09), 12, 15, 21, 90);

        for (k = 0; k < 3; k++) {
            int    who = order[k];
            double cx  = w * base[who];
            double H   = h * hgt[who];
            double px[DN2_JOINTS], py[DN2_JOINTS];

            d22_pose(px, py, cx, yf + h * 0.030, H, m, who);
            d22_figure(c, px, py, H, 1.0, (0.35 + 0.65 * bp) * (who == 0 ? 1.0 : 0.7),
                       who);
        }
    }

    /* dust in the beams */
    art_sparks(c, m, 0.0, w, h * 0.06, yf, 22, 150, 158, 176);
    (void)lv;
    (void)t;
}

/* --------------------------------------------------------------- dance 3 -- */

/* A theatre: red curtains, a dark stage and one dancer turning in a pool of
 * light.
 *
 * The house is a plate - curtains with their folds, the valance over them, the
 * backdrop, the boards and the footlights along the front edge. The dancer is
 * the same fourteen joints as the club stage, with a skirt thrown out by the
 * turn, and the turn itself is drawn as a ring of ghosts around her: the same
 * outline, a few degrees behind, fading as it goes. */

static unsigned char *s_d32_plate;
static size_t         s_d32_cap;
static int            s_d32_w, s_d32_h;

/* one curtain leg: folds made of vertical bands whose width follows a sine, so
 * the cloth gathers and opens instead of standing in stripes */
static void d32_curtain(Cv *c, double x0, double x1, double y0, double y1,
                        int dir)
{
    int i, n = 15;

    cv_vgrad(c, cv_i(x0), cv_i(y0), cv_i(x1 - x0), cv_i(y1 - y0),
             86, 10, 16, 26, 2, 6);
    for (i = 0; i < n; i++) {
        double u  = ((double)i + 0.5) / (double)n;
        double x  = x0 + (x1 - x0) * u;
        double f  = fsind(u * 11.0 + (double)dir * 1.3);
        double wd = (x1 - x0) / (double)n * (0.75 + 0.55 * f);

        /* the fold: dark in the crease, brighter on the roll of the cloth */
        cv_line(c, x, y0, x + f * 10.0, y1, wd,
                52 + (int)(34 * f), 4 + (int)(4 * f), 10 + (int)(5 * f), 255);
        cv_line(c, x + f * 10.0 - wd * 0.34, y0, x + f * 10.0 - wd * 0.34, y1,
                wd * 0.36, 150 + (int)(52 * f), 18 + (int)(10 * f),
                26 + (int)(12 * f), 150);
        cv_line(c, x + f * 10.0 + wd * 0.34, y0, x + f * 10.0 + wd * 0.34, y1,
                wd * 0.24, 16, 1, 4, 170);
    }
    /* the hem shadow at the bottom */
    cv_line(c, x0, y1 - 4.0, x1, y1 - 4.0, 8.0, 8, 1, 3, 190);
}

static int d32_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double top = h * 0.055;               /* under the valance */
    double yf  = h * 0.845;               /* the front of the boards */
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, k;

    if (s_d32_plate && s_d32_w == c->w && s_d32_h == c->h)
        return 1;
    if (!s_d32_plate || s_d32_cap < need) {
        free(s_d32_plate);
        s_d32_plate = cv_alloc(c->w, c->h);
        s_d32_cap   = s_d32_plate ? need : 0;
        s_d32_w = 0;
        s_d32_h = 0;
    }
    if (!s_d32_plate)
        return 0;
    s_d32_w = c->w;
    s_d32_h = c->h;

    p.p = s_d32_plate;
    p.w = c->w;
    p.h = c->h;

    /* the back of the stage: a warm maroon wall, darker at the wings */
    cv_vgrad(&p, 0, 0, p.w, p.h, 30, 8, 18, 12, 4, 9);
    cv_vgrad(&p, cv_i(w * 0.22), cv_i(top), cv_i(w * 0.56), cv_i(yf - top),
             74, 26, 38, 40, 12, 20);
    cv_soft(&p, w * 0.5, h * 0.50, w * 0.32, 96, 40, 48, 60);

    /* the curtains at the wings, and the valance over the top */
    d32_curtain(&p, -w * 0.02, w * 0.245, top, yf, 1);
    d32_curtain(&p, w * 0.755, w * 1.02, top, yf, -1);
    cv_rect(&p, 0, 0, p.w, cv_i(h * 0.085), 30, 3, 7, 255);
    for (i = 0; i < 40; i++) {
        double x = w * (double)i / 39.0;
        double f = fsind(x * 0.05);

        cv_line(&p, x, 0, x, h * 0.085 + f * 3.0, w / 39.0 * 1.3,
                52 + (int)(28 * f), 4, 8, 255);
    }
    cv_line(&p, 0, h * 0.085, w, h * 0.085, 4.0, 10, 1, 3, 230);
    cv_line(&p, 0, h * 0.044, w, h * 0.044, 2.0, 168, 128, 60, 90);

    /* the boards: dark, with the joins running away from the eye */
    cv_vgrad(&p, 0, cv_i(yf - h * 0.12), p.w, cv_i(h * 0.12), 26, 8, 14, 18, 5, 9);
    cv_vgrad(&p, 0, cv_i(yf), p.w, p.h - cv_i(yf), 22, 7, 12, 10, 3, 6);
    for (k = -8; k <= 8; k++) {
        double xb = w * 0.5 + (double)k * w * 0.075;
        double xt = w * 0.5 + (double)k * w * 0.045;

        cv_line(&p, xt, yf - h * 0.12, xb, h, 1.4, 40, 14, 22, 130);
    }
    cv_line(&p, 0, yf, w, yf, 2.0, 60, 26, 30, 190);

    /* the footlights along the front edge */
    for (i = 0; i < 11; i++) {
        double cx = w * (0.055 + 0.089 * (double)i);

        cv_ell_soft(&p, cx, yf + h * 0.018, w * 0.007, h * 0.008, 14, 10, 8, 255);
        cv_ball(&p, cx, yf + h * 0.010, w * 0.006, 70, 62, 44, 120, 110, 80);
        cv_ring(&p, cx, yf + h * 0.010, w * 0.006, 1.2, 150, 130, 84, 190);
    }

    return 1;
}

static void art_dance3(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double yf  = h * 0.845;
    double bp  = beat_pulse(m);
    double cx  = w * 0.50;
    double H   = h * 0.62;
    double px[DN2_JOINTS], py[DN2_JOINTS], mp[DN2_JOINTS];
    double spin = t * (1.6 + 1.1 * lv);
    int    i;

    if (!d32_plate(c))
        return;
    memcpy(c->p, s_d32_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the pool of light she stands in, and the cone that makes it */
    cv_beam_add(c, cx - w * 0.004, h * 0.02, cx + w * 0.010, yf + h * 0.02,
                w * 0.006, w * 0.105, 240, 214, 190, 34);
    cv_beam_add(c, cx - w * 0.002, h * 0.02, cx + w * 0.004, yf + h * 0.01,
                w * 0.002, w * 0.030, 255, 240, 214, 30);
    cv_ell_soft(c, cx, yf + h * 0.012, w * 0.20, h * 0.045, 210, 176, 150, 40);
    cv_soft(c, cx, yf - h * 0.22, w * 0.18, 120, 84, 76, 34);

    /* the dancer, turning */
    dn2_pose(px, py, cx, yf + h * 0.010, H, m, 0);
    /* arms out into the turn, one foot just off the boards */
    {
        double reach = 0.30 * H;
        double lift  = 0.035 * H * (0.4 + 0.6 * bp);

        px[DN2_ELL] = px[DN2_SHL] - reach * 0.55;
        py[DN2_ELL] = py[DN2_SHL] + reach * 0.16;
        px[DN2_WRL] = px[DN2_ELL] - reach * 0.62;
        py[DN2_WRL] = py[DN2_ELL] - reach * 0.10;
        px[DN2_ELR] = px[DN2_SHR] + reach * 0.55;
        py[DN2_ELR] = py[DN2_SHR] + reach * 0.16;
        px[DN2_WRR] = px[DN2_ELR] + reach * 0.62;
        py[DN2_WRR] = py[DN2_ELR] - reach * 0.10;
        px[DN2_FTL] = px[DN2_HIPL] - H * 0.045;
        py[DN2_FTL] = yf - H * (0.020 + lift / H);
        px[DN2_KNL] = px[DN2_HIPL] - H * 0.035;
        py[DN2_KNL] = yf - H * (0.250 + lift / H * 0.5);
        px[DN2_FTR] = px[DN2_HIPR] + H * 0.100;
        py[DN2_FTR] = yf - H * 0.016;
        px[DN2_KNR] = px[DN2_HIPR] + H * 0.070;
        py[DN2_KNR] = yf - H * 0.250;
    }

    /* the reflection under her, then the boards' polish over it */
    for (i = 0; i < DN2_JOINTS; i++)
        mp[i] = yf + h * 0.008 + (yf + h * 0.008 - py[i]) * 0.46;
    dn2_figure(c, px, mp, H * 0.96, &(const Dn2Kit){ { 178, 62, 96 },
               { 206, 154, 120 }, { 40, 26, 26 }, { 30, 32, 52 } }, 0.26, 0.0);
    cv_rect(c, 0, cv_i(yf + h * 0.006), c->w, cv_i(h * 0.08), 16, 5, 10, 110);

    /* the ring of ghosts: the same figure a few degrees behind the turn */
    for (i = 3; i >= 1; i--) {
        double gx = cx + fsind(spin - 0.06 * (double)i) * H * 0.055;
        double gpx[DN2_JOINTS], gpy[DN2_JOINTS];
        int    j;

        for (j = 0; j < DN2_JOINTS; j++) {
            gpx[j] = px[j] + (gx - cx);
            gpy[j] = py[j];
        }
        dn2_figure(c, gpx, gpy, H, &(const Dn2Kit){ { 178, 62, 96 },
                   { 206, 154, 120 }, { 40, 26, 26 }, { 30, 32, 52 } },
                   0.10 + 0.04 * (double)(3 - i), 0.0);
    }

    /* the ring of light the turn leaves in the air */
    {
        double r = H * (0.30 + 0.03 * bp);
        int    a;

        for (i = 0; i < 40; i++) {
            double ang = (double)i / 40.0 * 6.2831853 + spin * 0.6;
            double x = cx + fcosd(ang) * r;
            double y = py[DN2_SHL] + fsind(ang) * r * 0.34;
            double f = 0.35 + 0.65 * (0.5 + 0.5 * fsind((double)i * 0.9 + spin));

            a = (int)(70.0 * f * (0.4 + 0.6 * lv));
            if (a > 2)
                cv_add(c, cv_i(x), cv_i(y), 240, 200, 200, a);
        }
    }

    dn2_figure(c, px, py, H, &(const Dn2Kit){ { 178, 62, 96 },
               { 206, 154, 120 }, { 40, 26, 26 }, { 30, 32, 52 } },
               1.0, 0.75 + 0.25 * bp);

    /* the skirt, thrown out by the turn */
    {
        double hipx = (px[DN2_HIPL] + px[DN2_HIPR]) * 0.5;
        double hipy = py[DN2_HIPL];
        double flare = H * (0.130 + 0.022 * bp) * (0.90 + 0.10 * fcosd(spin));
        double xs[12], ys[12];
        int    j, n = 0;

        xs[n] = hipx - H * 0.055; ys[n] = hipy - H * 0.010; n++;
        for (j = 0; j < 8; j++) {
            double u = (double)j / 7.0 * 2.0 - 1.0;

            xs[n] = hipx + u * flare;
            ys[n] = hipy + H * 0.078 + (1.0 - u * u) * H * 0.008
                  + fsind(u * 5.0 + spin * 2.2) * H * 0.010;
            n++;
        }
        xs[n] = hipx + H * 0.055; ys[n] = hipy - H * 0.010; n++;
        cv_poly(c, xs, ys, n, 188, 74, 104, 245);
        /* the shaded underside and the lit rim of the hem */
        cv_line(c, xs[1], ys[1] + H * 0.006, xs[n - 2], ys[n - 2] + H * 0.006,
                H * 0.026, 116, 28, 46, 200);
        for (j = 1; j < n - 1; j++)
            cv_line(c, xs[j - 1], ys[j - 1], xs[j], ys[j], 1.4,
                    236, 152, 172, 150);
        /* pleats: a few dark rays from the waist to the hem */
        for (j = 0; j < 5; j++) {
            double u = (double)j / 4.0 * 2.0 - 1.0;

            cv_line(c, hipx + u * H * 0.020, hipy,
                    hipx + u * flare * 0.85, hipy + H * 0.080,
                    1.2, 120, 30, 50, 130);
        }
    }


    /* the footlights throw their own little glow up into the boards */
    for (i = 0; i < 11; i++) {
        double fx = w * (0.055 + 0.089 * (double)i);
        int    a  = (int)(26 + 26 * (0.5 + 0.5 * fsind(t * 2.1 + (double)i)));

        cv_soft(c, fx, yf + h * 0.004, w * 0.016, 220, 178, 120, a);
    }

    art_sparks(c, m, 0.0, w, h * 0.10, yf, 12, 230, 200, 190);
}

/* ---------------------------------------------------- the performers, v2 -- */

/* A wardrobe is a handful of colours, one per performer. Skin, cloth and shoe
 * are separated because a figure reads as dressed only when the three do not
 * shade the same way. */
typedef struct {
    int skin_r, skin_g, skin_b;
    int top_r,  top_g,  top_b;
    int leg_r,  leg_g,  leg_b;
    int shoe_r, shoe_g, shoe_b;
    int hair_r, hair_g, hair_b;
} Kit;

/* A material is a rig with its own gloss. Handing every surface the one global
 * sheen is most of why the first pass looked like a shop mannequin: skin took
 * the same hard highlight as a plastic shoe. */
static Rig art_mat(const Rig *rig, double sheen)
{
    Rig r = *rig;

    r.sheen = rig->sheen * sheen;
    return r;
}

static void lerp2(double x0, double y0, double x1, double y1, double u,
                  double *ox, double *oy)
{
    *ox = x0 + (x1 - x0) * u;
    *oy = y0 + (y1 - y0) * u;
}

/* A hand: a palm and four fingers, built along the forearm so it points where
 * the arm points. At 1080p this is twenty pixels across, and those twenty
 * pixels are most of the difference between a dancer and a mannequin. */
static void art_hand(Cv *c, double wx, double wy, double ex, double ey,
                     double t, double flip, const Rig *rig, const Kit *k)
{
    double dx = wx - ex, dy = wy - ey;
    double len = sqrt(dx * dx + dy * dy);
    double ux, uy, pxn, pyn;
    int    i;

    if (len < 0.001) {
        ux = 0.0;
        uy = 1.0;
    } else {
        ux = dx / len;
        uy = dy / len;
    }
    pxn = -uy * flip;
    pyn =  ux * flip;

    art_limb(c, wx - ux * t * 0.06, wy - uy * t * 0.06,
             wx + ux * t * 0.22, wy + uy * t * 0.22,
             t * 0.19, t * 0.175, k->skin_r, k->skin_g, k->skin_b, 255, rig);

    for (i = 0; i < 4; i++) {
        double off = ((double)i - 1.5) * t * 0.070;
        double ang = ((double)i - 1.5) * 0.085;
        double ca = fcosd(ang), sa = fsind(ang);
        double fx = ux * ca - uy * sa, fy = ux * sa + uy * ca;
        double sx = wx + ux * t * 0.19 + pxn * off;
        double sy = wy + uy * t * 0.19 + pyn * off;
        double fl = t * (0.33 - 0.024 * fabs((double)i - 1.5));

        art_limb(c, sx, sy, sx + fx * fl, sy + fy * fl,
                 t * 0.060, t * 0.042,
                 k->skin_r, k->skin_g, k->skin_b, 255, rig);
    }
    {
        double ang = 1.05 * flip;
        double ca = fcosd(ang), sa = fsind(ang);
        double fx = ux * ca - uy * sa, fy = ux * sa + uy * ca;
        double sx = wx + ux * t * 0.02 + pxn * t * 0.12;
        double sy = wy + uy * t * 0.02 + pyn * t * 0.12;

        art_limb(c, sx, sy, sx + fx * t * 0.23, sy + fy * t * 0.23,
                 t * 0.075, t * 0.055,
                 k->skin_r, k->skin_g, k->skin_b, 255, rig);
    }
}

/* A sneaker from the side: a sole that runs past the upper, a toe cap, an
 * ankle collar and three laces. The old foot was a flat wedge. */
static void art_shoe2(Cv *c, double ax, double ay, double t, double dir,
                      const Rig *rig, const Kit *k)
{
    double toe = ax + dir * t * 1.10;
    int    i;

    art_limb(c, ax - dir * t * 0.26, ay + t * 0.02, toe, ay - t * 0.03,
             t * 0.19, t * 0.15, 24, 24, 34, 255, rig);
    art_limb(c, ax - dir * t * 0.20, ay - t * 0.30, toe - dir * t * 0.10,
             ay - t * 0.19, t * 0.33, t * 0.24,
             k->shoe_r, k->shoe_g, k->shoe_b, 255, rig);
    cv_ell(c, toe - dir * t * 0.26, ay - t * 0.20, t * 0.24, t * 0.15,
           clampi(k->shoe_r - 26, 0, 255), clampi(k->shoe_g - 26, 0, 255),
           clampi(k->shoe_b - 22, 0, 255), 255);
    cv_ell_soft(c, toe - dir * t * 0.30, ay - t * 0.28, t * 0.20, t * 0.09,
                255, 255, 255, 60);
    art_limb(c, ax - dir * t * 0.08, ay - t * 0.62, ax + dir * t * 0.12,
             ay - t * 0.50, t * 0.22, t * 0.25,
             clampi(k->shoe_r - 34, 0, 255), clampi(k->shoe_g - 34, 0, 255),
             clampi(k->shoe_b - 30, 0, 255), 255, rig);
    for (i = 0; i < 3; i++) {
        double u = (double)i;

        cv_line(c, ax + dir * t * (0.02 + u * 0.10), ay - t * (0.40 - u * 0.02),
                ax + dir * t * (0.12 + u * 0.13), ay - t * (0.46 - u * 0.02),
                t * 0.050, 240, 244, 252, 200);
    }
    cv_ell_soft(c, ax - dir * t * 0.14, ay + t * 0.03, t * 0.19, t * 0.06,
                2, 2, 6, 130);
}

/* A head with a face on it: skull, cheekbone, ear, eyes with a lid line and
 * lashes, brow, nose with nostrils, lips, and hair with a part. `back` swaps
 * the face for the back of the head, which is what the DJ shows the room. */
/* A head with a face on it, drawn as a graphic rather than a doll.
 *
 * The skull is an egg with a jaw; the hair is a set of overlapping lit ellipses
 * rather than a polygon, because a polygon's straight edge across the forehead
 * is what read as a wig. The eyes are almond-shaped because a skin-toned lid is
 * stamped back over the top third of each one - a bare white circle is what
 * made the earlier face look startled. `back` draws the back of the head, which
 * is the side the DJ shows the room. */
static void art_head2(Cv *c, double hx, double hy, double hr, double turn,
                      double tail, const Rig *rig, double now, int a,
                      const Kit *k, int back)
{
    double fx = hx + turn * hr * 0.22;
    double ey = hy - hr * 0.02;
    double sep = hr * 0.32;
    double erx = hr * 0.140, ery = hr * 0.078;
    Rig    skin = art_mat(rig, 0.34);
    int    y, i;

    /* a warm key on skin: the cool one turned every arm grey */
    skin.kr = 246;
    skin.kg = 214;
    skin.kb = 190;

    for (y = cv_i(hy - hr * 1.06); y <= cv_i(hy + hr * 1.06); y++) {
        double ny = ((double)y + 0.5 - hy) / (hr * 1.06);
        double hw;
        int    x;

        if (ny <= -1.0 || ny >= 1.0)
            continue;
        hw = hr * sqrt(1.0 - ny * ny);
        if (ny > 0.20) {
            double q = (ny - 0.20) / 0.86;

            hw *= 1.0 - 0.46 * q * q;              /* the jaw comes in */
        }
        if (ny > -0.05 && ny < 0.35)
            hw *= 1.03;                            /* cheekbones */
        for (x = cv_i(fx - hw - 1.0); x <= cv_i(fx + hw + 1.0); x++) {
            double cov = hw + 0.6 - fabs((double)x + 0.5 - fx);

            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            art_shade(c, x, y, ((double)x + 0.5 - fx) / hr, cov,
                      k->skin_r, k->skin_g, k->skin_b, a, &skin);
        }
    }

    if (back) {
        cv_ell(c, fx, hy - hr * 0.02, hr * 1.02, hr * 1.02,
               k->hair_r, k->hair_g, k->hair_b, 250);
        cv_ell_soft(c, fx - hr * 0.34, hy - hr * 0.52, hr * 0.52, hr * 0.32,
                    206, 190, 220, 90);
        cv_ell_soft(c, fx + hr * 0.10, hy + hr * 0.42, hr * 0.34, hr * 0.24,
                    8, 6, 14, 90);
        for (i = 0; i < 2; i++)
            cv_ell(c, fx + (i ? hr * 0.96 : -hr * 0.96), hy + hr * 0.10,
                   hr * 0.12, hr * 0.18,
                   clampi(k->skin_r - 30, 0, 255), clampi(k->skin_g - 30, 0, 255),
                   clampi(k->skin_b - 24, 0, 255), 235);
        return;
    }

    /* eye sockets, then the eyes under lid shadows */
    for (i = 0; i < 2; i++) {
        double ex = fx + (i ? sep : -sep);
        double gz = turn * hr * 0.07;

        cv_ell_soft(c, ex, ey - hr * 0.10, erx * 1.5, ery * 1.4,
                    70, 44, 42, (int)(a * 0.28));
        cv_ell(c, ex, ey, erx * 1.02, ery * 1.08, 238, 236, 232, a);
        cv_ell(c, ex + gz, ey + ery * 0.06, erx * 0.62, ery * 0.86,
               104, 72, 54, a);
        cv_ell(c, ex + gz, ey + ery * 0.08, erx * 0.62, ery * 0.86,
               44, 30, 26, (int)(a * 0.45));
        cv_ell(c, ex + gz, ey + ery * 0.08, erx * 0.28, ery * 0.46,
               16, 12, 14, a);
        cv_ell(c, ex + gz - erx * 0.22, ey - ery * 0.16,
               erx * 0.15, ery * 0.22, 255, 255, 255, a);
        /* the lid: the skin comes back down over the top of the eye, which is
         * what turns a circle into an almond */
        cv_ell(c, ex, ey - ery * 1.48, erx * 1.16, ery * 1.16,
               k->skin_r, k->skin_g, k->skin_b, a);
        cv_ell_soft(c, ex, ey - ery * 1.52, erx * 1.10, ery * 0.70,
                    120, 74, 66, (int)(a * 0.26));
        /* lash line along the lid edge, flicked at the outer corner */
        cv_line(c, ex - erx * 0.98, ey - ery * 0.52,
                ex + erx * 0.20, ey - ery * 0.74, hr * 0.028,
                44, 30, 28, (int)(a * 0.58));
        cv_line(c, ex + erx * 0.20, ey - ery * 0.74,
                ex + erx * 1.04, ey - ery * 0.44, hr * 0.024,
                44, 30, 28, (int)(a * 0.50));
        cv_line(c, ex + erx * 1.00, ey - ery * 0.48,
                ex + erx * 1.32, ey - ery * 0.98, hr * 0.018,
                44, 30, 28, (int)(a * 0.42));
        cv_line(c, ex - erx * 0.86, ey + ery * 0.86,
                ex + erx * 0.80, ey + ery * 0.74, hr * 0.020,
                140, 88, 78, (int)(a * 0.32));
        /* brow: a soft shadow above the lid, arched */
        cv_line(c, ex - erx * 1.10, ey - hr * 0.30 - turn * hr * 0.03,
                ex - erx * 0.05, ey - hr * 0.36 - turn * hr * 0.04,
                hr * 0.045, 116, 74, 64, (int)(a * 0.24));
        cv_line(c, ex - erx * 0.05, ey - hr * 0.36 - turn * hr * 0.04,
                ex + erx * 1.10, ey - hr * 0.31 - turn * hr * 0.05,
                hr * 0.042, 116, 74, 64, (int)(a * 0.20));
    }

    /* the nose is a shadow and a light, not a structure */
    cv_line(c, fx + turn * hr * 0.09, ey + hr * 0.02,
            fx + turn * hr * 0.14, hy + hr * 0.20, hr * 0.070,
            244, 208, 182, (int)(a * 0.26));
    cv_ell_soft(c, fx + turn * hr * 0.12, hy + hr * 0.26, hr * 0.12, hr * 0.070,
                132, 80, 66, (int)(a * 0.38));
    cv_ell_soft(c, fx + turn * hr * 0.13, hy + hr * 0.22, hr * 0.07, hr * 0.04,
                255, 226, 202, (int)(a * 0.35));

    /* mouth: a shadow line, a lit lower lip, a highlight */
    cv_ell(c, fx + turn * hr * 0.09, hy + hr * 0.535, hr * 0.175, hr * 0.058,
           150, 84, 86, (int)(a * 0.78));
    cv_ell(c, fx + turn * hr * 0.09, hy + hr * 0.578, hr * 0.142, hr * 0.040,
           210, 138, 126, (int)(a * 0.80));
    {
        double mx = fx + turn * hr * 0.09;

        cv_line(c, mx - hr * 0.16, hy + hr * 0.552, mx - hr * 0.06,
                hy + hr * 0.532, hr * 0.020, 96, 48, 52, (int)(a * 0.70));
        cv_line(c, mx - hr * 0.06, hy + hr * 0.532, mx + hr * 0.07,
                hy + hr * 0.532, hr * 0.020, 96, 48, 52, (int)(a * 0.70));
        cv_line(c, mx + hr * 0.07, hy + hr * 0.532, mx + hr * 0.17,
                hy + hr * 0.554, hr * 0.020, 96, 48, 52, (int)(a * 0.70));
    }
    cv_ell_soft(c, fx + turn * hr * 0.07, hy + hr * 0.566, hr * 0.075, hr * 0.020,
                255, 228, 212, (int)(a * 0.35));

    cv_ell_soft(c, fx - hr * 0.42, hy + hr * 0.12, hr * 0.28, hr * 0.22,
                255, 224, 200, (int)(a * 0.15));
    cv_ell_soft(c, fx, hy + hr * 0.14, hr * 0.26, hr * 0.15,
                238, 154, 124, (int)(a * 0.12));
    cv_ell_soft(c, fx, hy + hr * 0.92, hr * 0.28, hr * 0.13,
                64, 34, 36, (int)(a * 0.32));
    cv_ell_soft(c, fx, hy + hr * 0.74, hr * 0.13, hr * 0.06,
                255, 226, 202, (int)(a * 0.20));

    /* the hair: a shell over the skull with a real hairline, walked row by row
     * from the skull's own silhouette so its edge is a curve all the way
     * round. It stops above the brows, and the sides frame the face. */
    {
        Rig hair = art_mat(rig, 0.60);

        hair.kr = 214;
        hair.kg = 202;
        hair.kb = 206;
        for (y = cv_i(hy - hr * 1.24); y <= cv_i(hy + hr * 0.58); y++) {
            double ny = ((double)y + 0.5 - (hy - hr * 0.06)) / (hr * 1.18);
            double hw, inner;
            int    x;

            if (ny <= -1.0 || ny >= 1.0)
                continue;
            hw = hr * 1.10 * sqrt(1.0 - ny * ny);
            if (y < hy - hr * 0.30)
                inner = 0.0;                       /* the crown is solid */
            else if (y < hy + hr * 0.12)
                inner = hr * (0.58 + 0.34 * ((double)y - (hy - hr * 0.30))
                              / (hr * 0.42));      /* the temples */
            else
                inner = hr * 0.90;                 /* the locks beside the jaw */
            for (x = cv_i(fx - hw - 1.0); x <= cv_i(fx + hw + 1.0); x++) {
                double dx = fabs((double)x + 0.5 - fx);
                double cov;

                if (dx > hw + 0.6)
                    continue;
                cov = hw + 0.6 - dx;
                if (cov > 1.0)
                    cov = 1.0;
                if (dx < inner - 0.6)
                    continue;
                if (dx < inner + 0.6 && dx - inner + 0.6 < cov)
                    cov = dx - inner + 0.6;
                if (cov <= 0.0)
                    continue;
                art_shade(c, x, y, ((double)x + 0.5 - fx) / (hr * 1.05), cov,
                          k->hair_r, k->hair_g, k->hair_b, a, &hair);
            }
        }
    }
    /* the shadow the fringe throws on the forehead, and the light on the crown */
    cv_ell_soft(c, fx, hy - hr * 0.34, hr * 0.72, hr * 0.085,
                40, 24, 24, (int)(a * 0.30));
    cv_ell_soft(c, fx - hr * 0.38, hy - hr * 0.96, hr * 0.48, hr * 0.16,
                clampi(k->hair_r + 80, 0, 255), clampi(k->hair_g + 60, 0, 255),
                clampi(k->hair_b + 66, 0, 255), (int)(a * 0.42));
    for (i = 0; i < 6; i++) {
        double u = -0.80 + 1.60 * (double)i / 5.0;
        double sw = fsind(now * 1.6 + (double)i * 0.9) * hr * 0.035;

        cv_taper(c, fx + u * hr * 0.80, hy - hr * 1.06,
                 fx + u * hr * 1.00 + sw, hy - hr * 0.52,
                 hr * 0.080, hr * 0.020,
                 clampi(k->hair_r + 58, 0, 255), clampi(k->hair_g + 44, 0, 255),
                 clampi(k->hair_b + 50, 0, 255), (int)(a * 0.30));
    }
    /* the ear on the turned-away side, under the hair */
    cv_ell(c, fx - hr * (0.94 + 0.02 * turn), hy + hr * 0.10,
           hr * 0.11, hr * 0.17,
           clampi(k->skin_r - 34, 0, 255), clampi(k->skin_g - 34, 0, 255),
           clampi(k->skin_b - 28, 0, 255), (int)(a * 0.85));
    cv_ell_soft(c, fx - hr * (0.94 + 0.02 * turn), hy + hr * 0.10,
                hr * 0.05, hr * 0.075, 62, 34, 34, (int)(a * 0.35));

    /* the ponytail: four segments, each lagging the one before it */
    if (tail > 0.01) {
        double px2 = fx + hr * 0.86, py2 = hy - hr * 0.70;
        double base = 0.92 + fsind(now * 3.0) * 0.30 * tail;
        int    seg;

        cv_ell(c, px2, py2, hr * 0.13, hr * 0.11, 224, 88, 158,
               (int)(a * 0.90));
        for (seg = 0; seg < 4; seg++) {
            double len = hr * (0.60 - 0.09 * (double)seg);
            double ang = base + fsind(now * 3.1 - 0.55 * (double)seg) * 0.32 * tail;
            double nx2 = px2 + fcosd(ang) * len;
            double ny2 = py2 + fsind(ang) * len + len * 0.30;
            double wgt = hr * (0.22 - 0.035 * (double)seg);

            cv_taper(c, px2, py2, nx2, ny2, wgt, wgt * 0.82,
                     k->hair_r, k->hair_g, k->hair_b, (int)(a * 0.97));
            cv_line(c, px2 - wgt * 0.28, py2, nx2 - wgt * 0.28, ny2,
                    hr * 0.050, clampi(k->hair_r + 74, 0, 255),
                    clampi(k->hair_g + 58, 0, 255), clampi(k->hair_b + 66, 0, 255),
                    (int)(a * 0.46));
            px2 = nx2;
            py2 = ny2;
        }
    }
}

/* The performer, second pass.
 *
 * Same skeleton, but the body is built from overlapping volumes rather than one
 * capsule per bone: a quadriceps riding on the thigh, a calf on the shin, a
 * bicep on the arm, a knee and an elbow ball at each joint, hands with fingers,
 * sneakers with soles. Cloth is matte, skin is soft, shoes are glossy, and the
 * torso is three stacked columns - hips, waist, chest - because a dancer bends
 * and a single column cannot. */
static void art_dancer2(Cv *c, const Pose *p, const Rig *rig, double lv,
                        int ghost, double turn, double tail, double now,
                        const Kit *k)
{
    double t = p->th;
    double shy = p->cy - t * 0.95;
    double hipx, ax0, ay0, ax1, ay1;
    int    near = p->ay[0] >= p->ay[1] ? 0 : 1;
    int    far = 1 - near;
    Rig    skin = art_mat(rig, 0.36);
    Rig    cloth = art_mat(rig, 0.26);
    int    i;

    skin.kr = 246;
    skin.kg = 214;
    skin.kb = 190;

    if (ghost) {
        int gr = ghost == 2 ? 14 : 26, gg = ghost == 2 ? 16 : 28;
        int gb = ghost == 2 ? 30 : 48;
        int ga = ghost == 2 ? 80 : 46;

        for (i = 0; i < 2; i++) {
            cv_taper(c, p->px + (i ? 1.0 : -1.0) * p->hw * 0.52, p->py,
                     p->kx[i], p->ky[i], t * 0.86, t * 0.58, gr, gg, gb, ga);
            cv_taper(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
                     t * 0.58, t * 0.28, gr, gg, gb, ga);
            cv_taper(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.86, shy,
                     p->ex[i], p->ey[i], t * 0.44, t * 0.30, gr, gg, gb, ga);
            cv_taper(c, p->ex[i], p->ey[i], p->wx[i], p->wy[i],
                     t * 0.32, t * 0.22, gr, gg, gb, ga);
        }
        cv_taper(c, p->px - p->hw * 0.95, p->py, p->cx + p->sw * 0.92, shy,
                 p->sw * 0.94, p->sw * 0.86, gr, gg, gb, ga);
        cv_ell(c, p->hx, p->hy, p->hr, p->hr * 1.04, gr, gg, gb, ga);
        return;
    }

    /* a contact shadow under each foot: without it a dancer floats, and no
     * amount of detail on the body fixes a missing shadow */
    for (i = 0; i < 2; i++)
        cv_ell_soft(c, p->ax[i], p->ay[i] + t * 0.07, t * 0.66, t * 0.13,
                    3, 3, 9, 150);
    cv_ell_soft(c, p->cx, p->ay[near] + t * 0.05, t * 1.05, t * 0.10,
                3, 3, 9, 60);

    /* ---- the far side, laid down first so the body covers it ---- */
    i = far;
    hipx = p->px + (i ? 1.0 : -1.0) * p->hw * 0.50;
    art_limb(c, hipx, p->py - t * 0.14, p->kx[i], p->ky[i],
             t * 0.88, t * 0.58, k->leg_r, k->leg_g, k->leg_b, 255, &cloth);
    lerp2(hipx, p->py - t * 0.14, p->kx[i], p->ky[i], 0.20, &ax0, &ay0);
    lerp2(hipx, p->py - t * 0.14, p->kx[i], p->ky[i], 0.74, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.74, t * 0.58,
             clampi(k->leg_r + 12, 0, 255), clampi(k->leg_g + 10, 0, 255),
             clampi(k->leg_b + 16, 0, 255), 255, &cloth);
    cv_ball(c, p->kx[i], p->ky[i], t * 0.42, k->leg_r, k->leg_g, k->leg_b,
            clampi(k->leg_r + 16, 0, 255), clampi(k->leg_g + 14, 0, 255),
            clampi(k->leg_b + 20, 0, 255));
    art_limb(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
             t * 0.60, t * 0.26, k->leg_r, k->leg_g, k->leg_b, 255, &cloth);
    lerp2(p->kx[i], p->ky[i], p->ax[i], p->ay[i], 0.08, &ax0, &ay0);
    lerp2(p->kx[i], p->ky[i], p->ax[i], p->ay[i], 0.44, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.52, t * 0.34,
             clampi(k->leg_r + 14, 0, 255), clampi(k->leg_g + 12, 0, 255),
             clampi(k->leg_b + 18, 0, 255), 255, &cloth);
    art_shoe2(c, p->ax[i], p->ay[i], t, i ? 1.0 : -1.0, rig, k);

    art_limb(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
             p->ex[i], p->ey[i], t * 0.52, t * 0.37,
             k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.30, &ax0, &ay0);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.72, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.40, t * 0.32,
             clampi(k->skin_r + 10, 0, 255), clampi(k->skin_g + 8, 0, 255),
             clampi(k->skin_b + 8, 0, 255), 255, &skin);
    cv_ball(c, p->ex[i], p->ey[i], t * 0.27, k->skin_r, k->skin_g, k->skin_b,
            clampi(k->skin_r + 10, 0, 255), clampi(k->skin_g + 12, 0, 255),
            clampi(k->skin_b + 14, 0, 255));
    art_limb(c, p->ex[i], p->ey[i], p->wx[i], p->wy[i],
             t * 0.38, t * 0.24, k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    art_hand(c, p->wx[i], p->wy[i], p->ex[i], p->ey[i], t,
             i ? 1.0 : -1.0, &skin, k);
    /* a band of light at the wrist: it reads at any distance and it is what
     * makes the arms look like they belong to somebody under lights */
    {
        double bx_, by_;

        lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.88, &bx_, &by_);
        cv_ball(c, bx_, by_, t * 0.150, 250, 252, 255, 255, 255, 255);
        cv_soft(c, bx_, by_, t * 0.42, 210, 240, 255, 60);
    }

    /* ---- hips, waist and chest: three columns, not one ---- */
    art_col_shade(c, p->py - t * 0.48, p->py + t * 0.66,
                  p->px, p->px, p->hw * 0.92, p->hw * 1.02, p->hw * 1.10,
                  k->leg_r, k->leg_g, k->leg_b, 255, &cloth);
    /* the trapezius goes down before the clothes, so the top covers it */
    for (i = 0; i < 2; i++) {
        cv_taper(c, p->nx, p->ny - t * 0.04,
                 p->cx + (i ? 1.0 : -1.0) * p->sw * 0.58, shy + t * 0.02,
                 t * 0.28, t * 0.20, k->skin_r, k->skin_g, k->skin_b, 255);
    }
    /* The midriff: ribcage, waist, hip. It used to be one width from the hem
     * of the top to the waistband, which is a rectangle of skin however well
     * it is shaded. Narrowing it at the waist and shadowing both sides is what
     * turns that rectangle back into a body. */
    art_col_shade(c, p->cy + t * 1.22, p->py - t * 0.42,
                  p->cx, p->px, p->sw * 0.78, p->sw * 0.52, p->hw * 0.90,
                  k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    {
        int s;

        for (s = 0; s < 2; s++) {
            double sgn = s ? 1.0 : -1.0;

            cv_taper(c, p->cx + sgn * p->sw * 0.74, p->cy + t * 1.26,
                     p->cx + sgn * p->sw * 0.46, p->py - t * 0.52,
                     t * 0.10, t * 0.06, 30, 16, 26, 105);
            cv_taper(c, p->cx + sgn * p->sw * 0.50, p->cy + t * 1.30,
                     p->cx + sgn * p->sw * 0.32, p->py - t * 0.60,
                     t * 0.055, t * 0.035, 255, 224, 206, 46);
        }
    }
    /* The top stops above the hip. It used to hang to the top of the thigh and
     * swing with the torso, which read as a loose panel opening behind the
     * dancers as they moved - the owner's "flap in the back of their pants"
     * (2026-11-27). A fitted crop top with a bare midriff below it cannot open,
     * and it is what the leggings were always drawn for. */
    art_col_shade(c, shy - t * 0.16, p->cy + t * 0.86,
                  p->cx, p->cx, p->sw * 1.02, p->sw * 1.00, p->sw * 0.96,
                  k->top_r, k->top_g, k->top_b, 255, &cloth);
    /* the top's hem and the leggings' waistband: the two lines that make them
     * clothes instead of paint */
    cv_line(c, p->cx - p->sw * 0.92, p->cy + t * 0.86,
            p->cx + p->sw * 0.92, p->cy + t * 0.86, t * 0.13,
            24, 22, 40, 235);
    cv_line(c, p->px - p->hw * 0.94, p->py - t * 0.44,
            p->px + p->hw * 0.94, p->py - t * 0.44, t * 0.20,
            24, 22, 40, 235);
    /* neckline: a scoop of skin at the collarbone */
    cv_ell(c, p->cx, shy - t * 0.14, p->sw * 0.26, t * 0.32,
           k->skin_r, k->skin_g, k->skin_b, 255);
    cv_ell_soft(c, p->cx, shy + t * 0.14, p->sw * 0.24, t * 0.10,
                60, 34, 40, 90);

    /* straps over the shoulders: they end where the shoulder cap begins */

    /* collarbones, and the soft shadow under the chest line */
    for (i = 0; i < 2; i++) {
        cv_line(c, p->cx + (i ? 1.0 : -1.0) * t * 0.14, shy + t * 0.10,
                p->cx + (i ? 1.0 : -1.0) * p->sw * 0.52, shy + t * 0.24,
                t * 0.075, 250, 214, 194, 120);
    }
    cv_ell_soft(c, p->cx, p->cy + t * 0.76, p->sw * 0.70, t * 0.22,
                26, 22, 44, 80);
    /* a navel, because a bare midriff without one is a wardrobe dummy */
    cv_ell(c, p->px, p->py - t * 0.90, t * 0.055, t * 0.075, 96, 56, 52, 150);

    /* ---- the near side, in front of the body ---- */
    i = near;
    hipx = p->px + (i ? 1.0 : -1.0) * p->hw * 0.50;
    art_limb(c, hipx, p->py - t * 0.14, p->kx[i], p->ky[i],
             t * 0.90, t * 0.60, k->leg_r, k->leg_g, k->leg_b, 255, &cloth);
    lerp2(hipx, p->py - t * 0.14, p->kx[i], p->ky[i], 0.20, &ax0, &ay0);
    lerp2(hipx, p->py - t * 0.14, p->kx[i], p->ky[i], 0.74, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.76, t * 0.60,
             clampi(k->leg_r + 16, 0, 255), clampi(k->leg_g + 14, 0, 255),
             clampi(k->leg_b + 20, 0, 255), 255, &cloth);
    cv_ball(c, p->kx[i], p->ky[i], t * 0.36, k->leg_r, k->leg_g, k->leg_b,
            clampi(k->leg_r + 18, 0, 255), clampi(k->leg_g + 16, 0, 255),
            clampi(k->leg_b + 22, 0, 255));
    art_limb(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
             t * 0.62, t * 0.27, k->leg_r, k->leg_g, k->leg_b, 255, &cloth);
    lerp2(p->kx[i], p->ky[i], p->ax[i], p->ay[i], 0.08, &ax0, &ay0);
    lerp2(p->kx[i], p->ky[i], p->ax[i], p->ay[i], 0.44, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.54, t * 0.36,
             clampi(k->leg_r + 18, 0, 255), clampi(k->leg_g + 16, 0, 255),
             clampi(k->leg_b + 22, 0, 255), 255, &cloth);
    /* the outseam and its highlight, the cheapest way to make a leg read */
    cv_line(c, hipx + (hipx > p->px ? t * 0.80 : -t * 0.80), p->py + t * 0.10,
            p->kx[i] + (p->kx[i] > p->px ? t * 0.50 : -t * 0.50),
            p->ky[i] - t * 0.10, t * 0.07, 168, 92, 150, 60);
    art_shoe2(c, p->ax[i], p->ay[i], t, i ? 1.0 : -1.0, rig, k);

    /* ---- neck, trapezius, head ---- */
    /* a rim from the light behind her, down the near edge: the cheapest way
     * to lift a body off the wall behind it */
    cv_taper(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 1.06, shy + t * 0.12,
             p->px + (i ? 1.0 : -1.0) * p->hw * 1.10, p->py - t * 0.30,
             t * 0.09, t * 0.12, 255, 220, 236, 46);
    art_limb(c, p->nx, shy + t * 0.10, p->hx, p->hy + p->hr * 0.62,
             t * 0.30, t * 0.34, k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    cv_ell_soft(c, p->hx, p->hy + p->hr * 1.02, p->hr * 0.62, p->hr * 0.26,
                40, 22, 30, 120);
    art_head2(c, p->hx, p->hy, p->hr, turn, tail, rig, now, 255, k, 0);

    i = near;
    art_limb(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
             p->ex[i], p->ey[i], t * 0.54, t * 0.38,
             k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.02, &ax0, &ay0);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.34, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.50, t * 0.38,
             k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    cv_ball(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.86, shy + t * 0.04,
            t * 0.42, k->skin_r, k->skin_g, k->skin_b,
            clampi(k->skin_r + 26, 0, 255), clampi(k->skin_g + 34, 0, 255),
            clampi(k->skin_b + 42, 0, 255));
    art_limb(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.66, shy + t * 0.04,
             p->cx + (i ? 1.0 : -1.0) * p->sw * 1.00, shy + t * 0.24,
             t * 0.30, t * 0.24, k->top_r, k->top_g, k->top_b, 255, &cloth);
    cv_line(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.84, shy + t * 0.02,
            p->cx + (i ? 1.0 : -1.0) * p->sw * 1.02, shy + t * 0.22,
            t * 0.070, clampi(k->top_r - 74, 0, 255),
            clampi(k->top_g - 66, 0, 255), clampi(k->top_b - 58, 0, 255), 195);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.30, &ax0, &ay0);
    lerp2(p->cx + (i ? 1.0 : -1.0) * p->sw * 0.88, shy + t * 0.02,
          p->ex[i], p->ey[i], 0.72, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.42, t * 0.34,
             clampi(k->skin_r + 12, 0, 255), clampi(k->skin_g + 10, 0, 255),
             clampi(k->skin_b + 10, 0, 255), 255, &skin);
    cv_ball(c, p->ex[i], p->ey[i], t * 0.28, k->skin_r, k->skin_g, k->skin_b,
            clampi(k->skin_r + 12, 0, 255), clampi(k->skin_g + 14, 0, 255),
            clampi(k->skin_b + 16, 0, 255));
    art_limb(c, p->ex[i], p->ey[i], p->wx[i], p->wy[i],
             t * 0.39, t * 0.25, k->skin_r, k->skin_g, k->skin_b, 255, &skin);
    /* a wristband, which is what tells the eye this is a limb and not a tube */
    lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.74, &ax0, &ay0);
    lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.86, &ax1, &ay1);
    art_limb(c, ax0, ay0, ax1, ay1, t * 0.27, t * 0.25, 236, 92, 150, 255, rig);
    art_hand(c, p->wx[i], p->wy[i], p->ex[i], p->ey[i], t,
             i ? 1.0 : -1.0, &skin, k);
    /* a band of light at the wrist: it reads at any distance and it is what
     * makes the arms look like they belong to somebody under lights */
    {
        double bx_, by_;

        lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.88, &bx_, &by_);
        cv_ball(c, bx_, by_, t * 0.150, 250, 252, 255, 255, 255, 255);
        cv_soft(c, bx_, by_, t * 0.42, 210, 240, 255, 60);
    }

    /* sweat: one soft highlight along the near shoulder and the near thigh */
    cv_ell_soft(c, p->cx + p->sw * 0.34, shy + t * 0.12, t * 0.86, t * 0.26,
                255, 246, 250, (int)(28 + 32 * lv));
    cv_ell_soft(c, p->kx[near] - t * 0.10, p->ky[near] - t * 0.90,
                t * 0.34, t * 0.62, 255, 244, 250, (int)(14 + 18 * lv));
}

/* A reflection in a polished floor: the same skeleton, turned over, squashed
 * by the angle the boards are seen at. */
static void pose_mirror(Pose *d, const Pose *s, double ground, double squash)
{
    int i;

    *d = *s;
    d->py = ground + (ground - s->py) * squash;
    d->cy = ground + (ground - s->cy) * squash;
    d->ny = ground + (ground - s->ny) * squash;
    d->hy = ground + (ground - s->hy) * squash;
    for (i = 0; i < 2; i++) {
        d->ey[i] = ground + (ground - s->ey[i]) * squash;
        d->wy[i] = ground + (ground - s->wy[i]) * squash;
        d->ky[i] = ground + (ground - s->ky[i]) * squash;
        d->ay[i] = ground + (ground - s->ay[i]) * squash;
    }
}

/* What the performer stands in: a broad cast shadow thrown to the right by the
 * key, two tight contact pools, and the wall's colour bleeding across the
 * boards. Without this a figure floats, however well it is shaded. */
static void art_figure_shadow(Cv *c, const Pose *p, double ground, double lv)
{
    double t = p->th;

    cv_ell_soft(c, p->px + t * 2.4, ground - t * 0.34, t * 6.8, t * 1.15,
                2, 2, 6, 165);
    cv_ell_soft(c, p->px + t * 1.1, ground - t * 0.20, t * 3.6, t * 0.70,
                2, 2, 6, 110);
    cv_ell_soft(c, p->ax[0] + t * 0.6, ground - t * 0.12, t * 1.8, t * 0.48,
                2, 2, 6, 150);
    cv_ell_soft(c, p->ax[1] + t * 0.6, ground - t * 0.12, t * 1.8, t * 0.48,
                2, 2, 6, 150);
    cv_ell_soft(c, p->px, ground - t * 0.10, t * 5.4, t * 0.90,
                46, 66, 128, (int)(16 + 24 * lv));
}

/* ---------------------------------------------------------------- the stage - */

/* A beam from the rig down to the floor: three nested cones, bright at the core,
 * with the colour taken from the band that is driving it. The fourth, widest
 * cone only appears when the music is really up, because that is when a real
 * lamp's haze reads all the way out. */
static void dance_beam(Cv *c, double sx, double ey, double tx, double spread,
                       double lit, int cool)
{
    int    k, n = lit > 0.42 ? 4 : 3;
    int    r, g, b;

    art_col(0.16 + 0.84 * lit, &r, &g, &b);
    if (cool) {
        r = (r + 110) / 2;
        g = (g + 190) / 2;
        b = (b + 230) / 2;
    }
    for (k = n - 1; k >= 0; k--) {
        double sp = spread * (0.34 + 0.28 * (double)k);
        int    al = (int)(7.0 + 12.0 * lit) + (n - 1 - k) * 3;

        cv_poly(c, (double[]){ sx - 4.0, sx + 4.0, tx + sp, tx - sp },
                   (double[]){ 0.0, 0.0, ey, ey }, 4, r, g, b, al);
    }
    cv_soft(c, tx, ey, spread * 1.7, r, g, b, (int)(14 + 26 * lit));
    cv_ell_soft(c, tx, ey - 2.0, spread * 1.5, spread * 0.34, 255, 250, 240,
                (int)(10 + 22 * lit));
}

/* The room the performer stands in.
 *
 * A curved LED wall that answers the music band by band, a truss of lamps whose
 * beams rake the floor, a polished stage with the beams pooled on it, and dark
 * masking legs in the foreground that frame the shot. The legs are the cheapest
 * thing here and they do the most: they put something in front of the stage, so
 * the stage reads as being behind it. */
/* ------------------------------------------------------- the robot's room -- */

/* Not a stage. A plant room with the shutters down: steel slats across the
 * back, a gantry over the top, hazard paint where the concrete meets it, one
 * working lamp, and a cold no other look in the set has. The machine has to
 * stand somewhere that is not the club, or the club is all the set ever is. */
static void dance_lab(Cv *c, const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    double top = h * 0.042, bot = h * 0.560;
    int    i, j;

    bg_grad(c, 0, c->h, 15, 20, 21, 4, 5, 7);

    /* the shutter wall: twenty slats, each one lit by the band under it */
    for (j = 0; j < 20; j++) {
        double y0 = top + (bot - top) * (double)j / 20.0;
        double y1 = top + (bot - top) * (double)(j + 1) / 20.0;
        double lit = band_at(m, (double)j / 19.0);
        int    rr = (int)(17 + 44 * lit), gg = (int)(27 + 56 * lit);
        int    bb = (int)(27 + 42 * lit);

        for (i = cv_i(y0) + 2; i <= cv_i(y1) - 2; i++)
            cv_line(c, 0.0, (double)i, w, (double)i, 1.0, rr, gg, bb, 255);
        cv_line(c, 0.0, y0, w, y0, 1.7, 5, 8, 9, 230);
        cv_line(c, 0.0, y0 + 2.2, w, y0 + 2.2, 1.0, 132, 150, 142, 26);
    }
    /* the seams between the bays, and the rust bleeding out of them */
    for (i = 0; i <= 6; i++) {
        double x = w * (double)i / 6.0;

        cv_line(c, x, top, x, bot, 2.4, 6, 9, 10, 220);
        cv_line(c, x + 2.4, top, x + 2.4, bot, 1.0, 104, 120, 112, 30);
        cv_ell_soft(c, x, bot - h * 0.010, w * 0.010, h * 0.030,
                    96, 70, 46, 26);
    }
    /* the gantry: a beam, a handrail and the uprights that hold it */
    cv_rect(c, 0, cv_i(h * 0.024), c->w, (int)(h * 0.015), 15, 19, 20, 255);
    cv_line(c, 0.0, h * 0.040, w, h * 0.040, 1.6, 76, 88, 86, 180);
    for (i = 0; i < 11; i++) {
        double x = w * (0.028 + 0.094 * (double)i);

        cv_line(c, x, h * 0.008, x, h * 0.040, 1.3, 62, 74, 72, 150);
    }
    /* one working lamp in the middle of the gantry, breathing with the level */
    {
        double sx = w * 0.5;
        int    k;

        for (k = 1; k >= 0; k--) {
            double sp = w * (0.016 + 0.030 * (double)k);

            cv_poly(c, (double[]){ sx - 9.0, sx + 9.0, sx + sp, sx - sp },
                       (double[]){ h * 0.046, h * 0.046,
                                   h * 0.900, h * 0.900 }, 4,
                    238, 240, 220, 6 + 3 * k + (int)(5 * lv));
        }
        cv_rect(c, cv_i(sx - 22.0), cv_i(h * 0.034), 44, (int)(h * 0.014),
                20, 24, 24, 255);
        cv_ell(c, sx, h * 0.048, 13.0, 5.0, 30, 34, 34, 240);
        cv_soft(c, sx, h * 0.050, 30.0, 255, 250, 222, (int)(64 + 70 * lv));
    }
    /* a pipe run down the left, with its collars and its outline */
    cv_line(c, w * 0.045, h * 0.10, w * 0.045, h * 0.70, 7.0, 44, 52, 52, 255);
    cv_line(c, w * 0.045 - 2.0, h * 0.10, w * 0.045 - 2.0, h * 0.70, 2.0,
            120, 132, 126, 60);
    for (i = 0; i < 5; i++)
        cv_ball(c, w * 0.045, h * (0.16 + 0.14 * (double)i), 6.0,
                60, 68, 68, 150, 160, 156);

    /* the floor: steel plate with a workshop grid */
    bg_grad(c, cv_i(bot), c->h, 19, 24, 26, 4, 5, 7);
    for (i = -8; i <= 8; i++)
        cv_line(c, w * 0.5 + (double)i * w * 0.055, bot,
                w * 0.5 + (double)i * w * 0.36, h, 1.1, 56, 66, 68, 46);
    for (i = 1; i <= 8; i++) {
        double u = (double)i / 8.0;
        double yy = bot + (h - bot) * u * u;

        cv_line(c, 0.0, yy, w, yy, 1.0, 52, 62, 64, (int)(12 + 26 * u));
    }
    cv_ell_soft(c, w * 0.5, h * 0.905, w * 0.28, h * 0.048, 214, 222, 190,
                (int)(20 + 34 * lv));
    /* the hazard paint on the lip, half worn away */
    for (i = -2; i < 44; i++) {
        double x = (double)i * w * 0.031;

        cv_line(c, x, h * 0.872, x + w * 0.020, h * 0.899, 5.0, 188, 148, 40,
                (int)(70 + 40 * fsind((double)i * 1.7)));
    }
    cv_line(c, 0.0, h * 0.884, w, h * 0.884, 2.0, 150, 158, 138, 90);

    /* the air is not clean: a low mist across the floor and grit in it */
    for (i = 0; i < 5; i++)
        cv_soft(c, w * (0.14 + 0.18 * (double)i),
                h * (0.80 + 0.035 * (double)(i % 3)),
                w * 0.15, 120, 138, 132, 14);
    art_sparks(c, m, 0.0, w, h * 0.10, h * 0.86, 22, 220, 232, 210);
}

/* ------------------------------------------------------------ the theater -- */

/* A proscenium house, which is a different idea of a stage from the club: warm
 * instead of cold, cloth instead of panels, footlights instead of a truss. The
 * drapes are drawn as folds - a lit edge, a body, a shadow - because a flat red
 * rectangle down the side of the frame is a curtain in nobody's memory. */
static void dance_theater(Cv *c, const UiModel *m)
{
    double t = m->elapsed_sec, w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    int    x, i;

    for (x = 0; x < c->w; x++) {
        double u = (double)x / (w > 1.0 ? w - 1.0 : 1.0);
        double e = u < 0.5 ? u : 1.0 - u;
        double fold = 0.42 + 0.58 * (0.5 + 0.5 * fsind((double)x * 0.085));
        int    y;

        for (y = 0; y < c->h; y++) {
            double vy = (double)y / (h > 1.0 ? h - 1.0 : 1.0);
            int    r, g, b;

            if (e < 0.215) {
                double sh = fold * (0.94 - 0.30 * vy);

                r = (int)(164 * sh) + 8;
                g = (int)(42 * sh) + 3;
                b = (int)(56 * sh) + 6;
            } else {
                double d = 1.0 - fabs(u - 0.5) * 1.9;

                if (d < 0.0) d = 0.0;
                d = d * d;
                r = (int)(26 + 58 * d + 14 * (1.0 - vy));
                g = (int)(14 + 26 * d + 6 * (1.0 - vy));
                b = (int)(24 + 30 * d + 10 * (1.0 - vy));
            }
            cv_put(c, x, y, r, g, b);
        }
    }
    /* the swag across the top: three scallops with a gold edge */
    for (i = 0; i < 3; i++) {
        double cx = w * (0.22 + 0.28 * (double)i);

        cv_ell(c, cx, h * 0.012, w * 0.135, h * 0.055, 118, 30, 44, 255);
        cv_ell_soft(c, cx, h * 0.052, w * 0.135, h * 0.014, 208, 150, 70, 90);
    }
    cv_line(c, 0.0, h * 0.058, w, h * 0.058, 2.0, 196, 156, 84, 150);
    cv_soft(c, w * 0.5, h * 0.44, w * 0.30, 176, 128, 82,
            (int)(26 + 26 * lv));

    /* the boards: dark polished wood, warmer toward the footlights */
    bg_grad(c, cv_i(h * 0.560), c->h, 41, 24, 26, 9, 6, 9);
    for (i = -7; i <= 7; i++)
        cv_line(c, w * 0.5 + (double)i * w * 0.058, h * 0.560,
                w * 0.5 + (double)i * w * 0.35, h, 1.2, 96, 62, 58, 46);
    for (i = 1; i <= 8; i++) {
        double u = (double)i / 8.0;
        double yy = h * 0.560 + h * 0.44 * u * u;

        cv_line(c, 0.0, yy, w, yy, 1.0, 84, 54, 52, (int)(14 + 26 * u));
    }
    /* the footlights: a row of lamps on the lip, each with its flare and its
     * reflection running toward the camera */
    for (i = 0; i < 9; i++) {
        double sx = w * (0.06 + 0.11 * (double)i);
        double fl = 0.72 + 0.28 * fsind(t * 3.1 + (double)i * 1.3);

        cv_soft(c, sx, h * 0.902, w * 0.032, 255, 216, 150, (int)(34 * fl));
        cv_ball(c, sx, h * 0.900, w * 0.0075, 255, 238, 190, 255, 255, 255);
        cv_ell_soft(c, sx, h * 0.955, w * 0.012, h * 0.045, 255, 208, 140,
                    (int)(14 * fl));
    }
    cv_line(c, 0.0, h * 0.884, w, h * 0.884, 2.4, 214, 172, 108, 120);

    /* dust in the beams, which is what a theater has instead of fog */
    art_sparks(c, m, 0.0, w, h * 0.08, h * 0.88, 30, 255, 226, 190);
}

static void dance_stage(Cv *c, const UiModel *m, int style)
{
    double t = m->elapsed_sec;
    double w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    double top = h * 0.042, bot = h * 0.548;
    int    i, x;

    /* each dance is danced somewhere different: the club, the plant room, the
     * theater. One room shared by all three is what made them read as one look
     * with three captions. */
    if (style == VIS_STYLE_DANCE2) {
        dance_lab(c, m);
        return;
    }
    if (style == VIS_STYLE_DANCE3) {
        dance_theater(c, m);
        return;
    }

    bg_grad(c, 0, c->h, 10, 11, 21, 4, 4, 10);

    /* ---- the wall ---- */
    for (x = 0; x < c->w; x++) {
        double u = (double)x / (w > 1.0 ? w - 1.0 : 1.0);
        double e = fabs(u - 0.5) * 2.0;
        double bow = e * e * h * 0.050;          /* the wall bends away */
        double lit = band_at(m, u);
        double fade = 1.0 - 0.50 * e * e;
        int    y0 = cv_i(top + bow), y1 = cv_i(bot + bow * 0.40);
        int    y;

        for (y = y0; y < y1; y++) {
            double d = (double)(y - y0) / (double)(y1 - y0 + 1);
            double g1 = 1.0 - 0.56 * d;
            int    scan = ((y & 3) == 0) ? 9 : 0;

            cv_put(c, x, y,
                   (int)((9 + 92 * lit * lit) * fade * g1) + scan,
                   (int)((15 + 136 * lit) * fade * g1) + scan,
                   (int)((35 + 174 * lit) * fade * g1) + scan);
        }
    }
    /* the panel grid: 18 columns, 8 rows */
    for (i = 0; i <= 18; i++) {
        x = (int)((double)i * w / 18.0);

        cv_line(c, (double)x, top, (double)x, bot + h * 0.028, 1.6, 3, 4, 9, 210);
    }
    for (i = 1; i < 8; i++) {
        double yy = top + (bot - top) * (double)i / 8.0;

        cv_line(c, 0.0, yy, w, yy, 1.6, 3, 4, 9, 195);
    }
    /* the hot core of each panel that is shouting, plus the wash off the wall */
    for (i = 0; i < 18; i++) {
        double lit = band_at(m, ((double)i + 0.5) / 18.0);

        if (lit > 0.28)
            cv_soft(c, ((double)i + 0.5) * w / 18.0, top + (bot - top) * 0.20,
                    h * 0.048, 194, 228, 255, (int)(20 + 68 * lit));
    }
    cv_soft(c, w * 0.5, h * 0.14, w * 0.56, 40, 74, 156, (int)(12 + 24 * lv));

    /* ---- upstage truss and its lamps ---- */
    bg_rect(c, 0, cv_i(h * 0.034), c->w, (int)(h * 0.012), 13, 14, 22);
    cv_line(c, 0.0, h * 0.0435, w, h * 0.0435, 1.6, 70, 74, 96, 190);
    for (i = 0; i < 9; i++) {
        double sx = w * (0.055 + 0.111 * (double)i);
        double swing = fsind(t * 0.52 + (double)i * 1.13) * w * 0.055;
        double tx = sx + swing;
        double ey = h * (0.665 + 0.085 * fabs(fsind(t * 0.83 + (double)i * 0.71)));
        double lit = band_at(m, (double)i / 8.0);
        double flick = 0.86 + 0.14 * fsind(t * 9.0 + (double)i);

        dance_beam(c, sx, ey, tx, w * (0.050 + 0.016 * (double)(i % 3)),
                   lit * flick, 1);
        /* the can: a body, a lens and a flare at the mouth */
        bg_rect(c, cv_i(sx - 9.0), cv_i(h * 0.030), 18, (int)(h * 0.016), 16, 17, 24);
        cv_ell(c, sx, h * 0.045, 7.5, 4.5, 26, 28, 38, 230);
        cv_soft(c, sx, h * 0.047, 16.0, 200, 235, 255,
                (int)(40 + 90 * lit * flick));
    }

    /* ---- the floor ---- */
    bg_grad(c, cv_i(top + h * 0.50), c->h, 20, 24, 40, 5, 5, 12);
    /* boards running to a vanishing point below the frame, and the joins
     * closing up as they recede */
    for (i = -7; i <= 7; i++) {
        cv_line(c, w * 0.5 + (double)i * w * 0.052, h * 0.560,
                w * 0.5 + (double)i * w * 0.34, h * 1.0, 1.1, 62, 96, 160, 40);
    }
    for (i = 1; i <= 7; i++) {
        double u = (double)i / 7.0;
        double yy = h * 0.560 + h * 0.44 * u * u;

        cv_line(c, 0.0, yy, w, yy, 1.0, 56, 88, 150, (int)(14 + 22 * u));
    }
    /* the beams pool on the boards, stretched by the shallow angle */
    for (i = 0; i < 9; i++) {
        double sx = w * (0.055 + 0.111 * (double)i);
        double swing = fsind(t * 0.52 + (double)i * 1.13) * w * 0.055;
        double ey = h * (0.665 + 0.085 * fabs(fsind(t * 0.83 + (double)i * 0.71)));
        double lit = band_at(m, (double)i / 8.0);
        int    r, g, b;

        art_col(0.16 + 0.84 * lit, &r, &g, &b);
        cv_ell_soft(c, sx + swing, ey, w * 0.085, h * 0.016, r, g, b,
                    (int)(12 + 26 * lit));
    }
    /* one wet smear of each beam running toward the camera, the way a polished
     * stage carries a light source */
    for (i = 0; i < 9; i += 2) {
        double sx = w * (0.055 + 0.111 * (double)i);
        double swing = fsind(t * 0.52 + (double)i * 1.13) * w * 0.055;
        double lit = band_at(m, (double)i / 8.0);
        int    r, g, b;

        art_col(0.16 + 0.84 * lit, &r, &g, &b);
        cv_ell_soft(c, sx + swing * 1.4, h * 0.945, w * 0.028, h * 0.075,
                    r, g, b, (int)(10 + 22 * lit));
    }
    /* the downstage edge, lit from below: the line that says "stage" */
    cv_line(c, 0.0, h * 0.884, w, h * 0.884, 3.0, 150, 196, 246,
            (int)(70 + 70 * lv));
    cv_ell_soft(c, w * 0.5, h * 0.884, w * 0.62, h * 0.030,
                90, 140, 210, 40);

    /* ---- haze in the air, thickest where the beams enter ---- */
    for (i = 0; i < 7; i++)
        cv_soft(c, w * (0.10 + 0.135 * (double)i),
                h * (0.30 + 0.055 * (double)(i % 4)), w * 0.13,
                96, 128, 210, 20);

    /* ---- masking legs in the foreground ---- */
    {
        double mw = w * 0.052;

        for (x = 0; x < (int)mw; x++) {
            double edge = 1.0 - (double)x / mw;
            int    shade = (int)(3 + 13 * edge * edge);

            bg_rect(c, x, 0, 1, c->h, shade, shade, shade + 7);
        }
        for (x = c->w - (int)mw; x < c->w; x++) {
            double edge = (double)(x - (c->w - mw)) / mw;
            int    shade = (int)(3 + 13 * edge * edge);

            bg_rect(c, x, 0, 1, c->h, shade, shade, shade + 7);
        }
        cv_line(c, mw, 0.0, mw, h, 1.8, 70, 92, 150, 110);
        cv_line(c, w - mw, 0.0, w - mw, h, 1.8, 70, 92, 150, 110);
    }

    /* the front row: dark shoulders along the bottom edge. A lit stage with
     * nobody in front of it is a rehearsal room. */
    for (i = 0; i < 7; i++) {
        double cxp = w * (0.075 + 0.142 * (double)i)
                   + fsind(t * 0.6 + (double)i * 1.7) * w * 0.008;
        double rh = h * (0.034 + 0.012 * (double)(i % 3));

        cv_ell(c, cxp, h - rh * 0.55, rh * 0.80, rh * 0.95, 24, 28, 50, 255);
        cv_ell(c, cxp, h - rh * 1.35, rh * 0.52, rh * 0.50, 34, 39, 64, 255);
        cv_ell(c, cxp, h - rh * 1.62, rh * 0.34, rh * 0.10,
               120, 165, 225, 120);
    }
}

/* --------------------------------------------------------------- the poses - */

/* The skeleton for a moment in a routine. Held separate from the drawing so the
 * motion trails can be the same figure, evaluated a few frames earlier. */
static void dance_build(Pose *p, double t, double lv, double w, double h,
                        int style, double cx, double H, double ground,
                        double bp, double *turn, double *tail)
{
    *turn = 0.0;
    *tail = style == VIS_STYLE_DANCE ? 1.0 : (style == VIS_STYLE_DANCE3 ? 0.6 : 0.0);

    pose_default(p, cx, ground, H);

    if (style == VIS_STYLE_DANCE) {              /* hip-hop bounce */
        double beat = t * 2.5;
        /* the bounce lands on the room's beat and settles after it, instead of
         * riding a private sine wave the music knows nothing about */
        double bnc = (0.34 * fabs(sin(beat)) + 0.66 * bp) * H * 0.060;
        double lean = sin(beat * 0.5) * w * 0.016;       /* slow weight shift */
        double shift = sin(beat * 0.25);                  /* a sway per bar */
        double whip = sin(beat + 0.9);
        double kick = 0.5 + 0.5 * sin(beat * 0.5 + 1.2);
        double nod = bp * H * 0.018;

        p->py -= bnc;
        p->px += lean * 0.55 + shift * w * 0.006;
        p->cy = p->py - H * 0.245;
        p->cx += lean + whip * w * 0.010 - shift * w * 0.008;
        p->nx = p->cx;
        p->ny = p->cy - H * 0.080;
        p->hx = p->cx + sin(beat + 0.6) * w * 0.012;
        p->hy = p->ny - H * 0.117 + nod + sin(beat * 2.0) * h * 0.005;
        *turn = sin(beat * 0.5 + 0.4) * 0.75 + bp * 0.10;

        /* the back foot lifts and rolls, the front one takes the weight; the
         * working knee comes up with the step so she travels and not just
         * bobs */
        pose_legs(p,
                  p->px - H * 0.078 - lean * 0.5,
                  ground - H * (0.252 + 0.070 * kick),
                  p->px - H * 0.112 - shift * w * 0.010, ground,
                  p->px + H * 0.090 + lean * 0.5,
                  ground - H * 0.245 - bnc * 0.45,
                  p->px + H * 0.072, ground - bnc * 0.75);
        /* the near arm snaps down on the beat while the far one floats: two
         * arms on the same phase is a jumping jack, not a dance */
        pose_arms(p,
                  p->cx - H * 0.152, p->cy + H * 0.070,
                  p->cx - H * 0.078 - sin(beat) * w * 0.018,
                  p->cy + H * (0.005 - 0.040 * bp),
                  p->cx + H * 0.198, p->cy - H * 0.050,
                  p->cx + H * 0.210, p->cy - H * (0.225 + 0.055 * lv)
                                    - bp * H * 0.032);
    } else if (style == VIS_STYLE_DANCE2) {      /* robot: snapped poses */
        double step = floor(t * 5.0) / 5.0;
        int    gr = ((int)(step * 5.0 + 0.001)) & 3;
        double easy = (t * 5.0) - floor(t * 5.0);
        double ax, ay, tilt;

        easy = easy * easy * (3.0 - 2.0 * easy);   /* settle, not a jump cut */
        tilt = (gr & 1) ? 1.0 : -1.0;
        p->py -= (gr & 1) ? H * 0.018 : 0.0;
        p->cy = p->py - H * 0.245 + bp * H * 0.005;
        p->cx += tilt * H * 0.012 * easy;
        p->nx = p->cx;
        p->ny = p->cy - H * 0.080;
        p->hx = p->cx + tilt * w * 0.009;
        p->hy = p->ny - H * 0.117 + bp * H * 0.010;
        *turn = tilt * 0.45 * easy + bp * 0.10;

        pose_legs(p,
                  p->px - H * 0.086, ground - H * (0.272 + 0.014 * bp),
                  p->px - H * 0.104, ground,
                  p->px + H * 0.086, ground - H * 0.272,
                  p->px + H * 0.104, ground);

        ax = (gr == 0 || gr == 3) ? -H * 0.17 : H * 0.17;
        ay = (gr < 2) ? -H * 0.075 : H * 0.020;
        /* elbows locked square: the whole point of the style. The raised hand
         * ticks on the beat, which is the one loose joint in the frame. */
        pose_arms(p,
                  p->cx + ax * 0.60, p->cy + ay,
                  p->cx + ax, p->cy + (gr < 2 ? -H * 0.170 : H * 0.075)
                              - bp * H * 0.020,
                  p->cx - ax * 0.60, p->cy - ay * 0.55,
                  p->cx - ax * 1.02, p->cy - ay * 0.34 + H * 0.02
                                     + bp * H * 0.016);
    } else {                                     /* spin: arms out, ghosts */
        double spin = t * 3.0;
        double flat = 0.64 + 0.36 * cos(spin);
        double lift = 0.5 + 0.5 * sin(spin * 2.0);
        double bnc = (0.55 * lift + 0.45 * bp) * H * 0.032;
        /* the arms ripple instead of rising together, so the turn has a body
         * in it and not a scarecrow on a turntable */
        double rip = fsind(spin * 1.4);

        p->py -= bnc;
        p->cy = p->py - H * 0.245;
        p->nx = p->cx;
        p->ny = p->cy - H * 0.080;
        p->hy = p->ny - H * 0.117 + bp * H * 0.014;
        p->hx = p->cx + sin(spin) * w * 0.008;
        *turn = sin(spin) * 0.85 + bp * 0.10;

        /* the supporting leg straightens as she rises, so the turn has a
         * plié under it instead of hovering */
        pose_legs(p,
                  p->px - H * 0.072 * flat,
                  ground - H * (0.245 + 0.045 * lift),
                  p->px - H * 0.088 * flat, ground,
                  p->px + H * 0.072 * flat,
                  ground - H * (0.245 - 0.020 * lift),
                  p->px + H * 0.088 * flat, ground - H * 0.030 * lift);
        pose_arms(p,
                  p->cx - H * 0.205 * flat, p->cy - H * 0.010 + rip * H * 0.020,
                  p->cx - H * 0.345 * flat, p->cy - H * (0.035 + 0.012 * bp)
                                             + rip * H * 0.055,
                  p->cx + H * 0.205 * flat, p->cy - H * 0.010 - rip * H * 0.020,
                  p->cx + H * 0.345 * flat, p->cy - H * (0.035 + 0.012 * bp)
                                             - rip * H * 0.055);
    }
}

/* The machine, painted with the same skeleton as the dancer.
 *
 * The style is called ROBOT and the old version was a person with snapped
 * timing, which is a mime. This has none of a person's curves: ringed servos at
 * every joint, flat plates for feet, a visor instead of a face, a chest core
 * that takes the bass, and an antenna that ticks. Ghost passes drop it to a
 * silhouette so the motion trail still works. */
static void art_robot(Cv *c, const Pose *p, const Rig *rig, double lv,
                      int ghost, double turn, double now, const Kit *k)
{
    double t = p->th;
    double shy = p->cy - t * 0.95;
    int    near = p->ay[0] >= p->ay[1] ? 0 : 1;
    int    far = 1 - near;
    Rig    steel = art_mat(rig, 0.58);
    int    i;

    if (ghost) {
        int gr = 26, gg = 44, gb = 52;
        int ga = ghost == 2 ? 64 : 34;

        for (i = 0; i < 2; i++) {
            cv_taper(c, p->px + (i ? 1.0 : -1.0) * p->hw * 0.5, p->py,
                     p->kx[i], p->ky[i], t * 0.30, t * 0.24, gr, gg, gb, ga);
            cv_taper(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
                     t * 0.24, t * 0.16, gr, gg, gb, ga);
            cv_taper(c, p->cx + (i ? 1.0 : -1.0) * p->sw * 0.86, shy,
                     p->ex[i], p->ey[i], t * 0.18, t * 0.15, gr, gg, gb, ga);
            cv_taper(c, p->ex[i], p->ey[i], p->wx[i], p->wy[i],
                     t * 0.16, t * 0.12, gr, gg, gb, ga);
        }
        cv_taper(c, p->px - p->hw * 0.9, p->py, p->cx + p->sw * 0.9, shy,
                 p->sw * 0.86, p->sw * 0.80, gr, gg, gb, ga);
        cv_ell(c, p->hx, p->hy, p->hr * 0.9, p->hr, gr, gg, gb, ga);
        return;
    }

    /* a contact shadow, same as the dancer's: a machine that floats is a prop */
    for (i = 0; i < 2; i++)
        cv_ell_soft(c, p->ax[i], p->ay[i] + t * 0.06, t * 0.56, t * 0.11,
                    3, 4, 8, 150);

    /* ---- the far leg and arm, laid down behind the chassis ---- */
    for (i = 0; i < 2; i++) {
        int s = (i == far) ? 0 : 1;
        double dim = s ? 1.0 : 0.78;
        int    rr = (int)(k->leg_r * dim), gg = (int)(k->leg_g * dim);
        int    bb = (int)(k->leg_b * dim);
        double hipx = p->px + (i ? 1.0 : -1.0) * p->hw * 0.50;

        if (s)
            continue;
        cv_taper(c, hipx, p->py - t * 0.12, p->kx[i], p->ky[i],
                 t * 0.31, t * 0.25, rr, gg, bb, 255);
        cv_line(c, hipx - t * 0.18, p->py - t * 0.20, p->kx[i] - t * 0.12,
                p->ky[i] - t * 0.06, t * 0.045, 190, 220, 226, 80);
        cv_ball(c, p->kx[i], p->ky[i], t * 0.21, rr, gg, bb,
                190, 220, 226);
        cv_ring(c, p->kx[i], p->ky[i], t * 0.21, t * 0.045,
                140, 226, 240, 190);
        cv_taper(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
                 t * 0.24, t * 0.17, rr, gg, bb, 255);
        /* a flat plate for a foot, not a sneaker */
        cv_poly(c, (double[]){ p->ax[i] - t * 0.26, p->ax[i] + t * 0.28,
                               p->ax[i] + t * 0.34, p->ax[i] - t * 0.22 },
                   (double[]){ p->ay[i] - t * 0.11, p->ay[i] - t * 0.11,
                               p->ay[i] + t * 0.04, p->ay[i] + t * 0.04 }, 4,
                 rr, gg, bb, 255);
    }
    {
        double sx = p->cx + (far ? 1.0 : -1.0) * p->sw * 0.92;

        cv_taper(c, sx, shy + t * 0.14, p->ex[far], p->ey[far],
                 t * 0.17, t * 0.14, (int)(k->top_r * 0.78),
                 (int)(k->top_g * 0.78), (int)(k->top_b * 0.78), 255);
        cv_ball(c, p->ex[far], p->ey[far], t * 0.15, 70, 84, 90, 190, 220, 226);
        cv_taper(c, p->ex[far], p->ey[far], p->wx[far], p->wy[far],
                 t * 0.14, t * 0.11, (int)(k->top_r * 0.78),
                 (int)(k->top_g * 0.78), (int)(k->top_b * 0.78), 255);
    }

    /* ---- the chassis: a plate box, with rivets and a core ---- */
    art_col_shade(c, shy - t * 0.10, p->py + t * 0.12, p->cx, p->px,
                  p->sw * 1.07, p->sw * 1.02, p->hw * 0.94,
                  k->top_r, k->top_g, k->top_b, 255, &steel);
    /* a shoulder yoke and two pauldrons: without them the chassis is a bucket */
    cv_line(c, p->cx - p->sw * 1.06, shy + t * 0.20, p->cx + p->sw * 1.06,
            shy + t * 0.20, t * 0.12, 24, 30, 34, 220);
    for (i = 0; i < 2; i++) {
        double sgn = i ? 1.0 : -1.0;

        cv_ball(c, p->cx + sgn * p->sw * 1.02, shy + t * 0.24, t * 0.26,
                k->top_r, k->top_g, k->top_b,
                clampi(k->top_r + 30, 0, 255), clampi(k->top_g + 34, 0, 255),
                clampi(k->top_b + 36, 0, 255));
    }
    /* a hip block and the waist joint that lets the machine turn */
    cv_ell(c, p->px, p->py + t * 0.06, p->hw * 0.78, t * 0.16,
           clampi(k->leg_r - 8, 0, 255), clampi(k->leg_g - 8, 0, 255),
           clampi(k->leg_b - 8, 0, 255), 255);
    cv_ring(c, p->px, p->py - t * 0.02, p->hw * 0.72, t * 0.05,
            150, 216, 228, 150);
    cv_line(c, p->cx - p->sw * 0.98, shy + t * 1.02, p->cx + p->sw * 0.98,
            shy + t * 1.02, t * 0.09, 26, 32, 36, 210);
    cv_line(c, p->cx - p->sw * 0.98, shy + t * 1.10, p->cx + p->sw * 0.98,
            shy + t * 1.10, t * 0.035, 170, 196, 202, 90);
    cv_line(c, p->cx - p->sw * 1.02, shy + t * 0.12, p->cx + p->sw * 1.02,
            shy + t * 0.12, t * 0.13, 210, 230, 234, 90);
    cv_line(c, p->px - p->hw * 0.92, p->py + t * 0.03, p->px + p->hw * 0.92,
            p->py + t * 0.03, t * 0.10, 24, 30, 34, 190);
    for (i = 0; i < 4; i++) {
        double rx = p->cx + ((double)i - 1.5) * p->sw * 0.46;

        cv_ball(c, rx, shy + t * 0.34, t * 0.045, 120, 140, 146, 230, 240, 244);
    }
    {
        int    r, g, b;
        double cr = p->cx, cy2 = shy + t * 0.62;

        art_col(0.55, &r, &g, &b);
        cv_ring(c, cr, cy2, t * 0.20, t * 0.055, r, g, b, 220);
        cv_ball(c, cr, cy2, t * 0.15, r, g, b, 255, 255, 255);
        cv_soft(c, cr, cy2, t * 0.58, r, g, b, (int)(40 + 80 * lv));
    }

    /* ---- the head: a box with a visor and an antenna ---- */
    {
        double hr = p->hr, hx = p->hx, hy = p->hy;
        double sk = 0.55 * turn;
        double xs[4] = { hx - hr * 0.92 + sk * hr * 0.34,
                         hx + hr * 0.92 + sk * hr * 0.34,
                         hx + hr * 0.92 - sk * hr * 0.34,
                         hx - hr * 0.92 - sk * hr * 0.34 };
        double ys[4] = { hy - hr * 1.00, hy - hr * 1.00,
                         hy + hr * 0.94, hy + hr * 0.94 };

        cv_taper(c, p->nx, shy + t * 0.04, hx, hy + hr * 0.92,
                 t * 0.26, t * 0.30, (int)(k->top_r * 0.7),
                 (int)(k->top_g * 0.7), (int)(k->top_b * 0.7), 255);
        cv_poly(c, xs, ys, 4, clampi(k->top_r + 20, 0, 255),
                clampi(k->top_g + 24, 0, 255), clampi(k->top_b + 26, 0, 255),
                255);
        cv_poly(c, (double[]){ xs[3], xs[2], xs[2], xs[3] },
                   (double[]){ ys[0], ys[1], ys[2], ys[3] }, 4,
                30, 38, 42, 90);
        /* the visor slit, with the scan line running through it */
        cv_rect(c, cv_i(hx - hr * 0.70 + sk * hr * 0.2), cv_i(hy - hr * 0.20),
                cv_i(hr * 1.40), cv_i(hr * 0.32), 16, 30, 34, 255);
        cv_line(c, hx - hr * 0.64 + sk * hr * 0.2, hy - hr * 0.06,
                hx + hr * 0.64 + sk * hr * 0.2, hy - hr * 0.06,
                hr * 0.16, 150, 250, 255, 240);
        cv_soft(c, hx + sk * hr * 0.2, hy - hr * 0.06, hr * 1.00,
                120, 230, 255, 80);
        /* the antenna, with its bead ticking on the beat */
        cv_line(c, hx + hr * 0.52, hy - hr * 0.94, hx + hr * 0.52,
                hy - hr * 1.52, hr * 0.06, 130, 146, 150, 255);
        cv_ball(c, hx + hr * 0.52, hy - hr * 1.56, hr * 0.11,
                250, 120, 90, 255, 200, 160);
        cv_soft(c, hx + hr * 0.52, hy - hr * 1.56, hr * 0.34, 255, 140, 100,
                (int)(40 + 40 * fabs(fsind(now * 6.0))));
    }

    /* ---- the near leg and arm, over the chassis ---- */
    for (i = 0; i < 2; i++) {
        double hipx = p->px + (i ? 1.0 : -1.0) * p->hw * 0.50;

        if (i != near)
            continue;
        cv_taper(c, hipx, p->py - t * 0.12, p->kx[i], p->ky[i],
                 t * 0.33, t * 0.26, k->leg_r, k->leg_g, k->leg_b, 255);
        cv_line(c, hipx - t * 0.20, p->py - t * 0.22, p->kx[i] - t * 0.13,
                p->ky[i] - t * 0.06, t * 0.05, 214, 236, 240, 95);
        cv_ball(c, p->kx[i], p->ky[i], t * 0.22, k->leg_r, k->leg_g, k->leg_b,
                200, 230, 236);
        cv_ring(c, p->kx[i], p->ky[i], t * 0.22, t * 0.05,
                160, 236, 248, 210);
        cv_taper(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
                 t * 0.25, t * 0.18, k->leg_r, k->leg_g, k->leg_b, 255);
        cv_poly(c, (double[]){ p->ax[i] - t * 0.26, p->ax[i] + t * 0.28,
                               p->ax[i] + t * 0.34, p->ax[i] - t * 0.22 },
                   (double[]){ p->ay[i] - t * 0.11, p->ay[i] - t * 0.11,
                               p->ay[i] + t * 0.04, p->ay[i] + t * 0.04 }, 4,
                 k->shoe_r, k->shoe_g, k->shoe_b, 255);
    }
    {
        double sx = p->cx + (near ? 1.0 : -1.0) * p->sw * 0.94;
        int    r, g, b;

        cv_ball(c, sx, shy + t * 0.14, t * 0.18, k->top_r, k->top_g, k->top_b,
                210, 236, 240);
        cv_taper(c, sx, shy + t * 0.14, p->ex[near], p->ey[near],
                 t * 0.19, t * 0.15, k->top_r, k->top_g, k->top_b, 255);
        cv_ball(c, p->ex[near], p->ey[near], t * 0.16, 80, 96, 102, 210, 236, 240);
        cv_ring(c, p->ex[near], p->ey[near], t * 0.16, t * 0.04,
                160, 236, 248, 190);
        cv_taper(c, p->ex[near], p->ey[near], p->wx[near], p->wy[near],
                 t * 0.15, t * 0.12, k->top_r, k->top_g, k->top_b, 255);
        /* a two-finger claw, opened by the beat */
        art_col(0.7, &r, &g, &b);
        cv_line(c, p->wx[near], p->wy[near],
                p->wx[near] - t * 0.11, p->wy[near] + t * 0.15,
                t * 0.05, r, g, b, 235);
        cv_line(c, p->wx[near], p->wy[near],
                p->wx[near] + t * 0.07, p->wy[near] + t * 0.16,
                t * 0.05, r, g, b, 235);
    }
}

/* The skirt and the ribbon the turn throws off. Drawn over the body, because a
 * skirt is over the legs, and layered by panel so one still frame carries the
 * rotation: fourteen panels, each lit by where it is in the spin. */
static void dance_skirt(Cv *c, const Pose *p, double t, double lv,
                        const Kit *k)
{
    double th = p->th;
    int    cr = clampi(k->top_r + 8, 0, 255), cg = clampi(k->top_g + 40, 0, 255);
    int    cb = clampi(k->top_b + 56, 0, 255);
    double spin = t * 3.0;
    double waist = p->py - th * 0.36;
    double hem   = p->py + th * 0.88;
    double rr = p->hw * (1.55 + 0.45 * fabs(fsind(spin)));
    int    i;

    for (i = 0; i < 14; i++) {
        double a0 = -1.05 + 2.10 * (double)i / 14.0;
        double a1 = -1.05 + 2.10 * (double)(i + 1) / 14.0;
        double sh = 0.52 + 0.48 * (0.5 + 0.5 * fsind(spin + (double)i * 0.85));
        double x0 = p->px + a0 * rr, x1 = p->px + a1 * rr;
        double xs[4] = { p->px + a0 * p->hw * 0.94, p->px + a1 * p->hw * 0.94,
                         x1, x0 };
        double ys[4] = { waist, waist,
                         hem - th * 0.05 * fabs(a1),
                         hem - th * 0.05 * fabs(a0) };

        cv_poly(c, xs, ys, 4, (int)(cr * sh), (int)(cg * sh),
                (int)(cb * sh), 232);
        cv_line(c, x0, ys[3], x1, ys[2], th * 0.030, 255, 198, 206,
                (int)(80 * sh));
    }
    /* the hem, and the shadow the skirt casts on the boards */
    cv_ell_soft(c, p->px, hem + th * 0.06, rr * 1.05, th * 0.12, 20, 8, 20, 70);
    for (i = 0; i < 40; i++) {
        double u = (double)i / 39.0;
        double ang = spin * 1.35 - u * 4.4;
        double rad = p->hw * (2.35 + 2.30 * u);
        double x = p->px + cos(ang) * rad;
        double y = p->cy + sin(ang) * rad * 0.52 + (u - 0.5) * th * 1.5;

        cv_soft(c, x, y, th * (0.13 - 0.06 * u), 255, 200, 214,
                (int)((120 + 60 * lv) * (1.0 - u)));
    }
}

static void dance_pose(Cv *c, const UiModel *m, int style)
{
    double t = m->elapsed_sec;
    double lv = (double)m->vis_level;
    double w = (double)c->w, h = (double)c->h;
    double ground = h * 0.884;
    double leadH  = h * 0.852;
    double bp = beat_pulse(m);
    double turn = 0.0, tail = 0.0;
    int    r, g, b;
    Pose   p;
    Rig    rig;
    Kit    lead = { 178, 122, 94, 214, 82, 74, 26, 24, 44,
                    232, 236, 248, 62, 42, 36 };
    Kit    mate = { 142, 96, 74, 44, 146, 160, 20, 18, 32,
                    198, 204, 224, 48, 34, 30 };
    /* the machine's wardrobe is a paint job: a face plate, a chassis, limbs,
     * plates and the antenna housing */
    Kit    steel  = { 128, 146, 152, 104, 120, 128, 78, 92, 98,
                      150, 160, 166, 138, 150, 158 };
    Kit    steel2 = { 108, 126, 132, 86, 100, 108, 62, 74, 80,
                      126, 136, 142, 116, 126, 134 };
    int    is_robot = style == VIS_STYLE_DANCE2;
    int    is_spin  = style == VIS_STYLE_DANCE3;

    /* the light in the room, sampled from the music: the key is the cold front
     * light and the fill is whatever the wall is doing right now */
    art_col(band_at(m, 0.55), &r, &g, &b);
    rig.kr = 152;
    rig.kg = 206;
    rig.kb = 255;
    rig.fr = r;
    rig.fg = g;
    rig.fb = b;
    rig.sheen = 0.44 + 0.30 * lv;

    /* Two more performers, further back and out to the sides, out of phase with
     * the lead. A single figure in the middle of a wide stage reads as a test
     * model however well it is drawn; three read as a show. */
    {
        Pose   q, qm;
        double turn2, tail2;
        int    s;

        /* A spin is a solo: three figures on the stage is a chorus, and the
         * turn only reads if there is one body doing it. */
        for (s = 0; s < (is_spin ? 0 : 2); s++) {
            double off = s ? 0.212 : -0.238;
            double dt  = s ? 1.31 : -1.74;
            double H2  = leadH * (s ? 0.605 : 0.565);
            double g2  = ground - h * (s ? 0.052 : 0.086);

            dance_build(&q, t + dt, lv, w, h, style, w * (0.5 + off),
                        H2, g2, bp, &turn2, &tail2);
            /* a glow behind each performer: the wall is bright enough to eat a
             * figure that has nothing separating it from the panels */
            if (is_robot)
                cv_ell_soft(c, q.cx, (q.cy + q.hy) * 0.5, H2 * 0.30, H2 * 0.42,
                            190, 210, 180, 16);
            else
                cv_ell_soft(c, q.cx, (q.cy + q.hy) * 0.5, H2 * 0.30, H2 * 0.42,
                            120, 190, 240, 22);
            art_figure_shadow(c, &q, g2, lv * 0.5);
            pose_mirror(&qm, &q, g2, 0.60);
            if (is_robot) {
                art_robot(c, &qm, &rig, lv, 2, turn2, t + dt, &steel2);
                art_robot(c, &q, &rig, lv, 0, turn2, t + dt, &steel2);
            } else {
                art_dancer2(c, &qm, &rig, lv, 2, turn2, tail2, t + dt, &mate);
                art_dancer2(c, &q, &rig, lv, 0, turn2, tail2, t + dt, &mate);
            }
        }
        /* depth: everything behind the lead is pushed back a stop */
        if (!is_robot && !is_spin)
            cv_rect(c, 0, 0, c->w, c->h, 3, 4, 11, 40);
    }

    dance_build(&p, t, lv, w, h, style, w * 0.5, leadH, ground, bp,
                &turn, &tail);

    /* ---- a follow spot that is actually aimed at her ----
     * The truss lamps rake the floor; this one tracks the performer, which is
     * the difference between a lit stage and a stage someone is standing on. */
    {
        double sx = w * 0.5 + fsind(t * 0.23) * w * 0.15;
        int    k;

        for (k = 3; k >= 0; k--) {
            double sp = w * (0.010 + 0.026 * (double)k);

            cv_poly(c, (double[]){ sx - 6.0, sx + 6.0,
                                   p.px + sp, p.px - sp },
                       (double[]){ h * 0.040, h * 0.040, ground, ground }, 4,
                    190, 216, 255, 5 + 3 * k);
        }
        /* the beat lands on the boards under her */
        cv_ell_soft(c, p.px, ground - p.th * 0.08,
                    leadH * (0.14 + 0.05 * bp), leadH * 0.024,
                    190, 220, 255, (int)(24 + 46 * bp));
    }

    /* backlight: the beam behind her, so her outline is not the wall's */
    cv_ell_soft(c, p.cx, (p.cy + p.hy) * 0.5, leadH * 0.26, leadH * 0.40,
                130, 200, 246, 30);
    art_figure_shadow(c, &p, ground, lv);

    /* the boards are polished, so she is in them */
    {
        Pose m2;

        pose_mirror(&m2, &p, ground, 0.62);
        if (is_robot)
            art_robot(c, &m2, &rig, lv, 2, turn, t, &steel);
        else
            art_dancer2(c, &m2, &rig, lv, 2, turn, tail, t, &lead);
    }

    /* motion: earlier selves, flat and faint, so a fast move smears. A spin
     * gets six of them, a frame apart, because the turn is the whole look. */
    if (is_spin) {
        int    k;
        double turn2, tail2;

        for (k = 5; k >= 1; k--) {
            Pose   g2;
            double dt = -0.055 * (double)k;

            dance_build(&g2, t + dt, lv, w, h, style,
                        w * 0.5, leadH, ground, bp, &turn2, &tail2);
            art_dancer2(c, &g2, &rig, lv, 1, turn2, 1.0, t + dt, &lead);
        }
    } else if (c->w >= 900) {
        int    k;
        double turn2, tail2;

        for (k = 2; k >= 1; k--) {
            Pose g2;

            dance_build(&g2, t - 0.030 * (double)k, lv, w, h, style,
                        w * 0.5, leadH, ground, bp, &turn2, &tail2);
            if (is_robot)
                art_robot(c, &g2, &rig, lv, 1, turn2,
                          t - 0.030 * (double)k, &steel);
            else
                art_dancer2(c, &g2, &rig, lv, 1, turn2, tail2,
                            t - 0.030 * (double)k, &lead);
        }
    }

    if (is_robot)
        art_robot(c, &p, &rig, lv, 0, turn, t, &steel);
    else
        art_dancer2(c, &p, &rig, lv, 0, turn, tail, t, &lead);

    /* the spin gets its skirt and the ribbon the turn throws off */
    if (is_spin)
        dance_skirt(c, &p, t, lv, &lead);

    /* the performer's own spill on the boards, in front of the shadow */
    cv_ell_soft(c, p.px, ground - p.th * 0.20, p.th * 3.4, p.th * 0.60,
                150, 190, 250, (int)(18 + 24 * lv));

    /* embers in the air between her and the camera: the cheapest depth cue in
     * the file, and the one that stops the stage looking like a backdrop */
    art_sparks(c, m, 0.0, w, h * 0.12, h * 0.90, 34, 205, 224, 255);
}

/* ------------------------------------------------------------- the booth --- */

/* ---- the pit's wardrobe --------------------------------------------------
 * The pit used to be one silhouette in five shirt colours, which is what made
 * it the flattest thing in the room: at this distance a person is read by
 * their cut and their trim, not by the colour of a sleeve. So everyone down
 * there now draws an outfit (tee, vest, cropped top over bare ribs, hoodie,
 * jersey, open shirt), a skin tone from six, a head from six cuts, and the
 * accessory that goes with them - cap, beanie, headphones round the neck,
 * shades, a wristband on the raised arm.
 *
 * It is all a few lines and two or three ellipses per garment, in the same lit
 * material vocabulary as the dancers, so the pit and the stage stay one room. */

/* The resolution step the current frame is being painted at, 1 = the frame's
 * own pixels. vis_art_draw() sets it before dispatch, so a look can drop the
 * work that a quarter of the pixels cannot show anyway. Declared up here
 * because the club's helpers below gate on it. It is declared further up the
 * file now, so the fluid can gate on it as well. */

/* ============================================== rave: tweakable settings ====
 * Everything about the club that is worth changing sits in this block. Every
 * number here is read by the code below, so a look change is one edit rather
 * than a hunt through the section.
 *
 *   crowd sizes   how many people stand in each depth layer, and how many
 *                 people there are at the lens
 *   haze / fog    strength of the two volumetric layers; 0 turns one off
 *   bloom gain    extra bloom the club asks for (art_finish reads it)
 *   rim           strength of the coloured rim light on the figures
 *   shake         strength of the bass shake on the foreground
 *   floor gloss   how hard the polished floor mirrors the room
 *   flecks / dust how many ball flecks and dust motes are in the air
 */
#define RV_CROWD_BACK   (cfg.rave.crowd_back)      /* far rank: small, dark, hazed            */
#define RV_CROWD_MID    (cfg.rave.crowd_mid)      /* middle rank                             */
#define RV_CROWD_FRONT  (cfg.rave.crowd_front)      /* front rank: largest, sharpest           */
#define RV_NEAR_PIT     (cfg.rave.near_pit)      /* out-of-focus people against the lens    */

#define RV_HAZE         (cfg.rave.haze)   /* laser haze and smoke, 0 = off           */
#define RV_FOG          (cfg.rave.fog)   /* low fog drifting over the floor         */
#define RV_BLOOM_GAIN   (cfg.rave.bloom_gain)   /* club-only extra bloom in art_finish     */
#define RV_RIM          (cfg.rave.rim)   /* rim light on figures and the DJ         */
#define RV_SHAKE        (cfg.rave.shake)   /* bass shake, 0 = steady camera           */
#define RV_FLOOR_GLOSS  (cfg.rave.floor_gloss)   /* strength of the floor reflection        */
#define RV_FLECK        (cfg.rave.fleck)      /* disco-ball flecks on walls and crowd    */
#define RV_DUST         (cfg.rave.dust)      /* dust motes hanging in the beams         */
#define RV_LASER_SPEED  (cfg.rave.laser_speed)   /* how fast the beams sweep                */
#define RV_LASER_WIDTH  (cfg.rave.laser_width)   /* how wide the beams open up              */
/* Where the wall meets the floor, as a fraction of the frame. Raising this
 * line gives the pit floor somewhere to be: below it is the only part of the
 * shot a reflection can be seen in. */
#define RV_WALL_Y       (cfg.rave.wall_y)

/* --- the floor's mirror ---------------------------------------------------
 * A reflection here is the real picture above the floor line, mirrored, faded
 * with distance from the feet and tinted by the light standing over it. This
 * is the thing that stops the crowd looking pasted onto the floor. */
#define RV_REFLECT      (cfg.rave.reflect)   /* strength of the mirror, 0 = off          */
#define RV_REFLECT_LEN  (cfg.rave.reflect_len)  /* how far a reflection runs below the feet */
#define RV_REFLECT_SQUASH (cfg.rave.reflect_squash)  /* vertical compression of the mirror       */
#define RV_REFLECT_BLUR (cfg.rave.reflect_blur)    /* horizontal blur radius, px at 1920 wide  */
#define RV_REFLECT_TINT (cfg.rave.reflect_tint)   /* how much the nearest light colours it    */

/* --- pools and the light they throw on people ----------------------------- */
#define RV_POOL_GAIN    (cfg.rave.pool_gain)   /* additive floor pools under every beam    */
#define RV_POOL_TINT    (cfg.rave.pool_tint)   /* how hard a pool lights the legs in it    */

/* --- fog ------------------------------------------------------------------ */
#define RV_FOG_KNEE     (cfg.rave.fog_knee)   /* knee-height fog thickness, 0 = off       */
#define RV_FOG_BACK     (cfg.rave.fog_back)   /* back rows are this much thicker than near*/

/* --- crowd shading -------------------------------------------------------- */
#define RV_CONTACT      (cfg.rave.contact)   /* contact shadow under every foot          */
#define RV_SHADOW_SIDE  (cfg.rave.shadow_side)   /* how hard the unlit side of a body goes   */
#define RV_WALL_DIM     (cfg.rave.wall_dim)   /* spectral wall brightness against the DJ  */

/* The club's light palette: every laser, rim, pool and fleck is tinted from
 * these five, so the room never drifts off the app's cyan-and-pink scheme. */
static const int k_rv_laser[5][3] = {
    {  60, 230, 255 }, { 255,  92, 210 }, { 150, 120, 255 },
    { 120, 255, 190 }, { 255, 170,  90 }
};

/* A colour pushed toward white as the track gets loud: at the drop the whole
 * rig goes hot instead of every light staying the same value all night. */
static void rv_hot(int *r, int *g, int *b, double amt)
{
    if (amt <= 0.0)
        return;
    if (amt > 0.85)
        amt = 0.85;
    *r = clampi((int)((double)*r + (244.0 - (double)*r) * amt), 0, 255);
    *g = clampi((int)((double)*g + (246.0 - (double)*g) * amt), 0, 255);
    *b = clampi((int)((double)*b + (255.0 - (double)*b) * amt), 0, 255);
}

/* Which of them is over this part of the room, 0..1 across the frame. */
static const int *rv_laser_at(double u)
{
    int i = (int)(u * 5.0);

    if (i < 0)
        i = 0;
    if (i > 4)
        i = 4;
    return k_rv_laser[i];
}

/* The rim colour the figures on the stage side are picking up. Set once per
 * person by rave_crowd_person() and read by crowd_figure(), which is cheaper
 * than threading two more arguments through a nine-parameter call. */
static int    rv_rim_r = 90, rv_rim_g = 150, rv_rim_b = 255;
static double rv_rim_a = 0.30;

/* Frame delta, set once by art_rave(). The arm easing below needs it, and so
 * does anything else that should settle rather than snap. */
static double rv_dt = 0.016;

/* ---- eased arms ---------------------------------------------------------
 * Each person keeps their own arm target between frames and moves toward it
 * instead of jumping to it. The moves themselves already live in time (a pump
 * is a sine), so the only thing that ever jumps is a *change* of move, and this
 * is what rounds that change off: a pit that swaps pose in one frame reads as a
 * row of puppets, a pit that eases into it reads as dancing. State is a small
 * table indexed by the dancer's slot, so it costs one lerp per joint. */
#define RV_SLOTS 48
static double rv_arm[RV_SLOTS][8];
static int    rv_arm_ok[RV_SLOTS];

static void rv_ease_arms(Pose *p, int slot)
{
    double *a;
    double k, src[8];
    int    i;

    if (slot < 0 || slot >= RV_SLOTS)
        return;
    src[0] = p->ex[0]; src[1] = p->ey[0]; src[2] = p->wx[0]; src[3] = p->wy[0];
    src[4] = p->ex[1]; src[5] = p->ey[1]; src[6] = p->wx[1]; src[7] = p->wy[1];
    a = rv_arm[slot];
    if (!rv_arm_ok[slot]) {
        for (i = 0; i < 8; i++)
            a[i] = src[i];
        rv_arm_ok[slot] = 1;
        return;
    }
    k = rv_dt * 6.0;                     /* ~0.17 s to most of the way */
    if (k > 1.0) k = 1.0;
    if (k < 0.0) k = 0.0;
    for (i = 0; i < 8; i++) {
        a[i] += (src[i] - a[i]) * k;
        src[i] = a[i];
    }
    p->ex[0] = src[0]; p->ey[0] = src[1]; p->wx[0] = src[2]; p->wy[0] = src[3];
    p->ex[1] = src[4]; p->ey[1] = src[5]; p->wx[1] = src[6]; p->wy[1] = src[7];
}

static void rv_rim_for(double u)
{
    const int *p = rv_laser_at(u);

    rv_rim_r = p[0];
    rv_rim_g = p[1];
    rv_rim_b = p[2];
}

/* Contact shadow: a wide soft pool, a tight core, and the dark under the feet.
 * Three ellipses a person is the whole difference between standing on a floor
 * and being pasted onto one. */
static void rv_contact(Cv *c, double cx, double gy, double halfw, int a)
{
    if (a < 2 || halfw < 1.5)
        return;
    {
        int s = (int)((double)a * RV_CONTACT);

        if (s < 2)
            return;
        cv_ell_soft(c, cx, gy, halfw * 1.20, halfw * 0.36, 2, 3, 9,
                    (int)((double)s * 0.60));
        cv_ell_soft(c, cx, gy - halfw * 0.02, halfw * 0.60, halfw * 0.19,
                    1, 2, 6, (int)((double)s * 0.86));
        cv_ell(c, cx, gy - 1.0, halfw * 0.34, halfw * 0.11, 1, 1, 5, s);
        /* the darkest point is the gap under the sole, not the shadow around it */
        cv_ell(c, cx, gy + 0.5, halfw * 0.20, halfw * 0.06, 0, 1, 4, s);
    }
}

/* A pool of coloured light on the floor, plus the wash it throws into the air
 * over it. Used four times a frame, block-stamped, so it is nearly free. */
static void rv_pool(Cv *c, double cx, double cy, double rx, double ry,
                    int r, int g, int b, int a)
{
    cv_ell_soft(c, cx, cy, rx, ry, r, g, b, (int)((double)a * 0.75));
    if (s_paint_step <= 2)
        cv_ell_soft(c, cx, cy, rx * 0.46, ry * 0.46, r, g, b,
                    (int)((double)a * 0.50));
}

/* ---- the room's static base ---------------------------------------------
 * The sky, the floor and its base light never change while the canvas size
 * does not, so they are baked once into a buffer and copied in. Those two
 * gradients are a million pixels each: repainting them every frame was the
 * single most expensive thing in the club that nobody could see. */
static Cv  s_rv_base;
static int s_rv_base_w, s_rv_base_h;

/* Every baked layer is stamped with this generation. Anything that changes
 * what a bake was built from - a config reload, the skin, a quality limit -
 * bumps it, and the next frame rebakes. The canvas size is compared directly,
 * so a quality step that resizes the canvas rebakes without being told. */
static unsigned s_cache_gen = 1;
static unsigned s_rv_base_gen;

void vis_art_cache_invalidate(void)
{
    s_cache_gen++;
}

static void rv_base_bake(Cv *b)
{
    bg_grad(b, 0, b->h, 7, 7, 15, 3, 3, 8);
    bg_grad(b, (int)((double)b->h * RV_WALL_Y), b->h, 18, 12, 28, 4, 4, 8);
    cv_ell_soft(b, (double)b->w * 0.5, (double)b->h * (RV_WALL_Y + 0.020),
                (double)b->w * 0.60, (double)b->h * 0.050, 100, 60, 170, 60);
}

static void rv_base(Cv *c)
{
    Cv b;

    if (s_rv_base_gen != s_cache_gen ||
        s_rv_base_w != c->w || s_rv_base_h != c->h || !s_rv_base.p) {
        s_rv_base_gen = s_cache_gen;
        free(s_rv_base.p);
        s_rv_base.p = cv_alloc(c->w, c->h);
        s_rv_base_w = s_rv_base.p ? c->w : 0;
        s_rv_base_h = s_rv_base.p ? c->h : 0;
        if (!s_rv_base.p) {
            rv_base_bake(c);
            return;
        }
        b.p = s_rv_base.p;
        b.w = c->w;
        b.h = c->h;
        rv_base_bake(&b);
    }
    memcpy(c->p, s_rv_base.p, (size_t)c->w * (size_t)c->h * 4);
}

/* ---- quarter-resolution soft layers (Stage B) ---------------------------
 *
 * Fog, haze, glows and light pools are soft, low-contrast shapes: none of them
 * has a hard edge, so drawing them at a quarter of the canvas in each direction
 * and adding the result back costs a sixteenth of the pixels and looks the same
 * once the upscale has blurred it again.
 *
 * One buffer is reused. The caller says which band of the canvas the layer
 * covers, so only that band is composited - a full-frame pass for a fog bank
 * that sits in the lower third would cost more than it saves.
 *
 * [quality] soft_quarter = 0 turns it off, which is how the console compares
 * the two without another build. */
static Cv  s_soft;

static Cv *soft_begin(Cv *c)
{
    int w, h;

    if (!c || !c->p || !cfg.quality.soft_quarter || s_paint_step >= 3)
        return NULL;
    w = c->w / 4;
    h = c->h / 4;
    if (w < 16 || h < 12)
        return NULL;
    if (!s_soft.p || s_soft.w != w || s_soft.h != h) {
        free(s_soft.p);
        s_soft.p = cv_alloc(w, h);
        s_soft.w = w;
        s_soft.h = h;
    }
    if (!s_soft.p)
        return NULL;
    memset(s_soft.p, 0, (size_t)w * (size_t)h * 4u);
    return &s_soft;
}

/* Bilinear upscale of the layer, added onto the canvas rows y0..y1 (fractions of
 * the canvas height). Additive because these layers are light, not paint. */
static void soft_add(Cv *c, Cv *s, double fy0, double fy1)
{
    int y, x, y0, y1;

    if (!c || !c->p || !s || !s->p)
        return;
    y0 = (int)(fy0 * (double)c->h);
    y1 = (int)(fy1 * (double)c->h);
    if (y0 < 0) y0 = 0;
    if (y1 > c->h) y1 = c->h;

    for (y = y0; y < y1; y++) {
        long fq = (((long)y * 2 + 1) * s->h * 256) / (c->h * 2) - 128;
        int  qy = (int)(fq >> 8), ty = (int)(fq & 255);
        const unsigned char *r0, *r1;
        unsigned char       *d;

        if (qy < 0) { qy = 0; ty = 0; }
        if (qy > s->h - 1) { qy = s->h - 1; ty = 0; }
        r0 = s->p + (size_t)qy * (size_t)s->w * 4u;
        r1 = (qy + 1 < s->h) ? r0 + (size_t)s->w * 4u : r0;
        d  = c->p + (size_t)y * (size_t)c->w * 4u;

        for (x = 0; x < c->w; x++) {
            long fx = (((long)x * 2 + 1) * s->w * 256) / (c->w * 2) - 128;
            int  qx = (int)(fx >> 8), tx = (int)(fx & 255);
            int  w00, w10, w01, w11, k;
            unsigned add[3];

            if (qx < 0) { qx = 0; tx = 0; }
            if (qx > s->w - 1) { qx = s->w - 1; tx = 0; }
            w00 = (256 - tx) * (256 - ty);
            w10 = tx * (256 - ty);
            w01 = (256 - tx) * ty;
            w11 = tx * ty;

            for (k = 0; k < 3; k++) {
                int s00 = r0[qx * 4 + k], s10, s01, s11;
                int v;

                s10 = (qx + 1 < s->w) ? r0[(qx + 1) * 4 + k] : s00;
                s01 = r1[qx * 4 + k];
                s11 = (qx + 1 < s->w) ? r1[(qx + 1) * 4 + k] : s01;
                v   = (s00 * w00 + s10 * w10 + s01 * w01 + s11 * w11) >> 16;
                add[k] = (unsigned)(v < 0 ? 0 : v);
            }
            for (k = 0; k < 3; k++) {
                unsigned v = (unsigned)d[x * 4 + k] + add[k];

                d[x * 4 + k] = (unsigned char)(v > 255u ? 255u : v);
            }
        }
    }
}

/* ---- low fog ------------------------------------------------------------
 * Three banks at different heights, each made of three lumps drifting past each
 * other, and each lump tinted by the laser nearest it - which is what makes the
 * fog look *lit* rather than painted. A single band the width of the room reads
 * as a smudge however you move it; separate lumps read as air moving.
 *
 * The falloff is block-stamped, so a bank of fog costs a few thousand stamps
 * rather than a pixel each. */
static void rv_fog(Cv *c, const UiModel *m, double wall, double lv)
{
    double t = m->elapsed_sec, w = (double)c->w, h = (double)c->h;
    int    b, i;

    static const double bank[4]  = { 0.742, 0.800, 0.858, 0.900 };

    (void)wall;
    if (RV_FOG <= 0.01 || RV_FOG_KNEE <= 0.01 || s_paint_step >= 3)
        return;
    /* Knee height, not wall height: the fog has to sit where legs are, and it is
     * thickest at the back of the room and thinnest at the lens. That gradient
     * is the depth cue - the back rows are veiled to the shoulder, the front
     * row up to the shin. The last bank is the near one, and because the whole
     * layer is drawn after the crowd it is what puts them *in* the fog rather
     * than behind it. */
    for (b = 0; b < 4; b++) {
        double y  = h * bank[b];
        double sp = 0.040 + 0.020 * (double)b;      /* each bank drifts faster */
        double th = b == 0 ? RV_FOG_BACK : (b == 1 ? 1.00 : (b == 2 ? 0.80 : 0.62));
        int    a  = (int)((7.0 + 9.5 * lv) * RV_FOG * RV_FOG_KNEE * th);

        if (a < 2)
            continue;
        /* One lump at a third of the canvas, two above it. Dropping to a single
         * lump at step 2 was what emptied the room at the step most consoles
         * settle on: the fog is the depth cue, not decoration. */
        int    lumps = s_paint_step >= 3 ? 1 : 2;

        for (i = 0; i < lumps; i++) {
            double px = w * (0.26 + 0.46 * (double)i)
                      + w * 0.070 * fsind(t * sp + (double)(b * 3 + i) * 1.9);
            const int *lc = k_rv_laser[(b * 3 + i) % 5];
            int    r  = (int)((152.0 + (double)lc[0]) * 0.50);
            int    g  = (int)((162.0 + (double)lc[1]) * 0.50);
            int    bl = (int)((204.0 + (double)lc[2]) * 0.50);

            /* Tall lumps, not a thin band: a wide flat ellipse the width of
             * the room reads as a stripe with a straight edge, which is the
             * one thing fog must never look like. Each lump also sits at its
             * own height, so the top of the layer is ragged. */
            cv_ell_soft(c, px,
                        y + h * (0.022 + 0.016) * fsind(t * 0.09
                                                        + (double)(b + i) * 2.3),
                        w * (0.26 + 0.07 * (double)(i & 1)),
                        h * (0.044 + 0.008 * (double)b), r, g, bl, a);
            /* the beam passing through it lights the middle of the lump */
            if (s_paint_step <= 1 && (b + i) % 2 == 0)
                cv_ell_soft(c, px, y + h * 0.004, w * 0.085,
                            h * 0.012, 235, 245, 255, a / 3);
        }
    }
}

/* ---- the polished floor -------------------------------------------------
 * A mirror is a per-pixel job the console cannot afford every frame, so the
 * floor reflects what a glossy floor actually shows from here: the bright
 * things above it, smeared straight down. One row of wall is read, averaged
 * five samples wide (that is the blur - it costs one add per tap), and every
 * column bright enough to matter throws a soft vertical streak of its own
 * colour into the pit. Add the booth's spill and the sheen along the far edge
 * and the floor reads as wet without a single reflected triangle.
 *
 * The streaks are drawn before the crowd, because people stand *on* a
 * reflection. */
static void rv_floor(Cv *c, const UiModel *m, double wall, double lv,
                     double kick)
{
    double t = m->elapsed_sec, w = (double)c->w, h = (double)c->h;
    double gloss = RV_FLOOR_GLOSS;
    int    x, sy, step, ga;

    if (gloss <= 0.01 || s_paint_step >= 3)
        return;
    step = (s_paint_step >= 2) ? 3 : 2;

    /* the sheen along the far edge: what says "wet" before anything else does */
    ga = (int)((34.0 + 52.0 * lv) * gloss);
    cv_ell_soft(c, w * 0.5, wall + h * 0.010, w * 0.62, h * 0.016,
                150, 172, 240, ga);

    /* the booth and its two platters, smeared under themselves */
    cv_ell_soft(c, w * 0.5, wall + h * 0.088, w * 0.105, h * 0.088,
                110, 92, 210, ga);
    cv_ell_soft(c, w * 0.5, wall + h * 0.034, w * 0.048, h * 0.034,
                180, 165, 245, ga);
    for (x = 0; x < 5; x++) {
        double px2 = w * (0.10 + 0.80 * ((double)x + 0.5) / 5.0);

        cv_ell_soft(c, px2, wall + h * 0.050, w * 0.012, h * 0.048,
                    255, 178, 120, ga / 2);
    }

    /* the reflection itself: one bright row of wall, streaked down */
    sy = cv_i(wall - h * 0.060);
    if (sy < 2 || sy > c->h - 2)
        return;
    for (x = 0; x < c->w; x += step) {
        double rr = 0.0, gg = 0.0, bb = 0.0, lum, len, al;
        int    k;

        for (k = -2; k <= 2; k++) {
            int    xx = x + k * step;
            unsigned char *q;

            if (xx < 0)
                xx = 0;
            if (xx >= c->w)
                xx = c->w - 1;
            q = c->p + ((size_t)sy * (size_t)c->w + (size_t)xx) * 4;
            rr += (double)q[0];
            gg += (double)q[1];
            bb += (double)q[2];
        }
        rr *= 0.2;
        gg *= 0.2;
        bb *= 0.2;
        lum = (rr * 0.30 + gg * 0.59 + bb * 0.11) / 255.0;
        if (lum < 0.10)
            continue;
        len = h * (0.014 + 0.055 * lum)
            * (1.0 + 0.10 * fsind(t * 2.1 + (double)x * 0.02));
        al  = (16.0 + 74.0 * lum) * gloss * (1.0 + 0.25 * kick);
        cv_ell_soft(c, x, wall + len * 0.5, step * 1.7, len,
                    (int)rr, (int)gg, (int)bb, (int)al);
        /* a brighter column also lays a wide shallow one, which is what a wet
         * floor does to a bright light: a long glow, not a stripe */
        if (s_paint_step <= 1 && (x & 31) == 0)
            cv_ell_soft(c, x, wall + len * 0.30, step * 3.4, len * 0.32,
                        (int)rr, (int)gg, (int)bb, (int)(al * 0.45));
    }
}

/* ---- flecks off the mirror ball, and dust in the beams -------------------
 * Both are single additive dots. The flecks wander over the wall and the crowd
 * on their own slow orbits (a real ball throws them round the room); the dust
 * sits in the top half where the beams are. */
/* ---- additive light ------------------------------------------------------
 * cv_ell_soft paints *over* what is there; light adds to it. This is the
 * additive ellipse the pools and the leg washes are made of: one square root
 * per row for the span, one multiply per pixel for the falloff, no division. */
static void rv_add_ell(Cv *c, double cx, double cy, double rx, double ry,
                       int r, int g, int b, int a)
{
    int y, y0, y1, x0, x1;

    if (!c->p || a < 2 || rx < 1.0 || ry < 1.0)
        return;
    x0 = cv_i(cx - rx);
    x1 = cv_i(cx + rx);
    y0 = cv_i(cy - ry);
    y1 = cv_i(cy + ry);
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > c->w - 1)
        x1 = c->w - 1;
    if (y1 > c->h - 1)
        y1 = c->h - 1;
    for (y = y0; y <= y1; y++) {
        double ny  = ((double)y - cy) / ry;
        double row = 1.0 - ny * ny;
        double isp;
        int    span, x, cxx = cv_i(cx);

        if (row <= 0.0)
            continue;
        span = (int)(rx * sqrt(row));
        if (span < 1)
            continue;
        isp = 1.0 / (double)span;
        row *= row;
        for (x = cxx - span; x <= cxx + span; x++) {
            double nx = ((double)x - cx) * isp;
            int    al = (int)((double)a * row * (1.0 - nx * nx));

            if (al > 0)
                cv_add(c, x, y, r, g, b, al);
        }
    }
}

/* ---- the floor's mirror --------------------------------------------------
 * The real thing, in one pass. For each row below the floor line the row that
 * mirrors above it is read back out of the canvas, averaged three taps wide
 * (that is the blur, one add per tap), tinted by the light standing over that
 * part of the room, and laid down with a Fresnel falloff: full at the feet,
 * gone by the end of the run.
 *
 * Reading the canvas instead of drawing the people a second time is what makes
 * this affordable - the crowd is already painted, so a mirror costs one blend
 * per pixel rather than another crowd. The destination rows are always below
 * the source rows, so it can write back into the same buffer.
 *
 * The tint is picked per fifth of the frame, outside the pixel loop, so not one
 * division is spent on it. */
static void rv_reflect(Cv *c, double gy, double len, double clip,
                       double strength, double bass)
{
    double w      = (double)c->w;
    double squash = RV_REFLECT_SQUASH;
    int    blur   = (int)(RV_REFLECT_BLUR * (w / 1920.0) + 0.5);
    double tint   = RV_REFLECT_TINT;
    int    y0     = cv_i(gy) + 1;
    int    y1     = cv_i(gy + len);
    int    cl     = cv_i(clip);
    int    lstep  = c->w / 5;
    int    seg, y, x;

    if (!c->p || strength <= 0.01 || len < 2.0)
        return;
    if (lstep < 1)
        lstep = 1;
    if (blur < 0)
        blur = 0;
    if (y1 > cl)
        y1 = cl;
    if (y1 > c->h - 1)
        y1 = c->h - 1;

    for (seg = 0; seg < 5; seg++) {
        const int *lc  = k_rv_laser[seg];
        double     keep = 1.0 - tint;
        int        xa  = seg * lstep;
        int        xb  = seg == 4 ? c->w : (seg + 1) * lstep;

        if (xb > c->w)
            xb = c->w;
        if (xa >= xb)
            continue;
        for (y = y0; y <= y1; y++) {
            double k = ((double)y - gy) / len;
            double f = 1.0 - k;
            int    a, sy;
            unsigned char *src;

            if (f <= 0.0)
                break;
            f = f * (0.35 + 0.65 * f);      /* Fresnel-ish: hardest at the feet */
            a = (int)(255.0 * strength * f * (0.78 + 0.30 * bass));
            if (a < 3)
                continue;
            if (a > 235)
                a = 235;
            sy = cv_i(gy - ((double)y - gy) * squash);
            if (sy < 0 || sy >= c->h)
                continue;
            src = c->p + (size_t)sy * (size_t)c->w * 4;
            for (x = xa; x < xb; x++) {
                int xs = x - blur, xe = x + blur;
                int sr, sg, sb;
                double g0 = f * 1.25 * keep;
                double t0 = f * tint * 0.75;

                if (xs < 0)
                    xs = 0;
                if (xe > c->w - 1)
                    xe = c->w - 1;
                sr = (src[(size_t)xs * 4] + src[(size_t)x * 4]
                      + src[(size_t)xe * 4]) / 3;
                sg = (src[(size_t)xs * 4 + 1] + src[(size_t)x * 4 + 1]
                      + src[(size_t)xe * 4 + 1]) / 3;
                sb = (src[(size_t)xs * 4 + 2] + src[(size_t)x * 4 + 2]
                      + src[(size_t)xe * 4 + 2]) / 3;
                if (sr + sg + sb < 21)      /* nothing bright enough to mirror */
                    continue;
                /* Additive, not a blend: what a wet floor shows is the light
                 * coming off the room, and light adds. Blending a dark leg over
                 * an almost-black floor is arithmetically invisible; adding it
                 * is what makes the reflection read. */
                cv_add(c, x, y,
                       (int)((double)sr * g0 + (double)lc[0] * t0),
                       (int)((double)sg * g0 + (double)lc[1] * t0),
                       (int)((double)sb * g0 + (double)lc[2] * t0), 190);
            }
        }
    }
}

static void rv_flecks(Cv *c, const UiModel *m, double wall, double lv)
{
    double t = m->elapsed_sec, w = (double)c->w, h = (double)c->h;
    int    i;

    if (s_paint_step >= 3)
        return;
    for (i = 0; i < RV_FLECK; i++) {
        double a1 = (double)i * 2.399;
        double x  = w * (0.5 + 0.46 * fsind(a1 + t * 0.21));
        double y  = h * (0.26 + 0.54 * (0.5 + 0.5 * fsind(a1 * 1.7 + t * 0.16)));
        double tw = 0.4 + 0.6 * fsind(t * 3.1 + (double)i * 1.9);
        const int *lc = k_rv_laser[i % 5];
        int    al = (int)((10.0 + 26.0 * tw) * (0.4 + 0.8 * lv));

        if (s_paint_step >= 2 && (i & 1))
            continue;
        if (al < 2)
            continue;
        cv_add(c, (int)x, (int)y, 255, 248, 232, al);
        cv_soft(c, x, y, 2.0 + 2.0 * tw, lc[0], lc[1], lc[2], al / 3);
    }
    for (i = 0; i < RV_DUST; i++) {
        double a1 = (double)i * 1.618;
        double x  = w * (0.08 + 0.84 * (0.5 + 0.5 * fsind(a1 * 3.1 + t * 0.09)));
        double y  = wall * (0.10 + 0.86 * (0.5 + 0.5 * fsind(a1 * 1.3 + t * 0.11)));
        double tw = 0.35 + 0.65 * fsind(t * 1.9 + (double)i * 2.7);

        if (s_paint_step >= 2 && (i & 1))
            continue;
        cv_add(c, (int)x, (int)y, 210, 226, 255,
               (int)((5.0 + 14.0 * tw) * (0.4 + 0.8 * lv)));
    }
}

/* Four pools on the floor from the moving heads, drifting with the track, and
 * the coloured air standing over each of them. */
static void rv_pools(Cv *c, const UiModel *m, double wall, double lv)
{
    double t = m->elapsed_sec, w = (double)c->w, h = (double)c->h;
    int    i;

    if (s_paint_step >= 3 || RV_HAZE <= 0.01)
        return;
    double bass = (band_at(m, 0.02) + band_at(m, 0.06)) * 0.5;

    /* One pool per beam, where the beam lands, in that beam's colour. The beams
     * sweep, so the pools travel with them instead of sitting still, and every
     * one of them lifts on the low end - a light pool on a wet floor is the
     * floor answering the bass. */
    for (i = 0; i < 5; i++) {
        const int *lc = k_rv_laser[i];
        double u  = (double)i / 4.0;
        double dr = fsind(t * 0.23 + (double)i * 1.7) * 0.045;
        double x  = w * (0.13 + 0.74 * u + dr);
        /* in the clear strip between the wall and the back rank, which is the
         * only floor a pool can actually be seen on */
        double y  = wall + h * (0.046 + 0.020 * fsind(t * 0.19 + (double)i));
        double rx = w * (0.082 + 0.030 * (double)(i & 1));
        int    a  = (int)((28.0 + 44.0 * lv) * RV_HAZE * RV_POOL_GAIN
                          * (0.80 + 0.50 * bass));

        if (a < 3)
            continue;
        /* the pool, its hot middle, and the air it throws up: a light pool on
         * a glossy floor is brightest at the point the beam lands, so a flat
         * ellipse the same colour all over reads as a decal */
        rv_pool(c, x, y, rx, h * 0.030, lc[0], lc[1], lc[2], a);
        if (s_paint_step <= 1) {
            /* additive core: what makes it read as light lying on gloss rather
             * than as paint */
            rv_add_ell(c, x, y, rx * 0.58, h * 0.019, lc[0], lc[1], lc[2], a / 2);
            rv_add_ell(c, x, y, rx * 0.20, h * 0.009, 255, 250, 236, a / 3);
        }
        cv_ell_soft(c, x, y - h * 0.120, w * 0.058, h * 0.100,
                    lc[0], lc[1], lc[2], a / 4);
    }
    /* the rig's two fixed lamps, not the moving beams: white pools, so the
     * floor has one place where the light is not coloured */
    if (s_paint_step <= 1 && RV_POOL_GAIN > 0.01) {
        int wa = (int)((20.0 + 26.0 * lv) * RV_POOL_GAIN);

        rv_add_ell(c, w * 0.335, wall + h * 0.058, w * 0.070, h * 0.018,
                   214, 228, 255, wa);
        rv_add_ell(c, w * 0.665, wall + h * 0.058, w * 0.070, h * 0.018,
                   214, 228, 255, wa);
    }
}

typedef struct {
    Kit k;
    int alt_r, alt_g, alt_b;   /* trim, stripe, number panel */
    int leg_r, leg_g, leg_b;   /* trousers */
    int look;                  /* 0 tee 1 vest 2 crop 3 hoodie 4 jersey 5 open */
    int cut;                   /* 0 short 1 bun 2 cap 3 long 4 beanie 5 curls  */
    int acc;                   /* 0 none 1 phones 2 shades 3 band 4 chain      */
} CrowdFit;

/* Six skin tones. The old crowd gave every head the same one, which is the
 * single biggest reason a room full of people read as a texture. */
static void crowd_skin(int idx, int *r, int *g, int *b)
{
    static const int tone[6][3] = {
        { 230, 184, 152 }, { 204, 152, 118 }, { 174, 122,  90 },
        { 140,  94,  68 }, { 108,  72,  52 }, { 244, 212, 188 }
    };
    int i = ((idx % 6) + 6) % 6;

    *r = tone[i][0];
    *g = tone[i][1];
    *b = tone[i][2];
}

/* A head seen from the front or three-quarters.
 *
 * `facing` 2 is square on, 1 is turned a little, and the features slide to the
 * near side by that much - which is the whole difference between a face and a
 * mask painted on a ball. `open` is how far the mouth is, driven by the beat,
 * because a crowd sings the track back at the DJ. */
static void crowd_face(Cv *c, double hx, double hy, double hr, int facing,
                       const CrowdFit *f, int alpha, double open,
                       const Rig *rig)
{
    const Kit *k = &f->k;
    double a   = (double)alpha / 255.0;
    double sxo = facing >= 2 ? 0.0 : hr * 0.26;
    int    sR  = k->skin_r, sG = k->skin_g, sB = k->skin_b;
    int    i;

    /* ---- hair that lives behind the head ---- */
    if (f->cut == 5) {                          /* curls, a cloud around it */
        cv_ell(c, hx, hy - hr * 0.06, hr * 1.24, hr * 1.18,
               k->hair_r, k->hair_g, k->hair_b, alpha);
        for (i = 0; i < 7; i++) {
            double an = (double)i * 0.8976 + hx * 0.017;

            cv_ball(c, hx + fcosd(an) * hr * 1.00,
                    hy - hr * 0.10 + fsind(an) * hr * 0.94, hr * 0.42,
                    k->hair_r, k->hair_g, k->hair_b,
                    clampi(k->hair_r / 2, 0, 255), clampi(k->hair_g / 2, 0, 255),
                    clampi(k->hair_b / 2, 0, 255));
        }
    } else if (f->cut == 3) {                   /* long, falling past the jaw */
        cv_ell(c, hx - hr * 0.92, hy + hr * 0.42, hr * 0.40, hr * 1.14,
               k->hair_r, k->hair_g, k->hair_b, alpha);
        cv_ell(c, hx + hr * 0.92, hy + hr * 0.42, hr * 0.40, hr * 1.14,
               k->hair_r, k->hair_g, k->hair_b, alpha);
    } else if (f->cut == 1) {                   /* a bun, high and behind */
        cv_ball(c, hx, hy - hr * 1.02, hr * 0.40,
                k->hair_r, k->hair_g, k->hair_b,
                clampi(k->hair_r + 24, 0, 255), clampi(k->hair_g + 22, 0, 255),
                clampi(k->hair_b + 26, 0, 255));
    }

    /* ---- the skull, then the jaw under it ---- */
    cv_ball(c, hx, hy, hr, (int)((double)sR * 0.90), (int)((double)sG * 0.90),
            (int)((double)sB * 0.90), clampi(sR + 16, 0, 255),
            clampi(sG + 16, 0, 255), clampi(sB + 18, 0, 255));
    cv_ell(c, hx, hy + hr * 0.34, hr * 0.84, hr * 0.68,
           clampi(sR - 16, 0, 255), clampi(sG - 18, 0, 255),
           clampi(sB - 14, 0, 255), alpha);
    cv_ell_soft(c, hx, hy + hr * 0.82, hr * 0.66, hr * 0.24,
                18, 10, 14, (int)(74 * a));
    /* the cheekbones catch the wall, the eye sockets do not */
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_ell_soft(c, hx + sxo + s2 * hr * 0.44, hy + hr * 0.06,
                    hr * 0.26, hr * 0.24,
                    clampi(sR + 26, 0, 255), clampi(sG + 22, 0, 255),
                    clampi(sB + 24, 0, 255), (int)(46 * a));
    }

    /* ---- hair in front: a cap of it over the brow, and a hairline ---- */
    if (f->cut == 2) {                          /* cap: crown and brim */
        cv_ell(c, hx, hy - hr * 0.60, hr * 1.02, hr * 0.62,
               k->hair_r, k->hair_g, k->hair_b, alpha);
        cv_ell(c, hx + sxo + hr * 0.10, hy - hr * 0.26, hr * 1.06, hr * 0.16,
               clampi(k->hair_r - 12, 0, 255), clampi(k->hair_g - 10, 0, 255),
               clampi(k->hair_b - 6, 0, 255), alpha);
        cv_line(c, hx - hr * 1.00, hy - hr * 0.20, hx + hr * 1.14, hy - hr * 0.20,
                hr * 0.10, 8, 9, 16, (int)(150 * a));
    } else if (f->cut == 4) {                   /* beanie: crown and fold */
        cv_ell(c, hx, hy - hr * 0.56, hr * 1.06, hr * 0.72,
               44, 46, 62, alpha);
        cv_ell(c, hx, hy - hr * 0.36, hr * 1.08, hr * 0.20, 66, 70, 90, alpha);
        cv_line(c, hx - hr * 1.04, hy - hr * 0.44, hx + hr * 1.04, hy - hr * 0.44,
                hr * 0.07, 96, 102, 126, (int)(120 * a));
    } else {
        cv_ell(c, hx, hy - hr * 0.52, hr * 1.00, hr * 0.60,
               k->hair_r, k->hair_g, k->hair_b, alpha);
        cv_line(c, hx - hr * 0.88, hy - hr * 0.22, hx + hr * 0.88, hy - hr * 0.22,
                hr * 0.07, clampi(k->hair_r - 24, 0, 255),
                clampi(k->hair_g - 22, 0, 255), clampi(k->hair_b - 20, 0, 255),
                (int)(120 * a));
    }

    /* ---- brows, eyes, one catchlight each ----
     * The socket carries the eye at this size, not the iris: a single dark
     * almond two pixels across disappears, so the sockets are a wide shadow
     * with a heavy lid line over it, and the catchlight is one dim pixel. */
    cv_ell_soft(c, hx + sxo, hy - hr * 0.07, hr * 0.70, hr * 0.20,
                12, 6, 10, (int)(92 * a));
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;
        double ex = hx + sxo + s2 * hr * 0.34;

        cv_line(c, ex - hr * 0.22, hy - hr * 0.30, ex + hr * 0.22, hy - hr * 0.34,
                hr * 0.17, clampi(k->hair_r / 2, 0, 255),
                clampi(k->hair_g / 2, 0, 255), clampi(k->hair_b / 2, 0, 255),
                (int)(220 * a));
        cv_ell(c, ex, hy - hr * 0.02, hr * 0.19, hr * 0.15, 20, 14, 18, alpha);
        /* the upper lid sits over the eye, and the lower lid catches a line of
         * light. A one-pixel catchlight at this size is a white speck that
         * reads as a glowing eye; a lit lower lid reads as an eye. */
        cv_line(c, ex - hr * 0.19, hy - hr * 0.10, ex + hr * 0.19, hy - hr * 0.11,
                hr * 0.08, 8, 5, 9, (int)(230 * a));
        cv_line(c, ex - hr * 0.15, hy + hr * 0.09, ex + hr * 0.15, hy + hr * 0.08,
                hr * 0.05, clampi(sR + 26, 0, 255), clampi(sG + 24, 0, 255),
                clampi(sB + 24, 0, 255), (int)(130 * a));
    }

    /* ---- nose: a lit ridge, a shadow down one side, two nostrils ---- */
    cv_line(c, hx + sxo - hr * 0.07, hy - hr * 0.10, hx + sxo - hr * 0.05,
            hy + hr * 0.20, hr * 0.09,
            clampi(sR + 12, 0, 255), clampi(sG + 10, 0, 255),
            clampi(sB + 12, 0, 255), (int)(110 * a));
    cv_line(c, hx + sxo + hr * 0.07, hy - hr * 0.08, hx + sxo + hr * 0.09,
            hy + hr * 0.22, hr * 0.10,
            clampi(sR - 56, 0, 255), clampi(sG - 52, 0, 255),
            clampi(sB - 44, 0, 255), (int)(150 * a));
    cv_ell_soft(c, hx + sxo + hr * 0.03, hy + hr * 0.20, hr * 0.15, hr * 0.09,
                clampi(sR + 26, 0, 255), clampi(sG + 22, 0, 255),
                clampi(sB + 22, 0, 255), (int)(76 * a));
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_set(c, (int)(hx + sxo + s2 * hr * 0.15),
               (int)(hy + hr * 0.29), clampi(sR - 86, 0, 255),
               clampi(sG - 76, 0, 255), clampi(sB - 64, 0, 255),
               (int)(190 * a));
    }

    /* ---- the mouth: closed is a line, open is the track ---- */
    {
        double mh = hr * (0.045 + 0.150 * open);
        double my = hy + hr * 0.48;

        cv_ell(c, hx + sxo, my, hr * (0.24 + 0.06 * open), mh,
               46, 18, 24, alpha);
        cv_line(c, hx + sxo - hr * 0.16, my + mh * 0.96,
                hx + sxo + hr * 0.16, my + mh * 0.96, hr * 0.07,
                clampi(sR - 20, 0, 255), clampi(sG - 34, 0, 255),
                clampi(sB - 24, 0, 255), (int)(120 * a));
        if (open > 0.34) {
            cv_line(c, hx + sxo - hr * 0.15, my - mh * 0.72,
                    hx + sxo + hr * 0.15, my - mh * 0.72, hr * 0.07,
                    150, 132, 142, (int)(170 * a));
            cv_ell(c, hx + sxo, my + mh * 0.42, hr * 0.13, mh * 0.30,
                   150, 60, 66, (int)(150 * a));
        }
        cv_line(c, hx + sxo - hr * 0.19, my - mh * 1.02,
                hx + sxo + hr * 0.19, my - mh * 1.04, hr * 0.05,
                clampi(sR - 58, 0, 255), clampi(sG - 62, 0, 255),
                clampi(sB - 50, 0, 255), (int)(130 * a));
    }

    /* ---- the wall's rim down the far edge of the face ---- */
    cv_line(c, hx - hr * 0.92, hy - hr * 0.30, hx - hr * 0.80, hy + hr * 0.52,
            hr * 0.13, rig->fr, rig->fg, rig->fb, (int)(70 * a));

    /* ---- what they are wearing on their head ---- */
    if (f->acc == 2) {                          /* shades: a dark bar, a glint */
        cv_line(c, hx + sxo - hr * 0.58, hy - hr * 0.06,
                hx + sxo + hr * 0.58, hy - hr * 0.09, hr * 0.20,
                10, 11, 18, (int)(235 * a));
        cv_line(c, hx + sxo - hr * 0.50, hy - hr * 0.13,
                hx + sxo - hr * 0.16, hy - hr * 0.14, hr * 0.05,
                230, 238, 255, (int)(150 * a));
        cv_set(c, (int)(hx + sxo + hr * 0.34), (int)(hy - hr * 0.13),
               255, 255, 255, (int)(180 * a));
    }
    if (f->acc == 4) {                          /* a chain, catching the wall */
        cv_line(c, hx - hr * 0.40, hy + hr * 0.96, hx, hy + hr * 1.24,
                hr * 0.07, 214, 220, 240, (int)(150 * a));
        cv_line(c, hx, hy + hr * 1.24, hx + hr * 0.40, hy + hr * 0.96,
                hr * 0.07, 214, 220, 240, (int)(150 * a));
        cv_set(c, (int)hx, (int)(hy + hr * 1.26), 255, 250, 226,
               (int)(210 * a));
    }
}

/* One person in the pit, drawn the way the dancers are drawn.
 *
 * Same kit, same idea: a lit capsule per bone, a torso that narrows at the
 * waist, a cuff at each wrist, shoes instead of pointed ankles. Everyone faces
 * the stage, but not everyone faces it squarely - a third of the pit has
 * turned to a friend, or turned right round to dance at the camera, and those
 * are the ones with a face on them.
 *
 * They are still dark. That is the point: the stage is the light in this room,
 * and a crowd lit like the stage reads as cardboard cut-outs. What sells them
 * at this size is the rim each one picks up from the panel behind them. */
static void crowd_figure(Cv *c, const Pose *p, const Rig *rig, const CrowdFit *f,
                         int alpha, double phase, int facing, int detail)
{
    const Kit *k = &f->k;
    double t = p->th;
    double shy = p->cy - t * 0.95;
    double bp = 0.5 + 0.5 * fsind(phase * 1.3);
    Rig    skin = art_mat(rig, 0.30);
    Rig    cloth = art_mat(rig, 0.18);
    int    bare = (f->look == 1 || f->look == 2);
    /* bare limbs in a dark room are not the same value as a lit face: at full
     * skin they read as white stockings under a black shirt, which is what
     * made half the pit look like it was wearing luminous leggings */
    int    lr = (int)((double)k->skin_r * 0.40);
    int    lg = (int)((double)k->skin_g * 0.37);
    int    lb = (int)((double)k->skin_b * 0.36);
    int    i;

    /* ---- legs: thigh, knee, calf, then a shoe with a sole ---- */
    for (i = 1; i >= 0; i--) {
        double hipx = p->px + (i ? 1.0 : -1.0) * p->hw * 0.55;

        art_limb(c, hipx, p->py - t * 0.12, p->kx[i], p->ky[i],
                 t * 0.88, t * 0.56, f->leg_r, f->leg_g, f->leg_b,
                 alpha, &cloth);
        cv_ball(c, p->kx[i], p->ky[i], t * 0.38, f->leg_r, f->leg_g, f->leg_b,
                clampi(f->leg_r + 16, 0, 255), clampi(f->leg_g + 14, 0, 255),
                clampi(f->leg_b + 20, 0, 255));
        /* a bare calf under shorts is two lines of variety for the price of
         * the material already being here */
        art_limb(c, p->kx[i], p->ky[i], p->ax[i], p->ay[i],
                 t * 0.58, t * 0.27,
                 bare ? lr : f->leg_r, bare ? lg : f->leg_g,
                 bare ? lb : f->leg_b, alpha, &cloth);
        art_limb(c, p->ax[i] - t * 0.12, p->ay[i] - t * 0.14,
                 p->ax[i] + t * 0.52, p->ay[i] - t * 0.02,
                 t * 0.30, t * 0.21, k->shoe_r, k->shoe_g, k->shoe_b, alpha,
                 &cloth);
        if (!detail)
            cv_line(c, p->ax[i] - t * 0.14, p->ay[i] + t * 0.03,
                    p->ax[i] + t * 0.56, p->ay[i] + t * 0.05, t * 0.09,
                    196, 202, 218, (int)((double)alpha * 0.42));
    }

    /* ---- the body ---- */
    art_col_shade(c, shy, p->py + t * 0.32, p->cx, p->px,
                  p->sw * 1.04, p->hw * 1.00, p->hw * 1.10,
                  k->top_r, k->top_g, k->top_b, alpha, &cloth);

    if (bare && !detail) {
        /* shoulders out, and a strap over each of them */
        for (i = 0; i < 2; i++) {
            double s2 = i ? 1.0 : -1.0;

            cv_line(c, p->cx + s2 * p->sw * 0.98, shy + t * 0.06,
                    p->cx + s2 * p->sw * 0.52, shy + t * 0.44,
                    t * 0.42, k->skin_r, k->skin_g, k->skin_b, alpha);
            cv_line(c, p->cx + s2 * p->sw * 0.80, shy + t * 0.14,
                    p->cx + s2 * p->sw * 0.56, shy + t * 0.38,
                    t * 0.16, k->skin_r, k->skin_g, k->skin_b, alpha);
        }
    }
    if (f->look == 2 && !detail) {
        /* a cropped top: a hem across the ribs, then the strip of midriff under
         * it. Drawn narrow and dark - the wide bright band this used to be read
         * as a belt, not as skin. */
        cv_ell(c, p->cx, p->py + t * 0.04, p->hw * 0.84, t * 0.20,
               lr / 2, lg / 2, lb / 2, alpha);
        cv_line(c, p->cx - p->hw * 1.02, p->py - t * 0.30,
                p->cx + p->hw * 1.02, p->py - t * 0.30, t * 0.16,
                10, 11, 20, (int)((double)alpha * 0.62));
        cv_set(c, (int)p->cx, (int)(p->py - t * 0.04),
               clampi(lr - 26, 0, 255), clampi(lg - 24, 0, 255),
               clampi(lb - 20, 0, 255), (int)((double)alpha * 0.75));
    }
    if (f->look == 3 && !detail) {
        /* hoodie: the hood rolled at the neck, two strings, a big pocket */
        cv_ell(c, p->cx, shy + t * 0.04, p->sw * 0.80, t * 0.34,
               34, 36, 56, alpha);
        for (i = 0; i < 2; i++) {
            double s2 = i ? 1.0 : -1.0;

            cv_line(c, p->cx + s2 * p->sw * 0.24, shy + t * 0.20,
                    p->cx + s2 * p->sw * 0.30, shy + t * 1.10, t * 0.09,
                    206, 212, 232, (int)((double)alpha * 0.55));
        }
        cv_line(c, p->cx - p->hw * 0.86, p->py - t * 0.20,
                p->cx + p->hw * 0.86, p->py - t * 0.20, t * 0.10,
                8, 9, 16, (int)((double)alpha * 0.45));
    }
    if (f->look == 4 && !detail) {
        /* jersey: a shoulder stripe and a number panel on the back */
        cv_line(c, p->cx - p->sw * 1.00, shy + t * 0.34,
                p->cx + p->sw * 1.00, shy + t * 0.34, t * 0.22,
                f->alt_r, f->alt_g, f->alt_b, alpha);
        cv_rect(c, (int)(p->cx - p->sw * 0.40), (int)(shy + t * 0.80),
                (int)(p->sw * 0.80), (int)(t * 0.90),
                f->alt_r, f->alt_g, f->alt_b, (int)((double)alpha * 0.72));
        cv_rect(c, (int)(p->cx - p->sw * 0.10), (int)(shy + t * 0.94),
                (int)(p->sw * 0.20), (int)(t * 0.58),
                16, 18, 26, (int)((double)alpha * 0.55));
    }
    if (f->look == 5 && !detail) {
        /* open shirt over a tee: two panels and the gap between them */
        for (i = 0; i < 2; i++) {
            double s2 = i ? 1.0 : -1.0;

            cv_line(c, p->cx + s2 * p->sw * 0.90, shy + t * 0.10,
                    p->cx + s2 * p->hw * 0.70, p->py + t * 0.20,
                    t * 0.46, f->alt_r, f->alt_g, f->alt_b, alpha);
        }
        cv_line(c, p->cx - p->sw * 0.14, shy + t * 0.20,
                p->cx - p->hw * 0.10, p->py + t * 0.10, t * 0.08,
                8, 9, 16, (int)((double)alpha * 0.50));
    }

    /* the collar bunched at the neck, and a spine: the two lines that make a
     * back read as a back (a front gets a throat instead) */
    if (facing >= 1) {
        cv_ell_soft(c, p->cx, shy + t * 0.14, p->sw * 0.40, t * 0.24,
                    12, 10, 16, (int)((double)alpha * 0.45));
    } else {
        cv_ell_soft(c, p->cx, shy + t * 0.10, p->sw * 0.44, t * 0.30,
                    clampi(k->top_r / 2, 0, 255),
                    clampi(k->top_g / 2, 0, 255),
                    clampi(k->top_b / 2, 0, 255),
                    (int)((double)alpha * 0.55));
        if (!detail)
            cv_line(c, p->cx, shy + t * 0.52, p->px, p->py + t * 0.06,
                    t * 0.070, 8, 9, 18, (int)((double)alpha * 0.50));
    }

    /* ---- arms, far one first ---- */
    for (i = 1; i >= 0; i--) {
        double sx = p->cx + (i ? 1.0 : -1.0) * p->sw * 0.86;
        double c0x, c0y, c1x, c1y;

        art_limb(c, sx, shy + t * 0.06, p->ex[i], p->ey[i],
                 t * 0.40, t * 0.30,
                 bare ? lr : k->top_r, bare ? lg : k->top_g,
                 bare ? lb : k->top_b, alpha, &skin);
        cv_ball(c, p->ex[i], p->ey[i], t * 0.23,
                bare ? lr : k->top_r, bare ? lg : k->top_g,
                bare ? lb : k->top_b,
                clampi(k->skin_r + 12, 0, 255), clampi(k->skin_g + 14, 0, 255),
                clampi(k->skin_b + 16, 0, 255));
        art_limb(c, p->ex[i], p->ey[i], p->wx[i], p->wy[i],
                 t * 0.30, t * 0.22, k->skin_r, k->skin_g, k->skin_b, alpha,
                 &skin);
        /* a cuff at the wrist: one band stops an arm being a tube */
        lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.76, &c0x, &c0y);
        lerp2(p->ex[i], p->ey[i], p->wx[i], p->wy[i], 0.90, &c1x, &c1y);
        if (!detail)
            art_limb(c, c0x, c0y, c1x, c1y, t * 0.245, t * 0.225,
                     k->top_r, k->top_g, k->top_b, alpha, &cloth);
        /* a band on the near wrist once in a while */
        if (f->acc == 3 && i == 0 && !detail) {
            cv_line(c, c0x, c0y, c1x, c1y, t * 0.30,
                    f->alt_r, f->alt_g, f->alt_b, (int)((double)alpha * 0.9));
        }
        /* the hand: a palm and a thumb, which at this size is the whole hand */
        cv_ball(c, p->wx[i], p->wy[i], t * 0.22, k->skin_r, k->skin_g, k->skin_b,
                clampi(k->skin_r + 18, 0, 255), clampi(k->skin_g + 18, 0, 255),
                clampi(k->skin_b + 20, 0, 255));
        if (!detail)
            cv_ball(c, p->wx[i] + (i ? -1.0 : 1.0) * t * 0.15,
                    p->wy[i] + t * 0.10, t * 0.10,
                    k->skin_r, k->skin_g, k->skin_b,
                    clampi(k->skin_r + 8, 0, 255),
                    clampi(k->skin_g + 8, 0, 255),
                    clampi(k->skin_b + 10, 0, 255));
    }

    /* ---- neck, then the head ---- */
    art_limb(c, p->nx, shy + t * 0.10, p->hx, p->hy + p->hr * 0.56,
             t * 0.26, t * 0.30, k->skin_r, k->skin_g, k->skin_b, alpha, &skin);

    if (facing >= 1) {
        crowd_face(c, p->hx, p->hy, p->hr, facing, f, alpha, bp, rig);
    } else {
        cv_ball(c, p->hx, p->hy, p->hr, k->skin_r, k->skin_g, k->skin_b,
                clampi(k->skin_r + 24, 0, 255), clampi(k->skin_g + 26, 0, 255),
                clampi(k->skin_b + 28, 0, 255));
        /* hair covers nearly all of a head seen from behind, so it is the shell
         * that carries the shape; the skull underneath only shows at the nape */
        cv_ell(c, p->hx, p->hy - p->hr * 0.04, p->hr * 1.05, p->hr * 1.05,
               k->hair_r, k->hair_g, k->hair_b, alpha);
        cv_ell_soft(c, p->hx - p->hr * 0.30, p->hy - p->hr * 0.54,
                    p->hr * 0.46, p->hr * 0.24, 150, 186, 230,
                    (int)((double)alpha * 0.20));
        for (i = 0; i < (detail ? 0 : 2); i++)
            cv_ell(c, p->hx + (i ? p->hr * 0.94 : -p->hr * 0.94),
                   p->hy + p->hr * 0.14, p->hr * 0.11, p->hr * 0.17,
                   clampi(k->skin_r - 26, 0, 255), clampi(k->skin_g - 24, 0, 255),
                   clampi(k->skin_b - 20, 0, 255), alpha);

        /* ---- the cut makes the person ---- */
        switch (f->cut) {
        case 0:                                 /* short, close to the skull */
            cv_ell(c, p->hx, p->hy - p->hr * 0.34, p->hr * 1.00, p->hr * 0.80,
                   clampi(k->hair_r - 10, 0, 255), clampi(k->hair_g - 10, 0, 255),
                   clampi(k->hair_b - 8, 0, 255), alpha);
            break;
        case 1:                                 /* bun */
            cv_ell(c, p->hx, p->hy - p->hr * 1.04, p->hr * 0.38, p->hr * 0.34,
                   k->hair_r, k->hair_g, k->hair_b, alpha);
            break;
        case 2:                                 /* cap: flat crown, dark band */
            cv_ell(c, p->hx, p->hy - p->hr * 0.38, p->hr * 1.00, p->hr * 0.76,
                   k->top_r, k->top_g, k->top_b, alpha);
            if (!detail)
                cv_line(c, p->hx - p->hr * 0.98, p->hy - p->hr * 0.06,
                        p->hx + p->hr * 0.98, p->hy - p->hr * 0.06,
                        p->hr * 0.24, 8, 9, 16, (int)((double)alpha * 0.55));
            break;
        case 3:                                 /* long, past the shoulders */
            cv_ell(c, p->hx - p->hr * 0.78, p->hy + p->hr * 0.62,
                   p->hr * 0.32, p->hr * 0.88,
                   k->hair_r, k->hair_g, k->hair_b, alpha);
            cv_ell(c, p->hx + p->hr * 0.78, p->hy + p->hr * 0.62,
                   p->hr * 0.32, p->hr * 0.88,
                   k->hair_r, k->hair_g, k->hair_b, alpha);
            break;
        case 4:                                 /* beanie with a fold */
            cv_ell(c, p->hx, p->hy - p->hr * 0.44, p->hr * 1.02, p->hr * 0.82,
                   44, 46, 62, alpha);
            cv_ell(c, p->hx, p->hy - p->hr * 0.06, p->hr * 1.04, p->hr * 0.22,
                   66, 70, 90, alpha);
            break;
        default:                                /* curls */
            cv_ell(c, p->hx, p->hy - p->hr * 0.10, p->hr * 1.22, p->hr * 1.14,
                   k->hair_r, k->hair_g, k->hair_b, alpha);
            if (!detail)
                cv_ball(c, p->hx, p->hy - p->hr * 0.76, p->hr * 0.52,
                        k->hair_r, k->hair_g, k->hair_b,
                        clampi(k->hair_r / 2, 0, 255),
                        clampi(k->hair_g / 2, 0, 255),
                        clampi(k->hair_b / 2, 0, 255));
            break;
        }
        /* headphones, worn round the neck where you see the band from behind */
        if (f->acc == 1 && !detail) {
            cv_line(c, p->hx - p->hr * 0.96, p->hy + p->hr * 1.16,
                    p->hx + p->hr * 0.96, p->hy + p->hr * 1.16, p->hr * 0.20,
                    20, 22, 32, alpha);
            for (i = 0; i < 2; i++)
                cv_ball(c, p->hx + (i ? p->hr * 1.00 : -p->hr * 1.00),
                        p->hy + p->hr * 1.14, p->hr * 0.30, 34, 36, 50,
                        120, 132, 170);
        }
    }

    /* ---- the light they are standing in ----
     * Three passes, the same three every lit figure in a game gets: a shadow
     * crescent on the side away from the room, a coloured rim from the nearest
     * beam, and an ambient wash on the open side. The rim used to be a fixed
     * wall tint on two short shoulder edges; it now takes the colour of the
     * laser over that person's head, which is what makes a pit read as lit by a
     * rig rather than by a rectangle behind it. */
    cv_ell_soft(c, p->cx + p->sw * 0.44, shy + t * 0.66, p->sw * 0.74,
                t * 1.10, 3, 4, 11, (int)((double)alpha * 0.30));
    if (rv_rim_a > 0.01) {
        int ar = (int)((double)alpha * 0.42 * rv_rim_a);

        /* one edge only, on the side the pit's light comes from: a rim on both
         * shoulders is an outline, and an outline is what a sticker has */
        cv_line(c, p->cx - p->sw * 0.94, shy + t * 0.02,
                p->cx - p->sw * 0.58, shy + t * 0.22,
                t * 0.075, rv_rim_r, rv_rim_g, rv_rim_b, ar);
        cv_line(c, p->cx - p->sw * 0.90, shy + t * 0.60,
                p->cx - p->sw * 0.52, shy + t * 0.46,
                t * 0.055, rv_rim_r, rv_rim_g, rv_rim_b, ar / 2);
        if (!detail)
            cv_ell_soft(c, p->hx - p->hr * 0.58, p->hy - p->hr * 0.30,
                        p->hr * 0.46, p->hr * 0.40, rv_rim_r, rv_rim_g,
                        rv_rim_b, (int)((double)alpha * 0.20 * rv_rim_a));
    }
}

/* One person in the pit.
 *
 * Twelve moves, dealt out across the ranks so no two neighbours are doing the
 * same thing: both arms up and pumping, one arm up, a phone held high, arms out
 * and waving, clapping overhead, a fist punched up, a hand on each neighbour's
 * shoulder, a drink raised, head down and hair flying, a jump with the knees
 * tucked, both hands pushing the air at the decks, and arms folded with the
 * shoulders going.
 *
 * The whole pit moves as one body rather than forty private sine waves. A slow
 * wave crosses it sideways (the lean), the downbeat arrives a fraction later at
 * each end of the room (the surge), and the loud parts of the track lift
 * everyone on it. A room that breathes together is a club; a room on its own
 * phase is a screensaver. */
static void rave_crowd_person(Cv *c, const UiModel *m, double cx, double ground,
                              double H, double phase, int alpha, int variant,
                              int facing, const Rig *rig, const Kit *base,
                              int detail, int slot)
{
    Pose     p;
    CrowdFit f;
    double   t    = m->elapsed_sec;
    double   w    = c->w > 0 ? (double)c->w : 1.0;
    double   u    = cx / w;
    double   lv   = (double)m->vis_level;
    double   en   = 0.32 + 0.68 * lv;             /* how much anyone moves */
    double   bp   = beat_shift(m, 0.035 * u);     /* the surge crosses the pit */
    double   pit  = fsind(t * 1.85 - u * 5.6);    /* one wave, side to side */
    double   sway = fsind(phase * 0.62) * H * 0.030 + pit * H * 0.028 * en;
    double   lean = pit * H * 0.022 * en;
        double air  = (variant == 9) ? 0.55 * bp + 0.45 * fabs(fsind(t * 1.9 + u * 2.0))
                                   : (variant == 10 ? 0.35 * bp : 0.0);
    /* the low end lifts the whole pit: a bass hit is everyone off the floor,
     * not just the one dancer whose move happens to be a jump */
    double bass = (band_at(m, 0.02) + band_at(m, 0.06)) * 0.5;
    double hop  = (0.24 * fabs(sin(phase * 0.8)) + 0.76 * bp) * H * 0.080 * en
                  * (0.70 + 0.70 * bass)
                  + air * H * 0.070;
    double   px   = cx + sway;
    double   wave = fsind(t * 2.3 + u * 6.0);     /* the ripple over raised arms */
    int      hs   = (int)(fmod(phase * 7.31, 1.0) * 1024.0);

    pose_default(&p, px, ground - hop, H);
    /* a crowd head is a touch smaller than a dancer's: at this size the full
     * dance proportion reads as a bobble-head */
    p.hr = H * 0.064;

    /* ---- the build -------------------------------------------------------
     * Nobody in a real pit is the same width, and a row of identical
     * silhouettes is the thing that reads as a crowd of clones. `build` widens
     * the shoulders and hips, `tall` changes the head and the carriage, and
     * both come from the same hash the wardrobe does, so they are stable for a
     * person all night. */
    {
        double build = 0.90 + 0.22 * (double)((hs >> 9) & 7) / 7.0;
        double tall  = 0.97 + 0.05 * (double)((hs >> 6) & 3) / 3.0;

        p.sw *= build;
        p.hw *= build * 1.02;
        p.th *= 0.94 + 0.12 * build;
        p.hr *= tall * (0.96 + 0.08 * build);
    }

    /* ---- wardrobe: six tops, six skins, six cuts, a few accessories ---- */
    {
        static const int tops[6][3] = {
            { 34, 38, 62 }, { 66, 32, 46 }, { 26, 52, 56 },
            { 54, 46, 30 }, { 28, 30, 46 }, { 44, 26, 38 }
        };
        static const int alts[6][3] = {
            { 176, 196, 255 }, { 255, 126, 158 }, { 120, 232, 220 },
            { 244, 206, 118 }, { 150, 160, 240 }, { 226, 146, 210 }
        };
        int ti = (hs >> 2) % 6;

        f.k    = *base;
        f.look = (hs + variant * 3) % 6;
        f.cut  = (hs >> 3) % 6;
        f.acc  = (hs >> 6) % 8;      /* 0..7 so shades and phones stay rare */
        crowd_skin((hs >> 1) % 6, &f.k.skin_r, &f.k.skin_g, &f.k.skin_b);
        f.k.top_r = tops[ti][0];
        f.k.top_g = tops[ti][1];
        f.k.top_b = tops[ti][2];
        f.alt_r   = alts[(ti + 2) % 6][0];
        f.alt_g   = alts[(ti + 2) % 6][1];
        f.alt_b   = alts[(ti + 2) % 6][2];
        f.leg_r   = 16 + (hs % 3) * 5;
        f.leg_g   = 16 + ((hs >> 2) % 3) * 5;
        f.leg_b   = 26 + ((hs >> 4) % 4) * 6;
        f.k.hair_r = clampi(base->hair_r + (hs % 40) - 10, 0, 255);
        f.k.hair_g = clampi(base->hair_g + ((hs >> 3) % 32) - 8, 0, 255);
        f.k.hair_b = clampi(base->hair_b + ((hs >> 5) % 44) - 10, 0, 255);
    }

    /* the head nods on the beat, and the whole body leans with the pit */
    p.cx += lean * 0.45;
    p.nx += lean * 0.70;
    p.hx += lean;
    p.hy += bp * H * 0.016 - fsind(phase * 0.8) * H * 0.004;

    switch (variant) {
    case 0:                                    /* both arms up, pumping */
    {
        double lift = bp * H * 0.050 + wave * H * 0.012;

        pose_arms(&p,
                  px - H * 0.195, p.cy - H * 0.020,
                  px - H * 0.185 + lean, p.hy - H * 0.245 - lift,
                  px + H * 0.195, p.cy - H * 0.020,
                  px + H * 0.185 + lean, p.hy - H * 0.300 - lift);
        break;
    }
    case 1:                                    /* one arm up, pointing */
        pose_arms(&p,
                  px - H * 0.190, p.cy - H * 0.010,
                  px - H * 0.176, p.hy - H * 0.286 - bp * H * 0.044 + lean,
                  px + H * 0.150, p.cy + H * 0.140,
                  px + H * 0.120, p.cy + H * 0.330 + fsind(phase) * H * 0.020);
        break;
    case 2:                                    /* phone held high */
        pose_arms(&p,
                  px - H * 0.155, p.cy + H * 0.100,
                  px - H * 0.125, p.cy + H * 0.260,
                  px + H * 0.160, p.cy - H * 0.060,
                  px + H * 0.120 + lean, p.hy - H * 0.320
                                     + fsind(phase * 1.7) * H * 0.030);
        break;
    case 3:                                    /* arms out, waving */
    {
        double wv = fsind(phase * 1.6) * H * 0.050 + wave * H * 0.016;

        pose_arms(&p,
                  px - H * 0.235, p.cy + H * 0.020,
                  px - H * 0.330, p.cy - H * 0.090 + wv,
                  px + H * 0.235, p.cy + H * 0.020,
                  px + H * 0.330, p.cy - H * 0.110 - wv);
        break;
    }
    case 4:                                    /* clapping, overhead */
    {
        /* hands meet just above the head, elbows stay near the shoulders: the
         * old arch made a triangle over the skull that read as a roof */
        double gap = H * (0.008 + 0.026 * (1.0 - bp));
        double up  = H * 0.105 + bp * H * 0.030;

        pose_arms(&p,
                  px - H * 0.185, p.cy - H * 0.045,
                  px - gap, p.hy - up,
                  px + H * 0.185, p.cy - H * 0.045,
                  px + gap, p.hy - up);
        break;
    }
    case 5:                                    /* fist punch, up on the beat */
        pose_arms(&p,
                  px - H * 0.196, p.cy - H * 0.030,
                  px - H * 0.150 + lean, p.hy - H * 0.330 - bp * H * 0.080,
                  px + H * 0.150, p.cy + H * 0.150,
                  px + H * 0.110, p.cy + H * 0.055);
        break;
    case 6:                                    /* hand on each neighbour */
        pose_arms(&p,
                  px - H * 0.240, p.cy + H * 0.010,
                  px - H * 0.400, p.cy - H * 0.080 + wave * H * 0.030,
                  px + H * 0.240, p.cy + H * 0.010,
                  px + H * 0.400, p.cy - H * 0.070 - wave * H * 0.030);
        break;
    case 7:                                    /* a drink, raised */
        pose_arms(&p,
                  px - H * 0.170, p.cy + H * 0.120,
                  px - H * 0.140, p.cy + H * 0.300,
                  px + H * 0.150, p.cy - H * 0.070,
                  px + H * 0.108 + lean, p.hy - H * 0.300 - bp * H * 0.030);
        break;
    case 8:                                    /* head down, hair flying */
        p.hy += H * 0.062;
        p.hx += H * 0.030;
        pose_arms(&p,
                  px - H * 0.200, p.cy + H * 0.060,
                  px - H * 0.170, p.cy + H * 0.290,
                  px + H * 0.200, p.cy + H * 0.060,
                  px + H * 0.170, p.cy + H * 0.290);
        break;
    case 9:                                    /* up, knees tucked */
        pose_arms(&p,
                  px - H * 0.200, p.cy - H * 0.080,
                  px - H * 0.250, p.hy - H * 0.200 + lean,
                  px + H * 0.200, p.cy - H * 0.080,
                  px + H * 0.250, p.hy - H * 0.180 + lean);
        break;
    case 10:                                   /* pushing the air at the decks */
        pose_arms(&p,
                  px - H * 0.150, p.cy - H * 0.110,
                  px - H * 0.100 + lean, p.cy - H * 0.240 - bp * H * 0.050,
                  px + H * 0.150, p.cy - H * 0.110,
                  px + H * 0.100 + lean, p.cy - H * 0.250 - bp * H * 0.050);
        break;
    default:                                   /* arms folded, shoulders going */
    {
        double sh = bp * H * 0.028;

        pose_arms(&p,
                  px - H * 0.185, p.cy + H * 0.030 + sh,
                  px + H * 0.075, p.cy + H * 0.075 + sh,
                  px + H * 0.185, p.cy + H * 0.030 + sh,
                  px - H * 0.075, p.cy + H * 0.105 + sh);
        break;
    }
    }

    if (variant == 9) {
        pose_legs(&p,
                  px - H * 0.105, ground - hop - H * 0.330,
                  px - H * 0.130, ground - hop - H * 0.120,
                  px + H * 0.105, ground - hop - H * 0.330,
                  px + H * 0.130, ground - hop - H * 0.120);
    } else if (variant == 8) {
        pose_legs(&p,
                  px - H * 0.086, ground - hop - H * 0.245,
                  px - H * 0.128 - sway * 0.30, ground - hop,
                  px + H * 0.086, ground - hop - H * 0.245,
                  px + H * 0.128 - sway * 0.30, ground - hop);
    } else {
        pose_legs(&p,
                  px - H * 0.072, ground - hop - H * (0.250 + 0.020 * bp),
                  px - H * 0.084 - sway * 0.30, ground - hop,
                  px + H * 0.072, ground - hop - H * (0.250 + 0.020 * bp),
                  px + H * 0.084 - sway * 0.30, ground - hop);
    }

    /* the panel's haze behind them, so nobody is pasted onto the floor */
    cv_soft(c, px, p.cy - H * 0.10, H * 0.34, rig->fr, rig->fg, rig->fb,
            (int)((10.0 + 22.0 * lv) * (double)alpha / 255.0));

    /* the arms ease toward whatever the current move asks for, which is what
     * keeps a change of move from snapping */
    rv_ease_arms(&p, slot);

    /* the contact shadow first, so it sits under the figure and not over it */
    rv_contact(c, px, ground + H * 0.012, H * 0.20,
               (int)(104.0 * (double)alpha / 255.0));

    /* the rim follows the beam over this part of the pit, and lifts with the
     * track: a quiet room has dim rims, a loud one has coloured edges */
    rv_rim_for(u * 0.8 + 0.1);
    /* the rim is the nearest beam hitting the edge of a body, so it is
     * strongest in a loud room and gone in a quiet one */
    rv_rim_a = RV_RIM * (0.26 + 0.58 * lv);

    crowd_figure(c, &p, rig, &f, alpha, phase, facing, detail);

    /* a glow stick in one hand for every third or fourth person: the thing
     * that puts real colour into a pit of dark bodies */
    if (variant == 0 || variant == 5) {
        static const int gcol[4][3] = { { 90, 240, 255 }, { 255, 108, 200 },
                                        { 176, 255, 120 }, { 255, 196, 108 } };
        int    gi = (hs >> 4) & 3;

        if (gi != 1) {
            int    ai = variant == 5 ? 0 : 1;
            double gx = p.wx[ai], gy2 = p.wy[ai];

            cv_line(c, gx, gy2, gx + H * 0.020, gy2 - H * 0.098, H * 0.011,
                    gcol[gi][0], gcol[gi][1], gcol[gi][2], 235);
            cv_line(c, gx, gy2, gx + H * 0.020, gy2 - H * 0.098, H * 0.004,
                    250, 250, 255, 200);
            cv_soft(c, gx + H * 0.020, gy2 - H * 0.098, H * 0.055,
                    gcol[gi][0], gcol[gi][1], gcol[gi][2], 54);
        }
    }

    /* the drink: a cup with a lit rim, which is the cheapest prop in the room */
    if (variant == 7) {
        double cxp = p.wx[1], cyp = p.wy[1];
        double a   = (double)alpha / 255.0;
        double cu  = H * 0.028;

        cv_line(c, cxp - cu, cyp - H * 0.052, cxp - cu * 0.7, cyp + H * 0.010,
                H * 0.008, 208, 216, 236, (int)(210 * a));
        cv_line(c, cxp + cu, cyp - H * 0.052, cxp + cu * 0.7, cyp + H * 0.010,
                H * 0.008, 208, 216, 236, (int)(210 * a));
        cv_line(c, cxp - cu * 0.74, cyp + H * 0.010, cxp + cu * 0.74,
                cyp + H * 0.010, H * 0.008, 190, 198, 220, (int)(200 * a));
        cv_ell(c, cxp, cyp - H * 0.050, cu, H * 0.008,
               246, 250, 255, (int)(230 * a));
        cv_line(c, cxp - cu * 0.8, cyp - H * 0.036, cxp + cu * 0.8,
                cyp - H * 0.036, H * 0.010, 214, 128, 96, (int)(190 * a));
        cv_soft(c, cxp, cyp - H * 0.055, H * 0.040, 255, 214, 160,
                (int)(30 * a));
    }

    if (variant == 2) {
        double hxp = p.wx[1], hyp = p.wy[1];
        double flick = 0.82 + 0.18 * fsind(phase * 2.3);
        double a = (double)alpha / 255.0;
        int    i;

        /* the phone: a cold spill on the faces around it, a dark body, then a
         * screen with a picture on it rather than a flat white slab */
        cv_soft(c, hxp, hyp, H * 0.26, 150, 205, 255, (int)(40 * flick * a));
        cv_rect(c, (int)(hxp - H * 0.040), (int)(hyp - H * 0.062),
                (int)(H * 0.080), (int)(H * 0.118), 12, 14, 22,
                (int)(232 * a));
        cv_rect(c, (int)(hxp - H * 0.033), (int)(hyp - H * 0.054),
                (int)(H * 0.066), (int)(H * 0.100), 210, 236, 255,
                (int)(215 * flick * a));
        for (i = 0; i < 3; i++) {
            double yy = hyp - H * 0.050 + (double)i * H * 0.032;

            cv_rect(c, (int)(hxp - H * 0.029), (int)yy,
                    (int)(H * 0.058), (int)(H * 0.014),
                    (int)(96 + 60 * (double)(i % 2)), (int)(150 + 40 * (double)i),
                    255, (int)(190 * flick * a));
        }
        cv_line(c, hxp - H * 0.030, hyp - H * 0.056, hxp + H * 0.030,
                hyp - H * 0.056, H * 0.008, 255, 255, 255, (int)(200 * a));
        /* the hand wrapped around the bottom of it */
        cv_ball(c, hxp - H * 0.014, hyp + H * 0.048, H * 0.024,
                f.k.skin_r, f.k.skin_g, f.k.skin_b,
                clampi(f.k.skin_r + 20, 0, 255), clampi(f.k.skin_g + 20, 0, 255),
                clampi(f.k.skin_b + 22, 0, 255));
        cv_ball(c, hxp + H * 0.016, hyp + H * 0.050, H * 0.022,
                f.k.skin_r, f.k.skin_g, f.k.skin_b,
                clampi(f.k.skin_r + 12, 0, 255), clampi(f.k.skin_g + 12, 0, 255),
                clampi(f.k.skin_b + 14, 0, 255));
    }
}

/* Two or three people right against the lens.
 *
 * They never move much and they cover almost nothing, but a pit with nobody
 * between it and the camera is a diorama: this is the cheapest depth in the
 * scene and the reason the front rank now has something behind it. Out of
 * focus, near black, lit only where the wall catches a shoulder. */
static void rave_near_pit(Cv *c, const UiModel *m, double lv, double shx)
{
    double t  = m->elapsed_sec;
    double w  = (double)c->w, h = (double)c->h;
    double bp = beat_pulse(m);
    int    i;

    for (i = 0; i < RV_NEAR_PIT; i++) {
        double x  = w * (i == 0 ? 0.105 : (i == 1 ? 0.885 : 0.685)) + shx;
        double H  = h * (i == 2 ? 0.200 : 0.235);
        double gy = h * 1.010;
        double sway = fsind(t * 1.5 + (double)i * 2.1) * w * 0.004;
        double bob = bp * h * 0.010;

        /* the shoulders, one mass: no face, no arms, just the back of someone
         * standing too close */
        cv_ell(c, x + sway, gy - H * 0.34 + bob, H * 0.30, H * 0.34,
               12, 12, 18, 255);
        cv_ell(c, x + sway, gy - H * 0.72 + bob, H * 0.13, H * 0.14,
               10, 10, 15, 255);
        cv_ell(c, x + sway, gy - H * 0.84 + bob, H * 0.126, H * 0.120,
               9, 9, 14, 255);
        /* the wall catching one edge of them */
        cv_line(c, x + sway - H * 0.29, gy - H * 0.40 + bob,
                x + sway - H * 0.22, gy - H * 0.62 + bob, h * 0.006,
                70, 88, 140, (int)(40 + 26 * lv));
        cv_line(c, x + sway + H * 0.10, gy - H * 0.88 + bob,
                x + sway + H * 0.12, gy - H * 0.80 + bob, h * 0.005,
                96, 108, 150, (int)(34 + 24 * lv));
    }
}

/* The DJ, seen from behind and close to the camera.
 *
 * A hoodie is a shaded column with a shoulder bar over it, the hood bunched at
 * the neck, one arm down onto the platter and one up on the headphone cup. The
 * head turns slightly with the pump, which is the difference between a statue
 * and someone playing. */
/* The DJ, seen from behind and close to the camera.
 *
 * Rebuilt as a body rather than a mascot. The old one was a head the size of a
 * melon on a long pale neck, a poncho for a jacket and two glowing rings where
 * the headphones should be. This one has a short neck, a head with a hairline,
 * headphones that sit on the skull, a hoodie with a hood rolled at the collar,
 * sleeves with ribbed cuffs, and two arms that reach out to the decks. The
 * hands are painted after the booth, so they land on the records. */
static void rave_dj(Cv *c, const UiModel *m, const Rig *rig)
{
    double t   = m->elapsed_sec;
    double w   = (double)c->w, h = (double)c->h;
    double bp  = beat_pulse(m);
    double lv  = (double)m->vis_level;
    double dx  = w * 0.500;
    double shy = h * (0.742 + 0.004 * bp);          /* shoulder line */
    double hr  = h * 0.049;                          /* head radius */
    double hy  = shy - h * (0.060 + 0.005 * bp);     /* short neck under it */
    double sway = fsind(t * 1.6) * w * 0.004;
    double xl  = dx - h * 0.086 + sway;
    double xr  = dx + h * 0.086 + sway;
    double ey  = shy + h * 0.072;                    /* elbow line */
    Rig    cloth = art_mat(rig, 0.26);
    Rig    skin  = art_mat(rig, 0.40);
    Kit    k = { 176, 126, 102, 52, 56, 78, 30, 30, 42,
                 206, 212, 230, 34, 25, 26 };
    int    i;

    /* ---- the torso -------------------------------------------------------
     * He is working the decks between himself and us, so he faces us. This is
     * the front of him: a zip down the middle, two slant pockets, a badge.
     * The old build drew the back of a hoodie - a yoke, a seam down the spine,
     * a nape, a bun - and then reached his hands forward over a booth in front
     * of him, which is the contradiction that read as facing the wrong way. */
    art_col_shade(c, shy - h * 0.004, h * 1.02, dx + sway, dx + sway * 1.3,
                  h * 0.096, h * 0.088, h * 0.116, 52, 56, 78, 255, &cloth);
    /* the chest, lit by the wall he is standing in front of */
    art_col_shade(c, shy + h * 0.014, shy + h * 0.160, dx + sway, dx + sway,
                  h * 0.086, h * 0.090, h * 0.086, 58, 63, 88, 110, &cloth);
    /* the zip, its teeth, and the pull at the throat */
    cv_line(c, dx + sway, shy + h * 0.026, dx + sway, h * 1.00,
            h * 0.0045, 20, 22, 34, 215);
    for (i = 0; i < 15; i++) {
        double yz = shy + h * (0.036 + 0.044 * (double)i);

        cv_line(c, dx + sway - h * 0.0045, yz, dx + sway + h * 0.0045, yz,
                h * 0.0018, 156, 162, 182, 95);
    }
    cv_ell(c, dx + sway, shy + h * 0.030, h * 0.007, h * 0.011,
           180, 186, 204, 235);
    /* the pockets, angled the way a hoodie's are, and cut off by the booth */
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_line(c, dx + sway + s2 * h * 0.024, h * 0.902,
                dx + sway + s2 * h * 0.078, h * 0.956,
                h * 0.004, 26, 28, 44, 150);
        cv_line(c, dx + sway + s2 * h * 0.078, h * 0.956,
                dx + sway + s2 * h * 0.074, h * 0.996,
                h * 0.004, 26, 28, 44, 150);
    }
    /* a badge on the chest, answering the wall */
    cv_ell(c, dx + sway - h * 0.048, shy + h * 0.066, h * 0.011, h * 0.011,
           22, 24, 38, 255);
    cv_line(c, dx + sway - h * 0.055, shy + h * 0.066,
            dx + sway - h * 0.041, shy + h * 0.066, h * 0.0035,
           rig->fr, rig->fg, rig->fb, 210);

    /* ---- the collar: the hood bunched behind the shoulders, where you see it
     * from the front, and a ribbed V at the throat ---- */
    cv_ell(c, dx + sway, shy - h * 0.016, h * 0.074, h * 0.021, 62, 68, 92, 255);
    cv_ell(c, dx + sway, shy - h * 0.020, h * 0.062, h * 0.015, 40, 44, 62, 255);
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_line(c, dx + sway + s2 * h * 0.007, shy + h * 0.034,
                dx + sway + s2 * h * 0.052, shy - h * 0.002,
                h * 0.011, 70, 76, 104, 255);
        cv_line(c, dx + sway + s2 * h * 0.014, shy + h * 0.030,
                dx + sway + s2 * h * 0.050, shy + h * 0.002,
                h * 0.004, 108, 114, 146, 150);
    }
    cv_ell_soft(c, dx + sway, shy + h * 0.012, h * 0.048, h * 0.012,
                8, 9, 16, 140);

    /* ---- sleeves: shoulder, elbow, then out to the deck ---- */
    for (i = 0; i < 2; i++) {
        double sx = i ? xr : xl;
        double ex = dx + (i ? h * 0.122 : -h * 0.122) + sway;
        double wx = w * (i ? 0.600 : 0.400);

        cv_ball(c, sx, shy + h * 0.008, h * 0.019, 52, 56, 78, 74, 84, 116);
        art_limb(c, sx, shy + h * 0.010, ex, ey, h * 0.032, h * 0.028,
                 44, 48, 68, 255, &cloth);
        cv_ball(c, ex, ey, h * 0.027, 44, 48, 68, 66, 76, 108);
        art_limb(c, ex, ey, wx, h * 0.902, h * 0.028, h * 0.022,
                 44, 48, 68, 255, &cloth);
        /* a ribbed cuff at the wrist, which is also where the hand starts */
        cv_line(c, wx - h * 0.008, h * 0.892, wx + h * 0.008, h * 0.898,
                h * 0.011, 186, 194, 218, 180);
        cv_line(c, wx - h * 0.007, h * 0.898, wx + h * 0.007, h * 0.904,
                h * 0.004, 210, 218, 238, 120);
    }

    /* ---- his rim ---------------------------------------------------------
     * He is the one figure in the room close enough to carry a full rim: down
     * both shoulders, and a hot line along the top of the skull where the
     * spotlight strikes it. That edge is what lifts him off the wall behind. */
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_line(c, dx + sway + s2 * h * 0.094, shy + h * 0.008,
                dx + sway + s2 * h * 0.086, shy + h * 0.070,
                h * 0.007, 150, 198, 255, (int)(70 + 70 * lv));
        cv_line(c, dx + sway + s2 * h * 0.070, shy + h * 0.150,
                dx + sway + s2 * h * 0.078, shy + h * 0.096,
                h * 0.004, 190, 220, 255, (int)(40 + 50 * lv));
    }
    cv_ell_soft(c, dx + sway - hr * 0.30, hy - hr * 0.92, hr * 0.66, hr * 0.22,
                255, 246, 226, (int)(70 + 60 * lv));

    /* ---- neck, head, hair, headphones ---- */
    /* trapezius first, so the neck is not a stick pushed into the shoulders */
    for (i = 0; i < 2; i++)
        art_limb(c, dx + sway, shy + h * 0.004,
                 dx + sway + (i ? h * 0.046 : -h * 0.046), shy + h * 0.022,
                 h * 0.014, h * 0.011, 52, 56, 78, 255, &cloth);
    /* a short, shaded neck: the old one was a pale column half a head long,
     * which is what made him read as a lollipop */
    art_limb(c, dx + sway, shy + h * 0.004, dx + sway, hy + hr * 0.84,
             h * 0.021, h * 0.020,
             clampi(k.skin_r - 34, 0, 255), clampi(k.skin_g - 34, 0, 255),
             clampi(k.skin_b - 28, 0, 255), 255, &skin);
    cv_ell_soft(c, dx + sway, hy + hr * 0.84, hr * 0.40, hr * 0.18,
                40, 16, 24, 150);

    /* ---- the face -------------------------------------------------------
     * We are the crowd. He is looking at us: brow, eyes that blink, a nose, a
     * mouth that opens with the track. A smooth skin ball with a band around
     * it is a mascot; a face is a person. */
    cv_ball(c, dx + sway, hy, hr, k.skin_r, k.skin_g, k.skin_b,
            clampi(k.skin_r + 26, 0, 255), clampi(k.skin_g + 26, 0, 255),
            clampi(k.skin_b + 24, 0, 255));
    /* the jaw's shadow, so the chin has an edge */
    cv_ell_soft(c, dx + sway, hy + hr * 0.70, hr * 0.64, hr * 0.22,
                40, 18, 24, 54);
    /* The hair: a cap that stops above the brow - the first version of this
     * sat low enough to cover his eyes and nose, which is most of the face -
     * with a fringe and two short sideburns. */
    cv_ell(c, dx + sway, hy - hr * 0.62, hr * 1.03, hr * 0.42,
           k.hair_r, k.hair_g, k.hair_b, 255);
    for (i = 0; i < 2; i++) {
        double s2 = i ? 1.0 : -1.0;

        cv_ell(c, dx + sway + s2 * hr * 0.96, hy - hr * 0.06,
               hr * 0.12, hr * 0.30, k.hair_r, k.hair_g, k.hair_b, 255);
        cv_line(c, dx + sway + s2 * hr * 0.04, hy - hr * 0.74,
                dx + sway + s2 * hr * 0.50, hy - hr * 0.40,
                hr * 0.13, k.hair_r, k.hair_g, k.hair_b, 255);
    }
    /* a warm sheen along the top of the hair, not on the back of his head */
    cv_ell_soft(c, dx + sway - hr * 0.16, hy - hr * 0.90, hr * 0.44, hr * 0.16,
                226, 190, 160, 30);

    {
        double blink = 1.0;
        double bt = fmod(t, 4.3);

        if (bt > 3.94)
            blink = 0.10;                       /* a blink every four seconds */
        for (i = 0; i < 2; i++) {
            double s2 = i ? 1.0 : -1.0;
            double ex = dx + sway + s2 * hr * 0.36;
            double eyp = hy - hr * 0.02;

            /* brow */
            cv_line(c, ex - hr * 0.17, eyp - hr * 0.24,
                    ex + hr * 0.15, eyp - hr * 0.28, hr * 0.048,
                    30, 20, 22, 215);
            /* the eye, and its lid */
            cv_ell(c, ex, eyp, hr * 0.135, hr * 0.098 * blink, 34, 26, 30, 235);
            if (blink > 0.4) {
                cv_ell(c, ex + s2 * hr * 0.02, eyp, hr * 0.052, hr * 0.050,
                       14, 12, 16, 255);
                cv_ell(c, ex + s2 * hr * 0.05, eyp - hr * 0.03,
                       hr * 0.020, hr * 0.016, 252, 250, 246, 220);
            }
        }
        /* nose: a shadow down the side and a lit tip */
        cv_line(c, dx + sway + hr * 0.05, hy + hr * 0.04,
                dx + sway + hr * 0.09, hy + hr * 0.30, hr * 0.05,
                118, 68, 64, 90);
        cv_ell_soft(c, dx + sway + hr * 0.02, hy + hr * 0.26, hr * 0.10,
                    hr * 0.07, 252, 216, 192, 110);
        /* mouth: a line that opens when the track is loud */
        cv_ell(c, dx + sway, hy + hr * 0.52, hr * 0.155,
               hr * (0.018 + 0.048 * lv), 104, 52, 52, 210);
        cv_line(c, dx + sway - hr * 0.06, hy + hr * 0.50,
                dx + sway + hr * 0.12, hy + hr * 0.50, hr * 0.024,
                244, 206, 190, 80);
    }

    /* headphones: one smooth band following the skull, then two dark cups
     * that sit on it, with a dim ring instead of a glowing donut */
    {
        double xs[34], ys[34];
        int    n = 0, k2;

        for (k2 = 0; k2 <= 16; k2++) {
            double a = -ART_PI * 0.94 + (double)k2 * (ART_PI * 0.88 / 16.0);

            xs[n] = dx + sway + fcosd(a) * hr * 1.13;
            ys[n++] = hy + fsind(a) * hr * 1.07;
        }
        for (k2 = 16; k2 >= 0; k2--) {
            double a = -ART_PI * 0.94 + (double)k2 * (ART_PI * 0.88 / 16.0);

            xs[n] = dx + sway + fcosd(a) * hr * 1.02;
            ys[n++] = hy + fsind(a) * hr * 0.96;
        }
        cv_poly(c, xs, ys, n, 26, 28, 36, 250);
    }
    for (i = 0; i < 2; i++) {
        double cxp = dx + sway + (i ? hr * 0.99 : -hr * 0.99);

        cv_ell(c, cxp, hy + hr * 0.10, hr * 0.34, hr * 0.44, 28, 30, 40, 255);
        cv_ell(c, cxp, hy + hr * 0.10, hr * 0.24, hr * 0.33, 38, 42, 56, 255);
        cv_ell(c, cxp, hy + hr * 0.10, hr * 0.13, hr * 0.19, 30, 33, 46, 255);
        cv_line(c, cxp + (i ? hr * 0.30 : -hr * 0.30), hy - hr * 0.12,
                cxp + (i ? hr * 0.30 : -hr * 0.30), hy + hr * 0.32,
                1.4, 110, 180, 240, 120);
        cv_soft(c, cxp, hy + hr * 0.10, hr * 0.20, 120, 190, 255, 24);
    }
    /* the cable, sagging down his back to the mixer */    /* the cable, sagging down his back to the mixer */
    {
        double x0 = dx + sway + hr * 1.02, y0 = hy + hr * 0.56;
        double x1 = dx + w * 0.020, y1 = h * 0.930;
        double px_ = x0, py_ = y0;
        int    k2;

        for (k2 = 1; k2 <= 10; k2++) {
            double u  = (double)k2 / 10.0;
            double nx = x0 + (x1 - x0) * u + sin(u * ART_PI) * w * 0.018;
            double ny = y0 + (y1 - y0) * u * u;

            cv_line(c, px_, py_, nx, ny, h * 0.0030, 16, 18, 28, 230);
            cv_line(c, px_, py_, nx, ny, h * 0.0014, 84, 92, 120, 140);
            px_ = nx;
            py_ = ny;
        }
    }
}

/* The hands, painted after the booth so they land on the records instead of
 * behind it. Two hands, fingers spread on the platters, lifting a hair on the
 * beat. This is the detail the old build could not have: it drew the DJ before
 * the decks, so his hands were always underneath them. */
static void rave_dj_hands(Cv *c, const UiModel *m, const Rig *rig)
{
    double h  = (double)c->h, w = (double)c->w;
    double bp = beat_pulse(m);
    Rig    skin  = art_mat(rig, 0.40);
    Rig    cloth = art_mat(rig, 0.26);
    Kit    k = { 176, 126, 102, 52, 56, 78, 30, 30, 42,
                 206, 212, 230, 52, 34, 30 };
    int    i;

    for (i = 0; i < 2; i++) {
        /* the hand lies on the record: a palm and four fingers reaching in
         * toward the label, and the forearm that carries it, painted here
         * because it crosses the deck. Cutting the arm off above the booth
         * lip is what made the hands look stuck on, or worse, backwards. */
        double px  = w * (i ? 0.605 : 0.395);
        double py  = h * (0.950 - 0.004 * bp);
        double dir = i ? -1.0 : 1.0;
        double ex  = w * 0.500 + (i ? h * 0.122 : -h * 0.122);
        double eyp = h * 0.814;
        double y0  = h * 0.876;
        double x0  = ex + (px - ex) * ((y0 - eyp) / (py - eyp));
        int    f;

        art_limb(c, x0, y0, px, py - h * 0.014, h * 0.028, h * 0.019,
                 44, 48, 68, 255, &cloth);
        cv_line(c, px - h * 0.016, py - h * 0.026, px + h * 0.016, py - h * 0.020,
                h * 0.010, 186, 194, 218, 205);
        cv_line(c, px - h * 0.014, py - h * 0.020, px + h * 0.014, py - h * 0.016,
                h * 0.004, 216, 222, 240, 120);
        cv_ell(c, px + dir * w * 0.004, py, w * 0.017, h * 0.0095,
               k.skin_r, k.skin_g, k.skin_b, 255);
        cv_ell_soft(c, px + dir * w * 0.004, py - h * 0.004,
                    w * 0.012, h * 0.0055, 255, 248, 242, 80);
        for (f = 0; f < 4; f++) {
            double off = ((double)f - 1.5) * h * 0.0055;

            art_limb(c, px + dir * w * 0.008, py + off,
                     px + dir * w * 0.030, py + off * 1.25,
                     h * 0.0032, h * 0.0026,
                     k.skin_r, k.skin_g, k.skin_b, 255, &skin);
        }
        /* the thumb, on the near edge of the record */
        art_limb(c, px - dir * w * 0.006, py + h * 0.004,
                 px - dir * w * 0.020, py + h * 0.014,
                 h * 0.0036, h * 0.0028,
                 k.skin_r, k.skin_g, k.skin_b, 255, &skin);
        cv_soft(c, px, py + h * 0.006, w * 0.012, 210, 236, 255, 30);
    }
}

/* The booth in the foreground: the riser, two decks with platters that actually
 * turn, a mixer with live VU columns, and a small screen running a waveform.
 * This is the detail that makes the shot read as a club and not as a crowd of
 * silhouettes in front of a light show. */
static void rave_decks(Cv *c, const UiModel *m)
{
    double t = m->elapsed_sec;
    double w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    double bx0 = w * 0.245, bx1 = w * 0.755;   /* deck top, back edge */
    double fy0 = h * 0.918, fy1 = h * 1.06;    /* deck top, front edge */
    double fx0 = w * 0.150, fx1 = w * 0.850;
    double turn = t * 1.05;
    int    i, k;

    /* riser front, lit from the wall behind it */
    bg_rect(c, 0, cv_i(fy0), c->w, c->h - cv_i(fy0), 10, 10, 16);
    cv_ell_soft(c, w * 0.50, fy0 + h * 0.03, w * 0.42, h * 0.045,
                70, 40, 120, 120);
    cv_rect(c, 0, (int)fy0, c->w, 2, 168, 128, 246, 225);
    cv_ell_soft(c, w * 0.50, fy0, w * 0.46, h * 0.013, 140, 90, 220, 110);

    /* a chase strip along the front of the riser: the booth is a light source
     * too, and a moving strip is the cheapest way to say "this is playing" */
    {
        double bp = beat_pulse(m);
        double seg = w / 26.0;
        int    sg;

        for (sg = 0; sg < 26; sg++) {
            double on = 0.22 + 0.78 * fabs(fsind((double)sg * 0.42 - t * 4.0));
            int    cr, cg, cb;

            art_col(fmod((double)sg / 26.0 + t * 0.10, 1.0), &cr, &cg, &cb);
            cv_rect(c, cv_i((double)sg * seg + 2.0), cv_i(fy0 + h * 0.011),
                    cv_i(seg - 4.0), (int)(h * 0.006),
                    (int)((double)cr * on), (int)((double)cg * on),
                    (int)((double)cb * on), (int)(120 + 100 * bp));
        }
    }

    /* the deck top, in perspective */
    cv_poly(c, (double[]){ bx0, bx1, fx1, fx0 },
               (double[]){ fy0, fy0, fy1, fy1 }, 4, 26, 27, 38, 255);
    cv_line(c, bx0, fy0, bx1, fy0, 2.0, 150, 120, 210, 170);
    cv_line(c, fx0, fy1, bx0, fy0, 1.4, 70, 72, 96, 150);
    cv_line(c, bx1, fy0, fx1, fy1, 1.4, 70, 72, 96, 150);

    /* two platters: concentric rings, radial marks that rotate, a label */
    for (i = 0; i < 2; i++) {
        double pcx = w * (i ? 0.605 : 0.395);
        double pcy = h * 0.962;
        double prx = w * 0.050, pry = h * 0.026;
        double dir = i ? -1.0 : 1.0;

        cv_ell(c, pcx, pcy + h * 0.004, prx * 1.04, pry * 1.10,
               8, 8, 13, 255);
        cv_ell(c, pcx, pcy, prx, pry, 18, 18, 26, 255);
        for (k = 1; k <= 4; k++) {
            double u = (double)k / 5.0;

            cv_ell(c, pcx, pcy, prx * u, pry * u, 26, 26, 38, 210);
            cv_ell(c, pcx, pcy, prx * u - 1.4, pry * u - 1.0, 16, 16, 24, 210);
        }
        /* the marks: eight spokes, so the platter is visibly turning */
        for (k = 0; k < 8; k++) {
            double a = turn * dir + (double)k * ART_PI / 4.0;
            double depth = 0.55 + 0.45 * fsind(a);      /* near half brighter */

            cv_line(c, pcx + fcosd(a) * prx * 0.42, pcy + fsind(a) * pry * 0.42,
                    pcx + fcosd(a) * prx * 0.92, pcy + fsind(a) * pry * 0.92,
                    1.6, 150, 170, 210, (int)(60 + 70 * depth));
        }
        cv_ell(c, pcx, pcy, prx * 0.28, pry * 0.30, 190, 60, 140, 255);
        cv_ell(c, pcx, pcy, prx * 0.10, pry * 0.11, 240, 232, 240, 255);
        cv_ring(c, pcx, pcy, prx * 0.99, 1.6, 120, 150, 200, 120);
        cv_soft(c, pcx, pcy, prx * 1.2, 120, 90, 200, (int)(14 + 20 * lv));

        /* tonearm, hinged at the corner, reaching for the label */
        cv_line(c, pcx - dir * prx * 1.25, pcy + h * 0.008,
                pcx - dir * prx * 0.52, pcy - h * 0.004, 3.0,
                180, 186, 206, 230);
        cv_ball(c, pcx - dir * prx * 1.25, pcy + h * 0.008, h * 0.009,
                60, 62, 78, 200, 210, 230);
    }

    /* mixer between them: VU columns, a crossfader, a row of knobs */
    {
        double mx = w * 0.500, mw = w * 0.074;
        double my = h * 0.938, mh = h * 0.055;

        bg_rect(c, cv_i(mx - mw / 2), cv_i(my), cv_i(mw), cv_i(mh), 14, 14, 20);
        cv_line(c, mx - mw / 2, my, mx + mw / 2, my, 1.4, 150, 110, 210, 130);
        for (i = 0; i < 2; i++) {
            double vx = mx + (i ? mw * 0.20 : -mw * 0.20);
            int    seg = 9, s;

            for (s = 0; s < seg; s++) {
                double u = (double)s / (double)(seg - 1);
                double band = band_at(m, u * 0.9);
                double on = band > (0.24 + 0.62 * (1.0 - u)) ? 1.0 : 0.22;
                int    cr = (int)(70 + 185 * u) * on;
                int    cg = (int)(220 - 120 * u) * on;
                int    cb = (int)(120 + 80 * u) * on;

                cv_rect(c, cv_i(vx), cv_i(my + mh - (double)(s + 1) * mh / 10.0),
                        cv_i(mw * 0.055), cv_i(mh / 12.0), cr, cg, cb,
                        (int)(150 + 105 * beat_pulse(m) * (0.4 + 0.6 * on)));
            }
        }
        /* crossfader */
        cv_rect(c, cv_i(mx - mw * 0.16), cv_i(my + mh * 0.86),
                cv_i(mw * 0.32), 2, 60, 62, 80, 235);
        cv_rect(c, cv_i(mx - mw * 0.04 + mw * 0.10 * fsind(t * 0.9)),
                cv_i(my + mh * 0.82), cv_i(mw * 0.05), cv_i(mh * 0.09),
                220, 224, 238, 240);
        for (i = 0; i < 4; i++)
            cv_ball(c, mx - mw * 0.27 + mw * 0.18 * (double)i, my + mh * 0.30,
                    h * 0.0055, 70, 72, 92, 210, 220, 240);
    }

    /* the laptop screen, tilted, running a waveform */
    {
        double sx = w * 0.718, sy = h * 0.900;
        double sw = w * 0.092, sh = h * 0.046;

        cv_poly(c, (double[]){ sx - sw * 0.52, sx + sw * 0.52,
                               sx + sw * 0.62, sx - sw * 0.42 },
                   (double[]){ sy, sy, sy + sh, sy + sh }, 4, 8, 10, 18, 255);
        for (i = 0; i < (int)(sw * 0.9); i += 2) {
            double u = (double)i / (sw * 0.9);
            double v = wave_at(m, fmod(u + t * 0.10, 1.0));
            double yy = sy + sh * (0.50 - 0.42 * v);

            cv_line(c, sx - sw * 0.44 + (double)i, sy + sh * 0.50,
                    sx - sw * 0.44 + (double)i, yy, 1.4, 120, 220, 255, 210);
        }
        cv_line(c, sx - sw * 0.44, sy + sh * 0.50, sx + sw * 0.46,
                sy + sh * 0.50, 1.0, 60, 110, 160, 130);
        cv_soft(c, sx, sy + sh * 0.5, sw * 0.7, 60, 150, 210, 26);
    }
}

/* Laser beams raking the pit.
 *
 * The stage beams stop at the floor; these come off the truss and go out over
 * the crowd, which is the light everyone remembers from a club. Each one is a
 * cone that widens as it travels and fades as it goes, with a thin hot core and
 * a hit on the floor: three or four sheets of color is what makes a beam look
 * like it is in air rather than drawn on the frame. They are painted after the
 * crowd, because a beam that crosses a person is in front of them. */
static void rave_lasers(Cv *c, const UiModel *m, double wall, double lv,
                        int beams)
{
    double t  = m->elapsed_sec;
    double w  = (double)c->w, h = (double)c->h;
    double bp = beat_pulse(m);
    /* the low end of the track, which is what a laser rig actually follows */
    double bass = (band_at(m, 0.02) + band_at(m, 0.06)) * 0.5;
    int    i, k;

    if (beams < 1)
        beams = 1;
    for (i = 0; i < beams; i++) {
        double u    = (double)i / (double)(beams > 1 ? beams - 1 : 1);
        double ax   = w * (0.14 + 0.72 * u);
        double ay   = h * 0.034;
        /* louder music, wider and faster sweep: the beams calm right down
         * when the track does */
        double sweep = t * (0.30 + 0.28 * lv) * RV_LASER_SPEED;
        double tx   = w * (0.5 + (u - 0.5) * 1.30)
                    + fsind(sweep + (double)i * 1.21)
                      * w * (0.09 + 0.09 * lv) * RV_LASER_WIDTH;
        double ty   = h * (0.96 + 0.06 * fsind(sweep * 0.8 + (double)i));
        double head = 0.5 + 0.5 * fsind(sweep * 1.4 + (double)i * 0.94);
        double lit  = (0.25 + 0.75 * head) * (0.30 + 0.90 * lv)
                    + bp * 0.30 + bass * 0.25;
        int    cr, cg, cb;

        art_col(fmod(u + t * 0.05, 1.0), &cr, &cg, &cb);
        /* a loud, bass-heavy passage burns the colour out toward white */
        rv_hot(&cr, &cg, &cb, 0.40 * lv * (0.45 + 0.55 * bass));
        if (lit < 0.16)
            continue;

        /* Three additive sheets, widening as they travel and falling in
         * strength outward: that is a cone of light in air. Additive matters
         * here - two beams crossing now make a bright X instead of one beam
         * lying on top of the other. */
        for (k = 2; k >= 0; k--) {
            double sp = w * (0.006 + 0.020 * (double)k)
                      * (0.70 + 0.55 * lv) * RV_LASER_WIDTH;
            double wob = fsind(t * 1.7 + (double)k * 2.1) * w * 0.004;
            int    al = (int)((36.0 - 9.0 * (double)k) * lit * RV_HAZE);

            if (al < 2)
                continue;
            cv_beam_add(c, ax, ay, tx + wob, ty, 2.4, sp, cr, cg, cb, al);
        }
        /* the core, hot enough to read on a phone screen */
        cv_beam_add(c, ax, ay, tx, ty, 1.6, 1.9, 255, 248, 255,
                    (int)(50 + 110 * lit));
        cv_soft(c, ax, ay, h * 0.020, 255, 244, 255,
                (int)((40 + 110 * lit) * RV_HAZE));
        /* the air is thickest where the beam leaves the rig */
        cv_soft(c, ax, ay + h * 0.018, w * 0.034, cr, cg, cb,
                (int)((14 + 26 * lit) * RV_HAZE));
        if (ty > wall)
            cv_ell_soft(c, tx, ty - h * 0.008, w * 0.026, h * 0.016,
                        cr, cg, cb, (int)(20 + 40 * lit));
    }
}

/* Two speaker stacks at the front corners of the pit, seen from behind: the
 * silhouette that frames the shot, and four drivers each that pump on the
 * beat. They stand in front of the crowd, so a person or two is behind them,
 * which is what gives the pit its depth. */
static void rave_stacks(Cv *c, const UiModel *m, double lv)
{
    double t  = m->elapsed_sec;
    double w  = (double)c->w, h = (double)c->h;
    double bp = beat_pulse(m);
    int    i, s, k;

    for (s = 0; s < 2; s++) {
        double xc  = s ? w * 0.962 : w * 0.038;
        double bw  = w * 0.052;
        double top = h * 0.598;
        double bot = h * 0.952;
        double cab = (bot - top) / 3.0;

        /* the rim the wall throws down the inner edge of the stack */
        cv_rect(c, (int)(xc - bw * 0.5), (int)top, (int)bw, (int)(bot - top),
                9, 9, 15, 255);
        cv_rect(c, (int)(xc + (s ? -bw * 0.5 : bw * 0.5) - 2),
                (int)top, 2, (int)(bot - top), 66, 62, 104, 200);
        for (i = 0; i < 3; i++) {
            double y0 = top + (double)i * cab;

            bg_rect(c, cv_i(xc - bw * 0.46), cv_i(y0 + 3.0),
                    cv_i(bw * 0.92), cv_i(cab - 6.0), 14, 14, 22);
            for (k = 0; k < 2; k++) {
                double cxx = xc + (k ? bw * 0.20 : -bw * 0.20);
                double cyy = y0 + cab * 0.50;
                double rad = bw * (0.21 + 0.060 * bp * (0.5 + 0.5 * lv));

                cv_ell(c, cxx, cyy, rad, rad * 0.92, 8, 8, 12, 255);
                cv_ell(c, cxx, cyy, rad * 0.72, rad * 0.66, 22, 22, 32, 255);
                cv_ell(c, cxx, cyy, rad * 0.30, rad * 0.27, 44, 44, 58, 255);
                cv_ring(c, cxx, cyy, rad * 0.94, 1.4, 120, 130, 180, 90);
            }
        }
        /* a strip light down the front edge, chasing with the beat */
        for (i = 0; i < 14; i++) {
            double yy = top + (double)i * (bot - top) / 14.0;
            double on = 0.35 + 0.65 * fabs(fsind(t * 2.2 + yy * 0.02));

            cv_rect(c, cv_i(xc - bw * 0.52), cv_i(yy), 2, cv_i((bot - top) / 16.0),
                    90, (int)(120 + 90 * on), (int)(150 + 90 * on),
                    (int)(90 * on));
        }
    }
}

/* Two dancers up on the side platforms, running the same choreography as the
 * dance looks at a third of the size. The club and the dance scenes are one
 * room, and this is what makes them read that way: same body, same beat, same
 * wardrobe, different distance from the camera. */
static void rave_gogo(Cv *c, const UiModel *m, const Rig *rig, double lv)
{
    double t = m->elapsed_sec;
    double w = (double)c->w, h = (double)c->h;
    double bp = beat_pulse(m);
    int    s;

    for (s = 0; s < 2; s++) {
        double cx = w * (s ? 0.757 : 0.243);
        double H  = h * 0.216;
        double g  = h * 0.845;
        double off = (double)s * 1.37;
        double turn, tail;
        Pose   p, pm;
        Kit    kit = { 150, 106,  88, 168, 62, 58, 22, 20, 36,
                       186, 192, 214, 40, 28, 26 };

        /* the platform: a lit disc with its own spill on the pit floor */
        cv_ell(c, cx, g + h * 0.008, H * 0.32, H * 0.050, 14, 14, 22, 255);
        cv_ell_soft(c, cx, g + h * 0.006, H * 0.40, H * 0.032,
                    120, 180, 240, (int)(40 + 50 * bp));
        dance_build(&p, t + off, lv, w, h, VIS_STYLE_DANCE, cx, H, g,
                    bp, &turn, &tail);
        cv_ell_soft(c, p.cx, (p.cy + p.hy) * 0.5, H * 0.30, H * 0.42,
                    120, 190, 240, 22);
        /* the reflection is a second complete body in a mirrored pose: at a
         * stepped quality the dancer gets a dark shadow on the platform
         * instead, which is all the pixels can show anyway */
        if (s_paint_step >= 2) {
            cv_ell(c, p.cx, g + h * 0.004, H * 0.30, H * 0.036, 4, 4, 8, 210);
        } else {
            pose_mirror(&pm, &p, g, 0.58);
            art_dancer2(c, &pm, rig, lv, 2, turn, tail, t, &kit);
        }
        art_dancer2(c, &p, rig, lv, 0, turn, tail, t, &kit);
    }
}

/* Pendant lamps over the pit, and the mirror ball behind them.
 *
 * Five warm drops in a cold room: this is what a club ceiling looks like from
 * the floor, and it puts something between the wall and the crowd. The ball is
 * small and mostly dark with a few facets catching the light, which is what a
 * mirror ball actually looks like; a white disc would be a moon. */
static void rave_pendants(Cv *c, const UiModel *m, double lv, int n,
                          int have_ball)
{
    double t = m->elapsed_sec;
    double w = (double)c->w, h = (double)c->h;
    int    i;

    if (n < 1)
        n = 1;
    for (i = 0; i < n; i++) {
        double u    = (double)(i + 0.5) / (double)n;
        double x    = w * (0.10 + 0.80 * u);
        double sway = fsind(t * 0.9 + (double)i * 1.4) * w * 0.004;
        double y    = h * (0.588 + 0.030 * (double)(i % 3));
        double flick = 0.72 + 0.28 * fsind(t * 5.0 + (double)i * 2.1);

        cv_line(c, x, h * 0.048, x + sway, y - h * 0.028, 1.2, 40, 40, 52, 180);
        cv_poly(c, (double[]){ x + sway - w * 0.011, x + sway + w * 0.011,
                               x + sway + w * 0.023, x + sway - w * 0.023 },
                   (double[]){ y - h * 0.028, y - h * 0.028, y, y }, 4,
                24, 24, 32, 255);
        cv_line(c, x + sway - w * 0.023, y, x + sway + w * 0.023, y,
                2.0, 224, 174, 116, 190);
        cv_soft(c, x + sway, y + h * 0.010, h * 0.028, 255, 188, 120,
                (int)(26 + 54 * flick * (0.35 + 0.65 * lv)));
        cv_soft(c, x + sway, y + h * 0.052, h * 0.030, 255, 178, 118,
                (int)(10 + 10 * flick));
    }

    /* the mirror ball */
    if (have_ball) {
        double bx = w * 0.500, by = h * 0.150;
        double br = h * 0.038;
        int    r, cc;

        cv_line(c, bx, h * 0.048, bx, by - br, 1.2, 40, 40, 52, 170);
        cv_soft(c, bx, by, br * 1.9, 120, 150, 210, 20);
        cv_ball(c, bx, by, br, 42, 46, 62, 96, 116, 152);
        for (r = 0; r < 5; r++) {
            double yy = (double)r / 4.0 * 2.0 - 1.0;
            double hw = sqrt(1.0 - yy * yy);

            for (cc = -3; cc <= 3; cc++) {
                double xx = (double)cc / 3.4;
                double ph = fsind(t * 1.7 + (double)(r * 7 + cc) * 1.3);

                if (xx * xx + yy * yy > 0.94)
                    continue;
                if (ph < 0.45)
                    continue;
                cv_ball(c, bx + xx * br * hw, by + yy * br, br * 0.11,
                        240, 244, 255, 255, 255, 255);
                cv_soft(c, bx + xx * br * hw, by + yy * br, br * 0.20,
                        255, 250, 230, (int)(26 + 40 * (ph - 0.45)));
            }
        }
    }
}

/* Which room this track opens in. The name of the track picks it, so a song
 * always plays in the same set and no two songs look alike. Four sets, each
 * with its own panel count, lighting rig and furniture:
 *   0  the warehouse   - twelve panels, five pendants, the ball, four beams
 *   1  the laser room  - eight panels, no pendants, no ball, six beams
 *   2  the lounge       - sixteen panels, seven pendants, the ball, two beams
 *   3  the smoke room   - six panels, two pendants, no ball, three beams, haze
 */
static int rave_set(const UiModel *m)
{
    const char *nm = NULL;
    unsigned    hsh = 2166136261u;
    int         i;

    if (m->tracks && m->current >= 0 && m->current < m->track_count)
        nm = m->tracks[m->current].name;
    if (!nm || !nm[0])
        nm = m->app_title ? m->app_title : "ultimate";
    for (i = 0; nm[i] && i < 64; i++) {
        hsh ^= (unsigned char)nm[i];
        hsh *= 16777619u;
    }
#ifdef RAVE_SET_TEST
    (void)hsh;                                  /* preview-only: force a set */
    return RAVE_SET_TEST;
#else
    return (int)(hsh % 4u);
#endif
}

/* A body at the back of the pit, painted for what a body that far away
 * actually shows: a dark shape and one lit edge. Four soft shapes and a line,
 * against twenty-odd for a figure whose clothes nobody can read at this size.
 * Used for the back rank at every stepped quality, and for the whole back row
 * once the canvas has been halved. */
static void rv_sil(Cv *c, double cx, double ground, double H, double phase,
                   int alpha, const Rig *rig)
{
    double bob = fsind(phase * 0.80) * H * 0.020;   /* everybody breathes */
    double top = ground - H + bob;
    double sw  = H * 0.235;                         /* half a shoulder */

    cv_ell_soft(c, cx, top + H * 0.092, H * 0.072, H * 0.084, 5, 5, 12, alpha);
    cv_ell_soft(c, cx, top + H * 0.240, sw * 1.02, H * 0.072, 4, 4, 11, alpha);
    cv_ell_soft(c, cx, top + H * 0.470, sw, H * 0.235, 4, 4, 10, alpha);
    cv_ell_soft(c, cx + sw * 0.20, top + H * 0.820, sw * 0.62, H * 0.150,
                3, 3, 9, alpha * 8 / 10);
    /* the edge the wall lights, so a silhouette in fog is still in the room */
    cv_line(c, cx + sw * 0.84, top + H * 0.150, cx + sw * 0.90, top + H * 0.620,
            1.5, rig->fr, rig->fg, rig->fb, alpha / 4);
}

/* ------------------------------------------------------------------ rave -- */

/* The room from behind the DJ.
 *
 * A wall of lit panels at the back, a scalloped valance of black cloth over it
 * with the lights hanging off it, speakers at the wings and the booth across
 * the bottom. In front of the wall the crowd stands in four ranks, each rank
 * smaller and darker than the one before it; the DJ is the one figure close
 * enough to paint properly. Everything that is light - the laser fan, the
 * mirror ball's spokes, the deck arcs, the haze - is added over the room. */

static unsigned char *s_rv2_plate;
static size_t         s_rv2_cap;
static int            s_rv2_w, s_rv2_h;

static int rv2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double yf = h * 0.855;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, k;

    if (s_rv2_plate && s_rv2_w == c->w && s_rv2_h == c->h)
        return 1;
    if (!s_rv2_plate || s_rv2_cap < need) {
        free(s_rv2_plate);
        s_rv2_plate = cv_alloc(c->w, c->h);
        s_rv2_cap   = s_rv2_plate ? need : 0;
        s_rv2_w = 0;
        s_rv2_h = 0;
    }
    if (!s_rv2_plate)
        return 0;
    s_rv2_w = c->w;
    s_rv2_h = c->h;

    p.p = s_rv2_plate;
    p.w = c->w;
    p.h = c->h;

    cv_vgrad(&p, 0, 0, p.w, p.h, 10, 8, 18, 4, 4, 8);

    /* the back wall: lit panels with a vertical rib, brightest at the top */
    cv_vgrad(&p, 0, cv_i(h * 0.16), p.w, cv_i(yf - h * 0.16),
             46, 56, 120, 20, 24, 62);
    for (k = 0; k < 24; k++) {
        double x = w * (double)k / 23.0;

        cv_line(&p, x, h * 0.16, x, yf, 2.0, 64, 78, 150, 120);
        cv_line(&p, x + 3.0, h * 0.16, x + 3.0, yf, 1.0, 20, 26, 60, 120);
    }
    /* the wall's own light: a broad wash at the top and a pool behind the DJ */
    cv_soft(&p, w * 0.5, h * 0.30, w * 0.60, 90, 110, 200, 46);
    cv_soft(&p, w * 0.5, h * 0.70, w * 0.34, 60, 70, 140, 40);

    /* the valance: black cloth with a scalloped hem, and the lights on it */
    cv_rect(&p, 0, 0, p.w, cv_i(h * 0.185), 6, 5, 9, 255);
    for (i = 0; i < 13; i++) {
        double x0 = w * (double)i / 13.0;
        double x1 = w * (double)(i + 1) / 13.0;

        cv_ell_soft(&p, (x0 + x1) * 0.5, h * 0.185, (x1 - x0) * 0.56,
                    h * 0.055, 6, 5, 9, 255);
        cv_rect(&p, cv_i(x0), cv_i(h * 0.150), cv_i(x1 - x0), cv_i(h * 0.040),
                6, 5, 9, 255);
    }
    for (i = 0; i < 9; i++) {
        double lx = w * (0.06 + 0.11 * (double)i);

        cv_line(&p, lx, h * 0.03, lx, h * 0.13, 1.2, 120, 110, 130, 190);
        cv_ball(&p, lx, h * 0.135, w * 0.006, 40, 38, 50, 200, 190, 210);
        cv_soft(&p, lx, h * 0.145, w * 0.014, 200, 190, 210, 40);
    }

    /* speaker stacks at the wings */
    for (k = -1; k <= 1; k += 2) {
        double x0 = k < 0 ? w * 0.015 : w * 0.945;
        int    j;

        for (j = 0; j < 4; j++) {
            double yy = h * (0.42 + 0.115 * (double)j);

            cv_rect(&p, cv_i(x0), cv_i(yy), cv_i(w * 0.040), cv_i(h * 0.10),
                    12, 13, 18, 255);
            cv_ring(&p, x0 + w * 0.020, yy + h * 0.050, w * 0.014, 2.0,
                    40, 44, 56, 220);
            cv_ell_soft(&p, x0 + w * 0.020, yy + h * 0.050, w * 0.012,
                        h * 0.020, 26, 28, 36, 220);
        }
    }

    /* the booth: a dark desk with its front panel */
    cv_vgrad(&p, 0, cv_i(h * 0.845), p.w, cv_i(h * 0.075), 30, 30, 40, 14, 14, 20);
    cv_rect(&p, 0, cv_i(h * 0.845), p.w, cv_i(h * 0.012), 46, 46, 58, 255);
    return 1;
}

/* one silhouette in the crowd. `arms` picks what they are doing: both up, one
 * up, or a phone held above the head. */
static void rv2_person(Cv *c, double x, double baseY, double hh, double dim,
                       int arms, int warm)
{
    int rr = (int)((warm ? 84 : 48) * dim);
    int rg = (int)((warm ? 62 : 58) * dim);
    int rb = (int)((warm ? 68 : 96) * dim);
    int hr = (int)((warm ? 108 : 60) * dim);
    int hg = (int)((warm ? 80 : 70) * dim);
    int hb = (int)((warm ? 82 : 110) * dim);
    double top = baseY - hh * 0.785;

    /* legs, body, head */
    cv_line(c, x - hh * 0.055, baseY, x - hh * 0.040, baseY - hh * 0.36,
            hh * 0.070, rr, rg, rb, 255);
    cv_line(c, x + hh * 0.055, baseY, x + hh * 0.042, baseY - hh * 0.36,
            hh * 0.070, rr, rg, rb, 255);
    cv_taper(c, x, baseY - hh * 0.08, x, baseY - hh * 0.62,
             hh * 0.085, hh * 0.070, rr, rg, rb, 255);
    cv_ball(c, x, top, hh * 0.066, hr, hg, hb, hr + 22, hg + 22, hb + 22);

    /* the shoulders and the raised arms */
    cv_line(c, x - hh * 0.085, baseY - hh * 0.575,
            x + hh * 0.085, baseY - hh * 0.575, hh * 0.070, rr, rg, rb, 255);
    if (arms == 0) {
        cv_line(c, x - hh * 0.080, baseY - hh * 0.590,
                x - hh * 0.115, baseY - hh * 0.820, hh * 0.052, rr, rg, rb, 255);
        cv_line(c, x + hh * 0.080, baseY - hh * 0.590,
                x + hh * 0.115, baseY - hh * 0.820, hh * 0.052, rr, rg, rb, 255);
        /* the hands, a shade lighter */
        cv_soft(c, x - hh * 0.115, baseY - hh * 0.830, hh * 0.045,
                hr, hg, hb, 190);
        cv_soft(c, x + hh * 0.115, baseY - hh * 0.830, hh * 0.045,
                hr, hg, hb, 190);
    } else if (arms == 1) {
        cv_line(c, x + hh * 0.080, baseY - hh * 0.590,
                x + hh * 0.150, baseY - hh * 0.760, hh * 0.050, rr, rg, rb, 255);
        cv_soft(c, x + hh * 0.150, baseY - hh * 0.770, hh * 0.042,
                hr, hg, hb, 180);
    } else {
        /* a phone held up: the one bright thing in the rank */
        cv_line(c, x + hh * 0.075, baseY - hh * 0.590,
                x + hh * 0.035, baseY - hh * 0.870, hh * 0.048, rr, rg, rb, 255);
        cv_rect(c, cv_i(x + hh * 0.010), cv_i(baseY - hh * 0.930),
                cv_i(hh * 0.050), cv_i(hh * 0.060), 190, 210, 240, 235);
        cv_soft(c, x + hh * 0.035, baseY - hh * 0.900, hh * 0.080,
                150, 190, 240, 60);
    }
}

static void art_rave(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double yf  = h * 0.855;
    double bp  = beat_pulse(m);
    double pc  = m->elapsed_sec;
    int    i, k;

    (void)pc;
    if (!rv2_plate(c))
        return;
    memcpy(c->p, s_rv2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* --- the crowd, back rank first -------------------------------------- */
    {
        /* rank, base line, figure height, how far back */
        static const double rankY[4] = { 0.795, 0.818, 0.840, 0.862 };
        static const double rankH[4] = { 0.255, 0.290, 0.330, 0.380 };
        static const int    rankN[4] = { 12, 10, 9, 7 };
        int r;

        for (r = 0; r < 4; r++) {
            double dim = 0.44 + 0.14 * (double)r;

            for (i = 0; i < rankN[r]; i++) {
                double u   = ((double)i + 0.5) / (double)rankN[r];
                double jit = fsind((double)i * 12.9 + (double)r * 4.7);
                double x   = w * (0.045 + 0.910 * u) + jit * w * 0.011;
                double hh  = h * rankH[r] * (0.88 + 0.24 * fabs(fsind((double)i * 3.1 + (double)r)));
                double by  = h * rankY[r] + fsind((double)i * 5.3 + t * 0.6) * h * 0.004;
                int    arms = (i + r) % 3;
                int    warm = (i + r * 2) % 4 == 0;

                /* the crowd moves with the beat, one row of shoulders at a time */
                by -= bp * h * 0.008 * (1.0 + 0.4 * (double)r);
                rv2_person(c, x, by, hh, dim, arms, warm);
            }
            /* the haze between the ranks, so they sit at different depths */
            cv_rect(c, 0, cv_i(h * (rankY[r] - 0.005)), c->w,
                    cv_i(h * 0.055), 10, 10, 22, 40);
        }
    }

    /* --- the DJ, from behind --------------------------------------------- */
    {
        double cx = w * 0.50, by = h * 0.905;
        double H  = h * 0.42;
        double sway = fsind(t * 1.1) * w * 0.004;

        /* shoulders and back */
        cv_taper(c, cx + sway, by, cx + sway, by - H * 0.52,
                 H * 0.20, H * 0.16, 26, 30, 44, 255);
        cv_line(c, cx - H * 0.19 + sway, by - H * 0.50,
                cx + H * 0.19 + sway, by - H * 0.50, H * 0.12, 30, 34, 50, 255);
        /* the head and the cap */
        cv_ball(c, cx + sway, by - H * 0.66, H * 0.115, 74, 56, 48, 120, 100, 90);
        cv_ell_soft(c, cx + sway, by - H * 0.72, H * 0.135, H * 0.070,
                    22, 26, 38, 255);
        cv_line(c, cx + sway - H * 0.135, by - H * 0.700,
                cx + sway + H * 0.140, by - H * 0.700, H * 0.028,
                34, 38, 54, 255);
        /* the arms out over the decks */
        cv_taper(c, cx + sway - H * 0.16, by - H * 0.47,
                 cx - H * 0.46, by - H * 0.24, H * 0.055, H * 0.034,
                 30, 34, 48, 255);
        cv_taper(c, cx + sway + H * 0.16, by - H * 0.47,
                 cx + H * 0.46, by - H * 0.24, H * 0.055, H * 0.034,
                 30, 34, 48, 255);
        /* the headphones round the neck */
        cv_ring(c, cx + sway, by - H * 0.47, H * 0.075, H * 0.014,
                34, 38, 52, 235);
        cv_soft(c, cx + sway, by - H * 0.62, H * 0.055, 120, 110, 110, 40);
    }

    /* --- the booth -------------------------------------------------------- */
    {
        double cx = w * 0.5;

        cv_ell_soft(c, cx, h * 0.925, w * 0.10, h * 0.030, 12, 12, 18, 220);
        /* the two deck arcs: the booth's own colour, the only warm light low */
        for (k = -1; k <= 1; k += 2) {
            double lx = cx + (double)k * w * 0.115;
            int    a = (int)(90 + 90 * bp);
            int    j;

            cv_ring(c, lx, h * 0.925, w * 0.032, 2.2, 240, 90, 170, a);
            cv_ring(c, lx, h * 0.925, w * 0.026, 1.4, 255, 170, 210, a / 2);
            cv_soft(c, lx, h * 0.925, w * 0.045, 220, 80, 160, a / 3);
            cv_line(c, lx - w * 0.006, h * 0.936, lx + w * 0.006, h * 0.936,
                    1.4, 255, 210, 230, a);
            /* the faders under each deck */
            for (j = 0; j < 4; j++)
                cv_line(c, lx - w * 0.020 + (double)j * w * 0.013, h * 0.952,
                        lx - w * 0.020 + (double)j * w * 0.013, h * 0.968,
                        1.6, 120, 120, 140, 160);
        }
        /* the laptop between them */
        cv_rect(c, cv_i(cx - w * 0.022), cv_i(h * 0.905), cv_i(w * 0.044),
                cv_i(h * 0.020), 14, 16, 24, 255);
        cv_rect(c, cv_i(cx - w * 0.020), cv_i(h * 0.907), cv_i(w * 0.040),
                cv_i(h * 0.014), 40, 90, 140, 190);
    }

    /* --- the laser fan ---------------------------------------------------- */
    {
        static const int lr[9] = { 255, 210, 120, 90, 255, 120, 210, 255, 160 };
        static const int lg[9] = { 120, 90, 200, 240, 255, 210, 120, 200, 255 };
        static const int lb[9] = { 220, 255, 255, 255, 180, 255, 240, 160, 210 };

        for (i = 0; i < 9; i++) {
            double ang = -1.35 + 0.34 * (double)i + fsind(t * 0.7 + (double)i) * 0.06;
            double x1  = w * 0.5 + fcosd(ang) * w * 0.62;
            double y1  = h * 0.30 + fsind(ang) * h * 0.52;

            cv_beam_add(c, w * 0.5, h * 0.285, x1, y1,
                        w * 0.0015, w * 0.016, lr[i], lg[i], lb[i],
                        (int)(56 + 62 * bp));
        }
        /* the mirror ball at the top of the fan */
        cv_ball(c, w * 0.5, h * 0.288, w * 0.012, 120, 130, 150, 240, 244, 250);
        for (i = 0; i < 12; i++) {
            double ang = (double)i / 12.0 * 6.2831853 + t * 0.4;

            cv_line(c, w * 0.5, h * 0.288,
                    w * 0.5 + fcosd(ang) * w * 0.035,
                    h * 0.288 + fsind(ang) * h * 0.030, 1.0, 200, 210, 240, 90);
        }
    }

    /* the floor takes the lasers: a few soft pools in front of the crowd */
    for (i = 0; i < 4; i++) {
        double lx = w * (0.22 + 0.19 * (double)i);

        cv_ell_soft(c, lx, h * 0.905, w * 0.075, h * 0.020,
                    90 + i * 30, 90, 140, (int)(34 + 20 * bp));
    }

    /* --- haze and the dust in it ------------------------------------------ */
    cv_soft(c, w * 0.30, h * 0.44, w * 0.24, 70, 80, 150, 24);
    cv_soft(c, w * 0.72, h * 0.40, w * 0.22, 90, 80, 160, 22);
    cv_soft(c, w * 0.50, h * 0.36, w * 0.30, 120, 130, 200, 18);
    art_sparks(c, m, 0.0, w, h * 0.20, yf, 30, 200, 205, 240);
}


/* --------------------------------------------------------------- helpers --- */

static void cv_round_rect(Cv *c, double x, double y, double w, double h, double r,
                          int cr, int cg, int cb, int a)
{
    int ix, iy;

    for (iy = 0; iy < (int)h; iy++) {
        for (ix = 0; ix < (int)w; ix++) {
            double px = x + (double)ix + 0.5, py = y + (double)iy + 0.5;
            double dx = 0.0, dy = 0.0, cov;

            if (px < x + r)
                dx = (x + r) - px;
            else if (px > x + w - r)
                dx = px - (x + w - r);
            if (py < y + r)
                dy = (y + r) - py;
            else if (py > y + h - r)
                dy = py - (y + h - r);
            cov = r + 0.6 - sqrt(dx * dx + dy * dy);
            if (cov <= 0.0)
                continue;
            if (cov > 1.0)
                cov = 1.0;
            cv_set(c, (int)x + ix, (int)y + iy, cr, cg, cb, (int)(a * cov));
        }
    }
}

/* peak caps and their fall, kept between frames */
static float  s_peak[VIS_BANDS];
static int    s_peak_ready;
static double s_peak_t;

static void peaks_track(const UiModel *m)
{
    double dt = s_peak_ready ? m->elapsed_sec - s_peak_t : 0.0;
    int    i;

    if (dt < 0.0 || dt > 0.5)
        dt = 0.10;
    for (i = 0; i < VIS_BANDS; i++) {
        float b = m->vis_bands[i];

        if (!s_peak_ready || b > s_peak[i])
            s_peak[i] = b;
        else {
            s_peak[i] -= (float)(dt * 0.55);
            if (s_peak[i] < 0.0f)
                s_peak[i] = 0.0f;
        }
    }
    s_peak_ready = 1;
    s_peak_t = m->elapsed_sec;
}

static double band_at(const UiModel *m, double u)
{
    double bi = u * (double)(VIS_BANDS - 1);
    int    b0 = (int)bi, b1 = b0 + 1;
    double f;

    if (b1 >= VIS_BANDS)
        b1 = VIS_BANDS - 1;
    f = bi - b0;
    return (double)m->vis_bands[b0] * (1.0 - f) + (double)m->vis_bands[b1] * f;
}

static double wave_at(const UiModel *m, double u)
{
    double wi = u * (double)(VIS_WAVE - 1);
    int    w0 = (int)wi, w1 = w0 + 1;
    double f;

    if (w1 >= VIS_WAVE)
        w1 = VIS_WAVE - 1;
    f = wi - w0;
    return (double)m->vis_wave[w0] * (1.0 - f) + (double)m->vis_wave[w1] * f;
}

/* ---- what the music is doing, band by band -------------------------------
 * The looks used to read one number: the overall level. That is enough to make
 * a picture breathe and not enough to make it a visualiser - a bass drop and a
 * hi-hat run produced the same frame.
 *
 * The analysis is not here. spectrum.c computes it once a frame - automatic
 * gain, an attack/release envelope per band, a per-band onset with the 150 ms
 * refractory, the group meters and the real beat - and main.c copies it into
 * the model. These helpers only read that, so every style hears the same music
 * and none of them can invent a tempo.
 *
 * band_group: the mean of a fractional slice of the gained spectrum.
 * band_hit:   the loudest onset in that slice, 0..1.
 */
static void band_slice(double lo, double hi, int *b0, int *b1)
{
    int i0 = (int)(lo * (double)(VIS_BANDS - 1));
    int i1 = (int)(hi * (double)(VIS_BANDS - 1));

    if (i0 < 0) i0 = 0;
    if (i0 > VIS_BANDS - 1) i0 = VIS_BANDS - 1;
    if (i1 < i0) i1 = i0;
    if (i1 > VIS_BANDS - 1) i1 = VIS_BANDS - 1;
    *b0 = i0;
    *b1 = i1;
}

static double band_group(const UiModel *m, double lo, double hi)
{
    int    b0, b1, i, n = 0;
    double sum = 0.0;

    band_slice(lo, hi, &b0, &b1);
    for (i = b0; i <= b1; i++) {
        sum += (double)m->vis_bands_agc[i];
        n++;
    }
    return n ? sum / (double)n : 0.0;
}

static double band_hit(const UiModel *m, double lo, double hi)
{
    int    b0, b1, i, n = 0;
    double sum = 0.0;

    band_slice(lo, hi, &b0, &b1);
    for (i = b0; i <= b1; i++) {
        sum += (double)m->vis_onsets[i];
        n++;
    }
    return n ? sum / (double)n : 0.0;
}

/* the palette every look shares: cold cyan through blue to hot pink */
static void art_col(double v, int *r, int *g, int *b)
{
    if (v < 0.5) {
        double t = v * 2.0;

        *r = (int)(40 + t * 40);
        *g = (int)(225 - t * 60);
        *b = (int)(205 + t * 50);
    } else {
        double t = (v - 0.5) * 2.0;

        *r = (int)(80 + t * 175);
        *g = (int)(165 - t * 80);
        *b = (int)(255);
    }
}

/* -------------------------------------------------------------- 3D camera -- */

/* Everything from here on is built in three dimensions: points in world space,
 * a camera that stands somewhere and turns, and a projection onto the canvas.
 *
 * The console's software renderer has no depth buffer, so faces are painter
 * sorted - the caller draws far boxes before near ones - which is exact for a
 * field of separate solids like these and far cheaper than a z-buffer at 1080p.
 * Each face is lit by its own normal against one light, so a box reads as a
 * box: three visible faces, three different shades. */

typedef struct { double x, y, z; } V3;

typedef struct {
    double cy, sy;              /* cos/sin of yaw   */
    double cp, sp;              /* cos/sin of pitch */
    double f;                   /* focal length, in pixels */
    double ox, oy;              /* where the camera axis meets the canvas */
    double ex, ey, ez;          /* where the camera stands */
} Cam;

static double s_fog_near = 4.0, s_fog_far = 40.0;
static int    s_fog_r = 8, s_fog_g = 12, s_fog_b = 24;

/* One light, up and to the left, in world space. */
#define ARTL_X (-0.38)
#define ARTL_Y ( 0.84)
#define ARTL_Z ( 0.39)

static void v3set(V3 *p, double x, double y, double z)
{
    p->x = x;
    p->y = y;
    p->z = z;
}

static V3 v3(double x, double y, double z)
{
    V3 p;

    v3set(&p, x, y, z);
    return p;
}

static void cam_make(Cam *k, double yaw, double pitch, double f,
                     double ox, double oy, double ex, double ey, double ez)
{
    k->cy = fcosd(yaw); k->sy = fsind(yaw);
    k->cp = fcosd(pitch); k->sp = fsind(pitch);
    k->f  = f;
    k->ox = ox; k->oy = oy;
    k->ex = ex; k->ey = ey; k->ez = ez;
}

/* World space to the canvas. 0 means the point is behind the eye: a face with
 * one corner behind the camera is dropped rather than clipped, which is the
 * one thing this renderer deliberately does not do. */
static int cam_proj(const Cam *k, V3 p, double *sx, double *sy, double *z)
{
    double x  = p.x - k->ex, y = p.y - k->ey, dz = p.z - k->ez;
    double rx =  x * k->cy - dz * k->sy;
    double rz =  x * k->sy + dz * k->cy;
    double ry =  y * k->cp - rz * k->sp;
    double rr =  y * k->sp + rz * k->cp;

    if (rr < 0.45)
        return 0;
    *sx = k->ox + rx * k->f / rr;
    *sy = k->oy - ry * k->f / rr;
    *z  = rr;
    return 1;
}

/* One flat-shaded face: lit by its normal, then pulled toward the room's
 * colour as it recedes. That pair is most of what makes a flat fill read as
 * solid geometry. */
static void face3(Cv *c, const Cam *k, const V3 *p, int r, int g, int b, int a)
{
    double xs[4], ys[4], zs[4], zm = 0.0;
    double nx, ny, nz, len, d, shade, fogt, keep;
    int    i, cr, cg, cb;

    for (i = 0; i < 4; i++) {
        if (!cam_proj(k, p[i], &xs[i], &ys[i], &zs[i]))
            return;
        zm += zs[i];
    }
    zm *= 0.25;

    nx = (p[1].y - p[0].y) * (p[2].z - p[0].z) - (p[1].z - p[0].z) * (p[2].y - p[0].y);
    ny = (p[1].z - p[0].z) * (p[2].x - p[0].x) - (p[1].x - p[0].x) * (p[2].z - p[0].z);
    nz = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[1].y - p[0].y) * (p[2].x - p[0].x);
    len = sqrt(nx * nx + ny * ny + nz * nz);
    if (len < 1e-9)
        return;
    d = (nx * ARTL_X + ny * ARTL_Y + nz * ARTL_Z) / len;
    if (d < 0.0)
        d = -d;
    shade = 0.30 + 0.85 * d;

    fogt = (zm - s_fog_near) / (s_fog_far - s_fog_near);
    if (fogt < 0.0) fogt = 0.0;
    if (fogt > 1.0) fogt = 1.0;
    keep = 1.0 - fogt * 0.92;

    cr = (int)((double)r * shade * keep + (double)s_fog_r * fogt * 0.92);
    cg = (int)((double)g * shade * keep + (double)s_fog_g * fogt * 0.92);
    cb = (int)((double)b * shade * keep + (double)s_fog_b * fogt * 0.92);
    cv_poly(c, xs, ys, 4, clampi(cr, 0, 255), clampi(cg, 0, 255),
            clampi(cb, 0, 255), a);
}

/* A box standing on the floor at (x, z), h tall. Only the faces that look at
 * the camera are painted, which is both correct and most of the saving. With
 * refl set the box is also drawn upside down under the floor at quarter
 * strength: the reflection is what sells a polished stage, and a capped one
 * costs a fraction of a full mirror. */
static void box3(Cv *c, const Cam *k, double x, double y, double z,
                 double hw, double h, double hd,
                 int r, int g, int b, int a, int refl)
{
    V3     f[4];
    double x0 = x - hw, x1 = x + hw, z0 = z - hd, z1 = z + hd;
    int    pass;

    for (pass = 0; pass < 2; pass++) {
        double yb, yt;
        int    sa;

        if (pass) {
            double cap = h > 2.4 ? 2.4 : h;

            if (!refl)
                break;
            yb = -y;
            yt = -(y + cap);
            sa = a / 4;
        } else {
            yb = y;
            yt = y + h;
            sa = a;
        }

        if (k->ex > x1) {
            v3set(&f[0], x1, yb, z1); v3set(&f[1], x1, yb, z0);
            v3set(&f[2], x1, yt, z0); v3set(&f[3], x1, yt, z1);
            face3(c, k, f, r, g, b, sa);
        }
        if (k->ex < x0) {
            v3set(&f[0], x0, yb, z0); v3set(&f[1], x0, yb, z1);
            v3set(&f[2], x0, yt, z1); v3set(&f[3], x0, yt, z0);
            face3(c, k, f, r, g, b, sa);
        }
        if (k->ez > z1) {
            v3set(&f[0], x0, yb, z1); v3set(&f[1], x1, yb, z1);
            v3set(&f[2], x1, yt, z1); v3set(&f[3], x0, yt, z1);
            face3(c, k, f, r, g, b, sa);
        }
        if (k->ez < z0) {
            v3set(&f[0], x1, yb, z0); v3set(&f[1], x0, yb, z0);
            v3set(&f[2], x0, yt, z0); v3set(&f[3], x1, yt, z0);
            face3(c, k, f, r, g, b, sa);
        }
        if (!pass && k->ey > y + h) {
            v3set(&f[0], x0, yt, z1); v3set(&f[1], x1, yt, z1);
            v3set(&f[2], x1, yt, z0); v3set(&f[3], x0, yt, z0);
            face3(c, k, f, r + 40, g + 36, b + 30, a);
        }
    }
}

/* The stage in world space: a floor that recedes to a lit horizon, its grid,
 * and dust hanging in the air. Every 3D look starts here, so the bars, the
 * city and the corridor all share one point of view. */
static void art_stage3(Cv *c, const Cam *k, const UiModel *m,
                       int rt, int gt, int bt)
{
    double w = (double)c->w, h = (double)c->h;
    double t = m->elapsed_sec;
    int    i;

    cv_vgrad(c, 0, 0, c->w, c->h, rt, gt, bt, 2, 3, 8);
    cv_soft(c, w * 0.5, h * 0.46, w * 0.60, rt + 45, gt + 85, bt + 140, 58);

    for (i = -22; i <= 22; i += 2) {
        double x0, y0, z0, x1, y1, z1;

        if (cam_proj(k, v3((double)i, 0.0, 1.2), &x0, &y0, &z0) &&
            cam_proj(k, v3((double)i, 0.0, 44.0), &x1, &y1, &z1))
            cv_line(c, x0, y0, x1, y1, 1.2, rt + 45, gt + 90, bt + 145, 24);
    }
    for (i = 1; i <= 16; i++) {
        double z = 1.6 + (double)i * 2.6;
        double x0, y0, z0, x1, y1, z1;
        int    al = 36 - i * 2;

        if (al < 5)
            al = 5;
        if (cam_proj(k, v3(-40.0, 0.0, z), &x0, &y0, &z0) &&
            cam_proj(k, v3( 40.0, 0.0, z), &x1, &y1, &z1))
            cv_line(c, x0, y0, x1, y1, 1.0, rt + 45, gt + 90, bt + 145, al);
    }

    for (i = 0; i < 40; i++) {
        double sx, sy, sz;
        double tw = 0.5 + 0.5 * fsind(t * 1.6 + (double)i * 0.9);
        double px = fmod((double)i * 3.7 + t * ((double)(i % 5) + 1.0) * 0.4, 40.0) - 20.0;

        if (cam_proj(k, v3(px, 0.5 + (double)(i % 9) * 0.85,
                           2.5 + (double)((i * 7) % 38)), &sx, &sy, &sz))
            cv_soft(c, sx, sy, 1.2 + (double)(i % 3) * 0.5, 210, 232, 255,
                    (int)(8 + 26 * tw));
    }
}

/* A shared stage: sky, a horizon that glows, a floor that recedes and slow
 * dust in the air. The flat looks start here, so the picture reads as a place
 * with depth rather than a gradient with shapes floating on it. */
static void art_stage(Cv *c, const UiModel *m, int rt, int gt, int bt)
{
    double w = (double)c->w, h = (double)c->h;
    double horizon = h * 0.60;
    double t = m->elapsed_sec;
    int    i;

    cv_vgrad(c, 0, 0, c->w, c->h, rt, gt, bt, 2, 3, 7);
    cv_soft(c, w * 0.5, horizon, w * 0.62, rt + 40, gt + 75, bt + 120, 52);
    cv_rect(c, 0, (int)horizon, c->w, 2, rt + 80, gt + 125, bt + 180, 80);

    for (i = -12; i <= 12; i++) {
        double x0 = w * 0.5 + (double)i * w * 0.045;
        /* rays stop at the edge of the frame: drawing them out to seven screen
         * widths spent most of the stage's time off-canvas */
        double x1 = w * 0.5 + (double)i * w * 0.55;

        if (x1 < -w * 0.05) x1 = -w * 0.05;
        if (x1 >  w * 1.05) x1 =  w * 1.05;
        cv_line(c, x0, horizon, x1, h, 1.2, rt + 60, gt + 105, bt + 170, 34);
    }
    for (i = 1; i <= 7; i++) {
        double f = (double)i / 7.0;
        double y = horizon + (h - horizon) * f * f;

        cv_line(c, 0, y, w, y, 1.2, rt + 60, gt + 105, bt + 170, 40 - i * 3);
    }

    for (i = 0; i < 44; i++) {
        double sx = fmod((double)i * 137.5 + t * (4.0 + (double)(i % 5)), w);
        double sy = fmod((double)i * 71.3 + t * (1.4 + (double)(i % 3)), h * 0.95);
        double tw = 0.5 + 0.5 * fsind(t * 1.7 + (double)i * 0.9);

        cv_soft(c, sx, sy, 1.0 + (double)(i % 3) * 0.5, 210, 230, 255,
                (int)(10 + 30 * tw));
    }
}

/* ---------------------------------------------------------------- spectrum -- */

/* A wall of lit glass columns standing on the floor, seen from above and a
 * little to the side. The console gets a real perspective row instead of a
 * band of rectangles: every column has a lit face, a shaded side, a white-hot
 * cap and its own reflection in the polished floor. */
/* --------------------------------------------------------------- spectrum -- */

/* A prism on a rock in a night sea. One white beam enters from the left, and
 * the light leaves as a fan of coloured rays: each ray's reach, width and
 * brightness are one band, so the spectrum is something the light does rather
 * than a row of columns standing in a room. The sea carries the fan back up. */
/* --------------------------------------------------------------- spectrum -- */

/* A glass prism standing in a night sea. One white beam goes in from the left;
 * the light comes out as a fan of coloured rays, each ray's reach and brightness
 * one band. The sea returns the fan upside down. */
/* --------------------------------------------------------------- spectrum -- */

/* A glass prism standing in a night sea. One white beam goes in from the left;
 * the light comes out as a fan of coloured rays, each ray's reach and brightness
 * one band. The sea returns the fan upside down. */
/* --------------------------------------------------------------- spectrum -- */

/* The bars, and the water they stand in.
 *
 * Forty-odd bands across the frame, each one a box with a lit top face and a
 * shaded side so the row reads as solid rather than as a row of rectangles.
 * The colour runs across the row rather than up it - teal at the left wing,
 * violet in the middle, magenta at the right - and every bar keeps a peak cap
 * that hangs at its high-water mark and falls when the band does.
 *
 * Above the waterline there is nothing but the bars; below it the same bars
 * run down, dimmer and softer with depth, and the dark between them reads as
 * the water's own black. */

#define SP2_N 44

static unsigned char *s_sp2_plate;
static size_t         s_sp2_cap;
static int            s_sp2_w, s_sp2_h;

static double s_sp2_pk[SP2_N];      /* the caps, held and falling */
static double s_sp2_lv[SP2_N];      /* smoothed levels, so bars settle */
static int    s_sp2_ok;

static void sp2_colour(double u, int *r, int *g, int *b)
{
    /* three stops: teal, violet, magenta */
    static const int c[3][3] = { { 24, 150, 148 }, { 58, 84, 196 },
                                 { 168, 40, 148 } };
    double f = u * 2.0;
    int    i = f >= 1.0 ? 1 : 0;
    double t = f - (double)i;

    if (t > 1.0) t = 1.0;
    if (t < 0.0) t = 0.0;
    *r = (int)((double)c[i][0] + (double)(c[i + 1][0] - c[i][0]) * t);
    *g = (int)((double)c[i][1] + (double)(c[i + 1][1] - c[i][1]) * t);
    *b = (int)((double)c[i][2] + (double)(c[i + 1][2] - c[i][2]) * t);
}

static int sp2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i;

    if (s_sp2_plate && s_sp2_w == c->w && s_sp2_h == c->h)
        return 1;
    if (!s_sp2_plate || s_sp2_cap < need) {
        free(s_sp2_plate);
        s_sp2_plate = cv_alloc(c->w, c->h);
        s_sp2_cap   = s_sp2_plate ? need : 0;
        s_sp2_w = 0;
        s_sp2_h = 0;
    }
    if (!s_sp2_plate)
        return 0;
    s_sp2_w = c->w;
    s_sp2_h = c->h;

    p.p = s_sp2_plate;
    p.w = c->w;
    p.h = c->h;

    /* a dark room with a faint grid to sit the bars against */
    cv_vgrad(&p, 0, 0, p.w, p.h, 12, 16, 30, 7, 9, 18);
    cv_soft(&p, w * 0.5, h * 0.30, w * 0.42, 30, 34, 64, 44);
    for (i = 0; i < 12; i++) {
        double y = h * (0.10 + 0.075 * (double)i);

        cv_line(&p, 0, y, w, y, 1.0, 34, 40, 70, 26);
    }
    for (i = 0; i < 40; i++) {
        double x = w * (double)i / 39.0;

        cv_line(&p, x, h * 0.06, x, h * 0.94, 1.0, 30, 36, 66, 20);
    }
    /* the corners fall away */
    cv_soft(&p, 0, h * 0.5, w * 0.22, 0, 0, 0, 90);
    cv_soft(&p, w, h * 0.5, w * 0.22, 0, 0, 0, 90);
    return 1;
}

static void art_spectrum(Cv *c, const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    double wat = h * 0.600;
    double x0 = w * 0.155, x1 = w * 0.845;
    double pitch = (x1 - x0) / (double)SP2_N;
    double bw = pitch * 0.90;
    int    i;

    if (!sp2_plate(c))
        return;
    memcpy(c->p, s_sp2_plate, (size_t)c->w * (size_t)c->h * 4u);

    if (!s_sp2_ok) {
        for (i = 0; i < SP2_N; i++) {
            s_sp2_lv[i] = 0.3;
            s_sp2_pk[i] = 0.3;
        }
        s_sp2_ok = 1;
    }

    /* the waterline: a horizon line and its haze */
    cv_line(c, 0, wat, w, wat, 1.6, 90, 120, 180, 60);
    cv_soft(c, w * 0.5, wat, w * 0.5, 40, 60, 130, 26);

    for (i = 0; i < SP2_N; i++) {
        double u   = ((double)i + 0.5) / (double)SP2_N;
        double lev = band_at(m, u);
        double bph;
        double top, hgt, x, reach;
        int    r, g, b, rr, gg, bb, j;

        /* each band settles toward its level, and its cap falls slowly */
        s_sp2_lv[i] += (lev - s_sp2_lv[i]) * 0.55;
        if (s_sp2_lv[i] > s_sp2_pk[i])
            s_sp2_pk[i] = s_sp2_lv[i];
        else
            s_sp2_pk[i] -= 0.0016;
        if (s_sp2_pk[i] < s_sp2_lv[i])
            s_sp2_pk[i] = s_sp2_lv[i];

        sp2_colour(u, &r, &g, &b);
        /* bands light up when their own beat lands */
        bph = beat_phase(m);
        {
            double flash = 0.0;

            if (bph < 0.10)
                flash = (1.0 - bph / 0.10) * 0.30;
            r = (int)((double)r * (1.0 + flash));
            g = (int)((double)g * (1.0 + flash));
            b = (int)((double)b * (1.0 + flash));
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
        }

        hgt = h * (0.035 + 0.545 * s_sp2_lv[i] * (0.60 + 0.40 * lv));
        if (hgt < h * 0.012)
            hgt = h * 0.012;
        x   = x0 + pitch * (double)i + (pitch - bw) * 0.5;
        top = wat - hgt;

        rr = r * 3 / 4; gg = g * 3 / 4; bb = b * 3 / 4;   /* the shaded side */

        /* the reflection first, so the bar sits on top of it */
        {
            double rh  = hgt * 0.62;
            int    ya, yb;

            ya = (int)(wat + 2.0);
            yb = (int)(wat + 2.0 + rh);
            for (j = 0; j < 6; j++) {
                double f0 = (double)j / 6.0, f1 = (double)(j + 1) / 6.0;
                int    y0 = (int)(wat + 2.0 + rh * f0);
                int    y1 = (int)(wat + 2.0 + rh * f1);
                int    a  = (int)(150.0 * (1.0 - f0) * (1.0 - f0));

                cv_rect(c, cv_i(x), y0, cv_i(bw), y1 - y0, r, g, b, a);
            }
            (void)ya; (void)yb;
        }

        /* front face: the gradient down the bar, darker at its foot */
        cv_vgrad(c, cv_i(x), cv_i(top), cv_i(bw), cv_i(hgt),
                 r, g, b, (int)((double)r * 0.42), (int)((double)g * 0.42),
                 (int)((double)b * 0.46));
        /* the side face */
        cv_rect(c, cv_i(x + bw * 0.86), cv_i(top), cv_i(bw * 0.14),
                cv_i(hgt), rr, gg, bb, 255);
        /* the top: a lit slab leaning away from the eye */
        {
            double xs[4], ys[4];

            xs[0] = x;                 ys[0] = top;
            xs[1] = x + bw;            ys[1] = top;
            xs[2] = x + bw + w * 0.006; ys[2] = top - h * 0.012;
            xs[3] = x + w * 0.006;      ys[3] = top - h * 0.012;
            cv_poly(c, xs, ys, 4, (int)(r * 0.55 + 96), (int)(g * 0.55 + 96),
                    (int)(b * 0.55 + 106), 255);
            /* the bright edge along the very top */
            cv_line(c, xs[3], ys[3], xs[2], ys[2], 1.6,
                    (int)(r * 0.4 + 150), (int)(g * 0.4 + 150),
                    (int)(b * 0.4 + 160), 220);
        }

        /* the peak cap, held above the bar */
        if (s_sp2_pk[i] > s_sp2_lv[i] + 0.02) {
            double cy = wat - h * (0.035 + 0.545 * s_sp2_pk[i] * (0.60 + 0.40 * lv))
                      - h * 0.013;

            cv_rect(c, cv_i(x), cv_i(cy), cv_i(bw), cv_i(h * 0.007),
                    186, 196, 214, 215);
            cv_rect(c, cv_i(x), cv_i(cy), cv_i(bw), cv_i(h * 0.0025),
                    236, 242, 250, 235);
        }
    }

    /* the water's own face over the reflections, and its ripple lines */
    cv_rect(c, 0, cv_i(wat + 1.0), c->w, c->h - cv_i(wat + 1.0),
            8, 12, 24, 26);
    for (i = 0; i < 7; i++) {
        double y = wat + h * (0.012 + 0.035 * (double)i);

        cv_line(c, 0, y, w, y, 1.0, 60, 90, 150, 26);
    }
}

/* ------------------------------------------------------------------- wave -- */

/* A field of traces receding to the horizon, all sampled from the same
 * waveform and each with its reflection in the floor. The near rows are wide
 * and bright, the far ones thin and dim, and the whole field shares the
 * floor's point of view. */
/* A lake at night. The waveform is the far shore: a ridge of light running the
 * width of the frame, its crest moving with the record, and the water hands it
 * back upside down with the ripples breaking it up. Stars, mist and two black
 * trees give it depth; nothing here is a row of traces in a room. */
static double wv_at(const UiModel *m, double u)
{
    double f, fr;
    int    i0, i1;

    u = u - floor(u);
    f = u * (double)(VIS_WAVE - 1);
    i0 = (int)f;
    i1 = (i0 + 1) % VIS_WAVE;
    fr = f - (double)i0;
    return (double)m->vis_wave[i0] * (1.0 - fr) + (double)m->vis_wave[i1] * fr;
}

/* -------------------------------------------------------------- waveform -- */

/* The wave, drawn as a range of hills.
 *
 * One trace is never enough for this room: the design wants the *history* of
 * the wave visible at once, so the same line is drawn thirty-six times, each
 * copy lifted a little further from the waterline and turned a little further
 * round the phase, until the copies cross one another and the field reads as a
 * ridge of hills rather than a chart. The copies nearest the centre are the
 * newest and the brightest; they fade outwards, additively, so where the ridge
 * gathers the light blooms on its own.
 *
 * The wave itself is three sines and a fine jag, all closed on u = 0 and u = 1:
 * a shape that has no seam at the frame's edge, so the traces can be scanned by
 * phase without a step appearing in the picture. Amplitude, the swing of the
 * ridge and how far the copies reach all follow the level, so a quiet passage is
 * a thin braid and a loud one is a thicket. */

#define WVF_ROWS 26
#define WVF_COLS 480

static unsigned char *s_wvf_plate;
static size_t         s_wvf_cap;
static int            s_wvf_w, s_wvf_h;

/* additive hairline pixel; the gain is worked out once per trace, not per dot */
static void wvf_dot(Cv *c, int x, int y, int dr, int dg, int db)
{
    unsigned char *q;
    int            v;

    if (x < 0 || y < 0 || x >= c->w || y >= c->h)
        return;
    q = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4;
    v = (int)q[0] + dr;
    q[0] = (unsigned char)(v > 255 ? 255 : v);
    v = (int)q[1] + dg;
    q[1] = (unsigned char)(v > 255 ? 255 : v);
    v = (int)q[2] + db;
    q[2] = (unsigned char)(v > 255 ? 255 : v);
}

static int wvf_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i;

    if (s_wvf_plate && s_wvf_w == c->w && s_wvf_h == c->h)
        return 1;
    if (!s_wvf_plate || s_wvf_cap < need) {
        free(s_wvf_plate);
        s_wvf_plate = cv_alloc(c->w, c->h);
        s_wvf_cap   = s_wvf_plate ? need : 0;
        s_wvf_w = 0;
        s_wvf_h = 0;
    }
    if (!s_wvf_plate)
        return 0;
    s_wvf_w = c->w;
    s_wvf_h = c->h;

    p.p = s_wvf_plate;
    p.w = c->w;
    p.h = c->h;

    /* the room: near-black navy, a faint grid, and the haze the ridge sits in */
    cv_vgrad(&p, 0, 0, p.w, p.h, 10, 13, 26, 4, 6, 13);
    cv_soft(&p, w * 0.5, h * 0.50, w * 0.42, 24, 32, 62, 40);
    cv_soft(&p, w * 0.5, h * 0.47, w * 0.26, 30, 42, 78, 26);
    for (i = 1; i < 10; i++) {
        double x = w * (double)i / 10.0;

        cv_line(&p, x, 0, x, h, 1.0, 36, 44, 80, 20);
    }
    for (i = 1; i < 7; i++) {
        double y = h * (double)i / 7.0;

        cv_line(&p, 0, y, w, y, 1.0, 36, 44, 80, 18);
    }
    return 1;
}

static void art_wave(Cv *c, const UiModel *m)
{
    double w   = (double)c->w, h = (double)c->h;
    double lv  = (double)m->vis_level;
    double cy  = h * 0.495;
    double t   = m->elapsed_sec;
    double step = w / (double)(WVF_COLS + 1);
    double amp = h * (0.032 + 0.032 * lv);
    double gap = h * 0.0175 * (0.85 + 0.25 * lv);
    int    k, j;

    if (!wvf_plate(c))
        return;
    memcpy(c->p, s_wvf_plate, (size_t)c->w * (size_t)c->h * 4u);

    for (k = 0; k < WVF_ROWS; k++) {
        double e    = (double)k - (double)(WVF_ROWS - 1) * 0.5;
        double edge = fabs(e) / ((double)(WVF_ROWS - 1) * 0.5);  /* 0 = newest */
        double off  = e * gap;
        double pd   = e * 2.0;
        double fade = 1.0 - edge;
        double ampk = amp * (0.55 + 0.45 * fade) * (0.78 + 0.34 * fabs(fsind(e * 21.0)));
        double base = (0.28 + 0.72 * fade * fade) * (0.40 + 0.60 * lv);
        int    dr, dg, db;
        double py = cy, px = 0.0, xnew;
        int    iy_prev = -1, yi = 0, yp = 0, ys = 0;

        (void)yi; (void)yp;
        dr = (int)((74.0 + 126.0 * fade) * base);
        dg = (int)((112.0 + 110.0 * fade) * base);
        db = (int)((206.0 + 44.0 * fade) * base);
        if (dr > 255) dr = 255;
        if (dg > 255) dg = 255;
        if (db > 255) db = 255;
        if (dr + dg + db < 12)
            continue;

        for (j = 0; j <= WVF_COLS; j++) {
            double u = (double)j * step / w;      /* 0..1 across the frame */
            double v, y;
            int    yi, yp, ys;

            /* three sines and a jag, all whole numbers of cycles across u */
            v = 0.46 * fsind(2520.0 * (u + t * 0.010) + pd)
              + 0.30 * fsind(4100.0 * (u - t * 0.014) + pd * 2.0)
              + 0.16 * fsind(6800.0 * (u + t * 0.022) + pd * 3.0)
              + 0.08 * fsind(11800.0 * (u - t * 0.030) + pd * 4.0);

            y = cy + off + v * ampk;

            xnew = (double)j * step;
            if (j == 0) {
                wvf_dot(c, (int)(xnew + 0.5), (int)(y + 0.5), dr, dg, db);
            } else {
                /* walk every pixel column between the two samples, so the
                 * trace is a line and not a row of dots */
                int ix0 = (int)(px + 0.5), ix1 = (int)(xnew + 0.5);
                double dy = (y - py) / (double)(ix1 - ix0);
                int    ix;

                for (ix = ix0; ix <= ix1; ix++) {
                    int yc = (int)(py + dy * (double)(ix - ix0) + 0.5);

                    wvf_dot(c, ix, yc, dr, dg, db);
                    if (iy_prev >= 0 && (yc - iy_prev > 1 || iy_prev - yc > 1)) {
                        int lo = yc < iy_prev ? yc : iy_prev;
                        int hi = yc < iy_prev ? iy_prev : yc;

                        for (ys = lo + 1; ys < hi; ys++)
                            wvf_dot(c, ix, ys, dr, dg, db);
                    }
                    iy_prev = yc;
                }
            }
            px = xnew;
            py = y;
        }
    }

    /* the ridge's own glow, sitting on the waterline where the copies gather */
    cv_soft(c, w * 0.5, cy, w * 0.30, 40, 70, 130, 30);
    cv_soft(c, w * 0.5, cy + h * 0.012, w * 0.20, 60, 100, 170, 22);
    art_sparks(c, m, 0.0, w, h * 0.10, h * 0.90, 12, 200, 220, 255);
}


/* ----------------------------------------------------------------- radial --- */

/* The lamp room of a lighthouse: one hot core, glass prisms around it, and
 * beams sweeping out through the fog over black water. The spokes are the
 * bands - how many are lit, how far they reach and how fast they turn. */
/* ---------------------------------------------------------------- radial --- */

/* A great Fresnel lens filling a dark tower room.
 *
 * The lens is drawn as what it is: a stack of glass annuli, each one tinted and
 * edged with its own prismatic fringe, bound by iron spokes running from the
 * black hub to the rim. Everything about it is radial, so the angle is the
 * texture coordinate: the glass changes hue around the disc, the fringes sit on
 * every ring edge, and the spokes are gaps in the light at fixed angles. The
 * tower is a baked plate - stone, steel and the wet floor - and the railing is
 * drawn in front of the lens, because in the design it cuts across it. */

#define RA2_SPOKES 24
#define RA2_RINGS  8

static unsigned char *s_ra2_plate;
static size_t         s_ra2_cap;
static int            s_ra2_w, s_ra2_h;

/* the ring glass, hottest toward the middle rings and colder at the rim */
static const double ra2_glass[RA2_RINGS][3] = {
    { 90, 210, 226 }, { 70, 196, 214 }, { 120, 226, 200 }, { 176, 230, 190 },
    { 232, 206, 150 }, { 240, 176, 130 }, { 226, 150, 170 }, { 190, 160, 232 }
};

static int ra2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double cx = w * 0.5, cy = h * 0.42;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, k;

    if (s_ra2_plate && s_ra2_w == c->w && s_ra2_h == c->h)
        return 1;
    if (!s_ra2_plate || s_ra2_cap < need) {
        free(s_ra2_plate);
        s_ra2_plate = cv_alloc(c->w, c->h);
        s_ra2_cap   = s_ra2_plate ? need : 0;
        s_ra2_w = 0;
        s_ra2_h = 0;
    }
    if (!s_ra2_plate)
        return 0;
    s_ra2_w = c->w;
    s_ra2_h = c->h;

    p.p = s_ra2_plate;
    p.w = c->w;
    p.h = c->h;

    /* the tower: near-black stone, with the cold of the lens bled into it */
    cv_vgrad(&p, 0, 0, p.w, p.h, 10, 12, 14, 4, 5, 7);
    cv_ell_soft(&p, cx, cy, w * 0.42, h * 0.52, 26, 32, 40, 80);

    /* the steel arch over the top, and the ribs down both walls */
    for (i = 0; i < 4; i++) {
        double rr = (double)i * w * 0.055;
        cv_ring(&p, cx, h * 0.98, h * (0.92 + rr / h), 3.0 + (double)i,
                40, 46, 52, 200);
    }
    for (k = -1; k <= 1; k += 2) {
        for (i = 0; i < 5; i++) {
            double xx = cx + (double)k * w * (0.30 + 0.085 * (double)i);
            cv_line(&p, xx, h * 0.02, xx + (double)k * w * 0.02, h * 0.80,
                    6.0 - (double)i * 0.8, 26, 30, 34, 255);
            cv_line(&p, xx + (double)k * 1.5, h * 0.02,
                    xx + (double)k * w * 0.02, h * 0.80,
                    1.6, 62, 68, 76, 160);
        }
    }
    cv_rect(&p, 0, cv_i(h * 0.74), p.w, p.h - cv_i(h * 0.74), 4, 5, 7, 255);

    return 1;
}

static void art_radial(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double cx  = w * 0.5, cy = h * 0.42;
    double R   = h * 0.355;
    double yf  = h * 0.735;
    double bass = band_at(m, 0.06) * 0.65 + band_at(m, 0.18) * 0.35;
    double bp  = beat_pulse(m);
    int    x, y, i;

    if (!ra2_plate(c))
        return;
    memcpy(c->p, s_ra2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the glass: solved per pixel inside the rim, because the whole design of
     * it is radial - the angle picks the hue, the radius picks the ring */
    for (y = cv_i(cy - R) - 2; y <= cv_i(cy + R) + 2; y++) {
        for (x = cv_i(cx - R) - 2; x <= cv_i(cx + R) + 2; x++) {
            double dx = ((double)x + 0.5 - cx) / R;
            double dy = ((double)y + 0.5 - cy) / R;
            double r  = sqrt(dx * dx + dy * dy);
            double a, hue, pr, pg, pb, rim, lit, fr, spoke, cr, cg, cb;
            int    ring, band;

            if (r > 1.02)
                continue;
            a = atan2(dy, dx);
            if (r < 0.115) {                       /* the black hub */
                double dk = 1.0 - r / 0.115;

                cv_set(c, x, y, (int)(6 + 30 * dk * dk), (int)(7 + 32 * dk * dk),
                       (int)(9 + 34 * dk * dk), 255);
                continue;
            }
            ring = (int)((r - 0.115) / (0.885 / (double)RA2_RINGS));
            if (ring < 0)
                ring = 0;
            if (ring > RA2_RINGS - 1)
                ring = RA2_RINGS - 1;
            fr = ((r - 0.115) / (0.885 / (double)RA2_RINGS)) - (double)ring;

            /* the prismatic fringe on the ring's edges, and the hue turning
             * with the angle: this is what makes it glass and not a target */
            hue = a * 1.9 + (double)ring * 0.7 + t * 0.12;
            pr = 0.5 + 0.5 * fsind(hue);
            pg = 0.5 + 0.5 * fsind(hue + 2.094);
            pb = 0.5 + 0.5 * fsind(hue + 4.188);

            lit = 0.55 + 0.45 * fsind(a * 5.0 - t * 0.5 + (double)ring)
                + 0.55 * bass;
            rim = 1.0 - fabs(fr * 2.0 - 1.0);
            rim = rim * rim;
            if (fr < 0.05 || fr > 0.95)
                lit *= 0.45;                       /* the iron ring itself */

            /* the spokes: dark bars from the hub to the rim */
            spoke = fmod(a + 6.283185307, 2.0 * 3.141592653 / (double)RA2_SPOKES);
            if (spoke < 0.030 || spoke > 2.0 * 3.141592653
                                        / (double)RA2_SPOKES - 0.014) {
                double base = 12.0 + 26.0 * rim;

                cv_set(c, x, y, (int)base, (int)(base + 2), (int)(base + 4), 255);
                continue;
            }

            cr = (ra2_glass[ring][0] * (0.40 + 0.72 * rim)
                + 170.0 * pr * rim) * lit * 1.30;
            cg = (ra2_glass[ring][1] * (0.40 + 0.72 * rim)
                + 160.0 * pg * rim) * lit * 1.30;
            cb = (ra2_glass[ring][2] * (0.40 + 0.72 * rim)
                + 150.0 * pb * rim) * lit * 1.30;
            if (r > 0.975) {                       /* the bright outer rim */
                cr += 120.0;
                cg += 120.0;
                cb += 130.0;
            }
            if (cr > 255.0) cr = 255.0;
            if (cg > 255.0) cg = 255.0;
            if (cb > 255.0) cb = 255.0;
            cv_set(c, x, y, (int)cr, (int)cg, (int)cb, 255);
        }
    }

    /* the light it throws into the room: spokes of it, hundreds of them, with
     * the ones near the bottom of the disc the brightest */
    for (i = 0; i < 44; i++) {
        double a  = (double)i * 6.283185307 / 44.0;
        double ln = R * (1.7 + 0.9 * fg2_rand((double)i * 0.37));
        double wid = 0.020 + 0.030 * fg2_rand((double)i * 1.9);
        double pulse = 0.55 + 0.45 * fsind((double)i * 1.7 + t * 1.1);
        double low = 0.35 + 0.65 * (0.5 + 0.5 * sin(a));
        double xs[3], ys[3];

        if (a > 1.9 && a < 4.4)                /* the room in front is darker */
            pulse *= 0.55;
        xs[0] = cx + cos(a - wid) * R * 0.96;
        ys[0] = cy + sin(a - wid) * R * 0.96;
        xs[1] = cx + cos(a + wid) * R * 0.96;
        ys[1] = cy + sin(a + wid) * R * 0.96;
        xs[2] = cx + cos(a) * ln;
        ys[2] = cy + sin(a) * ln;
        cv_poly(c, xs, ys, 3, 210, 224, 240,
                (int)(44.0 * pulse * low * (0.6 + 0.8 * lv)));
    }
    cv_soft(c, cx, cy, R * 2.6, 40, 50, 62, (int)(30 + 30 * bp));
    cv_ring(c, cx, cy, R * 1.008, 2.4, 226, 236, 250, (int)(120 + 90 * bp));

    /* the railing across the room, in front of the lens */
    for (i = 0; i < 2; i++) {
        double yy = h * (0.700 + 0.055 * (double)i);

        cv_line(c, 0.0, yy, w, yy, 4.0, 12, 14, 18, 255);
        cv_line(c, 0.0, yy - 1.6, w, yy - 1.6, 1.4, 96, 106, 120, 150);
    }
    for (i = 0; i <= 11; i++) {
        double xx = w * (0.015 + 0.088 * (double)i);

        cv_line(c, xx, h * 0.660, xx, h * 0.760, 3.4, 12, 14, 18, 255);
        cv_line(c, xx + 1.0, h * 0.660, xx + 1.0, h * 0.760, 1.2,
                90, 100, 116, 120);
    }
    cv_line(c, 0.0, h * 0.660, w, h * 0.660, 5.0, 10, 12, 15, 255);

    /* the wet floor: everything above it again, upside down and broken */
    fx_reflect(c, yf, 0.55, 2.4);
    for (i = 0; i < 40; i++) {
        double d = (double)i / 39.0;

        cv_rect(c, 0, cv_i(yf + d * (h - yf)), c->w,
                cv_i((h - yf) / 40.0) + 1, 4, 5, 8,
                (int)(30.0 + 120.0 * d));
    }
    for (i = 0; i < 26; i++) {
        double px = cx + (fg2_rand((double)i * 2.7) - 0.5) * R * 2.4;
        double top = yf + h * 0.01;

        for (y = cv_i(top); y < c->h; y++) {
            double d = ((double)y - top) / (h - top);
            double fl = 0.5 + 0.5 * fsind((double)y * 0.55 + (double)i + t * 2.0);

            cv_add(c, cv_i(px + d * (px - cx) * 0.25), y,
                   240, 236, 220, (int)(26.0 * (1.0 - d) * fl));
        }
    }

    /* dust in the light */
    for (i = 0; i < 40; i++) {
        double a = (double)i * 2.3999632;
        double rr = R * (1.1 + 1.6 * fg2_rand((double)i * 1.3));
        double px = cx + cos(a) * rr;
        double py = cy + sin(a) * rr * 0.8
                  + h * 0.02 * fsind(t * 0.6 + (double)i);

        cv_soft(c, px, py, h * 0.004, 226, 232, 240,
                (int)(10.0 + 30.0 * fg2_rand((double)i * 3.1)));
    }
    art_sparks(c, m, w * 0.2, w * 0.8, h * 0.05, yf, 22, 210, 226, 240);
}

/* ------------------------------------------------------------------ pulse --- */

/* A flooded service tunnel with a heart of light hanging at the far end.
 *
 * The tunnel is solved, not drawn. The bore is a cylinder of radius one round
 * the view axis, the water is a plane a little below it, and the waterline is
 * where the two meet - which is why it curves away to the frame edges instead
 * of cutting the picture with a straight shelf. A rib is a ring at a fixed
 * depth on that cylinder, so ribs crowd at the edges of the frame and open out
 * behind the heart; the panel joints are the same cylinder's long lines. The
 * reflection is the same bore seen through the ripple, solved per pixel from
 * the water point. All of it is baked once into a plate, because geometry that
 * does not move should not be paid for every frame. What is left for the frame
 * is the heart, its halo, the crests the beat pushes out, the steam and the
 * embers. */

#define PU2_RIB   1.60
#define PU2_FAR   15.0
#define PU2_LEV   0.34
#define PU2_HEART 9.0

static unsigned char *s_pu2_plate;
static size_t         s_pu2_cap;
static int            s_pu2_w, s_pu2_h;

/* A cheap hash: the concrete's grain, its mottling, the ripple's unevenness.
 * Frozen into the plate, so none of it costs anything per frame. */
static double pu2_rand(double x, double y)
{
    double s = fsind(x * 37.17 + y * 91.73) * 43758.5453;

    return s - floor(s);
}

/* One point of the bore, given its place on the unit circle and its depth.
 * The concrete is lit by two things only: the heart at the far end, which is
 * warm and falls off with depth, and the strip tube over the near end, which is
 * cold and close. The ribs, the shuttering joints and the two conduits are all
 * shading on that surface rather than shapes laid over it. */
static void pu2_surf(double x, double y, double z,
                     double *cr, double *cg, double *cb)
{
    double th    = atan2(y, x);
    double deg   = fabs(th) * 57.29577951308232;
    double f     = fmod(z, PU2_RIB) / PU2_RIB;
    double joint = fmod(deg, 11.0);
    double shade = 1.0, lip = 0.0, grain, base, w1, w2;

    if (z < 0.02)
        z = 0.02;

    /* the rib, and the shadow it throws on the concrete behind it. The lit
     * edge is deliberately narrow: a wide one is not an edge, it is a stripe
     * of paint down the tunnel. */
    if (f > 0.86)
        shade = 0.34;
    if (f < 0.030) {
        shade = 0.70;
        lip   = 1.0;
    } else if (f < 0.075) {
        shade = 0.26;                       /* the groove behind the lip */
    }

    /* the shuttering: a joint every eleven degrees, the fillet lit */
    if (joint < 0.5)
        shade *= 0.60;
    else if (joint < 1.15)
        shade *= 1.14;

    /* two conduits clamped along the wall for the length of the tunnel */
    if (fabs(deg - 26.0) < 1.05 || fabs(deg - 61.0) < 0.85) {
        shade *= 0.55;
        if (lip < 0.4)
            lip = 0.4;
    }
    if (fabs(deg - 27.4) < 0.32 || fabs(deg - 62.2) < 0.28)
        shade *= 1.40;

    grain = 0.62 * pu2_rand(deg * 0.8, floor(z * 1.15))
          + 0.38 * pu2_rand(deg * 4.0, z * 2.2);
    base  = 28.0 + 30.0 * grain + 26.0 * grain * grain * (0.35 + 0.65 * f);

    w1 = 1.0 / (1.0 + 0.075 * (z - PU2_HEART) * (z - PU2_HEART));
    w2 = 0.60 / (1.0 + 0.55 * (z - 2.1) * (z - 2.1));
    if (z > PU2_FAR) {
        w1 *= PU2_FAR / z;
        w2  = 0.0;
    }

    *cr = base * shade * (0.78 + 2.30 * w1 + 0.60 * w2)
        + lip * (84.0 + 250.0 * w1);
    *cg = base * shade * (0.52 + 1.08 * w1 + 0.66 * w2)
        + lip * (42.0 + 104.0 * w1);
    *cb = base * shade * (0.48 + 0.46 * w1 + 0.82 * w2)
        + lip * (32.0 + 52.0 * w1);
}

/* The water, from the direction of the ray that reached it. The plane is below
 * the axis, so the point is found first, then the mirrored ray is followed
 * back up into the bore and solved against the same cylinder: that is what
 * makes the reflection the tunnel itself and not a painted column. The ripple
 * bends the mirrored ray, so the bore comes back broken into bands. */
static void pu2_water(double dx, double dy,
                      double *cr, double *cg, double *cb)
{
    double t    = PU2_LEV / dy;
    double px   = dx * t;
    double dz   = t - PU2_HEART;
    double dist = sqrt(px * px + dz * dz);
    double rip  = fsind(dist * 2.4 - 0.7);
    double band = 0.5 + 0.5 * rip;
    double ax   = dx + 0.045 * rip;
    double ay   = dy + 0.030 * fsind(dist * 3.3 + 1.2);
    double A    = ax * ax + ay * ay;
    double B    = 2.0 * (px * ax - PU2_LEV * ay);
    double C    = px * px + PU2_LEV * PU2_LEV - 1.0;
    double disc = B * B - 4.0 * A * C;
    double s = 0.0, rr = 0.0, rg = 0.0, rb = 0.0, env, glint;

    if (disc > 0.0 && A > 1e-9) {
        s = (-B + sqrt(disc)) / (2.0 * A);
        if (s > 0.0)
            pu2_surf(px + ax * s, PU2_LEV - ay * s, t + s, &rr, &rg, &rb);
    }
    env   = (0.22 + 0.78 * (t / (t + 3.0))) * (0.38 + 0.62 * (t > 4.0 ? 1.0 : t * 0.25));
    glint = band * band * band * band * band;

    *cr = 6.0 + rr * env * 0.95 + glint * 26.0 * env;
    *cg = 7.0 + rg * env * 0.90 + glint * 22.0 * env;
    *cb = 9.0 + rb * env * 0.85 + glint * 18.0 * env;
}

static int pu2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double f  = w * 0.55;
    double cx = w * 0.5, cy = h * 0.40;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    x, y;

    if (s_pu2_plate && s_pu2_w == c->w && s_pu2_h == c->h)
        return 1;
    if (!s_pu2_plate || s_pu2_cap < need) {
        free(s_pu2_plate);
        s_pu2_plate = cv_alloc(c->w, c->h);
        s_pu2_cap   = s_pu2_plate ? need : 0;
        s_pu2_w     = 0;
        s_pu2_h     = 0;
    }
    if (!s_pu2_plate)
        return 0;
    s_pu2_w = c->w;
    s_pu2_h = c->h;

    p.p = s_pu2_plate;
    p.w = c->w;
    p.h = c->h;

    for (y = 0; y < c->h; y++) {
        double dy = ((double)y + 0.5 - cy) / f;

        for (x = 0; x < c->w; x++) {
            double dx = ((double)x + 0.5 - cx) / f;
            double r2 = dx * dx + dy * dy;
            double cr, cg, cb;

            if (r2 < 1e-9)
                r2 = 1e-9;
            if (dy / sqrt(r2) < PU2_LEV) {
                double z = 1.0 / sqrt(r2);

                pu2_surf(dx * z, dy * z, z, &cr, &cg, &cb);
            } else if (dy > 1e-6) {
                pu2_water(dx, dy, &cr, &cg, &cb);
            } else {
                pu2_surf(0.0, 1.0, PU2_FAR, &cr, &cg, &cb);
            }
            cv_put(&p, x, y, (int)cr, (int)cg, (int)cb);
        }
    }

    /* the strip tube hanging over the near end, its housing and its glow */
    cv_rect(&p, cv_i(cx) - cv_i(w * 0.011), 0, cv_i(w * 0.022), cv_i(h * 0.075),
            26, 24, 24, 255);
    cv_rect(&p, cv_i(cx) - cv_i(w * 0.006), cv_i(h * 0.004),
            cv_i(w * 0.012), cv_i(h * 0.062), 208, 220, 240, 255);
    cv_rect(&p, cv_i(cx) - cv_i(w * 0.003), cv_i(h * 0.006),
            cv_i(w * 0.006), cv_i(h * 0.058), 255, 255, 255, 255);
    cv_soft(&p, cx, h * 0.040, h * 0.20, 190, 206, 236, 46);
    cv_ell_soft(&p, cx, h * 0.040, w * 0.075, h * 0.085, 226, 232, 248, 30);
    cv_ell_soft(&p, cx, cy, w * 0.10, h * 0.16, 190, 84, 46, 40);

    /* the crown of the bore is the farthest thing from the water, and in the
     * design it is the darkest: a graded fall away from the heart's line */
    cv_ell_soft(&p, cx, h * 0.02, w * 0.55, h * 0.22, 6, 4, 4, 120);

    return 1;
}

/* A ring on the water: walked in segments, because the crest of a ripple is a
 * lit edge and a ring of dots is what a ripple looks like when it is not
 * drawn. */
static void pu2_arc(Cv *c, double cx, double cy, double rx, double ry,
                    double ymin, int r, int g, int b, int a)
{
    int    n = cv_i(rx * 1.2) + 70, i;
    double px = cx + rx, py = cy;

    if (a <= 2)
        return;
    if (n > 460)
        n = 460;
    for (i = 1; i <= n; i++) {
        double th = (double)i * 6.283185307179586 / (double)n;
        double x  = cx + cos(th) * rx;
        double y  = cy + sin(th) * ry;

        if (py > ymin && y > ymin)
            cv_line(c, px, py, x, y, 1.7, r, g, b, a);
        px = x;
        py = y;
    }
}

static void art_pulse(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double cx  = w * 0.5, cy = h * 0.40;
    double bp  = beat_pulse(m);
    double rad = h * (0.150 + 0.012 * bp * (0.4 + 0.9 * lv));
    int    i, k;

    if (!pu2_plate(c))
        return;
    memcpy(c->p, s_pu2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the light the heart throws into the air of the tunnel */
    cv_soft(c, cx, cy, rad * 4.8, 150, 58, 30, (int)(20.0 + 26.0 * bp));
    cv_soft(c, cx, cy, rad * 2.6, 236, 104, 56, (int)(40.0 + 50.0 * bp));
    cv_ell_soft(c, cx, cy, rad * 2.3, rad * 2.1, 255, 148, 90,
                (int)(18.0 + 26.0 * bp));

    /* the ringed halo: three thin rings standing off the shell, the innermost
     * the brightest, each with a second faint ring just inside it */
    for (k = 0; k < 3; k++) {
        double rr = rad * (1.18 + 0.36 * (double)k);
        int    al = (int)((104.0 - 26.0 * (double)k) * (0.55 + 0.60 * bp));

        cv_ring(c, cx, cy, rr, 1.7, 255, 170, 112, al);
        cv_ring(c, cx, cy, rr - 1.9, 0.8, 255, 216, 178, al / 2);
    }

    /* the shell: a warm glass ball, brighter at the top where the strip light
     * falls on it, with the core's own glow inside */
    cv_ball(c, cx, cy, rad, 210, 92, 44, 255, 236, 198);
    cv_ell_soft(c, cx, cy - rad * 0.18, rad * 0.90, rad * 0.84,
                255, 150, 86, 86);
    cv_ell_soft(c, cx, cy + rad * 0.34, rad * 0.72, rad * 0.34,
                196, 74, 36, 96);
    cv_ell_soft(c, cx, cy, rad * 0.56, rad * 0.52, 255, 128, 64, 62);
    cv_ell_soft(c, cx, cy + rad * 0.06, rad * 0.26, rad * 0.24,
                255, 222, 182, 150);

    /* the filament shell: meridians over the ball, drawn only where they face
     * the viewer, so the sphere reads as a volume of hot plasma rather than a
     * tangle of white threads on a dark disc */
    for (i = 0; i < 46; i++) {
        double phi0 = (double)i * 2.39996323 + t * 0.10;
        double px = 0.0, py = 0.0, pd = 0.0;
        int    first = 1;

        for (k = 1; k <= 24; k++) {
            double th  = ART_PI * (double)k / 24.0;
            double phi = phi0 + 0.40 * fsind(th * 2.6 + t * 0.5 + (double)i);
            double sx  = rad * fsind(th) * fcosd(phi) * 0.98;
            double sy  = -rad * fcosd(th) * 0.99;
            double dp  = fcosd(th) * fcosd(phi);
            double x   = cx + sx, y = cy + sy;

            if (dp > 0.04 && !first) {
                int al = (int)(dp * (120.0 + 120.0 * bp));

                cv_line(c, px, py, x, y, 1.1 + 1.1 * dp, 255, 188, 126, al);
                if (dp > 0.52)
                    cv_line(c, px, py, x, y, 0.7, 255, 246, 224,
                            (int)(al * 0.60));
            }
            px = x;
            py = y;
            pd = dp;
            first = 0;
        }
    }

    /* the core: one hot point, its bloom, and the four-pointed star a bright
     * source throws */
    cv_soft(c, cx - rad * 0.04, cy + rad * 0.02, rad * 0.42, 255, 226, 186, 150);
    cv_soft(c, cx - rad * 0.04, cy + rad * 0.02, rad * 0.17, 255, 250, 236, 235);
    cv_set(c, cv_i(cx - rad * 0.04), cv_i(cy + rad * 0.02), 255, 255, 250, 255);
            for (i = 0; i < 4; i++) {
        double a0 = (double)i * 1.5707963 + 0.35;
        double rr = rad * (0.16 + 0.10 * bp);

        cv_line(c, cx - rad * 0.04, cy + rad * 0.02,
                cx - rad * 0.04 + cos(a0) * rr,
                cy + rad * 0.02 + sin(a0) * rr * 0.94,
                1.4, 255, 236, 206, (int)(50.0 + 70.0 * bp));
    }

    /* the shell's rim, and the glass edge just inside it */
    cv_ring(c, cx, cy, rad * 0.995, 1.9, 255, 188, 142, 168);
    cv_ring(c, cx, cy, rad * 0.94, 0.8, 255, 126, 68, 70);
    cv_ring(c, cx, cy, rad * 0.66, 1.0, 255, 196, 150, 54);
    cv_ring(c, cx, cy, rad * 0.40, 0.9, 255, 214, 172, 44);
    cv_ring(c, cx, cy, rad * 1.04, 1.3, 200, 88, 52, 96);

    /* ---- the water ------------------------------------------------------- */

    /* the mirror column: the reflection's own light, banded by the swell, so
     * the heart comes down the frame in rungs and not as one clean beam */
    for (k = cv_i(cy) + 1; k < c->h; k++) {
        double d  = ((double)k - cy) / (h - cy);
        double hw = rad * (0.40 + 0.90 * d);
        double b1 = 0.5 + 0.5 * fsind((double)k * 0.26 - t * 3.1);
        double b2 = 0.5 + 0.5 * fsind((double)k * 0.61 + t * 1.7);
        int    al = (int)((52.0 - 26.0 * d) * (0.40 + 0.60 * lv)
                          * (0.30 + 0.44 * b1 + 0.26 * b2));

        if (al <= 2)
            continue;
        cv_rect(c, cv_i(cx - hw), k, cv_i(hw * 2.0), 1, 255, 142, 84, al);
    }

    /* the crests: rings pushed out from the heart's foot, each a lit edge with
     * a dark trough behind it, flattened by the plane they lie on */
    for (i = 0; i < 11; i++) {
        double ph = fmod(t * 0.13 + (double)i / 11.0, 1.0);
        double rx = w * (0.018 + 0.56 * ph);
        double ry = rx * 0.115 + 1.2;
        double br = 0.60 + 0.40 * fsind((double)i * 2.3 + t * 0.9);
        int    al = (int)((128.0 * (1.0 - ph) + 10.0)
                          * (0.55 + 0.45 * lv) * br);

        if (al <= 2)
            continue;
        pu2_arc(c, cx, cy + h * 0.012, rx, ry, cy + 1.0,
                2, 2, 3, (int)(al * 0.55));
        pu2_arc(c, cx, cy + h * 0.014, rx, ry, cy + 1.0,
                255, 184, 136, al);
        pu2_arc(c, cx, cy + h * 0.020, rx * 1.008, ry * 1.03, cy + 1.0,
                255, 216, 180, al / 3);
    }

    /* steam: two banks rising off the water into the heart's light, and the
     * haze it leaves lying across the surface */
    for (i = 0; i < 11; i++) {
        double ph  = fmod(t * 0.10 + (double)i * 0.17, 1.0);
        double sgn = (i % 2) ? 1.0 : -1.0;
        double sx  = cx + sgn * w * (0.040 + 0.028 * (double)(i % 4))
                   + fsind(t * 0.40 + (double)i * 1.9) * w * 0.024;
        double sy  = cy - h * (0.02 + 0.30 * ph);

        cv_ell_soft(c, sx, sy, w * (0.070 + 0.040 * ph), h * 0.080,
                    244, 202, 182, (int)(58.0 + 128.0 * (1.0 - ph)));
    }
    cv_ell_soft(c, cx, cy + h * 0.010, w * 0.34, h * 0.030, 190, 120, 96, 30);

    /* the wet wall at the water's edge, throwing the light back */
    for (i = -1; i <= 1; i += 2)
        cv_ell_soft(c, cx + (double)i * w * 0.30, cy + h * 0.004,
                    w * 0.16, h * 0.022, 210, 118, 78, 40);

    /* the embers the light keeps throwing off */
    art_sparks(c, m, w * 0.16, w * 0.84, h * 0.06, cy + h * 0.05,
               40, 255, 150, 84);
    for (i = 0; i < 10; i++) {
        double ex = cx + fsind(t * 0.5 + (double)i * 2.1)
                  * w * (0.09 + 0.022 * (double)i);
        double ey = cy - h * fmod(0.08 + (double)i * 0.070 + t * 0.030, 0.40);
        double fl = 0.45 + 0.55 * fsind(t * 3.1 + (double)i * 1.3);

        cv_soft(c, ex, ey, h * 0.006 * (1.0 + fl), 255, 170, 96,
                (int)(30.0 + 90.0 * fl));
    }
}

/* ----------------------------------------------------------------- mirror --- */

/* ----------------------------------------------------------------- mirror --- */

/* A flooded colonnade at night: marble columns in true perspective, arches
 * carrying the vault between them, fog lying between the rows, and still water
 * that gives the whole hall back upside down.
 *
 * The hall is solid geometry projected once - each column is a cylinder at a
 * depth, so its width, its plinth and its capital all scale by the same divide
 * and the rows genuinely converge - and baked into a plate. The frame pays for
 * the moon, the fog and the water: the reflection is the baked hall mirrored
 * under the waterline but its float, so the columns come back broken and
 * breathing instead of pasted. */

#define MI2_N   8
#define MI2_X   2.60
#define MI2_R   0.28

static unsigned char *s_mi2_plate;
static size_t         s_mi2_cap;
static int            s_mi2_w, s_mi2_h;

static double mi2_rand(double x, double y)
{
    double s = fsind(x * 27.31 + y * 61.73) * 43758.5453;

    return s - floor(s);
}

/* One column: a shaded cylinder, its plinth, its capital and the marble in it.
 * The shaft is lit from the front, so the light wraps across it and the edges
 * go dark - which is the whole difference between a column and a strip. */
static void mi2_col(Cv *c, double sx, double base, double top, double hw,
                    double fog, double side)
{
    int y0 = cv_i(top), y1 = cv_i(base), y, x;
    int x0 = cv_i(sx - hw), x1 = cv_i(sx + hw) + 1;

    if (y0 < -2) y0 = -2;
    if (y1 > c->h + 2) y1 = c->h + 2;
    for (y = y0; y < y1; y++) {
        double u  = (double)y;
        double plinth = base - (base - top) * 0.155;
        double cap    = top + (base - top) * 0.115;
        double wsh    = hw;

        if (u > plinth)
            wsh = hw * 1.34;
        else if (u < cap)
            wsh = hw * 1.28;
        x0 = cv_i(sx - wsh);
        x1 = cv_i(sx + wsh) + 1;
        if (x0 < 0) x0 = 0;
        if (x1 > c->w) x1 = c->w;
        for (x = x0; x < x1; x++) {
            double nx = ((double)x + 0.5 - sx) / wsh;
            double lit, vein, cr, cg, cb;

            if (nx < -1.0 || nx > 1.0)
                continue;
            lit = 0.26 + 0.86 * sqrt(1.0 - nx * nx)
                + 0.22 * (nx * side < 0.0 ? -nx * side : 0.0);
            vein = mi2_rand(nx * 2.4 + side * 3.0, (double)y * 0.006);
            vein = vein > 0.80 ? 0.66 : (vein > 0.70 ? 0.86 : 1.0);
            if (u > plinth || u < cap)             /* the mouldings, in shadow */
                lit *= 0.82;
            cr = 118.0 * lit * vein;
            cg = 128.0 * lit * vein;
            cb = 150.0 * lit * vein;
            cr += 26.0 * fog;
            cg += 30.0 * fog;
            cb += 40.0 * fog;
            cv_set(c, x, y, (int)cr, (int)cg, (int)cb, 255);
        }
    }
}

static int mi2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double f  = w * 0.55;
    double cx = w * 0.5, cy = h * 0.42;
    double eye = 0.55;                       /* the camera sits low over water */
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    k, side;

    if (s_mi2_plate && s_mi2_w == c->w && s_mi2_h == c->h)
        return 1;
    if (!s_mi2_plate || s_mi2_cap < need) {
        free(s_mi2_plate);
        s_mi2_plate = cv_alloc(c->w, c->h);
        s_mi2_cap   = s_mi2_plate ? need : 0;
        s_mi2_w = 0;
        s_mi2_h = 0;
    }
    if (!s_mi2_plate)
        return 0;
    s_mi2_w = c->w;
    s_mi2_h = c->h;

    p.p = s_mi2_plate;
    p.w = c->w;
    p.h = c->h;

    /* the night behind the hall */
    cv_vgrad(&p, 0, 0, p.w, p.h, 10, 14, 24, 3, 5, 9);

    /* the water table, before anything stands on it */
    cv_rect(&p, 0, cv_i(cy), p.w, p.h - cv_i(cy), 6, 9, 15, 255);

    /* the two rows, far to near, so a near column covers the ones behind it */
    for (k = MI2_N; k >= 0; k--) {
        double z = 5.00 + (double)k * 2.20;
        double top = cy + f * (-2.60) / z;
        double base = cy + f * eye / z;

        for (side = -1; side <= 1; side += 2) {
            double X = (double)side * MI2_X;
            double sx = cx + f * X / z;
            double hw = f * MI2_R / z;
            double fog = 1.0 / (1.0 + 0.09 * z * z);

            if (sx + hw < -60 || sx - hw > w + 60)
                continue;
            mi2_col(&p, sx, base, top, hw, fog, (double)side);

            /* the arcade: the arch this column carries to the next one down
             * the row, receding with the row */
            if (k < MI2_N) {
                double z2 = z + 2.20;
                double sx2 = cx + f * X / z2;
                double top2 = cy + f * (-2.60) / z2;
                double midx = (sx + sx2) * 0.5;
                double midy = (top + top2) * 0.5 - f * 0.55 / z;
                int    i, n = 16;

                for (i = 0; i <= n; i++) {
                    double u = (double)i / n;
                    double x1 = (1 - u) * (1 - u) * sx + 2 * (1 - u) * u * midx
                              + u * u * sx2;
                    double y1 = (1 - u) * (1 - u) * top + 2 * (1 - u) * u * midy
                              + u * u * top2;
                    double tw = 0.09 * f / z;

                    cv_line(&p, x1, y1, x1, y1 + tw, tw,
                            (int)(104 + 44 * fog), (int)(112 + 50 * fog),
                            (int)(132 + 58 * fog), 255);
                }
            }
        }

        /* the vault: one rib across the nave at this depth, springing from
         * both column heads, so the ceiling converges with the floor */
        {
            double lx = cx - f * (MI2_X - 0.02) / z;
            double rx = cx + f * (MI2_X - 0.02) / z;
            double my = top - f * 0.85 / z;
            int    i, n = 26;

            for (i = 0; i <= n; i++) {
                double u = (double)i / n;
                double x1 = (1 - u) * (1 - u) * lx + 2 * (1 - u) * u * cx
                          + u * u * rx;
                double y1 = (1 - u) * (1 - u) * top + 2 * (1 - u) * u * my
                          + u * u * top;
                                    double tw = 0.16 * f / z;
                    double fog = 1.0 / (1.0 + 0.09 * z * z);

                    cv_line(&p, x1, y1, x1, y1 + tw, tw,
                            (int)(74 + 40 * fog), (int)(82 + 46 * fog),
                            (int)(100 + 54 * fog), 255);
                    cv_line(&p, x1, y1 + tw * 0.35, x1, y1 + tw * 0.85, tw * 0.55,
                            (int)(112 + 46 * fog), (int)(120 + 52 * fog),
                            (int)(142 + 60 * fog), 255);
            }
        }
    }

    /* the fog between the rows: it is what gives the hall its depth, and it
     * hangs between the columns rather than over them */
    for (k = 0; k < 7; k++) {
        double rr = 1.0 / (1.0 + 0.22 * (double)(k + 1) * 2.2);
        cv_ell_soft(&p, cx, cy + h * 0.02,
                    w * (0.22 + 0.09 * (double)k), h * (0.10 + 0.035 * (double)k),
                    150, 168, 200, (int)(16 + 26 * rr));
    }

    return 1;
}

static void art_mirror(Cv *c, const UiModel *m)
{
    double t   = m->elapsed_sec;
    double lv  = (double)m->vis_level;
    double w   = (double)c->w, h = (double)c->h;
    double cx  = w * 0.5;
    double y_w = h * 0.42;
    int    i;

    if (!mi2_plate(c))
        return;
    memcpy(c->p, s_mi2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the moon: a cold source in the upper left, with its shaft down the fog */
    cv_soft(c, w * 0.185, h * 0.115, h * 0.10, 196, 214, 246, 110);
    cv_ball(c, w * 0.185, h * 0.115, h * 0.020, 226, 238, 255, 255, 255, 255);
    cv_soft(c, w * 0.185, h * 0.115, h * 0.032, 255, 255, 255, 200);
    cv_poly(c, (double[]){ w * 0.17, w * 0.205, w * 0.46, w * 0.33 },
               (double[]){ h * 0.13, h * 0.13, h * 0.60, h * 0.50 }, 4,
            190, 206, 240, 15);
    cv_beam_add(c, w * 0.185, h * 0.13, w * 0.40, h * 0.56,
                h * 0.012, h * 0.09, 206, 220, 248, 17);

    /* the water takes the hall down, and the swell breaks it */
    fx_reflect(c, y_w, 0.94, 1.2 + 0.55 * fsind(t * 0.6));

    /* the reflection is colder and darker than the thing reflected, and the
     * fog lies on it in bands */
    for (i = 0; i < 30; i++) {
        double d = (double)i / 29.0;
        int    y = cv_i(y_w + d * (h - y_w));

        cv_rect(c, 0, y, c->w, cv_i((h - y_w) / 30.0) + 1, 5, 8, 14,
                (int)(26.0 + 60.0 * d));
    }
    for (i = 0; i < 8; i++) {
        double ph = fmod(t * 0.05 + (double)i * 0.19, 1.0);
        double fy = y_w + (h - y_w) * (0.12 + 0.80 * ph);
        double fx = w * (0.16 + 0.70 * mi2_rand((double)i, 2.0))
                  + fsind(t * 0.20 + (double)i) * w * 0.03;

        cv_ell_soft(c, fx, fy, w * (0.16 + 0.06 * (double)(i % 3)),
                    h * 0.035, 168, 186, 216,
                    (int)(12.0 + 26.0 * (1.0 - ph)));
    }

    /* the surface: fine horizontal glints, and the light breathing with it */
    for (i = 0; i < 90; i++) {
        double py = y_w + (h - y_w) * mi2_rand((double)i, 1.0);
        double px = w * mi2_rand((double)i, 3.0)
                  + fsind(t * 0.8 + (double)i) * w * 0.012;
        double len = w * (0.01 + 0.03 * mi2_rand((double)i, 5.0));

        cv_line(c, px, py, px + len, py, 1.0, 176, 194, 224,
                (int)(14.0 + 30.0 * lv));
    }

    /* the cold violet in the fog, and the silver on the near columns */
    cv_ell_soft(c, w * 0.50, y_w + h * 0.24, w * 0.34, h * 0.12,
                96, 96, 150, 22);
    cv_ell_soft(c, w * 0.02, h * 0.55, w * 0.14, h * 0.40, 120, 132, 168, 24);
    cv_ell_soft(c, w * 0.98, h * 0.55, w * 0.14, h * 0.40, 120, 132, 168, 24);
}

/* ---------------------------------------------------------------- blocks -- */

/* Blocks standing on a black mirror.
 *
 * A bar chart seen from a low corner: three rows of columns walking away to the
 * right, every column a solid box - a lit top slab, a front face that fades
 * down into the floor, a shaded right side - and the whole field reflected in
 * the glass underneath it.
 *
 * The order is the geometry. The far row is drawn first, then the middle, then
 * the near one, and inside a row the boxes are drawn left to right, so each one
 * covers the box behind it. The camera walks slowly round the corner, which
 * moves the shear between the rows and the scale of the whole field together. */

#define BK2_COLS 13
#define BK2_ROWS 3

static unsigned char *s_bk2_plate;
static size_t         s_bk2_cap;
static int            s_bk2_w, s_bk2_h;
static double         s_bk2_lv[BK2_COLS * BK2_ROWS];
static double         s_bk2_pk[BK2_COLS * BK2_ROWS];
static int            s_bk2_ok;

/* the colour runs along the row: teal at the left, magenta at the right */
static void bk2_colour(double u, int *r, int *g, int *b)
{
    static const int c[4][3] = { { 40, 132, 130 }, { 46, 100, 176 },
                                 { 104, 74, 168 }, { 172, 64, 136 } };
    double f = u * 3.0;
    int    i = (int)f;
    double t = f - (double)i;

    if (i > 2) { i = 2; t = 1.0; }
    *r = (int)((double)c[i][0] + (double)(c[i + 1][0] - c[i][0]) * t);
    *g = (int)((double)c[i][1] + (double)(c[i + 1][1] - c[i][1]) * t);
    *b = (int)((double)c[i][2] + (double)(c[i + 1][2] - c[i][2]) * t);
}

static int bk2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i;

    if (s_bk2_plate && s_bk2_w == c->w && s_bk2_h == c->h)
        return 1;
    if (!s_bk2_plate || s_bk2_cap < need) {
        free(s_bk2_plate);
        s_bk2_plate = cv_alloc(c->w, c->h);
        s_bk2_cap   = s_bk2_plate ? need : 0;
        s_bk2_w = 0;
        s_bk2_h = 0;
    }
    if (!s_bk2_plate)
        return 0;
    s_bk2_w = c->w;
    s_bk2_h = c->h;

    p.p = s_bk2_plate;
    p.w = c->w;
    p.h = c->h;

    /* the room: near-black, a far glow and two raking beams */
    cv_vgrad(&p, 0, 0, p.w, p.h, 12, 14, 26, 5, 6, 12);
    cv_soft(&p, w * 0.58, h * 0.18, w * 0.42, 38, 44, 88, 40);
    cv_beam_add(&p, w * 0.06, 0, w * 0.42, h * 0.74,
                w * 0.004, w * 0.030, 120, 140, 220, 16);
    cv_beam_add(&p, w * 0.90, 0, w * 0.64, h * 0.72,
                w * 0.004, w * 0.026, 150, 120, 200, 14);

    /* the floor: black glass with its grid running away to the right */
    cv_vgrad(&p, 0, cv_i(h * 0.66), p.w, cv_i(h * 0.34), 20, 20, 28, 6, 6, 10);
    for (i = 0; i < 12; i++) {
        double y = h * (0.665 + 0.029 * (double)i);

        cv_line(&p, 0, y, w, y, 1.0, 40, 48, 72, 24);
    }
    for (i = 0; i < 15; i++) {
        double xb = w * (0.02 + 0.068 * (double)i);
        double xt = w * (0.30 + 0.034 * (double)i);

        cv_line(&p, xt, h * 0.660, xb, h, 1.0, 36, 44, 70, 20);
    }
    return 1;
}

/* one column: the front face from (x-hw, y-ht) down to the floor at y, the top
 * slab leaning away up-right by (ox, oy), and the shaded right side. */
static void bk2_box(Cv *c, double x, double y, double hw, double ht,
                    double ox, double oy, int r, int g, int b, int top_glow)
{
    double xs[4], ys[4];

    /* front */
    xs[0] = x - hw; ys[0] = y - ht;
    xs[1] = x + hw; ys[1] = y - ht;
    xs[2] = x + hw; ys[2] = y;
    xs[3] = x - hw; ys[3] = y;
    cv_vgrad(c, cv_i(xs[0]), cv_i(ys[0]), cv_i(hw * 2.0), cv_i(ht),
             (int)(r * 0.92 + 14), (int)(g * 0.92 + 14), (int)(b * 0.92 + 18),
             (int)(r * 0.30), (int)(g * 0.30), (int)(b * 0.36));

    /* right side */
    xs[0] = x + hw;        ys[0] = y - ht;
    xs[1] = x + hw + ox;   ys[1] = y - ht - oy;
    xs[2] = x + hw + ox;   ys[2] = y - oy;
    xs[3] = x + hw;        ys[3] = y;
    cv_poly(c, xs, ys, 4, (int)(r * 0.46), (int)(g * 0.46), (int)(b * 0.52), 255);

    /* top slab: the design's tops are the brightest thing in the frame, near
     * white wherever the column is, so the lift is large and nearly flat */
    xs[0] = x - hw;        ys[0] = y - ht;
    xs[1] = x + hw;        ys[1] = y - ht;
    xs[2] = x + hw + ox;   ys[2] = y - ht - oy;
    xs[3] = x - hw + ox;   ys[3] = y - ht - oy;
    cv_poly(c, xs, ys, 4,
            (int)(r * 0.30 + 172) , (int)(g * 0.28 + 180),
            (int)(b * 0.26 + 178), 255);
    /* the bevel: the front edge of the slab catches the room */
    cv_line(c, xs[0], ys[0], xs[1], ys[1], 1.8,
            (int)(r * 0.40 + 170), (int)(g * 0.36 + 186),
            (int)(b * 0.34 + 184), 200 + top_glow / 3);
    cv_line(c, xs[1], ys[1], xs[2], ys[2], 1.3,
            (int)(r * 0.42 + 120), (int)(g * 0.38 + 134),
            (int)(b * 0.36 + 132), 170);
}

/* The field's height comes from the shared analysis: the band's enveloped
 * level, lifted by how far that band is spiking over its own average. The
 * per-column multiplier that used to sit here (0.30 + 1.25*|sin(i*47.3)|
 * times a per-call smoothing) made the row a decorative serration: two
 * different tracks drew the same skyline over the same spectrum.
 *
 * One lookup for every per-band array: the level, the relative punch and the
 * onset are all read by band position, so the caller names the array and the
 * interpolation is written once. */
static double band_lin(const float *v, double u)
{
    double bi = u * (double)(VIS_BANDS - 1);
    int    b0 = (int)bi, b1 = b0 + 1;
    double f;

    if (b0 < 0) b0 = 0;
    if (b0 > VIS_BANDS - 1) b0 = VIS_BANDS - 1;
    if (b1 > VIS_BANDS - 1) b1 = VIS_BANDS - 1;
    f = bi - (double)b0;
    return (double)v[b0] * (1.0 - f) + (double)v[b1] * f;
}

static double bkm_clamp(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static void art_blocks(Cv *c, const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double t  = m->elapsed_sec;
    double bass = (double)m->vis_bass, mid = (double)m->vis_mid;
    double drift = fsind(t * 6.0) * 0.10;          /* the slow walk round */
    double push  = 1.0 + 0.030 * fsind(t * 3.9 + 120.0);
    double cx = w * 0.045 + fsind(t * 5.1) * w * 0.010;
    double baseY = h * 0.815;
    double dx = w * 0.0525 * push;                 /* column pitch, horizontal */
    double dy = h * 0.0085 * push;                 /* column pitch, vertical */
    double hw = w * 0.0235 * push;                 /* half the column's width */
    double ox = hw * 1.10, oy = h * 0.026 * push;   /* the depth, in screen terms */
    double dt;
    int    i, j;

    if (!bk2_plate(c))
        return;
    memcpy(c->p, s_bk2_plate, (size_t)c->w * (size_t)c->h * 4u);

    {
        static double tprev;

        dt = tprev > 0.0 ? t - tprev : 0.016;
        if (dt < 0.0 || dt > 0.5)
            dt = 0.016;
        tprev = t;
    }
    if (!s_bk2_ok) {
        for (i = 0; i < BK2_COLS * BK2_ROWS; i++) {
            s_bk2_lv[i] = 0.35;
            s_bk2_pk[i] = 0.35;
        }
        s_bk2_ok = 1;
    }

    /* The room the design gives the field: a horizon behind it and a floor it
     * stands on. Without these 95 % of the frame was a void. */
    cv_soft(c, w * 0.34, baseY - h * 0.16, w * 0.46, 58, 68, 128,
            (int)(14 + 54 * bass));
    cv_soft(c, w * 0.70, baseY - h * 0.02, w * 0.40, 46, 54, 104,
            (int)(10 + 26 * mid));
    for (i = 0; i < 14; i++) {
        double f = (double)i / 13.0;
        double y = baseY + h * 0.010 + h * 0.175 * f * f;

        cv_line(c, 0.0, y, w, y, 1.0, 48, 58, 108,
                (int)(12 + 16 * (1.0 - f)));
    }
    for (i = -7; i <= 7; i++) {
        double x0 = w * 0.5 + (double)i * w * 0.055;
        double x1 = w * 0.5 + (double)i * w * 0.150;

        cv_line(c, x0, baseY + h * 0.010, x1, h, 1.0, 44, 54, 100, 14);
    }

    /* the mirror: the same columns, upside down, fading with depth */
    for (j = BK2_ROWS - 1; j >= 0; j--) {
        for (i = 0; i < BK2_COLS; i++) {
            double u   = (double)i / (double)(BK2_COLS - 1);
            double lev = band_lin(m->vis_bands_agc, u * 0.94 + 0.03);
            double pch = band_lin(m->vis_rel, u * 0.94 + 0.03);
            double x = cx + (double)i * dx + (double)j * (dx * 2.6 + drift * dx);
            double y = baseY - (double)j * h * 0.095 - (double)i * dy;
            double ht;
            int    r, g, b, k;

            lev = lev * (0.72 + 0.22 * bkm_clamp(pch - 0.6, 0.0, 1.6));
            lev = pow(bkm_clamp(lev, 0.0, 1.30), 0.62);
            ht = h * (0.040 + 0.300 * lev) * (1.0 - 0.13 * (double)j);
            if (ht < h * 0.02)
                ht = h * 0.02;
            bk2_colour(u, &r, &g, &b);
            for (k = 0; k < 5; k++) {
                double f0 = (double)k / 5.0, f1 = (double)(k + 1) / 5.0;
                double ya = y + ht * f0, yb = y + ht * f1;
                int    a  = (int)(96.0 * (1.0 - f0) * (1.0 - f0));

                cv_rect(c, cv_i(x - hw), cv_i(ya), cv_i(hw * 2.0),
                        cv_i(yb - ya + 1.0), r, g, b, a);
            }
        }
    }
    /* the glass's own surface over the reflections */
    cv_rect(c, 0, cv_i(baseY + h * 0.004), c->w, c->h, 8, 8, 14, 40);

    /* the columns, far row first */
    for (j = BK2_ROWS - 1; j >= 0; j--) {
        for (i = 0; i < BK2_COLS; i++) {
            double u    = (double)i / (double)(BK2_COLS - 1);
            double lev  = band_lin(m->vis_bands_agc, u * 0.94 + 0.03);
            double pch  = band_lin(m->vis_rel, u * 0.94 + 0.03);
            double hit  = band_lin(m->vis_onsets, u * 0.94 + 0.03);
            double x    = cx + (double)i * dx + (double)j * (dx * 2.6 + drift * dx);
            double y    = baseY - (double)j * h * 0.095 - (double)i * dy;
            double ht;
            int    r, g, b, idx = j * BK2_COLS + i;

            /* the model is already enveloped; the peak cap is the only memory
             * this look keeps, and it decays in seconds rather than frames */
            lev = lev * (0.72 + 0.22 * bkm_clamp(pch - 0.6, 0.0, 1.6));
            lev = pow(bkm_clamp(lev, 0.0, 1.30), 0.62);
            s_bk2_lv[idx] = lev;
            if (lev > s_bk2_pk[idx])
                s_bk2_pk[idx] = lev;
            else {
                s_bk2_pk[idx] -= (float)(dt * 0.55);
                if (s_bk2_pk[idx] < lev)
                    s_bk2_pk[idx] = lev;
            }

            ht = h * (0.040 + 0.300 * s_bk2_lv[idx]) * (1.0 - 0.13 * (double)j);
            if (ht < h * 0.02)
                ht = h * 0.02;
            bk2_colour(u, &r, &g, &b);
            if (j > 0) {                       /* the back rows sit in shade */
                double d = 1.0 - 0.15 * (double)j;

                r = (int)(r * d); g = (int)(g * d); b = (int)(b * d);
            }
            bk2_box(c, x, y, hw, ht, ox, oy, r, g, b, (int)(120.0 * hit));
            /* The band's onset lights the top slab: left columns flash on the
             * low end, right ones on the top end. Only when there is an onset
             * to show - a soft blob per column per frame was the whole of this
             * look's extra cost, and there is nothing to draw at zero. */
            if (hit > 0.03)
                cv_soft(c, x + ox * 0.5, y - ht - oy * 0.5, hw * 1.7,
                        r / 2 + 130, g / 2 + 130, b / 2 + 130,
                        (int)(10 + 76 * hit));
        }
    }

    /* the haze between the field and the far wall */
    cv_soft(c, w * 0.26, h * 0.60, w * 0.24, 60, 70, 120, 18);
    cv_soft(c, w * 0.68, h * 0.52, w * 0.22, 70, 60, 120, 16);
    art_sparks(c, m, 0.0, w, h * 0.10, baseY, 12, 190, 200, 240);
}

/* ------------------------------------------------------------------ scope -- */

/* A dark laboratory with one huge curved phosphor tube set into the wall. The
 * design is a room, not a screen: ducts overhead, a bench of glass on the left,
 * a machine and a bottle on the right, and the green of the tube lying on all
 * of it. So the room and the tube are baked once as a plate, and every frame
 * adds only what moves - the beam, its ghost, the scanlines, the glass glare
 * and the haze - and the light the tube throws into the room on the beat. */

/* the waveform, read between samples: the raw frame of audio the look traces */
static double sc_wave(const UiModel *m, double u)
{
    double f, fr;
    int    i0, i1;

    u = u - floor(u);
    f = u * (double)(VIS_WAVE - 1);
    i0 = (int)f;
    i1 = (i0 + 1) % VIS_WAVE;
    fr = f - (double)i0;
    return (double)m->vis_wave[i0] * (1.0 - fr) + (double)m->vis_wave[i1] * fr;
}

/* The trace itself: the record's own detail, riding a few slow lobes. The
 * design's beam is not a raw waveform - it sweeps in big arcs and carries the
 * fine movement on top - so it is the wave at a third of its rate over three
 * sines that drift out of phase with it. */
static double sc_trace(const UiModel *m, double u, double ph)
{
    double v = sc_wave(m, u * 0.80 + ph * 0.024);
    double s = fsind(u * 9.4 + ph * 0.44) * 0.56
             + fsind(u * 16.6 - ph * 0.31) * 0.26
             + fsind(u * 29.1 + ph * 0.19) * 0.10;

    return v * 0.92 + s * 0.98;
}

/* The tube's place in the canvas, in one function so the plate and the beam
 * cannot drift apart. Fractions of the canvas, never pixels: the look is drawn
 * at whatever step the quality ladder has chosen. */
static void sc_geo(const Cv *c, double *x0, double *y0, double *x1, double *y1,
                   double *rad, double *pad)
{
    *x0  = (double)c->w * 0.165;
    *x1  = (double)c->w * 0.835;
    *y0  = (double)c->h * 0.075;
    *y1  = (double)c->h * 0.805;
    *rad = (double)c->h * 0.058;
    *pad = (double)c->w * 0.015;
}

/* how far a rounded rectangle's edge is inset at row yy */
static double sc_rr_in(double yy, double y0, double y1, double rad)
{
    if (rad <= 0.0)
        return 0.0;
    if (yy < y0 + rad) {
        double d = y0 + rad - yy;

        return d >= rad ? rad : rad - sqrt(rad * rad - d * d);
    }
    if (yy > y1 - rad) {
        double d = yy - (y1 - rad);

        return d >= rad ? rad : rad - sqrt(rad * rad - d * d);
    }
    return 0.0;
}

/* A rounded rectangle filled with a vertical gradient, one scanline at a time.
 * The end pixels of each row take their fractional coverage, so the big corner
 * arcs read as arcs instead of as a staircase - the tube's bezel is the largest
 * curve in the frame and its corners are the first thing the eye finds wrong. */
static void sc_rr_fill(Cv *c, double x0, double y0, double x1, double y1,
                       double rad,
                       int r0, int g0, int b0, int r1, int g1, int b1, int a)
{
    int y, ya, yb;

    if (rad < 0.0)
        rad = 0.0;
    if (x1 <= x0 || y1 <= y0)
        return;
    ya = (int)floor(y0);
    yb = (int)ceil(y1);
    if (ya < 0) ya = 0;
    if (yb > c->h) yb = c->h;
    for (y = ya; y < yb; y++) {
        double yy  = (double)y + 0.5;
        double u   = (yy - y0) / (y1 - y0);
        double ins = sc_rr_in(yy, y0, y1, rad);
        double xl  = x0 + ins, xr = x1 - ins;
        double fl, fr;
        int    xa, xb, cr, cg, cb;

        if (xr <= xl)
            continue;
        if (u < 0.0) u = 0.0;
        if (u > 1.0) u = 1.0;
        cr = (int)((double)r0 + (double)(r1 - r0) * u);
        cg = (int)((double)g0 + (double)(g1 - g0) * u);
        cb = (int)((double)b0 + (double)(b1 - b0) * u);
        fl = xl - floor(xl);
        fr = xr - floor(xr);
        xa = (int)floor(xl);
        xb = (int)floor(xr);
        if (xb >= c->w)
            xb = c->w - 1;
        if (xb < xa)
            continue;
        if (xa < 0)
            xa = 0;
        if (xb > xa)
            cv_rect(c, xa + 1, y, xb - xa, 1, cr, cg, cb, a);
        cv_set(c, xa, y, cr, cg, cb, fl > 0.0 ? (int)((1.0 - fl) * (double)a) : a);
        if (xb != xa)
            cv_set(c, xb, y, cr, cg, cb, (int)(fr * (double)a));
    }
}

static void sc_arc(Cv *c, double cx, double cy, double rad, double a0, double a1,
                   double thick, int r, int g, int b, int a)
{
    int    k, n = 14;
    double px = cx + cos(a0) * rad;
    double py = cy + sin(a0) * rad;

    for (k = 1; k <= n; k++) {
        double aa = a0 + (a1 - a0) * (double)k / (double)n;
        double x  = cx + cos(aa) * rad;
        double y  = cy + sin(aa) * rad;

        cv_line(c, px, py, x, y, thick, r, g, b, a);
        px = x;
        py = y;
    }
}

static void sc_rr_stroke(Cv *c, double x0, double y0, double x1, double y1,
                         double rad, double thick, int r, int g, int b, int a)
{
    const double H = 1.5707963267948966;

    sc_arc(c, x0 + rad, y0 + rad, rad, 2.0 * H, 3.0 * H, thick, r, g, b, a);
    sc_arc(c, x1 - rad, y0 + rad, rad, 3.0 * H, 4.0 * H, thick, r, g, b, a);
    sc_arc(c, x1 - rad, y1 - rad, rad, 0.0, H, thick, r, g, b, a);
    sc_arc(c, x0 + rad, y1 - rad, rad, H, 2.0 * H, thick, r, g, b, a);
    cv_line(c, x0 + rad, y0, x1 - rad, y0, thick, r, g, b, a);
    cv_line(c, x1, y0 + rad, x1, y1 - rad, thick, r, g, b, a);
    cv_line(c, x0 + rad, y1, x1 - rad, y1, thick, r, g, b, a);
    cv_line(c, x0, y0 + rad, x0, y1 - rad, thick, r, g, b, a);
}

/* A pipe seen from the side: a cylinder shaded across its section, with the
 * specular band low on it because the tube below is what lights it. A flat
 * grey bar would read as a beam; the band is what makes it ducting. */
static void sc_pipe_h(Cv *c, double x0, double x1, double y0, double y1,
                      double lit)
{
    int    y, ya, yb;
    double hgt = y1 - y0;

    if (hgt < 2.0 || x1 <= x0)
        return;
    ya = (int)floor(y0);
    yb = (int)ceil(y1);
    if (ya < 0) ya = 0;
    if (yb > c->h) yb = c->h;
    for (y = ya; y < yb; y++) {
        double u    = ((double)y + 0.5 - y0) / hgt;
        double spec = exp(-((u - 0.78) * (u - 0.78)) / 0.0022);
        int    r    = (int)(10.0 + 22.0 * u * u + 118.0 * spec + lit * (8.0 + 34.0 * u));
        int    g    = (int)(11.0 + 27.0 * u * u + 132.0 * spec + lit * (14.0 + 58.0 * u));
        int    b    = (int)(11.0 + 23.0 * u * u + 122.0 * spec + lit * (10.0 + 44.0 * u));

        cv_rect(c, cv_i(x0), y, cv_i(x1 - x0), 1, r, g, b, 255);
    }
    cv_ell_soft(c, x0, (y0 + y1) * 0.5, hgt * 0.09, hgt * 0.50, 5, 7, 7, 235);
    cv_ell_soft(c, x1, (y0 + y1) * 0.5, hgt * 0.09, hgt * 0.50, 5, 7, 7, 235);
}

static void sc_pipe_v(Cv *c, double x0, double x1, double y0, double y1,
                      double lit)
{
    int    x, xa, xb;
    double wid = x1 - x0;

    if (wid < 2.0 || y1 <= y0)
        return;
    xa = (int)floor(x0);
    xb = (int)ceil(x1);
    if (xa < 0) xa = 0;
    if (xb > c->w) xb = c->w;
    for (x = xa; x < xb; x++) {
        double u    = ((double)x + 0.5 - x0) / wid;
        double spec = exp(-((u - 0.72) * (u - 0.72)) / 0.0025);
        int    r    = (int)(10.0 + 20.0 * u * u + 112.0 * spec + lit * (8.0 + 30.0 * u));
        int    g    = (int)(11.0 + 25.0 * u * u + 126.0 * spec + lit * (14.0 + 52.0 * u));
        int    b    = (int)(11.0 + 21.0 * u * u + 116.0 * spec + lit * (10.0 + 40.0 * u));

        cv_rect(c, x, cv_i(y0), 1, cv_i(y1 - y0), r, g, b, 255);
    }
    cv_ell_soft(c, (x0 + x1) * 0.5, y0, wid * 0.50, wid * 0.09, 5, 7, 7, 235);
    cv_ell_soft(c, (x0 + x1) * 0.5, y1, wid * 0.50, wid * 0.09, 5, 7, 7, 235);
}

static void sc_bolt(Cv *c, double x, double y, double rad)
{
    cv_soft(c, x, y, rad * 3.2, 0, 0, 0, 90);
    cv_ball(c, x, y, rad, 26, 30, 29, 120, 156, 142);
}

/* The wall the tube is set into: concrete, stained, with its seams and the
 * grime that collects under the ducts. */
static void sc_wall(Cv *p, double w, double h)
{
    int i;

    cv_vgrad(p, 0, 0, p->w, p->h, 15, 22, 21, 5, 8, 8);

    /* damp patches and the unevenness of poured concrete */
    for (i = 0; i < 26; i++) {
        double ux = fmod((double)i * 0.3819660, 1.0);
        double uy = fmod((double)i * 0.6180340 + 0.13, 1.0);
        double rr = w * (0.020 + 0.055 * fmod((double)i * 0.2360679, 1.0));

        cv_soft(p, ux * w, uy * h, rr, 2, 4, 4, 34);
    }
    for (i = 0; i < 9; i++) {
        double ux = 0.06 + 0.88 * fmod((double)i * 0.4142135 + 0.07, 1.0);
        double uy = 0.12 + 0.70 * fmod((double)i * 0.7320508 + 0.21, 1.0);

        cv_soft(p, ux * w, uy * h, w * 0.045, 30, 44, 38, 14);
    }

    /* the panels: vertical joints either side of the tube, and the horizontal
     * one that runs behind it */
    for (i = 0; i < 4; i++) {
        double x = w * (0.016 + 0.034 * (double)i);

        cv_line(p, x, h * 0.085, x, h * 0.855, 1.2, 3, 5, 5, 165);
        cv_line(p, x + 1.3, h * 0.085, x + 1.3, h * 0.855, 1.0, 34, 46, 41, 26);
        x = w * (0.984 - 0.034 * (double)i);
        cv_line(p, x, h * 0.085, x, h * 0.855, 1.2, 3, 5, 5, 165);
        cv_line(p, x + 1.3, h * 0.085, x + 1.3, h * 0.855, 1.0, 34, 46, 41, 26);
    }
    cv_line(p, 0.0, h * 0.300, w * 0.148, h * 0.300, 1.2, 4, 6, 6, 150);
    cv_line(p, w * 0.852, h * 0.300, w, h * 0.300, 1.2, 4, 6, 6, 150);

    /* the streaks that run down a wall under a cold duct */
    for (i = 0; i < 7; i++) {
        double x = w * (0.045 + 0.135 * (double)i);

        cv_line(p, x, h * 0.100, x + w * 0.004, h * (0.190 + 0.030 * (double)(i % 3)),
                1.4, 2, 4, 4, 70);
    }

    /* the wall around the tube catches its light before anything is in front */
    cv_ell_soft(p, w * 0.5, h * 0.44, w * 0.42, h * 0.44, 26, 112, 78, 104);
    cv_ell_soft(p, w * 0.5, h * 0.80, w * 0.42, h * 0.14, 28, 108, 74, 62);
}

/* The ductwork over the lab, and the thin conduit drops down both walls. */
static void sc_ducts(Cv *p, double w, double h)
{
    int k;

    /* the main run across the ceiling, and its elbow down the left */
    sc_pipe_h(p, -w * 0.03, w * 0.690, -h * 0.010, h * 0.098, 0.85);
    sc_pipe_v(p, w * 0.026, w * 0.104, h * 0.060, h * 0.280, 0.45);
    for (k = 0; k < 6; k++) {
        double x = w * (0.075 + 0.105 * (double)k);

        /* the band irons: a flat collar round the duct */
        cv_rect(p, cv_i(x), cv_i(-h * 0.008), cv_i(w * 0.007),
                cv_i(h * 0.104), 34, 40, 38, 255);
        cv_rect(p, cv_i(x), cv_i(-h * 0.008), cv_i(w * 0.0024),
                cv_i(h * 0.104), 74, 86, 80, 255);
        cv_set(p, cv_i(x + w * 0.0034), cv_i(h * 0.028), 150, 190, 166, 210);
        cv_set(p, cv_i(x + w * 0.0034), cv_i(h * 0.070), 150, 190, 166, 210);
    }
    /* seams along the duct */
    for (k = 0; k < 2; k++)
        cv_line(p, -w * 0.03, h * (0.030 + 0.026 * (double)k),
                w * 0.690, h * (0.030 + 0.026 * (double)k),
                1.0, 60, 74, 68, 46);

    /* the right stack: an elbow that comes down the wall to the bench */
    sc_pipe_h(p, w * 0.780, w * 1.03, -h * 0.010, h * 0.078, 0.55);
    sc_pipe_v(p, w * 0.902, w * 0.992, h * 0.020, h * 0.400, 0.45);
    for (k = 0; k < 2; k++) {
        double y = h * (0.170 + 0.150 * (double)k);

        cv_rect(p, cv_i(w * 0.897), cv_i(y), cv_i(w * 0.100), cv_i(h * 0.011),
                34, 40, 38, 255);
        cv_rect(p, cv_i(w * 0.897), cv_i(y), cv_i(w * 0.100), cv_i(h * 0.0026),
                74, 86, 80, 255);
    }

    /* the thin conduits: one down each side of the tube, with their brackets */
    sc_pipe_v(p, w * 0.868, w * 0.876, h * 0.300, h * 0.845, 0.5);
    sc_pipe_v(p, w * 0.118, w * 0.126, h * 0.185, h * 0.822, 0.5);
    for (k = 0; k < 5; k++) {
        double y = h * (0.360 + 0.105 * (double)k);

        cv_rect(p, cv_i(w * 0.862), cv_i(y), cv_i(w * 0.020), cv_i(h * 0.007),
                24, 28, 27, 255);
        cv_rect(p, cv_i(w * 0.112), cv_i(y), cv_i(w * 0.020), cv_i(h * 0.007),
                24, 28, 27, 255);
    }

    /* two cables sagging off the run */
    for (k = 0; k < 2; k++) {
        double ax = w * (k ? 0.700 : 0.150), bx = w * (k ? 0.880 : 0.330);
        double ay = h * 0.070, by = h * 0.088;
        int    i, n = 20;
        double px = ax, py = ay;

        for (i = 1; i <= n; i++) {
            double u = (double)i / (double)n;
            double x = ax + (bx - ax) * u;
            double y = ay + (by - ay) * u + sin(u * 3.14159) * h * 0.030;

            cv_line(p, px, py, x, y, 1.3, 6, 8, 8, 220);
            cv_line(p, px, py - 1.0, x, y - 1.0, 0.8, 70, 92, 80, 46);
            px = x;
            py = y;
        }
    }
}

/* The tube: recess, bezel, glass, and the tube's own furniture - graticule,
 * scale, shadow-mask stripes. Everything the frame does not move. */
static void sc_tube(Cv *p, double w, double h,
                    double x0, double y0, double x1, double y1,
                    double rad, double pad)
{
    double gx0 = x0 + pad, gx1 = x1 - pad;
    double gy0 = y0 + pad, gy1 = y1 - pad;
    double gr  = rad - pad * 0.55;
    double gw  = gx1 - gx0, gh = gy1 - gy0;
    double cy  = (gy0 + gy1) * 0.5;
    int    i, k;

    /* the recess the tube is set into */
    sc_rr_fill(p, x0 - w * 0.009, y0 - h * 0.012, x1 + w * 0.009, y1 + h * 0.014,
               rad + w * 0.008, 2, 3, 3, 3, 4, 4, 255);
    cv_ell_soft(p, (x0 + x1) * 0.5, y0 - h * 0.008, w * 0.42, h * 0.030, 0, 0, 0, 120);
    cv_ell_soft(p, (x0 + x1) * 0.5, y1 + h * 0.010, w * 0.42, h * 0.028, 0, 0, 0, 140);

    /* the bezel: metal, lit down its lower edge by the tube it holds */
    sc_rr_fill(p, x0, y0, x1, y1, rad, 52, 60, 56, 17, 22, 21, 255);
    for (k = 0; k < 3; k++) {
        double yy = y0 + (y1 - y0) * (0.10 + 0.28 * (double)k);

        cv_line(p, x0 + rad * 0.6, yy, x1 - rad * 0.6, yy, 1.0, 58, 70, 64, 26);
    }
    sc_rr_stroke(p, x0 + 1.4, y0 + 1.4, x1 - 1.4, y1 - 1.4, rad - 1.4, 1.8,
                 108, 128, 116, 70);
    sc_rr_stroke(p, x0, y0, x1, y1, rad, 2.2, 4, 6, 6, 210);
    /* the gasket between bezel and glass */
    sc_rr_stroke(p, gx0 - 3.5, gy0 - 3.5, gx1 + 3.5, gy1 + 3.5, gr + 3.5, 4.0,
                 3, 5, 5, 220);
    sc_rr_stroke(p, gx0 - 1.0, gy0 - 1.0, gx1 + 1.0, gy1 + 1.0, gr + 1.0, 1.4,
                 26, 54, 44, 150);

    /* rivets along the bezel, top and bottom */
    for (k = 0; k < 5; k++) {
        double x = x0 + (x1 - x0) * (0.10 + 0.20 * (double)k);

        sc_bolt(p, x, y0 + pad * 0.46, h * 0.0046);
        sc_bolt(p, x, y1 - pad * 0.46, h * 0.0046);
    }

    /* the glass: a green-black gradient, deepest at the corners */
    sc_rr_fill(p, gx0, gy0, gx1, gy1, gr, 34, 88, 68, 13, 42, 33, 255);
    cv_ell_soft(p, (gx0 + gx1) * 0.5, cy, gw * 0.47, gh * 0.52, 22, 118, 78, 84);
    cv_ell_soft(p, (gx0 + gx1) * 0.5, cy, gw * 0.30, gh * 0.36, 38, 160, 110, 54);
    cv_ell_soft(p, gx0, gy0, gw * 0.30, gh * 0.34, 0, 0, 0, 80);
    cv_ell_soft(p, gx1, gy0, gw * 0.30, gh * 0.34, 0, 0, 0, 80);
    cv_ell_soft(p, gx0, gy1, gw * 0.30, gh * 0.34, 0, 0, 0, 90);
    cv_ell_soft(p, gx1, gy1, gw * 0.30, gh * 0.34, 0, 0, 0, 90);

    /* the shadow-mask stripes: the vertical third of the tube's dot pattern.
     * The horizontal third is the scanlines, which have to be laid over the
     * beam every frame, so they are not in here. */
    for (i = 0; i < (int)(gw / 3.0); i++) {
        double x = gx0 + (double)i * 3.0;

        cv_rect(p, cv_i(x), cv_i(gy0), 1, cv_i(gh), 0, 0, 0, 24);
    }

    /* the graticule: eight columns, six rows, dim enough that the beam owns
     * the picture */
    for (k = 1; k < 8; k++) {
        double x = gx0 + gw * (double)k / 8.0;

        cv_line(p, x, gy0 + gh * 0.05, x, gy1 - gh * 0.05, 1.0, 72, 196, 138, 44);
    }
    for (k = 1; k < 6; k++) {
        double y = gy0 + gh * (double)k / 6.0;

        cv_line(p, gx0 + gw * 0.04, y, gx1 - gw * 0.04, y, 1.0, 72, 196, 138, 38);
    }
    cv_line(p, gx0 + gw * 0.04, cy, gx1 - gw * 0.04, cy, 1.0, 110, 232, 166, 100);

    /* the scale down the left of the glass, with its long and short ticks */
    {
        double ax = gx0 + gw * 0.055;

        cv_line(p, ax, gy0 + gh * 0.10, ax, gy1 - gh * 0.10, 1.0, 74, 186, 132, 64);
        for (k = 0; k <= 26; k++) {
            double y = gy0 + gh * (0.10 + 0.80 * (double)k / 26.0);
            double len = (k % 5 == 0) ? gw * 0.012 : gw * 0.005;

            cv_line(p, ax, y, ax + len, y, 1.0, 74, 186, 132,
                    (k % 5 == 0) ? 100 : 56);
        }
        ax = gx1 - gw * 0.045;
        cv_line(p, ax, gy0 + gh * 0.12, ax, gy1 - gh * 0.12, 1.0, 74, 186, 132, 44);
        for (k = 0; k <= 13; k++) {
            double y = gy0 + gh * (0.12 + 0.76 * (double)k / 13.0);

            cv_line(p, ax - gw * 0.006, y, ax, y, 1.0, 74, 186, 132, 46);
        }
    }

    /* the room's reflection lying on the foot of the glass */
    cv_ell_soft(p, gx0 + gw * 0.20, gy1 - gh * 0.045, gw * 0.18, gh * 0.070,
                3, 6, 6, 130);
    cv_ell_soft(p, gx1 - gw * 0.16, gy1 - gh * 0.035, gw * 0.14, gh * 0.060,
                3, 6, 6, 110);
    cv_ell_soft(p, gx0 + gw * 0.62, gy0 + gh * 0.030, gw * 0.26, gh * 0.045,
                60, 150, 108, 16);

    /* the lip of the tube, catching its own light */
    sc_rr_stroke(p, gx0, gy0, gx1, gy1, gr, 1.6, 74, 214, 152, 110);
}

/* A great mass of dark bench in the foreground, backlit by the tube: a lit
 * edge along the top, a slab, and a front that falls away into the frame. */
static void sc_bench(Cv *p, double w, double h, double x0, double x1,
                     double ytop)
{
    (void)w;
    double ybot = h * 1.02;
    double lip  = h * 0.020;
    double y;
    int    k;

    /* the front face, lit only at its very top */
    for (y = ytop; y < ybot; y += 1.0) {
        double u  = (y - ytop) / (ybot - ytop);
        int    cr = (int)(12.0 - 8.0 * u);
        int    cg = (int)(18.0 - 12.0 * u);
        int    cb = (int)(16.0 - 10.0 * u);

        cv_rect(p, cv_i(x0), cv_i(y), cv_i(x1 - x0), 1, cr, cg, cb, 255);
    }
    /* the top slab, receding from the lit edge into shadow */
    for (y = ytop; y < ytop + lip; y += 1.0) {
        double u  = (y - ytop) / lip;
        int    cr = (int)(26.0 - 14.0 * u);
        int    cg = (int)(40.0 - 22.0 * u);
        int    cb = (int)(34.0 - 19.0 * u);

        cv_rect(p, cv_i(x0), cv_i(y), cv_i(x1 - x0), 1, cr, cg, cb, 255);
    }
    cv_line(p, x0, ytop, x1, ytop, 1.5, 108, 228, 168, 92);
    cv_line(p, x0, ytop - 2.0, x1, ytop - 2.0, 4.0, 60, 190, 132, 22);
    /* the front face: panel joints and the handles of the drawers */
    for (k = 0; k < 5; k++) {
        double x = x0 + (x1 - x0) * (0.16 + 0.17 * (double)k);

        cv_line(p, x, ytop + lip, x, ybot, 1.0, 3, 5, 5, 210);
    }
    cv_line(p, x0, ytop + lip + 5.0, x1, ytop + lip + 5.0, 1.0, 62, 92, 80, 34);
    for (k = 0; k < 3; k++) {
        double x = x0 + (x1 - x0) * (0.20 + 0.26 * (double)k);
        double y = ytop + lip + h * 0.030;

        cv_line(p, x, y, x + (x1 - x0) * 0.10, y, 2.4, 34, 44, 40, 255);
        cv_line(p, x, y - 1.0, x + (x1 - x0) * 0.10, y - 1.0, 1.0,
                96, 140, 118, 60);
    }
}

/* a round-bottom flask: dark glass reading as a silhouette, with the tube's
 * light caught on its shoulder and in the liquid standing in it */
static void sc_flask(Cv *p, double cx, double cy, double rad, double top)
{
    int y;

    /* The neck, tapering out into the shoulder. Two flat lines read as a
     * lollipop; the taper is what makes it glass. */
    cv_taper(p, cx, top, cx, cy - rad * 0.72, rad * 0.20, rad * 0.34,
             12, 34, 28, 255);
    cv_line(p, cx - rad * 0.20, top, cx + rad * 0.20, top, 2.0, 70, 182, 134, 120);
    cv_line(p, cx - rad * 0.34, cy - rad * 0.72, cx + rad * 0.34, cy - rad * 0.72,
            1.0, 44, 112, 86, 90);

    /* the belly: dark green glass, brighter on the shoulder nearest the tube */
    for (y = (int)(cy - rad); y <= (int)(cy + rad); y++) {
        double dy = ((double)y + 0.5 - cy) / rad;
        double hw;

        if (fabs(dy) >= 1.0)
            continue;
        hw = rad * sqrt(1.0 - dy * dy);
        cv_rect(p, cv_i(cx - hw), y, cv_i(hw * 2.0), 1,
                4 + (int)(8.0 * (1.0 - fabs(dy))),
                12 + (int)(20.0 * (1.0 - fabs(dy))),
                10 + (int)(16.0 * (1.0 - fabs(dy))), 255);
        cv_rect(p, cv_i(cx - hw), y, cv_i(hw * 0.30), 1, 2, 5, 5, 120);
        cv_rect(p, cv_i(cx + hw * 0.70), y, cv_i(hw * 0.30), 1, 2, 5, 5, 120);
    }
    /* the rim light: bright where the tube's light lands, almost gone below */
    sc_arc(p, cx, cy, rad * 0.985, 2.55, 4.45, 1.7, 110, 236, 172, 120);
    sc_arc(p, cx, cy, rad * 0.985, 4.45, 6.05, 1.2, 66, 168, 122, 54);
    /* the liquid, with a bright meniscus across it */
    cv_ell_soft(p, cx, cy + rad * 0.46, rad * 0.72, rad * 0.40, 30, 132, 84, 92);
    cv_line(p, cx - rad * 0.44, cy + rad * 0.40, cx + rad * 0.44, cy + rad * 0.40,
            1.4, 96, 220, 160, 110);
    cv_ell_soft(p, cx, cy + rad * 0.56, rad * 0.46, rad * 0.26,
                26, 118, 76, 90);
    /* the highlight down the near side */
    cv_ell_soft(p, cx - rad * 0.42, cy - rad * 0.30, rad * 0.18, rad * 0.34,
                186, 250, 214, 78);
    cv_ell_soft(p, cx + rad * 0.50, cy + rad * 0.10, rad * 0.10, rad * 0.26,
                120, 200, 160, 40);
}

static void sc_bottle(Cv *p, double cx, double top, double bot, double wid)
{
    double body = top + (bot - top) * 0.36;
    double nw   = wid * 0.36;
    double liq  = bot - (bot - body) * 0.56;
    int    y;

    for (y = (int)top; y < (int)bot; y++) {
        double yy = (double)y + 0.5;
        double hw;

        if (yy < body) {
            double u = (yy - top) / (body - top);

            u = u * u * (3.0 - 2.0 * u);            /* the shoulder's roll */
            hw = nw * 0.5 + (wid * 0.5 - nw * 0.5) * u;
        } else {
            double u = (yy - body) / (bot - body);

            hw = wid * 0.5 * (1.0 - 0.055 * u * u);
        }
        {
            double d  = (yy - liq) / (bot - liq);   /* 0 at the surface */
            int    cr = 9, cg = 22, cb = 19;

            if (yy > liq) {                        /* the liquid, seen through */
                double q = d < 0.0 ? 0.0 : d > 1.0 ? 1.0 : d;

                cr = (int)(26.0 - 16.0 * q);
                cg = (int)(74.0 - 40.0 * q);
                cb = (int)(50.0 - 26.0 * q);
            }
            cv_rect(p, cv_i(cx - hw), y, cv_i(hw * 2.0), 1, cr, cg, cb, 255);
            /* the glass turns away at both sides: two dark edges and the
             * highlight between them are what make it round */
            cv_rect(p, cv_i(cx - hw), y, cv_i(hw * 0.34), 1, 4, 8, 8, 150);
            cv_rect(p, cv_i(cx + hw * 0.66), y, cv_i(hw * 0.34), 1, 3, 6, 6, 150);
            cv_rect(p, cv_i(cx - hw * 0.66), y, cv_i(hw * 0.10), 1,
                    160, 220, 186, 60);
        }
    }
    /* the meniscus, and the cap that closes the neck */
    cv_line(p, cx - wid * 0.32, liq, cx + wid * 0.32, liq, 1.4,
            140, 232, 178, 150);
    cv_ell_soft(p, cx - wid * 0.14, liq - 3.0, wid * 0.16, 3.4,
                150, 244, 188, 96);
    cv_rect(p, cv_i(cx - nw * 0.44), cv_i(top - (bot - top) * 0.044),
            cv_i(nw * 0.88), cv_i((bot - top) * 0.056), 22, 30, 27, 255);
    cv_line(p, cx - nw * 0.44, top - (bot - top) * 0.044,
            cx + nw * 0.44, top - (bot - top) * 0.044, 1.0,
            92, 124, 106, 110);
    cv_line(p, cx - nw * 0.52, top - (bot - top) * 0.016,
            cx + nw * 0.52, top - (bot - top) * 0.016, 1.0,
            20, 30, 27, 190);
}

/* a boxy instrument on the bench: dark face, a lit top edge, a small screen,
 * knobs and one live indicator */
static void sc_machine(Cv *p, double w, double h,
                       double x0, double x1, double y0, double y1, int led)
{
    (void)w;
    double bw = x1 - x0, bh = y1 - y0;
    int    k;

    cv_rect(p, cv_i(x0), cv_i(y0), cv_i(bw), cv_i(bh), 10, 14, 14, 255);
    cv_rect(p, cv_i(x0), cv_i(y0), cv_i(bw), cv_i(bh * 0.10), 24, 31, 29, 255);
    cv_line(p, x0, y0, x1, y0, 1.4, 104, 178, 142, 96);
    cv_rect(p, cv_i(x0 + bw * 0.04), cv_i(y0 + bh * 0.14),
            cv_i(bw * 0.92), cv_i(bh * 0.82), 6, 9, 9, 255);
    for (k = 0; k < 7; k++) {
        double y = y0 + bh * (0.56 + 0.050 * (double)k);

        cv_line(p, x0 + bw * 0.10, y, x1 - bw * 0.10, y, 1.0, 22, 30, 28, 255);
    }
    cv_line(p, x0 + bw * 0.06, y0 + bh * 0.20, x1 - bw * 0.06,
            y0 + bh * 0.20, 1.0, 74, 118, 100, 54);
    cv_ring(p, x0 + bw * 0.72, y0 + bh * 0.34, bw * 0.055, 1.4,
            96, 140, 122, 90);
    cv_ring(p, x0 + bw * 0.86, y0 + bh * 0.34, bw * 0.040, 1.4,
            96, 140, 122, 70);
    if (led) {
        cv_ball(p, x0 + bw * 0.48, y0 + bh * 0.245, h * 0.0045,
                210, 40, 34, 255, 210, 190);
        cv_soft(p, x0 + bw * 0.48, y0 + bh * 0.245, h * 0.020, 255, 40, 30, 130);
    }
}

/* a lab stand: rod, foot, and the ring the glass hangs in */
static void sc_stand(Cv *p, double w, double h, double rodx, double topy,
                     double platy, double platr)
{
    (void)w;
    cv_line(p, rodx, topy, rodx, h * 0.845, 3.0, 9, 12, 12, 255);
    cv_line(p, rodx + 1.1, topy, rodx + 1.1, h * 0.845, 1.0, 66, 110, 92, 66);
    cv_line(p, rodx - platr * 0.9, h * 0.845, rodx + platr * 0.9, h * 0.845,
            3.4, 7, 10, 10, 255);
    cv_ell_soft(p, rodx + platr * 0.20, platy, platr, platr * 0.20,
                34, 44, 40, 255);
    cv_ell_soft(p, rodx + platr * 0.20, platy - platr * 0.07,
                platr * 0.88, platr * 0.11, 92, 148, 118, 80);
    cv_line(p, rodx, platy, rodx + platr * 1.10, platy, 1.6,
            70, 126, 100, 120);
}

/* The laboratory floor of the frame: a console under the tube between the two
 * benches, its switch plate, the skirting and the floor catching green. */
static void sc_under(Cv *p, double w, double h)
{
    cv_rect(p, 0, cv_i(h * 0.802), p->w, (int)(h * 0.098), 9, 13, 12, 255);
    cv_rect(p, 0, cv_i(h * 0.900), p->w, (int)(h * 0.018), 4, 6, 6, 255);
    cv_rect(p, 0, cv_i(h * 0.918), p->w, (int)(h * 0.10), 4, 5, 5, 255);
    cv_line(p, 0, h * 0.802, w, h * 0.802, 1.0, 30, 46, 39, 120);
    cv_line(p, 0, h * 0.902, w, h * 0.902, 1.0, 34, 50, 43, 40);
    /* the floor's own green, under the tube */
    cv_ell_soft(p, w * 0.5, h * 0.955, w * 0.26, h * 0.045, 18, 72, 50, 54);
    cv_ell_soft(p, w * 0.5, h * 0.935, w * 0.16, h * 0.020, 28, 108, 74, 30);
    /* the light switch, and the cable run along the skirting */
    cv_rect(p, cv_i(w * 0.392), cv_i(h * 0.834), cv_i(w * 0.022),
            cv_i(h * 0.044), 44, 54, 49, 255);
    cv_rect(p, cv_i(w * 0.396), cv_i(h * 0.840), cv_i(w * 0.014),
            cv_i(h * 0.030), 24, 31, 28, 255);
    cv_rect(p, cv_i(w * 0.392), cv_i(h * 0.834), cv_i(w * 0.022),
            cv_i(h * 0.004), 110, 136, 120, 110);
    cv_line(p, w * 0.20, h * 0.905, w * 0.66, h * 0.906, 1.6, 3, 4, 4, 220);
}

/* The doorway at the right edge: the design's one cold-magenta note, and the
 * only light in the room that is not the tube's. */
static void sc_door(Cv *p, double w, double h)
{
    cv_rect(p, cv_i(w * 0.962), cv_i(h * 0.128), cv_i(w * 0.044),
            cv_i(h * 0.690), 8, 4, 8, 255);
    cv_rect(p, cv_i(w * 0.970), cv_i(h * 0.150), cv_i(w * 0.028),
            cv_i(h * 0.640), 38, 14, 30, 255);
    cv_rect(p, cv_i(w * 0.976), cv_i(h * 0.160), cv_i(w * 0.009),
            cv_i(h * 0.600), 78, 26, 56, 255);
    cv_line(p, w * 0.9705, h * 0.150, w * 0.9705, h * 0.800, 1.4,
            18, 10, 16, 255);
    cv_soft(p, w * 0.980, h * 0.44, w * 0.045, 76, 24, 58, 76);
    cv_line(p, w * 0.962, h * 0.128, w * 0.962, h * 0.818, 2.4, 30, 22, 26, 255);
}

static unsigned char *s_scp_plate;
static size_t         s_scp_cap;
static int            s_scp_w, s_scp_h;

/* Builds the room once. Returns 0 if the plate could not be had. */
static int sc_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double x0, y0, x1, y1, rad, pad;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i;

    if (s_scp_plate && s_scp_w == c->w && s_scp_h == c->h)
        return 1;
    if (!s_scp_plate || s_scp_cap < need) {
        free(s_scp_plate);
        s_scp_plate = cv_alloc(c->w, c->h);
        s_scp_cap   = s_scp_plate ? need : 0;
        s_scp_w     = 0;
        s_scp_h     = 0;
    }
    if (!s_scp_plate)
        return 0;
    s_scp_w = c->w;
    s_scp_h = c->h;

    p.p = s_scp_plate;
    p.w = c->w;
    p.h = c->h;

    sc_geo(c, &x0, &y0, &x1, &y1, &rad, &pad);

    sc_wall(&p, w, h);
    sc_ducts(&p, w, h);
    sc_door(&p, w, h);
    sc_tube(&p, w, h, x0, y0, x1, y1, rad, pad);
    sc_under(&p, w, h);

    /* the benches, then what stands on them */
    sc_bench(&p, w, h, -w * 0.010, w * 0.330, h * 0.782);
    sc_bench(&p, w, h, w * 0.690, w * 1.010, h * 0.802);

    /* left bench: the old scope, its cable, a bottle, and glass on a stand */
    sc_machine(&p, w, h, w * 0.006, w * 0.150, h * 0.585, h * 0.782, 1);
    {
        double sx = w * 0.016, sy = h * 0.612, sw = w * 0.074, sh = h * 0.112;

        int    j;

        cv_rect(&p, cv_i(sx), cv_i(sy), cv_i(sw), cv_i(sh), 5, 22, 18, 255);
        cv_ell_soft(&p, sx + sw * 0.5, sy + sh * 0.55, sw * 0.40, sh * 0.40,
                    38, 186, 132, 86);
        for (j = 1; j < 4; j++) {
            cv_line(&p, sx + sw * 0.08, sy + sh * (0.10 + 0.20 * (double)j),
                    sx + sw * 0.92, sy + sh * (0.10 + 0.20 * (double)j),
                    1.0, 70, 180, 132, 46);
            cv_line(&p, sx + sw * (0.10 + 0.20 * (double)j), sy + sh * 0.08,
                    sx + sw * (0.10 + 0.20 * (double)j), sy + sh * 0.92,
                    1.0, 70, 180, 132, 40);
        }
        for (j = 0; j < sw - 2; j += 2) {
            double uu = (double)j / (sw > 2.0 ? sw : 1.0);
            double ly = sy + sh * (0.52 - 0.30 * fsind(uu * 9.0)
                        - 0.10 * fsind(uu * 21.0));

            cv_line(&p, sx + (double)j, ly, sx + (double)j + 2.0,
                    sy + sh * (0.52 - 0.30 * fsind((uu + 0.02) * 9.0)
                               - 0.10 * fsind((uu + 0.02) * 21.0)),
                    1.2, 120, 246, 180, 150);
        }
        cv_line(&p, sx + sw * 0.06, sy + sh * 0.50, sx + sw * 0.94,
                sy + sh * 0.50, 1.0, 90, 210, 156, 70);
        sc_rr_stroke(&p, sx, sy, sx + sw, sy + sh, h * 0.010, 1.4,
                     88, 128, 108, 110);
    }
    sc_bolt(&p, w * 0.116, h * 0.640, h * 0.0095);
    sc_bolt(&p, w * 0.134, h * 0.640, h * 0.0095);
    cv_line(&p, w * 0.150, h * 0.760, w * 0.176, h * 0.786, 1.6,
            12, 22, 18, 255);
    /* shadows seat everything on the slab instead of floating it */
    cv_ell_soft(&p, w * 0.172, h * 0.782, w * 0.024, h * 0.005, 0, 0, 0, 170);
    cv_ell_soft(&p, w * 0.292, h * 0.782, w * 0.048, h * 0.007, 0, 0, 0, 170);
    sc_bottle(&p, w * 0.172, h * 0.672, h * 0.782, w * 0.028);
    /* a bell jar standing on the left bench, its edge crossing the bezel: the
     * design puts one there and it is what gives the near side its depth */
    {
        double dx = w * 0.176, dy = h * 0.698, dr = h * 0.086;
        int    y;

        for (y = (int)(dy - dr); y <= (int)(dy + dr); y++) {
            double dyy = ((double)y + 0.5 - dy) / dr;
            double hw;

            if (fabs(dyy) >= 1.0)
                continue;
            hw = dr * sqrt(1.0 - dyy * dyy);
            cv_rect(&p, cv_i(dx - hw), y, cv_i(hw * 2.0), 1,
                    5 + (int)(7.0 * (1.0 - fabs(dyy))),
                    16 + (int)(18.0 * (1.0 - fabs(dyy))),
                    14 + (int)(15.0 * (1.0 - fabs(dyy))), 210);
        }
        sc_arc(&p, dx, dy, dr * 0.98, 2.70, 4.30, 1.8, 120, 240, 180, 120);
        cv_line(&p, dx - dr * 0.96, dy + dr * 0.92, dx + dr * 0.96, dy + dr * 0.92,
                3.0, 12, 20, 17, 255);
        cv_line(&p, dx - dr * 0.90, dy + dr * 0.80, dx + dr * 0.90, dy + dr * 0.80,
                1.2, 80, 150, 118, 90);
        cv_ell_soft(&p, dx - dr * 0.34, dy - dr * 0.30, dr * 0.20, dr * 0.14,
                    150, 230, 190, 60);
    }

    sc_stand(&p, w, h, w * 0.236, h * 0.395, h * 0.598, w * 0.046);
    sc_flask(&p, w * 0.292, h * 0.700, h * 0.068, h * 0.570);


    /* right bench: the bottle of something lit, the machine, and a flask */
    sc_bottle(&p, w * 0.802, h * 0.628, h * 0.802, w * 0.038);
    sc_stand(&p, w, h, w * 0.735, h * 0.430, h * 0.590, w * 0.044);
    sc_flask(&p, w * 0.762, h * 0.640, h * 0.042, h * 0.520);
    cv_ell_soft(&p, w * 0.918, h * 0.802, w * 0.080, h * 0.007, 0, 0, 0, 180);
    sc_machine(&p, w, h, w * 0.845, w * 0.992, h * 0.558, h * 0.802, 1);
    /* the small tools lying between them, seen edge on */
    for (i = 0; i < 4; i++) {
        double x = w * (0.706 + 0.028 * (double)i);
        double y = h * 0.794;

        cv_line(&p, x, y, x + w * 0.024, y - h * 0.005, 2.4, 9, 12, 12, 255);
        cv_line(&p, x, y - 1.4, x + w * 0.024, y - h * 0.005 - 1.4, 1.0,
                70, 108, 92, 70);
    }

    /* the light the tube throws on the bench tops and the near floor, baked so
     * that the per-frame pass only has to pulse it */
    cv_ell_soft(&p, w * 0.500, h * 0.820, w * 0.330, h * 0.055, 36, 166, 116, 76);
    cv_ell_soft(&p, w * 0.235, h * 0.812, w * 0.090, h * 0.020, 40, 180, 126, 62);
    cv_ell_soft(&p, w * 0.790, h * 0.826, w * 0.090, h * 0.018, 40, 180, 126, 56);

    /* a vignette deep enough to hold the corners down on a TV in a dark room */
    cv_soft(&p, 0.0, 0.0, h * 0.62, 0, 0, 0, 130);
    cv_soft(&p, w, 0.0, h * 0.62, 0, 0, 0, 130);
    cv_soft(&p, 0.0, h, h * 0.55, 0, 0, 0, 110);
    cv_soft(&p, w, h, h * 0.55, 0, 0, 0, 110);

    return 1;
}

/* One pass of the beam across the glass, bowed the way a curved tube bows it. */
static void sc_beam(Cv *c, const UiModel *m,
                    double gx0, double gx1, double gy0, double gy1,
                    double cy, double amp, double ph,
                    double thick, int r, int g, int b, int a)
{
    const int N = 300;
    double px = 0.0, py = 0.0;
    int    i;

    for (i = 0; i <= N; i++) {
        double u    = (double)i / (double)N;
        double x    = gx0 + (gx1 - gx0) * u;
        double bend = (u - 0.5) * (u - 0.5) * (gy1 - gy0) * 0.055;
        double raw  = sc_trace(m, u, ph);
        double v    = raw / (1.0 + 0.34 * fabs(raw));
        double y    = cy + v * amp + bend;

        if (y < gy0 + 3.0) y = gy0 + 3.0;
        if (y > gy1 - 3.0) y = gy1 - 3.0;
        if (i)
            cv_line(c, px, py, x, y, thick, r, g, b, a);
        px = x;
        py = y;
    }
}

static void art_scope(Cv *c, const UiModel *m)
{
    double t  = m->elapsed_sec;
    double lv = (double)m->vis_level;
    double w  = (double)c->w, h = (double)c->h;
    double x0, y0, x1, y1, rad, pad;
    double gx0, gy0, gx1, gy1, gw, gh, cy;
    double bp = beat_pulse(m);
    double amp;
    int    i, k, y;

    if (!sc_plate(c))
        return;
    memcpy(c->p, s_scp_plate, (size_t)c->w * (size_t)c->h * 4u);
    sc_geo(c, &x0, &y0, &x1, &y1, &rad, &pad);
    gx0 = x0 + pad;
    gx1 = x1 - pad;
    gy0 = y0 + pad;
    gy1 = y1 - pad;
    gw  = gx1 - gx0;
    gh  = gy1 - gy0;
    cy  = (gy0 + gy1) * 0.5;

    /* The tube's light on the room, on the beat: the benches below it, the wall
     * either side, the haze in front of it. */
    {
        double gl = 0.40 + 0.30 * lv + 0.30 * bp;

        cv_ell_soft(c, w * 0.500, gy1 + h * 0.045, w * 0.32, h * 0.075,
                    30, 170, 118, (int)(56.0 * gl));
        cv_ell_soft(c, gx0 - w * 0.045, cy, w * 0.075, h * 0.26,
                    22, 132, 92, (int)(34.0 * gl));
        cv_ell_soft(c, gx1 + w * 0.045, cy, w * 0.075, h * 0.26,
                    22, 132, 92, (int)(30.0 * gl));
        cv_ell_soft(c, w * 0.235, h * 0.815, w * 0.085, h * 0.018,
                    40, 190, 130, (int)(30.0 * gl));
        cv_ell_soft(c, w * 0.790, h * 0.830, w * 0.085, h * 0.016,
                    40, 190, 130, (int)(24.0 * gl));
    }

    amp = gh * 0.46 * (0.80 + 0.18 * lv + 0.14 * bp);

    /* the second, fainter trace: the design keeps one for depth, a little
     * above the centre and out of phase with the main beam */
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy + gh * 0.090, amp * 0.40,
            t * 0.86 + 0.37, 1.5, 52, 190, 134, 110);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy + gh * 0.090, amp * 0.40,
            t * 0.86 + 0.37, 4.0, 34, 150, 106, 22);

    /* the baseline the trace crosses */
    for (k = 0; k < 4; k++) {
        double u0 = (double)k / 4.0, u1 = (double)(k + 1) / 4.0;
        double bx0 = gx0 + gw * (0.04 + 0.92 * u0);
        double bx1 = gx0 + gw * (0.04 + 0.92 * u1);
        double by0 = cy + (u0 - 0.5) * (u0 - 0.5) * gh * 0.055;
        double by1 = cy + (u1 - 0.5) * (u1 - 0.5) * gh * 0.055;

        cv_line(c, bx0, by0, bx1, by1, 1.0, 86, 214, 152, 92);
        cv_line(c, bx0, by0, bx1, by1, 3.0, 60, 200, 132, 16);
    }

    /* the phosphor: two ghosts of where the beam has just been, then the glow,
     * the body and the hot core. The ghosts are what make it a beam sweeping a
     * tube rather than a line drawn on a picture. */
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t - 0.22,
            2.8, 36, 190, 128, 14);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t - 0.11,
            3.2, 62, 224, 152, 26);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t,
            22.0, 44, 255, 146, 22);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t,
            11.0, 78, 255, 166, 48);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t,
            3.8, 138, 255, 194, 220);
    sc_beam(c, m, gx0, gx1, gy0, gy1, cy, amp, t,
            1.8, 240, 255, 248, 210);

    /* the curved glass across the front of the tube */
    cv_ell_soft(c, gx0 + gw * 0.28, gy0 + gh * 0.18, gw * 0.38, gh * 0.32,
                176, 226, 204, 26);
    cv_ell_soft(c, gx0 + gw * 0.80, gy0 + gh * 0.74, gw * 0.24, gh * 0.26,
                176, 226, 204, 18);
    cv_ell_soft(c, gx0 + gw * 0.56, gy0 + gh * 0.05, gw * 0.38, gh * 0.075,
                196, 240, 220, 16);
    cv_ell_soft(c, gx0 + gw * 0.52, gy1 - gh * 0.06, gw * 0.30, gh * 0.055,
                150, 210, 184, 18);
    {
        double px = gx0 + gw * 0.06, py = gy0 + gh * 0.10;
        double qx = gx0 + gw * 0.34, qy = gy0 + gh * 0.60;

        cv_line(c, px, py, qx, qy, 30.0, 168, 222, 198, 9);
        cv_line(c, px + gw * 0.04, py, qx + gw * 0.04, qy, 8.0,
                190, 236, 212, 10);
    }

    /* the scanlines: dark rows every third line, cut across everything on the
     * glass, which is what a tube actually does to a trace */
    for (y = (int)floor(gy0); y < (int)ceil(gy1); y += 3) {
        double yy  = (double)y + 0.5;
        double ins = sc_rr_in(yy, gy0, gy1, rad - pad * 0.55);
        double xl  = gx0 + ins, xr = gx1 - ins;

        if (xr <= xl)
            continue;
        cv_rect(c, cv_i(xl), y, cv_i(xr - xl), 1, 0, 0, 0, 84);
    }
    /* the slow refresh band drifting down the glass */
    {
        double roll = fmod(t * 0.14, 1.0);
        double ry   = gy0 + gh * roll;

        cv_ell_soft(c, (gx0 + gx1) * 0.5, ry, gw * 0.55, gh * 0.045,
                    110, 255, 176, 6);
    }
    /* and the dark the tube's own edges collect */
    cv_ell_soft(c, gx0, gy0, gw * 0.16, gh * 0.20, 0, 0, 0, 90);
    cv_ell_soft(c, gx1, gy0, gw * 0.16, gh * 0.20, 0, 0, 0, 90);
    cv_ell_soft(c, gx0, gy1, gw * 0.16, gh * 0.20, 0, 0, 0, 100);
    cv_ell_soft(c, gx1, gy1, gw * 0.16, gh * 0.20, 0, 0, 0, 100);

    /* steam crossing the light, rising off the bench under the tube */
    for (i = 0; i < 9; i++) {
        double ph  = fmod(t * 0.075 + (double)i * 0.137, 1.0);
        double sx  = gx0 + gw * (0.10 + 0.13 * (double)(i % 3)
                    + 0.05 * fsind((double)i * 1.7))
                   + fsind(t * 0.30 + (double)i * 2.1) * w * 0.020;
        double sy  = gy1 + h * 0.055 - (gh * 0.72 + h * 0.055) * ph;

        cv_ell_soft(c, sx, sy, gw * (0.075 + 0.075 * ph), gh * 0.14,
                    116, 190, 158, (int)((46.0 + 62.0 * (1.0 - ph))
                                        * (0.45 + 0.55 * lv)));
    }
    cv_ell_soft(c, (gx0 + gx1) * 0.5, gy1 - gh * 0.02, gw * 0.46, gh * 0.06,
                60, 120, 100, 26);

    /* dust in the beam, and the haze it hangs in */
    art_sparks(c, m, gx0 + gw * 0.02, gx1 - gw * 0.02,
               gy0 + gh * 0.05, gy1 - gh * 0.04, 40, 170, 255, 205);
    for (i = 0; i < 16; i++) {
        double dx = gx0 + gw * fmod(0.13 + (double)i * 0.083, 0.82);
        double dy = gy0 + gh * fmod(0.22 + (double)i * 0.061, 0.62);
        double fl = 0.4 + 0.6 * fsind(t * 1.7 + (double)i * 2.3);

        cv_soft(c, dx, dy, h * 0.0045 * (1.0 + fl), 168, 255, 204,
                (int)(26.0 + 54.0 * fl));
    }

    /* the rod the instrument's light throws on the bench, and the tube's own
     * reflection in the glass bottle */
    cv_ell_soft(c, w * 0.500, gy1 + h * 0.028, w * 0.300, h * 0.014,
                60, 210, 150, (int)(18.0 + 22.0 * bp));
    cv_soft(c, w * 0.053, h * 0.667, h * 0.026, 90, 255, 186,
            (int)(10.0 + 16.0 * lv));
    cv_soft(c, w * 0.960, h * 0.600, h * 0.014, 255, 60, 40,
            (int)(22.0 + 16.0 * bp));
}

/* ------------------------------------------------------------------ orbit --- */


/* An orbit drawn as an ellipse rather than a circle, with the near half lit
 * and the far half fading into the dark. A flat ring reads as a target; a
 * tilted one with a lit front reads as something going round a body in space,
 * which is the whole point of the look. Segmented finely enough that the curve
 * stays smooth at 1080p. */
static void orbit_ring(Cv *c, double cx, double cy, double rad, double tilt,
                       double lv)
{
    int k, n = 128;

    for (k = 0; k < n; k++) {
        double a0  = 6.2831853 * (double)k / (double)n;
        double a1  = 6.2831853 * (double)(k + 1) / (double)n;
        double z0  = sin(a0), z1 = sin(a1);
        double dep = 0.5 + 0.5 * (z0 + z1) * 0.5;
        double x0  = cx + cos(a0) * rad, y0 = cy + z0 * rad * tilt;
        double x1  = cx + cos(a1) * rad, y1 = cy + z1 * rad * tilt;

        cv_line(c, x0, y0, x1, y1, 2.0 + 2.4 * dep,
                40, 70, 140, (int)(26 + 72 * dep));
        cv_line(c, x0, y0, x1, y1, 0.8 + 0.9 * dep,
                110, 150, 225, (int)((30 + 122 * dep) * (0.75 + 0.25 * lv)));
    }
}

/* ----------------------------------------------------------------- orbit -- */

/* A small planet, and everything going round it.
 *
 * Four orbits, each an ellipse tipped into the same shallow perspective, and
 * each carrying its own swarm of moons at its own speed. The moons are drawn in
 * two passes - the ones beyond the planet first, then the planet, then the ones
 * this side of it - so the system has depth instead of looking like dots on a
 * flat ring.
 *
 * Below them the floor: a neon grid running to a horizon line, and the planet's
 * own light in it. The whole frame gets one vertical axis through the planet,
 * which is what makes it read as an instrument rather than a painting. */

#define OR2_ORBITS 4

static unsigned char *s_or2_plate;
static size_t         s_or2_cap;
static int            s_or2_w, s_or2_h;

static int or2_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    i, k;

    if (s_or2_plate && s_or2_w == c->w && s_or2_h == c->h)
        return 1;
    if (!s_or2_plate || s_or2_cap < need) {
        free(s_or2_plate);
        s_or2_plate = cv_alloc(c->w, c->h);
        s_or2_cap   = s_or2_plate ? need : 0;
        s_or2_w = 0;
        s_or2_h = 0;
    }
    if (!s_or2_plate)
        return 0;
    s_or2_w = c->w;
    s_or2_h = c->h;

    p.p = s_or2_plate;
    p.w = c->w;
    p.h = c->h;

    /* the sky: near-black blue with a violet drift behind the planet */
    cv_vgrad(&p, 0, 0, p.w, p.h, 10, 10, 24, 4, 4, 12);
    cv_soft(&p, w * 0.46, h * 0.40, w * 0.30, 44, 26, 66, 52);
    cv_soft(&p, w * 0.60, h * 0.55, w * 0.22, 30, 30, 70, 34);

    /* stars: small, dim, and not evenly spread */
    for (i = 0; i < 260; i++) {
        double x = w * (0.02 + 0.96 * (double)((i * 7919) % 1000) / 1000.0);
        double y = h * (0.02 + 0.92 * (double)((i * 104729) % 997) / 997.0);
        int    a = 26 + (i * 37) % 90;

        cv_add(&p, cv_i(x), cv_i(y), a, a, (int)(a * 1.15), 90);
    }

    /* the floor grid: lines running to the vanishing point, and two shelves */
    for (k = -9; k <= 9; k++) {
        double xh = w * 0.5 + (double)k * w * 0.030;
        double xb = w * 0.5 + (double)k * w * 0.115;

        cv_line(&p, xh, h * 0.615, xb, h * 1.02, 1.0,
                40 + (k == 0 ? 40 : 0), 90, 170, 58);
    }
    for (i = 0; i < 5; i++) {
        double y = h * (0.640 + 0.082 * (double)i * (double)i);

        cv_line(&p, 0, y, w, y, 1.0, 40, 92, 168, 42);
    }
    cv_line(&p, 0, h * 0.615, w, h * 0.615, 1.2, 70, 130, 200, 60);
    return 1;
}

/* one orbit ring: a tipped ellipse, brightening where it comes toward the eye */
static void or2_ring(Cv *c, double cx, double cy, double rx, double ry,
                     double phase, int r, int g, int b)
{
    int i;

    double px = 0.0, py = 0.0;

    for (i = 0; i <= 96; i++) {
        double a  = (double)i / 96.0 * 6.2831853;
        double sa = fsind(a);
        double y  = cy + sa * ry;
        double x  = cx + fcosd(a) * rx;
        double dp = sa;                           /* + toward the viewer */
        int    al = (int)(48 + 78 * (0.5 + 0.5 * dp));

        (void)phase;
        if (i > 0)
            cv_line(c, px, py, x, y, 1.2, r, g, b, al);
        px = x;
        py = y;
    }
}

static void art_orbit(Cv *c, const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double lv = (double)m->vis_level;
    double bp = beat_pulse(m);
    double t  = m->elapsed_sec;
    double cx = w * 0.50, cy = h * 0.455;
    double pr = h * (0.052 + 0.006 * lv);        /* the planet's radius */
    int    i, k;

    if (!or2_plate(c))
        return;
    memcpy(c->p, s_or2_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the axis the instrument hangs on */
    cv_line(c, cx, h * 0.06, cx, h * 0.98, 1.0, 60, 80, 130, 40);

    /* the rings, furthest first so the near side lies over the far one */
    for (i = OR2_ORBITS - 1; i >= 0; i--) {
        double rx = w * (0.092 + 0.056 * (double)i) * (1.0 + 0.02 * fsind(t * 8.0 + (double)i * 40.0));
        double ry = rx * 0.335;

        or2_ring(c, cx, cy, rx, ry, (double)i,
                 96 + i * 30, 150 + i * 22, 220);
    }

    /* the moons behind the planet */
    {
        for (i = 0; i < 26; i++) {
            int    o    = i % OR2_ORBITS;
            double rx   = w * (0.092 + 0.056 * (double)o);
            double ry   = rx * 0.335;
            double n    = 6.0 + 3.0 * (double)o;
            double ang  = t * (0.22 + 0.07 * (double)o)
                        + (double)i * 6.2831853 / n;
            double sy   = fsind(ang);
            double x    = cx + fcosd(ang) * rx;
            double y    = cy + sy * ry;
            double near = 0.5 + 0.5 * sy;         /* 1 = this side */
            double rad  = h * (0.0035 + 0.0045 * near) * (1.0 + 0.5 * bp);
            int    col  = (i + o) % 3;
            int    r    = col == 0 ? 96 : col == 1 ? 214 : 232;
            int    g    = col == 0 ? 208 : col == 1 ? 132 : 236;
            int    b    = col == 0 ? 196 : col == 1 ? 204 : 255;

            if (sy > 0.0)
                continue;                          /* this one is in front */
            cv_ball(c, x, y, rad, (int)(r * 0.7), (int)(g * 0.7), (int)(b * 0.7),
                    r, g, b);
            cv_soft(c, x, y, rad * 2.6, r, g, b, (int)(40 + 50 * near));
        }
    }

    /* the planet: body, terminator, rim, and the light it throws */
    cv_soft(c, cx, cy, pr * 3.4, 80, 40, 110, 54);
    cv_ball(c, cx, cy, pr, 120, 92, 132, 236, 200, 214);
    cv_soft(c, cx - pr * 0.35, cy - pr * 0.30, pr * 0.55, 255, 240, 244, 130);
    /* the shaded side, laid over the body's lower right */
    for (i = 0; i < 9; i++) {
        double u  = (double)i / 8.0;
        double rx = pr * (0.99 - 0.06 * u);
        double ry = pr * (0.99 - 0.06 * u);

        cv_ell_soft(c, cx + pr * 0.28 * u, cy + pr * 0.22 * u, rx * 0.55, ry * 0.55,
                    40, 24, 60, 26);
    }
    /* the rim: bright at the top left, gone at the bottom right */
    for (i = 0; i < 72; i++) {
        double a  = (double)i / 72.0 * 6.2831853;
        double sa = fsind(a), ca = fcosd(a);
        double lit = 0.5 + 0.5 * (sa * -0.7 + ca * -0.7);

        if (lit < 0.25)
            continue;
        cv_add(c, cv_i(cx + ca * pr * 0.99), cv_i(cy + sa * pr * 0.99),
               210, 180, 220, (int)(120 * lit));
        cv_add(c, cv_i(cx + ca * pr * 1.02), cv_i(cy + sa * pr * 1.02),
               180, 120, 170, (int)(60 * lit));
    }

    /* the moons in front of it */
    for (i = 0; i < 26; i++) {
        int    o   = i % OR2_ORBITS;
        double rx  = w * (0.092 + 0.056 * (double)o);
        double ry  = rx * 0.335;
        double n   = 6.0 + 3.0 * (double)o;
        double ang = t * (0.22 + 0.07 * (double)o) + (double)i * 6.2831853 / n;
        double sy  = fsind(ang);
        double x   = cx + fcosd(ang) * rx;
        double y   = cy + sy * ry;
        double near = 0.5 + 0.5 * sy;
        double rad  = h * (0.0035 + 0.0050 * near) * (1.0 + 0.5 * bp);
        int    col  = (i + o) % 3;
        int    r    = col == 0 ? 96 : col == 1 ? 214 : 232;
        int    g    = col == 0 ? 208 : col == 1 ? 132 : 236;
        int    b    = col == 0 ? 196 : col == 1 ? 204 : 255;

        if (sy <= 0.0)
            continue;
        cv_ball(c, x, y, rad, (int)(r * 0.7), (int)(g * 0.7), (int)(b * 0.7),
                r, g, b);
        cv_soft(c, x, y, rad * 2.6, r, g, b, (int)(40 + 60 * near));
    }

    /* the planet's reflection in the grid, and its shadow on it */
    {
        double y0 = h * 0.628;
        int    a;

        for (a = 0; a < 8; a++) {
            double f0 = (double)a / 8.0;
            double y  = y0 + h * (0.012 + 0.040 * f0);

            cv_ell_soft(c, cx, y, pr * (0.62 - 0.05 * f0),
                        h * (0.008 + 0.006 * f0), 110, 66, 130,
                        (int)(52 * (1.0 - f0) * (1.0 - f0)));
        }
        cv_ell_soft(c, cx, y0, pr * 0.92, h * 0.008, 140, 90, 160, 70);
    }

    /* the haze over the whole system */
    cv_soft(c, cx, cy, w * 0.22, 70, 40, 110, 20);
    art_sparks(c, m, 0.0, w, h * 0.06, h * 0.94, 16, 210, 190, 240);
}

/* ------------------------------------------------------------------- neon --- */

/* A sign, not a ring.
 *
 * The old look was a hoop with spikes - RADIAL with a different palette, which
 * is why it failed its name. This is the thing the name promises: an equalizer
 * built out of neon tube, bolted to a wet street wall at night, throwing its
 * color onto the bricks, the rain, the pavement and the steam.
 *
 * The board is a dark panel with a tube border. Inside it, one tube per band
 * stands on a common baseline and grows with its own band, so the sign is the
 * music. Each tube is three passes - a wide halo, the glass and a white core -
 * and one of them is always failing, because a neon sign that never buzzes is a
 * drawing of a neon sign. */

/* A brick alley at night in the rain. One sodium lamp over a doorway, a neon
 * tube bent into a frame and a slash, water standing in the gap between the
 * pavements. The tubes are the bands: they light segment by segment and the
 * puddle takes them back. */
/* ------------------------------------------------------------------ neon --- */

/* A rain-soaked alley at night, with one hot tube sign as the only saturated
 * source in the frame.
 *
 * The alley is solved the same way the tunnel is: two brick walls at a fixed
 * distance either side of the view axis, a wet paving plane under them, and a
 * sky slot between the roofs. Every point on those surfaces is lit by four
 * lights - the sign's magenta and its cyan tube, the sodium lamp on the right
 * wall, and the doorway down at the end - so the brick is lit by the sign and
 * not merely tinted near it. That is baked once; the frame pays for the tubes,
 * the rain, the steam and the colour running down the wet stone. */

#define NE_HALF 1.10          /* the alley is 2.2 m wide */
#define NE_EYE  1.60          /* the camera stands here above the paving */
#define NE_FAR  20.0

static unsigned char *s_ne_plate;
static size_t         s_ne_cap;
static int            s_ne_w, s_ne_h;

/* x, y, z, r, g, b, power, falloff: three lamps and the doorway. */
static const double ne_light[4][8] = {
    { -1.02, -0.55, 4.60, 255.0,  44.0, 150.0,  6.0, 1.7 },
    { -1.02, -0.18, 4.25,  70.0, 205.0, 255.0,  1.9, 1.5 },
    {  1.02, -0.78, 3.70, 255.0, 176.0, 104.0,  3.4, 1.4 },
    {  0.30,  0.10, 11.0, 255.0, 196.0, 132.0,  9.0, 0.7 }
};

static double ne_rand(double x, double y)
{
    double s = fsind(x * 43.71 + y * 17.13) * 43758.5453;

    return s - floor(s);
}

/* One lit point: albedo in, colour out. Diffuse from four lamps plus a cold
 * ambient, then a specular lobe - the wet surfaces are the reason the lobes are
 * there, and the reason a brick wall reads as soaked rather than painted. */
static void ne_lit(double px, double py, double pz,
                   double nx, double ny, double nz,
                   double ar, double ag, double ab,
                   double spec, double *or_, double *og, double *ob)
{
    double r = ar * 0.055, g = ag * 0.070, b = ab * 0.105;
    double vx = -px, vy = -py, vz = -pz;
    double vl = sqrt(vx * vx + vy * vy + vz * vz) + 1e-6;
    int    i;

    vx /= vl;
    vy /= vl;
    vz /= vl;
    for (i = 0; i < 4; i++) {
        double lx = ne_light[i][0] - px;
        double ly = ne_light[i][1] - py;
        double lz = ne_light[i][2] - pz;
        double d2 = lx * lx + ly * ly + lz * lz;
        double dl = sqrt(d2) + 1e-6;
        double att, ndl, rx, ry, rz, sp;

        lx /= dl;
        ly /= dl;
        lz /= dl;
        att = ne_light[i][6] / (1.0 + ne_light[i][7] * d2);
        ndl = nx * lx + ny * ly + nz * lz;
        if (ndl < 0.0)
            ndl = 0.0;
        r += ar * att * ndl * ne_light[i][3] / 255.0;
        g += ag * att * ndl * ne_light[i][4] / 255.0;
        b += ab * att * ndl * ne_light[i][5] / 255.0;
        if (spec > 0.0) {
            rx = 2.0 * ndl * nx - lx;
            ry = 2.0 * ndl * ny - ly;
            rz = 2.0 * ndl * nz - lz;
            sp = rx * vx + ry * vy + rz * vz;
            if (sp > 0.0) {
                sp = sp * sp;
                sp = sp * sp;
                sp = sp * sp;                /* 8th power: a tight wet lobe */
                sp = sp * sp;                /* 16th */
                sp *= spec * att * 78.0;
                r += ne_light[i][3] / 255.0 * sp;
                g += ne_light[i][4] / 255.0 * sp;
                b += ne_light[i][5] / 255.0 * sp;
            }
        }
    }
    *or_ = r;
    *og  = g;
    *ob  = b;
}

/* A brick wall, at the distance from the camera the ray reached. The paving is
 * laid in courses too, so the same idea serves both: a grid in world units, a
 * dark mortar line between the cells, and a per-brick albedo so no two bricks
 * are the same colour. */
static void ne_wall(double side, double z, double y, double *r, double *g, double *b)
{
    double course = floor(y / 0.085);
    double off    = fmod(course, 2.0) < 1.0 ? 0.0 : 0.115;
    double bz     = fmod(z + off, 0.230);
    double fy     = fmod(y, 0.085);
    int    mortar = (fy < 0.012) || (bz < 0.013);
    double id     = ne_rand(course * 3.7 + z * 0.37, side * 5.0 + z * 0.11);
    double bite   = (fy > 0.070 || bz > 0.212) ? 0.80 : 1.0;
    double alb    = mortar ? 0.30 : (0.70 + 0.55 * id) * bite;
    double ar, ag, ab, sr, sg, sb;

    /* the right wall is the one the sodium lamp hangs on; the left is mostly
     * sign light and shadow */
    if (side > 0.0) {
        ar = 96.0 * alb;
        ag = 42.0 * alb;
        ab = 44.0 * alb;
    } else {
        ar = 78.0 * alb;
        ag = 38.0 * alb;
        ab = 40.0 * alb;
    }

    /* the lit doorway down at the end of the right wall */
    if (side > 0.0 && z > 7.0 && z < 7.85 && y > 0.80 && y < NE_EYE)
        return (void)(*r = 214.0 + 30.0 * alb, *g = 148.0 + 20.0 * alb,
                      *b = 92.0 + 14.0 * alb);

    ne_lit(side * NE_HALF, y, z, -side, 0.0, 0.0, ar, ag, ab,
           0.55 + 0.35 * ne_rand(z * 2.0, y * 9.0), &sr, &sg, &sb);
    *r = sr;
    *g = sg;
    *b = sb;
}

static void ne_ground(double x, double z, double *r, double *g, double *b)
{
    double sid   = ne_rand(floor(x / 0.52), floor(z / 0.52));
    double jx    = fmod(x + 4.0, 0.52);
    double jz    = fmod(z, 0.52);
    int    joint = (jx < 0.016 || jz < 0.016);
    double puddle = ne_rand(floor(x * 1.7), floor(z * 1.7));
    double alb    = joint ? 0.30 : (0.62 + 0.50 * sid);
    double spec   = 0.65 + 2.60 * puddle;
    double sr, sg, sb;

    ne_lit(x, NE_EYE, z, 0.0, -1.0, 0.0, 9.5 * alb, 9.0 * alb, 15.0 * alb,
           spec, &sr, &sg, &sb);
    if (puddle > 0.62) {                 /* standing water is darker and colder */
        sr = sr * 0.55 + 8.0;
        sg = sg * 0.58 + 10.0;
        sb = sb * 0.70 + 16.0;
    }
    *r = sr;
    *g = sg;
    *b = sb;
}

static int ne_plate(Cv *c)
{
    Cv     p;
    double w = (double)c->w, h = (double)c->h;
    double f  = w * 0.60;
    double cx = w * 0.54, cy = h * 0.44;
    size_t need = (size_t)c->w * (size_t)c->h * 4;
    int    x, y;

    if (s_ne_plate && s_ne_w == c->w && s_ne_h == c->h)
        return 1;
    if (!s_ne_plate || s_ne_cap < need) {
        free(s_ne_plate);
        s_ne_plate = cv_alloc(c->w, c->h);
        s_ne_cap   = s_ne_plate ? need : 0;
        s_ne_w = 0;
        s_ne_h = 0;
    }
    if (!s_ne_plate)
        return 0;
    s_ne_w = c->w;
    s_ne_h = c->h;

    p.p = s_ne_plate;
    p.w = c->w;
    p.h = c->h;

    for (y = 0; y < c->h; y++) {
        double dy = ((double)y + 0.5 - cy) / f;

        for (x = 0; x < c->w; x++) {
            double dx = ((double)x + 0.5 - cx) / f;
            double tR = dx > 1e-4 ? NE_HALF / dx : 1e9;
            double tL = dx < -1e-4 ? -NE_HALF / dx : 1e9;
            double tG = dy > 1e-4 ? NE_EYE / dy : 1e9;
            double t  = tR < tL ? tR : tL;
            double cr, cg, cb;

            if (tG < t) {
                if (tG < NE_FAR)
                    ne_ground(dx * tG, tG, &cr, &cg, &cb);
                else
                    cr = cg = cb = 6.0;
            } else if (t < NE_FAR) {
                double wy = dy * t;
                double wz = t;

                if (wy < -6.20) {           /* the sky slot between the roofs */
                    double u = (wy + 6.20) / 3.0;

                    cr = 9.0 + 12.0 * u;
                    cg = 12.0 + 16.0 * u;
                    cb = 20.0 + 20.0 * u;
                } else {
                    ne_wall(tR < tL ? 1.0 : -1.0, wz, wy, &cr, &cg, &cb);
                }
            } else {
                /* the end of the alley: a dark face, the doorway's spill */
                double dsp = 1.0 / (1.0 + 8.0 * (dx * dx + dy * dy));

                cr = 7.0 + 22.0 * dsp;
                cg = 7.0 + 19.0 * dsp;
                cb = 9.0 + 20.0 * dsp;
            }
            cv_put(&p, x, y, cv_i(cr), cv_i(cg), cv_i(cb));
        }
    }

    /* the sodium lamp itself, on its bracket, and the small lamp far down */
    cv_soft(&p, cx + f * 1.02 / 3.70, cy + f * -0.78 / 3.70, h * 0.030,
            255, 206, 150, 240);
    cv_set(&p, cv_i(cx + f * 1.02 / 3.70), cv_i(cy + f * -0.78 / 3.70),
           255, 246, 220, 255);
    cv_line(&p, cx + f * 1.04 / 3.70, cy + f * -0.80 / 3.70,
            cx + f * 1.10 / 3.70, cy + f * -0.80 / 3.70, 2.0, 30, 24, 20, 255);
    cv_soft(&p, cx + f * 0.95 / 9.00, cy + f * -0.55 / 9.00, h * 0.016,
            255, 198, 140, 180);

    return 1;
}

/* One neon tube: a wide dim halo, a tighter one, the glass, and its white-hot
 * filament. Additive throughout, so crossing tubes brighten where they cross. */
static void ne_tube(Cv *c, double x0, double y0, double x1, double y1,
                    double th, int r, int g, int b, double lit)
{
    double dx = x1 - x0, dy = y1 - y0;
    double len = sqrt(dx * dx + dy * dy);
    int    n = (int)(len / 5.0) + 2;
    int    i;

    /* The halo is stamped along the tube rather than drawn as a quad: a level
     * tube has a quad of no height, and the first build of this look lost both
     * horizontal arms of the cross that way. */
    for (i = 0; i <= n; i++) {
        double u = (double)i / (double)n;
        double x = x0 + dx * u, y = y0 + dy * u;

        cv_soft(c, x, y, th * 6.5, r, g, b, (int)(11.0 * lit));
        cv_soft(c, x, y, th * 2.2, r, g, b, (int)(30.0 * lit));
    }
    cv_line(c, x0, y0, x1, y1, th * 2.1, r, g, b, (int)(120.0 * lit));
    cv_line(c, x0, y0, x1, y1, th * 0.95, 255, 250, 244, (int)(210.0 * lit));
}

static void art_neon(Cv *c, const UiModel *m)
{
    double t  = m->elapsed_sec;
    double lv = (double)m->vis_level;
    double w  = (double)c->w, h = (double)c->h;
    double f  = w * 0.60;
    double cx = w * 0.54, cy = h * 0.44;
    double sx = cx + f * -1.05 / 4.50;
    double sy = cy + f * -0.58 / 4.50;
    double S  = f * 1.05 / 4.50;
    double lit = 0.72 + 0.28 * band_at(m, 0.35)
               + 0.10 * fsind(t * 31.0) * (0.5 + 0.5 * fsind(t * 7.3));
    int    i, k;

    if (!ne_plate(c))
        return;
    memcpy(c->p, s_ne_plate, (size_t)c->w * (size_t)c->h * 4u);

    /* the sign: a cyan tube behind, the magenta cross in front of it. It is
     * the only saturated source in the frame, so it is the only thing drawn at
     * full chroma; everything else inherits its colour through the lighting. */
    ne_tube(c, sx - S * 0.34 - S * 0.06, sy - S * 0.44,
            sx - S * 0.34 - S * 0.06, sy + S * 0.40, S * 0.045, 70, 210, 255, lit);
    ne_tube(c, sx + S * 0.02 - S * 0.06, sy - S * 0.10,
            sx + S * 0.46 - S * 0.06, sy - S * 0.10, S * 0.045, 70, 210, 255,
            lit * 0.9);
    ne_tube(c, sx - S * 0.30, sy - S * 0.46, sx - S * 0.30, sy + S * 0.42,
            S * 0.052, 255, 40, 150, lit);
    ne_tube(c, sx + S * 0.02, sy - S * 0.06, sx + S * 0.44, sy - S * 0.06,
            S * 0.052, 255, 40, 150, lit);

    /* the sign's spill on the wall around it, breathing with the beat */
    cv_soft(c, sx + S * 0.05, sy, S * 1.25, 255, 60, 170,
            (int)(54 * lit + 18));
    cv_soft(c, sx + S * 0.05, sy, S * 0.60, 255, 110, 200, (int)(46 * lit));
    cv_soft(c, sx - S * 0.10, sy - S * 0.05, S * 0.30, 255, 220, 240,
            (int)(40 * lit));

    /* the colour running down the wet paving: vertical smears under the sign,
     * broken by the water, and the sodium lamp's own smear on the right */
    for (i = 0; i < 26; i++) {
        double u  = (double)i / 25.0;
        double px = sx - S * 0.55 + S * 1.15 * u
                  + fsind(t * 0.7 + (double)i * 1.3) * w * 0.006;
        double top = h * 0.60 + h * 0.03 * fsind((double)i * 2.1);
        int    al  = (int)((74.0 + 52.0 * lv) * (0.35 + 0.65 * lit));
        double wid = S * (0.030 + 0.030 * (1.0 - fabs(u * 2.0 - 1.0)));

        for (k = cv_i(top); k < c->h; k++) {
            double d  = ((double)k - top) / (h - top);
            double m  = 0.5 + 0.5 * fsind((double)k * 0.42 + (double)i * 1.7
                                          + t * 2.2);
            int    a2 = (int)(al * (1.0 - d) * (0.30 + 0.70 * m) * (1.0 - d));

            if (a2 <= 1)
                continue;
            cv_add(c, cv_i(px), k, 255, 60, 180, a2);
            cv_add(c, cv_i(px) + 1, k, 90, 190, 255, a2 / 2);
        }
        cv_add(c, cv_i(px), cv_i(top), 255, 120, 210, al / 2);
        (void)wid;
    }
    for (i = 0; i < 12; i++) {
        double px = cx + f * 0.95 / 3.70 + (double)(i - 6) * w * 0.012
                  + fsind(t * 0.9 + (double)i) * w * 0.004;
        double top = h * 0.66;
        int    al  = 26 + (int)(16 * lv);

        for (k = cv_i(top); k < c->h; k++) {
            double d  = ((double)k - top) / (h - top);
            double m  = 0.5 + 0.5 * fsind((double)k * 0.55 + (double)i * 2.3
                                          - t * 1.9);

            cv_add(c, cv_i(px), k, 255, 176, 96, (int)(al * (1.0 - d) * m));
        }
    }

    /* the rain: a fine diagonal wash over everything, heavier against the
     * light of the sign */
    for (i = 0; i < 220; i++) {
        double rx = fmod((double)i * 197.3 + t * 30.0, w);
        double ph = fmod((double)i * 0.037 + t * 1.15, 1.0);
        double ry = ph * h;
        double len = h * (0.020 + 0.014 * ne_rand((double)i, 3.0));
        double dxs = sx - rx, dys = sy - ry;
        double near = 1.0 / (1.0 + (dxs * dxs + dys * dys) / (h * h * 2.2));

        cv_line(c, rx, ry, rx - len * 0.30, ry + len, 1.0,
                190, 205, 225, (int)((16.0 + 40.0 * near) * (0.5 + lv)));
    }
    for (i = 0; i < 26; i++) {                    /* the rings where it lands */
        double ph = fmod(t * 0.8 + (double)i * 0.137, 1.0);
        double rx = w * (0.10 + 0.78 * ne_rand((double)i, 8.0));
        double ry = h * (0.70 + 0.26 * ne_rand((double)i, 9.0));

        cv_ell_soft(c, rx, ry, h * (0.008 + 0.02 * ph), h * 0.004 * (1.0 + ph),
                    190, 200, 225, (int)(30.0 * (1.0 - ph)));
    }

    /* the steam: a bank drifting out of the left of the frame and across the
     * sign's light, tinted by it where it crosses */
    for (i = 0; i < 10; i++) {
        double ph = fmod(t * 0.13 + (double)i * 0.21, 1.0);
        double bx = w * (0.12 + 0.10 * (double)i * 0.12)
                  + fsind(t * 0.33 + (double)i * 2.2) * w * 0.03;
        double by = h * (0.92 - 0.30 * ph);
        double sc = 1.0 - 0.35 * ph;

        cv_ell_soft(c, bx, by, w * 0.075 * sc, h * 0.14 * sc,
                    178, 168, 176, (int)(40.0 + 90.0 * (1.0 - ph)));
    }
    if (sx > 0) {
        cv_ell_soft(c, sx - S * 0.25, sy + S * 0.75 + h * 0.06,
                    w * 0.10, h * 0.12, 226, 150, 200, 34);
    }

    /* the reflections again, in front of the steam: the wet stone carries the
     * sign down the frame in broken rungs, which is the thing the design has
     * and a flat dark floor never does */
    for (i = 0; i < 18; i++) {
        double u   = (double)i / 17.0;
        double px  = sx - S * 0.30 + S * 1.05 * u;
        double top = h * 0.62;
        int    al  = (int)((96.0 + 60.0 * lv) * (0.40 + 0.60 * lit));

        for (k = cv_i(top); k < c->h; k++) {
            double d  = ((double)k - top) / (h - top);
            double m  = 0.5 + 0.5 * fsind((double)k * 0.38 + (double)i * 1.9
                                          + t * 2.6);
            int    a2 = (int)(al * (1.0 - d) * (0.25 + 0.75 * m) * (1.0 - d));

            if (a2 <= 1)
                continue;
            cv_add(c, cv_i(px), k, 255, 70, 190, a2);
            cv_add(c, cv_i(px) + 1, k, 80, 170, 255, a2 / 3);
        }
    }

    /* the distant doorway's glow, so the eye has somewhere to go */
    cv_soft(c, cx + f * 1.02 / 7.40, cy + f * 0.35 / 7.40, h * 0.055,
            255, 190, 126, 90);
}

/* ------------------------------------------------------------- tesseract -- */

typedef struct { double x, y, z, w; } T4;

typedef struct { double m[3][3]; } M3;

static double t4_rand(unsigned *s)
{
    *s = *s * 1664525u + 1013904223u;
    return (double)((*s >> 9) & 0x7fffu) / 32767.0;
}

static void t4_rot(T4 *v, int a, int b, double ang)
{
    double *p[4];
    double ca = cos(ang), sa = sin(ang), na, nb;

    p[0] = &v->x; p[1] = &v->y; p[2] = &v->z; p[3] = &v->w;
    na = *p[a] * ca - *p[b] * sa;
    nb = *p[a] * sa + *p[b] * ca;
    *p[a] = na;
    *p[b] = nb;
}

static void m3_apply(const M3 *m, double x, double y, double z,
                     double *ox, double *oy, double *oz)
{
    *ox = m->m[0][0] * x + m->m[0][1] * y + m->m[0][2] * z;
    *oy = m->m[1][0] * x + m->m[1][1] * y + m->m[1][2] * z;
    *oz = m->m[2][0] * x + m->m[2][1] * y + m->m[2][2] * z;
}

static void m3_transpose(M3 *o, const M3 *a)
{
    int i, j;

    for (i = 0; i < 3; i++)
        for (j = 0; j < 3; j++)
            o->m[i][j] = a->m[j][i];
}

static void m3_rot(M3 *o, double yaw, double pitch, double roll)
{
    double cy_ = cos(yaw),   sy_ = sin(yaw);
    double cp  = cos(pitch), sp  = sin(pitch);
    double cr  = cos(roll),  sr  = sin(roll);
    M3     ry, rx, rz, tmp;

    ry.m[0][0] = cy_;  ry.m[0][1] = 0.0;  ry.m[0][2] = sy_;
    ry.m[1][0] = 0.0;  ry.m[1][1] = 1.0;  ry.m[1][2] = 0.0;
    ry.m[2][0] = -sy_; ry.m[2][1] = 0.0;  ry.m[2][2] = cy_;

    rx.m[0][0] = 1.0;  rx.m[0][1] = 0.0;  rx.m[0][2] = 0.0;
    rx.m[1][0] = 0.0;  rx.m[1][1] = cp;   rx.m[1][2] = -sp;
    rx.m[2][0] = 0.0;  rx.m[2][1] = sp;   rx.m[2][2] = cp;

    rz.m[0][0] = cr;   rz.m[0][1] = -sr;  rz.m[0][2] = 0.0;
    rz.m[1][0] = sr;   rz.m[1][1] = cr;   rz.m[1][2] = 0.0;
    rz.m[2][0] = 0.0;  rz.m[2][1] = 0.0;  rz.m[2][2] = 1.0;

    {
        int i, j, k;

        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++) {
                double sum = 0.0;

                for (k = 0; k < 3; k++)
                    sum += rz.m[i][k] * rx.m[k][j];
                tmp.m[i][j] = sum;
            }
        for (i = 0; i < 3; i++)
            for (j = 0; j < 3; j++) {
                double sum = 0.0;

                for (k = 0; k < 3; k++)
                    sum += tmp.m[i][k] * ry.m[k][j];
                o->m[i][j] = sum;
            }
    }
}

/* The small tesseracts that share the room. They are drawn with the same
 * design as the big one, so they read as the same kind of object, and they
 * carry position and speed because they actually fly, bounce off the walls
 * and knock into the big cage and into each other. */
#define TESS_SATS 4

typedef struct {
    double x, y;        /* position across the canvas, 0..1 */
    double vx, vy;      /* speed in canvas widths per second */
    double size;        /* scale against the big cage */
    double spin, spinv; /* its own four-dimensional twist */
    double bounce;      /* impact flash, decays */
    int    init;
} TessSat;

/* Every piece of the scene's memory: the bloom and the cage's drift. */
static struct {
    TessSat  sat[TESS_SATS];
    double   hit;                   /* the cage was struck this beat */
    int      init;
    double   last_level;
    unsigned seed;
    double   dir[3];
    double   amp, age;
    double   tx, ty, tvx, tvy;
    double   yaw, pitch, roll;      /* the badge, turning on the spot */
    double   echo[3][3];
    double   echo_age[3];
    int      echo_i;
    double   prev_t;
} s_tess;

/* One frame: a new random bloom on every jump in level, then the cage drifts
 * and bounces off the walls of the room. The badge does not fly: it hangs at
 * the centre of the cage, turning on the spot, and grows with the bloom. */
/* One collision between two flying cages, worked out in pixels so an impact
 * looks the same whatever the canvas is called. */
static void sat_collide(TessSat *a, TessSat *b, double w, double h, double rmin)
{
    double dx = (a->x - b->x) * w, dy = (a->y - b->y) * h;
    double d  = sqrt(dx * dx + dy * dy);
    double nx, ny, overlap, apx, apy, bpx, bpy, rel, imp;

    if (d >= rmin || d < 1e-4)
        return;
    nx = dx / d;
    ny = dy / d;
    overlap = (rmin - d) * 0.5;
    a->x += (nx * overlap) / w;
    a->y += (ny * overlap) / h;
    b->x -= (nx * overlap) / w;
    b->y -= (ny * overlap) / h;

    apx = a->vx * w; apy = a->vy * h;
    bpx = b->vx * w; bpy = b->vy * h;
    rel = (apx - bpx) * nx + (apy - bpy) * ny;
    if (rel > 0.0)
        return;                     /* already separating */
    imp = -1.92 * rel * 0.5;
    apx += imp * nx; apy += imp * ny;
    bpx -= imp * nx; bpy -= imp * ny;
    a->vx = apx / w; a->vy = apy / h;
    b->vx = bpx / w; b->vy = bpy / h;
    a->bounce = b->bounce = 1.0;
}

static void tess_tick(const UiModel *m, double w, double h)
{
    double dt, lv = (double)m->vis_level;

    if (!s_tess.init) {
        s_tess.seed = 0x2545f491u;
        s_tess.tx = 0.50;
        s_tess.ty = 0.50;
        s_tess.tvx = 0.10;
        s_tess.tvy = 0.07;
        s_tess.yaw = 0.40;
        s_tess.pitch = -0.10;
        s_tess.roll = 0.0;
        s_tess.last_level = lv;
        s_tess.prev_t = m->elapsed_sec;
        s_tess.init = 1;
    }

    dt = m->elapsed_sec - s_tess.prev_t;
    if (dt <= 0.0 || dt > 0.12)
        dt = 0.033;
    s_tess.prev_t = m->elapsed_sec;

    if (lv > s_tess.last_level + 0.05 && lv > 0.28) {
        int e = s_tess.echo_i % 3;

        s_tess.dir[0] = t4_rand(&s_tess.seed) * 2.0 - 1.0;
        s_tess.dir[1] = t4_rand(&s_tess.seed) * 2.0 - 1.0;
        s_tess.dir[2] = t4_rand(&s_tess.seed) * 2.0 - 1.0;
        s_tess.amp = 0.50 + 0.95 * lv;
        s_tess.age = 0.0;
        s_tess.tvx += s_tess.dir[0] * 0.30 * lv;
        s_tess.tvy += s_tess.dir[1] * 0.30 * lv;

        s_tess.echo[e][0] = s_tess.dir[0];
        s_tess.echo[e][1] = s_tess.dir[1];
        s_tess.echo[e][2] = s_tess.dir[2];
        s_tess.echo_age[e] = 0.0;
        s_tess.echo_i++;
    }
    s_tess.last_level += (lv - s_tess.last_level) * (lv > s_tess.last_level ? 0.50 : 0.10);
    s_tess.age += dt;

    {
        int i;

        for (i = 0; i < 3; i++)
            s_tess.echo_age[i] += dt;
    }

    s_tess.tx += s_tess.tvx * dt;
    s_tess.ty += s_tess.tvy * dt;
    s_tess.tvx *= 0.996;
    s_tess.tvy *= 0.996;
    s_tess.tvx += 0.05 * sin(m->elapsed_sec * 0.70);
    s_tess.tvy += 0.04 * cos(m->elapsed_sec * 0.53);
    /* the cage belongs in the middle of its own room: a wide drift put it in
     * one corner with half the frame empty, which is what the review saw */
    if (s_tess.tx < 0.41) { s_tess.tx = 0.41; s_tess.tvx = fabs(s_tess.tvx) * 0.95 + 0.02; }
    if (s_tess.tx > 0.59) { s_tess.tx = 0.59; s_tess.tvx = -fabs(s_tess.tvx) * 0.95 - 0.02; }
    if (s_tess.ty < 0.40) { s_tess.ty = 0.40; s_tess.tvy = fabs(s_tess.tvy) * 0.95 + 0.02; }
    if (s_tess.ty > 0.58) { s_tess.ty = 0.58; s_tess.tvy = -fabs(s_tess.tvy) * 0.95 - 0.02; }

    /* the badge turns where it hangs, a touch faster when the music moves */
    s_tess.yaw += dt * (0.52 + 0.85 * lv);
    s_tess.pitch = 0.26 * sin(m->elapsed_sec * 0.41);
    s_tess.roll = 0.16 * sin(m->elapsed_sec * 0.27 + 1.2);

    /* The small cages: their own drift, their own bounce, and real collisions
     * with the walls, the big cage and each other. */
    {
        double small = w < h ? w : h;
        double sc    = small * 0.215;
        int    i, j;

        if (!s_tess.sat[0].init) {
            for (i = 0; i < TESS_SATS; i++) {
                TessSat *s = &s_tess.sat[i];

                s->x    = 0.20 + 0.60 * t4_rand(&s_tess.seed);
                s->y    = 0.24 + 0.52 * t4_rand(&s_tess.seed);
                s->vx   = (t4_rand(&s_tess.seed) * 2.0 - 1.0) * 0.085;
                s->vy   = (t4_rand(&s_tess.seed) * 2.0 - 1.0) * 0.060;
                s->size = 0.34 + 0.20 * t4_rand(&s_tess.seed);
                s->spin = t4_rand(&s_tess.seed) * 6.28;
                s->spinv = 0.30 + 0.60 * t4_rand(&s_tess.seed);
                s->bounce = 0.0;
                s->init = 1;
            }
        }

        s_tess.hit *= 0.90;

        for (i = 0; i < TESS_SATS; i++) {
            TessSat *a = &s_tess.sat[i];

            a->x += a->vx * dt;
            a->y += a->vy * dt;
            a->vx += 0.030 * dt * fsind(m->elapsed_sec * 0.70 + (double)i * 1.3);
            a->vy += 0.030 * dt * fcosd(m->elapsed_sec * 0.60 + (double)i * 0.9);
            a->bounce *= exp(-dt * 2.6);
            a->spin += a->spinv * dt * (1.0 + 0.8 * lv);

            if (a->x < 0.10) { a->x = 0.10; a->vx = fabs(a->vx) * 0.92; a->bounce = 1.0; }
            if (a->x > 0.90) { a->x = 0.90; a->vx = -fabs(a->vx) * 0.92; a->bounce = 1.0; }
            if (a->y < 0.22) { a->y = 0.22; a->vy = fabs(a->vy) * 0.92; a->bounce = 1.0; }
            if (a->y > 0.76) { a->y = 0.76; a->vy = -fabs(a->vy) * 0.92; a->bounce = 1.0; }

            /* the big cage is an obstacle they cannot pass through, and it
             * hands them back part of its own speed */
            {
                double dx = (a->x - s_tess.tx) * w;
                double dy = (a->y - s_tess.ty) * h;
                double d  = sqrt(dx * dx + dy * dy);
                double rmin = 0.30 * small * (1.0 + a->size);

                if (d < rmin && d > 1e-4) {
                    double nx = dx / d, ny = dy / d;
                    double vn, push = rmin - d;

                    a->x += (nx * push) / w;
                    a->y += (ny * push) / h;
                    vn = (a->vx * w) * nx + (a->vy * h) * ny;
                    if (vn < 0.0) {
                        a->vx -= 1.85 * vn * nx / w;
                        a->vy -= 1.85 * vn * ny / h;
                        a->bounce = 1.0;
                        s_tess.hit = 1.0;
                    }
                    a->vx += s_tess.tvx * 0.35;
                    a->vy += s_tess.tvy * 0.35;
                }
            }

            for (j = i + 1; j < TESS_SATS; j++) {
                double rmin = 0.22 * small * (a->size + s_tess.sat[j].size);

                sat_collide(a, &s_tess.sat[j], w, h, rmin);
            }
            (void)sc;
        }
    }
}

/* ----------------------------------------------------------------- badge -- */

#define PS_BADGE_LAYERS 16

/* bilinear coverage out of the traced silhouette */
static double ps_alpha_at(double u, double v)
{
    int    x = (int)floor(u), y = (int)floor(v);
    double fx, fy;

    if (x < 0 || y < 0 || x >= PS_MARK_W - 1 || y >= PS_MARK_HEIGHT - 1)
        return 0.0;
    fx = u - x;
    fy = v - y;
    {
        double a = ps_mark_alpha[y * PS_MARK_W + x];
        double b = ps_mark_alpha[y * PS_MARK_W + x + 1];
        double c2 = ps_mark_alpha[(y + 1) * PS_MARK_W + x];
        double d = ps_mark_alpha[(y + 1) * PS_MARK_W + x + 1];

        return ((a * (1.0 - fx) + b * fx) * (1.0 - fy) +
                (c2 * (1.0 - fx) + d * fx) * fy) / 255.0;
    }
}

/* The PlayStation mark as a solid. The real silhouette is the slice: nine of
 * them are stacked through the depth of the object and drawn back to front,
 * each in its own shade of steel, so the logo has genuine thickness, chamfered
 * sides and a polished face with a travelling sheen. Because the shape comes
 * from the traced outline, every pixel of every slice is the actual logo. */
static void tess_badge(Cv *c, double sx, double sy, double height,
                       double yaw, double pitch, double roll, double sweep)
{
    M3     rot, inv;
    double hw, hh, depth, inv22;
    int    k;

    if (height < 8.0)
        return;

    hw = height * (double)PS_MARK_W / (double)PS_MARK_HEIGHT * 0.5;
    hh = height * 0.5;
    depth = height * 0.22;

    m3_rot(&rot, yaw, pitch, roll);
    m3_transpose(&inv, &rot);
    inv22 = inv.m[2][2];
    if (fabs(inv22) < 1e-3)
        inv22 = inv22 < 0.0 ? -1e-3 : 1e-3;

    for (k = 0; k < PS_BADGE_LAYERS; k++) {
        double t = (double)k / (double)(PS_BADGE_LAYERS - 1);
        double z = (-0.5 + t) * depth;
        double x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
        int    i, x, y;

        for (i = 0; i < 4; i++) {
            double u = (i & 1) ? hw : -hw;
            double v = (i & 2) ? hh : -hh;
            double rx, ry, rz, qx, qy;

            m3_apply(&rot, u, v, z, &rx, &ry, &rz);
            (void)rz;
            qx = sx + rx;
            qy = sy + ry;
            if (qx < x0) x0 = qx;
            if (qx > x1) x1 = qx;
            if (qy < y0) y0 = qy;
            if (qy > y1) y1 = qy;
        }

        for (y = (int)floor(y0) - 1; y <= (int)ceil(y1) + 1; y++) {
            for (x = (int)floor(x0) - 1; x <= (int)ceil(x1) + 1; x++) {
                double dx = x + 0.5 - sx, dy = y + 0.5 - sy;
                double lam, lx, ly, cov;
                int    r, g, b, al;

                /* the plane this slice lives on, hit by the view ray */
                lam = (z - (inv.m[2][0] * dx + inv.m[2][1] * dy)) / inv22;
                lx = inv.m[0][0] * dx + inv.m[0][1] * dy + inv.m[0][2] * lam;
                ly = inv.m[1][0] * dx + inv.m[1][1] * dy + inv.m[1][2] * lam;
                if (lx < -hw - 1.0 || lx > hw + 1.0 ||
                    ly < -hh - 1.0 || ly > hh + 1.0)
                    continue;
                /* the mask is PS_MARK_W x PS_MARK_HEIGHT texels, the badge is
                 * 2*hw x 2*hh pixels: sample in texel space */
                cov = ps_alpha_at((lx + hw) / (hw * 2.0) * (double)PS_MARK_W,
                                  (ly + hh) / (hh * 2.0) * (double)PS_MARK_HEIGHT);
                if (cov < 0.02)
                    continue;

                if (k == PS_BADGE_LAYERS - 1) {
                    double ux = (lx + hw) / (hw * 2.0);
                    double uy = (ly + hh) / (hh * 2.0);
                    /* polished steel: a vertical ramp, a diagonal sheen that
                     * travels across the face, a cool tint low down and a lit
                     * edge all the way round the silhouette */
                    double met = 0.62 + 0.38 * cos((uy - 0.28) * 2.2);
                    double hi = exp(-(ux - sweep) * (ux - sweep) / 0.020);
                    double rim = cov < 0.90 ? (0.90 - cov) * 1.9 : 0.0;
                    double cool = uy > 0.55 ? (uy - 0.55) * 0.55 : 0.0;
                    /* brushed steel: two fine ripple frequencies across the
                     * face, so the metal has a grain instead of a clean
                     * gradient - at full resolution that is the difference
                     * between a surface and a decal */
                    double gr = 0.5 * fsind(uy * 420.0 + ux * 40.0) +
                                0.5 * fsind(uy * 151.0 + 2.3);

                    r = (int)(200 * met + 70 * hi + 150 * rim - 40 * cool + 13 * gr);
                    g = (int)(218 * met + 58 * hi + 160 * rim - 20 * cool + 13 * gr);
                    b = (int)(240 * met + 40 * hi + 170 * rim + 11 * gr);
                } else {
                    double sh = t * t;

                    r = (int)(24 + 190 * sh);
                    g = (int)(50 + 186 * sh);
                    b = (int)(100 + 140 * sh);
                }
                al = (int)(cov * 255.0);
                cv_set(c, x, y, r > 255 ? 255 : r, g > 255 ? 255 : g,
                       b > 255 ? 255 : b, al);
            }
        }
    }
}

/* one cell of the tesseract: its glass faces, its twelve edges, its corners */
static void tess_cell(Cv *c, const double *px, const double *py,
                      const double *pz, int near, double lv)
{
    int base = near ? 8 : 0, a, s, q, i, e;

    /* Winding order, not bit order: (0,0) (1,0) (1,1) (0,1). The panes are
     * filled from this so the texture map is not a bowtie. */
    static const int qord[4] = { 0, 1, 3, 2 };

    for (a = 0; a < 3; a++) {
        int    o1 = (a + 1) % 3, o2 = (a + 2) % 3;
        int    front = 0;
        double fz = -1e9;

        /* Of the two panes on this axis, the one whose corners sit nearer the
         * eye is the one that gets the full treatment: the pane behind it stays
         * a faint wash, so the cell still reads as glass rather than a solid. */
        for (s = 0; s < 2; s++) {
            double z = 0.0;

            for (q = 0; q < 4; q++) {
                int idx = base | (s << a) |
                          (((qord[q] >> 1) & 1) << o1) | ((qord[q] & 1) << o2);

                z += pz[idx];
            }
            if (z > fz) {
                fz    = z;
                front = s;
            }
        }

        for (s = 0; s < 2; s++) {
            double xs[4], ys[4];
            int    idxs[4];

            for (q = 0; q < 4; q++) {
                int idx = base | (s << a) |
                          (((qord[q] >> 1) & 1) << o1) | ((qord[q] & 1) << o2);

                xs[q]   = px[idx];
                ys[q]   = py[idx];
                idxs[q] = idx;
            }
            if (s == front) {
                /* panelled glass: a depth gradient across the pane, fine seams
                 * across it, and the truss that holds the pane in its frame */
                double dep = 0.5 + 0.5 * (pz[idxs[0]] + pz[idxs[2]]) * 0.5;

                if (near) {
                    cv_quad_tex(c, xs, ys, 70, 140, 235, 130, 190, 255,
                                (int)(17 + 15 * dep), 21, 5);
                    cv_line(c, xs[0], ys[0], xs[2], ys[2], 0.7,
                            155, 210, 255, 26);
                    cv_line(c, xs[1], ys[1], xs[3], ys[3], 0.7,
                            155, 210, 255, 26);
                } else {
                    cv_quad_tex(c, xs, ys, 70, 80, 190, 100, 115, 225,
                                (int)(9 + 9 * dep), 14, 3);
                    cv_line(c, xs[0], ys[0], xs[2], ys[2], 0.6,
                            135, 160, 245, 22);
                    cv_line(c, xs[1], ys[1], xs[3], ys[3], 0.6,
                            135, 160, 245, 22);
                }
            } else if (near) {
                cv_poly(c, xs, ys, 4, 80, 160, 250, 10);
            } else {
                cv_poly(c, xs, ys, 4, 110, 90, 200, 7);
            }
        }
    }

    for (i = 0; i < 8; i++) {
        for (e = 0; e < 3; e++) {
            int    j = i ^ (1 << e);
            double lit, x0, y0, x1, y1;
            int    al;

            if (j < i)
                continue;
            lit = 0.5 + 0.5 * (pz[base + i] + pz[base + j]) * 0.5;
            al = (int)(100 + 110 * lit);
            x0 = px[base + i]; y0 = py[base + i];
            x1 = px[base + j]; y1 = py[base + j];

            cv_line(c, x0, y0, x1, y1, 3.4 + 1.4 * lv,
                    near ? 40 : 80, near ? 110 : 60, 220, (int)(al * 0.22));
            cv_line(c, x0, y0, x1, y1, 2.4,
                    near ? 110 : 160, near ? 180 : 130, 250, al);
            cv_line(c, x0, y0, x1, y1, 1.0,
                    near ? 230 : 220, near ? 245 : 205, 255, (int)(al * 0.85));
        }
    }

    for (i = 0; i < 8; i++) {
        double x = px[base + i], y = py[base + i], dot = 2.0 + 2.4 * lv;

        if (near) {
            cv_soft(c, x, y, dot * 3.2, 120, 220, 255, 60);
            cv_ball(c, x, y, dot, 150, 235, 255, 255, 255, 255);
        } else {
            cv_soft(c, x, y, dot * 2.4, 190, 130, 255, 45);
            cv_ball(c, x, y, dot * 0.8, 170, 130, 255, 255, 240, 255);
        }
    }
}

/* the eight edges that carry the far cell out to the near one */
static void tess_links(Cv *c, const double *px, const double *py,
                       const double *pz, double lv)
{
    int i;

    for (i = 0; i < 8; i++) {
        double lit = 0.5 + 0.5 * (pz[i] + pz[i + 8]) * 0.5;
        int    al = (int)(70 + 90 * lit);

        cv_line(c, px[i], py[i], px[i + 8], py[i + 8], 4.0 + 1.5 * lv,
                60, 90, 190, (int)(al * 0.20));
        cv_line(c, px[i], py[i], px[i + 8], py[i + 8], 1.6,
                120, 140, 235, al);
    }
}

/* The sixteen corners of a hypercube, turned in four dimensions, split into
 * the two nested cubes that make a tesseract read as itself. The big cage and
 * the small ones are the same object at two sizes, which is why they look like
 * the same design instead of two drawings. */
static void tess_cage(double *px_, double *py_, double *pz_,
                      double cx, double cy, double sc_, double t,
                      double spin, double bloom, const double *dir)
{
    double x3[16], y3[16], z3[16];
    int    i, cell;

    for (i = 0; i < 16; i++) {
        T4 p;

        p.x = (i & 1) ? 1.0 : -1.0;
        p.y = (i & 2) ? 1.0 : -1.0;
        p.z = (i & 4) ? 1.0 : -1.0;
        p.w = (i & 8) ? 1.0 : -1.0;

        t4_rot(&p, 0, 3, t * 0.33 + spin);
        t4_rot(&p, 1, 2, t * 0.27 + 0.60 + spin * 0.7);
        t4_rot(&p, 0, 2, t * 0.19 + spin * 0.5);
        t4_rot(&p, 1, 3, t * 0.23 + 1.10 + spin * 0.3);

        x3[i] = p.x; y3[i] = p.y; z3[i] = p.z;
    }

    /* The fourth axis sets the two cubes' size. Each corner is pulled a little
     * toward an axis-aligned cube, which keeps the frame readable from every
     * angle instead of collapsing to an edge-on sliver - and since the corners
     * of one cell all sit on one sphere, the cubes stay concentric however far
     * the twist runs. */
    for (cell = 0; cell < 2; cell++) {
        double wf   = 1.35 / (1.35 - (cell ? 1.0 : -1.0) * 0.45);
        double grow = 1.0 + bloom * (cell ? 0.50 : 0.34);
        double span = 0.0;

        for (i = 0; i < 8; i++) {
            int    k = cell * 8 + i;
            double len = sqrt(x3[k] * x3[k] + y3[k] * y3[k] + z3[k] * z3[k]);

            if (len > span)
                span = len;
        }
        if (span < 1e-6)
            span = 1.0;

        for (i = 0; i < 8; i++) {
            int    k = cell * 8 + i;
            double ax = (k & 1) ? 0.5773503 : -0.5773503;
            double ay = (k & 2) ? 0.5773503 : -0.5773503;
            double az = (k & 4) ? 0.5773503 : -0.5773503;
            double X, Y, Z;

            X = (x3[k] / span * 0.58 + ax * 0.42) * 1.7320508 * wf * grow;
            Y = (y3[k] / span * 0.58 + ay * 0.42) * 1.7320508 * wf * grow;
            Z = (z3[k] / span * 0.58 + az * 0.42) * 1.7320508 * wf * grow;

            if (dir) {
                X += dir[0] * bloom * 0.42;
                Y += dir[1] * bloom * 0.42;
                Z += dir[2] * bloom * 0.42;
            }

            /* orthographic on purpose: a per-corner perspective divide would
             * pull the two cubes off center and undo the nesting */
            px_[k] = cx + X * sc_;
            py_[k] = cy + Y * sc_;
            pz_[k] = Z;
        }
    }
}

/* One of the small cages: its own light, its wake, its place in the floor. */
static void tess_sat_draw(Cv *c, const TessSat *s, double t, double big_sc,
                          const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double ssc = big_sc * s->size;
    double sx = s->x * w, sy = s->y * h;
    double floor_y = h * 0.87;
    double px_[16], py_[16], pz_[16];
    int    i, e;

    tess_cage(px_, py_, pz_, sx, sy, ssc, t, s->spin, s->bounce * 0.5, NULL);

    cv_soft(c, sx, sy, ssc * (1.20 + 0.6 * s->bounce), 90, 170, 255,
            clampi((int)(26 + 90 * s->bounce), 0, 130));
    cv_line(c, sx - s->vx * w * 0.11, sy - s->vy * h * 0.11, sx, sy,
            1.6, 120, 190, 255, 30);

    for (i = 0; i < 16; i++) {
        for (e = 0; e < 4; e++) {
            int j = i ^ (1 << e);

            if (j < i)
                continue;
            cv_line(c, px_[i], 2.0 * floor_y - py_[i],
                    px_[j], 2.0 * floor_y - py_[j], 1.0, 70, 140, 230, 26);
        }
    }

    tess_cell(c, px_, py_, pz_, 0, (double)m->vis_level * 0.7);
    tess_cell(c, px_, py_, pz_, 1, (double)m->vis_level * 0.7);
}

/* The room is a photograph now. The case in it is not: it is solved as a box
 * in perspective, its six faces filled with a generated glass material (one
 * corner colour each, interpolated across the face), and the hologram is drawn
 * between the far faces and the near ones, so the badge really is shut inside
 * glass instead of floating in front of a grid. */

static VisPlate       s_ts_world;
static VisPlate       s_ts_glass;
static unsigned char *s_ts_plate;
static size_t         s_ts_cap;
static int            s_ts_w, s_ts_h;

static int ts_plate(Cv *c)
{
    Cv     p;
    size_t need = (size_t)c->w * (size_t)c->h * 4;

    if (s_ts_plate && s_ts_w == c->w && s_ts_h == c->h)
        return 1;
    if (!s_ts_plate || s_ts_cap < need) {
        free(s_ts_plate);
        s_ts_plate = cv_alloc(c->w, c->h);
        s_ts_cap   = s_ts_plate ? need : 0;
        s_ts_w = 0;
        s_ts_h = 0;
    }
    if (!s_ts_plate)
        return 0;
    s_ts_w = c->w;
    s_ts_h = c->h;
    p.p = s_ts_plate;
    p.w = c->w;
    p.h = c->h;

    if (vp_load(&s_ts_world, "17-tesseract.jpg")) {
        vp_bake(&p, &s_ts_world, 0.50);
        return 1;
    }
    cv_vgrad(&p, 0, 0, p.w, (int)(p.h * 0.78), 6, 10, 20, 12, 20, 34);
    cv_vgrad(&p, 0, (int)(p.h * 0.78), p.w, p.h - (int)(p.h * 0.78),
             10, 14, 22, 3, 5, 9);
    return 1;
}

static double ts_glass_tex(double u, double v)
{
    if (!vp_load(&s_ts_glass, "17-tesseract-glass.jpg"))
        return 0.55;
    if (!(u == u) || !(v == v))
        return 0.55;
    return vp_sample(&s_ts_glass, u * 1.7 + 0.11, v * 1.3 + 0.07);
}

/* barycentric weights and an inside test for one triangle */
static int ts_tri(double px, double py, const double *xs, const double *ys,
                  int a, int b, int cc, double *wa, double *wb, double *wc)
{
    double x0 = xs[a], y0 = ys[a], x1 = xs[b], y1 = ys[b], x2 = xs[cc], y2 = ys[cc];
    double den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2);

    if (fabs(den) < 1e-9)
        return 0;
    *wa = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / den;
    *wb = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / den;
    *wc = 1.0 - *wa - *wb;
    return (*wa > -0.003 && *wb > -0.003 && *wc > -0.003);
}

/* one face of the case: four projected corners, four sampled glass colours,
 * interpolated per pixel and blended at `alpha` */
static void ts_glass_face(Cv *c, const double *xs, const double *ys,
                          const int *cr, const int *cg, const int *cb, int alpha)
{
    double minx = xs[0], maxx = xs[0], miny = ys[0], maxy = ys[0];
    int    x, y, i;

    for (i = 1; i < 4; i++) {
        if (xs[i] < minx) minx = xs[i];
        if (xs[i] > maxx) maxx = xs[i];
        if (ys[i] < miny) miny = ys[i];
        if (ys[i] > maxy) maxy = ys[i];
    }
    if (maxx - minx < 1.0 || maxy - miny < 1.0)
        return;
    for (y = (int)miny; y <= (int)maxy; y++) {
        for (x = (int)minx; x <= (int)maxx; x++) {
            double px = (double)x + 0.5, py = (double)y + 0.5;
            double wa, wb, wc, u, v;
            int    rr, gg, bb;
            int    in;

            in = ts_tri(px, py, xs, ys, 0, 1, 2, &wa, &wb, &wc);
            if (in) {
                u = wa; v = wb;
            } else {
                in = ts_tri(px, py, xs, ys, 0, 2, 3, &wa, &wb, &wc);
                if (!in)
                    continue;
                u = wa; v = wc;
            }
            rr = (int)(cr[0] * wa + cr[1] * wb + cr[2] * wc + cr[3] * (1.0 - wa - wb - wc));
            gg = (int)(cg[0] * wa + cg[1] * wb + cg[2] * wc + cg[3] * (1.0 - wa - wb - wc));
            bb = (int)(cb[0] * wa + cb[1] * wb + cb[2] * wc + cb[3] * (1.0 - wa - wb - wc));
            (void)u;
            (void)v;
            cv_set(c, x, y, rr, gg, bb, alpha);
        }
    }
}

static void art_tesseract(Cv *c, const UiModel *m)
{
    double w = (double)c->w, h = (double)c->h;
    double small_ = w < h ? w : h;
    double t  = m->elapsed_sec;
    double lv = (double)m->vis_level;
    double cx, cy;
    double sc = small_ * 0.200;
    double bx = w * 0.50, by = h * 0.485, S = small_ * 0.255;
    double px_[16], py_[16], pz_[16];
    double cxs[8], cys[8];
    double bass, low, mid, high;
    double hbass, hlow, hmid, hhigh;
    double drop = 0.0, quiet = 0.0;
    static double ph, tprev;
    double dt, bloom;
    int    i;

    if (!ts_plate(c))
        return;
    memcpy(c->p, s_ts_plate, (size_t)c->w * (size_t)c->h * 4u);

    tess_tick(m, w, h);
    /* after the tick: these were read at declaration, before tess_tick had put
     * this frame's drift in, and on the first frame the emblem landed at the
     * top-left corner of the box instead of in the case. */
    cx = s_tess.tx * w;
    cy = s_tess.ty * h;
    bloom = s_tess.amp * exp(-s_tess.age * 3.0);

    bass  = band_group(m, 0.00, 0.18);
    low   = band_group(m, 0.18, 0.42);
    mid   = band_group(m, 0.42, 0.68);
    high  = band_group(m, 0.68, 0.99);
    hbass = band_hit(m, 0.00, 0.18);
    hlow  = band_hit(m, 0.18, 0.42);
    hmid  = band_hit(m, 0.42, 0.68);
    hhigh = band_hit(m, 0.68, 0.99);

    /* the section sets the room's behaviour, not only its brightness: a drop
     * drives the shafts and swells the case, a breakdown slows the cage */
    {
        double dr = (m->vis_section == VIS_SECTION_DROP) ? 1.0 : 0.0;
        double qq = (m->vis_section == VIS_SECTION_QUIET) ? 1.0 : 0.0;

        drop  = dr;
        quiet = qq;
    }

    /* the cage turns on the mids and snaps on their onsets; integrated, so a
     * change of speed never teleports the corners */
    dt = tprev > 0.0 ? t - tprev : 0.016;
    if (dt < 0.0 || dt > 0.5)
        dt = 0.016;
    tprev = t;
    ph += dt * (0.30 + 2.60 * mid + 2.40 * hmid) * (1.0 - 0.60 * quiet);

    /* the hall is lit from above: two shafts, and the top end brightens them */
    cv_beam_add(c, w * 0.30, -h * 0.05, w * 0.10, h * 0.90,
                w * 0.015, w * 0.075, 130, 175, 230,
                (int)(4 + 9 * high + 8 * hhigh + 7 * drop));
    cv_beam_add(c, w * 0.66, -h * 0.05, w * 0.08, h * 0.88,
                w * 0.012, w * 0.060, 110, 150, 215,
                (int)(3 + 7 * high + 6 * hhigh + 5 * drop));

    /* the case: eight corners, projected with the room's own vanishing point */
    for (i = 0; i < 8; i++) {
        double X = (i & 1) ? 1.0 : -1.0;
        double Y = (i & 2) ? 1.0 : -1.0;
        double Z = (i & 4) ? 1.0 : -1.0;
        double f = 1.0 / (1.0 + Z * 0.30);

        cxs[i] = bx + X * S * f;
        cys[i] = by + Y * S * f * 0.96;
    }

    /* the far wall of the glass, then the sides: dim, because the hall behind
     * is already in the plate and the glass should not hide it */
    {
        static const int far[4]  = { 4, 5, 7, 6 };
        static const int left[4] = { 0, 1, 5, 4 };
        static const int right[4]= { 2, 3, 7, 6 };
        static const int top[4]  = { 0, 2, 6, 4 };
        static const int bot[4]  = { 1, 3, 7, 5 };
        const int *faces[5] = { far, left, right, top, bot };
        int        f;

        for (f = 0; f < 5; f++) {
            double xs[4], ys[4];
            int    cr[4], cg[4], cb[4];
            int    k, al;
            double lo = 0.02 + 0.165 * (double)f;
            double bg = band_group(m, lo, lo + 0.16);
            double bh = band_hit(m, lo, lo + 0.16);

            /* each wall of the case is one slice of the spectrum: it brightens
             * with its own band and flashes on that band's onset, so the box
             * meters the music instead of glowing as one lump */
            for (k = 0; k < 4; k++) {
                int idx = faces[f][k];
                double tex = ts_glass_tex((double)(idx & 1), (double)((idx >> 1) & 1));

                xs[k] = cxs[idx];
                ys[k] = cys[idx];
                cr[k] = (int)(34 + 46 * tex + 54 * bg);
                cg[k] = (int)(66 + 66 * tex + 58 * bg);
                cb[k] = (int)(100 + 86 * tex + 62 * bg + 26 * bh);
            }
            al = (int)(18 + 62 * bg + 52 * bh);
            if (al > 132) al = 132;
            ts_glass_face(c, xs, ys, cr, cg, cb, al);
        }
    }

    /* the hologram, behind the glass: its cage, links and corners */
    tess_cage(px_, py_, pz_, cx, cy, sc, ph, 0.0, bloom, s_tess.dir);
    tess_links(c, px_, py_, pz_, lv);
    tess_cell(c, px_, py_, pz_, 0, lv);

    {
        double grow = 1.0 + 0.55 * bloom + 0.32 * bass + 0.16 * hbass + 0.10 * drop;

        cv_soft(c, cx, cy, sc * (0.95 + 0.9 * bloom), 120, 200, 255,
                clampi((int)(26 + 80 * bloom), 0, 140));
        tess_badge(c, cx, cy, sc * 1.30 * grow,
                   s_tess.yaw, s_tess.pitch, s_tess.roll,
                   0.5 + 0.45 * sin(m->elapsed_sec * 0.55));
        /* the mark is lit from inside the case, not merely steel: a soft core
         * over it and the cool rim the glass throws back */
        cv_soft(c, cx, cy, sc * 0.62 * grow, 190, 226, 255,
                clampi((int)(22 + 40 * bloom), 0, 70));
        cv_ring(c, cx, cy, sc * (0.80 + 0.35 * grow), 1.2, 150, 210, 255,
                clampi((int)(26 + 40 * lv), 0, 70));
    }
    tess_cell(c, px_, py_, pz_, 1, lv);

    /* the small tesseracts: behind the glass at the back, in front of it at the
     * front, so the case has a far side and a near one */
    for (i = 0; i < TESS_SATS; i++) {
        TessSat tmp;

        if (s_tess.sat[i].y > s_tess.ty)
            continue;
        double gg, hh, lo;

        tmp = s_tess.sat[i];
        /* the small cages are the hologram's satellites, not its peers: at the
         * case's own scale they crowded the ceiling. Each one answers one band
         * group, so a bass drop swells the low satellites and a hat run makes
         * the top one shimmer. */
        lo = 0.02 + 0.24 * (double)(i & 3);
        gg = band_group(m, lo, lo + 0.22);
        hh = band_hit(m, lo, lo + 0.22);
        tess_sat_draw(c, &tmp, t, sc * (0.50 + 0.34 * gg + 0.20 * hh), m);
        tmp.x  = 1.0 - tmp.x;
        tmp.vx = -tmp.vx;
        if (tmp.x > 0.10 && tmp.x < 0.90)
            tess_sat_draw(c, &tmp, t, sc * (0.50 + 0.34 * gg + 0.20 * hh), m);
    }

    /* the near wall of the glass, and the reflection of the room sliding
     * across it */
    {
        static const int near_[4] = { 0, 1, 3, 2 };
        double xs[4], ys[4];
        int    cr[4], cg[4], cb[4];
        int    k;

        for (k = 0; k < 4; k++) {
            double tex = ts_glass_tex(0.15 + 0.7 * (double)(near_[k] & 1),
                                      0.10 + 0.8 * (double)((near_[k] >> 1) & 1));

            xs[k] = cxs[near_[k]];
            ys[k] = cys[near_[k]];
            cr[k] = (int)(40 + 44 * tex);
            cg[k] = (int)(78 + 72 * tex);
            cb[k] = (int)(118 + 96 * tex);
        }
        {
            double bg = band_group(m, 0.86, 1.00);
            double bh = band_hit(m, 0.86, 1.00);
            int    al = (int)(16 + 58 * bg + 50 * bh);

            if (al > 120) al = 120;
            ts_glass_face(c, xs, ys, cr, cg, cb, al);
        }
        for (k = 0; k < 4; k++) {
            double u = (double)(k + 1) / 5.0;
            double x0 = xs[0] + (xs[1] - xs[0]) * u;
            double y0 = ys[0] + (ys[1] - ys[0]) * u;
            double x1 = xs[3] + (xs[2] - xs[3]) * u;
            double y1 = ys[3] + (ys[2] - ys[3]) * u;

            cv_line(c, x0, y0, x1, y1, 1.0, 150, 200, 245, 12);
        }
    }

    /* the frame of the case: twelve edges, brightest where the light hits */
    {
        static const int eb[12][2] = {
            {0,1},{1,3},{3,2},{2,0},
            {4,5},{5,7},{7,6},{6,4},
            {0,4},{1,5},{2,6},{3,7}
        };
        int e;

        for (e = 0; e < 12; e++) {
            int    a = eb[e][0], b = eb[e][1];
            double depth = ((a & 4) ? 1.0 : 0.0) + ((b & 4) ? 1.0 : 0.0);

            cv_line(c, cxs[a], cys[a], cxs[b], cys[b], 1.4,
                    110, 180, 235, (int)(70 + 46 * (1.0 - depth * 0.5)));
        }
        cv_line(c, cxs[0], cys[0], cxs[2], cys[2], 0.8, 210, 240, 255, 90);
        cv_line(c, cxs[1], cys[1], cxs[3], cys[3], 0.8, 210, 240, 255, 90);
        cv_soft(c, cxs[0], cys[0], small_ * 0.02, 180, 225, 255, 70);
        cv_soft(c, cxs[2], cys[2], small_ * 0.02, 180, 225, 255, 60);
        cv_soft(c, cxs[1], cys[1], small_ * 0.02, 180, 225, 255, 60);
        cv_soft(c, cxs[3], cys[3], small_ * 0.02, 180, 225, 255, 60);
    }

    /* the case's reflection in the wet floor, at the room's own floor line */
    {
        double fy = h * 0.70;

        for (i = 0; i < 8; i++) {
            double sy = 2.0 * fy - cys[i];

            if (sy < 0.0 || sy > h)
                continue;
            cv_line(c, cxs[i], cys[i], cxs[i], sy, 1.0, 90, 150, 210, 40);
        }
    }

    /* dust in the shafts */
    for (i = 0; i < 70; i++) {
        double sx = fmod((double)i * 137.5 + t * (4.0 + (double)(i % 5)), w);
        double sy = fmod((double)i * 71.3 + t * (1.5 + (double)(i % 3)), h);
        double tw = 0.5 + 0.5 * sin(t * 1.7 + (double)i * 0.9);

        cv_soft(c, sx, sy, 1.0 + (double)(i % 3) * 0.5, 200, 225, 255,
                (int)(8 + 34 * tw * (0.35 + 0.45 * lv + 1.10 * high)));
    }

    /* the case's own light, one last breath on the hall */
    cv_soft(c, bx, by, S * 1.5, 60, 140, 235,
            clampi((int)(14 + 22 * lv), 0, 40));

    vp_grain(c, cv_i(t * 12.0));
}

/* ------------------------------------------------------------------ entry -- */

/* Resolution step for the big canvases. 1 paints at the frame's resolution, 2
 * at half, 3 at a third - chosen from a timer, not from a guess about the
 * hardware. The small panel on the music screen is never stepped. */
static int    s_q_step = 1;
static double s_q_avg;
/* What each step actually cost last time it was used, and when we last dropped
 * quality. Both exist so the ladder stops hunting: a look that sits on the
 * threshold used to climb, measure, fall, and climb again forever. */
static double s_q_cost[4];
static double s_q_t_down;
static double s_q_t_last;
static int    s_q_last_style = -1;
#define SQ_SETTLE_MS 5000.0   /* after dropping quality, stay here this long */
#define SQ_MARGIN    0.92     /* a step only counts as affordable below this */
static int    s_q_n;
static int    s_force_step;
static int    s_force_read;

/* ---- what the ladder judges ---------------------------------------------
 * The look's own drawing is barely half of a frame on the console: the rest is
 * SDL_RenderFlush, which is where the queued drawing actually runs, plus the
 * present and the flip the display waits on. Judging only the drawing is why a
 * 100 ms frame reached the ladder as about 70 ms, stayed under the 88 ms limit
 * and never dropped to step 3. main() reports the whole frame once per frame
 * through vis_art_frame_ms() and the ladder uses that number instead. */
static int    s_drew;            /* a look was drawn since the last report */
static double s_frame_ms;
static int    s_q_draw_w, s_q_draw_h;   /* the canvas the last look was drawn at */

static double art_now_ms(void)
{
    return (double)SDL_GetTicks();
}

/* ---- the ladder, run on every timed frame -------------------------------
 * It used to run inside the look's own draw call, so a frame that drew no look
 * was never judged - and the home screen draws no look. On the console that
 * left the menu pinned at step 1: 1920x1080, a 133 ms upload per frame, 150 ms
 * to answer the pad, and a home screen that looked frozen. The main loop times
 * every frame, flush and present included, and hands that number here.
 *
 * `dt` is the whole frame in milliseconds, not the drawing alone.
 */
static void art_ladder_tick(double dt)
{
    double      now   = art_now_ms();
    int         style = s_q_last_style;
    int         sid   = style >= 0 ? style : 0;
    const char *sname = style >= 0 ? vis_style_name(style) : "no look on screen";
    /* Before the first look is drawn there is nothing to ask for a size, and the
     * canvas is the full 1920x1080 the screen is (main.c owns those constants). */
    int         w     = s_q_draw_w > 0 ? s_q_draw_w : 1920;
    int         h     = s_q_draw_h > 0 ? s_q_draw_h : 1080;

    s_q_avg = s_q_n ? s_q_avg * 0.85 + dt * 0.15 : dt;
    if (s_q_step >= 1 && s_q_step <= 3)
        s_q_cost[s_q_step] = s_q_cost[s_q_step] > 0.0
                           ? s_q_cost[s_q_step] * 0.85 + dt * 0.15 : dt;
    if (s_q_n < 100)
        s_q_n++;
    if (s_q_n >= 8) {
        /* Full resolution is the default and the point: the picture stays
         * sharp until a frame is genuinely over budget, not merely slower
         * than a desktop refresh. Only a look that cannot hold ~17 fps steps
         * down.
         *
         * Going back up is decided on the *remembered* cost of the better
         * step, not on how fast the current one is: at step 2 a heavy look
         * runs at 21 ms, which says nothing about whether step 1 fits, and
         * judging by it is what made the ladder flap. And once quality has
         * been dropped it stays dropped for a few seconds, because every
         * change is a visible pop and a look on the threshold would
         * otherwise hunt. */
        double budget = s_q_step == 1 ? cfg.quality.budget_step1_ms
                                      : cfg.quality.budget_ms;

        if (s_q_avg > budget && s_q_step < cfg.quality.max_step) {
            log_msg(LOG_INFO, "vis",
                    "quality step %d -> %d (reason: over budget, %.1f ms > %.0f ms at %dx%d, style %d %s)",
                    s_q_step, s_q_step + 1, s_q_avg, budget,
                    w / s_q_step, h / s_q_step, sid,
                    sname);
            s_q_step++;
            s_q_t_down = now;
            s_q_avg = 0.0;
            s_q_n = 0;
        } else if (s_q_step > 1) {
            int    better = s_q_step - 1;
            double need   = better == 1 ? cfg.quality.budget_step1_ms
                                        : cfg.quality.budget_ms;
            double settle = cfg.quality.settle_seconds * 1000.0;
            double was    = s_q_cost[better];
            double hold   = now - s_q_t_down;

            /* A step that was never measured here cannot be judged - and
             * until it is, a look that started low can never climb, which
             * is what made every session end pinned at step 3. So a step
             * with no cost on record is probed once, after the settle: it
             * runs, it is measured, and the normal rules decide whether it
             * stays. That is also the whole hardware detection: the machine
             * says what it can do by doing it, on any PS4 model. */
            if (was <= 0.0 && hold > settle) {
                log_msg(LOG_INFO, "vis",
                        "quality step %d -> %d (reason: step %d has no measurement on this console yet; probing it, at %dx%d, style %d %s)",
                        s_q_step, better, better, w / s_q_step, h / s_q_step,
                        sid, sname);
                s_q_step = better;
                s_q_avg = 0.0;
                s_q_n = 0;
            } else if (was > 0.0 && was < need * SQ_MARGIN
                && hold > settle) {
                log_msg(LOG_INFO, "vis",
                        "quality step %d -> %d (reason: step %d measured %.1f ms, under %.0f ms budget; %.1f s since last drop, at %dx%d, style %d %s)",
                              s_q_step, better, better, was, need,
                              hold / 1000.0, w / s_q_step, h / s_q_step,
                              sid, sname);
                s_q_step = better;
                s_q_avg = 0.0;
                s_q_n = 0;
            } else if (was > 0.0 && hold <= settle
                       && was < need * SQ_MARGIN
                       && now - s_q_t_last > 2000.0) {
                /* said once every few seconds, so the log shows why a look
                 * that could climb is not climbing */
                s_q_t_last = now;
                log_msg(LOG_DEBUG, "vis",
                        "holding step %d (reason: step %d measured %.1f ms would fit, but only %.1f s of the %.0f s settle)",
                        s_q_step, better, was, hold / 1000.0,
                        cfg.quality.settle_seconds);
            }
        }
    }
}

void vis_art_frame_ms(double frame_ms)
{
    if (frame_ms <= 0.0)
        return;
    s_drew     = 0;
    s_frame_ms = frame_ms;
    if (s_force_step)
        return;
    art_ladder_tick(frame_ms);
}

int vis_art_step(void)
{
    return s_q_step;
}

/* VIS_STEP=2 or 3 pins the step, so the reduced path can be looked at without
 * waiting for a slow machine to choose it. */
static void force_step_read(void)
{
    const char *e;

    if (s_force_read)
        return;
    s_force_read = 1;
    e = getenv("VIS_STEP");
    if (e && e[0] >= '1' && e[0] <= '3' && e[1] == '\0')
        s_force_step = e[0] - '0';
}

int vis_art_draw(SDL_Renderer *r, const UiModel *m, int style,
                 int x, int y, int w, int h)
{
    /* GPU path. Until 2026-11-25 this block drew a GPU frame and then let the
     * canvas draw the same scene over it and blit that instead - so when Piglet
     * did initialise, the picture was the canvas all along and the GPU work was
     * thrown away. It is now a takeover that returns, and it is opt-in at
     * compile time (`VIS_GPU_TAKEOVER`) because no Piglet surface has ever been
     * confirmed on this console. Without the flag the GPU path is not touched at
     * all and the canvas is the only renderer, which is the state that shipped. */
#ifdef VIS_GPU_TAKEOVER
    {
        static int gv_ready = -1;
        if (gv_ready < 0) { gv_ready = gpu_vis_init(1920, 1080); gpu_vis_select(style); }
        if (gv_ready) {
            gpu_vis_frame(0.016f, (float)m->vis_level / 100.0f);
            return 1;                      /* the look is drawn; do not paint it twice */
        }
    }
#endif

    Cv  c;
    int step, ok;
    double big, t0;

    if (style < 0 || style >= VIS_STYLE_COUNT)
        style = VIS_STYLE_SPECTRUM;
    if (w < 32 || h < 24)
        return 0;

    /* The settings are read out of config.ini from here on; this only fills
     * the defaults in, which the host preview relies on. */
    cfg_ready();

    peaks_track(m);
    force_step_read();

    /* Painted at the frame's own resolution by default - half resolution was
     * the main thing making every look look soft. A big canvas that cannot
     * hold its frame time steps down on its own (see the timer below) instead
     * of stuttering, and steps back up when there is room again. */
    big = (double)w * (double)h;
    t0  = big > 400000.0 ? art_now_ms() : 0.0;
    step = big > 400000.0 ? s_q_step : 1;
    if (s_force_step)
        step = s_force_step;
    if (step < 1)
        step = 1;
    s_paint_step = step;
    s_bloom_boost = (style == VIS_STYLE_RAVE) ? RV_BLOOM_GAIN
                  : (style == VIS_STYLE_TESSERACT) ? 1.45 : 1.0;
    c.w = w / step;
    c.h = h / step;
    if (c.w < 32)
        c.w = w;
    /* Row alignment matters more than three pixels of width: a canvas row must
     * be a whole number of 16-byte units or the texture upload takes a slow
     * path. 546 px at step 3 is 2184 bytes a row, not a multiple of 16; rounded
     * up to 548 it is 2192, and the extra columns are cropped on present. */
    c.w = (c.w + 3) & ~3;
    if (c.h < 24)
        c.h = h;
    c.p = cv_get(c.w, c.h);
    if (!c.p)
        return 0;
    /* Rave's first act is to copy a full-canvas base over the frame, so for that
     * one look the clear is a megapixel written and immediately overwritten.
     * Every other look starts from it. */
    if (style != VIS_STYLE_RAVE)
        cv_fill(&c, 8, 10, 18);

    switch (style) {
    case VIS_STYLE_SPECTRUM: art_spectrum(&c, m); break;
    case VIS_STYLE_WAVE:     art_wave(&c, m);     break;
    case VIS_STYLE_RADIAL:   art_radial(&c, m);   break;
    case VIS_STYLE_PULSE:    art_pulse(&c, m);    break;
    case VIS_STYLE_MIRROR:   art_mirror(&c, m);   break;
    case VIS_STYLE_BLOCKS:   art_blocks(&c, m);   break;
    case VIS_STYLE_SCOPE:    art_scope(&c, m);    break;
    case VIS_STYLE_ORBIT:    art_orbit(&c, m);    break;
    case VIS_STYLE_NEON:     art_neon(&c, m);     break;
    case VIS_STYLE_LIQUID:   art_liquid(&c, m);   break;
    case VIS_STYLE_FLAG:     art_flag(&c, m);     break;
    case VIS_STYLE_WORM:     art_worm(&c, m);     break;
    case VIS_STYLE_WINDMILL: art_windmill(&c, m); break;
    case VIS_STYLE_DANCE:    art_dance(&c, m);    break;
    case VIS_STYLE_DANCE2:   art_dance2(&c, m);   break;
    case VIS_STYLE_DANCE3:   art_dance3(&c, m);   break;
    case VIS_STYLE_TESSERACT:
        art_tesseract(&c, m);
        break;
    default:
        art_rave(&c, m);
        break;
    }

    /* each look gets its own last layer: a floor to stand on, a sky behind it,
     * or the hardware it would be built into */
    switch (style) {
    case VIS_STYLE_SPECTRUM:
        fx_wall(&c, 70, 105, 170, 24);
        fx_reflect(&c, h * 0.86, 0.55, 0.55);
        break;
    case VIS_STYLE_WAVE:
        fx_grid_hint(&c, 60, 120, 190, 26);
        fx_reflect(&c, h * 0.50, 0.30, 0.90);
        break;
    case VIS_STYLE_RADIAL:
        fx_reflect(&c, h * 0.64, 0.32, 0.25);
        break;
    case VIS_STYLE_PULSE:
        fx_reflect(&c, h * 0.62, 0.30, 0.35);
        break;
    case VIS_STYLE_MIRROR:
        fx_reflect(&c, h * 0.55, 0.42, 0.65);
        break;
    case VIS_STYLE_BLOCKS:
        fx_bezel(&c);
        break;
    case VIS_STYLE_SCOPE:
        /* nothing: the lab is a room, not a plate. The tube's own light, the
         * smoke and the dust are all in art_scope, and the room has no water
         * for fx_reflect to work on. */
        break;
    case VIS_STYLE_ORBIT:
        fx_stars(&c, m->elapsed_sec, 90, h);
        fx_reflect(&c, h * 0.58, 0.28, 0.20);
        break;
    case VIS_STYLE_NEON:
        fx_stars(&c, m->elapsed_sec * 0.6, 70, h * 0.55);
        fx_reflect(&c, h * 0.62, 0.34, 0.15);
        break;
    case VIS_STYLE_FLAG:
        fx_reflect(&c, h * 0.90, 0.30, 0.20);
        break;
    case VIS_STYLE_DANCE:
    case VIS_STYLE_DANCE2:
    case VIS_STYLE_DANCE3:
        fx_reflect(&c, h * 0.884, 0.34, 0.16);
        break;
    case VIS_STYLE_WORM:
        fx_reflect(&c, h * 0.78, 0.22, 0.12);
        break;
    case VIS_STYLE_WINDMILL:
        fx_stars(&c, m->elapsed_sec, 120, h * 0.55);
        fx_reflect(&c, h * 0.66, 0.26, 0.10);
        break;
    case VIS_STYLE_RAVE:
        fx_lasers(&c, m->elapsed_sec, (double)m->vis_level, h * 0.55);
        break;
    default:
        break;
    }

    art_finish(&c, m);
    ok = art_present(r, &c, x, y, w, h);

    /* this frame drew a look, so main will hand back what the whole frame cost */
    (void)t0;   /* the frame is timed by main(); the ladder reads that */
    s_drew = 1;

    /* The ladder itself is art_ladder_tick() now: it runs on every frame the
     * main loop times, including the home screen's, which draws no look. */
    s_q_draw_w = w;
    s_q_draw_h = h;
    /* A different style is a different workload, so what the last one cost
     * at each step says nothing about this one. Forget it, and let this one
     * be measured from scratch instead of being judged on another look's
     * numbers. */
    if (style != s_q_last_style) {
        s_q_last_style = style;
        s_q_cost[1] = s_q_cost[2] = s_q_cost[3] = 0.0;
        s_q_avg = 0.0;
        s_q_n   = 0;
        /* a new style may also bring a new ceiling from config.ini */
        if (s_q_step > cfg.quality.max_step)
            s_q_step = cfg.quality.max_step;
    }
    return ok;
}

/* ---- the escalating stress scene (diagnostic builds only) ----------------
 * Grafted in with the round-9 renderer: the test draws through this file's own
 * canvas and its bloom pass, so what it measures is what a look costs. Behind
 * ULTIMATE_DIAG so it never sits in the shipping renderer. */
#ifdef ULTIMATE_DIAG
/* ---- the escalating stress scene ---------------------------------------- *
 * Built for one question: how much picture can this console put on screen at
 * 1080p before the frame budget is gone? Each stage is the same room with twice
 * as much in it, and every fourth stage turns on a whole-frame pass - a
 * reflection, a fog layer, then full-canvas overdraw - because those are what
 * actually cost a frame here, not element count alone.
 *
 * The picture is music-driven throughout: bar heights are the bands, the light
 * on the floor follows the level, the spheres orbit on the beat's clock. A stage
 * that is slow is slow with a live frame, not an idle one.
 *
 * The counts are deliberately blunt. This is a limit finder, not a look.
 */
typedef struct {
    int bars, glows, balls, beams, stars;
    int reflect, fog, overdraw;
    const char *note;
} StressSpec;

static const StressSpec k_stress[] = {
    {   32,   4,   2,   4,   200, 0, 0, 0, "sky, one light, a few bars"       },
    {   64,   8,   4,   8,   400, 0, 0, 0, "twice the bars and lights"        },
    {  128,  16,   8,  16,   800, 1, 0, 0, "plus a reflection pass"          },
    {  128,  16,   8,  16,   800, 1, 1, 0, "plus a fog pass"                 },
    {  256,  32,  16,  32,  1600, 1, 1, 0, "twice everything"                },
    {  256,  32,  16,  32,  1600, 1, 1, 1, "plus one full-canvas overdraw"   },
    {  512,  64,  32,  64,  3200, 1, 1, 1, "twice everything again"          },
    {  512,  64,  32,  64,  3200, 1, 1, 2, "plus two full-canvas overdraws"  },
    { 1024, 128,  64, 128,  6400, 1, 1, 3, "four times the elements"         },
    { 2048, 256, 128, 256, 12800, 1, 1, 4, "past any sane budget"            },
};

int vis_art_stress_stages(void)
{
    return (int)(sizeof(k_stress) / sizeof(k_stress[0]));
}

void vis_art_stress_spec(int stage, int *out8)
{
    const StressSpec *s;

    if (stage < 0 || stage >= vis_art_stress_stages() || !out8)
        return;
    s = &k_stress[stage];
    out8[0] = s->bars;
    out8[1] = s->glows;
    out8[2] = s->balls;
    out8[3] = s->beams;
    out8[4] = s->stars;
    out8[5] = s->reflect;
    out8[6] = s->fog;
    out8[7] = s->overdraw;
}

const char *vis_art_stress_note(int stage)
{
    if (stage < 0 || stage >= vis_art_stress_stages())
        return "";
    return k_stress[stage].note;
}

static void stress_scene(Cv *c, const UiModel *m, const StressSpec *sp, double t)
{
    double horizon = (double)c->h * 0.68;
    double level   = (double)m->vis_level;
    int    i, r, g, b;

    /* the room */
    cv_vgrad(c, 0, 0, c->w, (int)horizon, 8, 10, 22, 24, 32, 58);
    cv_vgrad(c, 0, (int)horizon, c->w, c->h - (int)horizon, 20, 24, 44, 5, 7, 14);

    /* one motivated source, above the horizon */
    cv_soft(c, (double)c->w * 0.5, horizon - (double)c->h * 0.06,
            (double)c->w * 0.22, 120, 190, 255, 60);

    /* the music: one bar per band, repeated as the bar count grows */
    for (i = 0; i < sp->bars; i++) {
        int    band = i % VIS_BANDS;
        double v    = (double)m->vis_bands[band];
        double u    = (double)i / (double)(sp->bars > 1 ? sp->bars - 1 : 1);
        double bh   = (0.05 + 0.55 * v) * (double)c->h;
        double bx   = u * (double)c->w;
        double bw   = (double)c->w / (double)sp->bars * 0.55;

        art_col(v, &r, &g, &b);
        cv_taper(c, bx, horizon, bx, horizon - bh,
                 bw * 0.5, bw * 0.18, r, g, b, 200);
    }

    /* floor lights, level-driven */
    for (i = 0; i < sp->glows; i++) {
        double u  = (double)(i + 1) / (double)(sp->glows + 1);
        double rr = 24.0 + 80.0 * (0.4 + 0.6 * level);

        art_col((double)i / (double)(sp->glows > 1 ? sp->glows : 1), &r, &g, &b);
        cv_ell_soft(c, u * (double)c->w, horizon + (double)c->h * 0.12,
                    rr * 1.6, rr * 0.5, r, g, b, (int)(60.0 + 90.0 * level));
    }

    /* spheres, orbiting on the music's clock */
    for (i = 0; i < sp->balls; i++) {
        double a  = t * (0.6 + 0.05 * (double)(i % 7)) + (double)i * 2.399963;
        double rr = 6.0 + 18.0 * (0.5 + 0.5 * sin(t * 1.3 + (double)i));
        double bx = (double)c->w * 0.5 + cos(a) * (double)c->w * 0.26;
        double by = horizon - (double)c->h * 0.10 + sin(a * 1.3) * (double)c->h * 0.060;

        art_col((double)i / (double)(sp->balls > 1 ? sp->balls : 1), &r, &g, &b);
        cv_ball(c, bx, by, rr, r, g, b, 255, 255, 245);
    }

    /* beams from the source */
    for (i = 0; i < sp->beams; i++) {
        double a  = (double)i * 2.399963 + t * 0.4;
        double xs[3], ys[3];

        art_col(0.35 + 0.6 * (double)(i % 5) / 5.0, &r, &g, &b);
        xs[0] = (double)c->w * 0.5;
        ys[0] = horizon - (double)c->h * 0.06;
        xs[1] = xs[0] + cos(a) * (double)c->w * 0.5;
        ys[1] = ys[0] + sin(a) * (double)c->h * 0.5;
        xs[2] = xs[1] + 18.0;
        ys[2] = ys[1] + 12.0;
        cv_poly(c, xs, ys, 3, r, g, b, 36);
    }

    /* dust */
    fx_stars(c, t, sp->stars, horizon);

    /* the whole-frame passes, which are the expensive part on this console */
    if (sp->reflect)
        fx_reflect(c, horizon, 0.40, 0.5);
    if (sp->fog) {
        art_col(0.2, &r, &g, &b);
        cv_soft(c, (double)c->w * 0.5, (double)c->h * 0.45,
                (double)c->w * 0.95, r, g, b, 40);
    }
    /* The overdraw is deliberately the expensive stamp and not the cheap one.
     * A single huge haze (radius above 170) falls back to a coarse grid and cost
     * LESS than the stage before it on the host - a staircase that goes down is
     * not a limit finder. Nine medium glows per pass, radius below the coarse
     * threshold, is work that scales with the count. */
    for (i = 0; i < sp->overdraw; i++) {
        int k;

        art_col(0.5 + 0.5 * (double)i / 4.0, &r, &g, &b);
        for (k = 0; k < 9; k++)
            cv_soft(c, (double)c->w * (0.1 + 0.1 * (double)k),
                    (double)c->h * 0.5, 120.0, r, g, b, 18);
    }
}

int vis_art_stress(SDL_Renderer *r, const UiModel *m, int stage,
                   int x, int y, int w, int h)
{
    Cv   c;
    int  step, ok;

    if (stage < 0 || stage >= vis_art_stress_stages())
        return 0;
    if (w < 32 || h < 24)
        return 0;

    cfg_ready();
    step = s_force_step > 0 ? s_force_step : 1;
    if (step < 1)
        step = 1;
    s_paint_step = step;
    c.w = w / step;
    c.h = h / step;
    if (c.w < 32)
        c.w = w;
    c.w = (c.w + 3) & ~3;
    if (c.h < 24)
        c.h = h;
    c.p = cv_get(c.w, c.h);
    if (!c.p)
        return 0;

    cv_fill(&c, 8, 10, 18);
    stress_scene(&c, m, &k_stress[stage], m->elapsed_sec);
    art_finish(&c, m);
    ok = art_present(r, &c, x, y, w, h);

    s_drew     = 1;
    s_q_draw_w = w;
    s_q_draw_h = h;
    return ok;
}
#endif /* ULTIMATE_DIAG */

void vis_art_force_step(int step)
{
    s_force_step = (step >= 1 && step <= 3) ? step : 0;
    s_force_read = 1;
    if (s_force_step)
        s_q_step = s_force_step;
    vis_art_cache_invalidate();
}

