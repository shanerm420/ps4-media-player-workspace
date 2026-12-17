/* housekeep.h - bounded folders. See housekeep.c. */
#ifndef HOUSEKEEP_H
#define HOUSEKEEP_H

/* Keep at most `keep` entries of `dir` whose name starts with `prefix` and ends
 * with `suffix`; delete the oldest by name (the app writes zero-padded names).
 * Returns how many files were removed, 0 when there was nothing to do, and -1
 * when the directory cannot be read. `keep` <= 0 removes nothing: a caller that
 * means "off" has already decided not to write. */
int house_prune(const char *dir, const char *prefix, const char *suffix, int keep);

#endif
