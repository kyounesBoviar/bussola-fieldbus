/* main.c - Bussola console: home screen with the saved devices under test
 * (the left bar of the prototype), and command-line options for scripts. */
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LISTED 64

typedef struct {
    char path[MAX_LISTED][600];
    bs_dut_t *dut;
    int n;
} listing_t;

static void collect(const char *path, void *user)
{
    listing_t *l = (listing_t *)user;
    if (l->n < MAX_LISTED) {
        snprintf(l->path[l->n], sizeof(l->path[0]), "%s", path);
        l->n++;
    }
}

static int cmp_path(const void *a, const void *b) { return strcmp((const char *)a, (const char *)b); }

static int load_listing(ui_ctx_t *ctx, listing_t *l)
{
    l->n = 0;
    (void)bs_plat_list_dir(ctx->devices_dir, ".json", collect, l);
    qsort(l->path, (size_t)l->n, sizeof(l->path[0]), cmp_path);
    return l->n;
}

static void home(ui_ctx_t *ctx, listing_t *l, bs_dut_t *duts, int *valid)
{
    const bs_family_desc_t *fam[8];
    size_t nf = bs_cat_families(fam, 8u), f;
    int i, shown = 0;
    char right[96];
    printf("\n");
    ui_rule('=');
    snprintf(right, sizeof(right), "%s %s", ctx->os, bs_plat_arch());
    ui_title(BUSSOLA_NAME " " BUSSOLA_VERSION " - bench tool for fieldbus devices", right);
    ui_title(ctx->os_version, "");
    ui_rule('=');
    {   /* the folder, with the home folder shortened to ~ so it fits 78 columns */
        const char *home = getenv("HOME");
        const char *d = ctx->devices_dir;
        size_t hl = (home != NULL) ? strlen(home) : 0u;
        printf(" Devices under test\n");
        if (hl > 0u && strncmp(d, home, hl) == 0 && (d[hl] == '/' || d[hl] == '\\')) {
            printf("   saved in ~%.70s\n", d + hl);
        } else {
            printf("   saved in %.66s\n", d);
        }
    }
    for (i = 0; i < l->n; i++) {
        char err[160];
        valid[i] = (bs_dut_load(&duts[i], l->path[i], err, sizeof(err)) == BS_OK);
    }
    for (f = 0u; f < nf; f++) {
        printf("\n   %s%s\n", fam[f]->name, fam[f]->available ? "" : "  (planned)");
        for (i = 0; i < l->n; i++) {
            const char *port;
            if (!valid[i] || strcmp(duts[i].family, fam[f]->id) != 0) continue;
            port = (strcmp(duts[i].protocol, "modbus-tcp") == 0) ? duts[i].host : bs_dut_port(&duts[i], ctx->os);
            printf("   %2d  %-20.20s %-11.11s %-9.9s %-16.16s id %u\n", i + 1, duts[i].name, duts[i].protocol,
                   duts[i].medium, port[0] ? port : "(no port here)", (unsigned)duts[i].unit_id);
            shown++;
        }
    }
    for (i = 0; i < l->n; i++) {
        if (!valid[i]) printf("   %2d  (unreadable file) %s\n", i + 1, l->path[i]);
    }
    if (l->n == 0) printf("\n   none yet: type n to describe your first device under test\n");
    (void)shown;
    printf("\n");
    ui_rule('-');
    printf(" <number> open  n new  p ports  i identify  d <number> delete  h help  q quit\n");
}

static void usage(void)
{
    printf("Usage: bussola [option]\n"
           "  (no option)          interactive console\n"
           "  --list-ports         list serial ports and network interfaces, then exit\n"
           "  --identify <port>    try Modbus serial settings on a port, then exit\n"
           "  --open <file.json>   open a device file directly\n"
           "  --devices-dir        print where devices under test are saved\n"
           "  --version            print the version\n"
           "Environment: BUSSOLA_HOME changes the folder for saved devices.\n");
}

int main(int argc, char **argv)
{
    ui_ctx_t ctx;
    static listing_t l;
    static bs_dut_t duts[MAX_LISTED];
    int valid[MAX_LISTED];
    char line[256];
    int rc;

    memset(&ctx, 0, sizeof(ctx));
    snprintf(ctx.os, sizeof(ctx.os), "%s", bs_plat_os_id());
    bs_plat_os_version(ctx.os_version, sizeof(ctx.os_version));
    setvbuf(stdout, NULL, _IOLBF, 0);

    if (argc >= 2 && strcmp(argv[1], "--version") == 0) {
        printf("%s %s (%s %s)\n", BUSSOLA_NAME, BUSSOLA_VERSION, ctx.os, bs_plat_arch());
        return 0;
    }
    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) { usage(); return 0; }
    if (argc >= 2 && strcmp(argv[1], "--list-ports") == 0) { (void)screen_ports(1); return 0; }

    rc = bs_plat_devices_dir(ctx.devices_dir, sizeof(ctx.devices_dir));
    if (rc != BS_OK) {
        fprintf(stderr, "Cannot create the devices folder %s: %s\n", ctx.devices_dir, bs_strerror(rc));
        return 1;
    }
    if (argc >= 2 && strcmp(argv[1], "--devices-dir") == 0) { printf("%s\n", ctx.devices_dir); return 0; }
    if (argc >= 3 && strcmp(argv[1], "--identify") == 0) { return screen_identify(&ctx, argv[2]) > 0 ? 0 : 2; }
    if (argc >= 3 && strcmp(argv[1], "--open") == 0) {
        char err[200];
        if (bs_dut_load(&duts[0], argv[2], err, sizeof(err)) != BS_OK) { fprintf(stderr, "%s\n", err); return 1; }
        return console_run(&ctx, &duts[0], argv[2]);
    }
    if (argc >= 2) { usage(); return 1; }

    for (;;) {
        load_listing(&ctx, &l);
        home(&ctx, &l, duts, valid);
        if (!ui_read_line("> ", line, sizeof(line))) break;
        if (line[0] == 'q') break;
        if (line[0] == 'h' || line[0] == '?') { usage(); continue; }
        if (line[0] == 'p') { (void)screen_ports(1); continue; }
        if (line[0] == 'i') { (void)screen_identify(&ctx, NULL); continue; }
        if (line[0] == 'n') {
            static bs_dut_t d;
            char path[700];
            if (wizard_new_device(&ctx, &d)) {
                rc = bs_dut_save(&d, ctx.devices_dir, path, sizeof(path));
                if (rc == BS_OK) printf("\n  Saved: %s\n", path);
                else printf("\n  ERROR saving: %s\n", bs_strerror(rc));
                (void)console_run(&ctx, &d, path);
            }
            continue;
        }
        if (line[0] == 'd') {
            int k = atoi(line + 1);
            char ans[16];
            if (k < 1 || k > l.n) { printf("  usage: d <number>\n"); continue; }
            printf("  Delete %s? This cannot be undone.\n", l.path[k - 1]);
            ui_ask("Type yes to delete", "no", ans, sizeof(ans));
            if (strcmp(ans, "yes") == 0) printf("  %s\n", bs_plat_remove_file(l.path[k - 1]) == BS_OK ? "deleted" : "could not delete");
            continue;
        }
        {
            int k = atoi(line);
            if (k >= 1 && k <= l.n && valid[k - 1]) {
                (void)console_run(&ctx, &duts[k - 1], l.path[k - 1]);
            } else if (line[0] != '\0') {
                printf("  Unknown choice. Type a number from the list, n, p, i, h or q.\n");
            }
        }
    }
    return 0;
}
