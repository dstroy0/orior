// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex_text.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/latex_text.c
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

// the engine of `text` is `required`
static void assert_engine(const char *required, const char *text)
{
    TEST_ASSERT_EQUAL_STRING(
        required, EMBED_CALL(cli_latex.engine_get, CliLatexCfg, .text = text, .length = CLI_UNITY_LENGTH(text)));
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_engine_the_file_names(void)
{
    assert_engine("xelatex", "% !TEX program = xelatex\n\\documentclass{article}");
}

void test_the_engine_the_file_names_in_the_other_form(void)
{
    assert_engine("lualatex", "%!TeX TS-program = LuaLaTeX\n");
}

void test_fontspec_needs_lualatex(void)
{
    assert_engine("lualatex", "\\documentclass{article}\n\\usepackage[no-math]{fontspec}");
}

void test_unicode_math_needs_lualatex(void)
{
    assert_engine("lualatex", "\\documentclass{article}\n\\usepackage{amsmath, unicode-math}");
}

void test_a_package_in_a_comment_is_not_used(void)
{
    assert_engine("pdflatex", "\\documentclass{article}\n% \\usepackage{fontspec}\n\\usepackage{amsmath}");
}

void test_a_line_after_the_first_command_names_no_engine(void)
{
    assert_engine("pdflatex", "\\documentclass{article}\n% !TEX program = xelatex");
}
