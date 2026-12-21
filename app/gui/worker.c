/* worker.c - see worker.h. Runs every bus operation on its own thread and
 * publishes results, statistics and the frame trace for the window.
 * Problems on the real bus are handled here: timeouts and CRC errors are
 * counted and shown per register; a port that disappears (USB adapter
 * unplugged) disconnects cleanly and says so. */
#include "worker.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void log_locked(gw_t *w, const char *line)
{
    int idx = (w->log_head + w->log_n) % GW_LOG;
    if (w->log_n == GW_LOG) { w->log_head = (w->log_head + 1) % GW_LOG; idx = (w->log_head + GW_LOG - 1) % GW_LOG; }
    else w->log_n++;
    (void)snprintf(w->log[idx], GW_LOG_LEN, "%s", line);
    w->log_serial++;
}

void gw_log(gw_t *w, const char *fmt, ...)
{
    char line[GW_LOG_LEN];
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    bs_plat_mutex_lock(w->mx);
    log_locked(w, line);
    bs_plat_mutex_unlock(w->mx);
}

static void set_status(gw_t *w, int is_error, const char *fmt, ...)
{
    char s[256];
    va_list ap;
    va_start(ap, fmt);
    (void)vsnprintf(s, sizeof(s), fmt, ap);
    va_end(ap);
    bs_plat_mutex_lock(w->mx);
    (void)snprintf(w->status, sizeof(w->status), "%s", s);
    w->status_is_error = is_error;
    log_locked(w, s);
    bs_plat_mutex_unlock(w->mx);
}

static void trace_cb(void *user, char dir, const uint8_t *buf, size_t len, uint32_t t)
{
    gw_t *w = (gw_t *)user;
    char body[GW_LOG_LEN - 24];
    if (strcmp(w->dut.protocol, "modbus-ascii") == 0) {
        size_t i, k = 0u;
        for (i = 0u; i < len && k + 3u < sizeof(body); i++) {
            unsigned char ch = buf[i];
            if (ch == '\r') { body[k++] = '\\'; body[k++] = 'r'; }
            else if (ch == '\n') { body[k++] = '\\'; body[k++] = 'n'; }
            else if (ch >= 0x20u && ch < 0x7Fu) body[k++] = (char)ch;
            else body[k++] = '.';
        }
        body[k] = '\0';
    } else {
        bs_hex_format(buf, len, body, sizeof(body));
    }
    gw_log(w, "%7lu ms  %s  %s", (unsigned long)t, dir == 'T' ? "TX" : "RX", body);
}

static void publish_stats(gw_t *w)
{
    bs_plat_mutex_lock(w->mx);
    w->stats = w->s.stats;
    w->connected = w->open;
    bs_plat_mutex_unlock(w->mx);
}

static void do_disconnect(gw_t *w, const char *why)
{
    if (w->open) {
        bs_link_close(&w->link);
        w->open = 0;
    }
    bs_plat_mutex_lock(w->mx);
    w->connected = 0;
    w->polling = 0;
    bs_plat_mutex_unlock(w->mx);
    if (why != NULL) set_status(w, 0, "%s", why);
}

static int do_connect(gw_t *w)
{
    char err[256];
    int rc;
    const char *port = bs_dut_port(&w->dut, w->os);
    if (w->open) do_disconnect(w, NULL);
    if (strcmp(w->dut.protocol, "modbus-tcp") == 0) {
        if (w->dut.host[0] == '\0') { set_status(w, 1, "No host set: enter the device's IP address in Settings."); return BS_E_ARG; }
        set_status(w, 0, "Connecting to %s:%u ...", w->dut.host, (unsigned)w->dut.tcp_port);
        rc = bs_link_open_tcp(&w->link, w->dut.host, w->dut.tcp_port, 3000u, err, sizeof(err));
    } else {
        bs_serial_cfg_t cfg;
        if (port[0] == '\0') { set_status(w, 1, "No port set for %s: choose one in Settings.", w->os); return BS_E_ARG; }
        memset(&cfg, 0, sizeof(cfg));
        cfg.baud = w->dut.baud; cfg.parity = w->dut.parity; cfg.data_bits = w->dut.data_bits;
        cfg.stop_bits = w->dut.stop_bits; cfg.rs485_kernel = w->dut.rs485_kernel;
        rc = bs_link_open_serial(&w->link, port, &cfg, err, sizeof(err));
    }
    if (rc != BS_OK) { set_status(w, 1, "Cannot connect: %s", err); return rc; }
    bs_session_init(&w->s, &w->link);
    w->s.timeout_ms = w->dut.timeout_ms;
    w->s.silence_ms = w->dut.silence_ms;
    w->s.retries = w->dut.retries;
    w->s.strip_echo = w->dut.strip_echo;
    w->s.trace = trace_cb;
    w->s.trace_user = w;
    (void)bs_mb_init(&w->mb, &w->s, w->dut.protocol);
    w->open = 1;
    w->fails = 0;
    w->t0 = bs_plat_ms();
    set_status(w, 0, "Connected to %s.", strcmp(w->dut.protocol, "modbus-tcp") == 0 ? w->dut.host : port);
    publish_stats(w);
    return BS_OK;
}

/* A failed transfer: count it, and drop the link if the port itself failed. */
static void after_error(gw_t *w, int rc)
{
    if (rc == BS_E_IO || rc == BS_E_PORT) {
        do_disconnect(w, NULL);
        set_status(w, 1, "The port stopped answering (%s). Check the adapter or cable, then Connect again.", bs_strerror(rc));
    }
}

static void do_read_all(gw_t *w)
{
    bs_dut_t *d = &w->dut;
    int i = 0, any_ok = 0, first_err = BS_OK;
    double val[BS_DUT_MAX_REGS];
    int ok[BS_DUT_MAX_REGS];
    char verr[BS_DUT_MAX_REGS][40];
    if (!w->open) return;
    memset(ok, 0, sizeof(ok));
    while (i < d->n_regs) {
        uint16_t start = d->regs[i].address, end = (uint16_t)(start + bs_vtype_regs(d->regs[i].type));
        uint16_t buf[BS_MB_MAX_READ];
        int j = i + 1, k, rc;
        while (j < d->n_regs) {
            uint16_t a = d->regs[j].address, e = (uint16_t)(a + bs_vtype_regs(d->regs[j].type));
            if (a < start || a > end + 8u || (uint32_t)(e > end ? e : end) - start > d->max_regs) break;
            if (e > end) end = e;
            j++;
        }
        rc = bs_mb_read_regs(&w->mb, d->unit_id, d->read_function, start, (uint16_t)(end - start), buf);
        for (k = i; k < j; k++) {
            bs_reg_desc_t *g = &d->regs[k];
            if (rc == BS_OK && bs_decode_value(buf + (g->address - start), g->type, d->word_order, g->scale, &val[k]) == BS_OK) {
                ok[k] = 1;
                any_ok = 1;
            } else {
                (void)snprintf(verr[k], sizeof(verr[k]), "%s", bs_strerror(rc));
            }
        }
        if (rc != BS_OK && first_err == BS_OK) first_err = rc;
        if (rc == BS_E_IO || rc == BS_E_PORT) break;
        i = j;
        if (d->delay_ms > 0u && i < d->n_regs) bs_plat_sleep_ms(d->delay_ms);
    }
    bs_plat_mutex_lock(w->mx);
    w->n_regs = d->n_regs;
    for (i = 0; i < d->n_regs; i++) {
        w->valid[i] = ok[i];
        if (ok[i]) w->value[i] = val[i]; else (void)snprintf(w->verr[i], sizeof(w->verr[i]), "%s", verr[i]);
        w->hist[i][w->hist_pos] = ok[i] ? (float)val[i] : NAN;
    }
    w->hist_pos = (w->hist_pos + 1) % GW_HIST;
    if (w->hist_n < GW_HIST) w->hist_n++;
    w->reads++;
    w->stats = w->s.stats;
    bs_plat_mutex_unlock(w->mx);
    if (first_err != BS_OK) {
        w->fails++;
        if (!any_ok) after_error(w, first_err);
    } else {
        w->fails = 0;
    }
}

int gw_encode_value(double v, bs_vtype_t t, bs_word_order_t wo, double scale, uint16_t out[2])
{
    double raw = (scale != 0.0) ? v / scale : v;
    uint32_t u32;
    uint16_t hi, lo;
    switch (t) {
    case BS_T_U16:
        if (raw < 0.0 || raw > 65535.0) return 0;
        out[0] = (uint16_t)floor(raw + 0.5);
        return 1;
    case BS_T_S16:
        if (raw < -32768.0 || raw > 32767.0) return 0;
        out[0] = (uint16_t)(int16_t)floor(raw + 0.5);
        return 1;
    case BS_T_U32:
        if (raw < 0.0 || raw > 4294967295.0) return 0;
        u32 = (uint32_t)floor(raw + 0.5);
        break;
    case BS_T_S32:
        if (raw < -2147483648.0 || raw > 2147483647.0) return 0;
        u32 = (uint32_t)(int32_t)floor(raw + 0.5);
        break;
    case BS_T_F32: {
        float f = (float)raw;
        memcpy(&u32, &f, sizeof(u32));
        break;
    }
    default:
        return 0;
    }
    hi = (uint16_t)(u32 >> 16);
    lo = (uint16_t)(u32 & 0xFFFFu);
    switch (wo) {
    case BS_WO_ABCD: out[0] = hi; out[1] = lo; break;
    case BS_WO_CDAB: out[0] = lo; out[1] = hi; break;
    case BS_WO_BADC: out[0] = (uint16_t)((hi >> 8) | (hi << 8)); out[1] = (uint16_t)((lo >> 8) | (lo << 8)); break;
    default:         out[0] = (uint16_t)((lo >> 8) | (lo << 8)); out[1] = (uint16_t)((hi >> 8) | (hi << 8)); break;
    }
    return 2;
}

static void do_write(gw_t *w, const gw_cmd_t *c)
{
    bs_dut_t *d = &w->dut;
    bs_reg_desc_t *g;
    uint16_t regs[2];
    int n, rc;
    if (!w->open) { set_status(w, 1, "Not connected."); return; }
    if (c->reg < 0 || c->reg >= d->n_regs) return;
    g = &d->regs[c->reg];
    n = gw_encode_value(c->value, g->type, d->word_order, g->scale, regs);
    if (n == 0) { set_status(w, 1, "%g does not fit in %s (%s).", c->value, g->name, bs_vtype_name(g->type)); return; }
    rc = (n == 1) ? bs_mb_write_single(&w->mb, d->unit_id, g->address, regs[0])
                  : bs_mb_write_multiple(&w->mb, d->unit_id, g->address, 2u, regs);
    if (rc == BS_OK) set_status(w, 0, "Wrote %g to %s.", c->value, g->name);
    else { set_status(w, 1, "Write to %s failed: %s", g->name, bs_strerror(rc)); after_error(w, rc); }
    publish_stats(w);
}

static void do_raw(gw_t *w, const gw_cmd_t *c)
{
    uint8_t bytes[300];
    int n, rc;
    if (!w->open) { set_status(w, 1, "Not connected."); return; }
    n = bs_hex_parse(c->text, bytes, sizeof(bytes));
    if (n <= 0) { set_status(w, 1, "Raw frame: write bytes in hex, for example 02 03 00 00 00 01."); return; }
    rc = bs_mb_send_raw(&w->mb, bytes, (size_t)n, c->flag);
    if (rc == BS_OK) set_status(w, 0, "Raw frame sent; the reply is in the trace.");
    else { set_status(w, 1, "Raw frame: %s", bs_strerror(rc)); after_error(w, rc); }
    publish_stats(w);
}

static int ident_progress(void *user, const char *line)
{
    gw_t *w = (gw_t *)user;
    gw_log(w, "identify  %s", line);
    return w->stop_identify;
}

static void do_identify(gw_t *w, const gw_cmd_t *c)
{
    bs_ident_report_t rep;
    if (w->open) do_disconnect(w, "Disconnected for identification.");
    bs_plat_mutex_lock(w->mx);
    w->ident_running = 1; w->ident_done = 0; w->stop_identify = 0;
    bs_plat_mutex_unlock(w->mx);
    memset(&rep, 0, sizeof(rep));
    if (c->kind == GW_IDENTIFY_SERIAL) {
        set_status(w, 0, "Identifying on %s ...", c->text);
        (void)bs_disc_identify_serial(c->text, c->units, c->n_units, 150u, &rep, ident_progress, w);
    } else {
        set_status(w, 0, "Identifying %s ...", c->text);
        (void)bs_disc_identify_tcp(c->text, (uint16_t)c->flag, &rep, ident_progress, w);
    }
    bs_plat_mutex_lock(w->mx);
    w->ident = rep;
    w->ident_running = 0;
    w->ident_done = 1;
    bs_plat_mutex_unlock(w->mx);
    if (rep.n > 0) set_status(w, 0, "Found %d answer(s) after %d tries.", rep.n, rep.tried);
    else set_status(w, 1, "Nothing answered after %d tries: check wiring (A/B, ground, termination), power and address.", rep.tried);
}

static void worker_main(void *arg)
{
    gw_t *w = (gw_t *)arg;
    for (;;) {
        gw_cmd_t c;
        int have = 0, polling;
        uint32_t poll_ms;
        bs_plat_mutex_lock(w->mx);
        if (w->q_n > 0) {
            c = w->queue[w->q_head];
            w->q_head = (w->q_head + 1) % GW_QUEUE;
            w->q_n--;
            have = 1;
            if (c.kind == GW_CONNECT || c.kind == GW_SET_DUT) w->dut = w->pending_dut;
            w->busy = 1;
        }
        polling = w->polling;
        poll_ms = w->poll_ms;
        bs_plat_mutex_unlock(w->mx);
        if (have) {
            switch (c.kind) {
            case GW_CONNECT: (void)do_connect(w); break;
            case GW_DISCONNECT: do_disconnect(w, "Disconnected."); break;
            case GW_SET_DUT:
                if (w->open) {
                    w->s.timeout_ms = w->dut.timeout_ms; w->s.silence_ms = w->dut.silence_ms;
                    w->s.retries = w->dut.retries; w->s.strip_echo = w->dut.strip_echo;
                }
                bs_plat_mutex_lock(w->mx);
                w->n_regs = w->dut.n_regs;
                w->hist_n = 0; w->hist_pos = 0;
                memset(w->valid, 0, sizeof(w->valid));
                bs_plat_mutex_unlock(w->mx);
                break;
            case GW_READ_ALL: do_read_all(w); break;
            case GW_WRITE: do_write(w, &c); break;
            case GW_RAW: do_raw(w, &c); break;
            case GW_IDENTIFY_SERIAL: case GW_IDENTIFY_TCP: do_identify(w, &c); break;
            case GW_QUIT: do_disconnect(w, NULL); return;
            }
            bs_plat_mutex_lock(w->mx);
            w->busy = 0;
            bs_plat_mutex_unlock(w->mx);
            continue;
        }
        if (polling && w->open && (uint32_t)(bs_plat_ms() - w->last_poll) >= poll_ms) {
            w->last_poll = bs_plat_ms();
            do_read_all(w);
            continue;
        }
        bs_plat_sleep_ms(5u);
    }
}

int gw_start(gw_t *w)
{
    memset(w, 0, sizeof(*w));
    w->mx = bs_plat_mutex_new();
    if (w->mx == NULL) return BS_E_NOMEM;
    w->poll_ms = 1000u;
    w->os = bs_plat_os_id();
    (void)snprintf(w->status, sizeof(w->status), "Ready.");
    return bs_plat_thread_start(worker_main, w);
}

void gw_post(gw_t *w, const gw_cmd_t *c)
{
    bs_plat_mutex_lock(w->mx);
    if (w->q_n < GW_QUEUE) {
        w->queue[(w->q_head + w->q_n) % GW_QUEUE] = *c;
        w->q_n++;
    }
    bs_plat_mutex_unlock(w->mx);
}

void gw_connect(gw_t *w, const bs_dut_t *d)
{
    gw_cmd_t c;
    memset(&c, 0, sizeof(c));
    c.kind = GW_CONNECT;
    bs_plat_mutex_lock(w->mx);
    w->pending_dut = *d;
    bs_plat_mutex_unlock(w->mx);
    gw_post(w, &c);
}

void gw_set_dut(gw_t *w, const bs_dut_t *d)
{
    gw_cmd_t c;
    memset(&c, 0, sizeof(c));
    c.kind = GW_SET_DUT;
    bs_plat_mutex_lock(w->mx);
    w->pending_dut = *d;
    bs_plat_mutex_unlock(w->mx);
    gw_post(w, &c);
}

void gw_simple(gw_t *w, gw_cmd_kind_t kind)
{
    gw_cmd_t c;
    memset(&c, 0, sizeof(c));
    c.kind = kind;
    gw_post(w, &c);
}
