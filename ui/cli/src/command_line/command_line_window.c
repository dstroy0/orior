// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// command_line_window.c: the command line of the window's program, and the tree that the window opens on. The command
// line runs first, and the call records the window that it leaves to open. The machine's own programs are in reach from
// inside a sandbox. Every process that the window starts stays under it. The call finds the tree, opens the interface,
// and watches the tree. It ends the servers, sessions and processes as the window ends.
//
// The call notes a batch that the watch takes among the tree's runs, and walks it into the tree's branches. It passes
// it to the servers on the watch's own thread, which takes the next batch once they finish. A file that git leaves out,
// as it does a build's output, shows in the tree, and the check passes over it.
#include "../text/sort.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

#include "../code/git.h"
#include "../../../../includes/code/symbols.h"
#include "../comms/link.h"
#include "../../../../includes/debug/debug.h"
#include "../editor/files.h"
#include "../editor/watch.h"
#include "../machine/host.h"
#include "../../../../includes/machine/reach.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/plugins/plugins.h"
#include "../remote/remote_mode.h"
#include "../runs/qry.h"
#include "../scripts/scripts.h"
#include "../../../../includes/servers/servers.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/toolchains/toolchains.h"
#include "embed_atomic.h"
#include "../../../../includes/pool/pool.h"

// The window's command line: what the words came to, whether a tree is open, and its path. Then whether the tree is a
// far host's, in the remote mode. The window's thread writes the outcome before it starts another thread. It writes
// the root only while `rooted` is 0, and it stores `rooted` after the root. A reader loads `rooted` before it reads the
// root. The end clears the root after it stops each thread that reads it
typedef struct
{
    CliOutcome outcome;
    embed_atomic_u32 rooted;
    char root[CLI_PATH_MAX_LEN];
    embed_atomic_u32 remote;
} CliCommandLineWindow;

static CliCommandLineWindow s_window;

typedef struct
{
    const VerbaLinea *err_msg;
} CliCommandLineWindowCtx;

// a line of the errors, with `orior: ` before the written text
EMBED_INLINE void window_err(const CliCommandLineWindowCtx *args)
{
    char text[CLI_ERR_MSG_MAX_LEN + 8u];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "orior: ");
    mmgr_line_put_n(&line, args->err_msg->out, mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

int cli_command_line_window(const CliCommandLineWindowCfg *args)
{
    // the args->window runs no main of orior's and enters here first: the pool every later call takes from starts here
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_command_line_catalog_alloc();
    static const char *s_words[CLI_LAUNCH_ARGS];
    const unsigned int count = EMBED_CALL(cli_capacity_count_internal.arguments, CliCapacityCountCtx, .count_i32 = 0,
                                          .supplied = NULL, .words_read = s_words, .capacity_u32 = CLI_LAUNCH_ARGS);
    if (count == 0u)
    {
        cli_console_let_go();
        memor.set(&(MemoriaCfg){.dst = &s_window.outcome, .val = 0, .bytes = sizeof(s_window.outcome)});
        s_window.outcome.window = 1;
        *args->window = 1;
        return 0;
    }
    EMBED_CALL(cli_command_line_input.run, CliCommandLineInputCfg, .supplied = s_words, .count = count,
               .outcome = &s_window.outcome);
    *args->window = s_window.outcome.window;
    return s_window.outcome.code;
}

// two paths in the order of their bytes
static int window_path_order(const void *one, const void *other)
{
    return EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = *(const char *const *)one,
                      .other_pointer = *(const char *const *)other);
}

// On the watch's thread. Each file written goes to the tree's runs, and a lost batch marks them. Then the files go in
// order, each once, without those git leaves out. They go into the tree's branches, and to the servers and the tree's
// check
static void window_watch_take(const CliWatchBatchCfg *args)
{
    const char *const root = cli_command_line_root();
    if (args->lost)
    {
        EMBED_CALL(cli_qry_out_root.runs_lose, CliQryOutRootCfg, .root = root);
    }
    // the explorer lists its folders again on the window's thread, as entries came and went
    if ((args->folders->count != 0u) || args->lost)
    {
        cli_files_explorer_stale();
    }
    // The Search pane searches again, and the Git pane's graph and the Changes read again, as files git sees change
    if (args->git || args->lost)
    {
        EMBED_CALL(cli_search_pane.stale, CliSearchPaneCfg, .at = 0u);
        EMBED_CALL(cli_git_log.stale, CliGitLogCfg, .at = 0u);
        EMBED_CALL(cli_changes.stale, CliGitChangesCfg, .at = 0u);
    }
    // Each file written goes to the tree's runs, and its bytes count toward the window's own copy of the paths
    const unsigned int files = args->files->count;
    unsigned long long text_bytes = 0ULL;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        char written[CLI_PATH_MAX_LEN];
        (void)EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = args->files, .index = at,
                         .path_out = written);
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = written, .cap = CLI_PATH_MAX_LEN});
        EMBED_CALL(cli_qry_path_root.run_write, CliQryPathRootCfg, .root = root, .path = written, .length = length);
        text_bytes += length + 1ULL;
    }
    const unsigned long long list_bytes = (unsigned long long)files * sizeof(const char *);
    unsigned char *const cell =
        (files != 0u) ? g_platform_guard->temporary_buf_alloc(list_bytes + text_bytes, g_cli_command_line_owner) : NULL;
    if (cell == NULL)
    {
        return;
    }
    // the paths' list lies first in the cell, which keeps it aligned, and the paths after it
    const char **const path = (const char **)(void *)cell;
    char *const text = (char *)(cell + list_bytes);
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        (void)EMBED_CALL(cli_files_view_read.at, CliFilesViewCfg, .view = args->files, .index = at,
                         .path_out = text + used);
        path[at] = text + used;
        used += cellul.len(&(CatenaFinitaCfg){.src = text + used, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
    }
    EMBED_CALL(cli_sort, CliSortCfg, .base = path, .count = files, .size = sizeof(path[0]), .order = window_path_order);
    unsigned int unique = 0u;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        const int again =
            (unique > 0u) &&
            cellul.eq(&(CatenaFinitaCfg){.src = path[unique - 1u], .other = path[at], .cap = CLI_PATH_MAX_LEN});
        if (!again && EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = root, .path = path[at]))
        {
            path[unique] = path[at];
            unique += 1u;
        }
    }
    if (unique > 0u)
    {
        EMBED_CALL(cli_symbols_root.tree_branches_walk, CliSymbolsRootCfg, .root = root, .paths = path,
                   .count = unique);
        EMBED_CALL(cli_servers_root_sink_count.change, CliServersRootSinkCountCfg, .root = root, .files = path,
                   .count = unique);
    }
    g_platform_guard->buf_release(cell, g_cli_command_line_owner);
}

// The remote mode begun where ORIOR_REMOTE names a far tree as `user@host:folder`, `docker:container:folder`,
// `wsl:distribution:folder` or `local:folder`. The window's tree is then that folder, and the far imp holds it open.
// ORIOR_REMOTE_IMP names the far imp, and `imp` is its name where it names none. 1 where the mode began, and 0 where
// ORIOR_REMOTE names none or the mode did not begin, with why written
static int window_remote_begun(VerbaLinea *err_msg)
{
    char named[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_REMOTE",
                    .value_out = named, .capacity = sizeof(named)))
    {
        return 0;
    }
    CliLinkAddress address;
    if (!EMBED_CALL(cli_link_text.address_parse, CliLinkTextCfg, .text = named, .address_out = &address,
                    .err_msg = err_msg))
    {
        return 0;
    }
    // over ssh the name is `user@host`, and the other ways name the container or the distribution alone
    const int ssh = (address.way == CLI_LINK_SSH);
    const char *const at =
        ssh ? cellul.chr(&(CatenaFinitaCfg){.src = address.name, .cap = sizeof(address.name), .byte = '@'}) : NULL;
    if (ssh && (at == NULL))
    {
        mmgr_line_put(err_msg, cli_message("command-line-window.type-remote-folder-user"));
        return 0;
    }
    char user[CLI_NAME_MAX_LEN];
    VerbaLinea user_line = {user, sizeof(user), 0ULL};
    // the '@' that chr found is inside the name, past its start
    mmgr_line_put_n(&user_line, address.name, ssh ? (unsigned long long)(at - address.name) : 0ULL);
    char program[CLI_PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_REMOTE_IMP",
                    .value_out = program, .capacity = sizeof(program)))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = program, .src = "imp", .cap = sizeof(program)});
    }
    char command[CLI_PATH_MAX_LEN * 2u];
    VerbaLinea command_line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&command_line, program);
    mmgr_line_put(&command_line, " sessions remote-serve ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = address.folder,
               .size = cellul.len(&(CatenaFinitaCfg){.src = address.folder, .cap = sizeof(address.folder)}),
               .out = &command_line);
    // A line's finish gives 0 for an empty line as for a full one, and a container or a distribution has no user.
    // Thus the check reads whether each write fit
    if (!mmgr_line_ok(&user_line) || !mmgr_line_ok(&command_line))
    {
        mmgr_line_put(err_msg, cli_message("command-line-window.remote-folder-too-long"));
        return 0;
    }
    (void)mmgr_line_finish(&user_line);
    (void)mmgr_line_finish(&command_line);
    // The read of the address gives a folder that is never empty and is shorter than a path's room. Thus the root of
    // the same room holds it whole
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_window.root, .src = address.folder, .cap = sizeof(s_window.root)});
    if (!EMBED_CALL(cli_remote_mode_begun, CliRemoteModeCfg, .host = ssh ? at + 1 : address.name, .user = user,
                    .command = command, .program = program, .folder = address.folder, .way = address.way,
                    .err_msg = err_msg))
    {
        return 0;
    }
    // The window starts no program on this machine in the remote mode, and each start refuses at once with why
    platform_programs_closed();
    EMBED_ATOMIC_STORE(&s_window.rooted, 1u);
    EMBED_ATOMIC_STORE(&s_window.remote, 1u);
    return 1;
}

int cli_command_line_remote(void)
{
    return EMBED_ATOMIC_LOAD(&s_window.remote) != 0u;
}

void cli_command_line_tree_begin(void (*woken)(void))
{
    char error[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {error, sizeof(error), 0ULL};
    // inside a Flatpak's sandbox the machine's own programs run on the machine
    if (EMBED_CALL(cli_host_into.prepare, CliHostIntoCfg, .err_msg = &err_msg) == -1LL)
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    // every process the window starts is under it, and ends with it
    (void)cli_container_init();
    err_msg.at = 0ULL;
    // A window on a far tree holds no tree of this machine. The far host's imp holds the tree, its watch and its
    // servers, and the window keeps only its interface
    if (window_remote_begun(&err_msg))
    {
        err_msg.at = 0ULL;
        if (!cli_reach_open(&(CliReachCfg){.root = cli_command_line_root(), .woken = woken, .err_msg = &err_msg}))
        {
            EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
        }
        return;
    }
    if (err_msg.at != 0ULL)
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    char found[CLI_PATH_MAX_LEN];
    const char *root = NULL;
    if (s_window.outcome.has_root)
    {
        root = s_window.outcome.root;
    }
    else if (EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = found))
    {
        root = found;
    }
    const unsigned long long size =
        (root != NULL) ? (cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN}) + 1ULL) : 0ULL;
    const int rooted = (root != NULL) && (size <= sizeof(s_window.root));
    if (rooted)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_window.root, .src = root, .bytes = size});
        EMBED_ATOMIC_STORE(&s_window.rooted, 1u);
        EMBED_CALL(cli_toolchains_root.set_tree, CliToolchainsRootCfg, .root = s_window.root);
        EMBED_CALL(cli_plugins_root.set_tree, CliPluginsRootCfg, .root = s_window.root);
        EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = s_window.root);
    }
    err_msg.at = 0ULL;
    if (!cli_reach_open(&(CliReachCfg){.root = cli_command_line_root(), .woken = woken, .err_msg = &err_msg}))
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    if (rooted)
    {
        EMBED_CALL(cli_watch.start, CliWatchCfg, .root = s_window.root, .take = window_watch_take, .context = NULL);
    }
}

void cli_command_line_tree_end(void)
{
    if (EMBED_ATOMIC_LOAD(&s_window.remote) != 0u)
    {
        cli_remote_mode_ended();
        EMBED_ATOMIC_STORE(&s_window.remote, 0u);
    }
    cli_watch_stop();
    // a language server impero started ends with it: on Windows a child outlives its parent
    cli_reach_forget();
    cli_servers_stop_all();
    cli_debug_stop_all();
    cli_container_members_end();
    cli_reach_close();
    EMBED_ATOMIC_STORE(&s_window.rooted, 0u);
    EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = NULL);
    s_window.root[0] = '\0';
}

const char *cli_command_line_root(void)
{
    return (EMBED_ATOMIC_LOAD(&s_window.rooted) != 0u) ? s_window.root : NULL;
}

const char *cli_command_line_tree_name(void)
{
    if (EMBED_ATOMIC_LOAD(&s_window.rooted) == 0u)
    {
        return "";
    }
    return s_window.root +
           EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = s_window.root,
                      .at = cellul.len(&(CatenaFinitaCfg){.src = s_window.root, .cap = CLI_PATH_MAX_LEN}),
                      .set = "/\\");
}

const CliOutcome *cli_command_line_launched(void)
{
    return &s_window.outcome;
}
