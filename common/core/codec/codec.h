/* codec.h - checks and value conversions.
 *
 * CRC-16/MODBUS: polynomial 0x8005 reflected (0xA001), init 0xFFFF, no final
 * XOR, sent low byte first (Modbus over Serial Line V1.02, CRC generation
 * appendix). Check value 0x4B37 for "123456789" (RevEng CRC catalogue;
 * algorithm model after Williams 1993).
 * LRC: two's complement of the 8-bit sum of the bytes (Serial Line V1.02,
 * LRC generation appendix). */
#ifndef BS_CODEC_H
#define BS_CODEC_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint16_t bs_crc16_modbus(const uint8_t *buf, size_t len);       /* bitwise reference */
uint16_t bs_crc16_modbus_table(const uint8_t *buf, size_t len); /* table driven, same result */
uint8_t bs_lrc(const uint8_t *buf, size_t len);

typedef enum { BS_T_U16, BS_T_S16, BS_T_U32, BS_T_S32, BS_T_F32 } bs_vtype_t;
typedef enum { BS_WO_ABCD, BS_WO_CDAB, BS_WO_BADC, BS_WO_DCBA } bs_word_order_t;

int bs_vtype_parse(const char *s, bs_vtype_t *out);
const char *bs_vtype_name(bs_vtype_t t);
int bs_word_order_parse(const char *s, bs_word_order_t *out);
const char *bs_word_order_name(bs_word_order_t w);
unsigned bs_vtype_regs(bs_vtype_t t); /* 1 or 2 registers */

/* Decodes registers (big-endian 16-bit words as received) into a double,
 * then applies value * scale. */
int bs_decode_value(const uint16_t *regs, bs_vtype_t t, bs_word_order_t w, double scale, double *out);

/* Hex helpers for the console: "01 03 00 00" or "01030000". */
int bs_hex_parse(const char *s, uint8_t *out, size_t cap);
void bs_hex_format(const uint8_t *buf, size_t len, char *out, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
