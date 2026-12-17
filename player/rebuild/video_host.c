/* video_host.c - the desk rehearsal has no AvPlayer and no hardware decoder.
 * Every call answers honestly: no frame, and a note the screen prints where
 * the picture would be. The console build links the real module instead. */
#include "video_orbis.h"

static const char *const k_note =
    "This desk build has no video decoder - the console plays this file.";

int video_open(const char *path)
{
    (void)path;
    return -1;
}

void video_close(void) {}

int video_step(void)
{
    return 0;
}

const uint8_t *video_frame(int *w, int *h, int *serial)
{
    if (w) *w = 0;
    if (h) *h = 0;
    if (serial) *serial = 0;
    return 0;
}

int video_read_audio(float *stereo, int max_frames)
{
    (void)stereo;
    (void)max_frames;
    return 0;
}

double video_position_sec(void) { return 0.0; }
double video_duration_sec(void) { return 0.0; }

const char *video_format_note(void) { return k_note; }

void video_set_paused(int paused) { (void)paused; }
void video_seek(double seconds) { (void)seconds; }
void video_set_picture(int saturation, int sharpness)
{
    (void)saturation;
    (void)sharpness;
}

const char *video_last_error(void) { return k_note; }

int video_left_players(void) { return 0; }
unsigned long long video_rgba_bytes(void) { return 0; }

void video_mem_stats(int *blocks, unsigned long long *bytes)
{
    if (blocks) *blocks = 0;
    if (bytes) *bytes = 0;
}
