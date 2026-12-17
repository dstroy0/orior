// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_interface.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/posix_interface.c
//
// Its cases come from the first suite test_interface.
//
// test_interface.c: a process joins by its key, and receives and sends on its channels. The interface refuses a key
// of another process, and a key of no part. It takes a persistent key from any process, and that key grants only its
// own channels. It takes the key of a process from every process under it.
//
// A body past the max of a frame goes through the transfer layer each way. The interface does not read a frame past
// the max. When a process ends, the cellblock gets back every place that the process joined
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/interface.h"
#include "ui/cli/src/comms/interface_internal.h"
#include "ui/cli/src/comms/interface_serve.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_address[CLI_PATH_MAX_LEN];

static int s_ipc_open;

static CliIpcEnd s_server;

static embed_atomic_usize s_accepted;

// the other end of a frame case, which a thread of its own accepts
static void end_accepted(void *context)
{
    CliIpcListener *const listener = context;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int has_peer = 0;
    unsigned int peer = 0u;
    // the answer, 0 or 1, widened into the atomic word
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_accepted,
               .value = (embed_atomic_usize_value)EMBED_CALL(
                   cli_ipc_listener_internal.accept, CliIpcListenerCtx, .listener = listener, .end = &s_server,
                   .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg));
}

// a pair of ends that join over `listener`, with the end of the server in s_server
static void ends_joined(CliIpcListener *listener, CliThread *thread, CliIpcEnd *client)
{
    char address[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = client, .val = 0, .bytes = sizeof(*client)});
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_accepted, .value = 0u);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_ipc_listener_address_internal.listening, CliIpcListenerAddressCtx,
                                .listener = listener, .address = address, .err_msg = &err_msg));
    (void)EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = thread);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_ipc_internal.connect, CliIpcCtx, .address_read = address, .end = client, .err_msg = &err_msg));
    const unsigned long long until = cli_clock_milliseconds() + 5000ULL;
    while ((EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &s_accepted) == 0u) &&
           (cli_clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
}

void setUp(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_begun();
    if (!s_ipc_open)
    {
        s_ipc_open = 1;
        TEST_ASSERT_TRUE(EMBED_CALL(cli_ipc_address.open, CliIpcAddressCfg, .address = s_address, .err_msg = &err_msg));
    }
}

void tearDown(void)
{
}

void test_a_frame_end_the_max_a_frame_accepts_is_not_read(void)
{
    static CliIpcListener s_listener;
    static CliThread s_thread = {end_accepted, &s_listener};
    static char s_frame[64];
    char why[256];
    unsigned char head[6];
    CliIpcEnd client;
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    ends_joined(&s_listener, &s_thread, &client);
    const unsigned long long max = CLI_IPC_MAX + 1u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // a byte of the length, its low eight bits
        head[at] = (unsigned char)((max >> (8u * at)) & 0xffu);
    }
    memor.cpy(&(MemoriaCfg){.dst = head + 4, .src = "{}", .bytes = 2u});
    (void)EMBED_CALL(cli_ipc_end_size_internal.write, CliIpcEndSizeCtx, .end = &client, .bytes_read = head,
                     .size = sizeof(head), .region = NULL);
    unsigned long long size = 0ULL;
    const int read =
        EMBED_CALL(cli_ipc_err_msg_end_internal.frame_read, CliIpcErrMsgEndCtx, .end = &s_server, .frame = s_frame,
                   .capacity = sizeof(s_frame), .size_pointer = &size, .err_msg = &err_msg);
    EMBED_CALL(cli_ipc_internal.close, CliIpcCtx, .end = &client);
    EMBED_CALL(cli_ipc_internal.close, CliIpcCtx, .end = &s_server);
    TEST_ASSERT_EQUAL_INT(CLI_IPC_FRAME_BROKEN, read);
}
