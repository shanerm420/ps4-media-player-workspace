/* diag_stubs.c - what the diagnostic walk touches that a PC does not have.
 *
 * The walk itself (src/diag.c) is platform-free: it draws through SDL and asks
 * for band data the same way the app does. What it also asks for is the PS4
 * decoder and the PS4 audio port. This file answers those with honest nulls so
 * the walk can be executed, and its looping, its formatting and its memory
 * behaviour checked, on the host.
 *
 * Nothing here produces a number that may be reported. `video_open` fails on
 * purpose: on a PC there is no console decoder, so the walk logs its SKIP line
 * and the video branch is not pretended to have run.
 */
#include <stdint.h>
#include <string.h>

#include "audio_core.h"
#include "audio_out_orbis.h"
#include "video_orbis.h"

int  video_open(const char *path)            { (void)path; return -1; }
void video_close(void)                       { }
int  video_step(void)                        { return 0; }
const uint8_t *video_frame(int *w, int *h, int *serial)
{
    if (w) *w = 0;
    if (h) *h = 0;
    if (serial) *serial = 0;
    return 0;
}
int  video_read_audio(float *stereo, int max_frames)
{
    (void)stereo; (void)max_frames;
    return 0;
}
double      video_position_sec(void)         { return 0.0; }
double      video_duration_sec(void)         { return 0.0; }
const char *video_format_note(void)          { return "none (host rehearsal)"; }
void        video_set_paused(int paused)     { (void)paused; }
void        video_seek(double seconds)       { (void)seconds; }
const char *video_last_error(void)           { return "no decoder on the host"; }

int  aout_open(int sample_rate, int frames_per_block)
{
    (void)sample_rate; (void)frames_per_block;
    return -1;
}
int  aout_push_s16(const int16_t *pcm)       { (void)pcm; return 0; }
int  aout_block_frames(void)                 { return 1024; }
int  aout_is_open(void)                      { return 0; }
void aout_close(void)                        { }

void audio_to_s16(const float *in, int16_t *out, int samples)
{
    int i;

    for (i = 0; i < samples; i++) {
        float v = in[i];

        if (v > 1.0f)  v =  1.0f;
        if (v < -1.0f) v = -1.0f;
        out[i] = (int16_t)(v * 32767.0f);
    }
}
