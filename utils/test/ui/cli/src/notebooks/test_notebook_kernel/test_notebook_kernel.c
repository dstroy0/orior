// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_notebook_kernel.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/notebook_kernel.c
//
// Its cases come from the first suite test_notebook_kernel.
//
// test_notebook_kernel.c: the kernel of an open notebook. With no kernel, the checks read the tools of the bar and the
// text of the kernel box. Each kernel of the machine has a row.
//
// A code cell runs on a kernel that starts for it, and the step gives back its outputs and its run count. Every code
// cell runs in order. The kernel restarts and stops, and no cell continues to run. The checks skip the cases on a live
// kernel where the machine has no Python kernel
#include "includes/base/pool/pool.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/develop/editor/document.h"
#include "includes/develop/jupyter/jupyter.h"
#include "includes/develop/jupyter/zmtp.h"
#include "ui/cli/src/notebooks/notebook_cells_internal.h"
#include "ui/cli/src/notebooks/notebook_kernel.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"
#include "utils/test/src/ui/cli/unit/support/notebook_model_unity.h"

// ---- the stand-ins ----
//
// Each hands its call to the tree's own part unless the case says otherwise. Thus the cases of a live kernel run as
// they would with none of them

// the specs that the case gives, EMBED_NULL for Jupyter's own, and the count of writes that run past their cell first
static const char *s_specs;
static unsigned int s_specs_past;
static unsigned int s_specs_writes;

static void specs_write_given(const JupyterOutCfg *args)
{
    s_specs_writes += 1u;
    if (s_specs_writes <= s_specs_past)
    {
        while (mmgr_line_ok(args->out))
        {
            mmgr_line_ch(args->out, ' ');
        }
        return;
    }
    if (s_specs == EMBED_NULL)
    {
        jupyter_out.specs_write(args);
        return;
    }
    mmgr_line_put(args->out, s_specs);
}

// whether the stand-in refuses the spec of a name, and whether it refuses a start
static int s_spec_refused;
static int s_start_refused;

static int spec_by_name_given(const JupyterNameCfg *args)
{
    return !s_spec_refused && jupyter_name.spec_by_name(args);
}

static JupyterKernel *start_given(const JupyterSpecCfg *args)
{
    if (s_start_refused)
    {
        mmgr_line_put(args->err_msg, "no start");
        return EMBED_NULL;
    }
    return jupyter_spec.start(args);
}

// A kernel that the case puts in a model, which no call of Jupyter reaches. Its stop says that the code had to end its
// process, and its release does nothing
static _Alignas(16) unsigned char s_fake_bytes[64];
#define FAKE_KERNEL ((JupyterKernel *)(void *)s_fake_bytes)

// the stops and the releases of that kernel
static embed_atomic_u32 s_fake_stops;
static embed_atomic_u32 s_fake_frees;

static int stop_given(const JupyterErrMsgCfg *args)
{
    if (args->kernel == FAKE_KERNEL)
    {
        (void)EMBED_ATOMIC_ADD_32(&s_fake_stops, 1u);
        return 1;
    }
    return jupyter_err_msg.stop(args);
}

static void free_given(const JupyterErrMsgKernelFileCfg *args)
{
    if (args->kernel != FAKE_KERNEL)
    {
        jupyter_err_msg_kernel_file.free(args);
        return;
    }
    (void)EMBED_ATOMIC_ADD_32(&s_fake_frees, 1u);
}

static int interrupt_given(const JupyterErrMsgKernelFileCfg *args)
{
    return jupyter_err_msg_kernel_file.interrupt(args);
}

// whether the kernel takes no code, and whether the document gives no text of a cell
static int s_execute_refused;
static int s_text_refused;

static int execute_given(const JupyterErrMsgKernelLengthCfg *args)
{
    if (s_execute_refused)
    {
        mmgr_line_put(args->err_msg, "not sent");
        return 0;
    }
    return jupyter_err_msg_kernel_length.execute(args);
}

static int text_each_given(const DocumentKeyCfg *args)
{
    return !s_text_refused && document_key.text_each(args);
}

// the temporary cell at count `s_refused` that the pool refuses, none where 0, and whether it refuses each movable cell
static unsigned int s_refused;
static unsigned int s_taken;
static int s_movable_refused;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(embed_word size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? EMBED_NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static const CarcerMovableEntry *movable_given(embed_word size, const CellOwner *owner)
{
    return s_movable_refused ? EMBED_NULL : g_platform_guard->movable_buf_alloc(size, owner);
}

static const JupyterOutNs s_test_out = {.specs_write = specs_write_given};
static const JupyterNameNs s_test_name = {.spec_by_name = spec_by_name_given};
static const JupyterSpecNsTable s_test_spec = {.start = start_given};
static const JupyterErrMsgNs s_test_stop = {.stop = stop_given};
static const JupyterErrMsgKernelFileNs s_test_file = {.free = free_given, .interrupt = interrupt_given};
static const JupyterErrMsgKernelLengthNs s_test_execute = {.execute = execute_given};
static const DocumentKeyNs s_test_document = {.text_each = text_each_given};

#define jupyter_out s_test_out
#define jupyter_name s_test_name
#define jupyter_spec s_test_spec
#define jupyter_err_msg s_test_stop
#define jupyter_err_msg_kernel_file s_test_file
#define jupyter_err_msg_kernel_length s_test_execute
#define document_key s_test_document
#define g_platform_guard s_test_guard
#include "ui/cli/src/notebooks/notebook_kernel.c"
#undef jupyter_out
#undef jupyter_name
#undef jupyter_spec
#undef jupyter_err_msg
#undef jupyter_err_msg_kernel_file
#undef jupyter_err_msg_kernel_length
#undef document_key
#undef g_platform_guard

// The kernels read again from `specs`, EMBED_NULL for Jupyter's own. The cell of the rows read before goes back
static void kernels_given(const char *specs)
{
    if (s_kernel_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_kernel_cell, g_notebook_open_owner);
    }
    s_kernel_cell = EMBED_NULL;
    s_kernels = 0u;
    s_kernels_read = 0;
    s_specs = specs;
    s_specs_writes = 0u;
}

// the time that the checks wait for a run, and the pause between two steps, in milliseconds
#define KERNEL_PATIENCE 60000ULL

#define KERNEL_PAUSE 20u

// A notebook with a code cell that prints, a markdown cell, and a code cell that shows its value, with Python 3 as its
// kernel. Then a notebook of markdown alone
static const char s_notebook[] =
    "{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":null,\"metadata\":{},\"outputs\":[],\"source\":["
    "\"print('hi')\"]},{\"cell_type\":\"markdown\",\"metadata\":{},\"source\":[\"# Title\"]},{\"cell_type\":\"code\","
    "\"execution_count\":null,\"metadata\":{},\"outputs\":[],\"source\":[\"1 + 1\"]}],\"metadata\":{\"kernelspec\":{"
    "\"display_name\":\"Python "
    "3\",\"language\":\"python\",\"name\":\"python3\"}},\"nbformat\":4,\"nbformat_minor\":5}\n";

static const char s_prose[] = "{\"cells\":[{\"cell_type\":\"markdown\",\"metadata\":{},\"source\":[\"text\"]}],"
                              "\"metadata\":{},\"nbformat\":4,\"nbformat_minor\":5}\n";

static char s_why[512];

static VerbaLinea s_err_msg;

static char s_path[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    s_why[0] = '\0';
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_guard.movable_buf_alloc = movable_given;
    s_refused = 0u;
    s_taken = 0u;
    s_movable_refused = 0;
    s_specs_past = 0u;
    s_spec_refused = 0;
    s_start_refused = 0;
    s_execute_refused = 0;
    s_text_refused = 0;
    EMBED_ATOMIC_STORE(&s_fake_stops, 0u);
    EMBED_ATOMIC_STORE(&s_fake_frees, 0u);
}

// the steps taken until no job of a kernel is out, up to KERNEL_PATIENCE: 1 where none is
static int jobs_waited(void)
{
    const unsigned long long until = clock_milliseconds() + KERNEL_PATIENCE;
    for (;;)
    {
        (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = EMBED_NULL);
        int out = 0;
        for (unsigned int at = 0u; at < KERNEL_JOBS; at += 1u)
        {
            out = out || (s_kernel_jobs[at].model != EMBED_NULL);
        }
        if (!out || (clock_milliseconds() >= until))
        {
            return !out;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = KERNEL_PAUSE);
    }
}

void tearDown(void)
{
    // a kernel that the case put in stays out of the close, which would stop it
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "kernel:a");
    if ((model != EMBED_NULL) && (model->kernel == FAKE_KERNEL))
    {
        model->kernel = EMBED_NULL;
    }
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
    TEST_ASSERT_TRUE(jobs_waited());
    if (s_specs != EMBED_NULL)
    {
        kernels_given(EMBED_NULL);
    }
}

// the notebook `text` opened under kernel:a as a file of a folder of the suite's own: its model
static CliNotebookModel *opened(const char *text)
{
    char folder[PATH_MAX_LEN];
    cli_unity_folder("notebook_kernel", folder);
    VerbaLinea path = {s_path, EMBED_SIZEOF(s_path), 0ULL};
    mmgr_line_put(&path, folder);
    mmgr_line_put(&path, "/run.ipynb");
    (void)mmgr_line_finish(&path);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "kernel:a",
                                        .path = s_path, .text = text, .size = CLI_UNITY_LENGTH(text),
                                        .err_msg = &s_err_msg));
    return EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "kernel:a");
}

// whether the machine has a complete Python kernel
static int python_found(void)
{
    const unsigned int kernels = EMBED_CALL(cli_notebook_kernel_pick.kernels, CliNotebookKernelPickCfg, .key = "");
    for (unsigned int at = 0u; at < kernels; at += 1u)
    {
        CliNotebookKernelRow row;
        if (EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = at, .row = &row) &&
            !row.lacks && cellul.eq(&(CatenaFinitaCfg){.src = row.language, .other = "python", .cap = NAME_MAX_LEN}))
        {
            return 1;
        }
    }
    return 0;
}

// the step run until no cell of the model runs, up to KERNEL_PATIENCE: 1 where none runs
static int runs_waited(const CliNotebookModel *model)
{
    const unsigned long long until = clock_milliseconds() + KERNEL_PATIENCE;
    for (;;)
    {
        (void)EMBED_CALL(cli_notebook_cells_step.step, CliNotebookCellsStepCfg, .woken = EMBED_NULL);
        int running = 0;
        for (unsigned int at = 0u; at < model->cells; at += 1u)
        {
            running = running || notebook_cell_at(model, at).running;
        }
        if (!running)
        {
            return 1;
        }
        if (clock_milliseconds() >= until)
        {
            return 0;
        }
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = KERNEL_PAUSE);
    }
}

// the text of the first line of the output `output` of the notebook under kernel:a, read through its frame
static int output_shows(const CliNotebookModel *model, unsigned int cell, const char *expected)
{
    CliNotebookFrame *frame = EMBED_NULL;
    (void)EMBED_CALL(cli_notebook_cells_frame.alloc, CliNotebookCellsFrameCfg, .key = "kernel:a", .count = 64u,
                     .frame_out = &frame);
    int found = 0;
    for (unsigned int at = 0u; (frame != EMBED_NULL) && (at < frame->count); at += 1u)
    {
        const CliNotebookFrameRow *const row = &frame->row[at];
        found =
            found ||
            ((row->row.type == CLI_NOTEBOOK_ROW_OUTPUT) && (row->row.cell == cell) &&
             (row->length == CLI_UNITY_LENGTH(expected)) &&
             (memor.cmp(&(MemoriaCfg){.src = frame->bytes + row->text, .other = expected, .bytes = row->length}) == 0));
    }
    EMBED_CALL(cli_notebook_cells_frame.release, CliNotebookCellsFrameCfg, .frame_out = &frame);
    (void)model;
    return found;
}

void test_the_tools_and_the_kernel_box_with_no_kernel(void)
{
    (void)opened(s_notebook);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_TOOL_RUN_ALL | CLI_NOTEBOOK_TOOL_RESTART_RUN_ALL,
                           EMBED_CALL(cli_notebook_kernel_state.tools, CliNotebookKernelStateCfg, .key = "kernel:a"));
    unsigned long long length = 0ULL;
    const char *const label = EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg, .key = "kernel:a",
                                         .length_out = &length);
    CLI_TEST_ASSERT_TEXT("No kernel", label, length);
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(cli_notebook_kernel_stop.interrupt, CliNotebookKernelStopCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
    (void)opened(s_prose);
    TEST_ASSERT_EQUAL_UINT(0u,
                           EMBED_CALL(cli_notebook_kernel_state.tools, CliNotebookKernelStateCfg, .key = "kernel:a"));
}

void test_the_kernels_the_machine_has_are_a_row_each(void)
{
    const unsigned int kernels = EMBED_CALL(cli_notebook_kernel_pick.kernels, CliNotebookKernelPickCfg, .key = "");
    if (kernels == 0u)
    {
        TEST_IGNORE_MESSAGE("no kernel on this machine");
    }
    for (unsigned int at = 0u; at < kernels; at += 1u)
    {
        CliNotebookKernelRow row;
        TEST_ASSERT_EQUAL_INT(
            1, EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = at, .row = &row));
        TEST_ASSERT_TRUE(row.name[0] != '\0');
        TEST_ASSERT_TRUE(!row.lacks || (row.install[0] != '\0'));
    }
    CliNotebookKernelRow past;
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = kernels, .row = &past));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_pick.menu, CliNotebookKernelPickCfg, .key = ""));
}

void test_a_code_cell_runs_on_a_kernel_started_for_it(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    CliNotebookModel *const model = opened(s_notebook);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = "kernel:a",
                                        .cell = 0u, .err_msg = &s_err_msg));
    // a thread starts the kernel. The cell waits for it and shows as in a run, and the bar has the kernel's name
    TEST_ASSERT_NULL(model->kernel);
    TEST_ASSERT_EQUAL_INT(1, notebook_cell_at(model, 0u).running);
    TEST_ASSERT_TRUE(notebook_cell_at(model, 0u).queued != 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_KERNEL_STARTING, model->state);
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_TOOL_RUN_ALL | CLI_NOTEBOOK_TOOL_RESTART_RUN_ALL | CLI_NOTEBOOK_TOOL_STOP,
                           EMBED_CALL(cli_notebook_kernel_state.tools, CliNotebookKernelStateCfg, .key = "kernel:a"));
    unsigned long long length = 0ULL;
    const char *const label = EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg, .key = "kernel:a",
                                         .length_out = &length);
    TEST_ASSERT_EQUAL_STRING(model->starting, label);
    TEST_ASSERT_EQUAL_INT(1, runs_waited(model));
    TEST_ASSERT_NOT_NULL(model->kernel);
    TEST_ASSERT_TRUE(notebook_cell_at(model, 0u).last_run != 0u);
    TEST_ASSERT_EQUAL_UINT(0u, notebook_cell_at(model, 0u).queued);
    TEST_ASSERT_TRUE(notebook_cell_at(model, 0u).count != CLI_NOTEBOOK_NONE);
    TEST_ASSERT_EQUAL_INT(1, output_shows(model, 0u, "hi"));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_run.run_all, CliNotebookKernelRunCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_INT(1, runs_waited(model));
    TEST_ASSERT_TRUE(notebook_cell_at(model, 2u).count > notebook_cell_at(model, 0u).count);
    TEST_ASSERT_EQUAL_INT(1, output_shows(model, 2u, "2"));
    TEST_ASSERT_EQUAL_UINT(1u, notebook_cell_at(model, 0u).outputs);
}

void test_restart_and_stop_leave_no_cell_running(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    CliNotebookModel *const model = opened(s_notebook);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = "kernel:a",
                                        .cell = 0u, .err_msg = &s_err_msg));
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_stop.interrupt, CliNotebookKernelStopCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    const JupyterKernel *const first = model->kernel;
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NULL(model->kernel);
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_NOT_NULL(model->kernel);
    TEST_ASSERT_EQUAL_INT(0, notebook_cell_at(model, 0u).running);
    TEST_ASSERT_EQUAL_UINT(0u, notebook_cell_at(model, 0u).last_run);
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_run.restart_run_all, CliNotebookKernelRunCfg,
                                        .key = "kernel:a", .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:a",
                                        .err_msg = &s_err_msg));
    TEST_ASSERT_NULL(model->kernel);
    // the kernel that was on its way stops as it comes, and no cell waits for it
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_NULL(model->kernel);
    for (unsigned int at = 0u; at < model->cells; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT(0, notebook_cell_at(model, at).running);
        TEST_ASSERT_EQUAL_UINT(0u, notebook_cell_at(model, at).queued);
    }
    unsigned long long length = 0ULL;
    const char *const label = EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg, .key = "kernel:a",
                                         .length_out = &length);
    CLI_TEST_ASSERT_TEXT("No kernel", label, length);
}

// ---- the kernels of specs that the case gives ----

// Two kernels of Python, the second without ipykernel, and one of R with no shown name
static const char s_specs_three[] =
    "[{\"name\":\"k1\",\"display_name\":\"K One\",\"language\":\"python\"},"
    "{\"name\":\"k2\",\"display_name\":\"K Two\",\"language\":\"python\",\"install\":\"pip install ipykernel\"},"
    "{\"name\":\"bare\",\"language\":\"r\"}]";

static unsigned int kernels_counted(void)
{
    return EMBED_CALL(cli_notebook_kernel_pick.kernels, CliNotebookKernelPickCfg, .key = "");
}

static int picked(const char *key, const char *name, unsigned int at)
{
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done = EMBED_CALL(cli_notebook_kernel_pick.pick, CliNotebookKernelPickCfg, .key = key, .name = name,
                                .at = at, .err_msg = &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

static int ran(const char *key, unsigned int cell)
{
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    const int done = EMBED_CALL(cli_notebook_kernel_run.run, CliNotebookKernelRunCfg, .key = key, .cell = cell,
                                .err_msg = &s_err_msg);
    (void)mmgr_line_finish(&s_err_msg);
    return done;
}

void test_specs_past_their_cell_are_written_again_into_one_twice_as_large(void)
{
    kernels_given(s_specs_three);
    s_specs_past = 1u;
    TEST_ASSERT_EQUAL_UINT(3u, kernels_counted());
    CliNotebookKernelRow row;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = 1u, .row = &row));
    TEST_ASSERT_TRUE(row.lacks);
    TEST_ASSERT_EQUAL_STRING("pip install ipykernel", row.install);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = 2u, .row = &row));
    TEST_ASSERT_EQUAL_STRING("", row.display);
    TEST_ASSERT_FALSE(row.lacks);
    // a menu row of a kernel with no shown name shows its name
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_kernel_pick.menu, CliNotebookKernelPickCfg, .key = ""));
    // specs past every cell of the tries give no kernel, and no menu
    kernels_given(s_specs_three);
    s_specs_past = KERNEL_SPECS_TRIES;
    TEST_ASSERT_EQUAL_UINT(0u, kernels_counted());
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_pick.menu, CliNotebookKernelPickCfg, .key = ""));
    // specs that are no JSON, or an empty list, give no kernel
    s_specs_past = 0u;
    kernels_given("not json");
    TEST_ASSERT_EQUAL_UINT(0u, kernels_counted());
    kernels_given("[]");
    TEST_ASSERT_EQUAL_UINT(0u, kernels_counted());
    // the row cuts a name past its field to the field
    static char s_long[NAME_MAX_LEN * 2u];
    VerbaLinea line = {s_long, EMBED_SIZEOF(s_long), 0ULL};
    mmgr_line_put(&line, "[{\"name\":\"");
    for (unsigned int at = 0u; at < NAME_MAX_LEN + 8u; at += 1u)
    {
        mmgr_line_ch(&line, 'n');
    }
    mmgr_line_put(&line, "\",\"language\":\"python\"}]");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    kernels_given(s_long);
    TEST_ASSERT_EQUAL_UINT(1u, kernels_counted());
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = 0u, .row = &row));
    TEST_ASSERT_EQUAL_UINT64(NAME_MAX_LEN - 1u, CLI_UNITY_LENGTH(row.name));
}

void test_a_cell_that_the_pool_refuses_leaves_no_kernel_row(void)
{
    // the specs' cell, then the cell that the rows go into first, then the kernels' own cell
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        kernels_given(s_specs_three);
        s_taken = 0u;
        s_refused = (at < 2u) ? (at + 1u) : 0u;
        s_movable_refused = (at == 2u);
        TEST_ASSERT_EQUAL_UINT(0u, kernels_counted());
    }
}

void test_a_kernel_is_picked_by_its_name_or_its_place_or_says_why_not(void)
{
    (void)opened(s_notebook);
    kernels_given(s_specs_three);
    TEST_ASSERT_FALSE(picked("kernel:none", "k1", 0u));
    TEST_ASSERT_EQUAL_STRING("no notebook is open under kernel:none", s_why);
    TEST_ASSERT_FALSE(picked("kernel:a", "nope", 99u));
    TEST_ASSERT_EQUAL_STRING("no such kernel is on this machine", s_why);
    TEST_ASSERT_FALSE(picked("kernel:a", "k2", 0u));
    TEST_ASSERT_EQUAL_STRING("K Two lacks ipykernel, which this line installs: pip install ipykernel", s_why);
    s_spec_refused = 1;
    TEST_ASSERT_FALSE(picked("kernel:a", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("no kernel's spec reads as k1", s_why);
    // the cell of the spec that the pool refuses
    s_spec_refused = 0;
    s_taken = 0u;
    s_refused = 1u;
    TEST_ASSERT_FALSE(picked("kernel:a", EMBED_NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("no kernel's spec reads as k1", s_why);
}

void test_each_call_on_a_key_with_no_notebook_does_nothing(void)
{
    unsigned long long length = 0ULL;
    const char *const label = EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg,
                                         .key = "kernel:none", .length_out = &length);
    CLI_TEST_ASSERT_TEXT("No kernel", label, length);
    TEST_ASSERT_EQUAL_UINT(
        0u, EMBED_CALL(cli_notebook_kernel_state.tools, CliNotebookKernelStateCfg, .key = "kernel:none"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_run.run_all, CliNotebookKernelRunCfg, .key = "kernel:none",
                                 .err_msg = &s_err_msg));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_run.restart_run_all, CliNotebookKernelRunCfg, .key = "kernel:none",
                                 .err_msg = &s_err_msg));
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_stop.interrupt, CliNotebookKernelStopCfg, .key = "kernel:none",
                                 .err_msg = &s_err_msg));
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_STRING("no kernel runs for kernel:none", s_why);
}

void test_a_run_of_a_cell_that_is_not_there_or_not_code(void)
{
    TEST_ASSERT_FALSE(ran("kernel:none", 0u));
    TEST_ASSERT_EQUAL_STRING("no such cell is open under kernel:none", s_why);
    CliNotebookModel *const model = opened(s_notebook);
    TEST_ASSERT_FALSE(ran("kernel:a", 99u));
    TEST_ASSERT_EQUAL_STRING("no such cell is open under kernel:a", s_why);
    // a markdown cell runs as nothing, and one in focus loses it
    TEST_ASSERT_TRUE(ran("kernel:a", 1u));
    model->focused = 1u;
    TEST_ASSERT_TRUE(ran("kernel:a", 1u));
    TEST_ASSERT_NULL(model->kernel);
}

void test_a_cell_with_no_kernel_of_its_language_does_not_run(void)
{
    (void)opened(s_notebook);
    kernels_given("[{\"name\":\"bare\",\"language\":\"r\"}]");
    TEST_ASSERT_FALSE(ran("kernel:a", 0u));
    TEST_ASSERT_EQUAL_STRING("no kernel on this machine runs python", s_why);
    // The notebook names python3, which none is. The first of Python that lacks nothing then starts, or says why not. A
    // kernel that lacks ipykernel comes first and the search passes it
    kernels_given("[{\"name\":\"k2\",\"language\":\"python\",\"install\":\"pip install ipykernel\"},"
                  "{\"name\":\"k1\",\"language\":\"python\"}]");
    s_spec_refused = 1;
    TEST_ASSERT_FALSE(ran("kernel:a", 0u));
    TEST_ASSERT_EQUAL_STRING("no kernel's spec reads as k1", s_why);
    // a notebook that names no kernel takes the first of its language
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
    const CliNotebookModel *const unnamed =
        opened("{\"cells\":[{\"cell_type\":\"code\",\"execution_count\":null,\"metadata\":{},\"outputs\":[],"
               "\"source\":[\"1\"]}],\"metadata\":{},\"nbformat\":4,\"nbformat_minor\":5}\n");
    TEST_ASSERT_EQUAL_CHAR('\0', unnamed->kernel_name[0]);
    TEST_ASSERT_FALSE(ran("kernel:a", 0u));
}

void test_a_cell_whose_text_or_send_fails_does_not_run(void)
{
    CliNotebookModel *const model = opened(s_notebook);
    model->kernel = FAKE_KERNEL;
    s_text_refused = 1;
    TEST_ASSERT_FALSE(ran("kernel:a", 0u));
    TEST_ASSERT_EQUAL_STRING("cannot read the text of the cell", s_why);
    s_text_refused = 0;
    s_execute_refused = 1;
    TEST_ASSERT_FALSE(ran("kernel:a", 0u));
    CLI_TEST_ASSERT_CONTAINS("not sent", s_why);
    TEST_ASSERT_EQUAL_INT(0, notebook_cell_at(model, 0u).running);
}

void test_a_restart_or_an_end_with_no_notebook_or_no_kernel(void)
{
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = "kernel:none",
                                 .err_msg = &s_err_msg));
    (void)mmgr_line_finish(&s_err_msg);
    TEST_ASSERT_EQUAL_STRING("no notebook is open under kernel:none", s_why);
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:none",
                                 .err_msg = &s_err_msg));
    CliNotebookModel *const model = opened(s_notebook);
    // A restart with no kernel stops none, and its start fails here. The cell of the cells gone since the last run goes
    // back with the restart
    kernels_given(s_specs_three);
    s_spec_refused = 1;
    model->gone_cell = g_platform_guard->movable_buf_alloc(64u, g_notebook_open_owner);
    model->gone_count = 1u;
    TEST_ASSERT_NOT_NULL(model->gone_cell);
    s_err_msg = (VerbaLinea){s_why, EMBED_SIZEOF(s_why), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_kernel_stop.restart, CliNotebookKernelStopCfg, .key = "kernel:a",
                                 .err_msg = &s_err_msg));
    // the code ends a kernel that did not stop when asked, and says so
    model->kernel = FAKE_KERNEL;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:a", .err_msg = &s_err_msg));
    TEST_ASSERT_NULL(model->kernel);
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_fake_stops));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_fake_frees));
}

void test_a_notebook_with_a_kernel_stops_and_frees_it_as_it_closes(void)
{
    CliNotebookModel *const model = opened(s_notebook);
    model->kernel = FAKE_KERNEL;
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
    // the notebook closes at once, and one of its key opens beside the place that waits for the kernel's end
    TEST_ASSERT_FALSE(EMBED_CALL(cli_notebook_cells_open.is_open, CliNotebookCellsOpenCfg, .key = "kernel:a"));
    TEST_ASSERT_TRUE(model->reserved && model->closing);
    CliNotebookModel *const again = opened(s_notebook);
    TEST_ASSERT_TRUE(again != model);
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_fake_stops));
    TEST_ASSERT_EQUAL_UINT(1u, EMBED_ATOMIC_LOAD(&s_fake_frees));
    TEST_ASSERT_FALSE(model->reserved);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "kernel:a") == again);
    TEST_ASSERT_EQUAL_UINT(3u, again->cells);
}

void test_the_cells_that_wait_for_a_kernel_run_in_the_order_of_their_asks(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    CliNotebookModel *const model = opened(s_notebook);
    // the last cell first, then the first one, and the last one again, which keeps its turn
    TEST_ASSERT_TRUE(ran("kernel:a", 2u) && ran("kernel:a", 0u) && ran("kernel:a", 2u));
    TEST_ASSERT_TRUE(notebook_cell_at(model, 2u).queued < notebook_cell_at(model, 0u).queued);
    TEST_ASSERT_TRUE(runs_waited(model));
    TEST_ASSERT_EQUAL_UINT(1u, notebook_cell_at(model, 2u).count);
    TEST_ASSERT_EQUAL_UINT(2u, notebook_cell_at(model, 0u).count);
    TEST_ASSERT_TRUE(output_shows(model, 2u, "2") && output_shows(model, 0u, "hi"));
}

void test_a_notebook_that_closes_in_the_start_of_its_kernel_leaves_none(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    // more rounds than the kernels that can run at once, thus a kernel that stays has no place left
    for (unsigned int round = 0u; round <= KERNELS_MAX; round += 1u)
    {
        const CliNotebookModel *const model = opened(s_notebook);
        TEST_ASSERT_TRUE(ran("kernel:a", 0u));
        EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
        TEST_ASSERT_TRUE(jobs_waited());
        TEST_ASSERT_FALSE(model->reserved);
    }
    CliNotebookModel *const last = opened(s_notebook);
    TEST_ASSERT_TRUE(ran("kernel:a", 0u));
    TEST_ASSERT_TRUE(runs_waited(last));
    TEST_ASSERT_TRUE(output_shows(last, 0u, "hi"));
}

void test_a_run_after_a_stop_in_the_start_gets_a_fresh_kernel(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    CliNotebookModel *const model = opened(s_notebook);
    TEST_ASSERT_TRUE(ran("kernel:a", 0u));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:a", .err_msg = &s_err_msg));
    TEST_ASSERT_EQUAL_INT(0, notebook_cell_at(model, 0u).running);
    TEST_ASSERT_TRUE(ran("kernel:a", 2u));
    TEST_ASSERT_TRUE(runs_waited(model));
    TEST_ASSERT_EQUAL_UINT(CLI_NOTEBOOK_NONE, notebook_cell_at(model, 0u).count);
    TEST_ASSERT_EQUAL_UINT(1u, notebook_cell_at(model, 2u).count);
    TEST_ASSERT_TRUE(output_shows(model, 2u, "2"));
}

void test_a_kernel_picked_starts_in_its_notebooks_folder_or_says_why_not(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    CliNotebookKernelRow row;
    unsigned int python = 0u;
    while (!EMBED_CALL(cli_notebook_kernel_pick.kernel, CliNotebookKernelPickCfg, .at = python, .row = &row) ||
           row.lacks || !cellul.eq(&(CatenaFinitaCfg){.src = row.language, .other = "python", .cap = NAME_MAX_LEN}))
    {
        python += 1u;
    }
    // a notebook whose path parts are `\` starts its kernel in the folder before the last
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "kernel:a",
                                        .path = "sub\\run.ipynb", .text = s_notebook,
                                        .size = CLI_UNITY_LENGTH(s_notebook), .err_msg = &s_err_msg));
    s_start_refused = 1;
    TEST_ASSERT_TRUE(picked("kernel:a", row.name, 0u));
    CliNotebookModel *const foldered =
        EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "kernel:a");
    // the step gives the reason in a notice, and the notebook records no kernel that did not start
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_NULL(foldered->kernel);
    TEST_ASSERT_FALSE(foldered->dirty);
    EMBED_CALL(cli_notebook_cells_open.close, CliNotebookCellsOpenCfg, .key = "kernel:a");
    // a notebook with no folder in its path starts its kernel in the working folder
    TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(cli_notebook_cells_open.open, CliNotebookCellsOpenCfg, .key = "kernel:a",
                                        .path = "run.ipynb", .text = s_notebook, .size = CLI_UNITY_LENGTH(s_notebook),
                                        .err_msg = &s_err_msg));
    CliNotebookModel *const model = EMBED_CALL(cli_notebook_model_internal.of, CliNotebookModelCtx, .key = "kernel:a");
    TEST_ASSERT_TRUE(picked("kernel:a", row.name, 0u));
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_NULL(model->kernel);
    s_start_refused = 0;
    TEST_ASSERT_TRUE(picked("kernel:a", row.name, 0u));
    TEST_ASSERT_TRUE(jobs_waited());
    TEST_ASSERT_NOT_NULL(model->kernel);
    TEST_ASSERT_TRUE(model->dirty);
    unsigned long long length = 0ULL;
    const char *const label = EMBED_CALL(cli_notebook_kernel_state.label, CliNotebookKernelStateCfg, .key = "kernel:a",
                                         .length_out = &length);
    TEST_ASSERT_TRUE(length > 0ULL);
    (void)label;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_notebook_kernel_stop.stop, CliNotebookKernelStopCfg, .key = "kernel:a", .err_msg = &s_err_msg));
}
