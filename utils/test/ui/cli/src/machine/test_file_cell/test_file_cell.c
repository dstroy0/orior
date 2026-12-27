// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_cell.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/machine/file_cell.c
//
// Its cases come from the first suites test_pool and test_file_cell.
//
// test_pool.c: the memory pool: a pool emptied for a request is idle, a cell is counted to the owner named and
// listed in the audit, a take past the pool is refused, the owner table holds the owners declared, a file of whole
// pages in a cell is measured and searched past its end, and a movable cell moves at a quiet time with its bytes. The
// cases run in source order: the mover's is last, the pool not being made anew once the option is assigned
#include "embed_types.h"
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/pool/pool.h"
#include "includes/develop/code/symbols.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/symbols_internal.h"
#include "ui/cli/src/editor/files.h"
#include "ui/cli/src/editor/files_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#define PAGE 4096ULL

static char s_bytes[2u * PAGE];

static char s_folder[PATH_MAX_LEN];

// a file of `pages` pages stored in a cell is whole, measured to its end, and searched without reading past it
static void assert_full_text_pages(const char *name, unsigned int pages)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = name, .joined = path);
    TEST_ASSERT_TRUE(EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = path, .bytes = s_bytes,
                                .size = pages * PAGE, .fresh = 1));
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_EQUAL_UINT64(pages * PAGE, size);
    TEST_ASSERT_EQUAL_UINT64(pages * PAGE,
                             cellul.len(&(CatenaFinitaCfg){.src = (const char *)bytes, .cap = POOL_BYTES}));
    TEST_ASSERT_NULL(cellul.chr(&(CatenaFinitaCfg){.src = (const char *)bytes, .cap = POOL_BYTES, .byte = '!'}));
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_checks_owner);
}

static void pool_set_up(void)
{
    cli_unity_begun();
    cli_unity_folder("pool", s_folder);
    for (unsigned long long at = 0ULL; at < EMBED_SIZEOF(s_bytes); at += 1ULL)
    {
        // a character of the alphabet
        s_bytes[at] = (char)('a' + (at % 26ULL));
    }
}

static void pool_tear_down(void)
{
    cli_unity_parsed_released();
}

void test_a_file_of_one_page_ends_where_the_file_ends(void)
{
    assert_full_text_pages("one.txt", 1u);
}

void test_a_file_of_two_pages_ends_where_the_file_ends(void)
{
    assert_full_text_pages("two.txt", 2u);
}

// ---- the cases of the first suite test_file_cell ----

static const char s_text[] = "the bytes of a file";

static char s_path[PATH_MAX_LEN];

static char s_empty[PATH_MAX_LEN];

static char s_missing[PATH_MAX_LEN];

static char s_broken[PATH_MAX_LEN];

static unsigned long long s_size;

// `count` bytes from `bytes`, at max the slack, are zero
static void assert_zero(const unsigned char *bytes, unsigned long long count)
{
    static const unsigned char s_zeros[FILE_SLACK];
    TEST_ASSERT_EQUAL_MEMORY(s_zeros, bytes, (embed_word)count);
}

static void file_cell_set_up(void)
{
    char folder[PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("file_cell", folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "text.txt", .joined = s_path);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "empty.txt", .joined = s_empty);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "missing.txt", .joined = s_missing);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "broken.txt", .joined = s_broken);
    TEST_ASSERT_TRUE(EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = s_path, .bytes = s_text,
                                .size = EMBED_SIZEOF(s_text) - 1u, .fresh = 1));
    TEST_ASSERT_TRUE(EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = s_empty, .bytes = "",
                                .size = 0ULL, .fresh = 1));
    TEST_ASSERT_TRUE(EMBED_CALL(path_bytes_internal.file_append, PathBytesCtx, .path = s_broken, .bytes = "a\xff",
                                .size = 2ULL, .fresh = 1));
    s_size = 1ULL;
}

static void file_cell_tear_down(void)
{
}

void test_a_files_size_is_answered(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = s_path, .size_pointer = &s_size));
    TEST_ASSERT_EQUAL_UINT64(EMBED_SIZEOF(s_text) - 1u, s_size);
}

void test_a_file_reads_complete_into_a_cell_that_held_other_bytes(void)
{
    const unsigned long long dirty = EMBED_SIZEOF(s_text) - 1ULL + FILE_SLACK;
    unsigned char *const used = g_platform_guard->temporary_buf_alloc(dirty, g_checks_owner);
    memor.set(&(MemoriaCfg){.dst = used, .val = 0xa5, .bytes = (embed_word)dirty});
    g_platform_guard->buf_release(used, g_checks_owner);
    TEST_ASSERT_TRUE(EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = s_path, .size_pointer = &s_size));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(s_size + FILE_SLACK, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    unsigned long long read = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = s_path, .from = 0ULL,
                                .bytes_bytes = cell, .count_u64 = s_size, .got = &read));
    TEST_ASSERT_EQUAL_UINT64(s_size, read);
    TEST_ASSERT_EQUAL_MEMORY(s_text, cell, (embed_word)s_size);
    g_platform_guard->buf_release(cell, g_checks_owner);
}

void test_a_released_cell_comes_off_the_callers_owner(void)
{
    const embed_word before = mmgr_owner_in_use(g_checks_owner);
    TEST_ASSERT_TRUE(EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = s_path, .size_pointer = &s_size));
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(s_size + FILE_SLACK, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    g_platform_guard->buf_release(cell, g_checks_owner);
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_checks_owner));
}

void test_an_empty_file_has_size_zero(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = s_empty, .size_pointer = &s_size));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_size);
}

void test_an_empty_file_reads_no_bytes(void)
{
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(FILE_SLACK, g_checks_owner);
    TEST_ASSERT_NOT_NULL(cell);
    unsigned long long read = 1ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = s_empty, .from = 0ULL,
                                .bytes_bytes = cell, .count_u64 = 0ULL, .got = &read));
    TEST_ASSERT_EQUAL_UINT64(0ULL, read);
    g_platform_guard->buf_release(cell, g_checks_owner);
}

void test_a_missing_file_has_no_size(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = s_missing, .size_pointer = &s_size));
}

void test_a_file_read_complete_is_in_its_cell(void)
{
    unsigned char *const whole = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_path,
                                            .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(whole);
    CLI_TEST_ASSERT_TEXT(s_text, whole, s_size);
    g_platform_guard->buf_release((void *)(embed_word)whole, (g_checks_owner));
}

void test_a_file_read_complete_is_followed_by_zero_slack(void)
{
    unsigned char *const whole = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_path,
                                            .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(whole);
    assert_zero(whole + s_size, FILE_SLACK);
    g_platform_guard->buf_release((void *)(embed_word)whole, (g_checks_owner));
}

void test_a_file_read_complete_counts_to_the_named_owner_until_released(void)
{
    const embed_word before = mmgr_owner_in_use(g_checks_owner);
    unsigned char *const whole = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_path,
                                            .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_GREATER_THAN_UINT64(before, mmgr_owner_in_use(g_checks_owner));
    g_platform_guard->buf_release((void *)(embed_word)whole, (g_checks_owner));
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_checks_owner));
}

void test_a_piece_contains_the_bytes_requested_for(void)
{
    unsigned char *const piece =
        EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = s_path, .from = 4ULL, .count_u64 = 5ULL,
                   .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(piece);
    CLI_TEST_ASSERT_TEXT("bytes", piece, s_size);
    g_platform_guard->buf_release((void *)(embed_word)piece, (g_checks_owner));
}

void test_a_piece_end_the_end_is_shorter_with_zero_slack(void)
{
    // a larger cell lands over the word before the one just released, which an allocation does not zero: the read
    // zeroes the slack
    unsigned char *const piece =
        EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = s_path, .from = 4ULL, .count_u64 = 5ULL,
                   .size_pointer = &s_size, .owner = g_checks_owner);
    g_platform_guard->buf_release((void *)(embed_word)piece, (g_checks_owner));
    unsigned char *const end = EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = s_path,
                                          .from = EMBED_SIZEOF(s_text) - 3u, .count_u64 = 64ULL,
                                          .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(end);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_size);
    assert_zero(end + s_size, FILE_SLACK);
    g_platform_guard->buf_release((void *)(embed_word)end, (g_checks_owner));
}

void test_an_empty_file_read_complete_has_no_bytes(void)
{
    unsigned char *const nothing = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_empty,
                                              .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(nothing);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_size);
    assert_zero(nothing, FILE_SLACK);
    g_platform_guard->buf_release((void *)(embed_word)nothing, (g_checks_owner));
}

void test_a_missing_file_read_complete_is_null_with_size_zero(void)
{
    TEST_ASSERT_NULL(EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_missing,
                                .size_pointer = &s_size, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_size);
}

void test_releasing_null_changes_nothing(void)
{
    const embed_word before = mmgr_owner_in_use(g_checks_owner);
    g_platform_guard->buf_release((void *)(embed_word)EMBED_NULL, (g_checks_owner));
    TEST_ASSERT_EQUAL_UINT64(before, mmgr_owner_in_use(g_checks_owner));
}

void test_bytes_that_are_not_utf8_are_refused(void)
{
    TEST_ASSERT_NULL(EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = s_broken,
                                .size_pointer = &s_size, .owner = g_checks_owner));
}

void test_bytes_that_are_utf8_are_read(void)
{
    unsigned char *const characters = EMBED_CALL(path_internal.file_alloc_utf8, CommandLinePathCtx, .path = s_path,
                                                 .size_pointer = &s_size, .owner = g_checks_owner);
    TEST_ASSERT_NOT_NULL(characters);
    g_platform_guard->buf_release((void *)(embed_word)characters, (g_checks_owner));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_pool[] = {"test_a_file_of_one_page_ends_where_the_file_ends",
                                             "test_a_file_of_two_pages_ends_where_the_file_ends", EMBED_NULL};
static const char *const s_fixture_file_cell[] = {"test_a_files_size_is_answered",
                                                  "test_a_file_reads_complete_into_a_cell_that_held_other_bytes",
                                                  "test_a_released_cell_comes_off_the_callers_owner",
                                                  "test_an_empty_file_has_size_zero",
                                                  "test_an_empty_file_reads_no_bytes",
                                                  "test_a_missing_file_has_no_size",
                                                  "test_a_file_read_complete_is_in_its_cell",
                                                  "test_a_file_read_complete_is_followed_by_zero_slack",
                                                  "test_a_file_read_complete_counts_to_the_named_owner_until_released",
                                                  "test_a_piece_contains_the_bytes_requested_for",
                                                  "test_a_piece_end_the_end_is_shorter_with_zero_slack",
                                                  "test_an_empty_file_read_complete_has_no_bytes",
                                                  "test_a_missing_file_read_complete_is_null_with_size_zero",
                                                  "test_releasing_null_changes_nothing",
                                                  "test_bytes_that_are_not_utf8_are_refused",
                                                  "test_bytes_that_are_utf8_are_read",
                                                  EMBED_NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != EMBED_NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_pool))
    {
        pool_set_up();
    }
    if (fixture_holds(s_fixture_file_cell))
    {
        file_cell_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_pool))
    {
        pool_tear_down();
    }
    if (fixture_holds(s_fixture_file_cell))
    {
        file_cell_tear_down();
    }
}
