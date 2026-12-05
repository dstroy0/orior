// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_deploy_standing.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/deploy_standing.c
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

static char s_printed[1024];

static VerbaLinea s_printed_line = {s_printed, sizeof(s_printed), 0ULL};

// a line the run prints appended to the others, `|` between them
static void line_printed(const CliEachLineSizeCfg *args)
{
    mmgr_line_put(&s_printed_line, (s_printed_line.at > 0ULL) ? "|" : "");
    mmgr_line_put_n(&s_printed_line, args->line, args->size);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_difference_shows_the_removed_and_added_lines(void)
{
    s_printed_line.at = 0ULL;
    s_run.print = line_printed;
    s_run.context = NULL;
    EMBED_CALL(cli_deploy_old_internal.difference, CliDeployOldCtx, .run = &s_run, .old = "a\nb\nc\n", .old_size = 6ULL,
               .new_text = "a\nB\nc\n", .new_size = 6ULL);
    CLI_TEST_ASSERT_TEXT("  @@ line 2|  - b|  + B", s_printed, s_printed_line.at);
}
