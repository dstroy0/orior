// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_sea_build.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/sea_build.c
//
// Its cases come from the first suite test_sea.
//
// test_sea.c: Node single executables: a script's modules from outside Node are named, the fuse flips once, a PE
// signature at the end is removed, and an ELF note goes in a loaded segment past the others
#include "ui/cli/src/programs/sea.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_error[512];

static VerbaLinea s_err_msg;

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_error, sizeof(s_error), 0ULL};
}

void tearDown(void)
{
}

void test_an_output_past_the_room_of_a_path_is_refused_and_made_is_untouched(void)
{
    static const char s_text[] = "console.log('one');\n";
    static char s_long[CLI_PATH_MAX_LEN + 1u];
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        s_long[at] = 'o';
    }
    s_long[CLI_PATH_MAX_LEN] = '\0';
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char made[CLI_PATH_MAX_LEN + 1u];
    made[0] = '\0';
    made[CLI_PATH_MAX_LEN] = 'z';
    cli_unity_folder("sea_long", dir);
    cli_unity_file(dir, "main.js", s_text);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "main.js", .joined = path);
    const QuerySink sink = {NULL, NULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sea_node.build, CliSeaNodeCfg, .node = "node", .main = path, .output = s_long,
                                 .module = 0, .sink = sink, .made = made, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_CHAR('\0', made[0]);
    TEST_ASSERT_EQUAL_CHAR('z', made[CLI_PATH_MAX_LEN]);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sea_node.build, CliSeaNodeCfg, .node = "node", .main = s_long, .output = path,
                                 .module = 0, .sink = sink, .made = made, .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_CHAR('\0', made[0]);
}

void test_a_script_that_requires_an_outside_module_is_refused_and_its_memory_released(void)
{
    static const char s_text[] = "const pad = require('left-pad');\n";
    char dir[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char out[CLI_PATH_MAX_LEN];
    char made[CLI_PATH_MAX_LEN];
    cli_unity_folder("sea", dir);
    cli_unity_file(dir, "main.js", s_text);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "main.js", .joined = path);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "main", .joined = out);
    const QuerySink sink = {NULL, NULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_sea_node.build, CliSeaNodeCfg, .node = "node", .main = path, .output = out,
                                 .module = 0, .sink = sink, .made = made, .err_msg = &s_err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&s_err_msg));
    CLI_TEST_ASSERT_CONTAINS("requires left-pad", s_error);
    TEST_ASSERT_EQUAL_UINT64(0ULL, mmgr_owner_in_use(g_cli_sea_owner));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_owner_high_water(g_cli_sea_owner));
    TEST_ASSERT_LESS_THAN_UINT64(sizeof(s_text) * 4u, mmgr_owner_high_water(g_cli_sea_owner));
}
