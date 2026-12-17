/* theme.c - the seven rooms the shell can be drawn in, and the colour wheel.
 *
 * Every role is read by screens.c through theme_current(); nothing in a screen
 * names a colour of its own. The values are sRGB hex, and text/dim/micro/accent
 * are all checked against bg_bot by tools/check-contrast.py before a package is
 * allowed to exist.
 *
 * Six dark rooms and one light. The light one is not an inversion: the shell's
 * lips and highlights are a role of their own (`lip`), white on a dark room and
 * ink on a light one, so the same material system works in both. v173 added
 * that role, the second and third accents, and Daylight.
 *
 * The wheel (2026-11-29, at the owner's ask: "pick every colour instead of just
 * seven"): a pick rotates every accent's hue by the same angle from the room's
 * own accent and scales its saturation, so the palette keeps its relationships
 * (three accents stay three accents) while the hue is free. Saturation is free;
 * lightness is NOT - each accent is nudged in value until it clears 4.5:1
 * against both card surfaces, because a wheel that can pick an unreadable green
 * is a wheel that ships unreadable text. The wheel itself shows the pick before
 * that nudge; the swatches beside it show what the shell will actually draw.
 */
#include "theme.h"
#include <math.h>
#include <stdio.h>

static const Theme k_themes[] = {
    /* name        bg_top   bg_bot   surf     surf2    raise    txt      sub      mute     acc      acc_d    acc2     acc3     lip      */
    { "Midnight",  0x070A10, 0x0C111A, 0x111720, 0x171E29, 0x1C2532, 0xEDF1F6, 0x98A5B6, 0x7C8A9A, 0x4FE0B0, 0x1E5C4A, 0x7C8CFF, 0xF0B663, 0xFFFFFF },
    { "Ember",     0x120B08, 0x1C120D, 0x251812, 0x2F2018, 0x3A291F, 0xF6EFE7, 0xBEAA99, 0xAA988C, 0xF5A642, 0x603A18, 0x78A0F0, 0xF0CE78, 0xFFFFFF },
    { "Forest",    0x080F0B, 0x0F1A13, 0x15211A, 0x1C2B22, 0x25372B, 0xECF4ED, 0xA4BBAA, 0x94A898, 0x84D680, 0x24582E, 0x8CAAFA, 0xE8C46E, 0xFFFFFF },
    { "Coast",     0x060C14, 0x0A1420, 0x101B2A, 0x162334, 0x1D2E42, 0xEBF3FA, 0x9CB0C4, 0x8EA2B6, 0x5EB2FF, 0x1C4266, 0x8296FF, 0x78DCC8, 0xFFFFFF },
    { "Rose",      0x11080E, 0x1C0F17, 0x24151F, 0x2E1C28, 0x3A2532, 0xF8EEF4, 0xC2A7B7, 0xA08596, 0xFF84AA, 0x64283E, 0xAA96FF, 0xFABE78, 0xFFFFFF },
    { "Mono",      0x080808, 0x0E0E0E, 0x141414, 0x1B1B1B, 0x242424, 0xFFFFFF, 0xC4C4C4, 0x9E9E9E, 0xFFFFFF, 0x5C5C5C, 0xDCDCDC, 0x969696, 0xFFFFFF },
    /* The light room. Surfaces are paper, type is ink, the lips are ink too, and
     * the accent is a deep green rather than a bright one: a saturated accent on
     * white loses contrast, which is the mistake a naive inversion makes. */
    { "Daylight",  0xFAFAFC, 0xEEF0F4, 0xFFFFFF, 0xF6F7FA, 0xE8EBF0, 0x181C22, 0x4A5460, 0x545C66, 0x106E5C, 0xBFD8D0, 0x3456B4, 0x844A04, 0x0A0C10 },
    /* Plain Jane. Every surface is a neutral and the accents are grey, so the
     * room is colourless on purpose - and the wheel or the RGB drift is the only
     * thing that puts a colour in it. "Plain" should still be able to be blue. */
    { "Plain",     0x0B0B0C, 0x121214, 0x17171A, 0x1D1D21, 0x25252A, 0xF2F2F4, 0xA8A8AE, 0x8C8C93, 0xC9C9CF, 0x4A4A50, 0xD6D6DB, 0xE8E8EC, 0xFFFFFF }
};


static int s_theme = 0;

/* THEME_PRESET means "the room's own accents". Anything else is a wheel pick. */
static int s_hue = THEME_PRESET;
static int s_sat = 0;

int theme_count(void)
{
    /* eight: seven named rooms and Plain, which is the colourless one the wheel
     * is allowed to paint. */
    return 8;
}

const Theme *theme_at(int i)
{
    if (i < 0 || i >= theme_count())
        return &k_themes[0];
    return &k_themes[i];
}

/* ---- colour maths, 8-bit in, 8-bit out ---------------------------------- */

static void hsv_of(uint32_t c, int *h, int *s, int *v)
{
    int r = (int)((c >> 16) & 255), g = (int)((c >> 8) & 255), b = (int)(c & 255);
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int d  = mx - mn;

    *v = mx;
    *s = mx == 0 ? 0 : d * 100 / mx;
    if (d == 0) { *h = 0; return; }
    if (mx == r)      *h = (60 * (g - b) / d + 360) % 360;
    else if (mx == g) *h = 60 * (b - r) / d + 120;
    else              *h = 60 * (r - g) / d + 240;
}

static uint32_t rgb_of_hsv(int h, int s, int v)
{
    int hi, f, p, q, t, r, g, b;

    while (h < 0) h += 360;
    h %= 360;
    if (s < 0) s = 0;
    if (s > 100) s = 100;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    hi = (h / 60) % 6;
    f = h % 60;
    p = v * (100 - s) / 100;
    q = v * (100 - s * f / 60) / 100;
    t = v * (100 - s * (60 - f) / 60) / 100;
    switch (hi) {
    case 0:  r = v; g = t; b = p; break;
    case 1:  r = q; g = v; b = p; break;
    case 2:  r = p; g = v; b = t; break;
    case 3:  r = p; g = q; b = v; break;
    case 4:  r = t; g = p; b = v; break;
    default: r = v; g = p; b = q; break;
    }
    return 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

/* sRGB luminance, tabulated once so no libm call sits in the pick path. */
static double s_lin[256];
static int    s_lin_ready = 0;

static void lin_ready(void)
{
    int i;

    if (s_lin_ready) return;
    for (i = 0; i < 256; i++) {
        double x = i / 255.0;

        s_lin[i] = x <= 0.03928 ? x / 12.92 : pow((x + 0.055) / 1.055, 2.4);
    }
    s_lin_ready = 1;
}

static double lum_of(uint32_t c)
{
    lin_ready();
    return 0.2126 * s_lin[(c >> 16) & 255] + 0.7152 * s_lin[(c >> 8) & 255] +
           0.0722 * s_lin[c & 255];
}

static double ratio_of(double a, double b)
{
    double hi = a > b ? a : b, lo = a < b ? a : b;

    return (hi + 0.05) / (lo + 0.05);
}

/* Nudge an accent in value until it clears the floor on both card surfaces.
 * The hue and saturation the person picked are left alone; only brightness
 * moves, and it moves in the direction the room allows. */
static uint32_t readable(uint32_t c, uint32_t bg, uint32_t bg2)
{
    int h, s, v, i;
    double lb = lum_of(bg);
    int dir = lb < 0.5 ? 2 : -2;     /* a dark room lifts, a light one drops */

    hsv_of(c, &h, &s, &v);
    for (i = 0; i < 400; i++) {
        uint32_t t = rgb_of_hsv(h, s, v);

        if (ratio_of(lum_of(t), lum_of(bg)) >= 4.55 &&
            ratio_of(lum_of(t), lum_of(bg2)) >= 4.55)
            return t;
        v += dir;
        /* Value alone cannot save a saturated blue on a dark card: it tops out
         * around 2:1. When it is spent, colour gives way - the pick keeps its
         * hue and gives up strength, which is the only honest way to keep a
         * full wheel readable. */
        if (v > 255 || v < 0) {
            v = lb < 0.5 ? 255 : 0;
            s -= 3;
            if (s < 0)
                break;
        }
    }
    return rgb_of_hsv(h, 0, lb < 0.5 ? 255 : 0);
}

static uint32_t shifted(uint32_t c, int d_hue, int sat_mul)
{
    int h, s, v;

    hsv_of(c, &h, &s, &v);
    h = (h + d_hue + 720) % 360;
    s = s * sat_mul / 100;
    if (s > 100) s = 100;
    return rgb_of_hsv(h, s, v);
}

/* ---- the pick ----------------------------------------------------------- */

static int s_live = 0;
static Theme s_pick;
static char  s_pick_name[32];

const Theme *theme_current(void)
{
    const Theme *base;
    int d_hue, sat_mul, h, s, v;

    if (s_hue == THEME_PRESET)
        return &k_themes[s_theme];

    base = &k_themes[s_theme];
    hsv_of(base->acc, &h, &s, &v);
    (void)v;
    d_hue = s_hue - h;
    sat_mul = s < 8 ? 100 : s_sat * 100 / s;

    s_pick = *base;
    s_pick.acc  = readable(shifted(base->acc,  d_hue, sat_mul), base->surf, base->surf2);
    s_pick.acc2 = readable(shifted(base->acc2, d_hue, sat_mul), base->surf, base->surf2);
    s_pick.acc3 = readable(shifted(base->acc3, d_hue, sat_mul), base->surf, base->surf2);
    s_pick.acc_d = shifted(base->acc_d, d_hue, sat_mul);
    snprintf(s_pick_name, sizeof(s_pick_name), "Wheel %d", s_hue);
    s_pick.name = s_pick_name;
    s_live = 1;
    return &s_pick;
}

int theme_index(void)
{
    return s_theme;
}

void theme_set(int i)
{
    if (i < 0 || i >= theme_count())
        i = 0;
    s_theme = i;
}

void theme_pick(int hue, int sat)
{
    while (hue < 0) hue += 360;
    s_hue = hue % 360;
    if (sat < 0) sat = 0;
    if (sat > 100) sat = 100;
    s_sat = sat;
    s_live = 1;
}

void theme_pick_clear(void)
{
    s_hue = THEME_PRESET;
    s_sat = 0;
    s_live = 0;
}

int theme_hue(void)
{
    return s_hue;
}

int theme_sat(void)
{
    return s_sat;
}

uint32_t theme_wheel_rgb(int hue, int sat)
{
    int h, s, v;

    hsv_of(k_themes[s_theme].acc, &h, &s, &v);
    (void)h;
    (void)s;
    return rgb_of_hsv(hue, sat, v);
}

int theme_hue_of(uint32_t rgb)
{
    int h, s, v;

    hsv_of(rgb, &h, &s, &v);
    return h;
}

int theme_sat_of(uint32_t rgb)
{
    int h, s, v;

    hsv_of(rgb, &h, &s, &v);
    return s;
}

int theme_is_pick(void)
{
    return s_live && s_hue != THEME_PRESET;
}
