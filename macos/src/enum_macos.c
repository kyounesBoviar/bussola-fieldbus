/* enum_macos.c - serial ports and network interfaces on macOS.
 * Serial: the call-out nodes /dev/cu.*. USB adapters appear as
 * cu.usbserial-*, cu.usbmodem*, cu.wchusbserial*, cu.SLAB_USBtoUART*.
 * Bluetooth, the debug console and the Wi-Fi debug port are listed as
 * not usable for a bus.
 * Reading /dev needs no permission and no framework, so this works from
 * Mac OS X 10.4 to current releases without IOKit. */
#include "../../common/platform/platform.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static int contains(const char *s, const char *sub) { return strstr(s, sub) != NULL; }

int bs_plat_enum_serial(bs_port_info_t *out, int max)
{
    DIR *d = opendir("/dev");
    struct dirent *e;
    int n = 0;
    if (d == NULL) return 0;
    while ((e = readdir(d)) != NULL && n < max) {
        bs_port_info_t *pi;
        if (strncmp(e->d_name, "cu.", 3) != 0) continue;
        pi = &out[n++];
        memset(pi, 0, sizeof(*pi));
        pi->kind = BS_PORT_SERIAL;
        snprintf(pi->path, sizeof(pi->path), "/dev/%.150s", e->d_name);
        snprintf(pi->label, sizeof(pi->label), "%.90s", e->d_name + 3);
        if (contains(e->d_name, "usbserial") || contains(e->d_name, "SLAB") || contains(e->d_name, "wchusb")) {
            snprintf(pi->detail, sizeof(pi->detail), "USB serial adapter");
        } else if (contains(e->d_name, "usbmodem")) {
            snprintf(pi->detail, sizeof(pi->detail), "USB CDC device (often a debugger or a board)");
        } else {
            snprintf(pi->detail, sizeof(pi->detail), "serial port");
        }
        pi->usable = 1;
        if (contains(e->d_name, "Bluetooth") || contains(e->d_name, "debug") || contains(e->d_name, "wlan")) {
            pi->usable = 0;
            snprintf(pi->hint, sizeof(pi->hint), "system port, not a fieldbus adapter");
        } else if (access(pi->path, R_OK | W_OK) != 0) {
            pi->usable = 0;
            snprintf(pi->hint, sizeof(pi->hint), "access refused: check Privacy & Security for the driver");
        }
    }
    closedir(d);
    return n;
}

/* Interfaces that are never a fieldbus link: tunnels, bridges, containers. */
static int is_virtual(const char *name)
{
    static const char *const prefix[] = { "utun", "awdl", "llw", "bridge", "ap", "gif", "stf", "anpi", "ipsec", "ppp", "vmenet" };
    size_t i;
    for (i = 0; i < sizeof(prefix) / sizeof(prefix[0]); i++) {
        if (strncmp(name, prefix[i], strlen(prefix[i])) == 0) return 1;
    }
    return 0;
}

int bs_plat_enum_network(bs_port_info_t *out, int max)
{
    struct ifaddrs *ifs = NULL, *a;
    int n = 0;
    if (getifaddrs(&ifs) != 0) return 0;
    for (a = ifs; a != NULL && n < max; a = a->ifa_next) {
        char addr[64] = "";
        bs_port_info_t *pi;
        /* Only what a Modbus TCP device can be reached through: IPv4 on a
         * physical or USB Ethernet / Wi-Fi interface. Loopback, VPN tunnels
         * and system links are left out, and so is IPv6, whose link-local
         * addresses would fill the list with entries nobody connects to. */
        if (a->ifa_addr == NULL || (a->ifa_flags & IFF_LOOPBACK) != 0u) continue;
        if (a->ifa_addr->sa_family != AF_INET) continue;
        if (is_virtual(a->ifa_name)) continue;
        inet_ntop(AF_INET, &((struct sockaddr_in *)(void *)a->ifa_addr)->sin_addr, addr, sizeof(addr));
        pi = &out[n++];
        memset(pi, 0, sizeof(*pi));
        pi->kind = BS_PORT_NETWORK;
        snprintf(pi->path, sizeof(pi->path), "%s", addr);
        snprintf(pi->label, sizeof(pi->label), "%s", a->ifa_name);
        snprintf(pi->detail, sizeof(pi->detail), "IPv4 address of this computer, link %s",
                 (a->ifa_flags & IFF_RUNNING) ? "up" : "down");
        pi->usable = (a->ifa_flags & IFF_RUNNING) ? 1 : 0;
        if (!pi->usable) snprintf(pi->hint, sizeof(pi->hint), "cable unplugged or interface down");
    }
    freeifaddrs(ifs);
    return n;
}
