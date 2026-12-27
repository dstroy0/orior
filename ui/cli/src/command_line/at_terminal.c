// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// at_terminal.c: the window's menu commands run at the terminal. That is git's branches listed, made, switched to,
// merged, rebased onto, renamed and deleted. A branch whose commits no other branch contains goes only with --force,
// as the window confirms first. Also the stashes made, listed, applied, popped and dropped. Then the commits of other
// branches that the open branch does not contain, listed, and one picked.
//
// Then the tests that the words name run,
// and the settings sent, taken in, and the import undone. Last, a LaTeX file written as a PDF
#include "at_terminal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/builds.h"
#include "../code/git.h"
#include "../machine/settings_sync.h"
#include "../preview/latex_export.h"

int cli_at_terminal_runs(const CliAtTerminalCommandCfg *args)
{
    CommandLineItem node;
    return chain_item(&(CommandsMenuCfg){.word_text = args->command, .item = &node}) && node.terminal;
}

typedef struct
{
    const char *command;
    const char *const *request;
    unsigned int count;
    const char *what;
    VerbaLinea *err_msg;
    char *home;
    const char *root;
    VerbaLinea *out;
} AtTerminalCtx;
// the first word, EMBED_NULL with what the command takes given where the caller gives none
EMBED_INLINE const char *at_terminal_by_name(const AtTerminalCtx *args)
{
    if ((args->count == 0u) || (args->request[0][0] == '\0'))
    {
        command_line_message_put(&(MessageCfg){.id = "at-terminal.takes",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"command", "what"},
                                               .values = (const char *const[]){args->command, args->what},
                                               .count = 2u});
        return EMBED_NULL;
    }
    return args->request[0];
}

// orior's own folder into `home`, which sized for PATH_MAX_LEN: 1, or 0 with why given
EMBED_INLINE int at_terminal_home(const AtTerminalCtx *args)
{
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = args->home))
    {
        mmgr_line_put(args->err_msg, command_line_message("at-terminal.impero-cannot-find-settings"));
        return 0;
    }
    return 1;
}

// the place for the settings' sync that this machine keeps, `sync.place` in orior's own folder, into `home`, sized for
// PATH_MAX_LEN: `home`, or EMBED_NULL where it keeps none
EMBED_INLINE const char *at_terminal_sync_place(const AtTerminalCtx *args)
{
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return EMBED_NULL;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_view_owner});
    const char *const value = state_entry_value(
        &(StateEntryCfg){.entries = &entries, .key = CLI_SYNC_PLACE_KEY, .out = args->home, .capacity = PATH_MAX_LEN});
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
    return ((value != EMBED_NULL) && (value[0] != '\0')) ? args->home : EMBED_NULL;
}

// every branch, the one the tree is on marked, each with its last commit's subject, a line each
EMBED_INLINE void at_terminal_branches(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliBranches *const found = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*found), g_git_owner);
    if (found == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(cli_git_root_found_branches.branches, CliGitRootFoundBranchesCfg, .root = root,
               .found_branches_pointer = found);
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const CliBranch *const one = &found->item[at];
        const char *const subject =
            EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text, .at = one->subject);
        mmgr_line_put(args->out, (at > 0u) ? "\n" : "");
        mmgr_line_put(args->out, one->current ? "* " : "  ");
        mmgr_line_put(args->out, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                            .at = one->name));
        if (subject[0] != '\0')
        {
            mmgr_line_put(args->out, "  ");
            mmgr_line_put(args->out, subject);
        }
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &found->text);
    g_platform_guard->buf_release(found, g_git_owner);
}

// every stash with its line, a line each
EMBED_INLINE void at_terminal_stashes(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliStashes *const found = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*found), g_git_owner);
    if (found == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(cli_git_root_found_stashes.stashes, CliGitRootFoundStashesCfg, .root = root,
               .found_stashes_pointer = found);
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "\n" : "");
        mmgr_line_put(args->out, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                            .at = found->item[at].name));
        mmgr_line_put(args->out, "  ");
        mmgr_line_put(args->out, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                            .at = found->item[at].subject));
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &found->text);
    g_platform_guard->buf_release(found, g_git_owner);
}

// the commits of the other branches the branch open does not contain, each by its short id with its subject, a line
// each
EMBED_INLINE void at_terminal_elsewhere(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliCommits *const found = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*found), g_git_owner);
    if (found == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(cli_git_root_file_err_msg.elsewhere, CliGitRootFileErrMsgCfg, .root = root, .found = found);
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const char *const id = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                          .at = found->item[at].id);
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = POOL_BYTES});
        mmgr_line_put(args->out, (at > 0u) ? "\n" : "");
        mmgr_line_put_n(args->out, id, (length < 7u) ? length : 7u);
        mmgr_line_put(args->out, "  ");
        mmgr_line_put(args->out, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                            .at = found->item[at].subject));
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &found->text);
    g_platform_guard->buf_release(found, g_git_owner);
}

// a branch deleted, with --force where the caller gives it. The call refuses a branch whose commits no other branch
// contains, with how to delete it
EMBED_INLINE int at_terminal_branch_delete(const AtTerminalCtx *args)
{
    const char *root = args->root;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    int force = 0;
    const char *name = EMBED_NULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int flag =
            (cellul.eq(&(CatenaFinitaCfg){.src = args->request[at], .other = "--force", .cap = POOL_BYTES}));
        force |= flag;
        name = ((name == EMBED_NULL) && !flag) ? args->request[at] : name;
    }
    name = (name != EMBED_NULL) ? name : "";
    char why[4096];
    VerbaLinea refused = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root,
                   .act = force ? "delete-unmerged" : "delete", .name_read = name, .to = "", .out = out,
                   .err_msg = &refused))
    {
        return 1;
    }
    unsigned long long at = 0ULL;
    if (EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = why, .length_value = refused.at,
                   .required = "not fully merged", .size = 16ULL, .at_pointer = &at))
    {
        command_line_message_put(&(MessageCfg){.id = "at-terminal.commits-no-other-branch",
                                               .out = err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    mmgr_line_put_n(err_msg, why, mmgr_line_ok(&refused) ? refused.at : 0ULL);
    return 0;
}

// The update of every snapshot dependency of the tree's build, Maven's or Gradle's. It runs in the build's folder, and
// its output goes to the terminal as it comes. 1 where it ended with 0, else 0 with why given
EMBED_INLINE int at_terminal_snapshots(const AtTerminalCtx *args)
{
    char folder[PATH_MAX_LEN];
    char program[PATH_MAX_LEN];
    const char *flags[2] = {EMBED_NULL, EMBED_NULL};
    if (!EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = EMBED_NULL,
                    .root = args->root, .folder_out = folder, .program_out = program, .flags_out = flags,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const words[4] = {program, flags[0], flags[1], EMBED_NULL};
    const PlatformStart start = {.words = words, .folder = folder, .found_on_path = 1, .err_msg = args->err_msg};
    long long code = -1LL;
    if (!platform_program_shared(&start, &code))
    {
        return 0;
    }
    if (code != 0LL)
    {
        char code_text[24];
        VerbaLinea code_line = {code_text, EMBED_SIZEOF(code_text), 0ULL};
        mmgr_line_decimal_signed(&code_line, code);
        (void)mmgr_line_finish(&code_line);
        command_line_message_put(&(MessageCfg){.id = "runs.program-exit-code",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"program", "code"},
                                               .values = (const char *const[]){program, code_text},
                                               .count = 2u});
        return 0;
    }
    mmgr_line_put(args->out, command_line_message("builds.snapshots-up-to-date"));
    mmgr_line_ch(args->out, '\n');
    return 1;
}

// The commands of the terminal that act in the tree: its git, its snapshots and its tests. The settings' sync acts in
// orior's own folder
#define AT_TERMINAL_OF_TREE 16u
static const char *const s_at_terminal_of_tree[AT_TERMINAL_OF_TREE] = {
    "branches", "new-branch", "branch-checkout", "branch-merge", "branch-rebase", "branch-rename", "branch-delete",
    "stash",    "view-stash", "stash-apply",     "stash-pop",    "stash-drop",    "cherry-pick",   "update-snapshots",
    "test-run", "test-cover"};

// 1 where `command` is one of s_at_terminal_of_tree
EMBED_INLINE int at_terminal_of_tree(const AtTerminalCtx *args)
{
    int of_tree = 0;
    for (unsigned int at = 0u; (at < AT_TERMINAL_OF_TREE) && !of_tree; at += 1u)
    {
        of_tree =
            cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_at_terminal_of_tree[at], .cap = POOL_BYTES});
    }
    return of_tree;
}

// cli_at_terminal_run, with `*none` set to 1 where no part of the command line runs the command
static int at_terminal_run_with(const CliAtTerminalCommandCfg *args, int *none)
{
    const char *root = args->root;
    unsigned int count = args->count;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    // a window with no tree passes none
    if ((root == EMBED_NULL) && EMBED_CALL(at_terminal_of_tree, AtTerminalCtx, .command = args->command))
    {
        mmgr_line_put(err_msg, command_line_message("root.no-folder-open"));
        return 0;
    }
    const char *const first = (count > 0u) ? args->request[0] : "";
    static char s_words[4096];
    VerbaLinea words = {s_words, EMBED_SIZEOF(s_words), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&words, (at > 0u) ? " " : "");
        mmgr_line_put(&words, args->request[at]);
    }
    (void)mmgr_line_finish(&words);
    const char *name = EMBED_NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branches", .cap = POOL_BYTES}))
    {
        EMBED_CALL(at_terminal_branches, AtTerminalCtx, .root = root, .out = out);
        return 1;
    }
    static const char *const s_acts[4][2] = {{"new-branch", "create"},
                                             {"branch-checkout", "switch"},
                                             {"branch-merge", "merge"},
                                             {"branch-rebase", "rebase"}};
    for (unsigned int act = 0u; act < 4u; act += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_acts[act][0], .cap = POOL_BYTES}))
        {
            name = EMBED_CALL(
                at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request, .count = count,
                .what = command_line_message((act == 0u) ? "at-terminal.new-branch-name" : "at-terminal.branch"),
                .err_msg = err_msg);
            return (name != EMBED_NULL) &&
                   EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root, .act = s_acts[act][1],
                              .name_read = name, .to = "", .out = out, .err_msg = err_msg);
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branch-rename", .cap = POOL_BYTES}))
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                          .count = count, .what = command_line_message("at-terminal.branch"), .err_msg = err_msg);
        if ((name != EMBED_NULL) && (count < 2u))
        {
            mmgr_line_put(err_msg, command_line_message("at-terminal.branch-rename-needs-branch"));
            return 0;
        }
        return (name != EMBED_NULL) &&
               EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root, .act = "rename",
                          .name_read = name, .to = args->request[1], .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branch-delete", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(at_terminal_branch_delete, AtTerminalCtx, .root = root, .request = args->request,
                          .count = count, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stash", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(cli_git_root_out_message.stash_act, CliGitRootOutMessageCfg, .root = root, .act = "push",
                          .name_read = "", .message = s_words, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "view-stash", .cap = POOL_BYTES}))
    {
        EMBED_CALL(at_terminal_stashes, AtTerminalCtx, .root = root, .out = out);
        return 1;
    }
    static const char *const s_stashes[3][2] = {{"stash-apply", "apply"}, {"stash-pop", "pop"}, {"stash-drop", "drop"}};
    for (unsigned int act = 0u; act < 3u; act += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_stashes[act][0], .cap = POOL_BYTES}))
        {
            name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                              .count = count, .what = command_line_message("at-terminal.stash"), .err_msg = err_msg);
            return (name != EMBED_NULL) && EMBED_CALL(cli_git_root_out_message.stash_act, CliGitRootOutMessageCfg,
                                                      .root = root, .act = s_stashes[act][1], .name_read = name,
                                                      .message = "", .out = out, .err_msg = err_msg);
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "cherry-pick", .cap = POOL_BYTES}))
    {
        // with no commit named, the commits of the other branches the branch open does not contain, to name one of
        if (first[0] == '\0')
        {
            EMBED_CALL(at_terminal_elsewhere, AtTerminalCtx, .root = root, .out = out);
            return 1;
        }
        return EMBED_CALL(cli_git_root_file.cherry_pick, CliGitRootFileCfg, .root = root, .id = first, .out = out,
                          .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "update-snapshots", .cap = POOL_BYTES}))
    {
        return EMBED_CALL(at_terminal_snapshots, AtTerminalCtx, .root = root, .out = out, .err_msg = err_msg);
    }
    const int cover = cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-cover", .cap = POOL_BYTES});
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-run", .cap = POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-cover", .cap = POOL_BYTES})))
    {
        if (count == 0u)
        {
            command_line_message_put(&(MessageCfg){.id = "at-terminal.needs-tests-test-files",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"command"},
                                                   .values = (const char *const[]){args->command},
                                                   .count = 1u});
            return 0;
        }
        return EMBED_CALL(cli_at_terminal_root.tests, CliAtTerminalRootCfg, .root = root, .supplied = args->request,
                          .count = count, .cover = cover, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "export-as-pdf", .cap = POOL_BYTES}))
    {
        char pdf[PATH_MAX_LEN];
        const int written =
            EMBED_CALL(cli_latex_export.file, CliLatexExportCfg, .root = root,
                       .file = (first[0] != '\0') ? first : EMBED_NULL, .pdf_out = pdf, .err_msg = err_msg);
        mmgr_line_put(out, written ? pdf : "");
        return written;
    }
    char home[PATH_MAX_LEN];
    // An export or an import with no file or folder takes the place that this machine saved as `sync.place`
    char placed[PATH_MAX_LEN];
    const int sync_export =
        cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.export", .cap = POOL_BYTES});
    const int sync_import =
        cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.import", .cap = POOL_BYTES});
    const char *const saved = ((sync_export || sync_import) && ((count == 0u) || (args->request[0][0] == '\0')))
                                  ? EMBED_CALL(at_terminal_sync_place, AtTerminalCtx, .home = placed)
                                  : EMBED_NULL;
    const char *const *const request = (saved != EMBED_NULL) ? &saved : args->request;
    const unsigned int given = (saved != EMBED_NULL) ? 1u : count;
    if (sync_export)
    {
        name =
            EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = request, .count = given,
                       .what = command_line_message("at-terminal.settings-destination"), .err_msg = err_msg);
        return (name != EMBED_NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_settings_sync_home_to.send, CliSettingsSyncHomeToCfg, .home = home, .to = name,
                          .out = out, .err_msg = err_msg);
    }
    if (sync_import)
    {
        name =
            EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = request, .count = given,
                       .what = command_line_message("at-terminal.settings-source"), .err_msg = err_msg);
        return (name != EMBED_NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_at_terminal_count.take, CliAtTerminalCountCfg, .home = home, .from = name,
                          .chosen = request + 1, .count = given - 1u, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.undo", .cap = POOL_BYTES}))
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                          .count = count, .what = command_line_message("at-terminal.import"), .err_msg = err_msg);
        return (name != EMBED_NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_at_terminal.undo, CliAtTerminalCfg, .home = home, .id = name, .out = out,
                          .err_msg = err_msg);
    }
    // a command of the catalog that the terminal does not run is the window's, and the refusal names the window
    CommandLineItem node;
    const int windows = chain_item(&(CommandsMenuCfg){.word_text = args->command, .item = &node}) && !node.terminal;
    command_line_message_put(&(MessageCfg){.id = windows ? "at-terminal.runs-window" : "at-terminal.no-part-imp",
                                           .out = err_msg,
                                           .names = (const char *const[]){"command"},
                                           .values = (const char *const[]){args->command},
                                           .count = 1u});
    *none = 1;
    return 0;
}

int cli_at_terminal_run(const CliAtTerminalCommandCfg *args)
{
    int none = 0;
    const int ran = at_terminal_run_with(args, &none);
    // The command's telemetry line to the error stream where ORIOR_TELEMETRY names a value, as the window writes its
    // own: `command <chain> terminal <outcome>`. The outcome is ran, refused where it failed, or none
    char telemetry[8];
    if (EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_TELEMETRY",
                   .value_out = telemetry, .capacity = EMBED_SIZEOF(telemetry)) &&
        (telemetry[0] != '\0'))
    {
        char text[NAME_MAX_LEN * 2u];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, args->command);
        mmgr_line_put(&line, none ? " terminal none\n" : (ran ? " terminal ran\n" : " terminal refused\n"));
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
    return ran;
}
