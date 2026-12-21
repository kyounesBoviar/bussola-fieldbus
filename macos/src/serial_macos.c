/* serial_macos.c - serial ports on macOS (termios), Apple Silicon and Intel.
 *
 * Security and robustness choices:
 *  - open the call-out device /dev/cu.*, never /dev/tty.* (the tty node
 *    waits for carrier detect and can block the program);
 *  - O_NOCTTY, close-on-exec, TIOCEXCL plus flock: exclusive use;
 *  - no administrator rights: on macOS serial nodes are open to the logged-in
 *    user; a USB adapter whose driver is a system or driver extension must be
 *    approved once in System Settings > Privacy & Security;
 *  - a future sandboxed app needs the com.apple.security.device.serial
 *    entitlement; this console program is not sandboxed and asks for nothing.
 * Only the standard termios speeds are used, available since Mac OS X 10.4,
 * so old Intel Macs work too. */
#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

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
    if (strncmp(path, "/dev/tty.", 9) == 0) {
        snprintf(err, errlen, "use the call-out node /dev/cu.%s instead of %s", path + 9, path);
        return BS_E_ARG;
    }
    fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        int e = errno;
        if (e == EACCES || e == EPERM) {
            snprintf(err, errlen, "%s: access refused. If the adapter driver is new, approve it in "
                     "System Settings > Privacy & Security. Do not run Bussola with sudo.", path);
            return BS_E_PERM;
        }
        if (e == EBUSY) { snprintf(err, errlen, "%s is in use by another program", path); return BS_E_BUSY; }
        snprintf(err, errlen, "%s: %s", path, strerror(e));
        return BS_E_PORT;
    }
    (void)fcntl(fd, F_SETFD, FD_CLOEXEC);
    if (flock(fd, LOCK_EX | LOCK_NB) != 0 || ioctl(fd, TIOCEXCL) != 0) {
        snprintf(err, errlen, "%s is in use by another program", path);
        close(fd);
        return BS_E_BUSY;
    }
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
    if (cfg->rs485_kernel != 0u) {
        snprintf(err, errlen, "kernel RS-485 mode is a Linux feature; the USB adapter switches direction itself");
        close(fd);
        return BS_E_UNSUPPORTED;
    }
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
    return (tcdrain(s->fd) == 0) ? BS_OK : BS_E_IO;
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
