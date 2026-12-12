/* Thread-safe byte queue (one producer, one consumer). */
#ifndef CP210X_RING_H
#define CP210X_RING_H

#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t size;       /* allocated bytes = capacity + 1 */
    size_t head, tail; /* head: next write, tail: next read */
    pthread_mutex_t mu;
    pthread_cond_t cv;
} ring;

/* Returns 0 on success, -1 if the buffer can't be allocated. */
int ring_init(ring *r, size_t capacity);
void ring_free(ring *r);

/* Queue n bytes; returns how many did NOT fit (dropped). */
size_t ring_put(ring *r, const uint8_t *p, size_t n);

/* Take up to max bytes; if empty, waits up to wait_ms first. Returns bytes taken. */
size_t ring_get(ring *r, uint8_t *out, size_t max, int wait_ms);

size_t ring_used(ring *r);

/* Discard everything queued. */
void ring_clear(ring *r);

#endif
