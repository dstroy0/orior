// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_read.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_read.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, a release is named by its UTC time, a place is a machine
// or a local folder, a tar stream contains each file with its mode and a long name in a PAX header, and a difference
// shows removed and added lines
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the run that each internal call of a test reads
static CliDeployRun s_run;

// whether `text` reads as a local place, 1, or a machine, 0; -1 where it reads as neither
static int position_is_local(const char *text)
{
    CliDeployPosition place;
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(cli_deploy_text_internal.place, CliDeployTextCtx, .run = &s_run, .text = text, .root = "C:/tree",
                      .position_out = &place, .err_msg = &err_msg)
               ? place.here
               : -1;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_position_on_a_machine_is_not_local(void)
{
    TEST_ASSERT_EQUAL_INT(0, position_is_local("me@web1:/srv/site"));
}

void test_a_position_in_a_container_is_not_local(void)
{
    TEST_ASSERT_EQUAL_INT(0, position_is_local("docker:web:/srv"));
}

void test_a_folder_is_a_local_position(void)
{
    // a drive is the top of a whole path on Windows alone (cli_path_top)
#if defined(_WIN32)
    TEST_ASSERT_EQUAL_INT(1, position_is_local("C:/www/site"));
#else
    TEST_ASSERT_EQUAL_INT(1, position_is_local("/www/site"));
#endif
}

void test_a_folder_under_the_tree_is_a_local_position(void)
{
    TEST_ASSERT_EQUAL_INT(1, position_is_local("./out"));
}
