// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_writer.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/query/src/runs/writer.c
//
// The cases hold the query's programs and the writer. Every role has a readable name. The query finds the C compiler on
// the PATH, and it looks for a program beside nvcc. Where it does not find a program, it reports the program by its
// name. A run starts, the writer writes it and reads it, and the run stops. The run tees the output of a program into
// itself
#include "includes/file_defs/qry/writer/qry_member.h"
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/query/src/query_internal.h"
#include "ui/query/src/tools/tools_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Where s_stand is 1, stand-ins take the member's calls into the run, the environment, the processes, the terminal and
// the pause. Each is then a step by a name, and the step named in s_refused fails. Where s_stand is 0, each calls the
// tree's own, and a run of the tree's own writer lives through them

// the steps taken, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// Whether the stand-ins answer, and the step that fails, NULL for none. Then the .qry of the run that this process is
// a member of, NULL for none, and whether a writer runs. Last, the output of a program
static int s_stand;
static const char *s_refused;
static const char *s_member_of;
static int s_writer_running;
static const char *s_output;
static unsigned long long s_output_at;

// the step `step` taken: whether it fails
static int refused(const char *step)
{
    called(step);
    return (s_refused != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
}

static int writer_runs_given(const char *path)
{
    return s_stand ? s_writer_running : qry_member_writer_runs(path);
}

static QryShared *joined_given(const char *path)
{
    static unsigned long long s_shared;
    if (!s_stand)
    {
        return qry_member_joined(path);
    }
    return refused("join") ? NULL : (QryShared *)(void *)&s_shared;
}

static const char *path_given(void)
{
    return s_stand ? s_member_of : qry_member_path();
}

static void parted_given(void)
{
    if (!s_stand)
    {
        qry_member_parted();
        return;
    }
    called("parted");
}

static void stopped_given(void)
{
    if (!s_stand)
    {
        qry_member_stopped();
        return;
    }
    called("stopped");
}

static unsigned long long append_given(const char *name, const void *blob, unsigned long long blob_length,
                                       unsigned int priority)
{
    if (!s_stand)
    {
        return qry_member_append(name, blob, blob_length, priority);
    }
    called("append");
    called(name);
    return refused("appended") ? 0ULL : blob_length;
}

static unsigned long long settled_given(void)
{
    if (!s_stand)
    {
        return qry_member_settled();
    }
    called("settled");
    return 0ULL;
}

static unsigned long long filed_given(const char *path, const void *bytes, unsigned long long size)
{
    if (!s_stand)
    {
        return qry_member_filed(path, bytes, size);
    }
    (void)path;
    (void)bytes;
    called("filed");
    return refused("written") ? 0ULL : size;
}

// whether a program of the run filed the file that the writer leaves
static int s_filed_by_program;

static int file_name_given(const char *path, char *name, size_t room)
{
    if (!s_stand)
    {
        return qry_member_file_name(path, name, room);
    }
    called("named");
    name[0] = '\0';
    return 1;
}

static int latest_given(const char *name, const QryRecord **record, unsigned long long *place)
{
    if (!s_stand)
    {
        return qry_member_latest(name, record, place);
    }
    called("latest");
    return s_filed_by_program;
}

static int environment_given(const QueryNameCtx *args)
{
    if (!s_stand)
    {
        return query_environment_set(args);
    }
    called(args->name);
    return 1;
}

static int start_given(const QueryStartedCtx *args)
{
    if (!s_stand)
    {
        return query_process_start(args);
    }
    args->started->process = 7ULL;
    s_output_at = 0ULL;
    return !refused("start");
}

// the output in pieces of up to four bytes
static unsigned long long piece_given(const QueryProcessPieceCtx *args)
{
    if (!s_stand)
    {
        return query_process_read(args);
    }
    const unsigned long long left = CLI_UNITY_LENGTH(s_output) - s_output_at;
    const unsigned long long piece = (left < 4ULL) ? left : 4ULL;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_output + s_output_at, .bytes = (size_t)piece});
    s_output_at += piece;
    return piece;
}

static long long wait_given(const QueryProcessCtx *args)
{
    if (!s_stand)
    {
        return query_process_wait(args);
    }
    called("wait");
    return 6LL;
}

static void terminal_given(const QueryErrorsCtx *args)
{
    if (!s_stand)
    {
        query_terminal_write(args);
        return;
    }
    called("terminal");
}

static void pause_given(const QueryMillisecondsCtx *args)
{
    if (!s_stand)
    {
        query_pause(args);
    }
}

static const QueryNameNsTable s_test_environment = {.environment_set = environment_given};
static const QueryStartedNs s_test_start = {.process_start = start_given};
static const QueryProcessPieceNs s_test_piece = {.process_read = piece_given};
static const QueryProcessNs s_test_wait = {.process_wait = wait_given};
static const QueryErrorsNs s_test_terminal = {.terminal_write = terminal_given, .terminal_sink = query_terminal_sink};
static const QueryMillisecondsNs s_test_pause = {.pause = pause_given};

// the source compiled here, with the test's member calls and steps
#define qry_member_writer_runs writer_runs_given
#define qry_member_joined joined_given
#define qry_member_path path_given
#define qry_member_parted parted_given
#define qry_member_stopped stopped_given
#define qry_member_append append_given
#define qry_member_settled settled_given
#define qry_member_filed filed_given
#define qry_member_file_name file_name_given
#define qry_member_latest latest_given
#define query_name_internal s_test_environment
#define query_started_internal s_test_start
#define query_process_piece_internal s_test_piece
#define query_process_internal s_test_wait
#define query_errors_internal s_test_terminal
#define query_milliseconds_internal s_test_pause
#include "ui/query/src/runs/writer.c"
#undef qry_member_writer_runs
#undef qry_member_joined
#undef qry_member_path
#undef qry_member_parted
#undef qry_member_stopped
#undef qry_member_append
#undef qry_member_settled
#undef qry_member_filed
#undef qry_member_file_name
#undef qry_member_latest
#undef query_name_internal
#undef query_started_internal
#undef query_process_piece_internal
#undef query_process_internal
#undef query_errors_internal
#undef query_milliseconds_internal

// What a run's life showed, read once for the process
typedef struct
{
    int run_result;
    int running_before_start;
    int started;
    int ready;
    int joined;
    int record_read;
    int absent_read;
    int running_after_stop;
    int read_after_stop;
    int patterns_read;
    char whole[64];
    unsigned long long full_size;
} WriterRun;

static char s_root[QUERY_PATH_MAX_LEN];

static QueryPrograms s_programs;

static WriterRun s_life;

static char s_error[1024];

// a printed line discarded
static void print_discarded(const CliEachLineSizeCfg *args)
{
    (void)args;
}

// the folder of `path`, its last part cut, into `folder`, QUERY_PATH_MAX_LEN bytes
static void folder_of(const char *path, char *folder)
{
    memor.cpy(&(MemoriaCfg){.dst = folder, .src = path, .bytes = CLI_UNITY_LENGTH(path) + 1ULL});
    char *cut = folder + CLI_UNITY_LENGTH(folder);
    while ((cut > folder) && (cut[-1] != '/') && (cut[-1] != '\\'))
    {
        cut -= 1;
    }
    cut[(cut > folder) ? -1 : 0] = '\0';
}

// the search finds nothing, and it reports each role by its name
static int nothing_found(const QueryEachRolePathCapacityErrMsgCfg *args)
{
    QueryRole role = args->role;
    args->path[0] = '\0';
    mmgr_line_put(args->err_msg, EMBED_CALL(query_table.role_name, QueryCfg, .role = role));
    mmgr_line_put(args->err_msg, " is not found");
    return 0;
}

// the tree's root in s_root with forward slashes. Where the search finds no tree, the test stops as ignored
static void tree_required(void)
{
    char found[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1ULL});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
}

// a writer built into build/query_test/`name`, its run's .qry there; the test ignored where there is no C compiler
static void writer_built(const char *name, char *out, QueryWriter *writer)
{
    char compiler[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    tree_required();
    if (!EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                    .role = QUERY_ROLE_C, .path = compiler, .capacity = sizeof(compiler), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no C compiler to build the writer with");
    }
    char under[QUERY_PATH_MAX_LEN];
    VerbaLinea line = {under, sizeof(under), 0ULL};
    mmgr_line_put(&line, "build/query_test/");
    mmgr_line_put(&line, name);
    (void)mmgr_line_finish(&line);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = under, .joined = out);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = out);
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = out));
    memor.set(&(MemoriaCfg){.dst = writer, .val = 0, .bytes = sizeof(*writer)});
    err_msg.at = 0ULL;
    const int built = EMBED_CALL(query_name_capacity_internal.tool_built_into, QueryNameCapacityCtx, .root = s_root,
                                 .programs = &s_programs, .name = "orior_qry_writer", .out_text = out,
                                 .binary = writer->binary, .capacity = sizeof(writer->binary), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    // where the build fails, the message gives the build's own error
    TEST_ASSERT_TRUE_MESSAGE(built, s_error);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = out, .relative = "query1-test.qry", .joined = writer->qry);
    memor.cpy(&(MemoriaCfg){.dst = writer->top, .src = s_root, .bytes = CLI_UNITY_LENGTH(s_root) + 1ULL});
    writer->path = s_programs.run_path(s_programs.context);
}

// whether the latest record `name` of the run contains `text`
static int latest_is(const QueryWriter *writer, const char *name, const char *text)
{
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    return EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = writer, .name = name,
                      .bytes_u8s = &bytes, .size_pointer = &size) &&
           (size == CLI_UNITY_LENGTH(text)) &&
           (memor.cmp(&(MemoriaCfg){.src = bytes, .other = text, .bytes = size}) == 0);
}

// a run started, written, read and stopped, once for the process, what it showed in s_life
static void run_lived(void)
{
    static QueryWriter s_writer;
    if (s_life.run_result)
    {
        return;
    }
    char out[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    writer_built("writer", out, &s_writer);
    s_life.run_result = 1;
    s_life.running_before_start = EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_writer);
    unsigned long long process = 0ULL;
    s_life.started = EMBED_CALL(query_writer_internal.writer_start, QueryWriterCtx, .writer = &s_writer,
                                .process_u64s = &process, .err_msg = &err_msg);
    s_life.ready = EMBED_CALL(query_writer_internal.writer_init, QueryWriterCtx, .writer = &s_writer) &&
                   EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_writer);
    s_life.joined =
        EMBED_CALL(query_err_msg_writer_internal.writer_join, QueryErrMsgWriterCtx, .writer_out = &s_writer);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_writer, .name = "a.txt",
                     .bytes = "one\ntwo\n", .size = 8ULL, .priority = QRY_ORDINARY, .err_msg = &err_msg);
    s_life.record_read = latest_is(&s_writer, "a.txt", "one\ntwo\n");
    const unsigned char *bytes = NULL;
    unsigned long long size = 0ULL;
    s_life.absent_read = EMBED_CALL(query_count_name_internal.writer_latest, QueryCountNameCtx, .writer = &s_writer,
                                    .name = "none.txt", .bytes_u8s = &bytes, .size_pointer = &size);
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &s_writer);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx, .writer_out = &s_writer,
                     .err_msg = &err_msg);
    PlatformProgram waited = {process, 0ULL};
    (void)EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &waited);
    s_life.running_after_stop = EMBED_CALL(query_writer_internal.writer_runs, QueryWriterCtx, .writer = &s_writer);
    s_life.read_after_stop = latest_is(&s_writer, "a.txt", "one\ntwo\n");
    VerbaLinea line = {s_life.whole, sizeof(s_life.whole), 0ULL};
    s_life.patterns_read = EMBED_CALL(query_count_name_internal.writer_read, QueryCountNameCtx, .writer = &s_writer,
                                      .name = "a.txt", .joined = &line);
    s_life.full_size = line.at;
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = out);
}

void setUp(void)
{
    cli_unity_begun();
    s_programs = query_on_path();
    s_stand = 0;
    s_refused = NULL;
    s_member_of = NULL;
    s_writer_running = 0;
    s_filed_by_program = 0;
    s_output = "";
    s_output_at = 0ULL;
    s_calls[0] = '\0';
}

void tearDown(void)
{
}

void test_the_c_compiler_is_found_on_the_path_or_reported(void)
{
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    const int found = EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                                 .role = QUERY_ROLE_C, .path = path, .capacity = sizeof(path), .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    if (found)
    {
        TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = path));
    }
    else
    {
        CLI_TEST_ASSERT_CONTAINS("the C compiler", s_error);
    }
}

void test_a_program_adjacent_nvcc_is_looked_for_adjacent_it(void)
{
    char nvcc[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    if (!EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                    .role = QUERY_ROLE_NVCC, .path = nvcc, .capacity = sizeof(nvcc), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no nvcc is found");
    }
    char nvdisasm[QUERY_PATH_MAX_LEN];
    char real[QUERY_PATH_MAX_LEN];
    char one[QUERY_PATH_MAX_LEN];
    char other[QUERY_PATH_MAX_LEN];
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                                .role = QUERY_ROLE_NVDISASM, .path = nvdisasm, .capacity = sizeof(nvdisasm),
                                .err_msg = &err_msg));
    // the folder of nvcc's real file, which a link to nvcc points into
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = nvcc,
                                .full = real, .capacity = sizeof(real)));
    folder_of(real, one);
    folder_of(nvdisasm, other);
    TEST_ASSERT_EQUAL_STRING(one, other);
}

void test_a_missing_program_is_reported_by_its_name(void)
{
    const QueryPrograms nothing = {nothing_found, NULL, NULL};
    char path[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(nothing.program, QueryEachRolePathCapacityErrMsgCfg, .context = nothing.context,
                                 .role = QUERY_ROLE_PYTHON, .path = path, .capacity = sizeof(path),
                                 .err_msg = &err_msg));
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&err_msg));
    TEST_ASSERT_EQUAL_STRING("python is not found", s_error);
}

void test_no_writer_runs_before_it_is_started(void)
{
    run_lived();
    TEST_ASSERT_FALSE(s_life.running_before_start);
}

void test_the_writer_starts_and_comes_ready(void)
{
    run_lived();
    TEST_ASSERT_TRUE(s_life.started);
    TEST_ASSERT_TRUE(s_life.ready);
}

void test_this_process_joins_the_run(void)
{
    run_lived();
    TEST_ASSERT_TRUE(s_life.joined);
}

void test_a_record_is_read_back(void)
{
    run_lived();
    TEST_ASSERT_TRUE(s_life.record_read);
}

void test_a_record_not_written_is_not_read(void)
{
    run_lived();
    TEST_ASSERT_FALSE(s_life.absent_read);
}

void test_the_writer_stops(void)
{
    run_lived();
    TEST_ASSERT_FALSE(s_life.running_after_stop);
}

void test_a_record_is_read_from_the_qry_once_the_writer_stopped(void)
{
    run_lived();
    TEST_ASSERT_TRUE(s_life.read_after_stop);
}

void test_a_name_is_read_complete_as_written(void)
{
    run_lived();
    TEST_ASSERT_TRUE(s_life.patterns_read);
    CLI_TEST_ASSERT_TEXT("one\ntwo\n", s_life.whole, s_life.full_size);
}

void test_a_programs_exit_code_and_output_are_teed_into_the_run(void)
{
    static QueryWriter s_writer;
    static char s_console[4096];
    char out[QUERY_PATH_MAX_LEN];
    char python[QUERY_PATH_MAX_LEN];
    VerbaLinea err_msg = {s_error, sizeof(s_error), 0ULL};
    writer_built("tee", out, &s_writer);
    if (!EMBED_CALL(s_programs.program, QueryEachRolePathCapacityErrMsgCfg, .context = s_programs.context,
                    .role = QUERY_ROLE_PYTHON, .path = python, .capacity = sizeof(python), .err_msg = &err_msg))
    {
        TEST_IGNORE_MESSAGE("no Python to tee with");
    }
    unsigned long long process = 0ULL;
    err_msg.at = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(query_writer_internal.writer_start, QueryWriterCtx, .writer = &s_writer,
                                .process_u64s = &process, .err_msg = &err_msg));
    TEST_ASSERT_TRUE(EMBED_CALL(query_writer_internal.writer_init, QueryWriterCtx, .writer = &s_writer));
    TEST_ASSERT_TRUE(
        EMBED_CALL(query_err_msg_writer_internal.writer_join, QueryErrMsgWriterCtx, .writer_out = &s_writer));
    QueryContext context = {s_root, &s_programs, {print_discarded, NULL}, QUERY_LEAVE_ALL, query_terminal(), {{0}},
                            0u,     ""};
    const char *const words[4] = {python, "-c", "import sys; print('out'); print('err', file=sys.stderr); sys.exit(3)",
                                  NULL};
    long long code = 0LL;
    err_msg.at = 0ULL;
    const int teed =
        EMBED_CALL(query_words_name_internal.writer_tee, QueryWordsNameCtx, .writer = &s_writer, .context = &context,
                   .name = "teed", .words = words, .code = &code, .err_msg = &err_msg);
    VerbaLinea console = {s_console, sizeof(s_console), 0ULL};
    // the tee writes a piece at a time, a blob each: every blob joined is the console
    (void)EMBED_CALL(query_count_name_internal.writer_read, QueryCountNameCtx, .writer = &s_writer,
                     .name = "teed.console", .joined = &console);
    (void)mmgr_line_finish(&console);
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &s_writer);
    err_msg.at = 0ULL;
    (void)EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx, .writer_out = &s_writer,
                     .err_msg = &err_msg);
    PlatformProgram waited = {process, 0ULL};
    (void)EMBED_CALL(query_process_internal.process_wait, QueryProcessCtx, .process_out = &waited);
    (void)EMBED_CALL(query_path_seconds_internal.remove, QueryPathSecondsCtx, .path = out);
    TEST_ASSERT_TRUE(teed);
    TEST_ASSERT_EQUAL_INT64(3LL, code);
    CLI_TEST_ASSERT_CONTAINS("out", s_console);
    CLI_TEST_ASSERT_CONTAINS("err", s_console);
}

// ---- the writer's calls with the stand-ins ----

// the writer of the run at runs/r.qry, a member of it as `member`
static QueryWriter s_stood;
static char s_why[CLI_ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, sizeof(s_why), 0ULL};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void stood_up(int member)
{
    s_stand = 1;
    s_calls[0] = '\0';
    s_refused = NULL;
    memor.set(&(MemoriaCfg){.dst = &s_stood, .val = 0, .bytes = sizeof(s_stood)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_stood.qry, .src = "runs/r.qry", .cap = sizeof(s_stood.qry)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_stood.binary, .src = "orior_qry_writer", .cap = 64u});
    s_stood.member = member;
    s_member_of = member ? "runs/r.qry" : NULL;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void test_a_writer_that_does_not_start_says_so(void)
{
    stood_up(0);
    unsigned long long process = 0ULL;
    TEST_ASSERT_TRUE(EMBED_CALL(query_writer_internal.writer_start, QueryWriterCtx, .writer = &s_stood,
                                .process_u64s = &process, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_UINT64(7ULL, process);
    TEST_ASSERT_EQUAL_STRING(" QRY QRY_TOP PATH start", s_calls);
    s_refused = "start";
    TEST_ASSERT_FALSE(EMBED_CALL(query_writer_internal.writer_start, QueryWriterCtx, .writer = &s_stood,
                                 .process_u64s = &process, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("the run's writer did not start: orior_qry_writer", why_read());
}

void test_a_writer_that_never_runs_is_not_ready(void)
{
    stood_up(0);
    TEST_ASSERT_FALSE(EMBED_CALL(query_writer_internal.writer_init, QueryWriterCtx, .writer = &s_stood));
    s_writer_running = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(query_writer_internal.writer_init, QueryWriterCtx, .writer = &s_stood));
    TEST_ASSERT_EQUAL_STRING(" terminal", s_calls);
}

void test_membership_is_the_run_this_process_is_in_or_one_it_joins_again(void)
{
    stood_up(1);
    TEST_ASSERT_TRUE(EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = &s_stood));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // another run took its place: the writer joins its own again
    s_member_of = "runs/other.qry";
    TEST_ASSERT_TRUE(EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = &s_stood));
    TEST_ASSERT_EQUAL_STRING(" join", s_calls);
    s_member_of = NULL;
    s_refused = "join";
    TEST_ASSERT_FALSE(EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = &s_stood));
    s_stood.member = 0;
    TEST_ASSERT_FALSE(EMBED_CALL(query_count_name_internal.writer_is_member, QueryCountNameCtx, .writer = &s_stood));
}

void test_a_writer_parts_from_its_run_only_while_it_is_the_one_this_process_is_in(void)
{
    stood_up(1);
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &s_stood);
    TEST_ASSERT_EQUAL_STRING(" parted", s_calls);
    TEST_ASSERT_EQUAL_INT(0, s_stood.member);
    stood_up(1);
    s_member_of = "runs/other.qry";
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &s_stood);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    stood_up(0);
    EMBED_CALL(query_err_msg_writer_internal.writer_part, QueryErrMsgWriterCtx, .writer_out = &s_stood);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_writer_stops_through_its_run_or_one_it_joins_for_it(void)
{
    stood_up(1);
    TEST_ASSERT_TRUE(EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx, .writer_out = &s_stood,
                                .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" stopped", s_calls);
    stood_up(0);
    TEST_ASSERT_TRUE(EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx, .writer_out = &s_stood,
                                .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" join stopped parted", s_calls);
    stood_up(0);
    s_refused = "join";
    TEST_ASSERT_FALSE(EMBED_CALL(query_err_msg_writer_internal.writer_stop, QueryErrMsgWriterCtx,
                                 .writer_out = &s_stood, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("no writer runs runs/r.qry", why_read());
}

void test_an_append_or_a_file_goes_through_the_run_this_process_is_in(void)
{
    stood_up(1);
    TEST_ASSERT_TRUE(EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_stood,
                                .name = "a.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &s_stood,
                                .path = "f.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" append a.txt appended settled filed written settled", s_calls);
    s_refused = "appended";
    TEST_ASSERT_FALSE(EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_stood,
                                 .name = "a.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("a.txt was not appended to the run", why_read());
    s_refused = "written";
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &s_stood,
                                 .path = "f.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("f.txt was not written through the run's writer", why_read());
}

void test_an_append_or_a_file_outside_a_run_says_so(void)
{
    stood_up(0);
    s_refused = "join";
    TEST_ASSERT_FALSE(EMBED_CALL(query_name_bytes_internal.writer_append, QueryNameBytesCtx, .writer = &s_stood,
                                 .name = "a.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("a.txt: this process is a member of no run", why_read());
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_bytes_size_internal.writer_file, QueryPathBytesSizeCtx, .writer = &s_stood,
                                 .path = "f.txt", .bytes = "x", .size = 1ULL, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("f.txt: this process is a member of no run", why_read());
}

void test_a_file_left_goes_through_the_run_as_it_is_on_the_disk(void)
{
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("writer_leave", folder);
    cli_unity_file(folder, "left.txt", "left");
    char path[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = folder, .relative = "left.txt", .joined = path);
    stood_up(1);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.writer_leave, QueryPathBytesSizeCtx, .writer = &s_stood,
                                .path = path, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" named latest filed written settled", s_calls);
    s_err.at = 0ULL;
    TEST_ASSERT_FALSE(EMBED_CALL(query_path_bytes_size_internal.writer_leave, QueryPathBytesSizeCtx, .writer = &s_stood,
                                 .path = "/no/such/left.txt", .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING("/no/such/left.txt: it could not be read", why_read());
}

void test_a_file_left_that_a_program_of_the_run_filed_keeps_its_record(void)
{
    stood_up(1);
    s_filed_by_program = 1;
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.writer_leave, QueryPathBytesSizeCtx, .writer = &s_stood,
                                .path = "/no/such/engine.tsv", .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" named latest", s_calls);
}

// a program teed by `name` with the words `program`: whether it ran, its code into `code`
static int teed_of(const char *name, long long *code)
{
    static const char *const s_words[2] = {"program", NULL};
    QueryContext context;
    memor.set(&(MemoriaCfg){.dst = &context, .val = 0, .bytes = sizeof(context)});
    context.root = "/tree";
    s_err.at = 0ULL;
    return EMBED_CALL(query_words_name_internal.writer_tee, QueryWordsNameCtx, .writer = &s_stood, .context = &context,
                      .name = name, .words = s_words, .code = code, .err_msg = &s_err);
}

void test_a_teed_programs_output_goes_to_the_terminal_and_the_run_a_piece_at_a_time(void)
{
    long long code = 0LL;
    stood_up(1);
    s_output = "abcdef";
    TEST_ASSERT_TRUE(teed_of("job", &code));
    TEST_ASSERT_EQUAL_INT64(6LL, code);
    TEST_ASSERT_EQUAL_STRING(" QRY QRY_TOP PATH start terminal append job.console appended terminal append "
                             "job.console appended wait settled",
                             s_calls);
}

void test_a_tee_that_cannot_start_or_name_its_console_runs_nothing(void)
{
    long long code = 0LL;
    stood_up(1);
    s_refused = "start";
    TEST_ASSERT_FALSE(teed_of("job", &code));
    TEST_ASSERT_EQUAL_STRING("program: it could not be started", why_read());
    // a name with no room left for `.console` after it
    static char s_long[QRY_NAME_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'n', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    stood_up(1);
    TEST_ASSERT_FALSE(teed_of(s_long, &code));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    stood_up(0);
    s_refused = "join";
    TEST_ASSERT_FALSE(teed_of("job", &code));
    TEST_ASSERT_EQUAL_STRING("job: this process is a member of no run", why_read());
}
