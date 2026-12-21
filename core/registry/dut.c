/* dut.c - device under test: defaults, JSON, files. */
#include "dut.h"
#include "json.h"
#include "../util/bs_err.h"
#include "../../platform/platform.h"
#include "../../include/bs_version.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy(char *dst, size_t cap, const char *src)
{
    if (cap == 0u) return;
    if (src == NULL) src = "";
    strncpy(dst, src, cap - 1u);
    dst[cap - 1u] = '\0';
}

void bs_dut_defaults(bs_dut_t *d, const char *protocol)
{
    memset(d, 0, sizeof(*d));
    copy(d->family, sizeof(d->family), "modbus");
    copy(d->protocol, sizeof(d->protocol), protocol != NULL ? protocol : "modbus-rtu");
    copy(d->medium, sizeof(d->medium), strcmp(d->protocol, "modbus-tcp") == 0 ? "ethernet" : "rs485-2w");
    d->baud = 9600u;
    d->parity = 'E';            /* Serial Line V1.02, 2.5.1: even parity is the default */
    d->data_bits = (strcmp(d->protocol, "modbus-ascii") == 0) ? 7u : 8u;
    d->stop_bits = 1u;
    d->tcp_port = 502u;         /* TCP/IP guide, 3.1: registered port 502 */
    d->unit_id = (strcmp(d->protocol, "modbus-tcp") == 0) ? 255u : 1u;
    d->timeout_ms = 300u;
    d->silence_ms = 20u;
    d->delay_ms = 0u;
    d->retries = 1u;
    d->address_base = 0u;
    d->word_order = BS_WO_ABCD;
    d->read_function = 3u;
    d->max_regs = 125u;
}

const char *bs_dut_port(const bs_dut_t *d, const char *os)
{
    if (strcmp(os, "macos") == 0) return d->port_macos;
    if (strcmp(os, "windows") == 0) return d->port_windows;
    return d->port_linux;
}

void bs_dut_set_port(bs_dut_t *d, const char *os, const char *port)
{
    if (strcmp(os, "macos") == 0) copy(d->port_macos, sizeof(d->port_macos), port);
    else if (strcmp(os, "windows") == 0) copy(d->port_windows, sizeof(d->port_windows), port);
    else copy(d->port_linux, sizeof(d->port_linux), port);
}

/* Appends formatted text; returns 0 or BS_E_ARG when out is full. */
static int app(char *out, size_t cap, size_t *k, const char *fmt, ...)
{
    va_list ap;
    int w;
    if (*k >= cap) return BS_E_ARG;
    va_start(ap, fmt);
    w = vsnprintf(out + *k, cap - *k, fmt, ap);
    va_end(ap);
    if (w < 0 || (size_t)w >= cap - *k) return BS_E_ARG;
    *k += (size_t)w;
    return BS_OK;
}

int bs_dut_to_json(const bs_dut_t *d, char *out, size_t cap)
{
    char e1[400], e2[400], e3[400], e4[400];
    size_t k = 0u;
    int i, rc = 0;
    char par[2] = { d->parity, '\0' };
    bs_json_escape(d->name, e1, sizeof(e1));
    rc |= app(out, cap, &k, "{\n  \"format\": \"%s\",\n  \"name\": %s,\n", BS_DUT_FORMAT, e1);
    rc |= app(out, cap, &k, "  \"family\": \"%s\",\n  \"protocol\": \"%s\",\n  \"medium\": \"%s\",\n",
              d->family, d->protocol, d->medium);
    bs_json_escape(d->port_macos, e1, sizeof(e1));
    bs_json_escape(d->port_linux, e2, sizeof(e2));
    bs_json_escape(d->port_windows, e3, sizeof(e3));
    bs_json_escape(d->host, e4, sizeof(e4));
    rc |= app(out, cap, &k, "  \"link\": {\n    \"port\": { \"macos\": %s, \"linux\": %s, \"windows\": %s },\n",
              e1, e2, e3);
    rc |= app(out, cap, &k, "    \"baud\": %lu, \"parity\": \"%s\", \"data_bits\": %u, \"stop_bits\": %u, \"rs485_kernel\": %u,\n",
              (unsigned long)d->baud, par, (unsigned)d->data_bits, (unsigned)d->stop_bits, (unsigned)d->rs485_kernel);
    rc |= app(out, cap, &k, "    \"host\": %s, \"tcp_port\": %u\n  },\n", e4, (unsigned)d->tcp_port);
    rc |= app(out, cap, &k, "  \"modbus\": {\n    \"unit_id\": %u, \"timeout_ms\": %lu, \"silence_ms\": %lu, \"delay_ms\": %lu, \"retries\": %u,\n",
              (unsigned)d->unit_id, (unsigned long)d->timeout_ms, (unsigned long)d->silence_ms,
              (unsigned long)d->delay_ms, (unsigned)d->retries);
    rc |= app(out, cap, &k, "    \"address_base\": %u, \"word_order\": \"%s\", \"read_function\": %u, \"max_regs\": %u, \"strip_echo\": %u\n  },\n",
              (unsigned)d->address_base, bs_word_order_name(d->word_order), (unsigned)d->read_function,
              (unsigned)d->max_regs, (unsigned)d->strip_echo);
    rc |= app(out, cap, &k, "  \"registers\": [");
    for (i = 0; i < d->n_regs; i++) {
        bs_json_escape(d->regs[i].name, e1, sizeof(e1));
        bs_json_escape(d->regs[i].unit, e2, sizeof(e2));
        rc |= app(out, cap, &k, "%s\n    { \"name\": %s, \"address\": %u, \"type\": \"%s\", \"scale\": %.10g, \"unit\": %s }",
                  i ? "," : "", e1, (unsigned)d->regs[i].address, bs_vtype_name(d->regs[i].type), d->regs[i].scale, e2);
    }
    rc |= app(out, cap, &k, "%s],\n", d->n_regs ? "\n  " : "");
    bs_json_escape(d->notes, e1, sizeof(e1));
    rc |= app(out, cap, &k, "  \"notes\": %s,\n", e1);
    bs_json_escape(d->saved_os_version, e1, sizeof(e1));
    bs_json_escape(d->saved_time, e2, sizeof(e2));
    rc |= app(out, cap, &k, "  \"saved_on\": { \"os\": \"%s\", \"os_version\": %s, \"arch\": \"%s\", \"app_version\": \"%s\", \"time\": %s }\n}\n",
              d->saved_os, e1, d->saved_arch, d->saved_app, e2);
    return rc != 0 ? BS_E_ARG : (int)k;
}

static long clampl(double v, long lo, long hi)
{
    if (v < (double)lo) return lo;
    if (v > (double)hi) return hi;
    return (long)v;
}

int bs_dut_from_json(bs_dut_t *d, const char *text, size_t len, char *err, size_t errlen)
{
    size_t pos = 0u;
    bs_json_t *root = bs_json_parse(text, len, &pos);
    const bs_json_t *link, *port, *mb, *regs, *r, *saved;
    const char *s;
    if (root == NULL) {
        snprintf(err, errlen, "not valid JSON near byte %lu", (unsigned long)pos);
        return BS_E_FORMAT;
    }
    s = bs_json_str(root, "format", "");
    if (strcmp(s, BS_DUT_FORMAT) != 0) {
        snprintf(err, errlen, "unknown format \"%.40s\" (expected %s)", s, BS_DUT_FORMAT);
        bs_json_free(root);
        return BS_E_FORMAT;
    }
    bs_dut_defaults(d, bs_json_str(root, "protocol", "modbus-rtu"));
    copy(d->name, sizeof(d->name), bs_json_str(root, "name", "unnamed"));
    copy(d->family, sizeof(d->family), bs_json_str(root, "family", "modbus"));
    copy(d->medium, sizeof(d->medium), bs_json_str(root, "medium", d->medium));
    copy(d->notes, sizeof(d->notes), bs_json_str(root, "notes", ""));
    link = bs_json_get(root, "link");
    if (link != NULL) {
        port = bs_json_get(link, "port");
        copy(d->port_macos, sizeof(d->port_macos), bs_json_str(port, "macos", ""));
        copy(d->port_linux, sizeof(d->port_linux), bs_json_str(port, "linux", ""));
        copy(d->port_windows, sizeof(d->port_windows), bs_json_str(port, "windows", ""));
        d->baud = (uint32_t)clampl(bs_json_num(link, "baud", 9600.0), 300, 1000000);
        s = bs_json_str(link, "parity", "E");
        d->parity = (s[0] == 'N' || s[0] == 'O') ? s[0] : 'E';
        d->data_bits = (uint8_t)clampl(bs_json_num(link, "data_bits", d->data_bits), 7, 8);
        d->stop_bits = (uint8_t)clampl(bs_json_num(link, "stop_bits", 1.0), 1, 2);
        d->rs485_kernel = (uint8_t)clampl(bs_json_num(link, "rs485_kernel", 0.0), 0, 1);
        copy(d->host, sizeof(d->host), bs_json_str(link, "host", ""));
        d->tcp_port = (uint16_t)clampl(bs_json_num(link, "tcp_port", 502.0), 1, 65535);
    }
    mb = bs_json_get(root, "modbus");
    if (mb != NULL) {
        d->unit_id = (uint8_t)clampl(bs_json_num(mb, "unit_id", d->unit_id), 0, 255);
        d->timeout_ms = (uint32_t)clampl(bs_json_num(mb, "timeout_ms", 300.0), 10, 60000);
        d->silence_ms = (uint32_t)clampl(bs_json_num(mb, "silence_ms", 20.0), 1, 5000);
        d->delay_ms = (uint32_t)clampl(bs_json_num(mb, "delay_ms", 0.0), 0, 60000);
        d->retries = (uint8_t)clampl(bs_json_num(mb, "retries", 1.0), 0, 10);
        d->address_base = (uint8_t)clampl(bs_json_num(mb, "address_base", 0.0), 0, 1);
        if (bs_word_order_parse(bs_json_str(mb, "word_order", "ABCD"), &d->word_order) != BS_OK) d->word_order = BS_WO_ABCD;
        d->read_function = (bs_json_num(mb, "read_function", 3.0) == 4.0) ? 4u : 3u;
        d->max_regs = (uint8_t)clampl(bs_json_num(mb, "max_regs", 125.0), 1, 125);
        d->strip_echo = (uint8_t)clampl(bs_json_num(mb, "strip_echo", 0.0), 0, 1);
    }
    regs = bs_json_get(root, "registers");
    if (regs != NULL && regs->type == BS_J_ARR) {
        for (r = regs->child; r != NULL && d->n_regs < BS_DUT_MAX_REGS; r = r->next) {
            bs_reg_desc_t *g = &d->regs[d->n_regs];
            copy(g->name, sizeof(g->name), bs_json_str(r, "name", ""));
            g->address = (uint16_t)clampl(bs_json_num(r, "address", 0.0), 0, 65535);
            if (bs_vtype_parse(bs_json_str(r, "type", "u16"), &g->type) != BS_OK) g->type = BS_T_U16;
            g->scale = bs_json_num(r, "scale", 1.0);
            copy(g->unit, sizeof(g->unit), bs_json_str(r, "unit", ""));
            d->n_regs++;
        }
    }
    saved = bs_json_get(root, "saved_on");
    copy(d->saved_os, sizeof(d->saved_os), bs_json_str(saved, "os", ""));
    copy(d->saved_os_version, sizeof(d->saved_os_version), bs_json_str(saved, "os_version", ""));
    copy(d->saved_arch, sizeof(d->saved_arch), bs_json_str(saved, "arch", ""));
    copy(d->saved_app, sizeof(d->saved_app), bs_json_str(saved, "app_version", ""));
    copy(d->saved_time, sizeof(d->saved_time), bs_json_str(saved, "time", ""));
    bs_json_free(root);
    return BS_OK;
}

void bs_dut_file_name(const char *name, char *out, size_t cap)
{
    size_t k = 0u;
    for (; *name != '\0' && k + 6u < cap; name++) {
        char c = *name;
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out[k++] = c;
        else if (c >= 'A' && c <= 'Z') out[k++] = (char)(c - 'A' + 'a');
        else if (k > 0u && out[k - 1u] != '-') out[k++] = '-';
    }
    while (k > 0u && out[k - 1u] == '-') k--;
    if (k == 0u) { strncpy(out, "device", cap); k = 6u; }
    out[k] = '\0';
    strncat(out, ".json", cap - k - 1u);
}

int bs_dut_save(const bs_dut_t *d, const char *dir, char *path_out, size_t cap)
{
    bs_dut_t copy_d = *d;
    char fname[96];
    char *buf;
    int n, rc;
    copy(copy_d.saved_os, sizeof(copy_d.saved_os), bs_plat_os_id());
    bs_plat_os_version(copy_d.saved_os_version, sizeof(copy_d.saved_os_version));
    copy(copy_d.saved_arch, sizeof(copy_d.saved_arch), bs_plat_arch());
    copy(copy_d.saved_app, sizeof(copy_d.saved_app), BUSSOLA_VERSION);
    bs_plat_utc_now(copy_d.saved_time, sizeof(copy_d.saved_time));
    buf = (char *)malloc(BS_JSON_MAX_BYTES);
    if (buf == NULL) return BS_E_NOMEM;
    n = bs_dut_to_json(&copy_d, buf, BS_JSON_MAX_BYTES);
    if (n < 0) { free(buf); return n; }
    bs_dut_file_name(d->name, fname, sizeof(fname));
    snprintf(path_out, cap, "%s%c%s", dir, bs_plat_path_sep(), fname);
    rc = bs_plat_write_file_atomic(path_out, buf, (size_t)n);
    free(buf);
    return rc;
}

int bs_dut_load(bs_dut_t *d, const char *path, char *err, size_t errlen)
{
    FILE *f = fopen(path, "rb");
    char *buf;
    size_t n;
    int rc;
    if (f == NULL) {
        snprintf(err, errlen, "cannot open %s", path);
        return BS_E_NOTFOUND;
    }
    buf = (char *)malloc(BS_JSON_MAX_BYTES + 1u);
    if (buf == NULL) { fclose(f); return BS_E_NOMEM; }
    n = fread(buf, 1u, BS_JSON_MAX_BYTES + 1u, f);
    fclose(f);
    if (n > BS_JSON_MAX_BYTES) {
        free(buf);
        snprintf(err, errlen, "file larger than %u bytes", BS_JSON_MAX_BYTES);
        return BS_E_FORMAT;
    }
    rc = bs_dut_from_json(d, buf, n, err, errlen);
    free(buf);
    return rc;
}
