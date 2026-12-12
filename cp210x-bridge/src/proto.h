/* CP210x vendor protocol: request codes and pure encoding helpers (no USB). */
#ifndef CP210X_PROTO_H
#define CP210X_PROTO_H

#include <stdint.h>
#include <termios.h>

#define CP210X_REQTYPE_OUT 0x41 /* host->device, vendor, interface */
#define CP210X_IFC_ENABLE 0x00
#define CP210X_SET_LINE_CTL 0x03
#define CP210X_SET_MHS 0x07
#define CP210X_PURGE 0x12
#define CP210X_SET_BAUDRATE 0x1E

#define CP210X_UART_ENABLE 0x0001
#define CP210X_MHS_DTR_RTS_ON 0x0303
#define CP210X_PURGE_ALL 0x000F

/* Serial line settings the bridge mirrors from the pty to the chip. */
typedef struct {
    uint32_t baud;
    tcflag_t cflag; /* only CSIZE | PARENB | PARODD | CSTOPB */
} line_cfg;

/* SET_LINE_CTL wValue: bits 0-3 stop bits, 4-7 parity, 8-15 data bits. */
uint16_t cp210x_line_ctl(tcflag_t cflag);

/* SET_BAUDRATE payload: baud as 32-bit little endian. */
void cp210x_baud_le(uint32_t baud, uint8_t out[4]);

line_cfg line_cfg_from_termios(const struct termios *t);
int line_cfg_equal(line_cfg a, line_cfg b);

#endif
