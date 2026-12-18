// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// symbols_outline.c: the outline of one text, its declarations as rows. The code reads the text whole from its document
// and passes it to the declaration reader in its path's language. It copies each declaration's name and type beside the
// rows as they come. Once every row is there, it reads the depths off the lines' indents in one walk of the text. A
// skeleton of reddo2d reads through the read of reddo2d, and its rows are the rows of its tree
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/code/symbols.h"

#include "../../../../includes/pool/pool.h"
#include "../../../../includes/editor/document.h"
#include "../editor/document_internal.h"
#include "../../../../includes/text/text.h"

#include "../../../../includes/reddo/reddo2d/tree.h"

// the bytes that the code copies each row's name and type into
#define OUTLINE_TEXT_BYTES (256u * 1024u)

// A stored row: the places in the text of the copies of its name and its type, and its name's bytes. Also its line, its
// line's indent in columns, and its depth
typedef struct
{
    unsigned int name;
    unsigned long long length;
    unsigned int type;
    unsigned long long line;
    unsigned int indent;
    unsigned int depth;
} OutlineRow;

// The outline: its rows and how many, and the text that the code copies each row's name and type into. Also how much of
// that text the rows use. The code takes the outline's one cell as it reads the first outline
typedef struct
{
    OutlineRow row[CLI_OUTLINE_ROWS];
    unsigned int count;
    unsigned int used;
    char text[OUTLINE_TEXT_BYTES];
} Outline;

// the outline under build, a cell of the temporary tier for the one that the code reads. Also the kept outline: its
// rows, then its text from `text_at`, in a movable cell sized to them, and how many rows
static Outline *s_outline;
static const CarcerMovableEntry *s_outline_cell;
static unsigned int s_outline_count;
static unsigned long long s_outline_text_at;

// The text that the kept outline is of: its key and its serial. A read of the same key at the same serial keeps the
// outline. An outline of no text has no key.
static char s_outline_key[CLI_NAME_MAX_LEN];
static unsigned long long s_outline_serial;

// The jobs of the outline, on a claim and job ring of their own. Only a job reads and writes them
static CliJobRing s_outline_jobs = CLI_JOB_RING_INIT(s_outline_jobs);

// the kept outline let go, none kept
static void outline_released(void)
{
    (void)g_platform_guard->movable_buf_release(s_outline_cell, g_cli_code_owner);
    s_outline_cell = NULL;
    s_outline_count = 0u;
    s_outline_text_at = 0ULL;
    s_outline_key[0] = '\0';
    s_outline_serial = 0ULL;
}

// the outline under build published as the kept outline, in a movable cell of its rows and the text they use
static void outline_published(void)
{
    outline_released();
    const embed_word rows_bytes = (embed_word)s_outline->count * sizeof(OutlineRow);
    if (s_outline->count == 0u)
    {
        return;
    }
    s_outline_cell = g_platform_guard->movable_buf_alloc(rows_bytes + s_outline->used, g_cli_code_owner);
    if (s_outline_cell == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_outline_cell, .src = s_outline->row, .bytes = rows_bytes});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_outline_cell, .offset = rows_bytes, .src = s_outline->text, .bytes = s_outline->used});
    s_outline_count = s_outline->count;
    s_outline_text_at = rows_bytes;
}

typedef struct
{
    const char *text;
    unsigned long long length;
} OutlineCtx;

// `length` bytes of `text` copied after the texts copied so far with a NUL after them: where they start, or
// OUTLINE_TEXT_BYTES where they do not fit
EMBED_INLINE unsigned int outline_text_append(const OutlineCtx *args)
{
    Outline *const outline = s_outline;
    if (args->length + 1ULL > (unsigned long long)(OUTLINE_TEXT_BYTES - outline->used))
    {
        return OUTLINE_TEXT_BYTES;
    }
    const unsigned int at = outline->used;
    memor.cpy(&(MemoriaCfg){.dst = outline->text + at, .src = args->text, .bytes = args->length});
    outline->text[at + args->length] = '\0';
    // the text copied fits the bytes, which an unsigned int counts
    outline->used = at + (unsigned int)args->length + 1u;
    return at;
}

// a declaration read: a row of it, its name and type copied, where the rows and the text fit it
static void outline_declared(const CliDeclaredCfg *args)
{
    Outline *const outline = s_outline;
    if (outline->count >= CLI_OUTLINE_ROWS)
    {
        return;
    }
    const unsigned int name = EMBED_CALL(outline_text_append, OutlineCtx, .text = args->name, .length = args->length);
    const unsigned int type =
        EMBED_CALL(outline_text_append, OutlineCtx, .text = args->type,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = args->type, .cap = CLI_NAME_MAX_LEN}));
    if ((name == OUTLINE_TEXT_BYTES) || (type == OUTLINE_TEXT_BYTES))
    {
        return;
    }
    outline->row[outline->count] = (OutlineRow){name, args->length, type, args->line, 0u, 0u};
    outline->count += 1u;
}

// each row's indent read off its line in one walk of `length` bytes of `text`, with the rows kept in the order of their
// lines. Then each row's depth, its indent in steps of the smallest indent of any row. The depth goes no deeper than
// CLI_OUTLINE_DEEPEST, and it is 0 where no row has an indent
EMBED_INLINE void outline_depths_read(const OutlineCtx *args)
{
    Outline *const outline = s_outline;
    unsigned long long line = 0ULL;
    unsigned long long at = 0ULL;
    unsigned int row = 0u;
    while ((row < outline->count) && (at <= args->length))
    {
        // the indent of the line that starts at `at`: its spaces and tabs
        const unsigned long long indent = cellul.span(&(CatenaFinitaCfg){
            .src = args->text + at, .cap = (args->length > at) ? (args->length - at) : 0ULL, .other = " \t"});
        while ((row < outline->count) && (outline->row[row].line <= line))
        {
            // an indent is far shorter than an unsigned int counts
            outline->row[row].indent = (outline->row[row].line == line) ? (unsigned int)indent : 0u;
            row += 1u;
        }
        // the line's newline found a word at a time, the next line past it
        at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->text, .at = at,
                        .size = args->length, .set = "\n") +
             1ULL;
        line += 1ULL;
    }
    unsigned int step = 0u;
    for (unsigned int each = 0u; each < outline->count; each += 1u)
    {
        const unsigned int indent = outline->row[each].indent;
        step = ((indent != 0u) && ((step == 0u) || (indent < step))) ? indent : step;
    }
    for (unsigned int each = 0u; each < outline->count; each += 1u)
    {
        const unsigned int deep = (step != 0u) ? (outline->row[each].indent + (step / 2u)) / step : 0u;
        outline->row[each].depth = (deep < CLI_OUTLINE_DEEPEST) ? deep : CLI_OUTLINE_DEEPEST;
    }
}

// whether the path `path` names a skeleton of reddo2d: a name before `.skeleton`
static int outline_skeleton(const char *path)
{
    static const char s_end[] = ".skeleton";
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    return (length > (sizeof(s_end) - 1u)) &&
           cellul.eq(
               &(CatenaFinitaCfg){.src = path + length - (sizeof(s_end) - 1u), .other = s_end, .cap = sizeof(s_end)});
}

// The rows of the tree of the skeleton in `length` bytes of `text` (tree.h), each at its depth in the tree. The read
// takes its tables and the rows each in a temporary cell, and gives both back. The answer is REDDO2D_READ, or the
// answer of a refusal of the read
EMBED_INLINE unsigned int outline_tree_read(const OutlineCtx *args)
{
    Outline *const outline = s_outline;
    Reddo2dSkeletonCounts counts;
    // a text under REDDO2D_FILE_BYTES fits an unsigned int
    const unsigned int length = (unsigned int)args->length;
    unsigned int answer = (args->length < REDDO2D_FILE_BYTES)
                              ? EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = args->text,
                                           .length = length, .counts_out = &counts)
                              : REDDO2D_TOO_LARGE;
    const unsigned long long bytes =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) : 0ULL;
    // the tables of a text under REDDO2D_FILE_BYTES fit a size_t
    void *const cell =
        (answer == REDDO2D_READ) ? g_platform_guard->temporary_buf_alloc((size_t)bytes, g_cli_code_owner) : NULL;
    answer = ((answer == REDDO2D_READ) && (cell == NULL)) ? REDDO2D_NO_CELL : answer;
    Reddo2dSkeleton skeleton;
    unsigned int line = 0u;
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = cell, .skeleton = &skeleton);
        answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = args->text, .length = length,
                            .skeleton = &skeleton, .owner = g_cli_code_owner, .line_out = &line);
    }
    const unsigned int room =
        (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_tree.counted, Reddo2dTreeCfg, .skeleton_read = &skeleton) : 0u;
    Reddo2dTreeRow *const rows =
        (answer == REDDO2D_READ)
            ? g_platform_guard->temporary_buf_alloc((size_t)room * sizeof(Reddo2dTreeRow), g_cli_code_owner)
            : NULL;
    answer = ((answer == REDDO2D_READ) && (rows == NULL)) ? REDDO2D_NO_CELL : answer;
    const unsigned int count = (answer == REDDO2D_READ)
                                   ? EMBED_CALL(reddo2d_tree.rows, Reddo2dTreeCfg, .skeleton_read = &skeleton,
                                                .rows_out = rows, .room = room, .deepest = CLI_OUTLINE_DEEPEST)
                                   : 0u;
    for (unsigned int at = 0u; (at < count) && (outline->count < CLI_OUTLINE_ROWS); at += 1u)
    {
        const char *const name =
            EMBED_CALL(reddo2d_tree.name, Reddo2dTreeCfg, .skeleton_read = &skeleton, .row = &rows[at]);
        const char *const kind = EMBED_CALL(reddo2d_tree.kind, Reddo2dTreeCfg, .row = &rows[at]);
        const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = REDDO2D_CHAIN_BYTES});
        const unsigned int name_at = EMBED_CALL(outline_text_append, OutlineCtx, .text = name, .length = name_length);
        const unsigned int kind_at =
            EMBED_CALL(outline_text_append, OutlineCtx, .text = kind,
                       .length = cellul.len(&(CatenaFinitaCfg){.src = kind, .cap = REDDO2D_CHAIN_BYTES}));
        if ((name_at == OUTLINE_TEXT_BYTES) || (kind_at == OUTLINE_TEXT_BYTES))
        {
            break;
        }
        // the lines of the skeleton count from 1 and those of the outline from 0. A group with no records has line 0
        const unsigned long long row_line = (rows[at].line > 0u) ? (unsigned long long)(rows[at].line - 1u) : 0ULL;
        outline->row[outline->count] = (OutlineRow){name_at, name_length, kind_at, row_line, 0u, rows[at].depth};
        outline->count += 1u;
    }
    if (rows != NULL)
    {
        g_platform_guard->buf_release(rows, g_cli_code_owner);
    }
    if (cell != NULL)
    {
        g_platform_guard->buf_release(cell, g_cli_code_owner);
    }
    return answer;
}

// whether the last read of a skeleton refused. The outline in place then stays
static int s_outline_refused;

// The declarations and their depths read off the text the document gives, of the path the context holds. A skeleton
// of reddo2d gives the rows of its tree in their place
static void outline_text_read(const CliEachTextLengthCfg *args)
{
    const char *const path = (const char *)args->context;
    if (outline_skeleton(path))
    {
        s_outline_refused =
            EMBED_CALL(outline_tree_read, OutlineCtx, .text = args->text, .length = args->length) != REDDO2D_READ;
        return;
    }
    EMBED_CALL(cli_symbols_path_text_size.declare, CliSymbolsPathTextSizeCfg, .path = path, .text = args->text,
               .size = args->length, .each_declared = outline_declared);
    EMBED_CALL(outline_depths_read, OutlineCtx, .text = args->text, .length = args->length);
}

static int cli_outline_read_run(const CliOutlineCfg *args)
{
    CliDocumentMarks marks;
    const int stored = (args->key != NULL) && cli_document_marks(args->key, &marks);
    if (!stored || (args->path == NULL))
    {
        outline_released();
        return 0;
    }
    // The kept outline is of this text at this serial, and it stays. Where it is of this text at an older serial, a
    // skeleton that refuses keeps it
    const int same_text =
        (s_outline_key[0] != '\0') &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_outline_key, .other = args->key, .cap = sizeof(s_outline_key)});
    if (same_text && (marks.serial == s_outline_serial))
    {
        return 0;
    }
    CliShape shape = {0ULL, 0ULL};
    if (!EMBED_CALL(cli_document_text.shape, CliDocumentTextCfg, .key = args->key, .shape = &shape) ||
        (shape.lines > CLI_OUTLINE_LINES_MAX))
    {
        outline_released();
        return 0;
    }
    // the outline built in a cell of this read, then published sized to its rows
    s_outline = g_platform_guard->temporary_buf_alloc(sizeof(Outline), g_cli_code_owner);
    if (s_outline == NULL)
    {
        outline_released();
        return 0;
    }
    s_outline->count = 0u;
    s_outline->used = 0u;
    s_outline_refused = 0;
    const int read = EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->key,
                                .each = outline_text_read, .context = (void *)args->path);
    if (read && s_outline_refused && same_text)
    {
        // the serial stays, and the next read reads the text again
        g_platform_guard->buf_release(s_outline, g_cli_code_owner);
        s_outline = NULL;
        return 1;
    }
    if (!read)
    {
        outline_released();
    }
    else
    {
        outline_published();
        VerbaLinea key = {s_outline_key, sizeof(s_outline_key), 0ULL};
        mmgr_line_put(&key, args->key);
        (void)mmgr_line_finish(&key);
        s_outline_serial = marks.serial;
    }
    g_platform_guard->buf_release(s_outline, g_cli_code_owner);
    s_outline = NULL;
    return 1;
}

// One cli_outline_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliOutlineCfg *args;
    int out;
} CliOutlineReadJob;

static void cli_outline_read_job(void *context)
{
    CliOutlineReadJob *const job = context;
    job->out = cli_outline_read_run(job->args);
}

int cli_outline_read(const CliOutlineCfg *args)
{
    CliOutlineReadJob job = {args, 0};
    cli_job_ring_run(&s_outline_jobs, cli_outline_read_job, &job);
    return job.out;
}

static unsigned int cli_outline_rows_run(const CliOutlineCfg *args)
{
    (void)args;
    return s_outline_count;
}

// One cli_outline_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliOutlineCfg *args;
    unsigned int out;
} CliOutlineRowsJob;

static void cli_outline_rows_job(void *context)
{
    CliOutlineRowsJob *const job = context;
    job->out = cli_outline_rows_run(job->args);
}

unsigned int cli_outline_rows(const CliOutlineCfg *args)
{
    CliOutlineRowsJob job = {args, 0};
    cli_job_ring_run(&s_outline_jobs, cli_outline_rows_job, &job);
    return job.out;
}

static int cli_outline_row_run(const CliOutlineCfg *args)
{
    if (args->at >= s_outline_count)
    {
        return 0;
    }
    OutlineRow row;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_outline_cell, .offset = (embed_word)args->at * sizeof(row), .dst = &row, .bytes = sizeof(row)});
    {
        const unsigned long long text_read =
            (row.length < ((sizeof(args->row->name)) - 1ULL)) ? row.length : ((sizeof(args->row->name)) - 1ULL);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_outline_cell,
                                .offset = (embed_word)(s_outline_text_at + row.name),
                                .dst = args->row->name,
                                .bytes = (embed_word)text_read});
        args->row->name[text_read] = '\0';
    }
    // the type ends in the text: its bytes are those before the end
    const embed_word type_length = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = s_outline_cell, .offset = (embed_word)(s_outline_text_at + row.type)});
    {
        const unsigned long long text_read =
            (type_length < ((sizeof(args->row->type)) - 1ULL)) ? type_length : ((sizeof(args->row->type)) - 1ULL);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_outline_cell,
                                .offset = (embed_word)(s_outline_text_at + row.type),
                                .dst = args->row->type,
                                .bytes = (embed_word)text_read});
        args->row->type[text_read] = '\0';
    }
    args->row->length = row.length;
    args->row->line = row.line;
    args->row->depth = row.depth;
    return 1;
}

// One cli_outline_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliOutlineCfg *args;
    int out;
} CliOutlineRowJob;

static void cli_outline_row_job(void *context)
{
    CliOutlineRowJob *const job = context;
    job->out = cli_outline_row_run(job->args);
}

int cli_outline_row(const CliOutlineCfg *args)
{
    CliOutlineRowJob job = {args, 0};
    cli_job_ring_run(&s_outline_jobs, cli_outline_row_job, &job);
    return job.out;
}
