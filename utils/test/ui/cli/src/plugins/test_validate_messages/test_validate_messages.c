// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_messages.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_messages.c
//
// Its cases: messages read Lean's JSON, and each stops at its barrier or at none. A theorem's axioms read, and the
// copy raises the file's own limits
#include "ui/cli/src/plugins/validate.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_lean_output[] =
    "{\"severity\":\"error\",\"pos\":{\"line\":3,\"column\":2},\"endPos\":{\"line\":3,\"column\":9},"
    "\"retainFullRange\":false,\"fileName\":\"x.lean\",\"data\":\"(deterministic) timeout at `whnf`, max number of "
    "heartbeats (200000) has been reached\",\"caption\":\"\"}\n"
    "{\"severity\":\"information\",\"pos\":{\"line\":9,\"column\":0},\"endPos\":null,\"fileName\":\"x.lean\","
    "\"data\":\"'A.one' depends on axioms: [propext, sorryAx]\",\"caption\":\"\"}\nStack overflow detected. "
    "Aborting.\n";

static const char *const s_limit_names[1] = {"maxHeartbeats"};
static const unsigned long long s_limit_values[1] = {800000ULL};

static CliProverMessages s_messages;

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

// the name of the barrier a message stopped at, the empty string where none
static const char *barrier_of(const CliProverMessage *message)
{
    const int barrier = EMBED_CALL(cli_validate_messages_internal.barrier_get, CliValidateMessagesCtx, .work = s_work,
                                   .messages_read = &s_messages, .message = message);
    return (barrier >= 0) ? s_work->tool.barriers[barrier].name : "";
}

// a message of `text` and `type` placed in the messages' texts, of the first line
static CliProverMessage message_of(const char *text, const char *type)
{
    CliProverMessage message = {
        1u, 0u, 0u, 0u, 1u, s_messages.used, CLI_UNITY_LENGTH(text), 0ULL, CLI_UNITY_LENGTH(type)};
    memor.cpy(&(MemoriaCfg){.dst = s_messages.text + s_messages.used, .src = text, .bytes = CLI_UNITY_LENGTH(text)});
    s_messages.used += CLI_UNITY_LENGTH(text);
    message.type = s_messages.used;
    memor.cpy(&(MemoriaCfg){.dst = s_messages.text + s_messages.used, .src = type, .bytes = CLI_UNITY_LENGTH(type)});
    s_messages.used += CLI_UNITY_LENGTH(type);
    return message;
}

// the messages emptied
static void messages_emptied(void)
{
    s_messages.count = 0u;
    s_messages.used = 0ULL;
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

void test_messages_read_leans_json_each_at_its_position(void)
{
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_lean_output,
               .size = EMBED_SIZEOF(s_lean_output) - 1u, .messages = &s_messages);
    TEST_ASSERT_EQUAL_UINT(3u, s_messages.count);
    TEST_ASSERT_EQUAL_UINT(2u, s_messages.message[0].line);
    TEST_ASSERT_EQUAL_UINT(2u, s_messages.message[0].col);
    TEST_ASSERT_EQUAL_UINT(9u, s_messages.message[0].end_col);
}

void test_information_is_a_note(void)
{
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_lean_output,
               .size = EMBED_SIZEOF(s_lean_output) - 1u, .messages = &s_messages);
    TEST_ASSERT_EQUAL_UINT(3u, s_messages.message[1].severity);
}

void test_a_timeout_is_the_heartbeats_barrier(void)
{
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_lean_output,
               .size = EMBED_SIZEOF(s_lean_output) - 1u, .messages = &s_messages);
    TEST_ASSERT_EQUAL_STRING("maxHeartbeats", barrier_of(&s_messages.message[0]));
}

void test_a_stack_overflow_is_the_kernels_recursion_barrier(void)
{
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_lean_output,
               .size = EMBED_SIZEOF(s_lean_output) - 1u, .messages = &s_messages);
    TEST_ASSERT_EQUAL_STRING("kernel deep recursion", barrier_of(&s_messages.message[2]));
}

void test_a_theorems_axioms_are_read(void)
{
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long list = 0ULL;
    unsigned long long list_size = 0ULL;
    EMBED_CALL(cli_validate_size_internal.messages_get, CliValidateSizeCtx, .work = s_work, .output = s_lean_output,
               .size = EMBED_SIZEOF(s_lean_output) - 1u, .messages = &s_messages);
    const CliProverMessage *const axioms = &s_messages.message[1];
    const char *const text = s_messages.text + axioms->text;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_validate_text_internal.axioms_get, CliValidateTextCtx, .work = s_work, .text = text,
                                .size = axioms->text_size, .name = &name, .name_size = &name_size, .list = &list,
                                .list_size = &list_size));
    CLI_TEST_ASSERT_TEXT("A.one", text + name, name_size);
    CLI_TEST_ASSERT_TEXT("propext, sorryAx", text + list, list_size);
}

void test_a_theorem_with_no_axioms_is_read(void)
{
    static const char s_none[] = "'t' does not depend on any axioms";
    unsigned long long name = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long list = 0ULL;
    unsigned long long list_size = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_validate_text_internal.axioms_get, CliValidateTextCtx, .work = s_work,
                                .text = s_none, .size = EMBED_SIZEOF(s_none) - 1u, .name = &name,
                                .name_size = &name_size, .list = &list, .list_size = &list_size));
    CLI_TEST_ASSERT_TEXT("t", s_none + name, name_size);
    TEST_ASSERT_EQUAL_UINT64(0ULL, list_size);
}

void test_an_instance_timeout_is_its_own_barrier(void)
{
    messages_emptied();
    const CliProverMessage synth = message_of(
        "failed to synthesize\n  Foo\n(deterministic) timeout at `isDefEq`, max number of heartbeats (20000) has "
        "been reached\nUse `set_option synthInstance.maxHeartbeats <num>` to set the limit.",
        "runtime.maxHeartbeats");
    TEST_ASSERT_EQUAL_STRING("synthInstance.maxHeartbeats", barrier_of(&synth));
}

void test_a_messages_type_names_its_barrier(void)
{
    messages_emptied();
    const CliProverMessage depth = message_of("anything", "runtime.maxRecDepth");
    TEST_ASSERT_EQUAL_STRING("maxRecDepth", barrier_of(&depth));
}

void test_a_fault_of_the_proof_is_no_barrier(void)
{
    messages_emptied();
    const CliProverMessage mismatch = message_of("type mismatch\n  h\nhas type", "[anonymous]");
    TEST_ASSERT_EQUAL_STRING("", barrier_of(&mismatch));
}

void test_the_copy_raises_the_files_limits_and_queries_each_theorems_axioms(void)
{
    static const char s_text[] = "set_option maxHeartbeats 400000 in\ntheorem t : True := trivial";
    static const char s_tail[] = "#print axioms t\n";
    char changed[256];
    code_read(s_text);
    cli_validate_theorems_in(s_work);
    VerbaLinea line = {changed, EMBED_SIZEOF(changed), 0ULL};
    const unsigned long long size =
        EMBED_CALL(cli_validate_text_size_internal.copy_get, CliValidateTextSizeCtx, .work = s_work, .text = s_text,
                   .size = EMBED_SIZEOF(s_text) - 1u, .names = s_limit_names, .values = s_limit_values, .count = 1u,
                   .changed = &line);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(EMBED_SIZEOF(s_tail) - 1u, size);
    TEST_ASSERT_TRUE(cellul.starts(
        &(CatenaFinitaCfg){.src = s_work->copy, .other = "set_option maxHeartbeats 800000 in\n", .cap = POOL_BYTES}));
    TEST_ASSERT_EQUAL_MEMORY(s_tail, s_work->copy + size - (EMBED_SIZEOF(s_tail) - 1u), EMBED_SIZEOF(s_tail) - 1u);
}

void test_the_copy_reports_what_it_changed(void)
{
    static const char s_text[] = "set_option maxHeartbeats 400000 in\ntheorem t : True := trivial";
    char changed[256];
    code_read(s_text);
    cli_validate_theorems_in(s_work);
    VerbaLinea line = {changed, EMBED_SIZEOF(changed), 0ULL};
    (void)EMBED_CALL(cli_validate_text_size_internal.copy_get, CliValidateTextSizeCtx, .work = s_work, .text = s_text,
                     .size = EMBED_SIZEOF(s_text) - 1u, .names = s_limit_names, .values = s_limit_values, .count = 1u,
                     .changed = &line);
    CLI_TEST_ASSERT_TEXT("line 1: set_option maxHeartbeats 400000, checked at 800000", changed, line.at);
}

void test_a_limit_of_zero_is_unchanged(void)
{
    static const char s_zero[] = "set_option maxHeartbeats 0 in\n";
    char changed[256];
    code_read(s_zero);
    s_work->theorem_count = 0u;
    VerbaLinea line = {changed, EMBED_SIZEOF(changed), 0ULL};
    const unsigned long long size =
        EMBED_CALL(cli_validate_text_size_internal.copy_get, CliValidateTextSizeCtx, .work = s_work, .text = s_zero,
                   .size = EMBED_SIZEOF(s_zero) - 1u, .names = s_limit_names, .values = s_limit_values, .count = 1u,
                   .changed = &line);
    TEST_ASSERT_GREATER_OR_EQUAL_UINT64(25ULL, size);
    CLI_TEST_ASSERT_CONTAINS("maxHeartbeats 0 in", s_work->copy);
    TEST_ASSERT_EQUAL_UINT64(0ULL, line.at);
}
