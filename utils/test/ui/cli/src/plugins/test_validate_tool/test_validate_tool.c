// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_tool.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_tool.c
//
// Its cases: the Lean tool reads its toolchain and its barriers
#include "ui/cli/src/plugins/validate.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_lean[CLI_NAME_MAX_LEN];

// the work state of the validation that setUp takes and tearDown gives back
static CliValidateWorkState *s_work;

void setUp(void)
{
    cli_unity_begun();
    TEST_ASSERT_TRUE_MESSAGE(EMBED_CALL(cli_validate.tool_for, CliValidateCfg, .language = "lean", .id = s_lean),
                             "the tool for a language is found with no validation's memory allocated");
    s_work = cli_validate_work_taken();
    TEST_ASSERT_NOT_NULL_MESSAGE(s_work, "a validation's memory is allocated");
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(cli_validate_id_internal.tool_read, CliValidateIdCtx, .work = s_work, .id = s_lean),
        "impero comes with a tool for Lean");
}

void tearDown(void)
{
    g_platform_guard->buf_release(s_work->json.node, mmgr_owner_of_buf(platform_pool_series(), s_work->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&s_work->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(s_work->manifest.node,
                                  mmgr_owner_of_buf(platform_pool_series(), s_work->manifest.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&s_work->manifest),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(s_work->output, g_cli_plugins_owner);
    g_platform_guard->buf_release(s_work, g_cli_plugins_owner);
    s_work = NULL;
}

void test_the_lean_tool_reads_its_toolchain(void)
{
    TEST_ASSERT_EQUAL_STRING("lean", s_work->tool.toolchain);
}

void test_the_lean_tool_reads_its_barriers(void)
{
    int heartbeats = 0;
    for (unsigned int at = 0u; at < s_work->tool.barrier_count; at += 1u)
    {
        heartbeats |= cellul.eq(
            &(CatenaFinitaCfg){.src = s_work->tool.barriers[at].name, .other = "maxHeartbeats", .cap = CLI_POOL_BYTES});
    }
    TEST_ASSERT_TRUE(heartbeats);
}
