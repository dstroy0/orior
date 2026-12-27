// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_cargo_run.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/tests/test_runs.c
//
// Its first case comes from the first suite test_cargo_tests: the targets the tests given reach.
//
// The rest start a run's workers. The cargo program, its start and the lines that it prints are the case's. The case
// writes the files of what each worker saw and of its errors, and the run's own counts and reports are the tree's own.
// Its sink keeps each event that the run reports
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/develop/executables/executables.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/tests/cargo_report.h"
#include "ui/cli/src/tests/cargo_scan.c"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// whether the system finds no cargo
static int s_cargo_refused;

static int program_given(const ExecutablesToolCfg *args)
{
    if (s_cargo_refused)
    {
        mmgr_line_put(args->err_msg, "no cargo");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path, .src = "/opt/cargo", .cap = PATH_MAX_LEN});
    return 1;
}

// each start of a cargo, its words joined by spaces and its folder after a '@'. Also whether a start refuses
#define SPAWN_MAX 8u
static char s_spawns[SPAWN_MAX][WORDS_TEXT];
static unsigned int s_spawn_count;
static int s_spawn_refused;

static int spawn_as_given(const WordsErrMsgCtx *args)
{
    if (s_spawn_refused)
    {
        mmgr_line_put(args->err_msg, "no process");
        return 0;
    }
    if (s_spawn_count < SPAWN_MAX)
    {
        VerbaLinea line = {s_spawns[s_spawn_count], WORDS_TEXT, 0ULL};
        for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
        {
            mmgr_line_put(&line, (at > 0u) ? " " : "");
            mmgr_line_put(&line, args->words[at]);
        }
        mmgr_line_ch(&line, '@');
        mmgr_line_put(&line, args->folder);
        (void)mmgr_line_finish(&line);
        s_spawn_count += 1u;
    }
    return 1;
}

// the lines that each worker's cargo prints, by the worker's place. The errors' reader does nothing here
static const char *s_lines[SPAWN_MAX];

// whether a worker's thread starts, running its work here as it does
static int s_jobs_start;

static int job_start_given(const ThreadCtx *args)
{
    if (s_jobs_start)
    {
        args->thread->run(args->thread->context);
    }
    return s_jobs_start;
}

// whether the pool refuses a pass, as it does once it closes
static int s_pool_closed;

static int pass_entered_given(PlatformPoolPass *pass)
{
    return !s_pool_closed && platform_pool_pass_entered(pass);
}

// the guard of the source, which refuses a temporary cell of the size that the case names
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static embed_word s_refused_size;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return ((s_refused_size != 0u) && (size == s_refused_size)) ? EMBED_NULL
                                                                : pool_guard()->temporary_buf_alloc(size, owner);
}

static const ExecutablesToolNs s_test_program = {.program = program_given};
static WordsErrMsgNs s_test_spawn;
static ThreadNs s_test_thread;

// A stand-in of a function of the source has the name of that function. The macro gives the function of the
// source another name, and the table of the source then takes the stand-in
typedef struct CliTestRunsWorkerLineCtx CliTestRunsWorkerLineCtx;
static void(cli_test_lines_read)(const CliTestRunsWorkerLineCtx *args);
static void(cli_test_errors_start)(const CliTestRunsWorkerLineCtx *args);
static void(cli_test_errors_wait)(const CliTestRunsWorkerLineCtx *args);

// the source compiled here, with the case's cargo, starts, lines, threads, pool and guard
#define executables_tool s_test_program
#define words_err_msg_internal s_test_spawn
#define thread_internal s_test_thread
#define platform_pool_pass_entered pass_entered_given
#define g_platform_guard s_test_guard
#define cli_test_lines_read(args_) cli_test_lines_read_source(args_)
#define cli_test_errors_start(args_) cli_test_errors_start_source(args_)
#define cli_test_errors_wait(args_) cli_test_errors_wait_source(args_)
#include "ui/cli/src/tests/test_runs.c"
#undef cli_test_lines_read
#undef cli_test_errors_start
#undef cli_test_errors_wait
#undef executables_tool
#undef words_err_msg_internal
#undef thread_internal
#undef platform_pool_pass_entered
#undef g_platform_guard

static void cli_test_lines_read(const CliTestRunsWorkerLineCtx *args)
{
    const char *const text = s_lines[args->worker->index];
    const embed_word size = (text != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES}) : 0u;
    embed_word start = 0u;
    for (embed_word at = 0u; at < size; at += 1u)
    {
        if (text[at] == '\n')
        {
            args->line_callback(
                &(CliWorkerTextSizeCfg){.worker = args->worker, .text = text + start, .size = at - start});
            start = at + 1u;
        }
    }
}

static void cli_test_errors_start(const CliTestRunsWorkerLineCtx *args)
{
    (void)args;
}

static void cli_test_errors_wait(const CliTestRunsWorkerLineCtx *args)
{
    (void)args;
}

// ---- the fixture ----

static CliCargoTests s_found;

static char s_out[4096];

static CliTestRun s_run;

// each event that the run reported, one to a line
static char s_events[1u << 18u];
static unsigned long long s_events_at;

static void event_kept(const EachJsonSizeCfg *args)
{
    if (s_events_at + args->size + 1ULL < EMBED_SIZEOF(s_events))
    {
        memor.cpy(&(MemoriaCfg){.dst = s_events + s_events_at, .src = args->json, .bytes = args->size});
        s_events_at += args->size;
        s_events[s_events_at] = '\n';
        s_events_at += 1ULL;
        s_events[s_events_at] = '\0';
    }
}

// whether `text` holds `needle`
static int holds(const char *text, const char *needle)
{
    return cellul.find(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = needle, .other_cap = POOL_BYTES}) !=
           EMBED_NULL;
}

// the start whose words hold `needle`, or an empty text where none does
static const char *spawn_with(const char *needle)
{
    for (unsigned int at = 0u; at < s_spawn_count; at += 1u)
    {
        if (holds(s_spawns[at], needle))
        {
            return s_spawns[at];
        }
    }
    return "";
}

static char s_message[1024];
static VerbaLinea s_why;

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_test_spawn = words_err_msg_internal;
    s_test_spawn.spawn_as = spawn_as_given;
    s_test_thread = thread_internal;
    s_test_thread.job_start = job_start_given;
    s_cargo_refused = 0;
    s_spawn_count = 0u;
    s_spawn_refused = 0;
    s_jobs_start = 0;
    s_pool_closed = 0;
    for (unsigned int at = 0u; at < SPAWN_MAX; at += 1u)
    {
        s_lines[at] = EMBED_NULL;
        s_spawns[at][0] = '\0';
    }
    EMBED_ATOMIC_STORE(&s_cli_test_stopped, 0u);
    s_events_at = 0ULL;
    s_events[0] = '\0';
    s_why = (VerbaLinea){s_message, EMBED_SIZEOF(s_message), 0ULL};
    s_message[0] = '\0';
}

void tearDown(void)
{
}

// the `count` files, each a path and its text, written in a fresh folder `folder_name` whose path goes into `dir`
static void files_written(const char *const (*files)[2], unsigned int count, const char *folder_name, char *dir)
{
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    cli_unity_folder(folder_name, dir);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = dir, .relative = files[at][0], .joined = path);
        if (EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = path, .out = folder))
        {
            TEST_ASSERT_TRUE(
                EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
        }
        cli_unity_file(dir, files[at][0], files[at][1]);
    }
}

// a package of a library, a binary, an integration test and a named test, written into `dir`
static void package_written(char *dir)
{
    static const char *const s_files[9][2] = {
        {"crate/Cargo.toml",
         "[package]\nname = \"thing\"\nedition = \"2021\"\n\n[[test]]\nname = \"named\"\npath = \"checks/named.rs\"\n"},
        {"crate/src/lib.rs", "pub mod parts;\nmod flat;\n#[test]\nfn at_top() {}\n"},
        {"crate/src/parts/mod.rs", "mod inner;\n"},
        {"crate/src/parts/inner.rs", "#[cfg(test)]\nmod checks {\n    #[test]\n    fn deep() {}\n}\n"},
        {"crate/src/flat.rs", "mod below;\n"},
        {"crate/src/flat/below.rs", "#[test]\nfn under_flat() {}\n"},
        {"crate/src/main.rs", "#[test]\nfn in_main() {}\n"},
        {"crate/tests/whole.rs", "#[test]\nfn integration() {}\n"},
        {"crate/checks/named.rs", "#[test]\nfn listed() {}\n"}};
    files_written(s_files, 9u, "cargo_found", dir);
}

// the run made fresh at the package in `root`, its scratch folder fresh
static void run_made(const char *root)
{
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    s_run.number = 7ULL;
    s_run.sink = (CliJsonSink){event_kept, EMBED_NULL};
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_run.root, .src = root, .cap = EMBED_SIZEOF(s_run.root)});
    cli_unity_folder("cargo_scratch", s_run.scratch);
}

// a worker's file in the scratch folder, by its name
static void scratch_written(const char *name, const char *text)
{
    cli_unity_file(s_run.scratch, name, text);
}

// the run's workers started for the `count` tests `supplied`: what the start returns
static int started(const char *const *supplied, unsigned int count)
{
    return EMBED_CALL(cli_test_runs_run_input_internal.cargo_workers_start, CliTestRunsRunInputCtx, .run = &s_run,
                      .supplied = supplied, .count = count, .err_msg = &s_why);
}

// a target written as `type` or `type:name`
static void target_written(VerbaLinea *out, const CliCargoTarget *target)
{
    static const char *const s_types[3] = {"lib", "bin", "test"};
    mmgr_line_put(out, s_types[(target->type < 3u) ? target->type : 0u]);
    if (target->name != EMBED_NULL)
    {
        mmgr_line_ch(out, ':');
        mmgr_line_put(out, target->name);
    }
}

// each test s_found holds written `id target full class` on a line of its own into s_out, the tests then released
static void found_written(void)
{
    VerbaLinea line = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    for (unsigned int at = 0u; at < s_found.count; at += 1u)
    {
        const CliCargoFound *const one = &s_found.found[at];
        mmgr_line_put(&line, (at > 0u) ? "\n" : "");
        mmgr_line_put(&line, one->test.id);
        mmgr_line_ch(&line, ' ');
        target_written(&line, &one->target);
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, one->full);
    }
    (void)mmgr_line_finish(&line);
    CliCargoPiece *piece = s_found.pieces;
    while (piece != EMBED_NULL)
    {
        CliCargoPiece *const next = piece->next;
        g_platform_guard->buf_release(piece, g_cargo_owner);
        piece = next;
    }
    g_platform_guard->buf_release(s_found.found, g_cargo_owner);
    s_found = (CliCargoTests){EMBED_NULL, 0u, 0u, EMBED_NULL, 0ULL, 0};
}

// ---- the targets ----

void test_the_targets_the_tests_given_reach_are_counted_and_the_runs_take_given_back(void)
{
    static const char *const s_supplied[3] = {"crate/src/lib.rs::at_top", "crate/src/main.rs::in_main",
                                              "crate/src/flat/below.rs::under_flat"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    EMBED_CALL(cli_cargo_tests_table.cargo_find, CliCargoTestsCfg, .root = dir, .tests = &s_found);
    const unsigned long long found_in_use = mmgr_owner_in_use(g_cargo_owner);
    found_written();
    const unsigned int targets = EMBED_CALL(cli_cargo_tests_input_table.cargo_targets_free, CliCargoTestsInputCfg,
                                            .root = dir, .supplied = s_supplied, .count = 3u);
    TEST_ASSERT_EQUAL_UINT(2u, targets);
    TEST_ASSERT_EQUAL_UINT64(found_in_use, mmgr_owner_in_use(g_cargo_owner));
    // a run's take that the pool refuses reaches no target
    s_refused_size = 6u * (EMBED_SIZEOF(CliCargoGroup) + (2u * EMBED_SIZEOF(unsigned int)));
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(cli_cargo_tests_input_table.cargo_targets_free, CliCargoTestsInputCfg,
                                          .root = dir, .supplied = s_supplied, .count = 3u));
}

// ---- the workers ----

void test_each_target_runs_a_cargo_test_of_its_own_words_and_reports_each_result_it_prints(void)
{
    static const char *const s_supplied[4] = {"crate/src/lib.rs::at_top", "crate/src/main.rs::in_main",
                                              "crate/tests/whole.rs::integration", "crate/checks/named.rs::listed"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    // each worker prints every line. The library's test comes twice, then a test that no one asked for, and then one of
    // its length that no one asked for
    static const char s_all[] =
        "running 1 test\ntest at_top ... ok\ntest at_top ... ok\ntest other ... ok\ntest "
        "at_tox ... ok\ntest in_main ... ignored\ntest integration ... ok\ntest listed ... ok\n";
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_lines[at] = s_all;
    }
    TEST_ASSERT_TRUE_MESSAGE(started(s_supplied, 4u), s_message);
    TEST_ASSERT_EQUAL_UINT(4u, s_spawn_count);
    TEST_ASSERT_EQUAL_UINT(4u, s_run.worker_count);
    CLI_TEST_ASSERT_CONTAINS("/opt/cargo test --package thing --lib --no-fail-fast --color never --manifest-path ",
                             spawn_with("--lib"));
    CLI_TEST_ASSERT_CONTAINS("-- at_top --exact --show-output --color never --include-ignored@", spawn_with("--lib"));
    CLI_TEST_ASSERT_CONTAINS("-- --show-output --color never --include-ignored@", spawn_with("--bin thing"));
    CLI_TEST_ASSERT_CONTAINS("-- --show-output", spawn_with("--test whole"));
    CLI_TEST_ASSERT_CONTAINS("-- --show-output", spawn_with("--test named"));
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/src/lib.rs::at_top\",\"outcome\":\"passed\"", s_events);
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/src/main.rs::in_main\",\"outcome\":\"skipped\"", s_events);
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/checks/named.rs::listed\",\"outcome\":\"passed\"", s_events);
    TEST_ASSERT_EQUAL_UINT64(3ULL, s_run.passed);
    TEST_ASSERT_EQUAL_UINT64(1ULL, s_run.skipped);
}

void test_a_file_given_runs_its_tests_with_no_ignored_ones_and_a_whole_target_runs_with_no_names(void)
{
    static const char *const s_by_file[2] = {"crate/src/lib.rs", "crate/src/flat/below.rs"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    s_lines[0] = "test at_top ... ok\n";
    TEST_ASSERT_TRUE(started(s_by_file, 2u));
    TEST_ASSERT_EQUAL_UINT(1u, s_spawn_count);
    CLI_TEST_ASSERT_CONTAINS(" --exact --show-output --color never@", s_spawns[0]);
    CLI_TEST_ASSERT_CONTAINS(" at_top ", s_spawns[0]);
    CLI_TEST_ASSERT_CONTAINS(" flat::below::under_flat ", s_spawns[0]);
    // each of the library's tests named
    static const char *const s_whole[3] = {"crate/src/lib.rs::at_top", "crate/src/parts/inner.rs::checks::deep",
                                           "crate/src/flat/below.rs::under_flat"};
    setUp();
    run_made(dir);
    s_lines[0] = "test at_top ... ok\n";
    TEST_ASSERT_TRUE(started(s_whole, 3u));
    TEST_ASSERT_EQUAL_UINT(1u, s_spawn_count);
    CLI_TEST_ASSERT_CONTAINS("--manifest-path ", s_spawns[0]);
    CLI_TEST_ASSERT_CONTAINS(" -- --show-output --color never --include-ignored@", s_spawns[0]);
}

void test_a_failure_reports_its_message_at_the_place_that_it_panicked(void)
{
    static const char *const s_supplied[3] = {"crate/src/lib.rs::at_top", "crate/src/parts/inner.rs::checks::deep",
                                              "crate/src/flat/below.rs::under_flat"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    s_lines[0] = "test at_top ... FAILED\ntest parts::inner::checks::deep ... FAILED\ntest flat::below::under_flat ... "
                 "ok\n";
    scratch_written("cargo-0.out", "failures:\n\n---- at_top stdout ----\nthread 'at_top' panicked at src/lib.rs:4:5:\n"
                                   "first went wrong\n\n---- parts::inner::checks::deep stdout ----\n"
                                   "thread 'parts::inner::checks::deep' panicked at /abs/inner.rs:3:9:\nsecond\n\n"
                                   "---- flat::below::under_flat stdout ----\n"
                                   "thread 'flat::below::under_flat' panicked at src/lib.rs:1:1:\npassed\n\n"
                                   "---- ghost stdout ----\nthread 'ghost' panicked at src/lib.rs:1:1:\nnever ran\n");
    TEST_ASSERT_TRUE(started(s_supplied, 3u));
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/src/lib.rs::at_top\",\"outcome\":\"failed\",\"message\":\"first went "
                             "wrong\",\"file\":\"crate/src/lib.rs\",\"line\":3",
                             s_events);
    CLI_TEST_ASSERT_CONTAINS("\"outcome\":\"failed\",\"message\":\"second\",\"file\":\"/abs/inner.rs\",\"line\":2",
                             s_events);
    TEST_ASSERT_FALSE(holds(s_events, "never ran"));
    TEST_ASSERT_FALSE(holds(s_events, "\"message\":\"passed"));
}

void test_a_drive_with_no_separator_reads_as_of_the_workspace_and_a_line_of_0_as_the_first(void)
{
    static const char *const s_supplied[1] = {"crate/src/lib.rs::at_top"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    s_lines[0] = "test at_top ... FAILED\n";
    scratch_written("cargo-0.out", "---- at_top stdout ----\nthread 'at_top' panicked at C:x.rs:0:1:\nboom\n");
    TEST_ASSERT_TRUE(started(s_supplied, 1u));
    // The path is not whole, and it joins onto the workspace. On Windows the join keeps a path with a top as the path
    // it names, and a drive is a top (machine_full). Elsewhere `C:` is a part of the name
#if defined(_WIN32)
    CLI_TEST_ASSERT_CONTAINS("\"message\":\"boom\",\"file\":\"C:x.rs\",\"line\":0", s_events);
#else
    CLI_TEST_ASSERT_CONTAINS("\"message\":\"boom\",\"file\":\"crate/C:x.rs\",\"line\":0", s_events);
#endif
}

void test_a_target_that_ran_no_test_fails_each_test_with_its_builds_first_error(void)
{
    static const char *const s_supplied[2] = {"crate/src/lib.rs::at_top", "crate/src/main.rs::in_main"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    scratch_written("cargo-0.err", "   Compiling thing v0.1.0\nerror[E0308]: mismatched types\n --> src/lib.rs:3:18\n");
    scratch_written("cargo-1.err", "   Compiling thing v0.1.0\nwarning: unused\nthe last words\n");
    TEST_ASSERT_TRUE(started(s_supplied, 2u));
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/src/lib.rs::at_top\",\"outcome\":\"failed\",\"message\":\"error[E0308]: "
                             "mismatched types\",\"file\":\"crate/src/lib.rs\",\"line\":2",
                             s_events);
    CLI_TEST_ASSERT_CONTAINS("\"id\":\"crate/src/main.rs::in_main\",\"outcome\":\"failed\",\"message\":\"the last "
                             "words\",\"file\":null,\"line\":null",
                             s_events);
    TEST_ASSERT_EQUAL_UINT64(2ULL, s_run.failed);
    CLI_TEST_ASSERT_CONTAINS("mismatched types", s_run.message);
    // no errors file, and an error at line 0
    setUp();
    run_made(dir);
    scratch_written("cargo-1.err", "error: bad\n --> src/main.rs:0:1\n");
    TEST_ASSERT_TRUE(started(s_supplied, 2u));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("cargo-run.no-tests"), s_events);
    CLI_TEST_ASSERT_CONTAINS("\"message\":\"error: bad\",\"file\":\"crate/src/main.rs\",\"line\":0", s_events);
    // a run stopped reports no build that failed
    setUp();
    run_made(dir);
    EMBED_ATOMIC_STORE(&s_cli_test_stopped, 1u);
    TEST_ASSERT_TRUE(started(s_supplied, 2u));
    EMBED_ATOMIC_STORE(&s_cli_test_stopped, 0u);
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_events_at);
}

void test_a_worker_on_a_thread_of_its_own_reports_and_one_whose_pool_closed_reports_nothing(void)
{
    static const char *const s_supplied[1] = {"crate/src/lib.rs::at_top"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    s_jobs_start = 1;
    s_lines[0] = "test at_top ... ok\n";
    TEST_ASSERT_TRUE(started(s_supplied, 1u));
    CLI_TEST_ASSERT_CONTAINS("\"outcome\":\"passed\"", s_events);
    setUp();
    run_made(dir);
    s_pool_closed = 1;
    TEST_ASSERT_TRUE(started(s_supplied, 1u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_events_at);
}

void test_a_run_with_no_cargo_no_room_or_no_start_starts_nothing_more(void)
{
    static const char *const s_supplied[2] = {"crate/src/lib.rs::at_top", "crate/src/main.rs::in_main"};
    char dir[PATH_MAX_LEN];
    package_written(dir);
    run_made(dir);
    s_cargo_refused = 1;
    TEST_ASSERT_FALSE(started(s_supplied, 2u));
    TEST_ASSERT_EQUAL_STRING("no cargo", s_message);
    // each worker in use
    setUp();
    run_made(dir);
    s_run.worker_count = CLI_TEST_WORKERS;
    TEST_ASSERT_FALSE(started(s_supplied, 2u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("cargo-run.no-more-processes-run"), s_message);
    TEST_ASSERT_EQUAL_UINT(0u, s_spawn_count);
    // a start that the system refuses stops the rest
    setUp();
    run_made(dir);
    s_spawn_refused = 1;
    TEST_ASSERT_FALSE(started(s_supplied, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, s_run.worker_count);
    // a start's cell that the pool refuses
    setUp();
    run_made(dir);
    s_refused_size = EMBED_SIZEOF(CliRunTargetStartCell);
    TEST_ASSERT_FALSE(started(s_supplied, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, s_spawn_count);
    // a run's take that the pool refuses starts no target, and that is no failure
    setUp();
    run_made(dir);
    s_refused_size = 6u * (EMBED_SIZEOF(CliCargoGroup) + (2u * EMBED_SIZEOF(unsigned int)));
    TEST_ASSERT_TRUE(started(s_supplied, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, s_spawn_count);
    // a target whose tests pass the room of the run's names starts no cargo
    static const char *const s_by_file[2] = {"crate/src/lib.rs", "crate/src/flat/below.rs"};
    setUp();
    run_made(dir);
    s_run.named_count = CLI_TEST_NAMED - 1u;
    TEST_ASSERT_FALSE(started(s_by_file, 2u));
    TEST_ASSERT_EQUAL_STRING(command_line_message("cargo-run.run-no-room-tests"), s_message);
    TEST_ASSERT_EQUAL_UINT(0u, s_spawn_count);
    TEST_ASSERT_EQUAL_UINT(0u, s_run.worker_count);
    TEST_ASSERT_EQUAL_UINT(CLI_TEST_NAMED - 1u, s_run.named_count);
    // one that fills the room to its last name starts
    setUp();
    run_made(dir);
    s_run.named_count = CLI_TEST_NAMED - 1u;
    TEST_ASSERT_TRUE(started(s_supplied, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, s_spawn_count);
    TEST_ASSERT_EQUAL_UINT(1u, s_run.workers[0].named_count);
    TEST_ASSERT_EQUAL_UINT(CLI_TEST_NAMED, s_run.named_count);
    CLI_TEST_ASSERT_CONTAINS(" -- at_top --exact --show-output", s_spawns[0]);
}

void test_names_past_what_a_run_gives_the_harness_run_their_target_whole(void)
{
    // a crate of 200 tests, each of a long name, and a second crate beside it
    static char s_lib[200u * 140u];
    static char s_ids[199][160];
    static const char *s_supplied[200];
    VerbaLinea lib = {s_lib, EMBED_SIZEOF(s_lib), 0ULL};
    for (unsigned int at = 0u; at < 200u; at += 1u)
    {
        char name[120];
        VerbaLinea name_line = {name, EMBED_SIZEOF(name), 0ULL};
        mmgr_line_put(&name_line, "a_test_of_a_name_long_enough_that_two_hundred_of_them_pass_the_harness_list_of_"
                                  "names_by_far_");
        mmgr_line_decimal(&name_line, at, 3u);
        (void)mmgr_line_finish(&name_line);
        mmgr_line_put(&lib, "#[test]\nfn ");
        mmgr_line_put(&lib, name);
        mmgr_line_put(&lib, "() {}\n");
        if (at < 199u)
        {
            VerbaLinea id = {s_ids[at], EMBED_SIZEOF(s_ids[at]), 0ULL};
            mmgr_line_put(&id, "big/src/lib.rs::");
            mmgr_line_put(&id, name);
            (void)mmgr_line_finish(&id);
            s_supplied[at] = s_ids[at];
        }
    }
    (void)mmgr_line_finish(&lib);
    s_supplied[199] = "small/src/lib.rs::alone";
    const char *const files[4][2] = {{"big/Cargo.toml", "[package]\nname = \"big\"\n"},
                                     {"big/src/lib.rs", s_lib},
                                     {"small/Cargo.toml", "[package]\nname = \"small\"\n"},
                                     {"small/src/lib.rs", "#[test]\nfn alone() {}\n#[test]\nfn other() {}\n"}};
    char dir[PATH_MAX_LEN];
    files_written(files, 4u, "cargo_big", dir);
    run_made(dir);
    static char s_failed[256];
    static char s_panic[512];
    VerbaLinea failed = {s_failed, EMBED_SIZEOF(s_failed), 0ULL};
    mmgr_line_put(&failed, "test ");
    mmgr_line_put(&failed, s_ids[1] + 16u);
    mmgr_line_put(&failed, " ... FAILED\n");
    (void)mmgr_line_finish(&failed);
    VerbaLinea panic = {s_panic, EMBED_SIZEOF(s_panic), 0ULL};
    mmgr_line_put(&panic, "---- ");
    mmgr_line_put(&panic, s_ids[1] + 16u);
    mmgr_line_put(&panic, " stdout ----\nthread '");
    mmgr_line_put(&panic, s_ids[1] + 16u);
    mmgr_line_put(&panic, "' panicked at 'old words', nowhere\n");
    (void)mmgr_line_finish(&panic);
    s_lines[0] = s_failed;
    s_lines[1] = s_failed;
    scratch_written("cargo-0.out", s_panic);
    scratch_written("cargo-1.out", s_panic);
    TEST_ASSERT_TRUE(started(s_supplied, 200u));
    TEST_ASSERT_EQUAL_UINT(2u, s_spawn_count);
    const unsigned int big = holds(s_spawns[0], "--package big") ? 0u : 1u;
    CLI_TEST_ASSERT_CONTAINS(" -- --show-output --color never --include-ignored@", s_spawns[big]);
    CLI_TEST_ASSERT_CONTAINS(" -- alone --exact", s_spawns[1u - big]);
    TEST_ASSERT_EQUAL_UINT(199u, s_run.workers[big].named_count);
    // the failure with no place reports at the test's own file
    CLI_TEST_ASSERT_CONTAINS("\"message\":\"old words\",\"file\":\"big/src/lib.rs\"", s_events);
}
