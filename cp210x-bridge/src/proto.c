#include "proto.h"

#define LINE_CFLAG_MASK (CSIZE | PARENB | PARODD | CSTOPB)

enum { PARITY_NONE = 0, PARITY_ODD = 1, PARITY_EVEN = 2 };
enum { STOP_1 = 0, STOP_2 = 2 };

static uint16_t data_bits(tcflag_t cflag) {
    switch (cflag & CSIZE) {
    case CS5: return 5;
    case CS6: return 6;
    case CS7: return 7;
    default:  return 8;
    }
}

uint16_t cp210x_line_ctl(tcflag_t cflag) {
    uint16_t parity = PARITY_NONE;
    if (cflag & PARENB) parity = (cflag & PARODD) ? PARITY_ODD : PARITY_EVEN;
    uint16_t stop = (cflag & CSTOPB) ? STOP_2 : STOP_1;
    return (uint16_t)((data_bits(cflag) << 8) | (parity << 4) | stop);
}

void cp210x_baud_le(uint32_t baud, uint8_t out[4]) {
    out[0] = (uint8_t)(baud & 0xff);
    out[1] = (uint8_t)((baud >> 8) & 0xff);
    out[2] = (uint8_t)((baud >> 16) & 0xff);
    out[3] = (uint8_t)((baud >> 24) & 0xff);
}

line_cfg line_cfg_from_termios(const struct termios *t) {
    line_cfg cfg = { (uint32_t)cfgetospeed(t), t->c_cflag & LINE_CFLAG_MASK };
    return cfg;
}

int line_cfg_equal(line_cfg a, line_cfg b) {
    return a.baud == b.baud && a.cflag == b.cflag;
}
