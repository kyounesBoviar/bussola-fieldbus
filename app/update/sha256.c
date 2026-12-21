/* sha256.c - SHA-256 (FIPS 180-4), used to verify downloaded updates.
 * Plain C99, no dependency. Tested against the FIPS 180-4 examples
 * ("abc" and the 448-bit message) in common/tests/test_core.c. */
#include "sha256.h"

#include <stdio.h>
#include <string.h>

static const uint32_t K[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

#define ROR(x, n) (((x) >> (n)) | ((x) << (32u - (n))))

static void block(bs_sha256_t *c, const uint8_t *p)
{
    uint32_t w[64], a, b, cc, d, e, f, g, h, t1, t2;
    unsigned i;
    for (i = 0u; i < 16u; i++) {
        w[i] = ((uint32_t)p[4u * i] << 24) | ((uint32_t)p[4u * i + 1u] << 16) |
               ((uint32_t)p[4u * i + 2u] << 8) | (uint32_t)p[4u * i + 3u];
    }
    for (i = 16u; i < 64u; i++) {
        uint32_t s0 = ROR(w[i - 15u], 7u) ^ ROR(w[i - 15u], 18u) ^ (w[i - 15u] >> 3);
        uint32_t s1 = ROR(w[i - 2u], 17u) ^ ROR(w[i - 2u], 19u) ^ (w[i - 2u] >> 10);
        w[i] = w[i - 16u] + s0 + w[i - 7u] + s1;
    }
    a = c->h[0]; b = c->h[1]; cc = c->h[2]; d = c->h[3];
    e = c->h[4]; f = c->h[5]; g = c->h[6]; h = c->h[7];
    for (i = 0u; i < 64u; i++) {
        t1 = h + (ROR(e, 6u) ^ ROR(e, 11u) ^ ROR(e, 25u)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
        t2 = (ROR(a, 2u) ^ ROR(a, 13u) ^ ROR(a, 22u)) + ((a & b) ^ (a & cc) ^ (b & cc));
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->h[0] += a; c->h[1] += b; c->h[2] += cc; c->h[3] += d;
    c->h[4] += e; c->h[5] += f; c->h[6] += g; c->h[7] += h;
}

void bs_sha256_init(bs_sha256_t *c)
{
    static const uint32_t H0[8] = { 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
    memcpy(c->h, H0, sizeof(H0));
    c->len = 0u;
    c->n = 0u;
}

void bs_sha256_update(bs_sha256_t *c, const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    c->len += (uint64_t)len;
    while (len > 0u) {
        size_t take = 64u - c->n;
        if (take > len) take = len;
        memcpy(c->buf + c->n, p, take);
        c->n += take; p += take; len -= take;
        if (c->n == 64u) { block(c, c->buf); c->n = 0u; }
    }
}

void bs_sha256_final(bs_sha256_t *c, uint8_t out[32])
{
    uint64_t bits = c->len * 8u;
    unsigned i;
    c->buf[c->n++] = 0x80u;
    if (c->n > 56u) {
        while (c->n < 64u) c->buf[c->n++] = 0u;
        block(c, c->buf);
        c->n = 0u;
    }
    while (c->n < 56u) c->buf[c->n++] = 0u;
    for (i = 0u; i < 8u; i++) c->buf[56u + i] = (uint8_t)(bits >> (56u - 8u * i));
    block(c, c->buf);
    for (i = 0u; i < 8u; i++) {
        out[4u * i] = (uint8_t)(c->h[i] >> 24); out[4u * i + 1u] = (uint8_t)(c->h[i] >> 16);
        out[4u * i + 2u] = (uint8_t)(c->h[i] >> 8); out[4u * i + 3u] = (uint8_t)c->h[i];
    }
}

void bs_sha256_hex(const void *data, size_t len, char out[65])
{
    bs_sha256_t c;
    uint8_t d[32];
    unsigned i;
    bs_sha256_init(&c);
    bs_sha256_update(&c, data, len);
    bs_sha256_final(&c, d);
    for (i = 0u; i < 32u; i++) (void)snprintf(out + 2u * i, 3u, "%02x", d[i]);
}

int bs_sha256_file_hex(const char *path, char out[65])
{
    FILE *f = fopen(path, "rb");
    bs_sha256_t c;
    uint8_t buf[16384], d[32];
    size_t n;
    unsigned i;
    if (f == NULL) return -1;
    bs_sha256_init(&c);
    while ((n = fread(buf, 1u, sizeof(buf), f)) > 0u) bs_sha256_update(&c, buf, n);
    if (ferror(f)) { fclose(f); return -1; }
    fclose(f);
    bs_sha256_final(&c, d);
    for (i = 0u; i < 32u; i++) (void)snprintf(out + 2u * i, 3u, "%02x", d[i]);
    return 0;
}
