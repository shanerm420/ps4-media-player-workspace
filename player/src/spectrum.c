/* spectrum.c - FFT and band extraction for the music visualizations.
 *
 * A 1024-point radix-2 FFT of the newest samples, folded into 32 log-spaced
 * bands from 40 Hz to 16 kHz. The bands are smoothed with a fast attack and a
 * slow release, which is what makes a bar meter look musical instead of
 * flickering, and the waveform is the newest stretch of the same buffer, so it
 * lines up with the beat.
 *
 * The audio thread writes, the render thread reads: one mutex around a small
 * copy, no allocation after init.
 */
#include "spectrum.h"

#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>

#define FFT_N   1024
#define RING    16384
#define RATE    48000.0f
#define F_LO    40.0
#define F_HI    16000.0

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static float    s_ring[RING];
static unsigned s_wpos;
static int      s_have;

static float    s_re[FFT_N], s_im[FFT_N];
static float    s_cos[FFT_N / 2], s_sin[FFT_N / 2];
static unsigned short s_rev[FFT_N];
static float    s_win[FFT_N];
static float    s_band[VIS_BANDS];
static int      s_lo[VIS_BANDS], s_hi[VIS_BANDS];
static int      s_tables;

/* ---- beat detection state ------------------------------------------------
 * All of this is written by whichever thread calls vis_fill() (one, in
 * practice: the render thread) and read by vis_beat() from the same thread.
 * The only locked field is the frame counter, which the audio thread owns. */
#define BEAT_BANDS 6        /* the bottom of the spectrum: kick and bass */
#define BEAT_FLUX_BANDS 12  /* flux over the low half only: a hat is not a beat */
#define BEAT_IVALS 8        /* intervals kept for the tempo estimate */
#define BEAT_HZ    48000.0

/* The bands are already smoothed (fast attack, slow release), which flattens
 * a kick against the music around it: a real kick peaks at about 1.3x its own
 * running average here, not the 1.4-1.5x raw energy would show. The default
 * thresholds are calibrated for the smoothed values; the config comments say
 * so, since that is where they are meant to be adjusted. */
static float    s_b_ratio  = 1.22f;   /* bass over its average = a beat */
static float    s_b_fluxr  = 1.60f;   /* rise over its average = a beat  */
static float    s_b_lock   = 0.22f;   /* seconds between two beats      */
static float    s_b_hist   = 1.00f;   /* seconds of running average     */
static float    s_b_bass_avg;
static float    s_b_flux_avg;
static float    s_b_prev[VIS_BANDS];
static float    s_b_prev_bass;
static int      s_b_seeded;
static uint64_t s_frames_pushed;      /* audio frames into the ring      */
static uint64_t s_frames_seen;        /* ... accounted for here          */
static double   s_b_t;                /* analysis time, seconds         */
static double   s_b_last;             /* time of the last beat          */
static double   s_b_ivals[BEAT_IVALS];
static int      s_b_n, s_b_head;
static long     s_b_count;
static int      s_b_pending;
static float    s_b_strength;
static float    s_b_bpm;

static void make_tables(void)
{
    int i, b;

    if (s_tables)
        return;

    for (i = 0; i < FFT_N; i++) {
        unsigned v = 0;
        unsigned x = (unsigned)i;

        for (b = 0; b < 10; b++) {      /* log2(FFT_N) = 10 */
            v = (v << 1) | (x & 1u);
            x >>= 1;
        }
        s_rev[i] = (unsigned short)v;
        /* Hann window: without it every transient smears across the spectrum */
        s_win[i] = 0.5f - 0.5f * cosf(6.28318530718f * (float)i / (float)(FFT_N - 1));
    }

    for (i = 0; i < FFT_N / 2; i++) {
        double a = -2.0 * 3.14159265358979323846 * (double)i / (double)FFT_N;

        s_cos[i] = (float)cos(a);
        s_sin[i] = (float)sin(a);
    }

    /* log-spaced band edges, computed once: f = F_LO * (F_HI/F_LO)^(b/32) */
    for (b = 0; b < VIS_BANDS; b++) {
        double f0 = F_LO * pow(F_HI / F_LO, (double)b / (double)VIS_BANDS);
        double f1 = F_LO * pow(F_HI / F_LO, (double)(b + 1) / (double)VIS_BANDS);
        int    a  = (int)(f0 * FFT_N / RATE);
        int    c  = (int)(f1 * FFT_N / RATE);

        if (a < 1)
            a = 1;
        if (c <= a)
            c = a + 1;
        if (c > FFT_N / 2)
            c = FFT_N / 2;
        s_lo[b] = a;
        s_hi[b] = c;
    }
    s_tables = 1;
}

static void fft(void)
{
    int i, len;

    for (i = 0; i < FFT_N; i++) {
        unsigned j = s_rev[i];

        if (j > (unsigned)i) {
            float tr = s_re[i], ti = s_im[i];

            s_re[i] = s_re[j]; s_im[i] = s_im[j];
            s_re[j] = tr;      s_im[j] = ti;
        }
    }

    for (len = 2; len <= FFT_N; len <<= 1) {
        int half = len >> 1;
        int step = FFT_N / len;
        int start;

        for (start = 0; start < FFT_N; start += len) {
            int k;

            for (k = 0; k < half; k++) {
                float wr = s_cos[k * step], wi = s_sin[k * step];
                int   a  = start + k, b = a + half;
                float tr = s_re[b] * wr - s_im[b] * wi;
                float ti = s_re[b] * wi + s_im[b] * wr;

                s_re[b] = s_re[a] - tr;
                s_im[b] = s_im[a] - ti;
                s_re[a] += tr;
                s_im[a] += ti;
            }
        }
    }
}

void vis_push(const float *stereo, int frames)
{
    int i;

    if (!stereo || frames <= 0)
        return;

    pthread_mutex_lock(&s_lock);
    for (i = 0; i < frames; i++) {
        float m = 0.5f * (stereo[i * 2] + stereo[i * 2 + 1]);

        s_ring[s_wpos] = m;
        s_wpos = (s_wpos + 1) & (RING - 1);
    }
    s_have = 1;
    s_frames_pushed += (uint64_t)frames;
    pthread_mutex_unlock(&s_lock);
}

/* One step of the detector, on the bands the caller has just computed. The
 * clock is the audio itself: the frames that reached the ring since the last
 * look are the seconds that passed, so a frame the app skipped does not
 * stretch a beat interval and silence is never mistaken for a long gap. */
static void beat_step(void)
{
    uint64_t pushed;
    float    bass = 0.0f, flux = 0.0f, over;
    double   dt;
    int      i;

    pthread_mutex_lock(&s_lock);
    pushed = s_frames_pushed;
    pthread_mutex_unlock(&s_lock);

    if (pushed == s_frames_seen)
        return;                        /* no new audio since the last look */
    dt = (double)(pushed - s_frames_seen) / BEAT_HZ;
    s_frames_seen = pushed;
    if (dt > 2.0)                      /* a stalled UI is not a beat     */
        dt = 2.0;
    s_b_t += dt;

    for (i = 0; i < BEAT_BANDS; i++)
        bass += s_band[i];
    bass /= (float)BEAT_BANDS;

    for (i = 0; i < VIS_BANDS; i++) {
        float d = s_band[i] - s_b_prev[i];

        /* Only a rise is flux, and only in the low half: a hi-hat is broadband
         * and would otherwise count as a beat all by itself. */
        if (i < BEAT_FLUX_BANDS && d > 0.0f)
            flux += d;
        s_b_prev[i] = s_band[i];
    }
    flux /= (float)BEAT_FLUX_BANDS;

    if (!s_b_seeded) {
        s_b_bass_avg  = bass;
        s_b_flux_avg  = flux;
        s_b_prev_bass = bass;
        s_b_seeded    = 1;
        return;
    }

    /* The average a beat is judged against: about a second of music. */
    {
        float k = (float)(dt / (s_b_hist > 0.05f ? s_b_hist : 0.05f));

        if (k > 1.0f)
            k = 1.0f;
        s_b_bass_avg += (bass - s_b_bass_avg) * k;
        s_b_flux_avg += (flux - s_b_flux_avg) * k;
    }

    /* Both votes need the bass to be *rising*: a beat is an onset, and a
     * sustained loud passage would otherwise fire on every frame it lasted. */
    over = s_b_bass_avg > 0.02f ? bass / s_b_bass_avg : 0.0f;
    {
        int   rising = bass > s_b_prev_bass + 0.015f;
        float fnorm  = s_b_flux_avg > 0.002f
                       ? flux / (s_b_flux_avg * s_b_fluxr) : 0.0f;
        int   vote_a = rising && over > s_b_ratio;
        int   vote_b = rising && fnorm > 1.0f;

        s_b_prev_bass = bass;
        /* 1.0 is the threshold whichever vote fired, so the number is
         * comparable between a kick-heavy and a mid-heavy track. */
        s_b_strength = over / s_b_ratio;
        if (fnorm > s_b_strength)
            s_b_strength = fnorm;
        if (!vote_a && !vote_b)
            return;
    }
    if (s_b_t - s_b_last < (double)s_b_lock)
        return;

    if (s_b_last > 0.0) {
        double iv = s_b_t - s_b_last;

        if (iv > 0.25 && iv < 2.0) {
            s_b_ivals[s_b_head] = iv;
            s_b_head = (s_b_head + 1) % BEAT_IVALS;
            if (s_b_n < BEAT_IVALS)
                s_b_n++;
        }
    }
    s_b_last = s_b_t;
    s_b_count++;
    s_b_pending = 1;

    /* Tempo from the median interval, so one missed or doubled beat cannot
     * move it: half the intervals are still correct on either side. */
    if (s_b_n >= 4) {
        double tmp[BEAT_IVALS];
        int    j;

        memcpy(tmp, s_b_ivals, sizeof(tmp));
        for (i = 1; i < s_b_n; i++) {
            double v = tmp[i];

            for (j = i - 1; j >= 0 && tmp[j] > v; j--)
                tmp[j + 1] = tmp[j];
            tmp[j + 1] = v;
        }
        s_b_bpm = (float)(60.0 / tmp[s_b_n / 2]);
        /* Fold into a musical range: 40 counted as 80, 240 as 120.
         * The ceiling is 160 rather than 200 because above it the detector has
         * usually counted the off-beat too, which made an 88 BPM track read
         * 175.8. The cost is that a genuine 170 BPM track reads 85. */
        while (s_b_bpm > 0.0f && s_b_bpm < 60.0f)
            s_b_bpm *= 2.0f;
        while (s_b_bpm > 160.0f)
            s_b_bpm *= 0.5f;
    }
}

/* The band smoother's own clock. These coefficients used to be fixed per call
 * (0.65 up, 0.14 down), which is a different filter at every frame rate: the
 * same look reacted twice as fast at 60 fps as at 30. MilkDrop defines its
 * constants at 30 fps and re-derives them per frame (pow(rate, fps0/fps));
 * this is the same idea with the exponential form, from the audio clock. */
static uint64_t s_fill_seen;

void vis_fill(float *bands, int nbands, float *wave, int nwave, float *level)
{
    float window[FFT_N];
    float ka, kr, dt;
    uint64_t pushed;
    int   i, b;

    make_tables();

    pthread_mutex_lock(&s_lock);
    pushed = s_frames_pushed;
    pthread_mutex_unlock(&s_lock);
    dt = (float)(pushed - s_fill_seen) / (float)BEAT_HZ;
    s_fill_seen = pushed;
    if (dt <= 0.0f) {
        /* no new audio: hold the spectrum (a paused player is frozen, not
         * faded), and do not smooth twice when two callers ask in one frame */
        ka = 0.0f;
        kr = 0.0f;
    } else {
        if (dt > 0.25f)
            dt = 0.25f;
        ka = 1.0f - expf(-dt / 0.008f);    /* 8 ms attack  */
        kr = 1.0f - expf(-dt / 0.120f);    /* 120 ms release */
    }

    /* newest FFT_N samples, oldest first */
    pthread_mutex_lock(&s_lock);
    for (i = 0; i < FFT_N; i++) {
        unsigned idx = (s_wpos + RING - FFT_N + (unsigned)i) & (RING - 1);

        window[i] = s_have ? s_ring[idx] : 0.0f;
    }
    pthread_mutex_unlock(&s_lock);

    for (i = 0; i < FFT_N; i++) {
        s_re[i] = window[i] * s_win[i];
        s_im[i] = 0.0f;
    }
    fft();

    for (b = 0; b < VIS_BANDS; b++) {
        float mag = 0.0f;
        int   k;

        for (k = s_lo[b]; k < s_hi[b]; k++) {
            float m = sqrtf(s_re[k] * s_re[k] + s_im[k] * s_im[k]);

            if (m > mag)
                mag = m;
        }
        /* normalise to the FFT's own scale, then to a 56 dB window: quiet
         * passages still move, loud ones top out */
        {
            float db = 20.0f * log10f(mag / (FFT_N / 2) + 1e-7f);
            float v  = (db + 56.0f) / 56.0f;

            if (v < 0.0f) v = 0.0f;
            if (v > 1.0f) v = 1.0f;

            /* fast attack, slow release, both from the elapsed audio time */
            if (v > s_band[b])
                s_band[b] += (v - s_band[b]) * ka;
            else
                s_band[b] += (v - s_band[b]) * kr;
        }
    }

    if (bands) {
        if (nbands > VIS_BANDS)
            nbands = VIS_BANDS;
        for (i = 0; i < nbands; i++)
            bands[i] = s_band[i];
    }

    if (wave && nwave > 0) {
        if (nwave > VIS_WAVE)
            nwave = VIS_WAVE;
        for (i = 0; i < nwave; i++) {
            int s = (int)((long)i * (FFT_N - 512) / (nwave > 1 ? nwave - 1 : 1));

            wave[i] = window[FFT_N - 512 + s];
        }
    }

    if (level) {
        float sum = 0.0f;

        for (i = 0; i < 8; i++)
            sum += s_band[i];
        *level = sum / 8.0f;
    }

    /* After the bands, so it sees this frame's spectrum. */
    beat_step();
}

void vis_beat_config(float ratio, float flux_ratio, float lockout_s,
                     float history_s)
{
    if (ratio > 1.0f && ratio < 10.0f)
        s_b_ratio = ratio;
    if (flux_ratio > 1.0f && flux_ratio < 20.0f)
        s_b_fluxr = flux_ratio;
    if (lockout_s > 0.02f && lockout_s < 3.0f)
        s_b_lock = lockout_s;
    if (history_s > 0.05f && history_s < 10.0f)
        s_b_hist = history_s;
}

void vis_beat(int *beat, float *strength, float *bpm, long *count)
{
    if (beat) {
        *beat = s_b_pending;
        s_b_pending = 0;
    }
    if (strength)
        *strength = s_b_strength;
    if (bpm)
        *bpm = s_b_bpm;
    if (count)
        *count = s_b_count;
}

/* ---- music state, once a frame ------------------------------------------
 * What a look is allowed to react to. The analysis lives here, once, so every
 * style sees the same music and no style invents its own clock (R8).
 *
 * The gain is one gain for the whole spectrum, not one per band. A per-band
 * automatic gain flattens the mix: after a few seconds every band sits at its
 * own average and a bass-heavy track looks like a hats solo. The owner's
 * requirement is the opposite - different elements answer different frequency
 * regions - so the gain lifts a quiet track (level against the level's own
 * long average) and leaves the balance of the mix intact. Per-band adaptation
 * is still there, in the onset threshold, which is where it is needed.
 */

#define MUS_GATE      0.02f   /* gain never divides by less than this */
#define MUS_GAIN_MIN  0.60f
#define MUS_GAIN_MAX  2.60f
#define MUS_LVL_UP    0.50f   /* seconds for the gain to follow a quieter passage */
#define MUS_LVL_DN    5.00f   /* and to come back down from a loud one */
#define MUS_ATT       0.012f  /* envelope attack, seconds */
#define MUS_REL       0.200f  /* envelope release, seconds */
#define MUS_ON_RATIO  1.30f   /* an onset is 30% over the band's own average */
#define MUS_ON_FLOOR  0.06f
#define MUS_ON_HOLD   0.150f  /* refractory: ~6.7 events a second */
#define MUS_ON_DECAY  7.000f  /* impulse falls to 1/e in about 140 ms */
#define MUS_AVG       0.900f  /* the band average an onset is judged against */
#define MUS_SHORT     1.200f  /* section: this much music is "now" */
#define MUS_BASE      8.000f  /* and this much is the track's baseline */
#define MUS_DWELL     2.000f  /* a section state holds at least this long. The
                               * published floors are bar-based (4 bars = 2 s at
                               * 120 BPM; Salamon's section fusion uses 8 s), so
                               * 0.6 s was well below anything musical and
                               * flickered on a track sitting on a threshold */
#define MUS_LONG      4.150f  /* per-band average behind the relative value */

static VisMusic s_music;
static float    s_m_bandavg[VIS_BANDS];
static float    s_m_env[VIS_BANDS];
static float    s_m_on[VIS_BANDS];
static float    s_m_rel[VIS_BANDS];
static float    s_m_on_at[VIS_BANDS];
static float    s_m_lvl_avg;
static float    s_m_long[VIS_BANDS];
static float    s_m_short, s_m_short_prev, s_m_base;
static float    s_m_t;                 /* decoded audio seconds */
static float    s_m_phase, s_m_pulse;

/* Flash guard (see vis_music_set_calm). Off by default: an onset is the whole
 * point of a visualizer, and this is a user's choice, not the shipped look. */
static int      s_m_calm;

/* The onset refractory, stretched under the guard.
 *
 * The limit the guard is aiming at is WCAG's 3 flashes/s, and one onset per band
 * is what a look turns into a bright frame. Holding the band's next onset off
 * for 340 ms caps that at 2.9/s before any drawing code is touched, and 0.55
 * amplitude halves the step the frame takes when one does land. Both are
 * measured, not assumed: see docs/SAFETY.md. */
#define MUS_ON_HOLD_CALM  0.34f
#define MUS_ON_AMP_CALM   0.55f
#define MUS_ATT_CALM      0.140f  /* envelope rise, seconds, under the guard */
#define MUS_REL_CALM      0.260f

void vis_music_set_calm(int on)
{
    s_m_calm = on ? 1 : 0;
}

int vis_music_calm(void)
{
    return s_m_calm;
}

/* ---- the guard's actual lever: the model the looks read -------------------
 *
 * Damping the analyser's own envelopes changed nothing measurable, because a
 * look reads the *raw* band array and the level as well - LIQUID's water is
 * driven by them directly - and those were untouched. (The first version of
 * this guard did exactly that and moved no number at all, which is how the
 * defect was found.) So the guard smooths the array every look draws from,
 * once, in the one place the model is assembled.
 * A 120 ms one-pole on a 5 Hz square cuts its swing to about a quarter, which
 * is the difference between a blink and a swell; the cost is one add and one
 * multiply per band. Visually it is a slower attack on everything, which is
 * what "fast flashing: reduced" promises and nothing more. */
#define VIS_GUARD_TAU 0.120f

static float s_g_band[VIS_BANDS];
static float s_g_level;
static int   s_g_ready;

void vis_guard_step(float *bands, int n, float *level, float dt)
{
    int   i;
    float k;

    if (!s_m_calm) {
        s_g_ready = 0;              /* off: no state carried into the next time */
        return;
    }
    if (!bands || n <= 0)
        return;
    if (n > VIS_BANDS)
        n = VIS_BANDS;
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;
    if (dt > 0.25f)
        dt = 0.25f;

    if (!s_g_ready) {               /* first frame: follow it exactly */
        for (i = 0; i < n; i++)
            s_g_band[i] = bands[i];
        s_g_level = level ? *level : 0.0f;
        s_g_ready = 1;
        return;
    }

    k = 1.0f - expf(-dt / VIS_GUARD_TAU);
    for (i = 0; i < n; i++) {
        s_g_band[i] += (bands[i] - s_g_band[i]) * k;
        bands[i] = s_g_band[i];
    }
    if (level) {
        s_g_level += (*level - s_g_level) * k;
        *level = s_g_level;
    }
}
static float    s_m_since_beat = 99.0f;
static float    s_m_dwell;
static int      s_m_state = VIS_SECTION_STEADY;
static int      s_m_sec_ready;
static uint64_t s_m_seen;
static int      s_m_ready;

static float m_clamp(float v, float lo, float hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}

/* Mean of a fractional slice of the enveloped spectrum, and the loudest onset
 * in it. Same slicing as the looks use, so 0.18 means the same band there. */
static float m_group(float lo, float hi)
{
    int   i0 = (int)(lo * (float)(VIS_BANDS - 1));
    int   i1 = (int)(hi * (float)(VIS_BANDS - 1));
    int   i, n = 0;
    float sum = 0.0f;

    if (i0 < 0) i0 = 0;
    if (i0 > VIS_BANDS - 1) i0 = VIS_BANDS - 1;
    if (i1 < i0) i1 = i0;
    if (i1 > VIS_BANDS - 1) i1 = VIS_BANDS - 1;
    for (i = i0; i <= i1; i++) {
        sum += s_m_env[i];
        n++;
    }
    return n ? sum / (float)n : 0.0f;
}

static float m_hit(float lo, float hi)
{
    int   i0 = (int)(lo * (float)(VIS_BANDS - 1));
    int   i1 = (int)(hi * (float)(VIS_BANDS - 1));
    int   i, n = 0;
    float max = 0.0f;

    if (i0 < 0) i0 = 0;
    if (i0 > VIS_BANDS - 1) i0 = VIS_BANDS - 1;
    if (i1 < i0) i1 = i0;
    if (i1 > VIS_BANDS - 1) i1 = VIS_BANDS - 1;
    for (i = i0; i <= i1; i++) {
        if (s_m_on[i] > max)
            max = s_m_on[i];
        n++;
    }
    return n ? max : 0.0f;
}

void vis_music(const float *bands, int nbands, float level, VisMusic *out)
{
    float    raw[VIS_BANDS];
    float    dt, gain, k, sum = 0.0f;
    uint64_t pushed;
    int      i, beat = 0, ns;
    float    strength = 0.0f, bpm = 0.0f;
    long     count = 0;

    if (!out)
        out = &s_music;

    ns = (nbands > 0 && nbands < VIS_BANDS) ? nbands : VIS_BANDS;
    for (i = 0; i < VIS_BANDS; i++) {
        float v = 0.0f;

        if (bands && i < ns)
            v = bands[i];
        raw[i] = m_clamp(v, 0.0f, 1.0f);
    }
    level = m_clamp(level, 0.0f, 1.0f);

    /* The clock is the audio that has actually reached the ring, exactly as
     * the beat detector keeps it: a skipped frame does not stretch the music,
     * and a paused player still lets the impulses decay. */
    pthread_mutex_lock(&s_lock);
    pushed = s_frames_pushed;
    pthread_mutex_unlock(&s_lock);
    dt = (float)(pushed - s_m_seen) / (float)BEAT_HZ;
    s_m_seen = pushed;
    if (dt <= 0.0f)
        dt = 1.0f / 60.0f;
    if (dt > 0.25f)
        dt = 0.25f;
    s_m_t += dt;

    /* automatic gain, one number for the spectrum */
    if (!s_m_ready)
        s_m_lvl_avg = level > MUS_GATE ? level : MUS_GATE;
    k = level > s_m_lvl_avg ? 1.0f - expf(-dt / MUS_LVL_UP)
                            : 1.0f - expf(-dt / MUS_LVL_DN);
    s_m_lvl_avg += (level - s_m_lvl_avg) * k;
    gain = level / (s_m_lvl_avg > MUS_GATE ? s_m_lvl_avg : MUS_GATE);
    gain = m_clamp(gain, MUS_GAIN_MIN, MUS_GAIN_MAX);

    for (i = 0; i < VIS_BANDS; i++) {
        float b = raw[i] * gain;
        float e, avg, ke, rel;

        b = m_clamp(b, 0.0f, 1.5f);
        if (!s_m_ready) {
            s_m_env[i] = b;
            s_m_bandavg[i] = b;
            s_m_long[i] = raw[i] > 0.01f ? raw[i] : 0.01f;
            s_m_on[i] = 0.0f;
            s_m_on_at[i] = 0.0f;
            sum += b;
            continue;
        }

        e   = s_m_env[i];
        avg = s_m_bandavg[i];
        /* The attack is the flashing lever, not the onset impulse: the envelope
         * follows a 12 ms rise, so a look lit from these bands snaps from dark
         * to bright inside one frame. Under the guard the rise is stretched to
         * 140 ms, which is longer than a 5 Hz half-cycle, so the same music
         * makes the frame breathe instead of blink. Measured at 5 Hz with the
         * guard on: LIQUID 30 % -> 3 % of the frame, BLOCKS 13 % -> 6 %,
         * WAVEFORM 15 % -> 15 % but its frame-to-frame step falls 3.00 -> 0.25
         * mean-luminance levels. See docs/SAFETY.md. */
        ke  = b > e ? 1.0f - expf(-dt / (s_m_calm ? MUS_ATT_CALM : MUS_ATT))
                    : 1.0f - expf(-dt / (s_m_calm ? MUS_REL_CALM : MUS_REL));
        e += (b - e) * ke;
        s_m_env[i] = e;
        s_m_bandavg[i] = avg + (b - avg) * (1.0f - expf(-dt / MUS_AVG));

        /* The relative value, MilkDrop's model: this band against its own
         * four-second average, so 1.0 is "normal for this track" and a hit
         * rides above it whatever the mix and the volume. The absolute value
         * above says which frequencies are loud; this one says which are
         * spiking, and a look can use either deliberately.
         *
         * Measured on the band before the gain, not after it: the automatic
         * gain is one linear scale on the whole spectrum, so it cancels in a
         * band-against-itself ratio, and measuring after it put the gain's own
         * swing into the answer - a band that never moved read 1.6 whenever the
         * gain moved instead of 1.0, which made the punch signal loudest on the
         * bands that were doing nothing. */
        s_m_long[i] += (raw[i] - s_m_long[i]) * (1.0f - expf(-dt / MUS_LONG));
        rel = raw[i] / (s_m_long[i] > 0.01f ? s_m_long[i] : 0.01f);
        s_m_rel[i] = m_clamp(rel, 0.0f, 6.0f);

        /* an onset is this band rising over its own average, not over the
         * mix: a kick in the low end and a ride up top are both onsets here */
        if (b > avg * MUS_ON_RATIO + MUS_ON_FLOOR && b > 0.10f &&
            s_m_t - s_m_on_at[i] > (s_m_calm ? MUS_ON_HOLD_CALM : MUS_ON_HOLD)) {
            s_m_on[i] = s_m_calm ? MUS_ON_AMP_CALM : 1.0f;
            s_m_on_at[i] = s_m_t;
        }
        s_m_on[i] *= expf(-dt * (s_m_calm ? MUS_ON_DECAY * 0.7f
                                         : MUS_ON_DECAY));
        if (s_m_on[i] < 0.002f)
            s_m_on[i] = 0.0f;
        sum += e;
    }
    s_m_ready = 1;

    /* the real detector, not a made-up tempo */
    vis_beat(&beat, &strength, &bpm, &count);
    if (beat) {
        /* A detected beat is a punch either way, but it only re-times the phase
         * when it lands near the predicted one. Pardo's real-time tracker
         * corrects inside an acceptance window and ignores events outside it;
         * a raw reset on every onset let one syncopated kick yank the whole
         * room onto a new downbeat. */
        float d = s_m_phase;              /* 0 = on the predicted beat */

        if (d < 0.30f || d > 0.85f)
            s_m_phase = 0.0f;
        /* The beat pulse is the other full-frame lever: under the guard it
         * starts lower, so a room pumping on the downbeat pumps less. */
        s_m_pulse = s_m_calm ? 0.6f : 1.0f;
        s_m_since_beat = 0.0f;
    }
    s_m_since_beat += dt;
    {
        float rate   = bpm > 20.0f ? bpm / 60.0f : 2.0f;
        float period = 1.0f / rate;
        float alive;

        if (!beat) {
            s_m_phase += dt * rate;
            while (s_m_phase >= 1.0f)
                s_m_phase -= 1.0f;
            s_m_pulse = expf(-3.5f * s_m_phase);
        }
        /* no beat for a beat and a half: the room comes to rest rather than
         * pulsing to a tempo the music has stopped playing */
        alive = 1.0f - (s_m_since_beat - period * 1.5f) / (period * 1.5f);
        s_m_pulse *= m_clamp(alive, 0.0f, 1.0f);
    }

    /* section: short-term energy against an eight-second baseline. A live
     * heuristic with hysteresis, not chorus detection. */
    {
        float e = sum / (float)VIS_BANDS;
        float de = (e - s_m_short) / dt;   /* energy slope, per second */
        float ratio;
        int   want;

        /* Seed the baseline with the first frame, or a track that starts loud
         * reads as a drop for its first several seconds while an 8 s average
         * climbs from zero. */
        if (!s_m_sec_ready) {
            s_m_short = e;
            s_m_base  = e;
            s_m_sec_ready = 1;
        }
        s_m_short_prev = s_m_short;
        s_m_short += (e - s_m_short) * (1.0f - expf(-dt / MUS_SHORT));
        s_m_base  += (e - s_m_base) * (1.0f - expf(-dt / MUS_BASE));
        ratio = s_m_short / (s_m_base > 0.06f ? s_m_base : 0.06f);

        /* Energy alone cannot tell a build from a drop: published work on EDM
         * finds the build-up's energy inside the drop's range and needs the
         * slope (and the low band) to separate them. This uses the slope. */
        if (e < 0.05f)
            want = VIS_SECTION_QUIET;
        else if (ratio > 1.40f)
            want = VIS_SECTION_DROP;
        else if (ratio > 1.08f && de > 0.020f)
            want = VIS_SECTION_BUILD;
        else
            want = VIS_SECTION_STEADY;

        if (want == s_m_state) {
            s_m_dwell = 0.0f;
        } else {
            int ok = 1;

            s_m_dwell += dt;
            /* a margin, so a track sitting on a threshold does not flicker */
            if (s_m_state == VIS_SECTION_DROP && want == VIS_SECTION_BUILD &&
                ratio > 1.30f)
                ok = 0;
            if (s_m_state == VIS_SECTION_BUILD && want == VIS_SECTION_STEADY &&
                ratio > 1.02f)
                ok = 0;
            if (ok && s_m_dwell >= MUS_DWELL) {
                s_m_state = want;
                s_m_dwell = 0.0f;
            }
        }

        out->energy  = ratio;
        out->section = s_m_state;
        (void)s_m_short_prev;
    }

    for (i = 0; i < VIS_BANDS; i++) {
        out->band[i]  = s_m_env[i];
        out->rel[i]   = s_m_rel[i];
        out->onset[i] = s_m_on[i];
    }
    out->level   = level;
    out->bass    = m_group(0.00f, 0.18f);
    out->low     = m_group(0.18f, 0.42f);
    out->mid     = m_group(0.42f, 0.68f);
    out->high    = m_group(0.68f, 1.00f);
    out->bass_hit = m_hit(0.00f, 0.18f);
    out->low_hit  = m_hit(0.18f, 0.42f);
    out->mid_hit  = m_hit(0.42f, 0.68f);
    out->high_hit = m_hit(0.68f, 1.00f);
    out->beat     = beat;
    out->strength = strength;
    out->bpm      = bpm;
    out->phase    = s_m_phase;
    out->pulse    = s_m_pulse;
    out->count    = count;

    if (out != &s_music)
        s_music = *out;
}

const VisMusic *vis_music_last(void)
{
    return &s_music;
}

const char *vis_section_name(int section)
{
    switch (section) {
    case VIS_SECTION_QUIET:  return "quiet";
    case VIS_SECTION_STEADY: return "steady";
    case VIS_SECTION_BUILD:  return "build";
    case VIS_SECTION_DROP:   return "drop";
    default:                 return "steady";
    }
}

const char *vis_style_name(int style)
{
    switch (style) {
    case VIS_STYLE_SPECTRUM: return "SPECTRUM";
    case VIS_STYLE_WAVE:     return "WAVEFORM";
    case VIS_STYLE_RADIAL:   return "RADIAL";
    case VIS_STYLE_PULSE:    return "PULSE";
    case VIS_STYLE_MIRROR:   return "MIRROR";
    case VIS_STYLE_BLOCKS:   return "BLOCKS";
    case VIS_STYLE_SCOPE:    return "SCOPE";
    case VIS_STYLE_ORBIT:    return "ORBIT";
    case VIS_STYLE_LIQUID:   return "LIQUID";
    case VIS_STYLE_NEON:     return "NEON";
    case VIS_STYLE_FLAG:     return "FLAG";
    case VIS_STYLE_DANCE:    return "DANCE";
    case VIS_STYLE_WORM:     return "WORM";
    case VIS_STYLE_WINDMILL: return "WINDMILL";
    case VIS_STYLE_DANCE2:   return "DANCE 2";
    case VIS_STYLE_DANCE3:   return "DANCE 3";
    case VIS_STYLE_RAVE:     return "RAVE DJ";
    case VIS_STYLE_TESSERACT: return "TESSERACT";
    default:                 return "SPECTRUM";
    }
}

/* What each look is, in one line, for the picker. Written from the word the
 * look is named after - the same brief the drawing is made from - so the line
 * and the picture cannot describe two different things. */
const char *vis_style_note(int style)
{
    switch (style) {
    case VIS_STYLE_SPECTRUM: return "Bands rising from the floor, one per octave.";
    case VIS_STYLE_WAVE:     return "The waveform itself, drawn as a moving trace.";
    case VIS_STYLE_RADIAL:   return "The bands again, bent into a ring around you.";
    case VIS_STYLE_PULSE:    return "A single heart that swells and dims with the kick.";
    case VIS_STYLE_MIRROR:   return "The band graph folded into its own reflection.";
    case VIS_STYLE_BLOCKS:   return "A grid of blocks that stacks up on the peaks.";
    case VIS_STYLE_SCOPE:    return "An oscilloscope: the raw signal, sweep by sweep.";
    case VIS_STYLE_ORBIT:    return "Points circling a centre, each on its own band.";
    case VIS_STYLE_LIQUID:   return "A tank of water on the floor that the bass moves.";
    case VIS_STYLE_NEON:     return "Blue neon tubing, lit brighter on the peaks.";
    case VIS_STYLE_FLAG:     return "The American flag, airborne under one light.";
    case VIS_STYLE_DANCE:    return "One dancer on a club floor, hip-hop bounce.";
    case VIS_STYLE_WORM:     return "An earthworm on the ground, head up, dancing.";
    case VIS_STYLE_WINDMILL: return "A windmill at dusk, turning faster with the beat.";
    case VIS_STYLE_DANCE2:   return "The dancer again, in snapped robot poses.";
    case VIS_STYLE_DANCE3:   return "The dancer spinning, skirt and ribbon thrown out.";
    case VIS_STYLE_RAVE:     return "A DJ from behind, a crowd in front, lasers over.";
    case VIS_STYLE_TESSERACT: return "A glass cage that blooms open on the drop.";
    default:                 return "Bands rising from the floor, one per octave.";
    }
}
