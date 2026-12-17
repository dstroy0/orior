// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_binary_ld.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/programs/binary_ld.c
//
// The folders of the Linux loader end with the system's own
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/programs/binary.h"
#include "ui/cli/src/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the source compiled here, to reach the read of a conf file of the case's own
#include "ui/cli/src/programs/binary_ld.c"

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

void test_a_conf_skips_a_folder_or_an_include_past_its_room_and_reads_the_rest(void)
{
    // The conf names a folder past a path's room, then a folder that fits. One include's folder passes a path's
    // room, and another's name passes a name's room. The last includes a file of the case's with one folder
    char dir[CLI_PATH_MAX_LEN];
    char conf[CLI_PATH_MAX_LEN];
    cli_unity_folder("binary_ld", dir);
    cli_unity_file(dir, "more.conf", "/opt/more\n");
    static char s_text[CLI_PATH_MAX_LEN * 4u];
    VerbaLinea text = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_ch(&text, '/');
    for (unsigned int at = 1u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'f');
    }
    mmgr_line_put(&text, "\n/opt/fits # a comment\ninclude /");
    for (unsigned int at = 1u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'i');
    }
    mmgr_line_put(&text, "/x.conf\ninclude ");
    mmgr_line_put(&text, dir);
    mmgr_line_ch(&text, '/');
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&text, 'n');
    }
    mmgr_line_put(&text, "\ninclude ");
    mmgr_line_put(&text, dir);
    mmgr_line_put(&text, "/more*.conf\n");
    (void)mmgr_line_finish(&text);
    cli_unity_file(dir, "ld.so.conf", s_text);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = dir, .relative = "ld.so.conf", .joined = conf);
    static char s_folders[CLI_BINARY_LINUX_FOLDERS][CLI_PATH_MAX_LEN];
    const unsigned int count =
        EMBED_CALL(cli_ld_conf, BinaryLdCtx, .path = conf, .folders = s_folders, .count = 0u, .depth = 0u);
    TEST_ASSERT_EQUAL_UINT(2u, count);
    TEST_ASSERT_EQUAL_STRING("/opt/fits", s_folders[0]);
    TEST_ASSERT_EQUAL_STRING("/opt/more", s_folders[1]);
}

void test_an_included_file_whose_name_passes_the_room_of_a_name_is_passed_over(void)
{
    static char s_long[CLI_NAME_MAX_LEN + 16u];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, "more");
    for (unsigned int at = 0u; at < CLI_NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'm');
    }
    mmgr_line_put(&line, ".conf");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    static CliIncluded s_included;
    s_included = (CliIncluded){"more", ".conf", {{0}}, 0u};
    cli_included_each(&(CliEachNameIsFolderCfg){.context = &s_included, .name = "more1.conf", .is_folder = 0});
    cli_included_each(&(CliEachNameIsFolderCfg){.context = &s_included, .name = s_long, .is_folder = 0});
    TEST_ASSERT_EQUAL_UINT(1u, s_included.count);
    TEST_ASSERT_EQUAL_STRING("more1.conf", s_included.names[0]);
}
