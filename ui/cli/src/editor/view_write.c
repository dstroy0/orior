// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_write.c: the edits that the view writes into its text, and their steps, which undo and redo go back
// and forth through. Also the edits of whole lines: join, fill, move, copy, delete, indent and comment.
#include "../../../../includes/messages/messages.h"
#include "view_internal.h"

// one change of one edit written to the text, a paged text's through the pages, the closed folds moved with it: 1, or
// 0 with why given
EMBED_INLINE int view_write(const ViewCtx *args)
{
    const CliEdit *const *edits = args->edits;
    VerbaLinea *err_msg = args->err_msg;
    args->view->line_known = 0;
    int written = 0;
    if (args->view->paged)
    {
        char shape_text[128];
        VerbaLinea shape = {shape_text, sizeof(shape_text), 0ULL};
        written = EMBED_CALL(cli_document_out.paged_edit, CliDocumentOutCfg, .key = args->view->key, .changes = edits,
                             .edits = args->counts, .count_u32 = 1u, .out = &shape, .err_msg = err_msg);
    }
    else
    {
        CliShape shape;
        written = EMBED_CALL(cli_document_err_msg.edit, CliDocumentErrMsgCfg, .key = args->view->key, .changes = edits,
                             .edits = args->counts, .count_u32 = 1u, .shape = &shape, .err_msg = err_msg);
    }
    for (unsigned int at = 0u; written && (at < args->counts[0]); at += 1u)
    {
        EMBED_CALL(view_folds_edit, ViewCtx, .view = args->view, .edit = &edits[0][at]);
    }
    args->view->find_stale = args->view->find_stale || written;
    args->view->changed = args->view->changed || written;
    return written;
}

// the bytes of UTF-8 the span from `from` to `to` of the text takes, each line but the last with a byte for its break
unsigned long long view_span_bytes(const ViewCtx *args)
{
    unsigned long long bytes = 0ULL;
    for (unsigned long long line = args->from.line; line <= args->to.line; line += 1ULL)
    {
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line);
        const unsigned long long start = (line == args->from.line) ? args->from.col : 0ULL;
        const unsigned long long end = ((line == args->to.line) && (args->to.col < length)) ? args->to.col : length;
        for (unsigned long long at = start; at < end; at += 1ULL)
        {
            unsigned short unit = 0u;
            if (at < args->view->line_length)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                    .cell = args->view->line_units, .offset = at * sizeof(unit), .dst = &unit, .bytes = sizeof(unit)});
            }
            if (unit < 0x80u)
            {
                bytes += 1ULL;
            }
            else if (unit < 0x800u)
            {
                bytes += 2ULL;
            }
            else
            {
                bytes += 3ULL;
            }
        }
        bytes += (line < args->to.line) ? 1ULL : 0ULL;
    }
    return bytes;
}

// the place `bytes` bytes of UTF-8 `text` end at when they begin at `from`
CliPosition view_position_end(const ViewCtx *args)
{
    const char *text = args->text;
    CliPosition place = args->from;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; at < args->bytes; at += 1ULL)
    {
        if (text[at] == '\n')
        {
            place.line += 1ULL;
            start = at + 1ULL;
        }
    }
    const unsigned long long units =
        EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = text + start, .size = args->bytes - start);
    place.col = (place.line == args->from.line) ? args->from.col + units : units;
    return place;
}

// One cell for an edit of the span from `from` to `to`, at the exact size it takes. It holds the edit, and work state
// for the text to put in, `append_bytes` bytes and `append_spans` times what the span holds. The text the span holds
// comes after that work state. Returns the cell, or NULL with why given
CliViewEdit *view_edit_cell(const ViewCtx *args)
{
    const unsigned long long consumed_capacity = view_span_bytes(args);
    const unsigned long long append_capacity = args->append_bytes + (args->append_spans * consumed_capacity);
    CliViewEdit *const made = g_platform_guard->temporary_buf_alloc(
        sizeof(CliViewEdit) + append_capacity + 1ULL + consumed_capacity + 1ULL, g_cli_views_owner);
    if (made == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return NULL;
    }
    char *const cell = (char *)(made + 1);
    VerbaLinea consumed = {cell + append_capacity + 1ULL, consumed_capacity + 1ULL, 0ULL};
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = args->from, .to = args->to, .out = &consumed);
    const unsigned long long consumed_length = mmgr_line_finish(&consumed);
    *made = (CliViewEdit){args->from, args->to, args->from, cell, 0ULL, consumed.out, consumed_length};
    return made;
}

// The edit made, published as its step keeps it. It is a movable cell of the record, the text put in and the text
// taken out, each with its zero. The edit before it is `before`. Returns the cell, or NULL where no cell is there
EMBED_INLINE const CarcerMovableEntry *view_edit_published(const ViewCtx *args)
{
    const CliViewEditRetained retained = {args->made_read->from,
                                          args->made_read->to,
                                          args->made_read->end,
                                          args->made_read->append_length,
                                          args->made_read->consumed_length,
                                          args->before,
                                          NULL};
    const unsigned long long put_at = sizeof(retained);
    const unsigned long long consumed_at = put_at + args->made_read->append_length + 1ULL;
    const CarcerMovableEntry *const cell =
        g_platform_guard->movable_buf_alloc(consumed_at + args->made_read->consumed_length + 1ULL, g_cli_views_owner);
    if (cell == NULL)
    {
        return NULL;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &retained, .bytes = sizeof(CliViewEditRetained)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = cell, .offset = put_at, .src = args->made_read->put, .bytes = args->made_read->append_length + 1ULL});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                  .offset = consumed_at,
                                                                  .src = args->made_read->consumed,
                                                                  .bytes = args->made_read->consumed_length + 1ULL});
    return cell;
}

// This function makes room in the steps' cell for one more step. It gives 1, or 0 where it cannot take a cell. The cell
// starts at CLI_VIEW_STEPS_FIRST steps and doubles when it is full, up to CLI_VIEW_STEPS. A step on the stack carries
// each step to the new cell, and then the old cell goes back. At CLI_VIEW_STEPS, the oldest step goes and the steps
// after it move down. A save point at the text as it opened goes with the oldest step.
EMBED_INLINE int view_steps_room(const ViewCtx *args)
{
    CliView *const view = args->view;
    if ((view->steps == view->steps_capacity) && (view->steps_capacity < CLI_VIEW_STEPS))
    {
        const unsigned int doubled = (view->steps_capacity == 0u) ? CLI_VIEW_STEPS_FIRST : (view->steps_capacity * 2u);
        const unsigned int capacity = (doubled < CLI_VIEW_STEPS) ? doubled : CLI_VIEW_STEPS;
        const CarcerMovableEntry *const grown =
            g_platform_guard->movable_buf_alloc((unsigned long long)capacity * sizeof(CliViewStep), g_cli_views_owner);
        if (grown == NULL)
        {
            return 0;
        }
        for (unsigned int at = 0u; at < view->steps; at += 1u)
        {
            CliViewStep carried = {0};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = view->step,
                                    .offset = (unsigned long long)at * sizeof(carried),
                                    .dst = &carried,
                                    .bytes = sizeof(carried)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = grown,
                                    .offset = (unsigned long long)at * sizeof(carried),
                                    .src = &carried,
                                    .bytes = sizeof(carried)});
        }
        (void)g_platform_guard->movable_buf_release(view->step, g_cli_views_owner);
        view->step = grown;
        view->steps_capacity = capacity;
    }
    if (view->steps < CLI_VIEW_STEPS)
    {
        return 1;
    }
    view->save_point_lost = view->save_point_lost || (view->save_point == NULL);
    EMBED_CALL(view_step_edits_released, ViewCtx, .view = view, .at_u32 = 0u);
    for (unsigned int at = 1u; at < view->steps; at += 1u)
    {
        CliViewStep moved = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = view->step,
                                                                     .offset = (unsigned long long)at * sizeof(moved),
                                                                     .dst = &moved,
                                                                     .bytes = sizeof(moved)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->step,
                                .offset = (unsigned long long)(at - 1u) * sizeof(CliViewStep),
                                .src = &moved,
                                .bytes = sizeof(CliViewStep)});
    }
    view->steps -= 1u;
    return 1;
}

// The edit in its cell written to the text, `append_length` bytes at its `put`, and put on record in a step of `type`.
// It joins the last step where it is of the same type and came within CLI_VIEW_JOINED milliseconds. A later write of a
// drag joins the step of its drag. The cursor and the anchor go after the text written. Returns 1, or 0 with why given
// and the cell given back
int view_edit_cell_write(const ViewCtx *args)
{
    unsigned int type = args->type;
    // the edit made, a paged text's through the pages, and the line cell read anew after it
    const CliEdit edit = {args->made->from, args->made->to, args->made->put, args->made->append_length};
    const CliEdit *const edits[1] = {&edit};
    const unsigned int counts[1] = {1u};
    args->view->line_known = 0;
    if (!EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(args->made, g_cli_views_owner);
        return 0;
    }
    args->made->end = EMBED_CALL(view_position_end, ViewCtx, .from = args->made->from, .text = args->made->put,
                                 .bytes = args->made->append_length);
    // the view's other cursors carried through the edit
    EMBED_CALL(view_cursors_carry, ViewCtx, .view = args->view, .made_read = args->made);
    // the step the edit joins or begins
    const unsigned long long now = cli_clock_milliseconds();
    EMBED_CALL(view_steps_cut, ViewCtx, .view = args->view, .from_u32 = args->view->done);
    CliViewStep step;
    memor.set(&(MemoriaCfg){.dst = &step, .val = 0, .bytes = sizeof(step)});
    if (args->view->steps != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view->step,
                                .offset = (unsigned long long)(args->view->steps - 1u) * sizeof(step),
                                .dst = &step,
                                .bytes = sizeof(step)});
    }
    // An edit after the first of one input run at each cursor joins the step of that input, whatever its type. A later
    // write of a drag joins the step of the drag
    const int dragged =
        (type == CLI_VIEW_TYPE_DRAGGED) && ((step.type == CLI_VIEW_TYPE_DRAG) || (step.type == CLI_VIEW_TYPE_DRAGGED));
    const int typed = (type != CLI_VIEW_TYPE_NONE) && (type != CLI_VIEW_TYPE_DRAG) && (step.type == type) &&
                      (now - step.at_ms <= CLI_VIEW_JOINED) && (step.edits < CLI_VIEW_STEP_EDITS);
    const int joined = (args->view->steps != 0u) && ((g_view_carried.edits != 0u) || dragged || typed);
    g_view_carried.begun = g_view_carried.begun || ((g_view_carried.cursor != NULL) && !joined);
    if (!joined && !view_steps_room(args))
    {
        g_platform_guard->buf_release(args->made, g_cli_views_owner);
        mmgr_line_put(args->err_msg, cli_message("view-write.not-enough-memory-undo"));
        return 0;
    }
    const CarcerMovableEntry *const retained =
        EMBED_CALL(view_edit_published, ViewCtx, .made_read = args->made, .before = joined ? step.last : NULL);
    if (retained == NULL)
    {
        g_platform_guard->buf_release(args->made, g_cli_views_owner);
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    if (!joined)
    {
        memor.set(&(MemoriaCfg){.dst = &step, .val = 0, .bytes = sizeof(step)});
        step.type = type;
        step.cursor_before = args->view->cursor;
        step.anchor_before = args->view->anchor;
        args->view->steps += 1u;
    }
    if (step.last != NULL)
    {
        CliViewEditRetained last = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = step.last, .offset = 0ULL, .dst = &last, .bytes = sizeof(last)});
        last.after = retained;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = step.last, .offset = 0ULL, .src = &last, .bytes = sizeof(CliViewEditRetained)});
    }
    step.first = (step.first != NULL) ? step.first : retained;
    step.last = retained;
    step.edits += 1u;
    step.at_ms = now;
    g_view_carried.edits += (g_view_carried.cursor != NULL) ? 1u : 0u;
    args->view->done = args->view->steps;
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->made->end, .extend = 0, .saved = 0);
    step.cursor_after = args->view->cursor;
    step.anchor_after = args->view->anchor;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)(args->view->steps - 1u) * sizeof(CliViewStep),
                            .src = &step,
                            .bytes = sizeof(CliViewStep)});
    g_platform_guard->buf_release(args->made, g_cli_views_owner);
    return 1;
}

// `length` bytes of `text` written over the span from `from` to `to`, as view_edit_cell_write writes them: 1, or 0
// with why given
int view_edit(const ViewCtx *args)
{
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = args->from, .to = args->to,
                   .append_bytes = args->length, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = made->put, .src = args->text, .bytes = args->length});
    made->put[args->length] = '\0';
    made->append_length = args->length;
    return EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = args->type,
                      .err_msg = args->err_msg);
}

// the last step done undone, its edits written back from the last to the first; and the first step undone done again
int view_undone(const ViewCtx *args)
{
    if (args->view->done == 0u)
    {
        return 1;
    }
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)(args->view->done - 1u) * sizeof(step),
                            .dst = &step,
                            .bytes = sizeof(step)});
    for (const CarcerMovableEntry *edit = step.last; edit != NULL;)
    {
        CliViewEditRetained retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        char *const consumed = EMBED_CALL(view_edit_text_copy, ViewCtx, .entry = edit, .retained = &retained, .put = 0);
        if (consumed == NULL)
        {
            mmgr_line_put(args->err_msg, cli_message("view-write.not-enough-memory-text"));
            return 0;
        }
        const CliEdit back = {retained.from, retained.end, consumed, retained.consumed_length};
        const CliEdit *const edits[1] = {&back};
        const unsigned int counts[1] = {1u};
        const int written = EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                                       .err_msg = args->err_msg);
        g_platform_guard->buf_release(consumed, g_cli_views_owner);
        if (!written)
        {
            return 0;
        }
        edit = retained.before;
    }
    args->view->done -= 1u;
    args->view->cursor = step.cursor_before;
    args->view->anchor = step.anchor_before;
    args->view->goal_saved = 0;
    EMBED_CALL(view_cursors_step_put, ViewCtx, .view = args->view, .entry = step.cursors,
               .from_u32 = step.cursors_before, .count_u32 = step.cursors_after, .after = 0);
    view_follow(args);
    return 1;
}

int view_redone(const ViewCtx *args)
{
    if (args->view->done >= args->view->steps)
    {
        return 1;
    }
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)args->view->done * sizeof(step),
                            .dst = &step,
                            .bytes = sizeof(step)});
    for (const CarcerMovableEntry *edit = step.first; edit != NULL;)
    {
        CliViewEditRetained retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        char *const put = EMBED_CALL(view_edit_text_copy, ViewCtx, .entry = edit, .retained = &retained, .put = 1);
        if (put == NULL)
        {
            mmgr_line_put(args->err_msg, cli_message("view-write.not-enough-memory-text"));
            return 0;
        }
        const CliEdit again = {retained.from, retained.to, put, retained.append_length};
        const CliEdit *const edits[1] = {&again};
        const unsigned int counts[1] = {1u};
        const int written = EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                                       .err_msg = args->err_msg);
        g_platform_guard->buf_release(put, g_cli_views_owner);
        if (!written)
        {
            return 0;
        }
        edit = retained.after;
    }
    args->view->done += 1u;
    args->view->cursor = step.cursor_after;
    args->view->anchor = step.anchor_after;
    args->view->goal_saved = 0;
    EMBED_CALL(view_cursors_step_put, ViewCtx, .view = args->view, .entry = step.cursors,
               .from_u32 = step.cursors_before, .count_u32 = step.cursors_after, .after = 1);
    view_follow(args);
    return 1;
}

// the selection written over with `length` bytes of `text`, or the text put at the cursor where no selection is
int view_type(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = args->text,
                      .length = args->length, .type = args->type, .err_msg = args->err_msg);
}

// the cursor and the anchor put where an edit leaves them, and the last step done keeps them for redo to put back
void view_settle(const ViewCtx *args)
{
    CliPosition cursor = args->cursor;
    CliPosition anchor = args->anchor;
    args->view->cursor = cursor;
    args->view->anchor = anchor;
    args->view->goal_saved = 0;
    if (args->view->done != 0u)
    {
        CliViewStep step = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view->step,
                                .offset = (unsigned long long)(args->view->done - 1u) * sizeof(step),
                                .dst = &step,
                                .bytes = sizeof(step)});
        step.cursor_after = cursor;
        step.anchor_after = anchor;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->view->step,
                                .offset = (unsigned long long)(args->view->done - 1u) * sizeof(CliViewStep),
                                .src = &step,
                                .bytes = sizeof(CliViewStep)});
    }
    view_follow(args);
}

// The closer of the pair `unit` opens, and a quote's closer is itself, or 0 where it opens none. Then whether `unit`
// closes a pair or is a quote. Last, whether it closes a bracket pair, one whose closer is not its opener
EMBED_INLINE unsigned int view_closer_get(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if (args->view_read->pair_open[at] == args->unit)
        {
            return args->view_read->pair_close[at];
        }
    }
    for (unsigned int at = 0u; at < args->view_read->quotes; at += 1u)
    {
        if (args->view_read->quote[at] == args->unit)
        {
            return args->unit;
        }
    }
    return 0u;
}

EMBED_INLINE int view_closes(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if (args->view_read->pair_close[at] == args->unit)
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; at < args->view_read->quotes; at += 1u)
    {
        if (args->view_read->quote[at] == args->unit)
        {
            return 1;
        }
    }
    return 0;
}

EMBED_INLINE int view_closes_bracket(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if ((args->view_read->pair_close[at] == args->unit) && (args->view_read->pair_open[at] != args->unit))
        {
            return 1;
        }
    }
    return 0;
}

// whether `open` and `close` are a bracket pair of the language's, or a quote and itself where `quoted` is 1
EMBED_INLINE int view_on_pair(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->pairs; at += 1u)
    {
        if ((args->view_read->pair_open[at] == args->open) && (args->view_read->pair_close[at] == args->close) &&
            (args->open != args->close))
        {
            return 1;
        }
    }
    for (unsigned int at = 0u; args->quoted && (at < args->view_read->quotes); at += 1u)
    {
        if ((args->view_read->quote[at] == args->open) && (args->open == args->close))
        {
            return 1;
        }
    }
    return 0;
}

// the closer of the innermost bracket `line` opens before `col` and leaves open there, or 0 where it leaves none
EMBED_INLINE unsigned int view_open_before(const ViewCtx *args)
{
    unsigned int open[64];
    unsigned int depth = 0u;
    for (unsigned long long at = 0ULL; at < args->col; at += 1ULL)
    {
        const unsigned int unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at);
        const unsigned int closer = EMBED_CALL(view_closer_get, ViewCtx, .view_read = args->view, .unit = unit);
        if ((closer != 0u) && (closer != unit))
        {
            if (depth < sizeof(open) / sizeof(open[0]))
            {
                open[depth] = closer;
                depth += 1u;
            }
        }
        else if ((depth != 0u) && (open[depth - 1u] == unit))
        {
            depth -= 1u;
        }
    }
    return (depth != 0u) ? open[depth - 1u] : 0u;
}

// whether the language's pattern of a line that opens a block matches `line` before `col`
EMBED_INLINE int view_opens_block(const ViewCtx *args)
{
    if (args->view->indent_after[0] == '\0')
    {
        return 0;
    }
    const unsigned long long length = view_length(args);
    const unsigned long long count = (args->col < length) ? args->col : length;
    unsigned char *const cell = g_platform_guard->temporary_buf_alloc(
        sizeof(RegexpWorkState) + ((count + 1ULL) * sizeof(unsigned int)), g_cli_views_owner);
    if (cell == NULL)
    {
        return 0;
    }
    unsigned int *const characters = (unsigned int *)(void *)(cell + sizeof(RegexpWorkState));
    // the units read as characters, a surrogate pair one character
    unsigned long long read = 0ULL;
    unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view);
    if (units == NULL)
    {
        g_platform_guard->buf_release(cell, g_cli_views_owner);
        return 0;
    }
    {
        unsigned long long at = 0ULL;
        while (at < count)
        {
            const unsigned int unit = units[at];
            const int pair = (unit >= 0xd800u) && (unit <= 0xdbffu) && (at + 1ULL < count);
            characters[read] = pair ? (0x10000u + ((unit - 0xd800u) << 10u) + (units[at + 1ULL] - 0xdc00u)) : unit;
            at += pair ? 1ULL : 0ULL;
            read += 1ULL;
            at += 1ULL;
        }
    }
    g_platform_guard->buf_release(units, g_cli_views_owner);
    char error_text[256];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    Regexp regexp;
    EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &regexp,
               .work_state = (RegexpWorkState *)(void *)cell);
    int ok = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &regexp, .source = args->view->indent_after,
                        .flags = "u", .err_msg = &why);
    if (!ok)
    {
        why.at = 0ULL;
        EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg, .regexp_out = &regexp,
                   .work_state = (RegexpWorkState *)(void *)cell);
        ok = EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &regexp, .source = args->view->indent_after,
                        .flags = "", .err_msg = &why);
    }
    int matched = 0;
    {
        unsigned long long at = 0ULL;
        while (ok && !matched && (at <= read))
        {
            RegexpSpan groups[REGEXP_GROUPS + 1u];
            const int starts =
                (!regexp.anchored || (at == 0ULL)) &&
                ((at == read) || regexp.first.empty ||
                 EMBED_CALL(regexp_first_set.allows, RegexpCfg, .first = &regexp.first, .character = characters[at]));
            matched = starts && EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg, .regexp = &regexp,
                                           .text_u32s = characters, .length = read, .at = at, .groups = groups);
            at += 1ULL;
        }
    }
    g_platform_guard->buf_release(cell, g_cli_views_owner);
    return matched;
}

// the indentation's step as text: a tab, or the step's spaces
EMBED_INLINE unsigned long long view_step_write(const ViewCtx *args)
{
    const unsigned long long begun = args->out->at;
    if (args->view_read->indent.tabs == 1)
    {
        mmgr_line_ch(args->out, '\t');
    }
    else
    {
        for (unsigned long long at = 0ULL; at < view_tab(args); at += 1ULL)
        {
            mmgr_line_ch(args->out, ' ');
        }
    }
    return args->out->at - begun;
}

// A line broken at the cursor, and the new line indented as the one it leaves. It goes a step deeper after a bracket
// the line leaves open before the cursor. It also goes deeper after a line the language's pattern gives as opening a
// block. The closer goes to a line of its own at the first line's depth in two cases. One is where what follows the
// cursor closes that bracket. The other is where the characters about the cursor are a pair
int view_newline(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long lead = EMBED_CALL(view_first_character, ViewCtx, .view = args->view, .line = from.line);
    const unsigned long long saved = (lead < from.col) ? lead : from.col;
    const unsigned int open =
        EMBED_CALL(view_open_before, ViewCtx, .view = args->view, .line = from.line, .col = from.col);
    const int deeper =
        (open != 0u) || EMBED_CALL(view_opens_block, ViewCtx, .view = args->view, .line = from.line, .col = from.col);
    unsigned long long before = from.col;
    while ((before > 0ULL) && EMBED_CALL(view_blank_unit, ViewCtx,
                                         .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line,
                                                            .col = before - 1ULL)))
    {
        before -= 1ULL;
    }
    const unsigned int prev =
        (before > 0ULL) ? EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line, .col = before - 1ULL)
                        : 0u;
    const unsigned long long remainder_length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = to.line);
    unsigned long long gap = 0ULL;
    while ((to.col + gap < remainder_length) &&
           EMBED_CALL(view_blank_unit, ViewCtx,
                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = to.line, .col = to.col + gap)))
    {
        gap += 1ULL;
    }
    const unsigned int next = (to.col + gap < remainder_length) ? EMBED_CALL(view_unit, ViewCtx, .view = args->view,
                                                                             .line = to.line, .col = to.col + gap)
                                                                : 0u;
    const int paired =
        ((prev != 0u) && (next != 0u) &&
         EMBED_CALL(view_on_pair, ViewCtx, .view_read = args->view, .open = prev, .close = next, .quoted = 0)) ||
        ((open != 0u) && (next == open));
    char text[CLI_PATH_MAX_LEN];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_ch(&line, '\n');
    for (unsigned long long at = 0ULL; (at < saved) && (line.at + 4ULL < sizeof(text)); at += 1ULL)
    {
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                   .character = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line, .col = at));
    }
    const unsigned long long prefix_bytes = line.at - 1ULL;
    unsigned long long step_bytes = 0ULL;
    if (deeper)
    {
        step_bytes = EMBED_CALL(view_step_write, ViewCtx, .view_read = args->view, .out = &line);
    }
    if (paired && deeper)
    {
        const unsigned long long cursor_col = EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = text + 1,
                                                         .size = prefix_bytes + step_bytes);
        mmgr_line_ch(&line, '\n');
        mmgr_line_put_n(&line, text + 1, prefix_bytes);
        if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from,
                        .to = (CliPosition){to.line, to.col + gap}, .text = text, .length = line.at,
                        .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg))
        {
            return 0;
        }
        const CliPosition between = {from.line + 1ULL, cursor_col};
        EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = between, .anchor = between);
        return 1;
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = text, .length = line.at,
                      .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
}

// The character before the cursor taken out, or the selection. A pair's opener before the cursor and its closer after
// it both go. In a line's indentation of spaces, a step of them goes. At a line's start, the line joins the one before
int view_backspace(const ViewCtx *args)
{
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "", .length = 0ULL,
                          .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
    }
    const CliPosition at = args->view->cursor;
    if (at.col == 0ULL)
    {
        return (at.line == 0ULL)
                   ? 1
                   : EMBED_CALL(view_edit, ViewCtx, .view = args->view,
                                .from = EMBED_CALL(view_leave, ViewCtx, .view = args->view, .place = at), .to = at,
                                .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
    }
    if ((at.col < EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = at.line)) &&
        EMBED_CALL(view_on_pair, ViewCtx, .view_read = args->view,
                   .open = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = at.line, .col = at.col - 1ULL),
                   .close = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = at.line, .col = at.col),
                   .quoted = 1))
    {
        return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (CliPosition){at.line, at.col - 1ULL},
                          .to = (CliPosition){at.line, at.col + 1ULL}, .text = "", .length = 0ULL,
                          .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
    }
    if (!args->view->indent.tabs || (args->view->indent.tabs == -1))
    {
        unsigned long long col = 0ULL;
        while ((col < at.col) &&
               (EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = at.line, .col = col) == ' '))
        {
            col += 1ULL;
        }
        if (col == at.col)
        {
            const unsigned long long step = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
            const unsigned long long back = (at.col % step != 0ULL) ? at.col % step : step;
            return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (CliPosition){at.line, at.col - back},
                              .to = at, .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE,
                              .err_msg = args->err_msg);
        }
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view,
                      .from = EMBED_CALL(view_leave, ViewCtx, .view = args->view, .place = at), .to = at, .text = "",
                      .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
}

// the character at the cursor taken out, or the selection; at a line's end the next line joined to it
int view_delete(const ViewCtx *args)
{
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "", .length = 0ULL,
                          .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
    }
    const CliPosition at = args->view->cursor;
    const CliPosition next = EMBED_CALL(view_right, ViewCtx, .view = args->view, .place = at);
    if ((next.line == at.line) && (next.col == at.col))
    {
        return 1;
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = at, .to = next, .text = "", .length = 0ULL,
                      .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
}

// a tab typed: an indentation's step at the cursor, spaces to the next stop or a tab
int view_on_tab(const ViewCtx *args)
{
    if (args->view->indent.tabs == 1)
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "\t", .length = 1ULL,
                          .type = CLI_VIEW_TYPE_SPACE, .err_msg = args->err_msg);
    }
    const unsigned long long step = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long cell =
        EMBED_CALL(view_cell_get, ViewCtx, .view = args->view, .line = from.line, .col = from.col);
    const unsigned long long spaces = step - (cell % step);
    char text[64];
    const unsigned long long count = (spaces < sizeof(text)) ? spaces : sizeof(text) - 1ULL;
    memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = count});
    return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = text, .length = count,
                      .type = CLI_VIEW_TYPE_SPACE, .err_msg = args->err_msg);
}

// the span from `from` to `to` of the text written into `out` as UTF-8, each line but the last followed by "\n"
void view_span_write(const ViewCtx *args)
{
    VerbaLinea *out = args->out;
    for (unsigned long long line = args->from.line; line <= args->to.line; line += 1ULL)
    {
        const unsigned long long line_length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line);
        const unsigned long long start = (line == args->from.line) ? args->from.col : 0ULL;
        unsigned long long end;
        if (line == args->to.line)
        {
            if (args->to.col < line_length)
            {
                end = args->to.col;
            }
            else
            {
                end = line_length;
            }
        }
        else
        {
            end = line_length;
        }
        unsigned short *const units =
            (start < end) ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view) : NULL;
        if (units != NULL)
        {
            EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = out,
                       .units = units + start, .count = end - start);
            g_platform_guard->buf_release(units, g_cli_views_owner);
        }
        if (line < args->to.line)
        {
            mmgr_line_ch(out, '\n');
        }
    }
}

// An opener, `length` bytes of `text`, typed around the selection from `from` to `to`. The selection goes inside it and
// its closer `character`, and stays inside. Returns 1, or 0 with why given where the edit fails
EMBED_INLINE int view_character_wrap(const ViewCtx *args)
{
    const CliPosition from = args->from;
    unsigned long long capacity = 0ULL;
    for (unsigned long long line = from.line; line <= args->to.line; line += 1ULL)
    {
        capacity += (EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line) * 4ULL) + 1ULL;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity + args->length + 8ULL, g_cli_views_owner);
    if (cell == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("view-write.not-enough-memory-word"));
        return 0;
    }
    VerbaLinea wrapped = {cell, capacity + args->length + 8ULL, 0ULL};
    mmgr_line_put_n(&wrapped, args->text, args->length);
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = from, .to = args->to, .out = &wrapped);
    EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &wrapped,
               .character = args->character);
    const int written = EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = args->to, .text = cell,
                                   .length = wrapped.at, .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_cli_views_owner);
    if (!written)
    {
        return 0;
    }
    const CliPosition end = args->view->cursor;
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = (CliPosition){end.line, end.col - 1ULL},
               .anchor = (CliPosition){from.line, from.col + 1ULL});
    return 1;
}

// A closing bracket, `length` bytes of `text`, typed at `from` on a lead of blanks. The lead goes back a step: a tab,
// the step's spaces where the lead ends in them, else the run of blanks it ends in. The bracket goes after it
EMBED_INLINE int view_character_outdent(const ViewCtx *args)
{
    const CliPosition from = args->from;
    unsigned long long less = from.col;
    const unsigned long long step = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    if (EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line, .col = less - 1ULL) == '\t')
    {
        less -= 1ULL;
    }
    else
    {
        unsigned long long spaces = 0ULL;
        while ((spaces < less) && (EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line,
                                              .col = less - 1ULL - spaces) == ' '))
        {
            spaces += 1ULL;
        }
        less -= (spaces >= step) ? step : spaces;
    }
    char lead[CLI_PATH_MAX_LEN];
    VerbaLinea line = {lead, sizeof(lead), 0ULL};
    for (unsigned long long at = 0ULL; (at < less) && (line.at + 4ULL < sizeof(lead)); at += 1ULL)
    {
        EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line,
                   .character = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line, .col = at));
    }
    mmgr_line_put_n(&line, args->text, args->length);
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (CliPosition){from.line, 0ULL}, .to = args->to,
                      .text = lead, .length = line.at, .type = args->type, .err_msg = args->err_msg);
}

// how many units of `line` before `col` are the quote `unit`, one after a backslash left out
EMBED_INLINE unsigned int view_quotes_before(const ViewCtx *args)
{
    unsigned int count = 0u;
    unsigned int before = 0u;
    for (unsigned long long at = 0ULL; at < args->col; at += 1ULL)
    {
        const unsigned int here = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at);
        count += ((here == args->unit) && (before != '\\')) ? 1u : 0u;
        before = here;
    }
    return count;
}

// One character typed, `length` bytes of `text` as the unit `character`. A closer typed before itself steps over it.
// An opener typed around a selection wraps it, and the selection stays inside. An opener typed alone brings its closer
// where what follows allows, with the cursor between them. A quote does so where what comes before allows too.
//
// A closing bracket typed on a lead of blanks takes the lead back a step. Any other character goes in as typed
int view_character_type(const ViewCtx *args)
{
    unsigned int character = args->character;
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const int empty = !EMBED_CALL(view_select, ViewCtx, .view_read = args->view);
    const unsigned long long to_length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = to.line);
    const unsigned int next =
        (to.col < to_length) ? EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = to.line, .col = to.col) : 0u;
    const unsigned int prev = (from.col > 0ULL) ? EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line,
                                                             .col = from.col - 1ULL)
                                                : 0u;
    if (empty && EMBED_CALL(view_closes, ViewCtx, .view_read = args->view, .unit = character) && (next == character))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (CliPosition){to.line, to.col + 1ULL}, .extend = 0,
                   .saved = 0);
        return 1;
    }
    const unsigned int close = EMBED_CALL(view_closer_get, ViewCtx, .view_read = args->view, .unit = character);
    if ((close != 0u) && !empty)
    {
        return EMBED_CALL(view_character_wrap, ViewCtx, .view = args->view, .text = args->text, .length = args->length,
                          .character = close, .from = from, .to = to, .err_msg = args->err_msg);
    }
    if (close != 0u)
    {
        const int quote = close == character;
        const int next_ok = (next == 0u) || EMBED_CALL(view_blank_unit, ViewCtx, .unit = next) || (next == ';') ||
                            (next == ',') || (next == '.') || (next == ')') || (next == ']') || (next == '}') ||
                            (next == '>');
        // A quote typed inside a string or a comment, as the name of the run under the unit before it says, closes or
        // is text. So does a quote after an odd count of its own type on the line, without the escaped ones. It brings
        // no closer
        const int quoted =
            quote &&
            (((EMBED_CALL(cli_document_key_line.run_roles, CliDocumentKeyLineCfg, .key = args->view->key,
                          .line = (unsigned int)from.line, .col = (from.col > 0ULL) ? (from.col - 1ULL) : 0ULL) &
               CLI_ROLE_QUOTED) != 0u) ||
             ((EMBED_CALL(view_quotes_before, ViewCtx, .view = args->view, .line = from.line, .col = from.col,
                          .unit = character) %
               2u) == 1u));
        const int prev_ok = !quote || (!quoted && ((prev != 0u) ? (!EMBED_CALL(view_word_unit, ViewCtx, .unit = prev) &&
                                                                   (prev != '\\') && (prev != character))
                                                                : 1));
        if (next_ok && prev_ok)
        {
            char both[16];
            VerbaLinea line = {both, sizeof(both), 0ULL};
            mmgr_line_put_n(&line, args->text, args->length);
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &line, .character = close);
            if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = both,
                            .length = line.at, .type = args->type, .err_msg = args->err_msg))
            {
                return 0;
            }
            const CliPosition end = args->view->cursor;
            const CliPosition between = {end.line, end.col - 1ULL};
            EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = between, .anchor = between);
            return 1;
        }
    }
    if (EMBED_CALL(view_closes_bracket, ViewCtx, .view_read = args->view, .unit = character) && empty &&
        (from.col > 0ULL) &&
        (EMBED_CALL(view_first_character, ViewCtx, .view = args->view, .line = from.line) >= from.col))
    {
        return EMBED_CALL(view_character_outdent, ViewCtx, .view = args->view, .text = args->text,
                          .length = args->length, .from = from, .to = to, .type = args->type, .err_msg = args->err_msg);
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = args->text,
                      .length = args->length, .type = args->type, .err_msg = args->err_msg);
}

// the lines the selection covers; a selection that ends at a later line's start leaves that line out
void view_lines_cover(const ViewCtx *args)
{
    unsigned long long *first = args->first_pointer;
    unsigned long long *last = args->last_pointer;
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view_read, .from_pointer = &from, .to_pointer = &to);
    *first = from.line;
    *last = ((to.line > from.line) && (to.col == 0ULL)) ? to.line - 1ULL : to.line;
}

// A place carried through the edit of the span from `from` to `to` by text that ends at `end`. Before the span it
// stays. Inside it, it goes to the span's start, or with `after` to the text's end. Past it, it moves with the span's
// end. A place at the span's start goes on only with `after`
CliPosition view_position_map(const ViewCtx *args)
{
    if (EMBED_CALL(view_before, ViewCtx, .one = args->place, .other = args->from) ||
        (!EMBED_CALL(view_before, ViewCtx, .one = args->from, .other = args->place) && !args->after))
    {
        return args->place;
    }
    if (EMBED_CALL(view_before, ViewCtx, .one = args->place, .other = args->to))
    {
        return args->after ? args->end : args->from;
    }
    if (args->place.line == args->to.line)
    {
        return (CliPosition){args->end.line, args->end.col + args->place.col - args->to.col};
    }
    return (CliPosition){args->place.line + args->end.line - args->to.line, args->place.col};
}

// The edit cut to the whole lines it changes, without those it leaves as they are at its head and its foot. The text is
// one list, and an edit moves all that lies after it. The smaller the span, the less the line tables and the walk
// redo. Returns 1, or 0 with its cell given back where it changes nothing
static int view_edit_trim(const ViewCtx *args)
{
    const unsigned long long shorter = (args->made->append_length < args->made->consumed_length)
                                           ? args->made->append_length
                                           : args->made->consumed_length;
    unsigned long long head = 0ULL;
    unsigned long long head_lines = 0ULL;
    unsigned long long same = 0ULL;
    while ((same < shorter) && (args->made->put[same] == args->made->consumed[same]))
    {
        if (args->made->put[same] == '\n')
        {
            head_lines += 1ULL;
            head = same + 1ULL;
        }
        same += 1ULL;
    }
    if ((same == shorter) && (args->made->append_length == args->made->consumed_length))
    {
        g_platform_guard->buf_release(args->made, g_cli_views_owner);
        return 0;
    }
    args->made->put += head;
    args->made->consumed += head;
    args->made->append_length -= head;
    args->made->consumed_length -= head;
    if (head_lines != 0ULL)
    {
        args->made->from = (CliPosition){args->made->from.line + head_lines, 0ULL};
    }
    const unsigned long long rest = (args->made->append_length < args->made->consumed_length)
                                        ? args->made->append_length
                                        : args->made->consumed_length;
    unsigned long long foot = 0ULL;
    unsigned long long foot_lines = 0ULL;
    unsigned long long back = 0ULL;
    while ((back < rest) && (args->made->put[args->made->append_length - 1ULL - back] ==
                             args->made->consumed[args->made->consumed_length - 1ULL - back]))
    {
        if (args->made->put[args->made->append_length - 1ULL - back] == '\n')
        {
            foot_lines += 1ULL;
            foot = back + 1ULL;
        }
        back += 1ULL;
    }
    args->made->append_length -= foot;
    args->made->consumed_length -= foot;
    if (foot_lines != 0ULL)
    {
        const unsigned long long line = args->made->to.line - foot_lines;
        args->made->to = (CliPosition){line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line)};
    }
    return 1;
}

// The edit its cell holds written as a step of its own, cut to the lines it changes. The selection goes through the
// span it covers whole. The cursor goes to the text's end where it was in the span. The anchor goes to its start, or
// its end where the anchor was after the cursor
int view_cell_replace(const ViewCtx *args)
{
    const CliPosition from = args->made->from;
    const CliPosition to = args->made->to;
    const CliPosition end = EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = args->made->put,
                                       .bytes = args->made->append_length);
    const CliPosition cursor = args->view->cursor;
    const CliPosition anchor = args->view->anchor;
    const int after = EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
                      EMBED_CALL(view_before, ViewCtx, .one = cursor, .other = anchor);
    const CliPosition cursor_transferred =
        EMBED_CALL(view_position_map, ViewCtx, .place = cursor, .from = from, .to = to, .end = end, .after = 1);
    const CliPosition anchor_transferred =
        EMBED_CALL(view_position_map, ViewCtx, .place = anchor, .from = from, .to = to, .end = end, .after = after);
    if (!view_edit_trim(args))
    {
        args->view->anchor = anchor_transferred;
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = cursor_transferred, .extend = 1, .saved = 0);
        return 1;
    }
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = args->made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor_transferred, .anchor = anchor_transferred);
    return 1;
}

// The selection's lines joined into one, and a cursor's line with the line after it. Where two lines meet, the space
// becomes one space, or none where either side is blank
int view_lines_join(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    const unsigned long long first = from.line;
    const unsigned long long required = (to.line > first + 1ULL) ? to.line : first + 1ULL;
    const unsigned long long last = ((count != 0ULL) && (required > count - 1ULL)) ? count - 1ULL : required;
    if (last == first)
    {
        return 1;
    }
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){first, 0ULL},
                   .to = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    // a line's break gives way to the one space, and the joined text thus never outgrows the text read
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    // each line copied whole to its newline, the newlines and blanks around them found a word at a time
    unsigned long long read = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed,
                                         .at = 0ULL, .size = size, .set = "\n");
    memor.cpy(&(MemoriaCfg){.dst = put, .src = consumed, .bytes = (embed_word)read});
    unsigned long long at = read;
    while (read < size)
    {
        read = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = consumed,
                          .at = read + 1ULL, .size = size, .set = " \t");
        at =
            EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = put, .at = at, .set = " \t");
        if ((at != 0ULL) && (read < size) && (consumed[read] != '\n'))
        {
            put[at] = ' ';
            at += 1ULL;
        }
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = consumed, .at = read, .size = size, .set = "\n");
        memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed + read, .bytes = (embed_word)(end - read)});
        at += end - read;
        read = end;
    }
    made->append_length = at;
    return EMBED_CALL(view_cell_replace, ViewCtx, .view = args->view, .made = made, .err_msg = args->err_msg);
}

// whether the line `line` holds spaces and tabs alone, or nothing
EMBED_INLINE int view_line_blank(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->line);
    for (unsigned long long col = 0ULL; col < length; col += 1ULL)
    {
        const unsigned int unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = col);
        if ((unit != ' ') && (unit != '\t'))
        {
            return 0;
        }
    }
    return 1;
}

// The paragraph filled: the selection's lines, or the lines about the cursor out to the blank lines on either side.
// Their words go again one space apart within the fill's width, and each line opens with the first line's indentation.
// A word wider than the width is on a line of its own
int view_lines_fill(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    if (count == 0ULL)
    {
        return 1;
    }
    unsigned long long first = from.line;
    unsigned long long last = (to.line < count) ? to.line : count - 1ULL;
    if (first == last)
    {
        if (EMBED_CALL(view_line_blank, ViewCtx, .view = args->view, .line = first))
        {
            return 1;
        }
        while ((first > 0ULL) && !EMBED_CALL(view_line_blank, ViewCtx, .view = args->view, .line = first - 1ULL))
        {
            first -= 1ULL;
        }
        while ((last + 1ULL < count) && !EMBED_CALL(view_line_blank, ViewCtx, .view = args->view, .line = last + 1ULL))
        {
            last += 1ULL;
        }
    }
    const unsigned long long width = (g_view_fill_columns != 0ULL) ? g_view_fill_columns : args->view->columns;
    unsigned long long indent = 0ULL;
    const unsigned long long first_length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = first);
    while (indent < first_length)
    {
        const unsigned int unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = first, .col = indent);
        if ((unit != ' ') && (unit != '\t'))
        {
            break;
        }
        indent += 1ULL;
    }
    const CliPosition span_from = {first, 0ULL};
    const CliPosition span_to = {last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    // Each line laid out opens with the indentation. A line holds a word at least, and a word takes two bytes of the
    // span at least with the space after it. Thus the indentations take indent times half the span at max
    const unsigned long long span =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = span_from, .to = span_to);
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = span_from, .to = span_to,
                   .append_bytes = indent * ((span / 2ULL) + 1ULL), .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    unsigned long long read = 0ULL;
    unsigned long long words = 0ULL;
    // the indentation is in the span's first bytes, one byte a unit
    memor.cpy(&(MemoriaCfg){.dst = put, .src = consumed, .bytes = indent});
    unsigned long long at = indent;
    unsigned long long cells = indent;
    while (read < size)
    {
        read += EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = consumed + read,
                           .at = 0ULL, .size = size - read, .set = " \t\n");
        const unsigned long long end =
            read + EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed + read,
                              .at = 0ULL, .size = size - read, .set = " \t\n");
        if (end == read)
        {
            break;
        }
        // a word takes a cell a character
        const unsigned long long word_cells =
            EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg, .text = consumed + read, .size = end - read);
        if ((words != 0ULL) && (cells + 1ULL + word_cells > width))
        {
            put[at] = '\n';
            at += 1ULL;
            memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed, .bytes = indent});
            at += indent;
            cells = indent;
            words = 0ULL;
        }
        if (words != 0ULL)
        {
            put[at] = ' ';
            at += 1ULL;
            cells += 1ULL;
        }
        memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed + read, .bytes = end - read});
        at += end - read;
        read = end;
        cells += word_cells;
        words += 1ULL;
    }
    made->append_length = at;
    return EMBED_CALL(view_cell_replace, ViewCtx, .view = args->view, .made = made, .err_msg = args->err_msg);
}

// the selection's lines moved a line up or down over the line beside them, the selection with them
int view_lines_move(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    if ((args->up && (first == 0ULL)) || (!args->up && (last + 1ULL >= count)))
    {
        return 1;
    }
    const unsigned long long from_line = args->up ? first - 1ULL : first;
    const unsigned long long to_line = args->up ? last : last + 1ULL;
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){from_line, 0ULL},
                   .to = (CliPosition){to_line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = to_line)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    // the line beside the block and the block change places: up, the first line goes to the foot; down, the last to the
    // head
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    // the first line end up and the last down, each of which the block holds. Explicit cast reads the found byte as an
    // offset into the block
    const char *const ended = args->up
                                  ? (const char *)memor.chr(&(MemoriaCfg){.src = consumed, .bytes = size, .val = '\n'})
                                  : cellul.chr_last(&(CatenaFinitaCfg){.src = consumed, .cap = size, .byte = '\n'});
    const unsigned long long split = (unsigned long long)(ended - consumed);
    const unsigned long long after = size - split - 1ULL;
    memor.cpy(&(MemoriaCfg){.dst = made->put, .src = consumed + split + 1ULL, .bytes = after});
    made->put[after] = '\n';
    memor.cpy(&(MemoriaCfg){.dst = made->put + after + 1ULL, .src = consumed, .bytes = split});
    made->append_length = size;
    const CliPosition cursor = {args->up ? args->view->cursor.line - 1ULL : args->view->cursor.line + 1ULL,
                                args->view->cursor.col};
    const CliPosition anchor = {args->up ? args->view->anchor.line - 1ULL : args->view->anchor.line + 1ULL,
                                args->view->anchor.col};
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// the selection's lines copied above or below themselves: below, the selection goes with the copy; above, it stays
int view_lines_copy(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const CliPosition head = {first, 0ULL};
    const CliPosition foot = {last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    const unsigned long long bytes = EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = head, .to = foot);
    const CliPosition place = args->up ? head : foot;
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = place, .to = place,
                                         .append_bytes = bytes + 1ULL, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    VerbaLinea copy = {made->put, bytes + 2ULL, 0ULL};
    if (!args->up)
    {
        mmgr_line_ch(&copy, '\n');
    }
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = head, .to = foot, .out = &copy);
    if (args->up)
    {
        mmgr_line_ch(&copy, '\n');
    }
    made->append_length = copy.at;
    const unsigned long long by = last - first + 1ULL;
    const CliPosition cursor = {args->view->cursor.line + (((args->view->cursor.line > last) || !args->up) ? by : 0ULL),
                                args->view->cursor.col};
    const CliPosition anchor = {args->view->anchor.line + (((args->view->anchor.line > last) || !args->up) ? by : 0ULL),
                                args->view->anchor.col};
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// The selection's lines deleted with a line's break: the one after them where one follows, else the one before. The
// cursor stays on what comes up into their place, at its column as far as that line reaches
int view_lines_delete(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    const unsigned long long col = args->view->cursor.col;
    const int follows = last + 1ULL < count;
    const CliPosition from =
        (follows || (first == 0ULL))
            ? (CliPosition){first, 0ULL}
            : (CliPosition){first - 1ULL, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = first - 1ULL)};
    const CliPosition to =
        follows ? (CliPosition){last + 1ULL, 0ULL}
                : (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = "", .length = 0ULL,
                    .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = from.line);
    const CliPosition place = {from.line, (col < length) ? col : length};
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = place, .anchor = place);
    return 1;
}

// The line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into `mark`
// from `at`. Where `deeper`, `count` tabs or spaces go before it. Else a tab, or as many spaces of a step of `width` as
// lead it, come out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`. A place at the line's
// start stays there where `selected`. Where the writing goes on
EMBED_INLINE unsigned long long view_indent_line(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    const char *const text = args->text;
    const unsigned long long read = args->from_u64;
    const unsigned long long end = args->to_u64;
    const unsigned long long line = args->line;
    unsigned long long at = args->at;
    unsigned long long cut = 0ULL;
    unsigned long long added = 0ULL;
    if (args->deeper)
    {
        added = args->count;
        memor.set(&(MemoriaCfg){.dst = args->mark + at, .val = args->tabs ? '\t' : ' ', .bytes = added});
        at += added;
    }
    else if ((read < end) && (text[read] == '\t'))
    {
        cut = 1ULL;
    }
    else
    {
        const unsigned long long room = ((end - read) < args->width) ? (end - read) : args->width;
        cut = cellul.span(&(CatenaFinitaCfg){.src = text + read, .cap = room, .other = " "});
    }
    memor.cpy(&(MemoriaCfg){.dst = args->mark + at, .src = text + read + cut, .bytes = end - read - cut});
    at += end - read - cut;
    if ((added == 0ULL) && (cut == 0ULL))
    {
        return at;
    }
    const CliPosition from = {line, 0ULL};
    const CliPosition to = {line, cut};
    const CliPosition ends = {line, added};
    if (view->cursor.line == line)
    {
        *args->cursor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->cursor, .from = from, .to = to,
                                           .end = ends, .after = (view->cursor.col > 0ULL) || !args->selected);
    }
    if (view->anchor.line == line)
    {
        *args->anchor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->anchor, .from = from, .to = to,
                                           .end = ends, .after = (view->anchor.col > 0ULL) || !args->selected);
    }
    return at;
}

// The selection's lines a step of indentation deeper, or a step shallower, and a blank line among several stays as it
// is. A step is a tab, or as many spaces of a step as lead the line. The selection goes with them, and a place at a
// line's start stays there where a selection is
int view_lines_indent(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const int tabs = args->view->indent.tabs == 1;
    const unsigned long long stop = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    const unsigned long long step = tabs ? 1ULL : stop;
    const unsigned long long lines = last - first + 1ULL;
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){first, 0ULL},
                   .to = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = args->deeper ? lines * step : 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    const int selected = EMBED_CALL(view_select, ViewCtx, .view_read = args->view);
    CliPosition cursor = args->view->cursor;
    CliPosition anchor = args->view->anchor;
    unsigned long long at = 0ULL;
    unsigned long long read = 0ULL;
    for (unsigned long long line = first; line <= last; line += 1ULL)
    {
        // the line to its newline, found a word at a time, and whether a byte of it is no blank
        const unsigned long long end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                  .text = consumed, .at = read, .size = size, .set = "\n");
        const int filled = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg, .text = consumed,
                                      .at = read, .size = end, .set = " \t") < end;
        at = EMBED_CALL(view_indent_line, ViewCtx, .view_read = args->view, .text = consumed, .from_u64 = read,
                        .to_u64 = end, .line = line, .mark = put, .at = at, .deeper = args->deeper,
                        .count = (filled || (lines == 1ULL)) ? step : 0ULL, .width = stop, .tabs = tabs,
                        .selected = selected, .cursor_pointer = &cursor, .anchor_pointer = &anchor);
        if (end < size)
        {
            put[at] = '\n';
            at += 1ULL;
        }
        read = end + 1ULL;
    }
    made->append_length = at;
    if (!EMBED_CALL(view_edit_trim, ViewCtx, .view = args->view, .made = made))
    {
        return 1;
    }
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// the end of the line of `text`, `size` bytes, that starts at `from_u64`: its newline, or the text's end, found a
// word at a time
EMBED_INLINE unsigned long long view_line_end(const ViewCtx *args)
{
    return EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->text,
                      .at = args->from_u64, .size = args->size, .set = "\n");
}

// the first byte of `text` from `from_u64` to before `to_u64` that is neither a space nor a tab, `to_u64` where none is
EMBED_INLINE unsigned long long view_line_blanks(const ViewCtx *args)
{
    const unsigned long long from = args->from_u64;
    return (from < args->to_u64) ? from + cellul.span(&(CatenaFinitaCfg){
                                              .src = &args->text[from], .cap = args->to_u64 - from, .other = " \t"})
                                 : from;
}

// The filled line `line` of the selection, its bytes from `from_u64` to `to_u64` of the edit's `text`, written into
// `mark` from `at`. Its first filled byte is at `start_value`. It gets the language's line mark as a comment, `count`
// bytes and `units_u64` units, at the indentation `col`. Where `marked` already, the mark and a space after it come
// out. The cursor and anchor on it go into `cursor_pointer` and `anchor_pointer`, the anchor after the edit where
// `after`. Where the writing goes on
EMBED_INLINE unsigned long long view_comment_line(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    const char *const text = args->text;
    const unsigned long long read = args->from_u64;
    const unsigned long long end = args->to_u64;
    const unsigned long long blanks = args->start_value;
    const unsigned long long token = args->count;
    const unsigned long long line = args->line;
    char *const put = args->mark;
    unsigned long long at = args->at;
    // the blanks are a byte a unit: a place among them is their count
    const unsigned long long place = args->marked ? blanks - read : args->col;
    const int spaced = (blanks + token < end) && (text[blanks + token] == ' ');
    const unsigned long long space_after = spaced ? 1ULL : 0ULL;
    const unsigned long long cut = args->marked ? (token + space_after) : 0ULL;
    const CliPosition from = {line, place};
    const CliPosition to = {line, place + (args->marked ? (cut - token) + args->units_u64 : 0ULL)};
    const CliPosition ends = {line, args->marked ? place : place + args->units_u64 + 1ULL};
    if (view->cursor.line == line)
    {
        *args->cursor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->cursor, .from = from, .to = to,
                                           .end = ends, .after = 1);
    }
    if (view->anchor.line == line)
    {
        *args->anchor_pointer = EMBED_CALL(view_position_map, ViewCtx, .place = view->anchor, .from = from, .to = to,
                                           .end = ends, .after = args->after);
    }
    memor.cpy(&(MemoriaCfg){.dst = put + at, .src = text + read, .bytes = place});
    at += place;
    if (!args->marked)
    {
        memor.cpy(&(MemoriaCfg){.dst = put + at, .src = view->comment_line, .bytes = token});
        at += token;
        put[at] = ' ';
        at += 1ULL;
    }
    const unsigned long long rest = read + place + cut;
    memor.cpy(&(MemoriaCfg){.dst = put + at, .src = text + rest, .bytes = end - rest});
    return at + (end - rest);
}

// The selection's filled lines become comments with the language's line mark, at the least indentation among them.
// Where each has its mark already, the mark and a space after it come out. The selection goes through each line's edit
int view_lines_comment(const ViewCtx *args)
{
    const unsigned long long token =
        cellul.len(&(CatenaFinitaCfg){.src = args->view->comment_line, .cap = sizeof(args->view->comment_line)});
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const unsigned long long lines = last - first + 1ULL;
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){first, 0ULL},
                   .to = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = lines * (token + 1ULL), .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    // the filled lines read: whether each begins with the mark past its blanks, and the least of their blanks
    int any = 0;
    int marked = 1;
    unsigned long long lead = ~0ULL;
    unsigned long long read = 0ULL;
    while (read <= size)
    {
        const unsigned long long end =
            EMBED_CALL(view_line_end, ViewCtx, .text = consumed, .size = size, .from_u64 = read);
        const unsigned long long blanks =
            EMBED_CALL(view_line_blanks, ViewCtx, .text = consumed, .from_u64 = read, .to_u64 = end);
        if (blanks < end)
        {
            any = 1;
            lead = (blanks - read < lead) ? blanks - read : lead;
            marked = marked && (end - blanks >= token) &&
                     (memor.cmp(&(MemoriaCfg){
                          .src = consumed + blanks, .other = args->view->comment_line, .bytes = token}) == 0);
        }
        read = end + 1ULL;
    }
    if (!any)
    {
        g_platform_guard->buf_release(made, g_cli_views_owner);
        return 1;
    }
    const int after = EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
                      EMBED_CALL(view_before, ViewCtx, .one = args->view->cursor, .other = args->view->anchor);
    const unsigned long long token_units =
        EMBED_CALL(cli_text_size_byte.units, CliTextSizeByteCfg, .text = args->view->comment_line, .size = token);
    CliPosition cursor = args->view->cursor;
    CliPosition anchor = args->view->anchor;
    unsigned long long at = 0ULL;
    read = 0ULL;
    for (unsigned long long line = first; line <= last; line += 1ULL)
    {
        const unsigned long long end =
            EMBED_CALL(view_line_end, ViewCtx, .text = consumed, .size = size, .from_u64 = read);
        const unsigned long long blanks =
            EMBED_CALL(view_line_blanks, ViewCtx, .text = consumed, .from_u64 = read, .to_u64 = end);
        if (blanks < end)
        {
            at = EMBED_CALL(view_comment_line, ViewCtx, .view_read = args->view, .text = consumed, .from_u64 = read,
                            .to_u64 = end, .start_value = blanks, .line = line, .mark = put, .at = at, .marked = marked,
                            .col = lead, .count = token, .units_u64 = token_units, .after = after,
                            .cursor_pointer = &cursor, .anchor_pointer = &anchor);
        }
        else
        {
            memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed + read, .bytes = end - read});
            at += end - read;
        }
        if (end < size)
        {
            put[at] = '\n';
            at += 1ULL;
        }
        read = end + 1ULL;
    }
    made->append_length = at;
    if (!EMBED_CALL(view_edit_trim, ViewCtx, .view = args->view, .made = made))
    {
        return 1;
    }
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// The selection wrapped in the language's block marks, and the selection stays on the same text. Where the marks wrap
// it already, the marks and a space inside each come out
int view_block_comment(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long open =
        cellul.len(&(CatenaFinitaCfg){.src = args->view->comment_open, .cap = sizeof(args->view->comment_open)});
    const unsigned long long close =
        cellul.len(&(CatenaFinitaCfg){.src = args->view->comment_close, .cap = sizeof(args->view->comment_close)});
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = from, .to = to,
                   .append_bytes = open + close + 2ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    const int wrapped =
        (size >= open + close) &&
        (memor.cmp(&(MemoriaCfg){.src = consumed, .other = args->view->comment_open, .bytes = open}) == 0) &&
        (memor.cmp(&(MemoriaCfg){.src = consumed + size - close, .other = args->view->comment_close, .bytes = close}) ==
         0);
    unsigned long long saved_from = 0ULL;
    unsigned long long saved_bytes = 0ULL;
    if (wrapped)
    {
        unsigned long long inner = open;
        unsigned long long stop = size - close;
        inner += ((inner < stop) && (consumed[inner] == ' ')) ? 1ULL : 0ULL;
        stop -= ((inner < stop) && (consumed[stop - 1ULL] == ' ')) ? 1ULL : 0ULL;
        saved_bytes = stop - inner;
        memor.cpy(&(MemoriaCfg){.dst = put, .src = consumed + inner, .bytes = saved_bytes});
        made->append_length = saved_bytes;
    }
    else
    {
        memor.cpy(&(MemoriaCfg){.dst = put, .src = args->view->comment_open, .bytes = open});
        put[open] = ' ';
        memor.cpy(&(MemoriaCfg){.dst = put + open + 1ULL, .src = consumed, .bytes = size});
        put[open + 1ULL + size] = ' ';
        memor.cpy(&(MemoriaCfg){.dst = put + open + 2ULL + size, .src = args->view->comment_close, .bytes = close});
        made->append_length = open + 2ULL + size + close;
        saved_from = open + 1ULL;
        saved_bytes = size;
    }
    const CliPosition start = EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = put, .bytes = saved_from);
    const CliPosition end =
        EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = put, .bytes = saved_from + saved_bytes);
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = end, .anchor = start);
    return 1;
}

// a line opened below the cursor's line at its indentation, the cursor on it; or above it, the cursor on that line
int view_line_insert(const ViewCtx *args)
{
    const unsigned long long line = args->view->cursor.line;
    const unsigned long long lead = EMBED_CALL(view_first_character, ViewCtx, .view = args->view, .line = line);
    const CliPosition place =
        args->below ? (CliPosition){line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line)}
                    : (CliPosition){line, 0ULL};
    // the lead is blanks, a byte a unit
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = place, .to = place,
                                         .append_bytes = lead + 1ULL, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    char *const put = made->put;
    unsigned long long at = 0ULL;
    if (args->below)
    {
        put[0] = '\n';
        at = 1ULL;
    }
    for (unsigned long long col = 0ULL; col < lead; col += 1ULL)
    {
        // a blank unit is a byte
        put[at] = (char)EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = line, .col = col);
        at += 1ULL;
    }
    if (!args->below)
    {
        put[at] = '\n';
        at += 1ULL;
    }
    made->append_length = at;
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!args->below)
    {
        const CliPosition saved = {line, lead};
        EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = saved, .anchor = saved);
    }
    return 1;
}

// the whole lines the selection touches selected, through the next line's start, the next line taken where the
// selection is whole lines already
void view_line_select(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view) && (from.col == 0ULL) && (to.col == 0ULL))
    {
        to.col = 1ULL;
    }
    const unsigned long long last = ((to.col == 0ULL) && (to.line > from.line)) ? to.line - 1ULL : to.line;
    args->view->anchor = (CliPosition){from.line, 0ULL};
    EMBED_CALL(view_move, ViewCtx, .view = args->view,
               .place = (last + 1ULL < count)
                            ? (CliPosition){last + 1ULL, 0ULL}
                            : (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
               .extend = 1, .saved = 0);
}
