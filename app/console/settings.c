/* settings.c - one place that knows the editable settings of a device.
 * Used by the wizard and by the "set" command, so names and ranges are the
 * same everywhere. */
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int num(const char *v, long lo, long hi, long *out)
{
    char *end;
    long x = strtol(v, &end, 10);
    if (*v == '\0' || *end != '\0' || x < lo || x > hi) return 0;
    *out = x;
    return 1;
}

int settings_set(bs_dut_t *d, const char *os, const char *key, const char *v, char *msg, size_t cap)
{
    long x;
    msg[0] = '\0';
    if (strcmp(key, "name") == 0) { snprintf(d->name, sizeof(d->name), "%s", v); return BS_OK; }
    if (strcmp(key, "port") == 0) { bs_dut_set_port(d, os, v); return BS_OK; }
    if (strcmp(key, "host") == 0) { snprintf(d->host, sizeof(d->host), "%s", v); return BS_OK; }
    if (strcmp(key, "notes") == 0) { snprintf(d->notes, sizeof(d->notes), "%s", v); return BS_OK; }
    if (strcmp(key, "baud") == 0) {
        if (!num(v, 1200, 115200, &x)) { snprintf(msg, cap, "baud: 1200 to 115200"); return BS_E_ARG; }
        d->baud = (uint32_t)x; return BS_OK;
    }
    if (strcmp(key, "parity") == 0) {
        if (v[0] != 'N' && v[0] != 'E' && v[0] != 'O') { snprintf(msg, cap, "parity: N, E or O"); return BS_E_ARG; }
        d->parity = v[0];
        if (v[0] == 'N' && d->stop_bits == 1u) {
            snprintf(msg, cap, "note: Modbus asks for 2 stop bits when there is no parity (Serial Line V1.02, 2.5.1)");
        }
        return BS_OK;
    }
    if (strcmp(key, "stop") == 0) { if (!num(v, 1, 2, &x)) { snprintf(msg, cap, "stop: 1 or 2"); return BS_E_ARG; } d->stop_bits = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "databits") == 0) { if (!num(v, 7, 8, &x)) { snprintf(msg, cap, "databits: 7 or 8"); return BS_E_ARG; } d->data_bits = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "unit") == 0) { if (!num(v, 0, 255, &x)) { snprintf(msg, cap, "unit: 0 to 255 (0 = broadcast)"); return BS_E_ARG; } d->unit_id = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "tcpport") == 0) { if (!num(v, 1, 65535, &x)) { snprintf(msg, cap, "tcpport: 1 to 65535"); return BS_E_ARG; } d->tcp_port = (uint16_t)x; return BS_OK; }
    if (strcmp(key, "timeout") == 0) { if (!num(v, 10, 60000, &x)) { snprintf(msg, cap, "timeout: 10 to 60000 ms"); return BS_E_ARG; } d->timeout_ms = (uint32_t)x; return BS_OK; }
    if (strcmp(key, "silence") == 0) { if (!num(v, 1, 5000, &x)) { snprintf(msg, cap, "silence: 1 to 5000 ms"); return BS_E_ARG; } d->silence_ms = (uint32_t)x; return BS_OK; }
    if (strcmp(key, "delay") == 0) { if (!num(v, 0, 60000, &x)) { snprintf(msg, cap, "delay: 0 to 60000 ms"); return BS_E_ARG; } d->delay_ms = (uint32_t)x; return BS_OK; }
    if (strcmp(key, "retries") == 0) { if (!num(v, 0, 10, &x)) { snprintf(msg, cap, "retries: 0 to 10"); return BS_E_ARG; } d->retries = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "base") == 0) { if (!num(v, 0, 1, &x)) { snprintf(msg, cap, "base: 0 (PDU address) or 1 (manual counts from 1)"); return BS_E_ARG; } d->address_base = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "order") == 0) { if (bs_word_order_parse(v, &d->word_order) != BS_OK) { snprintf(msg, cap, "order: ABCD, CDAB, BADC or DCBA"); return BS_E_ARG; } return BS_OK; }
    if (strcmp(key, "readfn") == 0) { if (!num(v, 3, 4, &x)) { snprintf(msg, cap, "readfn: 3 (holding) or 4 (input)"); return BS_E_ARG; } d->read_function = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "maxregs") == 0) { if (!num(v, 1, 125, &x)) { snprintf(msg, cap, "maxregs: 1 to 125"); return BS_E_ARG; } d->max_regs = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "echo") == 0) { if (!num(v, 0, 1, &x)) { snprintf(msg, cap, "echo: 0 or 1 (1 = adapter receives its own frame)"); return BS_E_ARG; } d->strip_echo = (uint8_t)x; return BS_OK; }
    if (strcmp(key, "rs485kernel") == 0) { if (!num(v, 0, 1, &x)) { snprintf(msg, cap, "rs485kernel: 0 or 1 (Linux only)"); return BS_E_ARG; } d->rs485_kernel = (uint8_t)x; return BS_OK; }
    snprintf(msg, cap, "unknown setting '%s' (type 'show' to list them)", key);
    return BS_E_ARG;
}

void settings_show(const bs_dut_t *d, const char *os)
{
    int serial = strcmp(d->protocol, "modbus-tcp") != 0;
    printf("  name        %s\n", d->name);
    printf("  protocol    %s     medium %s\n", d->protocol, d->medium);
    if (serial) {
        printf("  port        %s   (this system: %s)\n", bs_dut_port(d, os)[0] ? bs_dut_port(d, os) : "-", os);
        printf("  baud        %lu    parity %c    databits %u    stop %u\n",
               (unsigned long)d->baud, d->parity, (unsigned)d->data_bits, (unsigned)d->stop_bits);
        printf("  echo        %u    rs485kernel %u    silence %lu ms\n",
               (unsigned)d->strip_echo, (unsigned)d->rs485_kernel, (unsigned long)d->silence_ms);
    } else {
        printf("  host        %s    tcpport %u\n", d->host[0] ? d->host : "-", (unsigned)d->tcp_port);
    }
    printf("  unit        %u    timeout %lu ms    retries %u    delay %lu ms\n",
           (unsigned)d->unit_id, (unsigned long)d->timeout_ms, (unsigned)d->retries, (unsigned long)d->delay_ms);
    printf("  base        %u    order %s    readfn %u    maxregs %u\n",
           (unsigned)d->address_base, bs_word_order_name(d->word_order), (unsigned)d->read_function,
           (unsigned)d->max_regs);
    if (d->notes[0]) { printf("  notes\n"); ui_print_wrapped("    ", d->notes); }
    if (d->saved_os[0]) printf("  saved on    %s %s (%s), %s, Bussola %s\n", d->saved_os, d->saved_os_version,
                               d->saved_arch, d->saved_time, d->saved_app);
}
