// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cli_profile.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/debug/debug_session.c
#include "includes/develop/runner/runner.h"
#include "includes/develop/toolchains/toolchains.h"
#include "ui/cli/src/debug/debug_session.c"
#include "ui/cli/src/debug/debug_session_launch.c"
#include "ui/cli/src/debug/debug_session_processes.c"
#include "ui/cli/src/debug/debug_session_requests.c"
#include "ui/cli/src/debug/debug_start.h"
#include "ui/cli/src/debug/profile.h"
#include "ui/cli/src/tests/test_runs.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// the reports of a profile, each after the last, and the wake that each report moves
static char s_profile_reports[1u << 16u];

static unsigned long long s_profile_reports_at;

static Wake s_profile_wake = WAKE_INIT;

// The reports as the profile gives them: a ticket ring of embedded_types over its places, behind its turnstiles, as
// profile_pane.c holds them. The reader of the output and the reader of the errors each push a report's cell under the
// next ticket. The test alone pops them in order, and it alone reads and writes the next ticket that it pops
#define PROFILE_REPORTS_SHIFT 8u

static EmbedTicketRingSlot s_profile_report_slots[1u << PROFILE_REPORTS_SHIFT];

static EmbedTicketRing s_profile_report_ring = {.mask = (1u << PROFILE_REPORTS_SHIFT) - 1u,
                                                .slots = s_profile_report_slots};

static EmbedTurnstiles s_profile_report_turnstiles;

static embed_atomic_u32 s_profile_report_ticket;

static embed_u32 s_profile_report_taken;

static Wake s_profile_room_wake = WAKE_INIT;

// A report of the profile, its size and then its text, in a movable cell of its own. The reader's thread pushes it on
// the ring under the next ticket. The reader waits while the place of the ticket holds the ticket of one lap before.
// Then the test wakes. The code passes over a report that the cells cannot meet
static void profile_reported(const EachJsonSizeCfg *args)
{
    const unsigned long long size = args->size;
    const unsigned long long bytes = EMBED_SIZEOF(size) + size;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_checks_owner);
    const int written =
        (cell != EMBED_NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &size, .bytes = EMBED_SIZEOF(size)}) &&
        ((size == 0ULL) || g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                               .cell = cell, .offset = EMBED_SIZEOF(size), .src = args->json, .bytes = size}));
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_checks_owner);
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_profile_report_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_profile_room_wake);
        if (ticket_order_room(&s_profile_report_ring, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_profile_room_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_profile_report_turnstiles, address,
                     &s_profile_report_ring, stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_profile_report_turnstiles, address,
                     &s_profile_report_ring, stamp, (void *)(embed_word)cell, &found);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_profile_wake);
}

// Each report on the ring popped in order and put after the reports so far, each on a line. Its cell goes back, and
// the ring releases its place
static void profile_reports_read(void)
{
    embed_word stamp = 0u;
    while (ticket_order_pushed(&s_profile_report_ring, s_profile_report_taken, &stamp))
    {
        // Explicit cast carries the address of a local of this thread as the place that the passes enter at
        const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
        void *popped = EMBED_NULL;
        embed_u64 found = 0u;
        (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_profile_report_turnstiles, address,
                         &s_profile_report_ring, stamp, &popped, &found);
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_profile_report_turnstiles,
                         &s_profile_report_ring, stamp, &found);
        s_profile_report_taken += 1u;
        // the reader that waits for the room of its place
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_profile_room_wake);
        // Explicit cast reads the job of the place as the token of the cell that the reader pushed
        const CarcerMovableEntry *const cell = (const CarcerMovableEntry *)popped;
        unsigned long long size = 0ULL;
        const unsigned long long room = EMBED_SIZEOF(s_profile_reports) - 1ULL - s_profile_reports_at;
        if ((cell != EMBED_NULL) &&
            g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &size, .bytes = EMBED_SIZEOF(size)}) &&
            (size < room) &&
            ((size == 0ULL) ||
             g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = cell,
                                                                    .offset = EMBED_SIZEOF(size),
                                                                    .dst = s_profile_reports + s_profile_reports_at,
                                                                    .bytes = size})))
        {
            s_profile_reports_at += size;
            s_profile_reports[s_profile_reports_at] = '\n';
            s_profile_reports_at += 1ULL;
        }
        (void)g_platform_guard->movable_buf_release(cell, g_checks_owner);
    }
}

void test_a_profile_reports_what_the_program_wrote_and_then_its_end(void)
{
    char python[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_test_runs.test_python, CliTestRunsCfg, .python = python))
    {
        TEST_IGNORE_MESSAGE("no Python on this machine");
    }
    char dir[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    cli_unity_folder("debug_profile", dir);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = "said.py", .joined = path);
    static const char s_program[] = "import sys\nprint('out here')\nprint('err here', file=sys.stderr)\n";
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                .bytes = s_program, .size = CLI_UNITY_LENGTH(s_program)));
    s_profile_reports_at = 0ULL;
    char why[512];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_profile.start, CliProfileCfg, .root = dir, .file = path, .remote = EMBED_NULL,
                                .sink = (CliJsonSink){profile_reported, EMBED_NULL}, .err_msg = &err_msg));
    // the end comes after both readers of the program ended, the reader of its errors waited on its ticket
    const unsigned long long until = clock_milliseconds() + 60000ULL;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_profile_wake);
        profile_reports_read();
        s_profile_reports[s_profile_reports_at] = '\0';
        const unsigned long long now = clock_milliseconds();
        if ((cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                            .cap = EMBED_SIZEOF(s_profile_reports),
                                            .other = "\"type\":\"done\"",
                                            .other_cap = POOL_BYTES}) != EMBED_NULL) ||
            (now >= until))
        {
            break;
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_profile_wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                                        .cap = EMBED_SIZEOF(s_profile_reports),
                                                        .other = "out here",
                                                        .other_cap = POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                                        .cap = EMBED_SIZEOF(s_profile_reports),
                                                        .other = "err here",
                                                        .other_cap = POOL_BYTES}));
    TEST_ASSERT_NOT_NULL(cellul.find(&(CatenaFinitaCfg){.src = s_profile_reports,
                                                        .cap = EMBED_SIZEOF(s_profile_reports),
                                                        .other = "The run ended.",
                                                        .other_cap = POOL_BYTES}));
}
