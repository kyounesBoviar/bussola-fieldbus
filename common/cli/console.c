/* console.c - the session screen: commands for one device under test.
 * Commands mirror the prototype's console: read, write, raw frames, scan,
 * repeat, register map, statistics, trace. */
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    ui_ctx_t *ctx;
    bs_dut_t *d;
    const char *path;
    bs_link_t link;
    bs_session_t s;
    bs_mb_t mb;
    int open;
    int trace;
    int dirty;
} con_t;

static void trace_cb(void *user, char dir, const uint8_t *buf, size_t len, uint32_t t)
{
    con_t *c = (con_t *)user;
    char hex[BS_FRAME_MAX * 3 + 4];
    if (!c->trace) return;
    if (strcmp(c->d->protocol, "modbus-ascii") == 0) {
        size_t i, k = 0u;
        for (i = 0u; i < len && k + 4u < sizeof(hex); i++) {
            unsigned char ch = buf[i];
            if (ch == '\r') { hex[k++] = '\\'; hex[k++] = 'r'; }
            else if (ch == '\n') { hex[k++] = '\\'; hex[k++] = 'n'; }
            else if (ch >= 0x20u && ch < 0x7Fu) hex[k++] = (char)ch;
            else hex[k++] = '.';
        }
        hex[k] = '\0';
    } else {
        bs_hex_format(buf, len, hex, sizeof(hex));
    }
    printf("  %5lu ms %s %s\n", (unsigned long)t, dir == 'T' ? "TX" : "RX", hex);
}

static int con_open(con_t *c)
{
    char err[256];
    int rc;
    const char *port = bs_dut_port(c->d, c->ctx->os);
    if (strcmp(c->d->protocol, "modbus-tcp") == 0) {
        if (c->d->host[0] == '\0') { printf("  No host set. Use: set host <address>\n"); return BS_E_ARG; }
        rc = bs_link_open_tcp(&c->link, c->d->host, c->d->tcp_port, 3000u, err, sizeof(err));
    } else {
        bs_serial_cfg_t cfg;
        if (port[0] == '\0') { printf("  No port set for %s. Use: set port <name>  (see: ports)\n", c->ctx->os); return BS_E_ARG; }
        memset(&cfg, 0, sizeof(cfg));
        cfg.baud = c->d->baud; cfg.parity = c->d->parity; cfg.data_bits = c->d->data_bits;
        cfg.stop_bits = c->d->stop_bits; cfg.rs485_kernel = c->d->rs485_kernel;
        rc = bs_link_open_serial(&c->link, port, &cfg, err, sizeof(err));
    }
    if (rc != BS_OK) {
        printf("  Cannot connect: %s\n", err);
        return rc;
    }
    bs_session_init(&c->s, &c->link);
    c->s.timeout_ms = c->d->timeout_ms;
    c->s.silence_ms = c->d->silence_ms;
    c->s.retries = c->d->retries;
    c->s.strip_echo = c->d->strip_echo;
    c->s.trace = trace_cb;
    c->s.trace_user = c;
    (void)bs_mb_init(&c->mb, &c->s, c->d->protocol);
    c->open = 1;
    printf("  Connected.\n");
    return BS_OK;
}

static void con_close(con_t *c)
{
    if (c->open) {
        bs_link_close(&c->link);
        c->open = 0;
        printf("  Disconnected.\n");
    }
}

static void header(con_t *c)
{
    char right[96], left[200];
    const bs_medium_desc_t *m = bs_cat_medium(c->d->medium);
    printf("\n");
    ui_rule('=');
    snprintf(left, sizeof(left), "%s", c->d->name);
    snprintf(right, sizeof(right), "%s", c->open ? "CONNECTED" : "disconnected");
    ui_title(left, right);
    if (strcmp(c->d->protocol, "modbus-tcp") == 0) {
        snprintf(left, sizeof(left), "%s over %s   %s:%u   unit %u", c->d->protocol, m ? m->name : c->d->medium,
                 c->d->host, (unsigned)c->d->tcp_port, (unsigned)c->d->unit_id);
    } else {
        snprintf(left, sizeof(left), "%s over %s   %s %lu %u%c%u   unit %u", c->d->protocol,
                 m ? m->name : c->d->medium, bs_dut_port(c->d, c->ctx->os), (unsigned long)c->d->baud,
                 (unsigned)c->d->data_bits, c->d->parity, (unsigned)c->d->stop_bits, (unsigned)c->d->unit_id);
    }
    ui_title(left, "");
    ui_rule('=');
    printf("  Type help for commands. connect / disconnect / back.\n");
}

static void help(void)
{
    printf("  read <addr> [qty] [h|i]     read registers (h = FC03 holding, i = FC04 input)\n"
           "  write <addr> <value>        write one register (FC06)\n"
           "  writem <addr> <v1> <v2>...  write several registers (FC16)\n"
           "  regs                        read the named registers of the map, decoded\n"
           "  addreg <name> <addr> <type> [scale] [unit]   types: u16 s16 u32 s32 f32\n"
           "  delreg <name>               remove a register from the map\n"
           "  raw <hex>                   send unit + PDU, the check is added (CRC/LRC/MBAP)\n"
           "  rawx <hex>                  send bytes exactly as typed\n"
           "  scan [from] [to]            which unit addresses answer (default 1 247)\n"
           "  repeat <ms> <command>       repeat a command; Enter stops\n"
           "  stats                       requests, replies, timeouts, errors, round trip\n"
           "  trace on|off                show every frame sent and received\n"
           "  show                        settings;  set <key> <value> to change one\n"
           "  topology                    drawing and limits of the medium\n"
           "  save                        save this device under test\n"
           "  connect, disconnect, back\n"
           "  Numbers: decimal or 0x hex. Addresses follow the device's 'base' setting.\n");
}

static long parse_num(const char *s, int *ok)
{
    char *end;
    long v;
    if (s == NULL) { *ok = 0; return 0; }
    v = strtol(s, &end, 0);
    *ok = (*s != '\0' && *end == '\0');
    return v;
}

static int addr_in(con_t *c, const char *s, uint16_t *out)
{
    int ok;
    long v = parse_num(s, &ok);
    if (!ok) return 0;
    if (c->d->address_base == 1u) v -= 1;
    if (v < 0 || v > 65535) return 0;
    *out = (uint16_t)v;
    return 1;
}

static void report(int rc, con_t *c)
{
    if (rc == BS_OK) return;
    printf("  ERROR: %s\n", bs_strerror(rc));
    if (rc == BS_E_TIMEOUT && c->s.stats.replies == 0u) {
        printf("  No reply so far: check the port, A/B wiring, common ground, baud/parity and unit address.\n");
    }
    if (rc == BS_E_CRC) printf("  Bad check: noise, wrong parity, or two devices with the same address.\n");
}

static int need_open(con_t *c)
{
    if (!c->open) {
        printf("  Not connected. Type: connect\n");
        return 0;
    }
    return 1;
}

static void cmd_read(con_t *c, char **a, int n)
{
    uint16_t addr, regs[BS_MB_MAX_READ];
    long qty = 1;
    int ok = 1, i, rc;
    uint8_t fc = c->d->read_function;
    if (n < 2 || !addr_in(c, a[1], &addr)) { printf("  usage: read <addr> [qty] [h|i]\n"); return; }
    if (n >= 3) qty = parse_num(a[2], &ok);
    if (!ok || qty < 1 || qty > (long)c->d->max_regs) { printf("  qty: 1 to %u\n", (unsigned)c->d->max_regs); return; }
    if (n >= 4) fc = (a[3][0] == 'i') ? 4u : 3u;
    rc = bs_mb_read_regs(&c->mb, c->d->unit_id, fc, addr, (uint16_t)qty, regs);
    if (rc == BS_OK) {
        for (i = 0; i < qty; i++) {
            printf("  %5u : %6u  0x%04X  %6d\n", (unsigned)(addr + i + c->d->address_base),
                   (unsigned)regs[i], (unsigned)regs[i], (int)(int16_t)regs[i]);
        }
        printf("  (%lu ms)\n", (unsigned long)c->s.stats.rtt_last_ms);
    }
    report(rc, c);
}

static void cmd_write(con_t *c, char **a, int n, int multi)
{
    uint16_t addr, v[BS_MB_MAX_WRITE];
    int i, ok, rc, k = 0;
    if (n < 3 || !addr_in(c, a[1], &addr)) { printf("  usage: %s <addr> <value>%s\n", multi ? "writem" : "write", multi ? " ..." : ""); return; }
    for (i = 2; i < n && k < (int)BS_MB_MAX_WRITE; i++) {
        long x = parse_num(a[i], &ok);
        if (!ok || x < -32768 || x > 65535) { printf("  value '%s': 0..65535 or -32768..-1\n", a[i]); return; }
        v[k++] = (uint16_t)x;
    }
    rc = multi ? bs_mb_write_multiple(&c->mb, c->d->unit_id, addr, (uint16_t)k, v)
               : bs_mb_write_single(&c->mb, c->d->unit_id, addr, v[0]);
    if (rc == BS_OK) printf("  written (%lu ms)\n", (unsigned long)c->s.stats.rtt_last_ms);
    report(rc, c);
}

static void cmd_raw(con_t *c, char **a, int n, int add_check)
{
    uint8_t b[BS_MB_PDU_MAX + 1u];
    char joined[600] = "", hex[BS_FRAME_MAX * 3 + 4];
    int i, len, rc;
    for (i = 1; i < n; i++) { strncat(joined, a[i], sizeof(joined) - strlen(joined) - 2u); strcat(joined, " "); }
    len = bs_hex_parse(joined, b, sizeof(b));
    if (len <= 0) { printf("  usage: %s <hex bytes>, e.g. %s 01 03 00 00 00 01\n", a[0], a[0]); return; }
    rc = bs_mb_send_raw(&c->mb, b, (size_t)len, add_check);
    if (!c->trace && c->s.rx_len > 0u) {
        bs_hex_format(c->s.rx, c->s.rx_len, hex, sizeof(hex));
        printf("  RX %s\n", hex);
    }
    if (rc == BS_OK && c->s.rx_len == 0u) printf("  no reply\n");
    report(rc, c);
}

static void cmd_scan(con_t *c, char **a, int n)
{
    int ok1 = 1, ok2 = 1, found = 0;
    long from = (n >= 2) ? parse_num(a[1], &ok1) : 1, to = (n >= 3) ? parse_num(a[2], &ok2) : 247, u;
    uint32_t keep = c->s.timeout_ms;
    uint8_t keep_r = c->s.retries;
    if (!ok1 || !ok2 || from < 1 || to > 247 || from > to) { printf("  usage: scan [from] [to], 1..247\n"); return; }
    printf("  Scanning %ld..%ld with FC03 register 0 (Enter stops)\n", from, to);
    c->s.timeout_ms = (c->s.timeout_ms > 150u) ? 150u : c->s.timeout_ms;
    c->s.retries = 0u;
    for (u = from; u <= to; u++) {
        uint16_t v;
        int rc = bs_mb_read_regs(&c->mb, (uint8_t)u, 3u, 0u, 1u, &v);
        if (rc == BS_OK || rc <= BS_E_EXCEPTION_BASE) {
            printf("  unit %3ld answers%s%s\n", u, rc == BS_OK ? "" : ": ", rc == BS_OK ? "" : bs_strerror(rc));
            found++;
        }
        if (bs_plat_key_pressed()) break;
    }
    c->s.timeout_ms = keep;
    c->s.retries = keep_r;
    printf("  %d unit(s) answered.\n", found);
}

/* Reads the register map with as few requests as possible: neighbouring
 * registers are merged into one request when the gap is small. */
static void cmd_regs(con_t *c)
{
    int i = 0;
    if (c->d->n_regs == 0) { printf("  The map is empty. Add one: addreg <name> <addr> <type> [scale] [unit]\n"); return; }
    while (i < c->d->n_regs) {
        uint16_t start = c->d->regs[i].address, end = (uint16_t)(start + bs_vtype_regs(c->d->regs[i].type));
        uint16_t buf[BS_MB_MAX_READ];
        int j = i + 1, k, rc;
        while (j < c->d->n_regs) {
            uint16_t a = c->d->regs[j].address, e = (uint16_t)(a + bs_vtype_regs(c->d->regs[j].type));
            if (a < start || a > end + 8u || (uint32_t)(e > end ? e : end) - start > c->d->max_regs) break;
            if (e > end) end = e;
            j++;
        }
        rc = bs_mb_read_regs(&c->mb, c->d->unit_id, c->d->read_function, start, (uint16_t)(end - start), buf);
        for (k = i; k < j; k++) {
            bs_reg_desc_t *g = &c->d->regs[k];
            double v;
            if (rc == BS_OK && bs_decode_value(buf + (g->address - start), g->type, c->d->word_order, g->scale, &v) == BS_OK) {
                printf("  %-24s %5u  %14.4g %s\n", g->name, (unsigned)(g->address + c->d->address_base), v, g->unit);
            } else {
                printf("  %-24s %5u  %s\n", g->name, (unsigned)(g->address + c->d->address_base), bs_strerror(rc));
            }
        }
        i = j;
    }
}

static int cmp_reg(const void *x, const void *y)
{
    return (int)((const bs_reg_desc_t *)x)->address - (int)((const bs_reg_desc_t *)y)->address;
}

static void cmd_addreg(con_t *c, char **a, int n)
{
    bs_reg_desc_t g;
    int ok = 1;
    memset(&g, 0, sizeof(g));
    if (n < 4 || !addr_in(c, a[2], &g.address) || bs_vtype_parse(a[3], &g.type) != BS_OK) {
        printf("  usage: addreg <name> <addr> <u16|s16|u32|s32|f32> [scale] [unit]\n");
        return;
    }
    if (c->d->n_regs >= BS_DUT_MAX_REGS) { printf("  map full (%d registers)\n", BS_DUT_MAX_REGS); return; }
    snprintf(g.name, sizeof(g.name), "%s", a[1]);
    g.scale = (n >= 5) ? strtod(a[4], NULL) : 1.0;
    if (g.scale == 0.0) g.scale = 1.0;
    if (n >= 6) snprintf(g.unit, sizeof(g.unit), "%s", a[5]);
    (void)ok;
    c->d->regs[c->d->n_regs++] = g;
    qsort(c->d->regs, (size_t)c->d->n_regs, sizeof(g), cmp_reg);
    c->dirty = 1;
    printf("  added; type save to keep it\n");
}

static void cmd_delreg(con_t *c, char **a, int n)
{
    int i;
    if (n < 2) { printf("  usage: delreg <name>\n"); return; }
    for (i = 0; i < c->d->n_regs; i++) {
        if (strcmp(c->d->regs[i].name, a[1]) == 0) {
            memmove(&c->d->regs[i], &c->d->regs[i + 1], (size_t)(c->d->n_regs - i - 1) * sizeof(c->d->regs[0]));
            c->d->n_regs--;
            c->dirty = 1;
            printf("  removed\n");
            return;
        }
    }
    printf("  no register named %s\n", a[1]);
}

static void cmd_stats(con_t *c)
{
    bs_stats_t *s = &c->s.stats;
    printf("  requests %lu  replies %lu  timeouts %lu  retries %lu\n", (unsigned long)s->requests,
           (unsigned long)s->replies, (unsigned long)s->timeouts, (unsigned long)s->retries);
    printf("  CRC/LRC errors %lu  frame errors %lu  exceptions %lu\n", (unsigned long)s->crc_errors,
           (unsigned long)s->frame_errors, (unsigned long)s->exceptions);
    printf("  round trip: last %lu ms, max %lu ms\n", (unsigned long)s->rtt_last_ms, (unsigned long)s->rtt_max_ms);
}

static int split(char *line, char **argv, int max)
{
    int n = 0;
    char *t = strtok(line, " \t");
    while (t != NULL && n < max) { argv[n++] = t; t = strtok(NULL, " \t"); }
    return n;
}

static int dispatch(con_t *c, char *line);

static void cmd_repeat(con_t *c, char **a, int n)
{
    int ok, i;
    long ms = (n >= 3) ? parse_num(a[1], &ok) : 0;
    char cmd[256] = "";
    if (n < 3 || !ok || ms < 10 || ms > 600000) { printf("  usage: repeat <ms> <command>, ms 10..600000\n"); return; }
    for (i = 2; i < n; i++) { strncat(cmd, a[i], sizeof(cmd) - strlen(cmd) - 2u); strcat(cmd, " "); }
    printf("  Repeating every %ld ms. Press Enter to stop.\n", ms);
    for (;;) {
        char copy[256];
        uint32_t t0 = bs_plat_ms();
        snprintf(copy, sizeof(copy), "%s", cmd);
        if (strncmp(copy, "repeat", 6) == 0) break;
        (void)dispatch(c, copy);
        while ((bs_plat_ms() - t0) < (uint32_t)ms) {
            if (bs_plat_key_pressed()) { printf("  stopped\n"); return; }
            bs_plat_sleep_ms(10u);
        }
        if (bs_plat_key_pressed()) { printf("  stopped\n"); return; }
    }
}

static void cmd_save(con_t *c)
{
    char path[700];
    int rc = bs_dut_save(c->d, c->ctx->devices_dir, path, sizeof(path));
    if (rc == BS_OK) {
        printf("  saved: %s\n", path);
        c->dirty = 0;
    } else {
        printf("  ERROR saving: %s\n", bs_strerror(rc));
    }
}

/* Returns 0 to leave the session. */
static int dispatch(con_t *c, char *line)
{
    char *a[140];
    int n = split(line, a, 140);
    char msg[200];
    if (n == 0) return 1;
    if (strcmp(a[0], "back") == 0 || strcmp(a[0], "quit") == 0 || strcmp(a[0], "q") == 0) return 0;
    if (strcmp(a[0], "help") == 0 || strcmp(a[0], "?") == 0) { help(); return 1; }
    if (strcmp(a[0], "connect") == 0) { if (!c->open) (void)con_open(c); else printf("  already connected\n"); return 1; }
    if (strcmp(a[0], "disconnect") == 0) { con_close(c); return 1; }
    if (strcmp(a[0], "show") == 0) { settings_show(c->d, c->ctx->os); return 1; }
    if (strcmp(a[0], "topology") == 0) { const bs_medium_desc_t *m = bs_cat_medium(c->d->medium); if (m) ui_print_medium(m); return 1; }
    if (strcmp(a[0], "ports") == 0) { (void)screen_ports(strcmp(c->d->protocol, "modbus-tcp") == 0); return 1; }
    if (strcmp(a[0], "save") == 0) { cmd_save(c); return 1; }
    if (strcmp(a[0], "trace") == 0) { c->trace = (n >= 2 && strcmp(a[1], "on") == 0); printf("  trace %s\n", c->trace ? "on" : "off"); return 1; }
    if (strcmp(a[0], "addreg") == 0) { cmd_addreg(c, a, n); return 1; }
    if (strcmp(a[0], "delreg") == 0) { cmd_delreg(c, a, n); return 1; }
    if (strcmp(a[0], "set") == 0) {
        char val[300] = "";
        int i;
        if (n < 3) { printf("  usage: set <key> <value>\n"); return 1; }
        for (i = 2; i < n; i++) { if (i > 2) strcat(val, " "); strncat(val, a[i], sizeof(val) - strlen(val) - 2u); }
        if (settings_set(c->d, c->ctx->os, a[1], val, msg, sizeof(msg)) == BS_OK) {
            c->dirty = 1;
            if (msg[0]) printf("  %s\n", msg);
            if (c->open) printf("  changed; disconnect and connect to apply link settings\n");
            else printf("  changed\n");
            c->s.timeout_ms = c->d->timeout_ms; c->s.silence_ms = c->d->silence_ms;
            c->s.retries = c->d->retries; c->s.strip_echo = c->d->strip_echo;
        } else {
            printf("  %s\n", msg);
        }
        return 1;
    }
    if (strcmp(a[0], "stats") == 0) { cmd_stats(c); return 1; }
    if (strcmp(a[0], "repeat") == 0) { if (need_open(c)) cmd_repeat(c, a, n); return 1; }
    if (!need_open(c)) {
        if (strcmp(a[0], "read") != 0 && strcmp(a[0], "write") != 0 && strcmp(a[0], "writem") != 0 &&
            strcmp(a[0], "raw") != 0 && strcmp(a[0], "rawx") != 0 && strcmp(a[0], "scan") != 0 &&
            strcmp(a[0], "regs") != 0) {
            printf("  unknown command '%s'; type help\n", a[0]);
        }
        return 1;
    }
    if (strcmp(a[0], "read") == 0) cmd_read(c, a, n);
    else if (strcmp(a[0], "write") == 0) cmd_write(c, a, n, 0);
    else if (strcmp(a[0], "writem") == 0) cmd_write(c, a, n, 1);
    else if (strcmp(a[0], "raw") == 0) cmd_raw(c, a, n, 1);
    else if (strcmp(a[0], "rawx") == 0) cmd_raw(c, a, n, 0);
    else if (strcmp(a[0], "scan") == 0) cmd_scan(c, a, n);
    else if (strcmp(a[0], "regs") == 0) cmd_regs(c);
    else printf("  unknown command '%s'; type help\n", a[0]);
    if (c->d->delay_ms > 0u) bs_plat_sleep_ms(c->d->delay_ms);
    return 1;
}

int console_run(ui_ctx_t *ctx, bs_dut_t *dut, const char *path)
{
    con_t c;
    char line[600];
    memset(&c, 0, sizeof(c));
    c.ctx = ctx;
    c.d = dut;
    c.path = path;
    c.trace = 1;
    header(&c);
    (void)con_open(&c);
    for (;;) {
        printf("%s> ", c.open ? "" : "(disconnected) ");
        fflush(stdout);
        if (!ui_read_line(NULL, line, sizeof(line))) break;
        if (!dispatch(&c, line)) break;
    }
    con_close(&c);
    if (c.dirty) {
        char ans[16];
        ui_ask("Changes not saved. Save now? y/n", "y", ans, sizeof(ans));
        if (ans[0] == 'y' || ans[0] == 'Y') cmd_save(&c);
    }
    return 0;
}
