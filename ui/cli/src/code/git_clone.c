// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// git_clone.c: a folder made a repository, and a repository cloned into a folder of its own, each line of git's
// progress reported as it comes
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/machine/net.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "git_internal.h"

#define CLI_GIT_PROGRESS 4096u
// A line of git's progress as the call reads it, and the first line that git marked fatal
typedef struct
{
    char line[CLI_GIT_PROGRESS];
    unsigned long long length;
    char fatal[CLI_GIT_PROGRESS];
    int has_fatal;
    void (*progress_line)(const EachLineEndedCfg *args);
    void *context;
} CliProgress;
// the max bytes of the PATH a clone runs with, and of a line of git's progress
#define CLI_GIT_RUN_PATH (1u << 15u)

int cli_git_clone_parent(const CliGitErrMsgFolderCfg *args)
{
    return EMBED_CALL(query_name_value_internal.environment_read, QueryNameValueCtx,
                      .name = system_facts()->home_variable, .value_out = args->folder, .capacity = PATH_MAX_LEN) ||
           EMBED_CALL(path_capacity_internal.folder_current, PathCapacityCtx, .path_out = args->folder,
                      .capacity_bytes = PATH_MAX_LEN);
}

int cli_git_opened_parent(const CliGitErrMsgFolderCfg *args)
{
    char home[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = home))
    {
        return 0;
    }
    VerbaLinea line = {args->folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, home);
    mmgr_line_put(&line, "/repositories");
    return mmgr_line_finish(&line) != 0ULL;
}

int cli_git_init(const CliGitOutCfg *args)
{
    static const char *const s_init[1] = {"init"};
    char git[PATH_MAX_LEN];
    VerbaLinea line = {git, EMBED_SIZEOF(git), 0ULL};
    mmgr_line_put(&line, args->folder_read);
    mmgr_line_put(&line, "/.git");
    if ((mmgr_line_finish(&line) != 0ULL) &&
        (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = git) ||
         EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = git)))
    {
        command_line_message_put(&(MessageCfg){.id = "git-clone.repository-already",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"folder_read"},
                                               .values = (const char *const[]){args->folder_read},
                                               .count = 1u});
        return 0;
    }
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->folder_read,
                      .request = s_init, .count = 1u, .out = args->out, .err_msg = args->err_msg);
}

int cli_git_clone_folder(const CliGitErrMsgFolderCfg *args)
{
    const char *from = args->url;
    const char *to = args->url + cellul.len(&(CatenaFinitaCfg){.src = args->url, .cap = POOL_BYTES});
    EMBED_CALL(cli_git_from_internal.trim, CliGitFromCtx, .from = &from, .to = &to);
    to = from + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = from,
                           .at = (unsigned long long)(to - from), .set = "/\\");
    if (((to - from) >= 4) && (memor.cmp(&(MemoriaCfg){.src = to - 4, .other = ".git", .bytes = 4u}) == 0))
    {
        to -= 4;
    }
    const char *name = to;
    name = from + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = from,
                             .at = (unsigned long long)(name - from), .set = "/\\:");
    const unsigned long long length = (unsigned long long)(to - name);
    if ((length == 0ULL) || ((length == 1ULL) && (name[0] == '.')) ||
        ((length == 2ULL) && (name[0] == '.') && (name[1] == '.')))
    {
        command_line_message_put(&(MessageCfg){.id = "git-clone.not-repository",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url"},
                                               .values = (const char *const[]){args->url},
                                               .count = 1u});
        return 0;
    }
    VerbaLinea line = {args->folder, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->parent);
    mmgr_line_ch(&line, '/');
    mmgr_line_put_n(&line, name, length);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        command_line_message_put(&(MessageCfg){.id = "git-clone.folder-s-path-too",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"url"},
                                               .values = (const char *const[]){args->url},
                                               .count = 1u});
        return 0;
    }
    return 1;
}

// whether a folder contains anything, counted as the call passes its entries
static void cli_folder_entry_count(const EachNameIsFolderCfg *args)
{
    void *context = args->context;
    *(int *)context = 1;
}

typedef struct
{
    const char *path;
    char *program;
    CliProgress *progress;
    int ended;
} GitCloneCtx;
// git found in the folders of the PATH `path` names, its full path into `program`: 1, or 0 where none contains it
EMBED_INLINE int cli_git_on(const GitCloneCtx *args)
{
    const char *path = args->path;
    const char between[2] = {system_facts()->list_separator, '\0'};
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
    for (unsigned long long from = 0ULL; from <= size;)
    {
        // each folder of the PATH, to the next separator or to the PATH's end
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = path,
                                                   .at = from, .size = size, .set = between);
        VerbaLinea line = {args->program, PATH_MAX_LEN, 0ULL};
        mmgr_line_put_n(&line, path + from, stop - from);
        mmgr_line_put(&line, "/git");
        mmgr_line_put(&line, system_facts()->program_end);
        if ((stop > from) && (mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = args->program))
        {
            return 1;
        }
        from = stop + 1ULL;
    }
    return 0;
}

// the line read so far reported, trimmed, with whether git ended it, and let go
EMBED_INLINE void cli_progress_emit(const GitCloneCtx *args)
{
    const char *from = args->progress->line;
    const char *to = args->progress->line + args->progress->length;
    EMBED_CALL(cli_git_from_internal.trim, CliGitFromCtx, .from = &from, .to = &to);
    args->progress->length = 0ULL;
    if (from == to)
    {
        return;
    }
    char text[CLI_GIT_PROGRESS];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put_n(&line, from, (unsigned long long)(to - from));
    mmgr_line_finish(&line);
    EMBED_CALL(args->progress->progress_line, EachLineEndedCfg, .context = args->progress->context, .line = text,
               .ended = args->ended);
    if (!args->progress->has_fatal &&
        (cellul.starts(&(CatenaFinitaCfg){.src = text, .other = "fatal: ", .cap = POOL_BYTES})))
    {
        memor.cpy(&(MemoriaCfg){.dst = args->progress->fatal,
                                .src = text + 7,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = text + 7, .cap = POOL_BYTES}) + 1u});
        args->progress->has_fatal = 1;
    }
}

// What one call of cli_git_clone works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char run_path[CLI_GIT_RUN_PATH];
    CliProgress progress;
} CliGitCloneCell;

// cli_git_clone, working in `cell`
static int cli_git_clone_with(const CliGitErrMsgCfg *args, CliGitCloneCell *cell)
{
    void (*progress_line)(const EachLineEndedCfg *) = args->progress_line;
    void *context = args->context;
    VerbaLinea *err_msg = args->err_msg;
    if (!EMBED_CALL(net_address.reach, NetAddressCfg, .address = args->url, .purpose = "git clone", .err_msg = err_msg))
    {
        return 0;
    }
    int has_entries = 0;
    if (EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->target,
                   .each = cli_folder_entry_count, .context_bytess = &has_entries) &&
        has_entries)
    {
        command_line_message_put(&(MessageCfg){.id = "git-clone.already-contains-files",
                                               .out = err_msg,
                                               .names = (const char *const[]){"target"},
                                               .values = (const char *const[]){args->target},
                                               .count = 1u});
        return 0;
    }
    EMBED_CALL(toolchains_count_path.run_path, ToolchainsCountPathCfg, .path = cell->run_path,
               .size = EMBED_SIZEOF(cell->run_path));
    char program[PATH_MAX_LEN];
    if (!EMBED_CALL(toolchains_id_path.chosen_program, ToolchainsIdPathCfg, .id = "git", .path = program) &&
        !EMBED_CALL(cli_git_on, GitCloneCtx, .path = cell->run_path, .program = program))
    {
        mmgr_line_put(err_msg, command_line_message("git-clone.git-not-installed-not"));
        return 0;
    }
    const char *const words[7] = {program, "clone", "--progress", "--", args->url, args->target, EMBED_NULL};
    // git prompts for no password at a terminal no one can type into; a credential helper still may
    const PlatformSetting settings[2] = {{"PATH", cell->run_path}, {"GIT_TERMINAL_PROMPT", "0"}};
    PlatformProgram spawned;
    char why[PATH_MAX_LEN];
    VerbaLinea unstarted = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(words_err_msg_internal.spawn_as, WordsErrMsgCtx, .priority = PLATFORM_PRIORITY_GUEST,
                    .spawned = &spawned, .words = words, .folder = EMBED_NULL, .settings = settings, .count = 2u,
                    .detached = 1, .err_msg = &unstarted))
    {
        mmgr_line_put(err_msg, command_line_message("git-clone.git-did-not-start"));
        mmgr_line_put_n(err_msg, why, unstarted.at);
        return 0;
    }
    CliProgress *const progress = &cell->progress;
    progress->length = 0ULL;
    progress->has_fatal = 0;
    progress->progress_line = progress_line;
    progress->context = context;
    for (;;)
    {
        char chunk[4096];
        const unsigned long long read =
            EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = spawned.err,
                       .piece = chunk, .capacity = EMBED_SIZEOF(chunk));
        if (read == 0ULL)
        {
            break;
        }
        for (unsigned long long at = 0ULL; at < read; at += 1ULL)
        {
            if ((chunk[at] == '\n') || (chunk[at] == '\r'))
            {
                EMBED_CALL(cli_progress_emit, GitCloneCtx, .progress = progress, .ended = chunk[at] == '\n');
            }
            else if (progress->length < (CLI_GIT_PROGRESS - 1u))
            {
                progress->line[progress->length] = chunk[at];
                progress->length += 1ULL;
            }
        }
    }
    EMBED_CALL(cli_progress_emit, GitCloneCtx, .progress = progress, .ended = 1);
    // the call reads what git writes to its output and lets it go. Thus git never waits on a full pipe
    for (;;)
    {
        char chunk[4096];
        if (EMBED_CALL(capacity_pipe_handle_internal.spawn_read, CapacityPipeHandleCtx, .pipe_handle = spawned.out,
                       .piece = chunk, .capacity = EMBED_SIZEOF(chunk)) == 0ULL)
        {
            break;
        }
    }
    const long long code = EMBED_CALL(spawned_internal.spawn_wait, SpawnedCtx, .spawned = &spawned);
    EMBED_CALL(spawned_internal.spawn_close, SpawnedCtx, .spawned = &spawned);
    if (code != 0LL)
    {
        if (progress->has_fatal)
        {
            mmgr_line_put(err_msg, progress->fatal);
        }
        else
        {
            command_line_message_put(&(MessageCfg){.id = "git-clone.git-clone-failed",
                                                   .out = err_msg,
                                                   .names = (const char *const[]){"url"},
                                                   .values = (const char *const[]){args->url},
                                                   .count = 1u});
        }
    }
    return code == 0LL;
}

int cli_git_clone(const CliGitErrMsgCfg *args)
{
    CliGitCloneCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_git_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_git_clone_with(args, cell);
    g_platform_guard->buf_release(cell, g_git_owner);
    return done;
}
