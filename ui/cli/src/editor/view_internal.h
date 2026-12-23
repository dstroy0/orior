// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_internal.h: what the files of the editor's view share. It holds the types and the defines of the view. It
// also holds the state that two files read, and the calls that one file makes into another (view.c)
#ifndef CLI_VIEW_INTERNAL_H
#define CLI_VIEW_INTERNAL_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/code/symbols.h"
#include "../../../../includes/command_line/command_line.h"
#include "../../../../includes/command_line/command_line_base.h"
#include "../../../../includes/editor/view.h"
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/plugins/plugins.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/regexp/regexp.h"
#include "../../../../includes/servers/servers_internal.h"
#include "../../../../includes/text/edits.h"
#include "../../../../includes/text/text.h"
#include "../remote/remote_views.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "document_internal.h"
#include "editorconfig.h"
#include "embed_types.h"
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
// the cells that the cursor stands past its line's end at max
#define CLI_VIEW_PAST_MAX 1024ULL
// An edit as the view makes it, one temporary cell with its texts after it. It holds the span it replaced, and where
// the text it put in ends. Last, that text and the text it took out
typedef struct
{
    Position from;
    Position to;
    Position end;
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
    Position from;
    Position to;
    Position end;
    unsigned long long append_length;
    unsigned long long consumed_length;
    const CarcerMovableEntry *before;
    const CarcerMovableEntry *after;
} CliViewEditRetained;
// A step: its first and last edits, how many, the type of edit it holds and the time of its last write. Then where
// the cursor and the anchor were before it and after it. Last come the cell of the other cursors before the step and
// the cell after it, with the count of each. A cell is NULL where the view has one cursor alone
typedef struct
{
    const CarcerMovableEntry *first;
    const CarcerMovableEntry *last;
    unsigned int edits;
    unsigned int type;
    unsigned long long at_ms;
    Position cursor_before;
    Position anchor_before;
    Position cursor_after;
    Position anchor_after;
    const CarcerMovableEntry *cursors;
    unsigned int cursors_before;
    unsigned int cursors_after;
} CliViewStep;
// One cursor of a view: its place and its anchor. Then come the cells it keeps as it moves up and down, and whether it
// keeps them
typedef struct
{
    Position cursor;
    Position anchor;
    unsigned long long goal;
    int goal_saved;
} CliViewCursor;
// The cursors that an edit of the view carries while the view runs one input at each of its cursors. They are the
// list, the count, and the edits written in the run. Last, whether the first of them began a step. NULL and 0 where no
// run is on
typedef struct
{
    CliViewCursor *cursor;
    unsigned int count;
    unsigned int edits;
    int begun;
} ViewCarried;
// A fold closed: the line it opens on, displayed, and the last line it hides
typedef struct
{
    unsigned long long first;
    unsigned long long last;
} CliViewFold;
// The places of a frame's lists from the frame's start: the rows, the folds, the matches and the column offsets. Last,
// find's query and replace text, and the bytes of the rows' text and the closers
typedef struct
{
    unsigned long long row;
    unsigned long long fold;
    unsigned long long match;
    unsigned long long column_offset;
    unsigned long long query;
    unsigned long long replace;
    unsigned long long bytes;
    unsigned long long other;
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
// `sealed` is 1 for a file that shows its pages, as a PDF does. Its view has no text to edit, and a save writes nothing.
//
// Then the bracket pair at the cursor as of the last read: whether the view knows it, and whether a pair is there. Then
// the cursor, the text's serial and the count of the text's states at that read, and the pair. A frame reads the pair
// again only where one of those three moved.
//
// Then the view's last frame, in a movable cell the view keeps, with its bytes and the cell's capacity. Then the
// places of its lists in it. A reader reads the frame into a buffer of its own call. Then the record's place in the
// table. Last, its tab's group, empty for none, and whether the group folds
typedef struct
{
    int used;
    int closing;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    char served[PATH_MAX_LEN];
    int changed;
    int paged;
    int sealed;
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
    // the replace field of find's bar: whether it shows, and its text in a movable cell taken once at
    // CLI_VIEW_FIND_UNITS units. Then its length and where its cursor is, in units
    int replace_open;
    const CarcerMovableEntry *replace_text;
    unsigned long long replace_length;
    unsigned long long replace_at;
    const CarcerMovableEntry *match;
    unsigned long long matches;
    long long current;
    unsigned long long top;
    unsigned long long left;
    unsigned long long widest;
    unsigned int rows;
    unsigned int columns;
    Position cursor;
    Position anchor;
    unsigned long long goal;
    int goal_saved;
    // the cursors beside the view's own in the order they came, in a movable cell taken once at VIEW_CURSORS, and
    // how many
    const CarcerMovableEntry *others;
    unsigned int others_count;
    // whether Add Next Occurrence seeks whole words with case, as it does after it selected the words at the cursors
    int occurrences_word;
    // the cells that the cursor stands past its line's end while the cursor may go past the ends, 0 in the text
    unsigned long long past;
    Position grown[CLI_VIEW_GROWN][2];
    unsigned int grown_count;
    Position grown_cursor;
    Position grown_anchor;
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
    Position pair_cursor;
    unsigned long long pair_serial;
    unsigned int pair_states;
    Position pair[2];
    const CarcerMovableEntry *frame;
    unsigned long long frame_bytes;
    unsigned long long frame_capacity;
    ViewFrameLayout frame_layout;
    unsigned int place;
    char group[VIEW_GROUP];
    int folded;
} CliView;
// The rows a frame shows: their line numbers and, for a paged text's lines read, their texts, in one cell; and how
// many. Where the view wraps its lines, three lists follow. They give the unit column where each row starts, the cells
// before that, and the unit column that the row ends before. Those three are NULL where the view does not wrap
typedef struct
{
    unsigned long long *number;
    const char **text;
    unsigned long long count;
    unsigned long long *from;
    unsigned long long *skip;
    unsigned long long *to;
} CliViewRows;
// One row of a line that the view wraps. It holds the unit column it starts at, the cells of the line before it, and
// the unit column it ends before
typedef struct
{
    unsigned long long from;
    unsigned long long skip;
    unsigned long long to;
} ViewWrapRow;
// the rows that one line wraps to at max. The last of them holds the rest of a line that needs more
#define CLI_VIEW_WRAP_ROWS 256u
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
// The first write of a drag begins a step of its own. Each later write of the same drag joins that step, with no
// bound of time or of count. Thus one undo takes back the whole drag. The type 5 is the step of a served edit
// (view_serve.c)
#define CLI_VIEW_TYPE_DRAG 6u
#define CLI_VIEW_TYPE_DRAGGED 7u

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
typedef struct ViewCtx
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
    const Json *json;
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
    const Edit *edit;
    const char *text;
    unsigned long long size;
    unsigned short *units;
    unsigned long long units_u64;
    unsigned long long col;
    unsigned long long cell;
    unsigned int unit;
    Position place;
    Position one;
    Position other;
    Position *from_pointer;
    Position *to_pointer;
    int extend;
    int saved;
    long long by;
    unsigned long long more;
    const unsigned short *units_read;
    unsigned long long from_u64;
    unsigned long long to_u64;
    int forward;
    int replace;
    int mod;
    int shift;
    int alt;
    int exact;
    const Edit *const *edits;
    const unsigned int *counts;
    VerbaLinea *err_msg;
    Position from;
    Position to;
    unsigned long long bytes;
    VerbaLinea *out;
    unsigned long long append_bytes;
    unsigned long long append_spans;
    CliViewEdit *made;
    unsigned int type;
    unsigned long long length;
    Position cursor;
    Position anchor;
    unsigned int open;
    unsigned int close;
    int quoted;
    unsigned int character;
    Position *pair;
    unsigned long long *from_u64s;
    unsigned long long *to_u64s;
    unsigned long long *first_pointer;
    unsigned long long *last_pointer;
    Position end;
    int after;
    int up;
    int deeper;
    int below;
    const unsigned long long *start;
    unsigned int *order;
    unsigned int *work;
    unsigned int count_u32;
    int (*compare)(const CompareCfg *args);
    int descending;
    int unique;
    int upper;
    unsigned int mode;
    int *reserved;
    int *mod_pointer;
    int *shift_pointer;
    int *alt_pointer;
    const char *supplied;
    const ViewInput *input;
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
    ViewFrame *frame;
    const ViewFrame *frame_read;
    int tabs;
    int marked;
    int selected;
    Position *cursor_pointer;
    Position *anchor_pointer;
    unsigned long long *sticky;
    const CarcerMovableEntry *entry;
    const CarcerMovableEntry *before;
    unsigned int at_u32;
    int index;
    char *key_out;
    const CliViewEditRetained *retained;
    int put;
    const CliViewEdit *made_read;
    ViewPairRead *read;
    const ViewPairRead *pair_one;
    const ViewPairRead *pair_other;
    unsigned long long serial;
    unsigned int states;
    unsigned long long reach;
    unsigned long long *capacity_pointer;
    ViewWrapRow *wrap_out;
    int (*run)(const struct ViewCtx *args);
    CliViewCursor *cursors;
    const DocNeedle *needle;
} ViewCtx;
// The matches as a search finds them, in a temporary cell of the max. Each is a line, a from and a to column, and then
// how many
typedef struct ViewMatchesFound
{
    unsigned long long (*match)[3];
    unsigned long long count;
} ViewMatchesFound;
// One read of the view that reads a stored text's record, given to the store as a job: its parameters and its answer
typedef struct
{
    const ViewCtx *args;
    int answer;
} ViewStoreCall;

// The state that more than one file reads. The file that defines each one describes it
extern const CarcerMovableEntry *g_views;
extern int g_view_sticky;
extern int g_view_past_ends;
extern int g_view_comments_hidden;
extern int g_view_word_wrap;
extern const ViewWatcher *g_view_watcher;
extern const ViewWatcher *g_view_replaces_watcher;
extern unsigned long long g_view_fill_columns;
extern ViewCarried g_view_carried;

// The calls that one file makes into another. The file that defines each one describes it
void cli_view_run(void (*run)(void *context), void *context);
void *view_cell_copy(const ViewCtx *args);
int view_cell_taken(const CarcerMovableEntry **cell, unsigned long long bytes);
int view_record_used(const ViewCtx *args);
char *view_edit_text_copy(const ViewCtx *args);
void view_step_edits_released(const ViewCtx *args);
unsigned short *view_units_copy(const ViewCtx *args);
CliView *view_get(const ViewCtx *args);
int view_by_name(const ViewCtx *args);
void view_steps_cut(const ViewCtx *args);
unsigned long long view_lines(const ViewCtx *args);
unsigned long long view_displayed_up(const ViewCtx *args);
unsigned long long view_displayed_down(const ViewCtx *args);
unsigned long long view_down(const ViewCtx *args);
unsigned long long view_up(const ViewCtx *args);
void view_folds_refresh(const ViewCtx *args);
void view_folds_edit(const ViewCtx *args);
unsigned long long view_units_get(const ViewCtx *args);
unsigned long long view_length(const ViewCtx *args);
unsigned int view_unit(const ViewCtx *args);
unsigned int view_tab(const ViewCtx *args);
unsigned long long view_column_width(const ViewCtx *args);
unsigned long long view_cell_get(const ViewCtx *args);
unsigned long long view_col_at(const ViewCtx *args);
// Whether the view `view` wraps its lines: Word Wrap is on, the view knows its columns, and its text has no pages.
// Then the rows that the line `line` wraps to, into `wrap_out`, CLI_VIEW_WRAP_ROWS of them at max. A row ends after the
// last blank that fits it, else before the first unit that does not fit. Where the view does not wrap, the one row is
// the whole line. Returns how many, 1 at the least. Then the place among them of the row that holds the column `col`
int view_wrapping(const ViewCtx *args);
unsigned int view_wrap(const ViewCtx *args);
unsigned int view_wrap_row_of(const ViewCtx *args);
void view_column_width_update(const ViewCtx *args);
void view_column_measure_all(const ViewCtx *args);
const CarcerMovableEntry *view_table_map_alloc(const ViewCtx *args);
int view_word_unit(const ViewCtx *args);
int view_blank_unit(const ViewCtx *args);
Position view_leave(const ViewCtx *args);
Position view_right(const ViewCtx *args);
Position view_word_leave(const ViewCtx *args);
Position view_word_right(const ViewCtx *args);
unsigned long long view_first_character(const ViewCtx *args);
int view_before(const ViewCtx *args);
void view_selection(const ViewCtx *args);
int view_select(const ViewCtx *args);
void view_follow(const ViewCtx *args);
void view_move(const ViewCtx *args);
void view_vertical(const ViewCtx *args);
// The cells past the line's end that the cursor of `view` stands at, from the cell `cell` it seeks. That is where the
// cursor may go past the ends and stands at its line's end, else 0. The count stops at CLI_VIEW_PAST_MAX
void view_past_set(const ViewCtx *args);
void view_query_append(const ViewCtx *args);
unsigned short *view_query_copy(const ViewCtx *args);
unsigned long long (*view_matches_copy(const ViewCtx *args))[3];
void view_search(const ViewCtx *args);
// The places of the needle `needle` in the text of the view `view_read` into `found`, a paged text's through the
// pages, CLI_VIEW_MATCHES at max. Returns 1, or 0 where no cell is there for the search
int view_matches_find(const ViewCtx *args);
// The find command `name`: find opens the bar, or gives it the keys where it is open. Replace opens the bar with its
// replace field. Next Match and Previous Match seek the query again, or open the bar where it has no query. Replace One
// puts the replace text over the current match, where the selection is that match, and seeks the next.
//
// Replace All puts it over every match as one step. Each returns 1, or 0 with why in `err_msg` where an edit fails.
// Then a key that find's open bar takes: 1 where it was find's
int view_find_run(const ViewCtx *args);
int view_find_key(const ViewCtx *args);
int view_fold(const ViewCtx *args);
int view_unfolded(const ViewCtx *args);
// Fold All closes every fold of the text, and Unfold All opens every closed fold (view_lines.c)
int view_folds_all(const ViewCtx *args);
void view_folds_none(const ViewCtx *args);
unsigned long long view_span_bytes(const ViewCtx *args);
Position view_position_end(const ViewCtx *args);
CliViewEdit *view_edit_cell(const ViewCtx *args);
int view_edit_cell_write(const ViewCtx *args);
int view_edit(const ViewCtx *args);
int view_undone(const ViewCtx *args);
int view_redone(const ViewCtx *args);
int view_type(const ViewCtx *args);
void view_settle(const ViewCtx *args);
int view_newline(const ViewCtx *args);
int view_backspace(const ViewCtx *args);
int view_delete(const ViewCtx *args);
int view_on_tab(const ViewCtx *args);
void view_span_write(const ViewCtx *args);
int view_character_type(const ViewCtx *args);
void view_lines_cover(const ViewCtx *args);
Position view_position_map(const ViewCtx *args);
int view_cell_replace(const ViewCtx *args);
int view_lines_join(const ViewCtx *args);
int view_lines_fill(const ViewCtx *args);
int view_lines_move(const ViewCtx *args);
int view_lines_copy(const ViewCtx *args);
int view_lines_delete(const ViewCtx *args);
int view_lines_indent(const ViewCtx *args);
int view_lines_comment(const ViewCtx *args);
int view_block_comment(const ViewCtx *args);
int view_line_insert(const ViewCtx *args);
void view_line_select(const ViewCtx *args);
int view_input_taken(const ViewCtx *args);
int view_pair(const ViewCtx *args);
void view_pair_answers_taken(void);
int view_word_span(const ViewCtx *args);
// The cursors of a view (view_cursors.c). First, the cursors of the run, or those beside the view's own, moved through
// the edit `made_read`. Then the input `input` run by `run` at each cursor: 1, or 0 with why given where it fails.
// Then the cursors that overlap made one. Then the cursors beside the view's own let go.
//
// Then a cursor added a line up from each cursor, or where `forward` a line down. Then the next place of the
// selection's text added as a selection, and every place of it selected. Each returns 1, or 0 with why given. Then a
// press with Alt at `place`: it adds a cursor there, or takes out the cursor there. It returns 1, or 0 where no cell is
// there.
//
// Then the cursors of the step's cell `entry` put back: those before the step, or where `after` those after it. Last,
// the cursors beside the view's own on the lines from `first` to `last`, written into `frame` where it is not NULL.
// It returns how many
void view_cursors_carry(const ViewCtx *args);
int view_cursors_each(const ViewCtx *args);
void view_cursors_merged(const ViewCtx *args);
void view_cursors_none(const ViewCtx *args);
int view_cursors_add(const ViewCtx *args);
int view_occurrence_next(const ViewCtx *args);
int view_occurrences_all(const ViewCtx *args);
// The `length` bytes of `text` put over each match of find, the last first, as one step. The cursors go with the
// edits. Returns 1, or 0 with why in `err_msg` where an edit or a cell fails
int view_matches_replace(const ViewCtx *args);
int view_cursor_pointed(const ViewCtx *args);
// The cursor number `at_u32` put with its anchor at `anchor` and its place at `cursor`, each no further than the text.
// Cursor 0 is the view's own. A number one past the last adds a cursor. Returns 1, or 0 where the number is past that
int view_cursor_placed(const ViewCtx *args);
// The cursors of the view `view` copied into a temporary cell in the order that view_cursors_each runs them, the order
// of the starts of their selections. There are as many as its others and its own. Returns the cell, or NULL where no
// cell is there. The caller gives it back
CliViewCursor *view_cursors_ordered(const ViewCtx *args);
void view_cursors_step_put(const ViewCtx *args);
unsigned int view_cursors_frame(const ViewCtx *args);

#endif
