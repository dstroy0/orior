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
#include "../../../../includes/job_ring/job_ring.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "db_pane_internal.h"
#include "embed_types.h"

// the max bytes of the connections' list, and the sentence of the pane with no connection. Also the open mark, and the
// buttons of the ask before a guarded statement
#define PANE_LIST (1ULL << 18u)
#define PANE_NONE_CHOSEN cli_message("db-pane.no-connection")
#define PANE_OPEN_MARK " \xE2\x97\x8F"

static const char *const s_run_choices[2] = {"db-pane.run", "db-pane.cancel"};

// The pane's state. Only a job of the pane reads and writes it, but the run's thread, which reads its own run and the
// wake
CliDbPaneState g_cli_db_pane_state;

// The jobs of the pane, on a claim and job ring of their own
static CliJobRing s_db_pane_jobs = CLI_JOB_RING_INIT(s_db_pane_jobs);

void cli_db_pane_jobs_run(void (*run)(void *context), void *context)
{
    cli_job_ring_run(&s_db_pane_jobs, run, context);
}

// the places of the ring of the ended runs as a shift
#define PANE_ENDS_SHIFT 2u

// The ended runs: a ticket ring of embedded_types over its places, behind its turnstiles. A run pushes its record under
// the next ticket as its last act, and the step pops them in order. The wake moves at each pop. The step alone reads
// and writes the next ticket that it pops
static EmbedTicketRingSlot s_end_slots[1u << PANE_ENDS_SHIFT];
static EmbedTicketRing s_ends = {.mask = (1u << PANE_ENDS_SHIFT) - 1u, .slots = s_end_slots};
static EmbedTurnstiles s_end_turnstiles;
static embed_atomic_u32 s_end_ticket;
static embed_u32 s_end_taken;
static CliWake s_end_wake = CLI_WAKE_INIT;

// The run `run` pushed on the ring of the ended runs under the next ticket. The run waits while the place of the ticket
// holds the ticket of one lap before. Then the view's thread wakes
static void pane_end_pushed(CliDbPaneRunning *run)
{
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_end_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_end_wake);
        if (ticket_order_room(&s_ends, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_end_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the address of the run as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)run;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_end_turnstiles, address, &s_ends,
                     stamp, run, &found);
    if (g_cli_db_pane_state.woken != NULL)
    {
        g_cli_db_pane_state.woken();
    }
}

// The next ended run on the ring, which the step pops, and its place released. 1, or 0 where no run ended
static int pane_end_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_ends, s_end_taken, &stamp))
    {
        return 0;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_end_turnstiles, address, &s_ends, stamp,
                     &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_end_turnstiles, &s_ends, stamp,
                     &found);
    s_end_taken += 1u;
    // the run that waits for the room of its place
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_end_wake);
    return 1;
}

typedef struct
{
    const char *name;
    const CliJson *json;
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
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                  .offset = CLI_DB_PANE_TRANSACTION_AT(args->at),
                                                                  .src = transaction,
                                                                  .bytes = sizeof(transaction)});
}

static void cli_db_pane_begin_run(const CliDbPaneCfg *args)
{
    g_cli_db_pane_state.woken = args->woken;
    g_cli_db_pane_state.chosen = CLI_DB_PANE_NONE;
    g_cli_db_pane_state.menu_node = CLI_DB_PANE_NONE;
    g_cli_db_pane_state.form.focused = CLI_DB_PANE_NONE;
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
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    unsigned long long bytes = 0ULL;
    CliDbConnection connection;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = sizeof(CliDbConnection)});
        bytes += cellul.len(&(CatenaFinitaCfg){.src = connection.name, .cap = CLI_NAME_MAX_LEN}) +
                 cellul.len(&(CatenaFinitaCfg){.src = connection.type, .cap = 16ULL}) + sizeof(PANE_OPEN_MARK) + 4ULL;
    }
    // the labels laid out in the temporary tier, each's place first and the texts after, then written into their
    // movable cell whole. The code gives the cell before back first
    const unsigned long long starts = (unsigned long long)pane->connections * sizeof(unsigned long long);
    if (pane->labels != NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->labels, g_cli_db_pane_owner);
        pane->labels = NULL;
    }
    unsigned char *const positioned =
        (pane->connections != 0u) ? g_platform_guard->temporary_buf_alloc(starts + bytes, g_cli_db_pane_owner) : NULL;
    if (positioned == NULL)
    {
        return;
    }
    unsigned long long *const label_at = (unsigned long long *)(void *)positioned;
    VerbaLinea line = {(char *)(positioned + starts), bytes, 0ULL};
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = sizeof(CliDbConnection)});
        label_at[at] = starts + line.at;
        (void)mmgr_line_put(&line, connection.name);
        (void)mmgr_line_put(&line, " (");
        (void)mmgr_line_put(&line, connection.type);
        CliDbOpen *open = NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open,
                                                                     .bytes = sizeof(open)});
        (void)mmgr_line_put(&line, (open != NULL) ? ")" PANE_OPEN_MARK : ")");
        mmgr_line_ch(&line, '\0');
    }
    pane->labels = g_platform_guard->movable_buf_alloc(starts + line.at, g_cli_db_pane_owner);
    if (pane->labels != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = pane->labels, .offset = 0ULL, .src = positioned, .bytes = starts + line.at});
    }
    g_platform_guard->buf_release(positioned, g_cli_db_pane_owner);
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

void cli_db_pane_labels_positioned(const CliDbPaneCtx *args)
{
    CliDbPaneLabelsPositionedJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_labels_positioned_job, &job);
}

static unsigned long long cli_db_pane_label_read_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    pane->label[0] = '\0';
    if ((pane->labels == NULL) || (args->at >= pane->connections))
    {
        return 0ULL;
    }
    unsigned long long place = 0ULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->labels,
                                                                 .offset = (unsigned long long)args->at * sizeof(place),
                                                                 .dst = &place,
                                                                 .bytes = sizeof(place)});
    const unsigned long long measured =
        g_platform_guard->movable_buf_measure(&(CarcerMovableCfg){.cell = pane->labels, .offset = place});
    const unsigned long long length = (measured < sizeof(pane->label) - 1ULL) ? measured : sizeof(pane->label) - 1ULL;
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

unsigned long long cli_db_pane_label_read(const CliDbPaneCtx *args)
{
    CliDbPaneLabelReadJob job = {args, 0};
    cli_db_pane_jobs_run(cli_db_pane_label_read_job, &job);
    return job.out;
}

static void cli_db_pane_note_set_run(const CliDbPaneCtx *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    char words[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {words, sizeof(words), 0ULL};
    const char *text = args->text;
    if (text == NULL)
    {
        // the sentence the state is as: no connection chosen, one chosen and not connected, or none where it is
        CliDbOpen *open = NULL;
        if (pane->chosen != CLI_DB_PANE_NONE)
        {
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                         .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                         .dst = &open,
                                                                         .bytes = sizeof(open)});
        }
        if (pane->chosen == CLI_DB_PANE_NONE)
        {
            text = PANE_NONE_CHOSEN;
        }
        else if (open == NULL)
        {
            CliDbConnection connection;
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                    .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                    .dst = &connection,
                                    .bytes = sizeof(CliDbConnection)});
            cli_message_put(&(CliMessageCfg){.id = "db-pane.not-connected",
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
        (text != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = text, .cap = sizeof(pane->note) - 1ULL}) : 0ULL;
    pane->noted = text != NULL;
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

void cli_db_pane_note_set(const CliDbPaneCtx *args)
{
    CliDbPaneNoteSetJob job = {args};
    cli_db_pane_jobs_run(cli_db_pane_note_set_job, &job);
}

// the connection of the name `name` among the open ones before the read, NULL where none is
EMBED_INLINE CliDbOpen *open_named(const DbPaneCtx *args)
{
    const CliDbPaneState *const pane = &g_cli_db_pane_state;
    CliDbConnection connection;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        CliDbOpen *open = NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open,
                                                                     .bytes = sizeof(open)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &connection,
                                                                     .bytes = sizeof(CliDbConnection)});
        if ((open != NULL) &&
            cellul.eq(&(CatenaFinitaCfg){.src = connection.name, .other = args->name, .cap = CLI_NAME_MAX_LEN}))
        {
            return open;
        }
    }
    return NULL;
}

static void cli_db_pane_read_run(const CliDbPaneCfg *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    pane->root = args->root;
    char *const listed =
        (args->root != NULL) ? g_platform_guard->temporary_buf_alloc(PANE_LIST, g_cli_db_pane_owner) : NULL;
    VerbaLinea out = {listed, (listed != NULL) ? PANE_LIST : 0ULL, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int list_read = (listed != NULL) &&
                          EMBED_CALL(cli_db_out_root.list, CliDbOutRootCfg, .root = args->root, .opens = NULL,
                                     .count = 0u, .out = &out, .err_msg = &err_msg) &&
                          mmgr_line_ok(&out);
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root = list_read
                                  ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                               .json = &json, .text = listed, .size = out.at, .nodes_more = 0u,
                                               .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_db_pane_owner)
                                  : CLI_JSON_NONE;
    const unsigned int count = (root != CLI_JSON_NONE) ? json.node[root].count : 0u;
    // the connections, the open one of each, the transactions and the kept trees, laid out in a cell of the read sized
    // to the list. The code then writes them once into the connections cell
    const unsigned long long connection_bytes = (unsigned long long)count * sizeof(CliDbConnection);
    const unsigned long long open_bytes = (unsigned long long)count * sizeof(CliDbOpen *);
    const unsigned long long transaction_bytes = (unsigned long long)count * CLI_DB_PANE_TRANSACTION;
    const unsigned long long retained_bytes = (unsigned long long)count * sizeof(CliDbPaneTree);
    const unsigned long long bytes = connection_bytes + open_bytes + transaction_bytes + retained_bytes;
    unsigned char *const cell =
        (count != 0u) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_db_pane_owner) : NULL;
    CliDbConnection *const connection = (CliDbConnection *)(void *)cell;
    CliDbOpen **const open = (cell != NULL) ? (CliDbOpen **)(void *)(cell + connection_bytes) : NULL;
    char (*const transaction)[CLI_DB_PANE_TRANSACTION] =
        (cell != NULL) ? (char (*)[CLI_DB_PANE_TRANSACTION])(void *)(cell + connection_bytes + open_bytes) : NULL;
    CliDbPaneTree *const retained =
        (cell != NULL) ? (CliDbPaneTree *)(void *)(cell + connection_bytes + open_bytes + transaction_bytes) : NULL;
    if (retained != NULL)
    {
        memor.set(&(MemoriaCfg){.dst = retained, .val = 0, .bytes = retained_bytes});
    }
    unsigned int read_count = 0u;
    for (unsigned int at = 0u; (cell != NULL) && (at < count); at += 1u)
    {
        const unsigned int item = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = &json, .array = root, .index = at);
        if (!EMBED_CALL(cli_db_connection_err_msg.connection_get, CliDbConnectionErrMsgCfg,
                        .connection_out = &connection[read_count], .err_msg = &err_msg, .json = &json,
                        .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                           .object = item, .name = "connection")))
        {
            continue;
        }
        open[read_count] = EMBED_CALL(open_named, DbPaneCtx, .name = connection[read_count].name);
        transaction[read_count][0] = '\0';
        if (open[read_count] != NULL)
        {
            (void)cellul.copy(&(CatenaFinitaCfg){
                .dst = transaction[read_count],
                .src = EMBED_CALL(cli_db_err_msg.transaction, CliDbErrMsgCfg, .open = open[read_count]),
                .cap = CLI_DB_PANE_TRANSACTION});
        }
        read_count += 1u;
    }
    g_platform_guard->buf_release(json.node, g_cli_db_pane_owner);
    g_platform_guard->buf_release(listed, g_cli_db_pane_owner);
    // the code closes an open connection that the tree no longer lists. A kept tree moves to its connection's new
    // place, and the code releases one of a connection that the tree no longer lists
    CliDbConnection before;
    CliDbPaneTree retained_before;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        CliDbOpen *open_before = NULL;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_OPEN_AT(at),
                                                                     .dst = &open_before,
                                                                     .bytes = sizeof(open_before)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &before,
                                                                     .bytes = sizeof(CliDbConnection)});
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_RETAINED_AT(at),
                                                                     .dst = &retained_before,
                                                                     .bytes = sizeof(CliDbPaneTree)});
        int listed_still = 0;
        int moved = 0;
        for (unsigned int each = 0u; each < read_count; each += 1u)
        {
            listed_still = listed_still || (open[each] == open_before);
            if ((retained != NULL) && !moved &&
                cellul.eq(
                    &(CatenaFinitaCfg){.src = connection[each].name, .other = before.name, .cap = CLI_NAME_MAX_LEN}))
            {
                retained[each] = retained_before;
                moved = 1;
            }
        }
        if ((open_before != NULL) && !listed_still && (open_before != pane->run.open))
        {
            EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .open = open_before);
            EMBED_CALL(cli_db_err_msg.close, CliDbErrMsgCfg, .open = open_before);
        }
        if (!moved && (retained_before.node != NULL))
        {
            (void)g_platform_guard->movable_buf_release(retained_before.node, g_cli_db_pane_owner);
            (void)g_platform_guard->movable_buf_release(retained_before.text, g_cli_db_pane_owner);
        }
        if (!moved && (retained_before.displayed != NULL))
        {
            (void)g_platform_guard->movable_buf_release(retained_before.displayed, g_cli_db_pane_owner);
        }
    }
    if (pane->connections_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_release(pane->connections_cell, g_cli_db_pane_owner);
    }
    pane->connections_cell = (cell != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_db_pane_owner) : NULL;
    if (pane->connections_cell != NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = pane->connections_cell, .offset = 0ULL, .src = cell, .bytes = bytes});
    }
    g_platform_guard->buf_release(cell, g_cli_db_pane_owner);
    pane->open_at = connection_bytes;
    pane->transaction_at = connection_bytes + open_bytes;
    pane->retained_at = connection_bytes + open_bytes + transaction_bytes;
    pane->connections = (pane->connections_cell != NULL) ? read_count : 0u;
    // the connection chosen is where the tree still lists it
    const unsigned int was = pane->chosen;
    pane->chosen = CLI_DB_PANE_NONE;
    for (unsigned int at = 0u; at < pane->connections; at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                     .offset = CLI_DB_PANE_CONNECTION_AT(at),
                                                                     .dst = &before,
                                                                     .bytes = sizeof(CliDbConnection)});
        pane->chosen =
            cellul.eq(&(CatenaFinitaCfg){.src = before.name, .other = pane->chosen_name, .cap = CLI_NAME_MAX_LEN})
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
    EMBED_CALL(cli_db_pane_internal.note_set, CliDbPaneCtx, .text = NULL);
    CliDbOpen *chosen_open = NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &chosen_open,
                                                                 .bytes = sizeof(chosen_open)});
    if ((chosen_open != NULL) && (pane->nodes == 0u))
    {
        (void)EMBED_CALL(cli_db_pane_internal.level_read, CliDbPaneCtx, .at = CLI_DB_PANE_NONE);
        EMBED_CALL(cli_db_pane_internal.displayed_positioned, CliDbPaneCtx, .at = 0u);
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
    const CliDbPaneState *const pane = &g_cli_db_pane_state;
    if ((pane->chosen == CLI_DB_PANE_NONE) || (pane->labels == NULL))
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
    CliDbPaneTitleJob job = {args, NULL};
    cli_db_pane_jobs_run(cli_db_pane_title_job, &job);
    return job.out;
}

// whether the ask is for the pane
EMBED_INLINE int pane_asking(const DbPaneCtx *args)
{
    (void)args;
    return g_cli_db_pane_state.asking && EMBED_CALL(cli_prompt.asked, CliPromptCfg, .context = &g_cli_db_pane_state);
}

static unsigned int cli_db_pane_rows_run(const CliDbPaneCfg *args)
{
    (void)args;
    const CliDbPaneState *const pane = &g_cli_db_pane_state;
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
    const CliDbPaneState *const pane = &g_cli_db_pane_state;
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
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = pane->displayed,
                                                                 .offset = (unsigned long long)args->at * sizeof(place),
                                                                 .dst = &place,
                                                                 .bytes = sizeof(place)});
    CliDbPaneNode node;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
        .cell = pane->node, .offset = (unsigned long long)place * sizeof(node), .dst = &node, .bytes = sizeof(node)});
    row->type = CLI_DB_PANE_ROW_NODE;
    row->depth = node.depth;
    const int detailed = node.detail_length != 0ULL;
    const unsigned long long detail_at = detailed ? node.detail : node.type;
    const unsigned long long detail_length = detailed ? node.detail_length : node.type_length;
    row->text_length =
        (node.label_length < sizeof(row->text_copied)) ? node.label_length : (sizeof(row->text_copied) - 1ULL);
    row->detail_length =
        (detail_length < sizeof(row->detail_copied)) ? detail_length : (sizeof(row->detail_copied) - 1ULL);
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

// The hook that the close of the pool runs before it drains the passes. The hook stops the statement of a run that is
// out, which a statement that ended takes as nothing to stop. Thus the drain waits for the stop and not for the
// server's answer
static void pane_closed(void)
{
    CliDbPaneRunning *const run = &g_cli_db_pane_state.run;
    if (run->located && (run->open != NULL))
    {
        char why[CLI_NAME_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        (void)EMBED_CALL(cli_db_err_msg.stop, CliDbErrMsgCfg, .err_msg = &err_msg, .open = run->open);
    }
}

static int cli_db_pane_run_run(const CliDbPaneCfg *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    if (pane->run.located || (pane->chosen == CLI_DB_PANE_NONE))
    {
        return 0;
    }
    CliDbOpen *open = NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &open,
                                                                 .bytes = sizeof(open)});
    if ((open == NULL) && !EMBED_CALL(cli_db_pane_internal.connected, CliDbPaneCtx, .text = NULL, .root = args->root))
    {
        return 0;
    }
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(pane->chosen),
                                                                 .dst = &connection,
                                                                 .bytes = sizeof(CliDbConnection)});
    CliDbPaneRunning *const run = &pane->run;
    // the statement and its answer are the run's thread's buffers. Thus they stay fixed outside the pool, where they
    // punch no hole in the persistent tier. One set serves the one run that exists at a time
    static char s_statement[CLI_DB_PANE_STATEMENT];
    static char s_answer[CLI_DB_PANE_ANSWER];
    if (args->size >= sizeof(s_statement))
    {
        return 0;
    }
    run->statement = s_statement;
    run->answer = s_answer;
    memor.cpy(&(MemoriaCfg){.dst = run->statement, .src = args->statement, .bytes = args->size});
    run->statement[args->size] = '\0';
    run->size = args->size;
    run->answered = args->answered;
    run->open = NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(pane->chosen),
                                                                 .dst = &run->open,
                                                                 .bytes = sizeof(run->open)});
    run->connection = pane->chosen;
    run->out = (VerbaLinea){run->answer, CLI_DB_PANE_ANSWER, 0ULL};
    run->ran = 0;
    run->located = 1;
    EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = connection.name);
    // the hook that stops a statement as the pool closes, added once
    static int s_close_hooked;
    if (!s_close_hooked)
    {
        s_close_hooked = platform_at_close(pane_closed);
    }
    // where the jobs' ring cannot start a thread, this call runs the job itself, as threads.c asks
    run->thread = (CliThread){pane_run_work, run, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(cli_thread_internal.job_start, CliThreadCtx, .thread = &run->thread))
    {
        pane_run_work(run);
    }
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
    return g_cli_db_pane_state.run.located;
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

void cli_db_pane_waited(const CliDbPaneCfg *args)
{
    (void)args;
    if (EMBED_CALL(cli_db_pane.running, CliDbPaneCfg, .root = NULL))
    {
        EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &g_cli_db_pane_state.run.thread);
    }
}

// the ask before a guarded statement answered: the statement it confirms run, Run It pressed, or let go
static void pane_confirmed(const CliPromptCfg *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    pane->asking = 0;
    const char *const statement = pane->confirming;
    const unsigned long long size = pane->confirming_size;
    pane->confirming = NULL;
    pane->confirming_size = 0ULL;
    if ((args->at == 0u) && (statement != NULL))
    {
        (void)EMBED_CALL(cli_db_pane.run, CliDbPaneCfg, .statement = statement, .size = size, .answered = 1,
                         .root = pane->root);
    }
}

// the run's answer, a confirm, read for the ask's sentence. That is the statement's first word, the connection, and the
// count of rows that it reaches, or that the connection matters. The code opens the ask with the statement
EMBED_INLINE void confirm_asked(const DbPaneCtx *args)
{
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    CliDbPaneRunning *const run = &pane->run;
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int root = EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg,
                                         .json = &json, .text = args->text, .size = args->size, .nodes_more = 0u,
                                         .text_more = 0ULL, .err_msg = &err_msg, .owner = g_cli_db_pane_owner);
    const unsigned int confirm = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "confirm");
    const char *const reason =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = confirm, .name = "why"),
                   .length_pointer = NULL);
    const char *const count =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                      .object = confirm, .name = "count"),
                   .length_pointer = NULL);
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(run->connection),
                                                                 .dst = &connection,
                                                                 .bytes = sizeof(CliDbConnection)});
    const char *const name = connection.name;
    char sentence[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    if ((reason != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "every row", .cap = 16ULL}))
    {
        // the first word of the statement, as the server reads it, in capitals
        const unsigned long long start =
            cellul.span(&(CatenaFinitaCfg){.src = run->statement, .cap = run->size, .other = CLI_TEXT_WHITE});
        const unsigned long long end =
            start + cellul.span_not(&(CatenaFinitaCfg){
                        .src = run->statement + start, .cap = run->size - start, .other = CLI_TEXT_WHITE});
        char word[CLI_NAME_MAX_LEN];
        VerbaLinea word_line = {word, sizeof(word), 0ULL};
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
        cli_message_put(
            &(CliMessageCfg){.id = (count != NULL) ? "db-pane.confirm-every-row" : "db-pane.confirm-every-row-unknown",
                             .out = &line,
                             .names = (const char *const[]){"statement", "connection", "count"},
                             .values = (const char *const[]){word, name, (count != NULL) ? count : ""},
                             .count = 3u});
    }
    else
    {
        cli_message_put(&(CliMessageCfg){.id = "db-pane.confirm-protected-write",
                                         .out = &line,
                                         .names = (const char *const[]){"connection"},
                                         .values = (const char *const[]){name},
                                         .count = 1u});
    }
    (void)mmgr_line_finish(&line);
    g_platform_guard->buf_release(json.node, g_cli_db_pane_owner);
    // the statement that the ask confirms stays until the reader answers it, copied into a buffer of its own outside
    // the pool
    static char s_confirming[CLI_DB_PANE_STATEMENT];
    memor.cpy(&(MemoriaCfg){.dst = s_confirming, .src = run->statement, .bytes = run->size + 1ULL});
    pane->confirming = s_confirming;
    pane->confirming_size = run->size;
    run->statement = NULL;
    // the ask copies the labels of its buttons. The texts of the catalog thus serve for this call alone
    const char *const choices[2] = {cli_message(s_run_choices[0]), cli_message(s_run_choices[1])};
    pane->asking = EMBED_CALL(cli_prompt.open, CliPromptCfg, .mode = CLI_PROMPT_CONFIRM, .sentence = sentence,
                              .statement = pane->confirming, .statement_size = pane->confirming_size,
                              .choices = choices, .count = 2u, .then = pane_confirmed, .context = pane);
}

static int cli_db_pane_step_run(const CliDbPaneCfg *args)
{
    (void)args;
    CliDbPaneState *const pane = &g_cli_db_pane_state;
    CliDbPaneRunning *const run = &pane->run;
    if (!pane_end_taken())
    {
        return 0;
    }
    // the run pushed itself as its last act, and its ticket ends at once after
    EMBED_CALL(cli_thread_internal.job_waited, CliThreadCtx, .thread = &run->thread);
    run->located = 0;
    CliDbConnection connection;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_CONNECTION_AT(run->connection),
                                                                 .dst = &connection,
                                                                 .bytes = sizeof(CliDbConnection)});
    const char *const name = connection.name;
    const int confirms =
        run->ran && cellul.starts(&(CatenaFinitaCfg){.src = run->answer, .cap = run->out.at, .other = "{\"confirm\""});
    if (confirms)
    {
        EMBED_CALL(cli_db_grid.clear, CliDbGridCfg, .title = NULL);
        EMBED_CALL(confirm_asked, DbPaneCtx, .text = run->answer, .size = run->out.at);
    }
    else if (run->ran)
    {
        (void)EMBED_CALL(cli_db_grid.adopt, CliDbGridCfg, .answer = run->answer, .size = run->out.at, .open = run->open,
                         .title = name);
    }
    else
    {
        (void)EMBED_CALL(cli_db_grid.adopt, CliDbGridCfg, .answer = NULL, .failure = &run->failure, .open = run->open,
                         .title = name);
    }
    // the transaction as the run left it, read on the view's thread now that the run's thread ended
    CliDbOpen *open = NULL;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = g_cli_db_pane_state.connections_cell,
                                                                 .offset = CLI_DB_PANE_OPEN_AT(run->connection),
                                                                 .dst = &open,
                                                                 .bytes = sizeof(open)});
    if ((run->connection < pane->connections) && (open == run->open))
    {
        EMBED_CALL(transaction_written, DbPaneCtx, .at = run->connection, .open = run->open);
    }
    // the statement and the answer are the run's fixed buffers outside the pool: nothing to give back
    run->statement = NULL;
    run->answer = NULL;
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
