/* dut.h - a device under test, as the developer describes and saves it.
 *
 * One JSON file per device, in the user's private folder (never in the
 * repository). The port is stored per operating system, because the same
 * adapter is /dev/cu.usbserial-X on macOS, /dev/ttyUSB0 on Linux and COM5 on
 * Windows; the file also records where and when it was saved. */
#ifndef BS_DUT_H
#define BS_DUT_H

#include <stddef.h>
#include <stdint.h>

#include "../codec/codec.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BS_DUT_FORMAT "bussola-device/1"
#define BS_DUT_MAX_REGS 64

typedef struct {
    char name[48];
    uint16_t address;
    bs_vtype_t type;
    double scale;
    char unit[16];
} bs_reg_desc_t;

typedef struct {
    char name[64];
    char family[16];      /* "modbus" */
    char protocol[24];    /* "modbus-rtu" */
    char medium[24];      /* "rs485-2w" */
    /* link */
    char port_macos[160], port_linux[160], port_windows[160];
    uint32_t baud;
    char parity;          /* N E O */
    uint8_t data_bits, stop_bits;
    uint8_t rs485_kernel; /* Linux only */
    char host[128];
    uint16_t tcp_port;
    /* Modbus conventions (they differ by vendor) */
    uint8_t unit_id;
    uint32_t timeout_ms, silence_ms, delay_ms;
    uint8_t retries;
    uint8_t address_base; /* 0: PDU addresses; 1: manual counts from 1 */
    bs_word_order_t word_order;
    uint8_t read_function;/* 3 or 4 */
    uint8_t max_regs;
    uint8_t strip_echo;
    /* register map */
    bs_reg_desc_t regs[BS_DUT_MAX_REGS];
    int n_regs;
    /* provenance */
    char saved_os[16], saved_os_version[64], saved_arch[16], saved_app[16], saved_time[32];
    char notes[256];
} bs_dut_t;

void bs_dut_defaults(bs_dut_t *d, const char *protocol);
/* Port for this operating system ("macos", "linux", "windows"). */
const char *bs_dut_port(const bs_dut_t *d, const char *os);
void bs_dut_set_port(bs_dut_t *d, const char *os, const char *port);

int bs_dut_to_json(const bs_dut_t *d, char *out, size_t cap);
int bs_dut_from_json(bs_dut_t *d, const char *text, size_t len, char *err, size_t errlen);

/* File helpers: the file name is derived from the name (letters, digits, '-'). */
void bs_dut_file_name(const char *name, char *out, size_t cap);
int bs_dut_save(const bs_dut_t *d, const char *dir, char *path_out, size_t cap);
int bs_dut_load(bs_dut_t *d, const char *path, char *err, size_t errlen);

#ifdef __cplusplus
}
#endif
#endif
