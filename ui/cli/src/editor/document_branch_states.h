// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// document_branch_states.h: the calls of document_branch.c that keep no state. Each call reads its values from its
// arguments alone. The state machine is in document_branch.c.
#ifndef EDITOR_DOCUMENT_BRANCH_STATES_H
#define EDITOR_DOCUMENT_BRANCH_STATES_H
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/code/symbols.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../code/symbols_internal.h"
#include "document_internal.h"
#include "highlight.h"
#include "pages.h"

// The words of a text in one cell of the temporary tier, for one call of document_words_each: each one's start
// among `text` and its length
typedef struct
{
    unsigned int count;
    unsigned long long *at;
    unsigned int *length;
    char *text;
} CliDocumentWords;

// a word of a completion: the hash of its bytes, and its place among the words
typedef struct
{
    unsigned int hash;
    unsigned int word;
} BranchWordPlace;

// A walker:
//
// - `thread`: a thread of its own, which walks one text at a time
// - `walking`: whether it walks, as a job of the store
typedef struct
{
    Thread thread;
    int walking;
} CliBranchWalker;

// A range of lines that the walk colors:
//
// - `any`: the flag that the walk sets where it passes on the runs of a line in the range
// - `columns`: the columns of each line whose runs go on, 0 for every one
// - `names`: how many names the tokens of the grammar take. That is also the place of the first name that a run which
//   counts depth takes by its depth. It is 0 for a grammar that names none.
// - `bytes`: the bytes of lines that it still colors, CLI_DOC_ALL_BYTES where it colors every line asked
// - `next`: the line after the last whose runs the walk wrote
// - `stale`: whether the text moved while it colored, and then it colors no more
// - `requested`: whether the lines whose runs go on are those that it asks, from `hand_from` to before `hand_to`. Else
//   they are those that the view mirrors as each goes in.
// - `high`: the line that it colors no further than, as it goes on past the lines asked
//
// Its columns read as those of the text as each line goes in, where it names them
typedef struct
{
    int *any;
    unsigned long long columns;
    unsigned int names;
    unsigned long long bytes;
    unsigned int next;
    int stale;
    int requested;
    unsigned int hand_from;
    unsigned int hand_to;
    unsigned int high;
} CliBranchRange;

// the max names that a scope holds, and the bytes that their texts take
#define CLI_DOC_SCOPE_NAMES 128u

#define CLI_DOC_SCOPE_TEXT 4096u

// The scope that a line is in, as the walk reads it:
//
// - `depth`: the depth of the regions open
// - `pairs`: the depth of the pairs open that count it
// - `count`: how many names the regions declare that a use of the name takes its name from
// - for each name: `text_at`, the place of its text among the texts, and `size`, its bytes. `named` is the name that
//   the run of its declaration takes, and `belongs` the depth of the region that it belongs to. `waits` is whether it
//   waits for that region to open, as the parameter of a function waits for its body.
// - `used` and `text`: the bytes of the texts that it uses, and the texts
// - `place`: its place among the states of the text, CLI_DOC_NONE where the walk did not find it
// - `moved`: whether it moved since then, the only case where the walk finds it again
typedef struct
{
    unsigned int depth;
    unsigned int pairs;
    unsigned int count;
    unsigned int text_at[CLI_DOC_SCOPE_NAMES];
    unsigned int size[CLI_DOC_SCOPE_NAMES];
    unsigned int named[CLI_DOC_SCOPE_NAMES];
    unsigned int belongs[CLI_DOC_SCOPE_NAMES];
    unsigned char waits[CLI_DOC_SCOPE_NAMES];
    unsigned int used;
    char text[CLI_DOC_SCOPE_TEXT];
    unsigned int place;
    int moved;
} CliBranchScope;

// A bundle of lines as the walk colors it, inside the step's job:
//
// - `named`, `found` and their capacities: the work that the walk writes it into
// - `filled`: whether the work is full. The lines past the capacity go to the next bundle.
// - `scope`: the scope that the line colored next is in
// - `positioned`: whether the walk knows the place, among the states of the text, of the scope that the line before it
//   ended in
// - `names`, `roles` and `roles_count`: the names that the tokens of the grammar take, and the roles of each, read as
//   the walk claimed the lines
// - `used`: the words of what it found, written
// - `refused`: whether the cells refused the capacity for them
//
// What it finds on each line is a record of words. It is how many runs, and the regions of the line. Then the bytes of
// the state of the colorer that the line ends in, and the bytes of the scope that it ends in. The scope is CLI_DOC_NONE
// for a scope with no depth, pairs or names, and CLI_DOC_SCOPE_SAME for the one that the line before it ended in. Then
// come the columns of the runs, and their names as the walk names them. Last come the state of the colorer and the
// scope, each of the two from a word of its own
typedef struct
{
    unsigned int *named;
    unsigned long long named_capacity;
    unsigned int *found;
    unsigned long long found_capacity;
    int filled;
    CliBranchScope scope;
    int positioned;
    unsigned int names;
    const unsigned int *roles;
    unsigned int roles_count;
    unsigned long long used;
    int refused;
} CliBranchFinding;

// the constants of a coloring:
//
// - CLI_DOC_ROOT: the place of root among the states of a colored text, the first written
// - CLI_DOC_STEP: the max lines that a step of the walk colors in a run, and again after it
// - CLI_DOC_STEP_BYTES: the max bytes of lines that it colors. The last line that it colors can pass them, and its
//   colors go on in steps.
// - CLI_DOC_ALL_BYTES: the bytes of a coloring that colors every line asked
// - CLI_DOC_BATCH: the lines colored at once where a coloring stops at the first line entered as before
// - CLI_DOC_RUN: the lines colored at once where it does not stop, and CLI_DOC_STEP where its bytes reach no further
// - CLI_DOC_COLORS_CAPACITY: the capacity that the walk writes the colors of a coloring in
// - CLI_DOC_STATE: the longest text of a state
// - CLI_DOC_STATES_MAX: the max states that a text has
// - CLI_DOC_STATE_RUN: the places of the run of the newest states in its index
// - CLI_DOC_NONE: no line
#define CLI_DOC_ROOT 0u

#define CLI_DOC_STATE 8192u

#define CLI_DOC_NONE 0xffffffffu

// the mark after which the state of a line carries the place of its scope, past the own state of the colorer. The
// scope goes among the states of the text once
#define CLI_DOC_SCOPE_MARK '\x1e'

#define CLI_DOC_SCOPE_SAME 0xfffffffeu

// A cell of the temporary tier that a read over many lines takes once, and reads each line into. It is the cell,
// EMBED_NULL for none, and its bytes. It grows by half again where a line needs more, and goes back as the read ends
typedef struct
{
    void *cell;
    unsigned long long room;
} BranchWork;

typedef struct
{
    const char *text;
    unsigned long long length;
    const CliStoredText *one_read;
    unsigned int at;
    unsigned int hash_u32;
    CliStoredText *one;
    const CliStoredLines *lines;
    unsigned int line;
    VerbaLinea *out;
    unsigned int from;
    unsigned int to;
    char *text_out;
    unsigned long long capacity;
    const char **line_characters;
    unsigned int first;
    unsigned int end;
    unsigned long long bytes;
    unsigned int *read;
    CliBranchRange *range;
    const CliLeaves *leaves;
    unsigned long long more;
    const CliBranchFinding *finding;
    unsigned int name;
    CliBranchScope *scope;
    unsigned int depth;
    int waiting;
    unsigned int size;
    unsigned int named;
    unsigned int belongs;
    int waits;
    const CliBranchScope *scope_read;
    unsigned long long size_u64;
    const char **from_characters;
    char after;
    unsigned int place;
    CliBranchFinding *finding_out;
    int stopping;
    unsigned int *entering;
    int *stopped;
    int yielding;
    int down;
    unsigned int low;
    unsigned int high;
    unsigned int *first_pointer;
    unsigned int *end_pointer;
    unsigned int *low_pointer;
    unsigned int *high_pointer;
    int *any_pointer;
    unsigned long long columns;
    int onward;
    int any;
    int *transferred;
    unsigned int opened;
    unsigned int close;
    unsigned int regions;
    unsigned int filled;
    FoldEach each;
    void *context;
    VerbaLinea *colors;
    CliBranchWalker *walker;
    int own;
    unsigned int passed_from;
    unsigned int passed_to;
    int made;
    const unsigned int *record;
    const CarcerMovableEntry *map_cell;
    unsigned int map_count;
    unsigned int *bars_pointer;
    unsigned int tab;
    CliDocumentWords *words;
    BranchWordPlace *word_order;
    unsigned long long word_at;
    const unsigned long long *number;
    unsigned long long cursor_line;
    unsigned long long cursor_col;
    unsigned long long *max_pointer;
    unsigned long long *units_pointer;
    VerbaLinea *entered;
    unsigned long long first_u64;
    unsigned long long last_u64;
    int mirrored;
    unsigned int roles;
    int renames;
    unsigned int names;
    unsigned int *found_bits;
    unsigned int *closes_pointer;
    unsigned int *unled_pointer;
    int mark;
    unsigned int line_number;
    unsigned int type;
    unsigned int word_value;
    unsigned int *place_out;
    unsigned long long *length_out;
    const CarcerMovableEntry *entry;
    unsigned long long at_u64;
    int deep;
    const char *grammar;
    const char *key;
    BranchWork *work;
    const unsigned short *units;
    unsigned long long count_u64;
    const void *copy_read;
} DocumentBranchCtx;

// the cell of the state at the place `at` among the text's states, EMBED_NULL past them
const CarcerMovableEntry *document_branch_state_cell(const DocumentBranchCtx *args);

// The calls that one of the document_branch files makes into another. The file that defines each one describes it
unsigned long long document_branch_state_text(const DocumentBranchCtx *args);

unsigned int document_branch_state_hash(const DocumentBranchCtx *args);

unsigned int document_branch_state(const DocumentBranchCtx *args);

unsigned int document_branch_roles(const DocumentBranchCtx *args);

// the number the digits from `*from` write, `*from` moved past them and past the character `after` where it follows
// them, never past the NUL that ends them
unsigned int document_branch_digits(const DocumentBranchCtx *args);

// whether a coloring under way claims the line `line` of `one`
int document_branch_claim(const DocumentBranchCtx *args);

int document_branch_claims_any(const DocumentBranchCtx *args);

// the lines from `first` to before `end` of `one`, claimed by a coloring under way. The return is the place of the
// claim among those of the text, CLI_DOC_CLAIMS where every place is in use, with none claimed
unsigned int document_branch_claim_append(const DocumentBranchCtx *args);

// the claim at `at` among those of `one` let go, and the walk woken for the lines it claimed, which it left to it
void document_branch_claim_drop(const DocumentBranchCtx *args);

// the state that a line ends in, of the record that the bundle found for it at `record`, with the state of its colorer
// at `text`. It is the state of the colorer, with the place of its scope after the mark. The call reads the place where
// the record writes the scope, and else takes the one that `read` gives, and saves it back into `read`. It is the
// state of the colorer alone where the scope has no place, or the two do not fit. The return is the place of the state
// among those of the text
unsigned int document_branch_state_ended(const DocumentBranchCtx *args);

// whether the line `line` of `one` is one to color. The walk did not color it, and where `yielding` is 1, as the walk
// yields, no coloring under way claims it
int document_branch_uncolored(const DocumentBranchCtx *args);

#endif
