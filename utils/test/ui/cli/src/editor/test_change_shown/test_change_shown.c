// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_change_shown.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/change_shown.c
//
// The text, its view and the text of its last commit are in the tree's own store
#include "includes/base/pool/pool.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/editor/change_shown.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "shown_check";

static const char s_head[] = "one\ntwo\nthree\nfour\nfive\n";

static char s_read[256];

void setUp(void)
{
    cli_unity_begun();
    cli_change_shown_close();
}

void tearDown(void)
{
    EMBED_CALL(view_table.close, ViewCfg, .key = s_key);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
}

// the store told nothing of a change: the call stores the head alone
static void head_stored_each(const EachHunkCfg *args)
{
    (void)args;
}

// `now` stored under the key with a view open on it, and the head text stored beside it
static void stored_against(const char *now)
{
    EditorShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = now,
                                .size = cellul.len(&(CatenaFinitaCfg){.src = now, .cap = POOL_BYTES}),
                                .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(view_table.open, ViewCfg, .key = s_key, .path = "check/shown.txt"));
    TEST_ASSERT_TRUE(EMBED_CALL(document_out_key_head_input.changes, DocumentOutKeyHeadInputCfg, .key = s_key,
                                .head_given = 1, .head = s_head, .head_size = EMBED_SIZEOF(s_head) - 1u,
                                .each = head_stored_each, .context = EMBED_NULL));
}

static void text_taken(const EachTextLengthCfg *args)
{
    VerbaLinea line = {s_read, EMBED_SIZEOF(s_read), 0ULL};
    (void)mmgr_line_put_n(&line, args->text, args->length);
    (void)mmgr_line_finish(&line);
}

void test_the_change_of_a_line_comes_on_display_and_closes(void)
{
    CliChange change;
    unsigned int count = 0u;
    stored_against("ONE\ntwo\nthree\nfour\nFIVE\n");
    TEST_ASSERT_FALSE(cli_change_shown_read(&change, &count));
    TEST_ASSERT_FALSE(cli_change_shown_at(EMBED_NULL, 0ULL));
    TEST_ASSERT_FALSE(cli_change_shown_at(s_key, 2ULL));
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGE_NONE, cli_change_shown()->at);
    TEST_ASSERT_TRUE(cli_change_shown_at(s_key, 4ULL));
    TEST_ASSERT_EQUAL_UINT(1u, cli_change_shown()->at);
    TEST_ASSERT_EQUAL_STRING(s_key, cli_change_shown()->key);
    TEST_ASSERT_TRUE(cli_change_shown_read(&change, &count));
    TEST_ASSERT_EQUAL_UINT(2u, count);
    cli_change_shown_close();
    TEST_ASSERT_FALSE(cli_change_shown_read(&change, &count));
}

void test_the_steps_go_from_the_line_and_then_from_the_change(void)
{
    unsigned long long line = 99ULL;
    stored_against("ONE\ntwo\nthree\nfour\nFIVE\n");
    TEST_ASSERT_FALSE(cli_change_shown_step(EMBED_NULL, 0ULL, 1, &line));
    TEST_ASSERT_TRUE(cli_change_shown_step(s_key, 2ULL, 1, &line));
    TEST_ASSERT_TRUE(line == 4ULL);
    // the change on display gives the place, and the ends wrap
    TEST_ASSERT_TRUE(cli_change_shown_step(s_key, 2ULL, 1, &line));
    TEST_ASSERT_TRUE(line == 0ULL);
    TEST_ASSERT_TRUE(cli_change_shown_step(s_key, 2ULL, -1, &line));
    TEST_ASSERT_TRUE(line == 4ULL);
}

void test_a_text_with_no_change_has_no_step(void)
{
    unsigned long long line = 99ULL;
    stored_against(s_head);
    TEST_ASSERT_FALSE(cli_change_shown_step(s_key, 0ULL, 1, &line));
    TEST_ASSERT_TRUE(line == 99ULL);
}

void test_the_revert_puts_the_older_lines_back_and_closes(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    stored_against("one\nTWO\nthree\nfour\nfive\n");
    TEST_ASSERT_FALSE(cli_change_shown_revert(s_key, &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING(command_line_message("change-peek.no-change-displayed"), why);
    TEST_ASSERT_TRUE(cli_change_shown_at(s_key, 1ULL));
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(cli_change_shown_revert(s_key, &err_msg));
    TEST_ASSERT_EQUAL_UINT(CLI_CHANGE_NONE, cli_change_shown()->at);
    TEST_ASSERT_TRUE(EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = s_key, .each = text_taken));
    TEST_ASSERT_EQUAL_STRING(s_head, s_read);
}
