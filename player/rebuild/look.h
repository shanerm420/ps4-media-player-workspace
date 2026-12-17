/* look.h - the one look the rebuild is built around. Every other look will be
 * derived from it, so its layers, its band mapping and its budget are the
 * reference. */
#ifndef LOOK_H
#define LOOK_H

#include <stdint.h>
#include "draw.h"

#define LOOK_BANDS 48

typedef struct {
    float band[LOOK_BANDS];   /* 0..1, log-spaced, bass first */
    float level;              /* 0..1 overall loudness */
    float beat;               /* 0..1, decays over ~150 ms */
    float t;                  /* seconds */
} LookAudio;

/* The look set: one vtable entry per look, in the order the app cycles them.
 * The first is the reference; every other look is built on the same tools, so
 * they share the grade, the canvas and the budget. */
typedef uint32_t *(*LookFn)(int w, int h, const LookAudio *a);

int         look_count(void);
const char *look_name(int i);
uint32_t   *look_render(int i, int w, int h, const LookAudio *a);

/* Draws PULSE into an internal small buffer and hands back that buffer so the
 * caller can scale it. Returns the buffer, or NULL if not ready yet. */
uint32_t *look_pulse_render(int w, int h, const LookAudio *a);
uint32_t *look_spectrum_render(int w, int h, const LookAudio *a);
uint32_t *look_radial_render(int w, int h, const LookAudio *a);
uint32_t *look_waveform_render(int w, int h, const LookAudio *a);
uint32_t *look_mirror_render(int w, int h, const LookAudio *a);
uint32_t *look_blocks_render(int w, int h, const LookAudio *a);
uint32_t *look_scope_render(int w, int h, const LookAudio *a);
uint32_t *look_orbit_render(int w, int h, const LookAudio *a);
uint32_t *look_liquid_render(int w, int h, const LookAudio *a);
uint32_t *look_neon_render(int w, int h, const LookAudio *a);
uint32_t *look_flag_render(int w, int h, const LookAudio *a);
uint32_t *look_dance_render(int w, int h, const LookAudio *a);
uint32_t *look_worm_render(int w, int h, const LookAudio *a);
uint32_t *look_windmill_render(int w, int h, const LookAudio *a);
uint32_t *look_dance2_render(int w, int h, const LookAudio *a);
uint32_t *look_dance3_render(int w, int h, const LookAudio *a);
uint32_t *look_rave_render(int w, int h, const LookAudio *a);
uint32_t *look_tesseract_render(int w, int h, const LookAudio *a);
uint32_t *look_aurora_render(int w, int h, const LookAudio *a);
uint32_t *look_rain_render(int w, int h, const LookAudio *a);
uint32_t *look_solar_render(int w, int h, const LookAudio *a);
uint32_t *look_circuit_render(int w, int h, const LookAudio *a);
uint32_t *look_synthwave_render(int w, int h, const LookAudio *a);

/* Bilinear upscale, used for both the full-screen look and its thumbnail. */
void look_blit(Canvas *c, const uint32_t *src, int sw, int sh,
               int x, int y, int w, int h);

#endif
