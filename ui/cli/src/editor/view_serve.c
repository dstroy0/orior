// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_serve.c: the view's path, its saves and its language server. Also the words and the edits that come from
// outside the view, and the lines that vim reads and edits.
#include "../../../../includes/messages/messages.h"
#include "view_internal.h"
#include "../../../../includes/command_line/cli_internal_calls.h"

static int cli_view_path_run(const CliViewPathTypeCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        VerbaLinea line = {args->path_out, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, view->path);
        (void)mmgr_line_finish(&line);
    }
    return view != NULL;
}

// One call of cli_view_path as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewPathTypeCfg *args;
    int result;
} CliViewsJobViewPath;

// the job of cli_view_path, run by the thread that holds the claim of the views
static void cli_view_path_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPath *const call = (CliViewsJobViewPath *)context;
    call->result = cli_view_path_run(call->args);
}

int cli_view_path(const CliViewPathTypeCfg *args)
{
    CliViewsJobViewPath call = {args, 0};
    cli_view_run(cli_view_path_job, &call);
    return call.result;
}

static int cli_view_served_set_run(const CliViewFullCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        VerbaLinea line = {view->served, sizeof(view->served), 0ULL};
        mmgr_line_put(&line, args->full);
        (void)mmgr_line_finish(&line);
        view->changed = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
    return view != NULL;
}

// One call of cli_view_served_set as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewFullCfg *args;
    int result;
} CliViewsJobViewServedSet;

// the job of cli_view_served_set, run by the thread that holds the claim of the views
static void cli_view_served_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServedSet *const call = (CliViewsJobViewServedSet *)context;
    call->result = cli_view_served_set_run(call->args);
}

int cli_view_served_set(const CliViewFullCfg *args)
{
    CliViewsJobViewServedSet call = {args, 0};
    cli_view_run(cli_view_served_set_job, &call);
    return call.result;
}

static int cli_view_serve_run(const CliViewFullTypeCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int served = (view != NULL) && (view->served[0] != '\0');
    if (served)
    {
        VerbaLinea line = {args->full_out, CLI_PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, view->served);
        (void)mmgr_line_finish(&line);
    }
    return served;
}

// One call of cli_view_serve as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewFullTypeCfg *args;
    int result;
} CliViewsJobViewServe;

// the job of cli_view_serve, run by the thread that holds the claim of the views
static void cli_view_serve_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServe *const call = (CliViewsJobViewServe *)context;
    call->result = cli_view_serve_run(call->args);
}

int cli_view_serve(const CliViewFullTypeCfg *args)
{
    CliViewsJobViewServe call = {args, 0};
    cli_view_run(cli_view_serve_job, &call);
    return call.result;
}

static int cli_view_serving_run(const CliViewFullCfg *args)
{
    int serving = 0;
    char served[CLI_PATH_MAX_LEN];
    for (unsigned int at = 0u; !serving && (at < CLI_VIEWS) && EMBED_CALL(view_record_used, ViewCtx, .at_u32 = at);
         at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = ((unsigned long long)at * sizeof(CliView)) + offsetof(CliView, served),
                                .dst = served,
                                .bytes = sizeof(served)});
        serving = cellul.eq(&(CatenaFinitaCfg){.src = served, .other = args->full, .cap = sizeof(served)});
    }
    return serving;
}

// One call of cli_view_serving as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewFullCfg *args;
    int result;
} CliViewsJobViewServing;

// the job of cli_view_serving, run by the thread that holds the claim of the views
static void cli_view_serving_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServing *const call = (CliViewsJobViewServing *)context;
    call->result = cli_view_serving_run(call->args);
}

int cli_view_serving(const CliViewFullCfg *args)
{
    CliViewsJobViewServing call = {args, 0};
    cli_view_run(cli_view_serving_job, &call);
    return call.result;
}

static void cli_view_saved_run(const CliViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        CliViewStep step = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->step,
                                .offset = (unsigned long long)(view->done - 1u) * sizeof(step),
                                .dst = &step,
                                .bytes = sizeof(step)});
        view->save_point = step.last;
        view->save_point_lost = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
}

// One call of cli_view_saved as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
} CliViewsJobViewSaved;

// the job of cli_view_saved, run by the thread that holds the claim of the views
static void cli_view_saved_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewSaved *const call = (const CliViewsJobViewSaved *)context;
    cli_view_saved_run(call->args);
}

void cli_view_saved(const CliViewCfg *args)
{
    CliViewsJobViewSaved call = {args};
    cli_view_run(cli_view_saved_job, &call);
}

static void cli_view_unsaved_run(const CliViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        view->save_point_lost = 1;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
}

// One call of cli_view_unsaved as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
} CliViewsJobViewUnsaved;

// the job of cli_view_unsaved, run by the thread that holds the claim of the views
static void cli_view_unsaved_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewUnsaved *const call = (const CliViewsJobViewUnsaved *)context;
    cli_view_unsaved_run(call->args);
}

void cli_view_unsaved(const CliViewCfg *args)
{
    CliViewsJobViewUnsaved call = {args};
    cli_view_run(cli_view_unsaved_job, &call);
}

static int cli_view_modified_run(const CliViewCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->step,
                            .offset = (unsigned long long)(view->done - 1u) * sizeof(step),
                            .dst = &step,
                            .bytes = sizeof(step)});
    return (view != NULL) && (view->save_point_lost || (step.last != view->save_point));
}

// One call of cli_view_modified as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
    int result;
} CliViewsJobViewModified;

// the job of cli_view_modified, run by the thread that holds the claim of the views
static void cli_view_modified_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewModified *const call = (CliViewsJobViewModified *)context;
    call->result = cli_view_modified_run(call->args);
}

int cli_view_modified(const CliViewCfg *args)
{
    CliViewsJobViewModified call = {args, 0};
    cli_view_run(cli_view_modified_job, &call);
    return call.result;
}

// what the file writer's line gets as a write of a text read whole: the text's lines put into it
static int view_text_put(VerbaLinea *line, void *context)
{
    const CliViewSaveCfg *const saving = (const CliViewSaveCfg *)context;
    return EMBED_CALL(cli_document_out.file_put, CliDocumentOutCfg, .key = saving->key, .out = line,
                      .err_msg = saving->err_msg);
}

static int cli_view_save_run(const CliViewSaveCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "view-serve.no-view-open-under",
                                         .out = args->err_msg,
                                         .names = (const char *const[]){"key"},
                                         .values = (const char *const[]){args->key},
                                         .count = 1u});
        return 0;
    }
    // In the remote mode the far imp saves its own view of the file, and it reports a save that it refuses
    const int written =
        cli_command_line_remote()
            ? cli_remote_view_save(args->key, args->err_msg)
            : (view->paged
                   ? EMBED_CALL(cli_pages_path.save, CliPagesPathCfg, .key = args->key, .err_msg = args->err_msg)
                   : EMBED_CALL(cli_path_put_internal.file_put_write, CliPathPutCtx, .path = args->full,
                                .put = view_text_put, .context = (void *)args));
    if (written)
    {
        EMBED_CALL(cli_view_table.saved, CliViewCfg, .key = args->key);
    }
    else
    {
        EMBED_CALL(cli_view_table.unsaved, CliViewCfg, .key = args->key);
        if (!view->paged)
        {
            cli_message_put(&(CliMessageCfg){.id = "view-serve.cannot-write",
                                             .out = args->err_msg,
                                             .names = (const char *const[]){"full"},
                                             .values = (const char *const[]){args->full},
                                             .count = 1u});
        }
    }
    return written;
}

// One call of cli_view_save as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewSaveCfg *args;
    int result;
} CliViewsJobViewSave;

// the job of cli_view_save, run by the thread that holds the claim of the views
static void cli_view_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewSave *const call = (CliViewsJobViewSave *)context;
    call->result = cli_view_save_run(call->args);
}

int cli_view_save(const CliViewSaveCfg *args)
{
    CliViewsJobViewSave call = {args, 0};
    cli_view_run(cli_view_save_job, &call);
    return call.result;
}

static int cli_view_changed_clear_run(const CliViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int changed = (view != NULL) && view->changed;
    if (changed)
    {
        view->changed = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
    return changed;
}

// One call of cli_view_changed_clear as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
    int result;
} CliViewsJobViewChangedClear;

// the job of cli_view_changed_clear, run by the thread that holds the claim of the views
static void cli_view_changed_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewChangedClear *const call = (CliViewsJobViewChangedClear *)context;
    call->result = cli_view_changed_clear_run(call->args);
}

int cli_view_changed_clear(const CliViewCfg *args)
{
    CliViewsJobViewChangedClear call = {args, 0};
    cli_view_run(cli_view_changed_clear_job, &call);
    return call.result;
}

// The span of the word the place at `line`, `col` touches, inside it or at either end. Its first unit goes into `from`,
// and the unit after it into `to`. Returns 1, or 0 where no word is there
int view_word_span(const ViewCtx *args)
{
    unsigned long long *from = args->from_u64s;
    unsigned long long *to = args->to_u64s;
    const unsigned long long length = view_length(args);
    unsigned long long start = (args->col < length) ? args->col : length;
    unsigned long long end = start;
    while ((start > 0ULL) && EMBED_CALL(view_word_unit, ViewCtx,
                                        .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line,
                                                           .col = start - 1ULL)))
    {
        start -= 1ULL;
    }
    while ((end < length) &&
           EMBED_CALL(view_word_unit, ViewCtx,
                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = end)))
    {
        end += 1ULL;
    }
    *from = start;
    *to = end;
    return end > start;
}

static int cli_view_position_at_run(const CliViewRowCfg *args)
{
    unsigned long long *line = args->line;
    unsigned long long *col = args->col;
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        *line = EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = args->row);
        *col = EMBED_CALL(view_col_at, ViewCtx, .view = view, .line = *line, .cell = args->column);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
    return view != NULL;
}

// One call of cli_view_position_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewRowCfg *args;
    int result;
} CliViewsJobViewPositionAt;

// the job of cli_view_position_at, run by the thread that holds the claim of the views
static void cli_view_position_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPositionAt *const call = (CliViewsJobViewPositionAt *)context;
    call->result = cli_view_position_at_run(call->args);
}

int cli_view_position_at(const CliViewRowCfg *args)
{
    CliViewsJobViewPositionAt call = {args, 0};
    cli_view_run(cli_view_position_at_job, &call);
    return call.result;
}

static int cli_view_word_at_run(const CliViewLineCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int found =
        (view != NULL) && EMBED_CALL(view_word_span, ViewCtx, .view = view, .line = args->line_value,
                                     .col = args->col_value, .from_u64s = args->from, .to_u64s = args->to);
    unsigned short *const units = found ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = view) : NULL;
    if (units != NULL)
    {
        VerbaLinea text = {args->word_text, args->capacity, 0ULL};
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &text,
                   .units = units + *args->from, .count = *args->to - *args->from);
        (void)mmgr_line_finish(&text);
        g_platform_guard->buf_release(units, g_cli_views_owner);
    }
    if (view != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
    return found && (units != NULL);
}

// One call of cli_view_word_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewLineCfg *args;
    int result;
} CliViewsJobViewWordAt;

// the job of cli_view_word_at, run by the thread that holds the claim of the views
static void cli_view_word_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewWordAt *const call = (CliViewsJobViewWordAt *)context;
    call->result = cli_view_word_at_run(call->args);
}

int cli_view_word_at(const CliViewLineCfg *args)
{
    CliViewsJobViewWordAt call = {args, 0};
    cli_view_run(cli_view_word_at_job, &call);
    return call.result;
}

static int cli_view_prefix_run(const CliViewFromCfg *args)
{
    unsigned long long *from = args->from;
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0;
    }
    const unsigned long long line = view->cursor.line;
    const unsigned long long end = view->cursor.col;
    unsigned long long start = (end < EMBED_CALL(view_length, ViewCtx, .view = view, .line = line))
                                   ? end
                                   : EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
    while ((start > 0ULL) &&
           EMBED_CALL(view_word_unit, ViewCtx,
                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = view, .line = line, .col = start - 1ULL)))
    {
        start -= 1ULL;
    }
    *from = start;
    VerbaLinea text = {args->prefix, args->capacity, 0ULL};
    unsigned short *const units = (end > start) ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = view) : NULL;
    if (units != NULL)
    {
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &text, .units = units + start,
                   .count = end - start);
        g_platform_guard->buf_release(units, g_cli_views_owner);
    }
    (void)mmgr_line_finish(&text);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return 1;
}

// One call of cli_view_prefix as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewFromCfg *args;
    int result;
} CliViewsJobViewPrefix;

// the job of cli_view_prefix, run by the thread that holds the claim of the views
static void cli_view_prefix_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPrefix *const call = (CliViewsJobViewPrefix *)context;
    call->result = cli_view_prefix_run(call->args);
}

int cli_view_prefix(const CliViewFromCfg *args)
{
    CliViewsJobViewPrefix call = {args, 0};
    cli_view_run(cli_view_prefix_job, &call);
    return call.result;
}

// The hash table's entries, a power of two above the max words. Each is a word's offset in the text plus one, 0 for an
// empty entry, and its length
#define CLI_VIEW_WORD_TABLE 8192ULL

static void cli_view_words_each_run(const CliViewWordsCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return;
    }
    const CliPosition cursor = view->cursor;
    const unsigned long long first = (cursor.line > CLI_VIEW_WORD_LINES) ? cursor.line - CLI_VIEW_WORD_LINES : 0ULL;
    EMBED_CALL(cli_document_words.words_each, CliDocumentWordsCfg, .key = args->key, .first = first,
               .last = cursor.line + CLI_VIEW_WORD_LINES, .cursor = cursor, .each = args->each,
               .context = args->context);
}

// One call of cli_view_words_each as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewWordsCfg *args;
} CliViewsJobViewWordsEach;

// the job of cli_view_words_each, run by the thread that holds the claim of the views
static void cli_view_words_each_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewWordsEach *const call = (const CliViewsJobViewWordsEach *)context;
    cli_view_words_each_run(call->args);
}

void cli_view_words_each(const CliViewWordsCfg *args)
{
    CliViewsJobViewWordsEach call = {args};
    cli_view_run(cli_view_words_each_job, &call);
}

// The type of a step of edits the CLI answers during the write of its edits, which joins them. The step is of no type
// once the write ends, and no edit after joins it
#define CLI_VIEW_TYPE_EDITS 5u

static int cli_view_edits_apply_run(const CliViewEditsCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("view-frame.no-view-open-under"));
        return 0;
    }
    if (args->count == 0u)
    {
        return 1;
    }
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    int written = 1;
    // the place of the step the edits share, past the steps while none began it
    unsigned int step_at = CLI_VIEW_STEPS;
    for (unsigned int at = args->count; written && (at > 0u); at -= 1u)
    {
        const CliEdit *const edit = &args->edit[at - 1u];
        CliViewEdit *const made =
            EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = edit->from, .to = edit->to,
                       .append_bytes = edit->length, .append_spans = 0ULL, .err_msg = args->err_msg);
        if (made == NULL)
        {
            written = 0;
            break;
        }
        memor.cpy(&(MemoriaCfg){.dst = made->put, .src = edit->text, .bytes = edit->length});
        made->put[edit->length] = '\0';
        made->append_length = edit->length;
        // the first edit begins a step of its own, and each after it joins that step
        written = EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made,
                             .type = (step_at == CLI_VIEW_STEPS) ? CLI_VIEW_TYPE_NONE : CLI_VIEW_TYPE_EDITS,
                             .err_msg = args->err_msg);
        if (written && (step_at == CLI_VIEW_STEPS))
        {
            step_at = view->steps - 1u;
            CliViewStep step = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = view->step,
                                    .offset = (unsigned long long)step_at * sizeof(step),
                                    .dst = &step,
                                    .bytes = sizeof(step)});
            step.type = CLI_VIEW_TYPE_EDITS;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = view->step,
                                    .offset = (unsigned long long)step_at * sizeof(CliViewStep),
                                    .src = &step,
                                    .bytes = sizeof(CliViewStep)});
        }
    }
    if (step_at != CLI_VIEW_STEPS)
    {
        CliViewStep step = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->step,
                                .offset = (unsigned long long)step_at * sizeof(step),
                                .dst = &step,
                                .bytes = sizeof(step)});
        step.type = CLI_VIEW_TYPE_NONE;
        EMBED_CALL(view_move, ViewCtx, .view = view, .place = args->edit[0].from, .extend = 0, .saved = 0);
        step.cursor_after = view->cursor;
        step.anchor_after = view->anchor;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->step,
                                .offset = (unsigned long long)step_at * sizeof(CliViewStep),
                                .src = &step,
                                .bytes = sizeof(CliViewStep)});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return written;
}

// One call of cli_view_edits_apply as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewEditsCfg *args;
    int result;
} CliViewsJobViewEditsApply;

// the job of cli_view_edits_apply, run by the thread that holds the claim of the views
static void cli_view_edits_apply_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewEditsApply *const call = (CliViewsJobViewEditsApply *)context;
    call->result = cli_view_edits_apply_run(call->args);
}

int cli_view_edits_apply(const CliViewEditsCfg *args)
{
    CliViewsJobViewEditsApply call = {args, 0};
    cli_view_run(cli_view_edits_apply_job, &call);
    return call.result;
}

static unsigned long long cli_view_vim_lines_run(const CliViewVimCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != NULL) ? EMBED_CALL(view_lines, ViewCtx, .view_read = view) : 0ULL;
}

// One call of cli_view_vim_lines as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    unsigned long long result;
} CliViewsJobViewVimLines;

// the job of cli_view_vim_lines, run by the thread that holds the claim of the views
static void cli_view_vim_lines_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimLines *const call = (CliViewsJobViewVimLines *)context;
    call->result = cli_view_vim_lines_run(call->args);
}

unsigned long long cli_view_vim_lines(const CliViewVimCfg *args)
{
    CliViewsJobViewVimLines call = {args, 0};
    cli_view_run(cli_view_vim_lines_job, &call);
    return call.result;
}

static const unsigned short *cli_view_vim_line_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    *args->count = 0ULL;
    if ((view == NULL) || (args->line >= EMBED_CALL(view_lines, ViewCtx, .view_read = view)))
    {
        return NULL;
    }
    *args->count = EMBED_CALL(view_length, ViewCtx, .view = view, .line = args->line);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return EMBED_CALL(view_units_copy, ViewCtx, .view_read = view);
}

// One call of cli_view_vim_line as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    const unsigned short *result;
} CliViewsJobViewVimLine;

// the job of cli_view_vim_line, run by the thread that holds the claim of the views
static void cli_view_vim_line_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimLine *const call = (CliViewsJobViewVimLine *)context;
    call->result = cli_view_vim_line_run(call->args);
}

const unsigned short *cli_view_vim_line(const CliViewVimCfg *args)
{
    CliViewsJobViewVimLine call = {args, NULL};
    cli_view_run(cli_view_vim_line_job, &call);
    return call.result;
}

void cli_view_vim_line_end(const CliViewVimCfg *args)
{
    // the copy is the view's temporary take, passed out read-only and given back here
    g_platform_guard->buf_release((void *)(embed_word)args->units, g_cli_views_owner);
}

static unsigned int cli_view_vim_rows_run(const CliViewVimCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != NULL) ? view->rows : 0u;
}

// One call of cli_view_vim_rows as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    unsigned int result;
} CliViewsJobViewVimRows;

// the job of cli_view_vim_rows, run by the thread that holds the claim of the views
static void cli_view_vim_rows_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimRows *const call = (CliViewsJobViewVimRows *)context;
    call->result = cli_view_vim_rows_run(call->args);
}

unsigned int cli_view_vim_rows(const CliViewVimCfg *args)
{
    CliViewsJobViewVimRows call = {args, 0};
    cli_view_run(cli_view_vim_rows_job, &call);
    return call.result;
}

static unsigned long long cli_view_vim_span_bytes_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0ULL;
    }
    const unsigned long long bytes =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = view, .from = args->from, .to = args->to);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return bytes;
}

// One call of cli_view_vim_span_bytes as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    unsigned long long result;
} CliViewsJobViewVimSpanBytes;

// the job of cli_view_vim_span_bytes, run by the thread that holds the claim of the views
static void cli_view_vim_span_bytes_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimSpanBytes *const call = (CliViewsJobViewVimSpanBytes *)context;
    call->result = cli_view_vim_span_bytes_run(call->args);
}

unsigned long long cli_view_vim_span_bytes(const CliViewVimCfg *args)
{
    CliViewsJobViewVimSpanBytes call = {args, 0};
    cli_view_run(cli_view_vim_span_bytes_job, &call);
    return call.result;
}

static void cli_view_vim_span_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != NULL)
    {
        EMBED_CALL(view_span_write, ViewCtx, .view = view, .from = args->from, .to = args->to, .out = args->out);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
    }
}

// One call of cli_view_vim_span as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
} CliViewsJobViewVimSpan;

// the job of cli_view_vim_span, run by the thread that holds the claim of the views
static void cli_view_vim_span_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewVimSpan *const call = (const CliViewsJobViewVimSpan *)context;
    cli_view_vim_span_run(call->args);
}

void cli_view_vim_span(const CliViewVimCfg *args)
{
    CliViewsJobViewVimSpan call = {args};
    cli_view_run(cli_view_vim_span_job, &call);
}

static int cli_view_vim_edit_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, sizeof(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != NULL) ? args->err_msg : &own;
    if (view == NULL)
    {
        return 0;
    }
    const int edited =
        EMBED_CALL(view_edit, ViewCtx, .view = view, .from = args->from, .to = args->to, .text = args->text,
                   .length = args->length, .type = CLI_VIEW_TYPE_NONE, .err_msg = err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return edited;
}

// One call of cli_view_vim_edit as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    int result;
} CliViewsJobViewVimEdit;

// the job of cli_view_vim_edit, run by the thread that holds the claim of the views
static void cli_view_vim_edit_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimEdit *const call = (CliViewsJobViewVimEdit *)context;
    call->result = cli_view_vim_edit_run(call->args);
}

int cli_view_vim_edit(const CliViewVimCfg *args)
{
    CliViewsJobViewVimEdit call = {args, 0};
    cli_view_run(cli_view_vim_edit_job, &call);
    return call.result;
}

static int cli_view_vim_indent_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, sizeof(why), 0ULL};
    // the selection positioned over the lines from the first's start to the last's end, the lines the indentation
    // covers
    view->anchor = (CliPosition){args->from.line, 0ULL};
    view->cursor = (CliPosition){args->to.line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = args->to.line)};
    const int indented = EMBED_CALL(view_lines_indent, ViewCtx, .view = view, .deeper = args->deeper,
                                    .err_msg = (args->err_msg != NULL) ? args->err_msg : &own);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return indented;
}

// One call of cli_view_vim_indent as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    int result;
} CliViewsJobViewVimIndent;

// the job of cli_view_vim_indent, run by the thread that holds the claim of the views
static void cli_view_vim_indent_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimIndent *const call = (CliViewsJobViewVimIndent *)context;
    call->result = cli_view_vim_indent_run(call->args);
}

int cli_view_vim_indent(const CliViewVimCfg *args)
{
    CliViewsJobViewVimIndent call = {args, 0};
    cli_view_run(cli_view_vim_indent_job, &call);
    return call.result;
}

static void cli_view_vim_place_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return;
    }
    view->cursor = args->cursor;
    view->anchor = args->anchor;
    view->goal_saved = 0;
    EMBED_CALL(view_follow, ViewCtx, .view = view);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
}

// One call of cli_view_vim_place as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
} CliViewsJobViewVimPlace;

// the job of cli_view_vim_place, run by the thread that holds the claim of the views
static void cli_view_vim_place_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewVimPlace *const call = (const CliViewsJobViewVimPlace *)context;
    cli_view_vim_place_run(call->args);
}

void cli_view_vim_place(const CliViewVimCfg *args)
{
    CliViewsJobViewVimPlace call = {args};
    cli_view_run(cli_view_vim_place_job, &call);
}

static int cli_view_vim_step_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, sizeof(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != NULL) ? args->err_msg : &own;
    const int stepped = args->redo ? EMBED_CALL(view_redone, ViewCtx, .view = view, .err_msg = err_msg)
                                   : EMBED_CALL(view_undone, ViewCtx, .view = view, .err_msg = err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return stepped;
}

// One call of cli_view_vim_step as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    int result;
} CliViewsJobViewVimStep;

// the job of cli_view_vim_step, run by the thread that holds the claim of the views
static void cli_view_vim_step_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimStep *const call = (CliViewsJobViewVimStep *)context;
    call->result = cli_view_vim_step_run(call->args);
}

int cli_view_vim_step(const CliViewVimCfg *args)
{
    CliViewsJobViewVimStep call = {args, 0};
    cli_view_run(cli_view_vim_step_job, &call);
    return call.result;
}

// The first of the view's matches whose start is not before `place`, by a binary search over the matches. They are in
// the order of their starts
EMBED_INLINE unsigned long long view_match_after(const ViewCtx *args)
{
    unsigned long long low = 0ULL;
    unsigned long long high = args->view_read->matches;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        unsigned long long one[3];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view_read->match,
                                .offset = middle * 3ULL * sizeof(unsigned long long),
                                .dst = one,
                                .bytes = 3ULL * sizeof(unsigned long long)});
        const CliPosition start = {one[0], one[1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = start, .other = args->place) ||
            (args->exact && (start.line == args->place.line) && (start.col == args->place.col)))
        {
            low = middle + 1ULL;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

static int cli_view_vim_find_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == NULL) || (args->length == 0ULL))
    {
        return 0;
    }
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc((args->length + 1ULL) * sizeof(*units), g_cli_views_owner);
    if (units == NULL)
    {
        return 0;
    }
    const unsigned long long count = EMBED_CALL(view_units_get, ViewCtx, .text = args->text, .size = args->length,
                                                .units = units, .capacity = args->length + 1ULL);
    // the query is where it is the same, with case, whole words as asked, and a pattern or the text itself
    const int same = (view->find_query != NULL) && (view->find_length == count) && view->find_case &&
                     (view->find_word == args->word_text) && (!args->word_text || !view->find_regex) &&
                     (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                          .cell = view->find_query, .src = units, .bytes = count * sizeof(*units)}) == 0);
    if (!same)
    {
        view->find_length = 0ULL;
        view->find_at = 0ULL;
        view->find_case = 1;
        view->find_word = args->word_text;
        view->find_regex = !args->word_text;
        EMBED_CALL(view_query_append, ViewCtx, .view = view, .units_read = units, .count = count);
        view->find_stale = 1;
    }
    g_platform_guard->buf_release(units, g_cli_views_owner);
    EMBED_CALL(view_search, ViewCtx, .view = view);
    if (!same && (view->matches == 0ULL) && view->find_regex)
    {
        // a text that reads as no pattern, or finds nothing as one, is sought as the text itself
        view->find_regex = 0;
        view->find_stale = 1;
        EMBED_CALL(view_search, ViewCtx, .view = view);
    }
    if (view->matches == 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = g_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
        return 0;
    }
    unsigned long long chosen = 0ULL;
    if (args->back)
    {
        const unsigned long long before =
            EMBED_CALL(view_match_after, ViewCtx, .view_read = view, .place = args->from, .exact = 0);
        chosen = (before > 0ULL) ? before - 1ULL : view->matches - 1ULL;
    }
    else
    {
        const unsigned long long after =
            EMBED_CALL(view_match_after, ViewCtx, .view_read = view, .place = args->from, .exact = 1);
        chosen = (after < view->matches) ? after : 0ULL;
    }
    // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
    view->current = (long long)chosen;
    unsigned long long one[3];
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = view->match,
                                                                 .offset = chosen * 3ULL * sizeof(unsigned long long),
                                                                 .dst = one,
                                                                 .bytes = 3ULL * sizeof(unsigned long long)});
    *args->place = (CliPosition){one[0], one[1]};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = g_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return 1;
}

// One call of cli_view_vim_find as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewVimCfg *args;
    int result;
} CliViewsJobViewVimFind;

// the job of cli_view_vim_find, run by the thread that holds the claim of the views
static void cli_view_vim_find_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewVimFind *const call = (CliViewsJobViewVimFind *)context;
    call->result = cli_view_vim_find_run(call->args);
}

int cli_view_vim_find(const CliViewVimCfg *args)
{
    CliViewsJobViewVimFind call = {args, 0};
    cli_view_run(cli_view_vim_find_job, &call);
    return call.result;
}
