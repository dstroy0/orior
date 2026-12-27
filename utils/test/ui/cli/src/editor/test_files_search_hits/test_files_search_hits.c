// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_files_search_hits.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/files_search_hits.c
//
// Its cases come from the first suite test_files.
//
// test_files.c: a paste copies or moves and writes over nothing. A file and a folder go to a tree on another machine
// a part at a time. A file and a folder that come in arrive whole, and each file reports its end. A tree in a folder
// that its repository ignores lists its files from the disk. Git tracks a file in a folder that starts after git's
// view, and not one in an ignored folder
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/command_line/commands.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/editor/files_internal.h"
#include "ui/cli/src/editor/files_search_hits.h"
#include "ui/cli/src/text/base64.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    tree_forgotten();
}

void test_a_workers_lines_are_stored_and_read_back_in_the_order_of_the_files(void)
{
    CliSearchHits stores[2];
    memor.set(&(MemoriaCfg){.dst = stores, .val = 0, .bytes = EMBED_SIZEOF(stores)});
    EMBED_CALL(cli_files_search_hits.hits_put, CliFilesSearchHitsCfg, .hits = &stores[1], .file = 1u, .line = 2ULL,
               .col = 3ULL, .text = (const unsigned char *)"second", .size = 6ULL);
    EMBED_CALL(cli_files_search_hits.hits_put, CliFilesSearchHitsCfg, .hits = &stores[0], .file = 0u, .line = 5ULL,
               .col = 1ULL, .text = (const unsigned char *)"first", .size = 5ULL);
    EMBED_CALL(cli_files_search_hits.hits_put, CliFilesSearchHitsCfg, .hits = &stores[0], .file = 0u, .line = 9ULL,
               .col = 1ULL, .text = (const unsigned char *)"third", .size = 5ULL);
    const CliSearchHit *one =
        EMBED_CALL(cli_files_search_hits.hits_next, CliFilesSearchHitsCfg, .hits = stores, .stores = 2u);
    TEST_ASSERT_NOT_NULL(one);
    TEST_ASSERT_EQUAL_UINT(0u, one->file);
    TEST_ASSERT_EQUAL_UINT64(5ULL, one->line);
    TEST_ASSERT_EQUAL_MEMORY("first", one->text, 5u);
    one = EMBED_CALL(cli_files_search_hits.hits_next, CliFilesSearchHitsCfg, .hits = stores, .stores = 2u);
    TEST_ASSERT_NOT_NULL(one);
    TEST_ASSERT_EQUAL_UINT64(9ULL, one->line);
    one = EMBED_CALL(cli_files_search_hits.hits_next, CliFilesSearchHitsCfg, .hits = stores, .stores = 2u);
    TEST_ASSERT_NOT_NULL(one);
    TEST_ASSERT_EQUAL_UINT(1u, one->file);
    TEST_ASSERT_EQUAL_UINT64(3ULL, one->col);
    TEST_ASSERT_NULL(EMBED_CALL(cli_files_search_hits.hits_next, CliFilesSearchHitsCfg, .hits = stores, .stores = 2u));
}
