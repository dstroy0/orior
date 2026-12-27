// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_axioms.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_axioms.c
//
// Its cases: a theorem's untrusted axioms go in a finding at its declaration
#include "ui/cli/src/plugins/validate.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_lean[NAME_MAX_LEN];

// the work state of the validation that setUp takes and tearDown gives back
static CliValidateWorkState *s_work;

// the code of `text` read, with its words
static void code_read(const char *text)
{
    (void)EMBED_CALL(cli_validate_text_internal.code_get, CliValidateTextCtx, .work = s_work, .text = text,
                     .size = CLI_UNITY_LENGTH(text));
    cli_validate_words_get(s_work);
}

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
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_work->json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(s_work->manifest.node,
                                  mmgr_owner_of_buf(platform_pool_series(), s_work->manifest.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&s_work->manifest),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    g_platform_guard->buf_release(s_work->output, g_plugins_owner);
    g_platform_guard->buf_release(s_work, g_plugins_owner);
    s_work = EMBED_NULL;
}

void test_a_theorems_untrusted_axioms_are_reported_at_its_declaration(void)
{
    static const char s_code[] = "theorem one : True := trivial\n";
    static const char s_answers[] =
        "{\"severity\":\"information\",\"pos\":{\"line\":9,\"column\":0},\"endPos\":null,\"fileName\":\"x.lean\","
        "\"data\":\"'one' depends on axioms: [propext, sorryAx]\",\"caption\":\"\"}\n";
    static char s_untrusted[256];
    code_read(s_code);
    cli_validate_theorems_in(s_work);
    s_work->finding_count = 0u;
    s_work->finding_used = 0ULL;
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_answers,
               .size = EMBED_SIZEOF(s_answers) - 1u, .messages = &s_work->last);
    // the answers' cell, one for each message, as the report takes it
    CliAxioms axioms[1];
    const unsigned int answers = cli_validate_mathematics(&(CliValidateAnswersCtx){.work = s_work, .axioms = axioms});
    TEST_ASSERT_EQUAL_UINT(1u, answers);
    VerbaLinea untrusted = {s_untrusted, EMBED_SIZEOF(s_untrusted), 0ULL};
    EMBED_CALL(cli_validate_answers_internal.axioms_report, CliValidateAnswersCtx, .work = s_work, .answers = answers,
               .untrusted = &untrusted, .axioms = axioms);
    TEST_ASSERT_EQUAL_UINT(1u, s_work->finding_count);
    TEST_ASSERT_EQUAL_STRING("axiom", s_work->findings[0].type);
    TEST_ASSERT_EQUAL_UINT(0u, s_work->findings[0].line);
    CLI_TEST_ASSERT_TEXT("one", s_untrusted, untrusted.at);
    TEST_ASSERT_TRUE(cellul.starts(&(CatenaFinitaCfg){.src = s_work->finding_text + s_work->findings[0].message,
                                                      .other = "one rests on sorryAx",
                                                      .cap = POOL_BYTES}));
}
