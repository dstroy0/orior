// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_servers_start.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/servers/servers_start.c
//
// Its cases come from the first suite test_servers.
//
// test_servers.c: the projects a server is sent are found to six folders down, in order; a check stopped releases its
// files waiting and reports it is done; clangd serves C and names CUDA files as CUDA; the box of rust's server reads
// cargo's folder, runs rustup's and names the setting of its builds' folder; rust-analyzer and pyright find a type
// error in their boxes, which needs the folders of their toolchains; a hover reads as Markdown in each
// shape; a workspace edit reads in either shape; edits are written by UTF-16 columns and preserve line ends; a
// signature names each parameter by its span; a server requesting settings is sent its defaults; a file the check
// releases stores its diagnostics and wakes its checker; a file names another in its includes and imports only; a
// report of an attribute names it and its class; a completion is named by what it inserts; and the check slices a file
// a view's height at a time
#include "embed_atomic.h"
#include "ui/cli/src/builds/compile_db.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/job_ring.h"
#include "ui/cli/src/machine/overseer.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the servers' references, their lives, their launch and the files they open.
// They also take the manifest, the compile database, the overseer and the wait for a launch. Where s_stand is 0, each
// calls the tree's own, and the first suite's cases run as they did

// whether the stand-ins answer
static int s_stand;
// the manifest's text where the case gives one
static const char *s_manifest;
// whether a server lives, whether the database changed, and the complaint of a server that ended
static int s_alive;
static int s_refreshed;
static const char *s_complaint;
// the server that a launch gives, NULL where it fails
static CliLsp *s_launched;
// a server put in a place as the next look at its life reads it, or the place freed, where the case asks
static CliLsp *s_swapped_in;
static int s_freed;
// a place that a launch holds, given back as the start waits on it, where the case asks
static unsigned int s_unstarted;
// the calls counted: references taken and given back, stops, stops for later, reports, opens and waits
static unsigned int s_refs;
static unsigned int s_unrefs;
static unsigned int s_stops;
static unsigned int s_stops_later;
static unsigned int s_reports;
static unsigned int s_opens;
static unsigned int s_waits;
// the last file opened again, and its language id
static char s_opened[CLI_PATH_MAX_LEN];
static char s_opened_id[CLI_NAME_MAX_LEN];

static void ref_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_ref(args);
        return;
    }
    s_refs += 1u;
}

static void unref_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_unref(args);
        return;
    }
    s_unrefs += 1u;
}

static void stop_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_stop(args);
        return;
    }
    s_stops += 1u;
}

// The server's life. Where the case asks, the server in the place of the first changes first, as another start would
// change it
static int alive_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        return cli_lsp_alive(args);
    }
    if (s_swapped_in != NULL)
    {
        g_cli_servers.running[0].lsp = s_swapped_in;
        s_swapped_in = NULL;
        s_alive = 1;
        return 0;
    }
    if (s_freed)
    {
        g_cli_servers.running[0].used = 0;
        s_freed = 0;
        return 0;
    }
    return s_alive;
}

// a path past a path's room
static char s_long_path[CLI_PATH_MAX_LEN + 16u];

// The server's open files: one put twice, which leaves its first entry unused, another, and one whose path passes a
// path's room
static void open_each_given(const CliLspContextCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_open_each(args);
        return;
    }
    args->each(
        &(CliEachPathTextLengthCfg){.context = args->context, .path = "kept.cu", .text = "int x;", .length = 6u});
    args->each(
        &(CliEachPathTextLengthCfg){.context = args->context, .path = "kept.cu", .text = "int y;", .length = 6u});
    args->each(&(CliEachPathTextLengthCfg){.context = args->context, .path = "kept.zz", .text = "y", .length = 1u});
    args->each(&(CliEachPathTextLengthCfg){.context = args->context, .path = s_long_path, .text = "z", .length = 1u});
}

// whether a server holds a file
static int s_has;

static int has_given(const CliLspPathOutCfg *args)
{
    if (!s_stand)
    {
        return cli_lsp_has(args);
    }
    return s_has;
}

static const CliLspContextNs s_test_lsp = {.ref = ref_given,
                                           .unref = unref_given,
                                           .alive = alive_given,
                                           .stop = stop_given,
                                           .kill = cli_lsp_kill,
                                           .open_each = open_each_given};

static void complaint_given(const CliLspPathOutCfg *args)
{
    if (!s_stand)
    {
        cli_lsp_complaint(args);
        return;
    }
    mmgr_line_put(args->out, (s_complaint != NULL) ? s_complaint : "");
}

static const CliLspPathOutNs s_test_path_out = {
    .complaint = complaint_given, .version = cli_lsp_version, .has = has_given, .text = cli_lsp_text};

static int open_given(const CliLspErrMsgTextCfg *args)
{
    if (!s_stand)
    {
        return cli_lsp_open(args);
    }
    s_opens += 1u;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_opened, .src = args->path, .cap = sizeof(s_opened)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_opened_id, .src = args->language_id, .cap = sizeof(s_opened_id)});
    return 1;
}

static const CliLspErrMsgTextNs s_test_text = {
    .open = open_given, .change = cli_lsp_change, .read_again = cli_lsp_read_again, .close = cli_lsp_close};

static CliLsp *launch_given(const CliServersRootCtx *args)
{
    if (!s_stand)
    {
        return cli_servers_launch(args);
    }
    if (s_launched == NULL)
    {
        mmgr_line_put(args->err_msg, "it did not start");
    }
    return s_launched;
}

static const CliServersRootNsTable s_test_root = {.launch = launch_given};

static void stop_later_given(const CliServersPathLspCtx *args)
{
    if (!s_stand)
    {
        cli_servers_stop_later(args);
        return;
    }
    s_stops_later += 1u;
}

static const CliServersPathLspNs s_test_path_lsp = {.owner_get = cli_servers_owner_get,
                                                    .owner_start = cli_servers_owner_start,
                                                    .owner_answering = cli_servers_owner_answering,
                                                    .language_forgotten = cli_servers_language_forgotten,
                                                    .stop_later = stop_later_given,
                                                    .slice = cli_servers_slice,
                                                    .slice_close = cli_servers_slice_close,
                                                    .plugins_close = cli_servers_plugins_close,
                                                    .check_allocs = cli_servers_check_allocs};

static int refresh_given(const CliCompileDbRootDatabaseCfg *args)
{
    if (!s_stand)
    {
        return cli_compile_db_refresh(args);
    }
    return s_refreshed;
}

static const CliCompileDbRootDatabaseNs s_test_database = {.refresh = refresh_given};

static void report_given(const CliOverseerCfg *args)
{
    if (!s_stand)
    {
        cli_overseer_report(args);
        return;
    }
    s_reports += 1u;
}

static const CliOverseerNs s_test_overseer = {.report = report_given,
                                              .limits = cli_overseer_limits,
                                              .tick = cli_overseer_tick,
                                              .seen = cli_overseer_seen,
                                              .worst = cli_overseer_worst,
                                              .lit = cli_overseer_lit,
                                              .due_ms = cli_overseer_due_ms,
                                              .logged = cli_overseer_logged};

// the manifest: the case's text read as the tree reads toolchains.json, its "tools" given back
static unsigned int manifest_given(const CliToolchainsJsonNodesMoreCfg *args)
{
    if (!s_stand || (s_manifest == NULL))
    {
        return cli_toolchains_manifest(args);
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->json_out,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned long long size = CLI_UNITY_LENGTH(s_manifest);
    const unsigned int tokens_max =
        EMBED_CALL(cli_json_tree_text.json_tokens_count, CliJsonTreeTextCfg, .text = s_manifest, .size = size) + 1u;
    CfgJsonToken *const tokens = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)tokens_max * sizeof(CfgJsonToken), g_cli_toolchains_owner);
    TEST_ASSERT_NOT_NULL(tokens);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = args->json_out,
                                .nodes_max = tokens_max + 1u, .text_max = size + 1ULL,
                                .owner = g_cli_toolchains_owner));
    char why[256];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_tokens.json_read, CliJsonTreeTextSizeTokensCfg, .json = args->json_out,
                   .text = s_manifest, .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = &err_msg);
    g_platform_guard->buf_release(tokens, g_cli_toolchains_owner);
    TEST_ASSERT_NOT_EQUAL_UINT(CLI_JSON_NONE, root);
    return EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = args->json_out,
                      .object = root, .name = "tools");
}

static const CliToolchainsJsonNodesMoreNs s_test_manifest = {.manifest = manifest_given};

// the wait for a launch: where the case asks, the launch gives its place back as the start waits
static void wait_seen_given(const CliWakeCtx *args)
{
    if (!s_stand)
    {
        cli_wake_wait_seen(args);
        return;
    }
    s_waits += 1u;
    g_cli_servers.running[s_unstarted].starting = 0;
}

static const CliWakeNs s_test_wake = {.wake_all = cli_wake_all,
                                      .wake_read = cli_wake_read,
                                      .wake_wait_seen = wait_seen_given,
                                      .wake_wait_for = cli_wake_wait_for,
                                      .wake_wait_seen_for = cli_wake_wait_seen_for};

// the source compiled here, with the test's servers, manifest, database, overseer and wait
#define cli_lsp_context s_test_lsp
#define cli_lsp_path_out s_test_path_out
#define cli_lsp_err_msg_text s_test_text
#define cli_servers_root_internal s_test_root
#define cli_servers_path_lsp_internal s_test_path_lsp
#define cli_compile_db_root_database s_test_database
#define cli_overseer s_test_overseer
#define cli_toolchains_json_nodes_more s_test_manifest
#define cli_wake_internal s_test_wake
#include "ui/cli/src/servers/servers_start.c"
#undef cli_lsp_context
#undef cli_lsp_path_out
#undef cli_lsp_err_msg_text
#undef cli_servers_root_internal
#undef cli_servers_path_lsp_internal
#undef cli_compile_db_root_database
#undef cli_overseer
#undef cli_toolchains_json_nodes_more
#undef cli_wake_internal

static CliServerSpec s_spec;

static char s_events[16][4096];

static unsigned int s_event_count;

static CliServersSink s_sink;

static char s_passed_on[256];

static unsigned long long s_passed_on_at;

static unsigned int s_check_moves;

static unsigned long long s_check_done;

static unsigned long long s_check_total;

// an event received recorded as `event json`
static void event_recorded(const CliEachEventJsonSizeCfg *args)
{
    if (s_event_count < 16u)
    {
        VerbaLinea line = {s_events[s_event_count], sizeof(s_events[0]), 0ULL};
        mmgr_line_put(&line, args->event);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put_n(&line, args->json, args->size);
        (void)mmgr_line_finish(&line);
        s_event_count += 1u;
    }
}

// a file's diagnostics passed on, how many counted after those passed on before, a comma between
static void diagnostics_counted(const CliServerDiagnosticsCfg *args)
{
    VerbaLinea line = {s_passed_on, sizeof(s_passed_on), s_passed_on_at};
    mmgr_line_put(&line, (line.at > 0ULL) ? "," : "");
    mmgr_line_decimal(&line, args->count, 1u);
    s_passed_on_at = line.at;
    (void)mmgr_line_finish(&line);
}

// the progress of the tree's check, at its last move
static void check_counted(const CliServerCheckCfg *args)
{
    s_check_moves += 1u;
    s_check_done = args->done;
    s_check_total = args->total;
}

// the program of the server of `language`, empty where none serves it
static const char *server_program(const char *language)
{
    return EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = language,
                      .spec = &s_spec)
               ? s_spec.program
               : "";
}

void setUp(void)
{
    cli_unity_begun();
    s_sink = (CliServersSink){.emit = event_recorded, .diagnostics = diagnostics_counted, .check_moved = check_counted};
    s_event_count = 0u;
    s_check_moves = 0u;
}

void tearDown(void)
{
    // a case of the stand-ins leaves no server of its own in the servers' places
    if (s_stand)
    {
        memor.set(&(MemoriaCfg){.dst = g_cli_servers.running, .val = 0, .bytes = sizeof(g_cli_servers.running)});
        g_cli_servers.failed = 0u;
        g_cli_servers.restarted = 0u;
        g_cli_servers.root[0] = '\0';
        s_stand = 0;
        s_manifest = NULL;
    }
}

// The messages of the diagnostics that a server in its box passed on, each after the last, and their bytes
static char s_box_messages[1u << 14u];

static embed_atomic_usize s_box_messages_size;

// a file's diagnostics from a server in its box, their messages put after those before
static void box_diagnosed(const CliServerDiagnosticsCfg *args)
{
    const unsigned long long at = (unsigned long long)EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg,
                                                                 .word = &s_box_messages_size);
    VerbaLinea line = {s_box_messages, sizeof(s_box_messages), at};
    for (unsigned int item = 0u; item < args->count; item += 1u)
    {
        mmgr_line_put_n(&line, args->item[item].message, args->item[item].message_length);
        mmgr_line_ch(&line, '|');
    }
    if (mmgr_line_finish(&line) != 0ULL)
    {
        // the size, below the bound of s_box_messages, widened into the atomic word
        EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_box_messages_size,
                   .value = (embed_atomic_usize_value)line.at);
    }
}

// The real server of `language` launched in its box in the tree `name`, with the `count` files of `paths` and `texts`
// written there. The first file goes to the server open. 1 where a message of its diagnostics holds `wanted` within
// three minutes. The server reads the toolchain's own folders through its box to find that error
static int box_server_found(const char *language, const char *name, const char *const *paths, const char *const *texts,
                            unsigned int count, const char *language_id, const char *wanted)
{
    char root[CLI_PATH_MAX_LEN];
    char why[1024];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = language,
                                .spec = &s_spec));
    cli_unity_folder(name, root);
    char opened[CLI_PATH_MAX_LEN];
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        char path[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = paths[at], .joined = path);
        char *const slash =
            (char *)cellul.chr_last(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN, .byte = '/'});
        if ((slash != NULL) && (slash > path + CLI_UNITY_LENGTH(root)))
        {
            slash[0] = '\0';
            (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = path);
            slash[0] = '/';
        }
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                                    .bytes = texts[at], .size = CLI_UNITY_LENGTH(texts[at])));
        if (at == 0u)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = opened, .src = path, .cap = CLI_PATH_MAX_LEN});
        }
    }
    s_box_messages[0] = '\0';
    EMBED_CALL(embed_atomic_usize_table.store, EmbedAtomicUsizeStoreCfg, .word = &s_box_messages_size, .value = 0u);
    CliServersSink sink = {.diagnostics = box_diagnosed};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = sink.tree, .src = root, .cap = CLI_PATH_MAX_LEN});
    CliLsp *const server = EMBED_CALL(cli_servers_root_internal.launch, CliServersRootCtx, .root = root, .sink = &sink,
                                      .err_msg = &err_msg, .spec_read = &s_spec);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_NOT_NULL_MESSAGE(server, why);
    TEST_ASSERT_TRUE(EMBED_CALL(cli_lsp_err_msg_text.open, CliLspErrMsgTextCfg, .lsp = server, .path = opened,
                                .language_id = language_id, .text = texts[0], .length = CLI_UNITY_LENGTH(texts[0]),
                                .err_msg = &err_msg));
    const unsigned long long until = cli_clock_milliseconds() + 180000ULL;
    int found = 0;
    while (!found && (cli_clock_milliseconds() < until) &&
           EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = server))
    {
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 100u);
        const unsigned long long size = (unsigned long long)EMBED_CALL(
            embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg, .word = &s_box_messages_size);
        found = cellul.find(&(CatenaFinitaCfg){
                    .src = s_box_messages, .cap = size, .other = wanted, .other_cap = CLI_POOL_BYTES}) != NULL;
    }
    // the failure names whether the server still ran, the messages that it sent, and the last line of its errors
    static char s_failure[sizeof(s_box_messages) + CLI_LSP_COMPLAINT + 64u];
    VerbaLinea failure = {s_failure, sizeof(s_failure), 0ULL};
    mmgr_line_put(&failure, EMBED_CALL(cli_lsp_context.alive, CliLspContextCfg, .lsp = server) ? "still ran; messages: "
                                                                                               : "ended; messages: ");
    mmgr_line_put_n(&failure, s_box_messages,
                    (unsigned long long)EMBED_CALL(embed_atomic_usize_table.load, EmbedAtomicUsizeLoadCfg,
                                                   .word = &s_box_messages_size));
    mmgr_line_put(&failure, "; errors: ");
    EMBED_CALL(cli_lsp_path_out.complaint, CliLspPathOutCfg, .lsp = server, .out = &failure);
    (void)mmgr_line_finish(&failure);
    EMBED_CALL(cli_lsp_context.stop, CliLspContextCfg, .lsp = server);
    EMBED_CALL(cli_lsp_context.unref, CliLspContextCfg, .lsp = server);
    TEST_ASSERT_TRUE_MESSAGE(found, s_failure);
    return found;
}

// the jobs passed over: how many ran with their bytes, how many ran with none, and each value's count of runs
#define JOBS_THREADS 4u

#define JOBS_EACH 64u

static embed_atomic_u32 s_jobs_run;

static embed_atomic_u32 s_jobs_empty;

static embed_atomic_u32 s_jobs_refused;

static embed_atomic_u32 s_jobs_value[JOBS_THREADS * JOBS_EACH];

static CliThread s_jobs_thread[JOBS_THREADS];

static unsigned int s_jobs_first[JOBS_THREADS];

// a job: its value counted, or the run counted as empty where the bytes are gone
static void jobs_counted(const CliServersJobCfg *args)
{
    if ((args->job == NULL) || (args->size != sizeof(unsigned int)))
    {
        (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_jobs_empty, 1u);
        return;
    }
    const unsigned int value = *(const unsigned int *)args->job;
    (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_jobs_value[value], 1u);
    (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_jobs_run, 1u);
}

// a thread that passes JOBS_EACH jobs over, each a value of its own, and counts the hand-overs refused. The four
// threads hand as many jobs as the ring holds: a ring full answers a hand-over with a refusal until the runner takes
// one. The hand-over goes again after a yield, and counts as refused only where ten seconds pass without room
static void jobs_passed(void *context)
{
    const unsigned int first = *(const unsigned int *)context;
    for (unsigned int at = 0u; at < JOBS_EACH; at += 1u)
    {
        unsigned int value = first + at;
        const unsigned long long until = cli_clock_milliseconds() + 10000ULL;
        int passed = 0;
        while (!passed && (cli_clock_milliseconds() < until))
        {
            passed = EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = jobs_counted, .job = &value,
                                .size = sizeof(value));
            if (!passed)
            {
                platform_thread_yield();
            }
        }
        if (!passed)
        {
            (void)EMBED_CALL(embed_atomic_u32_fetch_add, EmbedAtomicU32FetchAddCfg, &s_jobs_refused, 1u);
        }
    }
}

void test_clangd_serves_c(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = "c", .spec = &s_spec));
    TEST_ASSERT_EQUAL_STRING("llvm", s_spec.tool);
    TEST_ASSERT_EQUAL_STRING("clangd", s_spec.program);
}

void test_clangd_names_cuda_files_as_cuda(void)
{
    int cuda = 0;
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = "c", .spec = &s_spec));
    for (unsigned int at = 0u; at < s_spec.ids; at += 1u)
    {
        cuda = cuda ||
               (cellul.eq(&(CatenaFinitaCfg){.src = s_spec.id_extension[at], .other = "cu", .cap = CLI_POOL_BYTES}) &&
                cellul.eq(&(CatenaFinitaCfg){.src = s_spec.id_name[at], .other = "cuda-cpp", .cap = CLI_POOL_BYTES}));
    }
    TEST_ASSERT_TRUE(cuda);
}

void test_rusts_server_box_reads_cargo_runs_rustup_and_builds_in_its_own_folder(void)
{
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = "rust", .spec = &s_spec));
    TEST_ASSERT_TRUE(s_spec.box_whole);
    TEST_ASSERT_EQUAL_STRING("CARGO_TARGET_DIR", s_spec.build_setting);
    // a folder of the box is there only where the machine has it
    TEST_ASSERT_LESS_OR_EQUAL_UINT(1u, s_spec.box_reads);
    TEST_ASSERT_LESS_OR_EQUAL_UINT(1u, s_spec.box_runs);
    TEST_ASSERT_EQUAL_UINT(0u, s_spec.box_writes);
    TEST_ASSERT_TRUE(
        (s_spec.box_reads == 0u) ||
        (cellul.find(&(CatenaFinitaCfg){
             .src = s_spec.box_read[0], .cap = CLI_PATH_MAX_LEN, .other = ".cargo", .other_cap = CLI_POOL_BYTES}) !=
         NULL));
    TEST_ASSERT_TRUE((s_spec.box_runs == 0u) || (cellul.find(&(CatenaFinitaCfg){.src = s_spec.box_run[0],
                                                                                .cap = CLI_PATH_MAX_LEN,
                                                                                .other = ".rustup",
                                                                                .other_cap = CLI_POOL_BYTES}) != NULL));
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = "c", .spec = &s_spec));
    TEST_ASSERT_TRUE(s_spec.box_whole);
    TEST_ASSERT_EQUAL_UINT(0u, s_spec.box_reads + s_spec.box_writes + s_spec.box_runs);
    TEST_ASSERT_EQUAL_STRING("", s_spec.build_setting);
}

void test_rust_analyzer_in_its_box_reads_std_through_rustup_and_cargo(void)
{
    static const char *const s_paths[3] = {"src/main.rs", "Cargo.toml", "Cargo.lock"};
    static const char *const s_texts[3] = {
        "fn main()\n{\n    let _x: u32 = String::new();\n}\n",
        "[package]\nname = \"boxed\"\nversion = \"0.1.0\"\nedition = \"2021\"\n",
        "# This file is automatically @generated by Cargo.\n# It is not intended for manual editing.\nversion = "
        "4\n\n[[package]]\nname = \"boxed\"\nversion = \"0.1.0\"\n"};
    TEST_ASSERT_TRUE(box_server_found("rust", "servers_box_rust", s_paths, s_texts, 3u, "rust", "String"));
}

void test_pyright_in_its_box_reads_its_own_typeshed(void)
{
    static const char *const s_paths[1] = {"a.py"};
    static const char *const s_texts[1] = {"x: int = str()\n"};
    TEST_ASSERT_TRUE(
        box_server_found("python", "servers_box_python", s_paths, s_texts, 1u, "python", "not assignable"));
}

void test_plain_text_has_no_server(void)
{
    TEST_ASSERT_FALSE(EMBED_CALL(cli_servers_language_internal.spec_for, CliServersLanguageCtx, .language = "plaintext",
                                 .spec = &s_spec));
}

void test_zig_mojo_ansible_rust_and_python_each_have_a_server(void)
{
    TEST_ASSERT_EQUAL_STRING("zls", server_program("zig"));
    TEST_ASSERT_EQUAL_STRING("mojo-lsp-server", server_program("mojo"));
    TEST_ASSERT_EQUAL_STRING("ansible-language-server", server_program("ansible"));
    TEST_ASSERT_EQUAL_STRING("rust-analyzer", server_program("rust"));
    TEST_ASSERT_EQUAL_STRING("pyright-langserver", server_program("python"));
}

void test_jobs_passed_over_from_four_threads_each_run_once_with_their_bytes(void)
{
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_jobs_run, 0u);
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_jobs_empty, 0u);
    EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_jobs_refused, 0u);
    for (unsigned int at = 0u; at < JOBS_THREADS * JOBS_EACH; at += 1u)
    {
        EMBED_CALL(embed_atomic_u32_store, EmbedAtomicU32StoreCfg, &s_jobs_value[at], 0u);
    }
    for (unsigned int at = 0u; at < JOBS_THREADS; at += 1u)
    {
        s_jobs_first[at] = at * JOBS_EACH;
        s_jobs_thread[at] = (CliThread){jobs_passed, &s_jobs_first[at], PLATFORM_PRIORITY_WORK};
        TEST_ASSERT_TRUE(EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_jobs_thread[at]));
    }
    const unsigned long long until = cli_clock_milliseconds() + 10000ULL;
    while ((EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_run) +
                EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_empty) <
            JOBS_THREADS * JOBS_EACH) &&
           (cli_clock_milliseconds() < until))
    {
        platform_thread_yield();
    }
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_refused));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_empty));
    TEST_ASSERT_EQUAL_UINT(JOBS_THREADS * JOBS_EACH,
                           EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_run));
    for (unsigned int at = 0u; at < JOBS_THREADS * JOBS_EACH; at += 1u)
    {
        TEST_ASSERT_EQUAL_UINT(1u, EMBED_CALL(embed_atomic_u32_load, EmbedAtomicU32LoadCfg, &s_jobs_value[at]));
    }
}

// ---- a server found, started, started again and stopped, with the stand-ins ----

// The manifest of the cases. A tool with no server, then one whose lists pass their rooms and whose texts pass theirs,
// then a clangd
static char s_manifest_text[1u << 15u];

// `count` bytes of `byte` put on the line
static void repeated(VerbaLinea *line, char byte, unsigned int count)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_ch(line, byte);
    }
}

// `count` strings put on the line, each `head` and its number, and after each the value where the call gives one
static void numbered(VerbaLinea *line, const char *head, unsigned int count, const char *value)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(line, ",\"");
        mmgr_line_put(line, head);
        mmgr_line_decimal(line, at, 1u);
        mmgr_line_put(line, "\"");
        if (value != NULL)
        {
            mmgr_line_put(line, value);
        }
    }
}

// A JSON list of the first `count` of five folders of the run, each made, its separators forward. A box keeps a folder
// only where the machine has it, and these are there on every machine
static void box_folders(VerbaLinea *line, unsigned int count)
{
    static char s_folders[5][CLI_PATH_MAX_LEN];
    static const char *const s_names[5] = {"box_one", "box_two", "box_three", "box_four", "box_five"};
    mmgr_line_ch(line, '[');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (s_folders[at][0] == '\0')
        {
            cli_unity_folder(s_names[at], s_folders[at]);
        }
        mmgr_line_put(line, (at != 0u) ? ",\"" : "\"");
        for (const char *byte = s_folders[at]; *byte != '\0'; byte += 1)
        {
            mmgr_line_ch(line, (*byte == '\\') ? '/' : *byte);
        }
        mmgr_line_ch(line, '"');
    }
    mmgr_line_ch(line, ']');
}

static void manifest_built(void)
{
    VerbaLinea line = {s_manifest_text, sizeof(s_manifest_text), 0ULL};
    mmgr_line_put(&line,
                  "{\"tools\":[{\"id\":\"bare\"},{\"id\":\"big\",\"name\":\"Big\",\"server\":{\"program\":\"big\","
                  "\"languages\":[5,\"zzz\",\"zz\",\"");
    repeated(&line, 'L', 300u);
    mmgr_line_put(&line, "\"");
    numbered(&line, "l", 70u, NULL);
    mmgr_line_put(&line, "],\"args\":[\"a\",7,\"");
    repeated(&line, 'A', 300u);
    mmgr_line_put(&line, "\"");
    numbered(&line, "b", 40u, NULL);
    mmgr_line_put(&line, "],\"ids\":{\"zz\":\"zed\",\"y\":5,\"");
    repeated(&line, 'k', 40u);
    mmgr_line_put(&line, "\":\"k\",\"n\":\"");
    repeated(&line, 'N', 300u);
    mmgr_line_put(&line, "\"");
    numbered(&line, "e", 70u, ":\"i\"");
    mmgr_line_put(&line, "},\"setup\":\"");
    repeated(&line, 'S', 1100u);
    mmgr_line_put(&line, "\",\"projects\":\"p\",\"checks\":\"c\",\"blocked\":{\"k\":\"");
    repeated(&line, 'V', 9000u);
    mmgr_line_put(&line, "\"},\"trusted\":[\"t\"],\"slices\":true,\"box\":{\"reads\":{\"any\":");
    box_folders(&line, 5u);
    mmgr_line_put(&line, "},\"writes\":{\"any\":");
    box_folders(&line, 1u);
    mmgr_line_put(
        &line, "},\"build_setting\":\"B\"}}},{\"id\":\"cl\",\"server\":{\"program\":\"clangd\",\"languages\":[\"cc\"],"
               "\"ids\":{\"cu\":\"cuda-cpp\"}}},{\"id\":\"wide\",\"server\":{\"program\":\"w\",\"languages\":"
               "[\"ww\"],\"box\":{\"writes\":{\"any\":");
    box_folders(&line, 5u);
    mmgr_line_put(&line, "}}}}]}");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
}

// two servers, each a place that the references name
static char s_servers[2];
static CliLsp *const s_one = (CliLsp *)(void *)&s_servers[0];
static CliLsp *const s_two = (CliLsp *)(void *)&s_servers[1];
static CliServerSpec s_start_spec;
static char s_why[2048];

// the case's stand-ins answer, the manifest the case's, every count at 0 and every place free
static void start_given(void)
{
    s_stand = 1;
    manifest_built();
    s_manifest = s_manifest_text;
    s_alive = 1;
    s_refreshed = 0;
    s_complaint = NULL;
    s_launched = s_one;
    s_swapped_in = NULL;
    s_freed = 0;
    s_has = 0;
    memor.set(&(MemoriaCfg){.dst = s_long_path, .val = 'p', .bytes = sizeof(s_long_path) - 1u});
    s_unstarted = 0u;
    s_refs = 0u;
    s_unrefs = 0u;
    s_stops = 0u;
    s_stops_later = 0u;
    s_reports = 0u;
    s_opens = 0u;
    s_waits = 0u;
    s_opened[0] = '\0';
    s_opened_id[0] = '\0';
    memor.set(&(MemoriaCfg){.dst = g_cli_servers.running, .val = 0, .bytes = sizeof(g_cli_servers.running)});
    g_cli_servers.failed = 0u;
    g_cli_servers.restarted = 0u;
    // the servers serve the case's tree already. Thus a first start takes no place out and keeps the counts
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = g_cli_servers.root, .src = "tree", .cap = CLI_PATH_MAX_LEN});
    memor.set(&(MemoriaCfg){.dst = g_cli_servers.failed_tool, .val = 0, .bytes = sizeof(g_cli_servers.failed_tool)});
    memor.set(&(MemoriaCfg){.dst = g_cli_servers.restart_tool, .val = 0, .bytes = sizeof(g_cli_servers.restart_tool)});
}

// the server of `language` for the tree `root`, why it has none in s_why
static CliLsp *served(const char *language, const char *root)
{
    VerbaLinea why = {s_why, sizeof(s_why), 0ULL};
    CliLsp *const server = cli_servers_server(&(CliServersLanguageCtx){
        .language = language, .spec = &s_start_spec, .root = root, .sink = &s_sink, .err_msg = &why});
    (void)mmgr_line_finish(&why);
    return server;
}

// the id of the file `path` for the spec of "zz"
static const char *id_of(const char *path)
{
    static char s_id[CLI_NAME_MAX_LEN];
    cli_servers_id_get(
        &(CliServersPathLanguageCtx){.spec_read = &s_start_spec, .path = path, .language = "zz", .id_out = s_id});
    return s_id;
}

void test_a_spec_reads_each_list_and_text_to_its_room(void)
{
    start_given();
    TEST_ASSERT_TRUE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "zz", .spec = &s_start_spec}));
    TEST_ASSERT_EQUAL_STRING("big", s_start_spec.tool);
    TEST_ASSERT_EQUAL_STRING("Big", s_start_spec.name);
    TEST_ASSERT_EQUAL_STRING("big", s_start_spec.program);
    // the spec leaves out a list item that is no string or passes its room, and each list stops at its room
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_ARGS, s_start_spec.args);
    TEST_ASSERT_EQUAL_STRING("a", s_start_spec.arg[0]);
    TEST_ASSERT_EQUAL_STRING("b0", s_start_spec.arg[1]);
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_LANGUAGES, s_start_spec.languages);
    TEST_ASSERT_EQUAL_STRING("zzz", s_start_spec.language[0]);
    TEST_ASSERT_EQUAL_STRING("l0", s_start_spec.language[2]);
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_LANGUAGES, s_start_spec.ids);
    TEST_ASSERT_EQUAL_STRING("zz", s_start_spec.id_extension[0]);
    TEST_ASSERT_EQUAL_STRING("zed", s_start_spec.id_name[0]);
    TEST_ASSERT_EQUAL_STRING("e0", s_start_spec.id_extension[1]);
    // a text that passes its room reads as none
    TEST_ASSERT_EQUAL_STRING("", s_start_spec.setup);
    TEST_ASSERT_EQUAL_STRING("p", s_start_spec.projects);
    TEST_ASSERT_EQUAL_STRING("c", s_start_spec.checks);
    TEST_ASSERT_EQUAL_STRING("", s_start_spec.blocked_args);
    TEST_ASSERT_NOT_EQUAL_UINT8('\0', s_start_spec.trusted[0]);
    TEST_ASSERT_TRUE(s_start_spec.slices);
    // a box list past CLI_BOX_MORE keeps its first and leaves the box not whole
    TEST_ASSERT_EQUAL_UINT(CLI_BOX_MORE, s_start_spec.box_reads);
    TEST_ASSERT_EQUAL_UINT(1u, s_start_spec.box_writes);
    TEST_ASSERT_FALSE(s_start_spec.box_whole);
    TEST_ASSERT_EQUAL_STRING("B", s_start_spec.build_setting);
    // a language no tool serves, and a manifest with no tools, find none
    TEST_ASSERT_FALSE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "none", .spec = &s_start_spec}));
    s_manifest = "{}";
    TEST_ASSERT_FALSE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "zz", .spec = &s_start_spec}));
    TEST_ASSERT_NULL(served("zz", "tree"));
}

void test_a_files_id_comes_from_its_extension_else_from_its_language(void)
{
    start_given();
    TEST_ASSERT_TRUE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "zz", .spec = &s_start_spec}));
    TEST_ASSERT_EQUAL_STRING("zed", id_of("a/b.ZZ"));
    TEST_ASSERT_EQUAL_STRING("zed", id_of("a\\b.zz"));
    TEST_ASSERT_EQUAL_STRING("zed", id_of("b.zz"));
    // a dot of a folder, a file with no dot, and an extension no id names give the language
    TEST_ASSERT_EQUAL_STRING("zz", id_of("x.zz/file"));
    TEST_ASSERT_EQUAL_STRING("zz", id_of("x.zz\\file"));
    TEST_ASSERT_EQUAL_STRING("zz", id_of("file"));
    TEST_ASSERT_EQUAL_STRING("zz", id_of("file.other"));
}

void test_a_server_starts_once_and_serves_again_while_it_lives(void)
{
    start_given();
    // the place a launch of another tool holds stays its
    g_cli_servers.running[0].starting = 1;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = g_cli_servers.running[0].spec.tool, .src = "other", .cap = CLI_NAME_MAX_LEN});
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    TEST_ASSERT_EQUAL_PTR(s_one, g_cli_servers.running[1].lsp);
    TEST_ASSERT_EQUAL_UINT(1u, s_refs);
    s_launched = s_two;
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    TEST_ASSERT_EQUAL_UINT(2u, s_refs);
    // the server that holds a file is its owner, with a reference, and none owns it where no server holds it
    s_has = 1;
    TEST_ASSERT_EQUAL_PTR(s_one, cli_servers_owner_get(&(CliServersPathLspCtx){.path = "a.zz"}));
    TEST_ASSERT_EQUAL_UINT(3u, s_refs);
    s_has = 0;
    TEST_ASSERT_NULL(cli_servers_owner_get(&(CliServersPathLspCtx){.path = "a.zz"}));
    TEST_ASSERT_EQUAL_UINT(3u, s_refs);
    // the server of "zz" gets the slices of the tree, and a server with no place gets none
    TEST_ASSERT_TRUE(cli_servers_slicing(&(CliServersCtx){.server_read = s_one}));
    TEST_ASSERT_FALSE(cli_servers_slicing(&(CliServersCtx){.server_read = s_two}));
}

void test_another_tree_stops_the_servers_of_the_one_before(void)
{
    start_given();
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    s_launched = s_two;
    TEST_ASSERT_EQUAL_PTR(s_two, served("zz", "another tree"));
    TEST_ASSERT_EQUAL_UINT(1u, s_stops);
    TEST_ASSERT_EQUAL_UINT(1u, s_unrefs);
}

void test_clangd_starts_afresh_where_its_database_changed_and_opens_its_files_again(void)
{
    start_given();
    TEST_ASSERT_EQUAL_PTR(s_one, served("cc", "tree"));
    // a database that did not change keeps clangd
    TEST_ASSERT_EQUAL_PTR(s_one, served("cc", "tree"));
    s_refreshed = 1;
    s_launched = s_two;
    TEST_ASSERT_EQUAL_PTR(s_two, served("cc", "tree"));
    TEST_ASSERT_EQUAL_UINT(1u, s_stops_later);
    // the file put twice opens once, and the path past a path's room opens cut to it
    TEST_ASSERT_EQUAL_UINT(3u, s_opens);
    // each file opens with the id of its extension, else its language
    TEST_ASSERT_TRUE(cellul.eq(&(CatenaFinitaCfg){.src = s_opened_id, .other = "cc", .cap = CLI_POOL_BYTES}) ||
                     cellul.eq(&(CatenaFinitaCfg){.src = s_opened_id, .other = "cuda-cpp", .cap = CLI_POOL_BYTES}));
}

// the starts of a server that ends each time, until the start leaves it stopped: how many started it again
static unsigned int started_until_stopped(const char *language)
{
    TEST_ASSERT_EQUAL_PTR(s_one, served(language, "tree"));
    s_alive = 0;
    unsigned int again = 0u;
    while ((again < 16u) && (served(language, "tree") != NULL))
    {
        again += 1u;
    }
    return again;
}

void test_a_server_that_ends_too_often_stays_stopped_and_says_why(void)
{
    start_given();
    s_complaint = "it broke";
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_RESTARTS, started_until_stopped("zz"));
    TEST_ASSERT_NOT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_why, .cap = sizeof(s_why), .other = ": it broke", .other_cap = CLI_POOL_BYTES}));
    TEST_ASSERT_EQUAL_UINT(1u, s_reports);
    // the next start finds the failure and launches nothing
    s_why[0] = '\0';
    TEST_ASSERT_NULL(served("zz", "tree"));
    TEST_ASSERT_NOT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_why, .cap = sizeof(s_why), .other = ": it broke", .other_cap = CLI_POOL_BYTES}));
    // a server that ended without a complaint says why with none after it
    s_complaint = NULL;
    TEST_ASSERT_EQUAL_UINT(CLI_SERVERS_RESTARTS, started_until_stopped("cc"));
    TEST_ASSERT_NULL(cellul.find(
        &(CatenaFinitaCfg){.src = s_why, .cap = sizeof(s_why), .other = ": ", .other_cap = CLI_POOL_BYTES}));
}

void test_a_launch_that_fails_is_not_tried_again(void)
{
    start_given();
    s_launched = NULL;
    TEST_ASSERT_NULL(served("zz", "tree"));
    TEST_ASSERT_EQUAL_STRING("it did not start", s_why);
    s_launched = s_one;
    TEST_ASSERT_NULL(served("zz", "tree"));
    TEST_ASSERT_EQUAL_STRING("it did not start", s_why);
}

void test_a_start_waits_for_a_launch_that_holds_the_place(void)
{
    start_given();
    TEST_ASSERT_TRUE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "zz", .spec = &s_start_spec}));
    g_cli_servers.running[3].starting = 1;
    g_cli_servers.running[3].spec = s_start_spec;
    s_unstarted = 3u;
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    TEST_ASSERT_EQUAL_UINT(1u, s_waits);
}

void test_a_server_that_another_start_replaced_is_looked_at_again(void)
{
    start_given();
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    // the server ends, and another start puts its own in the place before this one takes it out
    s_alive = 0;
    s_swapped_in = s_two;
    TEST_ASSERT_EQUAL_PTR(s_two, served("zz", "tree"));
    TEST_ASSERT_EQUAL_UINT(1u, s_unrefs);
    // the server ends, and another start frees its place first: the start launches a server of its own
    s_alive = 0;
    s_freed = 1;
    s_launched = s_one;
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
}

void test_a_box_whose_writes_pass_their_room_is_not_whole(void)
{
    start_given();
    TEST_ASSERT_TRUE(cli_servers_spec_for(&(CliServersLanguageCtx){.language = "ww", .spec = &s_start_spec}));
    TEST_ASSERT_EQUAL_UINT(CLI_BOX_MORE, s_start_spec.box_writes);
    TEST_ASSERT_FALSE(s_start_spec.box_whole);
}

void test_the_tree_and_its_sink_read_back_as_a_file_opens(void)
{
    start_given();
    CliServersSink sink = {.emit = event_recorded};
    cli_servers_tree_checked("checked tree", &sink);
    CliServersTree tree;
    cli_servers_tree_read(&tree);
    TEST_ASSERT_EQUAL_STRING("tree", tree.root);
    TEST_ASSERT_EQUAL_STRING("checked tree", tree.checked_root);
    TEST_ASSERT_TRUE(tree.has_sink);
    TEST_ASSERT_EQUAL_PTR(event_recorded, tree.sink.emit);
    // the same tree again names no checkers again
    cli_servers_tree_checked("checked tree", &sink);
    cli_servers_tree_read(&tree);
    TEST_ASSERT_EQUAL_STRING("checked tree", tree.checked_root);
}

void test_with_every_place_in_use_a_server_starts_with_no_place(void)
{
    start_given();
    for (unsigned int at = 0u; at < CLI_SERVERS_MAX; at += 1u)
    {
        g_cli_servers.running[at].used = 1;
        g_cli_servers.running[at].lsp = s_two;
    }
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    s_launched = NULL;
    TEST_ASSERT_NULL(served("zz", "tree"));
}

void test_failures_and_ends_past_their_room_go_uncounted(void)
{
    start_given();
    // with every failure's place taken, the start tries again a launch that failed
    g_cli_servers.failed = CLI_SERVERS_FAILED;
    s_launched = NULL;
    TEST_ASSERT_NULL(served("zz", "tree"));
    s_launched = s_one;
    TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    // with every end's place taken, a server that ends starts again each time
    g_cli_servers.restarted = CLI_SERVERS_FAILED;
    s_alive = 0;
    for (unsigned int at = 0u; at <= CLI_SERVERS_RESTARTS + 1u; at += 1u)
    {
        TEST_ASSERT_EQUAL_PTR(s_one, served("zz", "tree"));
    }
}
