// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_edit.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_edit.c
//
// The window of the case is zeros, and no part of it draws. The tree's top and the notices are stand-ins. The top is
// none, as a window with no tree has none, and a notice is kept to read
#include "includes/command_line/command_line.h"
#include "includes/messages/messages.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// the tree's top, none in every case
static const char *root_given(void)
{
    return NULL;
}

// the text of the last notice posted
static char s_notice[512];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, sizeof(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

#define command_line_root root_given
#define notice_post notice_given
#include "ui/gui/src/window_edit.c"
#undef command_line_root
#undef notice_post

static WindowWindow s_window;

// the file command `name` run with the `count` words `words`: what it answers
static int file_ran(const char *name, const char *const *words, unsigned int count)
{
    s_notice[0] = '\0';
    return EMBED_CALL(window_file_run, GuiWindowCtx, .window = &s_window, .name = name, .words = words,
                      .count = count);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

// ---- window_file_run ----

void test_with_no_tree_a_project_with_no_folder_named_a_template_saved_and_a_trust_ask_are_refused(void)
{
    static const char *const s_project[2] = {"c", "made"};
    TEST_ASSERT_FALSE(file_ran("create-project", s_project, 2u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), s_notice);
    TEST_ASSERT_FALSE(file_ran("retain-template", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), s_notice);
    TEST_ASSERT_FALSE(file_ran("manage-workspace-trust", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), s_notice);
}
