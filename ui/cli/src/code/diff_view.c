// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diff_view.c: the open view as the window reads it. That is its options, from the settings and saved to them, and its
// rows. Also the step from change to change, by a binary search over the changes' first rows, and its sentences. This
// file also opens the view and lays it out
#include "diff_view.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/document.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/text/messages/messages.h"
#include "../editor/files.h"
#include "../editor/history.h"
#include "git.h"
#include "git_work.h"

// no line on a row's side, and the max bytes of the where sentence with its end
#define CLI_DIFF_VIEW_NONE 0xffffffffu
#define CLI_DIFF_VIEW_WHERE_MAX 48u

// A row as the view lays it out: the left line's number and the right's, CLI_DIFF_VIEW_NONE where the side has none.
// Also what it is, and how many right lines are above it. That count rises with the rows, for a binary search by the
// right side
typedef struct
{
    unsigned int left;
    unsigned int right;
    unsigned int type;
    unsigned int right_at;
} CliDiffViewLaid;

// the max bytes of the bar's label, of the sides sentence, and of the sentence for two texts that do not differ. Each
// counts its end
#define CLI_DIFF_VIEW_LABEL_MAX ((2u * PATH_MAX_LEN) + 8u)
#define CLI_DIFF_VIEW_SIDES_MAX ((2u * PATH_MAX_LEN) + (2u * NAME_MAX_LEN) + 64u)
#define CLI_DIFF_VIEW_SAME_MAX 128u

// One side's lines as the view keeps them: the places of its starts, its lengths and its units in the lines cell. Also
// how many lines and how many units
typedef struct
{
    unsigned long long start_at;
    unsigned long long length_at;
    unsigned long long unit_at;
    unsigned int lines;
    unsigned long long used;
} CliDiffViewSide;

// The open view. The source, the tree, the paths and the commits in the view's own bytes, each with its end. Also
// whether the caller gave the second path and the commits. Then the clipboard's text in a movable cell of its bytes.
// The bar's label, the sides sentence and the sentence for two texts that do not differ go in the view's own bytes.
//
// The two texts' lines go in one movable cell, each side's starts and lengths then its units, read by copy. The rows go
// in one movable cell, with the changes' first rows after them, sorted, read by copy. Beside the cells: how many rows
// and changes, and the change that the view is at. Also whether a view is open, whether the two texts were too far
// apart, and the two options. Then the where sentence with its bytes.
//
// Last, how many times the code released a view. Each open and close releases one, and the count stays across the
// release as the options do
typedef struct
{
    unsigned int source;
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char other_path[PATH_MAX_LEN];
    int has_other_path;
    char id[NAME_MAX_LEN];
    int has_id;
    char other_id[NAME_MAX_LEN];
    int has_other_id;
    const CarcerMovableEntry *text_cell;
    unsigned long long size;
    unsigned long long at_ms;
    char label[CLI_DIFF_VIEW_LABEL_MAX];
    unsigned long long label_length;
    char sides[CLI_DIFF_VIEW_SIDES_MAX];
    unsigned long long sides_length;
    char same[CLI_DIFF_VIEW_SAME_MAX];
    unsigned long long same_length;
    const CarcerMovableEntry *lines_cell;
    CliDiffViewSide left;
    CliDiffViewSide right;
    const CarcerMovableEntry *rows_cell;
    unsigned long long change_row_at;
    unsigned int rows;
    unsigned int changes;
    unsigned int change_at;
    int open;
    int refused;
    int space;
    int structure;
    char where[CLI_DIFF_VIEW_WHERE_MAX];
    unsigned long long where_length;
    unsigned long long released;
} CliDiffView;

// the place of the row `at_`'s record in the rows cell
#define CLI_DIFF_VIEW_ROW_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliDiffViewLaid))

// `run` with `context` run as one job of the view, after the jobs pushed before it, and returned from as it ends. Only
// a job reads and writes the view (diff_view.c)
static void cli_diff_view_jobs_run(void (*run)(void *context), void *context);

// the where sentence written for the change the view is at, empty while none differ (diff_view.c)
static void cli_diff_view_where_written(const CliDiffViewAtRowLengthCfg *args);

static CliDiffView s_cli_diff_view;

// the settings the options are under and the words each reads while on and while off, as the page stores them
#define DIFF_VIEW_SPACE_KEY "diff-space"
#define DIFF_VIEW_SPACE_ON "aside"
#define DIFF_VIEW_SPACE_OFF "displayed"
#define DIFF_VIEW_STRUCTURE_KEY "diff-structure"
#define DIFF_VIEW_STRUCTURE_ON "on"

// the boxes' words and the sentence for two texts the diff will not set side by side, as the page shows them
#define DIFF_VIEW_SPACE_WORDS command_line_message("diff-view.ignore-whitespace")
#define DIFF_VIEW_STRUCTURE_WORDS command_line_message("diff-view.compare-structure")
#define DIFF_VIEW_FAR command_line_message("diff-view.too-different")

typedef struct
{
    const StateEntries *entries;
    const char *key;
    const char *value;
    unsigned int at;
    CliDiffViewLaid *arranged;
    const CliDiffViewSide *side;
    unsigned int line;
    unsigned short *units_out;
} DiffViewOptionCtx;

// whether the setting `key` among the settings `entries` reads `value`
EMBED_INLINE int setting_is(const DiffViewOptionCtx *args)
{
    char read_text[64];
    const char *const read = state_entry_value(&(StateEntryCfg){
        .entries = args->entries, .key = args->key, .out = read_text, .capacity = EMBED_SIZEOF(read_text)});
    return (read != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = read, .other = args->value, .cap = 16ULL});
}

// the first row whose right lines above it are at least `at`, by a binary search over the rows, which rise with them
EMBED_INLINE unsigned int row_at_right(const DiffViewOptionCtx *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    unsigned int low = 0u;
    unsigned int high = view->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliDiffViewLaid positioned;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_diff_view.rows_cell,
                                                                     .offset = CLI_DIFF_VIEW_ROW_AT(middle),
                                                                     .dst = &positioned,
                                                                     .bytes = EMBED_SIZEOF(positioned)});
        if (positioned.right_at < args->at)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return (low < view->rows) ? low : ((view->rows != 0u) ? view->rows - 1u : 0u);
}

static void cli_diff_view_where_written(const CliDiffViewAtRowLengthCfg *args)
{
    (void)args;
    CliDiffView *const view = &s_cli_diff_view;
    VerbaLinea where = {view->where, EMBED_SIZEOF(view->where), 0ULL};
    if (view->changes != 0u)
    {
        mmgr_line_put(&where, "change ");
        mmgr_line_decimal(&where, view->change_at + 1u, 1u);
        mmgr_line_put(&where, " of ");
        mmgr_line_decimal(&where, view->changes, 1u);
    }
    view->where_length = mmgr_line_finish(&where);
}

static void cli_diff_view_option_begin_run(const CliDiffViewOptionOnCfg *args)
{
    s_cli_diff_view.space = EMBED_CALL(setting_is, DiffViewOptionCtx, .entries = args->entries,
                                       .key = DIFF_VIEW_SPACE_KEY, .value = DIFF_VIEW_SPACE_ON);
    s_cli_diff_view.structure = EMBED_CALL(setting_is, DiffViewOptionCtx, .entries = args->entries,
                                           .key = DIFF_VIEW_STRUCTURE_KEY, .value = DIFF_VIEW_STRUCTURE_ON);
}

// One cli_diff_view_option_begin as a job: what the caller asks
typedef struct
{
    const CliDiffViewOptionOnCfg *args;
} CliDiffViewOptionBeginJob;

static void cli_diff_view_option_begin_job(void *context)
{
    const CliDiffViewOptionBeginJob *const job = context;
    cli_diff_view_option_begin_run(job->args);
}

void cli_diff_view_option_begin(const CliDiffViewOptionOnCfg *args)
{
    CliDiffViewOptionBeginJob job = {args};
    cli_diff_view_jobs_run(cli_diff_view_option_begin_job, &job);
}

static void cli_diff_view_option_get_run(const CliDiffViewOptionOnCfg *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    const int space = args->option == CLI_DIFF_VIEW_SPACE;
    *args->on_out = space ? view->space : view->structure;
    *args->enabled_out = space && !view->structure;
}

// One cli_diff_view_option_get as a job: what the caller asks
typedef struct
{
    const CliDiffViewOptionOnCfg *args;
} CliDiffViewOptionGetJob;

static void cli_diff_view_option_get_job(void *context)
{
    const CliDiffViewOptionGetJob *const job = context;
    cli_diff_view_option_get_run(job->args);
}

void cli_diff_view_option_get(const CliDiffViewOptionOnCfg *args)
{
    CliDiffViewOptionGetJob job = {args};
    cli_diff_view_jobs_run(cli_diff_view_option_get_job, &job);
}

// the lines of the open view compared again, and its rows laid again (below). 1, or 0 where the cells cannot meet it
static int cli_diff_view_compared_again(void);

static unsigned int cli_diff_view_option_toggle_run(const CliDiffViewOptionOnCfg *args)
{
    CliDiffView *const view = &s_cli_diff_view;
    if ((args->option != CLI_DIFF_VIEW_SPACE) || view->structure)
    {
        return args->at;
    }
    view->space = !view->space;
    char folder[PATH_MAX_LEN];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        (void)state_value_save(&(StateValueCfg){.folder = folder,
                                                .key = DIFF_VIEW_SPACE_KEY,
                                                .value = view->space ? DIFF_VIEW_SPACE_ON : DIFF_VIEW_SPACE_OFF,
                                                .err_msg = &err_msg});
    }
    if (!view->open)
    {
        return args->at;
    }
    // the right line the row `at` is at, which the row positioned again at that line is for
    CliDiffViewLaid positioned = {0};
    if (args->at < view->rows)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_diff_view.rows_cell,
                                                                     .offset = CLI_DIFF_VIEW_ROW_AT(args->at),
                                                                     .dst = &positioned,
                                                                     .bytes = EMBED_SIZEOF(positioned)});
    }
    const unsigned int right_at = (args->at < view->rows) ? positioned.right_at : 0u;
    if (!cli_diff_view_compared_again())
    {
        return 0u;
    }
    return EMBED_CALL(row_at_right, DiffViewOptionCtx, .at = right_at);
}

// One cli_diff_view_option_toggle as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewOptionOnCfg *args;
    unsigned int out;
} CliDiffViewOptionToggleJob;

static void cli_diff_view_option_toggle_job(void *context)
{
    CliDiffViewOptionToggleJob *const job = context;
    job->out = cli_diff_view_option_toggle_run(job->args);
}

unsigned int cli_diff_view_option_toggle(const CliDiffViewOptionOnCfg *args)
{
    CliDiffViewOptionToggleJob job = {args, 0};
    cli_diff_view_jobs_run(cli_diff_view_option_toggle_job, &job);
    return job.out;
}

static unsigned int cli_diff_view_rows_run(const CliDiffViewAtRowLengthCfg *args)
{
    (void)args;
    return s_cli_diff_view.rows;
}

// One cli_diff_view_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    unsigned int out;
} CliDiffViewRowsJob;

static void cli_diff_view_rows_job(void *context)
{
    CliDiffViewRowsJob *const job = context;
    job->out = cli_diff_view_rows_run(job->args);
}

unsigned int cli_diff_view_rows(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewRowsJob job = {args, 0};
    cli_diff_view_jobs_run(cli_diff_view_rows_job, &job);
    return job.out;
}

// One cli_diff_view_changes as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    unsigned long long out;
} CliDiffViewChangesJob;

static void cli_diff_view_changes_job(void *context)
{
    CliDiffViewChangesJob *const job = context;
    job->out = s_cli_diff_view.released;
}

unsigned long long cli_diff_view_changes(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewChangesJob job = {args, 0ULL};
    cli_diff_view_jobs_run(cli_diff_view_changes_job, &job);
    return job.out;
}

static int cli_diff_view_row_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    if (args->at >= view->rows)
    {
        return 0;
    }
    CliDiffViewLaid positioned;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_diff_view.rows_cell,
                                                                 .offset = CLI_DIFF_VIEW_ROW_AT(args->at),
                                                                 .dst = &positioned,
                                                                 .bytes = EMBED_SIZEOF(positioned)});
    CliDiffViewRow *const row = args->row;
    *row = (CliDiffViewRow){0};
    row->type = positioned.type;
    row->has_left = positioned.left != CLI_DIFF_VIEW_NONE;
    row->has_right = positioned.right != CLI_DIFF_VIEW_NONE;
    row->left_units = row->left_units_copied;
    row->right_units = row->right_units_copied;
    if (row->has_left)
    {
        row->left_line = positioned.left;
        // the line's start and length among its side's lines, then its units, as many as a row holds
        unsigned long long left_start = 0ULL;
        unsigned long long left_length = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell,
            .offset = (&view->left)->start_at + ((unsigned long long)positioned.left * EMBED_SIZEOF(left_start)),
            .dst = &left_start,
            .bytes = EMBED_SIZEOF(left_start)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell,
            .offset = (&view->left)->length_at + ((unsigned long long)positioned.left * EMBED_SIZEOF(left_length)),
            .dst = &left_length,
            .bytes = EMBED_SIZEOF(left_length)});
        row->left_count = (left_length < CLI_DIFF_VIEW_ROW_UNITS) ? left_length : CLI_DIFF_VIEW_ROW_UNITS;
        if (row->left_count != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_diff_view.lines_cell,
                                    .offset = (&view->left)->unit_at + (left_start * EMBED_SIZEOF(unsigned short)),
                                    .dst = row->left_units_copied,
                                    .bytes = row->left_count * EMBED_SIZEOF(unsigned short)});
        }
    }
    if (row->has_right)
    {
        row->right_line = positioned.right;
        // the line's start and length among its side's lines, then its units, as many as a row holds
        unsigned long long right_start = 0ULL;
        unsigned long long right_length = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell,
            .offset = (&view->right)->start_at + ((unsigned long long)positioned.right * EMBED_SIZEOF(right_start)),
            .dst = &right_start,
            .bytes = EMBED_SIZEOF(right_start)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell,
            .offset = (&view->right)->length_at + ((unsigned long long)positioned.right * EMBED_SIZEOF(right_length)),
            .dst = &right_length,
            .bytes = EMBED_SIZEOF(right_length)});
        row->right_count = (right_length < CLI_DIFF_VIEW_ROW_UNITS) ? right_length : CLI_DIFF_VIEW_ROW_UNITS;
        if (row->right_count != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_diff_view.lines_cell,
                                    .offset = (&view->right)->unit_at + (right_start * EMBED_SIZEOF(unsigned short)),
                                    .dst = row->right_units_copied,
                                    .bytes = row->right_count * EMBED_SIZEOF(unsigned short)});
        }
    }
    return 1;
}

// One cli_diff_view_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    int out;
} CliDiffViewRowJob;

static void cli_diff_view_row_job(void *context)
{
    CliDiffViewRowJob *const job = context;
    job->out = cli_diff_view_row_run(job->args);
}

int cli_diff_view_row(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewRowJob job = {args, 0};
    cli_diff_view_jobs_run(cli_diff_view_row_job, &job);
    return job.out;
}

unsigned int cli_diff_view_marks(const CliDiffViewAtRowLengthCfg *args)
{
    (void)args;
    return 0u;
}

static unsigned int cli_diff_view_step_run(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffView *const view = &s_cli_diff_view;
    if (view->changes == 0u)
    {
        return 0u;
    }
    if (args->direction > 0)
    {
        view->change_at = (view->change_at + 1u) % view->changes;
    }
    else if (args->direction < 0)
    {
        view->change_at = (view->change_at + view->changes - 1u) % view->changes;
    }
    else
    {
        // the last change whose first row is at max `at`, the first where none is
        unsigned int low = 0u;
        unsigned int high = view->changes;
        while ((high - low) > 1u)
        {
            const unsigned int middle = low + ((high - low) / 2u);
            unsigned int change_row = 0u;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = s_cli_diff_view.rows_cell,
                .offset = s_cli_diff_view.change_row_at + ((unsigned long long)middle * EMBED_SIZEOF(change_row)),
                .dst = &change_row,
                .bytes = EMBED_SIZEOF(change_row)});
            if (change_row <= args->at)
            {
                low = middle;
            }
            else
            {
                high = middle;
            }
        }
        view->change_at = low;
    }
    cli_diff_view_where_written(args);
    unsigned int change_row = 0u;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_cli_diff_view.rows_cell,
        .offset = s_cli_diff_view.change_row_at + ((unsigned long long)view->change_at * EMBED_SIZEOF(change_row)),
        .dst = &change_row,
        .bytes = EMBED_SIZEOF(change_row)});
    return change_row;
}

// One cli_diff_view_step as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    unsigned int out;
} CliDiffViewStepJob;

static void cli_diff_view_step_job(void *context)
{
    CliDiffViewStepJob *const job = context;
    job->out = cli_diff_view_step_run(job->args);
}

unsigned int cli_diff_view_step(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewStepJob job = {args, 0};
    cli_diff_view_jobs_run(cli_diff_view_step_job, &job);
    return job.out;
}

_Static_assert(CLI_DIFF_VIEW_TEXT_MAX >= CLI_DIFF_VIEW_SIDES_MAX, "the sides' sentence fits a caller's text");
_Static_assert(CLI_DIFF_VIEW_TEXT_MAX >= CLI_DIFF_VIEW_LABEL_MAX, "the label fits a caller's text");
_Static_assert(CLI_DIFF_VIEW_TEXT_MAX >= CLI_DIFF_VIEW_SAME_MAX, "the same sentence fits a caller's text");
_Static_assert(CLI_DIFF_VIEW_TEXT_MAX >= CLI_DIFF_VIEW_WHERE_MAX, "the where sentence fits a caller's text");

// the `length` bytes of `text` copied into the caller's `text_out` with a zero after them, and the length into
// `length_out`. Returns `text_out`
EMBED_INLINE const char *diff_view_text_copied(const CliDiffViewAtRowLengthCfg *args, const char *text,
                                               unsigned long long length)
{
    memor.cpy(&(MemoriaCfg){.dst = args->text_out, .src = text, .bytes = (embed_word)length});
    args->text_out[length] = '\0';
    *args->length_out = length;
    return args->text_out;
}

static const char *cli_diff_view_where_run(const CliDiffViewAtRowLengthCfg *args)
{
    return diff_view_text_copied(args, s_cli_diff_view.where, s_cli_diff_view.where_length);
}

// One cli_diff_view_where as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    const char *out;
} CliDiffViewWhereJob;

static void cli_diff_view_where_job(void *context)
{
    CliDiffViewWhereJob *const job = context;
    job->out = cli_diff_view_where_run(job->args);
}

const char *cli_diff_view_where(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewWhereJob job = {args, EMBED_NULL};
    cli_diff_view_jobs_run(cli_diff_view_where_job, &job);
    return job.out;
}

static const char *cli_diff_view_bar_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    switch (args->part)
    {
    case CLI_DIFF_VIEW_BAR_LABEL:
        return diff_view_text_copied(args, view->label, view->open ? view->label_length : 0ULL);
    case CLI_DIFF_VIEW_BAR_SIDES:
        return diff_view_text_copied(args, view->sides, view->open ? view->sides_length : 0ULL);
    case CLI_DIFF_VIEW_BAR_SPACE:
        return diff_view_text_copied(args, DIFF_VIEW_SPACE_WORDS,
                                     cellul.len(&(CatenaFinitaCfg){.src = DIFF_VIEW_SPACE_WORDS, .cap = 256ULL}));
    case CLI_DIFF_VIEW_BAR_PATH:
        // a file's changes against its last commit have the file on the right, which a review comment marks
        return diff_view_text_copied(
            args, view->path,
            (view->open && (view->source == CLI_DIFF_VIEW_HEAD))
                ? cellul.len(&(CatenaFinitaCfg){.src = view->path, .cap = EMBED_SIZEOF(view->path)})
                : 0ULL);
    default:
        return diff_view_text_copied(args, DIFF_VIEW_STRUCTURE_WORDS,
                                     cellul.len(&(CatenaFinitaCfg){.src = DIFF_VIEW_STRUCTURE_WORDS, .cap = 256ULL}));
    }
}

// One cli_diff_view_bar as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    const char *out;
} CliDiffViewBarJob;

static void cli_diff_view_bar_job(void *context)
{
    CliDiffViewBarJob *const job = context;
    job->out = cli_diff_view_bar_run(job->args);
}

const char *cli_diff_view_bar(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewBarJob job = {args, EMBED_NULL};
    cli_diff_view_jobs_run(cli_diff_view_bar_job, &job);
    return job.out;
}

const char *cli_diff_view_summary(const CliDiffViewAtRowLengthCfg *args)
{
    return diff_view_text_copied(args, "", 0ULL);
}

static const char *cli_diff_view_empty_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    if (view->open && view->refused)
    {
        return diff_view_text_copied(args, DIFF_VIEW_FAR,
                                     cellul.len(&(CatenaFinitaCfg){.src = DIFF_VIEW_FAR, .cap = POOL_BYTES}));
    }
    if (view->open && (view->changes == 0u))
    {
        return diff_view_text_copied(args, view->same, view->same_length);
    }
    return diff_view_text_copied(args, "", 0ULL);
}

// One cli_diff_view_empty as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewAtRowLengthCfg *args;
    const char *out;
} CliDiffViewEmptyJob;

static void cli_diff_view_empty_job(void *context)
{
    CliDiffViewEmptyJob *const job = context;
    job->out = cli_diff_view_empty_run(job->args);
}

const char *cli_diff_view_empty(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewEmptyJob job = {args, EMBED_NULL};
    cli_diff_view_jobs_run(cli_diff_view_empty_job, &job);
    return job.out;
}

// The view, opened from its source. The code copies the sources into the view's own bytes with the
// bar's label and the sides sentence. Also the sentence for two texts that do not differ, and the clipboard's text into
// a movable cell. It reads each side's text. A file's comes from the open view on it, else from the file under a key of
// the view's own for the read alone. A commit's, the last commit's or a snapshot's text comes from git or the history
// into a cell of the read alone.
//
// The code lays each side as lines of units in a cell of the read alone. It compares the lines, with white space set
// aside where the option is on. It lays the changes that the diff passes into a cell of the read alone. It lays the
// rows from them into a cell of the read alone, with the changes' first rows after them. Then it writes the lines and
// the rows each once into a movable cell of the view

// the max bytes that a text read from git or the history may take. Also the start of the key that a file goes under for
// the view alone. Also a commit's id as its bar shows it, and the max bytes of the bar's sentences
#define DIFF_VIEW_TEXT_MAX (1ULL << 20u)
#define DIFF_VIEW_KEY "diff:"
#define DIFF_VIEW_SHORT_ID 7ULL
#define DIFF_VIEW_SENTENCE_MAX ((4ULL * PATH_MAX_LEN) + (4ULL * NAME_MAX_LEN) + 256ULL)

// the max bytes of one side of the sides sentence: a short id, and the name of who made the commit
#define DIFF_VIEW_SIDE_MAX (NAME_MAX_LEN + 64u)

// The jobs of the view, on a claim and job ring of their own. Only a job reads and writes the view
static JobRing s_diff_view_jobs = JOB_RING_INIT(s_diff_view_jobs);

static void cli_diff_view_jobs_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_diff_view_jobs, run, context);
}

// A side as the code reads it: the key that its text is under, else `size` bytes of `text`, none where `absent`. Also
// whether the key is the view's own, let go once the code lays the side out. Also the cell of the read alone that its
// text is in
typedef struct
{
    const char *key;
    const char *text;
    unsigned long long size;
    int absent;
    int own;
    char *scratch;
    char keyed[PATH_MAX_LEN + EMBED_SIZEOF(DIFF_VIEW_KEY)];
} DiffViewSide;

// What git reads for a comparison. The older of two commits is `id` where `older` is 1. The left and the right side of
// the sides sentence come next, each a commit or a parent, empty where the source has none. Then the text of each side
// that git has, the older side first, `size` bytes in a movable cell. `read` is 1 where git has the text, and an empty
// text has no cell
typedef struct
{
    int older;
    char left[DIFF_VIEW_SIDE_MAX];
    char right[DIFF_VIEW_SIDE_MAX];
    const CarcerMovableEntry *text_cell[2];
    unsigned long long size[2];
    int read[2];
} DiffViewGit;

// A comparison that a caller asks for: its source, the tree, the file, and the commits
typedef struct
{
    unsigned int source;
    char root[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char id[NAME_MAX_LEN];
    char other_id[NAME_MAX_LEN];
} DiffViewAsk;

// The read of git for a comparison. While `work` goes on, the worker alone uses `ask`, `git`, `gathered`, `why` and
// `why_length`. The window's thread alone uses the rest: the ask that takes the place of the one that goes on, and
// whether one waits. `here` is 1 where the window's thread did the read, because no worker runs. `passed` is 1 where a
// comparison that needs no git opened after the ask
typedef struct
{
    CliGitWork work;
    DiffViewAsk ask;
    DiffViewGit git;
    int gathered;
    char why[ERR_MSG_MAX_LEN];
    unsigned long long why_length;
    DiffViewAsk next;
    int waits;
    int here;
    int passed;
} DiffViewRead;

static DiffViewRead s_diff_read;

// The changes that the diff passes: four numbers each, the newer text's first line and the line after its last, then
// the older's. Also how many, and how many fit
typedef struct
{
    unsigned int *hunk;
    unsigned int hunks;
    unsigned int capacity;
} DiffViewHunks;

typedef struct
{
    const CliDiffViewSourceErrMsgCfg *source;
    DiffViewSide *side;
    const char *path;
    const char *id;
    const char *other;
    const char *root;
    const char *const *request;
    unsigned int count;
    VerbaLinea *out;
    VerbaLinea *err_msg;
    Lines *lines;
    const Lines *lines_read;
    unsigned char **cell_out;
    unsigned int file;
    int on;
    char *dst;
    unsigned long long capacity;
    CliDiffViewSide *side_out;
    unsigned long long *offset;
    const CarcerMovableEntry *cell;
    DiffViewGit *git_out;
    const DiffViewGit *git;
    unsigned int at;
} DiffViewCtx;

// the movable cell `cell` of the view released where one is
EMBED_INLINE void cell_released(const DiffViewCtx *args)
{
    if (args->cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(args->cell, g_diff_view_owner);
    }
}

// every cell of the open view released, none open
EMBED_INLINE void view_released(const DiffViewCtx *args)
{
    (void)args;
    EMBED_CALL(cell_released, DiffViewCtx, .cell = s_cli_diff_view.text_cell);
    EMBED_CALL(cell_released, DiffViewCtx, .cell = s_cli_diff_view.lines_cell);
    EMBED_CALL(cell_released, DiffViewCtx, .cell = s_cli_diff_view.rows_cell);
    const int space = s_cli_diff_view.space;
    const int structure = s_cli_diff_view.structure;
    const unsigned long long released = s_cli_diff_view.released;
    memor.set(&(MemoriaCfg){.dst = &s_cli_diff_view, .val = 0, .bytes = EMBED_SIZEOF(s_cli_diff_view)});
    s_cli_diff_view.space = space;
    s_cli_diff_view.structure = structure;
    s_cli_diff_view.released = released + 1ULL;
}

// the bytes of `path`, none for EMBED_NULL
EMBED_INLINE unsigned long long text_bytes(const DiffViewCtx *args)
{
    return (args->path != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}) : 0ULL;
}

// the text `path` retained in `dst` of `capacity` bytes with its end, cut to fit, empty for EMBED_NULL: its bytes
// retained
EMBED_INLINE unsigned long long text_retained(const DiffViewCtx *args)
{
    VerbaLinea line = {args->dst, args->capacity, 0ULL};
    if (args->path != EMBED_NULL)
    {
        mmgr_line_put(&line, args->path);
    }
    if (!mmgr_line_ok(&line))
    {
        line.at = args->capacity - 1ULL;
    }
    args->dst[line.at] = '\0';
    return line.at;
}

// a commit `id` as the bar shows it after `out`: its short id, and who made it where git reads it
EMBED_INLINE void commit_by(const DiffViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(text_bytes, DiffViewCtx, .path = args->id);
    char author[NAME_MAX_LEN];
    char subject[ERR_MSG_MAX_LEN];
    VerbaLinea author_line = {author, EMBED_SIZEOF(author), 0ULL};
    VerbaLinea subject_line = {subject, EMBED_SIZEOF(subject), 0ULL};
    const int by = EMBED_CALL(cli_git_root_id.new_by, CliGitRootIdCfg, .root = args->root, .id = args->id,
                              .name_verba_linea_pointer = &author_line, .subject = &subject_line) &&
                   mmgr_line_ok(&author_line) && (author_line.at != 0ULL);
    command_line_message_put(
        &(MessageCfg){.id = by ? "diff-view-open.commit-by" : "diff-view-open.commit",
                      .out = args->out,
                      .names = (const char *const[]){"commit", "author"},
                      .values = (const char *const[]){args->id, author},
                      .sizes = (const unsigned long long[]){(length < DIFF_VIEW_SHORT_ID) ? length : DIFF_VIEW_SHORT_ID,
                                                            by ? author_line.at : 0ULL},
                      .count = 2u});
}

// git run at `root` with the words of `request`, `count` of them, its words into `out`: 1, or 0 where git refuses
EMBED_INLINE int git_asked(const DiffViewCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(cli_git_root_out_count_err_msg.run, CliGitRootOutCountErrMsgCfg, .root = args->root,
                      .out = args->out, .count = args->count, .err_msg = &err_msg, .request = args->request);
}

// the first parent of commit `id` as the bar shows it after `out`, its short id, or `nothing` where it has none
EMBED_INLINE void parent_put(const DiffViewCtx *args)
{
    char parent[NAME_MAX_LEN];
    VerbaLinea parent_line = {parent, EMBED_SIZEOF(parent), 0ULL};
    mmgr_line_put(&parent_line, args->id);
    mmgr_line_ch(&parent_line, '^');
    char answer[NAME_MAX_LEN];
    VerbaLinea answer_line = {answer, EMBED_SIZEOF(answer), 0ULL};
    const char *const request[3] = {"rev-parse", "--short=7", parent};
    const int found =
        (mmgr_line_finish(&parent_line) != 0ULL) &&
        EMBED_CALL(git_asked, DiffViewCtx, .root = args->root, .out = &answer_line, .request = request, .count = 3u) &&
        mmgr_line_ok(&answer_line);
    const unsigned long long answered = found ? answer_line.at : 0ULL;
    const unsigned long long length =
        answered - cellul.span_last(&(CatenaFinitaCfg){.src = answer, .cap = answered, .other = "\r\n"});
    if (length == 0ULL)
    {
        mmgr_line_put(args->out, command_line_message("diff-view-open.nothing"));
        return;
    }
    mmgr_line_put_n(args->out, answer, length);
}

// whether commit `id` is among the commits before commit `other`, which sets it on the left
EMBED_INLINE int commit_older(const DiffViewCtx *args)
{
    char answer[NAME_MAX_LEN];
    VerbaLinea answer_line = {answer, EMBED_SIZEOF(answer), 0ULL};
    const char *const request[4] = {"merge-base", "--is-ancestor", args->id, args->other};
    return EMBED_CALL(git_asked, DiffViewCtx, .root = args->root, .out = &answer_line, .request = request, .count = 4u);
}

// a snapshot's moment `file`, its milliseconds read from `source`, after `out` as YYYY-MM-DD HH:MM in the machine's
// zone
EMBED_INLINE void stamp_put(const DiffViewCtx *args)
{
    Civil civil;
    // the milliseconds since 1970 of a snapshot are far inside what a long long counts in seconds
    EMBED_CALL(clock_civil, ClockCivilCtx, .seconds = (long long)(args->source->at_ms / 1000ULL), .civil_out = &civil);
    mmgr_line_decimal(args->out, civil.year, 4u);
    mmgr_line_ch(args->out, '-');
    mmgr_line_decimal(args->out, civil.month, 2u);
    mmgr_line_ch(args->out, '-');
    mmgr_line_decimal(args->out, civil.day, 2u);
    mmgr_line_ch(args->out, ' ');
    mmgr_line_decimal(args->out, civil.hour, 2u);
    mmgr_line_ch(args->out, ':');
    mmgr_line_decimal(args->out, civil.minute, 2u);
}

// the bar's label, the sides sentence and the sentence for texts that do not differ, written for `source` and `path`.
// Each ends with a 0, one after another, into `out`. The commits in them come from `git`
EMBED_INLINE void sentences_written(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    VerbaLinea *const out = args->out;
    mmgr_line_put(out, args->path);
    if (source->source == CLI_DIFF_VIEW_FILES)
    {
        mmgr_line_put(out, " \xc2\xb7 ");
        mmgr_line_put(out, source->other_path);
    }
    mmgr_line_ch(out, '\0');
    // the left side and the right side of the sides sentence, each a commit, a parent or a moment of a save
    char left[DIFF_VIEW_SIDE_MAX];
    char right[DIFF_VIEW_SIDE_MAX];
    VerbaLinea left_line = {left, EMBED_SIZEOF(left), 0ULL};
    VerbaLinea right_line = {right, EMBED_SIZEOF(right), 0ULL};
    const char *sides = EMBED_NULL;
    const char *same = "diff-view-open.texts-same";
    switch (source->source)
    {
    case CLI_DIFF_VIEW_HEAD:
        sides = "diff-view-open.last-commit-then-working";
        same = "diff-view-open.no-changes-since-commit";
        break;
    case CLI_DIFF_VIEW_COMMIT:
        mmgr_line_put(&left_line, args->git->left);
        sides = "diff-view-open.commit-then-working";
        break;
    case CLI_DIFF_VIEW_COMMITS:
    case CLI_DIFF_VIEW_PARENT:
        mmgr_line_put(&left_line, args->git->left);
        mmgr_line_put(&right_line, args->git->right);
        sides = "diff-view-open.then";
        break;
    case CLI_DIFF_VIEW_CLIPBOARD:
        sides = "diff-view-open.clipboard-then-file";
        break;
    case CLI_DIFF_VIEW_FILES:
        // the label names the two files in their order already, and the sides sentence is empty
        break;
    default:
        EMBED_CALL(stamp_put, DiffViewCtx, .out = &left_line, .source = source);
        sides = "diff-view-open.save-then-working";
        same = "diff-view-open.no-change-since-save";
        break;
    }
    (void)mmgr_line_finish(&left_line);
    (void)mmgr_line_finish(&right_line);
    if (sides != EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = sides,
                                               .out = out,
                                               .names = (const char *const[]){"left", "right"},
                                               .values = (const char *const[]){left, right},
                                               .count = 2u});
    }
    mmgr_line_ch(out, '\0');
    command_line_message_put(&(MessageCfg){.id = same,
                                           .out = out,
                                           .names = (const char *const[]){"left"},
                                           .values = (const char *const[]){left},
                                           .count = 1u});
    mmgr_line_ch(out, '\0');
}

// the sources of `source` with the file `path`, copied into the view's own bytes, with the sentences written into
// `out`, `out->at` bytes. Also the clipboard's text, in a movable cell of the view. Returns 1, or 0 where the cells
// cannot meet it
EMBED_INLINE int sources_copied(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    // the view open before goes before the code copies its sources. A view laid out again passes copies of its own
    EMBED_CALL(view_released, DiffViewCtx, .on = 0);
    CliDiffView *const view = &s_cli_diff_view;
    if (source->size != 0ULL)
    {
        view->text_cell = g_platform_guard->movable_buf_alloc(source->size, g_diff_view_owner);
        if (view->text_cell == EMBED_NULL)
        {
            return 0;
        }
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->text_cell, .offset = 0ULL, .src = source->text, .bytes = source->size});
    }
    view->source = source->source;
    view->size = source->size;
    view->at_ms = source->at_ms;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->root, .capacity = EMBED_SIZEOF(view->root),
                     .path = source->root);
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->path, .capacity = EMBED_SIZEOF(view->path),
                     .path = args->path);
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->other_path, .capacity = EMBED_SIZEOF(view->other_path),
                     .path = source->other_path);
    view->has_other_path = source->other_path != EMBED_NULL;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->id, .capacity = EMBED_SIZEOF(view->id),
                     .path = source->id);
    view->has_id = source->id != EMBED_NULL;
    (void)EMBED_CALL(text_retained, DiffViewCtx, .dst = view->other_id, .capacity = EMBED_SIZEOF(view->other_id),
                     .path = source->other_id);
    view->has_other_id = source->other_id != EMBED_NULL;
    const char *sentence = args->out->out;
    view->label_length = EMBED_CALL(text_retained, DiffViewCtx, .dst = view->label,
                                    .capacity = EMBED_SIZEOF(view->label), .path = sentence);
    sentence += EMBED_CALL(text_bytes, DiffViewCtx, .path = sentence) + 1ULL;
    view->sides_length = EMBED_CALL(text_retained, DiffViewCtx, .dst = view->sides,
                                    .capacity = EMBED_SIZEOF(view->sides), .path = sentence);
    sentence += EMBED_CALL(text_bytes, DiffViewCtx, .path = sentence) + 1ULL;
    view->same_length = EMBED_CALL(text_retained, DiffViewCtx, .dst = view->same, .capacity = EMBED_SIZEOF(view->same),
                                   .path = sentence);
    return 1;
}

// the side of the file `path` as it is. That is the open view's text where one is open on it, else the file stored
// under a key of the view's own. Else an empty text where the code cannot read it
EMBED_INLINE void file_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    const unsigned int views = editor_view_count();
    char open[PATH_MAX_LEN];
    for (unsigned int at = 0u; (side->key == EMBED_NULL) && (at < views); at += 1u)
    {
        // the open view's key copied into the side's own buffer
        side->key = (view_path_at(&(ViewAtCfg){.at = at, .path_out = open}) &&
                     cellul.eq(&(CatenaFinitaCfg){.src = open, .other = args->path, .cap = PATH_MAX_LEN}) &&
                     editor_view_key(&(ViewAtCfg){.at = at, .key_out = side->keyed}))
                        ? side->keyed
                        : EMBED_NULL;
    }
    if (side->key != EMBED_NULL)
    {
        return;
    }
    VerbaLinea keyed = {side->keyed, EMBED_SIZEOF(side->keyed), 0ULL};
    mmgr_line_put(&keyed, DIFF_VIEW_KEY);
    mmgr_line_put(&keyed, args->path);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (mmgr_line_finish(&keyed) &&
        (EMBED_CALL(cli_files_opening.open, CliFilesOpenCfg, .root = args->root, .file = args->path, .key = side->keyed,
                    .err_msg = &err_msg) == CLI_FILES_OPEN_WHOLE))
    {
        side->key = side->keyed;
        side->own = 1;
        return;
    }
    side->text = "";
    side->size = 0ULL;
}

// The text of git for the side `at` of a comparison, read into a movable cell of `git_out`. The source `file` says
// which: the file as the last commit has it, as commit `id` has it, or as its first parent has it. 1, or 0 with why in
// `err_msg`, which may be EMBED_NULL
static int git_text_read(const DiffViewCtx *args)
{
    DiffViewGit *const git = args->git_out;
    char *const scratch = g_platform_guard->temporary_buf_alloc(DIFF_VIEW_TEXT_MAX, g_diff_view_owner);
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea out = {scratch, DIFF_VIEW_TEXT_MAX, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea quiet = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != EMBED_NULL) ? args->err_msg : &quiet;
    int read = 0;
    switch (args->file)
    {
    case CLI_DIFF_VIEW_HEAD:
        read = EMBED_CALL(cli_git_root_file_stage.head_text, CliGitRootFileStageCfg, .root = args->root,
                          .file = args->path, .out = &out);
        break;
    case CLI_DIFF_VIEW_PARENT:
        read = EMBED_CALL(cli_git_root_file.text_before, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &out, .err_msg = err_msg, .id = args->id);
        break;
    default:
        read = EMBED_CALL(cli_git_root_file.text_at, CliGitRootFileCfg, .root = args->root, .file = args->path,
                          .out = &out, .err_msg = err_msg, .id = args->id);
        break;
    }
    read = read && mmgr_line_ok(&out);
    if (read && (out.at != 0ULL))
    {
        const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(out.at, g_diff_view_owner);
        read = (cell != EMBED_NULL) &&
               g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = scratch, .bytes = out.at});
        git->text_cell[args->at] = cell;
        git->size[args->at] = out.at;
    }
    git->read[args->at] = read;
    g_platform_guard->buf_release(scratch, g_diff_view_owner);
    return read;
}

// the cells of `git_out` given back, and nothing read in it
static void git_released(const DiffViewCtx *args)
{
    EMBED_CALL(cell_released, DiffViewCtx, .cell = args->git_out->text_cell[0]);
    EMBED_CALL(cell_released, DiffViewCtx, .cell = args->git_out->text_cell[1]);
    memor.set(&(MemoriaCfg){.dst = args->git_out, .val = 0, .bytes = EMBED_SIZEOF(*args->git_out)});
}

// whether git reads a part of a comparison of the source `source`
EMBED_INLINE int git_reads(unsigned int source)
{
    return (source == CLI_DIFF_VIEW_HEAD) || (source == CLI_DIFF_VIEW_COMMIT) || (source == CLI_DIFF_VIEW_COMMITS) ||
           (source == CLI_DIFF_VIEW_PARENT);
}

// All that git has for the comparison `source` of the file `path`, read into `git_out`, which has nothing read. It uses
// no state of the view, and thus a worker can run it. 1, or 0 with why in `err_msg` where the comparison cannot open
static int git_gathered(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    DiffViewGit *const git = args->git_out;
    VerbaLinea left = {git->left, EMBED_SIZEOF(git->left), 0ULL};
    VerbaLinea right = {git->right, EMBED_SIZEOF(git->right), 0ULL};
    int gathered = 1;
    switch (source->source)
    {
    case CLI_DIFF_VIEW_HEAD:
        // a file that the last commit does not have still opens, with no line on the left
        (void)EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 0u, .root = source->root, .path = args->path,
                         .file = CLI_DIFF_VIEW_HEAD);
        break;
    case CLI_DIFF_VIEW_COMMIT:
        gathered =
            EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 0u, .root = source->root, .path = args->path,
                       .id = source->id, .file = CLI_DIFF_VIEW_COMMIT, .err_msg = args->err_msg);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &left, .root = source->root, .id = source->id);
        break;
    case CLI_DIFF_VIEW_COMMITS: {
        git->older =
            EMBED_CALL(commit_older, DiffViewCtx, .root = source->root, .id = source->id, .other = source->other_id);
        const char *const older = git->older ? source->id : source->other_id;
        const char *const newer = git->older ? source->other_id : source->id;
        gathered =
            EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 0u, .root = source->root, .path = args->path,
                       .id = older, .file = CLI_DIFF_VIEW_COMMIT, .err_msg = args->err_msg) &&
            EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 1u, .root = source->root, .path = args->path,
                       .id = newer, .file = CLI_DIFF_VIEW_COMMIT, .err_msg = args->err_msg);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &left, .root = source->root, .id = older);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &right, .root = source->root, .id = newer);
        break;
    }
    case CLI_DIFF_VIEW_PARENT:
        // a file that one of the two does not have still opens, with no line on that side
        (void)EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 0u, .root = source->root, .path = args->path,
                         .id = source->id, .file = CLI_DIFF_VIEW_PARENT);
        (void)EMBED_CALL(git_text_read, DiffViewCtx, .git_out = git, .at = 1u, .root = source->root, .path = args->path,
                         .id = source->id, .file = CLI_DIFF_VIEW_COMMIT);
        EMBED_CALL(parent_put, DiffViewCtx, .out = &left, .root = source->root, .id = source->id);
        EMBED_CALL(commit_by, DiffViewCtx, .out = &right, .root = source->root, .id = source->id);
        break;
    default:
        break;
    }
    (void)mmgr_line_finish(&left);
    (void)mmgr_line_finish(&right);
    return gathered;
}

// the side `at` of the texts that git gave, copied out of its movable cell into a cell of the read alone. 1, or 0 with
// the side absent where git has no text for it
EMBED_INLINE int git_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    const unsigned long long size = args->git->size[args->at];
    side->absent = 1;
    side->scratch =
        args->git->read[args->at] ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_diff_view_owner) : EMBED_NULL;
    if (side->scratch == EMBED_NULL)
    {
        return 0;
    }
    if (size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->git->text_cell[args->at], .dst = side->scratch, .bytes = size});
    }
    side->absent = 0;
    side->text = side->scratch;
    side->size = size;
    return 1;
}

// the side of the open view's snapshot, read from the history into a cell of the read alone. 1, or 0 with the side
// absent and why in `err_msg`
EMBED_INLINE int snapshot_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    side->absent = 1;
    side->scratch = g_platform_guard->temporary_buf_alloc(DIFF_VIEW_TEXT_MAX, g_diff_view_owner);
    VerbaLinea out = {side->scratch, DIFF_VIEW_TEXT_MAX, 0ULL};
    if ((side->scratch == EMBED_NULL) ||
        !EMBED_CALL(cli_history.read, CliHistoryCfg, .root = args->root, .path = args->path, .err_msg = args->err_msg,
                    .out = &out, .at = s_cli_diff_view.at_ms) ||
        !mmgr_line_ok(&out))
    {
        return 0;
    }
    side->absent = 0;
    side->text = side->scratch;
    side->size = out.at;
    return 1;
}

// the clipboard's side: the view's text read out of its movable cell into a cell of the read alone
EMBED_INLINE void clipboard_side(const DiffViewCtx *args)
{
    DiffViewSide *const side = args->side;
    const CliDiffView *const view = &s_cli_diff_view;
    side->scratch = g_platform_guard->temporary_buf_alloc(view->size + 1ULL, g_diff_view_owner);
    if (side->scratch == EMBED_NULL)
    {
        side->text = "";
        side->size = 0ULL;
        return;
    }
    if (view->size != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->text_cell, .offset = 0ULL, .dst = side->scratch, .bytes = view->size});
    }
    side->scratch[view->size] = '\0';
    side->text = side->scratch;
    side->size = view->size;
}

// the side laid as lines of units into a cell of the read alone, into `lines`, with the cell into `cell_out`. Returns
// 1, or 0 where the cells cannot meet it. An absent side has no line and no cell
EMBED_INLINE int side_positioned(const DiffViewCtx *args)
{
    const DiffViewSide *const side = args->side;
    Lines *const lines = args->lines;
    *lines = (Lines){0};
    *args->cell_out = EMBED_NULL;
    if (side->absent)
    {
        return 1;
    }
    unsigned long long count = 1ULL;
    unsigned long long units = side->size;
    if (side->key != EMBED_NULL)
    {
        EditorShape shape = {0ULL, 0ULL};
        if (!EMBED_CALL(document_text.shape, DocumentTextCfg, .key = side->key, .shape = &shape))
        {
            return 0;
        }
        count = shape.lines;
        units = shape.units;
    }
    else
    {
        for (unsigned long long at = 0ULL; at < side->size;)
        {
            const char *const newline =
                memor.chr(&(MemoriaCfg){.src = side->text + at, .val = '\n', .bytes = side->size - at});
            if (newline == EMBED_NULL)
            {
                break;
            }
            count += 1ULL;
            // the newline found lies in the text, at or past `at`
            at = (unsigned long long)(newline - side->text) + 1ULL;
        }
    }
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((16ULL * count) + (2ULL * units) + 2ULL, g_diff_view_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    *args->cell_out = cell;
    lines->start = (unsigned long long *)(void *)cell;
    lines->length = lines->start + count;
    lines->unit = (unsigned short *)(void *)(lines->length + count);
    lines->units_max = units + 1ULL;
    // a text's lines are far fewer than an unsigned int counts, as the diff bounds them
    lines->lines_max = (unsigned int)count;
    if (side->key == EMBED_NULL)
    {
        EMBED_CALL(document_text_size.lines_get, DocumentTextSizeCfg, .text = side->text, .size = side->size,
                   .lines_out = lines);
        return !lines->full;
    }
    for (unsigned int line = 0u; line < lines->lines_max; line += 1u)
    {
        // the line's units copied into the view's units after those used, where they fit
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = side->key, .line = line,
                         .count = &length, .dst = lines->unit + lines->used, .capacity = units - lines->used);
        const unsigned long long fits = (lines->used + length <= units) ? length : 0ULL;
        lines->start[line] = lines->used;
        lines->length[line] = fits;
        lines->used += fits;
        lines->lines += 1u;
    }
    return 1;
}

// the side's lines `lines_read`, written into the view's lines cell from `offset`: its starts and lengths, then its
// units. Their places go into `side_out`, and the place after them into `offset`
EMBED_INLINE void side_written(const DiffViewCtx *args)
{
    const Lines *const from = args->lines_read;
    CliDiffViewSide *const side = args->side_out;
    unsigned long long at = *args->offset;
    side->lines = from->lines;
    side->used = from->used;
    side->start_at = at;
    if (from->lines != 0u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell, .offset = at, .src = from->start, .bytes = 8ULL * from->lines});
    }
    at += 8ULL * from->lines;
    side->length_at = at;
    if (from->lines != 0u)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell, .offset = at, .src = from->length, .bytes = 8ULL * from->lines});
    }
    at += 8ULL * from->lines;
    side->unit_at = at;
    if (from->used != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_cli_diff_view.lines_cell, .offset = at, .src = from->unit, .bytes = 2ULL * from->used});
    }
    *args->offset = at + (((2ULL * from->used) + 7ULL) & ~7ULL);
}

// the two sides read for the view's source: the older into `side[0]` and the newer into `side[1]`. The texts of the
// commits are in `git`. 1, or 0 with why in `err_msg`
EMBED_INLINE int sides_read(const DiffViewCtx *args)
{
    const CliDiffView *const view = &s_cli_diff_view;
    DiffViewSide *const older = &args->side[0];
    DiffViewSide *const newer = &args->side[1];
    switch (view->source)
    {
    case CLI_DIFF_VIEW_HEAD:
        (void)EMBED_CALL(git_side, DiffViewCtx, .side = older, .git = args->git, .at = 0u);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return 1;
    case CLI_DIFF_VIEW_COMMIT:
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return EMBED_CALL(git_side, DiffViewCtx, .side = older, .git = args->git, .at = 0u);
    case CLI_DIFF_VIEW_COMMITS:
        return EMBED_CALL(git_side, DiffViewCtx, .side = older, .git = args->git, .at = 0u) &&
               EMBED_CALL(git_side, DiffViewCtx, .side = newer, .git = args->git, .at = 1u);
    case CLI_DIFF_VIEW_PARENT:
        (void)EMBED_CALL(git_side, DiffViewCtx, .side = older, .git = args->git, .at = 0u);
        if (!EMBED_CALL(git_side, DiffViewCtx, .side = newer, .git = args->git, .at = 1u))
        {
            newer->absent = 0;
            newer->text = "";
            newer->size = 0ULL;
        }
        return 1;
    case CLI_DIFF_VIEW_CLIPBOARD:
        EMBED_CALL(clipboard_side, DiffViewCtx, .side = older);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return 1;
    case CLI_DIFF_VIEW_FILES:
        EMBED_CALL(file_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path);
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->other_path);
        return 1;
    default:
        EMBED_CALL(file_side, DiffViewCtx, .side = newer, .root = view->root, .path = view->path);
        return EMBED_CALL(snapshot_side, DiffViewCtx, .side = older, .root = view->root, .path = view->path,
                          .err_msg = args->err_msg);
    }
}

// the two sides' cells of the read alone released and the files stored for the view alone let go
EMBED_INLINE void sides_released(const DiffViewCtx *args)
{
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        DiffViewSide *const side = &args->side[at];
        g_platform_guard->buf_release(side->scratch, g_diff_view_owner);
        side->scratch = EMBED_NULL;
        if (side->own)
        {
            EMBED_CALL(editor_document.release, DocumentCfg, .key = side->key);
            side->own = 0;
        }
    }
}

// the two sides read and laid as lines into two cells of the read alone. The older goes into `lines[0]` from
// `cell_out[0]`, and the newer into `lines[1]` from `cell_out[1]`. The code sets the counts of the view's sides. 1, or
// 0 with why in `err_msg`
EMBED_INLINE int lines_positioned(const DiffViewCtx *args)
{
    DiffViewSide sides[2];
    memor.set(&(MemoriaCfg){.dst = sides, .val = 0, .bytes = EMBED_SIZEOF(sides)});
    const int read = EMBED_CALL(sides_read, DiffViewCtx, .side = sides, .err_msg = args->err_msg, .git = args->git);
    int fits = read;
    for (unsigned int at = 0u; fits && (at < 2u); at += 1u)
    {
        fits = EMBED_CALL(side_positioned, DiffViewCtx, .side = &sides[at], .lines = &args->lines[at],
                          .cell_out = &args->cell_out[at]);
    }
    EMBED_CALL(sides_released, DiffViewCtx, .side = sides);
    if (read && !fits)
    {
        command_line_message_put(&(MessageCfg){.id = "diff-view-open.not-enough-memory-two",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){s_cli_diff_view.path},
                                               .count = 1u});
    }
    s_cli_diff_view.left.lines = args->lines[0].lines;
    s_cli_diff_view.left.used = args->lines[0].used;
    s_cli_diff_view.right.lines = args->lines[1].lines;
    s_cli_diff_view.right.used = args->lines[1].used;
    return fits;
}

// the two sides' lines `lines`, the older then the newer, written once into the view's lines cell, sized to the two.
// That is each side's starts and lengths, then its units. 1, or 0 where the cells cannot meet it
EMBED_INLINE int lines_stored(const DiffViewCtx *args)
{
    const Lines *const positioned = args->lines;
    const unsigned long long bytes = (16ULL * ((unsigned long long)positioned[0].lines + positioned[1].lines)) +
                                     (((2ULL * positioned[0].used) + 7ULL) & ~7ULL) +
                                     (((2ULL * positioned[1].used) + 7ULL) & ~7ULL) + 8ULL;
    s_cli_diff_view.lines_cell = g_platform_guard->movable_buf_alloc(bytes, g_diff_view_owner);
    if (s_cli_diff_view.lines_cell == EMBED_NULL)
    {
        return 0;
    }
    unsigned long long at = 0ULL;
    EMBED_CALL(side_written, DiffViewCtx, .lines_read = &positioned[0], .side_out = &s_cli_diff_view.left,
               .offset = &at);
    EMBED_CALL(side_written, DiffViewCtx, .lines_read = &positioned[1], .side_out = &s_cli_diff_view.right,
               .offset = &at);
    return 1;
}

// the lines `lines_read` with white space set aside, into `lines` from a cell of the read alone, into `cell_out`. Each
// run of white space becomes one space, and none stays at a line's ends. 1, or 0 where the cells cannot meet it
EMBED_INLINE int lines_loosened(const DiffViewCtx *args)
{
    const Lines *const from = args->lines_read;
    Lines *const to = args->lines;
    *to = (Lines){0};
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((16ULL * from->lines) + (2ULL * from->used) + 8ULL, g_diff_view_owner);
    *args->cell_out = cell;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    to->start = (unsigned long long *)(void *)cell;
    to->length = to->start + from->lines;
    to->unit = (unsigned short *)(void *)(to->length + from->lines);
    to->lines = from->lines;
    to->lines_max = from->lines;
    for (unsigned int line = 0u; line < from->lines; line += 1u)
    {
        to->start[line] = to->used;
        const unsigned short *const units = from->unit + from->start[line];
        int spaced = 0;
        for (unsigned long long at = 0ULL; at < from->length[line]; at += 1ULL)
        {
            const unsigned short unit = units[at];
            const int white = (unit == 0x20u) || (unit == 0x09u) || (unit == 0x0bu) || (unit == 0x0cu) ||
                              (unit == 0x0du) || (unit == 0xa0u);
            if (white)
            {
                spaced = to->used > to->start[line];
                continue;
            }
            if (spaced)
            {
                to->unit[to->used] = 0x20u;
                to->used += 1ULL;
                spaced = 0;
            }
            to->unit[to->used] = unit;
            to->used += 1ULL;
        }
        to->length[line] = to->used - to->start[line];
    }
    to->units_max = to->used;
    return 1;
}

// a change passed by the diff put after the changes found
static void hunk_found(const EachHunkCfg *args)
{
    DiffViewHunks *const found = args->context;
    if (found->hunks >= found->capacity)
    {
        return;
    }
    unsigned int *const hunk = found->hunk + (4u * found->hunks);
    hunk[0] = args->now_from;
    hunk[1] = args->now_to;
    hunk[2] = args->then_from;
    hunk[3] = args->then_to;
    found->hunks += 1u;
}

// the rows laid from the changes that `found` passed. The lines that both sides share stay level, and each change's
// lines go in pairs. Its first row goes among the changes' first rows, in a cell of the read alone. Then the code
// writes them once into the view's rows cell, sized to them. 1, or 0 where the cells cannot meet it
EMBED_INLINE int rows_positioned(const DiffViewCtx *args)
{
    const DiffViewHunks *const found = (const DiffViewHunks *)(const void *)args->lines_read;
    CliDiffView *const view = &s_cli_diff_view;
    if (found->hunks == 0u)
    {
        return 1;
    }
    unsigned int rows = 0u;
    unsigned int right = 0u;
    for (unsigned int at = 0u; at < found->hunks; at += 1u)
    {
        const unsigned int *const hunk = found->hunk + (4u * at);
        const unsigned int gone = hunk[3] - hunk[2];
        const unsigned int come = hunk[1] - hunk[0];
        rows += (hunk[0] - right) + ((gone > come) ? gone : come);
        right = hunk[1];
    }
    rows += view->right.lines - right;
    const unsigned int *const last = found->hunk + (4u * (found->hunks - 1u));
    const unsigned int left_after = last[3] + (view->right.lines - last[1]);
    rows += (view->left.lines > left_after) ? view->left.lines - left_after : 0u;
    const unsigned long long bytes = CLI_DIFF_VIEW_ROW_AT(rows) + (4ULL * found->hunks);
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(bytes, g_diff_view_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    CliDiffViewLaid *const row = (CliDiffViewLaid *)(void *)cell;
    unsigned int *const change_row = (unsigned int *)(void *)(cell + CLI_DIFF_VIEW_ROW_AT(rows));
    unsigned int positioned = 0u;
    unsigned int left = 0u;
    right = 0u;
    for (unsigned int at = 0u; at <= found->hunks; at += 1u)
    {
        const unsigned int *const hunk = (at < found->hunks) ? found->hunk + (4u * at) : EMBED_NULL;
        const unsigned int to = (hunk != EMBED_NULL) ? hunk[0] : view->right.lines;
        while (right < to)
        {
            row[positioned] = (CliDiffViewLaid){left, right, CLI_SAME, right};
            positioned += 1u;
            left += 1u;
            right += 1u;
        }
        if (hunk == EMBED_NULL)
        {
            break;
        }
        change_row[at] = positioned;
        const unsigned int gone = hunk[3] - hunk[2];
        const unsigned int come = hunk[1] - hunk[0];
        for (unsigned int line = 0u; line < ((gone > come) ? gone : come); line += 1u)
        {
            const unsigned int from = (line < gone) ? left + line : CLI_DIFF_VIEW_NONE;
            const unsigned int into = (line < come) ? right + line : CLI_DIFF_VIEW_NONE;
            const unsigned int type = ((from != CLI_DIFF_VIEW_NONE) && (into != CLI_DIFF_VIEW_NONE)) ? CLI_CHANGED
                                      : (from == CLI_DIFF_VIEW_NONE) ? CLI_DIFF_VIEW_ADDED
                                                                     : CLI_DIFF_VIEW_REMOVED;
            row[positioned] = (CliDiffViewLaid){from, into, type, right + ((line < come) ? line : come)};
            positioned += 1u;
        }
        left += gone;
        right += come;
    }
    while ((left < view->left.lines) && (positioned < rows))
    {
        row[positioned] = (CliDiffViewLaid){left, CLI_DIFF_VIEW_NONE, CLI_DIFF_VIEW_REMOVED, right};
        positioned += 1u;
        left += 1u;
    }
    view->rows_cell = g_platform_guard->movable_buf_alloc(bytes, g_diff_view_owner);
    if (view->rows_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->rows_cell, .offset = 0ULL, .src = cell, .bytes = bytes});
        view->change_row_at = CLI_DIFF_VIEW_ROW_AT(rows);
        view->changes = found->hunks;
        view->rows = positioned;
    }
    g_platform_guard->buf_release(cell, g_diff_view_owner);
    return view->rows_cell != EMBED_NULL;
}

// the two sides' lines `lines` compared, with white space set aside where the option is on, and the rows laid from the
// changes. 1, or 0 where the cells cannot meet it. Texts too far apart lay no row, and mark the view refused
EMBED_INLINE int compared(const DiffViewCtx *args)
{
    CliDiffView *const view = &s_cli_diff_view;
    const Lines *const positioned_lines = args->lines;
    Lines loose[2];
    unsigned char *cells[2] = {EMBED_NULL, EMBED_NULL};
    const int space = view->space && !view->structure;
    int ready = 1;
    if (space)
    {
        ready = EMBED_CALL(lines_loosened, DiffViewCtx, .lines_read = &positioned_lines[0], .lines = &loose[0],
                           .cell_out = &cells[0]) &&
                EMBED_CALL(lines_loosened, DiffViewCtx, .lines_read = &positioned_lines[1], .lines = &loose[1],
                           .cell_out = &cells[1]);
    }
    const unsigned long long capacity = (unsigned long long)view->left.lines + view->right.lines + 1ULL;
    DiffViewHunks found = {EMBED_NULL, 0u, 0u};
    found.hunk = ready ? g_platform_guard->temporary_buf_alloc(16ULL * capacity, g_diff_view_owner) : EMBED_NULL;
    // the changes of two texts are fewer than their lines and one, far inside an unsigned int
    found.capacity = (unsigned int)capacity;
    int positioned = 0;
    if (found.hunk != EMBED_NULL)
    {
        const int changed = EMBED_CALL(
            document_out_then.line_changes, DocumentOutThenCfg, .then = space ? &loose[0] : &positioned_lines[0],
            .now = space ? &loose[1] : &positioned_lines[1], .each = hunk_found, .context = &found);
        view->refused = !changed;
        positioned =
            !changed || EMBED_CALL(rows_positioned, DiffViewCtx, .lines_read = (const Lines *)(const void *)&found);
    }
    g_platform_guard->buf_release(found.hunk, g_diff_view_owner);
    g_platform_guard->buf_release(cells[0], g_diff_view_owner);
    g_platform_guard->buf_release(cells[1], g_diff_view_owner);
    return positioned;
}

// the lines of the side `side` of the open view, read out of the view's cell into `lines` in a cell of the read alone,
// into `cell_out`. 1, or 0 where the cells cannot meet it
EMBED_INLINE int side_taken(const CliDiffViewSide *side, Lines *lines, unsigned char **cell_out)
{
    const unsigned long long numbers = 8ULL * side->lines;
    unsigned char *const cell =
        g_platform_guard->temporary_buf_alloc((2ULL * numbers) + (2ULL * side->used) + 2ULL, g_diff_view_owner);
    *cell_out = cell;
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    *lines = (Lines){0};
    lines->start = (unsigned long long *)(void *)cell;
    lines->length = lines->start + side->lines;
    lines->unit = (unsigned short *)(void *)(lines->length + side->lines);
    lines->lines = side->lines;
    lines->lines_max = side->lines;
    lines->used = side->used;
    lines->units_max = side->used;
    const CarcerMovableCfg parts[3] = {
        {.cell = s_cli_diff_view.lines_cell, .offset = side->start_at, .dst = lines->start, .bytes = numbers},
        {.cell = s_cli_diff_view.lines_cell, .offset = side->length_at, .dst = lines->length, .bytes = numbers},
        {.cell = s_cli_diff_view.lines_cell, .offset = side->unit_at, .dst = lines->unit, .bytes = 2ULL * side->used}};
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        if (parts[at].bytes != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(&parts[at]);
        }
    }
    return 1;
}

static int cli_diff_view_compared_again(void)
{
    CliDiffView *const view = &s_cli_diff_view;
    Lines positioned[2];
    unsigned char *cells[2] = {EMBED_NULL, EMBED_NULL};
    int laid =
        side_taken(&view->left, &positioned[0], &cells[0]) && side_taken(&view->right, &positioned[1], &cells[1]);
    if (laid)
    {
        EMBED_CALL(cell_released, DiffViewCtx, .cell = view->rows_cell);
        view->rows_cell = EMBED_NULL;
        view->change_row_at = 0ULL;
        view->rows = 0u;
        view->changes = 0u;
        view->change_at = 0u;
        view->released += 1ULL;
        laid = EMBED_CALL(compared, DiffViewCtx, .lines = positioned);
    }
    g_platform_guard->buf_release(cells[0], g_diff_view_owner);
    g_platform_guard->buf_release(cells[1], g_diff_view_owner);
    if (!laid)
    {
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
        return 0;
    }
    cli_diff_view_where_written(&(CliDiffViewAtRowLengthCfg){.at = 0u});
    return 1;
}

// The file that `args` compares: the one that it names, else the file of the view on display, copied into `named`.
// EMBED_NULL where it names none, or where it has no tree or lacks a file or a commit that its source needs
static const char *diff_view_path(const CliDiffViewSourceErrMsgCfg *args, char *named)
{
    const int displayed = editor_view_displayed();
    const char *path = args->path;
    if ((path == EMBED_NULL) && (displayed >= 0) &&
        view_path_at(&(ViewAtCfg){.at = (unsigned int)displayed, .path_out = named}))
    {
        path = named;
    }
    const int commits = args->source == CLI_DIFF_VIEW_COMMITS;
    const int commit = commits || (args->source == CLI_DIFF_VIEW_COMMIT) || (args->source == CLI_DIFF_VIEW_PARENT);
    const int whole = (args->root != EMBED_NULL) &&
                      ((args->source != CLI_DIFF_VIEW_FILES) || (args->other_path != EMBED_NULL)) &&
                      (!commit || (args->id != EMBED_NULL)) && (!commits || (args->other_id != EMBED_NULL));
    return whole ? path : EMBED_NULL;
}

// the view opened from `source` on the file `path`, with the parts of git in `git`. 1, or 0 with why in the source's
// `err_msg`, and no view is open
EMBED_INLINE int view_opened(const DiffViewCtx *args)
{
    const CliDiffViewSourceErrMsgCfg *const source = args->source;
    char *const scratch = g_platform_guard->temporary_buf_alloc(DIFF_VIEW_SENTENCE_MAX, g_diff_view_owner);
    if (scratch == EMBED_NULL)
    {
        mmgr_line_put(source->err_msg, command_line_message("diff-view-open.not-enough-memory-sentences"));
        return 0;
    }
    VerbaLinea sentences = {scratch, DIFF_VIEW_SENTENCE_MAX, 0ULL};
    EMBED_CALL(sentences_written, DiffViewCtx, .source = source, .path = args->path, .out = &sentences,
               .git = args->git);
    const int copied = mmgr_line_ok(&sentences) &&
                       EMBED_CALL(sources_copied, DiffViewCtx, .source = source, .path = args->path, .out = &sentences);
    g_platform_guard->buf_release(scratch, g_diff_view_owner);
    // the two sides' lines in cells of this call, compared, then retained in the view's lines cell
    Lines positioned[2];
    memor.set(&(MemoriaCfg){.dst = positioned, .val = 0, .bytes = EMBED_SIZEOF(positioned)});
    unsigned char *cells[2] = {EMBED_NULL, EMBED_NULL};
    const int opened = copied &&
                       EMBED_CALL(lines_positioned, DiffViewCtx, .err_msg = source->err_msg, .git = args->git,
                                  .lines = positioned, .cell_out = cells) &&
                       EMBED_CALL(compared, DiffViewCtx, .lines = positioned) &&
                       EMBED_CALL(lines_stored, DiffViewCtx, .lines = positioned);
    g_platform_guard->buf_release(cells[0], g_diff_view_owner);
    g_platform_guard->buf_release(cells[1], g_diff_view_owner);
    if (!opened)
    {
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
        return 0;
    }
    // a file the last commit does not contain has no line on the left, and the sides sentence for such a file
    if ((s_cli_diff_view.source == CLI_DIFF_VIEW_HEAD) && (s_cli_diff_view.left.lines == 0u))
    {
        s_cli_diff_view.sides_length = EMBED_CALL(text_retained, DiffViewCtx, .dst = s_cli_diff_view.sides,
                                                  .capacity = EMBED_SIZEOF(s_cli_diff_view.sides),
                                                  .path = command_line_message("diff-view-open.not-in-last-commit"));
    }
    s_cli_diff_view.open = 1;
    s_cli_diff_view.change_at = 0u;
    cli_diff_view_where_written(&(CliDiffViewAtRowLengthCfg){.at = 0u});
    return 1;
}

// the view opened from `args`, with the parts of git in `git`. Where `git` is EMBED_NULL, this thread reads them. 1, or
// 0 with why
static int cli_diff_view_open_run(const CliDiffViewSourceErrMsgCfg *args, const DiffViewGit *git)
{
    char named[PATH_MAX_LEN];
    const char *const path = diff_view_path(args, named);
    if (path == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("diff-view-open.open-file-compare"));
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
        return 0;
    }
    DiffViewGit own;
    memor.set(&(MemoriaCfg){.dst = &own, .val = 0, .bytes = EMBED_SIZEOF(own)});
    const int gathered = (git != EMBED_NULL) || EMBED_CALL(git_gathered, DiffViewCtx, .source = args, .path = path,
                                                           .git_out = &own, .err_msg = args->err_msg);
    const int opened = gathered && EMBED_CALL(view_opened, DiffViewCtx, .source = args, .path = path,
                                              .git = (git != EMBED_NULL) ? git : &own);
    EMBED_CALL(git_released, DiffViewCtx, .git_out = &own);
    if (!gathered)
    {
        EMBED_CALL(view_released, DiffViewCtx, .on = 0);
    }
    if (!opened && (args->err_msg->at == 0ULL))
    {
        command_line_message_put(&(MessageCfg){.id = "diff-view-open.not-enough-memory-changes",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"path"},
                                               .values = (const char *const[]){path},
                                               .count = 1u});
    }
    return opened;
}

// One cli_diff_view_open as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDiffViewSourceErrMsgCfg *args;
    const DiffViewGit *git;
    int out;
} CliDiffViewOpenJob;

static void cli_diff_view_open_job(void *context)
{
    CliDiffViewOpenJob *const job = context;
    job->out = cli_diff_view_open_run(job->args, job->git);
}

int cli_diff_view_open(const CliDiffViewSourceErrMsgCfg *args)
{
    CliDiffViewOpenJob job = {args, EMBED_NULL, 0};
    cli_diff_view_jobs_run(cli_diff_view_open_job, &job);
    return job.out;
}

// the ask of the read as a source, with why into `err_msg`
static CliDiffViewSourceErrMsgCfg diff_ask_source(const DiffViewAsk *ask, VerbaLinea *err_msg)
{
    return (CliDiffViewSourceErrMsgCfg){.root = ask->root,
                                        .source = ask->source,
                                        .path = ask->path,
                                        .id = ask->id,
                                        .other_id = ask->other_id,
                                        .err_msg = err_msg};
}

// the parts of git for the ask, read by the thread that runs the work
static void diff_git_gathered(void *context)
{
    // Explicit cast reads the context as the read that the work names
    DiffViewRead *const read = (DiffViewRead *)context;
    VerbaLinea why = {read->why, EMBED_SIZEOF(read->why), 0ULL};
    const CliDiffViewSourceErrMsgCfg source = diff_ask_source(&read->ask, &why);
    read->gathered = EMBED_CALL(git_gathered, DiffViewCtx, .source = &source, .path = read->ask.path,
                                .git_out = &read->git, .err_msg = &why);
    read->why_length = mmgr_line_finish(&why);
}

// The ask that waits given to a worker. Where no worker runs, this thread reads the parts of git
static void diff_git_begun(void)
{
    s_diff_read.waits = 0;
    s_diff_read.passed = 0;
    s_diff_read.ask = s_diff_read.next;
    s_diff_read.work.run = diff_git_gathered;
    s_diff_read.work.context = &s_diff_read;
    if (!cli_git_work_begin(&s_diff_read.work))
    {
        diff_git_gathered(&s_diff_read);
        s_diff_read.here = 1;
    }
}

int cli_diff_view_reading(const CliDiffViewSourceErrMsgCfg *args)
{
    (void)args;
    return s_diff_read.work.going || s_diff_read.here;
}

int cli_diff_view_begin(const CliDiffViewSourceErrMsgCfg *args)
{
    char named[PATH_MAX_LEN];
    const char *const path = diff_view_path(args, named);
    DiffViewAsk *const next = &s_diff_read.next;
    int fits = git_reads(args->source) && (path != EMBED_NULL);
    if (fits)
    {
        next->source = args->source;
        const char *const from[4] = {args->root, path, args->id, args->other_id};
        VerbaLinea into[4] = {{next->root, EMBED_SIZEOF(next->root), 0ULL},
                              {next->path, EMBED_SIZEOF(next->path), 0ULL},
                              {next->id, EMBED_SIZEOF(next->id), 0ULL},
                              {next->other_id, EMBED_SIZEOF(next->other_id), 0ULL}};
        for (unsigned int at = 0u; at < 4u; at += 1u)
        {
            mmgr_line_put(&into[at], (from[at] != EMBED_NULL) ? from[at] : "");
            fits = fits && mmgr_line_ok(&into[at]);
            (void)mmgr_line_finish(&into[at]);
        }
    }
    if (!fits)
    {
        // no git to wait for: the comparison opens here, and one that waits for git does not take its place
        s_diff_read.waits = 0;
        s_diff_read.passed = 1;
        *args->open_out = cli_diff_view_open(args);
        return *args->open_out;
    }
    *args->open_out = 0;
    s_diff_read.waits = 1;
    if (!cli_diff_view_reading(args))
    {
        diff_git_begun();
    }
    return 1;
}

int cli_diff_view_ended(const CliDiffViewSourceErrMsgCfg *args)
{
    if (!s_diff_read.here && !cli_git_work_ended(&s_diff_read.work))
    {
        return 0;
    }
    s_diff_read.here = 0;
    const int stays =
        !s_diff_read.waits && !s_diff_read.passed && (args->root != EMBED_NULL) &&
        cellul.eq(&(CatenaFinitaCfg){.src = s_diff_read.ask.root, .other = args->root, .cap = PATH_MAX_LEN});
    if (stays && s_diff_read.gathered)
    {
        const CliDiffViewSourceErrMsgCfg source = diff_ask_source(&s_diff_read.ask, args->err_msg);
        CliDiffViewOpenJob job = {&source, &s_diff_read.git, 0};
        cli_diff_view_jobs_run(cli_diff_view_open_job, &job);
        *args->open_out = job.out;
    }
    else if (stays)
    {
        cli_diff_view_close(args);
        mmgr_line_put_n(args->err_msg, s_diff_read.why, s_diff_read.why_length);
        *args->open_out = 0;
    }
    EMBED_CALL(git_released, DiffViewCtx, .git_out = &s_diff_read.git);
    if (s_diff_read.waits)
    {
        // a later ask took the place of this one
        diff_git_begun();
    }
    return stays;
}

static void cli_diff_view_close_run(const CliDiffViewSourceErrMsgCfg *args)
{
    (void)args;
    EMBED_CALL(view_released, DiffViewCtx, .on = 0);
}

// One cli_diff_view_close as a job: what the caller asks
typedef struct
{
    const CliDiffViewSourceErrMsgCfg *args;
} CliDiffViewCloseJob;

static void cli_diff_view_close_job(void *context)
{
    const CliDiffViewCloseJob *const job = context;
    cli_diff_view_close_run(job->args);
}

void cli_diff_view_close(const CliDiffViewSourceErrMsgCfg *args)
{
    CliDiffViewCloseJob job = {args};
    cli_diff_view_jobs_run(cli_diff_view_close_job, &job);
}
