/*
 * cp210x-bridge: userspace driver for the Silicon Labs CP210x USB-serial chip
 * inside Link G4 / G4+ ECUs (USB 12B8:EC60), exposed on macOS as a pseudo
 * terminal so Wine can use it as a COM port for PCLink G4 / G4+.
 *
 *   ECU (CP210x) <-libusb bulk-> cp210x-bridge <-pty-> Wine COMx <-> PCLink
 *
 * Threads:
 *   usb_reader  bulk IN  -> rx queue (never blocks on the pty)
 *   pty_writer  rx queue -> pty master (waits while the ~1 KB pty buffer is full)
 *   main        pty master -> bulk OUT, termios -> CP210x line settings,
 *               (re)connects the ECU when it is plugged in
 */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include <util.h>

#include "log.h"
#include "proto.h"
#include "ring.h"
#include "usbdev.h"

#define DEFAULT_VID 0x12B8
#define DEFAULT_PID 0xEC60

#define BULK_IN_TIMEOUT_MS 100
#define RECONNECT_INTERVAL_MS 1000
#define IDLE_SLEEP_US (200 * 1000)
#define POLL_INTERVAL_MS 20
#define IO_BUF_SIZE 4096
#define PTY_STALL_MS 3000
#define RX_QUEUE_BYTES (256 * 1024)
#define RX_WAIT_MS 200

typedef struct {
    usbdev dev;            /* dev.h guarded by lock */
    pthread_rwlock_t lock; /* rd: use dev.h, wr: open/close it */
    unsigned gen;          /* bumped on every open; guarded by lock */
    ring rx;
    int master, slave;
    line_cfg applied;
    int debug;
} bridge;

typedef struct {
    const char *link_path;
    uint16_t vid, pid;
    int debug;
} options;

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static long now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000L + ts.tv_nsec / 1000000L;
}

/* ---------- device lifecycle ---------- */

static line_cfg current_line_cfg(const bridge *b) {
    struct termios t;
    line_cfg fallback = { 115200, CS8 };
    return tcgetattr(b->slave, &t) == 0 ? line_cfg_from_termios(&t) : fallback;
}

static int is_connected(bridge *b) {
    pthread_rwlock_rdlock(&b->lock);
    int c = b->dev.h != NULL;
    pthread_rwlock_unlock(&b->lock);
    return c;
}

static void device_try_open(bridge *b) {
    line_cfg cfg = current_line_cfg(b);
    pthread_rwlock_wrlock(&b->lock);
    if (!b->dev.h && usbdev_open(&b->dev, cfg) == 0) {
        b->gen++;
        b->applied = cfg;
        /* a new session must not see bytes left over from the previous one */
        ring_clear(&b->rx);
        tcflush(b->slave, TCIOFLUSH);
    }
    pthread_rwlock_unlock(&b->lock);
}

/* Close the device, but only if it is still the one (generation gen) whose
 * error we saw: a late error from an old handle must not close a new one. */
static void device_lost(bridge *b, unsigned gen, const char *why) {
    pthread_rwlock_wrlock(&b->lock);
    if (b->dev.h && b->gen == gen) {
        logmsg("ECU disconnected (%s)", why);
        usbdev_close(&b->dev);
    }
    pthread_rwlock_unlock(&b->lock);
}

/* ---------- ECU -> PC ---------- */

static void *usb_reader(void *arg) {
    bridge *b = arg;
    uint8_t buf[IO_BUF_SIZE];
    while (g_running) {
        pthread_rwlock_rdlock(&b->lock);
        if (!b->dev.h) {
            pthread_rwlock_unlock(&b->lock);
            usleep(IDLE_SLEEP_US);
            continue;
        }
        unsigned gen = b->gen;
        int got = 0;
        int r = libusb_bulk_transfer(b->dev.h, b->dev.ep_in, buf, sizeof buf, &got, BULK_IN_TIMEOUT_MS);
        if (r == LIBUSB_ERROR_PIPE) libusb_clear_halt(b->dev.h, b->dev.ep_in);
        pthread_rwlock_unlock(&b->lock);
        if (got > 0) {
            if (b->debug) log_bytes("ECU->PC", buf, (size_t)got);
            size_t dropped = ring_put(&b->rx, buf, (size_t)got);
            if (dropped) logmsg("rx queue full, dropped %zu bytes", dropped);
        }
        if (usbdev_error_is_fatal(r)) device_lost(b, gen, libusb_error_name(r));
    }
    return NULL;
}

/* The pty input queue is small (~1 KB on macOS) while one ECU reply can be
 * several KB: wait for Wine to drain it; drop only after PTY_STALL_MS idle. */
static void write_master(bridge *b, const uint8_t *p, size_t n) {
    while (n > 0) {
        ssize_t w = write(b->master, p, n);
        if (w > 0) {
            p += w;
            n -= (size_t)w;
            continue;
        }
        if (w < 0 && errno == EINTR) continue;
        if (w < 0 && errno != EAGAIN) {
            logmsg("pty write: %s", strerror(errno));
            return;
        }
        struct pollfd pfd = { b->master, POLLOUT, 0 };
        if (poll(&pfd, 1, PTY_STALL_MS) <= 0) {
            logmsg("pty full for %d ms, dropped %zu bytes", PTY_STALL_MS, n);
            return;
        }
    }
}

static void *pty_writer(void *arg) {
    bridge *b = arg;
    uint8_t buf[IO_BUF_SIZE];
    while (g_running) {
        size_t n = ring_get(&b->rx, buf, sizeof buf, RX_WAIT_MS);
        if (n > 0) write_master(b, buf, n);
    }
    return NULL;
}

/* ---------- PC -> ECU ---------- */

static void sync_line_cfg(bridge *b) {
    line_cfg now = current_line_cfg(b);
    if (line_cfg_equal(now, b->applied)) return;
    pthread_rwlock_rdlock(&b->lock);
    if (b->dev.h) {
        usbdev_set_line(&b->dev, now); /* logs failures itself */
        b->applied = now;              /* don't retry (and re-log) every loop */
    }
    pthread_rwlock_unlock(&b->lock);
}

static void forward_to_usb(bridge *b, uint8_t *p, int n) {
    pthread_rwlock_rdlock(&b->lock);
    if (!b->dev.h) {
        pthread_rwlock_unlock(&b->lock);
        return; /* no ECU: drop */
    }
    if (b->debug) log_bytes("PC->ECU", p, (size_t)n);
    unsigned gen = b->gen;
    int r = usbdev_send(&b->dev, p, n);
    pthread_rwlock_unlock(&b->lock);
    if (usbdev_error_is_fatal(r)) device_lost(b, gen, libusb_error_name(r));
}

static void pump_pty(bridge *b) {
    struct pollfd pfd = { b->master, POLLIN, 0 };
    if (poll(&pfd, 1, POLL_INTERVAL_MS) <= 0 || !(pfd.revents & POLLIN)) return;
    uint8_t buf[IO_BUF_SIZE];
    ssize_t n = read(b->master, buf, sizeof buf);
    if (n <= 0) return;
    sync_line_cfg(b); /* settings first, so the bytes go out at the right baud */
    forward_to_usb(b, buf, (int)n);
}

/* ---------- pty ---------- */

static int open_pty(bridge *b, const char *link_path) {
    char name[128];
    if (openpty(&b->master, &b->slave, name, NULL, NULL) != 0) {
        logmsg("openpty: %s", strerror(errno));
        return -1;
    }
    struct termios t;
    tcgetattr(b->slave, &t);
    cfmakeraw(&t); /* no echo/line editing before Wine configures the port */
    cfsetspeed(&t, B115200);
    tcsetattr(b->slave, TCSANOW, &t);
    fcntl(b->master, F_SETFL, fcntl(b->master, F_GETFL) | O_NONBLOCK);
    logmsg("serial port: %s", name);
    if (!link_path) return 0;
    struct stat st;
    if (lstat(link_path, &st) == 0 && !S_ISLNK(st.st_mode)) {
        logmsg("%s exists and is not a symlink; not replacing it", link_path);
        return -1;
    }
    unlink(link_path);
    if (symlink(name, link_path) != 0) {
        logmsg("symlink %s: %s", link_path, strerror(errno));
        return -1;
    }
    logmsg("link: %s -> %s", link_path, name);
    return 0;
}

/* ---------- main ---------- */

static void run(bridge *b) {
    long next_try = 0;
    while (g_running) {
        if (!is_connected(b) && now_ms() >= next_try) {
            device_try_open(b);
            if (!is_connected(b)) next_try = now_ms() + RECONNECT_INTERVAL_MS;
        }
        pump_pty(b);
        sync_line_cfg(b);
    }
}

static int parse_hex16(const char *s, uint16_t *out) {
    char *end;
    unsigned long v = strtoul(s, &end, 16);
    if (*s == '\0' || *end != '\0' || v > 0xFFFF) return -1;
    *out = (uint16_t)v;
    return 0;
}

static void usage(const char *prog) {
    fprintf(stderr,
            "usage: %s [-l LINK] [-v VID] [-p PID] [-d]\n"
            "  -l LINK  symlink LINK -> the pty (stable path for Wine's COM port)\n"
            "  -v, -p   USB vendor / product id in hex (default %04x:%04x)\n"
            "  -d       log every byte in both directions\n",
            prog, DEFAULT_VID, DEFAULT_PID);
}

/* Returns 0 to run, 1 to exit successfully (-h), 2 on bad arguments. */
static int parse_args(int argc, char **argv, options *o) {
    int c;
    while ((c = getopt(argc, argv, "l:v:p:dh")) != -1) {
        switch (c) {
        case 'l': o->link_path = optarg; break;
        case 'v': if (parse_hex16(optarg, &o->vid) != 0) goto bad; break;
        case 'p': if (parse_hex16(optarg, &o->pid) != 0) goto bad; break;
        case 'd': o->debug = 1; break;
        case 'h': usage(argv[0]); return 1;
        default: goto bad;
        }
    }
    if (optind == argc) return 0;
bad:
    usage(argv[0]);
    return 2;
}

int main(int argc, char **argv) {
    options o = { NULL, DEFAULT_VID, DEFAULT_PID, 0 };
    int pr = parse_args(argc, argv, &o);
    if (pr != 0) return pr == 1 ? 0 : 2;

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);
    signal(SIGPIPE, SIG_IGN);
    setvbuf(stderr, NULL, _IOLBF, 0);

    bridge b = { .master = -1, .slave = -1, .debug = o.debug };
    b.dev.vid = o.vid;
    b.dev.pid = o.pid;
    if (libusb_init(&b.dev.ctx) != 0) { logmsg("libusb_init failed"); return 1; }
    if (ring_init(&b.rx, RX_QUEUE_BYTES) != 0) { logmsg("out of memory"); return 1; }
    pthread_rwlock_init(&b.lock, NULL);
    if (open_pty(&b, o.link_path) != 0) return 1;
    logmsg("waiting for ECU %04x:%04x", o.vid, o.pid);

    pthread_t reader, writer;
    if (pthread_create(&writer, NULL, pty_writer, &b) != 0) { logmsg("cannot start writer thread"); return 1; }
    if (pthread_create(&reader, NULL, usb_reader, &b) != 0) {
        logmsg("cannot start reader thread");
        g_running = 0;
        pthread_join(writer, NULL);
        return 1;
    }
    run(&b);
    pthread_join(reader, NULL);
    pthread_join(writer, NULL);

    device_lost(&b, b.gen, "shutdown");
    if (o.link_path) unlink(o.link_path);
    ring_free(&b.rx);
    libusb_exit(b.dev.ctx);
    logmsg("stopped");
    return 0;
}
