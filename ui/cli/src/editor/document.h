// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document.h: the texts open in the editors of the window, each a list of lines of UTF-16 units. A text splits at each
// "\n", with a "\r" before it taken off. A view writes each change to a text into the store as it makes it, as the
// edits of its document (view.c). A text stored here goes once its holder lets it go.
//
// Find runs here, for every search of the find bar of a view. For text sought as it is, with case, or without case
// where it is ASCII, the sift reads the lines of the text joined. It reads in one pass, a block of units at a time, and
// each line ends with "\n", which no line or query holds. For a pattern, and for text sought without case outside
// ASCII, the call matches a line at a time. So it does for whole words beside a character outside ASCII. It uses the
// regular expressions that the colorer reads.
//
// The calls are in document.c, document_store.c and diff.c
#ifndef DOCUMENT_H
#define DOCUMENT_H
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../command_line/cli_internal.h"
#include "embed_dispatch_layout.h"

typedef struct CliDocumentKeyCfg CliDocumentKeyCfg;
typedef struct CliDocumentErrMsgCfg CliDocumentErrMsgCfg;
typedef struct CliDocumentLinesCfg CliDocumentLinesCfg;
typedef struct CliDocumentOutCfg CliDocumentOutCfg;
typedef struct CliDocumentOutNeedleCfg CliDocumentOutNeedleCfg;
typedef struct CliDocumentLinesOutCfg CliDocumentLinesOutCfg;
typedef struct CliDocumentOutKeyHeadInputCfg CliDocumentOutKeyHeadInputCfg;
typedef struct CliDocumentKeyLineCfg CliDocumentKeyLineCfg;
typedef struct CliDocumentTextCfg CliDocumentTextCfg;
typedef struct CliDocumentLineUnitsCfg CliDocumentLineUnitsCfg;
typedef struct CliDocumentUnitsCfg CliDocumentUnitsCfg;
typedef struct CliDocumentOutThenCfg CliDocumentOutThenCfg;
typedef struct CliDocumentKeyLowCfg CliDocumentKeyLowCfg;
typedef struct CliDocumentKeyFromCfg CliDocumentKeyFromCfg;
typedef struct CliDocumentKeyGrammarCfg CliDocumentKeyGrammarCfg;
typedef struct CliDocumentContextCfg CliDocumentContextCfg;
typedef struct CliDocumentTextSizeCfg CliDocumentTextSizeCfg;
typedef struct CliDocumentUnitsCountCfg CliDocumentUnitsCountCfg;
typedef struct CliDocumentCfg CliDocumentCfg;
typedef struct CliDocumentColoredCfg CliDocumentColoredCfg;
typedef struct CliDocumentKeyColumnsCfg CliDocumentKeyColumnsCfg;
typedef struct CliDocumentOutGrammarCfg CliDocumentOutGrammarCfg;

// A place in a text: its line and its col, both from 0, the col in UTF-16 units
typedef struct
{
    unsigned long long line;
    unsigned long long col;
} CliPosition;

// One change between an older text and a newer, passed to a caller with its `context`. The lines of the newer text from
// `now_from` to before `now_to` are in place of those of the older from `then_from` to before `then_to`, lines counted
// from 0. A change that only takes lines out has `now_to` at `now_from`. One that only puts lines in has `then_to` at
// `then_from`.
typedef struct
{
    void *context;
    unsigned int now_from;
    unsigned int now_to;
    unsigned int then_from;
    unsigned int then_to;
} CliEachHunkCfg;

// One edit of a change, as the document of a view writes it: the span that it removes, and what it writes, `length`
// bytes
typedef struct
{
    CliPosition from;
    CliPosition to;
    const char *text;
    unsigned long long length;
} CliEdit;

// How many lines a text holds, and how many units in all
typedef struct
{
    unsigned long long lines;
    unsigned long long units;
} CliShape;

// What find seeks and how, as the find bar of a view sets it:
//
// - `query`: the query
// - `regex`: a pattern or not
// - `match_case`: with case or not
// - `word_text`: whole words or not
typedef struct
{
    const char *query;
    int regex;
    int match_case;
    int word_text;
} CliDocNeedle;

// the state of a line where the walk did not color it, and the place of its runs where it saves none
#define CLI_DOC_UNCOLORED 0xffffffffu
#define CLI_DOC_NO_RUNS 0xffffffffu

// The lines of a text, of UTF-16 units, in storage that the holder gives:
//
// - `unit`, `units_max` and `used`: the units
// - `start` and `length`: where each line starts in the units, and how many it holds
// - `lines_max`, `lines` and `full`: the lines
// - `crlf`: whether the read found the lines ending in a carriage return and a newline
//
// For a text that the walk colors, and NULL for a text that it does not:
//
// - `begun` and `ended`: the state that the walk colored each line from, and the state that it ends in,
//   CLI_DOC_UNCOLORED for a line not colored
// - `regions`: the regions that the roles of its grammar open and close on it, as the walk colored it
//   (document_internal.h)
// - `runs`: the place of the runs that the walk found on it, among the saved runs of the text, CLI_DOC_NO_RUNS where
//   it saves none
typedef struct
{
    unsigned short *unit;
    unsigned long long units_max;
    unsigned long long used;
    unsigned long long *start;
    unsigned long long *length;
    unsigned int lines_max;
    unsigned int lines;
    int full;
    int crlf;
    unsigned int *begun;
    unsigned int *ended;
    unsigned int *regions;
    unsigned int *runs;
} CliLines;

// the lines of a text, `size` bytes of UTF-8, split at each "\n", into `lines` (document.c)
void cli_document_lines_get(const CliDocumentTextSizeCfg *args);
// the shape of the lines
CliShape cli_document_shape_get(const CliDocumentLinesOutCfg *args);
// the character at `at` of `count` UTF-16 units, with the units that it takes into `consumed`. The call reads a
// surrogate pair as one character, and an unpaired surrogate as U+FFFD, as from_utf16_lossy reads them
unsigned int cli_document_unit_character(const CliDocumentUnitsCfg *args);
// the same units, written as a JSON string
void cli_document_units_write(const CliDocumentUnitsCountCfg *args);
// the same units, written as UTF-8
void cli_document_units_utf8(const CliDocumentUnitsCountCfg *args);
// the matches that find gives for lines, each `[line, from col, to col]`, written as a JSON array. The call searches
// lines until it finds `max`, and searches each line whole. The return is 1, or 0 with the reason where a pattern does
// not read or the cells cannot meet the search
int cli_document_find_in(const CliDocumentLinesOutCfg *args);
// the same matches each passed to `each` with its line, from col and to col, once the search is whole
typedef void (*CliFound3)(const CliFound3Cfg *args);
int cli_document_find_each(const CliDocumentLinesCfg *args);

// `size` bytes of `text`, stored under `key` in place of what the store had there, with its shape into `shape`. The
// return is 1, or 0 where the store holds no more texts (document_store.c)
int cli_document_store(const CliDocumentTextCfg *args);
// the text under `key`, let go
void cli_document_release(const CliDocumentCfg *args);
// whether the read of the text stored under `key` found its lines ending in a carriage return and a newline
int cli_document_crlf(const CliDocumentCfg *args);
// whether the store holds a text under `key`, with its shape into `shape`
int cli_document_shape(const CliDocumentTextCfg *args);

// The marks of a stored text: its lines, and whether it is a paged text. Then the serial of its lines and states, the
// count of its states, and the count of its colors
typedef struct
{
    unsigned long long lines;
    int paged;
    unsigned long long serial;
    unsigned int states;
    unsigned int colors;
} CliDocumentMarks;
// The marks of the text stored under `key` read into `marks` as one job of the store. 1, or 0 with the marks zero where
// the store holds no text under the key (document_store.c)
int cli_document_marks(const char *key, CliDocumentMarks *marks);
// the changes that `changes` writes, `count` of them, with the edits of each, `edits[at]` of them. No two of them
// overlap. Each goes against the text as it was before any. The call writes them from the last to the first, as a view
// writes them. The return is 1 with the shape. It is 0 with the reason written where the store holds no text or an edit
// does not fit it, and then the text goes
int cli_document_edit(const CliDocumentErrMsgCfg *args);
// the units of the line `line` of the text read whole under `key`, from its unit `from` on, copied into `dst`. That is
// `capacity` of them at the max, with the count of the line into `count`. The return is 1, or 0 with `count` 0 where
// the store holds no such text or line
unsigned long long cli_document_line_units(const CliDocumentLineUnitsCfg *args);
// whether the text knows the file of the last commit, stored beside it, or that there is none
int cli_document_has_head(const CliDocumentCfg *args);
// the changes of the text read whole under `key` against its file as the last commit has it (document_store.c, diff.c).
// The call passes each to `each` with `context`, in order. Where `head_given`, the call first stores `head`,
// `head_size` bytes, beside the text as that file, NULL for a file that the last commit does not hold. The return is 1,
// or 0 where the store holds no such text or does not know the file of the last commit. The same is true where that
// file is none, or the texts are too far apart
int cli_document_changes(const CliDocumentOutKeyHeadInputCfg *args);
// the units of the line `line` of that file, copied into `dst`, `capacity` at max, with the count of the line into
// `count`. The return is 1, or 0 with `count` 0 where the store holds no such text, file or line
unsigned long long cli_document_head_line_units(const CliDocumentLineUnitsCfg *args);
// the changes between the lines of `then` and the lines of `now`, each passed to `each` with `context` in order
// (diff.c). The call first sets aside the lines that the two share at their start and end. Then it runs the shortest
// edit of Myers on the rest. It reads each line as its hash, and checks it against the other where the hashes agree.
// The return is 1, or 0 where the edit takes more than CLI_DIFF_MAX_EDITS rounds or the texts are too far apart. The
// same is true where the cells cannot meet the capacity of the edit
int cli_diff_line_changes(const CliDocumentOutThenCfg *args);
// the matches that find gives for the text under `key` (document_store.c)
int cli_document_find(const CliDocumentOutNeedleCfg *args);

// the most lines above a run of lines with no colors that the walk colors with the run, from root. It does so where the
// line above the run ends in no known state
#define CLI_DOC_PREFIX 300u

// what the walk calls on its thread after a step that passes on the colors or folds of lines that a view reads. The
// call takes no argument: the runs of the lines are in the branch for the reader. cli_document_colored_wake calls it
// too
typedef void (*CliDocColored)(void);
// A read of the names that the tokens of the text under `key` take. That is the names table of its grammar, which the
// grammar store owns (highlight.h). The empty name is first, and the name of a run is a place among them. `name` is a
// place, `text` a name to find, and `out` the line that a name goes after. `serial` takes the serial of the table at
// its build
typedef struct
{
    const char *key;
    unsigned int name;
    const char *text;
    VerbaLinea *out;
    unsigned int *serial;
} CliDocumentNamesCfg;
// how many names the tokens of the text take. The call writes the serial of the table into `serial` where that is not
// NULL. The return is 0 where the store holds no text under `key` (document_branch.c)
unsigned int cli_document_names_count(const CliDocumentNamesCfg *args);
// the name at `name`, put after `out`: 1, or 0 where the store holds no text under `key` or no name is at `name`
// (document_branch.c)
int cli_document_name_read(const CliDocumentNamesCfg *args);
// the place of the name `text`: the count of names where no name is `text`, and 0 where the store holds no text under
// `key` (document_branch.c)
unsigned int cli_document_name_place(const CliDocumentNamesCfg *args);
// the colors that the walk works out from now on, passed to `colored`, or to nowhere where it is NULL. Where `threaded`
// is 1, walkers on threads of their own walk them out (document_branch.c)
void cli_document_colors_to(const CliDocumentColoredCfg *args);
// the grammar under `grammar` set to color the text under `key`, or no grammar where `grammar` is empty. The call takes
// the colors off every line of the text and wakes the walk. The return is 1, or 0 where the store holds no text under
// `key` (document_branch.c)
int cli_document_colored_by(const CliDocumentKeyGrammarCfg *args);
// the walk of every text, taken to its end on the thread of the caller (document_branch.c)
void cli_document_walk(void);
// the telemetry of the walk turned on. Each step writes to the error stream a line with the key of the text, the lines
// that it colored and the origin (document_branch.c)
void cli_document_telemetry_on(void);
// the telemetry of the walk turned off (document_branch.c)
void cli_document_telemetry_off(void);
// how many walkers walk the texts' colors out on threads of their own now (document_branch.c)
unsigned int cli_document_walkers(void);
// The lines from `first` to `last` of the text under `key` go after `out`, the caller's line, as UTF-8. A "\n"
// follows each line but the last. The state of the first line goes into `state`, `capacity` bytes. The state is root
// where the walk has not colored the line, and empty where it does not fit. Returns 1, or 0 where `key` holds no text
// or `out` cannot hold the lines (document_branch.c)
int cli_document_lines_read(const CliDocumentKeyCfg *args);
// the same lines, read into a cell of the document module for this call alone and given to `each` with `context`. The
// call writes the state as above. The cell goes back before the call returns. The return is 1, or 0 where the store
// holds no text under `key` or the cells cannot meet the lines (document_branch.c)
int cli_document_lines_each(const CliDocumentKeyCfg *args);
// the lines of the text under `key` that the walk colors, from `*low` to before `*high`. For a paged text, those are
// the lines that the view mirrors, and for any other text every line. The return is 1, or 0 where the store holds no
// text under `key` (document_branch.c)
int cli_document_bounds(const CliDocumentKeyLowCfg *args);
// The text read whole under `key` goes to `each` with `context` as UTF-8, its lines joined by "\n" and a NUL after the
// last. The text sits in a cell of the document module for this call alone, and the cell goes back before the call
// returns. Returns 1, or 0 where `key` holds no text read whole or the cells cannot meet it (document_branch.c)
int cli_document_text_each(const CliDocumentKeyCfg *args);
// the text read whole under `key`, put into `out` a line at a time, with its characters as the file had them. Each line
// but the last ends as in the file: with a newline, or with a carriage return and a newline. `out` passes its bytes on
// as it fills, as the line of the file writer does. The return is 1. It is 0 with the reason in `err_msg` where the
// store holds no text read whole under `key`, or where `out` refuses its bytes (document_branch.c)
int cli_document_file_put(const CliDocumentOutCfg *args);
// the lines from `from` to before `to` of the branch under `key`, now the lines that the view mirrors: those about the
// view. The call passes on a line that the view did not mirror before with the runs that the walk saved for it. The
// walk colors it again where it saves none. The walk colors the lines outside them and passes on no runs for them. The
// return is 1, or 0 where the store holds no text under `key`. A text passes on the runs of every line until the view
// names the lines that it mirrors (document_branch.c)
int cli_document_cache(const CliDocumentKeyFromCfg *args);
// the `count` lines at `number`, in order, of the text under `key`, walked where they save no runs yet. Where
// `mirrored` is 1, the call records the lines that a mirrored view shows. The return is 1, or 0 where the store holds
// no text under the key (document_branch.c)
typedef struct
{
    const char *key;
    const unsigned long long *number;
    unsigned long long count;
    int mirrored;
} CliDocumentRunsCfg;
int cli_document_runs_walk(const CliDocumentRunsCfg *args);
// A read of the runs the document saves for the line `line` of the text under `key`. Where `mirrored` is 1, the line's
// runs end at the columns its mirrored view shows. `run` is a run of the line, `column` takes its first column, and
// `name` takes its name's place among the names the text's tokens take
typedef struct
{
    const char *key;
    unsigned long long line;
    int mirrored;
    unsigned int run;
    unsigned int *column;
    unsigned int *name;
} CliDocumentLineRunCfg;
// how many runs the line saves: 0 where it saves none or the store holds no text under `key` (document_branch.c)
unsigned int cli_document_line_runs(const CliDocumentLineRunCfg *args);
// the run `run`'s column and name written where each is not NULL: 1, or 0 where the line saves no run `run`
// (document_branch.c)
int cli_document_line_run(const CliDocumentLineRunCfg *args);
// One bar of the minimap, a run the grammar names: its first cell, its width in cells and its name
typedef struct
{
    unsigned int start;
    unsigned int width;
    unsigned int name;
} CliDocumentMapBar;
// The head of a movable cell of the minimap's lines: the first line and how many, and the bars of them all. The bars'
// first places follow the head, one for each line and one more, then the bars. The bars of a line go from its place to
// the next line's place
typedef struct
{
    unsigned long long from;
    unsigned int count;
    unsigned int bars;
} CliDocumentMapHead;
// the offset in a map's cell of the place of line `at_`'s first bar, and of bar `bar_` of a map of `count_` lines
#define CLI_DOCUMENT_MAP_LINE_AT(at_) (sizeof(CliDocumentMapHead) + ((unsigned long long)(at_) * sizeof(unsigned int)))
#define CLI_DOCUMENT_MAP_BAR_AT(count_, bar_)                                                                          \
    (CLI_DOCUMENT_MAP_LINE_AT((unsigned long long)(count_) + 1ULL) +                                                   \
     ((unsigned long long)(bar_) * sizeof(CliDocumentMapBar)))
// The walk colors the lines from `first` to `last` of the text under `key` where they save no runs. The lines then go
// as bars into the movable cell `map` of `owner`. Each run with a name is a bar and the empty name a gap. A gap that
// opens a line is `tab` cells a unit, and every other run one cell a unit. A line with no runs is one bar of the empty
// name, its units wide, where the text holds its units. Returns the cell, or NULL where the key holds no text or the
// cells cannot meet it.
//
// `capacity` holds the bytes of `map`, and `map` is NULL for no cell. The bars go into `map` where it holds them. Else
// `map` goes back, and a new cell takes its place with half its bytes again as room. The new bytes go into `capacity`.
// Thus a map built again for each frame takes no cell while the lines fit
typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    unsigned int tab;
    const CellOwner *owner;
    const CarcerMovableEntry *map;
    unsigned long long *capacity;
    unsigned long long bytes;
} CliDocumentMapCfg;
const CarcerMovableEntry *cli_document_map_alloc(const CliDocumentMapCfg *args);
// The cell a map of `bytes` goes into, as cli_document_map_alloc gives it. That is `map` where it holds them. Else
// `map` goes back, and a new cell of `owner` takes its place with half the bytes again as room. The new bytes go into
// `capacity`. Returns the cell, or NULL where the cells cannot meet it
const CarcerMovableEntry *cli_document_map_cell(const CliDocumentMapCfg *args);
// the runs that the walk saved on the lines from `first` to `last` of the text under `key`, read for the names among
// them. The call takes each name of two units or more once, and leaves out the name that `cursor` is in or at the end
// of. Each name goes to `each` with `context` as UTF-8 before the call returns. The list lives in the document module
// for this call alone. A paged text holds no units here and gives none
typedef struct
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    CliPosition cursor;
    void (*each)(const CliEachTextLengthCfg *args);
    void *context;
} CliDocumentWordsCfg;
void cli_document_words_each(const CliDocumentWordsCfg *args);
// the lines that open the regions that the line `line` of the text under `key` is in. The call reads them off the
// regions of its lines as the walk colored them. They go into `opener`, outermost first, `max` at max, and the call
// keeps the innermost where more are open. The return is how many, or 0 where the store holds no text under `key`
// (document_branch.c)
unsigned int cli_document_openers(const CliDocumentKeyLineCfg *args);
// the roles of the run that holds the unit `col` of the line `line` of the text under `key`. The name of the run in the
// grammar gives them (symbols.h). The return is 0 where the store holds no text under the key, or the line saves no
// runs, or `col` is before its first run. Roles of the names that wait for a read give the same return
// (document_branch.c)
unsigned int cli_document_run_roles(const CliDocumentKeyLineCfg *args);
typedef void (*CliFoldEach)(const CliFoldEachCfg *args);
// the folds of the text under `key`, as the walk passes them on. Each goes to `each` with its first line and the last
// line it hides. It also tells whether the fold shows the line it closes on after what it hides. They go in the order
// of their first lines, and for a paged text they are those of the lines that the view mirrors alone. There are none
// where the cells cannot meet the capacity that the call finds them in. The return is 1, or 0 where the store holds no
// text under `key` (document_branch.c)
int cli_document_folds_each(const CliDocumentContextCfg *args);

// a branch here under `key` to color the paged text that the pages hold under the same key. The branch reads its lines
// through the pages, and none of them has colors yet. The lines from `from` to before `to` are the lines that the view
// mirrors. The return is 1, or 0 where the pages hold no paged text under `key` or the cells cannot meet the states of
// its lines (document_store.c)
int cli_document_page(const CliDocumentKeyFromCfg *args);
// the changes of the view, written to the paged text under `key` as cli_pages_edit writes them, and its shape written.
// The edits carry the states of the lines they leave, and the lines they write have no colors. The call wakes the walk.
// The return is 1, or 0 with the reason in `err_msg` (document_store.c)
int cli_document_paged_edit(const CliDocumentOutCfg *args);

struct CliDocumentKeyCfg
{
    const char *key;
    unsigned long long first;
    unsigned long long last;
    unsigned long long *size_pointer;
    char *state;
    unsigned long long capacity;
    const CellOwner *owner;
    VerbaLinea *out;
    void (*each)(const CliEachTextLengthCfg *args);
    void *context;
};

struct CliDocumentErrMsgCfg
{
    VerbaLinea *err_msg;
    const char *key;
    CliShape *shape;
    const CliEdit *const *changes;
    const unsigned int *edits;
    unsigned int count_u32;
};

struct CliDocumentLinesCfg
{
    const CliLines *lines;
    const CliDocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
    CliFound3 each;
    void *context;
};

struct CliDocumentOutCfg
{
    VerbaLinea *out;
    VerbaLinea *err_msg;
    const char *key;
    const CliEdit *const *changes;
    const unsigned int *edits;
    unsigned int count_u32;
};

struct CliDocumentOutNeedleCfg
{
    VerbaLinea *out;
    const CliDocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
    const char *key;
};

struct CliDocumentLinesOutCfg
{
    const CliLines *lines;
    VerbaLinea *out;
    const CliDocNeedle *needle;
    unsigned long long max;
    VerbaLinea *err_msg;
};

struct CliDocumentOutKeyHeadInputCfg
{
    const char *key;
    int head_given;
    const char *head;
    unsigned long long head_size;
    void (*each)(const CliEachHunkCfg *args);
    void *context;
};

struct CliDocumentKeyLineCfg
{
    const char *key;
    unsigned int line;
    unsigned long long col;
    unsigned int *opener;
    unsigned int max_u32;
};

struct CliDocumentTextCfg
{
    const char *text;
    unsigned long long size;
    const char *key;
    CliShape *shape;
};

struct CliDocumentLineUnitsCfg
{
    const char *key;
    unsigned long long line;
    unsigned long long *count;
    unsigned short *dst;
    unsigned long long capacity;
    unsigned long long from;
};

struct CliDocumentUnitsCfg
{
    const unsigned short *units;
    unsigned long long count;
    unsigned long long at;
    unsigned long long *consumed;
};

struct CliDocumentOutThenCfg
{
    const CliLines *then;
    const CliLines *now;
    void (*each)(const CliEachHunkCfg *args);
    void *context;
};

struct CliDocumentKeyLowCfg
{
    const char *key;
    unsigned long long *low;
    unsigned long long *high;
};

struct CliDocumentKeyFromCfg
{
    const char *key;
    unsigned long long from;
    unsigned long long to;
};

struct CliDocumentKeyGrammarCfg
{
    const char *key;
    const char *grammar;
};

struct CliDocumentContextCfg
{
    void *context;
    const char *key;
    CliFoldEach each_fold_each;
};

struct CliDocumentTextSizeCfg
{
    const char *text;
    unsigned long long size;
    CliLines *lines_out;
};

struct CliDocumentUnitsCountCfg
{
    const unsigned short *units;
    unsigned long long count;
    VerbaLinea *out;
};

struct CliDocumentCfg
{
    const char *key;
};

struct CliDocumentColoredCfg
{
    CliDocColored colored;
    int threaded;
};

struct CliDocumentKeyColumnsCfg
{
    const char *key;
    unsigned long long columns;
};

struct CliDocumentOutGrammarCfg
{
    VerbaLinea *out;
    const char *grammar;
};

typedef struct
{
    void (*lines_get)(const CliDocumentTextSizeCfg *args);
} CliDocumentTextSizeNs;
EMBED_TABLE_LAYOUT(CliDocumentTextSizeNs, lines_get);
EMBED_TABLE_STORAGE CliDocumentTextSizeNs cli_document_text_size EMBED_UNUSED = {
    .lines_get = cli_document_lines_get,
};

typedef struct
{
    CliShape (*shape_get)(const CliDocumentLinesOutCfg *args);
    int (*find_in)(const CliDocumentLinesOutCfg *args);
} CliDocumentLinesOutNs;
EMBED_TABLE_LAYOUT(CliDocumentLinesOutNs, shape_get, find_in);
EMBED_TABLE_STORAGE CliDocumentLinesOutNs cli_document_lines_out EMBED_UNUSED = {
    .shape_get = cli_document_shape_get,
    .find_in = cli_document_find_in,
};

typedef struct
{
    unsigned int (*unit_character)(const CliDocumentUnitsCfg *args);
} CliDocumentUnitsNs;
EMBED_TABLE_LAYOUT(CliDocumentUnitsNs, unit_character);
EMBED_TABLE_STORAGE CliDocumentUnitsNs cli_document_units EMBED_UNUSED = {
    .unit_character = cli_document_unit_character,
};

typedef struct
{
    void (*units_write)(const CliDocumentUnitsCountCfg *args);
    void (*units_utf8)(const CliDocumentUnitsCountCfg *args);
} CliDocumentUnitsCountNs;
EMBED_TABLE_LAYOUT(CliDocumentUnitsCountNs, units_write, units_utf8);
EMBED_TABLE_STORAGE CliDocumentUnitsCountNs cli_document_units_count EMBED_UNUSED = {
    .units_write = cli_document_units_write,
    .units_utf8 = cli_document_units_utf8,
};

typedef struct
{
    int (*find_each)(const CliDocumentLinesCfg *args);
} CliDocumentLinesNs;
EMBED_TABLE_LAYOUT(CliDocumentLinesNs, find_each);
EMBED_TABLE_STORAGE CliDocumentLinesNs cli_document_lines EMBED_UNUSED = {
    .find_each = cli_document_find_each,
};

typedef struct
{
    int (*store)(const CliDocumentTextCfg *args);
    int (*shape)(const CliDocumentTextCfg *args);
} CliDocumentTextNs;
EMBED_TABLE_LAYOUT(CliDocumentTextNs, store, shape);
EMBED_TABLE_STORAGE CliDocumentTextNs cli_document_text EMBED_UNUSED = {
    .store = cli_document_store,
    .shape = cli_document_shape,
};

typedef struct
{
    unsigned long long (*line_units)(const CliDocumentLineUnitsCfg *args);
    unsigned long long (*head_line_units)(const CliDocumentLineUnitsCfg *args);
} CliDocumentLineUnitsNs;
EMBED_TABLE_LAYOUT(CliDocumentLineUnitsNs, line_units, head_line_units);
EMBED_TABLE_STORAGE CliDocumentLineUnitsNs cli_document_line EMBED_UNUSED = {
    .line_units = cli_document_line_units,
    .head_line_units = cli_document_head_line_units,
};

typedef struct
{
    int (*changes)(const CliDocumentOutKeyHeadInputCfg *args);
} CliDocumentOutKeyHeadInputNs;
EMBED_TABLE_LAYOUT(CliDocumentOutKeyHeadInputNs, changes);
EMBED_TABLE_STORAGE CliDocumentOutKeyHeadInputNs cli_document_out_key_head_input EMBED_UNUSED = {
    .changes = cli_document_changes,
};

typedef struct
{
    int (*line_changes)(const CliDocumentOutThenCfg *args);
} CliDocumentOutThenNs;
EMBED_TABLE_LAYOUT(CliDocumentOutThenNs, line_changes);
EMBED_TABLE_STORAGE CliDocumentOutThenNs cli_document_out_then EMBED_UNUSED = {
    .line_changes = cli_diff_line_changes,
};

typedef struct
{
    void (*release)(const CliDocumentCfg *args);
    int (*crlf)(const CliDocumentCfg *args);
    int (*has_head)(const CliDocumentCfg *args);
} CliDocumentNs;
EMBED_TABLE_LAYOUT(CliDocumentNs, release, crlf, has_head);
EMBED_TABLE_STORAGE CliDocumentNs cli_document EMBED_UNUSED = {
    .release = cli_document_release,
    .crlf = cli_document_crlf,
    .has_head = cli_document_has_head,
};

typedef struct
{
    int (*edit)(const CliDocumentErrMsgCfg *args);
} CliDocumentErrMsgNs;
EMBED_TABLE_LAYOUT(CliDocumentErrMsgNs, edit);
EMBED_TABLE_STORAGE CliDocumentErrMsgNs cli_document_err_msg EMBED_UNUSED = {
    .edit = cli_document_edit,
};

typedef struct
{
    int (*find)(const CliDocumentOutNeedleCfg *args);
} CliDocumentOutNeedleNs;
EMBED_TABLE_LAYOUT(CliDocumentOutNeedleNs, find);
EMBED_TABLE_STORAGE CliDocumentOutNeedleNs cli_document_out_needle EMBED_UNUSED = {
    .find = cli_document_find,
};

typedef struct
{
    void (*colors_to)(const CliDocumentColoredCfg *args);
} CliDocumentColoredNs;
EMBED_TABLE_LAYOUT(CliDocumentColoredNs, colors_to);
EMBED_TABLE_STORAGE CliDocumentColoredNs cli_document_colored EMBED_UNUSED = {
    .colors_to = cli_document_colors_to,
};

typedef struct
{
    int (*colored_by)(const CliDocumentKeyGrammarCfg *args);
} CliDocumentKeyGrammarNs;
EMBED_TABLE_LAYOUT(CliDocumentKeyGrammarNs, colored_by);
EMBED_TABLE_STORAGE CliDocumentKeyGrammarNs cli_document_key_grammar EMBED_UNUSED = {
    .colored_by = cli_document_colored_by,
};

typedef struct
{
    int (*lines_read)(const CliDocumentKeyCfg *args);
    int (*lines_each)(const CliDocumentKeyCfg *args);
    int (*text_each)(const CliDocumentKeyCfg *args);
} CliDocumentKeyNs;
EMBED_TABLE_LAYOUT(CliDocumentKeyNs, lines_read, lines_each, text_each);
EMBED_TABLE_STORAGE CliDocumentKeyNs cli_document_key EMBED_UNUSED = {
    .lines_read = cli_document_lines_read,
    .lines_each = cli_document_lines_each,
    .text_each = cli_document_text_each,
};

typedef struct
{
    int (*bounds)(const CliDocumentKeyLowCfg *args);
} CliDocumentKeyLowNs;
EMBED_TABLE_LAYOUT(CliDocumentKeyLowNs, bounds);
EMBED_TABLE_STORAGE CliDocumentKeyLowNs cli_document_key_low EMBED_UNUSED = {
    .bounds = cli_document_bounds,
};

typedef struct
{
    int (*cache)(const CliDocumentKeyFromCfg *args);
    int (*page)(const CliDocumentKeyFromCfg *args);
} CliDocumentKeyFromNs;
EMBED_TABLE_LAYOUT(CliDocumentKeyFromNs, cache, page);
EMBED_TABLE_STORAGE CliDocumentKeyFromNs cli_document_key_from EMBED_UNUSED = {
    .cache = cli_document_cache,
    .page = cli_document_page,
};

typedef struct
{
    unsigned int (*openers)(const CliDocumentKeyLineCfg *args);
    unsigned int (*run_roles)(const CliDocumentKeyLineCfg *args);
} CliDocumentKeyLineNs;
EMBED_TABLE_LAYOUT(CliDocumentKeyLineNs, openers, run_roles);
EMBED_TABLE_STORAGE CliDocumentKeyLineNs cli_document_key_line EMBED_UNUSED = {
    .openers = cli_document_openers,
    .run_roles = cli_document_run_roles,
};

typedef struct
{
    int (*folds_each)(const CliDocumentContextCfg *args);
} CliDocumentContextNs;
EMBED_TABLE_LAYOUT(CliDocumentContextNs, folds_each);
EMBED_TABLE_STORAGE CliDocumentContextNs cli_document_context EMBED_UNUSED = {
    .folds_each = cli_document_folds_each,
};

typedef struct
{
    int (*paged_edit)(const CliDocumentOutCfg *args);
    int (*file_put)(const CliDocumentOutCfg *args);
} CliDocumentOutNs;
EMBED_TABLE_LAYOUT(CliDocumentOutNs, paged_edit, file_put);
EMBED_TABLE_STORAGE CliDocumentOutNs cli_document_out EMBED_UNUSED = {
    .paged_edit = cli_document_paged_edit,
    .file_put = cli_document_file_put,
};

typedef struct
{
    unsigned int (*count)(const CliDocumentNamesCfg *args);
    int (*read)(const CliDocumentNamesCfg *args);
    unsigned int (*place)(const CliDocumentNamesCfg *args);
} CliDocumentNamesNs;
EMBED_TABLE_LAYOUT(CliDocumentNamesNs, count, read, place);
EMBED_TABLE_STORAGE CliDocumentNamesNs cli_document_names EMBED_UNUSED = {
    .count = cli_document_names_count,
    .read = cli_document_name_read,
    .place = cli_document_name_place,
};

typedef struct
{
    int (*runs_walk)(const CliDocumentRunsCfg *args);
} CliDocumentRunsNs;
EMBED_TABLE_LAYOUT(CliDocumentRunsNs, runs_walk);
EMBED_TABLE_STORAGE CliDocumentRunsNs cli_document_runs EMBED_UNUSED = {
    .runs_walk = cli_document_runs_walk,
};

typedef struct
{
    unsigned int (*count)(const CliDocumentLineRunCfg *args);
    int (*read)(const CliDocumentLineRunCfg *args);
} CliDocumentLineRunNs;
EMBED_TABLE_LAYOUT(CliDocumentLineRunNs, count, read);
EMBED_TABLE_STORAGE CliDocumentLineRunNs cli_document_line_run_table EMBED_UNUSED = {
    .count = cli_document_line_runs,
    .read = cli_document_line_run,
};

typedef struct
{
    const CarcerMovableEntry *(*map_alloc)(const CliDocumentMapCfg *args);
    const CarcerMovableEntry *(*map_cell)(const CliDocumentMapCfg *args);
} CliDocumentMapNs;
EMBED_TABLE_LAYOUT(CliDocumentMapNs, map_alloc, map_cell);
EMBED_TABLE_STORAGE CliDocumentMapNs cli_document_map EMBED_UNUSED = {
    .map_alloc = cli_document_map_alloc,
    .map_cell = cli_document_map_cell,
};

typedef struct
{
    void (*words_each)(const CliDocumentWordsCfg *args);
} CliDocumentWordsNs;
EMBED_TABLE_LAYOUT(CliDocumentWordsNs, words_each);
EMBED_TABLE_STORAGE CliDocumentWordsNs cli_document_words EMBED_UNUSED = {
    .words_each = cli_document_words_each,
};

#endif
