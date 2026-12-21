/* modbus.h - the Modbus family: one application protocol, three framings.
 *
 * The PDU (function code + data, at most 253 bytes) is the same in every
 * variant (Modbus Application Protocol V1.1b3, section 4.1). Only the
 * framing around it differs, so each variant is one object of the same
 * interface, in its own folder:
 *   rtu/    address + PDU + CRC-16, frames delimited by silence
 *   ascii/  ':' + hex text + LRC + CR LF
 *   tcp/    MBAP header (transaction, protocol, length, unit) + PDU */
#ifndef BS_MODBUS_H
#define BS_MODBUS_H

#include <stddef.h>
#include <stdint.h>

#include "../../../core/session/session.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BS_MB_PDU_MAX 253u
#define BS_MB_MAX_READ 125u   /* registers per FC03/FC04 (V1.1b3, 6.3) */
#define BS_MB_MAX_WRITE 123u  /* registers per FC16 (V1.1b3, 6.12) */

typedef struct bs_mb bs_mb_t;

typedef struct {
    const char *protocol_id;
    /* Wraps a PDU into an ADU. Returns its length or 0 if it does not fit. */
    size_t (*encode)(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *adu, size_t cap);
    /* 1 when rx holds a complete reply (expected length known), else 0. */
    int (*complete)(bs_mb_t *m, const uint8_t *rx, size_t n);
    /* Checks and unwraps a reply. Returns the PDU length or a BS_E* code. */
    int (*decode)(bs_mb_t *m, uint8_t unit, const uint8_t *rx, size_t n, uint8_t *pdu, size_t cap);
} bs_mb_framing_t;

struct bs_mb {
    bs_session_t *session;
    const bs_mb_framing_t *framing;
    uint16_t tid;      /* TCP transaction identifier */
    uint8_t last_fc;   /* function of the request in progress */
};

extern const bs_mb_framing_t bs_mb_rtu_framing;
extern const bs_mb_framing_t bs_mb_ascii_framing;
extern const bs_mb_framing_t bs_mb_tcp_framing;

int bs_mb_init(bs_mb_t *m, bs_session_t *s, const char *protocol_id);

/* Reply length that a function implies, from the first PDU bytes; 0 if unknown.
 * pdu points at the function code; avail is how many PDU bytes are there. */
size_t bs_mb_expected_pdu_len(uint8_t req_fc, const uint8_t *pdu, size_t avail);

int bs_mb_transact(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *reply, size_t cap);
int bs_mb_read_regs(bs_mb_t *m, uint8_t unit, uint8_t fc, uint16_t addr, uint16_t qty, uint16_t *out);
int bs_mb_write_single(bs_mb_t *m, uint8_t unit, uint16_t addr, uint16_t value);
int bs_mb_write_multiple(bs_mb_t *m, uint8_t unit, uint16_t addr, uint16_t qty, const uint16_t *v);
/* Sends bytes as given (add_check = 0) or with the check of the framing
 * added (RTU: CRC; ASCII: framing and LRC). The raw reply stays in
 * m->session->rx. */
int bs_mb_send_raw(bs_mb_t *m, const uint8_t *bytes, size_t n, int add_check);

#ifdef __cplusplus
}
#endif
#endif
