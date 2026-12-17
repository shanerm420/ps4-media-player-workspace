/* appcfg.h - the one configuration file.
 *
 * Every setting the app keeps between runs lives in one plain-text file,
 *
 *     /data/ultimate-ps4-media-player/config.ini
 *
 * with a section per area ([player], [audio], [ui], [quality], [log], [rave],
 * [liquid]). appcfg.c writes a complete commented file on first run and reads
 * it back by name, so an old value can never be read as a new one, and a line
 * the parser does not know is a warning in the log instead of a silent fail.
 *
 * The visualizer settings are in here too: vis_art.c reads RV_* and FL_* out of
 * `cfg`, which start as the compiled-in defaults and are then whatever the file
 * says, so a look can be tuned without a rebuild.
 */
#ifndef APP_CFG_H
#define APP_CFG_H

#include <stddef.h>

typedef struct {
    double volume_db;      /* -60 .. +12 */
    int    muted;

    /* The order music plays in. Shuffle keeps the current track first when it
     * is switched on, so the song that is playing is never cut. Repeat is
     * 0 OFF (stop after the last track), 1 ALL (wrap round) and 2 ONE (the
     * same track again). Both are changed on the Up next screen. */
    int    shuffle;
    int    repeat;
} CfgPlayer;

typedef struct {
    int    eq_enabled;
    int    eq_preset;      /* 0..7, see EQ_PRESET_* */
    double preamp_db;
    double gain_db[10];    /* the ten bands, low to high */

    /* beat detection (see spectrum.c): what counts as a beat, how close two
     * beats may be, and how long the average it is judged against runs */
    double beat_ratio;
    double beat_flux_ratio;
    double beat_lockout_ms;
    double beat_history_s;
} CfgAudio;

typedef struct {
    int theme;
    /* The colour wheel. hue -1 means the room's own accents; anything else is
     * a pick, and `sat` is its strength. Both are written when the app closes
     * so a custom colour survives a restart. */
    int hue;
    int sat;
    /* The Style screen: a decoration (-1 none), how it moves (0 still, 1 drift,
     * 2 bob) and whether the accents drift through the colour wheel on their
     * own (0 off, 1 slow, 2 faster). */
    int decor;
    int motion;
    int rgb;
    /* The editor's own settings, so a build survives even if style.txt is
     * deleted: layout (0 Classic, 1 Wide, 2 Compact) and the four actions'
     * buttons (0 Cross, 1 Circle, 2 Square, 3 Triangle, 4 L1, 5 R1, 6 L3,
     * 7 R3). The sticker stack itself lives in style.txt because it is a
     * document a user edits, not a preference. */
    int layout;
    int scope;             /* 0 the build covers the whole app, 1 one per screen */
    int btn_open;
    int btn_back;
    int btn_search;
    int btn_style;
    /* Mouse and keyboard. Cursors are drawn by the app, never by SDL, so they
     * can be styled and scaled like everything else: 0 arrow, 1 dot, 2 ring,
     * 3 crosshair. `cursor_size` is the full size in device pixels. The three
     * key bindings are SDL keycodes, so a keyboard shortcut is programmable by
     * writing the code of any key into config.ini (0 turns it off). */
    int cursor;
    int cursor_size;
    /* How far a stick must travel before it counts as a direction, in percent
     * of full throw. The pad reports sticks as plain axes, so this is the only
     * thing between a resting thumb and a menu that scrolls by itself. */
    int stick_deadzone;
    int key_help;
    int key_style;
    int key_mute;
    int visualizer;        /* VIS_STYLE_* */
    int visualizer_full;
    int flash_guard;           /* 1 = reduce fast flashing (see spectrum.c) */

    /* video playback */
    int video_aspect;
    int video_brightness;
    int video_saturation;
    int video_sharpness;
    int subtitle_size;

    /* picture viewer (kept apart from the video grade, as before) */
    int picture_aspect;
    int picture_brightness;
    int picture_saturation;
    int picture_sharpness;
    int picture_rotation;
    int zoom;
    int color_order;       /* 0 normal, 1 red/blue swapped */
} CfgUi;

typedef struct {
    int    max_step;          /* 1..3 */
    int    tier;              /* 0 auto, 1 base, 2 pro - see cfg_apply_tier() */
    double budget_step1_ms;   /* a frame over this drops to step 2 */
    double budget_ms;         /* ... and this drops to step 3 */
    double settle_seconds;    /* stay at a dropped step this long */
    int    soft_quarter;      /* 1 = fog and light pools at a quarter of the canvas */
} CfgQuality;

typedef struct {
    int measure_level;        /* 0 off, 1 summary, 2 detailed */
    int network_status;       /* 1 = log the connection state */
    int network_poll_seconds; /* how often it is checked */
    int max_kb;               /* app.log rotates at this size; two files at most */
    int shot_keep;            /* how many shot-*.bmp stay in shots/ (0 = none written) */
} CfgLog;

/* The one message this app sends. Nothing else opens a connection at launch.
 * Empty count_url means nothing is ever sent; counting = 0 stops it too. The
 * log stays on the console and no update is ever downloaded or installed by the
 * app - updates are packages the owner installs. See docs/PRIVACY.md. */
typedef struct {
    char   count_url[192];    /* where the one install count goes; empty = off */
    char   token[96];         /* optional bearer for that request */
    int    counting;          /* 1 = one anonymous count per install */
} CfgNet;

/* The club (VIS_STYLE_RAVE). Counts are people and motes, the rest are gains
 * where 1.0 is the tuned look and 0.0 turns the layer off. */
typedef struct {
    int    crowd_back, crowd_mid, crowd_front, near_pit;
    int    fleck, dust;

    double haze, fog, bloom_gain, rim, shake, floor_gloss;
    double laser_speed, laser_width, wall_y;

    double reflect, reflect_len, reflect_squash, reflect_blur, reflect_tint;
    double pool_gain, pool_tint;
    double fog_knee, fog_back;
    double contact, shadow_side, wall_dim;
} CfgRave;

/* The water tank (VIS_STYLE_LIQUID): physics constants first, then the look. */
typedef struct {
    double damp, break_slope, shake_mul, wall_delay, self_limit;
    double gain, gain_level, crest_m;
    double glow, sheen, reflect;
    double chop_mid, chop_high, wave_wobble, foam;
    double air, surface_lift, floor_y, glass;
} CfgLiquid;

/* What the home screen's Continue row offers. The player writes one of these
 * three as it plays, so the next boot can offer "carry on where you were"
 * without scanning the drive again. A path is the whole identity: the index
 * in the current list is not stable across runs, the path is.
 *
 * An empty path means "nothing has been played", which is the state the home
 * screen shows before the owner has opened anything. The position is seconds
 * into the file, kept for audio and video; a picture has no position. */
#define CFG_LAST_PATH 400  /* a config line is read into 512 bytes */

typedef struct {
    char   track[CFG_LAST_PATH];
    double track_pos;
    char   video[CFG_LAST_PATH];
    double video_pos;
    char   photo[CFG_LAST_PATH];
} CfgLast;

typedef struct {
    CfgPlayer  player;
    CfgAudio   audio;
    CfgUi      ui;
    CfgQuality quality;
    CfgLog     log;
    CfgNet     net;
    CfgRave    rave;
    CfgLiquid  liquid;
    CfgLast    last;
} AppCfg;

extern AppCfg cfg;

/* Fills cfg with the compiled-in defaults. Idempotent, and called by cfg_load()
 * and by anything that reads cfg before a load (the PC preview). */
void cfg_ready(void);

/* Reads config.ini, creating it on first run and migrating the old eq.cfg /
 * picture.cfg / viewer.cfg once. Always leaves a usable cfg: a missing or
 * broken value falls back to its default with a warning in the log. Returns 0
 * when the file was read, 1 when it was created. */
int cfg_load(void);

/* Applies the stated hardware tier to the quality budgets. tier 0 leaves the
 * ladder free to measure this console itself; 1 states base PS4; 2 states PS4
 * Pro and tightens the budgets so the extra headroom is spent on the picture. */
void cfg_apply_tier(void);

/* Writes the whole file back with the current values. Returns 0 on success. */
int cfg_save(void);

const char *cfg_path(void);

/* One INFO line naming the values that are not at their defaults. */
void cfg_log_diffs(void);

#endif /* APP_CFG_H */
