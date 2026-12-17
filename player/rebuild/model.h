/* model.h - what a screen needs to draw. The host renderer fills it with sample
 * data; the app fills it from the library it actually scanned. */
#ifndef MODEL_H
#define MODEL_H

#include <stdint.h>

#include "look.h"

typedef struct {
    const char *title;
    const char *artist;
    const char *album;
    int         sec;
} Track;

typedef struct {
    const char *place;
    int         tracks;
    int         folders;
    int         present;
} Place;

/* a video or a picture in the library: what a list row needs */
typedef struct {
    const char *name;
    const char *folder;
} MediaFile;

typedef struct {
    const Track *tr;
    int          n;
    int          total_tracks;
    int          total_albums;
    int          total_folders;
    int          now;           /* index into tr of the playing track */
    int          queue_n;
    float        frac;          /* progress through the playing track */
    int          len_sec;       /* the playing track's decoded length, 0 unknown */
    float        beat;          /* 0..1, decays over ~150 ms */
    float        vol;           /* 0..1 */
    int          paused;
    /* [last] restored at boot: the card offers the track and the position the
     * player had when it closed, so Cross carries on from there instead of
     * starting at zero. Distinct from `played`, which means it is on now. */
    int          resume;
    double       resume_pos;    /* seconds into that track */
    /* The equaliser as Settings has to show it: whether it is on, and which
     * curve is applied. The filter itself lives in the audio path. */
    int          eq_on;
    const char  *eq_preset;
    int          played;        /* something has been chosen and opened.
                                 * 0 on launch: the panel says "nothing playing"
                                 * rather than showing row 1 at 0:00 */
    int          ended;         /* repeat Off ran out of queue, or nothing opened */
    int          sel;           /* selected row, absolute index into tr */
    int          top;           /* first row the list shows */
    int          page;          /* 0..4 segmented tab */
    const char  *look;
    int          look_i;        /* which look in the set is on screen */
    const char  *filter;        /* search query, may be "" */
    const Place *places;
    int          place_n;
    int          scan_done;
    int          scan_ms;       /* how long the last scan actually took */
    float        t;             /* seconds, for animated states */

    /* the music, as the analyser actually measured it */
    float        bands[LOOK_BANDS];
    float        level;

    /* what the open file actually is; 0 until a track has opened */
    int          hz, kbps, ch;

    /* videos and pictures, and which Home card has the focus */
    const MediaFile *vids;
    int          vid_n, vid_sel, vid_top;
    const MediaFile *pics;
    int          pic_n, pic_sel, pic_top;
    int          home_card;
    int          place;         /* the rail's lit place: 0..5, -1 on a screen
                                 * that has no rail (search, help, editor) */
    int          rail_focus;    /* -1 the content has the pad, 0..5 the rail */

    /* the open video */
    const char  *clip;          /* its file name */
    const char  *clip_note;     /* format, or why there is no picture */
    int          clip_ok;       /* a decoded frame exists right now */
    int          clip_paused;
    float        clip_frac;
    int          clip_pos, clip_len;

    /* the picture on screen */
    const char  *photo;
    const uint8_t *photo_px;    /* b,g,r,a, already graded */
    int          photo_w, photo_h;
    int          photo_i, photo_n;   /* 1-based position, and the count */
    int          photo_bar;     /* the bar over a full-screen picture */
    int          help_page;     /* 0 the pad and the screens, 1 files and fixes */

    /* the Now screen's pill: seconds since it was last woken. It leaves the
     * look alone 3.3 s later, the same 2.6 + 0.7 the video chrome uses. */
    float        now_ui;

    /* a playing video's chrome: it fades, it answers a jump, it offers the next */
    float        vid_ui;        /* seconds since the last input */
    float        seek_flash;    /* 1 -> 0 after a 10 s jump */
    int          seek_dir;      /* -1 back, +1 forward */
    float        vol_flash;     /* 1 -> 0 after the volume moves */
    int          vol_db;
    float        next_in;       /* seconds until the next film opens, 0 = none */
    const char  *next_name;
    int          clip_resume;   /* where this film was left, in seconds */
    int          clip_total;    /* the film's own length, in seconds */

    /* the order music plays in: a permutation of the library rows, the
     * position the playing track holds in it, and the two switches that make
     * it. repeat: 0 off, 1 all, 2 one. */
    const int   *ord;
    int          ord_n, ord_pos;
    int          shuffle, repeat;

    /* a film's extras: the subtitle cue at this position, the sidecar that
     * supplied it, whether subtitles are showing, and the picture mode */
    const char  *sub;
    const char  *sub_name;
    int          sub_on, sub_n;
    int          aspect;        /* 0 fit, 1 fill, 2 stretch */
    float        aspect_flash;  /* 1 -> 0 after the picture mode changes */

    /* a picture's slideshow: on, and its fixed five-second step */
    int          slide_on;

    /* search: a typed query, the rows it matched, and which side has the pad */
    const char  *query;
    const Track *res;           /* the matching rows, in library order */
    int          res_n, res_sel, res_top;
    int          kb_r, kb_c;    /* the highlighted key on the 6 x 5 board */
    int          srch_res;      /* 1 when the pad is on the results, not the keys */

    /* the colour wheel drawn over Settings: whether it is open, and the pick it
     * is showing. The shell reads theme_current(), so moving the marker turns
     * the screen behind the panel as well as the swatches in it. */
    int          colour_on;
    int          colour_hue;     /* 0..359 */
    int          colour_sat;     /* 0..100 */

    /* the Style screen's decorations: which sticker (index into decor.c, -1 =
     * none) and how it moves. The stickers are drawn behind the cards by
     * screens_background(), so every menu gets them for free. */
    int          decor;         /* -1 off */
    int          decor_motion;  /* 0 still, 1 drift, 2 bob */
    int          rgb;           /* 0 off, 1 slow drift, 2 faster */
    int          sett_sel;      /* the Settings row the pad is on, 0..4 */
    int          style_row;     /* highlighted row on the Style screen */
    int          style_cat;     /* category on the left rail of Style */
    int          cursor_style;  /* 0 arrow, 1 dot, 2 ring, 3 crosshair */
    int          cursor_size;
    int          decor_sel;     /* highlighted tile in the gallery */
    int          decor_pack;    /* gallery pack being browsed */

    /* the editor: which sticker layer, which preset, which saved build, and
     * which button row is highlighted. All of it is real state the app owns;
     * the screens only read it. */
    int          layer_sel;
    int          preset_sel;
    int          slot_sel;
    int          button_sel;
    int          style_msg_age;  /* frames since the last editor message */
    const char  *style_msg;      /* "Sticker 3 reset", "Nothing to undo" */
} Model;

enum {
    SCR_HOME = 0,
    SCR_LIBRARY,
    SCR_SEARCH,
    SCR_QUEUE,
    SCR_SOURCES,
        SCR_SETTINGS,
    SCR_NOW,
    SCR_VIDEOS,
    SCR_VIDEO,
    SCR_PICTURES,
    SCR_PICTURE,
    SCR_HELP,
    SCR_STYLE,      /* the editor hub: theme, stickers, presets, builds, layout */
    SCR_DECOR,      /* the shape gallery a sticker is picked from */
    SCR_PRESETS,    /* the preset library, by genre */
    SCR_COUNT
} ;

#endif
