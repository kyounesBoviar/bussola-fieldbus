/* test_e2e.c - end-to-end tests against the simulator (macOS, Linux):
 * RTU and ASCII on a pseudo-terminal, Modbus TCP on 127.0.0.1, retries and
 * timeouts, exceptions, identification, and saving/loading a device. */
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "../include/bussola.h"
#include "sim_lib.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static int failures = 0, checks = 0;
#define CHECK(cond, what) do { checks++; if (!(cond)) { failures++; printf("FAIL %s (line %d)\n", what, __LINE__); } else { printf("ok   %s\n", what); } } while (0)

static pid_t start_serial_sim(char *path, unsigned cap, uint8_t unit, int ascii)
{
    int fd = sim_open_pty(path, cap);
    pid_t pid;
    if (fd < 0) return -1;
    pid = fork();
    if (pid == 0) {
        sim_serve_serial(fd, unit, ascii);
        _exit(0);
    }
    close(fd);
    return pid;
}

static void serial_tests(const char *protocol, int ascii)
{
    char path[128], err[200], what[96];
    pid_t pid = start_serial_sim(path, sizeof(path), 2u, ascii);
    bs_serial_cfg_t cfg;
    bs_link_t link;
    bs_session_t s;
    bs_mb_t m;
    uint16_t v[8], w[3] = { 11u, 22u, 33u };
    int rc;
    memset(&cfg, 0, sizeof(cfg));
    cfg.baud = 9600u; cfg.parity = 'E'; cfg.stop_bits = 1u; cfg.data_bits = ascii ? 7u : 8u;
    rc = bs_link_open_serial(&link, path, &cfg, err, sizeof(err));
    snprintf(what, sizeof(what), "%s: open pseudo-terminal %.40s", protocol, path);
    CHECK(rc == BS_OK, what);
    if (rc != BS_OK) { printf("     %s\n", err); kill(pid, SIGTERM); return; }
    {
        bs_link_t second;
        snprintf(what, sizeof(what), "%s: second open of the same port refused", protocol);
        CHECK(bs_link_open_serial(&second, path, &cfg, err, sizeof(err)) == BS_E_BUSY, what);
    }
    bs_session_init(&s, &link);
    s.timeout_ms = 500u;
    (void)bs_mb_init(&m, &s, protocol);
    rc = bs_mb_read_regs(&m, 2u, 3u, 0u, 4u, v);
    snprintf(what, sizeof(what), "%s: FC03 read 4 registers", protocol);
    CHECK(rc == BS_OK && v[0] == 2u && v[1] == 10u && v[3] == 30u, what);
    rc = bs_mb_read_regs(&m, 2u, 4u, 51u, 1u, v);
    snprintf(what, sizeof(what), "%s: FC04 read register 51 = 8400", protocol);
    CHECK(rc == BS_OK && v[0] == 8400u, what);
    rc = bs_mb_write_single(&m, 2u, 10u, 1234u);
    snprintf(what, sizeof(what), "%s: FC06 write", protocol);
    CHECK(rc == BS_OK, what);
    rc = bs_mb_write_multiple(&m, 2u, 20u, 3u, w);
    snprintf(what, sizeof(what), "%s: FC16 write 3", protocol);
    CHECK(rc == BS_OK, what);
    rc = bs_mb_read_regs(&m, 2u, 3u, 20u, 3u, v);
    snprintf(what, sizeof(what), "%s: read back FC16 values", protocol);
    CHECK(rc == BS_OK && v[0] == 11u && v[2] == 33u, what);
    rc = bs_mb_read_regs(&m, 2u, 3u, 99u, 4u, v);
    snprintf(what, sizeof(what), "%s: exception 02 outside the map", protocol);
    CHECK(rc == BS_E_EXCEPTION_BASE - 2, what);
    s.timeout_ms = 100u;
    s.retries = 1u;
    rc = bs_mb_read_regs(&m, 9u, 3u, 0u, 1u, v);
    snprintf(what, sizeof(what), "%s: wrong unit times out after one retry", protocol);
    CHECK(rc == BS_E_TIMEOUT && s.stats.retries >= 1u && s.stats.timeouts >= 1u, what);
    snprintf(what, sizeof(what), "%s: statistics count requests and replies", protocol);
    CHECK(s.stats.requests >= 6u && s.stats.replies >= 6u && s.stats.exceptions == 1u, what);
    if (!ascii) {
        const uint8_t raw[] = { 0x02, 0x03, 0x00, 0x00, 0x00, 0x01 };
        s.timeout_ms = 500u;
        rc = bs_mb_send_raw(&m, raw, sizeof(raw), 1);
        CHECK(rc == BS_OK && s.rx_len == 7u && s.rx[0] == 0x02u, "modbus-rtu: raw frame with CRC added");
    }
    bs_link_close(&link);
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
}

static void tcp_tests(void)
{
    int lfd = socket(AF_INET, SOCK_STREAM, 0), one = 1;
    struct sockaddr_in a;
    socklen_t al = sizeof(a);
    pid_t pid;
    bs_link_t link;
    bs_session_t s;
    bs_mb_t m;
    uint16_t v[4];
    char err[200];
    int rc;
    (void)setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
    memset(&a, 0, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = 0;
    if (bind(lfd, (struct sockaddr *)&a, sizeof(a)) != 0 || listen(lfd, 1) != 0) {
        CHECK(0, "modbus-tcp: listen on 127.0.0.1");
        return;
    }
    (void)getsockname(lfd, (struct sockaddr *)&a, &al);
    pid = fork();
    if (pid == 0) { sim_serve_tcp(lfd, 1u, 1); _exit(0); }
    close(lfd);
    rc = bs_link_open_tcp(&link, "127.0.0.1", ntohs(a.sin_port), 1000u, err, sizeof(err));
    CHECK(rc == BS_OK, "modbus-tcp: connect to 127.0.0.1");
    if (rc != BS_OK) { kill(pid, SIGTERM); return; }
    bs_session_init(&s, &link);
    (void)bs_mb_init(&m, &s, "modbus-tcp");
    rc = bs_mb_read_regs(&m, 255u, 3u, 0u, 4u, v);
    CHECK(rc == BS_OK && v[2] == 20u, "modbus-tcp: FC03 unit 255");
    rc = bs_mb_read_regs(&m, 1u, 3u, 60u, 2u, v);
    CHECK(rc == BS_OK && v[0] == 0x3F80u, "modbus-tcp: FC03 unit 1, transaction id matched");
    rc = bs_mb_write_single(&m, 1u, 5u, 77u);
    CHECK(rc == BS_OK, "modbus-tcp: FC06 write");
    bs_link_close(&link);
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
}

static void identify_test(void)
{
    char path[128];
    pid_t pid = start_serial_sim(path, sizeof(path), 7u, 0);
    const uint8_t units[] = { 1u, 7u };
    bs_ident_report_t rep;
    int rc = bs_disc_identify_serial(path, units, 2, 150u, &rep, NULL, NULL);
    CHECK(rc == BS_OK && rep.n == 1 && rep.hits[0].unit == 7u, "identification finds unit 7");
    kill(pid, SIGTERM);
    waitpid(pid, NULL, 0);
}

typedef struct { int n; char last[600]; } seen_t;
static void seen(const char *p, void *u) { seen_t *s = (seen_t *)u; s->n++; snprintf(s->last, sizeof(s->last), "%s", p); }

static void registry_test(void)
{
    char tmpl[] = "/tmp/bussola-test-XXXXXX", dir[600], path[700], err[200];
    bs_dut_t d, e;
    seen_t sn;
    struct stat st;
    char *home = mkdtemp(tmpl);
    CHECK(home != NULL, "temporary BUSSOLA_HOME");
    if (home == NULL) return;
    setenv("BUSSOLA_HOME", home, 1);
    CHECK(bs_plat_devices_dir(dir, sizeof(dir)) == BS_OK, "devices folder created");
    CHECK(stat(dir, &st) == 0 && (st.st_mode & 0777) == 0700, "devices folder is private (0700)");
    bs_dut_defaults(&d, "modbus-rtu");
    snprintf(d.name, sizeof(d.name), "Bench board A");
    bs_dut_set_port(&d, bs_plat_os_id(), "/dev/ttyUSB0");
    d.unit_id = 2u;
    CHECK(bs_dut_save(&d, dir, path, sizeof(path)) == BS_OK, "save device under test");
    CHECK(stat(path, &st) == 0 && (st.st_mode & 0777) == 0600, "device file is private (0600)");
    CHECK(bs_dut_load(&e, path, err, sizeof(err)) == BS_OK && e.unit_id == 2u, "load it back");
    CHECK(strcmp(e.saved_os, bs_plat_os_id()) == 0 && e.saved_time[0] != '\0' && e.saved_app[0] != '\0', "provenance recorded (os, time, version)");
    sn.n = 0;
    (void)bs_plat_list_dir(dir, ".json", seen, &sn);
    CHECK(sn.n == 1, "listed once in the left bar folder");
    CHECK(bs_dut_save(&d, dir, path, sizeof(path)) == BS_OK, "save again replaces atomically");
    sn.n = 0;
    (void)bs_plat_list_dir(dir, ".json", seen, &sn);
    CHECK(sn.n == 1, "still one file, no temporary left");
    CHECK(bs_plat_remove_file(path) == BS_OK, "delete device file");
    rmdir(dir);
    rmdir(home);
}

int main(void)
{
    signal(SIGPIPE, SIG_IGN);
    serial_tests("modbus-rtu", 0);
    serial_tests("modbus-ascii", 1);
    tcp_tests();
    identify_test();
    registry_test();
    printf("%d checks, %d failures\n", checks, failures);
    if (failures == 0) printf("all end-to-end tests passed\n");
    return failures == 0 ? 0 : 1;
}
