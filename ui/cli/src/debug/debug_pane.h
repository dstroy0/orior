// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane.h: the Debug pane as the window reads it (debug_pane.c, debug_pane_rows.c, debug_pane_bar.c). One sink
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
// - Variables: a row for each watch, then each scope and the variables under it to CLI_DEBUG_DEPTH levels.
// - Console: a row for each line of the program's output and of each evaluation, CLI_DEBUG_CONSOLE_LINES at max, the
//   oldest out first.
//
// The rows of a view are indices in one cell, and their strings are offsets into one text cell beside it. Each cell has
// the size of the data, and the call takes it anew as the data outgrows it. The counts change as the rows do. The bar's
// steps carry whether each can act, and whether it shows. The field under the views takes an expression: a watch in
// Variables, and an evaluation in Console. The requests that the pane sends a session go through a table of the debug
// module's requests, cli_debug_pane_requests where the window begins the pane.
#ifndef DEBUG_PANE_H
#define DEBUG_PANE_H
#include "../../../../includes/pool/pool.h"
#include "debug.h"
#include "embed_dispatch_layout.h"

typedef struct CliDebugPaneViewCfg CliDebugPaneViewCfg;
typedef struct CliDebugPaneBarCfg CliDebugPaneBarCfg;
typedef struct CliDebugPaneInputCfg CliDebugPaneInputCfg;
typedef struct CliDebugPaneCommandCfg CliDebugPaneCommandCfg;

// the views, one displayed at a time, and how many
#define CLI_DEBUG_VIEW_FRAMES 0u
#define CLI_DEBUG_VIEW_VARIABLES 1u
#define CLI_DEBUG_VIEW_CONSOLE 2u
#define CLI_DEBUG_VIEWS 3u

// the rows' types: a frame, a scope, a variable, a watch, and a line of the console. Last, the notice that a view shows
// where it has no rows of its own
#define CLI_DEBUG_ROW_FRAME 0u
#define CLI_DEBUG_ROW_SCOPE 1u
#define CLI_DEBUG_ROW_VARIABLE 2u
#define CLI_DEBUG_ROW_WATCH 3u
#define CLI_DEBUG_ROW_LINE 4u
#define CLI_DEBUG_ROW_NOTICE 5u

// a console line's types: the program's output and its errors, the debugger's own words, an expression typed and
// what it came to
#define CLI_DEBUG_LINE_STDOUT 0u
#define CLI_DEBUG_LINE_STDERR 1u
#define CLI_DEBUG_LINE_CONSOLE 2u
#define CLI_DEBUG_LINE_INPUT 3u
#define CLI_DEBUG_LINE_RESULT 4u

// the bar's steps in their order, and how many
#define CLI_DEBUG_STEP_CONTINUE 0u
#define CLI_DEBUG_STEP_PAUSE 1u
#define CLI_DEBUG_STEP_OVER 2u
#define CLI_DEBUG_STEP_INTO 3u
#define CLI_DEBUG_STEP_OUT 4u
#define CLI_DEBUG_STEP_BACK 5u
#define CLI_DEBUG_STEP_BACKWARD 6u
#define CLI_DEBUG_STEP_RESTART 7u
#define CLI_DEBUG_STEP_STOP 8u
#define CLI_DEBUG_STEPS 9u

// the max lines the console carries, the max bytes the field takes with its end, and the max levels of variables
// under a scope
#define CLI_DEBUG_CONSOLE_LINES 5000u
#define CLI_DEBUG_FIELD_MAX 4096u
#define CLI_DEBUG_DEPTH 12u

// the max bytes of a row's text with its end
#define CLI_DEBUG_ROW_TEXT 4096u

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
    char text_copied[CLI_DEBUG_ROW_TEXT];
    char second_copied[CLI_DEBUG_ROW_TEXT];
    char third_copied[CLI_DEBUG_ROW_TEXT];
} CliDebugPaneRow;

// What a row pressed opens: the path in the tree, its end after it, and the line counted from 0 where `placed`
typedef struct
{
    const char *path;
    unsigned int line;
    int placed;
} CliDebugPaneOpen;

// The status line: its text and bytes, and whether it reports a failure
typedef struct
{
    const char *text;
    unsigned long long length;
    int failed;
} CliDebugPaneStatus;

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
} CliDebugBarItem;

// The field under the views: the typed text and its bytes, and the placeholder that shows while it is empty, with its
// bytes. Also whether the view on the screen has a field
typedef struct
{
    const char *text;
    unsigned long long length;
    const char *placeholder;
    unsigned long long placeholder_length;
    int displayed;
} CliDebugPaneField;

// The requests that the pane sends a session, the debug module's own in cli_debug_pane_requests. They are the sessions
// that run, a session's threads, a thread's stack, a frame's scopes, and a reference's variables. Also an expression
// evaluated, a step, a Python session's step into, and a session ended.
//
// The pane's commands send the rest: the exceptions to stop on, and a stop where data changes. Also the bytes and the
// instructions at an address, and the values of a name through a recorded run. Last, the bytecode of a Python line
typedef struct
{
    void (*sessions)(const CliDebugOutErrMsgIdStepCfg *args);
    int (*threads)(const CliDebugOutErrMsgIdStepCfg *args);
    int (*stack)(const CliDebugOutErrMsgIdThreadCfg *args);
    int (*scopes)(const CliDebugOutErrMsgCfg *args);
    int (*variables)(const CliDebugOutCfg *args);
    int (*evaluate)(const CliDebugOutErrMsgCfg *args);
    int (*step)(const CliDebugOutErrMsgIdThreadHowCfg *args);
    int (*step_across)(const CliDebugRootOutErrMsgCfg *args);
    void (*stop)(const CliDebugCfg *args);
    int (*exceptions)(const CliDebugJsonCfg *args);
    int (*watch_data)(const CliDebugOutCfg *args);
    int (*memory)(const CliDebugOutErrMsgIdReferenceOffsetCfg *args);
    int (*instructions)(const CliDebugOutErrMsgIdReferenceCfg *args);
    int (*history)(const CliDebugOutErrMsgIdCfg *args);
    int (*bytecode)(const CliDebugRootOutCfg *args);
} CliDebugPaneRequestsNs;
EMBED_TABLE_LAYOUT(CliDebugPaneRequestsNs, sessions, threads, stack, scopes, variables, evaluate, step, step_across,
                   stop, exceptions, watch_data, memory, instructions, history, bytecode);
EMBED_TABLE_STORAGE CliDebugPaneRequestsNs cli_debug_pane_requests EMBED_UNUSED = {
    .sessions = cli_debug_sessions,
    .threads = cli_debug_threads,
    .stack = cli_debug_stack,
    .scopes = cli_debug_scopes,
    .variables = cli_debug_variables,
    .evaluate = cli_debug_evaluate,
    .step = cli_debug_step,
    .step_across = cli_debug_step_across,
    .stop = cli_debug_stop,
    .exceptions = cli_debug_exceptions,
    .watch_data = cli_debug_watch_data,
    .memory = cli_debug_memory,
    .instructions = cli_debug_instructions,
    .history = cli_debug_history,
    .bytecode = cli_debug_bytecode,
};

// the pane begun for the tree at `root`. `woken` wakes the view's thread as an event goes into the store, and
// `requests` is the table that the pane's requests go through. Every view is empty, and the status line is the opening
// sentence
void cli_debug_pane_begin(const CliDebugPaneViewCfg *args);
// the sink that every session started for the pane gets. It pushes each event on the ring, from the adapter's thread
CliDebugSink cli_debug_pane_sink(const CliDebugPaneViewCfg *args);
// the events stored since the last step, read at `now_ms` for the tree at `root`, with their requests sent then. 1
// where a row, the bar or the status line changed
int cli_debug_pane_step(const CliDebugPaneViewCfg *args);
// when the next step falls: `now_ms` while events wait, else 0
unsigned long long cli_debug_pane_deadline_ms(const CliDebugPaneViewCfg *args);
// how many rows `view` has, with a notice's among them where it has none of its own
unsigned int cli_debug_pane_rows(const CliDebugPaneViewCfg *args);
// the row `at` of `view` into `row`. 1, or 0 past the last
int cli_debug_pane_row(const CliDebugPaneViewCfg *args);
// the scope or variable at the row `at` of Variables opened or closed, with its children read again. Or the watch at it
// taken out. 1 where the rows changed
int cli_debug_pane_toggle(const CliDebugPaneViewCfg *args);
// the row `at` of `view` pressed: a frame chosen, with its variables read again. Its file and line go into `open_out`
// where its path is in the tree. 1 where it opens one
int cli_debug_pane_press(const CliDebugPaneViewCfg *args);
// the view displayed, one of CLI_DEBUG_VIEW_FRAMES and the rest; `view` displayed; and the label of `view`, its bytes
// into `length_out`
unsigned int cli_debug_pane_displayed(const CliDebugPaneViewCfg *args);
void cli_debug_pane_view_set(const CliDebugPaneViewCfg *args);
const char *cli_debug_pane_label(const CliDebugPaneViewCfg *args);
struct CliDebugPaneViewCfg
{
    const char *root;
    unsigned long long now_ms;
    void (*woken)(void);
    const CliDebugPaneRequestsNs *requests;
    unsigned int view;
    unsigned int at;
    CliDebugPaneRow *row;
    CliDebugPaneOpen *open_out;
    unsigned long long *length_out;
};

typedef struct
{
    void (*begin)(const CliDebugPaneViewCfg *args);
    CliDebugSink (*sink)(const CliDebugPaneViewCfg *args);
    int (*step)(const CliDebugPaneViewCfg *args);
    unsigned long long (*deadline_ms)(const CliDebugPaneViewCfg *args);
    unsigned int (*rows)(const CliDebugPaneViewCfg *args);
    int (*row)(const CliDebugPaneViewCfg *args);
    int (*toggle)(const CliDebugPaneViewCfg *args);
    int (*press)(const CliDebugPaneViewCfg *args);
    unsigned int (*view)(const CliDebugPaneViewCfg *args);
    void (*view_set)(const CliDebugPaneViewCfg *args);
    const char *(*label)(const CliDebugPaneViewCfg *args);
} CliDebugPaneViewNs;
EMBED_TABLE_LAYOUT(CliDebugPaneViewNs, begin, sink, step, deadline_ms, rows, row, toggle, press, view, view_set, label);
EMBED_TABLE_STORAGE CliDebugPaneViewNs cli_debug_pane_view EMBED_UNUSED = {
    .begin = cli_debug_pane_begin,
    .sink = cli_debug_pane_sink,
    .step = cli_debug_pane_step,
    .deadline_ms = cli_debug_pane_deadline_ms,
    .rows = cli_debug_pane_rows,
    .row = cli_debug_pane_row,
    .toggle = cli_debug_pane_toggle,
    .press = cli_debug_pane_press,
    .view = cli_debug_pane_displayed,
    .view_set = cli_debug_pane_view_set,
    .label = cli_debug_pane_label,
};

// the bar's step `at` into `item`. 1, or 0 past the last
int cli_debug_pane_item(const CliDebugPaneBarCfg *args);
// the step `at` run on the chosen session for the tree at `root`. A refusal goes to the console as an error line. 1
// where it ran
int cli_debug_pane_run(const CliDebugPaneBarCfg *args);
// the status line into `status_out`
void cli_debug_pane_status(const CliDebugPaneBarCfg *args);
// the place among the steps of the step whose command ID is `name`, CLI_DEBUG_STEPS where none is
unsigned int cli_debug_pane_named(const CliDebugPaneBarCfg *args);
// The step whose command ID is `name` run for the tree at `root`. Where the step cannot act now, the reason goes to the
// console as an error line. 1 where it ran
int cli_debug_pane_step_run(const CliDebugPaneBarCfg *args);
// the JSON object `start` that a session began with, kept for Restart
void cli_debug_pane_started(const CliDebugPaneBarCfg *args);
// the start kept for Restart, empty where none is
const char *cli_debug_pane_start(const CliDebugPaneBarCfg *args);
struct CliDebugPaneBarCfg
{
    const char *root;
    unsigned int at;
    CliDebugBarItem *item;
    CliDebugPaneStatus *status_out;
    const char *name;
    const char *start;
};

typedef struct
{
    int (*item)(const CliDebugPaneBarCfg *args);
    int (*run)(const CliDebugPaneBarCfg *args);
    void (*status)(const CliDebugPaneBarCfg *args);
    unsigned int (*named)(const CliDebugPaneBarCfg *args);
    int (*step_run)(const CliDebugPaneBarCfg *args);
    void (*started)(const CliDebugPaneBarCfg *args);
    const char *(*start)(const CliDebugPaneBarCfg *args);
} CliDebugPaneBarNs;
EMBED_TABLE_LAYOUT(CliDebugPaneBarNs, item, run, status, named, step_run, started, start);
EMBED_TABLE_STORAGE CliDebugPaneBarNs cli_debug_pane_bar EMBED_UNUSED = {
    .item = cli_debug_pane_item,
    .run = cli_debug_pane_run,
    .status = cli_debug_pane_status,
    .named = cli_debug_pane_named,
    .step_run = cli_debug_pane_step_run,
    .started = cli_debug_pane_started,
    .start = cli_debug_pane_start,
};

// the field of the view on the screen, into `field_out`
void cli_debug_pane_field(const CliDebugPaneInputCfg *args);
// `size` bytes of `text` typed at the end of the field
void cli_debug_pane_type(const CliDebugPaneInputCfg *args);
// the key `name` pressed in the field for the tree at `root`. Enter adds the text as a watch in Variables, and
// evaluates it in the chosen frame in Console. Then the field empties. Backspace erases its last character. 1 where the
// field took the key
int cli_debug_pane_key(const CliDebugPaneInputCfg *args);
struct CliDebugPaneInputCfg
{
    const char *root;
    const char *text;
    unsigned long long size;
    const char *name;
    CliDebugPaneField *field_out;
};

typedef struct
{
    void (*field)(const CliDebugPaneInputCfg *args);
    void (*type)(const CliDebugPaneInputCfg *args);
    int (*key)(const CliDebugPaneInputCfg *args);
} CliDebugPaneInputNs;
EMBED_TABLE_LAYOUT(CliDebugPaneInputNs, field, type, key);
EMBED_TABLE_STORAGE CliDebugPaneInputNs cli_debug_pane_input EMBED_UNUSED = {
    .field = cli_debug_pane_field,
    .type = cli_debug_pane_type,
    .key = cli_debug_pane_key,
};

// The pane's own commands (debug_pane_commands.c). Whether `name` is one, and the least words that it takes. Then the
// command `name` run with `count` words for the tree at `root`. With no session, Open Disassembly View reads
// the bytecode of line `line` of the Python file at `path`, counted from 0, where `path` is not NULL. It writes what it
// did to the console: 1, or 0 where it refused, with the reason on the console
int cli_debug_pane_command_is(const CliDebugPaneCommandCfg *args);
unsigned int cli_debug_pane_command_least(const CliDebugPaneCommandCfg *args);
int cli_debug_pane_command(const CliDebugPaneCommandCfg *args);
// the exceptions to stop on and how a step goes, written into `out` as the members of a start's options, each with a
// comma before it
void cli_debug_pane_options(const CliDebugPaneCommandCfg *args);
// what the commands keep, emptied: no exceptions, steps in the reader's own code, and no values kept
void cli_debug_pane_commands_reset(void);
struct CliDebugPaneCommandCfg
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
    int (*command_is)(const CliDebugPaneCommandCfg *args);
    unsigned int (*least)(const CliDebugPaneCommandCfg *args);
    int (*command)(const CliDebugPaneCommandCfg *args);
    void (*options)(const CliDebugPaneCommandCfg *args);
} CliDebugPaneCommandNs;
EMBED_TABLE_LAYOUT(CliDebugPaneCommandNs, command_is, least, command, options);
EMBED_TABLE_STORAGE CliDebugPaneCommandNs cli_debug_pane_commands EMBED_UNUSED = {
    .command_is = cli_debug_pane_command_is,
    .least = cli_debug_pane_command_least,
    .command = cli_debug_pane_command,
    .options = cli_debug_pane_options,
};

#endif
