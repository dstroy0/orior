// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_container.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/comms/container.c
//
// Its cases come from the first suite test_container.
//
// test_container.c: a group's end ends every process its first started and their output, descendants are every process
// under a root and no other, a process dying too often is not restarted, and a container's members end with it while
// what it starts outside does not. The last two run this program again as the head of a container: setUp sees the
// variable and the program ends as the head before any case runs
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "includes/platform/platform.h"
#include "ui/cli/src/command_line/command_line.h"
#include "includes/container/container.h"
#include "ui/cli/src/runs/runner.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const CliProcess s_tree[6] = {{2u, 1u}, {3u, 2u}, {4u, 3u}, {5u, 1u}, {6u, 9u}, {7u, 6u}};

static const CliProcess s_walk[7] = {{2u, 1u}, {3u, 2u}, {4u, 3u}, {5u, 1u}, {6u, 9u}, {7u, 6u}, {8u, 8u}};

static const CliProcess s_loop[2] = {{2u, 3u}, {3u, 2u}};

static CliProcess s_list_result[1u << 14u];

static CliRestarts s_restarts;

static unsigned int s_found[8];

// the words of a program that waits a while, as a server does
static const char *const *waiting_words(void)
{
#if defined(_WIN32)
    static const char *const s_words[5] = {"ping", "-n", "30", "127.0.0.1", NULL};
#else
    static const char *const s_words[3] = {"sleep", "30", NULL};
#endif
    return s_words;
}

// whether `id` is among the `count` ids of s_found
static int found_contains(unsigned int count, unsigned int id)
{
    int seen = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        seen |= s_found[at] == id;
    }
    return seen;
}

// the ids a head reports written to the output, `ids` then each
static void ids_written(const unsigned int *ids, unsigned int count)
{
    char text[64];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "ids");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_decimal(&line, ids[at], 1u);
    }
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text, .length = line.at);
}

// the head of a container. It starts a program that waits inside and one outside, reports their ids and ends. The
// return is the exit code of the process
static int head_code(void)
{
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!cli_container_init())
    {
        return 1;
    }
    PlatformProgram inside;
    if (!EMBED_CALL(cli_words_err_msg_internal.spawn, CliWordsErrMsgCtx, .spawned = &inside, .words = waiting_words(),
                    .folder = NULL, .settings = NULL, .count = 0u, .detached = 0, .err_msg = &err_msg))
    {
        return 1;
    }
    unsigned int ids[2] = {(unsigned int)inside.id, 0u};
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 300u);
    if (!EMBED_CALL(cli_words_id_internal.started_outside, CliWordsIdCtx, .words = waiting_words(), .id = &ids[1]))
    {
        return 1;
    }
    unsigned int members[256];
    const unsigned int count =
        EMBED_CALL(cli_ids_internal.container_members, CliIdsCtx, .ids = members, .capacity_u32 = 256u);
    int lists_inside = 0;
    int lists_outside = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        lists_inside |= members[at] == ids[0];
        lists_outside |= members[at] == ids[1];
    }
    if (!lists_inside || lists_outside)
    {
        return 1;
    }
    ids_written(ids, 2u);
#if !defined(_WIN32)
    cli_container_members_end();
#endif
    return 0;
}

void setUp(void)
{
    char head[8];
    cli_unity_begun();
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_CONTAINER_HEAD",
                   .value_out = head, .capacity = sizeof(head)))
    {
        platform_process_ended(head_code());
    }
    EMBED_CALL(cli_container_restarts.restarts_init, CliContainerRestartsCfg, .restarts = &s_restarts, .max = 3u,
               .within = 60000ULL);
}

void tearDown(void)
{
}

void test_descendants_are_every_process_under_a_root(void)
{
    const unsigned int count = EMBED_CALL(cli_container_root.descendants, CliContainerRootCfg, .root = 1u,
                                          .parents = s_tree, .count = 6u, .found = s_found, .capacity = 8u);
    TEST_ASSERT_EQUAL_UINT(4u, count);
    for (unsigned int want = 2u; want <= 5u; want += 1u)
    {
        TEST_ASSERT_TRUE(found_contains(count, want));
    }
}

void test_a_leaf_has_no_descendants(void)
{
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_container_root.descendants, CliContainerRootCfg, .root = 4u,
                                          .parents = s_tree, .count = 6u, .found = s_found, .capacity = 8u));
}

void test_children_come_after_their_parents(void)
{
    TEST_ASSERT_EQUAL_UINT(2u, EMBED_CALL(cli_container_root.descendants, CliContainerRootCfg, .root = 9u,
                                          .parents = s_tree, .count = 6u, .found = s_found, .capacity = 8u));
    TEST_ASSERT_EQUAL_UINT(6u, s_found[0]);
    TEST_ASSERT_EQUAL_UINT(7u, s_found[1]);
}

void test_a_process_is_under_each_process_above_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 1u, .id = 4u,
                                .parents = s_walk, .count = 7u));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 4u, .id = 4u,
                                .parents = s_walk, .count = 7u));
}

void test_a_process_is_under_no_other(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 5u, .id = 4u,
                                 .parents = s_walk, .count = 7u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 1u, .id = 7u,
                                 .parents = s_walk, .count = 7u));
}

void test_a_process_listing_as_its_own_parent_ends_the_walk(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 1u, .id = 8u,
                                 .parents = s_walk, .count = 7u));
}

void test_a_loop_of_reused_ids_ends_the_walk(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = 1u, .id = 2u,
                                 .parents = s_loop, .count = 2u));
}

void test_this_process_is_under_its_parent(void)
{
    const unsigned int list_entries =
        EMBED_CALL(cli_capacity_processes_internal.processes_list, CliCapacityProcessesCtx, .processes = s_list_result,
                   .capacity_u32 = sizeof(s_list_result) / sizeof(s_list_result[0]));
    const unsigned int own = cli_process_own();
    unsigned int parent = 0u;
    for (unsigned int at = 0u; at < list_entries; at += 1u)
    {
        parent = (s_list_result[at].id == own) ? s_list_result[at].parent : parent;
    }
    TEST_ASSERT_NOT_EQUAL(0u, parent);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_root_id.under, CliContainerRootIdCfg, .root = parent, .id = own,
                                .parents = s_list_result, .count = list_entries));
}

void test_a_process_may_die_three_times_a_minute(void)
{
    const unsigned long long start = cli_clock_milliseconds();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                                .restarts = &s_restarts, .at = start));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                                .restarts = &s_restarts, .at = start + 1000ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                                .restarts = &s_restarts, .at = start + 2000ULL));
}

void test_a_fourth_death_within_a_minute_stops_restarts_and_is_counted(void)
{
    const unsigned long long start = cli_clock_milliseconds();
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start);
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 1000ULL);
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 2000ULL);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                                 .restarts = &s_restarts, .at = start + 3000ULL));
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_CALL(cli_container_at.restarts_count, CliContainerAtCfg,
                                          .restarts_read = &s_restarts, .at = start + 3000ULL));
}

void test_deaths_long_end_are_not_counted(void)
{
    const unsigned long long start = cli_clock_milliseconds();
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start);
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 1000ULL);
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 2000ULL);
    (void)EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg, .restarts = &s_restarts,
                     .at = start + 3000ULL);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_container_restarts_at.restarts_dy, CliContainerRestartsAtCfg,
                                .restarts = &s_restarts, .at = start + 200000ULL));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(cli_container_at.restarts_count, CliContainerAtCfg,
                                          .restarts_read = &s_restarts, .at = start + 200000ULL));
}
