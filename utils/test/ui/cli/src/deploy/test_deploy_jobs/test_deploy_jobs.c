// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_jobs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_jobs.c
//
// Its cases come from the first suite test_deploy.
//
// test_deploy.c: patterns leave out names, paths and folders, a release is named by its UTC time, a place is a machine
// or a local folder, a tar stream contains each file with its mode and a long name in a PAX header, and a difference
// shows removed and added lines
#include "includes/base/callback_cfg/callback_cfg.h"
#include "ui/cli/src/deploy/deploy_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_jobs_do_names_its_act_and_an_unknown_word_names_none(void)
{
    TEST_ASSERT_EQUAL_INT(CLI_DEPLOY_PREVIEW,
                          EMBED_CALL(cli_deploy_table.act_get, CliDeployCfg, .word_text = "preview"));
    TEST_ASSERT_EQUAL_INT(CLI_DEPLOY_SEND, EMBED_CALL(cli_deploy_table.act_get, CliDeployCfg, .word_text = "send"));
    TEST_ASSERT_EQUAL_INT(CLI_DEPLOY_ROLL_BACK,
                          EMBED_CALL(cli_deploy_table.act_get, CliDeployCfg, .word_text = "roll back"));
    TEST_ASSERT_EQUAL_INT(-1, EMBED_CALL(cli_deploy_table.act_get, CliDeployCfg, .word_text = "ship"));
}
