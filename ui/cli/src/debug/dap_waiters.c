// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dap_waiters.c: a request's answer, looked at with no wait on it. Also a request whose answer no one waits for, let go
// of. Its place among the requests that wait goes free, and the call passes over its answer when it comes
#include "../../../../includes/debug/dap_internal.h"

static int cli_dap_answer_run(const CliDapErrMsgCommandSeqCfg *args)
{
    int answered = -1;
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        const CliDapWaiter *const waiter = &args->dap->waiters[at];
        if ((waiter->state == CLI_DAP_WAIT_CAME) && (waiter->seq == args->seq))
        {
            answered = (waiter->error[0] == '\0') ? 1 : 0;
            mmgr_line_put(args->err_msg, waiter->error);
        }
    }
    return answered;
}

// One call of cli_dap_answer as a job of the store of the adapter: its arguments, and its result as the job ends
typedef struct
{
    const CliDapErrMsgCommandSeqCfg *args;
    int result;
} CliDapJobAnswer;

// the job of cli_dap_answer, run by the thread that holds the claim of the store of the adapter
static void cli_dap_answer_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliDapJobAnswer *const call = (CliDapJobAnswer *)context;
    call->result = cli_dap_answer_run(call->args);
}

int cli_dap_answer(const CliDapErrMsgCommandSeqCfg *args)
{
    CliDapJobAnswer call = {args, -1};
    cli_job_ring_run(&args->dap->store, cli_dap_answer_job, &call);
    return call.result;
}

// One call of cli_dap_forgotten_job: the arguments, which the job reads
typedef struct
{
    const CliDapErrMsgCommandSeqCfg *args;
} DapForgotten;

// the job of cli_dap_forgotten, run by the thread that holds the claim of the store of the adapter
static void cli_dap_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const DapForgotten *const call = (const DapForgotten *)context;
    const CliDapErrMsgCommandSeqCfg *const args = call->args;
    for (unsigned int at = 0u; at < CLI_DAP_WAITERS; at += 1u)
    {
        if ((args->dap->waiters[at].state != CLI_DAP_WAIT_NONE) && (args->dap->waiters[at].seq == args->seq))
        {
            args->dap->waiters[at].state = CLI_DAP_WAIT_NONE;
            g_platform_guard->buf_release(args->dap->waiters[at].answer.message, g_cli_debug_owner);
            args->dap->waiters[at].answer = (CliLspAnswer){NULL, NULL, 0ULL};
        }
    }
}

void cli_dap_forgotten(const CliDapErrMsgCommandSeqCfg *args)
{
    // the job reads the arguments through a record of the call, and so the arguments stay read only
    DapForgotten call = {args};
    cli_job_ring_run(&args->dap->store, cli_dap_forgotten_job, &call);
}
