/* app.c - the Bussola window.
 *
 * Layout, as in the interface prototype:
 *   left bar   saved devices under test, grouped by family; new device;
 *              ports; version and updates
 *   main area  the selected device: registers with live values, polling and
 *              a trend chart, settings, the frame trace with raw frames and
 *              statistics; or the new-device form, the port list, the update
 *              page
 * Bus traffic runs on the worker thread (worker.c) and updates on their own
 * thread, so the window never waits. Everything below is drawn again every
 * frame (immediate-mode interface, Nuklear). */
#include "../../third_party/sokol/sokol_app.h"
#include "../../third_party/sokol/sokol_gfx.h"
#include "../../third_party/sokol/sokol_glue.h"
#include "../../third_party/sokol/sokol_log.h"
#include "nk_cfg.h"
#include "../../third_party/sokol/util/sokol_nuklear.h"

#include "worker.h"
#include "../update/update.h"
#include "../../common/core/registry/json.h"
#include "fonts.h"
#include "icon_pixels.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DEVICES 128
#define SIDE_W 260.0f

typedef enum { V_HOME, V_DEVICE, V_NEW, V_PORTS, V_UPDATE } view_t;
typedef enum { U_IDLE, U_CHECKING, U_UPTODATE, U_AVAILABLE, U_ERROR, U_DOWNLOADING, U_INSTALLED, U_FAILED } upd_state_t;

/* ---- update state, shared with the update thread ---- */
typedef struct {
    bs_mutex_t *mx;
    upd_state_t state;
    char msg[420];
    bs_upd_info_t info;
    char lines[8][200];
    int n_lines;
    int quit_now;
} upd_t;

static struct {
    /* fonts and look */
    struct nk_font_atlas atlas;
    struct nk_font *f_reg, *f_bold, *f_title, *f_small;
    snk_image_t logo;
    int styled;
    float dpi;
    /* folders and preferences */
    const char *os;
    char devices_dir[512];
    char prefs_path[600];
    int check_at_start;
    /* devices */
    char paths[MAX_DEVICES][600];
    bs_dut_t *duts;
    int n_dev;
    int sel;                /* index in duts, -1 none */
    bs_dut_t cur;           /* the selected device, as edited */
    int dirty;
    view_t view;
    int confirm_delete;
    char note[640];         /* one-line message on the device page */
    /* worker */
    gw_t w;
    /* registers page */
    int sel_reg;
    char write_val[32];
    char add_name[48], add_addr[16], add_scale[16], add_unit[16];
    int add_type;
    int poll_on;
    int poll_ms;
    char raw_hex[300];
    uint32_t log_seen;
    /* settings fields */
    char f_host[128], f_tcp_port[12], f_timeout[12], f_silence[12], f_retries[12], f_unit[12], f_delay[12];
    int f_baud, f_parity, f_stop, f_data, f_base, f_order, f_readfn, f_echo;
    /* ports */
    bs_port_list_t ports;
    const char *port_items[BS_MAX_PORTS + 2];
    char saved_port[160];
    int n_port_items;
    int f_port;
    /* new device */
    char n_name[64], n_host[128], n_tcp_port[12], n_unit[12], n_units[32];
    int n_proto, n_medium, n_port, n_baud, n_parity;
    /* updates */
    upd_t upd;
    int upd_checked_at_start;
} G;

static const char *const BAUDS[] = { "1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200" };
static const char *const PARITIES[] = { "Even (Modbus default)", "None", "Odd" };
static const char PARITY_CH[] = { 'E', 'N', 'O' };
static const char *const STOPS[] = { "1", "2" };
static const char *const DATAB[] = { "8", "7" };
static const char *const BASES[] = { "0-based (PDU address)", "1-based (manual count)" };
static const char *const ORDERS[] = { "ABCD", "CDAB", "BADC", "DCBA" };
static const char *const READFN[] = { "03 holding", "04 input" };
static const char *const TYPES[] = { "u16", "s16", "u32", "s32", "f32" };
static const char *const PROTOS[] = { "modbus-rtu", "modbus-ascii", "modbus-tcp" };
static const char *const PROTO_NAMES[] = { "Modbus RTU", "Modbus ASCII", "Modbus TCP" };

/* ---------------------------------------------------------------- colours */
#define C_TEXT    nk_rgb(31, 41, 51)
#define C_MUTED   nk_rgb(75, 85, 99)
#define C_FAINT   nk_rgb(120, 128, 138)
#define C_TEAL    nk_rgb(15, 118, 110)
#define C_GREEN   nk_rgb(31, 154, 85)
#define C_RED     nk_rgb(155, 28, 28)
#define C_AMBER   nk_rgb(154, 52, 18)

static void apply_style(struct nk_context *ctx)
{
    struct nk_color t[NK_COLOR_COUNT];
    int i;
    for (i = 0; i < NK_COLOR_COUNT; i++) t[i] = nk_rgb(255, 255, 255);
    t[NK_COLOR_TEXT] = C_TEXT;
    t[NK_COLOR_WINDOW] = nk_rgb(243, 245, 247);
    t[NK_COLOR_HEADER] = nk_rgb(229, 233, 237);
    t[NK_COLOR_BORDER] = nk_rgb(214, 219, 225);
    t[NK_COLOR_BUTTON] = nk_rgb(255, 255, 255);
    t[NK_COLOR_BUTTON_HOVER] = nk_rgb(232, 246, 241);
    t[NK_COLOR_BUTTON_ACTIVE] = nk_rgb(204, 236, 225);
    t[NK_COLOR_TOGGLE] = nk_rgb(255, 255, 255);
    t[NK_COLOR_TOGGLE_HOVER] = nk_rgb(232, 246, 241);
    t[NK_COLOR_TOGGLE_CURSOR] = C_TEAL;
    t[NK_COLOR_SELECT] = nk_rgb(255, 255, 255);
    t[NK_COLOR_SELECT_ACTIVE] = nk_rgb(214, 240, 231);
    t[NK_COLOR_SLIDER] = nk_rgb(229, 233, 237);
    t[NK_COLOR_SLIDER_CURSOR] = C_TEAL;
    t[NK_COLOR_SLIDER_CURSOR_HOVER] = C_TEAL;
    t[NK_COLOR_SLIDER_CURSOR_ACTIVE] = C_TEAL;
    t[NK_COLOR_PROPERTY] = nk_rgb(255, 255, 255);
    t[NK_COLOR_EDIT] = nk_rgb(255, 255, 255);
    t[NK_COLOR_EDIT_CURSOR] = C_TEXT;
    t[NK_COLOR_COMBO] = nk_rgb(255, 255, 255);
    t[NK_COLOR_CHART] = nk_rgb(255, 255, 255);
    t[NK_COLOR_CHART_COLOR] = C_TEAL;
    t[NK_COLOR_CHART_COLOR_HIGHLIGHT] = nk_rgb(194, 65, 12);
    t[NK_COLOR_SCROLLBAR] = nk_rgb(237, 240, 243);
    t[NK_COLOR_SCROLLBAR_CURSOR] = nk_rgb(190, 197, 205);
    t[NK_COLOR_SCROLLBAR_CURSOR_HOVER] = nk_rgb(160, 168, 178);
    t[NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = nk_rgb(140, 148, 158);
    t[NK_COLOR_TAB_HEADER] = nk_rgb(229, 233, 237);
    t[NK_COLOR_KNOB] = nk_rgb(229, 233, 237);
    t[NK_COLOR_KNOB_CURSOR] = C_TEAL;
    t[NK_COLOR_KNOB_CURSOR_HOVER] = C_TEAL;
    t[NK_COLOR_KNOB_CURSOR_ACTIVE] = C_TEAL;
    nk_style_from_table(ctx, t);
    ctx->style.window.padding = nk_vec2(10, 8);
    ctx->style.window.group_padding = nk_vec2(10, 8);
    ctx->style.window.spacing = nk_vec2(8, 6);
    ctx->style.window.group_border = 1.0f;
    ctx->style.window.rounding = 0.0f;
    ctx->style.button.rounding = 6.0f;
    ctx->style.button.border = 1.0f;
    ctx->style.button.border_color = nk_rgb(201, 207, 214);
    ctx->style.button.text_normal = C_TEXT;
    ctx->style.button.text_hover = C_TEXT;
    ctx->style.button.text_active = C_TEXT;
    ctx->style.edit.rounding = 5.0f;
    ctx->style.edit.border = 1.0f;
    ctx->style.edit.border_color = nk_rgb(201, 207, 214);
    ctx->style.combo.rounding = 5.0f;
    ctx->style.combo.border = 1.0f;
    ctx->style.combo.border_color = nk_rgb(201, 207, 214);
    ctx->style.property.rounding = 5.0f;
    ctx->style.property.border = 1.0f;
    ctx->style.property.border_color = nk_rgb(201, 207, 214);
    ctx->style.selectable.rounding = 6.0f;
    ctx->style.selectable.text_normal_active = C_TEXT;
    ctx->style.selectable.text_hover_active = C_TEXT;
    ctx->style.selectable.text_pressed_active = C_TEXT;
    ctx->style.checkbox.border = 1.0f;
    ctx->style.checkbox.border_color = nk_rgb(160, 168, 178);
    ctx->style.chart.rounding = 4.0f;
    ctx->style.chart.border_color = nk_rgb(214, 219, 225);
}

/* A teal "primary" button, for the one main action of a page. */
static int primary_button(struct nk_context *ctx, const char *label)
{
    int r;
    struct nk_style_button b = ctx->style.button;
    b.normal = nk_style_item_color(C_TEAL);
    b.hover = nk_style_item_color(nk_rgb(17, 94, 89));
    b.active = nk_style_item_color(nk_rgb(13, 80, 76));
    b.border_color = C_TEAL;
    b.text_normal = b.text_hover = b.text_active = nk_rgb(255, 255, 255);
    r = nk_button_label_styled(ctx, &b, label);
    return r;
}

static void heading(struct nk_context *ctx, const char *text)
{
    nk_style_push_font(ctx, &G.f_bold->handle);
    nk_layout_row_dynamic(ctx, 24, 1);
    nk_label(ctx, text, NK_TEXT_LEFT);
    nk_style_pop_font(ctx);
}

static void small_label(struct nk_context *ctx, const char *text, struct nk_color c)
{
    nk_style_push_font(ctx, &G.f_small->handle);
    nk_label_colored(ctx, text, NK_TEXT_LEFT, c);
    nk_style_pop_font(ctx);
}

/* --------------------------------------------------------------- fonts */
static struct nk_font *add_font(const unsigned char *ttf, size_t n, float px)
{
    static const nk_rune ranges[] = { 0x0020, 0x00FF, 0x2013, 0x2014, 0x2018, 0x201E, 0x2022, 0x2022, 0x2026, 0x2026, 0 };
    struct nk_font_config cfg = nk_font_config(px * G.dpi);
    cfg.range = ranges;
    cfg.oversample_h = 2;
    cfg.oversample_v = 2;
    return nk_font_atlas_add_from_memory(&G.atlas, (void *)ttf, (nk_size)n, px * G.dpi, &cfg);
}

static void setup_fonts(void)
{
    int w = 0, h = 0;
    const void *pixels;
    sg_image img;
    sg_view view;
    sg_sampler smp;
    snk_image_t simg;
    nk_font_atlas_init_default(&G.atlas);
    nk_font_atlas_begin(&G.atlas);
    G.f_reg = add_font(bs_font_inter_regular, sizeof(bs_font_inter_regular), 15.0f);
    G.f_small = add_font(bs_font_inter_regular, sizeof(bs_font_inter_regular), 13.0f);
    G.f_bold = add_font(bs_font_inter_semibold, sizeof(bs_font_inter_semibold), 15.0f);
    G.f_title = add_font(bs_font_inter_semibold, sizeof(bs_font_inter_semibold), 24.0f);
    pixels = nk_font_atlas_bake(&G.atlas, &w, &h, NK_FONT_ATLAS_RGBA32);
    img = sg_make_image(&(sg_image_desc){ .width = w, .height = h, .pixel_format = SG_PIXELFORMAT_RGBA8,
                                          .data = { .ptr = pixels, .size = (size_t)w * (size_t)h * 4u } });
    view = sg_make_view(&(sg_view_desc){ .texture = { .image = img } });
    smp = sg_make_sampler(&(sg_sampler_desc){ .min_filter = SG_FILTER_LINEAR, .mag_filter = SG_FILTER_LINEAR,
                                              .wrap_u = SG_WRAP_CLAMP_TO_EDGE, .wrap_v = SG_WRAP_CLAMP_TO_EDGE });
    simg = snk_make_image(&(snk_image_desc_t){ .texture_view = view, .sampler = smp });
    nk_font_atlas_end(&G.atlas, snk_nkhandle(simg), 0);
    /* Glyphs were drawn at the screen's real resolution (Retina: twice);
     * the layout works in points, so each font reports its size in points. */
    G.f_reg->handle.height /= G.dpi;
    G.f_small->handle.height /= G.dpi;
    G.f_bold->handle.height /= G.dpi;
    G.f_title->handle.height /= G.dpi;
    {
        sg_image li = sg_make_image(&(sg_image_desc){ .width = 64, .height = 64, .pixel_format = SG_PIXELFORMAT_RGBA8,
                                                      .data = { .ptr = bs_icon_64, .size = sizeof(bs_icon_64) } });
        sg_view lv = sg_make_view(&(sg_view_desc){ .texture = { .image = li } });
        G.logo = snk_make_image(&(snk_image_desc_t){ .texture_view = lv, .sampler = smp });
    }
}

/* --------------------------------------------------------- preferences */
static void prefs_load(void)
{
    FILE *f = fopen(G.prefs_path, "rb");
    char buf[4096];
    size_t n;
    G.check_at_start = 1;
    if (f == NULL) return;
    n = fread(buf, 1u, sizeof(buf) - 1u, f);
    fclose(f);
    buf[n] = '\0';
    {
        size_t ep = 0u;
        bs_json_t *j = bs_json_parse(buf, n, &ep);
        if (j != NULL) {
            const bs_json_t *c = bs_json_get(j, "check_updates_at_start");
            if (c != NULL && c->type == BS_J_BOOL) G.check_at_start = c->boolean;
            bs_json_free(j);
        }
    }
}

static void prefs_save(void)
{
    char buf[128];
    int n = snprintf(buf, sizeof(buf), "{\n  \"check_updates_at_start\": %s\n}\n", G.check_at_start ? "true" : "false");
    (void)bs_plat_write_file_atomic(G.prefs_path, buf, (size_t)n);
}

/* ------------------------------------------------------------- devices */
static void collect_path(const char *path, void *user)
{
    (void)user;
    if (G.n_dev < MAX_DEVICES) (void)snprintf(G.paths[G.n_dev++], sizeof(G.paths[0]), "%s", path);
}

static void reload_devices(const char *select_path)
{
    int i;
    char keep[600] = "";
    if (select_path != NULL) (void)snprintf(keep, sizeof(keep), "%s", select_path);
    else if (G.sel >= 0) (void)snprintf(keep, sizeof(keep), "%s", G.paths[G.sel]);
    G.n_dev = 0;
    (void)bs_plat_list_dir(G.devices_dir, ".json", collect_path, NULL);
    G.sel = -1;
    for (i = 0; i < G.n_dev; i++) {
        char err[160];
        if (bs_dut_load(&G.duts[i], G.paths[i], err, sizeof(err)) != BS_OK) {
            bs_dut_defaults(&G.duts[i], "modbus-rtu");
            (void)snprintf(G.duts[i].name, sizeof(G.duts[i].name), "(unreadable file)");
        }
        if (keep[0] != '\0' && strcmp(keep, G.paths[i]) == 0) G.sel = i;
    }
}

static int index_of(const char *const *items, int n, const char *v)
{
    int i;
    for (i = 0; i < n; i++) if (strcmp(items[i], v) == 0) return i;
    return 0;
}

static void refresh_ports(void)
{
    int i;
    (void)bs_disc_list_ports(&G.ports, 0);
    G.n_port_items = 0;
    for (i = 0; i < G.ports.n && G.n_port_items < BS_MAX_PORTS; i++) {
        G.port_items[G.n_port_items++] = G.ports.ports[i].path;
    }
}

/* Settings fields <- the device. */
static void fields_from_dut(void)
{
    char b[16];
    const bs_dut_t *d = &G.cur;
    const char *port = bs_dut_port(d, G.os);
    int i;
    (void)snprintf(b, sizeof(b), "%lu", (unsigned long)d->baud);
    G.f_baud = index_of(BAUDS, 8, b);
    G.f_parity = (d->parity == 'N') ? 1 : (d->parity == 'O') ? 2 : 0;
    G.f_stop = (d->stop_bits == 2u) ? 1 : 0;
    G.f_data = (d->data_bits == 7u) ? 1 : 0;
    G.f_base = d->address_base ? 1 : 0;
    G.f_order = (int)d->word_order;
    G.f_readfn = (d->read_function == 4u) ? 1 : 0;
    G.f_echo = d->strip_echo ? 1 : 0;
    (void)snprintf(G.f_host, sizeof(G.f_host), "%s", d->host);
    (void)snprintf(G.f_tcp_port, sizeof(G.f_tcp_port), "%u", (unsigned)d->tcp_port);
    (void)snprintf(G.f_timeout, sizeof(G.f_timeout), "%lu", (unsigned long)d->timeout_ms);
    (void)snprintf(G.f_silence, sizeof(G.f_silence), "%lu", (unsigned long)d->silence_ms);
    (void)snprintf(G.f_delay, sizeof(G.f_delay), "%lu", (unsigned long)d->delay_ms);
    (void)snprintf(G.f_retries, sizeof(G.f_retries), "%u", (unsigned)d->retries);
    (void)snprintf(G.f_unit, sizeof(G.f_unit), "%u", (unsigned)d->unit_id);
    G.f_port = -1;
    for (i = 0; i < G.n_port_items; i++) if (strcmp(G.port_items[i], port) == 0) G.f_port = i;
    if (G.f_port < 0 && port[0] != '\0' && G.n_port_items < BS_MAX_PORTS + 1) {
        /* the saved port is not plugged in (or not listed): keep it selectable */
        (void)snprintf(G.saved_port, sizeof(G.saved_port), "%s", port);
        G.port_items[G.n_port_items] = G.saved_port;
        G.f_port = G.n_port_items++;
    }
}

static unsigned long field_num(const char *s, unsigned long lo, unsigned long hi, unsigned long def)
{
    char *end;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s || v < lo || v > hi) return def;
    return v;
}

/* The device <- settings fields. Returns 1 when link settings changed. */
static int dut_from_fields(void)
{
    bs_dut_t *d = &G.cur, before = G.cur;
    d->baud = (uint32_t)strtoul(BAUDS[G.f_baud], NULL, 10);
    d->parity = PARITY_CH[G.f_parity];
    d->stop_bits = (uint8_t)(G.f_stop + 1);
    d->data_bits = (uint8_t)(G.f_data ? 7 : 8);
    d->address_base = (uint8_t)G.f_base;
    d->word_order = (bs_word_order_t)G.f_order;
    d->read_function = (uint8_t)(G.f_readfn ? 4 : 3);
    d->strip_echo = (uint8_t)G.f_echo;
    (void)snprintf(d->host, sizeof(d->host), "%s", G.f_host);
    d->tcp_port = (uint16_t)field_num(G.f_tcp_port, 1u, 65535u, d->tcp_port);
    d->timeout_ms = (uint32_t)field_num(G.f_timeout, 10u, 60000u, d->timeout_ms);
    d->silence_ms = (uint32_t)field_num(G.f_silence, 1u, 10000u, d->silence_ms);
    d->delay_ms = (uint32_t)field_num(G.f_delay, 0u, 10000u, d->delay_ms);
    d->retries = (uint8_t)field_num(G.f_retries, 0u, 10u, d->retries);
    d->unit_id = (uint8_t)field_num(G.f_unit, 0u, 255u, d->unit_id);
    if (G.f_port >= 0 && G.f_port < G.n_port_items) bs_dut_set_port(d, G.os, G.port_items[G.f_port]);
    return before.baud != d->baud || before.parity != d->parity || before.stop_bits != d->stop_bits ||
           before.data_bits != d->data_bits || strcmp(before.host, d->host) != 0 || before.tcp_port != d->tcp_port ||
           strcmp(bs_dut_port(&before, G.os), bs_dut_port(d, G.os)) != 0;
}

static void open_device(int i)
{
    gw_simple(&G.w, GW_DISCONNECT);
    G.sel = i;
    G.cur = G.duts[i];
    G.dirty = 0;
    G.sel_reg = G.cur.n_regs > 0 ? 0 : -1;
    G.confirm_delete = 0;
    G.poll_on = 0;
    G.note[0] = '\0';
    bs_plat_mutex_lock(G.w.mx);
    G.w.polling = 0;
    bs_plat_mutex_unlock(G.w.mx);
    refresh_ports();
    fields_from_dut();
    gw_set_dut(&G.w, &G.cur);
    G.view = V_DEVICE;
}

static void save_device(void)
{
    char path[600];
    (void)dut_from_fields();
    if (bs_dut_save(&G.cur, G.devices_dir, path, sizeof(path)) == BS_OK) {
        if (G.sel >= 0 && strcmp(path, G.paths[G.sel]) != 0) (void)bs_plat_remove_file(G.paths[G.sel]);
        reload_devices(path);
        if (G.sel >= 0) G.cur = G.duts[G.sel];
        G.dirty = 0;
        (void)snprintf(G.note, sizeof(G.note), "Saved in %.280s", path);
    } else {
        (void)snprintf(G.note, sizeof(G.note), "Could not save in %.250s", G.devices_dir);
    }
}

static int cmp_reg(const void *x, const void *y)
{
    const bs_reg_desc_t *a = (const bs_reg_desc_t *)x, *b = (const bs_reg_desc_t *)y;
    return (int)a->address - (int)b->address;
}

/* -------------------------------------------------------------- updates */
static void upd_line(void *user, const char *line)
{
    upd_t *u = (upd_t *)user;
    bs_plat_mutex_lock(u->mx);
    if (u->n_lines < 8) (void)snprintf(u->lines[u->n_lines++], sizeof(u->lines[0]), "%s", line);
    bs_plat_mutex_unlock(u->mx);
}

static void upd_set(upd_state_t st, const char *msg)
{
    bs_plat_mutex_lock(G.upd.mx);
    G.upd.state = st;
    (void)snprintf(G.upd.msg, sizeof(G.upd.msg), "%s", msg);
    bs_plat_mutex_unlock(G.upd.mx);
}

static void upd_check_thread(void *arg)
{
    bs_upd_info_t info;
    char err[256], msg[300];
    int newer = 0;
    (void)arg;
    if (bs_upd_check(&info, &newer, err, sizeof(err)) != 0) {
        (void)snprintf(msg, sizeof(msg), "Could not check: %s.", err);
        upd_set(U_ERROR, msg);
        return;
    }
    bs_plat_mutex_lock(G.upd.mx);
    G.upd.info = info;
    bs_plat_mutex_unlock(G.upd.mx);
    if (newer) {
        (void)snprintf(msg, sizeof(msg), "Version %s is available.", info.version);
        upd_set(U_AVAILABLE, msg);
    } else {
        (void)snprintf(msg, sizeof(msg), "Bussola %s is up to date.", BUSSOLA_VERSION);
        upd_set(U_UPTODATE, msg);
    }
}

static void upd_install_thread(void *arg)
{
    bs_upd_info_t info;
    char dir[600], err[300], msg[400];
    (void)arg;
    bs_plat_mutex_lock(G.upd.mx);
    info = G.upd.info;
    G.upd.n_lines = 0;
    bs_plat_mutex_unlock(G.upd.mx);
    if (bs_upd_download(&info, dir, sizeof(dir), upd_line, &G.upd, err, sizeof(err)) != 0) {
        (void)snprintf(msg, sizeof(msg), "Update stopped: %s", err);
        upd_set(U_FAILED, msg);
        return;
    }
    upd_line(&G.upd, "Installing ...");
    if (bs_upd_plat_install(&info, dir, err, sizeof(err)) != 0) {
        (void)snprintf(msg, sizeof(msg), "Update stopped: %s", err);
        upd_set(U_FAILED, msg);
        return;
    }
    upd_set(U_INSTALLED, "Installed. Bussola restarts now.");
    bs_plat_mutex_lock(G.upd.mx);
    G.upd.quit_now = 1;
    bs_plat_mutex_unlock(G.upd.mx);
}

static void start_check(void)
{
    upd_set(U_CHECKING, "Checking GitHub for a new version ...");
    if (bs_plat_thread_start(upd_check_thread, NULL) != 0) upd_set(U_ERROR, "Could not start the check.");
}

/* =================================================================== UI */

static void draw_sidebar(struct nk_context *ctx, float h)
{
    int i;
    size_t f, nf;
    const bs_family_desc_t *fam[8];
    upd_state_t ust;
    char umsg[420];
    bs_plat_mutex_lock(G.upd.mx);
    ust = G.upd.state;
    (void)snprintf(umsg, sizeof(umsg), "%s", G.upd.msg);
    bs_plat_mutex_unlock(G.upd.mx);

    if (!nk_group_begin(ctx, "sidebar", NK_WINDOW_BORDER)) return;
    /* logo and name */
    nk_layout_row_begin(ctx, NK_STATIC, 48, 2);
    nk_layout_row_push(ctx, 44);
    nk_image(ctx, nk_image_handle(snk_nkhandle(G.logo)));
    nk_layout_row_push(ctx, SIDE_W - 90);
    if (nk_group_begin(ctx, "brand", NK_WINDOW_NO_SCROLLBAR)) {
        nk_layout_row_dynamic(ctx, 22, 1);
        nk_style_push_font(ctx, &G.f_title->handle);
        nk_label(ctx, "Bussola", NK_TEXT_LEFT);
        nk_style_pop_font(ctx);
        nk_layout_row_dynamic(ctx, 16, 1);
        small_label(ctx, "Fieldbus bench tool", C_MUTED);
        nk_group_end(ctx);
    }
    nk_layout_row_end(ctx);

    nk_layout_row_dynamic(ctx, 10, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 18, 1);
    small_label(ctx, "DEVICES UNDER TEST", C_FAINT);

    nf = bs_cat_families(fam, 8);
    for (f = 0u; f < nf; f++) {
        int shown = 0;
        nk_layout_row_dynamic(ctx, 20, 1);
        if (fam[f]->available) {
            nk_style_push_font(ctx, &G.f_bold->handle);
            nk_label_colored(ctx, fam[f]->name, NK_TEXT_LEFT, C_MUTED);
            nk_style_pop_font(ctx);
        } else {
            char t[64];
            (void)snprintf(t, sizeof(t), "%s  (planned)", fam[f]->name);
            small_label(ctx, t, C_FAINT);
        }
        for (i = 0; i < G.n_dev; i++) {
            nk_bool selected = (G.view == V_DEVICE && i == G.sel);
            char sub[160];
            const bs_dut_t *d = &G.duts[i];
            const bs_protocol_desc_t *p;
            const bs_medium_desc_t *m;
            if (strcmp(d->family, fam[f]->id) != 0) continue;
            p = bs_cat_protocol(d->protocol);
            m = bs_cat_medium(d->medium);
            nk_layout_row_dynamic(ctx, 24, 1);
            if (nk_selectable_label(ctx, d->name, NK_TEXT_LEFT, &selected) && i != G.sel) open_device(i);
            else if (selected && G.view != V_DEVICE) open_device(i);
            (void)snprintf(sub, sizeof(sub), "   %s  -  %s  -  ID %u", p ? p->name : d->protocol, m ? m->name : d->medium,
                           (unsigned)d->unit_id);
            nk_layout_row_dynamic(ctx, 16, 1);
            small_label(ctx, sub, C_FAINT);
            shown++;
        }
        if (fam[f]->available && shown == 0) {
            nk_layout_row_dynamic(ctx, 16, 1);
            small_label(ctx, "   none yet", C_FAINT);
        }
    }
    nk_layout_row_dynamic(ctx, 8, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 30, 1);
    if (nk_button_label(ctx, "+  New device under test")) {
        memset(G.n_name, 0, sizeof(G.n_name));
        (void)snprintf(G.n_unit, sizeof(G.n_unit), "1");
        (void)snprintf(G.n_units, sizeof(G.n_units), "1 2 247");
        (void)snprintf(G.n_tcp_port, sizeof(G.n_tcp_port), "502");
        G.n_host[0] = '\0';
        G.n_proto = 0; G.n_medium = -1; G.n_port = 0; G.n_baud = 4; G.n_parity = 0;
        refresh_ports();
        G.view = V_NEW;
    }
    if (nk_button_label(ctx, "Ports on this computer")) { refresh_ports(); G.view = V_PORTS; }

    /* updates, at the bottom */
    {
        float used = 0.0f;
        (void)used;
    }
    nk_layout_row_dynamic(ctx, 14, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 18, 1);
    small_label(ctx, "VERSION", C_FAINT);
    nk_layout_row_dynamic(ctx, 20, 1);
    {
        char v[64];
        (void)snprintf(v, sizeof(v), "Bussola %s  (%s)", BUSSOLA_VERSION, bs_upd_target());
        nk_label(ctx, v, NK_TEXT_LEFT);
    }
    if (umsg[0] != '\0') {
        nk_layout_row_dynamic(ctx, 34, 1);
        nk_style_push_font(ctx, &G.f_small->handle);
        nk_label_colored_wrap(ctx, umsg, ust == U_AVAILABLE ? C_TEAL : (ust == U_ERROR || ust == U_FAILED) ? C_AMBER : C_MUTED);
        nk_style_pop_font(ctx);
    }
    nk_layout_row_dynamic(ctx, 30, 1);
    if (ust == U_AVAILABLE) {
        if (primary_button(ctx, "Update ...")) G.view = V_UPDATE;
    } else if (ust == U_CHECKING || ust == U_DOWNLOADING) {
        nk_button_label(ctx, "Working ...");
    } else {
        if (nk_button_label(ctx, "Check for updates")) { start_check(); G.view = V_UPDATE; }
    }
    nk_layout_row_dynamic(ctx, 22, 1);
    {
        nk_bool c = G.check_at_start ? nk_true : nk_false;
        if (nk_checkbox_label(ctx, "Check when Bussola starts", &c)) { G.check_at_start = c ? 1 : 0; prefs_save(); }
    }
    (void)h;
    nk_group_end(ctx);
}

static void draw_home(struct nk_context *ctx)
{
    nk_layout_row_dynamic(ctx, 36, 1);
    nk_style_push_font(ctx, &G.f_title->handle);
    nk_label(ctx, "Welcome to Bussola", NK_TEXT_LEFT);
    nk_style_pop_font(ctx);
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, "A bench tool for devices under test on a fieldbus. Version " BUSSOLA_VERSION " speaks Modbus RTU, ASCII and TCP.", NK_TEXT_LEFT, C_MUTED);
    nk_layout_row_dynamic(ctx, 12, 1);
    nk_spacing(ctx, 1);
    heading(ctx, "Start");
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label(ctx, "1.  Plug in the USB adapter (RS-485, RS-232) or the Ethernet cable.", NK_TEXT_LEFT);
    nk_label(ctx, "2.  Open \"Ports on this computer\" to see what Bussola can use.", NK_TEXT_LEFT);
    nk_label(ctx, "3.  Press \"+ New device under test\", choose the protocol and port, and save.", NK_TEXT_LEFT);
    nk_label(ctx, "4.  Connect, read the registers, poll them to follow their changes.", NK_TEXT_LEFT);
    nk_layout_row_dynamic(ctx, 12, 1);
    nk_spacing(ctx, 1);
    heading(ctx, "Where your devices are kept");
    nk_layout_row_dynamic(ctx, 22, 1);
    nk_label_colored(ctx, G.devices_dir, NK_TEXT_LEFT, C_MUTED);
    nk_label_colored(ctx, "One private file per device; never in the GitHub repository.", NK_TEXT_LEFT, C_FAINT);
}

static void draw_ports(struct nk_context *ctx)
{
    int i;
    static const float cols[] = { 0.08f, 0.34f, 0.30f, 0.28f };
    bs_port_list_t pl;
    nk_layout_row_begin(ctx, NK_DYNAMIC, 34, 2);
    nk_layout_row_push(ctx, 0.8f);
    nk_style_push_font(ctx, &G.f_title->handle);
    nk_label(ctx, "Ports on this computer", NK_TEXT_LEFT);
    nk_style_pop_font(ctx);
    nk_layout_row_push(ctx, 0.2f);
    if (nk_button_label(ctx, "Refresh")) refresh_ports();
    nk_layout_row_end(ctx);
    (void)bs_disc_list_ports(&pl, 1);
    nk_layout_row(ctx, NK_DYNAMIC, 22, 4, cols);
    small_label(ctx, "Kind", C_FAINT); small_label(ctx, "Port or address", C_FAINT);
    small_label(ctx, "Detail", C_FAINT); small_label(ctx, "State", C_FAINT);
    for (i = 0; i < pl.n; i++) {
        const bs_port_info_t *p = &pl.ports[i];
        nk_layout_row(ctx, NK_DYNAMIC, 22, 4, cols);
        nk_label(ctx, p->kind == BS_PORT_SERIAL ? "serial" : "network", NK_TEXT_LEFT);
        nk_label(ctx, p->path, NK_TEXT_LEFT);
        nk_label_colored(ctx, p->detail, NK_TEXT_LEFT, C_MUTED);
        nk_label_colored(ctx, p->usable ? "usable" : (p->hint[0] ? p->hint : "not usable"), NK_TEXT_LEFT, p->usable ? C_TEAL : C_AMBER);
    }
    if (pl.n == 0) {
        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label_colored(ctx, "No ports found. Plug in the adapter, then Refresh.", NK_TEXT_LEFT, C_AMBER);
    }
}

static void draw_update(struct nk_context *ctx)
{
    upd_state_t st;
    char msg[420], lines[8][200];
    int nl, i;
    bs_upd_info_t info;
    char why[300];
    bs_plat_mutex_lock(G.upd.mx);
    st = G.upd.state;
    (void)snprintf(msg, sizeof(msg), "%s", G.upd.msg);
    info = G.upd.info;
    nl = G.upd.n_lines;
    for (i = 0; i < nl; i++) (void)snprintf(lines[i], sizeof(lines[i]), "%s", G.upd.lines[i]);
    bs_plat_mutex_unlock(G.upd.mx);

    nk_layout_row_dynamic(ctx, 36, 1);
    nk_style_push_font(ctx, &G.f_title->handle);
    nk_label(ctx, "Updates", NK_TEXT_LEFT);
    nk_style_pop_font(ctx);
    nk_layout_row_dynamic(ctx, 22, 1);
    {
        char t[200];
        (void)snprintf(t, sizeof(t), "This copy: Bussola %s for %s.", BUSSOLA_VERSION, bs_upd_target());
        nk_label(ctx, t, NK_TEXT_LEFT);
    }
    nk_label_colored(ctx, "New versions come from the project's GitHub releases: " BS_UPD_RELEASES_URL, NK_TEXT_LEFT, C_MUTED);
    nk_layout_row_dynamic(ctx, 10, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 24, 1);
    nk_style_push_font(ctx, &G.f_bold->handle);
    nk_label_colored(ctx, msg[0] ? msg : "Press \"Check for updates\".", NK_TEXT_LEFT,
                     (st == U_ERROR || st == U_FAILED) ? C_AMBER : (st == U_AVAILABLE) ? C_TEAL : C_TEXT);
    nk_style_pop_font(ctx);
    if (st == U_AVAILABLE || st == U_DOWNLOADING || st == U_FAILED) {
        if (info.notes[0] != '\0') {
            nk_layout_row_dynamic(ctx, 60, 1);
            nk_label_wrap(ctx, info.notes);
        }
        nk_layout_row_dynamic(ctx, 22, 1);
        for (i = 0; i < info.n_files; i++) {
            char t[200];
            (void)snprintf(t, sizeof(t), "  %s   SHA-256 %.16s...", info.files[i].name, info.files[i].sha256);
            small_label(ctx, t, C_MUTED);
        }
    }
    for (i = 0; i < nl; i++) {
        nk_layout_row_dynamic(ctx, 20, 1);
        small_label(ctx, lines[i], C_MUTED);
    }
    nk_layout_row_dynamic(ctx, 12, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_static(ctx, 32, 200, 3);
    if (st == U_AVAILABLE || st == U_FAILED) {
        if (bs_upd_plat_can_install(why, sizeof(why))) {
            if (primary_button(ctx, "Update and restart")) {
                gw_simple(&G.w, GW_DISCONNECT);
                upd_set(U_DOWNLOADING, "Downloading and checking ...");
                if (bs_plat_thread_start(upd_install_thread, NULL) != 0) upd_set(U_FAILED, "Could not start the download.");
            }
        } else {
            nk_layout_row_dynamic(ctx, 44, 1);
            nk_label_colored_wrap(ctx, why, C_AMBER);
            nk_layout_row_static(ctx, 32, 200, 3);
        }
    }
    if (st != U_CHECKING && st != U_DOWNLOADING) {
        if (nk_button_label(ctx, "Check again")) start_check();
    }
    if (nk_button_label(ctx, "Open the releases page")) bs_upd_plat_open_url(BS_UPD_RELEASES_URL);
    nk_layout_row_dynamic(ctx, 14, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 40, 1);
    nk_style_push_font(ctx, &G.f_small->handle);
    nk_label_colored_wrap(ctx, "Every file is checked against its SHA-256 from the release before anything is replaced. "
                               "Your saved devices are not touched by an update.", C_FAINT);
    nk_style_pop_font(ctx);
}

static void draw_new(struct nk_context *ctx)
{
    const bs_protocol_desc_t *p = bs_cat_protocol(PROTOS[G.n_proto]);
    const bs_medium_desc_t *media[16];
    const char *mnames[16];
    size_t nm = p ? bs_cat_media(p, media, 16) : 0u, i;
    int is_tcp = (G.n_proto == 2);
    static const float lab[] = { 0.25f, 0.75f };
    gw_t *w = &G.w;
    int ident_running, ident_done;
    bs_ident_report_t rep;

    for (i = 0u; i < nm; i++) mnames[i] = media[i]->name;
    if (G.n_medium < 0 || (size_t)G.n_medium >= nm) {
        G.n_medium = 0;
        for (i = 0u; i < nm; i++) {
            if (strcmp(media[i]->id, "rs485-2w") == 0 || strcmp(media[i]->id, "ethernet") == 0) G.n_medium = (int)i;
        }
    }

    nk_layout_row_dynamic(ctx, 36, 1);
    nk_style_push_font(ctx, &G.f_title->handle);
    nk_label(ctx, "New device under test", NK_TEXT_LEFT);
    nk_style_pop_font(ctx);

    nk_layout_row(ctx, NK_DYNAMIC, 30, 2, lab);
    nk_label(ctx, "Name", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.n_name, sizeof(G.n_name), nk_filter_default);
    nk_label(ctx, "1  Family", NK_TEXT_LEFT);
    nk_label(ctx, "Modbus", NK_TEXT_LEFT);
    nk_label(ctx, "2  Protocol", NK_TEXT_LEFT);
    {
        int before = G.n_proto;
        G.n_proto = nk_combo(ctx, (const char **)PROTO_NAMES, 3, G.n_proto, 26, nk_vec2(300, 120));
        if (G.n_proto != before) G.n_medium = -1;    /* choose the usual medium of the new protocol */
    }
    nk_label(ctx, "3  Medium", NK_TEXT_LEFT);
    if (nm > 0u) G.n_medium = nk_combo(ctx, mnames, (int)nm, G.n_medium, 26, nk_vec2(300, 200));
    else nk_label(ctx, "-", NK_TEXT_LEFT);
    if (nm > 0u) {
        const bs_medium_desc_t *m = media[G.n_medium];
        char t[300];
        nk_spacing(ctx, 1);
        (void)snprintf(t, sizeof(t), "Length: %s.  Nodes: %s.  Source: %s", m->max_length, m->max_nodes, m->source);
        nk_style_push_font(ctx, &G.f_small->handle);
        nk_label_colored(ctx, t, NK_TEXT_LEFT, C_FAINT);
        nk_style_pop_font(ctx);
    }
    if (is_tcp) {
        nk_label(ctx, "4  Device IP address", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.n_host, sizeof(G.n_host), nk_filter_ascii);
        nk_label(ctx, "    TCP port", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.n_tcp_port, sizeof(G.n_tcp_port), nk_filter_decimal);
    } else {
        nk_label(ctx, "4  Port", NK_TEXT_LEFT);
        if (G.n_port_items > 0) {
            if (G.n_port >= G.n_port_items) G.n_port = 0;
            G.n_port = nk_combo(ctx, G.port_items, G.n_port_items, G.n_port, 26, nk_vec2(420, 220));
        } else {
            nk_label_colored(ctx, "No serial port found: plug in the adapter, then Refresh.", NK_TEXT_LEFT, C_AMBER);
        }
        nk_label(ctx, "    Speed", NK_TEXT_LEFT);
        G.n_baud = nk_combo(ctx, (const char **)BAUDS, 8, G.n_baud, 26, nk_vec2(200, 240));
        nk_label(ctx, "    Parity", NK_TEXT_LEFT);
        G.n_parity = nk_combo(ctx, (const char **)PARITIES, 3, G.n_parity, 26, nk_vec2(260, 110));
    }
    nk_label(ctx, "5  Unit ID", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.n_unit, sizeof(G.n_unit), nk_filter_decimal);

    nk_layout_row_static(ctx, 32, 170, 4);
    if (!is_tcp && nk_button_label(ctx, "Refresh ports")) refresh_ports();
    bs_plat_mutex_lock(w->mx);
    ident_running = w->ident_running;
    ident_done = w->ident_done;
    rep = w->ident;
    bs_plat_mutex_unlock(w->mx);
    if (!ident_running) {
        if (nk_button_label(ctx, "Identify the device")) {
            gw_cmd_t c;
            memset(&c, 0, sizeof(c));
            if (is_tcp) {
                c.kind = GW_IDENTIFY_TCP;
                (void)snprintf(c.text, sizeof(c.text), "%s", G.n_host);
                c.flag = (int)field_num(G.n_tcp_port, 1u, 65535u, 502u);
            } else if (G.n_port_items > 0) {
                char tmp[32], *tok;
                c.kind = GW_IDENTIFY_SERIAL;
                (void)snprintf(c.text, sizeof(c.text), "%s", G.port_items[G.n_port]);
                (void)snprintf(tmp, sizeof(tmp), "%s", G.n_units);
                for (tok = strtok(tmp, " ,"); tok != NULL && c.n_units < 8; tok = strtok(NULL, " ,")) {
                    int v = atoi(tok);
                    if (v >= 1 && v <= 247) c.units[c.n_units++] = (uint8_t)v;
                }
            }
            if ((is_tcp && c.text[0]) || c.n_units > 0) {
                bs_plat_mutex_lock(w->mx);
                w->ident_done = 0;
                bs_plat_mutex_unlock(w->mx);
                gw_post(w, &c);
            }
        }
    } else if (nk_button_label(ctx, "Stop identifying")) {
        w->stop_identify = 1;
    }
    if (!is_tcp) {
        nk_layout_row(ctx, NK_DYNAMIC, 30, 2, lab);
        nk_label_colored(ctx, "    Addresses to try", NK_TEXT_LEFT, C_MUTED);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.n_units, sizeof(G.n_units), nk_filter_default);
    }
    nk_layout_row_dynamic(ctx, 18, 1);
    small_label(ctx, "Identification sends read requests only (FC03, register 0). Use it on a bus you may test.", C_FAINT);
    if (ident_running) {
        nk_layout_row_dynamic(ctx, 20, 1);
        nk_label_colored(ctx, "Identifying ... (each try is listed in the trace)", NK_TEXT_LEFT, C_TEAL);
    }
    if (ident_done && rep.n > 0) {
        int k;
        heading(ctx, "Answers found");
        for (k = 0; k < rep.n && k < 6; k++) {
            const bs_ident_hit_t *hh = &rep.hits[k];
            char t[160];
            nk_layout_row_begin(ctx, NK_DYNAMIC, 28, 2);
            nk_layout_row_push(ctx, 0.75f);
            (void)snprintf(t, sizeof(t), "%s  %lu baud  %u%c%u  unit %u", hh->protocol, (unsigned long)hh->baud,
                           (unsigned)hh->data_bits, hh->parity, (unsigned)hh->stop_bits, (unsigned)hh->unit);
            nk_label(ctx, t, NK_TEXT_LEFT);
            nk_layout_row_push(ctx, 0.25f);
            if (nk_button_label(ctx, "Use these settings")) {
                char b[16];
                G.n_proto = (strcmp(hh->protocol, "modbus-ascii") == 0) ? 1 : 0;
                (void)snprintf(b, sizeof(b), "%lu", (unsigned long)hh->baud);
                G.n_baud = index_of(BAUDS, 8, b);
                G.n_parity = (hh->parity == 'N') ? 1 : (hh->parity == 'O') ? 2 : 0;
                (void)snprintf(G.n_unit, sizeof(G.n_unit), "%u", (unsigned)hh->unit);
            }
            nk_layout_row_end(ctx);
        }
    }
    nk_layout_row_dynamic(ctx, 12, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_static(ctx, 34, 170, 2);
    if (primary_button(ctx, "Create and open")) {
        bs_dut_t d;
        char path[600];
        if (G.n_name[0] == '\0') (void)snprintf(G.n_name, sizeof(G.n_name), "Device %d", G.n_dev + 1);
        bs_dut_defaults(&d, PROTOS[G.n_proto]);
        (void)snprintf(d.name, sizeof(d.name), "%s", G.n_name);
        if (nm > 0u) (void)snprintf(d.medium, sizeof(d.medium), "%s", media[G.n_medium]->id);
        d.unit_id = (uint8_t)field_num(G.n_unit, 0u, 255u, is_tcp ? 255u : 1u);
        if (is_tcp) {
            (void)snprintf(d.host, sizeof(d.host), "%s", G.n_host);
            d.tcp_port = (uint16_t)field_num(G.n_tcp_port, 1u, 65535u, 502u);
        } else {
            if (G.n_port_items > 0) bs_dut_set_port(&d, G.os, G.port_items[G.n_port]);
            d.baud = (uint32_t)strtoul(BAUDS[G.n_baud], NULL, 10);
            d.parity = PARITY_CH[G.n_parity];
            d.stop_bits = (uint8_t)(d.parity == 'N' ? 2 : 1);
            if (G.n_proto == 1) d.data_bits = 7u;
        }
        if (bs_dut_save(&d, G.devices_dir, path, sizeof(path)) == BS_OK) {
            reload_devices(path);
            if (G.sel >= 0) open_device(G.sel);
        }
    }
    if (nk_button_label(ctx, "Cancel")) G.view = (G.sel >= 0) ? V_DEVICE : V_HOME;
}

static void draw_registers(struct nk_context *ctx, const gw_t *snap)
{
    static const float cols[] = { 0.34f, 0.12f, 0.10f, 0.28f, 0.16f };
    int i;
    nk_bool poll = G.poll_on ? nk_true : nk_false;
    heading(ctx, "Registers");
    nk_layout_row_begin(ctx, NK_STATIC, 30, 4);
    nk_layout_row_push(ctx, 100);
    if (nk_button_label(ctx, "Read now")) gw_simple(&G.w, GW_READ_ALL);
    nk_layout_row_push(ctx, 110);
    if (nk_checkbox_label(ctx, "Poll every", &poll)) {
        G.poll_on = poll ? 1 : 0;
        bs_plat_mutex_lock(G.w.mx);
        G.w.polling = G.poll_on;
        G.w.poll_ms = (uint32_t)G.poll_ms;
        bs_plat_mutex_unlock(G.w.mx);
    }
    nk_layout_row_push(ctx, 140);
    {
        int before = G.poll_ms;
        nk_property_int(ctx, "ms", 100, &G.poll_ms, 60000, 100, 20);
        if (before != G.poll_ms) {
            bs_plat_mutex_lock(G.w.mx);
            G.w.poll_ms = (uint32_t)G.poll_ms;
            bs_plat_mutex_unlock(G.w.mx);
        }
    }
    nk_layout_row_push(ctx, 120);
    {
        char t[48];
        (void)snprintf(t, sizeof(t), "%lu reads", (unsigned long)snap->reads);
        small_label(ctx, t, C_FAINT);
    }
    nk_layout_row_end(ctx);

    nk_layout_row(ctx, NK_DYNAMIC, 18, 5, cols);
    small_label(ctx, "Name", C_FAINT); small_label(ctx, "Address", C_FAINT); small_label(ctx, "Type", C_FAINT);
    small_label(ctx, "Value", C_FAINT); small_label(ctx, "Unit", C_FAINT);
    for (i = 0; i < G.cur.n_regs; i++) {
        const bs_reg_desc_t *g = &G.cur.regs[i];
        nk_bool s = (i == G.sel_reg);
        char a[16], v[48];
        nk_layout_row(ctx, NK_DYNAMIC, 24, 5, cols);
        if (nk_selectable_label(ctx, g->name, NK_TEXT_LEFT, &s)) G.sel_reg = i;
        (void)snprintf(a, sizeof(a), "%u", (unsigned)(g->address + G.cur.address_base));
        nk_label(ctx, a, NK_TEXT_LEFT);
        nk_label_colored(ctx, bs_vtype_name(g->type), NK_TEXT_LEFT, C_MUTED);
        if (i < snap->n_regs && snap->valid[i]) {
            (void)snprintf(v, sizeof(v), "%.6g", snap->value[i]);
            nk_style_push_font(ctx, &G.f_bold->handle);
            nk_label(ctx, v, NK_TEXT_LEFT);
            nk_style_pop_font(ctx);
        } else if (i < snap->n_regs && snap->verr[i][0] && snap->reads > 0u) {
            nk_label_colored(ctx, snap->verr[i], NK_TEXT_LEFT, C_AMBER);
        } else {
            nk_label_colored(ctx, "-", NK_TEXT_LEFT, C_FAINT);
        }
        nk_label_colored(ctx, g->unit, NK_TEXT_LEFT, C_MUTED);
    }
    if (G.cur.n_regs == 0) {
        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label_colored(ctx, "No registers yet: add the ones you want to watch below.", NK_TEXT_LEFT, C_FAINT);
    }
    /* write the selected register */
    if (G.sel_reg >= 0 && G.sel_reg < G.cur.n_regs) {
        char t[96];
        nk_layout_row_begin(ctx, NK_STATIC, 28, 3);
        nk_layout_row_push(ctx, 170);
        (void)snprintf(t, sizeof(t), "Write to %.20s", G.cur.regs[G.sel_reg].name);
        nk_label(ctx, t, NK_TEXT_LEFT);
        nk_layout_row_push(ctx, 110);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.write_val, sizeof(G.write_val), nk_filter_float);
        nk_layout_row_push(ctx, 80);
        if (nk_button_label(ctx, "Write") && G.write_val[0] != '\0') {
            gw_cmd_t c;
            memset(&c, 0, sizeof(c));
            c.kind = GW_WRITE;
            c.reg = G.sel_reg;
            c.value = strtod(G.write_val, NULL);
            gw_post(&G.w, &c);
        }
        nk_layout_row_end(ctx);
    }
    /* add a register */
    nk_layout_row_dynamic(ctx, 6, 1);
    nk_spacing(ctx, 1);
    nk_layout_row_dynamic(ctx, 16, 1);
    small_label(ctx, "Add a register: name, address, type, scale, unit", C_FAINT);
    {
        static const float ac[] = { 0.30f, 0.14f, 0.15f, 0.13f, 0.12f, 0.16f };
        nk_layout_row(ctx, NK_DYNAMIC, 28, 6, ac);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.add_name, sizeof(G.add_name), nk_filter_default);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.add_addr, sizeof(G.add_addr), nk_filter_decimal);
        G.add_type = nk_combo(ctx, (const char **)TYPES, 5, G.add_type, 24, nk_vec2(100, 150));
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.add_scale, sizeof(G.add_scale), nk_filter_float);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.add_unit, sizeof(G.add_unit), nk_filter_default);
        if (nk_button_label(ctx, "Add") && G.add_name[0] && G.add_addr[0] && G.cur.n_regs < BS_DUT_MAX_REGS) {
            bs_reg_desc_t *g = &G.cur.regs[G.cur.n_regs];
            long a = strtol(G.add_addr, NULL, 10) - (long)G.cur.address_base;
            if (a >= 0 && a <= 65535) {
                memset(g, 0, sizeof(*g));
                (void)snprintf(g->name, sizeof(g->name), "%s", G.add_name);
                g->address = (uint16_t)a;
                g->type = (bs_vtype_t)G.add_type;
                g->scale = G.add_scale[0] ? strtod(G.add_scale, NULL) : 1.0;
                if (g->scale == 0.0) g->scale = 1.0;
                (void)snprintf(g->unit, sizeof(g->unit), "%s", G.add_unit);
                G.cur.n_regs++;
                qsort(G.cur.regs, (size_t)G.cur.n_regs, sizeof(G.cur.regs[0]), cmp_reg);
                G.add_name[0] = G.add_addr[0] = G.add_unit[0] = '\0';
                (void)snprintf(G.add_scale, sizeof(G.add_scale), "1");
                G.dirty = 1;
                gw_set_dut(&G.w, &G.cur);
            }
        }
    }
    if (G.sel_reg >= 0 && G.sel_reg < G.cur.n_regs) {
        nk_layout_row_static(ctx, 26, 170, 1);
        if (nk_button_label(ctx, "Remove selected register")) {
            memmove(&G.cur.regs[G.sel_reg], &G.cur.regs[G.sel_reg + 1],
                    (size_t)(G.cur.n_regs - G.sel_reg - 1) * sizeof(G.cur.regs[0]));
            G.cur.n_regs--;
            if (G.sel_reg >= G.cur.n_regs) G.sel_reg = G.cur.n_regs - 1;
            G.dirty = 1;
            gw_set_dut(&G.w, &G.cur);
        }
    }
}

static void draw_settings(struct nk_context *ctx)
{
    static const float lab[] = { 0.42f, 0.58f };
    int is_tcp = strcmp(G.cur.protocol, "modbus-tcp") == 0;
    const bs_medium_desc_t *m = bs_cat_medium(G.cur.medium);
    heading(ctx, "Settings");
    nk_layout_row(ctx, NK_DYNAMIC, 28, 2, lab);
    if (is_tcp) {
        nk_label(ctx, "IP address", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_host, sizeof(G.f_host), nk_filter_ascii);
        nk_label(ctx, "TCP port", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_tcp_port, sizeof(G.f_tcp_port), nk_filter_decimal);
    } else {
        nk_label(ctx, "Port", NK_TEXT_LEFT);
        if (G.n_port_items > 0) {
            int cur = G.f_port < 0 ? 0 : G.f_port;
            int nsel = nk_combo(ctx, G.port_items, G.n_port_items, cur, 24, nk_vec2(360, 220));
            if (nsel != cur || G.f_port < 0) { if (nsel != cur) G.f_port = nsel; }
        } else {
            nk_label_colored(ctx, "no port found", NK_TEXT_LEFT, C_AMBER);
        }
        if (G.f_port < 0) {
            nk_spacing(ctx, 1);
            nk_style_push_font(ctx, &G.f_small->handle);
            nk_label_colored(ctx, "No port saved for this computer: choose one.", NK_TEXT_LEFT, C_AMBER);
            nk_style_pop_font(ctx);
        }
        nk_label(ctx, "Speed (baud)", NK_TEXT_LEFT);
        G.f_baud = nk_combo(ctx, (const char **)BAUDS, 8, G.f_baud, 24, nk_vec2(200, 240));
        nk_label(ctx, "Parity", NK_TEXT_LEFT);
        G.f_parity = nk_combo(ctx, (const char **)PARITIES, 3, G.f_parity, 24, nk_vec2(240, 110));
        nk_label(ctx, "Data bits / stop bits", NK_TEXT_LEFT);
        {
            struct nk_rect b = nk_widget_bounds(ctx);
            (void)b;
            if (nk_group_begin(ctx, "ds", NK_WINDOW_NO_SCROLLBAR)) {
                nk_layout_row_dynamic(ctx, 24, 2);
                G.f_data = nk_combo(ctx, (const char **)DATAB, 2, G.f_data, 22, nk_vec2(80, 80));
                G.f_stop = nk_combo(ctx, (const char **)STOPS, 2, G.f_stop, 22, nk_vec2(80, 80));
                nk_group_end(ctx);
            }
        }
    }
    nk_label(ctx, "Unit ID", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_unit, sizeof(G.f_unit), nk_filter_decimal);
    nk_label(ctx, "Reply timeout (ms)", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_timeout, sizeof(G.f_timeout), nk_filter_decimal);
    nk_label(ctx, "Retries", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_retries, sizeof(G.f_retries), nk_filter_decimal);
    if (!is_tcp) {
        nk_label(ctx, "End of frame silence (ms)", NK_TEXT_LEFT);
        nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_silence, sizeof(G.f_silence), nk_filter_decimal);
    }
    nk_label(ctx, "Delay between requests (ms)", NK_TEXT_LEFT);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.f_delay, sizeof(G.f_delay), nk_filter_decimal);
    nk_label(ctx, "Address notation", NK_TEXT_LEFT);
    G.f_base = nk_combo(ctx, (const char **)BASES, 2, G.f_base, 24, nk_vec2(260, 80));
    nk_label(ctx, "32-bit word order", NK_TEXT_LEFT);
    G.f_order = nk_combo(ctx, (const char **)ORDERS, 4, G.f_order, 24, nk_vec2(120, 140));
    nk_label(ctx, "Read function", NK_TEXT_LEFT);
    G.f_readfn = nk_combo(ctx, (const char **)READFN, 2, G.f_readfn, 24, nk_vec2(160, 80));
    if (!is_tcp) {
        nk_bool e = G.f_echo ? nk_true : nk_false;
        nk_label(ctx, "2-wire adapter echo", NK_TEXT_LEFT);
        if (nk_checkbox_label(ctx, "remove my own frame", &e)) G.f_echo = e ? 1 : 0;
    }
    nk_layout_row_static(ctx, 30, 140, 1);
    if (nk_button_label(ctx, "Apply settings")) {
        int link_changed = dut_from_fields();
        G.dirty = 1;
        gw_set_dut(&G.w, &G.cur);
        (void)snprintf(G.note, sizeof(G.note), "%s", link_changed && G.w.connected
                       ? "Applied. Disconnect and connect again to use the new port or speed."
                       : "Applied. Press Save to keep these settings.");
    }
    if (m != NULL) {
        char t[200];
        nk_layout_row_dynamic(ctx, 8, 1);
        nk_spacing(ctx, 1);
        heading(ctx, m->name);
        nk_style_push_font(ctx, &G.f_small->handle);
        nk_layout_row_dynamic(ctx, 18, 1);
        (void)snprintf(t, sizeof(t), "Length: %s", m->max_length); nk_label_colored(ctx, t, NK_TEXT_LEFT, C_MUTED);
        (void)snprintf(t, sizeof(t), "Nodes: %s", m->max_nodes); nk_label_colored(ctx, t, NK_TEXT_LEFT, C_MUTED);
        (void)snprintf(t, sizeof(t), "Rate: %s", m->rate); nk_label_colored(ctx, t, NK_TEXT_LEFT, C_MUTED);
        nk_layout_row_dynamic(ctx, 32, 1);
        (void)snprintf(t, sizeof(t), "Source: %s", m->source); nk_label_colored_wrap(ctx, t, C_FAINT);
        nk_style_pop_font(ctx);
    }
}

static void draw_trend(struct nk_context *ctx, const gw_t *snap)
{
    int i, n = snap->hist_n, start;
    float lo = 0.0f, hi = 0.0f;
    int have = 0;
    char t[160];
    if (G.sel_reg < 0 || G.sel_reg >= G.cur.n_regs) {
        heading(ctx, "Trend");
        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label_colored(ctx, "Select a register to follow its value over time.", NK_TEXT_LEFT, C_FAINT);
        return;
    }
    start = (snap->hist_pos - n + GW_HIST) % GW_HIST;
    for (i = 0; i < n; i++) {
        float v = snap->hist[G.sel_reg][(start + i) % GW_HIST];
        if (isnan(v)) continue;
        if (!have) { lo = hi = v; have = 1; }
        if (v < lo) lo = v;
        if (v > hi) hi = v;
    }
    (void)snprintf(t, sizeof(t), "Trend: %s %s%s%s  -  last %d reads", G.cur.regs[G.sel_reg].name,
                   G.cur.regs[G.sel_reg].unit[0] ? "(" : "", G.cur.regs[G.sel_reg].unit,
                   G.cur.regs[G.sel_reg].unit[0] ? ")" : "", n);
    heading(ctx, t);
    if (!have) {
        nk_layout_row_dynamic(ctx, 22, 1);
        nk_label_colored(ctx, "No values yet: press Read now, or turn on polling.", NK_TEXT_LEFT, C_FAINT);
        return;
    }
    if (hi - lo < 1e-9f) { hi += 1.0f; lo -= 1.0f; }
    {
        float pad = (hi - lo) * 0.08f;
        lo -= pad; hi += pad;
    }
    nk_layout_row_begin(ctx, NK_DYNAMIC, 120, 2);
    nk_layout_row_push(ctx, 0.12f);
    if (nk_group_begin(ctx, "axis", NK_WINDOW_NO_SCROLLBAR)) {
        nk_layout_row_dynamic(ctx, 50, 1);
        (void)snprintf(t, sizeof(t), "%.4g", hi);
        small_label(ctx, t, C_FAINT);
        (void)snprintf(t, sizeof(t), "%.4g", lo);
        small_label(ctx, t, C_FAINT);
        nk_group_end(ctx);
    }
    nk_layout_row_push(ctx, 0.88f);
    if (nk_chart_begin(ctx, NK_CHART_LINES, n > 1 ? n : 2, lo, hi)) {
        float last = 0.0f;
        int seen = 0;
        for (i = 0; i < n; i++) {
            float v = snap->hist[G.sel_reg][(start + i) % GW_HIST];
            if (isnan(v)) v = seen ? last : lo;
            last = v; seen = 1;
            nk_chart_push(ctx, v);
        }
        if (n == 1) nk_chart_push(ctx, last);
        nk_chart_end(ctx);
    }
    nk_layout_row_end(ctx);
}

static void draw_trace(struct nk_context *ctx, const gw_t *snap, float height)
{
    int i;
    char t[200];
    heading(ctx, "Trace");
    static struct nk_scroll scroll;
    if (snap->log_serial != G.log_seen) {   /* follow new lines */
        int y = snap->log_n * 22 - (int)height + 24;
        scroll.y = (nk_uint)(y > 0 ? y : 0);
        G.log_seen = snap->log_serial;
    }
    nk_layout_row_dynamic(ctx, height, 1);
    if (nk_group_scrolled_begin(ctx, &scroll, "trace", NK_WINDOW_BORDER)) {
        nk_style_push_font(ctx, &G.f_small->handle);
        for (i = 0; i < snap->log_n; i++) {
            const char *line = snap->log[(snap->log_head + i) % GW_LOG];
            struct nk_color c = C_MUTED;
            if (strstr(line, " TX ") != NULL) c = C_TEAL;
            else if (strstr(line, " RX ") != NULL) c = nk_rgb(37, 99, 235);
            else if (strstr(line, "failed") || strstr(line, "Cannot") || strstr(line, "stopped") || strstr(line, "timeout")) c = C_AMBER;
            nk_layout_row_dynamic(ctx, 16, 1);
            nk_label_colored(ctx, line, NK_TEXT_LEFT, c);
        }
        nk_style_pop_font(ctx);
        nk_group_scrolled_end(ctx);
    }
    nk_layout_row_begin(ctx, NK_DYNAMIC, 28, 4);
    nk_layout_row_push(ctx, 0.40f);
    nk_edit_string_zero_terminated(ctx, NK_EDIT_FIELD, G.raw_hex, sizeof(G.raw_hex), nk_filter_default);
    nk_layout_row_push(ctx, 0.24f);
    if (nk_button_label(ctx, "Send + CRC/LRC")) {
        gw_cmd_t c; memset(&c, 0, sizeof(c)); c.kind = GW_RAW; c.flag = 1;
        (void)snprintf(c.text, sizeof(c.text), "%s", G.raw_hex); gw_post(&G.w, &c);
    }
    nk_layout_row_push(ctx, 0.20f);
    if (nk_button_label(ctx, "Send as is")) {
        gw_cmd_t c; memset(&c, 0, sizeof(c)); c.kind = GW_RAW; c.flag = 0;
        (void)snprintf(c.text, sizeof(c.text), "%s", G.raw_hex); gw_post(&G.w, &c);
    }
    nk_layout_row_push(ctx, 0.14f);
    if (nk_button_label(ctx, "Clear")) {
        bs_plat_mutex_lock(G.w.mx);
        G.w.log_n = 0; G.w.log_head = 0;
        bs_plat_mutex_unlock(G.w.mx);
    }
    nk_layout_row_end(ctx);
    nk_layout_row_dynamic(ctx, 18, 1);
    (void)snprintf(t, sizeof(t), "requests %lu | replies %lu | timeouts %lu | CRC/LRC %lu | exceptions %lu | retries %lu | %lu ms (max %lu)",
                   (unsigned long)snap->stats.requests, (unsigned long)snap->stats.replies, (unsigned long)snap->stats.timeouts,
                   (unsigned long)snap->stats.crc_errors, (unsigned long)snap->stats.exceptions, (unsigned long)snap->stats.retries,
                   (unsigned long)snap->stats.rtt_last_ms, (unsigned long)snap->stats.rtt_max_ms);
    small_label(ctx, t, C_MUTED);
}

static void draw_device(struct nk_context *ctx, float w, float h)
{
    static gw_t snap;      /* one copy per frame; static because it is large */
    const bs_protocol_desc_t *p = bs_cat_protocol(G.cur.protocol);
    const bs_medium_desc_t *m = bs_cat_medium(G.cur.medium);
    int is_tcp = strcmp(G.cur.protocol, "modbus-tcp") == 0;
    char t[400];
    float colh;

    bs_plat_mutex_lock(G.w.mx);
    memcpy(&snap, &G.w, sizeof(snap));
    bs_plat_mutex_unlock(G.w.mx);
    G.poll_on = snap.polling;      /* the worker stops polling when the link drops */

    /* header */
    nk_layout_row_begin(ctx, NK_STATIC, 36, 5);
    nk_layout_row_push(ctx, w - 560 > 200 ? w - 560 : 200);
    nk_style_push_font(ctx, &G.f_title->handle);
    nk_label(ctx, G.cur.name, NK_TEXT_LEFT);
    nk_style_pop_font(ctx);
    nk_layout_row_push(ctx, 120);
    nk_label_colored(ctx, snap.connected ? "Connected" : "Disconnected", NK_TEXT_CENTERED, snap.connected ? C_GREEN : C_RED);
    nk_layout_row_push(ctx, 120);
    if (snap.connected) { if (nk_button_label(ctx, "Disconnect")) gw_simple(&G.w, GW_DISCONNECT); }
    else if (primary_button(ctx, "Connect")) { (void)dut_from_fields(); gw_set_dut(&G.w, &G.cur); gw_connect(&G.w, &G.cur); }
    nk_layout_row_push(ctx, 140);
    if (G.dirty ? primary_button(ctx, "Save changes") : nk_button_label(ctx, "Save")) save_device();
    nk_layout_row_push(ctx, 120);
    if (nk_button_label(ctx, "Delete")) G.confirm_delete = 1;
    nk_layout_row_end(ctx);

    nk_layout_row_dynamic(ctx, 20, 1);
    (void)snprintf(t, sizeof(t), "%s  -  %s  -  %s  -  unit %u", p ? p->name : G.cur.protocol, m ? m->name : G.cur.medium,
                   is_tcp ? G.cur.host : (bs_dut_port(&G.cur, G.os)[0] ? bs_dut_port(&G.cur, G.os) : "no port for this computer"),
                   (unsigned)G.cur.unit_id);
    nk_label_colored(ctx, t, NK_TEXT_LEFT, C_MUTED);
    nk_layout_row_dynamic(ctx, 20, 1);
    nk_label_colored(ctx, G.note[0] ? G.note : snap.status, NK_TEXT_LEFT,
                     (!G.note[0] && snap.status_is_error) ? C_AMBER : C_TEAL);
    if (G.confirm_delete) {
        nk_layout_row_begin(ctx, NK_STATIC, 30, 3);
        nk_layout_row_push(ctx, 360);
        nk_label_colored(ctx, "Delete this device's file? This cannot be undone.", NK_TEXT_LEFT, C_RED);
        nk_layout_row_push(ctx, 130);
        if (nk_button_label(ctx, "Yes, delete")) {
            gw_simple(&G.w, GW_DISCONNECT);
            (void)bs_plat_remove_file(G.paths[G.sel]);
            G.sel = -1;
            reload_devices(NULL);
            G.view = V_HOME;
            G.confirm_delete = 0;
            nk_layout_row_end(ctx);
            return;
        }
        nk_layout_row_push(ctx, 100);
        if (nk_button_label(ctx, "Cancel")) G.confirm_delete = 0;
        nk_layout_row_end(ctx);
    }
    if (G.note[0] && G.note[0] != ' ') { /* the note stays until the next action */ }

    /* registers | settings */
    colh = h - 130.0f - 262.0f - (G.confirm_delete ? 36.0f : 0.0f);
    if (colh < 300.0f) colh = 300.0f;
    nk_layout_row_begin(ctx, NK_DYNAMIC, colh, 2);
    nk_layout_row_push(ctx, 0.60f);
    if (nk_group_begin(ctx, "regs", NK_WINDOW_BORDER)) { draw_registers(ctx, &snap); nk_group_end(ctx); }
    nk_layout_row_push(ctx, 0.40f);
    if (nk_group_begin(ctx, "settings", NK_WINDOW_BORDER)) { draw_settings(ctx); nk_group_end(ctx); }
    nk_layout_row_end(ctx);

    /* trend | trace */
    nk_layout_row_begin(ctx, NK_DYNAMIC, 252, 2);
    nk_layout_row_push(ctx, 0.42f);
    if (nk_group_begin(ctx, "trendbox", NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) { draw_trend(ctx, &snap); nk_group_end(ctx); }
    nk_layout_row_push(ctx, 0.58f);
    if (nk_group_begin(ctx, "tracebox", NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR)) { draw_trace(ctx, &snap, 128); nk_group_end(ctx); }
    nk_layout_row_end(ctx);
}

/* ============================================================== sokol */

static void init(void)
{
    sg_setup(&(sg_desc){ .environment = sglue_environment(), .logger.func = slog_func });
    G.dpi = sapp_dpi_scale();
    snk_setup(&(snk_desc_t){ .dpi_scale = G.dpi, .no_default_font = true, .logger.func = slog_func });
    setup_fonts();
    G.os = bs_plat_os_id();
    (void)bs_plat_devices_dir(G.devices_dir, sizeof(G.devices_dir));
    {
        char *slash;
        (void)snprintf(G.prefs_path, sizeof(G.prefs_path), "%s", G.devices_dir);
        slash = strrchr(G.prefs_path, bs_plat_path_sep());
        if (slash != NULL) *slash = '\0';
        (void)snprintf(G.prefs_path + strlen(G.prefs_path), sizeof(G.prefs_path) - strlen(G.prefs_path), "%csettings.json",
                       bs_plat_path_sep());
    }
    prefs_load();
    G.duts = (bs_dut_t *)calloc(MAX_DEVICES, sizeof(bs_dut_t));
    G.sel = -1;
    G.sel_reg = -1;
    G.poll_ms = 1000;
    (void)snprintf(G.add_scale, sizeof(G.add_scale), "1");
    reload_devices(NULL);
    refresh_ports();
    G.view = V_HOME;
    G.upd.mx = bs_plat_mutex_new();
    bs_upd_plat_cleanup();
    if (gw_start(&G.w) != BS_OK) (void)snprintf(G.note, sizeof(G.note), "Could not start the bus thread.");
}

static void frame(void)
{
    struct nk_context *ctx = snk_new_frame();
    float W = sapp_widthf() / G.dpi, H = sapp_heightf() / G.dpi;
    int quit;
    if (!G.styled) {
        apply_style(ctx);
        nk_style_set_font(ctx, &G.f_reg->handle);
        G.styled = 1;
    }
    if (!G.upd_checked_at_start && sapp_frame_count() > 30) {
        G.upd_checked_at_start = 1;
        if (G.check_at_start) start_check();
    }
    if (nk_begin(ctx, "Bussola", nk_rect(0, 0, W, H), NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_BACKGROUND)) {
        nk_layout_row_begin(ctx, NK_STATIC, H - 18, 2);
        nk_layout_row_push(ctx, SIDE_W);
        draw_sidebar(ctx, H - 18);
        nk_layout_row_push(ctx, W - SIDE_W - 30);
        if (nk_group_begin(ctx, "main", 0)) {
            switch (G.view) {
            case V_DEVICE: if (G.sel >= 0) draw_device(ctx, W - SIDE_W - 50, H - 18); else draw_home(ctx); break;
            case V_NEW: draw_new(ctx); break;
            case V_PORTS: draw_ports(ctx); break;
            case V_UPDATE: draw_update(ctx); break;
            default: draw_home(ctx); break;
            }
            nk_group_end(ctx);
        }
        nk_layout_row_end(ctx);
    }
    nk_end(ctx);

    sg_begin_pass(&(sg_pass){ .action = { .colors[0] = { .load_action = SG_LOADACTION_CLEAR,
                                                         .clear_value = { 0.953f, 0.961f, 0.969f, 1.0f } } },
                              .swapchain = sglue_swapchain() });
    snk_render(sapp_width(), sapp_height());
    sg_end_pass();
    sg_commit();

    bs_plat_mutex_lock(G.upd.mx);
    quit = G.upd.quit_now;
    bs_plat_mutex_unlock(G.upd.mx);
    if (quit) sapp_request_quit();
}

static void event(const sapp_event *ev) { (void)snk_handle_event(ev); }

static void cleanup(void)
{
    gw_simple(&G.w, GW_QUIT);
    bs_plat_sleep_ms(50u);
    /* Our fonts live in our own atlas (G.atlas), so free that one.
     * snk_shutdown() is not called: with no_default_font it clears
     * sokol_nuklear's own atlas, which was never initialised, and Nuklear
     * stops on an assertion. The process is ending; the system frees the
     * rest of sokol_nuklear's memory and GPU objects with it. */
    nk_font_atlas_clear(&G.atlas);
    sg_shutdown();
}

sapp_desc sokol_main(int argc, char *argv[])
{
    (void)argc; (void)argv;
    return (sapp_desc){
        .init_cb = init, .frame_cb = frame, .cleanup_cb = cleanup, .event_cb = event,
        .width = 1360, .height = 860,
        .window_title = "Bussola " BUSSOLA_VERSION,
        .high_dpi = true,
        .enable_clipboard = true,
        .clipboard_size = 4096,
        .icon = { .images = { { .width = 16, .height = 16, .pixels = SAPP_RANGE(bs_icon_16) },
                              { .width = 32, .height = 32, .pixels = SAPP_RANGE(bs_icon_32) },
                              { .width = 64, .height = 64, .pixels = SAPP_RANGE(bs_icon_64) } } },
        .logger.func = slog_func,
    };
}
