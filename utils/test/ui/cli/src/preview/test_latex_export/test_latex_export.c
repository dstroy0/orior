// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex_export.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/latex_export.c
//
// The command export-as-pdf runs at the terminal with no window open, and writes the PDF beside its file. A file with
// \input reads it from its own folder. An open file gives the text of its view. The command refuses a file that is not
// LaTeX, a file that is not there, and a call with no file and no view
#include "includes/develop/editor/view.h"
#include "includes/formats/pdf/pdf.h"
#include "includes/program/command_line/command_line.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/at_terminal.h"
#include "ui/cli/src/preview/latex_export.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_two_pages[] = "\\documentclass{article}\n\\begin{document}\nOne\n\\newpage\n\\input{part}\n"
                                  "\\end{document}\n";

static char s_root[PATH_MAX_LEN];
static char s_out[PATH_MAX_LEN * 2u];
static char s_why[ERR_MSG_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("latex_export", s_root);
    char paper[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "paper", .joined = paper);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = paper);
    cli_unity_file(s_root, "paper/main.tex", s_two_pages);
    cli_unity_file(s_root, "paper/part.tex", "Two\n");
}

void tearDown(void)
{
}

// the command run at the terminal with the file `file`, or with no word where it is EMBED_NULL
static int exported(const char *file)
{
    const char *const words[1] = {file};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int ran =
        EMBED_CALL(cli_at_terminal_command.run, CliAtTerminalCommandCfg, .command = "export-as-pdf", .root = s_root,
                   .request = words, .count = (file != EMBED_NULL) ? 1u : 0u, .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return ran;
}

// how many pages the PDF at paper/main.pdf has, 0 where there is none
static unsigned int pages_written(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "paper/main.pdf", .joined = path);
    static unsigned char s_bytes[1u << 21u];
    unsigned long long size = 0ULL;
    PdfHead head = {0};
    if (!platform_file_read(path, s_bytes, EMBED_SIZEOF(s_bytes), &size) ||
        (EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = s_bytes, .size = size, .page = 0u, .head = &head,
                    .owner = g_preview_owner) != PDF_READ))
    {
        return 0u;
    }
    return head.pages;
}

void test_the_command_runs_at_the_terminal_and_writes_the_pdf_beside_its_file(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_at_terminal_command.runs, CliAtTerminalCommandCfg, .command = "export-as-pdf"));
    TEST_ASSERT_TRUE_MESSAGE(exported("paper/main.tex"), s_why);
    TEST_ASSERT_NOT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_out, .cap = EMBED_SIZEOF(s_out), .other = "/paper/main.pdf", .other_cap = 32ULL}));
    TEST_ASSERT_EQUAL_UINT(2u, pages_written());
}

void test_a_whole_path_goes_out_as_it_is(void)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "paper/main.tex", .joined = path);
    TEST_ASSERT_TRUE_MESSAGE(exported(path), s_why);
    TEST_ASSERT_EQUAL_UINT(2u, pages_written());
}

void test_an_open_file_goes_out_with_the_text_of_its_view(void)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int place = view_file_open(s_root, "paper/main.tex", 20u, 80u, EMBED_NULL, &err_msg);
    TEST_ASSERT_TRUE(place >= 0);
    char key[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}));
    // the file on the disk changes to three pages, and the view holds its two
    cli_unity_file(s_root, "paper/main.tex",
                   "\\documentclass{article}\n\\begin{document}\nOne\n\\newpage\nTwo\n\\newpage\nThree\n"
                   "\\end{document}\n");
    TEST_ASSERT_TRUE_MESSAGE(exported("paper/main.tex"), s_why);
    TEST_ASSERT_EQUAL_UINT(2u, pages_written());
    view_close(&(ViewCfg){.key = key});
    TEST_ASSERT_TRUE_MESSAGE(exported("paper/main.tex"), s_why);
    TEST_ASSERT_EQUAL_UINT(3u, pages_written());
}

void test_the_command_with_no_file_takes_the_view_on_display(void)
{
    TEST_ASSERT_FALSE(exported(EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("editor.no-file"), s_why);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int place = view_file_open(s_root, "paper/main.tex", 20u, 80u, EMBED_NULL, &err_msg);
    TEST_ASSERT_TRUE(place >= 0);
    char key[NAME_MAX_LEN];
    TEST_ASSERT_TRUE(editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}));
    TEST_ASSERT_TRUE_MESSAGE(exported(EMBED_NULL), s_why);
    TEST_ASSERT_EQUAL_UINT(2u, pages_written());
    view_close(&(ViewCfg){.key = key});
}

void test_a_file_that_is_not_latex_or_not_there_is_refused(void)
{
    cli_unity_file(s_root, "paper/notes.md", "# Notes\n");
    TEST_ASSERT_FALSE(exported("paper/notes.md"));
    TEST_ASSERT_EQUAL_STRING("export-as-pdf takes .tex", s_why);
    TEST_ASSERT_FALSE(exported("paper/none.tex"));
    TEST_ASSERT_EQUAL_STRING("paper/none.tex: cannot read the file", s_why);
}

void test_the_command_of_the_window_tells_whether_it_ran(void)
{
    static const char *const s_words[1] = {"paper/main.tex"};
    static const char *const s_absent[1] = {"paper/none.tex"};
    int ran = 0;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_latex_export.command, CliLatexExportCfg, .name = "export-as-pdf", .root = s_root,
                                .words = s_words, .count = 1u, .ran_out = &ran));
    TEST_ASSERT_TRUE(ran);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_latex_export.command, CliLatexExportCfg, .name = "export-as-pdf", .root = s_root,
                                .words = s_absent, .count = 1u, .ran_out = &ran));
    TEST_ASSERT_FALSE(ran);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_latex_export.command, CliLatexExportCfg, .name = "print", .root = s_root,
                                 .words = EMBED_NULL, .count = 0u, .ran_out = &ran));
}
