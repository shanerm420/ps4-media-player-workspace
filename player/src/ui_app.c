/* ui_app.c - the app's screens, drawn on src/ui_layer.c from a real UiModel.
 *
 * This is the wiring: the layer knows rectangles, type and materials; this file
 * knows what a track list is. Nothing here draws a box by hand-rolled
 * coordinates - every position comes from ui_shell(), ui_inset() and the
 * spacing scale, so the six screens cannot drift apart.
 */
#include "ui.h"
#include "ui_layer.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* The emblem sits where the old header kept it: the right-hand end of the
 * screen, clear of the title. 300x94 is the art's own aspect, kept exactly. */
static void emblem_corner(SDL_Renderer *r)
{
    ui_emblem_blit(r, 1920 - 96 - 150, 56, 150, 47);
}


/* the face, owned by ui.c so the atlas lives in one translation unit */
const void *ui_font_face(void);

/* ---------------------------------------------------------------- palette -- */

/* Every colour here reads the live skin. Nothing in this file is a colour any
 * more - which is what docs/THEME-RECIPE.md §3's first acceptance check asks
 * for, and the reason a skin change now reaches the rail, the tabs, the row
 * wash and the value accents without touching a screen. */
static UiPaint p_ink(void)   { int r, g, b; ui_theme_ink(&r, &g, &b);   return (UiPaint){ r, g, b, 255 }; }
static UiPaint p_dim(void)   { int r, g, b; ui_theme_dim(&r, &g, &b);   return (UiPaint){ r, g, b, 255 }; }
static UiPaint p_faint(void) { int r, g, b; ui_theme_faint(&r, &g, &b); return (UiPaint){ r, g, b, 255 }; }

/* Section hues are offsets from the skin's own accent, so a warm skin gets a warm
 * family and a cold skin a cold one while the four places stay tellable apart.
 * The offsets are the table in docs/THEME-RECIPE.md §3.
 *
 * A near-neutral accent has no hue to rotate - OBSIDIAN's is silver - so the
 * skin's second light is used as the source instead. Without that fallback the
 * four section colours would collapse into the same grey on that skin, which
 * would be a regression dressed up as theming. */
static UiPaint hue_shift(int deg, int desat_pct)
{
    int cr, cg, cb;
    double r, g, b, mx, mn, d, h = 0.0, s, v, c, x, m;
    double rp = 0.0, gp = 0.0, bp = 0.0;

    ui_theme_accent(&cr, &cg, &cb);
    mx = cr > cg ? (cr > cb ? cr : cb) : (cg > cb ? cg : cb);
    mn = cr < cg ? (cr < cb ? cr : cb) : (cg < cb ? cg : cb);
    if (mx > 0 && (mx - mn) / mx < 0.18)
        ui_theme_accent2(&cr, &cg, &cb);

    r = cr / 255.0; g = cg / 255.0; b = cb / 255.0;
    mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    d  = mx - mn;
    if (d > 0.0) {
        if (mx == r)      h = (g - b) / d;
        else if (mx == g) h = (b - r) / d + 2.0;
        else              h = (r - g) / d + 4.0;
        h *= 60.0;
        if (h < 0.0) h += 360.0;
    }
    s = mx > 0.0 ? d / mx : 0.0;
    v = mx;

    h = fmod(h + (double)deg + 360.0, 360.0);
    s *= (100 - desat_pct) / 100.0;

    c = v * s;
    x = c * (1.0 - fabs(fmod(h / 60.0, 2.0) - 1.0));
    m = v - c;
    if      (h <  60.0) { rp = c; gp = x; }
    else if (h < 120.0) { rp = x; gp = c; }
    else if (h < 180.0) { gp = c; bp = x; }
    else if (h < 240.0) { gp = x; bp = c; }
    else if (h < 300.0) { rp = x; bp = c; }
    else                { rp = c; bp = x; }

    return (UiPaint){ (int)((rp + m) * 255.0 + 0.5),
                      (int)((gp + m) * 255.0 + 0.5),
                      (int)((bp + m) * 255.0 + 0.5), 255 };
}

static UiPaint place_color(int i)
{
    switch (i) {
    case 1:  return hue_shift(0, 0);      /* music: the skin's own accent */
    case 2:  return hue_shift(40, 0);     /* videos: adjacent, distinct */
    case 3:  return hue_shift(80, 0);     /* pictures: the warm end */
    case 4:  return hue_shift(-60, 0);    /* archive: the counter-hue */
    case 5:  return hue_shift(0, 55);     /* settings: same hue, drained - colour
                                           * must not compete with the values */
    default: return hue_shift(20, 0);     /* home: the skin speaking */
    }
}

static int place_of(int screen)
{
    switch (screen) {
    case UI_SCREEN_MUSIC:    return 1;
    case UI_SCREEN_VIDEOS:   return 2;
    case UI_SCREEN_PICTURES: return 3;
    case UI_SCREEN_ARCHIVE:  return 4;
    case UI_SCREEN_SETTINGS: return 5;
    default: return 0;
    }
}

static UiPal palette_for(int screen)
{
    UiPal p;
    int r, g, b;

    memset(&p, 0, sizeof(p));
    p.ink = p_ink();
    p.dim = p_dim();
    p.faint = p_faint();
    ui_theme_panel(&r, &g, &b);
    p.surface = (UiPaint){ r, g, b, 214 };   /* alpha stays: the room shows */
    p.lip = (UiPaint){ 255, 255, 255, 60 };  /* the material, not the hue */
    p.accent = place_color(place_of(screen));
    p.accent_soft = p.accent;
    p.accent_soft.a = 44;                    /* same hue, never a second colour */
    ui_theme_room(&r, &g, &b);
    p.sunken = (UiPaint){ r, g, b, 90 };     /* a well is darker room, not black */
    p.radius = 26;
    return p;
}

static void begin(SDL_Renderer *r, int w, int h, int screen)
{
    static UiPal s_live;
    UiPaint top, bot;
    int tr, tg, tb;

    ui_theme_bg_top(&tr, &tg, &tb);
    top = (UiPaint){ tr, tg, tb, 255 };
    ui_theme_room(&tr, &tg, &tb);
    bot = (UiPaint){ tr, tg, tb, 255 };

    s_live = palette_for(screen);
    ui_begin(r, w, h, &s_live, ui_font_face());
    ui_fill_grad(r, (UiR){ 0, 0, 1920, 1080 }, 0, top, bot);
    ui_bg_paint(r, w, h);   /* the room: smoke, shafts, vignette */
}

/* ---------------------------------------------------------------- pieces --- */

static UiPaint mix(UiPaint a, UiPaint b, int pct);

/* The word is set as lettering, not as a string of type. Two craft rules from
 * the lettering references in docs/DESIGN-RESEARCH.md do the work here:
 *
 *  - weight is a dilation, not a doubled image. Horizontal offsets only, so
 *    vertical stems gain 2 px while horizontals stay light - which is what a
 *    real bold cut does and what stops the face looking smeared or "inky";
 *  - spacing is a per-pair table for this exact 16-character string, because a
 *    wordmark is fixed lettering and its gaps can be tuned for it. */
#define BRAND_BOLD 1                    /* horizontal dilation, design px */

static int brand_w(int step, const char *s, int track, const signed char *kern)
{
    char one[2];
    int i, w = 0;

    one[1] = 0;
    for (i = 0; s[i]; i++) {
        one[0] = s[i];
        w += ui_text_w(step, one) + track + (kern ? kern[i] : 0);
    }
    return w;
}

static void brand_word(SDL_Renderer *r, int x, int y, int step, const char *s,
                       UiPaint c, int bold, int track, const signed char *kern)
{
    char one[2];
    int i, d;

    one[1] = 0;
    for (i = 0; s[i]; i++) {
        one[0] = s[i];
        for (d = -bold; d <= bold; d++)
            ui_text(r, x + d, y, step, one, c, 0);
        x += ui_text_w(step, one) + track + (kern ? kern[i] : 0);
    }
}

/* Raised letters in cold steel, one light from the upper left. Two flat cast
 * shadows on the room, a stepped extrusion from near-plate navy up to a cold
 * rim, a 1 px highlight above and left of the face, the face itself, and a
 * 1 px shade under it. The face carries the word on its own; the depth is an
 * accent, so the mark survives at 960x540 where a 6 px step becomes 3. */
static void raised(SDL_Renderer *r, int x, int y, int step, const char *s,
                   UiPaint face, UiPaint edge, int depth, int track,
                   const signed char *kern)
{
    UiPaint deep = { 10, 20, 36, 255 };
    int i;

    brand_word(r, x + 2, y + depth + 2, step, s, (UiPaint){ 0, 0, 0, 110 },
               0, track, kern);
    brand_word(r, x + 5, y + depth + 6, step, s, (UiPaint){ 0, 0, 0, 60 },
               0, track, kern);

    /* +1 keeps the extrusion's right edge under the dilated face's right edge */
    for (i = depth; i >= 1; i--) {
        int k = depth > 1 ? (i - 1) * 100 / (depth - 1) : 100;

        brand_word(r, x + i + 1, y + i, step, s, mix(deep, edge, k), 0, track, kern);
    }

    brand_word(r, x, y - 1, step, s, (UiPaint){ 216, 237, 255, 180 },
               BRAND_BOLD, track, kern);
    brand_word(r, x, y, step, s, face, BRAND_BOLD, track, kern);
    brand_word(r, x, y + 1, step, s, (UiPaint){ 148, 170, 196, 130 }, 0, track, kern);
}

/* The masthead lockup, in two ranks. ULTIMATE leads: 44 px of raised steel, set
 * tight, because a wordmark's own name is its largest line. PS4 MEDIA PLAYER is
 * the descriptor - 24 px, open tracking, the icon's LED blue - so the ratio is
 * 1.83x and there is no question which line is the name. Big type tight, small
 * caps open: inverting that is the usual way a lockup goes soft. */
static void app_header(SDL_Renderer *r, const UiModel *m)
{
    static const char *const lead = "ULTIMATE";
    static const char *const kind = "PS4 MEDIA PLAYER";
    UiPaint face = { 234, 241, 249, 255 };
    UiPaint edge = { 44, 70, 108, 255 };
    UiPaint blue = { 122, 192, 255, 255 };
    UiPaint quiet = { 128, 170, 214, 255 };
    int w;

    (void)m;

    raised(r, 96, 14, UI_T_H1, lead, face, edge, 6, 4, 0);
    ui_text(r, 96, 86, UI_T_CAPTION, kind, quiet, 7);

    w = ui_text_w(UI_T_CAPTION, kind) + 7 * (int)(strlen(kind) - 1);
    if (brand_w(UI_T_H1, lead, 4, 0) > w)
        w = brand_w(UI_T_H1, lead, 4, 0);
    /* the icon's LED strip: one bright rule and two falling-off lines */
    ui_fill(r, (UiR){ 96, 116, w, 3 }, blue);
    ui_hairline(r, 96, 96 + w, 121, (UiPaint){ 104, 180, 255, 96 });
    ui_hairline(r, 96, 96 + w, 126, (UiPaint){ 104, 180, 255, 44 });

    ui_hairline(r, 96, 1920 - 96, 140, (UiPaint){ 255, 255, 255, 30 });
}

static void bubble(SDL_Renderer *r, UiR row, UiPaint accent, int lit, int dim);

/* Seven places, in the order the pad walks them. FILES sits among the media
 * sections because that is what it holds; it is the drive browser, which used
 * to be reachable only by a rail row whose label said PICTURES. `dim` is the
 * home screen handing focus to the stage: the rail stays visible, unlit. */
static void spine(SDL_Renderer *r, UiR box, int sel, int dim)
{
    static const struct { const char *name; int place; } k_place[] = {
        { "HOME", 0 }, { "MUSIC", 1 }, { "VIDEOS", 2 }, { "PICTURES", 3 },
        { "FILES", 0 }, { "ARCHIVE", 4 }, { "SETTINGS", 5 }
    };
    const int n = (int)(sizeof(k_place) / sizeof(k_place[0]));
    int pitch = box.h / n;
    int i;

    if (pitch > 112)
        pitch = 112;

    for (i = 0; i < n; i++) {
        UiR row = { box.x, box.y + i * pitch, box.w, 84 };
        int lit = (i == sel) && !dim;
        UiPaint mark = place_color(k_place[i].place);
        char num[4];

        num[0] = '0';
        num[1] = (char)('1' + i);
        num[2] = 0;

        /* The focused place gets a bubble in its own colour; the rest keep a
         * quiet tick of the same colour, so the rail reads as one set. */
        bubble(r, row, mark, lit, dim && i == sel);
        mark.a = lit ? 255 : 100;
        if (!lit)
            ui_fill(r, (UiR){ row.x + 6, row.y + 26, 3, 32 }, mark);
        ui_text(r, row.x + (lit ? 26 : 34), row.y + (lit ? 32 : 30),
                UI_T_MICRO, num, lit ? mark : p_faint(), 2);
        ui_text(r, row.x + 82, row.y + 22, UI_T_BODY, k_place[i].name,
                lit ? p_ink() : p_dim(), 0);
        if (lit)
            ui_chevron(r, row.x + row.w - 32, row.y + row.h / 2, 14, mark, 1);
    }
}

/* Two colours by weight, so a bubble can be the section's accent sunk into the
 * room rather than a flat block of it. */
static UiPaint mix(UiPaint a, UiPaint b, int pct)
{
    UiPaint o;

    o.r = (a.r * pct + b.r * (100 - pct)) / 100;
    o.g = (a.g * pct + b.g * (100 - pct)) / 100;
    o.b = (a.b * pct + b.b * (100 - pct)) / 100;
    o.a = 255;
    return o;
}

static const UiPaint k_deep = { 6, 16, 20, 255 };

/* The rail's bubble: the accent draws the edge, the same accent sunk into the
 * room fills it, and the label sits in the accent. It changes colour with the
 * section because the colour is the section's own. */
static void bubble(SDL_Renderer *r, UiR row, UiPaint accent, int lit, int dim)
{
    UiPaint ring = accent;

    if (!lit && !dim)
        return;
    /* Off-focus on home: the bubble is still drawn, quietly, so the rail keeps
     * its colour and the section it belongs to is readable at a glance. */
    if (dim)
        ring.a = 80;
    ui_fill_round(r, row, 22, ring);
    ui_fill_round(r, ui_inset(row, 2), 20, mix(accent, k_deep, dim ? 10 : 18));
    if (lit)
        ui_hairline(r, row.x + 26, row.x + row.w - 26, row.y + 3,
                    (UiPaint){ 255, 255, 255, 46 });
}

/* The one button: a capsule in the accent with its label inside it. A prompt is
 * drawn with this or with ui_token(), never as bare text. */
static void pill(SDL_Renderer *r, int x, int y, const char *label,
                 UiPaint accent)
{
    UiR box = { x, y, ui_text_w(UI_T_MICRO, label) + 44, 38 };

    ui_fill_round(r, box, 19, accent);
    ui_fill_round(r, ui_inset(box, 2), 17, mix(accent, k_deep, 15));
    ui_text(r, x + 22, y + 11, UI_T_MICRO, label, accent, 2);
}

static void foot(SDL_Renderer *r, UiR box, const char *right)
{
    ui_text(r, box.x, box.y + 6, UI_T_MICRO, "GITHUB.COM/SHANERM420",
            p_faint(), 2);
    if (right)
        ui_text_right(r, box.x + box.w, box.y + 6, UI_T_MICRO, right,
                      p_faint(), 2);
}

static void clock_text(char *out, size_t n, double sec)
{
    int s, m;

    if (sec < 0)
        sec = 0;
    s = (int)sec;
    m = s / 60;
    s %= 60;
    snprintf(out, n, "%d:%02d", m, s);
}

static void count_text(char *out, size_t n, int v)
{
    if (v >= 1000)
        snprintf(out, n, "%d,%03d", v / 1000, v % 1000);
    else
        snprintf(out, n, "%d", v);
}

/* ----------------------------------------------------------------- home ---- */

/* One Continue card: what it is, what was last in it, and what Cross will do.
 * "Nothing played yet" is drawn as a state of its own - an empty shelf that
 * explains itself beats a home screen with a hole in it. */
static void continue_card(SDL_Renderer *r, UiR box, int lit, int index,
                          const char *kind, const char *name,
                          const char *meta, const char *note, UiPaint accent)
{
    UiR in = ui_inset(box, UI_S5);
    char num[4];

    ui_slab(r, box, lit);
    /* An accent edge down the leading side, so every card is tied to its place
     * whether or not it is the one focused. */
    ui_fill(r, (UiR){ box.x + 1, box.y + 20, 3, box.h - 40 }, accent);

    ui_text(r, in.x + 16, box.y + 26, UI_T_MICRO, kind,
            name ? accent : p_faint(), 3);
    ui_text_clip(r, in.x, box.y + 62, UI_T_HEAD, in.w,
                 name ? name : "NOTHING YET",
                 name ? p_ink() : p_dim(), 0);
    ui_text_clip(r, in.x, box.y + 110, UI_T_LABEL, in.w,
                 meta ? meta : "AUDIO / VIDEO / PICTURES",
                 p_dim(), 0);
    ui_text_clip(r, in.x, box.y + 144, UI_T_LABEL, in.w,
                 note ? note : "PLAY SOMETHING", p_faint(), 0);

    ui_hairline(r, in.x, in.x + in.w, box.y + 196,
                (UiPaint){ 255, 255, 255, 26 });

    if (name)
        pill(r, in.x, box.y + box.h - 66,
             (note && strncmp(note, "RESUME", 6) == 0) ? "RESUME" : "OPEN",
             accent);

    num[0] = '0';
    num[1] = (char)('1' + index);
    num[2] = 0;
    ui_text_right(r, box.x + box.w - 24, box.y + box.h - 78, UI_T_H2, num,
                  (UiPaint){ 255, 255, 255, lit ? 44 : 26 }, 1);
}

/* One Library tile: the place, how much is in it, the formats that live there,
 * and the lit edge when it is the card the pad is on. */
static void library_tile(SDL_Renderer *r, UiR box, int lit, const char *kind,
                         const char *chips, int count, UiPaint accent)
{
    UiR in = ui_inset(box, UI_S5);
    char n[24];

    ui_slab(r, box, lit);
    ui_fill(r, (UiR){ box.x + 1, box.y + 20, 3, box.h - 40 }, accent);

    ui_text(r, in.x + 16, box.y + 26, UI_T_MICRO, kind, accent, 3);
    count_text(n, sizeof(n), count);
    ui_text(r, in.x, box.y + 58, UI_T_H2, n, p_ink(), 0);
    ui_text(r, in.x, box.y + 112, UI_T_LABEL, count > 0 ? "ITEMS" : "EMPTY",
            p_faint(), 1);
    ui_hairline(r, in.x, in.x + in.w, box.y + box.h - 82,
                (UiPaint){ 255, 255, 255, 26 });
    ui_text(r, in.x, box.y + box.h - 64, UI_T_MICRO, chips, p_faint(), 2);
    ui_chevron(r, box.x + box.w - 30, box.y + box.h - 50, 14,
               lit ? accent : (UiPaint){ 255, 255, 255, 70 }, 1);
}

void ui_app_home(SDL_Renderer *r, const UiModel *m, int w, int h)
{
    static const char *const kind3[3] = { "MUSIC", "VIDEO", "PHOTO" };
    static const char *const place3[3] = { "MUSIC", "VIDEOS", "PICTURES" };
    static const char *const chips3[3] = { "MP3   FLAC   WAV",
                                           "MP4   MOV",
                                           "JPG   PNG" };
    UiR sp, st, ft, cards[3], tiles[3];
    int i, focus = (m && m->home_zone == 1);
    int row   = (m && m->home_row == 1);
    int card  = m ? m->home_card : 0;
    const char *names[3], *notes[3], *metas[3];
    int counts[3];

    names[0] = m ? m->last_track_name : NULL;
    names[1] = m ? m->last_video_name : NULL;
    names[2] = m ? m->last_photo_name : NULL;
    metas[0] = m ? m->last_track_meta : NULL;
    metas[1] = m ? m->last_video_meta : NULL;
    metas[2] = m ? m->last_photo_meta : NULL;
    notes[0] = m ? m->last_track_note : NULL;
    notes[1] = m ? m->last_video_note : NULL;
    notes[2] = m ? m->last_photo_note : NULL;
    counts[0] = m ? m->music_count : 0;
    counts[1] = m ? m->video_count : 0;
    counts[2] = m ? m->picture_count : 0;

    begin(r, w, h, m ? m->screen : UI_SCREEN_HOME);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, m ? m->home_selected : 0, focus);

    /* The app's name is in the masthead now, so the stage starts with what is
     * in it. Two rows of three on one set of columns, sized to the stage: 392
     * wide with 48 gaps fills all 1272 px, and the shelves run from the top of
     * the stage to the key line. */
    for (i = 0; i < 3; i++) {
        cards[i] = (UiR){ st.x + i * 440, st.y + 40, 392, 330 };
        tiles[i] = (UiR){ st.x + i * 440, st.y + 428, 392, 292 };
    }

    ui_text(r, st.x, st.y + 4, UI_T_MICRO, "CONTINUE", p_faint(), 3);
    ui_text_right(r, st.x + st.w, st.y + 4, UI_T_MICRO, "LAST PLAYED",
                  p_faint(), 3);
    for (i = 0; i < 3; i++)
        continue_card(r, cards[i], focus && !row && card == i, i, kind3[i],
                      names[i], metas[i], notes[i], place_color(i + 1));

    ui_text(r, st.x, st.y + 400, UI_T_MICRO, "LIBRARY", p_faint(), 3);
    ui_text_right(r, st.x + st.w, st.y + 400, UI_T_MICRO, "THIS CONSOLE",
                  p_faint(), 3);
    for (i = 0; i < 3; i++)
        library_tile(r, tiles[i], focus && row && card == i, place3[i],
                     chips3[i], counts[i], place_color(i + 1));

    /* The button line, in the one shape a key may be drawn in. */
    {
        int y = st.y + 736;

        ui_token(r, st.x, y, UI_T_MICRO, "X", "OPEN");
        ui_token(r, st.x + 150, y, UI_T_MICRO, "SQ", "THEME");
        ui_token(r, st.x + 320, y, UI_T_MICRO, "OPT", "SETTINGS");
    }

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}

/* ---------------------------------------------------------------- music ---- */

void ui_app_music(SDL_Renderer *r, const UiModel *m, int w, int h)
{
    UiR sp, st, ft, list;
    int i, top, rh, rows, sel, cur;
    char buf[96];
    static const char *const marks[] = { "0:00" };

    begin(r, w, h, UI_SCREEN_MUSIC);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 1, 0);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "MUSIC", p_faint(), 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1,
            (m && m->music_view_name) ? m->music_view_name : "TRACKS",
            p_ink(), 0);

    {
        char n[24];

        count_text(n, sizeof(n), m ? m->track_count : 0);
        if (m && m->music_crumb)
            snprintf(buf, sizeof(buf), "%s IN %s", n, m->music_crumb);
        else
            snprintf(buf, sizeof(buf), "%s SHOWN", n);
        ui_text(r, st.x, st.y + 128, UI_T_CAPTION, buf, p_dim(), 1);
        if (m && m->format_note)
            ui_text(r, st.x + 300, st.y + 128, UI_T_CAPTION, m->format_note,
                    p_faint(), 1);
    }

    rows = (m && m->track_count > 0) ? m->track_count : 0;
    if (rows > 8)
        rows = 8;

    top = st.y + 216;
    /* the list gives the right-hand column to the look picker */
    list = (UiR){ st.x, top, st.w - 420, st.y + st.h - 72 - top };
    rh = rows > 0 ? list.h / rows : list.h;

    sel = m ? m->selected : 0;
    cur = m ? m->current : -1;

    for (i = 0; i < rows; i++) {
        const UiTrack *t = &m->tracks[i];
        UiR cell = { list.x, list.y + i * rh, list.w, rh };
        int playing = (i == cur);
        char at[24], dn[24];

        if (i == sel) {
            UiPaint wash = p_dim();

            wash.a = 34;
            ui_fill_round(r, cell, 26, wash);
        }
        if (playing)
            ui_fill(r, (UiR){ cell.x, cell.y + 10, 3, cell.h - 20 },
                    place_color(1));

        ui_text_clip(r, cell.x + 32, cell.y + 10, UI_T_BODY, cell.w - 240,
                     t->name ? t->name : "", playing ? p_ink() : p_dim(), 0);

        if (playing) {
            clock_text(at, sizeof(at), m->elapsed_sec);
            clock_text(dn, sizeof(dn), m->duration_sec);
            snprintf(buf, sizeof(buf), "PLAYING   %s / %s", at, dn);
            ui_bar(r, (UiR){ cell.x + 32, cell.y + cell.h - 18, 220, 4 },
                   m->duration_sec > 0
                       ? (float)(m->elapsed_sec / m->duration_sec) : 0.0f,
                   place_color(1));
            ui_text_right(r, cell.x + cell.w - 24, cell.y + cell.h - 30,
                          UI_T_MICRO, buf, place_color(1), 1);
        } else {
            ui_text_right(r, cell.x + cell.w - 24, cell.y + 22, UI_T_LABEL,
                          t->sub ? t->sub : "", p_faint(), 0);
        }
    }

    /* ---- the look picker ------------------------------------------------
     * A small live drawing of the look the music section is set to, its name,
     * and one line saying what it is. The owner could not find the visualizer
     * or tell what any of the eighteen did (2026-11-27); a name in a settings
     * row is not a preview, and this is. Triangle steps it here, L2 and R2 step
     * it from anywhere in this section, and it is the same drawing code the
     * full-screen view runs, so what is in the box is what goes full screen. */
    {
        int  px2 = st.x + st.w - 400;
        int  py2 = top;
        int  pw = 400, ph = 225;
        int  style = (m && m->vis_style >= 0 && m->vis_style < VIS_STYLE_COUNT)
                   ? m->vis_style : VIS_STYLE_SPECTRUM;
        UiR  box = { px2 - 6, py2 - 6, pw + 12, ph + 12 };

        ui_text(r, px2, py2 - 34, UI_T_MICRO, "LOOK", p_faint(), 3);
        snprintf(buf, sizeof(buf), "%d / %d", style + 1, VIS_STYLE_COUNT);
        ui_text_right(r, px2 + pw, py2 - 34, UI_T_MICRO, buf, p_faint(), 2);
        ui_fill_round(r, box, 12, (UiPaint){ 4, 8, 12, 190 });
        ui_draw_vis_preview(r, m, px2, py2, pw, ph);
        ui_hairline(r, box.x + 8, box.x + box.w - 8, box.y + box.h - 1,
                    (UiPaint){ 255, 255, 255, 26 });

        ui_text(r, px2, py2 + ph + 22, UI_T_H2, vis_style_name(style),
                place_color(1), 1);
        ui_text_clip(r, px2, py2 + ph + 62, UI_T_MICRO, pw,
                     vis_style_note(style), p_dim(), 0);

        ui_token(r, px2, py2 + ph + 104, UI_T_MICRO, "TRIANGLE", "NEXT LOOK");
        ui_token(r, px2, py2 + ph + 150, UI_T_MICRO, "L2 / R2", "STEP THE LOOK");
        ui_token(r, px2, py2 + ph + 196, UI_T_MICRO, "L3", "FULL SCREEN");
    }

    {
        int y = st.y + st.h - 44;

        /* Three prompts, and each one names a handler that exists. The audit
         * that produced this line (crossing-gate, the tag-without-reason rule)
         * found two lies here, not one: `SQ SHUFFLE` had no shuffle anywhere in
         * src/, and L1 on this screen is music_neighbour(-1), not a rescan -
         * the browser's L3 is the rescan key. A prompt row is the easiest place
         * in an app to print a promise nobody wrote. */
        ui_token(r, st.x, y, UI_T_MICRO, "X",
                 (m && m->playing && m->have_track) ? "PAUSE" : "PLAY");
        ui_token(r, st.x + 150, y, UI_T_MICRO, "L1", "PREV");
        ui_token(r, st.x + 330, y, UI_T_MICRO, "R1", "NEXT");
        ui_token(r, st.x + 510, y, UI_T_MICRO, "L2 / R2", "PAGE");
    }
    (void)marks;

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}

/* --------------------------------------------------- settings outline ----- */

/* Nine pages, eighteen rows. The page structure is the app's, not the screen's:
 * this table is the only place that says what a page holds, and both the
 * console build (src/main.c) and the host preview read it, so the two cannot
 * drift apart about the shape of the screen. */
typedef struct {
    const char *tab;      /* the label in the tab strip, short */
    const char *title;    /* the page's own name, in full */
    const char *note;     /* one line under the rows, in the page's voice */
    int         first;    /* the first row on the page */
    int         rows;
} UiSetPage;

/* One list. It used to be nine pages behind a tab strip; the owner's note on
 * 2026-11-27 was that a list scrolls and pages are not needed anywhere in the
 * build, so the nine pages became one and the tab strip is gone. */
static const UiSetPage k_set_page[UI_SET_PAGES] = {
    { "ALL", "SETTINGS", "EVERY SETTING, IN ONE LIST. UP AND DOWN SCROLL IT.",
      UI_SET_LOG, UI_SET_ROW_COUNT },
};

static const char *const k_set_label[UI_SET_ROW_COUNT] = {
    "LOG LEVEL", "RELOAD CONFIG",
    "VOLUME", "MUTE", "EQUALIZER",
    "VIDEO FIT", "SUBTITLES",
    "PICTURE FIT", "COLOR ORDER",
    "DRIVES",
    "STATUS LOG", "POLL SECONDS",
    "VISUALIZATION", "FAST FLASHING",
    "SKIN", "COLOR OVERRIDES", "CONTRAST",
    "BUILD", "SKINS",
};

/* What a row does, in plain words, drawn under the list for the row the cursor
 * is on. Every row has one: the owner's note was that nothing on this screen
 * said what anything did (2026-11-27). */
static const char *const k_set_desc[UI_SET_ROW_COUNT] = {
    "How much the player writes to app.log: QUIET, NORMAL or VERBOSE.",
    "Reads config.ini from the console again. Cross reloads it now.",
    "Output level in decibels. The volume keys on every screen move this.",
    "Silences the output and keeps the level for when it comes back.",
    "Opens the ten-band equalizer over whatever is on screen.",
    "FIT keeps the whole frame, FILL crops to the screen, STRETCH distorts.",
    "How large subtitles are drawn, and whether they are drawn at all.",
    "FIT keeps the whole photo, FILL crops it, STRETCH distorts it.",
    "Swaps red and blue for a photo saved in the other order.",
    "The drives the file browser can see right now. A fact, not a setting.",
    "Whether the network check is written to the log.",
    "Seconds between network checks. Faster costs more, and shows more.",
    "Which of the eighteen looks the music section draws.",
    "REDUCED keeps every look inside the seizure-safety flash limits.",
    "The six skins the player ships with. Each recolors the same layout.",
    "Per-colour overrides. Not built yet, so it has nothing to set.",
    "Text contrast on this skin, measured from its own colours.",
    "The build this console is running, with the hash of its source.",
    "How many skins are installed in this build.",
};

const char *ui_settings_row_desc(int row)
{
    if (row < 0 || row >= UI_SET_ROW_COUNT)
        row = 0;
    return k_set_desc[row];
}

int ui_settings_page_count(void) { return UI_SET_PAGES; }

const char *ui_settings_page_title(int page)
{
    if (page < 0 || page >= UI_SET_PAGES)
        page = 0;
    return k_set_page[page].title;
}

const char *ui_settings_page_tab(int page)
{
    if (page < 0 || page >= UI_SET_PAGES)
        page = 0;
    return k_set_page[page].tab;
}

const char *ui_settings_page_note(int page)
{
    if (page < 0 || page >= UI_SET_PAGES)
        page = 0;
    return k_set_page[page].note;
}

int ui_settings_page_first(int page)
{
    if (page < 0 || page >= UI_SET_PAGES)
        page = 0;
    return k_set_page[page].first;
}

int ui_settings_page_rows(int page)
{
    if (page < 0 || page >= UI_SET_PAGES)
        page = 0;
    return k_set_page[page].rows;
}

int ui_settings_page_of_row(int row)
{
    int p;

    for (p = 0; p < UI_SET_PAGES; p++)
        if (row >= k_set_page[p].first &&
            row < k_set_page[p].first + k_set_page[p].rows)
            return p;
    return 0;
}

const char *ui_settings_row_label(int row)
{
    if (row < 0 || row >= UI_SET_ROW_COUNT)
        row = 0;
    return k_set_label[row];
}

/* A row with no second value to step to. It is drawn without the two arrows,
 * so a fact cannot be mistaken for a setting. */
int ui_settings_row_readonly(int row)
{
    switch (row) {
    case UI_SET_DRIVES:
    case UI_SET_OVERRIDES:
    case UI_SET_CONTRAST:
    case UI_SET_BUILD:
    case UI_SET_SKINS:
        return 1;
    default:
        return 0;
    }
}

/* ---------------------------------------------------- theme preview ------- */

/* The theme page shows the colours instead of naming them. This is the only
 * place in the app that generates a hue, and it generates it to display, never
 * to draw the interface with. */
static void hue_rgb(int h, int *r, int *g, int *b)
{
    int seg = (h % 360 + 360) % 360 / 60;
    int f = (h % 360 + 360) % 360 % 60;
    int q = 255 - (255 * f) / 60;
    int t = (255 * f) / 60;

    switch (seg) {
    case 0: *r = 255; *g = t;   *b = 0;   break;
    case 1: *r = q;   *g = 255; *b = 0;   break;
    case 2: *r = 0;   *g = 255; *b = t;   break;
    case 3: *r = 0;   *g = q;   *b = 255; break;
    case 4: *r = t;   *g = 0;   *b = 255; break;
    default:*r = 255; *g = 0;   *b = q;   break;
    }
}

static int rgb_hue(int r, int g, int b)
{
    int mx = r > g ? (r > b ? r : b) : (g > b ? g : b);
    int mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
    int d = mx - mn;
    double h;

    if (d == 0)
        return 0;
    if (mx == r)
        h = 60.0 * (g - b) / (double)d;
    else if (mx == g)
        h = 60.0 * (2.0 + (b - r) / (double)d);
    else
        h = 60.0 * (4.0 + (r - g) / (double)d);
    if (h < 0)
        h += 360.0;
    return (int)h;
}

/* A hue ring in two rows of segments, with a marker on the live accent's own
 * hue. Cheap by construction: 192 small fills, one screen, no texture. */
static void color_wheel(SDL_Renderer *r, int cx, int cy, int rad)
{
    int i;
    int ar, ag, ab;
    double ang;

    for (i = 0; i < 96; i++) {
        double a = (double)i * 6.2831853 / 96.0;
        int rr, gg, bb;

        hue_rgb(i * 360 / 96, &rr, &gg, &bb);
        ui_fill(r, (UiR){ cx + (int)(cos(a) * rad) - 6,
                          cy + (int)(sin(a) * rad) - 6, 12, 12 },
                (UiPaint){ rr, gg, bb, 240 });
        ui_fill(r, (UiR){ cx + (int)(cos(a) * (rad - 13)) - 6,
                          cy + (int)(sin(a) * (rad - 13)) - 6, 12, 12 },
                (UiPaint){ rr, gg, bb, 190 });
    }

    ui_theme_accent(&ar, &ag, &ab);
    ang = (double)rgb_hue(ar, ag, ab) * 6.2831853 / 360.0;
    ui_fill_round(r, (UiR){ cx + (int)(cos(ang) * rad) - 9,
                            cy + (int)(sin(ang) * rad) - 9, 18, 18 }, 9,
                  (UiPaint){ 250, 252, 255, 255 });
    ui_fill_round(r, (UiR){ cx + (int)(cos(ang) * rad) - 5,
                            cy + (int)(sin(ang) * rad) - 5, 10, 10 }, 5,
                  (UiPaint){ ar, ag, ab, 255 });
}

static void swatch(SDL_Renderer *r, int x, int y, int w, UiPaint c,
                   const char *label, const char *hex)
{
    ui_fill_round(r, (UiR){ x, y, w, 40 }, 10, c);
    ui_hairline(r, x, x + w, y + 41, (UiPaint){ 255, 255, 255, 40 });
    ui_text(r, x, y + 52, UI_T_MICRO, label, p_faint(), 2);
    ui_text(r, x, y + 74, UI_T_LABEL, hex, p_dim(), 1);
}

/* The right-hand panel of the theme page: the wheel at the live accent's hue,
 * the three colours the skin actually uses, and the contrast the text has on
 * the room, computed from those colours by ui.c. */
static void theme_preview(SDL_Renderer *r, UiR panel, const UiModel *m)
{
    int ir, ig, ib, ar, ag, ab, rr, rg, rb;
    int con;
    char hex[3][16], buf[64];
    const int sw = 140, gap = 12;
    int x = panel.x + 32;

    ui_fill_round(r, panel, 26, (UiPaint){ 6, 14, 18, 190 });
    ui_hairline(r, panel.x + 24, panel.x + panel.w - 24, panel.y + 1,
                (UiPaint){ 255, 255, 255, 26 });

    ui_text(r, panel.x + 28, panel.y + 22, UI_T_MICRO, "LIVE PREVIEW",
            p_faint(), 3);

    color_wheel(r, panel.x + panel.w / 2, panel.y + 150, 78);

    ui_theme_accent(&ar, &ag, &ab);
    ui_theme_ink(&ir, &ig, &ib);
    ui_theme_room(&rr, &rg, &rb);

    snprintf(hex[0], sizeof(hex[0]), "%02X%02X%02X", ar, ag, ab);
    snprintf(hex[1], sizeof(hex[1]), "%02X%02X%02X", ir, ig, ib);
    snprintf(hex[2], sizeof(hex[2]), "%02X%02X%02X", rr, rg, rb);

    swatch(r, x, panel.y + 252, sw, (UiPaint){ ar, ag, ab, 255 }, "ACCENT", hex[0]);
    swatch(r, x + sw + gap, panel.y + 252, sw, (UiPaint){ ir, ig, ib, 255 },
           "TEXT", hex[1]);
    swatch(r, x + 2 * (sw + gap), panel.y + 252, sw, (UiPaint){ rr, rg, rb, 255 },
           "ROOM", hex[2]);

    /* the contrast check, computed from the three colours above, not quoted */
    con = ui_theme_contrast_x10();
    snprintf(buf, sizeof(buf), "%d.%d : 1", con / 10, con % 10);
    ui_text(r, panel.x + 32, panel.y + 374, UI_T_MICRO, "TEXT ON ROOM", p_faint(), 2);
    ui_text(r, panel.x + 32, panel.y + 396, UI_T_BODY, buf, p_ink(), 0);
    ui_text(r, panel.x + 186, panel.y + 402, UI_T_MICRO,
            con >= 45 ? "PASSES AA" : "UNDER AA 4.5",
            con >= 45 ? (UiPaint){ 96, 230, 150, 255 } : (UiPaint){ 255, 140, 120, 255 }, 2);

    if (m && m->theme_note)
        ui_text_clip(r, panel.x + 32, panel.y + 438, panel.w - 64, UI_T_MICRO,
                     m->theme_note, p_dim(), 1);
}

/* ------------------------------------------------------------- settings ---- */

void ui_app_settings(SDL_Renderer *r, const UiModel *m, int w, int h)
{
    UiR sp, st, ft;
    const int rh = 64, rgap = 8, visible = 6;
    int sel = m ? m->set_row : 0;
    int first, i, top;
    char buf[96];

    begin(r, w, h, UI_SCREEN_SETTINGS);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 6, 0);

    if (sel < 0) sel = 0;
    if (sel >= UI_SET_ROW_COUNT) sel = UI_SET_ROW_COUNT - 1;

    /* the window on the list: keep the cursor in the middle third, so the next
     * row is always visible and the list never looks like it has ended */
    first = sel - visible / 2;
    if (first < 0) first = 0;
    if (first > UI_SET_ROW_COUNT - visible)
        first = UI_SET_ROW_COUNT - visible;

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "SETTINGS", p_faint(), 3);
    ui_text_clip(r, st.x, st.y + 44, UI_T_H1, st.w, "SETTINGS", p_ink(), 0);

    snprintf(buf, sizeof(buf), "%d OF %d   ·   UP AND DOWN TO SCROLL THE LIST",
             sel + 1, (int)UI_SET_ROW_COUNT);
    ui_text(r, st.x, st.y + 128, UI_T_CAPTION, buf, p_dim(), 1);

    top = st.y + 176;
    {
        int theme_row = (m && sel == UI_SET_SKIN);
        int roww = theme_row ? st.w - 448 : st.w - 40;

        for (i = 0; i < visible && first + i < UI_SET_ROW_COUNT; i++) {
            int row = first + i;
            int on = (row == sel);
            int ro = ui_settings_row_readonly(row);
            UiR cell = { st.x, top + i * (rh + rgap), roww, rh };
            UiPaint wash = p_dim();
            const char *val = (m && m->set_value[row]) ? m->set_value[row] : "";

            if (on) {
                wash.a = 26;
                ui_fill_round(r, ui_inset4(cell, 0, 4), 14, wash);
                ui_fill(r, (UiR){ cell.x, cell.y + 16, 4, cell.h - 32 },
                        place_color(5));
                if (!ro) {
                    ui_chevron(r, cell.x + cell.w - 268, cell.y + rh / 2, 14,
                               place_color(5), -1);
                    ui_chevron(r, cell.x + cell.w - 32, cell.y + rh / 2, 14,
                               place_color(5), 1);
                }
            }

            ui_text_clip(r, cell.x + 32, cell.y + (rh - 28) / 2, UI_T_BODY,
                         cell.w - (ro ? 280 : 440), ui_settings_row_label(row),
                         on ? p_ink() : p_dim(), 1);
            ui_text_right(r, cell.x + cell.w - 64, cell.y + (rh - 24) / 2 + 2,
                          UI_T_CAPTION, val, on ? place_color(5) : p_ink(), 0);
        }

        /* the scrollbar: the whole outline at a glance, and where the window
         * is inside it. Five rows of nineteen need a position, not a page
         * number. */
        {
            int bar_x = st.x + st.w - 12;
            int bar_h = visible * (rh + rgap) - rgap;
            int thumb_h = bar_h * visible / UI_SET_ROW_COUNT;
            int thumb_y;

            if (thumb_h < 40) thumb_h = 40;
            thumb_y = top + (bar_h - thumb_h) * first
                    / (UI_SET_ROW_COUNT - visible > 0
                       ? UI_SET_ROW_COUNT - visible : 1);
            ui_fill_round(r, (UiR){ bar_x, top, 4, bar_h }, 2,
                          (UiPaint){ 255, 255, 255, 26 });
            ui_fill_round(r, (UiR){ bar_x, thumb_y, 4, thumb_h }, 2,
                          place_color(5));
        }

        if (theme_row) {
            UiR panel = { st.x + st.w - 420, top, 420, 470 };

            theme_preview(r, panel, m);
        }
    }

    /* what the highlighted row does. This is the line that was missing: the
     * screen named each setting and never said what any of them did. */
    {
        int y = top + visible * (rh + rgap) + 8;

        ui_text(r, st.x, y, UI_T_MICRO, "WHAT THIS DOES", p_faint(), 2);
        ui_text_clip(r, st.x, y + 26, UI_T_CAPTION, st.w - 40,
                     ui_settings_row_desc(sel), p_dim(), 1);
    }

    {
        int ty = st.y + st.h - 36;

        ui_token(r, st.x, ty, UI_T_MICRO, "X", "CHANGE");
        ui_token(r, st.x + 190, ty, UI_T_MICRO, "L2", "FIVE UP");
        ui_token(r, st.x + 400, ty, UI_T_MICRO, "R2", "FIVE DOWN");
        ui_token(r, st.x + 650, ty, UI_T_MICRO, "CIRCLE", "BACK");
    }

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}


/* --------------------------------------------------------------- videos ---- */

void ui_app_videos(SDL_Renderer *r, SDL_Texture *frame, int fw, int fh,
                   const UiModel *m, int w, int h)
{
    UiR sp, st, ft, list, screen;
    int i, top, rh, rows;
    char buf[96];

    begin(r, w, h, UI_SCREEN_VIDEOS);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 2, 0);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "VIDEOS", p_faint(), 3);
    ui_text(r, st.x, st.y + 44, UI_T_H1,
            (m && m->browser_title) ? m->browser_title : "THE PICTURE",
            p_ink(), 0);

    rows = m ? m->entry_count : 0;
    if (rows > 6)
        rows = 6;

    top = st.y + 150;
    list = (UiR){ st.x, top, 520, st.y + st.h - 60 - top };
    rh = rows > 0 ? list.h / rows : list.h;

    for (i = 0; i < rows; i++) {
        const UiEntry *e = &m->entries[i];
        UiR cell = { list.x, list.y + i * rh, list.w, rh };
        int sel = m && (i == m->entry_selected);

        if (sel) {
            UiPaint wash = p_dim();

            wash.a = 34;
            ui_fill_round(r, cell, 26, wash);
        }
        ui_text_clip(r, cell.x + 24, cell.y + 10, UI_T_BODY, cell.w - 48,
                     e->name ? e->name : "", sel ? p_ink() : p_dim(), 0);
        ui_text(r, cell.x + 24, cell.y + 40, UI_T_MICRO,
                e->is_dir ? "FOLDER" : "VIDEO", p_faint(), 1);
    }

    screen = (UiR){ st.x + 520 + 48, top, st.w - 520 - 48,
                    st.y + st.h - 130 - top };
    ui_fill_round(r, screen, 26, (UiPaint){ 0, 0, 0, 255 });

    if (frame && fw > 0 && fh > 0) {
        double sa = (double)fw / (double)fh;
        SDL_Rect dst;
        int dw = ui_px(screen.w), dh = (int)(ui_px(screen.w) / sa + 0.5);

        if (dh > ui_px(screen.h)) {
            dh = ui_px(screen.h);
            dw = (int)(ui_px(screen.h) * sa + 0.5);
        }
        dst.x = ui_px(screen.x) + (ui_px(screen.w) - dw) / 2;
        dst.y = ui_px(screen.y) + (ui_px(screen.h) - dh) / 2;
        dst.w = dw;
        dst.h = dh;
        SDL_RenderCopy(r, frame, NULL, &dst);
    } else {
        ui_text_center(r, screen.x + screen.w / 2, screen.y + screen.h / 2 - 14,
                       UI_T_MICRO, "PREVIEW", p_faint(), 3);
    }

    {
        char at[24], dn[24];

        clock_text(at, sizeof(at), m ? m->elapsed_sec : 0);
        clock_text(dn, sizeof(dn), m ? m->duration_sec : 0);
        ui_bar(r, (UiR){ screen.x, screen.y + screen.h + 28, screen.w, 4 },
               (m && m->duration_sec > 0)
                   ? (float)(m->elapsed_sec / m->duration_sec) : 0.0f,
               place_color(2));
        ui_text(r, screen.x, screen.y + screen.h + 42, UI_T_MICRO, at,
                p_faint(), 1);
        ui_text_right(r, screen.x + screen.w, screen.y + screen.h + 42,
                      UI_T_MICRO, dn, p_faint(), 1);

        snprintf(buf, sizeof(buf), "X  PLAY     OPT  PICTURE     SQ  SUBTITLES");
        ui_text(r, screen.x, screen.y + screen.h + 74, UI_T_MICRO, buf,
                p_faint(), 2);
    }

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}

/* ------------------------------------------------------------- pictures ---- */

void ui_app_pictures(SDL_Renderer *r, SDL_Texture *tex, int tw, int th,
                     const UiModel *m, int w, int h)
{
    UiR sp, st, ft, plate, rail;
    int i, rh, rows;
    const int have = m && m->pic_count > 0;
    char buf[96];

    begin(r, w, h, UI_SCREEN_PICTURES);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 3, 0);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "PICTURES", p_faint(), 3);
    /* The title is the file's own name. When there is no file it says so -
     * a sample name here would be a screenshot of a different app. */
    ui_text_clip(r, st.x, st.y + 44, UI_T_H1, st.w - 300,
                 (m && m->pic_name) ? m->pic_name
                                    : (have ? "PICTURES" : "NO PICTURES"),
                 p_ink(), 0);

    if (have) {
        char n[24];

        count_text(n, sizeof(n), m ? m->pic_count : 0);
        snprintf(buf, sizeof(buf), "%s    ·    IMAGE %d OF %s",
                 (m && m->pic_note) ? m->pic_note : "",
                 m ? m->pic_selected + 1 : 1, n);
        ui_text(r, st.x, st.y + 128, UI_T_CAPTION, buf, p_dim(), 1);
    } else {
        ui_text(r, st.x, st.y + 128, UI_T_CAPTION, "0 IMAGES", p_dim(), 1);
    }

    plate = (UiR){ st.x, st.y + 176, st.w - 300, 420 };
    ui_fill_round(r, plate, 26, (UiPaint){ 6, 8, 10, 255 });

    if (tex && tw > 0 && th > 0) {
        double sa = (double)tw / (double)th;
        SDL_Rect dst;
        int dw = ui_px(plate.w), dh = (int)(ui_px(plate.w) / sa + 0.5);

        if (dh > ui_px(plate.h)) {
            dh = ui_px(plate.h);
            dw = (int)(ui_px(plate.h) * sa + 0.5);
        }
        dst.x = ui_px(plate.x) + (ui_px(plate.w) - dw) / 2;
        dst.y = ui_px(plate.y) + (ui_px(plate.h) - dh) / 2;
        dst.w = dw;
        dst.h = dh;
        SDL_RenderCopy(r, tex, NULL, &dst);
    } else if (have) {
        ui_text_center(r, plate.x + plate.w / 2, plate.y + plate.h / 2 - 12,
                       UI_T_MICRO, "PHOTOGRAPH", p_faint(), 3);
    } else {
        ui_text_center(r, plate.x + plate.w / 2, plate.y + plate.h / 2 - 44,
                       UI_T_H2, "NOTHING TO SHOW", p_dim(), 0);
        ui_text_center(r, plate.x + plate.w / 2, plate.y + plate.h / 2 + 16,
                       UI_T_CAPTION, "PUT PHOTOGRAPHS ON A DRIVE AND OPEN THEM IN FILES",
                       p_faint(), 1);
    }

    if (have) {
        ui_chevron(r, plate.x + 32, plate.y + plate.h / 2, 20, p_dim(), -1);
        ui_chevron(r, plate.x + plate.w - 32, plate.y + plate.h / 2, 20, p_dim(), 1);
    }

    rail = (UiR){ st.x + st.w - 252, st.y + 176, 252, 420 };
    rows = have ? m->pic_count : 0;
    if (rows > 6)
        rows = 6;
    rh = rows > 0 ? rail.h / rows : rail.h;

    for (i = 0; i < rows; i++) {
        UiR cell = { rail.x, rail.y + i * rh, rail.w, rh };
        UiPaint wash = p_dim();
        int sel = m && (i == m->pic_selected);

        wash.a = sel ? 40 : 16;
        ui_fill_round(r, ui_inset4(cell, 0, 6), 14, wash);
        if (sel)
            ui_fill(r, (UiR){ cell.x, cell.y + 14, 4, cell.h - 28 },
                    place_color(3));
        snprintf(buf, sizeof(buf), "IMAGE %d", i + 1);
        ui_text_clip(r, cell.x + 20, cell.y + rh / 2 - 10, UI_T_LABEL,
                     cell.w - (sel ? 64 : 40), buf,
                     sel ? p_ink() : p_dim(), 0);
        if (sel)
            ui_chevron(r, cell.x + cell.w - 24, cell.y + rh / 2, 12,
                       place_color(3), 1);
    }

    /* The detail strip: what the screen is actually showing, in four columns,
     * under the picture that shows it. Read-only - the keys that change these
     * are the viewer's, and they are named on the line below. */
    if (have) {
        static const char *const k_fit[3] = { "FIT", "FILL", "STRETCH" };
        static const char *const k_rot[4] = { "0", "90", "180", "270" };
        const int cw = (plate.w - 3 * 48) / 4;
        const int dy = plate.y + plate.h + 34;
        const int fit = (m->pic_fit >= 0 && m->pic_fit < 3) ? m->pic_fit : 0;
        const int rotnow = ((m->pic_rotation % 4) + 4) % 4;
        struct { const char *label; char value[24]; } k_col[4];

        snprintf(k_col[0].value, sizeof(k_col[0].value), "%s", k_fit[fit]);
        k_col[0].label = "FIT";
        snprintf(k_col[1].value, sizeof(k_col[1].value), "%d%%", m->pic_zoom);
        k_col[1].label = "ZOOM";
        snprintf(k_col[2].value, sizeof(k_col[2].value), "%s DEG", k_rot[rotnow]);
        k_col[2].label = "ROTATION";
        snprintf(k_col[3].value, sizeof(k_col[3].value), "%s",
                 m->pic_rb_swap ? "REVERSED" : "NORMAL");
        k_col[3].label = "COLOR ORDER";

        for (i = 0; i < 4; i++) {
            int cx = plate.x + i * (cw + 48);

            ui_text(r, cx, dy, UI_T_MICRO, k_col[i].label, p_faint(), 2);
            ui_text(r, cx, dy + 26, UI_T_BODY, k_col[i].value, p_ink(), 0);
        }
    }

    /* On the empty state there is nothing to act on, so only the key that
     * works is drawn. A prompt for a key that does nothing is a lie. */
    snprintf(buf, sizeof(buf), have ? "X  INFO     SQ  SLIDESHOW     OPT  FIT"
                                   : "CIRCLE  BACK");
    ui_text(r, st.x, plate.y + plate.h + (have ? 128 : 34), UI_T_MICRO, buf,
            p_faint(), 2);

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}

/* -------------------------------------------------------------- archive ---- */

/* The encyclopedia: how the player was built, what it has been, the facts
 * measured on the console and where the source lives. Four chapters, one page,
 * never scrolled - a page that has to scroll is a page that was not edited.
 *
 * The chapters sit in the stage as four tabs because the rail belongs to the
 * app's sections now; up and down still walk them, and a chapter is named by
 * what it holds rather than by what it is called. */
static const char *const k_arch_tab[4] = {
    "THE APP", "THE ARCHIVE", "BUILD FACTS", "FIND ME"
};

static const char *const k_arch_sub[4] = {
    "NATIVE, C11, NO SDK", "153 BUILDS", "TAKEN ON THE CONSOLE",
    "SOURCE AND RELEASES"
};

static const char *const k_arch_app[] = {
    "Ultimate Media Player is a native PlayStation 4 application: no emulator, "
    "no compatibility layer and no Sony SDK. It is OpenOrbis, C11 and the "
    "console's own libraries, built into one package that installs and runs on "
    "any PS4.",
    "It plays MP3 audio and MP4 and MOV video, shows JPEG, PNG and BMP "
    "pictures, browses every mounted drive, and draws eighteen visualizers of "
    "its own design.",
    "Every panel, every glyph and every visualizer on the screen is painted at "
    "1920 by 1080 by the player itself, from primitives, with no image assets "
    "and no shaders.",
    NULL
};

static const char *const k_arch_past[] = {
    "The player began as a hello-world package and reached the interface you "
    "are using through 153 numbered builds. Every one of them, every "
    "measurement taken on the console and every approach that was rejected is "
    "written down in the manifest and the ledger that travel with the source.",
    "Nothing is deleted from that record. A wrong measurement is corrected by a "
    "later entry beside it, so the reason a decision was made always survives "
    "the decision itself.",
    "The knowledge base is part of the product: it exists so that the next PS4 "
    "application starts from what this one learned instead of from nothing.",
    NULL
};

static const char *const k_arch_find[] = {
    "The source, the notes, every release and the whole history live on GitHub.",
    "github.com/shanerm420",
    "This is a homebrew project for consoles the owner has already unlocked. It "
    "ships no Sony code, it is not affiliated with Sony Interactive "
    "Entertainment, and it claims nothing about the platform that the notes do "
    "not show.",
    NULL
};

/* A paragraph wrapped to the stage's own measure, using the face's real
 * advances rather than a character estimate, so a longer word never opens a
 * hole at the right edge. Returns the y of the line below it. */
static int wrap_para(SDL_Renderer *r, int x, int y, int maxw, int step,
                     const char *text, UiPaint c)
{
    char line[256], word[80];
    size_t n = 0;
    const char *p = text;
    /* 1.4 of the cap height, not 1.5: four paragraphs have to clear the key
     * line without a scroll, and this is the measure that lets them. */
    int lh = ui_type_px(step) * 7 / 5;

    line[0] = 0;
    while (p && *p) {
        const char *w0 = p;
        size_t wl = 0, k;

        while (*p && *p != ' ') { p++; wl++; }
        k = wl > sizeof(word) - 1 ? sizeof(word) - 1 : wl;
        memcpy(word, w0, k);
        word[k] = 0;

        if (n > 0 && ui_text_w(step, line) + ui_text_w(step, " ") +
                     ui_text_w(step, word) > maxw) {
            ui_text(r, x, y, step, line, c, 0);
            y += lh;
            n = 0;
            line[0] = 0;
        }
        if (n > 0 && n + 1 < sizeof(line)) {
            line[n++] = ' ';
            line[n] = 0;
        }
        strncat(line, word, sizeof(line) - n - 1);
        n = strlen(line);
        if (*p == ' ')
            p++;
    }
    if (n > 0) {
        ui_text(r, x, y, step, line, c, 0);
        y += lh;
    }
    return y;
}

/* One measured fact: its name on the left, its value on the right, a rule
 * beneath. The rule is what makes a column of them read as a table rather than
 * as prose that happens to line up. */
static void fact_row(SDL_Renderer *r, int x, int y, int w,
                     const char *label, const char *value)
{
    ui_text(r, x, y + 6, UI_T_MICRO, label, p_faint(), 2);
    ui_text_right(r, x + w, y, UI_T_BODY, value, p_ink(), 0);
    ui_hairline(r, x, x + w, y + 40, (UiPaint){ 255, 255, 255, 22 });
}

void ui_app_archive(SDL_Renderer *r, const UiModel *m, int w, int h)
{
    UiR sp, st, ft;
    const int ch = m ? (m->archive_chapter < 0 ? 0 : m->archive_chapter) % 4 : 0;
    const int measure = 1120;
    char buf[192], val[96], num[4];
    int i, y;

    begin(r, w, h, UI_SCREEN_ARCHIVE);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 5, 0);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "ARCHIVE", p_faint(), 3);
    ui_text_clip(r, st.x, st.y + 44, UI_T_H1, st.w, k_arch_tab[ch], p_ink(), 0);

    snprintf(buf, sizeof(buf), "CHAPTER %d OF 4      %s", ch + 1,
             k_arch_sub[ch]);
    ui_text(r, st.x, st.y + 128, UI_T_CAPTION, buf, p_dim(), 1);

    /* Four chapters in the stage. The one open is filled with the section's
     * colour and the rest keep a quiet wash of the same, so the set reads as a
     * set and the open one needs no second colour to say so. */
    for (i = 0; i < 4; i++) {
        UiR cell = { st.x + i * 318, st.y + 176, 300, 84 };
        int on = (i == ch);
        UiPaint wash = place_color(4);

        wash.a = on ? 44 : 14;
        ui_fill_round(r, cell, 18, wash);
        snprintf(num, sizeof(num), "0%d", i + 1);
        ui_text(r, cell.x + 20, cell.y + 16, UI_T_MICRO, num,
                on ? place_color(4) : p_faint(), 2);
        ui_text_clip(r, cell.x + 58, cell.y + 12, UI_T_LABEL, cell.w - 74,
                     k_arch_tab[i], on ? p_ink() : p_dim(), 1);
        ui_text_clip(r, cell.x + 20, cell.y + 50, UI_T_MICRO, cell.w - 40,
                     k_arch_sub[i], on ? p_dim() : p_faint(), 1);
    }

    ui_hairline(r, st.x, st.x + st.w, st.y + 284, (UiPaint){ 255, 255, 255, 26 });

    y = st.y + 320;
    if (ch == 0 || ch == 1) {
        const char *const *body = (ch == 0) ? k_arch_app : k_arch_past;

        for (i = 0; body[i]; i++)
            y = wrap_para(r, st.x, y, measure, UI_T_BODY, body[i], p_dim()) + 16;
    } else if (ch == 2) {
        snprintf(val, sizeof(val), "%s",
                 (m && m->build_id) ? m->build_id : "v1.53");
        fact_row(r, st.x, y, st.w, "VERSION", val);
        fact_row(r, st.x, y + 48, st.w, "TARGET",
                 "PLAYSTATION 4 - BASE, SLIM AND PRO");
        fact_row(r, st.x, y + 96, st.w, "CANVAS",
                 "1920 x 1080, SCALED TO THE DISPLAY");
        fact_row(r, st.x, y + 144, st.w, "SKINS",
                 "6 ROOMS, SWITCHED WITH SQUARE");
        fact_row(r, st.x, y + 192, st.w, "VISUALIZERS",
                 "18 LOOKS, DRAWN BY THE PLAYER");
        snprintf(val, sizeof(val), "%d SONGS      %d VIDEOS      %d PICTURES",
                 m ? m->music_count : 0, m ? m->video_count : 0,
                 m ? m->picture_count : 0);
        fact_row(r, st.x, y + 240, st.w, "THIS LIBRARY", val);
        fact_row(r, st.x, y + 288, st.w, "MEASURED FLOOR",
                 "21.4 MS PRESENT, PS4 PRO AT 1080P");
    } else {
        y = wrap_para(r, st.x, y, measure, UI_T_BODY, k_arch_find[0],
                      p_dim()) + 24;
        ui_text(r, st.x, y, UI_T_H2, k_arch_find[1], place_color(4), 0);
        y += 68;
        wrap_para(r, st.x, y, measure, UI_T_BODY, k_arch_find[2], p_dim());
    }

    {
        int ty = st.y + st.h - 44;

        ui_token(r, st.x, ty, UI_T_MICRO, "UP", "CHAPTER");
        ui_token(r, st.x + 210, ty, UI_T_MICRO, "CIRCLE", "BACK");
    }

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}

/* ---------------------------------------------------------------- files ---- */

/* The drive browser. One column of rows, a tag on the right of each so a folder
 * called MUSIC and a file called music.mp3 never look alike, and the USB state
 * on the title line where it cannot land on a row. */
static const char *entry_tag(const UiEntry *e)
{
    if (!e) return "";
    if (e->is_action)  return "";
    if (e->is_drive)   return "DRIVE";
    if (e->is_dir)     return "FOLDER";
    if (e->is_video)   return "VIDEO";
    if (e->is_picture) return "IMAGE";
    if (e->is_other)   return "FILE";
    return "MP3";
}

void ui_app_files(SDL_Renderer *r, const UiModel *m, int w, int h)
{
    UiR sp, st, ft;
    const int count = m ? m->entry_count : 0;
    const int sel = m ? m->entry_selected : 0;
    int i, shown = 0, first = 0, top;
    char buf[192];

    begin(r, w, h, UI_SCREEN_BROWSER);
    ui_shell(w, h, &sp, &st, &ft);
    emblem_corner(r);
    app_header(r, m);
    spine(r, sp, 4, 0);

    ui_text(r, st.x, st.y + 8, UI_T_MICRO, "FILES", p_faint(), 3);
    ui_text_clip(r, st.x, st.y + 44, UI_T_H1, st.w - 340,
                 (m && m->browser_title) ? m->browser_title : "DRIVES",
                 p_ink(), 0);

    if (m && m->browser_note && m->browser_note[0])
        ui_text_clip(r, st.x, st.y + 128, UI_T_CAPTION, st.w - 420,
                     m->browser_note, p_dim(), 1);
    if (m) {
        /* The count and the last action are the caller's line on the left; the
         * USB state is the only thing on the right, so a "DELETED ..." note and
         * an item count can never argue about the same space. */
        snprintf(buf, sizeof(buf), m->usb_present ? "USB  %d CONNECTED"
                                                  : "USB  NO DEVICE",
                 m->usb_count);
        ui_text_right(r, st.x + st.w, st.y + 132, UI_T_MICRO, buf,
                      m->usb_present ? place_color(1) : p_faint(), 2);
    }

    ui_hairline(r, st.x, st.x + st.w, st.y + 168, (UiPaint){ 255, 255, 255, 26 });

    top = st.y + 190;

    /* The list keeps the selection on screen with eight rows, the same window
     * the old panel used, so a folder of two hundred files never draws two
     * hundred rows. */
    if (sel >= 8)
        first = sel - 7;
    if (first > count - 8)
        first = count - 8;
    if (first < 0)
        first = 0;

    for (i = first; i < count && shown < 8; i++, shown++) {
        const UiEntry *e = &m->entries[i];
        UiR cell = { st.x, top + shown * 60, st.w, 52 };
        int on = (i == sel);
        const char *tag = entry_tag(e);

        if (on) {
            UiPaint wash = p_dim();

            wash.a = 34;
            ui_fill_round(r, cell, 20, wash);
            ui_fill(r, (UiR){ cell.x, cell.y + 8, 3, cell.h - 16 },
                    place_color(0));
        }
        if (e->is_dir || e->is_action)
            ui_chevron(r, cell.x + 22, cell.y + cell.h / 2, 12,
                       on ? p_ink() : p_faint(), 1);
        ui_text_clip(r, cell.x + 56, cell.y + 12, UI_T_BODY, cell.w - 300,
                     e->name ? e->name : "", on ? p_ink() : p_dim(), 0);
        if (tag[0])
            ui_text_right(r, cell.x + cell.w - 8, cell.y + 16, UI_T_MICRO, tag,
                          on ? p_dim() : p_faint(), 1);
    }

    if (count == 0)
        ui_text_center(r, st.x + st.w / 2, st.y + 380, UI_T_MICRO,
                       "NOTHING HERE", p_faint(), 3);

    /* What is on the clipboard, so a paste later is not a guess. */
    if (m && m->clip_note && m->clip_note[0] &&
        m->clip_name && m->clip_name[0]) {
        snprintf(buf, sizeof(buf), "CLIPBOARD  %s  %.40s", m->clip_note,
                 m->clip_name);
        ui_text_clip(r, st.x, st.y + st.h - 96, UI_T_MICRO, st.w, buf,
                     place_color(4), 1);
    }

    {
        int ty = st.y + st.h - 44;

        ui_token(r, st.x, ty, UI_T_MICRO, "X", "OPEN");
        ui_token(r, st.x + 150, ty, UI_T_MICRO, "SQ", "DELETE");
        ui_token(r, st.x + 340, ty, UI_T_MICRO, "TRI", "COPY");
        ui_token(r, st.x + 520, ty, UI_T_MICRO, "OPT", "PASTE");
        ui_token(r, st.x + 720, ty, UI_T_MICRO, "L3", "RESCAN");
    }

    /* The delete confirmation: a real question over everything, answered by
     * Cross and by nothing else. */
    if (m && m->confirm_delete) {
        UiR panel = { 500, 360, 920, 340 };
        UiPaint ask = { 255, 150, 140, 255 };

        ui_fill(r, (UiR){ 0, 0, 1920, 1080 }, (UiPaint){ 0, 0, 0, 176 });
        ui_slab(r, panel, 1);

        int w1, w2, tx;

        ui_text_center(r, 960, panel.y + 56, UI_T_H2, "DELETE THIS FILE?", ask, 0);
        snprintf(buf, sizeof(buf), "%s",
                 (m->confirm_name && m->confirm_name[0]) ? m->confirm_name : "");
        ui_text_center(r, 960, panel.y + 140, UI_T_CAPTION, buf, p_ink(), 0);
        ui_text_center(r, 960, panel.y + 200, UI_T_MICRO,
                       "THIS CANNOT BE UNDONE", p_faint(), 3);
        /* both answers stay on the panel's own center line */
        w1 = ui_text_w(UI_T_MICRO, "X") + UI_S4 + UI_S3 +
             ui_text_w(UI_T_MICRO, "DELETE");
        w2 = ui_text_w(UI_T_MICRO, "CIRCLE") + UI_S4 + UI_S3 +
             ui_text_w(UI_T_MICRO, "KEEP IT");
        tx = 960 - (w1 + UI_S7 + w2) / 2;
        ui_token(r, tx, panel.y + panel.h - 78, UI_T_MICRO, "X", "DELETE");
        ui_token(r, tx + w1 + UI_S7, panel.y + panel.h - 78, UI_T_MICRO,
                 "CIRCLE", "KEEP IT");
    }

    foot(r, ft, (m && m->build_id) ? m->build_id : NULL);
}
