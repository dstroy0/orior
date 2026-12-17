// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_command_line_console.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/command_line_console.c
//
// Stand-ins take each part that a command of the console reaches, and each records its call. The messages, the
// settings of a folder of the case and the paths of its files stay the tree's own
#include "ui/cli/src/command_line/command_line_internal.h"
#include "ui/cli/src/comms/sessions.h"
#include "ui/cli/src/deploy/devcontainer.h"
#include "ui/cli/src/machine/install.h"
#include "ui/cli/src/machine/reach.h"
#include "ui/cli/src/machine/report.h"
#include "ui/cli/src/machine/state.h"
#include "includes/tessera_service/tessera_service.h"
#include "includes/messages/messages.h"
#include "ui/cli/src/programs/disasm_verify.h"
#include "ui/cli/src/remote/remote.h"
#include "ui/cli/src/runs/protocol.h"
#include "ui/cli/src/runs/runner.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// what the command printed on its output and on its errors, each line ended by a newline, and the calls of the parts
static char s_out_text[1u << 18u];
static VerbaLinea s_out = {s_out_text, sizeof(s_out_text), 0ULL};
static char s_err_text[1u << 18u];
static VerbaLinea s_err = {s_err_text, sizeof(s_err_text), 0ULL};
static char s_calls[1024];

static void line_kept(VerbaLinea *into, const char *text, unsigned long long size)
{
    mmgr_line_put_n(into, text, size);
    mmgr_line_ch(into, '\n');
    (void)mmgr_line_finish(into);
}

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

static void out_given(const CliCommandLineCtx *args)
{
    line_kept(&s_out, args->text, CLI_UNITY_LENGTH(args->text));
}

static void err_given(const CliCommandLineCtx *args)
{
    line_kept(&s_err, args->text, CLI_UNITY_LENGTH(args->text));
}

static void out_line_given(const CliCommandLineTextSizeCtx *args)
{
    line_kept(&s_out, args->text, args->size);
}

static void err_line_given(const CliCommandLineTextSizeCtx *args)
{
    line_kept(&s_err, args->text, args->size);
}

// Whether a part that fails writes a reason past the room of the call's reasons
static int s_why_long;

// the reason `why` of a part that fails, past every room where the case asks
static void why_put(VerbaLinea *err_msg, const char *why)
{
    mmgr_line_put(err_msg, why);
    for (unsigned int at = 0u; s_why_long && (at < (1u << 15u)); at += 1u)
    {
        mmgr_line_ch(err_msg, 'w');
    }
}

// the reports: whether they go on their own, whether a set of that works, the category known, and the page's open
static int s_report_auto;
static int s_set_auto_works;
static int s_category_known;
static int s_page_opens;
static char s_page_title[256];
static int s_page_rooted;

static int report_auto_given(void)
{
    return s_report_auto;
}

static int set_auto_given(const CliReportOnCfg *args)
{
    called(args->on ? "auto-on" : "auto-off");
    if (!s_set_auto_works)
    {
        why_put(args->err_msg, "the settings refuse it");
    }
    return s_set_auto_works;
}

static int category_know_given(const CliReportCategoryTextCfg *args)
{
    (void)args;
    return s_category_known;
}

static void page_given(const CliReportRootOutCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_page_title, .src = args->report->title, .cap = sizeof(s_page_title)});
    s_page_rooted = (args->root != NULL);
    mmgr_line_put(args->out, "https://page");
}

static int open_page_given(const CliReportErrMsgCfg *args)
{
    if (!s_page_opens)
    {
        why_put(args->err_msg, "no browser");
    }
    return s_page_opens;
}

// The tree that each named tree finds, whether it finds one, and the name of the last ask
static char s_root[CLI_PATH_MAX_LEN];
static const char *s_tree_given;
static int s_tree_found;
static char s_named_seen[64];

static int tree_given(const CliCommandLineNamedCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_named_seen, .src = (args->named != NULL) ? args->named : "(none)", .cap = sizeof(s_named_seen)});
    if (!s_tree_found)
    {
        why_put(args->err_msg, "no tree there");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->root, .src = s_tree_given, .cap = CLI_PATH_MAX_LEN});
    return 1;
}

// whether the working folder is in a tree
static int s_tree_found_here;

static int tree_find_given(const CliTreeCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->tree, .src = s_root, .cap = CLI_PATH_MAX_LEN});
    return s_tree_found_here;
}

// the dev container: whether its plan holds, whether it comes up, and whether docker says a line past its room
static int s_plan_holds;
static int s_up_works;
static int s_docker_long;

static int plan_given(const CliDevcontainerRootCfg *args)
{
    if (!s_plan_holds)
    {
        why_put(args->err_msg, "no devcontainer.json");
    }
    return s_plan_holds;
}

static int up_given(const CliDevcontainerErrMsgCfg *args)
{
    static char line[1u << 17u];
    const unsigned long long size = s_docker_long ? sizeof(line) : 6ULL;
    memor.set(&(MemoriaCfg){.dst = line, .val = 'd', .bytes = size});
    args->sink.print(&(CliEachLineSizeCfg){.context = args->sink.context, .line = line, .size = size});
    if (!s_up_works)
    {
        why_put(args->err_msg, "docker failed");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->address, .src = "http://box", .cap = CLI_PATH_MAX_LEN});
    return 1;
}

// The values of the environment: the job that the command runs inside, and the telemetry, NULL for none
static const char *s_in_job;
static const char *s_telemetry;

static int environment_read_given(const QueryNameValueCtx *args)
{
    const char *const value = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = CLI_RUN_VARIABLE, .cap = 64u})
                                  ? s_in_job
                                  : s_telemetry;
    if (value == NULL)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = value, .cap = args->capacity});
    return 1;
}

// A window open on the tree: what an ask of it answers, its answer's text and whether its job ran. Then the command
// and the count of words of the last ask
static int s_reach_answer;
static const char *s_reach_text;
static int s_reach_done;
static char s_reach_command[64];
static unsigned int s_reach_count;

static int reach_given(const CliReachMenuCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_reach_command, .src = args->command, .cap = sizeof(s_reach_command)});
    s_reach_count = args->count;
    if (s_reach_answer == 0)
    {
        why_put(args->err_msg, "the window refused");
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->answer->text, .src = s_reach_text, .cap = CLI_ERR_MSG_MAX_LEN});
    args->answer->done = s_reach_done;
    return s_reach_answer;
}

// what a run of the protocol here answers, and the count of its words
static int s_protocol_code;
static unsigned int s_protocol_count;

static int protocol_given(const CliProtocolCfg *args)
{
    called("protocol-here");
    s_protocol_count = args->count;
    args->sink.print(&(CliEachLineSizeCfg){.context = args->sink.context, .line = "read", .size = 4ULL});
    return s_protocol_code;
}

// whether the reader's stylesheet is there
static int s_css_there;

static int ensure_user_css_given(const CliPathErrMsgTypeCtx *args)
{
    if (!s_css_there)
    {
        why_put(args->err_msg, "no home");
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "/home/u/.orior/user.css", .cap = 64u});
    return 1;
}

// Whether a terminal is there, and the line that the reader types, NULL for the end of the input. Then whether the
// options of an install read, whether it runs, and what its question got
static int s_terminal;
static const char *s_typed;
static int s_options_read;
static int s_install_runs;
static int s_asked_answer;

static int terminal_is_given(void)
{
    return s_terminal;
}

static unsigned long long terminal_line_given(const QueryCapacityLineCtx *args)
{
    if (s_typed == NULL)
    {
        return QRY_MEMBER_UNREAD;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->line, .src = s_typed, .cap = args->capacity});
    return CLI_UNITY_LENGTH(s_typed);
}

static int options_given(const CliInstallCfg *args)
{
    if (!s_options_read)
    {
        why_put(args->err_msg, "no such option");
    }
    return s_options_read;
}

// an install or an uninstall run: it says a line and asks a question
static int install_run(const CliInstallCfg *args, const char *name)
{
    called(name);
    args->say(NULL, "said");
    s_asked_answer = args->asked(NULL, "go on?");
    if (!s_install_runs)
    {
        why_put(args->err_msg, "the install failed");
    }
    return s_install_runs;
}

static int install_given(const CliInstallCfg *args)
{
    return install_run(args, "install");
}

static int uninstall_given(const CliInstallCfg *args)
{
    return install_run(args, "uninstall");
}

// whether a job of tessera's service works
static int s_tessera_works;

static int tessera_given(const CliTesseraServiceCfg *args)
{
    called(args->job);
    if (!s_tessera_works)
    {
        why_put(args->err_msg, "no daemon");
    }
    return s_tessera_works;
}

// whether each stand-in below reads the tree's own part, for the cases of the first suite test_command_line. A macro's
// own name in its body stays the tree's
static int s_tree_own;

// the parts that a command passes its words to whole, each of which records its call and answers 7
#define TEST_PASSED(name_)                                                                                             \
    static int name_##_given(const CliCommandLineWordsCountCtx *args)                                                  \
    {                                                                                                                  \
        (void)args;                                                                                                    \
        called(#name_);                                                                                                \
        return 7;                                                                                                      \
    }
TEST_PASSED(console_search)
TEST_PASSED(new_plugin)
TEST_PASSED(toolchains_words)
TEST_PASSED(clone_words)
TEST_PASSED(format_files)
TEST_PASSED(run_file_words)
TEST_PASSED(validate_files)

static int disasm_words_given(const CliDisasmVerifyWordsCfg *args)
{
    (void)args;
    called("disasm-verify");
    return 7;
}

static void keys_given(void)
{
    called("keys");
}

static int plugins_list_given(void)
{
    called("plugins");
    return 7;
}

// whether the far end of the remote mode runs, and the tree that it holds
static int s_remote_runs;

static int remote_run(const CliRemoteCfg *args, const char *name)
{
    called(name);
    called((args->tree != NULL) ? args->tree : "(none)");
    if (!s_remote_runs)
    {
        why_put(args->err_msg, "no socket");
    }
    return s_remote_runs;
}

static int remote_host_given(const CliRemoteCfg *args)
{
    return remote_run(args, "host");
}

static int remote_serve_given(const CliRemoteCfg *args)
{
    return remote_run(args, "serve");
}

// whether the far end of a session and a pull work, and the root and the address of the session's last run
static int s_relay_works;
static int s_pull_works;
static char s_relay_root[CLI_PATH_MAX_LEN];
static char s_relay_address[64];

static int relay_given(const CliSessionsCfg *args)
{
    called("relay");
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_relay_root, .src = (args->root != NULL) ? args->root : "(none)", .cap = sizeof(s_relay_root)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_relay_address, .src = (args->address != NULL) ? args->address : "(none)", .cap = 64u});
    if (!s_relay_works)
    {
        why_put(args->err_msg, "the relay ended");
    }
    return s_relay_works;
}

static int pull_given(const CliSessionsCfg *args)
{
    called("pull");
    if (!s_pull_works)
    {
        why_put(args->err_msg, "no such state");
        return 0;
    }
    mmgr_line_put(args->out, "abc123");
    return 1;
}

// the reader's folder, and whether the system names one
static char s_home[CLI_PATH_MAX_LEN];
static int s_home_named;

static int home_folder_given(const CliFolderCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder_out, .src = s_home, .cap = CLI_PATH_MAX_LEN});
    return s_home_named;
}

// the tree's catalog, the job that a name finds, and the count of words of the last run of a job
static CliCatalog *s_catalog;
static unsigned int s_job;
static unsigned int s_run_count;

static CliCatalog *catalog_given(const CliCommandLineWordCtx *args)
{
    (void)args;
    return s_catalog;
}

static int jobs_list_given(const CliCommandLineWordCtx *args)
{
    (void)args;
    called("list");
    return 7;
}

static int bridge_given(const CliCommandLineWordCtx *args)
{
    (void)args;
    called("bridge");
    return 7;
}

static int tests_given(const CliCommandLineRootCtx *args)
{
    (void)args;
    called("tests");
    return 7;
}

static void job_show_given(const CliCommandLineRootCtx *args)
{
    TEST_ASSERT_EQUAL_UINT(s_job, args->job);
    called("show");
}

static int job_run_given(const CliCommandLineRootCtx *args)
{
    called("start");
    s_run_count = args->count;
    return 7;
}

static unsigned int job_by_name_given(const CliCommandLineCatalogAmongCtx *args)
{
    if (s_job == CLI_CATALOG_NONE)
    {
        why_put(args->err_msg, "no such job");
    }
    return s_job;
}

static const CliCommandLineNsTable s_test_command_line = {
    .out = out_given, .err = err_given, .contains_word = cli_contains_word};
static const CliCommandLineTextSizeNs s_test_text_size = {
    .out_line = out_line_given, .err_line = err_line_given, .cut = cli_cut};
static const CliReportOnNs s_test_report_on = {.set_auto = set_auto_given};
static const CliReportCategoryTextNs s_test_category = {.category_know = category_know_given};
static const CliReportRootOutNs s_test_page = {.page = page_given};
static const CliReportErrMsgNs s_test_open_page = {.open_page = open_page_given};
static const CliCommandLineNamedNs s_test_named = {.tree = tree_given};
static const CliDevcontainerRootNs s_test_plan = {.plan = plan_given};
static const CliDevcontainerErrMsgNs s_test_up = {.up = up_given};
static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};
static const CliReachMenuNs s_test_reach = {.request = reach_given};
static const CliProtocolNs s_test_protocol = {.run = protocol_given};
static const CliPathErrMsgTypeNs s_test_css = {.home_ensure_user_css = ensure_user_css_given};
static const QueryCapacityLineNs s_test_terminal = {.terminal_line_read = terminal_line_given};
static const CliInstallNs s_test_install = {
    .options = options_given, .install = install_given, .uninstall = uninstall_given};
static const CliTesseraServiceNs s_test_tessera = {.asked = tessera_given};
static const CliCommandLineWordsCountNs s_test_words = {.console_search = console_search_given,
                                                        .new_plugin = new_plugin_given,
                                                        .toolchains_words = toolchains_words_given,
                                                        .run_file_words = run_file_words_given,
                                                        .clone_words = clone_words_given,
                                                        .validate_files = validate_files_given,
                                                        .format_files = format_files_given};
static const CliDisasmVerifyWordsNs s_test_disasm = {.words = disasm_words_given};
static const CliRemoteHostNs s_test_remote = {.run = remote_host_given, .serve = remote_serve_given};
static const CliSessionsNs s_test_sessions = {.pull = pull_given, .relay = relay_given};
static const CliTreeNs s_test_tree = {.tree_find = tree_find_given};
static const CliFolderNs s_test_folder = {.home_folder = home_folder_given};
static const CliCommandLineWordNs s_test_word = {
    .catalog = catalog_given, .jobs_list = jobs_list_given, .bridge_words = bridge_given};
static const CliCommandLineRootNs s_test_root = {
    .tests_list = tests_given, .job_show = job_show_given, .job_run = job_run_given};
static const CliCommandLineCatalogAmongNs s_test_among = {.job_by_name = job_by_name_given};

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

// the source compiled here, with the test's parts and guard
#define g_platform_guard s_test_guard
#define cli_command_line_internal (*(s_tree_own ? &cli_command_line_internal : &s_test_command_line))
#define cli_command_line_text_size_internal (*(s_tree_own ? &cli_command_line_text_size_internal : &s_test_text_size))
#define cli_report_auto (s_tree_own ? cli_report_auto : report_auto_given)
#define cli_report_on (*(s_tree_own ? &cli_report_on : &s_test_report_on))
#define cli_report_category_text (*(s_tree_own ? &cli_report_category_text : &s_test_category))
#define cli_report_root_out (*(s_tree_own ? &cli_report_root_out : &s_test_page))
#define cli_report_err_msg (*(s_tree_own ? &cli_report_err_msg : &s_test_open_page))
#define cli_command_line_named (*(s_tree_own ? &cli_command_line_named : &s_test_named))
#define cli_devcontainer_root (*(s_tree_own ? &cli_devcontainer_root : &s_test_plan))
#define cli_devcontainer_err_msg (*(s_tree_own ? &cli_devcontainer_err_msg : &s_test_up))
#define query_name_value_internal (*(s_tree_own ? &query_name_value_internal : &s_test_environment))
#define cli_reach_menu (*(s_tree_own ? &cli_reach_menu : &s_test_reach))
#define cli_protocol (*(s_tree_own ? &cli_protocol : &s_test_protocol))
#define cli_path_err_msg_type_internal (*(s_tree_own ? &cli_path_err_msg_type_internal : &s_test_css))
#define query_terminal_is (s_tree_own ? query_terminal_is : terminal_is_given)
#define query_capacity_line_internal (*(s_tree_own ? &query_capacity_line_internal : &s_test_terminal))
#define cli_install (*(s_tree_own ? &cli_install : &s_test_install))
#define cli_tessera_service (*(s_tree_own ? &cli_tessera_service : &s_test_tessera))
#define cli_command_line_words_count_internal (*(s_tree_own ? &cli_command_line_words_count_internal : &s_test_words))
#define cli_disasm_verify_words_table (*(s_tree_own ? &cli_disasm_verify_words_table : &s_test_disasm))
#define cli_keys (s_tree_own ? cli_keys : keys_given)
#define cli_plugins_list (s_tree_own ? cli_plugins_list : plugins_list_given)
#define cli_remote_host_table (*(s_tree_own ? &cli_remote_host_table : &s_test_remote))
#define cli_sessions (*(s_tree_own ? &cli_sessions : &s_test_sessions))
#define cli_tree_internal (*(s_tree_own ? &cli_tree_internal : &s_test_tree))
#define cli_folder_internal (*(s_tree_own ? &cli_folder_internal : &s_test_folder))
#define cli_command_line_word_internal (*(s_tree_own ? &cli_command_line_word_internal : &s_test_word))
#define cli_command_line_root_internal (*(s_tree_own ? &cli_command_line_root_internal : &s_test_root))
#define cli_command_line_catalog_among_internal                                                                        \
    (*(s_tree_own ? &cli_command_line_catalog_among_internal : &s_test_among))
#include "includes/callback_cfg/callback_cfg.h"
#include "ui/cli/src/command_line/command_line_console.c"
#include "ui/cli/src/command_line/commands.h"
#include "ui/cli/src/comms/comms.h"
#include "ui/cli/src/comms/interface.h"
#include "ui/cli/src/tests/test_runs.h"
#include "includes/text/text.h"
#undef g_platform_guard
#undef cli_command_line_internal
#undef cli_command_line_text_size_internal
#undef cli_report_auto
#undef cli_report_on
#undef cli_report_category_text
#undef cli_report_root_out
#undef cli_report_err_msg
#undef cli_command_line_named
#undef cli_devcontainer_root
#undef cli_devcontainer_err_msg
#undef query_name_value_internal
#undef cli_reach_menu
#undef cli_protocol
#undef cli_path_err_msg_type_internal
#undef query_terminal_is
#undef query_capacity_line_internal
#undef cli_install
#undef cli_tessera_service
#undef cli_command_line_words_count_internal
#undef cli_disasm_verify_words_table
#undef cli_keys
#undef cli_plugins_list
#undef cli_remote_host_table
#undef cli_sessions
#undef cli_tree_internal
#undef cli_folder_internal
#undef cli_command_line_word_internal
#undef cli_command_line_root_internal
#undef cli_command_line_catalog_among_internal

// the tree named for the next command, NULL for none
static const char *s_named;

// the command `command` with its `count` words run by the console: the code that it ends with
static int console(const char *command, const char *const *words, unsigned int count)
{
    return cli_console(
        &(CliCommandLineWordsCountCtx){.words = words, .count = count, .named = s_named, .command = command});
}

// the setting `key` that takes `takes`, with its `count` words: the code that it ends with
static int setting(const char *key, const char *takes, const char *const *words, unsigned int count)
{
    return cli_console_setting(&(CliCommandLineWordsCountCtx){
        .words = words, .count = count, .named = s_named, .command = key, .args_text = takes});
}

// whether the output or the errors hold `text`
static int printed(const VerbaLinea *line, const char *text)
{
    return cellul.find(&(CatenaFinitaCfg){
               .src = line->out, .cap = line->at, .other = text, .other_cap = CLI_UNITY_LENGTH(text) + 1u}) != NULL;
}

static void command_line_console_set_up(void)
{
    s_tree_own = 0;
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_refused_size = 0u;
    s_out.at = 0ULL;
    s_out_text[0] = '\0';
    s_err.at = 0ULL;
    s_err_text[0] = '\0';
    s_calls[0] = '\0';
    s_why_long = 0;
    s_report_auto = 1;
    s_set_auto_works = 1;
    s_category_known = 1;
    s_page_opens = 1;
    s_page_title[0] = '\0';
    s_page_rooted = 0;
    cli_unity_folder("command_line_console", s_root);
    cli_unity_file(s_root, "a.c", "int a;\n");
    s_tree_given = s_root;
    s_tree_found = 1;
    s_named_seen[0] = '\0';
    s_tree_found_here = 1;
    s_plan_holds = 1;
    s_up_works = 1;
    s_docker_long = 0;
    s_in_job = NULL;
    s_telemetry = NULL;
    s_reach_answer = -1;
    s_reach_text = "";
    s_reach_done = 1;
    s_reach_command[0] = '\0';
    s_reach_count = 0u;
    s_protocol_code = 0;
    s_protocol_count = 0u;
    s_css_there = 1;
    s_terminal = 0;
    s_typed = NULL;
    s_options_read = 1;
    s_install_runs = 1;
    s_asked_answer = -1;
    s_tessera_works = 1;
    s_remote_runs = 1;
    s_relay_works = 1;
    s_pull_works = 1;
    s_relay_root[0] = '\0';
    s_relay_address[0] = '\0';
    cli_unity_folder("command_line_console_home", s_home);
    s_home_named = 1;
    s_catalog = NULL;
    s_job = 3u;
    s_run_count = 0u;
    s_named = NULL;
}

static void command_line_console_tear_down(void)
{
    cli_unity_pool_emptied();
}

// ---- the commands that need no tree ----

void test_keys_and_about_print_what_they_name(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("keys", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" keys", s_calls);
    TEST_ASSERT_EQUAL_INT(0, console("about", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_out, "imp " CLI_VERSION "\n"));
    TEST_ASSERT_TRUE(printed(&s_out, s_root));
    s_out.at = 0ULL;
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(0, console("about", NULL, 0u));
    TEST_ASSERT_FALSE(printed(&s_out, s_root));
}

void test_auto_report_prints_set_or_refuses_its_word(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("auto-report", NULL, 0u));
    s_report_auto = 0;
    TEST_ASSERT_EQUAL_INT(0, console("auto-report", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("on\noff\n", s_out_text);
    TEST_ASSERT_EQUAL_INT(0, console("auto-report", (const char *const[]){"on"}, 1u));
    TEST_ASSERT_EQUAL_INT(0, console("auto-report", (const char *const[]){"off"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" auto-on auto-off", s_calls);
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("auto-report", (const char *const[]){"maybe"}, 1u));
    TEST_ASSERT_TRUE(printed(&s_err, "maybe"));
    s_set_auto_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("auto-report", (const char *const[]){"on"}, 1u));
    TEST_ASSERT_TRUE(printed(&s_err, "the settings refuse it"));
}

void test_a_reason_or_a_word_past_its_room_prints_an_empty_line(void)
{
    s_why_long = 1;
    s_set_auto_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("auto-report", (const char *const[]){"on"}, 1u));
    TEST_ASSERT_EQUAL_STRING("\n", s_err_text);
    static char word[1u << 17u];
    memor.set(&(MemoriaCfg){.dst = word, .val = 'x', .bytes = sizeof(word) - 1u});
    word[sizeof(word) - 1u] = '\0';
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("auto-report", (const char *const[]){word}, 1u));
    TEST_ASSERT_EQUAL_STRING("\n\n", s_err_text);
}

void test_each_command_that_passes_its_words_on_ends_with_its_part_s_code(void)
{
    static const char *const commands[] = {
        "search",   "plugins",      "new-plugin", "toolchains", "clone", "format", "run-without-debugging",
        "validate", "disasm-verify"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        TEST_ASSERT_EQUAL_INT_MESSAGE(7, console(commands[at], NULL, 0u), commands[at]);
    }
    TEST_ASSERT_EQUAL_STRING(
        " console_search plugins new_plugin toolchains_words clone_words format_files run_file_words "
        "validate_files disasm-verify",
        s_calls);
}

void test_user_css_names_the_stylesheet_or_says_why_not(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("user-css", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("/home/u/.orior/user.css\n", s_out_text);
    s_css_there = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("user-css", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "no home"));
}

void test_an_install_says_its_lines_and_asks_the_terminal(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("install", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" install", s_calls);
    TEST_ASSERT_EQUAL_STRING("said\ngo on?\n", s_out_text);
    TEST_ASSERT_EQUAL_INT(0, s_asked_answer);
    s_terminal = 1;
    static const char *const typed[] = {"y", "Yes", "no"};
    static const int answers[] = {1, 1, 0};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_typed = typed[at];
        (void)console("install", NULL, 0u);
        TEST_ASSERT_EQUAL_INT(answers[at], s_asked_answer);
    }
    s_typed = NULL;
    (void)console("uninstall", NULL, 0u);
    TEST_ASSERT_EQUAL_INT(0, s_asked_answer);
}

void test_an_install_whose_options_or_run_fail_says_why(void)
{
    s_options_read = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("install", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_options_read = 1;
    s_install_runs = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("uninstall", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "the install failed"));
}

void test_tessera_takes_one_job_on_a_tree(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("tessera", (const char *const[]){"status"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" status", s_calls);
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("tessera", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("tessera", (const char *const[]){"a", "b"}, 2u));
    s_tessera_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("tessera", (const char *const[]){"start"}, 1u));
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("tessera", (const char *const[]){"start"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" status start", s_calls);
}

void test_the_dev_container_comes_up_and_prints_docker_and_its_address(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("dev-container", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("$ dddddd\nhttp://box\n", s_out_text);
    s_out.at = 0ULL;
    s_docker_long = 1;
    s_up_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("dev-container", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT8('\n', s_out_text[0]);
    s_plan_holds = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("dev-container", NULL, 0u));
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("dev-container", NULL, 0u));
    s_refused_size = sizeof(CliConsoleDevContainerCell);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("dev-container", NULL, 0u));
}

void test_the_report_page_opens_with_its_category_and_title(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("report-issue", (const char *const[]){"crash", "it", "broke"}, 3u));
    TEST_ASSERT_EQUAL_STRING("it broke", s_page_title);
    TEST_ASSERT_TRUE(s_page_rooted);
    TEST_ASSERT_EQUAL_STRING("https://page\n", s_out_text);
    s_category_known = 0;
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(0, console("report-issue", (const char *const[]){"it", "broke"}, 2u));
    TEST_ASSERT_EQUAL_STRING("it broke", s_page_title);
    TEST_ASSERT_FALSE(s_page_rooted);
    TEST_ASSERT_EQUAL_INT(0, console("report-issue", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_page_title);
    s_page_opens = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("report-issue", NULL, 0u));
    s_refused_size = sizeof(CliConsoleReportPageCell);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("report-issue", NULL, 0u));
}

void test_the_far_host_and_serve_run_on_the_tree_that_they_name(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("remote-host", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, console("remote-serve", (const char *const[]){"t"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" host (none) serve t", s_calls);
    s_remote_runs = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("remote-host", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "no socket"));
}

void test_a_relay_runs_on_its_tree_or_clones_the_served_one(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("relay", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("(none)", s_relay_root);
    TEST_ASSERT_EQUAL_INT(0, console("relay", (const char *const[]){"t"}, 1u));
    TEST_ASSERT_EQUAL_STRING(s_root, s_relay_root);
    TEST_ASSERT_EQUAL_INT(0, console("relay", (const char *const[]){"f", "--git", "host:t"}, 3u));
    TEST_ASSERT_EQUAL_STRING("f", s_relay_root);
    TEST_ASSERT_EQUAL_STRING("host:t", s_relay_address);
    TEST_ASSERT_EQUAL_INT(0, console("relay", (const char *const[]){"f", "--git"}, 2u));
    TEST_ASSERT_EQUAL_STRING("", s_relay_address);
}

void test_a_relay_that_finds_no_tree_or_no_folder_or_ends_says_why(void)
{
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("relay", (const char *const[]){"--git", "host:t"}, 2u));
    TEST_ASSERT_TRUE(printed(&s_err, cli_message("command-line-console.served-project-needs-folder")));
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("relay", (const char *const[]){"t"}, 1u));
    s_relay_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("relay", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "the relay ended"));
    TEST_ASSERT_EQUAL_STRING(" relay", s_calls);
}

void test_a_pull_prints_the_hash_of_the_state_that_it_checked_out(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("pull", NULL, 0u));
    s_named = "t";
    TEST_ASSERT_EQUAL_INT(0, console("pull", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("abc123\nabc123\n", s_out_text);
    s_pull_works = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("pull", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "no such state"));
}

void test_a_pull_outside_any_tree_says_so(void)
{
    s_tree_found_here = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("pull", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, cli_message("command-line-console.no-project-here-pull")));
    s_named = "t";
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("pull", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "no tree there"));
}

// ---- the commands on a tree ----

void test_the_lists_of_the_tree_go_to_their_parts(void)
{
    TEST_ASSERT_EQUAL_INT(7, console("list", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(7, console("tests", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(7, console("bridge", (const char *const[]){"x"}, 1u));
    TEST_ASSERT_EQUAL_STRING(" list tests bridge", s_calls);
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("list", NULL, 0u));
}

void test_a_job_runs_or_shows_by_its_name(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("show", (const char *const[]){"build"}, 1u));
    TEST_ASSERT_EQUAL_INT(7, console("start", (const char *const[]){"build", "a", "b"}, 3u));
    TEST_ASSERT_EQUAL_STRING(" show start", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, s_run_count);
    s_job = CLI_CATALOG_NONE;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("start", (const char *const[]){"none"}, 1u));
    TEST_ASSERT_TRUE(printed(&s_err, "no such job"));
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("start", NULL, 0u));
}

void test_a_command_of_no_part_says_so_and_its_telemetry_says_none(void)
{
    s_telemetry = "1";
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("zzz", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "command zzz console none\n"));
    TEST_ASSERT_EQUAL_INT(0, console("keys", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "command keys console ran\n"));
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("start", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "command start console refused\n"));
    s_err.at = 0ULL;
    s_telemetry = "";
    TEST_ASSERT_EQUAL_INT(0, console("keys", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_err.at);
}

void test_the_console_with_no_cell_for_its_texts_ends_at_once(void)
{
    s_refused_size = sizeof(CliConsoleScratch);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("keys", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, setting("theme", NULL, NULL, 0u));
}

// ---- the protocol ----

void test_a_protocol_command_goes_to_the_window_open_on_the_tree(void)
{
    s_reach_answer = 1;
    s_reach_text = "ran";
    TEST_ASSERT_EQUAL_INT(0, console("course", (const char *const[]){"a"}, 1u));
    TEST_ASSERT_EQUAL_STRING("course", s_reach_command);
    TEST_ASSERT_EQUAL_UINT(1u, s_reach_count);
    TEST_ASSERT_EQUAL_STRING("ran\n", s_out_text);
    s_reach_done = 0;
    s_reach_text = "it failed";
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("sweep", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("it failed\n", s_err_text);
    s_reach_text = "";
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("sweep", NULL, 0u));
    s_reach_done = 1;
    TEST_ASSERT_EQUAL_INT(0, console("sweep", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("ran\n", s_out_text);
    s_reach_answer = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("sweep", NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, "the window refused"));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_protocol_command_with_no_window_runs_here(void)
{
    TEST_ASSERT_EQUAL_INT(0, console("query", (const char *const[]){"a", "b"}, 2u));
    TEST_ASSERT_EQUAL_STRING(" protocol-here", s_calls);
    TEST_ASSERT_EQUAL_UINT(3u, s_protocol_count);
    TEST_ASSERT_EQUAL_STRING("read\n", s_out_text);
    s_protocol_code = -1;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console("query", NULL, 0u));
    s_protocol_code = 4;
    TEST_ASSERT_EQUAL_INT(4, console("query", NULL, 0u));
}

void test_a_reading_or_the_command_of_a_job_runs_here(void)
{
    s_reach_answer = 1;
    static const char *const words[2][1] = {{"read"}, {"fields"}};
    TEST_ASSERT_EQUAL_INT(0, console("decode", NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, console("tables", words[0], 1u));
    TEST_ASSERT_EQUAL_INT(0, console("tables", words[1], 1u));
    TEST_ASSERT_EQUAL_STRING(" protocol-here protocol-here protocol-here", s_calls);
    TEST_ASSERT_EQUAL_STRING("", s_reach_command);
    // a pull of a table and a table with no words go to the window
    TEST_ASSERT_EQUAL_INT(0, console("tables", (const char *const[]){"pull"}, 1u));
    TEST_ASSERT_EQUAL_INT(0, console("tables", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("tables", s_reach_command);
    s_calls[0] = '\0';
    s_in_job = "7";
    TEST_ASSERT_EQUAL_INT(0, console("tables", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" protocol-here", s_calls);
}

void test_a_protocol_command_keeps_the_words_that_a_launch_takes(void)
{
    static const char *words[CLI_LAUNCH_ARGS + 4u];
    for (unsigned int at = 0u; at < CLI_LAUNCH_ARGS + 4u; at += 1u)
    {
        words[at] = "w";
    }
    TEST_ASSERT_EQUAL_INT(0, console("write", words, CLI_LAUNCH_ARGS + 4u));
    TEST_ASSERT_EQUAL_UINT(CLI_LAUNCH_ARGS + 1u, s_protocol_count);
    s_refused_size = sizeof(CliConsoleProtocolCell);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, console("write", NULL, 0u));
}

// ---- the settings ----

void test_a_setting_saved_goes_to_the_window_and_reads_back(void)
{
    TEST_ASSERT_EQUAL_INT(0, setting("theme", "<name>", (const char *const[]){"dark", "blue"}, 2u));
    TEST_ASSERT_EQUAL_STRING("preferences", s_reach_command);
    TEST_ASSERT_EQUAL_UINT(2u, s_reach_count);
    TEST_ASSERT_EQUAL_INT(0, setting("theme", NULL, NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("dark blue\n", s_out_text);
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("font", NULL, NULL, 0u));
}

void test_a_setting_of_on_or_off_reads_as_true_or_false(void)
{
    TEST_ASSERT_EQUAL_INT(0, setting("wrap", "[on|off]", (const char *const[]){"on"}, 1u));
    TEST_ASSERT_EQUAL_INT(0, setting("wrap", NULL, NULL, 0u));
    TEST_ASSERT_EQUAL_INT(0, setting("wrap", "[on|off]", (const char *const[]){"off"}, 1u));
    TEST_ASSERT_EQUAL_INT(0, setting("wrap", NULL, NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("true\nfalse\n", s_out_text);
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("wrap", "[on|off]", (const char *const[]){"maybe"}, 1u));
    TEST_ASSERT_TRUE(printed(&s_err, "maybe"));
}

void test_a_setting_whose_words_repeat_keeps_one_to_a_line(void)
{
    TEST_ASSERT_EQUAL_INT(0, setting("paths", "<path>...", (const char *const[]){"a", "b"}, 2u));
    TEST_ASSERT_EQUAL_INT(0, setting("paths", NULL, NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_out, "a\nb"));
    // a name of two bytes takes no line of its own
    TEST_ASSERT_EQUAL_INT(0, setting("pair", "<>", (const char *const[]){"a", "b"}, 2u));
}

void test_a_setting_past_its_room_or_that_the_disk_refuses_says_why(void)
{
    static char word[1u << 17u];
    memor.set(&(MemoriaCfg){.dst = word, .val = 'x', .bytes = sizeof(word) - 1u});
    word[sizeof(word) - 1u] = '\0';
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("theme", "<name>", (const char *const[]){word}, 1u));
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("wrap", "[on|off]", (const char *const[]){word}, 1u));
    // the reader's folder is a file, which takes no settings
    char file[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_root, .relative = "a.c", .joined = file);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_home, .src = file, .cap = sizeof(s_home)});
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("theme", "<name>", (const char *const[]){"dark"}, 1u));
}

void test_a_setting_that_the_window_refuses_says_why(void)
{
    s_named = "t";
    s_reach_answer = 1;
    s_reach_done = 0;
    s_reach_text = "no window";
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("theme", "<name>", (const char *const[]){"dark"}, 1u));
    TEST_ASSERT_EQUAL_STRING("no window\n", s_err_text);
    s_reach_done = 1;
    TEST_ASSERT_EQUAL_INT(0, setting("theme", "<name>", (const char *const[]){"dark"}, 1u));
    s_reach_answer = 0;
    s_named = NULL;
    s_tree_found_here = 0;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("theme", "<name>", (const char *const[]){"dark"}, 1u));
    TEST_ASSERT_TRUE(printed(&s_err, "the window refused"));
}

void test_a_setting_with_no_folder_or_no_cell_ends_at_once(void)
{
    TEST_ASSERT_EQUAL_INT(0, setting("theme", "<name>", (const char *const[]){"dark"}, 1u));
    // the value's text of 4 bytes, and its 0
    s_refused_size = 5u;
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, setting("theme", NULL, NULL, 0u));
    s_refused_size = sizeof(CliConsoleSettingCell);
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, setting("theme", NULL, NULL, 0u));
    s_refused_size = 0u;
    s_home_named = 0;
    TEST_ASSERT_EQUAL_INT(CLI_NO_CODE, setting("theme", NULL, NULL, 0u));
    TEST_ASSERT_TRUE(printed(&s_err, cli_message("at-terminal.impero-cannot-find-settings")));
}

// ---- a word that names a file ----

static char s_word_out_text[CLI_PATH_MAX_LEN];
static char s_word_err_text[CLI_ERR_MSG_MAX_LEN];

// the word `word` read as a file of the tree: what the call answers. Its out and its errors stay in the two texts
static int file_word(const char *word)
{
    VerbaLinea out = {s_word_out_text, sizeof(s_word_out_text), 0ULL};
    VerbaLinea err_msg = {s_word_err_text, sizeof(s_word_err_text), 0ULL};
    const int answer =
        cli_file_word(&(CliCommandLineOutCtx){.out = &out, .word_text = word, .err_msg = &err_msg, .named = s_named});
    (void)mmgr_line_finish(&out);
    (void)mmgr_line_finish(&err_msg);
    return answer;
}

// the whole path of `name` in the tree, then `rest`
static const char *word_of(const char *name, const char *rest)
{
    static char word[CLI_PATH_MAX_LEN + 16u];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, rest);
    (void)mmgr_line_finish(&line);
    return word;
}

void test_a_word_names_a_file_of_the_tree_with_its_line_and_column(void)
{
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a.c", ":3:4")));
    TEST_ASSERT_EQUAL_STRING("a.c:3:4", s_word_out_text);
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a.c", ":3")));
    TEST_ASSERT_EQUAL_STRING("a.c:3", s_word_out_text);
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a.c", "")));
    TEST_ASSERT_EQUAL_STRING("a.c", s_word_out_text);
}

void test_a_word_that_names_no_file_answers_minus_one(void)
{
    TEST_ASSERT_EQUAL_INT(-1, file_word(word_of("a.c", ":x")));
    TEST_ASSERT_EQUAL_INT(-1, file_word(word_of("a.c", ":")));
    TEST_ASSERT_EQUAL_INT(-1, file_word(word_of("b.c", "")));
    TEST_ASSERT_EQUAL_INT(-1, file_word(":3"));
    static char long_word[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = long_word, .val = 'l', .bytes = CLI_PATH_MAX_LEN + 4u});
    long_word[CLI_PATH_MAX_LEN + 4u] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, file_word(long_word));
}

void test_a_file_outside_the_tree_answers_zero_with_why(void)
{
    s_tree_found = 0;
    TEST_ASSERT_EQUAL_INT(0, file_word(word_of("a.c", "")));
    TEST_ASSERT_EQUAL_STRING("no tree there", s_word_err_text);
    s_tree_found = 1;
    static char other[CLI_PATH_MAX_LEN];
    cli_unity_folder("command_line_console_other", other);
    s_tree_given = other;
    TEST_ASSERT_EQUAL_INT(0, file_word(word_of("a.c", "")));
    TEST_ASSERT_NOT_EQUAL(0, s_word_err_text[0]);
    // a tree whose name the file's folder only begins with
    static char cut[CLI_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = cut, .src = s_root, .cap = sizeof(cut)});
    cut[CLI_UNITY_LENGTH(cut) - 1u] = '\0';
    s_tree_given = cut;
    TEST_ASSERT_EQUAL_INT(0, file_word(word_of("a.c", "")));
}

void test_a_tree_named_with_its_separator_holds_its_files(void)
{
    // the separator that the file's whole path holds after the tree, as this system writes it
    static char full[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx,
                                .path = word_of("a.c", ""), .full = full, .capacity = sizeof(full)));
    const char separator = full[CLI_UNITY_LENGTH(s_root)];
    static char separated[CLI_PATH_MAX_LEN];
    VerbaLinea line = {separated, sizeof(separated), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, separator);
    (void)mmgr_line_finish(&line);
    s_tree_given = separated;
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a.c", "")));
    TEST_ASSERT_EQUAL_STRING("a.c", s_word_out_text);
    // a tree named with the other separator, which the file's path does not begin with
    separated[CLI_UNITY_LENGTH(separated) - 1u] = (separator == '/') ? '\\' : '/';
    TEST_ASSERT_EQUAL_INT(0, file_word(word_of("a.c", "")));
}

void test_a_tree_with_an_empty_name_holds_each_whole_path(void)
{
    s_tree_given = "";
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a.c", "")));
}

void test_a_file_whose_name_holds_the_separator_of_windows_lies_in_its_tree(void)
{
    // The tree a, whose folder holds no file, and the file a\b.c beside it, whose name begins with that tree's. On
    // Windows the file is b.c in the folder a
    static char folder[CLI_PATH_MAX_LEN];
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = folder, .src = word_of("a", ""), .cap = sizeof(folder)});
    TEST_ASSERT_TRUE(EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder));
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx,
                                .path = word_of("a\\b.c", ""), .bytes = "b\n", .size = 2u));
    // the tree named as this system writes its whole path
    static char tree[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = folder,
                                .full = tree, .capacity = sizeof(tree)));
    s_tree_given = tree;
    TEST_ASSERT_EQUAL_INT(1, file_word(word_of("a\\b.c", "")));
    TEST_ASSERT_EQUAL_STRING("b.c", s_word_out_text);
}

void test_a_word_whose_whole_path_passes_its_room_answers_minus_one(void)
{
    // a relative word that fits, whose whole path from the working folder does not
    static char word[CLI_PATH_MAX_LEN - 8u];
    memor.set(&(MemoriaCfg){.dst = word, .val = 'r', .bytes = sizeof(word) - 1u});
    word[sizeof(word) - 1u] = '\0';
    TEST_ASSERT_EQUAL_INT(-1, file_word(word));
}

void test_a_setting_that_names_no_words_joins_its_words_with_spaces(void)
{
    TEST_ASSERT_EQUAL_INT(0, setting("theme", NULL, (const char *const[]){"dark", "blue"}, 2u));
    TEST_ASSERT_EQUAL_INT(0, setting("theme", NULL, NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("dark blue\n", s_out_text);
}

void test_a_command_past_the_room_of_a_line_prints_empty_lines(void)
{
    static char command[1u << 17u];
    memor.set(&(MemoriaCfg){.dst = command, .val = 'c', .bytes = sizeof(command) - 1u});
    command[sizeof(command) - 1u] = '\0';
    s_telemetry = "1";
    TEST_ASSERT_EQUAL_INT(CLI_WRONG, console(command, NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("\n\n", s_err_text);
}

// ---- the cases of the first suite test_command_line ----

// the max lines and messages a case records
#define RECORDED_LINES 64u

// The lines a wrapping wrote
typedef struct
{
    char line[RECORDED_LINES][256];
    unsigned int count;
} WrappedLines;

static WrappedLines s_lines;

static void command_line_set_up(void)
{
    s_tree_own = 1;
    cli_unity_begun();
    s_lines.count = 0u;
}

static void command_line_tear_down(void)
{
}

// the console refuses a console command that no part of it runs, in place of a run of a job
void test_a_console_command_that_no_part_runs_is_refused(void)
{
    TEST_ASSERT_EQUAL_INT(CLI_WRONG,
                          EMBED_CALL(cli_command_line_words_count_internal.console, CliCommandLineWordsCountCtx,
                                     .command = "no-such-part", .named = NULL, .words = NULL, .count = 0u));
}

// ---- each first suite's fixture, by the cases that came from it ----

static const char *const s_fixture_command_line_console[] = {
    "test_a_command_of_no_part_says_so_and_its_telemetry_says_none",
    "test_a_command_past_the_room_of_a_line_prints_empty_lines",
    "test_a_file_outside_the_tree_answers_zero_with_why",
    "test_a_file_whose_name_holds_the_separator_of_windows_lies_in_its_tree",
    "test_a_job_runs_or_shows_by_its_name",
    "test_a_protocol_command_goes_to_the_window_open_on_the_tree",
    "test_a_protocol_command_keeps_the_words_that_a_launch_takes",
    "test_a_protocol_command_with_no_window_runs_here",
    "test_a_pull_outside_any_tree_says_so",
    "test_a_pull_prints_the_hash_of_the_state_that_it_checked_out",
    "test_a_reading_or_the_command_of_a_job_runs_here",
    "test_a_reason_or_a_word_past_its_room_prints_an_empty_line",
    "test_a_relay_runs_on_its_tree_or_clones_the_served_one",
    "test_a_relay_that_finds_no_tree_or_no_folder_or_ends_says_why",
    "test_a_setting_of_on_or_off_reads_as_true_or_false",
    "test_a_setting_past_its_room_or_that_the_disk_refuses_says_why",
    "test_a_setting_saved_goes_to_the_window_and_reads_back",
    "test_a_setting_that_names_no_words_joins_its_words_with_spaces",
    "test_a_setting_that_the_window_refuses_says_why",
    "test_a_setting_whose_words_repeat_keeps_one_to_a_line",
    "test_a_setting_with_no_folder_or_no_cell_ends_at_once",
    "test_a_tree_named_with_its_separator_holds_its_files",
    "test_a_tree_with_an_empty_name_holds_each_whole_path",
    "test_a_word_names_a_file_of_the_tree_with_its_line_and_column",
    "test_a_word_that_names_no_file_answers_minus_one",
    "test_a_word_whose_whole_path_passes_its_room_answers_minus_one",
    "test_an_install_says_its_lines_and_asks_the_terminal",
    "test_an_install_whose_options_or_run_fail_says_why",
    "test_auto_report_prints_set_or_refuses_its_word",
    "test_each_command_that_passes_its_words_on_ends_with_its_part_s_code",
    "test_keys_and_about_print_what_they_name",
    "test_tessera_takes_one_job_on_a_tree",
    "test_the_console_with_no_cell_for_its_texts_ends_at_once",
    "test_the_dev_container_comes_up_and_prints_docker_and_its_address",
    "test_the_far_host_and_serve_run_on_the_tree_that_they_name",
    "test_the_lists_of_the_tree_go_to_their_parts",
    "test_the_report_page_opens_with_its_category_and_title",
    "test_user_css_names_the_stylesheet_or_says_why_not",
    NULL};
static const char *const s_fixture_command_line[] = {"test_a_console_command_that_no_part_runs_is_refused", NULL};

// whether the case that runs is among `cases`
static int fixture_holds(const char *const *cases)
{
    for (unsigned int at = 0u; cases[at] != NULL; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = Unity.CurrentTestName, .other = cases[at], .cap = CLI_POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

void setUp(void)
{
    if (fixture_holds(s_fixture_command_line_console))
    {
        command_line_console_set_up();
    }
    if (fixture_holds(s_fixture_command_line))
    {
        command_line_set_up();
    }
}

void tearDown(void)
{
    if (fixture_holds(s_fixture_command_line_console))
    {
        command_line_console_tear_down();
    }
    if (fixture_holds(s_fixture_command_line))
    {
        command_line_tear_down();
    }
}
