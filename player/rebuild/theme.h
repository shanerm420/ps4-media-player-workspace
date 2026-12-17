#ifndef THEME_H
#define THEME_H

#include <stdint.h>

/* A skin is a place, not a hue shift: each one names a room, and the shell is
 * drawn from its ten roles. Midnight is what every earlier build shipped. */
typedef struct Theme {
    const char *name;
    uint32_t bg_top, bg_bot, surf, surf2, raise, txt, sub, mute;
    uint32_t acc, acc_d, acc2, acc3;
    /* `lip` is the hairline and highlight color. It is white on a dark
     * room and ink on a light one, which is why a light theme is a
     * material change and not an inversion. */
    uint32_t lip;
} Theme;

int          theme_count(void);
const Theme *theme_at(int i);
const Theme *theme_current(void);
int          theme_index(void);
void         theme_set(int i);

/* The colour wheel. THEME_PRESET means the room's own accents; anything else
 * rotates every accent's hue to `hue` and scales its saturation, then nudges
 * brightness until 4.5:1 holds on both card surfaces. */
#define THEME_PRESET (-1)

void     theme_pick(int hue, int sat);
void     theme_pick_clear(void);
int      theme_hue(void);          /* THEME_PRESET when the room is untouched */
int      theme_sat(void);
int      theme_is_pick(void);
uint32_t theme_wheel_rgb(int hue, int sat);  /* a swatch for the wheel itself */
int      theme_hue_of(uint32_t rgb);
int      theme_sat_of(uint32_t rgb);

#endif
