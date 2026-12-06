// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_devcontainer_up.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/deploy/devcontainer_up.c
//
// No docker runs here. The system refuses each start of a process, and so the container that the plan names is none
// that runs yet
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/deploy/devcontainer.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/text/text.h"
#include "ui/query/src/query_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each start of a process, counted, and refused
static unsigned int s_starts;

static int process_start_given(const QueryStartedCtx *args)
{
    (void)args;
    s_starts += 1u;
    return 0;
}

static const QueryStartedNs s_test_start = {.process_start = process_start_given};

// the source compiled here, with the case's system
#define query_started_internal s_test_start
#include "ui/cli/src/deploy/devcontainer_up.c"
#undef query_started_internal

// ---- the fixture ----

static CliPlan s_plan;
static char s_error[512];

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_plan, .val = 0, .bytes = sizeof(s_plan)});
    s_starts = 0u;
    s_error[0] = '\0';
}

void tearDown(void)
{
}

// `text` put in the plan's texts: its place
static unsigned int plan_text(const char *text)
{
    const unsigned int at = s_plan.used;
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES}) + 1u;
    memor.cpy(&(MemoriaCfg){.dst = s_plan.text + at, .src = text, .bytes = size});
    s_plan.used += (unsigned int)size;
    return at;
}

// each line that the up prints, counted
static unsigned int s_printed;

static void printed(const CliEachLineSizeCfg *args)
{
    (void)args;
    s_printed += 1u;
}

// the plan's container brought up: what the call returns, why into s_error
static int up(void)
{
    char address[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int done = cli_devcontainer_up(
        &(CliDevcontainerErrMsgCfg){.err_msg = &err_msg, .plan = &s_plan, .address = address, .sink = {printed, NULL}});
    (void)mmgr_line_finish(&err_msg);
    return done;
}

// ---- the cases ----

void test_an_image_past_a_paths_room_brings_nothing_up_and_says_why(void)
{
    static char s_image[CLI_PATH_MAX_LEN + 1u];
    memor.set(&(MemoriaCfg){.dst = s_image, .val = 'i', .bytes = CLI_PATH_MAX_LEN});
    s_plan.source = CLI_SOURCE_IMAGE;
    s_plan.name = plan_text("box");
    s_plan.image = plan_text(s_image);
    TEST_ASSERT_FALSE(up());
    TEST_ASSERT_EQUAL_STRING(cli_message("devcontainer-up.image-too-long"), s_error);
    // the one start is the read of whether the container runs
    TEST_ASSERT_EQUAL_UINT(1u, s_starts);
}

void test_an_image_that_fits_goes_on_to_run_its_container(void)
{
    static char s_image[CLI_PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_image, .val = 'i', .bytes = CLI_PATH_MAX_LEN - 1u});
    s_image[CLI_PATH_MAX_LEN - 1u] = '\0';
    s_plan.source = CLI_SOURCE_IMAGE;
    s_plan.name = plan_text("box");
    s_plan.image = plan_text(s_image);
    TEST_ASSERT_FALSE(up());
    TEST_ASSERT_FALSE(cellul.eq(&(CatenaFinitaCfg){
        .src = s_error, .other = cli_message("devcontainer-up.image-too-long"), .cap = CLI_POOL_BYTES}));
    // the read of the container, then the run of the image
    TEST_ASSERT_EQUAL_UINT(2u, s_starts);
}
