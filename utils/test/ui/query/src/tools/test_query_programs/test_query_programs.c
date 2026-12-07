// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_programs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/tools/query_programs.c
//
// Every role has a name that a reader can read. A file without the ending of the system's programs is not the program
// on the PATH. The search finds no cl past the room that the call gives
#include "includes/platform/platform.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/cli_internal.h"
#include "ui/query/src/tools/tools_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static QueryPrograms s_programs;

void setUp(void)
{
    cli_unity_begun();
    s_programs = query_on_path();
}

void tearDown(void)
{
}

void test_every_role_has_a_readable_name(void)
{
    // the role count is a small enumerator
    for (unsigned int role = 0u; role < (unsigned int)QUERY_ROLE_COUNT; role += 1u)
    {
        const char *const name = EMBED_CALL(query_table.role_name, QueryCfg, .role = (QueryRole)role);
        TEST_ASSERT_NOT_NULL(name);
        TEST_ASSERT_NOT_EQUAL('\0', name[0]);
        CLI_TEST_ASSERT_NOT_CONTAINS("Role", name);
    }
}

// ---- query_in_folder ----

// the PATH before the test, put back after it
static char s_saved_path[QUERY_ENVIRONMENT_MAX_LEN];

void test_a_file_without_the_systems_ending_is_not_the_program(void)
{
    // Docker for Windows puts a shell script `docker` beside `docker.exe`, and Windows cannot start the script
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("query_programs_ending", folder);
    char ended[64];
    VerbaLinea ended_line = {ended, sizeof(ended), 0ULL};
    mmgr_line_put(&ended_line, "docker");
    mmgr_line_put(&ended_line, g_cli_system_facts.program_end);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&ended_line));
    cli_unity_file(folder, "docker", "#!/usr/bin/env sh\n");
    cli_unity_file(folder, ended, "program\n");
    const int had_path = platform_environment("PATH", s_saved_path, sizeof(s_saved_path)) != 0ULL;
    TEST_ASSERT_TRUE(platform_environment_set("PATH", folder));
    char path[CLI_PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int found =
        EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                   .role = QUERY_ROLE_DOCKER, .path = path, .capacity = sizeof(path), .err_msg = &err_msg);
    TEST_ASSERT_TRUE(platform_environment_set("PATH", had_path ? s_saved_path : ""));
    TEST_ASSERT_TRUE(found);
    const unsigned long long length = CLI_UNITY_LENGTH(path);
    const unsigned long long ended_length = CLI_UNITY_LENGTH(ended);
    TEST_ASSERT_TRUE(length > ended_length);
    TEST_ASSERT_EQUAL_CHAR(g_cli_system_facts.path_separator, path[length - ended_length - 1u]);
    TEST_ASSERT_EQUAL_STRING(ended, path + (length - ended_length));
}

// ---- query_cl_install ----

void test_a_cl_past_the_room_given_is_not_found(void)
{
    // Windows's MSVC folders give a path longer than the room. Elsewhere the search finds no cl
    char path[16];
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    path[8] = 'z';
    TEST_ASSERT_FALSE(EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                                 .role = QUERY_ROLE_CL, .path = path, .capacity = 8u, .err_msg = &err_msg));
    TEST_ASSERT_EQUAL_CHAR('z', path[8]);
}
