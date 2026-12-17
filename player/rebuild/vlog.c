/* vlog.c - the console video module calls plog()/plog_result()/plog_perf().
 * This is the only door it has into this app's one log file, so every line the
 * decoder writes lands next to the app's own lines with the same timestamp. */
#include <stdarg.h>
#include <stdio.h>

void app_log_line(const char *line);

static void vlog_v(const char *fmt, va_list ap)
{
    char b[512];

    vsnprintf(b, sizeof(b), fmt, ap);
    app_log_line(b);
}

/* appcfg.c and compat.c speak applog.h's API. The rebuild keeps one log -
 * player.log - so every line from those files lands here instead of opening a
 * second file the owner would have to find. */
static const char *level_name(int level)
{
    switch (level) {
    case 0:  return "ERROR";
    case 1:  return "WARN";
    case 2:  return "INFO";
    default: return "DEBUG";
    }
}

/* The log schema is `[uptime] LEVEL tag message`. This rebuild routes other
 * modules through app_log_line(), and until 2026-11-29 that meant the level and
 * the tag were dropped on the way: `config loaded ...` arrived with no `config`,
 * so the migration check could not be grepped. Found by -Wunused-parameter. */
void log_msg(int level, const char *tag, const char *fmt, ...)
{
    char b[512];
    char out[560];
    va_list ap;

    va_start(ap, fmt);
    vsnprintf(b, sizeof(b), fmt, ap);
    va_end(ap);
    snprintf(out, sizeof(out), "%s %s %s", level_name(level),
             (tag && tag[0]) ? tag : "-", b);
    app_log_line(out);
}

void plog(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vlog_v(fmt, ap);
    va_end(ap);
}

void plog_result(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vlog_v(fmt, ap);
    va_end(ap);
}

void plog_perf(const char *fmt, ...)
{
    va_list ap;

    va_start(ap, fmt);
    vlog_v(fmt, ap);
    va_end(ap);
}
