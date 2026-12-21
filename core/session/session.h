/* session.h - one conversation with one device under test.
 *
 * The session is a state machine that never blocks for long: the caller
 * calls bs_session_poll() and the session moves on received bytes and
 * expired timers. bs_session_run() is the simple form that polls until the
 * request is done.
 *
 *   IDLE --submit--> SENDING --written--> WAIT_REPLY --complete/silence--> DONE
 *                                 |            \--timeout, retries left--> SENDING
 *                                 \--no reply expected--> TURNAROUND --delay--> DONE
 *
 * The protocol (families/...) tells the session when a reply is complete
 * through a check function, so the session needs no protocol knowledge. */
#ifndef BS_SESSION_H
#define BS_SESSION_H

#include <stddef.h>
#include <stdint.h>

#include "../link/link.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BS_FRAME_MAX 600u /* above the largest ADU of any mode (ASCII: 513 characters) */

typedef enum { BS_ST_IDLE, BS_ST_SENDING, BS_ST_WAIT_REPLY, BS_ST_TURNAROUND, BS_ST_DONE } bs_state_t;

/* Returns 1 when rx holds a complete reply, 0 when more bytes are expected. */
typedef int (*bs_frame_check_fn)(void *ctx, const uint8_t *rx, size_t n);
typedef void (*bs_trace_fn)(void *user, char dir, const uint8_t *buf, size_t len, uint32_t t_ms);

typedef struct {
    uint32_t requests, replies, timeouts, crc_errors, frame_errors, exceptions, retries;
    uint32_t rtt_last_ms, rtt_max_ms;
} bs_stats_t;

typedef struct {
    bs_link_t *link;
    /* settings */
    uint32_t timeout_ms;    /* reply timeout (Serial Line V1.02, 2.4.1: set by the application) */
    uint32_t silence_ms;    /* end of frame after this silence when the length is unknown */
    uint32_t turnaround_ms; /* delay after a broadcast */
    uint8_t retries;
    uint8_t strip_echo;     /* 2-wire adapters that receive their own transmission */
    bs_trace_fn trace;
    void *trace_user;
    bs_stats_t stats;
    /* request in progress */
    bs_state_t state;
    uint8_t tx[BS_FRAME_MAX];
    size_t tx_len;
    int expect_reply;
    uint8_t rx[BS_FRAME_MAX];
    size_t rx_len;
    uint32_t t_sent, t_last_rx, t_start;
    uint8_t tries_left;
    int result;
    bs_frame_check_fn check;
    void *check_ctx;
} bs_session_t;

void bs_session_init(bs_session_t *s, bs_link_t *link);
int bs_session_submit(bs_session_t *s, const uint8_t *tx, size_t len, int expect_reply,
                      bs_frame_check_fn check, void *check_ctx);
bs_state_t bs_session_poll(bs_session_t *s);
int bs_session_run(bs_session_t *s); /* returns BS_OK with the reply in s->rx */
void bs_session_count_result(bs_session_t *s, int protocol_result);
const char *bs_state_name(bs_state_t st);

#ifdef __cplusplus
}
#endif
#endif
