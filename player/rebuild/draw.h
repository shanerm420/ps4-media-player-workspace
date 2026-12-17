/* draw.h - a tiny software rasterizer shared by the console app and the host
 * renderer. Everything is authored at 1920x1080 design units and scaled once by
 * the caller, so a screen looks the same at 960x540. */
#ifndef DRAW_H
#define DRAW_H

#include <stdint.h>

/* Every color is opaque: the canvas is handed to the renderer as a texture, so
 * a background screen is fully covered and the Now screen's overlay is drawn on
 * a transparent canvas (cv_clear(c, 0)) and composited over the look. */
#define RGB(r, g, b) ((uint32_t)(0xFF000000u | ((r) & 255) << 16 | ((g) & 255) << 8 | ((b) & 255)))

/* one baked glyph; rect inside the atlas, advance and top-offset in atlas px */
typedef struct {
    uint16_t x, y, w, h;
    uint8_t  adv;
    int8_t   oy;          /* bitmap top relative to the baseline */
} Glyph;

typedef struct {
    const unsigned char *alpha;
    int                  aw, ah;
    const Glyph         *g;
    int                  first, count, base_h, ascent;
} Font;

typedef struct {
    uint32_t *px;
    int       w, h;
    int       cx0, cy0, cx1, cy1;   /* clip rectangle */
} Canvas;

void  cv_init(Canvas *c, uint32_t *px, int w, int h);
void  cv_clip(Canvas *c, int x, int y, int w, int h);
void  cv_clip_all(Canvas *c);
void  cv_clear(Canvas *c, uint32_t rgb);
void  cv_blend(Canvas *c, int x, int y, uint32_t rgb, int a);

void  cv_fill(Canvas *c, int x, int y, int w, int h, uint32_t rgb);
void  cv_fill_a(Canvas *c, int x, int y, int w, int h, uint32_t rgb, int a);
void  cv_vgrad(Canvas *c, int x, int y, int w, int h, uint32_t top, uint32_t bot, int a);
void  cv_hline(Canvas *c, int x, int y, int w, uint32_t rgb, int a);
void  cv_rrect(Canvas *c, int x, int y, int w, int h, int r, uint32_t rgb, int a);
void  cv_rrect_grad(Canvas *c, int x, int y, int w, int h, int r,
                    uint32_t top, uint32_t bot, int a);
void  cv_rrect_line(Canvas *c, int x, int y, int w, int h, int r, uint32_t rgb, int a);
void  cv_circle(Canvas *c, int cx, int cy, int r, uint32_t rgb, int a);
void  cv_ring(Canvas *c, int cx, int cy, int r, int thick, uint32_t rgb, int a);
void  cv_soft_dot(Canvas *c, int cx, int cy, int r, uint32_t rgb, int a);

int   cv_text_w(const Font *f, int px, const char *s);
int   cv_text_w_t(const Font *f, int px, const char *s, int track);
void  cv_text(Canvas *c, const Font *f, int x, int y, int px, const char *s,
              uint32_t rgb, int a);
void  cv_text_t(Canvas *c, const Font *f, int x, int y, int px, const char *s,
                uint32_t rgb, int a, int track);
void  cv_text_c(Canvas *c, const Font *f, int cx, int y, int px, const char *s,
                uint32_t rgb, int a);
void  cv_text_r(Canvas *c, const Font *f, int rx, int y, int px, const char *s,
                uint32_t rgb, int a);
void  cv_text_ellipsis(Canvas *c, const Font *f, int x, int y, int px, int maxw,
                       const char *s, uint32_t rgb, int a);

uint32_t cv_mix(uint32_t a, uint32_t b, int t);        /* t 0..255 */
uint32_t cv_scale(uint32_t c, int t);                  /* multiply brightness */

#endif /* DRAW_H */
