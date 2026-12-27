// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_query_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/program/command_line/query_commands.c
//
// Its cases come from the first suite test_query_words.
//
// test_query_words.c: the words of `imp protocol`. The list names every loop once. The words give the leave. A loop
// that has no program reports it and starts no run. An unknown command gets a refusal with the list. The table's whole
// names are those with every type.
//
// The steps run the protocol in order. The cross accepts the base word and no other.
// The readings of a table differ from a pull. nvcc gives the version and the architectures. The query reads its words
// and reports a file that is not there. The writers read their words
#include "includes/base/callback_cfg/callback_cfg.h"
#include "includes/base/system_calls/query_internal.h"
#include "includes/base/system_calls/query_loops.h"
#include "includes/compute/learn/tables_internal.h"
#include "includes/file_defs/qry/writer/qry_member.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- stand-ins ----
//
// Stand-ins take the member's run and the runs that start, join and end. They also take the tools, the writer, the
// environment, the processes, the loops, the terminal and the pool. Each stand-in is a step by a name, and the step
// named in s_refused fails

// the steps taken, each a word after a space
static char s_calls[4096];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `word` is among the steps taken
static int called_any(const char *word)
{
    return cellul.find(&(CatenaFinitaCfg){.src = s_calls,
                                          .cap = EMBED_SIZEOF(s_calls),
                                          .other = word,
                                          .other_cap = CLI_UNITY_LENGTH(word) + 1u}) != EMBED_NULL;
}

// The step that fails, EMBED_NULL for none. Then whether this process is a member of a run. Then the program's output
// in pieces and the code it ends with. Last, whether a terminal is there, and whether the pool refuses its temporary
// cell
static const char *s_refused;
static int s_member;
static const char *s_output;
static unsigned long long s_output_at;
static long long s_exit;
static int s_terminal;
static int s_temporary_refused;
// whether the case gives the loop's code, else the loops are the tree's own. Then that code, and the why of a loop
static int s_loop_given;
static int s_loop_code;
static const char *s_loop_why;
// the bytes that the last append took, and the tree that the last loop ran over
static unsigned long long s_appended;
static char s_loop_root[QUERY_PATH_MAX_LEN];

// the step `step` taken: whether it fails, with why into `err_msg` where the caller gives one
static int refused(const char *step, VerbaLinea *err_msg)
{
    called(step);
    const int fails =
        (s_refused != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = step, .other = s_refused, .cap = 64u});
    if (fails && (err_msg != EMBED_NULL))
    {
        mmgr_line_put(err_msg, "no ");
        mmgr_line_put(err_msg, step);
    }
    return fails;
}

static QryShared *member_run_given(void)
{
    static unsigned long long s_shared;
    return s_member ? (QryShared *)(void *)&s_shared : EMBED_NULL;
}

static unsigned long long member_append_given(const char *name, const void *blob, unsigned long long blob_length,
                                              unsigned int priority)
{
    (void)blob;
    (void)priority;
    called("member");
    called(name);
    s_appended = blob_length;
    return blob_length;
}

static int joining_given(const QueryErrMsgRootCtx *args)
{
    called("join");
    called(args->qry);
    return !refused("joined", args->err_msg);
}

static int run_start_given(const QueryFolderContextCtx *args)
{
    called("start");
    called(args->folder);
    return !refused("started", args->err_msg);
}

static int tool_build_given(const QueryNameCapacityCtx *args)
{
    called("tool");
    called(args->name);
    return !refused("built", args->err_msg);
}

static int append_given(const QueryNameBytesCtx *args)
{
    called("append");
    s_appended = args->size;
    return !refused(args->name, args->err_msg);
}

static int tee_given(const QueryWordsNameCtx *args)
{
    called("tee");
    called(args->name);
    *args->code = s_exit;
    return !refused("teed", args->err_msg);
}

static int environment_given(const QueryNameCtx *args)
{
    called(args->name);
    return 1;
}

static int process_start_given(const QueryStartedCtx *args)
{
    called((args->output == QUERY_OUTPUT_PIPED) ? "piped" : "own");
    s_output_at = 0ULL;
    return !refused("process", EMBED_NULL);
}

// the output in pieces of up to five bytes
static unsigned long long piece_given(const QueryProcessPieceCtx *args)
{
    const unsigned long long left = CLI_UNITY_LENGTH(s_output) - s_output_at;
    unsigned long long piece = (left < 5ULL) ? left : 5ULL;
    piece = (piece < args->capacity_u64) ? piece : args->capacity_u64;
    memor.cpy(&(MemoriaCfg){.dst = args->piece, .src = s_output + s_output_at, .bytes = (embed_word)piece});
    s_output_at += piece;
    return piece;
}

static long long wait_given(const QueryProcessCtx *args)
{
    (void)args;
    called("wait");
    return s_exit;
}

static int run_end_given(const QueryContextErrMsgRunCtx *args)
{
    called((args->leave == QUERY_LEAVE_NONE) ? "end-none" : "end");
    return !refused("ended", args->err_msg);
}

static int loop_given(const QueryLoopsContextErrMsgNameCfg *args)
{
    if (!s_loop_given)
    {
        return query_loop_run(args);
    }
    called("loop");
    called(args->name);
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_loop_root, .src = args->context->root, .cap = EMBED_SIZEOF(s_loop_root)});
    called((args->context->leave == QUERY_LEAVE_PROMPT) ? "prompt"
           : (args->context->leave == QUERY_LEAVE_NONE) ? "none"
                                                        : "all");
    mmgr_line_put(args->err_msg, s_loop_why);
    return s_loop_code;
}

static int terminal_given(void)
{
    return s_terminal;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses its temporary cell where s_temporary_refused
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_refused(embed_word size, const CellOwner *owner)
{
    return s_temporary_refused ? EMBED_NULL : pool_guard()->temporary_buf_alloc(size, owner);
}

static const QueryErrMsgRootNs s_test_joining = {.run_joining = joining_given};
static const QueryFolderContextNs s_test_folders = {.folder_init = query_folder_init, .run_start = run_start_given};
static const QueryNameCapacityNs s_test_tools = {
    .tool_build = tool_build_given, .tool_built_into = query_tool_built_into, .binary_name = query_binary_name};
static const QueryNameBytesNs s_test_append = {.writer_append = append_given};
static const QueryWordsNameNs s_test_tee = {.writer_tee = tee_given};
static const QueryNameNsTable s_test_environment = {.environment_set = environment_given};
static const QueryStartedNs s_test_start = {.process_start = process_start_given};
static const QueryProcessPieceNs s_test_piece = {.process_read = piece_given};
static const QueryProcessNs s_test_wait = {.process_wait = wait_given};
static const QueryContextErrMsgRunNs s_test_end = {.run_end = run_end_given, .run_stop = query_run_stop};
static const QueryLoopsContextErrMsgNameNs s_test_loops = {.loop_run = loop_given};

// the source compiled here, with the test's steps and guard
#define g_platform_guard s_test_guard
#define qry_member_run member_run_given
#define qry_member_append member_append_given
#define query_err_msg_root_internal s_test_joining
#define query_folder_context_internal s_test_folders
#define query_name_capacity_internal s_test_tools
#define query_name_bytes_internal s_test_append
#define query_words_name_internal s_test_tee
#define query_name_internal s_test_environment
#define query_started_internal s_test_start
#define query_process_piece_internal s_test_piece
#define query_process_internal s_test_wait
#define query_context_err_msg_run_internal s_test_end
#define query_loops_context_err_msg_name s_test_loops
#define query_terminal_is terminal_given
#include "includes/program/command_line/query_commands.c"
#undef g_platform_guard
#undef qry_member_run
#undef qry_member_append
#undef query_err_msg_root_internal
#undef query_folder_context_internal
#undef query_name_capacity_internal
#undef query_name_bytes_internal
#undef query_words_name_internal
#undef query_name_internal
#undef query_started_internal
#undef query_process_piece_internal
#undef query_process_internal
#undef query_context_err_msg_run_internal
#undef query_loops_context_err_msg_name
#undef query_terminal_is

static void commands_set_up(void);

static char s_root[QUERY_PATH_MAX_LEN];

static char s_printed[QUERY_LINE_MAX_LEN];

static unsigned long long s_printed_size;

static int s_ready;

static char s_error[1024];

// a line printed, recorded
static void line_recorded(const EachLineSizeCfg *args)
{
    VerbaLinea line = {s_printed, EMBED_SIZEOF(s_printed), 0ULL};
    mmgr_line_put_n(&line, args->line, args->size);
    s_printed_size = mmgr_line_finish(&line);
}

void setUp(void)
{
    char found[PATH_MAX_LEN];
    cli_unity_begun();
    commands_set_up();
    if (s_ready)
    {
        return;
    }
    if (!EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        TEST_IGNORE_MESSAGE("no tree is found");
    }
    memor.cpy(&(MemoriaCfg){.dst = s_root, .src = found, .bytes = CLI_UNITY_LENGTH(found) + 1u});
    for (char *at = s_root; at[0] != '\0'; at += 1)
    {
        at[0] = (at[0] == '\\') ? '/' : at[0];
    }
    s_ready = 1;
}

void tearDown(void)
{
}

void test_leave_is_read_off_the_words(void)
{
    const char *words[5] = {"turns", "--leave", "none", "--base", "a.cu"};
    unsigned int left = 5u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                .words_read = words, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                .err_msg = &err_msg));
    TEST_ASSERT_TRUE(sent);
    TEST_ASSERT_EQUAL_INT(QUERY_LEAVE_NONE, leave);
    TEST_ASSERT_EQUAL_UINT(3u, left);
    TEST_ASSERT_EQUAL_STRING("turns", words[0]);
    TEST_ASSERT_EQUAL_STRING("--base", words[1]);
    TEST_ASSERT_EQUAL_STRING("a.cu", words[2]);
}

void test_an_unknown_leave_is_refused(void)
{
    const char *bad[2] = {"--leave", "maybe"};
    unsigned int left = 2u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_FALSE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                 .words_read = bad, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                 .err_msg = &err_msg));
}

void test_no_leave_sent_is_none(void)
{
    const char *none[1] = {"turns"};
    unsigned int left = 1u;
    int sent = 0;
    QueryLeave leave = QUERY_LEAVE_ALL;
    VerbaLinea err_msg = {s_error, EMBED_SIZEOF(s_error), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                                .words_read = none, .count_pointer = &left, .supplied = &sent, .leave = &leave,
                                .err_msg = &err_msg));
    TEST_ASSERT_FALSE(sent);
}

void test_an_unknown_command_is_refused_with_the_list(void)
{
    static const char *const s_dance[1] = {"dance"};
    const QueryPrograms on_path = query_on_path();
    const QuerySink sink = {line_recorded, EMBED_NULL};
    s_printed_size = 0ULL;
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = ".", .programs = &on_path,
                                            .words = s_dance, .count = 1u, .sink = sink));
    CLI_TEST_ASSERT_CONTAINS("learn", s_printed);
    CLI_TEST_ASSERT_CONTAINS("sweep", s_printed);
}

void test_no_command_is_refused_with_the_list(void)
{
    const QueryPrograms on_path = query_on_path();
    const QuerySink sink = {line_recorded, EMBED_NULL};
    s_printed_size = 0ULL;
    TEST_ASSERT_LESS_THAN_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = ".", .programs = &on_path,
                                            .words = EMBED_NULL, .count = 0u, .sink = sink));
    CLI_TEST_ASSERT_CONTAINS("learn", s_printed);
}

// ---- the context's calls and the run of the words ----

// the case's context and run, and why a call failed
static QueryContext s_context;
static QueryRun s_run;
static char s_why[ERR_MSG_MAX_LEN];
static VerbaLinea s_err = {s_why, EMBED_SIZEOF(s_why), 0ULL};
static const unsigned char s_blob[2] = {'a', 'b'};

static const char *why_read(void)
{
    (void)mmgr_line_finish(&s_err);
    return s_why;
}

static void commands_set_up(void)
{
    s_calls[0] = '\0';
    s_refused = EMBED_NULL;
    s_member = 0;
    s_output = "";
    s_output_at = 0ULL;
    s_exit = 0LL;
    s_terminal = 0;
    s_temporary_refused = 0;
    s_loop_given = 0;
    s_loop_code = 0;
    s_loop_why = "";
    s_appended = 0ULL;
    s_console[0] = '\0';
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    memor.set(&(MemoriaCfg){.dst = &s_context, .val = 0, .bytes = EMBED_SIZEOF(s_context)});
    s_context.root = "/tree";
    s_context.sink = (QuerySink){line_recorded, EMBED_NULL};
    memor.set(&(MemoriaCfg){.dst = &s_run, .val = 0, .bytes = EMBED_SIZEOF(s_run)});
    s_printed[0] = '\0';
    s_printed_size = 0ULL;
    s_err.at = 0ULL;
    s_why[0] = '\0';
}

void test_a_line_goes_to_the_sink_and_to_the_members_run_as_its_console(void)
{
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = &s_context, .text = "a line");
    TEST_ASSERT_EQUAL_STRING("a line", s_printed);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_console, .src = "learn.console", .cap = EMBED_SIZEOF(s_console)});
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = &s_context, .text = "a line");
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_member = 1;
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = &s_context, .text = "a line");
    TEST_ASSERT_EQUAL_STRING(" member learn.console", s_calls);
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_appended);
    // a line past the room goes to the run cut at it, with its end of line
    static char s_long[QUERY_LINE_MAX_LEN + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    EMBED_CALL(query_text_internal.print, QueryTextCtx, .context = &s_context, .text = s_long);
    TEST_ASSERT_EQUAL_UINT64(QUERY_LINE_MAX_LEN + 1ULL, s_appended);
}

void test_a_folder_under_the_tree_is_joined_with_a_slash(void)
{
    char path[QUERY_PATH_MAX_LEN];
    EMBED_CALL(query_context_under_internal.at, QueryContextUnderCtx, .context_read = &s_context, .under = "a/b",
               .path_out = path);
    TEST_ASSERT_EQUAL_STRING("/tree/a/b", path);
}

// the run started under `folder`: whether it did
static int started(const char *folder)
{
    return EMBED_CALL(query_loops_context_run.context_start, QueryLoopsContextRunCfg, .context = &s_context,
                      .run_out = &s_run, .folder = folder, .err_msg = &s_err);
}

void test_a_run_starts_under_its_folder_or_joins_the_run_open(void)
{
    TEST_ASSERT_TRUE(started("build/x/qry"));
    TEST_ASSERT_EQUAL_STRING(" start /tree/build/x/qry started", s_calls);
    s_calls[0] = '\0';
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_context.open, .src = "open.qry", .cap = EMBED_SIZEOF(s_context.open)});
    TEST_ASSERT_TRUE(started("build/x/qry"));
    TEST_ASSERT_EQUAL_STRING(" join open.qry joined", s_calls);
    s_refused = "joined";
    TEST_ASSERT_FALSE(started("build/x/qry"));
}

void test_a_tool_is_built_by_its_name(void)
{
    char binary[QUERY_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_err_msg_context.context_tool, QueryLoopsErrMsgContextCfg,
                                .context_read = &s_context, .name = "orior_x", .binary = binary, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" tool orior_x built", s_calls);
}

// the context given two settings
static void settings_given(void)
{
    s_context.setting[0] = (QuerySetting){"one", s_blob, 2ULL};
    s_context.setting[1] = (QuerySetting){"two", s_blob, 1ULL};
    s_context.settings = 2u;
}

// a program's run through `call` with the words `program x`: whether it ran, its code into `code`
static int program_ran(int (*call)(const QueryLoopsContextErrMsgNameRunCfg *), long long *code)
{
    static const char *const s_words[3] = {"program", "x", EMBED_NULL};
    s_err.at = 0ULL;
    return call(&(QueryLoopsContextErrMsgNameRunCfg){
        .context = &s_context, .err_msg = &s_err, .name = "out.txt", .run = &s_run, .words = s_words, .code = code});
}

void test_a_teed_program_runs_after_the_settings_go_to_its_run(void)
{
    long long code = -1LL;
    settings_given();
    s_exit = 4LL;
    TEST_ASSERT_TRUE(program_ran(query_context_teed, &code));
    TEST_ASSERT_EQUAL_INT64(4LL, code);
    TEST_ASSERT_EQUAL_STRING(" append one append two tee out.txt teed", s_calls);
    s_calls[0] = '\0';
    s_refused = "two";
    TEST_ASSERT_FALSE(program_ran(query_context_teed, &code));
    TEST_ASSERT_FALSE(called_any("tee"));
}

void test_a_program_run_as_its_own_sets_the_runs_names_and_answers_its_code(void)
{
    long long code = -1LL;
    settings_given();
    s_exit = 2LL;
    TEST_ASSERT_TRUE(program_ran(query_context_run, &code));
    TEST_ASSERT_EQUAL_INT64(2LL, code);
    TEST_ASSERT_EQUAL_STRING(" append one append two QRY QRY_TOP PATH own process wait", s_calls);
    commands_set_up();
    settings_given();
    s_refused = "one";
    TEST_ASSERT_FALSE(program_ran(query_context_run, &code));
    TEST_ASSERT_FALSE(called_any("QRY"));
    commands_set_up();
    s_refused = "process";
    TEST_ASSERT_FALSE(program_ran(query_context_run, &code));
    TEST_ASSERT_EQUAL_STRING("program: it could not be started", why_read());
}

void test_a_dispatched_programs_output_goes_to_its_run_whole(void)
{
    long long code = -1LL;
    s_output = "the output of the program";
    s_exit = 1LL;
    TEST_ASSERT_TRUE(program_ran(query_context_dispatch, &code));
    TEST_ASSERT_EQUAL_INT64(1LL, code);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_output), s_appended);
    TEST_ASSERT_EQUAL_STRING(" QRY QRY_TOP PATH piped process wait append out.txt", s_calls);
    commands_set_up();
    s_output = "x";
    s_refused = "out.txt";
    TEST_ASSERT_FALSE(program_ran(query_context_dispatch, &code));
}

void test_a_dispatched_program_that_does_not_start_or_whose_output_is_not_stored_fails(void)
{
    long long code = -1LL;
    settings_given();
    s_refused = "one";
    TEST_ASSERT_FALSE(program_ran(query_context_dispatch, &code));
    TEST_ASSERT_FALSE(called_any("QRY"));
    commands_set_up();
    s_refused = "process";
    TEST_ASSERT_FALSE(program_ran(query_context_dispatch, &code));
    TEST_ASSERT_EQUAL_STRING("program: it could not be started", why_read());
    // no cell for the output: the program runs to its end, and the call refuses its output
    commands_set_up();
    s_output = "the output";
    s_exit = 3LL;
    s_temporary_refused = 1;
    TEST_ASSERT_FALSE(program_ran(query_context_dispatch, &code));
    TEST_ASSERT_EQUAL_INT64(3LL, code);
    TEST_ASSERT_EQUAL_UINT64(CLI_UNITY_LENGTH(s_output), s_output_at);
    TEST_ASSERT_EQUAL_STRING("program: its output could not be stored", why_read());
    TEST_ASSERT_FALSE(called_any("append"));
}

void test_a_run_ends_with_the_contexts_leave(void)
{
    s_context.leave = QUERY_LEAVE_NONE;
    TEST_ASSERT_TRUE(EMBED_CALL(query_loops_context_run.context_end, QueryLoopsContextRunCfg, .context = &s_context,
                                .run_out = &s_run, .err_msg = &s_err));
    TEST_ASSERT_EQUAL_STRING(" end-none ended", s_calls);
}

// the leave read off `count` `words`: 1, or 0 with why into s_why, the leave into `leave`
static int leave_read(const char **words, unsigned int count, QueryLeave *leave)
{
    unsigned int left = count;
    int sent = 0;
    s_err.at = 0ULL;
    return EMBED_CALL(query_loops_err_msg_words_count_input.leave_alloc, QueryLoopsErrMsgWordsCountInputCfg,
                      .words_read = words, .count_pointer = &left, .supplied = &sent, .leave = leave,
                      .err_msg = &s_err);
}

void test_each_leave_is_read_and_a_leave_with_no_word_is_refused(void)
{
    QueryLeave leave = QUERY_LEAVE_NONE;
    const char *all[2] = {"--leave", "all"};
    TEST_ASSERT_TRUE(leave_read(all, 2u, &leave));
    TEST_ASSERT_EQUAL_INT(QUERY_LEAVE_ALL, leave);
    const char *prompt[2] = {"--leave", "prompt"};
    TEST_ASSERT_TRUE(leave_read(prompt, 2u, &leave));
    TEST_ASSERT_EQUAL_INT(QUERY_LEAVE_PROMPT, leave);
    const char *bare[1] = {"--leave"};
    TEST_ASSERT_FALSE(leave_read(bare, 1u, &leave));
    TEST_ASSERT_EQUAL_STRING("--leave takes all, none or prompt", why_read());
}

// the words of `text`, split at each space, run: the code they answer
static int words_run(const char *text)
{
    static char s_text[256];
    static const char *s_words[16];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_text, .src = text, .cap = EMBED_SIZEOF(s_text)});
    unsigned int count = 0u;
    for (char *at = s_text; (at[0] != '\0') && (count < 16u);)
    {
        s_words[count] = at;
        count += 1u;
        while ((at[0] != ' ') && (at[0] != '\0'))
        {
            at += 1;
        }
        if (at[0] == ' ')
        {
            at[0] = '\0';
            at += 1;
        }
    }
    const QuerySink sink = {line_recorded, EMBED_NULL};
    s_printed[0] = '\0';
    return EMBED_CALL(query_table.run, QueryCfg, .root = "C:\\tree", .programs = EMBED_NULL, .words = s_words,
                      .count = count, .sink = sink);
}

void test_the_words_name_a_loop_with_its_leave_and_its_console(void)
{
    s_loop_given = 1;
    s_loop_code = 5;
    TEST_ASSERT_EQUAL_INT(5, words_run("learn turns"));
    TEST_ASSERT_EQUAL_STRING(" loop learn all", s_calls);
    TEST_ASSERT_EQUAL_STRING("learn.console", s_console);
    // the tree as the compilers take it, with forward slashes
    TEST_ASSERT_EQUAL_STRING("C:/tree", s_loop_root);
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    s_calls[0] = '\0';
    s_terminal = 1;
    TEST_ASSERT_EQUAL_INT(5, words_run("learn"));
    TEST_ASSERT_EQUAL_STRING(" loop learn prompt", s_calls);
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(5, words_run("learn --leave none"));
    TEST_ASSERT_EQUAL_STRING(" loop learn none", s_calls);
}

void test_a_loop_that_fails_prints_its_why_whole_or_as_much_as_fits(void)
{
    s_loop_given = 1;
    s_loop_code = -1;
    s_loop_why = "a reason";
    TEST_ASSERT_EQUAL_INT(-1, words_run("learn"));
    TEST_ASSERT_EQUAL_STRING("a reason", s_printed);
    // a failure with no why prints nothing
    s_loop_why = "";
    TEST_ASSERT_EQUAL_INT(-1, words_run("learn"));
    TEST_ASSERT_EQUAL_STRING("", s_printed);
    // a why past the line's room prints as much as the line holds
    static char s_long[QUERY_LINE_MAX_LEN + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'w', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    s_loop_why = s_long;
    TEST_ASSERT_EQUAL_INT(-1, words_run("learn"));
    TEST_ASSERT_EQUAL_UINT64(QUERY_LINE_MAX_LEN - 1ULL, CLI_UNITY_LENGTH(s_printed));
}

void test_words_that_name_no_loop_print_why(void)
{
    s_loop_given = 1;
    TEST_ASSERT_EQUAL_INT(-1, words_run("--leave maybe"));
    TEST_ASSERT_EQUAL_STRING("--leave takes all, none or prompt, not maybe", s_printed);
    TEST_ASSERT_EQUAL_INT(-1, words_run("--leave all"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("query.usage"), s_printed);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_words_past_the_room_are_dropped(void)
{
    static const char *s_many[QUERY_WORDS_MAX + 2u];
    for (unsigned int at = 0u; at < (QUERY_WORDS_MAX + 2u); at += 1u)
    {
        s_many[at] = "learn";
    }
    s_loop_given = 1;
    const QuerySink sink = {line_recorded, EMBED_NULL};
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(query_table.run, QueryCfg, .root = "/tree", .programs = EMBED_NULL,
                                        .words = s_many, .count = QUERY_WORDS_MAX + 2u, .sink = sink));
    TEST_ASSERT_EQUAL_STRING(" loop learn all", s_calls);
}
