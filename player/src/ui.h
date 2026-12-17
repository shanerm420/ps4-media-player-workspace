/* ui.h - all screen drawing for the player, in one place.
 *
 * The renderer is plain SDL2 with no assets: backgrounds, panels, bars and text
 * are drawn from primitives plus an 8x8 bitmap font, so the look is identical
 * on a PS4 and in the host preview (preview/preview.c renders this exact code
 * to a PNG on a PC).
 *
 * Everything is laid out for a 1920x1080 surface and scaled by ui_draw()'s
 * width argument, so a different output size still fills the screen.
 */
#ifndef UI_H
#define UI_H

#include <SDL2/SDL.h>

#include "eq.h"
#include "spectrum.h"

typedef struct {
    const char *name;
    const char *sub;        /* right-hand tag: "12 TRACKS", an artist, "MP3" */
    int         is_video;
    int         is_category;/* an artist / album / genre row, not a song */
} UiTrack;

/* One row of the drive browser: a mount, a folder, a media file or an action
 * such as "refresh". */
typedef struct {
    const char *name;
    int         is_dir;
    int         is_video;
    int         is_drive;      /* a mounted drive, not a folder inside one */
    int         is_action;     /* refresh / library row */
    int         is_picture;
    int         is_other;      /* a file the player cannot open, listed so it
                                * can still be copied, moved or deleted */
} UiEntry;

#define UI_SCREEN_HOME     0
#define UI_SCREEN_MUSIC    1
#define UI_SCREEN_VIDEOS   2
#define UI_SCREEN_PICTURES 3
#define UI_SCREEN_BROWSER  4
#define UI_SCREEN_SETTINGS 5
#define UI_SCREEN_ARCHIVE  6
#define UI_SCREEN_LIBRARY  UI_SCREEN_MUSIC   /* old name, same screen */

typedef struct {
    const char *app_title;

    const UiTrack *tracks;        /* the current section's list */
    int            track_count;
    int            selected;      /* highlighted row */
    int            current;       /* playing row, -1 for none */

    /* music browsing: TRACKS / ARTISTS / ALBUMS / GENRES, and how far into
     * one of them the list has been opened */
    int            music_view;
    const char    *music_view_name;
    const char    *music_crumb;   /* the artist or album being looked at */
    int            music_level;

    int            playing;       /* 1 = audio is advancing */
    int            have_track;    /* a track is loaded (even if paused) */

    double         elapsed_sec;
    double         duration_sec;  /* <= 0 when unknown */

    const char    *format_note;   /* "MP3  44100 HZ  STEREO" */
    const char    *status;        /* one-line message under the title */

    /* drive / folder browser */
    int             screen;          /* UI_SCREEN_* */
    const char     *browser_title;   /* "DRIVES" or the current path */
    const char     *browser_note;    /* "3 MOUNTED", "12 ITEMS", ... */
    const UiEntry  *entries;
    int             entry_count;
    int             entry_selected;

    int            volume_db;
    float          volume_frac;   /* 0..1 across the volume bar */
    int            volume_muted;

    int            eq_open;
    int            eq_band;       /* 0..EQ_BANDS-1, EQ_BANDS = preamp */
    float          eq_gain_db[EQ_BANDS];
    float          eq_preamp_db;
    int            eq_preset;     /* EQ_PRESET_*, CUSTOM when hand-tuned */
    int            eq_preset_open;/* the header's preset list is dropped down */
    int            eq_preset_sel; /* highlighted row while it is open */

    /* home screen: the rail's place, and the stage's own focus. The stage has
     * two rows (Continue, then Library) and the rail has seven places, so up and
     * down walk the rail and right steps into the stage. */
    int            home_selected;   /* rail place, 0..6 */
    int            home_zone;       /* 0 the rail has focus, 1 the stage */
    int            home_row;        /* 0 Continue row, 1 Library row */
    int            home_card;       /* card within that row, 0..2 */
    const char    *last_track_name; /* NULL until an audio file has played */
    const char    *last_track_meta; /* the artist, or the album, or the kind */
    const char    *last_track_note; /* "RESUME  1:24 OF 5:11" */
    const char    *last_video_name;
    const char    *last_video_meta;
    const char    *last_video_note;
    const char    *last_photo_name;
    const char    *last_photo_meta;
    const char    *last_photo_note;
    int            music_count;
    int            video_count;
    int            picture_count;

    /* the archive: which chapter is open, and the build string it names */
    int            archive_chapter;
    const char    *build_id;        /* NULL in the host render, BUILD_ID in the app */

    /* music section: the visualizer, fed from the audio thread.
     * The round-9 renderer reads the analysed model, not just the raw bands, so
     * the model carries what spectrum.c derives: the gained envelope, each band
     * against its own average, the per-band onset, the four group meters and
     * their hits, the beat's phase and pulse, and the section. */
    int            vis_style;
    int            vis_fullscreen;   /* L3: the visualiser fills the screen */
    int            vis_osd_alpha;    /* song text over the full-screen look:
                                      * 0 when idle, up for a few seconds after
                                      * any controller input (owner, 27 Nov) */
    float          vis_bands[VIS_BANDS];      /* raw, as the analyser saw it */
    float          vis_bands_agc[VIS_BANDS];  /* gained and enveloped */
    float          vis_rel[VIS_BANDS];        /* band against its own average, 1 = normal */
    float          vis_onsets[VIS_BANDS];     /* per-band onset, 0..1 */
    float          vis_wave[VIS_WAVE];
    float          vis_level;                 /* raw overall, 0..1 */
    float          vis_bass, vis_low, vis_mid, vis_high;
    float          vis_bass_hit, vis_low_hit, vis_mid_hit, vis_high_hit;
    float          vis_beat;                  /* 1 on the frame a beat landed */
    float          vis_strength;
    float          vis_bpm;
    float          vis_beat_phase;            /* 0..1 through the beat */
    float          vis_beat_pulse;            /* 1 on a beat, falling to 0 */
    long           vis_beat_count;
    int            vis_section;               /* VIS_SECTION_* */
    float          vis_energy;                /* over its own baseline, 1 = steady */

    /* video picture and subtitles */
    int            video_aspect;     /* UI_ASPECT_FIT / FILL / STRETCH */
    int            video_brightness; /* -100..100, 0 leaves the picture alone */
    int            video_saturation; /* 0..250, 100 is the decoder's own color */
    int            video_sharpness;  /* 0..100, 0 leaves the luma alone */
    int            video_hud;        /* 1 = draw the transport bar */
    int            video_fullscreen; /* 1 = preview fills the screen */
    const char    *sub_text;         /* cue on screen now, '\n'-separated */
    int            sub_size;         /* UI_SUB_SMALL / NORMAL / LARGE */

    /* video settings overlay (OPTIONS while a video plays) */
    int            video_settings_open;
    int            video_settings_row;   /* UI_VIDEO_ROW_* */
    const char    *sub_label;        /* "OFF", "NONE FOUND", or a file name */

    /* short confirmation drawn over the video ("SUBTITLES ON"), faded by the
     * caller so the UI needs no clock of its own */
    const char    *video_toast;
    int            video_toast_alpha;

    /* picture viewer */
    int            pic_count;
    int            pic_selected;
    const char    *pic_name;
    const char    *pic_note;         /* "1920 x 1080" */
    int            pic_loaded;       /* a texture is available */
    int            pic_fit;          /* UI_ASPECT_FIT / FILL / STRETCH */
    int            pic_brightness;   /* -100..100 */
    int            pic_saturation;   /* 0..250 */
    int            pic_sharpness;    /* 0..100 */
    int            pic_rotation;     /* 0..3, x90 degrees */
    int            pic_zoom;         /* 100..400 (%) */
    int            pic_pan_x;        /* -1000..1000, across the zoomed image */
    int            pic_pan_y;
    int            pic_zoom_mode;    /* 1 = the right stick pans */
    int            pic_settings_open;
    int            pic_settings_row; /* UI_PIC_ROW_* */
    int            pic_fullscreen;   /* the photo fills the screen */
    int            pic_rb_swap;      /* red and blue reversed for this file */

    /* theme / skin, and the file manager's state */
    const char    *theme_name;
    const char    *theme_note;      /* what this skin's room is made of */

    /* search: the on-screen keyboard and the query it spells */
    const char    *search_query;
    int            search_active;
    int            search_pos;      /* key under the cursor, 0..39 */

    /* settings screen: the rows are built by the caller, so this file draws
     * whatever list it is handed and owns no preference of its own */
    int            set_row;
    int            set_count;
    int            set_page;         /* which page of the settings is open */
    const char    *set_label[24];
    const char    *set_value[24];
    int            usb_present;     /* a storage device is in a USB slot */
    int            usb_count;
    int            confirm_delete;  /* the delete prompt is on screen */
    const char    *confirm_name;
    const char    *clip_note;       /* "COPIED" / "CUT" / "" */
    const char    *clip_name;
} UiModel;

/* The settings outline. Nine pages, eighteen rows, and one table that says
 * which row belongs to which page - owned by ui_app.c so the app, the host
 * preview and any later test cannot disagree about the shape of the screen.
 * The caller supplies the values; the page names, the row labels and the
 * read-only flag are the screen's. */
enum {
    UI_SET_LOG = 0,      /* GENERAL */
    UI_SET_RELOAD,
    UI_SET_VOLUME,       /* AUDIO */
    UI_SET_MUTE,
    UI_SET_EQ,
    UI_SET_VIDEO_FIT,    /* VIDEO */
    UI_SET_SUBS,
    UI_SET_PIC_FIT,      /* PICTURES */
    UI_SET_COLOR_ORDER,
    UI_SET_DRIVES,       /* BROWSING, read-only */
    UI_SET_NET_LOG,      /* NETWORK */
    UI_SET_NET_POLL,
    UI_SET_VIS,          /* PLAYBACK */
    UI_SET_FLASH,        /* PLAYBACK: reduce fast flashing (round 9 safety) */
    UI_SET_SKIN,         /* THEME AND APPEARANCE */
    UI_SET_OVERRIDES,    /* read-only: the feature does not exist yet */
    UI_SET_CONTRAST,     /* read-only, computed from the live skin */
    UI_SET_BUILD,        /* ABOUT AND DIAGNOSTICS, read-only */
    UI_SET_SKINS,        /* read-only */
    UI_SET_ROW_COUNT
};

/* One page. The settings used to be nine pages behind a tab strip; the owner's
 * note on 2026-11-27 was that a list should scroll, not be paged, so the whole
 * outline is one continuous list and the page table below it is a single
 * entry. L1 and R1 no longer page; L2 and R2 jump five rows. */
#define UI_SET_PAGES 1

int  ui_settings_page_count(void);
const char *ui_settings_page_title(int page);   /* the H1, in full */
const char *ui_settings_page_tab(int page);     /* the tab, short */
const char *ui_settings_page_note(int page);    /* one line under the rows */
int  ui_settings_page_first(int page);          /* first row on that page */
int  ui_settings_page_rows(int page);
int  ui_settings_page_of_row(int row);
const char *ui_settings_row_label(int row);
int  ui_settings_row_readonly(int row);

/* The live skin, read out so a screen can show the theme it is actually
 * drawing instead of a second copy of it. */
void ui_theme_ink(int *r, int *g, int *b);
void ui_theme_room(int *r, int *g, int *b);
void ui_theme_accent(int *r, int *g, int *b);
void ui_theme_dim(int *r, int *g, int *b);
void ui_theme_faint(int *r, int *g, int *b);
void ui_theme_panel(int *r, int *g, int *b);
void ui_theme_accent2(int *r, int *g, int *b);
void ui_theme_bg_top(int *r, int *g, int *b);

/* The skin count as a compile-time constant: src/appcfg.c's key table is a
 * static initializer and cannot call ui_theme_count(), and its ceiling has to
 * be the count rather than a stale 15 (docs/THEME-RECIPE.md §6). src/ui.c
 * static_asserts that this number still equals sizeof(k_themes). */
#define UI_THEME_COUNT 6
/* WCAG 2.1 contrast ratio of the theme's text on the room, x10 and rounded. */
int  ui_theme_contrast_x10(void);

#define UI_ASPECT_FIT      0
#define UI_ASPECT_FILL     1
#define UI_ASPECT_STRETCH  2
#define UI_ASPECT_COUNT    3

#define UI_SUB_SMALL       0
#define UI_SUB_NORMAL      1
#define UI_SUB_LARGE       2
#define UI_SUB_SIZE_COUNT  3

#define UI_VIDEO_ROW_ASPECT     0
#define UI_VIDEO_ROW_BRIGHTNESS 1
#define UI_VIDEO_ROW_SATURATION 2
#define UI_VIDEO_ROW_SHARPNESS  3
#define UI_VIDEO_ROW_SUBTITLES  4
#define UI_VIDEO_ROW_SUB_SIZE   5
#define UI_VIDEO_ROWS           6

#define UI_PIC_ROW_FIT        0
#define UI_PIC_ROW_BRIGHTNESS 1
#define UI_PIC_ROW_SATURATION 2
#define UI_PIC_ROW_SHARPNESS  3
#define UI_PIC_ROW_ROTATION   4
#define UI_PIC_ROW_ZOOM       5
#define UI_PIC_ROW_COLOR      6
#define UI_PIC_ROWS           7

/* Themes (skins): ORIGINAL is the palette the player shipped with, the rest
 * recolour the same layout. The chosen index is kept in viewer.cfg. */
int         ui_theme_count(void);
const char *ui_theme_name(int index);
void        ui_theme_set(int index);

/* Draws the whole frame for the menu screens (HOME, MUSIC, BROWSER). */
void ui_draw(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_bg_paint(SDL_Renderer *r, int w, int h);
void ui_emblem_blit(SDL_Renderer *r, int x, int y, int w, int h);

/* The screens rebuilt on src/ui_layer.c, driven by the same model. These own
 * home, music, settings, videos and pictures; ui_draw() dispatches to them. */
void ui_app_home(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_app_music(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_app_settings(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_app_archive(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_app_files(SDL_Renderer *r, const UiModel *m, int w, int h);
void ui_app_videos(SDL_Renderer *r, SDL_Texture *frame, int fw, int fh,
                   const UiModel *m, int w, int h);
void ui_app_pictures(SDL_Renderer *r, SDL_Texture *tex, int tw, int th,
                     const UiModel *m, int w, int h);

/* Full-screen video: the frame under a transport bar. frame may be NULL
 * (nothing decoded yet), in which case the overlay is drawn over black. */
void ui_draw_video(SDL_Renderer *r, SDL_Texture *frame, int fw, int fh,
                   const UiModel *m, int w, int h);

/* The video section: the file list on the left, the preview player on the
 * right, with the OSD and the settings panel in place. */
void ui_draw_video_section(SDL_Renderer *r, SDL_Texture *frame, int fw, int fh,
                           const UiModel *m, int w, int h);

/* The picture section: the file list on the left, the picture on the right. */
void ui_draw_pictures(SDL_Renderer *r, SDL_Texture *tex, int tw, int th,
                      const UiModel *m, int w, int h);

/* L3 in the music section: the visualiser on the whole screen, with the track
 * name and clock above it. The equalizer draws over it as usual. */
void ui_draw_visualizer_full(SDL_Renderer *r, const UiModel *m, int w, int h);

/* A small live look, for the music screen's picker: the same drawing code in a
 * box, at design coordinates, so the table can show all eighteen before one is
 * taken full screen. */
void ui_draw_vis_preview(SDL_Renderer *r, const UiModel *m, int x, int y,
                         int w, int h);

#endif /* UI_H */
