#include "usbdev.h"

#include "log.h"

#define CTRL_TIMEOUT_MS 1000
#define BULK_OUT_TIMEOUT_MS 1000
#define SEND_RETRIES 2

static int ctrl(usbdev *d, uint8_t req, uint16_t val, uint8_t *data, uint16_t len) {
    int r = libusb_control_transfer(d->h, CP210X_REQTYPE_OUT, req, val, (uint16_t)d->iface,
                                    data, len, CTRL_TIMEOUT_MS);
    if (r < 0) logmsg("control 0x%02x failed: %s", req, libusb_error_name(r));
    return r;
}

static int find_bulk_endpoints(usbdev *d) {
    struct libusb_config_descriptor *cfg;
    if (libusb_get_active_config_descriptor(libusb_get_device(d->h), &cfg) != 0) return -1;
    const struct libusb_interface_descriptor *alt = &cfg->interface[0].altsetting[0];
    d->iface = alt->bInterfaceNumber;
    d->ep_in = d->ep_out = 0;
    for (int i = 0; i < alt->bNumEndpoints; i++) {
        const struct libusb_endpoint_descriptor *ep = &alt->endpoint[i];
        if ((ep->bmAttributes & 0x03) != LIBUSB_TRANSFER_TYPE_BULK) continue;
        if (ep->bEndpointAddress & LIBUSB_ENDPOINT_IN) d->ep_in = ep->bEndpointAddress;
        else d->ep_out = ep->bEndpointAddress;
    }
    libusb_free_config_descriptor(cfg);
    return (d->ep_in && d->ep_out) ? 0 : -1;
}

int usbdev_set_line(usbdev *d, line_cfg cfg) {
    uint8_t le[4];
    cp210x_baud_le(cfg.baud, le);
    if (cfg.baud && ctrl(d, CP210X_SET_BAUDRATE, 0, le, sizeof le) < 0) return -1;
    if (ctrl(d, CP210X_SET_LINE_CTL, cp210x_line_ctl(cfg.cflag), NULL, 0) < 0) return -1;
    logmsg("line: %u baud, ctl 0x%04x", cfg.baud, cp210x_line_ctl(cfg.cflag));
    return 0;
}

static int uart_init(usbdev *d, line_cfg cfg) {
    if (ctrl(d, CP210X_IFC_ENABLE, CP210X_UART_ENABLE, NULL, 0) < 0) return -1;
    if (ctrl(d, CP210X_SET_MHS, CP210X_MHS_DTR_RTS_ON, NULL, 0) < 0) return -1;
    ctrl(d, CP210X_PURGE, CP210X_PURGE_ALL, NULL, 0); /* best effort */
    return usbdev_set_line(d, cfg);
}

/* Like libusb_open_device_with_vid_pid, but reports why a present device
 * can't be opened (access denied, held by another driver) instead of
 * looking exactly like "not plugged in". Logs each distinct error once. */
static libusb_device_handle *open_by_ids(usbdev *d) {
    static int last_err = 0;
    libusb_device **list;
    ssize_t n = libusb_get_device_list(d->ctx, &list);
    if (n < 0) return NULL;
    libusb_device_handle *h = NULL;
    for (ssize_t i = 0; i < n && !h; i++) {
        struct libusb_device_descriptor desc;
        if (libusb_get_device_descriptor(list[i], &desc) != 0) continue;
        if (desc.idVendor != d->vid || desc.idProduct != d->pid) continue;
        int r = libusb_open(list[i], &h);
        if (r != 0 && r != last_err) logmsg("found %04x:%04x but cannot open it: %s", d->vid, d->pid, libusb_error_name(r));
        last_err = r;
    }
    libusb_free_device_list(list, 1);
    return h;
}

int usbdev_open(usbdev *d, line_cfg cfg) {
    d->h = open_by_ids(d);
    if (!d->h) return -1;
    if (find_bulk_endpoints(d) != 0) {
        logmsg("no bulk endpoints on %04x:%04x", d->vid, d->pid);
        usbdev_close(d);
        return -1;
    }
    libusb_set_auto_detach_kernel_driver(d->h, 1);
    int r = libusb_claim_interface(d->h, d->iface);
    if (r != 0) {
        logmsg("claim interface failed: %s", libusb_error_name(r));
        libusb_close(d->h);
        d->h = NULL;
        return -1;
    }
    if (uart_init(d, cfg) != 0) {
        usbdev_close(d);
        return -1;
    }
    logmsg("ECU connected %04x:%04x (ep in 0x%02x, out 0x%02x)", d->vid, d->pid, d->ep_in, d->ep_out);
    return 0;
}

void usbdev_close(usbdev *d) {
    if (!d->h) return;
    /* best effort: drop DTR/RTS and disable the UART (fails harmlessly if unplugged) */
    libusb_control_transfer(d->h, CP210X_REQTYPE_OUT, CP210X_IFC_ENABLE, 0, (uint16_t)d->iface,
                            NULL, 0, CTRL_TIMEOUT_MS / 10);
    libusb_release_interface(d->h, d->iface);
    libusb_close(d->h);
    d->h = NULL;
}

int usbdev_error_is_fatal(int err) {
    return err == LIBUSB_ERROR_NO_DEVICE || err == LIBUSB_ERROR_IO;
}

int usbdev_send(usbdev *d, uint8_t *p, int n) {
    int done = 0, timeouts = 0, stalls = 0;
    while (done < n) {
        int sent = 0;
        int r = libusb_bulk_transfer(d->h, d->ep_out, p + done, n - done, &sent, BULK_OUT_TIMEOUT_MS);
        done += sent;
        if (r == 0) continue;
        if (r == LIBUSB_ERROR_TIMEOUT && ++timeouts <= SEND_RETRIES) continue;
        if (r == LIBUSB_ERROR_PIPE && ++stalls <= SEND_RETRIES) {
            libusb_clear_halt(d->h, d->ep_out);
            continue;
        }
        logmsg("bulk out: %s (%d/%d sent)", libusb_error_name(r), done, n);
        return r;
    }
    return 0;
}
