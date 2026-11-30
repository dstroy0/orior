// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// requests_send.c: a request sent and its answer read. The call follows a redirect up to ten times where the request
// follows them. A 303, or a 301 or 302 of a POST, goes on as a GET with no body. Also the request at a line of a file
// sent and its answer stored, and a GET for orior's own reading. Two work states contain what a request sends and
// reads, and a third request waits for one
#include "../command_line/pool.h"
#include "../text/json_tree.h"
#include "requests_internal.h"

// the max requests sent at once, each in a fixed work state outside the pool, with its body, its raw answer and the
// answer undone. There they punch no hole in the persistent tier. Also each place's word, 1 while a request holds
// it, and the wake of a request that waits for one to end
#define CLI_REQUESTS_WORK_STATES 2u
#define REQUESTS_WORK_BYTES                                                                                            \
    ((unsigned long long)CLI_REQUESTS_READ_STATE + (3ULL * ((unsigned long long)CLI_REQUESTS_BODY + 1ULL)))
static CliRequestsWorkState s_work_states[CLI_REQUESTS_WORK_STATES];
static unsigned char s_work_bytes[CLI_REQUESTS_WORK_STATES][REQUESTS_WORK_BYTES];
static embed_atomic_u32 s_work_taken[CLI_REQUESTS_WORK_STATES];

static CliWake s_wake = CLI_WAKE_INIT;

CliRequestsWorkState *cli_requests_work_state_alloc(void)
{
    // the first free place taken with one compare-and-swap from 0. Where a request holds every place, the call
    // waits for a release and looks again. The call reads the wake before the look, so that no release between them
    // goes unseen
    unsigned int place = CLI_REQUESTS_WORK_STATES;
    while (place == CLI_REQUESTS_WORK_STATES)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        for (unsigned int at = 0u; (place == CLI_REQUESTS_WORK_STATES) && (at < CLI_REQUESTS_WORK_STATES); at += 1u)
        {
            embed_u32 free_place = 0u;
            place = EMBED_ATOMIC_CAS_32(&s_work_taken[at], &free_place, 1u) ? at : place;
        }
        if (place == CLI_REQUESTS_WORK_STATES)
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    // the work state of the place: its read state, the body, the raw answer and the answer undone in its fixed
    // bytes. The request's thread reads and writes them while the request goes
    const unsigned long long body_bytes = (unsigned long long)CLI_REQUESTS_BODY + 1ULL;
    CliRequestsWorkState *const work_state = &s_work_states[place];
    memor.set(&(MemoriaCfg){.dst = work_state, .val = 0, .bytes = sizeof(*work_state)});
    work_state->read_state = s_work_bytes[place];
    char *const body_cell = (char *)(void *)(work_state->read_state + CLI_REQUESTS_READ_STATE);
    work_state->body = mmgr_line_over(body_cell, body_bytes);
    work_state->raw = mmgr_line_over(body_cell + body_bytes, body_bytes);
    work_state->unpacked = (unsigned char *)(void *)(body_cell + (2ULL * body_bytes));
    work_state->unpacked_capacity = CLI_REQUESTS_BODY;
    return work_state;
}

void cli_requests_work_state_free(const CliRequestsSizeErrMsgCtx *args)
{
    if (args->work_state == NULL)
    {
        return;
    }
    // what a request sent and what came back can carry a secret. Thus the call zeroes its bytes before the place is
    // free
    mmgr_zero_buf(args->work_state->raw.out, args->work_state->raw.at);
    mmgr_zero_buf(args->work_state->body.out, args->work_state->body.at);
    mmgr_zero_buf(args->work_state->unpacked, args->work_state->answer.size);
    const unsigned int place = (unsigned int)(args->work_state - s_work_states);
    mmgr_zero_buf(args->work_state, sizeof(*args->work_state));
    EMBED_ATOMIC_STORE(&s_work_taken[place], 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

typedef struct
{
    CliRequestsWorkState *work_state;
    const char *failed;
    unsigned long long size;
    const CliRequestsSent *sent;
} RequestsSendCtx;
