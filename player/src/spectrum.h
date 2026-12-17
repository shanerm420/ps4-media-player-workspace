/* spectrum.h - audio analysis for the music visualizations.
 *
 * The audio thread pushes the samples it is about to hear; the UI asks for a
 * band spectrum and a waveform once a frame. Everything is in sync with the
 * music by construction: the data is the music.
 */
#ifndef SPECTRUM_H
#define SPECTRUM_H

#define VIS_BANDS 32
#define VIS_WAVE  160

#define VIS_STYLE_SPECTRUM 0
#define VIS_STYLE_WAVE     1
#define VIS_STYLE_RADIAL   2
#define VIS_STYLE_PULSE    3
#define VIS_STYLE_MIRROR   4
#define VIS_STYLE_BLOCKS   5
#define VIS_STYLE_SCOPE    6
#define VIS_STYLE_ORBIT    7
#define VIS_STYLE_LIQUID   8   /* shallow water tank in glass, driven by the music */
#define VIS_STYLE_NEON     9   /* the icon's blue neon tube */
#define VIS_STYLE_FLAG    10   /* stars and stripes, lit by the music */
#define VIS_STYLE_DANCE   11   /* hip-hop dancer, painted */
#define VIS_STYLE_WORM    12   /* the worm, painted */
#define VIS_STYLE_WINDMILL 13  /* the windmill, painted */
#define VIS_STYLE_DANCE2  14   /* robot dancer */
#define VIS_STYLE_DANCE3  15   /* spinning dancer */
#define VIS_STYLE_RAVE    16   /* DJ seen from behind, crowd in front */
#define VIS_STYLE_TESSERACT 17 /* cage that blooms, emblem trapped in it */
#define VIS_STYLE_COUNT   18

/* Called from the audio thread with interleaved stereo at 48 kHz. */
void vis_push(const float *stereo, int frames);

/* Copies up to VIS_BANDS band levels (0..1) and VIS_WAVE waveform samples
 * (-1..1), plus the overall level (0..1). Safe to call every frame. */
void vis_fill(float *bands, int nbands, float *wave, int nwave, float *level);

const char *vis_style_name(int style);

/* One line saying what the look is, in the same words the look was built from.
 * The owner asked for this on 2026-11-27: a list of eighteen names told him
 * nothing about what he was choosing. */
const char *vis_style_note(int style);

/* ---- beat ---------------------------------------------------------------
 * A cheap detector on the bands vis_fill() already computes: bass energy
 * against its own running average, with the rise across the low half of the
 * spectrum as a second vote. It runs inside vis_fill(), costs one pass over 32 floats, and
 * changes nothing that already reads these bands - a visualizer opts in by
 * calling vis_beat(). */

/* Thresholds, in the order they appear in config.ini. Defaults are the values
 * below, so a caller that never configures it still gets working detection. */
void vis_beat_config(float ratio, float flux_ratio, float lockout_s,
                     float history_s);

/* beat is cleared by the call: 1 means a beat landed since the last read.
 * strength is how far over the threshold the strongest of the two signals is at
 * this moment, so 1.0 means "a beat is happening" and 2.0 is twice that. bpm
 * is 0 until there are enough intervals to judge, and
 * count is the number of beats since the app started. Any pointer may be NULL. */
void vis_beat(int *beat, float *strength, float *bpm, long *count);

/* ---- music state, once a frame ------------------------------------------
 * vis_fill() hands over the raw spectrum. vis_music() turns one frame of it
 * into the signals a look actually needs, and it is the only place those are
 * computed: per-band levels with automatic gain and separate attack/release,
 * a per-band onset impulse with the 150 ms refractory the graphics standard
 * asks for, four group meters, the real beat with its phase, and a live
 * section state. It advances on the audio clock, so a paused player settles
 * instead of drifting.
 *
 * Call it once per frame, after vis_fill(), with the raw bands that call just
 * produced. The result is copied into UiModel; the looks read the model.
 */

#define VIS_SECTION_QUIET  0   /* breakdown: the mix has dropped away */
#define VIS_SECTION_STEADY 1   /* the body of the track */
#define VIS_SECTION_BUILD  2   /* energy rising over its own baseline */
#define VIS_SECTION_DROP   3   /* well over it: the drop */

typedef struct {
    float band[VIS_BANDS];    /* gained, enveloped level, 0..1.5 */
    float rel[VIS_BANDS];     /* band against its own ~4 s average: 1 = normal,
                               * >1 = spiking. MilkDrop's "bass", not "bass_att" */
    float onset[VIS_BANDS];   /* per-band onset impulse, 0..1 */
    float level;              /* the frame's own overall level, 0..1 */
    float bass, low, mid, high;            /* group envelopes, 0..1.5 */
    float bass_hit, low_hit, mid_hit, high_hit;  /* group onsets, 0..1 */
    int   beat;               /* 1 only on the frame a beat landed */
    float strength;           /* how far over the threshold that beat was */
    float bpm;                /* 0 until there are enough intervals */
    float phase;              /* 0..1 through the current beat */
    float pulse;              /* 1 on a beat, falling before the next */
    long  count;              /* beats since launch */
    int   section;            /* VIS_SECTION_* */
    float energy;             /* short-term over baseline, 1 = steady */
} VisMusic;

void vis_music(const float *bands, int nbands, float level, VisMusic *out);

/* The flash guard: "fast flashing -> reduced" in Settings.
 *
 * On, every band's onset impulse is held off for 340 ms instead of the normal
 * refractory and starts at 55 % amplitude, and the beat pulse starts at 60 %.
 * It is a property of the analysis rather than of any look, so all eighteen
 * respond and no look's drawing code carries a special case. Off by default:
 * the shipped look is the one that was measured, and this is a choice a user
 * makes knowing that it exists - which is what the notice says. */
void vis_music_set_calm(int on);
int  vis_music_calm(void);

/* Smooths the raw bands and the level in place while the guard is on, and does
 * nothing when it is off. Call once per frame on the model's own arrays,
 * before vis_music() and before anything draws. dt is the frame time in
 * seconds; a value <= 0 is read as 1/60. */
void vis_guard_step(float *bands, int n, float *level, float dt);

/* The state vis_music() last produced, for callers that report rather than
 * draw (the per-second log). Never NULL. */
const VisMusic *vis_music_last(void);

const char *vis_section_name(int section);

#endif /* SPECTRUM_H */
