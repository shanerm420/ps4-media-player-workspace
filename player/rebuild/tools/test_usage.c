/* test_usage.c - the one-message promise, run as a sequence of launches.
 *
 * The owner's requirement, in his words: "make a system so it only logs a
 * system one time ... if someone installs it multiple times we don't get
 * multiple logs saying the same thing".
 *
 * On the host there is no network, so what this test proves is the part that
 * decides whether a request would be made at all - the install id and the
 * `counted` marker, in the same order the console uses. Each call to
 * usage_boot() is one app launch.
 *
 * Usage: test_usage <temp-dir>
 */
#include "remote.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* remote.c calls this; on the console it is the real logger. */
void app_log_line(const char *line)
{
    printf("    log| %s\n", line);
}

static const char *dir;
static int failures, checks;

static void ok(int cond, const char *what)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static int exists(const char *name)
{
    char path[512];
    struct stat st;

    snprintf(path, sizeof(path), "%s/%s", dir, name);
    return stat(path, &st) == 0;
}

static void wipe(void)
{
    char path[512];

    snprintf(path, sizeof(path), "%s/install.id", dir);
    remove(path);
    snprintf(path, sizeof(path), "%s/counted", dir);
    remove(path);
}

int main(int argc, char **argv)
{
    dir = argc > 1 ? argv[1] : "/tmp/ump-usage-test";
    mkdir(dir, 0777);
    setenv("UMP_DATA_DIR", dir, 1);

    usage_set_context("v1.78-test", "1.78", "12.52", 1);

    printf("usage: a clean install, first launch\n");
    wipe();
    usage_boot();
    ok(exists("install.id"), "first launch writes an install id");
    ok(!usage_counted(), "first launch is not counted (host has no network)");

    printf("usage: the same install, second launch\n");
    usage_boot();
    ok(!usage_counted(), "second launch does not claim to have counted");

    printf("usage: a reinstall over itself, marker present\n");
    {
        char path[512];
        FILE *f;

        snprintf(path, sizeof(path), "%s/counted", dir);
        f = fopen(path, "wb");
        ok(f != NULL, "marker can be written");
        if (f) {
            fputs("2026-11-29\n", f);
            fclose(f);
        }
    }
    usage_boot();
    ok(usage_counted(), "a counted install reports itself as counted");
    ok(strstr(usage_status(), "counted") != NULL, "status says counted");

    printf("usage: id survives the reinstall\n");
    {
        char path[512], before[64] = "", after[64] = "";
        FILE *f;

        snprintf(path, sizeof(path), "%s/install.id", dir);
        f = fopen(path, "rb");
        if (f) {
            if (!fgets(before, sizeof(before), f))
                before[0] = 0;
            fclose(f);
        }
        usage_boot();
        snprintf(after, sizeof(after), "%s", usage_install_id());
        ok(before[0] && !strncmp(before, after, 8),
           "the same install id is reused, not regenerated");
    }

    printf("usage: a hand-damaged id is replaced, not trusted\n");
    {
        char path[512];
        FILE *f;

        snprintf(path, sizeof(path), "%s/counted", dir);
        remove(path);
        snprintf(path, sizeof(path), "%s/install.id", dir);
        f = fopen(path, "wb");
        if (f) {
            fputs("x\n", f);
            fclose(f);
        }
        usage_boot();
        ok(strlen(usage_install_id()) >= 8, "a short id is replaced by a real one");
        ok(exists("install.id"), "the replacement id is written");
    }

    printf("usage: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
