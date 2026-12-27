// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_project_commands.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/command_line/project_commands.c
//
// The source compiles here with stand-ins for the start of a program, the picker, the clone, the threads,
// the mounts and the settings. Thus no case opens a window, asks the reader for a file or reaches a far host. A thread
// runs its call at once. The files and the folders of a case are in a tree of its own under build/
#include "includes/base/system_calls/system_calls.h"
#include "includes/program/command_line/command_line.h"
#include "includes/program/command_line/command_line_base.h"
#include "includes/program/command_line/saved_setting.h"
#include "includes/text/messages/messages.h"
#include "ui/cli/src/code/git.h"
#include "ui/cli/src/command_line/project_commands.h"
#include "ui/cli/src/command_line/view_opens.h"
#include "ui/cli/src/editor/files.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, EMBED_SIZEOF(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    return cellul.has(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES, .other = part, .other_cap = POOL_BYTES});
}

static char s_notice[ERR_MSG_MAX_LEN];

static void notice_given(const NoticesCfg *args)
{
    VerbaLinea line = {s_notice, EMBED_SIZEOF(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

// the top of the tree, EMBED_NULL for none
static const char *s_root;

static const char *root_given(void)
{
    return s_root;
}

static void refresh_given(void)
{
}

static void woken_given(void)
{
    called("woken");
}

// a setting saved, as `key=value`
static void save_given(const SavedSettingCfg *args)
{
    char word[128];
    VerbaLinea line = {word, EMBED_SIZEOF(word), 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '=');
    mmgr_line_put(&line, args->value);
    (void)mmgr_line_finish(&line);
    called(word);
}

// A mount of a file or a folder beside the tree: whether it refuses, with why where the case names one. A mount that
// works takes the name m1
static int s_mount_refused;
static const char *s_mount_why;

static int mount_given(const PathErrMsgNameCtx *args)
{
    if (s_mount_refused)
    {
        mmgr_line_put(args->err_msg, s_mount_why);
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->name_out, .src = "m1", .cap = NAME_MAX_LEN});
    return 1;
}

// This program's own path, known or not; the folder that the reader picks, EMBED_NULL for none
static int s_program_known;
static const char *s_picked;

static int program_own_given(const PathCapacityCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "/bin/tab", .cap = args->capacity_bytes});
    return s_program_known;
}

static int file_pick_given(const PathCapacityCtx *args)
{
    if (s_picked != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_picked, .cap = args->capacity_bytes});
    }
    return s_picked != EMBED_NULL;
}

// A start of this program again: whether it starts, with why where it does not. Its settings go into the record, a
// word each as `name=value`. A setting with no value, which the start takes out, goes in as its name alone
static int s_spawns;
static const char *s_spawn_why;

static int spawn_given(const WordsErrMsgCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char word[PATH_MAX_LEN + 32u];
        VerbaLinea line = {word, EMBED_SIZEOF(word), 0ULL};
        mmgr_line_put(&line, args->settings[at].name);
        if (args->settings[at].value != EMBED_NULL)
        {
            mmgr_line_ch(&line, '=');
            mmgr_line_put(&line, args->settings[at].value);
        }
        (void)mmgr_line_finish(&line);
        called(word);
    }
    if (!s_spawns)
    {
        mmgr_line_put(args->err_msg, s_spawn_why);
    }
    return s_spawns;
}

// Git's clones: the parent folder of the clones, a clone's own folder, and the clone. Each refuses where the case says,
// with why. A clone's folder is `repo` in the parent, or a name past a path's room where the case says
static int s_parent_refused;
static int s_folder_refused;
static int s_long_target;
static int s_clones;
static const char *s_git_why;
static char s_parent[PATH_MAX_LEN];

static int opened_parent_given(const CliGitErrMsgFolderCfg *args)
{
    if (s_parent_refused)
    {
        mmgr_line_put(args->err_msg, s_git_why);
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder, .src = s_parent, .cap = PATH_MAX_LEN});
    return 1;
}

static int clone_folder_given(const CliGitErrMsgFolderCfg *args)
{
    if (s_folder_refused)
    {
        mmgr_line_put(args->err_msg, s_git_why);
        return 0;
    }
    if (s_long_target)
    {
        memor.set(&(MemoriaCfg){.dst = args->folder, .val = 'r', .bytes = PATH_MAX_LEN - 3u});
        args->folder[PATH_MAX_LEN - 3u] = '\0';
        return 1;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->parent, .relative = "repo", .joined = args->folder);
    return 1;
}

static int clone_given(const CliGitErrMsgCfg *args)
{
    args->progress_line(&(EachLineEndedCfg){.context = args->context, .line = "Cloning", .ended = 1});
    if (!s_clones)
    {
        mmgr_line_put(args->err_msg, s_git_why);
    }
    return s_clones;
}

// a thread's start: it runs the thread's call at once, or refuses
static int s_threads_start;

static int thread_start_given(const ThreadCtx *args)
{
    if (s_threads_start)
    {
        args->thread->run(args->thread->context);
    }
    return s_threads_start;
}

// the workspace file that ORIOR_WORKSPACE names, EMBED_NULL where the environment has no such name
static const char *s_workspace;

static int environment_read_given(const QueryNameValueCtx *args)
{
    if (s_workspace != EMBED_NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_workspace, .cap = args->capacity});
    }
    return s_workspace != EMBED_NULL;
}

static const PathErrMsgNameNs s_test_mount = {.mount = mount_given};
static const PathCapacityNs s_test_program = {.program_own = program_own_given, .file_pick = file_pick_given};
static const WordsErrMsgNs s_test_spawn = {.spawn = spawn_given};
static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};
static const CliGitErrMsgNs s_test_git = {.clone = clone_given};
static const CliGitErrMsgFolderNs s_test_git_folder = {.opened_parent = opened_parent_given,
                                                       .clone_folder = clone_folder_given};
static const ThreadNs s_test_thread = {.thread_start = thread_start_given};
static const SavedSettingNs s_test_settings = {.save = save_given};

#define notice_post notice_given
#define command_line_root root_given
#define cli_files_explorer_refresh refresh_given
#define path_err_msg_name_internal s_test_mount
#define path_capacity_internal s_test_program
#define words_err_msg_internal s_test_spawn
#define query_name_value_internal s_test_environment
#define cli_git_err_msg s_test_git
#define cli_git_err_msg_folder s_test_git_folder
#define thread_internal s_test_thread
#define saved_setting s_test_settings
#include "ui/cli/src/command_line/project_commands.c"
#undef notice_post
#undef command_line_root
#undef cli_files_explorer_refresh
#undef path_err_msg_name_internal
#undef path_capacity_internal
#undef words_err_msg_internal
#undef query_name_value_internal
#undef cli_git_err_msg
#undef cli_git_err_msg_folder
#undef thread_internal
#undef saved_setting

// ---- the fixture ----

static char s_tree[PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_mount_refused = 0;
    s_mount_why = "";
    s_program_known = 1;
    s_picked = EMBED_NULL;
    s_spawns = 1;
    s_spawn_why = "";
    s_workspace = EMBED_NULL;
    s_parent_refused = 0;
    s_folder_refused = 0;
    s_long_target = 0;
    s_clones = 1;
    s_git_why = "";
    s_threads_start = 1;
    // a case that stopped early leaves the end of its clone or picker on the ring, and its mark that one is out
    s_root = EMBED_NULL;
    (void)cli_project_commands_step();
    s_clone.out = 0;
    s_pick.out = 0;
    cli_project_commands_begin(EMBED_NULL);
    (void)cli_view_opens_taken();
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    cli_unity_folder("build/project_tree", s_tree);
    s_root = s_tree;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_parent, .src = s_tree, .cap = EMBED_SIZEOF(s_parent)});
}

void tearDown(void)
{
}

// the command `name` run with the words `first` and `second`, each EMBED_NULL for none. What the command gave, -1 where
// the module has no command of the name
static int ran(const char *name, const char *first, const char *second)
{
    const char *const words[2] = {first, second};
    int answer = -1;
    const unsigned int count = ((first != EMBED_NULL) ? 1u : 0u) + ((second != EMBED_NULL) ? 1u : 0u);
    (void)cli_project_commands_command(
        &(CliViewCommandsCfg){.name = name, .words = words, .count = count, .root = s_root, .ran_out = &answer});
    return answer;
}

// the file `path` waits for the view to open it
static void file_waits(const char *path)
{
    const CliViewOpen *const open = cli_view_opens_taken();
    TEST_ASSERT_NOT_NULL(open);
    TEST_ASSERT_EQUAL_STRING(path, open->path);
}

// ---- the paths and the settings ----

void test_a_path_is_whole_from_a_root_and_else_under_the_tree(void)
{
    char whole[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = "/etc/x", .path_out = whole);
    TEST_ASSERT_EQUAL_STRING("/etc/x", whole);
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = "x", .path_out = whole);
    TEST_ASSERT_TRUE(holds(whole, "project_tree/x"));
    s_root = EMBED_NULL;
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = "x", .path_out = whole);
    TEST_ASSERT_EQUAL_STRING("", whole);
}

void test_a_setting_saves_under_the_name_of_its_command_and_needs_its_word(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("environment", "none", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("auto-save-delay", "3", EMBED_NULL));
    // with no word the command asks for it and saves nothing
    TEST_ASSERT_EQUAL_INT(0, ran("environment", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" environment=none auto-save-delay=3", s_calls);
    TEST_ASSERT_EQUAL_INT(-1, ran("palette", EMBED_NULL, EMBED_NULL));
}

void test_the_view_shows_the_box_of_a_far_tree_the_trust_and_the_plugins_once(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("open-remote", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("manage-workspace-trust", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("reload-plugins", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_UINT(CLI_PROJECT_WISH_REMOTE | CLI_PROJECT_WISH_TRUST | CLI_PROJECT_WISH_PLUGINS,
                           cli_project_commands_wish_taken());
    TEST_ASSERT_EQUAL_UINT(0u, cli_project_commands_wish_taken());
}

// ---- the files and the folders ----

void test_a_file_made_or_named_waits_for_the_view(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("create-file", "made/a.c", EMBED_NULL));
    file_waits("made/a.c");
    // the file is there now, and the command makes no second one of its name
    TEST_ASSERT_EQUAL_INT(0, ran("create-file", "made/a.c", EMBED_NULL));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("open-file", "/srv/b.c", EMBED_NULL));
    file_waits("/srv/b.c");
}

void test_create_folder_makes_a_folder_in_the_tree(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("create-folder", "made", EMBED_NULL));
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_project_commands.whole, CliProjectCfg, .path = "made", .path_out = path);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = path));
    TEST_ASSERT_EQUAL_INT(0, ran("create-folder", EMBED_NULL, EMBED_NULL));
}

void test_a_file_added_mounts_and_opens_and_a_folder_added_only_mounts(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("add-folder", "/srv", EMBED_NULL));
    TEST_ASSERT_NULL(cli_view_opens_taken());
    TEST_ASSERT_EQUAL_INT(1, ran("add-file", "/srv/a.c", EMBED_NULL));
    file_waits("@m1");
    s_mount_refused = 1;
    s_mount_why = "no such file";
    TEST_ASSERT_EQUAL_INT(0, ran("add-file", "/srv/a.c", EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_notice, "no such file"));
    TEST_ASSERT_EQUAL_INT(0, ran("file-remove", "@none", EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_notice, "@none"));
}

void test_with_no_tree_a_project_with_no_folder_named_a_template_saved_and_a_trust_ask_are_refused(void)
{
    s_root = EMBED_NULL;
    static const char *const s_refused[4][3] = {{"create-project", "c", "made"},
                                                {"retain-template", EMBED_NULL, EMBED_NULL},
                                                {"manage-workspace-trust", EMBED_NULL, EMBED_NULL},
                                                {"create-repository", EMBED_NULL, EMBED_NULL}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_EQUAL_INT(0, ran(s_refused[at][0], s_refused[at][1], s_refused[at][2]));
        TEST_ASSERT_EQUAL_STRING(command_line_message("root.no-folder-open"), s_notice);
    }
    TEST_ASSERT_EQUAL_UINT(0u, cli_project_commands_wish_taken());
}

// ---- the workspace ----

void test_a_workspaces_folder_is_whole_or_from_its_files_own_folder_and_a_missing_one_is_none(void)
{
    cli_unity_file(s_tree, "w.code-workspace",
                   "{\"folders\":[{\"path\":\"/abs\"},{\"path\":\"rel\"},{\"path\":\"\"},{\"name\":\"x\"}]}");
    char workspace[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "w.code-workspace", .joined = workspace);
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_TRUE(project_folder(workspace, 0u, folder));
    TEST_ASSERT_EQUAL_STRING("/abs", folder);
    TEST_ASSERT_TRUE(project_folder(workspace, 1u, folder));
    char relative[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "rel", .joined = relative);
    TEST_ASSERT_EQUAL_STRING(relative, folder);
    TEST_ASSERT_FALSE(project_folder(workspace, 2u, folder));
    TEST_ASSERT_FALSE(project_folder(workspace, 3u, folder));
    TEST_ASSERT_FALSE(project_folder(workspace, 4u, folder));
    TEST_ASSERT_FALSE(project_folder("/nowhere.code-workspace", 0u, folder));
}

void test_a_workspaces_folder_past_a_paths_room_is_none(void)
{
    static char s_text[(2u * PATH_MAX_LEN) + 64u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, "{\"folders\":[{\"path\":\"");
    for (unsigned int at = 0u; at < PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\"},{\"path\":\"");
    for (unsigned int at = 0u; at < (PATH_MAX_LEN - 8u); at += 1u)
    {
        mmgr_line_ch(&line, 'g');
    }
    mmgr_line_put(&line, "\"}]}");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    cli_unity_file(s_tree, "long.code-workspace", s_text);
    char workspace[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "long.code-workspace",
               .joined = workspace);
    char folder[PATH_MAX_LEN];
    TEST_ASSERT_FALSE(project_folder(workspace, 0u, folder));
    TEST_ASSERT_FALSE(project_folder(workspace, 1u, folder));
}

// the workspace file that ORIOR_WORKSPACE names, empty for none and EMBED_NULL for no such name
static void workspace_named(const char *path)
{
    s_workspace = path;
}

void test_a_window_of_a_workspace_mounts_each_folder_after_the_first_and_a_refusal_says_why(void)
{
    workspace_named(EMBED_NULL);
    cli_project_commands_mounted();
    workspace_named("");
    cli_project_commands_mounted();
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    cli_unity_file(s_tree, "w.code-workspace", "{\"folders\":[{\"path\":\"a\"},{\"path\":\"b\"},{\"path\":\"c\"}]}");
    char workspace[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "w.code-workspace", .joined = workspace);
    workspace_named(workspace);
    cli_project_commands_mounted();
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    s_mount_refused = 1;
    s_mount_why = "no such folder";
    cli_project_commands_mounted();
    TEST_ASSERT_TRUE(holds(s_notice, "no such folder"));
    s_mount_why = "";
    s_notice[0] = '\0';
    cli_project_commands_mounted();
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- a window of its own ----

void test_a_folder_opens_in_a_window_of_its_own_with_its_workspace_or_its_file(void)
{
    s_root = "/tree";
    // the start takes out each setting with no value, and the new window does not get those of this one
    TEST_ASSERT_EQUAL_INT(1, ran("new-window", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("open-folder", "/srv", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE ORIOR_FILE ORIOR_ROOT=/srv ORIOR_WORKSPACE ORIOR_FILE",
                             s_calls);
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(
        EMBED_CALL(cli_project_commands.window, CliProjectCfg, .folder = "/tree", .workspace = "/w.code-workspace"));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE=/w.code-workspace ORIOR_FILE", s_calls);
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("tab-new-window", "a.c", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE ORIOR_FILE=a.c", s_calls);
    TEST_ASSERT_EQUAL_INT(0, ran("file-open-window", EMBED_NULL, EMBED_NULL));
    s_spawns = 0;
    s_spawn_why = "cannot start";
    TEST_ASSERT_EQUAL_INT(0, ran("new-window", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_notice, "cannot start"));
    s_program_known = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("new-window", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window.no-executable"), s_notice);
}

void test_a_workspace_opens_on_its_first_folder_and_one_with_none_says_so(void)
{
    cli_unity_file(s_tree, "w.code-workspace", "{\"folders\":[{\"path\":\"/abs\"}]}");
    TEST_ASSERT_EQUAL_INT(1, ran("open-workspace", "w.code-workspace", EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_calls, " ORIOR_ROOT=/abs ORIOR_WORKSPACE="));
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(0, ran("open-workspace", "none.code-workspace", EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_notice, "none.code-workspace"));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_far_tree_opens_in_a_window_of_its_own_and_an_address_that_is_not_far_says_so(void)
{
    TEST_ASSERT_EQUAL_INT(1, ran("open-remote", "me@host:/srv", EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_REMOTE=me@host:/srv", s_calls);
    static const char *const s_near[3] = {EMBED_NULL, "", "local:/srv"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_FALSE(EMBED_CALL(cli_project_commands.remote, CliProjectCfg, .address = s_near[at]));
        TEST_ASSERT_EQUAL_STRING(command_line_message("remote.address-needed"), s_notice);
    }
    s_spawns = 0;
    s_spawn_why = "cannot start";
    TEST_ASSERT_EQUAL_INT(0, ran("open-remote", "me@host:/srv", EMBED_NULL));
    TEST_ASSERT_TRUE(holds(s_notice, "cannot start"));
}

// ---- the repository ----

// the steps of the view until no worker makes a repository
static void repository_waited(void)
{
    const unsigned long long until = clock_milliseconds() + 20000ULL;
    while (cli_project_commands_waits() && (clock_milliseconds() < until))
    {
        (void)cli_project_commands_step();
        EMBED_CALL(query_milliseconds_internal.pause, QueryMillisecondsCtx, .milliseconds = 1u);
    }
}

void test_a_worker_makes_a_repository_and_a_step_tells_the_end(void)
{
    char git[PATH_MAX_LEN];
    TEST_ASSERT_EQUAL_INT(1, ran("create-repository", "one", EMBED_NULL));
    TEST_ASSERT_TRUE(cli_project_commands_waits());
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    repository_waited();
    TEST_ASSERT_TRUE(holds(s_notice, "one"));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "one/.git", .joined = git);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git));
    // a folder that has a repository gives why at the end
    s_notice[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("create-repository", "one", EMBED_NULL));
    repository_waited();
    TEST_ASSERT_NOT_EQUAL(0, s_notice[0]);
    // two in a row are both made
    TEST_ASSERT_EQUAL_INT(1, ran("create-repository", "two", EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(1, ran("create-repository", "three", EMBED_NULL));
    repository_waited();
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "two/.git", .joined = git);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_tree, .relative = "three/.git", .joined = git);
    TEST_ASSERT_TRUE(EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git));
}

// ---- the clone and the picker ----

// the clone or the picker that ended taken at a step of the view
static int ends_stepped(void)
{
    return cli_project_commands_step();
}

void test_a_clone_runs_on_its_thread_and_its_end_opens_the_repository_in_a_window_of_its_own(void)
{
    cli_project_commands_begin(woken_given);
    TEST_ASSERT_TRUE(project_clone_open("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_calls, "woken"));
    TEST_ASSERT_TRUE(holds(s_notice, "repo"));
    // one clone at a time, until the step takes its end
    TEST_ASSERT_FALSE(project_clone_open("https://host/other.git"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("git.clone-running"), s_notice);
    s_calls[0] = '\0';
    (void)ends_stepped();
    TEST_ASSERT_TRUE(holds(s_calls, " ORIOR_ROOT="));
    TEST_ASSERT_TRUE(holds(s_calls, "repo"));
    // no other thread ended
    s_calls[0] = '\0';
    (void)ends_stepped();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_clone_that_fails_says_why_at_its_end_and_one_made_before_opens_at_once(void)
{
    s_clones = 0;
    s_git_why = "no such repository";
    TEST_ASSERT_TRUE(project_clone_open("https://host/repo.git"));
    (void)ends_stepped();
    TEST_ASSERT_TRUE(holds(s_notice, "no such repository"));
    // the folder holds a repository already: it opens with no clone
    char git[PATH_MAX_LEN];
    cli_unity_folder("build/project_tree/repo/.git", git);
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(project_clone_open("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_calls, " ORIOR_ROOT="));
}

void test_a_clone_with_no_folder_an_address_past_its_room_or_no_thread_says_so(void)
{
    s_parent_refused = 1;
    s_git_why = "no home";
    TEST_ASSERT_FALSE(project_clone_open("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_notice, "no home"));
    s_parent_refused = 0;
    s_folder_refused = 1;
    s_git_why = "";
    s_notice[0] = '\0';
    TEST_ASSERT_FALSE(project_clone_open("https://host/repo.git"));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_folder_refused = 0;
    static char s_url[PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_url, .val = 'u', .bytes = EMBED_SIZEOF(s_url) - 1u});
    TEST_ASSERT_FALSE(project_clone_open(s_url));
    TEST_ASSERT_EQUAL_STRING(command_line_message("git.url-too-long"), s_notice);
    s_threads_start = 0;
    TEST_ASSERT_FALSE(project_clone_open("https://host/repo.git"));
    TEST_ASSERT_EQUAL_STRING(command_line_message("git.clone-not-started"), s_notice);
    // a folder whose .git passes a path's room clones all the same
    s_threads_start = 1;
    s_long_target = 1;
    TEST_ASSERT_TRUE(project_clone_open("https://host/repo.git"));
    (void)ends_stepped();
}

void test_a_picker_runs_on_its_thread_and_its_end_runs_its_command_on_the_path_chosen(void)
{
    s_picked = "/chosen";
    TEST_ASSERT_EQUAL_INT(1, ran("open-folder", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_INT(0, ran("open-folder", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("window-runs.system-s-picker-open"), s_notice);
    TEST_ASSERT_TRUE(ends_stepped());
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/chosen ORIOR_WORKSPACE ORIOR_FILE", s_calls);
    TEST_ASSERT_EQUAL_INT(1, ran("open-file", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_TRUE(ends_stepped());
    file_waits("/chosen");
    // a picker that the reader closes runs nothing
    s_picked = EMBED_NULL;
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, ran("open-folder", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_FALSE(ends_stepped());
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_threads_start = 0;
    TEST_ASSERT_EQUAL_INT(0, ran("open-folder", EMBED_NULL, EMBED_NULL));
    TEST_ASSERT_EQUAL_STRING(command_line_message("dialog.picker-failed"), s_notice);
}
