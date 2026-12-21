/* serial_win.c - serial ports on Windows (Win32), from Windows 7 to 11.
 *
 * Security and robustness choices:
 *  - CreateFile with share mode 0: exclusive use, a second program gets
 *    ERROR_ACCESS_DENIED (reported as "in use");
 *  - the \\.\COMn form, required from COM10 and valid for all;
 *  - no administrator rights: COM ports are open to the logged-in user;
 *  - COMMTIMEOUTS with ReadIntervalTimeout = MAXDWORD and both read
 *    totals set: ReadFile returns as soon as one byte is there or after
 *    the timeout, documented behaviour of SetCommTimeouts. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "../../common/platform/platform.h"
#include "../../common/core/util/bs_err.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct bs_serial { HANDLE h; DWORD last_timeout; };

int bs_plat_serial_open(bs_serial_t **out, const char *path, const bs_serial_cfg_t *cfg,
                        char *err, size_t errlen)
{
    char dev[96];
    HANDLE h;
    DCB dcb;
    bs_serial_t *s;
    *out = NULL;
    if (strncmp(path, "\\\\.\\", 4) == 0) {
        snprintf(dev, sizeof(dev), "%s", path);
    } else {
        snprintf(dev, sizeof(dev), "\\\\.\\%s", path);
    }
    h = CreateFileA(dev, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e = GetLastError();
        if (e == ERROR_ACCESS_DENIED) {
            snprintf(err, errlen, "%s is in use by another program (or a driver holds it)", path);
            return BS_E_BUSY;
        }
        if (e == ERROR_FILE_NOT_FOUND) {
            snprintf(err, errlen, "%s does not exist; check Device Manager > Ports (COM & LPT)", path);
            return BS_E_PORT;
        }
        snprintf(err, errlen, "%s: cannot open (Windows error %lu)", path, (unsigned long)e);
        return BS_E_PORT;
    }
    memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!GetCommState(h, &dcb)) {
        snprintf(err, errlen, "%s is not a serial port", path);
        CloseHandle(h);
        return BS_E_PORT;
    }
    dcb.BaudRate = cfg->baud;
    dcb.ByteSize = (cfg->data_bits == 7u) ? 7 : 8;
    dcb.fBinary = TRUE;
    dcb.fParity = (cfg->parity == 'N') ? FALSE : TRUE;
    dcb.Parity = (cfg->parity == 'E') ? EVENPARITY : (cfg->parity == 'O') ? ODDPARITY : NOPARITY;
    dcb.StopBits = (cfg->stop_bits == 2u) ? TWOSTOPBITS : ONESTOPBIT;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDsrSensitivity = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fErrorChar = FALSE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;
    if (!SetCommState(h, &dcb)) {
        snprintf(err, errlen, "%s: settings refused (Windows error %lu)", path, (unsigned long)GetLastError());
        CloseHandle(h);
        return BS_E_PORT;
    }
    if (cfg->rs485_kernel != 0u) {
        snprintf(err, errlen, "kernel RS-485 mode is a Linux feature; the USB adapter switches direction itself");
        CloseHandle(h);
        return BS_E_UNSUPPORTED;
    }
    (void)PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    s = (bs_serial_t *)calloc(1u, sizeof(*s));
    if (s == NULL) { CloseHandle(h); return BS_E_NOMEM; }
    s->h = h;
    s->last_timeout = 0xFFFFFFFFu;
    *out = s;
    return BS_OK;
}

int bs_plat_serial_write(bs_serial_t *s, const uint8_t *buf, size_t len)
{
    DWORD n = 0;
    if (!WriteFile(s->h, buf, (DWORD)len, &n, NULL) || n != (DWORD)len) return BS_E_IO;
    (void)FlushFileBuffers(s->h);
    return BS_OK;
}

int bs_plat_serial_read(bs_serial_t *s, uint8_t *buf, size_t cap, uint32_t timeout_ms)
{
    DWORD n = 0;
    if (s->last_timeout != timeout_ms) {
        COMMTIMEOUTS to;
        memset(&to, 0, sizeof(to));
        to.ReadIntervalTimeout = MAXDWORD;
        to.ReadTotalTimeoutMultiplier = MAXDWORD;
        to.ReadTotalTimeoutConstant = (timeout_ms != 0u) ? timeout_ms : 1u;
        to.WriteTotalTimeoutConstant = 1000u;
        if (!SetCommTimeouts(s->h, &to)) return BS_E_IO;
        s->last_timeout = timeout_ms;
    }
    if (!ReadFile(s->h, buf, (DWORD)cap, &n, NULL)) return BS_E_IO;
    return (int)n;
}

void bs_plat_serial_flush_input(bs_serial_t *s) { (void)PurgeComm(s->h, PURGE_RXCLEAR); }

void bs_plat_serial_close(bs_serial_t *s)
{
    if (s == NULL) return;
    (void)CloseHandle(s->h);
    free(s);
}
