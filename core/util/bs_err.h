/* bs_err.h - one error space for the whole program.
 * Every function that can fail returns 0 or one of these negative codes;
 * there is no global error variable. Modbus exceptions are reported as
 * BS_E_EXCEPTION_BASE - code (so exception 2 is -102). */
#ifndef BS_ERR_H
#define BS_ERR_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    BS_OK = 0,
    BS_E_ARG = -1,        /* invalid argument */
    BS_E_PORT = -2,       /* port could not be used */
    BS_E_PERM = -3,       /* the operating system refused access */
    BS_E_BUSY = -4,       /* port already in use by another program */
    BS_E_TIMEOUT = -5,    /* no reply in time */
    BS_E_CRC = -6,        /* CRC or LRC check failed */
    BS_E_FRAME = -7,      /* malformed reply, wrong address or function */
    BS_E_IO = -8,         /* read or write failed */
    BS_E_NOMEM = -9,      /* out of memory */
    BS_E_FORMAT = -10,    /* file content not valid */
    BS_E_NOTFOUND = -11,  /* no such device, file or entry */
    BS_E_UNSUPPORTED = -12,
    BS_E_EXCEPTION_BASE = -100
};

const char *bs_strerror(int code);

#ifdef __cplusplus
}
#endif
#endif
