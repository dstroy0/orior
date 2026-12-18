// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// diff_view.c: the open view as the window reads it. That is its options, from the settings and saved to them, and its
// rows. Also the step from change to change, by a binary search over the changes' first rows, and its sentences. The
// file diff_view_open.c opens the view and lays it out
#include "../../../../includes/machine/state.h"
#include "../../../../includes/messages/messages.h"
#include "diff_view_internal.h"

// the settings the options are under and the words each reads while on and while off, as the page stores them
#define DIFF_VIEW_SPACE_KEY "diff-space"
#define DIFF_VIEW_SPACE_ON "aside"
#define DIFF_VIEW_SPACE_OFF "displayed"
#define DIFF_VIEW_STRUCTURE_KEY "diff-structure"
#define DIFF_VIEW_STRUCTURE_ON "on"

// the boxes' words and the sentence for two texts the diff will not set side by side, as the page shows them
#define DIFF_VIEW_SPACE_WORDS cli_message("diff-view.ignore-whitespace")
#define DIFF_VIEW_STRUCTURE_WORDS cli_message("diff-view.compare-structure")
#define DIFF_VIEW_FAR cli_message("diff-view.too-different")

typedef struct
{
    const CliStateEntries *entries;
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
    const char *const read = cli_state_entry_value(&(CliStateEntryCfg){
        .entries = args->entries, .key = args->key, .out = read_text, .capacity = sizeof(read_text)});
    return (read != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = read, .other = args->value, .cap = 16ULL});
}

// the first row whose right lines above it are at least `at`, by a binary search over the rows, which rise with them
EMBED_INLINE unsigned int row_at_right(const DiffViewOptionCtx *args)
{
    const CliDiffView *const view = &g_cli_diff_view;
    unsigned int low = 0u;
    unsigned int high = view->rows;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        CliDiffViewLaid positioned;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_diff_view.rows_cell,
                                                                     .offset = CLI_DIFF_VIEW_ROW_AT(middle),
                                                                     .dst = &positioned,
                                                                     .bytes = sizeof(positioned)});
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

void cli_diff_view_where_written(const CliDiffViewAtRowLengthCfg *args)
{
    (void)args;
    CliDiffView *const view = &g_cli_diff_view;
    VerbaLinea where = {view->where, sizeof(view->where), 0ULL};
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
    g_cli_diff_view.space = EMBED_CALL(setting_is, DiffViewOptionCtx, .entries = args->entries,
                                       .key = DIFF_VIEW_SPACE_KEY, .value = DIFF_VIEW_SPACE_ON);
    g_cli_diff_view.structure = EMBED_CALL(setting_is, DiffViewOptionCtx, .entries = args->entries,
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
    const CliDiffView *const view = &g_cli_diff_view;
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

static unsigned int cli_diff_view_option_toggle_run(const CliDiffViewOptionOnCfg *args)
{
    CliDiffView *const view = &g_cli_diff_view;
    if ((args->option != CLI_DIFF_VIEW_SPACE) || view->structure)
    {
        return args->at;
    }
    view->space = !view->space;
    char folder[CLI_PATH_MAX_LEN];
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (EMBED_CALL(cli_folder_internal.home_folder, CliFolderCtx, .folder_out = folder))
    {
        (void)cli_state_value_save(&(CliStateValueCfg){.folder = folder,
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
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_diff_view.rows_cell,
                                                                     .offset = CLI_DIFF_VIEW_ROW_AT(args->at),
                                                                     .dst = &positioned,
                                                                     .bytes = sizeof(positioned)});
    }
    const unsigned int right_at = (args->at < view->rows) ? positioned.right_at : 0u;
    err_msg.at = 0ULL;
    // the view's sources copied out before the open releases them: the texts into this call's bytes, the clipboard's
    // text into a cell of this call
    char root[CLI_PATH_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char other_path[CLI_PATH_MAX_LEN];
    char id[CLI_NAME_MAX_LEN];
    char other_id[CLI_NAME_MAX_LEN];
    memor.cpy(&(MemoriaCfg){.dst = root, .src = view->root, .bytes = sizeof(root)});
    memor.cpy(&(MemoriaCfg){.dst = path, .src = view->path, .bytes = sizeof(path)});
    memor.cpy(&(MemoriaCfg){.dst = other_path, .src = view->other_path, .bytes = sizeof(other_path)});
    memor.cpy(&(MemoriaCfg){.dst = id, .src = view->id, .bytes = sizeof(id)});
    memor.cpy(&(MemoriaCfg){.dst = other_id, .src = view->other_id, .bytes = sizeof(other_id)});
    const int has_other_path = view->has_other_path;
    const int has_id = view->has_id;
    const int has_other_id = view->has_other_id;
    const unsigned long long size = view->size;
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_cli_diff_view_owner);
    if (text == NULL)
    {
        return 0u;
    }
    if ((size != 0ULL) && (view->text_cell != NULL))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->text_cell, .offset = 0ULL, .dst = text, .bytes = size});
    }
    text[size] = '\0';
    const int opened =
        EMBED_CALL(cli_diff_view_source_err_msg.open, CliDiffViewSourceErrMsgCfg, .root = root, .source = view->source,
                   .path = path, .other_path = has_other_path ? other_path : NULL, .id = has_id ? id : NULL,
                   .other_id = has_other_id ? other_id : NULL, .at_ms = view->at_ms, .text = text, .size = size,
                   .err_msg = &err_msg);
    g_platform_guard->buf_release(text, g_cli_diff_view_owner);
    if (!opened)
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
    return g_cli_diff_view.rows;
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
    job->out = g_cli_diff_view.released;
}

unsigned long long cli_diff_view_changes(const CliDiffViewAtRowLengthCfg *args)
{
    CliDiffViewChangesJob job = {args, 0ULL};
    cli_diff_view_jobs_run(cli_diff_view_changes_job, &job);
    return job.out;
}

static int cli_diff_view_row_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &g_cli_diff_view;
    if (args->at >= view->rows)
    {
        return 0;
    }
    CliDiffViewLaid positioned;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_diff_view.rows_cell,
                                                                 .offset = CLI_DIFF_VIEW_ROW_AT(args->at),
                                                                 .dst = &positioned,
                                                                 .bytes = sizeof(positioned)});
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
            .cell = g_cli_diff_view.lines_cell,
            .offset = (&view->left)->start_at + ((unsigned long long)positioned.left * sizeof(left_start)),
            .dst = &left_start,
            .bytes = sizeof(left_start)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell,
            .offset = (&view->left)->length_at + ((unsigned long long)positioned.left * sizeof(left_length)),
            .dst = &left_length,
            .bytes = sizeof(left_length)});
        row->left_count = (left_length < CLI_DIFF_VIEW_ROW_UNITS) ? left_length : CLI_DIFF_VIEW_ROW_UNITS;
        if (row->left_count != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_diff_view.lines_cell,
                                    .offset = (&view->left)->unit_at + (left_start * sizeof(unsigned short)),
                                    .dst = row->left_units_copied,
                                    .bytes = row->left_count * sizeof(unsigned short)});
        }
    }
    if (row->has_right)
    {
        row->right_line = positioned.right;
        // the line's start and length among its side's lines, then its units, as many as a row holds
        unsigned long long right_start = 0ULL;
        unsigned long long right_length = 0ULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell,
            .offset = (&view->right)->start_at + ((unsigned long long)positioned.right * sizeof(right_start)),
            .dst = &right_start,
            .bytes = sizeof(right_start)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_diff_view.lines_cell,
            .offset = (&view->right)->length_at + ((unsigned long long)positioned.right * sizeof(right_length)),
            .dst = &right_length,
            .bytes = sizeof(right_length)});
        row->right_count = (right_length < CLI_DIFF_VIEW_ROW_UNITS) ? right_length : CLI_DIFF_VIEW_ROW_UNITS;
        if (row->right_count != 0ULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_diff_view.lines_cell,
                                    .offset = (&view->right)->unit_at + (right_start * sizeof(unsigned short)),
                                    .dst = row->right_units_copied,
                                    .bytes = row->right_count * sizeof(unsigned short)});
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
    CliDiffView *const view = &g_cli_diff_view;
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
                .cell = g_cli_diff_view.rows_cell,
                .offset = g_cli_diff_view.change_row_at + ((unsigned long long)middle * sizeof(change_row)),
                .dst = &change_row,
                .bytes = sizeof(change_row)});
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
        .cell = g_cli_diff_view.rows_cell,
        .offset = g_cli_diff_view.change_row_at + ((unsigned long long)view->change_at * sizeof(change_row)),
        .dst = &change_row,
        .bytes = sizeof(change_row)});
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
    return diff_view_text_copied(args, g_cli_diff_view.where, g_cli_diff_view.where_length);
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
    CliDiffViewWhereJob job = {args, NULL};
    cli_diff_view_jobs_run(cli_diff_view_where_job, &job);
    return job.out;
}

static const char *cli_diff_view_bar_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &g_cli_diff_view;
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
        return diff_view_text_copied(args, view->path,
                                     (view->open && (view->source == CLI_DIFF_VIEW_HEAD))
                                         ? cellul.len(&(CatenaFinitaCfg){.src = view->path, .cap = sizeof(view->path)})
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
    CliDiffViewBarJob job = {args, NULL};
    cli_diff_view_jobs_run(cli_diff_view_bar_job, &job);
    return job.out;
}

const char *cli_diff_view_summary(const CliDiffViewAtRowLengthCfg *args)
{
    return diff_view_text_copied(args, "", 0ULL);
}

static const char *cli_diff_view_empty_run(const CliDiffViewAtRowLengthCfg *args)
{
    const CliDiffView *const view = &g_cli_diff_view;
    if (view->open && view->refused)
    {
        return diff_view_text_copied(args, DIFF_VIEW_FAR,
                                     cellul.len(&(CatenaFinitaCfg){.src = DIFF_VIEW_FAR, .cap = CLI_POOL_BYTES}));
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
    CliDiffViewEmptyJob job = {args, NULL};
    cli_diff_view_jobs_run(cli_diff_view_empty_job, &job);
    return job.out;
}
