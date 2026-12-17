/* decor.h - the shape library.
 *
 * Rewritten 2026-11-29 (v179). The owner asked for "hundreds of different
 * shapes" and an emblem-editor kind of freedom, so a sticker is no longer one
 * of eighteen switch cases: it is a *family plus a variant* (a star with seven
 * points and a deep waist, a flower with eleven petals, the letter K). The table
 * is computed from the families, so adding a family adds dozens of shapes at
 * once and every one of them is a real, named, browsable thing.
 *
 * A shape is still an implicit function sampled inside its box: no art files,
 * no atlas, and it scales to 960x540 and to 1080p without a second copy.
 *
 * Placement is free. The shape knows nothing about where it is drawn; the
 * caller passes centre, size, spin, colour and alpha in DecorDraw, and the layer
 * system (layers.c) is what lets a person move, turn and colour it anywhere.
 */
#ifndef DECOR_H
#define DECOR_H

#include <stdint.h>

#include "draw.h"

typedef struct {
    int      id;
    int      cx, cy;      /* centre, device pixels */
    int      size;        /* the box it fits in, device pixels */
    uint32_t rgb;
    int      alpha;       /* 0..255 */
    float    spin;        /* radians */
} DecorDraw;

/* The families, in the order decor.c stores them. A preset or a theme file
 * names a shape as a family and a variant, so a saved build survives the shape
 * list growing: "Star, 5" is still Star 5 even if bursts are added later. */
enum {
    DECOR_STAR = 0, DECOR_BURST, DECOR_FLOWER, DECOR_POLY, DECOR_RING,
    DECOR_HEART, DECOR_SPARKLE, DECOR_MOON, DECOR_LEAF, DECOR_DROP,
    DECOR_CLOUD, DECOR_CROSS, DECOR_FRAME, DECOR_SHIELD, DECOR_WAVE,
    DECOR_GHOST, DECOR_BAT, DECOR_SKULL, DECOR_PUMPKIN, DECOR_GIFT,
    DECOR_EGG, DECOR_TREE, DECOR_NOTE, DECOR_CAT, DECOR_BALLOON,
    DECOR_ARROW, DECOR_LETTER, DECOR_SATIVA, DECOR_INDICA,
    DECOR_FAMILIES
};

/* ---- shapes made of shapes ---------------------------------------------- */

/* A custom shape is a small stack of real shapes frozen into one: the same six
 * stickers a user arranges on the stage, saved under a name and then usable
 * anywhere a built-in shape is. Ids live above the computed range so a saved
 * build can name one without the family table moving under it. */
#define DECOR_CUSTOM_BASE  9000
#define DECOR_CUSTOM_MAX   12
#define DECOR_CUSTOM_PARTS 6

typedef struct {
    int   shape;    /* a built-in id; a custom cannot nest another custom */
    float dx, dy;   /* centre, -1..1 of the parent's box */
    float size;     /* half-extent, 0.05..1 */
    float rot;      /* radians */
} DecorPart;

int              decor_custom_count(void);
int              decor_custom_add(const char *name, const DecorPart *parts, int n);
void             decor_custom_clear(int i);
void             decor_custom_clear_all(void);
const char      *decor_custom_name(int i);
int              decor_custom_parts(int i);
const DecorPart *decor_custom_part(int i, int k);
int              decor_custom_id(int i);          /* DECOR_CUSTOM_BASE + i */
int              decor_is_custom(int id);

/* Shape id from a family and a variant, clamped to something real. */
int          decor_make(int family, int variant);
void         decor_split(int id, int *family, int *variant);

/* How many shapes exist. Computed from the family table; the number printed by
 * the gallery and asserted by the host test. */
int          decor_count(void);
const char  *decor_name(int i);
int          decor_pack_of(int i);
int          decor_pack_count(void);
const char  *decor_pack_name(int pack);
const char  *decor_pack_hint(int pack);
int          decor_pack_first(int pack);
int          decor_pack_items(int pack);
/* The shape's family name, for the editor ("Star", "Flower", "Letter"). */
const char  *decor_family_name(int i);
/* Index of the first shape in a pack, offset by `k` rows, or -1. */
int          decor_pack_at(int pack, int k);

void         decor_draw(Canvas *c, const DecorDraw *d);

#endif
