// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_files.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_files.c
#include "includes/base/pool/pool.h"
#include "includes/develop/runner/runner.h"
#include "includes/develop/toolchains/toolchains.h"
#include "includes/program/command_line/command_line_internal.h"
#include "includes/text/json_tree/json_tree.h"
#include "includes/text/messages/messages.h"
#include "includes/text/text.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/plugins/validate.h"
#include "ui/cli/src/runs/run_file.h"
#include "ui/cli/src/toolchains/format.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// what the command printed on its output and on its errors, each line ended by a newline
static char s_out_text[1u << 16u];
static VerbaLinea s_out = {s_out_text, EMBED_SIZEOF(s_out_text), 0ULL};
static char s_err_text[1u << 16u];
static VerbaLinea s_err = {s_err_text, EMBED_SIZEOF(s_err_text), 0ULL};

// What the test's calls give. They give the tree or none, the run's JSON, bash or none, and the spawn's start and
// exit. They also give a validation's report, a format's JSON or its failure, and a write's failure
static int s_tree_found;
static const char *s_run_json;
static int s_bash_found;
static int s_spawned;
static long long s_spawn_code;
static const char *s_report;
static const char *s_formatted;
static int s_format_fails;
static int s_write_fails;
// whether each test call that fails writes past the call's buffer of 4096 bytes. Also whether the run's line and
// the formatter's text run past their 16 MiB
static int s_err_long;
static int s_out_long;
// whether the test's trim reads an empty line as one of text
static int s_trim_blank;
// the temporary cells of the command line's owner that the test's guard grants before it refuses one, ~0u for all
static unsigned int s_grants;

// `bytes` bytes of x put after `out`
static void long_put(VerbaLinea *out, unsigned long long bytes)
{
    static char s_x[1u << 16u];
    memor.set(&(MemoriaCfg){.dst = s_x, .val = 'x', .bytes = EMBED_SIZEOF(s_x)});
    for (unsigned long long put = 0ULL; put < bytes; put += EMBED_SIZEOF(s_x))
    {
        mmgr_line_put_n(out, s_x, ((bytes - put) < EMBED_SIZEOF(s_x)) ? (bytes - put) : EMBED_SIZEOF(s_x));
    }
}

// why a test call failed: `why`, or past 4096 bytes where the case asks
static void why_put(VerbaLinea *err_msg, const char *why)
{
    mmgr_line_put(err_msg, why);
    if (s_err_long)
    {
        long_put(err_msg, 5000ULL);
    }
}

// the words of the last spawn, each after a space
static char s_spawn_words[1024];

static void line_kept(VerbaLinea *into, const char *text, unsigned long long size)
{
    mmgr_line_put_n(into, text, size);
    mmgr_line_ch(into, '\n');
    (void)mmgr_line_finish(into);
}

static void out_given(const CommandLineCommandLineCtx *args)
{
    line_kept(&s_out, args->text, CLI_UNITY_LENGTH(args->text));
}

static void err_given(const CommandLineCommandLineCtx *args)
{
    line_kept(&s_err, args->text, CLI_UNITY_LENGTH(args->text));
}

static void out_line_given(const CommandLineTextSizeCtx *args)
{
    line_kept(&s_out, args->text, args->size);
}

static void err_line_given(const CommandLineTextSizeCtx *args)
{
    line_kept(&s_err, args->text, args->size);
}

static int tree_given(const CommandLineNamedCfg *args)
{
    if (!s_tree_found)
    {
        why_put(args->err_msg, "no tree");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->root, .src = "/r", .bytes = 3u});
    return 1;
}

// the language of a path by its extension: c for .c, python for .py, none for another
static int language_given(const CliFormatCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const id =
        ((length >= 2ULL) &&
         cellul.eq(&(CatenaFinitaCfg){.src = args->path + length - 2ULL, .other = ".c", .cap = POOL_BYTES}))
            ? "c"
        : ((length >= 3ULL) &&
           cellul.eq(&(CatenaFinitaCfg){.src = args->path + length - 3ULL, .other = ".py", .cap = POOL_BYTES}))
            ? "python"
            : EMBED_NULL;
    if (id != EMBED_NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->id, .src = id, .bytes = CLI_UNITY_LENGTH(id) + 1ULL});
    }
    return id != EMBED_NULL;
}

static int run_line_given(const CliRunFileCfg *args)
{
    if (s_run_json == EMBED_NULL)
    {
        why_put(args->err_msg, "no runner line");
        return 0;
    }
    mmgr_line_put(args->out, s_run_json);
    if (s_out_long)
    {
        long_put(args->out, 17ULL << 20u);
    }
    return 1;
}

static int bash_given(const RunnerNameCfg *args)
{
    if (!s_bash_found)
    {
        why_put(args->err_msg, "no bash");
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->path, .src = "/bin/bash", .bytes = 10u});
    return 1;
}

static int spawn_given(const WordsErrMsgSettingsCtx *args)
{
    VerbaLinea words = {s_spawn_words, EMBED_SIZEOF(s_spawn_words), 0ULL};
    for (unsigned int at = 0u; args->words[at] != EMBED_NULL; at += 1u)
    {
        mmgr_line_ch(&words, ' ');
        mmgr_line_put(&words, args->words[at]);
    }
    (void)mmgr_line_finish(&words);
    if (!s_spawned)
    {
        why_put(args->err_msg, "cannot spawn");
        return 0;
    }
    *args->code = s_spawn_code;
    return 1;
}

// a validator for c alone
static int tool_for_given(const CliValidateCfg *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "c", .cap = POOL_BYTES}))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->id, .src = "checker", .bytes = 8u});
    return 1;
}

// the report of the test, refused for a file whose name holds "broken"
static int validate_given(const CliValidatePathCfg *args)
{
    if (cellul.find(&(CatenaFinitaCfg){
            .src = args->path, .cap = POOL_BYTES, .other = "broken", .other_cap = POOL_BYTES}) != EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, "the checker failed");
        return 0;
    }
    mmgr_line_put(args->report, s_report);
    if (s_out_long)
    {
        long_put(args->report, 17ULL << 20u);
    }
    return 1;
}

static int format_given(const CliFormatPathCfg *args)
{
    if (s_format_fails)
    {
        why_put(args->err_msg, "the formatter failed");
        return 0;
    }
    mmgr_line_put(args->out, s_formatted);
    if (s_out_long)
    {
        long_put(args->out, 17ULL << 20u);
    }
    return 1;
}

static int file_write_given(const QueryPathBytesSizeCtx *args)
{
    return !s_write_fails && query_file_write(args);
}

// a trim as the tree trims, with an empty line read as one of text where the case asks
static void trim_given(const TextSizeFromU64sCfg *args)
{
    text_trim(args);
    if (s_trim_blank && (args->size == 0ULL))
    {
        *args->to_u64s = *args->from_u64s + 1ULL;
    }
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses a temporary cell of the command line's owner once s_grants runs out
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;

static void *temporary_counted(embed_word size, const CellOwner *owner)
{
    if ((owner == g_command_line_owner) && (s_grants != ~0u))
    {
        if (s_grants == 0u)
        {
            return EMBED_NULL;
        }
        s_grants -= 1u;
    }
    return pool_guard()->temporary_buf_alloc(size, owner);
}

static const TextSizeFromU64sNs s_test_trim = {.lead = text_prefix, .trim = trim_given};

// whether the test's writer of JSON runs past the made buffer after what it writes
static int s_pretty_long;

static void json_write_given(const JsonTreeNodeOutCfg *args)
{
    json_tree_json_write(args);
    if (s_pretty_long)
    {
        long_put(args->out, 17ULL << 20u);
    }
}

static const JsonTreeNodeOutNs s_test_json_out = {.json_write = json_write_given,
                                                  .json_write_capacity = json_tree_json_write_capacity,
                                                  .json_pretty_capacity = json_tree_json_pretty_capacity};

// a path made full as the tree makes it, refused for a word that starts with !
static int path_full_given(const QueryCapacityPathCtx *args)
{
    return (args->path[0] != '!') && query_path_full(args);
}

static const QueryCapacityPathNs s_test_capacity_path = {.path_full = path_full_given};
static const CommandLineNsTable s_test_command_line = {
    .out = out_given, .err = err_given, .contains_word = command_line_contains_word};
static const CommandLineTextSizeNs s_test_text_size = {
    .out_line = out_line_given, .err_line = err_line_given, .cut = command_line_cut};
static const CommandLineNamedNs s_test_named = {.tree = tree_given};
static const CliFormatNs s_test_format = {.language_get = language_given};
static const CliRunFileNs s_test_run_file = {.quote = cli_run_file_quote, .line = run_line_given};
static const RunnerNameNs s_test_runner_name = {.bash = bash_given, .python = runner_python, .build = runner_build};
static const WordsErrMsgSettingsNs s_test_spawn = {.spawn_share = spawn_given};
static const CliValidateNs s_test_validate = {.tool_for = tool_for_given};
static const CliValidatePathNs s_test_validate_path = {.validate = validate_given};
static const CliFormatPathNs s_test_format_path = {.format = format_given};
static const QueryPathBytesSizeNs s_test_bytes = {
    .file_write = file_write_given, .writer_file = query_writer_file, .writer_leave = query_writer_leave};

// the source compiled here, with the test's output, tree, languages, runs, validator, formatter and writes
#define command_line_internal s_test_command_line
#define command_line_text_size_internal s_test_text_size
#define command_line_named s_test_named
#define cli_format_table s_test_format
#define cli_run_file s_test_run_file
#define runner_name s_test_runner_name
#define words_err_msg_settings_internal s_test_spawn
#define cli_validate s_test_validate
#define cli_validate_path s_test_validate_path
#define cli_format_path s_test_format_path
#define query_path_bytes_size_internal s_test_bytes
#define text_size_from_u_64s s_test_trim
#define json_tree_node_out s_test_json_out
#define query_capacity_path_internal s_test_capacity_path
#define g_platform_guard s_test_guard
#include "ui/cli/src/command_line/command_line_files.c"
#undef text_size_from_u_64s
#undef json_tree_node_out
#undef query_capacity_path_internal
#undef g_platform_guard
#undef command_line_internal
#undef command_line_text_size_internal
#undef command_line_named
#undef cli_format_table
#undef cli_run_file
#undef runner_name
#undef words_err_msg_settings_internal
#undef cli_validate
#undef cli_validate_path
#undef cli_format_path
#undef query_path_bytes_size_internal

// the folder of a case's files
static char s_dir[PATH_MAX_LEN];

// the full path of the file `name` of the case's folder into `path`
static void path_of(const char *name, char *path)
{
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_dir, .relative = name, .joined = path);
}

void setUp(void)
{
    cli_unity_begun();
    s_out.at = 0ULL;
    s_out_text[0] = '\0';
    s_err.at = 0ULL;
    s_err_text[0] = '\0';
    s_tree_found = 1;
    s_run_json = "{\"line\": \"python3 a.py\"}";
    s_bash_found = 1;
    s_spawned = 1;
    s_spawn_code = 0LL;
    s_report = "{\"passes\": true, \"verdict\": \"clean\"}";
    s_formatted = "\"int x;\\n\"";
    s_format_fails = 0;
    s_write_fails = 0;
    s_spawn_words[0] = '\0';
    s_err_long = 0;
    s_out_long = 0;
    s_trim_blank = 0;
    s_pretty_long = 0;
    s_grants = ~0u;
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_counted;
    cli_unity_folder("command_line_files", s_dir);
}

void tearDown(void)
{
    cli_unity_pool_emptied();
}

void test_run_file_takes_one_file(void)
{
    const char *const words[2] = {"a.py", "b.py"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-files.run-file-needs-one"), s_err_text);
}

void test_run_file_outside_a_tree_says_why(void)
{
    const char *const words[1] = {"a.py"};
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("no tree\n", s_err_text);
}

void test_run_file_of_a_language_with_no_runner_names_the_file(void)
{
    const char *const words[1] = {"notes.txt"};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("notes.txt", s_err_text);
}

void test_run_file_whose_runner_has_no_line_says_why(void)
{
    const char *const words[1] = {"a.py"};
    s_run_json = EMBED_NULL;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("no runner line\n", s_err_text);
}

void test_run_file_whose_line_is_no_text_or_with_no_bash_runs_nothing(void)
{
    const char *const words[1] = {"a.py"};
    s_run_json = "{\"line\": 3}";
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    s_run_json = "{\"line\": \"python3 a.py\"}";
    s_bash_found = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("no bash", s_err_text);
    TEST_ASSERT_EQUAL_STRING("", s_spawn_words);
}

void test_run_file_shows_its_command_and_exits_with_its_code(void)
{
    const char *const words[1] = {"a.py"};
    s_spawn_code = 3LL;
    TEST_ASSERT_EQUAL_INT(3, command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("python3 a.py", s_err_text);
    TEST_ASSERT_EQUAL_STRING(" /bin/bash -c python3 a.py", s_spawn_words);
}

void test_run_file_ended_by_a_signal_or_that_cannot_spawn_has_no_code(void)
{
    const char *const words[1] = {"a.py"};
    s_spawn_code = -1LL;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    s_spawned = 0;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("cannot spawn", s_err_text);
}

void test_a_file_named_past_the_length_of_a_path_is_taken_as_named(void)
{
    static char s_long[PATH_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'a', .bytes = EMBED_SIZEOF(s_long) - 1u});
    s_long[EMBED_SIZEOF(s_long) - 1u] = '\0';
    const char *const words[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
}

void test_a_command_whose_work_state_the_pool_refuses_says_so(void)
{
    const char *const words[1] = {"a.py"};
    cli_unity_pool_filled(g_command_line_owner);
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    cli_unity_pool_emptied();
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-files.not-enough-memory-file"), s_err_text);
}

void test_a_reason_past_its_buffer_is_left_out(void)
{
    char file[PATH_MAX_LEN];
    const char *const words[1] = {"a.py"};
    s_err_long = 1;
    s_tree_found = 0;
    (void)command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u});
    s_tree_found = 1;
    s_run_json = EMBED_NULL;
    (void)command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u});
    s_run_json = "{\"line\": \"python3 a.py\"}";
    s_bash_found = 0;
    (void)command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u});
    s_bash_found = 1;
    s_spawned = 0;
    (void)command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u});
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const format_words[1] = {file};
    s_format_fails = 1;
    (void)command_line_format_files(&(CommandLineWordsCountCtx){.words = format_words, .count = 1u});
    TEST_ASSERT_EQUAL_STRING("\n\n\n$ python3 a.py\n\n\n", s_err_text);
}

void test_a_file_named_past_a_line_is_named_in_no_line(void)
{
    static char s_word[(1u << 16u) + 64u];
    memor.set(&(MemoriaCfg){.dst = s_word, .val = 'w', .bytes = EMBED_SIZEOF(s_word) - 1u});
    s_word[EMBED_SIZEOF(s_word) - 1u] = '\0';
    const char *const words[1] = {s_word};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("\n", s_err_text);
}

void test_a_file_whose_path_cannot_be_made_full_is_taken_as_named_up_to_a_path(void)
{
    static char s_word[PATH_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_word, .val = 'v', .bytes = EMBED_SIZEOF(s_word) - 1u});
    s_word[0] = '!';
    s_word[EMBED_SIZEOF(s_word) - 1u] = '\0';
    const char *const words[2] = {"!short.txt", s_word};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("!short.txt", s_err_text);
}

void test_a_report_past_its_buffer_is_no_report(void)
{
    const char *const words[1] = {"a.c"};
    s_out_long = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("a.c: fails: \n", s_out_text);
}

void test_a_report_whose_pretty_text_runs_past_its_buffer_prints_an_empty_line(void)
{
    const char *const words[2] = {"--json", "a.c"};
    s_pretty_long = 1;
    TEST_ASSERT_EQUAL_INT(0, command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    TEST_ASSERT_EQUAL_STRING("\n", s_out_text);
}

void test_a_run_line_past_its_buffer_runs_nothing(void)
{
    const char *const words[1] = {"a.py"};
    s_out_long = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("", s_spawn_words);
}

void test_a_run_whose_cell_of_the_path_the_pool_refuses_runs_nothing(void)
{
    const char *const words[1] = {"a.py"};
    s_grants = 1u;
    TEST_ASSERT_EQUAL_INT(0, command_line_run_file_words(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("", s_spawn_words);
}

void test_a_finding_or_verdict_past_a_line_prints_an_empty_line(void)
{
    static char s_long_report[(1u << 17u) + 256u];
    VerbaLinea report = {s_long_report, EMBED_SIZEOF(s_long_report), 0ULL};
    mmgr_line_put(&report, "{\"findings\": [{\"message\": \"");
    long_put(&report, (1u << 16u) + 16u);
    mmgr_line_put(&report, "\"}], \"verdict\": \"");
    long_put(&report, (1u << 16u) + 16u);
    mmgr_line_put(&report, "\"}");
    TEST_ASSERT_TRUE(mmgr_line_finish(&report) != 0ULL);
    s_report = s_long_report;
    const char *const words[1] = {"a.c"};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("\n\n", s_out_text);
}

void test_a_message_line_of_no_text_and_no_carriage_return_is_printed_as_it_is(void)
{
    const char *const words[1] = {"a.c"};
    s_trim_blank = 1;
    s_report = "{\"findings\": [{\"type\": \"note\", \"message\": \"a\\n\\nb\"}]}";
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("a.c:1:1: note: a\n    \n    b\n", s_out_text);
}

void test_validate_takes_files_and_json_alone(void)
{
    const char *const none[1] = {"--json"};
    const char *const flag[2] = {"a.c", "--fix"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_validate_files(&(CommandLineWordsCountCtx){.words = none, .count = 1u}));
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_validate_files(&(CommandLineWordsCountCtx){.words = flag, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-files.validate-needs-json-files"), s_err_text);
}

void test_validate_names_a_file_with_no_language_or_no_validator(void)
{
    const char *const words[2] = {"notes.txt", "a.py"};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("notes.txt", s_err_text);
    CLI_TEST_ASSERT_CONTAINS("a.py", s_err_text);
}

void test_validate_names_a_file_whose_validator_failed_with_why(void)
{
    const char *const words[1] = {"broken.c"};
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("broken.c", s_err_text);
    CLI_TEST_ASSERT_CONTAINS("the checker failed", s_err_text);
}

void test_validate_prints_a_passing_files_verdict(void)
{
    const char *const words[1] = {"a.c"};
    TEST_ASSERT_EQUAL_INT(0, command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("a.c: passes: clean\n", s_out_text);
}

void test_validate_prints_each_check_each_finding_and_a_failing_verdict(void)
{
    const char *const words[1] = {"a.c"};
    s_report =
        "{\"passes\": false, \"checks\": ["
        "{\"settings\": [\"-O2\", \"-Wall\"], \"seconds\": 1.25, \"errors\": 1},"
        "{\"seconds\": 0.04, \"errors\": 3, \"barriers\": [\"timeout\", 7, \"memory\"]},"
        "{\"settings\": [\"-g\"], \"seconds\": \"x\", \"errors\": 1, \"barriers\": [\"stop\"]},"
        "{\"settings\": [\"-c\"], \"seconds\": 1234567890123456789012345678901234567890123456789012345678901234567"
        "890, \"errors\": 0},"
        "{\"settings\": [\"-s\"], \"seconds\": -2, \"errors\": -3}],"
        "\"findings\": ["
        "{\"line\": 4, \"col\": 2, \"type\": \"warning\", \"message\": \"unused x\", \"lifted\": \"int x;\"},"
        "{\"line\": 0, \"col\": 0, \"message\": \"first\\r\\n\\n  second  \\nthird\"},"
        "{\"type\": \"note\", \"message\": \"  \\n \"},"
        "{\"type\": \"note\"}]}";
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("-O2 -Wall", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("timeout, , memory", s_out_text);
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-files.message"), s_out_text);
    CLI_TEST_ASSERT_CONTAINS("a.c:5:3: warning: unused x\n    int x;\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("a.c:1:1: : first\n      second  \n    third\n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("a.c:1:1: note: \n", s_out_text);
    CLI_TEST_ASSERT_CONTAINS("a.c: fails: \n", s_out_text);
    // a negative count reads as none
    CLI_TEST_ASSERT_CONTAINS("checked -s: 0.0 s, 0 errors", s_out_text);
}

void test_validate_with_json_prints_each_report_whole(void)
{
    const char *const words[2] = {"--json", "a.c"};
    TEST_ASSERT_EQUAL_INT(0, command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("\"verdict\": \"clean\"", s_out_text);
}

void test_validate_with_json_of_a_report_that_is_no_json_prints_nothing_of_it(void)
{
    const char *const words[2] = {"a.c", "--json"};
    s_report = "not json";
    TEST_ASSERT_EQUAL_INT(NO_CODE,
                          command_line_validate_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    TEST_ASSERT_EQUAL_STRING("\n", s_out_text);
}

void test_format_takes_files_and_check_alone(void)
{
    const char *const none[1] = {"--check"};
    TEST_ASSERT_EQUAL_INT(WRONG, command_line_format_files(&(CommandLineWordsCountCtx){.words = none, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS(command_line_message("command-line-files.format-needs-check-files"), s_err_text);
}

void test_format_names_a_file_with_no_formatter_or_that_it_cannot_read(void)
{
    char missing[PATH_MAX_LEN];
    char invalid[PATH_MAX_LEN];
    path_of("missing.c", missing);
    cli_unity_file(s_dir, "invalid.c", "\xff\xfe");
    path_of("invalid.c", invalid);
    const char *const words[3] = {"notes.txt", missing, invalid};
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 3u}));
    CLI_TEST_ASSERT_CONTAINS("notes.txt", s_err_text);
    CLI_TEST_ASSERT_CONTAINS("missing.c", s_err_text);
    CLI_TEST_ASSERT_CONTAINS("invalid.c", s_err_text);
}

void test_format_of_a_file_that_the_formatter_refuses_says_why(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const words[1] = {file};
    s_format_fails = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING("the formatter failed\n", s_err_text);
}

void test_format_leaves_a_file_formatted_already(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "a.c", "int x;\n");
    path_of("a.c", file);
    const char *const words[2] = {file, "--check"};
    TEST_ASSERT_EQUAL_INT(0, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    TEST_ASSERT_EQUAL_STRING("", s_out_text);
}

void test_format_with_check_names_a_file_that_would_change(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const words[2] = {"--check", file};
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("a.c", s_out_text);
}

void test_format_of_a_text_past_its_buffer_or_of_the_same_length_and_other_bytes_changes_it(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const words[2] = {"--check", file};
    s_formatted = "\"int  y;\\n\"";
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    s_out_long = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 2u}));
    CLI_TEST_ASSERT_CONTAINS("a.c", s_out_text);
}

void test_format_writes_a_file_that_changes_and_names_it(void)
{
    char file[PATH_MAX_LEN];
    char read[64];
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const words[1] = {file};
    TEST_ASSERT_EQUAL_INT(0, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("a.c", s_out_text);
    const unsigned long long size = qry_member_file_read(file, (unsigned char *)read, EMBED_SIZEOF(read) - 1u);
    read[size] = '\0';
    TEST_ASSERT_EQUAL_STRING("int x;\n", read);
}

void test_format_of_a_text_the_formatter_gives_as_no_string_or_that_cannot_be_written_names_it(void)
{
    char file[PATH_MAX_LEN];
    cli_unity_file(s_dir, "a.c", "int  x;\n");
    path_of("a.c", file);
    const char *const words[1] = {file};
    s_formatted = "7";
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    s_formatted = "\"int y;\\n\"";
    s_write_fails = 1;
    TEST_ASSERT_EQUAL_INT(NO_CODE, command_line_format_files(&(CommandLineWordsCountCtx){.words = words, .count = 1u}));
    CLI_TEST_ASSERT_CONTAINS("a.c", s_err_text);
}
