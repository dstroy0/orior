// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_report_page.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/machine/report_page.c
//
// A page of a report stays within its limit, and it names the template, the category and the program
#include "program/machine/report.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_logs[20001];

static char s_page[1u << 16u];

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_page_stays_within_its_limit_and_names_its_template_and_category(void)
{
    memor.set(&(MemoriaCfg){.dst = s_logs, .val = 'x', .bytes = EMBED_SIZEOF(s_logs) - 1u});
    const Report report = {"ui", "t", "w", "", s_logs, "a_program"};
    VerbaLinea page = {s_page, EMBED_SIZEOF(s_page), 0ULL};
    EMBED_CALL(report_root_out.page, ReportRootOutCfg, .report = &report, .root = EMBED_NULL, .out = &page);
    (void)mmgr_line_finish(&page);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(REPORT_ADDRESS + 200u, page.at);
    CLI_TEST_ASSERT_CONTAINS("template=bug_report.yml", s_page);
    CLI_TEST_ASSERT_CONTAINS("category=ui", s_page);
    CLI_TEST_ASSERT_CONTAINS("version=a_program", s_page);
}
