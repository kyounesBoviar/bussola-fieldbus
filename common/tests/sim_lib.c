/* sim_lib.c - see sim_lib.h. Test code: POSIX only. */
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE /* macOS: keep cfmakeraw visible next to _XOPEN_SOURCE */
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 600
#endif
#include "sim_lib.h"
#include "../core/codec/codec.h"
#include "../platform/platform.h"

#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <termios.h>
#include <unistd.h>

static uint16_t regs[100];

/* Applies a request PDU; writes the reply PDU; returns its length. */
static size_t handle(const uint8_t *q, size_t n, uint8_t *r)
{
    uint16_t addr, qty, i;
    if (n < 5u) return 0u;
    addr = (uint16_t)((q[1] << 8) | q[2]);
    qty = (uint16_t)((q[3] << 8) | q[4]);
    {   /* registers 90-91 change over time, to try polling and the trend chart:
         * 90 = a slow oscillation around 500, 91 = a request counter */
        static uint16_t counter = 0u;
        double t = (double)bs_plat_ms() / 1000.0;
        regs[90] = (uint16_t)(500.0 + 300.0 * sin(t * 1.2566) * exp(-0.02 * fmod(t, 60.0)));
        regs[91] = counter++;
    }
    switch (q[0]) {
    case 0x03:
    case 0x04:
        if (qty < 1u || qty > 125u || addr + qty > 100u) goto ex2;
        r[0] = q[0];
        r[1] = (uint8_t)(2u * qty);
        for (i = 0u; i < qty; i++) {
            r[2u + 2u * i] = (uint8_t)(regs[addr + i] >> 8);
            r[3u + 2u * i] = (uint8_t)regs[addr + i];
        }
        return 2u + 2u * qty;
    case 0x06:
        if (addr >= 100u) goto ex2;
        regs[addr] = qty;
        memcpy(r, q, 5u);
        return 5u;
    case 0x10:
        if (qty < 1u || addr + qty > 100u || n < 6u + 2u * qty) goto ex2;
        for (i = 0u; i < qty; i++) regs[addr + i] = (uint16_t)((q[6u + 2u * i] << 8) | q[7u + 2u * i]);
        memcpy(r, q, 5u);
        return 5u;
    default:
        r[0] = (uint8_t)(q[0] | 0x80u);
        r[1] = 0x01u;
        return 2u;
    }
ex2:
    r[0] = (uint8_t)(q[0] | 0x80u);
    r[1] = 0x02u;
    return 2u;
}

static void init_regs(uint8_t unit)
{
    int i;
    for (i = 0; i < 100; i++) regs[i] = (uint16_t)(i * 10);
    regs[0] = unit;
    regs[51] = 8400u; /* 840.0 Hz x 10 */
    regs[60] = 0x3F80u; regs[61] = 0x0000u; /* 1.0f in ABCD */
}

void sim_serve_serial(int fd, uint8_t unit, int ascii)
{
    uint8_t buf[600], reply[300], out[700];
    size_t n = 0u;
    init_regs(unit);
    for (;;) {
        struct pollfd p;
        int r;
        p.fd = fd; p.events = POLLIN; p.revents = 0;
        r = poll(&p, 1, n ? 5 : 1000);
        if (r < 0) return;
        if (r > 0) {
            ssize_t k = read(fd, buf + n, sizeof(buf) - n);
            if (k <= 0) return;
            n += (size_t)k;
            if (!ascii) continue; /* RTU: wait for silence */
            if (n < 2u || buf[n - 1u] != '\n') continue;
        }
        if (n == 0u) continue;
        if (!ascii) {
            size_t len;
            if (n >= 4u && bs_crc16_modbus(buf, n) == 0u && buf[0] == unit) {
                uint16_t crc;
                len = handle(buf + 1, n - 3u, reply + 1);
                if (len > 0u) {
                    reply[0] = unit;
                    crc = bs_crc16_modbus(reply, len + 1u);
                    reply[len + 1u] = (uint8_t)crc;
                    reply[len + 2u] = (uint8_t)(crc >> 8);
                    if (write(fd, reply, len + 3u) < 0) return;
                }
            }
        } else {
            uint8_t raw[300];
            size_t i, m = 0u, len, k = 0u;
            uint8_t lrc;
            char hex[3] = { 0, 0, 0 };
            for (i = 1u; i + 3u < n && m < sizeof(raw); i += 2u) {
                hex[0] = (char)buf[i]; hex[1] = (char)buf[i + 1u];
                raw[m++] = (uint8_t)strtol(hex, NULL, 16);
            }
            if (buf[0] == ':' && m >= 3u && bs_lrc(raw, m - 1u) == raw[m - 1u] && raw[0] == unit) {
                len = handle(raw + 1, m - 2u, reply + 1);
                reply[0] = unit;
                lrc = bs_lrc(reply, len + 1u);
                out[k++] = ':';
                for (i = 0u; i < len + 1u; i++) k += (size_t)sprintf((char *)out + k, "%02X", reply[i]);
                k += (size_t)sprintf((char *)out + k, "%02X\r\n", lrc);
                if (write(fd, out, k) < 0) return;
            }
        }
        n = 0u;
    }
}

void sim_serve_tcp(int lfd, uint8_t unit, int max_connections)
{
    int c;
    init_regs(unit);
    for (c = 0; c < max_connections; c++) {
        int fd = accept(lfd, NULL, NULL);
        uint8_t q[300], r[300];
        if (fd < 0) return;
        for (;;) {
            ssize_t k = recv(fd, q, 7, MSG_WAITALL);
            size_t len, rl;
            if (k != 7) break;
            len = ((size_t)q[4] << 8) | q[5];
            if (len < 2u || len > 254u) break;
            if (recv(fd, q + 7, len - 1u, MSG_WAITALL) != (ssize_t)(len - 1u)) break;
            if (q[6] != unit && q[6] != 255u) continue; /* gateway: no such unit, stay silent */
            rl = handle(q + 7, len - 1u, r + 7);
            memcpy(r, q, 4u);
            r[4] = (uint8_t)((rl + 1u) >> 8);
            r[5] = (uint8_t)(rl + 1u);
            r[6] = q[6];
            if (send(fd, r, rl + 7u, 0) < 0) break;
        }
        close(fd);
    }
}

int sim_open_pty(char *slave_path, unsigned cap)
{
    int fd = posix_openpt(O_RDWR | O_NOCTTY);
    struct termios t;
    if (fd < 0 || grantpt(fd) != 0 || unlockpt(fd) != 0) return -1;
    snprintf(slave_path, cap, "%s", ptsname(fd));
    if (tcgetattr(fd, &t) == 0) {
        cfmakeraw(&t);
        (void)tcsetattr(fd, TCSANOW, &t);
    }
    return fd;
}
