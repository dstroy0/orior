// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view.c: the editor's view of a stored text. One cell holds the views, which only a job of the views reads and
// writes. This file holds the views' records, and opens, closes and lists the views. The other view_*.c files
// hold the rest of the view, and view_internal.h holds what they share.
//
// A view reads the text's lines in jobs of the documents, and edits it through document_edit, one edit a time.
// Each edit goes into a step with the text it took out. Thus an undo of the step writes that text back over what
// it put in.
#include "../../../../includes/develop/editor/view.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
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
#include "document_internal.h"
#include "editorconfig.h"
#include "pages.h"
#include "view_edits.h"
#include "vim.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "view_copy.h"
#include "view_cursors.h"
#include "view_find.h"
#include "view_folds.h"
#include "view_keys.h"
#include "view_lines.h"
#include "view_pairs.h"
#include "view_rows.h"
#include "view_sort.h"
#include "view_tidy.h"
#include "view_types.h"
#include "view_units.h"

// the cells that the cursor stands past its line's end at max
#define CLI_VIEW_PAST_MAX 1024ULL
// The record of a step of undo as a view keeps it (undo_steps.h). After the step come where the cursor and the anchor
// were before it and after it. Last come the cell of the other cursors before the step and the cell after it, with the
// count of each. A cell is EMBED_NULL where the view has one cursor alone
typedef struct
{
    UndoStep step;
    Position cursor_before;
    Position anchor_before;
    Position cursor_after;
    Position anchor_after;
    const CarcerMovableEntry *cursors;
    unsigned int cursors_before;
    unsigned int cursors_after;
} CliViewStep;
_Static_assert(EMBED_SIZEOF(CliViewStep) <= (UNDO_RECORD_WORDS * EMBED_SIZEOF(unsigned long long)),
               "CliViewStep is over the words of a record of undo_steps.h");
// The cursors that an edit of the view carries while the view runs one input at each of its cursors. They are the
// list, the count, and the edits written in the run. Last, whether the first of them began a step. EMBED_NULL and 0
// where no run is on
typedef struct
{
    CliViewCursor *cursor;
    unsigned int count;
    unsigned int edits;
    int begun;
} ViewCarried;

// the rows that one line wraps to at max. The last of them holds the rest of a line that needs more
#define CLI_VIEW_WRAP_ROWS 256u
// The size of the views table and the types of edit. Then the lines the pair search reads about the cursor each way,
// and the work state for the state the first of them starts in. Last, the max pairs and quotes a language has, and the
// work state for its pattern of a line that opens a block
#define CLI_VIEWS 64u
// the columns a frame cuts its rows at while nothing gave the view its size
#define CLI_VIEW_UNSIZED_COLUMNS 256ULL
// The max of each list a view keeps. The view takes each list's movable cell once at its max
#define CLI_VIEW_FOLDS 65536u
#define CLI_VIEW_UNITS_MIN 256ULL
#define CLI_VIEW_FIND_UNITS 65536ULL
// the types of an edit that join by time. UNDO_ALONE, UNDO_DRAG and UNDO_DRAGGED are beside them
#define CLI_VIEW_TYPE_TYPE 1u
#define CLI_VIEW_TYPE_SPACE 2u
#define CLI_VIEW_TYPE_DELETE 3u
#define CLI_VIEW_TYPE_DELETE_FORWARD 4u

// The state that more than one file reads. The file that defines each one describes it
static const CarcerMovableEntry *s_views;
// what watches the views, EMBED_NULL for none. Then what watches their replaces, EMBED_NULL for none
static const ViewWatcher *s_view_watcher;
static const ViewWatcher *s_view_replaces_watcher;

// The calls that one file makes into another. The file that defines each one describes it
static void cli_view_run(void (*run)(void *context), void *context);
static int view_cell_taken(const CarcerMovableEntry **cell, unsigned long long bytes);
static int view_record_used(const ViewCtx *args);
static CliView *view_get(const ViewCtx *args);
static unsigned long long view_displayed_up(const ViewCtx *args);
static unsigned long long view_displayed_down(const ViewCtx *args);
static unsigned long long view_down(const ViewCtx *args);
static unsigned long long view_up(const ViewCtx *args);
static void view_folds_refresh(const ViewCtx *args);
static void view_folds_edit(const ViewCtx *args);
static unsigned long long view_length(const ViewCtx *args);
static unsigned int view_unit(const ViewCtx *args);
static unsigned long long view_cell_get(const ViewCtx *args);
static unsigned long long view_col_at(const ViewCtx *args);
// Whether the view `view` wraps its lines: Word Wrap is on, the view knows its columns, and its text has no pages.
// Then the rows that the line `line` wraps to, into `wrap_out`, CLI_VIEW_WRAP_ROWS of them at max. A row ends after the
// last blank that fits it, else before the first unit that does not fit. Where the view does not wrap, the one row is
// the whole line. Returns how many, 1 at the least. Then the place among them of the row that holds the column `col`
static int view_wrapping(const ViewCtx *args);
static unsigned int view_wrap(const ViewCtx *args);
static void view_column_width_update(const ViewCtx *args);
static void view_column_measure_all(const ViewCtx *args);
static const CarcerMovableEntry *view_table_map_alloc(const ViewCtx *args);
static Position view_leave(const ViewCtx *args);
static Position view_right(const ViewCtx *args);
static Position view_word_leave(const ViewCtx *args);
static Position view_word_right(const ViewCtx *args);
static unsigned long long view_first_character(const ViewCtx *args);
static void view_follow(const ViewCtx *args);
static void view_move(const ViewCtx *args);
static void view_vertical(const ViewCtx *args);
// The cells past the line's end that the cursor of `view` stands at, from the cell `cell` it seeks. That is where the
// cursor may go past the ends and stands at its line's end, else 0. The count stops at CLI_VIEW_PAST_MAX
static void view_past_set(const ViewCtx *args);
static void view_query_append(const ViewCtx *args);
unsigned long long (*view_matches_copy(const ViewCtx *args))[3];
static void view_search(const ViewCtx *args);
// The find command `name`: find opens the bar, or gives it the keys where it is open. Replace opens the bar with its
// replace field. Next Match and Previous Match seek the query again, or open the bar where it has no query. Replace One
// puts the replace text over the current match, where the selection is that match, and seeks the next.
//
// Replace All puts it over every match as one step. Each returns 1, or 0 with why in `err_msg` where an edit fails.
// Then a key that find's open bar takes: 1 where it was find's
static int view_find_run(const ViewCtx *args);
static int view_find_key(const ViewCtx *args);
static int view_fold(const ViewCtx *args);
static int view_unfolded(const ViewCtx *args);
// Fold All closes every fold of the text, and Unfold All opens every closed fold (view.c)
static int view_folds_all(const ViewCtx *args);
static void view_folds_none(const ViewCtx *args);
static unsigned long long view_span_bytes(const ViewCtx *args);
static CliViewEdit *view_edit_cell(const ViewCtx *args);
static int view_edit_cell_write(const ViewCtx *args);
static int view_edit(const ViewCtx *args);
static int view_undone(const ViewCtx *args);
static int view_redone(const ViewCtx *args);
static int view_type(const ViewCtx *args);
static void view_settle(const ViewCtx *args);
static int view_newline(const ViewCtx *args);
static int view_backspace(const ViewCtx *args);
static int view_delete(const ViewCtx *args);
static int view_on_tab(const ViewCtx *args);
static void view_span_write(const ViewCtx *args);
static int view_character_type(const ViewCtx *args);
static int view_cell_replace(const ViewCtx *args);
static int view_lines_join(const ViewCtx *args);
static int view_lines_fill(const ViewCtx *args);
static int view_lines_move(const ViewCtx *args);
static int view_lines_copy(const ViewCtx *args);
static int view_lines_delete(const ViewCtx *args);
static int view_lines_indent(const ViewCtx *args);
static int view_lines_comment(const ViewCtx *args);
static int view_block_comment(const ViewCtx *args);
static int view_line_insert(const ViewCtx *args);
static void view_line_select(const ViewCtx *args);
static int view_input_taken(const ViewCtx *args);
static void view_pair_answers_taken(void);
static int view_word_span(const ViewCtx *args);
// The cursors of a view (view.c). First, the cursors of the run, or those beside the view's own, moved through
// the edit `made_read`. Then the input `input` run by `run` at each cursor: 1, or 0 with why given where it fails.
// Then the cursors that overlap made one. Then the cursors beside the view's own let go.
//
// Then a cursor added a line up from each cursor, or where `forward` a line down. Then the next place of the
// selection's text added as a selection, and every place of it selected. Each returns 1, or 0 with why given. Then a
// press with Alt at `place`: it adds a cursor there, or takes out the cursor there. It returns 1, or 0 where no cell is
// there.
//
// Then the cursors of the step's cell `entry` put back: those before the step, or where `after` those after it. Last,
// the cursors beside the view's own on the lines from `first` to `last`, written into `frame` where it is not
// EMBED_NULL. It returns how many
static void view_cursors_carry(const ViewCtx *args);
static int view_cursors_each(const ViewCtx *args);
static void view_cursors_merged(const ViewCtx *args);
static void view_cursors_none(const ViewCtx *args);
static int view_cursors_add(const ViewCtx *args);
static int view_occurrence_next(const ViewCtx *args);
static int view_occurrences_all(const ViewCtx *args);
// The `length` bytes of `text` put over each match of find, the last first, as one step. The cursors go with the
// edits. Returns 1, or 0 with why in `err_msg` where an edit or a cell fails
static int view_matches_replace(const ViewCtx *args);
static int view_cursor_pointed(const ViewCtx *args);
// The cursor number `at_u32` put with its anchor at `anchor` and its place at `cursor`, each no further than the text.
// Cursor 0 is the view's own. A number one past the last adds a cursor. Returns 1, or 0 where the number is past that
static int view_cursor_placed(const ViewCtx *args);
static void view_cursors_step_put(const ViewCtx *args);

// whether the frames carry sticky rows
static int s_view_sticky = 1;

// whether the cursor goes past its line's end
static int s_view_past_ends = 0;

// whether a line of a comment alone leaves the view
static int s_view_comments_hidden = 0;

// whether a line wider than the view takes more than one row
static int s_view_word_wrap = 0;

// the width Fill Paragraph fills to, in cells; 0 for the view's own columns
static unsigned long long s_view_fill_columns;

// the cursors that the edits carry while the view runs an input at each of its cursors
static ViewCarried s_view_carried;

// The jobs of the views, on a claim and job ring of their own
static JobRing s_view_jobs = JOB_RING_INIT(s_view_jobs);

// `run` with `context` run as one job of the views
static void cli_view_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_view_jobs, run, context);
}
// the place of the view displayed, of the one displayed before it and of the one in the second split, each -1 for none
static int s_displayed = -1;
static int s_last = -1;
static int s_beside = -1;

// a list's cell taken once at its max, `bytes`, where none is: 1, or 0 where no cell is there to take
static int view_cell_taken(const CarcerMovableEntry **cell, unsigned long long bytes)
{
    if (*cell == EMBED_NULL)
    {
        *cell = g_platform_guard->movable_buf_alloc(bytes, g_views_owner);
    }
    return *cell != EMBED_NULL;
}

// whether the record at `at` holds an open view
static int view_record_used(const ViewCtx *args)
{
    int used = 0;
    if ((s_views != EMBED_NULL) && (args->at_u32 < CLI_VIEWS))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)args->at_u32 * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, used),
            .dst = &used,
            .bytes = EMBED_SIZEOF(used)});
    }
    return used;
}

// how many records hold an open view: the view fills the records from the first with no gap
static unsigned int view_records_count(void)
{
    unsigned int count = 0u;
    while ((count < CLI_VIEWS) && EMBED_CALL(view_record_used, ViewCtx, .at_u32 = count))
    {
        count += 1u;
    }
    return count;
}

// whether the record at `at` holds a view with a file's path, one of the window's tabs. A view opened with no path is
// a pane's own, a terminal tab's or a notebook cell's, and is among no tabs
static int view_record_tab(const ViewCtx *args)
{
    char first = 0;
    if (!EMBED_CALL(view_record_used, ViewCtx, .at_u32 = args->at_u32))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)args->at_u32 * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, path),
        .dst = &first,
        .bytes = EMBED_SIZEOF(first)});
    return first != 0;
}

// the place of the tab at `tab` among the tabs in the order their views opened, CLI_VIEWS past them
static unsigned int view_tab_place(const ViewCtx *args)
{
    unsigned int passed = 0u;
    for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
    {
        if (EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at))
        {
            if (passed == args->tab)
            {
                return at;
            }
            passed += 1u;
        }
    }
    return CLI_VIEWS;
}

// the tab the record at `place` is as, -1 for no place or a record no tab is as
static int view_tab_at(const ViewCtx *args)
{
    if ((args->index < 0) || !EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = (unsigned int)args->index))
    {
        return -1;
    }
    int tab = 0;
    for (unsigned int at = 0u; at < (unsigned int)args->index; at += 1u)
    {
        tab += EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at) ? 1 : 0;
    }
    return tab;
}

// the key of the view at `at` into `key_out`, sized for NAME_MAX_LEN: 1, or 0 where no view is there
static int view_record_key(const ViewCtx *args)
{
    if (!EMBED_CALL(view_record_used, ViewCtx, .at_u32 = args->at_u32))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)args->at_u32 * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, key),
        .dst = args->key_out,
        .bytes = NAME_MAX_LEN});
    return 1;
}

// the cell of the other cursors of the step `record` given back, as the step goes
static void view_step_released(const void *record)
{
    const CliViewStep *const step = record;
    (void)g_platform_guard->movable_buf_release(step->cursors, g_views_owner);
}

// the place moved by `lines` where its line is `from` or more
static void view_position_shifted(Position *place, unsigned long long from, unsigned long long lines)
{
    place->line += (place->line >= from) ? lines : 0ULL;
}

// the places of the cursors of a step moved, as undo_steps_moved asks
static void view_step_moved(const UndoMovedCfg *args)
{
    CliViewStep *const step = args->record;
    view_position_shifted(&step->cursor_before, args->before, args->lines);
    view_position_shifted(&step->anchor_before, args->before, args->lines);
    view_position_shifted(&step->cursor_after, args->after, args->lines);
    view_position_shifted(&step->anchor_after, args->after, args->lines);
    for (unsigned int at = 0u; (step->cursors != EMBED_NULL) && (at < (step->cursors_before + step->cursors_after));
         at += 1u)
    {
        CliViewCursor cursor = {0};
        const unsigned long long from = (at < step->cursors_before) ? args->before : args->after;
        const unsigned long long offset = (unsigned long long)at * EMBED_SIZEOF(cursor);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = step->cursors, .offset = offset, .dst = &cursor, .bytes = EMBED_SIZEOF(cursor)});
        view_position_shifted(&cursor.cursor, from, args->lines);
        view_position_shifted(&cursor.anchor, from, args->lines);
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = step->cursors, .offset = offset, .src = &cursor, .bytes = EMBED_SIZEOF(cursor)});
    }
}

// a view's cells given back as it closes or opens anew: its steps, folds, query, replace text and matches, and its line
// cell
static void view_cells_released(const ViewCtx *args)
{
    EMBED_CALL(undo_steps.end, UndoStepsCfg, .steps = &args->view->undo);
    (void)g_platform_guard->movable_buf_release(args->view->fold, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->find_query, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->replace_text, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->match, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->line_units, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_width, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_set, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->frame, g_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->others, g_views_owner);
    args->view->others = EMBED_NULL;
    args->view->others_count = 0u;
    args->view->frame = EMBED_NULL;
    args->view->frame_bytes = 0ULL;
    args->view->frame_capacity = 0ULL;
}

// the place of the view open under `key`, or CLI_VIEWS where none is
EMBED_INLINE unsigned int view_place_of(const ViewCtx *args)
{
    char key[NAME_MAX_LEN];
    for (unsigned int at = 0u; (s_views != EMBED_NULL) && (args->key != EMBED_NULL) && (at < CLI_VIEWS); at += 1u)
    {
        if (EMBED_CALL(view_record_key, ViewCtx, .at_u32 = at, .key_out = key) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->key, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return CLI_VIEWS;
}

// the view open under `key` read into `copy`: the copy, or EMBED_NULL where none is open under it
static CliView *view_get(const ViewCtx *args)
{
    const unsigned int at = EMBED_CALL(view_place_of, ViewCtx, .key = args->key);
    if (at == CLI_VIEWS)
    {
        return EMBED_NULL;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(CliView),
                            .dst = args->copy,
                            .bytes = EMBED_SIZEOF(CliView)});
    args->copy->place = at;
    return args->copy;
}

// A language's plugin sought among the plugins: its id, and the view that gets its pairs, quotes and pattern
typedef struct
{
    const char *id;
    CliView *view;
} CliViewPluginNeedle;

// The brackets a language pairs, the array at `node` of the plugin's `json`, each two characters, an opener and its
// closer. They go among the view's, and the round, square and curly brackets go where the plugin gives none
EMBED_INLINE void view_pairs_read(const ViewCtx *args)
{
    CliView *const view = args->view;
    const Json *const json = args->json;
    view->pairs = 0u;
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = args->node,
                    .type = CFG_JSON_ARRAY))
    {
        view->pair_open[0] = '(';
        view->pair_close[0] = ')';
        view->pair_open[1] = '[';
        view->pair_close[1] = ']';
        view->pair_open[2] = '{';
        view->pair_close[2] = '}';
        view->pairs = 3u;
        return;
    }
    for (unsigned int at = 0u; (at < json->node[args->node].count) && (view->pairs < CLI_VIEW_PAIRS); at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = json, .array = args->node, .index = at),
                                            .length_pointer = &length);
        unsigned long long consumed = 0ULL;
        const unsigned int open = ((text != EMBED_NULL) && (length != 0ULL))
                                      ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = length,
                                                   .at = 0ULL, .length = &consumed)
                                      : 0u;
        const unsigned int close = ((open != 0u) && (consumed < length))
                                       ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = length,
                                                    .at = consumed, .length = &consumed)
                                       : 0u;
        if ((open != 0u) && (close != 0u))
        {
            view->pair_open[view->pairs] = open;
            view->pair_close[view->pairs] = close;
            view->pairs += 1u;
        }
    }
}

// The table's characters read from the plugin's `delimiters`, the object at `node` of its `json`. They come from the
// member the view's file extension names in lower case. The first character separates a line into fields, and the
// second encloses a field. Both are 0 where the object has no member for the extension
EMBED_INLINE void view_table_read(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->table = 0u;
    view->table_quote = 0u;
    const char *const path = view->path;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN});
    const unsigned long long name =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = "/\\");
    const unsigned long long dot =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = path, .at = length, .set = ".");
    if ((dot <= name) || (dot >= length))
    {
        return;
    }
    char extension[NAME_MAX_LEN];
    (void)EMBED_CALL(text_out_capacity.lowered_into, TextOutCapacityCfg, .text = path + dot, .out_capacity = extension,
                     .capacity = EMBED_SIZEOF(extension));
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                           .object = args->node, .name = extension);
    unsigned long long characters = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = member, .length_pointer = &characters);
    if ((text == EMBED_NULL) || (characters == 0ULL))
    {
        return;
    }
    unsigned long long consumed = 0ULL;
    view->table = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = characters, .at = 0ULL,
                             .length = &consumed);
    view->table_quote = (consumed < characters) ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text,
                                                             .size = characters, .at = consumed, .length = &consumed)
                                                : 0u;
}

// The pairs, quotes and pattern of the plugin read into the view, from the settings the plugins module keeps for it.
// Where the plugin names none, the defaults apply: the brackets, the two quotes, and the pattern of an opener at a
// line's end
static void view_plugin_read(const EachPluginCfg *args)
{
    CliViewPluginNeedle *const needle = args->context;
    CliView *const view = needle->view;
    const Plugin *const plugin = args->plugin;
    if (plugin->json == EMBED_NULL)
    {
        return;
    }
    const Json *const json = plugin->json;
    const unsigned int pairs = view_setting(plugin, "pairs");
    const unsigned int quotes = view_setting(plugin, "quotes");
    const unsigned int after = view_setting(plugin, "indentAfter");
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_line, .capacity = EMBED_SIZEOF(view->comment_line),
               .json = json, .node = view_setting(plugin, "comments.line"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_open, .capacity = EMBED_SIZEOF(view->comment_open),
               .json = json, .node = view_setting(plugin, "comments.block.0"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_close, .capacity = EMBED_SIZEOF(view->comment_close),
               .json = json, .node = view_setting(plugin, "comments.block.1"));
    view->quotes = 0u;
    EMBED_CALL(view_pairs_read, ViewCtx, .view = view, .json = json, .node = pairs);
    EMBED_CALL(view_table_read, ViewCtx, .view = view, .json = json, .node = view_setting(plugin, "delimiters"));
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = quotes,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int at = 0u; (at < json->node[quotes].count) && (view->quotes < CLI_VIEW_QUOTES); at += 1u)
        {
            const unsigned int quote =
                EMBED_CALL(view_character_get, ViewCtx, .json = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = quotes, .index = at));
            if (quote != 0u)
            {
                view->quote[view->quotes] = quote;
                view->quotes += 1u;
            }
        }
    }
    else
    {
        view->quote[0] = '"';
        view->quote[1] = '\'';
        view->quotes = 2u;
    }
    VerbaLinea pattern = {view->indent_after, EMBED_SIZEOF(view->indent_after), 0ULL};
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = after, .length_pointer = &length);
    if (text != EMBED_NULL)
    {
        mmgr_line_put_n(&pattern, text, length);
    }
    else
    {
        mmgr_line_put(&pattern, "[{[(]\\s*$");
    }
    if (mmgr_line_finish(&pattern) == 0ULL)
    {
        view->indent_after[0] = '\0';
    }
}

// the view's language read off the plugin the file at its path opens as; none where no plugin does
EMBED_INLINE void view_language_read(const ViewCtx *args)
{
    char id[NAME_MAX_LEN];
    const int named = EMBED_CALL(plugins_languages_path.language_for, PluginsLanguagesPathCfg, .path = args->view->path,
                                 .id_out = id);
    if (named)
    {
        CliViewPluginNeedle needle = {id, args->view};
        (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = id, .each = view_plugin_read,
                         .context = &needle);
    }
}

static int cli_view_open_run(const ViewCfg *args)
{
    const char *key = args->key;
    const char *path = args->path;
    DocumentMarks marks;
    if (!document_marks(key, &marks))
    {
        return 0;
    }
    const int paged = marks.paged;
    // the table taken once at its max as the first view opens, each record zero
    if (s_views == EMBED_NULL)
    {
        CliView zero;
        memor.set(&(MemoriaCfg){.dst = &zero, .val = 0, .bytes = EMBED_SIZEOF(zero)});
        if (!view_cell_taken(&s_views, CLI_VIEWS * EMBED_SIZEOF(zero)))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
        {
            zero.place = at;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)(&zero)->place * EMBED_SIZEOF(CliView),
                                    .src = &zero,
                                    .bytes = EMBED_SIZEOF(CliView)});
        }
    }
    CliView copy;
    CliView *view = EMBED_CALL(view_get, ViewCtx, .key = key, .copy = &copy);
    unsigned int place = CLI_VIEWS;
    if (view != EMBED_NULL)
    {
        EMBED_CALL(view_cells_released, ViewCtx, .view = view);
        place = view->place;
    }
    else
    {
        for (unsigned int at = 0u; (place == CLI_VIEWS) && (at < CLI_VIEWS); at += 1u)
        {
            place = EMBED_CALL(view_record_used, ViewCtx, .at_u32 = at) ? CLI_VIEWS : at;
        }
    }
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    view = &copy;
    memor.set(&(MemoriaCfg){.dst = view, .val = 0, .bytes = EMBED_SIZEOF(*view)});
    view->place = place;
    view->used = 1;
    EMBED_CALL(undo_steps.begin, UndoStepsCfg, .steps = &view->undo, .size = EMBED_SIZEOF(CliViewStep),
               .owner = g_views_owner, .released = view_step_released, .moved = view_step_moved);
    VerbaLinea named = {view->key, EMBED_SIZEOF(view->key), 0ULL};
    mmgr_line_put(&named, key);
    (void)mmgr_line_finish(&named);
    VerbaLinea pathed = {view->path, EMBED_SIZEOF(view->path), 0ULL};
    mmgr_line_put(&pathed, path);
    (void)mmgr_line_finish(&pathed);
    view->rows = 1u;
    view->paged = paged;
    view->sealed = EMBED_CALL(cli_preview.type, CliPreviewCfg, .path = path) == CLI_PREVIEW_PDF;
    EMBED_CALL(cli_editorconfig.indent, CliEditorconfigCfg, .path = path, .indent = &view->indent);
    EMBED_CALL(view_language_read, ViewCtx, .view = view);
    EMBED_CALL(view_column_measure_all, ViewCtx, .view = view);
    // the record is in the table before the watcher reads the views
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
    if ((s_view_watcher != EMBED_NULL) && (s_view_watcher->opened != EMBED_NULL))
    {
        s_view_watcher->opened(view->key, view->path);
    }
    return 1;
}

// One call of view_open as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
    int result;
} CliViewsJobViewOpen;

// the job of view_open, run by the thread that holds the claim of the views
static void cli_view_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewOpen *const call = (CliViewsJobViewOpen *)context;
    call->result = cli_view_open_run(call->args);
}

int view_open(const ViewCfg *args)
{
    CliViewsJobViewOpen call = {args, 0};
    cli_view_run(cli_view_open_job, &call);
    return call.result;
}

void view_watch(const ViewAtCfg *args)
{
    s_view_watcher = args->watcher;
}

void view_replaces_watch(const ViewAtCfg *args)
{
    s_view_replaces_watcher = args->watcher;
}

// On the view thread: every answer the pair workers pushed popped and its cell given back (view_pair_answers_taken)

static void cli_view_close_run(const ViewCfg *args)
{
    // An answer of a pair ask that landed before the close holds a cell of the views' owner until a take of it. A
    // closed document leaves none behind
    view_pair_answers_taken();
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view != EMBED_NULL) && (s_view_watcher != EMBED_NULL) && (s_view_watcher->closing != EMBED_NULL))
    {
        s_view_watcher->closing(view->key);
    }
    if (view != EMBED_NULL)
    {
        EMBED_CALL(cli_vim_view.close, CliVimCfg, .key = view->key);
        EMBED_CALL(view_cells_released, ViewCtx, .view = view);
        // The views after it move up a place, and the table stays in the order the views opened. A view's place is far
        // inside what an int counts
        const int closed = (int)view->place;
        const unsigned int count = view_records_count();
        for (unsigned int at = (unsigned int)closed + 1u; at < count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)at * EMBED_SIZEOF(CliView),
                                    .dst = &copy,
                                    .bytes = EMBED_SIZEOF(CliView)});
            (&copy)->place = at;
            copy.place = at - 1u;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)(&copy)->place * EMBED_SIZEOF(CliView),
                                    .src = &copy,
                                    .bytes = EMBED_SIZEOF(CliView)});
        }
        memor.set(&(MemoriaCfg){.dst = &copy, .val = 0, .bytes = EMBED_SIZEOF(copy)});
        copy.place = count - 1u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)(&copy)->place * EMBED_SIZEOF(CliView),
                                .src = &copy,
                                .bytes = EMBED_SIZEOF(CliView)});
        s_last = (s_last == closed) ? -1 : (s_last - ((s_last > closed) ? 1 : 0));
        s_beside = (s_beside == closed) ? -1 : (s_beside - ((s_beside > closed) ? 1 : 0));
        if ((s_displayed == closed) && (s_beside >= 0))
        {
            // the view of the second split takes the keys, and the split shuts
            s_displayed = s_beside;
            s_beside = -1;
        }
        else if (s_displayed == closed)
        {
            // the view beside it displayed, the one after it where there is one
            s_displayed = (closed < (int)count - 1) ? closed : (closed - 1);
        }
        else
        {
            s_displayed -= (s_displayed > closed) ? 1 : 0;
        }
    }
}

// One call of view_close as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
} CliViewsJobViewClose;

// the job of view_close, run by the thread that holds the claim of the views
static void cli_view_close_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewClose *const call = (const CliViewsJobViewClose *)context;
    cli_view_close_run(call->args);
}

void view_close(const ViewCfg *args)
{
    CliViewsJobViewClose call = {args};
    cli_view_run(cli_view_close_job, &call);
}

static unsigned int cli_view_count_run(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
    {
        count += EMBED_CALL(view_record_tab, ViewCtx, .at_u32 = at) ? 1u : 0u;
    }
    return count;
}

// One call of editor_view_count as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    unsigned int result;
} CliViewsJobViewCount;

// the job of editor_view_count, run by the thread that holds the claim of the views
static void cli_view_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCount *const call = (CliViewsJobViewCount *)context;
    call->result = cli_view_count_run();
}

unsigned int editor_view_count(void)
{
    CliViewsJobViewCount call = {0};
    cli_view_run(cli_view_count_job, &call);
    return call.result;
}

static int cli_view_key_run(const ViewAtCfg *args)
{
    return EMBED_CALL(view_record_key, ViewCtx, .at_u32 = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at),
                      .key_out = args->key_out);
}

// One call of editor_view_key as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    int result;
} CliViewsJobViewKey;

// the job of editor_view_key, run by the thread that holds the claim of the views
static void cli_view_key_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewKey *const call = (CliViewsJobViewKey *)context;
    call->result = cli_view_key_run(call->args);
}

int editor_view_key(const ViewAtCfg *args)
{
    CliViewsJobViewKey call = {args, 0};
    cli_view_run(cli_view_key_job, &call);
    return call.result;
}

int view_path_at(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, path),
        .dst = args->path_out,
        .bytes = PATH_MAX_LEN});
    return 1;
}

static const char *cli_view_name_at_run(const ViewAtCfg *args)
{
    if (!view_path_at(&(ViewAtCfg){.at = args->at, .path_out = args->path_out}))
    {
        return EMBED_NULL;
    }
    return args->path_out + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path_out,
                                       .at = cellul.len(&(CatenaFinitaCfg){.src = args->path_out, .cap = PATH_MAX_LEN}),
                                       .set = "/\\");
}

// One call of view_name_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    const char *result;
} CliViewsJobViewNameAt;

// the job of view_name_at, run by the thread that holds the claim of the views
static void cli_view_name_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewNameAt *const call = (CliViewsJobViewNameAt *)context;
    call->result = cli_view_name_at_run(call->args);
}

const char *view_name_at(const ViewAtCfg *args)
{
    CliViewsJobViewNameAt call = {args, EMBED_NULL};
    cli_view_run(cli_view_name_at_job, &call);
    return call.result;
}

static int cli_view_displayed_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_displayed);
}

// One call of editor_view_displayed as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewDisplayed;

// the job of editor_view_displayed, run by the thread that holds the claim of the views
static void cli_view_displayed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewDisplayed *const call = (CliViewsJobViewDisplayed *)context;
    call->result = cli_view_displayed_run();
}

int editor_view_displayed(void)
{
    CliViewsJobViewDisplayed call = {-1};
    cli_view_run(cli_view_displayed_job, &call);
    return call.result;
}

static int cli_view_last_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_last);
}

// One call of editor_view_last as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewLast;

// the job of editor_view_last, run by the thread that holds the claim of the views
static void cli_view_last_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewLast *const call = (CliViewsJobViewLast *)context;
    call->result = cli_view_last_run();
}

int editor_view_last(void)
{
    CliViewsJobViewLast call = {-1};
    cli_view_run(cli_view_last_job, &call);
    return call.result;
}

static void cli_view_show_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        // A view's place is far inside what an int counts. The view of the second split, shown, trades places with
        // the one on display, and the keys go to its split
        s_last = ((s_displayed >= 0) && (s_displayed != (int)place)) ? s_displayed : s_last;
        s_beside = ((s_beside == (int)place) && (s_displayed >= 0)) ? s_displayed : s_beside;
        s_displayed = (int)place;
    }
}

// One call of view_show as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
} CliViewsJobViewShow;

// the job of view_show, run by the thread that holds the claim of the views
static void cli_view_show_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewShow *const call = (const CliViewsJobViewShow *)context;
    cli_view_show_run(call->args);
}

void view_show(const ViewAtCfg *args)
{
    CliViewsJobViewShow call = {args};
    cli_view_run(cli_view_show_job, &call);
}

static int cli_view_beside_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_beside);
}

// the job of view_beside, run by the thread that holds the claim of the views
static void cli_view_beside_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs. It is the result, as for editor_view_displayed
    CliViewsJobViewDisplayed *const call = (CliViewsJobViewDisplayed *)context;
    call->result = cli_view_beside_run();
}

int view_beside(void)
{
    CliViewsJobViewDisplayed call = {-1};
    cli_view_run(cli_view_beside_job, &call);
    return call.result;
}

static void cli_view_beside_show_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    // a view's place is far inside what an int counts
    s_beside = (place != CLI_VIEWS) ? (int)place : s_beside;
}

// the job of view_beside_show, run by the thread that holds the claim of the views
static void cli_view_beside_show_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs, of the arguments of view_show
    const CliViewsJobViewShow *const call = (const CliViewsJobViewShow *)context;
    cli_view_beside_show_run(call->args);
}

void view_beside_show(const ViewAtCfg *args)
{
    CliViewsJobViewShow call = {args};
    cli_view_run(cli_view_beside_show_job, &call);
}

// the job of view_beside_close, run by the thread that holds the claim of the views
static void cli_view_beside_close_job(void *context)
{
    (void)context;
    s_beside = -1;
}

void view_beside_close(void)
{
    cli_view_run(cli_view_beside_close_job, EMBED_NULL);
}

// the job of view_beside_swap, run by the thread that holds the claim of the views. The trade needs a view in
// each split
static void cli_view_beside_swap_job(void *context)
{
    (void)context;
    if ((s_beside >= 0) && (s_displayed >= 0))
    {
        const int displayed = s_displayed;
        s_last = (s_beside != displayed) ? displayed : s_last;
        s_displayed = s_beside;
        s_beside = displayed;
    }
}

void view_beside_swap(void)
{
    cli_view_run(cli_view_beside_swap_job, EMBED_NULL);
}

static int cli_view_closing_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    int closing = 0;
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, closing),
            .dst = &closing,
            .bytes = EMBED_SIZEOF(closing)});
    }
    return closing;
}

// One call of view_closing as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    int result;
} CliViewsJobViewClosing;

// the job of view_closing, run by the thread that holds the claim of the views
static void cli_view_closing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewClosing *const call = (CliViewsJobViewClosing *)context;
    call->result = cli_view_closing_run(call->args);
}

int view_closing(const ViewAtCfg *args)
{
    CliViewsJobViewClosing call = {args, 0};
    cli_view_run(cli_view_closing_job, &call);
    return call.result;
}

static void cli_view_closing_set_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, closing),
            .src = &args->closing,
            .bytes = EMBED_SIZEOF(args->closing)});
    }
}

// One call of view_closing_set as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
} CliViewsJobViewClosingSet;

// the job of view_closing_set, run by the thread that holds the claim of the views
static void cli_view_closing_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewClosingSet *const call = (const CliViewsJobViewClosingSet *)context;
    cli_view_closing_set_run(call->args);
}

void view_closing_set(const ViewAtCfg *args)
{
    CliViewsJobViewClosingSet call = {args};
    cli_view_run(cli_view_closing_set_job, &call);
}

int view_sticky(void)
{
    return s_view_sticky;
}

void view_sticky_set(const ViewAtCfg *args)
{
    s_view_sticky = args->on ? 1 : 0;
}

int view_past_ends(void)
{
    return s_view_past_ends;
}

void view_past_ends_set(const ViewAtCfg *args)
{
    s_view_past_ends = args->on ? 1 : 0;
}

int view_comments_hidden(void)
{
    return s_view_comments_hidden;
}

void view_comments_hidden_set(const ViewAtCfg *args)
{
    s_view_comments_hidden = args->on ? 1 : 0;
}

int view_word_wrap(void)
{
    return s_view_word_wrap;
}

void view_word_wrap_set(const ViewAtCfg *args)
{
    s_view_word_wrap = args->on ? 1 : 0;
}

unsigned long long view_fill(void)
{
    return s_view_fill_columns;
}

void view_fill_set(const ViewAtCfg *args)
{
    s_view_fill_columns = args->columns;
}

static int cli_view_group_at_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    args->group_out[0] = '\0';
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, group),
        .dst = args->group_out,
        .bytes = VIEW_GROUP});
    return 1;
}

// One call of view_group_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    int result;
} CliViewsJobViewGroupAt;

// the job of view_group_at, run by the thread that holds the claim of the views
static void cli_view_group_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewGroupAt *const call = (CliViewsJobViewGroupAt *)context;
    call->result = cli_view_group_at_run(call->args);
}

int view_group_at(const ViewAtCfg *args)
{
    CliViewsJobViewGroupAt call = {args, 0};
    cli_view_run(cli_view_group_at_job, &call);
    return call.result;
}

static int cli_view_folded_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    int folded = 0;
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, folded),
            .dst = &folded,
            .bytes = EMBED_SIZEOF(folded)});
    }
    return folded;
}

// One call of view_folded as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    int result;
} CliViewsJobViewFolded;

// the job of view_folded, run by the thread that holds the claim of the views
static void cli_view_folded_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFolded *const call = (CliViewsJobViewFolded *)context;
    call->result = cli_view_folded_run(call->args);
}

int view_folded(const ViewAtCfg *args)
{
    CliViewsJobViewFolded call = {args, 0};
    cli_view_run(cli_view_folded_job, &call);
    return call.result;
}

static void cli_view_group_set_run(const ViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place == CLI_VIEWS)
    {
        return;
    }
    // the group whole in its bound, and the record's bytes of it after its end zero
    char group[VIEW_GROUP];
    memor.set(&(MemoriaCfg){.dst = group, .val = 0, .bytes = EMBED_SIZEOF(group)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = group, .src = args->group, .cap = EMBED_SIZEOF(group)});
    const int folded = (group[0] != '\0') && args->on;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, group),
        .src = group,
        .bytes = EMBED_SIZEOF(group)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = s_views,
        .offset = ((unsigned long long)place * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, folded),
        .src = &folded,
        .bytes = EMBED_SIZEOF(folded)});
}

// One call of view_group_set as a job of the views: its arguments
typedef struct
{
    const ViewAtCfg *args;
} CliViewsJobViewGroupSet;

// the job of view_group_set, run by the thread that holds the claim of the views
static void cli_view_group_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewGroupSet *const call = (const CliViewsJobViewGroupSet *)context;
    cli_view_group_set_run(call->args);
}

void view_group_set(const ViewAtCfg *args)
{
    CliViewsJobViewGroupSet call = {args};
    cli_view_run(cli_view_group_set_job, &call);
}

static void cli_view_move_run(const ViewAtCfg *args)
{
    const unsigned int from = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    const unsigned int to = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->to);
    if ((from == CLI_VIEWS) || (to == CLI_VIEWS) || (from == to))
    {
        return;
    }
    CliView moved;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)from * EMBED_SIZEOF(CliView),
                            .dst = &moved,
                            .bytes = EMBED_SIZEOF(moved)});
    // each record between moves one place toward `from`, and the moved record goes into the place left at `to`
    CliView copy;
    unsigned int at = from;
    while (at != to)
    {
        const unsigned int next = (from < to) ? (at + 1u) : (at - 1u);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)next * EMBED_SIZEOF(CliView),
                                .dst = &copy,
                                .bytes = EMBED_SIZEOF(copy)});
        copy.place = at;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(CliView),
                                .src = &copy,
                                .bytes = EMBED_SIZEOF(copy)});
        at = next;
    }
    moved.place = to;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)to * EMBED_SIZEOF(CliView),
                            .src = &moved,
                            .bytes = EMBED_SIZEOF(moved)});
    // the places are less than CLI_VIEWS, far inside what an int counts
    s_displayed = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_displayed, .from = (int)from, .to = (int)to);
    s_last = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_last, .from = (int)from, .to = (int)to);
    s_beside = EMBED_CALL(view_place_moved, ViewPlaceMoveCtx, .at = s_beside, .from = (int)from, .to = (int)to);
}

// One call of editor_view_move as a job of the views: its arguments
typedef struct
{
    const ViewAtCfg *args;
} CliViewsJobViewMove;

// the job of editor_view_move, run by the thread that holds the claim of the views
static void cli_view_move_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewMove *const call = (const CliViewsJobViewMove *)context;
    cli_view_move_run(call->args);
}

void editor_view_move(const ViewAtCfg *args)
{
    CliViewsJobViewMove call = {args};
    cli_view_run(cli_view_move_job, &call);
}

// The view's lines, folds and columns, the moves of the cursor, the selection and the find.
//
// A column is in UTF-16 units, as the text's lines are in the store. The call reads the pointer's cell into a
// column, with tabs set to their stops.

// 1 where Hide Comments is on and the line `line` holds a comment and blanks alone, as the line's runs name them.
// The cursor's line stays on display. A line with no runs yet stays too, until the walk colors it
EMBED_INLINE int view_comment_hides(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    if (!s_view_comments_hidden || (args->line == view->cursor.line))
    {
        return 0;
    }
    const unsigned int runs = EMBED_CALL(document_line_run_table.count, DocumentLineRunCfg, .key = view->key,
                                         .line = args->line, .mirrored = 0);
    if (runs == 0u)
    {
        return 0;
    }
    // a grammar with no comment name gives the count of its names, which no run has
    const unsigned int comment =
        EMBED_CALL(document_names.place, DocumentNamesCfg, .key = view->key, .text = "comment");
    unsigned long long length = 0ULL;
    unsigned short *const units =
        EMBED_CALL(view_units_alloc, ViewCtx, .view_read = view, .line = args->line, .capacity_pointer = &length);
    if (units == EMBED_NULL)
    {
        return 0;
    }
    // Each run reaches to the next run's column, and the last to the line's end. A comment's run marks the line. Any
    // other run, and the units before the first run, hold blanks alone, or the line shows
    unsigned int column = 0u;
    (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = view->key, .line = args->line,
                     .mirrored = 0, .run = 0u, .column = &column);
    int commented = 0;
    int code = !EMBED_CALL(view_units_blank, ViewCtx, .units_read = units, .from_u64 = 0ULL,
                           .to_u64 = (column < length) ? column : length);
    for (unsigned int run = 0u; (run < runs) && !code; run += 1u)
    {
        unsigned int name = 0u;
        (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = view->key, .line = args->line,
                         .mirrored = 0, .run = run, .name = &name);
        unsigned long long following = length;
        if (run + 1u < runs)
        {
            unsigned int next_column = 0u;
            (void)EMBED_CALL(document_line_run_table.read, DocumentLineRunCfg, .key = view->key, .line = args->line,
                             .mirrored = 0, .run = run + 1u, .column = &next_column);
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
    g_platform_guard->buf_release(units, g_views_owner);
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
static unsigned long long view_displayed_up(const ViewCtx *args)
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

static unsigned long long view_displayed_down(const ViewCtx *args)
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
static unsigned long long view_down(const ViewCtx *args)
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

static unsigned long long view_up(const ViewCtx *args)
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

// the closed fold opened on `first` given the last line the text's fold there hides now
static void view_fold_refresh(const FoldEachCfg *args)
{
    unsigned long long last = args->last;
    const CliView *const view = args->context;
    for (unsigned int at = 0u; at < view->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->fold,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(fold),
                                .dst = &fold,
                                .bytes = EMBED_SIZEOF(fold)});
        if (fold.first == args->first)
        {
            fold.last = last;
            {
                const CliViewFold fold_put = fold;
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = view->fold,
                                        .offset = (unsigned long long)at * EMBED_SIZEOF(fold_put),
                                        .src = &fold_put,
                                        .bytes = EMBED_SIZEOF(fold_put)});
            }
        }
    }
}

// The closed folds' last lines read again from the text's folds, which its coloring moves. A closed fold the text
// folds no more at stays until an edit touches it
static void view_folds_refresh(const ViewCtx *args)
{
    if (args->view->folds != 0u)
    {
        (void)EMBED_CALL(document_context.folds_each, DocumentContextCfg, .key = args->view->key,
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
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view->fold,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(found),
                                .dst = &found,
                                .bytes = EMBED_SIZEOF(found)});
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
                                    .offset = (unsigned long long)at * EMBED_SIZEOF(fold_put),
                                    .src = &fold_put,
                                    .bytes = EMBED_SIZEOF(fold_put)});
        }
        return 1;
    }
    if ((args->view->folds == CLI_VIEW_FOLDS) ||
        !view_cell_taken(&args->view->fold, (unsigned long long)CLI_VIEW_FOLDS * EMBED_SIZEOF(CliViewFold)))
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
                                    .offset = (unsigned long long)(after - 1u) * EMBED_SIZEOF(fold_put),
                                    .dst = &fold_put,
                                    .bytes = EMBED_SIZEOF(fold_put)});
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = args->view->fold,
                                    .offset = (unsigned long long)after * EMBED_SIZEOF(fold_put),
                                    .src = &fold_put,
                                    .bytes = EMBED_SIZEOF(fold_put)});
        }
    }
    {
        const CliViewFold fold_put = (CliViewFold){args->first, last};
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->view->fold,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(fold_put),
                                .src = &fold_put,
                                .bytes = EMBED_SIZEOF(fold_put)});
    }
    args->view->folds += 1u;
    return 1;
}

// The closed folds moved with `edit`. Those below the lines it writes over move by the lines it adds less those it
// takes out. One it touches opens: its first line with lines added or taken, or the lines it hides
static void view_folds_edit(const ViewCtx *args)
{
    const unsigned long long added = EMBED_CALL(text_size_byte.count, TextSizeByteCfg, .text = args->edit->text,
                                                .size = args->edit->length, .byte = '\n');
    const unsigned long long removed = args->edit->to.line - args->edit->from.line;
    unsigned int saved = 0u;
    for (unsigned int at = 0u; at < args->view->folds; at += 1u)
    {
        CliViewFold fold = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view->fold,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(fold),
                                .dst = &fold,
                                .bytes = EMBED_SIZEOF(fold)});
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
                                    .offset = (unsigned long long)saved * EMBED_SIZEOF(fold_put),
                                    .src = &fold_put,
                                    .bytes = EMBED_SIZEOF(fold_put)});
        }
        saved += 1u;
    }
    args->view->folds = saved;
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
    (void)g_platform_guard->movable_buf_release(args->view->line_units, g_views_owner);
    args->view->line_units =
        g_platform_guard->movable_buf_alloc(capacity * EMBED_SIZEOF(unsigned short), g_views_owner);
    args->view->units_capacity = (args->view->line_units != EMBED_NULL) ? capacity : 0ULL;
    return args->view->line_units != EMBED_NULL;
}

// `count` units written into the view's line cell as the line read last
EMBED_INLINE void view_units_store(const ViewCtx *args)
{
    args->view->line_length = args->count;
    if (args->count != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = args->view->line_units,
                                .src = args->units_read,
                                .bytes = args->count * EMBED_SIZEOF(*args->units_read)});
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
        const char *text = EMBED_NULL;
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->view->key, .from = line,
                                      .to = line + 1ULL, .line = &text, .count = &count, .owner = g_views_owner);
        if ((cell != EMBED_NULL) && (count != 0ULL))
        {
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
            unsigned short *const units =
                g_platform_guard->temporary_buf_alloc((size + 1ULL) * EMBED_SIZEOF(*units), g_views_owner);
            if ((units != EMBED_NULL) &&
                EMBED_CALL(view_units_capacity, ViewCtx, .view = args->view, .units_u64 = size))
            {
                const unsigned long long made = EMBED_CALL(view_units_get, ViewCtx, .text = text, .size = size,
                                                           .units = units, .capacity = size + 1ULL);
                EMBED_CALL(view_units_store, ViewCtx, .view = args->view, .units_read = units, .count = made);
            }
            g_platform_guard->buf_release(units, g_views_owner);
        }
        g_platform_guard->buf_release(cell, g_views_owner);
        return;
    }
    // The line's count first, then its units, each read as a job of the store. A line that changed between the two
    // reads gives no more units than the first count made room for
    unsigned long long length = 0ULL;
    const int there = EMBED_CALL(document_line_units, DocumentLineUnitsCfg, .key = args->view->key, .line = line,
                                 .count = &length, .dst = EMBED_NULL, .capacity = 0ULL, .from = 0ULL) != 0ULL;
    if (there && EMBED_CALL(view_units_capacity, ViewCtx, .view = args->view, .units_u64 = length))
    {
        unsigned short *const units =
            g_platform_guard->temporary_buf_alloc((length + 1ULL) * EMBED_SIZEOF(*units), g_views_owner);
        if (units != EMBED_NULL)
        {
            unsigned long long count = 0ULL;
            (void)EMBED_CALL(document_line_units, DocumentLineUnitsCfg, .key = args->view->key, .line = line,
                             .count = &count, .dst = units, .capacity = length, .from = 0ULL);
            EMBED_CALL(view_units_store, ViewCtx, .view = args->view, .units_read = units,
                       .count = (count < length) ? count : length);
            g_platform_guard->buf_release(units, g_views_owner);
        }
    }
}

// a line's length in units, and the unit at `col` of it, 0 past the line's end
static unsigned long long view_length(const ViewCtx *args)
{
    view_line_read(args);
    return args->view->line_length;
}

static unsigned int view_unit(const ViewCtx *args)
{
    view_line_read(args);
    unsigned short unit = 0u;
    if ((args->col) < args->view->line_length)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->line_units,
                                                                     .offset = (args->col) * EMBED_SIZEOF(unit),
                                                                     .dst = &unit,
                                                                     .bytes = EMBED_SIZEOF(unit)});
    }
    return unit;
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
        return EMBED_CALL(plugins_font.width, PluginsFontCfg, .code = code);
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
    return EMBED_CALL(plugins_font.width, PluginsFontCfg, .code = unit);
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
static unsigned long long view_cell_get(const ViewCtx *args)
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

static unsigned long long view_col_at(const ViewCtx *args)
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

static int view_wrapping(const ViewCtx *args)
{
    return s_view_word_wrap && (args->view_read->columns != 0u) && !args->view_read->paged;
}

static unsigned int view_wrap(const ViewCtx *args)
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
                                                                                  .offset = field * EMBED_SIZEOF(width),
                                                                                  .src = &width,
                                                                                  .bytes = EMBED_SIZEOF(width)});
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
static void view_column_width_update(const ViewCtx *args)
{
    CliView *const view = args->view;
    if ((view->table == 0u) || !view_cell_taken(&view->column_width, (unsigned long long)CLI_VIEW_TABLE_COLUMNS *
                                                                         EMBED_SIZEOF(unsigned long long)))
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
static void view_column_measure_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    if ((view->table == 0u) || view->paged ||
        !view_cell_taken(&view->column_width,
                         (unsigned long long)CLI_VIEW_TABLE_COLUMNS * EMBED_SIZEOF(unsigned long long)))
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
// measures. Each bar takes the editor text's name. They lie in a movable cell of the views' owner, EMBED_NULL where the
// cells cannot meet it
static const CarcerMovableEntry *view_table_map_alloc(const ViewCtx *args)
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
        EMBED_CALL(document_map.map_cell, DocumentMapCfg, .owner = g_views_owner, .map = args->entry,
                   .capacity = args->capacity_pointer, .bytes = DOCUMENT_MAP_BAR_AT(count, max));
    if (map == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    unsigned int bars = 0u;
    for (unsigned long long line = from; line < to; line += 1ULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = map, .offset = DOCUMENT_MAP_LINE_AT(line - from), .src = &bars, .bytes = EMBED_SIZEOF(bars)});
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
                const DocumentMapBar bar = {(unsigned int)start, (unsigned int)(position.cell - start), 0u};
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = map, .offset = DOCUMENT_MAP_BAR_AT(count, bars), .src = &bar, .bytes = EMBED_SIZEOF(bar)});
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
        .cell = map, .offset = DOCUMENT_MAP_LINE_AT(count), .src = &bars, .bytes = EMBED_SIZEOF(bars)});
    // a count of lines a map holds is far inside what an unsigned int represents
    const DocumentMapHead head = {from, (unsigned int)count, bars};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = map, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    return map;
}

// The place a character left of `place`, the end of the line on display before it at a line's start. Then a character
// right, the start of the line on display after it at a line's end
static Position view_leave(const ViewCtx *args)
{
    if (args->place.col == 0ULL)
    {
        const unsigned long long above =
            EMBED_CALL(view_up, ViewCtx, .view_read = args->view, .line = args->place.line, .count = 1ULL);
        return (above == args->place.line)
                   ? args->place
                   : (Position){above, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = above)};
    }
    const unsigned int before =
        EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = args->place.col - 1ULL);
    const int pair = (args->place.col >= 2ULL) && (before >= 0xdc00u) && (before <= 0xdfffu);
    return (Position){args->place.line, args->place.col - (pair ? 2ULL : 1ULL)};
}

static Position view_right(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->place.line);
    if (args->place.col >= length)
    {
        const unsigned long long below =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->place.line, .count = 1ULL);
        return (below == args->place.line) ? args->place : (Position){below, 0ULL};
    }
    const unsigned int here =
        EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->place.line, .col = args->place.col);
    const int pair = (args->place.col + 1ULL < length) && (here >= 0xd800u) && (here <= 0xdbffu);
    return (Position){args->place.line, args->place.col + (pair ? 2ULL : 1ULL)};
}

// The place the word left of `place` starts at, and the place past the word right of it. The step goes past blanks,
// then a run of a word's characters or of other characters
static Position view_word_leave(const ViewCtx *args)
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
    return (Position){args->place.line, col};
}

static Position view_word_right(const ViewCtx *args)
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
    return (Position){args->place.line, col};
}

// the first character of `line` that is not blank, its end where every character is
static unsigned long long view_first_character(const ViewCtx *args)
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

static void view_follow(const ViewCtx *args)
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
static void view_move(const ViewCtx *args)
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
EMBED_INLINE Position view_wrapped_step(const ViewCtx *args)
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
    return (Position){line, col};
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
    Position place = view->cursor;
    for (unsigned long long step = 0ULL; step < steps; step += 1ULL)
    {
        place = EMBED_CALL(view_wrapped_step, ViewCtx, .view = view, .place = place, .forward = args->by > 0LL);
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->extend, .saved = 1);
}

// the cursor moved `by` lines displayed up or down, in the column it saves
static void view_vertical(const ViewCtx *args)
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
               .place = (Position){line, EMBED_CALL(view_col_at, ViewCtx, .view = args->view, .line = line,
                                                    .cell = args->view->goal)},
               .extend = args->extend, .saved = 1);
    EMBED_CALL(view_past_set, ViewCtx, .view = args->view, .cell = args->view->goal);
}

static void view_past_set(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = view->cursor.line);
    if (!s_view_past_ends || (view->cursor.col != length))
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
    if (!view_cell_taken(field.cell, CLI_VIEW_FIND_UNITS * EMBED_SIZEOF(unsigned short)))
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
        EMBED_CALL(view_cell_copy, ViewCtx, .entry = *field.cell, .count = count, .size = EMBED_SIZEOF(*moved));
    if (moved == EMBED_NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = *field.cell,
                                                                  .offset = args->at * EMBED_SIZEOF(*moved),
                                                                  .src = moved,
                                                                  .bytes = count * EMBED_SIZEOF(*moved)});
    g_platform_guard->buf_release(moved, g_views_owner);
}

// `count` units put into the field at its cursor, which moves past them. Then the units from `from` to before `to`
// taken out of it, the cursor at `from`. A change of the query makes the matches stale
static void view_query_append(const ViewCtx *args)
{
    if ((args->count == 0ULL) ||
        !EMBED_CALL(view_query_capacity, ViewCtx, .view = args->view, .more = args->count, .replace = args->replace))
    {
        return;
    }
    const ViewFindField field = view_find_field(args);
    EMBED_CALL(view_query_moved, ViewCtx, .view = args->view, .replace = args->replace, .from_u64 = *field.at,
               .to_u64 = *field.length, .at = *field.at + args->count);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = *field.cell,
                            .offset = *field.at * EMBED_SIZEOF(*args->units_read),
                            .src = args->units_read,
                            .bytes = args->count * EMBED_SIZEOF(*args->units_read)});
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

// The current match settled: the first that starts at or after the selection's start, the first of all where none
// does. It is none where the search found none
EMBED_INLINE void view_current_settle(const ViewCtx *args)
{
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    args->view->current = (args->view->matches != 0ULL) ? 0LL : -1LL;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = args->view);
    for (unsigned long long at = 0ULL; (match != EMBED_NULL) && (at < args->view->matches); at += 1ULL)
    {
        const Position start = {match[at][0], match[at][1]};
        if (!EMBED_CALL(view_before, ViewCtx, .one = start, .other = from))
        {
            // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
            args->view->current = (long long)at;
            break;
        }
    }
    g_platform_guard->buf_release(match, g_views_owner);
}

// The text searched for the query where the query or the text changed since the last search. The matches come anew,
// as many as CLI_VIEW_MATCHES at max, a paged text's through the pages, and the current match settles
static void view_search(const ViewCtx *args)
{
    if (!args->view->find_stale)
    {
        return;
    }
    args->view->find_stale = 0;
    args->view->matches = 0ULL;
    args->view->current = -1LL;
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = args->view);
    if (units == EMBED_NULL)
    {
        return;
    }
    const unsigned long long query_capacity = (args->view->find_length * 4ULL) + 1ULL;
    char *const query = g_platform_guard->temporary_buf_alloc(query_capacity, g_views_owner);
    if (query == EMBED_NULL)
    {
        g_platform_guard->buf_release(units, g_views_owner);
        return;
    }
    VerbaLinea line = {query, query_capacity, 0ULL};
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &line, .units = units,
               .count = args->view->find_length);
    (void)mmgr_line_finish(&line);
    g_platform_guard->buf_release(units, g_views_owner);
    const DocNeedle needle = {query, args->view->find_regex, args->view->find_case, args->view->find_word};
    // The matches read into a temporary cell of the max, then put into the view's matches cell, taken once at max
    ViewMatchesFound found = {EMBED_NULL, 0ULL};
    found.match = g_platform_guard->temporary_buf_alloc(CLI_VIEW_MATCHES * EMBED_SIZEOF(*found.match), g_views_owner);
    if ((found.match != EMBED_NULL) &&
        EMBED_CALL(view_matches_find, ViewCtx, .view_read = args->view, .needle = &needle, .found = &found) &&
        (found.count != 0ULL) && view_cell_taken(&args->view->match, CLI_VIEW_MATCHES * EMBED_SIZEOF(*found.match)))
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = args->view->match, .src = found.match, .bytes = found.count * EMBED_SIZEOF(*found.match)});
        args->view->matches = found.count;
    }
    g_platform_guard->buf_release(found.match, g_views_owner);
    g_platform_guard->buf_release(query, g_views_owner);
    view_current_settle(args);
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
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    unsigned long long chosen = args->forward ? 0ULL : args->view->matches - 1ULL;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = args->view);
    if (match == EMBED_NULL)
    {
        return;
    }
    for (unsigned long long at = 0ULL; args->forward && (at < args->view->matches); at += 1ULL)
    {
        const Position start = {match[at][0], match[at][1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = from, .other = start))
        {
            chosen = at;
            break;
        }
    }
    for (unsigned long long at = args->view->matches; !args->forward && (at > 0ULL); at -= 1ULL)
    {
        const Position start = {match[at - 1ULL][0], match[at - 1ULL][1]};
        if (EMBED_CALL(view_before, ViewCtx, .one = start, .other = from))
        {
            chosen = at - 1ULL;
            break;
        }
    }
    // the matches are fewer than CLI_VIEW_MATCHES, which a long long counts
    args->view->current = (long long)chosen;
    args->view->anchor = (Position){match[chosen][0], match[chosen][1]};
    const Position end = {match[chosen][0], match[chosen][2]};
    g_platform_guard->buf_release(match, g_views_owner);
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = end, .extend = 1, .saved = 0);
}

// find opened, the keys its own, a selection on one line its query; and closed
EMBED_INLINE void view_find_open(const ViewCtx *args)
{
    args->view->find_open = 1;
    args->view->find_focus = VIEW_FIND_QUERY;
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    if ((from.line == to.line) && (from.col < to.col))
    {
        args->view->find_length = 0ULL;
        args->view->find_at = 0ULL;
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = from.line);
        const unsigned long long end = (to.col < length) ? to.col : length;
        unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view);
        if (units != EMBED_NULL)
        {
            EMBED_CALL(view_query_append, ViewCtx, .view = args->view, .units_read = units + from.col,
                       .count = end - from.col);
            g_platform_guard->buf_release(units, g_views_owner);
        }
    }
    args->view->find_at = args->view->find_length;
    args->view->find_stale = 1;
}

EMBED_INLINE void view_find_close(const ViewCtx *args)
{
    args->view->find_open = 0;
    args->view->find_focus = VIEW_FIND_NONE;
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
        (view->current >= 0LL) ? EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view) : EMBED_NULL;
    if (match != EMBED_NULL)
    {
        Position from;
        Position to;
        EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
        // the current match is 0 or more, and fewer than the matches
        const unsigned long long *const current = match[(unsigned long long)view->current];
        if ((from.line == current[0]) && (to.line == current[0]) && (from.col == current[1]) && (to.col == current[2]))
        {
            written = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = to, .text = args->text,
                                 .length = args->length, .type = UNDO_ALONE, .err_msg = args->err_msg);
            view->find_stale = 1;
        }
        g_platform_guard->buf_release(match, g_views_owner);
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
    char *const text = g_platform_guard->temporary_buf_alloc(capacity, g_views_owner);
    if (text == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea line = {text, capacity, 0ULL};
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = view, .replace = 1);
    if (units != EMBED_NULL)
    {
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &line, .units = units,
                   .count = view->replace_length);
        g_platform_guard->buf_release(units, g_views_owner);
    }
    const int written = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-all")
                            ? EMBED_CALL(view_matches_replace, ViewCtx, .view = view, .text = text, .length = line.at,
                                         .err_msg = args->err_msg)
                            : EMBED_CALL(view_replace_one, ViewCtx, .view = view, .text = text, .length = line.at,
                                         .err_msg = args->err_msg);
    g_platform_guard->buf_release(text, g_views_owner);
    return written;
}

EMBED_INLINE int view_find_toggle_key(const ViewCtx *args);
EMBED_INLINE int view_find_query_key(const ViewCtx *args);

static int view_find_run(const ViewCtx *args)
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
        view->find_focus = (replace && (view->find_length != 0ULL)) ? VIEW_FIND_REPLACE : VIEW_FIND_QUERY;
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
static int view_find_key(const ViewCtx *args)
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
                      .replace = args->view->find_focus == VIEW_FIND_REPLACE, .err_msg = args->err_msg);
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
        args->view->find_focus = args->replace ? VIEW_FIND_QUERY : VIEW_FIND_REPLACE;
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
static int view_fold(const ViewCtx *args)
{
    CliViewFoldNeedle needle = {args->line, 0ULL, 0ULL, 0};
    (void)EMBED_CALL(document_context.folds_each, DocumentContextCfg, .key = args->view->key,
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
                   .place = (Position){needle.first,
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
static void view_fold_every(const FoldEachCfg *args)
{
    CliView *const view = args->context;
    CliViewFold before = {0ULL, 0ULL};
    if (view->folds != 0u)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = view->fold,
                                .offset = (unsigned long long)(view->folds - 1u) * EMBED_SIZEOF(before),
                                .dst = &before,
                                .bytes = EMBED_SIZEOF(before)});
    }
    const int same = (view->folds != 0u) && (before.first == args->first);
    if (!same && (view->folds == CLI_VIEW_FOLDS))
    {
        return;
    }
    const unsigned int at = same ? (view->folds - 1u) : view->folds;
    const CliViewFold fold_put = {args->first, args->last};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = view->fold,
                            .offset = (unsigned long long)at * EMBED_SIZEOF(fold_put),
                            .src = &fold_put,
                            .bytes = EMBED_SIZEOF(fold_put)});
    view->folds = at + 1u;
}

// Fold All: every fold of the text closed, in place of the folds closed before. The cursor goes to the end of the
// first line of the outermost fold that hides its line. Returns 1, or 0 where no cell is there to take
static int view_folds_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (!view_cell_taken(&view->fold, (unsigned long long)CLI_VIEW_FOLDS * EMBED_SIZEOF(CliViewFold)))
    {
        return 0;
    }
    view->folds_capacity = CLI_VIEW_FOLDS;
    view->folds = 0u;
    (void)EMBED_CALL(document_context.folds_each, DocumentContextCfg, .key = view->key,
                     .each_fold_each = view_fold_every, .context = view);
    CliViewFold hiding = {0ULL, 0ULL};
    if (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = view, .line = view->cursor.line, .hide_timer = &hiding))
    {
        EMBED_CALL(view_move, ViewCtx, .view = view,
                   .place =
                       (Position){hiding.first, EMBED_CALL(view_length, ViewCtx, .view = view, .line = hiding.first)},
                   .extend = 0, .saved = 0);
    }
    else
    {
        view_follow(args);
    }
    return 1;
}

// Unfold All: every closed fold opened
static void view_folds_none(const ViewCtx *args)
{
    args->view->folds = 0u;
    view_follow(args);
}

static int view_unfolded(const ViewCtx *args)
{
    for (unsigned int at = 0u; at < args->view->folds; at += 1u)
    {
        CliViewFold fold_1 = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->view->fold,
                                .offset = (unsigned long long)at * EMBED_SIZEOF(fold_1),
                                .dst = &fold_1,
                                .bytes = EMBED_SIZEOF(fold_1)});

        if (fold_1.first == args->line)
        {
            for (unsigned int after = at + 1u; after < args->view->folds; after += 1u)
            {
                {
                    CliViewFold fold_put = {0ULL, 0ULL};
                    (void)g_platform_guard->movable_buf_read(
                        &(CarcerMovableCfg){.cell = args->view->fold,
                                            .offset = (unsigned long long)after * EMBED_SIZEOF(fold_put),
                                            .dst = &fold_put,
                                            .bytes = EMBED_SIZEOF(fold_put)});
                    (void)g_platform_guard->movable_buf_write(
                        &(CarcerMovableCfg){.cell = args->view->fold,
                                            .offset = (unsigned long long)(after - 1u) * EMBED_SIZEOF(fold_put),
                                            .src = &fold_put,
                                            .bytes = EMBED_SIZEOF(fold_put)});
                }
            }
            args->view->folds -= 1u;
            view_follow(args);
            return 1;
        }
    }
    return 0;
}

// The cursors that a view holds beside its own, as VS Code's editor holds them. Add Cursor Above and
// Add Cursor Below add a cursor a line up or down from each cursor. Add Next Occurrence adds the next place of the
// selection's text as a selection, and Select All Occurrences selects every place of it.
//
// A key that moves or edits at a cursor runs at each cursor, from the first in the text to the last. The edits of one
// input undo as one step, and undo puts the cursors back. Cursors that come to one place, or whose selections overlap,
// become one. The view's own cursor stays.

// The `count_u32` cursors of `cursors` made the view's: those that overlap made one, the first its own cursor and the
// rest beside it in their order. The cursors past VIEW_CURSORS beside its own go. Returns how many stay with its
// own, 0 where no cell is there for the sort, and then the view keeps its cursors as they were
EMBED_INLINE unsigned int view_cursors_settle(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewCursor *const cursors = args->cursors;
    unsigned int *const order =
        g_platform_guard->temporary_buf_alloc(2ULL * args->count_u32 * EMBED_SIZEOF(unsigned int), g_views_owner);
    if (order == EMBED_NULL)
    {
        return 0u;
    }
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + args->count_u32,
               .count_u32 = args->count_u32);
    EMBED_CALL(view_cursors_joined, ViewCtx, .cursors = cursors, .order = order, .work = order + args->count_u32,
               .count_u32 = args->count_u32);
    const unsigned int *const kept = order + args->count_u32;
    unsigned int count = 1u;
    for (unsigned int at = 1u; (at < args->count_u32) && (count <= VIEW_CURSORS); at += 1u)
    {
        if (kept[at] != 0u)
        {
            cursors[count] = cursors[at];
            count += 1u;
        }
    }
    g_platform_guard->buf_release(order, g_views_owner);
    view->cursor = cursors[0].cursor;
    view->anchor = cursors[0].anchor;
    view->goal = cursors[0].goal;
    view->goal_saved = cursors[0].goal_saved;
    view->others_count = 0u;
    if ((count > 1u) && view_cell_taken(&view->others, (unsigned long long)VIEW_CURSORS * EMBED_SIZEOF(CliViewCursor)))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = view->others,
                                .src = cursors + 1,
                                .bytes = (unsigned long long)(count - 1u) * EMBED_SIZEOF(*cursors)});
        view->others_count = count - 1u;
    }
    return count;
}

// the view `view` scrolled to the place `place`, and its own cursor kept where it is
EMBED_INLINE void view_cursors_reveal(const ViewCtx *args)
{
    CliView *const view = args->view;
    const Position own = view->cursor;
    view->cursor = args->place;
    view_follow(args);
    view->cursor = own;
}

static void view_cursors_carry(const ViewCtx *args)
{
    CliViewCursor *const cursors = s_view_carried.cursor;
    for (unsigned int at = 0u; at < s_view_carried.count; at += 1u)
    {
        cursors[at].cursor =
            EMBED_CALL(view_position_map, ViewCtx, .place = cursors[at].cursor, .from = args->made_read->from,
                       .to = args->made_read->to, .end = args->made_read->end, .after = 0);
        cursors[at].anchor =
            EMBED_CALL(view_position_map, ViewCtx, .place = cursors[at].anchor, .from = args->made_read->from,
                       .to = args->made_read->to, .end = args->made_read->end, .after = 0);
    }
    if ((cursors != EMBED_NULL) || (args->view->others_count == 0u))
    {
        return;
    }
    // An edit outside a run, at the view's own cursor alone, carries the cursors beside it in their cell
    CliViewCursor *const others = EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view->others,
                                             .count = args->view->others_count, .size = EMBED_SIZEOF(CliViewCursor));
    if (others == EMBED_NULL)
    {
        args->view->others_count = 0u;
        return;
    }
    s_view_carried = (ViewCarried){others, args->view->others_count, 0u, 0};
    view_cursors_carry(args);
    s_view_carried = (ViewCarried){EMBED_NULL, 0u, 0u, 0};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->view->others,
                            .src = others,
                            .bytes = (unsigned long long)args->view->others_count * EMBED_SIZEOF(*others)});
    g_platform_guard->buf_release(others, g_views_owner);
}

// The cursors beside the view's own of the step the run wrote, kept in the step for undo and redo. The cursors before
// the run are the `count_u32` of `cursors` after the first, and those after it are the view's. A step that the run
// began takes the view's own cursor before the run, the first of `cursors`. A step that the run joined keeps the
// cursors it had before it. Where no cell is there, the step keeps none, and undo leaves one cursor
EMBED_INLINE void view_cursors_step_record(const ViewCtx *args)
{
    const CliView *const view = args->view;
    if (view->undo.done == 0u)
    {
        return;
    }
    CliViewStep step;
    EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = &args->view->undo, .at = view->undo.done - 1u, .record = &step);
    if (args->selected)
    {
        step.cursor_before = args->cursors[0].cursor;
        step.anchor_before = args->cursors[0].anchor;
    }
    step.cursor_after = view->cursor;
    step.anchor_after = view->anchor;
    // the cursors before: the run's own where it began the step, else those the step had, none where it had none
    const unsigned int before = args->selected                 ? (args->count_u32 - 1u)
                                : (step.cursors != EMBED_NULL) ? step.cursors_before
                                                               : 0u;
    const unsigned int after = view->others_count;
    const unsigned long long bytes = (unsigned long long)(before + after) * EMBED_SIZEOF(CliViewCursor);
    CliViewCursor *const kept =
        (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_views_owner) : EMBED_NULL;
    const CarcerMovableEntry *const cell =
        (kept != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_views_owner) : EMBED_NULL;
    if (cell != EMBED_NULL)
    {
        if (args->selected && (before != 0u))
        {
            memor.cpy(&(MemoriaCfg){
                .dst = kept, .src = args->cursors + 1, .bytes = (unsigned long long)before * EMBED_SIZEOF(*kept)});
        }
        else if (before != 0u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = step.cursors, .dst = kept, .bytes = (unsigned long long)before * EMBED_SIZEOF(*kept)});
        }
        if (after != 0u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = view->others, .dst = kept + before, .bytes = (unsigned long long)after * EMBED_SIZEOF(*kept)});
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell, .src = kept, .bytes = bytes});
    }
    g_platform_guard->buf_release(kept, g_views_owner);
    (void)g_platform_guard->movable_buf_release(step.cursors, g_views_owner);
    step.cursors = cell;
    step.cursors_before = (cell != EMBED_NULL) ? before : 0u;
    step.cursors_after = (cell != EMBED_NULL) ? after : 0u;
    EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &args->view->undo, .at = view->undo.done - 1u,
               .record_read = &step);
}

static int view_cursors_each(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    // the cursors as the run moves them, and after them the cursors as they were before it
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 2ULL * count);
    unsigned int *const order =
        (cursors != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(2ULL * count * EMBED_SIZEOF(unsigned int), g_views_owner)
            : EMBED_NULL;
    if (order == EMBED_NULL)
    {
        g_platform_guard->buf_release(cursors, g_views_owner);
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = cursors + count, .src = cursors, .bytes = (unsigned long long)count * EMBED_SIZEOF(*cursors)});
    EMBED_CALL(view_cursors_sorted, ViewCtx, .cursors = cursors, .order = order, .work = order + count,
               .count_u32 = count);
    s_view_carried = (ViewCarried){cursors, count, 0u, 0};
    int taken = 1;
    for (unsigned int at = 0u; taken && (at < count); at += 1u)
    {
        CliViewCursor *const one = &cursors[order[at]];
        view->cursor = one->cursor;
        view->anchor = one->anchor;
        view->goal = one->goal;
        view->goal_saved = one->goal_saved;
        view->past = 0ULL;
        taken = args->run(args);
        *one = (CliViewCursor){view->cursor, view->anchor, view->goal, view->goal_saved};
    }
    const ViewCarried carried = s_view_carried;
    s_view_carried = (ViewCarried){EMBED_NULL, 0u, 0u, 0};
    g_platform_guard->buf_release(order, g_views_owner);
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
    g_platform_guard->buf_release(cursors, g_views_owner);
    return taken;
}

static void view_cursors_merged(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (view->others_count == 0u)
    {
        return;
    }
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 0ULL);
    if (cursors != EMBED_NULL)
    {
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors,
                         .count_u32 = view->others_count + 1u);
    }
    g_platform_guard->buf_release(cursors, g_views_owner);
}

static void view_cursors_none(const ViewCtx *args)
{
    args->view->others_count = 0u;
    args->view->occurrences_word = 0;
}

static void view_cursors_step_put(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->others_count = 0u;
    view->occurrences_word = 0;
    const unsigned int count = args->after ? args->count_u32 : args->from_u32;
    const unsigned long long offset =
        args->after ? (unsigned long long)args->from_u32 * EMBED_SIZEOF(CliViewCursor) : 0ULL;
    if ((args->entry == EMBED_NULL) || (count == 0u) ||
        !view_cell_taken(&view->others, (unsigned long long)VIEW_CURSORS * EMBED_SIZEOF(CliViewCursor)))
    {
        return;
    }
    CliViewCursor *const kept =
        g_platform_guard->temporary_buf_alloc((unsigned long long)count * EMBED_SIZEOF(CliViewCursor), g_views_owner);
    if (kept == EMBED_NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = args->entry, .offset = offset, .dst = kept, .bytes = (unsigned long long)count * EMBED_SIZEOF(*kept)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = view->others, .src = kept, .bytes = (unsigned long long)count * EMBED_SIZEOF(*kept)});
    g_platform_guard->buf_release(kept, g_views_owner);
    view->others_count = count;
}

static int view_cursors_add(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 2ULL * count);
    if (cursors == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    // Each cursor moves a line up or down as the view moves its own, at the cells it keeps. A new cursor goes there,
    // and the view shows the new one that is furthest that way
    unsigned int added = count;
    Position furthest = cursors[0].cursor;
    for (unsigned int at = 0u; (at < count) && (added <= VIEW_CURSORS); at += 1u)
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
    g_platform_guard->buf_release(cursors, g_views_owner);
    EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view, .place = furthest);
    return 1;
}

static int view_cursor_pointed(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == EMBED_NULL)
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
    else if ((on == count) && (count <= VIEW_CURSORS))
    {
        cursors[count] = (CliViewCursor){args->place, args->place, 0ULL, 0};
        total = count + 1u;
    }
    (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = total);
    g_platform_guard->buf_release(cursors, g_views_owner);
    return 1;
}

static int view_cursor_placed(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    if (args->at_u32 > count)
    {
        return 0;
    }
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == EMBED_NULL)
    {
        return 0;
    }
    // Each end goes no further than the text: its line no further than the last, and its unit no further than its
    // line's end
    Position ends[2] = {args->anchor, args->cursor};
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
    g_platform_guard->buf_release(cursors, g_views_owner);
    EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view, .place = ends[1]);
    return 1;
}

// The selection of the cursor `cursors[0]` as UTF-8 into a temporary cell. The call seeks it with case and whole
// words where `exact`, else as find sets its case and whole words. The places of it in the text go into `found`, with a
// cell of CLI_VIEW_MATCHES of them. Returns 1, or 0 with why given where no cell is there. The caller gives back
// `found->match`
EMBED_INLINE int view_occurrences_found(const ViewCtx *args)
{
    const Position from = view_cursor_start(&args->cursors[0]);
    const Position to = view_cursor_end(&args->cursors[0]);
    const unsigned long long bytes =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = from, .to = to) + 1ULL;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes, g_views_owner);
    args->found->match =
        (text != EMBED_NULL)
            ? g_platform_guard->temporary_buf_alloc(CLI_VIEW_MATCHES * EMBED_SIZEOF(*args->found->match), g_views_owner)
            : EMBED_NULL;
    args->found->count = 0ULL;
    int sought = 0;
    if (args->found->match != EMBED_NULL)
    {
        VerbaLinea line = {text, bytes, 0ULL};
        EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = from, .to = to, .out = &line);
        (void)mmgr_line_finish(&line);
        const DocNeedle needle = {text, 0, args->exact ? 1 : args->view->find_case,
                                  args->exact ? 1 : args->view->find_word};
        sought =
            EMBED_CALL(view_matches_find, ViewCtx, .view_read = args->view, .needle = &needle, .found = args->found);
    }
    g_platform_guard->buf_release(text, g_views_owner);
    if (!sought)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-find"));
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
            one->anchor = (Position){one->cursor.line, from};
            one->cursor = (Position){one->cursor.line, to};
            one->goal_saved = 0;
            took = took || (at == args->at_u32);
        }
    }
    return took;
}

static int view_occurrence_next(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int count = view->others_count + 1u;
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = count + 1ULL);
    if (cursors == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-find"));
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
        g_platform_guard->buf_release(cursors, g_views_owner);
        view_follow(args);
        return 1;
    }
    ViewMatchesFound found = {EMBED_NULL, 0ULL};
    const int sought = EMBED_CALL(view_occurrences_found, ViewCtx, .view = view, .cursors = &cursors[last],
                                  .found = &found, .exact = view->occurrences_word, .err_msg = args->err_msg);
    // The next place after the leading selection's end that no cursor selects, round past the text's end to its start
    const Position after = view_cursor_end(&cursors[last]);
    long long chosen = -1LL;
    for (unsigned long long pass = 0ULL; sought && (chosen < 0LL) && (pass < 2ULL); pass += 1ULL)
    {
        for (unsigned long long at = 0ULL; (chosen < 0LL) && (at < found.count); at += 1ULL)
        {
            const Position start = {found.match[at][0], found.match[at][1]};
            const Position end = {found.match[at][0], found.match[at][2]};
            int taken = (pass == 0ULL) && EMBED_CALL(view_before, ViewCtx, .one = start, .other = after);
            for (unsigned int each = 0u; !taken && (each < count); each += 1u)
            {
                const Position one_start = view_cursor_start(&cursors[each]);
                const Position one_end = view_cursor_end(&cursors[each]);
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
        cursors[count] = (CliViewCursor){(Position){found.match[at][0], found.match[at][2]},
                                         (Position){found.match[at][0], found.match[at][1]}, 0ULL, 0};
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count + 1u);
        EMBED_CALL(view_cursors_reveal, ViewCtx, .view = view,
                   .place = (Position){found.match[at][0], found.match[at][2]});
    }
    g_platform_guard->buf_release(found.match, g_views_owner);
    g_platform_guard->buf_release(cursors, g_views_owner);
    return sought;
}

static int view_occurrences_all(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewCursor own = {view->cursor, view->anchor, view->goal, view->goal_saved};
    // an empty selection takes the word its place touches, and the search seeks whole words with case
    const int exact = view_cursor_empty(&own);
    if (exact && !EMBED_CALL(view_cursors_words, ViewCtx, .view = view, .cursors = &own, .count_u32 = 1u, .at_u32 = 0u))
    {
        return 1;
    }
    ViewMatchesFound found = {EMBED_NULL, 0ULL};
    if (!EMBED_CALL(view_occurrences_found, ViewCtx, .view = view, .cursors = &own, .found = &found, .exact = exact,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(found.match, g_views_owner);
        return 0;
    }
    // the view's own selection first, then every other place of its text, VIEW_CURSORS of them at max
    const unsigned long long room = ((found.count < VIEW_CURSORS) ? found.count : VIEW_CURSORS) + 1ULL;
    CliViewCursor *const cursors =
        g_platform_guard->temporary_buf_alloc(room * EMBED_SIZEOF(CliViewCursor), g_views_owner);
    if (cursors != EMBED_NULL)
    {
        cursors[0] = own;
        const Position own_start = view_cursor_start(&own);
        unsigned int count = 1u;
        for (unsigned long long at = 0ULL; (at < found.count) && (count < room); at += 1ULL)
        {
            const int same = (found.match[at][0] == own_start.line) && (found.match[at][1] == own_start.col);
            if (!same)
            {
                cursors[count] = (CliViewCursor){(Position){found.match[at][0], found.match[at][2]},
                                                 (Position){found.match[at][0], found.match[at][1]}, 0ULL, 0};
                count += 1u;
            }
        }
        (void)EMBED_CALL(view_cursors_settle, ViewCtx, .view = view, .cursors = cursors, .count_u32 = count);
        view->occurrences_word = exact;
        view_follow(args);
    }
    g_platform_guard->buf_release(cursors, g_views_owner);
    g_platform_guard->buf_release(found.match, g_views_owner);
    if (cursors == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-find"));
    }
    return cursors != EMBED_NULL;
}

static int view_matches_replace(const ViewCtx *args)
{
    CliView *const view = args->view;
    view_search(args);
    if (view->matches == 0ULL)
    {
        return 1;
    }
    const unsigned int count = view->others_count + 1u;
    // the cursors as the edits carry them, and after them the cursors as they were before the edits
    CliViewCursor *const cursors = EMBED_CALL(view_cursors_list, ViewCtx, .view = view, .count = 2ULL * count);
    unsigned long long (*const match)[3] =
        (cursors != EMBED_NULL) ? EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view) : EMBED_NULL;
    if (match == EMBED_NULL)
    {
        g_platform_guard->buf_release(cursors, g_views_owner);
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    memor.cpy(&(MemoriaCfg){
        .dst = cursors + count, .src = cursors, .bytes = (unsigned long long)count * EMBED_SIZEOF(*cursors)});
    // The last match is the first edit, so that each edit leaves the places of the matches before it as they are
    s_view_carried = (ViewCarried){cursors, count, 0u, 0};
    int written = 1;
    for (unsigned long long at = view->matches; written && (at > 0ULL); at -= 1ULL)
    {
        written =
            EMBED_CALL(view_edit, ViewCtx, .view = view, .from = (Position){match[at - 1ULL][0], match[at - 1ULL][1]},
                       .to = (Position){match[at - 1ULL][0], match[at - 1ULL][2]}, .text = args->text,
                       .length = args->length, .type = UNDO_ALONE, .err_msg = args->err_msg);
    }
    const ViewCarried carried = s_view_carried;
    s_view_carried = (ViewCarried){EMBED_NULL, 0u, 0u, 0};
    g_platform_guard->buf_release(match, g_views_owner);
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
    view->find_stale = 1;
    view_follow(args);
    g_platform_guard->buf_release(cursors, g_views_owner);
    return written;
}

// The edits that the view writes into its text, and their steps, which undo and redo go back
// and forth through. Also the edits of whole lines: join, fill, move, copy, delete, indent and comment.

// one change of one edit written to the text, a paged text's through the pages, the closed folds moved with it: 1, or
// 0 with why given
EMBED_INLINE int view_write(const ViewCtx *args)
{
    const Edit *const *edits = args->edits;
    VerbaLinea *err_msg = args->err_msg;
    args->view->line_known = 0;
    int written = 0;
    if (args->view->paged)
    {
        char shape_text[128];
        VerbaLinea shape = {shape_text, EMBED_SIZEOF(shape_text), 0ULL};
        written = EMBED_CALL(document_out.paged_edit, DocumentOutCfg, .key = args->view->key, .changes = edits,
                             .edits = args->counts, .count_u32 = 1u, .out = &shape, .err_msg = err_msg);
    }
    else
    {
        EditorShape shape;
        written = EMBED_CALL(document_err_msg.edit, DocumentErrMsgCfg, .key = args->view->key, .changes = edits,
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
static unsigned long long view_span_bytes(const ViewCtx *args)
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
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->line_units,
                                                                             .offset = at * EMBED_SIZEOF(unit),
                                                                             .dst = &unit,
                                                                             .bytes = EMBED_SIZEOF(unit)});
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

// One cell for an edit of the span from `from` to `to`, at the exact size it takes. It holds the edit, and work state
// for the text to put in, `append_bytes` bytes and `append_spans` times what the span holds. The text the span holds
// comes after that work state. Returns the cell, or EMBED_NULL with why given
static CliViewEdit *view_edit_cell(const ViewCtx *args)
{
    const unsigned long long consumed_capacity = view_span_bytes(args);
    const unsigned long long append_capacity = args->append_bytes + (args->append_spans * consumed_capacity);
    CliViewEdit *const made = g_platform_guard->temporary_buf_alloc(
        EMBED_SIZEOF(CliViewEdit) + append_capacity + 1ULL + consumed_capacity + 1ULL, g_views_owner);
    if (made == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return EMBED_NULL;
    }
    char *const cell = (char *)(made + 1);
    VerbaLinea consumed = {cell + append_capacity + 1ULL, consumed_capacity + 1ULL, 0ULL};
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = args->from, .to = args->to, .out = &consumed);
    const unsigned long long consumed_length = mmgr_line_finish(&consumed);
    *made = (CliViewEdit){args->from, args->to, args->from, cell, 0ULL, consumed.out, consumed_length};
    return made;
}

// The edit in its cell written to the text, `append_length` bytes at its `put`, and put on record in a step of `type`.
// It joins the last step where it is of the same type and came within VIEW_JOINED milliseconds. A later write of a
// drag joins the step of its drag. The cursor and the anchor go after the text written. Returns 1, or 0 with why given
// and the cell given back
static int view_edit_cell_write(const ViewCtx *args)
{
    if (args->view->sealed)
    {
        command_line_message_put(&(MessageCfg){.id = "document-store.no-text-stored-under",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->view->path},
                                               .count = 1u});
        g_platform_guard->buf_release(args->made, g_views_owner);
        return 0;
    }
    // the edit made, a paged text's through the pages, and the line cell read anew after it
    const Edit edit = {args->made->from, args->made->to, args->made->put, args->made->append_length};
    const Edit *const edits[1] = {&edit};
    const unsigned int counts[1] = {1u};
    args->view->line_known = 0;
    if (!EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                    .err_msg = args->err_msg))
    {
        g_platform_guard->buf_release(args->made, g_views_owner);
        return 0;
    }
    args->made->end = EMBED_CALL(view_position_end, ViewCtx, .from = args->made->from, .text = args->made->put,
                                 .bytes = args->made->append_length);
    // the view's other cursors carried through the edit
    EMBED_CALL(view_cursors_carry, ViewCtx, .view = args->view, .made_read = args->made);
    // The step the edit joins or begins. An edit after the first of one input run at each cursor joins the step of that
    // input, whatever its type
    CliViewStep step;
    int joined = 0;
    const unsigned int added = EMBED_CALL(
        undo_steps.added, UndoStepsCfg, .steps = &args->view->undo, .record = &step, .from = args->made->from,
        .to = args->made->to, .end = args->made->end, .put = args->made->put, .put_length = args->made->append_length,
        .taken = args->made->consumed, .taken_length = args->made->consumed_length, .type = args->type,
        .under = args->under, .joins = s_view_carried.edits != 0u, .now_ms = clock_milliseconds(),
        .join_ms = VIEW_JOINED, .joined_out = &joined);
    s_view_carried.begun = s_view_carried.begun || ((s_view_carried.cursor != EMBED_NULL) && !joined);
    if (added != UNDO_DONE)
    {
        g_platform_guard->buf_release(args->made, g_views_owner);
        mmgr_line_put(args->err_msg,
                      command_line_message((added == UNDO_NO_STEP) ? "view-write.not-enough-memory-undo"
                                                                   : "pages-edit.not-enough-memory-edit"));
        return 0;
    }
    if (!joined)
    {
        step.cursor_before = args->view->cursor;
        step.anchor_before = args->view->anchor;
    }
    s_view_carried.edits += (s_view_carried.cursor != EMBED_NULL) ? 1u : 0u;
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->made->end, .extend = 0, .saved = 0);
    step.cursor_after = args->view->cursor;
    step.anchor_after = args->view->anchor;
    EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &args->view->undo, .at = args->view->undo.done - 1u,
               .record_read = &step);
    g_platform_guard->buf_release(args->made, g_views_owner);
    return 1;
}

// `length` bytes of `text` written over the span from `from` to `to`, as view_edit_cell_write writes them: 1, or 0
// with why given
static int view_edit(const ViewCtx *args)
{
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = args->from, .to = args->to,
                   .append_bytes = args->length, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = made->put, .src = args->text, .bytes = args->length});
    made->put[args->length] = '\0';
    made->append_length = args->length;
    return EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = args->type,
                      .err_msg = args->err_msg);
}

// one edit of an undo or a redo written into the view, whose call is the context
static int view_undo_write(const UndoWriteCfg *write)
{
    const ViewCtx *const args = write->context;
    const Edit edit = {write->from, write->to, write->text, write->length};
    const Edit *const edits[1] = {&edit};
    const unsigned int counts[1] = {1u};
    return EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                      .err_msg = args->err_msg);
}

// The cursors put as the step `step` has them, those after it where `after` is 1. `answer` tells how the step went. 1,
// or 0 with why given where it did not go
static int view_step_settled(const ViewCtx *args, const CliViewStep *step, unsigned int answer, int after)
{
    if (answer == UNDO_NONE)
    {
        return 1;
    }
    if (answer != UNDO_DONE)
    {
        // the write of a refused edit gave its reason
        mmgr_line_put(args->err_msg,
                      (answer == UNDO_NO_EDIT) ? command_line_message("view-write.not-enough-memory-text") : "");
        return 0;
    }
    args->view->cursor = after ? step->cursor_after : step->cursor_before;
    args->view->anchor = after ? step->anchor_after : step->anchor_before;
    args->view->goal_saved = 0;
    EMBED_CALL(view_cursors_step_put, ViewCtx, .view = args->view, .entry = step->cursors,
               .from_u32 = step->cursors_before, .count_u32 = step->cursors_after, .after = after);
    view_follow(args);
    return 1;
}

// the last step done undone, its edits written back from the last to the first; and the first step undone done again
static int view_undone(const ViewCtx *args)
{
    ViewCtx call = *args;
    CliViewStep step;
    const unsigned int answer = EMBED_CALL(undo_steps.undone, UndoStepsCfg, .steps = &args->view->undo, .record = &step,
                                           .write = view_undo_write, .context = &call);
    return view_step_settled(args, &step, answer, 0);
}

static int view_redone(const ViewCtx *args)
{
    ViewCtx call = *args;
    CliViewStep step;
    const unsigned int answer = EMBED_CALL(undo_steps.redone, UndoStepsCfg, .steps = &args->view->undo, .record = &step,
                                           .write = view_undo_write, .context = &call);
    return view_step_settled(args, &step, answer, 1);
}

// the selection written over with `length` bytes of `text`, or the text put at the cursor where no selection is
static int view_type(const ViewCtx *args)
{
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = args->text,
                      .length = args->length, .type = args->type, .err_msg = args->err_msg);
}

// the cursor and the anchor put where an edit leaves them, and the last step done keeps them for redo to put back
static void view_settle(const ViewCtx *args)
{
    Position cursor = args->cursor;
    Position anchor = args->anchor;
    args->view->cursor = cursor;
    args->view->anchor = anchor;
    args->view->goal_saved = 0;
    if (args->view->undo.done != 0u)
    {
        CliViewStep step;
        EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = &args->view->undo, .at = args->view->undo.done - 1u,
                   .record = &step);
        step.cursor_after = cursor;
        step.anchor_after = anchor;
        EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &args->view->undo, .at = args->view->undo.done - 1u,
                   .record_read = &step);
    }
    view_follow(args);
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
            if (depth < EMBED_SIZEOF(open) / EMBED_SIZEOF(open[0]))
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
        EMBED_SIZEOF(RegexpWorkState) + ((count + 1ULL) * EMBED_SIZEOF(unsigned int)), g_views_owner);
    if (cell == EMBED_NULL)
    {
        return 0;
    }
    unsigned int *const characters = (unsigned int *)(void *)(cell + EMBED_SIZEOF(RegexpWorkState));
    // the units read as characters, a surrogate pair one character
    unsigned long long read = 0ULL;
    unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view);
    if (units == EMBED_NULL)
    {
        g_platform_guard->buf_release(cell, g_views_owner);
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
    g_platform_guard->buf_release(units, g_views_owner);
    char error_text[256];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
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
    g_platform_guard->buf_release(cell, g_views_owner);
    return matched;
}

// A line broken at the cursor, and the new line indented as the one it leaves. It goes a step deeper after a bracket
// the line leaves open before the cursor. It also goes deeper after a line the language's pattern gives as opening a
// block. The closer goes to a line of its own at the first line's depth in two cases. One is where what follows the
// cursor closes that bracket. The other is where the characters about the cursor are a pair
static int view_newline(const ViewCtx *args)
{
    Position from;
    Position to;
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
    char text[PATH_MAX_LEN];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_ch(&line, '\n');
    for (unsigned long long at = 0ULL; (at < saved) && (line.at + 4ULL < EMBED_SIZEOF(text)); at += 1ULL)
    {
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line,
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
        const unsigned long long cursor_col =
            EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = text + 1, .size = prefix_bytes + step_bytes);
        mmgr_line_ch(&line, '\n');
        mmgr_line_put_n(&line, text + 1, prefix_bytes);
        if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = (Position){to.line, to.col + gap},
                        .text = text, .length = line.at, .type = UNDO_ALONE, .err_msg = args->err_msg))
        {
            return 0;
        }
        const Position between = {from.line + 1ULL, cursor_col};
        EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = between, .anchor = between);
        return 1;
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = text, .length = line.at,
                      .type = UNDO_ALONE, .err_msg = args->err_msg);
}

// The character before the cursor taken out, or the selection. A pair's opener before the cursor and its closer after
// it both go. In a line's indentation of spaces, a step of them goes. At a line's start, the line joins the one before
static int view_backspace(const ViewCtx *args)
{
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "", .length = 0ULL,
                          .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
    }
    const Position at = args->view->cursor;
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
        return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (Position){at.line, at.col - 1ULL},
                          .to = (Position){at.line, at.col + 1ULL}, .text = "", .length = 0ULL,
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
            return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (Position){at.line, at.col - back},
                              .to = at, .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE,
                              .err_msg = args->err_msg);
        }
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view,
                      .from = EMBED_CALL(view_leave, ViewCtx, .view = args->view, .place = at), .to = at, .text = "",
                      .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
}

// the character at the cursor taken out, or the selection; at a line's end the next line joined to it
static int view_delete(const ViewCtx *args)
{
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "", .length = 0ULL,
                          .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
    }
    const Position at = args->view->cursor;
    const Position next = EMBED_CALL(view_right, ViewCtx, .view = args->view, .place = at);
    if ((next.line == at.line) && (next.col == at.col))
    {
        return 1;
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = at, .to = next, .text = "", .length = 0ULL,
                      .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
}

// a tab typed: an indentation's step at the cursor, spaces to the next stop or a tab
static int view_on_tab(const ViewCtx *args)
{
    if (args->view->indent.tabs == 1)
    {
        return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = "\t", .length = 1ULL,
                          .type = CLI_VIEW_TYPE_SPACE, .err_msg = args->err_msg);
    }
    const unsigned long long step = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long cell =
        EMBED_CALL(view_cell_get, ViewCtx, .view = args->view, .line = from.line, .col = from.col);
    const unsigned long long spaces = step - (cell % step);
    char text[64];
    const unsigned long long count = (spaces < EMBED_SIZEOF(text)) ? spaces : EMBED_SIZEOF(text) - 1ULL;
    memor.set(&(MemoriaCfg){.dst = text, .val = ' ', .bytes = count});
    return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = text, .length = count,
                      .type = CLI_VIEW_TYPE_SPACE, .err_msg = args->err_msg);
}

// the span from `from` to `to` of the text written into `out` as UTF-8, each line but the last followed by "\n"
static void view_span_write(const ViewCtx *args)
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
            (start < end) ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = args->view) : EMBED_NULL;
        if (units != EMBED_NULL)
        {
            EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = out, .units = units + start,
                       .count = end - start);
            g_platform_guard->buf_release(units, g_views_owner);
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
    const Position from = args->from;
    unsigned long long capacity = 0ULL;
    for (unsigned long long line = from.line; line <= args->to.line; line += 1ULL)
    {
        capacity += (EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line) * 4ULL) + 1ULL;
    }
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity + args->length + 8ULL, g_views_owner);
    if (cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("view-write.not-enough-memory-word"));
        return 0;
    }
    VerbaLinea wrapped = {cell, capacity + args->length + 8ULL, 0ULL};
    mmgr_line_put_n(&wrapped, args->text, args->length);
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = from, .to = args->to, .out = &wrapped);
    EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &wrapped, .character = args->character);
    const int written = EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = args->to, .text = cell,
                                   .length = wrapped.at, .type = UNDO_ALONE, .err_msg = args->err_msg);
    g_platform_guard->buf_release(cell, g_views_owner);
    if (!written)
    {
        return 0;
    }
    const Position end = args->view->cursor;
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = (Position){end.line, end.col - 1ULL},
               .anchor = (Position){from.line, from.col + 1ULL});
    return 1;
}

// A closing bracket, `length` bytes of `text`, typed at `from` on a lead of blanks. The lead goes back a step: a tab,
// the step's spaces where the lead ends in them, else the run of blanks it ends in. The bracket goes after it
EMBED_INLINE int view_character_outdent(const ViewCtx *args)
{
    const Position from = args->from;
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
    char lead[PATH_MAX_LEN];
    VerbaLinea line = {lead, EMBED_SIZEOF(lead), 0ULL};
    for (unsigned long long at = 0ULL; (at < less) && (line.at + 4ULL < EMBED_SIZEOF(lead)); at += 1ULL)
    {
        EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line,
                   .character = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = from.line, .col = at));
    }
    mmgr_line_put_n(&line, args->text, args->length);
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = (Position){from.line, 0ULL}, .to = args->to,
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
static int view_character_type(const ViewCtx *args)
{
    unsigned int character = args->character;
    Position from;
    Position to;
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
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (Position){to.line, to.col + 1ULL}, .extend = 0,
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
            (((EMBED_CALL(document_key_line.run_roles, DocumentKeyLineCfg, .key = args->view->key,
                          .line = (unsigned int)from.line, .col = (from.col > 0ULL) ? (from.col - 1ULL) : 0ULL) &
               ROLE_QUOTED) != 0u) ||
             ((EMBED_CALL(view_quotes_before, ViewCtx, .view = args->view, .line = from.line, .col = from.col,
                          .unit = character) %
               2u) == 1u));
        const int prev_ok = !quote || (!quoted && ((prev != 0u) ? (!EMBED_CALL(view_word_unit, ViewCtx, .unit = prev) &&
                                                                   (prev != '\\') && (prev != character))
                                                                : 1));
        if (next_ok && prev_ok)
        {
            char both[16];
            VerbaLinea line = {both, EMBED_SIZEOF(both), 0ULL};
            mmgr_line_put_n(&line, args->text, args->length);
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &line, .character = close);
            if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = both,
                            .length = line.at, .type = args->type, .err_msg = args->err_msg))
            {
                return 0;
            }
            const Position end = args->view->cursor;
            const Position between = {end.line, end.col - 1ULL};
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
        g_platform_guard->buf_release(args->made, g_views_owner);
        return 0;
    }
    args->made->put += head;
    args->made->consumed += head;
    args->made->append_length -= head;
    args->made->consumed_length -= head;
    if (head_lines != 0ULL)
    {
        args->made->from = (Position){args->made->from.line + head_lines, 0ULL};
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
        args->made->to = (Position){line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line)};
    }
    return 1;
}

// The edit its cell holds written as a step of its own, cut to the lines it changes. The selection goes through the
// span it covers whole. The cursor goes to the text's end where it was in the span. The anchor goes to its start, or
// its end where the anchor was after the cursor
static int view_cell_replace(const ViewCtx *args)
{
    const Position from = args->made->from;
    const Position to = args->made->to;
    const Position end = EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = args->made->put,
                                    .bytes = args->made->append_length);
    const Position cursor = args->view->cursor;
    const Position anchor = args->view->anchor;
    const int after = EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
                      EMBED_CALL(view_before, ViewCtx, .one = cursor, .other = anchor);
    const Position cursor_transferred =
        EMBED_CALL(view_position_map, ViewCtx, .place = cursor, .from = from, .to = to, .end = end, .after = 1);
    const Position anchor_transferred =
        EMBED_CALL(view_position_map, ViewCtx, .place = anchor, .from = from, .to = to, .end = end, .after = after);
    if (!view_edit_trim(args))
    {
        args->view->anchor = anchor_transferred;
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = cursor_transferred, .extend = 1, .saved = 0);
        return 1;
    }
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = args->made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor_transferred, .anchor = anchor_transferred);
    return 1;
}

// The selection's lines joined into one, and a cursor's line with the line after it. Where two lines meet, the space
// becomes one space, or none where either side is blank
static int view_lines_join(const ViewCtx *args)
{
    Position from;
    Position to;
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
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (Position){first, 0ULL},
                   .to = (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    // a line's break gives way to the one space, and the joined text thus never outgrows the text read
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    // each line copied whole to its newline, the newlines and blanks around them found a word at a time
    unsigned long long read = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed,
                                         .at = 0ULL, .size = size, .set = "\n");
    memor.cpy(&(MemoriaCfg){.dst = put, .src = consumed, .bytes = (embed_word)read});
    unsigned long long at = read;
    while (read < size)
    {
        read = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = consumed, .at = read + 1ULL,
                          .size = size, .set = " \t");
        at = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = put, .at = at, .set = " \t");
        if ((at != 0ULL) && (read < size) && (consumed[read] != '\n'))
        {
            put[at] = ' ';
            at += 1ULL;
        }
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed,
                                                  .at = read, .size = size, .set = "\n");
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
static int view_lines_fill(const ViewCtx *args)
{
    Position from;
    Position to;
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
    const unsigned long long width = (s_view_fill_columns != 0ULL) ? s_view_fill_columns : args->view->columns;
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
    const Position span_from = {first, 0ULL};
    const Position span_to = {last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    // Each line laid out opens with the indentation. A line holds a word at least, and a word takes two bytes of the
    // span at least with the space after it. Thus the indentations take indent times half the span at max
    const unsigned long long span =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = span_from, .to = span_to);
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = span_from, .to = span_to,
                   .append_bytes = indent * ((span / 2ULL) + 1ULL), .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
        read += EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = consumed + read, .at = 0ULL,
                           .size = size - read, .set = " \t\n");
        const unsigned long long end =
            read + EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed + read, .at = 0ULL,
                              .size = size - read, .set = " \t\n");
        if (end == read)
        {
            break;
        }
        // a word takes a cell a character
        const unsigned long long word_cells =
            EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = consumed + read, .size = end - read);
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
static int view_lines_move(const ViewCtx *args)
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
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (Position){from_line, 0ULL},
                   .to = (Position){to_line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = to_line)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
    const Position cursor = {args->up ? args->view->cursor.line - 1ULL : args->view->cursor.line + 1ULL,
                             args->view->cursor.col};
    const Position anchor = {args->up ? args->view->anchor.line - 1ULL : args->view->anchor.line + 1ULL,
                             args->view->anchor.col};
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// the selection's lines copied above or below themselves: below, the selection goes with the copy; above, it stays
static int view_lines_copy(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const Position head = {first, 0ULL};
    const Position foot = {last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    const unsigned long long bytes = EMBED_CALL(view_span_bytes, ViewCtx, .view = args->view, .from = head, .to = foot);
    const Position place = args->up ? head : foot;
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = place, .to = place,
                                         .append_bytes = bytes + 1ULL, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
    const Position cursor = {args->view->cursor.line + (((args->view->cursor.line > last) || !args->up) ? by : 0ULL),
                             args->view->cursor.col};
    const Position anchor = {args->view->anchor.line + (((args->view->anchor.line > last) || !args->up) ? by : 0ULL),
                             args->view->anchor.col};
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// The selection's lines deleted with a line's break: the one after them where one follows, else the one before. The
// cursor stays on what comes up into their place, at its column as far as that line reaches
static int view_lines_delete(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    const unsigned long long col = args->view->cursor.col;
    const int follows = last + 1ULL < count;
    const Position from =
        (follows || (first == 0ULL))
            ? (Position){first, 0ULL}
            : (Position){first - 1ULL, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = first - 1ULL)};
    const Position to = follows ? (Position){last + 1ULL, 0ULL}
                                : (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)};
    if (!EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = "", .length = 0ULL,
                    .type = UNDO_ALONE, .err_msg = args->err_msg))
    {
        return 0;
    }
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = from.line);
    const Position place = {from.line, (col < length) ? col : length};
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = place, .anchor = place);
    return 1;
}

// The selection's lines a step of indentation deeper, or a step shallower, and a blank line among several stays as it
// is. A step is a tab, or as many spaces of a step as lead the line. The selection goes with them, and a place at a
// line's start stays there where a selection is
static int view_lines_indent(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const int tabs = args->view->indent.tabs == 1;
    const unsigned long long stop = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    const unsigned long long step = tabs ? 1ULL : stop;
    const unsigned long long lines = last - first + 1ULL;
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (Position){first, 0ULL},
                   .to = (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = args->deeper ? lines * step : 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    char *const put = made->put;
    const int selected = EMBED_CALL(view_select, ViewCtx, .view_read = args->view);
    Position cursor = args->view->cursor;
    Position anchor = args->view->anchor;
    unsigned long long at = 0ULL;
    unsigned long long read = 0ULL;
    for (unsigned long long line = first; line <= last; line += 1ULL)
    {
        // the line to its newline, found a word at a time, and whether a byte of it is no blank
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed,
                                                  .at = read, .size = size, .set = "\n");
        const int filled = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = consumed, .at = read,
                                      .size = end, .set = " \t") < end;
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
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// The selection's filled lines become comments with the language's line mark, at the least indentation among them.
// Where each has its mark already, the mark and a space after it come out. The selection goes through each line's edit
static int view_lines_comment(const ViewCtx *args)
{
    const unsigned long long token =
        cellul.len(&(CatenaFinitaCfg){.src = args->view->comment_line, .cap = EMBED_SIZEOF(args->view->comment_line)});
    unsigned long long first = 0ULL;
    unsigned long long last = 0ULL;
    EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    const unsigned long long lines = last - first + 1ULL;
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (Position){first, 0ULL},
                   .to = (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = lines * (token + 1ULL), .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
        g_platform_guard->buf_release(made, g_views_owner);
        return 1;
    }
    const int after = EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
                      EMBED_CALL(view_before, ViewCtx, .one = args->view->cursor, .other = args->view->anchor);
    const unsigned long long token_units =
        EMBED_CALL(text_size_byte.units, TextSizeByteCfg, .text = args->view->comment_line, .size = token);
    Position cursor = args->view->cursor;
    Position anchor = args->view->anchor;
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
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = cursor, .anchor = anchor);
    return 1;
}

// The selection wrapped in the language's block marks, and the selection stays on the same text. Where the marks wrap
// it already, the marks and a space inside each come out
static int view_block_comment(const ViewCtx *args)
{
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long open =
        cellul.len(&(CatenaFinitaCfg){.src = args->view->comment_open, .cap = EMBED_SIZEOF(args->view->comment_open)});
    const unsigned long long close = cellul.len(
        &(CatenaFinitaCfg){.src = args->view->comment_close, .cap = EMBED_SIZEOF(args->view->comment_close)});
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = from, .to = to,
                   .append_bytes = open + close + 2ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
    const Position start = EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = put, .bytes = saved_from);
    const Position end =
        EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = put, .bytes = saved_from + saved_bytes);
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = end, .anchor = start);
    return 1;
}

// a line opened below the cursor's line at its indentation, the cursor on it; or above it, the cursor on that line
static int view_line_insert(const ViewCtx *args)
{
    const unsigned long long line = args->view->cursor.line;
    const unsigned long long lead = EMBED_CALL(view_first_character, ViewCtx, .view = args->view, .line = line);
    const Position place = args->below
                               ? (Position){line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line)}
                               : (Position){line, 0ULL};
    // the lead is blanks, a byte a unit
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = place, .to = place,
                                         .append_bytes = lead + 1ULL, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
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
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!args->below)
    {
        const Position saved = {line, lead};
        EMBED_CALL(view_settle, ViewCtx, .view = args->view, .cursor = saved, .anchor = saved);
    }
    return 1;
}

// the whole lines the selection touches selected, through the next line's start, the next line taken where the
// selection is whole lines already
static void view_line_select(const ViewCtx *args)
{
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    const unsigned long long count = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view) && (from.col == 0ULL) && (to.col == 0ULL))
    {
        to.col = 1ULL;
    }
    const unsigned long long last = ((to.col == 0ULL) && (to.line > from.line)) ? to.line - 1ULL : to.line;
    args->view->anchor = (Position){from.line, 0ULL};
    EMBED_CALL(view_move, ViewCtx, .view = args->view,
               .place = (last + 1ULL < count)
                            ? (Position){last + 1ULL, 0ULL}
                            : (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
               .extend = 1, .saved = 0);
}

// The sort and the case of lines, and the selection that grows and shrinks. Also the view's commands,
// and the keys and the text that the view takes.

// The selection's lines, or with a cursor alone the whole text's, sorted by the numeric collator. With `unique`, the
// lines that repeat one before them come out, and the first of each stays. A table of the lines' places and numbers
// lasts the call, and the text is the edit's own
static int view_lines_sort(const ViewCtx *args)
{
    unsigned long long first = 0ULL;
    unsigned long long last = (EMBED_CALL(view_lines, ViewCtx, .view_read = args->view) != 0ULL)
                                  ? EMBED_CALL(view_lines, ViewCtx, .view_read = args->view) - 1ULL
                                  : 0ULL;
    if (EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        EMBED_CALL(view_lines_cover, ViewCtx, .view_read = args->view, .first_pointer = &first, .last_pointer = &last);
    }
    // an unsigned int counts the lines a text holds
    const unsigned int count = (unsigned int)(last - first + 1ULL);
    if (count < 2u)
    {
        return 1;
    }
    CliViewEdit *const made =
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (Position){first, 0ULL},
                   .to = (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    const unsigned long long table = (((unsigned long long)count + 1ULL) * EMBED_SIZEOF(unsigned long long)) +
                                     ((unsigned long long)count * ((2ULL * EMBED_SIZEOF(unsigned int)) + 1ULL));
    unsigned long long *const start =
        (made != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(table, g_views_owner) : EMBED_NULL;
    if (start == EMBED_NULL)
    {
        g_platform_guard->buf_release(made, g_views_owner);
        return 0;
    }
    unsigned int *const order = (unsigned int *)(start + count + 1u);
    unsigned int *const work = order + count;
    unsigned char *const repeats = (unsigned char *)(work + count);
    const char *const consumed = made->consumed;
    const unsigned long long size = made->consumed_length;
    // each line starts past a newline, the newlines found a word at a time
    unsigned int line = 0u;
    start[0] = 0ULL;
    for (unsigned long long at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed,
                                            .at = 0ULL, .size = size, .set = "\n");
         at < size; at = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = consumed,
                                    .at = at + 1ULL, .size = size, .set = "\n"))
    {
        line += 1u;
        start[line] = at + 1ULL;
    }
    start[count] = size + 1ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        order[at] = at;
    }
    char *const put = made->put;
    unsigned long long at = 0ULL;
    if (args->unique)
    {
        EMBED_CALL(view_lines_merge, ViewCtx, .text = consumed, .start = start, .order = order, .work = work,
                   .count_u32 = count, .compare = view_lines_bytes, .descending = 0);
        memor.set(&(MemoriaCfg){.dst = repeats, .val = 0, .bytes = count});
        for (unsigned int sorted = 1u; sorted < count; sorted += 1u)
        {
            const unsigned int one = order[sorted - 1u];
            const unsigned int other = order[sorted];
            if (EMBED_CALL(view_lines_bytes, CompareCfg, .one = consumed + start[one],
                           .one_length = start[one + 1u] - start[one] - 1ULL, .other = consumed + start[other],
                           .other_length = start[other + 1u] - start[other] - 1ULL) == 0)
            {
                repeats[other] = 1u;
            }
        }
    }
    else
    {
        EMBED_CALL(view_lines_merge, ViewCtx, .text = consumed, .start = start, .order = order, .work = work,
                   .count_u32 = count, .compare = view_lines_collated, .descending = args->descending);
    }
    for (unsigned int written = 0u; written < count; written += 1u)
    {
        const unsigned int each = args->unique ? written : order[written];
        if (!args->unique || !repeats[each])
        {
            if (at != 0ULL)
            {
                put[at] = '\n';
                at += 1ULL;
            }
            const unsigned long long length = start[each + 1u] - start[each] - 1ULL;
            memor.cpy(&(MemoriaCfg){.dst = put + at, .src = consumed + start[each], .bytes = length});
            at += length;
        }
    }
    made->append_length = at;
    g_platform_guard->buf_release(start, g_views_owner);
    return EMBED_CALL(view_cell_replace, ViewCtx, .view = args->view, .made = made, .err_msg = args->err_msg);
}

// the selection, or the word at the cursor, in capitals (`mode` 1), small characters (0) or with each word's first
// character a capital and the rest small (2)
EMBED_INLINE int view_case_change(const ViewCtx *args)
{
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view))
    {
        unsigned long long start = 0ULL;
        unsigned long long end = 0ULL;
        if (!EMBED_CALL(view_word_span, ViewCtx, .view = args->view, .line = args->view->cursor.line,
                        .col = args->view->cursor.col, .from_u64s = &start, .to_u64s = &end))
        {
            return 1;
        }
        from = (Position){args->view->cursor.line, start};
        to = (Position){args->view->cursor.line, end};
    }
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = from, .to = to,
                                         .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea cased = {made->put, made->consumed_length + 1ULL, 0ULL};
    int in_word = 0;
    for (unsigned long long at = 0ULL; at < made->consumed_length;)
    {
        unsigned long long bytes = 0ULL;
        const unsigned int unit = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = made->consumed,
                                             .size = made->consumed_length, .at = at, .length = &bytes);
        at += bytes;
        if (args->mode == 2u)
        {
            const int begins = !in_word && EMBED_CALL(view_unit_character, ViewCtx, .unit = unit);
            in_word = begins || (in_word && EMBED_CALL(view_unit_word_on, ViewCtx, .unit = unit));
            const unsigned int inside_unit =
                in_word ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 0) : unit;
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &cased,
                       .character =
                           begins ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 1) : inside_unit);
        }
        else
        {
            EMBED_CALL(line_character_internal.utf8_append, LineLetterCtx, .line = &cased,
                       .character = EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = args->mode == 1u));
        }
    }
    made->append_length = cased.at;
    const Position cursor = args->view->cursor;
    const Position anchor = args->view->anchor;
    const Position end =
        EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = made->put, .bytes = made->append_length);
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = UNDO_ALONE,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    EMBED_CALL(view_settle, ViewCtx, .view = args->view,
               .cursor = EMBED_CALL(view_position_map, ViewCtx, .place = cursor, .from = from, .to = to, .end = end,
                                    .after = 1),
               .anchor = EMBED_CALL(view_position_map, ViewCtx, .place = anchor, .from = from, .to = to, .end = end,
                                    .after = 0));
    return 1;
}

// the cursor taken past the bracket the one at it pairs with, where one is there
EMBED_INLINE void view_bracket_jump(const ViewCtx *args)
{
    Position pair[2];
    if (EMBED_CALL(view_pair, ViewCtx, .view_read = args->view, .pair = pair))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (Position){pair[1].line, pair[1].col + 1ULL},
                   .extend = 0, .saved = 0);
    }
}

// The selection grown to the least span the tree reads off the text that holds it and is more than it. The selection
// it grew from stays for Shrink Selection. A paged text is not in memory whole, and has no spans to grow through
static int view_selection_grow(const ViewCtx *args)
{
    ViewGrowRead grow = {args->view, {0ULL, 0ULL}, {0ULL, 0ULL}, {0}, args->err_msg, 1};
    grow.span.found = 0;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &grow.from, .to_pointer = &grow.to);
    if (args->view->paged || !EMBED_CALL(document_key.text_each, DocumentKeyCfg, .key = args->view->key,
                                         .each = view_grow_spans, .context = &grow))
    {
        return 1;
    }
    if (!grow.read)
    {
        return 0;
    }
    const CliViewSpan span = grow.span;
    if (span.found)
    {
        args->view->grown_count =
            EMBED_CALL(view_still_grow, ViewCtx, .view_read = args->view) ? args->view->grown_count : 0u;
        if (args->view->grown_count == CLI_VIEW_GROWN)
        {
            for (unsigned int at = 1u; at < CLI_VIEW_GROWN; at += 1u)
            {
                args->view->grown[at - 1u][0] = args->view->grown[at][0];
                args->view->grown[at - 1u][1] = args->view->grown[at][1];
            }
            args->view->grown_count -= 1u;
        }
        args->view->grown[args->view->grown_count][0] = args->view->cursor;
        args->view->grown[args->view->grown_count][1] = args->view->anchor;
        args->view->grown_count += 1u;
        args->view->anchor = (Position){span.from.line, span.from.col};
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (Position){span.to.line, span.to.col}, .extend = 1,
                   .saved = 0);
        args->view->grown_cursor = args->view->cursor;
        args->view->grown_anchor = args->view->anchor;
    }
    return 1;
}

// the last step Expand Selection took taken back, where the selection is still the one it made
EMBED_INLINE void view_selection_shrunk(const ViewCtx *args)
{
    if (EMBED_CALL(view_still_grow, ViewCtx, .view_read = args->view))
    {
        args->view->grown_count -= 1u;
        args->view->anchor = args->view->grown[args->view->grown_count][1];
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->view->grown[args->view->grown_count][0],
                   .extend = 1, .saved = 0);
        args->view->grown_cursor = args->view->cursor;
        args->view->grown_anchor = args->view->anchor;
    }
}

// The Edit menu's own commands by `name`: Undo, Redo, Select All, Cut, Copy and Paste. Returns 1 with whether the view
// took it into `reserved`, or 0 where `name` is none of them
EMBED_INLINE int view_edit_run(const ViewCtx *args);

// The line commands by `name`. They are Delete Line, Indent Line, Outdent Line, and Insert Line Below and Above. Then
// come Delete to Word Start and End, Scroll Line Up and Down, Fold and Unfold. Delete to Word Start acts as Backspace
// where the view has a selection or the cursor is at the line's start. Delete to Word End acts as Delete where the view
// has a selection or the cursor is at the line's end. Returns 1 with whether the view took it into `reserved`, or 0
// where `name` is none of them
EMBED_INLINE int view_line_run(const ViewCtx *args);

// `name` run where it names a line edit of the menus: 1 with whether the view took it into `reserved`, or 0 where it
// names none
static int view_command_run(const ViewCtx *args)
{
    int *reserved = args->reserved;
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "comment"))
    {
        if (args->view->comment_line[0] != '\0')
        {
            *reserved = view_lines_comment(args);
        }
        else if (args->view->comment_open[0] != '\0')
        {
            *reserved = view_block_comment(args);
        }
        else
        {
            *reserved = 1;
        }
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "expand-line-selection"))
    {
        view_line_select(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "join-lines"))
    {
        *reserved = view_lines_join(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "fill-paragraph"))
    {
        *reserved = view_lines_fill(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-ascending") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-descending"))
    {
        *reserved = EMBED_CALL(view_lines_sort, ViewCtx, .view = args->view,
                               .descending =
                                   EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "sort-descending"),
                               .unique = 0, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "unique-lines"))
    {
        *reserved = EMBED_CALL(view_lines_sort, ViewCtx, .view = args->view, .descending = 0, .unique = 1,
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "upper-case") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "lower-case") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "title-case"))
    {
        const unsigned int title_mode =
            EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "title-case") ? 2u : 0u;
        *reserved = EMBED_CALL(
            view_case_change, ViewCtx, .view = args->view,
            .mode = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "upper-case") ? 1u : title_mode,
            .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-up") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-down"))
    {
        *reserved = EMBED_CALL(view_lines_copy, ViewCtx, .view = args->view,
                               .up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy-line-up"),
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-up") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-down"))
    {
        *reserved = EMBED_CALL(view_lines_move, ViewCtx, .view = args->view,
                               .up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "move-line-up"),
                               .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "bracket"))
    {
        view_bracket_jump(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "expand-selection"))
    {
        *reserved = view_selection_grow(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "shrink-selection"))
    {
        view_selection_shrunk(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "fold-all"))
    {
        (void)view_folds_all(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "unfold-all"))
    {
        view_folds_none(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-above") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-below"))
    {
        *reserved =
            EMBED_CALL(view_cursors_add, ViewCtx, .view = args->view,
                       .forward = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cursor-below"),
                       .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "next-occurrence"))
    {
        *reserved = EMBED_CALL(view_occurrence_next, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "all-occurrences"))
    {
        *reserved = EMBED_CALL(view_occurrences_all, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "find") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "next-match") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "previous-match") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-one") ||
             EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "replace-all"))
    {
        *reserved = view_find_run(args);
    }
    else
    {
        return EMBED_CALL(view_edit_run, ViewCtx, .view = args->view, .name = args->name, .reserved = reserved,
                          .err_msg = args->err_msg) ||
               EMBED_CALL(view_line_run, ViewCtx, .view = args->view, .name = args->name, .reserved = reserved,
                          .err_msg = args->err_msg);
    }
    return 1;
}

// Tab or Shift+Tab taken where it indents lines: Shift+Tab, or Tab over a choice of more than one line. Returns 1 with
// whether the view took it into `reserved`, or 0 where the key is none of them
EMBED_INLINE int view_line_key(const ViewCtx *args)
{
    int *reserved = args->reserved;
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Tab"))
    {
        Position from;
        Position to;
        EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
        if (args->shift || (from.line != to.line))
        {
            *reserved = EMBED_CALL(view_lines_indent, ViewCtx, .view = args->view, .deeper = !args->shift,
                                   .err_msg = args->err_msg);
            return 1;
        }
    }
    return 0;
}

EMBED_INLINE int view_line_run(const ViewCtx *args)
{
    int *reserved = args->reserved;
    CliView *const view = args->view;
    const int chosen = EMBED_CALL(view_select, ViewCtx, .view_read = view);
    const int indent = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "indent-line");
    const int below = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "insert-line-below");
    const int scroll_up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "scroll-line-up");
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "delete-line"))
    {
        *reserved = view_lines_delete(args);
    }
    else if (indent || EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "outdent-line"))
    {
        *reserved = EMBED_CALL(view_lines_indent, ViewCtx, .view = view, .deeper = indent, .err_msg = args->err_msg);
    }
    else if (below || EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "insert-line-above"))
    {
        *reserved = EMBED_CALL(view_line_insert, ViewCtx, .view = view, .below = below, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "delete-word-start"))
    {
        *reserved = (chosen || (view->cursor.col == 0ULL))
                        ? view_backspace(args)
                        : EMBED_CALL(view_edit, ViewCtx, .view = view,
                                     .from = EMBED_CALL(view_word_leave, ViewCtx, .view = view, .place = view->cursor),
                                     .to = view->cursor, .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE,
                                     .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "delete-word-end"))
    {
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = view->cursor.line);
        *reserved = (chosen || (view->cursor.col >= length))
                        ? view_delete(args)
                        : EMBED_CALL(view_edit, ViewCtx, .view = view, .from = view->cursor,
                                     .to = EMBED_CALL(view_word_right, ViewCtx, .view = view, .place = view->cursor),
                                     .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE_FORWARD,
                                     .err_msg = args->err_msg);
    }
    else if (scroll_up || EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "scroll-line-down"))
    {
        view->top = scroll_up ? EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL)
                              : EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "fold"))
    {
        (void)EMBED_CALL(view_fold, ViewCtx, .view = view, .line = view->cursor.line, .exact = 0);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "unfold"))
    {
        (void)EMBED_CALL(view_unfolded, ViewCtx, .view = view, .line = view->cursor.line);
    }
    else
    {
        return 0;
    }
    return 1;
}

// The cursor moved a unit, or with `mod` a word, left, or where `forward` right. Where `shift` is not down, a selection
// collapses to its end that way. Where it is down, the selection grows
EMBED_INLINE void view_key_across(const ViewCtx *args)
{
    CliView *const view = args->view;
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    Position place;
    if (args->mod)
    {
        place = args->forward ? EMBED_CALL(view_word_right, ViewCtx, .view = view, .place = view->cursor)
                              : EMBED_CALL(view_word_leave, ViewCtx, .view = view, .place = view->cursor);
    }
    else if (!args->shift && EMBED_CALL(view_select, ViewCtx, .view_read = view))
    {
        place = args->forward ? to : from;
    }
    else
    {
        place = args->forward ? EMBED_CALL(view_right, ViewCtx, .view = view, .place = view->cursor)
                              : EMBED_CALL(view_leave, ViewCtx, .view = view, .place = view->cursor);
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor moved to the line's first character, or its start where it is there, or with `mod` to the text's start
EMBED_INLINE void view_key_home(const ViewCtx *args)
{
    CliView *const view = args->view;
    Position place = {0ULL, 0ULL};
    if (!args->mod)
    {
        const unsigned long long first =
            EMBED_CALL(view_first_character, ViewCtx, .view = view, .line = view->cursor.line);
        place = (Position){view->cursor.line, (view->cursor.col == first) ? 0ULL : first};
    }
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor moved to its line's end, or with `mod` to the text's end
EMBED_INLINE void view_key_end(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long line =
        args->mod ? EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = last) : view->cursor.line;
    const Position place = {line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
    EMBED_CALL(view_move, ViewCtx, .view = view, .place = place, .extend = args->shift, .saved = 0);
}

// the cursor and the top moved a page up, or where `forward` down. A page is the rows less one: the last row seen
// stays in view
EMBED_INLINE void view_key_page(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int rows = (view->rows > 1u) ? view->rows : 1u;
    const unsigned long long by = rows - 1u;
    EMBED_CALL(view_vertical, ViewCtx, .view = view, .by = args->forward ? (long long)by : -(long long)by,
               .extend = args->shift);
    // a view that wraps its lines counts rows that are not lines, and the follow places its top
    if (!EMBED_CALL(view_wrapping, ViewCtx, .view_read = view))
    {
        view->top = args->forward ? EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = by)
                                  : EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = by);
    }
    EMBED_CALL(view_follow, ViewCtx, .view = view);
}

// a key that moves the cursor taken: an arrow, Home, End or a page key; 1, or 0 where the key is none of them
EMBED_INLINE int view_move_key(const ViewCtx *args)
{
    const char *const name = args->name;
    const int left = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Left");
    const int up = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Up");
    const int page_up = EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageUp");
    if (left || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Right"))
    {
        EMBED_CALL(view_key_across, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift,
                   .forward = !left);
    }
    else if (up || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Down"))
    {
        EMBED_CALL(view_vertical, ViewCtx, .view = args->view, .by = up ? -1LL : 1LL, .extend = args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Home"))
    {
        EMBED_CALL(view_key_home, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "End"))
    {
        EMBED_CALL(view_key_end, ViewCtx, .view = args->view, .mod = args->mod, .shift = args->shift);
    }
    else if (page_up || EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "PageDown"))
    {
        EMBED_CALL(view_key_page, ViewCtx, .view = args->view, .shift = args->shift, .forward = !page_up);
    }
    else
    {
        return 0;
    }
    return 1;
}

// This function puts the clipboard's text in place of the selection, or at the cursor where no selection is. The
// edit's cell takes the text as UTF-8 straight from the clipboard's own memory. It gives 1, or 0 with why given where
// the edit fails.
EMBED_INLINE int view_pasted(const ViewCtx *args)
{
    CliView *const view = args->view;
    unsigned long long count = 0ULL;
    const unsigned short *const units = clipboard_units_open(&(ClipboardUnitsCtx){.count_out = &count});
    if ((units == EMBED_NULL) || (count == 0ULL))
    {
        clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
        return 1;
    }
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and a pair of them at most 4
    const unsigned long long bytes = 3ULL * count;
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = from, .to = to,
                                         .append_bytes = bytes, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
        return 0;
    }
    VerbaLinea put = {made->put, bytes + 1ULL, 0ULL};
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &put, .units = units, .count = count);
    clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
    made->append_length = mmgr_line_finish(&put);
    return EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made, .type = UNDO_ALONE,
                      .err_msg = args->err_msg);
}

// A cut at each cursor of a view that holds more than one. It holds the cursors in order as they were before the cut,
// whether each cuts its line, and the place among them of the next
typedef struct
{
    const CliViewCursor *ordered;
    int lines;
    unsigned int at;
} ViewCutRun;
static ViewCutRun s_view_cut;

// The span that the copy took at the view's cursor taken out: its selection, or its line with its line end. A cursor
// on the line of the cursor before it takes out nothing, as that line went
static int view_cut_one(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned int at = s_view_cut.at;
    s_view_cut.at += 1u;
    if (!view_copied_takes(s_view_cut.ordered, at, s_view_cut.lines))
    {
        return 1;
    }
    Position from;
    Position to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    if (s_view_cut.lines)
    {
        const unsigned long long line = view->cursor.line;
        from = (Position){line, 0ULL};
        to = (line + 1ULL < EMBED_CALL(view_lines, ViewCtx, .view_read = view))
                 ? (Position){line + 1ULL, 0ULL}
                 : (Position){line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
    }
    return EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = to, .text = "", .length = 0ULL,
                      .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
}

// The copy at each cursor, then the span that each copied taken out, as one step
EMBED_INLINE int view_cut_each(const ViewCtx *args)
{
    Position from;
    Position to;
    CliViewCursor *const ordered = EMBED_CALL(view_cursors_ordered, ViewCtx, .view = args->view);
    if ((ordered == EMBED_NULL) ||
        !EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to))
    {
        g_platform_guard->buf_release(ordered, g_views_owner);
        return 1;
    }
    int lines = 1;
    for (unsigned int at = 0u; at <= args->view->others_count; at += 1u)
    {
        lines = lines && !view_copied_takes(ordered, at, 0);
    }
    s_view_cut = (ViewCutRun){ordered, lines, 0u};
    const int cut =
        EMBED_CALL(view_cursors_each, ViewCtx, .view = args->view, .run = view_cut_one, .err_msg = args->err_msg);
    s_view_cut = (ViewCutRun){EMBED_NULL, 0, 0u};
    g_platform_guard->buf_release(ordered, g_views_owner);
    return cut;
}

// A paste at each cursor of a view that holds more than one. It holds the clipboard's text as UTF-8 and its bytes.
// Then come the place where the next line of it starts, and whether each cursor takes a line of it
typedef struct
{
    const char *text;
    unsigned long long length;
    unsigned long long at;
    int spread;
} ViewPasteRun;
static ViewPasteRun s_view_paste;

// The clipboard's text put at the view's cursor in place of its selection: its next line where it spreads, else all
static int view_paste_one(const ViewCtx *args)
{
    const char *piece = s_view_paste.text;
    unsigned long long length = s_view_paste.length;
    if (s_view_paste.spread)
    {
        const unsigned long long start =
            (s_view_paste.at < s_view_paste.length) ? s_view_paste.at : s_view_paste.length;
        const char *const line_end = memor.chr(&(MemoriaCfg){
            .src = s_view_paste.text + start, .val = '\n', .bytes = (embed_word)(s_view_paste.length - start)});
        // the line end is inside the text, after its start
        const unsigned long long end =
            (line_end != EMBED_NULL) ? (unsigned long long)(line_end - s_view_paste.text) : s_view_paste.length;
        s_view_paste.at = end + 1ULL;
        piece = s_view_paste.text + start;
        length = end - start;
        length -= ((length != 0ULL) && (piece[length - 1ULL] == '\r')) ? 1ULL : 0ULL;
    }
    return EMBED_CALL(view_type, ViewCtx, .view = args->view, .text = piece, .length = length, .type = UNDO_ALONE,
                      .err_msg = args->err_msg);
}

// The clipboard's text put at each cursor as one step, as VS Code spreads it. A line end at the end of the text does
// not count. Where the lines are as many as the cursors, each cursor takes one line in the order of the text. Else each
// takes it all
EMBED_INLINE int view_pasted_each(const ViewCtx *args)
{
    unsigned long long count = 0ULL;
    const unsigned short *const units = clipboard_units_open(&(ClipboardUnitsCtx){.count_out = &count});
    if ((units == EMBED_NULL) || (count == 0ULL))
    {
        clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
        return 1;
    }
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and a pair of them at most 4
    const unsigned long long bytes = 3ULL * count;
    char *const text = g_platform_guard->temporary_buf_alloc(bytes + 1ULL, g_views_owner);
    if (text == EMBED_NULL)
    {
        clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
        mmgr_line_put(args->err_msg, command_line_message("pages-edit.not-enough-memory-edit"));
        return 0;
    }
    VerbaLinea put = {text, bytes + 1ULL, 0ULL};
    EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &put, .units = units, .count = count);
    clipboard_units_close(&(ClipboardUnitsCtx){.count = 0ULL});
    const unsigned long long length = mmgr_line_finish(&put);
    unsigned long long used = length;
    used -= ((used != 0ULL) && (text[used - 1ULL] == '\n')) ? 1ULL : 0ULL;
    used -= ((used != 0ULL) && (text[used - 1ULL] == '\r')) ? 1ULL : 0ULL;
    unsigned long long lines = 1ULL;
    for (unsigned long long at = 0ULL; at < used;)
    {
        const char *const line_end =
            memor.chr(&(MemoriaCfg){.src = text + at, .val = '\n', .bytes = (embed_word)(used - at)});
        if (line_end == EMBED_NULL)
        {
            break;
        }
        lines += 1ULL;
        // the line end is inside the text, after `at`
        at = (unsigned long long)(line_end - text) + 1ULL;
    }
    const int spread = lines == (unsigned long long)args->view->others_count + 1ULL;
    s_view_paste = (ViewPasteRun){text, spread ? used : length, 0ULL, spread};
    const int pasted =
        EMBED_CALL(view_cursors_each, ViewCtx, .view = args->view, .run = view_paste_one, .err_msg = args->err_msg);
    s_view_paste = (ViewPasteRun){EMBED_NULL, 0ULL, 0ULL, 0};
    g_platform_guard->buf_release(text, g_views_owner);
    return pasted;
}

EMBED_INLINE int view_edit_run(const ViewCtx *args)
{
    int *reserved = args->reserved;
    Position from;
    Position to;
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "undo"))
    {
        *reserved = view_undone(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "redo"))
    {
        *reserved = view_redone(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "select-all"))
    {
        const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
        const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
        args->view->anchor = (Position){0ULL, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (Position){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .extend = 1, .saved = 0);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "copy"))
    {
        (void)EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cut") &&
             (args->view->others_count != 0u))
    {
        *reserved = EMBED_CALL(view_cut_each, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "cut"))
    {
        *reserved = !EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to) ||
                    EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = "",
                               .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "paste"))
    {
        *reserved = (args->view->others_count != 0u)
                        ? EMBED_CALL(view_pasted_each, ViewCtx, .view = args->view, .err_msg = args->err_msg)
                        : EMBED_CALL(view_pasted, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    else
    {
        return 0;
    }
    return 1;
}

// A key taken: 1, or 0 with why given where an edit it makes fails. The view takes a key it has no use for, and does
// nothing with it
EMBED_INLINE int view_on_key(const ViewCtx *args)
{
    // Vim's keys get the first ask, while find's bar does not have the keys. Vim reaches the table under this key, and
    // the copy goes back to the table before it and reads again after it
    if (!(args->view->find_open && args->view->find_focus))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)args->view->place * EMBED_SIZEOF(CliView),
                                .src = args->view,
                                .bytes = EMBED_SIZEOF(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.key, CliVimCfg, .key = args->view->key, .name = args->supplied,
                                     .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)args->view->place * EMBED_SIZEOF(CliView),
                                .dst = args->view,
                                .bytes = EMBED_SIZEOF(CliView)});
        args->view->place = args->view->place;
        if (taken)
        {
            return 1;
        }
    }
    int mod = 0;
    int shift = 0;
    int alt = 0;
    const char *const name = EMBED_CALL(view_key_read, ViewCtx, .name = args->supplied, .mod_pointer = &mod,
                                        .shift_pointer = &shift, .alt_pointer = &alt);
    if (EMBED_CALL(view_find_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift, .alt = alt,
                   .err_msg = args->err_msg))
    {
        return 1;
    }
    int reserved = 1;
    if (EMBED_CALL(view_command_run, ViewCtx, .view = args->view, .name = name, .reserved = &reserved,
                   .err_msg = args->err_msg) ||
        EMBED_CALL(view_line_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift, .alt = alt,
                   .reserved = &reserved, .err_msg = args->err_msg))
    {
        return reserved;
    }
    if (EMBED_CALL(view_move_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift))
    {
        return 1;
    }
    if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Backspace"))
    {
        return view_backspace(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Delete"))
    {
        return view_delete(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Enter"))
    {
        return view_newline(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Tab"))
    {
        return view_on_tab(args);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Escape"))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->view->cursor, .extend = 0, .saved = 0);
    }
    return 1;
}

// The place under the row `row` and the cell `column` of the input, where the view wraps its lines. The rows count from
// the top's first row, a row for each part of a line. A press past a row's end that its line goes on past is at the
// row's last unit
EMBED_INLINE Position view_point_wrapped(const ViewCtx *args)
{
    CliView *const view = args->view;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    unsigned long long line = view->top;
    unsigned long long row = args->input->row;
    unsigned int count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
    while (row >= count)
    {
        const unsigned long long next = EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = line, .count = 1ULL);
        if (next <= line)
        {
            row = count - 1u;
            break;
        }
        row -= count;
        line = next;
        count = EMBED_CALL(view_wrap, ViewCtx, .view = view, .line = line, .wrap_out = wrapped);
    }
    // the row is below the count of the line's rows here
    const ViewWrapRow *const one = &wrapped[row];
    unsigned long long col = EMBED_CALL(view_col_at, ViewCtx, .view = view, .line = line, .cell = args->input->column);
    col = (col < one->from) ? one->from : col;
    if ((row + 1ULL < count) && (col >= one->to))
    {
        col = (one->to > one->from) ? one->to - 1ULL : one->from;
    }
    return (Position){line, col};
}

// The pointer taken. A press puts the cursor at its cell, a second press takes the word, and a third the line. A drag
// grows the selection. A press in the gutter opens the fold closed on the line of its row. Where the text folds at that
// line, the press closes that fold
EMBED_INLINE void view_point(const ViewCtx *args)
{
    const unsigned long long down =
        EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->view->top, .count = args->input->row);
    const Position place = EMBED_CALL(view_wrapping, ViewCtx, .view_read = args->view)
                               ? EMBED_CALL(view_point_wrapped, ViewCtx, .view = args->view, .input = args->input)
                               : (Position){down, EMBED_CALL(view_col_at, ViewCtx, .view = args->view, .line = down,
                                                             .cell = args->input->column)};
    const unsigned long long line = place.line;
    if (args->input->pointer == VIEW_POINTER_UP)
    {
        return;
    }
    if (args->input->gutter)
    {
        if ((args->input->pointer == VIEW_POINTER_DOWN) &&
            !EMBED_CALL(view_unfolded, ViewCtx, .view = args->view, .line = line))
        {
            (void)EMBED_CALL(view_fold, ViewCtx, .view = args->view, .line = line, .exact = 1);
        }
        return;
    }
    if (args->input->pointer == VIEW_POINTER_MOVED)
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = 1, .saved = 0);
        return;
    }
    if (args->input->alt)
    {
        (void)EMBED_CALL(view_cursor_pointed, ViewCtx, .view = args->view, .place = place);
        return;
    }
    if (args->input->clicks >= 3u)
    {
        const unsigned long long below =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = line, .count = 1ULL);
        args->view->anchor = (Position){line, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (below > line)
                                ? (Position){below, 0ULL}
                                : (Position){line, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = line)},
                   .extend = 1, .saved = 0);
        return;
    }
    if (args->input->clicks == 2u)
    {
        const Position start =
            EMBED_CALL(view_word_leave, ViewCtx, .view = args->view,
                       .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = place));
        args->view->anchor = (start.line == line) ? start : place;
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = args->view->anchor),
                   .extend = 1, .saved = 0);
        return;
    }
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = args->input->shift, .saved = 0);
    // a press past the line's end puts the cursor in the cells past it, where it may go past the ends
    EMBED_CALL(view_past_set, ViewCtx, .view = args->view, .cell = args->input->column);
    if (args->view->past != 0ULL)
    {
        args->view->goal = args->input->column;
        args->view->goal_saved = 1;
    }
}

// Text the input gives, taken. It goes into find's query where find has the focus, a byte a unit at max. Else it goes
// into the text at the cursor. One character goes as a character typed, and a space or more as an edit of its own type.
// Returns 1, or 0 with why given where the edit fails
EMBED_INLINE int view_input_text(const ViewCtx *args)
{
    CliView *const view = args->view;
    const ViewInput *const input = args->input;
    // Vim's keys get the first ask, while find's bar does not have the keys. Vim reaches the table under this key, and
    // the copy goes back to the table before it and reads again after it
    if (!(view->find_open && view->find_focus))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.text, CliVimCfg, .key = view->key, .text = input->text,
                                     .length = input->length, .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .dst = view,
                                .bytes = EMBED_SIZEOF(CliView)});
        view->place = view->place;
        if (taken)
        {
            return 1;
        }
    }
    const int one = (input->length != 0ULL) && (EMBED_CALL(text_size_byte.characters, TextSizeByteCfg,
                                                           .text = input->text, .size = input->length) == 1ULL);
    const int blank =
        (input->length != 0ULL) && ((input->text[0] == ' ') || (input->text[0] == '\t') || (input->text[0] == '\n'));
    unsigned int type = UNDO_ALONE;
    if (one)
    {
        type = blank ? CLI_VIEW_TYPE_SPACE : CLI_VIEW_TYPE_TYPE;
    }
    unsigned long long consumed = 0ULL;
    const unsigned int character = one ? EMBED_CALL(platform_text_at.character, TextAtCfg, .text = input->text,
                                                    .size = input->length, .at = 0ULL, .length = &consumed)
                                       : 0u;
    if (view->find_open && view->find_focus)
    {
        unsigned short *const units =
            g_platform_guard->temporary_buf_alloc((input->length + 1ULL) * EMBED_SIZEOF(*units), g_views_owner);
        if (units != EMBED_NULL)
        {
            EMBED_CALL(view_query_append, ViewCtx, .view = view, .units_read = units,
                       .count = EMBED_CALL(view_units_get, ViewCtx, .text = input->text, .size = input->length,
                                           .units = units, .capacity = input->length + 1ULL),
                       .replace = view->find_focus == VIEW_FIND_REPLACE);
            g_platform_guard->buf_release(units, g_views_owner);
        }
        return 1;
    }
    // A cursor past its line's end fills the cells up to it with spaces first, and the text goes after them. The spaces
    // join the typing's step. A line break goes from the line's end with no spaces
    if ((view->past != 0ULL) && (input->length != 0ULL) && (input->text[0] != '\n'))
    {
        char spaces[CLI_VIEW_PAST_MAX];
        const unsigned long long count = view->past;
        memor.set(&(MemoriaCfg){.dst = spaces, .val = ' ', .bytes = count});
        if (!EMBED_CALL(view_edit, ViewCtx, .view = view, .from = view->cursor, .to = view->cursor, .text = spaces,
                        .length = count, .type = CLI_VIEW_TYPE_TYPE, .err_msg = args->err_msg))
        {
            return 0;
        }
    }
    view->past = 0ULL;
    if (one && !blank && (character < 0x10000u))
    {
        return EMBED_CALL(view_character_type, ViewCtx, .view = view, .text = input->text, .length = input->length,
                          .character = character, .type = type, .err_msg = args->err_msg);
    }
    return EMBED_CALL(view_type, ViewCtx, .view = view, .text = input->text, .length = input->length, .type = type,
                      .err_msg = args->err_msg);
}

// The view's top put at the line `line`, no further down than the text's last line. A line a closed fold hides goes
// past the fold the way the view scrolls
EMBED_INLINE void view_top_put(const ViewCtx *args)
{
    CliView *const view = args->view;
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    const unsigned long long top = (args->line > last) ? last : args->line;
    view->top = (top > view->top) ? EMBED_CALL(view_displayed_down, ViewCtx, .view_read = view, .line = top)
                                  : EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = top);
}

// A key that moves the cursor among the cells past its line's end. The view takes it where the cursor may go past the
// ends and no selection is. Right at the line's end goes a cell past it. Left or Backspace past the end comes a cell
// back. The goal of a move up or down is the cell that the cursor stands at. Returns 1 where the key moved the cursor,
// else 0
EMBED_INLINE int view_past_key(const ViewCtx *args)
{
    CliView *const view = args->view;
    if (!s_view_past_ends || view->paged || (view->find_open && view->find_focus) ||
        EMBED_CALL(view_select, ViewCtx, .view_read = view))
    {
        return 0;
    }
    const int right = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right");
    const int back = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left") ||
                     EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace");
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = view->cursor.line);
    if (right && (view->cursor.col == length) && (view->past < CLI_VIEW_PAST_MAX))
    {
        view->past += 1ULL;
    }
    else if (back && (view->past != 0ULL))
    {
        view->past -= 1ULL;
    }
    else
    {
        return 0;
    }
    view->goal =
        EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = view->cursor.line, .col = length) + view->past;
    view->goal_saved = 1;
    return 1;
}

// The key or the text of the input `input` taken at the view's cursor, as one cursor of a view that holds more
static int view_input_one(const ViewCtx *args)
{
    if (args->input->type == VIEW_TEXT)
    {
        return EMBED_CALL(view_input_text, ViewCtx, .view = args->view, .input = args->input, .err_msg = args->err_msg);
    }
    return EMBED_CALL(view_on_key, ViewCtx, .view = args->view, .supplied = args->input->name,
                      .err_msg = args->err_msg);
}

// The input taken by the view `view`, a copy of the record, which the caller writes back. Returns 1 where the view
// keeps the input for itself, 0 where it does not or an edit failed with why into `err_msg`
static int view_input_taken(const ViewCtx *args)
{
    CliView *const view = args->view;
    int reserved = 1;
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    // A press in the text without Alt, or a place put, leaves the view's own cursor alone. Escape lets the cursors
    // beside it go, and does no more. Text and the keys of one cursor run at each cursor
    const int pressed = (args->input->type == VIEW_POINTER) && (args->input->pointer == VIEW_POINTER_DOWN) &&
                        !args->input->gutter && !args->input->alt;
    if (pressed || (args->input->type == VIEW_POSITION))
    {
        EMBED_CALL(view_cursors_none, ViewCtx, .view = view);
    }
    const int several = view->others_count != 0u;
    const int each = several && EMBED_CALL(view_input_each, ViewCtx, .view_read = view, .input = args->input);
    switch (args->input->type)
    {
    case EDITOR_VIEW_KEY: {
        if (several && !(view->find_open && view->find_focus) &&
            EMBED_CALL(view_by_name, ViewCtx, .name = args->input->name, .required = "Escape"))
        {
            EMBED_CALL(view_cursors_none, ViewCtx, .view = view);
            break;
        }
        if (each)
        {
            reserved = EMBED_CALL(view_cursors_each, ViewCtx, .view = view, .input = args->input, .run = view_input_one,
                                  .err_msg = args->err_msg);
            break;
        }
        if (EMBED_CALL(view_past_key, ViewCtx, .view = view, .name = args->input->name))
        {
            break;
        }
        reserved =
            EMBED_CALL(view_on_key, ViewCtx, .view = view, .supplied = args->input->name, .err_msg = args->err_msg);
        break;
    }
    case VIEW_TEXT: {
        reserved =
            each ? EMBED_CALL(view_cursors_each, ViewCtx, .view = view, .input = args->input, .run = view_input_one,
                              .err_msg = args->err_msg)
                 : EMBED_CALL(view_input_text, ViewCtx, .view = view, .input = args->input, .err_msg = args->err_msg);
        break;
    }
    case VIEW_POINTER: {
        EMBED_CALL(view_point, ViewCtx, .view = view, .input = args->input);
        break;
    }
    case VIEW_SCROLL: {
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = args->input->top);
        break;
    }
    case VIEW_SLIDE: {
        // The first cell column goes no further than the widest line's last columns fill the view. A view that wraps
        // its lines does not slide
        const unsigned long long max =
            ((view->widest > view->columns) && !EMBED_CALL(view_wrapping, ViewCtx, .view_read = view))
                ? view->widest - view->columns
                : 0ULL;
        view->left = (args->input->column < max) ? args->input->column : max;
        break;
    }
    case VIEW_WHEEL: {
        // A wheel's rows are far inside what a long long represents. Up past the first line, the top stays at it. Down
        // past the line that bounds it, the top stays at that line
        const long long rows = args->input->wheel_rows;
        const unsigned long long up = (rows < 0LL) ? (unsigned long long)(-rows) : 0ULL;
        const unsigned long long down = (rows > 0LL) ? (unsigned long long)rows : 0ULL;
        const unsigned long long line = (view->top > up) ? (view->top - up + down) : down;
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = (line < args->input->top) ? line : args->input->top);
        break;
    }
    case VIEW_SIZE: {
        // A size changed keeps the top line where it is, and the view does not go to the cursor. Thus a part that comes
        // on display or goes away beside the editor leaves the text under the pointer
        view->rows = args->input->rows;
        view->columns = args->input->columns;
        view->top = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = view->top);
        break;
    }
    case VIEW_COMPLETE: {
        // the completion's text written over the units before the cursor it replaces, no more than are before it
        const unsigned long long back =
            (args->input->column < view->cursor.col) ? args->input->column : view->cursor.col;
        const Position from = {view->cursor.line, view->cursor.col - back};
        reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = view->cursor, .text = args->input->text,
                       .length = args->input->length, .type = UNDO_ALONE, .err_msg = args->err_msg);
        break;
    }
    case VIEW_REPLACE: {
        // The text written over the span as one step of its own, as a rename writes a name. A later write of a drag
        // joins the step that the first write of its drag began
        const unsigned int drag = args->input->drag;
        const unsigned int type = (drag == VIEW_DRAG_MOVED)   ? UNDO_DRAGGED
                                  : (drag == VIEW_DRAG_BEGUN) ? UNDO_DRAG
                                                              : UNDO_ALONE;
        reserved = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = args->input->from, .to = args->input->to,
                              .text = args->input->text, .length = args->input->length, .type = type,
                              .err_msg = args->err_msg);
        if (reserved && (s_view_replaces_watcher != EMBED_NULL) && (s_view_replaces_watcher->replaced != EMBED_NULL))
        {
            s_view_replaces_watcher->replaced(view->key, args->input);
        }
        break;
    }
    case VIEW_CURSOR: {
        // the cursor's number is far inside what an unsigned int counts where it is a cursor's at all
        reserved = (args->input->row <= (unsigned long long)VIEW_CURSORS) &&
                   EMBED_CALL(view_cursor_placed, ViewCtx, .view = view, .at_u32 = (unsigned int)args->input->row,
                              .anchor = args->input->from, .cursor = args->input->to);
        break;
    }
    case VIEW_COLUMN: {
        // the column's width set, 0 to give it back to its fields; the view takes the set widths cell once, every
        // width 0
        unsigned long long width = (unsigned long long)args->input->columns;
        const int taken = view->column_set != EMBED_NULL;
        if ((view->table != 0u) && (args->input->column < CLI_VIEW_TABLE_COLUMNS) &&
            view_cell_taken(&view->column_set, (unsigned long long)CLI_VIEW_TABLE_COLUMNS * EMBED_SIZEOF(width)))
        {
            const unsigned long long none = 0ULL;
            for (unsigned int at = 0u; !taken && (at < CLI_VIEW_TABLE_COLUMNS); at += 1u)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = view->column_set,
                                                                              .offset = at * EMBED_SIZEOF(none),
                                                                              .src = &none,
                                                                              .bytes = EMBED_SIZEOF(none)});
            }
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = view->column_set,
                                    .offset = args->input->column * EMBED_SIZEOF(width),
                                    .src = &width,
                                    .bytes = EMBED_SIZEOF(width)});
        }
        break;
    }
    case VIEW_POSITION: {
        // The cursor put at the line `row` and the unit `column`, each cut to the text, and the top goes with it. A
        // place with `shift` keeps the anchor where it is, and the selection runs from it to the cursor
        const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
        const unsigned long long last = (lines > 0ULL) ? lines - 1ULL : 0ULL;
        const unsigned long long line = (args->input->row < lines) ? args->input->row : last;
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
        EMBED_CALL(view_move, ViewCtx, .view = view,
                   .place = (Position){line, (args->input->column < length) ? args->input->column : length},
                   .extend = args->input->shift, .saved = 0);
        break;
    }
    default: {
        break;
    }
    }
    // A cursor past its line's end keeps its goal saved. A move or an edit lets the goal go, and the cursor comes back
    // into the text with it
    if (!view->goal_saved)
    {
        view->past = 0ULL;
    }
    // the view's own cursor, moved at it alone, made one with the cursors beside it that it now overlaps
    if (several && !each)
    {
        EMBED_CALL(view_cursors_merged, ViewCtx, .view = view);
    }
    // a paged text's pages learn where the view is, and cache the lines about it
    if (view->paged)
    {
        const unsigned long long rows = (view->rows != 0u) ? view->rows : 1ULL;
        const CliPagesView positioned_view = {view->top,        rows, view->columns, 0ULL, 0ULL, view->top,
                                              view->top + rows, 0ULL, 0ULL};
        CliPagesPositioned positioned;
        (void)EMBED_CALL(cli_pages_view.view, CliPagesViewCfg, .key = view->key, .view = &positioned_view,
                         .positioned = &positioned);
    }
    return reserved;
}

// The bracket pairs that the view reads, and the frame that the view builds of its rows. Also the
// view's map of changes, and its input.

// The number of the last pair request lined up. A worker skips a request with a smaller number
static embed_atomic_u32 s_pair_asked;
// The answers on their way from the workers to the view thread: a ticket ring of movable cells, each an answer. The
// workers take tickets and push, and the view thread pops in order. Then its turnstiles, and its entries, the pairs'
// part of the rings block
static EmbedTurnstiles s_pair_turnstiles;
static EmbedTicketRing s_pair_ring;
static embed_atomic_u32 s_pair_ticket;
// On the view thread only: the next ticket popped, whether the ring is ready, the last answer taken, and the request it
// waits on
static embed_u32 s_pair_taken;
// the wake a worker sleeps on while every entry of the ring is in flight, raised as the view thread releases one
static Wake s_pair_room = WAKE_INIT;
static int s_pair_ring_positioned;
static ViewPairRead s_pair_answer;
static ViewPairRead s_pair_request;

// A worker reads the pair a request asks for. It skips a request that a later one replaces. The answer goes into a
// movable cell of its own. The worker pushes the cell's entry on the answers' ring under a ticket of its own. A cell
// the ring has no entry for goes back. The view thread wakes as when the walk colors lines
static void view_pair_job(const ServersJobCfg *args)
{
    if (args->size < EMBED_SIZEOF(ViewPairRead))
    {
        return;
    }
    ViewPairRead *const read = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(ViewPairRead), g_views_owner);
    if (read == EMBED_NULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = read, .src = args->job, .bytes = EMBED_SIZEOF(*read)});
    if (read->asked != EMBED_ATOMIC_LOAD(&s_pair_asked))
    {
        g_platform_guard->buf_release(read, g_views_owner);
        return;
    }
    EMBED_CALL(view_pair_read, ViewCtx, .read = read);
    // the answer written to a movable cell of its own, whose entry the view thread takes
    const CarcerMovableEntry *const landed = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(*read), g_views_owner);
    if (landed != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = read, .bytes = EMBED_SIZEOF(*read)});
    }
    g_platform_guard->buf_release(read, g_views_owner);
    if (landed == EMBED_NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_pair_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    embed_word seen = 0u;
    // The entry comes free once the view thread takes and releases the answer a lap before it. This worker sleeps on
    // the room's wake until then, and the view thread's pops stay in the order of the tickets
    for (;;)
    {
        const unsigned int room = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_pair_room);
        if (ticket_order_room(&s_pair_ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_pair_turnstiles, address,
                       &s_pair_ring, stamp, &seen))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_pair_room, .seen = room);
    }
    // Explicit cast carries the entry, read only, as the ring's job
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_pair_turnstiles, address, &s_pair_ring,
                     stamp, (void *)(embed_word)landed, &seen);
    cli_document_colored_wake();
}

// On the view thread: every answer pushed, popped in the order of its ticket, and the newest ask kept as the answer.
// Each cell goes back, and its entry comes free
static void view_pair_answers_taken(void)
{
    if (!s_pair_ring_positioned)
    {
        EMBED_CALL(
            embed_ticket_ring_begin, EmbedTicketRingBeginCfg, &s_pair_ring,
            (EmbedTicketRingSlot *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_VIEW_PAIRS),
            VIEW_PAIR_SHIFT);
        s_pair_ring_positioned = 1;
    }
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_pair_ring;
    embed_word stamp = 0u;
    while (ticket_order_pushed(&s_pair_ring, s_pair_taken, &stamp))
    {
        void *job = EMBED_NULL;
        embed_u64 seen = 0u;
        if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_pair_turnstiles, address,
                        &s_pair_ring, stamp, &job, &seen))
        {
            break;
        }
        const CarcerMovableEntry *const landed = job;
        ViewPairRead answer;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &answer, .bytes = EMBED_SIZEOF(answer)});
        (void)g_platform_guard->movable_buf_release(landed, g_views_owner);
        if (answer.asked >= s_pair_answer.asked)
        {
            s_pair_answer = answer;
        }
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_pair_turnstiles,
                         &s_pair_ring, stamp, &seen);
        s_pair_taken += 1u;
        // a worker asleep for the entry's room wakes to it
        EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_pair_room);
    }
}

// The bracket pair at the cursor, into `pair`. The view keeps the last answer. It asks again only where the cursor,
// the text's serial or the count of the text's states moved since then. The view thread lines the read up
// for a worker and goes on with no pair displayed. The worker's answer shows in the frame the view thread takes next
EMBED_INLINE int view_pair_retained(const ViewCtx *args)
{
    CliView *const view = args->view;
    DocumentMarks marks;
    (void)document_marks(view->key, &marks);
    const unsigned long long serial = marks.serial;
    const unsigned int states = marks.states;
    const int same = view->pair_known && (view->pair_serial == serial) && (view->pair_states == states) &&
                     (view->pair_cursor.line == view->cursor.line) && (view->pair_cursor.col == view->cursor.col);
    if (!same)
    {
        ViewPairRead wanted;
        EMBED_CALL(view_pair_request, ViewCtx, .view_read = view, .serial = serial, .states = states, .read = &wanted);
        view_pair_answers_taken();
        view->pair_found = 0;
        if (EMBED_CALL(view_pair_same, ViewCtx, .pair_one = &s_pair_answer, .pair_other = &wanted))
        {
            view->pair_found = s_pair_answer.found;
            view->pair[0] = s_pair_answer.pair[0];
            view->pair[1] = s_pair_answer.pair[1];
            view->pair_known = 1;
            view->pair_serial = serial;
            view->pair_states = states;
            view->pair_cursor = view->cursor;
        }
        else if (!EMBED_CALL(view_pair_same, ViewCtx, .pair_one = &s_pair_request, .pair_other = &wanted))
        {
            // the add returns the count before it, and this request takes the count after it
            wanted.asked = (unsigned int)EMBED_ATOMIC_ADD_32(&s_pair_asked, 1u) + 1u;
            if (EMBED_CALL(servers_run_internal.later, ServersRunCtx, .run = view_pair_job, .job = &wanted,
                           .size = EMBED_SIZEOF(wanted)))
            {
                s_pair_request = wanted;
            }
        }
    }
    args->pair[0] = view->pair[0];
    args->pair[1] = view->pair[1];
    return view->pair_found;
}

// The frame's rows from the line `line` filled into `rows_out`: each line on display from it, past a closed fold's
// lines. Where the view wraps its lines, each line is a row for each part of it. There are `count` rows at max, and
// none past the text's `max` lines
EMBED_INLINE void view_rows_fill(const ViewCtx *args)
{
    CliViewRows *const displayed = args->rows_out;
    ViewWrapRow wrapped[CLI_VIEW_WRAP_ROWS];
    for (unsigned long long line = args->line; (displayed->count < args->count) && (line < args->max);)
    {
        const unsigned int parts = (displayed->from != EMBED_NULL) ? EMBED_CALL(view_wrap, ViewCtx, .view = args->view,
                                                                                .line = line, .wrap_out = wrapped)
                                                                   : 1u;
        for (unsigned int part = 0u; (part < parts) && (displayed->count < args->count); part += 1u)
        {
            if (displayed->from != EMBED_NULL)
            {
                displayed->from[displayed->count] = wrapped[part].from;
                displayed->skip[displayed->count] = wrapped[part].skip;
                displayed->to[displayed->count] = wrapped[part].to;
            }
            displayed->number[displayed->count] = line;
            displayed->count += 1ULL;
        }
        const unsigned long long next =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view_read, .line = line, .count = 1ULL);
        if (next <= line)
        {
            break;
        }
        line = next;
    }
}

// The folds that open on the frame's rows put in it, each with whether the view has it closed. Where it shows the line
// it closes on, that line's text goes after the bytes `out` holds. It has no blanks at either end, and the rest stops
// at `width` units
EMBED_INLINE void view_frame_folds(const ViewCtx *args)
{
    CliView *const view = args->view;
    ViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    for (unsigned long long at = 0ULL; at < args->folds->count; at += 1ULL)
    {
        const CliViewFoldSeen *const one_fold = &args->folds->seen[at];
        int closed = 0;
        for (unsigned int each = 0u; each < view->folds; each += 1u)
        {
            CliViewFold each_fold = {0ULL, 0ULL};
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = view->fold,
                                    .offset = (unsigned long long)each * EMBED_SIZEOF(each_fold),
                                    .dst = &each_fold,
                                    .bytes = EMBED_SIZEOF(each_fold)});
            closed = closed || (each_fold.first == one_fold->first);
        }
        frame->fold[at] = (ViewFrameFold){
            one_fold->first, one_fold->last, one_fold->displayed, closed, bytes->at - frame->closers, 0ULL};
        if (!one_fold->displayed)
        {
            continue;
        }
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = one_fold->last);
        unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = view);
        if (units == EMBED_NULL)
        {
            continue;
        }
        unsigned long long start = 0ULL;
        unsigned long long end = length;
        while ((start < end) && EMBED_CALL(view_blank_unit, ViewCtx, .unit = units[start]))
        {
            start += 1ULL;
        }
        while ((end > start) && EMBED_CALL(view_blank_unit, ViewCtx, .unit = units[end - 1ULL]))
        {
            end -= 1ULL;
        }
        const unsigned long long displayed = ((end - start) < args->width) ? (end - start) : args->width;
        const unsigned long long began = bytes->at;
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = bytes, .units = units + start,
                   .count = displayed);
        g_platform_guard->buf_release(units, g_views_owner);
        frame->fold[at].closer_length = bytes->at - began;
    }
}

// whether the line's text is its brace alone, blanks either side left off
EMBED_INLINE int view_brace_line(const ViewCtx *args)
{
    const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->line);
    unsigned int braces = 0u;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        unsigned short unit = 0u;
        if (at < args->view->line_length)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->view->line_units,
                                                                         .offset = at * EMBED_SIZEOF(unit),
                                                                         .dst = &unit,
                                                                         .bytes = EMBED_SIZEOF(unit)});
        }
        if (unit == '{')
        {
            braces += 1u;
        }
        else if (!EMBED_CALL(view_blank_unit, ViewCtx, .unit = unit))
        {
            return 0;
        }
    }
    return braces == 1u;
}

// The sticky rows' lines into `sticky`, VIEW_STICKY_MAX at max. They are the head lines of the regions the first
// row under the sticky rows is inside, outermost first. A region that opens on a line of its brace alone takes the line
// before it as its head. The rows pinned hide as many rows, and the first row under them moves down as the search
// finds them, until the count rests. A paged text carries none. Returns how many
EMBED_INLINE unsigned int view_stickies(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    unsigned int count = 0u;
    if (args->view->paged || !s_view_sticky)
    {
        return 0u;
    }
    for (unsigned int pass = 0u; pass < VIEW_STICKY_MAX; pass += 1u)
    {
        if (count >= displayed->count)
        {
            break;
        }
        const unsigned long long under = displayed->number[count];
        unsigned int opener[VIEW_STICKY_MAX];
        // a line number the window shows is far inside what an unsigned int holds
        const unsigned int opened =
            EMBED_CALL(document_key_line.openers, DocumentKeyLineCfg, .key = args->view->key,
                       .line = (unsigned int)under, .opener = opener, .max_u32 = VIEW_STICKY_MAX);
        unsigned int found = 0u;
        for (unsigned int at = 0u; at < opened; at += 1u)
        {
            unsigned long long head = opener[at];
            if ((head != 0ULL) && EMBED_CALL(view_brace_line, ViewCtx, .view = args->view, .line = head))
            {
                head -= 1ULL;
            }
            // a head the rows on display already hold, or one in the list already, gets no pin
            if ((head >= under) || ((found != 0u) && (args->sticky[found - 1u] == head)))
            {
                continue;
            }
            args->sticky[found] = head;
            found += 1u;
        }
        if (found == count)
        {
            break;
        }
        count = found;
    }
    return count;
}

static int cli_view_input_run(const ViewInputCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("view-frame.no-view-open-under"));
        return 0;
    }
    const unsigned int type = args->input->type;
    if (view->sealed &&
        ((type == VIEW_TEXT) || (type == EDITOR_VIEW_KEY) || (type == VIEW_COMPLETE) || (type == VIEW_REPLACE)))
    {
        // a view with no text to edit takes the input and does nothing with it
        return 1;
    }
    const int reserved = EMBED_CALL(view_input_taken, ViewCtx, .view = view, .key = args->key, .input = args->input,
                                    .err_msg = args->err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
    // In the remote mode the far imp applies the same input to its own view of the file
    if (command_line_remote())
    {
        cli_remote_view_input(args->key, args->input);
    }
    return reserved;
}

// One call of editor_view_input as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewInputCfg *args;
    int result;
} CliViewsJobViewInput;

// the job of editor_view_input, run by the thread that holds the claim of the views
static void cli_view_input_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewInput *const call = (CliViewsJobViewInput *)context;
    call->result = cli_view_input_run(call->args);
}

int editor_view_input(const ViewInputCfg *args)
{
    CliViewsJobViewInput call = {args, 0};
    cli_view_run(cli_view_input_job, &call);
    return call.result;
}

// The frame `frame_read` of `bytes` bytes, built in a cell of this call, kept in the movable cell of the view `view`.
// The view reuses its cell where the frame fits, and takes one of the frame's size where it does not. The places of
// the frame's lists go into the view's layout. Returns 1, or 0 where no cell is there to take
EMBED_INLINE int view_frame_cell_written(const ViewCtx *args)
{
    CliView *const view = args->view;
    const ViewFrame *const frame = args->frame_read;
    if ((view->frame == EMBED_NULL) || (view->frame_capacity < args->bytes))
    {
        (void)g_platform_guard->movable_buf_release(view->frame, g_views_owner);
        view->frame = g_platform_guard->movable_buf_alloc(args->bytes, g_views_owner);
        view->frame_capacity = (view->frame != EMBED_NULL) ? args->bytes : 0ULL;
    }
    view->frame_bytes = (view->frame != EMBED_NULL) ? args->bytes : 0ULL;
    if (view->frame == EMBED_NULL)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = view->frame, .offset = 0ULL, .src = frame, .bytes = args->bytes});
    const unsigned char *const base = (const unsigned char *)(const void *)frame;
    view->frame_layout =
        (ViewFrameLayout){(unsigned long long)((const unsigned char *)(const void *)frame->row - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->fold - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->match - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->column_offset - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->find.query - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->find.replace - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->bytes - base),
                          (unsigned long long)((const unsigned char *)(const void *)frame->other - base)};
    return 1;
}

// The frame of the view `view`, a copy of the record, which the caller writes back. The view builds it in a cell of
// this call, and keeps it in its movable cell. Returns the frame's bytes, or 0 where no cell is there to take
EMBED_INLINE unsigned long long view_frame_made(const ViewCtx *args)
{
    CliView *const view = args->view;
    view->seq += 1ULL;
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
    const unsigned long long last_line = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    view->top =
        EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = (view->top < lines) ? view->top : last_line);
    const unsigned long long from = view->top;
    // the rows the view shows whole, and the rows a scroll part of a line down shows past them
    const unsigned long long rows = ((view->rows != 0u) ? view->rows : 1u) + VIEW_ROWS_PAST;
    if (view->find_open)
    {
        EMBED_CALL(view_search, ViewCtx, .view = view);
    }
    // The row numbers and texts that the folds and a paged text's lines read through, and the folds seen, while the
    // frame takes its layout. They lie in a cell of the temporary tier, given back before the frame goes out. There
    // are the rows, and the sticky rows after them.
    // Where the view wraps its lines, each row's start, the cells before it and its end come after those
    const unsigned long long capacity = rows + VIEW_STICKY_MAX;
    const int wrapping = EMBED_CALL(view_wrapping, ViewCtx, .view_read = view);
    const unsigned long long wrap_bytes = wrapping ? capacity * 3ULL * EMBED_SIZEOF(unsigned long long) : 0ULL;
    unsigned long long *const number = g_platform_guard->temporary_buf_alloc(
        (capacity * (EMBED_SIZEOF(unsigned long long) + EMBED_SIZEOF(const char *) + EMBED_SIZEOF(CliViewFoldSeen))) +
            wrap_bytes,
        g_views_owner);
    if (number == EMBED_NULL)
    {
        return 0ULL;
    }
    const char **const text = (const char **)(void *)(number + capacity);
    CliViewFoldSeen *const seen = (CliViewFoldSeen *)(void *)(text + capacity);
    unsigned long long *const wrap_from = wrapping ? (unsigned long long *)(void *)(seen + capacity) : EMBED_NULL;
    CliViewRows displayed = {number,
                             text,
                             0ULL,
                             wrap_from,
                             wrapping ? wrap_from + capacity : EMBED_NULL,
                             wrapping ? wrap_from + (2ULL * capacity) : EMBED_NULL};
    EMBED_CALL(view_rows_fill, ViewCtx, .view = view, .view_read = view, .rows_out = &displayed, .line = from,
               .count = rows, .max = lines);
    const unsigned long long to = (displayed.count != 0ULL) ? displayed.number[displayed.count - 1ULL] + 1ULL : from;
    unsigned long long sticky[VIEW_STICKY_MAX];
    const unsigned int stickies =
        EMBED_CALL(view_stickies, ViewCtx, .view = view, .displayed = &displayed, .sticky = sticky);
    // the text's colors serial, read before the rows' runs are, as the pair reads the text's serial
    DocumentMarks marks;
    (void)document_marks(view->key, &marks);
    const unsigned int colors_serial = marks.colors;
    // the folds that open on the rows
    CliViewFoldsSeen folds = {&displayed, seen, 0ULL};
    (void)EMBED_CALL(document_context.folds_each, DocumentContextCfg, .key = view->key,
                     .each_fold_each = view_fold_visit, .context = &folds);
    // The frame in one cell: the rows, the folds, the matches among the rows, find's query, and the rows' text and the
    // closers. A row holds its line from its start to the view's last column: the first column and the view's columns
    // after it. A closer holds the view's columns. Each is three bytes a unit at max. A unit is never narrower than a
    // cell. Thus a row cut at that many units holds every cell the view shows
    const unsigned long long columns = (view->columns != 0u) ? view->columns : CLI_VIEW_UNSIZED_COLUMNS;
    view->left = wrapping ? 0ULL : view->left;
    const unsigned long long reach = view->left + columns;
    const unsigned long long matches_max = view->find_open ? view->matches : 0ULL;
    const unsigned long long query_bytes = view->find_open ? ((3ULL * view->find_length) + 1ULL) : 1ULL;
    const unsigned long long replace_bytes =
        (view->find_open && view->replace_open) ? ((3ULL * view->replace_length) + 1ULL) : 1ULL;
    // a wrapped row holds its line through its own last unit, and the rows on display hold the sum of their units
    unsigned long long held = displayed.count * reach;
    if (wrapping)
    {
        held = 0ULL;
        for (unsigned long long at = 0ULL; at < displayed.count; at += 1ULL)
        {
            held += displayed.to[at];
        }
    }
    const unsigned long long text_bytes = (held + (stickies * reach) + (folds.count * columns)) * 3ULL;
    // the column widths updated from the rows before the view computes any cell index; one column offset per column
    EMBED_CALL(view_column_width_update, ViewCtx, .view = view, .displayed = &displayed);
    const unsigned long long column_count = (view->table != 0u) ? view->column_count + 1ULL : 0ULL;
    // the cursors beside the view's own that have a place or a selection on the rows' lines
    const unsigned int others =
        EMBED_CALL(view_cursors_frame, ViewCtx, .view_read = view, .first = from, .last = to, .frame = EMBED_NULL);
    // The view builds the frame in a cell of this call, and then keeps it in its movable cell. It reuses that cell
    // where the frame fits, and takes a larger one where it does not
    const unsigned long long frame_bytes =
        EMBED_SIZEOF(ViewFrame) + ((displayed.count + stickies) * EMBED_SIZEOF(ViewFrameRow)) +
        (folds.count * EMBED_SIZEOF(ViewFrameFold)) + (matches_max * 3ULL * EMBED_SIZEOF(unsigned long long)) +
        (column_count * EMBED_SIZEOF(unsigned long long)) + (others * EMBED_SIZEOF(ViewFrameCursor)) + query_bytes +
        replace_bytes + text_bytes;
    ViewFrame *const frame = g_platform_guard->temporary_buf_alloc(frame_bytes, g_views_owner);
    if (frame == EMBED_NULL)
    {
        g_platform_guard->buf_release(number, g_views_owner);
        return 0ULL;
    }
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = EMBED_SIZEOF(*frame)});
    frame->row = (ViewFrameRow *)(void *)(frame + 1);
    frame->fold = (ViewFrameFold *)(void *)(frame->row + displayed.count + stickies);
    frame->match = (unsigned long long (*)[3])(void *)(frame->fold + folds.count);
    frame->column_offset = (unsigned long long *)(void *)(frame->match + matches_max);
    frame->other = (ViewFrameCursor *)(void *)(frame->column_offset + column_count);
    frame->others =
        EMBED_CALL(view_cursors_frame, ViewCtx, .view_read = view, .first = from, .last = to, .frame = frame);
    frame->find.query = (char *)(void *)(frame->other + others);
    frame->find.replace = frame->find.query + query_bytes;
    frame->bytes = frame->find.replace + replace_bytes;
    // The table's characters and column offsets. The field at column index `k` begins at the cell offset
    // `column_offset[k]`. That is the sum of the previous offset, the previous column's width and one cell for the
    // delimiter. The offset at the column count is the cell after the last column. A column count is far inside what an
    // unsigned int represents
    frame->table = view->table;
    frame->table_quote = view->table_quote;
    frame->column_count = (column_count != 0ULL) ? (unsigned int)(column_count - 1ULL) : 0u;
    for (unsigned int at = 0u; at < (unsigned int)column_count; at += 1u)
    {
        frame->column_offset[at] =
            (at == 0u) ? 0ULL
                       : frame->column_offset[at - 1u] + 1ULL +
                             EMBED_CALL(view_column_width, ViewCtx, .view_read = view, .count_u32 = at - 1u);
    }
    frame->colors_serial = colors_serial;
    frame->seq = view->seq;
    frame->top = view->top;
    frame->lines = lines;
    frame->from = (displayed.count != 0ULL) ? displayed.number[0] : from;
    // a count of rows a window shows is far inside what an unsigned int represents
    frame->count = (unsigned int)displayed.count;
    frame->stickies = stickies;
    VerbaLinea bytes = {frame->bytes, text_bytes, 0ULL};
    if (view->paged)
    {
        EMBED_CALL(view_frame_paged, ViewCtx, .key = view->key, .displayed = &displayed, .frame = frame, .out = &bytes,
                   .width = reach);
    }
    else
    {
        EMBED_CALL(view_frame_stored, ViewCtx, .key = view->key, .displayed = &displayed, .frame = frame, .out = &bytes,
                   .width = reach);
    }
    // the grid's width as the view knows it: the max cells of any line it showed, each row's line measured whole
    for (unsigned long long at = 0ULL; at < displayed.count; at += 1ULL)
    {
        const unsigned long long line = displayed.number[at];
        const unsigned long long cells =
            EMBED_CALL(view_cell_get, ViewCtx, .view = view, .line = line,
                       .col = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line));
        view->widest = (cells > view->widest) ? cells : view->widest;
    }
    frame->left = view->left;
    frame->widest = view->widest;
    // the closers after the rows' text; a count of folds among the rows is far inside what an unsigned int represents
    frame->folds = (unsigned int)folds.count;
    frame->closers = bytes.at;
    EMBED_CALL(view_frame_folds, ViewCtx, .view = view, .folds = &folds, .frame = frame, .out = &bytes,
               .width = columns);
    frame->cursor = view->cursor;
    frame->cursor_past = view->past;
    frame->anchor = view->anchor;
    frame->has_pair = EMBED_CALL(view_pair_retained, ViewCtx, .view = view, .pair = frame->pair);
    // a tab's use the settings give is 1 or 0, and -1 where they give none
    frame->indent_tabs = ((view->indent.tabs == 0) || (view->indent.tabs == 1)) ? view->indent.tabs : -1;
    frame->indent_size = EMBED_CALL(view_tab, ViewCtx, .view_read = view);
    frame->find.open = view->find_open;
    frame->find.current = -1LL;
    if (view->find_open)
    {
        EMBED_CALL(view_frame_find, ViewCtx, .view_read = view, .displayed = &displayed, .frame = frame,
                   .count = query_bytes, .bytes = replace_bytes);
    }
    // the sticky rows after the rows on display, their lines listed after the rows', and the read of runs takes them
    // too
    if (stickies != 0u)
    {
        CliViewRows pinned = {displayed.number + displayed.count, displayed.text + displayed.count, stickies};
        for (unsigned int at = 0u; at < stickies; at += 1u)
        {
            pinned.number[at] = sticky[at];
            pinned.text[at] = "";
        }
        EMBED_CALL(view_frame_stored, ViewCtx, .key = view->key, .displayed = &pinned, .frame = frame, .out = &bytes,
                   .width = reach, .at = displayed.count);
        displayed.count += stickies;
    }
    // The lines from the top to the last row's are the lines the walk passes runs on for. The rows' runs read a run of
    // rows at a time
    if (view->paged)
    {
        (void)EMBED_CALL(document_key_from.page, DocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    else
    {
        (void)EMBED_CALL(document_key_from.cache, DocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    // the rows' lines walked where they save no runs yet; the window reads each row's runs from the document by its
    // line
    const int walked = EMBED_CALL(document_runs.runs_walk, DocumentRunsCfg, .key = view->key,
                                  .number = displayed.number, .count = displayed.count, .mirrored = 1);
    g_platform_guard->buf_release(number, g_views_owner);
    memor.cpy(&(MemoriaCfg){.dst = frame->key,
                            .src = view->key,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = view->key, .cap = NAME_MAX_LEN - 1u}) + 1u});
    const int retained =
        walked && EMBED_CALL(view_frame_cell_written, ViewCtx, .view = view, .frame_read = frame, .bytes = frame_bytes);
    g_platform_guard->buf_release(frame, g_views_owner);
    if (!retained)
    {
        return 0ULL;
    }
    if ((s_view_watcher != EMBED_NULL) && (s_view_watcher->drawn != EMBED_NULL))
    {
        const ViewDrawn drawn = {view->key, view->cursor, view->top, lines, view->rows};
        s_view_watcher->drawn(&drawn);
    }
    return frame_bytes;
}

static unsigned long long cli_view_frame_build_run(const ViewAtCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        return 0ULL;
    }
    const unsigned long long bytes = EMBED_CALL(view_frame_made, ViewCtx, .view = view);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
    return bytes;
}

// One call of view_frame_build as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBuild;

// the job of view_frame_build, run by the thread that holds the claim of the views
static void cli_view_frame_build_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBuild *const call = (CliViewsJobViewFrameBuild *)context;
    call->result = cli_view_frame_build_run(call->args);
}

unsigned long long view_frame_build(const ViewAtCfg *args)
{
    CliViewsJobViewFrameBuild call = {args, 0};
    cli_view_run(cli_view_frame_build_job, &call);
    return call.result;
}

static unsigned long long cli_view_frame_bytes_run(const ViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return ((view != EMBED_NULL) && (view->frame != EMBED_NULL)) ? view->frame_bytes : 0ULL;
}

// One call of view_frame_bytes as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBytes;

// the job of view_frame_bytes, run by the thread that holds the claim of the views
static void cli_view_frame_bytes_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBytes *const call = (CliViewsJobViewFrameBytes *)context;
    call->result = cli_view_frame_bytes_run(call->args);
}

unsigned long long view_frame_bytes(const ViewAtCfg *args)
{
    CliViewsJobViewFrameBytes call = {args, 0};
    cli_view_run(cli_view_frame_bytes_job, &call);
    return call.result;
}

static const ViewFrame *cli_view_frame_read_run(const ViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == EMBED_NULL) || (view->frame == EMBED_NULL) || (args->frame_out == EMBED_NULL) ||
        (args->capacity < view->frame_bytes))
    {
        return EMBED_NULL;
    }
    unsigned char *const base = args->frame_out;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->frame, .offset = 0ULL, .dst = base, .bytes = view->frame_bytes});
    // the frame's lists point into the caller's buffer at the places the view kept
    ViewFrame *const frame = (ViewFrame *)(void *)base;
    const ViewFrameLayout *const layout = &view->frame_layout;
    frame->row = (ViewFrameRow *)(void *)(base + layout->row);
    frame->fold = (ViewFrameFold *)(void *)(base + layout->fold);
    frame->match = (unsigned long long (*)[3])(void *)(base + layout->match);
    frame->column_offset = (unsigned long long *)(void *)(base + layout->column_offset);
    frame->find.query = (char *)(base + layout->query);
    frame->find.replace = (char *)(base + layout->replace);
    frame->bytes = (char *)(base + layout->bytes);
    frame->other = (ViewFrameCursor *)(void *)(base + layout->other);
    return frame;
}

// One call of view_frame_read as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    const ViewFrame *result;
} CliViewsJobViewFrameRead;

// the job of view_frame_read, run by the thread that holds the claim of the views
static void cli_view_frame_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameRead *const call = (CliViewsJobViewFrameRead *)context;
    call->result = cli_view_frame_read_run(call->args);
}

const ViewFrame *view_frame_read(const ViewAtCfg *args)
{
    CliViewsJobViewFrameRead call = {args, EMBED_NULL};
    cli_view_run(cli_view_frame_read_job, &call);
    return call.result;
}

static unsigned long long cli_view_top_run(const ViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != EMBED_NULL) ? view->top : 0ULL;
}

// One call of editor_view_top as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewTop;

// the job of editor_view_top, run by the thread that holds the claim of the views
static void cli_view_top_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewTop *const call = (CliViewsJobViewTop *)context;
    call->result = cli_view_top_run(call->args);
}

unsigned long long editor_view_top(const ViewAtCfg *args)
{
    CliViewsJobViewTop call = {args, 0};
    cli_view_run(cli_view_top_job, &call);
    return call.result;
}

static int cli_view_cursor_run(const ViewCursorCfg *args)
{
    Position *cursor = args->cursor;
    Position *anchor = args->anchor;
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        return 0;
    }
    if (cursor != EMBED_NULL)
    {
        *cursor = view->cursor;
    }
    if (anchor != EMBED_NULL)
    {
        *anchor = view->anchor;
    }
    return 1;
}

// One call of view_cursor as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCursorCfg *args;
    int result;
} CliViewsJobViewCursor;

// the job of view_cursor, run by the thread that holds the claim of the views
static void cli_view_cursor_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCursor *const call = (CliViewsJobViewCursor *)context;
    call->result = cli_view_cursor_run(call->args);
}

int view_cursor(const ViewCursorCfg *args)
{
    CliViewsJobViewCursor call = {args, 0};
    cli_view_run(cli_view_cursor_job, &call);
    return call.result;
}

// The minimap's map the views keep: its movable cell, EMBED_NULL for none, the cell's bytes, and the head written at
// the cell's start. A map built again goes into the same cell while the lines fit it
static const CarcerMovableEntry *s_view_map;
static unsigned long long s_view_map_capacity;
static DocumentMapHead s_view_map_head;

void view_map_release(const ViewMapCfg *args)
{
    (void)args;
    (void)g_platform_guard->movable_buf_release(s_view_map, g_views_owner);
    s_view_map = EMBED_NULL;
    s_view_map_capacity = 0ULL;
    s_view_map_head = (DocumentMapHead){0ULL, 0u, 0u};
}

static int cli_view_map_place_run(const ViewMapCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        view_map_release(args);
        return 0;
    }
    const unsigned int tab = (view->indent.tabs == 1) ? EMBED_CALL(view_tab, ViewCtx, .view_read = view) : 1u;
    s_view_map = (view->table != 0u)
                     ? EMBED_CALL(view_table_map_alloc, ViewCtx, .view = view, .first = args->first, .last = args->last,
                                  .entry = s_view_map, .capacity_pointer = &s_view_map_capacity)
                     : EMBED_CALL(document_map.map_alloc, DocumentMapCfg, .key = args->key, .first = args->first,
                                  .last = args->last, .tab = tab, .owner = g_views_owner, .map = s_view_map,
                                  .capacity = &s_view_map_capacity);
    s_view_map_head = (DocumentMapHead){0ULL, 0u, 0u};
    if (s_view_map != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_view_map, .offset = 0ULL, .dst = &s_view_map_head, .bytes = EMBED_SIZEOF(s_view_map_head)});
    }
    return s_view_map != EMBED_NULL;
}

// One call of view_map_place as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewMapCfg *args;
    int result;
} CliViewsJobViewMapPlace;

// the job of view_map_place, run by the thread that holds the claim of the views
static void cli_view_map_place_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewMapPlace *const call = (CliViewsJobViewMapPlace *)context;
    call->result = cli_view_map_place_run(call->args);
}

int view_map_place(const ViewMapCfg *args)
{
    CliViewsJobViewMapPlace call = {args, 0};
    cli_view_run(cli_view_map_place_job, &call);
    return call.result;
}

// the places of the first bar of the map's line `line` and of the line after it into `pair`: 1, or 0 where the map
// holds no line `line`
static int view_map_line_places(unsigned long long line, unsigned int pair[2])
{
    if ((s_view_map == EMBED_NULL) || (line < s_view_map_head.from) ||
        (line >= (s_view_map_head.from + (unsigned long long)s_view_map_head.count)))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_view_map,
                            .offset = DOCUMENT_MAP_LINE_AT(line - s_view_map_head.from),
                            .dst = pair,
                            .bytes = 2u * EMBED_SIZEOF(unsigned int)});
    return 1;
}

unsigned int view_map_line_bars(const ViewMapCfg *args)
{
    unsigned int pair[2] = {0u, 0u};
    if (!view_map_line_places(args->line, pair))
    {
        return 0u;
    }
    const unsigned int bars = pair[1] - pair[0];
    const unsigned int count = (bars < args->capacity) ? bars : args->capacity;
    // the line's bars lie together in the map, and one read takes them all
    const int read = (count != 0u) && g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                                          .cell = s_view_map,
                                          .offset = DOCUMENT_MAP_BAR_AT(s_view_map_head.count, pair[0]),
                                          .dst = args->bars_out,
                                          .bytes = (unsigned long long)count * EMBED_SIZEOF(DocumentMapBar)});
    return read ? count : 0u;
}

int view_map_lines(const ViewMapCfg *args)
{
    *args->from_out = s_view_map_head.from;
    *args->count_out = s_view_map_head.count;
    return s_view_map != EMBED_NULL;
}

// The view's path, its saves and its language server. Also the words and the edits that come from
// outside the view, and the lines that vim reads and edits.

static int cli_view_path_run(const ViewPathTypeCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != EMBED_NULL)
    {
        VerbaLinea line = {args->path_out, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, view->path);
        (void)mmgr_line_finish(&line);
    }
    return view != EMBED_NULL;
}

// One call of view_path as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewPathTypeCfg *args;
    int result;
} CliViewsJobViewPath;

// the job of view_path, run by the thread that holds the claim of the views
static void cli_view_path_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPath *const call = (CliViewsJobViewPath *)context;
    call->result = cli_view_path_run(call->args);
}

int view_path(const ViewPathTypeCfg *args)
{
    CliViewsJobViewPath call = {args, 0};
    cli_view_run(cli_view_path_job, &call);
    return call.result;
}

static int cli_view_served_set_run(const ViewFullCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != EMBED_NULL)
    {
        VerbaLinea line = {view->served, EMBED_SIZEOF(view->served), 0ULL};
        mmgr_line_put(&line, args->full);
        (void)mmgr_line_finish(&line);
        view->changed = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
    return view != EMBED_NULL;
}

// One call of view_served_set as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewFullCfg *args;
    int result;
} CliViewsJobViewServedSet;

// the job of view_served_set, run by the thread that holds the claim of the views
static void cli_view_served_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServedSet *const call = (CliViewsJobViewServedSet *)context;
    call->result = cli_view_served_set_run(call->args);
}

int view_served_set(const ViewFullCfg *args)
{
    CliViewsJobViewServedSet call = {args, 0};
    cli_view_run(cli_view_served_set_job, &call);
    return call.result;
}

static int cli_view_serve_run(const ViewFullTypeCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int served = (view != EMBED_NULL) && (view->served[0] != '\0');
    if (served)
    {
        VerbaLinea line = {args->full_out, PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, view->served);
        (void)mmgr_line_finish(&line);
    }
    return served;
}

// One call of view_serve as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewFullTypeCfg *args;
    int result;
} CliViewsJobViewServe;

// the job of view_serve, run by the thread that holds the claim of the views
static void cli_view_serve_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServe *const call = (CliViewsJobViewServe *)context;
    call->result = cli_view_serve_run(call->args);
}

int view_serve(const ViewFullTypeCfg *args)
{
    CliViewsJobViewServe call = {args, 0};
    cli_view_run(cli_view_serve_job, &call);
    return call.result;
}

static int cli_view_serving_run(const ViewFullCfg *args)
{
    int serving = 0;
    char served[PATH_MAX_LEN];
    for (unsigned int at = 0u; !serving && (at < CLI_VIEWS) && EMBED_CALL(view_record_used, ViewCtx, .at_u32 = at);
         at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)at * EMBED_SIZEOF(CliView)) + EMBED_OFFSETOF(CliView, served),
            .dst = served,
            .bytes = EMBED_SIZEOF(served)});
        serving = cellul.eq(&(CatenaFinitaCfg){.src = served, .other = args->full, .cap = EMBED_SIZEOF(served)});
    }
    return serving;
}

// One call of view_serving as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewFullCfg *args;
    int result;
} CliViewsJobViewServing;

// the job of view_serving, run by the thread that holds the claim of the views
static void cli_view_serving_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewServing *const call = (CliViewsJobViewServing *)context;
    call->result = cli_view_serving_run(call->args);
}

int view_serving(const ViewFullCfg *args)
{
    CliViewsJobViewServing call = {args, 0};
    cli_view_run(cli_view_serving_job, &call);
    return call.result;
}

static void cli_view_saved_run(const ViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != EMBED_NULL)
    {
        EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &view->undo);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
}

// One call of view_saved as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
} CliViewsJobViewSaved;

// the job of view_saved, run by the thread that holds the claim of the views
static void cli_view_saved_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewSaved *const call = (const CliViewsJobViewSaved *)context;
    cli_view_saved_run(call->args);
}

void view_saved(const ViewCfg *args)
{
    CliViewsJobViewSaved call = {args};
    cli_view_run(cli_view_saved_job, &call);
}

static void cli_view_unsaved_run(const ViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != EMBED_NULL)
    {
        view->undo.save_point_lost = 1;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
}

// One call of view_unsaved as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
} CliViewsJobViewUnsaved;

// the job of view_unsaved, run by the thread that holds the claim of the views
static void cli_view_unsaved_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewUnsaved *const call = (const CliViewsJobViewUnsaved *)context;
    cli_view_unsaved_run(call->args);
}

void view_unsaved(const ViewCfg *args)
{
    CliViewsJobViewUnsaved call = {args};
    cli_view_run(cli_view_unsaved_job, &call);
}

static int cli_view_modified_run(const ViewCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != EMBED_NULL) && undo_steps_changed(&view->undo);
}

// One call of view_modified as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
    int result;
} CliViewsJobViewModified;

// the job of view_modified, run by the thread that holds the claim of the views
static void cli_view_modified_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewModified *const call = (CliViewsJobViewModified *)context;
    call->result = cli_view_modified_run(call->args);
}

int view_modified(const ViewCfg *args)
{
    CliViewsJobViewModified call = {args, 0};
    cli_view_run(cli_view_modified_job, &call);
    return call.result;
}

static int cli_view_save_run(const ViewSaveCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "view-serve.no-view-open-under",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"key"},
                                               .values = (const char *const[]){args->key},
                                               .count = 1u});
        return 0;
    }
    if (view->sealed)
    {
        // the file holds its pages, and the view has no text to write over them
        return 1;
    }
    // In the remote mode the far imp saves its own view of the file, and it reports a save that it refuses
    const int written =
        command_line_remote()
            ? cli_remote_view_save(args->key, args->err_msg)
            : (view->paged
                   ? EMBED_CALL(cli_pages_path.save, CliPagesPathCfg, .key = args->key, .err_msg = args->err_msg)
                   : EMBED_CALL(path_put_internal.file_put_write, PathPutCtx, .path = args->full, .put = view_text_put,
                                .context = (void *)args));
    if (written)
    {
        EMBED_CALL(view_table.saved, ViewCfg, .key = args->key);
    }
    else
    {
        EMBED_CALL(view_table.unsaved, ViewCfg, .key = args->key);
        if (!view->paged)
        {
            command_line_message_put(&(MessageCfg){.id = "view-serve.cannot-write",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"full"},
                                                   .values = (const char *const[]){args->full},
                                                   .count = 1u});
        }
    }
    return written;
}

// One call of view_save as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewSaveCfg *args;
    int result;
} CliViewsJobViewSave;

// the job of view_save, run by the thread that holds the claim of the views
static void cli_view_save_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewSave *const call = (CliViewsJobViewSave *)context;
    call->result = cli_view_save_run(call->args);
}

int view_save(const ViewSaveCfg *args)
{
    CliViewsJobViewSave call = {args, 0};
    cli_view_run(cli_view_save_job, &call);
    return call.result;
}

// the record of `args->view` put back in its place among the views
static void view_record_put(const ViewCtx *args)
{
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)args->view->place * EMBED_SIZEOF(CliView),
                            .src = args->view,
                            .bytes = EMBED_SIZEOF(CliView)});
}

static ViewSaveState cli_view_save_begin_run(const ViewSaveCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == EMBED_NULL) || !view->paged || view->sealed || command_line_remote())
    {
        return VIEW_SAVE_NONE;
    }
    if (!EMBED_CALL(cli_pages_path.save_begin, CliPagesPathCfg, .key = args->key, .err_msg = args->err_msg,
                    .written = args->written, .context = args->context))
    {
        view->undo.save_point_lost = 1;
        EMBED_CALL(view_record_put, ViewCtx, .view = view);
        return VIEW_SAVE_REFUSED;
    }
    view->undo.saving_point = undo_steps_point(&view->undo);
    view->undo.saving_point_lost = 0;
    EMBED_CALL(view_record_put, ViewCtx, .view = view);
    return VIEW_SAVE_GOES_ON;
}

static ViewSaveState cli_view_save_state_run(const ViewSaveCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == EMBED_NULL) || !view->paged)
    {
        return VIEW_SAVE_NONE;
    }
    const CliPagesSave state =
        EMBED_CALL(cli_pages_path.save_state, CliPagesPathCfg, .key = args->key, .err_msg = args->err_msg);
    switch (state)
    {
    case CLI_PAGES_SAVE_GOES_ON:
        return VIEW_SAVE_GOES_ON;
    case CLI_PAGES_SAVE_DONE:
        view->undo.save_point = view->undo.saving_point;
        view->undo.save_point_lost = view->undo.saving_point_lost;
        EMBED_CALL(view_record_put, ViewCtx, .view = view);
        return VIEW_SAVE_DONE;
    case CLI_PAGES_SAVE_REFUSED:
        view->undo.save_point_lost = 1;
        EMBED_CALL(view_record_put, ViewCtx, .view = view);
        return VIEW_SAVE_REFUSED;
    case CLI_PAGES_SAVE_NONE:
    default:
        return VIEW_SAVE_NONE;
    }
}

// One call of view_save_begin or view_save_state as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewSaveCfg *args;
    ViewSaveState result;
} CliViewsJobViewSaveState;

// the job of view_save_begin, run by the thread that holds the claim of the views
static void cli_view_save_begin_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewSaveState *const call = (CliViewsJobViewSaveState *)context;
    call->result = cli_view_save_begin_run(call->args);
}

ViewSaveState view_save_begin(const ViewSaveCfg *args)
{
    CliViewsJobViewSaveState call = {args, VIEW_SAVE_NONE};
    cli_view_run(cli_view_save_begin_job, &call);
    return call.result;
}

// the job of view_save_state, run by the thread that holds the claim of the views
static void cli_view_save_state_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewSaveState *const call = (CliViewsJobViewSaveState *)context;
    call->result = cli_view_save_state_run(call->args);
}

ViewSaveState view_save_state(const ViewSaveCfg *args)
{
    CliViewsJobViewSaveState call = {args, VIEW_SAVE_NONE};
    cli_view_run(cli_view_save_state_job, &call);
    return call.result;
}

static int cli_view_changed_clear_run(const ViewCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int changed = (view != EMBED_NULL) && view->changed;
    if (changed)
    {
        view->changed = 0;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
    return changed;
}

// One call of view_changed_clear as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewCfg *args;
    int result;
} CliViewsJobViewChangedClear;

// the job of view_changed_clear, run by the thread that holds the claim of the views
static void cli_view_changed_clear_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewChangedClear *const call = (CliViewsJobViewChangedClear *)context;
    call->result = cli_view_changed_clear_run(call->args);
}

int view_changed_clear(const ViewCfg *args)
{
    CliViewsJobViewChangedClear call = {args, 0};
    cli_view_run(cli_view_changed_clear_job, &call);
    return call.result;
}

// The span of the word the place at `line`, `col` touches, inside it or at either end. Its first unit goes into `from`,
// and the unit after it into `to`. Returns 1, or 0 where no word is there
static int view_word_span(const ViewCtx *args)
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

static int cli_view_position_at_run(const ViewRowCfg *args)
{
    unsigned long long *line = args->line;
    unsigned long long *col = args->col;
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view != EMBED_NULL)
    {
        *line = EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = args->row);
        *col = EMBED_CALL(view_col_at, ViewCtx, .view = view, .line = *line, .cell = args->column);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
    return view != EMBED_NULL;
}

// One call of view_position_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewRowCfg *args;
    int result;
} CliViewsJobViewPositionAt;

// the job of view_position_at, run by the thread that holds the claim of the views
static void cli_view_position_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPositionAt *const call = (CliViewsJobViewPositionAt *)context;
    call->result = cli_view_position_at_run(call->args);
}

int view_position_at(const ViewRowCfg *args)
{
    CliViewsJobViewPositionAt call = {args, 0};
    cli_view_run(cli_view_position_at_job, &call);
    return call.result;
}

static int cli_view_word_at_run(const ViewLineCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    const int found =
        (view != EMBED_NULL) && EMBED_CALL(view_word_span, ViewCtx, .view = view, .line = args->line_value,
                                           .col = args->col_value, .from_u64s = args->from, .to_u64s = args->to);
    unsigned short *const units = found ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = view) : EMBED_NULL;
    if (units != EMBED_NULL)
    {
        VerbaLinea text = {args->word_text, args->capacity, 0ULL};
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &text, .units = units + *args->from,
                   .count = *args->to - *args->from);
        (void)mmgr_line_finish(&text);
        g_platform_guard->buf_release(units, g_views_owner);
    }
    if (view != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
    }
    return found && (units != EMBED_NULL);
}

// One call of view_word_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewLineCfg *args;
    int result;
} CliViewsJobViewWordAt;

// the job of view_word_at, run by the thread that holds the claim of the views
static void cli_view_word_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewWordAt *const call = (CliViewsJobViewWordAt *)context;
    call->result = cli_view_word_at_run(call->args);
}

int view_word_at(const ViewLineCfg *args)
{
    CliViewsJobViewWordAt call = {args, 0};
    cli_view_run(cli_view_word_at_job, &call);
    return call.result;
}

static int cli_view_prefix_run(const ViewFromCfg *args)
{
    unsigned long long *from = args->from;
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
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
    unsigned short *const units = (end > start) ? EMBED_CALL(view_units_copy, ViewCtx, .view_read = view) : EMBED_NULL;
    if (units != EMBED_NULL)
    {
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .out = &text, .units = units + start,
                   .count = end - start);
        g_platform_guard->buf_release(units, g_views_owner);
    }
    (void)mmgr_line_finish(&text);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
    return 1;
}

// One call of view_prefix as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewFromCfg *args;
    int result;
} CliViewsJobViewPrefix;

// the job of view_prefix, run by the thread that holds the claim of the views
static void cli_view_prefix_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewPrefix *const call = (CliViewsJobViewPrefix *)context;
    call->result = cli_view_prefix_run(call->args);
}

int view_prefix(const ViewFromCfg *args)
{
    CliViewsJobViewPrefix call = {args, 0};
    cli_view_run(cli_view_prefix_job, &call);
    return call.result;
}

// The hash table's entries, a power of two above the max words. Each is a word's offset in the text plus one, 0 for an
// empty entry, and its length
#define CLI_VIEW_WORD_TABLE 8192ULL

static void cli_view_words_each_run(const ViewWordsCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        return;
    }
    const Position cursor = view->cursor;
    const unsigned long long first = (cursor.line > VIEW_WORD_LINES) ? cursor.line - VIEW_WORD_LINES : 0ULL;
    EMBED_CALL(document_words.words_each, DocumentWordsCfg, .key = args->key, .first = first,
               .last = cursor.line + VIEW_WORD_LINES, .cursor = cursor, .each = args->each, .context = args->context);
}

// One call of view_words_each as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const ViewWordsCfg *args;
} CliViewsJobViewWordsEach;

// the job of view_words_each, run by the thread that holds the claim of the views
static void cli_view_words_each_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    const CliViewsJobViewWordsEach *const call = (const CliViewsJobViewWordsEach *)context;
    cli_view_words_each_run(call->args);
}

void view_words_each(const ViewWordsCfg *args)
{
    CliViewsJobViewWordsEach call = {args};
    cli_view_run(cli_view_words_each_job, &call);
}

// ---- a change of the file on the disk ----

// the mark of the view's file read and set
static unsigned long long cli_view_disk_mark_run(const ViewDiskCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        return 0ULL;
    }
    const unsigned long long before = view->disk_mark;
    view->disk_mark = args->mark;
    EMBED_CALL(view_record_put, ViewCtx, .view = view);
    return before;
}

// What the file of a view changed. That is the edit that makes the text of the view the text of the file, and the line
// after the last that it takes. Then whether the two are the same, and the cell of the text
typedef struct
{
    Edit edit;
    unsigned long long to;
    int same;
    char *cell;
} ViewDiskChange;

// The change of the file at `args->full` against the text of `view`. 1, or 0 where it does not read
static int view_disk_read(const ViewDiskCfg *args, CliView *view, ViewDiskChange *change)
{
    if (view->paged)
    {
        CliPagesDifference difference;
        if (!cli_pages_difference(&(CliPagesDifferenceCfg){
                .key = view->key, .path = args->full, .difference = &difference, .owner = g_views_owner}))
        {
            return 0;
        }
        change->cell = difference.text;
        change->same = difference.text == EMBED_NULL;
        change->to = difference.last;
        change->edit = (Edit){{difference.first, 0ULL}, {difference.last, 0ULL}, difference.text, difference.length};
        if (!change->same && !difference.tail)
        {
            const unsigned long long line = difference.last - 1ULL;
            change->edit.to = (Position){line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
        }
        return 1;
    }
    unsigned long long size = 0ULL;
    change->cell = (char *)EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = args->full,
                                      .size_pointer = &size, .owner = g_views_owner);
    if ((change->cell == EMBED_NULL) ||
        !cli_view_difference(&(CliViewDifferenceCfg){
            .key = view->key, .file = change->cell, .length = size, .edit = &change->edit, .same = &change->same}))
    {
        return 0;
    }
    // an edit to the end of the last line takes that line, and any other ends before the line that it names
    const Edit *const edit = &change->edit;
    const int whole = (edit->to.col != 0ULL) || ((edit->length != 0ULL) && (edit->text[edit->length - 1ULL] != '\n'));
    change->to = edit->to.line + (whole ? 1ULL : 0ULL);
    return 1;
}

// The change put in as a step under the undone steps, which then go past it. 1, or 0 where one of them reaches the
// lines of the change or no cell is there. The text and the steps are then as they were
static int view_disk_put(const ViewCtx *args, const ViewDiskChange *change, unsigned long long *from,
                         unsigned long long *to, unsigned long long *moved)
{
    CliView *const view = args->view;
    const Edit *const edit = &change->edit;
    UndoStepsCfg steps = {
        .steps = &view->undo, .from = edit->from, .to = {change->to, 0ULL}, .from_out = from, .to_out = to};
    if (!undo_steps_moved(&steps))
    {
        return 0;
    }
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = edit->from, .to = edit->to,
                                         .append_bytes = edit->length, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == EMBED_NULL)
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = made->put, .src = edit->text, .bytes = edit->length});
    made->put[edit->length] = '\0';
    made->append_length = edit->length;
    const Position end =
        EMBED_CALL(view_position_end, ViewCtx, .from = edit->from, .text = made->put, .bytes = edit->length);
    view->cursor = edit->from;
    view->anchor = edit->from;
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made, .type = UNDO_ALONE, .under = 1,
                    .err_msg = args->err_msg))
    {
        return 0;
    }
    // a change that takes more lines than it puts in moves the lines up, and the count wraps
    *moved = end.line - edit->to.line;
    steps.moves = 1;
    steps.lines = *moved;
    (void)undo_steps_moved(&steps);
    EMBED_CALL(undo_steps.saved, UndoStepsCfg, .steps = &view->undo);
    return 1;
}

static ViewDisk cli_view_disk_take_run(const ViewDiskCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == EMBED_NULL) || view->sealed)
    {
        return VIEW_DISK_SAME;
    }
    if (view->paged && !undo_steps_changed(&view->undo))
    {
        EMBED_CALL(undo_steps.end, UndoStepsCfg, .steps = &view->undo);
        view->undo.save_point = EMBED_NULL;
        view->undo.save_point_lost = 0;
        view->line_known = 0;
        view->find_stale = 1;
        view->changed = 1;
        EMBED_CALL(view_record_put, ViewCtx, .view = view);
        return VIEW_DISK_REREAD;
    }
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    Position cursor = view->cursor;
    Position anchor = view->anchor;
    unsigned long long top = view->top;
    // the text as the file had it is the text at the save point, and the edits not saved are the steps after it
    ViewCtx call = {.view = view, .err_msg = args->err_msg};
    CliViewStep step;
    const UndoStepsCfg walk = {.steps = &view->undo, .record = &step, .write = view_undo_write, .context = &call};
    unsigned int back = 0u;
    while (!view->undo.save_point_lost && (undo_steps_point(&view->undo) != view->undo.save_point) &&
           (undo_step_undone(&walk) == UNDO_DONE))
    {
        back += 1u;
    }
    const int saved = !undo_steps_changed(&view->undo);
    ViewDiskChange change = {{{0ULL, 0ULL}, {0ULL, 0ULL}, "", 0ULL}, 0ULL, 0, EMBED_NULL};
    ViewDisk answer = VIEW_DISK_APART;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    unsigned long long moved = 0ULL;
    if (saved && view_disk_read(args, view, &change))
    {
        answer = change.same                                         ? VIEW_DISK_SAME
                 : view_disk_put(&call, &change, &from, &to, &moved) ? VIEW_DISK_TAKEN
                                                                     : VIEW_DISK_APART;
    }
    g_platform_guard->buf_release(change.cell, g_views_owner);
    for (; back > 0u; back -= 1u)
    {
        (void)undo_step_redone(&walk);
    }
    if (answer == VIEW_DISK_TAKEN)
    {
        // a cursor in the lines of the change goes to the first of them
        Position *const places[2] = {&cursor, &anchor};
        for (unsigned int at = 0u; at < 2u; at += 1u)
        {
            const int inside = (places[at]->line >= from) && (places[at]->line < to);
            *places[at] = inside ? (Position){from, 0ULL} : *places[at];
            view_position_shifted(places[at], to, inside ? 0ULL : moved);
        }
        top += (top >= to) ? moved : 0ULL;
        view->others_count = 0u;
    }
    view->cursor = cursor;
    view->anchor = anchor;
    view->top = top;
    view->line_known = 0;
    view->goal_saved = 0;
    EMBED_CALL(view_record_put, ViewCtx, .view = view);
    return answer;
}

// One call of view_disk_mark or view_disk_take as a job of the views: its arguments, and its results as the job ends
typedef struct
{
    const ViewDiskCfg *args;
    unsigned long long before;
    ViewDisk answer;
} CliViewsJobViewDisk;

// the jobs of the two calls, run by the thread that holds the claim of the views
static void cli_view_disk_mark_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewDisk *const call = (CliViewsJobViewDisk *)context;
    call->before = cli_view_disk_mark_run(call->args);
}

static void cli_view_disk_take_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewDisk *const call = (CliViewsJobViewDisk *)context;
    call->answer = cli_view_disk_take_run(call->args);
}

unsigned long long view_disk_mark(const ViewDiskCfg *args)
{
    CliViewsJobViewDisk call = {args, 0ULL, VIEW_DISK_SAME};
    cli_view_run(cli_view_disk_mark_job, &call);
    return call.before;
}

ViewDisk view_disk_take(const ViewDiskCfg *args)
{
    CliViewsJobViewDisk call = {args, 0ULL, VIEW_DISK_SAME};
    cli_view_run(cli_view_disk_take_job, &call);
    return call.answer;
}

// The type of a step of edits the CLI answers during the write of its edits, which joins them. The step is of no type
// once the write ends, and no edit after joins it
#define CLI_VIEW_TYPE_EDITS 5u

static int cli_view_edits_apply_run(const CliViewEditsCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("view-frame.no-view-open-under"));
        return 0;
    }
    if (args->count == 0u)
    {
        return 1;
    }
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    int written = 1;
    // the place of the step the edits share, past the steps while none began it
    unsigned int step_at = UNDO_STEPS_MOST;
    for (unsigned int at = args->count; written && (at > 0u); at -= 1u)
    {
        const Edit *const edit = &args->edit[at - 1u];
        CliViewEdit *const made =
            EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = edit->from, .to = edit->to,
                       .append_bytes = edit->length, .append_spans = 0ULL, .err_msg = args->err_msg);
        if (made == EMBED_NULL)
        {
            written = 0;
            break;
        }
        memor.cpy(&(MemoriaCfg){.dst = made->put, .src = edit->text, .bytes = edit->length});
        made->put[edit->length] = '\0';
        made->append_length = edit->length;
        // the first edit begins a step of its own, and each after it joins that step
        written = EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made,
                             .type = (step_at == UNDO_STEPS_MOST) ? UNDO_ALONE : CLI_VIEW_TYPE_EDITS,
                             .err_msg = args->err_msg);
        if (written && (step_at == UNDO_STEPS_MOST))
        {
            step_at = view->undo.steps - 1u;
            CliViewStep step;
            EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = &view->undo, .at = step_at, .record = &step);
            step.step.type = CLI_VIEW_TYPE_EDITS;
            EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &view->undo, .at = step_at, .record_read = &step);
        }
    }
    if (step_at != UNDO_STEPS_MOST)
    {
        CliViewStep step;
        EMBED_CALL(undo_steps.read, UndoStepsCfg, .steps = &view->undo, .at = step_at, .record = &step);
        step.step.type = UNDO_ALONE;
        EMBED_CALL(view_move, ViewCtx, .view = view, .place = args->edit[0].from, .extend = 0, .saved = 0);
        step.cursor_after = view->cursor;
        step.anchor_after = view->anchor;
        EMBED_CALL(undo_steps.write, UndoStepsCfg, .steps = &view->undo, .at = step_at, .record_read = &step);
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    return (view != EMBED_NULL) ? EMBED_CALL(view_lines, ViewCtx, .view_read = view) : 0ULL;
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
    if ((view == EMBED_NULL) || (args->line >= EMBED_CALL(view_lines, ViewCtx, .view_read = view)))
    {
        return EMBED_NULL;
    }
    *args->count = EMBED_CALL(view_length, ViewCtx, .view = view, .line = args->line);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    CliViewsJobViewVimLine call = {args, EMBED_NULL};
    cli_view_run(cli_view_vim_line_job, &call);
    return call.result;
}

void cli_view_vim_line_end(const CliViewVimCfg *args)
{
    // the copy is the view's temporary take, passed out read-only and given back here
    g_platform_guard->buf_release((void *)(embed_word)args->units, g_views_owner);
}

int view_command_known(const ViewAtCfg *args)
{
    return view_command_listed(args);
}

static unsigned int cli_view_vim_rows_run(const CliViewVimCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != EMBED_NULL) ? view->rows : 0u;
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
    if (view == EMBED_NULL)
    {
        return 0ULL;
    }
    const unsigned long long bytes =
        EMBED_CALL(view_span_bytes, ViewCtx, .view = view, .from = args->from, .to = args->to);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    if (view != EMBED_NULL)
    {
        EMBED_CALL(view_span_write, ViewCtx, .view = view, .from = args->from, .to = args->to, .out = args->out);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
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
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != EMBED_NULL) ? args->err_msg : &own;
    if (view == EMBED_NULL)
    {
        return 0;
    }
    const int edited = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = args->from, .to = args->to,
                                  .text = args->text, .length = args->length, .type = UNDO_ALONE, .err_msg = err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    if (view == EMBED_NULL)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, EMBED_SIZEOF(why), 0ULL};
    // the selection positioned over the lines from the first's start to the last's end, the lines the indentation
    // covers
    view->anchor = (Position){args->from.line, 0ULL};
    view->cursor = (Position){args->to.line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = args->to.line)};
    const int indented = EMBED_CALL(view_lines_indent, ViewCtx, .view = view, .deeper = args->deeper,
                                    .err_msg = (args->err_msg != EMBED_NULL) ? args->err_msg : &own);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    if (view == EMBED_NULL)
    {
        return;
    }
    view->cursor = args->cursor;
    view->anchor = args->anchor;
    view->goal_saved = 0;
    EMBED_CALL(view_follow, ViewCtx, .view = view);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
    if (view == EMBED_NULL)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea own = {why, EMBED_SIZEOF(why), 0ULL};
    VerbaLinea *const err_msg = (args->err_msg != EMBED_NULL) ? args->err_msg : &own;
    const int stepped = args->redo ? EMBED_CALL(view_redone, ViewCtx, .view = view, .err_msg = err_msg)
                                   : EMBED_CALL(view_undone, ViewCtx, .view = view, .err_msg = err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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

static int cli_view_vim_find_run(const CliViewVimCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == EMBED_NULL) || (args->length == 0ULL))
    {
        return 0;
    }
    unsigned short *const units =
        g_platform_guard->temporary_buf_alloc((args->length + 1ULL) * EMBED_SIZEOF(*units), g_views_owner);
    if (units == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long count = EMBED_CALL(view_units_get, ViewCtx, .text = args->text, .size = args->length,
                                                .units = units, .capacity = args->length + 1ULL);
    // the query is where it is the same, with case, whole words as asked, and a pattern or the text itself
    const int same = (view->find_query != EMBED_NULL) && (view->find_length == count) && view->find_case &&
                     (view->find_word == args->word_text) && (!args->word_text || !view->find_regex) &&
                     (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                          .cell = view->find_query, .src = units, .bytes = count * EMBED_SIZEOF(*units)}) == 0);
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
    g_platform_guard->buf_release(units, g_views_owner);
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
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                                .src = view,
                                .bytes = EMBED_SIZEOF(CliView)});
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
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->match,
                            .offset = chosen * 3ULL * EMBED_SIZEOF(unsigned long long),
                            .dst = one,
                            .bytes = 3ULL * EMBED_SIZEOF(unsigned long long)});
    *args->place = (Position){one[0], one[1]};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * EMBED_SIZEOF(CliView),
                            .src = view,
                            .bytes = EMBED_SIZEOF(CliView)});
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
