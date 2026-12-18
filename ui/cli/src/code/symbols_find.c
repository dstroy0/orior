// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_find.c: the tree searched: each declaration stored scored against a query, the best retained in rank
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "symbols_tree.h"

#include "../../../../includes/text/text.h"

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
    const unsigned char *const bytes = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = path,
                                                  .size_pointer = &size, .owner = g_cli_code_owner);
    if (bytes == NULL)
    {
        return;
    }
    unsigned long long start = 0ULL;
    unsigned int counted = 0u;
    while ((size <= CLI_SYMBOL_LINE_FILE_MAX) && (counted < args->line) && (start < size))
    {
        start =
            EMBED_CALL(cli_text_at.line_at, CliTextAtCfg, .text = (const char *)bytes, .at = start, .size = size).next;
        counted += 1u;
    }
    unsigned long long end = start;
    if (counted == args->line)
    {
        end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = (const char *)bytes,
                         .at = end, .size = size, .set = "\n");
    }
    end = (start + EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                              .text = (const char *)(bytes + start), .at = end - start, .set = "\r \t"));
    start = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = (const char *)bytes,
                       .at = start, .size = end, .set = " \t");
    const unsigned long long length = ((end - start) < CLI_SYMBOL_LINE_MAX) ? (end - start) : CLI_SYMBOL_LINE_MAX;
    EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = out, .text_bytes = bytes + start,
               .length = length);
    g_platform_guard->buf_release((void *)(embed_word)bytes, g_cli_code_owner);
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

static int cli_tree_names_each_run(const CliSymbolsPathEachCfg *args)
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
        EMBED_CALL(args->each, CliEachTextLengthCfg, .context = args->context, .text = scratch + declared[at].name,
                   .length = declared[at].length);
    }
    g_platform_guard->buf_release(scratch, g_cli_code_owner);
    return 1;
}

// One call of cli_tree_names_each as a job of the tree: its arguments, and its result as the job ends
typedef struct
{
    const CliSymbolsPathEachCfg *args;
    int result;
} CliTreeJobTreeNamesEach;

// the job of cli_tree_names_each, run by the thread that holds the claim of the tree
static void cli_tree_names_each_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliTreeJobTreeNamesEach *const call = (CliTreeJobTreeNamesEach *)context;
    call->result = cli_tree_names_each_run(call->args);
}

int cli_tree_names_each(const CliSymbolsPathEachCfg *args)
{
    CliTreeJobTreeNamesEach call = {args, 0};
    cli_tree_run(cli_tree_names_each_job, &call);
    return call.result;
}

// One ranked search of the tree: the query, the ranked list and its capacity, and how many it ranked
typedef struct
{
    const CliSymbolsQueryMaxCfg *args;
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
    for (unsigned int file = 0u; (scratch != NULL) && (file < g_cli_branch_count); file += 1u)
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
            if (!EMBED_CALL(cli_symbols_query.score, CliSymbolsQueryCfg, .query = ranking->args->query,
                            .name = scratch + symbol->name, .name_length = symbol->length, .points = &scored.points))
            {
                continue;
            }
            ranking->count =
                EMBED_CALL(cli_rank_in, SymbolsFindCtx, .one_scored_pointer = &scored, .found = ranking->ranked,
                           .count = ranking->count, .capacity = ranking->capacity);
        }
    }
    g_platform_guard->buf_release(scratch, g_cli_code_owner);
}

// One found declaration as the tree holds it: its place in the ranked list. Then its name, type, path from the
// tree's top, whole path and line, each read out of the tree. `read` is 0 where the cells cannot meet the copy
typedef struct
{
    CliScored entry;
    int read;
    char name[CLI_PATH_MAX_LEN];
    unsigned long long name_length;
    char type[CLI_PATH_MAX_LEN];
    char tree_path[CLI_PATH_MAX_LEN];
    char full[CLI_PATH_MAX_LEN];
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
    EMBED_CALL(cli_json_tree_length_out.lossy, CliJsonTreeLengthOutCfg, .out = &named,
               .text_bytes = (const unsigned char *)(scratch + symbol->name), .length = symbol->length);
    found->name_length = mmgr_line_finish(&named);
    VerbaLinea typed = mmgr_line_over(found->type, sizeof(found->type));
    mmgr_line_put(&typed, scratch + symbol->type);
    (void)mmgr_line_finish(&typed);
    VerbaLinea pathed = mmgr_line_over(found->tree_path, sizeof(found->tree_path));
    mmgr_line_put(&pathed, path);
    (void)mmgr_line_finish(&pathed);
    EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = g_cli_tree_root, .relative = path, .joined = found->full);
    found->line = symbol->line;
    g_platform_guard->buf_release(scratch, g_cli_code_owner);
}

int cli_tree_declarations_each(const CliSymbolsQueryMaxCfg *args)
{
    // The ranked list is a movable cell of this call's own. Callers on the view thread and on the workers search at
    // once, and a list that the calls share mixes their results
    const unsigned int capacity = (args->max < CLI_SYMBOLS_FOUND) ? args->max : CLI_SYMBOLS_FOUND;
    const CarcerMovableEntry *const ranked =
        g_platform_guard->movable_buf_alloc(((capacity != 0u) ? capacity : 1u) * sizeof(CliScored), g_cli_code_owner);
    if (ranked == NULL)
    {
        return 0;
    }
    CliTreeRanking ranking = {args, ranked, capacity, 0u};
    cli_tree_run(cli_tree_ranked_job, &ranking);
    // each found's name, type, path and line of text, written into this call's own record and passed to the caller.
    // A line of text is no longer than its max
    const int reading = (int)EMBED_ATOMIC_LOAD(&g_cli_tree_walking);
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
        EMBED_CALL(args->each, CliEachFoundCfg, .context = args->context, .name = found.name,
                   .name_length = found.name_length, .type = found.type, .path = found.tree_path, .text = line_text,
                   .text_length = text_length, .line = found.line);
    }
    (void)g_platform_guard->movable_buf_release(ranked, g_cli_code_owner);
    return reading;
}
