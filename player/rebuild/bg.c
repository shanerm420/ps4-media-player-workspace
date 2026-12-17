/* bg.c - keeping playback alive when another app comes to the front.
 *
 * THE PROBLEM THIS FILE EXISTS FOR
 * --------------------------------
 * A tone that stops the moment a game starts and a film that stops the moment
 * the quick menu opens are one bug: this app never asks the launcher to defer
 * its own suspend. The console's own media app (NPXS20113) imports
 * sceLncUtilBlockAppSuspend, sceLncUtilUnblockAppSuspend and
 * FinishSpecialResume and calls them around playback; this player imported none
 * of them, so a game in front of it was always the end of the sound. The
 * evidence is that app's published import table, collected in
 * docs/API-TYPES-2026-11-30.md §4b - a symbol list, not Sony code
 * (AGENTS.md §2).
 *
 * WHAT IS HELD, AND WHEN
 * ----------------------
 * Only while something is actually playing: a track that is running, or a film
 * that is not paused. Pausing, stopping, the end of the queue, a decoder error
 * and quitting all release it, because a title that holds a suspend deferral
 * while it does nothing is a title the console cannot put to rest. The frame
 * loop asks once a frame and this file acts only on a change, so every path
 * that stops playback releases the gate without a second hook to forget.
 *
 * The argument shape is flatz's public stub, `int (const char *service_name)`;
 * the sysroot declares none of these three, and every code is logged.
 *
 * WHAT IS NOT CLAIMED
 * -------------------
 * That a fake-signed title is granted the deferral. A refusal is logged with
 * its code and playback continues: nothing here can fail a launch. Whether the
 * gate is granted is what the next console log's `bg:` lines answer, and probe
 * v1.19 answers it on a disposable title first.
 */
#include "bg.h"

#include <stdint.h>

/* rebuild/vlog.c defines this; no header carries it. */
extern void plog(const char *fmt, ...);

#ifndef APP_HOST

/* Not in the OpenOrbis headers with a usable signature. */
extern int32_t sceLncUtilBlockAppSuspend(const char *service_name);
extern int32_t sceLncUtilTryBlockAppSuspend(const char *service_name);
extern int32_t sceLncUtilUnblockAppSuspend(const char *service_name);

/* The name the launcher attributes the deferral to. Ours, and stable: a log
 * line must be able to name which title asked. */
#define BG_SERVICE "UltimateMediaPlayer"

static int s_want  = -1;   /* -1 nothing decided yet, 0 idle, 1 playing */
static int s_gate  = -1;   /* -1 never asked, 0 held, 1 refused */
static int s_asked;        /* how many times the gate has been asked for */

void bg_boot(void)
{
    plog("bg: suspend deferral is held only while playback runs "
         "(service name \"%s\")", BG_SERVICE);
}

void bg_hold(int want)
{
    int32_t rc;

    want = want ? 1 : 0;
    if (want == s_want)
        return;
    s_want = want;

    if (want) {
        rc = sceLncUtilBlockAppSuspend(BG_SERVICE);
        if (rc != 0) {
            plog("bg: BlockAppSuspend rc=0x%08X, asking the deferring form",
                 (unsigned)rc);
            rc = sceLncUtilTryBlockAppSuspend(BG_SERVICE);
        }
        s_gate = (rc == 0) ? 0 : 1;
        s_asked++;
        plog("bg: suspend deferral %s rc=0x%08X (ask %d)",
             s_gate == 0 ? "GRANTED - a game may no longer suspend this app"
                         : "REFUSED - a game will still end the sound",
             (unsigned)rc, s_asked);
        plog("verdict: background audio %s",
             s_gate == 0
                 ? "armed - the launcher agreed to defer this app's suspend for "
                   "as long as something is playing"
                 : "not armed - this title may not defer its own suspend, so "
                   "the sound ends when another app comes to the front");
        return;
    }

    if (s_gate == 0) {
        rc = sceLncUtilUnblockAppSuspend(BG_SERVICE);
        plog("bg: UnblockAppSuspend rc=0x%08X %s", (unsigned)rc,
             rc == 0 ? "- released, the console may suspend this app again"
                     : "- the gate is still held");
        if (rc == 0)
            s_gate = -1;
    }
}

void bg_stop(void)
{
    if (s_gate != 0)
        return;
    plog("bg: UnblockAppSuspend rc=0x%08X (shutdown)",
         (unsigned)sceLncUtilUnblockAppSuspend(BG_SERVICE));
    s_gate = -1;
}

#else /* APP_HOST ---------------------------------------------------------- */

/* The desk has no launcher and no suspend: the rehearsal keeps the same frame
 * loop and the same calls, and says nothing, so the gate's output does not
 * change by one byte on the host. */
void bg_boot(void) { }
void bg_hold(int want) { (void)want; }
void bg_stop(void) { }

#endif
