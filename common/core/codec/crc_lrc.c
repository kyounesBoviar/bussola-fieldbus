/* crc_lrc.c - CRC-16/MODBUS (bitwise and table driven) and LRC.
 * The table variant is generated at first use from the bitwise one, so the
 * two cannot disagree; tests/test_core.c checks both against the published
 * vectors. */
#include "codec.h"

uint16_t bs_crc16_modbus(const uint8_t *buf, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    for (i = 0u; i < len; i++) {
        unsigned b;
        crc = (uint16_t)(crc ^ buf[i]);
        for (b = 0u; b < 8u; b++) {
            if ((crc & 1u) != 0u) {
                crc = (uint16_t)((crc >> 1) ^ 0xA001u);
            } else {
                crc = (uint16_t)(crc >> 1);
            }
        }
    }
    return crc;
}

static uint16_t crc_table[256];
static int crc_table_ready = 0;

static void crc_table_init(void)
{
    unsigned n;
    for (n = 0u; n < 256u; n++) {
        uint16_t c = (uint16_t)n;
        unsigned b;
        for (b = 0u; b < 8u; b++) {
            c = ((c & 1u) != 0u) ? (uint16_t)((c >> 1) ^ 0xA001u) : (uint16_t)(c >> 1);
        }
        crc_table[n] = c;
    }
    crc_table_ready = 1;
}

uint16_t bs_crc16_modbus_table(const uint8_t *buf, size_t len)
{
    uint16_t crc = 0xFFFFu;
    size_t i;
    if (crc_table_ready == 0) {
        crc_table_init();
    }
    for (i = 0u; i < len; i++) {
        crc = (uint16_t)((crc >> 8) ^ crc_table[(crc ^ buf[i]) & 0xFFu]);
    }
    return crc;
}

uint8_t bs_lrc(const uint8_t *buf, size_t len)
{
    uint8_t sum = 0u;
    size_t i;
    for (i = 0u; i < len; i++) {
        sum = (uint8_t)(sum + buf[i]);
    }
    return (uint8_t)(0u - sum);
}
