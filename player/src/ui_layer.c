/* ui_layer.c - see ui_layer.h.
 *
 * Written from nothing on 2026-11-26. The rules it enforces by construction:
 *   - every size is on the ramp, every gap is on the spacing scale;
 *   - there is one slab material and one shadow, so panels match;
 *   - one accent arrives in the palette and is not invented per screen;
 *   - text is placed in design units and rasterised at the device size, so the
 *     same call is correct at 1920x1080 and at 960x540.
 */
#include "ui_layer.h"
#include "font_atlas.h"

#include <math.h>
#include <string.h>

/* third_party/font8x8.c - the bundled face, used when no atlas is handed in */
extern const unsigned char *media_font_char(unsigned char c);

/* The four sizes under HEAD were raised on 2026-11-26 to the published 10-foot
 * floors (Fire TV body 28 px, Apple's 23 pt minimum): 14/18/22/26 -> 16/20/24/28.
 * The two big steps stay where they were, so titles keep their weight and the
 * ramp's shape is unchanged - only its floor moved up. */
static const int k_ramp[UI_T_COUNT] = { 16, 20, 24, 28, 34, 44, 60, 92 };

static double s_k = 1.0;                 /* device pixels per design unit */
static UiPal  s_pal;
static const UiFontAtlas *s_font;

/* --------------------------------------------------------------- scaling -- */

int ui_px(int design)
{
    int v = (int)(design * s_k + (design < 0 ? -0.5 : 0.5));

    if (v == 0 && design != 0)
        v = design > 0 ? 1 : -1;
    return v;
}

int ui_type_px(int step)
{
    if (step < 0)
        step = 0;
    if (step >= UI_T_COUNT)
        step = UI_T_COUNT - 1;
    return k_ramp[step];
}

void ui_begin(SDL_Renderer *r, int w, int h, const UiPal *pal,
              const void *font)
{
    s_k = w > 0 ? (double)w / 1920.0 : 1.0;
    if (pal)
        s_pal = *pal;
    s_font = (const UiFontAtlas *)font;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    (void)h;
}

/* ------------------------------------------------------------- rectangles -- */

UiR ui_inset(UiR r, int d)
{
    UiR o = { r.x + d, r.y + d, r.w - 2*d, r.h - 2*d };

    if (o.w < 0) o.w = 0;
    if (o.h < 0) o.h = 0;
    return o;
}

UiR ui_inset4(UiR r, int dx, int dy)
{
    UiR o = { r.x + dx, r.y + dy, r.w - 2*dx, r.h - 2*dy };

    if (o.w < 0) o.w = 0;
    if (o.h < 0) o.h = 0;
    return o;
}

UiR ui_take_left(UiR *r, int w)
{
    UiR o;

    if (w > r->w)
        w = r->w;
    o.x = r->x; o.y = r->y; o.w = w; o.h = r->h;
    r->x += w; r->w -= w;
    return o;
}

UiR ui_take_right(UiR *r, int w)
{
    UiR o;

    if (w > r->w)
        w = r->w;
    o.x = r->x + r->w - w; o.y = r->y; o.w = w; o.h = r->h;
    r->w -= w;
    return o;
}

UiR ui_take_top(UiR *r, int h)
{
    UiR o;

    if (h > r->h)
        h = r->h;
    o.x = r->x; o.y = r->y; o.w = r->w; o.h = h;
    r->y += h; r->h -= h;
    return o;
}

UiR ui_take_bottom(UiR *r, int h)
{
    UiR o;

    if (h > r->h)
        h = r->h;
    o.x = r->x; o.y = r->y + r->h - h; o.w = r->w; o.h = h;
    r->h -= h;
    return o;
}

/* The shell. One geometry for eight screens: a spine of places, a stage that
 * holds what the place contains, and a foot line that carries provenance, not
 * prompts. */
void ui_shell(int w, int h, UiR *spine, UiR *stage, UiR *foot)
{
    const int m  = UI_S9;          /* 96 */
    const int sp = 392;            /* spine width */
    const int g  = UI_S8;          /* 64 gutter */
    const int top = 152;
    const int foot_h = 40;

    (void)h;
    spine->x = m; spine->y = top;
    spine->w = sp;
    spine->h = 1080 - top - m - foot_h - UI_S4;

    stage->x = m + sp + g; stage->y = top;
    stage->w = 1920 - stage->x - m;
    stage->h = spine->h;

    foot->x = m; foot->y = 1080 - m - foot_h + UI_S2;
    foot->w = 1920 - 2*m; foot->h = foot_h;

    if (w > 0) {                    /* nothing: the caller scales with ui_px */
    }
}

/* ----------------------------------------------------------------- fills -- */

void ui_fill(SDL_Renderer *r, UiR box, UiPaint c)
{
    if (box.w <= 0 || box.h <= 0 || c.a <= 0)
        return;
    SDL_SetRenderDrawColor(r, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, (Uint8)c.a);
    {
        SDL_Rect q = { ui_px(box.x), ui_px(box.y), ui_px(box.w), ui_px(box.h) };

        SDL_RenderFillRect(r, &q);
    }
}

static void row_span(SDL_Renderer *r, int x0, int x1, int y, UiPaint c)
{
    if (x1 < x0)
        return;
    SDL_SetRenderDrawColor(r, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, (Uint8)c.a);
    SDL_RenderDrawLine(r, x0, y, x1, y);
}

/* A rounded box built from single-row spans, so the corners keep their curve
 * at any radius without an extra pass. */
static void round_spans(SDL_Renderer *r, int dx, int dy, int dw, int dh,
                        int drad, UiPaint top, UiPaint bot)
{
    int y, n = dh;

    if (dw <= 0 || n <= 0)
        return;
    if (drad * 2 > dw) drad = dw / 2;
    if (drad * 2 > n)  drad = n / 2;

    for (y = 0; y < n; y++) {
        int inset = 0;
        double t = n > 1 ? (double)y / (double)(n - 1) : 0.0;
        UiPaint c;

        if (y < drad) {
            double d = drad - y - 0.5;

            inset = drad - (int)(sqrt((double)drad*drad - d*d) + 0.5);
        } else if (y >= n - drad) {
            double d = y - (n - drad) + 0.5;

            inset = drad - (int)(sqrt((double)drad*drad - d*d) + 0.5);
        }
        c.r = (int)(top.r + (bot.r - top.r) * t);
        c.g = (int)(top.g + (bot.g - top.g) * t);
        c.b = (int)(top.b + (bot.b - top.b) * t);
        c.a = (int)(top.a + (bot.a - top.a) * t);
        row_span(r, dx + inset, dx + dw - 1 - inset, dy + y, c);
    }
}

void ui_fill_round(SDL_Renderer *r, UiR box, int rad, UiPaint c)
{
    round_spans(r, ui_px(box.x), ui_px(box.y), ui_px(box.w), ui_px(box.h),
                ui_px(rad), c, c);
}

void ui_fill_grad(SDL_Renderer *r, UiR box, int rad, UiPaint top, UiPaint bot)
{
    round_spans(r, ui_px(box.x), ui_px(box.y), ui_px(box.w), ui_px(box.h),
                ui_px(rad), top, bot);
}

void ui_hairline(SDL_Renderer *r, int x0, int x1, int y, UiPaint c)
{
    row_span(r, ui_px(x0), ui_px(x1), ui_px(y), c);
}

/* The slab. Shadow, then a body that falls from lit to dark, a top edge that
 * catches the room, and a dark foot so it sits on the surface instead of
 * floating. A lit slab raises the top edge and paints the accent seam. */
void ui_slab(SDL_Renderer *r, UiR box, int lit)
{
    static const int k_off[3] = { 6, 12, 20 };
    static const int k_a[3]   = { 20, 14, 9 };
    int i;
    UiPaint sh = { 0, 0, 0, 0 };
    UiPaint top, bot, seam;
    UiR in;

    for (i = 0; i < 3; i++) {
        UiR s = box;

        s.y += k_off[i];
        s.h += k_off[i] / 2;
        sh.a = k_a[i];
        ui_fill_round(r, s, s_pal.radius + i * 2, sh);
    }

    top = s_pal.surface;
    bot = s_pal.surface;
    top.a = (int)(s_pal.surface.a * 1.10);
    bot.a = (int)(s_pal.surface.a * 0.82);
    if (top.a > 255) top.a = 255;

    ui_fill_grad(r, box, s_pal.radius, top, bot);

    in = box;
    in.x += s_pal.radius - ui_px(1);
    in.w -= 2 * (s_pal.radius - ui_px(1));
    seam = s_pal.lip;
    seam.a = lit ? 96 : 54;
    ui_hairline(r, in.x, in.x + in.w, box.y, seam);
    seam = s_pal.lip;
    seam.a = 20;
    ui_hairline(r, in.x, in.x + in.w, box.y + box.h - 1, seam);

    if (lit) {
        UiPaint ar = s_pal.accent;

        ar.a = 200;
        ui_fill(r, (UiR){ box.x, box.y + box.h / 4, 3,
                          box.h / 2 }, ar);
    }
}

/* ------------------------------------------------------------------ text -- */

static int scale_for(int step)
{
    int px = ui_type_px(step);

    return px >= 92 ? 11 : px >= 60 ? 7 : px >= 44 ? 5
         : px >= 34 ? 4 : px >= 26 ? 3 : px >= 22 ? 2 : 1;
}

/* Type gets a floor the geometry does not have.
 *
 * Scaling everything by the canvas is right for boxes and gaps and wrong for
 * letters: at 960x540 the 14 px micro step lands on 7 device pixels, and Inter
 * at 7 pixels is mush - measured on this layout, not guessed. So the ramp is
 * allowed to stop shrinking at 10 px while the rectangles keep their
 * proportions. A label that is slightly larger than its scale is readable; one
 * that is correct and illegible is a defect. */
static int dev_type_px(int step)
{
    int px = ui_px(ui_type_px(step));

    if (s_k < 0.999 && px < 10)
        px = 10;
    return px;
}

int ui_text_w(int step, const char *s)
{
    if (!s || !*s)
        return 0;
    if (s_font) {
        int wpx = ui_font_width(s_font, dev_type_px(step), s);

        return s_k > 0.0 ? (int)(wpx / s_k + 0.5) : wpx;
    }
    return (int)strlen(s) * (8 * scale_for(step) + scale_for(step) / 2);
}

static int glyph_w(int step, char c)
{
    char one[2];

    one[0] = c;
    one[1] = 0;
    return ui_text_w(step, one);
}

void ui_text(SDL_Renderer *r, int x, int y, int step, const char *s,
             UiPaint c, int track)
{
    if (!s || !*s || c.a <= 0)
        return;

    if (s_font && track <= 0) {
        ui_font_draw_a(r, s_font, ui_px(x), ui_px(y), dev_type_px(step),
                       s, c.r, c.g, c.b, c.a);
        return;
    }
    if (s_font) {                   /* tracking: one glyph at a time */
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        for (; *s; s++) {
            char one[2];
            int wd;

            one[0] = *s;
            one[1] = 0;
            ui_font_draw_a(r, s_font, ui_px(x), ui_px(y),
                           dev_type_px(step), one, c.r, c.g, c.b, c.a);
            wd = glyph_w(step, *s);
            x += wd + track;
        }
        return;
    }

    {                               /* the bundled 8x8 face */
        int sc = scale_for(step);
        int cell = sc + (sc > 1);

        SDL_SetRenderDrawColor(r, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b,
                               (Uint8)c.a);
        for (; *s; s++) {
            const unsigned char *g = media_font_char((unsigned char)*s);
            int row, coln;

            for (row = 0; row < 8; row++) {
                unsigned char bits = g[row];

                for (coln = 0; coln < 8; coln++) {
                    if (bits & (1u << coln)) {
                        SDL_Rect q = { ui_px(x) + coln * ui_px(sc),
                                       ui_px(y) + row * ui_px(sc),
                                       ui_px(cell), ui_px(cell) };

                        SDL_RenderFillRect(r, &q);
                    }
                }
            }
            x += 8 * sc + sc / 2 + track;
        }
    }
}

void ui_text_clip(SDL_Renderer *r, int x, int y, int step, int maxw,
                  const char *s, UiPaint c, int track)
{
    char buf[192];
    int  n;

    if (!s)
        return;
    if (ui_text_w(step, s) <= maxw) {
        ui_text(r, x, y, step, s, c, track);
        return;
    }
    for (n = (int)strlen(s); n > 0; n--) {
        if (n >= (int)sizeof(buf) - 4)
            continue;
        memcpy(buf, s, (size_t)n);
        buf[n] = '.'; buf[n+1] = '.'; buf[n+2] = '.'; buf[n+3] = 0;
        if (ui_text_w(step, buf) <= maxw) {
            ui_text(r, x, y, step, buf, c, track);
            return;
        }
    }
}

void ui_text_right(SDL_Renderer *r, int right, int y, int step, const char *s,
                   UiPaint c, int track)
{
    ui_text(r, right - ui_text_w(step, s), y, step, s, c, track);
}

void ui_text_center(SDL_Renderer *r, int cx, int y, int step, const char *s,
                    UiPaint c, int track)
{
    ui_text(r, cx - ui_text_w(step, s) / 2, y, step, s, c, track);
}

/* ------------------------------------------------------------------- ops -- */

void ui_bar(SDL_Renderer *r, UiR box, float frac, UiPaint on)
{
    int rad = box.h / 2;

    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;

    ui_fill_round(r, box, rad, s_pal.sunken);
    if (frac > 0.0f) {
        UiR f = box;

        f.w = (int)(box.w * frac);
        if (f.w < box.h) f.w = box.h;        /* never a dot, never a stub */
        if (f.w > box.w) f.w = box.w;
        ui_fill_round(r, f, rad, on);
    }
}

void ui_chevron(SDL_Renderer *r, int cx, int cy, int size, UiPaint c, int dir)
{
    int i, half = size / 2;

    SDL_SetRenderDrawColor(r, (Uint8)c.r, (Uint8)c.g, (Uint8)c.b, (Uint8)c.a);
    if (dir == 0 || dir == 2) {
        int sy = dir == 0 ? -1 : 1;

        for (i = 0; i < half; i++) {
            SDL_RenderDrawLine(r, ui_px(cx - half + i), ui_px(cy + sy * (half - i)),
                               ui_px(cx + half - i), ui_px(cy + sy * (half - i)));
        }
        return;
    }
    {
        int sx = dir < 0 ? -1 : 1;

        for (i = 0; i < half; i++) {
            SDL_RenderDrawLine(r, ui_px(cx + sx * i), ui_px(cy - half + i),
                               ui_px(cx + sx * i), ui_px(cy + half - i));
        }
    }
}

/* The only way a key is drawn: a cap holding the key, and the meaning beside
 * it at the same baseline. Labels sit under emblems, never a key alone. */
void ui_token(SDL_Renderer *r, int x, int y, int step, const char *key,
              const char *label)
{
    int pad = UI_S2;
    int kw = ui_text_w(step, key) + pad * 2;
    int kh = ui_type_px(step) + pad;
    UiR cap = { x, y, kw, kh };
    UiPaint rim = s_pal.faint;

    rim.a = 90;
    ui_fill_round(r, cap, UI_S1 + 2, s_pal.sunken);
    {
        UiR edge = cap;

        edge.h = 1;
        ui_fill(r, edge, rim);
    }
    ui_text(r, x + pad, y + (kh - ui_type_px(step)) / 2 + 1, step, key,
            s_pal.ink, 0);
    if (label)
        ui_text(r, x + kw + UI_S3, y + (kh - ui_type_px(step)) / 2 + 1, step,
                label, s_pal.dim, 0);
}
