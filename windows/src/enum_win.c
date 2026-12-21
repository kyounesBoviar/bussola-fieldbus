/* enum_win.c - COM ports and network adapters on Windows.
 * COM ports: QueryDosDevice for COM1..COM255 (available since Windows XP;
 * the target name, e.g. \Device\Silabser0 or \Device\VCP0, tells the
 * driver). Network: GetAdaptersInfo (IPv4, since Windows 2000), which needs
 * iphlpapi.lib. Neither call needs administrator rights. */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>

#include "../../common/platform/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int bs_plat_enum_serial(bs_port_info_t *out, int max)
{
    int i, n = 0;
    char target[256];
    for (i = 1; i <= 255 && n < max; i++) {
        char name[16];
        snprintf(name, sizeof(name), "COM%d", i);
        if (QueryDosDeviceA(name, target, sizeof(target)) != 0) {
            bs_port_info_t *pi = &out[n++];
            HANDLE h;
            char dev[32];
            memset(pi, 0, sizeof(*pi));
            pi->kind = BS_PORT_SERIAL;
            snprintf(pi->path, sizeof(pi->path), "%s", name);
            snprintf(pi->label, sizeof(pi->label), "%s", name);
            snprintf(pi->detail, sizeof(pi->detail), "%s", target);
            /* A quick exclusive open tells if another program holds it. */
            snprintf(dev, sizeof(dev), "\\\\.\\%s", name);
            h = CreateFileA(dev, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                CloseHandle(h);
                pi->usable = 1;
            } else {
                pi->usable = 0;
                snprintf(pi->hint, sizeof(pi->hint), "in use by another program");
            }
        }
    }
    return n;
}

int bs_plat_enum_network(bs_port_info_t *out, int max)
{
    ULONG size = 0;
    IP_ADAPTER_INFO *info, *a;
    int n = 0;
    if (GetAdaptersInfo(NULL, &size) != ERROR_BUFFER_OVERFLOW || size == 0u) return 0;
    info = (IP_ADAPTER_INFO *)malloc(size);
    if (info == NULL) return 0;
    if (GetAdaptersInfo(info, &size) != NO_ERROR) { free(info); return 0; }
    for (a = info; a != NULL && n < max; a = a->Next) {
        bs_port_info_t *pi = &out[n++];
        memset(pi, 0, sizeof(*pi));
        pi->kind = BS_PORT_NETWORK;
        snprintf(pi->path, sizeof(pi->path), "%s", a->IpAddressList.IpAddress.String);
        snprintf(pi->label, sizeof(pi->label), "%.60s", a->Description);
        snprintf(pi->detail, sizeof(pi->detail), "local address");
        pi->usable = strcmp(a->IpAddressList.IpAddress.String, "0.0.0.0") != 0;
        if (!pi->usable) snprintf(pi->hint, sizeof(pi->hint), "no address: cable unplugged or no DHCP");
    }
    free(info);
    return n;
}
