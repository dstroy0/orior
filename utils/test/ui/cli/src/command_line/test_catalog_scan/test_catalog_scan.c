// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_catalog_scan.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/catalog_scan.c
//
// Its cases come from the first suite test_catalog.
//
// test_catalog.c: the jobs catalog: case names reads the line after the case, a build script is traced by default and
// quiet where requested, a short name stores the folder and the name, a driver's parts join its literals, and the tree
// has a job of every group
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/runner/runner.h"
#include "ui/cli/src/command_line/catalog_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_case_names_reads_the_line_after_the_case(void)
{
    char names[8][NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(3u, EMBED_CALL(cli_catalog_text_variable_internal.case_names, CliCatalogTextVariableCtx,
                                          .text_read = "case \"$SIM\" in\n    a|b_c|d) ;;\n    *) exit 2 ;;\nesac\n",
                                          .variable = "SIM", .names_callback = names, .capacity = 8u));
    TEST_ASSERT_EQUAL_STRING("a", names[0]);
    TEST_ASSERT_EQUAL_STRING("b_c", names[1]);
    TEST_ASSERT_EQUAL_STRING("d", names[2]);
}

void test_a_drivers_parts_join_its_literals(void)
{
    static const char s_source[] =
        "\"  --run names one part; the parts running in the order given: schedule, iapx-prove,\"\n"
        "            \" entropy, floor\\n\"";
    char parts[8][NAME_MAX_LEN];
    TEST_ASSERT_EQUAL_UINT(4u, EMBED_CALL(cli_catalog_capacity_internal.driver_parts, CliCatalogCapacityCtx,
                                          .source = s_source, .parts = parts, .capacity = 8u));
    TEST_ASSERT_EQUAL_STRING("schedule", parts[0]);
    TEST_ASSERT_EQUAL_STRING("iapx-prove", parts[1]);
    TEST_ASSERT_EQUAL_STRING("entropy", parts[2]);
    TEST_ASSERT_EQUAL_STRING("floor", parts[3]);
}
