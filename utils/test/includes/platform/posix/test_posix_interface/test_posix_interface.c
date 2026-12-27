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
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/job_ring/job_ring.h"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/interface.h"
#include "includes/network/comms/interface_internal.h"
#include "includes/network/comms/interface_serve.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_address[PATH_MAX_LEN];

static int s_ipc_open;

static IpcEnd s_server;

static embed_atomic_word s_accepted;

// the other end of a frame case, which a thread of its own accepts
static void end_accepted(void *context)
{
    IpcListener *const listener = context;
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    int has_peer = 0;
    unsigned int peer = 0u;
    // the answer, 0 or 1, widened into the atomic word
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_accepted,
               .value = (embed_atomic_word_value)EMBED_CALL(ipc_listener_internal.accept, IpcListenerCtx,
                                                            .listener = listener, .end = &s_server,
                                                            .has_peer = &has_peer, .peer = &peer, .err_msg = &err_msg));
}

// a pair of ends that join over `listener`, with the end of the server in s_server
static void ends_joined(IpcListener *listener, Thread *thread, IpcEnd *client)
{
    char address[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    memor.set(&(MemoriaCfg){.dst = client, .val = 0, .bytes = EMBED_SIZEOF(*client)});
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_accepted, .value = 0u);
    TEST_ASSERT_TRUE(EMBED_CALL(ipc_listener_address_internal.listening, IpcListenerAddressCtx, .listener = listener,
                                .address = address, .err_msg = &err_msg));
    (void)EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = thread);
    TEST_ASSERT_TRUE(
        EMBED_CALL(ipc_internal.connect, IpcCtx, .address_read = address, .end = client, .err_msg = &err_msg));
    const unsigned long long until = clock_milliseconds() + 5000ULL;
    while ((EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &s_accepted) == 0u) &&
           (clock_milliseconds() < until))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 20u);
    }
}

void setUp(void)
{
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_begun();
    if (!s_ipc_open)
    {
        s_ipc_open = 1;
        TEST_ASSERT_TRUE(EMBED_CALL(comms_ipc_address.open, IpcAddressCfg, .address = s_address, .err_msg = &err_msg));
    }
}

void tearDown(void)
{
}

void test_a_frame_end_the_max_a_frame_accepts_is_not_read(void)
{
    static IpcListener s_listener;
    static Thread s_thread = {end_accepted, &s_listener};
    static char s_frame[64];
    char why[256];
    unsigned char head[6];
    IpcEnd client;
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    ends_joined(&s_listener, &s_thread, &client);
    const unsigned long long max = IPC_MAX + 1u;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // a byte of the length, its low eight bits
        head[at] = (unsigned char)((max >> (8u * at)) & 0xffu);
    }
    memor.cpy(&(MemoriaCfg){.dst = head + 4, .src = "{}", .bytes = 2u});
    (void)EMBED_CALL(ipc_end_size_internal.write, IpcEndSizeCtx, .end = &client, .bytes_read = head,
                     .size = EMBED_SIZEOF(head), .region = EMBED_NULL);
    unsigned long long size = 0ULL;
    const int read =
        EMBED_CALL(ipc_err_msg_end_internal.frame_read, IpcErrMsgEndCtx, .end = &s_server, .frame = s_frame,
                   .capacity = EMBED_SIZEOF(s_frame), .size_pointer = &size, .err_msg = &err_msg);
    EMBED_CALL(ipc_internal.close, IpcCtx, .end = &client);
    EMBED_CALL(ipc_internal.close, IpcCtx, .end = &s_server);
    TEST_ASSERT_EQUAL_INT(IPC_FRAME_BROKEN, read);
}
