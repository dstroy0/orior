// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_plugins_grammar.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/plugins/plugins_grammar.c
//
// Its cases come from the first suite test_highlight.
//
// test_highlight.c: the checks of the coloring. A JSON line with a string of thousands of characters colors. The rules
// of a line color it, each token a run of its own. A state carries to the next line. Columns count as the page counts
// them. A rule reads its groups, and a grammar reads its includes.
//
// What matches no rule has no token. A grammar gives its leaves a line at a time. Colorings run at once, beside one
// another and within one another. A grammar takes a new store while a coloring reads it. The store keeps the grammar of
// a language plugin under the key of its id. The grammars of C, Python, Rust and JavaScript name the parameters of a
// function, their types and the locals of a body
#include "includes/base/job_ring/job_ring.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/text.h"
#include "ui/cli/src/editor/highlight.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_grammar[] =
    "{\"keywords\": [\"if\", \"return\"], \"tokenizer\": {\"root\": ["
    "[{\"pattern\": \"(\\\\w+)(:)\", \"flags\": \"\"}, [\"label\", \"delimiter\"]],"
    "[{\"pattern\": \"[a-z_]\\\\w*\", \"flags\": \"\"}, {\"cases\": {\"@keywords\": \"keyword\", \"@default\": "
    "\"identifier\"}}],"
    "[{\"pattern\": \"\\\\d+\", \"flags\": \"\"}, \"number\"],"
    "[{\"pattern\": \"\\\"\", \"flags\": \"\"}, \"string\", \"@string\"],"
    "[{\"pattern\": \"\\\\/\\\\*\", \"flags\": \"\"}, \"comment\", \"@comment\"],"
    "[{\"pattern\": \"[()]\", \"flags\": \"\"}, \"@brackets\"],"
    "{\"include\": \"@space\"}],"
    "\"space\": [[{\"pattern\": \"\\\\s+\", \"flags\": \"\"}, \"\"]],"
    "\"string\": [[{\"pattern\": \"[^\\\"]+\", \"flags\": \"\"}, \"string\"], [{\"pattern\": \"\\\"\", \"flags\": "
    "\"\"}, "
    "\"string\", \"@pop\"]],"
    "\"comment\": [[{\"pattern\": \"[^*]+\", \"flags\": \"\"}, \"comment\"], [{\"pattern\": \"\\\\*\\\\/\", \"flags\": "
    "\"\"}, \"comment\", \"@pop\"], [{\"pattern\": \"\\\\*\", \"flags\": \"\"}, \"comment\"]]}}";

static char s_out[1u << 20u];

static char s_state[256];

static char s_runs[1u << 16u];

static int s_test_grammar_stored;

// the grammar of `size` bytes of JSON, its `member` where it is not EMBED_NULL, stored under `key`: 1, or 0 where the
// store refuses it
static int grammar_stored(const char *key, const char *text, unsigned long long size, const char *member)
{
    unsigned int root = JSON_NONE;
    const Json *const json = cli_unity_parsed(text, size, &root);
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = key, .json = json,
                      .def = (member != EMBED_NULL) ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                                 .json_read = json, .object = root, .name = member)
                                                    : root,
                      .err_msg = &err_msg);
}

// `line` colored from `state` with the grammar under `key`, its runs `column name` joined by `|` in s_runs, and the
// state it ends in in s_state
static const char *line_colored(const char *key, const char *line, const char *state)
{
    const char *const lines[1] = {line};
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea colored = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    VerbaLinea runs_line = {s_runs, EMBED_SIZEOF(s_runs), 0ULL};
    s_state[0] = '\0';
    if (EMBED_CALL(cli_highlight_key_err_msg.color, CliHighlightKeyErrMsgCfg, .key = key, .state = state,
                   .lines = lines, .count = 1u, .out = &colored, .err_msg = &err_msg))
    {
        unsigned int found = JSON_NONE;
        const Json *const json = cli_unity_parsed(s_out, colored.at, &found);
        const unsigned int names = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                              .object = found, .name = "names");
        const unsigned int runs = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                                 .json_read = json, .object = found, .name = "runs"),
                                             .index = 0u);
        for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = runs, .index = at) != JSON_NONE;
             at += 1u)
        {
            const unsigned int run = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                .json_read = json, .array = runs, .index = at);
            const unsigned int column = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                   .json_read = json, .array = run, .index = 0u);
            const unsigned int name = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                 .json_read = json, .array = run, .index = 1u);
            unsigned int index = 0u;
            for (unsigned long long digit = 0ULL; digit < json->node[name].length; digit += 1ULL)
            {
                // a digit's value is below 10
                index = index * 10u + (unsigned int)(json->text[json->node[name].text + digit] - '0');
            }
            const char *const named =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = names, .index = index),
                           .length_pointer = EMBED_NULL);
            mmgr_line_put(&runs_line, (at > 0u) ? "|" : "");
            mmgr_line_put_n(&runs_line, json->text + json->node[column].text, json->node[column].length);
            mmgr_line_ch(&runs_line, ' ');
            mmgr_line_put(&runs_line, (named != EMBED_NULL) ? named : "?");
        }
        const char *const ended =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = found, .name = "states"),
                                          .index = 0u),
                       .length_pointer = EMBED_NULL);
        const char *const copied = (ended != EMBED_NULL) ? ended : "";
        memor.cpy(&(MemoriaCfg){.dst = s_state, .src = copied, .bytes = CLI_UNITY_LENGTH(copied) + 1u});
    }
    (void)mmgr_line_finish(&runs_line);
    return s_runs;
}

// the line `text` colored by the grammar of the plugin `id` from root, asserted against `required`
static void assert_plugin_line(const char *id, const char *text, const char *required)
{
    char key[NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = id, .key = key, .err_msg = &err_msg), id);
    TEST_ASSERT_EQUAL_STRING(required, line_colored(key, text, "root"));
}

void setUp(void)
{
    cli_unity_begun();
    if (!s_test_grammar_stored)
    {
        s_test_grammar_stored = 1;
        TEST_ASSERT_TRUE(grammar_stored("test", s_grammar, EMBED_SIZEOF(s_grammar) - 1u, EMBED_NULL));
    }
}

void tearDown(void)
{
}

void test_a_plugin_there_is_none_of_is_refused_with_error(void)
{
    char key[NAME_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(plugins_id_key.grammar_store, PluginsIdKeyCfg, .id = "no_such_plugin", .key = key,
                                 .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, err_msg.at);
}

void test_cs_prototype_names_its_parameters_and_their_types(void)
{
    assert_plugin_line("c", "static int add(const char *name, unsigned int count);",
                       "0 keyword|6 |7 type|10 |11 identifier.declaration.function|14 "
                       "delimiter.bracket.parameter.depth.open|15 keyword|20 |21 type.string|25 |26 operator.memory|27 "
                       "identifier.parameter|31 delimiter.separator|32 |33 type.number|41 |42 type.number|45 |46 "
                       "identifier.parameter|51 delimiter.bracket.parameter.depth.close|52 delimiter.statement");
}

void test_a_c_pointer_to_a_function_names_no_function_and_its_type_is_a_type(void)
{
    assert_plugin_line("c", "static int (*s_aside_work)(void);",
                       "0 keyword|6 |7 type|10 |11 delimiter.bracket.depth.open|12 operator.memory|13 identifier|25 "
                       "delimiter.bracket.depth.close|26 delimiter.bracket.depth.open|27 type|31 "
                       "delimiter.bracket.depth.close|32 delimiter.statement");
}

void test_a_c_function_that_returns_a_pointer_is_named_inside_its_brackets(void)
{
    assert_plugin_line(
        "c", "const unsigned int (*khw_frame_cases(unsigned int *count))[2]",
        "0 keyword|5 |6 type|14 |15 type|18 |19 delimiter.bracket.depth.open|20 operator.memory|21 "
        "identifier.declaration.function|36 delimiter.bracket.parameter.depth.open|37 type.number|45 |46 "
        "type.number|49 |50 operator.memory|51 identifier.parameter|56 "
        "delimiter.bracket.parameter.depth.close|57 delimiter.bracket.depth.close|58 "
        "delimiter.bracket.depth.open|59 number|60 delimiter.bracket.depth.close");
}

void test_a_c_variable_at_file_scope_is_a_declaration(void)
{
    assert_plugin_line("c", "static unsigned int total = 0u;",
                       "0 keyword|6 |7 type.number|15 |16 type.number|19 |20 identifier.declaration.variable|25 |26 "
                       "operator.assign|27 |28 number|29 number.suffix|30 delimiter.statement");
}

void test_a_c_struct_named_ahead_declares_no_variable(void)
{
    assert_plugin_line("c", "struct shape;", "0 keyword|6 |7 identifier|12 delimiter.statement");
}

void test_a_c_variable_of_a_struct_type_is_a_declaration(void)
{
    assert_plugin_line("c", "struct shape square;",
                       "0 keyword|6 |7 type|12 |13 identifier.declaration.variable|19 delimiter.statement");
}

void test_a_c_local_and_its_type_are_named(void)
{
    assert_plugin_line("c", "    unsigned int total = 0u;",
                       "0 |4 type.number|12 |13 type.number|16 |17 identifier.local|22 |23 operator.assign|24 |25 "
                       "number|26 number.suffix|27 delimiter.statement");
}

void test_pythons_head_names_its_parameters_and_an_annotations_type(void)
{
    assert_plugin_line(
        "python", "def total(first: int, second=\"x\"):",
        "0 keyword|3 |4 identifier.declaration.function|9 delimiter.bracket.parameter.depth.open|10 "
        "identifier.parameter|15 delimiter|16 |17 type.number|20 delimiter.separator|21 |22 "
        "identifier.parameter|28 operator.assign|29 string|32 delimiter.bracket.parameter.depth.close|33 "
        "operator.region.open|34 delimiter.statement");
}

void test_a_python_local_with_its_annotation_is_named(void)
{
    assert_plugin_line("python", "    count: int = 0",
                       "0 |4 identifier.local|9 delimiter|10 |11 type.number|14 |15 operator.assign|16 |17 "
                       "number|18 delimiter.statement");
}

void test_a_python_local_without_an_annotation_is_named(void)
{
    assert_plugin_line("python", "    total = 4",
                       "0 |4 identifier.local|9 |10 operator.assign|11 |12 number|13 delimiter.statement");
}

void test_rusts_head_names_its_parameters_and_their_types(void)
{
    assert_plugin_line("rust", "fn add(name: &str, count: u32) -> u32 {",
                       "0 keyword|2 |3 identifier.declaration.function|6 delimiter.bracket.parameter.depth.open|7 "
                       "identifier.parameter|11 delimiter|12 |13 operator.memory|14 type.string|17 "
                       "delimiter.separator|18 |19 identifier.parameter|24 delimiter|25 |26 type.number|29 "
                       "delimiter.bracket.parameter.depth.close|30 |31 operator|33 |34 type|37 |38 "
                       "delimiter.bracket.region.depth.open");
}

void test_a_rust_local_and_its_type_are_named(void)
{
    assert_plugin_line("rust", "    let mut total: u64 = 0;",
                       "0 |4 keyword|7 |8 keyword|12 identifier.local|17 delimiter|18 |19 type.number|22 |23 "
                       "operator.assign|24 |25 number|26 delimiter.statement");
}

void test_javascripts_head_names_its_parameters(void)
{
    assert_plugin_line("javascript", "function add(name, count = 1) {",
                       "0 keyword|8 |9 identifier.declaration.function|12 delimiter.bracket.parameter.depth.open|13 "
                       "identifier.parameter|17 delimiter.separator|18 |19 identifier.parameter|24 |25 "
                       "operator.assign|26 |27 number|28 delimiter.bracket.parameter.depth.close|29 |30 "
                       "delimiter.bracket.region.depth.open");
}

void test_a_javascript_local_is_named(void)
{
    assert_plugin_line("javascript", "  const total = 4;",
                       "0 |2 keyword|7 |8 identifier.local|13 |14 operator.assign|15 |16 number|17 "
                       "delimiter.statement");
}

void test_an_sgr_sequence_is_a_keyword_each_number_its_dotted_token_and_the_characters_after_it_plain(void)
{
    assert_plugin_line("xterm", "\x1b[31mred\x1b[0m plain",
                       "0 keyword|2 keyword.foreground.1|4 keyword|5 |8 keyword|10 keyword.reset|11 keyword|12 ");
}

void test_a_leading_zero_is_a_keyword_of_its_own_and_a_bright_color_its_number_among_the_sixteen(void)
{
    assert_plugin_line("xterm", "\x1b[01;34mdir",
                       "0 keyword|2 keyword|3 keyword.bold|4 keyword|5 keyword.foreground.4|7 keyword|8 ");
    assert_plugin_line("xterm", "\x1b[91m!\x1b[m",
                       "0 keyword|2 keyword.foreground.9|4 keyword|5 |6 keyword.reset|8 keyword");
}

void test_a_color_of_the_256_and_of_red_green_and_blue_are_keywords_by_their_parts(void)
{
    assert_plugin_line("xterm", "\x1b[38;5;31mx",
                       "0 keyword|2 keyword.foreground.indexed|4 keyword|7 keyword.foreground.index|9 keyword|10 ");
    assert_plugin_line("xterm", "\x1b[48;2;1;2;3mx",
                       "0 keyword|2 keyword.background.direct|4 keyword|7 keyword.background.red|8 keyword|"
                       "9 keyword.background.green|10 keyword|11 keyword.background.blue|12 keyword|13 ");
}
