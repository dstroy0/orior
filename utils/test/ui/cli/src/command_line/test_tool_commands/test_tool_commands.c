// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_tool_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/tool_commands.c
//
// The containers, the profiler, the servers, the terminal and the other parts that the commands drive are stand-ins.
// Thus no case starts a program, opens a window or writes a setting. The panes are those of the CLI
#include "includes/develop/editor/view.h"
#include "includes/develop/servers/servers.h"
#include "includes/develop/terminal/terminal_tabs.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/command_line/reader_menus.h"
#include "includes/program/command_line/saved_setting.h"
#include "includes/program/plugins/plugins.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/command_line/project_commands.h"
#include "ui/cli/src/command_line/tool_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/command_line/view_panes.h"
#include "ui/cli/src/databases/db_pane.h"
#include "ui/cli/src/debug/profile_pane.h"
#include "ui/cli/src/deploy/containers_pane.h"
#include "ui/cli/src/editor/quick.h"
#include "ui/cli/src/preview/latex_export.h"
#include "ui/cli/src/scripts/scripts.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[1024];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// the word `name` and the word `word` after a dash
static void called_with(const char *name, const char *word)
{
    char text[256];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, '-');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
    called(text);
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

static int ask_given(const CliViewCommandsCfg *args)
{
    called_with("ask", args->name);
    return 1;
}

// whether the part that a command drives takes it. One that refuses writes the word `refused`, where it can
static int s_takes;

static int taken_with(const char *name, const char *word, VerbaLinea *err_msg)
{
    called_with(name, word);
    if (!s_takes && (err_msg != EMBED_NULL))
    {
        mmgr_line_put(err_msg, "refused");
    }
    return s_takes;
}

static int containers_read_given(const CliContainersPaneCfg *args)
{
    (void)args;
    return taken_with("containers", "read", EMBED_NULL);
}

static void containers_kind_given(const CliContainersPaneCfg *args)
{
    called_with("kind", (args->kind == CLI_CONTAINERS_PODS) ? "pods" : "docker");
}

static int containers_act_given(const CliContainersPaneCfg *args)
{
    return taken_with(args->act, args->name, EMBED_NULL);
}

static int containers_command_given(const CliContainersPaneCfg *args)
{
    args->line_out->word[0] = "docker";
    args->line_out->count = 1u;
    return taken_with(args->act, args->words[0], EMBED_NULL);
}

static const CliContainersPaneNs s_test_containers = {.kind_set = containers_kind_given,
                                                      .read = containers_read_given,
                                                      .act = containers_act_given,
                                                      .command = containers_command_given};

// whether a profile runs now, and whether the function of a row has its file in the tree
static int s_profiling;
static int s_placed;

static int profile_start_given(const CliProfilePaneCfg *args)
{
    return taken_with("start", (args->remote != EMBED_NULL) ? args->remote : args->path, args->err_msg);
}

static void profile_status_given(const CliProfilePaneCfg *args)
{
    args->status_out->running = s_profiling;
}

static void profile_stop_given(const CliProfilePaneCfg *args)
{
    (void)args;
    called("stop");
}

static int profile_function_given(const CliProfilePaneCfg *args)
{
    VerbaLinea line = {args->row->path, EMBED_SIZEOF(args->row->path), 0ULL};
    mmgr_line_put(&line, "a.py");
    (void)mmgr_line_finish(&line);
    args->row->line = 4u;
    args->row->placed = s_placed;
    return taken_with("function", args->words[0], args->err_msg);
}

static int profile_zoom_given(const CliProfilePaneCfg *args)
{
    return taken_with("zoom", args->words[0], args->err_msg);
}

static int profile_zoom_out_given(const CliProfilePaneCfg *args)
{
    return taken_with("zoom", "out", args->err_msg);
}

static void profile_whole_given(const CliProfilePaneCfg *args)
{
    (void)args;
    called("whole");
}

static const CliProfilePaneNs s_test_profile = {.start = profile_start_given,
                                                .stop = profile_stop_given,
                                                .status = profile_status_given,
                                                .function = profile_function_given,
                                                .zoom = profile_zoom_given,
                                                .zoom_out = profile_zoom_out_given,
                                                .whole = profile_whole_given};

static int language_given(const PluginsLanguagesPathCfg *args)
{
    const int python = cellul.has(
        &(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN, .other = ".py", .other_cap = PATH_MAX_LEN});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = python ? "python" : "text", .cap = NAME_MAX_LEN});
    return 1;
}

static int terminal_run_given(const TerminalTabsCfg *args)
{
    called_with("run", args->name);
    return s_takes;
}

static int terminal_command_given(const TerminalTabsCfg *args)
{
    const int known = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "terminal-new", .cap = LABEL_MAX_LEN});
    if (known)
    {
        called("terminal");
    }
    return known;
}

static int remote_given(const CliProjectCfg *args)
{
    called_with("remote", args->address);
    return 1;
}

static void setting_given(const SavedSettingCfg *args)
{
    called_with(args->key, args->value);
}

static int menus_file_given(const ReaderMenusCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "menus.json", .cap = PATH_MAX_LEN});
    return 1;
}

static int reveal_given(const PathErrMsgNameCtx *args)
{
    return taken_with("reveal", args->path, args->err_msg);
}

// the count of the paths that the servers got, and the last of them
static unsigned int s_paths;
static char s_path_last[PATH_MAX_LEN];

static unsigned int stop_idle_given(const ServersPathsCfg *args)
{
    s_paths = args->count;
    if (args->count != 0u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = s_path_last, .src = args->paths[args->count - 1u], .cap = EMBED_SIZEOF(s_path_last)});
    }
    return 2u;
}

static int quick_given(const CliQuickCfg *args)
{
    const int known = cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "palette", .cap = LABEL_MAX_LEN});
    if (known)
    {
        called_with((args->key != EMBED_NULL) ? "quick" : "quick-no-view", args->text);
    }
    return known;
}

static int latex_given(const CliLatexExportCfg *args)
{
    const int known = cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "export-as-pdf", .cap = LABEL_MAX_LEN});
    if (known)
    {
        *args->ran_out = 0;
    }
    return known;
}

static int database_given(const CliDbPaneTreeCfg *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "db-choose", .cap = LABEL_MAX_LEN});
}

static const struct
{
    int (*ask)(const CliViewCommandsCfg *args);
} s_test_view = {ask_given};
static const PluginsLanguagesPathNs s_test_languages = {.language_for = language_given};
static const CliProjectCommandsNs s_test_project = {.remote = remote_given};
static const SavedSettingNs s_test_settings = {.save = setting_given};
static const ReaderMenusNs s_test_menus = {.file = menus_file_given};
static const PathErrMsgNameNs s_test_reveal = {.home_reveal = reveal_given};
// the count of the plugins that took time
static unsigned int s_slow;

static unsigned int timed_given(const CliScriptsCfg *args)
{
    for (unsigned int at = 0u; at < s_slow; at += 1u)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->timed_out[at].id, .src = "tex", .cap = NAME_MAX_LEN});
        args->timed_out[at].spent_ms = 30ULL;
        args->timed_out[at].asks = 2ULL;
        args->timed_out[at].most_ms = 20ULL;
    }
    *args->untimed_out = 0ULL;
    return s_slow;
}

static const struct
{
    unsigned int (*timed)(const CliScriptsCfg *args);
} s_test_scripts = {timed_given};
static const CliQuickNs s_test_quick = {.open = quick_given};
static const CliLatexExportNs s_test_latex = {.command = latex_given};
static const CliDbPaneTreeNs s_test_database = {.command = database_given};

#define notice_post notice_given
#define cli_view_commands s_test_view
#define cli_containers_pane s_test_containers
#define cli_profile_pane s_test_profile
#define plugins_languages_path s_test_languages
#define terminal_tabs_run terminal_run_given
#define terminal_tabs_command terminal_command_given
#define cli_project_commands s_test_project
#define saved_setting s_test_settings
#define reader_menus s_test_menus
#define path_err_msg_name_internal s_test_reveal
#define servers_stop_idle stop_idle_given
#define cli_quick s_test_quick
#define cli_scripts s_test_scripts
#define cli_latex_export s_test_latex
#define cli_db_pane_tree s_test_database
#include "ui/cli/src/command_line/tool_commands.c"
#undef notice_post
#undef cli_view_commands
#undef cli_containers_pane
#undef cli_profile_pane
#undef plugins_languages_path
#undef terminal_tabs_run
#undef terminal_tabs_command
#undef cli_project_commands
#undef saved_setting
#undef reader_menus
#undef path_err_msg_name_internal
#undef servers_stop_idle
#undef cli_quick
#undef cli_scripts
#undef cli_latex_export
#undef cli_db_pane_tree

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];

static void views_ended(void)
{
    while (editor_view_count() != 0u)
    {
        view_file_close(&(ViewAtCfg){.at = editor_view_count() - 1u});
    }
}

void setUp(void)
{
    cli_unity_begun();
    views_ended();
    cli_view_panes_begin();
    (void)cli_tool_commands_wish_taken();
    (void)cli_view_opens_taken();
    s_takes = 1;
    s_profiling = 0;
    s_placed = 1;
    s_paths = 99u;
    s_slow = 0u;
    s_path_last[0] = '\0';
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    cli_unity_folder("build/tool_tree", s_tree);
}

void tearDown(void)
{
    views_ended();
}

// the file `name` of the tree on display
static void displayed(const char *name)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_unity_file(s_tree, name, "one\n");
    TEST_ASSERT_TRUE_MESSAGE(view_file_open(s_tree, name, 20u, 80u, EMBED_NULL, &err_msg) >= 0, name);
}

// the command `name` run with the words `first` and `second`, each EMBED_NULL for none. What the command gave, -1 where
// the module has no command of the name
static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    (void)cli_tool_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_tree, .ran_out = &answer});
    return answer;
}

// the tool `name` is at the foot
static void at_foot(const char *name)
{
    const int foot = cli_view_panes()->sides.foot;
    TEST_ASSERT_TRUE_MESSAGE(foot >= 0, name);
    TEST_ASSERT_EQUAL_STRING(name, cli_view_tools[foot].name);
}

// the last command gave its refusal with the message `id`
static void said(const char *id)
{
    TEST_ASSERT_EQUAL_STRING(command_line_message(id), s_notice);
}

// ---- the containers ----

void test_the_containers_read_and_change_their_kind_with_the_pane_at_the_foot(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("containers-type", "pods", EMBED_NULL));
    at_foot("containers");
    TEST_ASSERT_EQUAL_INT(1, ran("containers-type", "docker", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("containers-read", EMBED_NULL, EMBED_NULL));
    at_foot("containers");
    TEST_ASSERT_EQUAL_STRING(" kind-pods kind-docker containers-read", s_calls);
    TEST_ASSERT_EQUAL_INT(0, ran("containers-type", "boats", EMBED_NULL));
    said("containers.type-needed");
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("containers-read", EMBED_NULL, EMBED_NULL));
    said("containers.refreshing");
}

void test_a_container_starts_and_stops_and_one_that_is_busy_says_so(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("container-start", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("container-stop", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("container-restart", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" start-web stop-web restart-web", s_calls);
    at_foot("containers");
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("container-start", "web", EMBED_NULL));
    said("containers.busy");
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("container-start", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" ask-container-start", s_calls);
}

void test_the_logs_and_the_programs_of_a_container_run_in_a_tab_of_the_terminal(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("container-logs", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("container-terminal", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("container-run", "web", "ls"));
    TEST_ASSERT_EQUAL_STRING(" logs-web run-docker terminal-web run-docker run-web run-docker", s_calls);
    TEST_ASSERT_EQUAL_UINT(CLI_TOOL_WISH_TERMINAL, cli_tool_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(0u, cli_tool_commands_wish_taken());
    // a program needs its name after that of the container
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("container-run", "web", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" ask-container-run", s_calls);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("container-logs", "web", EMBED_NULL));
    said("window-containers.window-cannot-make-command");
    TEST_ASSERT_EQUAL_UINT(0u, cli_tool_commands_wish_taken());
}

void test_a_folder_of_a_container_opens_as_a_far_tree(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("container-open", "web", "/srv"));
    TEST_ASSERT_EQUAL_STRING(" remote-docker:web:/srv", s_calls);
    static char s_folder[PATH_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_folder, .val = 'a', .bytes = EMBED_SIZEOF(s_folder) - 1u});
    TEST_ASSERT_EQUAL_INT(0, ran("container-open", "web", s_folder));
    said("containers.folder-too-long");
}

// ---- the profiler ----

void test_a_python_file_on_display_profiles_here_or_on_a_far_machine(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("profile", EMBED_NULL, EMBED_NULL));
    said("profile.no-file");
    displayed("a.txt");
    TEST_ASSERT_EQUAL_INT(0, ran("profile", EMBED_NULL, EMBED_NULL));
    said("profile.python-only");
    displayed("a.py");
    TEST_ASSERT_EQUAL_INT(1, ran("profile", EMBED_NULL, EMBED_NULL));
    at_foot("profile");
    TEST_ASSERT_EQUAL_INT(1, ran("profile-remote", "me@host:/srv", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("profile-remote", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" start-a.py start-me@host:/srv ask-profile-remote", s_calls);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("profile", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
}

void test_a_profile_stops_only_where_one_runs(void)
{
    TEST_ASSERT_EQUAL_INT(0, ran("stop-profile", EMBED_NULL, EMBED_NULL));
    said("profile.not-running");
    s_profiling = 1;
    TEST_ASSERT_EQUAL_INT(1, ran("stop-profile", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" stop", s_calls);
}

void test_a_function_of_the_profile_waits_for_the_view_at_its_line(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("profile-open", "f", EMBED_NULL));
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("a.py", open->path);
    TEST_ASSERT_TRUE(open->placed);
    TEST_ASSERT_EQUAL_UINT64(4ULL, open->place.line);
    s_placed = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("profile-open", "f", EMBED_NULL));
    said("profile.file-outside");
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("profile-open", "f", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
    TEST_ASSERT_NULL(cli_view_opens_taken());
}

void test_the_graph_of_the_profile_zooms_in_and_out(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("profile-zoom", "f", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("profile-zoom-out", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("profile-whole", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" zoom-f zoom-out whole", s_calls);
    at_foot("profile");
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("profile-zoom", "f", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
}

// ---- the program ----

void test_the_place_of_the_sync_saves_and_the_menus_of_the_reader_open(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("sync.place", "/srv", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("sync.place", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("menus-and-toolbar", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" sync.place-/srv ask-sync.place reveal-menus.json", s_calls);
    s_takes = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("menus-and-toolbar", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING("refused", s_notice);
}

void test_the_memory_budget_saves_a_number_inside_its_bounds(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("memory-budget", "500", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" memory-budget-500", s_calls);
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_EQUAL_INT(0, ran("memory-budget", "12", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("memory-budget", "500x", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("memory-budget", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" memory-budget-500 ask-memory-budget", s_calls);
}

void test_the_plugins_that_took_the_most_time_are_in_a_notice(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("find-slow-plugin", EMBED_NULL, EMBED_NULL));
    said("view.slow-plugins-none");
    s_slow = 7u;
    TEST_ASSERT_EQUAL_INT(1, ran("find-slow-plugin", EMBED_NULL, EMBED_NULL));
    CLI_TEST_ASSERT_CONTAINS("tex", s_notice);
}

void test_the_servers_of_no_open_view_stop(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("servers-stop-idle", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, s_paths);
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    displayed("a.txt");
    displayed("b.txt");
    TEST_ASSERT_EQUAL_INT(1, ran("servers-stop-idle", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(2u, s_paths);
    TEST_ASSERT_EQUAL_STRING("b.txt", s_path_last);
}

void test_a_path_opens_its_file_and_no_box(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("file", "a.txt:3", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_tool_commands_wish_taken());
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING("a.txt:3", open->path);
}

void test_a_part_with_its_own_commands_gets_the_names_that_the_table_does_not_have(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("palette", "save", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_TOOL_WISH_QUICK, cli_tool_commands_wish_taken());
    displayed("a.txt");
    TEST_ASSERT_EQUAL_INT(1, ran("palette", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" quick-no-view-save quick-", s_calls);
    (void)cli_tool_commands_wish_taken();
    TEST_ASSERT_EQUAL_INT(1, ran("db-choose", "a", EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(0u, cli_tool_commands_wish_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("terminal-new", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_TOOL_WISH_TERMINAL, cli_tool_commands_wish_taken());
    // the export says itself what came of it
    TEST_ASSERT_EQUAL_INT(0, ran("export-as-pdf", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(-1, ran("no-such-command", EMBED_NULL, EMBED_NULL));
}
