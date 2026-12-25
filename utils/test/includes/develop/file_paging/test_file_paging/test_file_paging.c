// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_paging.c: the cases of one module, named below.
// Each call of the module gets a case that shows what it does. The module:
// includes/develop/file_paging/file_paging_index.c, file_paging_lines.c and file_paging_edit.c
//
// A file opens and its index reads. Its lines read from anywhere, across the starts that the index records. A put
// takes the place of the lines that it reaches, and a later put cuts the piece of an earlier one. A write gives the
// file's bytes with every put in place.
//
// The code refuses a put past the text. A file opened with no shadow reads, and
// the code refuses each put to it. A close removes the shadow
#include "includes/develop/file_paging/file_paging.h"
#include "includes/platform/owners.h"
#include "memoria_operor/memoria_operor.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_folder[PLATFORM_PATH_BYTES];

static char s_text[1u << 17u];

static FilePaged s_paged;

static int s_open;

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_paging", s_folder);
}

void tearDown(void)
{
    if (s_open)
    {
        EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
        s_open = 0;
    }
}

// the path of `name` in the suite's folder, into `path`
static void path_joined(const char *name, char *path)
{
    VerbaLinea line = {path, PLATFORM_PATH_BYTES, 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

// the file `name` written with `size` bytes of `text`, open paged with its shadow beside it and its index read whole
static void file_opened(const char *name, const char *text, unsigned long long size)
{
    char path[PLATFORM_PATH_BYTES];
    char shadow[PLATFORM_PATH_BYTES];
    path_joined(name, path);
    path_joined("shadow.~", shadow);
    TEST_ASSERT_TRUE(platform_file_written(path, text, size));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = shadow, .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
}

// the line `at` of the open file is `text`
static void line_is(unsigned long long at, const char *text)
{
    FilePageLines lines = {0};
    lines.owner = g_checks_owner;
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged,
                                                     .from = at, .to = at + 1ULL, .lines = &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_PATH_BYTES});
    TEST_ASSERT_EQUAL_UINT64(size, lines.length[0]);
    // Unity refuses a compare of no bytes, and an empty line has none to compare
    if (size != 0ULL)
    {
        TEST_ASSERT_EQUAL_MEMORY(text, lines.text + lines.start[0], size);
    }
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

// the lines of the open file in all, with the index whole
static unsigned long long total_whole(void)
{
    int done = 0;
    const unsigned long long total = EMBED_CALL(file_paging_total, FilePagingCfg, .paged = &s_paged, .done = &done);
    TEST_ASSERT_TRUE(done);
    return total;
}

// the put of `text` in place of the lines from `from` to before `to`
static FilePageAnswer put(unsigned long long from, unsigned long long to, const char *text)
{
    return EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged, .from = from, .to = to, .text = text,
                      .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = PLATFORM_PATH_BYTES}));
}

void test_a_file_opened_is_indexed_to_its_lines_and_one_after_its_last_newline(void)
{
    file_opened("three.txt", "a\nb\nc\n", 6ULL);
    TEST_ASSERT_EQUAL_UINT64(4ULL, EMBED_CALL(file_paging_indexed, FilePagingCfg, .paged = &s_paged));
    TEST_ASSERT_EQUAL_UINT64(4ULL, total_whole());
    line_is(0ULL, "a");
    line_is(2ULL, "c");
    line_is(3ULL, "");
}

void test_lines_read_across_the_starts_that_the_index_records_lose_their_carriage_return(void)
{
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    for (unsigned int number = 0u; number < 5000u; number += 1u)
    {
        mmgr_line_put(&text, "line ");
        mmgr_line_decimal(&text, number, 1u);
        mmgr_line_put(&text, "\r\n");
    }
    file_opened("lines.txt", s_text, text.at);
    TEST_ASSERT_EQUAL_UINT64(5001ULL, total_whole());
    line_is(0ULL, "line 0");
    line_is(1023ULL, "line 1023");
    line_is(1024ULL, "line 1024");
    line_is(4999ULL, "line 4999");
}

void test_a_put_takes_the_place_of_the_lines_it_reaches(void)
{
    file_opened("put.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "one");
    line_is(1ULL, "TWO");
    line_is(2ULL, "zwei");
    line_is(3ULL, "three");
    line_is(4ULL, "");
}

void test_a_later_put_cuts_the_piece_of_an_earlier_put(void)
{
    file_opened("cut.txt", "one\ntwo\nthree\n", 14ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(2ULL, 3ULL, "drei\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(1ULL, "TWO");
    line_is(2ULL, "drei");
    line_is(3ULL, "three");
}

void test_a_put_at_the_head_and_before_the_last_line_adds_lines_there(void)
{
    file_opened("ends.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 0ULL, "zero\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(3ULL, 3ULL, "three\n"));
    TEST_ASSERT_EQUAL_UINT64(5ULL, total_whole());
    line_is(0ULL, "zero");
    line_is(1ULL, "one");
    line_is(3ULL, "three");
    line_is(4ULL, "");
}

void test_a_write_gives_the_file_with_every_put_in_place_and_its_own_end_of_line(void)
{
    file_opened("written.txt", "one\r\ntwo\r\nthree\r\n", 17ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(1ULL, 2ULL, "TWO\nzwei\n"));
    char out[PLATFORM_PATH_BYTES];
    path_joined("out.txt", out);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_write, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = out, .owner = g_checks_owner));
    char read[64];
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(out, read, sizeof(read), &size));
    TEST_ASSERT_EQUAL_UINT64(23ULL, size);
    TEST_ASSERT_EQUAL_MEMORY("one\r\nTWO\r\nzwei\r\nthree\r\n", read, 23u);
}

void test_a_put_past_the_text_is_refused_and_changes_nothing(void)
{
    file_opened("past.txt", "one\ntwo\n", 8ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, put(4ULL, 5ULL, "x\n"));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_PAST_TEXT, put(2ULL, 1ULL, "x\n"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(1ULL, "two");
}

void test_a_file_opened_with_no_shadow_reads_and_refuses_each_put(void)
{
    char path[PLATFORM_PATH_BYTES];
    path_joined("read_only.txt", path);
    TEST_ASSERT_TRUE(platform_file_written(path, "one\ntwo\n", 8ULL));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged,
                                                     .path = path, .shadow = "", .owner = g_checks_owner));
    s_open = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged);
    line_is(1ULL, "two");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_SHADOW_UNWRITTEN, put(0ULL, 1ULL, "uno\n"));
    TEST_ASSERT_EQUAL_UINT64(3ULL, total_whole());
    line_is(0ULL, "one");
}

void test_a_close_removes_the_shadow_that_a_put_wrote(void)
{
    file_opened("closed.txt", "one\n", 4ULL);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, put(0ULL, 1ULL, "uno\n"));
    char shadow[PLATFORM_PATH_BYTES];
    path_joined("shadow.~", shadow);
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_size(shadow, &size));
    TEST_ASSERT_EQUAL_UINT64(4ULL, size);
    EMBED_CALL(file_paging_close, FilePagingCfg, .paged = &s_paged);
    s_open = 0;
    TEST_ASSERT_FALSE(platform_file_size(shadow, &size));
}
