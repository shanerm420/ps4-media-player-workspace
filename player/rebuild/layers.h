/* layers.h - a theme is a stack of stickers over a room, and a build is that
 * stack saved under a name.
 *
 * Written 2026-11-29 (v179) for the owner's emblem-editor request: "hundreds of
 * different shapes and an unlimited amount of spaces for customization for
 * those shapes". A layer is one sticker with its own place, size, angle, colour
 * and motion, so six layers over a whole screen is enough freedom to build an
 * emblem, a border, a corner motif or a scene - and the same six layers are what
 * the presets use, so nothing a user makes is second class.
 *
 * Everything here persists in one small text file, style.txt, next to the log.
 * The file is human-readable on purpose: a build can be inspected, copied to
 * another console, or repaired by hand if a version ever changes its mind.
 */
#ifndef LAYERS_H
#define LAYERS_H

#include <stdint.h>

#include "draw.h"

#define LY_MAX 6
/* A build can be worn everywhere at once, or each screen group can wear its
 * own: Home, Music, Videos, Pictures, Settings. */
#define LY_SCREENS 5
#define LY_UNDO 16
#define LY_SLOTS 4

typedef struct {
    int   shape;    /* decor index, -1 = this layer is empty */
    float x, y;     /* centre, 0..1 of the canvas */
    float size;     /* box, fraction of the shorter side */
    float rot;      /* radians */
    int   hue;      /* -1 = follow the room's accent, else 0..359 */
    int   alpha;    /* 0..255 */
    int   motion;   /* 0 still, 1 drift, 2 bob, 3 spin */
} Layer;

/* ---- the stack ---------------------------------------------------------- */

void          lay_init(void);          /* start from the saved build */
const Layer  *lay_at(int i);
int           lay_count(void);         /* always LY_MAX */
int           lay_used(void);          /* how many are not empty */
void          lay_set(int i, const Layer *l);
void          lay_clear(int i);
void          lay_clear_all(void);

/* Selection stays here so the app and the screen agree without a second copy. */
int           lay_sel(void);
void          lay_select(int i);
void          lay_select_next(int dir);

/* One undo step per edit. Returns 1 when something was undone, 0 at the
 * bottom of the stack - the screen says "nothing to undo" rather than
 * pretending. */
void          lay_undo_push(const char *why);
void          lay_undo_push_coalesce(const char *why);   /* one slot per run */
/* The undo snapshot covers the room and colour too, so the app hands these two
 * hooks in at boot instead of this file depending on the config module. */
typedef int  (*LyGet)(int which);          /* 0 room 1 hue 2 sat 3 rgb */
typedef void (*LySet)(int which, int v);
void          lay_theme_hooks(LyGet get, LySet set);
int           lay_undo(void);
int           lay_undo_depth(void);
const char   *lay_undo_why(void);      /* the action the next undo reverses */

/* Per-item resets, because getting lost is the normal case in an editor. */
void          lay_reset_layer(int i);
void          lay_reset_stickers(void);   /* all stickers, keeps the room */

/* ---- scope -------------------------------------------------------------- */

int           lay_scope_get(void);          /* 0 the whole app, 1 per screen */
void          lay_scope_set(int per_screen);
int           lay_screen_get(void);         /* the group the live stack is from */
/* Called when the app changes screen. In whole-app mode it only records which
 * screen is showing; in per-screen mode it puts the current stack away and
 * brings out the one that screen owns. */
void          lay_screen_set(int group);
const char   *lay_scope_name(void);
const char   *lay_screen_name(int group);

/* ---- presets ------------------------------------------------------------ */

int           preset_count(void);
const char   *preset_name(int i);
const char   *preset_genre(int i);
/* Applies the preset's layers and pushes one undo step. The theme itself is
 * returned, not applied, so this file stays independent of the config module
 * and the host test can check presets without a console. */
void          preset_apply(int i);
void          preset_theme(int i, int *room, int *hue, int *sat, int *rgb);
/* The shape in one of a preset's sticker slots, -1 when the slot is empty. The
 * library draws these so its cards show the look instead of a generic glyph. */
int           preset_shape(int i, int slot);

/* ---- shapes made of shapes ---------------------------------------------- */

/* Freeze the stickers on the stage into one shape and save it. The parts keep
 * their relative place, size and turn, so the shape is the composition the user
 * made - not a screenshot of it. Returns the new custom index, or -1 when the
 * stage is empty or the custom shelf is full. */
int           lay_freeze(const char *name);

/* ---- saved builds ------------------------------------------------------- */

int           slot_count(void);
int           slot_used(int i);
const char   *slot_name(int i);
/* Saves the current stack to a slot; returns 1 on success. */
int           slot_save(int i);
int           slot_load(int i);
void          slot_clear(int i);

/* ---- layout and buttons ------------------------------------------------- */

int           layout_count(void);
const char   *layout_name(int i);
int           layout_get(void);
void          layout_set(int i);
void          layout_reset(void);

enum { ACT_OPEN = 0, ACT_BACK, ACT_SEARCH, ACT_STYLE, ACT_COUNT };
const char   *action_name(int a);
int           button_count(void);
const char   *button_name(int b);
int           button_get(int action);
void          button_set(int action, int button);   /* swaps with the owner */
void          button_reset(int action);
void          buttons_reset(void);

/* ---- persistence and drawing -------------------------------------------- */

void          lay_save(void);
void          lay_load(void);
/* Draw the stack over a canvas, scaled from design units by s. `t` is seconds
 * for motion, `accent` the room's colour for layers that follow it. */
void          lay_draw(Canvas *c, float t, uint32_t accent, int w, int h, float s);
void          lay_draw_at(Canvas *c, float t, uint32_t accent, int x, int y,
                          int w, int h);
/* One layer centred in a box, for the editor and the gallery preview. */
void          lay_draw_one(Canvas *c, const Layer *l, float t, uint32_t accent,
                           int cx, int cy, int box);

#endif
