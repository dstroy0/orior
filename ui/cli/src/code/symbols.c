// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols.c: how well a query names a name, and the tree. The filesystem is its trunk, and its files are its branches.
// The code lists the tree one time when it opens, each file a branch under its closest parent. It walks the tree one
// time on a thread of its own, and applies each branch's grammar as it reads it. It saves the declarations in a cell of
// their own, which symbols_find.c searches. Each change after that joins, leaves or walks the one branch that it names.
//
// The code walks the files of each mount beside the tree as the tree's own, by their mounts' names
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/pool/pool.h"
#include "../editor/files.h"
#include "symbols_internal.h"
#include "symbols_tree.h"
#include "../../../../includes/command_line/cli_internal.h"

// the max types of declaration of one file whose texts the code reads once and shares among its declarations
#define CLI_SYMBOLS_TYPES 16u
// The storage that a walk goes through: one file's declarations as read, before the code stores them. That is their
// names and types and the declarations, each in a cell at their max, how many and their bytes. Also the place of each
// type read among those texts. Also the one cell that the code reads each file into, of the max that a file read holds
// and the slack. Also the folders and files mounted beside the tree when it started, each with its name and its whole
// path, and how many
typedef struct
{
    char *read_text;
    unsigned int text_capacity;
    CliDeclaration *read_symbols;
    unsigned int symbol_capacity;
    unsigned int read_count;
    unsigned int read_used;
    unsigned int type[CLI_SYMBOLS_TYPES];
    unsigned int types;
    unsigned char *file_bytes;
    const char **mount_name;
    const char **mount_path;
    unsigned int mounts;
} CliTreeWalk;
// the code does not walk a file larger than this for its declarations
#define CLI_SYMBOLS_LARGEST (1u << 20u)

// The tree's state. The top, whether the store holds that tree, and the table are the store's, and only a job of the
// tree reads and writes them. The rest are atomic words that a caller reads between its jobs. That is the generation
// that a listing goes for, 0 for none, whether a listing ended, whether git listed it, and when it was last listed.
//
// Then whether a walk goes, whether one ended, and the mounts it went over. Then how far it went, and whether a
// caller asks for a stop. Then which opening of the tree it is, and whether the thread of the walk runs
char g_cli_tree_root[CLI_PATH_MAX_LEN];
static int s_rooted;
static embed_atomic_u32 s_list_result;
static embed_atomic_u64 s_listing;
static embed_atomic_u32 s_git;
static embed_atomic_u64 s_listing_at;
embed_atomic_u32 g_cli_tree_walking;
static embed_atomic_u32 s_read;
static embed_atomic_u64 s_walked_mounts;
static embed_atomic_u64 s_done;
static embed_atomic_u64 s_total;
static embed_atomic_u32 s_stop;
static embed_atomic_u64 s_generation;
static embed_atomic_u32 s_running;
static CliWake s_wake = CLI_WAKE_INIT;

// the thread that walks the tree
static CliThread s_thread;

// The jobs of the tree, on a claim and job ring of their own
static CliJobRing s_tree_jobs = CLI_JOB_RING_INIT(s_tree_jobs);

void cli_tree_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_tree_jobs, run, context);
}

// One move of the generation that a caller lists, as a job of the tree. It holds the generation that the move expects,
// the one that it writes, and whether it moved. Only a job of the tree writes the generation that a caller lists
typedef struct
{
    unsigned long long from;
    unsigned long long to;
    int moved;
} CliTreeListingMove;

// the generation that a caller lists moved from the job's `from` to its `to`, and whether it moved put in the job
static void cli_tree_listing_moved_job(void *context)
{
    CliTreeListingMove *const move = context;
    move->moved = (EMBED_ATOMIC_LOAD(&s_listing) == move->from);
    if (move->moved)
    {
        EMBED_ATOMIC_STORE(&s_listing, move->to);
    }
}

// The walk marked as started where none runs, as a job of the tree, and whether this caller marked it put in the job.
// Only a job of the tree writes the mark
static void cli_tree_walk_taken_job(void *context)
{
    int *const taken = context;
    *taken = (EMBED_ATOMIC_LOAD(&g_cli_tree_walking) == 0u);
    if (*taken)
    {
        EMBED_ATOMIC_STORE(&g_cli_tree_walking, 1u);
    }
}

// the walk marked as ended, as a job of the tree
static void cli_tree_walk_given_job(void *context)
{
    (void)context;
    EMBED_ATOMIC_STORE(&g_cli_tree_walking, 0u);
}

// none: a type not read before in the file
#define CLI_SYMBOLS_TYPE_NEW 0xffffffffu

typedef struct
{
    unsigned long long size;
    unsigned long long written;
    const CliTreeWalk *walk_read;
    const char *path;
    CliTreeWalk *walk;
    const char *root;
    unsigned long long generation;
    int changed;
    unsigned int file;
} SymbolsCtx;

// the walk's cells given back, and the walk itself
EMBED_INLINE void symbols_walk_released(const SymbolsCtx *args)
{
    CliTreeWalk *const walk = args->walk;
    g_platform_guard->buf_release(walk->read_text, g_cli_code_owner);
    g_platform_guard->buf_release(walk->read_symbols, g_cli_code_owner);
    g_platform_guard->buf_release(walk->file_bytes, g_cli_code_owner);
    g_platform_guard->buf_release(walk->mount_name, g_cli_code_owner);
    g_platform_guard->buf_release(walk, g_cli_code_owner);
}
// a file's stamp, one word its time and its size both change, never 0, which a branch not stamped reads
EMBED_INLINE unsigned long long cli_branch_stamp(const SymbolsCtx *args)
{
    return (args->written ^ ((args->size << 44u) | (args->size >> 20u))) | 1ULL;
}

// A declaration read: its name, and its type's text where the file's declarations have not read it before, after the
// name with its NUL
static void cli_leaf_declare(const CliDeclaredCfg *args)
{
    CliTreeWalk *const read_state = (CliTreeWalk *)args->context;
    unsigned int type_at = CLI_SYMBOLS_TYPE_NEW;
    for (unsigned int at = 0u; (type_at == CLI_SYMBOLS_TYPE_NEW) && (at < read_state->types); at += 1u)
    {
        type_at = cellul.eq(&(CatenaFinitaCfg){
                      .src = read_state->read_text + read_state->type[at], .other = args->type, .cap = CLI_POOL_BYTES})
                      ? read_state->type[at]
                      : CLI_SYMBOLS_TYPE_NEW;
    }
    const unsigned long long type_length =
        (type_at == CLI_SYMBOLS_TYPE_NEW)
            ? cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_POOL_BYTES}) + 1ULL
            : 0ULL;
    if ((read_state->read_count >= (CLI_SYMBOLS_LARGEST / 4u)) ||
        ((read_state->read_used + args->length + type_length) > CLI_SYMBOLS_LARGEST))
    {
        return;
    }
    if (read_state->symbol_capacity == 0u)
    {
        read_state->read_symbols = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)(CLI_SYMBOLS_LARGEST / 4u) * sizeof(CliDeclaration), g_cli_code_owner);
        read_state->read_text = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST, g_cli_code_owner);
        read_state->symbol_capacity = CLI_SYMBOLS_LARGEST / 4u;
        read_state->text_capacity = CLI_SYMBOLS_LARGEST;
    }
    if ((read_state->read_symbols == NULL) || (read_state->read_text == NULL))
    {
        return;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = read_state->read_text + read_state->read_used, .src = args->name, .bytes = args->length});
    if (type_at == CLI_SYMBOLS_TYPE_NEW)
    {
        // a name and a type are below a file's largest size, which an unsigned int counts
        type_at = read_state->read_used + (unsigned int)args->length;
        memor.cpy(
            &(MemoriaCfg){.dst = read_state->read_text + type_at, .src = args->type, .bytes = (embed_word)type_length});
        read_state->type[read_state->types] = type_at;
        read_state->types += (read_state->types < (CLI_SYMBOLS_TYPES - 1u)) ? 1u : 0u;
    }
    const CliDeclaration symbol = {read_state->read_used, (unsigned int)args->length, type_at, args->line};
    read_state->read_symbols[read_state->read_count] = symbol;
    read_state->read_count += 1u;
    read_state->read_used += (unsigned int)(args->length + type_length);
}

// the declarations read, put as the branch at `path`, stamped `written`, in a cell of their own, which takes the place
// of the one they were in. Returns 1, or 0 where the table fits no more branches or the cells cannot meet it. The call
// runs as a job of the tree
EMBED_INLINE int cli_branch_join_run(const SymbolsCtx *args)
{
    const char *path = args->path;
    unsigned long long written = args->written;
    const unsigned int file =
        EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = path, .folder = 0);
    if (file == CLI_BRANCHES_MAX)
    {
        return 0;
    }
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_POOL_BYTES}) + 1ULL;
    const unsigned long long symbols_size = args->walk_read->read_count * sizeof(CliDeclaration);
    const unsigned long long bytes = symbols_size + path_length + args->walk_read->read_used;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_code_owner);
    if (cell == NULL)
    {
        return 0;
    }
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    (void)g_platform_guard->movable_buf_release(branch.cell, g_cli_code_owner);
    branch.cell = cell;
    // a file's declarations, path and names are below what an unsigned int counts
    branch.bytes = (unsigned int)bytes;
    branch.path = (unsigned int)symbols_size;
    branch.walked = 1;
    branch.written = written;
    branch.count = args->walk_read->read_count;
    branch.seen = 1;
    EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = file, .branch = &branch);
    EMBED_CALL(cli_symbols_tree.branch_cell_count, CliSymbolsTreeCfg, .bytes = branch.bytes);
    // the names and types read, after the path, each declaration's places among them moved with them
    const unsigned int texts = (unsigned int)(symbols_size + path_length);
    for (unsigned int at = 0u; at < args->walk_read->read_count; at += 1u)
    {
        args->walk_read->read_symbols[at].name += texts;
        args->walk_read->read_symbols[at].type += texts;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .src = args->walk_read->read_symbols, .bytes = symbols_size});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = symbols_size, .src = path, .bytes = path_length});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = texts, .src = args->walk_read->read_text, .bytes = args->walk_read->read_used});
    return 1;
}

// One call of cli_branch_join as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsCtx *args;
    int result;
} CliTreeJobBranchJoin;

// the job of cli_branch_join, run by the thread that holds the claim of the tree
static void cli_branch_join_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobBranchJoin *const call = (CliTreeJobBranchJoin *)context;
    call->result = cli_branch_join_run(call->args);
}

EMBED_INLINE int cli_branch_join(const SymbolsCtx *args)
{
    CliTreeJobBranchJoin call = {args, 0};
    cli_tree_run(cli_branch_join_job, &call);
    return call.result;
}

// The branch of `path` joined where none is, and marked seen. 1 where a walk read it before at the stamp `written`, and
// no walk of it is due. The call runs as a job of the tree
EMBED_INLINE int cli_branch_seen_run(const SymbolsCtx *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    if (file == CLI_BRANCHES_MAX)
    {
        return 0;
    }
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    branch.seen = 1;
    EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = file, .branch = &branch);
    return branch.walked && (branch.written == args->written);
}

// One call of cli_branch_seen as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsCtx *args;
    int result;
} CliTreeJobBranchSeen;

// the job of cli_branch_seen, run by the thread that holds the claim of the tree
static void cli_branch_seen_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobBranchSeen *const call = (CliTreeJobBranchSeen *)context;
    call->result = cli_branch_seen_run(call->args);
}

EMBED_INLINE int cli_branch_seen(const SymbolsCtx *args)
{
    CliTreeJobBranchSeen call = {args, 0};
    cli_tree_run(cli_branch_seen_job, &call);
    return call.result;
}

// the branch at `path` of the tree, a path from its top or under a mount's name. The code walks it where its stamp
// moved since the last walk, or where `changed` says it did, and stores its declarations. Returns 1, or 0 where a
// request stopped the walk or the code let go the tree that it walks. Each read and write of the table is a job of the
// tree, and the stamp and the read of the file run between them
static int cli_branch_walk(const SymbolsCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    int changed = args->changed;
    if (EMBED_ATOMIC_LOAD(&s_stop) || (EMBED_ATOMIC_LOAD(&s_generation) != args->generation))
    {
        return 0;
    }
    char full[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = root, .relative = path, .joined = full);
    unsigned long long size = 0ULL;
    unsigned long long written = 0ULL;
    const int stamped = EMBED_CALL(cli_path_size_internal.file_stamp, CliPathSizeCtx, .path = full,
                                   .size_pointer = &size, .changed = &written) &&
                        (size <= CLI_SYMBOLS_LARGEST);
    const unsigned long long stamp = EMBED_CALL(cli_branch_stamp, SymbolsCtx, .size = size, .written = written);
    if (EMBED_ATOMIC_LOAD(&s_generation) != args->generation)
    {
        return 0;
    }
    const int current = stamped && EMBED_CALL(cli_branch_seen, SymbolsCtx, .path = path, .written = stamp);
    if ((!changed && current) || !stamped)
    {
        return 1;
    }
    // the file read into the walk's one cell, used from file to file, which fits the max a file read holds
    unsigned long long mapped_size = 0ULL;
    const int mapped = (args->walk->file_bytes != NULL) &&
                       EMBED_CALL(cli_path_from_internal.file_read_at, CliPathFromCtx, .path = full, .from = 0ULL,
                                  .bytes_bytes = args->walk->file_bytes, .count_u64 = size, .got = &mapped_size);
    const unsigned long long read = mapped ? mapped_size : QRY_MEMBER_UNREAD;
    args->walk->read_count = 0u;
    args->walk->read_used = 0u;
    args->walk->types = 0u;
    if (read != QRY_MEMBER_UNREAD)
    {
        memor.set(&(MemoriaCfg){.dst = args->walk->file_bytes + read, .val = 0, .bytes = CLI_FILE_SLACK});
        // the code reads the file's bytes as its text
        EMBED_CALL(cli_symbols_path_read_languages_internal.declared_in, CliSymbolsPathReadLanguagesCtx, .path = path,
                   .text = (const char *)args->walk->file_bytes, .size = read, .each = cli_leaf_declare,
                   .context = args->walk);
    }
    if (EMBED_ATOMIC_LOAD(&s_generation) != args->generation)
    {
        return 0;
    }
    if (read != QRY_MEMBER_UNREAD)
    {
        EMBED_CALL(cli_branch_join, SymbolsCtx, .walk_read = args->walk, .path = path, .written = stamp);
    }
    return 1;
}

// A mount's files in a walk: the walk, the tree's top, the mount's name, and which opening of the tree it is. Also
// whether a request stopped it
typedef struct
{
    CliTreeWalk *walk;
    const char *root;
    const char *name;
    unsigned long long generation;
    int stopped;
} CliMountWalk;

// One file of a mounted folder, its path from the mount's top. The code walks it as the tree's own, under the mount's
// name, where its language is one read here
static void cli_mount_branch_walk(const CliEachPathLengthCfg *args)
{
    const char *path = args->path;
    CliMountWalk *const mount = (CliMountWalk *)args->context;
    char named[CLI_PATH_MAX_LEN];
    VerbaLinea line = {named, sizeof(named), 0ULL};
    mmgr_line_ch(&line, '@');
    mmgr_line_put(&line, mount->name);
    mmgr_line_ch(&line, '/');
    mmgr_line_put_n(&line, path, args->length);
    if (mount->stopped || (mmgr_line_finish(&line) == 0ULL) ||
        !EMBED_CALL(cli_symbols_read_languages_internal.reads_in, CliSymbolsReadLanguagesCtx, .path = named))
    {
        return;
    }
    (void)EMBED_ATOMIC_ADD_64(&s_total, 1ULL);
    (void)EMBED_ATOMIC_ADD_64(&s_done, 1ULL);
    mount->stopped = !EMBED_CALL(cli_branch_walk, SymbolsCtx, .walk = mount->walk, .root = mount->root, .path = named,
                                 .generation = mount->generation, .changed = 0);
}

// The start of a walk, run as a job of the tree. It copies the tree's top into `context`, counts the files, and marks
// each mounted branch unseen
static void cli_walk_begun_job(void *context)
{
    // Explicit cast reads the context as the top of the walk, sized for CLI_PATH_MAX_LEN
    char *const root = (char *)context;
    memor.cpy(
        &(MemoriaCfg){.dst = root,
                      .src = g_cli_tree_root,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = g_cli_tree_root, .cap = CLI_POOL_BYTES}) + 1u});
    unsigned int files = 0u;
    unsigned long long file_bytes = 0ULL;
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &files,
               .bytes_u64s = &file_bytes);
    EMBED_ATOMIC_STORE(&s_done, 0ULL);
    EMBED_ATOMIC_STORE(&s_total, (unsigned long long)files);
    for (unsigned int at = 0u; at < g_cli_branch_count; at += 1u)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &branch);
        if (branch.parent == CLI_BRANCH_MOUNTED)
        {
            branch.seen = 0;
            EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = at, .branch = &branch);
        }
    }
}

// The end of a walk: the generation it walked, and whether it stopped
typedef struct
{
    unsigned long long generation;
    int stopped;
} CliWalkEnd;

// The end of a walk, run as a job of the tree. Where the tree is still the one it walked, each mounted branch that it
// did not see goes, unless it stopped. A walk that stopped keeps every branch, those it walked and those it did not
static void cli_walk_ended_job(void *context)
{
    // Explicit cast reads the context as the end of the walk
    const CliWalkEnd *const end = (const CliWalkEnd *)context;
    if (EMBED_ATOMIC_LOAD(&s_generation) != end->generation)
    {
        return;
    }
    for (unsigned int at = 0u; !end->stopped && (at < g_cli_branch_count); at += 1u)
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &read);
        if (read.used && !read.seen && (read.parent == CLI_BRANCH_MOUNTED))
        {
            EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = at);
        }
    }
    EMBED_ATOMIC_STORE(&g_cli_tree_walking, 0u);
    EMBED_ATOMIC_STORE(&s_read, 1u);
}

// The end of a walk that the close of the pool refused a pass: the walk's running word cleared and its waiters woken.
// Both are static. Thus a waiter that holds a pass of its own ends, and the drain of the close ends with it. The walk
// gives back none of its cells, since the process ends
static void cli_tree_walk_refused(void)
{
    EMBED_ATOMIC_STORE(&s_running, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// The walk: each file branch of the tree, then each file of each folder mounted beside it and each file mounted. Past
// the last, the mounted branches it did not see go where it did not stop.
//
// The walk runs on its own thread. No caller waits for it, and it works in cells of the pool for as long as the tree
// takes. Thus it holds a pass of the pool, and it lets the pass go and takes a new one between files. A close of the
// pool then waits for one file at most. Where the pool refuses a pass, the walk ends (cli_tree_walk_refused)
static void cli_tree_walk(void *context)
{
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        cli_tree_walk_refused();
        return;
    }
    CliTreeWalk *const walk = (CliTreeWalk *)context;
    const unsigned long long generation = EMBED_ATOMIC_LOAD(&s_generation);
    char root[CLI_PATH_MAX_LEN];
    cli_tree_run(cli_walk_begun_job, root);
    int stopped = 0;
    unsigned int at = 0u;
    char path[CLI_PATH_MAX_LEN];
    while (!stopped && EMBED_CALL(cli_tree_next_file, CliSymbolsAtCfg, .at = &at, .path_out = path))
    {
        (void)EMBED_ATOMIC_ADD_64(&s_done, 1ULL);
        stopped = EMBED_CALL(cli_symbols_read_languages_internal.reads_in, CliSymbolsReadLanguagesCtx, .path = path) &&
                  !EMBED_CALL(cli_branch_walk, SymbolsCtx, .walk = walk, .root = root, .path = path,
                              .generation = generation, .changed = 0);
        stopped = stopped || EMBED_ATOMIC_LOAD(&s_stop) || (EMBED_ATOMIC_LOAD(&s_generation) != generation);
        platform_pool_pass_left(&pass);
        if (!platform_pool_pass_entered(&pass))
        {
            cli_tree_walk_refused();
            return;
        }
    }
    for (unsigned int mounted = 0u; !stopped && (mounted < walk->mounts); mounted += 1u)
    {
        CliMountWalk mount = {walk, root, walk->mount_name[mounted], generation, 0};
        if (EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = walk->mount_path[mounted]))
        {
            char named[CLI_PATH_MAX_LEN];
            VerbaLinea line = {named, sizeof(named), 0ULL};
            mmgr_line_ch(&line, '@');
            mmgr_line_put(&line, mount.name);
            mount.stopped =
                (mmgr_line_finish(&line) != 0ULL) &&
                EMBED_CALL(cli_symbols_read_languages_internal.reads_in, CliSymbolsReadLanguagesCtx, .path = named) &&
                !EMBED_CALL(cli_branch_walk, SymbolsCtx, .walk = walk, .root = root, .path = named,
                            .generation = generation, .changed = 0);
        }
        else
        {
            EMBED_CALL(cli_files_root_each_context.walk, CliFilesRootEachContextCfg, .root = walk->mount_path[mounted],
                       .each = cli_mount_branch_walk, .context = &mount);
        }
        stopped = mount.stopped || EMBED_ATOMIC_LOAD(&s_stop) || (EMBED_ATOMIC_LOAD(&s_generation) != generation);
        platform_pool_pass_left(&pass);
        if (!platform_pool_pass_entered(&pass))
        {
            cli_tree_walk_refused();
            return;
        }
    }
    CliWalkEnd end = {generation, stopped};
    cli_tree_run(cli_walk_ended_job, &end);
    EMBED_CALL(symbols_walk_released, SymbolsCtx, .walk = walk);
    platform_pool_pass_left(&pass);
    EMBED_ATOMIC_STORE(&s_running, 0u);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

static void cli_tree_forgotten_run(void)
{
    (void)EMBED_ATOMIC_ADD_64(&s_generation, 1ULL);
    s_rooted = 0;
    EMBED_ATOMIC_STORE(&s_list_result, 0u);
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    EMBED_ATOMIC_STORE(&s_git, 0u);
    EMBED_ATOMIC_STORE(&g_cli_tree_walking, 0u);
    EMBED_ATOMIC_STORE(&s_read, 0u);
    EMBED_ATOMIC_STORE(&s_walked_mounts, 0ULL);
    EMBED_ATOMIC_STORE(&s_stop, 0u);
    cli_tree_clear();
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// One call of cli_tree_forgotten as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliTreeJobTreeForgotten;

// the job of cli_tree_forgotten, run by the thread that holds the claim of the tree
static void cli_tree_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeForgotten *const call = (CliTreeJobTreeForgotten *)context;
    call->ran = 1;
    cli_tree_forgotten_run();
}

void cli_tree_forgotten(void)
{
    CliTreeJobTreeForgotten call = {0};
    cli_tree_run(cli_tree_forgotten_job, &call);
}

// whether the tree stored is the tree at `root`. The caller runs in a job of the tree
EMBED_INLINE int cli_tree_rooted_at(const SymbolsCtx *args)
{
    return s_rooted &&
           (cellul.eq(&(CatenaFinitaCfg){.src = g_cli_tree_root, .other = args->root, .cap = CLI_POOL_BYTES}));
}

// The tree at `root` as one job reads it. That is whether the tree stored is the tree at `root`, and whether its
// listing ended. Then whether git listed it, its generation, and the generation that a listing goes for
typedef struct
{
    const char *root;
    int rooted;
    int listed;
    int git;
    unsigned long long generation;
    unsigned long long listing;
} CliTreeSeen;

// the tree read into `context` as one job of the tree
static void cli_tree_seen_job(void *context)
{
    // Explicit cast reads the context as what the job reads of the tree
    CliTreeSeen *const seen = (CliTreeSeen *)context;
    seen->rooted = EMBED_CALL(cli_tree_rooted_at, SymbolsCtx, .root = seen->root);
    seen->listed = (int)EMBED_ATOMIC_LOAD(&s_list_result);
    seen->git = (int)EMBED_ATOMIC_LOAD(&s_git);
    seen->generation = EMBED_ATOMIC_LOAD(&s_generation);
    seen->listing = EMBED_ATOMIC_LOAD(&s_listing);
}

// The tree at `context` taken as the one stored, as a job of the tree. Where it is another, the one before goes, with
// each of its branches
static void cli_tree_rooted_job(void *context)
{
    // Explicit cast reads the context as the top of the tree
    const char *const root = (const char *)context;
    if (EMBED_CALL(cli_tree_rooted_at, SymbolsCtx, .root = root))
    {
        return;
    }
    (void)EMBED_ATOMIC_ADD_64(&s_generation, 1ULL);
    memor.cpy(&(MemoriaCfg){.dst = g_cli_tree_root,
                            .src = root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = CLI_POOL_BYTES}) + 1u});
    s_rooted = 1;
    EMBED_ATOMIC_STORE(&s_list_result, 0u);
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    EMBED_ATOMIC_STORE(&g_cli_tree_walking, 0u);
    EMBED_ATOMIC_STORE(&s_read, 0u);
    EMBED_ATOMIC_STORE(&s_walked_mounts, 0ULL);
    EMBED_ATOMIC_STORE(&s_stop, 0u);
    cli_tree_clear();
}

// The end of a listing: the generation it listed, whether git listed it, and whether it read the tree whole
typedef struct
{
    unsigned long long generation;
    int git;
    int whole;
    CliTreeChange emit;
    void *context;
} CliTreeListed;

// The end of a listing, run as a job of the tree. Where the tree is still the one it listed, the listing ended, git's
// part and the time go in, and no listing goes
static void cli_tree_listed_job(void *context)
{
    // Explicit cast reads the context as the end of the listing
    const CliTreeListed *const listed = (const CliTreeListed *)context;
    if (EMBED_ATOMIC_LOAD(&s_generation) == listed->generation)
    {
        EMBED_ATOMIC_STORE(&s_list_result, 1u);
        EMBED_ATOMIC_STORE(&s_git, (embed_u32)listed->git);
        EMBED_ATOMIC_STORE(&s_listing_at, cli_clock_milliseconds());
        EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    }
}

// A listing that goes on: which opening of the tree it is for, and whom the code tells of each path that it joins
typedef struct
{
    unsigned long long generation;
    CliTreeChange emit;
    void *context;
} CliTreeListing;

// one path listed. The call marks its branch seen where it is there, and else joins the branch and tells of it. The
// call runs as a job of the tree
static void cli_tree_path_list_run(const CliEachPathLengthCfg *args)
{
    const char *path = args->path;
    const CliTreeListing *const listing = (const CliTreeListing *)args->context;
    if (EMBED_ATOMIC_LOAD(&s_generation) == listing->generation)
    {
        unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path);
        if (file == CLI_BRANCHES_MAX)
        {
            file = EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = path, .folder = 0);
            if ((file != CLI_BRANCHES_MAX) && (listing->emit != NULL))
            {
                EMBED_CALL(listing->emit, CliEachPathTypeCfg, .context = listing->context, .path = path,
                           .type = CLI_CHANGE_ADDED);
            }
        }
        if (file != CLI_BRANCHES_MAX)
        {
            CliTreeBranch branch;
            EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
            branch.seen = 1;
            EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = file, .branch = &branch);
        }
    }
}

// One call of cli_tree_path_list as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliEachPathLengthCfg *args;
} CliTreeJobTreePathList;

// the job of cli_tree_path_list, run by the thread that holds the claim of the tree
static void cli_tree_path_list_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTreeJobTreePathList *const call = (const CliTreeJobTreePathList *)context;
    cli_tree_path_list_run(call->args);
}

static void cli_tree_path_list(const CliEachPathLengthCfg *args)
{
    CliTreeJobTreePathList call = {args};
    cli_tree_run(cli_tree_path_list_job, &call);
}

void cli_tree_list(const CliSymbolsContextCfg *args)
{
    unsigned long long generation = 0ULL;
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        // Explicit cast carries the top of the tree as the context of the job, which reads it and writes nothing to it
        cli_tree_run(cli_tree_rooted_job, (void *)(embed_word)args->root);
        const unsigned long long now = EMBED_ATOMIC_LOAD(&s_generation);
        const unsigned long long listing = EMBED_ATOMIC_LOAD(&s_listing);
        if (listing != now)
        {
            if (EMBED_ATOMIC_LOAD(&s_list_result))
            {
                return;
            }
            // one job of the tree that moves the generation makes the caller the one that lists this generation
            CliTreeListingMove move = {listing, now, 0};
            cli_tree_run(cli_tree_listing_moved_job, &move);
            if (move.moved)
            {
                generation = now;
                break;
            }
            continue;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
    }
    CliTreeListing listing = {generation, NULL, NULL};
    int git = 0;
    (void)EMBED_CALL(cli_files_root_each_context.list, CliFilesRootEachContextCfg, .root = args->root,
                     .each = cli_tree_path_list, .context = &listing, .git_pointer = &git);
    CliTreeListed listed = {generation, git, 1, NULL, NULL};
    cli_tree_run(cli_tree_listed_job, &listed);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

int cli_tree_is_list(const CliSymbolsRootCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    cli_tree_run(cli_tree_seen_job, &seen);
    return seen.rooted && seen.listed;
}

int cli_tree_git(void)
{
    return (int)EMBED_ATOMIC_LOAD(&s_git);
}

unsigned long long cli_tree_listing_at(void)
{
    return EMBED_ATOMIC_LOAD(&s_listing_at);
}

static void cli_tree_files_count_run(const CliSymbolsCountCfg *args)
{
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = args->count_pointer,
               .bytes_u64s = args->bytes);
}

// One call of cli_tree_files_count as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsCountCfg *args;
} CliTreeJobTreeFilesCount;

// the job of cli_tree_files_count, run by the thread that holds the claim of the tree
static void cli_tree_files_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTreeJobTreeFilesCount *const call = (const CliTreeJobTreeFilesCount *)context;
    cli_tree_files_count_run(call->args);
}

void cli_tree_files_count(const CliSymbolsCountCfg *args)
{
    CliTreeJobTreeFilesCount call = {args};
    cli_tree_run(cli_tree_files_count_job, &call);
}

static int cli_tree_next_file_run(const CliSymbolsAtCfg *args)
{
    unsigned int *at = args->at;
    for (unsigned int place = *at; place < g_cli_branch_count; place += 1u)
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = place, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        if (branch->used && !branch->folder && (branch->parent != CLI_BRANCH_MOUNTED))
        {
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
                       .path_out = args->path_out);
            *at = place + 1u;
            return 1;
        }
    }
    return 0;
}

// One call of cli_tree_next_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsAtCfg *args;
    int result;
} CliTreeJobTreeNextFile;

// the job of cli_tree_next_file, run by the thread that holds the claim of the tree
static void cli_tree_next_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeNextFile *const call = (CliTreeJobTreeNextFile *)context;
    call->result = cli_tree_next_file_run(call->args);
}

int cli_tree_next_file(const CliSymbolsAtCfg *args)
{
    CliTreeJobTreeNextFile call = {args, 0};
    cli_tree_run(cli_tree_next_file_job, &call);
    return call.result;
}

static int cli_tree_has_file_run(const CliSymbolsPathNameCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    CliTreeBranch branch = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    }
    const int has = (file != CLI_BRANCHES_MAX) && !branch.folder;
    return has;
}

// One call of cli_tree_has_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFile;

// the job of cli_tree_has_file, run by the thread that holds the claim of the tree
static void cli_tree_has_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFile *const call = (CliTreeJobTreeHasFile *)context;
    call->result = cli_tree_has_file_run(call->args);
}

int cli_tree_has_file(const CliSymbolsPathNameCfg *args)
{
    CliTreeJobTreeHasFile call = {args, 0};
    cli_tree_run(cli_tree_has_file_job, &call);
    return call.result;
}

static int cli_tree_has_folder_run(const CliSymbolsPathNameCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    CliTreeBranch branch = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    }
    const int has = (file != CLI_BRANCHES_MAX) && branch.folder;
    return has;
}

// One call of cli_tree_has_folder as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFolder;

// the job of cli_tree_has_folder, run by the thread that holds the claim of the tree
static void cli_tree_has_folder_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFolder *const call = (CliTreeJobTreeHasFolder *)context;
    call->result = cli_tree_has_folder_run(call->args);
}

int cli_tree_has_folder(const CliSymbolsPathNameCfg *args)
{
    CliTreeJobTreeHasFolder call = {args, 0};
    cli_tree_run(cli_tree_has_folder_job, &call);
    return call.result;
}

// a branch gone from the trunk let go, a folder with every branch under it. The caller runs in a job of the tree
static void cli_branch_remove(const SymbolsCtx *args)
{
    unsigned int file = args->file;
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    if (!branch.folder)
    {
        EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = file);
        return;
    }
    // the last branch left under a folder lets the folder go
    for (unsigned int at = 0u; (at < g_cli_branch_count) && branch.used; at += 1u)
    {
        CliTreeBranch under;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &under);
        if (under.used && (under.parent == file))
        {
            EMBED_CALL(cli_branch_remove, SymbolsCtx, .file = at);
            EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
        }
    }
}

// One path of a mirror: the path, whether a file is there, and the generation the mirror is for. Then whether the tree
// holds no branch of a file that is there
typedef struct
{
    const char *path;
    int there;
    unsigned long long generation;
    int joined;
} CliMirrorPath;

// One path of a mirror, run as a job of the tree. The call finds or joins its branch while the tree is the tree it
// mirrors. The branch goes where no file is there
static void cli_mirror_path_job(void *context)
{
    // Explicit cast reads the context as the path of the mirror
    CliMirrorPath *const one = (CliMirrorPath *)context;
    const unsigned int file =
        (EMBED_ATOMIC_LOAD(&s_generation) == one->generation)
            ? EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = one->path)
            : CLI_BRANCHES_MAX;
    if (!one->there && (file != CLI_BRANCHES_MAX))
    {
        EMBED_CALL(cli_branch_remove, SymbolsCtx, .file = file);
    }
    one->joined = one->there && (file == CLI_BRANCHES_MAX);
}

// The files of a mirror to join: their paths, which git ignores, how many, and the generation the mirror is for
typedef struct
{
    const char *const *joining;
    const unsigned char *ignored;
    unsigned int joins;
    unsigned long long generation;
} CliMirrorJoins;

// each file of a mirror that git does not ignore joined, run as a job of the tree. The job runs while the tree is the
// tree it mirrors
static void cli_mirror_joins_job(void *context)
{
    // Explicit cast reads the context as the files of the mirror to join
    const CliMirrorJoins *const joins = (const CliMirrorJoins *)context;
    for (unsigned int at = 0u; (EMBED_ATOMIC_LOAD(&s_generation) == joins->generation) && (at < joins->joins); at += 1u)
    {
        if (!joins->ignored[at])
        {
            (void)EMBED_CALL(cli_symbols_tree_path.branch_exists, CliSymbolsTreePathCfg, .path = joins->joining[at],
                             .folder = 0);
        }
    }
}

void cli_tree_mirror(const CliSymbolsRootCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    cli_tree_run(cli_tree_seen_job, &seen);
    const int exists = seen.rooted && seen.listed;
    const int git = seen.git;
    const unsigned long long generation = seen.generation;
    if (!exists || (args->count == 0u))
    {
        return;
    }
    const char **const joining =
        g_platform_guard->temporary_buf_alloc((unsigned long long)args->count * sizeof(const char *), g_cli_code_owner);
    unsigned char *const ignored = g_platform_guard->temporary_buf_alloc(args->count, g_cli_code_owner);
    if ((joining == NULL) || (ignored == NULL))
    {
        g_platform_guard->buf_release((void *)joining, g_cli_code_owner);
        g_platform_guard->buf_release(ignored, g_cli_code_owner);
        return;
    }
    CliTreeListing listing = {generation, NULL, NULL};
    unsigned int joins = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const path = args->paths[at];
        if ((path[0] == '\0') || EMBED_CALL(cli_files_git.path_skip, CliFilesGitCfg, .path = path, .git = git))
        {
            continue;
        }
        char full[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = path, .joined = full);
        if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full))
        {
            (void)EMBED_CALL(cli_files_root_each.folder_list, CliFilesRootEachCfg, .root = args->root, .folder = path,
                             .git = git, .each = cli_tree_path_list, .context = &listing);
            continue;
        }
        CliMirrorPath one = {path, EMBED_CALL(query_path_seconds_internal.is_file, QueryPathSecondsCtx, .path = full),
                             generation, 0};
        cli_tree_run(cli_mirror_path_job, &one);
        if (one.joined)
        {
            joining[joins] = path;
            joins += 1u;
        }
    }
    mmgr_buf_zero(ignored, args->count);
    if (git && (joins != 0u))
    {
        EMBED_CALL(cli_files_root_paths.ignored_read, CliFilesRootPathsCfg, .root = args->root, .paths = joining,
                   .count = joins, .ignored = ignored);
    }
    CliMirrorJoins joined = {joining, ignored, joins, generation};
    cli_tree_run(cli_mirror_joins_job, &joined);
    g_platform_guard->buf_release((void *)joining, g_cli_code_owner);
    g_platform_guard->buf_release(ignored, g_cli_code_owner);
}

// each branch that no mount holds marked unseen, run as a job of the tree
static void cli_tree_unseen_job(void *context)
{
    (void)context;
    for (unsigned int at = 0u; at < g_cli_branch_count; at += 1u)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &branch);
        if (branch.parent != CLI_BRANCH_MOUNTED)
        {
            branch.seen = 0;
            EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = at, .branch = &branch);
        }
    }
}

// The end of a listing again, run as a job of the tree. Where the tree is still the tree it listed and the listing
// read it whole, each file branch that it did not see goes. Each goes to `emit` as taken out. Then the listing ends
static void cli_tree_relisted_job(void *context)
{
    // Explicit cast reads the context as the end of the listing
    const CliTreeListed *const listed = (const CliTreeListed *)context;
    if (EMBED_ATOMIC_LOAD(&s_generation) != listed->generation)
    {
        return;
    }
    for (unsigned int at = 0u; listed->whole && (at < g_cli_branch_count); at += 1u)
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        if (!branch->used || branch->folder || branch->seen || (branch->parent == CLI_BRANCH_MOUNTED))
        {
            continue;
        }
        if (listed->emit != NULL)
        {
            char path[CLI_PATH_MAX_LEN];
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
                       .path_out = path);
            EMBED_CALL(listed->emit, CliEachPathTypeCfg, .context = listed->context, .path = path,
                       .type = CLI_CHANGE_REMOVED);
        }
        EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = at);
    }
    EMBED_ATOMIC_STORE(&s_git, (embed_u32)listed->git);
    EMBED_ATOMIC_STORE(&s_listing_at, cli_clock_milliseconds());
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
}

void cli_tree_relist(const CliSymbolsContextCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    unsigned long long generation = 0ULL;
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        cli_tree_run(cli_tree_seen_job, &seen);
        if (!seen.rooted || !seen.listed)
        {
            cli_symbols_context.tree_list(args);
            return;
        }
        // one job of the tree that moves the generation makes the caller the one that lists this generation again
        CliTreeListingMove move = {seen.listing, seen.generation, 0};
        if (seen.listing != seen.generation)
        {
            cli_tree_run(cli_tree_listing_moved_job, &move);
        }
        if (move.moved)
        {
            generation = seen.generation;
            break;
        }
        if (EMBED_ATOMIC_LOAD(&s_listing) == EMBED_ATOMIC_LOAD(&s_generation))
        {
            EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    cli_tree_run(cli_tree_unseen_job, NULL);
    CliTreeListing listing = {generation, args->emit, args->context};
    int git = 0;
    const int whole = EMBED_CALL(cli_files_root_each_context.list, CliFilesRootEachContextCfg, .root = args->root,
                                 .each = cli_tree_path_list, .context = &listing, .git_pointer = &git);
    CliTreeListed listed = {generation, git, whole, args->emit, args->context};
    cli_tree_run(cli_tree_relisted_job, &listed);
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
}

// The next file of a stamp: the tree, the generation, the place to look from and the file's path found there. Then
// whether there is one, and its place
typedef struct
{
    const char *root;
    unsigned long long generation;
    unsigned int at;
    char path[CLI_PATH_MAX_LEN];
    int found;
    unsigned int place;
} CliStampNext;

// The next file branch at or past `at` that no mount holds, run as a job of the tree. It counts only while the tree is
// the tree at `root` at the generation of the stamp
static void cli_stamp_next_job(void *context)
{
    // Explicit cast reads the context as the next file of the stamp
    CliStampNext *const next = (CliStampNext *)context;
    next->found = EMBED_CALL(cli_tree_rooted_at, SymbolsCtx, .root = next->root) &&
                  (EMBED_ATOMIC_LOAD(&s_generation) == next->generation) &&
                  EMBED_CALL(cli_tree_next_file, CliSymbolsAtCfg, .at = &next->at, .path_out = next->path);
    next->place = next->at - 1u;
}

// One stamp of a branch: its place, whether the file is there, the generation, the stamp, and whether it moved
typedef struct
{
    unsigned int place;
    int there;
    unsigned long long generation;
    unsigned long long stamp;
    int moved;
} CliStampOne;

// The branch at `place` read again after the stamp, and its stamp put in, run as a job of the tree
static void cli_stamp_one_job(void *context)
{
    // Explicit cast reads the context as the stamp of the branch
    CliStampOne *const one = (CliStampOne *)context;
    CliTreeBranch now;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = one->place, .branch_out = &now);
    one->moved = 0;
    if (one->there && (EMBED_ATOMIC_LOAD(&s_generation) == one->generation) && now.used)
    {
        one->moved = (now.written != 0ULL) && (now.written != one->stamp);
        now.written = one->stamp;
        EMBED_CALL(cli_symbols_tree_at.branch_write, CliSymbolsTreeAtCfg, .file = one->place, .branch = &now);
    }
}

void cli_tree_stamp(const CliSymbolsContextCfg *args)
{
    CliStampNext next = {.root = args->root, .generation = EMBED_ATOMIC_LOAD(&s_generation), .at = 0u};
    for (;;)
    {
        cli_tree_run(cli_stamp_next_job, &next);
        if (!next.found)
        {
            return;
        }
        char full[CLI_PATH_MAX_LEN];
        EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = args->root, .relative = next.path, .joined = full);
        unsigned long long size = 0ULL;
        unsigned long long written = 0ULL;
        CliStampOne one = {next.place,
                           EMBED_CALL(cli_path_size_internal.file_stamp, CliPathSizeCtx, .path = full,
                                      .size_pointer = &size, .changed = &written),
                           next.generation, 0ULL, 0};
        one.stamp = EMBED_CALL(cli_branch_stamp, SymbolsCtx, .size = size, .written = written);
        cli_tree_run(cli_stamp_one_job, &one);
        if (one.moved && (args->emit != NULL))
        {
            EMBED_CALL(args->emit, CliEachPathTypeCfg, .context = args->context, .path = next.path,
                       .type = CLI_CHANGE_MODIFIED);
        }
    }
}

// the mounts' paths folded into one word, which any mount taken or added changes
static unsigned long long cli_tree_mounts_word(void)
{
    const CliMounts mounts = cli_capacity_names_internal.mounts();
    unsigned long long word_text = 0ULL;
    for (unsigned int at = 0u; at < mounts.count; at += 1u)
    {
        // each mount read out of the process's cell
        CliMount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(CliMount), .dst = &mount, .bytes = sizeof(mount)});
        for (const char *character = mount.path; character[0] != '\0'; character += 1)
        {
            word_text = (word_text ^ (unsigned char)character[0]) * 0x100000001b3ULL;
        }
    }
    return word_text;
}

void cli_tree_on_walk(const CliSymbolsRootCfg *args)
{
    const char *root = args->root;
    EMBED_CALL(cli_symbols_context.tree_list, CliSymbolsContextCfg, .root = root);
    // one job of the tree that marks the walk as started makes the caller the one that starts the walk
    if (EMBED_ATOMIC_LOAD(&s_read) && (EMBED_ATOMIC_LOAD(&s_walked_mounts) == cli_tree_mounts_word()))
    {
        return;
    }
    int taken = 0;
    cli_tree_run(cli_tree_walk_taken_job, &taken);
    if (!taken)
    {
        return;
    }
    EMBED_ATOMIC_STORE(&s_stop, 0u);
    // the code lets go the storage of the last walk only once that walk ended
    unsigned int wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    while (EMBED_ATOMIC_LOAD(&s_running))
    {
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
    }
    // the walk's own cells live for the one walk on its thread: takes of the temporary tier, given back as it ends
    CliTreeWalk *const walk = g_platform_guard->temporary_buf_alloc(sizeof(*walk), g_cli_code_owner);
    if (walk == NULL)
    {
        cli_tree_run(cli_tree_walk_given_job, NULL);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
        return;
    }
    const CliMounts mounts = cli_capacity_names_internal.mounts();
    // the mounts' names and paths in one cell sized to them. The code reads each mount out of the process's cell twice:
    // for its size, then for its text
    CliMount mount;
    unsigned long long mount_bytes = 2ULL * mounts.count * sizeof(*walk->mount_name);
    for (unsigned int at = 0u; at < mounts.count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(CliMount), .dst = &mount, .bytes = sizeof(mount)});
        mount_bytes += cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = CLI_NAME_MAX_LEN}) +
                       cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = CLI_PATH_MAX_LEN}) + 2ULL;
    }
    walk->mount_name =
        (mounts.count != 0u) ? g_platform_guard->temporary_buf_alloc(mount_bytes, g_cli_code_owner) : NULL;
    walk->mounts = (walk->mount_name != NULL) ? mounts.count : 0u;
    walk->mount_path = (walk->mount_name != NULL) ? (walk->mount_name + mounts.count) : NULL;
    char *mount_text = (walk->mount_name != NULL) ? (char *)(void *)(walk->mount_path + mounts.count) : NULL;
    for (unsigned int at = 0u; at < walk->mounts; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(CliMount), .dst = &mount, .bytes = sizeof(mount)});
        const unsigned long long name_size =
            cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = mount_text, .src = mount.name, .bytes = name_size});
        walk->mount_name[at] = mount_text;
        mount_text += name_size;
        const unsigned long long path_size =
            cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = CLI_PATH_MAX_LEN}) + 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = mount_text, .src = mount.path, .bytes = path_size});
        walk->mount_path[at] = mount_text;
        mount_text += path_size;
    }
    EMBED_ATOMIC_STORE(&s_walked_mounts, cli_tree_mounts_word());
    walk->read_text = NULL;
    walk->text_capacity = 0u;
    walk->read_symbols = NULL;
    walk->symbol_capacity = 0u;
    walk->read_count = 0u;
    walk->read_used = 0u;
    walk->types = 0u;
    walk->file_bytes = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST + CLI_FILE_SLACK, g_cli_code_owner);
    s_thread.run = cli_tree_walk;
    s_thread.context = walk;
    // the thread runs from before its start, so that its end, which stores 0, comes after this store
    EMBED_ATOMIC_STORE(&s_running, 1u);
    if (!EMBED_CALL(cli_thread_internal.thread_start, CliThreadCtx, .thread = &s_thread))
    {
        EMBED_ATOMIC_STORE(&s_running, 0u);
        EMBED_ATOMIC_STORE(&g_cli_tree_walking, 0u);
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_wake);
        g_platform_guard->buf_release(walk->read_text, g_cli_code_owner);
        g_platform_guard->buf_release(walk->read_symbols, g_cli_code_owner);
        g_platform_guard->buf_release(walk->file_bytes, g_cli_code_owner);
        g_platform_guard->buf_release(walk->mount_name, g_cli_code_owner);
        g_platform_guard->buf_release(walk, g_cli_code_owner);
    }
}

void cli_tree_branches_walk(const CliSymbolsRootCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    cli_tree_run(cli_tree_seen_job, &seen);
    const unsigned long long generation = seen.generation;
    const int walked = seen.rooted && (args->count != 0u);
    CliTreeWalk *const walk = walked ? g_platform_guard->temporary_buf_alloc(sizeof(*walk), g_cli_code_owner) : NULL;
    if (walk == NULL)
    {
        return;
    }
    // the code passes out a temporary cell as the last cell there left it, and every member that the walk does not set
    // reads 0. That is no mounts, and nothing of theirs for symbols_walk_released to release
    *walk = (CliTreeWalk){0};
    walk->file_bytes = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST + CLI_FILE_SLACK, g_cli_code_owner);
    for (unsigned int at = 0u; (EMBED_ATOMIC_LOAD(&s_generation) == generation) && (at < args->count); at += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_languages_internal.reads_in, CliSymbolsReadLanguagesCtx,
                       .path = args->paths[at]))
        {
            (void)EMBED_CALL(cli_branch_walk, SymbolsCtx, .walk = walk, .root = args->root, .path = args->paths[at],
                             .generation = generation, .changed = 1);
        }
    }
    EMBED_CALL(symbols_walk_released, SymbolsCtx, .walk = walk);
}

int cli_tree_walk_progress(const CliSymbolsDoneCfg *args)
{
    *args->done = EMBED_ATOMIC_LOAD(&s_done);
    *args->total = EMBED_ATOMIC_LOAD(&s_total);
    return EMBED_ATOMIC_LOAD(&g_cli_tree_walking) && !EMBED_ATOMIC_LOAD(&s_read);
}

void cli_tree_walk_stop(void)
{
    EMBED_ATOMIC_STORE(&s_stop, 1u);
}

int cli_tree_unwalked(void)
{
    return EMBED_ATOMIC_LOAD(&g_cli_tree_walking) && !EMBED_ATOMIC_LOAD(&s_read);
}

int cli_tree_unwalked_within(unsigned long long milliseconds)
{
    // the call reads the wake before the test. Thus a walk that ends between the two ends the wait at once
    const unsigned long long until = cli_clock_milliseconds() + milliseconds;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_wake);
        const unsigned long long now = cli_clock_milliseconds();
        if (!cli_tree_unwalked() || (now >= until))
        {
            return cli_tree_unwalked();
        }
        (void)EMBED_CALL(cli_wake_internal.wake_wait_seen_for, CliWakeCtx, .wake = &s_wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
}
