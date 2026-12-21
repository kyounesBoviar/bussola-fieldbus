/* wizard.c - new device under test, ports list, identification.
 * The steps follow the interface prototype: family, protocol, medium (with
 * its drawing and limits), port, parameters, name. Every list comes from
 * the catalog or from discovery/, never from this file. */
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void step(int n, const char *what)
{
    printf("\n");
    ui_rule('-');
    printf(" New device under test - step %d of 6: %s\n", n, what);
    ui_rule('-');
}

static int pick_port(const bs_dut_t *d, int tcp, char *out, size_t cap)
{
    bs_port_list_t pl;
    int i, n, idx[BS_MAX_PORTS], k = 0;
    char line[256];
    n = bs_disc_list_ports(&pl, tcp);
    for (i = 0; i < n; i++) {
        bs_port_info_t *p = &pl.ports[i];
        if ((tcp && p->kind != BS_PORT_NETWORK) || (!tcp && p->kind != BS_PORT_SERIAL)) continue;
        idx[k++] = i;
        printf("  %2d  %-28s %s\n", k, p->path, p->usable ? "" : "(not usable now)");
        printf("      %s%s%s\n", p->label, p->detail[0] ? " - " : "", p->detail);
        if (!p->usable && p->hint[0]) printf("      %s\n", p->hint);
    }
    if (tcp) {
        if (k > 0) printf("  These are this computer's interfaces; enter the address of the DEVICE.\n");
        ui_ask("Device address (IP or host name)", d->host[0] ? d->host : "192.168.1.10", out, cap);
        return 1;
    }
    if (k == 0) {
        printf("  No serial port found. Plug the adapter in and type 'r' to rescan,\n"
               "  or type the port name yourself.\n");
    }
    for (;;) {
        printf("  Port number, its name, or r to rescan: ");
        fflush(stdout);
        if (!ui_read_line(NULL, line, sizeof(line))) return 0;
        if (strcmp(line, "r") == 0) return pick_port(d, tcp, out, cap);
        if (line[0] == '\0' && bs_dut_port(d, bs_plat_os_id())[0] != '\0') {
            snprintf(out, cap, "%s", bs_dut_port(d, bs_plat_os_id()));
            return 1;
        }
        if (line[0] >= '0' && line[0] <= '9' && strlen(line) <= 2u) {
            int v = atoi(line);
            if (v >= 1 && v <= k) {
                snprintf(out, cap, "%s", pl.ports[idx[v - 1]].path);
                return 1;
            }
            printf("  No port %d in the list.\n", v);
            continue;
        }
        if (line[0] != '\0') {
            snprintf(out, cap, "%s", line);
            return 1;
        }
    }
}

int wizard_new_device(ui_ctx_t *ctx, bs_dut_t *d)
{
    const bs_family_desc_t *fam[8];
    const bs_protocol_desc_t *pro[8];
    const bs_medium_desc_t *med[8];
    size_t nf, np, nm, i;
    int c, first_ok = -1, tcp;
    char buf[256], msg[160];

    step(1, "family");
    nf = bs_cat_families(fam, 8u);
    for (i = 0u; i < nf; i++) {
        printf("  %u  %-18s %s\n", (unsigned)(i + 1u), fam[i]->name, fam[i]->available ? "" : "(planned)");
        if (fam[i]->available && first_ok < 0) first_ok = (int)i;
    }
    for (;;) {
        c = ui_ask_choice(" Family", 1, (int)nf, first_ok + 1);
        if (c < 0) return 0;
        if (fam[c - 1]->available) break;
        printf("  %s is planned for a later version (%s).\n", fam[c - 1]->name, fam[c - 1]->note);
    }

    step(2, "protocol");
    np = bs_cat_protocols(fam[c - 1]->id, pro, 8u);
    for (i = 0u; i < np; i++) printf("  %u  %-14s %s\n", (unsigned)(i + 1u), pro[i]->name, pro[i]->source);
    c = ui_ask_choice(" Protocol", 1, (int)np, 1);
    if (c < 0) return 0;
    bs_dut_defaults(d, pro[c - 1]->id);
    tcp = (pro[c - 1]->link == BS_LINK_TCP);

    step(3, "medium and topology");
    nm = bs_cat_media(pro[c - 1], med, 8u);
    for (i = 0u; i < nm; i++) printf("  %u  %s\n", (unsigned)(i + 1u), med[i]->name);
    c = ui_ask_choice(" Medium", 1, (int)nm, tcp ? 1 : 3);
    if (c < 0) return 0;
    snprintf(d->medium, sizeof(d->medium), "%s", med[c - 1]->id);
    ui_print_medium(med[c - 1]);
    if (strcmp(d->medium, "rs485-2w") == 0) {
        printf("\n  Does your adapter receive its own transmission (echo)? Most do not.\n");
        ui_ask("Echo, 0 or 1", "0", buf, sizeof(buf));
        (void)settings_set(d, ctx->os, "echo", buf, msg, sizeof(msg));
    }

    step(4, tcp ? "device address" : "port");
    if (!pick_port(d, tcp, buf, sizeof(buf))) return 0;
    if (tcp) snprintf(d->host, sizeof(d->host), "%.120s", buf);
    else bs_dut_set_port(d, ctx->os, buf);

    step(5, "parameters (Enter keeps the value in brackets)");
    if (!tcp) {
        static const char *keys[] = { "baud", "parity", "stop" };
        char def[3][16];
        snprintf(def[0], 16, "%lu", (unsigned long)d->baud);
        snprintf(def[1], 16, "%c", d->parity);
        snprintf(def[2], 16, "%u", (unsigned)d->stop_bits);
        for (i = 0u; i < 3u; i++) {
            for (;;) {
                ui_ask(keys[i], def[i], buf, sizeof(buf));
                if (settings_set(d, ctx->os, keys[i], buf, msg, sizeof(msg)) == BS_OK) {
                    if (msg[0]) printf("  %s\n", msg);
                    break;
                }
                printf("  %s\n", msg);
            }
        }
    } else {
        char def[16];
        snprintf(def, sizeof(def), "%u", (unsigned)d->tcp_port);
        ui_ask("tcpport", def, buf, sizeof(buf));
        (void)settings_set(d, ctx->os, "tcpport", buf, msg, sizeof(msg));
    }
    {
        static const char *keys[] = { "unit", "timeout", "retries", "base", "order", "readfn", "maxregs" };
        static const char *help[] = {
            "unit (slave address 1-247; TCP direct: 255)",
            "timeout (ms)", "retries", "base (0 = PDU address, 1 = manual counts from 1)",
            "order (32-bit word order: ABCD CDAB BADC DCBA)", "readfn (3 holding, 4 input)",
            "maxregs (registers per request, the device may accept fewer than 125)"
        };
        for (i = 0u; i < 7u; i++) {
            char def[32];
            switch (i) {
            case 0: snprintf(def, sizeof(def), "%u", (unsigned)d->unit_id); break;
            case 1: snprintf(def, sizeof(def), "%lu", (unsigned long)d->timeout_ms); break;
            case 2: snprintf(def, sizeof(def), "%u", (unsigned)d->retries); break;
            case 3: snprintf(def, sizeof(def), "%u", (unsigned)d->address_base); break;
            case 4: snprintf(def, sizeof(def), "%s", bs_word_order_name(d->word_order)); break;
            case 5: snprintf(def, sizeof(def), "%u", (unsigned)d->read_function); break;
            default: snprintf(def, sizeof(def), "%u", (unsigned)d->max_regs); break;
            }
            for (;;) {
                ui_ask(help[i], def, buf, sizeof(buf));
                if (settings_set(d, ctx->os, keys[i], buf, msg, sizeof(msg)) == BS_OK) break;
                printf("  %s\n", msg);
            }
        }
    }

    step(6, "name");
    for (;;) {
        ui_ask("Name of this device under test", "Device under test", buf, sizeof(buf));
        if (buf[0] != '\0') break;
    }
    snprintf(d->name, sizeof(d->name), "%.60s", buf);
    return 1;
}

int screen_ports(int include_network)
{
    bs_port_list_t pl;
    int i, n = bs_disc_list_ports(&pl, include_network);
    printf("\n");
    ui_rule('-');
    printf(" Ports on this computer (%s)\n", bs_plat_os_id());
    ui_rule('-');
    if (n == 0) printf("  none found\n");
    for (i = 0; i < n; i++) {
        bs_port_info_t *p = &pl.ports[i];
        printf("  %-7s %-30s %s\n", p->kind == BS_PORT_SERIAL ? "serial" : "network", p->path,
               p->usable ? "usable" : "not usable");
        printf("          %s%s%s\n", p->label, p->detail[0] ? " - " : "", p->detail);
        if (!p->usable && p->hint[0]) printf("          %s\n", p->hint);
    }
    return n;
}

static int progress_print(void *user, const char *line)
{
    (void)user;
    printf("  %s\n", line);
    fflush(stdout);
    return bs_plat_key_pressed();
}

int screen_identify(ui_ctx_t *ctx, const char *port_in)
{
    char port[200], units_txt[64];
    uint8_t units[8];
    int nu = 0, i;
    bs_ident_report_t rep;
    char *tok;
    (void)ctx;
    if (port_in != NULL && port_in[0] != '\0') {
        snprintf(port, sizeof(port), "%s", port_in);
    } else {
        (void)screen_ports(0);
        ui_ask("Port to identify", "", port, sizeof(port));
        if (port[0] == '\0') return 0;
    }
    printf("\n  Identification sends read requests (FC03, register 0) on %s.\n", port);
    printf("  Use it only on a bus you are allowed to test. Press Enter to stop.\n");
    ui_ask("Unit addresses to try, separated by spaces", "1 2 247", units_txt, sizeof(units_txt));
    for (tok = strtok(units_txt, " ,"); tok != NULL && nu < 8; tok = strtok(NULL, " ,")) {
        int v = atoi(tok);
        if (v >= 1 && v <= 247) units[nu++] = (uint8_t)v;
    }
    if (nu == 0) return 0;
    (void)bs_disc_identify_serial(port, units, nu, 150u, &rep, progress_print, NULL);
    printf("\n  Tried %d combinations.\n", rep.tried);
    if (rep.n == 0) {
        printf("  Nothing answered. Check wiring (A/B, common ground, termination), power and the unit address.\n");
    }
    for (i = 0; i < rep.n; i++) {
        bs_ident_hit_t *h = &rep.hits[i];
        printf("  FOUND  %s  %lu %u%c%u  unit %u  %s\n", h->protocol, (unsigned long)h->baud,
               (unsigned)h->data_bits, h->parity, (unsigned)h->stop_bits, (unsigned)h->unit,
               h->result == BS_OK ? "(read ok)" : bs_strerror(h->result));
    }
    return rep.n;
}
