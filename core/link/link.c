/* link.c - serial and TCP links behind one interface. */
#include "link.h"
#include "../util/bs_err.h"

#include <string.h>

static int ser_write(bs_link_t *l, const uint8_t *b, size_t n) { return bs_plat_serial_write((bs_serial_t *)l->impl, b, n); }
static int ser_read(bs_link_t *l, uint8_t *b, size_t c, uint32_t t) { return bs_plat_serial_read((bs_serial_t *)l->impl, b, c, t); }
static void ser_flush(bs_link_t *l) { bs_plat_serial_flush_input((bs_serial_t *)l->impl); }
static void ser_close(bs_link_t *l) { bs_plat_serial_close((bs_serial_t *)l->impl); }

static const bs_link_ops_t serial_ops = { ser_write, ser_read, ser_flush, ser_close };

static int tcp_write(bs_link_t *l, const uint8_t *b, size_t n) { return bs_plat_tcp_write((bs_tcp_t *)l->impl, b, n); }
static int tcp_read(bs_link_t *l, uint8_t *b, size_t c, uint32_t t) { return bs_plat_tcp_read((bs_tcp_t *)l->impl, b, c, t); }
static void tcp_flush(bs_link_t *l) { (void)l; }
static void tcp_close(bs_link_t *l) { bs_plat_tcp_close((bs_tcp_t *)l->impl); }

static const bs_link_ops_t tcp_ops = { tcp_write, tcp_read, tcp_flush, tcp_close };

int bs_link_open_serial(bs_link_t *l, const char *path, const bs_serial_cfg_t *cfg,
                        char *err, size_t errlen)
{
    bs_serial_t *s = NULL;
    int rc;
    if (l == NULL || path == NULL || cfg == NULL) {
        return BS_E_ARG;
    }
    memset(l, 0, sizeof(*l));
    rc = bs_plat_serial_open(&s, path, cfg, err, errlen);
    if (rc != BS_OK) {
        return rc;
    }
    l->ops = &serial_ops;
    l->impl = s;
    l->is_serial = 1;
    l->baud = cfg->baud;
    /* start + data + parity (or second stop) + stop */
    l->bits_per_char = (uint8_t)(1u + cfg->data_bits + ((cfg->parity != 'N') ? 1u : 0u) + cfg->stop_bits);
    return BS_OK;
}

int bs_link_open_tcp(bs_link_t *l, const char *host, uint16_t port, uint32_t timeout_ms,
                     char *err, size_t errlen)
{
    bs_tcp_t *t = NULL;
    int rc;
    if (l == NULL || host == NULL) {
        return BS_E_ARG;
    }
    memset(l, 0, sizeof(*l));
    rc = bs_plat_tcp_open(&t, host, port, timeout_ms, err, errlen);
    if (rc != BS_OK) {
        return rc;
    }
    l->ops = &tcp_ops;
    l->impl = t;
    return BS_OK;
}

void bs_link_close(bs_link_t *l)
{
    if (l != NULL && l->ops != NULL && l->impl != NULL) {
        l->ops->close(l);
    }
    if (l != NULL) {
        l->impl = NULL;
        l->ops = NULL;
    }
}

uint32_t bs_link_char_time_us(const bs_link_t *l, unsigned n_tenths)
{
    uint32_t baud = (l->baud != 0u) ? l->baud : 9600u;
    uint32_t bits = (l->bits_per_char != 0u) ? l->bits_per_char : 11u;
    /* n_tenths = characters x 10, e.g. 35 for 3.5 characters */
    return (uint32_t)(((uint64_t)bits * n_tenths * 100000u) / baud);
}
