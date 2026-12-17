/* remote.h - the one message this app sends, and nothing else.
 *
 * Rewritten 2026-11-29 (v178). What used to live here is gone on the owner's
 * instruction: the self-updater (check, download, install) and the log upload.
 * Updates are packages the owner installs; the app never fetches or installs
 * one. The log stays on the console.
 *
 * What is left is a single anonymous count: the first time this copy runs, it
 * says "this install exists" once, and records that it did so. It never sends
 * again - not on the next launch, not after reinstalling over itself, not after
 * an update. The count is what tells the owner how many people actually use the
 * app; a log per launch could not, because one person who runs it daily would
 * look like three hundred people a year.
 *
 * The three facts that make it one-per-install and not one-per-launch:
 *   1. a random install id, written once to install.id and reused after that;
 *   2. a `counted` marker written only after the server answers 2xx;
 *   3. no other caller - nothing else in the app can start a request.
 * See docs/PRIVACY.md for the same words a user reads on the Help screen.
 */

#ifndef REMOTE_H
#define REMOTE_H

void usage_set_context(const char *build, const char *version,
                       const char *firmware, int neo);

/* Call once, after config is loaded. At most one request per launch, and none
 * at all when `[net] counting = 0`, when no count_url is set, or when this
 * install has already been counted. */
void usage_boot(void);

/* One short line for Settings and Help: "counted 29 Nov", "not counted yet",
 * "counting...", "off", "no address". */
const char *usage_status(void);

/* 1 when this install's one message has been accepted. */
int usage_counted(void);

/* The install id, for the transparency text: shown shortened, never whole. */
const char *usage_install_id(void);

#endif
