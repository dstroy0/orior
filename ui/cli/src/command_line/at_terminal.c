// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// at_terminal.c: the window's menu commands run at the terminal. That is git's pushes and pulls, and the branches
// listed, made, switched to, merged, rebased onto, renamed and deleted. A branch whose commits no other branch contains
// goes only with --force, as the window confirms first. Also the stashes made, listed, applied, popped and dropped.
// Then the commits of other branches that the open branch does not contain, listed, and one picked. Last, the tree's
// tests run, and the settings sent, taken in, and the import undone
#include "at_terminal.h"
#include "../builds/builds.h"
#include "../code/git.h"
#include "../machine/settings_sync.h"
#include "../machine/state.h"
#include "../messages/messages.h"
#include "../tests/testing.h"
#include "../text/text.h"
#include "commands.h"

// The files of the tree's tests as the call gathers a run of them, each once. That is their paths, each ended by a 0,
// on a line grown to them up to the max that their bytes are. Also the last path put, and how many the call put
typedef struct
{
    PlatformText line;
    char last[CLI_PATH_MAX_LEN];
    unsigned int count;
} CliTerminalFiles;
// the max files of tests that one run of the tree's tests gets, and the max bytes of their paths
#define CLI_AT_TERMINAL_FILES 65536u
#define CLI_AT_TERMINAL_FILES_TEXT (1u << 22u)

int cli_at_terminal_runs(const CliAtTerminalCommandCfg *args)
{
    CliItem node;
    return cli_chain_item(&(CliCommandsMenuCfg){.word_text = args->command, .item = &node}) && node.terminal;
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
    CliTerminalFiles *found;
    int cover;
} AtTerminalCtx;
// the first word, NULL with what the command takes given where the caller gives none
EMBED_INLINE const char *at_terminal_by_name(const AtTerminalCtx *args)
{
    if ((args->count == 0u) || (args->request[0][0] == '\0'))
    {
        cli_message_put(&(CliMessageCfg){.id = "at-terminal.takes",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"command", "what"},
                                         .values = (const char *const[]){args->command, args->what},
                                         .count = 2u});
        return NULL;
    }
    return args->request[0];
}

// orior's own folder into `home`, which sized for CLI_PATH_MAX_LEN: 1, or 0 with why given
EMBED_INLINE int at_terminal_home(const AtTerminalCtx *args)
{
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = args->home))
    {
        mmgr_line_put(args->err_msg, cli_message("at-terminal.impero-cannot-find-settings"));
        return 0;
    }
    return 1;
}

// the place for the settings' sync that this machine keeps, `sync.place` in orior's own folder, into `home`, sized for
// CLI_PATH_MAX_LEN: `home`, or NULL where it keeps none
EMBED_INLINE const char *at_terminal_sync_place(const AtTerminalCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        return NULL;
    }
    CliStateEntries entries =
        cli_state_entries_alloc(&(CliStateEntriesCfg){.folder = folder, .owner = g_cli_view_owner});
    const char *const value = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = &entries, .key = CLI_SYNC_PLACE_KEY, .out = args->home, .capacity = CLI_PATH_MAX_LEN});
    cli_state_entries_release(&(CliStateEntriesCfg){.entries = &entries});
    return ((value != NULL) && (value[0] != '\0')) ? args->home : NULL;
}

// every branch, the one the tree is on marked, each with its last commit's subject, a line each
EMBED_INLINE void at_terminal_branches(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliBranches *const found = g_platform_guard->temporary_buf_alloc(sizeof(*found), g_cli_git_owner);
    if (found == NULL)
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
    g_platform_guard->buf_release(found, g_cli_git_owner);
}

// every stash with its line, a line each
EMBED_INLINE void at_terminal_stashes(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliStashes *const found = g_platform_guard->temporary_buf_alloc(sizeof(*found), g_cli_git_owner);
    if (found == NULL)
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
    g_platform_guard->buf_release(found, g_cli_git_owner);
}

// the commits of the other branches the branch open does not contain, each by its short id with its subject, a line
// each
EMBED_INLINE void at_terminal_elsewhere(const AtTerminalCtx *args)
{
    const char *root = args->root;
    CliCommits *const found = g_platform_guard->temporary_buf_alloc(sizeof(*found), g_cli_git_owner);
    if (found == NULL)
    {
        return;
    }
    EMBED_CALL(cli_git_root_file_err_msg.elsewhere, CliGitRootFileErrMsgCfg, .root = root, .found = found);
    for (unsigned int at = 0u; at < found->count; at += 1u)
    {
        const char *const id = EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                          .at = found->item[at].id);
        const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = CLI_POOL_BYTES});
        mmgr_line_put(args->out, (at > 0u) ? "\n" : "");
        mmgr_line_put_n(args->out, id, (length < 7u) ? length : 7u);
        mmgr_line_put(args->out, "  ");
        mmgr_line_put(args->out, EMBED_CALL(cli_git_text_at_table.text_get, CliGitTextAtCfg, .text_read = &found->text,
                                            .at = found->item[at].subject));
    }
    EMBED_CALL(cli_git_text.text_release, CliGitTextCfg, .text = &found->text);
    g_platform_guard->buf_release(found, g_cli_git_owner);
}

// a branch deleted, with --force where the caller gives it. The call refuses a branch whose commits no other branch
// contains, with how to delete it
EMBED_INLINE int at_terminal_branch_delete(const AtTerminalCtx *args)
{
    const char *root = args->root;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    int force = 0;
    const char *name = NULL;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const int flag =
            (cellul.eq(&(CatenaFinitaCfg){.src = args->request[at], .other = "--force", .cap = CLI_POOL_BYTES}));
        force |= flag;
        name = ((name == NULL) && !flag) ? args->request[at] : name;
    }
    name = (name != NULL) ? name : "";
    char why[4096];
    VerbaLinea refused = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root,
                   .act = force ? "delete-unmerged" : "delete", .name_read = name, .to = "", .out = out,
                   .err_msg = &refused))
    {
        return 1;
    }
    unsigned long long at = 0ULL;
    if (EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = why, .length_value = refused.at,
                   .required = "not fully merged", .size = 16ULL, .at_pointer = &at))
    {
        cli_message_put(&(CliMessageCfg){.id = "at-terminal.commits-no-other-branch",
                                         .out = err_msg,
                                         .names = (const char *const[]){"name"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
        return 0;
    }
    mmgr_line_put_n(err_msg, why, mmgr_line_ok(&refused) ? refused.at : 0ULL);
    return 0;
}

// a file of tests put among the files, after the last where it is not that one, up to the max files and their bytes
static void at_terminal_test_file(const CliTestEachCfg *args)
{
    CliTerminalFiles *const found = args->context;
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->test->file, .cap = CLI_POOL_BYTES}) + 1u;
    if (((found->count > 0u) &&
         (cellul.eq(&(CatenaFinitaCfg){.src = found->last, .other = args->test->file, .cap = CLI_POOL_BYTES}))) ||
        (found->count == CLI_AT_TERMINAL_FILES) ||
        (platform_text_size(&found->line) + size > CLI_AT_TERMINAL_FILES_TEXT))
    {
        return;
    }
    mmgr_line_put_n(&found->line.line, args->test->file, size);
    found->last[0] = '\0';
    if (size <= sizeof(found->last))
    {
        memor.cpy(&(MemoriaCfg){.dst = found->last, .src = args->test->file, .bytes = size});
    }
    found->count += 1u;
}

// the tree's tests run over the files that `found` gathered. Their paths go in a cell of their count, given back once
// the run ends
EMBED_INLINE int at_terminal_files_run(const AtTerminalCtx *args)
{
    const char *root = args->root;
    int cover = args->cover;
    VerbaLinea *out = args->out;
    VerbaLinea *err_msg = args->err_msg;
    const char *const joined = args->found->line.cell;
    const char **const files =
        mmgr_line_ok(&args->found->line.line)
            ? g_platform_guard->temporary_buf_alloc((args->found->count + 1ULL) * sizeof(const char *), g_cli_git_owner)
            : NULL;
    if (files == NULL)
    {
        mmgr_line_put(err_msg, cli_message("at-terminal.not-enough-memory-test"));
        return 0;
    }
    unsigned long long at = 0ULL;
    for (unsigned int one = 0u; one < args->found->count; one += 1u)
    {
        files[one] = joined + at;
        at += cellul.len(&(CatenaFinitaCfg){.src = joined + at, .cap = CLI_POOL_BYTES}) + 1u;
    }
    const int good = EMBED_CALL(cli_at_terminal_root.tests, CliAtTerminalRootCfg, .root = root, .supplied = files,
                                .count = args->found->count, .cover = cover, .out = out, .err_msg = err_msg);
    g_platform_guard->buf_release(files, g_cli_git_owner);
    return good;
}

// The update of every snapshot dependency of the tree's build, Maven's or Gradle's. It runs in the build's folder, and
// its output goes to the terminal as it comes. 1 where it ended with 0, else 0 with why given
EMBED_INLINE int at_terminal_snapshots(const AtTerminalCtx *args)
{
    char folder[CLI_PATH_MAX_LEN];
    char program[CLI_PATH_MAX_LEN];
    const char *flags[2] = {NULL, NULL};
    if (!EMBED_CALL(cli_builds_path_root.build_snapshots_words, CliBuildsPathRootCfg, .path = NULL, .root = args->root,
                    .folder_out = folder, .program_out = program, .flags_out = flags, .err_msg = args->err_msg))
    {
        return 0;
    }
    const char *const words[4] = {program, flags[0], flags[1], NULL};
    const PlatformStart start = {.words = words, .folder = folder, .found_on_path = 1, .err_msg = args->err_msg};
    long long code = -1LL;
    if (!platform_program_shared(&start, &code))
    {
        return 0;
    }
    if (code != 0LL)
    {
        char code_text[24];
        VerbaLinea code_line = {code_text, sizeof(code_text), 0ULL};
        mmgr_line_decimal_signed(&code_line, code);
        (void)mmgr_line_finish(&code_line);
        cli_message_put(&(CliMessageCfg){.id = "runs.program-exit-code",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"program", "code"},
                                         .values = (const char *const[]){program, code_text},
                                         .count = 2u});
        return 0;
    }
    mmgr_line_put(args->out, cli_message("builds.snapshots-up-to-date"));
    mmgr_line_ch(args->out, '\n');
    return 1;
}

// The commands of the terminal that act in the tree: its git, its snapshots and its tests. The settings' sync acts in
// orior's own folder
static const char *const s_at_terminal_of_tree[20] = {"push",
                                                      "pull",
                                                      "branches",
                                                      "new-branch",
                                                      "branch-checkout",
                                                      "branch-merge",
                                                      "branch-rebase",
                                                      "branch-rename",
                                                      "branch-delete",
                                                      "stash",
                                                      "view-stash",
                                                      "stash-apply",
                                                      "stash-pop",
                                                      "stash-drop",
                                                      "cherry-pick",
                                                      "update-snapshots",
                                                      "run-tests",
                                                      "cover-tests",
                                                      "test-run",
                                                      "test-cover"};

// 1 where `command` is one of s_at_terminal_of_tree
EMBED_INLINE int at_terminal_of_tree(const AtTerminalCtx *args)
{
    int of_tree = 0;
    for (unsigned int at = 0u; (at < 20u) && !of_tree; at += 1u)
    {
        of_tree = cellul.eq(
            &(CatenaFinitaCfg){.src = args->command, .other = s_at_terminal_of_tree[at], .cap = CLI_POOL_BYTES});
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
    if ((root == NULL) && EMBED_CALL(at_terminal_of_tree, AtTerminalCtx, .command = args->command))
    {
        mmgr_line_put(err_msg, cli_message("root.no-folder-open"));
        return 0;
    }
    const char *const first = (count > 0u) ? args->request[0] : "";
    static char s_words[4096];
    VerbaLinea words = {s_words, sizeof(s_words), 0ULL};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&words, (at > 0u) ? " " : "");
        mmgr_line_put(&words, args->request[at]);
    }
    (void)mmgr_line_finish(&words);
    const char *name = NULL;
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "push", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(cli_git_root_out_count_err_msg.push, CliGitRootOutCountErrMsgCfg, .root = root, .out = out,
                          .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "pull", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(cli_git_root_out_count_err_msg.pull, CliGitRootOutCountErrMsgCfg, .root = root, .out = out,
                          .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branches", .cap = CLI_POOL_BYTES}))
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
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_acts[act][0], .cap = CLI_POOL_BYTES}))
        {
            name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                              .count = count,
                              .what = cli_message((act == 0u) ? "at-terminal.new-branch-name" : "at-terminal.branch"),
                              .err_msg = err_msg);
            return (name != NULL) &&
                   EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root, .act = s_acts[act][1],
                              .name_read = name, .to = "", .out = out, .err_msg = err_msg);
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branch-rename", .cap = CLI_POOL_BYTES}))
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                          .count = count, .what = cli_message("at-terminal.branch"), .err_msg = err_msg);
        if ((name != NULL) && (count < 2u))
        {
            mmgr_line_put(err_msg, cli_message("at-terminal.branch-rename-needs-branch"));
            return 0;
        }
        return (name != NULL) &&
               EMBED_CALL(cli_git_root_out.branch_act, CliGitRootOutCfg, .root = root, .act = "rename",
                          .name_read = name, .to = args->request[1], .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "branch-delete", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(at_terminal_branch_delete, AtTerminalCtx, .root = root, .request = args->request,
                          .count = count, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "stash", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(cli_git_root_out_message.stash_act, CliGitRootOutMessageCfg, .root = root, .act = "push",
                          .name_read = "", .message = s_words, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "view-stash", .cap = CLI_POOL_BYTES}))
    {
        EMBED_CALL(at_terminal_stashes, AtTerminalCtx, .root = root, .out = out);
        return 1;
    }
    static const char *const s_stashes[3][2] = {{"stash-apply", "apply"}, {"stash-pop", "pop"}, {"stash-drop", "drop"}};
    for (unsigned int act = 0u; act < 3u; act += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = s_stashes[act][0], .cap = CLI_POOL_BYTES}))
        {
            name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                              .count = count, .what = cli_message("at-terminal.stash"), .err_msg = err_msg);
            return (name != NULL) && EMBED_CALL(cli_git_root_out_message.stash_act, CliGitRootOutMessageCfg,
                                                .root = root, .act = s_stashes[act][1], .name_read = name,
                                                .message = "", .out = out, .err_msg = err_msg);
        }
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "cherry-pick", .cap = CLI_POOL_BYTES}))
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
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "update-snapshots", .cap = CLI_POOL_BYTES}))
    {
        return EMBED_CALL(at_terminal_snapshots, AtTerminalCtx, .root = root, .out = out, .err_msg = err_msg);
    }
    const int cover =
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "cover-tests", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-cover", .cap = CLI_POOL_BYTES}));
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "run-tests", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "cover-tests", .cap = CLI_POOL_BYTES})))
    {
        static CliTerminalFiles s_found;
        platform_text_begun(&s_found.line, CLI_AT_TERMINAL_FILES_TEXT + 1ULL, platform_place_g_cli_git_owner,
                            PLATFORM_TIER_TEMPORARY);
        s_found.last[0] = '\0';
        s_found.count = 0u;
        EMBED_CALL(cli_testing_root.tests_find, CliTestingRootCfg, .root = root, .each = at_terminal_test_file,
                   .context = &s_found);
        const int good = EMBED_CALL(at_terminal_files_run, AtTerminalCtx, .root = root, .found = &s_found,
                                    .cover = cover, .out = out, .err_msg = err_msg);
        platform_text_ended(&s_found.line);
        return good;
    }
    if ((cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-run", .cap = CLI_POOL_BYTES})) ||
        (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "test-cover", .cap = CLI_POOL_BYTES})))
    {
        if (count == 0u)
        {
            cli_message_put(&(CliMessageCfg){.id = "at-terminal.needs-tests-test-files",
                                             .out = err_msg,
                                             .names = (const char *const[]){"command"},
                                             .values = (const char *const[]){args->command},
                                             .count = 1u});
            return 0;
        }
        return EMBED_CALL(cli_at_terminal_root.tests, CliAtTerminalRootCfg, .root = root, .supplied = args->request,
                          .count = count, .cover = cover, .out = out, .err_msg = err_msg);
    }
    char home[CLI_PATH_MAX_LEN];
    // An export or an import with no file or folder takes the place that this machine saved as `sync.place`
    char placed[CLI_PATH_MAX_LEN];
    const int sync_export =
        cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.export", .cap = CLI_POOL_BYTES});
    const int sync_import =
        cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.import", .cap = CLI_POOL_BYTES});
    const char *const saved = ((sync_export || sync_import) && ((count == 0u) || (args->request[0][0] == '\0')))
                                  ? EMBED_CALL(at_terminal_sync_place, AtTerminalCtx, .home = placed)
                                  : NULL;
    const char *const *const request = (saved != NULL) ? &saved : args->request;
    const unsigned int given = (saved != NULL) ? 1u : count;
    if (sync_export)
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = request,
                          .count = given, .what = cli_message("at-terminal.settings-destination"), .err_msg = err_msg);
        return (name != NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_settings_sync_home_to.send, CliSettingsSyncHomeToCfg, .home = home, .to = name,
                          .out = out, .err_msg = err_msg);
    }
    if (sync_import)
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = request,
                          .count = given, .what = cli_message("at-terminal.settings-source"), .err_msg = err_msg);
        return (name != NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_at_terminal_count.take, CliAtTerminalCountCfg, .home = home, .from = name,
                          .chosen = request + 1, .count = given - 1u, .out = out, .err_msg = err_msg);
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->command, .other = "sync.undo", .cap = CLI_POOL_BYTES}))
    {
        name = EMBED_CALL(at_terminal_by_name, AtTerminalCtx, .command = args->command, .request = args->request,
                          .count = count, .what = cli_message("at-terminal.import"), .err_msg = err_msg);
        return (name != NULL) && EMBED_CALL(at_terminal_home, AtTerminalCtx, .home = home, .err_msg = err_msg) &&
               EMBED_CALL(cli_at_terminal.undo, CliAtTerminalCfg, .home = home, .id = name, .out = out,
                          .err_msg = err_msg);
    }
    // a command of the catalog that the terminal does not run is the window's, and the refusal names the window
    CliItem node;
    const int windows =
        cli_chain_item(&(CliCommandsMenuCfg){.word_text = args->command, .item = &node}) && !node.terminal;
    cli_message_put(&(CliMessageCfg){.id = windows ? "at-terminal.runs-window" : "at-terminal.no-part-imp",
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
                   .value_out = telemetry, .capacity = sizeof(telemetry)) &&
        (telemetry[0] != '\0'))
    {
        char text[CLI_NAME_MAX_LEN * 2u];
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, "command ");
        mmgr_line_put(&line, args->command);
        mmgr_line_put(&line, none ? " terminal none\n" : (ran ? " terminal ran\n" : " terminal refused\n"));
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
                   .length = mmgr_line_finish(&line));
    }
    return ran;
}
