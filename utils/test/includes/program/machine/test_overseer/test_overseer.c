// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_overseer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/machine/overseer.c
//
// Its cases come from the first suite test_overseer.
//
// test_overseer.c: each event gives its state, a blinking state shows for half of each blink, the records list by name,
// and the tick ends a process past its limits
#include "program/machine/overseer.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// how often the fake end ran
static unsigned int s_ended;

static void overseer_fake_end(void *context)
{
    (void)context;
    s_ended += 1u;
}

// the state of the record `name` of the `role` given, OVERSEER_NONE where it is absent
static unsigned int overseer_state_of(const char *name, unsigned int role)
{
    OverseerSeen seen[8];
    const unsigned int count =
        EMBED_CALL(process_overseer.seen, OverseerCfg, .role = role, .seen_out = seen, .max = 8u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = seen[at].name, .other = name, .cap = NAME_MAX_LEN}))
        {
            return seen[at].state;
        }
    }
    return OVERSEER_NONE;
}

void setUp(void)
{
    cli_unity_begun();
    overseer_end();
    s_ended = 0u;
}

void tearDown(void)
{
    overseer_end();
}

void test_a_spawned_server_starts_and_ready_makes_it_up(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "clangd", .role = OVERSEER_SERVER,
               .event = OVERSEER_SPAWNED, .pid = 1ULL);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_STARTING, overseer_state_of("clangd", OVERSEER_SERVER));
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "clangd", .event = OVERSEER_READY);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_UP, overseer_state_of("clangd", OVERSEER_SERVER));
}

void test_each_event_gives_its_state(void)
{
    static const unsigned int s_events[] = {OVERSEER_CONNECTING, OVERSEER_SHUTDOWN, OVERSEER_LINK_ERROR,
                                            OVERSEER_ENDED,      OVERSEER_FAILED,   OVERSEER_LINK_LOST};
    static const unsigned int s_states[] = {OVERSEER_STARTING, OVERSEER_STOPPING, OVERSEER_STOPPING,
                                            OVERSEER_ERROR,    OVERSEER_CRITICAL, OVERSEER_CRITICAL};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_events) / EMBED_SIZEOF(s_events[0])); at += 1u)
    {
        EMBED_CALL(process_overseer.report, OverseerCfg, .name = "remote", .role = OVERSEER_REMOTE,
                   .event = s_events[at]);
        TEST_ASSERT_EQUAL_UINT(s_states[at], overseer_state_of("remote", OVERSEER_REMOTE));
    }
}

void test_an_ask_leaves_the_state(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "plugin", .role = OVERSEER_PLUGIN,
               .event = OVERSEER_READY);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "plugin", .event = OVERSEER_ASKED);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_UP, overseer_state_of("plugin", OVERSEER_PLUGIN));
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "plugin", .event = OVERSEER_ANSWERED);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_UP, overseer_state_of("plugin", OVERSEER_PLUGIN));
}

void test_stopped_removes_the_record(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "one", .role = OVERSEER_SERVER, .event = OVERSEER_READY);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "two", .role = OVERSEER_SERVER, .event = OVERSEER_READY);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "one", .event = OVERSEER_STOPPED);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_NONE, overseer_state_of("one", OVERSEER_SERVER));
    TEST_ASSERT_EQUAL_UINT(OVERSEER_UP, overseer_state_of("two", OVERSEER_SERVER));
}

void test_the_records_list_by_name_and_by_type(void)
{
    static const char *const s_names[] = {"pyright", "clangd", "rust-analyzer", "gopls", "bash"};
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_names) / EMBED_SIZEOF(s_names[0])); at += 1u)
    {
        EMBED_CALL(process_overseer.report, OverseerCfg, .name = s_names[at], .role = OVERSEER_SERVER,
                   .event = OVERSEER_READY);
    }
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "host", .role = OVERSEER_REMOTE, .event = OVERSEER_READY);
    OverseerSeen seen[16];
    const unsigned int count =
        EMBED_CALL(process_overseer.seen, OverseerCfg, .role = OVERSEER_SERVER, .seen_out = seen, .max = 16u);
    TEST_ASSERT_EQUAL_UINT(5u, count);
    TEST_ASSERT_EQUAL_STRING("bash", seen[0].name);
    TEST_ASSERT_EQUAL_STRING("clangd", seen[1].name);
    TEST_ASSERT_EQUAL_STRING("gopls", seen[2].name);
    TEST_ASSERT_EQUAL_STRING("pyright", seen[3].name);
    TEST_ASSERT_EQUAL_STRING("rust-analyzer", seen[4].name);
}

void test_the_worst_state_of_a_type_wins(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "a", .role = OVERSEER_REMOTE, .event = OVERSEER_READY);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "b", .role = OVERSEER_REMOTE,
               .event = OVERSEER_LINK_ERROR);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_STOPPING, EMBED_CALL(process_overseer.worst, OverseerCfg, .role = OVERSEER_REMOTE));
    TEST_ASSERT_EQUAL_UINT(OVERSEER_NONE, EMBED_CALL(process_overseer.worst, OverseerCfg, .role = OVERSEER_SERVER));
}

void test_a_blinking_state_shows_for_half_of_each_blink_and_a_solid_one_always(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(process_overseer.lit, OverseerCfg, .state = OVERSEER_STARTING, .now_ms = 0ULL));
    TEST_ASSERT_FALSE(
        EMBED_CALL(process_overseer.lit, OverseerCfg, .state = OVERSEER_STARTING, .now_ms = OVERSEER_BLINK_MS));
    TEST_ASSERT_TRUE(EMBED_CALL(process_overseer.lit, OverseerCfg, .state = OVERSEER_UP, .now_ms = OVERSEER_BLINK_MS));
    TEST_ASSERT_TRUE(
        EMBED_CALL(process_overseer.lit, OverseerCfg, .state = OVERSEER_CRITICAL, .now_ms = OVERSEER_BLINK_MS));
    TEST_ASSERT_FALSE(EMBED_CALL(process_overseer.lit, OverseerCfg, .state = OVERSEER_NONE, .now_ms = 0ULL));
}

void test_the_next_wake_is_none_without_records_and_the_next_half_blink_while_one_blinks(void)
{
    TEST_ASSERT_EQUAL_UINT64(0ULL, EMBED_CALL(process_overseer.due_ms, OverseerCfg, .now_ms = 100ULL));
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "clangd", .role = OVERSEER_SERVER,
               .event = OVERSEER_CONNECTING);
    // before the first tick, the tick is due at once
    TEST_ASSERT_EQUAL_UINT64(101ULL, EMBED_CALL(process_overseer.due_ms, OverseerCfg, .now_ms = 100ULL));
    (void)EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = 100ULL);
    TEST_ASSERT_EQUAL_UINT64(OVERSEER_BLINK_MS, EMBED_CALL(process_overseer.due_ms, OverseerCfg, .now_ms = 100ULL));
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "clangd", .event = OVERSEER_READY);
    TEST_ASSERT_EQUAL_UINT64(100ULL + OVERSEER_TICK_MS,
                             EMBED_CALL(process_overseer.due_ms, OverseerCfg, .now_ms = 100ULL));
}

void test_a_process_past_its_memory_is_ended_and_its_record_shows_the_error(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "greedy", .role = OVERSEER_PLUGIN,
               .event = OVERSEER_SPAWNED, .pid = (unsigned long long)process_own());
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "greedy", .event = OVERSEER_READY);
    EMBED_CALL(process_overseer.limits, OverseerCfg, .name = "greedy", .memory_bytes = 1ULL, .end = overseer_fake_end,
               .context = EMBED_NULL);
    (void)EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = clock_milliseconds());
    TEST_ASSERT_EQUAL_UINT(1u, s_ended);
    TEST_ASSERT_EQUAL_UINT(OVERSEER_ERROR, overseer_state_of("greedy", OVERSEER_PLUGIN));
}

void test_a_process_within_its_limits_is_not_ended_and_reads_its_working_set(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "modest", .role = OVERSEER_PLUGIN,
               .event = OVERSEER_SPAWNED, .pid = (unsigned long long)process_own());
    EMBED_CALL(process_overseer.limits, OverseerCfg, .name = "modest", .memory_bytes = 1ULL << 40u,
               .end = overseer_fake_end, .context = EMBED_NULL);
    (void)EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = clock_milliseconds());
    TEST_ASSERT_EQUAL_UINT(0u, s_ended);
    OverseerSeen seen[1];
    TEST_ASSERT_EQUAL_UINT(
        1u, EMBED_CALL(process_overseer.seen, OverseerCfg, .role = OVERSEER_PLUGIN, .seen_out = seen, .max = 1u));
    TEST_ASSERT_GREATER_THAN_UINT64(0ULL, seen[0].working);
}

void test_an_ask_past_its_time_is_ended(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "slow", .role = OVERSEER_PLUGIN, .event = OVERSEER_SPAWNED,
               .pid = (unsigned long long)process_own());
    EMBED_CALL(process_overseer.limits, OverseerCfg, .name = "slow", .ask_ms = 50ULL, .end = overseer_fake_end,
               .context = EMBED_NULL);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "slow", .event = OVERSEER_ASKED);
    (void)EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = clock_milliseconds() + 1000ULL);
    TEST_ASSERT_EQUAL_UINT(1u, s_ended);
}

void test_a_remote_link_whose_process_is_gone_is_lost(void)
{
    // a pid far past any the system gives out
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "host", .role = OVERSEER_REMOTE, .event = OVERSEER_SPAWNED,
               .pid = 0xFFFFFFF0ULL);
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "host", .event = OVERSEER_READY);
    (void)EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = clock_milliseconds());
    TEST_ASSERT_EQUAL_UINT(OVERSEER_CRITICAL, overseer_state_of("host", OVERSEER_REMOTE));
}

void test_a_tick_says_whether_a_state_changed(void)
{
    EMBED_CALL(process_overseer.report, OverseerCfg, .name = "clangd", .role = OVERSEER_SERVER,
               .event = OVERSEER_READY);
    TEST_ASSERT_TRUE(EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = 10000ULL));
    TEST_ASSERT_FALSE(EMBED_CALL(process_overseer.tick, OverseerCfg, .now_ms = 10000ULL + OVERSEER_TICK_MS));
}
