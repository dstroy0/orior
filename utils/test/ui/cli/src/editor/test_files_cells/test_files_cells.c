// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_cells.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_cells.c
//
// Its cases come from the first suite test_pool.
//
// test_pool.c: the memory pool: a pool emptied for a request is idle, a cell is counted to the owner named and
// listed in the audit, a take past the pool is refused, the owner table holds the owners declared, a file of whole
// pages in a cell is measured and searched past its end, and a movable cell moves at a quiet time with its bytes. The
// cases run in source order: the mover's is last, the pool not being made anew once the option is assigned
#include "embed_types.h"
#include "ui/cli/src/code/symbols.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PAGE 4096ULL

static unsigned long long s_pool;

static unsigned long long s_persistent;

static unsigned long long s_temporary;

static char s_bytes[2u * PAGE];

static char s_folder[CLI_PATH_MAX_LEN];

// the pool made anew at its full size, which resets the peaks
static void pool_created_anew(void)
{
    cli_plugins_languages_end();
    TEST_ASSERT_TRUE(cli_pool_made(CLI_POOL_BYTES));
}

// the tiers' peaks read into s_pool, s_persistent and s_temporary
static void peaks_read(void)
{
    cli_pool_report(&s_pool, &s_persistent, &s_temporary);
}

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("pool", s_folder);
    for (unsigned long long at = 0ULL; at < sizeof(s_bytes); at += 1ULL)
    {
        // a character of the alphabet
        s_bytes[at] = (char)('a' + (at % 26ULL));
    }
}

void tearDown(void)
{
    cli_unity_parsed_released();
}

void test_a_list_is_sorted_and_its_reserve_list_stays_out_of_the_persistent_tier(void)
{
    CliFiles files;
    pool_created_anew();
    TEST_ASSERT_TRUE(EMBED_CALL(cli_files_bytes_internal.work_init, CliFilesBytesCtx, .files = &files, .count = 2ULL,
                                .bytes = 8ULL));
    (void)EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &files, .path = "b",
                     .length = 1ULL);
    (void)EMBED_CALL(cli_files_path_length_internal.put, CliFilesPathLengthCtx, .files = &files, .path = "a",
                     .length = 1ULL);
    peaks_read();
    const unsigned long long list_entries = s_persistent;
    const int sorted = EMBED_CALL(cli_files_bytes_internal.sort, CliFilesBytesCtx, .files = &files);
    const unsigned long long first = files.start[0];
    peaks_read();
    EMBED_CALL(cli_files_bytes_internal.clear, CliFilesBytesCtx, .files = &files);
    TEST_ASSERT_TRUE(sorted);
    TEST_ASSERT_EQUAL_UINT64(2ULL, first);
    TEST_ASSERT_EQUAL_UINT64(list_entries, s_persistent);
}
