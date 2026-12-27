// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_answers.h: the calls of debug_pane.c that keep no state. Each call reads its values from its arguments
// alone. The state machine is in debug_pane.c.
#ifndef DEBUG_DEBUG_PANE_ANSWERS_H
#define DEBUG_DEBUG_PANE_ANSWERS_H
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/debug/debug_pane_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// what an act of the pane sends its session: a step of the bar, the expression of the field, or a command of the pane
#define DEBUG_ACT_STEP 0u
#define DEBUG_ACT_EVALUATE 1u
#define DEBUG_ACT_EXCEPTIONS 2u
#define DEBUG_ACT_MEMORY 3u
#define DEBUG_ACT_WATCH_BYTES 4u
#define DEBUG_ACT_WATCH_VARIABLE 5u
#define DEBUG_ACT_FRAME_CODE 6u
#define DEBUG_ACT_LINE_CODE 7u
#define DEBUG_ACT_RETAIN 8u
#define DEBUG_ACT_COMPARE 9u
#define DEBUG_ACT_VARIABLE_MEMORY 10u
#define DEBUG_ACT_HISTORY 11u

// An act of the reader that a thread sends. `at` is the step, or the place of the frame. `text` is its first word,
// `length` bytes and an end in a movable cell, and `second` its second. The act has the session, the thread and the
// chosen frame `reference` of the moment that it came. `run` is the run of the session at that moment
typedef struct
{
    unsigned int type;
    unsigned int at;
    int across;
    int on;
    unsigned long long session;
    long long thread;
    int has_thread;
    unsigned int run;
    long long reference;
    int framed;
    unsigned long long bytes;
    unsigned int line;
    const CarcerMovableEntry *text;
    unsigned long long length;
    char second[NAME_MAX_LEN];
    char root[PATH_MAX_LEN];
} DebugPaneAct;

// A read of a stop on a thread. It reads the frames where `reads_frames` is 1, and then the variables of the first.
// Else it reads the variables of the frame `frame`, at `frame_at`. `flipped` and `watches` are copies of the open set
// and of the watches. The thread fills `frames` and `variables`
typedef struct
{
    unsigned long long session;
    long long thread;
    int has_thread;
    unsigned int run;
    int reads_frames;
    unsigned int frame_at;
    long long frame;
    int framed;
    DebugPaneStore flipped;
    DebugPaneStore watches;
    DebugPaneStore frames;
    DebugPaneStore variables;
    char root[PATH_MAX_LEN];
} DebugPaneRead;

typedef struct
{
    const Json *json;
    unsigned int node;
    const char *name;
    unsigned long long *length_out;
    long long *value;
    unsigned long long session;
    const char *event;
    const char *body;
    unsigned long long size;
    const char *root;
} DebugPaneCtx;

typedef struct
{
    const char *root;
    const char *text;
    unsigned long long length;
    unsigned long long extra;
    long long reference;
    unsigned int depth;
    unsigned int at;
    DebugPaneStore *store;
    DebugPaneStore *flipped;
    DebugPaneRead *read;
    const Json *json;
    Json *tree;
    int framed;
    unsigned int node;
    const char *name;
    unsigned long long *length_out;
    long long *value;
    DebugPaneEntry *entry_out;
    DebugPaneRow *row;
} DebugPaneRowsCtx;

typedef struct
{
    const char *root;
    const char *text;
    unsigned long long length;
    unsigned int type;
    const char *name;
    char *path;
    const char *const *words;
    unsigned int line;
    unsigned int at;
    VerbaLinea *out;
    char *value_out;
    unsigned long long capacity;
    long long *reference_out;
    const Json *json;
    unsigned int node;
    int on;
    DebugPaneEntry *entry_out;
    PlatformText *lines;
    const DebugPaneAct *act;
} CommandsCtx;

// the commands of the pane, each with the least words that it takes
typedef struct
{
    const char *name;
    unsigned int least;
} CommandsNamed;

static const CommandsNamed s_named[] = {
    {"step-back", 0u},
    {"reverse-continue", 0u},
    {"toggle-exception-breakpoints", 1u},
    {"stepping", 0u},
    {"view-binary-data", 1u},
    {"add-data-breakpoint-at-address", 1u},
    {"open-disassembly-view", 0u},
    {"frame-code", 0u},
    {"variable-retain", 1u},
    {"variable-compare", 1u},
    {"break-on-value-change", 1u},
    {"variable-memory", 1u},
    {"variable-history", 1u},
};

// a movable cell of `size` bytes, taken with the first `length` bytes of `text`'s cell copied in through a cell of this
// call. The code releases the old cell. The new cell, or EMBED_NULL where the cells cannot meet it, with the old left
// as it is
const CarcerMovableEntry *debug_pane_cell_grown(const DebugPaneCtx *args);

// the string member `name` of `node`, its bytes into `length_out`: EMBED_NULL where it has none
const char *debug_pane_member(const DebugPaneCtx *args);

// the number member `name` of `node` into `value`: 1, or 0 where it has none
int debug_pane_number(const DebugPaneCtx *args);

// the words a stop's reason reads as in the status line, the reason itself where it is none of the adapters' own
const char *debug_pane_why(const DebugPaneCtx *args);

// whether `length` bytes of `text` start a path outside any tree: a root, a drive or a share
int debug_pane_rows_absolute(const DebugPaneRowsCtx *args);

// the string member `name` of `node`, its bytes into `length_out`: EMBED_NULL where it has none
const char *debug_pane_rows_member(const DebugPaneRowsCtx *args);

// the number member `name` of `node` into `value`: 1, or 0 where it has none
int debug_pane_rows_number(const DebugPaneRowsCtx *args);

// the request's answer, `length` bytes of `text`, read into `tree` in a cell sized to it, the caller's to release:
// its root, JSON_NONE where it is not JSON
unsigned int debug_pane_rows_answer_read(const DebugPaneRowsCtx *args);

// a number of `text`, decimal or with a 0x before it, into `reference_out`. 1, or 0 where the text is no number
int debug_pane_commands_number(const CommandsCtx *args);

// the answer of `length` bytes at `text` read as JSON into the tree `out` holds. Its root, JSON_NONE where it is no
// JSON
unsigned int debug_pane_commands_answer_read(const CommandsCtx *args);

// the string member `name` of `node` of `json` copied into `value_out` of `capacity` bytes. 1, or 0 where it has none
int debug_pane_commands_member(const CommandsCtx *args);

// the place of `name` among the pane's commands, the count where it is none of them
unsigned int debug_pane_commands_named_at(const CommandsCtx *args);

#endif
