// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notebook.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/notebook.c
//
// Its cases come from the first suite test_notebook.
//
// test_notebook.c: a notebook reads as cells and writes back unchanged, and a percent script does the same. Code
// before a script's first mark is a code cell, and it writes back under a mark. A merge takes
// each side's changes and separates the cells both changed, and a diff reads sources and outputs and no run counts
#include "ui/cli/src/notebooks/notebook.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static const char s_notebook[] =
    "{\n \"cells\": [\n  {\n   \"cell_type\": \"code\",\n   \"execution_count\": 3,\n   \"id\": \"a1\",\n"
    "   \"metadata\": {},\n   \"outputs\": [\n    {\n     \"name\": \"stdout\",\n     \"output_type\": \"stream\",\n"
    "     \"text\": [\n      \"hi\\n\"\n     ]\n    }\n   ],\n   \"source\": [\n    \"print('hi')\\n\",\n"
    "    \"x = 1\"\n   ]\n  },\n  {\n   \"cell_type\": \"markdown\",\n   \"id\": \"b2\",\n   \"metadata\": {},\n"
    "   \"source\": [\n    \"# Title\"\n   ]\n  }\n ],\n \"metadata\": {\n  \"kernelspec\": {\n"
    "   \"display_name\": \"Python 3\",\n   \"language\": \"python\",\n   \"name\": \"python3\"\n  }\n },\n"
    " \"nbformat\": 4,\n \"nbformat_minor\": 5\n}\n";

static const char s_script[] = "# A script\n\n# %% Load\nx = 1\nprint(x)\n\n# %% [markdown]\n# A note\n#\n"
                               "# on two lines\n\n# %%\ny = x + 1\n";

static const char s_leading[] = "#!/usr/bin/env python\n\nimport os\n\n# %% Load\nx = 1\n";

static const char s_leading_written[] = "#!/usr/bin/env python\n\n# %%\nimport os\n\n# %% Load\nx = 1\n";

static JsonTreeJsonNode s_node[1u << 14u];

static char s_text[1u << 18u];

static CfgJsonToken s_token[1u << 14u];

static Json s_json;

static char s_out[1u << 16u];

static char s_error[256];

// the tree emptied
static Json *tree_emptied(void)
{
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &s_json, .node_json_node_pointer = s_node,
               .nodes_max = EMBED_SIZEOF(s_node) / EMBED_SIZEOF(s_node[0]), .text_out = s_text,
               .text_max = EMBED_SIZEOF(s_text));
    return &s_json;
}

// the text `text` of the file `path` read into the tree: its node
static unsigned int read_as(const char *path, const char *text, unsigned long long size)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    return EMBED_CALL(cli_notebook_path.read, CliNotebookPathCfg, .json = tree_emptied(), .path = path, .text = text,
                      .size = size, .tokens = s_token, .tokens_max = EMBED_SIZEOF(s_token) / EMBED_SIZEOF(s_token[0]),
                      .err_msg = &err_msg);
}

// a string reached from `node` by `count` members or items, each a name or, where it starts with `#`, an index of one
// digit. The empty string where it has none
static const char *string_at(unsigned int node, const char *const *path, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        // a digit's value is below 10
        node = (path[at][0] == '#')
                   ? EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &s_json,
                                .array = node, .index = (unsigned int)(path[at][1] - '0'))
                   : EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &s_json, .object = node,
                                .name = path[at]);
    }
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &s_json,
                                        .node = node, .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : "";
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_cells_source_reads_as_one_string(void)
{
    static const char *const s_path[3] = {"cells", "#0", "source"};
    const unsigned int notebook = read_as("a.ipynb", s_notebook, EMBED_SIZEOF(s_notebook) - 1u);
    TEST_ASSERT_EQUAL_STRING("print('hi')\nx = 1", string_at(notebook, s_path, 3u));
}

void test_a_cells_output_text_reads_as_one_string(void)
{
    static const char *const s_path[5] = {"cells", "#0", "outputs", "#0", "text"};
    const unsigned int notebook = read_as("a.ipynb", s_notebook, EMBED_SIZEOF(s_notebook) - 1u);
    TEST_ASSERT_EQUAL_STRING("hi\n", string_at(notebook, s_path, 5u));
}

void test_a_notebook_writes_back_unchanged(void)
{
    const unsigned int notebook = read_as("a.ipynb", s_notebook, EMBED_SIZEOF(s_notebook) - 1u);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_notebook_path_book.write, CliNotebookPathBookCfg, .json = &s_json, .path = "a.ipynb",
               .book = notebook, .out = &out);
    CLI_TEST_ASSERT_TEXT(s_notebook, s_out, out.at);
}

void test_a_script_stores_its_lines_before_a_cell(void)
{
    static const char *const s_path[1] = {"header"};
    const unsigned int notebook = read_as("s.py", s_script, EMBED_SIZEOF(s_script) - 1u);
    TEST_ASSERT_EQUAL_STRING("# A script\n\n", string_at(notebook, s_path, 1u));
}

void test_code_before_the_first_mark_is_a_code_cell_and_the_comments_before_it_the_header(void)
{
    static const char *const s_header[1] = {"header"};
    static const char *const s_type[3] = {"cells", "#0", "cell_type"};
    static const char *const s_source[3] = {"cells", "#0", "source"};
    static const char *const s_title[4] = {"cells", "#1", "metadata", "title"};
    const unsigned int notebook = read_as("s.py", s_leading, EMBED_SIZEOF(s_leading) - 1u);
    TEST_ASSERT_EQUAL_STRING("#!/usr/bin/env python\n\n", string_at(notebook, s_header, 1u));
    TEST_ASSERT_EQUAL_STRING("code", string_at(notebook, s_type, 3u));
    TEST_ASSERT_EQUAL_STRING("import os", string_at(notebook, s_source, 3u));
    TEST_ASSERT_EQUAL_STRING("Load", string_at(notebook, s_title, 4u));
}

void test_code_before_the_first_mark_writes_back_under_a_mark(void)
{
    const unsigned int notebook = read_as("s.py", s_leading, EMBED_SIZEOF(s_leading) - 1u);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_notebook_path_book.write, CliNotebookPathBookCfg, .json = &s_json, .path = "s.py", .book = notebook,
               .out = &out);
    CLI_TEST_ASSERT_TEXT(s_leading_written, s_out, out.at);
}

void test_a_script_with_no_mark_is_one_code_cell(void)
{
    static const char s_plain[] = "# a tool\nimport os\nprint(os.sep)\n";
    static const char *const s_source[3] = {"cells", "#0", "source"};
    const unsigned int notebook = read_as("plain.py", s_plain, EMBED_SIZEOF(s_plain) - 1u);
    TEST_ASSERT_EQUAL_UINT(1u, s_json
                                   .node[EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = &s_json, .object = notebook, .name = "cells")]
                                   .count);
    TEST_ASSERT_EQUAL_STRING("import os\nprint(os.sep)", string_at(notebook, s_source, 3u));
}

void test_each_percent_mark_begins_a_cell(void)
{
    const unsigned int notebook = read_as("s.py", s_script, EMBED_SIZEOF(s_script) - 1u);
    TEST_ASSERT_EQUAL_UINT(3u, s_json
                                   .node[EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                    .json_read = &s_json, .object = notebook, .name = "cells")]
                                   .count);
}

void test_a_cells_mark_names_its_title(void)
{
    static const char *const s_path[4] = {"cells", "#0", "metadata", "title"};
    const unsigned int notebook = read_as("s.py", s_script, EMBED_SIZEOF(s_script) - 1u);
    TEST_ASSERT_EQUAL_STRING("Load", string_at(notebook, s_path, 4u));
}

void test_a_markdown_cell_reads_from_behind_its_comments(void)
{
    static const char *const s_type[3] = {"cells", "#1", "cell_type"};
    static const char *const s_source[3] = {"cells", "#1", "source"};
    const unsigned int notebook = read_as("s.py", s_script, EMBED_SIZEOF(s_script) - 1u);
    TEST_ASSERT_EQUAL_STRING("markdown", string_at(notebook, s_type, 3u));
    TEST_ASSERT_EQUAL_STRING("A note\n\non two lines", string_at(notebook, s_source, 3u));
}

void test_a_script_writes_back_unchanged(void)
{
    const unsigned int notebook = read_as("s.py", s_script, EMBED_SIZEOF(s_script) - 1u);
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_notebook_path_book.write, CliNotebookPathBookCfg, .json = &s_json, .path = "s.py", .book = notebook,
               .out = &out);
    CLI_TEST_ASSERT_TEXT(s_script, s_out, out.at);
}

void test_a_script_of_cells_is_a_notebook(void)
{
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_path.is, CliNotebookPathCfg, .path = "s.py", .text = s_script,
                                .size = EMBED_SIZEOF(s_script) - 1u));
}

void test_a_plain_script_is_not_a_notebook(void)
{
    TEST_ASSERT_FALSE(
        EMBED_CALL(cli_notebook_path.is, CliNotebookPathCfg, .path = "plain.py", .text = "print(1)\n", .size = 9ULL));
}
