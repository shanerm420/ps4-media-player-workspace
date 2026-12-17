/* screens.h - one screen, one function. */
#ifndef SCREENS_H
#define SCREENS_H

#include "draw.h"
#include "model.h"
#include "look.h"

/* A drawn control a pointer can land on. The list is rebuilt by every screen
 * as it draws, so the app can act on what is under the pointer instead of
 * guessing from a button press. */
enum {
    HIT_NONE = 0,
    HIT_RAIL,       /* a = place 0..5 */
    HIT_HOME_CARD,  /* a = Music, Videos, Pictures */
    HIT_ROW,        /* a = row index, b = the screen it belongs to */
    HIT_PROMPT      /* a = the pad button number the prompt stands for */
};

typedef struct {
    int kind, a, b;
    int x, y, w, h;
} Hot;

void screens_hot_begin(void);
int  screens_hot_count(void);
const Hot *screens_hot(int i);
int  screens_hot_at(int x, int y, Hot *out);

#define HOT_MAX 128

typedef struct {
    const Font *tiny;
    const Font *body;
    const Font *disp;
    float       s;        /* design units -> device pixels */
    const char *build_id; /* what the Settings footer prints, never a guess */
    const char *log_path;
} Gfx;

void screens_background(Canvas *c, const Gfx *g, const Model *m);
void screen_home(Canvas *c, const Gfx *g, const Model *m);
void screen_library(Canvas *c, const Gfx *g, const Model *m);
void screen_search(Canvas *c, const Gfx *g, const Model *m);
void screen_queue(Canvas *c, const Gfx *g, const Model *m);
void screen_sources(Canvas *c, const Gfx *g, const Model *m);
void screen_settings(Canvas *c, const Gfx *g, const Model *m);
void screen_videos(Canvas *c, const Gfx *g, const Model *m);
void screen_video(Canvas *c, const Gfx *g, const Model *m);
void screen_pictures(Canvas *c, const Gfx *g, const Model *m);
void screen_picture(Canvas *c, const Gfx *g, const Model *m);
void screen_help(Canvas *c, const Gfx *g, const Model *m);
void screen_now(Canvas *c, const Gfx *g, const Model *m, int osd);
void screen_now_overlay(Canvas *c, const Gfx *g, const Model *m);
void screen_now_thumb(Canvas *c, const Gfx *g, const Model *m,
                      int x, int y, int w, int h);
void screen_colour(Canvas *c, const Gfx *g, const Model *m);
void screen_style(Canvas *c, const Gfx *g, const Model *m);
void screen_decor(Canvas *c, const Gfx *g, const Model *m);
void screen_presets(Canvas *c, const Gfx *g, const Model *m);

#endif
