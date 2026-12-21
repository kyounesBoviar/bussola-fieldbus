/* link.h - one byte pipe, whatever is underneath.
 * A link is an object with an interface (Schreiner 1993): the session calls
 * link->ops->write/read without knowing if a serial port or a TCP socket
 * is behind it. */
#ifndef BS_LINK_H
#define BS_LINK_H

#include <stddef.h>
#include <stdint.h>

#include "../../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct bs_link bs_link_t;

typedef struct {
    int (*write)(bs_link_t *l, const uint8_t *buf, size_t len);
    int (*read)(bs_link_t *l, uint8_t *buf, size_t cap, uint32_t timeout_ms);
    void (*flush_input)(bs_link_t *l);
    void (*close)(bs_link_t *l);
} bs_link_ops_t;

struct bs_link {
    const bs_link_ops_t *ops;
    void *impl;           /* bs_serial_t or bs_tcp_t */
    int is_serial;
    uint32_t baud;        /* serial only, for character timing */
    uint8_t bits_per_char;/* 11 for 8E1/8N2/8O1 (Serial Line V1.02, 2.5.1) */
};

int bs_link_open_serial(bs_link_t *l, const char *path, const bs_serial_cfg_t *cfg,
                        char *err, size_t errlen);
int bs_link_open_tcp(bs_link_t *l, const char *host, uint16_t port, uint32_t timeout_ms,
                     char *err, size_t errlen);
void bs_link_close(bs_link_t *l);

/* Time of n characters in microseconds at the link's baud rate. */
uint32_t bs_link_char_time_us(const bs_link_t *l, unsigned n_tenths);

#ifdef __cplusplus
}
#endif
#endif
