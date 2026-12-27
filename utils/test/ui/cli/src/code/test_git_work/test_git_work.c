// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_git_work.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/git_work.c
#include "includes/platform/platform.h"
#include "ui/cli/src/code/git_work.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the longest wait of a case for a worker
#define WORK_WAITED_MS 20000ULL

// The record of a work that waits until the case lets it go on. It has whether the work can go on, how many runs
// began, and how many ended. `runs` belongs to the worker while the work goes on
typedef struct
{
    CliGitWork work;
    embed_atomic_u32 goes_on;
    embed_atomic_u32 began;
    unsigned int runs;
} Held;

static embed_atomic_u32 s_woken;

static void woken_counted(void)
{
    (void)EMBED_ATOMIC_ADD_32(&s_woken, 1u);
}

static void held_run(void *context)
{
    Held *const held = context;
    (void)EMBED_ATOMIC_ADD_32(&held->began, 1u);
    const unsigned long long until = clock_milliseconds() + WORK_WAITED_MS;
    while ((EMBED_ATOMIC_LOAD(&held->goes_on) == 0u) && (clock_milliseconds() < until))
    {
        platform_paused(1u);
    }
    held->runs += 1u;
}

static void held_ready(Held *held)
{
    memor.set(&(MemoriaCfg){.dst = held, .val = 0, .bytes = EMBED_SIZEOF(*held)});
    held->work = (CliGitWork){.run = held_run, .context = held, .woken = woken_counted};
}

// the word at `word` reaches `least` in the time of a case
static int reached(embed_atomic_u32 *word, unsigned int least)
{
    const unsigned long long until = clock_milliseconds() + WORK_WAITED_MS;
    while ((EMBED_ATOMIC_LOAD(word) < least) && (clock_milliseconds() < until))
    {
        platform_paused(1u);
    }
    return EMBED_ATOMIC_LOAD(word) >= least;
}

void setUp(void)
{
    cli_unity_begun();
    EMBED_ATOMIC_STORE(&s_woken, 0u);
}

void tearDown(void)
{
}

void test_a_work_goes_on_after_its_begin_and_ends_once(void)
{
    static Held s_held;
    held_ready(&s_held);
    TEST_ASSERT_FALSE(cli_git_work_ended(&s_held.work));
    TEST_ASSERT_TRUE(cli_git_work_begin(&s_held.work));
    TEST_ASSERT_TRUE(reached(&s_held.began, 1u));
    // the begin came back while the run waits
    TEST_ASSERT_FALSE(cli_git_work_ended(&s_held.work));
    // and a second begin of it starts no second run
    TEST_ASSERT_TRUE(cli_git_work_begin(&s_held.work));
    TEST_ASSERT_EQUAL_UINT32(0u, EMBED_ATOMIC_LOAD(&s_woken));
    EMBED_ATOMIC_STORE(&s_held.goes_on, 1u);
    TEST_ASSERT_TRUE(reached(&s_woken, 1u));
    TEST_ASSERT_TRUE(cli_git_work_ended(&s_held.work));
    TEST_ASSERT_FALSE(cli_git_work_ended(&s_held.work));
    TEST_ASSERT_EQUAL_UINT(1u, s_held.runs);
}

void test_a_work_runs_while_another_one_waits(void)
{
    static Held s_waits;
    static Held s_runs;
    held_ready(&s_waits);
    held_ready(&s_runs);
    EMBED_ATOMIC_STORE(&s_runs.goes_on, 1u);
    TEST_ASSERT_TRUE(cli_git_work_begin(&s_waits.work));
    TEST_ASSERT_TRUE(reached(&s_waits.began, 1u));
    TEST_ASSERT_TRUE(cli_git_work_begin(&s_runs.work));
    TEST_ASSERT_TRUE(cli_git_work_waited(&s_runs.work));
    TEST_ASSERT_EQUAL_UINT(1u, s_runs.runs);
    TEST_ASSERT_FALSE(cli_git_work_ended(&s_waits.work));
    EMBED_ATOMIC_STORE(&s_waits.goes_on, 1u);
    TEST_ASSERT_TRUE(cli_git_work_waited(&s_waits.work));
    // nothing goes on, and there is nothing to wait for
    TEST_ASSERT_FALSE(cli_git_work_waited(&s_waits.work));
}

void test_a_work_that_ended_begins_again(void)
{
    static Held s_held;
    held_ready(&s_held);
    EMBED_ATOMIC_STORE(&s_held.goes_on, 1u);
    s_held.work.woken = EMBED_NULL;
    for (unsigned int at = 0u; at < 40u; at += 1u)
    {
        TEST_ASSERT_TRUE(cli_git_work_begin(&s_held.work));
        TEST_ASSERT_TRUE(cli_git_work_waited(&s_held.work));
    }
    TEST_ASSERT_EQUAL_UINT(40u, s_held.runs);
}
