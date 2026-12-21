/* modbus_ascii.c - ASCII framing: ':' + address and PDU as hex + LRC + CR LF.
 * Modbus over Serial Line V1.02, section 2.5.2. Frames are delimited by
 * characters, so silence plays no part; a reply is complete at LF. */
#include "../common/modbus.h"
#include "../../../core/codec/codec.h"
#include "../../../core/util/bs_err.h"

#include <string.h>

static const char HEX[] = "0123456789ABCDEF";

static size_t ascii_encode(bs_mb_t *m, uint8_t unit, const uint8_t *pdu, size_t n, uint8_t *adu, size_t cap)
{
    uint8_t raw[BS_MB_PDU_MAX + 1u];
    uint8_t lrc;
    size_t i, k = 0u;
    (void)m;
    if (n > BS_MB_PDU_MAX || 1u + 2u * (n + 2u) + 2u > cap) {
        return 0u;
    }
    raw[0] = unit;
    memcpy(raw + 1, pdu, n);
    lrc = bs_lrc(raw, n + 1u);
    adu[k++] = (uint8_t)':';
    for (i = 0u; i < n + 1u; i++) {
        adu[k++] = (uint8_t)HEX[raw[i] >> 4];
        adu[k++] = (uint8_t)HEX[raw[i] & 0x0Fu];
    }
    adu[k++] = (uint8_t)HEX[lrc >> 4];
    adu[k++] = (uint8_t)HEX[lrc & 0x0Fu];
    adu[k++] = (uint8_t)'\r';
    adu[k++] = (uint8_t)'\n';
    return k;
}

static int ascii_complete(bs_mb_t *m, const uint8_t *rx, size_t n)
{
    (void)m;
    return (n >= 2u && rx[n - 2u] == '\r' && rx[n - 1u] == '\n') ? 1 : 0;
}

static int hexval(uint8_t c)
{
    if (c >= '0' && c <= '9') return (int)(c - '0');
    if (c >= 'A' && c <= 'F') return (int)(c - 'A') + 10;
    if (c >= 'a' && c <= 'f') return (int)(c - 'a') + 10;
    return -1;
}

static int ascii_decode(bs_mb_t *m, uint8_t unit, const uint8_t *rx, size_t n, uint8_t *pdu, size_t cap)
{
    uint8_t body[BS_MB_PDU_MAX + 2u];
    size_t i, blen = 0u, start = 0u;
    (void)m;
    while (start < n && rx[start] != ':') {
        start++; /* skip noise before the start character */
    }
    if (n - start < 9u || rx[n - 2u] != '\r' || rx[n - 1u] != '\n') {
        return BS_E_FRAME;
    }
    if (((n - start - 3u) % 2u) != 0u) {
        return BS_E_FRAME;
    }
    for (i = start + 1u; i + 3u < n; i += 2u) {
        int hi = hexval(rx[i]), lo = hexval(rx[i + 1u]);
        if (hi < 0 || lo < 0 || blen >= sizeof(body)) {
            return BS_E_FRAME;
        }
        body[blen++] = (uint8_t)((hi << 4) | lo);
    }
    if (blen < 3u || bs_lrc(body, blen - 1u) != body[blen - 1u]) {
        return BS_E_CRC;
    }
    if (body[0] != unit || blen - 2u > cap) {
        return BS_E_FRAME;
    }
    memcpy(pdu, body + 1, blen - 2u);
    return (int)(blen - 2u);
}

const bs_mb_framing_t bs_mb_ascii_framing = { "modbus-ascii", ascii_encode, ascii_complete, ascii_decode };
