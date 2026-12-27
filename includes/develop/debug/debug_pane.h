// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane.h: the Debug pane as the window reads it (debug_pane.c). One sink
// takes every session's events on the adapter's thread. It pushes them on a ticket ring and wakes the view's thread,
// whose step pops them in order.
//
// A stop reads the stopped thread's frames, with the first chosen. Then it reads the chosen frame's scopes, the
// variables of each open scope and variable, and each watch's value. Output runs into the console's lines. A continue,
// an exit and an end change the frames, the console and the status line.
//
// Three views show one at a time:
//
// - Frames: a row for each frame, with its function and its file and line.
// - Variables: a row for each watch, then each scope and the variables under it to DEBUG_DEPTH levels.
// - Console: a row for each line of the program's output and of each evaluation, DEBUG_CONSOLE_LINES at max, the
//   oldest out first.
//
// The rows of a view are indices in one cell, and their strings are offsets into one text cell beside it. Each cell has
// the size of the data, and the call takes it anew as the data outgrows it. The counts change as the rows do. The bar's
// steps carry whether each can act, and whether it shows. The field under the views takes an expression: a watch in
// Variables, and an evaluation in Console. The requests that the pane sends a session go through a table of the debug
// module's requests, debug_pane_requests where the window begins the pane.
#ifndef DEBUG_PANE_H
#define DEBUG_PANE_H
#include "../../base/pool/pool.h"
#include "debug.h"
#include "embed_dispatch_layout.h"

typedef struct DebugPaneViewCfg DebugPaneViewCfg;
typedef struct DebugPaneBarCfg DebugPaneBarCfg;
typedef struct DebugPaneInputCfg DebugPaneInputCfg;
typedef struct DebugPaneCommandCfg DebugPaneCommandCfg;

// the views, one displayed at a time, and how many
#define DEBUG_VIEW_FRAMES 0u
#define DEBUG_VIEW_VARIABLES 1u
#define DEBUG_VIEW_CONSOLE 2u
#define DEBUG_VIEWS 3u

// the rows' types: a frame, a scope, a variable, a watch, and a line of the console. Last, the notice that a view shows
// where it has no rows of its own
#define DEBUG_ROW_FRAME 0u
#define DEBUG_ROW_SCOPE 1u
#define DEBUG_ROW_VARIABLE 2u
#define DEBUG_ROW_WATCH 3u
#define DEBUG_ROW_LINE 4u
#define DEBUG_ROW_NOTICE 5u

// a console line's types: the program's output and its errors, the debugger's own words, an expression typed and
// what it came to
#define DEBUG_LINE_STDOUT 0u
#define DEBUG_LINE_STDERR 1u
#define DEBUG_LINE_CONSOLE 2u
#define DEBUG_LINE_INPUT 3u
#define DEBUG_LINE_RESULT 4u

// the bar's steps in their order, and how many
#define DEBUG_STEP_CONTINUE 0u
#define DEBUG_STEP_PAUSE 1u
#define DEBUG_STEP_OVER 2u
#define DEBUG_STEP_INTO 3u
#define DEBUG_STEP_OUT 4u
#define DEBUG_STEP_BACK 5u
#define DEBUG_STEP_BACKWARD 6u
#define DEBUG_STEP_RESTART 7u
#define DEBUG_STEP_STOP 8u
#define DEBUG_STEPS 9u

// the max lines the console carries, the max bytes the field takes with its end, and the max levels of variables
// under a scope
#define DEBUG_CONSOLE_LINES 5000u
#define DEBUG_FIELD_MAX 4096u
#define DEBUG_DEPTH 12u

// the max bytes of a row's text with its end
#define DEBUG_ROW_TEXT 4096u

// A row of a view: its type, and its depth under the scopes, 0 for a scope. Also whether it opens, with a scope's or a
// variable's children under it, and whether they are open. Also whether it is the chosen frame, and whether its value
// failed: a watch that the call could not evaluate, or a line of errors. Also a console line's type.
//
// Then three texts with their bytes: a frame's function, its file and line and its path. Or a variable's name, value
// and type, a watch's expression and value, a line's text, or a notice's sentence. Then a frame's line counted from 0.
// Last, the row's own bytes that take a copy of the three texts
typedef struct
{
    unsigned int type;
    unsigned int depth;
    int opens;
    int open;
    int current;
    int failed;
    unsigned int line_type;
    const char *text;
    unsigned long long text_length;
    const char *second;
    unsigned long long second_length;
    const char *third;
    unsigned long long third_length;
    unsigned int line;
    char text_copied[DEBUG_ROW_TEXT];
    char second_copied[DEBUG_ROW_TEXT];
    char third_copied[DEBUG_ROW_TEXT];
} DebugPaneRow;

// What a row pressed opens: the path in the tree, its end after it, and the line counted from 0 where `placed`
typedef struct
{
    const char *path;
    unsigned int line;
    int placed;
} DebugPaneOpen;

// The status line: its text and bytes, and whether it reports a failure
typedef struct
{
    const char *text;
    unsigned long long length;
    int failed;
} DebugPaneStatus;

// A step of the bar: its command as the catalog lists it, and its label and bytes. Also the icon that the window draws
// it with, and its keys. Also whether it can act now, and whether it shows
typedef struct
{
    const char *command;
    const char *label;
    unsigned long long label_length;
    const char *glyph;
    const char *keys;
    int enabled;
    int displayed;
} DebugBarItem;

// The field under the views: the typed text and its bytes, and the placeholder that shows while it is empty, with its
// bytes. Also whether the view on the screen has a field
typedef struct
{
    const char *text;
    unsigned long long length;
    const char *placeholder;
    unsigned long long placeholder_length;
    int displayed;
} DebugPaneField;

// The requests that the pane sends a session, the debug module's own in debug_pane_requests. They are the sessions
// that run, a session's threads, a thread's stack, a frame's scopes, and a reference's variables. Also an expression
// evaluated, a step, a Python session's step into, and a session ended.
//
// The pane's commands send the rest: the exceptions to stop on, and a stop where data changes. Also the bytes and the
// instructions at an address, and the values of a name through a recorded run. Last, the bytecode of a Python line
typedef struct
{
    void (*sessions)(const DebugOutErrMsgIdStepCfg *args);
    int (*threads)(const DebugOutErrMsgIdStepCfg *args);
    int (*stack)(const DebugOutErrMsgIdThreadCfg *args);
    int (*scopes)(const DebugOutErrMsgCfg *args);
    int (*variables)(const DebugOutCfg *args);
    int (*evaluate)(const DebugOutErrMsgCfg *args);
    int (*step)(const DebugOutErrMsgIdThreadHowCfg *args);
    int (*step_across)(const DebugRootOutErrMsgCfg *args);
    void (*stop)(const DebugCfg *args);
    int (*exceptions)(const DebugJsonCfg *args);
    int (*watch_data)(const DebugOutCfg *args);
    int (*memory)(const DebugOutErrMsgIdReferenceOffsetCfg *args);
    int (*instructions)(const DebugOutErrMsgIdReferenceCfg *args);
    int (*history)(const DebugOutErrMsgIdCfg *args);
    int (*bytecode)(const DebugRootOutCfg *args);
} DebugPaneRequestsNs;
EMBED_TABLE_LAYOUT(DebugPaneRequestsNs, sessions, threads, stack, scopes, variables, evaluate, step, step_across, stop,
                   exceptions, watch_data, memory, instructions, history, bytecode);
EMBED_TABLE_STORAGE DebugPaneRequestsNs debug_pane_requests EMBED_UNUSED = {
    .sessions = debug_sessions,
    .threads = debug_threads,
    .stack = debug_stack,
    .scopes = debug_scopes,
    .variables = debug_variables,
    .evaluate = debug_evaluate,
    .step = debug_step,
    .step_across = debug_step_across,
    .stop = debug_stop,
    .exceptions = debug_exceptions,
    .watch_data = debug_watch_data,
    .memory = debug_memory,
    .instructions = debug_instructions,
    .history = debug_history,
    .bytecode = debug_bytecode,
};

// the pane begun for the tree at `root`. `woken` wakes the view's thread as an event goes into the store, and
// `requests` is the table that the pane's requests go through. Every view is empty, and the status line is the opening
// sentence
void debug_pane_begin(const DebugPaneViewCfg *args);
// the sink that every session started for the pane gets. It pushes each event on the ring, from the adapter's thread
DebugSink debug_pane_sink(const DebugPaneViewCfg *args);
// The events stored since the last step, read at `now_ms` for the tree at `root`. A thread sends the requests that they
// need, and a step after it takes the answers. 1 where a row, the bar or the status line changed
int debug_pane_step(const DebugPaneViewCfg *args);
// when the next step falls: `now_ms` while events or an answer wait, else 0
unsigned long long debug_pane_deadline_ms(const DebugPaneViewCfg *args);
// whether a request of the pane goes on or waits
int debug_pane_waits(const DebugPaneViewCfg *args);
// With `on` 1 the events wait, and the step reads none, until a call with `on` 0. A session that starts sends events
// before the debugger lists it, and the requests about them need it in the list
void debug_pane_hold(const DebugPaneViewCfg *args);
// how many rows `view` has, with a notice's among them where it has none of its own
unsigned int debug_pane_rows(const DebugPaneViewCfg *args);
// the row `at` of `view` into `row`. 1, or 0 past the last
int debug_pane_row(const DebugPaneViewCfg *args);
// the scope or variable at the row `at` of Variables opened or closed, with its children read again. Or the watch at it
// taken out. 1 where the rows changed
int debug_pane_toggle(const DebugPaneViewCfg *args);
// the row `at` of `view` pressed: a frame chosen, with its variables read again. Its file and line go into `open_out`
// where its path is in the tree. 1 where it opens one
int debug_pane_press(const DebugPaneViewCfg *args);
// the view displayed, one of DEBUG_VIEW_FRAMES and the rest; `view` displayed; and the label of `view`, its bytes
// into `length_out`
unsigned int debug_pane_displayed(const DebugPaneViewCfg *args);
void debug_pane_view_set(const DebugPaneViewCfg *args);
const char *debug_pane_label(const DebugPaneViewCfg *args);
struct DebugPaneViewCfg
{
    const char *root;
    unsigned long long now_ms;
    void (*woken)(void);
    const DebugPaneRequestsNs *requests;
    unsigned int view;
    unsigned int at;
    int on;
    DebugPaneRow *row;
    DebugPaneOpen *open_out;
    unsigned long long *length_out;
};

typedef struct
{
    void (*begin)(const DebugPaneViewCfg *args);
    DebugSink (*sink)(const DebugPaneViewCfg *args);
    int (*step)(const DebugPaneViewCfg *args);
    unsigned long long (*deadline_ms)(const DebugPaneViewCfg *args);
    unsigned int (*rows)(const DebugPaneViewCfg *args);
    int (*row)(const DebugPaneViewCfg *args);
    int (*toggle)(const DebugPaneViewCfg *args);
    int (*press)(const DebugPaneViewCfg *args);
    unsigned int (*view)(const DebugPaneViewCfg *args);
    void (*view_set)(const DebugPaneViewCfg *args);
    const char *(*label)(const DebugPaneViewCfg *args);
    void (*hold)(const DebugPaneViewCfg *args);
    int (*waits)(const DebugPaneViewCfg *args);
} DebugPaneViewNs;
EMBED_TABLE_LAYOUT(DebugPaneViewNs, begin, sink, step, deadline_ms, rows, row, toggle, press, view, view_set, label,
                   hold, waits);
EMBED_TABLE_STORAGE DebugPaneViewNs debug_pane_view EMBED_UNUSED = {
    .begin = debug_pane_begin,
    .sink = debug_pane_sink,
    .step = debug_pane_step,
    .deadline_ms = debug_pane_deadline_ms,
    .rows = debug_pane_rows,
    .row = debug_pane_row,
    .toggle = debug_pane_toggle,
    .press = debug_pane_press,
    .view = debug_pane_displayed,
    .view_set = debug_pane_view_set,
    .label = debug_pane_label,
    .hold = debug_pane_hold,
    .waits = debug_pane_waits,
};

// the bar's step `at` into `item`. 1, or 0 past the last
int debug_pane_item(const DebugPaneBarCfg *args);
// The step `at` sent to the chosen session for the tree at `root`. As the debugger refuses it, the reason goes to the
// console as an error line, and the pane is at its stop again. 1 where it went
int debug_pane_run(const DebugPaneBarCfg *args);
// the status line into `status_out`
void debug_pane_status(const DebugPaneBarCfg *args);
// the place among the steps of the step whose command ID is `name`, DEBUG_STEPS where none is
unsigned int debug_pane_named(const DebugPaneBarCfg *args);
// The step whose command ID is `name` run for the tree at `root`. Where the step cannot act now, the reason goes to the
// console as an error line. 1 where it ran
int debug_pane_step_run(const DebugPaneBarCfg *args);
// the JSON object `start` that a session began with, kept for Restart
void debug_pane_started(const DebugPaneBarCfg *args);
// the start kept for Restart, empty where none is
const char *debug_pane_start(const DebugPaneBarCfg *args);
// the number of the session that the pane follows, 0 where it follows none
unsigned long long debug_pane_session(const DebugPaneBarCfg *args);
// the followed session let go, with no request to end it. The caller ends it
void debug_pane_let_go(const DebugPaneBarCfg *args);
struct DebugPaneBarCfg
{
    const char *root;
    unsigned int at;
    DebugBarItem *item;
    DebugPaneStatus *status_out;
    const char *name;
    const char *start;
};

typedef struct
{
    int (*item)(const DebugPaneBarCfg *args);
    int (*run)(const DebugPaneBarCfg *args);
    void (*status)(const DebugPaneBarCfg *args);
    unsigned int (*named)(const DebugPaneBarCfg *args);
    int (*step_run)(const DebugPaneBarCfg *args);
    void (*started)(const DebugPaneBarCfg *args);
    const char *(*start)(const DebugPaneBarCfg *args);
    unsigned long long (*session)(const DebugPaneBarCfg *args);
    void (*let_go)(const DebugPaneBarCfg *args);
} DebugPaneBarNs;
EMBED_TABLE_LAYOUT(DebugPaneBarNs, item, run, status, named, step_run, started, start, session, let_go);
EMBED_TABLE_STORAGE DebugPaneBarNs debug_pane_bar EMBED_UNUSED = {
    .item = debug_pane_item,
    .run = debug_pane_run,
    .status = debug_pane_status,
    .named = debug_pane_named,
    .step_run = debug_pane_step_run,
    .started = debug_pane_started,
    .start = debug_pane_start,
    .session = debug_pane_session,
    .let_go = debug_pane_let_go,
};

// the field of the view on the screen, into `field_out`
void debug_pane_field(const DebugPaneInputCfg *args);
// `size` bytes of `text` typed at the end of the field
void debug_pane_type(const DebugPaneInputCfg *args);
// the key `name` pressed in the field for the tree at `root`. Enter adds the text as a watch in Variables, and
// evaluates it in the chosen frame in Console. Then the field empties. Backspace erases its last character. 1 where the
// field took the key
int debug_pane_key(const DebugPaneInputCfg *args);
struct DebugPaneInputCfg
{
    const char *root;
    const char *text;
    unsigned long long size;
    const char *name;
    DebugPaneField *field_out;
};

typedef struct
{
    void (*field)(const DebugPaneInputCfg *args);
    void (*type)(const DebugPaneInputCfg *args);
    int (*key)(const DebugPaneInputCfg *args);
} DebugPaneInputNs;
EMBED_TABLE_LAYOUT(DebugPaneInputNs, field, type, key);
EMBED_TABLE_STORAGE DebugPaneInputNs debug_pane_input EMBED_UNUSED = {
    .field = debug_pane_field,
    .type = debug_pane_type,
    .key = debug_pane_key,
};

// The pane's own commands (debug_pane.c). Whether `name` is one, and the least words that it takes. Then the
// command `name` run with `count` words for the tree at `root`. With no session, Open Disassembly View reads
// the bytecode of line `line` of the Python file at `path`, counted from 0, where `path` is not EMBED_NULL. It writes
// what it did to the console: 1, or 0 where it refused, with the reason on the console
int debug_pane_command_is(const DebugPaneCommandCfg *args);
unsigned int debug_pane_command_least(const DebugPaneCommandCfg *args);
int debug_pane_command(const DebugPaneCommandCfg *args);
// the exceptions to stop on and how a step goes, written into `out` as the members of a start's options, each with a
// comma before it
void debug_pane_options(const DebugPaneCommandCfg *args);
// what the commands keep, emptied: no exceptions, steps in the reader's own code, and no values kept
void debug_pane_commands_reset(void);
struct DebugPaneCommandCfg
{
    const char *root;
    const char *name;
    const char *const *words;
    unsigned int count;
    const char *path;
    unsigned int line;
    VerbaLinea *out;
};

typedef struct
{
    int (*command_is)(const DebugPaneCommandCfg *args);
    unsigned int (*least)(const DebugPaneCommandCfg *args);
    int (*command)(const DebugPaneCommandCfg *args);
    void (*options)(const DebugPaneCommandCfg *args);
} DebugPaneCommandNs;
EMBED_TABLE_LAYOUT(DebugPaneCommandNs, command_is, least, command, options);
EMBED_TABLE_STORAGE DebugPaneCommandNs debug_pane_commands EMBED_UNUSED = {
    .command_is = debug_pane_command_is,
    .least = debug_pane_command_least,
    .command = debug_pane_command,
    .options = debug_pane_options,
};

#endif
