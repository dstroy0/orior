// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_pane.h: the Database tool's left column as the window reads it (db_pane.c). That is the connections that the
// tree's databases.json lists, the one chosen, and the ones open. Under the chosen one, when it is open, its schema
// shows as rows, a node a row. A thread reads each level from the connection's schema link as its node first opens, and
// the pane keeps it until it reads it again. The connection form shows in place of
// the schema while it is open. The one ask shows in place of either while the pane asks.
//
// Over the rows is the head. That is the connection that the pane works on, and the bar of tools with their labels and
// whether each can act. A statement runs on a thread of its own. Its answer goes to the view's thread through a wake,
// and the grid adopts it as the step collects it
#ifndef DB_PANE_H
#define DB_PANE_H
#include "../../../../includes/program/command_line/commands.h"
#include "../command_line/prompt.h"
#include "db.h"
#include "embed_dispatch_layout.h"

typedef struct CliDbPaneCfg CliDbPaneCfg;
typedef struct CliDbPaneHeadCfg CliDbPaneHeadCfg;
typedef struct CliDbPaneTreeCfg CliDbPaneTreeCfg;
typedef struct CliDbPaneInputCfg CliDbPaneInputCfg;

// no place, and the max names of a node's path. Also the rows of a page that a statement's first answer and each later
// read carry, and the max bytes of one statement's answer
#define CLI_DB_PANE_NONE 0xFFFFFFFFu
#define CLI_DB_PANE_PATH 3u
#define CLI_DB_PANE_PAGE 200ULL
#define CLI_DB_PANE_ANSWER (1ULL << 22u)

// the max bytes of one statement the pane runs
#define CLI_DB_PANE_STATEMENT (1ULL << 16u)

// the rows' types: a sentence, a node of the schema, a field of the form, and a choice of the form that a press steps.
// Also a box of the form that a press turns, the form's buttons, and a row of the ask
#define CLI_DB_PANE_ROW_NOTE 0u
#define CLI_DB_PANE_ROW_NODE 1u
#define CLI_DB_PANE_ROW_FIELD 2u
#define CLI_DB_PANE_ROW_CHOICE 3u
#define CLI_DB_PANE_ROW_BOX 4u
#define CLI_DB_PANE_ROW_BUTTONS 5u
#define CLI_DB_PANE_ROW_PROMPT 6u

// the head's rows, and its actions, with 0 for none. That is the connection that the pane works on, stepped on to the
// next. Then the bar's tools from the left: Connect or Disconnect, New, Edit, Read Again, Stop Reading, Stop, Commit
// and Roll Back
#define CLI_DB_PANE_HEAD_ROWS 2u
#define CLI_DB_PANE_PICK 1u
#define CLI_DB_PANE_CONNECT 2u
#define CLI_DB_PANE_NEW 3u
#define CLI_DB_PANE_EDIT 4u
#define CLI_DB_PANE_READ 5u
#define CLI_DB_PANE_STOP_READING 6u
#define CLI_DB_PANE_STOP 7u
#define CLI_DB_PANE_COMMIT 8u
#define CLI_DB_PANE_ROLLBACK 9u
#define CLI_DB_PANE_FIRST_TOOL CLI_DB_PANE_CONNECT
#define CLI_DB_PANE_LAST_TOOL CLI_DB_PANE_ROLLBACK

// the max bytes of a node row's text or detail with its end
#define CLI_DB_PANE_ROW_TEXT 2048u

// A row of the pane: its type and its depth in the schema. Also its text and its bytes: a node's label, a sentence, or
// a form row's label. Also its detail and its bytes: a node's type or column type, a field's text, EMBED_NULL for a
// password's, or a choice's word. Also whether a node opens and is open, whether a sentence or a level is a failure,
// and whether a field has the keys. Also whether a box is on, how many characters a password's field carries, and an
// ask's row or the form's buttons. Also the row's own bytes, into which the code copies a node's text and detail
typedef struct
{
    unsigned int type;
    unsigned int depth;
    const char *text;
    unsigned long long text_length;
    const char *detail;
    unsigned long long detail_length;
    int opens;
    int open;
    int failed;
    int focused;
    int on;
    int secret;
    unsigned long long characters;
    CliPromptRow prompt;
    char text_copied[CLI_DB_PANE_ROW_TEXT];
    char detail_copied[CLI_DB_PANE_ROW_TEXT];
} CliDbPaneRow;

// the pane begun, with `woken` to wake the view's thread as a run on its own thread ends
void cli_db_pane_begin(const CliDbPaneCfg *args);
// the connections of the tree at `root` read, each with whether it is open, and the chosen one kept where the tree
// still lists it
void cli_db_pane_read(const CliDbPaneCfg *args);
// the pane's title: the connection that it works on with its open mark, with its bytes into `length_out`
const char *cli_db_pane_title(const CliDbPaneCfg *args);
// how many rows the pane has, a number that changes as its data does
unsigned int cli_db_pane_rows(const CliDbPaneCfg *args);
// the row `at` into `row`: 1, or 0 past the last
int cli_db_pane_row(const CliDbPaneCfg *args);
// the step at `now_ms`: 1 where anything changed. The code adopts a run that its thread ended into the grid, reads its
// transaction's state, and opens its ask where it confirms first
int cli_db_pane_step(const CliDbPaneCfg *args);
// a statement of `size` bytes of `statement` run on the chosen connection, a job of the jobs' ring: 1 where it started.
// Where the connection is not open, the statement waits for a thread that opens it. `answered` is 1 where its ask
// already has an answer. The call gives 0 where the pane has no chosen connection or a run is on
int cli_db_pane_run(const CliDbPaneCfg *args);
// the run and the readings that are out waited for, at once where none is out. The step then adopts each
// whether a connection opens or a level of the schema reads on a thread, until the step takes it
int cli_db_pane_reading(const CliDbPaneCfg *args);
void cli_db_pane_waited(const CliDbPaneCfg *args);
// whether a run is on
int cli_db_pane_running(const CliDbPaneCfg *args);
struct CliDbPaneCfg
{
    void (*woken)(void);
    const char *root;
    unsigned int at;
    CliDbPaneRow *row;
    unsigned long long *length_out;
    unsigned long long now_ms;
    const char *statement;
    unsigned long long size;
    int answered;
};

typedef struct
{
    void (*begin)(const CliDbPaneCfg *args);
    void (*read)(const CliDbPaneCfg *args);
    const char *(*title)(const CliDbPaneCfg *args);
    unsigned int (*rows)(const CliDbPaneCfg *args);
    int (*row)(const CliDbPaneCfg *args);
    int (*step)(const CliDbPaneCfg *args);
    int (*run)(const CliDbPaneCfg *args);
    int (*running)(const CliDbPaneCfg *args);
    void (*waited)(const CliDbPaneCfg *args);
    int (*reading)(const CliDbPaneCfg *args);
} CliDbPaneNs;
EMBED_TABLE_LAYOUT(CliDbPaneNs, begin, read, title, rows, row, step, run, running, waited, reading);
EMBED_TABLE_STORAGE CliDbPaneNs cli_db_pane EMBED_UNUSED = {
    .begin = cli_db_pane_begin,
    .read = cli_db_pane_read,
    .title = cli_db_pane_title,
    .rows = cli_db_pane_rows,
    .row = cli_db_pane_row,
    .step = cli_db_pane_step,
    .run = cli_db_pane_run,
    .running = cli_db_pane_running,
    .waited = cli_db_pane_waited,
    .reading = cli_db_pane_reading,
};

// how many rows the head has
unsigned int cli_db_pane_head_rows(const CliDbPaneHeadCfg *args);
// the label of the head's action `which`, with its bytes into `length_out`, and whether it can act into `enabled_out`.
// It is Connect while the chosen connection is not open, and Disconnect while it is. Edit acts while the pane has a
// chosen one, and Commit and Roll Back while its transaction is open or failed. Stop acts while a statement runs, and
// Stop Reading while the code reads a level
const char *cli_db_pane_head_tool(const CliDbPaneHeadCfg *args);
// the action `which` taken for the tree at `root`. That is the next connection chosen, or the chosen one connected,
// with the ask for its password where its server refuses the one it has. Or the chosen one disconnected, the form
// opened new or on the chosen one, or the schema read again. Or a run stopped, or the transaction committed or rolled
// back
void cli_db_pane_action(const CliDbPaneHeadCfg *args);
// the catalog's ID of the command that the action `which` runs, empty where it runs none. The next connection is
// db-choose with no word
const char *cli_db_pane_action_command(const CliDbPaneHeadCfg *args);
// the action whose command the catalog names `name`, or 0 where `name` names no action
unsigned int cli_db_pane_action_named(const CliDbPaneHeadCfg *args);
struct CliDbPaneHeadCfg
{
    unsigned int which;
    unsigned long long *length_out;
    int *enabled_out;
    const char *root;
    const char *name;
};

typedef struct
{
    unsigned int (*head_rows)(const CliDbPaneHeadCfg *args);
    const char *(*head_tool)(const CliDbPaneHeadCfg *args);
    void (*action)(const CliDbPaneHeadCfg *args);
    const char *(*action_command)(const CliDbPaneHeadCfg *args);
    unsigned int (*action_named)(const CliDbPaneHeadCfg *args);
} CliDbPaneHeadNs;
EMBED_TABLE_LAYOUT(CliDbPaneHeadNs, head_rows, head_tool, action, action_command, action_named);
EMBED_TABLE_STORAGE CliDbPaneHeadNs cli_db_pane_head EMBED_UNUSED = {
    .head_rows = cli_db_pane_head_rows,
    .head_tool = cli_db_pane_head_tool,
    .action = cli_db_pane_action,
    .action_command = cli_db_pane_action_command,
    .action_named = cli_db_pane_action_named,
};

// the row `at` pressed, on its button `choice` where it has buttons, for the tree at `root`: 1 where the pane takes the
// keys. A node opens and reads its level as it first opens, or closes. A form's field gets the keys, its choice steps,
// its box turns, or its button acts. An ask's button gives the answer
int cli_db_pane_press(const CliDbPaneTreeCfg *args);
// the menu of the row `at`, or of the pane where `at` is CLI_DB_PANE_NONE, built as the menus' own rows: 1 where it has
// any. A node has Copy Name and Read Again, and Show Its First Rows for a table, a view, a materialized view or a
// foreign table. The pane's own menu holds the connections to choose among
int cli_db_pane_menu(const CliDbPaneTreeCfg *args);
// the command `name` with its `count` `words` run for the tree at `root`: 1 where it is the pane's. The commands are
// db-choose, db-copy-name, db-first-rows and db-read-again, and the head's actions by their commands
int cli_db_pane_command(const CliDbPaneTreeCfg *args);
struct CliDbPaneTreeCfg
{
    unsigned int at;
    unsigned int choice;
    const char *root;
    const char *name;
    const char *const *words;
    unsigned int count;
};

typedef struct
{
    int (*press)(const CliDbPaneTreeCfg *args);
    int (*menu)(const CliDbPaneTreeCfg *args);
    int (*command)(const CliDbPaneTreeCfg *args);
} CliDbPaneTreeNs;
EMBED_TABLE_LAYOUT(CliDbPaneTreeNs, press, menu, command);
EMBED_TABLE_STORAGE CliDbPaneTreeNs cli_db_pane_tree EMBED_UNUSED = {
    .press = cli_db_pane_press,
    .menu = cli_db_pane_menu,
    .command = cli_db_pane_command,
};

// the `size` bytes of `text` typed, a UTF-8 run, into the ask while the pane asks, else into the form's field that has
// the keys
void cli_db_pane_type(const CliDbPaneInputCfg *args);
// the key `name` pressed: the ask's keys while it asks, else the form's. Backspace erases the field's last character,
// and Tab passes the keys to the next field. Enter saves the form, and Escape closes it: 1 where the pane took it
int cli_db_pane_key(const CliDbPaneInputCfg *args);
struct CliDbPaneInputCfg
{
    const char *text;
    unsigned long long size;
    const char *name;
    const char *root;
};

typedef struct
{
    void (*type)(const CliDbPaneInputCfg *args);
    int (*key)(const CliDbPaneInputCfg *args);
} CliDbPaneInputNs;
EMBED_TABLE_LAYOUT(CliDbPaneInputNs, type, key);
EMBED_TABLE_STORAGE CliDbPaneInputNs cli_db_pane_input EMBED_UNUSED = {
    .type = cli_db_pane_type,
    .key = cli_db_pane_key,
};

#endif
