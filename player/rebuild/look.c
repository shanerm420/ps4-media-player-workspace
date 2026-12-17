/* look.c - PULSE, the reference look.
 *
 * Six layers, bottom up (see docs/LOOK-BRIEF.md):
 *   ground      deep indigo plate, a horizon glow behind the subject
 *   atmosphere  two drifting haze fields, cool and low contrast
 *   light       wide bloom behind the core, rim on each ring, floor bounce
 *   subject     a tunnel of rings; radius from perspective, energy per angle
 *               from the log-spaced bands, brightness from the beat envelope
 *   foreground  dust motes with parallax, a glass vignette
 *   grade       grain, black lift, one warm/cool split
 *
 * Rendered at 1/3 of the canvas and scaled up on the way to the screen: the
 * glow survives the scale, and the per-pixel cost drops ninefold. That is the
 * whole reason the shipped hypnotizer ran at 233 ms a frame and this does not.
 */
#include "look.h"

#include <math.h>
#if defined(__SSE2__)
#include <emmintrin.h>
#endif
#include <stdlib.h>
#include <string.h>

#define LUT 4096
#define TAU 6.28318530718f

static inline float rolloff(float c);
/* defined with the scene helpers; PULSE's filaments use it above them */
static inline float clamp01(float v);
static inline float fbm2(float x, float y);
/* defined with the scene kit, called by scene_render above it */
static void kit_build(void);

/* 1/(1+k d^2)^2: a gaussian's shape without its expf, for the halos that are
 * evaluated on every pixel of the frame */
static inline float soft(float d, float k)
{
    float q = 1.0f + k * d * d;

    return 1.0f / (q * q);
}

static float s_cos[LUT];
static int   s_lut;
static int   s_ang_w, s_ang_h;
static float *s_ang;          /* angle per pixel, 0..1 */
static float *s_rad;          /* radius per pixel, in units of height */

static void lut_build(void)
{
    int i;

    if (s_lut)
        return;
    for (i = 0; i < LUT; i++)
        s_cos[i] = cosf(TAU * (float)i / LUT);
    s_lut = 1;
}

static inline float fast_cos(float x)
{
    float f = x * (float)LUT / TAU;

    return s_cos[((int)f) & (LUT - 1)];
}

static void field_build(int w, int h)
{
    int i;
    float cx = w * 0.5f, cy = h * 0.46f;
    float inv = 1.0f / h;

    if (s_ang_w == w && s_ang_h == h)
        return;
    free(s_ang);
    free(s_rad);
    s_ang = (float *)malloc(sizeof(float) * (size_t)w * h);
    s_rad = (float *)malloc(sizeof(float) * (size_t)w * h);
    if (!s_ang || !s_rad) {
        free(s_ang);
        free(s_rad);
        s_ang = s_rad = NULL;
        s_ang_w = s_ang_h = 0;
        return;
    }
    for (i = 0; i < w * h; i++) {
        int x = i % w, y = i / w;
        float dx = (x + 0.5f) - cx;
        float dy = (y + 0.5f) - cy;
        float a = atan2f(dy, dx) / TAU + 0.5f;

        s_ang[i] = a - floorf(a);
        s_rad[i] = sqrtf(dx * dx + dy * dy) * inv;
    }
    s_ang_w = w;
    s_ang_h = h;
}

static uint32_t *s_buf;
static int       s_bw, s_bh;

/* Every transcendental in the pixel loop is a function of the radius alone, so
 * each one is a table built once per process: 3 expf and 1 logf per pixel was
 * 15 ms of a 640x360 frame on the host and would be several times that on the
 * console. 1,024 steps over r = 0..1.6 is finer than one screen pixel of a
 * 640x360 field.
 */
#define RLUT 1024
#define RMAX 1.6f

static float s_r_haze[RLUT];    /* exp(-r^2 * 9)   horizon bloom   */
static float s_r_core[RLUT];    /* exp(-r^2 * 150) the core        */
static float s_r_fog[RLUT];     /* exp(-r * 1.15)  far rings fade  */
static float s_r_clear[RLUT];   /* 1 - exp(-r * 26) the core stays clean */
static float s_r_phase[RLUT];   /* log(1 + r * 5.5) * 3            */
/* PULSE evaluates four radial falloffs on every pixel of the frame. Five
 * expf() calls a pixel at 960x540 measured 48.7 ms for that look on this host
 * (tools/bench-looks, 2026-12-02) and the frame-stutter gate caught the result
 * on the Now screen - 22.9 ms best against a 7.4 ms median. The falloffs depend
 * on r alone, so they belong in the table that already exists for the other
 * radial terms: a lerp between neighbours is exact enough at 1024 steps for a
 * smooth exponential and costs a load, a subtract and a multiply. */
static float s_r_32[RLUT];      /* exp(-r * 3.2)   tunnel haze      */
static float s_r_22[RLUT];      /* exp(-r * 2.2)   rib falloff      */
static float s_r_133[RLUT];     /* exp(-r / 0.075) heart glow       */
static float s_r_055[RLUT];     /* exp(-r * 0.55)  far rings stay hot */
/* The heart and its rim move with the beat, so their tables are rebuilt once a
 * frame (2 x 1024 expf, microseconds) instead of once a pixel. */
static float s_pulse_h[RLUT];   /* exp(-(r*r) / (0.0052 (1+0.4 beat))) */
static float s_pulse_rim[RLUT]; /* exp(-(r-0.074)^2 / 0.00008)       */
/* The streak is a function of x only and was evaluated per pixel of the water. */
/* 4096 columns covers every width this app draws (4K is 3840). A static array
 * rather than a malloc keeps the failure mode out of the frame: there is nothing
 * to fail. */
static float  s_streak[4096];
static int    s_streak_w;
static int   s_rlut;

static void rlut_build(void)
{
    int i;

    if (s_rlut)
        return;
    for (i = 0; i < RLUT; i++) {
        float r = RMAX * (float)i / (float)(RLUT - 1);

        s_r_haze[i]  = expf(-(r * r) * 9.0f);
        s_r_core[i]  = expf(-(r * r) * 150.0f);
        s_r_fog[i]   = expf(-r * 1.15f);
        s_r_clear[i] = 1.0f - expf(-r * 26.0f);
        s_r_phase[i] = logf(1.0f + r * 5.5f) * 3.0f;
        s_r_32[i]    = expf(-r * 3.2f);
        s_r_22[i]    = expf(-r * 2.2f);
        s_r_133[i]   = expf(-r / 0.075f);
        s_r_055[i]   = expf(-r * 0.55f);
    }
    s_rlut = 1;
}

/* A radial table read with a lerp between neighbours. Clamped, branch-light and
 * cache-resident: the whole point is that no expf() is left in the pixel loop. */
static inline float rlerp(const float *t, float r)
{
    float f = r * ((float)(RLUT - 1) / RMAX);
    int   k = (int)f;
    float a;

    if (k < 0)
        return t[0];
    if (k >= RLUT - 1)
        return t[RLUT - 1];
    a = f - (float)k;
    return t[k] + (t[k + 1] - t[k]) * a;
}

uint32_t *look_pulse_render(int w, int h, const LookAudio *a)
{
    int x, y, i;
    float beat = a->beat;
    float low  = 0.50f * a->band[0] + 0.30f * a->band[1] + 0.20f * a->band[2];
    float hy   = 0.585f;                 /* the waterline, screen space */

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    rlut_build();
    field_build(w, h);
    if (!s_ang || !s_rad)
        return NULL;
    /* Per-frame radial tables: the heart swells with the beat, so these cannot
     * live in rlut_build(), but 2048 expf a frame is free next to 518,400. */
    {
        float hg = 0.0052f * (1.0f + 0.40f * beat);

        for (i = 0; i < RLUT; i++) {
            float r = RMAX * (float)i / (float)(RLUT - 1);
            float dr = r - 0.074f;

            s_pulse_h[i]   = expf(-(r * r) / hg);
            s_pulse_rim[i] = expf(-(dr * dr) / 0.00008f);
        }
    }
    if (s_streak_w != w && w <= (int)(sizeof(s_streak) / sizeof(s_streak[0]))) {
        for (x = 0; x < w; x++) {
            float fx = (float)x / (float)w - 0.5f;

            s_streak[x] = expf(-fabsf(fx) / 0.05f);
        }
        s_streak_w = w;
    }
    if (s_bw != w || s_bh != h) {
        free(s_buf);
        s_buf = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)w * h);
        s_bw = s_buf ? w : 0;
        s_bh = s_buf ? h : 0;
        if (!s_buf)
            return NULL;
    }

    for (y = 0; y < h; y++) {
        float fy = (float)y / h;

        for (x = 0; x < w; x++) {
            int   k = y * w + x;
            float r = s_rad[k];
            float ang = s_ang[k];
            float cr, cg, cb, hz, vig, v;

            if (fy > hy) {
                /* --- the water ------------------------------------------
                 * Near-black, with the ripple field the reflection pass
                 * below will break the wall into. Drawn as water rather
                 * than as a dark floor so the seam is a waterline, not a
                 * horizon. */
                float d = (fy - hy) / (1.0f - hy);
                float rip = 0.5f + 0.5f * fast_cos(r * 70.0f -
                                                   a->t * 2.1f + ang * 3.0f);
                float streak = (s_streak_w == w) ? s_streak[x] : 0.0f;

                cr = 0.026f + 0.014f * (1.0f - d);
                cg = 0.022f + 0.011f * (1.0f - d);
                cb = 0.024f + 0.012f * (1.0f - d);
                cr += (0.075f * rip + 0.30f * streak) * (1.0f - d) *
                      (0.45f + 0.55f * low);
                cg += (0.032f * rip + 0.13f * streak) * (1.0f - d) *
                      (0.45f + 0.55f * low);
                cb += (0.016f * rip + 0.05f * streak) * (1.0f - d) *
                      (0.45f + 0.55f * low);
                vig = 1.0f - 0.35f * r * r;
            } else {
                /* --- the tunnel ------------------------------------------
                 * Depth from the radius: the axis is far away, the rim of
                 * the frame is close, so a ring at constant world z bunches
                 * towards the vanishing point exactly as a tunnel does.
                 * Longitudinal ribs + receding rings = a tube, not a
                 * target. The palette is the comp's: rust walls, ember
                 * light, one warm heart. */
                float depth = 1.15f / (r + 0.055f);
                float rib, ring, energy, fa, fr;
                int   i0;

                cr = 0.082f + 0.032f * (1.0f - fy);
                cg = 0.048f + 0.016f * (1.0f - fy);
                cb = 0.036f + 0.012f * (1.0f - fy);
                hz = rlerp(s_r_32, r);
                cr += 0.42f * hz * (0.30f + 0.45f * low);
                cg += 0.16f * hz * (0.30f + 0.45f * low);
                cb += 0.055f * hz * (0.30f + 0.45f * low);
                {
                    float wb = expf(-(hy - fy) * 6.5f) * 0.40f;

                    cr += 0.30f * wb; cg += 0.10f * wb; cb += 0.030f * wb;
                }
                rib = 0.5f + 0.5f * fast_cos(ang * TAU * 13.0f + 0.4f);
                rib *= rib; rib *= rib; rib *= rib;
                rib *= 0.35f + 0.85f * beat;
                /* the ribs are near the camera at the rim, so they dim fast:
                 * without this they overran the rings and the frame read as a
                 * sunburst (after-PULSE-960.png, first pass) */
                rib *= rlerp(s_r_22, r);
                ring = depth * 1.25f - a->t * 1.30f;
                ring = 0.5f + 0.5f * fast_cos(ring * TAU);
                ring *= ring; ring *= ring; ring *= ring; ring *= ring;
                /* which band owns this rib: interpolated, never quantised */
                fa = ang * 10.0f;
                i0 = (int)fa;
                fr = fa - (float)i0;
                energy = a->band[i0 % LOOK_BANDS] * (1.0f - fr) +
                         a->band[(i0 + 1) % LOOK_BANDS] * fr;
                ring *= 0.35f + 0.85f * (0.45f * energy + 0.55f * low);
                ring *= rlerp(s_r_055, r);     /* the far rings stay hot */
                cr += 0.40f * rib + 0.52f * ring;
                cg += 0.17f * rib + 0.20f * ring;
                cb += 0.07f * rib + 0.06f * ring;
                vig = 1.0f - 0.45f * r * r;
            }

            /* --- the heart ------------------------------------------------
             * One warm sphere on the axis with a bright rim and slow
             * filaments running through it; the beat swells its radius and
             * the low band swells its light. The air around it is lit by
             * the same source, wider than the sphere. */
            {
                float k2 = 0.70f + 0.55f * low;

                /* Everything the heart adds is dead outside a radius of 0.30:
                 * the rim is exp(-(r-0.074)^2/0.00008), which is 1e-276 at
                 * r = 0.30, and the sphere's own gaussian is 1e-8. So the two
                 * table reads and the two value-noise octaves of fbm2 - which
                 * ran on every pixel of the frame - now run only where they can
                 * change a colour. */
                if (r < 0.30f) {
                    float heart = rlerp(s_pulse_h, r);
                    float rim = rlerp(s_pulse_rim, r);
                    float lit = 0.40f + 0.80f *
                                fbm2(ang * 5.2f, r * 26.0f - a->t * 0.60f);

                    cr += (0.96f * heart + 0.74f * rim * lit) * k2;
                    cg += (0.66f * heart + 0.33f * rim * lit) * k2;
                    cb += (0.42f * heart + 0.13f * rim * lit) * k2;
                }
                hz = rlerp(s_r_133, r);
                cr += 0.28f * hz * (0.45f + 0.55f * low);
                cg += 0.12f * hz * (0.45f + 0.55f * low);
                cb += 0.04f * hz * (0.45f + 0.55f * low);
            }

            cr = rolloff(cr); cg = rolloff(cg); cb = rolloff(cb);
            if (vig < 0.30f) vig = 0.30f;
            v = (float)(((unsigned)k * 2654435761u) & 255u) / 255.0f;
            v = (v - 0.5f) * 0.006f;
            s_buf[k] = RGB((int)(clamp01(cr * vig + v) * 255.0f),
                           (int)(clamp01(cg * vig + v) * 255.0f),
                           (int)(clamp01(cb * vig + v) * 255.0f));
        }
    }

    /* The reflection: finished water pixels take their colour from the
     * finished wall above the waterline, broken by the ripples the water
     * already carries. Two in-loop attempts both stepped at the seam, which
     * is why this stays a pass over the finished buffer. */
    {
        int cy = (int)(h * hy);

        for (y = cy; y < h; y++) {
            int my = 2 * cy - y;
            float d = (float)(y - cy) / (float)(h - cy);
            float ramp = d / 0.04f;
            float kk = (1.0f - d * 0.55f) * 0.55f;

            if (ramp > 1.0f) ramp = 1.0f;
            kk *= ramp;
            if (my < 0)
                break;
            /* The wobble and the fade depend on y alone. They used to be
             * evaluated inside the x loop - one sinf and a float-to-int per
             * pixel of the water - which is the same value recomputed w times
             * a row. */
            {
                int wob = (int)(2.5f * sinf((float)y * 0.071f + a->t * 1.6f));
                int ka = (int)(kk * 230.0f);

            for (x = 0; x < w; x++) {
                int sx = x + wob;
                uint32_t s, dp;
                int sr, sg, sb, dr, dg, db;

                if (sx < 0) sx = 0;
                if (sx > w - 1) sx = w - 1;
                s  = s_buf[(size_t)my * w + sx];
                dp = s_buf[(size_t)y * w + x];
                sr = (s >> 16) & 255; sg = (s >> 8) & 255; sb = s & 255;
                dr = (dp >> 16) & 255; dg = (dp >> 8) & 255; db = dp & 255;
                dr += (sr * ka) / 255;
                dg += (sg * ka) / 255;
                db += (sb * ka) / 255;
                if (dr > 255) dr = 255;
                if (dg > 255) dg = 255;
                if (db > 255) db = 255;
                s_buf[(size_t)y * w + x] = RGB(dr, dg, db);
            }
            }
        }
    }

    /* embers: warm specks drifting up through the light, parallaxed by
     * depth. They used to be teal dust, which fought the warm palette. */
    for (i = 0; i < 70; i++) {
        float seed = (float)i * 127.1f;
        float d = 0.30f + 0.70f * (float)((i * 37) % 100) / 100.0f;
        float px = fmodf(seed * 3.7f + a->t * (4.0f + 9.0f * d), (float)w);
        float py = fmodf(seed * 9.1f - a->t * (3.0f + 6.0f * d) + h, (float)h);
        float br = 0.10f + 0.40f * d * (0.45f + 0.55f * a->level);
        int   rad = (int)(1.0f + 2.0f * d);

        if (px < 0 || px >= (float)w || py < 0 || py >= (float)h)
            continue;
        /* additive, written straight into the buffer: the soft-dot helper
         * blends towards its colour and turned warm embers green */
        for (y = (int)py - rad; y <= (int)py + rad; y++) {
            for (x = (int)px - rad; x <= (int)px + rad; x++) {
                float dd, fall;
                uint32_t q;
                int qr, qg, qb;

                if (x < 0 || x >= w || y < 0 || y >= h)
                    continue;
                dd = (float)((x - (int)px) * (x - (int)px) +
                             (y - (int)py) * (y - (int)py));
                fall = expf(-dd / (float)(rad * rad + 1));
                q = s_buf[(size_t)y * w + x];
                qr = (q >> 16) & 255; qg = (q >> 8) & 255; qb = q & 255;
                qr += (int)(255.0f * br * fall * 0.55f);
                qg += (int)(120.0f * br * fall * 0.55f);
                qb += (int)(45.0f  * br * fall * 0.55f);
                if (qr > 255) qr = 255;
                if (qg > 255) qg = 255;
                if (qb > 255) qb = 255;
                s_buf[(size_t)y * w + x] = RGB(qr, qg, qb);
            }
        }
    }

    return s_buf;
}

/* ---- the look set -------------------------------------------------------- */

static uint32_t *buf_get(int w, int h)
{
    if (s_buf && s_bw == w && s_bh == h)
        return s_buf;
    free(s_buf);
    s_buf = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)w * (size_t)h);
    s_bw = s_buf ? w : 0;
    s_bh = s_buf ? h : 0;
    return s_buf;
}

static float band_lerp(const float *b, float u)
{
    float f;
    int i;

    if (u < 0) u = 0;
    if (u > 1) u = 1;
    f = u * (float)(LOOK_BANDS - 1);
    i = (int)f;
    if (i >= LOOK_BANDS - 1)
        return b[LOOK_BANDS - 1];
    return b[i] * (1.0f - (f - (float)i)) + b[i + 1] * (f - (float)i);
}

/* The order a glass prism throws: violet, blue, cyan, green, amber, red. Six
 * stops, because a two-stop ramp through green went grey in the middle. */
static void prism_rgb(float u, float *r, float *g, float *b)
{
    static const float st[6][3] = {
        {0.62f, 0.26f, 0.98f}, {0.24f, 0.44f, 1.00f}, {0.18f, 0.96f, 0.86f},
        {0.40f, 1.00f, 0.36f}, {1.00f, 0.70f, 0.16f}, {1.00f, 0.20f, 0.26f},
    };
    float f;
    int i;

    if (u < 0) u = 0;
    if (u > 1) u = 1;
    f = u * 5.0f;
    i = (int)f;
    if (i > 4) i = 4;
    f -= (float)i;
    *r = st[i][0] + (st[i + 1][0] - st[i][0]) * f;
    *g = st[i][1] + (st[i + 1][1] - st[i][1]) * f;
    *b = st[i][2] + (st[i + 1][2] - st[i][2]) * f;
}

/* Filmic tone curve (the Narkowicz fit of the ACES curve), not a rational
 * rolloff. The old c/(1+0.55c) topped out at 0.64 for a white scene value, so
 * every frame in the set reached only two thirds of the display's range and
 * read as milky. This one keeps the toe (no crushed shadows), puts the
 * shoulder at 0.80 for scene white and 0.93 for a highlight twice that, so
 * bright detail separates instead of clipping, and the mid slope gives the
 * contrast the flat rolloff never had. Exposure is per-look, folded into gain. */
static inline float rolloff(float c)
{
    float x;

    if (c <= 0.0f)
        return 0.0f;
    x = c * 1.00f;
    return (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f);
}

/* distance from a point to a segment, in the same units as the inputs */
static float seg_dist(float px, float py, float x0, float y0, float x1, float y1)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = dx * dx + dy * dy;
    float t = len > 0 ? ((px - x0) * dx + (py - y0) * dy) / len : 0;

    if (t < 0) t = 0;
    if (t > 1) t = 1;
    dx = px - (x0 + t * dx);
    dy = py - (y0 + t * dy);
    return sqrtf(dx * dx + dy * dy);
}

/* SPECTRUM - a prism on a rock in a night sea. One beam comes in from the dark,
 * the prism breaks it into a fan of rays, and each ray's reach is its band.
 * Techniques: ground (sea and air), atmosphere (horizon haze), a motivated
 * light (the beam), the subject (the fan), a reflection, and a grade. */
#define SPX_HORIZON 0.615f
#define SPX_APEX_X  0.300f
#define SPX_APEX_Y  0.455f

static inline void spectrum_at(float fx, float fy, const LookAudio *a,
                               float *cr, float *cg, float *cb)
{
    /* ground: night sky over a dark sea, both lifted near the horizon */
    if (fy < SPX_HORIZON) {
        float v = fy / SPX_HORIZON;             /* 0 at the top, 1 at the line */
        float hz = expf(-(1.0f - v) * (1.0f - v) * 16.0f);

        /* The first measurement of this frame was 98% near-black: the fan was
         * painted on a void. The night is lifted until the air is a value of
         * its own - still night, but a place the eye can read depth in. */
        *cr = 0.040f + 0.026f * v;
        *cg = 0.052f + 0.066f * v;
        *cb = 0.088f + 0.120f * v;
        *cr += 0.030f * hz;
        *cg += 0.078f * hz;
        *cb += 0.112f * hz;
    } else {
        float v = (fy - SPX_HORIZON) / (1.0f - SPX_HORIZON);

        *cr = 0.020f + 0.018f * (1.0f - v);
        *cg = 0.026f + 0.026f * (1.0f - v);
        *cb = 0.044f + 0.040f * (1.0f - v);
    }

    {
        float ax = SPX_APEX_X, ay = SPX_APEX_Y;
        float by = 0.615f;
        float px = fx, py = fy;

        /* --- the one light: a narrow beam in from the upper left ---------- */
        {
            float d = seg_dist(px, py, -0.05f, -0.05f, ax, ay);
            float core = expf(-(d * d) / (0.0000060f));
            float halo = expf(-d / 0.055f);

            *cr += 0.80f * core + 0.22f * halo;
            *cg += 0.92f * core + 0.32f * halo;
            *cb += 1.00f * core + 0.40f * halo;
        }

        /* --- the fan: 48 rays, reach and brightness from the bands -------- */
        if (py < SPX_HORIZON && px > ax) {
            float dx = px - ax, dy = py - ay;
            float ang = atan2f(dy, dx);
            float lo = -0.66f, hi = 0.34f;

            if (ang >= lo && ang <= hi) {
                float u = (ang - lo) / (hi - lo);
                float f = u * (float)(LOOK_BANDS - 1);
                int   j = (int)(f + 0.5f);
                float cen, delta, half, core, dist, reach, fall, inten, level;
                float vgate;
                float sr, sg, sb;

                if (j < 0) j = 0;
                if (j > LOOK_BANDS - 1) j = LOOK_BANDS - 1;
                cen = lo + ((float)j / (float)(LOOK_BANDS - 1)) * (hi - lo);
                delta = ang - cen;
                /* A ray is a cone of light, not a hairline: at 1920 a thin one
                 * aliases into a comb. The fan therefore has a continuous body
                 * whose brightness follows the band, and the ray cores only add
                 * the ribs on top of it. */
                half = 0.95f * (hi - lo) / (float)(LOOK_BANDS - 1);
                core = expf(-(delta * delta) / (half * half) * 1.15f);
                dist = sqrtf(dx * dx + dy * dy);
                level = band_lerp(a->band, u);
                {
                    float vd = fabsf(u - 0.157f) / 0.12f;

                    vgate = vd >= 1.0f ? 0.0f :
                            (1.0f - vd) * (1.0f - vd);
                }
                reach = 0.10f + 0.92f * level;
                fall = expf(-dist / (0.30f * reach));
                inten = fall * (0.10f + 0.42f * level) * (0.92f + 0.35f * a->beat);
                /* The violet core was the frame's first peak at 200; dimming
                 * only this band moved the peak to the next blue core, then
                 * the beam. Keep the violet dim; the beam is a separate
                 * decision. No ray's path changes. */
                inten += core * fall * (0.30f + 0.95f * level) *
                         (0.92f + 0.35f * a->beat) *
                         (1.0f - 0.90f * vgate);
                prism_rgb(u, &sr, &sg, &sb);
                *cr += sr * inten * 1.05f;
                *cg += sg * inten * 1.05f;
                *cb += sb * inten * 1.05f;
            }
        }

        /* --- the prism itself: a dark wedge, lit only on its beam side ---- */
        if (py >= ay && py <= by) {
            float t = (py - ay) / (by - ay);
            float half = 0.012f + 0.058f * t;

            if (fabsf(px - ax) <= half) {
                *cr = 0.020f; *cg = 0.026f; *cb = 0.042f;
                if (fabsf(px - (ax - half)) < 0.0030f) {
                    *cr += 0.10f; *cg += 0.26f; *cb += 0.34f;
                } else if (fabsf(px - (ax + half)) < 0.0022f) {
                    *cr += 0.05f; *cg += 0.10f; *cb += 0.13f;
                }
            }
        }

        /* --- one solid spectral ribbon: the fan's green band made solid
         * from the apex to the comp's peak, so the brightest thing in the
         * frame has a body under it instead of ending on a point ---------- */
        {
            const float ex = 0.633f, ey = 0.415f;
            const float rlo = -0.66f, rhi = 0.34f;

            if (px >= ax && px <= ex) {
                float rt = (px - ax) / (ex - ax);
                float ry = ay + (ey - ay) * rt;
                const float rhalf = 0.020f;

                if (fabsf(py - ry) <= rhalf) {
                    float ru = (atan2f(ey - ay, ex - ax) - rlo) /
                               (rhi - rlo);
                    float sr, sg, sb;
                    float across = fabsf(py - ry) / rhalf;
                    float face = 0.40f * (1.0f - 0.30f * across * across);
                    float cap = px > ex - 0.012f ? 0.10f : 0.0f;

                    prism_rgb(ru, &sr, &sg, &sb);
                    *cr = sr * (face + cap);
                    *cg = sg * (face + cap);
                    *cb = sb * (face + cap);
                }
            }
        }
    }
}

uint32_t *look_spectrum_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    buf = buf_get(w, h);
    if (!buf)
        return NULL;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float cr, cg, cb;

            if (fy < SPX_HORIZON) {
                spectrum_at(fx, fy, a, &cr, &cg, &cb);
            } else {
                /* the sea: a mirror of the fan, rippled and dimmed, so the
                 * night has two directions to look in */
                float v = (fy - SPX_HORIZON) / (1.0f - SPX_HORIZON);
                float wob = 0.0018f * sinf(((float)y) * 0.055f + a->t * 0.9f) +
                            0.0009f * sinf(((float)y) * 0.17f - a->t * 1.6f);
                float ry = SPX_HORIZON - (fy - SPX_HORIZON);
                float tr, tg, tb;

                spectrum_at(fx + wob, ry, a, &tr, &tg, &tb);
                tr = tr * 0.48f; tg = tg * 0.44f; tb = tb * 0.40f;

                /* two slow swells catch the light */
                {
                    float sw = 0.5f + 0.5f * sinf(fy * 190.0f + fx * 40.0f +
                                                  a->t * 1.1f);

                    sw *= (1.0f - v) * 0.030f;
                    tr += sw * 0.25f;
                    tg += sw * 0.55f;
                    tb += sw * 0.60f;
                }

                cr = 0.022f + (1.0f - v) * 0.022f + tr;
                cg = 0.028f + (1.0f - v) * 0.030f + tg;
                cb = 0.050f + (1.0f - v) * 0.050f + tb;

                /* the line itself: a thin haze where water meets air */
                {
                    float line = expf(-fabsf(fy - SPX_HORIZON) * 240.0f);

                    cr += 0.05f * line;
                    cg += 0.11f * line;
                    cb += 0.15f * line;
                }
            }

            cr = rolloff(cr);
            cg = rolloff(cg);
            cb = rolloff(cb);

            {
                float vig = 1.0f - 0.52f * ((fx - 0.5f) * (fx - 0.5f) * 2.2f +
                                            (fy - 0.5f) * (fy - 0.5f) * 1.6f);
                float n = (float)((((size_t)y * (size_t)w + (size_t)x) *
                                   2654435761u) & 255u) / 255.0f;

                if (vig < 0.42f) vig = 0.42f;
                cr *= vig; cg *= vig; cb *= vig;
                n = (n - 0.5f) * 0.005f;
                cr += n; cg += n; cb += n;
            }

            if (cr < 0) cr = 0;
            if (cr > 1) cr = 1;
            if (cg < 0) cg = 0;
            if (cg > 1) cg = 1;
            if (cb < 0) cb = 0;
            if (cb > 1) cb = 1;
            buf[(size_t)y * w + x] = RGB((int)(cr * 255.0f),
                                         (int)(cg * 255.0f),
                                         (int)(cb * 255.0f));
        }
    }
    return buf;
}

/* RADIAL - the lamp room of a lighthouse. The Fresnel lamp is the only light:
 * it throws a fan of spokes through the glazing bars, each spoke as long as its
 * band is loud, and the room answers with fog, a rail and a wet floor.
 * Techniques: an interior (drum wall, ceiling, floor), volumetric fog, one
 * motivated light, the subject (the spokes), a reflection, and a grade. */



/* ---- a shared scene shell ------------------------------------------------
 *
 * Every look after these shares one shell: the scene function fills a colour
 * for a normalised pixel, and the shell applies the same grade, vignette and
 * grain, so eighteen worlds cannot drift into eighteen different finishes.
 * PULSE, SPECTRUM and RADIAL keep their own loops because they were written
 * before this shell existed; new scenes use it.
 */

static inline float clamp01(float v)
{
    return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
}

static inline float sstep(float a, float b, float x)
{
    float t = (x - a) / (b - a);

    t = clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

static inline float hashf(int i)
{
    unsigned h = (unsigned)i * 2654435761u;

    h ^= h >> 13;
    return (float)(h & 0xffffu) / 65535.0f;
}

/* Value noise, two octaves. Every surface in the set - plaster, stone, grass,
 * silk, water - needs a little structure or it reads as flat vector art. */
static inline float vnoise(float x, float y)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float xf = x - (float)xi, yf = y - (float)yi;
    float u = xf * xf * (3.0f - 2.0f * xf);
    float v = yf * yf * (3.0f - 2.0f * yf);
    float a = hashf(xi * 5711 + yi * 9001);
    float b = hashf((xi + 1) * 5711 + yi * 9001);
    float c = hashf(xi * 5711 + (yi + 1) * 9001);
    float d = hashf((xi + 1) * 5711 + (yi + 1) * 9001);

    return (a * (1.0f - u) + b * u) * (1.0f - v) +
           (c * (1.0f - u) + d * u) * v;
}

static inline float fbm2(float x, float y)
{
    return 0.64f * vnoise(x, y) +
           0.28f * vnoise(x * 2.07f + 11.3f, y * 2.07f + 7.1f) +
           0.08f;
}

typedef void (*SceneFn)(float fx, float fy, const LookAudio *a,
                        float *r, float *g, float *b);


/* One mote per cell of an nx by ny grid, looked up instead of searched. The
 * old loops tested every mote against every pixel - forty square roots a pixel
 * for a field of dust - and cost more than the whole scene around them. */
static inline float mote(float fx, float fy, int nx, int ny, float t,
                         float speed, int seed, float rad)
{
    float gx = fx * (float)nx, gy = fy * (float)ny;
    int ix = (int)gx, iy = (int)gy;
    float px, py, dx, dy;

    if (ix < 0) ix = 0;
    if (iy < 0) iy = 0;
    if (ix >= nx) ix = nx - 1;
    if (iy >= ny) iy = ny - 1;
    {
        float vary = 0.45f + 0.55f * hashf(ix * 13 + iy * 29 + seed * 3);
        float r2 = rad * vary;

        px = ((float)ix + 0.10f + 0.80f * hashf(ix * 71 + iy * 131 + seed)) / (float)nx;
        py = ((float)iy + 0.10f + 0.80f * fmodf(hashf(ix * 37 + iy * 91 + seed * 7) +
                                                t * speed, 1.0f)) / (float)ny;
        dx = (fx - px) * 1.7f;
        dy = fy - py;
        if (dx * dx + dy * dy > r2 * r2)
            return 0.0f;
        return vary * (1.0f - sqrtf(dx * dx + dy * dy) / r2);
    }
}

static int      s_frame_w, s_frame_h;
static unsigned s_frame_serial;

static uint32_t *scene_render(SceneFn fn, int w, int h, const LookAudio *a,
                              float vig_k, float gain)
{
    int x, y;
    uint32_t *buf = buf_get(w, h);

    if (!buf)
        return NULL;
    /* every fast_cos user depends on this table; build it here so a look can
     * be rendered first in a fresh process */
    lut_build();
    /* And the same for the noise sheet. `ntex()` is a bilinear read of s_nz, and
     * s_nz is built by kit_build(); until 2026-12-02 only five hand-written
     * renderers called it, so every SCENE_LOOK that asked for texture - brick,
     * plaster, silk, board laminate, the lot - read a sheet of zeros and drew
     * flat. Found when a new look's routed traces vanished: its run gate multiplies
     * by ntex, and ntex was 0 everywhere. */
    kit_build();
    s_frame_w = w;
    s_frame_h = h;
    s_frame_serial++;
    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float r = 0, g = 0, b = 0;
            float vig, n;

            fn(fx, fy, a, &r, &g, &b);
            r = rolloff(r * gain); g = rolloff(g * gain); b = rolloff(b * gain);
            vig = 1.0f - vig_k * ((fx - 0.5f) * (fx - 0.5f) * 2.1f +
                                  (fy - 0.46f) * (fy - 0.46f) * 1.9f);
            if (vig < 0.32f) vig = 0.32f;
            n = (float)((((size_t)y * (size_t)w + (size_t)x) * 2654435761u) &
                        255u) / 255.0f;
            n = (n - 0.5f) * 0.006f;
            r = clamp01(r * vig + n);
            g = clamp01(g * vig + n);
            b = clamp01(b * vig + n);
            buf[(size_t)y * w + x] = RGB((int)(r * 255.0f), (int)(g * 255.0f),
                                         (int)(b * 255.0f));
        }
    }
    return buf;
}

/* ======================= the scene kit, second pass ========================
 *
 * The owner's bar after v2.01 was PULSE: "make them all beautiful like that".
 * PULSE is beautiful for a reason that is not decoration - it is a place. It
 * has depth (ribs bunching to a vanishing point), a motivated light (the heart
 * on the axis), a surface that answers the light (the water mirror) and air
 * between the camera and the subject (haze, embers). The six looks below were
 * patterns pretending to be places; these versions build the place first and
 * put the audio into it second.
 *
 * Everything here follows the cost rules PULSE was rewritten to: no expf, no
 * fbm and no atan in a pixel loop. Falloffs are polynomial, noise is one
 * bilinear read from a 64x64 sheet rebuilt per process, and anything that
 * depends on x or y alone is a per-frame table.
 */

static float s_nz[64 * 64];
static int   s_nz_ready;

static void kit_build(void)
{
    int i;

    if (s_nz_ready)
        return;
    for (i = 0; i < 64 * 64; i++)
        s_nz[i] = hashf(i * 733 + 19);
    s_nz_ready = 1;
}

/* One bilinear read of the 64x64 sheet, tiling. `sc` is how many cells across
 * the screen, so a wall's grain is stable while the camera does not move. */
static inline float ntex(float fx, float fy, float sc)
{
    float gx = fx * sc, gy = fy * sc;
    int   xi = (int)floorf(gx), yi = (int)floorf(gy);
    float xf = gx - (float)xi, yf = gy - (float)yi;
    float u, v;
    int   x0, x1, y0, y1;
    float a0, a1, b0, b1;

    u = xf * xf * (3.0f - 2.0f * xf);
    v = yf * yf * (3.0f - 2.0f * yf);
    x0 = xi & 63; y0 = yi & 63;
    x1 = (xi + 1) & 63; y1 = (yi + 1) & 63;
    a0 = s_nz[y0 * 64 + x0]; a1 = s_nz[y0 * 64 + x1];
    b0 = s_nz[y1 * 64 + x0]; b1 = s_nz[y1 * 64 + x1];
    return (a0 + (a1 - a0) * u) * (1.0f - v) +
           (b0 + (b1 - b0) * u) * v;
}

/* 1 at the centre, 0 at w, with a square shoulder. */
static inline float soft2(float d, float w)
{
    float t = fabsf(d) / w;

    return t >= 1.0f ? 0.0f : (1.0f - t) * (1.0f - t);
}

/* Sharper: for cores and rims. */
static inline float rim2(float d, float w)
{
    float t = fabsf(d) / w;

    return t >= 1.0f ? 0.0f : (1.0f - t) * (1.0f - t) * (1.0f - t);
}

static inline float fmod1(float v)
{
    return v - floorf(v);
}

/* The same grade and dither scene_render applies, so a look written as its own
 * renderer lands in the set with the same film. */
static void kit_frame(uint32_t *buf, int w, int h, float vig_k, float gain)
{
    int x, y;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            size_t i = (size_t)y * (size_t)w + (size_t)x;
            uint32_t p = buf[i];
            float r = (float)((p >> 16) & 255u) / 255.0f;
            float g = (float)((p >> 8) & 255u) / 255.0f;
            float b = (float)(p & 255u) / 255.0f;
            float vig = 1.0f - vig_k * ((fx - 0.5f) * (fx - 0.5f) * 2.1f +
                                        (fy - 0.46f) * (fy - 0.46f) * 1.9f);
            float n = (float)(((i * 2654435761u) & 255u)) / 255.0f;

            if (vig < 0.32f)
                vig = 0.32f;
            n = (n - 0.5f) * 0.006f;
            r = clamp01(rolloff(r * gain) * vig + n);
            g = clamp01(rolloff(g * gain) * vig + n);
            b = clamp01(rolloff(b * gain) * vig + n);
            buf[i] = RGB((int)(r * 255.0f), (int)(g * 255.0f), (int)(b * 255.0f));
        }
    }
}



/* WAVEFORM - a dark lake at night; the waveform is a glowing ridge on the far
 * shore and its mirror in still water. */
static void scene_waveform(float fx, float fy, const LookAudio *a,
                           float *r, float *g, float *b)
{
    float hor = 0.600f;
    float amp = 0.030f + 0.090f * a->level;
    float wave = 0.5f + 0.5f * (sinf(fx * 8.0f + a->t * 0.7f) * 0.62f +
                                sinf(fx * 19.0f - a->t * 1.1f) * 0.38f);
    float ry = hor - amp * (0.25f + 0.75f * wave);

    if (fy < hor) {
        float v = fy / hor;
        float hz = expf(-(1.0f - v) * (1.0f - v) * 12.0f);

        *r = 0.050f + 0.026f * v + 0.030f * hz;
        *g = 0.062f + 0.060f * v + 0.070f * hz;
        *b = 0.112f + 0.110f * v + 0.110f * hz;

        /* stars: sparse, fixed, above the ridge line */
        if (fy < hor - 0.12f) {
            int i = (int)(fx * 210.0f), j = (int)(fy * 120.0f);

            if (hashf(i * 131 + j * 977) > 0.9965f) {
                float s = 0.30f + 0.55f * hashf(i + j * 7);

                *r += s * 0.6f; *g += s * 0.8f; *b += s;
            }
        }

        /* the ridge: a bright line whose height is the wave */
        {
            float d = fabsf(fy - ry);
            float core = expf(-d / 0.0045f);
            float glow = expf(-d / 0.030f);
            float k = 0.10f + 0.95f * a->level;

            *r += (0.52f * core + 0.10f * glow) * k;
            *g += (0.96f * core + 0.22f * glow) * k;
            *b += (1.00f * core + 0.30f * glow) * k;
        }
    } else {
        float v = (fy - hor) / (1.0f - hor);
        float wob = 0.0030f * sinf(fy * 40.0f + a->t * 1.4f);
        float my = hor - (fy - hor);
        float wave2 = 0.5f + 0.5f * (sinf((fx + wob) * 8.0f + a->t * 0.7f) * 0.62f +
                                     sinf((fx + wob) * 19.0f - a->t * 1.1f) * 0.38f);
        float ry2 = hor - amp * (0.25f + 0.75f * wave2);
        float d = fabsf(my - ry2);
        float refl = expf(-d / 0.012f) * (1.0f - v);
        float k = 0.10f + 0.80f * a->level;

        *r = 0.034f + 0.020f * (1.0f - v);
        *g = 0.044f + 0.030f * (1.0f - v);
        *b = 0.076f + 0.050f * (1.0f - v);
        *r += 0.32f * refl * k;
        *g += 0.62f * refl * k;
        *b += 0.70f * refl * k;

        /* swells */
        {
            float sw = 0.5f + 0.5f * sinf(fy * 150.0f + fx * 30.0f + a->t);

            sw *= (1.0f - v) * 0.018f;
            *r += sw * 0.3f; *g += sw * 0.6f; *b += sw * 0.7f;
        }
    }
}

/* MIRROR - a flooded colonnade, seen down its nave.
 *
 * Two rows of marble columns recede to a vanishing point on the centre line,
 * the air between them is the only light, and the pool below returns the whole
 * hall. The first attempt drew equal-width piers and one flat band and read as
 * pipes; the second drew round arches but with no perspective and a washed
 * sky-blue veil. What makes a colonnade unmistakable is scale: every column
 * nearer than the last, each one cropped by the frame at the edge. So the
 * columns are placed by depth (z), projected, and drawn far to near. */
static void mirror_hall(float fx, float fy, const LookAudio *a,
                        float *r, float *g, float *b)
{
    static struct { float half, bot, top, capw, cxl, cxr; } s_col[7];
    static int s_cols = 0;
    float mist = fbm2(fx * 2.2f + a->t * 0.02f, fy * 3.2f - a->t * 0.01f);
    int i, side;

    /* the hall: cold and almost black, with mist that catches the light */
    *r = 0.012f + 0.020f * mist;
    *g = 0.016f + 0.026f * mist;
    *b = 0.028f + 0.042f * mist;

    /* one lamp high and left of centre lights the air, not a surface */
    {
        float d = sqrtf((fx - 0.40f) * (fx - 0.40f) * 2.4f +
                        (fy - 0.220f) * (fy - 0.220f) * 2.0f);
        float k = 0.45f + 0.55f * a->beat;

        *r += 0.15f * expf(-d / 0.42f) * k;
        *g += 0.21f * expf(-d / 0.44f) * k;
        *b += 0.29f * expf(-d / 0.46f) * k;
    }

    /* seven columns a side, far first so a near one covers a far one.
     * Everything about a column except the pixel's own x is fixed, so the
     * divisions that used to run 14 times a pixel are computed once. */
    if (!s_cols) {
        for (i = 0; i < 7; i++) {
            float z = 0.50f + (float)i * 0.62f;

            s_col[i].half = 0.050f / z;
            s_col[i].bot  = 0.600f;
            s_col[i].top  = 0.600f - 0.62f / z;
            s_col[i].capw = 0.035f / z;
            s_col[i].cxl  = 0.5f - 0.40f / z;
            s_col[i].cxr  = 0.5f + 0.40f / z;
        }
        s_cols = 1;
    }
    for (i = 6; i >= 0; i--) {
        for (side = -1; side <= 1; side += 2) {
            const float cxp  = (side < 0) ? s_col[i].cxl : s_col[i].cxr;
            const float half = s_col[i].half;
            const float bot  = s_col[i].bot;
            const float top  = s_col[i].top;
            float dxs  = (fx - cxp) / half;
            float shade, cap, wet, arris;

            cap = sstep(s_col[i].capw, 0.0f, fabsf(fy - top));
            /* the capital flares wider than the shaft */
            if (fabsf(dxs) > 1.0f + 0.45f * cap || fy < top || fy > bot)
                continue;
            shade = sqrtf(fmaxf(0.0f, 1.0f - dxs * dxs));   /* cylinder */
            /* flutes: without them a column is a pipe */
            shade *= 0.86f + 0.14f * fast_cos(dxs * 15.0f);
            /* the lamp is on the left, so a column's left flank is lit */
            shade *= 0.30f + 0.70f * (0.5f - 0.5f * dxs);
            wet   = expf(-(bot - fy) / 0.030f);
            arris = expf(-fabsf(dxs - 0.62f) / 0.16f);

            *r = 0.17f * shade + 0.11f * cap + 0.020f;
            *g = 0.21f * shade + 0.13f * cap + 0.026f;
            *b = 0.27f * shade + 0.16f * cap + 0.040f;
            *r += 0.16f * arris; *g += 0.20f * arris; *b += 0.26f * arris;
            *r += 0.09f * wet;   *g += 0.11f * wet;   *b += 0.14f * wet;
            /* the waterline darkens the foot of every column */
            *r *= 1.0f - 0.35f * wet;
            *g *= 1.0f - 0.35f * wet;
            *b *= 1.0f - 0.30f * wet;
        }
    }

    /* the arches: a colonnade seen down its nave throws each arcade as a ring
     * about the vanishing point, so the archivolts are drawn as rings at the
     * same depths the columns stand at, over the top of them. Without this the
     * columns hang in the air like organ pipes. */
    for (i = 0; i < 7; i++) {
        float z   = 0.50f + (float)i * 0.62f;
        float rad = 0.40f / z * 1.12f;          /* arch radius, projected */
        float dxv = (fx - 0.5f) * 1.55f;
        float dyv = fy - 0.300f;
        float d   = sqrtf(dxv * dxv + dyv * dyv);
        float arc = expf(-fabsf(d - rad) / (0.030f / z));
        float soffit = expf(-fabsf(d - rad - 0.022f / z) / (0.020f / z));
        float k;

        if (dyv > 0.02f)                       /* only the arch, not the pool */
            continue;
        k = 0.35f + 0.65f * a->level;
        *r += 0.30f * arc * k;
        *g += 0.35f * arc * k;
        *b += 0.44f * arc * k;
        /* the soffit under an arch is the darkest stone in the hall */
        *r -= 0.18f * soffit;
        *g -= 0.16f * soffit;
        *b -= 0.12f * soffit;
    }
}

static void scene_mirror(float fx, float fy, const LookAudio *a,
                         float *r, float *g, float *b)
{
    const float line = 0.600f;

    if (fy > line) {
        /* the pool: the same hall, mirrored and broken into long ripples.
         * Damped to a third so the water reads as water, not a second hall. */
        float d = (fy - line) / (1.0f - line);
        float wob = 0.004f * sinf(fy * 34.0f - a->t * 1.4f) * (1.0f - d * 0.6f);
        float rip = 0.5f + 0.5f * sinf(fy * 150.0f + fx * 9.0f - a->t * 2.4f);
        float rr, gg, bb, kk = (1.0f - d * 0.50f) * 0.40f;
        float k3 = (0.35f + 0.65f * a->level) * (1.0f - d);

        mirror_hall(fx + wob, line - (fy - line), a, &rr, &gg, &bb);
        *r = rr * kk + 0.006f + 0.012f * rip * k3;
        *g = gg * kk + 0.008f + 0.015f * rip * k3;
        *b = bb * kk + 0.014f + 0.020f * rip * k3;
        *r *= 1.0f - 0.50f * d * d;
        *g *= 1.0f - 0.50f * d * d;
        *b *= 1.0f - 0.45f * d * d;
        {
            /* one expf, three channels: the same call three times was the
             * difference between mirror and its budget */
            float e = expf(-fabsf(fy - line) / 0.005f);

            *r += 0.12f * e;
            *g += 0.13f * e;
            *b += 0.16f * e;
        }
    } else {
        mirror_hall(fx, fy, a, r, g, b);
    }
}

/* BLOCKS - a shell of cubes turning around the viewer over a black mirror.
 *
 * The first attempt put one cell of an edge lattice on screen and the rotation
 * term went through zero at the centre, so the cells smeared into horizontal
 * bars (after-BLOCKS-960.png). The camera now stays outside the lattice
 * (Z = 1.1 + dx*sin), so every cell projects as a square, each cell holds one
 * solid cube with a lit top face, two flanks and a rim light, and the pool
 * below returns the shell. */
static void scene_blocks(float fx, float fy, const LookAudio *a,
                         float *r, float *g, float *b)
{
    const float line = 0.690f;
    int   refl = fy > line;
    float y = refl ? line - (fy - line) : fy;
    float x = fx + (refl ? 0.008f * sinf(fy * 70.0f - a->t * 2.0f) : 0.0f);
    float dx = (x - 0.5f) * 1.778f;
    float dy = y - 0.480f;
    float Z = 1.10f + 0.18f * fast_cos(a->t * 0.19f);  /* the shell breathes */
    float u = (dx / Z) * 8.5f;
    float v = (dy / Z + a->t * 0.020f) * 8.5f;
    float cu, cv, fu, fv, id, sz, px, py, k2;
    float cr = 0, cg = 0, cb = 0, hue, pulse;

    /* rows are laid like brick: odd rows step half a cell, so the shell
     * reads as a built lattice instead of wallpaper */
    cv = floorf(v);
    u += 0.5f * (float)((int)cv & 1);
    cu = floorf(u);
    fu = u - cu;
    fv = v - cv;
    id = hashf((int)cu * 131 + (int)cv * 977);
    sz = 0.34f + 0.20f * id;               /* cube size in cell units */
    px = (fu - 0.5f) / (0.5f * sz);        /* -1..1 inside the cube */
    py = (fv - 0.5f) / (0.5f * sz) + (id - 0.5f) * 0.30f;
    pulse = 0.40f + 0.85f * a->band[0];
    hue = clamp01(fx);
    /* an isometric cube per cell: a hexagon split into a lit top rhombus and
     * two flanks, which is what makes a field of cells read as solid blocks
     * rather than as painted tiles. The hexagon's ridges are the lines
     * b = -0.5*|a| (top/flank) and b = +-1 -+ 0.5*|a| (outline). */
    {
        float A = fabsf(px);
        float ridge = -0.5f * A;
        int inside = A <= 1.0f && py >= -1.0f + 0.5f * A && py <= 1.0f - 0.5f * A;

        if (inside) {
            float face, edge, k;

            if (py <= ridge) {
                /* the lit top rhombus, key from above left */
                face = 1.58f - 0.20f * (py + 1.0f);
            } else if (px < 0.0f) {
                /* left flank: the key rakes it, so it stays readable */
                face = 0.66f - 0.14f * (py - ridge);
            } else {
                /* right flank: turned away, the darkest face on the cube */
                face = 0.42f - 0.10f * (py - ridge);
            }
            if (py > 0.74f)
                face *= 0.80f;                     /* contact shadow */
            /* teal at the left of the frame, violet at the right: the block
             * row of the comp, kept as a hue ramp across the shell */
            cr = 0.12f + 0.38f * hue;
            cg = 0.55f - 0.24f * hue;
            cb = 0.72f + 0.12f * hue;
            k = face * (0.55f + 0.80f / (0.55f + Z * 0.50f));
            k *= 0.80f + 0.30f * fast_cos(a->t * 1.1f + id * TAU) * pulse;
            *r = cr * k;
            *g = cg * k;
            *b = cb * k;
            /* rim light: without it the nearest cubes merge into one mass */
            edge = expf(-(1.0f - fmaxf(A, fabsf(py))) / 0.075f);
            *r += 0.28f * edge * pulse;
            *g += 0.50f * edge * pulse;
            *b += 0.66f * edge * pulse;
        } else {
            /* the gap carries the floor grid, so the shell sits on something */
            float gl = expf(-fminf(fu, 1.0f - fu) / 0.020f) +
                       expf(-fminf(fv, 1.0f - fv) / 0.020f);
            float fade = sstep(0.10f, 0.80f, fy) * 0.050f;

            *r += fade * gl;
            *g += fade * 1.20f * gl;
            *b += fade * 1.60f * gl;
        }
    }

    if (refl) {
        float d = (fy - line) / (1.0f - line);
        float rip = 0.5f + 0.5f * sinf(fy * 140.0f + fx * 7.0f - a->t * 2.4f);
        float kk = (1.0f - d * 0.55f) * 0.34f;

        k2 = 1.0f - d;
        *r = *r * kk + 0.004f + 0.008f * rip * k2;
        *g = *g * kk + 0.005f + 0.011f * rip * k2;
        *b = *b * kk + 0.010f + 0.016f * rip * k2;
        *r *= 1.0f - 0.55f * d * d;
        *g *= 1.0f - 0.55f * d * d;
        *b *= 1.0f - 0.50f * d * d;
    }
}

/* ORBIT - a ringed world in deep space: a lit globe with cloud bands and a
 * terminator, rings that pass behind and in front of it, the globe's shadow
 * laid across them, and a wide nebula behind. */
/* Defined with the other upgraded scenes below; scene_orbit draws the grid
 * itself because it is the same planet, not a new one. */
static void orbit_grid(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b);

static void scene_orbit(float fx, float fy, const LookAudio *a,
                        float *r, float *g, float *b)
{
    float cx = 0.505f, cy = 0.415f, rad = 0.158f;
    float dx = (fx - cx) * 1.78f, dy = fy - cy;
    float d = sqrtf(dx * dx + dy * dy);
    float tilt = 0.235f;
    float lx = -0.74f, ly = -0.38f, lz = 0.48f;    /* one sun, raking, upper left */
    float ring_in = 1.30f, ring_out = 2.02f;
    int i;

    /* deep space: a dark field, a nebula, two layers of stars */
    {
        float neb = fbm2(fx * 2.1f, fy * 3.0f);
        float band = sstep(0.05f, 0.55f, fy) * sstep(0.95f, 0.55f, fy);
        float glow = expf(-((fx - 0.30f) * (fx - 0.30f) / 0.32f +
                            (fy - 0.30f) * (fy - 0.30f) / 0.22f));

        *r = 0.008f + 0.020f * neb * band + 0.035f * glow;
        *g = 0.010f + 0.022f * neb * band + 0.026f * glow;
        *b = 0.024f + 0.045f * neb + 0.070f * glow;
        /* the dust lane of the galaxy, a soft diagonal through the field */
        {
            float lane = expf(-fabsf((fx * 0.55f + fy * 0.85f) - 0.72f) / 0.12f);

            *r += 0.030f * lane * (0.4f + 0.6f * neb);
            *g += 0.026f * lane * (0.4f + 0.6f * neb);
            *b += 0.050f * lane * (0.4f + 0.6f * neb);
        }
    }
    {
        int ix = (int)(fx * 260.0f), iy = (int)(fy * 150.0f);
        float h = hashf(ix * 97 + iy * 733);

        if (h > 0.9955f) {
            float s = 0.25f + 0.75f * hashf(ix * 13 + iy * 29);

            *r += 0.45f * s; *g += 0.58f * s; *b += 0.85f * s;
            /* the brightest few carry a cross, the way a lens renders them */
            if (s > 0.90f) {
                float ox = fx * 260.0f - (float)ix - 0.5f;
                float oy = fy * 150.0f - (float)iy - 0.5f;

                *r += 0.30f * expf(-fabsf(ox) / 0.10f) * expf(-fabsf(oy) / 0.9f);
                *g += 0.34f * expf(-fabsf(ox) / 0.10f) * expf(-fabsf(oy) / 0.9f);
            }
        }
    }

    /* the rings, in two passes: behind the globe, then in front of it */
    {
        float rx = sqrtf(dx * dx + (dy / tilt) * (dy / tilt)) / rad;
        float t = (rx - ring_in) / (ring_out - ring_in);

        /* the far half of the ring, under the globe and dimmer for it */
        if (t > 0.0f && t < 1.0f && dy < 0.0f) {
            float dens = 0.70f + 0.30f * fast_cos(t * 7.0f + 0.6f);
            float gap1 = 1.0f - expf(-((t - 0.44f) * (t - 0.44f)) / 0.00030f);
            float gap2 = 1.0f - expf(-((t - 0.72f) * (t - 0.72f)) / 0.00016f);
            float edge = sstep(0.0f, 0.10f, t) * sstep(1.0f, 0.90f, t);
            float k = (0.55f + 0.45f * dens) * gap1 * gap2 * edge;

            k *= 0.80f + 0.30f * hashf((int)(rx * 60.0f));
            k *= 0.55f;                       /* lit from behind the globe */
            *r += 0.46f * k;
            *g += 0.41f * k;
            *b += 0.31f * k;
        }
    }

    /* the globe: bands, turbulence, a terminator and an atmosphere */
    if (d < rad) {
        float nx = dx / rad, ny = dy / rad;
        float nz = sqrtf(fmaxf(0.001f, 1.0f - nx * nx - ny * ny));
        float lam = clamp01(nx * lx + ny * ly + nz * lz);
        float cloud = 0.5f + 0.5f * sinf(ny * 15.0f + 0.6f * fbm2(fx * 9.0f, fy * 7.0f) * 3.0f);
        float polar = sstep(0.72f, 0.95f, fabsf(ny));
        float band = 0.45f + 0.55f * cloud;

        {
            /* a gas giant: warm cloud tops, cool belts between them, and the
             * light falling off across the terminator */
            float warm = 0.5f + 0.5f * sinf(ny * 9.0f + a->t * 0.05f);
            float belt = 0.5f + 0.5f * fast_cos(ny * 26.0f + 0.4f);

            *r = (0.26f + 0.30f * warm) * (0.55f + 0.45f * band) * lam + 0.008f;
            *g = (0.20f + 0.24f * warm) * (0.55f + 0.45f * band) * lam + 0.010f;
            *b = (0.13f + 0.14f * warm) * (0.55f + 0.45f * band) * lam + 0.018f;
            *r *= 1.0f - 0.22f * belt;
            *g *= 1.0f - 0.24f * belt;
            *b *= 1.0f - 0.20f * belt;
        }
        *r = *r * (1.0f - polar) + polar * 0.30f * lam;
        *g = *g * (1.0f - polar) + polar * 0.32f * lam;
        *b = *b * (1.0f - polar) + polar * 0.38f * lam;
        /* the terminator is a soft falloff, never a hard line, and the night
         * side keeps a trace of the rings' light */
        *r += 0.020f * (1.0f - lam);
        *g += 0.026f * (1.0f - lam);
        *b += 0.045f * (1.0f - lam);
        /* atmosphere: a thin bright rim on the lit limb only */
        {
            float fres = powf(1.0f - nz, 6.0f);
            float lit = clamp01(0.15f + lam);

            *r += 0.36f * fres * lit;
            *g += 0.44f * fres * lit;
            *b += 0.68f * fres * lit;
        }
        /* the rings' shadow across the northern face */
        {
            float sx = dx, sy = dy + rad * 0.34f;
            float rx = sqrtf(sx * sx + (sy / tilt) * (sy / tilt)) / rad;
            float band = expf(-((rx - 1.55f) * (rx - 1.55f)) / 0.12f) *
                         sstep(0.0f, 1.0f, ny + 0.15f);

            *r *= 1.0f - 0.30f * band;
            *g *= 1.0f - 0.30f * band;
            *b *= 1.0f - 0.32f * band;
        }
    } else {
        /* the halo of air just past the limb, and the front rings' shadow */
        float glow = expf(-(d - rad) / 0.022f) * (0.5f + 0.5f * (-dx / (d + 1e-4f)));

        *r += 0.10f * glow; *g += 0.14f * glow; *b += 0.24f * glow;
    }

    /* the front rings, drawn over the globe where they pass in front */
    {
        float rx = sqrtf(dx * dx + (dy / tilt) * (dy / tilt)) / rad;
        float t = (rx - ring_in) / (ring_out - ring_in);

        if (t > 0.0f && t < 1.0f && dy > 0.0f) {
            float dens = 0.70f + 0.30f * fast_cos(t * 7.0f + 0.6f);
            float gap1 = 1.0f - expf(-((t - 0.44f) * (t - 0.44f)) / 0.00030f);
            float gap2 = 1.0f - expf(-((t - 0.72f) * (t - 0.72f)) / 0.00016f);
            float edge = sstep(0.0f, 0.10f, t) * sstep(1.0f, 0.90f, t);
            float k = (0.55f + 0.45f * dens) * gap1 * gap2 * edge;

            k *= 0.80f + 0.30f * hashf((int)(rx * 60.0f));
            k *= 0.75f + 0.35f * a->level;
            *r += 0.48f * k;
            *g += 0.43f * k;
            *b += 0.32f * k;
        }
    }

    /* two moons, each with its own phase */
    for (i = 0; i < 2; i++) {
        float ang = a->t * (0.10f + 0.04f * (float)i) + (float)i * 2.6f;
        float mr = rad * (1.70f + 0.75f * (float)i);
        float mx = cx + fast_cos(ang) * mr / 1.78f;
        float my = cy + fast_cos(ang + 1.5708f) * mr * (tilt + 0.20f);
        float mrad = 0.030f - 0.010f * (float)i;
        float dd = sqrtf((fx - mx) * (fx - mx) * 3.1f + (fy - my) * (fy - my));

        if (dd < mrad) {
            float nz = sqrtf(fmaxf(0.0f, 1.0f - (dd / mrad) * (dd / mrad)));
            float nx2 = (fx - mx) * 1.76f / mrad;
            float lam = clamp01(-nx2 * 0.6f + nz * 0.8f);

            *r = 0.055f * lam + 0.20f * lam * nz;
            *g = 0.055f * lam + 0.19f * lam * nz;
            *b = 0.060f * lam + 0.16f * lam * nz;
        } else if (dd < mrad * 1.6f) {
            float glow = expf(-(dd - mrad) / 0.008f) * (0.5f + 0.5f * a->level);

            *r += 0.10f * glow; *g += 0.10f * glow; *b += 0.12f * glow;
        }
    }

    /* the ground the planet hangs over, in the brief and not in the look */
    orbit_grid(fx, fy, a, r, g, b);
}

/* LIQUID - a splash crown in a shallow glass tank: sheet, droplets, ripples and
 * caustics on the floor. */

/* FLAG - a silk sheet on a dark wall in one spotlight: folds that catch the
 * light, the weave showing in the highlight, and the shadow it throws behind. */

/* WINDMILL - a field at dusk: a stone mill turning against the last of the
 * sun, grass in the foreground, and a fence going out into the dark. */
static void scene_windmill(float fx, float fy, const LookAudio *a,
                           float *r, float *g, float *b)
{
    float t = a->t;
    float base = 0.720f;
    float sunx = 0.800f, suny = 0.700f;
    float cx = 0.320f, top = 0.190f, bot = base + 0.020f;
    int i;

    /* sky: a long gradient, high cloud, and the sun's own light on it */
    {
        float v = clamp01(fy / base);
        float cloud = fbm2(fx * 3.2f + t * 0.008f, fy * 6.5f);
        float band = sstep(0.08f, 0.50f, v) * sstep(0.95f, 0.60f, v);
        float d = (fx - sunx) * (fx - sunx) * 2.4f + (fy - suny) * (fy - suny);
        float glow = expf(-d / 0.010f) + 0.30f * expf(-d / 0.090f);

        *r = 0.048f + 0.40f * v * v + 0.16f * band * cloud;
        *g = 0.055f + 0.25f * v * v + 0.11f * band * cloud;
        *b = 0.120f + 0.15f * v * v + 0.09f * band * cloud;
        *r += 0.95f * glow; *g += 0.52f * glow; *b += 0.17f * glow;
        if (v < 0.55f && hashf((int)(fx * 190.0f) * 131 + (int)(fy * 150.0f) * 977) > 0.9968f) {
            float s = 0.30f + 0.45f * hashf((int)(fx * 190.0f) + 3);

            *r += 0.55f * s; *g += 0.62f * s; *b += 0.75f * s;
        }
        /* three birds going home */
        for (i = 0; i < 3; i++) {
            float bx = 0.560f + 0.070f * (float)i + 0.010f * sinf(t * 0.4f + (float)i);
            float by = 0.300f - 0.045f * (float)i + 0.008f * sinf(t * 0.6f + (float)i * 2.1f);
            float d2 = fabsf(fy - by) - fabsf(fx - bx) * 0.30f;

            if (fabsf(fx - bx) < 0.022f && d2 > -0.004f && d2 < 0.002f) {
                *r += 0.30f; *g += 0.26f; *b += 0.24f;
            }
        }
    }

    /* two ridges of hill, each darker and softer than the one behind */
    {
        float h1 = base - 0.060f + 0.020f * sinf(fx * 2.6f + 1.2f) +
                   0.010f * sinf(fx * 7.1f + 0.4f);
        float h2 = base - 0.014f + 0.014f * sinf(fx * 3.9f + 2.6f);

        if (fy > h1) {
            float k = sstep(0.0f, 0.05f, fy - h1);
            float grain = fbm2(fx * 40.0f, fy * 40.0f);

            *r = 0.060f - 0.028f * k + 0.012f * grain;
            *g = 0.050f - 0.024f * k + 0.012f * grain;
            *b = 0.076f - 0.030f * k + 0.014f * grain;
        }
        if (fy > h2) {
            float grain = fbm2(fx * 55.0f, fy * 55.0f);

            *r = 0.022f + 0.010f * grain;
            *g = 0.022f + 0.010f * grain;
            *b = 0.028f + 0.012f * grain;
            *r += 0.045f * expf(-((fx - sunx) * (fx - sunx) * 3.0f) / 0.05f);
            *g += 0.030f * expf(-((fx - sunx) * (fx - sunx) * 3.0f) / 0.05f);
        }
    }

    /* the mill: a tapering tower of stone, a boat-shaped cap, four lattice
     * sails, one window still lit */
    {
        float tt = (fy - top) / (bot - top);

        if (fy > top && fy < bot) {
            float half = 0.024f + 0.042f * tt * tt * (3.0f - 2.0f * tt) + 0.006f;
            float dx = (fx - cx) / half;

            if (fabsf(dx) < 1.0f) {
                float nz = sqrtf(clamp01(1.0f - dx * dx));
                float lam = clamp01(0.14f + 0.60f * nz + 0.34f * (-dx));
                float stone = fbm2(fx * 70.0f, fy * 110.0f);
                float course = fmodf(fy * 52.0f, 1.0f);
                float mortar = expf(-course / 0.07f) + expf(-(1.0f - course) / 0.07f);
                float b2 = 0.045f + 0.085f * lam + 0.022f * stone - 0.014f * mortar;

                *r = b2 * 1.04f;
                *g = b2 * 0.95f;
                *b = b2 * 0.88f;
                *r += 0.32f * expf(-fabsf(dx + 0.94f) / 0.06f) * (1.0f - tt);
                *g += 0.20f * expf(-fabsf(dx + 0.94f) / 0.06f) * (1.0f - tt);
                *b += 0.07f * expf(-fabsf(dx + 0.94f) / 0.06f) * (1.0f - tt);
                {
                    float wy = top + 0.150f;
                    float wd = sstep(0.013f, 0.008f, fabsf(fx - cx + 0.004f)) *
                               sstep(0.024f, 0.015f, fabsf(fy - wy));

                    *r += 1.00f * wd * (0.75f + 0.35f * a->level);
                    *g += 0.76f * wd * (0.75f + 0.35f * a->level);
                    *b += 0.32f * wd * (0.75f + 0.35f * a->level);
                }
                /* the door at the foot */
                if (fy > bot - 0.070f && fabsf(fx - cx) < 0.016f) {
                    *r *= 0.45f; *g *= 0.45f; *b *= 0.48f;
                }
            }
        }

        /* the cap: a shallow boat, with a finial */
        if (fy > top - 0.036f && fy < top + 0.012f) {
            float u = (fy - (top - 0.036f)) / 0.048f;
            float half = 0.040f * sqrtf(clamp01(1.0f - (u - 0.15f) * (u - 0.15f) * 1.6f)) + 0.010f;

            if (fabsf(fx - cx) < half) {
                float dx = (fx - cx) / half;
                float lamp = clamp01(0.30f + 0.60f * sqrtf(clamp01(1.0f - dx * dx)) - 0.32f * dx);

                *r = 0.024f + 0.17f * lamp;
                *g = 0.022f + 0.14f * lamp;
                *b = 0.020f + 0.10f * lamp;
            }
        }

        /* four sails turning faster as the music lifts */
        {
            float ang0 = t * (0.30f + 0.50f * a->level);
            int k;

            for (k = 0; k < 4; k++) {
                float ang = ang0 + (float)k * 1.5708f;
                float ca = fast_cos(ang), sa = fast_cos(ang + 1.5708f);
                float px = (fx - cx) * 1.78f, py = fy - top;
                float al = px * ca + py * sa;
                float ac = -px * sa + py * ca;
                float span = 0.225f;

                if (al > -0.020f && al < span + 0.008f && fabsf(ac) < 0.0040f) {
                    *r = 0.085f; *g = 0.075f; *b = 0.068f;
                }
                if (al > 0.028f && al < span && ac > 0.008f && ac < 0.084f) {
                    float au = (al - 0.028f) / (span - 0.028f);
                    float ac_u = (ac - 0.008f) / 0.076f;
                    float bar_al = fabsf(sinf(au * 3.1416f * 5.0f));
                    float bar_ac = fabsf(sinf(ac_u * 3.1416f * 2.0f));
                    float lattice = sstep(0.93f, 0.99f, bar_al) + sstep(0.90f, 0.98f, bar_ac);
                    float back = 0.30f + 0.70f * (1.0f - au);
                    float lightk = clamp01(0.18f + 0.55f * ac_u + 0.45f * back);

                    lattice = clamp01(lattice);
                    *r = (0.030f + 0.045f * lightk) * 1.10f + 0.24f * lattice * lightk;
                    *g = (0.028f + 0.040f * lightk) * 1.00f + 0.20f * lattice * lightk;
                    *b = (0.026f + 0.032f * lightk) * 0.90f + 0.14f * lattice * lightk;
                    /* the outer frame */
                    *r += 0.10f * sstep(0.94f, 1.0f, au) * lightk * 0.35f;
                }
            }
        }
    }

    /* the fence going out to the right, and the field around its feet */
    {
        int k;

        for (k = 0; k < 7; k++) {
            float px = 0.560f + 0.062f * (float)k;
            float ph = 0.050f - 0.0032f * (float)k;
            if (fabsf(fx - px) < 0.0022f && fy > base - ph && fy < base + 0.005f) {
                *r = 0.030f; *g = 0.028f; *b = 0.026f;
            }
            if (k < 6) {
                float ax = px, bx = px + 0.062f;
                float ay = base - ph * 0.75f, by = base - ph * 0.72f;
                float dy = fy - (ay + (by - ay) * ((fx - ax) / (bx - ax)));

                if (fx > ax && fx < bx && fabsf(dy) < 0.0014f) {
                    *r = 0.034f; *g = 0.032f; *b = 0.030f;
                }
            }
        }
    }
    if (fy > base) {
        float v = (fy - base) / (1.0f - base);
        float blade = fbm2(fx * 120.0f, fy * 30.0f);
        float tuft = fbm2(fx * 9.0f, fy * 10.0f);

        *r = 0.012f + 0.018f * tuft + 0.026f * blade * v;
        *g = 0.016f + 0.020f * tuft + 0.028f * blade * v;
        *b = 0.014f + 0.014f * tuft + 0.018f * blade * v;
        *r += 0.05f * expf(-((fx - 0.42f) * (fx - 0.42f) * 3.4f +
                             (fy - 0.86f) * (fy - 0.86f)) / 0.020f);
        *g += 0.035f * expf(-((fx - 0.42f) * (fx - 0.42f) * 3.4f +
                              (fy - 0.86f) * (fy - 0.86f)) / 0.020f);
    }
}

/* NEON - a neon tube sign on a wet brick wall, with a puddle under it. */
static void scene_neon(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b)
{
    /* the floor's far edge is the alley's corner: a shallow V rising to
     * (0.65, 0.62), so the wet floor recedes into the corner instead of
     * ending on one horizontal line across the frame */
    float corner = 0.650f;
    float span = (fx < corner) ? corner : (1.0f - corner);
    float base = 0.620f + 0.140f * (fabsf(fx - corner) / span);
    int   below = fy > base;
    float y = below ? base - (fy - base) : fy;
    float x = fx + (below ? (0.0030f + 0.0090f * (fy - base)) *
                            sinf((fy - base) * 80.0f + a->t * 2.0f) : 0.0f);
    float wall = 0.5f + 0.5f * fast_cos(y * 22.0f);

    /* brick: courses with staggered joints, dark wet stone. The left wall is
     * the near wall the sign hangs on; past the corner the right wall recedes
     * toward the comp's street lamp at (0.683, 0.162), so its courses fan from
     * that point and its bricks shrink into the distance. The recession is
     * two-to-one, not the fisheye a radial map of both walls produced. */
    {
        int   far = x > corner;
        float vx = 0.683f, vy = 0.162f;
        float row, col;

        if (far) {
            float t = (x - corner) + 0.350f;   /* 0.35 at the corner, 0.73 at the edge */
            row = (y - vy) / t * 8.0f;
            col = (1.0f / t) * 3.5f;
        } else {
            row = y * 20.0f;
            col = x * 11.0f;
        }

        {
            float idy = floorf(row);
            float off = fmodf(idy, 2.0f) * 0.5f;
            float colo = col + off;
            float du = fabsf(colo - floorf(colo) - 0.5f);
            float dv = fabsf(row - idy - 0.5f);
            int brick = du < 0.46f && dv < 0.42f;
            float lampd = sqrtf((x - vx) * (x - vx) * 1.2f +
                                (y - vy) * (y - vy));
            float core = expf(-lampd / 0.055f);
            float halo = expf(-lampd / 0.30f);
            float seam = far ? 1.0f - 0.55f * expf(-(x - corner) / 0.018f) : 1.0f;

            {
                /* the sign is one light in the room; the street lamp is the other */
                float ll = 0.35f + 0.65f * expf(-(fabsf(x - 0.520f) * 1.1f +
                                                 fabsf(y - 0.400f)) / 0.42f);
                ll += 1.60f * halo;

                *r = (brick ? 0.062f + 0.024f * wall : 0.022f) * ll * seam;
                *g = (brick ? 0.056f + 0.017f * wall : 0.022f) * ll * seam;
                *b = (brick ? 0.072f + 0.019f * wall : 0.030f) * ll * seam;
                *r += 0.75f * core + 0.10f * halo;
                *g += 0.68f * core + 0.07f * halo;
                *b += 0.56f * core + 0.05f * halo;
            }
        }
    }

    /* The tube: a waveform drawn in neon. It used to be a ring with a slash
     * through it - a prohibition sign, which nobody saw while the brick was a
     * flat sheet and the mark read as a logo; with the texture back it read as
     * "no entry" at a glance, so the sign is the thing the app is for. */
    {
        float cx = 0.520f, cy = 0.400f;
        float u  = (x - cx) / 0.125f;
        float gate = sstep(1.04f, 0.96f, fabsf(u));
        float wy = cy + 0.058f * fast_cos(u * 8.4f) * gate;
        /* The gate belongs on the light, not inside the distance. It used to
         * multiply d, so outside the sign's width d was zero and exp(0) = 1:
         * the tube lit the entire wall at full strength, which is why this
         * look read as pink wallpaper instead of a sign in a dark room. */
        float d  = fabsf(y - wy);
        float buzz = 0.86f + 0.14f * fast_cos(a->t * 21.0f) * a->level;
        float k = expf(-d / 0.0055f) * gate * buzz * (0.55f + 0.65f * a->level);
        float halo = expf(-d / 0.042f) * gate;

        *r += 0.95f * k + 0.13f * halo;
        *g += 0.30f * k + 0.02f * halo;
        *b += 0.78f * k + 0.08f * halo;
    }

    /* rain: short bright streaks */
    {
        int i = (int)(fx * 130.0f);
        float s = hashf(i * 37);

        if (s > 0.972f) {
            float py = fmodf(fy * 3.0f + a->t * 2.4f + s * 9.0f, 1.0f);

            if (fabsf(py - fy) < 0.02f) {
                *r += 0.10f; *g += 0.12f; *b += 0.16f;
            }
        }
    }

    /* the puddle takes the sign back, stretched and broken by the water */
    if (below) {
        float v = (fy - base) / (1.0f - base);
        float k = (1.0f - v) * 0.55f;
        float cx = 0.520f;
        float dxr = (x - cx) * 1.20f;
        float ring = expf(-fabsf(sqrtf(dxr * dxr * 1.0f +
                                       (fy - base) * (fy - base) * 0.55f) - 0.115f) / 0.016f);
        float streak = 0.5f + 0.5f * sinf(x * 90.0f + a->t * 1.6f);

        *r = *r * k + 0.008f;
        *g = *g * k + 0.010f;
        *b = *b * k + 0.018f;
        *r += 0.85f * ring * k * streak;
        *g += 0.26f * ring * k * streak;
        *b += 0.58f * ring * k * streak;
        *r += 0.06f * k;
        *g += 0.02f * k;
        *b += 0.04f * k;
    }

    /* wet air: one broad lift, so the room is lit haze, not a black wall */
    *r += 0.010f;
    *g += 0.011f;
    *b += 0.014f;
}

/* WORM - a great segmented animal drifting down a trench, lit by the lamps
 * along its back, with the cold light of the surface far above it. */

/* The comp's dancers are lit people, not silhouettes: skin, a coral top, navy
 * leggings, white shoes, dark hair. So the rig carries a material per capsule
 * and the shading is a key light, not an outline. */
enum { MAT_SKIN, MAT_TOP, MAT_LEG, MAT_HAIR, MAT_SHOE };

static void material(int m, float *r, float *g, float *b)
{
    switch (m) {
    case MAT_TOP:  *r = 0.60f; *g = 0.15f; *b = 0.14f; break;
    case MAT_LEG:  *r = 0.13f; *g = 0.17f; *b = 0.34f; break;
    case MAT_HAIR: *r = 0.09f; *g = 0.06f; *b = 0.05f; break;
    case MAT_SHOE: *r = 0.74f; *g = 0.74f; *b = 0.78f; break;
    default:       *r = 0.58f; *g = 0.40f; *b = 0.31f; break;
    }
}

/* ---- a figure rig --------------------------------------------------------
 *
 * A dancer is read from the silhouette, so the silhouette is what gets built.
 * The old rig was twelve capsules of near-equal radius - a stick figure however
 * it was lit, and lighting it harder only made its joints shine. This one is
 * built to the body's measurements: a torso of five stacked capsules that gives
 * shoulders 0.22h across, a waist 0.13h and hips 0.17h (a real taper, not a
 * tube), a head with hair and a swinging tail, arms with elbows and hands, legs
 * with knees and feet. The pelvis shifts with the music while the shoulders
 * counter-rotate, so the figure is dancing rather than posed.
 */
typedef struct {
    int   n;
    float minx, maxx, miny, maxy;
    float ax[32], ay[32], bx[32], by[32], ar[32], br[32];
    float cminx[32], cmaxx[32], cminy[32], cmaxy[32];
    unsigned char mat[32];
    float hx, hy, hr;   /* head centre and radius, for the face */
} Rig;

static void rig_add(Rig *g, float ax, float ay, float bx, float by,
                    float ar, float br, int mat)
{
    float r0 = ar > br ? ar : br;
    int i = g->n;

    if (i >= 32)
        return;
    g->ax[i] = ax; g->ay[i] = ay;
    g->bx[i] = bx; g->by[i] = by;
    g->ar[i] = ar; g->br[i] = br;
    g->mat[i] = (unsigned char)mat;
    /* per-capsule bounds: most capsules are far from any given pixel, and a
     * body is 21 of them - four compares beat a square root and a smoothstep */
    g->cminx[i] = (ax < bx ? ax : bx) - r0 - 0.004f;
    g->cmaxx[i] = (ax > bx ? ax : bx) + r0 + 0.004f;
    g->cminy[i] = (ay < by ? ay : by) - r0 - 0.004f;
    g->cmaxy[i] = (ay > by ? ay : by) + r0 + 0.004f;
    g->n = i + 1;
    if (ax - ar < g->minx) g->minx = ax - ar;
    if (ay - ar < g->miny) g->miny = ay - ar;
    if (ax + ar > g->maxx) g->maxx = ax + ar;
    if (ay + ar > g->maxy) g->maxy = ay + ar;
    if (bx - br < g->minx) g->minx = bx - br;
    if (by - br < g->miny) g->miny = by - br;
    if (bx + br > g->maxx) g->maxx = bx + br;
    if (by + br > g->maxy) g->maxy = by + br;
}

/* distance from a point to a segment with a radius that changes along it */
static inline float seg2(float px, float py, float x0, float y0, float x1,
                         float y1, float r0, float r1)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = dx * dx + dy * dy;
    float t = len > 0 ? ((px - x0) * dx + (py - y0) * dy) / len : 0;
    float rr;

    if (t < 0) t = 0;
    if (t > 1) t = 1;
    dx = px - (x0 + t * dx);
    dy = py - (y0 + t * dy);
    rr = r0 + (r1 - r0) * t;
    /* the edge is a fixed width in world units, not a fraction of the radius:
     * on a chest (r 0.08h) a 20% falloff is 8 px at 540p, which turned the rim
     * into a lit half-body; on a forearm it was a hairline. */
    return sstep(rr, rr - 0.007f, sqrtf(dx * dx + dy * dy));
}

/* pose: 0 arms high, 1 arms wide, 2 hands together, 3 one arm up.
 * Angles are measured from straight down; aL is negative for the arm on the
 * screen's left, so a limb does not cross the body - the old rig had every
 * left arm swinging across the chest, which is part of why the poses read as
 * broken mannequins rather than dancers. */
/* pose: 0 arms high, 1 disco point, 2 hands together, 3 one arm up.
 * Angles are measured from straight down; aL is negative for the arm on the
 * screen's left, so a limb does not cross the body. */
/* pose: 0 arms high, 1 disco point, 2 hands together, 3 one arm up.
 * Angles are measured from straight down; aL is negative for the arm on the
 * screen's left, so a limb does not cross the body. */
static void rig_person(Rig *g, float cx, float ground, float h, float t,
                       float lvl, float beat, float ph, int pose)
{
    float sway = 0.034f * sinf(t * 1.05f + ph) * (0.30f + 0.70f * lvl);
    float lift = 0.014f * beat * (0.5f + 0.5f * sinf(t * 3.0f + ph));
    float hip_y = ground - 0.455f * h - lift;
    float px = cx + sway;
    float lean = 0.060f * sinf(t * 0.90f + ph + 1.1f) * (0.30f + 0.70f * lvl);
    /* the shoulder line twists against the hips: a dancer turns, a mannequin
     * faces the camera */
    float twist = 0.014f * sinf(t * 1.20f + ph + 0.7f) * (0.40f + 0.60f * lvl);
    float ch_y = hip_y - 0.285f * h;
    float nx = px + lean * 0.45f;
    float ny = ch_y - 0.058f * h;
    float hx = nx + lean * 0.35f;
    float hy = ny - 0.062f * h;
    float s = sinf(t * 1.55f + ph);
    float aL, aR, faL, faR;
    float shlx = nx - 0.086f * h, shly = ch_y + 0.006f * h - twist;
    float shrx = nx + 0.086f * h, shry = ch_y + 0.006f * h + twist;
    float eLx, eLy, wLx, wLy, eRx, eRy, wRx, wRy;
    float hlp_x = px - 0.052f * h, hrp_x = px + 0.052f * h;
    float bL, bR, kL, kR;
    float kLx, kLy, fLx, fLy, kRx, kRy, fRx, fRy;
    float tail = sinf(t * 2.10f + ph) * (0.30f + 0.70f * lvl);

    if (pose == 0) {
        aL = -2.30f - 0.22f * s; aR = 2.30f + 0.22f * s;
        faL = -2.86f; faR = 2.86f;
    } else if (pose == 1) {
        aL = -2.05f - 0.18f * s; aR = 1.30f + 0.18f * s;
        faL = -2.55f; faR = 0.95f;
    } else if (pose == 3) {
        aL = -2.70f - 0.15f * s; aR = 0.60f + 0.12f * s;
        faL = -2.95f; faR = 0.18f;
    } else {
        aL = -1.08f - 0.12f * s; aR = 1.08f + 0.12f * s;
        faL = 0.42f; faR = -0.42f;
    }
    /* the step is a step: the free knee bends hard, the supporting leg
     * straightens. The old rig bent both by a third of the thigh angle, which
     * is a stance, not a dance. */
    bL = -0.14f - 0.30f * (0.5f + 0.5f * s) * (0.70f + 0.30f * lvl);
    bR = 0.14f + 0.30f * (0.5f - 0.5f * s) * (0.70f + 0.30f * lvl);
    kL = 0.08f + 0.46f * clamp01(0.5f + 0.5f * s) * (0.60f + 0.40f * lvl);
    kR = 0.08f + 0.46f * clamp01(0.5f - 0.5f * s) * (0.60f + 0.40f * lvl);

    g->n = 0;
    g->minx = 1e9f; g->maxx = -1e9f; g->miny = 1e9f; g->maxy = -1e9f;

    eLx = shlx + 0.150f * h * sinf(aL);
    eLy = shly + 0.150f * h * cosf(aL);
    wLx = eLx + 0.140f * h * sinf(faL);
    wLy = eLy + 0.140f * h * cosf(faL);
    eRx = shrx + 0.150f * h * sinf(aR);
    eRy = shry + 0.150f * h * cosf(aR);
    wRx = eRx + 0.140f * h * sinf(faR);
    wRy = eRy + 0.140f * h * cosf(faR);

    kLx = hlp_x + 0.235f * h * sinf(bL);
    kLy = hip_y + 0.235f * h * cosf(bL);
    fLx = kLx + 0.220f * h * sinf(bL + kL);
    fLy = kLy + 0.220f * h * cosf(bL + kL);
    kRx = hrp_x + 0.235f * h * sinf(bR);
    kRy = hip_y + 0.235f * h * cosf(bR);
    fRx = kRx + 0.220f * h * sinf(bR - kR);
    fRy = kRy + 0.220f * h * cosf(bR - kR);

    /* torso: hips in the leggings, a bare midriff, the crop top over the ribs
     * and chest, shoulders in the top, and a sloped line from the neck to each
     * shoulder. The material boundary is what makes a waist read at 240 px. */
    rig_add(g, px, hip_y, px, hip_y - 0.055f * h, 0.084f * h, 0.078f * h, MAT_LEG);
    rig_add(g, px, hip_y - 0.055f * h, nx, ch_y + 0.128f * h,
            0.072f * h, 0.066f * h, MAT_SKIN);
    rig_add(g, nx, ch_y + 0.128f * h, nx, ch_y + 0.030f * h,
            0.068f * h, 0.074f * h, MAT_TOP);
    rig_add(g, nx, ch_y + 0.030f * h, nx, ch_y, 0.074f * h, 0.070f * h, MAT_TOP);
    rig_add(g, shlx, shly, shrx, shry, 0.030f * h, 0.030f * h, MAT_TOP);
    rig_add(g, nx, ny + 0.008f * h, shlx, shly, 0.028f * h, 0.024f * h, MAT_TOP);
    rig_add(g, nx, ny + 0.008f * h, shrx, shry, 0.028f * h, 0.024f * h, MAT_TOP);
    /* head: a skull with a jaw, so the face has a chin instead of being an
     * oval; hair over the crown, down the back, a fringe, and a tail */
    rig_add(g, nx, ny, hx, hy + 0.026f * h, 0.028f * h, 0.030f * h, MAT_SKIN);
    rig_add(g, hx, hy - 0.014f * h, hx, hy + 0.014f * h,
            0.034f * h, 0.034f * h, MAT_SKIN);
    rig_add(g, hx, hy + 0.020f * h, hx, hy + 0.032f * h,
            0.028f * h, 0.021f * h, MAT_SKIN);
    rig_add(g, hx - 0.002f * h, hy - 0.044f * h, hx + 0.004f * h, hy - 0.028f * h,
            0.033f * h, 0.032f * h, MAT_HAIR);
    rig_add(g, hx - 0.028f * h, hy - 0.022f * h, hx - 0.031f * h, hy + 0.034f * h,
            0.026f * h, 0.017f * h, MAT_HAIR);
    rig_add(g, hx - 0.023f * h, hy - 0.031f * h, hx + 0.021f * h, hy - 0.024f * h,
            0.017f * h, 0.013f * h, MAT_HAIR);
    rig_add(g, hx - 0.030f * h, hy - 0.008f * h,
            hx - 0.052f * h - 0.014f * h * tail, hy + 0.095f * h,
            0.015f * h, 0.008f * h, MAT_HAIR);
    g->hx = hx; g->hy = hy; g->hr = 0.034f * h;
    /* arms with elbows and hands */
    rig_add(g, shlx, shly, eLx, eLy, 0.036f * h, 0.027f * h, MAT_SKIN);
    rig_add(g, eLx, eLy, wLx, wLy, 0.027f * h, 0.021f * h, MAT_SKIN);
    rig_add(g, shrx, shry, eRx, eRy, 0.036f * h, 0.027f * h, MAT_SKIN);
    rig_add(g, eRx, eRy, wRx, wRy, 0.027f * h, 0.021f * h, MAT_SKIN);
    rig_add(g, wLx, wLy, wLx + 0.036f * h * sinf(faL),
            wLy + 0.036f * h * cosf(faL), 0.022f * h, 0.015f * h, MAT_SKIN);
    rig_add(g, wRx, wRy, wRx + 0.036f * h * sinf(faR),
            wRy + 0.036f * h * cosf(faR), 0.022f * h, 0.015f * h, MAT_SKIN);
    /* legs with knees and shoes */
    rig_add(g, hlp_x, hip_y, kLx, kLy, 0.046f * h, 0.030f * h, MAT_LEG);
    rig_add(g, kLx, kLy, fLx, fLy, 0.030f * h, 0.017f * h, MAT_LEG);
    rig_add(g, hrp_x, hip_y, kRx, kRy, 0.046f * h, 0.030f * h, MAT_LEG);
    rig_add(g, kRx, kRy, fRx, fRy, 0.030f * h, 0.017f * h, MAT_LEG);
    rig_add(g, fLx - 0.014f * h, fLy - 0.002f * h, fLx + 0.042f * h, fLy + 0.004f * h,
            0.019f * h, 0.012f * h, MAT_SHOE);
    rig_add(g, fRx - 0.014f * h, fRy - 0.002f * h, fRx + 0.042f * h, fRy + 0.004f * h,
            0.019f * h, 0.012f * h, MAT_SHOE);
}

static inline float rig_mask(float x, float y, const Rig *g)
{
    float m = 0.0f;
    int i;

    if (x < g->minx - 0.004f || x > g->maxx + 0.004f ||
        y < g->miny - 0.004f || y > g->maxy + 0.004f)
        return 0.0f;
    for (i = 0; i < g->n; i++) {
        if (x < g->cminx[i] || x > g->cmaxx[i] ||
            y < g->cminy[i] || y > g->cmaxy[i])
            continue;
        m = fmaxf(m, seg2(x, y, g->ax[i], g->ay[i], g->bx[i], g->by[i],
                          g->ar[i], g->br[i]));
    }
    return m;
}

/* The mask alone gives a flat silhouette, which is exactly what turned the
 * dancers into cut-outs: a body is not a shape, it is a lit surface. This walks
 * the same capsules once and returns, besides coverage, the outward normal of
 * the limb's cross-section and the normalised distance from its axis - so a
 * limb can be shaded as the cylinder it is, with a rim where it turns away. */
/* The normal is the *union's* normal, not the winning capsule's. Taking the
 * winner's radial normal made every seam between the torso's five sections a
 * hard change of direction, and a hard change of shading: the first pass with
 * this rig rendered a ladder of bright rings across the chest. Blending the
 * capsules' normals by m^3 makes the body shade as one surface, and `edge` is
 * the distance to the union's own silhouette - 1-m - so the rim is one band at
 * the outline instead of one band per capsule. */
static inline float rig_shade(float x, float y, const Rig *g,
                              float *nx, float *ny, float *edge, int *mat)
{
    float best = 0.0f, wsum = 0.0f, ax = 0.0f, ay = 0.0f, qsum = 0.0f;
    int i;

    if (x < g->minx - 0.004f || x > g->maxx + 0.004f ||
        y < g->miny - 0.004f || y > g->maxy + 0.004f) {
        *nx = 0.0f; *ny = -1.0f; *edge = 1.0f; *mat = MAT_SKIN;
        return 0.0f;
    }
    for (i = 0; i < g->n; i++) {
        float dx = g->bx[i] - g->ax[i], dy = g->by[i] - g->ay[i];
        float len = dx * dx + dy * dy;
        float t, rr, d, m;

        if (x < g->cminx[i] || x > g->cmaxx[i] ||
            y < g->cminy[i] || y > g->cmaxy[i])
            continue;
        t = len > 0 ? ((x - g->ax[i]) * dx + (y - g->ay[i]) * dy) / len : 0;
        if (t < 0) t = 0;
        if (t > 1) t = 1;
        dx = x - (g->ax[i] + t * dx);
        dy = y - (g->ay[i] + t * dy);
        rr = g->ar[i] + (g->br[i] - g->ar[i]) * t;
        d = sqrtf(dx * dx + dy * dy);
        m = sstep(rr, rr - 0.007f, d);
        if (m > best) { best = m; *mat = g->mat[i]; }
        if (m > 0.01f) {
            float w = m * m * m;

            if (d > 1e-5f) { ax += w * dx / d; ay += w * dy / d; }
            /* the distance to the surface as a fraction of the radius, also
             * blended: the winner's q jumps at a seam, and a rim driven by a
             * jumping q is a rim drawn in rings */
            qsum += w * (d / (rr > 1e-5f ? rr : 1e-5f));
            wsum += w;
        }
    }
    if (wsum > 1e-6f) {
        float il = 1.0f / sqrtf(ax * ax + ay * ay + 1e-12f);

        *nx = ax * il; *ny = ay * il;
        *edge = qsum / wsum;
    } else {
        *nx = 0.0f; *ny = -1.0f; *edge = 1.0f;
    }
    return best;
}

/* DANCE - a club floor: three dancers against a violet wash, two beams cutting
 * the haze, the near crowd dark along the bottom, and a wet floor that carries
 * everything back up. */
static void scene_dance(float fx, float fy, const LookAudio *a,
                        float *r, float *g, float *b)
{
    static Rig rig[3];
    static float rig_t = -1e9f;
    static float beam_s[2];
    float stage = 0.790f;
    float bass = a->band[2];
    float t = a->t;
    float x = fx * 1.78f;
    int i;

    if (fabsf(t - rig_t) > 0.0005f) {
        int b;

        rig_person(&rig[0], 0.56f, stage, 0.40f, t, a->level, a->beat, 0.0f, 0);
        rig_person(&rig[1], 1.02f, stage, 0.46f, t, a->level, a->beat, 1.9f, 1);
        rig_person(&rig[2], 1.44f, stage, 0.38f, t, a->level, a->beat, 3.4f, 3);
        /* the beam angles depend only on the clock, so they are computed once
         * per frame: two sinf calls per pixel per beam was pure waste */
        for (b = 0; b < 2; b++)
            beam_s[b] = sinf(t * 0.55f + (float)b * 1.9f);
        rig_t = t;
    }

    /* The back wall: glass brick. It used to be one violet wash with a sine
     * multiplied into it, which is a gradient, not a place - at 960 the dancers
     * floated in coloured fog with nothing to stand in front of. The comp draws
     * a lit brick wall: running bond, a joint that stays dark, a highlight on
     * every brick's upper edge, and the room's wash falling across it, so the
     * wall has scale and the room has a back. */
    {
        float wash = expf(-((fx - 0.5f) * (fx - 0.5f) / 0.115f +
                            (fy - 0.40f) * (fy - 0.40f) / 0.105f));
        const float cols = 30.0f, courses = 18.0f;
        float cy = fy / stage;
        float ry = cy * courses;
        int   course = (int)floorf(ry);
        float ryf = ry - (float)course;
        float bx = fx * cols + ((course & 1) ? 0.5f : 0.0f);
        int   col = (int)floorf(bx);
        float bxf = bx - (float)col;
        float joint = fminf(sstep(0.0f, 0.06f, bxf) * sstep(0.0f, 0.06f, 1.0f - bxf),
                            sstep(0.0f, 0.12f, ryf) * sstep(0.0f, 0.12f, 1.0f - ryf));
        float tint = 0.70f + 0.30f * hashf((float)(col * 31 + course * 17));
        float top  = sstep(0.60f, 1.0f, ryf);
        float depth = 0.45f + 0.55f * (1.0f - cy);
        float glass = (0.009f + 0.023f * tint + 0.020f * top) * depth;
        float lit   = (0.07f + 0.30f * bass) * wash * tint;
        float brick = 0.30f + 0.70f * joint;   /* the grout stays dark */

        /* the comp's wall is blue, not violet: the room is cold and the beams
         * are the only warm-magenta thing in it */
        *r = 0.003f + (glass * 0.30f + lit * 0.26f) * brick;
        *g = 0.006f + (glass * 0.88f + lit * 0.52f) * brick;
        *b = 0.014f + (glass * 1.55f + lit * 0.86f) * brick;
    }

    /* two beams: a cone of haze, brightest at its source, with a soft edge */
    for (i = 0; i < 2; i++) {
        float ox = i ? 0.845f : 0.155f;
        float ang = (i ? 2.25f : 0.89f) + 0.20f * beam_s[i];
        float ex = ox + fast_cos(ang) * 0.62f;
        float ey = 0.02f + fast_cos(ang + 1.5708f) * 0.62f;
        float d = seg_dist(fx, fy, ox, 0.02f, ex, ey);
        float along = clamp01(((fx - ox) * (ex - ox) + (fy - 0.02f) * (ey - 0.02f)) /
                              ((ex - ox) * (ex - ox) + (ey - 0.02f) * (ey - 0.02f) + 1e-5f));
        float fall = expf(-d / (0.040f + 0.070f * along));
        float haze = 0.55f + 0.45f * fbm2(fx * 5.0f + t * 0.10f, fy * 5.0f);
        float k = fall * haze * (1.0f - 0.45f * along);

        *r += (i ? 0.055f : 0.150f) * k;
        *g += (i ? 0.150f : 0.095f) * k;
        *b += (i ? 0.280f : 0.190f) * k;
    }

    /* the dancers: a lit body, not a hole. The mask gives the shape; the
     * cross-section normal of each limb gives the form, so a thigh is a
     * cylinder with a bright edge and a dark core instead of a flat cut-out.
     * The rim is split left and right because the room is two colours - magenta
     * from the near beam, cyan from the far one - and that edge is the thing
     * that separates a dark figure from a dark wall. */
    for (i = 0; i < 3; i++) {
        float nx, ny, e;
        int mat;
        float m = rig_shade(x, fy, &rig[i], &nx, &ny, &e, &mat);

        if (m > 0.004f) {
            float mr, mg, mb, lam, side, rim, er, eg, eb;

            material(mat, &mr, &mg, &mb);
            /* two eyes: at 1080p a blank face reads as a mannequin */
            if (mat == MAT_SKIN) {
                float dhx = x - rig[i].hx, dhy = fy - rig[i].hy;
                float edx = fabsf(dhx) - 0.34f * rig[i].hr;
                float edy = dhy - 0.20f * rig[i].hr;

                if (dhx * dhx + dhy * dhy < 1.2f * rig[i].hr * rig[i].hr &&
                    edx * edx + edy * edy < 0.0085f * rig[i].hr * rig[i].hr) {
                    mr = 0.07f; mg = 0.045f; mb = 0.035f;
                }
            }
            /* The comp's dancers are lit people: skin, a coral top, navy
             * leggings, white shoes. A silhouette with an outline was the
             * gate's cut-out, because that is what it was. Key from the upper
             * left, the wash filling the right, both rims carried in the
             * room's two colours. */
            lam = 0.40f + 0.60f * clamp01(0.32f - 0.32f * nx - 0.86f * ny);
            side = clamp01(0.5f + 0.5f * nx);
            side = side * side * side;
            rim = (1.0f - m) * (0.05f + 0.95f * side);
            er = rim * (0.62f * (1.0f - side) + 0.30f * side);
            eg = rim * (0.20f * (1.0f - side) + 0.78f * side);
            eb = rim * (0.44f * (1.0f - side) + 0.92f * side);
            *r = *r * (1.0f - m) + m * (mr * lam) + 0.85f * er;
            *g = *g * (1.0f - m) + m * (mg * lam) + 0.85f * eg;
            *b = *b * (1.0f - m) + m * (mb * lam) + 0.85f * eb;
        }
    }

    /* the floor: wet, so the wash and both beams come back up, stretched */
    if (fy > stage) {
        float v = (fy - stage) / (1.0f - stage);
        float mirror = stage - (fy - stage) * 0.85f;
        float rip = 0.006f * sinf(fy * 90.0f + t * 1.4f);
        float wob = 1.0f - 0.72f * v;
        float grain = fbm2(fx * 16.0f, fy * 30.0f);

        *r = 0.018f + 0.010f * grain + 0.010f * (1.0f - v);
        *g = 0.020f + 0.011f * grain + 0.009f * (1.0f - v);
        *b = 0.032f + 0.012f * grain + 0.014f * (1.0f - v);
        /* lane lines: a studio floor is marked. A floor with no marks is a void
         * however well it reflects, and that is what the render had. */
        {
            float lane = sstep(0.006f, 0.0f, fabsf(v - 0.30f)) +
                         sstep(0.006f, 0.0f, fabsf(v - 0.62f));

            *r += 0.030f * lane; *g += 0.048f * lane; *b += 0.090f * lane;
        }

        for (i = 0; i < 2; i++) {
            float ox = i ? 0.845f : 0.155f;
            float ang = (i ? 2.25f : 0.89f) + 0.20f * sinf(t * 0.55f + (float)i * 1.9f);
            float ex = ox + fast_cos(ang) * 0.62f;
            float ey = 0.02f + fast_cos(ang + 1.5708f) * 0.62f;
            float d = seg_dist(fx + rip, mirror, ox, 0.02f, ex, ey);
            float fall = expf(-d / 0.070f) * wob;

            *r += (i ? 0.025f : 0.075f) * fall;
            *g += (i ? 0.075f : 0.050f) * fall;
            *b += (i ? 0.160f : 0.100f) * fall;
        }
        {
            float wash = expf(-((fx - 0.5f) * (fx - 0.5f) / 0.30f +
                                (mirror - 0.38f) * (mirror - 0.38f) / 0.20f));
            /* the comp puts one pool of light on the stage under the centre
             * dancer; without it the floor is evenly dim and the key has no
             * visible source */
            float pool = expf(-((fx - 0.47f) * (fx - 0.47f) / 0.045f +
                                (fy - stage - 0.045f) * (fy - stage - 0.045f) / 0.013f));

            *r += (0.05f + 0.09f * bass) * wash * wob + 0.34f * pool;
            *g += (0.02f + 0.03f * bass) * wash * wob + 0.40f * pool;
            *b += (0.09f + 0.16f * bass) * wash * wob + 0.52f * pool;
        }
        /* the dancers come back up too, smeared by the ripple */
        for (i = 0; i < 3; i++) {
            float m = rig_mask(x + rip, mirror, &rig[i]) * 0.30f * wob;

            *r += m * 0.10f; *g += m * 0.05f; *b += m * 0.12f;
        }
        /* weight: a contact shadow under each dancer, so they stand on the
         * stage instead of floating above it */
        for (i = 0; i < 3; i++) {
            float under = soft2(fx - rig[i].ax[0], 0.050f) *
                          sstep(stage + 0.085f, stage + 0.002f, fy);

            *r *= 1.0f - 0.50f * under;
            *g *= 1.0f - 0.50f * under;
            *b *= 1.0f - 0.50f * under;
        }
    }

    /* the near crowd: heads and shoulders, rimmed from the stage. Height guard:
     * ccy is 0.930-0.960 and the head mask reaches 0.62 * hw <= 0.031 above its
     * centre, so the lowest possible top of any head is 0.930 - 0.031 = 0.899.
     * The guard is therefore 0.89: an earlier 0.92 clipped the top of the tallest
     * heads, and comparing guarded and unguarded frames pixel for pixel is what
     * found it - the frames must be identical, not merely similar. */
    if (fy > 0.89f) { /* guard:exact */
        int j;

        for (j = 0; j < 11; j++) {
            float ccx = 0.015f + 0.097f * (float)j + 0.012f * hashf(j * 31);
            float ccy = 0.930f + 0.030f * hashf(j * 17 + 3);
            float hw = 0.040f + 0.010f * hashf(j * 7 + 5);
            float d = sqrtf((fx - ccx) * (fx - ccx) * 2.4f + (fy - ccy) * (fy - ccy));
            float head = sstep(hw * 0.62f, hw * 0.45f, d);
            float shoulders = sstep(ccy + 0.004f, ccy + 0.018f, fy) *
                              sstep(1.04f, 0.99f, fy) *
                              sstep(hw * 2.8f, 0.0f, fabsf(fx - ccx));
            float kb = fmaxf(head, shoulders);

            if (kb > 0.01f) {
                float rim = clamp01(head - sstep(hw * 0.45f, hw * 0.34f, d)) *
                            sstep(ccy + 0.012f, ccy - 0.020f, fy) +
                            clamp01(shoulders - sstep(hw * 2.6f, hw * 2.2f, fabsf(fx - ccx))) *
                            sstep(ccy + 0.020f, ccy + 0.004f, fy);

                *r = *r * (1.0f - kb) + 0.008f * kb;
                *g = *g * (1.0f - kb) + 0.007f * kb;
                *b = *b * (1.0f - kb) + 0.011f * kb;
                *r += 0.26f * rim; *g += 0.11f * rim; *b += 0.28f * rim;
            }
        }
    }

    /* dust in the air, catching the beams */
    {
        float k = mote(fx, fy, 18, 10, t, 0.010f, 5, 0.0060f);

        if (k > 0.0f) {
            *r += 0.16f * k; *g += 0.12f * k; *b += 0.20f * k;
        }
    }
}

/* DANCE 2 - a basement workshop: shutter slats, one shaft of daylight, and a
 * machine dancer turning slowly in it. */

/* DANCE 3 - a theatre: velvet house curtains, a wooden stage, and one dancer
 * alone in a hot spotlight with the dust turning in it. */
static void scene_dance3(float fx, float fy, const LookAudio *a,
                         float *r, float *g, float *b)
{
    static Rig rig;
    static float rig_t = -1e9f;
    float t = a->t;
    float x = fx * 1.78f;
    float floor_y = 0.845f;
    float hip = 0.560f;
    float skirt = 0.092f + 0.018f * a->level;
    float m;

    if (fabsf(t - rig_t) > 0.0005f) {
        rig_person(&rig, 0.89f, floor_y, 0.45f, t, a->level, a->beat, 2.4f, 0);
        rig_t = t;
    }

    /* the back wall: warm plaster, darker at the top, one pool behind her */
    {
        float wall = 0.028f + 0.015f * fbm2(fx * 8.0f, fy * 8.0f);
        float pool = expf(-((fx - 0.5f) * (fx - 0.5f) / 0.13f +
                            (fy - 0.52f) * (fy - 0.52f) / 0.16f));

        *r = wall + 0.115f * pool;
        *g = wall * 0.90f + 0.070f * pool;
        *b = wall * 0.85f + 0.038f * pool;
    }

    /* the valance along the top, scalloped, in shadow */
    {
        float sc = 0.034f + 0.028f * fabsf(sinf(fx * 3.1416f * 6.0f));

        if (fy < 0.080f + sc) {
            float fold = 0.5f + 0.5f * sinf(fx * 90.0f);
            float lit = 0.45f + 0.55f * (fy / (0.080f + sc));

            *r = (0.090f + 0.050f * fold) * lit;
            *g = (0.020f + 0.012f * fold) * lit;
            *b = (0.026f + 0.012f * fold) * lit;
        }
    }

    /* the house curtains: deep folds, sheen where a fold turns to the stage */
    {
        float cf = fabsf(fx - 0.5f);

        if (cf > 0.345f && fy > 0.060f && fy < floor_y) {
            float fold = sinf(fx * 78.0f + 1.1f * sinf(fy * 2.2f));
            float sheen = clamp01(fold) * (1.0f - sstep(0.43f, 0.50f, cf));
            float edge = sstep(0.345f, 0.370f, cf);
            float shade = 0.40f + 0.60f * sstep(floor_y, floor_y - 0.10f, fy);

            *r = (0.070f + 0.065f * (0.5f + 0.5f * fold)) * shade;
            *g = (0.013f + 0.015f * (0.5f + 0.5f * fold)) * shade;
            *b = (0.017f + 0.019f * (0.5f + 0.5f * fold)) * shade;
            *r += 0.20f * sheen * edge * shade;
            *g += 0.065f * sheen * edge * shade;
            *b += 0.050f * sheen * edge * shade;
        }
    }

    /* the stage floor: boards, and the dancer's dim reflection in them */
    if (fy > floor_y) {
        float v = (fy - floor_y) / (1.0f - floor_y);
        float board = fbm2(fx * 2.2f, fy * 55.0f);
        float seam = expf(-fabsf(fmodf(fx * 7.0f, 1.0f) - 0.5f) / 0.03f);

        *r = 0.028f + 0.024f * board - 0.010f * seam;
        *g = 0.020f + 0.016f * board - 0.008f * seam;
        *b = 0.015f + 0.010f * board - 0.006f * seam;
        {
            /* the comp's brightest mass is the spill on the boards in front
             * of the dancer, not her skirt: the hot spot lands on the floor */
            float pool = expf(-(fx - 0.47f) * (fx - 0.47f) / 0.070f) *
                         (1.0f - 0.45f * v);
            float mirror = floor_y - (fy - floor_y) * 0.55f;

            *r += 0.30f * pool;
            *g += 0.21f * pool;
            *b += 0.09f * pool;
            m = rig_mask(x, mirror, &rig) * 0.26f * (1.0f - v);
            *r += m * 0.18f; *g += m * 0.08f; *b += m * 0.04f;
        }
    }

    /* the soloist: a body in a hot spot, not a cut-out. The spot is above and
     * slightly in front, so the rim collects on the shoulders, the top of the
     * head and the forearms, and the cloth keeps a warm dark fill that turns
     * with the limb instead of sitting at one value. */
    {
        float nx, ny, e;
        int mat;
        float mm = rig_shade(x, fy, &rig, &nx, &ny, &e, &mat);

        if (mm > 0.004f) {
            float mr, mg, mb, lam, up, rim;

            material(mat, &mr, &mg, &mb);
            if (mat == MAT_SKIN) {
                float dhx = x - rig.hx, dhy = fy - rig.hy;
                float edx = fabsf(dhx) - 0.34f * rig.hr;
                float edy = dhy - 0.20f * rig.hr;

                if (dhx * dhx + dhy * dhy < 1.2f * rig.hr * rig.hr &&
                    edx * edx + edy * edy < 0.0085f * rig.hr * rig.hr) {
                    mr = 0.08f; mg = 0.05f; mb = 0.035f;
                }
            }
            /* the spot is above and in front: the top of everything is lit, the
             * cloth keeps a warm shadow, and the rim is the spot's edge. The
             * comp's soloist is a lit woman under a hard spot, not a gold
             * cut-out - the material is what makes her a person. */
            up = clamp01(0.5f - 0.5f * ny);
            lam = 0.34f + 0.66f * clamp01(0.10f + 0.90f * up);
            rim = (1.0f - mm) * (0.30f + 0.70f * clamp01(0.5f + 0.5f * nx)) *
                  (0.55f + 0.45f * up);
            *r = *r * (1.0f - mm) + mm * (mr * lam) + 0.55f * rim;
            *g = *g * (1.0f - mm) + mm * (mg * lam) + 0.36f * rim;
            *b = *b * (1.0f - mm) + mm * (mb * lam) + 0.15f * rim;
        }
    }

    /* the skirt: an A-line of cloth, not a cone of light. The folds run down
     * the panels, the key falls off toward the hem, and the hem carries a lit
     * edge over a dark line - the old flat gold triangle, 13 times wider than
     * the hips, was most of what made her a cut-out with a beam under her. */
    {
        float dy = fy - hip;
        float len = skirt;

                if (dy > 0.0f && dy < len + 0.004f) {
            float half = 0.020f + 0.038f * sqrtf(clamp01(dy / len));
            float across = (fx - 0.5f) / half;

            if (fabsf(across) < 1.02f) {
                float ax = fabsf(across);
                /* the hem is an ellipse, not a line: a cone's near edge dips
                 * at the centre. A straight bottom edge is what made the old
                 * skirt read as a paper cone instead of cloth. */
                float hem = len - 0.016f * (1.0f - ax * ax) + 0.007f * across;
                float shape = (1.0f - sstep(0.86f, 1.0f, ax)) *
                              (1.0f - sstep(hem - 0.003f, hem + 0.003f, dy));
                float v = clamp01(dy / len);
                float facing = clamp01(0.52f - 0.62f * across);
                float panel = 0.5f + 0.5f * fast_cos(across * 8.4f +
                                                     0.35f * sinf(v * 5.0f + t * 0.6f));
                float lit = (0.20f + 0.80f * facing) *
                            (0.62f + 0.38f * (1.0f - v)) *
                            (0.58f + 0.42f * panel);
                float edge = sstep(0.72f, 0.95f, ax) * (1.0f - sstep(0.95f, 1.0f, ax));
                float band = rim2(dy - hem, 0.008f) * (0.35f + 0.65f * facing);

                /* a waistband shadow, so the cloth starts under the bodice
                 * instead of beginning at a hard horizontal cut */
                lit *= 0.45f + 0.55f * sstep(0.0f, 0.035f, dy);
                *r = *r * (1.0f - shape) + shape * (0.030f + 0.560f * lit);
                *g = *g * (1.0f - shape) + shape * (0.010f + 0.160f * lit);
                *b = *b * (1.0f - shape) + shape * (0.018f + 0.230f * lit);
                *r += 0.52f * edge * lit + 0.30f * band;
                *g += 0.16f * edge * lit + 0.11f * band;
                *b += 0.20f * edge * lit + 0.13f * band;
            }
        }
    }

    /* the spotlight: a cone with dust in it, and the bar of footlights */
    {
        float cone = seg_dist(fx, fy, 0.500f, 0.000f, 0.500f, 0.420f);
        float fall = expf(-cone / (0.055f + 0.085f * fy));
        float haze = 0.55f + 0.45f * fbm2(fx * 7.0f + t * 0.12f, fy * 7.0f);

        *r += 0.105f * fall * haze;
        *g += 0.100f * fall * haze;
        *b += 0.070f * fall * haze;
        if (fy < 0.42f) {
            float k = mote(fx, fy, 14, 7, t, 0.011f, 23, 0.0050f) *
                      sstep(0.090f, 0.045f, fabsf(fx - 0.5f));

            if (k > 0.0f) {
                *r += 0.28f * k; *g += 0.26f * k; *b += 0.20f * k;
            }
        }
    }
    {
        float foot = expf(-(fy - 0.960f) * (fy - 0.960f) / 0.0007f) *
                     (0.35f + 0.65f * a->level) *
                     (0.55f + 0.45f * (0.5f + 0.5f * sinf(fx * 26.0f)));

        *r += 0.42f * foot; *g += 0.26f * foot; *b += 0.09f * foot;
    }
}


/* the shape of the DJ, grown by `grow` so the caller can make an outline from
 * the difference between two sizes */
/* The DJ from behind, built as a body rather than a symbol: a hooded head with
 * headphones, jacket shoulders, elbows out, and both hands down on the decks.
 * The old mask was a circle, a neck, a shoulder bar and two straight arms - six
 * capsules, which is what a stick figure is.
 *
 * Distances are measured in frame heights (x is multiplied by 1.78), so a
 * shoulder is as wide as it is deep instead of being stretched by the aspect. */
static float dj_seg(float fx, float fy, float x0, float y0, float x1, float y1,
                    float r0, float r1, float g)
{
    float px = fx * 1.78f, py = fy;
    float ax = x0 * 1.78f, ay = y0, bx = x1 * 1.78f, by = y1;
    float dx = bx - ax, dy = by - ay;
    float len = dx * dx + dy * dy;
    float tt = len > 1e-9f ? ((px - ax) * dx + (py - ay) * dy) / len : 0.0f;
    float rr;

    if (tt < 0.0f) tt = 0.0f;
    if (tt > 1.0f) tt = 1.0f;
    dx = px - (ax + tt * dx);
    dy = py - (ay + tt * dy);
    rr = r0 + (r1 - r0) * tt + g;
    return sstep(rr, rr - 0.005f, sqrtf(dx * dx + dy * dy));
}

__attribute__((unused)) static float dj_mask(float fx, float fy, float hy,
                                            float up, float grow,
                     float booth_top)
{
    /* one man, measured in his own height: from the crown of the hood to the
     * hands on the deck. The offsets below are the fractions of that height, so
     * he can be made a foreground figure without becoming a different person. */
    float sc = (booth_top - hy) / 0.173f;
    float g = grow * sc;
    float m;

    if (fx < 0.5f - 0.075f * sc - 0.003f ||
        fx > 0.5f + 0.075f * sc + 0.003f ||
        fy < hy - 0.06f * sc || fy > booth_top)
        return 0.0f;
#define DJX(o) (0.5f + ((o) - 0.5f) * sc)
#define DJY(o) (hy + ((o) - hy) * sc)
#define DJR(o) ((o) * sc)
    /* The proportions are the whole figure, not decoration. The first pass put
     * a 0.034 head on 0.022-radius shoulders and 0.020-radius arms: a head 89 px
     * across at 1080p over a 297 px body is three heads tall, which is a mascot,
     * and arms as thick as two thirds of the head are planks. Human is seven and
     * a half heads; at this scale five and a half keeps the hood and the
     * headphone band readable at 960 while the silhouette still reads as a man.
     * Everything below is a fraction of his own height. */
    /* the head, and the hood that sits over it */
    m = dj_seg(fx, fy, 0.500f, DJY(hy - 0.005f), 0.500f, DJY(hy + 0.006f),
               DJR(0.019f), DJR(0.019f), g);
    m = fmaxf(m, dj_seg(fx, fy, 0.500f, DJY(hy - 0.017f), 0.500f, DJY(hy + 0.001f),
                        DJR(0.0215f), DJR(0.021f), g));
    /* headphones: the band over the crown, a cup on each side, touching the
     * head - at 0.466 the cups floated a head's width off it and read as ears */
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.488f), DJY(hy - 0.018f), DJX(0.512f), DJY(hy - 0.018f),
                        DJR(0.004f), DJR(0.004f), g));
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.4865f), DJY(hy + 0.001f), DJX(0.4865f), DJY(hy + 0.008f),
                        DJR(0.0055f), DJR(0.0055f), g));
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.5135f), DJY(hy + 0.001f), DJX(0.5135f), DJY(hy + 0.008f),
                        DJR(0.0055f), DJR(0.0055f), g));
    /* neck, then the jacket: slim at the collar, a hoodie's A to the deck */
    m = fmaxf(m, dj_seg(fx, fy, 0.500f, DJY(hy + 0.022f), 0.500f, DJY(hy + 0.034f),
                        DJR(0.011f), DJR(0.013f), g));
    m = fmaxf(m, dj_seg(fx, fy, 0.500f, DJY(hy + 0.029f), 0.500f, DJY(booth_top + 0.030f),
                        DJR(0.030f), DJR(0.052f), g));
    /* the shoulder line, sloping from the collar to each shoulder */
    m = fmaxf(m, dj_seg(fx, fy, 0.500f, DJY(hy + 0.030f), DJX(0.455f), DJY(hy + 0.058f),
                        DJR(0.008f), DJR(0.010f), g));
    m = fmaxf(m, dj_seg(fx, fy, 0.500f, DJY(hy + 0.030f), DJX(0.545f), DJY(hy + 0.058f),
                        DJR(0.008f), DJR(0.010f), g));
    /* the shoulder yoke: one bar across the top of the torso, because two arms
     * leaving the spine at the neck is a poncho - with the yoke the eye reads
     * shoulders, and the arm below it is an arm */
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.455f), DJY(hy + 0.058f), DJX(0.545f), DJY(hy + 0.058f),
                        DJR(0.011f), DJR(0.011f), g));
    /* arms. He leans over a wide pair of decks: the upper arm drops from the
     * shoulder, the elbow sits at the waist and the forearm goes back in under
     * the hand. Straight shoulder-to-hand lines are what read as wings, however
     * thin they are. */
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.455f), DJY(hy + 0.058f), DJX(0.446f), DJY(hy + 0.120f),
                        DJR(0.012f), DJR(0.010f), g));
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.545f), DJY(hy + 0.058f), DJX(0.554f), DJY(hy + 0.120f),
                        DJR(0.012f), DJR(0.010f), g));
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.446f), DJY(hy + 0.120f),
                        DJX(0.436f), booth_top - 0.006f * sc - up,
                        DJR(0.010f), DJR(0.008f), g));
    m = fmaxf(m, dj_seg(fx, fy, DJX(0.554f), DJY(hy + 0.120f),
                        DJX(0.564f), booth_top - 0.006f * sc - up,
                        DJR(0.010f), DJR(0.008f), g));
#undef DJX
#undef DJY
#undef DJR
    return m;
}

/* ---- the DJ, evaluated four capsules at a time --------------------------
 * dj_mask is called twice a pixel - once at the point, once a couple of pixels
 * away for the rim - and each call walks fourteen capsules.  The capsules do
 * not move inside a frame, so their endpoints are built once; four of them fit
 * one SSE2 register, and both the mask and the grown rim are evaluated from one
 * load of the same segment.  Every lane keeps the scalar expression order. */
static float s_dj_x0[16], s_dj_y0[16], s_dj_x1[16], s_dj_y1[16];
static float s_dj_r0[16], s_dj_r1[16];
static unsigned s_dj_serial;

static void dj_build(float hy, float up, float booth_top)
{
    float sc = (booth_top - hy) / 0.173f;
    int i = 0;
#define DJS(x0, y0, x1, y1, r0, r1) do { \
        s_dj_x0[i] = (x0); s_dj_y0[i] = (y0); \
        s_dj_x1[i] = (x1); s_dj_y1[i] = (y1); \
        s_dj_r0[i] = (r0); s_dj_r1[i] = (r1); i++; } while (0)
#define DJX(o) (0.5f + ((o) - 0.5f) * sc)
#define DJY(o) (hy + ((o) - hy) * sc)
#define DJR(o) ((o) * sc)

    DJS(0.500f, DJY(hy - 0.005f), 0.500f, DJY(hy + 0.006f),
        DJR(0.019f), DJR(0.019f));
    DJS(0.500f, DJY(hy - 0.017f), 0.500f, DJY(hy + 0.001f),
        DJR(0.0215f), DJR(0.021f));
    DJS(DJX(0.488f), DJY(hy - 0.018f), DJX(0.512f), DJY(hy - 0.018f),
        DJR(0.004f), DJR(0.004f));
    DJS(DJX(0.4865f), DJY(hy + 0.001f), DJX(0.4865f), DJY(hy + 0.008f),
        DJR(0.0055f), DJR(0.0055f));
    DJS(DJX(0.5135f), DJY(hy + 0.001f), DJX(0.5135f), DJY(hy + 0.008f),
        DJR(0.0055f), DJR(0.0055f));
    DJS(0.500f, DJY(hy + 0.022f), 0.500f, DJY(hy + 0.034f),
        DJR(0.011f), DJR(0.013f));
    DJS(0.500f, DJY(hy + 0.029f), 0.500f, DJY(booth_top + 0.030f),
        DJR(0.030f), DJR(0.052f));
    DJS(0.500f, DJY(hy + 0.030f), DJX(0.455f), DJY(hy + 0.058f),
        DJR(0.008f), DJR(0.010f));
    DJS(0.500f, DJY(hy + 0.030f), DJX(0.545f), DJY(hy + 0.058f),
        DJR(0.008f), DJR(0.010f));
    DJS(DJX(0.455f), DJY(hy + 0.058f), DJX(0.545f), DJY(hy + 0.058f),
        DJR(0.011f), DJR(0.011f));
    DJS(DJX(0.455f), DJY(hy + 0.058f), DJX(0.446f), DJY(hy + 0.120f),
        DJR(0.012f), DJR(0.010f));
    DJS(DJX(0.545f), DJY(hy + 0.058f), DJX(0.554f), DJY(hy + 0.120f),
        DJR(0.012f), DJR(0.010f));
    DJS(DJX(0.446f), DJY(hy + 0.120f), DJX(0.436f),
        booth_top - 0.006f * sc - up, DJR(0.010f), DJR(0.008f));
    DJS(DJX(0.554f), DJY(hy + 0.120f), DJX(0.564f),
        booth_top - 0.006f * sc - up, DJR(0.010f), DJR(0.008f));
#undef DJS
#undef DJX
#undef DJY
#undef DJR
    while (i < 16) {                    /* padding lanes read a real segment */
        s_dj_x0[i] = s_dj_x0[0]; s_dj_y0[i] = s_dj_y0[0];
        s_dj_x1[i] = s_dj_x1[0]; s_dj_y1[i] = s_dj_y1[0];
        s_dj_r0[i] = s_dj_r0[0]; s_dj_r1[i] = s_dj_r1[0];
        i++;
    }
    s_dj_serial = s_frame_serial;
}

#if defined(__SSE2__)
static inline __m128 dj_sstep4(__m128 a, __m128 b, __m128 x)
{
    __m128 t = _mm_div_ps(_mm_sub_ps(x, a), _mm_sub_ps(b, a));
    __m128 three = _mm_set1_ps(3.0f), two = _mm_set1_ps(2.0f);

    t = _mm_max_ps(_mm_setzero_ps(), _mm_min_ps(t, _mm_set1_ps(1.0f)));
    return _mm_mul_ps(_mm_mul_ps(t, t), _mm_sub_ps(three, _mm_mul_ps(two, t)));
}

/* one group of four capsules, one sample point: returns the four smoothstep
 * masks and the projection parameter needed for the radii */
static inline __m128 dj_pack4(int k, float px, float py, __m128 *tt)
{
    __m128 vx = _mm_set1_ps(px), vy = _mm_set1_ps(py);
    __m128 x0 = _mm_loadu_ps(s_dj_x0 + k), y0 = _mm_loadu_ps(s_dj_y0 + k);
    __m128 x1 = _mm_loadu_ps(s_dj_x1 + k), y1 = _mm_loadu_ps(s_dj_y1 + k);
    /* dj_seg measures x with the 1.78 frame aspect on both the point and the
     * segment; the table holds the unexpanded x, so expand the segment here. */
    __m128 asp = _mm_set1_ps(1.78f);

    x0 = _mm_mul_ps(x0, asp);
    x1 = _mm_mul_ps(x1, asp);
    __m128 dx = _mm_sub_ps(x1, x0), dy = _mm_sub_ps(y1, y0);
    __m128 len = _mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy));
    __m128 t = _mm_div_ps(_mm_add_ps(_mm_mul_ps(_mm_sub_ps(vx, x0), dx),
                                     _mm_mul_ps(_mm_sub_ps(vy, y0), dy)), len);
    __m128 qx, qy, d;

    t = _mm_max_ps(_mm_setzero_ps(), _mm_min_ps(t, _mm_set1_ps(1.0f)));
    qx = _mm_sub_ps(vx, _mm_add_ps(x0, _mm_mul_ps(t, dx)));
    qy = _mm_sub_ps(vy, _mm_add_ps(y0, _mm_mul_ps(t, dy)));
    d = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(qx, qx), _mm_mul_ps(qy, qy)));
    *tt = t;
    return d;
}
#endif

static void dj_mask2(float fx, float fy, float hy, float up, float booth_top,
                     float *mp, float *mrp)
{
    float sc = (booth_top - hy) / 0.173f;
    float g = 0.0022f * sc;
    float gx = fx + 0.0022f, gy = fy + 0.0022f;
    int bm, bmr;
    float m = 0.0f, mr = 0.0f;

    bm = !(fx < 0.5f - 0.075f * sc - 0.003f ||
           fx > 0.5f + 0.075f * sc + 0.003f ||
           fy < hy - 0.06f * sc || fy > booth_top);
    bmr = !(gx < 0.5f - 0.075f * sc - 0.003f ||
            gx > 0.5f + 0.075f * sc + 0.003f ||
            gy < hy - 0.06f * sc || gy > booth_top);
    if (!bm && !bmr) {
        *mp = *mrp = 0.0f;
        return;
    }
    if (s_dj_serial != s_frame_serial)
        dj_build(hy, up, booth_top);
#if defined(__SSE2__)
    {
        __m128 gvec = _mm_set1_ps(g);
        __m128 five = _mm_set1_ps(0.005f);
        int k;

        for (k = 0; k < 16; k += 4) {
            __m128 t, d, r0, r1, rr, s;
            float out[4];
            int j;

            r0 = _mm_loadu_ps(s_dj_r0 + k);
            r1 = _mm_loadu_ps(s_dj_r1 + k);

            d = dj_pack4(k, fx * 1.78f, fy, &t);
            rr = _mm_add_ps(r0, _mm_mul_ps(_mm_sub_ps(r1, r0), t));
            s = dj_sstep4(rr, _mm_sub_ps(rr, five), d);
            _mm_storeu_ps(out, s);
            for (j = 0; j < 4 && k + j < 14; j++)
                m = fmaxf(m, out[j]);

            d = dj_pack4(k, gx * 1.78f, gy, &t);
            rr = _mm_add_ps(_mm_add_ps(r0, _mm_mul_ps(_mm_sub_ps(r1, r0), t)),
                            gvec);
            s = dj_sstep4(rr, _mm_sub_ps(rr, five), d);
            _mm_storeu_ps(out, s);
            for (j = 0; j < 4 && k + j < 14; j++)
                mr = fmaxf(mr, out[j]);
        }
    }
#else
    m = dj_mask(fx, fy, hy, up, 0.0f, booth_top);
    mr = dj_mask(gx, gy, hy, up, 0.0022f, booth_top);
#endif
    *mp = bm ? m : 0.0f;
    *mrp = bmr ? mr : 0.0f;
}

/* ---- the crowd -----------------------------------------------------------
 * Twenty figures on three depths, from behind: head, neck, a body that tapers
 * from the shoulders, two arms up, and a glow stick in half their hands. The
 * old crowd was twelve heads and blobs, which is a row of stones. The sway is a
 * function of t, so the geometry is built once per frame and then tested per
 * pixel with a box reject per figure.
 */
typedef struct {
    float cx, gy, h, hy, ph;
    int   row;
} CrowdFig;

static CrowdFig s_crowd[20];
static float s_crowd_t = -1e9f;

static void crowd_build(float t, float lvl)
{
    int i;

    if (t == s_crowd_t)
        return;
    s_crowd_t = t;
    for (i = 0; i < 20; i++) {
        int row = i % 3;
        /* the crowd stands on the floor beyond the desk, so its feet are just
         * above the deck's top edge (0.815) rather than behind it */
        float gy = row == 0 ? 0.786f : (row == 1 ? 0.797f : 0.808f);
        float h  = row == 0 ? 0.082f : (row == 1 ? 0.096f : 0.112f);
        float ph = hashf(i * 13 + 3) * 6.283f;
        /* three clumps and the gaps between them, so the crowd reads as a mass
         * that has formed where people could get near the rail, not as a fence
         * with a post every hand's width */
        float clump = (float)(i % 3) * 0.34f + 0.14f;
        float j     = (float)(i / 3) - 3.0f;
        float cx    = clump + j * 0.047f + 0.030f * (hashf(i * 7 + 1) - 0.5f);
        float bob = 0.005f * sinf(t * 2.1f + ph) * (0.4f + 0.6f * lvl);

        s_crowd[i].cx = cx;
        s_crowd[i].gy = gy;
        s_crowd[i].h = h;
        s_crowd[i].hy = gy - 0.86f * h + bob;
        s_crowd[i].ph = ph;
        s_crowd[i].row = row;
    }
}

/* a segment with a width proportional to the figure's size, so a fifty-pixel
 * person has a one-pixel edge instead of the ten-pixel blur a world-unit
 * falloff would give at this scale */
static float crowd_seg(float fx, float fy, float x0, float y0, float x1, float y1,
                       float r0, float r1)
{
    float px = fx * 1.78f, py = fy;
    float ax = x0 * 1.78f, ay = y0, bx = x1 * 1.78f, by = y1;
    float dx = bx - ax, dy = by - ay;
    float len = dx * dx + dy * dy;
    float tt = len > 1e-9f ? ((px - ax) * dx + (py - ay) * dy) / len : 0.0f;
    float rr;

    if (tt < 0.0f) tt = 0.0f;
    if (tt > 1.0f) tt = 1.0f;
    dx = px - (ax + tt * dx);
    dy = py - (ay + tt * dy);
    rr = r0 + (r1 - r0) * tt;
    return sstep(rr, rr * 0.72f, sqrtf(dx * dx + dy * dy));
}

static float crowd_at(float fx, float fy, float t, float lvl, float *rim, float *shade)
{
    float m = 0.0f, r = 0.0f, sh = 0.0f;
    int i;

    crowd_build(t, lvl);
    for (i = 0; i < 20; i++) {
        const CrowdFig *f = &s_crowd[i];
        float h = f->h;
        float top = f->hy - 0.33f * h;
        float bot = f->gy + 0.05f * h;
        float hw = 0.226f * h;
        float fm = 0.0f, up;

        if (fx < f->cx - hw || fx > f->cx + hw || fy < top || fy > bot)
            continue;
        /* head, neck, a torso, two legs with feet, and arms that are either
         * both up or one up and one hanging - the shapes people actually hold
         * at a rail. The old figure stopped at the shoulders and had two
         * sticks, which is why the crowd read as black lollipops. */
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx, f->hy - 0.020f * h,
                                 f->cx, f->hy + 0.055f * h, 0.085f * h, 0.075f * h));
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx, f->hy + 0.060f * h,
                                 f->cx, f->hy + 0.110f * h, 0.042f * h, 0.048f * h));
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx, f->hy + 0.115f * h,
                                 f->cx, f->hy + 0.470f * h, 0.150f * h, 0.108f * h));
        /* legs: hip to ground, a little apart, each with a foot turned out */
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx - 0.050f * h, f->hy + 0.455f * h,
                                 f->cx - 0.072f * h, f->gy - 0.020f * h,
                                 0.058f * h, 0.036f * h));
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx + 0.050f * h, f->hy + 0.455f * h,
                                 f->cx + 0.074f * h, f->gy - 0.020f * h,
                                 0.058f * h, 0.036f * h));
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx - 0.072f * h, f->gy - 0.014f * h,
                                 f->cx - 0.030f * h, f->gy - 0.010f * h,
                                 0.026f * h, 0.022f * h));
        fm = fmaxf(fm, crowd_seg(fx, fy, f->cx + 0.074f * h, f->gy - 0.014f * h,
                                 f->cx + 0.032f * h, f->gy - 0.010f * h,
                                 0.026f * h, 0.022f * h));
        /* arms: three figures in four have both up, the fourth has one up and
         * one hanging, so the mass is not a chorus line */
        if ((i & 3) == 2) {
            fm = fmaxf(fm, crowd_seg(fx, fy, f->cx + 0.125f * h, f->hy + 0.150f * h,
                                     f->cx + 0.195f * h, f->hy - 0.215f * h,
                                     0.048f * h, 0.038f * h));
            fm = fmaxf(fm, crowd_seg(fx, fy, f->cx - 0.125f * h, f->hy + 0.150f * h,
                                     f->cx - 0.170f * h, f->hy + 0.300f * h,
                                     0.048f * h, 0.040f * h));
            fm = fmaxf(fm, crowd_seg(fx, fy, f->cx - 0.170f * h, f->hy + 0.300f * h,
                                     f->cx - 0.150f * h, f->hy + 0.430f * h,
                                     0.040f * h, 0.034f * h));
        } else {
            fm = fmaxf(fm, crowd_seg(fx, fy, f->cx - 0.125f * h, f->hy + 0.150f * h,
                                     f->cx - 0.195f * h, f->hy - 0.215f * h,
                                     0.048f * h, 0.038f * h));
            fm = fmaxf(fm, crowd_seg(fx, fy, f->cx + 0.125f * h, f->hy + 0.150f * h,
                                     f->cx + 0.195f * h, f->hy - 0.215f * h,
                                     0.048f * h, 0.038f * h));
        }
        if (fm > m)
            m = fm;
        up = clamp01((f->hy + 0.02f * h - fy) / (0.09f * h));
        if (fm * up > r) {
            r = fm * up;
            /* the top of a body in a backlit room is not black: the wall's
             * light wraps over the head and shoulders. Farther rows sit in
             * more haze, so they are lifted more. */
            sh = fm * (0.25f + 0.75f * up) * (1.0f - 0.45f * (float)f->row);
        }
    }
    *rim = r;
    if (shade)
        *shade = sh;
    return m;
}

static float crowd_sticks(float fx, float fy, float b1, float b3)
{
    float g = 0.0f;
    int i;

    for (i = 0; i < 20; i++) {
        const CrowdFig *f = &s_crowd[i];
        float h = f->h;
        float hx, hy2, len;

        if (!(i & 1))
            continue;
        hx = f->cx + 0.195f * h;
        hy2 = f->hy - 0.215f * h;
        if (fx < hx - 0.06f || fx > hx + 0.06f || fy < hy2 - 0.22f * h || fy > hy2 + 0.02f)
            continue;
        len = (0.09f + 0.06f * b1) * h;
        g = fmaxf(g, crowd_seg(fx, fy, hx, hy2, hx + 0.020f * h, hy2 - len,
                               0.016f * h, 0.014f * h) * (0.45f + 0.55f * b3));
    }
    return g;
}

/* The five lasers, as a field. The wall samples this as well as the air, so
 * the glass carries the beams that cross in front of it instead of sitting
 * behind them as wallpaper.
 *
 * The rig and the landing point depend on t and on the beam index alone, so
 * they are built once a frame. They used to be evaluated on every pixel - five
 * sinf, five fast_cos and five sinf per pixel, thirty transcendentals for a
 * room - which is the sort of cost that makes a reflection too expensive to
 * draw. */
/* The beam rig, in separate arrays: four of the five lasers are evaluated in
 * one SSE2 register, and a struct of four floats per beam would have to be
 * gathered first. */
static float s_beam_ox[5], s_beam_oy[5], s_beam_ex[5], s_beam_ey[5];
static float s_beam_t = -1e9f;

static void beam_build(float t)
{
    int i;

    if (t == s_beam_t)
        return;
    s_beam_t = t;
    for (i = 0; i < 5; i++) {
        float ang = -0.62f + 0.31f * (float)i + 0.26f * sinf(t * 0.9f + (float)i);
        float ox = 0.5f + 0.24f * sinf(t * 0.31f + (float)i * 1.7f);

        s_beam_ox[i] = ox;
        s_beam_oy[i] = 0.30f;
        s_beam_ex[i] = ox + fast_cos(ang) * 0.85f;
        s_beam_ey[i] = 0.30f + 0.42f + 0.30f * sinf(ang) * sinf(ang);
    }
}

/* One beam's weight, the same arithmetic the four-lane path uses. */
static inline float rave_beam_k(float fx, float fy, int i,
                                float nf, float puls, float fall)
{
    float dd = seg_dist(fx, fy, s_beam_ox[i], s_beam_oy[i],
                        s_beam_ex[i], s_beam_ey[i]);
    /* One division instead of three. core = 1/q1^2, shaft = nf/q2^2, and
     * (core + 0.55 shaft) / (1 + 1.6 core) multiplies through to
     * (q2^2 + 0.55 nf q1^2) / (q2^2 (q1^2 + 1.6)). 1400, not 620: at 620 the
     * body of every beam was wide enough to put a sixth of the frame above 160
     * and the room read as fog with a line in it. A beam needs an edge, or the
     * glass has nothing to reflect. */
    float q1 = 1.0f + 26000.0f * dd * dd;
    float q2 = 1.0f + 1400.0f * dd * dd;
    float q1s = q1 * q1, q2s = q2 * q2;

    return (q2s + 0.55f * nf * q1s) / (q2s * (q1s + 1.6f)) * puls * fall;
}

static inline void rave_beam_add(int i, float k, float *br, float *bg, float *bb)
{
    if (i % 2) {
        *br += 0.16f * k; *bg += 0.80f * k; *bb += 0.26f * k;
    } else {
        *br += 0.72f * k; *bg += 0.16f * k; *bb += 0.78f * k;
    }
}

static void rave_beam_at(float fx, float fy, float t, float beat,
                         float *br, float *bg, float *bb)
{
    float shaftnoise = vnoise(fx * 5.0f + t * 0.04f, fy * 5.0f);
    float nf = 0.45f + 0.55f * shaftnoise;
    float puls = (0.55f + 0.75f * beat) * 0.90f;
    float fall = sstep(0.02f, 0.30f, fy);
    int i;

    *br = *bg = *bb = 0.0f;
    if (fy <= 0.02f)
        return;                     /* fall is exactly zero above the rig */
    beam_build(t);
#if defined(__SSE2__)
    {
        __m128 vfx = _mm_set1_ps(fx), vfy = _mm_set1_ps(fy);
        __m128 ox = _mm_loadu_ps(s_beam_ox), oy = _mm_loadu_ps(s_beam_oy);
        __m128 ex = _mm_loadu_ps(s_beam_ex), ey = _mm_loadu_ps(s_beam_ey);
        __m128 dx = _mm_sub_ps(ex, ox), dy = _mm_sub_ps(ey, oy);
        __m128 len = _mm_add_ps(_mm_mul_ps(dx, dx), _mm_mul_ps(dy, dy));
        __m128 gx = _mm_sub_ps(vfx, ox), gy = _mm_sub_ps(vfy, oy);
        __m128 tt = _mm_div_ps(_mm_add_ps(_mm_mul_ps(gx, dx),
                                          _mm_mul_ps(gy, dy)), len);
        __m128 one = _mm_set1_ps(1.0f);
        __m128 qx, qy, dd, q1, q2, q1s, q2s, num, den, k;
        float kk[4];

        tt = _mm_max_ps(_mm_setzero_ps(), _mm_min_ps(tt, one));
        qx = _mm_sub_ps(vfx, _mm_add_ps(ox, _mm_mul_ps(tt, dx)));
        qy = _mm_sub_ps(vfy, _mm_add_ps(oy, _mm_mul_ps(tt, dy)));
        dd = _mm_sqrt_ps(_mm_add_ps(_mm_mul_ps(qx, qx), _mm_mul_ps(qy, qy)));
        q1 = _mm_add_ps(one, _mm_mul_ps(_mm_mul_ps(
                            _mm_set1_ps(26000.0f), dd), dd));
        q2 = _mm_add_ps(one, _mm_mul_ps(_mm_mul_ps(
                            _mm_set1_ps(1400.0f), dd), dd));
        q1s = _mm_mul_ps(q1, q1);
        q2s = _mm_mul_ps(q2, q2);
        num = _mm_add_ps(q2s, _mm_mul_ps(_mm_set1_ps(0.55f * nf), q1s));
        den = _mm_mul_ps(q2s, _mm_add_ps(q1s, _mm_set1_ps(1.6f)));
        k = _mm_mul_ps(_mm_mul_ps(_mm_div_ps(num, den),
                                  _mm_set1_ps(puls)), _mm_set1_ps(fall));
        _mm_storeu_ps(kk, k);
        for (i = 0; i < 4; i++)
            rave_beam_add(i, kk[i], br, bg, bb);
    }
    i = 4;
#else
    for (i = 0; i < 5; i++)
        rave_beam_add(i, rave_beam_k(fx, fy, i, nf, puls, fall), br, bg, bb);
#endif
#if defined(__SSE2__)
    rave_beam_add(i, rave_beam_k(fx, fy, i, nf, puls, fall), br, bg, bb);
#endif
}

/* The wall's grain is a function of the pixel alone, not of time: the same
 * fbm2(fx*11, fy*11) is evaluated on every frame at every pixel. It is built
 * once per canvas and read back, which removes eight hashes a pixel from the
 * wall without moving a value. */
static float *s_rave_grain;
static float *s_rave_halo;
static float *s_rave_spec;
static float *s_rave_bfx;
static float  s_rave_brick[21 * 15];
static int    s_rave_gw, s_rave_gh;
static unsigned s_rave_band_serial;

static void rave_fields_build(const LookAudio *a)
{
    const float cols = 20.0f, rows = 15.0f;
    int x, y;

    if (s_rave_gw == s_frame_w && s_rave_gh == s_frame_h &&
        s_rave_band_serial == s_frame_serial)
        return;
    if (s_rave_gw != s_frame_w || s_rave_gh != s_frame_h) {
        size_t n = (size_t)s_frame_w * (size_t)s_frame_h;

        free(s_rave_grain); free(s_rave_halo);
        free(s_rave_spec);  free(s_rave_bfx);
        s_rave_grain = (float *)malloc(sizeof(float) * n);
        s_rave_halo  = (float *)malloc(sizeof(float) * n);
        s_rave_spec  = (float *)malloc(sizeof(float) * n);
        s_rave_bfx   = (float *)malloc(sizeof(float) * (size_t)s_frame_w);
        if (!s_rave_grain || !s_rave_halo || !s_rave_spec || !s_rave_bfx) {
            free(s_rave_grain); free(s_rave_halo);
            free(s_rave_spec);  free(s_rave_bfx);
            s_rave_grain = s_rave_halo = s_rave_spec = s_rave_bfx = NULL;
            s_rave_gw = s_rave_gh = 0;
            return;
        }
        s_rave_gw = s_frame_w;
        s_rave_gh = s_frame_h;
        for (y = 0; y < 15; y++)
            for (x = 0; x < 21; x++)
                s_rave_brick[y * 21 + x] = hashf(x * 37 + y * 91);
        for (y = 0; y < s_frame_h; y++) {
            float fy = ((float)y + 0.5f) / (float)s_frame_h;

            /* the brick grid: running bond, one half-brick offset per course */
            {
                float ry = fy * rows;
                int   iy = (int)ry;
                float fv = ry - (float)iy;
                float shift = (iy & 1) ? 0.5f : 0.0f;

                for (x = 0; x < s_frame_w; x++) {
                    float fx = ((float)x + 0.5f) / (float)s_frame_w;
                    float rx = fx * cols + shift;
                    int   ix = (int)rx;
                    float fu = rx - (float)ix;
                    float hx = fx - 0.5f, hy = fy - 0.34f;
                    size_t i = (size_t)y * (size_t)s_frame_w + (size_t)x;

                    s_rave_grain[i] = fbm2(fx * 11.0f, fy * 11.0f);
                    s_rave_halo[i] = expf(-(hx * hx / 0.30f +
                                            hy * hy / 0.22f));
                    s_rave_spec[i] = expf(-fabsf((fu * 0.78f + fv * 0.56f) -
                                                 0.16f) / 0.14f);
                }
            }
        }
    }
    for (x = 0; x < s_frame_w; x++) {
        float fx = ((float)x + 0.5f) / (float)s_frame_w;

        s_rave_bfx[x] = band_lerp(a->band, clamp01(fx));
    }
    s_rave_band_serial = s_frame_serial;
}

/* RAVE DJ - the booth from behind: an LED wall throwing colour into the haze,
 * five lasers over the crowd, and the DJ working inside it. */
static void scene_rave(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b)
{
    float t = a->t;
    float grain;
    float strobe = a->beat > 0.74f ? (a->beat - 0.74f) * 1.5f : 0.0f;
    float booth_top = 0.815f;

    rave_fields_build(a);

    /* where the booth stands, its cabinet assigns every channel, so the wall
     * behind it is never seen. The test is the booth's own condition, computed
     * from the same expressions, so this cannot skip a pixel the booth leaves. */
    {
        float bt = clamp01((fy - booth_top) / (0.985f - booth_top));
        float bh = 0.185f + 0.055f * bt;

        if (fy > booth_top && fabsf(fx - 0.5f) < bh) {
            /* the cabinet below overwrites every channel here */
        } else
    /* the wall: a glass-brick face lit from behind by the LED panel. The
     * bricks are set in running bond - every other course offset by half a
     * brick, which is what stops a wall reading as graph paper - and each one
     * is a pane with its own tint, its own dust and its own lens: the light
     * comes through the middle of the brick and the bevel darkens toward the
     * joint.
     *
     * The panel's light has a silhouette, and that is the thing the old wall
     * was missing. A field of equally lit tiles has no shape, so it read as
     * wallpaper no matter how each tile was drawn: the glass is dark above the
     * crest and bright below it, and the crest follows the audio across the
     * width. The mortar is a dark line with the panel bleeding through it where
     * the wall is lit, and the beams that cross the room are carried across the
     * glass, bent by one brick and straight through the next. */
    {
        const float cols = 20.0f, rows = 15.0f;
        float ry = fy * rows;
        int   iy = (int)ry;
        float fv = ry - (float)iy;
        float shift = (iy & 1) ? 0.5f : 0.0f;
        float rx = fx * cols + shift;
        int   ix = (int)rx;
        float fu = rx - (float)ix;
        float edge = fminf(fminf(fu, 1.0f - fu), fminf(fv, 1.0f - fv));
        /* a pane of clear glass, then four percent of mortar */
        float body = sstep(0.014f, 0.042f, edge);
        int   col = (int)(fx * (float)s_frame_w);
        float bfx = s_rave_bfx ? s_rave_bfx[col] : 0.0f;
        float hue = (float)ix / cols;
        float crest = 0.54f - 0.24f * bfx;
        float lit = sstep(crest - 0.012f, crest + 0.055f, fy);
        float crestline = expf(-fabsf(fy - crest) / 0.009f) *
                          (0.35f + 0.65f * bfx);
        /* the wall stops at the floor. It stays lit to 0.72 so the crowd has
         * light behind its heads, then falls to nothing at 0.80 - and above
         * 0.80 this is exactly zero. */
        float floorfade = sstep(0.80f, 0.72f, fy);
        /* the air in front of the glass drifts, so the light is not printed */
        float air = 0.89f;

        if (fy < 0.80f)
            air = 0.78f + 0.22f * vnoise(fx * 3.1f + t * 0.06f, fy * 3.1f);
        int   gx = (int)(fx * (float)s_frame_w);
        int   gy = (int)(fy * (float)s_frame_h);
        size_t gi = (size_t)gy * (size_t)s_frame_w + (size_t)gx;

        grain = s_rave_grain ? s_rave_grain[gi] : 0.0f;
        float brick = (0.55f + 0.90f * s_rave_brick[iy * 21 + ix]) *
                      (0.74f + 0.26f * grain);
        /* a pane is a rectangle with a bevel on all four edges and a flat
         * interior, tilted so its top edge carries more light than its
         * bottom. A broad radial falloff is what makes glass read as a
         * bathroom tile, however round its corners are. */
        float lens = (0.32f + 0.68f * sstep(0.0f, 0.17f, edge)) *
                     (0.80f + 0.20f * sstep(0.0f, 0.90f, 1.0f - fv));
        float spec = s_rave_spec ? s_rave_spec[gi] : 0.0f;
        /* the light is hottest just under the crest and falls down the wall */
        /* the panel is hottest right of centre, where the comp's bright mass
         * is: an evenly bright wall has no focal point to look at */
        float focus = 1.12f - 0.36f * sstep(0.0f, 0.34f, fabsf(fx - 0.68f));
        float glow = (0.10f + 0.90f * bfx) * brick * lit * air * floorfade * focus *
                     (0.72f + 0.58f * expf(-fmaxf(0.0f, fy - crest) / 0.16f));

        *r = 0.005f + 0.006f * grain;
        *g = 0.005f + 0.005f * grain;
        *b = 0.010f + 0.009f * grain;
        /* glass above the crest is still glass, just unlit: it has to keep
         * enough of the room in it to read as a wall and not as a void */
        *r += 0.026f * body * lens;
        *g += 0.022f * body * lens;
        *b += 0.040f * body * lens;
        /* the light behind the glass, shaped by the pane's own lens. Blue
         * violet on the left to blue on the right: the wall's own colour is
         * what separates it from the magenta beams in front of it, and one
         * magenta room is a room with no depth in it. */
        *r += (0.34f - 0.22f * hue) * glow * lens * 0.64f;
        *g += (0.09f + 0.15f * hue) * glow * lens * 0.64f;
        *b += (0.50f + 0.36f * hue) * glow * lens * 0.64f;
        /* the specular: the room's own light caught on the face of the glass,
         * one soft diagonal per brick rather than a blob in the middle */
        *r += 0.20f * glow * spec * 0.18f;
        *g += 0.22f * glow * spec * 0.18f;
        *b += 0.34f * glow * spec * 0.18f;
        /* the crest of the panel: the hottest line on an LED wall is white,
         * and it is what tells the eye where the light is coming from */
        *r += 0.30f * crestline * (0.45f + 0.55f * lens);
        *g += 0.36f * crestline * (0.45f + 0.55f * lens);
        *b += 0.44f * crestline * (0.45f + 0.55f * lens);
        /* the mortar: a dark line between panes, with the panel bleeding
         * through it where the wall is lit. Adding light here alone is what
         * made the joints read as grout. */
        {
            float gap = 1.0f - body;
            float bleed = gap * (0.10f + 0.90f * lit) *
                          (0.20f + 0.80f * bfx) * 0.20f;

            *r += (0.26f - 0.14f * hue) * bleed;
            *g += (0.06f + 0.08f * hue) * bleed;
            *b += (0.34f + 0.30f * hue) * bleed;
            *r *= 1.0f - 0.34f * gap;
            *g *= 1.0f - 0.34f * gap;
            *b *= 1.0f - 0.34f * gap;
        }
        /* the beams reflected across the glass. A pane is a lens, so the beam
         * is sampled where that brick would bend it and the reflection breaks
         * at every joint instead of lying on the wall as a decal. The whole
         * term carries `floorfade`, which is exactly zero from 0.80 down, so
         * skipping the lower frame cannot change a pixel. */
        if (fy < 0.80f) {
            float br, bg, bb;
            float k = (0.25f + 0.75f * lit) * (0.30f + 0.70f * body) * floorfade;

            /* a third of a brick in each direction: enough that the beam
             * steps at every joint and reads as several panes each reflecting
             * the room, rather than one wash with a grid over it */
            rave_beam_at(fx + 0.030f * (fu - 0.5f) * body,
                         fy + 0.045f * (fv - 0.5f) * body,
                         t, a->beat, &br, &bg, &bb);
            *r += br * k * 0.55f;
            *g += bg * k * 0.55f;
            *b += bb * k * 0.55f;
        }
        /* the panel's own halo into the room */
        {
            float halo = s_rave_halo ? s_rave_halo[gi] : 0.0f;

            *r += 0.06f * halo * (0.5f + 0.5f * a->level);
            *g += 0.02f * halo * (0.5f + 0.5f * a->level);
            *b += 0.10f * halo * (0.5f + 0.5f * a->level);
        }
    }
    }
    /* the strobe */
    *r += 0.12f * strobe; *g += 0.12f * strobe; *b += 0.14f * strobe;

    /* haze, thickest near the light */
    {
        float hz = fbm2(fx * 4.5f + t * 0.05f, fy * 4.5f);
        float k = 0.55f + 0.45f * hz;

        *r += 0.030f * k; *g += 0.026f * k; *b += 0.050f * k;
    }

    /* the crowd: twenty figures on three depths, from behind - head, shoulders,
     * a torso, two legs with feet, two arms thrown up or one up and one
     * hanging, and a glow stick in half their hands. They stand on the floor
     * beyond the desk, and they are drawn before the DJ because he is between
     * them and the camera: their sticks used to paint over his arms.
     *
     * Guarded by height, exactly. The highest point any figure can reach is the
     * tip of the tallest glow stick at band[1] = 1: it hangs from the raised
     * hand at hy - 0.215h and is (0.09 + 0.06)h long with a 0.016h radius, so
     * its tip is hy - 0.381h = gy - 1.241h. The near row (gy 0.808, h 0.112)
     * is the tallest at 0.669, less the 0.005 bob, i.e. 0.664, so no pixel
     * above 0.655 can be inside the crowd. */
    if (fy > 0.655f) { /* guard:exact */
        float cr = 0.0f, cs = 0.0f;
        float cm = crowd_at(fx, fy, t, a->level, &cr, &cs);

        if (cm > 0.004f) {
            /* the body is near-black at the bottom and lifts toward the
             * shoulders, where the panel's light wraps over them */
            *r = *r * (1.0f - cm) + cm * (0.005f + 0.040f * cs);
            *g = *g * (1.0f - cm) + cm * (0.004f + 0.020f * cs);
            *b = *b * (1.0f - cm) + cm * (0.009f + 0.048f * cs);
            *r += 0.17f * cr; *g += 0.06f * cr; *b += 0.19f * cr;
        }
        /* glow sticks, additive, on the beat */
        {
            float gs = crowd_sticks(fx, fy, a->band[1], a->band[3]);

            *r += 0.20f * gs; *g += 0.55f * gs; *b += 0.18f * gs;
        }
    }

    /* the DJ, from behind: head with headphones, shoulders, both arms down to
     * the deck. He is backlit, so the silhouette is drawn twice - once at its
     * own size and once grown by a few pixels - and the difference is an
     * outline. Without that a near-black body on a near-black wall vanished
     * and only his head read. */
    {
        float bob = 0.006f * sinf(t * 1.9f) * a->level;
        float hy = 0.585f + bob;
        float up = 0.030f * a->beat;
        float m, mr, rim;

        dj_mask2(fx, fy, hy, up, booth_top, &m, &mr);
        rim = clamp01(mr - m);
        float cloth = 0.004f + 0.016f * sstep(booth_top, hy - 0.020f, fy);
        /* the panel is brightest to his right, so he is lit on one side. An
         * even outline all the way round is a sticker, not a rim light. */
        float side = 0.24f + 0.76f * sstep(0.40f, 0.62f, fx);

        rim *= sstep(0.80f, 0.62f, fy) * side;
        *r += 0.27f * rim; *g += 0.15f * rim; *b += 0.26f * rim;
        *r = *r * (1.0f - m) + m * (cloth + 0.004f);
        *g = *g * (1.0f - m) + m * (cloth * 0.85f);
        *b = *b * (1.0f - m) + m * (cloth * 1.35f + 0.004f);
        /* the jacket is cloth, not a hole: the panel wraps over the shoulders
         * and dies away down his back */
        {
            float sh = sstep(hy + 0.008f, hy + 0.085f, fy) *
                       (1.0f - 0.55f * sstep(hy + 0.09f, booth_top, fy));

            *r += m * 0.030f * sh * side;
            *g += m * 0.016f * sh * side;
            *b += m * 0.034f * sh * side;
        }
    }

    /* the booth: a desk with a slatted front, a lit top edge, two screens and
     * a mixer with knobs */
    {
        float top = booth_top, bot = 0.985f;
        float tt = clamp01((fy - top) / (bot - top));
        float half = 0.185f + 0.055f * tt;

        if (fy > top && fabsf(fx - 0.5f) < half) {
            float across = (fx - 0.5f) / half;

            if (fy < top + 0.052f) {
                /* the desk's top surface, seen from behind and above: it
                 * catches the panel and reads as a plane, not a stripe */
                float k = 1.0f - (fy - top) / 0.052f;
                /* the deck is dark brushed metal with one specular band near
                 * its back edge. It used to be a flat wash at 0.44 red, which
                 * made it the palest, flattest plane in the lower frame. */
                float sheen = expf(-fabsf(k - 0.84f) / 0.20f);
                float brush = fbm2(fx * 90.0f, fy * 9.0f);
                float surf = 0.008f + 0.070f * k + 0.150f * sheen + 0.014f * brush;

                *r = surf * 0.58f + 0.003f;
                *g = surf * 0.44f + 0.003f;
                *b = surf * 0.78f + 0.007f;
                /* two turntables and their tonearms, seen from behind at a
                 * steep angle: an ellipse, a lit rim, a spinning label */
                {
                    int s2;

                    for (s2 = 0; s2 < 2; s2++) {
                        /* the platters sit under the hands, not at the
                         * desk's corners: at 0.360/0.640 the DJ had to
                         * reach 0.141 of the frame width each side, which
                         * is 0.82 of his own height and reads as wings no
                         * matter how thin the arm is. */
                        float tx = s2 ? 0.585f : 0.415f;
                        float ty = top + 0.030f;
                        float qx = (fx - tx) / 0.062f;
                        float qy = (fy - ty) / 0.024f;
                        float q = qx * qx + qy * qy;

                        if (q < 1.30f) {
                            float rim = expf(-fabsf(q - 1.0f) / 0.09f);
                            float lab = expf(-(qx * qx + qy * qy) / 0.10f);
                            float rad = sqrtf(fmaxf(q, 0.0f));
                            /* grooves: without them a platter is an ellipse */
                            float groove = 0.5f + 0.5f * fast_cos(rad * 34.0f);
                            float spin = 0.5f + 0.5f * sinf(t * 2.4f + (float)s2 * 2.0f);
                            float disc = 0.010f + 0.026f * sstep(1.0f, 0.62f, q) *
                                         (0.62f + 0.38f * groove);

                            *r = disc * 0.82f;
                            *g = disc * 0.82f;
                            *b = disc * 1.12f;
                            *r += 0.26f * rim + 0.20f * lab * (0.4f + 0.6f * spin);
                            *g += 0.10f * rim + 0.09f * lab * (0.4f + 0.6f * spin);
                            *b += 0.30f * rim + 0.15f * lab * (0.4f + 0.6f * spin);
                        }
                        /* the tonearm, from the far edge to the label */
                        {
                            float d2 = seg_dist(fx, fy, tx + 0.030f, ty - 0.014f,
                                                tx + 0.006f, ty + 0.002f);

                            *r += 0.18f * expf(-d2 / 0.0025f);
                            *g += 0.19f * expf(-d2 / 0.0025f);
                            *b += 0.21f * expf(-d2 / 0.0025f);
                        }
                    }
                }
            } else {
                /* the near face of the booth. It was one flat slab with a
                 * single sine stripe on it, which is exactly what a placeholder
                 * looks like. It is now a ribbed grille in a rounded cabinet: a
                 * trim rail under the deck, the deck's light spilling down the
                 * first few centimetres, and a kick plate in shadow at the
                 * floor. `curve` is the cabinet's own roundness - without it
                 * every cabinet is a rectangle. */
                float curve = sqrtf(fmaxf(0.0f, 1.0f - across * across));
                float deep = clamp01((fy - top) / (bot - top));
                float ribw = 0.0125f;
                float q = (fx - 0.5f) / ribw;
                float rf = q - floorf(q);
                float rib = sstep(0.0f, 0.20f, rf) * sstep(1.0f, 0.80f, rf);
                float mouth = sstep(0.11f, 0.19f, deep) * sstep(1.00f, 0.90f, deep);
                /* a moulded rail: a lit lip over a shadow groove, which is the
                 * only thing that makes a cabinet read as built and not as a
                 * painted box */
                float lip = expf(-fabsf(deep - 0.062f) / 0.009f);
                float groove = expf(-fabsf(deep - 0.082f) / 0.010f);
                float kick = expf(-fabsf(deep - 0.930f) / 0.050f);
                float spill = expf(-deep / 0.11f) * curve;
                float shade = curve * mouth * (0.58f + 0.42f * rib);

                *r = 0.006f + shade * 0.26f;
                *g = 0.006f + shade * 0.09f;
                *b = 0.012f + shade * 0.26f;
                *r += 0.16f * spill;
                *g += 0.055f * spill;
                *b += 0.18f * spill;
                *r += 0.13f * lip * curve;
                *g += 0.075f * lip * curve;
                *b += 0.15f * lip * curve;
                *r *= 1.0f - 0.30f * groove * curve;
                *g *= 1.0f - 0.30f * groove * curve;
                *b *= 1.0f - 0.30f * groove * curve;
                /* the kick plate is the darkest thing in the booth, so the
                 * cabinet stands on the floor instead of floating */
                *r *= 1.0f - 0.60f * kick;
                *g *= 1.0f - 0.60f * kick;
                *b *= 1.0f - 0.55f * kick;
            }
            /* the top edge, catching the panel - a line, not a tube: the
             * first render had it at 0.34 and the desk read as a fluorescent
             * strip with a crowd behind it */
            {
                float edge = expf(-(fy - top) / 0.0035f);

                *r += 0.16f * edge; *g += 0.06f * edge; *b += 0.19f * edge;
            }
            /* the screens, tilted away, and the mixer between them */
            {
                float sy0 = top - 0.075f, sy1 = top + 0.005f;
                int s;

                for (s = 0; s < 2; s++) {
                    float sx = s ? 0.640f : 0.360f;
                    float hw = 0.070f - 0.010f * fabsf(fx - sx) / 0.070f;
                    float u = (fx - sx) / hw;
                    float v = (fy - sy0) / (sy1 - sy0);

                    if (fabsf(u) < 1.0f && v > 0.0f && v < 1.0f) {
                        float glow = (0.55f + 0.45f * sinf(v * 22.0f + t * 2.2f + (float)s)) *
                                     (0.35f + 0.65f * a->level);
                        float frame = expf(-fabsf(fabsf(u) - 1.0f) / 0.04f) +
                                      expf(-fabsf(v) / 0.03f) + expf(-fabsf(v - 1.0f) / 0.03f);

                        *r = 0.10f * glow + 0.10f * frame;
                        *g = 0.24f * glow + 0.08f * frame;
                        *b = 0.30f * glow + 0.06f * frame;
                    }
                }
                /* the mixer: a dark slab with rows of knobs */
                {
                    float mx = fabsf(fx - 0.5f);

                    if (mx < 0.070f && fy > top - 0.012f && fy < top + 0.004f) {
                        float row = floorf((fy - (top - 0.012f)) / 0.005f);
                        float col = floorf((fx - (0.5f - 0.070f)) / 0.0125f);
                        float dot = expf(-fabsf(fmodf((fx - (0.5f - 0.070f)) / 0.0125f, 1.0f) - 0.5f) / 0.12f);

                        *r = 0.014f; *g = 0.013f; *b = 0.020f;
                        if (row >= 0.0f && row < 3.0f && col >= 0.0f && col < 11.0f) {
                            *r += 0.22f * dot;
                            *g += 0.26f * dot;
                            *b += 0.30f * dot;
                        }
                    }
                }
            }
        }
    }

    /* five lasers from a rig above the booth, fanning down over the crowd.
     * They used to start at the deck, where their five additive cores stacked
     * to a clipped-white blob 255 on the DJ's hands - the brightest mass in a
     * frame whose comp puts its brightest at 188 in the upper right. The rig
     * is where the comp draws them from, and a beam that starts at the light
     * does not burn a hole in the subject. */
    {
        float br, bg, bb;

        rave_beam_at(fx, fy, t, a->beat, &br, &bg, &bb);
        *r += br; *g += bg; *b += bb;
    }

    /* a little dust in the beams, and the floor's wet sheen */
    {
        float k = mote(fx, fy, 16, 9, t, 0.010f, 31, 0.0055f);

        if (k > 0.0f) {
            *r += 0.14f * k; *g += 0.10f * k; *b += 0.18f * k;
        }
    }
    if (fy > 0.94f) {
        float v = (fy - 0.94f) / 0.06f;
        float sheen = (1.0f - v) * (0.5f + 0.5f * a->level);

        *r += 0.10f * sheen; *g += 0.03f * sheen; *b += 0.14f * sheen;
    }
}

/* TESSERACT - a glass hypercube hung on a cable in a dark exhibition hall: its
 * edges are lit from inside, the polished floor carries its reflection, two warm
 * strips lit the back wall, and the room itself is lit only by the cube.
 *
 * The edges are rasterized once into an additive layer and then read twice -
 * sharp for the edge, blurred for the glow - instead of testing all thirty-two
 * segments against every pixel of the frame. That per-pixel test was this look's
 * whole cost: 240 ms at 640x360, six times the dancers. */

static float *s_tx;             /* the edge layer, three floats a pixel */
static float *s_txb;            /* its blur: a temporary plane and the result */
static int    s_txw, s_txh;

static float *tx_alloc(int w, int h)
{
    if (s_tx && s_txw == w && s_txh == h)
        return s_tx;
    free(s_tx);
    free(s_txb);
    s_tx = (float *)malloc(sizeof(float) * (size_t)w * (size_t)h * 3u);
    s_txb = (float *)malloc(sizeof(float) * (size_t)w * (size_t)h * 3u * 2u);
    s_txw = s_tx ? w : 0;
    s_txh = s_tx ? h : 0;
    return s_tx;
}

/* one antialiased deposit, split over the four pixels it lands between */
static void tx_dep(float *lay, int w, int h, float px, float py,
                   float cr, float cg, float cb)
{
    int ix = (int)floorf(px), iy = (int)floorf(py);
    float ax = px - (float)ix, ay = py - (float)iy;
    int i, j;

    for (j = 0; j < 2; j++) {
        int yy = iy + j;
        float wy = j ? ay : 1.0f - ay;

        if (yy < 0 || yy >= h || wy <= 0.0f)
            continue;
        for (i = 0; i < 2; i++) {
            int xx = ix + i;
            float wgt = wy * (i ? ax : 1.0f - ax);
            float *q;

            if (xx < 0 || xx >= w || wgt <= 0.0f)
                continue;
            q = lay + ((size_t)yy * (size_t)w + (size_t)xx) * 3u;
            q[0] += cr * wgt;
            q[1] += cg * wgt;
            q[2] += cb * wgt;
        }
    }
}

/* a separable box blur over the layer: the halo the edges throw into the air */
static void tx_blur(const float *in, float *tmp, float *out, int w, int h, int r)
{
    float inv = 1.0f / (float)(2 * r + 1);
    int x, y, c, i;

    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            float a0 = 0.0f, a1 = 0.0f, a2 = 0.0f;

            for (i = -r; i <= r; i++) {
                int xx = x + i;

                if (xx < 0)
                    xx = 0;
                if (xx >= w)
                    xx = w - 1;
                {
                    const float *p = in + ((size_t)y * (size_t)w + (size_t)xx) * 3u;

                    a0 += p[0]; a1 += p[1]; a2 += p[2];
                }
            }
            {
                float *q = tmp + ((size_t)y * (size_t)w + (size_t)x) * 3u;

                q[0] = a0 * inv; q[1] = a1 * inv; q[2] = a2 * inv;
            }
        }
    }
    for (c = 0; c < 3; c++) {
        for (x = 0; x < w; x++) {
            for (y = 0; y < h; y++) {
                float a = 0.0f;

                for (i = -r; i <= r; i++) {
                    int yy = y + i;

                    if (yy < 0)
                        yy = 0;
                    if (yy >= h)
                        yy = h - 1;
                    a += tmp[((size_t)yy * (size_t)w + (size_t)x) * 3u + (size_t)c];
                }
                out[((size_t)y * (size_t)w + (size_t)x) * 3u + (size_t)c] = a * inv;
            }
        }
    }
}

/* a flat triangle, added into a layer: the panes of the hypercube. The solid
 * was a bare wireframe - which the visualiser rules ban outright - so its faces
 * are filled here as glass: dim, cool, brighter the nearer they are. */
static void tx_tri(float *lay, int w, int h, const float a[2], const float b[2],
                   const float c[2], float cr, float cg, float cb)
{
    float ax = a[0] * (float)w, ay = a[1] * (float)h;
    float bx = b[0] * (float)w, by = b[1] * (float)h;
    float cx = c[0] * (float)w, cy = c[1] * (float)h;
    float area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
    int x0, x1, y0, y1, x, y;

    if (fabsf(area) < 1e-6f)
        return;
    if (area < 0.0f) {
        float t;

        t = bx; bx = cx; cx = t;
        t = by; by = cy; cy = t;
        area = -area;
    }
    x0 = (int)floorf(fminf(ax, fminf(bx, cx)));
    x1 = (int)ceilf(fmaxf(ax, fmaxf(bx, cx)));
    y0 = (int)floorf(fminf(ay, fminf(by, cy)));
    y1 = (int)ceilf(fmaxf(ay, fmaxf(by, cy)));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > w - 1) x1 = w - 1;
    if (y1 > h - 1) y1 = h - 1;
    for (y = y0; y <= y1; y++) {
        float py = (float)y + 0.5f;

        for (x = x0; x <= x1; x++) {
            float px = (float)x + 0.5f;
            float e0 = (cx - bx) * (py - by) - (cy - by) * (px - bx);
            float e1 = (ax - cx) * (py - cy) - (ay - cy) * (px - cx);
            float e2 = (bx - ax) * (py - ay) - (by - ay) * (px - ax);

            if (e0 < 0.0f || e1 < 0.0f || e2 < 0.0f)
                continue;
            {
                float *q = lay + ((size_t)y * (size_t)w + (size_t)x) * 3u;

                q[0] += cr; q[1] += cg; q[2] += cb;
            }
        }
    }
}

uint32_t *look_tesseract_render(int w, int h, const LookAudio *a)
{
    uint32_t *buf = buf_get(w, h);
    float *lay, *tmp, *glo;
    float pts[16][2], depth[16];
    float cw, sw, cy, sy;
    const float yh = 0.742f;              /* the horizon: floor starts here */
    const float cx = 0.500f, cyc = 0.418f;
    int i, j, x, y;

    if (!buf)
        return NULL;
    /* the cosine table first, then the angles: read the angles before the table
     * is built and all four come back zero, which collapses the solid to a
     * single point at the centre of the frame */
    lut_build();
    cw = fast_cos(a->t * 0.45f);
    sw = fast_cos(a->t * 0.45f + 1.5708f);
    cy = fast_cos(a->t * 0.27f + 0.7f);
    sy = fast_cos(a->t * 0.27f + 2.27f);
    lay = tx_alloc(w, h);
    if (!lay)
        return buf;
    tmp = s_txb;
    glo = s_txb + (size_t)w * (size_t)h * 3u;

    /* project the sixteen corners of the hypercube */
    for (i = 0; i < 16; i++) {
        float px = (i & 1) ? 1.0f : -1.0f;
        float py = (i & 2) ? 1.0f : -1.0f;
        float pz = (i & 4) ? 1.0f : -1.0f;
        float pw = (i & 8) ? 1.0f : -1.0f;
        float X = px * cw - pw * sw;
        float W = px * sw + pw * cw;
        float Y = py * cy - pz * sy;
        float f = 2.1f / (3.0f + W);

        pts[i][0] = cx + X * f * 0.246f;
        pts[i][1] = cyc + Y * f * 0.246f;
        depth[i] = W;                     /* -1 nearest, +1 farthest */
    }

    memset(lay, 0, sizeof(float) * (size_t)w * (size_t)h * 3u);

    /* the glass: the two cubes' faces, filled before the edges are laid over
     * them. Corners are ordered by angle around the face centroid so the quad
     * is convex whatever the projection does to it. */
    {
        int b3, ax, sd;

        for (b3 = 0; b3 < 2; b3++) {
            for (ax = 0; ax < 3; ax++) {
                for (sd = 0; sd < 2; sd++) {
                    int idx[4], n = 0, q;
                    float qp[4][2], mx = 0.0f, my = 0.0f, dep = 0.0f, t;
                    float tint;

                    for (i = 0; i < 16; i++) {
                        if (((i >> 3) & 1) != b3 || ((i >> ax) & 1) != sd)
                            continue;
                        idx[n++] = i;
                    }
                    if (n != 4)
                        continue;
                    for (q = 0; q < 4; q++) {
                        mx += pts[idx[q]][0];
                        my += pts[idx[q]][1];
                        dep += depth[idx[q]];
                    }
                    mx *= 0.25f; my *= 0.25f; dep *= 0.25f;
                    /* sort the four by angle about the centroid */
                    for (q = 0; q < 4; q++) {
                        int m, bq = q;
                        float ba = atan2f(pts[idx[q]][1] - my, pts[idx[q]][0] - mx);
                        float bv = ba;

                        for (m = q + 1; m < 4; m++) {
                            float va = atan2f(pts[idx[m]][1] - my, pts[idx[m]][0] - mx);

                            if (va < bv) { bv = va; bq = m; }
                        }
                        t = (float)idx[q]; idx[q] = idx[bq]; idx[bq] = (int)t;
                    }
                    for (q = 0; q < 4; q++) {
                        qp[q][0] = pts[idx[q]][0];
                        qp[q][1] = pts[idx[q]][1];
                    }
                    tint = 0.55f - 0.20f * dep;      /* near faces catch more */
                    if (tint < 0.10f) tint = 0.10f;
                    tint *= 0.55f + 0.45f * a->level;
                    tx_tri(lay, w, h, qp[0], qp[1], qp[2], 0.020f * tint, 0.036f * tint, 0.070f * tint);
                    tx_tri(lay, w, h, qp[0], qp[2], qp[3], 0.020f * tint, 0.036f * tint, 0.070f * tint);
                }
            }
        }
    }

    /* the thirty-two edges, walked in sub-pixel steps */
    for (i = 0; i < 16; i++) {
        for (j = 0; j < 4; j++) {
            int k = i ^ (1 << j);
            float x0, y0, x1, y1, len, step, near;
            int n, s;

            if (k < i)
                continue;
            x0 = pts[i][0] * (float)w;
            y0 = pts[i][1] * (float)h;
            x1 = pts[k][0] * (float)w;
            y1 = pts[k][1] * (float)h;
            len = sqrtf((x1 - x0) * (x1 - x0) + (y1 - y0) * (y1 - y0));
            n = (int)(len / 0.7f) + 1;
            step = 1.0f / (float)n;
            /* the near edges of the solid are brighter and hotter */
            near = clamp01(0.42f + 0.40f * (1.0f - 0.5f * (depth[i] + depth[k])));
            near *= 0.75f + 0.35f * a->level;

            for (s = 0; s < n; s++) {
                float u = (float)s * step;
                float px = x0 + (x1 - x0) * u;
                float py = y0 + (y1 - y0) * u;

                tx_dep(lay, w, h, px, py, 0.70f * near, 0.92f * near, 1.25f * near);
            }
        }
    }

    /* the corners: a knot of brighter light where the edges meet */
    for (i = 0; i < 16; i++) {
        float near = clamp01(0.40f + 0.34f * (1.0f - 0.5f * (depth[i] + 1.0f)));

        tx_dep(lay, w, h, pts[i][0] * (float)w, pts[i][1] * (float)h,
               1.10f * near, 1.30f * near, 1.55f * near);
    }

    tx_blur(lay, tmp, glo, w, h, 5);

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float r, g, b;
            const float *lc = lay + ((size_t)y * (size_t)w + (size_t)x) * 3u;
            const float *gc = glo + ((size_t)y * (size_t)w + (size_t)x) * 3u;

            if (fy < yh) {
                /* the back wall: dark slate, faint panel seams, a pool of
                 * light behind the solid, two warm strips */
                float q, seam, d, pool, amber_l, amber_r;

                r = 0.017f + 0.007f * (1.0f - fy);
                g = 0.020f + 0.008f * (1.0f - fy);
                b = 0.032f + 0.014f * (1.0f - fy);

                {
                    float low = sstep(0.742f, 0.660f, fy);

                    r *= 0.60f + 0.40f * low;
                    g *= 0.60f + 0.40f * low;
                    b *= 0.60f + 0.40f * low;
                }
                q = fmodf(fx * 7.0f, 1.0f);
                seam = clamp01(1.0f - fminf(q, 1.0f - q) / 0.010f);
                r *= 1.0f - 0.55f * seam;
                g *= 1.0f - 0.55f * seam;
                b *= 1.0f - 0.55f * seam;

                d = sqrtf((fx - cx) * (fx - cx) * 1.60f +
                          (fy - cyc) * (fy - cyc) * 0.80f);
                pool = soft(d, 7.5f) * (0.55f + 0.45f * a->level);
                r += 0.050f * pool;
                g += 0.068f * pool;
                b += 0.100f * pool;
                {
                    /* the comp's brightest mass is a tight core right behind
                     * the solid. A wider pool lifts the whole wall instead
                     * (measured: dark 94.8 -> 77.5), so the core is its own
                     * term at a falloff forty times tighter. */
                    /* `soft()` has a wide tail, so the tight falloff is a
                     * plain gaussian: nothing past a radius of 0.05 */
                    float core = expf(-(d * d) * 2600.0f) *
                                 (0.55f + 0.45f * a->level);

                    r += 0.95f * core;
                    g += 1.00f * core;
                    b += 1.20f * core;
                }

                amber_l = (soft(fabsf(fx - 0.088f), 2600.0f) * 0.42f +
                           soft(fabsf(fx - 0.088f), 220.0f) * 0.055f) *
                          sstep(0.06f, 0.10f, fy) * sstep(0.760f, 0.720f, fy);
                amber_r = (soft(fabsf(fx - 0.912f), 2600.0f) * 0.42f +
                           soft(fabsf(fx - 0.912f), 220.0f) * 0.055f) *
                          sstep(0.06f, 0.10f, fy) * sstep(0.760f, 0.720f, fy);
                r += 0.78f * (amber_l + amber_r);
                g += 0.32f * (amber_l + amber_r);
                b += 0.09f * (amber_l + amber_r);

                /* the cable the solid hangs from, and the dark of the ceiling */
                if (fabsf(fx - cx) < 0.0018f && fy < cyc - 0.280f)
                    r += 0.045f, g += 0.045f, b += 0.040f;
                {
                    float ceil = sstep(0.0f, 0.20f, fy);

                    r *= 0.42f + 0.58f * ceil;
                    g *= 0.42f + 0.58f * ceil;
                    b *= 0.42f + 0.58f * ceil;
                }
            } else {
                /* the polished floor: dark stone, a wash from the wall light,
                 * the solid's reflection and the shadow it stands in */
                float t = (fy - yh) / (1.0f - yh);
                float my = 2.0f * yh - fy;
                float wob = (vnoise(fx * 9.0f, t * 3.0f + a->t * 0.15f) - 0.5f) * 0.010f;
                int ry = (int)((my + wob) * (float)h);
                float refl = 0.0f, shd, wash;

                r = 0.016f + 0.024f * (1.0f - t);
                g = 0.019f + 0.028f * (1.0f - t);
                b = 0.028f + 0.040f * (1.0f - t);

                {
                    float sh = vnoise(fx * 3.2f, t * 2.1f + a->t * 0.08f) - 0.5f;

                    r += 0.010f * sh;
                    g += 0.012f * sh;
                    b += 0.016f * sh;
                }
                wash = soft(t, 5.0f);
                r += 0.038f * wash;
                g += 0.048f * wash;
                b += 0.070f * wash;

                if (ry >= 0 && ry < h) {
                    /* a polished floor does not return a picture, it returns a
                     * smear: three rows of the layer, spread sideways, dim and
                     * losing colour with distance */
                    const float *rp = lay + ((size_t)ry * (size_t)w + (size_t)x) * 3u;
                    int rx0 = x - 9, rx1 = x + 9;
                    int ry2 = ry + 6;
                    int ry3 = ry - 4;
                    const float *rq, *rs;
                    float sx = 0.0f, sg = 0.0f, sb = 0.0f;
                    int n = 0;

                    if (rx0 >= 0) {
                        const float *p2 = lay + ((size_t)ry * (size_t)w +
                                                 (size_t)rx0) * 3u;

                        sx += p2[0]; sg += p2[1]; sb += p2[2]; n++;
                    }
                    if (rx1 < w) {
                        const float *p2 = lay + ((size_t)ry * (size_t)w +
                                                 (size_t)rx1) * 3u;

                        sx += p2[0]; sg += p2[1]; sb += p2[2]; n++;
                    }
                    if (ry2 < h) {
                        rq = lay + ((size_t)ry2 * (size_t)w + (size_t)x) * 3u;
                        sx += rq[0]; sg += rq[1]; sb += rq[2]; n++;
                    }
                    if (ry3 >= 0) {
                        rs = lay + ((size_t)ry3 * (size_t)w + (size_t)x) * 3u;
                        sx += rs[0]; sg += rs[1]; sb += rs[2]; n++;
                    }
                    sx += rp[0]; sg += rp[1]; sb += rp[2]; n++;
                    refl = (0.17f - 0.06f * t) / (float)n;
                    r += sx * refl;
                    g += sg * refl * 0.98f;
                    b += sb * refl * 0.96f;
                }

                /* the light the solid throws onto the floor it hangs above */
                {
                    float pool = soft(sqrtf((fx - cx) * (fx - cx) * 1.5f +
                                            (fy - (yh + 0.055f)) * (fy - (yh + 0.055f)) * 2.4f),
                                      24.0f);

                    r += 0.075f * pool;
                    g += 0.100f * pool;
                    b += 0.135f * pool;
                }

                /* the corner is the darkest line in the room */
                {
                    float seam = soft(fy - yh, 5200.0f);

                    r *= 1.0f - 0.55f * seam;
                    g *= 1.0f - 0.55f * seam;
                    b *= 1.0f - 0.50f * seam;
                }

                shd = soft(sqrtf((fx - cx) * (fx - cx) * 2.2f +
                                 (fy - (yh + 0.022f)) * (fy - (yh + 0.022f)) * 6.0f),
                           90.0f);
                r *= 1.0f - 0.40f * shd;
                g *= 1.0f - 0.40f * shd;
                b *= 1.0f - 0.36f * shd;
            }

            /* the solid itself: the edge, then the air it lights */
            r += lc[0] + 0.62f * gc[0];
            g += lc[1] + 0.62f * gc[1];
            b += lc[2] + 0.62f * gc[2];

            /* dust hanging in the light */
            {
                float k = mote(fx, fy, 22, 7, a->t, 0.010f, 53, 0.0055f);

                if (k > 0.0f) {
                    r += 0.10f * k;
                    g += 0.14f * k;
                    b += 0.18f * k;
                }
            }

            /* the frame's vignette, so the room falls away at the edges */
            {
                float pxx = (fx - 0.5f), pyy = (fy - 0.5f);
                float rad2 = pxx * pxx * 1.35f + pyy * pyy;
                float v = clamp01(1.0f - 0.62f * rad2);

                r *= v;
                g *= v;
                b *= v;
            }

            buf[(size_t)y * (size_t)w + (size_t)x] =
                RGB((int)(clamp01(rolloff(r)) * 255.0f),
                    (int)(clamp01(rolloff(g)) * 255.0f),
                    (int)(clamp01(rolloff(b)) * 255.0f));
        }
    }
    return buf;
}

/* SCOPE - a phosphor tube: a plastic cabinet with a rounded bezel, a curved
 * glass face with the graticule etched behind it, a reflection of the room on
 * the glass, and the trace burning on the phosphor. The trace is drawn as a
 * polyline of additive dots, because an implicit curve has no cheap inverse. */
uint32_t *look_scope_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf = buf_get(w, h);

    if (!buf)
        return NULL;
    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float r, g, b;
            /* the cabinet: everything outside the tube face */
            float gx = (fx - 0.5f) / 0.462f, gy = (fy - 0.5f) / 0.442f;
            float rr = sqrtf(gx * gx * gx * gx + gy * gy * gy * gy);
            float glass = sstep(1.02f, 0.94f, sqrtf(rr));

            if (glass < 0.5f) {
                /* moulded plastic, lit from the upper left, with a bevel */
                float bevel = sstep(1.30f, 1.02f, sqrtf(rr));
                float grain = fbm2(fx * 60.0f, fy * 60.0f);
                float lit = clamp01(0.20f + 0.55f * bevel - 0.45f * gy);

                r = 0.020f + 0.030f * lit + 0.008f * grain;
                g = 0.020f + 0.029f * lit + 0.008f * grain;
                b = 0.024f + 0.030f * lit + 0.009f * grain;
                /* the seam where the bezel meets the tube, and two screws */
                {
                    float seam = expf(-fabsf(sqrtf(rr) - 1.02f) / 0.012f);

                    r += 0.020f * seam; g += 0.022f * seam; b += 0.024f * seam;
                }
                {
                    int s;

                    for (s = 0; s < 2; s++) {
                        float sx = s ? 0.928f : 0.072f;
                        float d2 = sqrtf((fx - sx) * (fx - sx) * 1.78f +
                                         (fy - 0.072f) * (fy - 0.072f) * 1.78f);

                        if (d2 < 0.010f) {
                            float k = sstep(0.010f, 0.006f, d2);

                            r = r * (1.0f - k) + k * (0.06f + 0.20f * (1.0f - d2 / 0.010f));
                            g = g * (1.0f - k) + k * (0.06f + 0.19f * (1.0f - d2 / 0.010f));
                            b = b * (1.0f - k) + k * (0.07f + 0.19f * (1.0f - d2 / 0.010f));
                        }
                    }
                }
            } else {
                /* the glass: barrel-distorted coordinates, so the graticule
                 * bends the way a real tube's face does */
                float px = fx - 0.5f, py = fy - 0.5f;
                float rad2 = px * px * 1.78f + py * py;
                float bulge = 1.0f - 0.16f * rad2;
                float u = 0.5f + px * bulge;
                float v = 0.5f + py * bulge;
                float vign = clamp01(1.0f - 1.05f * rad2);
                float scan = ((y & 1) == 0) ? 0.86f : 1.0f;

                r = 0.019f * vign;
                g = 0.088f * vign;
                b = 0.058f * vign;
                /* the phosphor grain, and the slow band that sweeps the face */
                {
                    float grain = fbm2(fx * 90.0f, fy * 90.0f) * 0.020f;
                    float sweep = expf(-fabsf(v - 0.5f - 0.34f * sinf(a->t * 0.6f)) / 0.075f);

                    r += grain * 0.6f + 0.010f * sweep;
                    g += grain * 2.4f + 0.038f * sweep;
                    b += grain * 1.6f + 0.024f * sweep;
                }
                /* the graticule: fine divisions, a heavier every fifth, and a
                 * centre cross in ticks */
                {
                    float fu = fabsf(fmodf(u * 10.0f, 1.0f) - 0.5f);
                    float fv = fabsf(fmodf(v * 8.0f, 1.0f) - 0.5f);
                    float major_u = fabsf(fmodf(u * 2.0f, 1.0f) - 0.5f);
                    float major_v = fabsf(fmodf(v * 2.0f, 1.0f) - 0.5f);
                    /* fu is the distance to the nearest fine line: zero on the
                     * line, half a cell away in the middle of one. The falloff
                     * has to run from fu, not from (0.5 - fu), which lit the
                     * whole face instead of the grid and turned the tube into a
                     * green panel. */
                    float fine = clamp01((0.010f - fu) / 0.010f) +
                                 clamp01((0.010f - fv) / 0.010f);
                    float heavy = clamp01((0.004f - major_u) / 0.004f) +
                                  clamp01((0.004f - major_v) / 0.004f);

                    r += 0.016f * fine + 0.030f * heavy;
                    g += 0.052f * fine + 0.085f * heavy;
                    b += 0.034f * fine + 0.055f * heavy;
                    /* centre ticks */
                    if (fabsf(u - 0.5f) < 0.026f && fv > 0.480f && fv < 0.500f) {
                        g += 0.10f;
                    }
                    if (fabsf(v - 0.5f) < 0.022f && fu > 0.480f && fu < 0.500f) {
                        g += 0.10f;
                    }
                }
                /* the room on the glass: one soft window, one hard sheen */
                {
                    float win = sstep(0.16f, 0.30f, fy) * sstep(0.62f, 0.46f, fy) *
                                sstep(0.10f, 0.26f, fx) * sstep(0.44f, 0.28f, fx);
                    float sheen = expf(-fabsf((fx * 0.55f + fy * 0.45f) - 0.40f) / 0.055f);

                    r += 0.030f * win + 0.055f * sheen;
                    g += 0.034f * win + 0.062f * sheen;
                    b += 0.038f * win + 0.070f * sheen;
                }
                /* the tube's inner shadow, then the phosphor's own vignette */
                {
                    float inner = 1.0f - sstep(0.72f, 1.0f, sqrtf(rr));

                    r *= 0.45f + 0.55f * inner;
                    g *= 0.45f + 0.55f * inner;
                    b *= 0.45f + 0.55f * inner;
                }
                r *= scan; g *= scan; b *= scan;
            }
            buf[(size_t)y * w + x] = RGB((int)(clamp01(rolloff(r)) * 255),
                                         (int)(clamp01(rolloff(g)) * 255),
                                         (int)(clamp01(rolloff(b)) * 255));
        }
    }

    /* the trace: two frequencies from the bands, drawn three times over for a
     * hot core, a phosphor halo and the afterglow of the beam, all bulged by
     * the same glass as the graticule */
    {
        int n = 6000, s;
        float fa = 1.0f + 2.0f * a->band[4];
        float fb = fa + 1.0f;
        float amp = 0.285f + 0.070f * a->level;
        Canvas cv;
        int r_halo = (int)(12.0f * (float)h / 1080.0f + 0.5f);
        int r_core = (int)(6.0f * (float)h / 1080.0f + 0.5f);
        int r_inner = (int)(5.0f * (float)h / 1080.0f + 0.5f);

#define SCOPE_BULGE(PX, PY)                                                    \
        do {                                                                   \
            float _px = (PX) - 0.5f, _py = (PY) - 0.5f;                        \
            float _r2 = _px * _px * 1.78f + _py * _py;                         \
            float _k = 1.0f + 0.145f * _r2;                                    \
            (PX) = 0.5f + _px * _k;                                            \
            (PY) = 0.5f + _py * _k;                                            \
        } while (0)

        cv_init(&cv, buf, w, h);
        /* the phosphor halo under every sample, then the core over all of it:
         * a halo drawn on every third sample is what made the trace read as a
         * dotted line instead of a continuous one */
        for (s = 0; s < n; s += 2) {
            float t = (float)s / (float)n;
            float pxx = 0.5f + amp * sinf(fa * 6.2832f * t + a->t * 0.9f - 0.60f);
            float pyy = 0.5f + amp * 0.82f * sinf(fb * 6.2832f * t + a->t * 0.5f - 3.00f);

            SCOPE_BULGE(pxx, pyy);
            cv_soft_dot(&cv, (int)(pxx * (float)w), (int)(pyy * (float)h), r_halo,
                        RGB(24, 70, 46), 34);
        }
        for (s = 0; s < n; s++) {
            float t = (float)s / (float)n;
            float pxx = 0.5f + amp * sinf(fa * 6.2832f * t + a->t * 0.9f - 0.60f);
            float pyy = 0.5f + amp * 0.82f * sinf(fb * 6.2832f * t + a->t * 0.5f - 3.00f);

            SCOPE_BULGE(pxx, pyy);
            cv_soft_dot(&cv, (int)(pxx * (float)w), (int)(pyy * (float)h), r_core,
                        RGB(190, 255, 205), 235);
        }
        for (s = 0; s < n; s++) {
            float t = (float)s / (float)n;
            float pxx = 0.5f + amp * sinf(fa * 6.2832f * t + a->t * 0.9f - 0.60f);
            float pyy = 0.5f + amp * 0.82f * sinf(fb * 6.2832f * t + a->t * 0.5f - 3.00f);

            SCOPE_BULGE(pxx, pyy);
            cv_soft_dot(&cv, (int)(pxx * (float)w), (int)(pyy * (float)h), r_inner,
                        RGB(240, 255, 248), 255);
        }
#undef SCOPE_BULGE
    }
    return buf;
}

/* =============================== AURORA ====================================
 * Curtains of light over a frozen lake. Three sheets, each a fold in depth: a
 * bright hem at the bottom, a violet crown at the top, and folds that run the
 * full height so it hangs rather than flickers. The ice takes them back at the
 * same x, broken by ripples and frost, under a dark ridge.
 */
static void scene_aurora(float fx, float fy, const LookAudio *a,
                         float *r, float *g, float *b)
{
    float low  = 0.50f * a->band[0] + 0.30f * a->band[1] + 0.20f * a->band[2];
    float air  = 0.35f * a->band[20] + 0.35f * a->band[30] +
                 0.30f * a->band[44];
    float beat = a->beat;
    float hor  = 0.660f;
    float sr, sg, sb;

    /* Night sky: deep blue upward, a galaxy band, two densities of stars. */
    sr = 0.004f + 0.018f * sstep(0.0f, hor, fy);
    sg = 0.008f + 0.024f * sstep(0.0f, hor, fy);
    sb = 0.028f + 0.052f * sstep(0.0f, hor, fy);
    {
        float band  = soft((fx * 0.55f + fy * 0.85f) - 0.48f, 5.0f);
        float milky = ntex(fx * 2.0f, fy * 2.6f, 1.0f);

        sr += 0.030f * band * milky;
        sg += 0.026f * band * milky;
        sb += 0.055f * band * milky;
    }
    {
        int   ix = (int)(fx * 320.0f), iy = (int)(fy * 180.0f);
        float h  = hashf(ix * 97 + iy * 733);

        if (h > 0.9986f && fy < hor) {
            float s  = 0.20f + 0.80f * hashf(ix * 13 + iy * 29);
            float tw = 0.70f + 0.30f * fast_cos(a->t * 1.1f + h * 40.0f);

            sr += 0.45f * s * tw;
            sg += 0.52f * s * tw;
            sb += 0.78f * s * tw;
        }
    }
    /* The curtains. A sheet has a hem (the brightest line in an aurora), a body
     * graded from green to violet, and folds - three cosine trains at different
     * speeds, which is what makes cloth move instead of shimmer. */
    {
        int i;

        for (i = 0; i < 3; i++) {
            float cx    = 0.28f + 0.20f * (float)i +
                          0.050f * fast_cos(a->t * 0.06f + (float)i * 2.1f);
            float wid   = 0.105f + 0.022f * (float)i + 0.030f * beat;
            float d     = (fx - cx) / wid;
            float mask  = soft(d, 1.9f);
            float top   = 0.050f + 0.045f * (float)i - 0.070f * air;
            float bot   = hor - 0.075f - 0.020f * (float)i +
                          0.015f * fast_cos(fx * 16.0f + (float)i * 3.0f);
            float span  = bot - top;
            float u     = span > 0.01f ? (fy - top) / span : 0.0f;
            float vert  = sstep(top - 0.006f, top + 0.012f, fy) *
                          sstep(bot + 0.012f, bot - 0.006f, fy) * mask;
            float fold  = 0.40f * fast_cos(fx * 19.0f + (float)i * 1.7f +
                                           a->t * 0.16f) +
                          0.34f * fast_cos(fx * 47.0f - (float)i * 2.3f +
                                           a->t * 0.34f) +
                          0.26f * ntex(fx * 3.0f + (float)i * 9.0f,
                                       fy * 0.6f, 1.0f);
            float hem   = soft((fy - bot) / 0.030f, 2.2f) * mask *
                          (0.30f + 0.30f * beat);
            float body  = vert * (0.42f + 0.62f * fold) *
                          (0.32f + 0.50f * low + 0.30f * beat) *
                          (1.0f - 0.20f * (float)i) * sstep(0.0f, 0.10f, fy);

            /* green at the hem, violet at the crown */
            sr += body * (0.10f + 0.42f * u) * 0.55f + hem * 0.30f;
            sg += body * (0.94f - 0.52f * u) * 0.55f + hem * 0.66f;
            sb += body * (0.32f + 0.62f * u) * 0.65f + hem * 0.48f;
        }
    }
    /* A ridge of hills between the sky and the ice: without a dark band the two
     * reflections meet and the frame becomes one gradient. */
    {
        float ridge = hor - 0.030f - 0.016f * ntex(fx * 3.2f, 0.5f, 1.0f);

        if (fy > ridge) {
            float k = sstep(ridge, ridge + 0.010f, fy);

            sr *= 1.0f - k;
            sg *= 1.0f - k;
            sb *= 1.0f - k;
        }
    }
    if (fy > hor) {
        /* Black ice. The curtains come back mirrored at the same x, eaten by
         * ripples that get longer with distance and split by long frost cracks. */
        float d      = (fy - hor) / (1.0f - hor);
        float mirror = 0.60f + 0.40f * soft((fy - hor) * 3.0f, 1.2f);
        float rip    = 0.5f + 0.5f * fast_cos((fy - hor) * 40.0f * (1.0f + d) -
                                              a->t * 1.2f + fx * 4.0f);
        float frost  = ntex(fx * 5.0f, fy * 2.4f, 1.0f);
        float crack  = sstep(0.008f, 0.0f,
                             fabsf(fmod1(fx * 2.6f + fy * 0.5f) - 0.5f)) +
                       sstep(0.006f, 0.0f,
                             fabsf(fmod1(fx * 5.3f - fy * 0.9f) - 0.5f));

        *r = sr * 0.24f * mirror * (0.78f + 0.22f * rip) +
             0.008f + 0.010f * rip + 0.022f * frost;
        *g = sg * 0.30f * mirror * (0.78f + 0.22f * rip) +
             0.012f + 0.016f * rip + 0.026f * frost;
        *b = sb * 0.42f * mirror * (0.78f + 0.22f * rip) +
             0.026f + 0.026f * rip + 0.042f * frost;
        *r += 0.06f * crack * d;
        *g += 0.07f * crack * d;
        *b += 0.09f * crack * d;
        return;
    }
    *r = sr;
    *g = sg;
    *b = sb;
}

/* ================================= RAIN ====================================
 * A city window at night. The wall is the frame, the glass is the subject:
 * streaks run down it under gravity, the lights beyond are bokeh clustered low
 * where the street is, a cold bolt lives in the clouds and flashes on a hit.
 * Rain is drawn per column of glass (one hash, one phase), never per drop.
 */
static void scene_rain(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b)
{
    float low  = 0.50f * a->band[0] + 0.30f * a->band[1] + 0.20f * a->band[2];
    float high = 0.50f * a->band[32] + 0.50f * a->band[44];
    float beat = a->beat;
    const float x0 = 0.155f, x1 = 0.845f, y0 = 0.075f, y1 = 0.845f;
    float glass = sstep(x0 - 0.010f, x0 + 0.004f, fx) *
                  sstep(x1 + 0.010f, x1 - 0.004f, fx) *
                  sstep(y0 - 0.010f, y0 + 0.004f, fy) *
                  sstep(y1 + 0.010f, y1 - 0.004f, fy);
    float wr, wg, wb;
    float cr = 0, cg = 0, cb = 0;

    /* The room: dark brick, mortar courses, a faint warm rim where the window
     * light reaches it. */
    {
        float bx = fx * 16.0f, by = fy * 40.0f;
        int   ix = (int)floorf(bx), iy = (int)floorf(by);
        float brick = hashf(ix * 71 + iy * 131);
        float my = sstep(0.430f, 0.500f, fabsf(fmod1(by) - 0.5f));
        float mx = sstep(0.440f, 0.500f,
                         fabsf(fmod1(bx + (float)(iy & 1) * 0.5f) - 0.5f));
        float grain = ntex(fx * 22.0f, fy * 30.0f, 1.0f);
        float m = my > mx ? my : mx;
        float rim = soft((fabsf(fx - 0.5f) - 0.34f) / 0.16f, 2.0f);

        wr = 0.018f + 0.022f * brick + 0.010f * grain;
        wg = 0.015f + 0.017f * brick + 0.008f * grain;
        wb = 0.014f + 0.015f * brick + 0.008f * grain;
        wr += 0.008f * m;
        wg += 0.008f * m;
        wb += 0.010f * m;
        wr += rim * 0.020f;
        wg += rim * 0.014f;
        wb += rim * 0.010f;
    }
    if (glass > 0.001f) {
        float pv = clamp01((fy - y0) / (y1 - y0));
        float cl = 0.012f + 0.034f * ntex(fx * 3.0f + a->t * 0.01f,
                                           fy * 4.0f, 1.0f) +
                   0.03f + 0.10f * pv;
        float fdist = seg_dist(fx, fy, 0.50f, 0.02f, 0.46f, 0.22f);
        float d2 = seg_dist(fx, fy, 0.46f, 0.22f, 0.52f, 0.30f);
        float d3 = seg_dist(fx, fy, 0.52f, 0.30f, 0.44f, 0.46f);
        float d4 = seg_dist(fx, fy, 0.44f, 0.46f, 0.47f, 0.62f);
        float bolt, glow;
        float strobe = 0.18f + 0.82f * beat * beat;

        if (d2 < fdist) fdist = d2;
        if (d3 < fdist) fdist = d3;
        if (d4 < fdist) fdist = d4;
        bolt = soft(fdist / 0.0030f, 2.0f);
        glow = soft(fdist / 0.120f, 1.6f);
        cr += cl + bolt * 0.65f * strobe + glow * 0.10f * strobe;
        cg += cl * 1.05f + bolt * 0.85f * strobe + glow * 0.22f * strobe;
        cb += cl * 1.45f + bolt * 1.30f * strobe + glow * 0.46f * strobe;

        /* The street: bokeh clustered in the lower two thirds, warm sodium
         * against cyan signage, each disc small enough to read as out-of-focus
         * light rather than a bubble. */
        {
            int layer;

            for (layer = 0; layer < 2; layer++) {
                float sc  = layer ? 10.0f : 16.0f;
                float gx  = (fx - x0) / (x1 - x0) * sc;
                float gy  = (fy - y0) / (y1 - y0) * (sc * 0.62f);
                int   ix  = (int)floorf(gx), iy = (int)floorf(gy);
                float h   = hashf(ix * 191 + iy * 733 + layer * 17);
                float bias = ((float)iy + 0.5f) / (sc * 0.62f);

                if (h > 0.26f && bias > 0.28f) {
                    float px = (float)ix + 0.20f + 0.60f *
                               hashf(ix * 37 + iy * 91 + layer * 5);
                    float py = (float)iy + 0.20f + 0.60f *
                               hashf(ix * 13 + iy * 57 + layer * 3);
                    float dx = (gx - px) * 1.55f, dy = gy - py;
                    float rad = 0.1125f + 0.1875f *
                                hashf(ix * 71 + iy * 29 + layer);
                    float dd = sqrtf(dx * dx + dy * dy);
                    float disc = soft(dd / rad, 2.6f);
                    float core = soft(dd / (rad * 0.85f), 2.0f);
                    float warm = h > 0.70f ? 1.0f : 0.0f;
                    float bri = disc * (0.35f + 0.65f * h) *
                                (0.55f + 0.45f * (layer ? high : low)) * 1.25f;

                    cr += bri * (warm ? 1.00f : 0.14f) + core * 0.35f;
                    cg += bri * (warm ? 0.60f : 0.72f) + core * 0.35f;
                    cb += bri * (warm ? 0.18f : 0.95f) + core * 0.35f;
                }
            }
        }
        /* Rain: one streak per glass column, gravity in the phase, a bead layer
         * underneath, and a thin fog over the whole pane so the city is behind
         * glass rather than in front of it. */
        {
            float cols = 150.0f;
            float gx   = (fx - x0) / (x1 - x0) * cols;
            int   ix   = (int)floorf(gx);
            float h    = hashf(ix * 37 + 5);
            float spd  = 0.35f + 1.05f * h;
            float yy   = (fy - y0) / (y1 - y0);
            float ph   = fmod1(h * 9.0f + yy * 1.4f - a->t * spd * 1.5f);
            float thin = sstep(0.15f, 0.0f, fabsf(fmod1(gx) - 0.5f));
            float seg  = sstep(0.30f, 0.0f, ph) * sstep(0.0f, 0.010f, ph);
            float k    = thin * seg * (0.30f + 0.70f * h) *
                         (0.85f + 1.10f * high);

            cr += k * 0.52f;
            cg += k * 0.64f;
            cb += k * 0.82f;
            {
                float bxx = (fx - x0) / (x1 - x0) * 30.0f;
                float byy = (fy - y0) / (y1 - y0) * 18.0f;
                int   bx  = (int)floorf(bxx), by = (int)floorf(byy);
                float bh  = hashf(bx * 53 + by * 97);

                if (bh > 0.72f) {
                    float px = (float)bx + 0.25f + 0.50f * hashf(bx * 3 + by * 11);
                    float py = (float)by + 0.25f + 0.50f * hashf(bx * 7 + by * 5);
                    float dx = (bxx - px) * 1.55f, dy = byy - py;
                    float dd = sqrtf(dx * dx + dy * dy);
                    float bead = soft(dd / 0.070f, 3.0f);
                    float crown = soft((dd - 0.055f) / 0.014f, 2.0f);

                    cr += bead * 0.10f + crown * 0.22f;
                    cg += bead * 0.13f + crown * 0.24f;
                    cb += bead * 0.18f + crown * 0.28f;
                }
            }
            cr += 0.006f;
            cg += 0.010f;
            cb += 0.016f;
        }
    }
    {
        float ex = fabsf(fx - x0) < fabsf(fx - x1) ?
                   fabsf(fx - x0) : fabsf(fx - x1);
        float ey = fabsf(fy - y0) < fabsf(fy - y1) ?
                   fabsf(fy - y0) : fabsf(fy - y1);
        float edge = ex < ey ? ex : ey;
        float bandm = (fx > x0 - 0.020f && fx < x1 + 0.020f &&
                       fy > y0 - 0.020f && fy < y1 + 0.020f)
                      ? sstep(0.020f, 0.0f, edge) * (1.0f - glass)
                      : 0.0f;

        wr += bandm * (0.045f + 0.045f * beat);
        wg += bandm * (0.050f + 0.040f * beat);
        wb += bandm * (0.060f + 0.035f * beat);
    }
    *r = wr * (1.0f - glass) + cr * glass;
    *g = wg * (1.0f - glass) + cg * glass;
    *b = wb * (1.0f - glass) + cb * glass;
}

/* ================================= SOLAR ===================================
 * The surface of a star. A limb against black space, granulation cells opening
 * and closing, one spot with a filamented penumbra, an arch of hot plasma over
 * the edge that the low band heats, and a small prominence low down. The star is
 * a huge circle whose centre is off-frame, so the edge reads as curvature.
 */
static void scene_solar(float fx, float fy, const LookAudio *a,
                        float *r, float *g, float *b)
{
    float low  = 0.50f * a->band[0] + 0.30f * a->band[1] + 0.20f * a->band[2];
    float high = 0.40f * a->band[28] + 0.30f * a->band[36] +
                 0.30f * a->band[44];
    float beat = a->beat;
    float cx = -0.34f, cy = 0.55f, R = 1.78f;
    float dx = (fx - cx) * 1.78f, dy = fy - cy;
    float d  = sqrtf(dx * dx + dy * dy);
    float inside = sstep(R + 0.003f, R - 0.005f, d);

    {
        float corona = soft((d - R) / 0.13f, 1.6f);
        int   ix = (int)(fx * 280.0f), iy = (int)(fy * 160.0f);
        float h  = hashf(ix * 97 + iy * 733);

        *r = 0.002f + 0.055f * corona;
        *g = 0.001f + 0.024f * corona;
        *b = 0.004f + 0.010f * corona;
        if (h > 0.9975f) {
            float s = 0.25f + 0.75f * hashf(ix * 13 + iy * 29);

            *r += 0.45f * s;
            *g += 0.40f * s;
            *b += 0.42f * s;
        }
    }
    if (inside > 0.001f) {
        /* Granulation: cell walls from one noise sheet, grain from a second,
         * both drifting at different speeds - convection, not wallpaper. */
        /* y is scaled by the aspect so a cell is a cell, not a streak: at
         * 16:9 a unit of fy is 1.78x taller on screen than a unit of fx. */
        float n1  = vnoise(fx * 44.0f + a->t * 0.06f, fy * 25.0f);
        float n2  = vnoise(fx * 108.0f - a->t * 0.15f, fy * 61.0f);
        float wall = 1.0f - fabsf(2.0f * n1 - 1.0f);
        float gran = 0.62f * wall + 0.38f * n2;
        float heat = 0.26f + 0.62f * gran + 0.12f * low;
        float limb = 0.14f + 0.86f * sstep(R, R - 0.46f, d);
        float sr   = heat * 0.86f * limb;
        float sg   = heat * (0.24f + 0.36f * gran) * limb;
        float sb   = heat * (0.075f + 0.05f * gran) * limb;

        /* The spot: a dark umbra, a filamented penumbra, and no ring - the ring
         * in the first pass made it read as an eye. */
        {
            float sx = (fx - 0.430f) * 1.78f, sy = fy - 0.360f;
            float sd = sqrtf(sx * sx + sy * sy);
            float umb = soft(sd / 0.048f, 2.2f);
            float pen = soft(sd / 0.140f, 1.7f);
            float fil = 0.70f + 0.30f * fast_cos(7.0f * sx / (sd + 0.012f));

            sr *= 1.0f - 0.96f * umb - 0.44f * pen * (1.0f - umb) * fil;
            sg *= 1.0f - 0.97f * umb - 0.50f * pen * (1.0f - umb) * fil;
            sb *= 1.0f - 0.98f * umb;
        }
        /* The loop: an ellipse standing off the limb, smooth by construction,
         * heated by the low band, its feet fixed to the surface. */
        {
            float ex = (fx - 0.700f) / 0.135f;
            float ey = (fy - 0.430f) / 0.235f;
            float e  = sqrtf(ex * ex + ey * ey);
            float band = soft((e - 1.0f) / 0.006f, 2.0f) +
                         0.55f * soft((e - 1.0f) / 0.018f, 1.8f);
            float veil = 0.42f * soft((e - 1.0f) / 0.040f, 1.4f)
                       + 0.55f * soft((e - 0.72f) / 0.30f, 1.2f);
            float above = sstep(0.62f, 0.50f, fy) * (1.0f - inside);
            float k = (band + 0.55f * veil) * above *
                      (0.30f + 0.85f * low + 0.45f * beat);

            *r += k * 0.95f;
            *g += k * 0.42f;
            *b += k * 0.13f;
        }
        /* The limb line: a thin hotter edge, with fibrils licking off it. */
        {
            float rim = soft((d - R + 0.018f) / 0.014f, 2.2f);
            float fib = ntex(fx * 90.0f, fy * 36.0f + a->t * 0.05f, 1.0f);

            sr += rim * 0.60f;
            sg += rim * 0.30f + 0.05f * fib * sstep(R, R - 0.12f, d);
            sb += rim * 0.10f;
        }
        *r = *r * (1.0f - inside) + sr * inside;
        *g = *g * (1.0f - inside) + sg * inside;
        *b = *b * (1.0f - inside) + sb * inside;
    }
    /* A prominence: a small arc of gas standing off the limb low down. */
    {
        float px = (fx - 0.655f) / 0.070f;
        float py = (fy - 0.700f) / 0.085f;
        float e  = sqrtf(px * px + py * py);
        float prom = soft((e - 1.0f) / 0.035f, 2.0f) *
                     (0.35f + 0.65f * beat) * (1.0f - inside);

        *r += prom * 0.80f;
        *g += prom * 0.30f;
        *b += prom * 0.10f;
    }
    (void)high;
}

/* ================================ CIRCUIT ==================================
 * A board at night. Copper that was routed: long horizontal and vertical runs
 * with 45-degree escapes, vias only at some junctions, a chip as a dark package,
 * two passive components, and one signal travelling a trace. The board's own
 * green is almost black; everything you see is light caught on an edge.
 */
static void scene_circuit(float fx, float fy, const LookAudio *a,
                          float *r, float *g, float *b)
{
    float low  = 0.50f * a->band[0] + 0.30f * a->band[1] + 0.20f * a->band[2];
    float high = 0.50f * a->band[34] + 0.50f * a->band[44];
    float beat = a->beat;
    float weave = ntex(fx * 26.0f, fy * 26.0f, 1.0f);
    float glow  = soft((fx - 0.5f) / 0.55f, 1.1f) * (0.20f + 0.80f * low) *
                  (0.35f + 0.65f * beat);
    float br = 0.008f + 0.014f * weave + 0.030f * glow;
    float bg = 0.022f + 0.022f * weave + 0.085f * glow;
    float bb = 0.014f + 0.014f * weave + 0.070f * glow;

    /* Long horizontal runs: each row has its own jitter and its own break
     * schedule, so a trace ends at a via instead of crossing the whole board. */
    {
        int i;

        for (i = 0; i < 2; i++) {
            float gy = fy * (i ? 17.0f : 9.0f);
            int   iy = (int)floorf(gy);
            float j  = hashf(iy * 71 + i * 13 + 3) * 0.14f;
            float dy = fabsf(fmod1(gy) - 0.5f - j);
            float thin = sstep(i ? 0.105f : 0.125f, 0.0f, dy);
            float run  = sstep(0.26f, 0.34f,
                               ntex(fx * 3.4f + (float)iy * 1.7f,
                                    (float)i * 0.5f, 1.0f));
            float k    = thin * run * (0.55f + 0.45f * hashf(iy * 37 + 11));
            float teal = hashf(iy * 13 + 7 + i) > 0.45f ? 1.0f : 0.0f;

            br += k * (teal ? 0.04f : 0.60f);
            bg += k * (teal ? 0.60f : 0.13f);
            bb += k * (teal ? 0.54f : 0.46f);
        }
    }
    /* Vertical runs, and a via only where the hash says the layer changes. */
    {
        float gx = fx * 11.0f;
        int   ix = (int)floorf(gx);
        float j  = hashf(ix * 53 + 9) * 0.18f;
        float dx = fabsf(fmod1(gx) - 0.5f - j);
        float thin = sstep(0.120f, 0.0f, dx);
        float run  = sstep(0.26f, 0.34f,
                           ntex(0.35f, fy * 2.6f + (float)ix * 1.9f, 1.0f));
        float k    = thin * run * (0.55f + 0.45f * hashf(ix * 29 + 5));
        float mag  = hashf(ix * 17 + 3) > 0.55f ? 1.0f : 0.0f;

        br += k * (mag ? 0.58f : 0.05f);
        bg += k * (mag ? 0.13f : 0.56f);
        bb += k * (mag ? 0.46f : 0.66f);
        {
            float vy  = fy * 9.0f;
            int   iyv = (int)floorf(vy);
            float vh  = hashf(ix * 733 + iyv * 191);

            if (vh > 0.88f) {
                float viax = ((float)ix + 0.5f + j) / 11.0f;
                float viay = ((float)iyv + 0.5f) / 9.0f;
                float vdx  = (fx - viax) * 1.78f, vdy = fy - viay;
                float vd   = sqrtf(vdx * vdx + vdy * vdy);
                float via  = soft((vd - 0.018f) / 0.008f, 2.0f);

                br += via * 0.30f;
                bg += via * 0.38f;
                bb += via * 0.46f;
            }
        }
    }
    /* The 45-degree escapes, sparse: gated by noise so they appear as routed
     * corners rather than a lattice. */
    {
        float u = fx * 1.78f + fy, v = fx * 1.78f - fy;
        float du = fabsf(fmod1(u * 4.0f) - 0.5f);
        float dv = fabsf(fmod1(v * 4.0f) - 0.5f);
        float dmin = du < dv ? du : dv;
        float thin = sstep(0.100f, 0.0f, dmin);
        float gate = sstep(0.62f, 0.75f, ntex(fx * 1.5f, fy * 1.5f, 1.0f));
        float k    = thin * gate * (0.25f + 0.45f * high);

        br += k * 0.08f;
        bg += k * 0.46f;
        bb += k * 0.62f;
    }
    /* Packages: the chip, and two passives with a lit edge. */
    {
        float dx = fabsf(fx - 0.500f), dy = fabsf(fy - 0.470f);
        float body = sstep(0.115f, 0.106f, dx) * sstep(0.078f, 0.070f, dy);
        float edge = sstep(0.005f, 0.0f, fabsf(dx - 0.113f)) *
                     sstep(0.078f, 0.070f, dy) +
                     sstep(0.005f, 0.0f, fabsf(dy - 0.076f)) *
                     sstep(0.115f, 0.106f, dx);

        br = br * (1.0f - body) + 0.010f * body;
        bg = bg * (1.0f - body) + 0.013f * body;
        bb = bb * (1.0f - body) + 0.015f * body;
        br += edge * 0.09f;
        bg += edge * 0.12f;
        bb += edge * 0.15f;
        {
            float pin = sstep(0.070f, 0.080f, dy) * sstep(0.100f, 0.090f, dy) *
                        sstep(0.136f, 0.120f, dx) *
                        (0.5f + 0.5f * fast_cos(fx * 300.0f));

            br += pin * 0.10f;
            bg += pin * 0.13f;
            bb += pin * 0.15f;
        }
        {
            int k;

            for (k = 0; k < 2; k++) {
                float cxx = k ? 0.700f : 0.300f;
                float cyy = k ? 0.255f : 0.735f;
                float ddx = fabsf(fx - cxx), ddy = fabsf(fy - cyy);
                float comp = sstep(0.045f, 0.038f, ddx) *
                             sstep(0.026f, 0.021f, ddy);
                float cedge = sstep(0.004f, 0.0f, fabsf(ddx - 0.043f)) *
                              sstep(0.026f, 0.021f, ddy) +
                              sstep(0.004f, 0.0f, fabsf(ddy - 0.024f)) *
                              sstep(0.045f, 0.038f, ddx);

                br = br * (1.0f - comp) + 0.020f * comp;
                bg = bg * (1.0f - comp) + 0.023f * comp;
                bb = bb * (1.0f - comp) + 0.024f * comp;
                br += cedge * 0.06f;
                bg += cedge * 0.07f;
                bb += cedge * 0.08f;
            }
        }
    }
    /* Solder points, and the signal: one pulse running a horizontal trace. */
    {
        float gx = fx * 34.0f, gy = fy * 16.0f;
        int   ix = (int)floorf(gx), iy = (int)floorf(gy);
        float h  = hashf(ix * 733 + iy * 191);

        if (h > 0.90f) {
            float px = (float)ix + 0.5f, py = (float)iy + 0.5f;
            float dd = sqrtf((gx - px) * (gx - px) + (gy - py) * (gy - py));
            float sp = soft(dd / 0.09f, 3.0f) * (0.4f + 0.6f * h);

            br += sp * 0.34f;
            bg += sp * 0.40f;
            bb += sp * 0.46f;
        }
        {
            float px = fmod1(a->t * 0.09f) * 0.86f + 0.07f;
            float py = 0.470f + 0.150f * fast_cos(px * 21.0f);
            float pdx = (fx - px) * 1.78f, pdy = fy - py;
            float pulse = soft(sqrtf(pdx * pdx + pdy * pdy) / 0.022f, 2.4f) *
                          (0.25f + 0.75f * beat + 0.25f * low);

            br += pulse * 0.35f;
            bg += pulse * 0.90f;
            bb += pulse * 0.80f;
        }
    }
    *r = br;
    *g = bg;
    *b = bb;
}

/* ============================== SYNTHWAVE ==================================
 * A half-set sun over a perspective grid, with twenty-four bars standing in
 * front of it. The grid is analytic - one inverse-depth coordinate and two
 * line fields per pixel. The sun is a disc with horizontal cuts. The bars are
 * a 24-entry height table rebuilt once per frame from the 48 bands, so the
 * pixel loop never walks the band array.
 */
#define SYN_BARS 24

static float    s_syn_bar[SYN_BARS];
static unsigned s_syn_serial;

static void synthwave_bars(const LookAudio *a)
{
    int i;

    if (s_syn_serial == s_frame_serial)
        return;
    for (i = 0; i < SYN_BARS; i++) {
        float pos = (float)i * (float)(LOOK_BANDS - 1) / (float)(SYN_BARS - 1);
        int   b = (int)pos;
        float f = pos - (float)b;
        float v = a->band[b] * (1.0f - f) +
                  a->band[b + 1 < LOOK_BANDS ? b + 1 : b] * f;

        /* Silence still leaves a small bar, so the row reads as an instrument. */
        s_syn_bar[i] = 0.050f + 0.250f * (0.18f + 0.82f * v);
    }
    s_syn_serial = s_frame_serial;
}

static void scene_synthwave(float fx, float fy, const LookAudio *a,
                            float *r, float *g, float *b)
{
    const float horizon = 0.580f;
    const float sunx = 0.500f;
    const float suny = 0.500f;
    const float sunr = 0.155f;
    float cr, cg, cb;
    float beat = 0.82f + 0.18f * a->beat;
    float level = 0.86f + 0.14f * a->level;

    synthwave_bars(a);

    if (fy < horizon) {
        /* Sky: near-black violet overhead, warmer at the horizon. */
        float z = clamp01(fy / horizon);
        float hz = soft2(fy - horizon, 0.125f);

        cr = 0.014f + 0.075f * z * z + 0.150f * hz;
        cg = 0.004f + 0.012f * z * z + 0.035f * hz;
        cb = 0.055f + 0.180f * z * z + 0.130f * hz;

        /* The sun: a disc with a warm core, a magenta limb and cut bands in
         * its lower half. It is drawn only above the horizon; the grid owns
         * everything below. */
        {
            float dx = fx - sunx;
            float dy = (fy - suny) * 0.5625f;
            float d = sqrtf(dx * dx + dy * dy);
            float disc = 1.0f - sstep(sunr - 0.003f, sunr + 0.003f, d);
            float rim = rim2(d - sunr, 0.009f);
            float halo = soft2(d, 0.34f);
            float ph = fmod1((fy - suny) * 23.0f);
            float cuts = 0.36f + 0.64f * sstep(0.0f, 0.18f, ph) *
                                        sstep(0.0f, 0.18f, 1.0f - ph);
            {
                float warm = clamp01(1.0f - d / sunr);
                float s = disc * cuts * beat;

                cr += s * (0.52f + 0.92f * warm) + rim * 0.62f + halo * 0.28f;
                cg += s * (0.10f + 0.64f * warm) + rim * 0.09f + halo * 0.10f;
                cb += s * (0.04f + 0.14f * warm) + rim * 0.40f + halo * 0.30f;
            }
        }
    } else {
        /* The grid floor. q is distance below the horizon; z is inverse depth,
         * so the lines bunch toward the horizon and widen toward the camera. */
        float q = fy - horizon;
        float z, xw, lw, gx, gz, lx, lz, fade, fz, hfade, t, hz, grid, hl;

        if (q < 0.0008f)
            q = 0.0008f;
        z = 0.34f / q;
        xw = (fx - 0.5f) * z * 2.4f;
        lw = 0.018f + 0.085f * q;
        gx = fmod1(xw + 0.5f) - 0.5f;
        gz = fmod1(z + 0.5f) - 0.5f;
        lx = rim2(gx, lw);
        lz = rim2(gz, lw);
        fade = sstep(0.075f, 0.120f, q);
        fz = sstep(0.080f, 0.180f, q);
        hfade = sstep(0.0f, 0.020f, q);
        t = clamp01(q / 0.42f);
        hz = soft2(q, 0.060f) * hfade;
        grid = (lx + lz * 0.85f * fz) * fade * level;
        hl = rim2(q, 0.0025f);

        cr = 0.012f + 0.028f * (1.0f - t) + 0.080f * hz;
        cg = 0.005f + 0.016f * (1.0f - t) + 0.020f * hz;
        cb = 0.032f + 0.075f * (1.0f - t) + 0.100f * hz;
        cr += grid * (0.06f + 0.54f * t) + hl * 0.24f;
        cg += grid * (0.55f - 0.28f * t) + hl * 0.55f;
        cb += grid * (0.90f - 0.20f * t) + hl * 0.78f;
    }

    /* The twenty-four bars stand on the horizon, in front of the sun. Their
     * heights come from the per-frame table; this is one indexed read. */
    {
        int   bi = (int)(fx * (float)SYN_BARS);
        float f = fx * (float)SYN_BARS - (float)bi;
        float edge = sstep(0.16f, 0.26f, f) *
                     sstep(0.16f, 0.26f, 1.0f - f);
        float top = horizon - s_syn_bar[bi];

        if (fy < horizon && fy > top - 0.004f && edge > 0.0f) {
            float in = sstep(top - 0.002f, top + 0.002f, fy) *
                       sstep(horizon, horizon - 0.004f, fy);
            float h = clamp01((horizon - fy) / s_syn_bar[bi]);
            float m = edge * in;
            float alpha = m * 0.82f;
            float cap = sstep(0.93f, 1.0f, h);

            cr = cr * (1.0f - alpha) + alpha * (0.55f + 0.65f * h + 0.20f * cap);
            cg = cg * (1.0f - alpha) + alpha * (0.05f + 0.35f * h + 0.45f * cap);
            cb = cb * (1.0f - alpha) + alpha * (0.30f + 0.55f * h + 0.40f * cap);
        }
    }
    *r = cr;
    *g = cg;
    *b = cb;
}

/* ---- the wrappers the register holds ------------------------------------ */

#define SCENE_LOOK(nm, fn, vig, gain) \
    uint32_t *nm(int w, int h, const LookAudio *a) \
    { return scene_render(fn, w, h, a, vig, gain); }

SCENE_LOOK(look_waveform_render, scene_waveform, 0.55f, 1.35f)
SCENE_LOOK(look_mirror_render,   scene_mirror,   0.58f, 1.25f)
SCENE_LOOK(look_blocks_render,   scene_blocks,   0.52f, 1.35f)
SCENE_LOOK(look_orbit_render,    scene_orbit,    0.58f, 1.35f)
SCENE_LOOK(look_neon_render,     scene_neon,     0.62f, 1.30f)
SCENE_LOOK(look_dance_render,    scene_dance,    0.56f, 1.25f)
SCENE_LOOK(look_windmill_render, scene_windmill, 0.55f, 1.15f)
SCENE_LOOK(look_dance3_render,   scene_dance3,   0.58f, 1.25f)
SCENE_LOOK(look_rave_render,     scene_rave,     0.60f, 1.50f)
SCENE_LOOK(look_aurora_render,   scene_aurora,   0.60f, 1.35f)
SCENE_LOOK(look_rain_render,     scene_rain,     0.58f, 1.30f)
SCENE_LOOK(look_solar_render,    scene_solar,    0.55f, 1.25f)
SCENE_LOOK(look_circuit_render,  scene_circuit,  0.62f, 1.30f)
SCENE_LOOK(look_synthwave_render, scene_synthwave, 0.52f, 1.18f)

/* =============================== RADIAL ===================================
 * The lamp room of a lighthouse. The Fresnel lens is the subject: eight rings
 * of glass around one lamp, throwing a fan of spokes that the iron glazing
 * bars cut into strips. Outside the glass the beam sweeps the sea; inside, the
 * floor is wet and takes the lamp back. Every ring answers its own band.
 */
#define RAD2_CX    0.500f
#define RAD2_CY    0.390f
#define RAD2_FLOOR 0.665f

static float s_rad2_ring[512];
static float s_rad2_flare[512];

static void rad2_tables(const LookAudio *a)
{
    int i, k;

    for (i = 0; i < 512; i++) {
        float rr = 0.360f * (float)i / 511.0f;
        float sum = 0.0f;
        float fl = 0.0f;

        for (k = 0; k < 8; k++) {
            float rk = 0.030f + 0.0175f * (float)k;
            float wd = 0.0022f + 0.0011f * (float)k;
            float amp = 0.30f + 0.70f * a->band[k];
            float d = fabsf(rr - rk);

            if (d < wd)
                sum += (1.0f - d / wd) * (1.0f - d / wd) * amp;
        }
        s_rad2_ring[i] = sum;
        /* the lamp's own halo, warm, falling away as 1/(1+r^2) */
        fl = 0.055f / (0.055f + rr * rr * 9.0f);
        s_rad2_flare[i] = fl;
    }
}

static inline float rad2_lut(const float *t, float r)
{
    float f = r * (511.0f / 0.360f);
    int   k = (int)f;

    if (k < 0)
        return t[0];
    if (k >= 511)
        return t[511];
    return t[k] + (t[k + 1] - t[k]) * (f - (float)k);
}

/* RADIAL - the lamp room. The Fresnel lens is the subject: eight glass
 * rings round one lamp, eight iron spokes, six glazing bars between the room
 * and the sea, and the beam itself cutting across the dark. The floor is wet
 * and takes the lens back, ring by ring. */
uint32_t *look_radial_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf;
    float beat = a->beat;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    kit_build();
    rad2_tables(a);
    buf = buf_get(w, h);
    if (!buf)
        return NULL;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float dx = fx - RAD2_CX;
            float dy = fy - RAD2_CY;
            float r = sqrtf(dx * dx + dy * dy * 1.06f);
            float cr, cg, cb;

            /* the beam first: a warm shaft sweeping the room, passing the
             * glazing bars as vertical bands of shadow, brightest where it
             * leaves the lamp */
            {
                float slope = 0.34f + 0.16f * sinf(a->t * 0.45f);
                float bd = fy - (RAD2_CY + (fx - RAD2_CX) * slope);
                float beam = soft2(bd, 0.055f + 0.16f * fabsf(fx - RAD2_CX));

                beam *= 0.55f + 0.45f * a->band[0];
                cr = 0.020f + 0.30f * beam;
                cg = 0.024f + 0.24f * beam;
                cb = 0.032f + 0.12f * beam;
            }

            /* the drum: plaster over iron, cool above, warmed by the lamp */
            {
                float grain = ntex(fx * 6.0f, fy * 5.0f, 10.0f);
                float warm = soft2(r, 0.66f);

                cr += 0.014f + 0.026f * grain + 0.085f * warm;
                cg += 0.016f + 0.026f * grain + 0.050f * warm;
                cb += 0.022f + 0.028f * grain + 0.014f * warm;
                /* two iron galleries running round the wall */
                cr += 0.045f * rim2(fy - 0.155f, 0.0045f);
                cg += 0.046f * rim2(fy - 0.155f, 0.0045f);
                cb += 0.048f * rim2(fy - 0.155f, 0.0045f);
                cr += 0.030f * rim2(fy - 0.235f, 0.0040f);
                cg += 0.031f * rim2(fy - 0.235f, 0.0040f);
                cb += 0.033f * rim2(fy - 0.235f, 0.0040f);
            }

            /* the glazing bars: six uprights, dark glass either side */
            {
                float bx = fmod1(fx * 6.0f + 0.5f);
                float bar = rim2(bx, 0.030f);

                cr *= 1.0f - 0.42f * bar;
                cg *= 1.0f - 0.42f * bar;
                cb *= 1.0f - 0.42f * bar;
            }

            /* the lens: rings, eight spokes and the lamp */
            if (r < 0.365f) {
                float ring = rad2_lut(s_rad2_ring, r);
                float flare = rad2_lut(s_rad2_flare, r);
                float hot = rim2(r, 0.012f);
                float glow = soft2(r, 0.060f);
                float q = dy / (fabsf(dx) + 0.0002f);
                float sa = fabsf(q), sb = fabsf(q - 0.414f), sc = fabsf(q - 1.0f);
                float sd = fabsf(q - 2.414f);
                float spoke = rim2(sa, 0.020f) + rim2(sb, 0.016f) +
                              rim2(sc, 0.014f) + rim2(sd, 0.012f) +
                              rim2(fabsf(dx), 0.004f) + rim2(fabsf(dy), 0.004f);

                cr += (0.50f * ring + 0.95f * flare + 0.22f * spoke) *
                      (0.62f + 0.50f * beat);
                cg += (0.78f * ring + 0.88f * flare + 0.28f * spoke) *
                      (0.62f + 0.50f * beat);
                cb += (1.00f * ring + 0.72f * flare + 0.34f * spoke) *
                      (0.62f + 0.50f * beat);
                cr += 1.30f * hot + 0.30f * glow;
                cg += 1.20f * hot + 0.25f * glow;
                cb += 0.92f * hot + 0.14f * glow;
            }

            /* the floor: wet stone, the lens mirrored and broken by water */
            if (fy > RAD2_FLOOR) {
                float v = (fy - RAD2_FLOOR) / (1.0f - RAD2_FLOOR);
                float ry = 2.0f * RAD2_FLOOR - fy;
                float wob = 0.004f * sinf(fy * 90.0f + a->t * 1.6f);
                float r2x = fx - RAD2_CX + wob;
                float r2y = ry - RAD2_CY;
                float rr = sqrtf(r2x * r2x + r2y * r2y * 1.06f);
                float k = (1.0f - v) * 0.95f;
                float ring = rad2_lut(s_rad2_ring, rr);
                float flare = rad2_lut(s_rad2_flare, rr);
                float seam = rim2(fy - RAD2_FLOOR, 0.006f);

                cr += 0.55f * k * (0.55f * ring + 0.95f * flare) + 0.10f * seam;
                cg += 0.52f * k * (0.72f * ring + 0.62f * flare) + 0.11f * seam;
                cb += 0.45f * k * (0.92f * ring + 0.34f * flare) + 0.13f * seam;
            }

            buf[(size_t)y * w + x] = RGB((int)(clamp01(cr) * 255.0f),
                                         (int)(clamp01(cg) * 255.0f),
                                         (int)(clamp01(cb) * 255.0f));
        }
    }
    kit_frame(buf, w, h, 0.50f, 1.20f);
    return buf;
}

/* ================================ ORBIT ===================================
 * The ringed planet stays exactly as it was; what the brief asked for and the
 * look never had is the neon grid it hangs over. A receding plane with its
 * horizon glow under the planet, dimming the stars where the ground begins.
 */
/* the ground the planet hangs over: a plane receding to the horizon, the
 * lines spaced by depth, and a bloom where the sky meets it */
static void orbit_grid(float fx, float fy, const LookAudio *a,
                       float *r, float *g, float *b)
{
    float d = fy - 0.645f;
    float z, gx, gz, lx, lz, grid, fade, glow;

    if (d <= 0.0f)
        return;
    *r *= 0.38f;
    *g *= 0.38f;
    *b *= 0.44f;

    z = 1.0f / (d + 0.035f);
    gx = (fx - 0.5f) * z * 1.9f;
    gz = z * 0.9f;
    lx = fabsf(fmod1(gx) - 0.5f);
    lz = fabsf(fmod1(gz) - 0.5f);
    grid = 0.55f * (1.0f - sstep(0.0f, 0.055f, lx)) +
           0.90f * (1.0f - sstep(0.0f, 0.030f, lz));
    fade = sstep(0.0f, 0.055f, d) * (1.0f - sstep(0.16f, 0.30f, d));
    grid *= fade * (0.55f + 0.45f * a->band[1]);
    *r += 0.24f * grid + 0.24f * grid * (1.0f - fade);
    *g += 0.70f * grid + 0.10f * grid * (1.0f - fade);
    *b += 1.00f * grid + 0.52f * grid * (1.0f - fade);

    glow = (1.0f - sstep(0.0f, 0.045f, d)) * (0.22f + 0.30f * a->band[0]);
    *r += 0.48f * glow;
    *g += 0.10f * glow;
    *b += 0.60f * glow;
}

/* ================================ LIQUID ==================================
 * A splash crown caught at the top of its throw: a rim breaking into tongues,
 * droplets hanging above it, and the rings running out across a wet floor.
 * The floor takes the crown back, stretched and rippled.
 */
#define LQ_CX    0.500f
#define LQ_BY    0.300f
#define LQ_FLOOR 0.640f

/* LIQUID - a crown splash. The water leaves the surface in a rim, breaks
 * into nine tongues, throws droplets above itself, and lands again in rings
 * that run out across a wet floor. A magenta key on one side, a cool rim on
 * the other. */
uint32_t *look_liquid_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf;
    float beat = a->beat;
    float hi = 0.5f * a->band[5] + 0.5f * a->band[6];
    float rad = 0.120f + 0.008f * beat;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    kit_build();
    buf = buf_get(w, h);
    if (!buf)
        return NULL;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float dx = fx - LQ_CX;
            float cr, cg, cb;

            /* the room: deep aqua, a shaft of light from above */
            {
                float shaft = soft2(dx, 0.24f) * sstep(0.95f, 0.05f, fy);

                cr = 0.036f + 0.026f * shaft;
                cg = 0.090f + 0.055f * shaft;
                cb = 0.132f + 0.070f * shaft;
                cr += 0.020f * ntex(fx * 2.0f, fy * 3.0f, 7.0f);
                cg += 0.024f * ntex(fx * 2.0f, fy * 3.0f, 7.0f);
                cb += 0.030f * ntex(fx * 2.0f, fy * 3.0f, 7.0f);
            }

            /* the pool's surface between the waterline and the floor line: a
             * dark sheet that carries the crown's foot back down */
            if (fy >= LQ_BY && fy <= LQ_FLOOR) {
                float t2 = (fy - LQ_BY) / (LQ_FLOOR - LQ_BY);
                float pool = 0.100f + 0.100f * (1.0f - t2);
                float foot = soft2(dx, rad * 1.25f) * (1.0f - t2) * 0.55f;
                float lip = rim2(fy - LQ_BY, 0.010f) *
                            (0.10f + 0.90f * soft2(dx, 0.28f));

                cr = pool * 0.55f + 0.12f * foot + 0.20f * lip;
                cg = pool * 1.10f + 0.26f * foot + 0.30f * lip;
                cb = pool * 1.55f + 0.36f * foot + 0.36f * lip;
            }

            /* the crown: a sheet of water standing in a ring, torn into nine
             * fingers at its top edge. The sheet is continuous and flares as
             * it rises; the fingers are where it is tallest and thickest, the
             * bays between them thin enough to see through. Nine separate
             * upright bars is a comb - the failure this replaces - because
             * water that has left the pool is still one surface. */
            if (fy < LQ_BY + 0.060f) {
                /* The crown is a small object in a big frame: the sheet, the
                 * mouth and the beads are bounded by the crown's own box, so
                 * the rest of the sky pays for the spray only. Without this
                 * the bead loop cost fourteen square roots on every pixel of
                 * the upper frame - 254 ms for the look at 1920 instead of
                 * the 171 it was. */
                if (fabsf(dx) < rad * 1.18f && fy > LQ_BY - rad * 2.0f) {
                float u = LQ_BY - fy;               /* + above the waterline */
                float vn = dx / rad;                /* -1 at the base rim */
                float sgn = vn >= 0.0f ? 1.0f : -1.0f;
                /* the tongues lean out as they rise: a straight finger is a
                 * talon, a curved one is water that has kept its momentum */
                float lean = 0.35f * clamp01(u);
                float vshift = vn - lean * sgn;
                float across = fabsf(vn);
                /* a phase wobble, so the crests are not evenly spaced: a
                 * factory-cut zigzag is a tiara, not a splash */
                float fing = 0.5f + 0.5f * fast_cos(vshift * 25.133f +
                                                    0.55f * sinf(vshift * 7.3f));
                float vis = 1.0f - sstep(0.92f, 1.06f, across);
                float f2 = fing * fing;
                float fh = 0.60f + 0.70f * hashf((int)floorf(vshift * 4.0f + 0.5f) * 17 + 5);
                /* a slow variation across the crown, so nine tongues are not
                 * nine copies of one tongue - a periodic rim is a comb even
                 * when every finger is the right shape */
                float fvary = 0.70f + 0.50f * ntex(vn * 1.7f + 4.0f, 3.0f, 5.0f);
                /* the rim is a wave, not a saw: a crown that has just broken
                 * has rounded crests and thin troughs, and nine needle points
                 * is a comb however evenly the heights vary */
                float ftop = rad * (0.46f + 0.34f * fh * fvary * fing) *
                             (1.0f - 0.10f * across * across);
                float ytop = LQ_BY - ftop;
                /* the near lip of the cup. The base ring is an ellipse, so the
                 * front wall starts BELOW the waterline; without it the crown
                 * is a fence standing on a horizontal line, which is exactly
                 * what the gate saw. */
                float bxr = clamp01(fabsf(dx) / rad);
                float ybase = LQ_BY + 0.36f * rad * sqrtf(1.0f - bxr * bxr);
                float hfrac = (ybase - fy) / (ybase - ytop + 1e-4f);
                float streak = ntex(across * 14.0f + 2.0f,
                                    u * 2.2f - a->t * 0.30f, 6.0f);
                float wall = vis * sstep(ytop - 0.001f, ytop + 0.003f, fy) *
                             (1.0f - sstep(ybase - 0.003f, ybase + 0.003f, fy));
                float lip = rim2(fy - ytop,
                                 0.0040f + 0.0032f * fing + 0.0018f * hi) * vis *
                            (0.15f + 0.85f * f2);
                float water = wall *
                              (0.18f + 0.58f * clamp01(hfrac) + 0.14f * streak);
                float foam = rim2(fy - ybase, 0.010f) *
                             (0.55f + 0.45f * fing) * vis;

                cr += 0.080f * water + 0.66f * lip + 0.30f * foam;
                cg += 0.208f * water + 0.88f * lip + 0.44f * foam;
                cb += 0.280f * water + 1.00f * lip + 0.52f * foam;

                /* the mouth: the far wall through the opening, and the column
                 * still standing inside it */
                if (across < 0.80f) {
                    float k = (1.0f - across / 0.80f) *
                              (1.0f - clamp01(u / (rad * 0.44f)));
                    float caustic = rim2(fmod1(u * 90.0f + across * 6.0f -
                                               a->t * 0.6f) - 0.5f, 0.30f);

                    cr += (0.012f + 0.020f * caustic) * k;
                    cg += (0.036f + 0.052f * caustic) * k;
                    cb += (0.052f + 0.068f * caustic) * k;
                }

                /* the beads thrown off each finger tip, and the thread of water
                 * falling back from them */
                {
                    int bk;

                    for (bk = -3; bk <= 3; bk++) {
                        float hv = 0.72f + 0.50f * hashf(bk * 17 + 5);
                        float tt = rad * (0.07f + 1.05f * hv);
                        float vs = bk >= 0 ? 1.0f : -1.0f;
                        float bx = LQ_CX + (0.25f * (float)bk + 0.35f * tt * vs) * rad;
                        float hs = hashf(bk * 37 + 11);
                        float rise = 0.008f + 0.060f * hs * hs;
                        float by = LQ_BY - tt - rise;
                        float br = 0.0032f + 0.0030f * hs;
                        float bdx = fx - bx, bdy = fy - by;
                        float bd = sqrtf(bdx * bdx + bdy * bdy * 1.9f);

                        if (bd < br) {
                            float bead = soft2(bd, br);

                            cr += 0.62f * bead; cg += 0.76f * bead;
                            cb += 0.90f * bead;
                        }
                        {
                            float tdx = fx - bx, tdy = fy - (LQ_BY - tt);
                            float tbd = sqrtf(tdx * tdx + tdy * tdy * 1.9f);

                            if (tbd < 0.0055f) {
                                float tb = soft2(tbd, 0.0055f) * 0.42f;

                                cr += 0.55f * tb; cg += 0.68f * tb;
                                cb += 0.80f * tb;
                            }
                        }
                        if (fabsf(bdx) < 0.0012f && bdy > 0.002f &&
                            bdy < 0.008f + 0.012f * hs) {
                            float tail = (1.0f - bdy / (0.008f + 0.012f * hs)) *
                                         0.25f;

                            cr += 0.16f * tail; cg += 0.22f * tail;
                            cb += 0.28f * tail;
                        }
                    }
                }

                }

                /* fine spray around the crown: droplets that have already left
                 * the sheet. They belong to the water, so they are dense near
                 * it and gone before the eye reaches the walls - a field of
                 * dots over the whole frame is snow, which is what this was. */
                {
                    float spx = dx / (rad * 2.4f);
                    float spy = (fy - (LQ_BY - rad * 1.9f)) / (rad * 2.6f);
                    float near = 1.0f - clamp01(sqrtf(spx * spx + spy * spy));

                    if (near > 0.01f) {
                        float m1 = mote(fx, fy, 34, 22, a->t, 0.05f, 5, 0.0045f);
                        float m2 = mote(fx, fy, 21, 14, a->t, 0.08f, 13, 0.0075f);
                        float k = near * near;

                        cr += (0.60f * m1 + 0.30f * m2) * k;
                        cg += (0.72f * m1 + 0.46f * m2) * k;
                        cb += (0.86f * m1 + 0.58f * m2) * k;
                    }
                }
            }

            /* mist: the water that has left the pool and hung in the air */
            if (fy < LQ_BY) {
                float mx = dx / (rad * 2.2f);
                float my = (fy - (LQ_BY - rad * 1.6f)) / (rad * 2.6f);
                float mist = soft2(sqrtf(mx * mx + my * my), 1.0f) * 0.16f;

                cr += 0.10f * mist; cg += 0.22f * mist; cb += 0.30f * mist;
            }

            /* the floor: rings running out from the crown, the crown taken
             * back in a wobbly mirror, and the pool's own caustics. The rings
             * are flat ellipses (a floor seen at an angle), they decay with
             * distance, and two wave trains interfere - concentric, evenly
             * spaced circles at equal brightness is a target, not water. */
            if (fy > LQ_FLOOR) {
                float v = (fy - LQ_FLOOR) / (1.0f - LQ_FLOOR);
                float ry = 2.0f * LQ_FLOOR - fy;
                float sy = (ry - LQ_BY) * 1.55f;
                float rr = sqrtf(dx * dx + sy * sy);
                float dy2 = fy - LQ_BY;
                float pr = sqrtf(dx * dx + dy2 * dy2 * 9.0f);
                float wet = 1.0f - 0.55f * v;
                float wob = 0.60f + 0.40f * ntex(fx * 5.0f, fy * 5.0f - a->t * 0.10f, 6.0f);
                float decay = 1.0f - clamp01(sqrtf(dx * dx + dy2 * dy2) * 1.85f);
                float wave = rim2(fmod1(pr * 7.0f - a->t * 1.15f) - 0.5f, 0.30f) * decay;
                float wave2 = rim2(fmod1(pr * 4.0f - a->t * 0.70f + 0.5f) - 0.5f, 0.34f) * decay * 0.5f;
                float refl = rim2(rr - rad, 0.030f) * (1.0f - v) * (1.0f - v) * 0.70f;
                float seam = rim2(fy - LQ_FLOOR, 0.006f);
                float caustic = rim2(fmod1(pr * 13.0f - fy * 4.0f -
                                           a->t * 0.8f) - 0.5f, 0.30f) * decay * 0.25f;

                cr = 0.042f + 0.030f * wet * (0.60f * wave + wave2) * wob +
                     0.50f * refl + 0.10f * seam + 0.05f * caustic;
                cg = 0.078f + 0.080f * wet * (0.60f * wave + wave2) * wob +
                     0.48f * refl + 0.12f * seam + 0.09f * caustic;
                cb = 0.114f + 0.100f * wet * (0.60f * wave + wave2) * wob +
                     0.45f * refl + 0.14f * seam + 0.12f * caustic;
            }

            buf[(size_t)y * w + x] = RGB((int)(clamp01(cr) * 255.0f),
                                         (int)(clamp01(cg) * 255.0f),
                                         (int)(clamp01(cb) * 255.0f));
        }
    }
    kit_frame(buf, w, h, 0.46f, 1.30f);
    return buf;
}

/* ================================= FLAG ===================================
 * Backlit silk in a spotlight - the brief, not a national flag. A hanging cloth
 * with folds that catch a hard key from above left, fibres glowing at the
 * hem, dust in the beam and a slow sway. Rows of fold shading are functions
 * of u and v only, so they cost two sines a pixel, not a scene.
 */
#define FG_CX 0.500f

/* FLAG - backlit silk in a spotlight, the brief and not a national flag.
 * A hanging cloth with folds deep enough to hold shade, a hard key from
 * above left, a lit hem and dust turning in the beam. */
uint32_t *look_flag_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf;
    float sway = a->t * 0.30f;
    float lvl = a->level;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    kit_build();
    buf = buf_get(w, h);
    if (!buf)
        return NULL;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float u = (fx - 0.235f) / 0.530f;
            float v = (fy - 0.040f) / 0.870f;
            float cr, cg, cb;

            /* the stage: black, with the floor pool under the cloth */
            {
                float pool = soft2(fx - 0.50f, 0.44f) * sstep(0.28f, 0.95f, fy);

                cr = 0.012f + 0.018f * pool;
                cg = 0.012f + 0.015f * pool;
                cb = 0.016f + 0.012f * pool;
            }

            /* the beam: a hard cone from above, air and dust in it */
            {
                float cx = 0.46f + 0.08f * fy;
                float cone = soft2(fx - cx, 0.10f + 0.24f * fy) *
                             sstep(1.02f, 0.06f, fy);

                cr += 0.045f * cone;
                cg += 0.040f * cone;
                cb += 0.032f * cone;
                cr += 0.30f * mote(fx, fy, 24, 14, a->t, 0.03f, 21, 0.007f);
                cg += 0.27f * mote(fx, fy, 24, 14, a->t, 0.03f, 21, 0.007f);
                cb += 0.22f * mote(fx, fy, 24, 14, a->t, 0.03f, 21, 0.007f);
            }

            /* the silk */
            if (u > 0.0f && u < 1.0f && v > 0.0f && v < 1.0f) {
                float fold = 0.70f * sinf(u * 25.0f + 0.55f * sinf(v * 3.4f + sway) +
                                         sway) +
                             0.46f * sinf(u * 39.0f - v * 2.2f + sway * 1.7f);
                /* deep folds: the shade has to reach near-black or the silk
                 * reads as a flat grey sheet, which is what the gate found */
                float sh = 0.46f + 0.52f * fold;
                float key = sstep(1.10f, 0.05f, v * 0.70f + u * 0.30f);
                float weave = ntex(fx * 130.0f, fy * 160.0f, 64.0f);
                float edge = 1.0f - sstep(0.0f, 0.016f,
                                         fminf(fminf(u, 1.0f - u),
                                               fminf(v, 1.0f - v)));
                float glow = sstep(0.72f, 1.0f, u) * sstep(1.0f, 0.80f, u) *
                             sstep(0.90f, 0.0f, fabsf(v - 0.5f));

                cr += 0.90f * sh * (0.30f + 0.70f * key) + 0.030f * weave +
                      0.95f * edge + 0.30f * glow * (0.4f + lvl);
                cg += 0.82f * sh * (0.30f + 0.70f * key) + 0.026f * weave +
                      0.86f * edge + 0.24f * glow * (0.4f + lvl);
                cb += 0.68f * sh * (0.30f + 0.70f * key) + 0.022f * weave +
                      0.62f * edge + 0.12f * glow * (0.4f + lvl);
            }

            /* the boards under the hem take a thin broken reflection */
            if (fy > 0.862f) {
                float wet = (1.0f - (fy - 0.862f) / 0.138f) * 0.15f;

                cr += wet * 0.55f;
                cg += wet * 0.48f;
                cb += wet * 0.34f;
            }

            buf[(size_t)y * w + x] = RGB((int)(clamp01(cr) * 255.0f),
                                         (int)(clamp01(cg) * 255.0f),
                                         (int)(clamp01(cb) * 255.0f));
        }
    }
    kit_frame(buf, w, h, 0.50f, 1.05f);
    return buf;
}

/* ================================= WORM ===================================
 * A great segmented animal working down a trench. Its back carries the only
 * warm light in the frame; above it, far off, the surface is a pale sheet and
 * the silt drifts through both. The body's centre and thickness are functions
 * of x, so they are built once a frame and the pixel loop reads a table.
 */
static float s_worm_yc[4096];
static float s_worm_th[4096];

/* WORM - the animal is the picture: a thick segmented body arcing through
 * dark water, its back the only warm light, silt drifting through both. */
uint32_t *look_worm_render(int w, int h, const LookAudio *a)
{
    int x, y, n;
    uint32_t *buf;
    float t = a->t;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    kit_build();
    buf = buf_get(w, h);
    if (!buf)
        return NULL;
    n = w > 4096 ? 4096 : w;
    for (x = 0; x < n; x++) {
        float fx = ((float)x + 0.5f) / (float)w;

        s_worm_yc[x] = 0.600f + 0.100f * sinf(fx * 4.0f + t * 0.42f) -
                       0.030f * (fx - 0.5f);
        s_worm_th[x] = 0.115f * (0.74f + 0.26f * sinf(fx * 6.4f - t * 0.9f));
    }

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            int   ix = x < n ? x : n - 1;
            float yc = s_worm_yc[ix];
            float th = s_worm_th[ix];
            float dy = fy - yc;
            float cr, cg, cb;

            /* the water column: pale at the surface, black at the floor */
            {
                float surf = sstep(0.32f, 0.02f, fy);
                float grain = ntex(fx * 4.0f, fy * 6.0f, 10.0f);

                cr = 0.008f + 0.045f * surf + 0.010f * grain;
                cg = 0.020f + 0.080f * surf + 0.014f * grain;
                cb = 0.030f + 0.100f * surf + 0.018f * grain;
                if (fy < 0.20f) {
                    float ca = rim2(fmod1(fx * 9.0f + fy * 4.0f + t * 0.12f) -
                                     0.5f, 0.10f) * sstep(0.20f, 0.02f, fy);

                    cr += 0.05f * ca; cg += 0.10f * ca; cb += 0.11f * ca;
                }
            }

            /* the body: filled, coloured, banded, with a lit back */
            {
                float body = soft2(dy, th * 1.10f);
                float back = rim2(dy + th * 0.62f, th * 0.40f);
                float under = rim2(dy - th * 0.85f, th * 0.60f);
                float seg = 0.82f + 0.18f * fmod1(fx * 34.0f - t * 1.3f);
                float spec = soft2(fx - 0.620f, 0.028f) *
                             soft2(dy + th * 0.62f, th * 0.70f);

                cr += body * (0.085f * seg + 0.42f * back) + 0.24f * back +
                      0.06f * under + 0.85f * spec;
                cg += body * (0.150f * seg + 0.62f * back) + 0.40f * back +
                      0.09f * under + 0.47f * spec;
                cb += body * (0.125f * seg + 0.48f * back) + 0.26f * back +
                      0.13f * under + 0.26f * spec;
            }

            /* silt */
            {
                float s1 = mote(fx, fy, 24, 13, t, 0.02f, 3, 0.007f);
                float s2 = mote(fx, fy, 15, 9, t, 0.04f, 8, 0.012f);

                cr += 0.30f * s1 + 0.12f * s2;
                cg += 0.32f * s1 + 0.14f * s2;
                cb += 0.26f * s1 + 0.16f * s2;
            }

            buf[(size_t)y * w + x] = RGB((int)(clamp01(cr) * 255.0f),
                                         (int)(clamp01(cg) * 255.0f),
                                         (int)(clamp01(cb) * 255.0f));
        }
    }
    kit_frame(buf, w, h, 0.56f, 1.20f);
    return buf;
}

/* =============================== DANCE 2 ===================================
 * The basement lab: concrete, pipes, three hanging lamps and three dancers
 * mid-move under them. Each figure is a capsule body, a head and four limbs
 * drawn only inside its own box, so the room can stay expensive and the
 * silhouettes stay cheap.
 */
/* the floor: wet concrete, the lamps in it, and the feet's shadows */
static void dance2_floor(float fx, float fy, const LookAudio *a,
                         float *r, float *g, float *b)
{
    float v = (fy - 0.700f) / 0.300f;
    float sheen = (1.0f - v) * 0.55f;
    int i;

    *r = 0.020f + 0.030f * sheen;
    *g = 0.022f + 0.030f * sheen;
    *b = 0.028f + 0.034f * sheen;
    for (i = 0; i < 3; i++) {
        float lx = 0.26f + 0.23f * (float)i;
        float pool = soft2(fx - lx, 0.055f) * (1.0f - v);

        *r += 0.16f * pool;
        *g += 0.13f * pool;
        *b += 0.08f * pool;
    }
    /* the hazard dashes painted along the stage edge */
    {
        float dash = rim2(fy - 0.742f, 0.006f) *
                     rim2(fmod1(fx * 26.0f) - 0.5f, 0.26f);

        *r += 0.30f * dash;
        *g += 0.21f * dash;
        *b += 0.04f * dash;
    }
    (void)a;
}

/* one dancer, filled: a head, a tapered torso and four limbs, all dark
 * against the room with a lit edge where a lamp finds the shoulder */
static void dance2_figure(float fx, float fy, float bx, float by, float hgt,
                          float phase, float *r, float *g, float *b)
{
    float sh_y = by - 0.80f * hgt;      /* shoulders */
    float wa_y = by - 0.40f * hgt;      /* waist */
    float hd_y = by - 0.915f * hgt;     /* screen centre */
    float hw = 0.052f * hgt, hh = 0.030f * hgt;
    float chest = 0.046f * hgt, waist = 0.032f * hgt;
    float body = 0.0f, lit = 0.0f, slit = 0.0f, steel = 0.0f;
    float sway = 0.010f * hgt * sinf(phase * 0.9f);
    float a1 = 0.55f * sinf(phase), a2 = 0.40f * sinf(phase + 1.9f);
    int s;

    /* torso: a barrel, not a stick - a wide chest over a narrow waist */
    {
        float d1 = seg_dist(fx, fy, bx + sway, sh_y, bx + sway * 0.6f, wa_y);
        float d2 = seg_dist(fx, fy, bx + sway * 0.6f, wa_y, bx, by - 0.34f * hgt);

        body += soft2(d1, chest) + soft2(d2, waist);
        lit  += rim2(d1 - chest * 0.92f, 0.0035f);
    }
    /* screen head: a dark box with one bright slit, and a thin antenna */
    if (fabsf(fx - (bx + sway)) < hw * 1.2f && fy > hd_y - hh * 1.3f &&
        fy < by - 0.86f * hgt) {
        float dx = fabsf(fx - (bx + sway)) / hw, dy = fabsf(fy - hd_y) / hh;
        float box = sstep(1.10f, 0.94f, dx > dy ? dx : dy);

        steel += box;
        slit  += box * sstep(0.34f, 0.06f, fabsf(fy - hd_y + hh * 0.12f)) *
                 sstep(1.0f, 0.6f, dx);
        steel += rim2(fx - (bx + sway), 0.0016f) * box;
    }
    lit += rim2(fx - (bx + sway) - 0.004f, 0.0022f) *
           rim2(fy - (by - 0.990f * hgt), 0.014f) * 0.7f;
    /* arms: upper and fore, elbow bent, ending in a gripper */
    for (s = -1; s <= 1; s += 2) {
        float ang = (s < 0 ? a1 : a2);
        float ex = bx + sway + (float)s * (chest + 0.020f * hgt) - 0.012f * hgt * ang;
        float ey = sh_y + 0.075f * hgt + 0.020f * hgt * ang;
        float hx = ex + (float)s * 0.045f * hgt;
        float hy = ey + 0.035f * hgt - 0.030f * hgt * ang;
        float d1 = seg_dist(fx, fy, bx + sway + (float)s * chest * 0.8f,
                            sh_y + 0.012f * hgt, ex, ey);
        float d2 = seg_dist(fx, fy, ex, ey, hx, hy);
        float grip = rim2(seg_dist(fx, fy, hx, hy,
                                   hx + (float)s * 0.012f * hgt,
                                   hy + 0.012f * hgt), 0.0025f);

        body += 0.5f * soft2(d1, 0.024f * hgt) + 0.5f * soft2(d2, 0.022f * hgt);
        lit  += rim2(d1 - 0.024f * hgt, 0.0022f) +
                rim2(d2 - 0.022f * hgt, 0.0022f) + grip;
    }
    /* legs: hip, a knee ball, a shin, a flat foot */
    for (s = -1; s <= 1; s += 2) {
        float kx = bx + (float)s * 0.016f * hgt + 0.010f * hgt * sinf(phase + (float)s);
        float ky = by - 0.19f * hgt;
        float fx2 = bx + (float)s * 0.020f * hgt;
        float d1 = seg_dist(fx, fy, bx + (float)s * 0.012f * hgt,
                            wa_y - 0.02f * hgt, kx, ky);
        float d2 = seg_dist(fx, fy, kx, ky, fx2, by - 0.008f * hgt);
        float foot = rim2(fx - fx2, 0.014f * hgt) *
                     rim2(fy - by + 0.004f, 0.004f * hgt);

        body += 0.5f * soft2(d1, 0.028f * hgt) + 0.5f * soft2(d2, 0.024f * hgt);
        lit  += rim2(d1 - 0.028f * hgt, 0.0022f) +
                rim2(d2 - 0.024f * hgt, 0.0022f) + 0.6f * foot;
    }

    *r += steel * 0.20f + body * 0.34f + lit * 0.30f + slit * 0.26f;
    *g += steel * 0.23f + body * 0.36f + lit * 0.32f + slit * 0.44f;
    *b += steel * 0.28f + body * 0.40f + lit * 0.34f + slit * 0.50f;
}

uint32_t *look_dance2_render(int w, int h, const LookAudio *a)
{
    int x, y;
    uint32_t *buf;
    float t = a->t;

    if (w <= 0 || h <= 0)
        return NULL;
    lut_build();
    kit_build();
    buf = buf_get(w, h);
    if (!buf)
        return NULL;

    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)h;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)w;
            float cr, cg, cb;

            /* back wall: a roller shutter - horizontal ribs to the ceiling */
            {
                float rib = 0.5f + 0.5f * sinf(fy * 6.2831853f * 34.0f);
                float shade = 0.032f + 0.040f * rib * rib;
                float seam = rim2(fmod1(fx * 9.0f) - 0.5f, 0.010f) * 0.005f;

                cr = shade * 0.92f - seam;
                cg = shade * 1.00f - seam;
                cb = shade * 1.18f - seam;
            }
            /* the shutter's top rail and a strip light at each edge */
            {
                float rail = rim2(fy - 0.045f, 0.012f);
                float strip = (rim2(fx - 0.055f, 0.006f) + rim2(fx - 0.945f, 0.006f)) *
                              sstep(0.050f, 0.075f, fy);

                cr += 0.09f * rail + 0.34f * strip;
                cg += 0.10f * rail + 0.36f * strip;
                cb += 0.12f * rail + 0.40f * strip;
            }

            /* one lamp over each dancer, the cone widening with depth */
            {
                int i;

                for (i = 0; i < 3; i++) {
                    float lx = 0.24f + 0.26f * (float)i;
                    float rad = 0.010f + 0.130f * (fy - 0.10f);
                    float cone = soft2(fx - lx, rad) * sstep(0.93f, 0.12f, fy) *
                                 (0.45f + 0.55f * a->band[i * 2]);
                    float bulb = rim2(fx - lx, 0.005f) * rim2(fy - 0.100f, 0.005f);

                    cr += 0.10f * cone + 0.55f * bulb;
                    cg += 0.11f * cone + 0.46f * bulb;
                    cb += 0.14f * cone + 0.24f * bulb;
                }
            }

            /* the three dancers, each only inside its own box */
            {
                int i;

                for (i = 0; i < 3; i++) {
                    float bx = 0.24f + 0.26f * (float)i;
                    float by = 0.702f;
                    float hgt = (i == 1) ? 0.380f : 0.245f + 0.020f * (float)i;

                    if (fabsf(fx - bx) < 0.150f && fy > by - hgt - 0.03f &&
                        fy < by + 0.02f)
                        dance2_figure(fx, fy, bx, by, hgt,
                                      t * (1.7f + 0.3f * (float)i) + (float)i,
                                      &cr, &cg, &cb);
                }
            }

            /* the floor: wet concrete, the lamps in it, the feet's shadows */
            if (fy > 0.700f) {
                float fr, fg, fb;

                dance2_floor(fx, fy, a, &fr, &fg, &fb);
                cr = fr; cg = fg; cb = fb;
            }

            buf[(size_t)y * w + x] = RGB((int)(clamp01(cr) * 255.0f),
                                         (int)(clamp01(cg) * 255.0f),
                                         (int)(clamp01(cb) * 255.0f));
        }
    }
    kit_frame(buf, w, h, 0.54f, 1.30f);
    return buf;
}

/* ---- the register -------------------------------------------------------- */

static const struct { const char *name; LookFn fn; } s_looks[] = {
    { "PULSE",      look_pulse_render      },
    { "SPECTRUM",   look_spectrum_render   },
    { "RADIAL",     look_radial_render     },
    { "WAVEFORM",   look_waveform_render   },
    { "MIRROR",     look_mirror_render     },
    { "BLOCKS",     look_blocks_render     },
    { "SCOPE",      look_scope_render      },
    { "ORBIT",      look_orbit_render      },
    { "LIQUID",     look_liquid_render     },
    { "NEON",       look_neon_render       },
    { "FLAG",       look_flag_render       },
    { "DANCE",      look_dance_render      },
    { "WORM",       look_worm_render       },
    { "WINDMILL",   look_windmill_render   },
    { "DANCE 2",    look_dance2_render     },
    { "DANCE 3",    look_dance3_render     },
    { "RAVE DJ",    look_rave_render       },
    { "TESSERACT",  look_tesseract_render  },
    { "AURORA",     look_aurora_render     },
    { "RAIN",       look_rain_render       },
    { "SOLAR",      look_solar_render      },
    { "CIRCUIT",    look_circuit_render    },
    { "SYNTHWAVE",  look_synthwave_render  },
};

/* ---- the finish: bloom, then dither --------------------------------------
 *
 * Every look is drawn at a third of the canvas, and whatever the look put on
 * the screen, the last thing that happens is the same for all eighteen: the
 * brightest pixels are lifted out at quarter resolution, softened into a halo
 * and added back, and the frame is dithered on the way to 8 bits.
 *
 * This is what separates a picture that was drawn from a picture that was
 * rendered. Without a halo an emitted edge is a hard line of pixels; with one
 * the bright thing appears to affect the air around it, which is the single
 * strongest realism cue this renderer has. The dither is the other half: the
 * looks are mostly long, slow gradients, and truncating those to 8 bits is what
 * put visible steps in the sky of every frame.
 */
#define BLOOM_DIV 2

static float *s_bl;                 /* 4 planes: bright, tmp, bright2, tmp2 */
static int    s_blw, s_blh;
static float *s_lux;                /* the combined halo, w x bh */
static int    s_luxw, s_luxh;

static float *bl_plane(int i)
{
    return s_bl + (size_t)i * (size_t)s_blw * (size_t)s_blh * 3u;
}

static void blur_h(float *img, float *tmp, int w, int h, int r)
{
    float inv = 1.0f / (float)(2 * r + 1);
    int x, y, i;

    for (y = 0; y < h; y++) {
        const float *s = img + (size_t)y * w * 3u;
        float *d = tmp + (size_t)y * w * 3u;
        float acc[3] = {0, 0, 0};

        for (i = -r; i <= r; i++) {
            int xi = i < 0 ? 0 : (i > w - 1 ? w - 1 : i);

            acc[0] += s[xi * 3]; acc[1] += s[xi * 3 + 1]; acc[2] += s[xi * 3 + 2];
        }
        for (x = 0; x < w; x++) {
            int xa = x - r, xb = x + r + 1;

            d[x * 3] = acc[0] * inv;
            d[x * 3 + 1] = acc[1] * inv;
            d[x * 3 + 2] = acc[2] * inv;
            if (xa < 0) xa = 0;
            if (xb > w - 1) xb = w - 1;
            acc[0] += s[xb * 3] - s[xa * 3];
            acc[1] += s[xb * 3 + 1] - s[xa * 3 + 1];
            acc[2] += s[xb * 3 + 2] - s[xa * 3 + 2];
        }
    }
}

static void blur_v(float *img, float *tmp, int w, int h, int r)
{
    float inv = 1.0f / (float)(2 * r + 1);
    int x, y, i;

    for (x = 0; x < w; x++) {
        float acc[3] = {0, 0, 0};

        for (i = -r; i <= r; i++) {
            int yi = i < 0 ? 0 : (i > h - 1 ? h - 1 : i);
            const float *s = img + ((size_t)yi * w + x) * 3u;

            acc[0] += s[0]; acc[1] += s[1]; acc[2] += s[2];
        }
        for (y = 0; y < h; y++) {
            int ya = y - r, yb = y + r + 1;
            float *d = tmp + ((size_t)y * w + x) * 3u;

            d[0] = acc[0] * inv;
            d[1] = acc[1] * inv;
            d[2] = acc[2] * inv;
            if (ya < 0) ya = 0;
            if (yb > h - 1) yb = h - 1;
            {
                const float *sa = img + ((size_t)ya * w + x) * 3u;
                const float *sb = img + ((size_t)yb * w + x) * 3u;

                acc[0] += sb[0] - sa[0];
                acc[1] += sb[1] - sa[1];
                acc[2] += sb[2] - sa[2];
            }
        }
    }
}

static void blur_twice(float *img, float *tmp, int w, int h, int r)
{
    blur_h(img, tmp, w, h, r);
    blur_v(tmp, img, w, h, r);
}

__attribute__((unused)) static void bl_sample(const float *p, int w, int h, float fx, float fy,
                      float *r, float *g, float *b)
{
    int x0, y0;
    float tx, ty;
    const float *a, *c, *d, *e;

    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (fx > (float)(w - 1)) fx = (float)(w - 1);
    if (fy > (float)(h - 1)) fy = (float)(h - 1);
    x0 = (int)fx;
    y0 = (int)fy;
    if (x0 > w - 2) x0 = w - 2 > 0 ? w - 2 : 0;
    if (y0 > h - 2) y0 = h - 2 > 0 ? h - 2 : 0;
    tx = fx - (float)x0;
    ty = fy - (float)y0;
    a = p + ((size_t)y0 * w + x0) * 3u;
    c = p + ((size_t)y0 * w + (x0 + 1 < w ? x0 + 1 : x0)) * 3u;
    d = p + ((size_t)(y0 + 1 < h ? y0 + 1 : y0) * w + x0) * 3u;
    e = p + ((size_t)(y0 + 1 < h ? y0 + 1 : y0) * w +
            (x0 + 1 < w ? x0 + 1 : x0)) * 3u;
    *r = (a[0] * (1 - tx) + c[0] * tx) * (1 - ty) +
         (d[0] * (1 - tx) + e[0] * tx) * ty;
    *g = (a[1] * (1 - tx) + c[1] * tx) * (1 - ty) +
         (d[1] * (1 - tx) + e[1] * tx) * ty;
    *b = (a[2] * (1 - tx) + c[2] * tx) * (1 - ty) +
         (d[2] * (1 - tx) + e[2] * tx) * ty;
}

static void frame_post(uint32_t *buf, int w, int h)
{
    static const unsigned char bayer[16] = {
        0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5
    };
    int bw = (w + BLOOM_DIV - 1) / BLOOM_DIV;
    int bh = (h + BLOOM_DIV - 1) / BLOOM_DIV;
    float *narrow, *ntmp, *wide, *wtmp;
    int x, y;

    if (bw < 4 || bh < 4)
        return;
    if (s_blw != bw || s_blh != bh) {
        free(s_bl);
        s_bl = (float *)malloc(sizeof(float) * (size_t)bw * (size_t)bh * 3u * 4u);
        s_blw = s_bl ? bw : 0;
        s_blh = s_bl ? bh : 0;
        if (!s_bl)
            return;
    }
    narrow = bl_plane(0);
    ntmp   = bl_plane(1);
    wide   = bl_plane(2);
    wtmp   = bl_plane(3);

    /* bright pass at quarter res: only what is genuinely hot is allowed to
     * bleed - a threshold any lower turns the whole sky into a glow */
    for (y = 0; y < bh; y++) {
        for (x = 0; x < bw; x++) {
            int sx, sy, n = 0;
            float ar = 0, ag = 0, ab = 0, lum, k;
            float *o = narrow + ((size_t)y * bw + x) * 3u;

            for (sy = 0; sy < BLOOM_DIV; sy++) {
                int py = y * BLOOM_DIV + sy;

                if (py >= h) break;
                for (sx = 0; sx < BLOOM_DIV; sx++) {
                    int px = x * BLOOM_DIV + sx;
                    uint32_t c;

                    if (px >= w) break;
                    c = buf[(size_t)py * w + px];
                    ar += (float)((c >> 16) & 255);
                    ag += (float)((c >> 8) & 255);
                    ab += (float)(c & 255);
                    n++;
                }
            }
            if (n > 0) { ar /= (float)n; ag /= (float)n; ab /= (float)n; }
            ar /= 255.0f; ag /= 255.0f; ab /= 255.0f;
            lum = 0.2126f * ar + 0.7152f * ag + 0.0722f * ab;
            k = sstep(0.52f, 0.95f, lum);
            o[0] = ar * k; o[1] = ag * k; o[2] = ab * k;
            wide[((size_t)y * bw + x) * 3u + 0] = o[0];
            wide[((size_t)y * bw + x) * 3u + 1] = o[1];
            wide[((size_t)y * bw + x) * 3u + 2] = o[2];
        }
    }

    /* A tight halo for the core of each light and a wide one for its field.
     * Three box passes, not two: two box passes leave a square-cornered halo
     * that turned every small bright point into a visible slab. */
    blur_twice(narrow, ntmp, bw, bh, 2);
    blur_twice(narrow, ntmp, bw, bh, 3);
    blur_twice(wide, wtmp, bw, bh, 5);
    blur_twice(wide, wtmp, bw, bh, 6);

    /* One field, not two. The tight and wide halos are combined once at bloom
     * resolution, so the full-resolution pass samples a single field instead of
     * two. Both hops were linear in the same samples, so combining before the
     * upsample draws the same picture as combining after it - and one bilinear
     * lookup per pixel becomes two cheap 2-tap hops, paid once per row. */
    for (y = 0; y < bh; y++) {
        for (x = 0; x < bw; x++) {
            const float *n = narrow + ((size_t)y * bw + x) * 3u;
            const float *wd = wide + ((size_t)y * bw + x) * 3u;
            float *o = ntmp + ((size_t)y * bw + x) * 3u;

            o[0] = 0.36f * n[0] + 0.24f * wd[0];
            o[1] = 0.36f * n[1] + 0.24f * wd[1];
            o[2] = 0.36f * n[2] + 0.24f * wd[2];
        }
    }
    if (s_luxw != w || s_luxh != bh) {
        free(s_lux);
        s_lux = (float *)malloc(sizeof(float) * (size_t)w * (size_t)bh * 3u);
        s_luxw = s_lux ? w : 0;
        s_luxh = s_lux ? bh : 0;
        if (!s_lux)
            return;
    }
    /* across first, at bloom height */
    for (y = 0; y < bh; y++) {
        const float *s = ntmp + (size_t)y * bw * 3u;
        float *d = s_lux + (size_t)y * w * 3u;

        for (x = 0; x < w; x++) {
            float fx = ((float)x + 0.5f) / (float)BLOOM_DIV - 0.5f;
            int x0, x1;
            float tx;

            if (fx < 0) fx = 0;
            if (fx > (float)(bw - 1)) fx = (float)(bw - 1);
            x0 = (int)fx;
            tx = fx - (float)x0;
            x1 = x0 + 1 < bw ? x0 + 1 : x0;
            d[x * 3]     = s[x0 * 3]     + (s[x1 * 3]     - s[x0 * 3])     * tx;
            d[x * 3 + 1] = s[x0 * 3 + 1] + (s[x1 * 3 + 1] - s[x0 * 3 + 1]) * tx;
            d[x * 3 + 2] = s[x0 * 3 + 2] + (s[x1 * 3 + 2] - s[x0 * 3 + 2]) * tx;
        }
    }
    /* then down, once per pixel: one 2-row blend, the dither, the clamp */
    for (y = 0; y < h; y++) {
        float fy = ((float)y + 0.5f) / (float)BLOOM_DIV - 0.5f;
        int y0, y1;
        float ty;
        const float *r0, *r1;

        if (fy < 0) fy = 0;
        if (fy > (float)(bh - 1)) fy = (float)(bh - 1);
        y0 = (int)fy;
        ty = fy - (float)y0;
        y1 = y0 + 1 < bh ? y0 + 1 : y0;
        r0 = s_lux + (size_t)y0 * w * 3u;
        r1 = s_lux + (size_t)y1 * w * 3u;
        for (x = 0; x < w; x++) {
            uint32_t c = buf[(size_t)y * w + x];
            float lr = r0[x * 3]     + (r1[x * 3]     - r0[x * 3])     * ty;
            float lg = r0[x * 3 + 1] + (r1[x * 3 + 1] - r0[x * 3 + 1]) * ty;
            float lb = r0[x * 3 + 2] + (r1[x * 3 + 2] - r0[x * 3 + 2]) * ty;
            float d = ((float)bayer[((y & 3) << 2) | (x & 3)] + 0.5f) / 16.0f - 0.5f;
            int ir = (c >> 16) & 255, ig = (c >> 8) & 255, ib = c & 255;

            d /= 255.0f;
            ir = clamp01((float)ir / 255.0f + lr + d) * 255.0f;
            ig = clamp01((float)ig / 255.0f + lg + d) * 255.0f;
            ib = clamp01((float)ib / 255.0f + lb + d) * 255.0f;
            buf[(size_t)y * w + x] = RGB(ir, ig, ib);
        }
    }
}

int look_count(void)
{
    return (int)(sizeof s_looks / sizeof s_looks[0]);
}

const char *look_name(int i)
{
    if (i < 0 || i >= look_count())
        i = 0;
    return s_looks[i].name;
}

uint32_t *look_render(int i, int w, int h, const LookAudio *a)
{
    uint32_t *buf;

    if (i < 0 || i >= look_count())
        i = 0;
    buf = s_looks[i].fn(w, h, a);
    if (buf)
        frame_post(buf, w, h);
    return buf;
}

void look_blit(Canvas *c, const uint32_t *src, int sw, int sh,
               int x, int y, int w, int h)
{
    int i, j;

    if (!src || sw <= 0 || sh <= 0 || w <= 0 || h <= 0)
        return;
    for (j = 0; j < h; j++) {
        float sy = (j + 0.5f) * sh / h - 0.5f;
        int y0 = (int)floorf(sy);
        float fy = sy - y0;

        if (y0 < 0) y0 = 0;
        if (y0 >= sh - 1) { y0 = sh - 1; fy = 0; }
        for (i = 0; i < w; i++) {
            float sx = (i + 0.5f) * sw / w - 0.5f;
            int x0 = (int)floorf(sx);
            float fx = sx - x0;
            uint32_t a, b, d, e;
            int r, g, bl;

            if (x0 < 0) x0 = 0;
            if (x0 >= sw - 1) { x0 = sw - 1; fx = 0; }
            a = src[(size_t)y0 * sw + x0];
            b = src[(size_t)y0 * sw + (x0 + 1 < sw ? x0 + 1 : x0)];
            d = src[(size_t)(y0 + 1 < sh ? y0 + 1 : y0) * sw + x0];
            e = src[(size_t)(y0 + 1 < sh ? y0 + 1 : y0) * sw + (x0 + 1 < sw ? x0 + 1 : x0)];
            r = (int)(((a >> 16 & 255) * (1 - fx) + (b >> 16 & 255) * fx) * (1 - fy) +
                      ((d >> 16 & 255) * (1 - fx) + (e >> 16 & 255) * fx) * fy);
            g = (int)(((a >> 8 & 255) * (1 - fx) + (b >> 8 & 255) * fx) * (1 - fy) +
                      ((d >> 8 & 255) * (1 - fx) + (e >> 8 & 255) * fx) * fy);
            bl = (int)(((a & 255) * (1 - fx) + (b & 255) * fx) * (1 - fy) +
                       ((d & 255) * (1 - fx) + (e & 255) * fx) * fy);
            if (x >= 0 && y >= 0 && x + i < c->w && y + j < c->h)
                c->px[(size_t)(y + j) * c->w + (x + i)] = RGB(r, g, bl);
        }
    }
}
