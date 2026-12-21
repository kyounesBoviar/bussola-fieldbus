/* json.h - a small JSON reader (RFC 8259 subset) for device files.
 * Device files can come from other people, so the reader treats them as
 * untrusted: size limit, depth limit, string length limit, no recursion
 * beyond the depth limit, every allocation checked. Numbers are doubles;
 * \uXXXX escapes outside ASCII are replaced by '?'. */
#ifndef BS_JSON_H
#define BS_JSON_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BS_JSON_MAX_BYTES 65536u
#define BS_JSON_MAX_DEPTH 8
#define BS_JSON_MAX_STRING 512u

typedef enum { BS_J_NULL, BS_J_BOOL, BS_J_NUM, BS_J_STR, BS_J_ARR, BS_J_OBJ } bs_jtype_t;

typedef struct bs_json bs_json_t;
struct bs_json {
    bs_jtype_t type;
    char *key;          /* member name when inside an object */
    char *str;
    double num;
    int boolean;
    bs_json_t *child;   /* first element or member */
    bs_json_t *next;
};

/* Parses text; returns NULL on any error and sets *errpos to the offset. */
bs_json_t *bs_json_parse(const char *text, size_t len, size_t *errpos);
void bs_json_free(bs_json_t *j);

const bs_json_t *bs_json_get(const bs_json_t *obj, const char *key);
const char *bs_json_str(const bs_json_t *obj, const char *key, const char *def);
double bs_json_num(const bs_json_t *obj, const char *key, double def);

/* Writer: escapes a string into out (with quotes). */
void bs_json_escape(const char *s, char *out, size_t cap);

#ifdef __cplusplus
}
#endif
#endif
