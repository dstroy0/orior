// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_completions.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/completions.c
//
// Its cases come from the first suite test_view_edits.
//
// test_view_edits.c: edits the CLI answers written into a view as one step: two edits on two lines are written, the
// cursor at the first's start; one undo takes both back and one redo brings both again; an edit after them is a step
// of its own; and a key with no view open is refused. A tidy takes the blanks off the lines' ends and puts a line end
// after the last line as one step, and leaves a text with nothing to change as it is; a replace writes another text
// over the lines that differ alone, to the text's end where the last lines differ, and nothing where the texts read
// the same
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/editor/view_edits.h"
#include "ui/cli/src/editor/view_tidy.h"
#include "ui/cli/src/text/edits.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "view_edits_check";

static const char s_text[] = "alpha\nbeta\ngamma\n";

void setUp(void)
{
    cli_unity_begun();
    CliShape shape;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_document_text.store, CliDocumentTextCfg, .key = s_key, .text = s_text,
                                .size = sizeof(s_text) - 1u, .shape = &shape));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_view_table.open, CliViewCfg, .key = s_key, .path = "check/edits.txt"));
}

void tearDown(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

static CliCompletions s_items;

void test_completion_items_are_put_after_each_other_and_made_unique_by_what_they_show(void)
{
    EMBED_CALL(cli_edits_items.completions_begin, CliEditsItemsCfg, .items = &s_items);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = &s_items, .label = "get",
                                .label_size = 3ULL, .type = "function", .detail = "int get()", .detail_size = 9ULL,
                                .insert = "get()", .insert_size = 5ULL, .snippet = 0));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = &s_items, .label = "set",
                                .label_size = 3ULL, .type = "function", .detail = "", .detail_size = 0ULL,
                                .insert = "set($1)", .insert_size = 7ULL, .snippet = 1));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = &s_items, .label = "get",
                                .label_size = 3ULL, .type = "field", .detail = "", .detail_size = 0ULL, .insert = "get",
                                .insert_size = 3ULL, .snippet = 0));
    TEST_ASSERT_EQUAL_UINT(3u, s_items.count);
    EMBED_CALL(cli_edits_items.completions_unique, CliEditsItemsCfg, .items = &s_items);
    TEST_ASSERT_EQUAL_UINT(2u, s_items.count);
    TEST_ASSERT_EQUAL_STRING("function", s_items.item[0].type);
    TEST_ASSERT_EQUAL_UINT(5u, s_items.item[0].insert_size);
    TEST_ASSERT_TRUE(s_items.item[1].snippet);
    TEST_ASSERT_FALSE(s_items.full);
}
