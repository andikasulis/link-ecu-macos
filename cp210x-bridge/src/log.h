#ifndef CP210X_LOG_H
#define CP210X_LOG_H

#include <stdint.h>
#include <stddef.h>

/* Timestamped line on stderr. */
void logmsg(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* "DIR    n: xx xx ..." (first 48 bytes) on stderr. */
void log_bytes(const char *dir, const uint8_t *p, size_t n);

#endif
