/* app.c - the player: the library, the audio and the controls around PULSE.
 *
 * What is carried over, unchanged in behavior, is everything that has already
 * worked on this console:
 *
 *   the walk    a queue of folders and a slice of work per frame, /data and
 *               each drive root ten levels down, started after SDL is up
 *               because the filesystem answers late here. This is the design
 *               that read 2,921 tracks on this console (v119, 2026-11-25).
 *               Every question about a path is asked by opening it - stat()
 *               and lstat() are misdeclared in this SDK and answered "file"
 *               for every folder, which is why v160 found no music at all.
 *   the audio   minimp3 -> resampler -> gain -> soft limiter -> sceAudioOut on
 *               a thread of its own, and the samples about to be heard are the
 *               ones pushed to the analyser, so the picture is the music.
 *   the log     one file with every place and count, every open, and one frame
 *               summary a second.
 *
 * What is new is the picture: draw.c/look.c/screens.c, the rasterizer the
 * renders came from. A screen is drawn into one buffer at the output size and
 * handed to SDL as a single texture, so what the host renderer drew is the
 * frame the console shows.
 *
 * Keys (the scheme the player already had):
 *   X play / pause          O back one screen, never quits
 *   up/down volume in the look, move the list in the library
 *   left/right seek 10 s in the look, page the list in the library
 *   SQUARE previous track / rescan a source   TRIANGLE next track / open a screen
 *   L1 hide the overlay     R1 settings        L3 mute
 *   touchpad click saves the frame as a BMP
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include <dirent.h>
#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include <SDL2/SDL.h>

#include "appcfg.h"
#include "audio_core.h"
#include "mp3_source.h"
#include "resampler.h"
#include "spectrum.h"

#include "draw.h"
#include "look.h"
#include "model.h"
#include "decor.h"
#include "layers.h"
#include "housekeep.h"
#include "screens.h"
#include "theme.h"
#include "remote.h"
#include "picture.h"
#include "video_orbis.h"
#include "subtitles.h"
#ifndef APP_HOST
#include "compat.h"
#endif
#include "fnt_body.h"
#include "fnt_display.h"
#include "fnt_tiny.h"
#include "bg.h"          /* outside the console guard: the desk compiles it too */

/* The ten-band equaliser. It was linked into every build from the start and
 * never reached a sample (found 2026-12-02): the filter, the presets and the
 * config keys were all there, with no caller. */
#include "eq.h"

#ifndef APP_HOST
#include <orbis/libkernel.h>
#include "audio_out_orbis.h"

/* The quick menu. This tree had no view of the system UI at all until
 * 2026-11-30, which meant a console run said nothing about the PS button and "the
 * app stopped when I opened the menu" could not be checked against anything.
 * The struct comes from the vendor header's shape (the SDK declares the call as
 * a bare void, so the layout is ours); the same one src/main.c has used. */
extern int32_t sceSystemServiceGetStatus(void *status);
/* vlog.c's line logger (declared there for the console video module, never in
 * a header); this file had no logger of its own until now. */
void plog(const char *fmt, ...);

typedef struct {
    int32_t event_count;
    uint8_t system_ui_overlaid;
    uint8_t in_background;
    uint8_t rest[510];
} SysStatus;
#endif

#ifndef BUILD_DATE
#define BUILD_DATE __DATE__
#endif
#ifndef BUILD_TIME
#define BUILD_TIME __TIME__
#endif
#ifndef BUILD_VER
#define BUILD_VER "0.00"
#endif
#ifndef BUILD_SRC
#define BUILD_SRC "000000000000"
#endif
#define BUILD_ID "v" BUILD_VER "-" BUILD_SRC

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifdef APP_HOST
#define APP_DIR "app-out"
#else
#define APP_DIR "/data/PS4 Media Player"
#endif
#define APP_LOG    APP_DIR "/player.log"
#define APP_TRACKS APP_DIR "/tracks.txt"

#define OUT_RATE      48000
#define BLOCK_FRAMES  2048
#define MAX_ALL       8192          /* the shipped player's ceiling */
#define MAX_WALK      4096
#define DEPTH_DATA   10
#define DEPTH_ROOT   10
#define RETRY_PASSES  6
#define RETRY_MS      400.0
#define PAGE_ROWS     9             /* rows the library list draws */
#define MAX_VID       512           /* videos are a few dozen, not thousands */
#define MAX_PIC       2048

/* ---- logging ------------------------------------------------------------- */

static FILE           *s_log;
/* Where the log actually landed. APP_LOG is the first choice, not the promise:
 * a console that refuses that directory must still get a log somewhere. */
static const char     *s_log_path = APP_LOG;

/* [last]: what the home card offers to carry on with. The path and position
 * come from the config at boot, and go back to it when the track or the film
 * changes and every few seconds while something plays - never every frame,
 * because a config write per frame is a drive write per frame. */
static int    s_resume;
static double s_resume_pos;
static int    s_last_tried;      /* the boot restore runs once, after the scan */
static double s_last_write;      /* uptime of the last config write, seconds */
static double          s_t0;
static pthread_mutex_t s_log_mtx = PTHREAD_MUTEX_INITIALIZER;

/* The tail of the log is kept in memory as well as on disk: a push has to send
 * the lines that just happened, and reading the file back adds a seek dance for
 * no gain. 200 lines is more than one run of interest. */
#define LOG_RING 200
#define LOG_LINE 200
static char s_ring[LOG_RING][LOG_LINE];
static int  s_ring_i, s_ring_n;
static char s_fw[40] = "unknown";
static int  s_neo = -1;

static double now_ms(void)
{
    return (double)SDL_GetPerformanceCounter() * 1000.0
         / (double)SDL_GetPerformanceFrequency();
}

static void app_log(const char *fmt, ...)
{
    va_list ap;
    char    line[1024];
    double  up = s_t0 > 0.0 ? (now_ms() - s_t0) / 1000.0 : 0.0;
    int     n;

    va_start(ap, fmt);
    n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    pthread_mutex_lock(&s_log_mtx);
    if (s_log) {
        fprintf(s_log, "[%8.3f] %s\n", up, line);
        fflush(s_log);
    }
    /* The ring is what app_log_tail() hands the remote push, so a line that does
     * not fit is cut with a visible marker instead of vanishing mid-word. The
     * 1024-byte message buffer did not fit the 200-byte slot; before 2026-11-29
     * that was a silent truncation (found by -Wformat-truncation). */
    {
        int pre  = snprintf(s_ring[s_ring_i], sizeof(s_ring[0]), "[%8.3f] ", up);
        int room = (int)sizeof(s_ring[0]) - pre - 1;
        int len  = (int)strlen(line);

        if (pre > 0 && room > 4) {
            int keep = len < room ? len : room - 3;
            memcpy(s_ring[s_ring_i] + pre, line, (size_t)keep);
            if (keep < len) {
                memcpy(s_ring[s_ring_i] + pre + keep, "...", 3);
                keep += 3;
            }
            s_ring[s_ring_i][pre + keep] = '\0';
        }
    }
    s_ring_i = (s_ring_i + 1) % LOG_RING;
    if (s_ring_n < LOG_RING)
        s_ring_n++;
    pthread_mutex_unlock(&s_log_mtx);
    printf("[%8.3f] %s\n", up, line);
}

/* The console video module logs through its own shim; one way in for it. */
void app_log_line(const char *line)
{
    app_log("%s", line);
}

/* Oldest line first, so the tail reads in order. Stops at the buffer end
 * rather than cutting a line in half. */
void app_log_tail(char *dst, int cap)
{
    int i, n = 0;

    if (cap < 2) {
        if (cap == 1)
            dst[0] = '\0';
        return;
    }
    dst[0] = '\0';
    pthread_mutex_lock(&s_log_mtx);
    for (i = 0; i < s_ring_n; i++) {
        int idx = (s_ring_i - s_ring_n + i + LOG_RING) % LOG_RING;
        int len = (int)strlen(s_ring[idx]);

        if (n + len + 2 >= cap)
            break;
        memcpy(dst + n, s_ring[idx], (size_t)len);
        n += len;
        dst[n++] = '\n';
    }
    dst[n] = '\0';
    pthread_mutex_unlock(&s_log_mtx);
}

/* ---- the library --------------------------------------------------------- */

typedef struct {
    char path[512];
    int  is_dir;
    int  covered;
    int  files, dirs, tracks, others;
} Src;

static Src  s_srcs[32];
static int  s_src_n;

static char s_all_path[MAX_ALL][512];
static char s_all_name[MAX_ALL][128];
static int  s_all_n;
static int  s_nonascii, s_other_audio, s_roots_tried, s_scan_passes;

/* What a screen reads. The title, artist and album buffers are owned here so a
 * Track can point at them and never at a freed string. */
typedef struct {
    char title[96];
    char artist[64];
    char album[64];
    int  sec;
} Rec;

static Rec   s_rec[MAX_ALL];
static Track s_tr[MAX_ALL];
static int   s_tr_n;
static int   s_album_n, s_folder_n;

/* Videos and pictures found by the same walk. Their names and folders are
 * pointed at from the model, so both live here and stay put. */
static char      s_vid_path[MAX_VID][512];
static char      s_pic_path[MAX_PIC][512];
static int       s_vid_n, s_pic_n;
static MediaFile s_vlist[MAX_VID], s_plist[MAX_PIC];
static char      s_vfold[MAX_VID][96], s_pfold[MAX_PIC][96];

static int   s_cur = -1;
static int   s_ended;         /* the queue is over: nothing is playing */
static int   s_sel;
static int   s_top;
static int   s_scr = SCR_HOME;

/* what the other sections are showing */
static int   s_home_card;
static int   s_rail = -1;      /* the rail has the pad: 0..5, -1 content */
static int   s_rail_scr = -1;  /* the screen the rail was entered on */
static int   s_vid_sel, s_vid_top, s_pic_sel, s_pic_top;
static int   s_vid_i = -1, s_pic_i = -1;   /* open video / picture, -1 none */
static int   s_vid_paused, s_photo_bar = 1;
static int   s_help_page;

/* ---- what is playing next ------------------------------------------------ */

/* Shuffle and repeat are real playback order, not labels. s_ord is the library
 * rows in the order they will play, and every next and previous - the keys, the
 * auto-advance at the end of a track, the Up next screen - walks it. Repeat is
 * 0 off, 1 all, 2 one. */
static int s_shuffle, s_repeat;
static int s_ord[MAX_ALL], s_ord_n, s_ord_pos = -1;

/* A picture slideshow: fixed five seconds a picture, stopped by any manual
 * step and by leaving the viewer. */
static int    s_slide_on;
static double s_slide_t;

/* How a film is fitted to the screen, and when that was last changed. */
static int    s_aspect;
static double s_aspect_t = -1.0;
static int    s_sub_on;                   /* subtitles showing for this film */

/* ---- the colour wheel ---------------------------------------------------- */

/* Open over Settings, live: every d-pad step repaints the screen behind the
 * panel, so the wheel is a preview and not a form. Cross keeps the pick (it is
 * written to config.ini on exit), Circle puts back what was there before. */
static int s_colour;
static int s_col_hue, s_col_sat;
static int s_col_hue0, s_col_sat0, s_col_had;

/* ---- the Style screen ---------------------------------------------------- */

/* The Style page is a small list of real settings; the gallery is the only
 * sub-screen behind it. Nothing is nested deeper, because a person has to be
 * able to find the sticker they added last week. */
static int s_rgb_hue = -1;
static int s_style_row;
static int s_decor = -1;
static int s_decor_motion = 1;
static int s_rgb;
static int s_decor_sel, s_decor_pack;

/* The Settings screen is a list a person changes, not a wall of text: five
 * rows the pad picks, changes and (on Colour) opens a wheel for. */
static int s_sett_sel;
static int s_look;          /* which look in the set the app draws */

static int s_style_cat;
static int s_layer_sel;
static int s_preset_sel;
static int s_slot_sel;
static int s_button_sel;
static char s_msg[96];
static int  s_msg_age = 999;

static void editor_msg(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(s_msg, sizeof(s_msg), fmt, ap);
    va_end(ap);
    s_msg_age = 0;
    app_log("style: %s", s_msg);
}

/* Five groups, because five things can wear their own build: Home, Music (the
 * library, search, queue and now-playing all draw the same shell), Videos,
 * Pictures, and Settings (the editor and the manual live there too).
 * Host-only: the scripted run groups screens to save layers; the console reads
 * the same grouping from lay_screen_get() and never calls this, which is why it
 * is inside the guard - an unused static was the build's only warning. */
#ifdef APP_HOST
static int screen_group(int scr)
{
    switch (scr) {
    case SCR_HOME:     return 0;
    case SCR_LIBRARY: case SCR_SEARCH: case SCR_QUEUE: case SCR_NOW:
        return 1;
    case SCR_VIDEOS: case SCR_VIDEO:   return 2;
    case SCR_PICTURES: case SCR_PICTURE: return 3;
    default:           return 4;
    }
}
#endif

static int editor_rows(void)
{
    switch (s_style_cat) {
    case 0: return 4;
    case 1: return LY_MAX + 3;
    case 2: return 4;
    case 3: return LY_SLOTS;
    case 4: return 1 + ACT_COUNT + 2;
    default: return 1;
    }
}

/* The wheel takes over the whole screen and turns the room live behind it, so
 * a colour is chosen against the picture it will actually sit in. */
static void colour_open(void)
{
    int h = cfg.ui.hue;

    if (h < 0)
        h = theme_hue_of(theme_current()->acc);
    s_col_had = cfg.ui.hue >= 0;
    s_col_hue0 = h;
    s_col_sat0 = cfg.ui.sat > 0 ? cfg.ui.sat : 70;
    s_col_hue = h;
    s_col_sat = s_col_sat0;
    s_colour = 1;
    theme_pick(s_col_hue, s_col_sat);
    app_log("colour: open at hue=%d sat=%d", s_col_hue, s_col_sat);
}

/* L1/R1 jump between ten anchored hues; the wheel is still there for the in
 * between, but a preset makes a fast, readable first choice. */
static void colour_preset(int dir)
{
    static const int k_hues[] = { 0, 24, 48, 96, 150, 190, 220, 265, 300, 330 };
    int n = (int)(sizeof(k_hues) / sizeof(k_hues[0]));
    int best = 0, i;

    for (i = 1; i < n; i++)
        if (abs(k_hues[i] - s_col_hue) < abs(k_hues[best] - s_col_hue))
            best = i;
    best = (best + (dir > 0 ? 1 : n - 1)) % n;
    s_col_hue = k_hues[best];
    theme_pick(s_col_hue, s_col_sat);
    app_log("colour: preset hue=%d sat=%d", s_col_hue, s_col_sat);
}

/* config.ini holds the layout and the pad map too, so a build can be recovered
 * even if style.txt is gone. style.txt remains the document of the stickers. */
static void style_sync_cfg(void)
{
    cfg.ui.layout = layout_get();
    cfg.ui.scope = lay_scope_get();
    cfg.ui.btn_open = button_get(ACT_OPEN);
    cfg.ui.btn_back = button_get(ACT_BACK);
    cfg.ui.btn_search = button_get(ACT_SEARCH);
    cfg.ui.btn_style = button_get(ACT_STYLE);
}

static void style_save_cfg(void)
{
    style_sync_cfg();
    cfg_save();
}

/* The undo ring lives in layers.c and snapshots the room and colour through
 * these two hooks, so one L2 press takes back the whole look. */
static int style_theme_get(int which)
{
    switch (which) {
    case 0: return theme_index();
    case 1: return theme_hue();
    case 2: return theme_sat();
    default: return s_rgb;
    }
}

static void style_theme_set(int which, int v)
{
    switch (which) {
    case 0:
        theme_set(v < 0 || v >= theme_count() ? 0 : v);
        cfg.ui.theme = theme_index();
        break;
    case 1:
        if (v >= 0)
            theme_pick(v, cfg.ui.sat > 0 ? cfg.ui.sat : theme_sat());
        else
            theme_pick_clear();
        cfg.ui.hue = v;
        break;
    case 2:
        theme_pick(theme_hue(), v < 1 ? 100 : v);
        cfg.ui.sat = v;
        break;
    default:
        s_rgb = v < 0 || v > 2 ? 0 : v;
        cfg.ui.rgb = s_rgb;
        s_rgb_hue = -1;
        if (!s_rgb) {
            if (cfg.ui.hue >= 0) theme_pick(cfg.ui.hue, cfg.ui.sat);
            else theme_pick_clear();
        }
        break;
    }
}

static void style_apply_theme(int room, int hue, int sat, int rgb)
{
    theme_set(room);
    if (hue >= 0)
        theme_pick(hue, sat);
    else
        theme_pick_clear();
    cfg.ui.theme = room;
    cfg.ui.hue = hue;
    cfg.ui.sat = sat;
    cfg.ui.rgb = rgb;
    s_rgb = rgb;
    s_rgb_hue = -1;
}

/* Reset one highlighted row. Every branch is undoable except the ones that
 * cannot be anything else (a slot is already empty, a preset cannot be edited). */
static void style_reset_row(void)
{
    int row = s_style_row;

    switch (s_style_cat) {
    case 0:
        lay_undo_push("reset row");
        if (row == 0) {
            style_apply_theme(0, -1, 100, 0);
            editor_msg("Room reset to Midnight");
        } else if (row == 1) {
            theme_pick_clear();
            cfg.ui.hue = -1;
            cfg.ui.sat = 100;
            editor_msg("Colour reset to the room's own");
        } else {
            s_rgb = 0;
            cfg.ui.rgb = 0;
            s_rgb_hue = -1;
            if (cfg.ui.hue >= 0) theme_pick(cfg.ui.hue, cfg.ui.sat);
            else theme_pick_clear();
            editor_msg("Colour drift off");
        }
        break;
    case 1:
        if (row > LY_MAX + 1) {
            decor_custom_clear_all();
            lay_save();
            editor_msg("Custom shapes cleared");
            break;
        }
        lay_undo_push("reset sticker");
        if (row == LY_MAX) {
            lay_reset_stickers();
            editor_msg("All stickers cleared - L2 undoes");
        } else {
            lay_reset_layer(row);
            editor_msg("Sticker %d reset", row + 1);
        }
        lay_save();
        break;
    case 2:
        editor_msg("Presets are ready-made; your own build is safe");
        break;
    case 3:
        if (slot_used(row)) {
            slot_clear(row);
            editor_msg("Build slot %d emptied", row + 1);
        } else {
            editor_msg("That slot is already empty");
        }
        break;
    case 4:
        if (row == ACT_COUNT + 1 || row == ACT_COUNT + 2) {
            cfg.ui.cursor = 0;
            cfg.ui.cursor_size = 22;
            style_save_cfg();
            editor_msg("Cursor reset");
            break;
        }
        lay_undo_push("reset layout row");
        if (row == 0) {
            layout_reset();
            editor_msg("Layout back to Classic");
        } else {
            button_reset(row - 1);
            editor_msg("%s back to %s", action_name(row - 1),
                       button_name(button_get(row - 1)));
        }
        break;
    default:
        editor_msg("Press Cross to reset everything");
        break;
    }
    style_save_cfg();
}

static void style_reset_page(void)
{
    if (s_style_cat == 0 || s_style_cat == 1 || s_style_cat == 4)
        lay_undo_push("reset page");
    switch (s_style_cat) {
    case 0:
        style_apply_theme(0, -1, 100, 0);
        editor_msg("Theme page reset");
        break;
    case 1:
        lay_reset_stickers();
        editor_msg("Every sticker cleared - L2 undoes");
        break;
    case 3:
        editor_msg("Saved builds are yours to keep");
        return;
    case 4:
        layout_reset();
        buttons_reset();
        editor_msg("Layout and buttons back to default");
        break;
    case 5:
    case 2:
        break;
    default:
        break;
    }
    if (s_style_cat != 2)
        style_save_cfg();
    lay_save();
}

static void style_reset_everything(void)
{
    /* Scope first, then one snapshot that already covers it, so reset-all is a
     * single undo step rather than two. */
    lay_scope_set(0);
    lay_undo_push("reset everything");
    style_apply_theme(0, -1, 100, 0);
    lay_clear_all();
    layout_reset();
    buttons_reset();
    lay_save();
    style_save_cfg();
    editor_msg("Everything is back to default - L2 undoes");
}

static void style_preset_apply(int i)
{
    int room = 0, hue = -1, sat = 100, rgb = 0;

    preset_apply(i);
    preset_theme(i, &room, &hue, &sat, &rgb);
    style_apply_theme(room, hue, sat, rgb);
    lay_save();
    style_save_cfg();
    editor_msg("%s applied - L2 undoes", preset_name(i));
}

/* Left/right on the highlighted row. */
static const char *cursor_tip(int i);

static void style_nudge(int dir)
{
    int step = dir > 0 ? 1 : -1;

    switch (s_style_cat) {
    case 0:
        if (s_style_row == 3) {
            if (lay_scope_get() && step) {
                int g = (lay_screen_get() + step + LY_SCREENS) % LY_SCREENS;

                lay_screen_set(g);
                editor_msg("Dressing %s", lay_screen_name(g));
            } else {
                lay_undo_push_coalesce("scope");
                lay_scope_set(!lay_scope_get());
                editor_msg("%s%s", lay_scope_name(),
                           lay_scope_get() ? " - each screen keeps its own build"
                                           : " - one build everywhere");
            }
            lay_save();
            style_save_cfg();
            break;
        }
        lay_undo_push_coalesce("theme");
        if (s_style_row == 0) {
            int n = theme_count();

            style_apply_theme((theme_index() + (step > 0 ? 1 : n - 1)) % n,
                              theme_hue(), theme_sat(), s_rgb);
            editor_msg("Room: %s", theme_at(theme_index())->name);
        } else if (s_style_row == 1) {
            int h = theme_hue(), sat = theme_sat();

            if (h == THEME_PRESET) {
                h = theme_hue_of(theme_current()->acc);
                sat = theme_sat_of(theme_current()->acc);
                if (sat < 40) sat = 70;
            }
            h = (h + step * 6 + 360) % 360;
            theme_pick(h, sat);
            cfg.ui.hue = h;
            cfg.ui.sat = sat;
            editor_msg("Hue %d  ·  strength %d", h, sat);
        } else {
            s_rgb = (s_rgb + (step > 0 ? 1 : 2)) % 3;
            cfg.ui.rgb = s_rgb;
            if (!s_rgb) {
                s_rgb_hue = -1;
                if (cfg.ui.hue >= 0) theme_pick(cfg.ui.hue, cfg.ui.sat);
                else theme_pick_clear();
            }
            editor_msg("Colour drift: %s", s_rgb == 0 ? "off"
                       : s_rgb == 1 ? "slow" : "faster");
        }
        style_save_cfg();
        break;
    case 1:
        if (s_style_row < LY_MAX) {
            Layer l;

            if (lay_at(s_style_row)->shape < 0) {
                editor_msg("Sticker %d is empty - Cross picks a shape",
                           s_style_row + 1);
                break;
            }
            l = *lay_at(s_style_row);
            lay_undo_push("motion");
            l.motion = (l.motion + step + 4) % 4;
            lay_set(s_style_row, &l);
            lay_save();
            editor_msg("Sticker %d: %s", s_style_row + 1,
                       l.motion == 0 ? "still" : l.motion == 1 ? "drift"
                       : l.motion == 2 ? "bob" : "spin");
        }
        break;
    case 4:
        if (s_style_row == ACT_COUNT + 1) {
            cfg.ui.cursor = (cfg.ui.cursor + step + 4) % 4;
            editor_msg("Cursor: %s", cursor_tip(cfg.ui.cursor));
            style_save_cfg();
            break;
        }
        if (s_style_row == ACT_COUNT + 2) {
            cfg.ui.cursor_size += step * 4;
            if (cfg.ui.cursor_size < 8) cfg.ui.cursor_size = 8;
            if (cfg.ui.cursor_size > 64) cfg.ui.cursor_size = 64;
            editor_msg("Cursor size: %d", cfg.ui.cursor_size);
            style_save_cfg();
            break;
        }
        lay_undo_push_coalesce(s_style_row == 0 ? "layout" : "buttons");
        if (s_style_row == 0) {
            int n = layout_count();

            layout_set((layout_get() + step + n) % n);
            editor_msg("Layout: %s", layout_name(layout_get()));
        } else {
            int act = s_style_row - 1;
            int nb = button_count();
            int b = (button_get(act) + step + nb) % nb;

            /* A swap can move another action's button, so say what happened
             * rather than silently rearranging two controls. */
            button_set(act, b);
            editor_msg("%s: %s", action_name(act), button_name(b));
            {
                int a;
                char line[96] = "";

                for (a = 0; a < ACT_COUNT; a++) {
                    char one[24];

                    snprintf(one, sizeof(one), "%s=%s ", action_name(a),
                             button_name(button_get(a)));
                    strncat(line, one, sizeof(line) - strlen(line) - 1);
                }
                app_log("style: buttons %s", line);
            }
        }
        break;
    default:
        break;
    }
}

/* Cross on the highlighted row. */
static void style_activate(void)
{
    int row = s_style_row;


    switch (s_style_cat) {
    case 0:
        if (row == 1)
            colour_open();
        else if (row == 3) {
            lay_undo_push_coalesce("scope");
            lay_scope_set(!lay_scope_get());
            editor_msg("%s%s", lay_scope_name(),
                       lay_scope_get() ? " - each screen keeps its own build"
                                       : " - one build everywhere");
            lay_save();
            style_save_cfg();
        } else
            style_nudge(1);
        break;
    case 1:
        if (row == LY_MAX + 1) {
            int idx = lay_freeze(NULL);

            if (idx >= 0) {
                lay_save();
                s_decor_pack = decor_pack_count() - 1;
                s_decor_sel = idx + 1;
                editor_msg("Saved \"%s\" - it is in the Custom pack",
                           decor_custom_name(idx));
            } else {
                editor_msg("Place at least one sticker first, or the shelf is full");
            }
            break;
        }
        if (row > LY_MAX + 1) {
            s_decor_pack = decor_pack_count() - 1;
            s_decor_sel = 0;
            s_scr = SCR_DECOR;
            editor_msg("Custom shapes: %d saved", decor_custom_count());
            break;
        }
        lay_undo_push("reset sticker");
        if (row == LY_MAX) {
            lay_undo_push("clear stickers");
            lay_reset_stickers();
            lay_save();
            editor_msg("All stickers cleared - L2 undoes");
        } else {
            s_layer_sel = row;
            lay_select(row);
            s_decor_pack = lay_at(row)->shape >= 0
                         ? decor_pack_of(lay_at(row)->shape) : 0;
            s_decor_sel = 0;
            if (lay_at(row)->shape >= 0) {
                int k, first = decor_pack_first(s_decor_pack);

                for (k = 0; k < decor_pack_items(s_decor_pack); k++)
                    if (decor_pack_at(s_decor_pack, k) == lay_at(row)->shape)
                        s_decor_sel = k + 1;
                (void)first;
            }
            s_scr = SCR_DECOR;
            editor_msg("Picking a shape for sticker %d", row + 1);
        }
        break;
    case 2:
        if (row == 0) {
            s_preset_sel = 0;
            s_scr = SCR_PRESETS;
        } else {
            style_preset_apply(row - 1);
        }
        break;
    case 3:
        if (slot_used(row)) {
            lay_undo_push("load build");
            if (slot_load(row)) {
                /* The slot holds stickers only; the room stays as it is so a
                 * build can be tried in a different colour. */
                editor_msg("%s loaded - L2 undoes", slot_name(row));
                lay_save();
            }
        } else if (slot_save(row)) {
            editor_msg("Saved to %s", slot_name(row));
        }
        break;
    case 4:
        if (row == 0)
            style_nudge(1);
        else
            style_nudge(1);
        break;
    default:
        style_reset_everything();
        break;
    }
}

static void style_undo_action(void)
{
    if (lay_undo()) {
        editor_msg("Undone: %s", lay_undo_why());
        lay_save();
    } else {
        editor_msg("Nothing left to undo");
    }
}

static SDL_Joystick *s_joy;
static int s_key_hat;      /* arrow keys and wheel, merged into the hat */
static double s_rstick_t;  /* last right-stick nudge, ms */

/* The pad reports both sticks as plain axes, so the left one becomes a hat and
 * the right one turns the focused value. Without this the editor is d-pad only
 * and a person holding a controller has one thumb doing nothing. */
static Uint8 stick_hat(void)
{
    int ax, ay, dz;

    if (!s_joy)
        return 0;
    dz = cfg.ui.stick_deadzone > 0 ? cfg.ui.stick_deadzone : 40;
    dz = dz * 32767 / 100;
    ax = SDL_JoystickGetAxis(s_joy, 0);
    ay = SDL_JoystickGetAxis(s_joy, 1);
    {
        Uint8 h = 0;

        if (ax <= -dz) h |= SDL_HAT_LEFT;
        if (ax >= dz)  h |= SDL_HAT_RIGHT;
        if (ay <= -dz) h |= SDL_HAT_UP;
        if (ay >= dz)  h |= SDL_HAT_DOWN;
        return h;
    }
}
static int s_mx, s_my;     /* pointer, in canvas pixels */
static int s_mouse_on;

static const char *cursor_tip(int i)
{
    static const char *const n[] = { "Arrow", "Dot", "Ring", "Crosshair" };

    return n[i & 3];
}

/* A cursor drawn by the app, not by SDL, so it can be any of four styles at any
 * size and it never gets lost when the console's own pointer is hidden. It is
 * drawn late, on top of the screen, and only once a mouse has moved. */
static void app_draw_cursor(Canvas *c, const Gfx *g)
{
    int u = c->w / 960;
    int s = cfg.ui.cursor_size * (u ? u : 1);

    (void)g;
    int x = s_mx, y = s_my, i;
    uint32_t col = theme_current()->acc;

    if (!s_mouse_on || s_scr == SCR_VIDEO)
        return;
    if (s < 6) s = 6;
    switch (cfg.ui.cursor & 3) {
    case 1:                                   /* dot */
        cv_circle(c, x, y, s / 3, col, 235);
        cv_circle(c, x, y, s / 8, 0xffffff, 255);
        break;
    case 2:                                   /* ring */
        for (i = 0; i < 12; i++) {
            float a = (float)i * 0.5235988f;

            cv_circle(c, x + (int)(cosf(a) * (float)s * 0.5f),
                      y + (int)(sinf(a) * (float)s * 0.5f), s / 10, col, 240);
        }
        break;
    case 3:                                   /* crosshair */
        cv_fill(c, x - s / 2, y - 1, s, 2, col);
        cv_fill(c, x - 1, y - s / 2, 2, s, col);
        cv_circle(c, x, y, s / 8, col, 255);
        break;
    default:                                  /* arrow, point at the top left */
        for (i = 0; i < s / 2; i++)
            cv_fill(c, x, y + i, 2 + i / 2, 1, i < s / 8 ? 0xffffff : col);
        cv_fill(c, x, y + 2, s / 6, s / 5, col);
        break;
    }
}

/* The gallery writes into the layer the editor was on. */
static void gallery_place(void)
{
    int pack = s_decor_pack, id;

    if (s_decor_sel <= 0) {
        lay_undo_push("clear sticker");
        lay_reset_layer(s_layer_sel);
        lay_save();
        editor_msg("Sticker %d cleared", s_layer_sel + 1);
        return;
    }
    id = decor_pack_at(pack, s_decor_sel - 1);
    if (id >= 0) {
        Layer l;

        if (lay_at(s_layer_sel)->shape < 0) {
            memset(&l, 0, sizeof(l));
            l.x = 0.18f + 0.11f * s_layer_sel;
            l.y = 0.30f + 0.09f * (s_layer_sel % 3);
            l.size = 0.20f;
            l.hue = -1;
            l.alpha = 110;
            l.motion = 1;
        } else {
            l = *lay_at(s_layer_sel);
        }
        lay_undo_push("place sticker");
        l.shape = id;
        lay_set(s_layer_sel, &l);
        lay_save();
        editor_msg("%s on sticker %d", decor_name(id), s_layer_sel + 1);
    }
}

static void gallery_nav(int dx, int dy, int page)
{
    int per = 12;
    int count = decor_pack_items(s_decor_pack);
    int sel = s_decor_sel + dx + dy * 4;

    if (page)
        sel = s_decor_sel + page * per;
    if (sel < 0)
        sel = 0;
    if (sel > count) {
        /* Page forward into the next pack's first page rather than stopping at
         * the last tile: browsing should never feel like a wall. */
        sel = count;
    }
    s_decor_sel = sel;
}

static void gallery_pack(int dir)
{
    s_decor_pack = (s_decor_pack + dir + decor_pack_count()) % decor_pack_count();
    s_decor_sel = 0;
    editor_msg("%s", decor_pack_name(s_decor_pack));
}

static int order_find(int idx)
{
    int i;

    for (i = 0; i < s_ord_n; i++)
        if (s_ord[i] == idx)
            return i;
    return -1;
}

static void order_build(void)
{
    int i, n = s_tr_n;

    s_ord_n = 0;
    s_ord_pos = -1;
    if (n <= 0)
        return;
    if (n > MAX_ALL)
        n = MAX_ALL;
    for (i = 0; i < n; i++)
        s_ord[i] = i;
    /* Before the shuffle, not after: order_find() searches s_ord_n entries,
     * and with it still at 0 the playing track was never moved to the front.
     * The self-test's bit 6 is what found this; the list looked shuffled and
     * the current song could be cut. */
    s_ord_n = n;
    if (s_shuffle) {
        /* Fisher-Yates, then the playing track to the front: switching shuffle
         * on must not cut the song that is on. */
        for (i = n - 1; i > 0; i--) {
            int j = (int)((unsigned)rand() % (unsigned)(i + 1));
            int t = s_ord[i];

            s_ord[i] = s_ord[j];
            s_ord[j] = t;
        }
        if (s_cur >= 0 && s_cur < n) {
            int at = order_find(s_cur);

            if (at > 0) {
                int t = s_ord[0];

                s_ord[0] = s_ord[at];
                s_ord[at] = t;
            }
        }
    }
    s_ord_pos = s_cur >= 0 ? order_find(s_cur) : 0;
    if (s_ord_pos < 0)
        s_ord_pos = 0;
}

static int order_step(int dir);

#ifdef APP_HOST
/* The play-order arithmetic, checked rather than read. The desk build has no
 * audio thread, so a track never ends there; this covers what pressing keys
 * cannot: the wrap at the end of the queue, repeat off stopping, and shuffle
 * keeping the playing track first without losing or duplicating a row. */
static void order_selftest(void)
{
    int bad = 0, i, seen[8], n_ok = 0;

    s_tr_n = 6;
    s_cur = 2;
    s_shuffle = 0;
    s_repeat = 1;
    order_build();
    if (s_ord_n == 6) n_ok++; else bad |= 1 << 0;
    if (s_ord[0] == 0 && s_ord[5] == 5) n_ok++; else bad |= 1 << 1;
    if (order_step(1) == 3) n_ok++; else bad |= 1 << 2;
    s_ord_pos = 5;
    if (order_step(1) == 0) n_ok++; else bad |= 1 << 3;   /* repeat all wraps */
    s_repeat = 0;
    if (order_step(1) == -1) n_ok++; else bad |= 1 << 4;  /* repeat off stops */
    s_ord_pos = 0;
    if (order_step(-1) == -1) n_ok++; else bad |= 1 << 5;

    s_cur = 4;
    s_shuffle = 1;
    order_build();
    if (s_ord_n == 6 && s_ord[0] == 4) n_ok++; else bad |= 1 << 6;
    memset(seen, 0, sizeof(seen));
    for (i = 0; i < s_ord_n; i++)
        if (s_ord[i] >= 0 && s_ord[i] < 6)
            seen[s_ord[i]]++;
    for (i = 0; i < 6; i++)
        if (seen[i] != 1) break;
    if (i == 6) n_ok++; else bad |= 1 << 7;
    s_repeat = 1;
    s_ord_pos = 0;
    if (order_step(-1) == s_ord[5]) n_ok++; else bad |= 1 << 8;

    app_log("selftest: play order %s (%d ok, mask 0x%x)",
            bad ? "FAILED" : "passed", n_ok, bad);

    s_tr_n = 0;
    s_cur = -1;
    s_shuffle = 0;
    s_repeat = 1;
    s_ord_n = 0;
    s_ord_pos = -1;
}
#endif

/* The next (+1) or previous (-1) row in the play order, or -1 when repeat is
 * off and there is nowhere left to go. */
static int order_step(int dir)
{
    int p;

    if (s_ord_n <= 0)
        order_build();
    if (s_ord_n <= 0)
        return -1;
    if (s_ord_pos < 0)
        s_ord_pos = 0;
    p = s_ord_pos + dir;
    if (p >= s_ord_n) {
        if (s_repeat == 0)
            return -1;
        p = 0;
    } else if (p < 0) {
        if (s_repeat == 0)
            return -1;
        p = s_ord_n - 1;
    }
    return s_ord[p];
}

static const char *repeat_name(void)
{
    return s_repeat == 0 ? "off" : s_repeat == 2 ? "one" : "all";
}

static void toggle_shuffle(void)
{
    s_shuffle = !s_shuffle;
    order_build();
    app_log("ui: shuffle=%s  repeat=%s  %d rows", s_shuffle ? "on" : "off",
            repeat_name(), s_ord_n);
}

static void cycle_repeat(void)
{
    s_repeat = (s_repeat + 1) % 3;
    app_log("ui: shuffle=%s  repeat=%s", s_shuffle ? "on" : "off", repeat_name());
}

/* A playing video's own state: where each film was left, when the chrome was
 * last woken, when a jump was shown, and whether a film has ended. */
#define VID_RESUME_MAX 256
static int    s_vid_pos[VID_RESUME_MAX];
static double s_ui_input;
/* The Now screen's pill: when it was last woken, and the track it named. */
static double s_now_ui;
static int    s_now_track = -1;
static double s_seek_t = -1.0;
static int    s_seek_dir = 1;
static double s_vol_t = -1.0;
static double s_end_t = -1.0;
static int    s_next_i = -1;

/* Search: a typed query and the library rows it matched. The rows are copies
 * of the Track records so the screen can draw them without knowing the library,
 * and s_res_at remembers where each one really lives. */
static char   s_query[40];
static int    s_kb_r, s_kb_c, s_srch_res;
static int    s_res_at[MAX_ALL], s_res_n, s_res_sel, s_res_top;
static Track  s_res_tr[MAX_ALL];

static int ci_has(const char *hay, const char *needle)
{
    size_t i, n;

    if (!hay || !needle) return 0;
    n = strlen(needle);
    if (n == 0) return 1;
    for (i = 0; hay[i]; i++) {
        size_t j = 0;

        while (j < n && hay[i + j] &&
               tolower((unsigned char)hay[i + j]) ==
               tolower((unsigned char)needle[j]))
            j++;
        if (j == n) return 1;
    }
    return 0;
}

/* Rebuilt on every key, so the list is never stale against the query. */
static void search_run(void)
{
    int i, n = 0;

    for (i = 0; i < s_tr_n && n < MAX_ALL; i++) {
        if (!ci_has(s_tr[i].title, s_query) &&
            !ci_has(s_tr[i].artist, s_query) &&
            !ci_has(s_tr[i].album, s_query))
            continue;
        s_res_tr[n] = s_tr[i];
        s_res_at[n] = i;
        n++;
    }
    s_res_n = n;
    if (s_res_sel >= n) s_res_sel = n > 0 ? n - 1 : 0;
    if (s_res_top > s_res_sel) s_res_top = s_res_sel;
}

/* k is 0..29 on the board: A-Z, then SPACE, DEL, CLEAR and GO. */
static void search_key(int k)
{
    size_t len = strlen(s_query);

    if (k < 26) {
        if (len + 1 < sizeof(s_query)) {
            s_query[len] = (char)('A' + k);
            s_query[len + 1] = 0;
        }
        s_srch_res = 0;
    } else if (k == 26) {
        if (len > 0 && len + 1 < sizeof(s_query)) {
            s_query[len] = ' ';
            s_query[len + 1] = 0;
        }
        s_srch_res = 0;
    } else if (k == 27) {
        if (len > 0) s_query[len - 1] = 0;
        s_srch_res = 0;
    } else if (k == 28) {
        s_query[0] = 0;
        s_srch_res = 0;
    } else {
        s_srch_res = 1;
        if (s_res_n > 0) app_log("ui: search \"%s\" %d rows", s_query, s_res_n);
        return;
    }
    search_run();
    app_log("ui: search \"%s\" %d rows", s_query, s_res_n);
}

/* struct stat is misdeclared in the OpenOrbis headers, so stat() and lstat()
 * return nonsense. Every question about a path is asked by opening it: a
 * directory opens with opendir(), a file with fopen(). This is the rule in
 * docs/skills/ps4-fs-paths.md, and the v160 console log is what ignoring it
 * cost - six scan passes, 0 tracks, every mount "not present". */
static int path_is_dir(const char *path)
{
    DIR *d = opendir(path);

    if (!d)
        return 0;
    closedir(d);
    return 1;
}

/* Length in seconds and size in bytes, from one open of the file.
 *
 * The row's time used to be size / 24000 - "a second of MP3 is about 24 KB" -
 * which is the 192 kbps answer and nothing else. Measured on the host
 * 2026-11-28: a 19 s file listed as 0:12, and its own header's 735 frames are
 * the exact 19.2 s the decoder produced. So: skip the ID3 tag, read the first
 * frame header, and take the frame count out of the Xing/Info tag when it is
 * there. CBR files without one fall back to size / that frame's bitrate, and
 * a file that will not parse reports 0 so the caller can say nothing rather
 * than say something wrong. */
static int mp3_len_sec(const char *path, long *size_out)
{
    static const int br1[16] = { 0, 32, 40, 48, 56, 64, 80, 96,
                                 112, 128, 160, 192, 224, 256, 320, 0 };
    static const int br2[16] = { 0, 8, 16, 24, 32, 40, 48, 56,
                                 64, 80, 96, 112, 128, 144, 160, 0 };
    static const int srt[3]  = { 44100, 48000, 32000 };
    unsigned char b[2048];
    FILE *f;
    long  size, off = 0;
    int   n, i, ver, layer, bri, sri, ch, kbps, rate, spf, side, sec = 0;

    if (size_out)
        *size_out = -1;
    f = fopen(path, "rb");
    if (!f)
        return 0;
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 0;
    }
    size = ftell(f);
    if (size <= 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    if (size_out)
        *size_out = size;

    n = (int)fread(b, 1, 10, f);
    if (n == 10 && b[0] == 'I' && b[1] == 'D' && b[2] == '3') {
        off = 10L + (((long)(b[6] & 0x7f) << 21) | ((long)(b[7] & 0x7f) << 14)
                   | ((long)(b[8] & 0x7f) << 7) | (long)(b[9] & 0x7f));
        if (off < 0 || off > size - 4)
            off = 0;                    /* a tag that lies about its size */
    }
    if (fseek(f, off, SEEK_SET) != 0) {
        fclose(f);
        return 0;
    }
    n = (int)fread(b, 1, sizeof(b), f);
    fclose(f);
    if (n < 4)
        return 0;

    for (i = 0; i + 4 <= n; i++)
        if (b[i] == 0xFF && (b[i + 1] & 0xE0) == 0xE0)
            break;
    if (i + 4 > n)
        return 0;

    ver   = (b[i + 1] >> 3) & 3;        /* 3 MPEG1, 2 MPEG2, 0 MPEG2.5 */
    layer = (b[i + 1] >> 1) & 3;        /* 1 is layer III */
    bri   = (b[i + 2] >> 4) & 15;
    sri   = (b[i + 2] >> 2) & 3;
    ch    = (b[i + 3] >> 6) & 3;
    if (ver == 1 || layer != 1 || bri == 0 || bri == 15 || sri == 3)
        return 0;
    kbps = ver == 3 ? br1[bri] : br2[bri];
    rate = srt[sri] >> (ver == 3 ? 0 : (ver == 2 ? 1 : 2));
    spf  = ver == 3 ? 1152 : 576;
    side = ver == 3 ? (ch == 3 ? 17 : 32) : (ch == 3 ? 9 : 17);

    /* Xing / Info: flags, then the frame count when its bit is set. */
    {
        int p = i + 4 + side;

        if (p + 12 <= n &&
            ((b[p] == 'X' && b[p + 1] == 'i' && b[p + 2] == 'n' && b[p + 3] == 'g') ||
             (b[p] == 'I' && b[p + 1] == 'n' && b[p + 2] == 'f' && b[p + 3] == 'o'))) {
            unsigned long flags = ((unsigned long)b[p + 4] << 24) |
                                  ((unsigned long)b[p + 5] << 16) |
                                  ((unsigned long)b[p + 6] << 8) | b[p + 7];

            if ((flags & 1UL) && p + 12 <= n) {
                unsigned long frames = ((unsigned long)b[p + 8] << 24) |
                                       ((unsigned long)b[p + 9] << 16) |
                                       ((unsigned long)b[p + 10] << 8) | b[p + 11];

                if (frames > 0 && frames < 10000000UL)
                    sec = (int)((double)frames * (double)spf / (double)rate + 0.5);
            }
        }
    }
    if (sec <= 0 && kbps > 0)
        sec = (int)((double)(size - off) * 8.0 / ((double)kbps * 1000.0) + 0.5);
    return sec;
}

static void src_add(const char *path)
{
    if (s_src_n >= (int)(sizeof(s_srcs) / sizeof(s_srcs[0])))
        return;
    memset(&s_srcs[s_src_n], 0, sizeof(s_srcs[0]));
    snprintf(s_srcs[s_src_n].path, sizeof(s_srcs[0].path), "%s", path);
    s_srcs[s_src_n].is_dir = path_is_dir(path);
    s_src_n++;
}

static const char *data_root(void)
{
#ifdef APP_HOST
    const char *r = getenv("APP_ROOT");

    if (r && r[0])
        return r;
#endif
    return "/data";
}

static void collect_roots(void)
{
    static const char *const more[] = {
        "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3",
        "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7",
        "/mnt/ext0", "/mnt/ext1", "/mnt/sd0",
        "/user/music", "/user/home/music", NULL
    };
    int i;

    s_src_n = 0;
    src_add(data_root());
    for (i = 0; more[i]; i++)
        src_add(more[i]);
}

static int is_mp3(const char *n)
{
    size_t l = strlen(n);

    return l > 4 && strcasecmp(n + l - 4, ".mp3") == 0;
}

static int is_audio(const char *n)
{
    static const char *const ext[] = { ".flac", ".wav", ".ogg", ".m4a", ".aac", NULL };
    size_t l = strlen(n);
    int    i;

    for (i = 0; ext[i]; i++)
        if (l > 4 && strcasecmp(n + l - 4, ext[i]) == 0)
            return 1;
    return 0;
}

/* Only what the console's own decoder plays: H.264 and HEVC inside MP4 or
 * MOV. A file with another extension is left alone rather than offered and
 * then refused. */
static int is_video(const char *n)
{
    static const char *const ext[] = { ".mp4", ".mov", ".m4v", NULL };
    size_t l = strlen(n);
    int    i;

    for (i = 0; ext[i]; i++)
        if (l > 4 && strcasecmp(n + l - 4, ext[i]) == 0)
            return 1;
    return 0;
}

static int is_pic(const char *n)
{
    static const char *const ext[] = { ".jpg", ".jpeg", ".png", ".bmp", NULL };
    size_t l = strlen(n);
    int    i;

    for (i = 0; ext[i]; i++)
        if (l > 4 && strcasecmp(n + l - 4, ext[i]) == 0)
            return 1;
    return 0;
}

static int skip_dir(const char *n)
{
    return !strcasecmp(n, "System Volume Information") ||
           !strcasecmp(n, "$RECYCLE.BIN") ||
           !strcasecmp(n, "sce_sys") ||
           !strcasecmp(n, "sce_module") ||
           !strcasecmp(n, "PS4 Media Player");
}

static void all_add(const char *path, const char *name)
{
    size_t i;

    if (s_all_n >= MAX_ALL)
        return;
    for (i = 0; name[i]; i++)
        if ((unsigned char)name[i] > 126 || (unsigned char)name[i] < 32) {
            s_nonascii++;
            break;
        }
    snprintf(s_all_path[s_all_n], sizeof(s_all_path[0]), "%s", path);
    snprintf(s_all_name[s_all_n], sizeof(s_all_name[0]), "%.120s", name);
    s_all_n++;
}

/* ---- the walk ------------------------------------------------------------ */

typedef struct {
    char path[512];
    int  depth;
    int  src;
} WalkDir;

static WalkDir s_walkq[MAX_WALK];
static int     s_walk_head, s_walk_tail;
static char    s_walk_cur[512];
static int     s_walk_depth, s_walk_src;
static DIR    *s_walk_d;
static int     s_scanning;
static double  s_scan_t0, s_retry_at;
static int     s_scan_ms;

static void walk_push(const char *path, int depth, int src)
{
    if (s_walk_tail >= MAX_WALK)
        return;
    snprintf(s_walkq[s_walk_tail].path, sizeof(s_walkq[0].path), "%s", path);
    s_walkq[s_walk_tail].depth = depth;
    s_walkq[s_walk_tail].src   = src;
    s_walk_tail++;
}

static int root_covered(const char *path)
{
    const char *root = data_root();
    size_t      rn   = strlen(root);
    int i;

    if (!strncmp(path, root, rn) && (path[rn] == '\0' || path[rn] == '/'))
        return 1;
    for (i = 0; i < s_walk_tail; i++) {
        size_t n = strlen(s_walkq[i].path);

        if (n > 1 && !strncmp(path, s_walkq[i].path, n) && path[n] == '/')
            return 1;
    }
    return 0;
}

static int src_slot(const char *path)
{
    int i;

    for (i = 0; i < s_src_n; i++)
        if (!strcmp(s_srcs[i].path, path))
            return i;
    src_add(path);
    return s_src_n > 0 ? s_src_n - 1 : -1;
}

static void walk_start(void)
{
    int i, data;

    if (s_walk_d) {
        closedir(s_walk_d);
        s_walk_d = NULL;
    }
    s_all_n = 0;
    s_vid_n = 0;
    s_pic_n = 0;
    s_nonascii = 0;
    s_other_audio = 0;
    s_roots_tried = 0;
    s_walk_head = s_walk_tail = 0;
    s_walk_cur[0] = 0;
    s_retry_at = 0.0;

    collect_roots();

    data = src_slot(data_root());
    walk_push(data_root(), DEPTH_DATA, data < 0 ? 0 : data);
    for (i = 0; i < s_src_n; i++) {
        if (!s_srcs[i].is_dir)
            continue;
        if (root_covered(s_srcs[i].path)) {
            s_srcs[i].covered = 1;
            continue;
        }
        s_srcs[i].covered = 0;
        s_roots_tried++;
        walk_push(s_srcs[i].path, DEPTH_ROOT, i);
    }

    s_scan_t0 = now_ms();
    s_scanning = 1;
    s_scan_passes++;
    app_log("scan: pass %d, %d places (%d queued folders), %s depth %d",
            s_scan_passes, s_roots_tried + 1, s_walk_tail, data_root(), DEPTH_DATA);
}

/* Sorted the way the collection is laid out on the disk: artist folder, then
 * album folder, then the file name - which is where the track number lives.
 * A flat alphabetical list of 2,921 song titles is not a library anybody can
 * browse, and that is what the last build drew. */
static int cmp_name(const void *a, const void *b)
{
    const int *x = a, *y = b;
    int        c = strcasecmp(s_all_path[*x], s_all_path[*y]);

    return c ? c : strcmp(s_all_path[*x], s_all_path[*y]);
}

static void sort_library(void)
{
    static int order[MAX_ALL];
    static int keep[MAX_ALL];
    char (*tp)[512] = NULL;
    char (*tn)[128] = NULL;
    int   i, n = 0;

    for (i = 0; i < s_all_n; i++)
        order[i] = i;
    qsort(order, (size_t)s_all_n, sizeof(order[0]), cmp_name);
    for (i = 0; i < s_all_n; i++) {
        if (n > 0 && !strcmp(s_all_path[keep[n - 1]], s_all_path[order[i]]))
            continue;
        keep[n++] = order[i];
    }

    /* Through a scratch copy, never in place. Copying row i from row keep[i]
     * while walking i upward overwrites rows that later steps still have to
     * read - keep[] is the sorted order, not a rising sequence. Measured on the
     * host 2026-11-28: a 20-track folder came back as two artists, ten tracks
     * twice, the other two artists gone. If the copy cannot be made, the list
     * stays unsorted and complete instead of sorted and wrong. */
    tp = malloc(sizeof(*tp) * (size_t)n);
    tn = malloc(sizeof(*tn) * (size_t)n);
    if (!tp || !tn) {
        free(tp);
        free(tn);
        app_log("library: no memory to sort %d rows, keeping scan order", s_all_n);
        return;
    }
    for (i = 0; i < n; i++) {
        memcpy(tp[i], s_all_path[keep[i]], sizeof(tp[i]));
        memcpy(tn[i], s_all_name[keep[i]], sizeof(tn[i]));
    }
    for (i = 0; i < n; i++) {
        memcpy(s_all_path[i], tp[i], sizeof(tp[i]));
        memcpy(s_all_name[i], tn[i], sizeof(tn[i]));
    }
    free(tp);
    free(tn);
    s_all_n = n;
}

static int cmp_path(const void *a, const void *b)
{
    const char *x = a, *y = b;
    int         c = strcasecmp(x, y);

    return c ? c : strcmp(x, y);
}

/* Videos and pictures in the same order as the music - folder, then name.
 * Sorted in the array itself, so no row can be written before it is read. */
static void sort_media(char (*p)[512], int n)
{
    if (n > 1)
        qsort(p, (size_t)n, sizeof(p[0]), cmp_path);
}

/* ---- file name -> what a person reads ------------------------------------ */

static const char *base_of(const char *path)
{
    const char *s = strrchr(path, '/');

    return s ? s + 1 : path;
}

static void dir_of(const char *path, char *out, size_t n)
{
    const char *s = strrchr(path, '/');
    size_t      len;

    out[0] = 0;
    if (!s)
        return;
    len = (size_t)(s - path);
    if (len >= n)
        len = n - 1;
    memcpy(out, path, len);
    out[len] = 0;
}

static void kit_title(char *out, size_t n, const char *name)
{
    size_t i, o = 0, dot;
    int    d;

    dot = strlen(name);
    for (i = strlen(name); i > 0; i--)
        if (name[i - 1] == '.') {
            dot = i - 1;
            break;
        }
    /* "01 - Song" and "01 Song" read better without the number */
    d = 0;
    while (d < (int)dot && name[d] >= '0' && name[d] <= '9')
        d++;
    if (d >= 2 && d < (int)dot) {
        int k = d;

        while (k < (int)dot && (name[k] == ' ' || name[k] == '-' || name[k] == '.'))
            k++;
        if (k > d && k < (int)dot && !(name[k] >= '0' && name[k] <= '9'))
            i = (size_t)k;
        else
            i = 0;
    } else {
        i = 0;
    }
    for (; i < dot && o + 1 < n; i++) {
        char ch = name[i];

        out[o++] = ch == '_' ? ' ' : ch;
    }
    while (o > 0 && out[o - 1] == ' ')
        o--;
    out[o] = 0;
    if (!out[0])
        snprintf(out, n, "Untitled");
}

/* The list rows for videos and pictures, built once per completed scan. */
static void media_build(void)
{
    int i;

    for (i = 0; i < s_vid_n; i++) {
        char parent[512];

        dir_of(s_vid_path[i], parent, sizeof(parent));
        snprintf(s_vfold[i], sizeof(s_vfold[i]), "%.90s", base_of(parent));
        s_vlist[i].name   = base_of(s_vid_path[i]);
        s_vlist[i].folder = s_vfold[i];
    }
    for (i = 0; i < s_pic_n; i++) {
        char parent[512];

        dir_of(s_pic_path[i], parent, sizeof(parent));
        snprintf(s_pfold[i], sizeof(s_pfold[i]), "%.90s", base_of(parent));
        s_plist[i].name   = base_of(s_pic_path[i]);
        s_plist[i].folder = s_pfold[i];
    }
}

/* Builds the rows a screen shows from the paths the walk produced. Called once
 * per finished scan, never per frame. */
static void lib_build(void)
{
    /* Artist and album together, because two artists having a "Greatest Hits"
     * is the normal case, not the exception: counting distinct album names
     * alone under-reported 40 album folders as 4 on the 3,000-track host test. */
    static char albums[MAX_ALL][128];
    int i, n = 0;

    s_album_n = 0;
    s_folder_n = 0;
    if (s_all_n == 0) {
        snprintf(s_rec[0].title, sizeof(s_rec[0].title), "No music found");
        snprintf(s_rec[0].artist, sizeof(s_rec[0].artist), "Open Sources");
        s_rec[0].album[0] = 0;
        s_rec[0].sec = 0;
        s_tr[0].title = s_rec[0].title;
        s_tr[0].artist = s_rec[0].artist;
        s_tr[0].album = s_rec[0].album;
        s_tr[0].sec = 0;
        s_tr_n = 1;
        return;
    }

    for (i = 0; i < s_all_n; i++) {
        char        parent[512], grand[512];
        long        fsz;

        kit_title(s_rec[n].title, sizeof(s_rec[n].title), s_all_name[i]);
        dir_of(s_all_path[i], parent, sizeof(parent));
        snprintf(s_rec[n].album, sizeof(s_rec[n].album), "%.60s", base_of(parent));
        dir_of(parent, grand, sizeof(grand));
        snprintf(s_rec[n].artist, sizeof(s_rec[n].artist), "%.60s", base_of(grand));

        /* Read from the file's own header, not from a guessed bitrate: one
         * open and 2 KB per track, never a decode, so the list can still fill
         * while the scan is running. The Now screen replaces this with the
         * decoder's own length once the track is open. */
        s_rec[n].sec = mp3_len_sec(s_all_path[i], &fsz);
        if (s_rec[n].sec <= 0 && fsz > 0)
            s_rec[n].sec = (int)((double)fsz / 24000.0);

        s_tr[n].title  = s_rec[n].title;
        s_tr[n].artist = s_rec[n].artist;
        s_tr[n].album  = s_rec[n].album;
        s_tr[n].sec    = s_rec[n].sec;

        if (s_rec[n].album[0]) {
            char key[128];
            int  k;

            snprintf(key, sizeof(key), "%s\x1f%s", s_rec[n].artist, s_rec[n].album);
            for (k = 0; k < s_album_n; k++)
                if (!strcmp(albums[k], key))
                    break;
            if (k == s_album_n && s_album_n < MAX_ALL)
                snprintf(albums[s_album_n++], sizeof(albums[0]), "%s", key);
        }
        n++;
    }
    s_tr_n = n;

    for (i = 0; i < s_src_n; i++)
        s_folder_n += s_srcs[i].dirs;

    if (s_cur >= s_tr_n) {
        s_cur = s_tr_n - 1;
        if (s_cur < 0)
            s_cur = -1;
    }
    if (s_sel >= s_tr_n)
        s_sel = s_tr_n - 1;
    if (s_sel < 0)
        s_sel = 0;
    s_top = (s_sel / PAGE_ROWS) * PAGE_ROWS;
}

static void walk_finish(void)
{
    FILE  *f;
    double ms = now_ms() - s_scan_t0;
    int    i;

    if (s_walk_d) {
        closedir(s_walk_d);
        s_walk_d = NULL;
    }
    s_scanning = 0;
    s_scan_ms = (int)ms;
    sort_library();
    lib_build();
    sort_media(s_vid_path, s_vid_n);
    sort_media(s_pic_path, s_pic_n);
    media_build();
    order_build();
    app_log("media: %d videos, %d pictures", s_vid_n, s_pic_n);

    app_log("scan: %d mp3 from %d places that exist (%d other audio, %d non-ASCII names) in %.0f ms",
            s_all_n, s_roots_tried + 1, s_other_audio, s_nonascii, ms);
    app_log("library: %d rows, %d albums, %d folders",
            s_tr_n, s_album_n, s_folder_n);
    for (i = 0; i < s_src_n; i++) {
        if (!s_srcs[i].is_dir)
            app_log("place %-24s not present", s_srcs[i].path);
        else if (s_srcs[i].covered)
            app_log("place %-24s under %s", s_srcs[i].path, data_root());
        else
            app_log("place %-24s %5d files %4d folders %5d mp3 %4d other",
                    s_srcs[i].path, s_srcs[i].files, s_srcs[i].dirs,
                    s_srcs[i].tracks, s_srcs[i].others);
    }

    f = fopen(APP_TRACKS, "w");
    if (f) {
        for (i = 0; i < s_all_n; i++)
            fprintf(f, "%s\n", s_all_path[i]);
        fclose(f);
    }

    if (!s_all_n && s_scan_passes < RETRY_PASSES) {
        s_retry_at = now_ms() + RETRY_MS;
        app_log("scan: nothing yet, pass %d again in %.0f ms",
                s_scan_passes + 1, RETRY_MS);
    } else if (!s_all_n) {
        app_log("scan: still nothing after %d passes - is the music on this console?",
                s_scan_passes);
    }
}

static void walk_slice(int budget_ms)
{
    double t0 = now_ms();
    int    guard = 0;

    if (!s_scanning)
        return;

    while (now_ms() - t0 < budget_ms && guard++ < 4000) {
        struct dirent *e;

        if (!s_walk_d) {
            if (s_walk_head >= s_walk_tail) {
                walk_finish();
                return;
            }
            snprintf(s_walk_cur, sizeof(s_walk_cur), "%s",
                     s_walkq[s_walk_head].path);
            s_walk_depth = s_walkq[s_walk_head].depth;
            s_walk_src   = s_walkq[s_walk_head].src;
            s_walk_head++;
            s_walk_d = opendir(s_walk_cur);
            if (!s_walk_d)
                continue;
        }

        e = readdir(s_walk_d);
        if (!e) {
            closedir(s_walk_d);
            s_walk_d = NULL;
            continue;
        }
        if (e->d_name[0] == '.')
            continue;

        {
            char child[512];
            int  n = snprintf(child, sizeof(child), "%s/%s",
                              s_walk_cur, e->d_name);

            if (n <= 0 || n >= (int)sizeof(child))
                continue;
            if (path_is_dir(child)) {
                if (s_walk_src >= 0 && s_walk_src < s_src_n)
                    s_srcs[s_walk_src].dirs++;
                if (!skip_dir(e->d_name))
                    walk_push(child, s_walk_depth - 1, s_walk_src);
                continue;
            }
            if (s_walk_src >= 0 && s_walk_src < s_src_n)
                s_srcs[s_walk_src].files++;
            if (is_mp3(e->d_name)) {
                all_add(child, e->d_name);
                if (s_walk_src >= 0 && s_walk_src < s_src_n)
                    s_srcs[s_walk_src].tracks++;
            } else if (is_audio(e->d_name)) {
                s_other_audio++;
                if (s_walk_src >= 0 && s_walk_src < s_src_n)
                    s_srcs[s_walk_src].others++;
            } else if (is_video(e->d_name)) {
                if (s_vid_n < MAX_VID)
                    snprintf(s_vid_path[s_vid_n++], sizeof(s_vid_path[0]), "%s", child);
            } else if (is_pic(e->d_name)) {
                if (s_pic_n < MAX_PIC)
                    snprintf(s_pic_path[s_pic_n++], sizeof(s_pic_path[0]), "%s", child);
            }
        }
    }
}

/* ---- playback ------------------------------------------------------------ */

static volatile int   s_playing, s_paused, s_quit, s_track_done, s_track_bad;
static int            s_fail_run;
#ifdef APP_HOST
/* A d-pad the desk does not have: the scripted walk sets this, and the hat
 * block below consumes it exactly as it consumes the console's joystick hat. */
static int g_host_hat;
#endif
static Volume         s_vol;
static double         s_pos_sec, s_len_sec;

static pthread_mutex_t s_req_mtx = PTHREAD_MUTEX_INITIALIZER;
static int             s_req_gen;
static char            s_req_path[512];

/* Opens a picture and grades it once. Every viewer change re-grades from the
 * decoded copy; the frame loop only ever blits the result. */
static void open_picture(int idx)
{
    if (idx < 0 || idx >= s_pic_n)
        return;
    s_pic_i = idx;
    s_pic_sel = idx;
    s_pic_top = (idx / PAGE_ROWS) * PAGE_ROWS;
    if (picture_open(s_pic_path[idx]) != 0)
        app_log("ui: picture refused: %s", picture_last_error());
    else
        picture_apply(0, 100, 0, 0, 0);
}

static void play_track_at(int idx, double pos)
{
    if (idx < 0 || idx >= s_tr_n)
        return;
    if (s_all_n == 0)
        return;
    if (s_ord_n <= 0)
        order_build();
    pthread_mutex_lock(&s_req_mtx);
    snprintf(s_req_path, sizeof(s_req_path), "%s", s_all_path[idx]);
    s_req_gen++;
    pthread_mutex_unlock(&s_req_mtx);
    s_cur = idx;
    s_sel = idx;
    s_top = (idx / PAGE_ROWS) * PAGE_ROWS;
    s_ord_pos = order_find(idx);
    if (s_ord_pos < 0)
        s_ord_pos = 0;
    s_playing = 1;
    s_paused = 0;
    s_ended = 0;
    s_track_done = 0;
    s_track_bad = 0;
    s_resume = 0;
    /* Starting from a restored position is the whole point of [last]; the
     * decoder is asked for `pos` on the request that opens the file. */
    s_pos_sec = pos > 0.0 ? pos : 0.0;
    app_log("ui: play %d/%d  %s%s%.1f s", idx + 1, s_tr_n, s_tr[idx].title,
            pos > 0.0 ? "  from " : "", pos > 0.0 ? pos : 0.0);
}

static void play_track(int idx)
{
    play_track_at(idx, 0.0);
}

/* ---- equaliser ---------------------------------------------------------- */

#ifndef APP_HOST
/* One filter per output path: music is decoded at the file's own rate and the
 * film's audio at the decoder's, and the biquads depend on the rate. The host
 * has no audio thread, so these live with it rather than warning as unused. */
static Eq  s_eq_music;
static Eq  s_eq_video;
static int s_eq_music_hz, s_eq_video_hz;

static void eq_apply(Eq *eq, int *hz, int rate, float *buf, int frames)
{
    if (!cfg.audio.eq_enabled || frames <= 0)
        return;
    if (rate < 8000)
        rate = 48000;
    if (*hz != rate) {
        eq_init(eq, rate, 2);
        eq_preset_apply(eq, cfg.audio.eq_preset);
        *hz = rate;
        app_log("eq: %s at %d Hz, preset %s",
                cfg.audio.eq_enabled ? "on" : "off", rate,
                eq_preset_name(cfg.audio.eq_preset));
    }
    eq_process(eq, buf, frames);
}
#endif /* !APP_HOST */

/* ---- [last]: carry on where you stopped --------------------------------- */

/* The path is the identity of the item, not its row: the library is scanned
 * again every launch and an index means something else next time. */
static int last_find(const char *path)
{
    int i;

    if (!path || !path[0])
        return -1;
    for (i = 0; i < s_all_n && i < MAX_ALL; i++)
        if (s_all_path[i][0] && strcmp(s_all_path[i], path) == 0)
            return i;
    return -1;
}

static void last_restore(void)
{
    int i;

    s_resume = 0;
    if (s_cur >= 0)
        return;                     /* a track named on the command line wins */
    i = last_find(cfg.last.track);
    if (i < 0)
        return;                     /* gone from the drive: nothing to offer */
    s_cur = i;
    s_resume = 1;
    s_resume_pos = cfg.last.track_pos > 0.0 ? cfg.last.track_pos : 0.0;
    s_pos_sec = s_resume_pos;
    app_log("last: offering %s at %.1f s", cfg.last.track, s_resume_pos);
}

static void last_note(int force)
{
    double up = (now_ms() - s_t0) / 1000.0;

    if (!force && up - s_last_write < 5.0)
        return;
    s_last_write = up;
    if (s_cur >= 0 && s_cur < s_all_n && s_cur < MAX_ALL)
        snprintf(cfg.last.track, sizeof(cfg.last.track), "%.*s",
                 (int)sizeof(cfg.last.track) - 1, s_all_path[s_cur]);
    cfg.last.track_pos = s_pos_sec;
    cfg_save();
}

#ifndef APP_HOST

static Mp3Source s_src;
static Resampler s_rs;
static int       s_src_open;

/* Counted here rather than felt: an audio block handed to the port while the
 * system UI is up is the whole answer to "does sound survive the quick menu",
 * and the log states it in one line when the menu closes. */
static volatile int      s_ui_over;
static volatile unsigned s_ui_blocks;
static Uint32            s_ui_since;

static void push_block(const float *stereo, int frames)
{
    static int16_t  block[BLOCK_FRAMES * 2];
    static int      fill;
    static uint64_t pace_t0, pace_frames;

    while (frames > 0) {
        int n = BLOCK_FRAMES - fill;

        if (n > frames)
            n = frames;
        audio_to_s16(stereo, block + fill * 2, n * 2);
        stereo += n * 2;
        fill   += n;
        frames -= n;

        if (fill == BLOCK_FRAMES) {
            if (!aout_is_open()) {
                uint64_t now = (uint64_t)now_ms();
                uint64_t due;

                if (!pace_t0)
                    pace_t0 = now;
                due = pace_t0 + (pace_frames + BLOCK_FRAMES) * 1000ULL / OUT_RATE;
                if (due > now)
                    SDL_Delay((Uint32)((due - now + 999ULL) / 1000ULL));
                pace_frames += BLOCK_FRAMES;
            }
            if (s_ui_over)
                s_ui_blocks++;      /* sound fed while the quick menu was up */
            aout_push_s16(block);
            fill = 0;
        }
    }
}

static void *audio_thread(void *arg)
{
    static float decoded[1152 * 2];
    static float resampled[4096 * 2];
    static float stereo[4096 * 2];
    int seen_gen = -1;

    (void)arg;
    app_log("audio: thread started");

    while (!s_quit) {
        int  gen;
        char path[512];

#ifndef APP_HOST
        /* A film plays through the same port as the music, and pulling its
         * audio is what paces the decoder: stop pulling and the picture stops.
         * This is the one thing about AvPlayer that is not obvious. */
        if (s_scr == SCR_VIDEO && s_vid_i >= 0) {
            static float vst[2048 * 2];

            if (s_vid_paused) {
                SDL_Delay(10);
                continue;
            }
            {
                int vn = video_read_audio(vst, 2048);

                if (vn > 0) {
                    eq_apply(&s_eq_video, &s_eq_video_hz, 48000, vst, vn);
                    audio_apply_gain(vst, vn * 2, s_vol.muted ? 0.0f : s_vol.gain);
                    audio_soft_limit(vst, vn * 2);
                    push_block(vst, vn);
                } else {
                    SDL_Delay(10);
                }
            }
            continue;
        }
#endif

        pthread_mutex_lock(&s_req_mtx);
        gen = s_req_gen;
        snprintf(path, sizeof(path), "%s", s_req_path);
        pthread_mutex_unlock(&s_req_mtx);

        if (gen != seen_gen) {
            seen_gen = gen;
            if (s_src_open) {
                mp3_close(&s_src);
                s_src_open = 0;
            }
            s_pos_sec = 0.0;
            s_len_sec = 0.0;
            if (path[0]) {
                double t_open = now_ms();
                int    opened = mp3_open(&s_src, path) == 0;

                app_log("song: open %.1f ms, %.2f MB -> %s", now_ms() - t_open,
                       opened ? (double)s_src.size / 1048576.0 : 0.0, path);

                if (opened) {
                    int frames = 0, tries;

                    for (tries = 0; tries < 24 && frames <= 0 && !s_src.finished; tries++)
                        frames = mp3_read(&s_src, decoded, 1152);
                    app_log("song: hz=%d ch=%d bitrate=%dkbps est=%.1fs container=%s",
                           s_src.hz, s_src.channels, s_src.bitrate_kbps,
                           mp3_duration_est(&s_src), mp3_container(&s_src));
                    mp3dec_init(&s_src.dec);
                    s_src.pos = 0;
                    s_src.frames_decoded = 0;
                    s_src.finished = 0;
                    if (frames <= 0) {
                        app_log("song: no audio in the first frame (%lu bytes)",
                               (unsigned long)s_src.size);
                        mp3_close(&s_src);
                        s_track_done = 1;
                        s_track_bad = 1;
                    } else {
                        rs_init(&s_rs, s_src.hz > 0 ? s_src.hz : 44100, OUT_RATE,
                                s_src.channels);
                        s_len_sec = mp3_duration_est(&s_src);
                        s_src_open = 1;
                        s_track_done = 0;
                    }
                } else {
                    app_log("song: cannot open %s", path);
                    s_track_done = 1;
                    s_track_bad = 1;
                }
            }
        }

        if (!s_playing || s_paused || !s_src_open) {
            SDL_Delay(8);
            continue;
        }

        {
            int frames, outn, i;

            frames = mp3_read(&s_src, decoded, 1152);
            if (frames <= 0) {
                if (s_src.finished) {
                    app_log("song: finished at %.1fs", s_pos_sec);
                    s_playing = 0;
                    s_track_done = 1;
                } else {
                    SDL_Delay(1);
                }
                continue;
            }

            outn = rs_process(&s_rs, decoded, frames, resampled, 4096);
            if (outn <= 0)
                continue;
            if (s_src.channels == 1) {
                for (i = 0; i < outn; i++) {
                    stereo[i * 2] = resampled[i];
                    stereo[i * 2 + 1] = resampled[i];
                }
            } else {
                memcpy(stereo, resampled, (size_t)outn * 2 * sizeof(float));
            }
            eq_apply(&s_eq_music, &s_eq_music_hz,
                     s_src.hz > 0 ? s_src.hz : 48000, stereo, outn);
            audio_apply_gain(stereo, outn * 2, s_vol.muted ? 0.0f : s_vol.gain);
            audio_soft_limit(stereo, outn * 2);
            vis_push(stereo, outn);
            push_block(stereo, outn);

            if (s_src.hz > 0)
                s_pos_sec = (double)s_src.frames_decoded / (double)s_src.hz;
            last_note(0);       /* [last], at most every five seconds */
        }
    }
    return NULL;
}

static void seek_by(double delta)
{
    double t = s_pos_sec + delta;

    if (t < 0.0)
        t = 0.0;
    if (s_len_sec > 0.0 && t > s_len_sec)
        t = s_len_sec;
    if (!s_src_open)
        return;
    if (mp3_seek_seconds(&s_src, t) == 0) {
        s_pos_sec = t;
        app_log("ui: seek %.1f s", t);
    }
}

#else /* APP_HOST ---------------------------------------------------------- */

/* The rehearsal has no audio port and no music: a synthetic beat keeps the
 * analyser fed so the look and the frames can be checked on a desk. */
static unsigned s_noise = 0x1234567u;

static void synth_push(int frames)
{
    static float buf[2048 * 2];
    static unsigned long n;
    int i;

    if (frames > 2048)
        frames = 2048;
    for (i = 0; i < frames; i++, n++) {
        double t      = (double)n / 48000.0;
        double beat   = fmod(t, 0.5);
        double eighth = fmod(t, 0.25);
        double kick   = beat < 0.18 ? exp(-beat * 26.0) : 0.0;
        double hat    = eighth < 0.035 ? exp(-eighth * 90.0) : 0.0;
        double bass   = 0.22 * (0.6 + 0.4 * sin(2.0 * M_PI * 0.5 * t));
        float  l;

        s_noise = s_noise * 1664525u + 1013904223u;
        l = (float)(0.55 * kick * sin(2.0 * M_PI * 52.0 * t)
                  + bass * sin(2.0 * M_PI * 110.0 * t)
                  + 0.12 * hat * ((float)((s_noise >> 8) & 0xFFFF) / 32768.0f - 1.0f));
        if (l >  1.0f) l =  1.0f;
        if (l < -1.0f) l = -1.0f;
        buf[i * 2 + 0] = l;
        buf[i * 2 + 1] = l * 0.92f;
    }
    vis_push(buf, frames);
}

/* The desk has no decoder, but the seek arithmetic is the app's own: move the
 * position the same way the console build does, so the step is measurable. */
static void seek_by(double delta)
{
    double t = s_pos_sec + delta;

    if (t < 0.0)
        t = 0.0;
    if (s_len_sec > 1.0 && t > s_len_sec)
        t = s_len_sec;
    s_pos_sec = t;
    app_log("ui: seek %.1fs", s_pos_sec);
}

#endif

/* ---- the model ---------------------------------------------------------- */

static VisMusic s_mus;
static uint64_t s_mus_t;
static double   s_ui_t0;

static void model_music(Model *m)
{
    float  bands[VIS_BANDS];
    float  wave[VIS_WAVE];
    float  level = 0.0f;
    double now = now_ms();
    float  dt;
    int    i;

    vis_fill(bands, VIS_BANDS, wave, VIS_WAVE, &level);

    dt = s_mus_t ? (float)((now - (double)s_mus_t) / 1000.0) : (1.0f / 60.0f);
    s_mus_t = (uint64_t)now;
    if (dt < 0.005f) dt = 0.005f;
    if (dt > 0.100f) dt = 0.100f;

    vis_guard_step(bands, VIS_BANDS, &level, dt);
    vis_music(bands, VIS_BANDS, level, &s_mus);

    /* 32 log-spaced bands to the look's 48, linearly, with the top end eased so
     * the far rings move less than the near ones - the same law the renders
     * were approved with. */
    for (i = 0; i < LOOK_BANDS; i++) {
        float f    = (float)i * (VIS_BANDS - 1) / (LOOK_BANDS - 1);
        int   i0   = (int)f;
        float fr   = f - i0;
        int   i1   = i0 + 1 < VIS_BANDS ? i0 + 1 : i0;
        float v    = s_mus.band[i0] * (1 - fr) + s_mus.band[i1] * fr;
        float tilt = 1.0f - 0.55f * ((float)i / (LOOK_BANDS - 1));

        v *= tilt;
        m->bands[i] = v > 1.0f ? 1.0f : (v < 0.0f ? 0.0f : v);
    }
    m->level = s_mus.level;
    m->beat  = s_mus.pulse;
}

/* ---- drawing ------------------------------------------------------------ */

/* The shots folder is a convenience, not an archive: a person who taps the
 * touchpad a hundred times must not lose a hundred frames' worth of space. The
 * rule lives in housekeep.c, where it has its own test. */
static void shots_prune(void)
{
    house_prune(APP_DIR, "shot-", ".bmp", cfg.log.shot_keep);
}

static void bmp_from_canvas(const char *path, const uint32_t *px, int w, int h)
{
    FILE          *f = fopen(path, "wb");
    unsigned char  hdr[54];
    unsigned char *line;
    unsigned long  row;
    int            x, y, pad;

    if (!f)
        return;
    row = ((unsigned long)w * 3u + 3u) & ~3ul;
    pad = (int)(row - (unsigned long)w * 3u);
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B';
    hdr[1] = 'M';
    {
        unsigned int size = (unsigned int)(54ul + row * (unsigned long)h);
        unsigned int off  = 54;
        unsigned int hs   = 40;
        unsigned int img  = (unsigned int)(row * (unsigned long)h);

        memcpy(hdr + 2, &size, 4);
        memcpy(hdr + 10, &off, 4);
        memcpy(hdr + 14, &hs, 4);
        memcpy(hdr + 18, &w, 4);
        memcpy(hdr + 22, &h, 4);
        memcpy(hdr + 34, &img, 4);
    }
    hdr[26] = 1;
    hdr[28] = 24;
    fwrite(hdr, 1, sizeof(hdr), f);
    line = (unsigned char *)calloc((size_t)row, 1);
    if (!line) {
        fclose(f);
        return;
    }
    for (y = h - 1; y >= 0; y--) {
        for (x = 0; x < w; x++) {
            uint32_t p = px[(size_t)y * w + x];

            line[x * 3 + 0] = (unsigned char)(p & 255);
            line[x * 3 + 1] = (unsigned char)((p >> 8) & 255);
            line[x * 3 + 2] = (unsigned char)((p >> 16) & 255);
        }
        for (x = 0; x < pad; x++)
            line[w * 3 + x] = 0;
        fwrite(line, 1, (size_t)row, f);
    }
    free(line);
    fclose(f);
    app_log("shot %s %dx%d", path, w, h);
}

static const char *scr_name(int s)
{
    switch (s) {
    case SCR_HOME:     return "home";
    case SCR_LIBRARY:  return "library";
    case SCR_SEARCH:   return "search";
    case SCR_QUEUE:    return "queue";
    case SCR_SOURCES:  return "sources";
    case SCR_SETTINGS: return "settings";
    case SCR_NOW:      return "now";
    case SCR_VIDEOS:   return "videos";
    case SCR_VIDEO:    return "video";
    case SCR_PICTURES: return "pictures";
    case SCR_PICTURE:  return "picture";
    case SCR_HELP:     return "help";
    case SCR_STYLE:    return "style";
    case SCR_DECOR:    return "stickers";
    case SCR_PRESETS:  return "presets";

    default:           return "?";
    }
}

/* ---- the rail ------------------------------------------------------------ */

/* The six places, in the rail's order. Every menu screen shows the same rail;
 * LEFT walks into it, UP/DOWN change the place, Cross opens it. Before this,
 * the rail was drawn on Music only and had no handler, so the owner could see
 * it and could not reach it. */
static int place_of_scr(int s)
{
    switch (s) {
    case SCR_HOME:     return 0;
    case SCR_LIBRARY:  return 1;
    case SCR_VIDEOS:   return 2;
    case SCR_PICTURES: return 3;
    case SCR_QUEUE:    return 4;
    case SCR_SETTINGS: return 5;
    default:           return -1;   /* Sources is not one of the six places */
    }
}

static int rail_ok(int s)
{
    return place_of_scr(s) >= 0 || s == SCR_SOURCES;
}

/* A button a screen already gives a job to, in its own bottom bar. The pad
 * map must not steal it: SQUARE is bound to search by default, which made
 * Home's SOURCES, Music's RESCAN and the queue's SHUFFLE unreachable while
 * the bar went on advertising them. The screen's own action wins; the map
 * still remaps everything else. */
static int button_own(int scr, int b)
{
    if (b == 2) {                       /* Square */
        switch (scr) {
        case SCR_HOME: case SCR_LIBRARY: case SCR_QUEUE: case SCR_SOURCES:
        case SCR_VIDEOS: case SCR_PICTURES:
            return 1;
        }
    }
    if (b == 3) {                       /* Triangle */
        switch (scr) {
        case SCR_HOME: case SCR_LIBRARY: case SCR_QUEUE: case SCR_SOURCES:
        case SCR_NOW: case SCR_VIDEOS: case SCR_PICTURES:
            return 1;
        }
    }
    return 0;
}

static void sett_move(int dir)
{
    /* Eight rows: the two equaliser rows were added with the filter, and a
     * wrap that still said six would make Settings skip them. */
    s_sett_sel = (s_sett_sel + dir + 8) % 8;
    app_log("ui: settings row %d", s_sett_sel);
}

static void sett_change(int dir)
{
    switch (s_sett_sel) {
    case 0:
        cycle_repeat();
        break;
    case 1:
        toggle_shuffle();
        break;
    case 2:
        vol_add_db(&s_vol, dir > 0 ? 3.0f : -3.0f);
        app_log("ui: volume %.1f dB", vol_current_db(&s_vol));
        break;
    case 3:
        /* One setting, one job: the room's colour walks the spectrum by
         * itself, evenly, with nothing to tune except the speed. */
        s_rgb = (s_rgb + (dir > 0 ? 1 : 2)) % 3;
        cfg.ui.rgb = s_rgb;
        s_rgb_hue = -1;
        if (!s_rgb && cfg.ui.hue >= 0)
            theme_pick(cfg.ui.hue, cfg.ui.sat);
        app_log("ui: rgb cycle=%s", s_rgb == 0 ? "off"
                                      : s_rgb == 1 ? "slow" : "fast");
        break;
    case 4:
        colour_open();
        break;
    case 5:
        /* The look is a setting, not a hidden gesture: the name is already on
         * this row and on the Now pill, so Cross has to change it. */
        s_look = (s_look + (dir > 0 ? 1 : look_count() - 1)) % look_count();
        app_log("look: %s", look_name(s_look));
        break;
    case 6:
        /* The equaliser, switched where a person looks for it. The filter is
         * applied in the audio path on the next block; nothing to restart. */
        cfg.audio.eq_enabled = !cfg.audio.eq_enabled;
        cfg_save();
        app_log("eq: %s", cfg.audio.eq_enabled ? "on" : "off");
        break;
    case 7:
        cfg.audio.eq_preset = (cfg.audio.eq_preset +
                               (dir > 0 ? 1 : EQ_PRESET_COUNT - 1)) %
                              EQ_PRESET_COUNT;
        cfg_save();
        /* The curves are coefficients; the next block rebuilds them. The host
         * has no audio thread to rebuild them in. */
#ifndef APP_HOST
        s_eq_music_hz = 0;
        s_eq_video_hz = 0;
#endif
        app_log("eq: preset %s", eq_preset_name(cfg.audio.eq_preset));
        break;
    }
}

static void go_place(int p)
{
    switch (p) {
    case 0: s_scr = SCR_HOME;     break;
    case 1: s_scr = SCR_LIBRARY;  break;
    case 2: s_scr = SCR_VIDEOS;   break;
    case 3: s_scr = SCR_PICTURES; break;
    case 4: s_scr = SCR_QUEUE;    break;
    case 5: s_scr = SCR_SETTINGS; break;
    default: return;
    }
    s_rail = -1;
    s_rail_scr = -1;
    app_log("ui: rail open %d %s", p, scr_name(s_scr));
}

/* One door for opening a film: it resets the chrome clock, remembers where the
 * last one stopped, and offers to carry on from there. */
static void vid_open(int idx, double up)
{
    int at = (idx >= 0 && idx < VID_RESUME_MAX) ? s_vid_pos[idx] : 0;

    s_vid_i = idx;
    s_vid_paused = 0;
    s_end_t = -1.0;
    s_next_i = -1;
    s_ui_input = up;
    s_seek_t = -1.0;
    s_playing = 0;              /* the film takes the audio output */
    /* A subtitle file beside the film is used without being asked for: a film
     * that ships with subtitles should never play without them because a menu
     * was missed. SQUARE cycles them off, to the next file, and back.
     *
     * Looked for before the decoder is asked for the film: the sidecar is not
     * the decoder's business, and on the desk - where open always fails - this
     * is the difference between testing the lookup and never running it. */
    if (sub_open(s_vid_path[idx]) > 0) {
        s_sub_on = 1;
        app_log("video: subtitles: %d file(s), first %s", sub_count(), sub_name(0));
    } else {
        s_sub_on = 0;
    }
    if (video_open(s_vid_path[idx]) != 0) {
        app_log("ui: video refused: %s", video_last_error());
        return;
    }
    if (at > 5)
        video_seek((double)at);
    app_log("video: open %s%s", base_of(s_vid_path[idx]), at > 5 ? " (resuming)" : "");
}

static void toggle_subtitles(void)
{
    if (sub_count() == 0) {
        app_log("video: no .srt or .vtt beside this film");
        return;
    }
    s_sub_on = sub_cycle();
    app_log("video: subtitles %s (%s)", s_sub_on ? "on" : "off",
            s_sub_on ? sub_name(sub_index()) : "none");
}

/* Fit letterboxes, fill crops the edges, stretch does neither. The decoder's
 * frame is never touched - this is where it is put on the screen. */
static void cycle_aspect(double up)
{
    static const char *const nm[] = { "FIT", "FILL", "STRETCH" };

    s_aspect = (s_aspect + 1) % 3;
    cfg.ui.video_aspect = s_aspect;
    s_aspect_t = up;
    app_log("video: picture %s", nm[s_aspect]);
}

static void fill_model(Model *m, const Gfx *g, double up)
{
    static Place places[32];
    int i;

    m->tr          = s_tr;
    m->n           = s_tr_n > 0 ? s_tr_n : 1;
    m->total_tracks = s_all_n;
    m->total_albums = s_album_n;
    m->total_folders = s_folder_n;
    /* The boot restore runs once the scan has produced a list: [last] names a
     * path, and a path can only be matched after the drive has been read. */
    if (!s_last_tried && s_tr_n > 0) {
        s_last_tried = 1;
        last_restore();
    }
    m->now         = s_cur >= 0 ? s_cur : 0;
    m->resume      = s_resume && s_cur >= 0 && !s_playing && !s_paused;
    m->resume_pos  = s_resume_pos;
    m->eq_on       = cfg.audio.eq_enabled;
    m->eq_preset   = eq_preset_name(cfg.audio.eq_preset);
    /* "played" is not "s_cur >= 0" by accident: before a choice, the number is
     * the row the list would start at, not something on the speakers. A track
     * offered by [last] is chosen but not playing, so it is not "played". */
    m->played      = s_cur >= 0 && !(s_resume && !s_playing && !s_paused);
    /* "in queue" means the tracks still to come, not the whole library. */
    /* Tracks still to come, in the order they will play: with shuffle on the
     * library row after this one is not the next track, so counting rows would
     * put a wrong number under "N IN QUEUE" and on the Up next screen. */
    m->queue_n     = (s_ord_n > 0 && s_ord_pos >= 0)
                   ? (s_ord_n - s_ord_pos - 1)
                   : (s_cur >= 0 ? (s_tr_n - s_cur - 1) : s_tr_n);
    m->scan_ms     = s_scan_ms;
    /* A list row's length is estimated from the file size, which is wrong by
     * however far the file's bitrate is from the 192 kbps the estimate assumes
     * (measured: 12 s drawn for a 19 s 64 kbps file). Once a track is open the
     * decoder knows: that number is the one the clock counts against. */
    m->len_sec     = (int)(s_len_sec + 0.5);
    m->frac        = (s_len_sec > 0.5) ? (float)(s_pos_sec / s_len_sec) : 0.0f;
    /* Before the decoder has opened the file its length is unknown, so the
     * bar is drawn from the length the list already knows and the restored
     * position: a Continue card with an empty bar would deny its own label. */
    if (m->resume && s_len_sec < 0.5 && s_cur >= 0 && s_cur < s_tr_n &&
        s_tr[s_cur].sec > 0)
        m->frac = (float)(s_resume_pos / (double)s_tr[s_cur].sec);
    if (m->frac < 0.0f) m->frac = 0.0f;
    if (m->frac > 1.0f) m->frac = 1.0f;
    m->vol         = (float)((vol_current_db(&s_vol) + 30.0) / 30.0);
    if (m->vol < 0.0f) m->vol = 0.0f;
    if (m->vol > 1.0f) m->vol = 1.0f;
    m->paused      = s_paused;
    m->ended       = s_ended;
    m->sel         = s_sel;
    m->top         = s_top;
    m->page        = 0;
    m->look        = look_name(s_look);
    m->look_i      = s_look;
    m->filter      = "";
    m->scan_done   = !s_scanning;
    m->t           = (float)up;
    m->colour_on   = s_colour;
    m->colour_hue  = s_col_hue;
    m->colour_sat  = s_col_sat;
    m->style_cat    = s_style_cat;
    m->layer_sel    = s_layer_sel;
    m->preset_sel   = s_preset_sel;
    m->slot_sel     = s_slot_sel;
    m->button_sel   = s_button_sel;
    m->style_msg    = s_msg;
    m->style_msg_age = s_msg_age;
    m->decor        = s_decor;
    m->decor_motion = s_decor_motion;
    m->style_row    = s_style_row;
    m->cursor_style = cfg.ui.cursor;
    m->cursor_size  = cfg.ui.cursor_size;
    m->decor_sel    = s_decor_sel;
    m->decor_pack   = s_decor_pack;
    m->rgb          = s_rgb;
    m->sett_sel     = s_sett_sel;

#ifndef APP_HOST
    m->hz   = s_src_open ? s_src.hz : 0;
    m->kbps = s_src_open ? s_src.bitrate_kbps : 0;
    m->ch   = s_src_open ? s_src.channels : 0;
#else
    m->hz   = 48000;
    m->kbps = 0;
    m->ch   = 2;
#endif

    for (i = 0; i < s_src_n; i++) {
        places[i].place   = s_srcs[i].path;
        places[i].tracks  = s_srcs[i].tracks;
        places[i].folders = s_srcs[i].dirs;
        places[i].present = s_srcs[i].is_dir;
    }
    m->places  = places;
    m->place_n = s_src_n;

    m->vids = s_vlist;
    m->vid_n = s_vid_n;
    m->vid_sel = s_vid_sel;
    m->vid_top = s_vid_top;
    m->pics = s_plist;
    m->pic_n = s_pic_n;
    m->pic_sel = s_pic_sel;
    m->pic_top = s_pic_top;
    m->home_card = s_home_card;
    /* The rail belongs to the screen it was opened on: any screen change puts
     * the pad back on the content instead of leaving a highlight behind. */
    if (s_rail >= 0 && s_scr != s_rail_scr)
        s_rail = -1;
    m->place = place_of_scr(s_scr);
    m->rail_focus = s_rail;

    m->clip = "";
    m->clip_note = "";
    m->clip_ok = 0;
    m->clip_paused = 0;
    m->clip_frac = 0.0f;
    m->clip_pos = m->clip_len = 0;
    if (s_vid_i >= 0 && s_vid_i < s_vid_n) {
        int fw = 0, fh = 0, ser = 0;

        m->clip = base_of(s_vid_path[s_vid_i]);
        m->clip_ok = video_frame(&fw, &fh, &ser) != NULL && fw > 0;
        m->clip_note = m->clip_ok ? video_format_note() : video_last_error();
        m->clip_paused = s_vid_paused;
        m->clip_len = (int)(video_duration_sec() + 0.5);
        m->clip_pos = (int)(video_position_sec() + 0.5);
        if (m->clip_len > 0)
            m->clip_frac = (float)((double)m->clip_pos / (double)m->clip_len);
    }

    m->photo = "";
    m->photo_px = NULL;
    m->photo_w = m->photo_h = 0;
    m->photo_i = m->photo_n = 0;
    if (s_pic_i >= 0 && s_pic_i < s_pic_n) {
        int pw = 0, ph = 0, ser = 0;
        const uint8_t *pp = picture_pixels(&pw, &ph, &ser);

        m->photo = base_of(s_pic_path[s_pic_i]);
        m->photo_px = pp;
        m->photo_w = pw;
        m->photo_h = ph;
        m->photo_i = s_pic_i + 1;
        m->photo_n = s_pic_n;
    }
    m->photo_bar = s_photo_bar;
    m->help_page = s_help_page;
    m->vid_ui      = (float)(up - s_ui_input);
    m->now_ui      = (float)(up - s_now_ui);
    m->seek_flash  = s_seek_t < 0 ? 0.0f : (float)(1.0 - (up - s_seek_t) / 0.9);
    if (m->seek_flash < 0.0f) m->seek_flash = 0.0f;
    m->seek_dir    = s_seek_dir;
    m->vol_flash   = s_vol_t < 0 ? 0.0f : (float)(1.0 - (up - s_vol_t) / 0.9);
    if (m->vol_flash < 0.0f) m->vol_flash = 0.0f;
    m->vol_db      = (int)vol_current_db(&s_vol);
    m->next_in     = s_end_t < 0 ? 0.0f : (float)(5.0 - (up - s_end_t));
    if (s_end_t >= 0 && m->next_in < 0.05f) m->next_in = 0.05f;
    m->next_name   = (s_next_i >= 0 && s_next_i < s_vid_n)
                     ? base_of(s_vid_path[s_next_i]) : NULL;
    m->clip_resume = (s_vid_i >= 0 && s_vid_i < VID_RESUME_MAX) ? s_vid_pos[s_vid_i] : 0;
    m->query      = s_query;
    m->res        = s_res_tr;
    m->res_n      = s_res_n;
    m->res_sel    = s_res_sel;
    m->res_top    = s_res_top;
    m->kb_r       = s_kb_r;
    m->kb_c       = s_kb_c;
    m->srch_res   = s_srch_res;

    /* the order music plays in, and the two switches that make it */
    m->ord         = s_ord;
    m->ord_n       = s_ord_n;
    m->ord_pos     = s_ord_pos;
    m->shuffle     = s_shuffle;
    m->repeat      = s_repeat;
    m->slide_on    = s_slide_on;
    m->aspect      = s_aspect;
    m->aspect_flash = s_aspect_t < 0 ? 0.0f
                    : (float)(1.0 - (up - s_aspect_t) / 0.9);
    if (m->aspect_flash < 0.0f) m->aspect_flash = 0.0f;
    m->sub_on      = sub_enabled();
    m->sub_n       = sub_count();
    m->sub_name    = sub_count() > 0 ? sub_name(sub_index()) : "";
#ifndef APP_HOST
    m->sub         = (m->sub_on && s_vid_i >= 0)
                   ? sub_text_at(video_position_sec()) : NULL;
#else
    m->sub         = (m->sub_on && s_vid_i >= 0)
                   ? sub_text_at((double)m->clip_pos) : NULL;
#endif

    model_music(m);
    (void)g;
}

/* ---- a still frame is not rebuilt --------------------------------------- */

/* FNV-1a over the few things a screen draws. A menu whose numbers have not
 * changed produces the frame that is already on the screen. */
static void hash_mix(uint32_t *h, int v)
{
    *h = (*h ^ (uint32_t)v) * 16777619u;
}

#ifdef APP_HOST
/* ---- the scripted walk ---------------------------------------------------- */

/* Every button the pad has, in one pass, through the same event handlers and
 * the same hat block the console runs. It exists because "every control has a
 * handler" is a claim that should be executed, not read. R168_KEYS=1 turns it
 * on; a normal `make host-run` is unchanged.
 *
 * 20-80    the three Home cards and back
 * 100-136  X opens Music, rows move
 * 150      TRIANGLE into the look
 * 162-198  seek, volume
 * 212-250  next/previous on TRIANGLE, SQUARE, R2 and L2
 * 262-274  L1 hides and shows the overlay
 * 288-372  back, L1 search, type, DEL, CLEAR, R1 both ways
 * 384-470  OPTIONS queue, shuffle and repeat cycled
 * 482-540  SQUARE to Sources, TRIANGLE rescans
 * 552-602  R1 Settings, volume, OPTIONS back to the queue
 * 614-734  Movies: open a film, subtitles, fit/fill/stretch, back out
 * 746-800  the manual, both page keys
 * 812-1212 Pictures: open, slideshow on, wait for it to advance by itself
 * 1236-1260 screenshot, mute
 * 1378-1456 the whole theme editor, every page of it
 */
/* A pointer click on the centre of the first zone of a kind, so the test does
 * not hard-code a screen size. It is the same SDL event the console's mouse
 * sends, and it goes through the same hit test. */
static int host_click(int kind, int a, int frame)
{
    int i;

    for (i = 0; i < screens_hot_count(); i++) {
        const Hot *z = screens_hot(i);
        SDL_Event   e;

        if (!z || z->kind != kind || z->a != a)
            continue;
        memset(&e, 0, sizeof(e));
        e.type = SDL_MOUSEBUTTONDOWN;
        e.button.button = SDL_BUTTON_LEFT;
        e.button.x = z->x + z->w / 2;
        e.button.y = z->y + z->h / 2;
        SDL_PushEvent(&e);
        app_log("host: click kind=%d a=%d at %d,%d frame %d", kind, a,
                e.button.x, e.button.y, frame);
        return 1;
    }
    app_log("host: no zone for kind=%d a=%d at frame %d", kind, a, frame);
    return 0;
}

/* The rail and the pointer, from boot: open Music, click the rail, walk it with
 * the d-pad, and open a place both ways. R168_RAIL=1 runs this instead of the
 * long walk. */
static void host_rail_walk(int frame)
{
    static const struct { int at; int act; int a; } seq[] = {
        {  12, 0, 0 },   /* 0 key Cross: open Music */
        {  24, 1, 2 },   /* 1 click the rail's Videos */
        {  36, 1, 1 },   /* 2 click the rail's Music */
        {  48, 2, 0 },   /* 3 key Circle: Home */
        {  60, 3, 0 },   /* 4 hat LEFT: the rail */
        {  72, 3, 1 },   /* 5 hat DOWN: Music */
        {  84, 0, 0 },   /* 6 key Cross: open it */
        {  96, 2, 0 },   /* 7 key Circle: Home */
        { 108, 3, 0 },   /* 8 hat LEFT */
        { 120, 3, 1 },   /* 9 hat DOWN */
        { 132, 3, 1 },   /* 10 hat DOWN: Videos */
        { 144, 0, 0 }    /* 11 key Cross: open Videos */
    };
    static size_t next;
    static const SDL_Keycode key[] = { SDLK_RETURN, 0, SDLK_ESCAPE, 0 };
    static const int hat[] = { SDL_HAT_LEFT, SDL_HAT_DOWN };

    if (!getenv("R168_RAIL"))
        return;
    if (next >= sizeof(seq) / sizeof(seq[0]))
        return;
    if (seq[next].at > frame)
        return;
    if (seq[next].act == 1) {
        host_click(HIT_RAIL, seq[next].a, frame);
    } else if (seq[next].act == 3) {
        g_host_hat = hat[seq[next].a];
        app_log("host: press d-pad %d at frame %d", g_host_hat, frame);
    } else {
        SDL_Event e;

        memset(&e, 0, sizeof(e));
        e.type = SDL_KEYDOWN;
        e.key.keysym.sym = key[seq[next].act];
        SDL_PushEvent(&e);
        app_log("host: press %s at frame %d",
                SDL_GetKeyName(key[seq[next].act]), frame);
    }
    next++;
    if (next == sizeof(seq) / sizeof(seq[0]))
        app_log("host: rail walk complete");
}

static void host_key_walk(int frame)
{
    static const struct { int at; int hat; SDL_Keycode key; } seq[] = {
        {  20, SDL_HAT_RIGHT, 0 }, {  40, SDL_HAT_RIGHT, 0 },
        {  60, SDL_HAT_LEFT,  0 }, {  80, SDL_HAT_LEFT,  0 },
        { 100, 0, SDLK_RETURN },
        { 112, SDL_HAT_DOWN, 0 }, { 124, SDL_HAT_DOWN, 0 },
        { 136, SDL_HAT_UP,   0 },
        { 150, 0, SDLK_TAB },
        { 162, SDL_HAT_RIGHT, 0 }, { 174, SDL_HAT_LEFT, 0 },
        { 186, SDL_HAT_UP,    0 }, { 198, SDL_HAT_DOWN, 0 },
        { 212, 0, SDLK_TAB },   { 224, 0, SDLK_SPACE },
        { 238, 0, SDLK_r },     { 250, 0, SDLK_l },
        { 262, 0, SDLK_q },     { 274, 0, SDLK_q },
        { 288, 0, SDLK_ESCAPE },
        { 300, 0, SDLK_q },
        { 312, 0, SDLK_RETURN }, { 324, 0, SDLK_TAB }, { 336, 0, SDLK_SPACE },
        { 348, 0, SDLK_e },      { 360, 0, SDLK_e },
        { 372, 0, SDLK_ESCAPE },
        { 384, 0, SDLK_o },
        { 396, 0, SDLK_SPACE }, { 408, 0, SDLK_SPACE },
        { 420, 0, SDLK_TAB },   { 432, 0, SDLK_TAB },
        { 444, 0, SDLK_TAB },   { 456, 0, SDLK_TAB },
        { 470, 0, SDLK_ESCAPE },
        { 482, 0, SDLK_SPACE },
        { 494, 0, SDLK_TAB },
        { 540, 0, SDLK_ESCAPE },
        { 552, 0, SDLK_e },
        { 564, SDL_HAT_UP, 0 }, { 576, SDL_HAT_DOWN, 0 },
        /* the theme control is new, so the walk presses it too */
        { 584, 0, SDLK_RETURN },
        { 590, 0, SDLK_o },
        { 602, 0, SDLK_ESCAPE },
        { 614, SDL_HAT_RIGHT, 0 },
        { 626, 0, SDLK_RETURN },
        { 638, SDL_HAT_DOWN, 0 }, { 650, SDL_HAT_UP, 0 },
        { 662, 0, SDLK_RETURN },
        { 674, 0, SDLK_SPACE }, { 680, 0, SDLK_SPACE },
        { 686, 0, SDLK_TAB }, { 698, 0, SDLK_TAB }, { 710, 0, SDLK_TAB },
        { 722, 0, SDLK_ESCAPE },
        { 734, 0, SDLK_ESCAPE },
        { 746, 0, SDLK_q },
        { 758, 0, SDLK_q }, { 770, 0, SDLK_r }, { 782, 0, SDLK_q },
        { 800, 0, SDLK_ESCAPE },
        { 812, SDL_HAT_RIGHT, 0 },
        { 824, 0, SDLK_RETURN },
        { 836, SDL_HAT_DOWN, 0 }, { 848, SDL_HAT_UP, 0 },
        { 860, 0, SDLK_RETURN },
        { 872, 0, SDLK_o },
        { 884, 0, SDLK_q }, { 896, 0, SDLK_q },
        /* nothing pressed for five seconds: the slideshow advances on its own.
         * The next input is deliberately after that five seconds, because a
         * manual step resets the clock - which is the behaviour being tested. */
        { 1320, SDL_HAT_RIGHT, 0 },
        { 1340, 0, SDLK_ESCAPE },
        { 1352, 0, SDLK_ESCAPE },
        { 1364, 0, SDLK_s },
        { 1376, 0, SDLK_m }, { 1388, 0, SDLK_m },
        /* Style: back to Settings, open it, change the room, turn on the drift,
         * open the gallery, apply a preset, undo it, save a build, change the
     * layout and remap a button, then reset everything and undo that too. */
        { 1378, 0, SDLK_ESCAPE },
        { 1380, 0, SDLK_e },
        { 1382, 0, SDLK_RETURN },
        /* Theme: next room, open the wheel, cancel it, nudge the hue, drift on. */
        { 1384, SDL_HAT_RIGHT, 0 },
        { 1386, SDL_HAT_DOWN, 0 },
        { 1388, 0, SDLK_RETURN },
        { 1390, 0, SDLK_ESCAPE },
        { 1392, SDL_HAT_RIGHT, 0 },
        { 1394, SDL_HAT_DOWN, 0 },
        { 1396, SDL_HAT_RIGHT, 0 },
        /* Stickers: into the gallery, move, next pack, place, undo, reset. */
        { 1398, 0, SDLK_e },
        { 1400, SDL_HAT_DOWN, 0 },
        { 1402, 0, SDLK_RETURN },
        { 1404, SDL_HAT_RIGHT, 0 },
        { 1406, SDL_HAT_RIGHT, 0 },
        { 1408, SDL_HAT_DOWN, 0 },
        { 1410, 0, SDLK_e },
        { 1411, SDL_HAT_RIGHT, 0 },
        { 1412, 0, SDLK_RETURN },
        { 1414, 0, SDLK_ESCAPE },
        { 1416, 0, SDLK_l },
        { 1418, 0, SDLK_SPACE },
        /* Presets: open the library, move, apply, undo. */
        { 1420, 0, SDLK_e },
        { 1422, 0, SDLK_RETURN },
        { 1424, SDL_HAT_RIGHT, 0 },
        { 1426, 0, SDLK_RETURN },
        { 1428, 0, SDLK_l },
        /* Builds: save into a slot, load it back. */
        { 1430, 0, SDLK_e },
        { 1432, 0, SDLK_RETURN },
        { 1434, 0, SDLK_RETURN },
        /* Layout: next layout, remap a button, reset that row. */
        { 1436, 0, SDLK_e },
        { 1438, SDL_HAT_RIGHT, 0 },
        { 1440, SDL_HAT_DOWN, 0 },
        { 1442, SDL_HAT_RIGHT, 0 },
        /* The remap is real: Cross was just given to Back, so pressing Cross
         * must now leave the editor instead of confirming. */
        { 1444, 0, SDLK_RETURN },
        /* Circle was given to Confirm, so it opens the editor again. */
        { 1448, 0, SDLK_ESCAPE },
        /* Apply-to: three rows down, then the remapped confirm turns per-screen
         * on and right dresses another screen. */
        { 1451, SDL_HAT_DOWN, 0 },
        { 1453, SDL_HAT_DOWN, 0 },
        { 1455, SDL_HAT_DOWN, 0 },
        { 1457, 0, SDLK_ESCAPE },
        { 1459, SDL_HAT_RIGHT, 0 },
        { 1461, 0, SDLK_q },
        /* Reset everything with the remapped confirm, then undo it. */
        { 1463, 0, SDLK_ESCAPE },
        { 1465, 0, SDLK_l },
        { 1467, 0, SDLK_RETURN },
        { 1469, 0, SDLK_RETURN }
    };
    static size_t next;

    if (getenv("R168_RAIL")) {
        host_rail_walk(frame);
        return;
    }
    if (!getenv("R168_KEYS"))
        return;
    if (next >= sizeof(seq) / sizeof(seq[0]))
        return;
    if (seq[next].at > frame)
        return;
    if (seq[next].hat) {
        g_host_hat = seq[next].hat;
        app_log("host: press d-pad %d at frame %d", seq[next].hat, frame);
    } else {
        SDL_Event e;

        memset(&e, 0, sizeof(e));
        e.type = SDL_KEYDOWN;
        e.key.keysym.sym = seq[next].key;
        SDL_PushEvent(&e);
        app_log("host: press %s at frame %d",
                SDL_GetKeyName(seq[next].key), frame);
    }
    next++;
}

/* ---- the verification walk ----------------------------------------------- */

/* The long walk above proves every button reaches a handler and nothing
 * crashes. It does not prove the press did what its label says. This one does:
 * every function the build offers is driven through the same event queue, and
 * the state it must leave behind is asserted after each press. R168_VERIFY=1
 * runs it; `make verify` fails on any "verify: FAIL" line. */

enum { V_NONE, V_KEY, V_HAT, V_CLICK, V_WAIT, V_RT, V_LAST, V_LASTB, V_EQT };

enum {
    F_N = 0, F_SCR, F_CARD, F_RAIL, F_SEL, F_PAUSED, F_MUTED, F_SHUFFLE,
    F_REPEAT, F_VIDSEL, F_PICSEL, F_VIDI, F_PICI, F_SUB, F_ASPECT, F_BAR,
    F_HELP, F_CAT, F_ROW, F_PRESET, F_FOCUS, F_SLIDE, F_VIDPAUSE, F_TRACK,
    F_COLOUR, F_HUE, F_SAT, F_DECSEL, F_SCAN, F_RAILZ, F_SETT, F_RGB,
    F_VOL, F_ROOM, F_SCOPE, F_MSG, F_PACK, F_CURSOR, F_QLEN, F_POS, F_CFG_RGB,
    F_THEME_HUE, F_SHAPE, F_BTN, F_CURSIZE, F_TOP, F_LOOK,
    F_EQ, F_EQP, F_RESUME, F_LASTPOS, F_EQTEST
};

#define V_CHANGED (-12345)   /* must differ from the value before the press */
#define V_UP      (-12346)   /* must be greater than it was */
#define V_DOWN    (-12347)   /* must be smaller than it was */
#define V_SAME    (-12348)   /* must equal it after a save and reload */
#define V_STEPS(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct {
    const char *name;
    int act, arg;          /* the press this step makes */
    int field, want;       /* the state the previous press must have made */
    int gap;               /* frames until this step is due */
} VStep;

static int g_verify_done, g_verify_fail;
/* The equaliser's own verdict: 1 when a 1 kHz tone comes out of the ROCK curve
 * at a measurably different level from FLAT, and FLAT leaves it within a hair
 * of the input. A preset that does nothing, or a biquad that never runs, is 0. */
static int g_eq_test_ok;

static int v_val(int f)
{
    switch (f) {
    case F_SCR:      return s_scr;
    case F_CARD:     return s_home_card;
    case F_RAIL:     return s_rail;
    case F_SEL:      return s_sel;
    case F_PAUSED:   return s_paused;
    case F_MUTED:    return s_vol.muted;
    case F_SHUFFLE:  return s_shuffle;
    case F_REPEAT:   return s_repeat;
    case F_VIDSEL:   return s_vid_sel;
    case F_PICSEL:   return s_pic_sel;
    case F_VIDI:     return s_vid_i;
    case F_PICI:     return s_pic_i;
    case F_SUB:      return s_sub_on;
    case F_ASPECT:   return s_aspect;
    case F_BAR:      return s_photo_bar;
    case F_HELP:     return s_help_page;
    case F_CAT:      return s_style_cat;
    case F_ROW:      return s_style_row;
    case F_PRESET:   return s_preset_sel;
    case F_FOCUS:    return s_srch_res;
    case F_SLIDE:    return s_slide_on;
    case F_VIDPAUSE: return s_vid_paused;
    case F_TRACK:    return s_cur;
    case F_COLOUR:   return s_colour;
    case F_HUE:      return s_col_hue;
    case F_SAT:      return s_col_sat;
    case F_DECSEL:   return s_decor_sel;
    case F_SCAN:     return s_scan_passes;
    case F_SETT:     return s_sett_sel;
    case F_RGB:      return s_rgb;
    case F_LOOK:     return s_look;
    case F_EQ:       return cfg.audio.eq_enabled;
    case F_EQP:      return cfg.audio.eq_preset;
    case F_RESUME:   return s_resume;
    case F_LASTPOS:  return (int)(s_pos_sec >= 41.5 && s_pos_sec <= 60.0);
    case F_EQTEST:   return g_eq_test_ok;
    case F_VOL:      return (int)(vol_current_db(&s_vol) + (vol_current_db(&s_vol) < 0 ? -0.5f : 0.5f));
    case F_ROOM:     return theme_index();
    case F_SCOPE:    return lay_scope_get();
    case F_MSG:      return s_msg_age <= 3;
    case F_PACK:     return s_decor_pack;
    case F_CURSOR:   return cfg.ui.cursor;
    case F_QLEN:     return (int)strlen(s_query);
    case F_POS:      return (int)(s_pos_sec + 0.5);
    case F_CFG_RGB:  return cfg.ui.rgb;
    case F_THEME_HUE: return theme_hue();
    case F_SHAPE:    return lay_at(s_layer_sel)->shape;
    case F_BTN:      return button_get(ACT_OPEN);
    case F_CURSIZE:  return cfg.ui.cursor_size;
    case F_TOP:      return s_top;
    case F_RAILZ: {
        int i, n = 0;

        for (i = 0; i < screens_hot_count(); i++) {
            const Hot *h = screens_hot(i);

            if (h && h->kind == HIT_RAIL)
                n++;
        }
        return n;
    }
    default:         return -1;
    }
}

static void v_press(int act, int arg)
{
    SDL_Event e;

    if (act == V_HAT) {
        g_host_hat = arg;
        return;
    }
    if (act == V_CLICK) {
        host_click((arg >> 8) & 255, arg & 255, 0);
        return;
    }
    if (act == V_EQT) {
        /* The filter, not the wiring: one tenth of a second of a 1 kHz tone
         * through FLAT must come out at the level it went in, and through ROCK
         * at a different one. This is the check the dead EQ could never pass. */
        static float fa[4800], fb[4800];
        Eq e;
        int i;
        double ia = 0.0, oa = 0.0, ob = 0.0, ratio_a, ratio_b;

        for (i = 0; i < 4800; i++) {
            double s = 0.5 * sin(2.0 * 3.14159265358979 * 1000.0 * i / 48000.0);

            fa[i] = fb[i] = (float)s;
            ia += s * s;
        }
        eq_init(&e, 48000, 1);
        eq_preset_apply(&e, EQ_PRESET_FLAT);
        eq_process(&e, fa, 4800);
        eq_init(&e, 48000, 1);
        eq_preset_apply(&e, EQ_PRESET_ROCK);
        eq_process(&e, fb, 4800);
        /* measured after the filter has settled */
        for (i = 2400; i < 4800; i++) {
            oa += fa[i] * fa[i];
            ob += fb[i] * fb[i];
        }
        ratio_a = oa / (ia * 0.5);
        ratio_b = ob / (ia * 0.5);
        g_eq_test_ok = (ratio_a > 0.97 && ratio_a < 1.03 &&
                        (ratio_b < 0.9 || ratio_b > 1.1)) ? 1 : 0;
        app_log("verify: eq flat=%.3f rock=%.3f -> %d", ratio_a, ratio_b,
                g_eq_test_ok);
        return;
    }
    if (act == V_LAST) {
        /* Write [last], wipe it, read the file back, then offer it: the round
         * trip through config.ini is the part that a RAM-only resume fails. */
        s_scr = SCR_HOME;
        s_home_card = 0;
        s_cur = -1;
        s_playing = 0;
        s_paused = 0;
        s_resume = 0;
        if (s_all_n > 0)
            snprintf(cfg.last.track, sizeof(cfg.last.track), "%.*s",
                     (int)sizeof(cfg.last.track) - 1, s_all_path[0]);
        cfg.last.track_pos = 42.0;
        cfg_save();
        memset(cfg.last.track, 0, sizeof(cfg.last.track));
        cfg.last.track_pos = 0.0;
        cfg_load();
        app_log("verify: [last] read back \"%s\" at %.1f s", cfg.last.track,
                cfg.last.track_pos);
        last_restore();
        return;
    }
    if (act == V_LASTB) {
        /* A path that is not in the library must be ignored, not crash the
         * boot: the owner's card cannot point at a file that was deleted. */
        s_scr = SCR_HOME;
        s_home_card = 0;
        s_cur = -1;
        s_playing = 0;
        s_paused = 0;
        s_resume = 1;               /* a stale offer from the row before */
        snprintf(cfg.last.track, sizeof(cfg.last.track), "/nope/missing.mp3");
        cfg.last.track_pos = 10.0;
        cfg_save();
        cfg_load();
        last_restore();
        return;
    }
    if (act == V_RT) {
        /* the file itself: write a value that is not the default, wipe it, and
         * read it back - a load that happens to return the default proves
         * nothing. */
        cfg.ui.rgb = 2;
        s_rgb = 2;
        cfg_save();
        cfg.ui.rgb = 7;
        cfg_load();
        app_log("verify: config round trip rgb=%d", cfg.ui.rgb);
        return;
    }
    memset(&e, 0, sizeof(e));
    e.type = SDL_KEYDOWN;
    e.key.keysym.sym = (SDL_Keycode)arg;
    SDL_PushEvent(&e);
}

#define C_(k, a) (((k) << 8) | (a))

static const VStep kVerify[] = {
    /* the three Home cards, and each card is a door */
    { "home: starts on Home",            V_NONE, 0,            F_SCR, SCR_HOME, 2 },
    { "home: right focuses Videos",      V_HAT, SDL_HAT_RIGHT, F_CARD, 1, 4 },
    { "home: card 1 is Videos",          V_KEY, SDLK_RETURN,   F_SCR, SCR_VIDEOS, 8 },
    { "videos: opened a film",           V_KEY, SDLK_RETURN,   F_SCR, SCR_VIDEO, 8 },
    { "video: the film is the first one", V_NONE, 0,           F_VIDI, 0, 4 },
    { "video: SQUARE cycles subtitles",  V_KEY, SDLK_SPACE,    F_SUB, V_CHANGED, 8 },
    { "video: TRIANGLE changes picture", V_KEY, SDLK_TAB,      F_ASPECT, V_CHANGED, 6 },
    { "video: TRIANGLE again",           V_KEY, SDLK_TAB,      F_ASPECT, V_CHANGED, 6 },
    { "video: TRIANGLE back to FIT",     V_KEY, SDLK_TAB,      F_ASPECT, V_CHANGED, 8 },
    { "video: Cross pauses the film",    V_KEY, SDLK_RETURN,   F_VIDPAUSE, 1, 8 },
    { "video: Cross plays it again",     V_KEY, SDLK_RETURN,   F_VIDPAUSE, 0, 8 },
    { "video: Circle returns to Videos", V_KEY, SDLK_ESCAPE,   F_SCR, SCR_VIDEOS, 8 },
    { "video: the film is closed",       V_NONE, 0,            F_VIDI, -1, 4 },
    { "videos: Circle returns Home",     V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* the rail: into it, walk it, open a place */
    { "rail: Home has six places",       V_NONE, 0,            F_RAILZ, 6, 4 },
    { "rail: left leaves the card",      V_HAT, SDL_HAT_LEFT,  F_CARD, 0, 4 },
    { "rail: left enters the rail",      V_HAT, SDL_HAT_LEFT,  F_RAIL, 0, 4 },
    { "rail: down moves to Music",       V_HAT, SDL_HAT_DOWN,  F_RAIL, 1, 4 },
    { "rail: Cross opens Music",         V_KEY, SDLK_RETURN,   F_SCR, SCR_LIBRARY, 8 },
    { "rail: opening closes the rail",   V_NONE, 0,            F_RAIL, -1, 4 },
    { "rail: Library has six places",    V_NONE, 0,            F_RAILZ, 6, 4 },
    { "rail: left re-enters it",         V_HAT, SDL_HAT_LEFT,  F_RAIL, 1, 4 },
    { "rail: down reaches Videos",       V_HAT, SDL_HAT_DOWN,  F_SCR, SCR_LIBRARY, 4 },
    { "rail: Cross opens Videos",        V_KEY, SDLK_RETURN,   F_SCR, SCR_VIDEOS, 8 },
    /* the pointer: every place is a zone that opens */
    { "pointer: Music opens",            V_CLICK, C_(HIT_RAIL, 1), F_SCR, SCR_LIBRARY, 8 },
    { "pointer: Settings opens",         V_CLICK, C_(HIT_RAIL, 5), F_SCR, SCR_SETTINGS, 8 },
    { "pointer: Queue opens",            V_CLICK, C_(HIT_RAIL, 4), F_SCR, SCR_QUEUE, 8 },
    { "pointer: Pictures opens",         V_CLICK, C_(HIT_RAIL, 3), F_SCR, SCR_PICTURES, 8 },
    { "pointer: Home opens",             V_CLICK, C_(HIT_RAIL, 0), F_SCR, SCR_HOME, 8 },
    { "pointer: the Pictures card opens", V_CLICK, C_(HIT_HOME_CARD, 2), F_SCR, SCR_PICTURES, 8 },
    { "pointer: Circle returns Home",     V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "pointer: the OPEN prompt opens it", V_CLICK, C_(HIT_PROMPT, 0), F_SCR, SCR_PICTURES, 8 },
    { "pointer: Circle returns Home",     V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "queue: the rail opens Queue",      V_CLICK, C_(HIT_RAIL, 4), F_SCR, SCR_QUEUE, 8 },
    { "queue: SQUARE turns shuffle on",   V_KEY, SDLK_SPACE,    F_SHUFFLE, V_CHANGED, 8 },
    { "queue: TRIANGLE cycles repeat",    V_KEY, SDLK_TAB,      F_REPEAT, V_CHANGED, 8 },
    { "queue: TRIANGLE cycles again",     V_KEY, SDLK_TAB,      F_REPEAT, V_CHANGED, 8 },
    /* A third press, asserted exactly, because repeat has three states and the
     * walk's later rows read the play order: with repeat left on ONE the next
     * row replayed the track it was on and "next plays the next" failed while
     * the feature was behaving correctly. Ending the cycle on OFF makes the
     * state the following rows assume a fact this table proves, not a hope. */
    { "queue: TRIANGLE returns repeat to off", V_KEY, SDLK_TAB,  F_REPEAT, 0, 8 },
    { "queue: Circle returns Home",       V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* pictures: open, step, bar, slideshow */
    { "pictures: the rail opens Pictures", V_CLICK, C_(HIT_RAIL, 3), F_SCR, SCR_PICTURES, 8 },
    { "pictures: down picks a picture",   V_HAT, SDL_HAT_DOWN,  F_PICSEL, 1, 6 },
    { "pictures: Cross opens it",         V_KEY, SDLK_RETURN,   F_SCR, SCR_PICTURE, 8 },
    { "pictures: it is the picked file",  V_NONE, 0,            F_PICI, 1, 4 },
    { "pictures: right steps forward",    V_HAT, SDL_HAT_RIGHT, F_PICI, 2, 6 },
    { "pictures: L1 hides the bar",       V_KEY, SDLK_q,        F_BAR, 0, 6 },
    { "pictures: OPTIONS starts slides",  V_KEY, SDLK_o,        F_SLIDE, 1, 8 },
    { "pictures: it advanced by itself",  V_NONE, 0,            F_PICI, 0, 380 },
    { "pictures: Circle stops and leaves", V_KEY, SDLK_ESCAPE,  F_SCR, SCR_PICTURES, 8 },
    { "pictures: the slideshow is off",   V_NONE, 0,            F_SLIDE, 0, 4 },
    { "pictures: Circle returns Home",     V_KEY, SDLK_ESCAPE,  F_SCR, SCR_HOME, 8 },
    /* sources, rescan, the manual */
    { "home: SQUARE opens Sources",       V_KEY, SDLK_SPACE,    F_SCR, SCR_SOURCES, 8 },
    { "sources: TRIANGLE rescans",        V_KEY, SDLK_TAB,      F_SCAN, V_CHANGED, 10 },
    { "sources: Circle returns Home",     V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "help: L1 opens the manual",        V_KEY, SDLK_q,        F_SCR, SCR_HELP, 8 },
    { "help: L1 turns the page",          V_KEY, SDLK_q,        F_HELP, 1, 6 },
    { "help: R2 turns it back on",        V_KEY, SDLK_r,        F_HELP, 2, 6 },
    { "help: page 4",                     V_KEY, SDLK_q,        F_HELP, 3, 6 },
    { "help: back to page 1",             V_KEY, SDLK_q,        F_HELP, 0, 6 },
    { "help: Circle returns Home",        V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* the library and the player */
    { "library: the Music card opens it", V_CLICK, C_(HIT_HOME_CARD, 0), F_SCR, SCR_LIBRARY, 8 },
    { "library: down selects row 2",      V_HAT, SDL_HAT_DOWN,  F_SEL, 1, 6 },
    { "library: up selects row 1",        V_HAT, SDL_HAT_UP,    F_SEL, 0, 6 },
    { "pointer: a row click plays it",    V_CLICK, C_(HIT_ROW, 2), F_SCR, SCR_LIBRARY, 8 },
    { "pointer: it played row 3",         V_NONE, 0,            F_TRACK, 2, 4 },
    { "pointer: the list stayed",         V_NONE, 0,            F_SCR, SCR_LIBRARY, 4 },
    { "library: up selects row 2",        V_HAT, SDL_HAT_UP,    F_SEL, 1, 6 },
    { "library: up selects row 1",        V_HAT, SDL_HAT_UP,    F_SEL, 0, 6 },
    { "library: Cross plays row 1",       V_KEY, SDLK_RETURN,   F_SCR, SCR_LIBRARY, 8 },
    /* The press is proven by the track it chose, not by the screen alone: this
     * row adds no input, so it cannot disturb the walk that comes after it. */
    { "library: Cross chose row 1",       V_NONE, 0,            F_TRACK, 0, 4 },
    { "now: Triangle opens the look",     V_KEY, SDLK_TAB,      F_SCR, SCR_NOW, 8 },
    { "now: the playing track is 1",      V_NONE, 0,            F_TRACK, 0, 4 },
    { "now: Cross pauses",                V_KEY, SDLK_RETURN,   F_PAUSED, 1, 8 },
    { "now: Cross resumes",               V_KEY, SDLK_RETURN,   F_PAUSED, 0, 8 },
    /* shuffle was switched on above and repeat is off, which this row states
     * before relying on it: next is whatever the shuffled order says (it must
     * move), and previous must come back to the track we left. */
    { "now: shuffle is still on",         V_NONE, 0,            F_SHUFFLE, 1, 2 },
    { "now: TRIANGLE plays the next",     V_KEY, SDLK_TAB,      F_TRACK, V_CHANGED, 8 },
    { "now: L2 plays the previous",       V_KEY, SDLK_l,        F_TRACK, 0, 8 },
    { "now: Circle returns to Music",     V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    { "search: L1 opens it",              V_KEY, SDLK_q,        F_SCR, SCR_SEARCH, 8 },
    { "search: R1 moves to the rows",     V_KEY, SDLK_e,        F_FOCUS, 1, 6 },
    { "search: Circle returns to Music",  V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    { "mute: the pad's L3 mutes",         V_KEY, SDLK_m,        F_MUTED, V_CHANGED, 6 },
    { "mute: L3 unmutes",                 V_KEY, SDLK_m,        F_MUTED, V_CHANGED, 6 },
    { "music: R1 opens Settings",         V_KEY, SDLK_e,        F_SCR, SCR_SETTINGS, 8 },
    /* Settings is a list the pad changes, row by row */
    { "settings: starts on Repeat",       V_NONE, 0,            F_SETT, 0, 4 },
    { "settings: down moves to Shuffle",  V_HAT, SDL_HAT_DOWN,  F_SETT, 1, 6 },
    { "settings: Cross changes Shuffle",  V_KEY, SDLK_RETURN,   F_SHUFFLE, V_CHANGED, 8 },
    { "settings: down moves to Volume",   V_HAT, SDL_HAT_DOWN,  F_SETT, 2, 6 },
    { "settings: down moves to RGB",      V_HAT, SDL_HAT_DOWN,  F_SETT, 3, 6 },
    { "settings: RGB cycles on",          V_KEY, SDLK_RETURN,   F_RGB, V_CHANGED, 8 },
    { "settings: and again",              V_KEY, SDLK_RETURN,   F_RGB, V_CHANGED, 8 },
    { "settings: down moves to Colour",   V_HAT, SDL_HAT_DOWN,  F_SETT, 4, 6 },
    { "settings: Cross opens the wheel",  V_KEY, SDLK_RETURN,   F_COLOUR, 1, 8 },
    { "settings: Circle cancels it",      V_KEY, SDLK_ESCAPE,   F_COLOUR, 0, 8 },
    { "settings: up wraps to RGB",        V_HAT, SDL_HAT_UP,    F_SETT, 3, 6 },
    { "settings: up wraps to Volume",     V_HAT, SDL_HAT_UP,    F_SETT, 2, 6 },
    { "settings: up wraps to Shuffle",    V_HAT, SDL_HAT_UP,    F_SETT, 1, 6 },
    { "settings: up wraps to Repeat",     V_HAT, SDL_HAT_UP,    F_SETT, 0, 6 },
    { "settings: Cross changes Repeat",   V_KEY, SDLK_RETURN,   F_REPEAT, V_CHANGED, 8 },
    /* The Look row was a label with nothing behind it. These press it, then
     * walk the whole register: every one of the twenty-two looks is rendered
     * once inside the app, and the wrap back to PULSE proves the cycle ends. */
    { "settings: click the Look row",   V_CLICK, C_(HIT_ROW, 5), F_LOOK, 1, 8 },
    { "settings: Cross shows SPECTRUM",   V_KEY, SDLK_RETURN,   F_LOOK, 2, 8 },
    { "settings: Cross shows RADIAL",     V_KEY, SDLK_RETURN,   F_LOOK, 3, 8 },
    { "settings: Cross shows WAVEFORM",   V_KEY, SDLK_RETURN,   F_LOOK, 4, 8 },
    { "settings: Cross shows MIRROR",     V_KEY, SDLK_RETURN,   F_LOOK, 5, 8 },
    { "settings: Cross shows BLOCKS",     V_KEY, SDLK_RETURN,   F_LOOK, 6, 8 },
    { "settings: Cross shows SCOPE",      V_KEY, SDLK_RETURN,   F_LOOK, 7, 8 },
    { "settings: Cross shows ORBIT",      V_KEY, SDLK_RETURN,   F_LOOK, 8, 8 },
    { "settings: Cross shows LIQUID",     V_KEY, SDLK_RETURN,   F_LOOK, 9, 8 },
    { "settings: Cross shows NEON",       V_KEY, SDLK_RETURN,   F_LOOK, 10, 8 },
    { "settings: Cross shows FLAG",       V_KEY, SDLK_RETURN,   F_LOOK, 11, 8 },
    { "settings: Cross shows DANCE",      V_KEY, SDLK_RETURN,   F_LOOK, 12, 8 },
    { "settings: Cross shows WORM",       V_KEY, SDLK_RETURN,   F_LOOK, 13, 8 },
    { "settings: Cross shows WINDMILL",   V_KEY, SDLK_RETURN,   F_LOOK, 14, 8 },
    { "settings: Cross shows DANCE 2",    V_KEY, SDLK_RETURN,   F_LOOK, 15, 8 },
    { "settings: Cross shows DANCE 3",    V_KEY, SDLK_RETURN,   F_LOOK, 16, 8 },
    { "settings: Cross shows RAVE DJ",    V_KEY, SDLK_RETURN,   F_LOOK, 17, 8 },
    { "settings: Cross shows AURORA",     V_KEY, SDLK_RETURN,   F_LOOK, 18, 8 },
    { "settings: Cross shows RAIN",       V_KEY, SDLK_RETURN,   F_LOOK, 19, 8 },
    { "settings: Cross shows SOLAR",      V_KEY, SDLK_RETURN,   F_LOOK, 20, 8 },
    { "settings: Cross shows CIRCUIT",    V_KEY, SDLK_RETURN,   F_LOOK, 21, 8 },
    { "settings: Cross shows PULSE",      V_KEY, SDLK_RETURN,   F_LOOK, 0, 8 },
    { "settings: Cross shows SPECTRUM",   V_KEY, SDLK_RETURN,   F_LOOK, 1, 8 },
    /* The two equaliser rows: the filter had been compiled in from the start
     * and never reached a sample, so both the switch and the curve are pressed
     * here, and the engine itself is measured further down the table. */
    { "settings: click the Equaliser row", V_CLICK, C_(HIT_ROW, 6), F_SETT, 6, 8 },
    { "settings: Cross turns the EQ on",   V_KEY, SDLK_RETURN,   F_EQ, V_CHANGED, 8 },
    { "settings: click the EQ preset row", V_CLICK, C_(HIT_ROW, 7), F_SETT, 7, 8 },
    { "settings: Cross changes the preset", V_KEY, SDLK_RETURN,  F_EQP, V_CHANGED, 8 },
    { "settings: Triangle opens Style",   V_KEY, SDLK_TAB,      F_SCR, SCR_STYLE, 8 },
    { "style: the editor is on Theme",    V_NONE, 0,            F_CAT, 0, 4 },
    { "style: R1 moves to stickers",      V_KEY, SDLK_e,        F_CAT, 1, 6 },
    { "style: down selects sticker 2",    V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 6 },
    { "style: Cross opens the gallery",   V_KEY, SDLK_RETURN,   F_SCR, SCR_DECOR, 8 },
    { "style: right picks a shape",       V_HAT, SDL_HAT_RIGHT, F_DECSEL, V_CHANGED, 6 },
    { "style: Circle returns to editor",  V_KEY, SDLK_ESCAPE,   F_SCR, SCR_STYLE, 8 },
    { "style: L1 returns to the room",    V_KEY, SDLK_q,        F_CAT, 0, 6 },
    { "style: down selects Colour",       V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 6 },
    { "wheel: Cross opens it",            V_KEY, SDLK_RETURN,   F_COLOUR, 1, 8 },
    { "wheel: right turns the hue",       V_HAT, SDL_HAT_RIGHT, F_HUE, V_CHANGED, 6 },
    { "wheel: down lowers saturation",    V_HAT, SDL_HAT_DOWN,  F_SAT, V_CHANGED, 6 },
    { "wheel: up raises it again",        V_HAT, SDL_HAT_UP,    F_SAT, V_CHANGED, 6 },
    { "wheel: Cross keeps the colour",    V_KEY, SDLK_RETURN,   F_COLOUR, 0, 8 },
    { "style: R1 to stickers, R1 to presets", V_KEY, SDLK_e,    F_CAT, 1, 6 },
    { "style: the presets page",          V_KEY, SDLK_e,        F_CAT, 2, 6 },
    { "presets: Cross opens the library", V_KEY, SDLK_RETURN,   F_SCR, SCR_PRESETS, 8 },
    { "presets: R1 pages forward",        V_KEY, SDLK_e,        F_PRESET, V_CHANGED, 6 },
    { "presets: Cross applies one",       V_KEY, SDLK_RETURN,   F_SCR, SCR_STYLE, 8 },
    { "style: Circle returns to Settings", V_KEY, SDLK_ESCAPE,  F_SCR, SCR_SETTINGS, 8 },
    /* the wheel: its two preset keys, then keep */
    { "wheel: click Colour opens it",     V_CLICK, C_(HIT_ROW, 4), F_COLOUR, 1, 8 },
    { "wheel: L1 shifts the pick",        V_KEY, SDLK_q,        F_HUE, V_CHANGED, 6 },
    { "wheel: R1 shifts it back",         V_KEY, SDLK_e,        F_HUE, V_CHANGED, 6 },
    { "wheel: Cross keeps it",            V_KEY, SDLK_RETURN,   F_COLOUR, 0, 8 },
    /* volume: a step each way, on its own row */
    { "settings: click Volume row",       V_CLICK, C_(HIT_ROW, 2), F_SETT, 2, 8 },
    { "settings: Cross raises volume",    V_KEY, SDLK_RETURN,   F_VOL, V_UP, 8 },
    { "settings: Square lowers it",       V_KEY, SDLK_SPACE,    F_VOL, V_DOWN, 8 },
    /* the editor: all six categories, every value, every reset */
    { "style: Triangle opens the editor", V_KEY, SDLK_TAB,      F_SCR, SCR_STYLE, 8 },
    { "style: R1 reaches stickers",       V_KEY, SDLK_e,        F_CAT, 1, 6 },
    { "style: R1 reaches presets",        V_KEY, SDLK_e,        F_CAT, 2, 6 },
    { "style: R1 reaches builds",         V_KEY, SDLK_e,        F_CAT, 3, 6 },
    { "style: R1 reaches layout",         V_KEY, SDLK_e,        F_CAT, 4, 6 },
    { "style: R1 reaches reset",          V_KEY, SDLK_e,        F_CAT, 5, 6 },
    { "style: R1 wraps to theme",         V_KEY, SDLK_e,        F_CAT, 0, 6 },
    { "style: right changes the room",    V_HAT, SDL_HAT_RIGHT, F_ROOM, V_CHANGED, 8 },
    { "style: down to hue",               V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 6 },
    { "style: right turns the hue",       V_HAT, SDL_HAT_RIGHT, F_THEME_HUE, V_CHANGED, 6 },
    { "style: down to the cycle",         V_HAT, SDL_HAT_DOWN,  F_ROW, 2, 6 },
    { "style: right changes the cycle",   V_HAT, SDL_HAT_RIGHT, F_RGB, V_CHANGED, 6 },
    { "style: down to Apply to",          V_HAT, SDL_HAT_DOWN,  F_ROW, 3, 6 },
    { "style: right flips the scope",     V_HAT, SDL_HAT_RIGHT, F_SCOPE, V_CHANGED, 8 },
    { "style: Square resets the row",     V_KEY, SDLK_SPACE,    F_MSG, 1, 6 },
    { "style: Triangle resets the page",  V_KEY, SDLK_TAB,      F_MSG, 1, 8 },
    { "style: L2 undoes it",              V_KEY, SDLK_l,        F_MSG, 1, 8 },
    /* the gallery and its packs */
    { "style: R1 to stickers",            V_KEY, SDLK_e,        F_CAT, 1, 6 },
    { "style: down to sticker 2",         V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 6 },
    { "gallery: Cross opens it",          V_KEY, SDLK_RETURN,   F_SCR, SCR_DECOR, 8 },
    { "gallery: R1 changes the pack",     V_KEY, SDLK_e,        F_PACK, V_CHANGED, 6 },
    { "gallery: L1 changes it back",      V_KEY, SDLK_q,        F_PACK, V_CHANGED, 6 },
    { "gallery: Circle returns",          V_KEY, SDLK_ESCAPE,   F_SCR, SCR_STYLE, 8 },
    /* presets apply, layout changes the pointer */
    { "style: L1 to theme",               V_KEY, SDLK_q,        F_CAT, 0, 6 },
    { "style: R1 to stickers",            V_KEY, SDLK_e,        F_CAT, 1, 6 },
    { "style: R1 to presets",             V_KEY, SDLK_e,        F_CAT, 2, 6 },
    { "presets: Cross opens them",        V_KEY, SDLK_RETURN,   F_SCR, SCR_PRESETS, 8 },
    { "presets: R1 pages forward",        V_KEY, SDLK_e,        F_PRESET, V_CHANGED, 6 },
    { "presets: Cross applies one",       V_KEY, SDLK_RETURN,   F_SCR, SCR_STYLE, 8 },
    { "style: R1 to builds",              V_KEY, SDLK_e,        F_CAT, 3, 6 },
    { "style: R1 to layout",              V_KEY, SDLK_e,        F_CAT, 4, 6 },
    { "style: down to button 1",          V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 4 },
    { "style: down to button 2",          V_HAT, SDL_HAT_DOWN,  F_ROW, 2, 4 },
    { "style: down to button 3",          V_HAT, SDL_HAT_DOWN,  F_ROW, 3, 4 },
    { "style: down to button 4",          V_HAT, SDL_HAT_DOWN,  F_ROW, 4, 4 },
    { "style: down to the pointer",       V_HAT, SDL_HAT_DOWN,  F_ROW, 5, 6 },
    { "style: right changes the pointer", V_HAT, SDL_HAT_RIGHT, F_CURSOR, V_CHANGED, 6 },
    { "style: Circle returns to Settings", V_KEY, SDLK_ESCAPE,  F_SCR, SCR_SETTINGS, 8 },
    /* now-playing: seek both ways */
    { "music: the rail opens Music",      V_CLICK, C_(HIT_RAIL, 1), F_SCR, SCR_LIBRARY, 8 },
    { "library: Cross plays",             V_KEY, SDLK_RETURN,   F_SCR, SCR_LIBRARY, 8 },
    { "now: Triangle opens the look",     V_KEY, SDLK_TAB,      F_SCR, SCR_NOW, 8 },
    { "now: right seeks forward",         V_HAT, SDL_HAT_RIGHT, F_POS, V_UP, 6 },
    { "now: left seeks back",             V_HAT, SDL_HAT_LEFT,  F_POS, V_DOWN, 6 },
    { "now: Circle returns",              V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    /* search: type, delete, clear */
    { "search: L1 opens it",              V_KEY, SDLK_q,        F_SCR, SCR_SEARCH, 8 },
    { "search: R1 back to the keys",      V_KEY, SDLK_e,        F_FOCUS, 0, 6 },
    { "search: Cross types a letter",     V_KEY, SDLK_RETURN,   F_QLEN, 1, 6 },
    { "search: Cross types a second",     V_KEY, SDLK_RETURN,   F_QLEN, 2, 6 },
    { "search: Triangle deletes one",     V_KEY, SDLK_TAB,      F_QLEN, 1, 6 },
    { "search: Square clears them all",   V_KEY, SDLK_SPACE,    F_QLEN, 0, 6 },
    { "search: Circle returns",           V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    /* the queue's rows */
    { "queue: OPTIONS opens it",          V_KEY, SDLK_o,        F_SCR, SCR_QUEUE, 8 },
    { "queue: down selects a row",        V_HAT, SDL_HAT_DOWN,  F_SEL, V_CHANGED, 6 },
    { "queue: OPTIONS returns Home",      V_KEY, SDLK_o,        F_SCR, SCR_HOME, 8 },
    /* a film: all three picture modes, subtitles both ways */
    { "videos: the rail opens Videos",    V_CLICK, C_(HIT_RAIL, 2), F_SCR, SCR_VIDEOS, 8 },
    { "videos: Cross opens the film",     V_KEY, SDLK_RETURN,   F_SCR, SCR_VIDEO, 8 },
    { "video: TRIANGLE to FILL",          V_KEY, SDLK_TAB,      F_ASPECT, 1, 6 },
    { "video: TRIANGLE to STRETCH",       V_KEY, SDLK_TAB,      F_ASPECT, 2, 6 },
    { "video: TRIANGLE back to FIT",      V_KEY, SDLK_TAB,      F_ASPECT, 0, 6 },
    { "video: SQUARE toggles subtitles",  V_KEY, SDLK_SPACE,    F_SUB, V_CHANGED, 6 },
    { "video: SQUARE toggles back",       V_KEY, SDLK_SPACE,    F_SUB, V_CHANGED, 6 },
    { "video: Circle returns",            V_KEY, SDLK_ESCAPE,   F_SCR, SCR_VIDEOS, 8 },
    { "videos: Circle returns Home",      V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* pictures: manual steps, the bar, the slideshow both ways */
    { "pictures: the rail opens Pictures", V_CLICK, C_(HIT_RAIL, 3), F_SCR, SCR_PICTURES, 8 },
    { "pictures: Cross opens one",        V_KEY, SDLK_RETURN,   F_SCR, SCR_PICTURE, 8 },
    { "picture: right steps forward",     V_HAT, SDL_HAT_RIGHT, F_PICI, V_CHANGED, 6 },
    { "picture: left steps back",         V_HAT, SDL_HAT_LEFT,  F_PICI, V_CHANGED, 6 },
    { "picture: L1 hides the bar",        V_KEY, SDLK_q,        F_BAR, 0, 6 },
    { "picture: L1 shows it again",       V_KEY, SDLK_q,        F_BAR, 1, 6 },
    { "picture: OPTIONS starts slides",   V_KEY, SDLK_o,        F_SLIDE, 1, 6 },
    { "picture: OPTIONS stops it",        V_KEY, SDLK_o,        F_SLIDE, 0, 6 },
    { "picture: Circle returns",          V_KEY, SDLK_ESCAPE,   F_SCR, SCR_PICTURES, 8 },
    { "pictures: Circle returns Home",    V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* the manual: four pages and round again */
    { "help: L1 opens it",                V_KEY, SDLK_q,        F_SCR, SCR_HELP, 8 },
    { "help: page 2",                     V_KEY, SDLK_q,        F_HELP, 1, 6 },
    { "help: page 3",                     V_KEY, SDLK_q,        F_HELP, 2, 6 },
    { "help: page 4",                     V_KEY, SDLK_q,        F_HELP, 3, 6 },
    { "help: wraps to page 1",            V_KEY, SDLK_q,        F_HELP, 0, 6 },
    { "help: Circle returns Home",        V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* the mouse on the other lists, and the queue from two doors */
    { "videos: a click opens the list",   V_CLICK, C_(HIT_RAIL, 2), F_SCR, SCR_VIDEOS, 8 },
    { "videos: clicking a row opens it",  V_CLICK, C_(HIT_ROW, 0), F_SCR, SCR_VIDEO, 8 },
    { "video: Circle returns",            V_KEY, SDLK_ESCAPE,   F_SCR, SCR_VIDEOS, 8 },
    { "videos: Circle returns Home",      V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "queue: OPTIONS opens it",          V_KEY, SDLK_o,        F_SCR, SCR_QUEUE, 8 },
    { "queue: clicking a row plays it",   V_CLICK, C_(HIT_ROW, 1), F_SCR, SCR_QUEUE, 8 },
    { "queue: it played row 2",           V_NONE, 0,            F_TRACK, 1, 4 },
    /* A press that lands changes something: Square on this screen is shuffle,
     * and the list staying is the second half of the claim, not the whole one. */
    { "queue: the list stayed",           V_NONE, 0,            F_SCR, SCR_QUEUE, 4 },
    { "queue: OPTIONS returns Home",      V_KEY, SDLK_o,        F_SCR, SCR_HOME, 8 },
    { "settings: OPTIONS opens Queue",    V_CLICK, C_(HIT_RAIL, 5), F_SCR, SCR_SETTINGS, 8 },
    { "settings: and OPTIONS reaches it", V_KEY, SDLK_o,        F_SCR, SCR_QUEUE, 8 },
    { "queue: OPTIONS returns Home",      V_KEY, SDLK_o,        F_SCR, SCR_HOME, 8 },
    /* Music: Triangle opens Now, Square plays the previous and rescans */
    { "music: the rail opens Music",      V_CLICK, C_(HIT_RAIL, 1), F_SCR, SCR_LIBRARY, 8 },
    { "library: Triangle opens Now",      V_KEY, SDLK_TAB,      F_SCR, SCR_NOW, 8 },
    { "now: Square plays the previous",   V_KEY, SDLK_SPACE,    F_TRACK, V_CHANGED, 8 },
    { "now: Circle returns",              V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    { "library: Square rescans",          V_KEY, SDLK_SPACE,    F_SCAN, V_CHANGED, 10 },
    { "library: R2 pages down",           V_KEY, SDLK_r,        F_TOP, V_UP, 6 },
    { "library: L2 pages back up",        V_KEY, SDLK_l,        F_TOP, V_DOWN, 6 },
    /* search: pick a result and play it */
    { "search: L1 opens it",              V_KEY, SDLK_q,        F_SCR, SCR_SEARCH, 8 },
    { "search: R1 to the rows",           V_KEY, SDLK_e,        F_FOCUS, 1, 6 },
    /* The press that plays has to move the track: the old row asserted the
     * screen alone, so a dropped press looked exactly like a played result. */
    { "search: Cross plays the result",   V_KEY, SDLK_RETURN,   F_SCR, SCR_SEARCH, 8 },
    { "search: results stay on screen",    V_NONE, 0,            F_SCR, SCR_SEARCH, 4 },
    { "search: Circle returns",           V_KEY, SDLK_ESCAPE,   F_SCR, SCR_LIBRARY, 8 },
    /* editor: a saved build, the whole reset, a remap, the pointer size */
    { "settings: the rail opens it",      V_CLICK, C_(HIT_RAIL, 5), F_SCR, SCR_SETTINGS, 8 },
    { "style: Triangle opens it",         V_KEY, SDLK_TAB,      F_SCR, SCR_STYLE, 8 },
    { "style: R1 to stickers",            V_KEY, SDLK_e,        F_CAT, 1, 4 },
    { "style: R1 to presets",             V_KEY, SDLK_e,        F_CAT, 2, 4 },
    { "style: R1 to builds",              V_KEY, SDLK_e,        F_CAT, 3, 6 },
    { "builds: Cross saves one",          V_KEY, SDLK_RETURN,   F_MSG, 1, 8 },
    { "style: R1 to layout",              V_KEY, SDLK_e,        F_CAT, 4, 6 },
    { "layout: down to button 1",         V_HAT, SDL_HAT_DOWN,  F_ROW, 1, 4 },
    { "layout: right remaps Open",        V_HAT, SDL_HAT_RIGHT, F_BTN, V_CHANGED, 6 },
    { "layout: left puts it back",        V_HAT, SDL_HAT_LEFT,  F_BTN, V_CHANGED, 6 },
    { "layout: down to pointer style",    V_HAT, SDL_HAT_DOWN,  F_ROW, 2, 4 },
    { "layout: down to button 3",         V_HAT, SDL_HAT_DOWN,  F_ROW, 3, 4 },
    { "layout: down to button 4",         V_HAT, SDL_HAT_DOWN,  F_ROW, 4, 4 },
    { "layout: down to pointer",          V_HAT, SDL_HAT_DOWN,  F_ROW, 5, 4 },
    { "layout: down to the pointer size", V_HAT, SDL_HAT_DOWN,  F_ROW, 6, 6 },
    { "layout: right resizes it",         V_HAT, SDL_HAT_RIGHT, F_CURSIZE, V_CHANGED, 6 },
    { "style: R1 to reset",               V_KEY, SDLK_e,        F_CAT, 5, 6 },
    { "reset: Cross resets everything",   V_KEY, SDLK_RETURN,   F_MSG, 1, 8 },
    { "reset: L2 undoes it",              V_KEY, SDLK_l,        F_MSG, 1, 8 },
    /* gallery: touchpad picks, Cross places, Square clears */
    { "style: R1 wraps to theme",         V_KEY, SDLK_e,        F_CAT, 0, 4 },
    { "style: R1 to stickers",            V_KEY, SDLK_e,        F_CAT, 1, 6 },
    { "gallery: Cross opens it",          V_KEY, SDLK_RETURN,   F_SCR, SCR_DECOR, 8 },
    { "gallery: touchpad picks a shape",  V_KEY, SDLK_s,        F_DECSEL, V_CHANGED, 6 },
    { "gallery: Cross places it",         V_KEY, SDLK_RETURN,   F_MSG, 1, 8 },
    { "gallery: Square clears the layer", V_KEY, SDLK_SPACE,    F_SHAPE, -1, 8 },
    { "gallery: L2 undoes the clear",     V_KEY, SDLK_l,        F_SHAPE, V_CHANGED, 8 },
    { "gallery: Circle returns",          V_KEY, SDLK_ESCAPE,   F_SCR, SCR_STYLE, 8 },
    { "style: Circle to Settings",        V_KEY, SDLK_ESCAPE,   F_SCR, SCR_SETTINGS, 8 },
    { "settings: Circle to Home",         V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    /* a setting survives the file: save, wipe, load */
    { "config: save, wipe and reload",    V_RT, 0,              F_CFG_RGB, 2, 12 },
    /* The equaliser and [last]: one is a filter that had never touched a
     * sample, the other a spec row that claimed a feature this tree did not
     * have. Both are measured here rather than named. */
    { "eq: 1 kHz tone changes under a preset", V_EQT, 0,         F_EQTEST, 1, 6 },
    { "resume: [last] survives save and reload", V_LAST, 0,      F_RESUME, 1, 8 },
    { "resume: Cross carries on to Now",  V_KEY, SDLK_RETURN,   F_SCR, SCR_NOW, 10 },
    { "resume: from the saved position",  V_NONE, 0,            F_LASTPOS, 1, 4 },
    { "resume: a track that is gone is ignored", V_LASTB, 0,    F_RESUME, 0, 8 },
    { "resume: Home still renders",       V_NONE, 0,            F_SCR, SCR_HOME, 4 },
    /* Circle never quits: five presses on Home leave the app running */
    { "back: Circle returns Home",        V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "back: Circle on Home stays Home",  V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 6 },
    { "back: and again",                  V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 6 },
    { "back: and again",                  V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 6 },
    { "back: the app is still running",   V_KEY, SDLK_ESCAPE,   F_SCR, SCR_HOME, 8 },
    { "verify: the run reached the end",  V_NONE, 0,            F_SCR, SCR_HOME, 2 }
};

static void host_verify(int frame)
{
    static int started, i, due, pass, fail, phase, settle;
    static int pre[64];

    if (!getenv("R168_VERIFY"))
        return;
    if (!started) {
        if (s_scanning || s_all_n == 0) {
            if (frame > 3000) {
                app_log("verify: FAIL the library never finished scanning");
                g_verify_fail = 1;
                g_verify_done = 1;
            }
            return;
        }
        started = 1;
        /* A deterministic fixture: the walk starts as a first run does. Quitting
         * writes [last], so without this the next run would open on a Continue
         * card and the first Cross would resume instead of opening Music - the
         * feature working, but not what row 1 of this table asserts. The resume
         * rows set their own [last] later, so this costs no coverage. */
        cfg.last.track[0] = '\0';
        cfg.last.track_pos = 0.0;
        cfg_save();
        s_resume = 0;
        /* Shuffle and repeat persist in config.ini, so a run that ended with
         * them on handed the next run a different starting state and a
         * different play order: three consecutive runs on one unchanged tree
         * gave 291/0, 289/2 and 288/3, and the rows that moved were exactly
         * the ones that read the order (queue row 2, next, previous). The walk
         * starts from OFF, which is what a first run sees. */
        s_shuffle = 0;
        s_repeat = 0;
        order_build();
        /* One fixed shuffle seed for the desk run, so a row that follows
         * playback through the order is repeatable. The console build keeps
         * the unseeded shuffle, because there the order must be genuinely
         * random; this seed is compiled only into the host build and only when
         * the verify walk is switched on. */
        srand(0x1830);
        due = frame + 30;      /* let the first track open and settle */
        app_log("verify: %d tracks, %d videos, %d pictures; starting",
                s_tr_n, s_vid_n, s_pic_n);
    }
    if (i >= V_STEPS(kVerify)) {
        app_log("verify: %d passed, %d failed", pass, fail);
        printf("verify: %d passed, %d failed\n", pass, fail);
        g_verify_fail = fail > 0;
        g_verify_done = 1;
        return;
    }
    {
        const VStep *s = &kVerify[i];

        if (phase == 0) {
            /* press first, judge the state the press leaves behind */
            if (frame < due)
                return;
            if (s->field != F_N && s->field < 64)
                pre[s->field] = v_val(s->field);
            v_press(s->act, s->arg);
            settle = frame + (s->gap > 0 ? s->gap : 8);
            phase = 1;
            return;
        }
        if (frame < settle)
            return;
        {
            int now = v_val(s->field);
            int ok;

            if (s->field == F_N)
                ok = 1;
            else if (s->want == V_CHANGED)
                ok = now != pre[s->field];
            else if (s->want == V_UP)
                ok = now > pre[s->field];
            else if (s->want == V_DOWN)
                ok = now < pre[s->field];
            else if (s->want == V_SAME)
                ok = now == pre[s->field];
            else
                ok = now == s->want;
            if (ok)
                pass++;
            else
                fail++;
            app_log("verify: %s  %s (want %d, have %d)",
                    ok ? "PASS" : "FAIL", s->name, s->want, now);
            if (!ok)
                printf("verify: FAIL %s (want %d, have %d)\n", s->name,
                       s->want, now);
            i++;
            phase = 0;
            due = frame + 2;
        }
    }
}
#endif

/* ---- main ---------------------------------------------------------------- */

/* True while a scripted host run is driving the app. Only the frame-sampling
 * window depends on it; nothing a person sees on the console does. */
static int scripted_by_env(void)
{
    return getenv("R168_KEYS") != NULL || getenv("R168_VERIFY") != NULL;
}

int main(int argc, char **argv)
{
    SDL_Window   *win;
    SDL_Renderer *ren;
    SDL_Texture  *tex = NULL;
    SDL_Texture  *look_tex = NULL;
    SDL_Texture  *vid_tex = NULL;
    int           vid_w = 0, vid_h = 0, vid_serial = -1;
    int           lw = 0, lh = 0;
    Canvas        cv;
    Gfx           g;
    Model         model;
    uint32_t     *px;
    int           out_w = 1920, out_h = 1080;
    int           running = 1;
    int           started = 0;
    int           osd = 1;
    int           last_hat = 0;
    double        stat_t0 = now_ms();
    double        sum = 0.0, worst = 0.0;
    int           nframes = 0;
    double        hist[600];
    int           nh = 0;
    uint32_t      s_hash = 0;
    int           drawn = 0, redraw = 1;

    (void)argc;
    (void)argv;

    s_t0 = now_ms();
    mkdir(APP_DIR, 0777);
    s_log = fopen(APP_LOG, "w");
    if (!s_log) {
        /* A title that refuses to start because it cannot write a log is a bug
         * in the title, and it is the exact failure this tree shipped: the
         * console showed no picture, wrote no log and exited with 1, because
         * `mkdir` or `fopen` on `APP_DIR` failed and main() returned before a
         * window existed (owner's console run, 2026-12-02). The fallbacks are
         * the paths other packages in this tree have already written to on
         * this console; if none works the app runs with logging off rather
         * than not at all. */
        static const char *const alt[] = {
            "/data/PS4MediaPlayer/player.log",
            "/data/ultimate-ps4-media-player/player.log",
            "/data/player.log",
            NULL
        };
        int i;

        mkdir("/data/PS4MediaPlayer", 0777);
        mkdir("/data/ultimate-ps4-media-player", 0777);
        for (i = 0; alt[i] && !s_log; i++) {
            s_log = fopen(alt[i], "w");
            if (s_log)
                s_log_path = alt[i];
        }
        fprintf(stderr, "player: %s unwritable, log %s\n", APP_LOG,
                s_log ? s_log_path : "off");
    }
    if (s_log)
        setvbuf(s_log, NULL, _IONBF, 0);

    app_log("PS4 Media Player main entered (build %s, %s %s)", BUILD_ID,
            BUILD_DATE, BUILD_TIME);
    app_log("log: %s   list: %s", s_log_path, APP_TRACKS);
#ifndef APP_HOST
    s_neo = (int)sceKernelIsNeoMode();
    app_log("console neo=%d", s_neo);
    /* A compatibility row needs the firmware it was produced on, and this is
     * the only place the console will say it. A spoofed system reports a
     * different string, so the row records the log line, not a guess. */
    {
        OrbisKernelSwVersion sw;
        int32_t              frc;

        memset(&sw, 0, sizeof(sw));
        sw.Size = sizeof(sw);
        frc = sceKernelGetSystemSwVersion(&sw);
        if (frc == 0) {
            sw.VersionString[sizeof(sw.VersionString) - 1] = '\0';
            snprintf(s_fw, sizeof(s_fw), "%s", sw.VersionString);
            app_log("compat: firmware %s (0x%08X)",
                    sw.VersionString, (unsigned)sw.Version);
        } else {
            app_log("compat: firmware unavailable (0x%08X)", (unsigned)frc);
        }
    }
#endif

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        app_log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }
    s_joy = SDL_JoystickOpen(0);
#ifndef APP_HOST
    /* the decoder's module and entry points, asked for before any video call */
    compat_probe();
#endif
    app_log("SDL_Init ok (video=%s, joystick=%s)", SDL_GetCurrentVideoDriver(),
            s_joy ? SDL_JoystickName(s_joy) : "none");

    win = SDL_CreateWindow("Ultimate PS4 Media Player", SDL_WINDOWPOS_CENTERED,
                           SDL_WINDOWPOS_CENTERED, 1920, 1080, 0);
    if (!win) {
        app_log("window failed: %s", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
    if (!ren) {
        app_log("accelerated renderer failed (%s); software", SDL_GetError());
        ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!ren) {
        app_log("renderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }
    {
        SDL_RendererInfo ri;
        SDL_DisplayMode  dm;

        if (SDL_GetRendererInfo(ren, &ri) == 0 && ri.name)
            app_log("renderer '%s'", ri.name);
        SDL_GetRendererOutputSize(ren, &out_w, &out_h);
        if (SDL_GetCurrentDisplayMode(0, &dm) == 0)
            app_log("output=%dx%d display=%dx%d@%d", out_w, out_h, dm.w, dm.h,
                   dm.refresh_rate);
    }
    if (out_w <= 0 || out_h <= 0) {
        out_w = 1920;
        out_h = 1080;
    }

    px = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)out_w * (size_t)out_h);
    if (!px) {
        app_log("no memory for a %dx%d canvas", out_w, out_h);
        return 1;
    }
    /* The canvas is opaque on every menu screen (RGB() always sets alpha 255),
     * so it is copied, not blended. A blended 1080p blit is a per-pixel alpha
     * multiply over two million pixels, and the software renderer defers it all
     * into SDL_RenderPresent - that deferral is what the v160 log showed as a
     * 250 ms frame. The blend mode is set per screen below: the Now screen's
     * canvas is transparent so its overlay composites over the look. */
    tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_STREAMING, out_w, out_h);
    if (tex)
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
    else
        app_log("texture failed: %s", SDL_GetError());

    /* The look is drawn at a third of the canvas and scaled by the renderer:
     * the glow survives the scale, and a full-screen software upscale - 44 ms
     * of a frame on the host - never happens on the console. */
    lw = out_w / 3;
    lh = out_h / 3;
    if (lw < 16 || lh < 16) {
        lw = out_w;
        lh = out_h;
    }
    look_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, lw, lh);
    if (look_tex)
        SDL_SetTextureBlendMode(look_tex, SDL_BLENDMODE_NONE);
    else
        app_log("look texture failed: %s", SDL_GetError());

    cv_init(&cv, px, out_w, out_h);
    g.tiny = &fnt_tiny;
    g.body = &fnt_body;
    g.disp = &fnt_display;
    g.s    = (float)out_w / 1920.0f;
    g.build_id = BUILD_ID;
    g.log_path = s_log_path;

#ifdef APP_HOST
    if (getenv("R168_SELFTEST"))
        order_selftest();
#endif
    memset(&model, 0, sizeof(model));
    /* Read the settings file, not only its defaults. The rebuild had been
     * calling cfg_ready() alone, so config.ini was written at exit and never
     * read at start: volume, mute, shuffle, repeat and the picture mode went
     * back to their defaults on every launch and nothing said so. cfg_load()
     * also creates the file on a first run and reports every bad key. */
    cfg_load();
    theme_set(cfg.ui.theme);
    /* A wheel pick is stored as two numbers beside the room, so a custom colour
     * comes back after a restart instead of falling back to the preset. */
    if (cfg.ui.hue >= 0)
        theme_pick(cfg.ui.hue, cfg.ui.sat);
    s_decor        = cfg.ui.decor;
    s_decor_motion = cfg.ui.motion;
    s_rgb          = cfg.ui.rgb;
    lay_init();
    lay_theme_hooks(style_theme_get, style_theme_set);
    {
        int want[ACT_COUNT], i, j, bad = 0;

        want[ACT_OPEN] = cfg.ui.btn_open;
        want[ACT_BACK] = cfg.ui.btn_back;
        want[ACT_SEARCH] = cfg.ui.btn_search;
        want[ACT_STYLE] = cfg.ui.btn_style;
        layout_set(cfg.ui.layout);
        lay_scope_set(cfg.ui.scope);
        buttons_reset();
        for (i = 0; i < ACT_COUNT; i++) {
            if (want[i] < 0 || want[i] >= button_count())
                bad = 1;
            for (j = i + 1; j < ACT_COUNT; j++)
                if (want[i] == want[j])
                    bad = 1;
        }
        if (bad) {
            app_log("style: config.ini pad map is impossible, using the default");
        } else {
            for (i = 0; i < ACT_COUNT; i++)
                button_set(i, want[i]);
        }
    }
    /* Migration, once: v178 and earlier had one decoration index in config.ini.
     * If this install has no sticker stack yet but does have that setting, the
     * old choice becomes sticker 1 rather than being silently dropped. */
    if (lay_used() == 0 && cfg.ui.decor >= 0) {
        Layer l;

        memset(&l, 0, sizeof(l));
        l.shape = decor_make(decor_pack_of(0), 0);
        if (cfg.ui.decor < decor_count())
            l.shape = cfg.ui.decor;
        l.x = 0.2f;
        l.y = 0.3f;
        l.size = 0.2f;
        l.hue = -1;
        l.alpha = 110;
        l.motion = cfg.ui.motion;
        lay_set(0, &l);
        lay_save();
        app_log("style: migrated the old decoration %d into sticker 1", l.shape);
    }
    app_log("style: %d shapes in %d packs, %d presets, %d used",
            decor_count(), decor_pack_count(), preset_count(), lay_used());
    app_log("theme: %s (%d of %d)", theme_current()->name,
            theme_index() + 1, theme_count());
    if (theme_hue() != THEME_PRESET)
        app_log("theme: wheel hue=%d sat=%d", theme_hue(), theme_sat());
    usage_set_context(BUILD_ID, BUILD_VER, s_fw, s_neo);
    app_log("usage: counting=%d count_url=%s", cfg.net.counting,
            cfg.net.count_url[0] ? cfg.net.count_url : "(unset)");
    /* The single count. It is a no-op on every launch after the first, and on
     * the host. Nothing else in the app may open a connection at boot. */
    usage_boot();
    vol_set_db(&s_vol, (float)cfg.player.volume_db);
    s_vol.muted = cfg.player.muted;
    s_shuffle = cfg.player.shuffle ? 1 : 0;
    s_repeat  = cfg.player.repeat;
    if (s_repeat < 0) s_repeat = 0;
    if (s_repeat > 2) s_repeat = 2;
    s_aspect  = cfg.ui.video_aspect;
    if (s_aspect < 0 || s_aspect > 2) s_aspect = 0;
    srand((unsigned)time(NULL));
    app_log("audio: %.1f dB%s", vol_current_db(&s_vol),
            s_vol.muted ? " muted" : "");
    app_log("play: shuffle=%s repeat=%s picture=%s", s_shuffle ? "on" : "off",
            repeat_name(), s_aspect == 0 ? "fit" : s_aspect == 1 ? "fill" : "stretch");

#ifndef APP_HOST
    app_log("audio: port open=%s",
            aout_open(OUT_RATE, BLOCK_FRAMES) == 0 ? "yes" : "no");
#endif
    /* Says what this app is about to ask the launcher for, once, so the log
     * above the first track already names the mechanism. */
    bg_boot();

    /* The walk starts after the renderer is up: the filesystem answers late on
     * this console (v1.03 read nothing at 0.001 s and 333 tracks by 9.5 s). */
    walk_start();

#ifndef APP_HOST
    {
        pthread_t th;

        if (pthread_create(&th, NULL, audio_thread, NULL) == 0)
            pthread_detach(th);
        else
            app_log("audio: thread could not start");
    }
#endif

    s_ui_t0 = now_ms();

    while (running) {
        SDL_Event e;
        double    frame_t0 = now_ms();
        double    spent, up = 0.0, t_draw = 0.0, t_up = 0.0, t_pres = 0.0;

        up = (now_ms() - s_ui_t0) / 1000.0;

        walk_slice(6);
        if (!s_scanning && !started && s_all_n > 0) {
            /* Nothing plays by itself. The library is read, the first row is
             * selected, and the player waits: an app that starts making noise
             * on launch is a behaviour nobody asked for, and it was a build
             * convenience from v160 that shipped every build since (owner,
             * 2026-12-02: "it should sit idle until you select a file"). */
            started = 1;
            app_log("library: ready, %d tracks - waiting for a choice", s_tr_n);
        } else if (!s_scanning && !started && s_all_n == 0 &&
                   s_retry_at > 0.0 && now_ms() >= s_retry_at) {
            s_retry_at = 0.0;
            walk_start();
        }

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = 0;
            } else if (e.type == SDL_MOUSEMOTION) {
                s_mx = e.motion.x;
                s_my = e.motion.y;
                s_mouse_on = 1;
            } else if (e.type == SDL_MOUSEWHEEL) {
                if (e.wheel.y > 0) s_key_hat |= SDL_HAT_UP;
                if (e.wheel.y < 0) s_key_hat |= SDL_HAT_DOWN;
            } else if (e.type == SDL_JOYBUTTONDOWN || e.type == SDL_KEYDOWN ||
                       e.type == SDL_MOUSEBUTTONDOWN) {
                int b;

                if (e.type == SDL_JOYBUTTONDOWN) {
                    b = e.jbutton.button;
                } else if (e.type == SDL_MOUSEBUTTONDOWN) {
                    Hot h;

                    s_mx = e.button.x;
                    s_my = e.button.y;
                    s_mouse_on = 1;
                    b = -1;
                    if (e.button.button == 1 && screens_hot_at(s_mx, s_my, &h)) {
                        /* The pointer acts on what is under it. Before this a
                         * click was Cross wherever it landed, so pointing at a
                         * row, a card or a place did nothing. */
                        if (h.kind == HIT_RAIL) {
                            go_place(h.a);
                        } else if (h.kind == HIT_HOME_CARD) {
                            s_home_card = h.a;
                            b = 0;
                        } else if (h.kind == HIT_ROW) {
                            if (h.b == SCR_LIBRARY || h.b == SCR_QUEUE) {
                                s_sel = h.a;
                                s_top = (h.a / PAGE_ROWS) * PAGE_ROWS;
                            } else if (h.b == SCR_VIDEOS) {
                                s_vid_sel = h.a;
                                s_vid_top = (h.a / PAGE_ROWS) * PAGE_ROWS;
                            } else if (h.b == SCR_PICTURES) {
                                s_pic_sel = h.a;
                                s_pic_top = (h.a / PAGE_ROWS) * PAGE_ROWS;
                            } else if (h.b == SCR_SETTINGS) {
                                /* a click on a setting is that setting's change,
                                 * not a second press on top of it */
                                s_sett_sel = h.a;
                                sett_change(1);
                            }
                            if (h.b != SCR_SETTINGS)
                                b = 0;
                            app_log("ui: click row %d on %s", h.a,
                                    scr_name(h.b));
                        } else if (h.kind == HIT_PROMPT) {
                            b = h.a;
                            app_log("ui: click prompt button %d", b);
                        }
                    } else if (e.button.button == 1) {
                        b = 0;          /* a click on nothing is still Cross */
                    } else if (e.button.button == 3) {
                        b = 1;
                    }
                } else {
                    switch (e.key.keysym.sym) {
                    /* A keyboard is only ever present on the desk build. These
                     * letters are the whole pad, so a scripted walk can press
                     * every button the console has; the d-pad is handed to the
                     * hat below rather than faked as a face button. */
                    case SDLK_RETURN: b = 0;  break;   /* X */
                    case SDLK_ESCAPE: b = 1;  break;   /* O */
                    case SDLK_SPACE:  b = 2;  break;   /* square */
                    case SDLK_TAB:    b = 3;  break;   /* triangle */
                    case SDLK_q:      b = 4;  break;   /* L1 */
                    case SDLK_e:      b = 5;  break;   /* R1 */
                    case SDLK_l:      b = 6;  break;   /* L2 */
                    case SDLK_r:      b = 7;  break;   /* R2 */
                    case SDLK_PAGEDOWN: b = 8; break;  /* L3 */
                    case SDLK_PAGEUP:   b = 9; break;  /* OPTIONS */
                    case SDLK_m:      b = 10; break;   /* mute */
                    case SDLK_s:      b = 13; break;   /* touchpad */
                    case SDLK_o:      b = 9;  break;   /* OPTIONS */
                    /* Arrows are the d-pad on a real keyboard, not faked
                     * buttons: the hat block below reads them like a stick. */
                    case SDLK_UP:     s_key_hat |= SDL_HAT_UP;    b = -1; break;
                    case SDLK_DOWN:   s_key_hat |= SDL_HAT_DOWN;  b = -1; break;
                    case SDLK_LEFT:   s_key_hat |= SDL_HAT_LEFT;  b = -1; break;
                    case SDLK_RIGHT:  s_key_hat |= SDL_HAT_RIGHT; b = -1; break;
                    case SDLK_BACKSPACE: b = 1; break;  /* back, like Escape */
                    case SDLK_z:      b = 6;  break;   /* L2 */
                    case SDLK_c:      b = 6;  break;
                    case SDLK_v:      b = 7;  break;   /* R2 */
                    default:          b = -1; break;
                    }
                }

                /* Three programmable shortcuts. They act on the key itself, so
                 * they work on any screen and are not part of the pad map. */
                if (e.type == SDL_KEYDOWN && !s_colour &&
                    s_scr != SCR_SEARCH) {
                    int k = e.key.keysym.sym;

                    if (k && k == cfg.ui.key_help) {
                        s_scr = SCR_HELP;
                        b = -1;
                    } else if (k && k == cfg.ui.key_style) {
                        s_style_cat = 0;
                        s_style_row = 0;
                        s_scr = SCR_STYLE;
                        b = -1;
                    } else if (k && k == cfg.ui.key_mute) {
                        b = 10;             /* the pad's mute, same handler */
                    }
                }

                /* The Layout page owns the pad. Translate a physical button
                 * into the action that was assigned to it, so a remap changes
                 * behaviour everywhere and not only the label in the editor.
                 * Text entry and the colour wheel keep their own keys. */
                if (!s_colour && s_scr != SCR_SEARCH && b >= 0 &&
                    !button_own(s_scr, b)) {
                    int a;

                    for (a = 0; a < ACT_COUNT; a++) {
                        if (button_get(a) != b)
                            continue;
                        if (a == ACT_OPEN) {
                            b = 0;
                        } else if (a == ACT_BACK) {
                            b = 1;
                        } else if (a == ACT_SEARCH &&
                                   (s_scr == SCR_LIBRARY || s_scr == SCR_HOME ||
                                    s_scr == SCR_QUEUE || s_scr == SCR_SOURCES)) {
                            search_run();
                            s_scr = SCR_SEARCH;
                            b = -1;
                            app_log("ui: screen=%s  query=\"%s\"",
                                    scr_name(s_scr), s_query);
                        } else if (a == ACT_STYLE &&
                                   (s_scr == SCR_HOME || s_scr == SCR_SETTINGS)) {
                            s_style_cat = 0;
                            s_style_row = 0;
                            s_scr = SCR_STYLE;
                            b = -1;
                            app_log("ui: screen=%s", scr_name(s_scr));
                        }
                        break;
                    }
                }

                if (s_scr == SCR_VIDEO) s_ui_input = up;
                else if (s_scr == SCR_NOW) s_now_ui = up;

                switch (b) {
                case 0:                                       /* Cross */
                    if (s_rail >= 0) {
                        go_place(s_rail);
                        break;
                    }
                    if (s_colour) {
                        theme_pick(s_col_hue, s_col_sat);
                        cfg.ui.hue = s_col_hue;
                        cfg.ui.sat = s_col_sat;
                        s_colour = 0;
                        app_log("colour: kept hue=%d sat=%d", s_col_hue, s_col_sat);
                        break;
                    }
                    if (s_scr == SCR_SETTINGS) {
                        /* The row under the cursor changes, the way the bar
                         * says. Triangle (or the Style key) opens the editor. */
                        sett_change(1);
                        break;
                    }
                    if (s_scr == SCR_STYLE) {
                        style_activate();
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        gallery_place();
                        break;
                    }
                    if (s_scr == SCR_PRESETS) {
                        style_preset_apply(s_preset_sel);
                        s_scr = SCR_STYLE;
                        s_style_cat = 2;
                        app_log("ui: screen=style");
                        break;
                    }
                    if (s_scr == SCR_NOW) {
                        s_paused = !s_paused;
                        last_note(!s_paused);   /* pause is a place to keep */
                        app_log("ui: paused=%d", s_paused);
                    } else if (s_scr == SCR_HOME) {
                        /* The label decides the verb. A card that says CONTINUE
                         * carries on from [last]'s position; one that says
                         * START HERE opens the section, because there is
                         * nothing to carry on with yet. */
                        if (s_home_card == 0 && s_resume && s_cur >= 0) {
                            play_track_at(s_cur, s_resume_pos);
                            s_scr = SCR_NOW;
                        } else {
                            /* the focused card is the door: the three sections
                             * are one choice, not three pictures */
                            s_scr = s_home_card == 1 ? SCR_VIDEOS :
                                    s_home_card == 2 ? SCR_PICTURES : SCR_LIBRARY;
                        }
                        app_log("ui: screen=%s", scr_name(s_scr));
                    } else if (s_scr == SCR_LIBRARY || s_scr == SCR_QUEUE) {
                        if (s_all_n > 0) {
                            /* The list stays. Starting a song is not a request
                             * to take the screen away: the panel beside the
                             * list already shows what is playing, and Triangle
                             * (T NOW) is the way into the full-screen look.
                             * Before 2026-12-02 Cross threw the list away. */
                            play_track(s_sel);
                        }
                    } else if (s_scr == SCR_VIDEOS) {
                        if (s_vid_n > 0) {
                            vid_open(s_vid_sel, up);
                            s_scr = SCR_VIDEO;
                            app_log("ui: screen=%s", scr_name(s_scr));
                        }
                    } else if (s_scr == SCR_VIDEO) {
                        if (s_end_t >= 0 && s_next_i >= 0) {
                            vid_open(s_next_i, up);          /* start it now */
                        } else {
                            s_vid_paused = !s_vid_paused;
                            video_set_paused(s_vid_paused);
                            app_log("ui: video paused=%d", s_vid_paused);
                        }
                    } else if (s_scr == SCR_PICTURES) {
                        if (s_pic_n > 0) {
                            open_picture(s_pic_sel);
                            s_photo_bar = 1;
                            s_scr = SCR_PICTURE;
                            app_log("ui: screen=%s", scr_name(s_scr));
                        }
                    } else if (s_scr == SCR_PICTURE) {
                        open_picture(s_pic_i + 1 < s_pic_n ? s_pic_i + 1 : 0);
                    } else if (s_scr == SCR_SEARCH) {
                        if (s_srch_res) {
                            if (s_res_n > 0) {
                                /* the results stay too; Circle returns to the
                                 * list from here, Triangle is full screen */
                                play_track(s_res_at[s_res_sel]);
                                app_log("ui: screen=%s", scr_name(s_scr));
                            }
                        } else {
                            search_key(s_kb_r * 6 + s_kb_c);
                        }
                    }
                    break;
                case 1:                                       /* Circle: back */
                    if (s_rail >= 0) {
                        s_rail = -1;
                        s_rail_scr = -1;
                        app_log("ui: rail closed");
                        break;
                    }
                    if (s_colour) {
                        if (s_col_had)
                            theme_pick(s_col_hue0, s_col_sat0);
                        else
                            theme_pick_clear();
                        s_colour = 0;
                        app_log("colour: cancelled");
                        break;
                    }
                    if (s_scr == SCR_STYLE || s_scr == SCR_DECOR ||
                        s_scr == SCR_PRESETS) {
                        s_scr = s_scr == SCR_STYLE ? SCR_SETTINGS : SCR_STYLE;
                        app_log("ui: screen=%s", scr_name(s_scr));
                        break;
                    }
                    if (s_scr == SCR_NOW || s_scr == SCR_SOURCES ||
                        s_scr == SCR_SETTINGS || s_scr == SCR_SEARCH ||
                        s_scr == SCR_QUEUE)
                        s_scr = (s_scr == SCR_NOW || s_scr == SCR_SEARCH)
                                ? SCR_LIBRARY : SCR_HOME;
                    else if (s_scr == SCR_LIBRARY)
                        s_scr = SCR_HOME;
                    else if (s_scr == SCR_VIDEO) {
                        if (s_vid_i >= 0 && s_vid_i < VID_RESUME_MAX) {
                            int at = (int)(video_position_sec() + 0.5);

                            if (at > 5) s_vid_pos[s_vid_i] = at;
                        }
                        video_close();
                        sub_close();
                        s_sub_on = 0;
                        s_vid_i = -1;
                        s_end_t = -1.0;
                        s_next_i = -1;
                        s_scr = SCR_VIDEOS;
                    } else if (s_scr == SCR_PICTURE) {
                        picture_close();
                        s_pic_i = -1;
                        s_slide_on = 0;
                        s_scr = SCR_PICTURES;
                    } else if (s_scr == SCR_VIDEOS || s_scr == SCR_PICTURES ||
                               s_scr == SCR_HELP)
                        s_scr = SCR_HOME;
                    app_log("ui: screen=%s", scr_name(s_scr));
                    break;
                case 2:                                       /* Square */
                    if (s_scr == SCR_SETTINGS) {
                        sett_change(-1);
                        break;
                    }
                    if (s_scr == SCR_STYLE) {
                        style_reset_row();
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        lay_reset_layer(s_layer_sel);
                        lay_save();
                        editor_msg("Sticker %d cleared", s_layer_sel + 1);
                        break;
                    }
                    if (s_scr == SCR_PRESETS) {
                        style_undo_action();
                        break;
                    }
                    if (s_scr == SCR_SEARCH) {
                        search_key(28);
                        break;
                    }
                    if (s_scr == SCR_QUEUE) {
                        toggle_shuffle();
                        break;
                    }
                    if (s_scr == SCR_VIDEO) {
                        toggle_subtitles();
                        break;
                    }
                    if (s_scr == SCR_NOW && s_tr_n > 0) {
                        int p = order_step(-1);

                        if (p >= 0)
                            play_track(p);
                    } else if (s_scr == SCR_SOURCES || s_scr == SCR_LIBRARY ||
                             s_scr == SCR_VIDEOS || s_scr == SCR_PICTURES)
                        walk_start();          /* what the bar calls RESCAN */
                    else if (s_scr == SCR_HOME)
                        s_scr = SCR_SOURCES;
                    app_log("ui: screen=%s", scr_name(s_scr));
                    break;
                case 3:                                       /* Triangle */
                    if (s_scr == SCR_STYLE) {
                        style_reset_page();
                        break;
                    }
                    if (s_scr == SCR_SEARCH) {
                        search_key(27);
                        break;
                    }
                    if (s_scr == SCR_QUEUE) {
                        cycle_repeat();
                        break;
                    }
                    if (s_scr == SCR_VIDEO) {
                        cycle_aspect(up);
                        break;
                    }
                    if (s_scr == SCR_SOURCES) {
                        /* The Sources bar has always said T RESCAN and this key
                         * did nothing there: the rescan lived on SQUARE only. */
                        walk_start();
                        app_log("ui: rescan from Sources");
                        break;
                    }
                    if (s_scr == SCR_NOW && s_tr_n > 0) {
                        int p = order_step(1);

                        if (p >= 0)
                            play_track(p);
                    } else if (s_scr == SCR_HOME)
                        s_scr = SCR_LIBRARY;
                    else if (s_scr == SCR_LIBRARY && s_tr_n > 0)
                        s_scr = SCR_NOW;           /* what the bar calls NOW */
                    app_log("ui: screen=%s", scr_name(s_scr));
                    break;
                case 4:                                       /* L1 */
                    if (s_colour) {
                        colour_preset(-1);
                        break;
                    }
                    if (s_scr == SCR_STYLE) {
                        s_style_cat = (s_style_cat + 5) % 6;
                        s_style_row = 0;
                        app_log("style: cat=%d", s_style_cat);
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        gallery_pack(-1);
                        break;
                    }
                    if (s_scr == SCR_PRESETS) {
                        int per = 15;

                        s_preset_sel -= per;
                        if (s_preset_sel < 0) s_preset_sel = 0;
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        s_decor_pack = (s_decor_pack + decor_pack_count() - 1) %
                                       decor_pack_count();
                        s_decor_sel = 0;
                        app_log("style: gallery pack=%s", decor_pack_name(s_decor_pack));
                        break;
                    }
                    if (s_scr == SCR_NOW) {
                        osd = !osd;
                        app_log("ui: osd=%d", osd);
                    } else if (s_scr == SCR_PICTURE) {
                        s_photo_bar = !s_photo_bar;
                        app_log("ui: picture bar=%d", s_photo_bar);
                    } else if (s_scr == SCR_LIBRARY) {
                        search_run();    /* the library may have been rescanned */
                        s_scr = SCR_SEARCH;
                        app_log("ui: screen=%s  query=\"%s\"", scr_name(s_scr), s_query);
                    } else if (s_scr == SCR_HOME) {
                        s_scr = SCR_HELP;
                        app_log("ui: screen=%s", scr_name(s_scr));
                    } else if (s_scr == SCR_HELP) {
                        s_help_page = (s_help_page + 1) % 4;
                        app_log("ui: help page=%d", s_help_page);
                    }
                    break;
                case 5:                                       /* R1 */
                    if (s_colour) {
                        colour_preset(1);
                        break;
                    }
                    if (s_scr == SCR_STYLE) {
                        s_style_cat = (s_style_cat + 1) % 6;
                        s_style_row = 0;
                        app_log("style: cat=%d", s_style_cat);
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        gallery_pack(1);
                        break;
                    }
                    if (s_scr == SCR_PRESETS) {
                        int per = 15;

                        s_preset_sel += per;
                        if (s_preset_sel >= preset_count())
                            s_preset_sel = preset_count() - 1;
                        break;
                    }
                    if (s_scr == SCR_DECOR) {
                        s_decor_pack = (s_decor_pack + 1) % decor_pack_count();
                        s_decor_sel = 0;
                        app_log("style: gallery pack=%s", decor_pack_name(s_decor_pack));
                        break;
                    }
                    if (s_scr == SCR_SEARCH) {
                        s_srch_res = !s_srch_res;
                        app_log("ui: search focus=%s", s_srch_res ? "rows" : "keys");
                        break;
                    }
                    if (s_scr == SCR_HOME || s_scr == SCR_LIBRARY ||
                        s_scr == SCR_NOW || s_scr == SCR_VIDEOS ||
                        s_scr == SCR_PICTURES)
                        s_scr = SCR_SETTINGS;
                    app_log("ui: screen=%s", scr_name(s_scr));
                    break;
                case 6:                                       /* L2 */
                    if (s_scr == SCR_STYLE || s_scr == SCR_DECOR ||
                        s_scr == SCR_PRESETS) {
                        style_undo_action();
                        break;
                    }
                    if (s_scr == SCR_LIBRARY) {
                        int t = s_top - PAGE_ROWS;

                        s_sel = s_sel - PAGE_ROWS;
                        if (s_sel < 0) s_sel = 0;
                        s_top = t < 0 ? 0 : t;
                        app_log("ui: list top=%d sel=%d", s_top, s_sel);
                    } else if (s_scr == SCR_NOW && s_tr_n > 0) {
                        int p = order_step(-1);

                        if (p >= 0)
                            play_track(p);
                    }
                    break;
                case 7:                                       /* R2 */
                    if (s_scr == SCR_DECOR) {
                        gallery_nav(0, 0, 1);
                        break;
                    }
                    if (s_scr == SCR_HELP) {
                        s_help_page = (s_help_page + 1) % 4;
                        app_log("ui: help page=%d", s_help_page);
                    } else if (s_scr == SCR_LIBRARY) {
                        int t = s_top + PAGE_ROWS;

                        if (t > s_tr_n - PAGE_ROWS)
                            t = s_tr_n - PAGE_ROWS;
                        if (t < 0)
                            t = 0;
                        s_top = t;
                        s_sel = t;
                        app_log("ui: list top=%d sel=%d", s_top, s_sel);
                    } else if (s_scr == SCR_NOW && s_tr_n > 0) {
                        int p = order_step(1);

                        if (p >= 0)
                            play_track(p);
                    }
                    break;
                /* The pad reports L3 as 10 (and 11 on some mappings); the old
                 * case here was 8, which is SHARE and must never be mapped, so
                 * the L3 mute key did nothing on the console. Pressing every
                 * button in the scripted walk is what surfaced it. */
                case 10:                                      /* L3 mute */
                case 11:
                    s_vol.muted = !s_vol.muted;
                    app_log("ui: muted=%d", s_vol.muted);
                    break;
                case 9:                                       /* OPTIONS: the queue */
                    if (s_scr == SCR_PICTURE) {
                        s_slide_on = !s_slide_on;
                        s_slide_t = up;
                        app_log("ui: slideshow=%d", s_slide_on);
                        break;
                    }
                    if (s_scr == SCR_QUEUE)
                        s_scr = SCR_HOME;
                    else if (s_scr == SCR_HOME || s_scr == SCR_LIBRARY ||
                             s_scr == SCR_SETTINGS)
                        s_scr = SCR_QUEUE;
                    app_log("ui: screen=%s", scr_name(s_scr));
                    break;
                case 13:                                      /* touchpad */
                    /* The touchpad is the one button with no fixed job, so it
                     * gets the creative one: a fresh shape on the pattern, a
                     * fresh pick in either library - and the screenshot it has
                     * always taken everywhere else. */
                    if (s_scr == SCR_DECOR && decor_count() > 0) {
                        s_decor_sel = 1 + (int)(up * 37.0) % decor_count();
                        editor_msg("Try this one");
                        app_log("pad: touchpad pick shape=%d",
                                decor_pack_at(s_decor_pack, s_decor_sel - 1));
                    } else if (s_scr == SCR_PRESETS && preset_count() > 0) {
                        s_preset_sel = 1 + (int)(up * 29.0) % preset_count();
                        style_preset_apply(s_preset_sel - 1);
                    } else if (s_scr == SCR_STYLE && s_style_cat == 1 &&
                               s_style_row < LY_MAX) {
                        Layer l = *lay_at(s_style_row);

                        l.shape = decor_make((int)(up * 13.0) % DECOR_FAMILIES,
                                             (int)(up * 7.0) % 4);
                        l.alpha = 255;
                        lay_undo_push("touchpad shape");
                        lay_set(s_style_row, &l);
                        lay_save();
                        editor_msg("Sticker %d: %s", s_style_row + 1,
                                   decor_name(l.shape));
                        app_log("style: touchpad shape=%d", l.shape);
                    } else if (cfg.log.shot_keep > 0) {
                        char path[256];

                        snprintf(path, sizeof(path), "%s/shot-%04d.bmp", APP_DIR,
                                 (int)(up * 1000.0));
                        bmp_from_canvas(path, px, out_w, out_h);
                        shots_prune();
                    }
                    break;
                default:
                    break;
                }
            }
        }

        /* The hat is the d-pad on this console's plain-joystick mapping. The
         * desk has no pad, so the scripted walk hands this block one hat at a
         * time; the code below is the same code the console runs. */
        {
            Uint8 hat = 0;
            int   have_hat = 0;

            if (s_joy) {
                hat = SDL_JoystickGetHat(s_joy, 0);
                if (!hat) {
                    /* A stick resting on its deadzone reports a direction, then
                     * none, then a direction again; acting on every change made
                     * rows and lists step on their own. A stick direction must
                     * hold for three frames before it counts. A real hat and a
                     * scripted press are unaffected. */
                    static Uint8 held;
                    static int   held_n;

                    hat = stick_hat();
                    if (hat != held) {
                        held = hat;
                        held_n = 1;
                    } else if (held_n < 3) {
                        held_n++;
                    }
                    if (held_n < 3)
                        hat = 0;
                }
                have_hat = 1;
            }
#ifdef APP_HOST
            else if (g_host_hat) {
                hat = (Uint8)g_host_hat;
                have_hat = 1;
                g_host_hat = 0;
                /* a scripted press is always a new press: two DOWNs in a row
                 * are two rows, not one held hat */
                last_hat = 0;
            }
#endif
            if (!have_hat && s_key_hat) {
                hat = (Uint8)s_key_hat;
                have_hat = 1;
                s_key_hat = 0;
                last_hat = 0;
            }
            if (have_hat && hat != (Uint8)last_hat) {
                if (s_scr == SCR_VIDEO) s_ui_input = up;
                else if (s_scr == SCR_NOW) s_now_ui = up;
                if (s_rail >= 0) {
                    /* The rail has the pad. Up and down walk the six places,
                     * Cross opens the lit one, and left or right hands the pad
                     * back to the screen. */
                    if (hat & SDL_HAT_UP)
                        s_rail = (s_rail + 5) % 6;
                    else if (hat & SDL_HAT_DOWN)
                        s_rail = (s_rail + 1) % 6;
                    else if (hat & (SDL_HAT_LEFT | SDL_HAT_RIGHT))
                        s_rail = -1;
                    app_log("ui: rail %d", s_rail);
                    last_hat = hat;
                } else if (rail_ok(s_scr) &&
                           (hat & (SDL_HAT_UP | SDL_HAT_DOWN)) &&
                           s_scr == SCR_HOME) {
                    s_rail = 0;
                    s_rail_scr = s_scr;
                    app_log("ui: rail 0");
                    last_hat = hat;
                } else if (rail_ok(s_scr) && (hat & SDL_HAT_LEFT) &&
                           !(hat & (SDL_HAT_UP | SDL_HAT_DOWN | SDL_HAT_RIGHT))) {
                    if (s_scr == SCR_HOME && s_home_card > 0) {
                        s_home_card--;
                    } else {
                        s_rail = place_of_scr(s_scr);
                        if (s_rail < 0)
                            s_rail = 0;
                        s_rail_scr = s_scr;
                        app_log("ui: rail %d", s_rail);
                    }
                    last_hat = hat;
                } else if (s_colour) {
                    int before = s_col_hue * 1000 + s_col_sat;

                    if (hat & SDL_HAT_LEFT)
                        s_col_hue = (s_col_hue + 357) % 360;
                    else if (hat & SDL_HAT_RIGHT)
                        s_col_hue = (s_col_hue + 3) % 360;
                    else if (hat & SDL_HAT_UP)
                        s_col_sat = s_col_sat + 5 > 100 ? 100 : s_col_sat + 5;
                    else if (hat & SDL_HAT_DOWN)
                        s_col_sat = s_col_sat - 5 < 0 ? 0 : s_col_sat - 5;
                    if (before != s_col_hue * 1000 + s_col_sat) {
                        theme_pick(s_col_hue, s_col_sat);
                        app_log("colour: hue=%d sat=%d", s_col_hue, s_col_sat);
                    }
                } else if (s_scr == SCR_STYLE) {
                    int rows = editor_rows();

                    if (hat & SDL_HAT_UP)
                        s_style_row = (s_style_row + rows - 1) % rows;
                    else if (hat & SDL_HAT_DOWN)
                        s_style_row = (s_style_row + 1) % rows;
                    else if (hat & SDL_HAT_LEFT)
                        style_nudge(-1);
                    else if (hat & SDL_HAT_RIGHT)
                        style_nudge(1);
                    app_log("style: cat=%d row=%d", s_style_cat, s_style_row);
                } else if (s_scr == SCR_DECOR) {
                    if (hat & SDL_HAT_LEFT)  gallery_nav(-1, 0, 0);
                    if (hat & SDL_HAT_RIGHT) gallery_nav(1, 0, 0);
                    if (hat & SDL_HAT_UP)    gallery_nav(0, -1, 0);
                    if (hat & SDL_HAT_DOWN)  gallery_nav(0, 1, 0);
                    app_log("style: shape %d/%d", s_decor_sel,
                            decor_pack_items(s_decor_pack));
                } else if (s_scr == SCR_PRESETS) {
                    int n = preset_count();

                    if (hat & SDL_HAT_LEFT)  s_preset_sel = s_preset_sel > 0
                                             ? s_preset_sel - 1 : n - 1;
                    if (hat & SDL_HAT_RIGHT) s_preset_sel = (s_preset_sel + 1) % n;
                    if (hat & SDL_HAT_UP)    s_preset_sel = s_preset_sel >= 3
                                             ? s_preset_sel - 3 : s_preset_sel;
                    if (hat & SDL_HAT_DOWN)  s_preset_sel =
                        s_preset_sel + 3 < n ? s_preset_sel + 3 : n - 1;
                    app_log("style: preset %d %s", s_preset_sel,
                            preset_name(s_preset_sel));
                } else if (s_scr == SCR_SETTINGS) {
                    /* A row at a time. Left stays the rail's on every screen, so
                     * the value itself is changed with Cross (next) and Square
                     * (previous), which had no job here. */
                    if (hat & SDL_HAT_UP)
                        sett_move(-1);
                    else if (hat & SDL_HAT_DOWN)
                        sett_move(1);
                } else if (hat & SDL_HAT_UP) {
                    if (s_scr == SCR_NOW || s_scr == SCR_VIDEO) {
                        vol_add_db(&s_vol, 3.0f);
                        if (s_scr == SCR_VIDEO) s_vol_t = up;
                        app_log("ui: volume %.1f dB", vol_current_db(&s_vol));
                    } else if (s_scr == SCR_VIDEOS && s_vid_sel > 0) {
                        s_vid_sel--;
                        if (s_vid_sel < s_vid_top) s_vid_top = s_vid_sel;
                    } else if (s_scr == SCR_PICTURES && s_pic_sel > 0) {
                        s_pic_sel--;
                        if (s_pic_sel < s_pic_top) s_pic_top = s_pic_sel;
                    } else if (s_scr == SCR_SEARCH) {
                        if (s_srch_res && s_res_sel > 0) {
                            s_res_sel--;
                            if (s_res_sel < s_res_top) s_res_top = s_res_sel;
                        } else if (!s_srch_res && s_kb_r > 0) {
                            s_kb_r--;
                        }
                    } else if ((s_scr == SCR_LIBRARY || s_scr == SCR_QUEUE) &&
                               s_sel > 0) {
                        s_sel--;
                        if (s_sel < s_top) s_top = s_sel;
                    }
                } else if (hat & SDL_HAT_DOWN) {
                    if (s_scr == SCR_NOW || s_scr == SCR_SETTINGS ||
                        s_scr == SCR_VIDEO) {
                        vol_add_db(&s_vol, -3.0f);
                        if (s_scr == SCR_VIDEO) s_vol_t = up;
                        app_log("ui: volume %.1f dB", vol_current_db(&s_vol));
                    } else if (s_scr == SCR_VIDEOS && s_vid_sel + 1 < s_vid_n) {
                        s_vid_sel++;
                        if (s_vid_sel >= s_vid_top + PAGE_ROWS)
                            s_vid_top = s_vid_sel - PAGE_ROWS + 1;
                    } else if (s_scr == SCR_PICTURES && s_pic_sel + 1 < s_pic_n) {
                        s_pic_sel++;
                        if (s_pic_sel >= s_pic_top + PAGE_ROWS)
                            s_pic_top = s_pic_sel - PAGE_ROWS + 1;
                    } else if (s_scr == SCR_SEARCH) {
                        if (s_srch_res && s_res_sel + 1 < s_res_n) {
                            s_res_sel++;
                            if (s_res_sel >= s_res_top + 7) s_res_top = s_res_sel - 6;
                        } else if (!s_srch_res && s_kb_r < 4) {
                            s_kb_r++;
                        }
                    } else if ((s_scr == SCR_LIBRARY || s_scr == SCR_QUEUE) &&
                               s_sel + 1 < s_tr_n) {
                        s_sel++;
                        if (s_sel >= s_top + PAGE_ROWS)
                            s_top = s_sel - PAGE_ROWS + 1;
                    }
                } else if (hat & SDL_HAT_LEFT) {
                    if (s_scr == SCR_NOW)
                        seek_by(-10.0);
                    else if (s_scr == SCR_VIDEO) {
                        if (s_vid_i >= 0) {
                            video_seek(video_position_sec() - 10.0);
                            s_seek_t = up;
                            s_seek_dir = -1;
                        }
                    } else if (s_scr == SCR_PICTURE) {
                        open_picture(s_pic_i > 0 ? s_pic_i - 1 : s_pic_n - 1);
                        s_slide_t = up;
                    } else if (s_scr == SCR_HOME) {
                        if (s_home_card > 0) s_home_card--;
                    } else if (s_scr == SCR_SEARCH) {
                        if (!s_srch_res) s_kb_c = (s_kb_c + 5) % 6;
                    } else if (s_scr == SCR_VIDEOS && s_vid_top >= PAGE_ROWS) {
                        s_vid_top -= PAGE_ROWS;
                        s_vid_sel -= PAGE_ROWS;
                    } else if (s_scr == SCR_PICTURES && s_pic_top >= PAGE_ROWS) {
                        s_pic_top -= PAGE_ROWS;
                        s_pic_sel -= PAGE_ROWS;
                    } else if (s_scr == SCR_LIBRARY && s_top >= PAGE_ROWS) {
                        s_top -= PAGE_ROWS;
                        s_sel -= PAGE_ROWS;
                    }
                } else if (hat & SDL_HAT_RIGHT) {
                    if (s_scr == SCR_NOW)
                        seek_by(10.0);
                    else if (s_scr == SCR_VIDEO) {
                        if (s_vid_i >= 0) {
                            video_seek(video_position_sec() + 10.0);
                            s_seek_t = up;
                            s_seek_dir = 1;
                        }
                    } else if (s_scr == SCR_PICTURE) {
                        open_picture(s_pic_i + 1 < s_pic_n ? s_pic_i + 1 : 0);
                        s_slide_t = up;
                    } else if (s_scr == SCR_HOME) {
                        if (s_home_card < 2) s_home_card++;
                    } else if (s_scr == SCR_SEARCH) {
                        if (!s_srch_res) s_kb_c = (s_kb_c + 1) % 6;
                    } else if (s_scr == SCR_VIDEOS && s_vid_top + PAGE_ROWS < s_vid_n) {
                        s_vid_top += PAGE_ROWS;
                        s_vid_sel += PAGE_ROWS;
                        if (s_vid_sel >= s_vid_n) s_vid_sel = s_vid_n - 1;
                    } else if (s_scr == SCR_PICTURES && s_pic_top + PAGE_ROWS < s_pic_n) {
                        s_pic_top += PAGE_ROWS;
                        s_pic_sel += PAGE_ROWS;
                        if (s_pic_sel >= s_pic_n) s_pic_sel = s_pic_n - 1;
                    } else if (s_scr == SCR_LIBRARY &&
                             s_top + PAGE_ROWS < s_tr_n) {
                        s_top += PAGE_ROWS;
                        s_sel += PAGE_ROWS;
                        if (s_sel >= s_tr_n) s_sel = s_tr_n - 1;
                    }
                }
                last_hat = hat;
            }
        }

        /* The end of a track follows the play order, and repeat decides what
         * happens at the end of it. A file that would not open is not the same
         * as a track that finished: only the second one obeys repeat one, or a
         * broken file would be retried forever. */
        if (s_track_done && s_all_n > 0) {
            s_track_done = 0;
            if (s_pos_sec > 1.0)
                s_fail_run = 0;
            if (s_track_bad) {
                s_track_bad = 0;
                if (++s_fail_run <= 5) {
                    int p = order_step(1);

                    app_log("ui: that file would not open; trying the next one");
                    play_track(p >= 0 ? p : 0);
                } else if (s_fail_run == 6) {
                    s_ended = 1;
                    app_log("ui: six tracks in a row did not play");
                }
            } else if (s_repeat == 2 && s_cur >= 0) {
                app_log("ui: repeat one: %s", s_tr[s_cur].title);
                play_track(s_cur);
            } else {
                int p = order_step(1);

                if (p >= 0) {
                    play_track(p);
                    app_log("ui: next track %d/%d", p + 1, s_tr_n);
                } else {
                    app_log("ui: end of the queue (repeat off)");
                    s_playing = 0;
                    s_ended = 1;
                }
            }
        }

        /* A slideshow is five seconds a picture and nothing else. Any manual
         * step resets the clock; Circle leaves and turns it off. */
        if (s_scr == SCR_PICTURE && s_slide_on && s_pic_n > 0) {
            if (up - s_slide_t >= 5.0) {
                open_picture(s_pic_i + 1 < s_pic_n ? s_pic_i + 1 : 0);
                s_slide_t = up;
                app_log("ui: slideshow %d/%d", s_pic_i + 1, s_pic_n);
            }
        }

#ifndef APP_HOST
        if (s_scr == SCR_VIDEO && s_vid_i >= 0) {
            if (s_end_t < 0) {
                int st = video_step();

                if (st <= 0) {
                    int nx = s_vid_i + 1, len = (int)(video_duration_sec() + 0.5);

                    app_log("ui: video ended (%d)", st);
                    if (s_vid_i < VID_RESUME_MAX && len > 0)
                        s_vid_pos[s_vid_i] = len;
                    if (nx < s_vid_n) {
                        s_next_i = nx;
                        s_end_t = up;
                        app_log("video: next offered: %s", base_of(s_vid_path[nx]));
                    } else {
                        video_close();
                        sub_close();
                        s_sub_on = 0;
                        s_vid_i = -1;
                        s_scr = SCR_VIDEOS;
                    }
                }
            } else if (up - s_end_t >= 5.0) {
                int nx = s_next_i;

                app_log("video: starting the next one");
                vid_open(nx, up);
            }
        }
#endif
#ifdef APP_HOST
        synth_push(512);
#endif
        /* The RGB drift. It moves the hue only, at a slow, even rate, and it
         * goes through the same pick as the wheel - so the readability rule
         * holds while it turns, and nothing ever flashes. */
        if (cfg.ui.rgb) {
            double period = cfg.ui.rgb == 1 ? 24.0 : 8.0;
            int h = (int)(up * 360.0 / period) % 360;

            if (h != s_rgb_hue) {
                s_rgb_hue = h;
                theme_pick(h, cfg.ui.sat < 45 ? 60 : cfg.ui.sat);
            }
        } else if (s_rgb_hue >= 0) {
            s_rgb_hue = -1;
            if (cfg.ui.hue >= 0)
                theme_pick(cfg.ui.hue, cfg.ui.sat);
            else
                theme_pick_clear();
        }

        /* The Now pill's clock restarts when the screen opens and when the
         * queue moves on by itself (L1 still owns whether it is drawn). The
         * reset is before fill_model so the first frame of a new track shows
         * its name, not the tail of the last fade. */
        {
            static int last_scr = -1;
            int cur = s_cur >= 0 ? s_cur : 0;

            if (s_scr == SCR_NOW && last_scr != SCR_NOW)
                s_now_ui = up;
            if (s_scr == SCR_NOW && cur != s_now_track) {
                if (s_now_track >= 0)
                    s_now_ui = up;
                s_now_track = cur;
            }
            last_scr = s_scr;
        }

        fill_model(&model, &g, up);

        /* Build a frame only when one is needed. A frame is two million pixels
         * of drawing plus a flip, and a menu whose selection, track and numbers
         * have not changed would produce exactly the frame already on the
         * screen. The Now screen always draws because the look animates, and a
         * running player always draws because its progress and bars move. */
        {
            uint32_t h = 2166136261u;

            hash_mix(&h, s_scr);      hash_mix(&h, s_sel);   hash_mix(&h, s_top);
            hash_mix(&h, s_cur);      hash_mix(&h, s_tr_n);  hash_mix(&h, s_all_n);
            hash_mix(&h, s_scanning); hash_mix(&h, s_paused); hash_mix(&h, osd);
            hash_mix(&h, (int)(s_pos_sec * 4.0));
            hash_mix(&h, (int)(vol_current_db(&s_vol) * 2.0f));
            /* Every state a screen draws must be in this hash, or its change
             * produces no new frame: the Home card, a manual page, the video
             * and picture rows, the open picture, shuffle and repeat, the
             * slideshow. A redraw that never happens is a key that does
             * nothing as far as the owner can tell. */
            hash_mix(&h, s_home_card);  hash_mix(&h, s_help_page);
            hash_mix(&h, s_vid_sel);    hash_mix(&h, s_vid_top);
            hash_mix(&h, s_pic_sel);    hash_mix(&h, s_pic_top);
            hash_mix(&h, s_vid_i);      hash_mix(&h, s_pic_i);
            hash_mix(&h, s_shuffle);    hash_mix(&h, s_repeat);
            hash_mix(&h, s_slide_on);   hash_mix(&h, s_aspect);
            hash_mix(&h, s_photo_bar); hash_mix(&h, theme_index());
            hash_mix(&h, s_colour);    hash_mix(&h, s_col_hue);
            hash_mix(&h, s_col_sat);
            hash_mix(&h, s_decor);     hash_mix(&h, s_decor_motion);
            hash_mix(&h, s_style_row); hash_mix(&h, s_decor_sel);
            hash_mix(&h, s_decor_pack);
            /* decorations and the RGB drift move: ten frames a second of new
             * state is smooth for both and keeps a still screen still. */
            if (s_decor >= 0 || s_rgb)
                hash_mix(&h, (int)(up * 10.0));
            hash_mix(&h, model.page);    hash_mix(&h, model.now);
            hash_mix(&h, model.n);       hash_mix(&h, model.place_n);
            hash_mix(&h, model.scan_done);
            hash_mix(&h, model.res_n);   hash_mix(&h, model.res_sel);
            hash_mix(&h, model.res_top); hash_mix(&h, model.kb_r);
            hash_mix(&h, model.kb_c);    hash_mix(&h, model.srch_res);
            {   const char *q = s_query;

                while (q && *q) hash_mix(&h, *q++);
            }
            redraw = (s_scr == SCR_NOW) || (s_scr == SCR_VIDEO) ||
                     (s_playing && !s_paused) || !drawn || h != s_hash;
            s_hash = h;
        }

        if (redraw) {
        cv_clip_all(&cv);
        if (s_scr == SCR_VIDEO) {
            int fw = 0, fh = 0, ser = 0;
            const uint8_t *fp = video_frame(&fw, &fh, &ser);

            if (fp && fw > 0 && fh > 0) {
                if (!vid_tex || fw != vid_w || fh != vid_h) {
                    if (vid_tex)
                        SDL_DestroyTexture(vid_tex);
                    vid_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                                SDL_TEXTUREACCESS_STREAMING, fw, fh);
                    vid_w = fw;
                    vid_h = fh;
                    vid_serial = -1;
                    if (vid_tex)
                        SDL_SetTextureBlendMode(vid_tex, SDL_BLENDMODE_NONE);
                }
                if (vid_tex) {
                    if (ser != vid_serial) {
                        SDL_UpdateTexture(vid_tex, NULL, fp, fw * 4);
                        vid_serial = ser;
                    }
                    {
                        SDL_Rect dst;
                        int      dw = out_w, dh = out_h;
                        int      fit_dw = out_w, fit_dh = out_h;

                        if ((long long)fh * out_w > (long long)fw * out_h)
                            fit_dh = (int)((long long)out_w * fh / fw);
                        else
                            fit_dw = (int)((long long)out_h * fw / fh);

                        if (s_aspect == 0) {            /* FIT: letterbox */
                            dw = fit_dw;
                            dh = fit_dh;
                        } else if (s_aspect == 1) {     /* FILL: cover, crop */
                            if (fit_dh < out_h) {
                                dw = out_w;
                                dh = (int)((long long)out_w * fh / fw);
                            } else {
                                dh = out_h;
                                dw = (int)((long long)out_h * fw / fh);
                            }
                            if (dw < out_w) dw = out_w;
                            if (dh < out_h) dh = out_h;
                        }
                        dst.x = (out_w - dw) / 2;
                        dst.y = (out_h - dh) / 2;
                        dst.w = dw;
                        dst.h = dh;
                        SDL_RenderClear(ren);
                        SDL_RenderCopy(ren, vid_tex, NULL, &dst);
                    }
                }
            } else {
                SDL_RenderClear(ren);
            }
            cv_clear(&cv, 0);
            screen_video(&cv, &g, &model);
        } else if (s_scr == SCR_PICTURE) {
            screen_picture(&cv, &g, &model);
        } else if (s_scr == SCR_NOW) {
            LookAudio la;
            int       i;
            uint32_t *buf;

            for (i = 0; i < LOOK_BANDS; i++)
                la.band[i] = model.bands[i];
            la.level = model.level;
            la.beat  = model.beat;
            la.t     = model.t;
            buf = look_render(s_look, lw, lh, &la);
            if (buf && look_tex)
                SDL_UpdateTexture(look_tex, NULL, buf, lw * 4);
            cv_clear(&cv, 0);                 /* only the pill is opaque */
            if (osd)
                screen_now_overlay(&cv, &g, &model);
        } else {
            /* No clear here: every menu screen's first act is
             * screens_background(), which fills the whole canvas. A clear
             * would be a second full-screen write for pixels about to be
             * overwritten. */
            screens_hot_begin();
            switch (s_scr) {
            case SCR_HOME:     screen_home(&cv, &g, &model); break;
            case SCR_LIBRARY:  screen_library(&cv, &g, &model); break;
            case SCR_SEARCH:   screen_search(&cv, &g, &model); break;
            case SCR_QUEUE:    screen_queue(&cv, &g, &model); break;
            case SCR_SOURCES:  screen_sources(&cv, &g, &model); break;
            case SCR_SETTINGS: screen_settings(&cv, &g, &model); break;
            case SCR_VIDEOS:   screen_videos(&cv, &g, &model); break;
            case SCR_PICTURES: screen_pictures(&cv, &g, &model); break;
            case SCR_HELP:     screen_help(&cv, &g, &model); break;
            case SCR_STYLE:    screen_style(&cv, &g, &model); break;
            case SCR_PRESETS:  screen_presets(&cv, &g, &model); break;
            case SCR_DECOR:    screen_decor(&cv, &g, &model); break;
            default: break;
            }
            if (s_colour)
                screen_colour(&cv, &g, &model);
        }

        /* Right stick, with a repeat a thumb can control rather than one per
         * frame: it turns the focused value in the editor, and steps the
         * selection in the two libraries, which is what a second stick is for. */
        if (s_joy && !s_colour && s_scr != SCR_VIDEO && s_scr != SCR_SEARCH) {
            int rx = SDL_JoystickGetAxis(s_joy, 2);
            double t = now_ms();
            int dz = (cfg.ui.stick_deadzone > 0 ? cfg.ui.stick_deadzone : 40)
                     * 32767 / 100;

            if ((rx > dz || rx < -dz) && t - s_rstick_t > 170.0) {
                int dir = rx > 0 ? 1 : -1;

                s_rstick_t = t;
                if (s_scr == SCR_STYLE) {
                    style_nudge(dir);
                    app_log("pad: right stick %s cat=%d row=%d",
                            dir > 0 ? "right" : "left", s_style_cat, s_style_row);
                } else if (s_scr == SCR_DECOR) {
                    int n = decor_pack_items(s_decor_pack) + 1;

                    s_decor_sel = (s_decor_sel + dir + n + n) % n;
                } else if (s_scr == SCR_PRESETS) {
                    int n = preset_count() + 1;

                    s_preset_sel = (s_preset_sel + dir + n + n) % n;
                }
            }
        }

        if (s_scr != SCR_VIDEO)
            app_draw_cursor(&cv, &g);

        /* The split that matters on the console: what the CPU drew, what the
         * texture upload cost, and what the flip waited for. */
        t_draw = now_ms() - frame_t0;
        /* Every path covers the whole screen, so no clear is queued: the look
         * on the Now screen, the canvas on a menu. A clear is only needed when
         * the thing that was supposed to cover the screen does not exist. */
        if (s_scr == SCR_VIDEO) {
            /* the frame is already on the target; only the pill composites */
        } else if (s_scr == SCR_NOW && look_tex) {
            SDL_RenderCopy(ren, look_tex, NULL, NULL);
        } else if (s_scr != SCR_NOW || !tex) {
            SDL_RenderClear(ren);
        }
        if (tex) {
            SDL_SetTextureBlendMode(tex,
                                    (s_scr == SCR_NOW || s_scr == SCR_VIDEO)
                                        ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
            SDL_UpdateTexture(tex, NULL, px, out_w * 4);
            SDL_RenderCopy(ren, tex, NULL, NULL);
        }
        t_up = now_ms() - frame_t0;
        {
            double tp = now_ms();
            SDL_RenderPresent(ren);
            t_pres = now_ms() - tp;
        }
        drawn = 1;

#ifndef APP_HOST
        /* One status read a frame: at 150 ms a frame a menu opened and closed
         * inside a sixth of a second would otherwise never appear in the log.
         * One line per change, and one verdict per overlay. */
        {
            SysStatus st;
            static int last_over = -1;
            int32_t    rc;

            memset(&st, 0, sizeof(st));
            rc = sceSystemServiceGetStatus(&st);
            if (rc == 0) {
                if ((int)st.system_ui_overlaid != last_over) {
                    last_over = (int)st.system_ui_overlaid;
                    plog("system: ui overlaid %d, in background %d%s",
                         last_over, (int)st.in_background,
                         last_over ? " (the quick menu owns the screen)" : "");
                }
                if (st.system_ui_overlaid) {
                    if (!s_ui_over) {
                        s_ui_over   = 1;
                        s_ui_blocks = 0;
                        s_ui_since  = SDL_GetTicks();
                    }
                } else if (s_ui_over) {
                    Uint32 ms = SDL_GetTicks() - s_ui_since;

                    s_ui_over = 0;
                    plog("verdict: quick menu up %u ms, %u audio blocks fed "
                         "through it - %s", (unsigned)ms, s_ui_blocks,
                         s_ui_blocks
                             ? "sound keeps playing under the quick menu"
                             : "nothing was fed while it was up (suspended, "
                               "or nothing was playing)");
                }
            } else if (last_over == -1) {
                last_over = -2;   /* asked once, answered once */
                plog("system: status unavailable rc=0x%08X - the quick menu "
                     "cannot be seen from this build", (unsigned)rc);
            }
        }
#endif

        /* Playback is the one thing that asks the launcher to leave this app
         * alone: a track under a game, a film under the quick menu. Asked here,
         * once a frame, from the same truth the chrome draws, so every way a
         * track or a film can end releases the gate - pause, stop, the end of
         * the queue, an error, a back-out or the pad. bg.c acts on a change. */
        bg_hold((s_playing && !s_paused) ||
                (s_scr == SCR_VIDEO && s_vid_i >= 0 && !s_vid_paused));

        spent = now_ms() - frame_t0;
        sum += spent;
        nframes++;
        if (spent > worst)
            worst = spent;
        if (nh < (int)(sizeof(hist) / sizeof(hist[0])))
            hist[nh++] = spent;

        /* One sample a second is the right cadence in the player.log a person
         * reads on the console. In a scripted walk each screen is only on show
         * for about a second, so the same window left one sample per screen and
         * a single noisy second decided the stutter gate: v188's third sweep
         * failed on a lone 47.7 ms sample on Videos. Under the scripted runs the
         * window is 300 ms, which gives every screen two or three samples and
         * lets the gate judge a screen instead of a moment. */
        if (now_ms() - stat_t0 >=
                (scripted_by_env() ? 300.0 : 1000.0) || !running) {
            double avg = nframes ? sum / nframes : 0.0;
            double p95 = 0.0;

            if (nh > 0) {
                double tmp[600];
                int    i, j;

                memcpy(tmp, hist, sizeof(double) * (size_t)nh);
                for (i = 1; i < nh; i++) {
                    double v = tmp[i];

                    for (j = i - 1; j >= 0 && tmp[j] > v; j--)
                        tmp[j + 1] = tmp[j];
                    tmp[j + 1] = v;
                }
                p95 = tmp[(int)((double)nh * 95.0 / 100.0)];
            }
            app_log("frame: avg=%.1fms p95=%.1fms max=%.1fms fps=%.1f paint=%.1f upload=%.1f pres=%.1f canvas=%dx%d screen=%s tracks=%d scan=%s sel=%d track=%d pos=%.1fs/%.1fs vol=%.1fdB %s",
                    avg, p95, worst, avg > 0.0 ? 1000.0 / avg : 0.0,
                    t_draw, t_up - t_draw, t_pres, out_w, out_h,
                    scr_name(s_scr), s_all_n, s_scanning ? "running" : "done",
                    s_sel, s_cur + 1, s_pos_sec, s_len_sec,
                    vol_current_db(&s_vol), s_paused ? "paused" : "playing");
            stat_t0 = now_ms();
            sum = 0.0;
            worst = 0.0;
            nframes = 0;
            nh = 0;
        }
        } else {
            spent = now_ms() - frame_t0;
        }

#ifdef APP_HOST
        /* The host has no vblank: pace it here. On the console the flip already
         * waits for the display, and adding a sleep on top of that wait drops a
         * healthy 60 Hz loop to 30. */
        if (spent < 16.0)
            SDL_Delay((Uint32)(16.0 - spent));
#endif

#ifdef APP_HOST
        {
            static int host_frames;

            int scripted = getenv("R168_KEYS") != NULL ||
                           getenv("R168_VERIFY") != NULL;

            host_frames++;
            host_key_walk(host_frames);
            host_verify(host_frames);
            if (g_verify_done)
                running = 0;
            if (!scripted && host_frames == 45) {
                char path[256];

                snprintf(path, sizeof(path), "%s/host-frame.bmp", APP_DIR);
                bmp_from_canvas(path, px, out_w, out_h);
            }
            else if (!scripted && host_frames == 90) {
                s_scr = SCR_LIBRARY;
                app_log("host: screen=%s", scr_name(s_scr));
            }
            else if (!scripted && host_frames == 150) {
                char path[256];

                snprintf(path, sizeof(path), "%s/host-library.bmp", APP_DIR);
                bmp_from_canvas(path, px, out_w, out_h);
                s_scr = SCR_NOW;
            }
            /* The presented frame is a 640x360 look scaled by the renderer and
             * an overlay on top. For a file to look at, compose the whole thing
             * in software once - the same screen_now() the host renderer uses. */
            else if (!scripted && host_frames == 210) {
                char path[256];

                snprintf(path, sizeof(path), "%s/host-look.bmp", APP_DIR);
                cv_clear(&cv, RGB(0, 0, 0));
                screen_now(&cv, &g, &model, 0);
                bmp_from_canvas(path, px, out_w, out_h);
            }
            else if (!scripted && host_frames == 240) {
                char path[256];

                snprintf(path, sizeof(path), "%s/host-now.bmp", APP_DIR);
                cv_clear(&cv, RGB(0, 0, 0));
                screen_now(&cv, &g, &model, 1);
                bmp_from_canvas(path, px, out_w, out_h);
                running = 0;
            }
            if (s_scr != SCR_STYLE && s_scr != SCR_DECOR &&
                s_scr != SCR_PRESETS) {
                int g = screen_group(s_scr);

                if (g != lay_screen_get()) {
                    lay_screen_set(g);
                    if (lay_scope_get())
                        lay_save();
                }
            }
            if (getenv("R168_KEYS") && host_frames >= 1500) {
                app_log("host: key walk complete");
                running = 0;
            }
            /* The verification run ends when its last check has run; the cap is
             * only there so a stuck step fails loudly instead of hanging. */
            if (getenv("R168_VERIFY") && !g_verify_done && host_frames >= 6000) {
                app_log("verify: FAIL the run did not reach its last check");
                g_verify_fail = 1;
                g_verify_done = 1;
            }
        }
#endif
    }

    last_note(1);        /* the last thing played and where it stopped */
    s_quit = 1;
    s_playing = 0;
    bg_stop();          /* never leave the console holding a deferral we forgot */
    SDL_Delay(30);
#ifndef APP_HOST
    aout_close();
#endif
    cfg.player.volume_db = vol_current_db(&s_vol);
    cfg.player.muted = s_vol.muted;
    cfg.player.shuffle = s_shuffle;
    cfg.player.repeat = s_repeat;
    cfg.ui.video_aspect = s_aspect;
    style_sync_cfg();
    lay_save();
    if (cfg_save() == 0)
        app_log("config: saved (volume, mute, shuffle, repeat, picture mode)");
    else
        app_log("config: could not be saved");

    app_log("closing: %s is complete", APP_LOG);
    if (vid_tex)
        SDL_DestroyTexture(vid_tex);
    if (look_tex)
        SDL_DestroyTexture(look_tex);
    if (tex)
        SDL_DestroyTexture(tex);
    free(px);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    if (s_log) {
        fclose(s_log);
        s_log = NULL;
    }
#ifdef APP_HOST
    return g_verify_fail ? 1 : 0;
#else
    return 0;
#endif
}
