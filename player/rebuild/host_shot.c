/* host_shot.c - renders every screen to a BMP so a frame can be looked at
 * before a package exists. One process per size, so no state carries over. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "draw.h"
#include "look.h"
#include "model.h"
#include "screens.h"
#include "layers.h"
#include "decor.h"
#include "theme.h"

/* The render tool draws screens; the network module's stub still wants a log
 * sink, and inventing one here keeps the tool free of the app's log file. */
void app_log_line(const char *line)
{
    if (getenv("SHOT_LOG"))
        fprintf(stderr, "%s\n", line);
}

/* does hay contain needle, ignoring case? host-only, so no feature macros. */
static int ci_txt(const char *hay, const char *needle)
{
    size_t i, n;

    if (!hay || !needle) return 0;
    n = strlen(needle);
    if (!n) return 1;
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

#include "fnt_tiny.h"
#include "fnt_body.h"
#include "fnt_display.h"

static const Track kTracks[] = {
    {"Midnight Drive",          "The Neon Division", "Night Shift",        412},
    {"Let It Be",               "Blackmill",         "Dubstep Radio",      312},
    {"Organ Suite in D minor",  "Basilica",          "Cathedral",          311},
    {"Harbor Lights",           "Kite Ensemble",     "Tidewater",          268},
    {"Slow Motion",             "Kite Ensemble",     "Tidewater",          341},
    {"Blue Rooms",              "Paper Suns",        "Interiors",          224},
    {"Static Bloom",            "Paper Suns",        "Interiors",          255},
    {"Under Ice",               "Vela",              "North",              389},
    {"Paper Suns",              "Paper Suns",        "Interiors",          198},
    {"Neon Rain",               "The Neon Division", "Night Shift",        287},
    {"The Long Way",            "Vela",              "North",              402},
    {"Held Breath",             "Marta Reyes",       "Quiet Hours",        236},
    {"Last Light",              "Marta Reyes",       "Quiet Hours",        301},
    {"Slow Machine",            "Autodrome",         "Loop",               364},
};

static const MediaFile kVids[] = {
    {"Holiday clip.mp4",  "2026"},
    {"Concert.mp4",       "Videos"},
    {"Birthday.mov",      "Videos"}
};

static const MediaFile kPics[] = {
    {"Family photo.jpg",  "Pictures"},
    {"Screenshot.png",    "Pictures"},
    {"Scan.bmp",          "Pictures"}
};

static const Place kPlaces[] = {
    {"/data",              2921, 179, 1},
    {"/data/Music",        2588, 179, 1},
    {"/mnt/usb0",             0,   0, 0},
    {"/mnt/usb1",             0,   0, 0},
    {"/user/music",           0,   0, 0},
    {"/user/home/music",      0,   0, 0},
};

static void bmp_write(const char *path, const uint32_t *px, int w, int h)
{
    FILE *f = fopen(path, "wb");
    int row = (w * 3 + 3) & ~3;
    unsigned char hdr[54];
    int x, y, pad = row - w * 3;

    if (!f) {
        perror(path);
        return;
    }
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 'B'; hdr[1] = 'M';
    {
        unsigned int size = 54 + row * h;

        memcpy(hdr + 2, &size, 4);
    }
    {
        unsigned int off = 54;

        memcpy(hdr + 10, &off, 4);
    }
    {
        unsigned int hs = 40;

        memcpy(hdr + 14, &hs, 4);
    }
    memcpy(hdr + 18, &w, 4);
    memcpy(hdr + 22, &h, 4);
    hdr[26] = 1;
    hdr[28] = 24;
    {
        unsigned int image = row * h;

        memcpy(hdr + 34, &image, 4);
    }
    fwrite(hdr, 1, sizeof(hdr), f);
    for (y = h - 1; y >= 0; y--) {
        for (x = 0; x < w; x++) {
            uint32_t p = px[(size_t)y * w + x];
            unsigned char bgr[3];

            bgr[0] = (unsigned char)(p & 255);
            bgr[1] = (unsigned char)((p >> 8) & 255);
            bgr[2] = (unsigned char)((p >> 16) & 255);
            fwrite(bgr, 1, 3, f);
        }
        for (x = 0; x < pad; x++)
            fputc(0, f);
    }
    fclose(f);
    printf("%s  %dx%d\n", path, w, h);
}

int main(int argc, char **argv)
{
    int w = argc > 1 ? atoi(argv[1]) : 1920;
    int h = argc > 2 ? atoi(argv[2]) : 1080;
    const char *dir = argc > 3 ? argv[3] : "out";
    /* SHOT_THEME=n renders the same screens in another skin, so a theme
     * can be looked at before a package exists. */
    {
        const char *t = getenv("SHOT_THEME");

        if (t)
            theme_set(atoi(t));
    }
    uint32_t *px = (uint32_t *)malloc(sizeof(uint32_t) * (size_t)w * h);
    Canvas cv;
    Gfx g;
    Model m;
    char path[512];
    int i;

    if (!px) {
        fprintf(stderr, "no memory\n");
        return 1;
    }
    cv_init(&cv, px, w, h);
    g.tiny = &fnt_tiny;
    g.body = &fnt_body;
    g.disp = &fnt_display;
    g.s = (float)w / 1920.0f;
    /* A host render is not a build: saying so is the point of the footer. */
    g.build_id = "host render";
    g.log_path = "none (not the console)";

    memset(&m, 0, sizeof(m));
    m.tr = kTracks;
    m.n = (int)(sizeof(kTracks) / sizeof(kTracks[0]));
    m.total_tracks = 2921;
    m.total_albums = 214;
    m.total_folders = 179;
    m.now = 1;
    m.queue_n = 12;
    {
        /* the play order: straight through unless a render says otherwise */
        static int ord[sizeof(kTracks) / sizeof(kTracks[0])];
        int k;

        for (k = 0; k < m.n; k++)
            ord[k] = k;
        m.ord = ord;
        m.ord_n = m.n;
        m.ord_pos = m.now;
        m.shuffle = 0;
        m.repeat = 1;
    }
    m.frac = 0.37f;
    /* The launch state is the interesting one to look at: SHOT_IDLE=1 renders
     * the app before anything has been picked, which is what the console shows
     * now. Everything else renders with a track playing. */
    m.played = getenv("SHOT_IDLE") ? 0 : 1;
    if (!m.played)
        m.frac = 0.0f;
    m.beat = 0.6f;
    m.vol = 0.8f;
    m.paused = 0;
    m.sel = 1;
    m.page = 0;
    /* ULTIMATE_SHOT_LOOK picks the look for this render, so every look in the
     * set can be drawn by the app's own screen code in a fresh process. */
    {
        const char *e = getenv("ULTIMATE_SHOT_LOOK");
        int li = e ? atoi(e) : 0;

        if (li < 0 || li >= look_count())
            li = 0;
        m.look_i = li;
        m.look = look_name(li);
    }
    m.filter = "blackmill";
    m.places = kPlaces;
    m.place_n = (int)(sizeof(kPlaces) / sizeof(kPlaces[0]));
    m.scan_done = 1;
    m.t = 12.4f;
    /* SHOT_NOW_UI=n renders the Now pill n seconds after it was last woken,
     * so its fade can be looked at in a still instead of only in motion. */
    {
        const char *e = getenv("SHOT_NOW_UI");

        if (e)
            m.now_ui = (float)atof(e);
    }

    m.vids = kVids;
    m.vid_n = 3;
    m.vid_sel = 0;
    m.pics = kPics;
    m.pic_n = 3;
    m.pic_sel = 1;
    m.home_card = 0;

    /* search: a query, the rows it really matches, and a key under the pad */
    {
        static Track kMatch[16];
        int k, kn = 0;

        for (k = 0; k < m.n && kn < 16; k++) {
            const char *t = kTracks[k].title, *a2 = kTracks[k].artist,
                       *b2 = kTracks[k].album;

            if (ci_txt(t, "blackm") || ci_txt(a2, "blackm") ||
                ci_txt(b2, "blackm")) {
                kMatch[kn] = kTracks[k];
                kn++;
            }
        }
        m.query = "blackm";
        m.res = kMatch;
        m.res_n = kn;
    }
    m.res_sel = 0;
    m.res_top = 0;
    m.kb_r = 2;
    m.kb_c = 2;
    m.srch_res = 0;

    m.clip = "Holiday clip.mp4";
    m.clip_note = "H.264   1920 x 1080";
    m.clip_ok = 1;
    m.clip_pos = 27;
    m.clip_len = 42;
    m.clip_frac = 0.64f;

    m.vid_ui = 0.0f;
    m.seek_flash = 0.0f;
    m.seek_dir = 1;
    m.vol_flash = 0.0f;
    m.vol_db = -6;
    m.next_in = 0.0f;
    m.next_name = NULL;
    m.clip_resume = 0;
    m.clip_total = 0;
    m.sub = NULL;
    m.sub_name = "";
    m.sub_on = 0;
    m.sub_n = 0;
    m.aspect = 0;
    m.aspect_flash = 0.0f;
    m.slide_on = 0;

    m.photo = "Family photo.jpg";
    m.photo_i = 1;
    m.photo_n = 3;
    m.photo_bar = 1;
    {
        /* a stand-in for a decoded picture: the blit path, not the decoder,
         * is what this render is here to check */
        static uint32_t photo[270 * 480];
        int x, y;

        for (y = 0; y < 270; y++) {
            for (x = 0; x < 480; x++) {
                int sky = 210 - y * 120 / 270;
                int warm = x * 40 / 480;

                photo[y * 480 + x] = RGB(sky + warm, sky + warm / 3, 118 + y * 70 / 270);
            }
        }
        m.photo_px = (const uint8_t *)photo;
        m.photo_w = 480;
        m.photo_h = 270;
    }

    /* a frame of music for the render only: the app fills these from the
     * analyser, so the picture is the same code path with real bands */
    {
        int b;

        for (b = 0; b < LOOK_BANDS; b++) {
            float f = (float)b / (LOOK_BANDS - 1);
            float tilt = 1.0f - f * 0.82f;
            float wob = 0.72f + 0.28f * sinf(12.4f * (1.1f + f * 1.7f) + b * 0.9f);
            float punch = 1.0f + 0.55f * m.beat * (1.0f - f);

            m.bands[b] = 0.10f + 0.75f * tilt * wob * punch;
            if (m.bands[b] > 1) m.bands[b] = 1;
        }
        m.level = 0.62f;
    }

    for (i = 0; i < SCR_COUNT; i++) {
        cv_clear(&cv, RGB(0, 0, 0));
        m.rail_focus = -1;
        m.place = i == SCR_HOME ? 0 : i == SCR_LIBRARY ? 1 :
                  i == SCR_VIDEOS ? 2 : i == SCR_PICTURES ? 3 :
                  i == SCR_QUEUE ? 4 : i == SCR_SETTINGS ? 5 : -1;
        switch (i) {
        case SCR_HOME:     screen_home(&cv, &g, &m); break;
        case SCR_LIBRARY:  screen_library(&cv, &g, &m); break;
        case SCR_SEARCH:   screen_search(&cv, &g, &m); break;
        case SCR_QUEUE:    screen_queue(&cv, &g, &m); break;
        case SCR_SOURCES:  screen_sources(&cv, &g, &m); break;
        case SCR_SETTINGS: screen_settings(&cv, &g, &m); break;
        case SCR_NOW:      screen_now(&cv, &g, &m, 1); break;
        case SCR_VIDEOS:   screen_videos(&cv, &g, &m); break;
        case SCR_VIDEO:    screen_video(&cv, &g, &m); break;
        case SCR_PICTURES: screen_pictures(&cv, &g, &m); break;
        case SCR_PICTURE:  screen_picture(&cv, &g, &m); break;
        case SCR_HELP:     screen_help(&cv, &g, &m); break;
        case SCR_STYLE:    screen_style(&cv, &g, &m); break;
        case SCR_DECOR:    screen_decor(&cv, &g, &m); break;
        case SCR_PRESETS:  screen_presets(&cv, &g, &m); break;
        }
        /* Every enum names its own file. The chain of ternaries this replaces
         * ended in "13-help", so the three screens after Help all wrote a black
         * frame over Help page 1 and it was never looked at. */
        {
            static const char *const name[SCR_COUNT] = {
                "01-home", "02-library", "03-search", "04-queue", "05-sources",
                "06-settings", "07-now", "09-videos", "10-video", "11-pictures",
                "12-picture", "13-help", "24-style-hub", "24b-decor-gallery",
                "24c-presets"
            };

            if (i >= 0 && i < SCR_COUNT)
                snprintf(path, sizeof(path), "%s/%s-%d.bmp", dir, name[i], w);
            else
                continue;
        }
        bmp_write(path, px, w, h);
    }

    /* the rail with the pad on it: Videos is the place, Settings is lit by
     * the pointer, so both states are visible in one frame at each size */
    m.place = 2;
    m.rail_focus = 5;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_videos(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/33-rail-focus-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.rail_focus = -1;
    m.place = -1;

    /* the manual's second page, and the search with a row selected */
    m.help_page = 1;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_help(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/14-help-files-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.help_page = 2;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_help(&cv, &g, &m);
    /* The shape sheet: the two leaf families, every variant, and one shape made
     * of shapes - the size, turn and colour path a custom shape really takes. */
    {
        Canvas c;
        DecorDraw d;
        DecorPart part[3];
        int i, k, id;

        cv_init(&c, px, w, h);
        cv_clear(&c, RGB(10, 12, 16));
        memset(&d, 0, sizeof(d));
        d.rgb = RGB(190, 240, 150);
        d.alpha = 255;
        d.size = h / 5;
        for (k = 0; k < 2; k++)
            for (i = 0; i < 8; i++) {
                d.id = decor_make(k ? DECOR_INDICA : DECOR_SATIVA, i);
                d.cx = w / 16 + i * (w / 8);
                d.cy = h / 4 + k * (h / 4);
                decor_draw(&c, &d);
            }
        part[0].shape = decor_make(DECOR_SATIVA, 1);
        part[0].dx = -0.25f; part[0].dy = 0.15f; part[0].size = 0.55f;
        part[0].rot = -0.3f;
        part[1].shape = decor_make(DECOR_SATIVA, 1);
        part[1].dx = 0.25f; part[1].dy = 0.15f; part[1].size = 0.55f;
        part[1].rot = 0.3f;
        part[2].shape = decor_make(DECOR_STAR, 6);
        part[2].dx = 0; part[2].dy = -0.45f; part[2].size = 0.22f;
        part[2].rot = 0;
        id = decor_custom_add("Leaf duo", part, 3);
        if (id >= 0) {
            d.id = decor_custom_id(id);
            d.cx = w / 2;
            d.cy = h * 4 / 5;
            d.size = h / 2.1f;
            d.rgb = RGB(255, 210, 120);
            decor_draw(&c, &d);
        }
        snprintf(path, sizeof(path), "%s/20-shapes-%d.bmp", dir, w);
        bmp_write(path, px, w, h);
    }

    snprintf(path, sizeof(path), "%s/19-help-film-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.help_page = 3;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_help(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/21-help-editor-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.help_page = 0;

    m.srch_res = 1;
    m.res_sel = 0;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_search(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/15-search-rows-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.srch_res = 0;
    m.res_sel = 0;

    /* a film's chrome: the answer to a jump, the next film offered, and gone */
    m.clip_len = 2520;
    m.clip_pos = 1387;
    m.clip_frac = 0.55f;
    m.clip_total = 2520;
    m.clip_resume = 640;
    m.seek_flash = 0.85f;
    m.seek_dir = 1;
    m.vol_flash = 0.7f;
    cv_clear(&cv, RGB(9, 12, 17));
    screen_video(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/16-video-seek-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.seek_flash = 0.0f;
    m.vol_flash = 0.0f;
    m.next_in = 4.0f;
    m.next_name = "Beach walk.mp4";
    cv_clear(&cv, RGB(9, 12, 17));
    screen_video(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/17-video-next-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.next_in = 0.0f;
    m.next_name = NULL;
    m.vid_ui = 4.0f;
    cv_clear(&cv, RGB(9, 12, 17));
    screen_video(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/18-video-quiet-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.vid_ui = 0.0f;

    /* subtitles, the picture-mode chip, a slideshow and a shuffled queue */
    m.sub = "I'll meet you where the road turns north.\nBring the map.";
    m.sub_name = "Holiday clip.srt";
    m.sub_on = 1;
    m.sub_n = 1;
    m.vid_ui = 0.0f;
    m.aspect_flash = 0.0f;
    cv_clear(&cv, RGB(9, 12, 17));
    screen_video(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/20-video-subs-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.sub = NULL;
    m.sub_on = 0;
    m.aspect = 1;
    m.aspect_flash = 0.8f;
    m.vid_ui = 4.0f;
    cv_clear(&cv, RGB(9, 12, 17));
    screen_video(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/21-video-fill-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.aspect = 0;
    m.aspect_flash = 0.0f;
    m.vid_ui = 0.0f;

    m.slide_on = 1;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_picture(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/22-picture-slide-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    m.slide_on = 0;

    {
        static int shuf[sizeof(kTracks) / sizeof(kTracks[0])];
        int k;

        for (k = 0; k < m.n; k++)
            shuf[k] = (k + 5) % m.n;
        m.ord = shuf;
        m.ord_pos = 3;
        m.shuffle = 1;
        m.repeat = 2;
        cv_clear(&cv, RGB(0, 0, 0));
        screen_queue(&cv, &g, &m);
        snprintf(path, sizeof(path), "%s/23-queue-shuffle-%d.bmp", dir, w);
        bmp_write(path, px, w, h);
        m.shuffle = 0;
        m.repeat = 1;
    }

    /* The editor: every page of it, the shape gallery in two packs, the preset
     * library, and Home wearing a placed sticker. The editor draws from the same
     * layer stack the shell does, so these frames are what a user will see. */
    lay_init();
    {
        Layer l;

        memset(&l, 0, sizeof(l));
        lay_clear_all();
        l.shape = decor_make(0, 6);
        l.x = 0.22f;
        l.y = 0.34f;
        l.size = 0.20f;
        l.hue = -1;
        l.alpha = 120;
        l.motion = 1;
        lay_set(0, &l);
        l.shape = decor_make(0, 12);
        l.x = 0.80f;
        l.y = 0.62f;
        l.size = 0.16f;
        l.motion = 2;
        lay_set(1, &l);
    }
    m.rgb = 1;
    m.style_msg = "";
    m.style_msg_age = 999;
    m.style_cat = 0;
    m.style_row = 1;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27-style-theme-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.style_cat = 1;
    m.style_row = 1;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27b-style-stickers-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    /* The Apply-to row, in both answers: one build everywhere and one per
     * screen, because the value is the whole point of the row. */
    lay_scope_set(0);
    m.style_cat = 0;
    m.style_row = 3;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27f-style-scope-all-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    lay_scope_set(1);
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27g-style-scope-screen-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    lay_scope_set(0);

    m.style_cat = 4;
    m.style_row = 2;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27c-style-layout-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.style_cat = 3;
    m.style_row = 0;
    slot_save(0);
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27d-style-builds-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.style_cat = 5;
    m.style_row = 0;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_style(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/27e-style-reset-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.decor_pack = 0;
    m.decor_sel = 1;
    m.decor_motion = 1;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_decor(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/28-shapes-classic-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.decor_pack = 5;
    m.decor_sel = 2;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_decor(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/30-shapes-spooky-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.decor_pack = 7;
    m.decor_sel = 4;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_decor(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/30b-shapes-letters-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.preset_sel = 0;
    m.style_cat = 2;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_presets(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/31-presets-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    cv_clear(&cv, RGB(0, 0, 0));
    screen_home(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/29-home-stickers-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    /* The three layouts, because a layout setting that changes nothing is a
     * decoration pretending to be a control. */
    layout_set(1);
    cv_clear(&cv, RGB(0, 0, 0));
    screen_home(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/32-home-wide-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    layout_set(2);
    cv_clear(&cv, RGB(0, 0, 0));
    screen_home(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/32b-home-compact-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    layout_set(0);

    /* the colour wheel over Settings, and the same pick on the Home screen:
     * the panel is a preview of the shell, so both frames must agree. */
    theme_pick(214, 82);
    m.colour_on  = 1;
    m.colour_hue = 214;
    m.colour_sat = 82;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_settings(&cv, &g, &m);
    screen_colour(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/25-colour-wheel-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    m.colour_on = 0;
    cv_clear(&cv, RGB(0, 0, 0));
    screen_home(&cv, &g, &m);
    snprintf(path, sizeof(path), "%s/26-home-wheel-%d.bmp", dir, w);
    bmp_write(path, px, w, h);
    theme_pick_clear();

    /* the look on its own, with the controls and without */
    cv_clear(&cv, RGB(0, 0, 0));
    screen_now(&cv, &g, &m, 0);
    snprintf(path, sizeof(path), "%s/08-look-%d.bmp", dir, w);
    bmp_write(path, px, w, h);

    free(px);
    return 0;
}
