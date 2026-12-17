/* layers.c - the theme build, its presets, its undo stack and its file.
 * See layers.h for the intent. Nothing here draws a screen: it is state and
 * geometry only, so the host test can drive it without a canvas.
 */
#include "layers.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "decor.h"
#include "theme.h"

#define DATA_DIR "/data/ultimate-ps4-media-player"
#define STYLE_FILE "style.txt"

static Layer  s_l[LY_MAX];                       /* what draws now */
static Layer  s_screen_saved[LY_SCREENS][LY_MAX]; /* per-screen builds */
static int    s_scope;                            /* 0 whole app, 1 per screen */
static int    s_screen;                           /* group being shown */
static int    s_sel;
/* One undo step is the whole look, not only the stickers: the room, its colour
 * and drift, the layout and the pad map go back too. An undo that half-restores
 * is worse than none, because the user cannot tell what was left behind. */
typedef struct {
    Layer l[LY_MAX];
    Layer screens[LY_SCREENS][LY_MAX];   /* undo crosses a scope change too */
    int   scope, screen;
    int   layout;
    int   btn[ACT_COUNT];
    int   theme[4];     /* room, hue, sat, rgb - through the app's hooks */
} UndoStep;

static UndoStep s_undo[LY_UNDO];
static LyGet s_theme_get;
static LySet s_theme_set;
static char   s_why[LY_UNDO][40];
static char   s_last_why[40];
static int    s_undo_n, s_undo_head;
static int    s_layout;
static int    s_btn[ACT_COUNT];
static char   s_slot_name[LY_SLOTS][24];
static Layer  s_slot[LY_SLOTS][LY_MAX];
static int    s_slot_used[LY_SLOTS];
static int    s_inited;

static const char *const k_layout[3] = { "Classic", "Wide", "Compact" };

static const char *const k_buttons[] = {
    "Cross", "Circle", "Square", "Triangle", "L1", "R1", "L3", "R3"
};

static const char *const k_actions[ACT_COUNT] = {
    "Open", "Back", "Search", "Style"
};

static void file_of(char *dst, size_t cap, const char *name)
{
    const char *dir = getenv("UMP_DATA_DIR");

    if (!dir || !dir[0])
        dir = DATA_DIR;
    snprintf(dst, cap, "%s/%s", dir, name);
}

static void dir_of(char *dst, size_t cap)
{
    const char *dir = getenv("UMP_DATA_DIR");

    if (!dir || !dir[0])
        dir = DATA_DIR;
    snprintf(dst, cap, "%s", dir);
}

static void empty_layer(Layer *l)
{
    memset(l, 0, sizeof(*l));
    l->shape = -1;
    l->alpha = 110;
    l->motion = 1;
    l->hue = -1;
}

static void defaults(void)
{
    int i;

    for (i = 0; i < LY_MAX; i++)
        empty_layer(&s_l[i]);
    s_sel = 0;
    s_scope = 0;
    s_screen = 0;
    memset(s_screen_saved, 0, sizeof(s_screen_saved));
    for (i = 0; i < LY_SCREENS; i++) {
        int k;

        for (k = 0; k < LY_MAX; k++)
            empty_layer(&s_screen_saved[i][k]);
    }
    s_layout = 0;
    s_btn[ACT_OPEN] = 0;
    s_btn[ACT_BACK] = 1;
    s_btn[ACT_SEARCH] = 2;
    s_btn[ACT_STYLE] = 3;
    for (i = 0; i < LY_SLOTS; i++) {
        s_slot_used[i] = 0;
        snprintf(s_slot_name[i], sizeof(s_slot_name[i]), "Empty");
    }
}

/* ---- undo --------------------------------------------------------------- */

void lay_theme_hooks(LyGet get, LySet set)
{
    s_theme_get = get;
    s_theme_set = set;
}

static void snapshot(UndoStep *u)
{
    int i;

    memcpy(u->l, s_l, sizeof(s_l));
    memcpy(u->screens, s_screen_saved, sizeof(s_screen_saved));
    u->scope = s_scope;
    u->screen = s_screen;
    u->layout = s_layout;
    memcpy(u->btn, s_btn, sizeof(s_btn));
    for (i = 0; i < 4; i++)
        u->theme[i] = s_theme_get ? s_theme_get(i) : 0;
}

void lay_undo_push(const char *why)
{
    if (!s_inited)
        lay_init();
    snapshot(&s_undo[s_undo_head]);
    snprintf(s_why[s_undo_head], sizeof(s_why[s_undo_head]), "%s", why ? why : "edit");
    s_undo_head = (s_undo_head + 1) % LY_UNDO;
    if (s_undo_n < LY_UNDO)
        s_undo_n++;
}

/* A colour wheel or a list of rooms can be nudged fifty times in a row. One
 * slot per nudge would throw away everything else, so repeats of the same
 * action reuse the slot: undo goes back to the state before the whole nudge. */
void lay_undo_push_coalesce(const char *why)
{
    if (!s_inited)
        lay_init();
    if (s_undo_n > 0) {
        int last = (s_undo_head + LY_UNDO - 1) % LY_UNDO;

        if (!strcmp(s_why[last], why ? why : "edit"))
            return;
    }
    lay_undo_push(why);
}

int lay_undo(void)
{
    int at;

    if (s_undo_n <= 0)
        return 0;
    s_undo_head = (s_undo_head + LY_UNDO - 1) % LY_UNDO;
    at = s_undo_head;
    memcpy(s_l, s_undo[at].l, sizeof(s_l));
    memcpy(s_screen_saved, s_undo[at].screens, sizeof(s_screen_saved));
    s_scope = s_undo[at].scope;
    s_screen = s_undo[at].screen;
    s_layout = s_undo[at].layout;
    memcpy(s_btn, s_undo[at].btn, sizeof(s_btn));
    if (s_theme_set) {
        int i;

        /* Room first, then its colour, then the drift: each setter reads the
         * state the previous one left behind. */
        for (i = 0; i < 4; i++)
            s_theme_set(i, s_undo[at].theme[i]);
    }
    /* Keep the reason of the step just reversed: the caller logs it after the
     * undo and would otherwise read the next step's label, or nothing. */
    snprintf(s_last_why, sizeof(s_last_why), "%s", s_why[at]);
    s_undo_n--;
    return 1;
}

int lay_undo_depth(void)
{
    return s_undo_n;
}

const char *lay_undo_why(void)
{
    if (s_undo_n <= 0 && !s_last_why[0])
        return "";
    return s_last_why[0] ? s_last_why
                         : s_why[(s_undo_head + LY_UNDO - 1) % LY_UNDO];
}

/* ---- the stack ---------------------------------------------------------- */

void lay_init(void)
{
    if (s_inited)
        return;
    s_inited = 1;
    defaults();
    lay_load();
}

const Layer *lay_at(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_MAX)
        return NULL;
    return &s_l[i];
}

int lay_count(void)
{
    return LY_MAX;
}

int lay_used(void)
{
    int i, n = 0;

    if (!s_inited)
        lay_init();
    for (i = 0; i < LY_MAX; i++)
        if (s_l[i].shape >= 0)
            n++;
    return n;
}

void lay_set(int i, const Layer *l)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_MAX || !l)
        return;
    s_l[i] = *l;
    s_l[i].shape = s_l[i].shape >= 0 && s_l[i].shape < decor_count()
                 ? s_l[i].shape : -1;
}

void lay_clear(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_MAX)
        return;
    empty_layer(&s_l[i]);
}

void lay_clear_all(void)
{
    int i;

    if (!s_inited)
        lay_init();
    for (i = 0; i < LY_MAX; i++)
        empty_layer(&s_l[i]);
}

int lay_sel(void)
{
    if (!s_inited)
        lay_init();
    return s_sel;
}

void lay_select(int i)
{
    if (i < 0)
        i = 0;
    if (i >= LY_MAX)
        i = LY_MAX - 1;
    s_sel = i;
}

void lay_select_next(int dir)
{
    if (dir > 0)
        s_sel = (s_sel + 1) % LY_MAX;
    else
        s_sel = (s_sel + LY_MAX - 1) % LY_MAX;
}

void lay_reset_layer(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_MAX)
        return;
    lay_undo_push("reset sticker");
    empty_layer(&s_l[i]);
}

void lay_reset_stickers(void)
{
    if (!s_inited)
        lay_init();
    lay_undo_push("reset stickers");
    lay_clear_all();
}

/* ---- scope -------------------------------------------------------------- */

static const char *const k_screens[LY_SCREENS] = {
    "Home", "Music", "Videos", "Pictures", "Settings"
};

int lay_scope_get(void)
{
    return s_scope;
}

const char *lay_scope_name(void)
{
    return s_scope ? "This screen" : "Whole app";
}

const char *lay_screen_name(int group)
{
    if (group < 0 || group >= LY_SCREENS)
        return "?";
    return k_screens[group];
}

void lay_scope_set(int per_screen)
{
    if (!s_inited)
        lay_init();
    per_screen = per_screen ? 1 : 0;
    if (per_screen == s_scope)
        return;
    lay_undo_push("scope");
    if (per_screen) {
        int g;

        /* Turning per-screen on copies what is on screen into every group, so
         * nothing the user already placed disappears - then they can change
         * one screen without touching the others. */
        for (g = 0; g < LY_SCREENS; g++)
            memcpy(s_screen_saved[g], s_l, sizeof(s_l));
    } else {
        /* Turning it off keeps the stack in front of the user as the whole-app
         * one, rather than jumping back to whatever Home had. */
    }
    s_scope = per_screen;
}

int lay_screen_get(void)
{
    return s_screen;
}

void lay_screen_set(int group)
{
    if (!s_inited)
        lay_init();
    if (group < 0 || group >= LY_SCREENS)
        return;
    if (group == s_screen)
        return;
    if (s_scope) {
        memcpy(s_screen_saved[s_screen], s_l, sizeof(s_l));
        memcpy(s_l, s_screen_saved[group], sizeof(s_l));
    }
    s_screen = group;
}

/* ---- presets ------------------------------------------------------------ */

#define PL(sh, xx, yy, sz, rt, hu, al, mo) \
    { (sh), (xx), (yy), (sz), (rt), (hu), (al), (mo) }

typedef struct {
    const char *name;
    const char *genre;
    int room;          /* theme index */
    int hue, sat, rgb;
    int n;
    Layer l[4];
} Preset;

/* Twenty-eight builds, each a whole look: a room, a colour and a small stack of
 * stickers that means something. The genres are what a person browses by, so a
 * seven-year-old and a forty-year-old both find something on the first page. */
static const Preset k_presets[] = {
    /* Music */
    { "Vinyl Night", "Music", 1, -1, 100, 0, 3, {
        PL(0, 0.5, 0.5, 0.62, 0, -1, 34, 3),
        PL(0, 0.5, 0.5, 0.10, 0, -1, 90, 0),
        PL(0, 0.16, 0.2, 0.10, 0.4f, -1, 60, 1) } },
    { "Neon Club", "Music", 4, 292, 78, 2, 3, {
        PL(1, 0.2, 0.25, 0.24, 0, -1, 70, 3),
        PL(1, 0.8, 0.75, 0.30, 0, -1, 50, 3),
        PL(0, 0.5, 0.5, 0.9, 0, -1, 22, 0) } },
    { "Cassette", "Music", 2, -1, 100, 0, 3, {
        PL(13, 0.5, 0.55, 0.55, 0, -1, 60, 0),
        PL(3, 0.3, 0.5, 0.10, 0, -1, 80, 0),
        PL(3, 0.7, 0.5, 0.10, 0, -1, 80, 0) } },
    { "Jazz Lounge", "Music", 0, 42, 55, 0, 2, {
        PL(6, 0.18, 0.22, 0.20, 0.3f, -1, 60, 1),
        PL(4, 0.82, 0.7, 0.16, 0, -1, 50, 1) } },
    /* Theatre */
    { "Curtain Call", "Theatre", 3, 350, 62, 0, 4, {
        PL(2, 0.1, 0.5, 0.5, 0, -1, 45, 0),
        PL(2, 0.9, 0.5, 0.5, 0, -1, 45, 0),
        PL(0, 0.5, 0.32, 0.22, 0, -1, 70, 1),
        PL(0, 0.5, 0.32, 0.34, 0, -1, 18, 0) } },
    { "Spotlight", "Theatre", 6, -1, 100, 0, 2, {
        PL(0, 0.5, 0.5, 1.1, 0, -1, 16, 0),
        PL(0, 0.5, 0.5, 0.3, 0, -1, 60, 0) } },
    { "Mask", "Theatre", 5, 200, 45, 0, 2, {
        PL(16, 0.35, 0.45, 0.3, -0.2f, -1, 55, 1),
        PL(16, 0.65, 0.55, 0.3, 0.2f, -1, 55, 1) } },
    /* Holidays */
    { "Christmas", "Holiday", 2, 148, 45, 0, 4, {
        PL(21, 0.25, 0.62, 0.34, 0, -1, 55, 0),
        PL(19, 0.5, 0.42, 0.14, 0.1f, -1, 65, 1),
        PL(20, 0.75, 0.62, 0.34, 0, -1, 55, 0),
        PL(19, 0.1, 0.2, 0.02f, 0, 0, 90, 1) } },
    { "Halloween", "Holiday", 3, 28, 72, 0, 4, {
        PL(18, 0.22, 0.6, 0.3, 0, -1, 70, 1),
        PL(18, 0.78, 0.6, 0.3, 0, -1, 70, 1),
        PL(17, 0.5, 0.3, 0.26, 0, -1, 60, 1) } },
    { "Valentine", "Holiday", 5, 348, 70, 0, 4, {
        PL(5, 0.2, 0.3, 0.14, 0.2f, -1, 70, 1),
        PL(5, 0.5, 0.18, 0.18, -0.1f, -1, 80, 1),
        PL(5, 0.8, 0.32, 0.12, 0.1f, -1, 70, 1) } },
    { "New Year", "Holiday", 1, 45, 70, 2, 4, {
        PL(6, 0.2, 0.25, 0.16, 0, -1, 80, 3),
        PL(1, 0.5, 0.4, 0.3, 0, -1, 40, 3),
        PL(6, 0.78, 0.7, 0.2, 0, -1, 70, 3) } },
    { "Easter", "Holiday", 6, 96, 40, 0, 3, {
        PL(20, 0.35, 0.6, 0.24, 0.2f, -1, 60, 1),
        PL(20, 0.65, 0.55, 0.2, -0.3f, -1, 60, 1),
        PL(2, 0.15, 0.25, 0.2, 0, -1, 50, 1) } },
    /* Nature */
    { "Forest", "Nature", 7, 140, 45, 0, 4, {
        PL(21, 0.15, 0.7, 0.4, 0, -1, 45, 0),
        PL(21, 0.38, 0.7, 0.3, 0, -1, 40, 0),
        PL(21, 0.85, 0.7, 0.36, 0, -1, 45, 0) } },
    { "Ocean", "Nature", 4, 200, 60, 1, 3, {
        PL(13, 0.5, 0.82, 1.0, 0, -1, 30, 1),
        PL(13, 0.5, 0.92, 1.2, 0, -1, 22, 1),
        PL(11, 0.3, 0.25, 0.1, 0, 190, 60, 1) } },
    { "Desert", "Nature", 0, 36, 50, 0, 2, {
        PL(8, 0.5, 0.78, 1.4, 0, -1, 26, 0),
        PL(0, 0.75, 0.28, 0.14, 0, 40, 70, 1) } },
    { "Night Sky", "Nature", 1, 240, 55, 0, 4, {
        PL(6, 0.2, 0.2, 0.04f, 0, -1, 90, 1),
        PL(6, 0.62, 0.14, 0.03f, 0, -1, 80, 1),
        PL(6, 0.82, 0.44, 0.05f, 0, -1, 90, 1),
        PL(0, 0.85, 0.22, 0.09, 0, -1, 60, 1) } },
    /* Retro */
    { "Arcade", "Retro", 4, 180, 80, 2, 3, {
        PL(1, 0.25, 0.3, 0.2, 0, -1, 60, 3),
        PL(1, 0.75, 0.7, 0.16, 0, -1, 50, 3),
        PL(3, 0.5, 0.5, 0.12, 0, -1, 70, 1) } },
    { "VHS", "Retro", 5, 300, 40, 0, 2, {
        PL(13, 0.5, 0.6, 1.2, 0, -1, 18, 0),
        PL(6, 0.85, 0.15, 0.06f, 0, -1, 80, 1) } },
    { "8-bit", "Retro", 2, 120, 75, 0, 3, {
        PL(3, 0.3, 0.4, 0.06f, 0, -1, 90, 0),
        PL(3, 0.4, 0.4, 0.06f, 0, -1, 90, 0),
        PL(3, 0.5, 0.4, 0.06f, 0, -1, 90, 0) } },
    /* Minimal */
    { "Paper", "Minimal", 6, -1, 100, 0, 2, {
        PL(5, 0.82, 0.18, 0.06f, 0, -1, 30, 0) } },
    { "Ink", "Minimal", 6, -1, 100, 0, 1, {
        PL(12, 0.5, 0.5, 0.9, 0.6f, -1, 14, 3) } },
    { "Mono", "Minimal", 0, -1, 100, 0, 2, {
        PL(0, 0.1, 0.9, 0.3, 0, -1, 12, 0),
        PL(0, 0.9, 0.1, 0.3, 0, -1, 12, 0) } },
    /* Cute */
    { "Candy", "Cute", 5, 320, 60, 0, 4, {
        PL(24, 0.2, 0.3, 0.16, 0.2f, -1, 60, 1),
        PL(5, 0.5, 0.2, 0.12, 0, -1, 60, 1),
        PL(2, 0.8, 0.32, 0.16, 0, -1, 55, 1) } },
    { "Pastel", "Cute", 6, 200, 35, 0, 3, {
        PL(3, 0.15, 0.15, 0.3, 0, -1, 22, 1),
        PL(3, 0.85, 0.85, 0.3, 0, -1, 22, 1),
        PL(22, 0.8, 0.2, 0.14, 0, -1, 40, 1) } },
    { "Cats", "Cute", 7, 30, 45, 0, 3, {
        PL(23, 0.18, 0.75, 0.18, 0, -1, 45, 1),
        PL(23, 0.82, 0.75, 0.18, 0, -1, 45, 1) } },
    /* Space */
    { "Nebula", "Space", 4, 265, 65, 1, 4, {
        PL(1, 0.3, 0.4, 0.6, 0, -1, 20, 3),
        PL(1, 0.7, 0.6, 0.5, 0, -1, 16, 3),
        PL(6, 0.2, 0.2, 0.05f, 0, -1, 90, 1),
        PL(6, 0.8, 0.75, 0.04f, 0, -1, 90, 1) } },
    { "Cosmos", "Space", 1, 220, 60, 2, 3, {
        PL(4, 0.5, 0.5, 0.7, 0, -1, 18, 3),
        PL(0, 0.5, 0.5, 0.12, 0, -1, 70, 1),
        PL(6, 0.15, 0.8, 0.04f, 0, -1, 80, 1) } },
    /* Seasons */
    { "Winter", "Season", 2, 195, 35, 0, 4, {
        PL(12, 0.2, 0.2, 0.1, 0, -1, 50, 3),
        PL(12, 0.7, 0.15, 0.07f, 0, -1, 40, 3),
        PL(12, 0.85, 0.6, 0.12, 0, -1, 45, 3),
        PL(12, 0.35, 0.75, 0.08f, 0, -1, 40, 3) } },
    { "Summer", "Season", 6, 40, 60, 0, 3, {
        PL(0, 0.82, 0.2, 0.16, 0, 40, 80, 1),
        PL(13, 0.5, 0.85, 1.1, 0, -1, 16, 1),
        PL(18, 0.2, 0.7, 0.12, 0.3f, -1, 45, 1) } }
};

#undef PL

int preset_count(void)
{
    return (int)(sizeof(k_presets) / sizeof(k_presets[0]));
}

const char *preset_name(int i)
{
    return (i < 0 || i >= preset_count()) ? "?" : k_presets[i].name;
}

const char *preset_genre(int i)
{
    return (i < 0 || i >= preset_count()) ? "?" : k_presets[i].genre;
}

void preset_apply(int i)
{
    const Preset *p;
    int k;

    if (!s_inited)
        lay_init();
    if (i < 0 || i >= preset_count())
        return;
    p = &k_presets[i];
    lay_undo_push("apply preset");
    for (k = 0; k < LY_MAX; k++)
        empty_layer(&s_l[k]);
    for (k = 0; k < p->n && k < 4; k++)
        s_l[k] = p->l[k];
    s_sel = 0;
}

int preset_shape(int i, int slot)
{
    if (i < 0 || i >= preset_count() || slot < 0 || slot >= 4)
        return -1;
    if (slot >= k_presets[i].n)
        return -1;
    return k_presets[i].l[slot].shape;
}

void preset_theme(int i, int *room, int *hue, int *sat, int *rgb)
{
    if (room) *room = 0;
    if (hue)  *hue = -1;
    if (sat)  *sat = 100;
    if (rgb)  *rgb = 0;
    if (i < 0 || i >= preset_count())
        return;
    if (room) *room = k_presets[i].room;
    if (hue)  *hue = k_presets[i].hue;
    if (sat)  *sat = k_presets[i].sat;
    if (rgb)  *rgb = k_presets[i].rgb;
}

int lay_freeze(const char *name)
{
    DecorPart part[LY_MAX];
    float cx = 0.0f, cy = 0.0f;
    int   used = 0, parts = 0, i;
    char  auto_name[24];

    if (!s_inited)
        lay_init();
    for (i = 0; i < LY_MAX; i++) {
        if (s_l[i].shape < 0 || decor_is_custom(s_l[i].shape))
            continue;
        cx += s_l[i].x;
        cy += s_l[i].y;
        used++;
    }
    if (!used)
        return -1;
    cx /= (float)used;
    cy /= (float)used;
    for (i = 0; i < LY_MAX && parts < DECOR_CUSTOM_PARTS; i++) {
        const Layer *l = &s_l[i];

        if (l->shape < 0 || decor_is_custom(l->shape))
            continue;
        part[parts].shape = l->shape;
        part[parts].dx = (l->x - cx) * 2.0f;
        part[parts].dy = (l->y - cy) * 2.0f;
        part[parts].size = l->size;
        part[parts].rot = l->rot;
        parts++;
    }
    if (name && name[0])
        return decor_custom_add(name, part, parts);
    snprintf(auto_name, sizeof(auto_name), "Shape %d", decor_custom_count() + 1);
    return decor_custom_add(auto_name, part, parts);
}

/* ---- saved builds ------------------------------------------------------- */

int slot_count(void)
{
    return LY_SLOTS;
}

int slot_used(int i)
{
    return (i < 0 || i >= LY_SLOTS) ? 0 : s_slot_used[i];
}

const char *slot_name(int i)
{
    return (i < 0 || i >= LY_SLOTS) ? "?" : s_slot_name[i];
}

int slot_save(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_SLOTS)
        return 0;
    memcpy(s_slot[i], s_l, sizeof(s_l));
    s_slot_used[i] = 1;
    snprintf(s_slot_name[i], sizeof(s_slot_name[i]), "Build %d", i + 1);
    lay_save();
    return 1;
}

int slot_load(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= LY_SLOTS || !s_slot_used[i])
        return 0;
    lay_undo_push("load build");
    memcpy(s_l, s_slot[i], sizeof(s_l));
    s_sel = 0;
    return 1;
}

void slot_clear(int i)
{
    if (i < 0 || i >= LY_SLOTS)
        return;
    s_slot_used[i] = 0;
    snprintf(s_slot_name[i], sizeof(s_slot_name[i]), "Empty");
    lay_save();
}

/* ---- layout and buttons ------------------------------------------------- */

int layout_count(void)
{
    return 3;
}

const char *layout_name(int i)
{
    return (i < 0 || i >= 3) ? "?" : k_layout[i];
}

int layout_get(void)
{
    if (!s_inited)
        lay_init();
    return s_layout;
}

void layout_set(int i)
{
    if (!s_inited)
        lay_init();
    if (i < 0 || i >= layout_count())
        return;
    s_layout = i;
    lay_save();
}

void layout_reset(void)
{
    layout_set(0);
}

const char *action_name(int a)
{
    return (a < 0 || a >= ACT_COUNT) ? "?" : k_actions[a];
}

int button_count(void)
{
    return (int)(sizeof(k_buttons) / sizeof(k_buttons[0]));
}

const char *button_name(int b)
{
    return (b < 0 || b >= button_count()) ? "?" : k_buttons[b];
}

int button_get(int action)
{
    if (!s_inited)
        lay_init();
    if (action < 0 || action >= ACT_COUNT)
        return 0;
    return s_btn[action];
}

void button_set(int action, int button)
{
    int other;

    if (!s_inited)
        lay_init();
    if (action < 0 || action >= ACT_COUNT ||
        button < 0 || button >= button_count())
        return;
    if (s_btn[action] == button)
        return;
    /* Two actions on one button is how a control scheme becomes unusable, so a
     * move is a swap: whatever had it gets the one being moved. */
    for (other = 0; other < ACT_COUNT; other++)
        if (other != action && s_btn[other] == button)
            s_btn[other] = s_btn[action];
    s_btn[action] = button;
    lay_save();
}

void button_reset(int action)
{
    static const int def[ACT_COUNT] = { 0, 1, 2, 3 };

    if (action < 0 || action >= ACT_COUNT)
        return;
    button_set(action, def[action]);
}

void buttons_reset(void)
{
    int a;

    for (a = 0; a < ACT_COUNT; a++)
        button_reset(a);
}

/* ---- persistence -------------------------------------------------------- */

void lay_save(void)
{
    char  dir[224], path[256];
    FILE *f;
    int   i;

    dir_of(dir, sizeof(dir));
    mkdir(dir, 0777);
    file_of(path, sizeof(path), STYLE_FILE);
    f = fopen(path, "wb");
    if (!f)
        return;
    fprintf(f, "style 2\n");
    fprintf(f, "scope %d\n", s_scope);
    fprintf(f, "layout %d\n", s_layout);
    fprintf(f, "buttons %d %d %d %d\n", s_btn[0], s_btn[1], s_btn[2], s_btn[3]);
    {
        int g, groups = s_scope ? LY_SCREENS : 1;

        for (g = 0; g < groups; g++) {
            const Layer *set = (!s_scope || g == s_screen) ? s_l
                                                        : s_screen_saved[g];

            fprintf(f, "screen %d\n", g);
            for (i = 0; i < LY_MAX; i++) {
                const Layer *l = &set[i];

                if (l->shape < 0)
                    fprintf(f, "layer %d -1\n", i);
                else
                    fprintf(f, "layer %d %d %.4f %.4f %.4f %.4f %d %d %d\n", i,
                            l->shape, l->x, l->y, l->size, l->rot, l->hue,
                            l->alpha, l->motion);
            }
        }
    }
    for (i = 0; i < decor_custom_count(); i++) {
        int k;

        fprintf(f, "custom %d %s %d\n", i, decor_custom_name(i),
                decor_custom_parts(i));
        for (k = 0; k < decor_custom_parts(i); k++) {
            const DecorPart *p = decor_custom_part(i, k);

            if (!p)
                break;
            fprintf(f, "custompart %d %d %.4f %.4f %.4f %.4f\n", i, p->shape,
                    (double)p->dx, (double)p->dy, (double)p->size,
                    (double)p->rot);
        }
    }
    for (i = 0; i < LY_SLOTS; i++) {
        int k;

        if (!s_slot_used[i]) {
            fprintf(f, "slot %d -\n", i);
            continue;
        }
        fprintf(f, "slot %d %s\n", i, s_slot_name[i]);
        for (k = 0; k < LY_MAX; k++) {
            const Layer *l = &s_slot[i][k];

            if (l->shape >= 0)
                fprintf(f, "slotlayer %d %d %d %.4f %.4f %.4f %.4f %d %d %d\n",
                        i, k, l->shape, l->x, l->y, l->size, l->rot, l->hue,
                        l->alpha, l->motion);
        }
    }
    fclose(f);
}

void lay_load(void)
{
    char  path[256];
    FILE *f;
    char  line[256];
    int   i;

    DecorPart stage[DECOR_CUSTOM_MAX][DECOR_CUSTOM_PARTS];
    char      stage_name[DECOR_CUSTOM_MAX][24];
    int       stage_n[DECOR_CUSTOM_MAX];

    memset(stage, 0, sizeof(stage));
    memset(stage_n, 0, sizeof(stage_n));
    memset(stage_name, 0, sizeof(stage_name));
    file_of(path, sizeof(path), STYLE_FILE);
    f = fopen(path, "rb");
    if (!f)
        return;
    {
        int target = 0;

    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "scope ", 6))
            s_scope = atoi(line + 6) ? 1 : 0;
        else if (!strncmp(line, "screen ", 7)) {
            target = atoi(line + 7);
            if (target < 0 || target >= LY_SCREENS)
                target = 0;
        }
        else if (!strncmp(line, "layout ", 7))
            s_layout = atoi(line + 7);
        else if (!strncmp(line, "buttons ", 8))
            sscanf(line + 8, "%d %d %d %d", &s_btn[0], &s_btn[1], &s_btn[2],
                   &s_btn[3]);
        else if (!strncmp(line, "layer ", 6)) {
            int idx = -1, shape = -1, hue = -1, alpha = 110, motion = 1, got;
            float x = 0.5f, y = 0.5f, size = 0.2f, rot = 0.0f;

            got = sscanf(line + 6, "%d %d %f %f %f %f %d %d %d", &idx, &shape,
                         &x, &y, &size, &rot, &hue, &alpha, &motion);
            if (got >= 2 && idx >= 0 && idx < LY_MAX) {
                Layer *dst = &s_screen_saved[target][idx];

                if (shape < 0 || shape >= decor_count()) {
                    empty_layer(dst);
                } else {
                    dst->shape = shape;
                    dst->x = x;
                    dst->y = y;
                    dst->size = size;
                    dst->rot = rot;
                    dst->hue = hue;
                    dst->alpha = alpha;
                    dst->motion = motion;
                }
            }
        } else if (!strncmp(line, "custom ", 7)) {
            int idx, n, got;
            char name[24] = "";

            got = sscanf(line + 7, "%d %23s %d", &idx, name, &n);
            if (got >= 1 && idx >= 0 && idx < DECOR_CUSTOM_MAX) {
                stage_n[idx] = got >= 3 ? n : 0;
                snprintf(stage_name[idx], sizeof(stage_name[idx]), "%s",
                         got >= 2 ? name : "");
            }
        } else if (!strncmp(line, "custompart ", 11)) {
            int idx, k, shape;
            float dx, dy, sz, rot;

            if (sscanf(line + 11, "%d %d %d %f %f %f %f", &idx, &k, &shape,
                       &dx, &dy, &sz, &rot) == 7)
                if (idx >= 0 && idx < DECOR_CUSTOM_MAX &&
                    k >= 0 && k < DECOR_CUSTOM_PARTS) {
                    stage[idx][k].shape = shape;
                    stage[idx][k].dx = dx;
                    stage[idx][k].dy = dy;
                    stage[idx][k].size = sz;
                    stage[idx][k].rot = rot;
                }
        } else if (!strncmp(line, "slot ", 5)) {
            int idx;
            char name[32] = "";

            if (sscanf(line + 5, "%d %31s", &idx, name) == 2 && idx >= 0 &&
                idx < LY_SLOTS && strcmp(name, "-") != 0) {
                s_slot_used[idx] = 1;
                {
                    size_t n = strlen(name);

                    if (n >= sizeof(s_slot_name[idx]))
                        n = sizeof(s_slot_name[idx]) - 1;
                    memcpy(s_slot_name[idx], name, n);
                    s_slot_name[idx][n] = 0;
                }
            }
        } else if (!strncmp(line, "slotlayer ", 10)) {
            int slot, k, shape, hue, alpha, motion;
            float x, y, size, rot;

            if (sscanf(line + 10, "%d %d %d %f %f %f %f %d %d %d", &slot, &k,
                       &shape, &x, &y, &size, &rot, &hue, &alpha, &motion) == 10)
                if (slot >= 0 && slot < LY_SLOTS && k >= 0 && k < LY_MAX) {
                    s_slot[slot][k].shape = shape;
                    s_slot[slot][k].x = x;
                    s_slot[slot][k].y = y;
                    s_slot[slot][k].size = size;
                    s_slot[slot][k].rot = rot;
                    s_slot[slot][k].hue = hue;
                    s_slot[slot][k].alpha = alpha;
                    s_slot[slot][k].motion = motion;
                }
        }
    }
    fclose(f);
    }

    /* The saved shapes are rebuilt in their own order, so a custom id in a
     * build still names the same shape after a restart. */
    decor_custom_clear_all();
    for (i = 0; i < DECOR_CUSTOM_MAX; i++)
        if (stage_n[i] > 0)
            decor_custom_add(stage_name[i], stage[i], stage_n[i]);

    /* The live stack is the one the current screen owns; in whole-app mode it
     * is the single stack in slot 0, and the screen number means nothing. */
    if (s_scope) {
        if (s_screen < 0 || s_screen >= LY_SCREENS)
            s_screen = 0;
        memcpy(s_l, s_screen_saved[s_screen], sizeof(s_l));
    } else {
        s_screen = 0;
        memcpy(s_l, s_screen_saved[0], sizeof(s_l));
    }
    for (i = 0; i < ACT_COUNT; i++)
        if (s_btn[i] < 0 || s_btn[i] >= button_count())
            s_btn[i] = i;
    if (s_layout < 0 || s_layout >= layout_count())
        s_layout = 0;
}

/* ---- drawing ------------------------------------------------------------ */

static uint32_t layer_rgb(const Layer *l, uint32_t accent)
{
    if (l->hue < 0)
        return accent;
    return theme_wheel_rgb(l->hue, 78);
}

static void stack_into(Canvas *c, float t, uint32_t accent, int ox, int oy,
                       int w, int h)
{
    int i, base = w < h ? w : h;

    for (i = 0; i < LY_MAX; i++) {
        const Layer *l = &s_l[i];
        DecorDraw d;
        float x, y, rot;

        if (l->shape < 0)
            continue;
        x = l->x;
        y = l->y;
        rot = l->rot;
        switch (l->motion) {
        case 1:
            x += 0.02f * sinf(t * 0.25f + (float)i);
            break;
        case 2:
            y += 0.015f * sinf(t * 0.5f + (float)i * 1.7f);
            break;
        case 3:
            rot += t * 0.25f;
            break;
        default:
            break;
        }
        d.id = l->shape;
        d.cx = ox + (int)(x * (float)w);
        d.cy = oy + (int)(y * (float)h);
        d.size = (int)(l->size * (float)base);
        d.rgb = layer_rgb(l, accent);
        d.alpha = l->alpha;
        d.spin = rot;
        decor_draw(c, &d);
    }
}

void lay_draw(Canvas *c, float t, uint32_t accent, int w, int h, float s)
{
    (void)s;
    stack_into(c, t, accent, 0, 0, w, h);
}

/* The same stack, into a box: the editor's stage preview is drawn by the same
 * code that paints the shell, so the preview cannot flatter the result. */
void lay_draw_at(Canvas *c, float t, uint32_t accent, int x, int y, int w, int h)
{
    stack_into(c, t, accent, x, y, w, h);
}

void lay_draw_one(Canvas *c, const Layer *l, float t, uint32_t accent,
                  int cx, int cy, int box)
{
    DecorDraw d;
    float rot = l ? l->rot : 0.0f;

    if (!l || l->shape < 0)
        return;
    if (l->motion == 3)
        rot += t * 0.25f;
    d.id = l->shape;
    d.cx = cx;
    d.cy = cy;
    d.size = box;
    d.rgb = layer_rgb(l, accent);
    d.alpha = l->alpha;
    d.spin = rot;
    decor_draw(c, &d);
}
