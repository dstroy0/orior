// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_comms_grants.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/network/comms/comms.c
//
// The cases share the one container of the process. Each group has parts and channels of its own, and runs once
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/network/comms/comms.c"
#include "includes/network/comms/comms.h"
#include "includes/network/comms/comms_grants.c"
#include "includes/network/comms/comms_serve.c"
#include "includes/network/comms/comms_view.c"
#include "includes/network/transfer/transfer.h"
#include "ui/cli/src/comms/cli_comms_command.c"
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
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust"));
    TEST_ASSERT_TRUE(
        EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp/rust/diagnostics"));
}

void test_a_grant_names_no_other_channel(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lsp"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/*", .channel = "lspx/rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_grant.grants, CommsGrantCfg, .grant = "lsp/rust", .channel = "lsp/python"));
}

void test_a_grant_is_within_one_that_names_every_channel_it_names(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/rust", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/rust/*", .outer = "lsp/*"));
    TEST_ASSERT_TRUE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "anything/at/all", .outer = "*"));
}

void test_a_grant_is_not_within_a_narrower_one(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "lsp/*", .outer = "lsp/rust"));
    TEST_ASSERT_FALSE(EMBED_CALL(comms_inner.within, CommsInnerCfg, .inner = "*", .outer = "lsp/*"));
}
