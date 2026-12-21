/* enum_linux.c - serial ports and network interfaces on Linux.
 *
 * Serial ports come from /sys/class/tty: an entry with a "device" link is
 * backed by real hardware; legacy UART slots on the "platform" bus are
 * skipped, since most PCs declare 32 of them without hardware. The stable name under /dev/serial/by-id is shown as detail, since
 * it survives replugging (udev). Access is checked with access(R_OK|W_OK)
 * so the list says which ports this user may open and why not.
 * Network interfaces: getifaddrs(), IPv4 and IPv6, loopback skipped; a
 * single-pair Ethernet adapter (10BASE-T1L/T1S/T1M) appears here as any
 * other Ethernet interface. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../../common/platform/platform.h"

#include <arpa/inet.h>
#include <dirent.h>
#include <ifaddrs.h>
#include <limits.h>
#include <net/if.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

static void by_id_name(const char *devname, char *out, size_t cap)
{
    DIR *d = opendir("/dev/serial/by-id");
    struct dirent *e;
    out[0] = '\0';
    if (d == NULL) return;
    while ((e = readdir(d)) != NULL) {
        char link[512], target[PATH_MAX];
        if (e->d_name[0] == '.') continue;
        snprintf(link, sizeof(link), "/dev/serial/by-id/%.255s", e->d_name);
        if (realpath(link, target) != NULL) {
            const char *base = strrchr(target, '/');
            if (base != NULL && strcmp(base + 1, devname) == 0) {
                snprintf(out, cap, "%.190s", e->d_name);
                break;
            }
        }
    }
    closedir(d);
}

static void driver_name(const char *devname, char *out, size_t cap)
{
    char p[256], target[PATH_MAX];
    snprintf(p, sizeof(p), "/sys/class/tty/%.200s/device/driver", devname);
    out[0] = '\0';
    if (realpath(p, target) != NULL) {
        const char *base = strrchr(target, '/');
        snprintf(out, cap, "%.60s", base ? base + 1 : target);
    }
}

int bs_plat_enum_serial(bs_port_info_t *out, int max)
{
    DIR *d = opendir("/sys/class/tty");
    struct dirent *e;
    int n = 0;
    if (d == NULL) return 0;
    while ((e = readdir(d)) != NULL && n < max) {
        char p[256], drv[64], byid[200];
        struct stat st;
        bs_port_info_t *pi;
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof(p), "/sys/class/tty/%.200s/device", e->d_name);
        if (stat(p, &st) != 0) continue;           /* virtual terminal, not hardware */
        driver_name(e->d_name, drv, sizeof(drv));
        {
            /* Legacy UART slots that the platform declares but no hardware
             * backs sit on the "platform" bus (same rule as pyserial). */
            char sub[256], subt[PATH_MAX];
            snprintf(sub, sizeof(sub), "/sys/class/tty/%.200s/device/subsystem", e->d_name);
            if (realpath(sub, subt) != NULL) {
                const char *b = strrchr(subt, '/');
                if (b != NULL && strcmp(b + 1, "platform") == 0) continue;
            }
        }
        pi = &out[n++];
        memset(pi, 0, sizeof(*pi));
        pi->kind = BS_PORT_SERIAL;
        snprintf(pi->path, sizeof(pi->path), "/dev/%.150s", e->d_name);
        by_id_name(e->d_name, byid, sizeof(byid));
        snprintf(pi->label, sizeof(pi->label), "%.90s", e->d_name);
        snprintf(pi->detail, sizeof(pi->detail), "%.40s%s%.80s", drv[0] ? drv : "serial",
                 byid[0] ? ", " : "", byid);
        pi->usable = (access(pi->path, R_OK | W_OK) == 0);
        if (!pi->usable) {
            snprintf(pi->hint, sizeof(pi->hint), "no permission: add your user to the dialout group");
        }
    }
    closedir(d);
    return n;
}

/* Interfaces that are never a fieldbus link: tunnels, bridges, containers. */
static int is_virtual(const char *name)
{
    static const char *const prefix[] = { "docker", "veth", "br-", "virbr", "tun", "tap", "wg", "zt", "tailscale", "lxc", "cni", "flannel" };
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
