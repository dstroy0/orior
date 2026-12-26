// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// view.h: the editor's view of a text stored here, with the window a viewport on it. The view holds where its top is,
// its rows and columns, and the cursor and the anchor that the selection runs from. Also the folds that it holds
// closed, and the steps that undo and redo the edits it made.
//
// The window sends it each key, typed text, press of the pointer, scroll and size. It draws the frame that the view
// answers: the rows in view with their runs, and the folds among them. Also the cursor, the anchor, and the bracket
// pair at the cursor.
//
// Keys go by the window's names, `Mod+Shift+Left` and the rest, and move, select and type as the window's editor does.
// A command of the catalog comes by its id, as `undo` or `fold`, and never by its keys. The language's pairs and quotes
// close themselves as typed, and a line breaks a step deeper after an opener, as its plugin names them.
//
// Find is the view's too. `find` opens its bar and gives it the keys as its query, and `Enter` and `Shift+Enter` select
// the next match and the one before. `next-match` and `previous-match` seek the query again. `Alt+C`, `Alt+W` and
// `Alt+R` turn its case, whole words and pattern on and off, and `Escape` closes it. A view shows a text read whole or
// paged (view.c).
#ifndef VIEW_H
#define VIEW_H
#include "../../program/command_line/rings.h"
#include "../../program/machine/state.h"
#include "document.h"
#include "embed_dispatch_layout.h"
#include "embed_ticket_ring.h"

// The pair answers on their way from the workers to the view thread, a ticket ring's entries as a power of two. Then
// the bytes they take, the pairs' part of the rings block
#define VIEW_PAIR_SHIFT 3u
#define VIEW_PAIR_SLOTS (1u << VIEW_PAIR_SHIFT)
#define VIEW_PAIR_RING_BYTES ((unsigned long long)VIEW_PAIR_SLOTS * sizeof(EmbedTicketRingSlot))

typedef struct ViewLineCfg ViewLineCfg;
typedef struct ViewRowCfg ViewRowCfg;
typedef struct ViewOutCfg ViewOutCfg;
typedef struct ViewFromCfg ViewFromCfg;
typedef struct ViewCursorCfg ViewCursorCfg;
typedef struct ViewInputCfg ViewInputCfg;
typedef struct ViewCfg ViewCfg;
typedef struct ViewWatcher ViewWatcher;
typedef struct ViewPathTypeCfg ViewPathTypeCfg;
typedef struct ViewFullTypeCfg ViewFullTypeCfg;
typedef struct ViewFullCfg ViewFullCfg;
typedef struct ViewSaveCfg ViewSaveCfg;
typedef struct ViewWrittenCfg ViewWrittenCfg;
typedef struct ViewDiskCfg ViewDiskCfg;

// how a save on a worker stands: none, one that goes on, one at its end, or a refusal
typedef enum
{
    VIEW_SAVE_NONE = 0,
    VIEW_SAVE_GOES_ON,
    VIEW_SAVE_DONE,
    VIEW_SAVE_REFUSED
} ViewSaveState;

// What a change of the file of a view did. The view has the text of the file already, or it took the change. The caller
// opens the file again, or the change reaches lines with edits not saved and the view stays as it is
typedef enum
{
    VIEW_DISK_SAME = 0,
    VIEW_DISK_TAKEN,
    VIEW_DISK_REREAD,
    VIEW_DISK_APART
} ViewDisk;

// the mark of a file whose change did not go into its view
#define VIEW_DISK_MARK_APART 1ULL

// the head of the key that a file's text and view go under, with the file's path from the tree's top after it
#define VIEW_KEY_HEAD "window:"

// What the window sends: a key, text typed, the pointer, a scroll, the view's size, and a completion accepted. Its
// `text` replaces the `column` units before the cursor. A place puts the cursor at the line `row` and the unit
// `column`. A wheel turned moves the top by its rows from where it is. Then the pointer's events, and the tab's width
// in cells where nothing sets the indentation. Last, the milliseconds within which edits of one type undo as one step
#define EDITOR_VIEW_KEY 0u
#define VIEW_TEXT 1u
#define VIEW_POINTER 2u
#define VIEW_SCROLL 3u
#define VIEW_SIZE 4u
#define VIEW_COMPLETE 5u
#define VIEW_POSITION 6u
#define VIEW_WHEEL 7u
// the view slid across the file's grid, its first cell column `column`, no further than the widest line lets it
#define VIEW_SLIDE 8u
// a table column's width set: the column at index `column` is `columns` cells wide, whatever its fields measure, and
// 0 cells gives the width back to its fields
#define VIEW_COLUMN 9u
// `length` bytes of `text` written over the span from `from` to `to`, in lines and UTF-16 units, as one step
#define VIEW_REPLACE 10u
// The cursor number `row` put with its anchor at `from` and its place at `to`, in lines and UTF-16 units. Cursor 0 is
// the view's own, and the others follow in the order they came. A number one past the last adds a cursor
#define VIEW_CURSOR 11u
// The cursors a view holds beside its own at max, as many as VS Code's editor.multiCursorLimit gives
#define VIEW_CURSORS 10000u
// The rows a frame holds past the rows the view shows whole. A window that scrolls by pixels shows a part of a row at
// its top and its foot. Its rows thus run up to two past the whole ones
#define VIEW_ROWS_PAST 2u
// the sticky rows a frame carries at max
#define VIEW_STICKY_MAX 5u
#define VIEW_POINTER_DOWN 0u
#define VIEW_POINTER_MOVED 1u
#define VIEW_POINTER_UP 2u
#define VIEW_TAB 4u
#define VIEW_JOINED 1200ULL
// the lines either side of the cursor that give the file's own words for a completion: the edited line alone. The
// rest of the file's names come off its branch in the tree
#define VIEW_WORD_LINES 0ULL

// One input. It holds its type, a key's name and `length` bytes of text typed. Then the pointer's event, its row from
// the view's top, its column in cells, its count of presses in a row, and Shift. Then a scroll's top line, and the
// furthest line down a wheel takes the top to, VIEW_WHEEL_UNBOUND where the text's last line alone bounds it.
//
// Then a size's rows and columns, and whether the pointer is in the gutter, where a press toggles the fold at its row.
// Then a wheel's rows, positive down the text from the top. Then whether Alt is down with a press, which adds a cursor
// at it.
//
// Last, the place of a replace in a drag. The first write of a drag begins a step, and each later write joins it.
// Thus one undo takes back the whole drag
#define VIEW_WHEEL_UNBOUND (~0ULL)
#define VIEW_DRAG_NONE 0u
#define VIEW_DRAG_BEGUN 1u
#define VIEW_DRAG_MOVED 2u
typedef struct
{
    unsigned int type;
    const char *name;
    const char *text;
    unsigned long long length;
    unsigned int pointer;
    unsigned long long row;
    unsigned long long column;
    unsigned int clicks;
    int shift;
    unsigned long long top;
    unsigned int rows;
    unsigned int columns;
    int gutter;
    long long wheel_rows;
    Position from;
    Position to;
    int alt;
    unsigned int drag;
} ViewInput;

// A row of a frame: its line's number in the file, and where its UTF-8 starts among the frame's bytes. Then its
// length, cut at the view's columns. Last, where the view wraps its lines, come the unit column where the row starts
// and the cells of the line before it. Both are 0 for the first row of a line
typedef struct
{
    unsigned long long number;
    unsigned long long text;
    unsigned long long length;
    unsigned long long from;
    unsigned long long skip;
} ViewFrameRow;

// A fold that opens on a row: that line, the last it hides, and whether it shows the line it closes on. Then whether
// the view keeps it closed. Last, the text of the line it closes on, without its blanks, with where it starts among
// the frame's closers and its length
typedef struct
{
    unsigned long long first;
    unsigned long long last;
    int displayed;
    int closed;
    unsigned long long closer;
    unsigned long long closer_length;
} ViewFrameFold;

// A cursor of the view beside its own, as a frame shows it: its place and its anchor
typedef struct
{
    Position cursor;
    Position anchor;
} ViewFrameCursor;

// The field of find's bar that has the keys: none, the query, or the replace text
#define VIEW_FIND_NONE 0
#define VIEW_FIND_QUERY 1
#define VIEW_FIND_REPLACE 2

// Find as a frame shows it: whether its bar is open, and the field of the bar that has the keys. Then its query,
// `query_length` bytes, and where its cursor is in it, in units. Then whether it seeks a pattern, with case and whole
// words. Then how many matches there are and the current one, -1 for none. Last, whether the replace field shows, its
// text, `replace_length` bytes, and where its cursor is in it, in units
typedef struct
{
    int open;
    int focus;
    unsigned long long query_length;
    unsigned long long at;
    int regex;
    int match_case;
    int word_text;
    unsigned long long count;
    long long current;
    char *query;
    int replace_open;
    unsigned long long replace_length;
    unsigned long long replace_at;
    char *replace;
} ViewFind;

// A view's frame: every count and pointer the window draws from, which stays as it is once read. The rows are the
// lines on display from `from`, without the lines a closed fold hides. Each row's runs come from the document under
// the text's `key` by the row's line. The closers are among `bytes` from `closers`. Each match is a line, a from and a
// to column. `indent_tabs` is 1 for tabs, 0 for spaces and -1 where nothing set it.
//
// The file is a grid of lines by cells and the view a window on it: `top` is its first line and `left` its first cell
// column. Each row holds its line from its start through the view's last column. Thus every column stays the file's
// own, and the window draws the row moved left by `left` cells. `widest` is the max cells of any line the view showed,
// the grid's width as the view knows it.
//
// Where the view wraps its lines, `left` is 0 and a line takes a row for each part of it that fits the view's columns.
// Each of those rows holds its line from its start through the row's last unit. The window draws it moved left by the
// row's `skip` cells.
//
// After the `count` rows on display come `stickies` sticky rows, the head lines of the regions the first line under
// them is inside, outermost first. Each has its text and runs as the rows on display have theirs. The window pins them
// over the rows at the view's top. A region that opens on a line of its brace alone has the line before as its head.
//
// A table file has the characters its plugin defines for the file extension. `table` is the delimiter character that
// separates a line into fields, and `table_quote` the quote character that encloses a field, 0 for none. There are
// `column_count` column offsets and one past them. The field at column index `k` begins at the cell offset
// `column_offset[k]`. That is the sum of the previous offset, the previous column's width and one cell for the
// delimiter. `column_offset[column_count]` is the cell after the last column.
//
// A column's width is the max width of its fields, or the width a VIEW_COLUMN input set. A file that is not a
// table has `table` 0 and a column count of 0. `colors_serial` is the text's colors serial, read before the rows'
// runs. A frame with the same serial as an earlier one has the same colors. `cursor_past` is the cells that the cursor
// stands past its line's end, 0 where it stands in the text.
//
// `others` is how many cursors of the view beside its own have a selection or a place on the frame's rows, and
// `other` lists them
typedef struct
{
    unsigned int colors_serial;
    unsigned long long seq;
    unsigned long long top;
    unsigned long long left;
    unsigned long long widest;
    unsigned long long lines;
    unsigned long long from;
    unsigned long long closers;
    unsigned long long matches;
    unsigned int count;
    unsigned int stickies;
    unsigned int folds;
    Position cursor;
    unsigned long long cursor_past;
    Position anchor;
    int has_pair;
    Position pair[2];
    ViewFind find;
    int indent_tabs;
    unsigned int indent_size;
    unsigned int table;
    unsigned int table_quote;
    unsigned int column_count;
    unsigned int others;
    ViewFrameCursor *other;
    ViewFrameRow *row;
    ViewFrameFold *fold;
    unsigned long long (*match)[3];
    unsigned long long *column_offset;
    char *bytes;
    char key[NAME_MAX_LEN];
} ViewFrame;

// The view under `key` builds its frame, sized to its rows and columns, and keeps it in a movable cell of its own. The
// frame stays until the view builds its next frame or closes. Returns the frame's bytes, or 0 where no view is open
// under the key or the cells cannot meet it. The bytes of the frame the view keeps come next, 0 for none.
//
// The read copies the kept frame into `frame_out`, `capacity` bytes, a buffer of the caller's own call. The frame's
// lists point into that buffer. Returns the frame, or NULL where the view keeps none or the capacity is short.
//
// The views' table: the view `key`'s frame and its lines `first` to `last`, and the watcher. Then the view `at`, its
// key into `key_out` and its path into `path_out`, shown, its close `closing`, and its file closed. Last, the sticky
// lines `on`, the fill `columns`, and the session saved for the tree `root`
typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    const ViewWatcher *watcher;
    unsigned int at;
    char *key_out;
    char *path_out;
    int closing;
    int on;
    unsigned long long columns;
    const char *root;
    void *frame_out;
    unsigned long long capacity;
    const char *group;
    char *group_out;
    unsigned int to;
} ViewAtCfg;
unsigned long long view_frame_build(const ViewAtCfg *args);
unsigned long long view_frame_bytes(const ViewAtCfg *args);
const ViewFrame *view_frame_read(const ViewAtCfg *args);

// The minimap's map the views keep. The place puts the lines from `first` to `last` of the view under `key` as bars,
// as document_map_alloc puts them, in place of the map before. A text that indents by tabs takes a tab's step of
// cells a unit of the gap that opens a line. The place returns 1, or 0 where no view is open under the key or the
// cells cannot meet the map.
//
// The line bars read the bars of `line` in order, `capacity` of them at most, into `bars_out` in one read of the map.
// The answer is the count read, 0 where the map holds no line `line`. The lines writes the map's first line into
// `from_out` and its count into `count_out`: 1, or 0 where the views hold no map. The release gives the map back
typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    unsigned long long line;
    unsigned int capacity;
    DocumentMapBar *bars_out;
    unsigned long long *from_out;
    unsigned int *count_out;
} ViewMapCfg;
int view_map_place(const ViewMapCfg *args);
unsigned int view_map_line_bars(const ViewMapCfg *args);
int view_map_lines(const ViewMapCfg *args);
void view_map_release(const ViewMapCfg *args);

// The names the walk found within VIEW_WORD_LINES of the cursor of the view under `key`. Each goes to `each` with
// `context` as document_words_each passes them, before the call returns. No view open under the key passes none
typedef struct
{
    const char *key;
    void (*each)(const EachTextLengthCfg *args);
    void *context;
} ViewWordsCfg;
void view_words_each(const ViewWordsCfg *args);

// A view opened on the text in the store under `key`, in place of a view open on the key. Its indentation is what the
// `.editorconfig` files above the file at `path` give it. Returns 1, or 0 where the store has no text under the key or
// the views table is full. Then the view closed, its steps freed
int view_open(const ViewCfg *args);
void view_close(const ViewCfg *args);

// A frame positioned of the view under `key`: its cursor, its top line, its lines and its rows
typedef struct
{
    const char *key;
    Position cursor;
    unsigned long long top;
    unsigned long long lines;
    unsigned int rows;
} ViewDrawn;

// What watches the views. It gets each frame a view lays out, and each view opened under `key` on the file at `path`
// from the tree's top, empty for none. It also gets each view about to close, while it still is open.
//
// The watcher of the replaces gets each VIEW_REPLACE that the view under `key` writes, after the write. The call comes
// on the thread that holds the claim of the views, and it must not call the views
typedef struct ViewWatcher
{
    void (*drawn)(const ViewDrawn *drawn);
    void (*opened)(const char *key, const char *path);
    void (*closing)(const char *key);
    void (*replaced)(const char *key, const ViewInput *input);
} ViewWatcher;

// The groups of the tabs. A tab's group is a name of VIEW_GROUP bytes at most with its end, empty for none
#define VIEW_GROUP 64u

// The group of the tab at `at` into `group_out`, sized VIEW_GROUP: 1, or 0 past the views
int view_group_at(const ViewAtCfg *args);

// Whether the group of the tab at `at` folds
int view_folded(const ViewAtCfg *args);

// The tab at `at` put in the group `group`, folded as `on` asks
void view_group_set(const ViewAtCfg *args);

// The tab at `at` moved to the place `to`, and the tabs between moved one place. The tab on display, the one before
// it and the one beside it stay the same tabs
void editor_view_move(const ViewAtCfg *args);

// the views watched by `watcher` from here on, NULL for none
void view_watch(const ViewAtCfg *args);
// the replaces of the views watched by `watcher` from here on, NULL for none. It is a second watcher beside the one of
// view_watch, and only its `replaced` call comes
void view_replaces_watch(const ViewAtCfg *args);
// The views open in the order they opened, which are the files open as the window's tabs. A view opened with no path
// is a pane's own and in no tab. First, how many there are. Then the key of the one at `at` into `key_out`, sized for
// NAME_MAX_LEN. Its file's path from the tree's top goes into `path_out`, sized for PATH_MAX_LEN. Each returns
// 1, or 0 past the views.
//
// Then its file's name, the last part of that path, inside `path_out` once the path is there, NULL past the views.
// Then the place of the one on display and of the one on display before it, each -1 for none. Then the one at `at` on
// display, with the one on display before it kept. Last, whether the close of the one at `at` waits on a second
// press, set as `closing` asks
unsigned int editor_view_count(void);
int editor_view_key(const ViewAtCfg *args);
int view_path_at(const ViewAtCfg *args);
const char *view_name_at(const ViewAtCfg *args);
int editor_view_displayed(void);
int editor_view_last(void);
void view_show(const ViewAtCfg *args);
int view_closing(const ViewAtCfg *args);
void view_closing_set(const ViewAtCfg *args);
// The view in the editor's second split, beside the one on display, -1 for none. It can be the one on display. Then
// the one at `at` put beside it, and then the split shut. Last, the two views trade places, and the keys go to the
// other split
int view_beside(void);
void view_beside_show(const ViewAtCfg *args);
void view_beside_close(void);
void view_beside_swap(void);
// whether the command of the menus that `key` names is one that a view runs by its name
int view_command_known(const ViewAtCfg *args);
// whether the frames carry sticky rows, 1 as the views start; and that switched `on` or off for every view
int view_sticky(void);
void view_sticky_set(const ViewAtCfg *args);
// Whether the cursor goes past its line's end, 0 as the views start. Then that switched `on` or off for every view.
// A cursor past the end stands in cells of no text, and text typed there comes after spaces that fill those cells
int view_past_ends(void);
void view_past_ends_set(const ViewAtCfg *args);
// Whether Hide Comments is on, 0 as the views start. Then that switched `on` or off for every view. While it is on, a
// line of a comment and blanks alone leaves the view, as the lines of a closed fold do. The cursor's line stays
int view_comments_hidden(void);
void view_comments_hidden_set(const ViewAtCfg *args);
// Whether Word Wrap is on, 0 as the views start. Then that switched `on` or off for every view. While it is on, a line
// wider than the view's columns takes more than one row, and the view does not slide across. A paged text does not wrap
int view_word_wrap(void);
void view_word_wrap_set(const ViewAtCfg *args);
// the width Fill Paragraph positions words within, in cells, 0 for the view's own columns; and that width set
unsigned long long view_fill(void);
void view_fill_set(const ViewAtCfg *args);
// The files open as views (view_files.c). The file at `path`, a whole path inside the tree `root` or one from its top,
// opens as a view where none is open on it. Its text reads whole or paged under the key `window:` and its path from
// the tree's top. Its grammar applies, and the view opens at `rows` and `columns`.
//
// The view goes on display, and the one on display before it stays kept. Its cursor goes to `place` where it is not
// NULL. Else it goes to the line and the column the path ends in, each a colon and digits counted from 1. A line alone
// goes to its start. Returns the view's place, or -1 where the window refused the file, why written into `err_msg`. In
// the remote mode it returns VIEW_FILE_WAITS while the far program sends the text, and an open again after the text
// came opens the view.
//
// Then the view at `at` closed and its text let go. Last, the session: the views' paths in order, a line each, the
// one on display first. It goes into orior's folder under a key of the tree `root`'s own. The views it names open
// again from `entries`
#define VIEW_FILE_WAITS (-2)
int view_file_open(const char *root, const char *path, unsigned int rows, unsigned int columns, const Position *place,
                   VerbaLinea *err_msg);
void view_file_close(const ViewAtCfg *args);
// The document of the view at `at` opened again from its file under `root`, with the cursor and the place of the
// view as they are. 1, or 0 where the file no longer pages. The caller then closes the view and opens the file
int view_file_reread(const ViewAtCfg *args);
void view_session_save(const ViewAtCfg *args);
void view_session_restore(const char *root, const StateEntries *entries, unsigned int rows, unsigned int columns);
// `input` taken by the view under `key`: 1, or 0 with why given where no view is open under the key or an edit fails
int editor_view_input(const ViewInputCfg *args);
// the line at the top of the view under `key`, 0 where no view is open under it
unsigned long long editor_view_top(const ViewAtCfg *args);
// the cursor and the anchor of the view under `key`, each where the call gives a place: 1, or 0 where no view is open
// under it
int view_cursor(const ViewCursorCfg *args);
// the file's path of the view under `key` into `path`, sized for PATH_MAX_LEN: 1, or 0 where no view is open
// under it
int view_path(const ViewPathTypeCfg *args);
// The view under `key` marked as one its language server serves at the whole path `full`, or no more where `full` is
// empty. Returns 1, or 0 where no view is open under it. Then the whole path into `full`, sized for
// PATH_MAX_LEN: 1 where a server serves the view, else 0. Then whether a server serves any open view at the whole
// path `full`. Last, whether the view's text changed since the last ask, 1 once for each change
int view_served_set(const ViewFullCfg *args);
int view_serve(const ViewFullTypeCfg *args);
int view_serving(const ViewFullCfg *args);
int view_changed_clear(const ViewCfg *args);
// The save point of the view under `key`, the place in its steps of the last write of its file, as Scintilla keeps
// one. It goes where the view is now. Or it goes away, and the text reads as changed until it comes back. Then
// whether the text changed: the view is anywhere but its save point, or the steps it marked went. Returns 1, else 0,
// and 0 where no view is open under the key. A view opens at its save point
void view_saved(const ViewCfg *args);
void view_unsaved(const ViewCfg *args);
int view_modified(const ViewCfg *args);
// The text of the view under `key` written to its file, the whole path `full`, as the tree writes every file. A paged
// text goes through its pages. Returns 1 with the view's save point where it is, or 0 with no save point and why
// written into `err_msg`
int view_save(const ViewSaveCfg *args);
// The save of the view under `key` begun on a worker, which writes the text as it is now. Only a paged text of this
// machine has such a save, and any other gives VIEW_SAVE_NONE with nothing written. `written` runs on the worker
// with the file as it is and the new file beside it, before the one takes the place of the other.
//
// Then how the save under `key` stands. The first call after its work ends puts the save point where the save began.
// The call gives an end or a refusal once, and it writes the reason of a refusal into `err_msg`
ViewSaveState view_save_begin(const ViewSaveCfg *args);
ViewSaveState view_save_state(const ViewSaveCfg *args);
// The mark of the file at `full` as it is now, from the time of its last write and its size, into `mark`. A clock of
// files can give two writes one time, and thus the size counts too. 1, or 0 where no file is there
int view_file_mark(const char *full, unsigned long long *mark);
// The mark of the view's file, as the view knows it, set to `mark`. Returns the mark before, 0 for none
unsigned long long view_disk_mark(const ViewDiskCfg *args);
// The change of the view's file at `full` put into the view as one step at its save point. The edits not saved go after
// it, each at the lines where the change left its place, and the cursor stays on its line. A paged text with no edit
// gives VIEW_DISK_REREAD, and its steps go
ViewDisk view_disk_take(const ViewDiskCfg *args);
// The place of the cell `column` of the row `row` from the top of the view under `key`. Its line goes into `line`,
// past the lines a closed fold hides. Its column in units goes into `col`, the line's end where the cell is past it.
// Returns 1, or 0 where no view is open under the key
int view_position_at(const ViewRowCfg *args);
// The word at `line`, `col` of the view under `key`, in units: the word the place touches, inside it or at either
// end. Its first unit goes into `from`, the unit after it into `to`, and its UTF-8 into `word`, sized for `capacity`.
// Returns 1, or 0 where no word is there or no view is open under the key.
//
// Then the word before the cursor, the prefix a completion answers. Its first unit goes into `from`, and its text
// into `prefix`. Returns 1 with an empty prefix where no word is before the cursor, or 0 where no view is open under
// the key
int view_word_at(const ViewLineCfg *args);
int view_prefix(const ViewFromCfg *args);
// The minimap's lines from `first` to `last` of the view under `key` written into `out` as `{"from", "bars"}`. Each
// line gets the bars its words make, each `[start, width, name]` in cells. A tab is as many cells as the indentation's
// step leaves to its stop. Every run of characters that are not blanks is one bar, named for the run it is in. A line
// the text does not hold is empty. Returns 1, or 0 where no view is open under
// the key
struct ViewLineCfg
{
    const char *key;
    unsigned long long line_value;
    unsigned long long col_value;
    unsigned long long *from;
    unsigned long long *to;
    char *word_text;
    unsigned long long capacity;
};

struct ViewRowCfg
{
    const char *key;
    unsigned long long row;
    unsigned long long column;
    unsigned long long *line;
    unsigned long long *col;
};

struct ViewOutCfg
{
    const char *key;
    VerbaLinea *out;
    unsigned long long first;
    unsigned long long last;
};

struct ViewFromCfg
{
    const char *key;
    unsigned long long *from;
    unsigned long long capacity;
    char *prefix;
};

struct ViewCursorCfg
{
    const char *key;
    Position *cursor;
    Position *anchor;
};

struct ViewInputCfg
{
    const char *key;
    const ViewInput *input;
    VerbaLinea *err_msg;
};

struct ViewCfg
{
    const char *key;
    const char *path;
};

struct ViewPathTypeCfg
{
    const char *key;
    char *path_out;
};

struct ViewFullTypeCfg
{
    const char *key;
    char *full_out;
};

struct ViewFullCfg
{
    const char *key;
    const char *full;
};

struct ViewSaveCfg
{
    const char *key;
    const char *full;
    VerbaLinea *err_msg;
    void (*written)(const ViewWrittenCfg *args);
    void *context;
};

struct ViewDiskCfg
{
    const char *key;
    const char *full;
    unsigned long long mark;
    VerbaLinea *err_msg;
};

// a file that a save is to replace, and the new file written beside it
struct ViewWrittenCfg
{
    const char *file;
    const char *adjacent;
    void *context;
};

typedef struct
{
    int (*save)(const ViewSaveCfg *args);
    ViewSaveState (*begin)(const ViewSaveCfg *args);
    ViewSaveState (*state)(const ViewSaveCfg *args);
} ViewSaveNs;
EMBED_TABLE_LAYOUT(ViewSaveNs, save, begin, state);
EMBED_TABLE_STORAGE ViewSaveNs view_save_table EMBED_UNUSED = {
    .save = view_save,
    .begin = view_save_begin,
    .state = view_save_state,
};

typedef struct
{
    int (*open)(const ViewCfg *args);
    void (*close)(const ViewCfg *args);
    int (*changed_clear)(const ViewCfg *args);
    void (*saved)(const ViewCfg *args);
    void (*unsaved)(const ViewCfg *args);
    int (*modified)(const ViewCfg *args);
} ViewNs;
EMBED_TABLE_LAYOUT(ViewNs, open, close, changed_clear, saved, unsaved, modified);
EMBED_TABLE_STORAGE ViewNs view_table EMBED_UNUSED = {
    .open = view_open,
    .close = view_close,
    .changed_clear = view_changed_clear,
    .saved = view_saved,
    .unsaved = view_unsaved,
    .modified = view_modified,
};

typedef struct
{
    int (*input)(const ViewInputCfg *args);
} ViewInputNs;
EMBED_TABLE_LAYOUT(ViewInputNs, input);
EMBED_TABLE_STORAGE ViewInputNs view_input_table EMBED_UNUSED = {
    .input = editor_view_input,
};

typedef struct
{
    int (*cursor)(const ViewCursorCfg *args);
} ViewCursorNs;
EMBED_TABLE_LAYOUT(ViewCursorNs, cursor);
EMBED_TABLE_STORAGE ViewCursorNs view_cursor_table EMBED_UNUSED = {
    .cursor = view_cursor,
};

typedef struct
{
    int (*path)(const ViewPathTypeCfg *args);
} ViewPathTypeNs;
EMBED_TABLE_LAYOUT(ViewPathTypeNs, path);
EMBED_TABLE_STORAGE ViewPathTypeNs view_path_type EMBED_UNUSED = {
    .path = view_path,
};

typedef struct
{
    int (*served_set)(const ViewFullCfg *args);
    int (*serving)(const ViewFullCfg *args);
} ViewFullNs;
EMBED_TABLE_LAYOUT(ViewFullNs, served_set, serving);
EMBED_TABLE_STORAGE ViewFullNs view_full EMBED_UNUSED = {
    .served_set = view_served_set,
    .serving = view_serving,
};

typedef struct
{
    int (*serve)(const ViewFullTypeCfg *args);
} ViewFullTypeNs;
EMBED_TABLE_LAYOUT(ViewFullTypeNs, serve);
EMBED_TABLE_STORAGE ViewFullTypeNs view_full_type EMBED_UNUSED = {
    .serve = view_serve,
};

typedef struct
{
    int (*position_at)(const ViewRowCfg *args);
} ViewRowNs;
EMBED_TABLE_LAYOUT(ViewRowNs, position_at);
EMBED_TABLE_STORAGE ViewRowNs view_row EMBED_UNUSED = {
    .position_at = view_position_at,
};

typedef struct
{
    int (*word_at)(const ViewLineCfg *args);
} ViewLineNs;
EMBED_TABLE_LAYOUT(ViewLineNs, word_at);
EMBED_TABLE_STORAGE ViewLineNs editor_view_line EMBED_UNUSED = {
    .word_at = view_word_at,
};

typedef struct
{
    int (*prefix)(const ViewFromCfg *args);
} ViewFromNs;
EMBED_TABLE_LAYOUT(ViewFromNs, prefix);
EMBED_TABLE_STORAGE ViewFromNs editor_view_from EMBED_UNUSED = {
    .prefix = view_prefix,
};

#endif
