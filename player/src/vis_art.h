/* vis_art.h - the painted visualizations (see vis_art.c). */
#ifndef VIS_ART_H
#define VIS_ART_H

#include <SDL2/SDL.h>
#include "ui.h"

/* Draws the style into a pixel canvas and blits it. Returns 1 if this module
 * owns the style, so the caller knows not to draw it again. */
int vis_art_draw(SDL_Renderer *r, const UiModel *m, int style,
                 int x, int y, int w, int h);

/* The resolution step this module is painting at: 1 full, 2 half, 3 a third.
 * The measurement line reports it, and the canvas is the frame size divided by
 * it, so the log says what a frame time was actually bought with. */
int vis_art_step(void);

/* What the whole frame cost, called once per frame by main. The ladder judges
 * this rather than the look's own drawing, because on the console the flush and
 * the flip are more than half of a frame. Ignored on frames that drew no look. */
void vis_art_frame_ms(double frame_ms);

/* Pins the quality step (1 full, 2 half, 3 a third) so a reduced path can be
 * measured deliberately; 0 gives the decision back to the ladder. */
void vis_art_force_step(int step);

#ifdef ULTIMATE_DIAG
/* ---- the escalating stress scene (diagnostic build only) ------------------
 * One picture whose element counts double stage by stage, so the frame time
 * climbs in named steps: bars, floor lights, spheres, beams, dust, then the
 * whole-frame passes (reflection, fog, extra overdraw). A stage's number is what
 * a log names when the console stops keeping up.
 *
 * Behind the flag on purpose: this is test code, and test code must not sit in
 * the shipping renderer. It did for an hour, and the visualizer gate felt it -
 * every look measured about 8% slower with 300 lines of unused diagnostic code
 * linked beside them. */

/* How many stages there are. */
int vis_art_stress_stages(void);

/* Draws one stage full-frame and blits it. `stage` must be in range. */
int vis_art_stress(SDL_Renderer *r, const UiModel *m, int stage,
                   int x, int y, int w, int h);

/* The counts a stage draws, in this order: bars, glows, balls, beams, stars,
 * reflect, fog, overdraw. Returns 0 for a stage out of range. */
void vis_art_stress_spec(int stage, int *out8);

/* One short phrase for the stage, e.g. "plus a reflection pass". */
const char *vis_art_stress_note(int stage);
#endif /* ULTIMATE_DIAG */

/* High-water mark of the paint canvas, in bytes: the largest single buffer the
 * visualizers allocate, and the number the end-of-run memory line reports. */
size_t vis_art_mem_peak(void);

/* Throws away every baked layer: called when something the caches were built
 * from has changed - a config reload (R3), the skin, or a quality limit. The
 * canvas size is watched by the caches themselves, so a quality step that
 * changes it rebakes on its own. */
void vis_art_cache_invalidate(void);

#endif
