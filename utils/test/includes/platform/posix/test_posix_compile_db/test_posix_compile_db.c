// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_posix_compile_db.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/platform/posix/posix_compile_db.c
//
// Its cases come from the first suite test_compile_db.
//
// test_compile_db.c: the compilation database: a CMake reply gives each source the build's compiler, includes and
// defines, a tree's own database is read for its compilers, and a command line's quoted words stay whole
#include "ui/cli/src/builds/compile_db_internal.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static CliWords s_words;

void setUp(void)
{
    cli_unity_begun();
    s_words.count = 0u;
    s_words.used = 0u;
}

void tearDown(void)
{
}

// Visual Studio's environment read once: off Windows there is none, and on Windows where one is found it names
// INCLUDE, the same environment each read
void test_visual_studios_environment_is_read_once_and_names_its_include_folders(void)
{
    const CliVsEnvironment *const environment = cli_compile_db_vs_environment();
#if defined(_WIN32)
    if (environment == NULL)
    {
        TEST_IGNORE_MESSAGE("no Visual Studio with its C++ tools is found");
    }
    int include = 0;
    for (unsigned int at = 0u; at < environment->count; at += 1u)
    {
        include |= EMBED_CALL(cli_text_size_one.same_folded, CliTextSizeOneCfg, .one = environment->name[at],
                              .size = CLI_UNITY_LENGTH(environment->name[at]), .other_pointer = "INCLUDE");
    }
    TEST_ASSERT_TRUE(include);
    TEST_ASSERT_EQUAL_PTR(environment, cli_compile_db_vs_environment());
#else
    TEST_ASSERT_NULL(environment);
#endif
}
