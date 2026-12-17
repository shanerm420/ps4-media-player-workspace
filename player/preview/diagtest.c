/* diagtest.c - run the console diagnostic walk once, on a PC.
 *
 * The point is not the numbers (a desktop is not a PS4, and the video branch is
 * stubbed out): it is that the walk's loop, its 57 cells, its thermal comparison
 * and its log formatting all execute without crashing before the package costs a
 * console trip. The console build of the same source is the measurement.
 *
 *   make -C preview diagtest && ./preview/build/diagtest
 */
#include <SDL2/SDL.h>
#include <stdio.h>

#include "applog.h"
#include "diag.h"

int main(int argc, char **argv)
{
    SDL_Window   *win;
    SDL_Renderer *ren;
    int           w = 1280, h = 720;
    int           rc;

    if (argc > 2) {
        w = SDL_atoi(argv[1]);
        h = SDL_atoi(argv[2]);
    }
    if (w < 320) w = 320;
    if (h < 240) h = 240;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "diagtest: SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    win = SDL_CreateWindow("diagtest", 0, 0, w, h, SDL_WINDOW_HIDDEN);
    if (!win) {
        fprintf(stderr, "diagtest: window: %s\n", SDL_GetError());
        return 1;
    }
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        fprintf(stderr, "diagtest: renderer: %s\n", SDL_GetError());
        return 1;
    }

    printf("diagtest: canvas %dx%d, no log file on the host, lines on stderr\n", w, h);
    fflush(stdout);

    diag_run(ren, w, h, 3);

    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("diagtest: walk finished\n");
    rc = 0;
    return rc;
}
