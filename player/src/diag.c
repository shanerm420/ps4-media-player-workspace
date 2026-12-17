/* diag.c - the escalating graphics test, in one boot and one log.
 *
 * The question this answers: how much picture can this console put on screen at
 * 1080p before the frame budget is gone, and which change was the one that broke
 * it? Fourteen packages were built after v138 with no hardware row, so every
 * number the project needs is a console number, and one trip has to be enough.
 *
 * The test is one look, hard by degrees. Ten stages of the same room; the element
 * counts double each time and every second stage adds a whole-frame pass - a
 * reflection, a fog layer, then full-canvas overdraw - because on this machine
 * that is what a frame actually costs. The picture is music-driven throughout:
 * bar heights are the bands, the floor light follows the level, the spheres orbit
 * on the clock. A slow stage is slow with a live frame, not an idle one.
 *
 * The logging is built for a crash mid-run:
 *   - `stage=N begin ...` is written BEFORE the stage draws anything, with every
 *     count on screen, so a crash inside a stage still names the stage;
 *   - `stage=N tick` every eight frames while it runs, so a crash halfway through
 *     still shows how far that stage got and what it was costing;
 *   - `stage=N end` carries avg/p95/max for the stage that finished.
 * A log that stops after `begin` and a few `tick`s is a complete result: it says
 * which stage, which counts, and what the frame time was climbing through.
 *
 * Then, with the ramp done, the same stage is measured again at a third of the
 * canvas, so the log says what the quality ladder buys, and the video path is
 * exercised with its audio. All of it in one file.
 *
 * Nothing here judges. It measures and writes lines; the reading happens on the
 * host, and only the console's own numbers decide anything.
 */
#ifdef ULTIMATE_DIAG

#include <dirent.h>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "diag.h"

#include "appcfg.h"
#include "applog.h"
#include "audio_core.h"
#include "audio_out_orbis.h"
#include "spectrum.h"
#include "ui.h"
#include "video_orbis.h"
#include "vis_art.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define DIAG_FRAMES    24      /* timed frames per stage */
#define DIAG_WARM       4      /* frames thrown away: caches bake, texture allocs */
#define DIAG_CUT_MS   250.0    /* a stage slower than this stops at 8 frames */
#define DIAG_STOP_MS  400.0    /* the ramp stops: past this the answer is known */
#define DIAG_TICK       8      /* frames between progress lines */
#define DIAG_VIDEO_S   10.0    /* seconds of video, not frames */
#define DIAG_VSTACK   512      /* frames of video audio handed to the port */

static double d_now_ms(void)
{
    return (double)SDL_GetPerformanceCounter() * 1000.0
         / (double)SDL_GetPerformanceFrequency();
}

static void dlog(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    {
        char line[512];

        vsnprintf(line, sizeof(line), fmt, ap);
        log_msg(LOG_INFO, "diag", "%s", line);
        /* The host rehearsal has no /data to log into, and a walk whose output
         * goes nowhere proves nothing. */
        if (!log_is_open())
            fprintf(stderr, "diag %s\n", line);
    }
    va_end(ap);
    log_flush();                       /* a hang must not cost the finished stages */
}

/* ---- the synthetic signal ------------------------------------------------ *
 * The test has to see live audio or the scene paints its idle frame and the
 * measurement is of the wrong picture. Rather than depend on a media file, the
 * diagnostic feeds the analyser directly: a 120 BPM kick with a decaying body, a
 * bass line under it, and eighth-note hats. Deterministic, so two runs compare,
 * and it is the same push() the decoder uses.
 */
static unsigned s_noise = 0x1234567u;

static float d_noise(void)
{
    s_noise = s_noise * 1664525u + 1013904223u;
    return (float)((s_noise >> 8) & 0xFFFF) / 32768.0f - 1.0f;
}

static void synth_push(int frames)
{
    static float   buf[2048 * 2];
    static unsigned long n;             /* sample clock, mono */
    int i;

    if (frames > 2048)
        frames = 2048;

    for (i = 0; i < frames; i++, n++) {
        double t      = (double)n / 48000.0;
        double beat   = fmod(t, 0.5);                 /* 120 BPM */
        double eighth = fmod(t, 0.25);
        double kick   = beat < 0.18 ? exp(-beat * 26.0) : 0.0;
        double hat    = eighth < 0.035 ? exp(-eighth * 90.0) : 0.0;
        double bass   = 0.22 * (0.6 + 0.4 * sin(2.0 * M_PI * 0.5 * t));
        float  l;

        l = (float)(0.55 * kick * sin(2.0 * M_PI * 52.0 * t)
                  + bass * sin(2.0 * M_PI * 110.0 * t)
                  + 0.12 * hat * d_noise());

        if (l >  1.0f) l =  1.0f;
        if (l < -1.0f) l = -1.0f;
        buf[i * 2 + 0] = l;
        buf[i * 2 + 1] = l * 0.92f;                   /* a little width */
    }
    vis_push(buf, frames);
}

/* The frame the look is handed: bands, waveform and level, exactly as main
 * builds it. Without this the scene would paint silence. */
static void fill_model(UiModel *m)
{
    vis_fill(m->vis_bands, VIS_BANDS, m->vis_wave, VIS_WAVE, &m->vis_level);
}

/* ---- one frame, timed ---------------------------------------------------- */

static int d_cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return x < y ? -1 : x > y ? 1 : 0;
}

static double draw_stage(SDL_Renderer *ren, UiModel *m, int stage, int w, int h)
{
    double t0;

    synth_push(800);
    fill_model(m);
    m->elapsed_sec += 0.016;

    t0 = d_now_ms();
    SDL_RenderClear(ren);
    vis_art_stress(ren, m, stage, 0, 0, w, h);
    SDL_RenderPresent(ren);
    return d_now_ms() - t0;
}

/* Measures one stage: warm frames, then up to DIAG_FRAMES timed ones, with a
 * progress line every eight so a crash still leaves a result. Returns the mean,
 * fills p95/max, and sets *taken / *cut. */
static double stage_run(SDL_Renderer *ren, UiModel *m, int stage, int w, int h,
                        int verbose, double *p95, double *mx,
                        int *taken, int *cut)
{
    double s[DIAG_FRAMES];
    double run = 0.0;
    int    i, n = 0;

    for (i = 0; i < DIAG_WARM; i++)
        draw_stage(ren, m, stage, w, h);

    for (i = 0; i < DIAG_FRAMES; i++) {
        s[n] = draw_stage(ren, m, stage, w, h);
        n++;
        run += s[n - 1];

        if (verbose && (n % DIAG_TICK) == 0)
            dlog("stage=%d tick frames=%d avg=%.1fms max=%.1fms",
                 stage, n, run / (double)n, s[n - 1]);

        /* A stage past a quarter second a frame does not need sixteen more
         * samples to say so, and the trip has a finite budget. */
        if (n >= DIAG_TICK && run / (double)n > DIAG_CUT_MS) {
            *cut = 1;
            break;
        }
    }

    qsort(s, n, sizeof(double), d_cmp);
    *p95   = s[(int)((double)n * 95.0 / 100.0)];
    *mx    = s[n - 1];
    *taken = n;
    return run / (double)n;
}

/* ---- video --------------------------------------------------------------- */

static const char *const k_vroots[] = {
    "/mnt/usb0", "/mnt/usb1", "/mnt/usb2", "/mnt/usb3",
    "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7",
    "/data/video", "/data/videos", "/data", "/app0/media", NULL
};

static const char *const k_vext[] = {
    ".mp4", ".m4v", ".mkv", ".mov", ".avi", ".webm", ".ts", ".m2ts", NULL
};

static int is_video_name(const char *n)
{
    size_t len = strlen(n);
    int    i;

    if (n[0] == '.')
        return 0;
    for (i = 0; k_vext[i]; i++) {
        size_t el = strlen(k_vext[i]);

        if (len > el && SDL_strcasecmp(n + len - el, k_vext[i]) == 0)
            return 1;
    }
    return 0;
}

/* Breadth-first over the roots, two levels down, first match wins. Every root
 * visited is written to the log so a "no file" result names where it looked. */
static int find_video(char *out, size_t n)
{
    int qi;

    for (qi = 0; k_vroots[qi]; qi++) {
        char stack[2][512];

        snprintf(stack[0], sizeof(stack[0]), "%s", k_vroots[qi]);

        {
            int depth;

            for (depth = 0; depth < 2; depth++) {
                DIR *d = opendir(stack[depth]);
                struct dirent *e;

                if (!d) {
                    if (depth == 0)
                        dlog("video root %s: not present", stack[depth]);
                    break;
                }
                while ((e = readdir(d)) != NULL) {
                    char path[512];
                    struct stat st;

                    if (e->d_name[0] == '.')
                        continue;
                    snprintf(path, sizeof(path), "%s/%s", stack[depth], e->d_name);
                    if (stat(path, &st) != 0)
                        continue;
                    if (S_ISDIR(st.st_mode) || (st.st_mode & 0040000)) {
                        if (depth + 1 < 2 && stack[depth + 1][0] == '\0')
                            snprintf(stack[depth + 1], sizeof(stack[depth + 1]),
                                     "%s", path);
                        continue;
                    }
                    if (is_video_name(e->d_name)) {
                        snprintf(out, n, "%s", path);
                        closedir(d);
                        return 1;
                    }
                }
                closedir(d);
                if (depth + 1 >= 2 || stack[depth + 1][0] == '\0')
                    break;
            }
        }
    }
    return 0;
}

static void diag_video(SDL_Renderer *ren, int w, int h)
{
    char  path[512] = { 0 };
    double t0, first_frame_ms = 0.0, sum = 0.0, worst = 0.0;
    long  frames = 0, audio_frames = 0, audio_peak = 0, pushed = 0;
    int   tex_w = 0, tex_h = 0, last_serial = -1, opened;
    SDL_Texture *tex = NULL;

    if (!find_video(path, sizeof(path))) {
        dlog("video SKIP no playable file found under any root above");
        return;
    }

    opened = video_open(path);
    dlog("video open=%s path=%s format=%s duration=%.2fs err=%s",
         opened == 0 ? "ok" : "failed", path,
         opened == 0 ? video_format_note() : "-",
         opened == 0 ? video_duration_sec() : 0.0,
         opened == 0 ? "-" : video_last_error());
    if (opened != 0)
        return;

    video_set_paused(0);
    video_seek(1.0);                    /* past the fade-in most files start with */
    t0 = d_now_ms();

    while (d_now_ms() - t0 < DIAG_VIDEO_S * 1000.0 && frames < 600) {
        int fw = 0, fh = 0, serial = 0;
        const uint8_t *pix;
        double tf;

        if (video_step() <= 0) {
            dlog("video stopped at %.2fs (%s)", video_position_sec(),
                 video_last_error());
            break;
        }

        tf  = d_now_ms();
        pix = video_frame(&fw, &fh, &serial);

        if (pix && fw > 0 && fh > 0) {
            if (!tex || tex_w != fw || tex_h != fh) {
                if (tex)
                    SDL_DestroyTexture(tex);
                tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ABGR8888,
                                        SDL_TEXTUREACCESS_STREAMING, fw, fh);
                tex_w = fw;
                tex_h = fh;
                last_serial = -1;
                if (!tex)
                    dlog("video texture failed: %s", SDL_GetError());
            }
            if (tex && serial != last_serial) {
                SDL_UpdateTexture(tex, NULL, pix, fw * 4);
                last_serial = serial;
            }
        }

        /* The audio side is read as the audio thread reads it, and handed to the
         * port in port-sized blocks, so this exercises the decoder and the output
         * path together. */
        {
            static float   st[DIAG_VSTACK * 2];
            static int16_t pcm[DIAG_VSTACK * 2];
            int            got = video_read_audio(st, DIAG_VSTACK);
            int            i;

            if (got > 0) {
                audio_frames += got;
                for (i = 0; i < got * 2; i++) {
                    float v = st[i];

                    if (v > 1.0f)  v =  1.0f;
                    if (v < -1.0f) v = -1.0f;
                    if (fabsf(v) * 32767.0f > (float)audio_peak)
                        audio_peak = (long)(fabsf(v) * 32767.0f);
                }
                audio_to_s16(st, pcm, got * 2);
                if (aout_is_open() && got == aout_block_frames()) {
                    aout_push_s16(pcm);
                    pushed++;
                }
            }
        }

        SDL_RenderClear(ren);
        if (tex) {
            SDL_Rect dst = { 0, 0, w, h };

            SDL_RenderCopy(ren, tex, NULL, &dst);
        }
        SDL_RenderPresent(ren);

        {
            double dt = d_now_ms() - tf;

            if (frames == 0)
                first_frame_ms = dt;
            sum += dt;
            if (dt > worst)
                worst = dt;
        }
        frames++;
    }

    {
        double at = video_position_sec();
        int    open_out = aout_is_open();

        video_close();
        if (tex)
            SDL_DestroyTexture(tex);

        dlog("video done path=%s frames=%ld avg=%.2fms worst=%.2fms first=%.2fms "
             "audio_frames=%ld audio_peak=%ld pushed_blocks=%ld out=%s at=%.2fs",
             path, frames, frames ? sum / (double)frames : 0.0, worst,
             first_frame_ms, audio_frames, audio_peak, pushed,
             open_out ? "port-open" : "no-port", at);
    }
}

/* ---- what the screen says when it is done -------------------------------- *
 * The operator has to be able to tell "finished" from "hung" without a PC, so the
 * last frame is held with a banner over it. The 8x8 face is the one the UI already
 * links - no new dependency, and it works before the UI has drawn anything.
 */
extern const unsigned char *media_font_char(unsigned char c);

static void d_text(SDL_Renderer *ren, int cx, int y, const char *text,
                   int scale, SDL_Color col, int box)
{
    int len = (int)strlen(text);
    int cw  = 8 * scale;
    int x0  = cx - len * cw / 2;
    int i, row, bit;

    if (box) {
        SDL_Rect bg = { x0 - 3 * scale, y - 3 * scale,
                        len * cw + 6 * scale, 8 * scale + 6 * scale };

        SDL_SetRenderDrawColor(ren, 4, 6, 10, 255);
        SDL_RenderFillRect(ren, &bg);
    }
    SDL_SetRenderDrawColor(ren, col.r, col.g, col.b, 255);
    for (i = 0; i < len; i++) {
        const unsigned char *g = media_font_char((unsigned char)text[i]);

        if (!g)
            continue;
        for (row = 0; row < 8; row++)
            for (bit = 0; bit < 8; bit++)
                if (g[row] & (1u << bit)) {
                    SDL_Rect p = { x0 + i * cw + bit * scale,
                                   y + row * scale, scale, scale };

                    SDL_RenderFillRect(ren, &p);
                }
    }
}

static void d_banner(SDL_Renderer *ren, UiModel *m, int stage, int w, int h,
                     int stopped, double worst)
{
    char line[128];
    SDL_Color white = { 235, 245, 255, 255 };
    SDL_Color shade = { 120, 200, 240, 255 };

    /* one more frame of the scene, so the banner has something behind it */
    if (stage >= 0) {
        synth_push(800);
        fill_model(m);
        SDL_RenderClear(ren);
        vis_art_stress(ren, m, stage, 0, 0, w, h);
    }
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);

    d_text(ren, w / 2, h / 2 - 9 * (3 * w / 640 + 1), "TEST COMPLETE",
           3 * w / 640 + 1, white, 1);

    snprintf(line, sizeof(line), "STAGES %d   LAST STAGE %d   %.0f MS",
             stage + 1, stage, worst);
    d_text(ren, w / 2, h / 2 + 8 * (2 * w / 640 + 1), line,
           2 * w / 640 + 1, shade, 1);

    if (stopped)
        d_text(ren, w / 2, h / 2 + 8 * (2 * w / 640 + 1) + 12 * (2 * w / 640 + 1),
               "LIMIT REACHED", 2 * w / 640 + 1, shade, 1);

    SDL_RenderPresent(ren);
}

/* ---- the ramp ------------------------------------------------------------ */

void diag_run(SDL_Renderer *ren, int w, int h, int max_step)
{
    static const char *const k_step_note[4] = { "-", "full", "half", "third" };
    UiModel m;
    double  t_start = d_now_ms();
    int     stage, stages = vis_art_stress_stages();
    int     last_done = -1, stopped = 0;
    double  stage_worst = 0.0;          /* the last stage's mean, for the banner */

    cfg_ready();
    memset(&m, 0, sizeof(m));

    dlog("begin canvas=%dx%d stages=%d frames=%d warm=%d budgets=%.0f/%.0fms "
         "config_max_step=%d",
         w, h, stages, DIAG_FRAMES, DIAG_WARM,
         cfg.quality.budget_step1_ms, cfg.quality.budget_ms, max_step);
    dlog("note one look, harder by stages; a crash after a 'begin' line still "
         "names the stage it died in");

    vis_art_force_step(1);              /* full resolution: this is the limit test */

    for (stage = 0; stage < stages; stage++) {
        int    spec[8] = { 0 };
        int    taken = 0, cut = 0;
        double p95 = 0.0, mx = 0.0, avg;

        vis_art_stress_spec(stage, spec);

        /* Written before anything is drawn. This is the line that survives a
         * crash, and it carries every count that was on screen. */
        dlog("stage=%d begin bars=%d glows=%d balls=%d beams=%d stars=%d "
             "reflect=%d fog=%d overdraw=%d canvas=%dx%d note=\"%s\"",
             stage, spec[0], spec[1], spec[2], spec[3], spec[4],
             spec[5], spec[6], spec[7], w, h, vis_art_stress_note(stage));

        avg = stage_run(ren, &m, stage, w, h, 1, &p95, &mx, &taken, &cut);

        dlog("stage=%d end frames=%d%s avg=%.1f p95=%.1f max=%.1f %s",
             stage, taken, cut ? "(cut)" : "", avg, p95, mx,
             avg > 50.0 ? "OVER-50" : "in-budget");
        last_done   = stage;
        stage_worst = avg;

        if (avg > DIAG_STOP_MS) {
            dlog("limit stage=%d avg=%.1fms reason=over %.0fms, ramp stopped",
                 stage, avg, DIAG_STOP_MS);
            stopped = 1;
            break;
        }
    }

    /* What the fallback buys: the last stage that ran, at a third of the canvas.
     * One measurement, and it is the only number that says whether step 3 is
     * enough for a look that step 1 cannot hold. */
    if (last_done >= 0) {
        int    taken = 0, cut = 0;
        double p95 = 0.0, mx = 0.0, avg, step1 = 0.0;

        vis_art_force_step(1);
        step1 = stage_run(ren, &m, last_done, w, h, 0, &p95, &mx, &taken, &cut);

        vis_art_force_step(3);
        taken = cut = 0;
        p95 = mx = 0.0;
        avg = stage_run(ren, &m, last_done, w, h, 0, &p95, &mx, &taken, &cut);

        dlog("control stage=%d full=%.1fms third=%.1fms ratio=%.2f "
             "(third canvas=%dx%d)",
             last_done, step1, avg, step1 > 0.0 ? avg / step1 : 0.0,
             w / 3, h / 3);
        (void)k_step_note;
    }

    vis_art_force_step(0);              /* hand the ladder back */
    dlog("ladder released, step=%d", vis_art_step());

    diag_video(ren, w, h);

    dlog("memory vis_peak=%lu bytes", (unsigned long)vis_art_mem_peak());
    dlog("TEST COMPLETE stages_run=%d last_stage=%d stopped=%d elapsed=%.1fs",
         last_done + 1, last_done, stopped, (d_now_ms() - t_start) / 1000.0);

    /* Hold the answer on screen for a few seconds: a finished test and a hung one
     * have to look different to a person in front of the television. */
    {
        double held = last_done >= 0 ? stage_worst : 0.0;

        d_banner(ren, &m, last_done, w, h, stopped, held);
        SDL_Delay(4000);
    }
}

#endif /* ULTIMATE_DIAG */
