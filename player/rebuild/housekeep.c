/* housekeep.c - keep a folder from growing without bound.
 *
 * The app writes one screenshot per touchpad press in the creative screens.
 * That is a feature a person can lean on, and it is also the only place the app
 * writes files whose number grows with use. This keeps the newest `keep` of a
 * named family and removes the rest, so the folder has a ceiling that is a
 * setting rather than a hope.
 *
 * Removal is by exact name after reading the directory; nothing outside the
 * prefix/suffix family is touched, and an unreadable directory is reported
 * rather than guessed at.
 */
#include "housekeep.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>

#define HOUSE_MAX 256
#define HOUSE_NAME 64

int house_prune(const char *dir, const char *prefix, const char *suffix, int keep)
{
    DIR           *d;
    struct dirent *e;
    char           name[HOUSE_MAX][HOUSE_NAME];
    int            n = 0, i, removed = 0;
    size_t         plen, slen;

    if (!dir || !prefix || keep <= 0)
        return 0;
    slen = suffix ? strlen(suffix) : 0;
    plen = strlen(prefix);
    d = opendir(dir);
    if (!d)
        return -1;
    while ((e = readdir(d)) != NULL && n < HOUSE_MAX) {
        size_t len = strlen(e->d_name);

        if (len > HOUSE_NAME - 1)
            continue;
        if (strncmp(e->d_name, prefix, plen))
            continue;
        if (slen && (len < slen || strcmp(e->d_name + len - slen, suffix)))
            continue;
        snprintf(name[n], sizeof(name[n]), "%.63s", e->d_name);
        n++;
    }
    closedir(d);

    /* Names are written zero-padded, so lexicographic order is age order. The
     * insertion sort is deliberate: the list is tiny and this has no allocation
     * to fail on a console. */
    for (i = 1; i < n; i++) {
        char key[HOUSE_NAME];
        int  j = i - 1;

        memcpy(key, name[i], HOUSE_NAME);
        while (j >= 0 && strcmp(name[j], key) > 0) {
            memcpy(name[j + 1], name[j], HOUSE_NAME);
            j--;
        }
        memcpy(name[j + 1], key, HOUSE_NAME);
    }

    for (i = 0; i < n - keep; i++) {
        char path[512];

        snprintf(path, sizeof(path), "%.400s/%.60s", dir, name[i]);
        if (remove(path) == 0)
            removed++;
    }
    return removed;
}
