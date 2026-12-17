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

static char s_why[CLI_ERR_MSG_MAX_LEN];

static char s_folder[CLI_PATH_MAX_LEN];

static char s_pdf[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("build/harness/print_text", s_folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_folder, .relative = "listing.pdf", .joined = s_pdf);
}

void tearDown(void)
{
}

void test_a_text_prints_as_a_pdf_file_of_one_page(void)
{
    static const char s_text[] = "int main(void)\n{\n    return 0;\n}\n";
    VerbaLinea err_msg = {s_why, sizeof(s_why), 0ULL};
    unsigned long long pages = 0ULL;
    TEST_ASSERT_TRUE_MESSAGE(cli_print_document(&(CliPrintTextOutCfg){.title = "main.c",
                                                                      .text = s_text,
                                                                      .size = sizeof(s_text) - 1ULL,
                                                                      .path = s_pdf,
                                                                      .pages_out = &pages,
                                                                      .err_msg = &err_msg}),
                             s_why);
    TEST_ASSERT_EQUAL_UINT64(1ULL, pages);
    unsigned long long size = 0ULL;
    unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = s_pdf,
                                            .size_pointer = &size, .owner = g_cli_print_owner);
    TEST_ASSERT_NOT_NULL(bytes);
    TEST_ASSERT_TRUE(size > 4ULL);
    TEST_ASSERT_EQUAL_MEMORY("%PDF", bytes, 4u);
    g_platform_guard->buf_release(bytes, g_cli_print_owner);
}
