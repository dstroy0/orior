// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/latex.c
//
// Its cases come from the first suite test_latex.
//
// test_latex.c: the LaTeX preview: the engine is the one the file names, else the one its packages need, a plain job
// name is stored and any other made preview, the pages share one set of glyphs and each id is the window's own,
// SyncTeX's boxes are read in points with the lines that set them, the log's errors are read with their files and
// lines, and a file is made into pages with its lines placed
#include "ui/cli/src/editor/latex.h"
#include "ui/cli/src/editor/latex_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the job `file` is made under is `required`
static void assert_job(const char *required, const char *file)
{
    char job[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_latex_file_internal.job_get, CliLatexFileCtx, .file_read = file, .job_out = job);
    TEST_ASSERT_EQUAL_STRING(required, job);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_plain_job_name_is_stored(void)
{
    assert_job("paper_2-b", "a/paper_2-b.tex");
}

void test_a_name_with_a_space_is_created_preview(void)
{
    assert_job("preview", "a/my paper.tex");
}

void test_a_name_end_ascii_is_created_preview(void)
{
    assert_job("preview", "a/\xC3\xA9.tex");
}
