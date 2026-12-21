/* discovery.h - which ports exist, and what answers on them.
 *
 * Two separate jobs, kept apart from the families:
 *   ports.c     asks the operating system (platform/<os>/enum_<os>.c) for
 *               serial ports and network interfaces, and says which ones
 *               this user may open and why not;
 *   identify.c  tries Modbus settings on one port and reports what answered.
 *
 * Identification transmits on the bus, so it runs only when the user asks
 * for it, on the port the user chose, with read-only requests (FC03). */
#ifndef BS_DISCOVERY_H
#define BS_DISCOVERY_H

#include <stddef.h>
#include <stdint.h>

#include "../platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BS_MAX_PORTS 64

typedef struct {
    bs_port_info_t ports[BS_MAX_PORTS];
    int n;
} bs_port_list_t;

/* Fills the list with serial ports, then network interfaces. */
int bs_disc_list_ports(bs_port_list_t *pl, int include_network);

typedef struct {
    const char *protocol;  /* "modbus-rtu" or "modbus-ascii" */
    uint32_t baud;
    char parity;
    uint8_t data_bits, stop_bits;
    uint8_t unit;
    int result;            /* BS_OK or a Modbus exception: the device answered */
} bs_ident_hit_t;

typedef struct {
    bs_ident_hit_t hits[16];
    int n;
    int tried;
} bs_ident_report_t;

/* Progress callback: return non-zero to stop early. */
typedef int (*bs_ident_progress_fn)(void *user, const char *line);

/* Tries the usual serial settings on one port and the given unit addresses.
 * Any reply with a valid check, even an exception, counts as identified. */
int bs_disc_identify_serial(const char *port, const uint8_t *units, int n_units,
                            uint32_t timeout_ms, bs_ident_report_t *rep,
                            bs_ident_progress_fn progress, void *user);

/* Tries Modbus TCP on host:port with unit 255 and 1. */
int bs_disc_identify_tcp(const char *host, uint16_t port, bs_ident_report_t *rep,
                         bs_ident_progress_fn progress, void *user);

#ifdef __cplusplus
}
#endif
#endif
