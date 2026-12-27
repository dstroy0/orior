// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// files_search.c: every line in the tree's files that contains a query. The files are what git tracks or would track,
// or the whole tree where git cannot read it. The sift finds text. A worker on each core that orior's work can take
// reads the next file into a cell of its size, and searches it there. A regular expression is git's to search
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../code/shape.h"
#include "../machine/cores.h"
#include "embed_atomic.h"
#include "files_search_hits.h"

// the bytes past which a search of a tree that git cannot read passes over a file, and the max workers that a search
// starts. Also the bytes of a file's start in which the code looks for a 0 that marks it as no text
#define CLI_SEARCHED_BYTES (4ULL * 1024ULL * 1024ULL)
#define CLI_WORKERS_MAX 256u
#define CLI_BINARY_LOOK 8192ULL

// One search: the files searched, picked off the tree for the search's length, or kept after it with the lines. Also
// the max bytes of one read, the text sought, and its characters in lower case. Also the next file to read, atomic
// since every worker moves it. Also the lines that each worker found, how many stores are in use, and each worker's
// record of the jobs' ring.
//
// Then whether the lines stay after the search, for the window's rows to read. Also those lines in the order of the
// files, in one movable cell. The lines' records come first, the files' first lines after them, and the texts last.
// Also how many lines and how many files
typedef struct
{
    const char *root;
    Picked paths;
    unsigned long long max;
    CliNeedle needle;
    unsigned int lower[CLI_FUZZY_CHARACTERS];
    embed_atomic_u32 next;
    CliSearchHits hits[CLI_WORKERS_MAX];
    unsigned int stores;
    Thread worker_thread[CLI_WORKERS_MAX];
    void (*each)(const CliEachHitCfg *args);
    void *context;
    int located;
    const CarcerMovableEntry *located_cell;
    unsigned long long first_at;
    unsigned long long text_at;
    unsigned int found;
    unsigned int files;
} CliSearch;

// the place of the located line `at_`'s record in the located cell
#define SEARCH_STANDING_LINE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliStandingLine))

static CliSearch s_search;

// A file's hits as a worker finds them: the file and the worker's store
typedef struct
{
    unsigned int file;
    CliSearchHits *hits;
} CliFileHits;

// a line found put last in the worker's store (files_search_hits.c)
static void cli_hit_append(const HitAppendCfg *args)
{
    const CliFileHits *const file = (const CliFileHits *)args->context;
    EMBED_CALL(cli_files_search_hits.hits_put, CliFilesSearchHitsCfg, .hits = file->hits, .file = file->file,
               .line = args->line, .col = args->col, .text = args->text, .size = args->size);
}

// a line that git found, put last in the first store, for the lines to stay after the search. The code finds its file
// among the files picked, by its path, and passes over a path that the pick left out
static void cli_git_hit_store(const CliEachHitCfg *args)
{
    const unsigned int file = EMBED_CALL(cli_files_picked_index_internal.picked_index, CliFilesPickedIndexCtx,
                                         .picked_read = &s_search.paths, .path = args->path);
    if (file < s_search.paths.count)
    {
        EMBED_CALL(cli_files_search_hits.hits_put, CliFilesSearchHitsCfg, .hits = &s_search.hits[0], .file = file,
                   .line = args->line, .col = args->col, .text = args->text, .size = args->size);
    }
}

// A match of a pattern of code put last in the worker's store. It goes at its first line and column, each counted from
// 1, with that line's text
static void cli_shape_hit_append(const CliShapeEachCfg *args)
{
    const CliShapeFound *const found = args->found;
    cli_hit_append(&(HitAppendCfg){.context = args->context,
                                   .line = (unsigned long long)found->from.line + 1ULL,
                                   .col = (unsigned long long)found->from.col + 1ULL,
                                   .text = (const unsigned char *)found->line,
                                   .size = found->line_size});
}

typedef struct
{
    const unsigned char *bytes;
    unsigned long long size;
    unsigned int index;
    CliSearchHits *hits;
    const char *root;
    const char *path;
    const CliPatterns *patterns;
    const CliPatterns *set;
    VerbaLinea *out;
} FilesSearchCtx;
// A file read searched, where its start contains no 0 that marks it as no text. A pattern of code matches the file at
// `path` in the language that the file opens as, and a file of no language has no match
EMBED_INLINE void cli_search(const FilesSearchCtx *args)
{
    const unsigned char *bytes = args->bytes;
    unsigned long long size = args->size;
    const unsigned long long look = (size < CLI_BINARY_LOOK) ? size : CLI_BINARY_LOOK;
    if ((look != 0ULL) && (memor.chr(&(MemoriaCfg){.src = bytes, .val = 0, .bytes = look}) != EMBED_NULL))
    {
        return;
    }
    CliFileHits file = {args->index, args->hits};
    if (!s_search.needle.how.shape)
    {
        EMBED_CALL(cli_files_context_internal.hits_in, CliFilesContextCtx, .bytes_bytes = bytes, .size = size,
                   .needle = &s_search.needle, .put = cli_hit_append, .context = &file);
        return;
    }
    char language[NAME_MAX_LEN];
    if (EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->path,
                   .id_out = language))
    {
        EMBED_CALL(cli_shape_languages.search, CliShapeLanguagesCfg, .language = language, .src = (const char *)bytes,
                   .size = size, .pattern = s_search.needle.query, .each = cli_shape_hit_append, .context = &file);
    }
}

// a worker with `context` its store. It reads each file that remains into a cell of its size and searches it, until
// none remains. The take of a file is one atomic step. Thus no two workers read one file, and each takes its files in
// their order
static void cli_worker(void *context)
{
    CliSearchHits *const hits = (CliSearchHits *)context;
    for (;;)
    {
        const unsigned int index = EMBED_ATOMIC_ADD_32(&s_search.next, 1u);
        if (index >= s_search.paths.count)
        {
            break;
        }
        char full[PATH_MAX_LEN];
        char picked[PATH_MAX_LEN];
        VerbaLinea line = {full, EMBED_SIZEOF(full), 0ULL};
        mmgr_line_put(&line, s_search.root);
        mmgr_line_ch(&line, '/');
        mmgr_line_put(&line, EMBED_CALL(cli_files_picked_index_internal.picked_at, CliFilesPickedIndexCtx,
                                        .picked_read = &s_search.paths, .index = index, .path_out = picked));
        unsigned long long size = 0ULL;
        if ((mmgr_line_finish(&line) != 0ULL) &&
            EMBED_CALL(path_size_internal.file_size, PathSizeCtx, .path = full, .size_pointer = &size) &&
            (size <= s_search.max))
        {
            unsigned long long got = 0ULL;
            const unsigned char *const bytes =
                EMBED_CALL(path_internal.file_piece_alloc, CommandLinePathCtx, .path = full, .from = 0ULL,
                           .count_u64 = size, .size_pointer = &got, .owner = g_editor_owner);
            if (bytes != EMBED_NULL)
            {
                EMBED_CALL(cli_search, FilesSearchCtx, .bytes = bytes, .size = got, .index = index, .hits = hits,
                           .path = picked);
                g_platform_guard->buf_release((void *)(embed_word)bytes, g_editor_owner);
            }
        }
    }
}

// The patterns that the code picks a search's files against: the search's own, and the set that the search got
typedef struct
{
    const CliPatterns *patterns;
    const CliPatterns *set;
} CliSearchHides;

// whether a search reads a file: neither the search's patterns nor the set hide it
static int cli_search_includes(const EachPathCfg *args)
{
    const char *path = args->path;
    const CliSearchHides *const hides = (const CliSearchHides *)args->context;
    return !EMBED_CALL(cli_patterns_path.hides, CliPatternsPathCfg, .patterns = hides->patterns, .path = path,
                       .dir = 0) &&
           !EMBED_CALL(cli_patterns_path.hides, CliPatternsPathCfg, .patterns = hides->set, .path = path, .dir = 0);
}

// the tree's files that the search reads, picked into the search for its length and sorted, less those that the
// patterns hide. That is none where the cellblock cannot meet them. Also the max bytes that the search reads of one
// file, as a tree that git cannot read passes over a larger file
EMBED_INLINE void cli_search_paths(const FilesSearchCtx *args)
{
    CliSearchHides hides = {args->patterns, args->set};
    (void)EMBED_CALL(cli_files_picked_internal.pick, CliFilesPickedCtx, .picked = &s_search.paths, .root = args->root,
                     .filter = cli_search_includes, .context = &hides);
    s_search.max = tree_git() ? ~0ULL : CLI_SEARCHED_BYTES;
}

EMBED_INLINE void cli_search_ordered(const FilesSearchCtx *args);

// the files read and searched, a worker on each core the work may take, and the lines found written
EMBED_INLINE void cli_search_run(const FilesSearchCtx *args)
{
    VerbaLinea *out = args->out;
    const unsigned int budget = cli_cores_for_work();
    const unsigned int files = (s_search.paths.count > 1u) ? s_search.paths.count : 1u;
    unsigned int workers = (budget < 1u) ? 1u : budget;
    workers = (workers > files) ? files : workers;
    workers = (workers > CLI_WORKERS_MAX) ? CLI_WORKERS_MAX : workers;
    // Each worker is a job of the jobs' ring of threads.c. A worker that no thread takes runs here, and finds the files
    // that the others left. The search waits on each job's ticket
    for (unsigned int at = 0u; at < workers; at += 1u)
    {
        s_search.worker_thread[at] = (Thread){cli_worker, &s_search.hits[at], PLATFORM_PRIORITY_WORK, {0}, 0u};
        if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_search.worker_thread[at]))
        {
            cli_worker(&s_search.hits[at]);
        }
    }
    for (unsigned int at = 0u; at < workers; at += 1u)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_search.worker_thread[at]);
    }
    s_search.stores = workers;
    EMBED_CALL(cli_search_ordered, FilesSearchCtx, .out = out);
}

// the stores' cells released, each store empty
EMBED_INLINE void cli_stores_released(const FilesSearchCtx *args)
{
    (void)args;
    for (unsigned int store = 0u; store < s_search.stores; store += 1u)
    {
        CliHitCell *cell = s_search.hits[store].cell_first;
        while (cell != EMBED_NULL)
        {
            CliHitCell *const next = cell->next;
            g_platform_guard->buf_release(cell, g_search_owner);
            cell = next;
        }
        s_search.hits[store] = (CliSearchHits){EMBED_NULL, EMBED_NULL, 0u, EMBED_NULL, EMBED_NULL};
    }
}

// the stores' lines read back in the order of the files. Where the lines do not stay after the search, the code writes
// or passes on each. Where they do, it lays them out in a cell of this call with each file's first line, and writes
// them once into the cell `located_cell`. Then it releases the stores' cells
EMBED_INLINE void cli_search_ordered(const FilesSearchCtx *args)
{
    VerbaLinea *out = args->out;
    s_search.found = 0u;
    s_search.files = 0u;
    unsigned char *positioned = EMBED_NULL;
    unsigned long long bytes = 0ULL;
    if (s_search.located)
    {
        // the located cell holds a record a line, a first line a file at max, and every text with its end
        unsigned int count = 0u;
        unsigned long long text_bytes = 0ULL;
        for (unsigned int store = 0u; store < s_search.stores; store += 1u)
        {
            count += s_search.hits[store].lives;
            for (const CliSearchHit *hit = s_search.hits[store].first; hit != EMBED_NULL; hit = hit->next)
            {
                text_bytes += (unsigned long long)hit->size + 1ULL;
            }
        }
        count = (count < CLI_HITS_MAX) ? count : CLI_HITS_MAX;
        s_search.first_at = SEARCH_STANDING_LINE_AT(count);
        s_search.text_at = s_search.first_at + ((unsigned long long)count * EMBED_SIZEOF(unsigned int));
        bytes = s_search.text_at + text_bytes + 1ULL;
        positioned = g_platform_guard->temporary_buf_alloc(bytes, g_search_owner);
        s_search.located_cell =
            (positioned != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_search_owner) : EMBED_NULL;
        if (s_search.located_cell == EMBED_NULL)
        {
            g_platform_guard->buf_release(positioned, g_search_owner);
            positioned = EMBED_NULL;
        }
    }
    if ((out != EMBED_NULL) && !s_search.located)
    {
        mmgr_line_ch(out, '[');
    }
    unsigned int file = 0u;
    unsigned long long text_used = 0ULL;
    for (unsigned int at = 0u; at < CLI_HITS_MAX; at += 1u)
    {
        const CliSearchHit *const hit = EMBED_CALL(cli_files_search_hits.hits_next, CliFilesSearchHitsCfg,
                                                   .hits = s_search.hits, .stores = s_search.stores);
        if (hit == EMBED_NULL)
        {
            break;
        }
        if (s_search.located)
        {
            if (positioned != EMBED_NULL)
            {
                if ((at == 0u) || (hit->file != file))
                {
                    const unsigned int first = at;
                    memor.cpy(&(MemoriaCfg){.dst = positioned + s_search.first_at +
                                                   ((unsigned long long)s_search.files * EMBED_SIZEOF(first)),
                                            .src = &first,
                                            .bytes = EMBED_SIZEOF(first)});
                    s_search.files += 1u;
                    file = hit->file;
                }
                const CliStandingLine line = {hit->line, hit->col, hit->file, hit->size, text_used};
                memor.cpy(&(MemoriaCfg){
                    .dst = positioned + SEARCH_STANDING_LINE_AT(at), .src = &line, .bytes = EMBED_SIZEOF(line)});
                memor.cpy(&(MemoriaCfg){
                    .dst = positioned + s_search.text_at + text_used, .src = hit->text, .bytes = hit->size});
                positioned[s_search.text_at + text_used + hit->size] = '\0';
                text_used += (unsigned long long)hit->size + 1ULL;
                s_search.found = at + 1u;
            }
        }
        else
        {
            char picked[PATH_MAX_LEN];
            EMBED_CALL(cli_files_path_internal.hit_write, CliFilesPathCtx, .out = out, .first = at == 0u,
                       .path = EMBED_CALL(cli_files_picked_index_internal.picked_at, CliFilesPickedIndexCtx,
                                          .picked_read = &s_search.paths, .index = hit->file, .path_out = picked),
                       .line = hit->line, .col = hit->col, .text = hit->text, .size = hit->size, .each = s_search.each,
                       .context = s_search.context);
        }
    }
    if (positioned != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_search.located_cell, .offset = 0ULL, .src = positioned, .bytes = bytes});
        g_platform_guard->buf_release(positioned, g_search_owner);
    }
    if (s_search.located)
    {
        EMBED_CALL(cli_stores_released, FilesSearchCtx, .out = EMBED_NULL);
    }
    if ((out != EMBED_NULL) && !s_search.located)
    {
        mmgr_line_ch(out, ']');
    }
}

unsigned int cli_search_located_count(void)
{
    return s_search.located ? s_search.found : 0u;
}

int cli_search_located_line(const CliSearchLocatedCfg *args)
{
    if (!s_search.located || (args->at >= s_search.found))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_search.located_cell,
                                                                 .offset = SEARCH_STANDING_LINE_AT(args->at),
                                                                 .dst = args->line_out,
                                                                 .bytes = EMBED_SIZEOF(*args->line_out)});
    return 1;
}

unsigned long long cli_search_located_text(const CliSearchLocatedCfg *args)
{
    const unsigned long long copied = (args->line->size < args->capacity) ? args->line->size : (args->capacity - 1ULL);
    if ((copied != 0ULL) && (s_search.located_cell != EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_search.located_cell,
                                                                     .offset = s_search.text_at + args->line->text_at,
                                                                     .dst = args->out,
                                                                     .bytes = copied});
    }
    args->out[copied] = '\0';
    return copied;
}

unsigned int cli_search_located_files(void)
{
    return s_search.located ? s_search.files : 0u;
}

unsigned int cli_search_located_file_first(const CliSearchLocatedCfg *args)
{
    if (!s_search.located || (args->file >= s_search.files))
    {
        return s_search.found;
    }
    unsigned int first = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_search.located_cell,
                            .offset = s_search.first_at + ((unsigned long long)args->file * EMBED_SIZEOF(first)),
                            .dst = &first,
                            .bytes = EMBED_SIZEOF(first)});
    return first;
}

const char *cli_search_located_path(const CliSearchLocatedCfg *args)
{
    CliStandingLine line;
    args->path_out[0] = '\0';
    if (!cli_search_located_line(&(CliSearchLocatedCfg){
            .at = cli_search_located_file_first(&(CliSearchLocatedCfg){.file = args->file}), .line_out = &line}))
    {
        return args->path_out;
    }
    return EMBED_CALL(cli_files_picked_index_internal.picked_at, CliFilesPickedIndexCtx, .picked_read = &s_search.paths,
                      .index = line.file, .path_out = args->path_out);
}

void cli_search_located_free(void)
{
    EMBED_CALL(cli_stores_released, FilesSearchCtx, .out = EMBED_NULL);
    EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &s_search.paths);
    if (s_search.located_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_search.located_cell, g_search_owner);
    }
    s_search.located_cell = EMBED_NULL;
    s_search.found = 0u;
    s_search.files = 0u;
    s_search.located = 0;
}

// What one call of cli_files_search works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliPatterns patterns;
    Words specs;
} CliFilesSearchCell;

// cli_files_search, working in `cell`
static int cli_files_search_with(const FilesRootOutErrMsgCfg *args, CliFilesSearchCell *cell)
{
    const char *root = args->root;
    // the lines left located by the last search go before the next
    cli_search_located_free();
    s_search.each = args->each;
    s_search.context = args->context;
    s_search.located = args->located;
    if (args->query[0] == '\0')
    {
        if (args->out != EMBED_NULL)
        {
            mmgr_line_put(args->out, "[]");
        }
        return 1;
    }
    EMBED_CALL(cli_patterns_part.get, CliPatternsPartCfg, .part = CLI_PART_SEARCH, .patterns_out = &cell->patterns);
    cell->specs.count = 0u;
    cell->specs.used = 0u;
    cell->specs.full = 0;
    EMBED_CALL(cli_patterns.include_specs, CliPatternsCfg, .patterns = args->set, .words = &cell->specs);
    if (cell->specs.count == 0u)
    {
        EMBED_CALL(cli_patterns.include_specs, CliPatternsCfg, .patterns = &cell->patterns, .words = &cell->specs);
    }
    if (cell->specs.count == 0u)
    {
        EMBED_CALL(words_words_internal.words_append, WordsWordsCtx, .words_words_pointer = &cell->specs,
                   .word_text = ".");
    }
    EMBED_CALL(cli_patterns.hidden_specs, CliPatternsCfg, .patterns = &cell->patterns, .words = &cell->specs);
    EMBED_CALL(cli_patterns.hidden_specs, CliPatternsCfg, .patterns = args->set, .words = &cell->specs);
    s_search.root = root;
    // git reads no pattern of code, and the workers match one in each file
    if (args->how.regex && !args->how.shape)
    {
        // the lines that git finds stay after the search where the caller asks. The code picks the files first. Thus
        // each line finds its file among them. It puts git's lines in the first store, and reads them back in the
        // files' order
        if (s_search.located)
        {
            EMBED_CALL(cli_search_paths, FilesSearchCtx, .root = root, .patterns = &cell->patterns, .set = args->set);
            s_search.stores = 1u;
        }
        const int received =
            EMBED_CALL(cli_files_root_internal.search_by_git, CliFilesRootCtx, .root = root, .query = args->query,
                       .how = args->how, .specs = &cell->specs, .patterns = &cell->patterns, .set = args->set,
                       .out = s_search.located ? EMBED_NULL : args->out, .err_msg = args->err_msg,
                       .each = s_search.located ? cli_git_hit_store : args->each, .context = args->context);
        if (received != CLI_GIT_SEARCH_NONE)
        {
            if (s_search.located)
            {
                EMBED_CALL(cli_search_ordered, FilesSearchCtx, .out = EMBED_NULL);
            }
            return received == CLI_GIT_SEARCH_FOUND;
        }
        if (s_search.located)
        {
            cli_search_located_free();
            s_search.located = args->located;
        }
    }
    EMBED_CALL(cli_search_paths, FilesSearchCtx, .root = root, .patterns = &cell->patterns, .set = args->set);
    // a character count is below CLI_FUZZY_CHARACTERS, which an unsigned int stores
    const unsigned int characters =
        (unsigned int)EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->query,
                                 .size = cellul.len(&(CatenaFinitaCfg){.src = args->query, .cap = POOL_BYTES}),
                                 .characters = s_search.lower, .capacity_u64 = CLI_FUZZY_CHARACTERS);
    int ascii_only = 1;
    ascii_only =
        ascii_only && EMBED_CALL(text_size_byte.all_ascii, TextSizeByteCfg, .text = args->query,
                                 .size = cellul.len(&(CatenaFinitaCfg){.src = args->query, .cap = POOL_BYTES}));
    for (unsigned int at = 0u; at < characters; at += 1u)
    {
        s_search.lower[at] = EMBED_CALL(regexp_character.lower, RegexpLetterCfg, .character = s_search.lower[at]);
    }
    s_search.needle = (CliNeedle){args->query, cellul.len(&(CatenaFinitaCfg){.src = args->query, .cap = POOL_BYTES}),
                                  ascii_only,  s_search.lower,
                                  characters,  args->how};
    EMBED_ATOMIC_STORE(&s_search.next, 0u);
    EMBED_CALL(cli_search_run, FilesSearchCtx, .out = args->out);
    if (!s_search.located)
    {
        EMBED_CALL(cli_stores_released, FilesSearchCtx, .out = EMBED_NULL);
        EMBED_CALL(cli_files_picked_internal.picked_let, CliFilesPickedCtx, .picked = &s_search.paths);
    }
    return 1;
}

int cli_files_search(const FilesRootOutErrMsgCfg *args)
{
    CliFilesSearchCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_search_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    const int done = cli_files_search_with(args, cell);
    g_platform_guard->buf_release(cell, g_search_owner);
    return done;
}
