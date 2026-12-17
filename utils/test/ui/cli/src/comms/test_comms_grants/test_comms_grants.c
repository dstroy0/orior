// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_grants.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/comms/comms_grants.c
//
// Its cases come from the first suite test_comms.
//
// test_comms.c: a grant names its channel and every channel under it, a key is a secret of the system's own, a listener
// receives what is sent on its channels and nothing else, a channel the key does not name is refused, a part grants
// what it starts only channels of its own, the container stores each channel's traffic, a listener by call receives in
// the speaker's thread in the order sent, and a part that leaves receives nothing more. The cases share the one
// container a process maintains, each group with parts and channels of its own, run once for the process
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/comms_internal.h"
#include "ui/cli/src/comms/transfer.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_grant_names_its_channel_and_every_channel_under_it(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust/diagnostics"));
}

void test_a_grant_names_no_other_channel(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/*", .channel = "lsp"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/*", .channel = "lspx/rust"));
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_comms_grant.grants, CliCommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/python"));
}

void test_a_grant_is_within_one_that_names_every_channel_it_names(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_inner.within, CliCommsInnerCfg, .inner = "lsp/rust", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_inner.within, CliCommsInnerCfg, .inner = "lsp/rust/*", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_comms_inner.within, CliCommsInnerCfg, .inner = "anything/at/all", .outer = "*"));
}

void test_a_grant_is_not_within_a_narrower_one(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_comms_inner.within, CliCommsInnerCfg, .inner = "lsp/*", .outer = "lsp/rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_comms_inner.within, CliCommsInnerCfg, .inner = "*", .outer = "lsp/*"));
}
