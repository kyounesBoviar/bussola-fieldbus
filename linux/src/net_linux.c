/* net_linux.c - TCP client for Modbus TCP (BSD sockets).
 * Client only: Bussola never opens a listening socket. Connect has a
 * timeout (non-blocking connect + poll), TCP_NODELAY and SO_KEEPALIVE are
 * set as the Modbus TCP implementation guide recommends (section 4.2). */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

struct bs_tcp { int fd; };

static int connect_timeout(int fd, const struct sockaddr *a, socklen_t alen, uint32_t timeout_ms)
{
    int flags = fcntl(fd, F_GETFL, 0);
    int rc, soerr = 0;
    socklen_t sl = sizeof(soerr);
    struct pollfd p;
    (void)fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    rc = connect(fd, a, alen);
    if (rc != 0 && errno != EINPROGRESS) return -1;
    if (rc != 0) {
        p.fd = fd; p.events = POLLOUT; p.revents = 0;
        if (poll(&p, 1, (int)timeout_ms) <= 0) return -1;
        if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &sl) != 0 || soerr != 0) return -1;
    }
    (void)fcntl(fd, F_SETFL, flags);
    return 0;
}

int bs_plat_tcp_open(bs_tcp_t **out, const char *host, uint16_t port, uint32_t timeout_ms,
                     char *err, size_t errlen)
{
    struct addrinfo hints, *res = NULL, *a;
    char ps[8];
    int fd = -1, one = 1;
    bs_tcp_t *t;
    *out = NULL;
    snprintf(ps, sizeof(ps), "%u", (unsigned)port);
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, ps, &hints, &res) != 0 || res == NULL) {
        snprintf(err, errlen, "cannot resolve %s", host);
        return BS_E_PORT;
    }
    for (a = res; a != NULL; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        if (connect_timeout(fd, a->ai_addr, a->ai_addrlen, timeout_ms) == 0) break;
        close(fd);
        fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) {
        snprintf(err, errlen, "cannot connect to %s:%u", host, (unsigned)port);
        return BS_E_PORT;
    }
    (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
    (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
    (void)setsockopt(fd, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof(one));
    t = (bs_tcp_t *)calloc(1u, sizeof(*t));
    if (t == NULL) { close(fd); return BS_E_NOMEM; }
    t->fd = fd;
    *out = t;
    return BS_OK;
}

int bs_plat_tcp_write(bs_tcp_t *t, const uint8_t *buf, size_t len)
{
    size_t done = 0u;
    while (done < len) {
        ssize_t n = send(t->fd, buf + done, len - done, MSG_NOSIGNAL);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            return BS_E_IO;
        }
        done += (size_t)n;
    }
    return BS_OK;
}

int bs_plat_tcp_read(bs_tcp_t *t, uint8_t *buf, size_t cap, uint32_t timeout_ms)
{
    struct pollfd p;
    ssize_t n;
    int r;
    p.fd = t->fd; p.events = POLLIN; p.revents = 0;
    r = poll(&p, 1, (int)timeout_ms);
    if (r < 0) return (errno == EINTR) ? 0 : BS_E_IO;
    if (r == 0) return 0;
    n = recv(t->fd, buf, cap, 0);
    if (n == 0) return BS_E_IO; /* server closed the connection */
    if (n < 0) return (errno == EINTR || errno == EAGAIN) ? 0 : BS_E_IO;
    return (int)n;
}

void bs_plat_tcp_close(bs_tcp_t *t)
{
    if (t == NULL) return;
    (void)close(t->fd);
    free(t);
}
