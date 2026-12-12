/* Unit tests for the parts of cp210x-bridge that need no hardware. */
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>

#include "../src/proto.h"
#include "../src/ring.h"

static int g_failed, g_checks;

#define CHECK(cond)                                                          \
    do {                                                                     \
        g_checks++;                                                          \
        if (!(cond)) {                                                       \
            g_failed++;                                                      \
            fprintf(stderr, "%s:%d: FAIL %s\n", __FILE__, __LINE__, #cond); \
        }                                                                    \
    } while (0)

/* ---------- proto ---------- */

static void test_line_ctl_8n1(void) {
    CHECK(cp210x_line_ctl(CS8) == 0x0800);
}

static void test_line_ctl_parity_and_stop(void) {
    CHECK(cp210x_line_ctl(CS8 | PARENB) == 0x0820);          /* 8E1 */
    CHECK(cp210x_line_ctl(CS8 | PARENB | PARODD) == 0x0810); /* 8O1 */
    CHECK(cp210x_line_ctl(CS7 | PARENB | CSTOPB) == 0x0722); /* 7E2 */
    CHECK(cp210x_line_ctl(CS5) == 0x0500);
    CHECK(cp210x_line_ctl(CS8 | PARODD) == 0x0800); /* PARODD alone: no parity */
}

static void test_baud_little_endian(void) {
    uint8_t le[4];
    cp210x_baud_le(115200, le); /* 0x0001C200 */
    CHECK(le[0] == 0x00 && le[1] == 0xC2 && le[2] == 0x01 && le[3] == 0x00);
    cp210x_baud_le(921600, le); /* 0x000E1000 */
    CHECK(le[0] == 0x00 && le[1] == 0x10 && le[2] == 0x0E && le[3] == 0x00);
}

static void test_line_cfg_from_termios(void) {
    struct termios t;
    memset(&t, 0, sizeof t);
    cfsetospeed(&t, B57600);
    t.c_cflag |= CS7 | PARENB | CREAD | CLOCAL; /* CREAD/CLOCAL must be ignored */
    line_cfg cfg = line_cfg_from_termios(&t);
    CHECK(cfg.baud == 57600);
    CHECK(cfg.cflag == (CS7 | PARENB));
    line_cfg same = { 57600, CS7 | PARENB };
    line_cfg other = { 115200, CS7 | PARENB };
    CHECK(line_cfg_equal(cfg, same));
    CHECK(!line_cfg_equal(cfg, other));
}

/* ---------- ring ---------- */

static void test_ring_fifo_order(void) {
    ring r;
    CHECK(ring_init(&r, 16) == 0);
    const uint8_t in[] = { 1, 2, 3, 4, 5 };
    uint8_t out[8] = { 0 };
    CHECK(ring_put(&r, in, sizeof in) == 0);
    CHECK(ring_used(&r) == 5);
    CHECK(ring_get(&r, out, sizeof out, 0) == 5);
    CHECK(memcmp(in, out, 5) == 0);
    CHECK(ring_used(&r) == 0);
    ring_free(&r);
}

static void test_ring_wraps_around(void) {
    ring r;
    ring_init(&r, 8);
    uint8_t in[6], out[8];
    for (int i = 0; i < 6; i++) in[i] = (uint8_t)(i + 1);
    ring_put(&r, in, 6);
    ring_get(&r, out, 4, 0); /* tail moves to 4 */
    for (int i = 0; i < 6; i++) in[i] = (uint8_t)(i + 10);
    CHECK(ring_put(&r, in, 6) == 0); /* 2 + 6 = 8 = capacity, crosses the end */
    CHECK(ring_used(&r) == 8);
    CHECK(ring_get(&r, out, 8, 0) == 8);
    const uint8_t want[] = { 5, 6, 10, 11, 12, 13, 14, 15 };
    CHECK(memcmp(out, want, 8) == 0);
    ring_free(&r);
}

static void test_ring_reports_dropped_when_full(void) {
    ring r;
    ring_init(&r, 4);
    const uint8_t in[] = { 1, 2, 3, 4, 5, 6 };
    uint8_t out[8];
    CHECK(ring_put(&r, in, 6) == 2); /* only 4 fit */
    CHECK(ring_put(&r, in, 1) == 1); /* full */
    CHECK(ring_get(&r, out, 8, 0) == 4);
    CHECK(memcmp(out, in, 4) == 0); /* oldest bytes kept, newest dropped */
    ring_free(&r);
}

static void test_ring_get_respects_max(void) {
    ring r;
    ring_init(&r, 32);
    const uint8_t in[10] = { 0 };
    uint8_t out[3];
    ring_put(&r, in, 10);
    CHECK(ring_get(&r, out, 3, 0) == 3);
    CHECK(ring_used(&r) == 7);
    ring_free(&r);
}

static void test_ring_get_times_out_when_empty(void) {
    ring r;
    ring_init(&r, 8);
    uint8_t out[4];
    CHECK(ring_get(&r, out, 4, 20) == 0);
    ring_free(&r);
}

#define STRESS_BYTES 200000

static void *stress_producer(void *arg) {
    ring *r = arg;
    uint8_t chunk[100];
    /* Bytes are numbered by stream position; a dropped tail is regenerated
     * from `sent` on the next round, so the stream stays gap-free. */
    for (int sent = 0; sent < STRESS_BYTES;) {
        int len = STRESS_BYTES - sent < 100 ? STRESS_BYTES - sent : 100;
        for (int i = 0; i < len; i++) chunk[i] = (uint8_t)(sent + i);
        sent += len - (int)ring_put(r, chunk, (size_t)len);
    }
    return NULL;
}

/* A slow-ish consumer on another thread sees every byte, in order. */
static void test_ring_threaded_order(void) {
    ring r;
    ring_init(&r, 1024);
    pthread_t prod;
    pthread_create(&prod, NULL, stress_producer, &r);
    int got = 0, bad = 0;
    uint8_t buf[300];
    while (got < STRESS_BYTES) {
        size_t n = ring_get(&r, buf, sizeof buf, 50);
        for (size_t i = 0; i < n; i++)
            if (buf[i] != (uint8_t)(got + (int)i)) bad++;
        got += (int)n;
    }
    pthread_join(prod, NULL);
    CHECK(bad == 0);
    CHECK(got == STRESS_BYTES);
    ring_free(&r);
}

static void test_ring_clear_discards(void) {
    ring r;
    ring_init(&r, 8);
    const uint8_t in[] = { 1, 2, 3 };
    uint8_t out[4];
    ring_put(&r, in, 3);
    ring_clear(&r);
    CHECK(ring_used(&r) == 0);
    CHECK(ring_get(&r, out, 4, 0) == 0);
    CHECK(ring_put(&r, in, 3) == 0); /* usable again after clear */
    CHECK(ring_used(&r) == 3);
    ring_free(&r);
}

int main(void) {
    test_line_ctl_8n1();
    test_line_ctl_parity_and_stop();
    test_baud_little_endian();
    test_line_cfg_from_termios();
    test_ring_fifo_order();
    test_ring_wraps_around();
    test_ring_reports_dropped_when_full();
    test_ring_get_respects_max();
    test_ring_get_times_out_when_empty();
    test_ring_threaded_order();
    test_ring_clear_discards();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
