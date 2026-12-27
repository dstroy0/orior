// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_print_text.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/print_text.c
//
// Its cases come from the first suite test_print_text.
//
// test_print_text.c: a text prints as a PDF file of one page
#include "ui/cli/src/print/print.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_why[ERR_MSG_MAX_LEN];

static char s_folder[PATH_MAX_LEN];

static char s_pdf[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("build/harness/print_text", s_folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_folder, .relative = "listing.pdf", .joined = s_pdf);
}

void tearDown(void)
{
}

void test_a_text_prints_as_a_pdf_file_of_one_page(void)
{
    static const char s_text[] = "int main(void)\n{\n    return 0;\n}\n";
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    unsigned long long pages = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(cli_print_document(&(CliPrintTextOutCfg){.title = "main.c",
                                                                      .text = s_text,
                                                                      .size = EMBED_SIZEOF(s_text) - 1ULL,
                                                                      .path = s_pdf,
                                                                      .pages_out = &pages,
                                                                      .err_msg = &err_msg}),
                             s_why);
    TEST_ASSERT_EQUAL_UINT64(1ULL, pages);
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = s_pdf,
                                            .size_pointer = &size, .owner = g_print_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_TRUE(size > 4ULL);
    TEST_ASSERT_EQUAL_MEMORY("%PDF", bytes, 4u);
    g_platform_guard->buf_release(bytes, g_print_owner);
}

// `lines` lines of the text `line` printed: the pages, 0 where the print failed
static unsigned long long pages_of(const char *line, unsigned long long lines)
{
    const unsigned long long length = CLI_UNITY_LENGTH(line);
    char *const text = g_platform_guard->temporary_buf_alloc((length * lines) + 1ULL, g_print_owner);
    TEST_ASSERT_NOT_NULL(text);
    for (unsigned long long at = 0ULL; at < lines; at += 1ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = text + (at * length), .src = line, .bytes = (embed_word)length});
    }
    text[length * lines] = '\0';
    VerbaLinea err_msg = {s_why, EMBED_SIZEOF(s_why), 0ULL};
    unsigned long long pages = 0ULL;
    const int printed = cli_print_document(&(CliPrintTextOutCfg){.title = "main.c",
                                                                 .text = text,
                                                                 .size = length * lines,
                                                                 .path = s_pdf,
                                                                 .pages_out = &pages,
                                                                 .err_msg = &err_msg});
    (void)mmgr_line_finish(&err_msg);
    g_platform_guard->buf_release(text, g_print_owner);
    return printed ? pages : 0ULL;
}

// each line costs bytes in the PDF, a short one as many as a long one
void test_a_text_of_many_short_lines_prints_whole(void)
{
    const unsigned long long one = pages_of("}\n", 1ULL);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(1ULL, one, s_why);
    const unsigned long long braces = pages_of("}\n", 20000ULL);
    TEST_ASSERT_TRUE_MESSAGE(braces > 200ULL, s_why);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(braces, pages_of("\n", 20000ULL), s_why);
    TEST_ASSERT_EQUAL_UINT64_MESSAGE(braces, pages_of("\t(\\)\n", 20000ULL), s_why);
}
