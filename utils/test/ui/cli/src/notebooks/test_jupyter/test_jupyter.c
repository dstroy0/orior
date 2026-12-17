// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_jupyter.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/notebooks/jupyter.c
//
// A kernel starts with no process and no socket. Stand-ins take the start of its process, the check that it runs and
// the wait on it. They also take its sockets, its readers, its request of what it is, the system's parts and the clock.
// The connection file and its read are the tree's own, in a folder of the case. A process check of the case writes
// the ports a kernel bound
#include "ui/cli/src/notebooks/jupyter_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// The clock of the case: the time it gives, and how far each read of it moves it
static unsigned long long s_now;
static unsigned long long s_tick;

static unsigned long long clock_given(void)
{
    const unsigned long long now = s_now;
    s_now += s_tick;
    return now;
}

// The connects of the case in turn: y works, n fails once, and N fails from there on. An N also moves the clock past
// any start's time. Past the plan's end, each works
static const char *s_connect_plan;
static unsigned int s_connect_at;

static int connect_given(const CliZmtpSocketHostCfg *args)
{
    called(args->type);
    const char step = (s_connect_plan[s_connect_at] == '\0') ? 'y' : s_connect_plan[s_connect_at];
    s_connect_at += (step == 'N') ? 0u : ((s_connect_plan[s_connect_at] == '\0') ? 0u : 1u);
    if (step != 'y')
    {
        mmgr_line_put(args->err_msg, "refused");
        s_now += (step == 'N') ? (1ULL << 32u) : 0ULL;
        return 0;
    }
    args->socket_out->handle = 1ULL;
    return 1;
}

// whether the kernel's process ended, at the first look, and its code
static int s_ended;

static int poll_given(const CliSpawnedCtx *args)
{
    *args->code = 3LL;
    return s_ended;
}

static void spawn_close_given(const CliSpawnedCtx *args)
{
    (void)args;
    called("closed");
}

// whether the start of the process works, and the words it got, each after a `|`. Then the connection file named,
// and whether the start removes it, so that the first look finds no file
static int s_spawns;
static int s_removes_connection;
static char s_words[4096];
static char s_connection[CLI_PATH_MAX_LEN];

static int spawn_given(const CliWordsErrMsgCtx *args)
{
    VerbaLinea line = {s_words, sizeof(s_words), 0ULL};
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        mmgr_line_ch(&line, '|');
        mmgr_line_put(&line, args->words[at]);
        if (cellul.find(&(CatenaFinitaCfg){.src = args->words[at],
                                           .cap = CLI_UNITY_LENGTH(args->words[at]),
                                           .other = "orior-kernel-",
                                           .other_cap = sizeof("orior-kernel-")}) != NULL)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_connection, .src = args->words[at], .cap = CLI_PATH_MAX_LEN});
        }
    }
    (void)mmgr_line_finish(&line);
    if (s_removes_connection)
    {
        (void)platform_file_removed(s_connection);
    }
    if (!s_spawns)
    {
        mmgr_line_put(args->err_msg, "no such program");
        return 0;
    }
    args->spawned->id = 4242ULL;
    return 1;
}

// whether the process runs, and the ports it writes at a look: none, all five, or one of 0 among them
static int s_running;
static int s_writes_ports;
static const char *s_ports_text;

static int running_given(const CliPidCtx *args)
{
    (void)args;
    if (s_writes_ports && (s_connection[0] != '\0'))
    {
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = s_connection,
                         .bytes = s_ports_text, .size = CLI_UNITY_LENGTH(s_ports_text));
    }
    return s_running;
}

static int ended_within_given(PlatformProgram *program, unsigned long long microseconds)
{
    (void)program;
    (void)microseconds;
    return 0;
}

// the kernel's readers: each started, and whether they hold the kernel past its let-go. Then the wait on them ends
// them where the case says
static int s_readers_hold;
static int s_wait_ends_readers;

static void reader_start_given(const CliJupyterAtCtx *args)
{
    char at[4] = {'r', (char)('0' + args->at), '\0', '\0'};
    called(at);
    EMBED_ATOMIC_STORE(&args->kernel->read_state, s_readers_hold ? 1u : 0u);
}

static void kernel_end_given(const CliJupyterAtCtx *args)
{
    (void)args;
    called("end");
}

static void forgotten_given(const CliJupyterAtCtx *args)
{
    (void)args;
    called("forgotten");
}

static void socket_end_given(const CliSockCtx *args)
{
    (void)args;
}

static void socket_close_given(const CliErrMsgCtx *args)
{
    (void)args;
}

static unsigned int wake_read_given(const CliWakeCtx *args)
{
    (void)args;
    return 0u;
}

// a wait on the readers: they end where the case says, else the clock moves past the wait
static CliKernel *s_waited;

static int wake_waited_given(const CliWakeCtx *args)
{
    if (s_wait_ends_readers && (s_waited != NULL))
    {
        EMBED_ATOMIC_STORE(&s_waited->read_state, 0u);
    }
    else
    {
        s_now += args->milliseconds_u64;
    }
    return 1;
}

// the request of what the kernel is: the answers that fail before one that works, ~0 for none that works
static unsigned int s_requests_failing;

static int request_given(const CliJupyterErrMsgCfg *args)
{
    s_waited = args->kernel;
    if (s_requests_failing == 0u)
    {
        return 1;
    }
    s_requests_failing -= (s_requests_failing != 0xffffffffu) ? 1u : 0u;
    s_now += 1000ULL;
    return 0;
}

// the system's parts: a code written as its status, the Python of a prefix, and the setting of the interrupt
static void status_given(const CliJupyterSystemCtx *args)
{
    mmgr_line_put(args->err_msg, "exit code ");
    mmgr_line_decimal(args->err_msg, (unsigned long long)args->code, 1u);
}

static const char *env_python_given(void)
{
    return "bin/python3";
}

static unsigned int interrupt_given(const CliJupyterSystemCtx *args)
{
    return args->count;
}

// the folder of temporary files: the case's own, or one that does not exist
static char s_temporary[CLI_PATH_MAX_LEN];

static void temp_folder_given(const CliFolderCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder_out, .src = s_temporary, .cap = CLI_PATH_MAX_LEN});
}

static void run_path_given(const CliToolchainsCountPathCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "/usr/bin", .cap = args->size});
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes. A size of 0 refuses none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

static const CliZmtpSocketHostNs s_test_connect = {.connect = connect_given};
static const CliSpawnedNs s_test_spawned = {.spawn_poll = poll_given, .spawn_close = spawn_close_given};
static const CliWordsErrMsgNs s_test_spawn = {.spawn = spawn_given};
static const CliPidNs s_test_pid = {.process_running = running_given};
static const CliJupyterAtNs s_test_at = {
    .kernel_reader_start = reader_start_given, .kernel_end = kernel_end_given, .kernel_forgotten = forgotten_given};
static const CliSockNs s_test_sock = {.socket_end = socket_end_given};
static const CliErrMsgNs s_test_close = {.socket_close = socket_close_given};
static const CliWakeNs s_test_wake = {.wake_read = wake_read_given, .wake_wait_seen_for = wake_waited_given};
static const CliJupyterErrMsgNs s_test_request = {.request = request_given};
static const CliJupyterSystemNs s_test_system = {
    .status = status_given, .env_python = env_python_given, .interrupt_setting = interrupt_given};
static const CliFolderNs s_test_folder = {.temp_folder = temp_folder_given};
static const CliToolchainsCountPathNs s_test_path = {.run_path = run_path_given};

// the source compiled here, with the test's process, sockets, readers, request, system, clock and guard
#define g_platform_guard s_test_guard
#define cli_zmtp_socket_host s_test_connect
#define cli_spawned_internal s_test_spawned
#define cli_words_err_msg_internal s_test_spawn
#define cli_pid_internal s_test_pid
#define cli_jupyter_at_internal s_test_at
#define cli_sock_internal s_test_sock
#define cli_err_msg_internal s_test_close
#define cli_wake_internal s_test_wake
#define cli_jupyter_err_msg s_test_request
#define cli_jupyter_system s_test_system
#define cli_folder_internal s_test_folder
#define cli_toolchains_count_path s_test_path
#define cli_clock_milliseconds clock_given
#define platform_program_ended_within ended_within_given
#include "ui/cli/src/notebooks/jupyter.c"
#undef g_platform_guard
#undef cli_zmtp_socket_host
#undef cli_spawned_internal
#undef cli_words_err_msg_internal
#undef cli_pid_internal
#undef cli_jupyter_at_internal
#undef cli_sock_internal
#undef cli_err_msg_internal
#undef cli_wake_internal
#undef cli_jupyter_err_msg
#undef cli_jupyter_system
#undef cli_folder_internal
#undef cli_toolchains_count_path
#undef cli_clock_milliseconds
#undef platform_program_ended_within

// ---- the fixture ----

// a spec of the case, and the folder it lies in
static CliKernelSpec s_spec;
static char s_spec_folder[CLI_PATH_MAX_LEN];
static char s_why[1024];
static VerbaLinea s_err;

// `text` put after the spec's texts: its place
static unsigned int spec_text(const char *text)
{
    const unsigned int at = s_spec.used;
    const unsigned long long size = CLI_UNITY_LENGTH(text) + 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = s_spec.text + at, .src = text, .bytes = size});
    // a spec's texts are far below what an unsigned int counts
    s_spec.used += (unsigned int)size;
    return at;
}

// a spec of the name `name`, its words the `count` at `words`, read from the folder `folder`
static void spec_made(const char *name, const char *const *words, unsigned int count, const char *folder)
{
    memor.set(&(MemoriaCfg){.dst = &s_spec, .val = 0, .bytes = sizeof(s_spec)});
    s_spec.name = spec_text(name);
    s_spec.display_name = spec_text("Python 3");
    s_spec.language = spec_text("python");
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        s_spec.argv[at] = spec_text(words[at]);
    }
    s_spec.argv_count = count;
    s_spec.env_name[0] = spec_text("ANSWER");
    s_spec.env_value[0] = spec_text("42");
    s_spec.env_count = 1u;
    s_spec.folder = spec_text(folder);
    s_spec.install = CLI_KERNEL_NONE;
}

// the kernel of the spec started: the kernel, or NULL with why in s_why
static CliKernel *started(void)
{
    s_err = (VerbaLinea){s_why, sizeof(s_why), 0ULL};
    CliKernel *const kernel = cli_jupyter_start(&(CliJupyterSpecCfg){
        .spec_read = &s_spec, .folder = s_spec_folder, .recv = NULL, .context = NULL, .err_msg = &s_err});
    (void)mmgr_line_finish(&s_err);
    return kernel;
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    // find takes the needle's length from other_cap. With no other_cap, the needle is empty and matches at once
    return cellul.find(&(CatenaFinitaCfg){
               .src = text, .cap = CLI_UNITY_LENGTH(text), .other = part, .other_cap = CLI_POOL_BYTES}) != NULL;
}

static const char s_all_ports[] =
    "{\"shell_port\":5001,\"iopub_port\":5002,\"stdin_port\":5003,\"control_port\":5004,\"hb_port\":5005}";

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_calls[0] = '\0';
    s_words[0] = '\0';
    s_connection[0] = '\0';
    s_now = 1000ULL;
    s_tick = 0ULL;
    s_connect_plan = "";
    s_connect_at = 0u;
    s_ended = 0;
    s_spawns = 1;
    s_removes_connection = 0;
    s_running = 1;
    s_writes_ports = 1;
    s_ports_text = s_all_ports;
    s_readers_hold = 0;
    s_wait_ends_readers = 0;
    s_waited = NULL;
    s_requests_failing = 0u;
    cli_unity_folder("jupyter_temporary", s_temporary);
    cli_unity_folder("jupyter_spec", s_spec_folder);
    const char *const words[3] = {"ipykernel", "-f", "{connection_file}"};
    spec_made("python3", words, 3u, s_spec_folder);
}

void tearDown(void)
{
}

// the kernel let go with its last reference, its readers ended
static void kernel_freed(CliKernel *kernel)
{
    EMBED_ATOMIC_STORE(&kernel->read_state, 0u);
    cli_jupyter_free(&(CliJupyterErrMsgKernelFileCfg){.kernel = kernel});
}

// ---- a start ----

void test_a_kernel_starts_its_process_reads_its_ports_and_connects_its_sockets(void)
{
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_EQUAL_STRING("Python 3", cli_jupyter_display_name(&(CliJupyterCfg){.kernel_read = kernel}));
    // the words, the connection file named in them, and the readers of the log and of the three sockets
    TEST_ASSERT_TRUE(holds(s_words, "|ipykernel|-f|"));
    TEST_ASSERT_TRUE(holds(s_words, "orior-kernel-"));
    TEST_ASSERT_EQUAL_STRING(" r3 r4 DEALER DEALER SUB r0 r1 r2", s_calls);
    TEST_ASSERT_EQUAL_UINT(16u, (unsigned int)CLI_UNITY_LENGTH(kernel->session));
    // a reference more and its release leave the kernel running; the last lets it go
    cli_jupyter_ref(&(CliJupyterErrMsgKernelFileCfg){.kernel = kernel});
    cli_jupyter_free(&(CliJupyterErrMsgKernelFileCfg){.kernel = kernel});
    TEST_ASSERT_TRUE(kernel->reserved);
    kernel_freed(kernel);
    TEST_ASSERT_FALSE(kernel->reserved);
    TEST_ASSERT_TRUE(holds(s_calls, " end forgotten closed"));
}

void test_a_spec_that_lacks_ipykernel_names_the_line_that_installs_it(void)
{
    s_spec.install = spec_text("pip install ipykernel");
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("Python 3 does not have ipykernel. Install it with: pip install ipykernel", s_why);
}

void test_a_fifth_kernel_finds_no_place(void)
{
    CliKernel *kernels[CLI_KERNELS_MAX];
    for (unsigned int at = 0u; at < CLI_KERNELS_MAX; at += 1u)
    {
        kernels[at] = started();
        TEST_ASSERT_NOT_NULL_MESSAGE(kernels[at], s_why);
    }
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("no more kernels are run at once", s_why);
    for (unsigned int at = 0u; at < CLI_KERNELS_MAX; at += 1u)
    {
        kernel_freed(kernels[at]);
    }
}

// ---- the process ----

void test_a_process_that_does_not_start_lets_the_place_go(void)
{
    s_spawns = 0;
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("no such program", s_why);
    TEST_ASSERT_EQUAL_STRING(" forgotten", s_calls);
}

void test_a_spec_with_no_words_has_no_program(void)
{
    spec_made("python3", NULL, 0u, s_spec_folder);
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("the kernel spec has no program", s_why);
}

void test_a_connection_file_that_cannot_be_written_names_itself(void)
{
    // a folder of temporary files that does not exist
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_temporary, .src = "/nonexistent/orior/jupyter", .cap = CLI_PATH_MAX_LEN});
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_TRUE(holds(s_why, "/nonexistent/orior/jupyter/orior-kernel-"));
    TEST_ASSERT_TRUE(holds(s_why, ": cannot write it"));
}

void test_a_kernel_name_past_the_connection_files_room_cannot_be_written(void)
{
    static char s_name[1100];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = sizeof(s_name) - 1u});
    const char *const words[1] = {"ipykernel"};
    spec_made(s_name, words, 1u, s_spec_folder);
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_TRUE(holds(s_why, ": cannot write it"));
}

void test_a_refused_cell_of_the_start_starts_nothing(void)
{
    s_refused_size = sizeof(CliJupyterProcessStartCell);
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("", s_words);
}

void test_python_runs_as_the_python_of_its_specs_prefix(void)
{
    // a spec at <prefix>/share/jupyter/kernels/python3, with the prefix's own Python
    char prefix[CLI_PATH_MAX_LEN];
    char folder[CLI_PATH_MAX_LEN];
    char python[CLI_PATH_MAX_LEN];
    cli_unity_folder("jupyter_prefix", prefix);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = prefix, .relative = "share/jupyter/kernels/python3",
               .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    cli_unity_folder("jupyter_prefix/bin", python);
    cli_unity_file(python, "python3", "");
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = prefix, .relative = "bin/python3", .joined = python);
    const char *const words[4] = {"python3.12", "{resource_dir}", "-f", "{connection_file}"};
    spec_made("python3", words, 4u, folder);
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_TRUE(holds(s_words, python));
    TEST_ASSERT_TRUE(holds(s_words, folder));
    kernel_freed(kernel);
}

void test_python_stays_as_written_with_no_prefix_or_no_python_in_it(void)
{
    // a spec folder with too few folders above it, a prefix with no Python, and a word past python's digits
    const char *const near_words[3] = {"python", "-f", "{connection_file}"};
    spec_made("python3", near_words, 3u, "/k");
    CliKernel *kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_TRUE(holds(s_words, "|python|-f|"));
    kernel_freed(kernel);
    spec_made("python3", near_words, 3u, s_spec_folder);
    kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_TRUE(holds(s_words, "|python|-f|"));
    kernel_freed(kernel);
    const char *const other_words[3] = {"pythonw", "-f", "{connection_file}"};
    spec_made("python3", other_words, 3u, s_spec_folder);
    kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_TRUE(holds(s_words, "|pythonw|-f|"));
    kernel_freed(kernel);
}

// ---- the ports ----

void test_a_kernel_that_ends_before_it_writes_its_ports_says_so(void)
{
    s_writes_ports = 0;
    s_running = 0;
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("the kernel ended before it wrote the ports it bound", s_why);
}

void test_a_kernel_that_writes_no_ports_in_time_says_so(void)
{
    // a port of 0 is no port, nor is one past 65535. The second look reads them, and the clock passes the start's
    // time at the third
    s_ports_text = "{\"shell_port\":5001,\"iopub_port\":0,\"stdin_port\":5003,\"control_port\":5004,\"hb_port\":70000}";
    s_tick = 25000ULL;
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("the kernel wrote no ports it bound to its connection file in time", s_why);
}

void test_a_connection_file_unread_at_a_look_is_looked_at_again(void)
{
    // the first look finds no file, and the process check writes the ports for the next look
    s_removes_connection = 1;
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    kernel_freed(kernel);
}

// ---- the sockets ----

void test_each_socket_that_does_not_open_says_which(void)
{
    static const char *const s_plans[3] = {"N", "yN", "yyN"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_connect_plan = s_plans[at];
        s_connect_at = 0u;
        s_now = 1000ULL;
        TEST_ASSERT_NULL(started());
        TEST_ASSERT_TRUE(holds(s_why, (at == 2u) ? "the kernel's SUB socket did not open: refused"
                                                 : "the kernel's DEALER socket did not open: refused"));
    }
}

void test_a_kernel_that_exits_while_its_sockets_open_names_its_status(void)
{
    s_connect_plan = "N";
    s_ended = 1;
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("The kernel exited during startup (exit code 3)", s_why);
}

void test_a_socket_is_tried_again_until_it_opens(void)
{
    // the first try fails while the process runs, and the next opens
    s_connect_plan = "n";
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    TEST_ASSERT_TRUE(holds(s_calls, " DEALER DEALER DEALER SUB"));
    kernel_freed(kernel);
}

// ---- the answer that the kernel is ready ----

void test_a_kernel_that_answers_after_a_failed_request_is_ready(void)
{
    s_requests_failing = 1u;
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    kernel_freed(kernel);
}

void test_a_kernel_that_never_answers_is_let_go(void)
{
    s_requests_failing = 0xffffffffu;
    s_tick = 0ULL;
    TEST_ASSERT_NULL(started());
    TEST_ASSERT_EQUAL_STRING("the kernel did not answer that it is ready", s_why);
}

// ---- the let-go ----

void test_a_let_go_waits_for_its_readers_and_gives_the_place_back_once_they_end(void)
{
    s_readers_hold = 1;
    s_wait_ends_readers = 1;
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    s_waited = kernel;
    cli_jupyter_free(&(CliJupyterErrMsgKernelFileCfg){.kernel = kernel});
    TEST_ASSERT_FALSE(kernel->reserved);
}

void test_a_reader_that_does_not_end_keeps_the_place(void)
{
    s_readers_hold = 1;
    CliKernel *const kernel = started();
    TEST_ASSERT_NOT_NULL_MESSAGE(kernel, s_why);
    s_calls[0] = '\0';
    cli_jupyter_free(&(CliJupyterErrMsgKernelFileCfg){.kernel = kernel});
    TEST_ASSERT_TRUE(kernel->reserved);
    TEST_ASSERT_EQUAL_STRING(" end forgotten", s_calls);
    // the reader ends later, and the place goes back with a let-go of its own
    kernel->refs = 1u;
    kernel_freed(kernel);
    TEST_ASSERT_FALSE(kernel->reserved);
}
