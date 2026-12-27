// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_line_history.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/line_history.c
//
// The source compiles here with stand-ins for the views, the document and git. Thus a case says which view is on
// display and whether git reads its file. The history takes one cell while it is on, and gives it back
#include "includes/develop/editor/document.h"
#include "includes/develop/editor/view.h"
#include "includes/platform/platform.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/line_history.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the key of the view on display, EMBED_NULL for none, and whether its path reads
static const char *s_key;
static int s_path_reads;

static int displayed_given(void)
{
    return (s_key != EMBED_NULL) ? 0 : -1;
}

static int key_given(const ViewAtCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->key_out, .src = s_key, .cap = NAME_MAX_LEN});
    return 1;
}

static int path_given(const ViewAtCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "a.c", .cap = PATH_MAX_LEN});
    return s_path_reads;
}

static int text_each_given(const DocumentKeyCfg *args)
{
    args->each(&(EachTextLengthCfg){.text = "one\n", .length = 4ULL, .context = args->context});
    return 1;
}

// how many times git read a file and the texts went back; whether git reads, with why where it does not
static unsigned int s_reads;
static unsigned int s_releases;
static int s_git_reads;
static const char *s_git_why;

static int history_given(const CliGitLengthCfg *args)
{
    s_reads += 1u;
    TEST_ASSERT_EQUAL_STRING("a.c", args->file);
    TEST_ASSERT_EQUAL_UINT64(4ULL, args->length);
    if (!s_git_reads)
    {
        mmgr_line_put(args->err_msg, s_git_why);
    }
    return s_git_reads;
}

static void release_given(const CliGitTextCfg *args)
{
    (void)args;
    s_releases += 1u;
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_notice, .src = args->text, .cap = EMBED_SIZEOF(s_notice)});
}

// the guard of the pool, read before the guard of the case takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// the guard of the case: that of the pool, which refuses each persistent cell while `s_refused` is 1
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static int s_refused;

static void *persistent_refused(embed_word size, const CellOwner *owner)
{
    return s_refused ? EMBED_NULL : pool_guard()->persistent_buf_alloc(size, owner);
}

static const CliGitTextNs s_test_git_text = {.text_release = release_given};
static const CliGitLengthNs s_test_git_length = {.line_history = history_given};
static const DocumentKeyNs s_test_document_key = {.text_each = text_each_given};

#define g_platform_guard s_test_guard
#define cli_git_text s_test_git_text
#define cli_git_length s_test_git_length
#define document_key s_test_document_key
#define editor_view_displayed displayed_given
#define editor_view_key key_given
#define view_path_at path_given
#define notice_post notice_given
#include "ui/cli/src/code/line_history.c"
#undef g_platform_guard
#undef cli_git_text
#undef cli_git_length
#undef document_key
#undef editor_view_displayed
#undef editor_view_key
#undef view_path_at
#undef notice_post

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.persistent_buf_alloc = persistent_refused;
    s_refused = 0;
    s_key = EMBED_NULL;
    s_path_reads = 1;
    s_git_reads = 1;
    s_git_why = "";
    s_notice[0] = '\0';
    (void)cli_line_history_set(0);
    s_reads = 0u;
    s_releases = 0u;
}

void tearDown(void)
{
}

void test_the_history_takes_its_cell_once_and_gives_it_back_when_off(void)
{
    TEST_ASSERT_TRUE(cli_line_history_set(0));
    TEST_ASSERT_FALSE(cli_line_history_on());
    s_refused = 1;
    TEST_ASSERT_FALSE(cli_line_history_set(1));
    TEST_ASSERT_FALSE(cli_line_history_on());
    s_refused = 0;
    TEST_ASSERT_TRUE(cli_line_history_set(1));
    TEST_ASSERT_TRUE(cli_line_history_on());
    // on again takes no other cell
    s_refused = 1;
    TEST_ASSERT_TRUE(cli_line_history_set(1));
    TEST_ASSERT_TRUE(cli_line_history_set(0));
    TEST_ASSERT_EQUAL_UINT(1u, s_releases);
    TEST_ASSERT_FALSE(cli_line_history_on());
    TEST_ASSERT_NULL(cli_line_history());
}

void test_the_history_follows_the_view_on_display_and_git_reads_each_once(void)
{
    // off, and then on with no view on display: no history
    TEST_ASSERT_FALSE(cli_line_history_step());
    TEST_ASSERT_TRUE(cli_line_history_set(1));
    TEST_ASSERT_FALSE(cli_line_history_step());
    TEST_ASSERT_NULL(cli_line_history());
    s_key = "view-1";
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_NOT_NULL(cli_line_history());
    TEST_ASSERT_EQUAL_UINT(1u, s_reads);
    TEST_ASSERT_FALSE(cli_line_history_step());
    TEST_ASSERT_EQUAL_UINT(1u, s_reads);
    // a save makes the history stale, and the step reads the same view again
    cli_line_history_stale();
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_EQUAL_UINT(2u, s_reads);
    // the view closes, and the same one comes back with its history
    s_key = EMBED_NULL;
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_NULL(cli_line_history());
    s_key = "view-1";
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_NOT_NULL(cli_line_history());
    // off takes the history from the view at once
    TEST_ASSERT_TRUE(cli_line_history_set(0));
    TEST_ASSERT_NULL(cli_line_history());
}

void test_a_file_that_git_cannot_read_has_no_history_and_a_notice_tells_why(void)
{
    TEST_ASSERT_TRUE(cli_line_history_set(1));
    s_key = "view-1";
    s_path_reads = 0;
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_NULL(cli_line_history());
    TEST_ASSERT_EQUAL_UINT(0u, s_reads);
    s_path_reads = 1;
    s_git_reads = 0;
    s_git_why = "no repository";
    s_key = "view-2";
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_NULL(cli_line_history());
    TEST_ASSERT_EQUAL_STRING("no repository", s_notice);
    // with no reason, no notice
    s_git_why = "";
    s_notice[0] = '\0';
    s_key = "view-3";
    TEST_ASSERT_TRUE(cli_line_history_step());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_TRUE(cli_line_history_set(0));
}
