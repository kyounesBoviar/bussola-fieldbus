/* serial_linux.c - serial ports on Linux (termios).
 *
 * Security and robustness choices:
 *  - O_NOCTTY: the port never becomes the controlling terminal;
 *  - O_CLOEXEC: the descriptor is not inherited by child processes;
 *  - TIOCEXCL plus flock(LOCK_EX|LOCK_NB): exclusive use, a second program
 *    gets "busy" instead of mixing its bytes into ours;
 *  - no root: access comes from the device group (dialout or uucp); on
 *    EACCES the message says which group, never "use sudo".
 * RS-485 direction: most USB adapters switch it in hardware. For UARTs whose
 * driver supports it, rs485_kernel = 1 asks the kernel to drive RTS
 * (TIOCSRS485, see Documentation/driver-api/serial/serial-rs485.rst). */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <termios.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/serial.h>
#endif

#ifndef O_CLOEXEC
#define O_CLOEXEC 0
#endif

struct bs_serial { int fd; };

static speed_t to_speed(uint32_t baud)
{
    switch (baud) {
    case 1200u: return B1200;
    case 2400u: return B2400;
    case 4800u: return B4800;
    case 9600u: return B9600;
    case 19200u: return B19200;
    case 38400u: return B38400;
    case 57600u: return B57600;
    case 115200u: return B115200;
    default: return (speed_t)0;
    }
}

static void group_hint(const char *path, char *err, size_t errlen)
{
    struct stat st;
    const char *g = "dialout";
    if (stat(path, &st) == 0) {
        struct group *gr = getgrgid(st.st_gid);
        if (gr != NULL && gr->gr_name != NULL) g = gr->gr_name;
    }
    snprintf(err, errlen, "%s: permission denied. Add your user to the '%s' group "
             "(sudo usermod -aG %s $USER), then log out and in. Do not run Bussola as root.",
             path, g, g);
}

int bs_plat_serial_open(bs_serial_t **out, const char *path, const bs_serial_cfg_t *cfg,
                        char *err, size_t errlen)
{
    struct termios t;
    speed_t sp = to_speed(cfg->baud);
    bs_serial_t *s;
    int fd;
    *out = NULL;
    if (sp == (speed_t)0) {
        snprintf(err, errlen, "unsupported baud rate %lu", (unsigned long)cfg->baud);
        return BS_E_ARG;
    }
    fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        int e = errno;
        if (e == EACCES || e == EPERM) { group_hint(path, err, errlen); return BS_E_PERM; }
        if (e == EBUSY) { snprintf(err, errlen, "%s is in use by another program", path); return BS_E_BUSY; }
        snprintf(err, errlen, "%s: %s", path, strerror(e));
        return BS_E_PORT;
    }
    if (flock(fd, LOCK_EX | LOCK_NB) != 0) {
        snprintf(err, errlen, "%s is in use by another program", path);
        close(fd);
        return BS_E_BUSY;
    }
    (void)ioctl(fd, TIOCEXCL);
    if (tcgetattr(fd, &t) != 0) {
        snprintf(err, errlen, "%s is not a serial port (%s)", path, strerror(errno));
        close(fd);
        return BS_E_PORT;
    }
    cfmakeraw(&t);
    t.c_cflag |= (tcflag_t)(CLOCAL | CREAD);
    t.c_cflag &= (tcflag_t)~(CSIZE | PARENB | PARODD | CSTOPB);
    t.c_cflag |= (cfg->data_bits == 7u) ? CS7 : CS8;
    if (cfg->parity == 'E') t.c_cflag |= PARENB;
    if (cfg->parity == 'O') t.c_cflag |= (tcflag_t)(PARENB | PARODD);
    if (cfg->stop_bits == 2u) t.c_cflag |= CSTOPB;
#ifdef CRTSCTS
    t.c_cflag &= (tcflag_t)~CRTSCTS;
#endif
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    (void)cfsetispeed(&t, sp);
    (void)cfsetospeed(&t, sp);
    if (tcsetattr(fd, TCSANOW, &t) != 0) {
        snprintf(err, errlen, "%s: settings refused (%s)", path, strerror(errno));
        close(fd);
        return BS_E_PORT;
    }
#if defined(__linux__) && defined(TIOCSRS485)
    if (cfg->rs485_kernel != 0u) {
        struct serial_rs485 r;
        memset(&r, 0, sizeof(r));
        r.flags = SER_RS485_ENABLED | SER_RS485_RTS_ON_SEND;
        if (ioctl(fd, TIOCSRS485, &r) != 0) {
            snprintf(err, errlen, "%s: the driver does not support kernel RS-485 mode", path);
            close(fd);
            return BS_E_UNSUPPORTED;
        }
    }
#endif
    (void)tcflush(fd, TCIOFLUSH);
    s = (bs_serial_t *)calloc(1u, sizeof(*s));
    if (s == NULL) { close(fd); return BS_E_NOMEM; }
    s->fd = fd;
    *out = s;
    return BS_OK;
}

int bs_plat_serial_write(bs_serial_t *s, const uint8_t *buf, size_t len)
{
    size_t done = 0u;
    while (done < len) {
        ssize_t n = write(s->fd, buf + done, len - done);
        if (n < 0) {
            if (errno == EAGAIN || errno == EINTR) {
                struct pollfd p;
                p.fd = s->fd; p.events = POLLOUT; p.revents = 0;
                (void)poll(&p, 1, 100);
                continue;
            }
            return BS_E_IO;
        }
        done += (size_t)n;
    }
    return (tcdrain(s->fd) == 0) ? BS_OK : BS_E_IO; /* the frame is on the wire */
}

int bs_plat_serial_read(bs_serial_t *s, uint8_t *buf, size_t cap, uint32_t timeout_ms)
{
    struct pollfd p;
    int r;
    ssize_t n;
    p.fd = s->fd; p.events = POLLIN; p.revents = 0;
    r = poll(&p, 1, (int)timeout_ms);
    if (r < 0) return (errno == EINTR) ? 0 : BS_E_IO;
    if (r == 0) return 0;
    if ((p.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0 && (p.revents & POLLIN) == 0) return BS_E_IO;
    n = read(s->fd, buf, cap);
    if (n < 0) return (errno == EAGAIN || errno == EINTR) ? 0 : BS_E_IO;
    return (int)n;
}

void bs_plat_serial_flush_input(bs_serial_t *s) { (void)tcflush(s->fd, TCIFLUSH); }

void bs_plat_serial_close(bs_serial_t *s)
{
    if (s == NULL) return;
    (void)ioctl(s->fd, TIOCNXCL);
    (void)flock(s->fd, LOCK_UN);
    (void)close(s->fd);
    free(s);
}
