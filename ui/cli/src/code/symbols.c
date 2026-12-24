// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols.c: how well a query names a name, and the tree. The filesystem is its trunk, and its files are its branches.
// The code lists the tree one time when it opens, each file a branch under its closest parent. It walks the tree one
// time on a thread of its own, and applies each branch's grammar as it reads it. It saves the declarations in a cell of
// their own, which symbols.c searches. Each change after that joins, leaves or walks the one branch that it names.
//
// The code walks the files of each mount beside the tree as the tree's own, by their mounts' names
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../editor/files.h"
#include "../text/sift.h"
#include "../text/sort.h"
#include "symbols_internal.h"
#include "symbols_tree.h"

#include "embed_dispatch_layout.h"

// a cell's bytes, counted toward the largest stored
static void cli_branch_cell_count(const CliSymbolsTreeCfg *args);
// a branch let go: its place taken out of the paths' table and its cell given back. Each folder over it left with
// nothing under it goes in turn
static void cli_branch_leave(const CliSymbolsTreeFileCfg *args);
// the found files, how many and the bytes of their paths with their ends
static void cli_branch_files_count(const CliSymbolsTreeCountCfg *args);
// every branch let go with the table's cells
static void cli_tree_clear(void);

typedef struct
{
    void (*branch_cell_count)(const CliSymbolsTreeCfg *args);
} CliSymbolsTreeNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeNs, branch_cell_count);
EMBED_TABLE_STORAGE CliSymbolsTreeNs cli_symbols_tree EMBED_UNUSED = {
    .branch_cell_count = cli_branch_cell_count,
};

typedef struct
{
    void (*branch_leave)(const CliSymbolsTreeFileCfg *args);
} CliSymbolsTreeFileNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeFileNs, branch_leave);
EMBED_TABLE_STORAGE CliSymbolsTreeFileNs cli_symbols_tree_file EMBED_UNUSED = {
    .branch_leave = cli_branch_leave,
};

typedef struct
{
    void (*branch_files_count)(const CliSymbolsTreeCountCfg *args);
} CliSymbolsTreeCountNs;
EMBED_TABLE_LAYOUT(CliSymbolsTreeCountNs, branch_files_count);
EMBED_TABLE_STORAGE CliSymbolsTreeCountNs cli_symbols_tree_count EMBED_UNUSED = {
    .branch_files_count = cli_branch_files_count,
};

// The tree's state. The top, whether the store holds that tree, and the table are the store's, and only a job of the
// tree reads and writes them. The rest are atomic words that a caller reads between its jobs. That is the generation
// that a listing goes for, 0 for none, whether a listing ended, whether git listed it, and when it was last listed.
//
// Then whether a walk goes, whether one ended, and the mounts it went over. Then how far it went, and whether a
// caller asks for a stop. Then which opening of the tree it is, and whether the thread of the walk runs
static char s_cli_tree_root[PATH_MAX_LEN];

// how many of the CLI_BRANCHES_MAX places the branches took (symbols.c)
static unsigned int s_cli_branch_count;

// whether a walk goes (symbols.c)
static embed_atomic_u32 s_cli_tree_walking;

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

static int s_rooted;
static embed_atomic_u32 s_list_result;
static embed_atomic_u64 s_listing;
static embed_atomic_u32 s_git;
static embed_atomic_u64 s_listing_at;

static embed_atomic_u32 s_read;
static embed_atomic_u64 s_walked_mounts;
static embed_atomic_u64 s_done;
static embed_atomic_u64 s_total;
static embed_atomic_u32 s_stop;
static embed_atomic_u64 s_generation;
static embed_atomic_u32 s_running;
static Wake s_wake = WAKE_INIT;

// the thread that walks the tree
static Thread s_thread;

// The jobs of the tree, on a claim and job ring of their own
static JobRing s_tree_jobs = JOB_RING_INIT(s_tree_jobs);

void cli_tree_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_tree_jobs, run, context);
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
    *taken = (EMBED_ATOMIC_LOAD(&s_cli_tree_walking) == 0u);
    if (*taken)
    {
        EMBED_ATOMIC_STORE(&s_cli_tree_walking, 1u);
    }
}

// the walk marked as ended, as a job of the tree
static void cli_tree_walk_given_job(void *context)
{
    (void)context;
    EMBED_ATOMIC_STORE(&s_cli_tree_walking, 0u);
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
    g_platform_guard->buf_release(walk->read_text, g_code_owner);
    g_platform_guard->buf_release(walk->read_symbols, g_code_owner);
    g_platform_guard->buf_release(walk->file_bytes, g_code_owner);
    g_platform_guard->buf_release(walk->mount_name, g_code_owner);
    g_platform_guard->buf_release(walk, g_code_owner);
}
// a file's stamp, one word its time and its size both change, never 0, which a branch not stamped reads
EMBED_INLINE unsigned long long cli_branch_stamp(const SymbolsCtx *args)
{
    return (args->written ^ ((args->size << 44u) | (args->size >> 20u))) | 1ULL;
}

// A declaration read: its name, and its type's text where the file's declarations have not read it before, after the
// name with its NUL
static void cli_leaf_declare(const DeclaredCfg *args)
{
    CliTreeWalk *const read_state = (CliTreeWalk *)args->context;
    unsigned int type_at = CLI_SYMBOLS_TYPE_NEW;
    for (unsigned int at = 0u; (type_at == CLI_SYMBOLS_TYPE_NEW) && (at < read_state->types); at += 1u)
    {
        type_at = cellul.eq(&(CatenaFinitaCfg){
                      .src = read_state->read_text + read_state->type[at], .other = args->type, .cap = POOL_BYTES})
                      ? read_state->type[at]
                      : CLI_SYMBOLS_TYPE_NEW;
    }
    const unsigned long long type_length =
        (type_at == CLI_SYMBOLS_TYPE_NEW) ? cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES}) + 1ULL
                                          : 0ULL;
    if ((read_state->read_count >= (CLI_SYMBOLS_LARGEST / 4u)) ||
        ((read_state->read_used + args->length + type_length) > CLI_SYMBOLS_LARGEST))
    {
        return;
    }
    if (read_state->symbol_capacity == 0u)
    {
        read_state->read_symbols = g_platform_guard->temporary_buf_alloc(
            (unsigned long long)(CLI_SYMBOLS_LARGEST / 4u) * sizeof(CliDeclaration), g_code_owner);
        read_state->read_text = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST, g_code_owner);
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
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1ULL;
    const unsigned long long symbols_size = args->walk_read->read_count * sizeof(CliDeclaration);
    const unsigned long long bytes = symbols_size + path_length + args->walk_read->read_used;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_code_owner);
    if (cell == NULL)
    {
        return 0;
    }
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    (void)g_platform_guard->movable_buf_release(branch.cell, g_code_owner);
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
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
    unsigned long long size = 0ULL;
    unsigned long long written = 0ULL;
    const int stamped = EMBED_CALL(path_size_internal.file_stamp, PathSizeCtx, .path = full, .size_pointer = &size,
                                   .changed = &written) &&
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
                       EMBED_CALL(path_from_internal.file_read_at, PathFromCtx, .path = full, .from = 0ULL,
                                  .bytes_bytes = args->walk->file_bytes, .count_u64 = size, .got = &mapped_size);
    const unsigned long long read = mapped ? mapped_size : QRY_MEMBER_UNREAD;
    args->walk->read_count = 0u;
    args->walk->read_used = 0u;
    args->walk->types = 0u;
    if (read != QRY_MEMBER_UNREAD)
    {
        memor.set(&(MemoriaCfg){.dst = args->walk->file_bytes + read, .val = 0, .bytes = FILE_SLACK});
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
static void cli_mount_branch_walk(const EachPathLengthCfg *args)
{
    const char *path = args->path;
    CliMountWalk *const mount = (CliMountWalk *)args->context;
    char named[PATH_MAX_LEN];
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
    // Explicit cast reads the context as the top of the walk, sized for PATH_MAX_LEN
    char *const root = (char *)context;
    memor.cpy(&(MemoriaCfg){.dst = root,
                            .src = s_cli_tree_root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = s_cli_tree_root, .cap = POOL_BYTES}) + 1u});
    unsigned int files = 0u;
    unsigned long long file_bytes = 0ULL;
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = &files,
               .bytes_u64s = &file_bytes);
    EMBED_ATOMIC_STORE(&s_done, 0ULL);
    EMBED_ATOMIC_STORE(&s_total, (unsigned long long)files);
    for (unsigned int at = 0u; at < s_cli_branch_count; at += 1u)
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
    for (unsigned int at = 0u; !end->stopped && (at < s_cli_branch_count); at += 1u)
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &read);
        if (read.used && !read.seen && (read.parent == CLI_BRANCH_MOUNTED))
        {
            EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = at);
        }
    }
    EMBED_ATOMIC_STORE(&s_cli_tree_walking, 0u);
    EMBED_ATOMIC_STORE(&s_read, 1u);
}

// The end of a walk that the close of the pool refused a pass: the walk's running word cleared and its waiters woken.
// Both are static. Thus a waiter that holds a pass of its own ends, and the drain of the close ends with it. The walk
// gives back none of its cells, since the process ends
static void cli_tree_walk_refused(void)
{
    EMBED_ATOMIC_STORE(&s_running, 0u);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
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
    char root[PATH_MAX_LEN];
    cli_tree_run(cli_walk_begun_job, root);
    int stopped = 0;
    unsigned int at = 0u;
    char path[PATH_MAX_LEN];
    while (!stopped && EMBED_CALL(code_tree_next_file, SymbolsAtCfg, .at = &at, .path_out = path))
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
            char named[PATH_MAX_LEN];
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
            EMBED_CALL(cli_files_root_each_context.walk, FilesRootEachContextCfg, .root = walk->mount_path[mounted],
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
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

static void cli_tree_forgotten_run(void)
{
    (void)EMBED_ATOMIC_ADD_64(&s_generation, 1ULL);
    s_rooted = 0;
    EMBED_ATOMIC_STORE(&s_list_result, 0u);
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    EMBED_ATOMIC_STORE(&s_git, 0u);
    EMBED_ATOMIC_STORE(&s_cli_tree_walking, 0u);
    EMBED_ATOMIC_STORE(&s_read, 0u);
    EMBED_ATOMIC_STORE(&s_walked_mounts, 0ULL);
    EMBED_ATOMIC_STORE(&s_stop, 0u);
    cli_tree_clear();
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

// One call of tree_forgotten as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    int ran;
} CliTreeJobTreeForgotten;

// the job of tree_forgotten, run by the thread that holds the claim of the tree
static void cli_tree_forgotten_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeForgotten *const call = (CliTreeJobTreeForgotten *)context;
    call->ran = 1;
    cli_tree_forgotten_run();
}

void tree_forgotten(void)
{
    CliTreeJobTreeForgotten call = {0};
    cli_tree_run(cli_tree_forgotten_job, &call);
}

// whether the tree stored is the tree at `root`. The caller runs in a job of the tree
EMBED_INLINE int cli_tree_rooted_at(const SymbolsCtx *args)
{
    return s_rooted && (cellul.eq(&(CatenaFinitaCfg){.src = s_cli_tree_root, .other = args->root, .cap = POOL_BYTES}));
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
    memor.cpy(&(MemoriaCfg){.dst = s_cli_tree_root,
                            .src = root,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = root, .cap = POOL_BYTES}) + 1u});
    s_rooted = 1;
    EMBED_ATOMIC_STORE(&s_list_result, 0u);
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    EMBED_ATOMIC_STORE(&s_cli_tree_walking, 0u);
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
    TreeChange emit;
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
        EMBED_ATOMIC_STORE(&s_listing_at, clock_milliseconds());
        EMBED_ATOMIC_STORE(&s_listing, 0ULL);
    }
}

// A listing that goes on: which opening of the tree it is for, and whom the code tells of each path that it joins
typedef struct
{
    unsigned long long generation;
    TreeChange emit;
    void *context;
} CliTreeListing;

// one path listed. The call marks its branch seen where it is there, and else joins the branch and tells of it. The
// call runs as a job of the tree
static void cli_tree_path_list_run(const EachPathLengthCfg *args)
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
                EMBED_CALL(listing->emit, EachPathTypeCfg, .context = listing->context, .path = path,
                           .type = CHANGE_ADDED);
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
    const EachPathLengthCfg *args;
} CliTreeJobTreePathList;

// the job of cli_tree_path_list, run by the thread that holds the claim of the tree
static void cli_tree_path_list_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTreeJobTreePathList *const call = (const CliTreeJobTreePathList *)context;
    cli_tree_path_list_run(call->args);
}

static void cli_tree_path_list(const EachPathLengthCfg *args)
{
    CliTreeJobTreePathList call = {args};
    cli_tree_run(cli_tree_path_list_job, &call);
}

void symbols_tree_list(const SymbolsContextCfg *args)
{
    unsigned long long generation = 0ULL;
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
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
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
    }
    CliTreeListing listing = {generation, NULL, NULL};
    int git = 0;
    (void)EMBED_CALL(cli_files_root_each_context.list, FilesRootEachContextCfg, .root = args->root,
                     .each = cli_tree_path_list, .context = &listing, .git_pointer = &git);
    CliTreeListed listed = {generation, git, 1, NULL, NULL};
    cli_tree_run(cli_tree_listed_job, &listed);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

int code_tree_is_list(const SymbolsRootCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    cli_tree_run(cli_tree_seen_job, &seen);
    return seen.rooted && seen.listed;
}

int tree_git(void)
{
    return (int)EMBED_ATOMIC_LOAD(&s_git);
}

unsigned long long tree_listing_at(void)
{
    return EMBED_ATOMIC_LOAD(&s_listing_at);
}

static void cli_tree_files_count_run(const SymbolsCountCfg *args)
{
    EMBED_CALL(cli_symbols_tree_count.branch_files_count, CliSymbolsTreeCountCfg, .count = args->count_pointer,
               .bytes_u64s = args->bytes);
}

// One call of code_tree_files_count as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsCountCfg *args;
} CliTreeJobTreeFilesCount;

// the job of code_tree_files_count, run by the thread that holds the claim of the tree
static void cli_tree_files_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTreeJobTreeFilesCount *const call = (const CliTreeJobTreeFilesCount *)context;
    cli_tree_files_count_run(call->args);
}

void code_tree_files_count(const SymbolsCountCfg *args)
{
    CliTreeJobTreeFilesCount call = {args};
    cli_tree_run(cli_tree_files_count_job, &call);
}

static int cli_tree_next_file_run(const SymbolsAtCfg *args)
{
    unsigned int *at = args->at;
    for (unsigned int place = *at; place < s_cli_branch_count; place += 1u)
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

// One call of code_tree_next_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsAtCfg *args;
    int result;
} CliTreeJobTreeNextFile;

// the job of code_tree_next_file, run by the thread that holds the claim of the tree
static void cli_tree_next_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeNextFile *const call = (CliTreeJobTreeNextFile *)context;
    call->result = cli_tree_next_file_run(call->args);
}

int code_tree_next_file(const SymbolsAtCfg *args)
{
    CliTreeJobTreeNextFile call = {args, 0};
    cli_tree_run(cli_tree_next_file_job, &call);
    return call.result;
}

static int cli_tree_has_file_run(const SymbolsPathNameCfg *args)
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

// One call of symbols_tree_has_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFile;

// the job of symbols_tree_has_file, run by the thread that holds the claim of the tree
static void cli_tree_has_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFile *const call = (CliTreeJobTreeHasFile *)context;
    call->result = cli_tree_has_file_run(call->args);
}

int symbols_tree_has_file(const SymbolsPathNameCfg *args)
{
    CliTreeJobTreeHasFile call = {args, 0};
    cli_tree_run(cli_tree_has_file_job, &call);
    return call.result;
}

static int cli_tree_has_folder_run(const SymbolsPathNameCfg *args)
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

// One call of symbols_tree_has_folder as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathNameCfg *args;
    int result;
} CliTreeJobTreeHasFolder;

// the job of symbols_tree_has_folder, run by the thread that holds the claim of the tree
static void cli_tree_has_folder_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeHasFolder *const call = (CliTreeJobTreeHasFolder *)context;
    call->result = cli_tree_has_folder_run(call->args);
}

int symbols_tree_has_folder(const SymbolsPathNameCfg *args)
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
    for (unsigned int at = 0u; (at < s_cli_branch_count) && branch.used; at += 1u)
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

void code_tree_mirror(const SymbolsRootCfg *args)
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
        g_platform_guard->temporary_buf_alloc((unsigned long long)args->count * sizeof(const char *), g_code_owner);
    unsigned char *const ignored = g_platform_guard->temporary_buf_alloc(args->count, g_code_owner);
    if ((joining == NULL) || (ignored == NULL))
    {
        g_platform_guard->buf_release((void *)joining, g_code_owner);
        g_platform_guard->buf_release(ignored, g_code_owner);
        return;
    }
    CliTreeListing listing = {generation, NULL, NULL};
    unsigned int joins = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        const char *const path = args->paths[at];
        if ((path[0] == '\0') || EMBED_CALL(files_git.path_skip, FilesGitCfg, .path = path, .git = git))
        {
            continue;
        }
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = path, .joined = full);
        if (EMBED_CALL(query_path_seconds_internal.is_folder, QueryPathSecondsCtx, .path = full))
        {
            (void)EMBED_CALL(cli_files_root_each.folder_list, FilesRootEachCfg, .root = args->root, .folder = path,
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
        EMBED_CALL(cli_files_root_paths.ignored_read, FilesRootPathsCfg, .root = args->root, .paths = joining,
                   .count = joins, .ignored = ignored);
    }
    CliMirrorJoins joined = {joining, ignored, joins, generation};
    cli_tree_run(cli_mirror_joins_job, &joined);
    g_platform_guard->buf_release((void *)joining, g_code_owner);
    g_platform_guard->buf_release(ignored, g_code_owner);
}

// each branch that no mount holds marked unseen, run as a job of the tree
static void cli_tree_unseen_job(void *context)
{
    (void)context;
    for (unsigned int at = 0u; at < s_cli_branch_count; at += 1u)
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
    for (unsigned int at = 0u; listed->whole && (at < s_cli_branch_count); at += 1u)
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
            char path[PATH_MAX_LEN];
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
                       .path_out = path);
            EMBED_CALL(listed->emit, EachPathTypeCfg, .context = listed->context, .path = path, .type = CHANGE_REMOVED);
        }
        EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = at);
    }
    EMBED_ATOMIC_STORE(&s_git, (embed_u32)listed->git);
    EMBED_ATOMIC_STORE(&s_listing_at, clock_milliseconds());
    EMBED_ATOMIC_STORE(&s_listing, 0ULL);
}

void symbols_tree_relist(const SymbolsContextCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    unsigned long long generation = 0ULL;
    for (;;)
    {
        const unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
        cli_tree_run(cli_tree_seen_job, &seen);
        if (!seen.rooted || !seen.listed)
        {
            symbols_context.tree_list(args);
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
            EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
        }
    }
    cli_tree_run(cli_tree_unseen_job, NULL);
    CliTreeListing listing = {generation, args->emit, args->context};
    int git = 0;
    const int whole = EMBED_CALL(cli_files_root_each_context.list, FilesRootEachContextCfg, .root = args->root,
                                 .each = cli_tree_path_list, .context = &listing, .git_pointer = &git);
    CliTreeListed listed = {generation, git, whole, args->emit, args->context};
    cli_tree_run(cli_tree_relisted_job, &listed);
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
}

// The next file of a stamp: the tree, the generation, the place to look from and the file's path found there. Then
// whether there is one, and its place
typedef struct
{
    const char *root;
    unsigned long long generation;
    unsigned int at;
    char path[PATH_MAX_LEN];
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
                  EMBED_CALL(code_tree_next_file, SymbolsAtCfg, .at = &next->at, .path_out = next->path);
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

void symbols_tree_stamp(const SymbolsContextCfg *args)
{
    CliStampNext next = {.root = args->root, .generation = EMBED_ATOMIC_LOAD(&s_generation), .at = 0u};
    for (;;)
    {
        cli_tree_run(cli_stamp_next_job, &next);
        if (!next.found)
        {
            return;
        }
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->root, .relative = next.path, .joined = full);
        unsigned long long size = 0ULL;
        unsigned long long written = 0ULL;
        CliStampOne one = {next.place,
                           EMBED_CALL(path_size_internal.file_stamp, PathSizeCtx, .path = full, .size_pointer = &size,
                                      .changed = &written),
                           next.generation, 0ULL, 0};
        one.stamp = EMBED_CALL(cli_branch_stamp, SymbolsCtx, .size = size, .written = written);
        cli_tree_run(cli_stamp_one_job, &one);
        if (one.moved && (args->emit != NULL))
        {
            EMBED_CALL(args->emit, EachPathTypeCfg, .context = args->context, .path = next.path,
                       .type = CHANGE_MODIFIED);
        }
    }
}

// the mounts' paths folded into one word, which any mount taken or added changes
static unsigned long long cli_tree_mounts_word(void)
{
    const Mounts mounts = capacity_names_internal.mounts();
    unsigned long long word_text = 0ULL;
    for (unsigned int at = 0u; at < mounts.count; at += 1u)
    {
        // each mount read out of the process's cell
        Mount mount;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(Mount), .dst = &mount, .bytes = sizeof(mount)});
        for (const char *character = mount.path; character[0] != '\0'; character += 1)
        {
            word_text = (word_text ^ (unsigned char)character[0]) * 0x100000001b3ULL;
        }
    }
    return word_text;
}

void tree_on_walk(const SymbolsRootCfg *args)
{
    const char *root = args->root;
    EMBED_CALL(symbols_context.tree_list, SymbolsContextCfg, .root = root);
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
    unsigned int wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
    while (EMBED_ATOMIC_LOAD(&s_running))
    {
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_wake, .seen = wake_seen);
        wake_seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
    }
    // the walk's own cells live for the one walk on its thread: takes of the temporary tier, given back as it ends
    CliTreeWalk *const walk = g_platform_guard->temporary_buf_alloc(sizeof(*walk), g_code_owner);
    if (walk == NULL)
    {
        cli_tree_run(cli_tree_walk_given_job, NULL);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
        return;
    }
    const Mounts mounts = capacity_names_internal.mounts();
    // the mounts' names and paths in one cell sized to them. The code reads each mount out of the process's cell twice:
    // for its size, then for its text
    Mount mount;
    unsigned long long mount_bytes = 2ULL * mounts.count * sizeof(*walk->mount_name);
    for (unsigned int at = 0u; at < mounts.count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(Mount), .dst = &mount, .bytes = sizeof(mount)});
        mount_bytes += cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = NAME_MAX_LEN}) +
                       cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = PATH_MAX_LEN}) + 2ULL;
    }
    walk->mount_name = (mounts.count != 0u) ? g_platform_guard->temporary_buf_alloc(mount_bytes, g_code_owner) : NULL;
    walk->mounts = (walk->mount_name != NULL) ? mounts.count : 0u;
    walk->mount_path = (walk->mount_name != NULL) ? (walk->mount_name + mounts.count) : NULL;
    char *mount_text = (walk->mount_name != NULL) ? (char *)(void *)(walk->mount_path + mounts.count) : NULL;
    for (unsigned int at = 0u; at < walk->mounts; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = mounts.cell, .offset = (embed_word)at * sizeof(Mount), .dst = &mount, .bytes = sizeof(mount)});
        const unsigned long long name_size =
            cellul.len(&(CatenaFinitaCfg){.src = mount.name, .cap = NAME_MAX_LEN}) + 1ULL;
        memor.cpy(&(MemoriaCfg){.dst = mount_text, .src = mount.name, .bytes = name_size});
        walk->mount_name[at] = mount_text;
        mount_text += name_size;
        const unsigned long long path_size =
            cellul.len(&(CatenaFinitaCfg){.src = mount.path, .cap = PATH_MAX_LEN}) + 1ULL;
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
    walk->file_bytes = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST + FILE_SLACK, g_code_owner);
    s_thread.run = cli_tree_walk;
    s_thread.context = walk;
    // the thread runs from before its start, so that its end, which stores 0, comes after this store
    EMBED_ATOMIC_STORE(&s_running, 1u);
    if (!EMBED_CALL(thread_internal.thread_start, ThreadCtx, .thread = &s_thread))
    {
        EMBED_ATOMIC_STORE(&s_running, 0u);
        EMBED_ATOMIC_STORE(&s_cli_tree_walking, 0u);
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_wake);
        g_platform_guard->buf_release(walk->read_text, g_code_owner);
        g_platform_guard->buf_release(walk->read_symbols, g_code_owner);
        g_platform_guard->buf_release(walk->file_bytes, g_code_owner);
        g_platform_guard->buf_release(walk->mount_name, g_code_owner);
        g_platform_guard->buf_release(walk, g_code_owner);
    }
}

void code_tree_branches_walk(const SymbolsRootCfg *args)
{
    CliTreeSeen seen = {.root = args->root};
    cli_tree_run(cli_tree_seen_job, &seen);
    const unsigned long long generation = seen.generation;
    const int walked = seen.rooted && (args->count != 0u);
    CliTreeWalk *const walk = walked ? g_platform_guard->temporary_buf_alloc(sizeof(*walk), g_code_owner) : NULL;
    if (walk == NULL)
    {
        return;
    }
    // the code passes out a temporary cell as the last cell there left it, and every member that the walk does not set
    // reads 0. That is no mounts, and nothing of theirs for symbols_walk_released to release
    *walk = (CliTreeWalk){0};
    walk->file_bytes = g_platform_guard->temporary_buf_alloc(CLI_SYMBOLS_LARGEST + FILE_SLACK, g_code_owner);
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

int code_tree_walk_progress(const SymbolsDoneCfg *args)
{
    *args->done = EMBED_ATOMIC_LOAD(&s_done);
    *args->total = EMBED_ATOMIC_LOAD(&s_total);
    return EMBED_ATOMIC_LOAD(&s_cli_tree_walking) && !EMBED_ATOMIC_LOAD(&s_read);
}

void tree_walk_stop(void)
{
    EMBED_ATOMIC_STORE(&s_stop, 1u);
}

int tree_unwalked(void)
{
    return EMBED_ATOMIC_LOAD(&s_cli_tree_walking) && !EMBED_ATOMIC_LOAD(&s_read);
}

int tree_unwalked_within(unsigned long long milliseconds)
{
    // the call reads the wake before the test. Thus a walk that ends between the two ends the wait at once
    const unsigned long long until = clock_milliseconds() + milliseconds;
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_wake);
        const unsigned long long now = clock_milliseconds();
        if (!tree_unwalked() || (now >= until))
        {
            return tree_unwalked();
        }
        (void)EMBED_CALL(wake_internal.wake_wait_seen_for, WakeCtx, .wake = &s_wake, .seen = seen,
                         .milliseconds_u64 = until - now);
    }
}

// The branches that the tree stores, their records in chunks of CLI_BRANCH_CHUNK places. Each chunk is
// a movable cell, taken as the first place in it fills and given back as its last place empties. The chunks' tokens are
// a static table. The call finds each branch by its path through a static order of the branches, sorted by the hash of
// the path. A run of the newest goes beside it. Each knows its closest parent

// every file a table can name, and the one taken while the cell it replaces still is
_Static_assert(CLI_BRANCHES_MAX < PLATFORM_POOL_MOVABLE, "the movable cells cannot name every symbol file");

// the places of one chunk as a two's power, and the chunks. Also the words of a chunk's bitmap of places in use, and
// the records of the run of the newest branches
#define CLI_BRANCH_CHUNK_SHIFT 10u
#define CLI_BRANCH_CHUNK (1u << CLI_BRANCH_CHUNK_SHIFT)
#define CLI_BRANCH_CHUNKS (CLI_BRANCHES_MAX / CLI_BRANCH_CHUNK)
#define CLI_BRANCH_CHUNK_WORDS (CLI_BRANCH_CHUNK / 64u)
#define CLI_BRANCH_RUN 256u
_Static_assert((CLI_BRANCH_CHUNKS * CLI_BRANCH_CHUNK) == CLI_BRANCHES_MAX, "the chunks cover every place");

static unsigned int s_cell_max;
// each chunk's cell, NULL where no place of it is in use. Also its places in use, and a bit for each in use
static const CarcerMovableEntry *s_chunk[CLI_BRANCH_CHUNKS];
static unsigned int s_chunk_used[CLI_BRANCH_CHUNKS];
static unsigned long long s_chunk_bits[CLI_BRANCH_CHUNKS][CLI_BRANCH_CHUNK_WORDS];
// a record of a branch: the hash of its path and its place, CLI_BRANCHES_MAX in the order where the branch left
typedef struct
{
    unsigned long long hash;
    unsigned int place;
} CliBranchRecord;

// The order: a record for each merged branch, sorted by the hash, `s_ordered` of them, `s_emptied` of them marked
// empty. The run: the records of the branches put since the last merge, in the order that the call put them,
// `s_run_count` of them. The room: what the sort of a full run writes as it merges
static CliBranchRecord s_order[CLI_BRANCHES_MAX];
static unsigned int s_ordered;
static unsigned int s_emptied;
static CliBranchRecord s_run[CLI_BRANCH_RUN];
static unsigned int s_run_count;
// the files located and their paths' bytes
static unsigned int s_files;
static unsigned long long s_file_bytes;

typedef struct
{
    const char *path;
    unsigned int file;
    unsigned long long bytes;
    unsigned int parent;
    int folder;
    const CarcerMovableEntry *entry;
} SymbolsTableCtx;
EMBED_INLINE unsigned long long cli_hash(const SymbolsTableCtx *args)
{
    unsigned long long value = 0xcbf29ce484222325ULL;
    for (const char *at = args->path; at[0] != '\0'; at += 1)
    {
        value = (value ^ (unsigned char)at[0]) * 0x100000001b3ULL;
    }
    return value;
}

// the order of two records, by the hash of the path: below 0, 0 or above 0
static int cli_record_order(const void *left, const void *right)
{
    const CliBranchRecord *const one = (const CliBranchRecord *)left;
    const CliBranchRecord *const other = (const CliBranchRecord *)right;
    return (one->hash < other->hash) ? -1 : ((one->hash > other->hash) ? 1 : 0);
}

// What one call of cli_run_merged works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliBranchRecord run_room[CLI_BRANCH_RUN];
} CliRunMergedCell;

// cli_run_merged, working in `cell`
EMBED_INLINE void cli_run_merged_with(const SymbolsTableCtx *args, CliRunMergedCell *cell)
{
    (void)args;
    (void)memor.sort(&(MemoriaCfg){.dst = s_run,
                                   .scratch = cell->run_room,
                                   .count = s_run_count,
                                   .bytes = sizeof(CliBranchRecord),
                                   .order = cli_record_order});
    // the records kept from the order, moved down over the empty ones, then the merge from the end of both
    unsigned int retained = 0u;
    for (unsigned int at = 0u; at < s_ordered; at += 1u)
    {
        if (s_order[at].place != CLI_BRANCHES_MAX)
        {
            s_order[retained] = s_order[at];
            retained += 1u;
        }
    }
    unsigned int from_order = retained;
    unsigned int from_run = s_run_count;
    unsigned int to = retained + s_run_count;
    while (from_run != 0u)
    {
        const int order_first = (from_order != 0u) && (s_order[from_order - 1u].hash > s_run[from_run - 1u].hash);
        to -= 1u;
        if (order_first)
        {
            from_order -= 1u;
            s_order[to] = s_order[from_order];
        }
        else
        {
            from_run -= 1u;
            s_order[to] = s_run[from_run];
        }
    }
    s_ordered = retained + s_run_count;
    s_emptied = 0u;
    s_run_count = 0u;
}

// the run sorted once and merged into the order from its end, each record marked empty taken out as it goes
EMBED_INLINE void cli_run_merged(const SymbolsTableCtx *args)
{
    CliRunMergedCell *const cell = g_platform_guard->temporary_buf_alloc(sizeof(*cell), g_code_owner);
    if (cell == NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = sizeof(*cell)});
    cli_run_merged_with(args, cell);
    g_platform_guard->buf_release(cell, g_code_owner);
}

// the first record of the order at or past `hash`, by a binary search: its place in the order, `s_ordered` where none
EMBED_INLINE unsigned int cli_order_from(unsigned long long hash)
{
    unsigned int low = 0u;
    unsigned int high = s_ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (s_order[middle].hash < hash)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// 1 where the branch at `place` stores the path `path`, `bytes` of it with its end
EMBED_INLINE int cli_branch_is(unsigned int place, const char *path, embed_word bytes)
{
    CliTreeBranch branch;
    EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = place, .branch_out = &branch);
    return g_platform_guard->movable_buf_compare(
               &(CarcerMovableCfg){.cell = branch.cell, .offset = branch.path, .src = path, .bytes = bytes}) == 0;
}

void cli_branch_read(const CliSymbolsTreeAtCfg *args)
{
    const CarcerMovableEntry *const chunk = s_chunk[args->file >> CLI_BRANCH_CHUNK_SHIFT];
    if (chunk == NULL)
    {
        // a place of no chunk is free
        memor.set(&(MemoriaCfg){.dst = args->branch_out, .val = 0, .bytes = sizeof(*args->branch_out)});
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = chunk,
        .offset = (unsigned long long)(args->file & (CLI_BRANCH_CHUNK - 1u)) * sizeof(CliTreeBranch),
        .dst = args->branch_out,
        .bytes = sizeof(CliTreeBranch)});
}

void cli_branch_write(const CliSymbolsTreeAtCfg *args)
{
    const CarcerMovableEntry *const chunk = s_chunk[args->file >> CLI_BRANCH_CHUNK_SHIFT];
    if (chunk == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = chunk,
        .offset = (unsigned long long)(args->file & (CLI_BRANCH_CHUNK - 1u)) * sizeof(CliTreeBranch),
        .src = args->branch,
        .bytes = sizeof(CliTreeBranch)});
}

char *cli_branch_copy_alloc(void)
{
    return g_platform_guard->temporary_buf_alloc(s_cell_max, g_code_owner);
}

const char *cli_branch_copy_path(const CliSymbolsTreeBranchScratchCfg *args)
{
    return args->scratch_read + args->branch->path;
}

const CliDeclaration *cli_branch_copy_declarations(const CliSymbolsTreeBranchScratchCfg *args)
{
    return (const CliDeclaration *)(const void *)args->scratch_read;
}

void cli_branch_path_read(const CliSymbolsTreeBranchPathCfg *args)
{
    const embed_word measured = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = args->branch->cell, .offset = args->branch->path});
    const embed_word bytes = (measured < PATH_MAX_LEN) ? measured : (PATH_MAX_LEN - 1u);

    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->branch->cell, .offset = args->branch->path, .dst = args->path_out, .bytes = bytes});
    args->path_out[bytes] = '\0';
}

static void cli_branch_cell_count(const CliSymbolsTreeCfg *args)
{
    s_cell_max = (args->bytes > s_cell_max) ? args->bytes : s_cell_max;
}

unsigned int cli_branch_get(const CliSymbolsTreePathCfg *args)
{
    // the path with its terminator, so that a stored path it only starts differs from it there
    const embed_word bytes = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) + 1u;
    const unsigned long long hash = cli_hash(&(SymbolsTableCtx){.path = args->path});
    for (unsigned int at = 0u; at < s_run_count; at += 1u)
    {
        if ((s_run[at].hash == hash) && cli_branch_is(s_run[at].place, args->path, bytes))
        {
            return s_run[at].place;
        }
    }
    for (unsigned int at = cli_order_from(hash); (at < s_ordered) && (s_order[at].hash == hash); at += 1u)
    {
        if ((s_order[at].place != CLI_BRANCHES_MAX) && cli_branch_is(s_order[at].place, args->path, bytes))
        {
            return s_order[at].place;
        }
    }
    return CLI_BRANCHES_MAX;
}

// `bytes` of zeros written from the start of the movable cell `cell`, a block at a time
EMBED_INLINE void cli_cell_zeroed(const SymbolsTableCtx *args)
{
    static const unsigned char s_zeros[4096];
    for (unsigned long long done = 0ULL; done < args->bytes; done += sizeof(s_zeros))
    {
        const unsigned long long step =
            ((args->bytes - done) < sizeof(s_zeros)) ? (args->bytes - done) : sizeof(s_zeros);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->entry, .offset = done, .src = s_zeros, .bytes = step});
    }
}

// a free place taken: the first free place of the first chunk with room. The call takes and zeroes the chunk's cell
// where none is, and sets the place's bit. The place, or CLI_BRANCHES_MAX where no place is free or the cells cannot
// meet the chunk
EMBED_INLINE unsigned int cli_place_taken(const SymbolsTableCtx *args)
{
    (void)args;
    unsigned int chunk = 0u;
    while ((chunk < CLI_BRANCH_CHUNKS) && (s_chunk_used[chunk] == CLI_BRANCH_CHUNK))
    {
        chunk += 1u;
    }
    if (chunk == CLI_BRANCH_CHUNKS)
    {
        return CLI_BRANCHES_MAX;
    }
    if (s_chunk[chunk] == NULL)
    {
        s_chunk[chunk] = g_platform_guard->movable_buf_alloc(
            (unsigned long long)CLI_BRANCH_CHUNK * sizeof(CliTreeBranch), g_code_owner);
        if (s_chunk[chunk] == NULL)
        {
            return CLI_BRANCHES_MAX;
        }
        EMBED_CALL(cli_cell_zeroed, SymbolsTableCtx, .entry = s_chunk[chunk],
                   .bytes = (unsigned long long)CLI_BRANCH_CHUNK * sizeof(CliTreeBranch));
    }
    unsigned int bits_at = 0u;
    while (s_chunk_bits[chunk][bits_at] == ~0ULL)
    {
        bits_at += 1u;
    }
    unsigned int bit = 0u;
    while (((s_chunk_bits[chunk][bits_at] >> bit) & 1ULL) != 0ULL)
    {
        bit += 1u;
    }
    s_chunk_bits[chunk][bits_at] |= 1ULL << bit;
    s_chunk_used[chunk] += 1u;
    const unsigned int place = (chunk << CLI_BRANCH_CHUNK_SHIFT) + (bits_at * 64u) + bit;
    s_cli_branch_count = (place >= s_cli_branch_count) ? place + 1u : s_cli_branch_count;
    return place;
}

// the place that `file` left: its bit cleared, and its chunk's cell given back where no place of it is in use
EMBED_INLINE void cli_place_left(const SymbolsTableCtx *args)
{
    const unsigned int chunk = args->file >> CLI_BRANCH_CHUNK_SHIFT;
    const unsigned int inside = args->file & (CLI_BRANCH_CHUNK - 1u);
    s_chunk_bits[chunk][inside / 64u] &= ~(1ULL << (inside % 64u));
    s_chunk_used[chunk] -= 1u;
    if (s_chunk_used[chunk] == 0u)
    {
        (void)g_platform_guard->movable_buf_release(s_chunk[chunk], g_code_owner);
        s_chunk[chunk] = NULL;
    }
}

// the record of the branch `file`, of the path `path`, taken out. From the run, the run's last record goes in its
// place. From the order, it stays marked empty there until the next merge
EMBED_INLINE void cli_bucket_unlinked(const SymbolsTableCtx *args)
{
    const unsigned long long hash = cli_hash(args);
    for (unsigned int at = 0u; at < s_run_count; at += 1u)
    {
        if (s_run[at].place == args->file)
        {
            s_run_count -= 1u;
            s_run[at] = s_run[s_run_count];
            return;
        }
    }
    for (unsigned int at = cli_order_from(hash); (at < s_ordered) && (s_order[at].hash == hash); at += 1u)
    {
        if (s_order[at].place == args->file)
        {
            s_order[at].place = CLI_BRANCHES_MAX;
            s_emptied += 1u;
            return;
        }
    }
}

// the branch of `path`, `bytes` with its end, joined under `parent`: its place, or CLI_BRANCHES_MAX where the table or
// the cells cannot meet it
EMBED_INLINE unsigned int cli_branch_init(const SymbolsTableCtx *args)
{
    unsigned long long bytes = args->bytes;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_code_owner);
    if (cell == NULL)
    {
        return CLI_BRANCHES_MAX;
    }
    const unsigned int place = EMBED_CALL(cli_place_taken, SymbolsTableCtx, .file = 0u);
    if (place == CLI_BRANCHES_MAX)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_code_owner);
        return CLI_BRANCHES_MAX;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = args->path, .bytes = bytes});
    // a path is below PATH_MAX_LEN, which an unsigned int counts
    const CliTreeBranch branch = {.cell = cell,
                                  .bytes = (unsigned int)bytes,
                                  .used = 1,
                                  .folder = args->folder,
                                  .seen = 1,
                                  .parent = args->parent};
    EMBED_CALL(cli_branch_write, CliSymbolsTreeAtCfg, .file = place, .branch = &branch);
    // the branch's record into the run, the run merged into the order first where it is full
    if (s_run_count == CLI_BRANCH_RUN)
    {
        EMBED_CALL(cli_run_merged, SymbolsTableCtx, .file = 0u);
    }
    s_run[s_run_count] = (CliBranchRecord){cli_hash(args), place};
    s_run_count += 1u;
    EMBED_CALL(cli_symbols_tree.branch_cell_count, CliSymbolsTreeCfg, .bytes = (unsigned int)bytes);
    if (args->parent < CLI_BRANCHES_MAX)
    {
        CliTreeBranch above;
        EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = args->parent, .branch_out = &above);
        above.below += 1u;
        EMBED_CALL(cli_branch_write, CliSymbolsTreeAtCfg, .file = args->parent, .branch = &above);
    }
    s_files += (!args->folder && (args->parent != CLI_BRANCH_MOUNTED)) ? 1u : 0u;
    s_file_bytes += (!args->folder && (args->parent != CLI_BRANCH_MOUNTED)) ? bytes : 0ULL;
    return place;
}

unsigned int cli_branch_exists(const CliSymbolsTreePathCfg *args)
{
    const unsigned int found = cli_symbols_tree_path.branch_get(args);
    if (found != CLI_BRANCHES_MAX)
    {
        return found;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES});
    if (length >= PATH_MAX_LEN)
    {
        return CLI_BRANCHES_MAX;
    }
    unsigned int parent = (args->path[0] == '@') ? CLI_BRANCH_MOUNTED : CLI_BRANCH_TOP;
    char above[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = above, .src = args->path, .bytes = (embed_word)length + 1u});
    for (unsigned long long slash = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->path,
                                               .at = 0ULL, .size = length, .set = "/");
         (parent != CLI_BRANCH_MOUNTED) && (slash < length);
         slash = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->path, .at = slash + 1ULL,
                            .size = length, .set = "/"))
    {
        above[slash] = '\0';
        const unsigned int folder_at =
            EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = above);
        parent = (folder_at != CLI_BRANCHES_MAX) ? folder_at
                                                 : EMBED_CALL(cli_branch_init, SymbolsTableCtx, .path = above,
                                                              .bytes = slash + 1ULL, .parent = parent, .folder = 1);
        above[slash] = '/';
        if (parent == CLI_BRANCHES_MAX)
        {
            return CLI_BRANCHES_MAX;
        }
    }
    const unsigned int place = EMBED_CALL(cli_branch_init, SymbolsTableCtx, .path = args->path, .bytes = length + 1ULL,
                                          .parent = parent, .folder = args->folder);
    if ((place == CLI_BRANCHES_MAX) && (parent < CLI_BRANCHES_MAX))
    {
        CliTreeBranch folder;
        EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = parent, .branch_out = &folder);
        if (folder.below == 0u)
        {
            EMBED_CALL(cli_symbols_tree_file.branch_leave, CliSymbolsTreeFileCfg, .file = parent);
        }
    }
    return place;
}

static void cli_branch_leave(const CliSymbolsTreeFileCfg *args)
{
    for (unsigned int at = args->file; at < CLI_BRANCHES_MAX;)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &branch);
        char path[PATH_MAX_LEN];
        EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                   .path_out = path);
        EMBED_CALL(cli_bucket_unlinked, SymbolsTableCtx, .path = path, .file = at);
        (void)g_platform_guard->movable_buf_release(branch.cell, g_code_owner);
        const unsigned int parent = branch.parent;
        if (!branch.folder && (parent != CLI_BRANCH_MOUNTED))
        {
            s_files -= 1u;
            s_file_bytes -= cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}) + 1ULL;
        }
        const CliTreeBranch left = {0};
        EMBED_CALL(cli_branch_write, CliSymbolsTreeAtCfg, .file = at, .branch = &left);
        EMBED_CALL(cli_place_left, SymbolsTableCtx, .file = at);
        unsigned int next = CLI_BRANCHES_MAX;
        if (parent < CLI_BRANCHES_MAX)
        {
            CliTreeBranch above;
            EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = parent, .branch_out = &above);
            above.below -= 1u;
            EMBED_CALL(cli_branch_write, CliSymbolsTreeAtCfg, .file = parent, .branch = &above);
            next = (above.below == 0u) ? parent : CLI_BRANCHES_MAX;
        }
        at = next;
    }
}

static void cli_branch_files_count(const CliSymbolsTreeCountCfg *args)
{
    unsigned int *count = args->count;
    unsigned long long *bytes = args->bytes_u64s;
    *count = s_files;
    *bytes = s_file_bytes;
}

static void cli_tree_clear(void)
{
    for (unsigned int at = 0u; at < s_cli_branch_count; at += 1u)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &branch);
        (void)g_platform_guard->movable_buf_release(branch.cell, g_code_owner);
    }
    s_cli_branch_count = 0u;
    for (unsigned int chunk = 0u; chunk < CLI_BRANCH_CHUNKS; chunk += 1u)
    {
        (void)g_platform_guard->movable_buf_release(s_chunk[chunk], g_code_owner);
        s_chunk[chunk] = NULL;
    }
    memor.set(&(MemoriaCfg){.dst = s_chunk_used, .val = 0, .bytes = sizeof(s_chunk_used)});
    memor.set(&(MemoriaCfg){.dst = s_chunk_bits, .val = 0, .bytes = sizeof(s_chunk_bits)});
    s_ordered = 0u;
    s_emptied = 0u;
    s_run_count = 0u;
    s_files = 0u;
    s_file_bytes = 0ULL;
}

// The tree searched: each declaration stored scored against a query, the best retained in rank

// One declaration found: its points, its file and its place among its file's declarations
typedef struct
{
    long long points;
    unsigned int file;
    unsigned int symbol;
} CliScored;
// the max declarations a search passes
#define CLI_SYMBOLS_FOUND 1024u

// the max bytes of a declaration's line written with it, and the max bytes of a file read for that line
#define CLI_SYMBOL_LINE_MAX 240ULL
#define CLI_SYMBOL_LINE_FILE_MAX (1ULL << 20u)

typedef struct
{
    const char *path;
    unsigned int line;
    VerbaLinea *out;
    const CliTreeBranch *branch;
    unsigned int symbol;
    const CliTreeBranch *one;
    unsigned int one_at;
    const CliTreeBranch *other;
    unsigned int other_at;
    unsigned int bytes;
    const CliScored *one_scored_pointer;
    const CliScored *other_scored_pointer;
    const CarcerMovableEntry *found;
    unsigned int count;
    unsigned int capacity;
} SymbolsFindCtx;

// the declaration's own line, `line` counted from 0 in the file at `path`, without the whitespace at either end and
// cut to CLI_SYMBOL_LINE_MAX bytes. A file without that line, or a file the call cannot read, gives nothing
EMBED_INLINE void find_line_write(const SymbolsFindCtx *args)
{
    const char *path = args->path;
    VerbaLinea *out = args->out;
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_code_owner);
    if (bytes == NULL)
    {
        return;
    }
    unsigned long long start = 0ULL;
    unsigned int counted = 0u;
    while ((size <= CLI_SYMBOL_LINE_FILE_MAX) && (counted < args->line) && (start < size))
    {
        start = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = (const char *)bytes, .at = start, .size = size)
                    .next;
        counted += 1u;
    }
    unsigned long long end = start;
    if (counted == args->line)
    {
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = (const char *)bytes, .at = end,
                         .size = size, .set = "\n");
    }
    end = (start + EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
                              .text = (const char *)(bytes + start), .at = end - start, .set = "\r \t"));
    start = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = (const char *)bytes, .at = start,
                       .size = end, .set = " \t");
    const unsigned long long length = ((end - start) < CLI_SYMBOL_LINE_MAX) ? (end - start) : CLI_SYMBOL_LINE_MAX;
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = out, .text_bytes = bytes + start,
               .length = length);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_code_owner);
}

// two runs of bytes in two stored files' cells ordered by their first difference over the shorter
EMBED_INLINE int find_bytes_order(const SymbolsFindCtx *args)
{
    unsigned int bytes = args->bytes;
    const embed_iword order = g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = args->one->cell,
                                                                                        .other_cell = args->other->cell,
                                                                                        .offset = args->one_at,
                                                                                        .other_offset = args->other_at,
                                                                                        .bytes = bytes});
    return (order > 0) - (order < 0);
}

// two texts in two stored files' cells ordered: a text with its terminator differs from another there at the latest
EMBED_INLINE int find_text_order(const SymbolsFindCtx *args)
{
    const embed_word measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = args->one->cell, .offset = args->one_at});
    const embed_word theirs =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = args->other->cell, .offset = args->other_at});
    const embed_word shorter = (measured < theirs) ? measured : theirs;
    // a stored text is below what an unsigned int counts
    const int order = EMBED_CALL(find_bytes_order, SymbolsFindCtx, .one = args->one, .one_at = args->one_at,
                                 .other = args->other, .other_at = args->other_at, .bytes = (unsigned int)shorter);
    if (order != 0)
    {
        return order;
    }
    if (measured < theirs)
    {
        return -1;
    }
    if (measured > theirs)
    {
        return 1;
    }
    return 0;
}

// whether one found ranks before another: more points, then by name, path, type and line
EMBED_INLINE int cli_ranks_before(const SymbolsFindCtx *args)
{
    if (args->one_scored_pointer->points != args->other_scored_pointer->points)
    {
        return args->one_scored_pointer->points > args->other_scored_pointer->points;
    }
    CliTreeBranch one_read;
    CliTreeBranch other_read;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = args->one_scored_pointer->file,
               .branch_out = &one_read);
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = args->other_scored_pointer->file,
               .branch_out = &other_read);
    const CliTreeBranch *const one_file = &one_read;
    const CliTreeBranch *const other_file = &other_read;
    CliDeclaration left = {0u, 0u, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = one_file->cell,
                            .offset = (embed_word)args->one_scored_pointer->symbol * sizeof(CliDeclaration),
                            .dst = &left,
                            .bytes = sizeof(left)});
    CliDeclaration right = {0u, 0u, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = other_file->cell,
                            .offset = (embed_word)args->other_scored_pointer->symbol * sizeof(CliDeclaration),
                            .dst = &right,
                            .bytes = sizeof(right)});
    const unsigned int shorter = (left.length < right.length) ? left.length : right.length;
    int order = EMBED_CALL(find_bytes_order, SymbolsFindCtx, .one = one_file, .one_at = left.name, .other = other_file,
                           .other_at = right.name, .bytes = shorter);
    if (order == 0)
    {
        if (left.length < right.length)
        {
            order = -1;
        }
        else if (left.length > right.length)
        {
            order = 1;
        }
        else
        {
            order = 0;
        }
    }
    order = (order != 0) ? order
                         : EMBED_CALL(find_text_order, SymbolsFindCtx, .one = one_file, .one_at = one_file->path,
                                      .other = other_file, .other_at = other_file->path);
    order = (order != 0) ? order
                         : EMBED_CALL(find_text_order, SymbolsFindCtx, .one = one_file, .one_at = left.type,
                                      .other = other_file, .other_at = right.type);
    return (order != 0) ? (order < 0) : (left.line < right.line);
}

// `one_scored_pointer` put in rank among the best `capacity` of the `count` in the movable cell `found`, after each
// that ranks before it: the count after. The call reads and writes each entry through the cell at its offset
EMBED_INLINE unsigned int cli_rank_in(const SymbolsFindCtx *args)
{
    unsigned int place = (args->count < args->capacity) ? args->count : args->capacity;
    while (place > 0u)
    {
        CliScored before;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->found, .offset = (place - 1u) * sizeof(CliScored), .dst = &before, .bytes = sizeof(before)});
        if (!EMBED_CALL(cli_ranks_before, SymbolsFindCtx, .one_scored_pointer = args->one_scored_pointer,
                        .other_scored_pointer = &before))
        {
            break;
        }
        if (place < args->capacity)
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = args->found, .offset = place * sizeof(CliScored), .src = &before, .bytes = sizeof(before)});
        }
        place -= 1u;
    }
    if (place >= args->capacity)
    {
        return args->count;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->found,
                                                                  .offset = place * sizeof(CliScored),
                                                                  .src = args->one_scored_pointer,
                                                                  .bytes = sizeof(CliScored)});
    return args->count + ((args->count < args->capacity) ? 1u : 0u);
}

static int cli_tree_names_each_run(const SymbolsPathEachCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->path);
    if (file >= CLI_BRANCHES_MAX)
    {
        return 0;
    }
    CliTreeBranch branch;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
    // the call copies the branch's cell once into a cell of its own, then reads the declarations and names there
    char *const scratch = branch.used ? cli_branch_copy_alloc() : NULL;
    if (scratch == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = branch.cell, .dst = scratch, .bytes = branch.bytes});
    const CliDeclaration *const declared = EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations,
                                                      CliSymbolsTreeBranchScratchCfg, .scratch_read = scratch);
    for (unsigned int at = 0u; at < branch.count; at += 1u)
    {
        EMBED_CALL(args->each, EachTextLengthCfg, .context = args->context, .text = scratch + declared[at].name,
                   .length = declared[at].length);
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
    return 1;
}

// One call of tree_names_each as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathEachCfg *args;
    int result;
} CliTreeJobTreeNamesEach;

// the job of tree_names_each, run by the thread that holds the claim of the tree
static void cli_tree_names_each_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeNamesEach *const call = (CliTreeJobTreeNamesEach *)context;
    call->result = cli_tree_names_each_run(call->args);
}

int tree_names_each(const SymbolsPathEachCfg *args)
{
    CliTreeJobTreeNamesEach call = {args, 0};
    cli_tree_run(cli_tree_names_each_job, &call);
    return call.result;
}

// One ranked search of the tree: the query, the ranked list and its capacity, and how many it ranked
typedef struct
{
    const SymbolsQueryMaxCfg *args;
    const CarcerMovableEntry *ranked;
    unsigned int capacity;
    unsigned int count;
} CliTreeRanking;

// Each declaration of the tree that the query names put in the ranked list, run as a job of the tree. The job reads
// each branch into a copy cell of its own, sized to the largest branch as the job runs
static void cli_tree_ranked_job(void *context)
{
    // Explicit cast reads the context as the ranked search
    CliTreeRanking *const ranking = (CliTreeRanking *)context;
    char *const scratch = cli_branch_copy_alloc();
    for (unsigned int file = 0u; (scratch != NULL) && (file < s_cli_branch_count); file += 1u)
    {
        CliTreeBranch one;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &one);
        if (one.used)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = one.cell, .dst = scratch, .bytes = one.bytes});
        }
        for (unsigned int each = 0u; one.used && (each < one.count); each += 1u)
        {
            const CliDeclaration *const symbol =
                &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations, CliSymbolsTreeBranchScratchCfg,
                            .scratch_read = scratch)[each];
            CliScored scored = {0LL, file, each};
            if (!EMBED_CALL(symbols_query.score, SymbolsQueryCfg, .query = ranking->args->query,
                            .name = scratch + symbol->name, .name_length = symbol->length, .points = &scored.points))
            {
                continue;
            }
            ranking->count =
                EMBED_CALL(cli_rank_in, SymbolsFindCtx, .one_scored_pointer = &scored, .found = ranking->ranked,
                           .count = ranking->count, .capacity = ranking->capacity);
        }
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
}

// One found declaration as the tree holds it: its place in the ranked list. Then its name, type, path from the
// tree's top, whole path and line, each read out of the tree. `read` is 0 where the cells cannot meet the copy
typedef struct
{
    CliScored entry;
    int read;
    char name[PATH_MAX_LEN];
    unsigned long long name_length;
    char type[PATH_MAX_LEN];
    char tree_path[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    unsigned int line;
} CliTreeFound;

// The found declaration `entry` read out of the tree, run as a job of the tree. The job reads its branch into a copy
// cell of its own
static void cli_tree_found_job(void *context)
{
    // Explicit cast reads the context as the found declaration
    CliTreeFound *const found = (CliTreeFound *)context;
    char *const scratch = cli_branch_copy_alloc();
    found->read = scratch != NULL;
    if (scratch == NULL)
    {
        return;
    }
    CliTreeBranch read;
    EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = found->entry.file, .branch_out = &read);
    const CliTreeBranch *const branch = &read;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = branch->cell, .dst = scratch, .bytes = branch->bytes});
    const CliDeclaration *const symbol =
        &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations, CliSymbolsTreeBranchScratchCfg,
                    .branch = branch, .scratch_read = scratch)[found->entry.symbol];
    const char *const path = EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_path,
                                        CliSymbolsTreeBranchScratchCfg, .branch = branch, .scratch_read = scratch);
    VerbaLinea named = mmgr_line_over(found->name, sizeof(found->name));
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = &named,
               .text_bytes = (const unsigned char *)(scratch + symbol->name), .length = symbol->length);
    found->name_length = mmgr_line_finish(&named);
    VerbaLinea typed = mmgr_line_over(found->type, sizeof(found->type));
    mmgr_line_put(&typed, scratch + symbol->type);
    (void)mmgr_line_finish(&typed);
    VerbaLinea pathed = mmgr_line_over(found->tree_path, sizeof(found->tree_path));
    mmgr_line_put(&pathed, path);
    (void)mmgr_line_finish(&pathed);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_cli_tree_root, .relative = path, .joined = found->full);
    found->line = symbol->line;
    g_platform_guard->buf_release(scratch, g_code_owner);
}

int code_tree_declarations_each(const SymbolsQueryMaxCfg *args)
{
    // The ranked list is a movable cell of this call's own. Callers on the view thread and on the workers search at
    // once, and a list that the calls share mixes their results
    const unsigned int capacity = (args->max < CLI_SYMBOLS_FOUND) ? args->max : CLI_SYMBOLS_FOUND;
    const CarcerMovableEntry *const ranked =
        g_platform_guard->movable_buf_alloc(((capacity != 0u) ? capacity : 1u) * sizeof(CliScored), g_code_owner);
    if (ranked == NULL)
    {
        return 0;
    }
    CliTreeRanking ranking = {args, ranked, capacity, 0u};
    cli_tree_run(cli_tree_ranked_job, &ranking);
    // each found's name, type, path and line of text, written into this call's own record and passed to the caller.
    // A line of text is no longer than its max
    const int reading = (int)EMBED_ATOMIC_LOAD(&s_cli_tree_walking);
    for (unsigned int at = 0u; at < ranking.count; at += 1u)
    {
        CliTreeFound found = {.read = 0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = ranked, .offset = at * sizeof(CliScored), .dst = &found.entry, .bytes = sizeof(found.entry)});
        cli_tree_run(cli_tree_found_job, &found);
        if (!found.read)
        {
            continue;
        }
        char line_text[4ULL * CLI_SYMBOL_LINE_MAX];
        VerbaLinea lined = mmgr_line_over(line_text, sizeof(line_text));
        EMBED_CALL(find_line_write, SymbolsFindCtx, .path = found.full, .line = found.line, .out = &lined);
        const unsigned long long text_length = mmgr_line_finish(&lined);
        EMBED_CALL(args->each, EachFoundCfg, .context = args->context, .name = found.name,
                   .name_length = found.name_length, .type = found.type, .path = found.tree_path, .text = line_text,
                   .text_length = text_length, .line = found.line);
    }
    (void)g_platform_guard->movable_buf_release(ranked, g_code_owner);
    return reading;
}

// The usages of the name at a place in a file of the tree, read off the leaves of the tree's
// branches. A local's or a parameter's usages are the leaves of its name in the region of the function that declares
// it.
//
// Any other name's usages are its leaves in every file that the tree reads, where its definition in effect matches the
// one at the place. That is the define in effect, else the first declaration of the name that the file's walk met. Thus
// a function that a header declares and a file defines is one function. A static of the same name in another file is
// another.
//
// The call walks once each file that holds the name, and notes its leaves of the name as the walk passes them. It sets
// aside one that a local of its function shadows. The roles that their grammar's tokens name give a name, a local, a
// parameter, a region's brackets and a statement's end. A head that declares a function gives a function's region.

// One leaf of the name that a walk noted: its line, its span in UTF-16 units, and its line's text. Also a place among
// the texts, and how many bytes. Also the definition in effect there, its path a place among the paths, JSON_NONE
// for none, and its line. Then whether the function region it is in declares the name a local or a parameter. Last,
// that region's first leaf, JSON_NONE where it is in none
typedef struct
{
    unsigned int line;
    unsigned int from;
    unsigned int to;
    unsigned int region;
    unsigned long long text;
    unsigned long long length;
    unsigned int defined;
    unsigned int defined_line;
    int local;
} CliUsageNoted;
// The usages in the read: the name and its length. Also each walk's notes, their lines' texts and the definitions'
// paths, and the regions of the branch noted last, each a line. Last, that branch's leaves, and whether the cells
// refused a note
typedef struct
{
    const char *name;
    unsigned long long length;
    PlatformText notes;
    PlatformText texts;
    PlatformText paths;
    PlatformText regions;
    const CliLeafRead *read;
    unsigned int noted;
    unsigned int region_count;
    int refused;
} CliUsages;
// the bytes the notes, their texts, the definitions' paths, the regions and the tree's paths are each written in
#define CLI_USAGES_CAPACITY (16ULL << 20u)

// One top-level region of a branch's leaves: the first leaf of the statement that its opening bracket closes over, and
// the bracket. Also the leaf after the bracket that closes it, and whether its head declares a function. Last, whether
// it declares the name a local or a parameter, -1 until the call reads it
typedef struct
{
    unsigned int head;
    unsigned int open;
    unsigned int end;
    int function;
    int declares;
} CliUsageRegion;

typedef struct
{
    const CliUsages *usages;
    unsigned int at;
    CliUsages *usages_out;
    const CliLeafRead *read;
    unsigned int leaf;
    const char *path;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
    const CliUsageNoted *one;
    const char *defined;
    unsigned int line;
    unsigned int region;
    CodeUsage each;
    void *context;
    OpenText open_text;
    void *open_text_context;
    unsigned long long *size_pointer;
    int *mapped;
    char *text_out;
    int mapped_value;
    unsigned int col;
    char *name;
    PlatformText *paths;
    int across;
    int definition;
} SymbolsUsagesCtx;
// the note at `at` of those read
EMBED_INLINE CliUsageNoted usages_note_at(const SymbolsUsagesCtx *args)
{
    CliUsageNoted one;
    memor.cpy(&(MemoriaCfg){
        .dst = &one, .src = args->usages->notes.cell + ((embed_word)args->at * sizeof(one)), .bytes = sizeof(one)});
    return one;
}

// the region at `at` of the branch noted last
EMBED_INLINE CliUsageRegion *usages_region_at(const SymbolsUsagesCtx *args)
{
    // the call wrote the regions one after another into a cell taken for them, on its own boundary
    return (CliUsageRegion *)(void *)(args->usages->regions.cell + ((embed_word)args->at * sizeof(CliUsageRegion)));
}

// the top-level regions of `read`. Each goes from a bracket that its grammar names a region's opening, at no depth, to
// the one that closes it. Its head is the statement before it: after the last statement's end or region at no depth, or
// the last directive's line. It is a function's where its head declares a function
EMBED_INLINE void usages_regions_read(const SymbolsUsagesCtx *args)
{
    const CliLeafRead *read = args->read;
    platform_text_reset(&args->usages_out->regions);
    args->usages_out->region_count = 0u;
    args->usages_out->read = read;
    unsigned int depth = 0u;
    unsigned int statement = 0u;
    unsigned int open = 0u;
    unsigned int directive_line = SLICE_NOWHERE;
    for (unsigned int leaf = 0u; leaf < read->count; leaf += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN))
        {
            open = (depth == 0u) ? leaf : open;
            depth += 1u;
            continue;
        }
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE) &&
            (depth > 0u))
        {
            depth -= 1u;
            if (depth != 0u)
            {
                continue;
            }
            int function = 0;
            unsigned int head = statement;
            while (!function && (head < open))
            {
                function = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                      .leaf = head, .roles = CLI_LEAF_DECLARES | CLI_LEAF_FUNCTION);
                head += 1u;
            }
            const CliUsageRegion region = {statement, open, leaf + 1u, function, -1};
            mmgr_line_put_n(&args->usages_out->regions.line, (const char *)&region, sizeof(region));
            args->usages_out->region_count += 1u;
            statement = leaf + 1u;
            continue;
        }
        directive_line = ((read->leaf[leaf].is & CLI_LEAF_DIRECTIVE) != 0u) ? read->leaf[leaf].line : directive_line;
        if ((depth == 0u) && ((read->leaf[leaf].line == directive_line) ||
                              EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                         .leaf = leaf, .roles = CLI_LEAF_STATEMENT)))
        {
            statement = leaf + 1u;
        }
    }
    args->usages_out->refused |= !mmgr_line_ok(&args->usages_out->regions.line);
}

// the place among the regions of the one the leaf `leaf` is in, JSON_NONE where it is in none
EMBED_INLINE unsigned int usages_region_get(const SymbolsUsagesCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = args->usages->region_count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages, .at = middle)->end <= args->leaf)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return ((low < args->usages->region_count) &&
            (EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages, .at = low)->head <= args->leaf))
               ? low
               : JSON_NONE;
}

// whether the function region at `at` declares the name a local or a parameter, read once
EMBED_INLINE int usages_region_declares(const SymbolsUsagesCtx *args)
{
    const CliLeafRead *read = args->read;
    CliUsageRegion *const region =
        EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = args->usages_out, .at = args->at);
    if (region->declares < 0)
    {
        region->declares = 0;
        for (unsigned int leaf = region->head; region->function && !region->declares && (leaf < region->end);
             leaf += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = leaf, .length_pointer = &length);
            region->declares = ((read->leaf[leaf].is & (CLI_LEAF_LOCAL | CLI_LEAF_PARAMETER)) != 0u) &&
                               ((read->leaf[leaf].is & CLI_LEAF_NAME) != 0u) && (length == args->usages_out->length) &&
                               EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text,
                                          .other_pointer = args->usages_out->name, .size = length);
        }
    }
    return region->declares;
}

// a leaf of the name that a walk passes, noted with the definition in effect there, its line's text and its span. Also
// whether a local of the function region it is in shadows it
static void usages_note(const CliEffectNotedCfg *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    CliUsages *const usages = (CliUsages *)args->context;
    if (usages->read != read)
    {
        EMBED_CALL(usages_regions_read, SymbolsUsagesCtx, .usages_out = usages, .read = read);
    }
    const unsigned int region = EMBED_CALL(usages_region_get, SymbolsUsagesCtx, .usages = usages, .leaf = leaf);
    const int local = (region != JSON_NONE) && EMBED_CALL(usages_region_declares, SymbolsUsagesCtx,
                                                          .usages_out = usages, .read = read, .at = region);
    // the line runs from its first leaf to its last, its "\r" left off
    const unsigned long long from = read->leaf[leaf].from;
    unsigned int first = leaf;
    while ((first > 0u) && (read->leaf[first - 1u].line == read->leaf[leaf].line))
    {
        first -= 1u;
    }
    unsigned int last = leaf;
    while (((last + 1u) < read->count) && (read->leaf[last + 1u].line == read->leaf[leaf].line))
    {
        last += 1u;
    }
    const unsigned long long start = read->leaf[first].from;
    unsigned long long end = read->leaf[last].to;
    end -= ((end > start) && (read->text[end - 1ULL] == '\r')) ? 1ULL : 0ULL;
    // a line's units are below 2^32
    const unsigned int units = (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg,
                                                        .text = read->text + start, .size = from - start);
    const unsigned int width = (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg,
                                                        .text = read->text + from, .size = read->leaf[leaf].to - from);
    const CliUsageNoted one = {
        read->leaf[leaf].line,
        units,
        units + width,
        (region != JSON_NONE) ? EMBED_CALL(usages_region_at, SymbolsUsagesCtx, .usages = usages, .at = region)->head
                              : JSON_NONE,
        platform_text_size(&usages->texts),
        end - start,
        (args->path != NULL) ? (unsigned int)platform_text_size(&usages->paths) : JSON_NONE,
        args->line,
        local};
    mmgr_line_put_n(&usages->texts.line, read->text + start, (embed_word)(end - start));
    if (args->path != NULL)
    {
        mmgr_line_put(&usages->paths.line, args->path);
        mmgr_line_ch(&usages->paths.line, '\0');
    }
    mmgr_line_put_n(&usages->notes.line, (const char *)&one, sizeof(one));
    usages->noted += 1u;
    usages->refused |=
        !mmgr_line_ok(&usages->notes.line) || !mmgr_line_ok(&usages->texts.line) || !mmgr_line_ok(&usages->paths.line);
}

// the branch at `path`, `size` bytes of `text`, walked to its end. The call notes each of its leaves of the name in
// place of those noted before. 1, or 0 with why where the cells cannot meet the walk
EMBED_INLINE int usages_walk(const SymbolsUsagesCtx *args)
{
    const char *path = args->path;
    VerbaLinea *err_msg = args->err_msg;
    int refused = 1;
    // the walk at the scale that fit the last walk, taken again a scale up where its lists or texts fill. Each walk
    // notes the notes again from none
    for (unsigned int scale = cli_effect_scale_first();; scale += 1u)
    {
        platform_text_reset(&args->usages_out->notes);
        platform_text_reset(&args->usages_out->texts);
        platform_text_reset(&args->usages_out->paths);
        args->usages_out->noted = 0u;
        args->usages_out->read = NULL;
        CliEffect *const effect =
            EMBED_CALL(cli_symbols_path_name_internal.effect_init, CliSymbolsPathNameCtx, .path = path,
                       .name = args->usages_out->name, .slicing = 0, .err_msg = err_msg, .scale = scale);
        if (effect == NULL)
        {
            return 0;
        }
        effect->start_text = args->text;
        effect->start_size = args->size;
        effect->noted = usages_note;
        effect->noted_context = args->usages_out;
        EMBED_CALL(cli_symbols_path_effect_internal.effect_alloc, CliSymbolsPathEffectCtx, .effect = effect,
                   .path = path, .line_u32 = CLI_EFFECT_INPUT);
        refused = effect->refused || args->usages_out->refused;
        const int again = cli_effect_scale_again(effect);
        EMBED_CALL(cli_symbols_text_length_internal.effect_input_back, CliSymbolsTextLengthCtx, .effect = effect);
        if (!again)
        {
            break;
        }
    }
    if (refused)
    {
        mmgr_line_put(err_msg, command_line_message("symbols-usages.not-enough-memory-usages"));
    }
    return !refused;
}

// whether the note `one` has the definition `defined`, a path, NULL for none, at `line`
EMBED_INLINE int usages_same(const SymbolsUsagesCtx *args)
{
    if ((args->one->defined == JSON_NONE) || (args->defined == NULL))
    {
        return 0;
    }
    return (args->one->defined_line == args->line) &&
           cellul.eq(&(CatenaFinitaCfg){
               .src = args->usages->paths.cell + args->one->defined, .other = args->defined, .cap = POOL_BYTES});
}

// each note of the branch at `path` passed on as a usage where it is in the region `region` of a local. Else the call
// passes it on where a local does not shadow it, and its definition is `defined` at `line`
EMBED_INLINE void usages_dispatch(const SymbolsUsagesCtx *args)
{
    for (unsigned int at = 0u; at < args->usages->noted; at += 1u)
    {
        const CliUsageNoted one = EMBED_CALL(usages_note_at, SymbolsUsagesCtx, .usages = args->usages, .at = at);
        const int used = (args->region != JSON_NONE)
                             ? (one.local && (one.region == args->region))
                             : (!one.local && EMBED_CALL(usages_same, SymbolsUsagesCtx, .usages = args->usages,
                                                         .one = &one, .defined = args->defined, .line = args->line));
        if (used)
        {
            EMBED_CALL(args->each, UsageCfg, .context = args->context, .path = args->path, .line = one.line,
                       .from = one.from, .to = one.to, .text = args->usages->texts.cell + one.text,
                       .length = one.length);
        }
    }
}

// the first note of the branch at `path`, passed on as the definition. It is the first in the region `region` of a
// local, else the first on the line `line` whose definition is `defined` at `line`. The call returns whether one was
// there
EMBED_INLINE int usages_first_dispatch(const SymbolsUsagesCtx *args)
{
    for (unsigned int at = 0u; at < args->usages->noted; at += 1u)
    {
        const CliUsageNoted one = EMBED_CALL(usages_note_at, SymbolsUsagesCtx, .usages = args->usages, .at = at);
        const int used = (args->region != JSON_NONE)
                             ? (one.local && (one.region == args->region))
                             : (!one.local && (one.line == args->line) &&
                                EMBED_CALL(usages_same, SymbolsUsagesCtx, .usages = args->usages, .one = &one,
                                           .defined = args->defined, .line = args->line));
        if (used)
        {
            EMBED_CALL(args->each, UsageCfg, .context = args->context, .path = args->path, .line = one.line,
                       .from = one.from, .to = one.to, .text = args->usages->texts.cell + one.text,
                       .length = one.length);
            return 1;
        }
    }
    return 0;
}

// the text of the tree's file at `path`, `open_text`'s, else the disk's mapped, its size into `size`, `*mapped` 1 where
// it is the disk's: NULL where neither has it
EMBED_INLINE char *usages_text(const SymbolsUsagesCtx *args)
{
    const char *path = args->path;
    unsigned long long *size = args->size_pointer;
    int *mapped = args->mapped;
    char *const supplied =
        (args->open_text != NULL)
            ? EMBED_CALL(args->open_text, OpenTextCfg, .context = args->open_text_context, .path = path, .size = size)
            : NULL;
    *mapped = supplied == NULL;
    if (supplied != NULL)
    {
        return supplied;
    }
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_cli_tree_root, .relative = path, .joined = full);
    // the call maps the text for a read, and never writes it
    return (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full, .size_pointer = size,
                              .owner = g_code_owner);
}

// the name that the leaf at `line`, `col` names in `size` bytes of `text`, read in the language of the file at `path`.
// It goes into `name`, sized for NAME_MAX_LEN. The call returns its length, 0 where the place names no name
EMBED_INLINE unsigned long long usages_name_at(const SymbolsUsagesCtx *args)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int line = args->line;
    unsigned int col = args->col;
    CliLeafRead read;
    const int leaved = EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = path,
                                  .state = "root", .text = text, .size = size, .read = &read);
    unsigned long long length = 0ULL;
    unsigned int leaf = 0u;
    while (leaved && (leaf < read.count) && (read.leaf[leaf].line < line))
    {
        leaf += 1u;
    }
    if (leaved && (leaf < read.count) && (read.leaf[leaf].line == line))
    {
        const unsigned long long start = read.leaf[leaf].from;
        unsigned long long end = start;
        end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end, .size = size,
                         .set = "\n");
        unsigned long long byte = 0ULL;
        unsigned int units = 0u;
        const unsigned long long at =
            start + EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = text + start,
                               .size = end - start, .col = col, .byte = &byte, .at = &units);
        // the leaf the place is in, else the one it ends where that one is a name
        while ((leaf < read.count) && (read.leaf[leaf].line == line) && (read.leaf[leaf].to <= at))
        {
            leaf += 1u;
        }
        const unsigned long long names = CLI_LEAF_NAME;
        const unsigned long long words = CLI_LEAF_COMMENT | CLI_LEAF_STRING;
        const int in = (leaf < read.count) && (read.leaf[leaf].line == line) && (read.leaf[leaf].from <= at) &&
                       ((read.leaf[leaf].is & names) != 0u) && ((read.leaf[leaf].is & words) == 0u);
        const int after = !in && (leaf > 0u) && (read.leaf[leaf - 1u].line == line) &&
                          (read.leaf[leaf - 1u].to == at) && ((read.leaf[leaf - 1u].is & names) != 0u) &&
                          ((read.leaf[leaf - 1u].is & words) == 0u);
        leaf -= after ? 1u : 0u;
        const int named = in || after;
        const char *const word_text = named
                                          ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                       .read_read = &read, .leaf = leaf, .length_pointer = &length)
                                          : "";
        length = (length < NAME_MAX_LEN) ? length : 0ULL;
        // a name below NAME_MAX_LEN bytes
        memor.cpy(&(MemoriaCfg){.dst = args->name, .src = word_text, .bytes = (embed_word)length});
    }
    args->name[length] = '\0';
    if (leaved)
    {
        g_platform_guard->buf_release(read.leaf, g_leaves_owner);
        read.leaf = NULL;
        read.count = 0u;
        read.capacity = 0u;
    }
    return length;
}

// the paths of the tree's files the tree reads, but `path` and the mounts', each with a 0 after, into `paths`
static void usages_tree_paths_run(const SymbolsUsagesCtx *args)
{
    const char *path = args->path;
    for (unsigned int at = 0u; at < s_cli_branch_count; at += 1u)
    {
        char one[PATH_MAX_LEN];
        CliTreeBranch branch;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = at, .branch_out = &branch);
        if (branch.used)
        {
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                       .path_out = one);
        }
        if (branch.used && (one[0] != '@') &&
            !cellul.eq(&(CatenaFinitaCfg){.src = one, .other = path, .cap = POOL_BYTES}))
        {
            mmgr_line_put(&args->paths->line, one);
            mmgr_line_ch(&args->paths->line, '\0');
        }
    }
}

// One usages_tree_paths as a job: what the caller asks
typedef struct
{
    const SymbolsUsagesCtx *args;
} UsagesTreePathsJob;

static void usages_tree_paths_job(void *context)
{
    const UsagesTreePathsJob *const job = context;
    usages_tree_paths_run(job->args);
}

EMBED_INLINE void usages_tree_paths(const SymbolsUsagesCtx *args)
{
    UsagesTreePathsJob job = {args};
    cli_tree_run(usages_tree_paths_job, &job);
}

// the usages read across the tree's files but `path`. The call walks each file that holds the name, and passes on the
// notes whose definition is `defined` at `line`. 1, or 0 with why
EMBED_INLINE int usages_across(const SymbolsUsagesCtx *args)
{
    PlatformText paths;
    platform_text_begun(&paths, CLI_USAGES_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    if (paths.cell == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-usages.not-enough-memory-usages"));
        return 0;
    }
    EMBED_CALL(usages_tree_paths, SymbolsUsagesCtx, .path = args->path, .paths = &paths);
    int walked = mmgr_line_ok(&paths.line);
    for (unsigned long long at = 0ULL; walked && (at < platform_text_size(&paths));
         at += cellul.len(&(CatenaFinitaCfg){.src = paths.cell + at, .cap = POOL_BYTES}) + 1ULL)
    {
        const char *const one = paths.cell + at;
        unsigned long long size = 0ULL;
        int mapped = 0;
        char *const text =
            EMBED_CALL(usages_text, SymbolsUsagesCtx, .path = one, .open_text = args->open_text,
                       .open_text_context = args->open_text_context, .size_pointer = &size, .mapped = &mapped);
        unsigned long long found = 0ULL;
        // a file whose bytes hold the name nowhere holds no leaf of it, and the call does not walk it
        if ((text != NULL) &&
            EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = text, .length_value = size,
                       .required = args->usages_out->name, .size = args->usages_out->length, .at_pointer = &found))
        {
            walked = EMBED_CALL(usages_walk, SymbolsUsagesCtx, .usages_out = args->usages_out, .path = one,
                                .text = text, .size = size, .err_msg = args->err_msg);
            EMBED_CALL(usages_dispatch, SymbolsUsagesCtx, .usages = args->usages_out, .path = one, .region = JSON_NONE,
                       .defined = args->defined, .line = args->line, .each = args->each, .context = args->context);
        }
        if (mapped && (text != NULL))
        {
            g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)text), g_code_owner);
        }
        else
        {
            g_platform_guard->buf_release(text, g_code_owner);
        }
    }
    platform_text_ended(&paths);
    return walked;
}

// the leaf of the name on the line `line` of the tree's file `defined`, passed on. It is the definition in effect at
// the asked place in the file at `path`. The call walks that file where it is not `path`. 1, 0 where its walk notes
// none there, as for a define that the compile database gives, or -1 with why
EMBED_INLINE int usages_definition_dispatch(const SymbolsUsagesCtx *args)
{
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->path, .other = args->defined, .cap = POOL_BYTES}))
    {
        unsigned long long size = 0ULL;
        int mapped = 0;
        char *const text =
            EMBED_CALL(usages_text, SymbolsUsagesCtx, .path = args->defined, .open_text = args->open_text,
                       .open_text_context = args->open_text_context, .size_pointer = &size, .mapped = &mapped);
        if (text == NULL)
        {
            return 0;
        }
        const int walked = EMBED_CALL(usages_walk, SymbolsUsagesCtx, .usages_out = args->usages_out,
                                      .path = args->defined, .text = text, .size = size, .err_msg = args->err_msg);
        if (mapped && (text != NULL))
        {
            g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)text), g_code_owner);
        }
        else
        {
            g_platform_guard->buf_release(text, g_code_owner);
        }
        if (!walked)
        {
            return -1;
        }
    }
    return EMBED_CALL(usages_first_dispatch, SymbolsUsagesCtx, .usages = args->usages_out, .path = args->defined,
                      .region = JSON_NONE, .defined = args->defined, .line = args->line, .each = args->each,
                      .context = args->context);
}

// the usages of the name `name`, read in the file at `path`, its `size` bytes of `text`. Where `across` is 1, the call
// reads them across the tree too. Where `definition` is 1, it reads the definition in effect alone. 1, 0 where the
// place's leaf is no note or its name has no definition, or -1 with why
EMBED_INLINE int usages_read(const SymbolsUsagesCtx *args)
{
    if (!usages_walk(args))
    {
        return -1;
    }
    unsigned int place = 0u;
    CliUsageNoted at = {0u, 0u, 0u, JSON_NONE, 0ULL, 0ULL, JSON_NONE, 0u, 0};
    while (place < args->usages_out->noted)
    {
        at = EMBED_CALL(usages_note_at, SymbolsUsagesCtx, .usages = args->usages_out, .at = place);
        if ((at.line == args->line) && (at.from <= args->col) && (args->col <= at.to))
        {
            break;
        }
        place += 1u;
    }
    if (place == args->usages_out->noted)
    {
        return 0;
    }
    if (at.local && args->definition)
    {
        return EMBED_CALL(usages_first_dispatch, SymbolsUsagesCtx, .usages = args->usages_out, .path = args->path,
                          .region = at.region, .defined = NULL, .line = 0u, .each = args->each,
                          .context = args->context);
    }
    if (at.local)
    {
        EMBED_CALL(usages_dispatch, SymbolsUsagesCtx, .usages = args->usages_out, .path = args->path,
                   .region = at.region, .defined = NULL, .line = 0u, .each = args->each, .context = args->context);
        return 1;
    }
    if (at.defined == JSON_NONE)
    {
        return 0;
    }
    // the call copies the definition out of the notes, which the walks across the tree write over
    char defined[PATH_MAX_LEN];
    VerbaLinea defined_line = {defined, sizeof(defined), 0ULL};
    mmgr_line_put(&defined_line, args->usages_out->paths.cell + at.defined);
    (void)mmgr_line_finish(&defined_line);
    if (args->definition)
    {
        return EMBED_CALL(usages_definition_dispatch, SymbolsUsagesCtx, .usages_out = args->usages_out,
                          .path = args->path, .defined = defined, .line = at.defined_line, .open_text = args->open_text,
                          .open_text_context = args->open_text_context, .each = args->each, .context = args->context,
                          .err_msg = args->err_msg);
    }
    EMBED_CALL(usages_dispatch, SymbolsUsagesCtx, .usages = args->usages_out, .path = args->path, .region = JSON_NONE,
               .defined = defined, .line = at.defined_line, .each = args->each, .context = args->context);
    if (args->across && !EMBED_CALL(usages_across, SymbolsUsagesCtx, .usages_out = args->usages_out, .path = args->path,
                                    .defined = defined, .line = at.defined_line, .open_text = args->open_text,
                                    .open_text_context = args->open_text_context, .each = args->each,
                                    .context = args->context, .err_msg = args->err_msg))
    {
        return -1;
    }
    return 1;
}

// the usages of the name at `line`, `col` of the tree's file at `path`, or its definition in effect alone where
// `definition` is 1, as symbols_usages and symbols_definition answer
static int usages_request(const SymbolsUsagesCtx *args)
{
    unsigned long long size = 0ULL;
    int mapped = 0;
    char *const text =
        EMBED_CALL(usages_text, SymbolsUsagesCtx, .path = args->path, .open_text = args->open_text,
                   .open_text_context = args->open_text_context, .size_pointer = &size, .mapped = &mapped);
    char name[NAME_MAX_LEN];
    const unsigned long long length =
        (text != NULL) ? EMBED_CALL(usages_name_at, SymbolsUsagesCtx, .path = args->path, .text = text, .size = size,
                                    .line = args->line, .col = args->col, .name = name)
                       : 0ULL;
    // the four lines begun where a name is at the place, each grown to what it holds
    CliUsages usages;
    memor.set(&(MemoriaCfg){.dst = &usages, .val = 0, .bytes = sizeof(usages)});
    usages.name = name;
    usages.length = length;
    if (length != 0ULL)
    {
        platform_text_begun(&usages.notes, CLI_USAGES_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
        platform_text_begun(&usages.texts, CLI_USAGES_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
        platform_text_begun(&usages.paths, CLI_USAGES_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
        platform_text_begun(&usages.regions, CLI_USAGES_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    }
    const int made = (length != 0ULL) && (usages.notes.cell != NULL) && (usages.texts.cell != NULL) &&
                     (usages.paths.cell != NULL) && (usages.regions.cell != NULL);
    int read = 0;
    if (made)
    {
        read = EMBED_CALL(usages_read, SymbolsUsagesCtx, .usages_out = &usages, .path = args->path, .text = text,
                          .size = size, .line = args->line, .col = args->col, .across = args->across,
                          .definition = args->definition, .open_text = args->open_text,
                          .open_text_context = args->open_text_context, .each = args->each, .context = args->context,
                          .err_msg = args->err_msg);
    }
    else if (length != 0ULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-usages.not-enough-memory-usages"));
        read = -1;
    }
    platform_text_ended(&usages.notes);
    platform_text_ended(&usages.texts);
    platform_text_ended(&usages.paths);
    platform_text_ended(&usages.regions);
    if (mapped && (text != NULL))
    {
        g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)text), g_code_owner);
    }
    else
    {
        g_platform_guard->buf_release(text, g_code_owner);
    }
    return read;
}

int symbols_usages(const SymbolsPathContextCfg *args)
{
    return EMBED_CALL(usages_request, SymbolsUsagesCtx, .path = args->path, .line = args->line, .col = args->col,
                      .across = args->across, .definition = 0, .open_text = args->open_text,
                      .open_text_context = args->open_text_context, .each = args->each_usage, .context = args->context,
                      .err_msg = args->err_msg);
}

int symbols_definition(const SymbolsPathContextCfg *args)
{
    return EMBED_CALL(usages_request, SymbolsUsagesCtx, .path = args->path, .line = args->line, .col = args->col,
                      .across = 0, .definition = 1, .open_text = args->open_text,
                      .open_text_context = args->open_text_context, .each = args->each_usage, .context = args->context,
                      .err_msg = args->err_msg);
}

// The definition of a name in effect at a line of a branch, by a walk from the branch's first line to
// that line. It walks each include of a file of the tree, its own or a mount's, where it is, and each branch once. It
// reads each condition off its leaves. It puts in the walk's cells every define, undefine and declaration of the name
// that it meets in an active region. The roles that their grammar's tokens name tell the directives, a define's
// parameters and the file that an include names. Nothing here reads a language's text

// One condition open: whether its region is active, whether the walk took one of its arms, and whether the region it
// opens in is active
typedef struct
{
    int active;
    int reserved;
    int outer;
} CliEffectCondition;
// One declaration that the leaves of a branch name, in a slice's walk. That is its line, the name it declares and its
// type, places among the walk's texts, and the name's length
typedef struct
{
    unsigned int line;
    unsigned int name;
    unsigned int length;
    unsigned int type;
} CliEffectDeclared;
// A branch that the walk is in: its leaves, and its open conditions and how many. Also the lines of the declarations of
// the name sought in it, and how many. For a slice's walk, each declaration of its leaves, as the code reads them, in a
// cell at their max, how many and the capacity. Also its place among the branches read whole
typedef struct
{
    CliLeafRead read;
    CliEffectCondition condition[CLI_EFFECT_DEPTH];
    unsigned int open;
    unsigned int needle[CLI_EFFECT_NEEDLE];
    unsigned int needles;
    CliEffectDeclared *declared;
    unsigned int declareds;
    unsigned int declared_capacity;
    unsigned int read_at;
} CliEffectBranch;
// A macro that the walk met: its name and its value's text, each a text and its length. Also its value's leaves, those
// of `read` from `first` to before `end`. Also whether it takes arguments like a call. If so, its parameters' names,
// each a text and its length, how many, and whether it takes the arguments past them. Also the branch that the walk met
// it in, a place among the walk's texts, its line, and whether it met it at an undefine. Also its directive among what
// a slice's walk met
typedef struct
{
    unsigned int seen;
    const char *name;
    unsigned long long name_length;
    const char *value;
    unsigned long long value_length;
    const CliLeafRead *read;
    unsigned int first;
    unsigned int end;
    int called;
    const char *param[CLI_DEFINE_PARAMS];
    unsigned long long param_length[CLI_DEFINE_PARAMS];
    unsigned int params;
    int rest;
    unsigned int path;
    unsigned int line;
    int undefined;
} CliEffectMet;
// the bytes of the walk's texts at the max scale
#define CLI_EFFECT_TEXT_CAPACITY (8ULL << 20u)

// A branch a slice's walk reads: the walk and the branch
typedef struct
{
    CliEffect *effect;
    CliEffectBranch *branch;
} CliEffectDeclaring;

const char *cli_effect_text(const CliSymbolsCtx *args)
{
    return args->effect_read->text.out + args->at_value;
}

unsigned int cli_effect_append(const CliSymbolsTextLengthCtx *args)
{
    // a walk's texts are far under 4 GiB
    const unsigned int at = (unsigned int)args->effect->text.at;
    mmgr_line_put_n(&args->effect->text, args->text, args->length);
    mmgr_line_ch(&args->effect->text, '\0');
    args->effect->refused |= !mmgr_line_ok(&args->effect->text);
    return mmgr_line_ok(&args->effect->text) ? at : JSON_NONE;
}

typedef struct
{
    CliEffect *effect;
    const CliEffectSeen *seen;
    const CliLeafRead *read;
    unsigned int leaf;
    const CliEffectMet *met;
    const CliEffect *effect_read;
    const char *whole;
    char *out;
    const char *path;
    const char *folder;
    unsigned long long folder_length;
    const char *named;
    unsigned long long length;
    int angled;
    unsigned int upto;
    unsigned int depth;
    CliEffectBranch *branch;
    unsigned int role;
    unsigned int from;
    unsigned int to;
    unsigned int path_u32;
    unsigned int read_at;
    unsigned int named_u32;
    unsigned int end;
    const unsigned char *bytes;
    unsigned long long size;
    int from_disk;
    unsigned int first;
    unsigned int *declared_at;
} SymbolsEffectCtx;
// what a slice's walk met, put in the walk's cell after what it met before. Returns its place among them. Else
// JSON_NONE where the walk is no slice's, or where the cells cannot meet it and refuse the walk
EMBED_INLINE unsigned int cli_effect_visit(const SymbolsEffectCtx *args)
{
    if (!args->effect->slicing)
    {
        return JSON_NONE;
    }
    if (args->effect->seens >= args->effect->seen_capacity)
    {
        args->effect->refused = 1;
        return JSON_NONE;
    }
    args->effect->seen[args->effect->seens] = *args->seen;
    args->effect->seens += 1u;
    return args->effect->seens - 1u;
}

unsigned int cli_effect_macro(const CliSymbolsNameCtx *args)
{
    for (unsigned int at = args->effect_read->macros; at > 0u; at -= 1u)
    {
        const char *const named =
            EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = args->effect_read,
                       .at_value = args->effect_read->macro[at - 1u].name);
        if ((cellul.len(&(CatenaFinitaCfg){.src = named, .cap = POOL_BYTES}) == args->length) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = named, .other_pointer = args->name,
                       .size = args->length))
        {
            return args->effect_read->macro[at - 1u].undefined ? JSON_NONE : (at - 1u);
        }
    }
    return JSON_NONE;
}

// the leaf `leaf` of `read`, put in the walk's cell of value leaves after those before it, with its text among the
// walk's texts. Returns 1, or 0 with the walk refused where the cells cannot meet it
EMBED_INLINE int cli_effect_value_leaf_append(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                        .read_read = read, .leaf = leaf, .length_pointer = &length);
    const unsigned int put = (effect->value_leaves < effect->value_leaf_capacity)
                                 ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                              .effect = effect, .text = text, .length = length)
                                 : JSON_NONE;
    if (put == JSON_NONE)
    {
        effect->refused = 1;
        return 0;
    }
    const CliLeaf *const one = &read->leaf[leaf];
    // a leaf's text is far under 4 GiB
    effect->value_leaf[effect->value_leaves] =
        (CliEffectValueLeaf){one->is, put, (unsigned int)length, one->binds, one->base, one->does};
    effect->value_leaves += 1u;
    return 1;
}

// a macro that the walk met, put after those it met before. Its value's leaves go in the cell of value leaves, but not
// its blanks, comments and leaves that carry its line on to the next
static void cli_effect_intersect(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const unsigned int named =
        (effect->macros < effect->macro_capacity)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->met->name, .length = args->met->name_length)
            : JSON_NONE;
    const unsigned int valued =
        (named != JSON_NONE) ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                          .effect = effect, .text = args->met->value, .length = args->met->value_length)
                             : JSON_NONE;
    if (valued == JSON_NONE)
    {
        effect->refused = 1;
        return;
    }
    // the parameters' names put one after another, each ended by its zero, the first's place theirs
    unsigned int params = valued;
    for (unsigned int at = 0u; at < args->met->params; at += 1u)
    {
        const unsigned int put =
            EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                       .text = args->met->param[at], .length = args->met->param_length[at]);
        params = (at == 0u) ? put : params;
    }
    const unsigned int first = effect->value_leaves;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED;
    for (unsigned int leaf = args->met->first; !effect->refused && (leaf < args->met->end); leaf += 1u)
    {
        if ((args->met->read->leaf[leaf].is & passed) == 0u)
        {
            (void)EMBED_CALL(cli_effect_value_leaf_append, SymbolsEffectCtx, .effect = effect, .read = args->met->read,
                             .leaf = leaf);
        }
    }
    if (effect->refused)
    {
        return;
    }
    effect->macro[effect->macros] = (CliEffectMacro){named,
                                                     valued,
                                                     args->met->path,
                                                     args->met->line,
                                                     args->met->undefined,
                                                     args->met->called,
                                                     params,
                                                     args->met->params,
                                                     args->met->rest,
                                                     first,
                                                     effect->value_leaves - first,
                                                     args->met->seen};
    effect->macros += 1u;
}

// the path `path` made whole into `out`, sized for PATH_MAX_LEN. Each `.` goes, and each `..` takes the folder
// before it away. Returns 0 where a `..` leaves the tree's top
EMBED_INLINE int cli_effect_path_init(const SymbolsEffectCtx *args)
{
    const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    unsigned long long at = 0ULL;
    unsigned long long length = 0ULL;
    while (at < whole)
    {
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->path,
                                                  .at = at, .size = whole, .set = "/");
        const unsigned long long size = end - at;
        if ((size == 2ULL) && (memor.cmp(&(MemoriaCfg){.src = args->path + at, .other = "..", .bytes = 2u}) == 0))
        {
            if (length == 0ULL)
            {
                return 0;
            }
            length = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->out, .at = length,
                                .set = "/");
            length -= (length > 0ULL) ? 1ULL : 0ULL;
        }
        else if ((size != 0ULL) && !((size == 1ULL) && (args->path[at] == '.')) &&
                 ((length + size + 2ULL) < PATH_MAX_LEN))
        {
            if (length > 0ULL)
            {
                args->out[length] = '/';
                length += 1ULL;
            }
            memor.cpy(&(MemoriaCfg){.dst = args->out + length, .src = args->path + at, .bytes = (embed_word)size});
            length += size;
        }
        // past the slash that ended the piece, or past the end where none did
        at = end + 1ULL;
    }
    args->out[length] = '\0';
    return 1;
}

// whether `folder`, the tree's path of a folder, and `named`, `length` bytes, joined and made whole into `out` are a
// file of the tree. The call runs as a job of the tree
EMBED_INLINE int cli_effect_tree_file_run(const SymbolsEffectCtx *args)
{
    char joined[PATH_MAX_LEN];
    VerbaLinea line = {joined, sizeof(joined), 0ULL, NULL, NULL, 0ULL};
    mmgr_line_put_n(&line, args->folder, args->folder_length);
    mmgr_line_put(&line, ((args->folder_length != 0ULL) && (args->folder[args->folder_length - 1u] != '/')) ? "/" : "");
    mmgr_line_put_n(&line, args->named, args->length);
    return (mmgr_line_finish(&line) != 0ULL) &&
           EMBED_CALL(cli_effect_path_init, SymbolsEffectCtx, .path = joined, .out = args->out) &&
           (EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = args->out) != CLI_BRANCHES_MAX);
}

// One call of cli_effect_tree_file as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
    int result;
} CliTreeJobEffectTreeFile;

// the job of cli_effect_tree_file, run by the thread that holds the claim of the tree
static void cli_effect_tree_file_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectTreeFile *const call = (CliTreeJobEffectTreeFile *)context;
    call->result = cli_effect_tree_file_run(call->args);
}

EMBED_INLINE int cli_effect_tree_file(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectTreeFile call = {args, 0};
    cli_tree_run(cli_effect_tree_file_job, &call);
    return call.result;
}

// the file of the tree that an include of `named`, `length` bytes, in the branch at `path` reaches, into `out`, sized
// for PATH_MAX_LEN. Each is a file that the tree holds, its own or a mount's. The code looks beside the branch
// where the include names it in quotes, then from the tree's top. Else it takes the first of the tree's files whose
// path ends with it. Returns 1, or 0 where none does
EMBED_INLINE int cli_effect_include_run(const SymbolsEffectCtx *args)
{
    const char *path = args->path;
    unsigned long long length = args->length;
    const char *const slash =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = path,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES}), .byte = '/');
    // the branch's folder runs to its last slash, at or past its start
    int found =
        !args->angled && EMBED_CALL(cli_effect_tree_file, SymbolsEffectCtx, .folder = path,
                                    .folder_length = (slash != NULL) ? (unsigned long long)(slash - path) : 0ULL,
                                    .named = args->named, .length = length, .out = args->out);
    found = found || EMBED_CALL(cli_effect_tree_file, SymbolsEffectCtx, .folder = "", .folder_length = 0ULL,
                                .named = args->named, .length = length, .out = args->out);
    unsigned int file = 0u;
    while (!found && (file < s_cli_branch_count))
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        char stored_path[PATH_MAX_LEN] = {'\0'};
        if (branch->used)
        {
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
                       .path_out = stored_path);
        }
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = stored_path, .cap = POOL_BYTES});
        const int ends = (size > length) && (stored_path[size - length - 1u] == '/') &&
                         EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = stored_path + size - length,
                                    .other_pointer = args->named, .size = length);
        if (ends && (size < PATH_MAX_LEN))
        {
            memor.cpy(&(MemoriaCfg){.dst = args->out, .src = stored_path, .bytes = (embed_word)size + 1u});
            found = 1;
        }
        file += 1u;
    }
    return found;
}

// One call of cli_effect_include as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
    int result;
} CliTreeJobEffectInclude;

// the job of cli_effect_include, run by the thread that holds the claim of the tree
static void cli_effect_include_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectInclude *const call = (CliTreeJobEffectInclude *)context;
    call->result = cli_effect_include_run(call->args);
}

EMBED_INLINE int cli_effect_include(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectInclude call = {args, 0};
    cli_tree_run(cli_effect_include_job, &call);
    return call.result;
}

// A branch that a sifted walk reads: its bytes and how many. Also the byte that each line starts at, with a last entry
// one past the end. Also how many lines, and for each line whether the read lexes it and whether it declares a name
// that the walk sifts for
typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long *start;
    unsigned int lines;
    unsigned char *taken;
    unsigned char *declares;
    unsigned char *named;
} CliEffectSifted;

// A sift's hits that the code takes: the branch, the needle's length, and whether the needle is the grammar's directive
// mark. Also the line from which the code takes no hits of a name, and the view's lines, whose hits the code always
// takes. Also the mark at the end of a directive's line that carries it on, and its length, 0 for none
typedef struct
{
    CliEffectSifted *sifted;
    unsigned long long length;
    int directive;
    unsigned int before;
    unsigned int view_from;
    unsigned int view_to;
    const char *continued;
    unsigned long long continued_length;
} CliEffectSiftHit;

// The declarations of a sifted read, passed on: where they go and its context. Also the line of the branch that each
// lexed line is, and how many. Also the walk, and the branch whose lines that declare a name that the walk sifts for
// get a mark
typedef struct
{
    Declared each;
    void *context;
    const unsigned int *origin;
    unsigned int origins;
    const CliEffect *effect;
    CliEffectSifted *sifted;
} CliEffectSiftDeclaring;

typedef struct
{
    CliEffect *effect;
    const char *path;
    CliEffectSifted *sifted;
    const unsigned char *marked;
    CliLeafRead *read;
    Declared each;
    void *context;
    unsigned long long at;
    unsigned int line;
    unsigned int upto;
    int starting;
    const char *name;
    unsigned long long length;
    const char *bytes;
    unsigned long long size;
} EffectSiftCtx;

// the line of the branch the byte `at` is on
EMBED_INLINE unsigned int effect_sift_line(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int low = 0u;
    unsigned int high = sifted->lines;
    while ((high - low) > 1u)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (sifted->start[middle] <= args->at)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the name `name`, `length` bytes, is one the walk sifts for
EMBED_INLINE int effect_sift_named(const EffectSiftCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->sift_names; at += 1u)
    {
        if ((args->effect->sift_length[at] == args->length) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->effect->sift_name[at], .other = args->name, .bytes = (embed_word)args->length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// one place where the sift found its needle. The grammar's directive mark marks its line, and each line that it carries
// on to, where a line ends with the grammar's mark for that. The lex of the lines decides by their roles which are
// directives. A name marks its line
static void effect_sift_hit(const EachAtCfg *args)
{
    CliEffectSiftHit *const hit = (CliEffectSiftHit *)args->context;
    CliEffectSifted *const sifted = hit->sifted;
    const unsigned long long at = args->at;
    const unsigned int line = EMBED_CALL(effect_sift_line, EffectSiftCtx, .sifted = sifted, .at = at);
    if (hit->directive)
    {
        for (unsigned int each = line; each < sifted->lines; each += 1u)
        {
            sifted->taken[each] = 1u;
            // the line's end before its newline, a carriage return passed over
            unsigned long long last = sifted->start[each + 1u] - 1ULL;
            last -= ((last > sifted->start[each]) && (sifted->text[last - 1ULL] == '\r')) ? 1ULL : 0ULL;
            const int carries = (hit->continued_length != 0ULL) &&
                                ((last - sifted->start[each]) >= hit->continued_length) &&
                                (memor.cmp(&(MemoriaCfg){.src = sifted->text + last - hit->continued_length,
                                                         .other = hit->continued,
                                                         .bytes = (embed_word)hit->continued_length}) == 0);
            if (!carries)
            {
                break;
            }
        }
        return;
    }
    // the lex of the line decides by its grammar's roles whether the hit is the name
    const int viewed = (line >= hit->view_from) && (line < hit->view_to);
    if ((line < hit->before) || viewed)
    {
        sifted->taken[line] = 1u;
        sifted->named[line] = 1u;
    }
}

// one declaration that a sifted read's lexed lines name, passed on at the branch's line it is on. That line gets a mark
// where it declares a name that the walk sifts for
static void effect_sift_declaring(const DeclaredCfg *args)
{
    const CliEffectSiftDeclaring *const declaring = (const CliEffectSiftDeclaring *)args->context;
    const unsigned int line = (args->line < declaring->origins) ? declaring->origin[args->line] : args->line;
    if ((declaring->sifted != NULL) && (declaring->sifted->declares != NULL) && (line < declaring->sifted->lines) &&
        EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = (CliEffect *)declaring->effect, .name = args->name,
                   .length = args->length))
    {
        declaring->sifted->declares[line] = 1u;
    }
    if (declaring->each != NULL)
    {
        EMBED_CALL(declaring->each, DeclaredCfg, .context = declaring->context, .name = args->name,
                   .length = args->length, .type = args->type, .line = line);
    }
}

// the lines of the branch that `marked` marks, lexed alone and joined in one copy, into `read`. Each leaf's bytes and
// line are those of the branch it is in, and the code passes each declaration to `each` at its line. With
// `sifted->declares` set, each line that declares a name that the walk sifts for gets a mark. Returns 1, or 0 where the
// cells or the grammar refused them
EMBED_INLINE int effect_sift_lex(const EffectSiftCtx *args)
{
    const CliEffectSifted *const sifted = args->sifted;
    unsigned int count = 0u;
    unsigned long long bytes = 1ULL;
    for (unsigned int line = 0u; line < sifted->lines; line += 1u)
    {
        if (args->marked[line] != 0u)
        {
            count += 1u;
            bytes += sifted->start[line + 1u] - sifted->start[line];
        }
    }
    *args->read = (CliLeafRead){sifted->text, NULL, 0u, 0u, sifted->lines, NULL, 0, NULL, NULL, 0};
    args->read->size = sifted->size;
    if (count == 0u)
    {
        return 1;
    }
    char *const joined = g_platform_guard->temporary_buf_alloc(bytes, g_code_owner);
    unsigned int *const origin =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(unsigned int), g_code_owner);
    unsigned long long *const joined_at =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(unsigned long long), g_code_owner);
    int leaved = (joined != NULL) && (origin != NULL) && (joined_at != NULL);
    unsigned long long used = 0ULL;
    unsigned int placed = 0u;
    for (unsigned int line = 0u; leaved && (line < sifted->lines); line += 1u)
    {
        if (args->marked[line] == 0u)
        {
            continue;
        }
        // the line's bytes to before its newline, and a newline after them
        const unsigned long long from = sifted->start[line];
        const unsigned long long to = sifted->start[line + 1u] - 1ULL;
        origin[placed] = line;
        joined_at[placed] = used;
        memor.cpy(&(MemoriaCfg){.dst = joined + used, .src = sifted->text + from, .bytes = (embed_word)(to - from)});
        used += to - from;
        joined[used] = '\n';
        used += 1ULL;
        placed += 1u;
    }
    CliEffectSiftDeclaring declaring = {args->each, args->context, origin,
                                        placed,     args->effect,  (CliEffectSifted *)sifted};
    leaved = leaved && EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = args->path,
                                  .state = "root", .text = joined, .size = used, .read = args->read,
                                  .each = effect_sift_declaring, .context = &declaring);
    // each leaf moved to the bytes and the line of the branch its lexed line came from
    for (unsigned int at = 0u; leaved && (at < args->read->count); at += 1u)
    {
        CliLeaf *const leaf = &args->read->leaf[at];
        const unsigned int lexed = (leaf->line < placed) ? leaf->line : (placed - 1u);
        const unsigned long long base = sifted->start[origin[lexed]];
        leaf->from = base + (leaf->from - joined_at[lexed]);
        leaf->to = base + (leaf->to - joined_at[lexed]);
        leaf->line = origin[lexed];
    }
    args->read->text = sifted->text;
    args->read->size = sifted->size;
    args->read->lines = sifted->lines;
    args->read->first = NULL;
    g_platform_guard->buf_release(joined_at, g_code_owner);
    g_platform_guard->buf_release(origin, g_code_owner);
    g_platform_guard->buf_release(joined, g_code_owner);
    return leaved;
}

// the last line of the statement whose name the line `line` declares: the line it ends on at the depth it starts at. A
// body after its head goes to the bracket that closes it. The code lexes a window of lines at a time, and the window
// doubles while the statement runs past it, CLI_EFFECT_STATEMENT_LINES lines at max
EMBED_INLINE unsigned int effect_sift_statement_end(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    unsigned char *const window = g_platform_guard->temporary_buf_alloc(sifted->lines, g_code_owner);
    if (window == NULL)
    {
        return args->line;
    }
    unsigned int end = args->line;
    for (unsigned int span = 64u; span <= CLI_EFFECT_STATEMENT_LINES; span *= 2u)
    {
        const unsigned int last = ((sifted->lines - args->line) < span) ? sifted->lines : (args->line + span);
        mmgr_buf_zero(window, sifted->lines);
        memor.set(&(MemoriaCfg){.dst = window + args->line, .val = 1, .bytes = (embed_word)(last - args->line)});
        CliLeafRead read;
        unsigned char *const declares = sifted->declares;
        sifted->declares = NULL;
        const int lexed = EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = args->effect, .path = args->path,
                                     .sifted = sifted, .marked = window, .read = &read, .each = NULL, .context = NULL);
        sifted->declares = declares;
        unsigned int depth = 0u;
        int body = 0;
        int ended = 0;
        for (unsigned int leaf = 0u; lexed && !ended && (leaf < read.count); leaf += 1u)
        {
            const CliLeaf *const one = &read.leaf[leaf];
            if ((one->is & (CLI_LEAF_STRING | CLI_LEAF_COMMENT)) != 0u)
            {
                continue;
            }
            if ((depth == 0u) && ((one->is & CLI_LEAF_DIRECTIVE) != 0u) && (one->line != args->line))
            {
                end = (one->line > args->line) ? (one->line - 1u) : args->line;
                ended = 1;
                continue;
            }
            body |=
                (depth == 0u) && ((one->is & (CLI_LEAF_REGION | CLI_LEAF_OPEN)) == (CLI_LEAF_REGION | CLI_LEAF_OPEN));
            const int opens = (one->is & CLI_LEAF_OPEN) != 0u;
            const int closes = (one->is & CLI_LEAF_CLOSE) != 0u;
            depth += opens ? 1u : 0u;
            depth -= (closes && (depth > 0u)) ? 1u : 0u;
            if ((depth == 0u) && ((body && closes) || (!body && ((one->is & CLI_LEAF_STATEMENT) != 0u))))
            {
                end = one->line;
                ended = 1;
            }
        }
        g_platform_guard->buf_release(read.leaf, g_leaves_owner);
        if (ended || (last == sifted->lines))
        {
            end = ended ? end : (last - 1u);
            break;
        }
    }
    g_platform_guard->buf_release(window, g_code_owner);
    return end;
}

// the branch, `size` bytes of `text`, indexed into `sifted`: each line's first byte, one past the end after the last,
// and every line without a mark. Each is in a cell of its own, which effect_sift_index_free gives back. Returns 1, or 0
// where the cells cannot meet them
EMBED_INLINE int effect_sift_index(const EffectSiftCtx *args)
{
    CliEffectSifted *const sifted = args->sifted;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    unsigned int lines = 1u;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        const char *const newline =
            memor.chr(&(MemoriaCfg){.src = text + at, .val = '\n', .bytes = (embed_word)(size - at)});
        if (newline == NULL)
        {
            break;
        }
        lines += 1u;
        // the newline is at or past `at`, inside the text
        at = (unsigned long long)(newline - text);
    }
    *sifted = (CliEffectSifted){text, size, NULL, lines, NULL, NULL, NULL};
    sifted->start = g_platform_guard->temporary_buf_alloc(
        ((unsigned long long)lines + 1ULL) * sizeof(unsigned long long), g_code_owner);
    sifted->taken = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    sifted->declares = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    sifted->named = g_platform_guard->temporary_buf_alloc(lines, g_code_owner);
    if ((sifted->start == NULL) || (sifted->taken == NULL) || (sifted->declares == NULL) || (sifted->named == NULL))
    {
        return 0;
    }
    mmgr_buf_zero(sifted->taken, lines);
    mmgr_buf_zero(sifted->declares, lines);
    mmgr_buf_zero(sifted->named, lines);
    unsigned int line = 0u;
    sifted->start[0] = 0ULL;
    for (unsigned long long at = 0ULL; at < size; at += 1ULL)
    {
        if (text[at] == '\n')
        {
            line += 1u;
            sifted->start[line] = at + 1ULL;
        }
    }
    // the line after the last starts one past the end, as though a newline ended the text
    sifted->start[lines] = size + 1ULL;
    return 1;
}

// the cells of the index `sifted` given back
EMBED_INLINE void effect_sift_index_free(const EffectSiftCtx *args)
{
    g_platform_guard->buf_release(args->sifted->named, g_code_owner);
    g_platform_guard->buf_release(args->sifted->declares, g_code_owner);
    g_platform_guard->buf_release(args->sifted->taken, g_code_owner);
    g_platform_guard->buf_release(args->sifted->start, g_code_owner);
}

// the branch at `path`, `size` bytes of `text`, read as a sifted walk reads it into `read`. The sift finds each mark of
// the grammar that opens a directive, and each place where a name that the walk sifts for is whole. The code lexes only
// those lines, and the view's lines where the walk starts from this branch. There it takes a name's hits only above
// `upto`. The code reads each line that declares a name that the walk sifts for on to the statement's end. Every
// declaration that the lines name goes to `each` at its line: 1, or 0 where the cells or the grammar refused it
EMBED_INLINE int effect_sift_read(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    const char *const text = args->bytes;
    const unsigned long long size = args->size;
    // the read holds no leaves until a lex fills it. Thus a read that the cells refuse gives back nothing
    *args->read = (CliLeafRead){text, NULL, 0u, 0u, 0u, NULL, 0, NULL, NULL, 0};
    args->read->size = size;
    CliEffectSifted sifted;
    int leaved = EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = text, .size = size);
    const unsigned int lines = sifted.lines;
    unsigned char *const taken = sifted.taken;
    unsigned char *const declares = sifted.declares;
    // the directives by the marks of the branch's grammar, then the view's lines where the walk starts here, then each
    // name that it sifts for. The sift finds no directive where the grammar names no mark
    LanguageGrammar grammar = {0};
    (void)cli_symbols_grammar_read(&(CliSymbolsGrammarReadCtx){.path = args->path, .grammar_out = &grammar});
    const char *const mark = grammar.directive_mark;
    const char *const continued = grammar.directive_continued;
    const unsigned long long mark_length = cellul.len(&(CatenaFinitaCfg){.src = mark, .cap = LANGUAGE_MARK_MAX});
    CliEffectSiftHit hit = {
        &sifted, mark_length, 1,         0u,
        0u,      0u,          continued, cellul.len(&(CatenaFinitaCfg){.src = continued, .cap = LANGUAGE_MARK_MAX})};
    if (leaved && (mark_length != 0ULL))
    {
        (void)EMBED_CALL(cli_sift_length.find_all, CliSiftLengthCfg, .text = (const unsigned char *)text,
                         .length = size, .needle = (const unsigned char *)mark, .needle_length = mark_length, .fold = 0,
                         .found = effect_sift_hit, .context = &hit);
    }
    const unsigned int view_from = args->starting ? effect->view_from : 0u;
    const unsigned int view_to = args->starting ? ((effect->view_to < lines) ? effect->view_to : lines) : 0u;
    if (leaved && (view_from < view_to))
    {
        memor.set(&(MemoriaCfg){.dst = taken + view_from, .val = 1u, .bytes = view_to - view_from});
    }
    hit = (CliEffectSiftHit){&sifted, 0ULL, 0, args->starting ? args->upto : lines, view_from, view_to, NULL, 0ULL};
    for (unsigned int name = 0u; leaved && (name < effect->sift_names); name += 1u)
    {
        hit.length = effect->sift_length[name];
        (void)EMBED_CALL(cli_sift_length.find_all, CliSiftLengthCfg, .text = (const unsigned char *)text,
                         .length = size, .needle = (const unsigned char *)effect->sift_name[name],
                         .needle_length = effect->sift_length[name], .fold = 0, .found = effect_sift_hit,
                         .context = &hit);
    }
    // the code lexes the lines that a name is on once, to learn which declare it, and reads each of those to its
    // statement's end
    CliLeafRead found;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .marked = sifted.named, .read = &found, .each = NULL, .context = NULL);
    if (leaved)
    {
        g_platform_guard->buf_release(found.leaf, g_leaves_owner);
    }
    unsigned int reached = 0u;
    for (unsigned int line = 0u; leaved && (line < lines); line += 1u)
    {
        if ((declares[line] == 0u) || (line < reached))
        {
            continue;
        }
        const unsigned int end = EMBED_CALL(effect_sift_statement_end, EffectSiftCtx, .effect = effect,
                                            .path = args->path, .sifted = &sifted, .line = line);
        memor.set(&(MemoriaCfg){.dst = taken + line, .val = 1u, .bytes = (end >= line) ? ((end - line) + 1u) : 0u});
        reached = end + 1u;
    }
    sifted.declares = NULL;
    leaved =
        leaved && EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                             .marked = taken, .read = args->read, .each = args->each, .context = args->context);
    sifted.declares = declares;
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
    return leaved;
}

// the names that the view's lines of the branch that the walk starts from hold, put among those that the walk sifts
// for. That is each leaf that its grammar names a name or a type, but not one that declares, and not a string's or a
// comment's. The code lexes the lines alone and lets them go
EMBED_INLINE void effect_sift_view_names(const EffectSiftCtx *args)
{
    CliEffect *const effect = args->effect;
    CliEffectSifted sifted;
    if (!EMBED_CALL(effect_sift_index, EffectSiftCtx, .sifted = &sifted, .bytes = effect->start_text,
                    .size = effect->start_size))
    {
        EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
        effect->refused = 1;
        return;
    }
    const unsigned int to = (effect->view_to < sifted.lines) ? effect->view_to : sifted.lines;
    memor.set(&(MemoriaCfg){.dst = sifted.taken + effect->view_from,
                            .val = 1u,
                            .bytes = (to > effect->view_from) ? (to - effect->view_from) : 0u});
    unsigned char *const declares = sifted.declares;
    sifted.declares = NULL;
    CliLeafRead read;
    const int lexed =
        EMBED_CALL(effect_sift_lex, EffectSiftCtx, .effect = effect, .path = args->path, .sifted = &sifted,
                   .marked = sifted.taken, .read = &read, .each = NULL, .context = NULL);
    sifted.declares = declares;
    const unsigned long long named = CLI_LEAF_NAME | CLI_LEAF_TYPE;
    const unsigned long long passed = CLI_LEAF_DECLARES | CLI_LEAF_STRING | CLI_LEAF_COMMENT;
    for (unsigned int leaf = 0u; lexed && (leaf < read.count); leaf += 1u)
    {
        const CliLeaf *const one = &read.leaf[leaf];
        if (((one->is & named) == 0u) || ((one->is & passed) != 0u))
        {
            continue;
        }
        const char *const text = effect->start_text + one->from;
        const unsigned long long length = one->to - one->from;
        if (EMBED_CALL(effect_sift_named, EffectSiftCtx, .effect = effect, .name = text, .length = length))
        {
            continue;
        }
        if (effect->sift_names >= effect->sift_capacity)
        {
            break;
        }
        effect->sift_name[effect->sift_names] = text;
        effect->sift_length[effect->sift_names] = length;
        effect->sift_names += 1u;
    }
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
    EMBED_CALL(effect_sift_index_free, EffectSiftCtx, .sifted = &sifted);
}

static void cli_effect_walk(const SymbolsEffectCtx *args);

// whether the walk walked the branch at `path` already. Where it did not, the code puts it among those walked
EMBED_INLINE int cli_effect_on_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    for (unsigned int at = 0u; at < effect->walks; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                           .effect_read = effect, .at_value = effect->walked[at]),
                                         .other = args->path,
                                         .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    const unsigned int put =
        (effect->walks < effect->walk_capacity)
            ? EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                         .text = args->path,
                         .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}))
            : JSON_NONE;
    if (put == JSON_NONE)
    {
        effect->refused = 1;
        return 1;
    }
    effect->walked[effect->walks] = put;
    effect->walks += 1u;
    return 0;
}

// the lines of the declarations of the name sought that the tree holds in the branch at `path`, in the order of their
// lines. A walk that notes the name's leaves reads them off the branch's own leaves when it reads them
EMBED_INLINE void cli_effect_find_run(const SymbolsEffectCtx *args)
{
    const char *path = args->path;
    CliEffectBranch *branch = args->branch;
    branch->needles = 0u;
    branch->declared =
        args->effect->slicing
            ? g_platform_guard->temporary_buf_alloc(CLI_EFFECT_DECLARED_MAX * sizeof(CliEffectDeclared), g_code_owner)
            : NULL;
    branch->declareds = 0u;
    branch->declared_capacity = (branch->declared != NULL) ? CLI_EFFECT_DECLARED_MAX : 0u;
    if (args->effect->noted != NULL)
    {
        return;
    }
    const unsigned int file = EMBED_CALL(cli_symbols_tree_path.branch_get, CliSymbolsTreePathCfg, .path = path);
    CliTreeBranch read = {0};
    if (file != CLI_BRANCHES_MAX)
    {
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
    }
    const CliTreeBranch *const stored = (file != CLI_BRANCHES_MAX) ? &read : NULL;
    char *const scratch = (stored != NULL) ? cli_branch_copy_alloc() : NULL;
    if (scratch != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = stored->cell, .dst = scratch, .bytes = stored->bytes});
    }
    const unsigned int count = (scratch != NULL) ? stored->count : 0u;
    for (unsigned int each = 0u; each < count; each += 1u)
    {
        const CliDeclaration *const symbol = &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations,
                                                         CliSymbolsTreeBranchScratchCfg, .scratch_read = scratch)[each];
        if ((symbol->length == args->effect->length) && (branch->needles < CLI_EFFECT_NEEDLE) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = scratch + symbol->name,
                       .other_pointer = args->effect->name, .size = args->effect->length))
        {
            branch->needle[branch->needles] = symbol->line;
            branch->needles += 1u;
        }
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
}

// One call of cli_effect_find as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsEffectCtx *args;
} CliTreeJobEffectFind;

// the job of cli_effect_find, run by the thread that holds the claim of the tree
static void cli_effect_find_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliTreeJobEffectFind *const call = (const CliTreeJobEffectFind *)context;
    cli_effect_find_run(call->args);
}

EMBED_INLINE void cli_effect_find(const SymbolsEffectCtx *args)
{
    CliTreeJobEffectFind call = {args};
    cli_tree_run(cli_effect_find_job, &call);
}

// a declaration that the leaves of a branch name, when a slice's walk or a walk that notes reads the leaves. A branch's
// own text, the editor's or one that the tree did not read yet, declares what its leaves name. For a walk that notes,
// its line goes among those of the name sought. For a slice's walk, it goes after those before it
static void cli_effect_declaring(const DeclaredCfg *args)
{
    unsigned long long length = args->length;
    CliEffectDeclaring *const declaring = (CliEffectDeclaring *)args->context;
    CliEffect *const effect = declaring->effect;
    CliEffectBranch *const branch = declaring->branch;
    if ((effect->length != 0ULL) && (length == effect->length) && (branch->needles < CLI_EFFECT_NEEDLE) &&
        EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = args->name, .other_pointer = effect->name,
                   .size = length))
    {
        branch->needle[branch->needles] = args->line;
        branch->needles += 1u;
    }
    if (!effect->slicing)
    {
        return;
    }
    if (branch->declareds >= branch->declared_capacity)
    {
        effect->refused = 1;
        return;
    }
    const unsigned int named = EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx,
                                          .effect = effect, .text = args->name, .length = length);
    const unsigned int typed =
        EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                   .text = args->type, .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = POOL_BYTES}));
    if ((named != JSON_NONE) && (typed != JSON_NONE))
    {
        // a name a grammar's token covers is below 2^32 bytes
        branch->declared[branch->declareds] = (CliEffectDeclared){args->line, named, (unsigned int)length, typed};
        branch->declareds += 1u;
    }
}

// the leaf after the last of the directive whose role is the leaf `role`. That is the end of its line, and of each next
// line while the line before it ends with a leaf that its grammar names `continued`
EMBED_INLINE unsigned int cli_effect_directive_end(const SymbolsEffectCtx *args)
{
    unsigned int leaf = args->role;
    for (unsigned int lines = 0u; lines < CLI_EFFECT_DIRECTIVE_LINES; lines += 1u)
    {
        const unsigned int line = args->read->leaf[leaf].line;
        unsigned int last = leaf;
        while (((leaf + 1u) < args->read->count) && (args->read->leaf[leaf + 1u].line == line))
        {
            leaf += 1u;
            last = ((args->read->leaf[leaf].is & CLI_LEAF_BLANK) == 0u) ? leaf : last;
        }
        const int continued = (args->read->leaf[last].is & CLI_LEAF_CONTINUED) != 0u;
        if (!continued || ((leaf + 1u) >= args->read->count))
        {
            break;
        }
        leaf += 1u;
    }
    return leaf + 1u;
}

// the first leaf from `from` to before `to` none of whose blank or comment it is, `to` where all are
EMBED_INLINE unsigned int cli_effect_next(const SymbolsEffectCtx *args)
{
    unsigned int from = args->from;
    while ((from < args->to) && ((args->read->leaf[from].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        from += 1u;
    }
    return from;
}

// the integer that the leaves from `from` to before `to` give as a condition. The code passes over its blanks, comments
// and the leaves that carry its line on to the next
EMBED_INLINE long long cli_effect_judged(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    CliEffectToken *const token = g_platform_guard->temporary_buf_alloc(
        (unsigned long long)((args->to - args->from) + 1u) * sizeof(CliEffectToken), g_code_owner);
    if (token == NULL)
    {
        effect->refused = 1;
        return 0LL;
    }
    unsigned int count = 0u;
    for (unsigned int leaf = args->from; leaf < args->to; leaf += 1u)
    {
        const CliLeaf *const one = &read->leaf[leaf];
        if ((one->is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED)) == 0u)
        {
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                .read_read = read, .leaf = leaf, .length_pointer = &length);
            token[count] = (CliEffectToken){text, length, one->is, one->binds, one->base, one->does};
            count += 1u;
        }
    }
    const long long value = EMBED_CALL(cli_symbols_effect_internal.effect_value, CliSymbolsEffectCtx, .effect = effect,
                                       .token = token, .count = count, .through = 0u);
    g_platform_guard->buf_release(token, g_code_owner);
    return value;
}

// the define or undefine whose role is the leaf `role` and whose name is the leaf `named`. Its leaves go from its
// line's first, `from`, to before `end`. The walk met it in the branch at `path`, a place among the texts, `read_at`
// among the branches that a slice's walk read whole
//
// Where the leaf right after the name is a parameter's leaf but no name, the macro takes arguments like a call. That
// leaf opens its parameters, and the next such leaf closes them. Each leaf between them that its grammar names a
// parameter and a name is one parameter. A leaf named `rest` among them takes the arguments past them. Its value is the
// leaves after, and its text is the define's from the leaf after its name, without white space at either end
EMBED_INLINE void cli_effect_define(const SymbolsEffectCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int path = args->path_u32;
    unsigned int end = args->end;
    const CliEffectSeen seen = {
        CLI_SEEN_MACRO, args->read_at, read->leaf[args->role].line, args->from, end, JSON_NONE, 0u, JSON_NONE};
    CliEffectMet met = {.seen = EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = args->effect, .seen = &seen),
                        .read = read,
                        .path = path,
                        .line = read->leaf[args->role].line,
                        .undefined = (read->leaf[args->role].is & CLI_LEAF_UNDEF) != 0u};
    met.name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = read,
                          .leaf = args->named_u32, .length_pointer = &met.name_length);
    // a leaf of the parameters' brackets is a parameter's and no name's nor the rest's
    const unsigned long long roles = CLI_LEAF_PARAMETER | CLI_LEAF_NAME | CLI_LEAF_REMAINDER;
    unsigned int leaf = args->named_u32 + 1u;
    met.called = (leaf < end) && ((read->leaf[leaf].is & roles) == CLI_LEAF_PARAMETER);
    if (met.called)
    {
        leaf += 1u;
        while ((leaf < end) && ((read->leaf[leaf].is & roles) != CLI_LEAF_PARAMETER))
        {
            const unsigned long long is = read->leaf[leaf].is;
            met.rest |= (is & CLI_LEAF_REMAINDER) != 0u;
            if (((is & roles) == (CLI_LEAF_PARAMETER | CLI_LEAF_NAME)) && (met.params < CLI_DEFINE_PARAMS))
            {
                met.param[met.params] =
                    EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = read,
                               .leaf = leaf, .length_pointer = &met.param_length[met.params]);
                met.params += 1u;
            }
            leaf += 1u;
        }
        leaf += (leaf < end) ? 1u : 0u;
    }
    met.first = leaf;
    met.end = met.undefined ? leaf : end;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT | CLI_LEAF_CONTINUED;
    const unsigned int first =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->named_u32 + 1u, .to = end);
    unsigned int last = end;
    while ((last > first) && ((read->leaf[last - 1u].is & passed) != 0u))
    {
        last -= 1u;
    }
    const unsigned long long text_from = (first < last) ? read->leaf[first].from : 0ULL;
    met.value = read->text + text_from;
    met.value_length = (first < last) ? (read->leaf[last - 1u].to - text_from) : 0ULL;
    EMBED_CALL(cli_effect_intersect, SymbolsEffectCtx, .effect = args->effect, .met = &met);
}

// the condition that the directive whose role is the leaf `role` opens, put last among those of the branch. The
// condition asks whether the name `named`, `length` bytes, has a definition, or whether its leaves to before `end` give
// a value that is not 0
EMBED_INLINE void cli_effect_condition_open(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    const int active = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
    const int defined = (args->length != 0ULL) &&
                        (EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx, .effect_read = effect,
                                    .name = args->named, .length = args->length) != JSON_NONE);
    int holds;
    if ((is & CLI_LEAF_IF) != 0u)
    {
        holds = EMBED_CALL(cli_effect_judged, SymbolsEffectCtx, .effect = effect, .read = &branch->read,
                           .from = args->role + 1u, .to = args->end) != 0LL;
    }
    else if ((is & CLI_LEAF_IFDEF) != 0u)
    {
        holds = defined;
    }
    else
    {
        holds = !defined;
    }
    if (branch->open < CLI_EFFECT_DEPTH)
    {
        branch->condition[branch->open] = (CliEffectCondition){active && holds, holds, active};
        branch->open += 1u;
    }
}

// the branch's last open condition turned or closed by the directive whose role is the leaf `role`: 1, or 0 where the
// directive does neither
EMBED_INLINE int cli_effect_condition_turn(const SymbolsEffectCtx *args)
{
    CliEffectBranch *const branch = args->branch;
    const unsigned long long is = branch->read.leaf[args->role].is;
    CliEffectCondition *const open = (branch->open > 0u) ? &branch->condition[branch->open - 1u] : NULL;
    if (((is & CLI_LEAF_ELIF) != 0u) && (open != NULL))
    {
        const int holds =
            !open->reserved && (EMBED_CALL(cli_effect_judged, SymbolsEffectCtx, .effect = args->effect,
                                           .read = &branch->read, .from = args->role + 1u, .to = args->end) != 0LL);
        open->active = open->outer && holds;
        open->reserved |= holds;
        return 1;
    }
    if (((is & CLI_LEAF_ELSE) != 0u) && (open != NULL))
    {
        open->active = open->outer && !open->reserved;
        open->reserved = 1;
        return 1;
    }
    if ((is & CLI_LEAF_ENDIF) != 0u)
    {
        branch->open -= (branch->open > 0u) ? 1u : 0u;
        return 1;
    }
    return 0;
}

// the include whose role is the leaf `role`, with its first leaf after that at `named_u32`. The walk walks the file of
// the tree that it reaches. Else, for a slice's walk, the walk meets it as an include of no file of the tree. Its file
// is the leaf that its grammar names the included file. The code looks for it beside the branch where the grammar names
// it so
EMBED_INLINE void cli_effect_directive_include(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *const read = &args->branch->read;
    unsigned int included = args->named_u32;
    while ((included < args->end) && ((read->leaf[included].is & CLI_LEAF_INCLUDED) == 0u))
    {
        included += 1u;
    }
    if (((read->leaf[args->role].is & CLI_LEAF_INCLUDE) == 0u) || (included >= args->end) ||
        (args->depth >= CLI_EFFECT_DEPTH))
    {
        return;
    }
    unsigned long long size = 0ULL;
    const char *const file = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                        .read_read = read, .leaf = included, .length_pointer = &size);
    const int angled = (read->leaf[included].is & CLI_LEAF_ADJACENT) == 0u;
    char reached[PATH_MAX_LEN];
    // a sifted walk reads no header: each include goes to the server as its line, and the server reads the file
    if (!effect->sifting && EMBED_CALL(cli_effect_include, SymbolsEffectCtx, .effect_read = effect,
                                       .path = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx,
                                                          .effect_read = effect, .at_value = args->path_u32),
                                       .named = file, .length = size, .angled = angled, .out = reached))
    {
        EMBED_CALL(cli_effect_walk, SymbolsEffectCtx, .effect = effect, .path = reached, .upto = CLI_EFFECT_INPUT,
                   .depth = args->depth + 1u);
        return;
    }
    const CliEffectSeen seen = {
        CLI_SEEN_INCLUDE, args->branch->read_at, read->leaf[args->role].line, args->from, args->end, JSON_NONE, 0u,
        JSON_NONE};
    (void)EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = effect, .seen = &seen);
}

// the directive whose role is the leaf `role`, with its leaves from its line's first, `from`, to before `end`, in the
// branch at `path`, a place among the texts. The walk opens, turns and closes its conditions. In an active region it
// meets its defines and undefines, and walks its includes of the tree's files. For a slice's walk, it also meets an
// include of no file of the tree
static void cli_effect_directive(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *const read = &args->branch->read;
    const unsigned long long is = read->leaf[args->role].is;
    const int active = (args->branch->open == 0u) || args->branch->condition[args->branch->open - 1u].active;
    const unsigned int named =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->role + 1u, .to = args->end);
    unsigned long long length = 0ULL;
    const char *const name = (named < args->end)
                                 ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                              .read_read = read, .leaf = named, .length_pointer = &length)
                                 : "";
    if ((is & (CLI_LEAF_IF | CLI_LEAF_IFDEF | CLI_LEAF_IFNDEF)) != 0u)
    {
        EMBED_CALL(cli_effect_condition_open, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
                   .role = args->role, .end = args->end, .named = name, .length = length);
        return;
    }
    if (EMBED_CALL(cli_effect_condition_turn, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
                   .role = args->role, .end = args->end) ||
        !active || (named >= args->end))
    {
        return;
    }
    if ((is & (CLI_LEAF_DEFINE | CLI_LEAF_UNDEF)) != 0u)
    {
        EMBED_CALL(cli_effect_define, SymbolsEffectCtx, .effect = effect, .read = read, .path_u32 = args->path_u32,
                   .read_at = args->branch->read_at, .role = args->role, .from = args->from, .named_u32 = named,
                   .end = args->end);
        return;
    }
    EMBED_CALL(cli_effect_directive_include, SymbolsEffectCtx, .effect = effect, .branch = args->branch,
               .path_u32 = args->path_u32, .role = args->role, .from = args->from, .named_u32 = named, .end = args->end,
               .depth = args->depth);
}

// a branch that a slice's walk read whole, its bytes and its leaves, put in the walk's cell after those read before.
// Returns its place among them, or JSON_NONE, with the walk refused, where the cells cannot meet it
EMBED_INLINE unsigned int cli_effect_branch_read_append(const SymbolsEffectCtx *args)
{
    if (args->effect->branches_read >= args->effect->branch_read_capacity)
    {
        args->effect->refused = 1;
        return JSON_NONE;
    }
    args->effect->branch_read[args->effect->branches_read] =
        (CliEffectBranchRead){args->path_u32, args->bytes, args->size, args->from_disk, *args->read};
    args->effect->branches_read += 1u;
    return args->effect->branches_read - 1u;
}

// each leaf from `first` to before `end` of the branch that the walk starts from that names the name sought, neither a
// comment's nor a string's. The code passes it on with the definition of the name in effect there, as a usage knows it.
// That is the define in effect, else the first declaration of it that the walk met, else none
EMBED_INLINE void cli_effect_noted_line(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    for (unsigned int leaf = args->first; (effect->noted != NULL) && (effect->length != 0ULL) && (leaf < args->end);
         leaf += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                            .read_read = read, .leaf = leaf, .length_pointer = &length);
        if (((read->leaf[leaf].is & CLI_LEAF_NAME) == 0u) ||
            ((read->leaf[leaf].is & (CLI_LEAF_COMMENT | CLI_LEAF_STRING)) != 0u) || (length != effect->length) ||
            !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text, .other_pointer = effect->name, .size = length))
        {
            continue;
        }
        const unsigned int macro = EMBED_CALL(cli_symbols_name_internal.effect_macro, CliSymbolsNameCtx,
                                              .effect_read = effect, .name = effect->name, .length = effect->length);
        const char *defined;
        if (macro != JSON_NONE)
        {
            defined = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                 .at_value = effect->macro[macro].path);
        }
        else if (effect->first_found)
        {
            defined = EMBED_CALL(cli_symbols_internal.effect_text, CliSymbolsCtx, .effect_read = effect,
                                 .at_value = effect->first_path);
        }
        else
        {
            defined = NULL;
        }
        const unsigned int line = (macro != JSON_NONE) ? effect->macro[macro].line : effect->first_line;
        EMBED_CALL(effect->noted, CliEffectNotedCfg, .context = effect->noted_context, .read = read, .leaf = leaf,
                   .path = defined, .line = line);
    }
}

// the line of the branch's leaf `from` that a needle of the walk names, from its first leaf to its last. The code puts
// it among the walk's texts with where it is. The first such line that the walk found counts as the name's first
// declaration. The branch's bytes are `bytes`
EMBED_INLINE void cli_effect_line_found(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const CliLeafRead *read = args->read;
    const unsigned int line = read->leaf[args->from].line;
    unsigned int last = args->from;
    while (((last + 1u) < read->count) && (read->leaf[last + 1u].line == line))
    {
        last += 1u;
    }
    const unsigned int first =
        EMBED_CALL(cli_effect_next, SymbolsEffectCtx, .read = read, .from = args->from, .to = last + 1u);
    const unsigned long long from = (first <= last) ? read->leaf[first].from : 0ULL;
    const unsigned int output =
        EMBED_CALL(cli_symbols_text_length_internal.effect_append, CliSymbolsTextLengthCtx, .effect = effect,
                   .text = (const char *)args->bytes + from, .length = read->leaf[last].to - from);
    effect->found_path = args->path_u32;
    effect->found_text = output;
    effect->found_line = line;
    effect->found = output != JSON_NONE;
    effect->first_path = effect->first_found ? effect->first_path : args->path_u32;
    effect->first_line = effect->first_found ? effect->first_line : line;
    effect->first_found = 1;
}

// the line of the branch's leaf `from`, which is no directive's, read. In an active region, the walk meets each
// declaration on it. Whatever the region, `declared_at` moves past them. The code puts the line among the walk's texts
// for each needle that names it
EMBED_INLINE void cli_effect_line_met(const SymbolsEffectCtx *args)
{
    const CliEffectBranch *const branch = args->branch;
    const unsigned int line = args->read->leaf[args->from].line;
    const int active = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
    unsigned int declared = *args->declared_at;
    for (; (declared < branch->declareds) && (branch->declared[declared].line == line); declared += 1u)
    {
        const CliEffectDeclared *const one = &branch->declared[declared];
        const CliEffectSeen seen = {CLI_SEEN_DECLARED, branch->read_at, line,     args->from, 0u,
                                    one->name,         one->length,     one->type};
        if (active)
        {
            (void)EMBED_CALL(cli_effect_visit, SymbolsEffectCtx, .effect = args->effect, .seen = &seen);
        }
    }
    *args->declared_at = declared;
    for (unsigned int at = 0u; active && (at < branch->needles); at += 1u)
    {
        if (branch->needle[at] == line)
        {
            EMBED_CALL(cli_effect_line_found, SymbolsEffectCtx, .effect = args->effect, .read = args->read,
                       .from = args->from, .bytes = args->bytes, .path_u32 = args->path_u32);
        }
    }
}

// the leaves of the branch, read in order, to the line before `upto`. A directive's line counts as one, and the code
// reads every other line. It passes each line first to where its lines go, and the walk ends there where that refuses
// it
EMBED_INLINE void cli_effect_leaves_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    CliEffectBranch *const branch = args->branch;
    const CliLeafRead *const read = &branch->read;
    unsigned int leaf = 0u;
    unsigned int declared = 0u;
    while ((leaf < read->count) && (read->leaf[leaf].line < args->upto) && !effect->refused)
    {
        const unsigned int line = read->leaf[leaf].line;
        const unsigned int line_first = leaf;
        const int active_here = (branch->open == 0u) || branch->condition[branch->open - 1u].active;
        if ((args->depth == 0u) && (effect->reached != NULL) &&
            !EMBED_CALL(effect->reached, CliEffectReachedCfg, .context = effect->reached_context, .read = read,
                        .leaf = leaf, .active = active_here))
        {
            break;
        }
        unsigned int role = leaf;
        while ((role < read->count) && (read->leaf[role].line == line) &&
               ((read->leaf[role].is & CLI_LEAF_DIRECTIVE) == 0u) &&
               ((read->leaf[role].is & (CLI_LEAF_BLANK | CLI_LEAF_KEYWORD)) != 0u))
        {
            role += 1u;
        }
        // a declaration on a line the walk passed over, or on a directive's, is none the walk meets
        while ((declared < branch->declareds) && (branch->declared[declared].line < line))
        {
            declared += 1u;
        }
        if ((role < read->count) && (read->leaf[role].line == line) &&
            ((read->leaf[role].is & CLI_LEAF_DIRECTIVE) != 0u))
        {
            leaf = EMBED_CALL(cli_effect_directive_end, SymbolsEffectCtx, .read = read, .role = role);
            EMBED_CALL(cli_effect_directive, SymbolsEffectCtx, .effect = effect, .branch = branch,
                       .path_u32 = args->path_u32, .role = role, .from = line_first, .end = leaf, .depth = args->depth);
        }
        else
        {
            EMBED_CALL(cli_effect_line_met, SymbolsEffectCtx, .effect = effect, .branch = branch, .read = read,
                       .from = leaf, .bytes = args->bytes, .path_u32 = args->path_u32, .declared_at = &declared);
            while ((leaf < read->count) && (read->leaf[leaf].line == line))
            {
                leaf += 1u;
            }
        }
        if ((args->depth == 0u) && active_here)
        {
            EMBED_CALL(cli_effect_noted_line, SymbolsEffectCtx, .effect = effect, .read = read, .first = line_first,
                       .end = leaf);
        }
    }
}

// the branch at `path`, walked from its first line to before line `upto`, CLI_EFFECT_INPUT for all of it. The walk
// takes it once, with its includes `depth` deep. For a slice's walk, its bytes and leaves stay in the walk's cell until
// the code gives the walk back. The walk also meets each declaration that its leaves name on a line of an active region
//
// For a walk that notes, the code passes on each leaf of the name in the branch it starts from when it passes its line.
// The code passes each line of that branch to where its lines go before the walk reads it. The walk ends there where
// that refuses it
static void cli_effect_walk(const SymbolsEffectCtx *args)
{
    CliEffect *effect = args->effect;
    const char *path = args->path;
    if (effect->refused || EMBED_CALL(cli_effect_on_walk, SymbolsEffectCtx, .effect = effect, .path = path))
    {
        return;
    }
    const unsigned int path_at = effect->walked[effect->walks - 1u];
    CliEffectBranch *const branch = g_platform_guard->temporary_buf_alloc(sizeof(CliEffectBranch), g_code_owner);
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = effect->root, .relative = path, .joined = full);
    // the branch the walk starts from is the editor's text where the caller gives one, else every branch is the disk's
    const int from_disk = (effect->start_text == NULL) ||
                          !cellul.eq(&(CatenaFinitaCfg){.src = path, .other = effect->start, .cap = POOL_BYTES});
    unsigned long long size = from_disk ? 0ULL : effect->start_size;
    const unsigned char *bytes;
    if (branch == NULL)
    {
        bytes = NULL;
    }
    else if (from_disk)
    {
        bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full, .size_pointer = &size,
                           .owner = g_code_owner);
    }
    else
    {
        bytes = (const unsigned char *)effect->start_text;
    }
    if (bytes == NULL)
    {
        effect->refused |= branch == NULL;
        g_platform_guard->buf_release(branch, g_code_owner);
        return;
    }
    branch->open = 0u;
    branch->read_at = JSON_NONE;
    EMBED_CALL(cli_effect_find, SymbolsEffectCtx, .effect = effect, .path = path, .branch = branch);
    const char *const text = (const char *)bytes;
    CliEffectDeclaring declaring = {effect, branch};
    const int declares = effect->slicing || (effect->noted != NULL);
    // a sifted walk lexes only the lines the sift finds; every other walk lexes the branch whole
    const int leaved =
        effect->sifting
            ? EMBED_CALL(effect_sift_read, EffectSiftCtx, .effect = effect, .path = path, .bytes = text, .size = size,
                         .read = &branch->read, .each = declares ? cli_effect_declaring : NULL,
                         .context = declares ? &declaring : NULL, .starting = !from_disk, .upto = args->upto)
            : EMBED_CALL(cli_symbols_path_internal.leaves_declare, CliSymbolsPathCtx, .path = path, .state = "root",
                         .text = text, .size = size, .read = &branch->read,
                         .each = declares ? cli_effect_declaring : NULL, .context = declares ? &declaring : NULL);
    branch->read_at =
        (leaved && effect->slicing)
            ? EMBED_CALL(cli_effect_branch_read_append, SymbolsEffectCtx, .effect = effect, .path_u32 = path_at,
                         .bytes = bytes, .size = size, .from_disk = from_disk, .read = &branch->read)
            : JSON_NONE;
    if (leaved)
    {
        EMBED_CALL(cli_effect_leaves_walk, SymbolsEffectCtx, .effect = effect, .branch = branch, .path_u32 = path_at,
                   .bytes = bytes, .upto = args->upto, .depth = args->depth);
    }
    // a branch that a slice's walk read whole stays in the walk's cell until the code gives the walk back
    if (branch->read_at == JSON_NONE)
    {
        g_platform_guard->buf_release(branch->read.leaf, g_leaves_owner);
        branch->read.leaf = NULL;
        branch->read.count = 0u;
        branch->read.capacity = 0u;
        if (from_disk)
        {
            g_platform_guard->buf_release((void *)(embed_word)bytes, g_code_owner);
        }
    }
    g_platform_guard->buf_release(branch->declared, g_code_owner);
    g_platform_guard->buf_release(branch, g_code_owner);
}

// the least scale that fit the last walk taken whole, where the next walk starts
static embed_atomic_u32 s_effect_scale = EMBED_ATOMIC_INIT(0u);

unsigned int cli_effect_scale_first(void)
{
    return EMBED_ATOMIC_LOAD(&s_effect_scale);
}

// the least scale whose lists and texts fit what `effect` put in them
static unsigned int effect_scale_held(const CliEffect *effect)
{
    unsigned int scale = 0u;
    for (; scale < (CLI_EFFECT_SCALES - 1u); scale += 1u)
    {
        const unsigned int down = (CLI_EFFECT_SCALES - 1u) - scale;
        const unsigned int list = CLI_EFFECT_LIST_MAX >> down;
        if ((effect->branches_read <= list) && (effect->macros <= list) && (effect->seens <= list) &&
            (effect->walks <= list) && (effect->value_leaves <= (CLI_EFFECT_VALUES_MAX >> down)) &&
            (effect->text.at < (CLI_EFFECT_TEXT_CAPACITY >> down)))
        {
            break;
        }
    }
    return scale;
}

int cli_effect_scale_again(const CliEffect *effect)
{
    if (!effect->refused)
    {
        EMBED_ATOMIC_STORE(&s_effect_scale, effect_scale_held(effect));
        return 0;
    }
    const int again = effect->scale < (CLI_EFFECT_SCALES - 1u);
    if (again)
    {
        EMBED_ATOMIC_STORE(&s_effect_scale, effect->scale + 1u);
    }
    return again;
}

static CliEffect *cli_effect_init_run(const CliSymbolsPathNameCtx *args)
{
    const char *name = args->name;
    int slicing = args->slicing;
    const unsigned int scale = (args->scale < CLI_EFFECT_SCALES) ? args->scale : (CLI_EFFECT_SCALES - 1u);
    const unsigned int down = (CLI_EFFECT_SCALES - 1u) - scale;
    const unsigned int list = CLI_EFFECT_LIST_MAX >> down;
    const unsigned int values = CLI_EFFECT_VALUES_MAX >> down;
    const unsigned long long texts = CLI_EFFECT_TEXT_CAPACITY >> down;
    // the effect lives for the one walk that takes it: a cell of the temporary tier
    CliEffect *const effect = g_platform_guard->temporary_buf_alloc(sizeof(CliEffect), g_code_owner);
    // the walk's lists and texts in one cell, each at the scale's size
    const unsigned long long branch_bytes = list * sizeof(CliEffectBranchRead);
    const unsigned long long macro_bytes = list * sizeof(CliEffectMacro);
    const unsigned long long seen_bytes = list * sizeof(CliEffectSeen);
    const unsigned long long leaf_bytes = values * sizeof(CliEffectValueLeaf);
    const unsigned long long walked_bytes = list * sizeof(unsigned int);
    const unsigned long long list_bytes = branch_bytes + macro_bytes + seen_bytes + leaf_bytes + walked_bytes;
    char *const cell =
        (effect != NULL) ? g_platform_guard->temporary_buf_alloc(list_bytes + texts, g_code_owner) : NULL;
    if (cell == NULL)
    {
        g_platform_guard->buf_release(effect, g_code_owner);
        mmgr_line_put(args->err_msg, command_line_message("symbols-effect.not-enough-memory-analysis"));
        return NULL;
    }
    effect->scale = scale;
    effect->text = (VerbaLinea){cell + list_bytes, texts, 0ULL};
    memor.cpy(&(MemoriaCfg){.dst = effect->root, .src = s_cli_tree_root, .bytes = PATH_MAX_LEN});
    effect->start = args->path;
    effect->start_text = NULL;
    effect->start_size = 0ULL;
    effect->branch_read = (CliEffectBranchRead *)(void *)cell;
    effect->branches_read = 0u;
    effect->branch_read_capacity = list;
    effect->macro = (CliEffectMacro *)(void *)(cell + branch_bytes);
    effect->macros = 0u;
    effect->macro_capacity = list;
    effect->seen = (CliEffectSeen *)(void *)(cell + branch_bytes + macro_bytes);
    effect->seens = 0u;
    effect->seen_capacity = list;
    effect->value_leaf = (CliEffectValueLeaf *)(void *)(cell + branch_bytes + macro_bytes + seen_bytes);
    effect->value_leaves = 0u;
    effect->value_leaf_capacity = values;
    effect->walked = (unsigned int *)(void *)(cell + branch_bytes + macro_bytes + seen_bytes + leaf_bytes);
    effect->walks = 0u;
    effect->walk_capacity = list;
    effect->name = name;
    effect->length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
    effect->found = 0;
    effect->first_path = JSON_NONE;
    effect->first_line = 0u;
    effect->first_found = 0;
    effect->slicing = slicing;
    effect->noted = NULL;
    effect->noted_context = NULL;
    effect->reached = NULL;
    effect->reached_context = NULL;
    effect->refused = 0;
    effect->sifting = 0;
    effect->view_from = 0u;
    effect->view_to = 0u;
    effect->sift_name = NULL;
    effect->sift_length = NULL;
    effect->sift_names = 0u;
    effect->sift_capacity = 0u;
    return effect;
}

// One call of cli_effect_init as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathNameCtx *args;
    CliEffect *result;
} CliTreeJobEffectInit;

// the job of cli_effect_init, run by the thread that holds the claim of the tree
static void cli_effect_init_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobEffectInit *const call = (CliTreeJobEffectInit *)context;
    call->result = cli_effect_init_run(call->args);
}

CliEffect *cli_effect_init(const CliSymbolsPathNameCtx *args)
{
    CliTreeJobEffectInit call = {args, NULL};
    cli_tree_run(cli_effect_init_job, &call);
    return call.result;
}

void cli_effect_alloc(const CliSymbolsPathEffectCtx *args)
{
    const char *path = args->path;
    // a sifted walk sifts for the names the view's lines hold, and for those the slice asked it to besides
    if (args->effect->sifting && (args->effect->start_text != NULL))
    {
        EMBED_CALL(effect_sift_view_names, EffectSiftCtx, .effect = args->effect, .path = path);
    }
    EMBED_CALL(cli_effect_walk, SymbolsEffectCtx, .effect = args->effect, .path = path, .upto = args->line_u32,
               .depth = 0u);
}

void cli_effect_input_back(const CliSymbolsTextLengthCtx *args)
{
    for (unsigned int at = 0u; at < args->effect->branches_read; at += 1u)
    {
        g_platform_guard->buf_release((&args->effect->branch_read[at].read)->leaf, g_leaves_owner);
        (&args->effect->branch_read[at].read)->leaf = NULL;
        (&args->effect->branch_read[at].read)->count = 0u;
        (&args->effect->branch_read[at].read)->capacity = 0u;
        if (args->effect->branch_read[at].from_disk)
        {
            g_platform_guard->buf_release((void *)(embed_word)(args->effect->branch_read[at].bytes), g_code_owner);
        }
    }
    g_platform_guard->buf_release(args->effect->branch_read, g_code_owner);
    g_platform_guard->buf_release(args->effect, g_code_owner);
}

// The signature of the call that the cursor is in, from the tree. The code finds the call off the
// leaves of the lines that the page passes, with its arguments and each one's type. It finds every declaration of its
// name in the tree, and reads its head off its own file's leaves. It checks each against the arguments, the best fit
// first. This file reads no language but by its plugin's grammar

#define CLI_SYMBOLS_ARGUMENTS 32u
// The call that the cursor is in: its name's leaf, its bracket's, and the argument that the cursor is in. Also each
// argument's first leaf, the leaf after its last, and its type
typedef struct
{
    unsigned int name;
    unsigned int open;
    unsigned int active;
    unsigned int arguments;
    unsigned int first[CLI_SYMBOLS_ARGUMENTS];
    unsigned int end[CLI_SYMBOLS_ARGUMENTS];
    CliSymbolType type[CLI_SYMBOLS_ARGUMENTS];
} CliSymbolCall;
// A signature worked out, in a cell of its own: the call, the heads of its name's declarations, and how many. Also the
// places of those read in order of fit, how many, and the tree's top. Then the path and line of a name's sought
// declaration, and the id of the language that the code reads the call in
typedef struct
{
    CliSymbolCall call;
    CliSymbolHead head[CLI_SYMBOLS_HEADS];
    unsigned int heads;
    unsigned int order[CLI_SYMBOLS_HEADS];
    unsigned int ordered;
    char root[PATH_MAX_LEN];
    char needle[PATH_MAX_LEN];
    unsigned int needle_line;
    char language[NAME_MAX_LEN];
} CliSymbolSignature;
// how many lines above the cursor's the call can open on, and the max arguments read. Also the max bytes of an
// argument's written text
#define CLI_SYMBOLS_CALL_LINES 24u
#define CLI_SYMBOLS_ARGUMENT_TEXT 80ULL

typedef struct
{
    const CliSymbolSignature *signature_read;
    const char *path;
    const char *text;
    unsigned long long size;
    unsigned int line;
    unsigned int col;
    const CliLeafRead *read;
    unsigned long long cursor;
    CliSymbolCall *call;
    unsigned int first;
    unsigned int end;
    CliSymbolSignature *signature;
    const CliTreeBranch *branch;
    char *scratch;
    const char *name;
    unsigned long long length;
    CliSymbolType *type;
    unsigned int argument;
    VerbaLinea *out;
    const CellOwner *owner;
    SignatureStore *store;
} SymbolsSignatureCtx;
// whether the file at `path` opens in the language that the code reads the call in
EMBED_INLINE int cli_signature_language_is(const SymbolsSignatureCtx *args)
{
    const char *path = args->path;
    char id[NAME_MAX_LEN];
    return EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = id) &&
           cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->signature_read->language, .cap = POOL_BYTES});
}

// the byte of `size` bytes of `text` the place `line`, `col` is at, `size` where the text has no such line
EMBED_INLINE unsigned long long cli_signature_cursor(const SymbolsSignatureCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int line = args->line;
    unsigned int col = args->col;
    unsigned long long start = 0ULL;
    for (unsigned int at = 0u; at < line; at += 1u)
    {
        const char *const newline = memor.chr(&(MemoriaCfg){.src = text + start, .val = '\n', .bytes = size - start});
        if ((newline == NULL) || (start >= size))
        {
            return size;
        }
        // a newline found lies in the text, at or past `start`
        start = (unsigned long long)(newline - text) + 1ULL;
    }
    unsigned long long end = start;
    end = (unsigned int)EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end,
                                   .size = size, .set = "\n\r");
    unsigned long long byte = 0ULL;
    unsigned int units = 0u;
    return start + EMBED_CALL(cli_symbols_size_internal.byte_at, CliSymbolsSizeCtx, .line = text + start,
                              .size = end - start, .col = col, .byte = &byte, .at = &units);
}

// the call that the cursor at byte `cursor` of line `line` is in, walked back over the leaves before it, each as its
// grammar names it. Its bracket is the first that opens at depth 0, with a name named a call right before it. The code
// counts the separators at that depth. 1, or 0 where it fails. It fails where a bracket opens at depth 0 with no call
// before it, a statement ends at depth 0, or the lines' reach comes first
EMBED_INLINE int cli_signature_call(const SymbolsSignatureCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = 0u;
    while ((leaf < read->count) && (read->leaf[leaf].from < args->cursor))
    {
        leaf += 1u;
    }
    unsigned int depth = 0u;
    args->call->active = 0u;
    while (leaf > 0u)
    {
        leaf -= 1u;
        if ((read->leaf[leaf].line + CLI_SYMBOLS_CALL_LINES) <= args->line)
        {
            return 0;
        }
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_CLOSE))
        {
            depth += 1u;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_OPEN) &&
                 (depth > 0u))
        {
            depth -= 1u;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_STATEMENT))
        {
            return 0;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_OPEN))
        {
            unsigned int name = leaf;
            while ((name > 0u) && ((read->leaf[name - 1u].is & CLI_LEAF_BLANK) != 0u))
            {
                name -= 1u;
            }
            if ((name == 0u) || !EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                            .leaf = name - 1u, .roles = CLI_LEAF_NAME | CLI_LEAF_CALL))
            {
                return 0;
            }
            args->call->name = name - 1u;
            args->call->open = leaf;
            return 1;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_SEPARATOR))
        {
            args->call->active += 1u;
        }
    }
    return 0;
}

// the argument of the leaves from `first` to before `end` put after the call's others, the blank and comment leaves at
// either end of it left off
EMBED_INLINE void cli_signature_argument_append(const SymbolsSignatureCtx *args)
{
    unsigned int first = args->first;
    unsigned int end = args->end;
    const unsigned long long passed = CLI_LEAF_BLANK | CLI_LEAF_COMMENT;
    while ((first < end) && ((args->read->leaf[first].is & passed) != 0u))
    {
        first += 1u;
    }
    while ((end > first) && ((args->read->leaf[end - 1u].is & passed) != 0u))
    {
        end -= 1u;
    }
    if (args->call->arguments < CLI_SYMBOLS_ARGUMENTS)
    {
        args->call->first[args->call->arguments] = first;
        args->call->end[args->call->arguments] = end;
        args->call->arguments += 1u;
    }
}

// the call's arguments from its bracket on, each the leaves between separators at its depth. That goes to the bracket
// that closes it or the last leaf of the cursor's line
EMBED_INLINE void cli_signature_arguments(const SymbolsSignatureCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int depth = 0u;
    unsigned int first = args->call->open + 1u;
    unsigned int leaf = args->call->open + 1u;
    args->call->arguments = 0u;
    for (; (leaf < read->count) && (read->leaf[leaf].line <= args->line); leaf += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_OPEN))
        {
            depth += 1u;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_CLOSE) &&
                 (depth == 0u))
        {
            break;
        }
        else if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                            .roles = CLI_LEAF_CLOSE))
        {
            depth -= 1u;
        }
        else if ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                             .leaf = leaf, .roles = CLI_LEAF_SEPARATOR))
        {
            EMBED_CALL(cli_signature_argument_append, SymbolsSignatureCtx, .read = read, .call = args->call,
                       .first = first, .end = leaf);
            first = leaf + 1u;
        }
    }
    EMBED_CALL(cli_signature_argument_append, SymbolsSignatureCtx, .read = read, .call = args->call, .first = first,
               .end = leaf);
}

// whether a stored file is one of the call's language, its cell copied into `scratch` where it is
EMBED_INLINE int signature_file_read(const SymbolsSignatureCtx *args)
{
    const CliTreeBranch *branch = args->branch;
    char *scratch = args->scratch;
    if (!branch->used)
    {
        return 0;
    }
    char path[PATH_MAX_LEN];
    EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = branch,
               .path_out = path);
    const int spoken =
        EMBED_CALL(cli_signature_language_is, SymbolsSignatureCtx, .signature_read = args->signature, .path = path);
    if (spoken)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = branch->cell, .dst = scratch, .bytes = branch->bytes});
    }
    return spoken;
}

// the type of the tree's first declaration of `name`, `length` bytes, in a file of the call's language, read off the
// leaves of its own line
EMBED_INLINE void cli_signature_tree_type(const SymbolsSignatureCtx *args)
{
    unsigned long long length = args->length;
    CliSymbolType *type = args->type;
    int seen = 0;
    char *const scratch = cli_branch_copy_alloc();
    unsigned int file = 0u;
    while (!seen && (scratch != NULL) && (file < s_cli_branch_count))
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        const int spoken = EMBED_CALL(signature_file_read, SymbolsSignatureCtx, .signature = args->signature,
                                      .branch = branch, .scratch = scratch);
        for (unsigned int each = 0u; !seen && spoken && (each < branch->count); each += 1u)
        {
            const CliDeclaration *const symbol =
                &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations, CliSymbolsTreeBranchScratchCfg,
                            .scratch_read = scratch)[each];
            seen = (symbol->length == length) &&
                   EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = scratch + symbol->name,
                              .other_pointer = args->name, .size = length);
            if (seen)
            {
                const char *const path =
                    EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_path, CliSymbolsTreeBranchScratchCfg,
                               .branch = branch, .scratch_read = scratch);
                const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
                memor.cpy(&(MemoriaCfg){.dst = args->signature->needle, .src = path, .bytes = (embed_word)size + 1u});
                args->signature->needle_line = symbol->line;
            }
        }
        file += 1u;
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
    char full[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->signature->root, .relative = args->signature->needle,
               .joined = full);
    unsigned long long size = 0ULL;
    const unsigned char *const bytes = seen ? EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                                         .size_pointer = &size, .owner = g_code_owner)
                                            : NULL;
    if (bytes == NULL)
    {
        return;
    }
    const char *const text = (const char *)bytes;
    unsigned long long start = 0ULL;
    for (unsigned int at = 0u; (at < args->signature->needle_line) && (start < size); at += 1u)
    {
        start = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = start, .size = size).next;
    }
    unsigned long long end = start;
    end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text, .at = end, .size = size,
                     .set = "\n");
    CliLeafRead read;
    if (EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = args->signature->needle,
                   .state = "root", .text = text + start, .size = end - start, .read = &read))
    {
        for (unsigned int leaf = 0u; leaf < read.count; leaf += 1u)
        {
            unsigned long long size_of = 0ULL;
            const char *const named = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                 .read_read = &read, .leaf = leaf, .length_pointer = &size_of);
            if (((read.leaf[leaf].is & CLI_LEAF_DECLARES) != 0u) && (size_of == length) &&
                EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = named, .other_pointer = args->name,
                           .size = length))
            {
                EMBED_CALL(cli_symbols_read_leaf_type_internal.type_get, CliSymbolsReadLeafTypeCtx, .read_read = &read,
                           .leaf = leaf, .type = type);
                break;
            }
        }
    }
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
    read.leaf = NULL;
    read.count = 0u;
    read.capacity = 0u;
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_code_owner);
}

// the type of the argument at `argument`: a literal's where every leaf of it is a number's or every one a string's. For
// one name, its declaration's: the last parameter or local of that name before the call among the passed leaves, else
// the tree's. None for any other
EMBED_INLINE void cli_signature_type(const SymbolsSignatureCtx *args)
{
    const CliLeafRead *read = args->read;
    CliSymbolCall *const call = &args->signature->call;
    CliSymbolType *const type = &call->type[args->argument];
    type->text[0] = '\0';
    type->is = 0ULL;
    const unsigned int first = call->first[args->argument];
    const unsigned int last = call->end[args->argument];
    unsigned long long is = CLI_LEAF_NUMBER | CLI_LEAF_STRING;
    for (unsigned int leaf = first; leaf < last; leaf += 1u)
    {
        is &= read->leaf[leaf].is;
    }
    if ((first < last) && ((is & (CLI_LEAF_NUMBER | CLI_LEAF_STRING)) != 0u))
    {
        memor.cpy(
            &(MemoriaCfg){.dst = type->text, .src = ((is & CLI_LEAF_NUMBER) != 0u) ? "number" : "string", .bytes = 7u});
        type->is = is & (CLI_LEAF_NUMBER | CLI_LEAF_STRING);
        return;
    }
    if (((last - first) != 1u) || ((read->leaf[first].is & CLI_LEAF_NAME) == 0u))
    {
        return;
    }
    unsigned long long length = 0ULL;
    const char *const name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                        .read_read = read, .leaf = first, .length_pointer = &length);
    for (unsigned int leaf = call->name; leaf > 0u; leaf -= 1u)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                            .read_read = read, .leaf = leaf - 1u, .length_pointer = &size);
        if (((read->leaf[leaf - 1u].is & (CLI_LEAF_PARAMETER | CLI_LEAF_LOCAL)) != 0u) && (size == length) &&
            EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text, .other_pointer = name, .size = length))
        {
            EMBED_CALL(cli_symbols_read_leaf_type_internal.type_get, CliSymbolsReadLeafTypeCtx, .read_read = read,
                       .leaf = leaf - 1u, .type = type);
            return;
        }
    }
    EMBED_CALL(cli_signature_tree_type, SymbolsSignatureCtx, .signature = args->signature, .name = name,
               .length = length, .type = type);
}

// the heads of every declaration of the call's name, `length` bytes, in the tree's files of the call's language,
// CLI_SYMBOLS_HEADS at max. The code matches each against the call's arguments, and puts the places of those read in
// order of fit. Those whose count fits come first, then those with fewer arguments that differ
EMBED_INLINE void cli_signature_heads(const SymbolsSignatureCtx *args)
{
    const char *name = args->name;
    unsigned long long length = args->length;
    args->signature->heads = 0u;
    char *const scratch = cli_branch_copy_alloc();
    for (unsigned int file = 0u; (scratch != NULL) && (file < s_cli_branch_count); file += 1u)
    {
        CliTreeBranch read;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &read);
        const CliTreeBranch *const branch = &read;
        const int spoken = EMBED_CALL(signature_file_read, SymbolsSignatureCtx, .signature = args->signature,
                                      .branch = branch, .scratch = scratch);
        for (unsigned int each = 0u; spoken && (each < branch->count); each += 1u)
        {
            const CliDeclaration *const symbol =
                &EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations, CliSymbolsTreeBranchScratchCfg,
                            .scratch_read = scratch)[each];
            if ((args->signature->heads < CLI_SYMBOLS_HEADS) && (symbol->length == length) &&
                EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = scratch + symbol->name, .other_pointer = name,
                           .size = length))
            {
                CliSymbolHead *const head = &args->signature->head[args->signature->heads];
                const char *const path =
                    EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_path, CliSymbolsTreeBranchScratchCfg,
                               .branch = branch, .scratch_read = scratch);
                const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = POOL_BYTES});
                memor.cpy(&(MemoriaCfg){.dst = head->path, .src = path, .bytes = (embed_word)size + 1u});
                head->line = symbol->line;
                args->signature->heads += 1u;
            }
        }
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
    const CliSymbolCall *const call = &args->signature->call;
    unsigned int supplied = 0u;
    for (unsigned int argument = 0u; argument < call->arguments; argument += 1u)
    {
        supplied += (call->end[argument] > call->first[argument]) ? 1u : 0u;
    }
    args->signature->ordered = 0u;
    for (unsigned int at = 0u; at < args->signature->heads; at += 1u)
    {
        CliSymbolHead *const head = &args->signature->head[at];
        if (!EMBED_CALL(cli_symbols_languages_internal.head_read, CliSymbolsLanguagesCtx, .root = args->signature->root,
                        .name = name, .length = length, .head = head))
        {
            continue;
        }
        head->differing = 0u;
        for (unsigned int argument = 0u; (argument < call->arguments) && (argument < head->params); argument += 1u)
        {
            if (EMBED_CALL(cli_symbols_argument_internal.type_fits, CliSymbolsArgumentCtx,
                           .argument = &call->type[argument], .parameter = &head->type[argument]) == 0)
            {
                head->differs[head->differing] = argument;
                head->differing += 1u;
            }
        }
        const int reached = (call->active < head->params) || ((head->params == 0u) && (call->active == 0u));
        head->counts = head->variadic || ((supplied <= head->params) && reached);
        // its place put among those of the heads read before it, after each that fits as well or better
        unsigned int place = args->signature->ordered;
        while (place > 0u)
        {
            const CliSymbolHead *const before = &args->signature->head[args->signature->order[place - 1u]];
            const int better = (head->counts && !before->counts) ||
                               ((head->counts == before->counts) && (head->differing < before->differing));
            if (!better)
            {
                break;
            }
            args->signature->order[place] = args->signature->order[place - 1u];
            place -= 1u;
        }
        args->signature->order[place] = at;
        args->signature->ordered += 1u;
    }
}

// the first declaration that the call can be of, written into `store` as a panel, with the call's parameter and those
// that the arguments differ from. The code cuts the parameters to the store's. 1, or 0 where the code knows no
// declaration
EMBED_INLINE int cli_signature_store_written(const SymbolsSignatureCtx *args)
{
    if (args->signature_read->ordered == 0u)
    {
        return 0;
    }
    const CliSymbolHead *const head = &args->signature_read->head[args->signature_read->order[0]];
    SignatureStore *const store = args->store;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = head->label, .cap = sizeof(head->label)});
    const unsigned long long retained = (length < SIGNATURE_LABEL) ? length : SIGNATURE_LABEL - 1ULL;
    const unsigned int params = (head->params <= SIGNATURE_PARAMETERS) ? head->params : SIGNATURE_PARAMETERS;
    const unsigned int differing = (head->differing <= SIGNATURE_PARAMETERS) ? head->differing : SIGNATURE_PARAMETERS;
    SignaturePanel *const panel = &store->panel;
    memor.set(&(MemoriaCfg){.dst = panel, .val = 0, .bytes = sizeof(*panel)});
    if (retained != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = store->label, .src = head->label, .bytes = retained});
    }
    store->label[retained] = '\0';
    store->doc[0] = '\0';
    panel->label = store->label;
    panel->length = retained;
    panel->doc = store->doc;
    panel->parameter = store->parameter;
    panel->parameters = params;
    for (unsigned int param = 0u; param < params; param += 1u)
    {
        store->parameter[param] = (SignatureParameter){head->span[param][0], head->span[param][1]};
    }
    panel->differs = store->differs;
    panel->differing = differing;
    for (unsigned int differs = 0u; differs < differing; differs += 1u)
    {
        store->differs[differs] = head->differs[differs];
    }
    const unsigned int active = args->signature_read->call.active;
    // a parameter's place is far inside what an int represents
    panel->active = (active < params) ? (int)active : -1;
    return 1;
}

static int cli_symbols_signature_read_run(const SymbolsPathTextSizeOutCfg *args)
{
    const char *path = args->path;
    CliSymbolSignature *const signature =
        g_platform_guard->temporary_buf_alloc(sizeof(CliSymbolSignature), g_code_owner);
    if (signature == NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-signature.not-enough-memory-signature"));
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = signature->root, .src = s_cli_tree_root, .bytes = PATH_MAX_LEN});
    signature->language[0] = '\0';
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path,
                     .id_out = signature->language);
    CliLeafRead read;
    const int saved = EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = path,
                                 .state = args->state, .text = args->text, .size = args->size, .read = &read);
    CliSymbolCall *const call = &signature->call;
    int written = 0;
    const int called =
        saved && EMBED_CALL(cli_signature_call, SymbolsSignatureCtx, .read = &read,
                            .cursor = EMBED_CALL(cli_signature_cursor, SymbolsSignatureCtx, .text = args->text,
                                                 .size = args->size, .line = args->line, .col = args->col),
                            .line = args->line, .call = call);
    if (called)
    {
        EMBED_CALL(cli_signature_arguments, SymbolsSignatureCtx, .read = &read, .line = args->line, .call = call);
        for (unsigned int argument = 0u; argument < call->arguments; argument += 1u)
        {
            EMBED_CALL(cli_signature_type, SymbolsSignatureCtx, .read = &read, .signature = signature,
                       .argument = argument);
        }
        unsigned long long length = 0ULL;
        const char *const name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                            .read_read = &read, .leaf = call->name, .length_pointer = &length);
        EMBED_CALL(cli_signature_heads, SymbolsSignatureCtx, .signature = signature, .name = name, .length = length);
        written = EMBED_CALL(cli_signature_store_written, SymbolsSignatureCtx, .signature_read = signature,
                             .store = args->store);
    }
    const int refused = read.refused;
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
    read.leaf = NULL;
    read.count = 0u;
    read.capacity = 0u;
    g_platform_guard->buf_release(signature, g_code_owner);
    if (refused)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-signature.not-enough-memory-syntax"));
    }
    return written;
}

// One call of symbols_signature_read as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathTextSizeOutCfg *args;
    int result;
} CliTreeJobSymbolsSignatureRead;

// the job of symbols_signature_read, run by the thread that holds the claim of the tree
static void cli_symbols_signature_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsSignatureRead *const call = (CliTreeJobSymbolsSignatureRead *)context;
    call->result = cli_symbols_signature_read_run(call->args);
}

int symbols_signature_read(const SymbolsPathTextSizeOutCfg *args)
{
    CliTreeJobSymbolsSignatureRead call = {args, 0};
    cli_tree_run(cli_symbols_signature_read_job, &call);
    return call.result;
}

// The call hierarchy read off the tree's leaves, by the roles that their grammar names. A function is
// a region that a bracket opens at no depth, where its grammar names the bracket a region's opening. Its head, the
// statement before it, holds the leaf that declares a function. A call is a leaf that its grammar names a call. This
// file finds a function's callers from its name's usages (symbols.c), each grouped under the function of its
// file that it is in. It finds its callees from the calls in its body, each grouped under its definition in effect

// One function of a file's leaves: its head's first leaf, and the bracket that opens its region. Also the leaf after
// the one that closes it, and the leaf that declares its name
typedef struct
{
    unsigned int head;
    unsigned int open;
    unsigned int end;
    unsigned int name;
} CliCallsFunction;
// A file read for its calls: its text, `open_text`'s or the disk's mapped, and its size and which. Also its leaves, and
// its functions in a line, how many
typedef struct
{
    char *text;
    unsigned long long size;
    int mapped;
    CliLeafRead read;
    int leaved;
    PlatformText functions;
    unsigned int count;
} CliCallsFile;
// The found calls: each one, and its paths with a zero after each. Also the file that the code reads the usages in
typedef struct
{
    PlatformText found;
    PlatformText paths;
    unsigned int count;
} CliCallsFound;
// the max bytes the regions, the calls and the usages each grow to
#define CLI_CALLS_CAPACITY (4ULL << 20u)

// One found call: the file and line of its definition in effect, or of the function that it is in, a place among the
// paths. Also its name's span, and where the call is
typedef struct
{
    unsigned long long path;
    unsigned int line;
    unsigned int from;
    unsigned int to;
    SymbolPosition site;
} CliCallFound;

typedef struct
{
    const CliLeafRead *read;
    unsigned int leaf;
    const CliCallsFile *file;
    unsigned int at;
    CliCallsFile *file_out;
    const char *path;
    OpenText open_text;
    void *open_text_context;
    unsigned int line;
    int body;
    CliCallsFunction one;
    const SymbolPosition *sites;
    unsigned int count;
    CallReached each;
    void *context;
    const CliCallsFound *calls_read;
    CliCallsFound *calls;
    unsigned int from;
    unsigned int to;
    SymbolPosition site;
    unsigned int col;
    const CliCallsFound *usages;
    unsigned int first;
    unsigned int end;
} SymbolsCallsCtx;
// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
EMBED_INLINE unsigned int calls_col(const SymbolsCallsCtx *args)
{
    unsigned long long start = args->read->leaf[args->leaf].from;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->read->text, .at = start,
                       .set = "\n");
    // a line's units are below 2^32
    return (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->read->text + start,
                                    .size = args->read->leaf[args->leaf].from - start);
}

// whether the leaf `leaf` of `read` is a call: a name its grammar names a call
EMBED_INLINE int calls_is_call(const SymbolsCallsCtx *args)
{
    const CliLeafRead *read = args->read;
    unsigned int leaf = args->leaf;
    return EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                      .roles = CLI_LEAF_NAME | CLI_LEAF_CALL);
}

// the function at `at` of the file's
EMBED_INLINE CliCallsFunction calls_function_at(const SymbolsCallsCtx *args)
{
    CliCallsFunction one;
    memor.cpy(&(MemoriaCfg){
        .dst = &one, .src = args->file->functions.cell + ((embed_word)args->at * sizeof(one)), .bytes = sizeof(one)});
    return one;
}

// the functions of the file's leaves, read. Each is a region that its grammar's opening bracket opens at no depth,
// whose head holds the leaf that declares a function. Its head goes after the last statement's end, or region at no
// depth, or the last directive's line
EMBED_INLINE void calls_functions_read(const SymbolsCallsCtx *args)
{
    const CliLeafRead *const read = &args->file_out->read;
    unsigned int depth = 0u;
    unsigned int statement = 0u;
    unsigned int open = 0u;
    unsigned int directive_line = SLICE_NOWHERE;
    for (unsigned int leaf = 0u; leaf < read->count; leaf += 1u)
    {
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_OPEN))
        {
            open = (depth == 0u) ? leaf : open;
            depth += 1u;
            continue;
        }
        if (EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read, .leaf = leaf,
                       .roles = CLI_LEAF_REGION | CLI_LEAF_CLOSE) &&
            (depth > 0u))
        {
            depth -= 1u;
            if (depth > 0u)
            {
                continue;
            }
            unsigned int name = JSON_NONE;
            unsigned int head = statement;
            while ((name == JSON_NONE) && (head < open))
            {
                name = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = head, .roles = CLI_LEAF_DECLARES | CLI_LEAF_FUNCTION)
                           ? head
                           : JSON_NONE;
                head += 1u;
            }
            const CliCallsFunction one = {statement, open, leaf + 1u, name};
            if (name != JSON_NONE)
            {
                mmgr_line_put_n(&args->file_out->functions.line, (const char *)&one, sizeof(one));
                args->file_out->count += 1u;
            }
            statement = leaf + 1u;
            continue;
        }
        directive_line = ((read->leaf[leaf].is & CLI_LEAF_DIRECTIVE) != 0u) ? read->leaf[leaf].line : directive_line;
        if ((depth == 0u) && ((read->leaf[leaf].line == directive_line) ||
                              EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                         .leaf = leaf, .roles = CLI_LEAF_STATEMENT)))
        {
            statement = leaf + 1u;
        }
    }
}

// the tree's file at `path` read: its text, `open_text`'s else the disk's, its leaves and its functions. 1, 0 where it
// has no text or its language is not one that this file reads, or -1 where the cells cannot meet it
static int calls_file_read(const SymbolsCallsCtx *args)
{
    CliCallsFile *file = args->file_out;
    const char *path = args->path;
    *file = (CliCallsFile){NULL, 0ULL, 0, {NULL, NULL, 0u, 0u, 0u, NULL, 0, NULL, NULL}, 0, {NULL}, 0u};
    char *const supplied = (args->open_text != NULL)
                               ? EMBED_CALL(args->open_text, OpenTextCfg, .context = args->open_text_context,
                                            .path = path, .size = &file->size)
                               : NULL;
    file->mapped = supplied == NULL;
    file->text = supplied;
    if (supplied == NULL)
    {
        char full[PATH_MAX_LEN];
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_cli_tree_root, .relative = path, .joined = full);
        // the code reads a mapped text and never writes it
        file->text = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = full,
                                        .size_pointer = &file->size, .owner = g_code_owner);
    }
    if (file->text == NULL)
    {
        return 0;
    }
    file->leaved = EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = path, .state = "root",
                              .text = file->text, .size = file->size, .read = &file->read);
    if (!file->leaved)
    {
        return 0;
    }
    platform_text_begun(&file->functions, CLI_CALLS_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    if (file->functions.cell == NULL)
    {
        return -1;
    }
    EMBED_CALL(calls_functions_read, SymbolsCallsCtx, .file_out = file);
    return mmgr_line_ok(&file->functions.line) ? 1 : -1;
}

// the place among the file's functions of the one whose name is on `line`, else where `body` is 1 whose head or
// body does: JSON_NONE where none does
EMBED_INLINE unsigned int calls_function_on(const SymbolsCallsCtx *args)
{
    for (unsigned int at = 0u; at < args->file->count; at += 1u)
    {
        const CliCallsFunction one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = args->file, .at = at);
        if (args->file->read.leaf[one.name].line == args->line)
        {
            return at;
        }
    }
    for (unsigned int at = 0u; args->body && (at < args->file->count); at += 1u)
    {
        const CliCallsFunction one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = args->file, .at = at);
        if ((args->file->read.leaf[one.head].line <= args->line) &&
            (args->file->read.leaf[one.end - 1u].line >= args->line))
        {
            return at;
        }
    }
    return JSON_NONE;
}

// the function `one` of the file at `path` passed to `each` with the calls `sites`, `count` of them
EMBED_INLINE void calls_dispatch(const SymbolsCallsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const name =
        EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx, .read_read = &args->file->read,
                   .leaf = args->one.name, .length_pointer = &length);
    const unsigned int from = EMBED_CALL(calls_col, SymbolsCallsCtx, .read = &args->file->read, .leaf = args->one.name);
    const unsigned int width =
        (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = name, .size = length);
    EMBED_CALL(args->each, CallReachedCfg, .context = args->context, .path = args->path,
               .line = args->file->read.leaf[args->one.name].line, .from = from, .to = from + width, .name = name,
               .length = length, .sites = args->sites, .count = args->count);
}

// the file's cells given back: its functions, its leaves where it read them and its text, mapped or
// read
EMBED_INLINE void calls_file_released(const SymbolsCallsCtx *args)
{
    platform_text_ended(&args->file_out->functions);
    if (args->file_out->leaved)
    {
        g_platform_guard->buf_release(args->file_out->read.leaf, g_leaves_owner);
        args->file_out->read.leaf = NULL;
        args->file_out->read.count = 0u;
        args->file_out->read.capacity = 0u;
    }
    if (args->file_out->mapped && (args->file_out->text != NULL))
    {
        g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)args->file_out->text), g_code_owner);
    }
    else
    {
        g_platform_guard->buf_release(args->file_out->text, g_code_owner);
    }
}

static int cli_symbols_function_at_run(const SymbolsPathContextLineCfg *args)
{
    CliCallsFile file;
    int found = EMBED_CALL(calls_file_read, SymbolsCallsCtx, .file_out = &file, .path = args->path,
                           .open_text = args->open_text, .open_text_context = args->open_text_context);
    const unsigned int at =
        (found == 1) ? EMBED_CALL(calls_function_on, SymbolsCallsCtx, .file = &file, .line = args->line, .body = 1)
                     : JSON_NONE;
    found = ((found == 1) && (at == JSON_NONE)) ? 0 : found;
    if (found == 1)
    {
        EMBED_CALL(calls_dispatch, SymbolsCallsCtx, .file = &file, .path = args->path,
                   .one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = &file, .at = at), .sites = NULL,
                   .count = 0u, .each = args->each, .context = args->context);
    }
    if (found < 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-calls.not-enough-memory-functions"));
    }
    EMBED_CALL(calls_file_released, SymbolsCallsCtx, .file_out = &file);
    return found;
}

// One call of symbols_function_at as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathContextLineCfg *args;
    int result;
} CliTreeJobSymbolsFunctionAt;

// the job of symbols_function_at, run by the thread that holds the claim of the tree
static void cli_symbols_function_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsFunctionAt *const call = (CliTreeJobSymbolsFunctionAt *)context;
    call->result = cli_symbols_function_at_run(call->args);
}

int symbols_function_at(const SymbolsPathContextLineCfg *args)
{
    CliTreeJobSymbolsFunctionAt call = {args, 0};
    cli_tree_run(cli_symbols_function_at_job, &call);
    return call.result;
}

// the call at `at` of those found
EMBED_INLINE CliCallFound calls_found_at(const SymbolsCallsCtx *args)
{
    CliCallFound one;
    memor.cpy(&(MemoriaCfg){
        .dst = &one, .src = args->calls_read->found.cell + ((embed_word)args->at * sizeof(one)), .bytes = sizeof(one)});
    return one;
}

// a call put after the found ones: the file and span that key its group, and where it is
EMBED_INLINE void calls_found_append(const SymbolsCallsCtx *args)
{
    const CliCallFound one = {platform_text_size(&args->calls->paths), args->line, args->from, args->to, args->site};
    mmgr_line_put(&args->calls->paths.line, args->path);
    mmgr_line_ch(&args->calls->paths.line, '\0');
    mmgr_line_put_n(&args->calls->found.line, (const char *)&one, sizeof(one));
    args->calls->count += 1u;
}

// a usage of the function's name put among those found as its path, its line and its span
static void calls_usage_append(const UsageCfg *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int from = args->from;
    unsigned int to = args->to;
    EMBED_CALL(calls_found_append, SymbolsCallsCtx, .calls = (CliCallsFound *)args->context, .path = path, .line = line,
               .from = from, .to = to, .site = (SymbolPosition){line, from});
}

// the calls found begun, 1, or 0 where the cells cannot meet them; and given back
EMBED_INLINE int calls_found_begin(const SymbolsCallsCtx *args)
{
    CliCallsFound *calls = args->calls;
    platform_text_begun(&calls->found, CLI_CALLS_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    platform_text_begun(&calls->paths, CLI_CALLS_CAPACITY, platform_place_g_code_owner, PLATFORM_TIER_TEMPORARY);
    calls->count = 0u;
    return (calls->found.cell != NULL) && (calls->paths.cell != NULL);
}

// the leaf of `file` at `line`, `col` in UTF-16 units, `file->read.count` where none starts there
EMBED_INLINE unsigned int calls_leaf_at(const SymbolsCallsCtx *args)
{
    for (unsigned int leaf = 0u; leaf < args->file->read.count; leaf += 1u)
    {
        if ((args->file->read.leaf[leaf].line == args->line) &&
            (EMBED_CALL(calls_col, SymbolsCallsCtx, .read = &args->file->read, .leaf = leaf) == args->col))
        {
            return leaf;
        }
    }
    return args->file->read.count;
}

// the usages of one file among those found from `first` to before `end`. Each is a call grouped under the function that
// it is in. Each function goes to `each` with its calls' places
EMBED_INLINE int calls_callers_get(const SymbolsCallsCtx *args)
{
    const char *const path =
        args->usages->paths.cell +
        EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = args->usages, .at = args->first).path;
    CliCallsFile file;
    const int read = EMBED_CALL(calls_file_read, SymbolsCallsCtx, .file_out = &file, .path = path,
                                .open_text = args->open_text, .open_text_context = args->open_text_context);
    SymbolPosition sites[CLI_SYMBOLS_PARAMS];
    unsigned int count = 0u;
    unsigned int current = JSON_NONE;
    for (unsigned int at = args->first; (read == 1) && (at <= args->end); at += 1u)
    {
        unsigned int function = JSON_NONE;
        SymbolPosition site = {0u, 0u};
        if (at < args->end)
        {
            site = EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = args->usages, .at = at).site;
            const unsigned int leaf =
                EMBED_CALL(calls_leaf_at, SymbolsCallsCtx, .file = &file, .line = site.line, .col = site.col);
            function = ((leaf < file.read.count) &&
                        EMBED_CALL(calls_is_call, SymbolsCallsCtx, .read = &file.read, .leaf = leaf))
                           ? EMBED_CALL(calls_function_on, SymbolsCallsCtx, .file = &file, .line = site.line, .body = 1)
                           : JSON_NONE;
            if (function == JSON_NONE)
            {
                continue;
            }
        }
        if ((current != JSON_NONE) && ((function != current) || (count == CLI_SYMBOLS_PARAMS)))
        {
            EMBED_CALL(calls_dispatch, SymbolsCallsCtx, .file = &file, .path = path,
                       .one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = &file, .at = current),
                       .sites = sites, .count = count, .each = args->each, .context = args->context);
            count = 0u;
        }
        current = function;
        if (at < args->end)
        {
            sites[count] = site;
            count += 1u;
        }
    }
    EMBED_CALL(calls_file_released, SymbolsCallsCtx, .file_out = &file);
    return read >= 0;
}

static int cli_symbols_callers_run(const SymbolsPathContextLineCfg *args)
{
    CliCallsFile file;
    int found = EMBED_CALL(calls_file_read, SymbolsCallsCtx, .file_out = &file, .path = args->path,
                           .open_text = args->open_text, .open_text_context = args->open_text_context);
    const unsigned int at =
        (found == 1) ? EMBED_CALL(calls_function_on, SymbolsCallsCtx, .file = &file, .line = args->line, .body = 0)
                     : JSON_NONE;
    found = ((found == 1) && (at == JSON_NONE)) ? 0 : found;
    CliCallsFound usages;
    if ((found == 1) && !EMBED_CALL(calls_found_begin, SymbolsCallsCtx, .calls = &usages))
    {
        found = -1;
    }
    if (found == 1)
    {
        const CliCallsFunction one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = &file, .at = at);
        const unsigned int name_line = file.read.leaf[one.name].line;
        const unsigned int name_col = EMBED_CALL(calls_col, SymbolsCallsCtx, .read = &file.read, .leaf = one.name);
        found = (EMBED_CALL(symbols_path_context.usages, SymbolsPathContextCfg, .path = args->path, .line = name_line,
                            .col = name_col, .across = 1, .open_text = args->open_text,
                            .open_text_context = args->open_text_context, .each_usage = calls_usage_append,
                            .context = &usages, .err_msg = args->err_msg) < 0)
                    ? -1
                    : 1;
        // the usages of each file are together, in the order of their lines
        unsigned int first = 0u;
        for (unsigned int next = 1u; (found == 1) && mmgr_line_ok(&usages.found.line) && (next <= usages.count);
             next += 1u)
        {
            const int same =
                (next < usages.count) &&
                cellul.eq(&(CatenaFinitaCfg){
                    .src = usages.paths.cell +
                           EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = &usages, .at = next).path,
                    .other = usages.paths.cell +
                             EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = &usages, .at = first).path,
                    .cap = POOL_BYTES});
            if (!same)
            {
                found = EMBED_CALL(calls_callers_get, SymbolsCallsCtx, .usages = &usages, .first = first, .end = next,
                                   .open_text = args->open_text, .open_text_context = args->open_text_context,
                                   .each = args->each, .context = args->context)
                            ? 1
                            : -1;
                first = next;
            }
        }
        platform_text_ended(&usages.found);
        platform_text_ended(&usages.paths);
    }
    if (found < 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-calls.not-enough-memory-callers"));
    }
    EMBED_CALL(calls_file_released, SymbolsCallsCtx, .file_out = &file);
    return found;
}

// One call of symbols_callers as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathContextLineCfg *args;
    int result;
} CliTreeJobSymbolsCallers;

// the job of symbols_callers, run by the thread that holds the claim of the tree
static void cli_symbols_callers_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsCallers *const call = (CliTreeJobSymbolsCallers *)context;
    call->result = cli_symbols_callers_run(call->args);
}

int symbols_callers(const SymbolsPathContextLineCfg *args)
{
    CliTreeJobSymbolsCallers call = {args, 0};
    cli_tree_run(cli_symbols_callers_job, &call);
    return call.result;
}

// The definition of a call found as Go to Definition finds it: the calls found, and where the call is
typedef struct
{
    CliCallsFound *calls;
    SymbolPosition site;
} CliCallsDefined;

// a call's definition in effect put among the calls found, keyed by its file and line
static void calls_defined_append(const UsageCfg *args)
{
    const char *path = args->path;
    unsigned int line = args->line;
    unsigned int from = args->from;
    unsigned int to = args->to;
    const CliCallsDefined *const defined = (const CliCallsDefined *)args->context;
    EMBED_CALL(calls_found_append, SymbolsCallsCtx, .calls = defined->calls, .path = path, .line = line, .from = from,
               .to = to, .site = defined->site);
}

// the calls found passed to `each` grouped by their definitions, each definition once with its calls' places, in the
// order each was first called
EMBED_INLINE void calls_callees_dispatch(const SymbolsCallsCtx *args)
{
    for (unsigned int at = 0u; at < args->calls_read->count; at += 1u)
    {
        const CliCallFound one = EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = args->calls_read, .at = at);
        const char *const path = args->calls_read->paths.cell + one.path;
        int earlier = 0;
        SymbolPosition sites[CLI_SYMBOLS_PARAMS];
        unsigned int count = 0u;
        for (unsigned int other = 0u; other < args->calls_read->count; other += 1u)
        {
            const CliCallFound same =
                EMBED_CALL(calls_found_at, SymbolsCallsCtx, .calls_read = args->calls_read, .at = other);
            const int matches = (same.line == one.line) &&
                                cellul.eq(&(CatenaFinitaCfg){
                                    .src = args->calls_read->paths.cell + same.path, .other = path, .cap = POOL_BYTES});
            earlier |= matches && (other < at);
            if (matches && (count < CLI_SYMBOLS_PARAMS))
            {
                sites[count] = same.site;
                count += 1u;
            }
        }
        if (!earlier)
        {
            unsigned long long length = 0ULL;
            const unsigned int leaf = EMBED_CALL(calls_leaf_at, SymbolsCallsCtx, .file = args->file,
                                                 .line = one.site.line, .col = one.site.col);
            const char *const name =
                (leaf < args->file->read.count)
                    ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                 .read_read = &args->file->read, .leaf = leaf, .length_pointer = &length)
                    : "";
            EMBED_CALL(args->each, CallReachedCfg, .context = args->context, .path = path, .line = one.line,
                       .from = one.from, .to = one.to, .name = name, .length = length, .sites = sites, .count = count);
        }
    }
}

static int cli_symbols_callees_run(const SymbolsPathContextLineCfg *args)
{
    CliCallsFile file;
    int found = EMBED_CALL(calls_file_read, SymbolsCallsCtx, .file_out = &file, .path = args->path,
                           .open_text = args->open_text, .open_text_context = args->open_text_context);
    const unsigned int at =
        (found == 1) ? EMBED_CALL(calls_function_on, SymbolsCallsCtx, .file = &file, .line = args->line, .body = 0)
                     : JSON_NONE;
    found = ((found == 1) && (at == JSON_NONE)) ? 0 : found;
    CliCallsFound calls;
    if ((found == 1) && !EMBED_CALL(calls_found_begin, SymbolsCallsCtx, .calls = &calls))
    {
        found = -1;
    }
    if (found == 1)
    {
        const CliCallsFunction one = EMBED_CALL(calls_function_at, SymbolsCallsCtx, .file = &file, .at = at);
        for (unsigned int leaf = one.open; (found == 1) && (leaf < one.end); leaf += 1u)
        {
            if (!EMBED_CALL(calls_is_call, SymbolsCallsCtx, .read = &file.read, .leaf = leaf))
            {
                continue;
            }
            CliCallsDefined defined = {
                &calls,
                {file.read.leaf[leaf].line, EMBED_CALL(calls_col, SymbolsCallsCtx, .read = &file.read, .leaf = leaf)}};
            found = (EMBED_CALL(symbols_path_context.definition, SymbolsPathContextCfg, .path = args->path,
                                .line = defined.site.line, .col = defined.site.col, .open_text = args->open_text,
                                .open_text_context = args->open_text_context, .each_usage = calls_defined_append,
                                .context = &defined, .err_msg = args->err_msg) < 0)
                        ? -1
                        : 1;
        }
        if ((found == 1) && mmgr_line_ok(&calls.found.line) && mmgr_line_ok(&calls.paths.line))
        {
            EMBED_CALL(calls_callees_dispatch, SymbolsCallsCtx, .calls_read = &calls, .file = &file, .each = args->each,
                       .context = args->context);
        }
        platform_text_ended(&calls.found);
        platform_text_ended(&calls.paths);
    }
    if (found < 0)
    {
        mmgr_line_put(args->err_msg, command_line_message("symbols-calls.not-enough-memory-callees"));
    }
    EMBED_CALL(calls_file_released, SymbolsCallsCtx, .file_out = &file);
    return found;
}

// One call of symbols_callees as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathContextLineCfg *args;
    int result;
} CliTreeJobSymbolsCallees;

// the job of symbols_callees, run by the thread that holds the claim of the tree
static void cli_symbols_callees_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsCallees *const call = (CliTreeJobSymbolsCallees *)context;
    call->result = cli_symbols_callees_run(call->args);
}

int symbols_callees(const SymbolsPathContextLineCfg *args)
{
    CliTreeJobSymbolsCallees call = {args, 0};
    cli_tree_run(cli_symbols_callees_job, &call);
    return call.result;
}

// The names of the parameters that a call's arguments go to, read off the tree by the roles that its
// grammar names. A call is a leaf named a call, with its arguments in the bracket that opens past it.
//
// The names of the calls on the lines asked for go into one table, sorted once. One pass over the tree's stored
// declarations finds those of each name in files of the text's language, as the signature finds them
// (symbols.c). The code reads each declaration's head (symbols_heads.c). A name whose declarations name
// their parameters alike gets their head. A name whose declarations differ gets none.
//
// Each argument is the leaves between separators at the bracket's depth. It gets the name of the parameter at its
// place, where that parameter has a name, and the argument is not that name alone

// the place of no head among the heads
#define CLI_HINTS_NO_HEAD 0xffffffffu

// One name that a call on the lines names: its text among the leaves' text, and its bytes. Then its declarations in
// files of the text's language, each the file's place among the branches and its line, CLI_SYMBOLS_HEADS at max. Last,
// the place of its head among the heads, CLI_HINTS_NO_HEAD where it has none
typedef struct
{
    const char *name;
    unsigned long long length;
    unsigned int declared;
    unsigned int file[CLI_SYMBOLS_HEADS];
    unsigned int line[CLI_SYMBOLS_HEADS];
    unsigned int head;
} HintsName;

typedef struct
{
    const CliLeafRead *read;
    unsigned int leaf;
    unsigned int open;
    const CliSymbolHead *head;
    Hinted each;
    void *context;
    HintsName *names;
    unsigned int count;
    const char *name;
    unsigned long long length;
    unsigned long long *length_out;
    unsigned int param;
    CliSymbolHead *heads;
    const char *root;
    const char *language;
    unsigned long long from;
    unsigned long long to;
} SymbolsHintsCtx;
// the column of the leaf `leaf` of `read` on its line, in UTF-16 units
EMBED_INLINE unsigned int hints_col(const SymbolsHintsCtx *args)
{
    unsigned long long start = args->read->leaf[args->leaf].from;
    start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->read->text, .at = start,
                       .set = "\n");
    // a line's units are below 2^32
    return (unsigned int)EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->read->text + start,
                                    .size = args->read->leaf[args->leaf].from - start);
}

// the leaf past the blanks from `leaf` of `read` on, `read->count` where none is
EMBED_INLINE unsigned int hints_next(const SymbolsHintsCtx *args)
{
    unsigned int leaf = args->leaf;
    while ((leaf < args->read->count) && ((args->read->leaf[leaf].is & (CLI_LEAF_BLANK | CLI_LEAF_COMMENT)) != 0u))
    {
        leaf += 1u;
    }
    return leaf;
}

// each argument of the call whose opening bracket is the leaf `open` of `read`, given the name of its parameter in
// `head`. Its first leaf past the blanks goes to `each` with the name, where the parameter has one and the argument is
// not that name alone
EMBED_INLINE void hints_arguments(const SymbolsHintsCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned long long label_size = cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = POOL_BYTES});
    unsigned int depth = 0u;
    unsigned int argument = 0u;
    unsigned int first = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = args->open + 1u);
    for (unsigned int leaf = args->open + 1u; leaf < read->count; leaf += 1u)
    {
        const int opens = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                     .leaf = leaf, .roles = CLI_LEAF_OPEN);
        const int closes = EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                      .leaf = leaf, .roles = CLI_LEAF_CLOSE);
        if (opens || (closes && (depth > 0u)))
        {
            depth = opens ? (depth + 1u) : (depth - 1u);
            continue;
        }
        const int ends =
            closes || ((depth == 0u) && EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx,
                                                   .read_read = read, .leaf = leaf, .roles = CLI_LEAF_SEPARATOR));
        if (!ends)
        {
            continue;
        }
        const unsigned long long name_from =
            EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label, .size = label_size,
                       .col = args->head->named[argument][0]);
        const unsigned long long name_to = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                                      .size = label_size, .col = args->head->named[argument][1]);
        const unsigned int last = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = first + 1u);
        unsigned long long length = 0ULL;
        const char *const text = (first < leaf)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = read, .leaf = first, .length_pointer = &length)
                                     : "";
        const int alone = (last >= leaf) && (length == (name_to - name_from)) &&
                          EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = text,
                                     .other_pointer = args->head->label + name_from, .size = length);
        if ((argument < args->head->params) && (first < leaf) && (name_to > name_from) && !alone)
        {
            EMBED_CALL(args->each, HintedCfg, .context = args->context, .line = read->leaf[first].line,
                       .col = EMBED_CALL(hints_col, SymbolsHintsCtx, .read = read, .leaf = first),
                       .name = args->head->label + name_from, .length = name_to - name_from);
        }
        if (closes)
        {
            return;
        }
        argument += 1u;
        first = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = leaf + 1u);
    }
}

// the bracket that opens the call whose name is the leaf `leaf` of `read`. It is `read->count` where the leaf is not a
// call's name on the lines from `from` to `to`, or no bracket opens past it
EMBED_INLINE unsigned int hints_call_open(const SymbolsHintsCtx *args)
{
    const CliLeafRead *read = args->read;
    const unsigned int open = EMBED_CALL(hints_next, SymbolsHintsCtx, .read = read, .leaf = args->leaf + 1u);
    const int called = (read->leaf[args->leaf].line >= args->from) && (read->leaf[args->leaf].line <= args->to) &&
                       EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = args->leaf, .roles = CLI_LEAF_NAME | CLI_LEAF_CALL) &&
                       (open < read->count) &&
                       EMBED_CALL(cli_symbols_read_internal.leaf_has, CliSymbolsReadCtx, .read_read = read,
                                  .leaf = open, .roles = CLI_LEAF_OPEN);
    return called ? open : read->count;
}

// two names in order: the shorter first, then by their bytes
static int hints_name_order(const void *one, const void *other)
{
    const HintsName *const left = one;
    const HintsName *const right = other;
    if (left->length != right->length)
    {
        return (left->length < right->length) ? -1 : 1;
    }
    // a name's bytes fit a embed_word
    return (int)memor.cmp(&(MemoriaCfg){.src = left->name, .other = right->name, .bytes = (embed_word)left->length});
}

// the place of `name`, `length` bytes, among the `count` sorted names of `names`, `count` where it is not among them
EMBED_INLINE unsigned int hints_name_find(const SymbolsHintsCtx *args)
{
    const HintsName sought = {.name = args->name, .length = args->length};
    unsigned int low = 0u;
    unsigned int high = args->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const int order = hints_name_order(&sought, &args->names[middle]);
        if (order == 0)
        {
            return middle;
        }
        low = (order > 0) ? (middle + 1u) : low;
        high = (order > 0) ? high : middle;
    }
    return args->count;
}

// each declaration of the tree, in a file of the language `language`, whose name is among the `count` sorted names of
// `names`, put with its name. A name keeps CLI_SYMBOLS_HEADS declarations at max
EMBED_INLINE void hints_declarations(const SymbolsHintsCtx *args)
{
    char *const scratch = cli_branch_copy_alloc();
    for (unsigned int file = 0u; (scratch != NULL) && (file < s_cli_branch_count); file += 1u)
    {
        CliTreeBranch branch;
        EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = file, .branch_out = &branch);
        char path[PATH_MAX_LEN];
        char id[NAME_MAX_LEN];
        if (!branch.used || (branch.count == 0u))
        {
            continue;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = branch.cell, .dst = scratch, .bytes = branch.bytes});
        const CliDeclaration *const declared = EMBED_CALL(cli_symbols_tree_branch_scratch.branch_copy_declarations,
                                                          CliSymbolsTreeBranchScratchCfg, .scratch_read = scratch);
        // the file's language read only where the file declares a name that the code seeks
        unsigned int sought = 0u;
        while ((sought < branch.count) &&
               (EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = args->names, .count = args->count,
                           .name = scratch + declared[sought].name, .length = declared[sought].length) == args->count))
        {
            sought += 1u;
        }
        if (sought == branch.count)
        {
            continue;
        }
        EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                   .path_out = path);
        if (!EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = path, .id_out = id) ||
            !cellul.eq(&(CatenaFinitaCfg){.src = id, .other = args->language, .cap = POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int each = sought; each < branch.count; each += 1u)
        {
            const unsigned int at =
                EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = args->names, .count = args->count,
                           .name = scratch + declared[each].name, .length = declared[each].length);
            HintsName *const named = (at < args->count) ? &args->names[at] : NULL;
            if ((named != NULL) && (named->declared < CLI_SYMBOLS_HEADS))
            {
                named->file[named->declared] = file;
                named->line[named->declared] = declared[each].line;
                named->declared += 1u;
            }
        }
    }
    g_platform_guard->buf_release(scratch, g_code_owner);
}

// the name of the parameter at `param` of `head`, and its bytes in `length_out`
EMBED_INLINE const char *hints_parameter_name(const SymbolsHintsCtx *args)
{
    const unsigned long long label_size = cellul.len(&(CatenaFinitaCfg){.src = args->head->label, .cap = POOL_BYTES});
    const unsigned long long from = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                               .size = label_size, .col = args->head->named[args->param][0]);
    const unsigned long long to = EMBED_CALL(edits_line.text_byte_get, EditsLineCfg, .line = args->head->label,
                                             .size = label_size, .col = args->head->named[args->param][1]);
    *args->length_out = (to > from) ? (to - from) : 0ULL;
    return args->head->label + from;
}

// whether the heads `head` and `heads` name their parameters alike: as many, and each by the same name
EMBED_INLINE int hints_heads_agree(const SymbolsHintsCtx *args)
{
    if (args->head->params != args->heads->params)
    {
        return 0;
    }
    for (unsigned int param = 0u; param < args->head->params; param += 1u)
    {
        unsigned long long one_length = 0ULL;
        unsigned long long other_length = 0ULL;
        const char *const one = EMBED_CALL(hints_parameter_name, SymbolsHintsCtx, .head = args->head, .param = param,
                                           .length_out = &one_length);
        const char *const other = EMBED_CALL(hints_parameter_name, SymbolsHintsCtx, .head = args->heads, .param = param,
                                             .length_out = &other_length);
        if ((one_length != other_length) ||
            !EMBED_CALL(text_size_one.same, TextSizeOneCfg, .one = one, .other_pointer = other, .size = one_length))
        {
            return 0;
        }
    }
    return 1;
}

// the head of each of the `count` names of `names`, read at each of its declarations into the heads `heads`. A name
// whose read heads all agree gets the first. A name with none read, or with two that differ, gets none
EMBED_INLINE void hints_heads(const SymbolsHintsCtx *args)
{
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        HintsName *const named = &args->names[at];
        CliSymbolHead *const kept = &args->heads[at];
        int read = 0;
        int agree = 1;
        for (unsigned int each = 0u; agree && (each < named->declared); each += 1u)
        {
            CliSymbolHead *const head = read ? &args->heads[args->count] : kept;
            CliTreeBranch branch;
            EMBED_CALL(cli_symbols_tree_at.branch_read, CliSymbolsTreeAtCfg, .file = named->file[each],
                       .branch_out = &branch);
            EMBED_CALL(cli_symbols_tree_branch_path.branch_path_read, CliSymbolsTreeBranchPathCfg, .branch = &branch,
                       .path_out = head->path);
            head->line = named->line[each];
            if (!EMBED_CALL(cli_symbols_languages_internal.head_read, CliSymbolsLanguagesCtx, .root = args->root,
                            .name = named->name, .length = named->length, .head = head))
            {
                continue;
            }
            agree = !read || EMBED_CALL(hints_heads_agree, SymbolsHintsCtx, .head = kept, .heads = head);
            read = 1;
        }
        named->head = (read && agree) ? at : CLI_HINTS_NO_HEAD;
    }
}

static int cli_symbols_hints_run(const SymbolsPathTextSizeContextCfg *args)
{
    CliLeafRead read;
    if (!EMBED_CALL(cli_symbols_path_internal.leaves_save, CliSymbolsPathCtx, .path = args->path, .state = "root",
                    .text = args->text, .size = args->size, .read = &read))
    {
        return 1;
    }
    // the calls on the lines counted, then their names taken into one cell at that count
    unsigned int calls = 0u;
    for (unsigned int leaf = 0u; (leaf < read.count) && (read.leaf[leaf].line <= args->to); leaf += 1u)
    {
        calls += (EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf, .from = args->from,
                             .to = args->to) < read.count)
                     ? 1u
                     : 0u;
    }
    HintsName *const names =
        (calls != 0u) ? g_platform_guard->temporary_buf_alloc(calls * sizeof(HintsName), g_code_owner) : NULL;
    unsigned int count = 0u;
    for (unsigned int leaf = 0u; (names != NULL) && (leaf < read.count) && (read.leaf[leaf].line <= args->to);
         leaf += 1u)
    {
        if (EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf, .from = args->from,
                       .to = args->to) < read.count)
        {
            names[count] = (HintsName){.head = CLI_HINTS_NO_HEAD};
            names[count].name = EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                           .read_read = &read, .leaf = leaf, .length_pointer = &names[count].length);
            count += 1u;
        }
    }
    // the names sorted once, and each name kept once
    EMBED_CALL(cli_sort, CliSortCfg, .base = names, .count = count, .size = sizeof(HintsName),
               .order = hints_name_order);
    unsigned int distinct = 0u;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if ((distinct == 0u) || (hints_name_order(&names[distinct - 1u], &names[at]) != 0))
        {
            names[distinct] = names[at];
            distinct += 1u;
        }
    }
    // the heads, one for each name and one more that the code reads each other declaration into
    CliSymbolHead *const heads =
        (distinct != 0u) ? g_platform_guard->temporary_buf_alloc((distinct + 1u) * sizeof(CliSymbolHead), g_code_owner)
                         : NULL;
    char root[PATH_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = root, .src = s_cli_tree_root, .bytes = sizeof(root)});
    char language[NAME_MAX_LEN];
    language[0] = '\0';
    (void)EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->path,
                     .id_out = language);
    if (heads != NULL)
    {
        EMBED_CALL(hints_declarations, SymbolsHintsCtx, .names = names, .count = distinct, .language = language);
        EMBED_CALL(hints_heads, SymbolsHintsCtx, .names = names, .count = distinct, .heads = heads, .root = root);
    }
    for (unsigned int leaf = 0u; (heads != NULL) && (leaf < read.count) && (read.leaf[leaf].line <= args->to);
         leaf += 1u)
    {
        const unsigned int open = EMBED_CALL(hints_call_open, SymbolsHintsCtx, .read = &read, .leaf = leaf,
                                             .from = args->from, .to = args->to);
        unsigned long long length = 0ULL;
        const char *const name = (open < read.count)
                                     ? EMBED_CALL(cli_symbols_read_leaf_internal.leaf_text, CliSymbolsReadLeafCtx,
                                                  .read_read = &read, .leaf = leaf, .length_pointer = &length)
                                     : NULL;
        const unsigned int at = (name != NULL) ? EMBED_CALL(hints_name_find, SymbolsHintsCtx, .names = names,
                                                            .count = distinct, .name = name, .length = length)
                                               : distinct;
        if ((at < distinct) && (names[at].head != CLI_HINTS_NO_HEAD))
        {
            EMBED_CALL(hints_arguments, SymbolsHintsCtx, .read = &read, .open = open, .head = &heads[names[at].head],
                       .each = args->each_hinted, .context = args->context);
        }
    }
    g_platform_guard->buf_release(heads, g_code_owner);
    g_platform_guard->buf_release(names, g_code_owner);
    g_platform_guard->buf_release(read.leaf, g_leaves_owner);
    return 1;
}

// One call of symbols_hints as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const SymbolsPathTextSizeContextCfg *args;
    int result;
} CliTreeJobSymbolsHints;

// the job of symbols_hints, run by the thread that holds the claim of the tree
static void cli_symbols_hints_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobSymbolsHints *const call = (CliTreeJobSymbolsHints *)context;
    call->result = cli_symbols_hints_run(call->args);
}

int symbols_hints(const SymbolsPathTextSizeContextCfg *args)
{
    CliTreeJobSymbolsHints call = {args, 0};
    cli_tree_run(cli_symbols_hints_job, &call);
    return call.result;
}
