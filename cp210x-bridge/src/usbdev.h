/* The CP210x chip over libusb: open/claim, UART setup, bulk endpoints. */
#ifndef CP210X_USBDEV_H
#define CP210X_USBDEV_H

#include <libusb.h>
#include <stdint.h>

#include "proto.h"

typedef struct {
    libusb_context *ctx;
    libusb_device_handle *h; /* NULL while no ECU is attached */
    uint16_t vid, pid;
    int iface;
    uint8_t ep_in, ep_out;
} usbdev;

/* Open the first vid:pid device, claim it and enable the UART with cfg.
 * Returns 0 on success; on failure d->h stays NULL. */
int usbdev_open(usbdev *d, line_cfg cfg);
void usbdev_close(usbdev *d);

int usbdev_set_line(usbdev *d, line_cfg cfg);

/* Send all n bytes on the bulk OUT endpoint, retrying timeouts and clearing
 * stalls. Returns 0 or the libusb error that stopped it. */
int usbdev_send(usbdev *d, uint8_t *p, int n);

/* True for errors that mean the device is gone or unusable. */
int usbdev_error_is_fatal(int libusb_err);

#endif
