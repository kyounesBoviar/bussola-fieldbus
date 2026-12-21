/* sim_slave.c - a simulated Modbus device on a pseudo-terminal (macOS, Linux).
 * Run it, then point Bussola at the port it prints. Useful to try the
 * interface, saving and the console without hardware.
 *   sim_slave            RTU, unit 1
 *   sim_slave 2          RTU, unit 2
 *   sim_slave 2 ascii    ASCII, unit 2 */
#include "sim_lib.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    char path[128];
    int unit = (argc >= 2) ? atoi(argv[1]) : 1;
    int ascii = (argc >= 3 && strcmp(argv[2], "ascii") == 0);
    int fd = sim_open_pty(path, sizeof(path));
    if (fd < 0) {
        fprintf(stderr, "cannot open a pseudo-terminal\n");
        return 1;
    }
    printf("Simulated Modbus %s device, unit %d, on: %s\n", ascii ? "ASCII" : "RTU", unit, path);
    printf("Registers 0..99; 0 = unit, 51 = 8400, 60-61 = 1.0f, 90 = oscillating, 91 = counter. Ctrl+C to stop.\n");
    fflush(stdout);
    sim_serve_serial(fd, (uint8_t)unit, ascii);
    return 0;
}
