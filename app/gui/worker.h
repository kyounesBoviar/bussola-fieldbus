/* worker.h - the background thread that talks to the device under test.
 *
 * The window never waits for the bus: it posts requests here and draws what
 * the worker publishes. The worker owns the link, the session and the Modbus
 * object (the core is used by one thread only). Shared fields are protected
 * by mx; the window copies what it needs once per frame. */
#ifndef BS_GUI_WORKER_H
#define BS_GUI_WORKER_H
#include "../../common/include/bussola.h"

#define GW_HIST 240        /* samples kept per register for the trend chart */
#define GW_LOG 300         /* lines kept in the trace */
#define GW_LOG_LEN 200
#define GW_QUEUE 32

typedef enum {
    GW_CONNECT, GW_DISCONNECT, GW_SET_DUT, GW_READ_ALL, GW_WRITE, GW_RAW,
    GW_IDENTIFY_SERIAL, GW_IDENTIFY_TCP, GW_QUIT
} gw_cmd_kind_t;

typedef struct {
    gw_cmd_kind_t kind;
    int reg;               /* GW_WRITE: register index */
    double value;          /* GW_WRITE: engineering value (before scale) */
    char text[600];        /* GW_RAW: hex; GW_IDENTIFY_*: port or host */
    int flag;              /* GW_RAW: add check; GW_IDENTIFY_TCP: TCP port */
    uint8_t units[8];      /* GW_IDENTIFY_SERIAL */
    int n_units;
} gw_cmd_t;

typedef struct {
    bs_mutex_t *mx;
    /* window -> worker */
    gw_cmd_t queue[GW_QUEUE];
    int q_head, q_n;
    bs_dut_t pending_dut;   /* for GW_CONNECT and GW_SET_DUT */
    int polling;
    uint32_t poll_ms;
    volatile int stop_identify;
    /* worker -> window */
    int connected;
    int busy;
    char status[256];
    int status_is_error;
    bs_stats_t stats;
    int n_regs;
    double value[BS_DUT_MAX_REGS];
    int valid[BS_DUT_MAX_REGS];
    char verr[BS_DUT_MAX_REGS][40];
    float hist[BS_DUT_MAX_REGS][GW_HIST];
    int hist_n, hist_pos;
    uint32_t reads;
    char log[GW_LOG][GW_LOG_LEN];
    int log_head, log_n;
    uint32_t log_serial;    /* increases with every new line */
    int ident_running;
    int ident_done;
    bs_ident_report_t ident;
    /* worker private */
    bs_dut_t dut;
    bs_link_t link;
    bs_session_t s;
    bs_mb_t mb;
    int open;
    const char *os;
    uint32_t t0, last_poll;
    int fails;
} gw_t;

int gw_start(gw_t *w);                       /* BS_OK or an error */
void gw_post(gw_t *w, const gw_cmd_t *c);    /* queue a request (drops it when full) */
void gw_connect(gw_t *w, const bs_dut_t *d);
void gw_set_dut(gw_t *w, const bs_dut_t *d);
void gw_simple(gw_t *w, gw_cmd_kind_t kind);
void gw_log(gw_t *w, const char *fmt, ...);  /* append a line (locks) */

/* Encodes an engineering value into 1 or 2 registers (inverse of
 * bs_decode_value). Returns the count, or 0 when it does not fit. */
int gw_encode_value(double v, bs_vtype_t t, bs_word_order_t w, double scale, uint16_t out[2]);

#endif
