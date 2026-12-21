/* modbus.c - Modbus master functions common to RTU, ASCII and TCP.
 * Function codes: 03, 04 (read), 06 (write one), 16 (write several),
 * per Modbus Application Protocol V1.1b3, sections 6.3, 6.4, 6.6, 6.12.
 * Exceptions: function code + 0x80 and one exception byte (section 7). */
#include "modbus.h"
#include "../../../core/util/bs_err.h"

#include <string.h>

int bs_mb_init(bs_mb_t *m, bs_session_t *s, const char *protocol_id)
{
    if (m == NULL || s == NULL || protocol_id == NULL) {
        return BS_E_ARG;
    }
    memset(m, 0, sizeof(*m));
    m->session = s;
    if (strcmp(protocol_id, "modbus-rtu") == 0) {
        m->framing = &bs_mb_rtu_framing;
    } else if (strcmp(protocol_id, "modbus-ascii") == 0) {
        m->framing = &bs_mb_ascii_framing;
    } else if (strcmp(protocol_id, "modbus-tcp") == 0) {
        m->framing = &bs_mb_tcp_framing;
    } else {
        return BS_E_UNSUPPORTED;
    }
    return BS_OK;
}

size_t bs_mb_expected_pdu_len(uint8_t fc, const uint8_t *pdu, size_t avail)
{
    if (avail < 1u) {
        return 0u;
    }
    if (pdu[0] == (uint8_t)(fc | 0x80u)) {
        return 2u; /* exception: function + code */
    }
    if (pdu[0] != fc) {
        return 0u;
    }
    switch (fc) {
    case 0x01: case 0x02: case 0x03: case 0x04:
        return (avail >= 2u) ? (size_t)(2u + pdu[1]) : 0u;
    case 0x05: case 0x06: case 0x0F: case 0x10:
        return 5u;
    default:
        return 0u; /* unknown: the session ends the frame on silence */
    }
}

static int check_reply(void *ctx, const uint8_t *rx, size_t n)
{
    bs_mb_t *m = (bs_mb_t *)ctx;
    return m->framing->complete(m, rx, n);
}

int bs_mb_transact(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *reply, size_t cap)
{
    uint8_t adu[BS_FRAME_MAX];
    size_t len;
    int rc;
    int expect = 1;
    if (m == NULL || pdu == NULL || n == 0u || n > BS_MB_PDU_MAX) {
        return BS_E_ARG;
    }
    len = m->framing->encode(m, unit, pdu, n, adu, sizeof(adu));
    if (len == 0u) {
        return BS_E_ARG;
    }
    m->last_fc = pdu[0];
    if (unit == 0u && m->framing != &bs_mb_tcp_framing) {
        expect = 0; /* serial broadcast: no reply (Serial Line V1.02, 2.1) */
    }
    rc = bs_session_submit(m->session, adu, len, expect, check_reply, m);
    if (rc != BS_OK) {
        return rc;
    }
    rc = bs_session_run(m->session);
    if (rc != BS_OK || expect == 0) {
        bs_session_count_result(m->session, rc);
        return rc;
    }
    rc = m->framing->decode(m, unit, m->session->rx, m->session->rx_len, reply, cap);
    if (rc >= 0) {
        if (reply[0] == (uint8_t)(pdu[0] | 0x80u)) {
            rc = (rc >= 2) ? (BS_E_EXCEPTION_BASE - (int)reply[1]) : BS_E_FRAME;
        } else if (reply[0] != pdu[0]) {
            rc = BS_E_FRAME;
        }
    }
    bs_session_count_result(m->session, rc);
    return rc;
}

int bs_mb_read_regs(bs_mb_t *m, uint8_t unit, uint8_t fc, uint16_t addr, uint16_t qty, uint16_t *out)
{
    uint8_t pdu[5];
    uint8_t r[BS_MB_PDU_MAX + 1u];
    int n;
    uint16_t i;
    if ((fc != 0x03u && fc != 0x04u) || qty == 0u || qty > BS_MB_MAX_READ || out == NULL || unit == 0u) {
        return BS_E_ARG;
    }
    pdu[0] = fc;
    pdu[1] = (uint8_t)(addr >> 8); pdu[2] = (uint8_t)addr;
    pdu[3] = (uint8_t)(qty >> 8); pdu[4] = (uint8_t)qty;
    n = bs_mb_transact(m, unit, pdu, sizeof(pdu), r, sizeof(r));
    if (n < 0) {
        return n;
    }
    if (n != (int)(2u + 2u * qty) || r[1] != (uint8_t)(2u * qty)) {
        bs_session_count_result(m->session, BS_E_FRAME);
        return BS_E_FRAME;
    }
    for (i = 0u; i < qty; i++) {
        out[i] = (uint16_t)(((uint16_t)r[2u + 2u * i] << 8) | r[3u + 2u * i]);
    }
    return BS_OK;
}

int bs_mb_write_single(bs_mb_t *m, uint8_t unit, uint16_t addr, uint16_t value)
{
    uint8_t pdu[5];
    uint8_t r[BS_MB_PDU_MAX + 1u];
    int n;
    pdu[0] = 0x06u;
    pdu[1] = (uint8_t)(addr >> 8); pdu[2] = (uint8_t)addr;
    pdu[3] = (uint8_t)(value >> 8); pdu[4] = (uint8_t)value;
    n = bs_mb_transact(m, unit, pdu, sizeof(pdu), r, sizeof(r));
    if (n < 0 || unit == 0u) {
        return (n < 0) ? n : BS_OK;
    }
    return (n == 5 && memcmp(r, pdu, 5u) == 0) ? BS_OK : BS_E_FRAME; /* echo of the request */
}

int bs_mb_write_multiple(bs_mb_t *m, uint8_t unit, uint16_t addr, uint16_t qty, const uint16_t *v)
{
    uint8_t pdu[6u + 2u * BS_MB_MAX_WRITE];
    uint8_t r[BS_MB_PDU_MAX + 1u];
    uint16_t i;
    int n;
    if (qty == 0u || qty > BS_MB_MAX_WRITE || v == NULL) {
        return BS_E_ARG;
    }
    pdu[0] = 0x10u;
    pdu[1] = (uint8_t)(addr >> 8); pdu[2] = (uint8_t)addr;
    pdu[3] = (uint8_t)(qty >> 8); pdu[4] = (uint8_t)qty;
    pdu[5] = (uint8_t)(2u * qty);
    for (i = 0u; i < qty; i++) {
        pdu[6u + 2u * i] = (uint8_t)(v[i] >> 8);
        pdu[7u + 2u * i] = (uint8_t)v[i];
    }
    n = bs_mb_transact(m, unit, pdu, 6u + 2u * qty, r, sizeof(r));
    if (n < 0 || unit == 0u) {
        return (n < 0) ? n : BS_OK;
    }
    return (n == 5 && memcmp(r, pdu, 5u) == 0) ? BS_OK : BS_E_FRAME;
}

static int raw_complete(void *ctx, const uint8_t *rx, size_t n)
{
    (void)ctx; (void)rx; (void)n;
    return 0; /* raw mode: the frame ends on silence or timeout */
}

int bs_mb_send_raw(bs_mb_t *m, const uint8_t *bytes, size_t n, int add_check)
{
    uint8_t adu[BS_FRAME_MAX];
    size_t len = n;
    int rc;
    if (m == NULL || bytes == NULL || n == 0u || n > BS_MB_PDU_MAX + 1u) {
        return BS_E_ARG;
    }
    if (add_check != 0 && n >= 2u) {
        /* bytes = unit + PDU; the framing adds what the variant needs */
        len = m->framing->encode(m, bytes[0], bytes + 1, n - 1u, adu, sizeof(adu));
        if (len == 0u) {
            return BS_E_ARG;
        }
        m->last_fc = bytes[1];
        rc = bs_session_submit(m->session, adu, len, 1, check_reply, m);
    } else {
        memcpy(adu, bytes, n);
        rc = bs_session_submit(m->session, adu, len, 1, raw_complete, NULL);
    }
    if (rc != BS_OK) {
        return rc;
    }
    return bs_session_run(m->session);
}
