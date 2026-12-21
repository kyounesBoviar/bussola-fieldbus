/* catalog.h - what Bussola knows, as data.
 *
 * Interfaces never hard-code a list of families, protocols or media: they
 * ask the catalog and build their menus, topology drawings, limit tables and
 * parameter fields from the answer. Adding a protocol or a medium is one row
 * here plus its implementation; no interface changes. */
#ifndef BS_CATALOG_H
#define BS_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { BS_TOPO_P2P, BS_TOPO_BUS, BS_TOPO_FOUR_WIRE, BS_TOPO_STAR } bs_topology_t;
typedef enum { BS_LINK_SERIAL, BS_LINK_TCP } bs_link_kind_t;

typedef struct {
    const char *id;        /* "modbus" */
    const char *name;      /* "Modbus" */
    int available;         /* 0: planned, shown but not selectable */
    const char *note;      /* where it is documented */
} bs_family_desc_t;

typedef struct {
    const char *id;        /* "rs485-2w" */
    const char *name;      /* "RS-485 2-wire" */
    bs_link_kind_t link;
    bs_topology_t topology;
    const char *max_length;
    const char *max_nodes;
    const char *rate;
    const char *source;    /* standard and clause the limits come from */
    const char *drawing;   /* ASCII drawing, lines separated by '\n' */
} bs_medium_desc_t;

typedef struct {
    const char *id;        /* "modbus-rtu" */
    const char *name;      /* "Modbus RTU" */
    const char *family;    /* "modbus" */
    bs_link_kind_t link;
    const char *const *media; /* NULL-terminated list of medium ids */
    const char *source;
} bs_protocol_desc_t;

size_t bs_cat_families(const bs_family_desc_t **out, size_t max);
size_t bs_cat_protocols(const char *family, const bs_protocol_desc_t **out, size_t max);
size_t bs_cat_media(const bs_protocol_desc_t *p, const bs_medium_desc_t **out, size_t max);
const bs_family_desc_t *bs_cat_family(const char *id);
const bs_protocol_desc_t *bs_cat_protocol(const char *id);
const bs_medium_desc_t *bs_cat_medium(const char *id);

#ifdef __cplusplus
}
#endif
#endif
