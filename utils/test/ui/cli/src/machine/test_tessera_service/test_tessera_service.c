// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tessera_service.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/machine/tessera_service.c
//
// The programs that a job runs, bash's search, orior's own program and the rights of the system are stand-ins. The
// job that holds the rights is a stand-in too. The tree, the temp folder and the account's file are folders and files
// of the case
#include "includes/callback_cfg/callback_cfg.h"
#include "includes/tessera_service/tessera_service.h"
#include "includes/messages/messages.h"
#include "ui/cli/src/programs/executables.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each line the job said and each call that the parts took, after a `|`
static char s_said[1u << 17u];

static void said(const char *text)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, text);
    (void)mmgr_line_finish(&line);
}

static void say_given(void *context, const char *text)
{
    TEST_ASSERT_NULL(context);
    said(text);
}

// the program a job runs: whether it starts, what it prints, a piece at max `s_piece` bytes, and its exit code
static int s_starts;
static const char *s_printed;
static unsigned long long s_printed_size;
static unsigned long long s_printed_at;
static unsigned long long s_piece;
static long long s_exit;

static int process_start_given(const QueryStartedCtx *args)
{
    TEST_ASSERT_EQUAL_INT(QUERY_OUTPUT_PIPED, args->output);
    TEST_ASSERT_NULL(args->folder);
    said("start");
    return s_starts;
}

static unsigned long long process_read_given(const QueryProcessPieceCtx *args)
{
    const unsigned long long left = s_printed_size - s_printed_at;
    unsigned long long count = (left < s_piece) ? left : s_piece;
    count = (count < args->capacity_u64) ? count : args->capacity_u64;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_printed + s_printed_at, .bytes = count});
    s_printed_at += count;
    return count;
}

static long long process_wait_given(const QueryProcessCtx *args)
{
    (void)args;
    return s_exit;
}

// bash: whether the search finds it
static int s_bash_found;

static int program_given(const CliExecutablesToolCfg *args)
{
    TEST_ASSERT_EQUAL_STRING("bash", args->tool);
    if (!s_bash_found)
    {
        mmgr_line_put(args->err_msg, "no bash");
        return 0;
    }
    mmgr_line_put(&(VerbaLinea){args->path, CLI_PATH_MAX_LEN, 0ULL}, "/bin/bash");
    return 1;
}

// the temp folder, and whether the search finds orior's own program
static char s_temporary[CLI_PATH_MAX_LEN];
static int s_own_found;

static void temp_folder_given(const CliFolderCtx *args)
{
    memor.cpy(&(MemoriaCfg){
        .dst = args->folder_out, .src = s_temporary, .bytes = CLI_UNITY_LENGTH(s_temporary) + 1ULL});
}

static int program_own_given(const CliPathCapacityCtx *args)
{
    if (s_own_found)
    {
        mmgr_line_put(&(VerbaLinea){args->path_out, args->capacity_bytes, 0ULL}, "/usr/bin/imp");
    }
    return s_own_found;
}

// the system's rights: whether this process holds them, and whether the raised run starts, with its account and code.
// The raised run writes its account to the file it names, or none where `s_account` is NULL
static int s_held;
static int s_raised_runs;
static const char *s_account;
static long long s_raised_code;
static char s_account_path[CLI_PATH_MAX_LEN];

static int raised_held_given(void)
{
    return s_held;
}

static int raised_run_given(const CliRaisedRunCtx *args)
{
    said("raised-run");
    for (unsigned int at = 0u; args->words[at] != NULL; at += 1u)
    {
        said(args->words[at]);
    }
    memor.cpy(&(MemoriaCfg){
        .dst = s_account_path, .src = args->words[4], .bytes = CLI_UNITY_LENGTH(args->words[4]) + 1ULL});
    if (!s_raised_runs)
    {
        mmgr_line_put(args->err_msg, "declined");
        return 0;
    }
    if (s_account != NULL)
    {
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = args->words[4],
                         .bytes = s_account, .size = CLI_UNITY_LENGTH(s_account));
    }
    else
    {
        (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = args->words[4]);
    }
    *args->code = s_raised_code;
    return 1;
}

// the job that a process with the system's rights runs: whether it succeeds, what it says, and why it fails
static int s_raised_done;
static const char *s_raised_says;
static const char *s_raised_why;

static int raised_given(const CliTesseraServiceCfg *args)
{
    args->say(args->context, "raised:");
    args->say(args->context, args->job);
    if (s_raised_says != NULL)
    {
        args->say(args->context, s_raised_says);
    }
    if (!s_raised_done)
    {
        mmgr_line_put(args->err_msg, s_raised_why);
    }
    return s_raised_done;
}

static const QueryStartedNs s_test_started = {.process_start = process_start_given};
static const QueryProcessPieceNs s_test_piece = {.process_read = process_read_given};
static const QueryProcessNs s_test_process = {.process_wait = process_wait_given};
static const CliExecutablesToolNs s_test_tool = {.program = program_given};
static const CliFolderNs s_test_folder = {.temp_folder = temp_folder_given};
static const CliPathCapacityNs s_test_own = {.program_own = program_own_given};

#define query_started_internal s_test_started
#define query_process_piece_internal s_test_piece
#define query_process_internal s_test_process
#define cli_executables_tool s_test_tool
#define cli_folder_internal s_test_folder
#define cli_path_capacity_internal s_test_own
#define cli_raised_held raised_held_given
#define cli_raised_run raised_run_given
#define cli_tessera_service_raised raised_given
#include "ui/cli/src/machine/tessera_service.c"
#undef query_started_internal
#undef query_process_piece_internal
#undef query_process_internal
#undef cli_executables_tool
#undef cli_folder_internal
#undef cli_path_capacity_internal
#undef cli_raised_held
#undef cli_raised_run
#undef cli_tessera_service_raised

// ---- the fixture ----

static char s_root[CLI_PATH_MAX_LEN];
static char s_why_buf[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_why;

// the job `name` in the tree `root`
static CliTesseraServiceCfg job_of(const char *name, const char *root)
{
    return (CliTesseraServiceCfg){
        .job = name, .root = root, .say = say_given, .context = NULL, .err_msg = &s_why};
}

// the job `name` asked of the case's tree: what the call answers
static int asked(const char *name)
{
    const CliTesseraServiceCfg job = job_of(name, s_root);
    const int done = cli_tessera_service_asked(&job);
    (void)mmgr_line_finish(&s_why);
    return done;
}

// the words run, their output said a line at a time: the exit code
static long long ran(const char *const *words)
{
    const CliTesseraServiceCfg job = job_of("start", s_root);
    const long long code = cli_tessera_service_ran(&(CliTesseraServiceRunCfg){.job = &job, .words = words});
    (void)mmgr_line_finish(&s_why);
    return code;
}

// the message `id` with `name` set to `value`, cut to the room of a why
static const char *message_of(const char *id, const char *name, const char *value)
{
    static char s_text[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = id,
                                     .out = &line,
                                     .names = (const char *const[]){name},
                                     .values = (const char *const[]){value},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    return s_text;
}

// a path of `size` bytes, the case's folder then one long name, past any folder that the system makes
static const char *long_path(unsigned long long size)
{
    static char s_long[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {s_long, sizeof(s_long), 0ULL};
    mmgr_line_put(&line, s_temporary);
    mmgr_line_ch(&line, '/');
    while (line.at < size)
    {
        mmgr_line_ch(&line, 'x');
    }
    (void)mmgr_line_finish(&line);
    return s_long;
}

// the account file of the raised job, as this process names it
static const char *account_path(void)
{
    static char s_path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {s_path, sizeof(s_path), 0ULL};
    mmgr_line_put(&line, s_temporary);
    mmgr_line_put(&line, "/orior-raised/tessera-");
    mmgr_line_decimal(&line, cli_process_own(), 0u);
    mmgr_line_put(&line, ".txt");
    (void)mmgr_line_finish(&line);
    return s_path;
}

void setUp(void)
{
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_begun();
    cli_unity_folder("tessera_service", s_root);
    cli_unity_folder("tessera_service/src/cu/engine/runtime/daemon/service", folder);
    cli_unity_folder("tessera_temp", s_temporary);
    s_said[0] = '\0';
    s_why = (VerbaLinea){s_why_buf, sizeof(s_why_buf), 0ULL};
    s_starts = 1;
    s_printed = "";
    s_printed_size = 0ULL;
    s_printed_at = 0ULL;
    s_piece = 4096ULL;
    s_exit = 0LL;
    s_bash_found = 1;
    s_own_found = 1;
    s_held = 0;
    s_raised_runs = 1;
    s_account = "tessera: service started\nlast line\n";
    s_raised_code = 0LL;
    s_account_path[0] = '\0';
    s_raised_done = 1;
    s_raised_says = NULL;
    s_raised_why = "";
}

void tearDown(void)
{
}

// ---- cli_tessera_service_said and cli_tessera_service_path ----

void test_a_job_says_its_text(void)
{
    const CliTesseraServiceCfg job = job_of("start", s_root);
    cli_tessera_service_said(&job, "hello");
    TEST_ASSERT_EQUAL_STRING("|hello", s_said);
}

void test_a_part_of_the_tree_is_joined_to_its_root_or_refused_where_too_long(void)
{
    char path[CLI_PATH_MAX_LEN];
    const CliTesseraServiceCfg job = job_of("start", "/tree");
    TEST_ASSERT_TRUE(cli_tessera_service_path(&(CliTesseraServicePathCfg){.job = &job, .part = "a/b", .path = path}));
    TEST_ASSERT_EQUAL_STRING("/tree/a/b", path);
    const char *const root = long_path(CLI_PATH_MAX_LEN);
    const CliTesseraServiceCfg far = job_of("start", root);
    TEST_ASSERT_FALSE(cli_tessera_service_path(&(CliTesseraServicePathCfg){.job = &far, .part = "a", .path = path}));
    (void)mmgr_line_finish(&s_why);
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.path-orior-s-tree", "root", root), s_why_buf);
}

// ---- cli_tessera_service_ran ----

void test_a_program_s_words_are_said_then_each_line_it_prints(void)
{
    static const char s_lines[] = "one\r\r\ntwo\n\nthree";
    s_printed = s_lines;
    s_printed_size = sizeof(s_lines) - 1u;
    s_piece = 3ULL;
    s_exit = 4LL;
    const char *const words[3] = {"/bin/echo", "hi", NULL};
    TEST_ASSERT_EQUAL_INT64(4LL, ran(words));
    TEST_ASSERT_EQUAL_STRING("|  $ /bin/echo hi|start|one|two||three", s_said);
}

void test_a_line_past_the_room_is_said_in_parts(void)
{
    static char s_long[1100];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'y', .bytes = sizeof(s_long)});
    s_printed = s_long;
    s_printed_size = sizeof(s_long);
    const char *const words[2] = {"/bin/yes", NULL};
    TEST_ASSERT_EQUAL_INT64(0LL, ran(words));
    char expected[1200];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_put(&line, "|  $ /bin/yes|start|");
    for (unsigned int at = 0u; at < 1023u; at += 1u)
    {
        mmgr_line_ch(&line, 'y');
    }
    mmgr_line_ch(&line, '|');
    for (unsigned int at = 1023u; at < sizeof(s_long); at += 1u)
    {
        mmgr_line_ch(&line, 'y');
    }
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_said);
}

void test_a_program_s_output_is_kept_whole_where_it_is_asked_for_and_cut_to_its_room(void)
{
    s_printed = "abc\ndef\n";
    s_printed_size = 8ULL;
    const CliTesseraServiceCfg job = job_of("start", s_root);
    const char *const words[2] = {"/bin/cat", NULL};
    char out[6];
    TEST_ASSERT_EQUAL_INT64(0LL, cli_tessera_service_ran(&(CliTesseraServiceRunCfg){
                                     .job = &job, .words = words, .out = out, .capacity = sizeof(out)}));
    TEST_ASSERT_EQUAL_STRING("abc\nd", out);
    TEST_ASSERT_EQUAL_STRING("|start", s_said);
}

void test_a_program_that_does_not_start_says_so_and_words_past_their_room_are_not_said(void)
{
    s_starts = 0;
    const char *const words[3] = {"/bin/missing", long_path(CLI_PATH_MAX_LEN), NULL};
    TEST_ASSERT_EQUAL_INT64(-1LL, ran(words));
    TEST_ASSERT_EQUAL_STRING("|start", s_said);
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.could-not-started", "words", "/bin/missing"), s_why_buf);
}

// ---- cli_tessera_service_asked ----

void test_a_job_that_is_not_one_of_the_jobs_is_refused(void)
{
    TEST_ASSERT_FALSE(asked("restart"));
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.tessera-takes", "jobs", CLI_TESSERA_SERVICE_JOBS),
                             s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_said);
}

void test_a_tree_too_long_or_that_is_not_orior_s_is_refused(void)
{
    const char *const root = long_path(CLI_PATH_MAX_LEN - 8u);
    const CliTesseraServiceCfg far = job_of("start", root);
    TEST_ASSERT_FALSE(cli_tessera_service_asked(&far));
    (void)mmgr_line_finish(&s_why);
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.path-orior-s-tree", "root", root), s_why_buf);
    s_why.at = 0ULL;
    const CliTesseraServiceCfg other = job_of("start", s_temporary);
    TEST_ASSERT_FALSE(cli_tessera_service_asked(&other));
    (void)mmgr_line_finish(&s_why);
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.not-orior-s-tree", "root", s_temporary), s_why_buf);
}

void test_a_process_that_holds_the_rights_runs_the_job_itself_and_builds_nothing(void)
{
    s_held = 1;
    TEST_ASSERT_TRUE(asked("install"));
    TEST_ASSERT_EQUAL_STRING("|raised:|install", s_said);
}

void test_an_install_builds_the_daemon_then_runs_raised_and_says_its_account(void)
{
    TEST_ASSERT_TRUE(asked("install"));
    char expected[4096];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, cli_message("tessera-service.building"));
    mmgr_line_put(&line, "|  $ /bin/bash ");
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/src/cu/engine/runtime/daemon/build.sh|start|");
    mmgr_line_put(&line, cli_message("tessera-service.elevating"));
    mmgr_line_put(&line, "|raised-run|/usr/bin/imp|tessera-raised|install|");
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, account_path());
    mmgr_line_put(&line, "|tessera: service started|last line");
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_said);
    // the call removes the account's file once it says it
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = account_path()));
}

void test_a_stop_says_the_daemon_drains_and_a_start_does_not(void)
{
    TEST_ASSERT_TRUE(asked("stop"));
    CLI_TEST_ASSERT_CONTAINS(cli_message("tessera-service.draining"), s_said);
    CLI_TEST_ASSERT_NOT_CONTAINS(cli_message("tessera-service.building"), s_said);
    s_said[0] = '\0';
    TEST_ASSERT_TRUE(asked("start"));
    CLI_TEST_ASSERT_NOT_CONTAINS(cli_message("tessera-service.draining"), s_said);
}

void test_a_reinstall_whose_build_fails_installs_nothing(void)
{
    s_exit = 2LL;
    TEST_ASSERT_FALSE(asked("reinstall"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.daemon-s-build-failed"), s_why_buf);
    CLI_TEST_ASSERT_NOT_CONTAINS("raised-run", s_said);
}

void test_an_install_with_no_bash_or_a_build_script_past_its_room_builds_nothing(void)
{
    s_bash_found = 0;
    TEST_ASSERT_FALSE(asked("install"));
    TEST_ASSERT_EQUAL_STRING("no bash", s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    // A tree whose service folder takes the last byte that a path holds before its end. The build script's part is one
    // byte longer, and so its path does not fit
    s_bash_found = 1;
    s_why.at = 0ULL;
    _Static_assert(sizeof(CLI_TESSERA_SERVICE_SOURCES "/build.sh") == (sizeof(CLI_TESSERA_SERVICE_FILES) + 1u),
                   "the script's part is one byte longer than the service folder's");
    const unsigned long long root_size = CLI_PATH_MAX_LEN - 2u - CLI_UNITY_LENGTH(CLI_TESSERA_SERVICE_FILES);
    char full_root[CLI_PATH_MAX_LEN];
    VerbaLinea line = {full_root, sizeof(full_root), 0ULL};
    mmgr_line_put(&line, s_root);
    while (line.at < root_size)
    {
        mmgr_line_ch(&line, ((line.at % 200ULL) == 0ULL) ? '/' : 'd');
    }
    (void)mmgr_line_finish(&line);
    char deep[CLI_PATH_MAX_LEN];
    VerbaLinea deep_line = {deep, sizeof(deep), 0ULL};
    mmgr_line_put(&deep_line, full_root);
    mmgr_line_ch(&deep_line, '/');
    mmgr_line_put(&deep_line, CLI_TESSERA_SERVICE_FILES);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&deep_line));
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = deep));
    const CliTesseraServiceCfg job = job_of("install", full_root);
    TEST_ASSERT_FALSE(cli_tessera_service_asked(&job));
    (void)mmgr_line_finish(&s_why);
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.path-orior-s-tree", "root", full_root), s_why_buf);
}

// ---- tessera_service_raised_run ----

void test_a_raised_job_that_fails_or_never_runs_says_why(void)
{
    s_raised_code = 3LL;
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(message_of("tessera-service.tessera-failed", "job", "start"), s_why_buf);
    CLI_TEST_ASSERT_CONTAINS("|tessera: service started|last line", s_said);
    s_said[0] = '\0';
    s_why.at = 0ULL;
    s_raised_runs = 0;
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING("declined", s_why_buf);
    CLI_TEST_ASSERT_NOT_CONTAINS("service started", s_said);
}

void test_an_account_with_no_file_or_no_line_end_says_nothing_more(void)
{
    s_account = NULL;
    TEST_ASSERT_TRUE(asked("start"));
    const char *const end = s_said + CLI_UNITY_LENGTH(s_said) - CLI_UNITY_LENGTH(account_path());
    TEST_ASSERT_EQUAL_STRING(account_path(), end);
    s_said[0] = '\0';
    s_account = "no line end";
    TEST_ASSERT_TRUE(asked("start"));
    CLI_TEST_ASSERT_NOT_CONTAINS("no line end", s_said);
}

void test_an_account_whose_file_cannot_be_made_runs_nothing(void)
{
    // the search does not find orior's own program
    s_own_found = 0;
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.file-raised-job-s"), s_why_buf);
    TEST_ASSERT_EQUAL_STRING("", s_said);
    // a folder where the account's file goes
    s_own_found = 1;
    s_why.at = 0ULL;
    char folder[CLI_PATH_MAX_LEN];
    VerbaLinea line = {folder, sizeof(folder), 0ULL};
    mmgr_line_put(&line, "tessera_temp/orior-raised/tessera-");
    mmgr_line_decimal(&line, cli_process_own(), 0u);
    mmgr_line_put(&line, ".txt");
    (void)mmgr_line_finish(&line);
    char made[CLI_PATH_MAX_LEN];
    cli_unity_folder(folder, made);
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.file-raised-job-s"), s_why_buf);
    // a file where the account's folder goes
    cli_unity_folder("tessera_temp", s_temporary);
    cli_unity_file(s_temporary, "orior-raised", "a file");
    s_why.at = 0ULL;
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.file-raised-job-s"), s_why_buf);
    CLI_TEST_ASSERT_NOT_CONTAINS("raised-run", s_said);
}

void test_a_temp_folder_too_long_for_the_account_runs_nothing(void)
{
    char base[CLI_PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = base, .src = s_temporary, .bytes = CLI_UNITY_LENGTH(s_temporary) + 1ULL});
    // the folder fits and the account does not
    const char *const fits = long_path(CLI_PATH_MAX_LEN - 16u);
    memor.cpy(&(MemoriaCfg){.dst = s_temporary, .src = fits, .bytes = CLI_UNITY_LENGTH(fits) + 1ULL});
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.file-raised-job-s"), s_why_buf);
    // the folder does not fit either
    memor.cpy(&(MemoriaCfg){.dst = s_temporary, .src = base, .bytes = CLI_UNITY_LENGTH(base) + 1ULL});
    const char *const over = long_path(CLI_PATH_MAX_LEN - 4u);
    memor.cpy(&(MemoriaCfg){.dst = s_temporary, .src = over, .bytes = CLI_UNITY_LENGTH(over) + 1ULL});
    s_why.at = 0ULL;
    TEST_ASSERT_FALSE(asked("start"));
    TEST_ASSERT_EQUAL_STRING(cli_message("tessera-service.file-raised-job-s"), s_why_buf);
    CLI_TEST_ASSERT_NOT_CONTAINS("raised-run", s_said);
}

// ---- cli_tessera_service_program and tessera_service_account_line ----

// the raised program run with `job`, its account at the case's file: what it answers, the account into `account`
static int raised_program(const char *job, char *account)
{
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_temporary, .relative = "account.txt", .joined = path);
    const char *const words[4] = {"tessera-raised", job, s_root, path};
    const int code = cli_tessera_service_program(words, 4u);
    const unsigned long long size = qry_member_file_read(path, (unsigned char *)account, 4095ULL);
    account[(size < 4096ULL) ? size : 0ULL] = '\0';
    return code;
}

void test_a_raised_job_writes_each_line_it_says_to_its_account(void)
{
    s_raised_says = "done";
    char account[4096];
    TEST_ASSERT_EQUAL_INT(0, raised_program("start", account));
    TEST_ASSERT_EQUAL_STRING("raised:\nstart\ndone\n", account);
}

void test_a_raised_job_that_is_not_one_of_the_jobs_writes_why(void)
{
    char account[4096];
    TEST_ASSERT_EQUAL_INT(1, raised_program("restart", account));
    char expected[1024];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_put(&line, message_of("tessera-service.tessera-takes", "jobs", CLI_TESSERA_SERVICE_JOBS));
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, account);
}

void test_a_raised_job_that_fails_writes_why_or_that_it_failed(void)
{
    s_raised_done = 0;
    s_raised_why = "no service";
    char account[4096];
    TEST_ASSERT_EQUAL_INT(1, raised_program("stop", account));
    TEST_ASSERT_EQUAL_STRING("raised:\nstop\nno service\n", account);
    s_raised_why = "";
    TEST_ASSERT_EQUAL_INT(1, raised_program("stop", account));
    char expected[1024];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_put(&line, "raised:\nstop\n");
    mmgr_line_put(&line, message_of("tessera-service.tessera-failed", "job", "stop"));
    mmgr_line_ch(&line, '\n');
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, account);
}

void test_an_account_line_past_the_room_is_left_out(void)
{
    static char s_long[TESSERA_SERVICE_ACCOUNT_BYTES + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'z', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    s_raised_says = s_long;
    char account[4096];
    TEST_ASSERT_EQUAL_INT(0, raised_program("start", account));
    TEST_ASSERT_EQUAL_STRING("raised:\nstart\n", account);
}
