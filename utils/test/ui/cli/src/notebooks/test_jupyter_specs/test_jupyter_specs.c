// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter_specs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/jupyter_specs.c
//
// Its cases come from the first suite test_jupyter.
//
// test_jupyter.c: a message is signed and read back, a Python kernel runs cells and stops when interrupted, and a run
// prepared to debug is named by its file. The cases on a live kernel are ignored on a machine with no Python kernel
//
// The source compiles here too, under stand-ins. Where a case says, the Pythons, the folders of Jupyter's data and
// whether a Python has ipykernel are the case's own. The walk of a kernels folder can add names past an entry's room
// and past the entries' count. The pool's guard refuses the temporary cell that a case names
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/pool.h"
#include "ui/cli/src/notebooks/jupyter_internal.h"
#include "ui/cli/src/text/digest.h"
#include "ui/cli/src/text/sort.h"
#include "ui/cli/src/text/text.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// where 1, the Pythons, data folders and ipykernel are the case's own
static int s_own;
static const char *s_pythons[3];
static unsigned int s_python_count;
static int s_has_environment;
static char s_data[2][CLI_PATH_MAX_LEN];
static unsigned int s_data_count;
// where 1, the walk of a kernels folder adds the names past an entry's room and the entries' count
static int s_names_added;
// the temporary cell at count `s_refused` that the pool refuses, none where 0
static unsigned int s_refused;
static unsigned int s_taken;
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *s_test_guard = &s_guard;

static void *temporary_given(size_t size, const CellOwner *owner)
{
    s_taken += 1u;
    return (s_taken == s_refused) ? NULL : g_platform_guard->temporary_buf_alloc(size, owner);
}

static unsigned int pythons_given(const CliJupyterPythonsCtx *args)
{
    if (!s_own)
    {
        return cli_jupyter_pythons_internal.kernel_pythons(args);
    }
    for (unsigned int at = 0u; at < s_python_count; at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->pythons[at], .src = s_pythons[at], .cap = CLI_PATH_MAX_LEN});
    }
    *args->has_environment = s_has_environment;
    return s_python_count;
}

static const CliJupyterPythonsNs s_test_pythons = {.kernel_pythons = pythons_given};

static unsigned int data_given(const CliJupyterPythonsPythonCountCtx *args)
{
    if (!s_own)
    {
        return cli_jupyter_pythons_python_count_internal.kernel_data_folders(args);
    }
    for (unsigned int at = 0u; at < s_data_count; at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folders[at], .src = s_data[at], .cap = CLI_PATH_MAX_LEN});
    }
    return s_data_count;
}

static const CliJupyterPythonsPythonCountNs s_test_data = {.kernel_data_folders = data_given};

// of the case's own Pythons, /py/b alone has ipykernel
static int ipykernel_given(const CliJupyterCtx *args)
{
    if (!s_own)
    {
        return cli_jupyter_internal.kernel_has_ipykernel(args);
    }
    return cellul.eq(&(CatenaFinitaCfg){.src = args->python, .other = "/py/b", .cap = CLI_POOL_BYTES});
}

static const CliJupyterNsTable s_test_ipykernel = {.kernel_has_ipykernel = ipykernel_given};

static int folder_each_given(const QueryFolderEachCtx *args)
{
    const int walked = query_folder_each_internal.folder_each(args);
    if (s_names_added)
    {
        static char s_long[CLI_PATH_MAX_LEN];
        memor.set(&(MemoriaCfg){.dst = s_long, .val = 'n', .bytes = 300u});
        s_long[300] = '\0';
        EMBED_CALL(args->each, CliEachNameIsFolderCfg, .context = args->context_bytess, .name = s_long, .is_folder = 1);
        for (unsigned int at = 0u; at < 1100u; at += 1u)
        {
            char name[16];
            VerbaLinea line = {name, sizeof(name), 0ULL};
            mmgr_line_put(&line, "z");
            mmgr_line_decimal(&line, at, 4u);
            (void)mmgr_line_finish(&line);
            EMBED_CALL(args->each, CliEachNameIsFolderCfg, .context = args->context_bytess, .name = name,
                       .is_folder = 1);
        }
    }
    return walked;
}

static const QueryFolderEachNs s_test_folder_each = {.folder_each = folder_each_given};

#define g_platform_guard s_test_guard
#define cli_jupyter_pythons_internal s_test_pythons
#define cli_jupyter_pythons_python_count_internal s_test_data
#define cli_jupyter_internal s_test_ipykernel
#define query_folder_each_internal s_test_folder_each
#include "ui/cli/src/notebooks/jupyter_specs.c"
#undef g_platform_guard
#undef cli_jupyter_pythons_internal
#undef cli_jupyter_pythons_python_count_internal
#undef cli_jupyter_internal
#undef query_folder_each_internal

// how long a kernel is waited for, in milliseconds
#define JUPYTER_PATIENCE 30000ULL

static const char s_file_code[] = "import sys\nsys._getframe().f_code.co_filename";

static CliKernelSpec s_spec;

static CliWake s_wake = CLI_WAKE_INIT;

static char s_messages[1u << 23u];

static unsigned long long s_messages_at;

static char s_seen[1u << 23u];

static char s_result[1u << 12u];

static const CliJson *s_json;

static int s_python_known;

static int s_python_found;

// what the live cells sequence recorded
static int s_cells_run_result;

static int s_cells_started;

static int s_print_received;

static int s_value_received;

static int s_error_received;

static int s_interrupted;

static int s_interrupt_stopped;

static int s_kernel_stopped;

// what the debug sequence recorded
static int s_debug_run_result;

static int s_debug_started;

static int s_debugpy_absent;

static char s_debug_error[512];

static unsigned int s_debug_port;

static int s_other_code_named_by_file;

static char s_debug_named[1u << 12u];

static int s_later_run_named_by_file;

static int s_debug_prepared_again;

static unsigned int s_debug_port_again;

// a message a kernel sent recorded, a line each
static void message_recorded(const CliKernelRecvCfg *args)
{
    if (s_messages_at + args->size + 1ULL < sizeof(s_messages))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_messages + s_messages_at, .src = args->message, .bytes = args->size});
        s_messages[s_messages_at + args->size] = '\n';
        s_messages_at += args->size + 1ULL;
    }
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// the first message received whose parent is `id` and whose type is `type` or `other`, and, where `member` is not NULL,
// whose content's `member`, or its `inner` where that is not NULL, is `required`: its node in the shared tree,
// CLI_JSON_NONE where none is
static unsigned int message_found(const char *id, const char *type, const char *other, const char *member,
                                  const char *inner, const char *required)
{
    const unsigned long long size = s_messages_at;
    memor.cpy(&(MemoriaCfg){.dst = s_seen, .src = s_messages, .bytes = size});
    for (unsigned long long at = 0ULL; at < size;)
    {
        const char *const end = memor.chr(&(MemoriaCfg){.src = s_seen + at, .val = '\n', .bytes = size - at});
        // a line ends inside what was seen, past its start
        const unsigned long long length = (unsigned long long)(end - (s_seen + at));
        unsigned int one = CLI_JSON_NONE;
        const CliJson *const json = cli_unity_parsed(s_seen + at, length, &one);
        s_json = json;
        at += length + 1ULL;
        const char *const msg_type = cli_unity_member_text(one, "msg_type");
        const int parent_matches = cellul.eq(
            &(CatenaFinitaCfg){.src = cli_unity_member_text(one, "parent"), .other = id, .cap = CLI_POOL_BYTES});
        const int type_matches =
            cellul.eq(&(CatenaFinitaCfg){.src = msg_type, .other = type, .cap = CLI_POOL_BYTES}) ||
            ((other != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = msg_type, .other = other, .cap = CLI_POOL_BYTES}));
        if (!parent_matches || !type_matches)
        {
            continue;
        }
        const unsigned int content = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = json, .object = one, .name = "content");
        const unsigned int holder = (inner != NULL) ? EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                                 .json_read = json, .object = content, .name = member)
                                                    : content;
        if ((member == NULL) ||
            cellul.eq(&(CatenaFinitaCfg){.src = cli_unity_member_text(holder, (inner != NULL) ? inner : member),
                                         .other = required,
                                         .cap = CLI_POOL_BYTES}))
        {
            return one;
        }
    }
    return CLI_JSON_NONE;
}

// the run `id` waited for until its kernel is idle again, up to JUPYTER_PATIENCE
static void idle_waited(const char *id)
{
    const unsigned long long until = cli_clock_milliseconds() + JUPYTER_PATIENCE;
    while ((message_found(id, "status", NULL, "execution_state", NULL, "idle") == CLI_JSON_NONE) &&
           (cli_clock_milliseconds() < until))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_wake, .milliseconds_u64 = 20ULL);
    }
}

// whether the machine has a Python kernel that lacks nothing, read into s_spec once for the process
static int python_found(void)
{
    static char s_specs[1u << 20u];
    if (s_python_known)
    {
        return s_python_found;
    }
    s_python_known = 1;
    VerbaLinea out = {s_specs, sizeof(s_specs), 0ULL};
    EMBED_CALL(cli_jupyter_out.specs_write, CliJupyterOutCfg, .out = &out);
    unsigned int specs = CLI_JSON_NONE;
    const CliJson *const json = cli_unity_parsed(s_specs, out.at, &specs);
    for (unsigned int at = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = specs, .index = at) != CLI_JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = specs, .index = at);
        const unsigned int install = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = json, .object = one, .name = "install");
        const int python = cellul.eq(&(CatenaFinitaCfg){
            .src = cli_unity_member_text(one, "language"), .other = "python", .cap = CLI_POOL_BYTES});
        if (python &&
            ((install == CLI_JSON_NONE) || EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                      .json_read = json, .node = install, .type = CFG_JSON_NULL)))
        {
            s_python_found = EMBED_CALL(cli_jupyter_name.spec_by_name, CliJupyterNameCfg,
                                        .name = cli_unity_member_text(one, "name"), .spec = &s_spec);
            return s_python_found;
        }
    }
    return 0;
}

// `code` run on the kernel: its id into `id`, which is sized for CLI_KERNEL_ID
static void code_run(CliKernel *kernel, const char *code, char *id)
{
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    id[0] = '\0';
    (void)EMBED_CALL(cli_jupyter_err_msg_kernel_length.execute, CliJupyterErrMsgKernelLengthCfg, .kernel = kernel,
                     .code = code, .length = CLI_UNITY_LENGTH(code), .id = id, .err_msg = &err_msg);
}

// the live cells sequence run once for the process: print, value, error, interrupt and stop
static void cells_run_result(void)
{
    if (s_cells_run_result)
    {
        return;
    }
    s_cells_run_result = 1;
    char folder[CLI_PATH_MAX_LEN];
    char why[512];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    cli_unity_folder("jupyter_cells", folder);
    CliKernel *const kernel =
        EMBED_CALL(cli_jupyter_spec.start, CliJupyterSpecCfg, .spec_read = &s_spec, .folder = folder,
                   .recv = message_recorded, .context = NULL, .err_msg = &err_msg);
    s_cells_started = kernel != NULL;
    if (kernel == NULL)
    {
        return;
    }
    char first[CLI_KERNEL_ID];
    code_run(kernel, "print('hi')\n1 + 1", first);
    idle_waited(first);
    s_print_received = message_found(first, "stream", NULL, "text", NULL, "hi\n") != CLI_JSON_NONE;
    s_value_received = message_found(first, "execute_result", NULL, "data", "text/plain", "2") != CLI_JSON_NONE;
    char failing[CLI_KERNEL_ID];
    code_run(kernel, "1 / 0", failing);
    idle_waited(failing);
    s_error_received = message_found(failing, "error", NULL, "ename", NULL, "ZeroDivisionError") != CLI_JSON_NONE;
    char looping[CLI_KERNEL_ID];
    code_run(kernel, "import time\nwhile True:\n    time.sleep(0.05)", looping);
    EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 800u);
    s_interrupted = EMBED_CALL(cli_jupyter_err_msg_kernel_file.interrupt, CliJupyterErrMsgKernelFileCfg,
                               .kernel = kernel, .err_msg = &err_msg);
    idle_waited(looping);
    s_interrupt_stopped = message_found(looping, "error", NULL, "ename", NULL, "KeyboardInterrupt") != CLI_JSON_NONE;
    s_kernel_stopped = !EMBED_CALL(cli_jupyter_err_msg.stop, CliJupyterErrMsgCfg, .kernel = kernel, .wait = 10000ULL);
    EMBED_CALL(cli_jupyter_err_msg_kernel_file.free, CliJupyterErrMsgKernelFileCfg, .kernel = kernel);
}

// what the run `id` returned, its value as text or else its content written, waited for up to JUPYTER_PATIENCE: empty
// where nothing came
static const char *run_result(const char *id)
{
    const unsigned long long until = cli_clock_milliseconds() + JUPYTER_PATIENCE;
    unsigned int found = message_found(id, "execute_result", "error", NULL, NULL, NULL);
    while ((found == CLI_JSON_NONE) && (cli_clock_milliseconds() < until))
    {
        (void)EMBED_CALL(cli_wake_internal.wake_wait_for, CliWakeCtx, .wake = &s_wake, .milliseconds_u64 = 20ULL);
        found = message_found(id, "execute_result", "error", NULL, NULL, NULL);
    }
    VerbaLinea result = {s_result, sizeof(s_result), 0ULL};
    if (found != CLI_JSON_NONE)
    {
        const unsigned int content = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                .json_read = s_json, .object = found, .name = "content");
        const char *const plain =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = s_json,
                       .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = s_json,
                                          .object = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                                               .json_read = s_json, .object = content, .name = "data"),
                                          .name = "text/plain"),
                       .length_pointer = NULL);
        if (plain != NULL)
        {
            mmgr_line_put(&result, plain);
        }
        else
        {
            EMBED_CALL(cli_json_tree_node_out.json_write, CliJsonTreeNodeOutCfg, .json_read = s_json, .node = content,
                       .out = &result, .indent = 0u, .sorted = 0);
        }
    }
    (void)mmgr_line_finish(&result);
    return s_result;
}

// the debug sequence run once for the process: the next run of a file's code is named by the file with debugpy
// listening, the runs after it and a run of other code are named as the kernel names them
static void debug_run_result(void)
{
    if (s_debug_run_result)
    {
        return;
    }
    s_debug_run_result = 1;
    char folder[CLI_PATH_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_debug_error, sizeof(s_debug_error), 0ULL};
    cli_unity_folder("jupyter_debug_cell", folder);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "cell.py", .joined = file);
    (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                     .bytes = s_file_code, .size = sizeof(s_file_code) - 1u);
    CliKernel *const kernel =
        EMBED_CALL(cli_jupyter_spec.start, CliJupyterSpecCfg, .spec_read = &s_spec, .folder = folder,
                   .recv = message_recorded, .context = NULL, .err_msg = &err_msg);
    s_debug_started = kernel != NULL;
    if (kernel == NULL)
    {
        return;
    }
    err_msg.at = 0ULL;
    if (!EMBED_CALL(cli_jupyter_err_msg_kernel_file.debug_next, CliJupyterErrMsgKernelFileCfg, .kernel = kernel,
                    .file = file, .port = &s_debug_port, .err_msg = &err_msg))
    {
        (void)mmgr_line_finish(&err_msg);
        s_debugpy_absent = 1;
        (void)EMBED_CALL(cli_jupyter_err_msg.stop, CliJupyterErrMsgCfg, .kernel = kernel, .wait = 10000ULL);
        EMBED_CALL(cli_jupyter_err_msg_kernel_file.free, CliJupyterErrMsgKernelFileCfg, .kernel = kernel);
        return;
    }
    char id[CLI_KERNEL_ID];
    code_run(kernel, "import sys\nsys._getframe().f_code.co_filename + ''", id);
    s_other_code_named_by_file =
        cellul.find(&(CatenaFinitaCfg){
            .src = run_result(id), .cap = CLI_POOL_BYTES, .other = "cell.py", .other_cap = CLI_POOL_BYTES}) != NULL;
    code_run(kernel, s_file_code, id);
    VerbaLinea named = {s_debug_named, sizeof(s_debug_named), 0ULL};
    mmgr_line_put(&named, run_result(id));
    (void)mmgr_line_finish(&named);
    code_run(kernel, s_file_code, id);
    s_later_run_named_by_file =
        cellul.find(&(CatenaFinitaCfg){
            .src = run_result(id), .cap = CLI_POOL_BYTES, .other = "cell.py", .other_cap = CLI_POOL_BYTES}) != NULL;
    err_msg.at = 0ULL;
    s_debug_prepared_again =
        EMBED_CALL(cli_jupyter_err_msg_kernel_file.debug_next, CliJupyterErrMsgKernelFileCfg, .kernel = kernel,
                   .file = file, .port = &s_debug_port_again, .err_msg = &err_msg);
    (void)EMBED_CALL(cli_jupyter_err_msg.stop, CliJupyterErrMsgCfg, .kernel = kernel, .wait = 10000ULL);
    EMBED_CALL(cli_jupyter_err_msg_kernel_file.free, CliJupyterErrMsgKernelFileCfg, .kernel = kernel);
}

// the debug sequence run, the case ignored on a machine with no debugpy
static void debug_ready(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    debug_run_result();
    TEST_ASSERT_TRUE(s_debug_started);
    if (s_debugpy_absent)
    {
        TEST_IGNORE_MESSAGE("the Python kernel has no debugpy");
    }
}

void setUp(void)
{
    cli_unity_begun();
    s_guard = *g_platform_guard;
    s_guard.temporary_buf_alloc = temporary_given;
    s_refused = 0u;
    s_taken = 0u;
    s_own = 0;
    s_names_added = 0;
}

void tearDown(void)
{
}

void test_a_cells_print_is_received(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    cells_run_result();
    TEST_ASSERT_TRUE(s_cells_started);
    TEST_ASSERT_TRUE(s_print_received);
}

void test_a_cells_value_is_received(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    cells_run_result();
    TEST_ASSERT_TRUE(s_value_received);
}

void test_a_cells_error_is_received(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    cells_run_result();
    TEST_ASSERT_TRUE(s_error_received);
}

void test_a_loop_interrupted_stops(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    cells_run_result();
    TEST_ASSERT_TRUE(s_interrupted);
    TEST_ASSERT_TRUE(s_interrupt_stopped);
}

void test_the_kernel_stops_when_requested(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    cells_run_result();
    TEST_ASSERT_TRUE(s_kernel_stopped);
}

void test_a_kernel_with_no_debugpy_reports_it(void)
{
    if (!python_found())
    {
        TEST_IGNORE_MESSAGE("no Python kernel on this machine");
    }
    debug_run_result();
    if (!s_debugpy_absent)
    {
        TEST_IGNORE_MESSAGE("the Python kernel has debugpy");
    }
    CLI_TEST_ASSERT_CONTAINS("has no debugpy", s_debug_error);
}

void test_debugpy_listens_at_a_port(void)
{
    debug_ready();
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_debug_port);
}

void test_other_code_is_named_as_the_kernel_names_it(void)
{
    debug_ready();
    TEST_ASSERT_FALSE(s_other_code_named_by_file);
}

void test_the_files_code_is_named_by_the_file(void)
{
    debug_ready();
    CLI_TEST_ASSERT_CONTAINS("jupyter_debug_cell", s_debug_named);
    CLI_TEST_ASSERT_CONTAINS("cell.py", s_debug_named);
}

void test_only_the_next_run_is_named_by_the_file(void)
{
    debug_ready();
    TEST_ASSERT_FALSE(s_later_run_named_by_file);
}

void test_debugpy_listens_at_the_same_port_again(void)
{
    debug_ready();
    TEST_ASSERT_TRUE_MESSAGE(s_debug_prepared_again, s_debug_error);
    TEST_ASSERT_EQUAL_UINT(s_debug_port, s_debug_port_again);
}

// ---- the case's own specs ----

// the spec `text` of `size` bytes written as the kernel `name` of the data folder `data`
static void spec_sized(const char *data, const char *name, const char *text, unsigned long long size)
{
    char folder[CLI_PATH_MAX_LEN];
    char relative[CLI_PATH_MAX_LEN];
    char file[CLI_PATH_MAX_LEN];
    VerbaLinea line = {relative, sizeof(relative), 0ULL};
    mmgr_line_put(&line, "kernels/");
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = data, .relative = relative, .joined = folder);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    if (text != NULL)
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "kernel.json", .joined = file);
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = file,
                                    .bytes = text, .size = size));
    }
}

static void spec_written(const char *data, const char *name, const char *text)
{
    spec_sized(data, name, text, (text != NULL) ? CLI_UNITY_LENGTH(text) : 0ULL);
}

// a spec whose member `member` holds `count` items made of `item`, each with its place written in
static void spec_of_many(const char *data, const char *name, const char *head, unsigned int count, const char *item,
                         const char *tail)
{
    static char s_text[1u << 14u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, head);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&line, (at > 0u) ? ",\"" : "\"");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, item);
    }
    mmgr_line_put(&line, tail);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    spec_written(data, name, s_text);
}

// The case's own machine: two data folders and three Pythons. Of the specs of the first folder, `a` and `m` read
// whole, and each other one fails in its own way. The second folder's `a` comes after the first's, and the listing
// leaves it out
static void machine_made(void)
{
    s_own = 1;
    cli_unity_folder("jupyter_specs_one", s_data[0]);
    cli_unity_folder("jupyter_specs_two", s_data[1]);
    s_data_count = 2u;
    s_pythons[0] = "/py/b";
    s_pythons[1] = "/py/a";
    s_pythons[2] = "/py/c";
    s_python_count = 3u;
    s_has_environment = 1;
    const char *const one = s_data[0];
    spec_written(one, "a",
                 "{\"display_name\":\"A\",\"language\":\"python\",\"argv\":[\"/py/a\",\"-f\",\"{connection_file}\"],"
                 "\"env\":{\"Z\":\"1\",\"A\":\"2\",\"M\":\"3\"},\"install\":\"pip x\"}");
    spec_written(one, "b", "{\"display_name\":\"\xff\"}");
    spec_written(one, "c", "[1]");
    spec_written(one, "d", "{\"language\":\"x\",\"argv\":[]}");
    spec_written(one, "e", "{\"display_name\":\"E\",\"language\":1,\"argv\":[]}");
    spec_written(one, "f", "{\"display_name\":\"F\",\"language\":\"x\",\"argv\":{}}");
    spec_written(one, "g", "{\"display_name\":\"G\",\"language\":\"x\",\"argv\":[1]}");
    spec_of_many(one, "h", "{\"display_name\":\"H\",\"language\":\"x\",\"argv\":[", CLI_KERNEL_WORDS + 1u, "\"", "]}");
    spec_written(one, "i", "{\"display_name\":\"I\",\"language\":\"x\",\"argv\":[],\"env\":\"x\"}");
    spec_written(one, "j", "{\"display_name\":\"J\",\"language\":\"x\",\"argv\":[],\"env\":{\"K\":1}}");
    spec_of_many(one, "k", "{\"display_name\":\"K\",\"language\":\"x\",\"argv\":[],\"env\":{", CLI_KERNEL_SETTINGS + 1u,
                 "\":\"v\"", "}}");
    spec_written(one, "l", "{\"display_name\":\"L\",\"language\":\"x\",\"argv\":[],\"install\":5}");
    spec_written(one, "m", "{\"display_name\":\"M\",\"language\":\"x\",\"argv\":[],\"install\":null}");
    spec_written(one, "n", "{\"display_name\":\"a\\u0000b\",\"language\":\"x\",\"argv\":[]}");
    spec_written(one, "o", NULL);
    // a display name past the room of a spec's texts
    static char s_large[CLI_KERNEL_TEXT + 128u];
    VerbaLinea line = {s_large, sizeof(s_large), 0ULL};
    mmgr_line_put(&line, "{\"display_name\":\"");
    for (unsigned int at = 0u; at < CLI_KERNEL_TEXT; at += 1u)
    {
        mmgr_line_ch(&line, 'p');
    }
    mmgr_line_put(&line, "\",\"language\":\"x\",\"argv\":[]}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    spec_written(one, "p", s_large);
    spec_written(s_data[1], "a", "{\"display_name\":\"A2\",\"language\":\"x\",\"argv\":[]}");
}

// the specs listed, written into s_listed
static char s_listed[1u << 16u];

static void specs_listed(void)
{
    VerbaLinea out = {s_listed, sizeof(s_listed), 0ULL};
    EMBED_CALL(cli_jupyter_out.specs_write, CliJupyterOutCfg, .out = &out);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&out));
}

void test_the_specs_that_read_whole_are_listed_and_then_the_pythons_that_none_runs(void)
{
    machine_made();
    specs_listed();
    // the settings in their names' order, and the install a spec names
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"a\",\"display_name\":\"A\"", s_listed);
    CLI_TEST_ASSERT_CONTAINS("\"interrupt_mode\":\"\",\"env\":{\"A\":\"2\",\"M\":\"3\",\"Z\":\"1\"}", s_listed);
    CLI_TEST_ASSERT_CONTAINS("\"install\":\"pip x\"", s_listed);
    CLI_TEST_ASSERT_CONTAINS(",{\"name\":\"m\",", s_listed);
    // the tree's Python first, and a Python with no ipykernel says how to install it
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"python3-tree\"", s_listed);
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"python3-3\"", s_listed);
    CLI_TEST_ASSERT_CONTAINS("\"install\":\"\\\"/py/c\\\" -m pip install ipykernel\"", s_listed);
    unsigned int names = 0u;
    for (const char *at = s_listed;
         (at = cellul.find(&(CatenaFinitaCfg){
              .src = at, .cap = CLI_POOL_BYTES, .other = "{\"name\":", .other_cap = CLI_POOL_BYTES})) != NULL;
         at += 1)
    {
        names += 1u;
    }
    TEST_ASSERT_EQUAL_UINT_MESSAGE(4u, names, s_listed);
}

void test_a_spec_found_by_name_ends_the_walk(void)
{
    machine_made();
    static CliKernelSpec s_found;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_name.spec_by_name, CliJupyterNameCfg, .name = "m", .spec = &s_found));
    TEST_ASSERT_EQUAL_STRING("M", s_found.text + s_found.display_name);
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_jupyter_name.spec_by_name, CliJupyterNameCfg, .name = "python3-3", .spec = &s_found));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_jupyter_name.spec_by_name, CliJupyterNameCfg, .name = "none", .spec = &s_found));
}

void test_the_names_past_an_entrys_room_or_the_entries_count_are_left_out(void)
{
    machine_made();
    s_names_added = 1;
    specs_listed();
    CLI_TEST_ASSERT_CONTAINS("\"name\":\"a\",\"display_name\":\"A\"", s_listed);
}

void test_with_no_cell_for_the_listing_no_spec_is_listed(void)
{
    machine_made();
    s_refused = 1u;
    specs_listed();
    TEST_ASSERT_EQUAL_STRING("[]", s_listed);
}

// the spec `text` read as the kernel `x`: 1 where it reads whole
static int spec_reads(const char *text)
{
    static CliKernelListing s_listing;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &s_listing.json,
               .node_json_node_pointer = s_listing.nodes, .nodes_max = CLI_KERNEL_SPEC_NODES,
               .text_out = s_listing.text, .text_max = CLI_KERNEL_SPEC_TEXT);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea unread = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = &s_listing.json,
                   .text = text, .size = CLI_UNITY_LENGTH(text), .tokens = s_listing.tokens,
                   .tokens_max = CLI_KERNEL_SPEC_NODES, .err_msg = &unread);
    TEST_ASSERT_NOT_EQUAL_UINT_MESSAGE(CLI_JSON_NONE, root, text);
    return EMBED_CALL(jupyter_spec_read, JupyterSpecsCtx, .listing = &s_listing, .root = root, .name = "x",
                      .folder = "/k/x");
}

void test_specs_past_the_listings_room_are_passed_on_and_not_recorded(void)
{
    s_own = 1;
    s_python_count = 0u;
    s_data_count = 1u;
    cli_unity_folder("jupyter_specs_many", s_data[0]);
    for (unsigned int at = 0u; at <= CLI_KERNEL_LISTING; at += 1u)
    {
        char name[16];
        VerbaLinea line = {name, sizeof(name), 0ULL};
        mmgr_line_put(&line, "s");
        mmgr_line_decimal(&line, at, 3u);
        (void)mmgr_line_finish(&line);
        spec_written(s_data[0], name, "{\"display_name\":\"S\",\"language\":\"x\",\"argv\":[]}");
    }
    static CliKernelSpec s_found;
    TEST_ASSERT_TRUE(EMBED_CALL(cli_jupyter_name.spec_by_name, CliJupyterNameCfg, .name = "s256", .spec = &s_found));
}

void test_a_spec_that_is_no_object_or_whose_interrupt_mode_or_folder_is_no_string_is_none(void)
{
    TEST_ASSERT_FALSE(spec_reads("[1]"));
    TEST_ASSERT_FALSE(spec_reads("{\"display_name\":\"Q\",\"language\":\"x\",\"interrupt_mode\":1,\"argv\":[]}"));
    TEST_ASSERT_FALSE(spec_reads("{\"display_name\":\"Q\",\"language\":\"x\",\"folder\":1,\"argv\":[]}"));
    TEST_ASSERT_TRUE(spec_reads("{\"display_name\":\"Q\",\"language\":\"x\",\"argv\":[]}"));
}

void test_a_text_at_no_place_is_empty_and_a_listing_with_no_room_still_closes(void)
{
    static CliKernelSpec s_none;
    TEST_ASSERT_EQUAL_STRING("", EMBED_CALL(cli_jupyter_spec_internal.kernel_text, CliJupyterSpecCtx, .spec = &s_none,
                                            .at = CLI_KERNEL_NONE));
    // an output with no room for its first bracket: the call writes each spec as the first
    machine_made();
    char none[1];
    VerbaLinea out = {none, 0ULL, 0ULL};
    EMBED_CALL(cli_jupyter_out.specs_write, CliJupyterOutCfg, .out = &out);
    TEST_ASSERT_FALSE(mmgr_line_ok(&out));
}
