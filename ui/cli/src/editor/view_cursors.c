// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_cursors.c: the calls of view_cursors.h, with the steps that only they take
#include "view_cursors.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/develop/servers/servers_internal.h"
#include "../../../../includes/program/command_line/command_line.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "../../../../includes/text/text.h"
#include "../preview/preview.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
#include "pages.h"
#include "view_edits.h"
#include "view_keys.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_types.h"
#include "view_units.h"
#include "vim.h"

EMBED_INLINE void view_cursors_merge_pass(const ViewCtx *args);
static void view_span_save(const SpannedCfg *args);

// The place `at` kept on the same record as the record at `from` moves to `to`, the records between one place. -1
// stays -1
int view_place_moved(const ViewPlaceMoveCtx *args)
{
    const int at = args->at;
    const int from = args->from;
    const int to = args->to;
    if ((at < 0) || (from == to))
    {
        return at;
    }
    if (at == from)
    {
        return to;
    }
    if ((from < to) && (at > from) && (at <= to))
    {
        return at - 1;
    }
    if ((from > to) && (at >= to) && (at < from))
    {
        return at + 1;
    }
    return at;
}

// whether one place is before another
int view_before(const ViewCtx *args)
{
    return (args->one.line < args->other.line) ||
           ((args->one.line == args->other.line) && (args->one.col < args->other.col));
}

// the selection's ends in order, `from` first
void view_selection(const ViewCtx *args)
{
    Position *from = args->from_pointer;
    Position *to = args->to_pointer;
    const int anchored =
        EMBED_CALL(view_before, ViewCtx, .one = args->view_read->anchor, .other = args->view_read->cursor);
    *from = anchored ? args->view_read->anchor : args->view_read->cursor;
    *to = anchored ? args->view_read->cursor : args->view_read->anchor;
}

int view_select(const ViewCtx *args)
{
    return (args->view_read->cursor.line != args->view_read->anchor.line) ||
           (args->view_read->cursor.col != args->view_read->anchor.col);
}

// whether the selection of the cursor `one` is empty
int view_cursor_empty(const CliViewCursor *one)
{
    return (one->cursor.line == one->anchor.line) && (one->cursor.col == one->anchor.col);
}

// the start of the selection of the cursor `one`, its anchor or its cursor, the one that comes first
Position view_cursor_start(const CliViewCursor *one)
{
    return EMBED_CALL(view_before, ViewCtx, .one = one->anchor, .other = one->cursor) ? one->anchor : one->cursor;
}

// the end of the selection of the cursor `one`, its anchor or its cursor, the one that comes last
Position view_cursor_end(const CliViewCursor *one)
{
    return EMBED_CALL(view_before, ViewCtx, .one = one->anchor, .other = one->cursor) ? one->cursor : one->anchor;
}

// The cursors of the view `view` copied into a temporary cell with room for `count` records at the least. Its own
// cursor comes first, then those beside it in the order they came. Returns the cell, or EMBED_NULL where no cell is
// there. The caller gives it back
CliViewCursor *view_cursors_list(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const unsigned long long held = (unsigned long long)view->others_count + 1ULL;
    const unsigned long long room = (args->count > held) ? args->count : held;
    CliViewCursor *const list =
        g_platform_guard->temporary_buf_alloc(room * EMBED_SIZEOF(CliViewCursor), g_views_owner);
    if (list == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    list[0] = (CliViewCursor){view->cursor, view->anchor, view->goal, view->goal_saved};
    if (view->others_count != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->others,
                                .dst = list + 1,
                                .bytes = (unsigned long long)view->others_count * EMBED_SIZEOF(*list)});
    }
    return list;
}

// One pass of the merge sort of the `count_u32` cursors of `cursors`: each two runs of `width` numbers in `order`
// merged into `work` by the starts of their selections. Level ones keep their order
EMBED_INLINE void view_cursors_merge_pass(const ViewCtx *args)
{
    const unsigned int *const from = args->order;
    unsigned int *const into = args->work;
    // the width of a pass is below the count of cursors, which an unsigned int counts
    const unsigned int width = (unsigned int)args->width;
    for (unsigned int first = 0u; first < args->count_u32; first += 2u * width)
    {
        const unsigned int middle = (first + width < args->count_u32) ? first + width : args->count_u32;
        const unsigned int end = (first + (2u * width) < args->count_u32) ? first + (2u * width) : args->count_u32;
        unsigned int left = first;
        unsigned int right = middle;
        for (unsigned int at = first; at < end; at += 1u)
        {
            const int take_left =
                (left < middle) &&
                ((right >= end) ||
                 !EMBED_CALL(view_before, ViewCtx, .one = view_cursor_start(&args->cursors[from[right]]),
                             .other = view_cursor_start(&args->cursors[from[left]])));
            into[at] = take_left ? from[left] : from[right];
            left += take_left ? 1u : 0u;
            right += take_left ? 0u : 1u;
        }
    }
}

// The numbers of the `count_u32` cursors of `cursors` into `order`, in the order of the starts of their selections.
// `work` is a table of as many. It is a merge sort, and level ones keep their order
void view_cursors_sorted(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->count_u32; at += 1u)
    {
        args->order[at] = at;
    }
    unsigned int *from = args->order;
    unsigned int *into = args->work;
    for (unsigned int width = 1u; width < args->count_u32; width *= 2u)
    {
        EMBED_CALL(view_cursors_merge_pass, ViewCtx, .cursors = args->cursors, .order = from, .work = into,
                   .width = width, .count_u32 = args->count_u32);
        unsigned int *const was = from;
        from = into;
        into = was;
    }
    if (from != args->order)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->order,
                                .src = from,
                                .bytes = (unsigned long long)args->count_u32 * EMBED_SIZEOF(*args->order)});
    }
}

CliViewCursor *view_cursors_ordered(const ViewCtx *args)
{
    const unsigned int count = args->view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = args->view, .count = 2ULL * count);
    unsigned int *const order =
        (cursors != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * count * EMBED_SIZEOF(unsigned int), g_views_owner)
            : EMBED_NULL;
    if (order == EMBED_NULL)
    {
        g_platform_guard->buf_release(cursors, g_views_owner);
        return EMBED_NULL;
    }
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + count,
               .count_u32 = count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cursors[count + at] = cursors[order[at]];
    }
    memor.cpy(&(MemoriaCfg){
        .dst = cursors, .src = cursors + count, .bytes = (unsigned long long)count * EMBED_SIZEOF(*cursors)});
    g_platform_guard->buf_release(order, g_views_owner);
    return cursors;
}

// The cursors of `cursors` in the order `order` gives, those that overlap made one, as VS Code makes them one. Two
// overlap where the later starts before the earlier ends, or at its end where either is empty. The one first in
// `cursors` stays, and its selection covers both, its cursor at the same end of it. The one that goes has its number
// cleared in `kept`
void view_cursors_joined(const ViewCtx *args)
{
    CliViewCursor *const cursors = args->cursors;
    unsigned int *const kept = args->work;
    for (unsigned int at = 0u; at < args->count_u32; at += 1u)
    {
        kept[at] = 1u;
    }
    unsigned int earlier = args->order[0];
    for (unsigned int at = 1u; at < args->count_u32; at += 1u)
    {
        const unsigned int later = args->order[at];
        const Position end = view_cursor_end(&cursors[earlier]);
        const Position start = view_cursor_start(&cursors[later]);
        const int either_empty = view_cursor_empty(&cursors[earlier]) || view_cursor_empty(&cursors[later]);
        const int overlap = EMBED_CALL(view_before, ViewCtx, .one = start, .other = end) ||
                            (either_empty && (start.line == end.line) && (start.col == end.col));
        if (!overlap)
        {
            earlier = later;
            continue;
        }
        const unsigned int stays = (earlier < later) ? earlier : later;
        const unsigned int goes = (earlier < later) ? later : earlier;
        const Position first = view_cursor_start(&cursors[earlier]);
        const Position later_end = view_cursor_end(&cursors[later]);
        const Position last = EMBED_CALL(view_before, ViewCtx, .one = end, .other = later_end) ? later_end : end;
        const int forward =
            !EMBED_CALL(view_before, ViewCtx, .one = cursors[stays].cursor, .other = cursors[stays].anchor);
        cursors[stays].cursor = forward ? last : first;
        cursors[stays].anchor = forward ? first : last;
        kept[goes] = 0u;
        earlier = stays;
    }
}

unsigned int view_cursors_frame(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    CliViewCursor *const others = EMBED_CALL(view_cell_copy, ViewCtx, .entry = view->others,
                                             .count = view->others_count, .size = EMBED_SIZEOF(CliViewCursor));
    unsigned int count = 0u;
    for (unsigned int at = 0u; (others != EMBED_NULL) && (at < view->others_count); at += 1u)
    {
        const Position start = view_cursor_start(&others[at]);
        const Position end = view_cursor_end(&others[at]);
        if ((end.line < args->first) || (start.line > args->last))
        {
            continue;
        }
        if (args->frame != EMBED_NULL)
        {
            args->frame->other[count] = (ViewFrameCursor){others[at].cursor, others[at].anchor};
        }
        count += 1u;
    }
    g_platform_guard->buf_release(others, g_views_owner);
    return count;
}

// A place carried through the edit of the span from `from` to `to` by text that ends at `end`. Before the span it
// stays. Inside it, it goes to the span's start, or with `after` to the text's end. Past it, it moves with the span's
// end. A place at the span's start goes on only with `after`
Position view_position_map(const ViewCtx *args)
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
        return (Position){args->end.line, args->end.col + args->place.col - args->to.col};
    }
    return (Position){args->place.line + args->end.line - args->to.line, args->place.col};
}

static void view_span_save(const SpannedCfg *args)
{
    SymbolPosition from = args->from;
    SymbolPosition to = args->to;
    CliViewSpan *const span = (CliViewSpan *)args->context;
    if (!span->found)
    {
        span->found = 1;
        span->from = from;
        span->to = to;
    }
}

// the spans that hold the selection read off the text the document gives
void view_grow_spans(const EachTextLengthCfg *args)
{
    ViewGrowRead *const grow = (ViewGrowRead *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    grow->read = EMBED_CALL(
        symbols_path_text_size_context_err_msg_from_symbol_position.spans,
        SymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg, .path = grow->view->path, .text = args->text,
        .size = args->length,
        .from_symbol_position = (SymbolPosition){(unsigned int)grow->from.line, (unsigned int)grow->from.col},
        .to_symbol_position = (SymbolPosition){(unsigned int)grow->to.line, (unsigned int)grow->to.col},
        .each_spanned = view_span_save, .context = &grow->span, .err_msg = grow->err_msg);
}

// whether the selection is Expand Selection's last, with a step to take back
int view_still_grow(const ViewCtx *args)
{
    return (args->view_read->grown_count != 0u) &&
           (args->view_read->cursor.line == args->view_read->grown_cursor.line) &&
           (args->view_read->cursor.col == args->view_read->grown_cursor.col) &&
           (args->view_read->anchor.line == args->view_read->grown_anchor.line) &&
           (args->view_read->anchor.col == args->view_read->grown_anchor.col);
}
