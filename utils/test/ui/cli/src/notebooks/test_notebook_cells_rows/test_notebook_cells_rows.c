// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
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
#include "includes/editor/document.h"
#include "ui/cli/src/notebooks/notebook_cells_internal.h"
#include "ui/cli/src/notebooks/notebook_edit.h"
#include "ui/cli/src/notebooks/notebook_kernel.h"
#include "includes/json_tree/json_tree.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "utils/test/src/ui/cli/unit/support/notebook_model_unity.h"

// ---- stand-ins ----
//
// The test's guard is the pool's. It refuses the allocation of the source that s_refused counts, 0 for none. A sweep
// refuses each allocation of a whole open, run, save and close in turn

// the allocations of the source counted, and the one that the guard refuses
static unsigned int s_allocs;
static unsigned int s_refused;

static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

// whether the guard refuses the allocation that comes now
static int alloc_refused(void)
{
    s_allocs += 1u;
    return s_allocs == s_refused;
}

static const CarcerMovableEntry *movable_given(size_t size, const CellOwner *owner)
{
    return alloc_refused() ? NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

static void *temporary_given(size_t size, const CellOwner *owner)
{
    return alloc_refused() ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

// whether the document's store fails, whether its walk of a text fails, and whether a tree's reserve fails
static int s_store_refused;
static int s_walk_refused;
static int s_reserve_refused;
// the stops and the frees of a kernel
static unsigned int s_kernel_stops;
static unsigned int s_kernel_frees;

static int store_given(const CliDocumentTextCfg *args)
{
    return !s_store_refused && cli_document_store(args);
}

static const CliDocumentTextNs s_test_text = {.store = store_given, .shape = cli_document_shape};

static int text_each_given(const CliDocumentKeyCfg *args)
{
    return !s_walk_refused && cli_document_text_each(args);
}

static const CliDocumentKeyNs s_test_key = {
    .lines_read = cli_document_lines_read, .lines_each = cli_document_lines_each, .text_each = text_each_given};

static int reserve_given(const CliJsonTreeNodesMaxCfg *args)
{
    return !s_reserve_refused && cli_json_reserve(args);
}

static const CliJsonTreeNodesMaxNs s_test_reserve = {.json_reserve = reserve_given};

static int kernel_stop_given(const CliJupyterErrMsgCfg *args)
{
    (void)args;
    s_kernel_stops += 1u;
    return 1;
}

static const CliJupyterErrMsgNs s_test_jupyter = {
    .request = cli_jupyter_request, .alive = cli_jupyter_alive, .stop = kernel_stop_given};

static void kernel_free_given(const CliJupyterErrMsgKernelFileCfg *args)
{
    (void)args;
    s_kernel_frees += 1u;
}

static const CliJupyterErrMsgKernelFileNs s_test_kernel = {.ref = cli_jupyter_ref,
                                                           .free = kernel_free_given,
                                                           .interrupt = cli_jupyter_interrupt,
                                                           .debug_next = cli_jupyter_debug_next};

// whether a receiver waits for room on the ring of the messages, set as it begins the wait
static embed_atomic_u32 s_receiver_waits;

static void wait_given(const CliWakeCtx *args)
{
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_receiver_waits, 1u);
    cli_wake_wait_seen(args);
}

static const CliWakeNs s_test_wake = {.wake_all = cli_wake_all,
                                      .wake_read = cli_wake_read,
                                      .wake_wait_seen = wait_given,
                                      .wake_wait_for = cli_wake_wait_for,
                                      .wake_wait_seen_for = cli_wake_wait_seen_for};

// the source compiled here, with the test's guard, document, trees and kernels
#define g_platform_guard s_test_guard
#define cli_wake_internal s_test_wake
#define cli_document_text s_test_text
#define cli_document_key s_test_key
#define cli_json_tree_nodes_max s_test_reserve
#define cli_jupyter_err_msg s_test_jupyter
#define cli_jupyter_err_msg_kernel_file s_test_kernel
#include "ui/cli/src/notebooks/notebook_cells.c"
#undef g_platform_guard
#undef cli_wake_internal
#undef cli_document_text
#undef cli_document_key
#undef cli_json_tree_nodes_max
#undef cli_jupyter_err_msg
#undef cli_jupyter_err_msg_kernel_file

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
    s_guard = *g_platform_guard;
    s_guard.movable_buf_alloc = movable_given;
    s_guard.temporary_buf_alloc = temporary_given;
    s_allocs = 0u;
    s_refused = 0u;
    s_store_refused = 0;
    s_walk_refused = 0;
    s_reserve_refused = 0;
    s_kernel_stops = 0u;
    s_kernel_frees = 0u;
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

// ---- each allocation of the source refused in turn ----

// a message of `msg_type` from the kernel, the answer to `parent` with `content`, given to the receiver of the model
static void received(CliNotebookModel *model, const char *msg_type, const char *parent, const char *content)
{
    static char message[1u << 16u];
    VerbaLinea line = {message, sizeof(message), 0ULL};
    mmgr_line_put(&line, "{\"channel\":\"iopub\",\"msg_type\":\"");
    mmgr_line_put(&line, msg_type);
    mmgr_line_put(&line, "\",\"msg_id\":\"m\",\"parent\":\"");
    mmgr_line_put(&line, parent);
    mmgr_line_put(&line, "\",\"content\":");
    mmgr_line_put(&line, content);
    mmgr_line_ch(&line, '}');
    TEST_ASSERT_TRUE(mmgr_line_ok(&line));
    cli_notebook_model_received(&(CliKernelRecvCfg){.context = model, .message = message, .size = line.at});
}

// the content of a message past the first size of the ring of kept messages, a stream of 20000 bytes
static char s_kept_large[(1u << 15u)];

static void kept_large_made(void)
{
    VerbaLinea line = {s_kept_large, sizeof(s_kept_large), 0ULL};
    mmgr_line_put(&line, "{\"name\":\"stdout\",\"text\":\"");
    for (unsigned int at = 0u; at < 20000u; at += 1u)
    {
        mmgr_line_ch(&line, 'l');
    }
    mmgr_line_put(&line, "\"}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

// The whole of a notebook's life: open, a run that prints, answers and fails, and the steps that apply it. Then a save
// that fails and one that writes, a frame, and the close. 1 where each part that can fail did its work
static int lived(const char *full)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    int done = EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "nb:s", .path = full,
                          .text = s_notebook, .size = CLI_UNITY_LENGTH(s_notebook), .err_msg = &err_msg);
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:s");
    if (done && (model != NULL))
    {
        CliNotebookCell first = notebook_cell_at(model, 0u);
        first.running = 1;
        notebook_cell_set(model, 0u, &first);
        EMBED_CALL(cli_notebook_model_internal.bound, CliNotebookModelCtx, .model = model, .cell = 0u, .id = "r1");
        received(model, "clear_output", "r1", "{\"wait\":false}");
        received(model, "stream", "r1", "{\"name\":\"stdout\",\"text\":\"a\\n\"}");
        received(model, "stream", "r1", "{\"name\":\"stdout\",\"text\":\"b\\n\"}");
        received(model, "execute_result", "r1",
                 "{\"data\":{\"text/plain\":\"3\"},\"execution_count\":5,\"metadata\":{}}");
        received(model, "error", "r1", "{\"ename\":\"E\",\"evalue\":\"v\",\"traceback\":[\"first\",\"second\"]}");
        received(model, "execute_reply", "r1", "{\"status\":\"error\",\"execution_count\":5}");
        received(model, "status", "r1", "{\"execution_state\":\"idle\"}");
        // two messages of a run with no cell, which the step keeps: the second passes the ring's first size, and its
        // growth carries the first
        received(model, "stream", "r7", "{\"name\":\"stdout\",\"text\":\"kept\"}");
        received(model, "stream", "r7", s_kept_large);
        done = EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL) && done;
        (void)EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = "nb:s",
                         .full = "/no/such/folder/of/the/run/s.ipynb", .err_msg = &err_msg);
        err_msg.at = 0ULL;
        done = EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = "nb:s", .full = full,
                          .err_msg = &err_msg) &&
               done;
        CliNotebookFrame *frame = NULL;
        if (EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = "nb:s", .count = 5u,
                       .frame_out = &frame))
        {
            EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
        }
        else
        {
            done = 0;
        }
    }
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "nb:s");
    return done;
}

void test_each_allocation_refused_in_turn_fails_its_part_and_leaves_the_rest_whole(void)
{
    kept_large_made();
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("notebook_cells_sweep", folder);
    char full[CLI_PATH_MAX_LEN];
    VerbaLinea full_line = {full, sizeof(full), 0ULL};
    mmgr_line_put(&full_line, folder);
    mmgr_line_put(&full_line, "/swept.ipynb");
    (void)mmgr_line_finish(&full_line);
    // the whole life with no refusal: its count of allocations
    TEST_ASSERT_TRUE(lived(full));
    const unsigned int allocs = s_allocs;
    TEST_ASSERT_NOT_EQUAL_UINT(0u, allocs);
    // each allocation refused in turn: the life ends whole, and the next life with no refusal does its work
    for (unsigned int refused = 1u; refused <= allocs; refused += 1u)
    {
        s_allocs = 0u;
        s_refused = refused;
        (void)lived(full);
        s_refused = 0u;
        s_allocs = 0u;
        TEST_ASSERT_TRUE_MESSAGE(lived(full), "a life after a refusal");
    }
}

// the call that the receiver makes after it puts a message, counted
static unsigned int s_woken_count;

static void woken_counted(void)
{
    s_woken_count += 1u;
}

void test_the_edges_of_an_open_notebook_its_messages_and_its_save(void)
{
    // A notebook whose output has a type no notebook knows, and whose kernel speaks a language of no grammar. Its run
    // counts are not all digits
    static const char s_odd[] =
        "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":12,\"id\":\"a\",\"metadata\":{},\"outputs\":[{"
        "\"output_type\":\"weird\"}],\"source\":[\"x\"]}],\"metadata\":{\"kernelspec\":{\"display_name\":\"N\","
        "\"language\":\"no-such-language\",\"name\":\"n\"}},\"nbformat\":4,\"nbformat_minor\":5}\n";
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "nb:a", .path = "o.ipynb",
                                .text = s_odd, .size = sizeof(s_odd) - 1u, .err_msg = &err_msg));
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    TEST_ASSERT_NOT_NULL(model);
    TEST_ASSERT_EQUAL_UINT(0u, notebook_cell_at(model, 0u).outputs);
    // the model at its place, and none past the last
    TEST_ASSERT_EQUAL_PTR(model, cli_notebook_model_at(&(CliNotebookModelCtx){.at = 0u}));
    TEST_ASSERT_NULL(cli_notebook_model_at(&(CliNotebookModelCtx){.at = 99u}));
    // the receiver wakes the window after each message
    s_woken_count = 0u;
    cli_notebook_model_begin(&(CliNotebookCellsStepCfg){.woken = woken_counted});
    received(model, "status", "r0", "{\"execution_state\":\"dead\"}");
    TEST_ASSERT_EQUAL_UINT(1u, s_woken_count);
    cli_notebook_model_begin(&(CliNotebookCellsStepCfg){.woken = NULL});
    // a state that the kernel never names leaves the model's
    const unsigned int state = model->state;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL));
    TEST_ASSERT_EQUAL_UINT(state, model->state);
    // messages of a run not yet bound stay for a later step, and stay again where it is still not bound
    received(model, "stream", "r9", "{\"name\":\"stdout\",\"text\":\"late\\n\"}");
    received(model, "execute_input", "r9", "{\"code\":\"x\",\"execution_count\":3e1}");
    (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, model->ring_used);
    (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, model->ring_used);
    // the run bound, the kept messages reach its cell, and the count reads its digits up to the first other byte
    CliNotebookCell first = notebook_cell_at(model, 0u);
    first.running = 1;
    notebook_cell_set(model, 0u, &first);
    EMBED_CALL(cli_notebook_model_internal.bound, CliNotebookModelCtx, .model = model, .cell = 0u, .id = "r9");
    (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
    TEST_ASSERT_EQUAL_UINT64(0ULL, model->ring_used);
    TEST_ASSERT_EQUAL_UINT(3u, notebook_cell_at(model, 0u).count);
    // a message left on the ring goes as the notebook closes
    received(model, "stream", "r9", "{\"name\":\"stdout\",\"text\":\"left\\n\"}");
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "nb:a");
    // a save under a key of no notebook says why
    err_msg.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = "nb:none",
                                 .full = "x.ipynb", .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, err_msg.at);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_cells_save.dirty, CliNotebookCellsSaveCfg, .key = "nb:none"));
}

void test_past_the_max_of_notebooks_open_the_next_is_refused(void)
{
    char keys[CLI_NOTEBOOK_MODELS_MAX][16];
    char why[512];
    for (unsigned int at = 0u; at < CLI_NOTEBOOK_MODELS_MAX; at += 1u)
    {
        VerbaLinea key = {keys[at], sizeof(keys[at]), 0ULL};
        mmgr_line_put(&key, "nb:m");
        mmgr_line_decimal(&key, at, 1u);
        (void)mmgr_line_finish(&key);
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = keys[at],
                                    .path = "m.ipynb", .text = s_notebook, .size = CLI_UNITY_LENGTH(s_notebook),
                                    .err_msg = &err_msg));
    }
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "nb:over",
                                 .path = "over.ipynb", .text = s_notebook, .size = CLI_UNITY_LENGTH(s_notebook),
                                 .err_msg = &err_msg));
    (void)mmgr_line_finish(&err_msg);
    CLI_TEST_ASSERT_CONTAINS("over.ipynb", why);
    for (unsigned int at = 0u; at < CLI_NOTEBOOK_MODELS_MAX; at += 1u)
    {
        EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = keys[at]);
    }
}

// a percent script of one-line cells, whose tree passes the first size of its read
static char s_cells[1u << 15u];

void test_a_script_whose_tree_passes_its_first_size_reads_again_larger(void)
{
    VerbaLinea line = {s_cells, sizeof(s_cells), 0ULL};
    for (unsigned int at = 0u; at < 600u; at += 1u)
    {
        mmgr_line_put(&line, "# %%\nx\n");
    }
    const size_t size = mmgr_line_finish(&line);
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "nb:a", .path = "s.py",
                                .text = s_cells, .size = size, .err_msg = &err_msg));
    const CliNotebookModel *const model =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    TEST_ASSERT_EQUAL_UINT(600u, model->cells);
}

// the notebook `text` opened under "nb:a": whether the open took it, why into `why`
static int opened_as(const char *text, char *why, unsigned long long capacity)
{
    VerbaLinea err_msg = {why, capacity, 0ULL};
    const int done = EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "nb:a", .path = "e.ipynb",
                                .text = text, .size = CLI_UNITY_LENGTH(text), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    return done;
}

void test_a_notebook_that_does_not_read_or_store_is_not_open(void)
{
    char why[512];
    // a text that is no JSON, a tree that the pool cannot reserve, and a store of the document that fails
    TEST_ASSERT_FALSE(opened_as("{not json", why, sizeof(why)));
    s_reserve_refused = 1;
    TEST_ASSERT_FALSE(opened_as(s_notebook, why, sizeof(why)));
    s_reserve_refused = 0;
    s_store_refused = 1;
    TEST_ASSERT_FALSE(opened_as(s_notebook, why, sizeof(why)));
    s_store_refused = 0;
    TEST_ASSERT_TRUE(opened_as(s_notebook, why, sizeof(why)));
    // an output that the store refuses fails its put
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    CliNotebookCell first = notebook_cell_at(model, 0u);
    first.running = 1;
    notebook_cell_set(model, 0u, &first);
    EMBED_CALL(cli_notebook_model_internal.bound, CliNotebookModelCtx, .model = model, .cell = 0u, .id = "r1");
    received(model, "stream", "r1", "{\"name\":\"stdout\",\"text\":\"refused\\n\"}");
    s_store_refused = 1;
    (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
    s_store_refused = 0;
}

// whether `size` bytes of `text`, with no end after them, hold `part`
static int saved_holds(const char *text, unsigned long long size, const char *part)
{
    const unsigned long long length = CLI_UNITY_LENGTH(part);
    for (unsigned long long at = 0ULL; (at + length) <= size; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = text + at, .other = part, .bytes = length}) == 0)
        {
            return 1;
        }
    }
    return 0;
}

void test_a_save_writes_a_picked_kernel_into_new_metadata_and_a_cell_of_no_text_as_empty(void)
{
    // a notebook with no metadata at its root, and a kernel picked for it
    static const char s_plain[] = "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":null,\"metadata\":{},"
                                  "\"outputs\":[],\"source\":[\"x\"]}],\"nbformat\":4,\"nbformat_minor\":5}\n";
    char why[512];
    TEST_ASSERT_TRUE(opened_as(s_plain, why, sizeof(why)));
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = model->kernel_name, .src = "python3", .cap = CLI_NAME_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = model->kernel_language, .src = "python", .cap = CLI_NAME_MAX_LEN});
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("notebook_cells_kernel", folder);
    char full[CLI_PATH_MAX_LEN];
    VerbaLinea full_line = {full, sizeof(full), 0ULL};
    mmgr_line_put(&full_line, folder);
    mmgr_line_put(&full_line, "/k.ipynb");
    (void)mmgr_line_finish(&full_line);
    // the walk of the cell's text fails, and the cell saves with an empty source
    s_walk_refused = 1;
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_cells_save.save, CliNotebookCellsSaveCfg, .key = "nb:a", .full = full,
                                .err_msg = &err_msg));
    s_walk_refused = 0;
    unsigned long long size = 0ULL;
    unsigned char *const written = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = full,
                                              .size_pointer = &size, .owner = g_cli_notebook_open_owner);
    TEST_ASSERT_NOT_NULL(written);
    TEST_ASSERT_TRUE(saved_holds((const char *)written, size, "\"kernelspec\""));
    TEST_ASSERT_TRUE(saved_holds((const char *)written, size, "\"source\": []"));
    g_platform_guard->buf_release(written, g_cli_notebook_open_owner);
}

void test_a_notebook_with_a_kernel_stops_and_frees_it_as_it_closes(void)
{
    char why[512];
    TEST_ASSERT_TRUE(opened_as(s_notebook, why, sizeof(why)));
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    // a kernel's place, which the stand-ins stop and free without reading it
    static char s_kernel_place;
    model->kernel = (CliKernel *)(void *)&s_kernel_place;
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "nb:a");
    TEST_ASSERT_EQUAL_UINT(1u, s_kernel_stops);
    TEST_ASSERT_EQUAL_UINT(1u, s_kernel_frees);
}

// a receiver of a kernel on its own thread, which sends past the ring of the messages' room; and whether it sent all
static embed_atomic_u32 s_sent_all;
static CliNotebookModel *s_flooded;

static void flooded(void *context)
{
    (void)context;
    for (unsigned int at = 0u; at < (1u << CLI_NOTEBOOK_MESSAGES_SHIFT) + 8u; at += 1u)
    {
        received(s_flooded, "status", "r0", "{\"execution_state\":\"busy\"}");
    }
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_sent_all, 1u);
}

void test_a_receiver_waits_for_room_on_the_ring_until_a_step_takes_its_messages(void)
{
    char why[512];
    TEST_ASSERT_TRUE(opened_as(s_notebook, why, sizeof(why)));
    s_flooded = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "nb:a");
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_sent_all, 0u);
    (void)EMBED_ATOMIC_EXCHANGE_32(&s_receiver_waits, 0u);
    static CliThread s_receiver;
    s_receiver = (CliThread){flooded, NULL, PLATFORM_PRIORITY_WORK};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_receiver));
    // the receiver fills the ring and waits before the first step
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_ADD_32(&s_receiver_waits, 0u) == 0u) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_receiver_waits, 0u));
    // each step takes what waits and lets it go on
    for (unsigned long long tries = 0ULL; (EMBED_ATOMIC_ADD_32(&s_sent_all, 0u) == 0u) && (tries < 50000000ULL);
         tries += 1ULL)
    {
        (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_ADD_32(&s_sent_all, 0u));
    (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = NULL);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_KERNEL_BUSY, s_flooded->state);
}
