/* sim_lib.h - a small Modbus server used only by the tests and the demo
 * simulator (macOS and Linux). It answers FC03, FC04, FC06 and FC16 on 100
 * holding registers, with exception 02 outside them. */
#ifndef SIM_LIB_H
#define SIM_LIB_H

#include <stdint.h>

/* Serves RTU (ascii = 0) or ASCII (ascii = 1) on an open file descriptor
 * until it closes. */
void sim_serve_serial(int fd, uint8_t unit, int ascii);
/* Serves Modbus TCP connections on a listening socket, one at a time. */
void sim_serve_tcp(int listen_fd, uint8_t unit, int max_connections);
/* Opens a pseudo-terminal; returns the master fd and writes the slave path. */
int sim_open_pty(char *slave_path, unsigned cap);

#endif
