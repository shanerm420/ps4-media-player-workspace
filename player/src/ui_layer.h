/* ui_layer.h - the drawing layer the redesigned interface is built on.
 *
 * Rebuilt from nothing on 2026-11-26. Nothing here knows about a screen: it
 * knows a rectangle, a type ramp, four materials and a spacing scale, and every
 * screen is composed out of those. The point is that a screen cannot invent a
 * fifth material or a size that is not on the ramp, because there is no way to
 * express it.
 *
 * Geometry is authored at 1920x1080 in "design units" and scaled once, so a
 * 960x540 canvas is the same layout at half size rather than a second layout.
 */
#ifndef UI_LAYER_H
#define UI_LAYER_H

#include <SDL2/SDL.h>

/* A rectangle in design units. */
typedef struct { int x, y, w, h; } UiR;

/* A colour with its own opacity, so a material can be laid over a room. */
typedef struct { int r, g, b, a; } UiPaint;

/* The type ramp. Every size on every screen comes from this list; a size that
 * is not here is a finding, not a choice. */
enum {
    UI_T_MICRO = 0,   /* 16 - tracked caps, never the only carrier of meaning */
    UI_T_LABEL,       /* 20 - a tag or a count beside something */
    UI_T_CAPTION,     /* 24 - secondary lines, source and format notes */
    UI_T_BODY,        /* 28 - list rows, values, the reading size */
    UI_T_HEAD,        /* 34 - a section's own name */
    UI_T_H2,          /* 44 - a block heading inside the stage */
    UI_T_H1,          /* 60 - the one title a screen is allowed */
    UI_T_DISPLAY,     /* 92 - the encyclopedia's chapter number */
    UI_T_COUNT
};

/* The spacing scale, in design units. Every gap is one of these. */
enum {
    UI_S1 = 4,  UI_S2 = 8,  UI_S3 = 12, UI_S4 = 16,
    UI_S5 = 24, UI_S6 = 32, UI_S7 = 48, UI_S8 = 64, UI_S9 = 96
};

/* The palette a section hands the layer. One accent, and it is the section's. */
typedef struct {
    UiPaint ink;          /* primary text */
    UiPaint dim;          /* secondary text */
    UiPaint faint;        /* tertiary: counts, keys, the foot line */
    UiPaint surface;      /* slab body */
    UiPaint lip;          /* the lit edge on a slab */
    UiPaint accent;       /* the one accent of this section */
    UiPaint accent_soft;  /* the same accent at low opacity, for washes */
    UiPaint sunken;       /* a track a bar runs in */
    int     radius;       /* the slab corner, one value for the whole app */
} UiPal;

/* Starts a frame: remembers the surface size, the palette and the face, and
 * sets additive-free blending. font may be NULL for the bundled pixel font. */
void ui_begin(SDL_Renderer *r, int w, int h, const UiPal *pal,
              const void *font);

int  ui_px(int design);              /* design units -> device pixels */
int  ui_type_px(int step);           /* design units for a ramp step */

/* Rectangle algebra: everything is derived, nothing is nudged by hand. */
UiR  ui_inset(UiR r, int d);
UiR  ui_inset4(UiR r, int dx, int dy);
UiR  ui_take_left(UiR *r, int w);
UiR  ui_take_top(UiR *r, int h);
UiR  ui_take_right(UiR *r, int w);
UiR  ui_take_bottom(UiR *r, int h);

/* The three places every screen has: the spine of sections, the stage that
 * shows what the current place holds, and the quiet line at the foot. */
void ui_shell(int w, int h, UiR *spine, UiR *stage, UiR *foot);

/* Fills. */
void ui_fill(SDL_Renderer *r, UiR box, UiPaint c);
void ui_fill_round(SDL_Renderer *r, UiR box, int rad, UiPaint c);
void ui_fill_grad(SDL_Renderer *r, UiR box, int rad, UiPaint top, UiPaint bot);
void ui_hairline(SDL_Renderer *r, int x0, int x1, int y, UiPaint c);

/* The one slab material: soft shadow, a body that falls from lit to dark, a
 * lit top edge and a dark foot. `lit` raises the lip and adds the accent seam,
 * so "this is the one you are on" needs no second colour. */
void ui_slab(SDL_Renderer *r, UiR box, int lit);

/* Text. y is the top of the line. `track` adds letter-spacing in design units,
 * which is how a micro label stays readable at 14 without shouting. */
int  ui_text_w(int step, const char *s);
void ui_text(SDL_Renderer *r, int x, int y, int step, const char *s,
             UiPaint c, int track);
void ui_text_clip(SDL_Renderer *r, int x, int y, int step, int maxw,
                  const char *s, UiPaint c, int track);
void ui_text_right(SDL_Renderer *r, int right, int y, int step, const char *s,
                   UiPaint c, int track);
void ui_text_center(SDL_Renderer *r, int cx, int y, int step, const char *s,
                    UiPaint c, int track);

/* A progress bar, drawn as a sunken track with the accent in it. */
void ui_bar(SDL_Renderer *r, UiR box, float frac, UiPaint on);

/* A chevron, drawn as two strokes. dir: -1 left, +1 right, 0 up, 2 down. */
void ui_chevron(SDL_Renderer *r, int cx, int cy, int size, UiPaint c, int dir);

/* A button token: the key in its own cap, the meaning beside it, together and
 * never orphaned. This is the only way a key may be drawn. */
void ui_token(SDL_Renderer *r, int x, int y, int step, const char *key,
              const char *label);

#endif /* UI_LAYER_H */
