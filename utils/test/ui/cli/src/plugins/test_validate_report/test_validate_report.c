// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_report.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_report.c
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the work state of the cases
static CliValidateWorkState s_work;
// the barrier that each message of the first and of the last check names, -1 for none
static int s_first_barrier[16];
static int s_last_barrier[16];
// what the test's checks of mathematics and flags find, each a finding of its type at its line, and their counts
static unsigned int s_math_lines[8];
static unsigned int s_math_count;
static unsigned int s_flag_lines[8];
static unsigned int s_flag_count;
// whether the test's report of axioms names a theorem past the trusted ones
static int s_untrusted;
// the temporary cells of the plugins' owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

static int barrier_given(const CliValidateMessagesCtx *args)
{
    // Explicit cast takes the message's place in its check, below the count of the test's messages
    const unsigned int at = (unsigned int)(args->message - args->messages_read->message);
    return (args->messages_read == &args->work->first) ? s_first_barrier[at] : s_last_barrier[at];
}

static unsigned int key_given(const CliValidateAtCtx *args)
{
    return args->at;
}

// whether the text is the type that the tool's audit names a repeat
static int in_array_given(const CliValidateJsonCtx *args)
{
    return (args->length == 8ULL) &&
           (memor.cmp(&(MemoriaCfg){.src = args->text, .other = "repeated", .bytes = 8u}) == 0);
}

static void axioms_given(const CliValidateAnswersCtx *args)
{
    if (s_untrusted)
    {
        mmgr_line_put(args->untrusted, "pi_irrational");
    }
}

// a finding of the type `type`, an error at `line`, with the message `message`
static void finding_put(CliValidateWorkState *work, const char *type, unsigned int line, unsigned int col,
                        unsigned int severity, const char *message)
{
    const CliFinding finding = {line, col, line, col + 1u, severity, type, -1, 0ULL, 0ULL};
    cli_validate_finding_append(&(CliValidateLengthCtx){.work = work,
                                                        .finding = &finding,
                                                        .message_text = message,
                                                        .length = CLI_UNITY_LENGTH(message),
                                                        .lifted = EMBED_NULL});
}

static unsigned int mathematics_given(const CliValidateAnswersCtx *args)
{
    for (unsigned int at = 0u; at < s_math_count; at += 1u)
    {
        finding_put(args->work, "math", s_math_lines[at], 4u, 1u, "a goal is left");
    }
    return 0u;
}

static void flags_given(CliValidateWorkState *work)
{
    for (unsigned int at = 0u; at < s_flag_count; at += 1u)
    {
        finding_put(work, "flag", s_flag_lines[at], 0u, 1u, "sorry");
    }
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses a temporary cell of the plugins' owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    if ((owner == g_plugins_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return EMBED_NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

static const CliValidateMessagesNs s_test_messages = {.barrier_get = barrier_given};
static const CliValidateAtNs s_test_at = {.key_get = key_given};
static const CliValidateJsonNs s_test_json = {.in_array = in_array_given};
static const CliValidateAnswersNs s_test_answers = {.axioms_report = axioms_given};

// the source compiled here, with the test's barriers, keys, repeats, axioms, mathematics, flags and guard
#define cli_validate_messages_internal s_test_messages
#define cli_validate_at_internal s_test_at
#define cli_validate_json_internal s_test_json
#define cli_validate_answers_internal s_test_answers
#define cli_validate_mathematics mathematics_given
#define cli_validate_flags_in flags_given
#define g_platform_guard s_test_guard
#include "ui/cli/src/plugins/validate_report.c"
#undef cli_validate_messages_internal
#undef cli_validate_at_internal
#undef cli_validate_json_internal
#undef cli_validate_answers_internal
#undef cli_validate_mathematics
#undef cli_validate_flags_in
#undef g_platform_guard

// the report that a case writes
static char s_report_text[1u << 16u];
static VerbaLinea s_report = {s_report_text, EMBED_SIZEOF(s_report_text), 0ULL};

// a message of the check `messages` at `line`: its severity, its text and its type
static void message_put(CliProverMessages *messages, unsigned int line, unsigned int severity, const char *text,
                        const char *type)
{
    CliProverMessage *const message = &messages->message[messages->count];
    messages->count += 1u;
    *message = (CliProverMessage){severity, line, 4u, line, 9u, messages->used, CLI_UNITY_LENGTH(text), 0ULL, 0ULL};
    memor.cpy(&(MemoriaCfg){.dst = messages->text + messages->used, .src = text, .bytes = CLI_UNITY_LENGTH(text) + 1u});
    messages->used += CLI_UNITY_LENGTH(text) + 1ULL;
    message->type = messages->used;
    message->type_size = CLI_UNITY_LENGTH(type);
    memor.cpy(&(MemoriaCfg){.dst = messages->text + messages->used, .src = type, .bytes = CLI_UNITY_LENGTH(type) + 1u});
    messages->used += CLI_UNITY_LENGTH(type) + 1ULL;
}

// a barrier of the tool: its name, what it stops, and what lifts it
static void barrier_put(const char *name)
{
    CliBarrier *const barrier = &s_work.tool.barriers[s_work.tool.barrier_count];
    s_work.tool.barrier_count += 1u;
    barrier->name = name;
    barrier->about = "the check's time";
    barrier->lift = "maxHeartbeats";
}

// the report of `project` and `path` written into s_report
static void reported(const char *project)
{
    s_report.at = 0ULL;
    cli_validate_report(
        &(CliValidateProjectCtx){.project = project, .path = "Main.lean", .report = &s_report, .work = &s_work});
    (void)mmgr_line_finish(&s_report);
}

void setUp(void)
{
    cli_unity_begun();
    memor.set(&(MemoriaCfg){.dst = &s_work, .val = 0, .bytes = EMBED_SIZEOF(s_work)});
    s_work.tool.name = "lean";
    s_work.tool.patience = 120ULL;
    s_work.tool.trusted = JSON_NONE;
    s_work.lines = 100ULL;
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        s_first_barrier[at] = -1;
        s_last_barrier[at] = -1;
    }
    s_math_count = 0u;
    s_flag_count = 0u;
    s_untrusted = 0;
    s_grants = ~0u;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    s_report_text[0] = '\0';
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_a_check_that_found_nothing_passes(void)
{
    memor.cpy(&(MemoriaCfg){.dst = s_work.checks, .src = "{\"n\":1}", .bytes = 7u});
    s_work.checks_size = 7ULL;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("{\"tool\":\"lean\",\"file\":\"Main.lean\",\"project\":null,\"passes\":true",
                             s_report_text);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("validate-report.checks"), s_report_text);
    CLI_TEST_ASSERT_CONTAINS("\"checks\":[{\"n\":1}],\"findings\":[]}", s_report_text);
}

void test_a_check_of_theorems_names_their_count_and_its_project(void)
{
    s_work.theorem_count = 3u;
    reported("lake");
    CLI_TEST_ASSERT_CONTAINS("\"project\":\"lake\"", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("3", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":true", s_report_text);
}

void test_a_check_past_its_patience_fails(void)
{
    s_work.late = 1;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":false", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("120", s_report_text);
}

void test_each_barrier_the_first_check_stopped_at_is_a_finding_with_what_its_lift_came_to(void)
{
    barrier_put("heartbeats");
    barrier_put("depth");
    barrier_put("recursion");
    barrier_put("unused");
    s_work.has_grown[0] = 1;
    s_work.grown[0] = 400000ULL;
    s_work.stuck[2] = 1;
    s_work.stuck_at[2] = 4096ULL;
    message_put(&s_work.first, 5u, 1u, "deterministic timeout\nmore", "barrier");
    s_first_barrier[0] = 0;
    message_put(&s_work.first, 3u, 1u, "maximum depth", "barrier");
    s_first_barrier[1] = 1;
    message_put(&s_work.first, 9u, 1u, "maximum recursion", "barrier");
    s_first_barrier[2] = 2;
    message_put(&s_work.first, 9u, 2u, "a warning", "barrier");
    s_first_barrier[3] = 0;
    message_put(&s_work.first, 200u, 1u, "past the file", "barrier");
    s_first_barrier[4] = 0;
    message_put(&s_work.first, 1u, 1u, "no barrier", "error");
    message_put(&s_work.last, 3u, 2u, "a warning there", "barrier");
    s_last_barrier[0] = 1;
    message_put(&s_work.last, 3u, 1u, "no barrier there", "error");
    message_put(&s_work.last, 3u, 1u, "maximum depth", "barrier");
    s_last_barrier[2] = 1;
    message_put(&s_work.last, 3u, 1u, "maximum depth", "barrier");
    s_last_barrier[3] = 0;
    message_put(&s_work.last, 4u, 1u, "elsewhere", "barrier");
    s_last_barrier[4] = 1;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":false", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("heartbeats 400000", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("4096", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("{\"line\":3,\"col\":4,\"end_line\":3,\"end_col\":9,\"severity\":1,\"type\":\"barrier\","
                             "\"barrier\":\"depth\"",
                             s_report_text);
    CLI_TEST_ASSERT_CONTAINS("\"severity\":3,\"type\":\"barrier\",\"barrier\":\"heartbeats\"", s_report_text);
    CLI_TEST_ASSERT_NOT_CONTAINS("more", s_report_text);
    TEST_ASSERT_EQUAL_UINT(3u, s_work.finding_count);
    TEST_ASSERT_EQUAL_UINT(3u, s_work.findings[0].line);
    TEST_ASSERT_EQUAL_UINT(5u, s_work.findings[1].line);
}

void test_two_lifted_barriers_are_named_in_the_order_of_their_names(void)
{
    barrier_put("zeta");
    barrier_put("alpha");
    barrier_put("mid");
    s_work.has_grown[0] = 1;
    s_work.grown[0] = 8ULL;
    s_work.has_grown[1] = 1;
    s_work.grown[1] = 9ULL;
    message_put(&s_work.first, 5u, 1u, "z", "barrier");
    s_first_barrier[0] = 0;
    message_put(&s_work.first, 6u, 1u, "a", "barrier");
    s_first_barrier[1] = 1;
    message_put(&s_work.first, 7u, 1u, "m", "barrier");
    s_first_barrier[2] = 2;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("alpha 9, zeta 8", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":true", s_report_text);
}

void test_mathematics_that_the_check_found_wrong_fails_it_once_or_more(void)
{
    s_math_lines[0] = 7u;
    s_math_count = 1u;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":false", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("\"type\":\"math\",\"barrier\":null,\"message\":\"a goal is left\",\"lifted\":null",
                             s_report_text);
    s_work.finding_count = 0u;
    s_work.finding_used = 0ULL;
    s_math_lines[1] = 2u;
    s_math_count = 2u;
    reported(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(2u, s_work.findings[0].line);
}

void test_an_audit_takes_out_the_mathematics_that_a_better_message_repeats_and_names_untrusted_axioms(void)
{
    static const char s_trusted[] = "[\"propext\", \"Quot.sound\"]";
    char why[128];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &s_work.json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    s_work.tool.trusted =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &s_work.json,
                   .text = s_trusted, .size = CLI_UNITY_LENGTH(s_trusted), .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_plugins_owner);
    s_work.tool.audited = 1;
    s_math_lines[0] = 4u;
    s_math_lines[1] = 8u;
    s_math_count = 2u;
    message_put(&s_work.last, 4u, 1u, "the gap", "repeated");
    message_put(&s_work.last, 8u, 1u, "other", "other");
    s_untrusted = 1;
    finding_put(&s_work, "note", 1u, 0u, 3u, "a note");
    finding_put(&s_work, "math", 4u, 2u, 1u, "another column");
    reported(EMBED_NULL);
    g_platform_guard->buf_release(s_work.json.node, g_plugins_owner);
    TEST_ASSERT_EQUAL_UINT(3u, s_work.finding_count);
    CLI_TEST_ASSERT_CONTAINS("pi_irrational", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("propext, Quot.sound", s_report_text);
}

void test_a_flag_or_an_own_setting_is_named_in_the_verdict(void)
{
    s_flag_lines[0] = 3u;
    s_flag_count = 1u;
    finding_put(&s_work, "axiom", 9u, 0u, 1u, "an axiom");
    memor.cpy(&(MemoriaCfg){.dst = s_work.own, .src = "maxRecDepth 2000", .bytes = 16u});
    s_work.own_size = 16ULL;
    reported(EMBED_NULL);
    CLI_TEST_ASSERT_CONTAINS("\"passes\":false", s_report_text);
    CLI_TEST_ASSERT_CONTAINS("maxRecDepth 2000", s_report_text);
}

void test_findings_of_one_line_go_in_the_order_of_their_columns(void)
{
    finding_put(&s_work, "note", 5u, 9u, 3u, "c");
    finding_put(&s_work, "note", 5u, 2u, 3u, "b");
    finding_put(&s_work, "note", 2u, 7u, 3u, "a");
    finding_put(&s_work, "note", 5u, 2u, 3u, "b2");
    reported(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(2u, s_work.findings[0].line);
    TEST_ASSERT_EQUAL_UINT(2u, s_work.findings[1].col);
    TEST_ASSERT_EQUAL_STRING("b", s_work.finding_text + s_work.findings[1].message);
    TEST_ASSERT_EQUAL_STRING("b2", s_work.finding_text + s_work.findings[2].message);
    TEST_ASSERT_EQUAL_UINT(9u, s_work.findings[3].col);
}

void test_a_finding_past_the_max_or_past_its_text_is_left_out(void)
{
    s_work.finding_count = CLI_VALIDATE_FINDINGS;
    finding_put(&s_work, "note", 1u, 0u, 3u, "x");
    TEST_ASSERT_EQUAL_UINT(CLI_VALIDATE_FINDINGS, s_work.finding_count);
    s_work.finding_count = 0u;
    s_work.finding_used = CLI_VALIDATE_FINDING_TEXT - 2ULL;
    finding_put(&s_work, "note", 1u, 0u, 3u, "xy");
    TEST_ASSERT_EQUAL_UINT(0u, s_work.finding_count);
    const CliFinding finding = {1u, 0u, 1u, 1u, 3u, "note", -1, 0ULL, 0ULL};
    s_work.finding_used = CLI_VALIDATE_FINDING_TEXT - 4ULL;
    cli_validate_finding_append(&(CliValidateLengthCtx){
        .work = &s_work, .finding = &finding, .message_text = "x", .length = 1ULL, .lifted = "lifted"});
    TEST_ASSERT_EQUAL_UINT(0u, s_work.finding_count);
}

void test_a_report_whose_cells_the_pool_refuses_writes_nothing_or_its_findings_unsorted(void)
{
    cli_unity_pool_filled(g_plugins_owner);
    reported(EMBED_NULL);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_STRING("", s_report_text);
    s_grants = 1u;
    reported(EMBED_NULL);
    TEST_ASSERT_EQUAL_STRING("", s_report_text);
    finding_put(&s_work, "note", 5u, 0u, 3u, "late");
    finding_put(&s_work, "note", 1u, 0u, 3u, "early");
    s_grants = 2u;
    reported(EMBED_NULL);
    TEST_ASSERT_EQUAL_UINT(5u, s_work.findings[0].line);
}
