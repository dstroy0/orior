// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_internal.h: a text stored as document_store.c stores it and document_branch.c colors it
#ifndef DOCUMENT_INTERNAL_H
#define DOCUMENT_INTERNAL_H
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/editor/document.h"
#include "embed_atomic.h"
#include "embed_dispatch_layout.h"

typedef struct CliDocumentCtx CliDocumentCtx;
typedef struct CliDocumentKeyCtx CliDocumentKeyCtx;

// The lines of a stored text, in movable cells of MMgr, each sized to what it holds, and its entry alone reaches them.
// The first cell holds the units, and `used` counts them. Two cells hold the start of each line among the units and its
// length, one word a line. One cell holds the four words of each line, as four arrays one after another, each of
// `lines` words. The words are the start state of the line, its end state, its regions and the place of its runs. Then
// `lines` counts the lines, and `crlf` tells whether a line ended in a carriage return and a newline in the text as the
// store read it
#define CLI_DOC_WORD_BEGUN 0u
#define CLI_DOC_WORD_ENDED 1u
#define CLI_DOC_WORD_REGIONS 2u
#define CLI_DOC_WORD_RUNS 3u
#define CLI_DOC_WORDS 4u
// The units' cell has room for `units_room` units, and the lines' three cells for `lines_room` lines. A store again
// writes into the cells while they hold the lines. Thus an edit takes no cell
typedef struct
{
    const CarcerMovableEntry *units;
    unsigned long long used;
    const CarcerMovableEntry *starts;
    const CarcerMovableEntry *lengths;
    const CarcerMovableEntry *words;
    unsigned int lines;
    int crlf;
    unsigned long long units_room;
    unsigned long long lines_room;
} CliStoredLines;

// for a text read whole, the end of the lines whose runs the walk passes on: all of them
#define CLI_DOC_CACHED_ALL 0xffffffffu

// the most colorings of one text that claim lines at once. A coloring past them claims none, and any coloring that
// comes to its lines colors them again
#define CLI_DOC_CLAIMS 16u

// the max texts stored at once
#define CLI_STORED_MAX 1024u

// the words a saved change takes: the newer lines' from and to, the older lines' from and to
#define CLI_DOC_HUNK_WORDS 4u

// the regions of a line as the walk records them. The walk reads them off the leaves of the line by the roles that the
// names of its grammar give them. The low bits hold the regions that the line opens and leaves open. Above them are the
// regions opened above it that it closes. Above those is how many of them it closes before any leaf is on it, each
// count no more than CLI_DOC_REGION_COUNT. Then whether it holds a leaf, a run of one character or more that its
// grammar names.
//
// Then whether every leaf on it closes a pair, ends a statement or parts one. Last is whether a mark of no characters
// closes the first region that it closes
#define CLI_DOC_REGION_COUNT 0x1ffu
#define CLI_DOC_REGION_CLOSES_AT 9u
#define CLI_DOC_REGION_UNLED_AT 18u
#define CLI_DOC_REGION_FILLED 0x08000000u
#define CLI_DOC_REGION_CLOSERS 0x10000000u
#define CLI_DOC_REGION_MARK 0x20000000u

// A text stored. It takes a cell of its own as the store first stores it, and gives the cell back as its holder lets it
// go. The store holds as many texts as the cells meet.
//
// The walk colors the lines of a text inside its jobs of the store. A coloring claims lines, colors copies of them, and
// puts what it found in, all in one job. For that the text saves the serial that its lines and states are at. A paged
// text is a branch that the walk reads through the pages, and the pages hold the text under the same key
typedef struct CliStoredText
{
    int reserved;
    // the next text stored
    struct CliStoredText *next;
    // its key
    char key[NAME_MAX_LEN];
    // its lines, in movable cells sized to them. A paged text holds no units here. Its words cell holds the two states
    // of each line, its regions and the place of its runs
    CliStoredLines lines;
    // whether the store knows the file of the last commit, and whether the commit stores one. Then the lines of that
    // file, in movable cells the same way
    int head_known;
    int head_has;
    CliStoredLines head;
    // the changes between that file and the lines of the text, as the diff last found them. A movable cell sized to
    // them holds CLI_DOC_HUNK_WORDS words for each change. Then how many changes there are, and the serial that the
    // diff found them at. A read gives them back while the serial stays, and the diff finds them again as the serial
    // moves
    const CarcerMovableEntry *hunks_cell;
    unsigned int hunks;
    unsigned long long hunks_serial;
    int hunks_known;
    // the key of the grammar that colors the text, empty for none, and how many names the tokens of that grammar take
    char grammar[NAME_MAX_LEN];
    unsigned int names;
    // the states that its lines start from and end in. The walk writes each state once, with a NUL at its end, in a
    // movable cell of its own sized to its text. A movable cell of CLI_DOC_STATES_MAX places holds the identities of
    // those cells. The state of a line is the number of states before it
    const CarcerMovableEntry *state_cells;
    // an index in a movable cell that finds each state again by its hash. Its places are in the order of the hash,
    // `state_ordered` of them. Past them is a run of the newest places, `state_run` of them. Then how many states there
    // are, whether the index has its cell, and the number found last
    const CarcerMovableEntry *state_index;
    unsigned int state_indexed;
    unsigned int state_ordered;
    unsigned int state_run;
    unsigned int state_count;
    unsigned int state_last;
    // the line that the walk works out from, and whether the cells refused its colors
    unsigned int origin;
    int refused;
    // whether the text is a paged text, and whether it is whole. A paged text has as many lines as the index of the
    // pages read so far. It is whole once the index read all of it
    int paged;
    int whole;
    // the lines from `cached_from` to before `cached_to`: the lines that the view mirrors, those about the view. The
    // walk passes on the runs of these lines alone, and of every line until the view names them
    unsigned int cached_from;
    unsigned int cached_to;
    // the characters of each line whose runs the walk passes on, as far as the view draws, 0 for every character. The
    // walk colors each line whole and enters the next in the state that it ends in
    unsigned long long columns;
    // the roles of the names that the tokens of its grammar take, each at the place of its name. A movable cell holds
    // them, one word a name. A word holds CLI_DOC_ROLES_KNOWN with the roles once the call reads them, and 0 before.
    // From CLI_DOC_RANK_AT up, it holds one more than how many names before it count the depth of a pair, and 0 before
    // the read
    const CarcerMovableEntry *roles;
    unsigned int roles_capacity;
    // whether the regions of its lines moved since the walk passed on its folds
    int regions_moved;
    // the runs that the walk found on its lines, saved as it colors them. For each line, how many runs, then their
    // columns, then their names as the walk names them. The runs word of a line holds its place among them. The movable
    // cell has the size of the words saved, and the walk takes it again at the words that a batch adds. Then how many
    // words it holds. A paged text saves the runs of the lines that the view mirrors alone
    const CarcerMovableEntry *run;
    unsigned int run_used;
    unsigned int run_capacity;
    // the serial that its lines and states are at, a number that no text took before. The text takes a new one each
    // time the store stores its lines again, an edit changes them, or another grammar colors them. A coloring that
    // finds it moved puts nothing in
    unsigned long long serial;
    // A count that moves each time the colorer puts colors into the text, or the store puts the file of the last commit
    // beside it. A reader that saw the same count sees the same colors and the same marks against the last commit. The
    // thread of the view reads it outside the jobs of the store. Thus it is atomic. It wraps, and a reader tests it for
    // a change alone
    embed_atomic_u32 colors_serial;
    // How many colorings and walks hold it across the coloring that they give back to their callers. Then whether its
    // holder let it go while one did. Its cells go back as the last ends
    unsigned int readers;
    int let_go;
    // whether a walker walks it, one at a time, and whether the walk found nothing to color on it since it last moved
    int walked;
    int resting;
    // whether the call read the roles of every name of its grammar
    int roles_complete;
    // the lines that each coloring under way claims, from `claim_from` to before `claim_to`. A place is free where the
    // two are the same. The walk leaves those lines to the coloring
    unsigned int claim_from[CLI_DOC_CLAIMS];
    unsigned int claim_to[CLI_DOC_CLAIMS];
} CliStoredText;

// the roles of a name, read and saved among the roles of a text. Above them, where the rank of the name goes among the
// names that count the depth of a pair. Then the most ranks saved
#define CLI_DOC_ROLES_KNOWN 0x8000u
#define CLI_DOC_RANK_AT 16u
#define CLI_DOC_RANKS 0xfffeu

// `run` called with `context` as a job of the store, in the order of its ticket, and the call returns once `run`
// returned. The caller whose claim of the store lands runs the jobs on its own thread until none waits. A call from the
// thread that runs the jobs runs at once. Each entry of document.h runs its whole call this way, and so does each step
// of the walk, its coloring with it. A job runs to its end before the next one runs (document_store.c)
void cli_document_run(void (*run)(void *context), void *context);

// One call as a job of the store: its parameters, and its answer as a number, a count or an address
typedef struct
{
    const void *args;
    long long answer;
    unsigned long long count;
    const void *pointer;
} CliDocumentCall;

// the first of the texts stored, as a job of the store (document_store.c)
CliStoredText *cli_document_texts(void);
// the text stored under `key`, or EMBED_NULL, as a job of the store (document_store.c)
CliStoredText *cli_document_on_store(const CliDocumentKeyCtx *args);
// the lines of a paged text, counted again as far as the index of the pages reads. Each line that the call did not
// count before has no colors. The return is 1, or 0 where the cells cannot meet their states. The call runs as a job
// of the store (document_store.c)
int cli_document_paged_count(const CliDocumentCtx *args);
// the serial of `one` taken anew, a number that no text took before. The call runs as a job of the store
// (document_store.c)
void cli_document_serial_move(const CliDocumentCtx *args);
// `one` saved across the coloring given back to the caller, as a job of the store (document_store.c)
void cli_document_holder_add(const CliDocumentCtx *args);
// `one` let go of, as a job of the store. Its cells go back where its holder let it go while a hold saved it, and
// this hold was the last (document_store.c)
void cli_document_holder_end(const CliDocumentCtx *args);
// the states' cells of `one` given back and their count cleared, their identities' cell and the index as they are
// (document_branch.c)
void cli_document_states_released(const CliDocumentCtx *args);
// the walk of the colors of the texts woken for `one`, which moved. The call starts a walker on a thread of its own
// where the walk runs on threads. It does this only where a text that no walker walks has lines to color. Fewer walkers
// must walk than the machine has spare processors. The call runs as a job of the store (document_branch.c)
void cli_document_wake(const CliDocumentCtx *args);
// The function colors_to names, called from any thread. The frame and the map follow a text's lines again, as when
// the walk colors lines. A worker that brings a view an answer calls it (document_branch.c)
void cli_document_colored_wake(void);

struct CliDocumentCtx
{
    CliStoredText *one;
};

struct CliDocumentKeyCtx
{
    const char *key;
};

typedef struct
{
    CliStoredText *(*store)(const CliDocumentKeyCtx *args);
} CliDocumentKeyNsTable;
EMBED_TABLE_LAYOUT(CliDocumentKeyNsTable, store);
EMBED_TABLE_STORAGE CliDocumentKeyNsTable cli_document_key_internal EMBED_UNUSED = {
    .store = cli_document_on_store,
};

typedef struct
{
    int (*paged_count)(const CliDocumentCtx *args);
    void (*serial_move)(const CliDocumentCtx *args);
    void (*holder_add)(const CliDocumentCtx *args);
    void (*holder_end)(const CliDocumentCtx *args);
    void (*wake)(const CliDocumentCtx *args);
    void (*states_released)(const CliDocumentCtx *args);
} CliDocumentNsTable;
EMBED_TABLE_LAYOUT(CliDocumentNsTable, paged_count, serial_move, holder_add, holder_end, wake, states_released);
EMBED_TABLE_STORAGE CliDocumentNsTable cli_document_internal EMBED_UNUSED = {
    .paged_count = cli_document_paged_count,
    .serial_move = cli_document_serial_move,
    .holder_add = cli_document_holder_add,
    .holder_end = cli_document_holder_end,
    .wake = cli_document_wake,
    .states_released = cli_document_states_released,
};

#endif
