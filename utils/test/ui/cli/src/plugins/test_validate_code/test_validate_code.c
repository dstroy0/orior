// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_validate_code.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/validate_code.c
//
// Its cases: comments and strings are no code, flags find their words at their places, and theorems take their
// namespaces
#include "ui/cli/src/plugins/validate.h"
#include "ui/cli/src/plugins/validate_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_lean[NAME_MAX_LEN];

static char s_words[256];

// the work state of the validation that setUp takes and tearDown gives back
static CliValidateWorkState *s_work;

// the code of `text` read, with its words
static void code_read(const char *text)
{
    (void)EMBED_CALL(cli_validate_text_internal.code_get, CliValidateTextCtx, .work = s_work, .text = text,
                     .size = CLI_UNITY_LENGTH(text));
    cli_validate_words_get(s_work);
}

// the flags of a sample of four found
static void flags_found(void)
{
    code_read(
        "def f (x : Float) : UInt64 := 0\ntheorem t : 1 = 1 := by native_decide\nexample : True := sorry\n#eval f 1.0");
    s_work->finding_count = 0u;
    s_work->finding_used = 0ULL;
    cli_validate_flags_in(s_work);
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

void test_comments_and_strings_are_not_code(void)
{
    code_read("def x : Float := 1 -- Float\n/- Float /- nested -/ Float -/ \"Float\" theorem y");
    unsigned int floats = 0u;
    unsigned int theorem = 0u;
    unsigned int lines = 1u;
    const char *const code = s_work->code;
    for (unsigned long long at = 0ULL; at < s_work->code_size; at += 1ULL)
    {
        lines += (code[at] == '\n') ? 1u : 0u;
        floats += ((at + 5u <= s_work->code_size) &&
                   (memor.cmp(&(MemoriaCfg){.src = code + at, .other = "Float", .bytes = 5u}) == 0))
                      ? 1u
                      : 0u;
        theorem += ((at + 9u <= s_work->code_size) &&
                    (memor.cmp(&(MemoriaCfg){.src = code + at, .other = "theorem y", .bytes = 9u}) == 0))
                       ? 1u
                       : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(1u, floats);
    TEST_ASSERT_EQUAL_UINT(1u, theorem);
    TEST_ASSERT_EQUAL_UINT(2u, lines);
}

void test_flags_find_their_words(void)
{
    flags_found();
    VerbaLinea line = {s_words, EMBED_SIZEOF(s_words), 0ULL};
    for (unsigned int at = 0u; at < s_work->finding_count; at += 1u)
    {
        const char *const message = s_work->finding_text + s_work->findings[at].message;
        const char *const colon = cellul.chr(&(CatenaFinitaCfg){.src = message, .cap = POOL_BYTES, .byte = ':'});
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        // the colon lies in the message, at or past its start
        mmgr_line_put_n(&line, message,
                        (colon != EMBED_NULL) ? (unsigned long long)(colon - message) : CLI_UNITY_LENGTH(message));
    }
    CLI_TEST_ASSERT_TEXT("Float|UInt64|native_decide|#eval", s_words, line.at);
}

void test_each_flag_has_its_position_and_severity(void)
{
    flags_found();
    TEST_ASSERT_EQUAL_UINT(4u, s_work->finding_count);
    TEST_ASSERT_EQUAL_UINT(0u, s_work->findings[0].line);
    TEST_ASSERT_EQUAL_UINT(11u, s_work->findings[0].col);
    TEST_ASSERT_EQUAL_UINT(3u, s_work->findings[3].severity);
}

void test_theorems_alloc_their_namespaces(void)
{
    code_read("namespace A\ntheorem one : True := trivial\nnamespace B\nlemma two : True := trivial\nend "
              "B\nsection\ntheorem three : True := trivial\nend\nend A\ntheorem four : True := trivial");
    cli_validate_theorems_in(s_work);
    VerbaLinea line = {s_words, EMBED_SIZEOF(s_words), 0ULL};
    for (unsigned int at = 0u; at < s_work->theorem_count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? "|" : "");
        mmgr_line_put(&line, s_work->names + s_work->theorems[at]);
    }
    CLI_TEST_ASSERT_TEXT("A.one|A.B.two|A.three|four", s_words, line.at);
}
