/* bg.h - playback that survives another app coming to the front.
 *
 * Three calls, one rule: hold the launcher's suspend deferral while something
 * is playing, release it the moment nothing is. bg.c carries the evidence. */
#ifndef BG_H
#define BG_H

/* Once, after the audio port is open: says whether the console's own music
 * player already owns the mix, so a log says what we walked into. */
void bg_boot(void);

/* Once a frame with the truth about playback. Acts only on a change. */
void bg_hold(int want);

/* At shutdown, before the port closes: drops whatever is still held. */
void bg_stop(void);

#endif
