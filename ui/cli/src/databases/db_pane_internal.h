// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_pane_internal.h: the state of the Database pane that its four sources share, and the entries that each lends the
// others. The connections with their labels, the nodes of the schema over one text, and the rows on show as places
// among the nodes. Also the sentence row, the form, the owner of the ask and the run on its thread (db_pane.c,
// db_pane_tree.c, db_pane_act.c, db_form.c)
#ifndef DB_PANE_INTERNAL_H
#define DB_PANE_INTERNAL_H
#include "../../../../includes/text/typed.h"
#include "db_grid.h"
#include "db_pane.h"
#include "embed_atomic.h"

typedef struct CliDbPaneCtx CliDbPaneCtx;

// the fields of the form: its name, host, port, user, database, file and the machine that ssh goes through. The places
// of its rows: a field, the choice of type, the matters box, the choice of guard, the buttons and the refusal. Also the
// types and the guards that a choice steps through
#define CLI_DB_FORM_NAME 0u
#define CLI_DB_FORM_HOST 1u
#define CLI_DB_FORM_PORT 2u
#define CLI_DB_FORM_USER 3u
#define CLI_DB_FORM_DATABASE 4u
#define CLI_DB_FORM_FILE 5u
#define CLI_DB_FORM_SSH 6u
#define CLI_DB_FORM_FIELDS 7u
#define CLI_DB_FORM_TYPE 7u
#define CLI_DB_FORM_MATTERS 8u
#define CLI_DB_FORM_GUARD 9u
#define CLI_DB_FORM_BUTTONS 10u
#define CLI_DB_FORM_REFUSAL 11u
#define CLI_DB_FORM_ROWS 12u
#define CLI_DB_FORM_TYPES 3u
#define CLI_DB_FORM_GUARDS 2u

// A node of the schema: the places of its label, its type and its detail in the text, with their bytes. The places of
// the names of its path and their count, and the place of its parent, CLI_DB_PANE_NONE at the top. The first place of
// its children and their count, its depth, and whether it is a leaf, open and read. Also the sentence of a failed level
typedef struct
{
    unsigned long long label;
    unsigned long long label_length;
    unsigned long long type;
    unsigned long long type_length;
    unsigned long long detail;
    unsigned long long detail_length;
    unsigned long long path[CLI_DB_PANE_PATH];
    unsigned int path_count;
    unsigned int parent;
    unsigned int first;
    unsigned int children;
    unsigned int depth;
    unsigned char leaf;
    unsigned char open;
    unsigned char read;
    unsigned char failed;
} CliDbPaneNode;

// The form: its fields, each a typed text in a movable cell that it takes once at its max, and the chosen type and
// guard. Whether the connection matters, and the field with the keys, CLI_DB_PANE_NONE for none. Whether it edits a
// connection, and the name that the connection had. Whether the last save failed, and its refusal. The places of its
// rows and their count, and whether it is open
typedef struct
{
    CliTyped field[CLI_DB_FORM_FIELDS];
    unsigned int type;
    unsigned int guard;
    int matters;
    unsigned int focused;
    int editing;
    char was[CLI_NAME_MAX_LEN];
    int refused;
    char refusal[CLI_ERR_MSG_MAX_LEN];
    unsigned long long refusal_length;
    unsigned int row_place[CLI_DB_FORM_ROWS];
    unsigned int rows;
    int open;
} CliDbPaneForm;

// The run, a job of the jobs' ring of threads.c: its record of the ring, and the connection it runs on. Also the
// statement in a cell sized to it, and whether its ask got an answer. Then its answer's cell and line, its failure,
// whether it ran, and whether it is out until the step takes it
typedef struct
{
    CliThread thread;
    CliDbOpen *open;
    unsigned int connection;
    char *statement;
    unsigned long long size;
    int answered;
    char *answer;
    VerbaLinea out;
    CliDbFailure failure;
    int ran;
    int located;
} CliDbPaneRunning;

// The schema tree of a connection as the pane last showed it: its nodes and their text, each in a movable cell of its
// own. Also the rows on show, as places among the nodes in a movable cell of their own. The tree of the
// chosen connection is in the pane itself. The pane keeps the tree of each other connection here while the user
// chooses another. It shows that tree again when the user chooses the connection again, with its nodes open as they
// were, as each database client does
typedef struct
{
    const CarcerMovableEntry *node;
    unsigned int nodes;
    const CarcerMovableEntry *text;
    unsigned long long text_used;
    const CarcerMovableEntry *displayed;
    unsigned int displayed_count;
    unsigned int top_count;
} CliDbPaneTree;

// the max bytes a connection's label takes with its end: its name, its type in parentheses and the open mark
#define CLI_DB_PANE_LABEL (CLI_NAME_MAX_LEN + 32u)

// the max bytes of a transaction's state with its end
#define CLI_DB_PANE_TRANSACTION 16u

// The pane: the connections, the open link of each, NULL where none is open, and the state of the transaction of each.
// Also the kept tree of each while the user chooses another. One movable cell with room for them holds them all. The
// connections start at its start, the open links at `open_at`, the transactions at `transaction_at` and the kept trees
// at `retained_at`. The code reads each by copy and writes each in place.
//
// Their labels in a movable cell with room for them, the place of each label first and the texts of the labels after.
// The label last read out of it, the chosen label, CLI_DB_PANE_NONE for none, and its name. The nodes of the schema and
// their text, each in a movable cell with room for them. The rows on show, as places among the nodes in a movable cell.
//
// Whether a sentence row is there, the sentence, and whether it is a failure. The form. Whether the ask is for the
// pane, the retried password and the statement that the ask confirms. The node that the menu is for, the run, and what
// wakes the view's thread
typedef struct
{
    const CarcerMovableEntry *connections_cell;
    unsigned long long open_at;
    unsigned long long transaction_at;
    unsigned long long retained_at;
    unsigned int connections;
    const CarcerMovableEntry *labels;
    char label[CLI_DB_PANE_LABEL];
    unsigned int chosen;
    char chosen_name[CLI_NAME_MAX_LEN];
    const CarcerMovableEntry *node;
    unsigned int nodes;
    const CarcerMovableEntry *text;
    unsigned long long text_used;
    const CarcerMovableEntry *displayed;
    unsigned int displayed_count;
    unsigned int top_count;
    int noted;
    char note[CLI_ERR_MSG_MAX_LEN];
    unsigned long long note_length;
    int note_failed;
    CliDbPaneForm form;
    int asking;
    unsigned int menu_node;
    char *confirming;
    unsigned long long confirming_size;
    CliDbPaneRunning run;
    const char *root;
    void (*woken)(void);
} CliDbPaneState;

extern CliDbPaneState g_cli_db_pane_state;
// the job `run` run with `context` on the ring of the pane's jobs, after the jobs before it (db_pane.c)
void cli_db_pane_jobs_run(void (*run)(void *context), void *context);

// the places in the connections cell of the connection `at_`, of its open one, of its transaction and of its retained
// tree
#define CLI_DB_PANE_CONNECTION_AT(at_) ((unsigned long long)(at_) * sizeof(CliDbConnection))
#define CLI_DB_PANE_OPEN_AT(at_) (g_cli_db_pane_state.open_at + ((unsigned long long)(at_) * sizeof(CliDbOpen *)))
#define CLI_DB_PANE_TRANSACTION_AT(at_)                                                                                \
    (g_cli_db_pane_state.transaction_at + ((unsigned long long)(at_) * CLI_DB_PANE_TRANSACTION))
#define CLI_DB_PANE_RETAINED_AT(at_)                                                                                   \
    (g_cli_db_pane_state.retained_at + ((unsigned long long)(at_) * sizeof(CliDbPaneTree)))

// the labels of the connections, laid out again in a movable cell: the name, the type and the open mark of each. The
// label of the connection `at` in the label of the pane, cut to CLI_DB_PANE_LABEL bytes: its bytes, 0 for none. The
// sentence row set to `text`, as a failure where `failed`, none where `text` is NULL. The schema let go.
//
// The level under the node `at`, or the top where it is CLI_DB_PANE_NONE, from the schema link of the chosen
// connection. It goes after the nodes, and a failure goes as one failed node: 1, or 0 where the cells have no room. The
// rows on show, laid out again from the open nodes. The rows of the form, laid out again for its type.
//
// The chosen connection opened, with the password `text` where it is not NULL: 1, or 0. Where the server refused, the
// ask for its password opens; else the sentence row shows the failure
void cli_db_pane_labels_positioned(const CliDbPaneCtx *args);
unsigned long long cli_db_pane_label_read(const CliDbPaneCtx *args);
void cli_db_pane_note_set(const CliDbPaneCtx *args);
void cli_db_pane_schema_released(const CliDbPaneCtx *args);
// the tree of the chosen connection, moved into its kept place, which leaves the pane's empty. The kept tree of the
// connection `at`, moved into the pane: 1 where the connection had one, 0 where the pane stays as it is
void cli_db_pane_tree_retained(const CliDbPaneCtx *args);
int cli_db_pane_tree_restored(const CliDbPaneCtx *args);
int cli_db_pane_level_read(const CliDbPaneCtx *args);
void cli_db_pane_displayed_positioned(const CliDbPaneCtx *args);
void cli_db_pane_form_positioned(const CliDbPaneCtx *args);
int cli_db_pane_form_row(const CliDbPaneCtx *args);
int cli_db_pane_connected(const CliDbPaneCtx *args);
// the form opened, on the chosen connection where `editing`, new where not. A press of its row `at` on its button
// `choice` for the tree at `root`: 1 where a field took the keys. The form closed, its cells released
void cli_db_pane_form_open(const CliDbPaneCtx *args);
int cli_db_pane_form_press(const CliDbPaneCtx *args);
void cli_db_pane_form_close(const CliDbPaneCtx *args);
struct CliDbPaneCtx
{
    const char *text;
    int failed;
    unsigned int at;
    unsigned int choice;
    const char *root;
    int editing;
    CliDbPaneRow *row;
};

typedef struct
{
    void (*labels_positioned)(const CliDbPaneCtx *args);
    unsigned long long (*label_read)(const CliDbPaneCtx *args);
    void (*note_set)(const CliDbPaneCtx *args);
    void (*schema_released)(const CliDbPaneCtx *args);
    void (*tree_retained)(const CliDbPaneCtx *args);
    int (*tree_restored)(const CliDbPaneCtx *args);
    int (*level_read)(const CliDbPaneCtx *args);
    void (*displayed_positioned)(const CliDbPaneCtx *args);
    void (*form_positioned)(const CliDbPaneCtx *args);
    int (*form_row)(const CliDbPaneCtx *args);
    int (*connected)(const CliDbPaneCtx *args);
    void (*form_open)(const CliDbPaneCtx *args);
    int (*form_press)(const CliDbPaneCtx *args);
    void (*form_close)(const CliDbPaneCtx *args);
} CliDbPaneInternalNs;
EMBED_TABLE_LAYOUT(CliDbPaneInternalNs, labels_positioned, label_read, note_set, schema_released, tree_retained,
                   tree_restored, level_read, displayed_positioned, form_positioned, form_row, connected, form_open,
                   form_press, form_close);
EMBED_TABLE_STORAGE CliDbPaneInternalNs cli_db_pane_internal EMBED_UNUSED = {
    .labels_positioned = cli_db_pane_labels_positioned,
    .label_read = cli_db_pane_label_read,
    .note_set = cli_db_pane_note_set,
    .schema_released = cli_db_pane_schema_released,
    .tree_retained = cli_db_pane_tree_retained,
    .tree_restored = cli_db_pane_tree_restored,
    .level_read = cli_db_pane_level_read,
    .displayed_positioned = cli_db_pane_displayed_positioned,
    .form_positioned = cli_db_pane_form_positioned,
    .form_row = cli_db_pane_form_row,
    .connected = cli_db_pane_connected,
    .form_open = cli_db_pane_form_open,
    .form_press = cli_db_pane_form_press,
    .form_close = cli_db_pane_form_close,
};

#endif
