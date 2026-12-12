#include "log.h"

#include <stdarg.h>
#include <stdio.h>
#include <time.h>

#define DUMP_MAX_BYTES 48

void logmsg(const char *fmt, ...) {
    char ts[16];
    time_t now = time(NULL);
    struct tm tm;
    strftime(ts, sizeof ts, "%H:%M:%S", localtime_r(&now, &tm));
    fprintf(stderr, "[%s] ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

void log_bytes(const char *dir, const uint8_t *p, size_t n) {
    fprintf(stderr, "%s %4zu:", dir, n);
    for (size_t i = 0; i < n && i < DUMP_MAX_BYTES; i++) fprintf(stderr, " %02x", p[i]);
    fputs(n > DUMP_MAX_BYTES ? " ...\n" : "\n", stderr);
}
