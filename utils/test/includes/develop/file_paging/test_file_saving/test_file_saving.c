// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_file_saving.c: the cases of one source, named below.
// Each call of the source gets a case that shows what it does. The source:
// includes/develop/file_paging/file_saving.c
//
// A save puts the text into its file, and an edit in the time of the save stays in the text. A change of the file on
// the disk changes no line of a text that has an edit. A refusal leaves the file and the text. Two texts of one file
// with ends of their own write no file of each other
#include "includes/develop/file_paging/file_saving.h"
#include "includes/platform/owners.h"
#include "memoria_operor/memoria_operor.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the longest wait for the end of a save or of a copy
#define SAVING_WAIT_MS 20000ULL

// the two texts of the cases: the paged file and the record of its save
#define SAVING_TEXTS 2u

static char s_folder[PLATFORM_PATH_BYTES];

static char s_path[PLATFORM_PATH_BYTES];

static char s_read[4096];

static FilePaged s_paged[SAVING_TEXTS];

static FileSaving s_saving[SAVING_TEXTS];

static int s_open[SAVING_TEXTS];

// the ends of the names beside the file, for each text its shadow, its file before and its new file
static const char *const s_ending[SAVING_TEXTS][3] = {{".~a", ".~a.before", ".a.new"}, {".~b", ".~b.before", ".b.new"}};

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("file_saving", s_folder);
}

// the text let go, with no file of it left beside its own
static void text_let_go(unsigned int text)
{
    EMBED_CALL(file_saving_close, FileSavingCfg, .saving = &s_saving[text]);
    s_open[text] = 0;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        char beside[PLATFORM_PATH_BYTES];
        unsigned long long size = 0ULL;
        TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path,
                                    .ending = s_ending[text][at], .adjacent = beside,
                                    .capacity = EMBED_SIZEOF(beside)));
        TEST_ASSERT_FALSE_MESSAGE(platform_file_size(beside, &size), beside);
    }
}

void tearDown(void)
{
    for (unsigned int text = 0u; text < SAVING_TEXTS; text += 1u)
    {
        if (s_open[text])
        {
            EMBED_CALL(file_saving_close, FileSavingCfg, .saving = &s_saving[text]);
            s_open[text] = 0;
        }
    }
}

// the file of the cases written with `text`
static void file_put(const char *text)
{
    VerbaLinea line = {s_path, EMBED_SIZEOF(s_path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/saved.txt");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(platform_file_written(s_path, text, CLI_UNITY_LENGTH(text)));
}

// the file open as the text `text`, with its index whole
static void text_opened(unsigned int text)
{
    char shadow[PLATFORM_PATH_BYTES];
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[text][0],
                                .adjacent = shadow, .capacity = EMBED_SIZEOF(shadow)));
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_opened, FileSavingOpenCfg, .saving = &s_saving[text],
                                .paged = &s_paged[text], .path = s_path, .ending_before = s_ending[text][1],
                                .ending_next = s_ending[text][2], .shared = 1));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_open, FilePagingOpenCfg, .paged = &s_paged[text],
                                                     .path = s_path, .shadow = shadow, .owner = g_checks_owner));
    s_open[text] = 1;
    EMBED_CALL(file_paging_index_read, FilePagingCfg, .paged = &s_paged[text]);
}

// the line `at` of the text put as `line`, which ends in "\n"
static void line_put(unsigned int text, unsigned long long at, const char *line)
{
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &s_saving[text]));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE,
                          EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged[text], .from = at,
                                     .to = at + 1ULL, .text = line, .size = CLI_UNITY_LENGTH(line)));
}

static void line_is(unsigned int text, unsigned long long at, const char *expected)
{
    FilePageLines lines = {.owner = g_checks_owner};
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_lines_get, FilePagingReadCfg, .paged = &s_paged[text],
                                                     .from = at, .to = at + 1ULL, .lines = &lines));
    TEST_ASSERT_EQUAL_UINT64(1ULL, lines.count);
    CLI_TEST_ASSERT_TEXT(expected, lines.text + lines.start[0], lines.length[0]);
    EMBED_CALL(file_paging_lines_free, FilePagingLinesCfg, .lines = &lines);
}

static void file_is(const char *expected)
{
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(s_path, s_read, EMBED_SIZEOF(s_read), &size));
    CLI_TEST_ASSERT_TEXT(expected, s_read, size);
}

// how the save of the text ended, after the wait for it
static FileSavingState save_ended(unsigned int text)
{
    FileSavingState state = FILE_SAVING_GOES_ON;
    const unsigned long long until = clock_milliseconds() + SAVING_WAIT_MS;
    while ((state == FILE_SAVING_GOES_ON) && (clock_milliseconds() < until))
    {
        state = EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[text]);
        platform_paused(1u);
    }
    return state;
}

void test_a_path_beside_a_file_is_in_its_folder_and_fits_or_is_refused(void)
{
    char beside[16];
    TEST_ASSERT_TRUE(file_saving_adjacent(&(FileSavingPathCfg){
        .path = "a/b\\c.txt", .ending = ".~", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
    TEST_ASSERT_EQUAL_STRING("a/b\\.c.txt.~", beside);
    TEST_ASSERT_TRUE(file_saving_adjacent(
        &(FileSavingPathCfg){.path = "c.txt", .ending = ".~", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
    TEST_ASSERT_EQUAL_STRING(".c.txt.~", beside);
    TEST_ASSERT_FALSE(file_saving_adjacent(&(FileSavingPathCfg){
        .path = "a/b/longer.txt", .ending = ".before", .adjacent = beside, .capacity = EMBED_SIZEOF(beside)}));
}

void test_a_save_run_puts_the_text_into_its_file(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 1ULL, "TWO\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_NONE, EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[0]));
    file_is("one\nTWO\n");
    line_is(0u, 1ULL, "TWO");
    // the text goes on from the new file, and a second save has a second edit
    line_put(0u, 0ULL, "ONE\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("ONE\nTWO\n");
    text_let_go(0u);
}

// the worker waits after its write until the case lets it go on, for SAVING_WAIT_MS at most
static embed_atomic_u32 s_goes_on;
static embed_atomic_u32 s_told;

static void written_waited(const FileSavingWrittenCfg *args)
{
    unsigned long long size = 0ULL;
    // the file is there with the new one beside it, and the caller gave the context
    const int beside = platform_file_size(args->file, &size) && platform_file_size(args->adjacent, &size);
    EMBED_ATOMIC_STORE(&s_told, (beside && (args->context == s_folder)) ? 1u : 0u);
    const unsigned long long until = clock_milliseconds() + SAVING_WAIT_MS;
    while ((EMBED_ATOMIC_LOAD(&s_goes_on) == 0u) && (clock_milliseconds() < until))
    {
        platform_paused(1u);
    }
}

void test_an_edit_in_the_time_of_a_save_stays_in_the_text_and_out_of_the_file(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    EMBED_ATOMIC_STORE(&s_goes_on, 0u);
    EMBED_ATOMIC_STORE(&s_told, 0u);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_begin, FileSavingCfg, .saving = &s_saving[0],
                                                     .written = written_waited, .context = s_folder));
    // a put with no call of file_saving_edit counts as an edit too
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_paging_put, FilePagingPutCfg, .paged = &s_paged[0],
                                                     .from = 1ULL, .to = 2ULL, .text = "TWO\n", .size = 4ULL));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_GOES_ON, EMBED_CALL(file_saving_state, FileSavingCfg, .saving = &s_saving[0]));
    EMBED_ATOMIC_STORE(&s_goes_on, 1u);
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_DONE, save_ended(0u));
    TEST_ASSERT_EQUAL_UINT32(1u, EMBED_ATOMIC_LOAD(&s_told));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_NONE, save_ended(0u));
    file_is("ONE\ntwo\n");
    line_is(0u, 0ULL, "ONE");
    line_is(0u, 1ULL, "TWO");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("ONE\nTWO\n");
    text_let_go(0u);
}

void test_a_change_of_the_file_changes_no_line_of_a_text_with_an_edit(void)
{
    file_put("one\ntwo\nthree\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = &s_saving[0]);
    file_put("other\n");
    line_is(0u, 0ULL, "ONE");
    line_is(0u, 1ULL, "two");
    line_is(0u, 2ULL, "three");
    text_let_go(0u);
    file_is("other\n");
}

void test_an_edit_of_a_file_that_changed_is_refused(void)
{
    file_put("one\ntwo\n");
    text_opened(0u);
    file_put("zero\none\ntwo\n");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_CHANGED, EMBED_CALL(file_saving_edit, FileSavingCfg, .saving = &s_saving[0]));
    text_let_go(0u);
}

void test_a_save_that_cannot_write_or_move_leaves_the_file_and_the_text(void)
{
    char beside[PLATFORM_PATH_BYTES];
    file_put("one\ntwo\n");
    text_opened(0u);
    line_put(0u, 0ULL, "ONE\n");
    // a folder has the name of the new file
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[0][2],
                                .adjacent = beside, .capacity = EMBED_SIZEOF(beside)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNWRITTEN, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_STEP_WRITE, s_saving[0].step);
    file_is("one\ntwo\n");
    line_is(0u, 0ULL, "ONE");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    // a folder has the name of the file before, which an edit in the time of the save asks for
    TEST_ASSERT_TRUE(EMBED_CALL(file_saving_adjacent, FileSavingPathCfg, .path = s_path, .ending = s_ending[0][1],
                                .adjacent = beside, .capacity = EMBED_SIZEOF(beside)));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = beside));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_begin, FileSavingCfg, .saving = &s_saving[0]));
    line_put(0u, 1ULL, "TWO\n");
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_REFUSED, save_ended(0u));
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_UNWRITTEN, s_saving[0].answer);
    TEST_ASSERT_EQUAL_INT(FILE_SAVING_STEP_BESIDE, s_saving[0].step);
    TEST_ASSERT_NOT_EQUAL_UINT32(0u, s_saving[0].error);
    file_is("ONE\ntwo\n");
    line_is(0u, 1ULL, "TWO");
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = beside));
    text_let_go(0u);
}

void test_two_texts_of_one_file_write_no_file_of_each_other(void)
{
    file_put("one\ntwo\nthree\n");
    text_opened(0u);
    text_opened(1u);
    line_put(0u, 0ULL, "A\n");
    line_put(1u, 1ULL, "B\n");
    // the second text has its copy of the file before the first one saves
    EMBED_CALL(file_saving_ended, FileSavingCfg, .saving = &s_saving[1]);
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[0]));
    file_is("A\ntwo\nthree\n");
    line_is(0u, 0ULL, "A");
    line_is(1u, 0ULL, "one");
    line_is(1u, 1ULL, "B");
    line_is(1u, 2ULL, "three");
    text_let_go(0u);
    line_is(1u, 1ULL, "B");
    TEST_ASSERT_EQUAL_INT(FILE_PAGE_DONE, EMBED_CALL(file_saving_run, FileSavingCfg, .saving = &s_saving[1]));
    file_is("one\nB\nthree\n");
    text_let_go(1u);
}
