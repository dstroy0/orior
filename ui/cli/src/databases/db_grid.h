// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_grid.h: the right column of the Database tool as the window reads it, the result of a statement as numbers. The
// grid takes the answer of a run into two movable cells, and reads each by copy. The head holds the label and type of
// each column, the sentence of the result, and its message lines. The stretch holds the stored rows: one start a cell
// into one text of the bytes of each cell, and a null flag a cell.
//
// The width of a column in characters is the longest of its label and the cells of its first rows, cut to a max. Its
// start is the sum of the widths before it, and the call sets both once as it takes the answer. The draw gives the
// first and last row that it shows as two numbers. The step reads the rows that the stretch lacks from the run in one
// read. It reads as far ahead as their speed carries the rows over two reads. It lets go of the rows far behind first
// (db_grid.c)
#ifndef DB_GRID_H
#define DB_GRID_H
#include "db.h"
#include "embed_dispatch_layout.h"

typedef struct CliDbGridCfg CliDbGridCfg;
typedef struct CliDbGridStepCfg CliDbGridStepCfg;

// the types of rows: a row of cells, a row still to come, and the row past the read rows while the server has
// more. Also a line of a failure, and a notice or what a statement with no rows did
#define CLI_DB_GRID_ROW_CELLS 0u
#define CLI_DB_GRID_ROW_WAIT 1u
#define CLI_DB_GRID_ROW_MORE 2u
#define CLI_DB_GRID_ROW_FAILURE 3u
#define CLI_DB_GRID_ROW_NOTICE 4u

// the rows that set a width, the max characters of a column and the characters between columns. The rows of a read at
// the least, and the spare rows each side of the view. The rows of a page, and the rest after which the rows stay
// still. The share in hundredths that a new value moves a smoothed one
#define CLI_DB_GRID_WIDTH_ROWS 50u
#define CLI_DB_GRID_WIDTH_MAX 40u
#define CLI_DB_GRID_WIDTH_GAP 2u
#define CLI_DB_GRID_SPARE 40ULL
#define CLI_DB_GRID_PAGE 200ULL
#define CLI_DB_GRID_REST_MS 400ULL
#define CLI_DB_GRID_SHARE 40ULL

// the max bytes of the text of a row and of a cell with their ends, in a copy out of the grid
#define CLI_DB_GRID_ROW_TEXT 4096u
#define CLI_DB_GRID_CELL_TEXT 1024u

// A column: its label and its type with their bytes, each in the column's own bytes, and whether its values are
// numbers. Its width in characters, and its start in characters from the column of the pan, below 0 for one off to the
// left
typedef struct
{
    const char *label;
    unsigned long long label_length;
    const char *type;
    unsigned long long type_length;
    int numeric;
    unsigned int width;
    long long start;
    char label_copied[NAME_MAX_LEN];
    char type_copied[NAME_MAX_LEN];
} CliDbGridColumn;

// A row: its type, and its text with its bytes. A line of a failure or of a notice goes into the row's own bytes, cut
// to CLI_DB_GRID_ROW_TEXT. A row that waits shows its word
typedef struct
{
    unsigned int type;
    const char *text;
    unsigned long long length;
    char text_copied[CLI_DB_GRID_ROW_TEXT];
} CliDbGridRow;

// A cell: its text with its bytes in the cell's own bytes, cut to CLI_DB_GRID_CELL_TEXT, and the word EMBED_NULL for a
// null cell. Also whether it is null, and whether the values of its column are numbers
typedef struct
{
    const char *text;
    unsigned long long length;
    int null;
    int numeric;
    char text_copied[CLI_DB_GRID_CELL_TEXT];
} CliDbGridCell;

// the answer of a run: `size` bytes of `answer`, the JSON of cli_db_run, its rows read on from `open`. The connection
// `title`, or its `failure` where `answer` is EMBED_NULL: 1, or 0 where the cells have no room.
//
// The grid emptied, its cells released, and set as a run on `title` with no answer yet where `title` is not EMBED_NULL.
// That happens only where `open` is EMBED_NULL or the run is `open`'s. The title of the grid with its bytes in
// `length_out`, and the sentence of the result the same. The count of columns, and the column `column_at` in `column`:
// 1, or 0 past the last.
//
// The count of rows: the read rows and one more while the server has more, or the message lines. The row `at` in `row`.
// The cell of the row `at` at the column `column_at` in `cell`: 1, or 0 where the grid lacks the row or past the last.
// The first and last row on show, `first` and `last`, with no read and no take. The count of stored rows, and the first
// of them in `first_out`. The open connection of the rows, EMBED_NULL for none
int cli_db_grid_adopt(const CliDbGridCfg *args);
void cli_db_grid_clear(const CliDbGridCfg *args);
const char *cli_db_grid_title(const CliDbGridCfg *args);
const char *cli_db_grid_head_text(const CliDbGridCfg *args);
unsigned int cli_db_grid_columns(const CliDbGridCfg *args);
int cli_db_grid_column(const CliDbGridCfg *args);
unsigned long long cli_db_grid_rows(const CliDbGridCfg *args);
int cli_db_grid_row(const CliDbGridCfg *args);
int cli_db_grid_cell(const CliDbGridCfg *args);
void cli_db_grid_reach(const CliDbGridCfg *args);
unsigned long long cli_db_grid_stored(const CliDbGridCfg *args);
CliDbOpen *cli_db_grid_open(const CliDbGridCfg *args);
// The grid begun, with `woken` to wake the view's thread as a page ends. Whether a thread reads a page from the
// connection `open`, which no other work can then use. The same, and the step then closes `open` as the page ends. The
// page that is out waited for, at once where none is out
void cli_db_grid_begin(const CliDbGridCfg *args);
int cli_db_grid_paging(const CliDbGridCfg *args);
int cli_db_grid_let_go(const CliDbGridCfg *args);
void cli_db_grid_waited(const CliDbGridCfg *args);
struct CliDbGridCfg
{
    void (*woken)(void);
    const char *answer;
    unsigned long long size;
    const CliDbFailure *failure;
    CliDbOpen *open;
    const char *title;
    unsigned long long at;
    unsigned int column_at;
    CliDbGridColumn *column;
    CliDbGridRow *row;
    CliDbGridCell *cell;
    unsigned long long *length_out;
    unsigned long long first;
    unsigned long long last;
    unsigned long long *first_out;
};

typedef struct
{
    int (*adopt)(const CliDbGridCfg *args);
    void (*clear)(const CliDbGridCfg *args);
    const char *(*title)(const CliDbGridCfg *args);
    const char *(*head_text)(const CliDbGridCfg *args);
    unsigned int (*columns)(const CliDbGridCfg *args);
    int (*column)(const CliDbGridCfg *args);
    unsigned long long (*rows)(const CliDbGridCfg *args);
    int (*row)(const CliDbGridCfg *args);
    int (*cell)(const CliDbGridCfg *args);
    void (*reach)(const CliDbGridCfg *args);
    unsigned long long (*stored)(const CliDbGridCfg *args);
    CliDbOpen *(*open)(const CliDbGridCfg *args);
    void (*begin)(const CliDbGridCfg *args);
    int (*paging)(const CliDbGridCfg *args);
    int (*let_go)(const CliDbGridCfg *args);
    void (*waited)(const CliDbGridCfg *args);
} CliDbGridNs;
EMBED_TABLE_LAYOUT(CliDbGridNs, adopt, clear, title, head_text, columns, column, rows, row, cell, reach, stored, open,
                   begin, paging, let_go, waited);
EMBED_TABLE_STORAGE CliDbGridNs cli_db_grid EMBED_UNUSED = {
    .adopt = cli_db_grid_adopt,
    .clear = cli_db_grid_clear,
    .title = cli_db_grid_title,
    .head_text = cli_db_grid_head_text,
    .columns = cli_db_grid_columns,
    .column = cli_db_grid_column,
    .rows = cli_db_grid_rows,
    .row = cli_db_grid_row,
    .cell = cli_db_grid_cell,
    .reach = cli_db_grid_reach,
    .stored = cli_db_grid_stored,
    .open = cli_db_grid_open,
    .begin = cli_db_grid_begin,
    .paging = cli_db_grid_paging,
    .let_go = cli_db_grid_let_go,
    .waited = cli_db_grid_waited,
};

// the step at `now_ms`: one read of the rows that the view reaches and the stretch lacks, given to a thread. The rows
// of the read that ended put in the grid, and the rows outside the stretch let go. 1 where the rows changed. A pan of
// `columns` whole columns, inside the columns: 1 where it moved. The key `name`: Left and Right pan one column, Home to
// the first and End to the last; 1 where the grid took it. The time of the next read: `now_ms` while the view reaches
// rows that the stretch lacks and the server took the last read, else 0
int cli_db_grid_read_ahead(const CliDbGridStepCfg *args);
int cli_db_grid_pan(const CliDbGridStepCfg *args);
int cli_db_grid_key(const CliDbGridStepCfg *args);
unsigned long long cli_db_grid_deadline_ms(const CliDbGridStepCfg *args);
struct CliDbGridStepCfg
{
    unsigned long long now_ms;
    int columns;
    const char *name;
};

typedef struct
{
    int (*step)(const CliDbGridStepCfg *args);
    int (*pan)(const CliDbGridStepCfg *args);
    int (*key)(const CliDbGridStepCfg *args);
    unsigned long long (*deadline_ms)(const CliDbGridStepCfg *args);
} CliDbGridStepNs;
EMBED_TABLE_LAYOUT(CliDbGridStepNs, step, pan, key, deadline_ms);
EMBED_TABLE_STORAGE CliDbGridStepNs cli_db_grid_step EMBED_UNUSED = {
    .step = cli_db_grid_read_ahead,
    .pan = cli_db_grid_pan,
    .key = cli_db_grid_key,
    .deadline_ms = cli_db_grid_deadline_ms,
};

#endif
