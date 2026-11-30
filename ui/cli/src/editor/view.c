// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// view.c: the editor's view of a stored text. One cell holds the views, which only a job of the views reads and
// writes. A view reads the text's lines in jobs of the documents, and edits it through cli_document_edit, one edit a
// time. Each edit goes into
// a step with the text it took out. Thus an undo of the step writes that text back over what it put in.
//
// A column is in UTF-16 units, as the text's lines are in the store. The call reads the pointer's cell into a column,
// with tabs set to their stops.
#include "view.h"
#include "../command_line/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "../command_line/job_ring.h"
#include "embed_types.h"

#include "../../../../includes/regexp/regexp.h"
#include "../code/symbols.h"
#include "../command_line/command_line.h"
#include "../command_line/pool.h"
#include "../plugins/plugins.h"
#include "../remote/remote_views.h"
#include "../servers/servers_internal.h"
#include "../text/edits.h"
#include "../text/json_tree.h"
#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "pages.h"
#include "view_edits.h"
#include "vim.h"

#define CLI_VIEW_PAIRS 16u
#define CLI_VIEW_QUOTES 8u
#define CLI_VIEW_PATTERN 512u
// the bytes a language's comment mark takes at max
#define CLI_VIEW_COMMENT 16u
// the steps Shrink Selection can take back; past them the oldest goes
#define CLI_VIEW_GROWN 32u
// An edit as the view makes it, one temporary cell with its texts after it. It holds the span it replaced, and where
// the text it put in ends. Last, that text and the text it took out
typedef struct
{
    CliPosition from;
    CliPosition to;
    CliPosition end;
    char *put;
    unsigned long long append_length;
    char *consumed;
    unsigned long long consumed_length;
} CliViewEdit;
// An edit as its step keeps it, one movable cell with its texts after it. It holds the span it replaced, and where the
// text it put in ends. Then the lengths of that text and of the text it took out, and the step's edits before and
// after it. The text put in follows the record, with its zero, and the text taken out follows that
typedef struct
{
    CliPosition from;
    CliPosition to;
    CliPosition end;
    unsigned long long append_length;
    unsigned long long consumed_length;
    const CarcerMovableEntry *before;
    const CarcerMovableEntry *after;
} CliViewEditKept;
// A step: its first and last edits, how many, the type of edit it holds and the time of its last write. Last, where
// the cursor and the anchor were before it and after it
typedef struct
{
    const CarcerMovableEntry *first;
    const CarcerMovableEntry *last;
    unsigned int edits;
    unsigned int type;
    unsigned long long at_ms;
    CliPosition cursor_before;
    CliPosition anchor_before;
    CliPosition cursor_after;
    CliPosition anchor_after;
} CliViewStep;
// A fold closed: the line it opens on, displayed, and the last line it hides
typedef struct
{
    unsigned long long first;
    unsigned long long last;
} CliViewFold;
// The places of a frame's lists from the frame's start: the rows, the folds, the matches and the column offsets. Last,
// find's query, and the bytes of the rows' text and the closers
typedef struct
{
    unsigned long long row;
    unsigned long long fold;
    unsigned long long match;
    unsigned long long column_offset;
    unsigned long long query;
    unsigned long long bytes;
} ViewFrameLayout;

// A view. It holds the key of its text, and the path of its file, which names its language. Then the whole path the
// view gave its language server, empty for none, and whether the text changed since the server last heard. Then
// whether the pages hold the text, its lines read through them.
//
// Then the language's pairs, each an opener and its closer, and its quotes. Then its pattern of a line that opens a
// block, and its comment marks, as its plugin names them, in units. Then its top, its first cell column, and the max
// cells of any line it showed, rows and columns.
//
// Then the cursor and the anchor, and the column the cursor keeps as it moves up and down, in cells. Then the
// selections Expand Selection grew from, each its cursor and its anchor, how many, and the selection it last made.
// Then the indentation, and the frames written.
//
// Then the steps, in a movable cell of their own, with how many the cell keeps and how many of them the view did. The
// steps past the done ones are the undone steps. Then the folds closed, in a movable cell of their own in the order of
// their first lines, with how many and the work state.
//
// Then find: whether its bar is open, and whether the keys are its own. Its query lies in a movable cell of its own, in
// units, with its length, the work state and where its cursor is. Then whether it seeks a pattern, with case and whole
// words, and whether it must find the matches anew. The matches are each a line, a from and a to column, in a movable
// cell sized to them. Then how many, and the current one, -1 for none.
//
// Then the table's characters where the file is a table, as its plugin defines them for the file extension. The
// delimiter character separates a line into fields, and the quote character encloses a field, each 0 for none. Then
// the width in cells of each column, a list of max field widths in a movable cell, and the column count.
//
// Then the line read last, its units in a cell of the view's own, with its work state and which line it is. Then
// whether the view knows it. The view reads a line's units once for the moves along it. Then whether its close waits on
// a second press, and whether its text changed.
//
// Then the bracket pair at the cursor as of the last read: whether the view knows it, and whether a pair is there. Then
// the cursor, the text's serial and the count of the text's states at that read, and the pair. A frame reads the pair
// again only where one of those three moved.
//
// Last, the view's last frame, in a movable cell the view keeps, with its bytes and the cell's capacity. Then the
// places of its lists in it. A reader reads the frame into a buffer of its own call
typedef struct
{
    int used;
    int closing;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    char served[CLI_PATH_MAX_LEN];
    int changed;
    int paged;
    unsigned int pair_open[CLI_VIEW_PAIRS];
    unsigned int pair_close[CLI_VIEW_PAIRS];
    unsigned int pairs;
    unsigned int quote[CLI_VIEW_QUOTES];
    unsigned int quotes;
    char indent_after[CLI_VIEW_PATTERN];
    char comment_line[CLI_VIEW_COMMENT];
    char comment_open[CLI_VIEW_COMMENT];
    char comment_close[CLI_VIEW_COMMENT];
    int find_open;
    int find_focus;
    const CarcerMovableEntry *find_query;
    unsigned long long find_length;
    unsigned long long find_capacity;
    unsigned long long find_at;
    int find_regex;
    int find_case;
    int find_word;
    int find_stale;
    const CarcerMovableEntry *match;
    unsigned long long matches;
    long long current;
    unsigned long long top;
    unsigned long long left;
    unsigned long long widest;
    unsigned int rows;
    unsigned int columns;
    CliPosition cursor;
    CliPosition anchor;
    unsigned long long goal;
    int goal_saved;
    CliPosition grown[CLI_VIEW_GROWN][2];
    unsigned int grown_count;
    CliPosition grown_cursor;
    CliPosition grown_anchor;
    CliIndent indent;
    unsigned int table;
    unsigned int table_quote;
    const CarcerMovableEntry *column_width;
    const CarcerMovableEntry *column_set;
    unsigned int column_count;
    unsigned long long seq;
    const CarcerMovableEntry *step;
    unsigned int steps;
    unsigned int steps_capacity;
    unsigned int done;
    const CarcerMovableEntry *save_point;
    int save_point_lost;
    const CarcerMovableEntry *fold;
    unsigned int folds;
    unsigned int folds_capacity;
    const CarcerMovableEntry *line_units;
    unsigned long long units_capacity;
    unsigned long long line_length;
    unsigned long long line_cached;
    int line_known;
    int pair_known;
    int pair_found;
    CliPosition pair_cursor;
    unsigned long long pair_serial;
    unsigned int pair_states;
    CliPosition pair[2];
    const CarcerMovableEntry *frame;
    unsigned long long frame_bytes;
    unsigned long long frame_capacity;
    ViewFrameLayout frame_layout;
    unsigned int place;
} CliView;
// The rows a frame shows: their line numbers and, for a paged text's lines read, their texts, in one cell; and how many
typedef struct
{
    unsigned long long *number;
    const char **text;
    unsigned long long count;
} CliViewRows;
// A fold of the text that opens on one of a frame's rows: its first line, and the last it hides. Last, whether it
// shows the line it closes on
typedef struct
{
    unsigned long long first;
    unsigned long long last;
    int displayed;
} CliViewFoldSeen;
// The folds among a frame's rows as the search finds them: the rows, the folds seen, one a row at max, and how many
typedef struct
{
    const CliViewRows *displayed;
    CliViewFoldSeen *seen;
    unsigned long long count;
} CliViewFoldsSeen;
// The size of the views table, the max edits a step holds before it closes, and the types of edit. Then the lines the
// pair search reads about the cursor each way, and the work state for the state the first of them starts in. Last,
// the max pairs and quotes a language has, and the work state for its pattern of a line that opens a block
#define CLI_VIEWS 64u
// the columns a frame cuts its rows at while nothing gave the view its size
#define CLI_VIEW_UNSIZED_COLUMNS 256ULL
#define CLI_VIEW_STEP_EDITS 256u
// The max of each list a view keeps. The view takes each list's movable cell once at its max, but for the steps' cell,
// which grows with its steps
#define CLI_VIEW_FOLDS 65536u
#define CLI_VIEW_TABLE_COLUMNS 256u
#define CLI_VIEW_STEPS 4096u
// the steps the steps' cell holds when a view's first edit takes it; it doubles from there up to CLI_VIEW_STEPS
#define CLI_VIEW_STEPS_FIRST 16u
#define CLI_VIEW_UNITS_MIN 256ULL
#define CLI_VIEW_FIND_UNITS 65536ULL
#define CLI_VIEW_PAIR_LINES 3000ULL
#define CLI_VIEW_STATE 1024u
// the matches find saves at max
#define CLI_VIEW_MATCHES 100000ULL
#define CLI_VIEW_TYPE_NONE 0u
#define CLI_VIEW_TYPE_TYPE 1u
#define CLI_VIEW_TYPE_SPACE 2u
#define CLI_VIEW_TYPE_DELETE 3u
#define CLI_VIEW_TYPE_DELETE_FORWARD 4u

// The views table: CLI_VIEWS records in one movable cell, taken once as the first view opens. A read copies a record
// by value into a copy that carries its place. The work goes through a pointer, and a write puts the copy back where
// the work changes it. A copy goes back before a call that reaches the table under the same key, and reads again
// after it
static const CarcerMovableEntry *s_views;

// The jobs of the views, on a claim and job ring of their own
static CliJobRing s_view_jobs = CLI_JOB_RING_INIT(s_view_jobs);

// `run` with `context` run as one job of the views
static void cli_view_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_view_jobs, run, context);
}
// the place of the view displayed and of the one displayed before it, each -1 for none
static int s_displayed = -1;
static int s_last = -1;
// whether the frames carry sticky rows
static int s_sticky = 1;
// what watches the views, NULL for none
static const CliViewWatcher *s_watcher;

// The cell position of a line scanned unit by unit: the cell index of the next unit, and the index of its table field.
// Last, whether a quote is open, and the cell offset of the current field
typedef struct
{
    unsigned long long cell;
    unsigned long long offset;
    unsigned int field;
    int quoted;
} ViewCellPosition;

typedef struct ViewPairRead ViewPairRead;

typedef struct
{
    ViewCellPosition *position;
    const char *key;
    const char *name;
    const char *required;
    CliViewFold *hide_timer;
    struct ViewMatchesFound *found;
    CliView *view;
    CliView *copy;
    unsigned int from_u32;
    const CliJson *json;
    unsigned int node;
    char *mark;
    unsigned long long capacity;
    const CliView *view_read;
    unsigned long long line;
    unsigned long long count;
    unsigned long long top;
    unsigned long long max;
    unsigned long long first;
    unsigned long long last;
    const CliEdit *edit;
    const char *text;
    unsigned long long size;
    unsigned short *units;
    unsigned long long units_u64;
    unsigned long long col;
    unsigned long long cell;
    unsigned int unit;
    CliPosition place;
    CliPosition one;
    CliPosition other;
    CliPosition *from_pointer;
    CliPosition *to_pointer;
    int extend;
    int saved;
    long long by;
    unsigned long long more;
    const unsigned short *units_read;
    unsigned long long from_u64;
    unsigned long long to_u64;
    int forward;
    int mod;
    int shift;
    int alt;
    int exact;
    const CliEdit *const *edits;
    const unsigned int *counts;
    VerbaLinea *err_msg;
    CliPosition from;
    CliPosition to;
    unsigned long long bytes;
    VerbaLinea *out;
    unsigned long long append_bytes;
    unsigned long long append_spans;
    CliViewEdit *made;
    unsigned int type;
    unsigned long long length;
    CliPosition cursor;
    CliPosition anchor;
    unsigned int open;
    unsigned int close;
    int quoted;
    unsigned int character;
    CliPosition *pair;
    unsigned long long *from_u64s;
    unsigned long long *to_u64s;
    unsigned long long *first_pointer;
    unsigned long long *last_pointer;
    CliPosition end;
    int after;
    int up;
    int deeper;
    int below;
    const unsigned long long *start;
    unsigned int *order;
    unsigned int *work;
    unsigned int count_u32;
    int (*compare)(const CliCompareCfg *args);
    int descending;
    int unique;
    int upper;
    unsigned int mode;
    int *reserved;
    int *mod_pointer;
    int *shift_pointer;
    int *alt_pointer;
    const char *supplied;
    const CliViewInput *input;
    const CliViewRows *displayed;
    const CliViewFoldsSeen *folds;
    unsigned long long otherwise;
    unsigned int colors;
    int *any;
    unsigned long long start_value;
    unsigned long long width;
    unsigned long long name_u64;
    unsigned int flat;
    unsigned int tab;
    char byte;
    unsigned long long (*table)[2];
    unsigned long long at;
    CliViewRows *rows_out;
    CliViewFrame *frame;
    const CliViewFrame *frame_read;
    int tabs;
    int marked;
    int selected;
    CliPosition *cursor_pointer;
    CliPosition *anchor_pointer;
    unsigned long long *sticky;
    const CarcerMovableEntry *entry;
    const CarcerMovableEntry *before;
    unsigned int at_u32;
    int index;
    char *key_out;
    const CliViewEditKept *retained;
    int put;
    const CliViewEdit *made_read;
    ViewPairRead *read;
    const ViewPairRead *pair_one;
    const ViewPairRead *pair_other;
    unsigned long long serial;
    unsigned int states;
    unsigned long long reach;
    unsigned long long *capacity_pointer;
} ViewCtx;

// A view's lists live in movable cells, which the mover sorts down. A read copies a record by value, and a write puts
// it back. `count` records of `size` bytes copied from `cell` into a temporary cell, NULL where there are none or no
// cell is there. The caller gives the copy back
static void *view_cell_copy(const ViewCtx *args)
{
    if ((args->entry == NULL) || (args->count == 0ULL))
    {
        return NULL;
    }
    void *const copy = g_platform_guard->temporary_buf_alloc(args->count * args->size, g_cli_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .dst = copy, .bytes = args->count * args->size});
    }
    return copy;
}

// a list's cell taken once at its max, `bytes`, where none is: 1, or 0 where no cell is there to take
static int view_cell_taken(const CarcerMovableEntry **cell, unsigned long long bytes)
{
    if (*cell == NULL)
    {
        *cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_views_owner);
    }
    return *cell != NULL;
}

// whether the record at `at` holds an open view
static int view_record_used(const ViewCtx *args)
{
    int used = 0;
    if ((s_views != NULL) && (args->at_u32 < CLI_VIEWS))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_views,
            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, used),
            .dst = &used,
            .bytes = sizeof(used)});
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
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, path),
                            .dst = &first,
                            .bytes = sizeof(first)});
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

// the key of the view at `at` into `key_out`, sized for CLI_NAME_MAX_LEN: 1, or 0 where no view is there
static int view_record_key(const ViewCtx *args)
{
    if (!EMBED_CALL(view_record_used, ViewCtx, .at_u32 = args->at_u32))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = ((unsigned long long)args->at_u32 * sizeof(CliView)) + offsetof(CliView, key),
                            .dst = args->key_out,
                            .bytes = CLI_NAME_MAX_LEN});
    return 1;
}

// A kept edit's text put in, where `put` is 1, else the text it took out, copied with its zero into a temporary cell.
// Returns the cell, or NULL where no cell is there to take. The caller gives it back
static char *view_edit_text_copy(const ViewCtx *args)
{
    const unsigned long long length = args->put ? args->retained->append_length : args->retained->consumed_length;
    const unsigned long long offset =
        sizeof(*args->retained) + (args->put ? 0ULL : args->retained->append_length + 1ULL);
    char *const copy = g_platform_guard->temporary_buf_alloc(length + 1ULL, g_cli_views_owner);
    if (copy != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->entry, .offset = offset, .dst = copy, .bytes = length + 1ULL});
    }
    return copy;
}

// the edits of the step at `at` given back, their cells released from the first to the last; a save point among them
// goes
static void view_step_edits_released(const ViewCtx *args)
{
    CliViewStep step = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)args->at_u32 * sizeof(step),
                            .dst = &step,
                            .bytes = sizeof(step)});
    for (const CarcerMovableEntry *edit = step.first; edit != NULL;)
    {
        CliViewEditKept retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        args->view->save_point_lost = args->view->save_point_lost || (edit == args->view->save_point);
        (void)g_platform_guard->movable_buf_release(edit, g_cli_views_owner);
        edit = retained.after;
    }
}

// a view's cells given back as it closes or opens anew: its steps, folds, query and matches, and its line cell
static void view_cells_released(const ViewCtx *args)
{
    (void)g_platform_guard->movable_buf_release(args->view->step, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->fold, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->find_query, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->match, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->line_units, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_width, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->column_set, g_cli_views_owner);
    (void)g_platform_guard->movable_buf_release(args->view->frame, g_cli_views_owner);
    args->view->frame = NULL;
    args->view->frame_bytes = 0ULL;
    args->view->frame_capacity = 0ULL;
}

// The units of the line read last copied into a temporary cell with a zero unit after them, NULL where no cell is
// there. The caller gives the copy back
static unsigned short *view_units_copy(const ViewCtx *args)
{
    unsigned short *const copy =
        g_platform_guard->temporary_buf_alloc((args->view_read->line_length + 1ULL) * sizeof(*copy), g_cli_views_owner);
    if (copy == NULL)
    {
        return NULL;
    }
    if (args->view_read->line_length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->view_read->line_units, .dst = copy, .bytes = args->view_read->line_length * sizeof(*copy)});
    }
    copy[args->view_read->line_length] = 0u;
    return copy;
}

// the place of the view open under `key`, or CLI_VIEWS where none is
EMBED_INLINE unsigned int view_place_of(const ViewCtx *args)
{
    char key[CLI_NAME_MAX_LEN];
    for (unsigned int at = 0u; (s_views != NULL) && (args->key != NULL) && (at < CLI_VIEWS); at += 1u)
    {
        if (EMBED_CALL(view_record_key, ViewCtx, .at_u32 = at, .key_out = key) &&
            cellul.eq(&(CatenaFinitaCfg){.src = key, .other = args->key, .cap = CLI_NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return CLI_VIEWS;
}

// the view open under `key` read into `copy`: the copy, or NULL where none is open under it
EMBED_INLINE CliView *view_get(const ViewCtx *args)
{
    const unsigned int at = EMBED_CALL(view_place_of, ViewCtx, .key = args->key);
    if (at == CLI_VIEWS)
    {
        return NULL;
    }
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_views,
                                                                 .offset = (unsigned long long)at * sizeof(CliView),
                                                                 .dst = args->copy,
                                                                 .bytes = sizeof(CliView)});
    args->copy->place = at;
    return args->copy;
}

// whether a key's own name is `required`
EMBED_INLINE int view_by_name(const ViewCtx *args)
{
    return cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = args->required, .cap = 64ULL});
}

EMBED_INLINE void view_steps_cut(const ViewCtx *args)
{
    for (unsigned int at = args->from_u32; at < args->view->steps; at += 1u)
    {
        EMBED_CALL(view_step_edits_released, ViewCtx, .view = args->view, .at_u32 = at);
    }
    args->view->steps = (args->from_u32 < args->view->steps) ? args->from_u32 : args->view->steps;
    args->view->done = (args->view->done < args->view->steps) ? args->view->done : args->view->steps;
}

// A language's plugin sought among the plugins: its id, and the view that gets its pairs, quotes and pattern
typedef struct
{
    const char *id;
    CliView *view;
} CliViewPluginNeedle;

// the first character of the string node `node` as a unit, 0 where the node is no string or it is empty
EMBED_INLINE unsigned int view_character_get(const ViewCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = node, .length_pointer = &length);
    unsigned long long consumed = 0ULL;
    return ((text != NULL) && (length != 0ULL)) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                             .size = length, .at = 0ULL, .length = &consumed)
                                                : 0u;
}

// a comment's mark read off the string at `node` of the plugin's tree into `mark`, sized for `capacity`, empty where
// none
EMBED_INLINE void view_comment_read(const ViewCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = node, .length_pointer = &length);
    VerbaLinea line = {args->mark, args->capacity, 0ULL};
    mmgr_line_put_n(&line, (text != NULL) ? text : "", (text != NULL) ? length : 0ULL);
    if (mmgr_line_finish(&line) == 0ULL)
    {
        args->mark[0] = '\0';
    }
}

// The brackets a language pairs, the array at `node` of the plugin's `json`, each two characters, an opener and its
// closer. They go among the view's, and the round, square and curly brackets go where the plugin gives none
EMBED_INLINE void view_pairs_read(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliJson *const json = args->json;
    view->pairs = 0u;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->node,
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
        const char *const text =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = json, .array = args->node, .index = at),
                       .length_pointer = &length);
        unsigned long long consumed = 0ULL;
        const unsigned int open = ((text != NULL) && (length != 0ULL))
                                      ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = length,
                                                   .at = 0ULL, .length = &consumed)
                                      : 0u;
        const unsigned int close = ((open != 0u) && (consumed < length))
                                       ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = length,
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
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = path, .cap = CLI_PATH_MAX_LEN});
    const unsigned long long name = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path,
                                               .at = length, .set = "/\\");
    const unsigned long long dot =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = path, .at = length, .set = ".");
    if ((dot <= name) || (dot >= length))
    {
        return;
    }
    char extension[CLI_NAME_MAX_LEN];
    (void)EMBED_CALL(cli_text_out_capacity.lowered_into, CliTextOutCapacityCfg, .text = path + dot,
                     .out_capacity = extension, .capacity = sizeof(extension));
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                           .json_read = args->json, .object = args->node, .name = extension);
    unsigned long long characters = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = member, .length_pointer = &characters);
    if ((text == NULL) || (characters == 0ULL))
    {
        return;
    }
    unsigned long long consumed = 0ULL;
    view->table = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text, .size = characters, .at = 0ULL,
                             .length = &consumed);
    view->table_quote = (consumed < characters) ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = text,
                                                             .size = characters, .at = consumed, .length = &consumed)
                                                : 0u;
}

// the node of the view's plugin's tree that the dotted key `key` reaches, CLI_JSON_NONE where it reaches none
EMBED_INLINE unsigned int view_setting(const CliPlugin *plugin, const char *key)
{
    return EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = plugin->json,
                      .node = plugin->root, .key = key);
}

// The pairs, quotes and pattern of the plugin read into the view, from the settings the plugins module keeps for it.
// Where the plugin names none, the defaults apply: the brackets, the two quotes, and the pattern of an opener at a
// line's end
static void view_plugin_read(const CliEachPluginCfg *args)
{
    CliViewPluginNeedle *const needle = args->context;
    CliView *const view = needle->view;
    const CliPlugin *const plugin = args->plugin;
    if (plugin->json == NULL)
    {
        return;
    }
    const CliJson *const json = plugin->json;
    const unsigned int pairs = view_setting(plugin, "pairs");
    const unsigned int quotes = view_setting(plugin, "quotes");
    const unsigned int after = view_setting(plugin, "indentAfter");
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_line, .capacity = sizeof(view->comment_line),
               .json = json, .node = view_setting(plugin, "comments.line"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_open, .capacity = sizeof(view->comment_open),
               .json = json, .node = view_setting(plugin, "comments.block.0"));
    EMBED_CALL(view_comment_read, ViewCtx, .mark = view->comment_close, .capacity = sizeof(view->comment_close),
               .json = json, .node = view_setting(plugin, "comments.block.1"));
    view->quotes = 0u;
    EMBED_CALL(view_pairs_read, ViewCtx, .view = view, .json = json, .node = pairs);
    EMBED_CALL(view_table_read, ViewCtx, .view = view, .json = json, .node = view_setting(plugin, "delimiters"));
    if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = quotes,
                   .type = CFG_JSON_ARRAY))
    {
        for (unsigned int at = 0u; (at < json->node[quotes].count) && (view->quotes < CLI_VIEW_QUOTES); at += 1u)
        {
            const unsigned int quote =
                EMBED_CALL(view_character_get, ViewCtx, .json = json,
                           .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                              .json_read = json, .array = quotes, .index = at));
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
    VerbaLinea pattern = {view->indent_after, sizeof(view->indent_after), 0ULL};
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                        .json_read = json, .node = after, .length_pointer = &length);
    if (text != NULL)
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
    char id[CLI_NAME_MAX_LEN];
    const int named = EMBED_CALL(cli_plugins_languages_path.language_for, CliPluginsLanguagesPathCfg,
                                 .path = args->view->path, .id_out = id);
    if (named)
    {
        CliViewPluginNeedle needle = {id, args->view};
        (void)EMBED_CALL(cli_plugins_settings_of_table.of, CliPluginsSettingsOfCfg, .id = id, .each = view_plugin_read,
                         .context = &needle);
    }
}

EMBED_INLINE void view_column_measure_all(const ViewCtx *args);

static int cli_view_open_run(const CliViewCfg *args)
{
    const char *key = args->key;
    const char *path = args->path;
    CliDocumentMarks marks;
    if (!cli_document_marks(key, &marks))
    {
        return 0;
    }
    const int paged = marks.paged;
    // the table taken once at its max as the first view opens, each record zero
    if (s_views == NULL)
    {
        CliView zero;
        memor.set(&(MemoriaCfg){.dst = &zero, .val = 0, .bytes = sizeof(zero)});
        if (!view_cell_taken(&s_views, CLI_VIEWS * sizeof(zero)))
        {
            return 0;
        }
        for (unsigned int at = 0u; at < CLI_VIEWS; at += 1u)
        {
            zero.place = at;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)(&zero)->place * sizeof(CliView),
                                    .src = &zero,
                                    .bytes = sizeof(CliView)});
        }
    }
    CliView copy;
    CliView *view = EMBED_CALL(view_get, ViewCtx, .key = key, .copy = &copy);
    unsigned int place = CLI_VIEWS;
    if (view != NULL)
    {
        EMBED_CALL(view_steps_cut, ViewCtx, .view = view, .from_u32 = 0u);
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
    memor.set(&(MemoriaCfg){.dst = view, .val = 0, .bytes = sizeof(*view)});
    view->place = place;
    view->used = 1;
    VerbaLinea named = {view->key, sizeof(view->key), 0ULL};
    mmgr_line_put(&named, key);
    (void)mmgr_line_finish(&named);
    VerbaLinea pathed = {view->path, sizeof(view->path), 0ULL};
    mmgr_line_put(&pathed, path);
    (void)mmgr_line_finish(&pathed);
    view->rows = 1u;
    view->paged = paged;
    EMBED_CALL(cli_editorconfig.indent, CliEditorconfigCfg, .path = path, .indent = &view->indent);
    EMBED_CALL(view_language_read, ViewCtx, .view = view);
    EMBED_CALL(view_column_measure_all, ViewCtx, .view = view);
    // the record is in the table before the watcher reads the views
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    if ((s_watcher != NULL) && (s_watcher->opened != NULL))
    {
        s_watcher->opened(view->key, view->path);
    }
    return 1;
}

// One call of cli_view_open as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
    int result;
} CliViewsJobViewOpen;

// the job of cli_view_open, run by the thread that holds the claim of the views
static void cli_view_open_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewOpen *const call = (CliViewsJobViewOpen *)context;
    call->result = cli_view_open_run(call->args);
}

int cli_view_open(const CliViewCfg *args)
{
    CliViewsJobViewOpen call = {args, 0};
    cli_view_run(cli_view_open_job, &call);
    return call.result;
}

void cli_view_watch(const CliViewAtCfg *args)
{
    s_watcher = args->watcher;
}

// On the view thread: every answer the pair workers pushed popped and its cell given back (view_pair_answers_taken)
static void view_pair_answers_taken(void);

static void cli_view_close_run(const CliViewCfg *args)
{
    // An answer of a pair ask that landed before the close holds a cell of the views' owner until a take of it. A
    // closed document leaves none behind
    view_pair_answers_taken();
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view != NULL) && (s_watcher != NULL) && (s_watcher->closing != NULL))
    {
        s_watcher->closing(view->key);
    }
    if (view != NULL)
    {
        EMBED_CALL(cli_vim_view.close, CliVimCfg, .key = view->key);
        EMBED_CALL(view_steps_cut, ViewCtx, .view = view, .from_u32 = 0u);
        EMBED_CALL(view_cells_released, ViewCtx, .view = view);
        // The views after it move up a place, and the table stays in the order the views opened. A view's place is far
        // inside what an int counts
        const int closed = (int)view->place;
        const unsigned int count = view_records_count();
        for (unsigned int at = (unsigned int)closed + 1u; at < count; at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)at * sizeof(CliView),
                                    .dst = &copy,
                                    .bytes = sizeof(CliView)});
            (&copy)->place = at;
            copy.place = at - 1u;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = s_views,
                                    .offset = (unsigned long long)(&copy)->place * sizeof(CliView),
                                    .src = &copy,
                                    .bytes = sizeof(CliView)});
        }
        memor.set(&(MemoriaCfg){.dst = &copy, .val = 0, .bytes = sizeof(copy)});
        copy.place = count - 1u;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)(&copy)->place * sizeof(CliView),
                                .src = &copy,
                                .bytes = sizeof(CliView)});
        s_last = (s_last == closed) ? -1 : (s_last - ((s_last > closed) ? 1 : 0));
        if (s_displayed == closed)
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

// One call of cli_view_close as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCfg *args;
} CliViewsJobViewClose;

// the job of cli_view_close, run by the thread that holds the claim of the views
static void cli_view_close_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewClose *const call = (CliViewsJobViewClose *)context;
    cli_view_close_run(call->args);
}

void cli_view_close(const CliViewCfg *args)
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

// One call of cli_view_count as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    unsigned int result;
} CliViewsJobViewCount;

// the job of cli_view_count, run by the thread that holds the claim of the views
static void cli_view_count_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCount *const call = (CliViewsJobViewCount *)context;
    call->result = cli_view_count_run();
}

unsigned int cli_view_count(void)
{
    CliViewsJobViewCount call = {0};
    cli_view_run(cli_view_count_job, &call);
    return call.result;
}

static int cli_view_key_run(const CliViewAtCfg *args)
{
    return EMBED_CALL(view_record_key, ViewCtx, .at_u32 = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at),
                      .key_out = args->key_out);
}

// One call of cli_view_key as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewKey;

// the job of cli_view_key, run by the thread that holds the claim of the views
static void cli_view_key_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewKey *const call = (CliViewsJobViewKey *)context;
    call->result = cli_view_key_run(call->args);
}

int cli_view_key(const CliViewAtCfg *args)
{
    CliViewsJobViewKey call = {args, 0};
    cli_view_run(cli_view_key_job, &call);
    return call.result;
}

int cli_view_path_at(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place == CLI_VIEWS)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, path),
                            .dst = args->path_out,
                            .bytes = CLI_PATH_MAX_LEN});
    return 1;
}

static const char *cli_view_name_at_run(const CliViewAtCfg *args)
{
    if (!cli_view_path_at(&(CliViewAtCfg){.at = args->at, .path_out = args->path_out}))
    {
        return NULL;
    }
    return args->path_out +
           EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path_out,
                      .at = cellul.len(&(CatenaFinitaCfg){.src = args->path_out, .cap = CLI_PATH_MAX_LEN}),
                      .set = "/\\");
}

// One call of cli_view_name_at as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    const char *result;
} CliViewsJobViewNameAt;

// the job of cli_view_name_at, run by the thread that holds the claim of the views
static void cli_view_name_at_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewNameAt *const call = (CliViewsJobViewNameAt *)context;
    call->result = cli_view_name_at_run(call->args);
}

const char *cli_view_name_at(const CliViewAtCfg *args)
{
    CliViewsJobViewNameAt call = {args, NULL};
    cli_view_run(cli_view_name_at_job, &call);
    return call.result;
}

static int cli_view_displayed_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_displayed);
}

// One call of cli_view_displayed as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewDisplayed;

// the job of cli_view_displayed, run by the thread that holds the claim of the views
static void cli_view_displayed_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewDisplayed *const call = (CliViewsJobViewDisplayed *)context;
    call->result = cli_view_displayed_run();
}

int cli_view_displayed(void)
{
    CliViewsJobViewDisplayed call = {-1};
    cli_view_run(cli_view_displayed_job, &call);
    return call.result;
}

static int cli_view_last_run(void)
{
    return EMBED_CALL(view_tab_at, ViewCtx, .index = s_last);
}

// One call of cli_view_last as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    int result;
} CliViewsJobViewLast;

// the job of cli_view_last, run by the thread that holds the claim of the views
static void cli_view_last_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewLast *const call = (CliViewsJobViewLast *)context;
    call->result = cli_view_last_run();
}

int cli_view_last(void)
{
    CliViewsJobViewLast call = {-1};
    cli_view_run(cli_view_last_job, &call);
    return call.result;
}

static void cli_view_show_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        // a view's place is far inside what an int counts
        s_last = ((s_displayed >= 0) && (s_displayed != (int)place)) ? s_displayed : s_last;
        s_displayed = (int)place;
    }
}

// One call of cli_view_show as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewShow;

// the job of cli_view_show, run by the thread that holds the claim of the views
static void cli_view_show_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewShow *const call = (CliViewsJobViewShow *)context;
    cli_view_show_run(call->args);
}

void cli_view_show(const CliViewAtCfg *args)
{
    CliViewsJobViewShow call = {args};
    cli_view_run(cli_view_show_job, &call);
}

static int cli_view_closing_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    int closing = 0;
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, closing),
                                .dst = &closing,
                                .bytes = sizeof(closing)});
    }
    return closing;
}

// One call of cli_view_closing as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    int result;
} CliViewsJobViewClosing;

// the job of cli_view_closing, run by the thread that holds the claim of the views
static void cli_view_closing_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewClosing *const call = (CliViewsJobViewClosing *)context;
    call->result = cli_view_closing_run(call->args);
}

int cli_view_closing(const CliViewAtCfg *args)
{
    CliViewsJobViewClosing call = {args, 0};
    cli_view_run(cli_view_closing_job, &call);
    return call.result;
}

static void cli_view_closing_set_run(const CliViewAtCfg *args)
{
    const unsigned int place = EMBED_CALL(view_tab_place, ViewCtx, .tab = args->at);
    if (place != CLI_VIEWS)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = ((unsigned long long)place * sizeof(CliView)) + offsetof(CliView, closing),
                                .src = &args->closing,
                                .bytes = sizeof(args->closing)});
    }
}

// One call of cli_view_closing_set as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
} CliViewsJobViewClosingSet;

// the job of cli_view_closing_set, run by the thread that holds the claim of the views
static void cli_view_closing_set_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewClosingSet *const call = (CliViewsJobViewClosingSet *)context;
    cli_view_closing_set_run(call->args);
}

void cli_view_closing_set(const CliViewAtCfg *args)
{
    CliViewsJobViewClosingSet call = {args};
    cli_view_run(cli_view_closing_set_job, &call);
}

int cli_view_sticky(void)
{
    return s_sticky;
}

void cli_view_sticky_set(const CliViewAtCfg *args)
{
    s_sticky = args->on ? 1 : 0;
}

// the width Fill Paragraph fills to, in cells; 0 for the view's own columns
static unsigned long long s_fill_columns;

unsigned long long cli_view_fill(void)
{
    return s_fill_columns;
}

void cli_view_fill_set(const CliViewAtCfg *args)
{
    s_fill_columns = args->columns;
}

// the text's lines: how many, as far as the pages' index read for a paged text
EMBED_INLINE unsigned long long view_lines(const ViewCtx *args)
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

// `line` where no closed fold hides it. Else, up, the first line of the fold that hides it. Down, the line after the
// last it hides, or the last line on display where none follows
EMBED_INLINE unsigned long long view_displayed_up(const ViewCtx *args)
{
    unsigned long long line = args->line;
    CliViewFold hide_timer;
    while (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = args->view_read, .line = line, .hide_timer = &hide_timer))
    {
        line = hide_timer.first;
    }
    return line;
}

EMBED_INLINE unsigned long long view_displayed_down(const ViewCtx *args)
{
    unsigned long long line = args->line;
    const unsigned long long lines = view_lines(args);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    CliViewFold hide_timer;
    while (EMBED_CALL(view_hide_timer, ViewCtx, .view_read = args->view_read, .line = line, .hide_timer = &hide_timer))
    {
        if (hide_timer.last >= last)
        {
            return EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view_read, .line = last);
        }
        line = hide_timer.last + 1ULL;
    }
    return (line > last) ? EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view_read, .line = last) : line;
}

// the line `count` lines displayed below `line`, the last displayed where fewer follow; and the one `count` lines
// displayed above it, the first where fewer lead
EMBED_INLINE unsigned long long view_down(const ViewCtx *args)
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

EMBED_INLINE unsigned long long view_up(const ViewCtx *args)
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
    CliView *const view = args->context;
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
EMBED_INLINE void view_folds_refresh(const ViewCtx *args)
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
EMBED_INLINE void view_folds_edit(const ViewCtx *args)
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
EMBED_INLINE unsigned long long view_units_get(const ViewCtx *args)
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
            if (count + 2ULL > args->capacity)
            {
                break;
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
            g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        }
        g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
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
            g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        }
    }
}

// a line's length in units, and the unit at `col` of it, 0 past the line's end
EMBED_INLINE unsigned long long view_length(const ViewCtx *args)
{
    view_line_read(args);
    return args->view->line_length;
}

EMBED_INLINE unsigned int view_unit(const ViewCtx *args)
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
EMBED_INLINE unsigned int view_tab(const ViewCtx *args)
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
EMBED_INLINE unsigned long long view_column_width(const ViewCtx *args)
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

// `position` moved past the unit `unit` of a line. A table's quote character toggles the quoted state and takes one
// cell. The delimiter character, outside a quoted field, ends the field, and the next field begins at its column
// offset. That offset is the sum of the previous offset, the previous column's width and one cell for the delimiter.
// Where the offset is less than the current cell, the field begins at the next cell.
//
// A tab character moves to the next multiple of the tab width. Any other unit takes one cell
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
        position->cell += 1ULL;
    }
}

// The cell index of the unit at `col` of `line`, with tab characters at tab stops and table fields at their column
// offsets. Then the unit column at the cell index `cell`, the line length where the cell is past the end
EMBED_INLINE unsigned long long view_cell_get(const ViewCtx *args)
{
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
    for (unsigned long long at = 0ULL; at < args->col; at += 1ULL)
    {
        EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = args->view, .position = &position, .tab = tab,
                   .unit = EMBED_CALL(view_unit, ViewCtx, .view = args->view, .line = args->line, .col = at));
    }
    return position.cell;
}

EMBED_INLINE unsigned long long view_col_at(const ViewCtx *args)
{
    const unsigned int tab = EMBED_CALL(view_tab, ViewCtx, .view_read = args->view);
    const unsigned long long length = view_length(args);
    ViewCellPosition position = {0ULL, 0ULL, 0u, 0};
    unsigned long long at = 0ULL;
    while (at < length)
    {
        const unsigned long long before = position.cell;
        EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = args->view, .position = &position, .tab = tab,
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
            width += 1ULL;
        }
    }
}

// The column widths measured over the lines of `displayed`, and an edit to a line in view widens its columns. The
// first measure takes the list of widths once at its max size
EMBED_INLINE void view_column_width_update(const ViewCtx *args)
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
EMBED_INLINE void view_column_measure_all(const ViewCtx *args)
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
EMBED_INLINE const CarcerMovableEntry *view_table_map_alloc(const ViewCtx *args)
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
                EMBED_CALL(view_cell_position_increment, ViewCtx, .view_read = view, .position = &position, .tab = tab,
                           .unit = unit);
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
EMBED_INLINE int view_word_unit(const ViewCtx *args)
{
    return (args->unit == '_') || EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit);
}

EMBED_INLINE int view_blank_unit(const ViewCtx *args)
{
    return (args->unit == ' ') || (args->unit == '\t');
}

// The place a character left of `place`, the end of the line on display before it at a line's start. Then a character
// right, the start of the line on display after it at a line's end
EMBED_INLINE CliPosition view_leave(const ViewCtx *args)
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

EMBED_INLINE CliPosition view_right(const ViewCtx *args)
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
EMBED_INLINE CliPosition view_word_leave(const ViewCtx *args)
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

EMBED_INLINE CliPosition view_word_right(const ViewCtx *args)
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
EMBED_INLINE unsigned long long view_first_character(const ViewCtx *args)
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
EMBED_INLINE int view_before(const ViewCtx *args)
{
    return (args->one.line < args->other.line) ||
           ((args->one.line == args->other.line) && (args->one.col < args->other.col));
}

// the selection's ends in order, `from` first
EMBED_INLINE void view_selection(const ViewCtx *args)
{
    CliPosition *from = args->from_pointer;
    CliPosition *to = args->to_pointer;
    const int anchored =
        EMBED_CALL(view_before, ViewCtx, .one = args->view_read->anchor, .other = args->view_read->cursor);
    *from = anchored ? args->view_read->anchor : args->view_read->cursor;
    *to = anchored ? args->view_read->cursor : args->view_read->anchor;
}

EMBED_INLINE int view_select(const ViewCtx *args)
{
    return (args->view_read->cursor.line != args->view_read->anchor.line) ||
           (args->view_read->cursor.col != args->view_read->anchor.col);
}

// The view moved until the cursor is in it: the top among the lines on display. The first cell column moves until the
// cursor's cell lies between it and the last column the view shows. A view with no size yet keeps its column
EMBED_INLINE void view_follow_across(const ViewCtx *args)
{
    CliView *const view = args->view;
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

EMBED_INLINE void view_follow(const ViewCtx *args)
{
    EMBED_CALL(view_follow_across, ViewCtx, .view = args->view);
    const unsigned int rows = (args->view->rows != 0u) ? args->view->rows : 1u;
    args->view->top = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view, .line = args->view->top);
    if (args->view->cursor.line < args->view->top)
    {
        args->view->top =
            EMBED_CALL(view_displayed_up, ViewCtx, .view_read = args->view, .line = args->view->cursor.line);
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
EMBED_INLINE void view_move(const ViewCtx *args)
{
    args->view->cursor = args->place;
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

// the cursor moved `by` lines displayed up or down, in the column it saves
EMBED_INLINE void view_vertical(const ViewCtx *args)
{
    if (!args->view->goal_saved)
    {
        args->view->goal = EMBED_CALL(view_cell_get, ViewCtx, .view = args->view, .line = args->view->cursor.line,
                                      .col = args->view->cursor.col);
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
}

// the query's cell, taken once at CLI_VIEW_FIND_UNITS, given `more` units past its length: 1, or 0 where no cell is
// there or they do not fit
EMBED_INLINE int view_query_capacity(const ViewCtx *args)
{
    if (!view_cell_taken(&args->view->find_query, CLI_VIEW_FIND_UNITS * sizeof(unsigned short)))
    {
        return 0;
    }
    args->view->find_capacity = CLI_VIEW_FIND_UNITS;
    return (args->view->find_length + args->more) <= CLI_VIEW_FIND_UNITS;
}

// the query's units from `from` to before `to` moved to `at`: those after the cut or the insertion put where they
// are after it
EMBED_INLINE void view_query_moved(const ViewCtx *args)
{
    const unsigned long long count = args->to_u64 - args->from_u64;
    unsigned short *const moved =
        EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view->find_query, .count = count, .size = sizeof(*moved));
    if (moved == NULL)
    {
        return;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->view->find_query,
                                                                  .offset = args->at * sizeof(*moved),
                                                                  .src = moved,
                                                                  .bytes = count * sizeof(*moved)});
    g_platform_guard->persistent_buf_release(moved, g_cli_views_owner);
}

// `count` units put into the query at its cursor, which moves past them. Then the units from `from` to before `to`
// taken out of it, the cursor at `from`. Each makes the matches stale
EMBED_INLINE void view_query_append(const ViewCtx *args)
{
    if ((args->count == 0ULL) || !EMBED_CALL(view_query_capacity, ViewCtx, .view = args->view, .more = args->count))
    {
        return;
    }
    EMBED_CALL(view_query_moved, ViewCtx, .view = args->view, .from_u64 = args->view->find_at,
               .to_u64 = args->view->find_length, .at = args->view->find_at + args->count);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->view->find_query,
                            .offset = args->view->find_at * sizeof(*args->units_read),
                            .src = args->units_read,
                            .bytes = args->count * sizeof(*args->units_read)});
    args->view->find_length += args->count;
    args->view->find_at += args->count;
    args->view->find_stale = 1;
}

EMBED_INLINE void view_query_cut(const ViewCtx *args)
{
    EMBED_CALL(view_query_moved, ViewCtx, .view = args->view, .from_u64 = args->to_u64,
               .to_u64 = args->view->find_length, .at = args->from_u64);
    args->view->find_length -= args->to_u64 - args->from_u64;
    args->view->find_at = args->from_u64;
    args->view->find_stale = 1;
}

// the query's units copied into a temporary cell, NULL where it is empty or no cell is there; the caller gives the
// copy back
EMBED_INLINE unsigned short *view_query_copy(const ViewCtx *args)
{
    return EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view_read->find_query,
                      .count = args->view_read->find_length, .size = sizeof(unsigned short));
}

// the matches copied into a temporary cell, NULL where there are none or no cell is there; the caller gives the copy
// back
EMBED_INLINE unsigned long long (*view_matches_copy(const ViewCtx *args))[3]
{
    return EMBED_CALL(view_cell_copy, ViewCtx, .entry = args->view_read->match, .count = args->view_read->matches,
                      .size = 3ULL * sizeof(unsigned long long));
}

// The matches as a search finds them, in a temporary cell of the max. Each is a line, a from and a to column, and then
// how many
typedef struct ViewMatchesFound
{
    unsigned long long (*match)[3];
    unsigned long long count;
} ViewMatchesFound;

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
    g_platform_guard->persistent_buf_release(match, g_cli_views_owner);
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
    if (units == NULL)
    {
        return;
    }
    const unsigned long long query_capacity = (args->view->find_length * 4ULL) + 1ULL;
    char *const query = g_platform_guard->temporary_buf_alloc(query_capacity, g_cli_views_owner);
    if (query == NULL)
    {
        g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        return;
    }
    VerbaLinea line = {query, query_capacity, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &line, .units = units,
               .count = args->view->find_length);
    (void)mmgr_line_finish(&line);
    g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
    const CliDocNeedle needle = {query, args->view->find_regex, args->view->find_case, args->view->find_word};
    char error_text[256];
    VerbaLinea why = {error_text, sizeof(error_text), 0ULL};
    // The matches written as text, a paged text's through the pages and a text in the store by the store. They read
    // back into a temporary cell of the max, then go into the view's matches cell, taken once at max
    const unsigned long long capacity = CLI_VIEW_MATCHES * 24ULL;
    char *const cell = g_platform_guard->temporary_buf_alloc(capacity, g_cli_views_owner);
    ViewMatchesFound found = {NULL, 0ULL};
    found.match = (cell != NULL) ? g_platform_guard->temporary_buf_alloc(CLI_VIEW_MATCHES * sizeof(*found.match),
                                                                         g_cli_views_owner)
                                 : NULL;
    if (found.match != NULL)
    {
        VerbaLinea out = {cell, capacity, 0ULL};
        const int written =
            args->view->paged
                ? EMBED_CALL(cli_pages_out_err_msg_needle.find, CliPagesOutErrMsgNeedleCfg, .key = args->view->key,
                             .needle = &needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why)
                : EMBED_CALL(cli_document_out_needle.find, CliDocumentOutNeedleCfg, .key = args->view->key,
                             .needle = &needle, .max = CLI_VIEW_MATCHES, .out = &out, .err_msg = &why);
        if (written && mmgr_line_ok(&out))
        {
            EMBED_CALL(view_matches_read, ViewCtx, .found = &found, .text = cell, .size = out.at);
        }
        if ((found.count != 0ULL) && view_cell_taken(&args->view->match, CLI_VIEW_MATCHES * sizeof(*found.match)))
        {
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = args->view->match, .src = found.match, .bytes = found.count * sizeof(*found.match)});
            args->view->matches = found.count;
        }
    }
    g_platform_guard->persistent_buf_release(found.match, g_cli_views_owner);
    g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
    g_platform_guard->persistent_buf_release(query, g_cli_views_owner);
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
    g_platform_guard->persistent_buf_release(match, g_cli_views_owner);
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = end, .extend = 1, .saved = 0);
}

// find opened, the keys its own, a selection on one line its query; and closed
EMBED_INLINE void view_find_open(const ViewCtx *args)
{
    args->view->find_open = 1;
    args->view->find_focus = 1;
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
            g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        }
    }
    args->view->find_at = args->view->find_length;
    args->view->find_stale = 1;
}

EMBED_INLINE void view_find_close(const ViewCtx *args)
{
    args->view->find_open = 0;
    args->view->find_focus = 0;
}

EMBED_INLINE int view_find_toggle_key(const ViewCtx *args);
EMBED_INLINE int view_find_query_key(const ViewCtx *args);

// A key taken by find where its bar is open or the key opens it. Mod+F opens it or gives it the keys, F3 seeks the
// query again, and Escape closes it. With the keys its own, Enter seeks the next match and Shift+Enter the one before.
// Left, Right, Home, End, Backspace and Delete edit the query. Alt+C, Alt+W and Alt+R turn its case, whole words and
// pattern on and off. Returns 1 where the key was find's
EMBED_INLINE int view_find_key(const ViewCtx *args)
{
    if (args->mod && !args->alt && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "F"))
    {
        if (args->view->find_open)
        {
            args->view->find_focus = 1;
            args->view->find_at = args->view->find_length;
        }
        else
        {
            view_find_open(args);
        }
        return 1;
    }
    if (!args->mod && !args->alt && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "F3"))
    {
        if (args->view->find_length != 0ULL)
        {
            EMBED_CALL(view_find_step, ViewCtx, .view = args->view, .forward = !args->shift);
        }
        else
        {
            view_find_open(args);
        }
        return 1;
    }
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
    return EMBED_CALL(view_find_query_key, ViewCtx, .view = args->view, .name = args->name, .shift = args->shift);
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

// A key while find's query has the keys. Enter seeks the next match, and Shift+Enter the one before. Left, Right, Home,
// End, Backspace and Delete edit the query. Returns 1 where the key was one of them
EMBED_INLINE int view_find_query_key(const ViewCtx *args)
{
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Enter"))
    {
        EMBED_CALL(view_find_step, ViewCtx, .view = args->view, .forward = !args->shift);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left"))
    {
        args->view->find_at -= (args->view->find_at > 0ULL) ? 1ULL : 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right"))
    {
        args->view->find_at += (args->view->find_at < args->view->find_length) ? 1ULL : 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Home"))
    {
        args->view->find_at = 0ULL;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "End"))
    {
        args->view->find_at = args->view->find_length;
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace"))
    {
        if (args->view->find_at > 0ULL)
        {
            EMBED_CALL(view_query_cut, ViewCtx, .view = args->view, .from_u64 = args->view->find_at - 1ULL,
                       .to_u64 = args->view->find_at);
        }
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Delete"))
    {
        if (args->view->find_at < args->view->find_length)
        {
            EMBED_CALL(view_query_cut, ViewCtx, .view = args->view, .from_u64 = args->view->find_at,
                       .to_u64 = args->view->find_at + 1ULL);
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
EMBED_INLINE int view_fold(const ViewCtx *args)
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

EMBED_INLINE int view_unfolded(const ViewCtx *args)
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
EMBED_INLINE unsigned long long view_span_bytes(const ViewCtx *args)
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
EMBED_INLINE CliPosition view_position_end(const ViewCtx *args)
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

EMBED_INLINE void view_span_write(const ViewCtx *args);

// One cell for an edit of the span from `from` to `to`, at the exact size it takes. It holds the edit, and work state
// for the text to put in, `append_bytes` bytes and `append_spans` times what the span holds. The text the span holds
// comes after that work state. Returns the cell, or NULL with why given
EMBED_INLINE CliViewEdit *view_edit_cell(const ViewCtx *args)
{
    const unsigned long long consumed_capacity = view_span_bytes(args);
    const unsigned long long append_capacity = args->append_bytes + (args->append_spans * consumed_capacity);
    CliViewEdit *const made = g_platform_guard->temporary_buf_alloc(
        sizeof(CliViewEdit) + append_capacity + 1ULL + consumed_capacity + 1ULL, g_cli_views_owner);
    if (made == NULL)
    {
        mmgr_line_put(args->err_msg, "not enough memory for the edit");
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
    const CliViewEditKept retained = {args->made_read->from,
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
        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &retained, .bytes = sizeof(CliViewEditKept)});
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
// It joins the last step where it is of the same type and came within CLI_VIEW_JOINED milliseconds. The cursor and the
// anchor go after the text written. Returns 1, or 0 with why given and the cell given back
static int view_edit_cell_write(const ViewCtx *args)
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
        g_platform_guard->persistent_buf_release(args->made, g_cli_views_owner);
        return 0;
    }
    args->made->end = EMBED_CALL(view_position_end, ViewCtx, .from = args->made->from, .text = args->made->put,
                                 .bytes = args->made->append_length);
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
    const int joined = (args->view->steps != 0u) && (type != CLI_VIEW_TYPE_NONE) && (step.type == type) &&
                       (now - step.at_ms <= CLI_VIEW_JOINED) && (step.edits < CLI_VIEW_STEP_EDITS);
    if (!joined && !view_steps_room(args))
    {
        g_platform_guard->persistent_buf_release(args->made, g_cli_views_owner);
        mmgr_line_put(args->err_msg, "not enough memory for the undo steps");
        return 0;
    }
    const CarcerMovableEntry *const retained =
        EMBED_CALL(view_edit_published, ViewCtx, .made_read = args->made, .before = joined ? step.last : NULL);
    if (retained == NULL)
    {
        g_platform_guard->persistent_buf_release(args->made, g_cli_views_owner);
        mmgr_line_put(args->err_msg, "not enough memory for the edit");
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
        CliViewEditKept last = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = step.last, .offset = 0ULL, .dst = &last, .bytes = sizeof(last)});
        last.after = retained;
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = step.last, .offset = 0ULL, .src = &last, .bytes = sizeof(CliViewEditKept)});
    }
    step.first = (step.first != NULL) ? step.first : retained;
    step.last = retained;
    step.edits += 1u;
    step.at_ms = now;
    args->view->done = args->view->steps;
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = args->made->end, .extend = 0, .saved = 0);
    step.cursor_after = args->view->cursor;
    step.anchor_after = args->view->anchor;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->view->step,
                            .offset = (unsigned long long)(args->view->steps - 1u) * sizeof(CliViewStep),
                            .src = &step,
                            .bytes = sizeof(CliViewStep)});
    g_platform_guard->persistent_buf_release(args->made, g_cli_views_owner);
    return 1;
}

// `length` bytes of `text` written over the span from `from` to `to`, as view_edit_cell_write writes them: 1, or 0
// with why given
EMBED_INLINE int view_edit(const ViewCtx *args)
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
EMBED_INLINE int view_undone(const ViewCtx *args)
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
        CliViewEditKept retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        char *const consumed = EMBED_CALL(view_edit_text_copy, ViewCtx, .entry = edit, .retained = &retained, .put = 0);
        if (consumed == NULL)
        {
            mmgr_line_put(args->err_msg, "not enough memory for the text of the edit");
            return 0;
        }
        const CliEdit back = {retained.from, retained.end, consumed, retained.consumed_length};
        const CliEdit *const edits[1] = {&back};
        const unsigned int counts[1] = {1u};
        const int written = EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                                       .err_msg = args->err_msg);
        g_platform_guard->persistent_buf_release(consumed, g_cli_views_owner);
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
    view_follow(args);
    return 1;
}

EMBED_INLINE int view_redone(const ViewCtx *args)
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
        CliViewEditKept retained = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = edit, .offset = 0ULL, .dst = &retained, .bytes = sizeof(retained)});
        char *const put = EMBED_CALL(view_edit_text_copy, ViewCtx, .entry = edit, .retained = &retained, .put = 1);
        if (put == NULL)
        {
            mmgr_line_put(args->err_msg, "not enough memory for the text of the edit");
            return 0;
        }
        const CliEdit again = {retained.from, retained.to, put, retained.append_length};
        const CliEdit *const edits[1] = {&again};
        const unsigned int counts[1] = {1u};
        const int written = EMBED_CALL(view_write, ViewCtx, .view = args->view, .edits = edits, .counts = counts,
                                       .err_msg = args->err_msg);
        g_platform_guard->persistent_buf_release(put, g_cli_views_owner);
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
    view_follow(args);
    return 1;
}

// the selection written over with `length` bytes of `text`, or the text put at the cursor where no selection is
EMBED_INLINE int view_type(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &from, .to_pointer = &to);
    return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = args->text,
                      .length = args->length, .type = args->type, .err_msg = args->err_msg);
}

// the cursor and the anchor put where an edit leaves them, and the last step done keeps them for redo to put back
EMBED_INLINE void view_settle(const ViewCtx *args)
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
        g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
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
    g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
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
    g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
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
EMBED_INLINE int view_newline(const ViewCtx *args)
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
EMBED_INLINE int view_backspace(const ViewCtx *args)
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
EMBED_INLINE int view_delete(const ViewCtx *args)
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
EMBED_INLINE int view_on_tab(const ViewCtx *args)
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
EMBED_INLINE void view_span_write(const ViewCtx *args)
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
            g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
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
        mmgr_line_put(args->err_msg, "not enough memory for the word wrap");
        return 0;
    }
    VerbaLinea wrapped = {cell, capacity + args->length + 8ULL, 0ULL};
    mmgr_line_put_n(&wrapped, args->text, args->length);
    EMBED_CALL(view_span_write, ViewCtx, .view = args->view, .from = from, .to = args->to, .out = &wrapped);
    EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &wrapped,
               .character = args->character);
    const int written = EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = args->to, .text = cell,
                                   .length = wrapped.at, .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
    g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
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
EMBED_INLINE int view_character_type(const ViewCtx *args)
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

EMBED_INLINE int view_pair(const ViewCtx *args);
EMBED_INLINE int view_word_span(const ViewCtx *args);

// the lines the selection covers; a selection that ends at a later line's start leaves that line out
EMBED_INLINE void view_lines_cover(const ViewCtx *args)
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
EMBED_INLINE CliPosition view_position_map(const ViewCtx *args)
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
        g_platform_guard->persistent_buf_release(args->made, g_cli_views_owner);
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
EMBED_INLINE int view_cell_replace(const ViewCtx *args)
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
static int view_lines_join(const ViewCtx *args)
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
static int view_lines_fill(const ViewCtx *args)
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
    const unsigned long long width = (s_fill_columns != 0ULL) ? s_fill_columns : args->view->columns;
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
EMBED_INLINE int view_lines_copy(const ViewCtx *args)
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
EMBED_INLINE int view_lines_delete(const ViewCtx *args)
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
EMBED_INLINE int view_lines_comment(const ViewCtx *args)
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
        g_platform_guard->persistent_buf_release(made, g_cli_views_owner);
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
EMBED_INLINE int view_block_comment(const ViewCtx *args)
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
EMBED_INLINE int view_line_insert(const ViewCtx *args)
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
EMBED_INLINE void view_line_select(const ViewCtx *args)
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

// Each byte's first rank in the collation: a blank, then an ASCII mark in the order that a collation of the root locale
// orders them. Then a digit, then a character whatever its case. A byte past ASCII comes past them all
static const unsigned short s_view_ranks[256] = {
    1000u, 1001u, 1002u, 1003u, 1004u, 1005u, 1006u, 1007u, 1008u, 1u,    1010u, 1011u, 1012u, 1013u, 1014u, 1015u,
    1016u, 1017u, 1018u, 1019u, 1020u, 1021u, 1022u, 1023u, 1024u, 1025u, 1026u, 1027u, 1028u, 1029u, 1030u, 1031u,
    1u,    7u,    11u,   23u,   33u,   24u,   22u,   10u,   12u,   13u,   19u,   27u,   4u,    3u,    9u,    20u,
    148u,  149u,  150u,  151u,  152u,  153u,  154u,  155u,  156u,  157u,  6u,    5u,    28u,   29u,   30u,   8u,
    18u,   397u,  398u,  399u,  400u,  401u,  402u,  403u,  404u,  405u,  406u,  407u,  408u,  409u,  410u,  411u,
    412u,  413u,  414u,  415u,  416u,  417u,  418u,  419u,  420u,  421u,  422u,  14u,   21u,   15u,   26u,   2u,
    25u,   397u,  398u,  399u,  400u,  401u,  402u,  403u,  404u,  405u,  406u,  407u,  408u,  409u,  410u,  411u,
    412u,  413u,  414u,  415u,  416u,  417u,  418u,  419u,  420u,  421u,  422u,  16u,   31u,   17u,   32u,   1127u,
    1128u, 1129u, 1130u, 1131u, 1132u, 1133u, 1134u, 1135u, 1136u, 1137u, 1138u, 1139u, 1140u, 1141u, 1142u, 1143u,
    1144u, 1145u, 1146u, 1147u, 1148u, 1149u, 1150u, 1151u, 1152u, 1153u, 1154u, 1155u, 1156u, 1157u, 1158u, 1159u,
    1160u, 1161u, 1162u, 1163u, 1164u, 1165u, 1166u, 1167u, 1168u, 1169u, 1170u, 1171u, 1172u, 1173u, 1174u, 1175u,
    1176u, 1177u, 1178u, 1179u, 1180u, 1181u, 1182u, 1183u, 1184u, 1185u, 1186u, 1187u, 1188u, 1189u, 1190u, 1191u,
    1192u, 1193u, 1194u, 1195u, 1196u, 1197u, 1198u, 1199u, 1200u, 1201u, 1202u, 1203u, 1204u, 1205u, 1206u, 1207u,
    1208u, 1209u, 1210u, 1211u, 1212u, 1213u, 1214u, 1215u, 1216u, 1217u, 1218u, 1219u, 1220u, 1221u, 1222u, 1223u,
    1224u, 1225u, 1226u, 1227u, 1228u, 1229u, 1230u, 1231u, 1232u, 1233u, 1234u, 1235u, 1236u, 1237u, 1238u, 1239u,
    1240u, 1241u, 1242u, 1243u, 1244u, 1245u, 1246u, 1247u, 1248u, 1249u, 1250u, 1251u, 1252u, 1253u, 1254u, 1255u,
};

// The runs of digits at `from_u64s` in `text`, `size` bytes, and at `to_u64s` in `supplied`, `length` bytes. They
// compare as the numbers they write, without their leading zeros, and each place moves past its run. Returns -1 or 1
// where the first is less or more, 0 where they are equal
EMBED_INLINE int view_numbers_compared(const ViewCtx *args)
{
    const char *const one = args->text;
    const char *const other = args->supplied;
    unsigned long long left = *args->from_u64s;
    unsigned long long right = *args->to_u64s;
    unsigned long long a_end = left;
    unsigned long long b_end = right;
    // each number's digits, then its leading zeros with its last digit kept
    a_end += (a_end < args->size)
                 ? cellul.span(&(CatenaFinitaCfg){.src = &one[a_end], .cap = args->size - a_end, .other = "0123456789"})
                 : 0ULL;
    b_end +=
        (b_end < args->length)
            ? cellul.span(&(CatenaFinitaCfg){.src = &other[b_end], .cap = args->length - b_end, .other = "0123456789"})
            : 0ULL;
    left += ((left + 1ULL) < a_end)
                ? cellul.span(&(CatenaFinitaCfg){.src = &one[left], .cap = (a_end - left) - 1ULL, .other = "0"})
                : 0ULL;
    right += ((right + 1ULL) < b_end)
                 ? cellul.span(&(CatenaFinitaCfg){.src = &other[right], .cap = (b_end - right) - 1ULL, .other = "0"})
                 : 0ULL;
    *args->from_u64s = a_end;
    *args->to_u64s = b_end;
    if (a_end - left != b_end - right)
    {
        return (a_end - left < b_end - right) ? -1 : 1;
    }
    const embed_iword digits =
        memor.cmp(&(MemoriaCfg){.src = one + left, .other = other + right, .bytes = a_end - left});
    if (digits == 0)
    {
        return 0;
    }
    return (digits < 0) ? -1 : 1;
}

// two lines level but for case: a small character, the greater byte, first
EMBED_INLINE int view_case_compared(const ViewCtx *args)
{
    const unsigned long long shorter = (args->size < args->length) ? args->size : args->length;
    const unsigned long long differs = cellul.diff(&(CatenaFinitaCfg){
        .src = args->text, .cap = (size_t)shorter, .other = args->supplied, .other_cap = (size_t)shorter});
    if (differs < shorter)
    {
        return ((unsigned char)args->text[differs] > (unsigned char)args->supplied[differs]) ? -1 : 1;
    }
    return 0;
}

// Two lines as the numeric collator orders them: by rank, and a run of digits by the number it writes. Where those are
// level, a small character comes before its capital. Returns below 0, 0 or above 0
static int view_lines_collated(const CliCompareCfg *args)
{
    const char *other = args->other;
    unsigned long long left = 0ULL;
    unsigned long long right = 0ULL;
    while ((left < args->one_length) && (right < args->other_length))
    {
        const unsigned char a = (unsigned char)args->one[left];
        const unsigned char b = (unsigned char)other[right];
        if (((unsigned int)(a - '0') < 10u) && ((unsigned int)(b - '0') < 10u))
        {
            const int numbers =
                EMBED_CALL(view_numbers_compared, ViewCtx, .text = args->one, .size = args->one_length,
                           .supplied = other, .length = args->other_length, .from_u64s = &left, .to_u64s = &right);
            if (numbers != 0)
            {
                return numbers;
            }
            continue;
        }
        if (s_view_ranks[a] != s_view_ranks[b])
        {
            return (s_view_ranks[a] < s_view_ranks[b]) ? -1 : 1;
        }
        left += 1ULL;
        right += 1ULL;
    }
    if ((left < args->one_length) || (right < args->other_length))
    {
        return (left < args->one_length) ? 1 : -1;
    }
    return EMBED_CALL(view_case_compared, ViewCtx, .text = args->one, .size = args->one_length, .supplied = other,
                      .length = args->other_length);
}

// two lines by their bytes
static int view_lines_bytes(const CliCompareCfg *args)
{
    const char *other = args->other;
    const unsigned long long shorter = (args->one_length < args->other_length) ? args->one_length : args->other_length;
    const embed_iword bytes = memor.cmp(&(MemoriaCfg){.src = args->one, .other = other, .bytes = shorter});
    if (bytes != 0)
    {
        return (bytes < 0) ? -1 : 1;
    }
    if (args->one_length == args->other_length)
    {
        return 0;
    }
    return (args->one_length < args->other_length) ? -1 : 1;
}

// one pass of the merge sort: each two runs of `width` lines in `order` merged into `work`, and level ones keep their
// order
EMBED_INLINE void view_lines_merge_pass(const ViewCtx *args)
{
    const unsigned int *const from = args->order;
    unsigned int *const into = args->work;
    // the width of a pass is below the count of lines, which an unsigned int counts
    const unsigned int width = (unsigned int)args->width;
    for (unsigned int first = 0u; first < args->count_u32; first += 2u * width)
    {
        const unsigned int middle = (first + width < args->count_u32) ? first + width : args->count_u32;
        const unsigned int end = (first + (2u * width) < args->count_u32) ? first + (2u * width) : args->count_u32;
        unsigned int left = first;
        unsigned int right = middle;
        for (unsigned int at = first; at < end; at += 1u)
        {
            int take_left = left < middle;
            if (take_left && (right < end))
            {
                const unsigned int one = from[left];
                const unsigned int other = from[right];
                const int compared = EMBED_CALL(args->compare, CliCompareCfg, .one = args->text + args->start[one],
                                                .one_length = args->start[one + 1u] - args->start[one] - 1ULL,
                                                .other = args->text + args->start[other],
                                                .other_length = args->start[other + 1u] - args->start[other] - 1ULL);
                take_left = (args->descending ? -compared : compared) <= 0;
            }
            into[at] = take_left ? from[left] : from[right];
            left += take_left ? 1u : 0u;
            right += take_left ? 0u : 1u;
        }
    }
}

// The `count` lines of `text`, each at its `start` and ending a byte before the next. Their numbers in `order` go
// through a merge sort by `compare`, or its reverse with `descending`, and level ones keep their order. `work` is a
// table of as many
EMBED_INLINE void view_lines_merge(const ViewCtx *args)
{
    unsigned int *from = args->order;
    unsigned int *into = args->work;
    for (unsigned int width = 1u; width < args->count_u32; width *= 2u)
    {
        EMBED_CALL(view_lines_merge_pass, ViewCtx, .order = from, .work = into, .width = width,
                   .count_u32 = args->count_u32, .compare = args->compare, .text = args->text, .start = args->start,
                   .descending = args->descending);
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
        EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = (CliPosition){first, 0ULL},
                   .to = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    const unsigned long long table = (((unsigned long long)count + 1ULL) * sizeof(unsigned long long)) +
                                     ((unsigned long long)count * ((2ULL * sizeof(unsigned int)) + 1ULL));
    unsigned long long *const start =
        (made != NULL) ? g_platform_guard->temporary_buf_alloc(table, g_cli_views_owner) : NULL;
    if (start == NULL)
    {
        g_platform_guard->persistent_buf_release(made, g_cli_views_owner);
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
    for (unsigned long long at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed,
                                            .at = 0ULL, .size = size, .set = "\n");
         at < size; at = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = consumed,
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
            if (EMBED_CALL(view_lines_bytes, CliCompareCfg, .one = consumed + start[one],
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
    g_platform_guard->persistent_buf_release(start, g_cli_views_owner);
    return EMBED_CALL(view_cell_replace, ViewCtx, .view = args->view, .made = made, .err_msg = args->err_msg);
}

// whether a unit is a small character of a run of Latin-1, Greek or Cyrillic whose capitals are 0x20 before its small
// characters
EMBED_INLINE int view_unit_small(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return (((unit) < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)(unit)})) ||
           ((unit >= 0xe0u) && (unit <= 0xfeu) && (unit != 0xf7u)) ||
           ((unit >= 0x3b1u) && (unit <= 0x3c9u) && (unit != 0x3c2u)) || ((unit >= 0x430u) && (unit <= 0x44fu));
}

// whether a unit is a capital of a run of Latin-1, Greek or Cyrillic whose small characters are 0x20 after its capitals
EMBED_INLINE int view_unit_capital(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    // Explicit cast reads the byte as its code point
    return (((unit) < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)(unit)})) ||
           ((unit >= 0xc0u) && (unit <= 0xdeu) && (unit != 0xd7u)) || ((unit >= 0x391u) && (unit <= 0x3a9u)) ||
           ((unit >= 0x410u) && (unit <= 0x42fu));
}

// A unit of Latin Extended-A, which pairs each capital with the character after it, an even or an odd capital by its
// run. It goes into capitals where `upper`, else into small characters, and any other unit stays as it is
EMBED_INLINE unsigned int view_unit_case_paired(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    const int even_run = ((unit >= 0x100u) && (unit <= 0x137u)) || ((unit >= 0x14au) && (unit <= 0x177u));
    const int odd_run = ((unit >= 0x139u) && (unit <= 0x148u)) || ((unit >= 0x179u) && (unit <= 0x17eu));
    if (!even_run && !odd_run)
    {
        return unit;
    }
    const int capital = even_run ? ((unit & 1u) == 0u) : ((unit & 1u) == 1u);
    if (args->upper && !capital)
    {
        return unit - 1u;
    }
    if (!args->upper && capital)
    {
        return unit + 1u;
    }
    return unit;
}

// A character in its other case: with `upper` its capital, else its small character. This covers the characters of
// ASCII, Latin-1, Latin Extended-A, Greek and Cyrillic, and any other stays as it is. Each stays as many bytes of UTF-8
// as it was
EMBED_INLINE unsigned int view_unit_case(const ViewCtx *args)
{
    const unsigned int unit = args->unit;
    if (args->upper && EMBED_CALL(view_unit_small, ViewCtx, .unit = unit))
    {
        return unit - 0x20u;
    }
    if (!args->upper && EMBED_CALL(view_unit_capital, ViewCtx, .unit = unit))
    {
        return unit + 0x20u;
    }
    if (args->upper && (unit >= 0x450u) && (unit <= 0x45fu))
    {
        return unit - 0x50u;
    }
    if (!args->upper && (unit >= 0x400u) && (unit <= 0x40fu))
    {
        return unit + 0x50u;
    }
    return EMBED_CALL(view_unit_case_paired, ViewCtx, .unit = unit, .upper = args->upper);
}

// whether a unit is a character, and whether it carries a title's word on, a character, a digit or an apostrophe
EMBED_INLINE int view_unit_character(const ViewCtx *args)
{
    // Explicit cast reads the byte as its code point
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit) &&
           !(((args->unit) < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)(args->unit)}));
}

EMBED_INLINE int view_unit_word_on(const ViewCtx *args)
{
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = args->unit) || (args->unit == '\'') ||
           (args->unit == 0x2019u);
}

// the selection, or the word at the cursor, in capitals (`mode` 1), small characters (0) or with each word's first
// character a capital and the rest small (2)
EMBED_INLINE int view_case_change(const ViewCtx *args)
{
    CliPosition from;
    CliPosition to;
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
        from = (CliPosition){args->view->cursor.line, start};
        to = (CliPosition){args->view->cursor.line, end};
    }
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = args->view, .from = from, .to = to,
                                         .append_bytes = 0ULL, .append_spans = 1ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        return 0;
    }
    VerbaLinea cased = {made->put, made->consumed_length + 1ULL, 0ULL};
    int in_word = 0;
    for (unsigned long long at = 0ULL; at < made->consumed_length;)
    {
        unsigned long long bytes = 0ULL;
        const unsigned int unit = EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = made->consumed,
                                             .size = made->consumed_length, .at = at, .length = &bytes);
        at += bytes;
        if (args->mode == 2u)
        {
            const int begins = !in_word && EMBED_CALL(view_unit_character, ViewCtx, .unit = unit);
            in_word = begins || (in_word && EMBED_CALL(view_unit_word_on, ViewCtx, .unit = unit));
            const unsigned int inside_unit =
                in_word ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 0) : unit;
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &cased,
                       .character =
                           begins ? EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = 1) : inside_unit);
        }
        else
        {
            EMBED_CALL(cli_line_character_internal.utf8_append, CliLineLetterCtx, .line = &cased,
                       .character = EMBED_CALL(view_unit_case, ViewCtx, .unit = unit, .upper = args->mode == 1u));
        }
    }
    made->append_length = cased.at;
    const CliPosition cursor = args->view->cursor;
    const CliPosition anchor = args->view->anchor;
    const CliPosition end =
        EMBED_CALL(view_position_end, ViewCtx, .from = from, .text = made->put, .bytes = made->append_length);
    if (!EMBED_CALL(view_edit_cell_write, ViewCtx, .view = args->view, .made = made, .type = CLI_VIEW_TYPE_NONE,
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
    CliPosition pair[2];
    if (EMBED_CALL(view_pair, ViewCtx, .view_read = args->view, .pair = pair))
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (CliPosition){pair[1].line, pair[1].col + 1ULL},
                   .extend = 0, .saved = 0);
    }
}

// the span Expand Selection takes: the tree passes the least first, and the view keeps that one
typedef struct
{
    int found;
    CliSymbolPosition from;
    CliSymbolPosition to;
} CliViewSpan;

static void view_span_save(const CliSpannedCfg *args)
{
    CliSymbolPosition from = args->from;
    CliSymbolPosition to = args->to;
    CliViewSpan *const span = (CliViewSpan *)args->context;
    if (!span->found)
    {
        span->found = 1;
        span->from = from;
        span->to = to;
    }
}

// The read of the spans for Expand Selection. It holds the view, the two ends of the selection and the span it saves.
// It also holds the line for an error and whether the read worked
typedef struct
{
    const CliView *view;
    CliPosition from;
    CliPosition to;
    CliViewSpan span;
    VerbaLinea *err_msg;
    int read;
} ViewGrowRead;

// the spans that hold the selection read off the text the document gives
static void view_grow_spans(const CliEachTextLengthCfg *args)
{
    ViewGrowRead *const grow = (ViewGrowRead *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    grow->read = EMBED_CALL(
        cli_symbols_path_text_size_context_err_msg_from_symbol_position.spans,
        CliSymbolsPathTextSizeContextErrMsgFromSymbolPositionCfg, .path = grow->view->path, .text = args->text,
        .size = args->length,
        .from_symbol_position = (CliSymbolPosition){(unsigned int)grow->from.line, (unsigned int)grow->from.col},
        .to_symbol_position = (CliSymbolPosition){(unsigned int)grow->to.line, (unsigned int)grow->to.col},
        .each_spanned = view_span_save, .context = &grow->span, .err_msg = grow->err_msg);
}

// whether the selection is Expand Selection's last, with a step to take back
EMBED_INLINE int view_still_grow(const ViewCtx *args)
{
    return (args->view_read->grown_count != 0u) &&
           (args->view_read->cursor.line == args->view_read->grown_cursor.line) &&
           (args->view_read->cursor.col == args->view_read->grown_cursor.col) &&
           (args->view_read->anchor.line == args->view_read->grown_anchor.line) &&
           (args->view_read->anchor.col == args->view_read->grown_anchor.col);
}

// The selection grown to the least span the tree reads off the text that holds it and is more than it. The selection
// it grew from stays for Shrink Selection. A paged text is not in memory whole, and has no spans to grow through
static int view_selection_grow(const ViewCtx *args)
{
    ViewGrowRead grow = {args->view, {0ULL, 0ULL}, {0ULL, 0ULL}, {0}, args->err_msg, 1};
    grow.span.found = 0;
    EMBED_CALL(view_selection, ViewCtx, .view_read = args->view, .from_pointer = &grow.from, .to_pointer = &grow.to);
    if (args->view->paged || !EMBED_CALL(cli_document_key.text_each, CliDocumentKeyCfg, .key = args->view->key,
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
        args->view->anchor = (CliPosition){span.from.line, span.from.col};
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = (CliPosition){span.to.line, span.to.col},
                   .extend = 1, .saved = 0);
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
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "select-line"))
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
    else
    {
        return 0;
    }
    return 1;
}

// An Up or Down arrow with Mod or Alt down, taken. With Mod alone, the view scrolls a line, and the cursor stays. With
// Alt alone, the selection's lines move a line, or with Shift they copy. With both, nothing happens, as they add a
// cursor, which the view does not have
EMBED_INLINE void view_vertical_key(const ViewCtx *args)
{
    CliView *const view = args->view;
    const int up = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Up");
    if (args->mod && !args->alt && !args->shift)
    {
        view->top = up ? EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL)
                       : EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = 1ULL);
    }
    else if (args->alt && !args->mod)
    {
        *args->reserved = args->shift
                              ? EMBED_CALL(view_lines_copy, ViewCtx, .view = view, .up = up, .err_msg = args->err_msg)
                              : EMBED_CALL(view_lines_move, ViewCtx, .view = view, .up = up, .err_msg = args->err_msg);
    }
}

// A key with Mod and not Alt down that selects, joins, comments, deletes, indents, jumps or inserts lines, or deletes a
// word, taken. Returns 1, or 0 where it is none of them
EMBED_INLINE int view_mod_line_key(const ViewCtx *args);

// A key's name taken where it runs a line edit, by the keys the page's editor binds them to. Returns 1 with whether the
// view took it into `reserved`, or 0 where the key is none of them
EMBED_INLINE int view_line_key(const ViewCtx *args)
{
    int *reserved = args->reserved;
    const int vertical = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Up") ||
                         EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Down");
    if (vertical && (args->mod || args->alt))
    {
        view_vertical_key(args);
        return 1;
    }
    if (args->alt && args->shift && !args->mod &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Right"))
    {
        *reserved = view_selection_grow(args);
        return 1;
    }
    if (args->alt && args->shift && !args->mod &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Left"))
    {
        view_selection_shrunk(args);
        return 1;
    }
    if (args->mod && !args->alt && view_mod_line_key(args))
    {
        return 1;
    }
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Tab"))
    {
        CliPosition from;
        CliPosition to;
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

EMBED_INLINE int view_mod_line_key(const ViewCtx *args)
{
    int *reserved = args->reserved;
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "L"))
    {
        view_line_select(args);
        return 1;
    }
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "J"))
    {
        *reserved = view_lines_join(args);
        return 1;
    }
    if (!args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "/"))
    {
        return EMBED_CALL(view_command_run, ViewCtx, .view = args->view, .name = "comment", .reserved = reserved,
                          .err_msg = args->err_msg);
    }
    if (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "K"))
    {
        *reserved = view_lines_delete(args);
        return 1;
    }
    if (!args->shift && (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "]") ||
                         EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "[")))
    {
        *reserved = EMBED_CALL(view_lines_indent, ViewCtx, .view = args->view,
                               .deeper = EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "]"),
                               .err_msg = args->err_msg);
        return 1;
    }
    if (args->shift && EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "\\"))
    {
        view_bracket_jump(args);
        return 1;
    }
    if (EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Enter"))
    {
        *reserved =
            EMBED_CALL(view_line_insert, ViewCtx, .view = args->view, .below = !args->shift, .err_msg = args->err_msg);
        return 1;
    }
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Backspace") &&
        (args->view->cursor.col != 0ULL))
    {
        *reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = args->view,
                       .from = EMBED_CALL(view_word_leave, ViewCtx, .view = args->view, .place = args->view->cursor),
                       .to = args->view->cursor, .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE,
                       .err_msg = args->err_msg);
        return 1;
    }
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = args->view) &&
        EMBED_CALL(view_by_name, ViewCtx, .name = args->name, .required = "Delete") &&
        (args->view->cursor.col <
         EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = args->view->cursor.line)))
    {
        *reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = args->view->cursor,
                       .to = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = args->view->cursor),
                       .text = "", .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE_FORWARD, .err_msg = args->err_msg);
        return 1;
    }
    return 0;
}

// a key's name parsed: the modifier keys down into `mod`, `shift` and `alt`, and the key's own name
EMBED_INLINE const char *view_key_read(const ViewCtx *args)
{
    const char *name = args->name;
    int *mod = args->mod_pointer;
    int *shift = args->shift_pointer;
    int *alt = args->alt_pointer;
    *mod = 0;
    *shift = 0;
    *alt = 0;
    for (;;)
    {
        if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Mod+", .bytes = 4u}) == 0)
        {
            *mod = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Shift+", .bytes = 6u}) == 0)
        {
            *shift = 1;
            name += 6;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Alt+", .bytes = 4u}) == 0)
        {
            *alt = 1;
            name += 4;
        }
        else if (memor.cmp(&(MemoriaCfg){.src = name, .other = "Ctrl+", .bytes = 5u}) == 0)
        {
            *mod = 1;
            name += 5;
        }
        else
        {
            return name;
        }
    }
}

// The cursor moved a unit, or with `mod` a word, left, or where `forward` right. Where `shift` is not down, a selection
// collapses to its end that way. Where it is down, the selection grows
EMBED_INLINE void view_key_across(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    CliPosition place;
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
    CliPosition place = {0ULL, 0ULL};
    if (!args->mod)
    {
        const unsigned long long first =
            EMBED_CALL(view_first_character, ViewCtx, .view = view, .line = view->cursor.line);
        place = (CliPosition){view->cursor.line, (view->cursor.col == first) ? 0ULL : first};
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
    const CliPosition place = {line, EMBED_CALL(view_length, ViewCtx, .view = view, .line = line)};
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
    view->top = args->forward ? EMBED_CALL(view_down, ViewCtx, .view_read = view, .line = view->top, .count = by)
                              : EMBED_CALL(view_up, ViewCtx, .view_read = view, .line = view->top, .count = by);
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

// This function reads the start and the length of `line` of the stored text `one` into `start` and `length`
EMBED_INLINE void view_line_place(const CliStoredText *one, unsigned long long line, unsigned long long *start,
                                  unsigned long long *length)
{
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->lines.starts, .offset = line * sizeof(*start), .dst = start, .bytes = sizeof(*start)});
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = one->lines.lengths, .offset = line * sizeof(*length), .dst = length, .bytes = sizeof(*length)});
}

// This function puts the selection on the system's clipboard. Where no selection is, it puts the cursor's line and
// its line end. The clipboard reads each line's span from the text's cell, and puts its own line end between lines. It
// writes the span it put into `from_pointer` and `to_pointer`. It gives 1, or 0 where the clipboard took nothing.
// The read runs as a job of the store
EMBED_INLINE int view_copied_read(const ViewCtx *args)
{
    const CliView *const view = args->view;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = view->key);
    if ((one == NULL) || view->paged || (one->lines.lines == 0u))
    {
        return 0;
    }
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    if (!EMBED_CALL(view_select, ViewCtx, .view_read = view))
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, view->cursor.line, &start, &length);
        from = (CliPosition){view->cursor.line, 0ULL};
        to = ((view->cursor.line + 1ULL) < one->lines.lines) ? (CliPosition){view->cursor.line + 1ULL, 0ULL}
                                                             : (CliPosition){view->cursor.line, length};
    }
    unsigned long long count = 0ULL;
    for (unsigned long long line = from.line; line <= to.line; line += 1ULL)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, line, &start, &length);
        const unsigned long long first = (line == from.line) ? from.col : 0ULL;
        const unsigned long long end = (line == to.line) ? to.col : length;
        count += (end > first) ? (end - first) : 0ULL;
    }
    if (!cli_clipboard_units_take(&(CliClipboardUnitsCtx){.count = count, .breaks = to.line - from.line}))
    {
        return 0;
    }
    for (unsigned long long line = from.line; line <= to.line; line += 1ULL)
    {
        unsigned long long start = 0ULL;
        unsigned long long length = 0ULL;
        view_line_place(one, line, &start, &length);
        const unsigned long long first = (line == from.line) ? from.col : 0ULL;
        const unsigned long long end = (line == to.line) ? to.col : length;
        (void)cli_clipboard_units_append(
            &(CarcerMovableCfg){.cell = one->lines.units,
                                .offset = (start + first) * sizeof(unsigned short),
                                .bytes = ((end > first) ? (end - first) : 0ULL) * sizeof(unsigned short)});
        if (line < to.line)
        {
            (void)cli_clipboard_units_break(&(CliClipboardUnitsCtx){.count = 0ULL});
        }
    }
    *args->from_pointer = from;
    *args->to_pointer = to;
    return cli_clipboard_units_put(&(CliClipboardUnitsCtx){.count = 0ULL});
}

// One read of the view that reads a stored text's record, given to the store as a job: its parameters and its answer
typedef struct
{
    const ViewCtx *args;
    int answer;
} ViewStoreCall;

// the copy, as a job of the store
static void view_copied_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    ViewStoreCall *const call = (ViewStoreCall *)context;
    call->answer = view_copied_read(call->args);
}

EMBED_INLINE int view_copied(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_copied_job, &call);
    return call.answer;
}

// This function puts the clipboard's text in place of the selection, or at the cursor where no selection is. The
// edit's cell takes the text as UTF-8 straight from the clipboard's own memory. It gives 1, or 0 with why given where
// the edit fails.
EMBED_INLINE int view_pasted(const ViewCtx *args)
{
    CliView *const view = args->view;
    unsigned long long count = 0ULL;
    const unsigned short *const units = cli_clipboard_units_open(&(CliClipboardUnitsCtx){.count_out = &count});
    if ((units == NULL) || (count == 0ULL))
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        return 1;
    }
    CliPosition from;
    CliPosition to;
    EMBED_CALL(view_selection, ViewCtx, .view_read = view, .from_pointer = &from, .to_pointer = &to);
    // a UTF-16 unit makes at most 3 bytes of UTF-8, and a pair of them at most 4
    const unsigned long long bytes = 3ULL * count;
    CliViewEdit *const made = EMBED_CALL(view_edit_cell, ViewCtx, .view = view, .from = from, .to = to,
                                         .append_bytes = bytes, .append_spans = 0ULL, .err_msg = args->err_msg);
    if (made == NULL)
    {
        cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
        return 0;
    }
    VerbaLinea put = {made->put, bytes + 1ULL, 0ULL};
    EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &put, .units = units,
               .count = count);
    cli_clipboard_units_close(&(CliClipboardUnitsCtx){.count = 0ULL});
    made->append_length = mmgr_line_finish(&put);
    return EMBED_CALL(view_edit_cell_write, ViewCtx, .view = view, .made = made, .type = CLI_VIEW_TYPE_NONE,
                      .err_msg = args->err_msg);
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
                                .offset = (unsigned long long)args->view->place * sizeof(CliView),
                                .src = args->view,
                                .bytes = sizeof(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.key, CliVimCfg, .key = args->view->key, .name = args->supplied,
                                     .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)args->view->place * sizeof(CliView),
                                .dst = args->view,
                                .bytes = sizeof(CliView)});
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
    const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = args->view);
    const unsigned long long last = (lines != 0ULL) ? lines - 1ULL : 0ULL;
    if (EMBED_CALL(view_find_key, ViewCtx, .view = args->view, .name = name, .mod = mod, .shift = shift, .alt = alt))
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
    if (mod && shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "["))
    {
        (void)EMBED_CALL(view_fold, ViewCtx, .view = args->view, .line = args->view->cursor.line, .exact = 0);
    }
    else if (mod && shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "]"))
    {
        (void)EMBED_CALL(view_unfolded, ViewCtx, .view = args->view, .line = args->view->cursor.line);
    }
    else if (EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Backspace"))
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
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "A"))
    {
        args->view->anchor = (CliPosition){0ULL, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (CliPosition){last, EMBED_CALL(view_length, ViewCtx, .view = args->view, .line = last)},
                   .extend = 1, .saved = 0);
    }
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Z"))
    {
        return shift ? view_redone(args) : view_undone(args);
    }
    else if (mod && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "Y"))
    {
        return view_redone(args);
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "C"))
    {
        CliPosition from;
        CliPosition to;
        (void)EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to);
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "X"))
    {
        CliPosition from;
        CliPosition to;
        if (EMBED_CALL(view_copied, ViewCtx, .view = args->view, .from_pointer = &from, .to_pointer = &to))
        {
            return EMBED_CALL(view_edit, ViewCtx, .view = args->view, .from = from, .to = to, .text = "",
                              .length = 0ULL, .type = CLI_VIEW_TYPE_DELETE, .err_msg = args->err_msg);
        }
    }
    else if (mod && !shift && EMBED_CALL(view_by_name, ViewCtx, .name = name, .required = "V"))
    {
        return EMBED_CALL(view_pasted, ViewCtx, .view = args->view, .err_msg = args->err_msg);
    }
    return 1;
}

// The pointer taken. A press puts the cursor at its cell, a second press takes the word, and a third the line. A drag
// grows the selection. A press in the gutter opens the fold closed on its row's line, or closes the one the text folds
// there
EMBED_INLINE void view_point(const ViewCtx *args)
{
    const unsigned long long line =
        EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = args->view->top, .count = args->input->row);
    const CliPosition place = {
        line, EMBED_CALL(view_col_at, ViewCtx, .view = args->view, .line = line, .cell = args->input->column)};
    if (args->input->pointer == CLI_VIEW_POINTER_UP)
    {
        return;
    }
    if (args->input->gutter)
    {
        if ((args->input->pointer == CLI_VIEW_POINTER_DOWN) &&
            !EMBED_CALL(view_unfolded, ViewCtx, .view = args->view, .line = line))
        {
            (void)EMBED_CALL(view_fold, ViewCtx, .view = args->view, .line = line, .exact = 1);
        }
        return;
    }
    if (args->input->pointer == CLI_VIEW_POINTER_MOVED)
    {
        EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = 1, .saved = 0);
        return;
    }
    if (args->input->clicks >= 3u)
    {
        const unsigned long long below =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view, .line = line, .count = 1ULL);
        args->view->anchor = (CliPosition){line, 0ULL};
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = (below > line) ? (CliPosition){below, 0ULL}
                                           : (CliPosition){line, EMBED_CALL(view_length, ViewCtx, .view = args->view,
                                                                            .line = line)},
                   .extend = 1, .saved = 0);
        return;
    }
    if (args->input->clicks == 2u)
    {
        const CliPosition start =
            EMBED_CALL(view_word_leave, ViewCtx, .view = args->view,
                       .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = place));
        args->view->anchor = (start.line == line) ? start : place;
        EMBED_CALL(view_move, ViewCtx, .view = args->view,
                   .place = EMBED_CALL(view_word_right, ViewCtx, .view = args->view, .place = args->view->anchor),
                   .extend = 1, .saved = 0);
        return;
    }
    EMBED_CALL(view_move, ViewCtx, .view = args->view, .place = place, .extend = args->input->shift, .saved = 0);
}

// Text the input gives, taken. It goes into find's query where find has the focus, a byte a unit at max. Else it goes
// into the text at the cursor. One character goes as a character typed, and a space or more as an edit of its own type.
// Returns 1, or 0 with why given where the edit fails
EMBED_INLINE int view_input_text(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliViewInput *const input = args->input;
    // Vim's keys get the first ask, while find's bar does not have the keys. Vim reaches the table under this key, and
    // the copy goes back to the table before it and reads again after it
    if (!(view->find_open && view->find_focus))
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .src = view,
                                .bytes = sizeof(CliView)});
        const int taken = EMBED_CALL(cli_vim_view.text, CliVimCfg, .key = view->key, .text = input->text,
                                     .length = input->length, .err_msg = args->err_msg);
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_views,
                                .offset = (unsigned long long)view->place * sizeof(CliView),
                                .dst = view,
                                .bytes = sizeof(CliView)});
        view->place = view->place;
        if (taken)
        {
            return 1;
        }
    }
    const int one = (input->length != 0ULL) && (EMBED_CALL(cli_text_size_byte.characters, CliTextSizeByteCfg,
                                                           .text = input->text, .size = input->length) == 1ULL);
    const int blank =
        (input->length != 0ULL) && ((input->text[0] == ' ') || (input->text[0] == '\t') || (input->text[0] == '\n'));
    unsigned int type = CLI_VIEW_TYPE_NONE;
    if (one)
    {
        type = blank ? CLI_VIEW_TYPE_SPACE : CLI_VIEW_TYPE_TYPE;
    }
    unsigned long long consumed = 0ULL;
    const unsigned int character = one ? EMBED_CALL(cli_text_at.character, CliTextAtCfg, .text = input->text,
                                                    .size = input->length, .at = 0ULL, .length = &consumed)
                                       : 0u;
    if (view->find_open && view->find_focus)
    {
        unsigned short *const units =
            g_platform_guard->temporary_buf_alloc((input->length + 1ULL) * sizeof(*units), g_cli_views_owner);
        if (units != NULL)
        {
            EMBED_CALL(view_query_append, ViewCtx, .view = view, .units_read = units,
                       .count = EMBED_CALL(view_units_get, ViewCtx, .text = input->text, .size = input->length,
                                           .units = units, .capacity = input->length + 1ULL));
            g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        }
        return 1;
    }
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

// The input taken by the view `view`, a copy of the record, which the caller writes back. Returns 1 where the view
// keeps the input for itself, 0 where it does not or an edit failed with why into `err_msg`
EMBED_INLINE int view_input_taken(const ViewCtx *args)
{
    CliView *const view = args->view;
    int reserved = 1;
    EMBED_CALL(view_folds_refresh, ViewCtx, .view = view);
    switch (args->input->type)
    {
    case CLI_VIEW_KEY: {
        reserved =
            EMBED_CALL(view_on_key, ViewCtx, .view = view, .supplied = args->input->name, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_TEXT: {
        reserved = EMBED_CALL(view_input_text, ViewCtx, .view = view, .input = args->input, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_POINTER: {
        EMBED_CALL(view_point, ViewCtx, .view = view, .input = args->input);
        break;
    }
    case CLI_VIEW_SCROLL: {
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = args->input->top);
        break;
    }
    case CLI_VIEW_SLIDE: {
        // the first cell column goes no further than the widest line's last columns fill the view
        const unsigned long long max = (view->widest > view->columns) ? view->widest - view->columns : 0ULL;
        view->left = (args->input->column < max) ? args->input->column : max;
        break;
    }
    case CLI_VIEW_WHEEL: {
        // A wheel's rows are far inside what a long long represents. Up past the first line, the top stays at it. Down
        // past the line that bounds it, the top stays at that line
        const long long rows = args->input->wheel_rows;
        const unsigned long long up = (rows < 0LL) ? (unsigned long long)(-rows) : 0ULL;
        const unsigned long long down = (rows > 0LL) ? (unsigned long long)rows : 0ULL;
        const unsigned long long line = (view->top > up) ? (view->top - up + down) : down;
        EMBED_CALL(view_top_put, ViewCtx, .view = view, .line = (line < args->input->top) ? line : args->input->top);
        break;
    }
    case CLI_VIEW_SIZE: {
        // A size changed keeps the top line where it is, and the view does not go to the cursor. Thus a part that comes
        // on display or goes away beside the editor leaves the text under the pointer
        view->rows = args->input->rows;
        view->columns = args->input->columns;
        view->top = EMBED_CALL(view_displayed_up, ViewCtx, .view_read = view, .line = view->top);
        break;
    }
    case CLI_VIEW_COMPLETE: {
        // the completion's text written over the units before the cursor it replaces, no more than are before it
        const unsigned long long back =
            (args->input->column < view->cursor.col) ? args->input->column : view->cursor.col;
        const CliPosition from = {view->cursor.line, view->cursor.col - back};
        reserved =
            EMBED_CALL(view_edit, ViewCtx, .view = view, .from = from, .to = view->cursor, .text = args->input->text,
                       .length = args->input->length, .type = CLI_VIEW_TYPE_NONE, .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_REPLACE: {
        // the text written over the span as one step of its own, as a rename writes a name
        reserved = EMBED_CALL(view_edit, ViewCtx, .view = view, .from = args->input->from, .to = args->input->to,
                              .text = args->input->text, .length = args->input->length, .type = CLI_VIEW_TYPE_NONE,
                              .err_msg = args->err_msg);
        break;
    }
    case CLI_VIEW_COLUMN: {
        // the column's width set, 0 to give it back to its fields; the view takes the set widths cell once, every
        // width 0
        unsigned long long width = (unsigned long long)args->input->columns;
        const int taken = view->column_set != NULL;
        if ((view->table != 0u) && (args->input->column < CLI_VIEW_TABLE_COLUMNS) &&
            view_cell_taken(&view->column_set, (unsigned long long)CLI_VIEW_TABLE_COLUMNS * sizeof(width)))
        {
            const unsigned long long none = 0ULL;
            for (unsigned int at = 0u; !taken && (at < CLI_VIEW_TABLE_COLUMNS); at += 1u)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = view->column_set, .offset = at * sizeof(none), .src = &none, .bytes = sizeof(none)});
            }
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = view->column_set,
                                                                          .offset = args->input->column * sizeof(width),
                                                                          .src = &width,
                                                                          .bytes = sizeof(width)});
        }
        break;
    }
    case CLI_VIEW_POSITION: {
        // The cursor put at the line `row` and the unit `column`, each cut to the text, and the top goes with it. A
        // place with `shift` keeps the anchor where it is, and the selection runs from it to the cursor
        const unsigned long long lines = EMBED_CALL(view_lines, ViewCtx, .view_read = view);
        const unsigned long long last = (lines > 0ULL) ? lines - 1ULL : 0ULL;
        const unsigned long long line = (args->input->row < lines) ? args->input->row : last;
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = line);
        EMBED_CALL(view_move, ViewCtx, .view = view,
                   .place = (CliPosition){line, (args->input->column < length) ? args->input->column : length},
                   .extend = args->input->shift, .saved = 0);
        break;
    }
    default: {
        break;
    }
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

// A bracket pair read for a view: the text's key, the file's path, and the text's serial and state count. Then the
// cursor of the read. The answer is the pair and whether one is there. `asked` numbers the request in the queue
struct ViewPairRead
{
    unsigned int asked;
    char key[CLI_NAME_MAX_LEN];
    char path[CLI_PATH_MAX_LEN];
    unsigned long long serial;
    unsigned int states;
    CliPosition cursor;
    CliPosition pair[2];
    int found;
};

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
static CliWake s_pair_room = CLI_WAKE_INIT;
static int s_pair_ring_positioned;
static ViewPairRead s_pair_answer;
static ViewPairRead s_pair_request;

// The pair read over the lines about a cursor: the request, the state of the first line, and the first line and the
// cursor's line. Last, the pair and bracket the read finds
typedef struct
{
    ViewPairRead *read;
    const char *state;
    unsigned long long first;
    unsigned long long line;
    CliSymbolPosition found[2];
    int bracket;
} ViewPairLines;

// the bracket pair at the cursor read off the lines the document gives
static void view_pair_lines(const CliEachTextLengthCfg *args)
{
    ViewPairLines *const lines = (ViewPairLines *)args->context;
    // a place in a text a view shows is below 2^32 lines and columns
    lines->read->found =
        EMBED_CALL(cli_symbols_path_text_size_state.pair, CliSymbolsPathTextSizeStateCfg, .path = lines->read->path,
                   .state = (lines->state[0] != '\0') ? lines->state : "root", .text = args->text, .size = args->length,
                   .at_symbol_position = (CliSymbolPosition){(unsigned int)(lines->line - lines->first),
                                                             (unsigned int)lines->read->cursor.col},
                   .pair = lines->found, .bracket_pointer = &lines->bracket);
}

// The bracket pair at the cursor of `read` within `reach` lines of it, into its `pair` and `found`. The bracket that
// ends at the cursor comes first, else the one that starts at it, and the one it pairs with second. The lines read
// start from the state the tree keeps for the first of them. Returns whether a bracket of a pair stands at the cursor
// at all, which a wider reach may still pair
static int view_pair_within(const ViewCtx *args)
{
    args->read->found = 0;
    unsigned long long low = 0ULL;
    unsigned long long high = 0ULL;
    (void)EMBED_CALL(cli_document_key_low.bounds, CliDocumentKeyLowCfg, .key = args->read->key, .low = &low,
                     .high = &high);
    const unsigned long long line = args->read->cursor.line;
    const unsigned long long reach = (line > args->reach) ? (line - args->reach) : 0ULL;
    const unsigned long long start = (reach > low) ? reach : low;
    const unsigned long long end =
        ((high != 0ULL) && ((line + args->reach) >= high)) ? (high - 1ULL) : (line + args->reach);
    const unsigned long long first = (start < line) ? start : line;
    const unsigned long long last = (end > line) ? end : line;
    char state[CLI_VIEW_STATE];
    state[0] = '\0';
    ViewPairLines lines = {args->read, state, first, line, {{0u, 0u}, {0u, 0u}}, 0};
    if (!EMBED_CALL(cli_document_key.lines_each, CliDocumentKeyCfg, .key = args->read->key, .first = first,
                    .last = last, .state = state, .capacity = sizeof(state), .each = view_pair_lines,
                    .context = &lines))
    {
        return 0;
    }
    for (unsigned int at = 0u; args->read->found && (at < 2u); at += 1u)
    {
        args->read->pair[at].line = first + lines.found[at].line;
        args->read->pair[at].col = lines.found[at].col;
    }
    return lines.bracket;
}

// The bracket pair at the cursor of `read`, into its `pair` and `found`. The read takes the cursor's line alone first,
// and a cursor on no bracket ends there, which is most cursor moves. A bracket at the cursor widens the reach a step at
// a time, to CLI_VIEW_PAIR_LINES above and below. It stops once its peer is in the lines read. `found` is 0 where no
// bracket of a pair is at the cursor, its peer lies past the reach, or the lines do not read
static void view_pair_read(const ViewCtx *args)
{
    static const unsigned long long s_reaches[] = {0ULL, 64ULL, 512ULL, CLI_VIEW_PAIR_LINES};
    int bracket = 1;
    for (unsigned int at = 0u; bracket && !args->read->found && (at < (sizeof(s_reaches) / sizeof(s_reaches[0])));
         at += 1u)
    {
        bracket = EMBED_CALL(view_pair_within, ViewCtx, .read = args->read, .reach = s_reaches[at]);
    }
}

// the request of `view` at its cursor, with the text's serial and its state count, into `read`
static void view_pair_request(const ViewCtx *args)
{
    memor.set(&(MemoriaCfg){.dst = args->read, .val = 0, .bytes = sizeof(*args->read)});
    memor.cpy(&(MemoriaCfg){.dst = args->read->key, .src = args->view_read->key, .bytes = sizeof(args->read->key)});
    memor.cpy(&(MemoriaCfg){.dst = args->read->path, .src = args->view_read->path, .bytes = sizeof(args->read->path)});
    args->read->serial = args->serial;
    args->read->states = args->states;
    args->read->cursor = args->view_read->cursor;
}

// whether `one` and `other` ask for the same pair: the same text, serial, state count and cursor
static int view_pair_same(const ViewCtx *args)
{
    return (args->pair_one->serial == args->pair_other->serial) &&
           (args->pair_one->states == args->pair_other->states) &&
           (args->pair_one->cursor.line == args->pair_other->cursor.line) &&
           (args->pair_one->cursor.col == args->pair_other->cursor.col) &&
           cellul.eq(
               &(CatenaFinitaCfg){.src = args->pair_one->key, .other = args->pair_other->key, .cap = CLI_NAME_MAX_LEN});
}

// the bracket pair at the cursor, into `pair`, as view_pair_read reads it on the caller's thread: 1, or 0 where none
EMBED_INLINE int view_pair(const ViewCtx *args)
{
    ViewPairRead read;
    EMBED_CALL(view_pair_request, ViewCtx, .view_read = args->view_read, .serial = 0ULL, .states = 0u, .read = &read);
    EMBED_CALL(view_pair_read, ViewCtx, .read = &read);
    args->pair[0] = read.pair[0];
    args->pair[1] = read.pair[1];
    return read.found;
}

// A worker reads the pair a request asks for. It skips a request that a later one replaces. The answer goes into a
// movable cell of its own. The worker pushes the cell's entry on the answers' ring under a ticket of its own. A cell
// the ring has no entry for goes back. The view thread wakes as when the walk colors lines
static void view_pair_job(const CliServersJobCfg *args)
{
    if (args->size < sizeof(ViewPairRead))
    {
        return;
    }
    ViewPairRead *const read = g_platform_guard->temporary_buf_alloc(sizeof(ViewPairRead), g_cli_views_owner);
    if (read == NULL)
    {
        return;
    }
    memor.cpy(&(MemoriaCfg){.dst = read, .src = args->job, .bytes = sizeof(*read)});
    if (read->asked != EMBED_ATOMIC_LOAD(&s_pair_asked))
    {
        g_platform_guard->persistent_buf_release(read, g_cli_views_owner);
        return;
    }
    EMBED_CALL(view_pair_read, ViewCtx, .read = read);
    // the answer written to a movable cell of its own, whose entry the view thread takes
    const CarcerMovableEntry *const landed = g_platform_guard->movable_buf_alloc(sizeof(*read), g_cli_views_owner);
    if (landed != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = landed, .src = read, .bytes = sizeof(*read)});
    }
    g_platform_guard->persistent_buf_release(read, g_cli_views_owner);
    if (landed == NULL)
    {
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_pair_ticket, 1u);
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, cli_ticket_epoch(), ticket);
    // Explicit cast carries the cell's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)landed;
    embed_word seen = 0u;
    // The entry comes free once the view thread takes and releases the answer a lap before it. This worker sleeps on
    // the room's wake until then, and the view thread's pops stay in the order of the tickets
    for (;;)
    {
        const unsigned int room = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_pair_room);
        if (cli_ticket_room(&s_pair_ring, ticket) &&
            EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_pair_turnstiles, address,
                       &s_pair_ring, stamp, &seen))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_pair_room, .seen = room);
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
            (EmbedTicketRingSlot *)(void *)EMBED_CALL(cli_rings.part, CliRingsPartCfg, .part = CLI_RINGS_VIEW_PAIRS),
            CLI_VIEW_PAIR_SHIFT);
        s_pair_ring_positioned = 1;
    }
    // Explicit cast carries the ring's address as the pass's entry
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&s_pair_ring;
    embed_word stamp = 0u;
    while (cli_ticket_pushed(&s_pair_ring, s_pair_taken, &stamp))
    {
        void *job = NULL;
        embed_u64 seen = 0u;
        if (!EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_pair_turnstiles, address,
                        &s_pair_ring, stamp, &job, &seen))
        {
            break;
        }
        const CarcerMovableEntry *const landed = job;
        ViewPairRead answer;
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = landed, .dst = &answer, .bytes = sizeof(answer)});
        (void)g_platform_guard->movable_buf_release(landed, g_cli_views_owner);
        if (answer.asked >= s_pair_answer.asked)
        {
            s_pair_answer = answer;
        }
        (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_pair_turnstiles,
                         &s_pair_ring, stamp, &seen);
        s_pair_taken += 1u;
        // a worker asleep for the entry's room wakes to it
        EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_pair_room);
    }
}

// The bracket pair at the cursor, into `pair`. The view keeps the last answer. It asks again only where the cursor,
// the text's serial or the count of the text's states moved since then. The view thread lines the read up
// for a worker and goes on with no pair displayed. The worker's answer shows in the frame the view thread takes next
EMBED_INLINE int view_pair_retained(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliDocumentMarks marks;
    (void)cli_document_marks(view->key, &marks);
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
            if (EMBED_CALL(cli_servers_run_internal.later, CliServersRunCtx, .run = view_pair_job, .job = &wanted,
                           .size = sizeof(wanted)))
            {
                s_pair_request = wanted;
            }
        }
    }
    args->pair[0] = view->pair[0];
    args->pair[1] = view->pair[1];
    return view->pair_found;
}

// the place among the frame's rows `displayed` of the first row at or past the line `line`, by a binary search
EMBED_INLINE unsigned long long view_rows_find(const ViewCtx *args)
{
    unsigned long long low = 0ULL;
    unsigned long long high = args->displayed->count;
    while (low < high)
    {
        const unsigned long long middle = low + ((high - low) / 2ULL);
        if (args->displayed->number[middle] < args->line)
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

// A fold of the text kept among those seen where it opens on one of the frame's rows. The call comes here in a job of
// the documents, and reads no line there
static void view_fold_visit(const CliFoldEachCfg *args)
{
    CliViewFoldsSeen *const folds = args->context;
    const unsigned long long low =
        EMBED_CALL(view_rows_find, ViewCtx, .displayed = folds->displayed, .line = args->first);
    if ((low < folds->displayed->count) && (folds->displayed->number[low] == args->first) &&
        (folds->count < folds->displayed->count))
    {
        folds->seen[folds->count] = (CliViewFoldSeen){args->first, args->last, args->displayed};
        folds->count += 1ULL;
    }
}

// The frame's rows from the line `line` filled into `rows_out`: each line on display from it, past a closed fold's
// lines. There are `count` rows at max, and none past the text's `max` lines
EMBED_INLINE void view_rows_fill(const ViewCtx *args)
{
    CliViewRows *const displayed = args->rows_out;
    for (unsigned long long line = args->line; (displayed->count < args->count) && (line < args->max);)
    {
        displayed->number[displayed->count] = line;
        displayed->count += 1ULL;
        const unsigned long long next =
            EMBED_CALL(view_down, ViewCtx, .view_read = args->view_read, .line = line, .count = 1ULL);
        if (next <= line)
        {
            break;
        }
        line = next;
    }
}

// The rows' texts of a paged text put in the frame after the bytes `out` holds, each cut at `width` columns. The lines
// read a run of consecutive rows at a time
EMBED_INLINE void view_frame_paged(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    CliViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    for (unsigned long long at = 0ULL; at < displayed->count;)
    {
        unsigned long long end = at;
        while ((end + 1ULL < displayed->count) && (displayed->number[end + 1ULL] == displayed->number[end] + 1ULL))
        {
            end += 1ULL;
        }
        unsigned long long count = 0ULL;
        char *const cell = EMBED_CALL(cli_pages_from.lines_alloc, CliPagesFromCfg, .key = args->key,
                                      .from = displayed->number[at], .to = displayed->number[end] + 1ULL,
                                      .line = displayed->text + at, .count = &count, .owner = g_cli_views_owner);
        for (unsigned long long each = at; each <= end; each += 1ULL)
        {
            const char *const row_text = ((cell != NULL) && ((each - at) < count)) ? displayed->text[each] : "";
            const unsigned long long whole = cellul.len(&(CatenaFinitaCfg){.src = row_text, .cap = CLI_POOL_BYTES});
            // the columns a view shows are below 2^32
            const unsigned long long cut = EMBED_CALL(cli_edits_line.text_byte_get, CliEditsLineCfg, .line = row_text,
                                                      .size = whole, .col = (unsigned int)args->width);
            frame->row[each] = (CliViewFrameRow){displayed->number[each], bytes->at, cut};
            memor.cpy(&(MemoriaCfg){.dst = frame->bytes + bytes->at, .src = row_text, .bytes = cut});
            bytes->at += cut;
        }
        g_platform_guard->persistent_buf_release(cell, g_cli_views_owner);
        at = end + 1ULL;
    }
}

// The rows' texts of a text the store holds put in the frame after the bytes `out` holds, each cut at `width` units.
// The read runs as a job of the store
EMBED_INLINE void view_frame_stored_read(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    CliViewFrame *const frame = args->frame;
    VerbaLinea *const bytes = args->out;
    const CliStoredText *const one = EMBED_CALL(cli_document_key_internal.store, CliDocumentKeyCtx, .key = args->key);
    for (unsigned long long at = 0ULL; at < displayed->count; at += 1ULL)
    {
        const unsigned long long line = displayed->number[at];
        unsigned long long whole = 0ULL;
        if ((one != NULL) && (line < one->lines.lines))
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = one->lines.lengths, .offset = line * sizeof(whole), .dst = &whole, .bytes = sizeof(whole)});
        }
        const unsigned long long units = (whole < args->width) ? whole : args->width;
        // the rows go in from the frame's row `at`, the rows displayed or the sticky rows after them
        CliViewFrameRow *const row = &frame->row[args->at + at];
        *row = (CliViewFrameRow){line, bytes->at, 0ULL};
        // the row's units copied out into a cell of the temporary tier and written as UTF-8
        unsigned short *const copied =
            (units != 0ULL) ? g_platform_guard->temporary_buf_alloc(units * sizeof(*copied), g_cli_views_owner) : NULL;
        if (copied != NULL)
        {
            const unsigned long long began = bytes->at;
            {
                unsigned long long line_start = 0ULL;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = (&one->lines)->starts,
                                                                             .offset = line * sizeof(line_start),
                                                                             .dst = &line_start,
                                                                             .bytes = sizeof(line_start)});
                (void)g_platform_guard->movable_buf_read(
                    &(CarcerMovableCfg){.cell = (&one->lines)->units,
                                        .offset = line_start * sizeof(unsigned short),
                                        .dst = copied,
                                        .bytes = units * sizeof(unsigned short)});
            }
            EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = bytes, .units = copied,
                       .count = units);
            row->length = bytes->at - began;
            g_platform_guard->persistent_buf_release(copied, g_cli_views_owner);
        }
    }
}

// the rows' text, as a job of the store
static void view_frame_stored_job(void *context)
{
    // Explicit cast reads the context as the call that the caller gave
    ViewStoreCall *const call = (ViewStoreCall *)context;
    view_frame_stored_read(call->args);
}

EMBED_INLINE void view_frame_stored(const ViewCtx *args)
{
    ViewStoreCall call = {args, 0};
    cli_document_run(view_frame_stored_job, &call);
}

// The folds that open on the frame's rows put in it, each with whether the view has it closed. Where it shows the line
// it closes on, that line's text goes after the bytes `out` holds. It has no blanks at either end, and the rest stops
// at `width` units
EMBED_INLINE void view_frame_folds(const ViewCtx *args)
{
    CliView *const view = args->view;
    CliViewFrame *const frame = args->frame;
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
                                    .offset = (unsigned long long)each * sizeof(each_fold),
                                    .dst = &each_fold,
                                    .bytes = sizeof(each_fold)});
            closed = closed || (each_fold.first == one_fold->first);
        }
        frame->fold[at] = (CliViewFrameFold){
            one_fold->first, one_fold->last, one_fold->displayed, closed, bytes->at - frame->closers, 0ULL};
        if (!one_fold->displayed)
        {
            continue;
        }
        const unsigned long long length = EMBED_CALL(view_length, ViewCtx, .view = view, .line = one_fold->last);
        unsigned short *const units = EMBED_CALL(view_units_copy, ViewCtx, .view_read = view);
        if (units == NULL)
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
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = bytes, .units = units + start,
                   .count = displayed);
        g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
        frame->fold[at].closer_length = bytes->at - began;
    }
}

// find's state put in the frame: its query as UTF-8, `count` bytes at max, its choices, and its matches on the
// frame's rows
EMBED_INLINE void view_frame_find(const ViewCtx *args)
{
    const CliView *const view = args->view_read;
    CliViewFrame *const frame = args->frame;
    VerbaLinea query_line = {frame->find.query, args->count, 0ULL};
    unsigned short *const units = EMBED_CALL(view_query_copy, ViewCtx, .view_read = view);
    if (units != NULL)
    {
        EMBED_CALL(cli_document_units_count.units_utf8, CliDocumentUnitsCountCfg, .out = &query_line, .units = units,
                   .count = view->find_length);
        g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
    }
    frame->find.query_length = query_line.at;
    frame->find.focus = view->find_focus;
    frame->find.at = view->find_at;
    frame->find.regex = view->find_regex;
    frame->find.match_case = view->find_case;
    frame->find.word_text = view->find_word;
    frame->find.count = view->matches;
    frame->find.current = view->current;
    unsigned long long (*const match)[3] = EMBED_CALL(view_matches_copy, ViewCtx, .view_read = view);
    for (unsigned long long at = 0ULL; (match != NULL) && (at < view->matches); at += 1ULL)
    {
        const unsigned long long low =
            EMBED_CALL(view_rows_find, ViewCtx, .displayed = args->displayed, .line = match[at][0]);
        if ((low < args->displayed->count) && (args->displayed->number[low] == match[at][0]))
        {
            frame->match[frame->matches][0] = match[at][0];
            frame->match[frame->matches][1] = match[at][1];
            frame->match[frame->matches][2] = match[at][2];
            frame->matches += 1ULL;
        }
    }
    g_platform_guard->persistent_buf_release(match, g_cli_views_owner);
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
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = args->view->line_units, .offset = at * sizeof(unit), .dst = &unit, .bytes = sizeof(unit)});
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

// The sticky rows' lines into `sticky`, CLI_VIEW_STICKY_MAX at max. They are the head lines of the regions the first
// row under the sticky rows is inside, outermost first. A region that opens on a line of its brace alone takes the line
// before it as its head. The rows pinned hide as many rows, and the first row under them moves down as the search
// finds them, until the count rests. A paged text carries none. Returns how many
EMBED_INLINE unsigned int view_stickies(const ViewCtx *args)
{
    const CliViewRows *const displayed = args->displayed;
    unsigned int count = 0u;
    if (args->view->paged || !s_sticky)
    {
        return 0u;
    }
    for (unsigned int pass = 0u; pass < CLI_VIEW_STICKY_MAX; pass += 1u)
    {
        if (count >= displayed->count)
        {
            break;
        }
        const unsigned long long under = displayed->number[count];
        unsigned int opener[CLI_VIEW_STICKY_MAX];
        // a line number the window shows is far inside what an unsigned int holds
        const unsigned int opened =
            EMBED_CALL(cli_document_key_line.openers, CliDocumentKeyLineCfg, .key = args->view->key,
                       .line = (unsigned int)under, .opener = opener, .max_u32 = CLI_VIEW_STICKY_MAX);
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

static int cli_view_input_run(const CliViewInputCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        mmgr_line_put(args->err_msg, "no view is open under the key");
        return 0;
    }
    const int reserved = EMBED_CALL(view_input_taken, ViewCtx, .view = view, .key = args->key, .input = args->input,
                                    .err_msg = args->err_msg);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    // In the remote mode the far imp applies the same input to its own view of the file
    if (cli_command_line_remote())
    {
        cli_remote_view_input(args->key, args->input);
    }
    return reserved;
}

// One call of cli_view_input as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewInputCfg *args;
    int result;
} CliViewsJobViewInput;

// the job of cli_view_input, run by the thread that holds the claim of the views
static void cli_view_input_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewInput *const call = (CliViewsJobViewInput *)context;
    call->result = cli_view_input_run(call->args);
}

int cli_view_input(const CliViewInputCfg *args)
{
    CliViewsJobViewInput call = {args, 0};
    cli_view_run(cli_view_input_job, &call);
    return call.result;
}

// The frame `frame_read` of `bytes` bytes, built in a cell of this call, kept in the movable cell of the view `view`.
// The view reuses its cell where the frame fits, and takes one of the frame's size where it does not. The places of
// the frame's lists go into the view's layout. Returns 1, or 0 where no cell is there to take
EMBED_INLINE int view_frame_kept(const ViewCtx *args)
{
    CliView *const view = args->view;
    const CliViewFrame *const frame = args->frame_read;
    if ((view->frame == NULL) || (view->frame_capacity < args->bytes))
    {
        (void)g_platform_guard->movable_buf_release(view->frame, g_cli_views_owner);
        view->frame = g_platform_guard->movable_buf_alloc(args->bytes, g_cli_views_owner);
        view->frame_capacity = (view->frame != NULL) ? args->bytes : 0ULL;
    }
    view->frame_bytes = (view->frame != NULL) ? args->bytes : 0ULL;
    if (view->frame == NULL)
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
                          (unsigned long long)((const unsigned char *)(const void *)frame->bytes - base)};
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
    const unsigned long long rows = ((view->rows != 0u) ? view->rows : 1u) + CLI_VIEW_ROWS_PAST;
    if (view->find_open)
    {
        EMBED_CALL(view_search, ViewCtx, .view = view);
    }
    // The row numbers and texts that the folds and a paged text's lines read through, and the folds seen, while the
    // frame takes its layout. They lie in a cell of the temporary tier, given back before the frame goes out. There
    // are the rows, and the sticky rows after them
    const unsigned long long capacity = rows + CLI_VIEW_STICKY_MAX;
    unsigned long long *const number = g_platform_guard->temporary_buf_alloc(
        capacity * (sizeof(unsigned long long) + sizeof(const char *) + sizeof(CliViewFoldSeen)), g_cli_views_owner);
    if (number == NULL)
    {
        return 0ULL;
    }
    const char **const text = (const char **)(void *)(number + capacity);
    CliViewFoldSeen *const seen = (CliViewFoldSeen *)(void *)(text + capacity);
    CliViewRows displayed = {number, text, 0ULL};
    EMBED_CALL(view_rows_fill, ViewCtx, .view_read = view, .rows_out = &displayed, .line = from, .count = rows,
               .max = lines);
    const unsigned long long to = (displayed.count != 0ULL) ? displayed.number[displayed.count - 1ULL] + 1ULL : from;
    unsigned long long sticky[CLI_VIEW_STICKY_MAX];
    const unsigned int stickies =
        EMBED_CALL(view_stickies, ViewCtx, .view = view, .displayed = &displayed, .sticky = sticky);
    // the text's colors serial, read before the rows' runs are, as the pair reads the text's serial
    CliDocumentMarks marks;
    (void)cli_document_marks(view->key, &marks);
    const unsigned int colors_serial = marks.colors;
    // the folds that open on the rows
    CliViewFoldsSeen folds = {&displayed, seen, 0ULL};
    (void)EMBED_CALL(cli_document_context.folds_each, CliDocumentContextCfg, .key = view->key,
                     .each_fold_each = view_fold_visit, .context = &folds);
    // The frame in one cell: the rows, the folds, the matches among the rows, find's query, and the rows' text and the
    // closers. A row holds its line from its start to the view's last column: the first column and the view's columns
    // after it. A closer holds the view's columns. Each is three bytes a unit at max. A unit is never narrower than a
    // cell. Thus a row cut at that many units holds every cell the view shows
    const unsigned long long columns = (view->columns != 0u) ? view->columns : CLI_VIEW_UNSIZED_COLUMNS;
    const unsigned long long reach = view->left + columns;
    const unsigned long long matches_max = view->find_open ? view->matches : 0ULL;
    const unsigned long long query_bytes = view->find_open ? ((3ULL * view->find_length) + 1ULL) : 1ULL;
    const unsigned long long text_bytes = (((displayed.count + stickies) * reach) + (folds.count * columns)) * 3ULL;
    // the column widths updated from the rows before the view computes any cell index; one column offset per column
    EMBED_CALL(view_column_width_update, ViewCtx, .view = view, .displayed = &displayed);
    const unsigned long long column_count = (view->table != 0u) ? view->column_count + 1ULL : 0ULL;
    // The view builds the frame in a cell of this call, and then keeps it in its movable cell. It reuses that cell
    // where the frame fits, and takes a larger one where it does not
    const unsigned long long frame_bytes =
        sizeof(CliViewFrame) + ((displayed.count + stickies) * sizeof(CliViewFrameRow)) +
        (folds.count * sizeof(CliViewFrameFold)) + (matches_max * 3ULL * sizeof(unsigned long long)) +
        (column_count * sizeof(unsigned long long)) + query_bytes + text_bytes;
    CliViewFrame *const frame = g_platform_guard->temporary_buf_alloc(frame_bytes, g_cli_views_owner);
    if (frame == NULL)
    {
        g_platform_guard->persistent_buf_release(number, g_cli_views_owner);
        return 0ULL;
    }
    memor.set(&(MemoriaCfg){.dst = frame, .val = 0, .bytes = sizeof(*frame)});
    frame->row = (CliViewFrameRow *)(void *)(frame + 1);
    frame->fold = (CliViewFrameFold *)(void *)(frame->row + displayed.count + stickies);
    frame->match = (unsigned long long (*)[3])(void *)(frame->fold + folds.count);
    frame->column_offset = (unsigned long long *)(void *)(frame->match + matches_max);
    frame->find.query = (char *)(void *)(frame->column_offset + column_count);
    frame->bytes = frame->find.query + query_bytes;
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
                   .count = query_bytes);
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
        (void)EMBED_CALL(cli_document_key_from.page, CliDocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    else
    {
        (void)EMBED_CALL(cli_document_key_from.cache, CliDocumentKeyFromCfg, .key = view->key, .from = from, .to = to);
    }
    // the rows' lines walked where they save no runs yet; the window reads each row's runs from the document by its
    // line
    const int walked = EMBED_CALL(cli_document_runs.runs_walk, CliDocumentRunsCfg, .key = view->key,
                                  .number = displayed.number, .count = displayed.count, .mirrored = 1);
    g_platform_guard->persistent_buf_release(number, g_cli_views_owner);
    memor.cpy(
        &(MemoriaCfg){.dst = frame->key,
                      .src = view->key,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = view->key, .cap = CLI_NAME_MAX_LEN - 1u}) + 1u});
    const int kept =
        walked && EMBED_CALL(view_frame_kept, ViewCtx, .view = view, .frame_read = frame, .bytes = frame_bytes);
    g_platform_guard->persistent_buf_release(frame, g_cli_views_owner);
    if (!kept)
    {
        return 0ULL;
    }
    if ((s_watcher != NULL) && (s_watcher->drawn != NULL))
    {
        const CliViewDrawn drawn = {view->key, view->cursor, view->top, lines, view->rows};
        s_watcher->drawn(&drawn);
    }
    return frame_bytes;
}

static unsigned long long cli_view_frame_build_run(const CliViewAtCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0ULL;
    }
    const unsigned long long bytes = EMBED_CALL(view_frame_made, ViewCtx, .view = view);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
                            .offset = (unsigned long long)view->place * sizeof(CliView),
                            .src = view,
                            .bytes = sizeof(CliView)});
    return bytes;
}

// One call of cli_view_frame_build as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBuild;

// the job of cli_view_frame_build, run by the thread that holds the claim of the views
static void cli_view_frame_build_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBuild *const call = (CliViewsJobViewFrameBuild *)context;
    call->result = cli_view_frame_build_run(call->args);
}

unsigned long long cli_view_frame_build(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameBuild call = {args, 0};
    cli_view_run(cli_view_frame_build_job, &call);
    return call.result;
}

static unsigned long long cli_view_frame_bytes_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return ((view != NULL) && (view->frame != NULL)) ? view->frame_bytes : 0ULL;
}

// One call of cli_view_frame_bytes as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewFrameBytes;

// the job of cli_view_frame_bytes, run by the thread that holds the claim of the views
static void cli_view_frame_bytes_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameBytes *const call = (CliViewsJobViewFrameBytes *)context;
    call->result = cli_view_frame_bytes_run(call->args);
}

unsigned long long cli_view_frame_bytes(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameBytes call = {args, 0};
    cli_view_run(cli_view_frame_bytes_job, &call);
    return call.result;
}

static const CliViewFrame *cli_view_frame_read_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if ((view == NULL) || (view->frame == NULL) || (args->frame_out == NULL) || (args->capacity < view->frame_bytes))
    {
        return NULL;
    }
    unsigned char *const base = args->frame_out;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = view->frame, .offset = 0ULL, .dst = base, .bytes = view->frame_bytes});
    // the frame's lists point into the caller's buffer at the places the view kept
    CliViewFrame *const frame = (CliViewFrame *)(void *)base;
    const ViewFrameLayout *const layout = &view->frame_layout;
    frame->row = (CliViewFrameRow *)(void *)(base + layout->row);
    frame->fold = (CliViewFrameFold *)(void *)(base + layout->fold);
    frame->match = (unsigned long long (*)[3])(void *)(base + layout->match);
    frame->column_offset = (unsigned long long *)(void *)(base + layout->column_offset);
    frame->find.query = (char *)(base + layout->query);
    frame->bytes = (char *)(base + layout->bytes);
    return frame;
}

// One call of cli_view_frame_read as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    const CliViewFrame *result;
} CliViewsJobViewFrameRead;

// the job of cli_view_frame_read, run by the thread that holds the claim of the views
static void cli_view_frame_read_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewFrameRead *const call = (CliViewsJobViewFrameRead *)context;
    call->result = cli_view_frame_read_run(call->args);
}

const CliViewFrame *cli_view_frame_read(const CliViewAtCfg *args)
{
    CliViewsJobViewFrameRead call = {args, NULL};
    cli_view_run(cli_view_frame_read_job, &call);
    return call.result;
}

static unsigned long long cli_view_top_run(const CliViewAtCfg *args)
{
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    return (view != NULL) ? view->top : 0ULL;
}

// One call of cli_view_top as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewAtCfg *args;
    unsigned long long result;
} CliViewsJobViewTop;

// the job of cli_view_top, run by the thread that holds the claim of the views
static void cli_view_top_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewTop *const call = (CliViewsJobViewTop *)context;
    call->result = cli_view_top_run(call->args);
}

unsigned long long cli_view_top(const CliViewAtCfg *args)
{
    CliViewsJobViewTop call = {args, 0};
    cli_view_run(cli_view_top_job, &call);
    return call.result;
}

static int cli_view_cursor_run(const CliViewCursorCfg *args)
{
    CliPosition *cursor = args->cursor;
    CliPosition *anchor = args->anchor;
    CliView copy;
    const CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        return 0;
    }
    if (cursor != NULL)
    {
        *cursor = view->cursor;
    }
    if (anchor != NULL)
    {
        *anchor = view->anchor;
    }
    return 1;
}

// One call of cli_view_cursor as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewCursorCfg *args;
    int result;
} CliViewsJobViewCursor;

// the job of cli_view_cursor, run by the thread that holds the claim of the views
static void cli_view_cursor_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewCursor *const call = (CliViewsJobViewCursor *)context;
    call->result = cli_view_cursor_run(call->args);
}

int cli_view_cursor(const CliViewCursorCfg *args)
{
    CliViewsJobViewCursor call = {args, 0};
    cli_view_run(cli_view_cursor_job, &call);
    return call.result;
}

// The minimap's map the views keep: its movable cell, NULL for none, the cell's bytes, and the head written at the
// cell's start. A map built again goes into the same cell while the lines fit it
static const CarcerMovableEntry *s_view_map;
static unsigned long long s_view_map_capacity;
static CliDocumentMapHead s_view_map_head;

void cli_view_map_release(const CliViewMapCfg *args)
{
    (void)args;
    (void)g_platform_guard->movable_buf_release(s_view_map, g_cli_views_owner);
    s_view_map = NULL;
    s_view_map_capacity = 0ULL;
    s_view_map_head = (CliDocumentMapHead){0ULL, 0u, 0u};
}

static int cli_view_map_place_run(const CliViewMapCfg *args)
{
    CliView copy;
    CliView *const view = EMBED_CALL(view_get, ViewCtx, .key = args->key, .copy = &copy);
    if (view == NULL)
    {
        cli_view_map_release(args);
        return 0;
    }
    const unsigned int tab = (view->indent.tabs == 1) ? EMBED_CALL(view_tab, ViewCtx, .view_read = view) : 1u;
    s_view_map = (view->table != 0u)
                     ? EMBED_CALL(view_table_map_alloc, ViewCtx, .view = view, .first = args->first, .last = args->last,
                                  .entry = s_view_map, .capacity_pointer = &s_view_map_capacity)
                     : EMBED_CALL(cli_document_map.map_alloc, CliDocumentMapCfg, .key = args->key, .first = args->first,
                                  .last = args->last, .tab = tab, .owner = g_cli_views_owner, .map = s_view_map,
                                  .capacity = &s_view_map_capacity);
    s_view_map_head = (CliDocumentMapHead){0ULL, 0u, 0u};
    if (s_view_map != NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_view_map, .offset = 0ULL, .dst = &s_view_map_head, .bytes = sizeof(s_view_map_head)});
    }
    return s_view_map != NULL;
}

// One call of cli_view_map_place as a job of the views: its arguments, and its result as the job ends
typedef struct
{
    const CliViewMapCfg *args;
    int result;
} CliViewsJobViewMapPlace;

// the job of cli_view_map_place, run by the thread that holds the claim of the views
static void cli_view_map_place_job(void *context)
{
    // Explicit cast reads the context as the call that the job runs
    CliViewsJobViewMapPlace *const call = (CliViewsJobViewMapPlace *)context;
    call->result = cli_view_map_place_run(call->args);
}

int cli_view_map_place(const CliViewMapCfg *args)
{
    CliViewsJobViewMapPlace call = {args, 0};
    cli_view_run(cli_view_map_place_job, &call);
    return call.result;
}

// the places of the first bar of the map's line `line` and of the line after it into `pair`: 1, or 0 where the map
// holds no line `line`
static int view_map_line_places(unsigned long long line, unsigned int pair[2])
{
    if ((s_view_map == NULL) || (line < s_view_map_head.from) ||
        (line >= (s_view_map_head.from + (unsigned long long)s_view_map_head.count)))
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = s_view_map,
                            .offset = CLI_DOCUMENT_MAP_LINE_AT(line - s_view_map_head.from),
                            .dst = pair,
                            .bytes = 2u * sizeof(unsigned int)});
    return 1;
}

unsigned int cli_view_map_line_bars(const CliViewMapCfg *args)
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
                                          .offset = CLI_DOCUMENT_MAP_BAR_AT(s_view_map_head.count, pair[0]),
                                          .dst = args->bars_out,
                                          .bytes = (unsigned long long)count * sizeof(CliDocumentMapBar)});
    return read ? count : 0u;
}

int cli_view_map_lines(const CliViewMapCfg *args)
{
    *args->from_out = s_view_map_head.from;
    *args->count_out = s_view_map_head.count;
    return s_view_map != NULL;
}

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
            &(CarcerMovableCfg){.cell = s_views,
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
            &(CarcerMovableCfg){.cell = s_views,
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
            &(CarcerMovableCfg){.cell = s_views,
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
    CliViewsJobViewSaved *const call = (CliViewsJobViewSaved *)context;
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
            &(CarcerMovableCfg){.cell = s_views,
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
    CliViewsJobViewUnsaved *const call = (CliViewsJobViewUnsaved *)context;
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
        mmgr_line_put(args->err_msg, "no view is open under ");
        mmgr_line_put(args->err_msg, args->key);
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
            mmgr_line_put(args->err_msg, args->full);
            mmgr_line_put(args->err_msg, ": cannot write it");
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
            &(CarcerMovableCfg){.cell = s_views,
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
EMBED_INLINE int view_word_span(const ViewCtx *args)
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
            &(CarcerMovableCfg){.cell = s_views,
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
        g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
    }
    if (view != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = s_views,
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
        g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
    }
    (void)mmgr_line_finish(&text);
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = s_views,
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
    CliViewsJobViewWordsEach *const call = (CliViewsJobViewWordsEach *)context;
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
        mmgr_line_put(args->err_msg, "no view is open under the key");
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
        &(CarcerMovableCfg){.cell = s_views,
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
        &(CarcerMovableCfg){.cell = s_views,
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
    g_platform_guard->persistent_buf_release((void *)(embed_word)args->units, g_cli_views_owner);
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
        &(CarcerMovableCfg){.cell = s_views,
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
            &(CarcerMovableCfg){.cell = s_views,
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
    CliViewsJobViewVimSpan *const call = (CliViewsJobViewVimSpan *)context;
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
        &(CarcerMovableCfg){.cell = s_views,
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
        &(CarcerMovableCfg){.cell = s_views,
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
        &(CarcerMovableCfg){.cell = s_views,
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
    CliViewsJobViewVimPlace *const call = (CliViewsJobViewVimPlace *)context;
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
        &(CarcerMovableCfg){.cell = s_views,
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
    g_platform_guard->persistent_buf_release(units, g_cli_views_owner);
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
        &(CarcerMovableCfg){.cell = s_views,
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
