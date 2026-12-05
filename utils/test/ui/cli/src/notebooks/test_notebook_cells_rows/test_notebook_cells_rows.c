// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notebook_cells_rows.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/notebook_cells_rows.c
//
// Its cases come from the first suite test_notebook_cells.
//
// test_notebook_cells.c: the model of an open notebook. A Jupyter notebook and a percent script read as the same rows.
// The checks find a row among the starts of the cells.
//
// The step applies the messages of a kernel to the cell of their run, and to the model of their context. A message
// stays in place until its run has a cell. The ring takes the size of the pending bytes, and the step releases it when
// it is empty.
//
// The checks also read the out of date marks and their sentence, the sentences of the rows, the save and the changed
// mark. The frame takes its place and the step releases it, with the bytes of the owner back at their start. The top
// moves and stops at the last row
#include "ui/cli/src/notebooks/notebook_cells_internal.h"
#include "ui/cli/src/notebooks/notebook_edit.h"
#include "ui/cli/src/notebooks/notebook_kernel.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "utils/test/src/ui/cli/unit/support/notebook_model_unity.h"

// A notebook of three cells, code, markdown and code, where the first prints a stream. Then the same cells as a percent
// script, and as a notebook with no outputs
static const char s_notebook[] =
    "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":1,\"id\":\"a\",\"metadata\":{},\"outputs\":[{\"name\":"
    "\"stdout\",\"output_type\":\"stream\",\"text\":[\"hi\\n\"]}],\"source\":[\"x = "
    "1\\n\",\"print(x)\"]},{\"cell_type\":"
    "\"markdown\",\"id\":\"b\",\"metadata\":{},\"source\":[\"# "
    "Title\"]},{\"cell_type\":\"code\",\"execution_count\":null,"
    "\"id\":\"c\",\"metadata\":{},\"outputs\":[],\"source\":[\"y = x + 1\"]}],\"metadata\":{\"kernelspec\":{"
    "\"display_name\":\"Python "
    "3\",\"language\":\"python\",\"name\":\"python3\"}},\"nbformat\":4,\"nbformat_minor\":5}\n";

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "nb:a");
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "nb:b");
}

// the notebook `text` of the file `path` opened under `key`: its model
static CliNotebookModel *opened(const char *key, const char *path, const char *text)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = key, .path = path,
                                        .text = text, .size = CLI_UNITY_LENGTH(text), .err_msg = &err_msg));
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = key);
    TEST_ASSERT_NOT_NULL(model);
    return model;
}

// the row `at` of the notebook under `key`
static CliNotebookRow row_of(const char *key, unsigned int at)
{
    CliNotebookRow row = {0};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(cli_notebook_cells_row.row, CliNotebookCellsRowCfg, .key = key, .at = at, .row = &row));
    return row;
}

void test_a_row_is_found_among_the_sorted_starts_of_the_cells(void)
{
    const CliNotebookModel *const model = opened("nb:a", "one.ipynb", s_notebook);
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        TEST_ASSERT_TRUE(notebook_first_row_at(model, at) < notebook_first_row_at(model, at + 1u));
    }
    TEST_ASSERT_EQUAL_UINT(8u, EMBED_CALL(cli_notebook_cells_row.rows, CliNotebookCellsRowCfg, .key = "nb:a"));
    const CliNotebookRow first = row_of("nb:a", 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_SOURCE, first.type);
    TEST_ASSERT_TRUE((first.flags & CLI_NOTEBOOK_FLAG_FIRST) != 0u);
    const CliNotebookRow printed = row_of("nb:a", 2u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_OUTPUT, printed.type);
    TEST_ASSERT_EQUAL_UINT(0u, printed.cell);
    const CliNotebookRow added = row_of("nb:a", 3u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_ADD, added.type);
    TEST_ASSERT_TRUE((added.flags & CLI_NOTEBOOK_FLAG_LAST) != 0u);
    const CliNotebookRow markdown = row_of("nb:a", 4u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_MARKDOWN, markdown.type);
    TEST_ASSERT_EQUAL_UINT(1u, markdown.cell);
    const CliNotebookRow last = row_of("nb:a", 6u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_SOURCE, last.type);
    TEST_ASSERT_EQUAL_UINT(2u, last.cell);
    CliNotebookRow past = {0};
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(cli_notebook_cells_row.row, CliNotebookCellsRowCfg, .key = "nb:a", .at = 8u, .row = &past));
    CliNotebookBlock block = {0};
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(cli_notebook_cells_row.block, CliNotebookCellsRowCfg, .key = "nb:a", .at = 1u, .block = &block));
    TEST_ASSERT_EQUAL_UINT(4u, block.first_row);
    TEST_ASSERT_EQUAL_UINT(2u, block.row_count);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_MARKDOWN, block.type);
}

void test_the_top_moves_by_the_wheel_and_to_a_place_and_stops_at_the_last_row(void)
{
    const CliNotebookModel *const model = opened("nb:a", "one.ipynb", s_notebook);
    CliNotebookFrame *frame = NULL;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = "nb:a",
                                        .count = 5u, .frame_out = &frame));
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
    EMBED_CALL(cli_notebook_cells_scroll.scroll, CliNotebookCellsScrollCfg, .key = "nb:a", .rows = 2);
    TEST_ASSERT_EQUAL_UINT64(2ULL, model->top);
    EMBED_CALL(cli_notebook_cells_scroll.scroll, CliNotebookCellsScrollCfg, .key = "nb:a", .rows = 100);
    TEST_ASSERT_EQUAL_UINT64(3ULL, model->top);
    EMBED_CALL(cli_notebook_cells_scroll.scroll, CliNotebookCellsScrollCfg, .key = "nb:a", .rows = -100);
    TEST_ASSERT_EQUAL_UINT64(0ULL, model->top);
    EMBED_CALL(cli_notebook_cells_scroll.to, CliNotebookCellsScrollCfg, .key = "nb:a", .permille = 500u);
    TEST_ASSERT_EQUAL_UINT64(2ULL, model->top);
    EMBED_CALL(cli_notebook_cells_scroll.to, CliNotebookCellsScrollCfg, .key = "nb:a", .permille = 1000u);
    TEST_ASSERT_EQUAL_UINT64(3ULL, model->top);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = "nb:a",
                                        .count = 5u, .frame_out = &frame));
    TEST_ASSERT_EQUAL_UINT64(3ULL, frame->top);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_ROW_ADD, frame->row[0].row.type);
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
}
