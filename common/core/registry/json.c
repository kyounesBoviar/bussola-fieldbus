/* json.c - see json.h. */
#include "json.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *p, *end, *start;
    int fail;
} parser_t;

static void skip_ws(parser_t *ps)
{
    while (ps->p < ps->end && (*ps->p == ' ' || *ps->p == '\t' || *ps->p == '\n' || *ps->p == '\r')) {
        ps->p++;
    }
}

static bs_json_t *node(bs_jtype_t t)
{
    bs_json_t *j = (bs_json_t *)calloc(1u, sizeof(*j));
    if (j != NULL) {
        j->type = t;
    }
    return j;
}

static char *parse_string(parser_t *ps)
{
    char buf[BS_JSON_MAX_STRING + 1u];
    size_t n = 0u;
    char *out;
    if (ps->p >= ps->end || *ps->p != '"') {
        ps->fail = 1;
        return NULL;
    }
    ps->p++;
    while (ps->p < ps->end && *ps->p != '"') {
        char c = *ps->p++;
        if ((unsigned char)c < 0x20u) {
            ps->fail = 1;
            return NULL;
        }
        if (c == '\\') {
            if (ps->p >= ps->end) { ps->fail = 1; return NULL; }
            c = *ps->p++;
            switch (c) {
            case '"': case '\\': case '/': break;
            case 'b': c = '\b'; break;
            case 'f': c = '\f'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            case 't': c = '\t'; break;
            case 'u': {
                unsigned v = 0u;
                int i;
                if (ps->end - ps->p < 4) { ps->fail = 1; return NULL; }
                for (i = 0; i < 4; i++) {
                    char h = *ps->p++;
                    v <<= 4;
                    if (h >= '0' && h <= '9') v |= (unsigned)(h - '0');
                    else if (h >= 'a' && h <= 'f') v |= (unsigned)(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') v |= (unsigned)(h - 'A' + 10);
                    else { ps->fail = 1; return NULL; }
                }
                c = (v < 0x80u && v >= 0x20u) ? (char)v : '?';
                break;
            }
            default: ps->fail = 1; return NULL;
            }
        }
        if (n >= BS_JSON_MAX_STRING) {
            ps->fail = 1;
            return NULL;
        }
        buf[n++] = c;
    }
    if (ps->p >= ps->end) {
        ps->fail = 1;
        return NULL;
    }
    ps->p++; /* closing quote */
    buf[n] = '\0';
    out = (char *)malloc(n + 1u);
    if (out == NULL) {
        ps->fail = 1;
        return NULL;
    }
    memcpy(out, buf, n + 1u);
    return out;
}

static bs_json_t *parse_value(parser_t *ps, int depth);

static bs_json_t *parse_container(parser_t *ps, int depth, int is_obj)
{
    bs_json_t *j = node(is_obj ? BS_J_OBJ : BS_J_ARR);
    bs_json_t **tail;
    if (j == NULL) { ps->fail = 1; return NULL; }
    tail = &j->child;
    ps->p++; /* '{' or '[' */
    skip_ws(ps);
    if (ps->p < ps->end && *ps->p == (is_obj ? '}' : ']')) {
        ps->p++;
        return j;
    }
    for (;;) {
        char *key = NULL;
        bs_json_t *v;
        skip_ws(ps);
        if (is_obj) {
            key = parse_string(ps);
            if (key == NULL) break;
            skip_ws(ps);
            if (ps->p >= ps->end || *ps->p != ':') { free(key); ps->fail = 1; break; }
            ps->p++;
        }
        v = parse_value(ps, depth + 1);
        if (v == NULL) { free(key); ps->fail = 1; break; }
        v->key = key;
        *tail = v;
        tail = &v->next;
        skip_ws(ps);
        if (ps->p < ps->end && *ps->p == ',') { ps->p++; continue; }
        if (ps->p < ps->end && *ps->p == (is_obj ? '}' : ']')) { ps->p++; return j; }
        ps->fail = 1;
        break;
    }
    bs_json_free(j);
    return NULL;
}

static bs_json_t *parse_value(parser_t *ps, int depth)
{
    bs_json_t *j;
    if (depth > BS_JSON_MAX_DEPTH) {
        ps->fail = 1;
        return NULL;
    }
    skip_ws(ps);
    if (ps->p >= ps->end) { ps->fail = 1; return NULL; }
    switch (*ps->p) {
    case '{': return parse_container(ps, depth, 1);
    case '[': return parse_container(ps, depth, 0);
    case '"':
        j = node(BS_J_STR);
        if (j == NULL) { ps->fail = 1; return NULL; }
        j->str = parse_string(ps);
        if (j->str == NULL) { free(j); return NULL; }
        return j;
    case 't':
    case 'f':
    case 'n': {
        const char *word = (*ps->p == 't') ? "true" : (*ps->p == 'f') ? "false" : "null";
        size_t wl = strlen(word);
        if ((size_t)(ps->end - ps->p) < wl || strncmp(ps->p, word, wl) != 0) { ps->fail = 1; return NULL; }
        ps->p += wl;
        j = node(word[0] == 'n' ? BS_J_NULL : BS_J_BOOL);
        if (j == NULL) { ps->fail = 1; return NULL; }
        j->boolean = (word[0] == 't');
        return j;
    }
    default: {
        char num[64];
        size_t n = 0u;
        char *endp = NULL;
        while (ps->p < ps->end && n < sizeof(num) - 1u &&
               (strchr("+-0123456789.eE", *ps->p) != NULL)) {
            num[n++] = *ps->p++;
        }
        num[n] = '\0';
        if (n == 0u) { ps->fail = 1; return NULL; }
        j = node(BS_J_NUM);
        if (j == NULL) { ps->fail = 1; return NULL; }
        j->num = strtod(num, &endp);
        if (endp == NULL || *endp != '\0') { free(j); ps->fail = 1; return NULL; }
        return j;
    }
    }
}

bs_json_t *bs_json_parse(const char *text, size_t len, size_t *errpos)
{
    parser_t ps;
    bs_json_t *j;
    if (text == NULL || len > BS_JSON_MAX_BYTES) {
        if (errpos != NULL) *errpos = 0u;
        return NULL;
    }
    ps.p = text; ps.start = text; ps.end = text + len; ps.fail = 0;
    j = parse_value(&ps, 0);
    skip_ws(&ps);
    if (j != NULL && (ps.fail || ps.p != ps.end)) {
        bs_json_free(j);
        j = NULL;
    }
    if (j == NULL && errpos != NULL) {
        *errpos = (size_t)(ps.p - ps.start);
    }
    return j;
}

void bs_json_free(bs_json_t *j)
{
    while (j != NULL) {
        bs_json_t *next = j->next;
        bs_json_free(j->child);
        free(j->key);
        free(j->str);
        free(j);
        j = next;
    }
}

const bs_json_t *bs_json_get(const bs_json_t *obj, const char *key)
{
    const bs_json_t *c;
    if (obj == NULL || obj->type != BS_J_OBJ) return NULL;
    for (c = obj->child; c != NULL; c = c->next) {
        if (c->key != NULL && strcmp(c->key, key) == 0) return c;
    }
    return NULL;
}

const char *bs_json_str(const bs_json_t *obj, const char *key, const char *def)
{
    const bs_json_t *v = bs_json_get(obj, key);
    return (v != NULL && v->type == BS_J_STR) ? v->str : def;
}

double bs_json_num(const bs_json_t *obj, const char *key, double def)
{
    const bs_json_t *v = bs_json_get(obj, key);
    return (v != NULL && v->type == BS_J_NUM) ? v->num : def;
}

void bs_json_escape(const char *s, char *out, size_t cap)
{
    size_t k = 0u;
    if (cap < 3u) { if (cap) out[0] = '\0'; return; }
    out[k++] = '"';
    for (; *s != '\0' && k + 7u < cap; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { out[k++] = '\\'; out[k++] = (char)c; }
        else if (c == '\n') { out[k++] = '\\'; out[k++] = 'n'; }
        else if (c == '\t') { out[k++] = '\\'; out[k++] = 't'; }
        else if (c < 0x20u) { k += (size_t)sprintf(out + k, "\\u%04x", c); }
        else { out[k++] = (char)c; }
    }
    out[k++] = '"';
    out[k] = '\0';
}
