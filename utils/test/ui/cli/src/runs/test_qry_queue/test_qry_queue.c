// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_qry_queue.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/runs/qry_queue.c
#include "includes/base/job_ring/job_ring.h"
#include "includes/file_defs/qry/qry.h"
#include "includes/text/json_tree/json_tree.h"
#include "ui/cli/src/runs/qry.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take a run's append, the start of a channel's thread, the pool's passes and the wait for a channel's room.
// The channels' threads are real. An append can hold until a putter waits for room, which the wait releases

// the appends made, their bytes, the last one's name and priority, and whether an append holds until a putter waits
static embed_atomic_u32 s_appends;
static embed_atomic_u64 s_appended_bytes;
static char s_last_name[64];
static volatile unsigned int s_last_priority;
static volatile int s_hold;
static embed_atomic_u32 s_released;
// whether a channel's thread starts, and whether the pool refuses its next pass
static int s_thread_refused;
static embed_atomic_u32 s_pass_refused;

static int append_given(const CliQryPathCfg *args)
{
    while (s_hold && (EMBED_ATOMIC_LOAD(&s_released) == 0u))
    {
        platform_thread_yield();
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_last_name, .src = args->name, .cap = EMBED_SIZEOF(s_last_name)});
    s_last_priority = args->priority;
    (void)EMBED_ATOMIC_ADD_64(&s_appended_bytes, args->size);
    (void)EMBED_ATOMIC_ADD_32(&s_appends, 1u);
    return 1;
}

static const CliQryPathNs s_test_append = {.append = append_given};

static int thread_given(const ThreadCtx *args)
{
    return !s_thread_refused && system_calls_thread_start(args);
}

static const ThreadNs s_test_thread = {
    .thread_start = thread_given, .job_start = thread_job_start, .job_waited = thread_job_waited};

static int pass_given(PlatformPoolPass *pass)
{
    if (EMBED_ATOMIC_EXCHANGE_32(&s_pass_refused, 0u) != 0u)
    {
        return 0;
    }
    return platform_pool_pass_entered(pass);
}

// whether the thread is the case's own, which puts the records. The channels' threads wait too, for their next item
static _Thread_local int t_putter;

// a putter's wait for a channel's room: it lets the append that waits go on. A channel's wait for its next item lets
// none
static void wait_given(const WakeCtx *args)
{
    if (t_putter)
    {
        (void)EMBED_ATOMIC_EXCHANGE_32(&s_released, 1u);
    }
    system_calls_wake_wait_seen(args);
}

static const WakeNs s_test_wake = {.wake_all = system_calls_wake_all,
                                   .wake_read = system_calls_wake_read,
                                   .wake_wait_seen = wait_given,
                                   .wake_wait_for = system_calls_wake_wait_for,
                                   .wake_wait_seen_for = system_calls_wake_wait_seen_for};

// the source compiled here, with the test's appends, threads, passes and wake
#define cli_qry_path s_test_append
#define thread_internal s_test_thread
#define platform_pool_pass_entered pass_given
#define wake_internal s_test_wake
#include "ui/cli/src/runs/qry_queue.c"
#undef cli_qry_path
#undef thread_internal
#undef platform_pool_pass_entered
#undef wake_internal

void setUp(void)
{
    cli_unity_begun();
    s_hold = 0;
    t_putter = 1;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_released, 0u);
    s_thread_refused = 0;
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_pass_refused, 0u);
}

void tearDown(void)
{
}

// ---- the channels: each record put in its channel's ring in turn and appended by its thread ----

// the record `name` of `size` bytes of `bytes` queued on the channel `channel` at `priority`
static void queued(const char *name, const void *bytes, unsigned long long size, unsigned int priority,
                   unsigned int channel)
{
    cli_qry_queue(&(CliQryPathNameCfg){
        .path = "run.qry", .name = name, .bytes = bytes, .size = size, .priority = priority, .channel_named = channel});
}

// the appends given time until the channels make `count` of them: whether they did
static int appended_by_now(unsigned int count)
{
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_LOAD(&s_appends) < count) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        platform_thread_yield();
    }
    return EMBED_ATOMIC_LOAD(&s_appends) >= count;
}

// three records of three megabytes each, which fill the ring past its end
static unsigned char s_large[3u << 20u];

void test_records_reach_their_channels_in_order_and_the_ring_wraps_and_waits_for_room(void)
{
    const unsigned int before = EMBED_ATOMIC_LOAD(&s_appends);
    // a record on the primary channel, then one named past the channels, which goes there too
    queued("one", "1", 1u, QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    queued("two", "22", 2u, QRY_ORDINARY, CLI_CHANNELS + 3u);
    TEST_ASSERT_TRUE(appended_by_now(before + 2u));
    TEST_ASSERT_EQUAL_STRING("two", s_last_name);
    // a record of a priority above the ordinary goes on the signal channel
    queued("panic", "p", 1u, 0u, CLI_CHANNEL_PRIMARY);
    TEST_ASSERT_TRUE(appended_by_now(before + 3u));
    TEST_ASSERT_EQUAL_UINT(0u, s_last_priority);
    // the first large record's append holds, the second fills the ring, and the third waits for room past its end
    s_hold = 1;
    queued("large one", s_large, EMBED_SIZEOF(s_large), QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    queued("large two", s_large, EMBED_SIZEOF(s_large), QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    queued("large three", s_large, EMBED_SIZEOF(s_large), QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    TEST_ASSERT_TRUE(appended_by_now(before + 6u));
    TEST_ASSERT_EQUAL_STRING("large three", s_last_name);
    s_hold = 0;
    t_putter = 1;
}

// a record of more bytes than half a ring
static unsigned char s_whole[(4u << 20u) + 64u];

void test_a_record_past_half_a_ring_appends_as_it_enters_and_a_refused_pass_appends_nothing(void)
{
    const unsigned int before = EMBED_ATOMIC_LOAD(&s_appends);
    queued("whole", s_whole, EMBED_SIZEOF(s_whole), QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    TEST_ASSERT_EQUAL_UINT(before + 1u, EMBED_ATOMIC_LOAD(&s_appends));
    // the pool refuses the channel's pass: the record goes, appended nowhere, and the next one follows it
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_pass_refused, 1u);
    queued("dropped", "d", 1u, QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    queued("after", "a", 1u, QRY_ORDINARY, CLI_CHANNEL_PRIMARY);
    TEST_ASSERT_TRUE(appended_by_now(before + 2u));
    TEST_ASSERT_EQUAL_STRING("after", s_last_name);
}

void test_a_channel_whose_thread_does_not_start_starts_it_with_its_next_record(void)
{
    const unsigned int before = EMBED_ATOMIC_LOAD(&s_appends);
    s_thread_refused = 1;
    queued("waits", "w", 1u, QRY_ORDINARY, CLI_CHANNEL_CONTROL);
    TEST_ASSERT_FALSE(s_channels[CLI_CHANNEL_CONTROL].started);
    s_thread_refused = 0;
    queued("goes", "g", 1u, QRY_ORDINARY, CLI_CHANNEL_CONTROL);
    TEST_ASSERT_TRUE(appended_by_now(before + 2u));
    TEST_ASSERT_EQUAL_STRING("goes", s_last_name);
}

// the bytes of half a ring, the most that a record of the ring takes
static unsigned char s_half[CLI_QUEUE_BYTES / 2u];

// A record on the signal channel that takes `need` bytes of its ring, a whole number of words. That is its head, its
// path run.qry and its name h with their ends, and its bytes
static void signal_taking(unsigned long long need)
{
    queued("h", s_half, need - (CLI_QUEUE_HEAD + 8u + 2u), 0u, CLI_CHANNEL_PRIMARY);
}

void test_records_that_fill_the_ring_to_its_end_or_to_short_of_a_head_wrap_to_its_start(void)
{
    // the signal channel's head brought to the ring's start, half a ring at a time at most
    while (s_channels[CLI_CHANNEL_SIGNAL].head != 0ULL)
    {
        const unsigned long long rest = CLI_QUEUE_BYTES - s_channels[CLI_CHANNEL_SIGNAL].head;
        signal_taking((rest < (CLI_QUEUE_BYTES / 2u)) ? rest : (CLI_QUEUE_BYTES / 2u));
    }
    // two halves fill the ring to its end: the head and then the tail come back to its start
    const unsigned int before = EMBED_ATOMIC_LOAD(&s_appends);
    signal_taking(CLI_QUEUE_BYTES / 2u);
    signal_taking(CLI_QUEUE_BYTES / 2u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_channels[CLI_CHANNEL_SIGNAL].head);
    // two records leave the ring short of a head at its end: the next goes at its start, with no mark at the end
    signal_taking(CLI_QUEUE_BYTES / 2u);
    signal_taking((CLI_QUEUE_BYTES / 2u) - 16u);
    signal_taking(64u);
    TEST_ASSERT_TRUE(appended_by_now(before + 5u));
    TEST_ASSERT_EQUAL_UINT64(64ULL, s_channels[CLI_CHANNEL_SIGNAL].head);
}
