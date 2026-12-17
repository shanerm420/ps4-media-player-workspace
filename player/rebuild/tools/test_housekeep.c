/* test_housekeep.c - the retention contract, exercised on a real folder. */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../housekeep.h"

static int g_pass, g_fail;

static void ok(int cond, const char *what, const char *detail)
{
    if (cond) {
        g_pass++;
        printf("  ok   %s%s%s\n", what, detail && *detail ? " - " : "",
               detail ? detail : "");
    } else {
        g_fail++;
        printf("  FAIL %s%s%s\n", what, detail && *detail ? " - " : "",
               detail ? detail : "");
    }
}

static void put(const char *dir, const char *name)
{
    char path[512];
    FILE *f;

    snprintf(path, sizeof(path), "%.400s/%.60s", dir, name);
    f = fopen(path, "wb");
    if (f) {
        fputs("x", f);
        fclose(f);
    }
}

static int count(const char *dir, const char *prefix, const char *suffix)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int n = 0;

    if (!d)
        return -1;
    while ((e = readdir(d)) != NULL) {
        size_t len = strlen(e->d_name), sl = strlen(suffix);

        if (strncmp(e->d_name, prefix, strlen(prefix)))
            continue;
        if (len >= sl && !strcmp(e->d_name + len - sl, suffix))
            n++;
    }
    closedir(d);
    return n;
}

static int has(const char *dir, const char *name)
{
    char path[512];
    struct stat st;

    snprintf(path, sizeof(path), "%.400s/%.60s", dir, name);
    return stat(path, &st) == 0;
}

int main(void)
{
    char dir[] = "/tmp/housekeep-XXXXXX";
    char sub[600];
    int i;

    printf("housekeep - the shots folder has a ceiling\n");
    if (!mkdtemp(dir)) {
        printf("  FAIL could not make a scratch folder\n1 passed, 1 failed\n");
        return 1;
    }
    for (i = 1; i <= 20; i++) {
        char n[32];

        snprintf(n, sizeof(n), "shot-%04d.bmp", i);
        put(dir, n);
    }
    put(dir, "shot-notes.txt");        /* right prefix, wrong suffix */
    put(dir, "library.txt");           /* not ours at all */

    ok(house_prune(dir, "shot-", ".bmp", 5) == 15, "fifteen old frames removed", "");
    ok(count(dir, "shot-", ".bmp") == 5, "five frames remain", "");
    ok(has(dir, "shot-0020.bmp"), "the newest is kept", "");
    ok(has(dir, "shot-0016.bmp"), "the fifth newest is kept", "");
    ok(!has(dir, "shot-0015.bmp"), "the sixth newest is gone", "");
    ok(has(dir, "shot-notes.txt"), "a different suffix is untouched", "");
    ok(has(dir, "library.txt"), "an unrelated file is untouched", "");

    ok(house_prune(dir, "shot-", ".bmp", 5) == 0, "a second pass removes nothing", "");
    ok(house_prune(dir, "shot-", ".bmp", 0) == 0, "zero means keep everything", "");
    ok(count(dir, "shot-", ".bmp") == 5, "and nothing was lost", "");
    ok(house_prune(dir, "shot-", ".bmp", 99) == 0, "a ceiling above the count is harmless", "");
    ok(house_prune("/tmp/housekeep-does-not-exist", "shot-", ".bmp", 5) == -1,
       "an unreadable folder is reported, not guessed", "");

    snprintf(sub, sizeof(sub), "rm -f %.400s/*", dir);
    if (system(sub) != 0)
        printf("  note: scratch cleanup left files in %s\n", dir);
    rmdir(dir);

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    return g_fail ? 1 : 0;
}
