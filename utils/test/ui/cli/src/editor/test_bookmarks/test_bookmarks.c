// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_bookmarks.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/bookmarks.c
//
// Its cases come from the first suite test_bookmarks.
//
// test_bookmarks.c: a line turns bookmarked and let go, and bookmarks keep their order. The same line of two files is
// two bookmarks. A bookmark let go leaves the rest in order. A path past its bound and a full list refuse with why
#include "ui/cli/src/editor/bookmarks.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_why[CLI_ERR_MSG_MAX_LEN];

static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    // a list with no tree saves nothing
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = NULL);
}

void tearDown(void)
{
}

// the bookmark at the place `at` is `required`'s line `line`
static void bookmark_is(unsigned int at, const char *required, unsigned int line)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned int read = 0u;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_bookmarks.at, CliBookmarksCfg, .at = at, .path_out = path, .line_out = &read));
    TEST_ASSERT_EQUAL_STRING(required, path);
    TEST_ASSERT_EQUAL_UINT(line, read);
}

void test_a_line_turns_bookmarked_and_let_go(void)
{
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = 4u, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "a.c", .line = 4u));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "a.c", .line = 5u));
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = 4u, .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "a.c", .line = 4u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_bookmarks_count());
}

void test_bookmarks_hold_their_order(void)
{
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = 9u, .err_msg = &s_err_msg);
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "b.c", .line = 9u, .err_msg = &s_err_msg);
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = 2u, .err_msg = &s_err_msg);
    bookmark_is(0u, "a.c", 9u);
    bookmark_is(1u, "b.c", 9u);
    bookmark_is(2u, "a.c", 2u);
    // a bookmark let go leaves the rest in order
    (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = 9u, .err_msg = &s_err_msg);
    bookmark_is(0u, "b.c", 9u);
    bookmark_is(1u, "a.c", 2u);
    unsigned int line = 0u;
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_bookmarks.at, CliBookmarksCfg, .at = 2u, .path_out = s_why, .line_out = &line));
}

void test_a_path_past_its_bound_and_a_full_list_refuse(void)
{
    static char s_long[CLI_PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = CLI_PATH_MAX_LEN});
    s_long[CLI_PATH_MAX_LEN] = '\0';
    TEST_ASSERT_EQUAL_INT(
        -1, EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = s_long, .line = 0u, .err_msg = &s_err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, s_err_msg.at);
    TEST_ASSERT_EQUAL_UINT(0u, cli_bookmarks_count());
    for (unsigned int at = 0u; at < CLI_BOOKMARKS_MAX; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(
            1, EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c", .line = at, .err_msg = &s_err_msg));
    }
    s_err_msg.at = 0ULL;
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "a.c",
                                         .line = CLI_BOOKMARKS_MAX, .err_msg = &s_err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, s_err_msg.at);
    TEST_ASSERT_EQUAL_UINT(CLI_BOOKMARKS_MAX, cli_bookmarks_count());
}
