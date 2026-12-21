/* ports.c - list of ports for the interfaces, sorted for stable display. */
#include "discovery.h"
#include "../core/util/bs_err.h"

#include <stdlib.h>
#include <string.h>

static int cmp_port(const void *a, const void *b)
{
    const bs_port_info_t *x = (const bs_port_info_t *)a;
    const bs_port_info_t *y = (const bs_port_info_t *)b;
    if (x->kind != y->kind) return x->kind - y->kind;
    return strcmp(x->path, y->path);
}

int bs_disc_list_ports(bs_port_list_t *pl, int include_network)
{
    int n;
    memset(pl, 0, sizeof(*pl));
    n = bs_plat_enum_serial(pl->ports, BS_MAX_PORTS);
    if (n < 0) n = 0;
    pl->n = n;
    if (include_network && pl->n < BS_MAX_PORTS) {
        int m = bs_plat_enum_network(pl->ports + pl->n, BS_MAX_PORTS - pl->n);
        if (m > 0) pl->n += m;
    }
    qsort(pl->ports, (size_t)pl->n, sizeof(pl->ports[0]), cmp_port);
    return pl->n;
}
