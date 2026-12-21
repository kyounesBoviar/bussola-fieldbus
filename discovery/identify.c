/* identify.c - find the serial settings a Modbus device answers on.
 *
 * Order of tries: the Modbus defaults first (even parity, Serial Line V1.02,
 * 2.5.1; 19200 and 9600 bit/s, the rates the guide asks every device to
 * offer), then other common speeds and parities,
 * RTU before ASCII. Each try sends one FC03 "read 1 register at 0" per unit
 * address. A reply with a valid CRC or LRC, even an exception, proves the
 * settings. */
#include "discovery.h"
#include "../core/util/bs_err.h"
#include "../core/link/link.h"
#include "../core/session/session.h"
#include "../families/modbus/common/modbus.h"

#include <stdio.h>
#include <string.h>

typedef struct { uint32_t baud; char parity; uint8_t stop; } combo_t;

static const combo_t combos[] = {
    { 19200u, 'E', 1u }, { 9600u, 'E', 1u }, { 9600u, 'N', 2u }, { 19200u, 'N', 2u },
    { 38400u, 'E', 1u }, { 115200u, 'E', 1u }, { 9600u, 'N', 1u }, { 19200u, 'N', 1u },
    { 38400u, 'N', 1u }, { 57600u, 'N', 1u }, { 115200u, 'N', 1u }, { 9600u, 'O', 1u },
    { 4800u, 'E', 1u }
};

static int is_answer(int rc)
{
    return rc == BS_OK || rc <= BS_E_EXCEPTION_BASE;
}

static int try_settings(const char *port, const char *protocol, const combo_t *c, uint8_t data_bits,
                        const uint8_t *units, int n_units, uint32_t timeout_ms,
                        bs_ident_report_t *rep, bs_ident_progress_fn progress, void *user)
{
    bs_serial_cfg_t cfg;
    bs_link_t link;
    bs_session_t s;
    bs_mb_t m;
    char err[160], line[160];
    int i, rc, stop = 0;
    memset(&cfg, 0, sizeof(cfg));
    cfg.baud = c->baud; cfg.parity = c->parity; cfg.stop_bits = c->stop; cfg.data_bits = data_bits;
    rc = bs_link_open_serial(&link, port, &cfg, err, sizeof(err));
    if (rc != BS_OK) {
        if (progress != NULL) (void)progress(user, err);
        return rc;
    }
    bs_session_init(&s, &link);
    s.timeout_ms = timeout_ms;
    s.retries = 0u;
    s.silence_ms = 20u;
    (void)bs_mb_init(&m, &s, protocol);
    for (i = 0; i < n_units && stop == 0; i++) {
        uint16_t v = 0u;
        rep->tried++;
        rc = bs_mb_read_regs(&m, units[i], 3u, 0u, 1u, &v);
        snprintf(line, sizeof(line), "%-12s %6lu %u%c%u  unit %3u  %s", protocol, (unsigned long)c->baud,
                 (unsigned)data_bits, c->parity, (unsigned)c->stop, (unsigned)units[i],
                 is_answer(rc) ? "ANSWERED" : bs_strerror(rc));
        if (progress != NULL) stop = progress(user, line);
        if (is_answer(rc) && rep->n < (int)(sizeof(rep->hits) / sizeof(rep->hits[0]))) {
            bs_ident_hit_t *h = &rep->hits[rep->n++];
            h->protocol = protocol; h->baud = c->baud; h->parity = c->parity;
            h->data_bits = data_bits; h->stop_bits = c->stop; h->unit = units[i]; h->result = rc;
        }
    }
    bs_link_close(&link);
    return stop ? 1 : BS_OK;
}

int bs_disc_identify_serial(const char *port, const uint8_t *units, int n_units,
                            uint32_t timeout_ms, bs_ident_report_t *rep,
                            bs_ident_progress_fn progress, void *user)
{
    size_t i;
    memset(rep, 0, sizeof(*rep));
    if (port == NULL || units == NULL || n_units <= 0) {
        return BS_E_ARG;
    }
    for (i = 0u; i < sizeof(combos) / sizeof(combos[0]); i++) {
        int rc = try_settings(port, "modbus-rtu", &combos[i], 8u, units, n_units, timeout_ms, rep, progress, user);
        if (rc == 1 || rc == BS_E_PERM || rc == BS_E_BUSY || rc == BS_E_PORT) return rc == 1 ? BS_OK : rc;
        if (rep->n > 0) return BS_OK; /* stop at the first settings that answer */
    }
    for (i = 0u; i < 2u; i++) { /* ASCII usually runs 7 data bits, even parity */
        int rc = try_settings(port, "modbus-ascii", &combos[i], 7u, units, n_units, timeout_ms, rep, progress, user);
        if (rc == 1) return BS_OK;
        if (rep->n > 0) return BS_OK;
    }
    return BS_OK;
}

int bs_disc_identify_tcp(const char *host, uint16_t port, bs_ident_report_t *rep,
                         bs_ident_progress_fn progress, void *user)
{
    static const uint8_t units[] = { 255u, 1u };
    bs_link_t link;
    bs_session_t s;
    bs_mb_t m;
    char err[160], line[160];
    int i, rc;
    memset(rep, 0, sizeof(*rep));
    rc = bs_link_open_tcp(&link, host, port, 2000u, err, sizeof(err));
    if (rc != BS_OK) {
        if (progress != NULL) (void)progress(user, err);
        return rc;
    }
    bs_session_init(&s, &link);
    s.timeout_ms = 1000u;
    s.retries = 0u;
    (void)bs_mb_init(&m, &s, "modbus-tcp");
    for (i = 0; i < 2; i++) {
        uint16_t v;
        rep->tried++;
        rc = bs_mb_read_regs(&m, units[i], 3u, 0u, 1u, &v);
        snprintf(line, sizeof(line), "modbus-tcp  %s:%u unit %u  %s", host, (unsigned)port, (unsigned)units[i],
                 is_answer(rc) ? "ANSWERED" : bs_strerror(rc));
        if (progress != NULL) (void)progress(user, line);
        if (is_answer(rc)) {
            bs_ident_hit_t *h = &rep->hits[rep->n++];
            memset(h, 0, sizeof(*h));
            h->protocol = "modbus-tcp"; h->unit = units[i]; h->result = rc;
        }
    }
    bs_link_close(&link);
    return BS_OK;
}
