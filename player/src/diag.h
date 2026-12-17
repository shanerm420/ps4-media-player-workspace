/* diag.h - the one-trip diagnostic build.
 *
 * Compiled only when the build is asked for it (`make DIAG=1`), which defines
 * ULTIMATE_DIAG. A normal build has no diagnostic code in it at all: the
 * function below is not declared, the call site in main.c is not compiled, and
 * src/diag.c produces an empty object.
 */
#ifndef DIAG_H
#define DIAG_H

#include <SDL2/SDL.h>

#ifdef ULTIMATE_DIAG
/* Runs the measurement walk once, before the main loop starts, then returns and
 * lets the app behave normally. `w`/`h` are the renderer's real output size, and
 * `max_step` is the top of the quality ladder from config. */
void diag_run(SDL_Renderer *ren, int w, int h, int max_step);
#endif

#endif /* DIAG_H */
