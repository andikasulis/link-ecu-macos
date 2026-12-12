#include "ring.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

#define NSEC_PER_SEC 1000000000L
#define NSEC_PER_MSEC 1000000L

int ring_init(ring *r, size_t capacity) {
    memset(r, 0, sizeof *r);
    r->size = capacity + 1; /* one slot stays free to tell full from empty */
    r->data = malloc(r->size);
    if (!r->data) return -1;
    pthread_mutex_init(&r->mu, NULL);
    pthread_cond_init(&r->cv, NULL);
    return 0;
}

void ring_free(ring *r) {
    free(r->data);
    r->data = NULL;
    pthread_mutex_destroy(&r->mu);
    pthread_cond_destroy(&r->cv);
}

static size_t used_locked(const ring *r) {
    return (r->head + r->size - r->tail) % r->size;
}

size_t ring_put(ring *r, const uint8_t *p, size_t n) {
    pthread_mutex_lock(&r->mu);
    size_t room = r->size - 1 - used_locked(r);
    size_t take = n < room ? n : room;
    for (size_t done = 0; done < take;) {
        size_t chunk = r->size - r->head; /* contiguous space up to the end */
        if (chunk > take - done) chunk = take - done;
        memcpy(r->data + r->head, p + done, chunk);
        r->head = (r->head + chunk) % r->size;
        done += chunk;
    }
    if (take > 0) pthread_cond_signal(&r->cv);
    pthread_mutex_unlock(&r->mu);
    return n - take;
}

static void wait_nonempty_locked(ring *r, int wait_ms) {
    if (wait_ms <= 0 || r->head != r->tail) return;
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_nsec += (long)wait_ms * NSEC_PER_MSEC;
    ts.tv_sec += ts.tv_nsec / NSEC_PER_SEC;
    ts.tv_nsec %= NSEC_PER_SEC;
    while (r->head == r->tail) {
        if (pthread_cond_timedwait(&r->cv, &r->mu, &ts) != 0) break; /* timed out */
    }
}

size_t ring_get(ring *r, uint8_t *out, size_t max, int wait_ms) {
    pthread_mutex_lock(&r->mu);
    wait_nonempty_locked(r, wait_ms);
    size_t avail = used_locked(r);
    size_t take = max < avail ? max : avail;
    for (size_t done = 0; done < take;) {
        size_t chunk = r->size - r->tail;
        if (chunk > take - done) chunk = take - done;
        memcpy(out + done, r->data + r->tail, chunk);
        r->tail = (r->tail + chunk) % r->size;
        done += chunk;
    }
    pthread_mutex_unlock(&r->mu);
    return take;
}

size_t ring_used(ring *r) {
    pthread_mutex_lock(&r->mu);
    size_t n = used_locked(r);
    pthread_mutex_unlock(&r->mu);
    return n;
}

void ring_clear(ring *r) {
    pthread_mutex_lock(&r->mu);
    r->head = r->tail = 0;
    pthread_mutex_unlock(&r->mu);
}
