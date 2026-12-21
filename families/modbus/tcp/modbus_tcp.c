/* modbus_tcp.c - TCP framing: MBAP header + PDU, no checksum.
 * Modbus Messaging on TCP/IP Implementation Guide V1.0b, section 3.1.3:
 * transaction id (2), protocol id = 0 (2), length = unit + PDU (2), unit (1).
 * TCP is a byte stream: a reply is complete when 6 + length bytes are in. */
#include "../common/modbus.h"
#include "../../../core/util/bs_err.h"

#include <string.h>

static size_t tcp_encode(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *adu, size_t cap)
{
    if (n + 7u > cap) {
        return 0u;
    }
    m->tid = (uint16_t)(m->tid + 1u);
    adu[0] = (uint8_t)(m->tid >> 8);
    adu[1] = (uint8_t)m->tid;
    adu[2] = 0u;
    adu[3] = 0u;
    adu[4] = (uint8_t)((n + 1u) >> 8);
    adu[5] = (uint8_t)(n + 1u);
    adu[6] = unit;
    memcpy(adu + 7, pdu, n);
    return n + 7u;
}

static int tcp_complete(bs_mb_t *m, const uint8_t *rx, size_t n)
{
    size_t len;
    (void)m;
    if (n < 6u) {
        return 0;
    }
    len = ((size_t)rx[4] << 8) | rx[5];
    return (n >= 6u + len) ? 1 : 0;
}

static int tcp_decode(bs_mb_t *m, uint8_t unit, const uint8_t *rx, size_t n, uint8_t *pdu, size_t cap)
{
    size_t len;
    if (n < 9u) {
        return BS_E_FRAME;
    }
    len = ((size_t)rx[4] << 8) | rx[5];
    if (rx[0] != (uint8_t)(m->tid >> 8) || rx[1] != (uint8_t)m->tid || rx[2] != 0u || rx[3] != 0u) {
        return BS_E_FRAME; /* not the answer to our transaction */
    }
    if (len < 2u || 6u + len > n || rx[6] != unit || len - 1u > cap) {
        return BS_E_FRAME;
    }
    memcpy(pdu, rx + 7, len - 1u);
    return (int)(len - 1u);
}

const bs_mb_framing_t bs_mb_tcp_framing = { "modbus-tcp", tcp_encode, tcp_complete, tcp_decode };
