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
#include "../../../../includes/base/sort/sort.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "save_commands.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/debug/debug.h"
#include "../../../../includes/develop/servers/servers.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/machine/reach.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/git.h"
#include "../comms/link.h"
#include "../editor/files.h"
#include "../editor/watch.h"
#include "../machine/host.h"
#include "../remote/remote_mode.h"
#include "../runs/qry.h"
#include "../scripts/scripts.h"
#include "embed_atomic.h"

// The window's command line: what the words came to, whether a tree is open, and its path. Then whether the tree is a
// far host's, in the remote mode. The window's thread writes the outcome before it starts another thread. It writes
// the root only while `rooted` is 0, and it stores `rooted` after the root. A reader loads `rooted` before it reads the
// root. The end clears the root after it stops each thread that reads it.
//
// `woken` wakes the window from another thread, EMBED_NULL for none
typedef struct
{
    Outcome outcome;
    embed_atomic_u32 rooted;
    char root[PATH_MAX_LEN];
    embed_atomic_u32 remote;
    void (*woken)(void);
} CliCommandLineWindow;

static CliCommandLineWindow s_window;

typedef struct
{
    const VerbaLinea *err_msg;
} CliCommandLineWindowCtx;

// a line of the errors, with `orior: ` before the written text
EMBED_INLINE void window_err(const CliCommandLineWindowCtx *args)
{
    char text[ERR_MSG_MAX_LEN + 8u];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "orior: ");
    mmgr_line_put_n(&line, args->err_msg->out, mmgr_line_ok(args->err_msg) ? args->err_msg->at : 0ULL);
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = text,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

int command_line_window(const CommandLineWindowCfg *args)
{
    // the args->window runs no main of orior's and enters here first: the pool every later call takes from starts here
    (void)pool_made(POOL_BYTES);
    command_line_catalog_alloc();
    static const char *s_words[LAUNCH_ARGS];
    const unsigned int count = EMBED_CALL(capacity_count_internal.arguments, CapacityCountCtx, .count_i32 = 0,
                                          .supplied = EMBED_NULL, .words_read = s_words, .capacity_u32 = LAUNCH_ARGS);
    if (count == 0u)
    {
        console_let_go();
        memor.set(&(MemoriaCfg){.dst = &s_window.outcome, .val = 0, .bytes = EMBED_SIZEOF(s_window.outcome)});
        s_window.outcome.window = 1;
        *args->window = 1;
        return 0;
    }
    EMBED_CALL(command_line_input.run, CommandLineInputCfg, .supplied = s_words, .count = count,
               .outcome = &s_window.outcome);
    *args->window = s_window.outcome.window;
    return s_window.outcome.code;
}

// two paths in the order of their bytes
static int window_path_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = *(const char *const *)one,
                      .other_pointer = *(const char *const *)other);
}

// On the watch's thread. Each file written goes to the tree's runs, and a lost batch marks them. Then the files go in
// order, each once, without those git leaves out. They go into the tree's branches, and to the servers and the tree's
// check
static void window_watch_take(const CliWatchBatchCfg *args)
{
    const char *const root = command_line_root();
    if (args->lost)
    {
        EMBED_CALL(cli_qry_out_root.runs_lose, CliQryOutRootCfg, .root = root);
    }
    // the explorer lists its folders again on the window's thread, as entries came and went
    if ((args->folders->count != 0u) || args->lost)
    {
        cli_files_explorer_stale();
    }
    // each open file that changed goes into its view on the window's thread
    if ((args->files->count != 0u) || args->lost)
    {
        cli_save_commands_disk_changed();
        if (s_window.woken != EMBED_NULL)
        {
            s_window.woken();
        }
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
        char written[PATH_MAX_LEN];
        (void)EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = args->files, .index = at, .path_out = written);
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = written, .cap = PATH_MAX_LEN});
        EMBED_CALL(cli_qry_path_root.run_write, CliQryPathRootCfg, .root = root, .path = written, .length = length);
        text_bytes += length + 1ULL;
    }
    const unsigned long long list_bytes = (unsigned long long)files * EMBED_SIZEOF(const char *);
    unsigned char *const cell =
        (files != 0u) ? g_platform_guard->temporary_buf_alloc(list_bytes + text_bytes, g_command_line_owner)
                      : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the paths' list lies first in the cell, which keeps it aligned, and the paths after it
    const char **const path = (const char **)(void *)cell;
    char *const text = (char *)(cell + list_bytes);
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        (void)EMBED_CALL(cli_files_view_read.at, FilesViewCfg, .view = args->files, .index = at,
                         .path_out = text + used);
        path[at] = text + used;
        used += cellul.len(&(CatenaFinitaCfg){.src = text + used, .cap = PATH_MAX_LEN}) + 1ULL;
    }
    EMBED_CALL(sort_records, SortRecordsCfg, .base = path, .count = files, .size = EMBED_SIZEOF(path[0]),
               .order = window_path_order);
    unsigned int unique = 0u;
    for (unsigned int at = 0u; at < files; at += 1u)
    {
        const int again =
            (unique > 0u) &&
            cellul.eq(&(CatenaFinitaCfg){.src = path[unique - 1u], .other = path[at], .cap = PATH_MAX_LEN});
        if (!again && EMBED_CALL(files_root_path.track, FilesRootPathCfg, .root = root, .path = path[at]))
        {
            path[unique] = path[at];
            unique += 1u;
        }
    }
    if (unique > 0u)
    {
        EMBED_CALL(symbols_root.tree_branches_walk, SymbolsRootCfg, .root = root, .paths = path, .count = unique);
        EMBED_CALL(servers_root_sink_count.change, ServersRootSinkCountCfg, .root = root, .files = path,
                   .count = unique);
    }
    g_platform_guard->buf_release(cell, g_command_line_owner);
}

// The remote mode begun where ORIOR_REMOTE names a far tree as `user@host:folder`, `docker:container:folder`,
// `wsl:distribution:folder` or `local:folder`. The window's tree is then that folder, and the far imp holds it open.
// ORIOR_REMOTE_IMP names the far imp, and `imp` is its name where it names none. 1 where the mode began, and 0 where
// ORIOR_REMOTE names none or the mode did not begin, with why written
static int window_remote_begun(VerbaLinea *err_msg)
{
    char named[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_REMOTE",
                    .value_out = named, .capacity = EMBED_SIZEOF(named)))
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
        ssh ? cellul.chr(&(CatenaFinitaCfg){.src = address.name, .cap = EMBED_SIZEOF(address.name), .byte = '@'})
            : EMBED_NULL;
    if (ssh && (at == EMBED_NULL))
    {
        mmgr_line_put(err_msg, command_line_message("command-line-window.type-remote-folder-user"));
        return 0;
    }
    char user[NAME_MAX_LEN];
    VerbaLinea user_line = {user, EMBED_SIZEOF(user), 0ULL};
    // the '@' that chr found is inside the name, past its start
    mmgr_line_put_n(&user_line, address.name, ssh ? (unsigned long long)(at - address.name) : 0ULL);
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx, .name = "ORIOR_REMOTE_IMP",
                    .value_out = program, .capacity = EMBED_SIZEOF(program)))
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = program, .src = "imp", .cap = EMBED_SIZEOF(program)});
    }
    char command[PATH_MAX_LEN * 2u];
    VerbaLinea command_line = {command, EMBED_SIZEOF(command), 0ULL};
    mmgr_line_put(&command_line, program);
    mmgr_line_put(&command_line, " sessions remote-serve ");
    EMBED_CALL(cli_link_text_size.quote, CliLinkTextSizeCfg, .text = address.folder,
               .size = cellul.len(&(CatenaFinitaCfg){.src = address.folder, .cap = EMBED_SIZEOF(address.folder)}),
               .out = &command_line);
    // A line's finish gives 0 for an empty line as for a full one, and a container or a distribution has no user.
    // Thus the check reads whether each write fit
    if (!mmgr_line_ok(&user_line) || !mmgr_line_ok(&command_line))
    {
        mmgr_line_put(err_msg, command_line_message("command-line-window.remote-folder-too-long"));
        return 0;
    }
    (void)mmgr_line_finish(&user_line);
    (void)mmgr_line_finish(&command_line);
    // The read of the address gives a folder that is never empty and is shorter than a path's room. Thus the root of
    // the same room holds it whole
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = s_window.root, .src = address.folder, .cap = EMBED_SIZEOF(s_window.root)});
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

int command_line_remote(void)
{
    return EMBED_ATOMIC_LOAD(&s_window.remote) != 0u;
}

void command_line_tree_begin(void (*woken)(void))
{
    s_window.woken = woken;
    char error[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {error, EMBED_SIZEOF(error), 0ULL};
    // inside a Flatpak's sandbox the machine's own programs run on the machine
    if (EMBED_CALL(cli_host_into.prepare, CliHostIntoCfg, .err_msg = &err_msg) == -1LL)
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    // every process the window starts is under it, and ends with it
    (void)container_init();
    err_msg.at = 0ULL;
    // A window on a far tree holds no tree of this machine. The far host's imp holds the tree, its watch and its
    // servers, and the window keeps only its interface
    if (window_remote_begun(&err_msg))
    {
        err_msg.at = 0ULL;
        if (!reach_open(&(ReachCfg){.root = command_line_root(), .woken = woken, .err_msg = &err_msg}))
        {
            EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
        }
        return;
    }
    if (err_msg.at != 0ULL)
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    char found[PATH_MAX_LEN];
    const char *root = EMBED_NULL;
    if (s_window.outcome.has_root)
    {
        root = s_window.outcome.root;
    }
    else if (EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = found))
    {
        root = found;
    }
    const unsigned long long size =
        (root != EMBED_NULL) ? (cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}) + 1ULL) : 0ULL;
    const int rooted = (root != EMBED_NULL) && (size <= EMBED_SIZEOF(s_window.root));
    if (rooted)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_window.root, .src = root, .bytes = size});
        EMBED_ATOMIC_STORE(&s_window.rooted, 1u);
        EMBED_CALL(toolchains_root.set_tree, ToolchainsRootCfg, .root = s_window.root);
        EMBED_CALL(plugins_root.set_tree, PluginsRootCfg, .root = s_window.root);
        EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = s_window.root);
    }
    err_msg.at = 0ULL;
    if (!reach_open(&(ReachCfg){.root = command_line_root(), .woken = woken, .err_msg = &err_msg}))
    {
        EMBED_CALL(window_err, CliCommandLineWindowCtx, .err_msg = &err_msg);
    }
    if (rooted)
    {
        EMBED_CALL(cli_watch.start, CliWatchCfg, .root = s_window.root, .take = window_watch_take,
                   .context = EMBED_NULL);
    }
}

void command_line_tree_end(void)
{
    if (EMBED_ATOMIC_LOAD(&s_window.remote) != 0u)
    {
        cli_remote_mode_ended();
        EMBED_ATOMIC_STORE(&s_window.remote, 0u);
    }
    cli_watch_stop();
    // a language server impero started ends with it: on Windows a child outlives its parent
    reach_forget();
    servers_stop_all();
    debug_stop_all();
    container_members_end();
    reach_close();
    EMBED_ATOMIC_STORE(&s_window.rooted, 0u);
    EMBED_CALL(cli_scripts_tree.set_tree, CliScriptsTreeCfg, .root = EMBED_NULL);
    s_window.root[0] = '\0';
}

const char *command_line_root(void)
{
    return (EMBED_ATOMIC_LOAD(&s_window.rooted) != 0u) ? s_window.root : EMBED_NULL;
}

const char *command_line_tree_name(void)
{
    if (EMBED_ATOMIC_LOAD(&s_window.rooted) == 0u)
    {
        return "";
    }
    return s_window.root + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = s_window.root,
                                      .at = cellul.len(&(CatenaFinitaCfg){.src = s_window.root, .cap = PATH_MAX_LEN}),
                                      .set = "/\\");
}

const Outcome *command_line_launched(void)
{
    return &s_window.outcome;
}
