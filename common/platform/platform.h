/* platform.h - the contract every operating system folder implements.
 *
 * Bussola keeps all operating-system code under <os>/src/ (macos, linux, windows). The core,
 * the families and the console never include a system header that is not
 * part of ISO C99; they call only the functions declared here.
 *
 * Each platform folder provides the same five files:
 *   serial_<os>.c   open/read/write/close a serial port
 *   net_<os>.c      TCP client socket
 *   enum_<os>.c     list serial ports and network interfaces
 *   sys_<os>.c      clock, sleep, keyboard poll, OS identity
 *   files_<os>.c    private data folder, atomic file write, directory listing
 */
#ifndef BS_PLATFORM_H
#define BS_PLATFORM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- serial ------------------------------------------------------------ */

typedef struct bs_serial bs_serial_t; /* opaque, defined per platform */

typedef struct {
    uint32_t baud;      /* 1200 .. 115200 */
    uint8_t data_bits;  /* 7 or 8 */
    char parity;        /* 'N', 'E', 'O' */
    uint8_t stop_bits;  /* 1 or 2 */
    uint8_t rs485_kernel; /* Linux only: ask the driver to drive RTS for RS-485 direction */
} bs_serial_cfg_t;

/* Opens the port for exclusive use. Returns 0 or a negative BS_E* code and an
 * explanation in err (for example a permission hint). */
int bs_plat_serial_open(bs_serial_t **out, const char *path, const bs_serial_cfg_t *cfg,
                        char *err, size_t errlen);
int bs_plat_serial_write(bs_serial_t *s, const uint8_t *buf, size_t len);
/* Waits at most timeout_ms for the first byte, returns bytes read, 0 on
 * timeout, negative on error. */
int bs_plat_serial_read(bs_serial_t *s, uint8_t *buf, size_t cap, uint32_t timeout_ms);
void bs_plat_serial_flush_input(bs_serial_t *s);
void bs_plat_serial_close(bs_serial_t *s);

/* ---- TCP client -------------------------------------------------------- */

typedef struct bs_tcp bs_tcp_t;

int bs_plat_tcp_open(bs_tcp_t **out, const char *host, uint16_t port, uint32_t timeout_ms,
                     char *err, size_t errlen);
int bs_plat_tcp_write(bs_tcp_t *t, const uint8_t *buf, size_t len);
int bs_plat_tcp_read(bs_tcp_t *t, uint8_t *buf, size_t cap, uint32_t timeout_ms);
void bs_plat_tcp_close(bs_tcp_t *t);

/* ---- enumeration (used by discovery/) ---------------------------------- */

enum { BS_PORT_SERIAL = 0, BS_PORT_NETWORK = 1 };

typedef struct {
    int kind;              /* BS_PORT_SERIAL or BS_PORT_NETWORK */
    char path[160];        /* what to open: /dev/cu.x, /dev/ttyUSB0, COM5; or an IP address */
    char label[96];        /* short human name */
    char detail[128];      /* driver, stable name or interface name */
    int usable;            /* 1: this user may open it now */
    char hint[128];        /* why not, and what to do (never "run as root") */
} bs_port_info_t;

int bs_plat_enum_serial(bs_port_info_t *out, int max);
int bs_plat_enum_network(bs_port_info_t *out, int max);

/* ---- system -------------------------------------------------------------- */

uint32_t bs_plat_ms(void);          /* monotonic milliseconds; wraps, compare with differences */
void bs_plat_sleep_ms(uint32_t ms);
int bs_plat_key_pressed(void);      /* 1 when the user pressed Enter (consumes the line) */
const char *bs_plat_os_id(void);    /* "macos", "linux" or "windows" */
void bs_plat_os_version(char *out, size_t n);
const char *bs_plat_arch(void);     /* "arm64", "x86_64", "x86", ... */
void bs_plat_utc_now(char *out, size_t n); /* ISO 8601, e.g. 2026-12-21T22:00:00Z */

/* ---- files ----------------------------------------------------------------- */

/* Folder for saved devices under test, created private to the user (0700 or
 * the user's own profile on Windows). BUSSOLA_HOME overrides it, for tests. */
int bs_plat_devices_dir(char *out, size_t n);
/* Writes a file through a temporary name and an atomic rename, mode 0600. */
int bs_plat_write_file_atomic(const char *path, const char *data, size_t len);
/* Calls fn for each regular file ending in suffix, in no particular order. */
int bs_plat_list_dir(const char *dir, const char *suffix,
                     void (*fn)(const char *path, void *user), void *user);
int bs_plat_remove_file(const char *path);
char bs_plat_path_sep(void);

/* ---- threads ------------------------------------------------------------
 * The window runs bus traffic and downloads on a background thread so that
 * the interface never freezes during a timeout. The core itself stays single-
 * threaded: one session is used by one thread only. */
typedef struct bs_mutex bs_mutex_t;
int bs_plat_thread_start(void (*fn)(void *arg), void *arg); /* detached; BS_OK or BS_E_IO */
bs_mutex_t *bs_plat_mutex_new(void);
void bs_plat_mutex_lock(bs_mutex_t *m);
void bs_plat_mutex_unlock(bs_mutex_t *m);
void bs_plat_mutex_free(bs_mutex_t *m);

#ifdef __cplusplus
}
#endif
#endif
