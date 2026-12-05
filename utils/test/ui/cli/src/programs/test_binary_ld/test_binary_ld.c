// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_binary_ld.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/binary_ld.c
//
// The folders of the Linux loader end with the system's own
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/programs/binary.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_linux_loaders_folders_end_with_the_systems_own(void)
{
    static char s_folders[CLI_BINARY_LINUX_FOLDERS][CLI_PATH_MAX_LEN];
    const unsigned int count = EMBED_CALL(cli_binary.linux_folders, CliBinaryCfg, .folders = s_folders);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(4u, count);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(CLI_BINARY_LINUX_FOLDERS, count);
    int usr_lib = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        usr_lib |= cellul.eq(&(CatenaFinitaCfg){.src = s_folders[at], .other = "/usr/lib", .cap = CLI_PATH_MAX_LEN});
    }
    TEST_ASSERT_TRUE(usr_lib);
}
