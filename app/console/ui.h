/* ui.h - console helpers shared by the screens.
 * Output is plain ASCII, 80 columns, no colour codes: the console looks
 * the same in macOS Terminal, Linux terminals and the Windows console,
 * old versions included. */
#ifndef BS_UI_H
#define BS_UI_H

#include <stddef.h>

#include "../../common/include/bussola.h"

#define UI_WIDTH 78

void ui_rule(char c);
void ui_title(const char *left, const char *right);
/* Reads one line without the newline; returns 0 at end of input. */
int ui_read_line(const char *prompt, char *out, size_t cap);
/* Asks with a default shown in brackets; empty answer keeps the default. */
void ui_ask(const char *prompt, const char *def, char *out, size_t cap);
int ui_ask_choice(const char *prompt, int min, int max, int def);
void ui_print_wrapped(const char *indent, const char *text);
void ui_print_field(const char *label, const char *text);
void ui_print_medium(const bs_medium_desc_t *m);

/* Shared state of the program. */
typedef struct {
    char devices_dir[512];
    char os[16];
    char os_version[64];
} ui_ctx_t;

int console_run(ui_ctx_t *ctx, bs_dut_t *dut, const char *path);
int wizard_new_device(ui_ctx_t *ctx, bs_dut_t *out);
int screen_ports(int include_network);
int screen_identify(ui_ctx_t *ctx, const char *port);
int settings_set(bs_dut_t *d, const char *os, const char *key, const char *value, char *msg, size_t cap);
void settings_show(const bs_dut_t *d, const char *os);

#endif
