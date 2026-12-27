// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notebook_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/notebook_write.c
//
// Its cases come from the first suite test_notebook.
//
// test_notebook.c: a notebook reads as cells and writes back unchanged, a percent script does the same, a merge takes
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

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_notebook_without_outputs_has_no_run_counts_or_outputs(void)
{
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    (void)EMBED_CALL(cli_notebook_text.without_outputs, CliNotebookTextCfg, .json = tree_emptied(), .text = s_notebook,
                     .size = EMBED_SIZEOF(s_notebook) - 1u, .tokens = s_token,
                     .tokens_max = EMBED_SIZEOF(s_token) / EMBED_SIZEOF(s_token[0]), .out = &out, .err_msg = &err_msg);
    (void)mmgr_line_finish(&out);
    CLI_TEST_ASSERT_CONTAINS("\"execution_count\": null", s_out);
    CLI_TEST_ASSERT_CONTAINS("\"outputs\": []", s_out);
}
