// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comment_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/comment_commands.c
//
// The comments, the clipboard and the other commands are stand-ins. Thus no case asks a forge or takes the clipboard.
// The comment `1` is one of the tree, and `P1` is one of the pull request
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/forge_comments.h"
#include "ui/cli/src/code/review_comments.h"
#include "ui/cli/src/command_line/comment_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

static char s_notice[ERR_MSG_MAX_LEN];
static char s_copied[64];
static char s_changes[64];
static char s_asked[64];

static void text_kept(char *out, unsigned long long capacity, const char *text)
{
    VerbaLinea line = {out, (size_t)capacity, 0ULL};
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void notice_given(const NoticesCfg *args)
{
    text_kept(s_notice, sizeof(s_notice), args->text);
}

static int clipboard_given(const SizeTextCtx *args)
{
    text_kept(s_copied, sizeof(s_copied), args->text);
    return 1;
}

static int view_command_given(const CliViewCommandsCfg *args)
{
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "show-changes", .cap = LABEL_MAX_LEN}))
    {
        text_kept(s_changes, sizeof(s_changes), args->words[0]);
        *args->ran_out = 1;
    }
    return 1;
}

static int ask_given(const CliViewCommandsCfg *args)
{
    text_kept(s_asked, sizeof(s_asked), args->name);
    return 1;
}

// the two comments, each there until a command deletes it, and whether the reader resolved each
static int s_there;
static int s_done;
static int s_forge_there;
static int s_forge_done;
// whether the forge takes a job
static int s_forge_takes;

static int comment_id(const char *id, const char *wanted)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = id, .other = wanted, .cap = CLI_COMMENT_ID});
}

static unsigned int find_given(const CliCommentsCfg *args)
{
    return (s_there && comment_id(args->id, "1")) ? 0u : CLI_COMMENTS_NONE;
}

static int at_given(const CliCommentsCfg *args)
{
    *args->comment_out = (CliComment){.path = "a.c", .body = "look here", .line = 1u, .done = s_done};
    return 1;
}

static int anchored_given(const CliCommentsCfg *args)
{
    *args->line_out = 2u;
    return 1;
}

static int resolve_given(const CliCommentsCfg *args)
{
    s_done = args->done;
    return 1;
}

static int remove_given(const CliCommentsCfg *args)
{
    (void)args;
    s_there = 0;
    return 1;
}

static int forge_find_given(const CliForgeCommentsCfg *args)
{
    CliForgeComment *const comment = args->comment_out;
    text_kept(comment->path, sizeof(comment->path), "b.c");
    text_kept(comment->text, sizeof(comment->text), "and here");
    comment->line = 7ULL;
    comment->done = s_forge_done;
    return s_forge_there && comment_id(args->id, "P1");
}

static int forge_took(VerbaLinea *err_msg)
{
    if (!s_forge_takes)
    {
        mmgr_line_put(err_msg, "refused");
    }
    return s_forge_takes;
}

static int forge_resolve_given(const CliForgeCommentsCfg *args)
{
    s_forge_done = s_forge_takes ? args->done : s_forge_done;
    return forge_took(args->err_msg);
}

static int forge_remove_given(const CliForgeCommentsCfg *args)
{
    s_forge_there = s_forge_takes ? 0 : s_forge_there;
    return forge_took(args->err_msg);
}

static const struct
{
    int (*command)(const CliViewCommandsCfg *args);
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {view_command_given, ask_given};
static const CliCommentsNs s_test_comments = {.find = find_given,
                                              .at = at_given,
                                              .anchored = anchored_given,
                                              .resolve = resolve_given,
                                              .remove = remove_given};
static const CliForgeCommentsNs s_test_forge = {.find = forge_find_given,
                                                .resolve = forge_resolve_given,
                                                .remove = forge_remove_given};

#define notice_post notice_given
#define command_line_clipboard_text_write clipboard_given
#define cli_view_commands s_test_view
#define cli_comments s_test_comments
#define cli_forge_comments s_test_forge
#include "ui/cli/src/command_line/comment_commands.c"
#undef notice_post
#undef command_line_clipboard_text_write
#undef cli_view_commands
#undef cli_comments
#undef cli_forge_comments

// ---- the fixture ----

void setUp(void)
{
    cli_unity_begun();
    (void)cli_view_opens_taken();
    s_there = 1;
    s_done = 0;
    s_forge_there = 1;
    s_forge_done = 0;
    s_forge_takes = 1;
    s_notice[0] = '\0';
    s_copied[0] = '\0';
    s_changes[0] = '\0';
    s_asked[0] = '\0';
}

void tearDown(void) {}

// the command `name` run on the comment `id` with the word `word`, each NULL for none. What the command gave, -1 where
// the module has no command of the name
static int ran(const char *name, const char *id, const char *word)
{
    const char *const words[2] = {id, word};
    int answer = -1;
    const unsigned int count = ((id != NULL) ? 1u : 0u) + ((word != NULL) ? 1u : 0u);
    (void)cli_comment_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = "", .ran_out = &answer});
    return answer;
}

// the file `path` waits for the view at `line`
static void waits(const char *path, unsigned long long line)
{
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL_MESSAGE(open, path);
    TEST_ASSERT_EQUAL_STRING(path, open->path);
    TEST_ASSERT_TRUE(open->placed);
    TEST_ASSERT_EQUAL_UINT64(line, open->place.line);
}

// ---- the cases ----

void test_a_comment_opens_its_file_where_its_line_is_now(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("comment-open", "1", NULL));
    waits("a.c", 2ULL);
    // the forge counts its lines from 1
    TEST_ASSERT_EQUAL_INT(1, ran("comment-open", "P1", NULL));
    waits("b.c", 6ULL);
}

void test_a_comment_shows_the_changes_of_its_file_and_copies_its_body(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("comment-changes", "1", NULL));
    TEST_ASSERT_EQUAL_STRING("a.c", s_changes);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-changes", "P1", NULL));
    TEST_ASSERT_EQUAL_STRING("b.c", s_changes);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-copy", "1", NULL));
    TEST_ASSERT_EQUAL_STRING("look here", s_copied);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-copy", "P1", NULL));
    TEST_ASSERT_EQUAL_STRING("and here", s_copied);
    TEST_ASSERT_EQUAL_STRING(command_line_message("review-comments.copied"), s_notice);
}

void test_a_comment_resolves_by_its_word_and_turns_over_with_none(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "1", "done"));
    TEST_ASSERT_EQUAL_INT(1, s_done);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "1", "done"));
    TEST_ASSERT_EQUAL_INT(1, s_done);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "1", NULL));
    TEST_ASSERT_EQUAL_INT(0, s_done);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "1", "open"));
    TEST_ASSERT_EQUAL_INT(0, s_done);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "P1", NULL));
    TEST_ASSERT_EQUAL_INT(1, s_forge_done);
    TEST_ASSERT_EQUAL_INT(1, ran("comment-resolve", "P1", "open"));
    TEST_ASSERT_EQUAL_INT(0, s_forge_done);
}

void test_a_comment_goes_and_a_forge_that_refuses_says_why(void)
{
    s_forge_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("comment-delete", "P1", NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("comment-resolve", "P1", NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
    s_forge_takes = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("comment-delete", "P1", NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("comment-delete", "1", NULL));
    TEST_ASSERT_EQUAL_INT(0, s_there);
    TEST_ASSERT_EQUAL_INT(0, s_forge_there);
}

void test_a_command_with_no_id_asks_and_an_id_of_no_comment_says_so(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("comment-open", NULL, NULL));
    TEST_ASSERT_EQUAL_STRING("comment-open", s_asked);
    TEST_ASSERT_EQUAL_INT(0, ran("comment-open", "9", NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("comment-open", "P9", NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", "1", NULL));
}
