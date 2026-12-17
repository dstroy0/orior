// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// linux_watch.c: the changes of the tree as Linux reports them through inotify. The watch puts a watch on each folder
// of the tree that git does not ignore. It knows each folder by its closest parent and its own name alone. A thread of
// the watch waits on the answer of the system and on its stop together.
//
// The watch reads the folder of git for its index, HEAD, refs and rules and no further. The watch walks a new folder by
// itself and reports each file in it. Where the system refuses, the watch reads the tree every two seconds instead
// (watch.c)
#include "../../../callback_cfg/callback_cfg.h"
#include "../../../system_calls/system_calls.h"
#include "../../../job_ring/job_ring.h"
#include "../../../pool/pool.h"
#include "../../../text/text.h"
#include "memoria_operor/memoria_operor.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "../../../system_calls/query_calls.h"
#include "../../../files/files_calls.h"
#include "../../../symbols/symbols_calls.h"

#if defined(__linux__)
#include "../posix_kernel.h"

// the max watches that one inotify gives out before the watch opens a new one, because its numbers only rise. Then the
// bytes of their names, the bytes of the answer of the system, and the events that the watch asks for
#define CLI_INOTIFY_FOLDERS (1u << 16u)
#define CLI_INOTIFY_NAMES (1u << 20u)
#define CLI_INOTIFY_ANSWER (64u * 1024u)
#define CLI_INOTIFY_MASK                                                                                               \
    (KERNEL_IN_CREATE | KERNEL_IN_DELETE | KERNEL_IN_MOVED_FROM | KERNEL_IN_MOVED_TO | KERNEL_IN_MODIFY |              \
     KERNEL_IN_CLOSE_WRITE | KERNEL_IN_ONLYDIR | KERNEL_IN_DONT_FOLLOW)

// One folder watched, under the number that the system gave its watch. It holds the number of its closest parent, 0
// at the top of the tree, and where its name starts among the names
typedef struct
{
    unsigned int parent;
    unsigned int name;
    int used;
} CliInotifyFolder;

// The watch: the folder of the tree, the inotify of the system and the stop, and the folders under their numbers with
// their names. It also holds whom the watch tells, the thread, and whether it runs or ended
typedef struct
{
    char root[CLI_PATH_MAX_LEN];
    int inotify;
    int stopped;
    CliInotifyFolder *folder;
    unsigned int folder_max;
    char *names;
    unsigned int names_used;
    int refused;
    CliChangeFn emit;
    void *context;
    CliThread thread;
    int running;
    int ended;
    CliWake wake;
} CliInotify;

static CliInotify s_watch = {.wake = CLI_WAKE_INIT};

// the ring of the jobs that read and write whether the thread of the watch ended
static CliJobRing s_watch_jobs = CLI_JOB_RING_INIT(s_watch_jobs);

// One job on the end of the thread of the watch: the flag to set, or the flag as the job ends
typedef struct
{
    int flag;
} InotifyJobFlag;

// the job that sets the end of the thread of the watch to the flag
static void inotify_ended_set_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    const InotifyJobFlag *const look = (const InotifyJobFlag *)context;
    s_watch.ended = look->flag;
}

// the job that reads whether the thread of the watch ended
static void inotify_ended_read_job(void *context)
{
    // Explicit cast reads the context as the look that the job does
    InotifyJobFlag *const look = (InotifyJobFlag *)context;
    look->flag = s_watch.ended;
}

typedef struct
{
#if (defined(__linux__))
    unsigned int at;
    char *path_out;
    unsigned int parent;
    const char *name;
    const char *path;
    unsigned int first;
    int reported;
    const KernelNotice *record;
#endif
} PosixWatchCtx;
// the path from the tree's top of the folder watched under `at` into `path`, sized for CLI_PATH_MAX_LEN, the top's
// empty
EMBED_INLINE void inotify_path(const PosixWatchCtx *args)
{
    unsigned int chain[CLI_PATH_MAX_LEN / 2u];
    unsigned int depth = 0u;
    for (unsigned int up = args->at;
         (up != 0u) && (s_watch.folder[up].parent != 0u) && (depth < (CLI_PATH_MAX_LEN / 2u));
         up = s_watch.folder[up].parent)
    {
        chain[depth] = up;
        depth += 1u;
    }
    VerbaLinea line = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
    while (depth > 0u)
    {
        depth -= 1u;
        mmgr_line_put(&line, s_watch.names + s_watch.folder[chain[depth]].name);
        mmgr_line_put(&line, (depth != 0u) ? "/" : "");
    }
    (void)mmgr_line_finish(&line);
}

// the folder `name` under the folder `parent`, `path` from the top of the tree, watched. The return is its number, or
// 0 where the folder no longer exists or the system refuses. `refused` goes up where this inotify has no numbers or
// names left, or where the system has no watches left (ENOSPC)
EMBED_INLINE unsigned int inotify_watch(const PosixWatchCtx *args)
{
    char full[CLI_PATH_MAX_LEN];
    if (args->path[0] != '\0')
    {
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_watch.root, .relative = args->path, .joined = full);
    }
    else
    {
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = full, .src = s_watch.root, .cap = CLI_PATH_MAX_LEN});
    }
    const int number = kernel_inotify_add_watch(s_watch.inotify, full, CLI_INOTIFY_MASK);
    if (number < 0)
    {
        s_watch.refused = s_watch.refused || (kernel_error_last() == KERNEL_ENOSPC);
        return 0u;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
    // a watch's number is not negative, which the test above holds
    const unsigned int at = (unsigned int)number;
    if ((at >= s_watch.folder_max) || ((s_watch.names_used + length) > CLI_INOTIFY_NAMES))
    {
        s_watch.refused = 1;
        return 0u;
    }
    memor.cpy(&(MemoriaCfg){.dst = s_watch.names + s_watch.names_used, .src = args->name, .bytes = (embed_word)length});
    s_watch.folder[at] = (CliInotifyFolder){args->parent, s_watch.names_used, 1};
    // CLI_INOTIFY_NAMES bounds the bytes of the names, which an unsigned int counts
    s_watch.names_used += (unsigned int)length;
    return at;
}

// whether the watch goes into the folder at `path` from the top of the tree. In the own folder of git, it goes in only
// for the index, HEAD, refs and rules. Else it goes into a folder that a walk goes into and that git does not ignore
EMBED_INLINE int inotify_goes_into(const PosixWatchCtx *args)
{
    const char *path = args->path;
    if (cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git", .cap = CLI_PATH_MAX_LEN}) ||
        cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/info", .cap = CLI_PATH_MAX_LEN}) ||
        cellul.eq(&(CatenaFinitaCfg){.src = path, .other = ".git/refs", .cap = CLI_PATH_MAX_LEN}) ||
        cellul.starts(&(CatenaFinitaCfg){.src = path, .other = ".git/refs/", .cap = CLI_PATH_MAX_LEN}))
    {
        return 1;
    }
    const int git = cli_tree_git();
    if (EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .path = path, .git = git))
    {
        return 0;
    }
    if (!git || EMBED_CALL(cli_symbols_path_name.tree_has_folder, CliSymbolsPathNameCfg, .path = path))
    {
        return 1;
    }
    // a folder that the tree does not contain: an empty one, one made after the list, or one that git ignores
    char inside[CLI_PATH_MAX_LEN];
    VerbaLinea line = {inside, sizeof(inside), 0ULL};
    mmgr_line_put(&line, path);
    mmgr_line_put(&line, "/.");
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cli_files_root_path.track, CliFilesRootPathCfg, .root = s_watch.root, .path = inside);
}

// A walk of folders: those still to look in, each by its number, and the folder looked in. Also whether the walk
// reports each file found, as it does for a folder that came in after the list of the tree
typedef struct
{
    unsigned int *pending;
    unsigned int pending_count;
    unsigned int at;
    const char *path;
    int reported;
} CliInotifyWalk;

static void inotify_walk_each(const CliEachNameIsFolderCfg *args)
{
    const char *name = args->name;
    CliInotifyWalk *const walk = (CliInotifyWalk *)args->context;
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, walk->path);
    mmgr_line_put(&line, (walk->path[0] != '\0') ? "/" : "");
    mmgr_line_put(&line, name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    if (args->is_folder && EMBED_CALL(inotify_goes_into, PosixWatchCtx, .path = path))
    {
        const unsigned int at =
            EMBED_CALL(inotify_watch, PosixWatchCtx, .parent = walk->at, .name = name, .path = path);
        if ((at != 0u) && (walk->pending_count < CLI_INOTIFY_FOLDERS))
        {
            walk->pending[walk->pending_count] = at;
            walk->pending_count += 1u;
        }
    }
    if (walk->reported)
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = path,
                   .type = CLI_CHANGE_ADDED);
    }
}

// the folder watched under `first`, walked. The call watches each folder under it, and reports each file where
// `reported` is not zero
EMBED_INLINE void inotify_walk(const PosixWatchCtx *args)
{
    CliInotifyWalk walk = {
        g_platform_guard->temporary_buf_alloc((unsigned long long)CLI_INOTIFY_FOLDERS * sizeof(unsigned int),
                                              g_cli_watch_folders_owner),
        0u, 0u, NULL, args->reported};
    if (walk.pending == NULL)
    {
        return;
    }
    walk.pending[0] = args->first;
    walk.pending_count = 1u;
    while ((walk.pending_count > 0u) && !s_watch.refused)
    {
        walk.pending_count -= 1u;
        walk.at = walk.pending[walk.pending_count];
        char path[CLI_PATH_MAX_LEN];
        char full[CLI_PATH_MAX_LEN];
        EMBED_CALL(inotify_path, PosixWatchCtx, .at = walk.at, .path_out = path);
        if (path[0] != '\0')
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = s_watch.root, .relative = path, .joined = full);
        }
        else
        {
            (void)cellul.copy(&(CatenaFinitaCfg){.dst = full, .src = s_watch.root, .cap = CLI_PATH_MAX_LEN});
        }
        walk.path = path;
        EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = full,
                   .each = inotify_walk_each, .context_bytess = &walk);
    }
    g_platform_guard->buf_release(walk.pending, g_cli_watch_folders_owner);
}

// an inotify opened, every folder of the tree watched: 1, or 0 where the system refuses, none left open
static int inotify_open(void)
{
    s_watch.inotify = kernel_inotify_init1(KERNEL_IN_CLOEXEC | KERNEL_IN_NONBLOCK);
    if (s_watch.inotify < 0)
    {
        return 0;
    }
    memor.set(&(MemoriaCfg){
        .dst = s_watch.folder, .val = 0, .bytes = (embed_word)s_watch.folder_max * sizeof(CliInotifyFolder)});
    s_watch.names_used = 1u;
    s_watch.names[0] = '\0';
    s_watch.refused = 0;
    const unsigned int top = EMBED_CALL(inotify_watch, PosixWatchCtx, .parent = 0u, .name = "", .path = "");
    if (top != 0u)
    {
        EMBED_CALL(inotify_walk, PosixWatchCtx, .first = top, .reported = 0);
    }
    if ((top == 0u) || s_watch.refused)
    {
        (void)kernel_close(s_watch.inotify);
        s_watch.inotify = -1;
        return 0;
    }
    return 1;
}

// the watches on the folder `name` under `parent`, moved out of the tree, and every folder under it taken off
static void inotify_alloc_off(const PosixWatchCtx *args)
{
    for (unsigned int at = 1u; at < s_watch.folder_max; at += 1u)
    {
        const CliInotifyFolder *const one = &s_watch.folder[at];
        if (!one->used || (one->parent != args->parent) ||
            ((args->name != NULL) &&
             !cellul.eq(
                 &(CatenaFinitaCfg){.src = s_watch.names + one->name, .other = args->name, .cap = CLI_NAME_MAX_LEN})))
        {
            continue;
        }
        EMBED_CALL(inotify_alloc_off, PosixWatchCtx, .parent = at, .name = NULL);
        // a number in the table came from the system, and it is an int there
        (void)kernel_inotify_rm_watch(s_watch.inotify, (int)at);
        s_watch.folder[at].used = 0;
    }
}

// one record of the system's answer reported by its path from the tree's top and what happened to it
EMBED_INLINE void inotify_record_emit(const PosixWatchCtx *args)
{
    if ((args->record->events & KERNEL_IN_Q_OVERFLOW) != 0u)
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = "", .type = CLI_CHANGE_LOST);
        return;
    }
    // a number from the system is not negative, and the test here bounds the place it names
    const unsigned int at = (unsigned int)args->record->wd;
    if ((at == 0u) || (at >= CLI_INOTIFY_FOLDERS) || !s_watch.folder[at].used) // NOSONAR
    {
        return;
    }
    if ((args->record->events & KERNEL_IN_IGNORED) != 0u)
    {
        s_watch.folder[at].used = 0;
        return;
    }
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(inotify_path, PosixWatchCtx, .at = at, .path_out = folder);
    char path[CLI_PATH_MAX_LEN];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, (folder[0] != '\0') ? "/" : "");
    mmgr_line_put(&line, args->record->name);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        return;
    }
    const int is_folder = (args->record->events & KERNEL_IN_ISDIR) != 0u;
    if ((args->record->events & (KERNEL_IN_CREATE | KERNEL_IN_MOVED_TO)) != 0u)
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = path,
                   .type = CLI_CHANGE_ADDED);
        if (is_folder && EMBED_CALL(inotify_goes_into, PosixWatchCtx, .path = path))
        {
            const unsigned int come_in =
                EMBED_CALL(inotify_watch, PosixWatchCtx, .parent = at, .name = args->record->name, .path = path);
            if (come_in != 0u)
            {
                EMBED_CALL(inotify_walk, PosixWatchCtx, .first = come_in, .reported = 1);
            }
        }
    }
    else if ((args->record->events & (KERNEL_IN_DELETE | KERNEL_IN_MOVED_FROM)) != 0u)
    {
        if (is_folder && ((args->record->events & KERNEL_IN_MOVED_FROM) != 0u))
        {
            EMBED_CALL(inotify_alloc_off, PosixWatchCtx, .parent = at, .name = args->record->name);
        }
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = path,
                   .type = CLI_CHANGE_REMOVED);
    }
    else if (!is_folder)
    {
        EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = path,
                   .type = CLI_CHANGE_MODIFIED);
    }
}

// the answers of the system, read, and each record reported, until the stop goes up. Where this inotify has no
// numbers or names left, the watch opens a new one, and it loses the changes between the two
static void inotify_read(void *context)
{
    (void)context;
    static _Alignas(KernelNotice) unsigned char s_answer[CLI_INOTIFY_ANSWER];
    int going = 1;
    while (going)
    {
        KernelWait waits[2] = {{s_watch.inotify, KERNEL_POLLIN, 0}, {s_watch.stopped, KERNEL_POLLIN, 0}};
        going = (kernel_poll(waits, 2u, -1) >= 0) || (kernel_error_last() == KERNEL_EINTR);
        going = going && ((waits[1].revents & KERNEL_POLLIN) == 0);
        const long written = (going && ((waits[0].revents & KERNEL_POLLIN) != 0))
                                 ? kernel_read(s_watch.inotify, s_answer, sizeof(s_answer))
                                 : 0;
        for (long at = 0; at < written;)
        {
            // the system positions each record on its own alignment, which the answer's capacity starts on
            const KernelNotice *const record = (const KernelNotice *)(const void *)(s_answer + at);
            EMBED_CALL(inotify_record_emit, PosixWatchCtx, .record = record);
            at += (long)(sizeof(*record) + record->len);
        }
        if (going && s_watch.refused)
        {
            (void)kernel_close(s_watch.inotify);
            s_watch.inotify = -1;
            going = inotify_open();
            EMBED_CALL(s_watch.emit, CliEachPathTypeCfg, .context = s_watch.context, .path = "",
                       .type = CLI_CHANGE_LOST);
        }
    }
    if (s_watch.inotify >= 0)
    {
        (void)kernel_close(s_watch.inotify);
        s_watch.inotify = -1;
    }
    (void)kernel_close(s_watch.stopped);
    InotifyJobFlag ended = {1};
    cli_job_ring_run(&s_watch_jobs, inotify_ended_set_job, &ended);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_watch.wake);
}

int cli_watch_system_start(const CliRootContextCtx *args)
{
    const char *root = args->root;
    CliChangeFn emit = args->emit;
    void *context = args->context;
    cli_watch_system_stop();
    // The copy cuts a root past its room, which would watch another folder, and counts what it kept. Thus the length,
    // read up to the room, refuses a root that does not fit. The systems' own calls refuse it on macOS and Windows.
    // An empty root names no tree
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_PATH_MAX_LEN});
    if ((length == 0ULL) || (length == CLI_PATH_MAX_LEN))
    {
        return 0;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_watch.root, .src = root, .cap = CLI_PATH_MAX_LEN});
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = root);
    // the folders and their names are the tables of the reader thread. Thus they stay fixed outside the pool, where
    // they punch no hole in the persistent tier
    static CliInotifyFolder s_folders[CLI_INOTIFY_FOLDERS];
    static char s_names[CLI_INOTIFY_NAMES];
    s_watch.folder_max = CLI_INOTIFY_FOLDERS;
    s_watch.folder = s_folders;
    s_watch.names = s_names;
    memor.set(&(MemoriaCfg){.dst = s_folders, .val = 0, .bytes = sizeof(s_folders)});
    s_watch.emit = emit;
    s_watch.context = context;
    s_watch.inotify = -1;
    s_watch.stopped = kernel_eventfd(0u, KERNEL_EFD_CLOEXEC);
    if ((s_watch.folder == NULL) || (s_watch.names == NULL) || (s_watch.stopped < 0) || !inotify_open())
    {
        if (s_watch.stopped >= 0)
        {
            (void)kernel_close(s_watch.stopped);
        }
        s_watch.folder = NULL;
        s_watch.names = NULL;
        return 0;
    }
    InotifyJobFlag ended = {0};
    cli_job_ring_run(&s_watch_jobs, inotify_ended_set_job, &ended);
    s_watch.thread = (CliThread){inotify_read, NULL};
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_watch.thread))
    {
        (void)kernel_close(s_watch.inotify);
        (void)kernel_close(s_watch.stopped);
        s_watch.folder = NULL;
        s_watch.names = NULL;
        return 0;
    }
    s_watch.running = 1;
    return 1;
}

void cli_watch_system_stop(void)
{
    if (!s_watch.running)
    {
        return;
    }
    const unsigned long long one = 1ULL;
    (void)kernel_write(s_watch.stopped, &one, sizeof(one));
    // the call reads the wake before the test. Thus an end that comes between the two ends the wait at once
    InotifyJobFlag ended = {0};
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_watch.wake);
        cli_job_ring_run(&s_watch_jobs, inotify_ended_read_job, &ended);
        if (ended.flag)
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_watch.wake, .seen = wake_seen);
    }
    s_watch.folder = NULL;
    s_watch.names = NULL;
    s_watch.running = 0;
}
#endif
