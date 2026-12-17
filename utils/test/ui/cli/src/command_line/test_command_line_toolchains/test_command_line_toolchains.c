// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_toolchains.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_toolchains.c
//
// The toolchains that impero finds, their groups, and each change to them are stand-ins, as are bash and its run. The
// lines that the command puts out land in the case's record, each after `|out:` or `|err:`
#include "ui/cli/src/command_line/callback_cfg.h"
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/runs/runner.h"
#include "ui/cli/src/toolchains/toolchains.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// each line put out and each call that the parts took, after a `|`
static char s_said[1u << 16u];

static void said_n(const char *word, const char *text, unsigned long long size)
{
    VerbaLinea line = {s_said, sizeof(s_said), CLI_UNITY_LENGTH(s_said)};
    mmgr_line_ch(&line, '|');
    mmgr_line_put(&line, word);
    mmgr_line_put_n(&line, text, size);
    (void)mmgr_line_finish(&line);
}

static void said(const char *word, const char *text)
{
    said_n(word, text, CLI_UNITY_LENGTH(text));
}

static void out_line_given(const CliCommandLineTextSizeCtx *args)
{
    said_n("out:", args->text, args->size);
}

static void err_line_given(const CliCommandLineTextSizeCtx *args)
{
    said_n("err:", args->text, args->size);
}

static void out_given(const CliCommandLineCtx *args)
{
    said("out:", args->text);
}

static void err_given(const CliCommandLineCtx *args)
{
    said("err:", args->text);
}

// the toolchains found, as JSON, and the groups they go in
static const char *s_found;
static const char *const s_groups[3] = {"compilers", "debuggers", "empty"};

static void check_given(const CliToolchainsVersionsCfg *args)
{
    TEST_ASSERT_EQUAL_INT(1, args->versions);
    mmgr_line_put(args->out, s_found);
}

static void groups_given(const CliToolchainsEachCfg *args)
{
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        args->each(&(CliEachGroupCfg){.context = args->context, .group = s_groups[at]});
    }
}

// impero's own folder: whether the search finds it, and whether it is on the PATH
static int s_own_found;
static int s_on_path;
static const char *s_own_why;

static int own_given(const CliToolchainsErrMsgFolderOnPathCfg *args)
{
    if (!s_own_found)
    {
        mmgr_line_put(args->err_msg, s_own_why);
        return 0;
    }
    mmgr_line_put(&(VerbaLinea){args->folder, CLI_PATH_MAX_LEN, 0ULL}, "/home/reader/bin");
    *args->on_path = s_on_path;
    return 1;
}

// Whether each change to the toolchains succeeds. A part that fails writes `s_why`, and a part that gives an out
// writes `s_written`
static int s_done;
static const char *s_why;
static const char *s_written;

static int done_given(const char *call, const char *id, VerbaLinea *out, VerbaLinea *err_msg)
{
    said(call, (id != NULL) ? id : "(none)");
    if ((out != NULL) && s_done)
    {
        mmgr_line_put(out, s_written);
    }
    if (!s_done)
    {
        mmgr_line_put(err_msg, s_why);
    }
    return s_done;
}

static int toolchain_add_given(const CliCommandLineOutErrMsgCtx *args)
{
    TEST_ASSERT_EQUAL_UINT(2u, args->count);
    said("words:", args->words[1]);
    return done_given("add:", args->words[0], args->out, args->err_msg);
}

static int add_group_given(const CliToolchainsErrMsgNameCfg *args)
{
    return done_given("add-group:", args->name, NULL, args->err_msg);
}

static int remove_group_given(const CliToolchainsErrMsgNameCfg *args)
{
    return done_given("remove-group:", args->name, NULL, args->err_msg);
}

static int remove_given(const CliToolchainsIdErrMsgCfg *args)
{
    return done_given("remove:", args->id, NULL, args->err_msg);
}

static int forget_given(const CliToolchainsIdErrMsgCfg *args)
{
    return done_given("forget:", args->id, NULL, args->err_msg);
}

static int add_to_path_given(const CliToolchainsErrMsgFolderCfg *args)
{
    mmgr_line_put(&(VerbaLinea){args->folder, CLI_PATH_MAX_LEN, 0ULL}, "/opt/tool/bin");
    return done_given("add-path:", args->what, NULL, args->err_msg);
}

static int choose_given(const CliToolchainsIdCfg *args)
{
    said("folder:", args->folder_read);
    mmgr_line_put(&(VerbaLinea){args->program, CLI_PATH_MAX_LEN, 0ULL}, "/opt/tool/bin/tool");
    return done_given("use:", args->id, NULL, args->err_msg);
}

static int where_given(const CliToolchainsIdProgramCfg *args)
{
    said("program:", (args->program != NULL) ? args->program : "(none)");
    return done_given("where:", args->id, args->out, args->err_msg);
}

// a tool's install: the line its makers give, NULL for none, and whether its page opens with what URL
static const char *s_setup;
static int s_opens;
static const char *s_url;

static int setup_line_given(const CliToolchainsIdErrMsgCfg *args)
{
    said("setup:", args->id);
    if (s_setup == NULL)
    {
        mmgr_line_put(args->err_msg, "no setup");
        return 0;
    }
    mmgr_line_put(args->out, s_setup);
    return 1;
}

static int open_install_given(const CliToolchainsIdErrMsgCfg *args)
{
    said("open:", args->id);
    if (!s_opens)
    {
        mmgr_line_put(args->err_msg, "no page");
        return 0;
    }
    mmgr_line_put(args->out, s_url);
    return 1;
}

// bash: whether the search finds it, whether its run starts, and the code it ends with
static int s_bash_found;
static int s_spawns;
static long long s_code;

static int bash_given(const CliRunnerNameCfg *args)
{
    if (!s_bash_found)
    {
        mmgr_line_put(args->err_msg, "no bash");
        return 0;
    }
    mmgr_line_put(&(VerbaLinea){args->path, CLI_PATH_MAX_LEN, 0ULL}, "/bin/bash");
    return 1;
}

static void run_path_given(const CliToolchainsCountPathCfg *args)
{
    mmgr_line_put(&(VerbaLinea){args->path, args->size, 0ULL}, "/usr/bin:/bin");
}

static int spawn_share_given(const CliWordsErrMsgSettingsCtx *args)
{
    said("spawn:", args->words[0]);
    said("", args->words[1]);
    said("", args->words[2]);
    TEST_ASSERT_NULL(args->words[3]);
    TEST_ASSERT_EQUAL_UINT(1u, args->count);
    said(args->settings[0].name, args->settings[0].value);
    if (!s_spawns)
    {
        mmgr_line_put(args->err_msg, "no run");
        return 0;
    }
    *args->code = s_code;
    return 1;
}

static const CliCommandLineTextSizeNs s_test_text = {.out_line = out_line_given, .err_line = err_line_given};
static const CliCommandLineNsTable s_test_line = {.out = out_given, .err = err_given};
static const CliToolchainsVersionsNs s_test_versions = {.check = check_given};
static const CliToolchainsEachNs s_test_each = {.groups = groups_given};
static const CliToolchainsErrMsgFolderOnPathNs s_test_own = {.own = own_given};
static const CliToolchainsIdErrMsgNs s_test_id_err = {
    .remove = remove_given, .forget = forget_given, .setup_line = setup_line_given, .open_install = open_install_given};
static const CliRunnerNameNs s_test_runner = {.bash = bash_given};
static const CliToolchainsCountPathNs s_test_path = {.run_path = run_path_given};
static const CliWordsErrMsgSettingsNs s_test_spawn = {.spawn_share = spawn_share_given};
static const CliCommandLineOutErrMsgNs s_test_add = {.toolchain_add = toolchain_add_given};
static const CliToolchainsErrMsgNameNs s_test_name = {.add_group = add_group_given,
                                                      .remove_group = remove_group_given};
static const CliToolchainsErrMsgFolderNs s_test_folder = {.add_to_path = add_to_path_given};
static const CliToolchainsIdNs s_test_choose = {.choose = choose_given};
static const CliToolchainsIdProgramNs s_test_where = {.where = where_given};

#define cli_command_line_text_size_internal s_test_text
#define cli_command_line_internal s_test_line
#define cli_toolchains_versions s_test_versions
#define cli_toolchains_each s_test_each
#define cli_toolchains_err_msg_folder_on_path s_test_own
#define cli_toolchains_id_err_msg s_test_id_err
#define cli_runner_name s_test_runner
#define cli_toolchains_count_path s_test_path
#define cli_words_err_msg_settings_internal s_test_spawn
#define cli_command_line_out_err_msg_internal s_test_add
#define cli_toolchains_err_msg_name s_test_name
#define cli_toolchains_err_msg_folder s_test_folder
#define cli_toolchains_id s_test_choose
#define cli_toolchains_id_program s_test_where
#include "ui/cli/src/command_line/command_line_toolchains.c"
#undef cli_command_line_text_size_internal
#undef cli_command_line_internal
#undef cli_toolchains_versions
#undef cli_toolchains_each
#undef cli_toolchains_err_msg_folder_on_path
#undef cli_toolchains_id_err_msg
#undef cli_runner_name
#undef cli_toolchains_count_path
#undef cli_words_err_msg_settings_internal
#undef cli_command_line_out_err_msg_internal
#undef cli_toolchains_err_msg_name
#undef cli_toolchains_err_msg_folder
#undef cli_toolchains_id
#undef cli_toolchains_id_program

// ---- the fixture ----

// the toolchains found: one of each state, one in no group, one with no id or state, and a group with none
static const char s_toolchains[] =
    "[{\"id\":\"gcc\",\"group\":\"compilers\",\"state\":\"path\",\"version\":\"13.2\",\"program\":\"/usr/bin/gcc\"},"
    "{\"id\":\"clang-long\",\"group\":\"compilers\",\"state\":\"env\",\"program\":\"/opt/clang\"},"
    "{\"id\":\"lldb\",\"group\":\"debuggers\",\"state\":\"chosen\",\"install\":\"https://lldb.llvm.org\"},"
    "{\"id\":\"gdb\",\"group\":\"debuggers\",\"state\":\"found\"},"
    "{\"id\":\"odd\",\"group\":\"debuggers\",\"state\":\"strange\"},"
    "{\"group\":\"debuggers\"},"
    "{\"id\":\"loose\"}]";

// the command run with `count` words: what it answers
static int run(const char *const *words, unsigned int count)
{
    return cli_toolchains_words(&(CliCommandLineWordsCountCtx){.words = words, .count = count});
}

// a listed toolchain's line as the reader sees it: its id, then its state, then what follows
static const char *listed(const char *id, const char *state_id, const char *tail)
{
    static char s_text[512];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "|out:  ");
    mmgr_line_put(&line, id);
    for (unsigned long long at = CLI_UNITY_LENGTH(id); at < 10ULL; at += 1ULL)
    {
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, "  ");
    const char *const state = cli_message(state_id);
    mmgr_line_put(&line, state);
    for (unsigned long long at = CLI_UNITY_LENGTH(state); at < 11ULL; at += 1ULL)
    {
        mmgr_line_ch(&line, ' ');
    }
    mmgr_line_put(&line, "  ");
    mmgr_line_put(&line, tail);
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the message `id` with `name` set to `value`
static const char *message_of(const char *id, const char *name, const char *value)
{
    static char s_text[1024];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = id,
                                     .out = &line,
                                     .names = (const char *const[]){name},
                                     .values = (const char *const[]){value},
                                     .count = 1u});
    (void)mmgr_line_finish(&line);
    return s_text;
}

// the line ending the listing, which says where impero is
static const char *impero_line(const char *id)
{
    static char s_text[1024];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "|out:\n");
    mmgr_line_put(&line, message_of(id, "folder", "/home/reader/bin"));
    (void)mmgr_line_finish(&line);
    return s_text;
}

// a text of `size` bytes of `x`, past any line of the command
static const char *long_text(void)
{
    static char s_long[(CLI_PATH_MAX_LEN * 4u) + 16u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'x', .bytes = sizeof(s_long) - 1u});
    s_long[sizeof(s_long) - 1u] = '\0';
    return s_long;
}

void setUp(void)
{
    cli_unity_begun();
    s_said[0] = '\0';
    s_found = s_toolchains;
    s_own_found = 1;
    s_on_path = 1;
    s_own_why = "no own folder";
    s_done = 1;
    s_why = "refused";
    s_written = "/usr/bin/gcc";
    s_setup = "curl -sSf https://example.org/install.sh | sh";
    s_opens = 1;
    s_url = "https://example.org/install";
    s_bash_found = 1;
    s_spawns = 1;
    s_code = 0LL;
}

void tearDown(void)
{
}

// ---- toolchains_list, toolchains_group and toolchains_print ----

void test_the_toolchains_are_listed_a_group_at_a_time_with_their_state_and_program(void)
{
    TEST_ASSERT_EQUAL_INT(0, run(NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("|out:\ncompilers", s_said);
    CLI_TEST_ASSERT_CONTAINS(listed("gcc", "command-line-toolchains.state-on-path", "13.2  /usr/bin/gcc"), s_said);
    CLI_TEST_ASSERT_CONTAINS(listed("clang-long", "command-line-toolchains.state-named", "/opt/clang"), s_said);
    CLI_TEST_ASSERT_CONTAINS("|out:\ndebuggers", s_said);
    CLI_TEST_ASSERT_CONTAINS(
        listed("lldb", "command-line-toolchains.state-chosen", "install: https://lldb.llvm.org"), s_said);
    CLI_TEST_ASSERT_CONTAINS(listed("gdb", "command-line-toolchains.state-not-on-path", ""), s_said);
    CLI_TEST_ASSERT_CONTAINS(listed("odd", "command-line-toolchains.state-missing", ""), s_said);
    CLI_TEST_ASSERT_CONTAINS(listed("", "command-line-toolchains.state-missing", ""), s_said);
    CLI_TEST_ASSERT_NOT_CONTAINS("loose", s_said);
    CLI_TEST_ASSERT_CONTAINS("|out:\nempty|out:", s_said);
    CLI_TEST_ASSERT_CONTAINS(cli_message("command-line-toolchains.none-yet"), s_said);
    CLI_TEST_ASSERT_CONTAINS(impero_line("command-line-toolchains.imp-on-path"), s_said);
}

void test_check_alone_lists_the_toolchains_and_says_where_impero_is_not(void)
{
    s_on_path = 0;
    const char *const words[1] = {"check"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 1u));
    CLI_TEST_ASSERT_CONTAINS("|out:\ncompilers", s_said);
    CLI_TEST_ASSERT_CONTAINS(impero_line("command-line-toolchains.impero-not-on-path"), s_said);
}

void test_toolchains_that_are_not_found_or_not_a_list_list_no_group(void)
{
    static const char *const s_founds[3] = {"", "{not json", "{\"id\":\"gcc\"}"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_said[0] = '\0';
        s_found = s_founds[at];
        TEST_ASSERT_EQUAL_INT(0, run(NULL, 0u));
        TEST_ASSERT_EQUAL_STRING(impero_line("command-line-toolchains.imp-on-path"), s_said);
    }
}

void test_a_listing_whose_own_folder_is_not_found_says_why(void)
{
    s_own_found = 0;
    TEST_ASSERT_EQUAL_INT(0, run(NULL, 0u));
    const char *const end = s_said + CLI_UNITY_LENGTH(s_said) - CLI_UNITY_LENGTH("|err:no own folder");
    TEST_ASSERT_EQUAL_STRING("|err:no own folder", end);
    // the command puts out a why past its room as an empty line
    s_said[0] = '\0';
    s_found = "";
    s_own_why = long_text();
    TEST_ASSERT_EQUAL_INT(0, run(NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("|err:", s_said);
}

void test_a_toolchain_line_past_its_room_is_put_out_empty(void)
{
    static char s_found_long[(CLI_PATH_MAX_LEN * 4u) + 128u];
    VerbaLinea line = {s_found_long, sizeof(s_found_long), 0ULL};
    mmgr_line_put(&line, "[{\"id\":\"big\",\"group\":\"compilers\",\"state\":\"path\",\"program\":\"");
    mmgr_line_put_n(&line, long_text(), (CLI_PATH_MAX_LEN * 4u) - 16u);
    mmgr_line_put(&line, "\"}]");
    (void)mmgr_line_finish(&line);
    s_found = s_found_long;
    TEST_ASSERT_EQUAL_INT(0, run(NULL, 0u));
    CLI_TEST_ASSERT_CONTAINS("|out:\ncompilers|out:|out:\ndebuggers", s_said);
}

// ---- cli_toolchains_words ----

void test_add_passes_its_words_on_and_writes_what_it_did(void)
{
    const char *const words[3] = {"add", "mytool", "--group"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 3u));
    TEST_ASSERT_EQUAL_STRING("|words:--group|add:mytool|out:/usr/bin/gcc", s_said);
    s_said[0] = '\0';
    s_done = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 3u));
    TEST_ASSERT_EQUAL_STRING("|words:--group|add:mytool|err:refused", s_said);
}

void test_a_group_added_or_taken_out_says_so(void)
{
    const char *const add[2] = {"add-group", "mine"};
    TEST_ASSERT_EQUAL_INT(0, run(add, 2u));
    const char *const remove[2] = {"remove-group", "mine"};
    TEST_ASSERT_EQUAL_INT(0, run(remove, 2u));
    char expected[1024];
    VerbaLinea line = {expected, sizeof(expected), 0ULL};
    mmgr_line_put(&line, "|add-group:mine|out:");
    mmgr_line_put(&line, message_of("command-line-toolchains.added-group", "second", "mine"));
    mmgr_line_put(&line, "|remove-group:mine|out:");
    mmgr_line_put(&line, message_of("command-line-toolchains.took-out-group", "second", "mine"));
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_EQUAL_STRING(expected, s_said);
}

void test_a_toolchain_taken_out_or_forgotten_says_so_or_why_not(void)
{
    const char *const remove[2] = {"remove", "gcc"};
    TEST_ASSERT_EQUAL_INT(0, run(remove, 2u));
    CLI_TEST_ASSERT_CONTAINS(message_of("command-line-toolchains.took-out", "second", "gcc"), s_said);
    const char *const forget[2] = {"forget", "gcc"};
    TEST_ASSERT_EQUAL_INT(0, run(forget, 2u));
    CLI_TEST_ASSERT_CONTAINS(message_of("command-line-toolchains.impero-looks-path-again", "second", "gcc"), s_said);
    s_said[0] = '\0';
    s_done = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(remove, 2u));
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(forget, 2u));
    TEST_ASSERT_EQUAL_STRING("|remove:gcc|err:refused|forget:gcc|err:refused", s_said);
}

void test_a_folder_put_on_the_path_says_it_is_there_from_now(void)
{
    const char *const words[2] = {"add-path", "gcc"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    CLI_TEST_ASSERT_CONTAINS(
        message_of("command-line-toolchains.your-path-every-terminal", "folder", "/opt/tool/bin"), s_said);
}

void test_a_tool_used_from_a_folder_says_what_impero_runs(void)
{
    const char *const words[3] = {"use", "gcc", "/opt/tool/bin"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 3u));
    CLI_TEST_ASSERT_CONTAINS("|folder:/opt/tool/bin|use:gcc|out:", s_said);
    CLI_TEST_ASSERT_CONTAINS(message_of("command-line-toolchains.impero-runs", "program", "/opt/tool/bin/tool"),
                             s_said);
}

void test_where_puts_out_a_tools_path_alone_with_its_program_or_none(void)
{
    const char *const tool[2] = {"where", "gcc"};
    TEST_ASSERT_EQUAL_INT(0, run(tool, 2u));
    const char *const program[3] = {"where", "gcc", "g++"};
    TEST_ASSERT_EQUAL_INT(0, run(program, 3u));
    TEST_ASSERT_EQUAL_STRING("|program:(none)|where:gcc|out:/usr/bin/gcc|program:g++|where:gcc|out:/usr/bin/gcc",
                             s_said);
}

void test_an_out_or_a_why_past_its_room_is_put_out_empty(void)
{
    s_written = long_text();
    const char *const words[2] = {"where", "gcc"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|program:(none)|where:gcc|out:", s_said);
    s_said[0] = '\0';
    s_done = 0;
    s_why = long_text();
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|program:(none)|where:gcc|err:", s_said);
}

void test_words_the_command_does_not_take_give_its_usage(void)
{
    static const char *const s_words[][4] = {{"check", "gcc"}, {"nonsense"}, {"use", "gcc"}, {"where"},
                                             {"where", "a", "b", "c"}, {"install"}, {"remove"}};
    static const unsigned int s_counts[] = {2u, 1u, 2u, 1u, 4u, 1u, 1u};
    for (unsigned int at = 0u; at < (sizeof(s_counts) / sizeof(s_counts[0])); at += 1u)
    {
        s_said[0] = '\0';
        TEST_ASSERT_EQUAL_INT(CLI_WRONG, run(s_words[at], s_counts[at]));
        TEST_ASSERT_EQUAL_STRING_LEN("|err:", s_said, 5u);
        TEST_ASSERT_EQUAL_STRING(cli_message("command-line-toolchains.usage"), s_said + 5);
    }
}

// ---- toolchains_install ----

void test_a_tool_is_installed_by_its_makers_line_run_in_bash_on_the_run_path(void)
{
    const char *const words[2] = {"install", "rust"};
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|err:$ curl -sSf https://example.org/install.sh | sh|spawn:/bin/bash|-c|curl "
                             "-sSf https://example.org/install.sh | sh|PATH/usr/bin:/bin",
                             s_said);
    s_code = 7LL;
    TEST_ASSERT_EQUAL_INT(7, run(words, 2u));
    s_code = -1LL;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 2u));
}

void test_an_install_whose_bash_or_run_fails_says_why(void)
{
    const char *const words[2] = {"install", "rust"};
    s_bash_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|err:no bash", s_said);
    s_bash_found = 1;
    s_spawns = 0;
    s_said[0] = '\0';
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 2u));
    CLI_TEST_ASSERT_CONTAINS("|PATH/usr/bin:/bin|err:no run", s_said);
}

void test_a_tool_with_no_install_line_opens_its_install_page(void)
{
    const char *const words[2] = {"install", "rust"};
    s_setup = NULL;
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|open:rust|out:opened https://example.org/install", s_said);
    // an empty line opens the page too
    s_said[0] = '\0';
    s_setup = "";
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|open:rust|out:opened https://example.org/install", s_said);
}

void test_an_install_page_that_does_not_open_says_why_and_a_url_past_its_room_is_left_out(void)
{
    const char *const words[2] = {"install", "rust"};
    s_setup = NULL;
    s_opens = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|open:rust|err:no page", s_said);
    s_said[0] = '\0';
    s_opens = 1;
    s_url = long_text();
    TEST_ASSERT_EQUAL_INT(0, run(words, 2u));
    TEST_ASSERT_EQUAL_STRING("|setup:rust|open:rust|out:opened ", s_said);
}
