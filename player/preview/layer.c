/* layer.c - proves src/ui_layer.c on its own, before any screen depends on it.
 *
 * Draws the redesigned home screen with nothing but the layer: a spine of six
 * places, a stage that says what this console holds, and a foot line that
 * carries provenance instead of prompts. Two canvases, because the layout has
 * to survive 960x540 as well as 1920x1080.
 *
 *   ./build/layer out.bmp 1920 1080
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL2/SDL.h>

#include "../src/ui_layer.h"
#include "../src/font_atlas.h"
#include "../src/font_inter.h"

typedef struct { const char *name; const char *count; } Place;

static const Place k_places[] = {
    { "HOME",     "" },
    { "MUSIC",    "2,921" },
    { "VIDEOS",   "41" },
    { "PICTURES", "1,208" },
    { "ARCHIVE",  "v110-v144" },
    { "SETTINGS", "" },
};

/* each place carries its own media colour: that is what makes the spine a map
 * rather than a menu */
static UiPaint place_color(int i)
{
    switch (i) {
    case 1: return (UiPaint){  70, 232, 190, 255 };   /* music   */
    case 2: return (UiPaint){ 118, 172, 255, 255 };   /* video   */
    case 3: return (UiPaint){ 255, 186, 120, 255 };   /* pictures*/
    case 4: return (UiPaint){ 184, 160, 255, 255 };   /* archive */
    case 5: return (UiPaint){ 150, 162, 174, 255 };   /* settings*/
    default: return (UiPaint){ 214, 226, 230, 255 };  /* home    */
    }
}

#define PLACES ((int)(sizeof(k_places) / sizeof(k_places[0])))

static UiPal palette(void)
{
    UiPal p;

    memset(&p, 0, sizeof(p));
    p.ink         = (UiPaint){ 238, 244, 246, 255 };
    p.dim         = (UiPaint){ 158, 184, 188, 255 };
    p.faint       = (UiPaint){ 112, 140, 146, 255 };
    p.surface     = (UiPaint){  18,  40,  46, 214 };
    p.lip         = (UiPaint){ 255, 255, 255,  60 };
    p.accent      = (UiPaint){  70, 232, 190, 255 };
    p.accent_soft = (UiPaint){  70, 232, 190,  44 };
    p.sunken      = (UiPaint){   0,   0,   0,  90 };
    p.radius      = 26;
    return p;
}

/* small accessors so the draw calls read as one line each */
static UiPaint p_ink(void)         { return palette().ink; }
static UiPaint p_dim(void)         { return palette().dim; }
static UiPaint p_faint(void)       { return palette().faint; }
static UiPaint p_accent(void)      { return palette().accent; }

/* the room: one vertical fall, slightly warmer at the top like a lit ceiling */
static void room(SDL_Renderer *r, int w, int h)
{
    UiPaint top = { 12, 30, 34, 255 };
    UiPaint bot = {  3,  9, 12, 255 };

    ui_fill_grad(r, (UiR){ 0, 0, 1920, 1080 }, 0, top, bot);
    (void)w; (void)h;
}

static void spine(SDL_Renderer *r, UiR box, int sel)
{
    int i;

    for (i = 0; i < PLACES; i++) {
        UiR row = { box.x, box.y + i * 104, box.w, 96 };
        int lit = (i == sel);
        UiPaint mark = place_color(i);
        char num[4];

        num[0] = '0';
        num[1] = (char)('1' + i);
        num[2] = 0;

        if (lit)
            ui_slab(r, row, 1);
        mark.a = lit ? 255 : 120;
        ui_fill(r, (UiR){ row.x + 4, row.y + 30, 3, 40 }, mark);

        ui_text(r, row.x + 32, row.y + 38, UI_T_MICRO, num,
                lit ? mark : p_faint(), 2);
        ui_text(r, row.x + 88, row.y + 26, UI_T_BODY, k_places[i].name,
                lit ? p_ink() : p_dim(), 0);
        if (k_places[i].count[0])
            ui_text_right(r, row.x + row.w - 32, row.y + 34, UI_T_LABEL,
                          k_places[i].count, p_faint(), 0);
    }
}

/* one recent item: a small slab with the place's mark, its name and a note */
static void recent(SDL_Renderer *r, UiR box, const char *kind, const char *name,
                   const char *note, int place)
{
    UiPaint mark = place_color(place);

    ui_slab(r, box, 0);
    ui_fill(r, (UiR){ box.x + 28, box.y + 28, 3, 24 }, mark);
    ui_text(r, box.x + 44, box.y + 30, UI_T_MICRO, kind, p_faint(), 2);
    ui_text_clip(r, box.x + 28, box.y + 72, UI_T_BODY, box.w - 56, name,
                 p_ink(), 0);
    ui_text_clip(r, box.x + 28, box.y + 118, UI_T_LABEL, box.w - 56, note,
                 p_dim(), 1);
}

static void stage(SDL_Renderer *r, UiR box)
{
    UiR card;
    UiR strip;
    int y, cw;

    y = box.y + 8;
    ui_text(r, box.x, y, UI_T_MICRO, "THIS CONSOLE", p_faint(), 3);

    y += 46;
    ui_text(r, box.x, y, UI_T_H1, "ULTIMATE MEDIA PLAYER", p_ink(), 0);

    y += 84;
    ui_text(r, box.x, y, UI_T_CAPTION,
            "2,921 TRACKS    41 VIDEOS    1,208 PICTURES", p_dim(), 0);

    /* the middle of the screen is where you left off, not empty air */
    y = box.y + 214;
    ui_text(r, box.x, y, UI_T_MICRO, "CONTINUE", p_faint(), 3);

    strip = (UiR){ box.x, y + 34, box.w, 200 };
    cw = (strip.w - 2 * UI_S6) / 3;
    recent(r, (UiR){ strip.x, strip.y, cw, 186 }, "LAST PLAYED",
           "Midnight Drive (Extended Mix)", "THE NEON DIVISION   ·   1:48 / 4:42", 1);
    recent(r, (UiR){ strip.x + cw + UI_S6, strip.y, cw, 186 }, "LAST VIDEO",
           "The Long Way Home (Director's Cut)", "1 H 52 M   ·   1080P", 2);
    recent(r, (UiR){ strip.x + 2*(cw + UI_S6), strip.y, cw, 186 }, "NEWEST PHOTO",
           "Sunset at the pier", "4000 X 3000   ·   IMG_0412.JPG", 3);

    /* the thing this screen is for: what is playing right now */
    card = (UiR){ box.x, box.y + box.h - 176, box.w, 176 };
    ui_slab(r, card, 0);

    ui_text(r, card.x + 40, card.y + 26, UI_T_MICRO, "NOW PLAYING",
            p_faint(), 3);
    ui_text(r, card.x + 40, card.y + 58, UI_T_HEAD,
            "Midnight Drive (Extended Mix)", p_ink(), 0);
    ui_text(r, card.x + 40, card.y + 102, UI_T_LABEL,
            "THE NEON DIVISION", p_dim(), 1);

    ui_bar(r, (UiR){ card.x + 40, card.y + 138, card.w - 80, 6 }, 0.38f,
           p_accent());
    ui_text(r, card.x + 40, card.y + 148, UI_T_MICRO, "1:48", p_faint(), 1);
    ui_text_right(r, card.x + card.w - 40, card.y + 148, UI_T_MICRO, "4:42",
                  p_faint(), 1);
}

static void foot(SDL_Renderer *r, UiR box)
{
    ui_text(r, box.x, box.y + 6, UI_T_MICRO, "GITHUB.COM/SHANERM420",
            p_faint(), 2);
    ui_text_right(r, box.x + box.w, box.y + 6, UI_T_MICRO,
                  "BUILD V1.44   18 LOOKS", p_faint(), 2);
}

static void home(SDL_Renderer *r)
{
    UiPal pal = palette();
    UiR sp, st, ft;

    room(r, 1920, 1080);
    ui_shell(1920, 1080, &sp, &st, &ft);
    spine(r, sp, 0);
    stage(r, st);
    foot(r, ft);
    (void)pal;
}

/* ---- music: the first real screen on the layer ----------------------------
 *
 * The list is the screen. The playing row carries its own progress and its own
 * transport, the page hints sit at the list's top and bottom, and there is no
 * bar across the foot, because the only thing a foot bar ever did here was
 * offer keys that did nothing.
 */
static const char *const k_songs[] = {
    "Midnight Drive (Extended Mix)",
    "Neon Skyline",
    "Organ Suite in D minor",
    "Short",
    "A Really Long Track Name That Should Be Cut With An Ellipsis",
    "Harbor Lights",
    "Slow Motion",
    "Encore",
};

#define SONGS ((int)(sizeof(k_songs) / sizeof(k_songs[0])))

static void music(SDL_Renderer *r)
{
    UiPal pal = palette();
    UiR sp, st, ft, list;
    int i, y;
    UiPaint accent = pal.accent;

    room(r, 1920, 1080);
    ui_shell(1920, 1080, &sp, &st, &ft);
    spine(r, sp, 1);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "MUSIC    TRACKS", pal.faint, 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1, "2,921 TRACKS", pal.ink, 0);
    ui_text(r, st.x, st.y + 128, UI_T_CAPTION, "BY TITLE    ·    SCANNED 4 MIN AGO",
            pal.dim, 1);

    /* page hints live on the list they page */
    y = st.y + 186;
    ui_text(r, st.x, y, UI_T_MICRO, "L2  PAGE UP", pal.faint, 2);
    ui_text_right(r, st.x + st.w, y, UI_T_MICRO, "R2  PAGE DOWN", pal.faint, 2);

    /* the list takes the space between the header and the token row, and no
     * more: a list that runs into the foot line is the defect that made the old
     * screens feel cramped */
    {
        int top = y + 30;
        int bottom = st.y + st.h - 72;
        int rh = (bottom - top) / SONGS;

        list = (UiR){ st.x, top, st.w, rh * SONGS };
    }

    for (i = 0; i < SONGS; i++) {
        UiR cell = { list.x, list.y + i * (list.h / SONGS), list.w, list.h / SONGS };
        int playing = (i == 0);

        if (i == 1) {                       /* the row the cursor is on */
            UiPaint wash = pal.surface;

            wash.a = 130;
            ui_fill_round(r, cell, pal.radius, wash);
        }
        if (playing)
            ui_fill(r, (UiR){ cell.x, cell.y + 10, 3, cell.h - 20 }, accent);

        ui_text(r, cell.x + 32, cell.y + 10, UI_T_BODY, k_songs[i],
                playing ? pal.ink : pal.dim, 0);

        if (playing) {
            ui_bar(r, (UiR){ cell.x + 32, cell.y + cell.h - 18, 220, 4 }, 0.38f,
                   accent);
            ui_text_right(r, cell.x + cell.w - 24, cell.y + cell.h - 30,
                          UI_T_MICRO, "PLAYING   1:48 / 4:42", pal.accent, 1);
        } else {
            ui_text_right(r, cell.x + cell.w - 24, cell.y + 22, UI_T_LABEL,
                          i == 2 ? "4:12" : i == 7 ? "3:05" : "3:48",
                          pal.faint, 0);
        }
    }

    /* the actions that belong to the list, at its foot and nowhere else */
    y = st.y + st.h - 44;
    ui_token(r, st.x, y, UI_T_MICRO, "X", "PLAY");     /* Cross, never a glyph */
    ui_token(r, st.x + 140, y, UI_T_MICRO, "SQ", "SHUFFLE");
    ui_token(r, st.x + 320, y, UI_T_MICRO, "L1", "RESCAN");

    foot(r, ft);
}

/* ---- videos -------------------------------------------------------------- */
static const char *const k_films[] = {
    "Concert Footage 2019.mp4",
    "The Long Way Home (Director's Cut).mp4",
    "Slow Motion Test.mov",
    "Holiday 2024.mp4",
    "An Extremely Long Video File Name That Runs Out Of Room.mp4",
};

#define FILMS ((int)(sizeof(k_films) / sizeof(k_films[0])))

static void videos(SDL_Renderer *r)
{
    UiPal pal = palette();
    UiR sp, st, ft, list, screen;
    int i, top, rh, listw = 520;
    UiPaint black = { 0, 0, 0, 255 };

    room(r, 1920, 1080);
    ui_shell(1920, 1080, &sp, &st, &ft);
    spine(r, sp, 2);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "VIDEOS    41 FILES", pal.faint, 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1, "THE PICTURE", pal.ink, 0);

    top = st.y + 150;
    list = (UiR){ st.x, top, listw, st.y + st.h - 60 - top };
    rh = list.h / FILMS;

    for (i = 0; i < FILMS; i++) {
        UiR cell = { list.x, list.y + i * rh, list.w, rh };

        if (i == 1) {
            UiPaint wash = pal.surface;

            wash.a = 140;
            ui_fill_round(r, cell, pal.radius, wash);
        }
        ui_text_clip(r, cell.x + 24, cell.y + 10, UI_T_BODY, cell.w - 48,
                     k_films[i], i == 1 ? pal.ink : pal.dim, 0);
        ui_text(r, cell.x + 24, cell.y + 40, UI_T_MICRO,
                i == 1 ? "1 H 52 M    1080P" : "45 M    720P",
                pal.faint, 1);
    }

    /* the picture, and the transport under the bar it moves */
    screen = (UiR){ st.x + listw + 48, top, st.w - listw - 48,
                    st.y + st.h - 130 - top };
    ui_fill_round(r, screen, pal.radius, black);
    ui_text_center(r, screen.x + screen.w / 2, screen.y + screen.h / 2 - 14,
                   UI_T_MICRO, "PREVIEW", pal.faint, 3);

    ui_bar(r, (UiR){ screen.x, screen.y + screen.h + 28, screen.w, 4 }, 0.16f,
           pal.accent);
    ui_text(r, screen.x, screen.y + screen.h + 42, UI_T_MICRO, "0:18",
            pal.faint, 1);
    ui_text_right(r, screen.x + screen.w, screen.y + screen.h + 42, UI_T_MICRO,
                  "1:52:40", pal.faint, 1);

    ui_token(r, screen.x, screen.y + screen.h + 74, UI_T_MICRO, "X", "PLAY");
    ui_token(r, screen.x + 150, screen.y + screen.h + 74, UI_T_MICRO, "OPT",
             "PICTURE");
    ui_token(r, screen.x + 360, screen.y + screen.h + 74, UI_T_MICRO, "SQ",
             "SUBTITLES");

    foot(r, ft);
}

/* ---- pictures ------------------------------------------------------------ */
static void pictures(SDL_Renderer *r)
{
    UiPal pal = palette();
    UiR sp, st, ft, plate, rail;
    int i, rh;
    UiPaint matte = { 6, 8, 10, 255 };
    static const char *const k_names[] = {
        "IMG_0001.JPG", "IMG_0002.JPG", "Sunset at the pier.jpg",
        "Family BBQ 2023.png", "IMG_0009.JPG", "Screenshot 2026-11-01.bmp",
    };

    room(r, 1920, 1080);
    ui_shell(1920, 1080, &sp, &st, &ft);
    spine(r, sp, 3);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "PICTURES    1,208", pal.faint, 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1, "SUNSET AT THE PIER", pal.ink, 0);
    ui_text(r, st.x, st.y + 128, UI_T_CAPTION, "4000 X 3000    ·    3 OF 1,208",
            pal.dim, 1);

    plate = (UiR){ st.x, st.y + 176, st.w - 300, 470 };
    ui_fill_round(r, plate, pal.radius, matte);
    ui_text_center(r, plate.x + plate.w / 2, plate.y + plate.h / 2 - 12,
                   UI_T_MICRO, "PHOTOGRAPH", pal.faint, 3);

    /* next and previous on the image's own thirds, never in a bar */
    ui_chevron(r, plate.x + 32, plate.y + plate.h / 2, 20, pal.dim, -1);
    ui_chevron(r, plate.x + plate.w - 32, plate.y + plate.h / 2, 20, pal.dim, 1);

    rail = (UiR){ st.x + st.w - 252, st.y + 176, 252, 470 };
    rh = rail.h / 6;
    for (i = 0; i < 6; i++) {
        UiR cell = { rail.x, rail.y + i * rh, rail.w, rh };
        UiPaint wash = pal.surface;

        wash.a = (i == 2) ? 150 : 90;
        ui_fill_round(r, ui_inset4(cell, 0, 6), pal.radius, wash);
        ui_text_clip(r, cell.x + 16, cell.y + rh / 2 - 10, UI_T_LABEL,
                     cell.w - 32, k_names[i], i == 2 ? pal.ink : pal.dim, 0);
    }

    ui_token(r, st.x, plate.y + plate.h + 34, UI_T_MICRO, "X", "INFO");
    ui_token(r, st.x + 130, plate.y + plate.h + 34, UI_T_MICRO, "SQ",
             "SLIDESHOW");
    ui_token(r, st.x + 380, plate.y + plate.h + 34, UI_T_MICRO, "OPT",
             "FIT");

    foot(r, ft);
}

/* ---- settings ------------------------------------------------------------ */
static void settings(SDL_Renderer *r)
{
    UiPal pal = palette();
    UiR sp, st, ft;
    static const char *const k_label[] = {
        "SKIN", "VISUALIZATION", "SUBTITLES", "VOLUME", "MUTE",
        "VIDEO FIT", "PICTURE FIT", "LOG LEVEL",
    };
    static const char *const k_value[] = {
        "AURORA", "LIQUID  9/18", "NORMAL", "-9 DB", "OFF",
        "FIT", "FIT", "SUMMARY",
    };
    int i, rh, top;
#define ROWS 8
    room(r, 1920, 1080);
    ui_shell(1920, 1080, &sp, &st, &ft);
    spine(r, sp, 5);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "SETTINGS", pal.faint, 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1, "THE SYSTEM", pal.ink, 0);
    ui_text(r, st.x, st.y + 128, UI_T_CAPTION,
            "EIGHTY-EIGHT KEYS    ·    SAVED ON CHANGE", pal.dim, 1);

    top = st.y + 176;
    rh = (st.y + st.h - 40 - top) / ROWS;

    for (i = 0; i < ROWS; i++) {
        UiR cell = { st.x, top + i * rh, st.w, rh };
        int sel = (i == 1);

        if (sel) {
            UiPaint wash = pal.surface;

            wash.a = 150;
            ui_fill_round(r, ui_inset4(cell, 0, 8), pal.radius, wash);
        }
        ui_text(r, cell.x + 32, cell.y + (rh - 26) / 2, UI_T_BODY, k_label[i],
                sel ? pal.ink : pal.dim, 1);

        /* the row holds its own value and its own arrows */
        {
            int vx = cell.x + cell.w - 220;

            ui_chevron(r, vx - 28, cell.y + rh / 2, 14,
                       sel ? pal.accent : pal.faint, -1);
            ui_text(r, vx, cell.y + (rh - 22) / 2 + 2, UI_T_CAPTION, k_value[i],
                    sel ? pal.accent : pal.ink, 0);
            ui_chevron(r, vx + 156, cell.y + rh / 2, 14,
                       sel ? pal.accent : pal.faint, 1);
        }
    }
#undef ROWS
    foot(r, ft);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "layer.bmp";
    int w = argc > 2 ? atoi(argv[2]) : 1920;
    int h = argc > 3 ? atoi(argv[3]) : 1080;
    SDL_Window *win = NULL;
    SDL_Renderer *r = NULL;
    SDL_Surface *shot = NULL;
    UiPal pal;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (SDL_CreateWindowAndRenderer(w, h, 0, &win, &r) != 0) {
        fprintf(stderr, "window: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_SetWindowTitle(win, "layer");

    pal = palette();
    ui_begin(r, w, h, &pal, &ui_font);

    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    if (argc > 4 && strcmp(argv[4], "music") == 0)
        music(r);
    else if (argc > 4 && strcmp(argv[4], "videos") == 0)
        videos(r);
    else if (argc > 4 && strcmp(argv[4], "pictures") == 0)
        pictures(r);
    else if (argc > 4 && strcmp(argv[4], "settings") == 0)
        settings(r);
    else
        home(r);

    shot = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!shot || SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888,
                                      shot->pixels, shot->pitch) != 0) {
        fprintf(stderr, "read: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    if (SDL_SaveBMP(shot, out) != 0) {
        fprintf(stderr, "save: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_FreeSurface(shot);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("wrote %s (%dx%d)\n", out, w, h);
    return 0;
}
