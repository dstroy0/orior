// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/servers/servers_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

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

// how far the tree's check has gone, as it last moved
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
