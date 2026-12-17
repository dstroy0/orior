// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_lines.c: the view's lines, folds and columns, the moves of the cursor, the selection and the find.
//
// A column is in UTF-16 units, as the text's lines are in the store. The call reads the pointer's cell into a
// column, with tabs set to their stops.
#include "../../../../includes/messages/messages.h"
#include "view_internal.h"

// the text's lines: how many, as far as the pages' index read for a paged text
unsigned long long view_lines(const ViewCtx *args)
{
    if (args->view_read->paged)
    {
        unsigned long long lines = 0ULL;
        int whole = 0;
        return EMBED_CALL(cli_pages.count, CliPagesCfg, .key = args->view_read->key, .lines = &lines, .whole = &whole)
                   ? lines
                   : 0ULL;
    }
    CliShape shape;
    return EMBED_CALL(cli_document_text.shape, CliDocumentTextCfg, .key = args->view_read->key, .shape = &shape)
               ? shape.lines
               : 0ULL;
}

// The closed fold that hides `line`, its first line above the line and its last at or below it, into `hide_timer`.
// It is the outermost where more do. Returns 1, or 0 where none does
EMBED_INLINE int view_hide_timer(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view_read->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->fold,
                                                                     .offset = (unsigned long long)at * sizeof(fold),
                                                                     .dst = &fold,
                                                                     .bytes = sizeof(fold)});
        if ((fold.first < args->line) && (args->line <= fold.last))
        {
            *args->hide_timer = fold;
            return 1;
        }
    }
    return 0;
}

// 1 where the units from `from_u64` to before `to_u64` of `units_read` are spaces and tabs alone. They go into a
// temporary cell as UTF-8, and a span of blanks measures them there
EMBED_INLINE int view_units_blank(const ViewCtx *args)
{
    const unsigned long long count = args->to_u64 - args->from_u64;
    if (count == 0ULL)
    {
        return 1;
    }
    // a unit is three bytes of UTF-8 at max
    const unsigned long long bytes = (3ULL * count) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_cli_views_owner);
    if (text == NULL)
    {
        return 0;
    }
    VerbaLinea written = {text, bytes, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &written,
               .units = args->units_read + args->from_u64, .count = count);
    const int blank = cellul.span(&(CatenaFinitaCfg){.src = text, .cap = written.at, .other = " \t"}) == written.at;
    g_platform_guard->buf_release(text, g_cli_views_owner);
    return blank;
}

// The units of the line `line` into a temporary cell, and their count into `capacity_pointer`. A paged text reads
// the line through the pages. The caller gives the cell back. The call gives NULL where no cell is there
EMBED_INLINE unsigned short *view_units_alloc(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    *args->capacity_pointer = 0ULL;
    if (view->paged)
    {
        const char *text = NULL;
        unsigned long long count = 0ULL;
        char *const cell =
            EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = view->key, .from = args->line,
                       .to = args->line + 1ULL, .line = &text, .count = &count, .owner = g_cli_views_owner);
        unsigned short *units = NULL;
        if ((cell != NULL) && (count != 0ULL))
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
            units = g_platform_guard->temporary_buf_alloc((size + 1ULL) * sizeof(*units), g_cli_views_owner);
            if (units != NULL)
            {
                *args->capacity_pointer = EMBED_CALL(view_units_get, ViewCtx, .text = text, .size = size,
                                                     .units = units, .capacity = size + 1ULL);
            }
        }
        g_platform_guard->buf_release(cell, g_cli_views_owner);
        return units;
    }
    // the line's count first, then its units, each read as a job of the store
    unsigned long long length = 0ULL;
    if (EMBED_CALL(cli_document_line_units, CliDocumentLineUnitsCfg, .key = view->key, .line = args->line,
                   .count = &length, .dst = NULL, .capacity = 0ULL, .from = 0ULL) == 0ULL)
    {
        return NULL;
    }
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc((length + 1ULL) * sizeof(*units), g_cli_views_owner);
    if (units != NULL)
    {
        unsigned long long count = 0ULL;
        (void)EMBED_CALL(cli_document_line_units, CliDocumentLineUnitsCfg, .key = view->key, .line = args->line,
                         .count = &count, .dst = units, .capacity = length, .from = 0ULL);
        *args->capacity_pointer = (count < length) ? count : length;
    }
    return units;
}

// 1 where Hide Comments is on and the line `line` holds a comment and blanks alone, as the line's runs name them.
// The cursor's line stays on display. A line with no runs yet stays too, until the walk colors it
EMBED_INLINE int view_comment_hides(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    if (!g_view_comments_hidden || (args->line == view->cursor.line))
    {
        return 0;
    }
    const unsigned int runs = EMBED_CALL(cli_document_line_run_table.count, CliDocumentLineRunCfg, .key = view->key,
                                         .line = args->line, .mirrored = 0);
    if (runs == 0u)
    {
        return 0;
    }
    // a grammar with no comment name gives the count of its names, which no run has
    const unsigned int comment =
        EMBED_CALL(cli_document_names.place, CliDocumentNamesCfg, .key = view->key, .text = "comment");
    unsigned long long length = 0ULL;
    unsigned short *const units =
        EMBED_CALL(view_units_alloc, ViewCtx, .view_read = view, .line = args->line, .capacity_pointer = &length);
    if (units == NULL)
    {
        return 0;
    }
    // Each run reaches to the next run's column, and the last to the line's end. A comment's run marks the line. Any
    // other run, and the units before the first run, hold blanks alone, or the line shows
    unsigned int column = 0u;
    (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = view->key, .line = args->line,
                     .mirrored = 0, .run = 0u, .column = &column);
    int commented = 0;
    int code = !EMBED_CALL(view_units_blank, ViewCtx, .units_read = units, .from_u64 = 0ULL,
                           .to_u64 = (column < length) ? column : length);
    for (unsigned int run = 0u; (run < runs) && !code; run += 1u)
    {
        unsigned int name = 0u;
        (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = view->key, .line = args->line,
                         .mirrored = 0, .run = run, .name = &name);
        unsigned long long following = length;
        if (run + 1u < runs)
        {
            unsigned int next_column = 0u;
            (void)EMBED_CALL(cli_document_line_run_table.read, CliDocumentLineRunCfg, .key = view->key,
                             .line = args->line, .mirrored = 0, .run = run + 1u, .column = &next_column);
            following = (next_column < length) ? next_column : length;
        }
        const unsigned long long from = (column < following) ? column : following;
        if (name == comment)
        {
            commented = 1;
        }
        else
        {
            code = !EMBED_CALL(view_units_blank, ViewCtx, .units_read = units, .from_u64 = from, .to_u64 = following);
        }
        // the columns of a line are below 2^32, as the runs hold them
        column = (unsigned int)following;
    }
    g_platform_guard->buf_release(units, g_cli_views_owner);
    return commented && !code;
}

// The first line from `line` down that no closed fold and no Hide Comments hides. The count of the text's lines where
// they hide each line from `line` on
EMBED_INLINE unsigned long long view_shown_below(const ViewCtx *args)
{
    const unsigned long long lines = view_lines(args);
    unsigned long long line = args->line;
    CliViewFold hide_timer;
    while (line < lines)
    {
        if (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = args->view_read, .line = line, .hide_timer = &hide_timer))
        {
            line = hide_timer.last + 1ULL;
        }
        else if (EMBED_CALL(view_comment_hides, ViewCtx, .view_read = args->view_read, .line = line))
        {
            line += 1ULL;
        }
        else
        {
            return line;
        }
    }
    return lines;
}

// `line` where no closed fold and no Hide Comments hides it. Else, up, the first line of the fold that hides it, or the
// first line on display above a hidden comment. A comment on the first line gives the first line on display below it.
// Down, the first line on display after it, or the last line on display where none follows. The cursor's line is on
// display. Thus a line on display is always there
unsigned long long view_displayed_up(const ViewCtx *args)
{
    unsigned long long line = args->line;
    CliViewFold hide_timer;
    int moved = 1;
    while (moved)
    {
        if (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = args->view_read, .line = line, .hide_timer = &hide_timer))
        {
            line = hide_timer.first;
        }
        else if ((line > 0ULL) && EMBED_CALL(view_comment_hides, ViewCtx, .view_read = args->view_read, .line = line))
        {
            line -= 1ULL;
        }
        else
        {
            moved = 0;
        }
    }
    if ((line == 0ULL) && EMBED_CALL(view_comment_hides, ViewCtx, .view_read = args->view_read, .line = 0ULL))
    {
        const unsigned long long below =
            EMBED_CALL(view_shown_below, ViewCtx, .view_read = args->view_read, .line = 0ULL);
        return (below < view_lines(args)) ? below : 0ULL;
    }
    return line;
}

unsigned long long view_displayed_down(const ViewCtx *args)
{
    const unsigned long long lines = view_lines(args);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long below =
        EMBED_CALL(view_shown_below, ViewCtx, .view_read = args->view_read, .line = args->line);
    return (below <= last) && (below < lines)
               ? below
               : EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view_read, .line = last);
}

// the line `count` lines displayed below `line`, the last displayed where fewer follow; and the one `count` lines
// displayed above it, the first where fewer lead
unsigned long long view_down(const ViewCtx *args)
{
    const unsigned long long lines = view_lines(args);
    unsigned long long at = view_displayed_up(args);
    for (unsigned long long step = 0ULL; (step < args->count) && (at + 1ULL < lines); step += 1ULL)
    {
        const unsigned long long next =
            EMBED_CALL(view_displayed_down, ViewCtx, .view_read = args->view_read, .line = at + 1ULL);
        if (next <= at)
        {
            break;
        }
        at = next;
    }
    return at;
}

unsigned long long view_up(const ViewCtx *args)
{
    unsigned long long at = view_displayed_up(args);
    for (unsigned long long step = 0ULL; (step < args->count) && (at > 0ULL); step += 1ULL)
    {
        at = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view_read, .line = at - 1ULL);
    }
    return at;
}

// how many lines displayed are from `top` to before `line`, `max` at max
EMBED_INLINE unsigned long long view_rows_to(const ViewCtx *args)
{
    unsigned long long rows = 0ULL;
    unsigned long long at = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view_read, .line = args->top);
    while ((at < args->line) && (rows < args->max))
    {
        const unsigned long long next =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view_read, .line = at, .count = 1ULL);
        if (next <= at)
        {
            break;
        }
        at = next;
        rows += 1ULL;
    }
    return rows;
}

// A fold sought among the text's: the line sought, the fold found, its first line and the last it hides, and whether
// one was
typedef struct
{
    unsigned long long line;
    unsigned long long first;
    unsigned long long last;
    int found;
} CliViewFoldNeedle;

// the text's fold opened on the line sought taken; the innermost of those that open on it or above it and reach it
static void view_fold_match(const CliFoldEachCfg *args)
{
    unsigned long long first = args->first;
    unsigned long long last = args->last;
    CliViewFoldNeedle *const needle = args->context;
    if (first == needle->line)
    {
        needle->first = first;
        needle->last = last;
        needle->found = 1;
    }
}

static void view_fold_innermost(const CliFoldEachCfg *args)
{
    unsigned long long first = args->first;
    unsigned long long last = args->last;
    CliViewFoldNeedle *const needle = args->context;
    if ((first <= needle->line) && (needle->line <= last) && (!needle->found || (first > needle->first)))
    {
        needle->first = first;
        needle->last = last;
        needle->found = 1;
    }
}

// the closed fold opened on `first` given the last line the text's fold there hides now
static void view_fold_refresh(const CliFoldEachCfg *args)
{
    unsigned long long last = args->last;
    const CliView *const view = args->context;
    for (unsigned int at = 0u; at < view->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = view->fold, .offset = (unsigned long long)at * sizeof(fold), .dst = &fold, .bytes = sizeof(fold)});
        if (fold.first == args->first)
        {
            fold.last = last;
            {
                const CliViewFold fold_put = fold;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = view->fold,
                                        .offset = (unsigned long long)at * sizeof(fold_put),
                                        .src = &fold_put,
                                        .bytes = sizeof(fold_put)});
            }
        }
    }
}

// The closed folds' last lines read again from the text's folds, which its coloring moves. A closed fold the text
// folds no more at stays until an edit touches it
void view_folds_refresh(const ViewCtx *args)
{
    if (args->view->folds != 0u)
    {
        (void)EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = args->view->key,
                         .each_fold_each = view_fold_refresh, .context = args->view);
    }
}

// A fold from `first` to `last` put among the closed, in the order of their first lines. Where one is there, it gets
// the last. Returns 1, or 0 where no cell is there to take
EMBED_INLINE int view_fold_append(const ViewCtx *args)
{
    unsigned long long last = args->last;
    unsigned int at = 0u;
    CliViewFold found = {0ULL, 0ULL};
    int below = 1;
    while (below && (at < args->view->folds))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->fold,
                                                                     .offset = (unsigned long long)at * sizeof(found),
                                                                     .dst = &found,
                                                                     .bytes = sizeof(found)});
        below = found.first < args->first;
        at += below ? 1u : 0u;
    }
    if (!below && (found.first == args->first))
    {
        found.last = last;
        {
            const CliViewFold fold_put = found;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->view->fold,
                                    .offset = (unsigned long long)at * sizeof(fold_put),
                                    .src = &fold_put,
                                    .bytes = sizeof(fold_put)});
        }
        return 1;
    }
    if ((args->view->folds == CLI_VIEW_FOLDS) ||
        !view_cell_taken(&args->view->fold, (unsigned long long)CLI_VIEW_FOLDS * sizeof(CliViewFold)))
    {
        return 0;
    }
    args->view->folds_capacity = CLI_VIEW_FOLDS;
    for (unsigned int after = args->view->folds; after > at; after -= 1u)
    {
        {
            CliViewFold fold_put = {0ULL, 0ULL};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = args->view->fold,
                                    .offset = (unsigned long long)(after - 1u) * sizeof(fold_put),
                                    .dst = &fold_put,
                                    .bytes = sizeof(fold_put)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->view->fold,
                                    .offset = (unsigned long long)after * sizeof(fold_put),
                                    .src = &fold_put,
                                    .bytes = sizeof(fold_put)});
        }
    }
    {
        const CliViewFold fold_put = (CliViewFold){args->first, last};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->view->fold,
                                .offset = (unsigned long long)at * sizeof(fold_put),
                                .src = &fold_put,
                                .bytes = sizeof(fold_put)});
    }
    args->view->folds += 1u;
    return 1;
}

// The closed folds moved with `edit`. Those below the lines it writes over move by the lines it adds less those it
// takes out. One it touches opens: its first line with lines added or taken, or the lines it hides
void view_folds_edit(const ViewCtx *args)
{
    const unsigned long long added = EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = args->edit->text,
                                                .size = args->edit->length, .byte = '\n');
    const unsigned long long removed = args->edit->to.line - args->edit->from.line;
    unsigned int saved = 0u;
    for (unsigned int at = 0u; at < args->view->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->fold,
                                                                     .offset = (unsigned long long)at * sizeof(fold),
                                                                     .dst = &fold,
                                                                     .bytes = sizeof(fold)});
        if (args->edit->to.line < fold.first)
        {
            // a fold below the edit is past the lines it takes out: the move stays in the text
            fold.first = fold.first + added - removed;
            fold.last = fold.last + added - removed;
        }
        else if ((args->edit->from.line < fold.first) || (args->edit->from.line <= fold.last))
        {
            const int on_first =
                (args->edit->from.line == fold.first) && (args->edit->to.line == fold.first) && (added == 0ULL);
            if (!on_first)
            {
                continue;
            }
        }
        {
            const CliViewFold fold_put = fold;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->view->fold,
                                    .offset = (unsigned long long)saved * sizeof(fold_put),
                                    .src = &fold_put,
                                    .bytes = sizeof(fold_put)});
        }
        saved += 1u;
    }
    args->view->folds = saved;
}

// `size` bytes of UTF-8 as UTF-16 units into `units`, `capacity` of them: their count, a character past the basic plane
// two units
unsigned long long view_units_get(const ViewCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long at = 0ULL;
    unsigned long long count = 0ULL;
    while ((at < size) && (count < args->capacity))
    {
        unsigned long long consumed = 0ULL;
        const unsigned int character =
            EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = size, .at = at, .length = &consumed);
        at += (consumed != 0ULL) ? consumed : 1ULL;
        if (character >= 0x10000u)
        {
            // Each caller gives a unit of room for each byte, and a character past the basic plane takes four bytes
            // and two units. The check keeps the units inside their room for a caller that gives less
            if (count + 2ULL > args->capacity) // GCOVR_EXCL_BR_WITHOUT_HIT: 1/2
            {
                break; // GCOVR_EXCL_LINE
            }
            // a character past the basic plane as its two surrogates, each a unit
            args->units[count] = (unsigned short)(0xd800u + ((character - 0x10000u) >> 10u));
            args->units[count + 1ULL] = (unsigned short)(0xdc00u + ((character - 0x10000u) & 0x3ffu));
            count += 2ULL;
        }
        else
        {
            // a character of the basic plane is one unit
            args->units[count] = (unsigned short)character;
            count += 1ULL;
        }
    }
    return count;
}

// the view's line cell given work state for `units`: 1, or 0 where no cell is there to take
EMBED_INLINE int view_units_capacity(const ViewCtx *args)
{
    if (args->view->units_capacity >= args->units_u64)
    {
        return 1;
    }
    // the view reads the line's units anew into a movable cell of their count
    const unsigned long long capacity = (args->units_u64 > CLI_VIEW_UNITS_MIN) ? args->units_u64 : CLI_VIEW_UNITS_MIN;
    (void)g_platform_guard->movable_buf_release(args->view->line_units, g_cli_views_owner);
    args->view->line_units = g_platform_guard->movable_buf_alloc(capacity * sizeof(unsigned short), g_cli_views_owner);
    args->view->units_capacity = (args->view->line_units != NULL) ? capacity : 0ULL;
    return args->view->line_units != NULL;
}

// `count` units written into the view's line cell as the line read last
EMBED_INLINE void view_units_store(const ViewCtx *args)
{
    args->view->line_length = args->count;
    if (args->count != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->view->line_units, .src = args->units_read, .bytes = args->count * sizeof(*args->units_read)});
    }
}

// The units of `line` read into the view's line cell, where they are not the line read last. A text in the store copies
// in a job of the documents. A paged text reads through the pages and becomes units. Each goes through a temporary cell
EMBED_INLINE void view_line_read(const ViewCtx *args)
{
    unsigned long long line = args->line;
    if (args->view->line_known && (args->view->line_cached == line))
    {
        return;
    }
    args->view->line_known = 1;
    args->view->line_cached = line;
    args->view->line_length = 0ULL;
    if (args->view->paged)
    {
        const char *text = NULL;
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->view->key, .from = line,
                                      .to = line + 1ULL, .line = &text, .count = &count, .owner = g_cli_views_owner);
        if ((cell != NULL) && (count != 0ULL))
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = CLI_POOL_BYTES});
            unsigned short *const units =
                g_platform_guard->temporary_buf_alloc((size + 1ULL) * sizeof(*units), g_cli_views_owner);
            if ((units != NULL) && EMBED_CALL(view_units_capacity, ViewCtx, .view = args->view, .units_u64 = size))
            {
                const unsigned long long made = EMBED_CALL(view_units_get, ViewCtx, .text = text, .size = size,
                                                           .units = units, .capacity = size + 1ULL);
                EMBED_CALL(view_units_store, ViewCtx, .view = args->view, .units_read = units, .count = made);
            }
            g_platform_guard->buf_release(units, g_cli_views_owner);
        }
        g_platform_guard->buf_release(cell, g_cli_views_owner);
        return;
    }
    // The line's count first, then its units, each read as a job of the store. A line that changed between the two
    // reads gives no more units than the first count made room for
    unsigned long long length = 0ULL;
    const int there = EMBED_CALL(cli_document_line_units, CliDocumentLineUnitsCfg, .key = args->view->key, .line = line,
                                 .count = &length, .dst = NULL, .capacity = 0ULL, .from = 0ULL) != 0ULL;
    if (there && EMBED_CALL(view_units_capacity, ViewCtx, .view = args->view, .units_u64 = length))
    {
        unsigned short *const units =
            g_platform_guard->temporary_buf_alloc((length + 1ULL) * sizeof(*units), g_cli_views_owner);
        if (units != NULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(cli_document_line_units, CliDocumentLineUnitsCfg, .key = args->view->key, .line = line,
                             .count = &count, .dst = units, .capacity = length, .from = 0ULL);
            EMBED_CALL(view_units_store, ViewCtx, .view = args->view, .units_read = units,
                       .count = (count < length) ? count : length);
            g_platform_guard->buf_release(units, g_cli_views_owner);
        }
    }
}

// a line's length in units, and the unit at `col` of it, 0 past the line's end
unsigned long long view_length(const ViewCtx *args)
{
    view_line_read(args);
    return args->view->line_length;
}

unsigned int view_unit(const ViewCtx *args)
{
    view_line_read(args);
    unsigned short unit = 0u;
    if ((args->col) < args->view->line_length)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->view->line_units, .offset = (args->col) * sizeof(unit), .dst = &unit, .bytes = sizeof(unit)});
    }
    return unit;
}

// the tab's width in cells and the indentation's step, as the indentation sets them
unsigned int view_tab(const ViewCtx *args)
{
    return (args->view_read->indent.sized && (args->view_read->indent.size != 0u)) ? args->view_read->indent.size
                                                                                   : CLI_VIEW_TAB;
}

// The measured width in cells of the table column at index `count_u32`, the max width of the fields measured in it. It
// is 0 for an index at or past the column count
EMBED_INLINE unsigned long long view_column_measured(const ViewCtx *args)
{
    unsigned long long width = 0ULL;
    if ((args->view_read->column_width != NULL) && (args->count_u32 < args->view_read->column_count))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->column_width,
                                                                     .offset = args->count_u32 * sizeof(width),
                                                                     .dst = &width,
                                                                     .bytes = sizeof(width)});
    }
    return width;
}

// The width in cells of the table column at index `count_u32`. It is the width a CLI_VIEW_COLUMN input set for it, or
// its measured width where none set one
unsigned long long view_column_width(const ViewCtx *args)
{
    unsigned long long width = 0ULL;
    if ((args->view_read->column_set != NULL) && (args->count_u32 < CLI_VIEW_TABLE_COLUMNS))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view_read->column_set,
                                                                     .offset = args->count_u32 * sizeof(width),
                                                                     .dst = &width,
                                                                     .bytes = sizeof(width)});
    }
    return (width != 0ULL) ? width : view_column_measured(args);
}

// The cells that the unit `unit` at `col` of `line` takes: the width that the loaded fonts give its character. The
// first unit of a surrogate pair takes the width of the pair's character, and the second takes none. Thus a character
// takes the same cells here as in the window, which steps it whole
EMBED_INLINE unsigned long long view_unit_cells(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    if ((unit >= 0xd800u) && (unit < 0xdc00u))
    {
        const unsigned int next =
            EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = args->col + 1ULL);
        const unsigned int code =
            ((next >= 0xdc00u) && (next < 0xe000u)) ? (0x10000u + ((unit - 0xd800u) << 10u) + (next - 0xdc00u)) : unit;
        return EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = code);
    }
    if ((unit >= 0xdc00u) && (unit < 0xe000u) && (args->col > 0ULL))
    {
        const unsigned int before =
            EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = args->col - 1ULL);
        if ((before >= 0xd800u) && (before < 0xdc00u))
        {
            return 0ULL;
        }
    }
    return EMBED_CALL(cli_plugins_font.width, CliPluginsFontCfg, .code = unit);
}

// `position` moved past the unit `unit` of a line. A table's quote character toggles the quoted state and takes one
// cell. The delimiter character, outside a quoted field, ends the field, and the next field begins at its column
// offset. That offset is the sum of the previous offset, the previous column's width and one cell for the delimiter.
// Where the offset is less than the current cell, the field begins at the next cell.
//
// A tab character moves to the next multiple of the tab width. Any other unit takes the width that the fonts give its
// character, as view_unit_cells reads it
EMBED_INLINE void view_cell_position_increment(const ViewCtx *args)
{
    ViewCellPosition *const position = args->position;
    const CliView *const view = args->view_read;
    const int is_table = view->table != 0u;
    if (is_table && (view->table_quote != 0u) && (args->unit == view->table_quote))
    {
        position->quoted = !position->quoted;
        position->cell += 1ULL;
    }
    else if (is_table && (args->unit == view->table) && !position->quoted)
    {
        position->offset +=
            EMBED_CALL(view_column_width, ViewCtx, .view_read = view, .count_u32 = position->field) + 1ULL;
        position->field += 1u;
        position->cell = (position->offset > position->cell) ? position->offset : position->cell + 1ULL;
    }
    else if (args->unit == '\t')
    {
        position->cell += args->tab - (position->cell % args->tab);
    }
    else
    {
        position->cell += EMBED_CALL(view_unit_cells, ViewCtx, .view = args->view, .line = args->line, .col = args->col,
                                     .unit = args->unit);
    }
}

// The cell index of the unit at `col` of `line`, with tab characters at tab stops and table fields at their column
// offsets. Then the unit column at the cell index `cell`, the line length where the cell is past the end
unsigned long long view_cell_get(const ViewCtx *args)
{
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
    for (unsigned long long at = 0ULL; at < args->col; at += 1ULL)
    {
        EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = args->view, .view = args->view,
                   .line = args->line, .col = at, .position = &position, .tab = tab,
                   .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at));
    }
    return position.cell;
}

unsigned long long view_col_at(const ViewCtx *args)
{
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    const unsigned long long length = view_length(args);
    ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned long long before = position.cell;
        EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = args->view, .view = args->view,
                   .line = args->line, .col = at, .position = &position, .tab = tab,
                   .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at));
        if (position.cell > args->cell)
        {
            // a cell in the second half of a unit's cells maps to the next unit
            return ((args->cell - before) * 2ULL >= (position.cell - before)) ? at + 1ULL : at;
        }
        at += 1ULL;
    }
    return length;
}

int view_wrapping(const ViewCtx *args)
{
    return g_view_word_wrap && (args->view_read->columns != 0u) && !args->view_read->paged;
}

// The cells a wrapped row holds: the view's columns less one, which leaves a cell for the cursor at a row's end
EMBED_INLINE unsigned long long view_wrap_width(const ViewCtx *args)
{
    return (args->view_read->columns > 1u) ? args->view_read->columns - 1ULL : 1ULL;
}

unsigned int view_wrap(const ViewCtx *args)
{
    ViewWrapRow *const rows = args->wrap_out;
    const unsigned long long length = view_length(args);
    rows[0] = (ViewWrapRow){0ULL, 0ULL, length};
    if (!EMBED_CALL(view_wrapping, ViewCtx, .view_read = args->view))
    {
        return 1u;
    }
    const unsigned long long width = EMBED_CALL(view_wrap_width, ViewCtx, .view_read = args->view);
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
    unsigned int count = 1u;
    // the column after the last blank of the row, and the cells before it, 0 where the row holds no blank yet
    unsigned long long blank = 0ULL;
    unsigned long long blank_skip = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        const unsigned long long before = position.cell;
        const unsigned int unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at);
        EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = args->view, .view = args->view,
                   .line = args->line, .col = at, .position = &position, .tab = tab, .unit = unit);
        // A unit past the row's cells ends the row after its last blank, else before the unit. A word wider than a
        // row ends a second time before the unit
        while ((position.cell - rows[count - 1u].skip > width) && (at > rows[count - 1u].from) &&
               (count < CLI_VIEW_WRAP_ROWS))
        {
            const int after_blank = (blank > rows[count - 1u].from) && (blank <= at);
            const ViewWrapRow next =
                after_blank ? (ViewWrapRow){blank, blank_skip, length} : (ViewWrapRow){at, before, length};
            rows[count - 1u].to = next.from;
            rows[count] = next;
            count += 1u;
            blank = 0ULL;
        }
        if ((unit == ' ') || (unit == '\t'))
        {
            blank = at + 1ULL;
            blank_skip = position.cell;
        }
    }
    return count;
}

unsigned int view_wrap_row_of(const ViewCtx *args)
{
    unsigned int row = 0u;
    while ((row + 1u < args->count_u32) && (args->wrap_out[row + 1u].from <= args->col))
    {
        row += 1u;
    }
    return row;
}

// The column widths measured over the line `line`. Each column's measured width becomes the max of its value and the
// width of every field in that column. The column count becomes the max of its value and the line's field count
EMBED_INLINE void view_column_line_measure(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long line = args->line;
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
    unsigned int field = 0u;
    int quoted = 0;
    unsigned long long width = 0ULL;
    for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
    {
        const unsigned int unit =
            (at < length) ? EMBED_CALL(view_unit, ViewCtx, .view = view, .line = line, .col = at) : view->table;
        if ((view->table_quote != 0u) && (unit == view->table_quote))
        {
            quoted = !quoted;
            width += 1ULL;
        }
        else if ((unit == view->table) && (!quoted || (at == length)))
        {
            // the field ends: its column's width becomes the max of the two, and the column count covers it
            if (field < CLI_VIEW_TABLE_COLUMNS)
            {
                const unsigned long long current =
                    EMBED_CALL(view_column_measured, ViewCtx, .view_read = view, .count_u32 = field);
                if ((width > current) || (field >= view->column_count))
                {
                    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = view->column_width,
                                                                                  .offset = field * sizeof(width),
                                                                                  .src = &width,
                                                                                  .bytes = sizeof(width)});
                }
                view->column_count = (field >= view->column_count) ? field + 1u : view->column_count;
            }
            field += 1u;
            width = 0ULL;
        }
        else if (unit == '\t')
        {
            width += args->tab - (width % args->tab);
        }
        else
        {
            width += EMBED_CALL(view_unit_cells, ViewCtx, .view = view, .line = line, .col = at, .unit = unit);
        }
    }
}

// The column widths measured over the lines of `displayed`, and an edit to a line in view widens its columns. The
// first measure takes the list of widths once at its max size
void view_column_width_update(const ViewCtx *args)
{
    CliView *const view = args->view;
    if ((view->table == 0u) ||
        !view_cell_taken(&view->column_width, (unsigned long long)CLI_VIEW_TABLE_COLUMNS * sizeof(unsigned long long)))
    {
        return;
    }
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = view);
    for (unsigned long long row = 0ULL; row < args->displayed->count; row += 1ULL)
    {
        EMBED_CALL(view_column_line_measure, ViewCtx, .view = view, .line = args->displayed->number[row], .tab = tab);
    }
}

// The column widths measured over every line of the text as a table opens, and the columns stay still as the view
// scrolls. The measure takes a paged text's lines as they come into view
void view_column_measure_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    if ((view->table == 0u) || view->paged ||
        !view_cell_taken(&view->column_width, (unsigned long long)CLI_VIEW_TABLE_COLUMNS * sizeof(unsigned long long)))
    {
        return;
    }
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = view);
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    for (unsigned long long line = 0ULL; line < lines; line += 1ULL)
    {
        EMBED_CALL(view_column_line_measure, ViewCtx, .view = view, .line = line, .tab = tab);
    }
}

// The map of a table's lines from `first` to `last`: each field a bar at its column's offset, as wide as the field
// measures. Each bar takes the editor text's name. They lie in a movable cell of the views' owner, NULL where the cells
// cannot meet it
const CarcerMovableEntry *view_table_map_alloc(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long from = (args->first < lines) ? args->first : lines;
    const unsigned long long to = (args->last < lines) ? args->last + 1ULL : lines;
    const unsigned long long count = to - from;
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = view);
    // the bars at max: one for each delimiter of a line and one more
    unsigned long long max = 0ULL;
    for (unsigned long long line = from; line < to; line += 1ULL)
    {
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
        max += 1ULL;
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            max += (EMBED_CALL(view_unit, ViewCtx, .view = view, .line = line, .col = at) == view->table) ? 1ULL : 0ULL;
        }
    }
    const CarcerMovableEntry *const map =
        EMBED_CALL(cli_document_map.map_cell, CliDocumentMapCfg, .owner = g_cli_views_owner, .map = args->entry,
                   .capacity = args->capacity_pointer, .bytes = CLI_DOCUMENT_MAP_BAR_AT(count, max));
    if (map == NULL)
    {
        return NULL;
    }
    unsigned int bars = 0u;
    for (unsigned long long line = from; line < to; line += 1ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = map, .offset = CLI_DOCUMENT_MAP_LINE_AT(line - from), .src = &bars, .bytes = sizeof(bars)});
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
        ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
        unsigned long long start = 0ULL;
        for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
        {
            const unsigned int unit =
                (at < length) ? EMBED_CALL(view_unit, ViewCtx, .view = view, .line = line, .col = at) : view->table;
            const int ends = (unit == view->table) && !position.quoted;
            if (ends && (position.cell > start))
            {
                // the field from `start` to the cell before its delimiter is one bar; the cells of a field are far
                // inside what an unsigned int represents
                const CliDocumentMapBar bar = {(unsigned int)start, (unsigned int)(position.cell - start), 0u};
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = map, .offset = CLI_DOCUMENT_MAP_BAR_AT(count, bars), .src = &bar, .bytes = sizeof(bar)});
                bars += 1u;
            }
            if (at < length)
            {
                EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = view, .view = view, .line = line,
                           .col = at, .position = &position, .tab = tab, .unit = unit);
            }
            start = ends ? position.cell : start;
        }
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = map, .offset = CLI_DOCUMENT_MAP_LINE_AT(count), .src = &bars, .bytes = sizeof(bars)});
    // a count of lines a map holds is far inside what an unsigned int represents
    const CliDocumentMapHead head = {from, (unsigned int)count, bars};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = map, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    return map;
}

// whether a unit is a character of a word
int view_word_unit(const ViewCtx *args)
{
    return (args->unit == '_') || EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit);
}

int view_blank_unit(const ViewCtx *args)
{
    return (args->unit == ' ') || (args->unit == '\t');
}

// The place a character left of `place`, the end of the line on display before it at a line's start. Then a character
// right, the start of the line on display after it at a line's end
CliPosition view_leave(const ViewCtx *args)
{
    if (args->place.col == 0ULL)
    {
        const unsigned long long above =
            EMBED_CALL(view_up, ViewCtx, .view_read = args->view, .line = args->place.line, .count = 1ULL);
        return (above == args->place.line)
                   ? args->place
                   : (CliPosition){above, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = above)};
    }
    const unsigned int before =
        EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = args->place.col - 1ULL);
    const int pair = (args->place.col >= 2ULL) && (before >= 0xdc00u) && (before <= 0xdfffu);
    return (CliPosition){args->place.line, args->place.col - (pair ? 2ULL : 1ULL)};
}

CliPosition view_right(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->place.line);
    if (args->place.col >= length)
    {
        const unsigned long long below =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->place.line, .count = 1ULL);
        return (below == args->place.line) ? args->place : (CliPosition){below, 0ULL};
    }
    const unsigned int here =
        EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = args->place.col);
    const int pair = (args->place.col + 1ULL < length) && (here >= 0xd800u) && (here <= 0xdbffu);
    return (CliPosition){args->place.line, args->place.col + (pair ? 2ULL : 1ULL)};
}

// The place the word left of `place` starts at, and the place past the word right of it. The step goes past blanks,
// then a run of a word's characters or of other characters
CliPosition view_word_leave(const ViewCtx *args)
{
    if (args->place.col == 0ULL)
    {
        return view_leave(args);
    }
    unsigned long long col = args->place.col;
    while ((col > 0ULL) && EMBED_CALL(view_blank_unit, ViewCtx,
                                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view,
                                                         .line = args->place.line, .col = col - 1ULL)))
    {
        col -= 1ULL;
    }
    const int word_text = (col > 0ULL) && EMBED_CALL(view_word_unit, ViewCtx,
                                                     .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view,
                                                                        .line = args->place.line, .col = col - 1ULL));
    while ((col > 0ULL) &&
           !EMBED_CALL(view_blank_unit, ViewCtx,
                       .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line,
                                          .col = col - 1ULL)) &&
           (EMBED_CALL(view_word_unit, ViewCtx,
                       .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line,
                                          .col = col - 1ULL)) == word_text))
    {
        col -= 1ULL;
    }
    return (CliPosition){args->place.line, col};
}

CliPosition view_word_right(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->place.line);
    if (args->place.col >= length)
    {
        return view_right(args);
    }
    unsigned long long col = args->place.col;
    while ((col < length) &&
           EMBED_CALL(view_blank_unit, ViewCtx,
                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = col)))
    {
        col += 1ULL;
    }
    const int word_text = (col < length) && EMBED_CALL(view_word_unit, ViewCtx,
                                                       .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view,
                                                                          .line = args->place.line, .col = col));
    while (
        (col < length) &&
        !EMBED_CALL(view_blank_unit, ViewCtx,
                    .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = col)) &&
        (EMBED_CALL(view_word_unit, ViewCtx,
                    .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = col)) ==
         word_text))
    {
        col += 1ULL;
    }
    return (CliPosition){args->place.line, col};
}

// the first character of `line` that is not blank, its end where every character is
unsigned long long view_first_character(const ViewCtx *args)
{
    const unsigned long long length = view_length(args);
    unsigned long long col = 0ULL;
    while ((col < length) &&
           EMBED_CALL(view_blank_unit, ViewCtx,
                      .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = col)))
    {
        col += 1ULL;
    }
    return col;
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
    CliPosition *from = args->from_pointer;
    CliPosition *to = args->to_pointer;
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

// The view moved until the cursor is in it: the top among the lines on display. The first cell column moves until the
// cursor's cell lies between it and the last column the view shows. A view with no size yet keeps its column
EMBED_INLINE void view_follow_across(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (EMBED_CALL(view_wrapping, ViewCtx, .view_read = view))
    {
        view->left = 0ULL;
        return;
    }
    if (view->columns == 0u)
    {
        return;
    }
    const unsigned long long cell =
        EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = view->cursor.line, .col = view->cursor.col);
    if (cell < view->left)
    {
        view->left = cell;
    }
    else if (cell >= view->left + view->columns)
    {
        view->left = cell - view->columns + 1ULL;
    }
}

// The top moved down a line at a time, while the row of the cursor is past the rows the view shows. The rows count each
// row that a line wraps to
EMBED_INLINE void view_follow_wrapped(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long rows = (view->rows != 0u) ? view->rows : 1u;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    // the rows from the top's first row to the cursor's row, as far as the rows the view shows and one past them
    unsigned long long before = 0ULL;
    for (unsigned long long at = view->top; (at < view->cursor.line) && (before <= rows);)
    {
        before += EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = at, .wrap_out = wrapped);
        const unsigned long long next = EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = at, .count = 1ULL);
        if (next <= at)
        {
            break;
        }
        at = next;
    }
    const unsigned int count =
        EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = view->cursor.line, .wrap_out = wrapped);
    unsigned long long row = before + EMBED_CALL(view_wrap_row_of, ViewCtx, .wrap_out = wrapped, .count_u32 = count,
                                                 .col = view->cursor.col);
    while ((row >= rows) && (view->top < view->cursor.line))
    {
        row -= EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = view->top, .wrap_out = wrapped);
        const unsigned long long next =
            EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL);
        if (next <= view->top)
        {
            break;
        }
        view->top = next;
    }
}

void view_follow(const ViewCtx *args)
{
    EMBED_CALL(view_follow_across, ViewCtx, .view = args->view);
    const unsigned int rows = (args->view->rows != 0u) ? args->view->rows : 1u;
    args->view->top = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view, .line = args->view->top);
    if (args->view->cursor.line < args->view->top)
    {
        args->view->top =
            EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view, .line = args->view->cursor.line);
    }
    else if (EMBED_CALL(view_wrapping, ViewCtx, .view_read = args->view))
    {
        EMBED_CALL(view_follow_wrapped, ViewCtx, .view = args->view);
    }
    else if (EMBED_CALL(view_rows_to, ViewCtx, .view_read = args->view, .top = args->view->top,
                        .line = args->view->cursor.line, .max = rows) >= rows)
    {
        args->view->top = EMBED_CALL(view_up, ViewCtx, .view_read = args->view, .line = args->view->cursor.line,
                                     .count = rows - 1ULL);
    }
}

// the cursor moved to `place`, the anchor with it unless the move extends the selection; the column saved where
// `saved` is 1, for a move up or down
void view_move(const ViewCtx *args)
{
    args->view->cursor = args->place;
    // a place is in the text, and the move that goes past a line's end sets the cells past it after this call
    args->view->past = 0ULL;
    if (!args->extend)
    {
        args->view->anchor = args->place;
    }
    if (!args->saved)
    {
        args->view->goal_saved = 0;
    }
    view_follow(args);
}

// The place a row up, or where `forward` a row down, from `place` where the view wraps its lines. The place is at the
// cells into its row that the view saves as its goal. A row that its line goes on past ends before its last unit. At
// the text's first or last row, the row stays
EMBED_INLINE CliPosition view_wrapped_step(const ViewCtx *args)
{
    CliView *const view = args->view;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    unsigned long long line = args->place.line;
    unsigned int count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
    unsigned int row =
        EMBED_CALL(view_wrap_row_of, ViewCtx, .wrap_out = wrapped, .count_u32 = count, .col = args->place.col);
    if (!args->forward && (row > 0u))
    {
        row -= 1u;
    }
    else if (args->forward && (row + 1u < count))
    {
        row += 1u;
    }
    else
    {
        const unsigned long long next =
            args->forward ? EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = line, .count = 1ULL)
                          : EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = line, .count = 1ULL);
        if (next != line)
        {
            line = next;
            count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
            row = args->forward ? 0u : count - 1u;
        }
    }
    const ViewWrapRow *const one = &wrapped[row];
    unsigned long long col =
        EMBED_CALL(view_col_at, ViewCtx, .view = view, .line = line, .cell = one->skip + view->goal);
    col = (col < one->from) ? one->from : col;
    if ((row + 1u < count) && (col >= one->to))
    {
        col = (one->to > one->from) ? one->to - 1ULL : one->from;
    }
    return (CliPosition){line, col};
}

// the cursor moved `by` rows up or down where the view wraps its lines, at the cells into its row that it saves
EMBED_INLINE void view_wrapped_vertical(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (!view->goal_saved)
    {
        ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
        const unsigned int count =
            EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = view->cursor.line, .wrap_out = wrapped);
        const unsigned int row =
            EMBED_CALL(view_wrap_row_of, ViewCtx, .wrap_out = wrapped, .count_u32 = count, .col = view->cursor.col);
        view->goal =
            EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = view->cursor.line, .col = view->cursor.col) -
            wrapped[row].skip;
        view->goal_saved = 1;
    }
    // a move's count is not negative either way
    const unsigned long long steps = (args->by < 0LL) ? (unsigned long long)(-args->by) : (unsigned long long)args->by;
    CliPosition place = view->cursor;
    for (unsigned long long step = 0ULL; step < steps; step += 1ULL)
    {
        place = EMBED_CALL(view_wrapped_step, ViewCtx, .view = view, .place = place, .forward = args->by > 0LL);
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->extend, .saved = 1);
}

// the cursor moved `by` lines displayed up or down, in the column it saves
void view_vertical(const ViewCtx *args)
{
    if (EMBED_CALL(view_wrapping, ViewCtx, .view_read = args->view))
    {
        EMBED_CALL(view_wrapped_vertical, ViewCtx, .view = args->view, .by = args->by, .extend = args->extend);
        return;
    }
    if (!args->view->goal_saved)
    {
        // a cursor past its line's end keeps that cell as its goal
        args->view->goal = EMBED_CALL(view_cell_get, ViewCtx, .view = args->view, .line = args->view->cursor.line,
                                      .col = args->view->cursor.col) +
                           args->view->past;
        args->view->goal_saved = 1;
    }
    // a move's count is not negative either way
    const unsigned long long line =
        (args->by < 0LL) ? EMBED_CALL(view_up, ViewCtx, .view_read = args->view, .line = args->view->cursor.line,
                                      .count = (unsigned long long)(-args->by))
                         : EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->view->cursor.line,
                                      .count = (unsigned long long)args->by);
    EMBED_CALL(view_move, ViewCtx, .view = args->view,
               .place = (CliPosition){line, EMBED_CALL(view_col_at, ViewCtx, .view = args->view, .line = line,
                                                       .cell = args->view->goal)},
               .extend = args->extend, .saved = 1);
    EMBED_CALL(view_past_set, ViewCtx, .view = args->view, .cell = args->view->goal);
}

void view_past_set(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = view->cursor.line);
    if (!g_view_past_ends || (view->cursor.col != length))
    {
        view->past = 0ULL;
        return;
    }
    const unsigned long long end =
        EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = view->cursor.line, .col = length);
    const unsigned long long past = (args->cell > end) ? (args->cell - end) : 0ULL;
    view->past = (past < CLI_VIEW_PAST_MAX) ? past : CLI_VIEW_PAST_MAX;
}

// A field of find's bar: its cell, its length and where its cursor is, in units
typedef struct
{
    const CarcerMovableEntry **cell;
    unsigned long long *length;
    unsigned long long *at;
} ViewFindField;

// the replace field where `replace` is 1, else the query
EMBED_INLINE ViewFindField view_find_field(const ViewCtx *args)
{
    CliView *const view = args->view;
    return args->replace ? (ViewFindField){&view->replace_text, &view->replace_length, &view->replace_at}
                         : (ViewFindField){&view->find_query, &view->find_length, &view->find_at};
}

// the field's cell, taken once at CLI_VIEW_FIND_UNITS, given `more` units past its length: 1, or 0 where no cell is
// there or they do not fit
EMBED_INLINE int view_query_capacity(const ViewCtx *args)
{
    const ViewFindField field = view_find_field(args);
    if (!view_cell_taken(field.cell, CLI_VIEW_FIND_UNITS * sizeof(unsigned short)))
    {
        return 0;
    }
    args->view->find_capacity = CLI_VIEW_FIND_UNITS;
    return (*field.length + args->more) <= CLI_VIEW_FIND_UNITS;
}

// the field's units from `from` to before `to` moved to `at`: those after the cut or the insertion put where they
// are after it
EMBED_INLINE void view_query_moved(const ViewCtx *args)
{
    const ViewFindField field = view_find_field(args);
    const unsigned long long count = args->to_u64 - args->from_u64;
    unsigned short *const moved =
        EMBED_CALL(view_cell_copy, ViewCtx, .entry = *field.cell, .count = count, .size = sizeof(*moved));
    if (moved == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = *field.cell, .offset = args->at * sizeof(*moved), .src = moved, .bytes = count * sizeof(*moved)});
    g_platform_guard->buf_release(moved, g_cli_views_owner);
}

// `count` units put into the field at its cursor, which moves past them. Then the units from `from` to before `to`
// taken out of it, the cursor at `from`. A change of the query makes the matches stale
void view_query_append(const ViewCtx *args)
{
    if ((args->count == 0ULL) || !EMBED_CALL(view_query_capacity, ViewCtx, .view = args->view, .more = args->count,
                                             .replace = args->replace))
    {
        return;
    }
    const ViewFindField field = view_find_field(args);
    EMBED_CALL(view_query_moved, ViewCtx, .view = args->view, .replace = args->replace, .from_u64 = *field.at,
               .to_u64 = *field.length, .at = *field.at + args->count);
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = *field.cell,
                                                                  .offset = *field.at * sizeof(*args->units_read),
                                                                  .src = args->units_read,
                                                                  .bytes = args->count * sizeof(*args->units_read)});
    *field.length += args->count;
    *field.at += args->count;
    args->view->find_stale = args->view->find_stale || !args->replace;
}

EMBED_INLINE void view_query_cut(const ViewCtx *args)
{
    const ViewFindField field = view_find_field(args);
    EMBED_CALL(view_query_moved, ViewCtx, .view = args->view, .replace = args->replace, .from_u64 = args->to_u64,
               .to_u64 = *field.length, .at = args->from_u64);
    *field.length -= args->to_u64 - args->from_u64;
    *field.at = args->from_u64;
    args->view->find_stale = args->view->find_stale || !args->replace;
}

// the field's units copied into a temporary cell, NULL where it is empty or no cell is there; the caller gives the
// copy back
unsigned short *view_query_copy(const ViewCtx *args)
{
    return EMBED_CALL(view_cell_copy, ViewCtx,
                      .entry = args->replace ? args->view_read->replace_text : args->view_read->find_query,
                      .count = args->replace ? args->view_read->replace_length : args->view_read->find_length,
                      .size = sizeof(unsigned short));
}

// the matches copied into a temporary cell, NULL where there are none or no cell is there; the caller gives the copy
// back
unsigned long long (*view_matches_copy(const ViewCtx *args))[3]
{
    return EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view_read->match, .count = args->view_read->matches,
                      .size = 3ULL * sizeof(unsigned long long));
}

// a match found saved among those found, where they have room
static void view_match_save(const CliFound3Cfg *args)
{
    ViewMatchesFound *const found = args->context;
    if (found->count >= CLI_VIEW_MATCHES)
    {
        return;
    }
    found->match[found->count][0] = args->line;
    found->match[found->count][1] = args->from;
    found->match[found->count][2] = args->to;
    found->count += 1ULL;
}

// the matches read off `size` bytes of the `[[line, from, to], ...]` the pages' and the store's finds write
EMBED_INLINE void view_matches_read(const ViewCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long number[3] = {0ULL, 0ULL, 0ULL};
    unsigned int part = 0u;
    for (unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text,
                                            .at = 0ULL, .size = size, .set = "0123456789");
         at < size; at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = text, .at = at,
                                    .size = size, .set = "0123456789"))
    {
        number[part] =
            EMBED_CALL(cli_text_at_size.number, CliTextAtSizeCfg, .text = text, .at = at, .size = size, .end = &at);
        part += 1u;
        if (part == 3u)
        {
            EMBED_CALL(view_match_save, CliFound3Cfg, .context = args->found, .line = number[0], .from = number[1],
                       .to = number[2]);
            part = 0u;
        }
    }
}

// The current match settled: the first that starts at or after the selection's start, the first of all where none
// does. It is none where the search found none
EMBED_INLINE void view_current_settle(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    args->view->current = (args->view->matches != 0ULL) ? 0LL : -1LL;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = args->view);
    for (unsigned long long at = 0ULL; (match != NULL) && (at < args->view->matches); at += 1ULL)
    {
        const CliPosition start = {match[at][0], match[at][1]};
        if (!EMBED_CALL(view_before, ViewCtx, .one = start, .other = from))
        {
            // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
            args->view->current = (long long)at;
            break;
        }
    }
    g_platform_guard->buf_release(match, g_cli_views_owner);
}

// The text searched for the query where the query or the text changed since the last search. The matches come anew,
// as many as CLI_VIEW_MATCHES at max, a paged text's through the pages, and the current match settles
void view_search(const ViewCtx *args)
{
    if (!args->view->find_stale)
    {
        return;
    }
    args->view->find_stale = 0;
    args->view->matches = 0ULL;
    args->view->current = -1LL;
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = args->view);
    if (units == NULL)
    {
        return;
    }
    const unsigned long long query_capacity = (args->view->find_length * 4ULL) + 1ULL;
    char *const query = g_platform_guard->temporary_buf_alloc(query_capacity, g_cli_views_owner);
    if (query == NULL)
    {
        g_platform_guard->buf_release(units, g_cli_views_owner);
        return;
    }
    VerbaLinea line = {query, query_capacity, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &line, .units = units,
               .count = args->view->find_length);
    (void)mmgr_line_finish(&line);
    g_platform_guard->buf_release(units, g_cli_views_owner);
    const CliDocNeedle needle = {query, args->view->find_regex, args->view->find_case, args->view->find_word};
    // The matches read into a temporary cell of the max, then put into the view's matches cell, taken once at max
    ViewMatchesFound found = {NULL, 0ULL};
    found.match = g_platform_guard->temporary_buf_alloc(CLI_VIEW_MATCHES * sizeof(*found.match), g_cli_views_owner);
    if ((found.match != NULL) &&
        EMBED_CALL(view_matches_find, ViewCtx, .view_read = args->view, .needle = &needle, .found = &found) &&
        (found.count != 0ULL) && view_cell_taken(&args->view->match, CLI_VIEW_MATCHES * sizeof(*found.match)))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->view->match, .src = found.match, .bytes = found.count * sizeof(*found.match)});
        args->view->matches = found.count;
    }
    g_platform_guard->buf_release(found.match, g_cli_views_owner);
    g_platform_guard->buf_release(query, g_cli_views_owner);
    view_current_settle(args);
}

int view_matches_find(const ViewCtx *args)
{
    // The matches written as text, a paged text's through the pages and a text in the store by the store. They read
    // back into `found`
    const unsigned long long capacity = CLI_VIEW_MATCHES * 24ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity, g_cli_views_owner);
    if (cell == NULL)
    {
        return 0;
    }
    char error_text[256];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    VerbaLinea out = {cell, capacity, 0ULL};
    const int written =
        args->view_read->paged
            ? EMBED_CALL(cli_pages_out_err_msg_needle.find, CliPagesOutErrMsgNeedleCfg, .key = args->view_read->key,
                         .needle = args->needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why)
            : EMBED_CALL(cli_document_out_needle.find, CliDocumentOutNeedleCfg, .key = args->view_read->key,
                         .needle = args->needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why);
    if (written && mmgr_line_ok(&out))
    {
        EMBED_CALL(view_matches_read, ViewCtx, .found = args->found, .text = cell, .size = out.at);
    }
    g_platform_guard->buf_release(cell, g_cli_views_owner);
    return 1;
}

// The match a step from the selection, selected as the current one. A step forward takes the first that starts after
// the selection's start, and a step back the last that starts before it. Around the ends it is the first or the last
EMBED_INLINE void view_find_step(const ViewCtx *args)
{
    view_search(args);
    if (args->view->matches == 0ULL)
    {
        return;
    }
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    unsigned long long chosen = args->forward ? 0ULL : args->view->matches - 1ULL;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = args->view);
    if (match == NULL)
    {
        return;
    }
    for (unsigned long long at = 0ULL; args->forward && (at < args->view->matches); at += 1ULL)
    {
        const CliPosition start = {match[at][0], match[at][1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = from, .other = start))
        {
            chosen = at;
            break;
        }
    }
    for (unsigned long long at = args->view->matches; !args->forward && (at > 0ULL); at -= 1ULL)
    {
        const CliPosition start = {match[at - 1ULL][0], match[at - 1ULL][1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = start, .other = from))
        {
            chosen = at - 1ULL;
            break;
        }
    }
    // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
    args->view->current = (long long)chosen;
    args->view->anchor = (CliPosition){match[chosen][0], match[chosen][1]};
    const CliPosition end = {match[chosen][0], match[chosen][2]};
    g_platform_guard->buf_release(match, g_cli_views_owner);
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = end, .extend = 1, .saved = 0);
}

// find opened, the keys its own, a selection on one line its query; and closed
EMBED_INLINE void view_find_open(const ViewCtx *args)
{
    args->view->find_open = 1;
    args->view->find_focus = CLI_VIEW_FIND_QUERY;
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    if ((from.line == to.line) && (from.col < to.col))
    {
        args->view->find_length = 0ULL;
        args->view->find_at = 0ULL;
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = from.line);
        const unsigned long long end = (to.col < length) ? to.col : length;
        unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view);
        if (units != NULL)
        {
            EMBED_CALL(view_query_append, ViewCtx, .view = args->view, .units_read = units + from.col,
                       .count = end - from.col);
            g_platform_guard->buf_release(units, g_cli_views_owner);
        }
    }
    args->view->find_at = args->view->find_length;
    args->view->find_stale = 1;
}

EMBED_INLINE void view_find_close(const ViewCtx *args)
{
    args->view->find_open = 0;
    args->view->find_focus = CLI_VIEW_FIND_NONE;
    args->view->replace_open = 0;
}

// The `length` bytes of `text` put over the current match, where the selection is that match, as VS Code's Replace
// does. Then the next match selected. Returns 1, or 0 with why in `err_msg` where the edit fails
EMBED_INLINE int view_replace_one(const ViewCtx *args)
{
    CliView *const view = args->view;
    view_search(args);
    int written = 1;
    unsigned long long (*const match)[3] =
        (view->current >= 0LL) ? EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view) : NULL;
    if (match != NULL)
    {
        CliPosition from;
        CliPosition to;
        EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
        // the current match is 0 or more, and fewer than the matches
        const unsigned long long *const current = match[(unsigned long long)view->current];
        if ((from.line == current[0]) && (to.line == current[0]) && (from.col == current[1]) && (to.col == current[2]))
        {
            written = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = to, .text = args->text,
                                 .length = args->length, .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
            view->find_stale = 1;
        }
        g_platform_guard->buf_release(match, g_cli_views_owner);
    }
    EMBED_CALL(view_find_step, ViewCtx, .view = view, .forward = 1);
    return written;
}

// Replace One, or Replace All where `name` is replace-all, with the replace field's text as UTF-8 in a temporary cell
// of this call. Returns 1, or 0 with why in `err_msg` where no cell is there or an edit fails
EMBED_INLINE int view_replace_run(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long capacity = (view->replace_length * 4ULL) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_cli_views_owner);
    if (text == NULL)
    {
        mmgr_line_put(args->err_msg, cli_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = view, .replace = 1);
    if (units != NULL)
    {
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &line, .units = units,
                   .count = view->replace_length);
        g_platform_guard->buf_release(units, g_cli_views_owner);
    }
    const int written = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-all")
                            ? EMBED_CALL(view_matches_replace, ViewCtx, .view = view, .text = text,
                                         .length = line.at, .err_msg = args->err_msg)
                            : EMBED_CALL(view_replace_one, ViewCtx, .view = view, .text = text, .length = line.at,
                                         .err_msg = args->err_msg);
    g_platform_guard->buf_release(text, g_cli_views_owner);
    return written;
}

EMBED_INLINE int view_find_toggle_key(const ViewCtx *args);
EMBED_INLINE int view_find_query_key(const ViewCtx *args);

int view_find_run(const ViewCtx *args)
{
    CliView *const view = args->view;
    const int replace = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace");
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-one") ||
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-all"))
    {
        return view_replace_run(args);
    }
    if (replace || EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "find"))
    {
        // the bar opened, or its keys given back to it. Find shows the query alone, and Replace shows the replace
        // field too, with the keys there where the query holds text
        if (!view->find_open)
        {
            view_find_open(args);
        }
        view->replace_open = replace;
        view->find_focus = (replace && (view->find_length != 0ULL)) ? CLI_VIEW_FIND_REPLACE : CLI_VIEW_FIND_QUERY;
        view->find_at = view->find_length;
        view->replace_at = view->replace_length;
    }
    else if (view->find_length != 0ULL)
    {
        EMBED_CALL(view_find_step, ViewCtx, .view = view,
                   .forward = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "next-match"));
    }
    else
    {
        view_find_open(args);
    }
    return 1;
}

// A key taken by find where its bar is open. Escape closes it. With the keys in a field of the bar, the field takes
// them. Alt+C, Alt+W and Alt+R turn its case, whole words and pattern on and off. Returns 1 where the key was find's
int view_find_key(const ViewCtx *args)
{
    if (!args->view->find_open)
    {
        return 0;
    }
    if (!args->mod && !args->alt && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Escape"))
    {
        view_find_close(args);
        return 1;
    }
    if (args->alt && !args->mod)
    {
        return EMBED_CALL(view_find_toggle_key, ViewCtx, .view = args->view, .name = args->name);
    }
    if (!args->view->find_focus || args->mod || args->alt)
    {
        return 0;
    }
    return EMBED_CALL(view_find_query_key, ViewCtx, .view = args->view, .name = args->name, .shift = args->shift,
                      .replace = args->view->find_focus == CLI_VIEW_FIND_REPLACE, .err_msg = args->err_msg);
}

// A key with Alt down while find's bar is open. C, W and R turn its case, whole words and pattern on and off, and the
// search for the matches runs again. Returns 1 where the key was one of them
EMBED_INLINE int view_find_toggle_key(const ViewCtx *args)
{
    CliView *const view = args->view;
    const int case_key = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "C");
    const int word_key = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "W");
    const int regex_key = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "R");
    if (!case_key && !word_key && !regex_key)
    {
        return 0;
    }
    view->find_case = case_key ? !view->find_case : view->find_case;
    view->find_word = word_key ? !view->find_word : view->find_word;
    view->find_regex = regex_key ? !view->find_regex : view->find_regex;
    view->find_stale = 1;
    return 1;
}

// A key while a field of find's bar has the keys, the replace field where `replace` is 1, else the query. In the query,
// Enter seeks the next match, and Shift+Enter the one before. In the replace field, Enter replaces the current match,
// as Replace One does. Tab and Shift+Tab move the keys to the other field where the replace field shows. Left, Right,
// Home, End, Backspace and Delete edit the field. Returns 1 where the key was one of them
EMBED_INLINE int view_find_query_key(const ViewCtx *args)
{
    const ViewFindField field = view_find_field(args);
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Enter") && args->replace)
    {
        (void)EMBED_CALL(view_replace_run, ViewCtx, .view = args->view, .name = "replace-one",
                         .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Enter"))
    {
        EMBED_CALL(view_find_step, ViewCtx, .view = args->view, .forward = !args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Tab") && args->view->replace_open)
    {
        args->view->find_focus = args->replace ? CLI_VIEW_FIND_QUERY : CLI_VIEW_FIND_REPLACE;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left"))
    {
        *field.at -= (*field.at > 0ULL) ? 1ULL : 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right"))
    {
        *field.at += (*field.at < *field.length) ? 1ULL : 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Home"))
    {
        *field.at = 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "End"))
    {
        *field.at = *field.length;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace"))
    {
        if (*field.at > 0ULL)
        {
            EMBED_CALL(view_query_cut, ViewCtx, .view = args->view, .replace = args->replace,
                       .from_u64 = *field.at - 1ULL, .to_u64 = *field.at);
        }
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Delete"))
    {
        if (*field.at < *field.length)
        {
            EMBED_CALL(view_query_cut, ViewCtx, .view = args->view, .replace = args->replace, .from_u64 = *field.at,
                       .to_u64 = *field.at + 1ULL);
        }
    }
    else
    {
        return 0;
    }
    return 1;
}

// The fold at `line` closed where the text folds there: the one that opens on it where `exact` is 1, else the innermost
// that reaches it. The cursor goes to the end of the fold's first line where it was on that line or among the lines
// hidden. Returns 1, or 0 where the text folds nothing there or no cell is there. Then the fold that opens on `line`
// opened again: 1, or 0 where the view keeps no fold closed there
int view_fold(const ViewCtx *args)
{
    CliViewFoldNeedle needle = {args->line, 0ULL, 0ULL, 0};
    (void)EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = args->view->key,
                     .each_fold_each = args->exact ? view_fold_match : view_fold_innermost, .context = &needle);
    if (!needle.found ||
        !EMBED_CALL(view_fold_append, ViewCtx, .view = args->view, .first = needle.first, .last = needle.last))
    {
        return 0;
    }
    CliViewFold hide_timer;
    if ((args->view->cursor.line == needle.first) ||
        EMBED_CALL(view_hide_timer, ViewCtx, .view_read = args->view, .line = args->view->cursor.line,
                   .hide_timer = &hide_timer))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (CliPosition){needle.first,
                                          EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = needle.first)},
                   .extend = 0, .saved = 0);
    }
    else
    {
        view_follow(args);
    }
    return 1;
}

// Fold All's visit: the text's fold put closed after those before it, as the folds come in the order of their first
// lines. A fold that opens on the line of the one before it takes that one's place. A fold past CLI_VIEW_FOLDS stays
// open, as view_fold leaves it
static void view_fold_every(const CliFoldEachCfg *args)
{
    CliView *const view = args->context;
    CliViewFold before = {0ULL, 0ULL};
    if (view->folds != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->fold,
                                .offset = (unsigned long long)(view->folds - 1u) * sizeof(before),
                                .dst = &before,
                                .bytes = sizeof(before)});
    }
    const int same = (view->folds != 0u) && (before.first == args->first);
    if (!same && (view->folds == CLI_VIEW_FOLDS))
    {
        return;
    }
    const unsigned int at = same ? (view->folds - 1u) : view->folds;
    const CliViewFold fold_put = {args->first, args->last};
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = view->fold,
                                                                  .offset = (unsigned long long)at * sizeof(fold_put),
                                                                  .src = &fold_put,
                                                                  .bytes = sizeof(fold_put)});
    view->folds = at + 1u;
}

// Fold All: every fold of the text closed, in place of the folds closed before. The cursor goes to the end of the
// first line of the outermost fold that hides its line. Returns 1, or 0 where no cell is there to take
int view_folds_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (!view_cell_taken(&view->fold, (unsigned long long)CLI_VIEW_FOLDS * sizeof(CliViewFold)))
    {
        return 0;
    }
    view->folds_capacity = CLI_VIEW_FOLDS;
    view->folds = 0u;
    (void)EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = view->key,
                     .each_fold_each = view_fold_every, .context = view);
    CliViewFold hiding = {0ULL, 0ULL};
    if (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = view, .line = view->cursor.line, .hide_timer = &hiding))
    {
        EMBED_CALL(
            view_move, ViewCtx, .view = view,
            .place = (CliPosition){hiding.first, EMBED_CALL(view_length, ViewCtx, .view = view, .line = hiding.first)},
            .extend = 0, .saved = 0);
    }
    else
    {
        view_follow(args);
    }
    return 1;
}

// Unfold All: every closed fold opened
void view_folds_none(const ViewCtx *args)
{
    args->view->folds = 0u;
    view_follow(args);
}

int view_unfolded(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view->folds; at += 1u)
    {
        CliViewFold fold_1 = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->fold,
                                                                     .offset = (unsigned long long)at * sizeof(fold_1),
                                                                     .dst = &fold_1,
                                                                     .bytes = sizeof(fold_1)});

        if (fold_1.first == args->line)
        {
            for (unsigned int after = at + 1u; after < args->view->folds; after += 1u)
            {
                {
                    CliViewFold fold_put = {0ULL, 0ULL};
                    (void)g_platform_guard->movable_buf_read(
                        &(CarcerMovableCfg){.cell = args->view->fold,
                                            .offset = (unsigned long long)after * sizeof(fold_put),
                                            .dst = &fold_put,
                                            .bytes = sizeof(fold_put)});
                    (void)g_platform_guard->movable_buf_write(
                        &(CarcerMovableCfg){.cell = args->view->fold,
                                            .offset = (unsigned long long)(after - 1u) * sizeof(fold_put),
                                            .src = &fold_put,
                                            .bytes = sizeof(fold_put)});
                }
            }
            args->view->folds -= 1u;
            view_follow(args);
            return 1;
        }
    }
    return 0;
}
