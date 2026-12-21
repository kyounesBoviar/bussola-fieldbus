/* bs_err.c - text for error codes. Modbus exception names follow the
 * Modbus Application Protocol Specification V1.1b3, section 7. */
#include "bs_err.h"

static const char *exception_name(int code)
{
    switch (code) {
    case 1: return "Modbus exception 01: illegal function";
    case 2: return "Modbus exception 02: illegal data address";
    case 3: return "Modbus exception 03: illegal data value";
    case 4: return "Modbus exception 04: server device failure";
    case 5: return "Modbus exception 05: acknowledge";
    case 6: return "Modbus exception 06: server device busy";
    case 8: return "Modbus exception 08: memory parity error";
    case 10: return "Modbus exception 0A: gateway path unavailable";
    case 11: return "Modbus exception 0B: gateway target failed to respond";
    default: return "Modbus exception: unknown code";
    }
}

const char *bs_strerror(int code)
{
    if (code <= BS_E_EXCEPTION_BASE) {
        return exception_name(BS_E_EXCEPTION_BASE - code);
    }
    switch (code) {
    case BS_OK: return "ok";
    case BS_E_ARG: return "invalid argument";
    case BS_E_PORT: return "port could not be used";
    case BS_E_PERM: return "access refused by the operating system";
    case BS_E_BUSY: return "port in use by another program";
    case BS_E_TIMEOUT: return "no reply (timeout)";
    case BS_E_CRC: return "check failed (CRC or LRC)";
    case BS_E_FRAME: return "malformed reply";
    case BS_E_IO: return "read or write failed";
    case BS_E_NOMEM: return "out of memory";
    case BS_E_FORMAT: return "file content not valid";
    case BS_E_NOTFOUND: return "not found";
    case BS_E_UNSUPPORTED: return "not supported on this system";
    default: return "error";
    }
}
