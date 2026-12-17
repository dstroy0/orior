// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_window_runs.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/gui/src/window_runs.c
//
// The window of the case is zeros, and no part of it draws. Its settings, panes, tools and questions are stand-ins
// that record what the source asked of them. So are the notices, the view on display, the tree's top and a file's
// language. The machine's processes, the debug sessions, the start of a session and the Debug pane's own commands are
// the case's too. The start records what the window asked for, and starts no debugger. The breakpoints, the JSON, the
// menus and the view switches are the tree's own, in a tree of the case
#include "ui/cli/src/command_line/command_line.h"
#include "ui/cli/src/debug/debug.h"
#include "ui/cli/src/debug/debug_pane.h"
#include "ui/cli/src/editor/view.h"
#include "ui/cli/src/messages/messages.h"
#include "ui/cli/src/plugins/plugins.h"
#include "ui/gui/src/window_internal.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// ---- the stand-ins ----

// what the parts did, each a word after a space
static char s_calls[2048];

static void called(const char *word)
{
    VerbaLinea line = {s_calls, sizeof(s_calls), CLI_UNITY_LENGTH(s_calls)};
    mmgr_line_ch(&line, ' ');
    mmgr_line_put(&line, word);
    (void)mmgr_line_finish(&line);
}

// whether `text` holds `part`
static int holds(const char *text, const char *part)
{
    return cellul.has(
        &(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES, .other = part, .other_cap = CLI_POOL_BYTES});
}

// a setting saved, as `key=value`
static void setting_save_given(const GuiWindowCtx *args)
{
    char word[128];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, args->key);
    mmgr_line_ch(&line, '=');
    mmgr_line_put(&line, args->value);
    (void)mmgr_line_finish(&line);
    called(word);
}

static void pane_read_event_given(const GuiWindowCtx *args)
{
    (void)args;
    called("pane-event");
}

static void autohide_given(const GuiWindowCtx *args)
{
    called(args->on ? "autohide-on" : "autohide-off");
}

// a tool turned, by its name; whether the tool shows; and the words that a command asks for, with the answer
static int s_tool_shown;
static int s_asked;

static void tool_toggle_given(const GuiWindowCtx *args)
{
    char word[64];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "toggle-");
    mmgr_line_put(&line, g_gui_tools[args->at].name);
    (void)mmgr_line_finish(&line);
    called(word);
}

static int tool_shown_given(const GuiWindowCtx *args)
{
    (void)args;
    return s_tool_shown;
}

static int words_ask_given(const GuiWindowCtx *args)
{
    char word[64];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "ask-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
    return s_asked;
}

static void menus_positioned_given(const GuiWindowCtx *args)
{
    (void)args;
    called("menus");
}

// the last notice's text
static char s_notice[CLI_ERR_MSG_MAX_LEN];

static void notice_given(const CliNoticesCfg *args)
{
    VerbaLinea line = {s_notice, sizeof(s_notice), 0ULL};
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
}

// the view on display, -1 for none, its file, and whether the file's path reads
static int s_displayed;
static const char *s_displayed_path;
static int s_path_reads;

static int view_displayed_given(void)
{
    return s_displayed;
}

static int view_path_at_given(const CliViewAtCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_displayed_path, .cap = CLI_PATH_MAX_LEN});
    return s_path_reads;
}

// the tree's top, NULL for none
static const char *s_root;

static const char *root_given(void)
{
    return s_root;
}

// whether the `length` bytes at `path` end with `end`
static int same_end(const char *path, unsigned long long length, const char *end)
{
    const unsigned long long size = CLI_UNITY_LENGTH(end);
    return cellul.eq(
        &(CatenaFinitaCfg){.src = path + length - size, .cap = size + 1u, .other = end, .other_cap = size + 1u});
}

// a file's language by the end of its name: .py is Python and .c is C, and any other has none
static int language_given(const CliPluginsLanguagesPathCfg *args)
{
    const unsigned long long length = CLI_UNITY_LENGTH(args->path);
    const char *const language = ((length > 3u) && same_end(args->path, length, ".py"))  ? "python"
                                 : ((length > 2u) && same_end(args->path, length, ".c")) ? "c"
                                                                                         : NULL;
    if (language != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id_out, .src = language, .cap = CLI_NAME_MAX_LEN});
    }
    return language != NULL;
}

// the machine's processes and the debug sessions as the case lists them, in the JSON that the CLI writes
static const char *s_processes;
static const char *s_sessions;

static void processes_given(const CliDebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_processes);
}

static void sessions_given(const CliDebugOutErrMsgIdStepCfg *args)
{
    mmgr_line_put(args->out, s_sessions);
}

// The start of a session: the members of the start that it got, and whether it starts. A start that does not start
// gives why where the case names one. One that starts writes its record, `{"id":` and the session's number
static char s_start_type[32];
static char s_start_language[CLI_NAME_MAX_LEN];
static char s_start_parent[32];
static char s_start_host[64];
static char s_start_port[32];
static char s_start_remote[64];
static int s_starts;
static const char *s_start_why;
static const char *s_started;

// the member `name` of the object `object` of `json`, as text into `out`, empty where there is none
static void member_text(const CliJson *json, unsigned int object, const char *name, char *out, unsigned long long size)
{
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    unsigned long long length = 0ULL;
    const char *text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                                  .node = member, .length_pointer = &length);
    if ((text == NULL) && (member != CLI_JSON_NONE))
    {
        // a number reads as its text
        text = json->text + json->node[member].text;
        length = cellul.span(&(CatenaFinitaCfg){.src = text, .cap = 32ULL, .other = "0123456789"});
    }
    VerbaLinea line = {out, size, 0ULL};
    mmgr_line_put_n(&line, (text != NULL) ? text : "", (text != NULL) ? length : 0ULL);
    (void)mmgr_line_finish(&line);
}

static int start_given(const CliDebugRootCfg *args)
{
    member_text(args->json, args->start, "type", s_start_type, sizeof(s_start_type));
    member_text(args->json, args->start, "language", s_start_language, sizeof(s_start_language));
    member_text(args->json, args->start, "parent", s_start_parent, sizeof(s_start_parent));
    member_text(args->json, args->start, "host", s_start_host, sizeof(s_start_host));
    member_text(args->json, args->start, "port", s_start_port, sizeof(s_start_port));
    member_text(args->json, args->start, "remote", s_start_remote, sizeof(s_start_remote));
    called("start");
    if (!s_starts)
    {
        mmgr_line_put(args->err_msg, s_start_why);
        return 0;
    }
    mmgr_line_put(args->out, s_started);
    return 1;
}

// the Debug pane's own commands: the tree's own names and least words, and a run that the case records
static int s_command_runs;

static int command_is_given(const CliDebugPaneCommandCfg *args)
{
    return cli_debug_pane_commands.command_is(args);
}

static unsigned int least_given(const CliDebugPaneCommandCfg *args)
{
    return cli_debug_pane_commands.least(args);
}

static int command_given(const CliDebugPaneCommandCfg *args)
{
    called((args->path != NULL) ? "command-at-file" : "command");
    return s_command_runs;
}

static void options_given(const CliDebugPaneCommandCfg *args)
{
    cli_debug_pane_commands.options(args);
}

static CliDebugSink sink_given(const CliDebugPaneViewCfg *args)
{
    return cli_debug_pane_view.sink(args);
}

static void view_set_given(const CliDebugPaneViewCfg *args)
{
    (void)args;
    called("pane-view");
}

// The marked files of the case, nine at most, and whether a mark refuses, with why where the case names one
static char s_marked[9][64];
static unsigned int s_marks;
static int s_mark_refused;
static const char *s_mark_why;

static int marks_toggle_given(const CliMarksCfg *args)
{
    if (s_mark_refused)
    {
        mmgr_line_put(args->err_msg, s_mark_why);
        return -1;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_marked[s_marks], .src = args->path, .cap = sizeof(s_marked[0])});
    s_marks += 1u;
    return 1;
}

static int marks_let_go_given(const CliMarksCfg *args)
{
    (void)args;
    called("let-go");
    return 1;
}

static int marks_up_given(const CliMarksCfg *args)
{
    (void)args;
    called("up");
    return 1;
}

static int marks_at_given(const CliMarksCfg *args)
{
    if (args->at >= s_marks)
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_marked[args->at], .cap = CLI_PATH_MAX_LEN});
    return 1;
}

static unsigned int marks_count_given(void)
{
    return s_marks;
}

// the key of the view on display, NULL for none, and a file opened in a tab
static const char *s_displayed_key;

static const char *displayed_key_given(const GuiWindowCtx *args)
{
    (void)args;
    return s_displayed_key;
}

static void file_open_given(const GuiWindowCtx *args)
{
    char word[CLI_PATH_MAX_LEN + 8u];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "open-");
    mmgr_line_put(&line, args->name);
    (void)mmgr_line_finish(&line);
    called(word);
}

// The print's form: the path it got, "(none)" for none. Whether its print works, with why where it does not
static char s_print_path[CLI_PATH_MAX_LEN];
static int s_prints;
static const char *s_print_why;

static void printform_set_given(const GuiPrintformCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = s_print_path, .src = (args->path != NULL) ? args->path : "(none)", .cap = sizeof(s_print_path)});
}

static int printform_print_given(const GuiPrintformCfg *args)
{
    mmgr_line_put(args->err_msg, s_prints ? "" : s_print_why);
    return s_prints;
}

static void work_open_given(const GuiWorkCfg *args)
{
    (void)args;
    called("print-form");
}

// Git's line history of a file: whether it reads, with why where it does not. A document's text is one line
static int s_history_reads;
static const char *s_history_why;

static int line_history_given(const CliGitLengthCfg *args)
{
    if (!s_history_reads)
    {
        mmgr_line_put(args->err_msg, s_history_why);
    }
    return s_history_reads;
}

static void text_release_given(const CliGitTextCfg *args)
{
    (void)args;
    called("release");
}

static int text_each_given(const CliDocumentKeyCfg *args)
{
    args->each(&(CliEachTextLengthCfg){.text = "one\n", .length = 4ULL, .context = args->context});
    return 1;
}

// the formatter's language of a file, NULL for none, and its width, 0 for none
static const char *s_format_language;
static unsigned int s_format_width;

static int language_get_given(const CliFormatCfg *args)
{
    if (s_format_language != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->id, .src = s_format_language, .cap = CLI_NAME_MAX_LEN});
    }
    return s_format_language != NULL;
}

static int width_given(const CliFormatPathLanguageCfg *args)
{
    *args->width = s_format_width;
    return s_format_width != 0u;
}

// A mount of a file or a folder beside the tree: whether it refuses, with why where the case names one. A mount that
// works takes the name m1
static int s_mount_refused;
static const char *s_mount_why;

static int mount_given(const CliPathErrMsgNameCtx *args)
{
    if (s_mount_refused)
    {
        mmgr_line_put(args->err_msg, s_mount_why);
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->name_out, .src = "m1", .cap = CLI_NAME_MAX_LEN});
    return 1;
}

// This program's own path, known or not; the folder that the reader picks, NULL for none
static int s_program_known;
static const char *s_picked;

static int program_own_given(const CliPathCapacityCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "/bin/tab", .cap = args->capacity_bytes});
    return s_program_known;
}

static int file_pick_given(const CliPathCapacityCtx *args)
{
    if (s_picked != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = s_picked, .cap = args->capacity_bytes});
    }
    return s_picked != NULL;
}

// A start of this program again: whether it starts, with why where it does not. Its settings go into the record, a
// word each as `name=value`. A setting with no value, which the start takes out, goes in as its name alone
static int s_spawns;
static const char *s_spawn_why;

static int spawn_given(const CliWordsErrMsgCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        char word[CLI_PATH_MAX_LEN + 32u];
        VerbaLinea line = {word, sizeof(word), 0ULL};
        mmgr_line_put(&line, args->settings[at].name);
        if (args->settings[at].value != NULL)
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
static char s_parent[CLI_PATH_MAX_LEN];

static int opened_parent_given(const CliGitErrMsgFolderCfg *args)
{
    if (s_parent_refused)
    {
        mmgr_line_put(args->err_msg, s_git_why);
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->folder, .src = s_parent, .cap = CLI_PATH_MAX_LEN});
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
        memor.set(&(MemoriaCfg){.dst = args->folder, .val = 'r', .bytes = CLI_PATH_MAX_LEN - 3u});
        args->folder[CLI_PATH_MAX_LEN - 3u] = '\0';
        return 1;
    }
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->parent, .relative = "repo", .joined = args->folder);
    return 1;
}

static int clone_given(const CliGitErrMsgCfg *args)
{
    args->progress_line(&(CliEachLineEndedCfg){.context = args->context, .line = "Cloning", .ended = 1});
    if (!s_clones)
    {
        mmgr_line_put(args->err_msg, s_git_why);
    }
    return s_clones;
}

// a thread's start: it runs the thread's call at once, or refuses
static int s_threads_start;

static int thread_start_given(const CliThreadCtx *args)
{
    if (s_threads_start)
    {
        args->thread->run(args->thread->context);
    }
    return s_threads_start;
}

static int file_run_given(const GuiWindowCtx *args)
{
    char word[CLI_PATH_MAX_LEN + 16u];
    VerbaLinea line = {word, sizeof(word), 0ULL};
    mmgr_line_put(&line, "file-run-");
    mmgr_line_put(&line, args->name);
    mmgr_line_ch(&line, '-');
    mmgr_line_put(&line, args->words[0]);
    (void)mmgr_line_finish(&line);
    called(word);
    return 1;
}

// The trust of the tree: whether the reader answered, and what. The dialog opens where the case says, and records
// its body. The store of an answer refuses where the case says, with why
static int s_answered;
static int s_trusted;
static int s_dialog_opens;
static char s_dialog_body[GUI_DIALOG_BODY];
static unsigned int s_dialog_owner;
static int s_answer_refused;

static int trust_answer_given(const CliTrustTreeCfg *args)
{
    *args->trusted = s_trusted;
    return s_answered;
}

static int dialog_ask_given(const GuiWindowDialogAskCfg *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_dialog_body, .src = args->body, .cap = sizeof(s_dialog_body)});
    s_dialog_owner = args->owner;
    called("dialog");
    return s_dialog_opens;
}

static int answer_set_given(const CliTrustFolderCfg *args)
{
    if (s_answer_refused)
    {
        mmgr_line_put(args->err_msg, "read-only store");
        return 0;
    }
    called(args->trusted_value ? "trusted" : "untrusted");
    return 1;
}

// a script plugin's question of a right, where one waits, and the answer that it got
static int s_question_waits;
static unsigned int s_rights_answer;

static int question_given(const CliScriptsQuestionCfg *args)
{
    if (s_question_waits)
    {
        mmgr_line_put(args->title, "A plugin");
        mmgr_line_put(args->body, "wants the network");
    }
    return s_question_waits;
}

static void answered_given(const CliScriptsQuestionCfg *args)
{
    s_rights_answer = args->answer;
    called("answered");
}

// The Run pane's runs: whether Select all finds lines, and the rows of the run on display. Then a job that the id
// chooses, and a job's start and stop. A copy goes to the case's clipboard
static int s_select_finds;
static int s_selected;
static unsigned int s_rows;
static int s_job_chosen;
// the id of the job chosen now, and whether the last choose kept the chosen job and its form
static const char *s_chosen_id;
static int s_chosen_stays;
static char s_clipboard[64];

static void select_all_given(void)
{
    s_selected = s_select_finds;
}

static int selected_given(void)
{
    return s_selected;
}

static unsigned int rows_given(const CliJobRunsRowCfg *args)
{
    (void)args;
    return s_rows;
}

// a row of the run that gives no line, ~0 for none
static unsigned int s_row_lineless;

static int line_given(const CliJobRunsRowCfg *args)
{
    if ((args->row_at >= s_rows) || (args->row_at == s_row_lineless))
    {
        return 0;
    }
    *args->line_out = (CliJobRunLine){.text = "out", .length = 3ULL};
    return 1;
}

static int choose_given(const CliJobRunsRowCfg *args)
{
    s_chosen_stays = args->chosen_stays;
    if (s_job_chosen)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->path_out, .src = "jobs/build.json", .cap = CLI_PATH_MAX_LEN});
    }
    return s_job_chosen;
}

static int job_start_given(const CliJobRunsRunCfg *args)
{
    (void)args;
    called("job-start");
    return 1;
}

static int job_stop_given(const CliJobRunsRunCfg *args)
{
    (void)args;
    called("job-stop");
    return 1;
}

static const char *job_chosen_given(const CliJobRunsRunCfg *args)
{
    (void)args;
    return s_chosen_id;
}

static int clipboard_write_given(const CliSizeTextCtx *args)
{
    VerbaLinea line = {s_clipboard, sizeof(s_clipboard), 0ULL};
    mmgr_line_put_n(&line, args->text, args->size);
    (void)mmgr_line_finish(&line);
    return 1;
}

static void clipboard_put_given(const GuiWindowCtx *args)
{
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_clipboard, .src = args->name, .cap = sizeof(s_clipboard)});
}

static void save_all_given(void *context)
{
    (void)context;
    called("save-all");
}

static void woken_given(void)
{
    called("woken");
}

// the workspace file that ORIOR_WORKSPACE names, NULL where the environment has no such name
static const char *s_workspace;

static int environment_read_given(const QueryNameValueCtx *args)
{
    if (s_workspace != NULL)
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = args->value_out, .src = s_workspace, .cap = args->capacity});
    }
    return s_workspace != NULL;
}

// the guard of the pool as the tree gives it, read before the test's guard takes its name
static const MinimumSecurityGuard *pool_guard(void)
{
    return g_platform_guard;
}

// The test's guard: the pool's, which refuses each temporary cell of `s_refused_size` bytes, 0 for none
static MinimumSecurityGuard s_guard;
static const MinimumSecurityGuard *const s_test_guard = &s_guard;
static size_t s_refused_size;

// a cell of `s_filled_after` bytes given, after which the owner's pool fills, so that the next cell finds no room
static size_t s_filled_after;

static void *temporary_refused(size_t size, const CellOwner *owner)
{
    void *const cell =
        ((s_refused_size != 0u) && (size == s_refused_size)) ? NULL : pool_guard()->temporary_buf_alloc(size, owner);
    if ((cell != NULL) && (s_filled_after != 0u) && (size == s_filled_after))
    {
        s_filled_after = 0u;
        cli_unity_pool_filled(owner);
    }
    return cell;
}

// whether the guard refuses each persistent cell
static int s_persistent_refused;

static void *persistent_refused(size_t size, const CellOwner *owner)
{
    return s_persistent_refused ? NULL : pool_guard()->persistent_buf_alloc(size, owner);
}

static const CliMarksNs s_test_marks = {
    .toggle = marks_toggle_given, .let_go = marks_let_go_given, .up = marks_up_given, .at = marks_at_given};
static const GuiWorkNs s_test_work = {.open = work_open_given};
static const CliGitTextNs s_test_git_text = {.text_release = text_release_given};
static const CliGitLengthNs s_test_git_length = {.line_history = line_history_given};
static const CliDocumentKeyNs s_test_document_key = {.text_each = text_each_given};
static const CliFormatNs s_test_format = {.language_get = language_get_given};
static const CliFormatPathLanguageNs s_test_format_width = {.width = width_given};
static const CliPathErrMsgNameNs s_test_mount = {.mount = mount_given};
static const CliPathCapacityNs s_test_program = {.program_own = program_own_given, .file_pick = file_pick_given};
static const CliWordsErrMsgNs s_test_spawn = {.spawn = spawn_given};
static const QueryNameValueNs s_test_environment = {.environment_read = environment_read_given};
static const CliGitErrMsgNs s_test_git = {.clone = clone_given};
static const CliGitErrMsgFolderNs s_test_git_folder = {.opened_parent = opened_parent_given,
                                                       .clone_folder = clone_folder_given};
static const CliThreadNs s_test_thread = {.thread_start = thread_start_given};
static const GuiWindowDialogAskNs s_test_dialog = {.ask = dialog_ask_given};
static const CliTrustFolderNs s_test_trust = {.answer_set = answer_set_given};
static const CliScriptsQuestionNs s_test_question = {.question = question_given, .answered = answered_given};
static const CliJobRunsRowNs s_test_rows = {.rows = rows_given, .line = line_given, .choose = choose_given};
static const CliJobRunsRunNs s_test_runs = {
    .start = job_start_given, .stop = job_stop_given, .chosen = job_chosen_given};
static const CliDebugRootNs s_test_debug_root = {.start = start_given};
static const CliDebugPaneCommandNs s_test_pane_commands = {
    .command_is = command_is_given, .least = least_given, .command = command_given, .options = options_given};
static const CliDebugPaneViewNs s_test_pane_view = {.sink = sink_given, .view_set = view_set_given};
static const CliPluginsLanguagesPathNs s_test_languages = {.language_for = language_given};

// the source compiled here, with the case's window parts, notices, view, tree, languages, debugger and guard
#define g_platform_guard s_test_guard
#define window_setting_save setting_save_given
#define window_pane_read_event pane_read_event_given
#define window_autohide autohide_given
#define window_tool_toggle tool_toggle_given
#define window_tool_shown tool_shown_given
#define window_words_ask words_ask_given
#define window_menus_positioned menus_positioned_given
#define cli_notice_post notice_given
#define cli_view_displayed view_displayed_given
#define cli_view_path_at view_path_at_given
#define cli_command_line_root root_given
#define cli_plugins_languages_path s_test_languages
#define cli_debug_processes processes_given
#define cli_debug_sessions sessions_given
#define cli_debug_root s_test_debug_root
#define cli_debug_pane_commands s_test_pane_commands
#define cli_debug_pane_view s_test_pane_view
#define cli_marks s_test_marks
#define cli_marks_count marks_count_given
#define window_displayed_key displayed_key_given
#define window_file_open file_open_given
#define gui_printform_set printform_set_given
#define gui_printform_print printform_print_given
#define gui_work s_test_work
#define cli_git_text s_test_git_text
#define cli_git_length s_test_git_length
#define cli_document_key s_test_document_key
#define cli_format_table s_test_format
#define cli_format_path_language s_test_format_width
#define cli_path_err_msg_name_internal s_test_mount
#define cli_path_capacity_internal s_test_program
#define cli_words_err_msg_internal s_test_spawn
#define query_name_value_internal s_test_environment
#define cli_git_err_msg s_test_git
#define cli_git_err_msg_folder s_test_git_folder
#define cli_thread_internal s_test_thread
#define window_file_run file_run_given
#define cli_trust_answer trust_answer_given
#define gui_window_dialog_asking s_test_dialog
#define cli_trust_folder s_test_trust
#define cli_scripts_question_table s_test_question
#define cli_job_runs_select_all select_all_given
#define cli_job_runs_selected selected_given
#define cli_job_runs_row s_test_rows
#define cli_job_runs_run s_test_runs
#define cli_clipboard_text_write clipboard_write_given
#define window_clipboard_put clipboard_put_given
#define window_save_all save_all_given
#include "ui/gui/src/window_runs.c"
#undef g_platform_guard
#undef window_setting_save
#undef window_pane_read_event
#undef window_autohide
#undef window_tool_toggle
#undef window_tool_shown
#undef window_words_ask
#undef window_menus_positioned
#undef cli_notice_post
#undef cli_view_displayed
#undef cli_view_path_at
#undef cli_command_line_root
#undef cli_plugins_languages_path
#undef cli_debug_processes
#undef cli_debug_sessions
#undef cli_debug_root
#undef cli_debug_pane_commands
#undef cli_debug_pane_view
#undef cli_marks
#undef cli_marks_count
#undef window_displayed_key
#undef window_file_open
#undef gui_printform_set
#undef gui_printform_print
#undef gui_work
#undef cli_git_text
#undef cli_git_length
#undef cli_document_key
#undef cli_format_table
#undef cli_format_path_language
#undef cli_path_err_msg_name_internal
#undef cli_path_capacity_internal
#undef cli_words_err_msg_internal
#undef query_name_value_internal
#undef cli_git_err_msg
#undef cli_git_err_msg_folder
#undef cli_thread_internal
#undef window_file_run
#undef cli_trust_answer
#undef gui_window_dialog_asking
#undef cli_trust_folder
#undef cli_scripts_question_table
#undef cli_job_runs_select_all
#undef cli_job_runs_selected
#undef cli_job_runs_row
#undef cli_job_runs_run
#undef cli_clipboard_text_write
#undef window_clipboard_put
#undef window_save_all

// ---- the fixture ----

static GuiWindow s_window;
static CliViewFrame s_frame;
static char s_tree[CLI_PATH_MAX_LEN];

void setUp(void)
{
    cli_unity_begun();
    s_guard = *pool_guard();
    s_guard.temporary_buf_alloc = temporary_refused;
    s_guard.persistent_buf_alloc = persistent_refused;
    s_refused_size = 0u;
    s_filled_after = 0u;
    s_persistent_refused = 0;
    s_marks = 0u;
    s_mark_refused = 0;
    s_mark_why = "";
    s_displayed_key = NULL;
    s_print_path[0] = '\0';
    s_prints = 1;
    s_print_why = "";
    s_history_reads = 1;
    s_history_why = "";
    s_format_language = NULL;
    s_format_width = 0u;
    s_mount_refused = 0;
    s_mount_why = "";
    s_program_known = 1;
    s_picked = NULL;
    s_spawns = 1;
    s_spawn_why = "";
    s_workspace = NULL;
    s_parent_refused = 0;
    s_folder_refused = 0;
    s_long_target = 0;
    s_clones = 1;
    s_git_why = "";
    s_threads_start = 1;
    s_answered = 0;
    s_trusted = 0;
    s_dialog_opens = 1;
    s_dialog_body[0] = '\0';
    s_dialog_owner = 99u;
    s_answer_refused = 0;
    s_question_waits = 1;
    s_rights_answer = 99u;
    s_select_finds = 1;
    s_selected = 0;
    s_rows = 0u;
    s_row_lineless = ~0u;
    s_job_chosen = 1;
    s_chosen_id = "";
    s_chosen_stays = 0;
    s_clipboard[0] = '\0';
    g_window_woken = NULL;
    memor.set(&(MemoriaCfg){.dst = &s_window, .val = 0, .bytes = sizeof(s_window)});
    memor.set(&(MemoriaCfg){.dst = &s_frame, .val = 0, .bytes = sizeof(s_frame)});
    // a case that stopped early leaves the end of its clone or picker on the ring, and its mark that one is out
    window_runs_ended_step(&(GuiWindowCtx){.window = &s_window});
    s_clone.out = 0;
    s_pick.out = 0;
    s_window.pending = 0;
    s_calls[0] = '\0';
    s_notice[0] = '\0';
    s_tool_shown = 0;
    s_asked = 1;
    s_displayed = -1;
    s_displayed_path = "a.c";
    s_path_reads = 1;
    cli_unity_folder("window_runs_tree", s_tree);
    s_root = s_tree;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_parent, .src = s_tree, .cap = sizeof(s_parent)});
    s_processes = "[]";
    s_sessions = "[]";
    s_start_type[0] = '\0';
    s_start_language[0] = '\0';
    s_start_parent[0] = '\0';
    s_start_host[0] = '\0';
    s_start_port[0] = '\0';
    s_start_remote[0] = '\0';
    // no bookmark stays from an earlier case, and a list with no tree saves nothing
    EMBED_CALL(cli_bookmarks.begin, CliBookmarksCfg, .root = NULL);
    s_starts = 0;
    s_start_why = "";
    s_started = "";
    s_command_runs = 1;
    s_window_debug_mixed = 0ULL;
    // no breakpoint stays from an earlier case
    cli_unity_file(s_tree, "none.json", "{}");
    char why[CLI_ERR_MSG_MAX_LEN];
    TEST_ASSERT_TRUE_MESSAGE(
        EMBED_CALL(window_breakpoints_filed, GuiWindowCtx, .name = "none.json", .on = 0, .value_out = why), why);
}

void tearDown(void)
{
}

// the command `name` of the View menu with `count` words at `words`: what the call returns
static int view_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_view_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the breakpoint command `name` with `count` words at `words`: what the call returns
static int breakpoint_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_breakpoint_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the Run menu's or the Debug pane's command `name` with `count` words at `words`: what the call returns
static int debug_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_debug_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

// the view on display as the file `path`, its cursor on the line `line` from 0
static void displayed(const char *path, unsigned long long line)
{
    s_displayed = 0;
    s_displayed_path = path;
    s_frame.cursor.line = line;
    s_window.editor.frame = &s_frame;
}

// ---- the View menu ----

void test_a_tool_is_found_by_its_name_and_a_switch_turns_or_takes_its_word(void)
{
    // the tool's place in the list, wherever a tool put before it moves it
    const unsigned int debug = window_tool_named(&(GuiWindowCtx){.name = "debug"});
    TEST_ASSERT_TRUE(debug < g_gui_tools_count);
    TEST_ASSERT_EQUAL_STRING("debug", g_gui_tools[debug].name);
    TEST_ASSERT_EQUAL_UINT(g_gui_tools_count, window_tool_named(&(GuiWindowCtx){.name = "nowhere"}));
    const char *const on[1] = {"on"};
    const char *const off[1] = {"off"};
    TEST_ASSERT_TRUE(window_switch_next(&(GuiWindowCtx){.words = on, .count = 1u, .on = 1}));
    TEST_ASSERT_FALSE(window_switch_next(&(GuiWindowCtx){.words = off, .count = 1u, .on = 0}));
    TEST_ASSERT_TRUE(window_switch_next(&(GuiWindowCtx){.words = NULL, .count = 0u, .on = 0}));
    TEST_ASSERT_FALSE(window_switch_next(&(GuiWindowCtx){.words = NULL, .count = 0u, .on = 1}));
    TEST_ASSERT_TRUE(window_view_is(&(GuiWindowCtx){.name = "bracket-pairs"}));
    TEST_ASSERT_FALSE(window_view_is(&(GuiWindowCtx){.name = "debug"}));
}

void test_each_switch_of_the_view_menu_turns_and_goes_into_its_setting(void)
{
    static const char *const s_switches[9] = {"sticky-scroll", "smooth-scroll", "render-whitespace",
                                              "rulers",        "bracket-pairs", "past-ends",
                                              "flick-scroll",  "focus-follows", "auto-collapse"};
    const char *const on[1] = {"on"};
    const char *const off[1] = {"off"};
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        s_calls[0] = '\0';
        TEST_ASSERT_TRUE_MESSAGE(view_ran(s_switches[at], on, 1u), s_switches[at]);
        TEST_ASSERT_TRUE_MESSAGE(holds(s_calls, "=true"), s_switches[at]);
        s_calls[0] = '\0';
        TEST_ASSERT_TRUE_MESSAGE(view_ran(s_switches[at], off, 1u), s_switches[at]);
        TEST_ASSERT_TRUE_MESSAGE(holds(s_calls, "=false"), s_switches[at]);
    }
    // the view reads its switch again, and the bracket pairs read their colors again
    TEST_ASSERT_TRUE(holds(s_calls, "autohide-off"));
    TEST_ASSERT_FALSE(cli_view_sticky());
    TEST_ASSERT_FALSE(cli_view_past_ends());
    s_window.flick_down = 4.0;
    TEST_ASSERT_TRUE(view_ran("flick-scroll", on, 1u));
    TEST_ASSERT_TRUE(s_window.flick_down == 4.0);
    TEST_ASSERT_TRUE(view_ran("flick-scroll", off, 1u));
    TEST_ASSERT_TRUE(s_window.flick_down == 0.0);
}

void test_a_pane_opens_shows_or_hides_its_tool_and_a_tool_view_turns_it(void)
{
    // no tool named: the window asks for the words. A tool that the window has not, or a menu, is no tool window
    TEST_ASSERT_TRUE(view_ran("pane-open", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-pane-open", s_calls);
    const char *const nowhere[1] = {"nowhere"};
    TEST_ASSERT_FALSE(view_ran("pane-open", nowhere, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("view.tool-window-needed"), s_notice);
    const char *const more[1] = {"more"};
    TEST_ASSERT_FALSE(view_ran("pane-show", more, 1u));
    // Open a Pane shows a tool that does not show, and leaves one that does
    s_calls[0] = '\0';
    const char *const debug[1] = {"debug"};
    TEST_ASSERT_TRUE(view_ran("pane-open", debug, 1u));
    TEST_ASSERT_EQUAL_STRING(" toggle-debug", s_calls);
    s_tool_shown = 1;
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(view_ran("pane-open", debug, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // Show or Hide a Pane turns it as its second word says
    const char *const hide[2] = {"debug", "off"};
    TEST_ASSERT_TRUE(view_ran("pane-show", hide, 2u));
    TEST_ASSERT_EQUAL_STRING(" toggle-debug", s_calls);
    // a tool view turns its tool, and a view of no tool is no command
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(view_ran("terminal-view", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" toggle-terminal", s_calls);
    TEST_ASSERT_FALSE(view_ran("nowhere-view", NULL, 0u));
}

// ---- window_path_whole ----

void test_a_path_under_no_tree_is_empty_and_a_whole_one_stays(void)
{
    char path[CLI_PATH_MAX_LEN];
    s_root = NULL;
    EMBED_CALL(window_path_whole, GuiWindowCtx, .name = "a/b.c", .value_out = path);
    TEST_ASSERT_EQUAL_STRING("", path);
    EMBED_CALL(window_path_whole, GuiWindowCtx, .name = "/a/b.c", .value_out = path);
    TEST_ASSERT_EQUAL_STRING("/a/b.c", path);
    s_root = s_tree;
}

// ---- the breakpoints ----

void test_the_place_on_display_is_its_file_and_its_cursors_line(void)
{
    char path[CLI_PATH_MAX_LEN];
    unsigned long long row = 0ULL;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    s_displayed = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    displayed("b.c", 4ULL);
    s_path_reads = 0;
    TEST_ASSERT_FALSE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    s_path_reads = 1;
    TEST_ASSERT_TRUE(
        window_displayed_place(&(GuiWindowCtx){.window_read = &s_window, .value_out = path, .row_out = &row}));
    TEST_ASSERT_EQUAL_STRING("b.c", path);
    TEST_ASSERT_EQUAL_UINT64(4ULL, row);
}

void test_a_breakpoint_turns_at_the_cursor_and_is_set_and_taken_out_at_a_files_line(void)
{
    // no file on display: nothing turns
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    displayed("a.c", 2ULL);
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(s_window.pending);
    // a line from 1, with a condition, a hit count and a message; a message alone; then one taken out
    const char *const edit[5] = {"b.c", "7", "x > 1", "3", "hit"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", edit, 5u));
    TEST_ASSERT_EQUAL_UINT(2u, cli_breakpoints_count());
    const char *const message[3] = {"b.c", "9", "seen"};
    TEST_ASSERT_TRUE(breakpoint_ran("add-logpoint", message, 3u));
    const char *const bare[2] = {"b.c", "11"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", bare, 2u));
    TEST_ASSERT_TRUE(breakpoint_ran("add-logpoint", bare, 2u));
    TEST_ASSERT_EQUAL_UINT(4u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(3u, cli_breakpoints_count());
    // a line that is no number, a line 0, a number with more after it, and no line: the notice says how to name one
    static const char *const s_lines[3] = {"x", "0", "4x"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_notice[0] = '\0';
        const char *const words[2] = {"b.c", s_lines[at]};
        TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", words, 2u));
        TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.type-file-path-line"), s_notice);
    }
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.type-file-path-line"), s_notice);
    TEST_ASSERT_FALSE(breakpoint_ran("nowhere", NULL, 0u));
}

void test_the_breakpoints_go_to_a_file_of_the_tree_and_come_back_from_it(void)
{
    const char *const edit[2] = {"b.c", "7"};
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-edit", edit, 2u));
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", NULL, 0u));
    const char *const saved[1] = {"saved.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", saved, 1u));
    TEST_ASSERT_TRUE(breakpoint_ran("breakpoint-remove", edit, 2u));
    TEST_ASSERT_EQUAL_UINT(0u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", saved, 1u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, cli_breakpoints_count());
}

void test_a_breakpoints_file_that_cannot_be_written_or_read_says_why(void)
{
    // a file outside the tree, and a tree with no top
    const char *const outside[1] = {"../outside.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", outside, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_root = NULL;
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.cannot-set-breakpoint"), s_notice);
    s_root = s_tree;
    // a folder where the file goes, and a write with no cell
    char folder[CLI_PATH_MAX_LEN];
    cli_unity_folder("window_runs_tree/taken.json", folder);
    const char *const taken[1] = {"taken.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", taken, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "taken.json"));
    s_refused_size = 16u;
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("export-breakpoints", NULL, 0u));
    TEST_ASSERT_TRUE(holds(s_notice, "breakpoints.json"));
    s_refused_size = 0u;
    // a file that is not there, and one that is no breakpoints' JSON
    const char *const missing[1] = {"missing.json"};
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", missing, 1u));
    TEST_ASSERT_TRUE(holds(s_notice, "missing.json"));
    cli_unity_file(s_tree, "broken.json", "{");
    const char *const broken[1] = {"broken.json"};
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(breakpoint_ran("import-breakpoints", broken, 1u));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- the debugger ----

void test_the_debug_pane_shows_once_with_its_view(void)
{
    window_debug_shown(&(GuiWindowCtx){.window = &s_window, .at = CLI_DEBUG_VIEW_CONSOLE});
    TEST_ASSERT_EQUAL_STRING(" toggle-debug pane-view", s_calls);
    // the debugger's tool is the foot's, at its place in the list
    s_window.side_menu.foot = (int)window_tool_named(&(GuiWindowCtx){.name = "debug"});
    s_calls[0] = '\0';
    window_debug_shown(&(GuiWindowCtx){.window = &s_window, .at = CLI_DEBUG_VIEW_CONSOLE});
    TEST_ASSERT_EQUAL_STRING(" pane-view", s_calls);
}

void test_a_file_debugs_in_a_session_of_its_language_and_record_and_its_c_take_python_alone(void)
{
    // no file named and none on display, a name past a path's room, and a file of no language
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-file"), s_notice);
    static char s_long[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    const char *const long_name[1] = {s_long};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", long_name, 1u));
    const char *const text[1] = {"notes.txt"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", text, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-plugin"), s_notice);
    // Record and Debug File with Its C take Python alone
    const char *const c_file[1] = {"main.c"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("record", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.record-debug-python"), s_notice);
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug-mixed", c_file, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.debug-c-python"), s_notice);
    // the file on display, and a start that refuses with why and with no why
    displayed("main.c", 0ULL);
    s_start_why = "no debugger here";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("no debugger here", s_notice);
    s_start_why = "";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("record", py, 1u));
    TEST_ASSERT_EQUAL_STRING("record", s_start_type);
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.debug-not-started"), s_notice);
}

void test_a_session_that_starts_shows_the_debug_pane_and_its_c_follows_its_process(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
    TEST_ASSERT_TRUE(holds(s_calls, "toggle-debug pane-view"));
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_window_debug_mixed);
    // the session reports no process yet: the window follows it still
    s_sessions = "[{\"id\":7},{\"id\":8,\"process\":5}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(7ULL, s_window_debug_mixed);
    // then it does, and a session of C attaches to it with the session as its parent
    s_sessions = "[{\"id\":7,\"process\":4321}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    TEST_ASSERT_EQUAL_STRING("process", s_start_type);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    TEST_ASSERT_EQUAL_STRING("7", s_start_parent);
    // with nothing to follow, the call does nothing
    s_calls[0] = '\0';
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // a record shorter than its number starts all the same
    s_started = "{}";
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_session_followed_that_ends_or_has_no_cell_goes(void)
{
    s_window_debug_mixed = 9ULL;
    s_refused_size = WINDOW_DEBUG_LISTED;
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(9ULL, s_window_debug_mixed);
    s_refused_size = 0u;
    s_sessions = "[{\"id\":3}]";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_session_with_no_cell_for_its_request_does_not_start(void)
{
    const unsigned long long request = (2ULL * WINDOW_DEBUG_OPTION_TEXTS * (CLI_NAME_MAX_LEN + 3u)) + 256ULL;
    s_refused_size = request + CLI_UNITY_LENGTH("{\"type\":\"test\",\"id\":\"t1\"}");
    const char *const test[1] = {"t1"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-memory"), s_notice);
    s_refused_size = 0u;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING("test", s_start_type);
    // no test named: the window asks for the words
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("test-debug", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-test-debug", s_calls);
}

void test_the_debug_panes_own_commands_ask_for_their_words_and_then_run_at_the_file_on_display(void)
{
    TEST_ASSERT_TRUE(window_debug_is(&(GuiWindowCtx){.name = "attach-process"}));
    TEST_ASSERT_TRUE(window_debug_is(&(GuiWindowCtx){.name = "stepping"}));
    TEST_ASSERT_FALSE(window_debug_is(&(GuiWindowCtx){.name = "nowhere"}));
    TEST_ASSERT_EQUAL_INT(0, debug_ran("nowhere", NULL, 0u));
    // too few words: asked for, and a question that does not open
    TEST_ASSERT_EQUAL_INT(1, debug_ran("view-binary-data", NULL, 0u));
    s_asked = 0;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("view-binary-data", NULL, 0u));
    // a command with its words, with no file on display and at one
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(1, debug_ran("stepping", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" command toggle-debug pane-view", s_calls);
    displayed("main.c", 3ULL);
    s_command_runs = 0;
    s_calls[0] = '\0';
    TEST_ASSERT_EQUAL_INT(2, debug_ran("open-disassembly-view", NULL, 0u));
    TEST_ASSERT_TRUE(holds(s_calls, " command-at-file"));
}

// ---- Attach to Process ----

// an attach to the process `pid`, its language the word `language` where that is not NULL
static void attached(const char *pid, const char *language)
{
    const char *const words[2] = {pid, language};
    s_start_language[0] = '\0';
    (void)debug_ran("attach-process", words, (language != NULL) ? 2u : 1u);
}

void test_an_attach_by_number_starts_python_for_a_python_program_and_c_for_any_other(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},"
                  "{\"pid\":20,\"name\":\"server\",\"command\":\"\"},"
                  "{\"pid\":30,\"name\":\"Python\",\"command\":\"\"},"
                  "{\"pid\":40,\"name\":\"py\",\"command\":\"\"}]";
    attached("10", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a program whose name does not hold python, and one whose name is shorter than python, is C
    attached("20", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("40", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    // the name's case does not count
    attached("30", NULL);
    TEST_ASSERT_EQUAL_STRING("python", s_start_language);
    // a number that no process has is C, and a language among the words wins over the program's
    attached("50", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    attached("10", "rust");
    TEST_ASSERT_EQUAL_STRING("rust", s_start_language);
}

void test_an_attach_with_no_words_lists_the_processes_in_a_menu_and_one_with_no_number_says_so(void)
{
    s_processes = "[{\"pid\":10,\"name\":\"python3.12\",\"command\":\"\"},{\"pid\":20,\"command\":\"\"}]";
    TEST_ASSERT_EQUAL_INT(1, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" menus", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_own_count());
    cli_menus_close(&(CliMenusCfg){.level = 0u});
    // no process, a list past its cell, and a number with more after it
    s_processes = "[]";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-process"), s_notice);
    s_refused_size = WINDOW_DEBUG_LISTED;
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.window-cannot-get-memory"), s_notice);
    s_refused_size = 0u;
    const char *const odd[1] = {"12x"};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", odd, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.process-id-needed"), s_notice);
    const char *const empty[1] = {""};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", empty, 1u));
}

void test_an_attach_to_a_process_with_no_name_is_c_and_a_number_past_its_room_starts_nothing(void)
{
    s_processes = "[{\"pid\":20,\"command\":\"\"}]";
    attached("20", NULL);
    TEST_ASSERT_EQUAL_STRING("c", s_start_language);
    static char s_digits[600];
    memor.set(&(MemoriaCfg){.dst = s_digits, .val = '1', .bytes = sizeof(s_digits) - 1u});
    s_calls[0] = '\0';
    attached(s_digits, NULL);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

// a text of the JSON `head`, then spaces past a list's cell
static const char *past_a_list(const char *head)
{
    static char s_past[WINDOW_DEBUG_LISTED + 16u];
    memor.set(&(MemoriaCfg){.dst = s_past, .val = ' ', .bytes = sizeof(s_past) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_past, .src = head, .bytes = CLI_UNITY_LENGTH(head)});
    return s_past;
}

void test_a_list_of_processes_or_sessions_past_its_cell_or_no_json_reads_as_none(void)
{
    s_processes = past_a_list("[");
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("debug.no-process"), s_notice);
    s_processes = "[";
    TEST_ASSERT_EQUAL_INT(2, debug_ran("attach-process", NULL, 0u));
    s_window_debug_mixed = 7ULL;
    s_sessions = past_a_list("[");
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    s_window_debug_mixed = 7ULL;
    s_sessions = "[";
    window_debug_mixed_follow(&(GuiWindowCtx){.window = &s_window});
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
}

void test_a_start_whose_text_passes_its_room_starts_nothing(void)
{
    // a file of the tree whose name quotes past the start's room, and a test whose name does
    static char s_name[1004];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = '\x01', .bytes = 1000u});
    memor.cpy(&(MemoriaCfg){.dst = s_name + 1000, .src = ".py", .bytes = 4u});
    const char *const file[1] = {s_name};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("debug", file, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
    static char s_test[CLI_NAME_MAX_LEN];
    memor.set(&(MemoriaCfg){.dst = s_test, .val = '\x01', .bytes = sizeof(s_test) - 1u});
    const char *const test[1] = {s_test};
    TEST_ASSERT_EQUAL_INT(2, debug_ran("test-debug", test, 1u));
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}

void test_a_plain_debug_that_starts_follows_no_process_and_a_call_with_no_key_records_nothing(void)
{
    s_starts = 1;
    s_started = "{\"id\":7}";
    const char *const py[1] = {"tool.py"};
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug", py, 1u));
    TEST_ASSERT_EQUAL_UINT64(0ULL, s_window_debug_mixed);
    TEST_ASSERT_TRUE(window_debug_started(&(GuiWindowCtx){.window = &s_window, .name = "tool.py", .key = NULL}));
    TEST_ASSERT_EQUAL_STRING("file", s_start_type);
    // a record of the session longer than the call reads
    static char s_record[CLI_ERR_MSG_MAX_LEN + 64u];
    memor.set(&(MemoriaCfg){.dst = s_record, .val = '9', .bytes = sizeof(s_record) - 1u});
    memor.cpy(&(MemoriaCfg){.dst = s_record, .src = "{\"id\":", .bytes = 6u});
    s_started = s_record;
    TEST_ASSERT_EQUAL_INT(1, debug_ran("debug-mixed", py, 1u));
}

void test_a_request_that_the_pool_has_no_room_to_read_starts_nothing(void)
{
    const unsigned long long options = 2ULL * WINDOW_DEBUG_OPTION_TEXTS * (CLI_NAME_MAX_LEN + 3u);
    s_filled_after = options + 256ULL + CLI_UNITY_LENGTH("{\"type\":\"test\",\"id\":\"t1\"}");
    const char *const test[1] = {"t1"};
    const int ran = debug_ran("test-debug", test, 1u);
    cli_unity_pool_emptied();
    TEST_ASSERT_EQUAL_INT(2, ran);
    TEST_ASSERT_EQUAL_STRING("", s_start_type);
}

// ---- the marks ----

// the marks' command `name` with `count` words at `words`: what the call returns
static int marks_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_marks_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

void test_a_file_is_marked_by_its_word_or_on_display_and_a_refusal_says_why(void)
{
    const char *const named[1] = {"x.c"};
    TEST_ASSERT_TRUE(marks_ran("mark-file", named, 1u));
    // no word and no file on display marks nothing; the call marks the file on display
    TEST_ASSERT_TRUE(marks_ran("tab-mark", NULL, 0u));
    TEST_ASSERT_EQUAL_UINT(1u, s_marks);
    displayed("y.c", 0ULL);
    TEST_ASSERT_TRUE(marks_ran("tab-mark", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("y.c", s_marked[1]);
    s_mark_refused = 1;
    s_mark_why = "no more marks";
    TEST_ASSERT_TRUE(marks_ran("mark-file", named, 1u));
    TEST_ASSERT_EQUAL_STRING("no more marks", s_notice);
    s_mark_why = "";
    TEST_ASSERT_TRUE(marks_ran("mark-file", named, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.cannot-mark-file"), s_notice);
}

void test_a_mark_moves_up_or_goes_and_a_marked_file_opens_by_its_place(void)
{
    const char *const named[1] = {"x.c"};
    TEST_ASSERT_TRUE(marks_ran("mark-up", named, 1u));
    TEST_ASSERT_TRUE(marks_ran("mark-let-go", named, 1u));
    TEST_ASSERT_TRUE(marks_ran("mark-up", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" up let-go", s_calls);
    TEST_ASSERT_TRUE(marks_ran("mark-file", named, 1u));
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(marks_ran("mark-1", NULL, 0u));
    TEST_ASSERT_TRUE(marks_ran("mark-9", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" open-x.c", s_calls);
    // no place 0 or 10, and a name that is no command of the marks
    TEST_ASSERT_FALSE(marks_ran("mark-0", NULL, 0u));
    TEST_ASSERT_FALSE(marks_ran("mark-10", NULL, 0u));
    TEST_ASSERT_FALSE(marks_ran("mark-a", NULL, 0u));
    TEST_ASSERT_FALSE(marks_ran("mark", NULL, 0u));
}

void test_the_marked_files_list_in_a_menu_and_none_says_so(void)
{
    TEST_ASSERT_TRUE(marks_ran("marked-files", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("marks.none"), s_notice);
    const char *const one[1] = {"x.c"};
    const char *const two[1] = {"y.c"};
    TEST_ASSERT_TRUE(marks_ran("mark-file", one, 1u));
    TEST_ASSERT_TRUE(marks_ran("mark-file", two, 1u));
    TEST_ASSERT_TRUE(marks_ran("marked-files", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" menus", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_own_count());
    cli_menus_close(&(CliMenusCfg){.level = 0u});
}

// ---- Attach to Address ----

void test_an_attach_to_an_address_starts_at_its_host_and_port_with_the_folder_of_its_tree(void)
{
    const char *const words[2] = {"10.0.0.2:5678", "/srv/app"};
    (void)debug_ran("attach-address", words, 2u);
    TEST_ASSERT_EQUAL_STRING("address", s_start_type);
    TEST_ASSERT_EQUAL_STRING("10.0.0.2", s_start_host);
    TEST_ASSERT_EQUAL_STRING("5678", s_start_port);
    TEST_ASSERT_EQUAL_STRING("/srv/app", s_start_remote);
    // the host is the text before the last colon, and no folder is no remote
    const char *const host_six[1] = {"[::1]:5678"};
    s_start_remote[0] = '\0';
    (void)debug_ran("attach-address", host_six, 1u);
    TEST_ASSERT_EQUAL_STRING("[::1]", s_start_host);
    TEST_ASSERT_EQUAL_STRING("5678", s_start_port);
    TEST_ASSERT_EQUAL_STRING("", s_start_remote);
}

void test_an_attach_to_an_address_with_no_port_has_none_and_one_with_no_words_asks_for_them(void)
{
    static const char *const s_portless[4] = {"host", "host:", "host:56a8", "host:567890"};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_start_port[0] = '\0';
        (void)debug_ran("attach-address", &s_portless[at], 1u);
        TEST_ASSERT_EQUAL_STRING("", s_start_port);
    }
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(debug_ran("attach-address", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-attach-address", s_calls);
}

// ---- the bookmarks ----

// the bookmarks' command `name`: what the call returns
static int bookmarks_ran(const char *name)
{
    return window_bookmarks_run(&(GuiWindowCtx){.window = &s_window, .name = name});
}

void test_a_line_on_display_turns_bookmarked_and_a_refusal_says_why(void)
{
    // no file on display bookmarks nothing
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    TEST_ASSERT_EQUAL_UINT(0u, cli_bookmarks_count());
    displayed("y.c", 3ULL);
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    TEST_ASSERT_TRUE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "y.c", .line = 3u));
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    TEST_ASSERT_FALSE(EMBED_CALL(cli_bookmarks.has, CliBookmarksCfg, .path = "y.c", .line = 3u));
    // a full list refuses, and its notice says why
    for (unsigned int at = 0u; at < CLI_BOOKMARKS_MAX; at += 1u)
    {
        (void)EMBED_CALL(cli_bookmarks.toggle, CliBookmarksCfg, .path = "z.c", .line = at, .err_msg = NULL);
    }
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    TEST_ASSERT_EQUAL_STRING(cli_message("bookmarks.project-maximum-number-bookmarks"), s_notice);
    TEST_ASSERT_FALSE(bookmarks_ran("bookmark-no-such"));
}

void test_the_bookmarks_list_in_a_menu_that_opens_each_at_its_line_and_none_says_so(void)
{
    TEST_ASSERT_TRUE(bookmarks_ran("bookmarks"));
    TEST_ASSERT_EQUAL_STRING(cli_message("bookmarks.none"), s_notice);
    displayed("x.c", 0ULL);
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    displayed("x.c", 41ULL);
    TEST_ASSERT_TRUE(bookmarks_ran("bookmark"));
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(bookmarks_ran("bookmarks"));
    TEST_ASSERT_EQUAL_STRING(" menus", s_calls);
    TEST_ASSERT_EQUAL_UINT(2u, cli_menus_own_count());
    // the row's label and its word are the path, a colon and the line from 1, and the row opens the file there
    CliItem item;
    TEST_ASSERT_TRUE(cli_menus_own_read(&(CliMenusCfg){.at = 1u, .item = &item}));
    TEST_ASSERT_EQUAL_STRING("x.c:42", item.label);
    TEST_ASSERT_EQUAL_STRING("x.c:42", item.args);
    TEST_ASSERT_EQUAL_STRING("file-open", item.command);
    cli_menus_close(&(CliMenusCfg){.level = 0u});
}

// ---- the print ----

// the print's command `name`: what the call returns
static int print_ran(const char *name)
{
    return window_print_run(&(GuiWindowCtx){.window = &s_window, .name = name});
}

void test_print_opens_its_form_with_the_files_pdf_and_print_here_says_where_it_went(void)
{
    TEST_ASSERT_FALSE(print_ran("nowhere"));
    // no key on display, and a key with no file
    TEST_ASSERT_TRUE(print_ran("print"));
    TEST_ASSERT_EQUAL_STRING(cli_message("print.no-file"), s_notice);
    s_displayed_key = "view-1";
    s_notice[0] = '\0';
    TEST_ASSERT_TRUE(print_ran("print"));
    TEST_ASSERT_EQUAL_STRING(cli_message("print.no-file"), s_notice);
    displayed("a.c", 0ULL);
    TEST_ASSERT_TRUE(print_ran("print"));
    TEST_ASSERT_EQUAL_STRING(" print-form", s_calls);
    char pdf[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "a.c.pdf", .joined = pdf);
    TEST_ASSERT_EQUAL_STRING(pdf, s_print_path);
    TEST_ASSERT_TRUE(print_ran("print-here"));
    TEST_ASSERT_EQUAL_STRING(pdf, s_notice);
    // a print that fails, with why and with no why
    s_prints = 0;
    s_print_why = "no printer";
    TEST_ASSERT_TRUE(print_ran("print-here"));
    TEST_ASSERT_EQUAL_STRING("no printer", s_notice);
    s_print_why = "";
    TEST_ASSERT_TRUE(print_ran("print-here"));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.print-failed"), s_notice);
}

void test_a_print_with_no_tree_or_a_path_past_its_room_names_what_it_can(void)
{
    s_displayed_key = "view-1";
    displayed("a.c", 0ULL);
    s_root = NULL;
    TEST_ASSERT_TRUE(print_ran("print"));
    TEST_ASSERT_EQUAL_STRING("/a.c.pdf", s_print_path);
    static char s_long[CLI_PATH_MAX_LEN - 2u];
    memor.set(&(MemoriaCfg){.dst = s_long, .val = 'p', .bytes = sizeof(s_long) - 1u});
    displayed(s_long, 0ULL);
    TEST_ASSERT_TRUE(print_ran("print"));
    TEST_ASSERT_EQUAL_STRING("(none)", s_print_path);
}

// ---- the line history and the margin ----

// Git Blame turned `on` or off: what the call returns
static int history_set(int on)
{
    return window_line_history_set(&(GuiWindowCtx){.window = &s_window, .on = on});
}

void test_line_history_takes_its_cell_once_and_gives_it_back_when_off(void)
{
    TEST_ASSERT_TRUE(history_set(0));
    TEST_ASSERT_NULL(g_window_line_history);
    s_persistent_refused = 1;
    TEST_ASSERT_FALSE(history_set(1));
    s_persistent_refused = 0;
    TEST_ASSERT_TRUE(history_set(1));
    CliLineHistory *const taken = g_window_line_history;
    TEST_ASSERT_NOT_NULL(taken);
    TEST_ASSERT_TRUE(history_set(1));
    TEST_ASSERT_EQUAL_PTR(taken, g_window_line_history);
    TEST_ASSERT_TRUE(history_set(0));
    TEST_ASSERT_EQUAL_STRING(" release", s_calls);
    TEST_ASSERT_NULL(g_window_line_history);
}

// a step of Git Blame
static void history_stepped(void)
{
    window_line_history_step(&(GuiWindowCtx){.window = &s_window});
}

void test_line_history_reads_the_view_on_display_once_and_a_file_git_cannot_read_has_none(void)
{
    // off, and on with no view on display: no history
    history_stepped();
    TEST_ASSERT_NULL(s_window.editor.history);
    TEST_ASSERT_TRUE(history_set(1));
    history_stepped();
    TEST_ASSERT_NULL(s_window.editor.history);
    // a view whose path does not read, then one whose history git reads
    s_displayed_key = "view-1";
    displayed("a.c", 0ULL);
    s_path_reads = 0;
    history_stepped();
    TEST_ASSERT_NULL(s_window.editor.history);
    s_path_reads = 1;
    s_displayed_key = "view-2";
    history_stepped();
    TEST_ASSERT_EQUAL_PTR(g_window_line_history, s_window.editor.history);
    // the same view reads nothing again
    s_calls[0] = '\0';
    history_stepped();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // a file that git cannot read, with why and with no why
    s_history_reads = 0;
    s_history_why = "no repository";
    s_displayed_key = "view-3";
    history_stepped();
    TEST_ASSERT_NULL(s_window.editor.history);
    TEST_ASSERT_EQUAL_STRING("no repository", s_notice);
    s_history_why = "";
    s_notice[0] = '\0';
    s_displayed_key = "view-4";
    history_stepped();
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    TEST_ASSERT_TRUE(history_set(0));
}

// a step of the margin for the editor's file `path`
static void margin_stepped(const char *path)
{
    s_window.editor.path = path;
    window_margin_step(&(GuiWindowCtx){.window = &s_window});
}

void test_the_margin_is_the_formatters_width_of_the_editors_file(void)
{
    s_format_language = "c";
    s_format_width = 100u;
    margin_stepped("m.c");
    TEST_ASSERT_EQUAL_UINT(100u, s_window.editor.margin);
    TEST_ASSERT_TRUE(s_window.pending);
    // the same file reads nothing again
    s_format_width = 80u;
    margin_stepped("m.c");
    TEST_ASSERT_EQUAL_UINT(100u, s_window.editor.margin);
    // a language with no width and a file with no language. Then an editor with no file, and a window with no tree
    margin_stepped("n.c");
    TEST_ASSERT_EQUAL_UINT(80u, s_window.editor.margin);
    s_format_width = 0u;
    margin_stepped("o.c");
    TEST_ASSERT_EQUAL_UINT(0u, s_window.editor.margin);
    s_format_language = NULL;
    margin_stepped("p.c");
    margin_stepped(NULL);
    TEST_ASSERT_EQUAL_UINT(0u, s_window.editor.margin);
    s_root = NULL;
    margin_stepped("q.c");
    TEST_ASSERT_EQUAL_UINT(0u, s_window.editor.margin);
}

// ---- the File menu's paths and notices ----

void test_the_file_menus_commands_and_the_quick_opens_are_known_by_name(void)
{
    TEST_ASSERT_TRUE(window_file_is(&(GuiWindowCtx){.name = "open-workspace"}));
    TEST_ASSERT_FALSE(window_file_is(&(GuiWindowCtx){.name = "palette"}));
    TEST_ASSERT_TRUE(window_quick_is(&(GuiWindowCtx){.name = "palette"}));
    TEST_ASSERT_FALSE(window_quick_is(&(GuiWindowCtx){.name = "open-workspace"}));
}

void test_a_path_is_whole_from_a_root_and_else_under_the_tree_and_a_notice_names_it(void)
{
    char whole[CLI_PATH_MAX_LEN];
    window_path_whole(&(GuiWindowCtx){.name = "/etc/x", .value_out = whole});
    TEST_ASSERT_EQUAL_STRING("/etc/x", whole);
    window_path_whole(&(GuiWindowCtx){.name = "x", .value_out = whole});
    TEST_ASSERT_TRUE(holds(whole, "window_runs_tree/x"));
    window_failed_notice(&(GuiWindowCtx){.key = "window-runs.window-could-not-open", .name = "why"});
    TEST_ASSERT_TRUE(holds(s_notice, "why"));
}

// ---- the workspace ----

void test_a_workspaces_folder_is_whole_or_from_its_files_own_folder_and_a_missing_one_is_none(void)
{
    cli_unity_file(s_tree, "w.code-workspace",
                   "{\"folders\":[{\"path\":\"/abs\"},{\"path\":\"rel\"},{\"path\":\"\"},{\"name\":\"x\"}]}");
    char workspace[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "w.code-workspace", .joined = workspace);
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_TRUE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 0u, .value_out = folder}));
    TEST_ASSERT_EQUAL_STRING("/abs", folder);
    TEST_ASSERT_TRUE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 1u, .value_out = folder}));
    char relative[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "rel", .joined = relative);
    TEST_ASSERT_EQUAL_STRING(relative, folder);
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 2u, .value_out = folder}));
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 3u, .value_out = folder}));
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 4u, .value_out = folder}));
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = "/nowhere.code-workspace", .value_out = folder}));
}

void test_a_workspaces_folder_past_a_paths_room_is_none(void)
{
    static char s_text[(2u * CLI_PATH_MAX_LEN) + 64u];
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "{\"folders\":[{\"path\":\"");
    for (unsigned int at = 0u; at < CLI_PATH_MAX_LEN; at += 1u)
    {
        mmgr_line_ch(&line, 'f');
    }
    mmgr_line_put(&line, "\"},{\"path\":\"");
    for (unsigned int at = 0u; at < (CLI_PATH_MAX_LEN - 8u); at += 1u)
    {
        mmgr_line_ch(&line, 'g');
    }
    mmgr_line_put(&line, "\"}]}");
    TEST_ASSERT_NOT_EQUAL(0ULL, mmgr_line_finish(&line));
    cli_unity_file(s_tree, "long.code-workspace", s_text);
    char workspace[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "long.code-workspace",
               .joined = workspace);
    char folder[CLI_PATH_MAX_LEN];
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 0u, .value_out = folder}));
    TEST_ASSERT_FALSE(window_workspace_folder(&(GuiWindowCtx){.name = workspace, .at = 1u, .value_out = folder}));
}

// the workspace file that ORIOR_WORKSPACE names, empty for none and NULL for no such name
static void workspace_named(const char *path)
{
    s_workspace = path;
}

void test_a_window_of_a_workspace_mounts_each_folder_after_the_first_and_a_refusal_says_why(void)
{
    workspace_named(NULL);
    window_workspace_mounted();
    workspace_named("");
    window_workspace_mounted();
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    cli_unity_file(s_tree, "w.code-workspace", "{\"folders\":[{\"path\":\"a\"},{\"path\":\"b\"},{\"path\":\"c\"}]}");
    char workspace[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_tree, .relative = "w.code-workspace", .joined = workspace);
    workspace_named(workspace);
    window_workspace_mounted();
    TEST_ASSERT_EQUAL_STRING("", s_notice);
    s_mount_refused = 1;
    s_mount_why = "no such folder";
    window_workspace_mounted();
    TEST_ASSERT_TRUE(holds(s_notice, "no such folder"));
    s_mount_why = "";
    s_notice[0] = '\0';
    window_workspace_mounted();
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- a window of its own ----

void test_a_folder_opens_in_a_window_of_its_own_with_its_workspace(void)
{
    // the start takes out each setting with no value, and the new window does not get this window's
    TEST_ASSERT_TRUE(window_folder_window_open(&(GuiWindowCtx){.name = "/tree", .value = NULL}));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE ORIOR_FILE", s_calls);
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(window_folder_window_open(&(GuiWindowCtx){.name = "/tree", .value = "/w.code-workspace"}));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE=/w.code-workspace ORIOR_FILE", s_calls);
    // a file named opens in the new window
    s_calls[0] = '\0';
    const char *const file[1] = {"/tree/a.c"};
    TEST_ASSERT_TRUE(
        window_folder_window_open(&(GuiWindowCtx){.name = "/tree", .value = NULL, .words = file, .count = 1u}));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_ROOT=/tree ORIOR_WORKSPACE ORIOR_FILE=/tree/a.c", s_calls);
    s_calls[0] = '\0';
    s_spawns = 0;
    s_spawn_why = "cannot start";
    TEST_ASSERT_FALSE(window_folder_window_open(&(GuiWindowCtx){.name = "/tree", .value = NULL}));
    TEST_ASSERT_TRUE(holds(s_notice, "cannot start"));
    s_program_known = 0;
    TEST_ASSERT_FALSE(window_folder_window_open(&(GuiWindowCtx){.name = "/tree", .value = NULL}));
    TEST_ASSERT_EQUAL_STRING(cli_message("window.no-executable"), s_notice);
}

// a far tree's window opened at `address`, NULL for no word: what the call returns
static int remote_opened(const char *address)
{
    const char *const words[1] = {address};
    return window_remote_window_open(&(GuiWindowCtx){.words = words, .count = (address != NULL) ? 1u : 0u});
}

void test_a_far_tree_opens_in_a_window_of_its_own_and_an_address_that_is_not_far_says_so(void)
{
    TEST_ASSERT_TRUE(remote_opened("me@host:/srv"));
    TEST_ASSERT_EQUAL_STRING(" ORIOR_REMOTE=me@host:/srv", s_calls);
    static const char *const s_near[3] = {NULL, "", "local:/srv"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_FALSE(remote_opened(s_near[at]));
        TEST_ASSERT_EQUAL_STRING(cli_message("remote.address-needed"), s_notice);
    }
    s_spawns = 0;
    s_spawn_why = "cannot start";
    TEST_ASSERT_FALSE(remote_opened("me@host:/srv"));
    TEST_ASSERT_TRUE(holds(s_notice, "cannot start"));
    s_program_known = 0;
    TEST_ASSERT_FALSE(remote_opened("me@host:/srv"));
    TEST_ASSERT_EQUAL_STRING(cli_message("window.no-executable"), s_notice);
}

void test_a_folder_wanted_is_its_word_or_the_one_the_reader_picks(void)
{
    char folder[CLI_PATH_MAX_LEN];
    const char *const words[1] = {"/srv"};
    TEST_ASSERT_TRUE(window_folder_wanted(&(GuiWindowCtx){.words = words, .count = 1u, .value_out = folder}));
    TEST_ASSERT_EQUAL_STRING("/srv", folder);
    TEST_ASSERT_FALSE(window_folder_wanted(&(GuiWindowCtx){.count = 0u, .value_out = folder}));
    s_picked = "/picked";
    TEST_ASSERT_TRUE(window_folder_wanted(&(GuiWindowCtx){.count = 0u, .value_out = folder}));
    TEST_ASSERT_EQUAL_STRING("/picked", folder);
}

void test_a_file_of_orior_opens_mounted_beside_the_tree_and_a_refusal_says_why(void)
{
    window_own_file_open(&(GuiWindowCtx){.window = &s_window, .name = "/home/me/.orior/settings.json"});
    TEST_ASSERT_EQUAL_STRING(" open-@m1", s_calls);
    s_mount_refused = 1;
    s_mount_why = "no such file";
    window_own_file_open(&(GuiWindowCtx){.window = &s_window, .name = "/nowhere"});
    TEST_ASSERT_TRUE(holds(s_notice, "no such file"));
    s_mount_why = "";
    s_notice[0] = '\0';
    window_own_file_open(&(GuiWindowCtx){.window = &s_window, .name = "/nowhere"});
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
}

// ---- the clone and the picker ----

// a clone of the repository at `url`: what the call returns
static int cloned(const char *url)
{
    return window_clone_open(&(GuiWindowCtx){.window = &s_window, .name = url});
}

// the ended threads taken at a step of the window
static void ends_stepped(void)
{
    window_runs_ended_step(&(GuiWindowCtx){.window = &s_window});
}

void test_a_clone_runs_on_its_thread_and_its_end_opens_the_repository_in_a_window_of_its_own(void)
{
    g_window_woken = woken_given;
    TEST_ASSERT_TRUE(cloned("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_calls, "woken"));
    TEST_ASSERT_TRUE(holds(s_notice, "repo"));
    // one clone at a time, until the step takes its end
    TEST_ASSERT_FALSE(cloned("https://host/other.git"));
    TEST_ASSERT_EQUAL_STRING(cli_message("git.clone-running"), s_notice);
    s_calls[0] = '\0';
    ends_stepped();
    TEST_ASSERT_TRUE(holds(s_calls, " ORIOR_ROOT="));
    TEST_ASSERT_TRUE(holds(s_calls, "repo"));
    // no other thread ended
    s_calls[0] = '\0';
    ends_stepped();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_clone_that_fails_says_why_at_its_end_and_one_made_before_opens_at_once(void)
{
    s_clones = 0;
    s_git_why = "no such repository";
    TEST_ASSERT_TRUE(cloned("https://host/repo.git"));
    ends_stepped();
    TEST_ASSERT_TRUE(holds(s_notice, "no such repository"));
    // the folder holds a repository already: it opens with no clone
    char git[CLI_PATH_MAX_LEN];
    cli_unity_folder("window_runs_tree/repo/.git", git);
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(cloned("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_calls, " ORIOR_ROOT="));
}

void test_a_clone_with_no_folder_an_address_past_its_room_or_no_thread_says_so(void)
{
    s_parent_refused = 1;
    s_git_why = "no home";
    TEST_ASSERT_FALSE(cloned("https://host/repo.git"));
    TEST_ASSERT_TRUE(holds(s_notice, "no home"));
    s_parent_refused = 0;
    s_folder_refused = 1;
    s_git_why = "";
    s_notice[0] = '\0';
    TEST_ASSERT_FALSE(cloned("https://host/repo.git"));
    TEST_ASSERT_TRUE(s_notice[0] != '\0');
    s_folder_refused = 0;
    static char s_url[CLI_PATH_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_url, .val = 'u', .bytes = sizeof(s_url) - 1u});
    TEST_ASSERT_FALSE(cloned(s_url));
    TEST_ASSERT_EQUAL_STRING(cli_message("git.url-too-long"), s_notice);
    s_threads_start = 0;
    TEST_ASSERT_FALSE(cloned("https://host/repo.git"));
    TEST_ASSERT_EQUAL_STRING(cli_message("git.clone-not-started"), s_notice);
    // a folder whose .git passes a path's room clones all the same
    s_threads_start = 1;
    s_long_target = 1;
    TEST_ASSERT_TRUE(cloned("https://host/repo.git"));
    ends_stepped();
}

// a picker opened for the File command `name`: what the call returns
static int picked(const char *name)
{
    return window_pick_open(&(GuiWindowCtx){.window = &s_window, .name = name, .at = CLI_PICK_FOLDER});
}

void test_a_picker_runs_on_its_thread_and_its_end_runs_its_command_on_the_path_chosen(void)
{
    s_picked = "/chosen";
    TEST_ASSERT_TRUE(picked("open-folder"));
    TEST_ASSERT_FALSE(picked("open-folder"));
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.system-s-picker-open"), s_notice);
    ends_stepped();
    TEST_ASSERT_EQUAL_STRING(" file-run-open-folder-/chosen", s_calls);
    TEST_ASSERT_TRUE(s_window.pending);
    // a picker that the reader closes runs nothing
    s_picked = NULL;
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(picked("open-folder"));
    ends_stepped();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
}

void test_a_picker_for_a_name_past_its_room_or_with_no_thread_does_not_open(void)
{
    static char s_name[CLI_NAME_MAX_LEN + 8u];
    memor.set(&(MemoriaCfg){.dst = s_name, .val = 'n', .bytes = sizeof(s_name) - 1u});
    TEST_ASSERT_FALSE(picked(s_name));
    s_threads_start = 0;
    TEST_ASSERT_FALSE(picked("open-folder"));
    TEST_ASSERT_EQUAL_STRING(cli_message("dialog.picker-failed"), s_notice);
}

// ---- the trust and the rights ----

// the trust question asked: what the call returns
static int trust_asked(void)
{
    return window_trust_ask(&(GuiWindowCtx){.window = &s_window});
}

void test_the_trust_question_says_what_the_tree_has_and_a_dialog_that_does_not_open_asks_nothing(void)
{
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.trust-ask"), s_dialog_body);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_MAIN, s_dialog_owner);
    TEST_ASSERT_TRUE(s_window.trust_asked);
    s_answered = 1;
    s_trusted = 1;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.trust-on"), s_dialog_body);
    s_trusted = 0;
    s_window.preferences.displayed = 1;
    s_window.preferences.focused = 1;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_STRING(cli_message("window-runs.trust-off"), s_dialog_body);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_PREFERENCES, s_dialog_owner);
    s_window.preferences.focused = 0;
    TEST_ASSERT_TRUE(trust_asked());
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_MAIN, s_dialog_owner);
    s_window.trust_asked = 0;
    s_dialog_opens = 0;
    TEST_ASSERT_FALSE(trust_asked());
    TEST_ASSERT_FALSE(s_window.trust_asked);
}

// the dialog ended with `type` and `button`, then the trust's answer taken
static void trust_answered(int asked, unsigned int type, unsigned int button)
{
    s_window.trust_asked = asked;
    s_window.dialog_answer = (GuiDialogChange){type, button};
    window_trust_answered(&(GuiWindowCtx){.window = &s_window});
}

void test_the_trust_answer_goes_into_the_store_and_a_close_stores_nothing(void)
{
    trust_answered(0, GUI_DIALOG_ANSWERED, 0u);
    trust_answered(1, GUI_DIALOG_NOTHING, 0u);
    trust_answered(1, GUI_DIALOG_CLOSED, 0u);
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    TEST_ASSERT_FALSE(s_window.trust_asked);
    trust_answered(1, GUI_DIALOG_ANSWERED, 0u);
    TEST_ASSERT_EQUAL_STRING(" trusted", s_calls);
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.trusted"), s_notice);
    trust_answered(1, GUI_DIALOG_ANSWERED, 1u);
    TEST_ASSERT_EQUAL_STRING(cli_message("window-notice.not-trusted"), s_notice);
    s_answer_refused = 1;
    trust_answered(1, GUI_DIALOG_ANSWERED, 0u);
    TEST_ASSERT_TRUE(holds(s_notice, "read-only store"));
}

// a script plugin's question asked where it can be
static void rights_asked(void)
{
    window_rights_ask(&(GuiWindowCtx){.window = &s_window});
}

void test_a_rights_question_waits_for_no_dialog_and_one_that_does_not_open_refuses_the_right(void)
{
    // a question asked already, a trust question that waits, and a dialog on display: no question now
    s_window.rights_asked = 1;
    rights_asked();
    s_window.rights_asked = 0;
    s_window.trust_asked = 1;
    rights_asked();
    s_window.trust_asked = 0;
    s_window.dialog.displayed = 1;
    rights_asked();
    s_window.dialog.displayed = 0;
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    // no question that waits, then one asked, then one whose dialog does not open
    s_question_waits = 0;
    rights_asked();
    TEST_ASSERT_EQUAL_STRING("", s_calls);
    s_question_waits = 1;
    rights_asked();
    TEST_ASSERT_TRUE(s_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_MAIN, s_dialog_owner);
    s_window.rights_asked = 0;
    s_window.preferences.displayed = 1;
    s_window.preferences.focused = 1;
    rights_asked();
    TEST_ASSERT_TRUE(s_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_PREFERENCES, s_dialog_owner);
    TEST_ASSERT_EQUAL_STRING("wants the network", s_dialog_body);
    // the dialog over the main window where Preferences do not have the keys
    s_window.rights_asked = 0;
    s_window.preferences.focused = 0;
    rights_asked();
    TEST_ASSERT_EQUAL_UINT(CLI_VIEW_MAIN, s_dialog_owner);
    s_window.rights_asked = 0;
    s_dialog_opens = 0;
    rights_asked();
    TEST_ASSERT_FALSE(s_window.rights_asked);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, s_rights_answer);
}

// the dialog ended with `type` and `button`, then the right's answer taken
static void rights_answered(int asked, unsigned int type, unsigned int button)
{
    s_window.rights_asked = asked;
    s_window.dialog_answer = (GuiDialogChange){type, button};
    window_rights_answered(&(GuiWindowCtx){.window = &s_window});
}

void test_a_rights_answer_allows_refuses_or_leaves_the_right_unasked(void)
{
    rights_answered(0, GUI_DIALOG_ANSWERED, 0u);
    rights_answered(1, GUI_DIALOG_NOTHING, 0u);
    TEST_ASSERT_EQUAL_UINT(99u, s_rights_answer);
    rights_answered(1, GUI_DIALOG_ANSWERED, 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_ALLOWED, s_rights_answer);
    rights_answered(1, GUI_DIALOG_ANSWERED, 1u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_REFUSED, s_rights_answer);
    rights_answered(1, GUI_DIALOG_CLOSED, 0u);
    TEST_ASSERT_EQUAL_UINT(CLI_SCRIPTS_UNASKED, s_rights_answer);
}

// ---- the jobs ----

// the Run pane's command `name` with `count` words at `words`: what the call returns
static int jobs_ran(const char *name, const char *const *words, unsigned int count)
{
    return window_jobs_run(&(GuiWindowCtx){.window = &s_window, .name = name, .words = words, .count = count});
}

void test_select_all_holds_the_runs_lines_and_copy_then_copies_them_all(void)
{
    TEST_ASSERT_TRUE(window_jobs_is(&(GuiWindowCtx){.name = "output-select-all"}));
    TEST_ASSERT_FALSE(window_jobs_is(&(GuiWindowCtx){.name = "debug"}));
    s_select_finds = 0;
    TEST_ASSERT_FALSE(jobs_ran("output-select-all", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("runs.none-shown"), s_notice);
    s_select_finds = 1;
    TEST_ASSERT_TRUE(jobs_ran("output-select-all", NULL, 0u));
    s_rows = 2u;
    TEST_ASSERT_TRUE(jobs_ran("output-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("out\nout\n", s_clipboard);
    // Copy all with no lines copies nothing
    // a row that gives no line stays out of the copy
    s_rows = 3u;
    s_row_lineless = 1u;
    TEST_ASSERT_TRUE(jobs_ran("output-copy-all", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING("out\nout\n", s_clipboard);
    s_row_lineless = ~0u;
    s_rows = 0u;
    TEST_ASSERT_FALSE(jobs_ran("output-copy-all", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(cli_message("runs.nothing-to-copy"), s_notice);
}

void test_copy_all_with_no_cell_copies_nothing(void)
{
    s_rows = 2u;
    cli_unity_pool_filled(g_cli_view_owner);
    const int copied = jobs_ran("output-copy-all", NULL, 0u);
    cli_unity_pool_emptied();
    TEST_ASSERT_FALSE(copied);
    TEST_ASSERT_EQUAL_STRING("", s_clipboard);
}

void test_a_lines_copy_takes_its_row_and_a_word_that_names_no_row_says_so(void)
{
    s_rows = 2u;
    const char *const one[1] = {"1"};
    TEST_ASSERT_TRUE(jobs_ran("output-copy", one, 1u));
    TEST_ASSERT_EQUAL_STRING("out", s_clipboard);
    static const char *const s_rows_named[3] = {"x", "4294967296", "7"};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_notice[0] = '\0';
        TEST_ASSERT_FALSE(jobs_ran("output-copy", &s_rows_named[at], 1u));
        TEST_ASSERT_EQUAL_STRING(cli_message("runs.not-output-line"), s_notice);
    }
    // no words: the window asks for them
    s_calls[0] = '\0';
    TEST_ASSERT_TRUE(jobs_ran("output-copy", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" ask-output-copy", s_calls);
}

void test_stop_of_the_run_menu_stops_the_run_on_display(void)
{
    TEST_ASSERT_TRUE(window_jobs_is(&(GuiWindowCtx){.name = "stop"}));
    TEST_ASSERT_TRUE(jobs_ran("stop", NULL, 0u));
    TEST_ASSERT_EQUAL_STRING(" job-stop", s_calls);
}

void test_a_jobs_commands_copy_its_path_open_stop_and_start_it(void)
{
    const char *const id[1] = {"build"};
    TEST_ASSERT_TRUE(jobs_ran("job-copy-path", id, 1u));
    TEST_ASSERT_EQUAL_STRING("jobs/build.json", s_clipboard);
    TEST_ASSERT_TRUE(jobs_ran("job-edit", id, 1u));
    TEST_ASSERT_TRUE(jobs_ran("job-stop", id, 1u));
    TEST_ASSERT_TRUE(jobs_ran("job-start", id, 1u));
    TEST_ASSERT_EQUAL_STRING(" open-jobs/build.json job-stop save-all job-start", s_calls);
    TEST_ASSERT_FALSE(s_chosen_stays);
    // the job chosen already keeps its form
    s_chosen_id = "build";
    TEST_ASSERT_TRUE(jobs_ran("job-start", id, 1u));
    TEST_ASSERT_TRUE(s_chosen_stays);
    s_job_chosen = 0;
    TEST_ASSERT_FALSE(jobs_ran("job-start", id, 1u));
    TEST_ASSERT_EQUAL_STRING(cli_message("jobs.unknown-id"), s_notice);
}
