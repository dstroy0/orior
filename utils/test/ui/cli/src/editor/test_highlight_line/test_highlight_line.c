// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_highlight_line.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/editor/highlight_line.c
//
// test_highlight_line.c: a rule that names a state past the room of a name pushes none, and the line ends in the state
// it began in
#include "includes/text/text.h"
#include "ui/cli/src/editor/highlight.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static char s_grammar[4096];

static char s_out[1u << 16u];

static char s_state[4096];

// the grammar `text` stored under `key`: 1, or 0
static int grammar_stored(const char *key, const char *text, unsigned long long size)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(text, size, &root);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = key, .json = json, .def = root,
                      .err_msg = &err_msg);
}

// `line` colored from `state` with the grammar under `key`: 1, or 0. The state it ends in goes into s_state
static int line_colored(const char *key, const char *line, const char *state)
{
    const char *const lines[1] = {line};
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea colored = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    s_state[0] = '\0';
    if (!EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key, .state = state,
                    .lines = lines, .count = 1u, .out = &colored, .err_msg = &err_msg))
    {
        return 0;
    }
    unsigned int found = JSON_NONE;
    const Json *const json = cli_unity_parsed(s_out, colored.at, &found);
    const char *const ended =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                      .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                          .json_read = json, .object = found, .name = "states"),
                                      .index = 0u),
                   .length_pointer = EMBED_NULL);
    VerbaLinea state_line = {s_state, EMBED_SIZEOF(s_state), 0ULL};
    mmgr_line_put(&state_line, (ended != EMBED_NULL) ? ended : "");
    (void)mmgr_line_finish(&state_line);
    return 1;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    cli_unity_parsed_released();
    cli_unity_pool_emptied();
}

// ---- cli_step ----

void test_a_state_past_the_room_of_a_name_is_pushed_on_no_row(void)
{
    VerbaLinea line = {s_grammar, EMBED_SIZEOF(s_grammar), 0ULL};
    mmgr_line_put(&line, "{\"tokenizer\": {\"root\": [[\"x\", \"word\", \"@");
    for (unsigned int at = 0u; at < NAME_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'l');
    }
    mmgr_line_put(&line, "\"], [\"\\\\s+\", \"\"]]}}");
    const unsigned long long size = mmgr_line_finish(&line);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, size);
    TEST_ASSERT_TRUE(grammar_stored("long", s_grammar, size));
    TEST_ASSERT_TRUE(line_colored("long", "x", "root"));
    TEST_ASSERT_EQUAL_STRING("root", s_state);
}
