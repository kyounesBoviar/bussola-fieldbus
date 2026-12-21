/* sha256.h - SHA-256 (FIPS 180-4) for checking downloaded updates. */
#ifndef BS_SHA256_H
#define BS_SHA256_H
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t h[8];
    uint64_t len;
    uint8_t buf[64];
    size_t n;
} bs_sha256_t;

void bs_sha256_init(bs_sha256_t *c);
void bs_sha256_update(bs_sha256_t *c, const void *data, size_t len);
void bs_sha256_final(bs_sha256_t *c, uint8_t out[32]);
void bs_sha256_hex(const void *data, size_t len, char out[65]);   /* lower-case hex */
int bs_sha256_file_hex(const char *path, char out[65]);            /* 0 or -1 */

#endif
