// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_view_keys.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/view_keys.c
//
// Its cases come from the first suite test_view.
//
// test_view.c: a view opened on a stored text holds the cursor and the selection. The keys move the cursor by
// characters, words, lines, the line's ends and pages, and Shift makes the selection longer. Text typed replaces the
// selection. Backspace, Delete, Enter and Tab edit.
//
// Undo and redo step the text back and forth, and a run of typed text is one step. The pointer puts the cursor and
// drags a selection, and a double click selects the word. The view follows the cursor, and the frame carries the rows
// in view, the cursor, the anchor and the lines' runs. Each case opens its own view
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/editor/document.h"
#include "ui/cli/src/editor/pages.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/machine/state.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_key[] = "check:view";

static char s_error[256];

static CliViewInput view_key(const char *name)
{
    CliViewInput input;
    memor.set(&(MemoriaCfg){.dst = &input, .val = 0, .bytes = sizeof(input)});
    input.type = CLI_VIEW_KEY;
    input.name = name;
    return input;
}

// the input sent to the view `key`, asserted accepted
static void input_sent_to(const char *key, const CliViewInput *input)
{
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int accepted =
        EMBED_CALL(cli_view_input_table.input, CliViewInputCfg, .key = key, .input = input, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_TRUE_MESSAGE(accepted, s_error);
}

// the input sent to the view, asserted accepted
static void input_sent(const CliViewInput *input)
{
    input_sent_to(s_key, input);
}

// a key sent to the view, asserted accepted
static void key(const CliNameCfg *args)
{
    const CliViewInput input = view_key(args->name);
    input_sent(&input);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(cli_view_table.close, CliViewCfg, .key = s_key);
    EMBED_CALL(cli_document.release, CliDocumentCfg, .key = s_key);
}

void test_the_view_knows_each_command_that_it_runs_by_name_and_no_other(void)
{
    static const char *const s_known[] = {
        "bracket",          "comment",          "copy-line-down", "copy-line-up",    "expand-line-selection",
        "expand-selection", "fill-paragraph",   "join-lines",     "lower-case",      "move-line-down",
        "move-line-up",     "shrink-selection", "sort-ascending", "sort-descending", "title-case",
        "unique-lines",     "upper-case"};
    for (unsigned int at = 0u; at < (sizeof(s_known) / sizeof(s_known[0])); at += 1u)
    {
        TEST_ASSERT_TRUE_MESSAGE(cli_view_command_known(&(CliViewAtCfg){.key = s_known[at]}), s_known[at]);
    }
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "split-down"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "sort"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = "upper-cases"}));
    TEST_ASSERT_FALSE(cli_view_command_known(&(CliViewAtCfg){.key = ""}));
}
