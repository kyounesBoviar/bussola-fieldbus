/* session.c - request/reply state machine, retries, statistics, trace. */
#include "session.h"
#include "../util/bs_err.h"

#include <string.h>

#define POLL_SLICE_MS 5u

void bs_session_init(bs_session_t *s, bs_link_t *link)
{
    memset(s, 0, sizeof(*s));
    s->link = link;
    s->timeout_ms = 300u;
    s->silence_ms = 20u;
    s->turnaround_ms = 100u;
    s->retries = 1u;
    s->state = BS_ST_IDLE;
}

const char *bs_state_name(bs_state_t st)
{
    switch (st) {
    case BS_ST_IDLE: return "idle";
    case BS_ST_SENDING: return "sending";
    case BS_ST_WAIT_REPLY: return "waiting for reply";
    case BS_ST_TURNAROUND: return "turnaround";
    case BS_ST_DONE: return "done";
    default: return "?";
    }
}

int bs_session_submit(bs_session_t *s, const uint8_t *tx, size_t len, int expect_reply,
                      bs_frame_check_fn check, void *check_ctx)
{
    if (s == NULL || tx == NULL || len == 0u || len > BS_FRAME_MAX || s->link == NULL || s->link->ops == NULL) {
        return BS_E_ARG;
    }
    if (s->state != BS_ST_IDLE && s->state != BS_ST_DONE) {
        return BS_E_BUSY;
    }
    memcpy(s->tx, tx, len);
    s->tx_len = len;
    s->expect_reply = expect_reply;
    s->check = check;
    s->check_ctx = check_ctx;
    s->tries_left = s->retries;
    s->result = BS_OK;
    s->t_start = bs_plat_ms();
    s->stats.requests++;
    s->state = BS_ST_SENDING;
    return BS_OK;
}

static void finish(bs_session_t *s, int result)
{
    uint32_t rtt = bs_plat_ms() - s->t_sent;
    s->result = result;
    s->state = BS_ST_DONE;
    if (result == BS_OK && s->expect_reply) {
        s->stats.replies++;
        s->stats.rtt_last_ms = rtt;
        if (rtt > s->stats.rtt_max_ms) {
            s->stats.rtt_max_ms = rtt;
        }
    } else if (result == BS_E_TIMEOUT) {
        s->stats.timeouts++;
    }
}

static void strip_echo(bs_session_t *s)
{
    if (s->strip_echo != 0u && s->rx_len >= s->tx_len && memcmp(s->rx, s->tx, s->tx_len) == 0) {
        memmove(s->rx, s->rx + s->tx_len, s->rx_len - s->tx_len);
        s->rx_len -= s->tx_len;
    }
}

bs_state_t bs_session_poll(bs_session_t *s)
{
    uint32_t now = bs_plat_ms();
    switch (s->state) {
    case BS_ST_SENDING:
        s->link->ops->flush_input(s->link);
        s->rx_len = 0u;
        s->t_sent = now;
        if (s->trace != NULL) {
            s->trace(s->trace_user, 'T', s->tx, s->tx_len, now - s->t_start);
        }
        if (s->link->ops->write(s->link, s->tx, s->tx_len) != 0) {
            finish(s, BS_E_IO);
            break;
        }
        s->t_sent = bs_plat_ms();
        s->state = s->expect_reply ? BS_ST_WAIT_REPLY : BS_ST_TURNAROUND;
        break;

    case BS_ST_WAIT_REPLY: {
        int n = s->link->ops->read(s->link, s->rx + s->rx_len, BS_FRAME_MAX - s->rx_len, POLL_SLICE_MS);
        now = bs_plat_ms();
        if (n < 0) {
            finish(s, BS_E_IO);
            break;
        }
        if (n > 0) {
            s->rx_len += (size_t)n;
            s->t_last_rx = now;
            strip_echo(s);
            if (s->rx_len > 0u && s->check != NULL && s->check(s->check_ctx, s->rx, s->rx_len) == 1) {
                if (s->trace != NULL) s->trace(s->trace_user, 'R', s->rx, s->rx_len, now - s->t_start);
                finish(s, BS_OK);
            } else if (s->rx_len >= BS_FRAME_MAX) {
                finish(s, BS_E_FRAME);
            }
            break;
        }
        if (s->rx_len > 0u && (now - s->t_last_rx) >= s->silence_ms) {
            /* Length unknown or wrong: the silence ends the frame; the protocol judges it. */
            if (s->trace != NULL) s->trace(s->trace_user, 'R', s->rx, s->rx_len, now - s->t_start);
            finish(s, BS_OK);
        } else if ((now - s->t_sent) >= s->timeout_ms) {
            if (s->rx_len > 0u) {
                if (s->trace != NULL) s->trace(s->trace_user, 'R', s->rx, s->rx_len, now - s->t_start);
                finish(s, BS_E_FRAME);
            } else if (s->tries_left > 0u) {
                s->tries_left--;
                s->stats.retries++;
                s->state = BS_ST_SENDING;
            } else {
                finish(s, BS_E_TIMEOUT);
            }
        }
        break;
    }

    case BS_ST_TURNAROUND:
        if ((now - s->t_sent) >= s->turnaround_ms) {
            finish(s, BS_OK);
        } else {
            bs_plat_sleep_ms(1u);
        }
        break;

    case BS_ST_IDLE:
    case BS_ST_DONE:
    default:
        break;
    }
    return s->state;
}

int bs_session_run(bs_session_t *s)
{
    while (s->state != BS_ST_DONE && s->state != BS_ST_IDLE) {
        (void)bs_session_poll(s);
    }
    return s->result;
}

void bs_session_count_result(bs_session_t *s, int r)
{
    if (r == BS_E_CRC) {
        s->stats.crc_errors++;
    } else if (r == BS_E_FRAME) {
        s->stats.frame_errors++;
    } else if (r <= BS_E_EXCEPTION_BASE) {
        s->stats.exceptions++;
    }
}
