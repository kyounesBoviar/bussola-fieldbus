/* values.c - register values: types, word order, scale, hex text. */
#include "codec.h"
#include "../util/bs_err.h"

#include <stdio.h>
#include <string.h>

static const char *const vtype_names[] = { "u16", "s16", "u32", "s32", "f32" };
static const char *const wo_names[] = { "ABCD", "CDAB", "BADC", "DCBA" };

int bs_vtype_parse(const char *s, bs_vtype_t *out)
{
    int i;
    for (i = 0; i < 5; i++) {
        if (strcmp(s, vtype_names[i]) == 0) {
            *out = (bs_vtype_t)i;
            return BS_OK;
        }
    }
    return BS_E_ARG;
}

const char *bs_vtype_name(bs_vtype_t t) { return vtype_names[(int)t]; }

int bs_word_order_parse(const char *s, bs_word_order_t *out)
{
    int i;
    for (i = 0; i < 4; i++) {
        if (strcmp(s, wo_names[i]) == 0) {
            *out = (bs_word_order_t)i;
            return BS_OK;
        }
    }
    return BS_E_ARG;
}

const char *bs_word_order_name(bs_word_order_t w) { return wo_names[(int)w]; }

unsigned bs_vtype_regs(bs_vtype_t t) { return (t == BS_T_U16 || t == BS_T_S16) ? 1u : 2u; }

/* Puts the four bytes of two registers in A B C D order (A most significant). */
static uint32_t order32(const uint16_t *r, bs_word_order_t w)
{
    uint8_t b0 = (uint8_t)(r[0] >> 8), b1 = (uint8_t)r[0];
    uint8_t b2 = (uint8_t)(r[1] >> 8), b3 = (uint8_t)r[1];
    uint8_t a, b, c, d;
    switch (w) {
    case BS_WO_CDAB: a = b2; b = b3; c = b0; d = b1; break;
    case BS_WO_BADC: a = b1; b = b0; c = b3; d = b2; break;
    case BS_WO_DCBA: a = b3; b = b2; c = b1; d = b0; break;
    case BS_WO_ABCD:
    default: a = b0; b = b1; c = b2; d = b3; break;
    }
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d;
}

int bs_decode_value(const uint16_t *regs, bs_vtype_t t, bs_word_order_t w, double scale, double *out)
{
    double v;
    uint32_t u;
    float f;
    if (regs == NULL || out == NULL) {
        return BS_E_ARG;
    }
    switch (t) {
    case BS_T_U16: v = (double)regs[0]; break;
    case BS_T_S16: v = (double)(int16_t)regs[0]; break;
    case BS_T_U32: v = (double)order32(regs, w); break;
    case BS_T_S32: v = (double)(int32_t)order32(regs, w); break;
    case BS_T_F32:
        u = order32(regs, w);
        memcpy(&f, &u, sizeof(f)); /* IEEE 754 binary32 assumed, checked in tests */
        v = (double)f;
        break;
    default: return BS_E_ARG;
    }
    *out = v * scale;
    return BS_OK;
}

static int hexval(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

int bs_hex_parse(const char *s, uint8_t *out, size_t cap)
{
    size_t n = 0u;
    int hi = -1;
    for (; *s != '\0'; s++) {
        int v;
        if (*s == ' ' || *s == ',' || *s == ':' || *s == '\t') {
            continue;
        }
        v = hexval(*s);
        if (v < 0) {
            return BS_E_ARG;
        }
        if (hi < 0) {
            hi = v;
        } else {
            if (n >= cap) {
                return BS_E_ARG;
            }
            out[n++] = (uint8_t)((hi << 4) | v);
            hi = -1;
        }
    }
    if (hi >= 0) {
        return BS_E_ARG; /* odd number of digits */
    }
    return (int)n;
}

void bs_hex_format(const uint8_t *buf, size_t len, char *out, size_t cap)
{
    size_t i, k = 0u;
    if (cap == 0u) {
        return;
    }
    out[0] = '\0';
    for (i = 0u; i < len && k + 4u < cap; i++) {
        int w = snprintf(out + k, cap - k, i ? " %02X" : "%02X", buf[i]);
        if (w < 0) {
            break;
        }
        k += (size_t)w;
    }
}
