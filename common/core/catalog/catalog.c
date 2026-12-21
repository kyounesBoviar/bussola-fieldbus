/* catalog.c - families, protocols and media, with their limits and sources.
 * Every limit names the document it comes from; see report/ for the full
 * bibliography. Drawings are plain ASCII so that every console shows them
 * the same way, including old Windows consoles without UTF-8. */
#include "catalog.h"

#include <string.h>

static const bs_family_desc_t families[] = {
    { "modbus", "Modbus", 1, "families/modbus" },
    { "terminal", "Serial terminal", 0, "families/terminal (planned)" },
    { "monitor", "Bus monitor", 0, "families/monitor (planned)" },
    { "can", "CAN", 0, "families/can (planned)" }
};

static const char *const serial_media[] = { "rs232", "rs422", "rs485-2w", "rs485-4w", NULL };
static const char *const tcp_media[] = { "ethernet", "10base-t1l", "10base-t1s", "10base-t1m", NULL };

static const bs_protocol_desc_t protocols[] = {
    { "modbus-rtu", "Modbus RTU", "modbus", BS_LINK_SERIAL, serial_media,
      "Modbus over Serial Line V1.02, section 2.5.1" },
    { "modbus-ascii", "Modbus ASCII", "modbus", BS_LINK_SERIAL, serial_media,
      "Modbus over Serial Line V1.02, section 2.5.2" },
    { "modbus-tcp", "Modbus TCP", "modbus", BS_LINK_TCP, tcp_media,
      "Modbus Messaging on TCP/IP Implementation Guide V1.0b" }
};

static const bs_medium_desc_t media[] = {
    { "rs232", "RS-232", BS_LINK_SERIAL, BS_TOPO_P2P,
      "short cable (TIA-232-F value to be added from a primary source)",
      "2 (one master, one slave)", "-",
      "Modbus over Serial Line V1.02, section 3",
      "  [ Master ]------------------[ Device ]\n"
      "   PC + USB-RS-232      point to point" },
    { "rs422", "RS-422", BS_LINK_SERIAL, BS_TOPO_FOUR_WIRE,
      "1200 m (theoretical)", "1 driver, 10 receivers per pair", "10 Mb/s",
      "TI SLLA070D, Table 4",
      "  [ Master ]--+---------+---------+   pair 1: master -> slaves\n"
      "              |         |         |\n"
      "           [ID 1]    [ID 2]    [ID n]\n"
      "              |         |         |\n"
      "  [ Master ]--+---------+---------+   pair 2: slaves -> master" },
    { "rs485-2w", "RS-485 2-wire", BS_LINK_SERIAL, BS_TOPO_BUS,
      "1200 m at 100 kb/s; Modbus: 1000 m at 9600 Bd",
      "32 unit loads; 256 with 1/8-UL transceivers; 96 with 1/8 UL plus failsafe biasing",
      "up to 10 Mb/s; one driver at a time, the master polls",
      "TI SLLA272D sections 6, 8, 9; Modbus over Serial Line V1.02, section 3",
      "  [ Master ]    [ ID 1 ]    [ ID 2 ]    [ ID n ]\n"
      "      |            |           |           |      short stubs\n"
      "  RT==+============+===========+===========+==RT  trunk, daisy chain\n"
      "  RT = 120 Ohm at both ends only; biasing at one point" },
    { "rs485-4w", "RS-485 4-wire", BS_LINK_SERIAL, BS_TOPO_FOUR_WIRE,
      "1200 m at 100 kb/s", "32 unit loads per pair", "up to 10 Mb/s, full duplex",
      "TI SLLA272D section 3; Modbus over Serial Line V1.02, section 3",
      "  [ Master ]==+=========+=========+==RT   pair 1: master -> slaves\n"
      "              |         |         |\n"
      "           [ID 1]    [ID 2]    [ID n]\n"
      "              |         |         |\n"
      "  [ Master ]==+=========+=========+==RT   pair 2: slaves -> master" },
    { "ethernet", "Ethernet", BS_LINK_TCP, BS_TOPO_STAR,
      "per Ethernet physical layer in use", "switch ports", "per physical layer",
      "Modbus Messaging on TCP/IP Implementation Guide V1.0b, section 3",
      "  [ Master PC ]----[ switch ]----[ Device ]\n"
      "                       |\n"
      "                       +--------[ Gateway ]--RS-485--[ IDs ]" },
    { "10base-t1l", "10BASE-T1L", BS_LINK_TCP, BS_TOPO_P2P,
      "at least 1000 m", "2 (point to point)", "10 Mb/s each direction (PAM3, 7.5 MBd)",
      "IEEE Std 802.3cg-2019, Clause 146",
      "  [ Master PC + SPE adapter ]======single pair======[ Device ]\n"
      "                      up to 10 in-line connectors" },
    { "10base-t1s", "10BASE-T1S", BS_LINK_TCP, BS_TOPO_BUS,
      "at least 25 m multidrop; at least 15 m point to point",
      "at least 8 on a mixing segment", "10 Mb/s shared; PLCA gives each node its turn",
      "IEEE Std 802.3cg-2019, Clauses 147 and 148",
      "  [ Master ]   [ Node 1 ]   [ Node 2 ]   [ Node n ]\n"
      "      |            |            |            |      stubs up to 10 cm\n"
      "  T===+============+============+============+===T  mixing segment" },
    { "10base-t1m", "10BASE-T1M", BS_LINK_TCP, BS_TOPO_BUS,
      "at least 50 m", "at least 16", "10 Mb/s shared; PLCA, node IDs can be automatic",
      "IEEE Std 802.3da-2026, Clause 188",
      "  [ Master ]   [ Node 1 ]   [ Node 2 ]   [ Node n ]\n"
      "      |            |            |            |      Trunk Connection Interface\n"
      "  T===+============+============+============+===T  multidrop only" }
};

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))

size_t bs_cat_families(const bs_family_desc_t **out, size_t max)
{
    size_t i;
    for (i = 0u; i < COUNT(families) && i < max; i++) {
        out[i] = &families[i];
    }
    return i;
}

size_t bs_cat_protocols(const char *family, const bs_protocol_desc_t **out, size_t max)
{
    size_t i, n = 0u;
    for (i = 0u; i < COUNT(protocols) && n < max; i++) {
        if (strcmp(protocols[i].family, family) == 0) {
            out[n++] = &protocols[i];
        }
    }
    return n;
}

const bs_medium_desc_t *bs_cat_medium(const char *id)
{
    size_t i;
    for (i = 0u; i < COUNT(media); i++) {
        if (strcmp(media[i].id, id) == 0) {
            return &media[i];
        }
    }
    return NULL;
}

size_t bs_cat_media(const bs_protocol_desc_t *p, const bs_medium_desc_t **out, size_t max)
{
    size_t n = 0u;
    const char *const *m;
    for (m = p->media; *m != NULL && n < max; m++) {
        const bs_medium_desc_t *d = bs_cat_medium(*m);
        if (d != NULL) {
            out[n++] = d;
        }
    }
    return n;
}

const bs_family_desc_t *bs_cat_family(const char *id)
{
    size_t i;
    for (i = 0u; i < COUNT(families); i++) {
        if (strcmp(families[i].id, id) == 0) {
            return &families[i];
        }
    }
    return NULL;
}

const bs_protocol_desc_t *bs_cat_protocol(const char *id)
{
    size_t i;
    for (i = 0u; i < COUNT(protocols); i++) {
        if (strcmp(protocols[i].id, id) == 0) {
            return &protocols[i];
        }
    }
    return NULL;
}
