/* bench-looks.c - measure the looks in the renderer that ships.
 *
 * Why this exists: `files/bench/visualizers.txt` is produced by
 * `preview/build/preview`, and the preview links `src/vis_art.c` - the legacy
 * renderer. Since v160 the shipping looks live in `rebuild/look.c`, so the
 * project was gating the cost of code that is not in the package. This harness
 * links `rebuild/look.c` and nothing else, so its numbers are about the looks a
 * person actually installs.
 *
 * It measures the renderer only: scene plus post, no SDL, no flush, no present.
 * That is deliberate - it is the part of a frame this project controls - and it
 * means the number is a HOST number about WORK, not a console frame time. The
 * console number is the frame budget in docs/AAA-BAR-2026-11-30.md and only a
 * console run can produce it.
 *
 * Same audio input as _scratch/lookbench.c, so two builds paint one picture.
 *
 *   cc -O2 -std=c11 -D_POSIX_C_SOURCE=200809L -I. tools/bench-looks.c \
 *      rebuild/look.c rebuild/draw.c rebuild/theme.c -lm -o build/bench-looks
 *   build/bench-looks <w> <h> [runs]
 *
 * Output, one line per look:  style=.. name=.. canvas=WxH ms=.. spread=..
 * `ms` is the fastest of `runs`; contention on a shared machine can only add
 * time, so the fastest is the closest estimate of the work itself.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>
#include "look.h"

static double now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1e6;
}

static int cmp_d(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;

    return x < y ? -1 : (x > y);
}

/* A fixed reference workload, measured before and after the looks. The host is
 * shared, and the same build measured 24% apart on two consecutive runs while
 * the machine was busy - which is enough to make a ratchet gate cry wolf. This
 * workload is small and constant, so the ratio against the recorded value is how
 * much slower the machine is right now, and the gate scales the look numbers by
 * it. It is the same idea as the test kit's control ratio. */
static double calibrate(const LookAudio *a, int runs)
{
    double s[9];
    int r;

    if (runs < 1) runs = 1;
    if (runs > 9) runs = 9;
    look_render(0, 640, 360, a);            /* warm, not timed */
    for (r = 0; r < runs; r++) {
        double t0 = now_ms();
        look_render(0, 640, 360, a);
        s[r] = now_ms() - t0;
    }
    qsort(s, (size_t)runs, sizeof(double), cmp_d);
    return s[0];
}

/* Optional fourth argument: a directory. Every look's frame is written there
 * as a PPM at the requested canvas, so the register can name the still a look is
 * judged by (gate B, docs/AAA-BAR-2026-11-30.md) instead of arguing about which
 * moment looked best. PPM because it needs no encoder; the caller converts. */
static int dump_ppm(const char *dir, int style, const char *name, int w, int h,
                    const uint32_t *b)
{
    char path[512];
    FILE *f;
    int x, y;

    int ok = 1;

    if (mkdir(dir, 0777) != 0 && errno != EEXIST)
        return 0;
    if (snprintf(path, sizeof path, "%s/%02d-%s-%d.ppm", dir, style, name, w)
        >= (int)sizeof path)
        return 0;
    f = fopen(path, "wb");
    if (!f)
        return 0;
    if (fprintf(f, "P6\n%d %d\n255\n", w, h) < 0)
        ok = 0;
    for (y = 0; ok && y < h; y++) {
        for (x = 0; x < w; x++) {
            uint32_t p = b[(size_t)y * (size_t)w + (size_t)x];
            unsigned char rgb[3];

            rgb[0] = (unsigned char)((p >> 16) & 0xFFu);
            rgb[1] = (unsigned char)((p >> 8) & 0xFFu);
            rgb[2] = (unsigned char)(p & 0xFFu);
            if (fwrite(rgb, 1, 3, f) != 3) {
                ok = 0;
                break;
            }
        }
    }
    if (fclose(f) != 0)
        ok = 0;
    if (!ok)
        remove(path);          /* never leave a half-written still behind */
    return ok;
}

int main(int argc, char **argv)
{
    LookAudio a;
    int w, h, runs, i, r, n;
    const char *dumpdir = argc > 4 ? argv[4] : NULL;
    double *s;

    if (argc < 3) {
        fprintf(stderr, "bench-looks <w> <h> [runs] [dumpdir]\n");
        return 2;
    }
    w = atoi(argv[1]);
    h = atoi(argv[2]);
    runs = argc > 3 ? atoi(argv[3]) : 3;
    if (runs < 1)
        runs = 1;
    memset(&a, 0, sizeof a);
    for (i = 0; i < LOOK_BANDS; i++) {
        float u = (float)i / (float)(LOOK_BANDS - 1);

        a.band[i] = 0.22f + 0.74f * (0.5f + 0.5f * sinf(u * 5.4f + 0.7f));
    }
    a.level = 0.72f;
    a.beat = 0.55f;
    a.t = 3.70f;
    s = (double *)calloc((size_t)runs, sizeof(double));
    if (!s)
        return 1;
    printf("cal canvas=640x360 start=%.2f\n", calibrate(&a, 5));
    fflush(stdout);
    n = look_count();
    for (i = 0; i < n; i++) {
        uint32_t *b;
        int k;
        char spread[160];
        size_t o = 0;

        b = look_render(i, w, h, &a);          /* one warm frame, not timed */
        if (!b) {
            fprintf(stderr, "look %d rendered nothing\n", i);
            free(s);
            return 1;
        }
        if (dumpdir && !dump_ppm(dumpdir, i, look_name(i), w, h, b)) {
            fprintf(stderr, "look %d: could not write %s\n", i, dumpdir);
            free(s);
            return 1;
        }
        for (r = 0; r < runs; r++) {
            double t0 = now_ms();

            b = look_render(i, w, h, &a);
            s[r] = now_ms() - t0;
        }
        qsort(s, (size_t)runs, sizeof(double), cmp_d);
        for (k = 0; k < runs && k < 6; k++) {
            int wrote = snprintf(spread + o, sizeof spread - o, "%s%.2f",
                                 k ? "/" : "", s[k]);

            if (wrote < 0 || (size_t)wrote >= sizeof spread - o)
                break;
            o += (size_t)wrote;
        }
        printf("style=%d name=%s canvas=%dx%d ms=%.2f spread=%s\n",
               i, look_name(i), w, h, s[0], spread);
        fflush(stdout);
    }
    printf("cal canvas=640x360 end=%.2f\n", calibrate(&a, 5));
    free(s);
    return 0;
}
