// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_programs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/tools/query_programs.c
//
// Its cases come from the first suite test_query_writer.
//
// test_query_writer.c: the query's programs and the writer: every role has a readable name, the C compiler is found on
// the PATH, a program beside nvcc is looked for beside it, a missing program is reported by name, a run is started,
// written, read and stopped, and a program's output is teed into the run
#include "ui/cli/src/command_line/callback_cfg.h"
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
