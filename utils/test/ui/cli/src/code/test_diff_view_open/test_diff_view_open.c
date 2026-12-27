// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_diff_view_open.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/code/diff_view.c
//
// Its cases come from the first suite test_diff_view.
//
// test_diff_view.c: two texts of a file side by side. The file against the last commit positions a row for each line.
// A changed line shows on both sides, an added line sits across from a gap, and shared lines stay level. The checks
// read the sentences of the bar, and the steps that wrap at the ends and start at the row in view.
//
// A file that the last commit lacks shows each line as added. A file with no change positions no row and gives its
// sentence. Each pair gives its texts and sentences: a commit and the file, and two commits with the older first.
// Also a commit and its first parent, the clipboard and the file, and two files. The view refuses a snapshot that the
// history lacks, and tells why.
//
// With white space set aside, lines that differ only in white space stay level. Its box goes off while structure is
// on, and orior's folder keeps the setting. Texts that differ too much give their sentence
#include "ui/cli/src/code/diff_view.h"
#include "ui/cli/src/code/git.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_error[1024];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(cli_diff_view_source_err_msg.close, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL);
}

// the bar's text `part` reads `text`
static void bar_is(unsigned int part, const char *text)
{
    unsigned long long length = 0ULL;
    char copied[CLI_DIFF_VIEW_TEXT_MAX];
    const char *const read = EMBED_CALL(cli_diff_view_at_row_length.bar, CliDiffViewAtRowLengthCfg, .part = part,
                                        .length_out = &length, .text_out = copied);
    CLI_TEST_ASSERT_TEXT(text, read, length);
}

void test_no_file_is_refused(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = EMBED_NULL,
                                 .source = CLI_DIFF_VIEW_HEAD, .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_STRING("Open a file to compare.", s_error);
    bar_is(CLI_DIFF_VIEW_BAR_LABEL, "");
}
