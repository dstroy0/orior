// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_query.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/posix_query.c
//
// The cases make a path full within the caller's room. The path is there, or is whole and not there yet, or runs from
// the process's folder. Other cases remove a path. A tree goes whole at any depth, past the 45 levels where a call for
// each level overran a Windows thread's stack. A link in a tree goes while what it leads to stays. A tree with an entry
// that cannot go stays
#include "includes/command_line/cli_internal.h"
#include "includes/system_calls/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#if !defined(_WIN32)
#include "includes/platform/posix/posix_kernel.h"
#endif

static char s_full[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = s_full, .val = 'z', .bytes = sizeof(s_full)});
}

void tearDown(void)
{
}

// `path` made full into s_full of `capacity` bytes: what the call returns
static int full_of(const char *path, unsigned long long capacity)
{
    return EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = path, .full = s_full,
                      .capacity = capacity);
}

void test_a_path_that_is_there_is_made_full_where_it_fits_its_room_with_its_end(void)
{
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query", folder);
    const unsigned long long length = CLI_UNITY_LENGTH(folder);
    // the room holds the path but not its end
    TEST_ASSERT_FALSE(full_of(folder, length));
    TEST_ASSERT_EQUAL_CHAR('z', s_full[0]);
    TEST_ASSERT_TRUE(full_of(folder, length + 1u));
    TEST_ASSERT_EQUAL_STRING(folder, s_full);
}

void test_a_whole_path_not_there_yet_is_kept_where_it_fits_its_room_with_its_end(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a whole path on Windows starts at a drive");
#endif
    static const char s_path[] = "/orior-no-such-folder/x";
    TEST_ASSERT_FALSE(full_of(s_path, sizeof(s_path) - 1u));
    TEST_ASSERT_EQUAL_CHAR('z', s_full[0]);
    TEST_ASSERT_TRUE(full_of(s_path, sizeof(s_path)));
    TEST_ASSERT_EQUAL_STRING(s_path, s_full);
}

void test_a_path_not_there_yet_from_the_processs_folder_fits_its_room_or_gives_none(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a whole path on Windows starts at a drive");
#endif
    TEST_ASSERT_TRUE(full_of("orior-no-such-file", sizeof(s_full)));
    TEST_ASSERT_EQUAL_CHAR('/', s_full[0]);
    CLI_TEST_ASSERT_CONTAINS("/orior-no-such-file", s_full);
    TEST_ASSERT_FALSE(full_of("orior-no-such-file", 4u));
}

// ---- query_remove ----

static int removed(const char *path)
{
    return EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = path);
}

// `path` with `/` and `name` after it, into `out` of CLI_PATH_MAX_LEN bytes
static void joined(const char *path, const char *name, char *out)
{
    VerbaLinea line = {out, CLI_PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, path);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

static int folder_made(const char *path)
{
    return EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
}

void test_a_path_not_there_is_removed_and_a_file_goes(void)
{
    char top[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query_file", top);
    char file[CLI_PATH_MAX_LEN];
    joined(top, "f.txt", file);
    cli_unity_file(top, "f.txt", "f");
    TEST_ASSERT_TRUE(removed(file));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = file));
    TEST_ASSERT_TRUE(removed(file));
    TEST_ASSERT_TRUE(removed(top));
    TEST_ASSERT_FALSE(platform_folder_is(top));
}

void test_a_path_of_characters_past_ascii_is_written_read_copied_renamed_and_removed(void)
{
    // a folder and files of names in Latin, Greek and CJK: UTF-8, which Windows reads only through its UTF-16 calls
    char top[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query_\xc3\xa9t\xc3\xa9", top);
    char written[CLI_PATH_MAX_LEN];
    char copied[CLI_PATH_MAX_LEN];
    char renamed[CLI_PATH_MAX_LEN];
    joined(top, "\xce\xb1\xce\xb2.txt", written);
    joined(top, "\xe6\x96\x87.txt", copied);
    joined(top, "na\xc3\xafve.txt", renamed);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = written,
                                .bytes = "abc", .size = 3ULL));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = written));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_type_internal.modified_set, QueryPathSecondsTypeCtx, .path = written,
                                .seconds_value = 1700000000ULL));
    unsigned long long seconds = 0ULL;
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_path_seconds_internal.modify, QueryPathSecondsCtx, .path = written, .seconds = &seconds));
    TEST_ASSERT_EQUAL_UINT64(1700000000ULL, seconds);
    TEST_ASSERT_TRUE(EMBED_CALL(query_from_internal.file_copy, QueryFromCtx, .from = written, .to = copied));
    TEST_ASSERT_TRUE(EMBED_CALL(query_from_internal.file_rename, QueryFromCtx, .from = copied, .to = renamed));
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = copied));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = renamed));
    // the full path names the folder by its own characters
    TEST_ASSERT_TRUE(full_of(renamed, sizeof(s_full)));
    CLI_TEST_ASSERT_CONTAINS("posix_query_\xc3\xa9t\xc3\xa9", s_full);
    CLI_TEST_ASSERT_CONTAINS("na\xc3\xafve.txt", s_full);
    TEST_ASSERT_TRUE(removed(top));
    TEST_ASSERT_FALSE(platform_folder_is(top));
}

void test_a_tree_deeper_than_a_threads_stack_held_with_a_call_for_each_level_goes_whole(void)
{
    // some 450 levels of one letter. A Windows thread has 1 MiB of stack, which a call of 23 KiB for each level of the
    // removal overran at 45
    char top[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query_deep", top);
    static char s_deep[CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_deep, sizeof(s_deep), 0ULL};
    mmgr_line_put(&line, top);
    unsigned int levels = 0u;
    while (line.at < (QUERY_PATH_MAX_LEN - 64u))
    {
        mmgr_line_put(&line, "/d");
        levels += 1u;
        // files and folders beside the path at a few levels, the files at each end of a listing
        if ((levels % 100u) == 1u)
        {
            TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
            TEST_ASSERT_TRUE(folder_made(s_deep));
            cli_unity_file(s_deep, "a.txt", "a");
            cli_unity_file(s_deep, "z.txt", "z");
            char beside[CLI_PATH_MAX_LEN];
            joined(s_deep, "e", beside);
            TEST_ASSERT_TRUE(folder_made(beside));
        }
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    TEST_ASSERT_TRUE(folder_made(s_deep));
    cli_unity_file(s_deep, "end.txt", "end");
    TEST_ASSERT_TRUE(removed(top));
    TEST_ASSERT_FALSE(platform_folder_is(top));
}

void test_a_link_in_a_tree_goes_and_what_it_leads_to_stays(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a link on Windows needs the right to make one");
#else
    char top[CLI_PATH_MAX_LEN];
    char outside[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query_linked", top);
    cli_unity_folder("posix_query_outside", outside);
    cli_unity_file(outside, "kept.txt", "kept");
    char sub[CLI_PATH_MAX_LEN];
    joined(top, "sub", sub);
    TEST_ASSERT_TRUE(folder_made(sub));
    char link[CLI_PATH_MAX_LEN];
    joined(sub, "out", link);
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(outside, link));
    joined(top, "gone", link);
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink("orior-no-such-file", link));
    TEST_ASSERT_TRUE(removed(top));
    TEST_ASSERT_FALSE(platform_folder_is(top));
    char kept[CLI_PATH_MAX_LEN];
    joined(outside, "kept.txt", kept);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = kept));
    // a link given as the path goes, and its folder stays
    TEST_ASSERT_EQUAL_INT(0, kernel_symlink(outside, top));
    TEST_ASSERT_TRUE(removed(top));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = kept));
    TEST_ASSERT_TRUE(removed(outside));
#endif
}

// `mode` set on the folder `name` under `top`, which holds an empty folder and a file
static void locked(const char *top, const char *name, unsigned int mode)
{
#if !defined(_WIN32)
    char folder[CLI_PATH_MAX_LEN];
    joined(top, name, folder);
    TEST_ASSERT_EQUAL_INT(0, kernel_chmod(folder, (kernel_mode)mode));
#else
    (void)top;
    (void)name;
    (void)mode;
#endif
}

void test_a_tree_with_an_entry_that_cannot_go_stays(void)
{
#if defined(_WIN32)
    TEST_IGNORE_MESSAGE("a folder on Windows has no mode that keeps its entries");
#else
    // A file in a folder that the reader cannot write, and a folder that it cannot read. Then an empty folder in a
    // folder that it cannot write, and a file in a folder that it reads but cannot search
    static const char *const s_folders[4] = {"files", "unread", "empty", "unsearched"};
    static const unsigned int s_modes[4] = {0555u, 0u, 0555u, 0444u};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        char top[CLI_PATH_MAX_LEN];
        cli_unity_folder("posix_query_locked", top);
        char folder[CLI_PATH_MAX_LEN];
        joined(top, s_folders[at], folder);
        TEST_ASSERT_TRUE(folder_made(folder));
        char inner[CLI_PATH_MAX_LEN];
        joined(folder, "inner", inner);
        if (at == 2u)
        {
            TEST_ASSERT_TRUE(folder_made(inner));
        }
        else
        {
            cli_unity_file(folder, "inner", "x");
        }
        locked(top, s_folders[at], s_modes[at]);
        const int went = removed(top);
        locked(top, s_folders[at], 0755u);
        // root writes and reads any folder, and its removal goes whole
        if (went)
        {
            TEST_IGNORE_MESSAGE("the reader writes and reads every folder");
        }
        TEST_ASSERT_TRUE(platform_folder_is(top));
        TEST_ASSERT_TRUE(removed(top));
    }
#endif
}

void test_a_tree_whose_path_passes_the_room_of_a_path_stays(void)
{
    char top[CLI_PATH_MAX_LEN];
    cli_unity_folder("posix_query_long", top);
    static char s_long[2u * QUERY_PATH_MAX_LEN];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, top);
    while (line.at < (QUERY_PATH_MAX_LEN + 32u))
    {
        mmgr_line_put(&line, "/dddddddddddddddd");
    }
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    // macOS makes no path this long
    if (!folder_made(s_long))
    {
        TEST_ASSERT_TRUE(removed(top));
        TEST_IGNORE_MESSAGE("the system makes no folder at a path this long");
    }
    // the path given passes the room, and so does a path in the tree
    TEST_ASSERT_FALSE(removed(s_long));
    TEST_ASSERT_FALSE(removed(top));
    TEST_ASSERT_TRUE(platform_folder_is(top));
    // the levels past the room go from the deepest, a folder at a time
    unsigned long long length = line.at;
    while (length >= QUERY_PATH_MAX_LEN)
    {
        s_long[length] = '\0';
        TEST_ASSERT_TRUE(platform_folder_removed(s_long));
        while (s_long[length - 1u] != '/')
        {
            length -= 1u;
        }
        length -= 1u;
    }
    TEST_ASSERT_TRUE(removed(top));
}
