// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view_types.h: the types of view.c that its state machine and the sources of its calls share
#ifndef EDITOR_VIEW_TYPES_H
#define EDITOR_VIEW_TYPES_H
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

// One cursor of a view: its place and its anchor. Then come the cells it keeps as it moves up and down, and whether it
// keeps them
typedef struct
{
    Position cursor;
    Position anchor;
    unsigned long long goal;
    int goal_saved;
} CliViewCursor;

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
// `sealed` is 1 for a file that shows its pages, as a PDF does. Its view has no text to edit, and a save writes
// nothing.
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
    const CarcerMovableEntry *saving_point;
    int saving_point_lost;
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

// A bracket pair read for a view: the text's key, the file's path, and the text's serial and state count. Then the
// cursor of the read. The answer is the pair and whether one is there. `asked` numbers the request in the queue
struct ViewPairRead
{
    unsigned int asked;
    char key[NAME_MAX_LEN];
    char path[PATH_MAX_LEN];
    unsigned long long serial;
    unsigned int states;
    Position cursor;
    Position pair[2];
    int found;
};

// One read of the view that reads a stored text's record, given to the store as a job: its parameters and its answer
typedef struct
{
    const ViewCtx *args;
    int answer;
} ViewStoreCall;

// a record's place `at`, and the move of the record at `from` to `to`
typedef struct
{
    int at;
    int from;
    int to;
} ViewPlaceMoveCtx;

// the span Expand Selection takes: the tree passes the least first, and the view keeps that one
typedef struct
{
    int found;
    SymbolPosition from;
    SymbolPosition to;
} CliViewSpan;

// The read of the spans for Expand Selection. It holds the view, the two ends of the selection and the span it saves.
// It also holds the line for an error and whether the read worked
typedef struct
{
    const CliView *view;
    Position from;
    Position to;
    CliViewSpan span;
    VerbaLinea *err_msg;
    int read;
} ViewGrowRead;

#define CLI_VIEW_TABLE_COLUMNS 256u

// the matches find saves at max
#define CLI_VIEW_MATCHES 100000ULL

// A fold sought among the text's: the line sought, the fold found, its first line and the last it hides, and whether
// one was
typedef struct
{
    unsigned long long line;
    unsigned long long first;
    unsigned long long last;
    int found;
} CliViewFoldNeedle;

#endif
