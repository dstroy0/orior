// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_report.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// deps/base/includes/program/machine/report.c
//
// The scrub of a path takes any case. The recent list has the newest twenty, and a fingerprint ignores numbers
#include "program/machine/report.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_path_is_scrubbed_whatever_its_case(void)
{
    char scrubbed[256];
    VerbaLinea line = {scrubbed, EMBED_SIZEOF(scrubbed), 0ULL};
    EMBED_CALL(machine_report_text.scrub, ReportTextCfg, .text = "at D:\\Git\\Tree\\x.rs", .root = "d:\\git\\tree",
               .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING("at <project>\\x.rs", scrubbed);
}

void test_the_recent_list_holds_the_newest_twenty_errors_scrubbed(void)
{
    for (unsigned int at = 0u; at < 21u; at += 1u)
    {
        char error[64];
        VerbaLinea error_line = {error, EMBED_SIZEOF(error), 0ULL};
        mmgr_line_put(&error_line, "error ");
        mmgr_line_decimal(&error_line, at, 2u);
        mmgr_line_put(&error_line, " in D:\\Git\\Tree\\x.rs");
        (void)mmgr_line_finish(&error_line);
        EMBED_CALL(machine_report_text.save, ReportTextCfg, .text = error, .root = "d:\\git\\tree");
    }
    char recent[4096];
    VerbaLinea line = {recent, EMBED_SIZEOF(recent), 0ULL};
    EMBED_CALL(report_root_out.recent, ReportRootOutCfg, .out = &line);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = recent, .cap = POOL_BYTES, .other = "error 00", .other_cap = POOL_BYTES}));
    CLI_TEST_ASSERT_CONTAINS("error 01 in <project>\\x.rs\n\nerror 02", recent);
    CLI_TEST_ASSERT_CONTAINS("error 20", recent);
}

void test_a_fingerprint_ignores_numbers(void)
{
    char one[17];
    char other[17];
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js:12:3 broke",
               .out_capacity = one);
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js:40:9 broke",
               .out_capacity = other);
    TEST_ASSERT_EQUAL_STRING(one, other);
}

void test_a_fingerprint_differs_by_category(void)
{
    char one[17];
    char other[17];
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "ui", .text = "edit.js broke",
               .out_capacity = one);
    EMBED_CALL(report_category_text.fingerprint, ReportCategoryTextCfg, .category = "cli", .text = "edit.js broke",
               .out_capacity = other);
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){.src = one, .other = other, .cap = POOL_BYTES}));
}

void test_a_category_is_one_the_template_names_and_the_reporters_answer_is_stored(void)
{
    char home[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_folder("report_home", home);
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_name_internal.environment_set, QueryNameCtx, .name = "ORIOR_HOME", .value = home));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "cli"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "library"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "unknown"));
    TEST_ASSERT_FALSE(EMBED_CALL(report_category_text.category_know, ReportCategoryTextCfg, .category = "gui"));
    TEST_ASSERT_TRUE(EMBED_CALL(report_on.set_auto, ReportOnCfg, .on = 1, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(report_auto());
    TEST_ASSERT_TRUE(EMBED_CALL(report_on.set_auto, ReportOnCfg, .on = 0, .err_msg = &err_msg));
    TEST_ASSERT_FALSE(report_auto());
}
