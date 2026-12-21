/* ui.c - console helpers. */
#include "ui.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void ui_rule(char c)
{
    int i;
    for (i = 0; i < UI_WIDTH; i++) putchar(c);
    putchar('\n');
}

void ui_title(const char *left, const char *right)
{
    int pad = UI_WIDTH - 1 - (int)strlen(left) - (int)strlen(right);
    printf(" %s", left);
    while (pad-- > 0) putchar(' ');
    printf("%s\n", right);
}

int ui_read_line(const char *prompt, char *out, size_t cap)
{
    size_t n;
    if (prompt != NULL) {
        fputs(prompt, stdout);
        fflush(stdout);
    }
    if (fgets(out, (int)cap, stdin) == NULL) {
        out[0] = '\0';
        return 0;
    }
    n = strlen(out);
    while (n > 0u && (out[n - 1u] == '\n' || out[n - 1u] == '\r')) out[--n] = '\0';
    return 1;
}

void ui_ask(const char *prompt, const char *def, char *out, size_t cap)
{
    char line[256];
    printf("  %s [%s]: ", prompt, def);
    fflush(stdout);
    if (!ui_read_line(NULL, line, sizeof(line)) || line[0] == '\0') {
        snprintf(out, cap, "%s", def);
    } else {
        snprintf(out, cap, "%s", line);
    }
}

int ui_ask_choice(const char *prompt, int min, int max, int def)
{
    char line[64];
    for (;;) {
        long v;
        char *end;
        printf("%s [%d]: ", prompt, def);
        fflush(stdout);
        if (!ui_read_line(NULL, line, sizeof(line))) return -1;
        if (line[0] == '\0') return def;
        if (line[0] == 'q' || line[0] == 'b') return -1;
        v = strtol(line, &end, 10);
        if (*end == '\0' && v >= min && v <= max) return (int)v;
        printf("  Enter a number from %d to %d, or b to go back.\n", min, max);
    }
}

void ui_print_wrapped(const char *indent, const char *text)
{
    size_t col = 0u, il = strlen(indent);
    const char *p = text;
    fputs(indent, stdout);
    col = il;
    while (*p != '\0') {
        size_t w = strcspn(p, " ");
        if (col + w > (size_t)UI_WIDTH && col > il) {
            putchar('\n');
            fputs(indent, stdout);
            col = il;
        }
        fwrite(p, 1u, w, stdout);
        col += w;
        p += w;
        if (*p == ' ') { putchar(' '); col++; p++; }
    }
    putchar('\n');
}

void ui_print_field(const char *label, const char *text)
{
    const char *indent = "                    ";
    size_t col;
    const char *p = text;
    printf("  %-18s", label);
    col = 20u;
    while (*p != '\0') {
        size_t w = strcspn(p, " ");
        if (col + w > (size_t)UI_WIDTH && col > 20u) {
            putchar('\n');
            fputs(indent, stdout);
            col = 20u;
        }
        fwrite(p, 1u, w, stdout);
        col += w;
        p += w;
        if (*p == ' ') { putchar(' '); col++; p++; }
    }
    putchar('\n');
}

void ui_print_medium(const bs_medium_desc_t *m)
{
    printf("\n Topology: %s (reference drawing, not to scale)\n\n", m->name);
    printf("%s\n\n", m->drawing);
    ui_print_field("Maximum length", m->max_length);
    ui_print_field("Maximum nodes", m->max_nodes);
    ui_print_field("Rate, access", m->rate);
    ui_print_field("Source", m->source);
}
