/* modbus_rtu.c - RTU framing: address, PDU, CRC-16 low byte first.
 * Modbus over Serial Line V1.02, section 2.5.1. A frame is complete when
 * the length implied by the function code has arrived; otherwise the
 * session ends it on silence (a USB adapter cannot keep the 1.5-character
 * rule visible to a PC program, see report, chapter Modbus RTU). */
#include "../common/modbus.h"
#include "../../../core/codec/codec.h"
#include "../../../core/util/bs_err.h"

#include <string.h>

static size_t rtu_encode(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *adu, size_t cap)
{
    uint16_t crc;
    (void)m;
    if (n + 3u > cap) {
        return 0u;
    }
    adu[0] = unit;
    memcpy(adu + 1, pdu, n);
    crc = bs_crc16_modbus_table(adu, n + 1u);
    adu[n + 1u] = (uint8_t)(crc & 0xFFu);
    adu[n + 2u] = (uint8_t)(crc >> 8);
    return n + 3u;
}

static int rtu_complete(bs_mb_t *m, const uint8_t *rx, size_t n)
{
    size_t pdu_len;
    if (n < 2u) {
        return 0;
    }
    pdu_len = bs_mb_expected_pdu_len(m->last_fc, rx + 1, n - 1u);
    return (pdu_len != 0u && n >= pdu_len + 3u) ? 1 : 0;
}

static int rtu_decode(bs_mb_t *m, uint8_t unit, const uint8_t *rx, size_t n, uint8_t *pdu, size_t cap)
{
    size_t pdu_len = (n >= 2u) ? bs_mb_expected_pdu_len(m->last_fc, rx + 1, n - 1u) : 0u;
    if (pdu_len != 0u && n > pdu_len + 3u) {
        n = pdu_len + 3u; /* ignore trailing noise after a complete frame */
    }
    if (n < 4u) {
        return BS_E_FRAME;
    }
    if (bs_crc16_modbus_table(rx, n) != 0u) {
        return BS_E_CRC; /* CRC over the whole frame, CRC included, leaves 0 */
    }
    if (rx[0] != unit) {
        return BS_E_FRAME;
    }
    if (n - 3u > cap) {
        return BS_E_FRAME;
    }
    memcpy(pdu, rx + 1, n - 3u);
    return (int)(n - 3u);
}

const bs_mb_framing_t bs_mb_rtu_framing = { "modbus-rtu", rtu_encode, rtu_complete, rtu_decode };
