// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// view_cursors.c: the cursors that a view holds beside its own, as VS Code's editor holds them. Add Cursor Above and
// Add Cursor Below add a cursor a line up or down from each cursor. Add Next Occurrence adds the next place of the
// selection's text as a selection, and Select All Occurrences selects every place of it.
//
// A key that moves or edits at a cursor runs at each cursor, from the first in the text to the last. The edits of one
// input undo as one step, and undo puts the cursors back. Cursors that come to one place, or whose selections overlap,
// become one. The view's own cursor is the one that stays.
#include "../messages/messages.h"
#include "view_internal.h"

// the cursors that the edits carry while the view runs an input at each of its cursors
ViewCarried g_view_carried;

// whether the selection of the cursor `one` is empty
EMBED_INLINE int view_cursor_empty(const CliViewCursor *one)
{
    return (one->cursor.line == one->anchor.line) && (one->cursor.col == one->anchor.col);
}

// the start of the selection of the cursor `one`, its anchor or its cursor, the one that comes first
EMBED_INLINE CliPosition view_cursor_start(const CliViewCursor *one)
{
    return EMBED_CALL(view_before, ViewCtx, .one = one->anchor, .other = one->cursor) ? one->anchor : one->cursor;
}

// the end of the selection of the cursor `one`, its anchor or its cursor, the one that comes last
EMBED_INLINE CliPosition view_cursor_end(const CliViewCursor *one)
{
    return EMBED_CALL(view_before, ViewCtx, .one = one->anchor, .other = one->cursor) ? one->cursor : one->anchor;
}

// The cursors of the view `view` copied into a temporary cell with room for `count` records at the least. Its own
// cursor comes first, then those beside it in the order they came. Returns the cell, or NULL where no cell is there.
// The caller gives it back
EMBED_INLINE CliViewCursor *view_cursors_list(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const unsigned long long held = (unsigned long long)view->others_count + 1ULL;
    const unsigned long long room = (args->count > held) ? args->count : held;
    CliViewCursor *const list = g_platform_guard->temporary_buf_alloc(room * sizeof(CliViewCursor), g_cli_views_owner);
    if (list == NULL)
    {
        return NULL;
    }
    list[0] = (CliViewCursor){view->cursor, view->anchor, view->goal, view->goal_saved};
    if (view->others_count != 0u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = view->others, .dst = list + 1, .bytes = (unsigned long long)view->others_count * sizeof(*list)});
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
EMBED_INLINE void view_cursors_sorted(const ViewCtx *args)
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
        memor.cpy(&(MemoriaCfg){
            .dst = args->order, .src = from, .bytes = (unsigned long long)args->count_u32 * sizeof(*args->order)});
    }
}

CliViewCursor *view_cursors_ordered(const ViewCtx *args)
{
    const unsigned int count = args->view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = args->view, .count = 2ULL * count);
    unsigned int *const order =
        (cursors != NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * count * sizeof(unsigned int), g_cli_views_owner)
            : NULL;
    if (order == NULL)
    {
        g_platform_guard->buf_release(cursors, g_cli_views_owner);
        return NULL;
    }
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + count,
               .count_u32 = count);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        cursors[count + at] = cursors[order[at]];
    }
    memor.cpy(
        &(MemoriaCfg){.dst = cursors, .src = cursors + count, .bytes = (unsigned long long)count * sizeof(*cursors)});
    g_platform_guard->buf_release(order, g_cli_views_owner);
    return cursors;
}

// The cursors of `cursors` in the order `order` gives, those that overlap made one, as VS Code makes them one. Two
// overlap where the later starts before the earlier ends, or at its end where either is empty. The one first in
// `cursors` stays, and its selection covers both, its cursor at the same end of it. The one that goes has its number
// cleared in `kept`
EMBED_INLINE void view_cursors_joined(const ViewCtx *args)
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
        const CliPosition end = view_cursor_end(&cursors[earlier]);
        const CliPosition start = view_cursor_start(&cursors[later]);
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
        const CliPosition first = view_cursor_start(&cursors[earlier]);
        const CliPosition later_end = view_cursor_end(&cursors[later]);
        const CliPosition last = EMBED_CALL(view_before, ViewCtx, .one = end, .other = later_end) ? later_end : end;
        const int forward =
            !EMBED_CALL(view_before, ViewCtx, .one = cursors[stays].cursor, .other = cursors[stays].anchor);
        cursors[stays].cursor = forward ? last : first;
        cursors[stays].anchor = forward ? first : last;
        kept[goes] = 0u;
        earlier = stays;
    }
}

// The `count_u32` cursors of `cursors` made the view's: those that overlap made one, the first its own cursor and the
// rest beside it in their order. The cursors past CLI_VIEW_CURSORS beside its own go. Returns how many stay with its
// own, 0 where no cell is there for the sort, and then the view keeps its cursors as they were
EMBED_INLINE unsigned int view_cursors_settle(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewCursor *const cursors = args->cursors;
    unsigned int *const order =
        g_platform_guard->temporary_buf_alloc(2ULL * args->count_u32 * sizeof(unsigned int), g_cli_views_owner);
    if (order == NULL)
    {
        return 0u;
    }
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + args->count_u32,
               .count_u32 = args->count_u32);
    EMBED_CALL(view_cursors_joined, ViewCtx, .cursors = cursors, .order = order, .work = order + args->count_u32,
               .count_u32 = args->count_u32);
    const unsigned int *const kept = order + args->count_u32;
    unsigned int count = 1u;
    for (unsigned int at = 1u; (at < args->count_u32) && (count <= CLI_VIEW_CURSORS); at += 1u)
    {
        if (kept[at] != 0u)
        {
            cursors[count] = cursors[at];
            count += 1u;
        }
    }
    g_platform_guard->buf_release(order, g_cli_views_owner);
    view->cursor = cursors[0].cursor;
    view->anchor = cursors[0].anchor;
    view->goal = cursors[0].goal;
    view->goal_saved = cursors[0].goal_saved;
    view->others_count = 0u;
    if ((count > 1u) && view_cell_taken(&view->others, (unsigned long long)CLI_VIEW_CURSORS * sizeof(CliViewCursor)))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = view->others, .src = cursors + 1, .bytes = (unsigned long long)(count - 1u) * sizeof(*cursors)});
        view->others_count = count - 1u;
    }
    return count;
}

// the view `view` scrolled to the place `place`, and its own cursor kept where it is
EMBED_INLINE void view_cursors_reveal(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliPosition own = view->cursor;
    view->cursor = args->place;
    view_follow(args);
    view->cursor = own;
}

void view_cursors_carry(const ViewCtx *args)
{
    CliViewCursor *const cursors = g_view_carried.cursor;
    for (unsigned int at = 0u; at < g_view_carried.count; at += 1u)
    {
        cursors[at].cursor =
            EMBED_CALL(view_position_map, ViewCtx, .place = cursors[at].cursor, .from = args->made_read->from,
                       .to = args->made_read->to, .end = args->made_read->end, .after = 0);
        cursors[at].anchor =
            EMBED_CALL(view_position_map, ViewCtx, .place = cursors[at].anchor, .from = args->made_read->from,
                       .to = args->made_read->to, .end = args->made_read->end, .after = 0);
    }
    if ((cursors != NULL) || (args->view->others_count == 0u))
    {
        return;
    }
    // An edit outside a run, at the view's own cursor alone, carries the cursors beside it in their cell
    CliViewCursor *const others = EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view->others,
                                             .count = args->view->others_count, .size = sizeof(CliViewCursor));
    if (others == NULL)
    {
        args->view->others_count = 0u;
        return;
    }
    g_view_carried = (ViewCarried){others, args->view->others_count, 0u, 0};
    view_cursors_carry(args);
    g_view_carried = (ViewCarried){NULL, 0u, 0u, 0};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->view->others,
                            .src = others,
                            .bytes = (unsigned long long)args->view->others_count * sizeof(*others)});
    g_platform_guard->buf_release(others, g_cli_views_owner);
}

// The cursors beside the view's own of the step the run wrote, kept in the step for undo and redo. The cursors before
// the run are the `count_u32` of `cursors` after the first, and those after it are the view's. A step that the run
// began takes the view's own cursor before the run, the first of `cursors`. A step that the run joined keeps the
// cursors it held before it. Where no cell is there, the step keeps none, and undo leaves one cursor
EMBED_INLINE void view_cursors_step_record(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (view->done == 0u)
    {
        return;
    }
    const unsigned long long step_at = (unsigned long long)(view->done - 1u) * sizeof(CliViewStep);
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->step, .offset = step_at, .dst = &step, .bytes = sizeof(step)});
    if (args->selected)
    {
        step.cursor_before = args->cursors[0].cursor;
        step.anchor_before = args->cursors[0].anchor;
    }
    step.cursor_after = view->cursor;
    step.anchor_after = view->anchor;
    // the cursors before: the run's own where it began the step, else those the step held, none where it held none
    const unsigned int before = args->selected           ? (args->count_u32 - 1u)
                                : (step.cursors != NULL) ? step.cursors_before
                                                         : 0u;
    const unsigned int after = view->others_count;
    const unsigned long long bytes = (unsigned long long)(before + after) * sizeof(CliViewCursor);
    CliViewCursor *const kept =
        (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_views_owner) : NULL;
    const CarcerMovableEntry *const cell =
        (kept != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_views_owner) : NULL;
    if (cell != NULL)
    {
        if (args->selected && (before != 0u))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = kept, .src = args->cursors + 1, .bytes = (unsigned long long)before * sizeof(*kept)});
        }
        else if (before != 0u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = step.cursors, .dst = kept, .bytes = (unsigned long long)before * sizeof(*kept)});
        }
        if (after != 0u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = view->others, .dst = kept + before, .bytes = (unsigned long long)after * sizeof(*kept)});
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = kept, .bytes = bytes});
    }
    g_platform_guard->buf_release(kept, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(step.cursors, g_cli_views_owner);
    step.cursors = cell;
    step.cursors_before = (cell != NULL) ? before : 0u;
    step.cursors_after = (cell != NULL) ? after : 0u;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = view->step, .offset = step_at, .src = &step, .bytes = sizeof(CliViewStep)});
}

int view_cursors_each(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    // the cursors as the run moves them, and after them the cursors as they were before it
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 2ULL * count);
    unsigned int *const order =
        (cursors != NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * count * sizeof(unsigned int), g_cli_views_owner)
            : NULL;
    if (order == NULL)
    {
        g_platform_guard->buf_release(cursors, g_cli_views_owner);
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = cursors + count, .src = cursors, .bytes = (unsigned long long)count * sizeof(*cursors)});
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + count,
               .count_u32 = count);
    // Which cursors in the order of the text let the input go, in the sort's work table, which is free after the sort.
    // A cursor that is not the one designated lets it go. Where the input runs once on each line, a cursor lets it go
    // where its first line is not past the last line of a cursor before it that ran
    unsigned int *const passed = order + count;
    const int lines = (args->runs & CLI_VIEW_RUNS_LINES) != 0u;
    unsigned long long covered = 0ULL;
    int any = 0;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const CliViewCursor *const one = &cursors[order[at]];
        const CliPosition start = view_cursor_start(one);
        const CliPosition end = view_cursor_end(one);
        const unsigned long long last = ((end.col == 0ULL) && (end.line > start.line)) ? end.line - 1ULL : end.line;
        const int met = lines && any && (start.line <= covered) && (args->designated == 0u);
        passed[at] = met || ((args->designated != 0u) && (order[at] != args->designated - 1u));
        covered = (!met && (last > covered)) ? last : covered;
        any = any || !met;
    }
    const int below = (args->runs & CLI_VIEW_RUNS_BELOW) != 0u;
    g_view_carried = (ViewCarried){cursors, count, 0u, 0};
    int taken = 1;
    for (unsigned int step = 0u; taken && (step < count); step += 1u)
    {
        const unsigned int at = below ? (count - 1u - step) : step;
        if (passed[at] != 0u)
        {
            continue;
        }
        CliViewCursor *const one = &cursors[order[at]];
        view->cursor = one->cursor;
        view->anchor = one->anchor;
        view->goal = one->goal;
        view->goal_saved = one->goal_saved;
        view->past = 0ULL;
        taken = args->run(args);
        *one = (CliViewCursor){view->cursor, view->anchor, view->goal, view->goal_saved};
    }
    const ViewCarried carried = g_view_carried;
    g_view_carried = (ViewCarried){NULL, 0u, 0u, 0};
    g_platform_guard->buf_release(order, g_cli_views_owner);
    if (EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count) == 0u)
    {
        view->cursor = cursors[0].cursor;
        view->anchor = cursors[0].anchor;
        view->others_count = 0u;
    }
    if (carried.edits != 0u)
    {
        EMBED_CALL(view_cursors_step_record, ViewCtx, .view = view, .cursors = cursors + count, .count_u32 = count,
                   .selected = carried.begun);
    }
    view->past = 0ULL;
    view_follow(args);
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    return taken;
}

void view_cursors_merged(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (view->others_count == 0u)
    {
        return;
    }
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 0ULL);
    if (cursors != NULL)
    {
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors,
                         .count_u32 = view->others_count + 1u);
    }
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
}

void view_cursors_none(const ViewCtx *args)
{
    args->view->others_count = 0u;
    args->view->occurrences_word = 0;
    EMBED_CALL(view_cursors_grown_dropped, ViewCtx, .view = args->view);
}

void view_cursors_step_put(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->others_count = 0u;
    view->occurrences_word = 0;
    const unsigned int count = args->after ? args->count_u32 : args->from_u32;
    const unsigned long long offset = args->after ? (unsigned long long)args->from_u32 * sizeof(CliViewCursor) : 0ULL;
    if ((args->entry == NULL) || (count == 0u) ||
        !view_cell_taken(&view->others, (unsigned long long)CLI_VIEW_CURSORS * sizeof(CliViewCursor)))
    {
        return;
    }
    CliViewCursor *const kept =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(CliViewCursor), g_cli_views_owner);
    if (kept == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry, .offset = offset, .dst = kept, .bytes = (unsigned long long)count * sizeof(*kept)});
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = view->others, .src = kept, .bytes = (unsigned long long)count * sizeof(*kept)});
    g_platform_guard->buf_release(kept, g_cli_views_owner);
    view->others_count = count;
}

int view_cursors_add(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 2ULL * count);
    if (cursors == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    // Each cursor moves a line up or down as the view moves its own, at the cells it keeps. A new cursor goes there,
    // and the view shows the new one that is furthest that way
    unsigned int added = count;
    CliPosition furthest = cursors[0].cursor;
    for (unsigned int at = 0u; (at < count) && (added <= CLI_VIEW_CURSORS); at += 1u)
    {
        view->cursor = cursors[at].cursor;
        view->anchor = cursors[at].cursor;
        view->goal = cursors[at].goal;
        view->goal_saved = cursors[at].goal_saved;
        EMBED_CALL(view_vertical, ViewCtx, .view = view, .by = args->forward ? 1LL : -1LL, .extend = 0);
        cursors[at].goal = view->goal;
        cursors[at].goal_saved = 1;
        cursors[added] = (CliViewCursor){view->cursor, view->cursor, view->goal, 1};
        added += 1u;
        const int further = args->forward ? EMBED_CALL(view_before, ViewCtx, .one = furthest, .other = view->cursor)
                                          : EMBED_CALL(view_before, ViewCtx, .one = view->cursor, .other = furthest);
        furthest = further ? view->cursor : furthest;
    }
    if (EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = added) == 0u)
    {
        view->cursor = cursors[0].cursor;
        view->anchor = cursors[0].anchor;
    }
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view, .place = furthest);
    return 1;
}

int view_cursor_pointed(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == NULL)
    {
        return 0;
    }
    // A press on a cursor with no selection takes that cursor out, where it is not the last. The cursor added last
    // takes the place of the view's own where the press takes out its own. Else a new cursor goes at the press
    unsigned int on = count;
    for (unsigned int at = 0u; (on == count) && (at < count); at += 1u)
    {
        on = (view_cursor_empty(&cursors[at]) && (cursors[at].cursor.line == args->place.line) &&
              (cursors[at].cursor.col == args->place.col))
                 ? at
                 : count;
    }
    unsigned int total = count;
    if ((on < count) && (count > 1u))
    {
        cursors[on] = cursors[count - 1u];
        total = count - 1u;
    }
    else if ((on == count) && (count <= CLI_VIEW_CURSORS))
    {
        cursors[count] = (CliViewCursor){args->place, args->place, 0ULL, 0};
        total = count + 1u;
    }
    (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = total);
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    return 1;
}

// whether the `count` cursors of `cursors` and of `others` have the same places and anchors, one by one
EMBED_INLINE int view_cursors_same(const CliViewCursor *cursors, const CliViewCursor *others, unsigned int count)
{
    int same = 1;
    for (unsigned int at = 0u; same && (at < count); at += 1u)
    {
        same = (cursors[at].cursor.line == others[at].cursor.line) &&
               (cursors[at].cursor.col == others[at].cursor.col) &&
               (cursors[at].anchor.line == others[at].anchor.line) && (cursors[at].anchor.col == others[at].anchor.col);
    }
    return same;
}

void view_cursors_grown_dropped(const ViewCtx *args)
{
    CliView *const view = args->view;
    for (unsigned int at = 0u; at < view->grown_sets_count; at += 1u)
    {
        (void)g_platform_guard->movable_buf_release(view->grown_sets[at], g_cli_views_owner);
        view->grown_sets[at] = NULL;
    }
    view->grown_sets_count = 0u;
}

// Whether the view's cursors are those that the last step of Expand Selection made, read into `cursors`, which holds
// as many as the view has
EMBED_INLINE int view_cursors_grown_still(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    const unsigned int top = view->grown_sets_count - 1u;
    if ((view->grown_sets_count == 0u) || (view->grown_sets_after[top] != count))
    {
        return 0;
    }
    CliViewCursor *const after =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * sizeof(CliViewCursor), g_cli_views_owner);
    if (after == NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->grown_sets[top],
                            .offset = (unsigned long long)view->grown_sets_before[top] * sizeof(CliViewCursor),
                            .dst = after,
                            .bytes = (unsigned long long)count * sizeof(CliViewCursor)});
    const int still = view_cursors_same(after, args->cursors, count);
    g_platform_guard->buf_release(after, g_cli_views_owner);
    return still;
}

int view_cursors_grown(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int before = view->others_count + 1u;
    CliViewCursor *const kept = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 0ULL);
    if (kept == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    // a step on top of steps that made other cursors starts the steps again
    if (!EMBED_CALL(view_cursors_grown_still, ViewCtx, .view = view, .cursors = kept))
    {
        EMBED_CALL(view_cursors_grown_dropped, ViewCtx, .view = view);
    }
    const int taken = EMBED_CALL(view_cursors_each, ViewCtx, .view = view, .run = args->run, .runs = CLI_VIEW_RUNS_EACH,
                                 .err_msg = args->err_msg);
    const unsigned int after = view->others_count + 1u;
    CliViewCursor *const made = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 0ULL);
    const int moved = (made != NULL) && ((after != before) || !view_cursors_same(kept, made, before));
    const unsigned long long bytes = (unsigned long long)(before + after) * sizeof(CliViewCursor);
    const CarcerMovableEntry *const cell = moved ? g_platform_guard->movable_buf_alloc(bytes, g_cli_views_owner) : NULL;
    if (cell != NULL)
    {
        // the oldest step goes where the steps are full
        if (view->grown_sets_count == CLI_VIEW_GROWN)
        {
            (void)g_platform_guard->movable_buf_release(view->grown_sets[0], g_cli_views_owner);
            for (unsigned int at = 1u; at < CLI_VIEW_GROWN; at += 1u)
            {
                view->grown_sets[at - 1u] = view->grown_sets[at];
                view->grown_sets_before[at - 1u] = view->grown_sets_before[at];
                view->grown_sets_after[at - 1u] = view->grown_sets_after[at];
            }
            view->grown_sets_count -= 1u;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .src = kept, .bytes = (unsigned long long)before * sizeof(CliViewCursor)});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell,
                                .offset = (unsigned long long)before * sizeof(CliViewCursor),
                                .src = made,
                                .bytes = (unsigned long long)after * sizeof(CliViewCursor)});
        view->grown_sets[view->grown_sets_count] = cell;
        view->grown_sets_before[view->grown_sets_count] = before;
        view->grown_sets_after[view->grown_sets_count] = after;
        view->grown_sets_count += 1u;
    }
    g_platform_guard->buf_release(made, g_cli_views_owner);
    g_platform_guard->buf_release(kept, g_cli_views_owner);
    return taken;
}

void view_cursors_shrunk(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewCursor *const current = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 0ULL);
    const int still =
        (current != NULL) && EMBED_CALL(view_cursors_grown_still, ViewCtx, .view = view, .cursors = current);
    g_platform_guard->buf_release(current, g_cli_views_owner);
    if (!still)
    {
        EMBED_CALL(view_cursors_grown_dropped, ViewCtx, .view = view);
        return;
    }
    const unsigned int top = view->grown_sets_count - 1u;
    const unsigned int before = view->grown_sets_before[top];
    CliViewCursor *const put =
        g_platform_guard->temporary_buf_alloc((unsigned long long)before * sizeof(CliViewCursor), g_cli_views_owner);
    if (put != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = view->grown_sets[top], .dst = put, .bytes = (unsigned long long)before * sizeof(CliViewCursor)});
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = put, .count_u32 = before);
        view_follow(args);
    }
    g_platform_guard->buf_release(put, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(view->grown_sets[top], g_cli_views_owner);
    view->grown_sets[top] = NULL;
    view->grown_sets_count = top;
}

int view_cursor_placed(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    if (args->at_u32 > count)
    {
        return 0;
    }
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == NULL)
    {
        return 0;
    }
    // Each end goes no further than the text: its line no further than the last, and its unit no further than its
    // line's end
    CliPosition ends[2] = {args->anchor, args->cursor};
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    for (unsigned int end = 0u; end < 2u; end += 1u)
    {
        ends[end].line = (ends[end].line < lines) ? ends[end].line : ((lines != 0ULL) ? lines - 1ULL : 0ULL);
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = ends[end].line);
        ends[end].col = (ends[end].col < length) ? ends[end].col : length;
    }
    cursors[args->at_u32] = (CliViewCursor){ends[1], ends[0], 0ULL, 0};
    const unsigned int total = (args->at_u32 == count) ? count + 1u : count;
    (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = total);
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view, .place = ends[1]);
    return 1;
}

// The selection of the cursor `cursors[0]` as UTF-8 into a temporary cell, sought with case and whole words where
// `exact`, else as find's case and whole words are set. The places of it in the text go into `found`, with a cell of
// CLI_VIEW_MATCHES of them. Returns 1, or 0 with why given where no cell is there. The caller gives back
// `found->match`
EMBED_INLINE int view_occurrences_found(const ViewCtx *args)
{
    const CliPosition from = view_cursor_start(&args->cursors[0]);
    const CliPosition to = view_cursor_end(&args->cursors[0]);
    const unsigned long long bytes =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = from, .to = to) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_views_owner);
    args->found->match =
        (text != NULL)
            ? g_platform_guard->temporary_buf_alloc(CLI_VIEW_MATCHES * sizeof(*args->found->match), g_cli_views_owner)
            : NULL;
    args->found->count = 0ULL;
    int sought = 0;
    if (args->found->match != NULL)
    {
        VerbaLinea line = {text, bytes, 0ULL};
        EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = from, .to = to, .out = &line);
        (void)mmgr_line_finish(&line);
        const CliDocNeedle needle = {text, 0, args->exact ? 1 : args->view->find_case,
                                     args->exact ? 1 : args->view->find_word};
        sought =
            EMBED_CALL(view_matches_find, ViewCtx, .view_read = args->view, .needle = &needle, .found = args->found);
    }
    g_platform_guard->buf_release(text, g_cli_views_owner);
    if (!sought)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-find"));
    }
    return sought;
}

// The `count_u32` cursors of `cursors` whose selections are empty, each given the word its place touches as its
// selection. A cursor that touches no word stays as it is. Returns 1 where the cursor `cursors[at_u32]` took a word
EMBED_INLINE int view_cursors_words(const ViewCtx *args)
{
    int took = 0;
    for (unsigned int at = 0u; at < args->count_u32; at += 1u)
    {
        CliViewCursor *const one = &args->cursors[at];
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        if (view_cursor_empty(one) && EMBED_CALL(view_word_span, ViewCtx, .view = args->view, .line = one->cursor.line,
                                                 .col = one->cursor.col, .from_u64s = &from, .to_u64s = &to))
        {
            one->anchor = (CliPosition){one->cursor.line, from};
            one->cursor = (CliPosition){one->cursor.line, to};
            one->goal_saved = 0;
            took = took || (at == args->at_u32);
        }
    }
    return took;
}

int view_occurrence_next(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-find"));
        return 0;
    }
    // The cursor added last leads. Where its selection is empty, each empty cursor takes its word, and the search
    // from here on seeks whole words with case
    const unsigned int last = count - 1u;
    if (view_cursor_empty(&cursors[last]))
    {
        if (EMBED_CALL(view_cursors_words, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count,
                       .at_u32 = last))
        {
            view->occurrences_word = 1;
        }
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count);
        g_platform_guard->buf_release(cursors, g_cli_views_owner);
        view_follow(args);
        return 1;
    }
    ViewMatchesFound found = {NULL, 0ULL};
    const int sought = EMBED_CALL(view_occurrences_found, ViewCtx, .view = view, .cursors = &cursors[last],
                                  .found = &found, .exact = view->occurrences_word, .err_msg = args->err_msg);
    // The next place after the leading selection's end that no cursor selects, round past the text's end to its start
    const CliPosition after = view_cursor_end(&cursors[last]);
    long long chosen = -1LL;
    for (unsigned long long pass = 0ULL; sought && (chosen < 0LL) && (pass < 2ULL); pass += 1ULL)
    {
        for (unsigned long long at = 0ULL; (chosen < 0LL) && (at < found.count); at += 1ULL)
        {
            const CliPosition start = {found.match[at][0], found.match[at][1]};
            const CliPosition end = {found.match[at][0], found.match[at][2]};
            int taken = (pass == 0ULL) && EMBED_CALL(view_before, ViewCtx, .one = start, .other = after);
            for (unsigned int each = 0u; !taken && (each < count); each += 1u)
            {
                const CliPosition one_start = view_cursor_start(&cursors[each]);
                const CliPosition one_end = view_cursor_end(&cursors[each]);
                taken = (one_start.line == start.line) && (one_start.col == start.col) && (one_end.line == end.line) &&
                        (one_end.col == end.col);
            }
            // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
            chosen = taken ? -1LL : (long long)at;
        }
    }
    if (chosen >= 0LL)
    {
        const unsigned long long at = (unsigned long long)chosen;
        cursors[count] = (CliViewCursor){(CliPosition){found.match[at][0], found.match[at][2]},
                                         (CliPosition){found.match[at][0], found.match[at][1]}, 0ULL, 0};
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count + 1u);
        EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view,
                   .place = (CliPosition){found.match[at][0], found.match[at][2]});
    }
    g_platform_guard->buf_release(found.match, g_cli_views_owner);
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    return sought;
}

int view_occurrences_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewCursor own = {view->cursor, view->anchor, view->goal, view->goal_saved};
    // an empty selection takes the word its place touches, and the search seeks whole words with case
    const int exact = view_cursor_empty(&own);
    if (exact && !EMBED_CALL(view_cursors_words, ViewCtx, .view = view, .cursors = &own, .count_u32 = 1u, .at_u32 = 0u))
    {
        return 1;
    }
    ViewMatchesFound found = {NULL, 0ULL};
    if (!EMBED_CALL(view_occurrences_found, ViewCtx, .view = view, .cursors = &own, .found = &found, .exact = exact,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(found.match, g_cli_views_owner);
        return 0;
    }
    // the view's own selection first, then every other place of its text, CLI_VIEW_CURSORS of them at max
    const unsigned long long room = ((found.count < CLI_VIEW_CURSORS) ? found.count : CLI_VIEW_CURSORS) + 1ULL;
    CliViewCursor *const cursors =
        g_platform_guard->temporary_buf_alloc(room * sizeof(CliViewCursor), g_cli_views_owner);
    if (cursors != NULL)
    {
        cursors[0] = own;
        const CliPosition own_start = view_cursor_start(&own);
        unsigned int count = 1u;
        for (unsigned long long at = 0ULL; (at < found.count) && (count < room); at += 1ULL)
        {
            const int same = (found.match[at][0] == own_start.line) && (found.match[at][1] == own_start.col);
            if (!same)
            {
                cursors[count] = (CliViewCursor){(CliPosition){found.match[at][0], found.match[at][2]},
                                                 (CliPosition){found.match[at][0], found.match[at][1]}, 0ULL, 0};
                count += 1u;
            }
        }
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count);
        view->occurrences_word = exact;
        view_follow(args);
    }
    g_platform_guard->buf_release(cursors, g_cli_views_owner);
    g_platform_guard->buf_release(found.match, g_cli_views_owner);
    if (cursors == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-find"));
    }
    return cursors != NULL;
}

unsigned int view_cursors_frame(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    CliViewCursor *const others = EMBED_CALL(view_cell_copy, ViewCtx, .entry = view->others,
                                             .count = view->others_count, .size = sizeof(CliViewCursor));
    unsigned int count = 0u;
    for (unsigned int at = 0u; (others != NULL) && (at < view->others_count); at += 1u)
    {
        const CliPosition start = view_cursor_start(&others[at]);
        const CliPosition end = view_cursor_end(&others[at]);
        if ((end.line < args->first) || (start.line > args->last))
        {
            continue;
        }
        if (args->frame != NULL)
        {
            args->frame->other[count] = (CliViewFrameCursor){others[at].cursor, others[at].anchor};
        }
        count += 1u;
    }
    g_platform_guard->buf_release(others, g_cli_views_owner);
    return count;
}
