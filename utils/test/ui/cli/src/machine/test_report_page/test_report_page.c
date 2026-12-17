// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_report_page.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/report_page.c
//
// Its cases come from the first suite test_report.
//
// test_report.c: error reports: a path is scrubbed in any case, the recent list holds the newest twenty, a fingerprint
// ignores numbers, a panic is categorized by orior's first frame, and a report page stays within its limit
#include "ui/cli/src/machine/report.h"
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
    memor.set(&(MemoriaCfg){.dst = s_logs, .val = 'x', .bytes = sizeof(s_logs) - 1u});
    const CliReport report = {"ui", "t", "w", "", s_logs};
    VerbaLinea page = {s_page, sizeof(s_page), 0ULL};
    EMBED_CALL(cli_report_root_out.page, CliReportRootOutCfg, .report = &report, .root = NULL, .out = &page);
    (void)mmgr_line_finish(&page);
    TEST_ASSERT_LESS_OR_EQUAL_UINT64(CLI_REPORT_ADDRESS + 200u, page.at);
    CLI_TEST_ASSERT_CONTAINS("template=bug_report.yml", s_page);
    CLI_TEST_ASSERT_CONTAINS("category=ui", s_page);
}
