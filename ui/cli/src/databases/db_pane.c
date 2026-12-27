// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// db_pane.c: the Database pane's state, its rows and its runs. The connections that the tree lists are in one movable
// cell sized to them. That cell holds the open one of each, each transaction's state, and the kept tree of each. The
// code lays them out in a cell of the read and writes them once. A read again matches the open ones by name, and the
// code closes a connection that the tree no longer lists.
//
// The labels are in one movable cell, laid out again as a connection opens or closes. The code reads them out of it a
// label at a time.
//
// A statement runs on a thread of its own into a cell sized to the max that an answer takes. The thread sets its end
// and wakes the view's thread. That thread's step takes the answer into the grid, or opens the ask where the run
// confirms first. It gives the run's cells back
#include "db_pane.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "db_grid.h"
#include "db_internal.h"
#include "sql.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "db_pane_cells.h"
#include "embed_atomic.h"
#include "embed_types.h"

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
    Typed field[CLI_DB_FORM_FIELDS];
    unsigned int type;
    unsigned int guard;
    int matters;
    unsigned int focused;
    int editing;
    char was[NAME_MAX_LEN];
    int refused;
    char refusal[ERR_MSG_MAX_LEN];
    unsigned long long refusal_length;
    unsigned int row_place[CLI_DB_FORM_ROWS];
    unsigned int rows;
    int open;
} CliDbPaneForm;

// The run, a job of the jobs' ring of threads.c: its record of the ring, and the connection it runs on. Also the
// statement in a cell sized to it, and whether its ask got an answer. Then its answer's cell and line, its failure,
// whether it ran, and whether it is out until the step takes it. Last, whether it waits for a reading that opens its
// connection, or for a page of the grid or a stop that uses it. Also the name of that connection
typedef struct
{
    Thread thread;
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
    int waits;
    int paged;
    char name[NAME_MAX_LEN];
} CliDbPaneRunning;

// the readings that are out at a time: one for each connection that opens, and the stop of a statement and of a level
#define CLI_DB_PANE_READINGS (CLI_DB_OPENS + 2u)
// what a reading stops at the server: nothing, the statement of the run, or the read of a level
#define CLI_DB_PANE_STOPS_NONE 0u
#define CLI_DB_PANE_STOPS_STATEMENT 1u
#define CLI_DB_PANE_STOPS_LEVEL 2u

// One reading, a job of the jobs' ring as the run is. With `connects`, it opens the connection `config` of the tree at
// `root` into `open`, with `password` where the user typed one. Else it reads the level under `parent`, whose path is
// `names`, from the schema link of `open` into `answer`. `tree` is the serial of the pane's tree at its begin. With
// `stops`, it reads nothing, and stops what runs on `open`. The server can take seconds to take a stop.
//
// The job alone reads and writes the record until the step takes it, except for `lets_go`. That is 1 where the pane let
// `open` go, and the step then closes it
typedef struct
{
    Thread thread;
    int located;
    int connects;
    unsigned int stops;
    int lets_go;
    CliDbConnection config;
    char root[PATH_MAX_LEN];
    char password[NAME_MAX_LEN + 1u];
    int typed;
    CliDbOpen *open;
    unsigned int parent;
    char names[CLI_DB_PANE_PATH][CLI_DB_FIELD];
    unsigned int path_count;
    unsigned long long tree;
    PlatformText answer;
    int read;
    CliDbFailure failure;
} CliDbPaneReading;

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
#define CLI_DB_PANE_LABEL (NAME_MAX_LEN + 32u)

// the max bytes of a transaction's state with its end
#define CLI_DB_PANE_TRANSACTION 16u

// The pane: the connections, the open link of each, EMBED_NULL where none is open, and the state of the transaction of
// each. Also the kept tree of each while the user chooses another. One movable cell with room for them holds them all.
// The connections start at its start, the open links at `open_at`, the transactions at `transaction_at` and the kept
// trees at `retained_at`. The code reads each by copy and writes each in place.
//
// Their labels in a movable cell with room for them, the place of each label first and the texts of the labels after.
// The label last read out of it, the chosen label, CLI_DB_PANE_NONE for none, and its name. The nodes of the schema and
// their text, each in a movable cell with room for them. The rows on show, as places among the nodes in a movable cell.
//
// The serial of the tree, which moves as the pane shows another tree, and whether the pane read the top level of it.
//
// Whether a sentence row is there, the sentence, and whether it is a failure. The form. Whether the ask is for the
// pane, the retried password and the statement that the ask confirms. The node that the menu is for, the run, the
// readings, and what wakes the view's thread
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
    char chosen_name[NAME_MAX_LEN];
    const CarcerMovableEntry *node;
    unsigned int nodes;
    const CarcerMovableEntry *text;
    unsigned long long text_used;
    const CarcerMovableEntry *displayed;
    unsigned int displayed_count;
    unsigned int top_count;
    unsigned long long tree;
    int top_read;
    int noted;
    char note[ERR_MSG_MAX_LEN];
    unsigned long long note_length;
    int note_failed;
    CliDbPaneForm form;
    int asking;
    unsigned int menu_node;
    char *confirming;
    unsigned long long confirming_size;
    CliDbPaneRunning run;
    CliDbPaneReading reading[CLI_DB_PANE_READINGS];
    const char *root;
    void (*woken)(void);
} CliDbPaneState;

// the job `run` run with `context` on the ring of the pane's jobs, after the jobs before it (db_pane.c)
static void cli_db_pane_jobs_run(void (*run)(void *context), void *context);

// the places in the connections cell of the connection `at_`, of its open one, of its transaction and of its retained
// tree
#define CLI_DB_PANE_CONNECTION_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliDbConnection))
#define CLI_DB_PANE_OPEN_AT(at_) (s_cli_db_pane_state.open_at + ((unsigned long long)(at_) * EMBED_SIZEOF(CliDbOpen *)))
#define CLI_DB_PANE_TRANSACTION_AT(at_)                                                                                \
    (s_cli_db_pane_state.transaction_at + ((unsigned long long)(at_) * CLI_DB_PANE_TRANSACTION))
#define CLI_DB_PANE_RETAINED_AT(at_)                                                                                   \
    (s_cli_db_pane_state.retained_at + ((unsigned long long)(at_) * EMBED_SIZEOF(CliDbPaneTree)))

// the labels of the connections, laid out again in a movable cell: the name, the type and the open mark of each. The
// label of the connection `at` in the label of the pane, cut to CLI_DB_PANE_LABEL bytes: its bytes, 0 for none. The
// sentence row set to `text`, as a failure where `failed`, none where `text` is EMBED_NULL. The schema let go.
//
// The level under the node `at`, or the top where it is CLI_DB_PANE_NONE, from the schema link of the chosen
// connection. A reading reads it, and the step puts it after the nodes, with a failure as one failed node. 1, or 0
// where the reading could not begin. The rows on show, laid out again from the open nodes. The rows of the form, laid
// out again for its type.
//
// The chosen connection opened by a reading, with the password `text` where it is not EMBED_NULL. 1, or 0 where the
// reading could not begin. Where the server refuses, the step opens the ask for its password; else the sentence row
// shows the failure
static void cli_db_pane_labels_positioned(const CliDbPaneCtx *args);
static unsigned long long cli_db_pane_label_read(const CliDbPaneCtx *args);
static void cli_db_pane_note_set(const CliDbPaneCtx *args);
static void cli_db_pane_schema_released(const CliDbPaneCtx *args);
// the tree of the chosen connection, moved into its kept place, which leaves the pane's empty. The kept tree of the
// connection `at`, moved into the pane: 1 where the connection had one, 0 where the pane stays as it is
static void cli_db_pane_tree_retained(const CliDbPaneCtx *args);
static int cli_db_pane_tree_restored(const CliDbPaneCtx *args);
static int cli_db_pane_level_read(const CliDbPaneCtx *args);
static void cli_db_pane_displayed_positioned(const CliDbPaneCtx *args);
static void cli_db_pane_form_positioned(const CliDbPaneCtx *args);
static int cli_db_pane_form_row(const CliDbPaneCtx *args);
static int cli_db_pane_connected(const CliDbPaneCtx *args);
// the form opened, on the chosen connection where `editing`, new where not. A press of its row `at` on its button
// `choice` for the tree at `root`: 1 where a field took the keys. The form closed, its cells released
static void cli_db_pane_form_open(const CliDbPaneCtx *args);
static int cli_db_pane_form_press(const CliDbPaneCtx *args);
static void cli_db_pane_form_close(const CliDbPaneCtx *args);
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

// The pane's state. Only a job of the pane reads and writes it, but the run's thread, which reads its own run and the
// wake
static CliDbPaneState s_cli_db_pane_state;

// the max bytes of the connections' list, and the sentence of the pane with no connection. Also the open mark, and the
// buttons of the ask before a guarded statement
#define PANE_LIST (1ULL << 18u)
#define PANE_NONE_CHOSEN command_line_message("db-pane.no-connection")
#define PANE_OPEN_MARK " \xE2\x97\x8F"

static const char *const s_run_choices[2] = {"db-pane.run", "db-pane.cancel"};

// The jobs of the pane, on a claim and job ring of their own
static JobRing s_db_pane_jobs = JOB_RING_INIT(s_db_pane_jobs);

static void cli_db_pane_jobs_run(void (*run)(void *context), void *context)
{
    job_ring_run(&s_db_pane_jobs, run, context);
}

// the places of the ring of the ended runs and readings as a shift
#define PANE_ENDS_SHIFT 3u
EMBED_STATIC_ASSERT(CLI_DB_PANE_READINGS < (1u << PANE_ENDS_SHIFT),
                    "the ring has a place for each reading and the run");

// The ended runs and readings: a ticket ring of embedded_types over its places, behind its turnstiles. Each pushes its
// record under the next ticket as its last act, and the step pops them in order. The wake moves at each pop. The step
// alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << PANE_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << PANE_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static Wake s_end_wake = WAKE_INIT;

// The record `run` of a run or a reading pushed on the ring of the ended ones under the next ticket. The push waits
// while the place of the ticket holds the ticket of one lap before. Then the view's thread wakes
static void pane_end_pushed(void *run)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_end_wake);
        if (ticket_order_room(&s_ends, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_end_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the run as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)run;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, run, &found);
    if (s_cli_db_pane_state.woken != EMBED_NULL)
    {
        s_cli_db_pane_state.woken();
    }
}

// The record of the next ended run or reading on the ring, which the step pops, and its place released. EMBED_NULL
// where none ended
static void *pane_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the run that waits for the room of its place
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_end_wake);
    return popped;
}

// the reading that opens the connection `name`, EMBED_NULL where none does
static CliDbPaneReading *pane_connecting(const char *name)
{
    CliDbPaneReading *found = EMBED_NULL;
    for (unsigned int at = 0u; at < CLI_DB_PANE_READINGS; at += 1u)
    {
        CliDbPaneReading *const one = &s_cli_db_pane_state.reading[at];
        const int same = one->located && one->connects &&
                         cellul.eq(&(CatenaFinitaCfg){.src = one->config.name, .other = name, .cap = NAME_MAX_LEN});
        found = same ? one : found;
    }
    return found;
}

// the reading that reads a level from `open`, EMBED_NULL where none does
static CliDbPaneReading *pane_level_reading(const CliDbOpen *open)
{
    CliDbPaneReading *found = EMBED_NULL;
    for (unsigned int at = 0u; (open != EMBED_NULL) && (at < CLI_DB_PANE_READINGS); at += 1u)
    {
        CliDbPaneReading *const one = &s_cli_db_pane_state.reading[at];
        const int reads = one->located && !one->connects && (one->stops == CLI_DB_PANE_STOPS_NONE);
        found = (reads && (one->open == open)) ? one : found;
    }
    return found;
}

// the reading that stops `stops` on `open`, EMBED_NULL where none does
static CliDbPaneReading *pane_stopping(const CliDbOpen *open, unsigned int stops)
{
    CliDbPaneReading *found = EMBED_NULL;
    for (unsigned int at = 0u; (open != EMBED_NULL) && (at < CLI_DB_PANE_READINGS); at += 1u)
    {
        CliDbPaneReading *const one = &s_cli_db_pane_state.reading[at];
        found = (one->located && (one->stops == stops) && (one->open == open)) ? one : found;
    }
    return found;
}

// The open connection `open` closed. Where a reading, a stop or a page of the grid still uses it, the last of them to
// end closes it
static void pane_open_let_go(CliDbOpen *open)
{
    CliDbPaneReading *reading = pane_level_reading(open);
    reading = (reading != EMBED_NULL) ? reading : pane_stopping(open, CLI_DB_PANE_STOPS_STATEMENT);
    reading = (reading != EMBED_NULL) ? reading : pane_stopping(open, CLI_DB_PANE_STOPS_LEVEL);
    if (reading != EMBED_NULL)
    {
        reading->lets_go = 1;
        return;
    }
    if (!EMBED_CALL(cli_db_grid.let_go, CliDbGridCfg, .open = open))
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open);
    }
}

// a record of a reading that is not out, all zero, EMBED_NULL where each is out
static CliDbPaneReading *pane_reading_free(void)
{
    CliDbPaneReading *found = EMBED_NULL;
    for (unsigned int at = 0u; (found == EMBED_NULL) && (at < CLI_DB_PANE_READINGS); at += 1u)
    {
        CliDbPaneReading *const one = &s_cli_db_pane_state.reading[at];
        found = one->located ? EMBED_NULL : one;
    }
    if (found != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = found, .val = 0, .bytes = EMBED_SIZEOF(*found)});
    }
    return found;
}

// The end of the reading `reading`: its connection opened or refused, or its level put in the tree. Then the next level
// that the tree waits for, given to a reading
static void pane_reading_ended(CliDbPaneReading *reading);
static void pane_levels_next(void);

typedef struct
{
    const char *name;
    const Json *json;
    unsigned int node;
    CliDbOpen *open;
    unsigned int at;
    const char *text;
    unsigned long long size;
} DbPaneCtx;

// the transaction's state of the connection `at` as its open one `open` has it written into the connections cell
EMBED_INLINE void transaction_written(const DbPaneCtx *args)
{
    char transaction[CLI_DB_PANE_TRANSACTION] = {0};
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = transaction,
                           .src = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = args->open),
                           .cap = CLI_DB_PANE_TRANSACTION});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_TRANSACTION_AT(args->at),
                                                                  .src = transaction,
                                                                  .bytes = EMBED_SIZEOF(transaction)});
}

static void cli_db_pane_begin_run(const CliDbPaneCfg *args)
{
    s_cli_db_pane_state.woken = args->woken;
    EMBED_CALL(cli_db_grid.begin, CliDbGridCfg, .woken = args->woken);
    s_cli_db_pane_state.chosen = CLI_DB_PANE_NONE;
    s_cli_db_pane_state.menu_node = CLI_DB_PANE_NONE;
    s_cli_db_pane_state.form.focused = CLI_DB_PANE_NONE;
}

// One cli_db_pane_begin as a job: what the caller asks
typedef struct
{
    const CliDbPaneCfg *args;
} CliDbPaneBeginJob;

static void cli_db_pane_begin_job(void *context)
{
    const CliDbPaneBeginJob *const job = context;
    cli_db_pane_begin_run(job->args);
}

void cli_db_pane_begin(const CliDbPaneCfg *args)
{
    CliDbPaneBeginJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_begin_job, &job);
}

static void cli_db_pane_labels_positioned_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    unsigned long long bytes = 0ULL;
    CliDbConnection connection;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = EMBED_SIZEOF(CliDbConnection)});
        bytes += cellul.len(&(CatenaFinitaCfg){.src = connection.name, .cap = NAME_MAX_LEN}) +
                 cellul.len(&(CatenaFinitaCfg){.src = connection.type, .cap = 16ULL}) + EMBED_SIZEOF(PANE_OPEN_MARK) +
                 4ULL;
    }
    // the labels laid out in the temporary tier, each's place first and the texts after, then written into their
    // movable cell whole. The code gives the cell before back first
    const unsigned long long starts = (unsigned long long)pane->connections * EMBED_SIZEOF(unsigned long long);
    if (pane->labels != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->labels, g_db_pane_owner);
        pane->labels = EMBED_NULL;
    }
    unsigned char *const positioned =
        (pane->connections != 0u) ? g_platform_guard->temporary_buf_alloc(starts + bytes, g_db_pane_owner) : EMBED_NULL;
    if (positioned == EMBED_NULL)
    {
        return;
    }
    unsigned long long *const label_at = (unsigned long long *)(void *)positioned;
    VerbaLinea line = {(char *)(positioned + starts), bytes, 0ULL};
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = EMBED_SIZEOF(CliDbConnection)});
        label_at[at] = starts + line.at;
        (void)mmgr_line_put(&line, connection.name);
        (void)mmgr_line_put(&line, " (");
        (void)mmgr_line_put(&line, connection.type);
        CliDbOpen *open = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open,
                                                                     .bytes = EMBED_SIZEOF(open)});
        (void)mmgr_line_put(&line, (open != EMBED_NULL) ? ")" PANE_OPEN_MARK : ")");
        mmgr_line_ch(&line, '\0');
    }
    pane->labels = g_platform_guard->movable_buf_alloc(starts + line.at, g_db_pane_owner);
    if (pane->labels != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = pane->labels, .offset = 0ULL, .src = positioned, .bytes = starts + line.at});
    }
    g_platform_guard->buf_release(positioned, g_db_pane_owner);
}

// One cli_db_pane_labels_positioned as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneLabelsPositionedJob;

static void cli_db_pane_labels_positioned_job(void *context)
{
    const CliDbPaneLabelsPositionedJob *const job = context;
    cli_db_pane_labels_positioned_run(job->args);
}

static void cli_db_pane_labels_positioned(const CliDbPaneCtx *args)
{
    CliDbPaneLabelsPositionedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_labels_positioned_job, &job);
}

static unsigned long long cli_db_pane_label_read_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    pane->label[0] = '\0';
    if ((pane->labels == EMBED_NULL) || (args->at >= pane->connections))
    {
        return 0ULL;
    }
    unsigned long long place = 0ULL;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = pane->labels,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(place),
                            .dst = &place,
                            .bytes = EMBED_SIZEOF(place)});
    const unsigned long long measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = pane->labels, .offset = place});
    const unsigned long long length =
        (measured < EMBED_SIZEOF(pane->label) - 1ULL) ? measured : EMBED_SIZEOF(pane->label) - 1ULL;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = pane->labels, .offset = place, .dst = pane->label, .bytes = length});
    pane->label[length] = '\0';
    return length;
}

// One cli_db_pane_label_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    unsigned long long out;
} CliDbPaneLabelReadJob;

static void cli_db_pane_label_read_job(void *context)
{
    CliDbPaneLabelReadJob *const job = context;
    job->out = cli_db_pane_label_read_run(job->args);
}

static unsigned long long cli_db_pane_label_read(const CliDbPaneCtx *args)
{
    CliDbPaneLabelReadJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_label_read_job, &job);
    return job.out;
}

static void cli_db_pane_note_set_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    char words[ERR_MSG_MAX_LEN];
    VerbaLinea line = {words, EMBED_SIZEOF(words), 0ULL};
    const char *text = args->text;
    if (text == EMBED_NULL)
    {
        // the sentence the state is as: no connection chosen, one chosen and not connected, or none where it is
        CliDbOpen *open = EMBED_NULL;
        if (pane->chosen != CLI_DB_PANE_NONE)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                         .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                         .dst = &open,
                                                                         .bytes = EMBED_SIZEOF(open)});
        }
        if (pane->chosen == CLI_DB_PANE_NONE)
        {
            text = PANE_NONE_CHOSEN;
        }
        else if (open == EMBED_NULL)
        {
            CliDbConnection connection;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                    .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                    .dst = &connection,
                                    .bytes = EMBED_SIZEOF(CliDbConnection)});
            command_line_message_put(&(MessageCfg){.id = "db-pane.not-connected",
                                                   .out = &line,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){connection.name},
                                                   .count = 1u});
            (void)mmgr_line_finish(&line);
            text = words;
        }
    }
    // the sentence cut to the pane's note bytes
    const unsigned long long length =
        (text != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = EMBED_SIZEOF(pane->note) - 1ULL})
                             : 0ULL;
    pane->noted = text != EMBED_NULL;
    if (pane->noted)
    {
        memor.cpy(&(MemoriaCfg){.dst = pane->note, .src = text, .bytes = length});
    }
    pane->note[length] = '\0';
    pane->note_length = length;
    pane->note_failed = pane->noted && args->failed;
}

// One cli_db_pane_note_set as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneNoteSetJob;

static void cli_db_pane_note_set_job(void *context)
{
    const CliDbPaneNoteSetJob *const job = context;
    cli_db_pane_note_set_run(job->args);
}

static void cli_db_pane_note_set(const CliDbPaneCtx *args)
{
    CliDbPaneNoteSetJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_note_set_job, &job);
}

// the connection of the name `name` among the open ones before the read, EMBED_NULL where none is
EMBED_INLINE CliDbOpen *open_named(const DbPaneCtx *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbConnection connection;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        CliDbOpen *open = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open,
                                                                     .bytes = EMBED_SIZEOF(open)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = EMBED_SIZEOF(CliDbConnection)});
        if ((open != EMBED_NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = connection.name, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return open;
        }
    }
    return EMBED_NULL;
}

// The state of the transaction of `open` into `state`. While a page of the grid reads from it, a thread has its link,
// and the state stays as the pane has it
static void transaction_kept(CliDbOpen *open, char state[CLI_DB_PANE_TRANSACTION])
{
    if (!EMBED_CALL(cli_db_grid.paging, CliDbGridCfg, .open = open))
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = state,
                               .src = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = open),
                               .cap = CLI_DB_PANE_TRANSACTION});
        return;
    }
    for (unsigned int at = 0u; at < s_cli_db_pane_state.connections; at += 1u)
    {
        CliDbOpen *one = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(one)});
        if (one == open)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                         .offset = CLI_DB_PANE_TRANSACTION_AT(at),
                                                                         .dst = state,
                                                                         .bytes = CLI_DB_PANE_TRANSACTION});
        }
    }
}

static void cli_db_pane_read_run(const CliDbPaneCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    pane->root = args->root;
    char *const listed =
        (args->root != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(PANE_LIST, g_db_pane_owner) : EMBED_NULL;
    VerbaLinea out = {listed, (listed != EMBED_NULL) ? PANE_LIST : 0ULL, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int list_read = (listed != EMBED_NULL) &&
                          EMBED_CALL(cli_db_out_root.list, CliDbOutRootCfg, .root = args->root, .opens = EMBED_NULL,
                                     .count = 0u, .out = &out, .err_msg = &err_msg) &&
                          mmgr_line_ok(&out);
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int root = list_read ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                                     .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                                     .text_more = 0ULL, .err_msg = &err_msg, .owner = g_db_pane_owner)
                                        : JSON_NONE;
    const unsigned int count = (root != JSON_NONE) ? json.node[root].count : 0u;
    // the connections, the open one of each, the transactions and the kept trees, laid out in a cell of the read sized
    // to the list. The code then writes them once into the connections cell
    const unsigned long long connection_bytes = (unsigned long long)count * EMBED_SIZEOF(CliDbConnection);
    const unsigned long long open_bytes = (unsigned long long)count * EMBED_SIZEOF(CliDbOpen *);
    const unsigned long long transaction_bytes = (unsigned long long)count * CLI_DB_PANE_TRANSACTION;
    const unsigned long long retained_bytes = (unsigned long long)count * EMBED_SIZEOF(CliDbPaneTree);
    const unsigned long long bytes = connection_bytes + open_bytes + transaction_bytes + retained_bytes;
    unsigned char *const cell =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(bytes, g_db_pane_owner) : EMBED_NULL;
    CliDbConnection *const connection = (CliDbConnection *)(void *)cell;
    CliDbOpen **const open = (cell != EMBED_NULL) ? (CliDbOpen **)(void *)(cell + connection_bytes) : EMBED_NULL;
    char (*const transaction)[CLI_DB_PANE_TRANSACTION] =
        (cell != EMBED_NULL) ? (char (*)[CLI_DB_PANE_TRANSACTION])(void *)(cell + connection_bytes + open_bytes)
                             : EMBED_NULL;
    CliDbPaneTree *const retained =
        (cell != EMBED_NULL) ? (CliDbPaneTree *)(void *)(cell + connection_bytes + open_bytes + transaction_bytes)
                             : EMBED_NULL;
    if (retained != EMBED_NULL)
    {
        memor.set(&(MemoriaCfg){.dst = retained, .val = 0, .bytes = retained_bytes});
    }
    unsigned int read_count = 0u;
    for (unsigned int at = 0u; (cell != EMBED_NULL) && (at < count); at += 1u)
    {
        const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                             .array = root, .index = at);
        if (!EMBED_CALL(cli_db_connection_err_msg.connection_get, CliDbConnectionErrMsgCfg,
                        .connection_out = &connection[read_count], .err_msg = &err_msg, .json = &json,
                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                           .object = item, .name = "connection")))
        {
            continue;
        }
        open[read_count] = EMBED_CALL(open_named, DbPaneCtx, .name = connection[read_count].name);
        transaction[read_count][0] = '\0';
        if (open[read_count] != EMBED_NULL)
        {
            transaction_kept(open[read_count], transaction[read_count]);
        }
        read_count += 1u;
    }
    g_platform_guard->buf_release(json.node, g_db_pane_owner);
    g_platform_guard->buf_release(listed, g_db_pane_owner);
    // the code closes an open connection that the tree no longer lists. A kept tree moves to its connection's new
    // place, and the code releases one of a connection that the tree no longer lists
    CliDbConnection before;
    CliDbPaneTree retained_before;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        CliDbOpen *open_before = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open_before,
                                                                     .bytes = EMBED_SIZEOF(open_before)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &before,
                                                                     .bytes = EMBED_SIZEOF(CliDbConnection)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_RETAINED_AT(at),
                                                                     .dst = &retained_before,
                                                                     .bytes = EMBED_SIZEOF(CliDbPaneTree)});
        int listed_still = 0;
        int moved = 0;
        for (unsigned int each = 0u; each < read_count; each += 1u)
        {
            listed_still = listed_still || (open[each] == open_before);
            if ((retained != EMBED_NULL) && !moved &&
                cellul.eq(&(CatenaFinitaCfg){.src = connection[each].name, .other = before.name, .cap = NAME_MAX_LEN}))
            {
                retained[each] = retained_before;
                moved = 1;
            }
        }
        if ((open_before != EMBED_NULL) && !listed_still && (open_before != pane->run.open))
        {
            EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .open = open_before);
            pane_open_let_go(open_before);
        }
        if (!moved && (retained_before.node != EMBED_NULL))
        {
            (void)g_platform_guard->movable_buf_release(retained_before.node, g_db_pane_owner);
            (void)g_platform_guard->movable_buf_release(retained_before.text, g_db_pane_owner);
        }
        if (!moved && (retained_before.displayed != EMBED_NULL))
        {
            (void)g_platform_guard->movable_buf_release(retained_before.displayed, g_db_pane_owner);
        }
    }
    if (pane->connections_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->connections_cell, g_db_pane_owner);
    }
    pane->connections_cell =
        (cell != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_db_pane_owner) : EMBED_NULL;
    if (pane->connections_cell != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = pane->connections_cell, .offset = 0ULL, .src = cell, .bytes = bytes});
    }
    g_platform_guard->buf_release(cell, g_db_pane_owner);
    pane->open_at = connection_bytes;
    pane->transaction_at = connection_bytes + open_bytes;
    pane->retained_at = connection_bytes + open_bytes + transaction_bytes;
    pane->connections = (pane->connections_cell != EMBED_NULL) ? read_count : 0u;
    // the connection chosen is where the tree still lists it
    const unsigned int was = pane->chosen;
    pane->chosen = CLI_DB_PANE_NONE;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &before,
                                                                     .bytes = EMBED_SIZEOF(CliDbConnection)});
        pane->chosen =
            cellul.eq(&(CatenaFinitaCfg){.src = before.name, .other = pane->chosen_name, .cap = NAME_MAX_LEN})
                ? at
                : pane->chosen;
    }
    if ((pane->chosen == CLI_DB_PANE_NONE) || (was == CLI_DB_PANE_NONE))
    {
        EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
    }
    if (pane->chosen == CLI_DB_PANE_NONE)
    {
        pane->chosen_name[0] = '\0';
    }
    EMBED_CALL(cli_db_pane_internal.labels_positioned, CliDbPaneCtx, .at = 0u);
    EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = EMBED_NULL);
    CliDbOpen *chosen_open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &chosen_open,
                                                                 .bytes = EMBED_SIZEOF(chosen_open)});
    if ((chosen_open != EMBED_NULL) && (pane->nodes == 0u))
    {
        pane_levels_next();
    }
}

// One cli_db_pane_read as a job: what the caller asks
typedef struct
{
    const CliDbPaneCfg *args;
} CliDbPaneReadJob;

static void cli_db_pane_read_job(void *context)
{
    const CliDbPaneReadJob *const job = context;
    cli_db_pane_read_run(job->args);
}

void cli_db_pane_read(const CliDbPaneCfg *args)
{
    CliDbPaneReadJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_read_job, &job);
}

static const char *cli_db_pane_title_run(const CliDbPaneCfg *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    if ((pane->chosen == CLI_DB_PANE_NONE) || (pane->labels == EMBED_NULL))
    {
        *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = PANE_NONE_CHOSEN, .cap = 256ULL});
        return PANE_NONE_CHOSEN;
    }
    *args->length_out = EMBED_CALL(cli_db_pane_internal.label_read, CliDbPaneCtx, .at = pane->chosen);
    return pane->label;
}

// One cli_db_pane_title as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    const char *out;
} CliDbPaneTitleJob;

static void cli_db_pane_title_job(void *context)
{
    CliDbPaneTitleJob *const job = context;
    job->out = cli_db_pane_title_run(job->args);
}

const char *cli_db_pane_title(const CliDbPaneCfg *args)
{
    CliDbPaneTitleJob job = {args, EMBED_NULL};
    cli_db_pane_jobs_run(cli_db_pane_title_job, &job);
    return job.out;
}

// whether the ask is for the pane
EMBED_INLINE int pane_asking(const DbPaneCtx *args)
{
    (void)args;
    return s_cli_db_pane_state.asking && EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = &s_cli_db_pane_state);
}

static unsigned int cli_db_pane_rows_run(const CliDbPaneCfg *args)
{
    (void)args;
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (EMBED_CALL(pane_asking, DbPaneCtx, .at = 0u))
    {
        return EMBED_CALL(cli_prompt_rows.rows, CliPromptRowsCfg, .at = 0u);
    }
    if (pane->form.open)
    {
        return pane->form.rows;
    }
    return pane->noted ? 1u : pane->displayed_count;
}

// One cli_db_pane_rows as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    unsigned int out;
} CliDbPaneRowsJob;

static void cli_db_pane_rows_job(void *context)
{
    CliDbPaneRowsJob *const job = context;
    job->out = cli_db_pane_rows_run(job->args);
}

unsigned int cli_db_pane_rows(const CliDbPaneCfg *args)
{
    CliDbPaneRowsJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_rows_job, &job);
    return job.out;
}

static int cli_db_pane_row_run(const CliDbPaneCfg *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneRow *const row = args->row;
    *row = (CliDbPaneRow){0};
    if (EMBED_CALL(pane_asking, DbPaneCtx, .at = 0u))
    {
        row->type = CLI_DB_PANE_ROW_PROMPT;
        return EMBED_CALL(cli_prompt_rows.row, CliPromptRowsCfg, .at = args->at, .row = &row->prompt);
    }
    if (pane->form.open)
    {
        return EMBED_CALL(cli_db_pane_internal.form_row, CliDbPaneCtx, .at = args->at, .row = row);
    }
    if (pane->noted)
    {
        if (args->at != 0u)
        {
            return 0;
        }
        row->type = CLI_DB_PANE_ROW_NOTE;
        row->text = pane->note;
        row->text_length = pane->note_length;
        row->failed = pane->note_failed;
        return 1;
    }
    if (args->at >= pane->displayed_count)
    {
        return 0;
    }
    // the node's place read out of the displayed cell, the node out of the nodes, and its texts into the row's own
    // bytes
    unsigned int place = 0u;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = pane->displayed,
                            .offset = (unsigned long long)args->at * EMBED_SIZEOF(place),
                            .dst = &place,
                            .bytes = EMBED_SIZEOF(place)});
    CliDbPaneNode node;
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = pane->node,
                            .offset = (unsigned long long)place * EMBED_SIZEOF(node),
                            .dst = &node,
                            .bytes = EMBED_SIZEOF(node)});
    row->type = CLI_DB_PANE_ROW_NODE;
    row->depth = node.depth;
    const int detailed = node.detail_length != 0ULL;
    const unsigned long long detail_at = detailed ? node.detail : node.type;
    const unsigned long long detail_length = detailed ? node.detail_length : node.type_length;
    row->text_length = (node.label_length < EMBED_SIZEOF(row->text_copied)) ? node.label_length
                                                                            : (EMBED_SIZEOF(row->text_copied) - 1ULL);
    row->detail_length =
        (detail_length < EMBED_SIZEOF(row->detail_copied)) ? detail_length : (EMBED_SIZEOF(row->detail_copied) - 1ULL);
    if (row->text_length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = pane->text, .offset = node.label, .dst = row->text_copied, .bytes = row->text_length});
    }
    if (row->detail_length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = pane->text, .offset = detail_at, .dst = row->detail_copied, .bytes = row->detail_length});
    }
    row->text_copied[row->text_length] = '\0';
    row->detail_copied[row->detail_length] = '\0';
    row->text = row->text_copied;
    row->detail = row->detail_copied;
    row->opens = !node.leaf && !node.failed;
    row->open = node.open;
    row->failed = node.failed;
    return 1;
}

// One cli_db_pane_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    int out;
} CliDbPaneRowJob;

static void cli_db_pane_row_job(void *context)
{
    CliDbPaneRowJob *const job = context;
    job->out = cli_db_pane_row_run(job->args);
}

int cli_db_pane_row(const CliDbPaneCfg *args)
{
    CliDbPaneRowJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_row_job, &job);
    return job.out;
}

// The run, a job of the jobs' ring. It runs the statement on the query link into the answer's cell. Then it pushes
// itself on the ring of the ended runs, which wakes the view's thread. The statement runs in cells of the pool. Thus
// the run holds a pass of the pool, and a close of the pool stops the statement first (pane_closed). Where the pool
// closed before the run began, the process ends, and the run does nothing
static void pane_run_work(void *context)
{
    CliDbPaneRunning *const run = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    run->ran = EMBED_CALL(cli_db_out_failure.run, CliDbOutFailureCfg, .open = run->open, .statement = run->statement,
                          .size = run->size, .answered = run->answered, .page = CLI_DB_PANE_PAGE, .out = &run->out,
                          .failure = &run->failure);
    pane_end_pushed(run);
    platform_pool_pass_left(&pass);
}

// The reading, a job of the jobs' ring as the run is. It opens the connection, or it reads the level from the schema
// link, or it stops what runs. It holds a pass of the pool, and a close of the pool stops the read of a level first
// (pane_closed)
static void pane_reading_work(void *context)
{
    CliDbPaneReading *const reading = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    if (reading->stops != CLI_DB_PANE_STOPS_NONE)
    {
        // a stop that finds nothing at work, as after the end of the statement, does nothing
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        const CliDbErrMsgCfg stop = {.open = reading->open, .err_msg = &err_msg};
        (void)((reading->stops == CLI_DB_PANE_STOPS_STATEMENT) ? cli_db_err_msg.stop(&stop)
                                                               : cli_db_err_msg.stop_read_state(&stop));
    }
    else if (reading->connects)
    {
        reading->open =
            EMBED_CALL(cli_db_root.connect, CliDbRootCfg, .root = reading->root, .config = &reading->config,
                       .password = reading->typed ? reading->password : EMBED_NULL, .failure = &reading->failure);
        mmgr_buf_zero(reading->password, EMBED_SIZEOF(reading->password));
    }
    else
    {
        const char *path[CLI_DB_PANE_PATH];
        for (unsigned int at = 0u; at < CLI_DB_PANE_PATH; at += 1u)
        {
            path[at] = reading->names[at];
        }
        reading->read =
            EMBED_CALL(cli_db_out_count.children, CliDbOutCountCfg, .open = reading->open, .path_pointer = path,
                       .count = reading->path_count, .out = &reading->answer.line, .failure = &reading->failure) &&
            mmgr_line_ok(&reading->answer.line);
    }
    pane_end_pushed(reading);
    platform_pool_pass_left(&pass);
}

// The hook that the close of the pool runs before it drains the passes. The hook stops the statement of a run that is
// out, which a statement that ended takes as nothing to stop. It stops the read of each level the same way. Thus the
// drain waits for the stop and not for the server's answer
static void pane_closed(void)
{
    const CliDbPaneRunning *const run = &s_cli_db_pane_state.run;
    char why[NAME_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (run->located && !run->paged && (run->open != EMBED_NULL))
    {
        (void)EMBED_CALL(cli_db_err_msg.stop, CliDbErrMsgCfg, .err_msg = &err_msg, .open = run->open);
    }
    for (unsigned int at = 0u; at < CLI_DB_PANE_READINGS; at += 1u)
    {
        const CliDbPaneReading *const reading = &s_cli_db_pane_state.reading[at];
        if (reading->located && !reading->connects && (reading->stops == CLI_DB_PANE_STOPS_NONE))
        {
            err_msg.at = 0ULL;
            (void)EMBED_CALL(cli_db_err_msg.stop_read_state, CliDbErrMsgCfg, .err_msg = &err_msg,
                             .open = reading->open);
        }
    }
}

// The job `work` with `record` given to a thread of the jobs' ring. Where the ring cannot start a thread, this call
// runs the job itself, as threads.c asks. The first job adds the hook that stops the jobs as the pool closes
static void pane_job_begun(Thread *thread, void (*work)(void *context), void *record)
{
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(pane_closed);
    }
    *thread = (Thread){work, record, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = thread))
    {
        work(record);
    }
}

// Whether a page of the grid still has the link of the statements of `open`, or the stop of a statement is out on it. A
// stop that comes late would stop the next statement
static int pane_link_taken(CliDbOpen *open)
{
    return EMBED_CALL(cli_db_grid.paging, CliDbGridCfg, .open = open) ||
           (pane_stopping(open, CLI_DB_PANE_STOPS_STATEMENT) != EMBED_NULL);
}

// the stop `stops` of what runs on `open` given to a reading, where the same stop is not out already
static void pane_stop_begun(CliDbOpen *open, unsigned int stops)
{
    CliDbPaneReading *const reading =
        ((open != EMBED_NULL) && (pane_stopping(open, stops) == EMBED_NULL)) ? pane_reading_free() : EMBED_NULL;
    if (reading == EMBED_NULL)
    {
        return;
    }
    reading->open = open;
    reading->stops = stops;
    reading->located = 1;
    pane_job_begun(&reading->thread, pane_reading_work, reading);
}

// the run begun on its open connection, with the grid empty under the name of the connection
static void pane_run_begun(void)
{
    CliDbPaneRunning *const run = &s_cli_db_pane_state.run;
    EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = run->name);
    // the step begins the run once the link of the statements is free
    run->paged = pane_link_taken(run->open);
    if (!run->paged)
    {
        pane_job_begun(&run->thread, pane_run_work, run);
    }
}

static int cli_db_pane_run_run(const CliDbPaneCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->run.located || (pane->chosen == CLI_DB_PANE_NONE))
    {
        return 0;
    }
    CliDbOpen *open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &open,
                                                                 .bytes = EMBED_SIZEOF(open)});
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                                                 .dst = &connection,
                                                                 .bytes = EMBED_SIZEOF(CliDbConnection)});
    CliDbPaneRunning *const run = &pane->run;
    // the statement and its answer are the run's thread's buffers. Thus they stay fixed outside the pool, where they
    // punch no hole in the persistent tier. One set serves the one run that exists at a time
    static char s_statement[CLI_DB_PANE_STATEMENT];
    static char s_answer[CLI_DB_PANE_ANSWER];
    if (args->size >= EMBED_SIZEOF(s_statement))
    {
        return 0;
    }
    run->statement = s_statement;
    run->answer = s_answer;
    memor.cpy(&(MemoriaCfg){.dst = run->statement, .src = args->statement, .bytes = args->size});
    run->statement[args->size] = '\0';
    run->size = args->size;
    run->answered = args->answered;
    run->open = open;
    run->connection = pane->chosen;
    run->out = (VerbaLinea){run->answer, CLI_DB_PANE_ANSWER, 0ULL};
    run->ran = 0;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = run->name, .src = connection.name, .cap = EMBED_SIZEOF(run->name)});
    // a statement for a connection that is not open waits for the reading that opens it
    run->waits = open == EMBED_NULL;
    if (run->waits)
    {
        run->located = EMBED_CALL(cli_db_pane_internal.connected, CliDbPaneCtx, .text = EMBED_NULL, .root = args->root);
        return run->located;
    }
    run->located = 1;
    pane_run_begun();
    return 1;
}

// One cli_db_pane_run as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    int out;
} CliDbPaneRunJob;

static void cli_db_pane_run_job(void *context)
{
    CliDbPaneRunJob *const job = context;
    job->out = cli_db_pane_run_run(job->args);
}

int cli_db_pane_run(const CliDbPaneCfg *args)
{
    CliDbPaneRunJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_run_job, &job);
    return job.out;
}

static int cli_db_pane_running_run(const CliDbPaneCfg *args)
{
    (void)args;
    return s_cli_db_pane_state.run.located && !s_cli_db_pane_state.run.waits;
}

// One cli_db_pane_running as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    int out;
} CliDbPaneRunningJob;

static void cli_db_pane_running_job(void *context)
{
    CliDbPaneRunningJob *const job = context;
    job->out = cli_db_pane_running_run(job->args);
}

int cli_db_pane_running(const CliDbPaneCfg *args)
{
    CliDbPaneRunningJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_running_job, &job);
    return job.out;
}

static void cli_db_pane_reading_job(void *context)
{
    int *const reading = context;
    for (unsigned int at = 0u; at < CLI_DB_PANE_READINGS; at += 1u)
    {
        *reading = *reading || s_cli_db_pane_state.reading[at].located;
    }
}

int cli_db_pane_reading(const CliDbPaneCfg *args)
{
    (void)args;
    int reading = 0;
    cli_db_pane_jobs_run(cli_db_pane_reading_job, &reading);
    return reading;
}

void cli_db_pane_waited(const CliDbPaneCfg *args)
{
    (void)args;
    if (EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .root = EMBED_NULL) && !s_cli_db_pane_state.run.paged)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_cli_db_pane_state.run.thread);
    }
    for (unsigned int at = 0u; at < CLI_DB_PANE_READINGS; at += 1u)
    {
        CliDbPaneReading *const reading = &s_cli_db_pane_state.reading[at];
        if (reading->located)
        {
            EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &reading->thread);
        }
    }
}

// the ask before a guarded statement answered: the statement it confirms run, Run It pressed, or let go
static void pane_confirmed(const CliPromptCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    pane->asking = 0;
    const char *const statement = pane->confirming;
    const unsigned long long size = pane->confirming_size;
    pane->confirming = EMBED_NULL;
    pane->confirming_size = 0ULL;
    if ((args->at == 0u) && (statement != EMBED_NULL))
    {
        (void)EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = statement, .size = size, .answered = 1,
                         .root = pane->root);
    }
}

// the run's answer, a confirm, read for the ask's sentence. That is the statement's first word, the connection, and the
// count of rows that it reaches, or that the connection matters. The code opens the ask with the statement
EMBED_INLINE void confirm_asked(const DbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneRunning *const run = &pane->run;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root = EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = args->text, .size = args->size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_db_pane_owner);
    const unsigned int confirm = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "confirm");
    const char *const reason = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                          .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                             .json_read = &json, .object = confirm, .name = "why"),
                                          .length_pointer = EMBED_NULL);
    const char *const count = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = confirm, .name = "count"),
                                         .length_pointer = EMBED_NULL);
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(run->connection),
                                                                 .dst = &connection,
                                                                 .bytes = EMBED_SIZEOF(CliDbConnection)});
    const char *const name = connection.name;
    char sentence[ERR_MSG_MAX_LEN];
    VerbaLinea line = {sentence, EMBED_SIZEOF(sentence), 0ULL};
    if ((reason != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "every row", .cap = 16ULL}))
    {
        // the first word of the statement, as the server reads it, in capitals
        const unsigned long long start =
            cellul.span(&(CatenaFinitaCfg){.src = run->statement, .cap = run->size, .other = TEXT_WHITE});
        const unsigned long long end =
            start + cellul.span_not(&(CatenaFinitaCfg){
                        .src = run->statement + start, .cap = run->size - start, .other = TEXT_WHITE});
        char word[NAME_MAX_LEN];
        VerbaLinea word_line = {word, EMBED_SIZEOF(word), 0ULL};
        for (unsigned long long at = start; at < end; at += 1ULL)
        {
            const char character = run->statement[at];
            // a lower-case character's capital is 32 below it in ASCII
            // Explicit cast reads the byte as its code point
            mmgr_line_ch(&word_line, (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)character}))
                                         ? (char)(character - 32)
                                         : character);
        }
        (void)mmgr_line_finish(&word_line);
        command_line_message_put(&(MessageCfg){
            .id = (count != EMBED_NULL) ? "db-pane.confirm-every-row" : "db-pane.confirm-every-row-unknown",
            .out = &line,
            .names = (const char *const[]){"statement", "connection", "count"},
            .values = (const char *const[]){word, name, (count != EMBED_NULL) ? count : ""},
            .count = 3u});
    }
    else
    {
        command_line_message_put(&(MessageCfg){.id = "db-pane.confirm-protected-write",
                                               .out = &line,
                                               .names = (const char *const[]){"connection"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
    }
    (void)mmgr_line_finish(&line);
    g_platform_guard->buf_release(json.node, g_db_pane_owner);
    // the statement that the ask confirms stays until the reader answers it, copied into a buffer of its own outside
    // the pool
    static char s_confirming[CLI_DB_PANE_STATEMENT];
    memor.cpy(&(MemoriaCfg){.dst = s_confirming, .src = run->statement, .bytes = run->size + 1ULL});
    pane->confirming = s_confirming;
    pane->confirming_size = run->size;
    run->statement = EMBED_NULL;
    // the ask copies the labels of its buttons. The texts of the catalog thus serve for this call alone
    const char *const choices[2] = {command_line_message(s_run_choices[0]), command_line_message(s_run_choices[1])};
    pane->asking = EMBED_CALL(cli_prompt.open, CliPromptCfg, .mode = CLI_PROMPT_CONFIRM, .sentence = sentence,
                              .statement = pane->confirming, .statement_size = pane->confirming_size,
                              .choices = choices, .count = 2u, .then = pane_confirmed, .context = pane);
}

static int cli_db_pane_step_run(const CliDbPaneCfg *args)
{
    (void)args;
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneRunning *const run = &pane->run;
    void *const ended = pane_end_taken();
    if ((ended != EMBED_NULL) && (ended != run))
    {
        pane_reading_ended(ended);
    }
    if (run->located && run->paged && !pane_link_taken(run->open))
    {
        run->paged = 0;
        pane_job_begun(&run->thread, pane_run_work, run);
    }
    if (ended == EMBED_NULL)
    {
        return 0;
    }
    if (ended != run)
    {
        return 1;
    }
    // the run pushed itself as its last act, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &run->thread);
    run->located = 0;
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(run->connection),
                                                                 .dst = &connection,
                                                                 .bytes = EMBED_SIZEOF(CliDbConnection)});
    const char *const name = connection.name;
    const int confirms =
        run->ran && cellul.starts(&(CatenaFinitaCfg){.src = run->answer, .cap = run->out.at, .other = "{\"confirm\""});
    if (confirms)
    {
        EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = EMBED_NULL);
        EMBED_CALL(confirm_asked, DbPaneCtx, .text = run->answer, .size = run->out.at);
    }
    else if (run->ran)
    {
        (void)EMBED_CALL(cli_db_grid.adopt, CliDbGridCfg, .answer = run->answer, .size = run->out.at, .open = run->open,
                         .title = name);
    }
    else
    {
        (void)EMBED_CALL(cli_db_grid.adopt, CliDbGridCfg, .answer = EMBED_NULL, .failure = &run->failure,
                         .open = run->open, .title = name);
    }
    // the transaction as the run left it, read on the view's thread now that the run's thread ended
    CliDbOpen *open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(run->connection),
                                                                 .dst = &open,
                                                                 .bytes = EMBED_SIZEOF(open)});
    if ((run->connection < pane->connections) && (open == run->open))
    {
        EMBED_CALL(transaction_written, DbPaneCtx, .at = run->connection, .open = run->open);
    }
    // the statement and the answer are the run's fixed buffers outside the pool: nothing to give back
    run->statement = EMBED_NULL;
    run->answer = EMBED_NULL;
    return 1;
}

// One cli_db_pane_step as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCfg *args;
    int out;
} CliDbPaneStepJob;

static void cli_db_pane_step_job(void *context)
{
    CliDbPaneStepJob *const job = context;
    job->out = cli_db_pane_step_run(job->args);
}

int cli_db_pane_step(const CliDbPaneCfg *args)
{
    CliDbPaneStepJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_step_job, &job);
    return job.out;
}

// The schema of the chosen connection as the pane's rows. The call reads a level from the connection's
// schema link as its node first opens. Its nodes go after those stored in a movable cell, taken anew at the size of
// both, and its texts the same way. Thus a node's children are together, and a node is a place among them. A failed
// level is one failed node.
//
// The rows on the screen are the places of the nodes under open nodes, in order. The call sets them out again in a
// movable cell as a node opens or closes. It reads every record and text out of its cell by copy where it uses it. The
// press on a row, the menus and the pane's commands are here too.

// the max bytes a level's answer may take; and the rows a first look at a table reads
#define TREE_LEVEL (1ULL << 20u)
#define TREE_FIRST_ROWS 200u

// the place of the node `at` in the nodes' cell, and of the row `at` in the displayed cell
#define TREE_NODE_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(CliDbPaneNode))
#define TREE_DISPLAYED_AT(at_) ((unsigned long long)(at_) * EMBED_SIZEOF(unsigned int))

// the text at `bytes` of the pane's texts copied into `text_out` of `capacity` bytes with its end, cut to the capacity
EMBED_INLINE void text_read(const DbPaneTreeCtx *args)
{
    const unsigned long long length = g_platform_guard->movable_buf_measure(
        &(CarcerMovableCfg){.cell = s_cli_db_pane_state.text, .offset = args->bytes});
    const unsigned long long copied = (length < args->capacity) ? length : (args->capacity - 1ULL);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = s_cli_db_pane_state.text, .offset = args->bytes, .dst = args->text_out, .bytes = copied});
    }
    args->text_out[copied] = '\0';
}

static void cli_db_pane_schema_released_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->node != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->node, g_db_pane_owner);
    }
    if (pane->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->text, g_db_pane_owner);
    }
    if (pane->displayed != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->displayed, g_db_pane_owner);
    }
    pane->node = EMBED_NULL;
    pane->nodes = 0u;
    pane->text = EMBED_NULL;
    pane->text_used = 0ULL;
    pane->displayed = EMBED_NULL;
    pane->displayed_count = 0u;
    pane->top_count = 0u;
    pane->tree += 1ULL;
    pane->top_read = 0;
    pane->menu_node = CLI_DB_PANE_NONE;
}

// One cli_db_pane_schema_released as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneSchemaReleasedJob;

static void cli_db_pane_schema_released_job(void *context)
{
    const CliDbPaneSchemaReleasedJob *const job = context;
    cli_db_pane_schema_released_run(job->args);
}

static void cli_db_pane_schema_released(const CliDbPaneCtx *args)
{
    CliDbPaneSchemaReleasedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_schema_released_job, &job);
}

static void cli_db_pane_tree_retained_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if ((pane->chosen == CLI_DB_PANE_NONE) || (pane->connections_cell == EMBED_NULL))
    {
        EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
        return;
    }
    // the chosen connection's retained tree read out of the connections cell, exchanged and written back
    CliDbPaneTree retained_tree;
    CliDbPaneTree *const retained = &retained_tree;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_RETAINED_AT(pane->chosen),
                                                                 .dst = retained,
                                                                 .bytes = EMBED_SIZEOF(CliDbPaneTree)});
    if (retained->node != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(retained->node, g_db_pane_owner);
    }
    if (retained->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(retained->text, g_db_pane_owner);
    }
    if (retained->displayed != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(retained->displayed, g_db_pane_owner);
    }
    retained->node = pane->node;
    retained->nodes = pane->nodes;
    retained->text = pane->text;
    retained->text_used = pane->text_used;
    retained->displayed = pane->displayed;
    retained->displayed_count = pane->displayed_count;
    retained->top_count = pane->top_count;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_RETAINED_AT(pane->chosen),
                                                                  .src = retained,
                                                                  .bytes = EMBED_SIZEOF(CliDbPaneTree)});
    pane->node = EMBED_NULL;
    pane->nodes = 0u;
    pane->text = EMBED_NULL;
    pane->text_used = 0ULL;
    pane->displayed = EMBED_NULL;
    pane->displayed_count = 0u;
    pane->top_count = 0u;
    pane->tree += 1ULL;
    pane->top_read = 0;
    pane->menu_node = CLI_DB_PANE_NONE;
}

// One cli_db_pane_tree_retained as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneTreeRetainedJob;

static void cli_db_pane_tree_retained_job(void *context)
{
    const CliDbPaneTreeRetainedJob *const job = context;
    cli_db_pane_tree_retained_run(job->args);
}

static void cli_db_pane_tree_retained(const CliDbPaneCtx *args)
{
    CliDbPaneTreeRetainedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_tree_retained_job, &job);
}

static int cli_db_pane_tree_restored_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if ((pane->connections_cell == EMBED_NULL) || (args->at >= pane->connections))
    {
        return 0;
    }
    // the connection's retained tree read out of the connections cell, taken as the pane's and written back empty
    CliDbPaneTree retained_tree;
    CliDbPaneTree *const retained = &retained_tree;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_RETAINED_AT(args->at),
                                                                 .dst = retained,
                                                                 .bytes = EMBED_SIZEOF(CliDbPaneTree)});
    if (retained->node == EMBED_NULL)
    {
        return 0;
    }
    EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
    pane->node = retained->node;
    pane->nodes = retained->nodes;
    pane->text = retained->text;
    pane->text_used = retained->text_used;
    pane->displayed = retained->displayed;
    pane->displayed_count = retained->displayed_count;
    pane->top_count = retained->top_count;
    pane->top_read = 1;
    memor.set(&(MemoriaCfg){.dst = retained, .val = 0, .bytes = EMBED_SIZEOF(*retained)});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_RETAINED_AT(args->at),
                                                                  .src = retained,
                                                                  .bytes = EMBED_SIZEOF(CliDbPaneTree)});
    return 1;
}

// One cli_db_pane_tree_restored as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    int out;
} CliDbPaneTreeRestoredJob;

static void cli_db_pane_tree_restored_job(void *context)
{
    CliDbPaneTreeRestoredJob *const job = context;
    job->out = cli_db_pane_tree_restored_run(job->args);
}

static int cli_db_pane_tree_restored(const CliDbPaneCtx *args)
{
    CliDbPaneTreeRestoredJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_tree_restored_job, &job);
    return job.out;
}

// `bytes` bytes of `name` put after the pane's texts in the cell positioned for them with an end: its place
EMBED_INLINE unsigned long long bytes_put(const DbPaneTreeCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    const unsigned long long at = pane->text_used;
    const char end = '\0';
    if (args->bytes != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = pane->text, .offset = at, .src = args->name, .bytes = args->bytes});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = pane->text, .offset = at + args->bytes, .src = &end, .bytes = 1ULL});
    pane->text_used += args->bytes + 1ULL;
    return at;
}

// a text put after the pane's texts in the cell positioned for them: its place
EMBED_INLINE unsigned long long text_put(const CliDbPaneCtx *args)
{
    return EMBED_CALL(bytes_put, DbPaneTreeCtx, .name = args->text,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}));
}

// the string member `name` of the object `node` put after the pane's texts: its place
EMBED_INLINE unsigned long long member_put(const DbPaneTreeCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    return EMBED_CALL(bytes_put, DbPaneTreeCtx, .name = (text != EMBED_NULL) ? text : "",
                      .bytes = (text != EMBED_NULL) ? length : 0ULL);
}

// the nodes and the texts grown by `at` nodes and `bytes` bytes, in movable cells taken anew. 1, or 0 where the cells
// cannot meet them, with both as they were
EMBED_INLINE int store_grown(const DbPaneTreeCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    const unsigned long long node_bytes = TREE_NODE_AT(pane->nodes + args->at);
    // the call passes the cells it copies from as the name, and the bytes it copies as the place
    const CarcerMovableEntry *const node =
        EMBED_CALL(db_pane_cell_grown, DbPaneTreeCtx, .bytes = node_bytes, .name = (const char *)pane->node,
                   .at = (unsigned int)TREE_NODE_AT(pane->nodes));
    const CarcerMovableEntry *const text =
        (node != EMBED_NULL)
            ? EMBED_CALL(db_pane_cell_grown, DbPaneTreeCtx, .bytes = pane->text_used + args->bytes + 1ULL,
                         .name = (const char *)pane->text, .at = (unsigned int)pane->text_used)
            : EMBED_NULL;
    if (text == EMBED_NULL)
    {
        if (node != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(node, g_db_pane_owner);
        }
        return 0;
    }
    if (pane->node != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->node, g_db_pane_owner);
    }
    if (pane->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->text, g_db_pane_owner);
    }
    pane->node = node;
    pane->text = text;
    return 1;
}

static int cli_db_pane_level_read_run(const CliDbPaneCtx *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->chosen == CLI_DB_PANE_NONE)
    {
        return 0;
    }
    CliDbOpen *open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &open,
                                                                 .bytes = EMBED_SIZEOF(open)});
    // one reading at a time has the schema link of a connection
    CliDbPaneReading *const reading =
        ((open != EMBED_NULL) && (pane_level_reading(open) == EMBED_NULL)) ? pane_reading_free() : EMBED_NULL;
    if (reading == EMBED_NULL)
    {
        return 0;
    }
    reading->open = open;
    reading->parent = args->at;
    reading->tree = pane->tree;
    // the path of the node under which the level is, its names read out of the texts
    if (args->at != CLI_DB_PANE_NONE)
    {
        CliDbPaneNode above = {0};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                     .offset = TREE_NODE_AT(args->at),
                                                                     .dst = &above,
                                                                     .bytes = EMBED_SIZEOF(CliDbPaneNode)});
        for (unsigned int at = 0u; at < above.path_count; at += 1u)
        {
            EMBED_CALL(text_read, DbPaneTreeCtx, .bytes = above.path[at], .text_out = reading->names[at],
                       .capacity = EMBED_SIZEOF(reading->names[at]));
        }
        reading->path_count = above.path_count;
    }
    platform_text_begun(&reading->answer, TREE_LEVEL, platform_place_g_db_pane_owner, PLATFORM_TIER_MOVABLE);
    reading->located = 1;
    pane_job_begun(&reading->thread, pane_reading_work, reading);
    return 1;
}

// The level that `reading` read put after the nodes, under its parent, a failure as one failed node. The parent closes
// where the cells have no room for it
static void level_stored(CliDbPaneReading *reading)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    const unsigned int parent = reading->parent;
    CliDbPaneNode above = {0};
    if (parent != CLI_DB_PANE_NONE)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                     .offset = TREE_NODE_AT(parent),
                                                                     .dst = &above,
                                                                     .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    }
    const char *const answer = reading->read ? platform_text_bytes(&reading->answer) : EMBED_NULL;
    const int read = answer != EMBED_NULL;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const unsigned int root =
        read ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                          .text = answer, .size = platform_text_size(&reading->answer), .nodes_more = 0u,
                          .text_more = 0ULL, .err_msg = &err_msg, .owner = g_db_pane_owner)
             : JSON_NONE;
    const unsigned int count = (root != JSON_NONE) ? json.node[root].count : 1u;
    // the bytes the level's texts take: each node's label, type, detail and path names with their ends, or the
    // failure's first line
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; (root != JSON_NONE) && (at < count); at += 1u)
    {
        const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                             .array = root, .index = at);
        bytes += EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "label") +
                 EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "type") +
                 EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "detail") + 3ULL;
        const unsigned int path_names = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                   .object = item, .name = "path");
        for (unsigned int name = 0u; (path_names != JSON_NONE) && (name < json.node[path_names].count); name += 1u)
        {
            unsigned long long length = 0ULL;
            (void)EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                             .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                .json_read = &json, .array = path_names, .index = name),
                             .length_pointer = &length);
            bytes += length + 1ULL;
        }
    }
    char first_line[CLI_DB_FIELD];
    VerbaLinea failed_line = {first_line, EMBED_SIZEOF(first_line), 0ULL};
    if (root == JSON_NONE)
    {
        const char *const message = read ? why : reading->failure.message;
        const unsigned long long whole =
            cellul.len(&(CatenaFinitaCfg){.src = message, .cap = EMBED_SIZEOF(first_line) - 1ULL});
        const char *const newline = memor.chr(&(MemoriaCfg){.src = message, .val = '\n', .bytes = whole});
        const unsigned long long length = (newline != EMBED_NULL) ? (unsigned long long)(newline - message) : whole;
        (void)mmgr_line_put_n(&failed_line, message, length);
        (void)mmgr_line_finish(&failed_line);
        bytes = failed_line.at + 2ULL;
    }
    const int stored = EMBED_CALL(store_grown, DbPaneTreeCtx, .at = count, .bytes = bytes);
    const unsigned int first = pane->nodes;
    const unsigned int depth = (parent != CLI_DB_PANE_NONE) ? above.depth + 1u : 0u;
    for (unsigned int at = 0u; stored && (at < count); at += 1u)
    {
        CliDbPaneNode node = {0};
        node.parent = parent;
        node.depth = depth;
        node.first = CLI_DB_PANE_NONE;
        if (root == JSON_NONE)
        {
            node.label = EMBED_CALL(text_put, CliDbPaneCtx, .text = first_line);
            node.label_length = failed_line.at;
            node.type = EMBED_CALL(text_put, CliDbPaneCtx, .text = "");
            node.detail = node.type;
            node.leaf = 1u;
            node.failed = 1u;
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                          .offset = TREE_NODE_AT(first + at),
                                                                          .src = &node,
                                                                          .bytes = EMBED_SIZEOF(CliDbPaneNode)});
            continue;
        }
        const unsigned int item = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                             .array = root, .index = at);
        node.label_length =
            EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "label");
        node.label = EMBED_CALL(member_put, DbPaneTreeCtx, .json = &json, .node = item, .name = "label");
        node.type_length =
            EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "type");
        node.type = EMBED_CALL(member_put, DbPaneTreeCtx, .json = &json, .node = item, .name = "type");
        node.detail_length =
            EMBED_CALL(db_pane_member_length, DbPaneTreeCtx, .json = &json, .node = item, .name = "detail");
        node.detail = EMBED_CALL(member_put, DbPaneTreeCtx, .json = &json, .node = item, .name = "detail");
        node.leaf = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                               .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                  .object = item, .name = "leaf"),
                               .type = CFG_JSON_TRUE)
                        ? 1u
                        : 0u;
        const unsigned int path_names = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                                   .object = item, .name = "path");
        for (unsigned int name = 0u;
             (path_names != JSON_NONE) && (name < json.node[path_names].count) && (name < CLI_DB_PANE_PATH); name += 1u)
        {
            const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                .json_read = &json, .array = path_names, .index = name);
            unsigned long long length = 0ULL;
            const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                                .json_read = &json, .node = one, .length_pointer = &length);
            node.path[name] = EMBED_CALL(bytes_put, DbPaneTreeCtx, .name = (text != EMBED_NULL) ? text : "",
                                         .bytes = (text != EMBED_NULL) ? length : 0ULL);
            node.path_count = name + 1u;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                      .offset = TREE_NODE_AT(first + at),
                                                                      .src = &node,
                                                                      .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    }
    g_platform_guard->buf_release(json.node, g_db_pane_owner);
    pane->nodes = stored ? (first + count) : first;
    if (parent == CLI_DB_PANE_NONE)
    {
        pane->top_count = stored ? count : 0u;
        pane->top_read = 1;
    }
    else
    {
        above.first = stored ? first : above.first;
        above.children = stored ? count : above.children;
        above.read = stored ? 1u : 0u;
        above.open = stored ? above.open : 0u;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                      .offset = TREE_NODE_AT(parent),
                                                                      .src = &above,
                                                                      .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    }
}

// The next level that the tree on show waits for, given to a reading. That is the top, or the level of an open node
// that the pane did not read
static void pane_levels_next(void)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (!pane->top_read)
    {
        (void)EMBED_CALL(cli_db_pane_internal.level_read, CliDbPaneCtx, .at = CLI_DB_PANE_NONE);
        return;
    }
    for (unsigned int at = 0u; at < pane->nodes; at += 1u)
    {
        CliDbPaneNode node;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = pane->node, .offset = TREE_NODE_AT(at), .dst = &node, .bytes = EMBED_SIZEOF(CliDbPaneNode)});
        if (node.open && !node.read)
        {
            (void)EMBED_CALL(cli_db_pane_internal.level_read, CliDbPaneCtx, .at = at);
            return;
        }
    }
}

// One cli_db_pane_level_read as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    int out;
} CliDbPaneLevelReadJob;

static void cli_db_pane_level_read_job(void *context)
{
    CliDbPaneLevelReadJob *const job = context;
    job->out = cli_db_pane_level_read_run(job->args);
}

static int cli_db_pane_level_read(const CliDbPaneCtx *args)
{
    CliDbPaneLevelReadJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_level_read_job, &job);
    return job.out;
}

static void cli_db_pane_displayed_positioned_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    // two walks of the open nodes in order. The first counts the rows, and the second sets them out in a movable cell
    // with their size. A node's rows follow it, with its next sibling after them. Each walk's stack is the path to the
    // node it is on
    const CarcerMovableEntry *displayed = EMBED_NULL;
    unsigned int count = 0u;
    for (unsigned int walk = 0u; walk < 2u; walk += 1u)
    {
        unsigned int stack[CLI_DB_PANE_PATH + 2u];
        unsigned int ends[CLI_DB_PANE_PATH + 2u];
        unsigned int depth = 0u;
        unsigned int at = 0u;
        unsigned int end = pane->top_count;
        unsigned int put = 0u;
        while ((pane->node != EMBED_NULL) && ((at < end) || (depth != 0u)))
        {
            if (at >= end)
            {
                depth -= 1u;
                at = stack[depth];
                end = ends[depth];
                continue;
            }
            CliDbPaneNode node;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                         .offset = TREE_NODE_AT(at),
                                                                         .dst = &node,
                                                                         .bytes = EMBED_SIZEOF(CliDbPaneNode)});
            if (displayed != EMBED_NULL)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = displayed, .offset = TREE_DISPLAYED_AT(put), .src = &at, .bytes = EMBED_SIZEOF(at)});
            }
            put += 1u;
            if (node.open && node.read && (node.children != 0u) && (depth < CLI_DB_PANE_PATH + 2u))
            {
                stack[depth] = at + 1u;
                ends[depth] = end;
                depth += 1u;
                at = node.first;
                end = node.first + node.children;
                continue;
            }
            at += 1u;
        }
        count = put;
        if ((walk == 0u) && (count != 0u))
        {
            displayed = g_platform_guard->movable_buf_alloc(TREE_DISPLAYED_AT(count), g_db_pane_owner);
            if (displayed == EMBED_NULL)
            {
                count = 0u;
                break;
            }
        }
        if (displayed == EMBED_NULL)
        {
            break;
        }
    }
    if (pane->displayed != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->displayed, g_db_pane_owner);
    }
    pane->displayed = displayed;
    pane->displayed_count = (displayed != EMBED_NULL) ? count : 0u;
}

// One cli_db_pane_displayed_positioned as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneDisplayedPositionedJob;

static void cli_db_pane_displayed_positioned_job(void *context)
{
    const CliDbPaneDisplayedPositionedJob *const job = context;
    cli_db_pane_displayed_positioned_run(job->args);
}

static void cli_db_pane_displayed_positioned(const CliDbPaneCtx *args)
{
    CliDbPaneDisplayedPositionedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_displayed_positioned_job, &job);
}

// the next connection, or the first, chosen. The tree of the one chosen until now stays. The newly chosen one shows
// with its tree as it was. Where the pane keeps none and it is open, the call reads its schema afresh
EMBED_INLINE void chosen_set(const DbPaneTreeCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (args->at >= pane->connections)
    {
        return;
    }
    if (pane->chosen != args->at)
    {
        EMBED_CALL(cli_db_pane_internal.tree_retained, CliDbPaneCtx, .at = 0u);
    }
    pane->chosen = args->at;
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(args->at),
                                                                 .dst = &connection,
                                                                 .bytes = EMBED_SIZEOF(CliDbConnection)});
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = pane->chosen_name, .src = connection.name, .cap = NAME_MAX_LEN});
    EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = EMBED_NULL);
    const int restored = EMBED_CALL(cli_db_pane_internal.tree_restored, CliDbPaneCtx, .at = args->at);
    if (!restored)
    {
        EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
    }
    CliDbOpen *opened = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(args->at),
                                                                 .dst = &opened,
                                                                 .bytes = EMBED_SIZEOF(opened)});
    const int open = opened != EMBED_NULL;
    if (open)
    {
        EMBED_CALL(cli_db_pane_internal.displayed_positioned, CliDbPaneCtx, .at = 0u);
        pane_levels_next();
    }
}

static int cli_db_pane_press_run(const CliDbPaneTreeCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->asking && EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = pane))
    {
        CliPromptRow row;
        if (!EMBED_CALL(cli_prompt_rows.row, CliPromptRowsCfg, .at = args->at, .row = &row))
        {
            return 0;
        }
        if (row.type == CLI_PROMPT_ROW_BUTTONS)
        {
            (void)EMBED_CALL(cli_prompt.answer, CliPromptCfg, .at = args->choice);
            return 0;
        }
        return row.type == CLI_PROMPT_ROW_FIELD;
    }
    if (pane->form.open)
    {
        return EMBED_CALL(cli_db_pane_internal.form_press, CliDbPaneCtx, .at = args->at, .choice = args->choice,
                          .root = args->root);
    }
    if (pane->noted || (args->at >= pane->displayed_count))
    {
        return 0;
    }
    unsigned int place = CLI_DB_PANE_NONE;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.displayed,
                                                                 .offset = TREE_DISPLAYED_AT(args->at),
                                                                 .dst = &place,
                                                                 .bytes = EMBED_SIZEOF(place)});
    CliDbPaneNode node;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                 .offset = TREE_NODE_AT(place),
                                                                 .dst = &node,
                                                                 .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    if (node.leaf || node.failed)
    {
        return 0;
    }
    node.open = node.open ? 0u : 1u;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                  .offset = TREE_NODE_AT(place),
                                                                  .src = &node,
                                                                  .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    if (node.open && !node.read)
    {
        (void)EMBED_CALL(cli_db_pane_internal.level_read, CliDbPaneCtx, .at = place);
    }
    EMBED_CALL(cli_db_pane_internal.displayed_positioned, CliDbPaneCtx, .at = 0u);
    return 0;
}

// One cli_db_pane_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneTreeCfg *args;
    int out;
} CliDbPanePressJob;

static void cli_db_pane_press_job(void *context)
{
    CliDbPanePressJob *const job = context;
    job->out = cli_db_pane_press_run(job->args);
}

int cli_db_pane_press(const CliDbPaneTreeCfg *args)
{
    CliDbPanePressJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_press_job, &job);
    return job.out;
}

// whether the node `at` is a table, a view, a materialized view or a foreign table under a schema, whose first rows the
// call can read
EMBED_INLINE int node_readable(const DbPaneTreeCtx *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneNode node;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                 .offset = TREE_NODE_AT(args->at),
                                                                 .dst = &node,
                                                                 .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    static const char *const s_types[4] = {"table", "view", "materialized view", "foreign table"};
    int readable = 0;
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = s_types[at], .cap = 32ULL});
        readable = readable ||
                   ((node.type_length == length) &&
                    (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                         .cell = pane->text, .offset = node.type, .src = s_types[at], .bytes = length + 1ULL}) == 0));
    }
    return readable && (node.path_count == CLI_DB_PANE_PATH);
}

static int cli_db_pane_menu_run(const CliDbPaneTreeCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (args->at == CLI_DB_PANE_NONE)
    {
        if (pane->connections == 0u)
        {
            return 0;
        }
        // the connections to choose among, each running db-choose with its name, which is in the list while the
        // menu is open
        menus_own_begin();
        CliDbConnection connection;
        for (unsigned int at = 0u; (at < pane->connections) && (at < MENU_OWN_ROWS); at += 1u)
        {
            // the menu copies the label and the name. The pane's label and this copy thus serve each row in turn
            (void)EMBED_CALL(cli_db_pane_internal.label_read, CliDbPaneCtx, .at = at);
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                         .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                         .dst = &connection,
                                                                         .bytes = EMBED_SIZEOF(CliDbConnection)});
            menus_own_row(&(MenusCfg){
                .item = &(CommandLineItem){pane->label, "db-choose", "", connection.name, "", "", 0, 0, 0, 0, 0u}});
        }
        return 1;
    }
    if (pane->asking || pane->form.open || pane->noted || (args->at >= pane->displayed_count))
    {
        return 0;
    }
    unsigned int place = CLI_DB_PANE_NONE;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.displayed,
                                                                 .offset = TREE_DISPLAYED_AT(args->at),
                                                                 .dst = &place,
                                                                 .bytes = EMBED_SIZEOF(place)});
    CliDbPaneNode node;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                 .offset = TREE_NODE_AT(place),
                                                                 .dst = &node,
                                                                 .bytes = EMBED_SIZEOF(CliDbPaneNode)});
    if (node.failed)
    {
        return 0;
    }
    pane->menu_node = place;
    // the menu copies the row. The label in the bytes of this call thus serves it
    char label[CLI_DB_FIELD];
    EMBED_CALL(text_read, DbPaneTreeCtx, .bytes = node.label, .text_out = label, .capacity = EMBED_SIZEOF(label));
    menus_own_begin();
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.services.db-copy-name"),
                                                         "db-copy-name", "", label, "", "", 0, 0, 0, 0, 0u}});
    if (EMBED_CALL(node_readable, DbPaneTreeCtx, .at = place))
    {
        menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.services.db-first-rows"),
                                                             "db-first-rows", "", "", "", "", 0, 0, 0, 0, 0u}});
    }
    menus_own_line();
    menus_own_row(&(MenusCfg){.item = &(CommandLineItem){command_line_message("menu.services.db-read-again"),
                                                         "db-read-again", "", "", "", "", 0, 0, 0, 0, 0u}});
    return 1;
}

// One cli_db_pane_menu as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneTreeCfg *args;
    int out;
} CliDbPaneMenuJob;

static void cli_db_pane_menu_job(void *context)
{
    CliDbPaneMenuJob *const job = context;
    job->out = cli_db_pane_menu_run(job->args);
}

int cli_db_pane_menu(const CliDbPaneTreeCfg *args)
{
    CliDbPaneMenuJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_menu_job, &job);
    return job.out;
}

// the first rows of the table `table` under the schema `name` positioned as a statement and run on the chosen
// connection
EMBED_INLINE int first_rows_run(const DbPaneTreeCtx *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->chosen == CLI_DB_PANE_NONE)
    {
        return 0;
    }
    const char *const schema = args->name;
    const char *const table = args->table;
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                                                 .dst = &connection,
                                                                 .bytes = EMBED_SIZEOF(CliDbConnection)});
    const unsigned int dialect = EMBED_CALL(cli_sql.dialect, CliSqlCfg, .name = connection.type);
    char statement[3u * NAME_MAX_LEN];
    VerbaLinea line = {statement, EMBED_SIZEOF(statement), 0ULL};
    (void)mmgr_line_put(&line, "SELECT * FROM ");
    EMBED_CALL(cli_db_out_name_internal.quoted_name, CliDbOutNameCtx, .out = &line, .name = schema, .dialect = dialect);
    mmgr_line_ch(&line, '.');
    EMBED_CALL(cli_db_out_name_internal.quoted_name, CliDbOutNameCtx, .out = &line, .name = table, .dialect = dialect);
    (void)mmgr_line_put(&line, " LIMIT ");
    mmgr_line_decimal(&line, TREE_FIRST_ROWS, 1u);
    const unsigned long long length = mmgr_line_finish(&line);
    return EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = statement, .size = length, .answered = 0,
                      .root = pane->root);
}

static int cli_db_pane_command_run(const CliDbPaneTreeCfg *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    const char *const first_word = (args->count != 0u) ? args->words[0] : EMBED_NULL;
    // an action of the head by its command. db-choose with no word chooses the next connection
    const unsigned int action = EMBED_CALL(cli_db_pane_head.action_named, CliDbPaneHeadCfg, .name = args->name);
    if ((action != 0u) && ((action != CLI_DB_PANE_PICK) || (first_word == EMBED_NULL)))
    {
        EMBED_CALL(cli_db_pane_head.action, CliDbPaneHeadCfg, .which = action, .root = args->root);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "db-choose", .cap = 32ULL}))
    {
        CliDbConnection connection;
        for (unsigned int at = 0u; (first_word != EMBED_NULL) && (at < pane->connections); at += 1u)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                         .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                         .dst = &connection,
                                                                         .bytes = EMBED_SIZEOF(CliDbConnection)});
            if (cellul.eq(&(CatenaFinitaCfg){.src = connection.name, .other = first_word, .cap = NAME_MAX_LEN}))
            {
                EMBED_CALL(chosen_set, DbPaneTreeCtx, .at = at);
            }
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "db-copy-name", .cap = 32ULL}))
    {
        if (first_word != EMBED_NULL)
        {
            (void)EMBED_CALL(size_text_internal.clipboard_text_write, SizeTextCtx, .text = first_word,
                             .size = cellul.len(&(CatenaFinitaCfg){.src = first_word, .cap = POOL_BYTES}));
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "db-first-rows", .cap = 32ULL}))
    {
        // the schema and the table that the words carry, else the node that the menu is for
        if (args->count >= 2u)
        {
            (void)EMBED_CALL(first_rows_run, DbPaneTreeCtx, .name = args->words[0], .table = args->words[1]);
        }
        else if ((pane->menu_node < pane->nodes) && EMBED_CALL(node_readable, DbPaneTreeCtx, .at = pane->menu_node))
        {
            CliDbPaneNode node;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.node,
                                                                         .offset = TREE_NODE_AT(pane->menu_node),
                                                                         .dst = &node,
                                                                         .bytes = EMBED_SIZEOF(CliDbPaneNode)});
            char schema[CLI_DB_FIELD];
            char table[CLI_DB_FIELD];
            EMBED_CALL(text_read, DbPaneTreeCtx, .bytes = node.path[0], .text_out = schema,
                       .capacity = EMBED_SIZEOF(schema));
            EMBED_CALL(text_read, DbPaneTreeCtx, .bytes = node.path[CLI_DB_PANE_PATH - 1u], .text_out = table,
                       .capacity = EMBED_SIZEOF(table));
            (void)EMBED_CALL(first_rows_run, DbPaneTreeCtx, .name = schema, .table = table);
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "db-read-again", .cap = 32ULL}))
    {
        if (pane->chosen != CLI_DB_PANE_NONE)
        {
            EMBED_CALL(chosen_set, DbPaneTreeCtx, .at = pane->chosen);
        }
        return 1;
    }
    return 0;
}

// One cli_db_pane_command as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneTreeCfg *args;
    int out;
} CliDbPaneCommandJob;

static void cli_db_pane_command_job(void *context)
{
    CliDbPaneCommandJob *const job = context;
    job->out = cli_db_pane_command_run(job->args);
}

int cli_db_pane_command(const CliDbPaneTreeCfg *args)
{
    CliDbPaneCommandJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_command_job, &job);
    return job.out;
}

// The Database pane's head, the connection that it works on, and the bar of tools. Each tool's label and
// whether it can act come from the pane's state. Then what each does: a connection opened, its password asked for where
// its server refuses the one it has, or closed. Also the form opened, the schema read again, and a run stopped. Last,
// the transaction committed or rolled back through a run

// the sentence the ask for a password is under, and the label of Connect, its button. Then the label of Connect while
// the connection is open
#define ACT_PASSWORD command_line_message("db-pane-act.password-refused")
#define ACT_CONNECT "db-pane-act.tool-connect"
#define ACT_DISCONNECT "db-pane-act.tool-disconnect"

// the message IDs of the tools' labels from the bar's first tool, Connect's while the connection is not open
static const char *const s_tool_label[CLI_DB_PANE_LAST_TOOL - CLI_DB_PANE_FIRST_TOOL + 1u] = {
    ACT_CONNECT,
    "db-pane-act.tool-new",
    "db-pane-act.tool-edit",
    "db-pane-act.tool-read-again",
    "db-pane-act.tool-stop-reading",
    "db-pane-act.tool-stop",
    "db-pane-act.tool-commit",
    "db-pane-act.tool-roll-back"};

// the connection `at`'s open one set to `open`, EMBED_NULL for none. Its transaction's state is as the open one has it,
// empty for none. The call writes each into the connections cell
EMBED_INLINE void open_written(const DbPaneActCtx *args)
{
    CliDbOpen *const open = args->open;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_OPEN_AT(args->at),
                                                                  .src = &open,
                                                                  .bytes = EMBED_SIZEOF(open)});
    char transaction[CLI_DB_PANE_TRANSACTION] = {0};
    if (open != EMBED_NULL)
    {
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = transaction,
                               .src = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = open),
                               .cap = CLI_DB_PANE_TRANSACTION});
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_TRANSACTION_AT(args->at),
                                                                  .src = transaction,
                                                                  .bytes = EMBED_SIZEOF(transaction)});
}

unsigned int cli_db_pane_head_rows(const CliDbPaneHeadCfg *args)
{
    CliDbPaneHeadRowsJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_head_rows_job, &job);
    return job.out;
}

// whether the chosen connection is open
EMBED_INLINE int chosen_open(const DbPaneActCtx *args)
{
    (void)args;
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbOpen *open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &open,
                                                                 .bytes = EMBED_SIZEOF(open)});
    return (pane->chosen != CLI_DB_PANE_NONE) && (open != EMBED_NULL);
}

static const char *cli_db_pane_head_tool_run(const CliDbPaneHeadCfg *args)
{
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    const int open = EMBED_CALL(chosen_open, DbPaneActCtx, .text = EMBED_NULL);
    const int running = pane->run.located;
    CliDbOpen *chosen = EMBED_NULL;
    if (open)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                     .dst = &chosen,
                                                                     .bytes = EMBED_SIZEOF(chosen)});
    }
    // the chosen connection's transaction state read out of the connections cell
    char transaction[CLI_DB_PANE_TRANSACTION] = {0};
    if (open)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_TRANSACTION_AT(pane->chosen),
                                                                     .dst = transaction,
                                                                     .bytes = EMBED_SIZEOF(transaction)});
        transaction[EMBED_SIZEOF(transaction) - 1u] = '\0';
    }
    const int in_transaction = cellul.eq(&(CatenaFinitaCfg){.src = transaction, .other = "open", .cap = 16ULL}) ||
                               cellul.eq(&(CatenaFinitaCfg){.src = transaction, .other = "failed", .cap = 16ULL});
    if (args->which == CLI_DB_PANE_PICK)
    {
        *args->enabled_out = pane->connections != 0u;
        return EMBED_CALL(cli_db_pane.title, CliDbPaneCfg, .length_out = args->length_out);
    }
    if ((args->which < CLI_DB_PANE_FIRST_TOOL) || (args->which > CLI_DB_PANE_LAST_TOOL))
    {
        *args->enabled_out = 0;
        *args->length_out = 0ULL;
        return "";
    }
    const char *const label = command_line_message(((args->which == CLI_DB_PANE_CONNECT) && open)
                                                       ? ACT_DISCONNECT
                                                       : s_tool_label[args->which - CLI_DB_PANE_FIRST_TOOL]);
    switch (args->which)
    {
    case CLI_DB_PANE_CONNECT:
        *args->enabled_out =
            (pane->chosen != CLI_DB_PANE_NONE) && !running && (pane_connecting(pane->chosen_name) == EMBED_NULL);
        break;
    case CLI_DB_PANE_EDIT:
        *args->enabled_out = (pane->chosen != CLI_DB_PANE_NONE) && !pane->form.open;
        break;
    case CLI_DB_PANE_NEW:
        *args->enabled_out = !pane->form.open;
        break;
    case CLI_DB_PANE_STOP_READING:
        *args->enabled_out = pane_level_reading(chosen) != EMBED_NULL;
        break;
    case CLI_DB_PANE_STOP:
        *args->enabled_out = running;
        break;
    case CLI_DB_PANE_COMMIT:
    case CLI_DB_PANE_ROLLBACK:
        *args->enabled_out = open && in_transaction && !running;
        break;
    default:
        *args->enabled_out = 1;
        break;
    }
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 32ULL});
    return label;
}

// One cli_db_pane_head_tool as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneHeadCfg *args;
    const char *out;
} CliDbPaneHeadToolJob;

static void cli_db_pane_head_tool_job(void *context)
{
    CliDbPaneHeadToolJob *const job = context;
    job->out = cli_db_pane_head_tool_run(job->args);
}

const char *cli_db_pane_head_tool(const CliDbPaneHeadCfg *args)
{
    CliDbPaneHeadToolJob job = {args, EMBED_NULL};
    cli_db_pane_jobs_run(cli_db_pane_head_tool_job, &job);
    return job.out;
}

// the ask for the password answered: the connection opened again with the password typed
static void password_answered(const CliPromptCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    pane->asking = 0;
    if (args->at != 0u)
    {
        return;
    }
    // the password typed, with its end, in a cell of this answer alone, wiped before the call gives it back
    char *const password = g_platform_guard->temporary_buf_alloc(args->size + 1ULL, g_db_pane_owner);
    if (password == EMBED_NULL)
    {
        return;
    }
    if (args->size != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = password, .src = args->text, .bytes = args->size});
    }
    password[args->size] = '\0';
    (void)EMBED_CALL(cli_db_pane_internal.connected, CliDbPaneCtx, .text = password, .root = pane->root);
    memor.set(&(MemoriaCfg){.dst = password, .val = 0, .bytes = args->size + 1ULL});
    g_platform_guard->buf_release(password, g_db_pane_owner);
}

static int cli_db_pane_connected_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->chosen == CLI_DB_PANE_NONE)
    {
        return 0;
    }
    if (pane_connecting(pane->chosen_name) != EMBED_NULL)
    {
        return 1;
    }
    CliDbPaneReading *const reading = pane_reading_free();
    if (reading == EMBED_NULL)
    {
        return 0;
    }
    reading->connects = 1;
    // the chosen connection read out of the connections cell for the connect
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                                                 .dst = &reading->config,
                                                                 .bytes = EMBED_SIZEOF(reading->config)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = reading->root, .src = (args->root != EMBED_NULL) ? args->root : "", .cap = EMBED_SIZEOF(reading->root)});
    // a password past the room of a connection fills this one, and the connect refuses it
    reading->typed = args->text != EMBED_NULL;
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = reading->password, .src = reading->typed ? args->text : "", .cap = EMBED_SIZEOF(reading->password)});
    reading->located = 1;
    pane_job_begun(&reading->thread, pane_reading_work, reading);
    return 1;
}

// The connect of `reading` ended. The connection goes to its place in the list, where the tree still lists it and it is
// not open. The statement that waits for it then runs. A refusal shows where the connection is still the chosen one
static void pane_connect_ended(CliDbPaneReading *reading)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneRunning *const run = &pane->run;
    CliDbOpen *const open = reading->open;
    unsigned int place = CLI_DB_PANE_NONE;
    CliDbConnection connection;
    CliDbOpen *opened = EMBED_NULL;
    for (unsigned int at = 0u; (place == CLI_DB_PANE_NONE) && (at < pane->connections); at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = EMBED_SIZEOF(connection)});
        if (cellul.eq(&(CatenaFinitaCfg){.src = connection.name, .other = reading->config.name, .cap = NAME_MAX_LEN}))
        {
            place = at;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                         .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                         .dst = &opened,
                                                                         .bytes = EMBED_SIZEOF(opened)});
        }
    }
    const int chosen = (place != CLI_DB_PANE_NONE) && (place == pane->chosen);
    const int waited =
        run->located && run->waits &&
        cellul.eq(&(CatenaFinitaCfg){.src = run->name, .other = reading->config.name, .cap = NAME_MAX_LEN});
    const int taken = (open != EMBED_NULL) && (place != CLI_DB_PANE_NONE) && (opened == EMBED_NULL);
    run->waits = waited ? 0 : run->waits;
    run->located = (waited && !taken) ? 0 : run->located;
    if (taken)
    {
        EMBED_CALL(open_written, DbPaneActCtx, .at = place, .open = open);
        EMBED_CALL(cli_db_pane_internal.labels_positioned, CliDbPaneCtx, .at = 0u);
    }
    else if (open != EMBED_NULL)
    {
        EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open);
    }
    if (taken && chosen)
    {
        EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = EMBED_NULL);
        EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
    }
    if (taken && waited)
    {
        run->connection = place;
        run->open = open;
        pane_run_begun();
    }
    if ((open == EMBED_NULL) && chosen)
    {
        if (EMBED_CALL(db_pane_refused_password, DbPaneActCtx, .failure = &reading->failure))
        {
            const char *const connect[1] = {command_line_message(ACT_CONNECT)};
            pane->asking =
                EMBED_CALL(cli_prompt.open, CliPromptCfg, .mode = CLI_PROMPT_PASSWORD, .sentence = ACT_PASSWORD,
                           .choices = connect, .count = 1u, .then = password_answered, .context = pane);
        }
        EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = reading->failure.message, .failed = 1);
    }
}

static void pane_reading_ended(CliDbPaneReading *reading)
{
    // the reading pushed itself as its last act, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &reading->thread);
    reading->located = 0;
    if (reading->stops != CLI_DB_PANE_STOPS_NONE)
    {
        if (reading->lets_go)
        {
            pane_open_let_go(reading->open);
        }
    }
    else if (reading->connects)
    {
        pane_connect_ended(reading);
    }
    else
    {
        // a tree that the pane no longer shows takes no level
        if (reading->tree == s_cli_db_pane_state.tree)
        {
            level_stored(reading);
        }
        platform_text_ended(&reading->answer);
        if (reading->lets_go)
        {
            pane_open_let_go(reading->open);
        }
    }
    EMBED_CALL(cli_db_pane_internal.displayed_positioned, CliDbPaneCtx, .at = 0u);
    pane_levels_next();
}

// One cli_db_pane_connected as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    int out;
} CliDbPaneConnectedJob;

static void cli_db_pane_connected_job(void *context)
{
    CliDbPaneConnectedJob *const job = context;
    job->out = cli_db_pane_connected_run(job->args);
}

static int cli_db_pane_connected(const CliDbPaneCtx *args)
{
    CliDbPaneConnectedJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_connected_job, &job);
    return job.out;
}

// the chosen connection closed, the grid's result of it let go
EMBED_INLINE void chosen_closed(const DbPaneActCtx *args)
{
    (void)args;
    const CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbOpen *open = EMBED_NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = s_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &open,
                                                                 .bytes = EMBED_SIZEOF(open)});
    EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .open = open);
    pane_open_let_go(open);
    EMBED_CALL(open_written, DbPaneActCtx, .at = pane->chosen, .open = EMBED_NULL);
    EMBED_CALL(cli_db_pane_internal.labels_positioned, CliDbPaneCtx, .at = 0u);
    EMBED_CALL(cli_db_pane_internal.schema_released, CliDbPaneCtx, .at = 0u);
    EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = EMBED_NULL);
}

static void cli_db_pane_action_run(const CliDbPaneHeadCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    int enabled = 0;
    unsigned long long length = 0ULL;
    (void)EMBED_CALL(cli_db_pane_head.head_tool, CliDbPaneHeadCfg, .which = args->which, .enabled_out = &enabled,
                     .length_out = &length);
    if (!enabled)
    {
        return;
    }
    switch (args->which)
    {
    case CLI_DB_PANE_PICK: {
        const unsigned int next = (pane->chosen == CLI_DB_PANE_NONE) ? 0u : (pane->chosen + 1u) % pane->connections;
        // the next connection's name read out of the connections cell
        CliDbConnection connection;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(next),
                                                                     .dst = &connection,
                                                                     .bytes = EMBED_SIZEOF(connection)});
        const char *const words[1] = {connection.name};
        (void)EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = "db-choose", .words = words, .count = 1u,
                         .root = args->root);
        return;
    }
    case CLI_DB_PANE_CONNECT:
        if (EMBED_CALL(chosen_open, DbPaneActCtx, .text = EMBED_NULL))
        {
            EMBED_CALL(chosen_closed, DbPaneActCtx, .text = EMBED_NULL);
        }
        else
        {
            (void)EMBED_CALL(cli_db_pane_internal.connected, CliDbPaneCtx, .text = EMBED_NULL, .root = args->root);
        }
        return;
    case CLI_DB_PANE_NEW:
    case CLI_DB_PANE_EDIT:
        EMBED_CALL(cli_db_pane_internal.form_open, CliDbPaneCtx, .editing = args->which == CLI_DB_PANE_EDIT);
        return;
    case CLI_DB_PANE_READ:
        EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = args->root);
        (void)EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = "db-read-again", .root = args->root);
        return;
    case CLI_DB_PANE_STOP_READING: {
        CliDbOpen *open = EMBED_NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                     .dst = &open,
                                                                     .bytes = EMBED_SIZEOF(open)});
        pane_stop_begun(open, CLI_DB_PANE_STOPS_LEVEL);
        return;
    }
    case CLI_DB_PANE_STOP: {
        // a statement that waits for its connection has nothing at the server to stop
        if (pane->run.waits || pane->run.paged)
        {
            pane->run.waits = 0;
            pane->run.paged = 0;
            pane->run.located = 0;
            return;
        }
        pane_stop_begun(pane->run.open, CLI_DB_PANE_STOPS_STATEMENT);
        return;
    }
    case CLI_DB_PANE_COMMIT:
        (void)EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = "COMMIT", .size = 6ULL, .answered = 1,
                         .root = args->root);
        return;
    case CLI_DB_PANE_ROLLBACK:
        (void)EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = "ROLLBACK", .size = 8ULL, .answered = 1,
                         .root = args->root);
        return;
    default:
        return;
    }
}

// One cli_db_pane_action as a job: what the caller asks
typedef struct
{
    const CliDbPaneHeadCfg *args;
} CliDbPaneActionJob;

static void cli_db_pane_action_job(void *context)
{
    const CliDbPaneActionJob *const job = context;
    cli_db_pane_action_run(job->args);
}

void cli_db_pane_action(const CliDbPaneHeadCfg *args)
{
    CliDbPaneActionJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_action_job, &job);
}

// The connection form as the Database pane's rows. Each field is in a cell with the size of its characters.
// The rows are places, laid out again as the type changes. The server's fields go for PostgreSQL and MySQL, and the
// file for SQLite. Also the guard's choice while the connection matters, and the refusal of the last save under the
// buttons.
//
// A save writes the connection into databases.json, and a rename goes through the name that it had. A remove takes it
// out. The pane's text and keys go to the field that has the keys, or to the ask while the pane asks

// The types of a connection as databases.json stores them, and the catalog IDs of their words in the choice. The
// guards the same. Also the catalog IDs of the labels of the fields and of the buttons, and the max bytes of a field
static const char *const s_types[CLI_DB_FORM_TYPES] = {"postgres", "mysql", "sqlite"};
static const char *const s_type_words[CLI_DB_FORM_TYPES] = {"db-form.type-postgres", "db-form.type-mysql",
                                                            "db-form.type-sqlite"};
static const char *const s_guards[CLI_DB_FORM_GUARDS] = {"confirm", "read-only"};
static const char *const s_guard_words[CLI_DB_FORM_GUARDS] = {"db-form.guard-confirm", "db-form.guard-read-only"};
static const char *const s_field_labels[CLI_DB_FORM_FIELDS] = {
    "db-form.field-name",     "db-form.field-host", "db-form.field-port", "db-form.field-user",
    "db-form.field-database", "db-form.field-file", "db-form.field-ssh"};
static const char *const s_add_choices[1] = {"db-form.add"};
static const char *const s_save_choices[2] = {"db-form.save", "db-form.remove"};
#define FORM_FIELD_MAX 1024ULL
EMBED_STATIC_ASSERT(FORM_FIELD_MAX <= CLI_DB_PANE_ROW_TEXT, "a pane row's own bytes hold a form field's whole text");

typedef struct
{
    unsigned int at;
    const char *text;
    unsigned long long size;
    char *dst;
    const char *root;
} DbFormCtx;

static void cli_db_pane_form_positioned_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    const int lite = form->type == 2u;
    unsigned int rows = 0u;
    form->row_place[rows] = CLI_DB_FORM_NAME;
    rows += 1u;
    form->row_place[rows] = CLI_DB_FORM_TYPE;
    rows += 1u;
    if (lite)
    {
        form->row_place[rows] = CLI_DB_FORM_FILE;
        rows += 1u;
    }
    else
    {
        static const unsigned int s_served[5] = {CLI_DB_FORM_HOST, CLI_DB_FORM_PORT, CLI_DB_FORM_USER,
                                                 CLI_DB_FORM_DATABASE, CLI_DB_FORM_SSH};
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            form->row_place[rows] = s_served[at];
            rows += 1u;
        }
    }
    form->row_place[rows] = CLI_DB_FORM_MATTERS;
    rows += 1u;
    if (form->matters)
    {
        form->row_place[rows] = CLI_DB_FORM_GUARD;
        rows += 1u;
    }
    form->row_place[rows] = CLI_DB_FORM_BUTTONS;
    rows += 1u;
    if (form->refused)
    {
        form->row_place[rows] = CLI_DB_FORM_REFUSAL;
        rows += 1u;
    }
    form->rows = rows;
}

// One cli_db_pane_form_positioned as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneFormPositionedJob;

static void cli_db_pane_form_positioned_job(void *context)
{
    const CliDbPaneFormPositionedJob *const job = context;
    cli_db_pane_form_positioned_run(job->args);
}

static void cli_db_pane_form_positioned(const CliDbPaneCtx *args)
{
    CliDbPaneFormPositionedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_form_positioned_job, &job);
}

// the field `at` begun with `size` bytes of `text`
EMBED_INLINE void field_set(const DbFormCtx *args)
{
    CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &form->field[args->at], .owner = g_db_pane_owner);
    if (args->size != 0ULL)
    {
        EMBED_CALL(text_typed.put, TypedCfg, .typed = &form->field[args->at], .text = args->text, .size = args->size,
                   .max = FORM_FIELD_MAX, .owner = g_db_pane_owner);
    }
}

static void cli_db_pane_form_close_run(const CliDbPaneCtx *args)
{
    (void)args;
    CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    for (unsigned int at = 0u; at < CLI_DB_FORM_FIELDS; at += 1u)
    {
        EMBED_CALL(text_typed.release, TypedCfg, .typed = &form->field[at], .owner = g_db_pane_owner);
    }
    memor.set(&(MemoriaCfg){.dst = form, .val = 0, .bytes = EMBED_SIZEOF(*form)});
    form->focused = CLI_DB_PANE_NONE;
}

// One cli_db_pane_form_close as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneFormCloseJob;

static void cli_db_pane_form_close_job(void *context)
{
    const CliDbPaneFormCloseJob *const job = context;
    cli_db_pane_form_close_run(job->args);
}

static void cli_db_pane_form_close(const CliDbPaneCtx *args)
{
    CliDbPaneFormCloseJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_form_close_job, &job);
}

static void cli_db_pane_form_open_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneForm *const form = &pane->form;
    EMBED_CALL(cli_db_pane_internal.form_close, CliDbPaneCtx, .at = 0u);
    form->open = 1;
    form->focused = CLI_DB_FORM_NAME;
    const int editing = args->editing && (pane->chosen != CLI_DB_PANE_NONE);
    form->editing = editing;
    if (editing)
    {
        // the chosen connection read out of the connections cell
        CliDbConnection connection_read;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                                                     .dst = &connection_read,
                                                                     .bytes = EMBED_SIZEOF(connection_read)});
        const CliDbConnection *const connection = &connection_read;
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = form->was, .src = connection->name, .cap = NAME_MAX_LEN});
        const char *const texts[CLI_DB_FORM_FIELDS] = {connection->name, connection->host,     "",
                                                       connection->user, connection->database, connection->file,
                                                       connection->ssh};
        for (unsigned int at = 0u; at < CLI_DB_FORM_FIELDS; at += 1u)
        {
            EMBED_CALL(field_set, DbFormCtx, .at = at, .text = texts[at],
                       .size = cellul.len(&(CatenaFinitaCfg){.src = texts[at], .cap = PATH_MAX_LEN}));
        }
        if (connection->port != 0u)
        {
            char digits[12];
            VerbaLinea line = {digits, EMBED_SIZEOF(digits), 0ULL};
            mmgr_line_decimal(&line, connection->port, 1u);
            EMBED_CALL(field_set, DbFormCtx, .at = CLI_DB_FORM_PORT, .text = digits, .size = line.at);
        }
        for (unsigned int at = 0u; at < CLI_DB_FORM_TYPES; at += 1u)
        {
            form->type = cellul.eq(&(CatenaFinitaCfg){.src = connection->type, .other = s_types[at], .cap = 16ULL})
                             ? at
                             : form->type;
        }
        form->matters = connection->matters;
        form->guard =
            cellul.eq(&(CatenaFinitaCfg){.src = connection->guard, .other = "read-only", .cap = 16ULL}) ? 1u : 0u;
    }
    EMBED_CALL(cli_db_pane_internal.form_positioned, CliDbPaneCtx, .at = 0u);
}

// One cli_db_pane_form_open as a job: what the caller asks
typedef struct
{
    const CliDbPaneCtx *args;
} CliDbPaneFormOpenJob;

static void cli_db_pane_form_open_job(void *context)
{
    const CliDbPaneFormOpenJob *const job = context;
    cli_db_pane_form_open_run(job->args);
}

static void cli_db_pane_form_open(const CliDbPaneCtx *args)
{
    CliDbPaneFormOpenJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_form_open_job, &job);
}

static int cli_db_pane_form_row_run(const CliDbPaneCtx *args)
{
    const CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    if (args->at >= form->rows)
    {
        return 0;
    }
    CliDbPaneRow *const row = args->row;
    const unsigned int place = form->row_place[args->at];
    if (place < CLI_DB_FORM_FIELDS)
    {
        row->type = CLI_DB_PANE_ROW_FIELD;
        row->text = command_line_message(s_field_labels[place]);
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = ERR_MSG_MAX_LEN});
        // the field's text copied out of the typed text's cell into the row's own bytes
        row->detail_length = EMBED_CALL(text_typed.copy, TypedCfg, .typed_read = &form->field[place],
                                        .dst = row->detail_copied, .capacity = FORM_FIELD_MAX);
        row->detail = row->detail_copied;
        row->focused = form->focused == place;
        return 1;
    }
    switch (place)
    {
    case CLI_DB_FORM_TYPE:
        row->type = CLI_DB_PANE_ROW_CHOICE;
        row->text = command_line_message("db-form.type");
        row->detail = command_line_message(s_type_words[form->type]);
        break;
    case CLI_DB_FORM_MATTERS:
        row->type = CLI_DB_PANE_ROW_BOX;
        row->text = command_line_message("db-form.protected");
        row->on = form->matters;
        row->detail = "";
        break;
    case CLI_DB_FORM_GUARD:
        row->type = CLI_DB_PANE_ROW_CHOICE;
        row->text = command_line_message("db-form.guard");
        row->detail = command_line_message(s_guard_words[form->guard]);
        break;
    case CLI_DB_FORM_BUTTONS: {
        row->type = CLI_DB_PANE_ROW_BUTTONS;
        row->text = "";
        row->detail = "";
        const char *const *const choices = form->editing ? s_save_choices : s_add_choices;
        row->prompt.type = CLI_PROMPT_ROW_BUTTONS;
        row->prompt.choices = form->editing ? 2u : 1u;
        for (unsigned int at = 0u; at < row->prompt.choices; at += 1u)
        {
            row->prompt.choice[at] = command_line_message(choices[at]);
            row->prompt.choice_length[at] =
                cellul.len(&(CatenaFinitaCfg){.src = row->prompt.choice[at], .cap = ERR_MSG_MAX_LEN});
        }
        return 1;
    }
    default:
        row->type = CLI_DB_PANE_ROW_NOTE;
        row->text = form->refusal;
        row->text_length = form->refusal_length;
        row->failed = 1;
        return 1;
    }
    row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text, .cap = 64ULL});
    row->detail_length = cellul.len(&(CatenaFinitaCfg){.src = row->detail, .cap = 64ULL});
    return 1;
}

// One cli_db_pane_form_row as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    int out;
} CliDbPaneFormRowJob;

static void cli_db_pane_form_row_job(void *context)
{
    CliDbPaneFormRowJob *const job = context;
    job->out = cli_db_pane_form_row_run(job->args);
}

static int cli_db_pane_form_row(const CliDbPaneCtx *args)
{
    CliDbPaneFormRowJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_form_row_job, &job);
    return job.out;
}

// the refusal of the last save set to `size` bytes of `text`, cut to the form's refusal bytes, none where `text` is
// EMBED_NULL
EMBED_INLINE void refusal_set(const DbFormCtx *args)
{
    CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    const unsigned long long size =
        (args->size < EMBED_SIZEOF(form->refusal) - 1ULL) ? args->size : EMBED_SIZEOF(form->refusal) - 1ULL;
    form->refused = args->text != EMBED_NULL;
    if (form->refused)
    {
        memor.cpy(&(MemoriaCfg){.dst = form->refusal, .src = args->text, .bytes = size});
    }
    form->refusal[size] = '\0';
    form->refusal_length = form->refused ? size : 0ULL;
    EMBED_CALL(cli_db_pane_internal.form_positioned, CliDbPaneCtx, .at = 0u);
}

// the field `at`'s text, with its end, copied into `dst` sized for `size` bytes
EMBED_INLINE void field_copied(const DbFormCtx *args)
{
    (void)EMBED_CALL(text_typed.copy, TypedCfg, .typed = &s_cli_db_pane_state.form.field[args->at], .dst = args->dst,
                     .capacity = args->size);
}

// the form saved into databases.json of the tree at `root`, with the connection that it edits renamed where its name
// changed. Then the pane's connections read again with the saved one chosen, and the form closed. A refusal goes under
// the buttons
EMBED_INLINE void form_saved(const DbFormCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    CliDbPaneForm *const form = &pane->form;
    CliDbConnection connection;
    memor.set(&(MemoriaCfg){.dst = &connection, .val = 0, .bytes = EMBED_SIZEOF(connection)});
    EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_NAME, .dst = connection.name, .size = NAME_MAX_LEN);
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = connection.type, .src = s_types[form->type], .cap = 16ULL});
    const int lite = form->type == 2u;
    if (lite)
    {
        EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_FILE, .dst = connection.file, .size = PATH_MAX_LEN);
    }
    else
    {
        EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_HOST, .dst = connection.host, .size = NAME_MAX_LEN);
        EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_USER, .dst = connection.user, .size = NAME_MAX_LEN);
        EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_DATABASE, .dst = connection.database,
                   .size = NAME_MAX_LEN);
        EMBED_CALL(field_copied, DbFormCtx, .at = CLI_DB_FORM_SSH, .dst = connection.ssh, .size = NAME_MAX_LEN);
        char port[FORM_FIELD_MAX];
        const unsigned long long port_length =
            EMBED_CALL(text_typed.copy, TypedCfg, .typed = &form->field[CLI_DB_FORM_PORT], .dst = port,
                       .capacity = EMBED_SIZEOF(port));
        unsigned int value = 0u;
        for (unsigned long long at = 0ULL; at < port_length; at += 1ULL)
        {
            const char digit = port[at];
            // a digit's value is 0 to 9, and a port past five digits is no port
            // Explicit cast reads the byte as its code point
            value = (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)digit}) && (value < 100000u))
                        ? (value * 10u) + (unsigned int)(digit - '0')
                        : value;
        }
        connection.port = value;
    }
    connection.matters = form->matters;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = connection.guard, .src = form->matters ? s_guards[form->guard] : "", .cap = 16ULL});
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!EMBED_CALL(cli_db_connection.save, CliDbConnectionCfg, .connection = &connection, .root = args->root,
                    .was = form->editing ? form->was : EMBED_NULL, .err_msg = &err_msg))
    {
        EMBED_CALL(refusal_set, DbFormCtx, .text = why, .size = mmgr_line_finish(&err_msg));
        return;
    }
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = pane->chosen_name, .src = connection.name, .cap = NAME_MAX_LEN});
    EMBED_CALL(cli_db_pane_internal.form_close, CliDbPaneCtx, .at = 0u);
    EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = args->root);
    const char *const words[1] = {connection.name};
    (void)EMBED_CALL(cli_db_pane_tree.command, CliDbPaneTreeCfg, .name = "db-choose", .words = words, .count = 1u,
                     .root = args->root);
}

// the connection that the form edits, taken out of databases.json of the tree at `root`, and closed where it is open.
// Then the pane's connections read again. A refusal goes under the buttons
EMBED_INLINE void form_removed(const DbFormCtx *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    const CliDbPaneForm *const form = &pane->form;
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    CliDbConnection removed;
    if (!EMBED_CALL(cli_db_root_name.remove, CliDbRootNameCfg, .root = args->root, .name = form->was,
                    .connection_out = &removed, .err_msg = &err_msg))
    {
        EMBED_CALL(refusal_set, DbFormCtx, .text = why, .size = mmgr_line_finish(&err_msg));
        return;
    }
    pane->chosen_name[0] = '\0';
    EMBED_CALL(cli_db_pane_internal.form_close, CliDbPaneCtx, .at = 0u);
    EMBED_CALL(cli_db_pane.read, CliDbPaneCfg, .root = args->root);
}

static int cli_db_pane_form_press_run(const CliDbPaneCtx *args)
{
    CliDbPaneForm *const form = &s_cli_db_pane_state.form;
    if (args->at >= form->rows)
    {
        return 0;
    }
    const unsigned int place = form->row_place[args->at];
    if (place < CLI_DB_FORM_FIELDS)
    {
        form->focused = place;
        return 1;
    }
    switch (place)
    {
    case CLI_DB_FORM_TYPE:
        form->type = (form->type + 1u) % CLI_DB_FORM_TYPES;
        break;
    case CLI_DB_FORM_MATTERS:
        form->matters = !form->matters;
        break;
    case CLI_DB_FORM_GUARD:
        form->guard = (form->guard + 1u) % CLI_DB_FORM_GUARDS;
        break;
    case CLI_DB_FORM_BUTTONS:
        if (args->choice == 0u)
        {
            EMBED_CALL(form_saved, DbFormCtx, .root = args->root);
        }
        else if (form->editing && (args->choice == 1u))
        {
            EMBED_CALL(form_removed, DbFormCtx, .root = args->root);
        }
        return 0;
    default:
        return 0;
    }
    form->focused = (form->focused < CLI_DB_FORM_FIELDS) ? form->focused : CLI_DB_PANE_NONE;
    EMBED_CALL(cli_db_pane_internal.form_positioned, CliDbPaneCtx, .at = 0u);
    return 0;
}

// One cli_db_pane_form_press as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneCtx *args;
    int out;
} CliDbPaneFormPressJob;

static void cli_db_pane_form_press_job(void *context)
{
    CliDbPaneFormPressJob *const job = context;
    job->out = cli_db_pane_form_press_run(job->args);
}

static int cli_db_pane_form_press(const CliDbPaneCtx *args)
{
    CliDbPaneFormPressJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_form_press_job, &job);
    return job.out;
}

static void cli_db_pane_type_run(const CliDbPaneInputCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->asking && EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = pane))
    {
        EMBED_CALL(cli_prompt_input.type, CliPromptInputCfg, .text = args->text, .size = args->size);
        return;
    }
    CliDbPaneForm *const form = &pane->form;
    if (!form->open || (form->focused >= CLI_DB_FORM_FIELDS))
    {
        return;
    }
    EMBED_CALL(text_typed.put, TypedCfg, .typed = &form->field[form->focused], .text = args->text, .size = args->size,
               .max = FORM_FIELD_MAX, .owner = g_db_pane_owner);
}

// One cli_db_pane_type as a job: what the caller asks
typedef struct
{
    const CliDbPaneInputCfg *args;
} CliDbPaneTypeJob;

static void cli_db_pane_type_job(void *context)
{
    const CliDbPaneTypeJob *const job = context;
    cli_db_pane_type_run(job->args);
}

void cli_db_pane_type(const CliDbPaneInputCfg *args)
{
    CliDbPaneTypeJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_type_job, &job);
}

static int cli_db_pane_key_run(const CliDbPaneInputCfg *args)
{
    CliDbPaneState *const pane = &s_cli_db_pane_state;
    if (pane->asking && EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = pane))
    {
        return EMBED_CALL(cli_prompt_input.key, CliPromptInputCfg, .name = args->name);
    }
    CliDbPaneForm *const form = &pane->form;
    if (!form->open)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        EMBED_CALL(cli_db_pane_internal.form_close, CliDbPaneCtx, .at = 0u);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        EMBED_CALL(form_saved, DbFormCtx, .root = args->root);
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Tab", .cap = 16ULL}))
    {
        // the keys passed to the next field among the rows, the first after the last
        unsigned int at = 0u;
        while ((at < form->rows) && (form->row_place[at] != form->focused))
        {
            at += 1u;
        }
        for (unsigned int step = 1u; step <= form->rows; step += 1u)
        {
            const unsigned int place = form->row_place[(at + step) % form->rows];
            if (place < CLI_DB_FORM_FIELDS)
            {
                form->focused = place;
                break;
            }
        }
        return 1;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}) &&
        (form->focused < CLI_DB_FORM_FIELDS))
    {
        EMBED_CALL(text_typed.erase, TypedCfg, .typed = &form->field[form->focused], .owner = g_db_pane_owner);
        return 1;
    }
    return 0;
}

// One cli_db_pane_key as a job: what the caller asks, and what the job gives back
typedef struct
{
    const CliDbPaneInputCfg *args;
    int out;
} CliDbPaneKeyJob;

static void cli_db_pane_key_job(void *context)
{
    CliDbPaneKeyJob *const job = context;
    job->out = cli_db_pane_key_run(job->args);
}

int cli_db_pane_key(const CliDbPaneInputCfg *args)
{
    CliDbPaneKeyJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_key_job, &job);
    return job.out;
}
