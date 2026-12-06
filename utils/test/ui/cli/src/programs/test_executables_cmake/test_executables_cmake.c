// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_executables_cmake.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/executables_cmake.c
//
// test_executables_cmake.c: the walk of a reply's folder keeps the last index file by name, and passes over a name
// past the room of a name
#include "ui/cli/src/command_line/callback_cfg.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

#include "ui/cli/src/programs/executables_cmake.c"

static CliIndex s_index;

// the name `name` of a file passed to the walk
static void file_walked(const char *name)
{
    cli_index_each(&(CliEachNameIsFolderCfg){.context = &s_index, .name = name, .is_folder = 0});
}

void setUp(void)
{
    cli_unity_begun();
    s_index = (CliIndex){{0}, 0};
}

void tearDown(void)
{
}

// ---- cli_index_each ----

void test_the_last_index_file_by_name_is_kept(void)
{
    file_walked("index-2024.json");
    file_walked("other.json");
    file_walked("index-2026.json");
    file_walked("index-2025.json");
    TEST_ASSERT_TRUE(s_index.has);
    TEST_ASSERT_EQUAL_STRING("index-2026.json", s_index.last);
}

void test_an_index_file_whose_name_passes_the_room_of_a_name_is_passed_over(void)
{
    static char s_long[CLI_NAME_MAX_LEN + 1u];
    s_long[0] = 'i';
    s_long[1] = 'n';
    s_long[2] = 'd';
    s_long[3] = 'e';
    s_long[4] = 'x';
    s_long[5] = '-';
    for (unsigned int at = 6u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        s_long[at] = 'z';
    }
    s_long[CLI_NAME_MAX_LEN] = '\0';
    file_walked("index-a.json");
    file_walked(s_long);
    TEST_ASSERT_EQUAL_STRING("index-a.json", s_index.last);
}
