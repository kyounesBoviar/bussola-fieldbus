/* net_win.c - TCP client for Modbus TCP on Windows (Winsock 2.2).
 * Client only: no listening socket, so Windows Defender Firewall has no
 * inbound rule to ask for. Connect uses a timeout (non-blocking + select). */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct bs_tcp { SOCKET s; };

static int wsa_started = 0;

static int connect_timeout(SOCKET s, const struct sockaddr *a, int alen, uint32_t timeout_ms)
{
    u_long nb = 1;
    fd_set ws, es;
    struct timeval tv;
    int soerr = 0, sl = sizeof(soerr);
    (void)ioctlsocket(s, FIONBIO, &nb);
    if (connect(s, a, alen) != 0 && WSAGetLastError() != WSAEWOULDBLOCK) return -1;
    FD_ZERO(&ws); FD_SET(s, &ws);
    FD_ZERO(&es); FD_SET(s, &es);
    tv.tv_sec = (long)(timeout_ms / 1000u);
    tv.tv_usec = (long)((timeout_ms % 1000u) * 1000u);
    if (select(0, NULL, &ws, &es, &tv) <= 0 || FD_ISSET(s, &es)) return -1;
    if (getsockopt(s, SOL_SOCKET, SO_ERROR, (char *)&soerr, &sl) != 0 || soerr != 0) return -1;
    nb = 0;
    (void)ioctlsocket(s, FIONBIO, &nb);
    return 0;
}

int bs_plat_tcp_open(bs_tcp_t **out, const char *host, uint16_t port, uint32_t timeout_ms,
                     char *err, size_t errlen)
{
    struct addrinfo hints, *res = NULL, *a;
    char ps[8];
    SOCKET s = INVALID_SOCKET;
    BOOL one = TRUE;
    bs_tcp_t *t;
    *out = NULL;
    if (!wsa_started) {
        WSADATA w;
        if (WSAStartup(MAKEWORD(2, 2), &w) != 0) {
            snprintf(err, errlen, "Winsock could not start");
            return BS_E_PORT;
        }
        wsa_started = 1;
    }
    snprintf(ps, sizeof(ps), "%u", (unsigned)port);
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, ps, &hints, &res) != 0 || res == NULL) {
        snprintf(err, errlen, "cannot resolve %s", host);
        return BS_E_PORT;
    }
    for (a = res; a != NULL; a = a->ai_next) {
        s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (s == INVALID_SOCKET) continue;
        if (connect_timeout(s, a->ai_addr, (int)a->ai_addrlen, timeout_ms) == 0) break;
        closesocket(s);
        s = INVALID_SOCKET;
    }
    freeaddrinfo(res);
    if (s == INVALID_SOCKET) {
        snprintf(err, errlen, "cannot connect to %s:%u", host, (unsigned)port);
        return BS_E_PORT;
    }
    (void)setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
    (void)setsockopt(s, SOL_SOCKET, SO_KEEPALIVE, (const char *)&one, sizeof(one));
    (void)SetHandleInformation((HANDLE)s, HANDLE_FLAG_INHERIT, 0);
    t = (bs_tcp_t *)calloc(1u, sizeof(*t));
    if (t == NULL) { closesocket(s); return BS_E_NOMEM; }
    t->s = s;
    *out = t;
    return BS_OK;
}

int bs_plat_tcp_write(bs_tcp_t *t, const uint8_t *buf, size_t len)
{
    size_t done = 0u;
    while (done < len) {
        int n = send(t->s, (const char *)buf + done, (int)(len - done), 0);
        if (n <= 0) return BS_E_IO;
        done += (size_t)n;
    }
    return BS_OK;
}

int bs_plat_tcp_read(bs_tcp_t *t, uint8_t *buf, size_t cap, uint32_t timeout_ms)
{
    fd_set rs;
    struct timeval tv;
    int r, n;
    FD_ZERO(&rs); FD_SET(t->s, &rs);
    tv.tv_sec = (long)(timeout_ms / 1000u);
    tv.tv_usec = (long)((timeout_ms % 1000u) * 1000u);
    r = select(0, &rs, NULL, NULL, &tv);
    if (r < 0) return BS_E_IO;
    if (r == 0) return 0;
    n = recv(t->s, (char *)buf, (int)cap, 0);
    return (n <= 0) ? BS_E_IO : n;
}

void bs_plat_tcp_close(bs_tcp_t *t)
{
    if (t == NULL) return;
    closesocket(t->s);
    free(t);
}
