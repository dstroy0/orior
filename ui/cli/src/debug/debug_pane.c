// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane.c: the Debug pane's sink and step. The sink puts each event, its name and body, in a movable cell of its
// own, and pushes the cell on a ticket ring. Then it wakes the view's thread. The step pops each event in order and
// reads it on the view's thread. Output goes into the console, and a stop into the frames and variables with
// the status line. A continue, an exit and an end go into the rows and the status line.
//
// Here too are the stores' cells, the status line's, and the shown view
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/messages/messages.h"
#include "debug_internal.h"
#include "../../../../includes/debug/debug_pane_internal.h"

// the command whose keys the opening sentence names. Then the status line once the followed session ends, and the
// bytes of a scratch that the code writes a session's answer into
#define PANE_OPENING_COMMAND "debug"
#define PANE_ENDED cli_message("debug-pane.ended")
#define PANE_ANSWER (1ULL << 20u)

CliDebugPaneState g_cli_debug_pane;

typedef struct
{
    const CliJson *json;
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

// the views' labels, in the order of CLI_DEBUG_VIEW_FRAMES and the rest
static const char *const s_labels[CLI_DEBUG_VIEWS] = {"debug-pane.frames", "debug-pane.variables",
                                                      "debug-pane.console"};

// the places of the ring of the events as a shift, also the max events in flight
#define PANE_EVENTS_SHIFT 10u

// The events of the sink: a ticket ring of embedded_types over its places, behind its turnstiles. The thread of an
// adapter pushes each event's cell under the next ticket, and the step pops them in order. The wake moves at each pop.
// The step alone reads and writes the next ticket that it pops
static EmbedTicketRingSlot s_event_slots[1u << PANE_EVENTS_SHIFT];
static EmbedTicketRing s_events = {.mask = (1u << PANE_EVENTS_SHIFT) - 1u, .slots = s_event_slots};
static EmbedTurnstiles s_event_turnstiles;
static embed_atomic_u32 s_event_ticket;
static embed_u32 s_event_taken;
static CliWake s_event_wake = CLI_WAKE_INIT;

// One event's cell: its session, the bytes of its name and of its body, then the name and the body, each with a 0
typedef struct
{
    unsigned long long session;
    unsigned long long name_length;
    unsigned long long body_length;
} PaneEventHead;

// a movable cell of `size` bytes, taken with the first `length` bytes of `text`'s cell copied in through a cell of this
// call. The code releases the old cell. The new cell, or NULL where the cells cannot meet it, with the old left as it
// is
EMBED_INLINE const CarcerMovableEntry *pane_cell_grown(const DebugPaneCtx *args)
{
    const CarcerMovableEntry *const old = (const CarcerMovableEntry *)args->body;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(args->size, g_cli_debug_pane_owner);
    if (grown == NULL)
    {
        return NULL;
    }
    if (args->session != 0ULL)
    {
        unsigned char *const copied = g_platform_guard->temporary_buf_alloc(args->session, g_cli_debug_pane_owner);
        if (copied == NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_cli_debug_pane_owner);
            return NULL;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = old, .offset = 0ULL, .dst = copied, .bytes = args->session});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = args->session});
        g_platform_guard->buf_release(copied, g_cli_debug_pane_owner);
    }
    if (old != NULL)
    {
        (void)g_platform_guard->movable_buf_release(old, g_cli_debug_pane_owner);
    }
    return grown;
}

unsigned long long cli_debug_pane_text_put(const CliDebugPaneCtx *args)
{
    CliDebugPaneStore *const store = args->store;
    const unsigned long long needed = store->used + args->length + 1ULL;
    if (needed > store->size)
    {
        // the old cell rides as the body, the live bytes as the session
        const unsigned long long size = (needed * 2ULL > 256ULL) ? needed * 2ULL : 256ULL;
        const CarcerMovableEntry *const grown = EMBED_CALL(pane_cell_grown, DebugPaneCtx, .size = size,
                                                           .body = (const char *)store->text, .session = store->used);
        if (grown == NULL)
        {
            return CLI_DEBUG_PANE_NONE;
        }
        store->text = grown;
        store->size = size;
    }
    const unsigned long long at = store->used;
    const char end = '\0';
    if (args->length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = store->text, .offset = at, .src = args->text, .bytes = args->length});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = store->text, .offset = at + args->length, .src = &end, .bytes = 1ULL});
    store->used = needed;
    return at;
}

unsigned int cli_debug_pane_entry_put(const CliDebugPaneCtx *args)
{
    CliDebugPaneStore *const store = args->store;
    if (store->count == store->capacity)
    {
        const unsigned int capacity = (store->capacity != 0u) ? store->capacity * 2u : 16u;
        const CarcerMovableEntry *const grown =
            EMBED_CALL(pane_cell_grown, DebugPaneCtx, .size = CLI_DEBUG_PANE_ENTRY_AT(capacity),
                       .body = (const char *)store->entry, .session = CLI_DEBUG_PANE_ENTRY_AT(store->count));
        if (grown == NULL)
        {
            return CLI_DEBUG_PANE_NO_ENTRY;
        }
        store->entry = grown;
        store->capacity = capacity;
    }
    const CliDebugPaneEntry empty = {0};
    const unsigned int at = store->count;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = store->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                  .src = &empty,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
    store->count += 1u;
    return at;
}

void cli_debug_pane_text_read(const CliDebugPaneCtx *args)
{
    const unsigned long long copied = (args->length < args->capacity) ? args->length : (args->capacity - 1ULL);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->store->text, .offset = args->offset, .dst = args->text_out, .bytes = copied});
    }
    args->text_out[copied] = '\0';
}

void cli_debug_pane_store_empty(const CliDebugPaneCtx *args)
{
    CliDebugPaneStore *const store = args->store;
    if (store->entry != NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->entry, g_cli_debug_pane_owner);
    }
    if (store->text != NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->text, g_cli_debug_pane_owner);
    }
    *store = (CliDebugPaneStore){0};
}

void cli_debug_pane_status_set(const CliDebugPaneCtx *args)
{
    // the line is its first bytes where it passes the status' size
    const unsigned long long length =
        (args->length < sizeof(g_cli_debug_pane.status)) ? args->length : (sizeof(g_cli_debug_pane.status) - 1ULL);
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = g_cli_debug_pane.status, .src = args->text, .bytes = length});
    }
    g_cli_debug_pane.status[length] = '\0';
    g_cli_debug_pane.status_length = length;
    g_cli_debug_pane.status_failed = args->failed;
}

// the string member `name` of `node`, its bytes into `length_out`: NULL where it has none
EMBED_INLINE const char *pane_member(const DebugPaneCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
EMBED_INLINE int pane_number(const DebugPaneCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                         .json_read = args->json, .object = args->node, .name = args->name),
                      .value = args->value);
}

// `session` bytes of the session's texts at `size` copied into `body`, a buffer of CLI_PATH_MAX_LEN bytes, with an end,
// cut to the buffer; empty with no session texts
EMBED_INLINE void pane_session_text(const DebugPaneCtx *args)
{
    char *const out = (char *)(embed_word)args->body;
    const unsigned long long copied =
        (args->session < CLI_PATH_MAX_LEN) ? args->session : (unsigned long long)(CLI_PATH_MAX_LEN - 1u);
    if ((g_cli_debug_pane.session_texts != NULL) && (copied != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = g_cli_debug_pane.session_texts, .offset = args->size, .dst = out, .bytes = copied});
        out[copied] = '\0';
        return;
    }
    out[0] = '\0';
}

void cli_debug_pane_running_said(const CliDebugPaneCtx *args)
{
    (void)args;
    char sentence[(2u * CLI_PATH_MAX_LEN) + 32u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    // the session's name and tool read out of their cell into this call's bytes, each cut to a path's
    char name[CLI_PATH_MAX_LEN];
    char tool[CLI_PATH_MAX_LEN];
    EMBED_CALL(pane_session_text, DebugPaneCtx, .size = 0ULL, .session = g_cli_debug_pane.name_length, .body = name);
    EMBED_CALL(pane_session_text, DebugPaneCtx, .size = g_cli_debug_pane.tool_at,
               .session = g_cli_debug_pane.tool_length, .body = tool);
    mmgr_line_put(&line, "Running ");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, " under ");
    mmgr_line_put(&line, tool);
    EMBED_CALL(cli_debug_pane_internal.status_set, CliDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the session `session` followed. The code reads its name, tool and language, and whether it steps back, from the
// running sessions into a cell sized to them. None where the list does not hold it
EMBED_INLINE void pane_followed(const DebugPaneCtx *args)
{
    g_cli_debug_pane.session = args->session;
    g_cli_debug_pane.has_session = 1;
    g_cli_debug_pane.paused = 0;
    g_cli_debug_pane.has_thread = 0;
    g_cli_debug_pane.step_back = 0;
    if (g_cli_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(g_cli_debug_pane.session_texts, g_cli_debug_pane_owner);
    }
    g_cli_debug_pane.session_texts = NULL;
    g_cli_debug_pane.name_length = 0ULL;
    g_cli_debug_pane.tool_at = 0ULL;
    g_cli_debug_pane.tool_length = 0ULL;
    g_cli_debug_pane.language_at = 0ULL;
    g_cli_debug_pane.language_length = 0ULL;
    char *const scratch = g_platform_guard->temporary_buf_alloc(PANE_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, PANE_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    g_cli_debug_pane.requests->sessions(&(CliDebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    CliJson json = {0};
    const unsigned int root =
        mmgr_line_ok(&out)
            ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = scratch, .size = out.at, .err_msg = &err_msg, .owner = g_cli_debug_pane_owner)
            : CLI_JSON_NONE;
    for (unsigned int at = 0u; root != CLI_JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = &json, .array = root, .index = at);
        long long id = 0LL;
        // a session's number is far inside what a signed number counts
        if ((one == CLI_JSON_NONE) ||
            (EMBED_CALL(pane_number, DebugPaneCtx, .json = &json, .node = one, .name = "id", .value = &id) &&
             (id == (long long)args->session)))
        {
            unsigned long long name_length = 0ULL;
            unsigned long long tool_length = 0ULL;
            unsigned long long language_length = 0ULL;
            const char *const name = (one != CLI_JSON_NONE)
                                         ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "name", .length_out = &name_length)
                                         : NULL;
            const char *const tool = (one != CLI_JSON_NONE)
                                         ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "tool", .length_out = &tool_length)
                                         : NULL;
            const char *const language = (one != CLI_JSON_NONE)
                                             ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                          .name = "language", .length_out = &language_length)
                                             : NULL;
            g_cli_debug_pane.step_back =
                (one != CLI_JSON_NONE) &&
                EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                           .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg,
                                              .json_read = &json, .object = one, .name = "step_back"));
            // the three texts one after another, each with its end, laid out in a cell of this call. The code writes
            // them whole into a movable cell of their size
            const unsigned long long bytes = name_length + tool_length + language_length + 3ULL;
            char *const texts =
                (one != CLI_JSON_NONE) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_debug_pane_owner) : NULL;
            const CarcerMovableEntry *const stored =
                (texts != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_cli_debug_pane_owner) : NULL;
            if (stored != NULL)
            {
                memor.cpy(&(MemoriaCfg){.dst = texts, .src = (name != NULL) ? name : "", .bytes = name_length});
                texts[name_length] = '\0';
                memor.cpy(&(MemoriaCfg){
                    .dst = texts + name_length + 1ULL, .src = (tool != NULL) ? tool : "", .bytes = tool_length});
                texts[name_length + 1ULL + tool_length] = '\0';
                memor.cpy(&(MemoriaCfg){.dst = texts + name_length + tool_length + 2ULL,
                                        .src = (language != NULL) ? language : "",
                                        .bytes = language_length});
                texts[bytes - 1ULL] = '\0';
                (void)g_platform_guard->movable_buf_write(
                    &(CarcerMovableCfg){.cell = stored, .offset = 0ULL, .src = texts, .bytes = bytes});
                g_cli_debug_pane.session_texts = stored;
                g_cli_debug_pane.name_length = name_length;
                g_cli_debug_pane.tool_at = name_length + 1ULL;
                g_cli_debug_pane.tool_length = tool_length;
                g_cli_debug_pane.language_at = name_length + tool_length + 2ULL;
                g_cli_debug_pane.language_length = language_length;
            }
            break;
        }
    }
    g_platform_guard->buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_cli_debug_pane_owner);
}

// the words a stop's reason reads as in the status line, the reason itself where it is none of the adapters' own
EMBED_INLINE const char *pane_why(const DebugPaneCtx *args)
{
    // each stop reason of the protocol, and the catalog ID of its words
    static const char *const s_reasons[6][2] = {
        {"breakpoint", "debug-pane.stopped-breakpoint"}, {"step", "debug-pane.stopped-step"},
        {"pause", "debug-pane.stopped-pause"},           {"exception", "debug-pane.stopped-exception"},
        {"entry", "debug-pane.stopped-entry"},           {"data breakpoint", "debug-pane.stopped-data-breakpoint"},
    };
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = s_reasons[at][0], .cap = 32ULL}))
        {
            return cli_message(s_reasons[at][1]);
        }
    }
    return args->name;
}

// a stop of the followed session: its thread, the thread's frames, the first chosen, and the status line, Stopped, why
// and where. Also the chosen frame's variables, and an exception's text written to the console
EMBED_INLINE void pane_stopped(const DebugPaneCtx *args)
{
    const CliJson *const json = args->json;
    long long thread = 0LL;
    g_cli_debug_pane.has_thread =
        EMBED_CALL(pane_number, DebugPaneCtx, .json = json, .node = args->node, .name = "threadId", .value = &thread);
    g_cli_debug_pane.thread = thread;
    g_cli_debug_pane.paused = 1;
    g_cli_debug_pane.frame_at = 0u;
    EMBED_CALL(cli_debug_pane_internal.frames_read, CliDebugPaneCtx, .root = args->root);
    unsigned long long reason_length = 0ULL;
    const char *const reason = EMBED_CALL(pane_member, DebugPaneCtx, .json = json, .node = args->node, .name = "reason",
                                          .length_out = &reason_length);
    const char *const why = EMBED_CALL(pane_why, DebugPaneCtx, .name = (reason != NULL) ? reason : "pause");
    char sentence[CLI_PATH_MAX_LEN + 96u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    mmgr_line_put(&line, "Stopped ");
    mmgr_line_put(&line, why);
    CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    if (frames->count != 0u)
    {
        CliDebugPaneEntry top;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                     .offset = CLI_DEBUG_PANE_ENTRY_AT(0u),
                                                                     .dst = &top,
                                                                     .bytes = sizeof(CliDebugPaneEntry)});
        mmgr_line_put(&line, ", ");
        // the code places a frame with no file by its function, with the text read into this call's bytes
        const int placed = top.second_length != 0ULL;
        char where[CLI_PATH_MAX_LEN + 16u];
        EMBED_CALL(cli_debug_pane_internal.text_read, CliDebugPaneCtx, .store = frames,
                   .offset = placed ? top.second : top.text, .length = placed ? top.second_length : top.text_length,
                   .text_out = where, .capacity = sizeof(where));
        mmgr_line_put(&line, where);
    }
    EMBED_CALL(cli_debug_pane_internal.status_set, CliDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
    unsigned long long raised_length = 0ULL;
    const char *const raised = EMBED_CALL(pane_member, DebugPaneCtx, .json = json, .node = args->node, .name = "text",
                                          .length_out = &raised_length);
    if ((reason != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "exception", .cap = 16ULL}) &&
        (raised != NULL))
    {
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = raised, .length = raised_length,
                   .type = CLI_DEBUG_LINE_STDERR);
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = CLI_DEBUG_LINE_STDERR);
    }
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
}

// an output event's text written to the console: an error's as an error line, and the debugger's own as its. The
// adapter's telemetry is not the program's, and the code passes over it
EMBED_INLINE void pane_output(const DebugPaneCtx *args)
{
    unsigned long long category_length = 0ULL;
    unsigned long long output_length = 0ULL;
    const char *const category = EMBED_CALL(pane_member, DebugPaneCtx, .json = args->json, .node = args->node,
                                            .name = "category", .length_out = &category_length);
    const char *const output = EMBED_CALL(pane_member, DebugPaneCtx, .json = args->json, .node = args->node,
                                          .name = "output", .length_out = &output_length);
    const char *const type = (category != NULL) ? category : "stdout";
    if ((output == NULL) || cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "telemetry", .cap = 16ULL}))
    {
        return;
    }
    unsigned int line_type = CLI_DEBUG_LINE_STDOUT;
    if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "stderr", .cap = 16ULL}))
    {
        line_type = CLI_DEBUG_LINE_STDERR;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "console", .cap = 16ULL}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "important", .cap = 16ULL}))
    {
        line_type = CLI_DEBUG_LINE_CONSOLE;
    }
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = output, .length = output_length,
               .type = line_type);
}

// an exit written to the console as the debugger's words: the session's name, ended with exit code, the code
EMBED_INLINE void pane_exited(const DebugPaneCtx *args)
{
    long long code = 0LL;
    const int coded = EMBED_CALL(pane_number, DebugPaneCtx, .json = args->json, .node = args->node, .name = "exitCode",
                                 .value = &code);
    char sentence[CLI_PATH_MAX_LEN + 64u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    char name[CLI_PATH_MAX_LEN];
    const int named = (g_cli_debug_pane.session_texts != NULL) && (g_cli_debug_pane.name_length != 0ULL);
    if (named)
    {
        EMBED_CALL(pane_session_text, DebugPaneCtx, .size = 0ULL, .session = g_cli_debug_pane.name_length,
                   .body = name);
    }
    char number[32];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal_signed(&number_line, code);
    (void)mmgr_line_finish(&number_line);
    cli_message_put(
        &(CliMessageCfg){.id = coded ? "debug-pane.exited-code" : "debug-pane.exited-unknown",
                         .out = &line,
                         .names = (const char *const[]){"name", "code"},
                         .values = (const char *const[]){named ? name : cli_message("debug-pane.program"), number},
                         .count = 2u});
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL, .type = CLI_DEBUG_LINE_CONSOLE);
}

// the event `event` of session `session` with `size` bytes of `body`, read on the view's thread for the tree at `root`.
// 1 where a row, the bar or the status line changed
EMBED_INLINE int pane_event(const DebugPaneCtx *args)
{
    CliJson json = {0};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int body =
        (args->size != 0ULL)
            ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = args->body, .size = args->size, .err_msg = &err_msg, .owner = g_cli_debug_pane_owner)
            : CLI_JSON_NONE;
    const char *const event = args->event;
    // a session's first event follows it while the pane follows none, and a stop in any session follows it
    const int stop = cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = 32ULL});
    const int followed = g_cli_debug_pane.has_session && (g_cli_debug_pane.session == args->session);
    const int follows = !followed && (stop || !g_cli_debug_pane.has_session);
    if (follows)
    {
        EMBED_CALL(pane_followed, DebugPaneCtx, .session = args->session);
        EMBED_CALL(cli_debug_pane_internal.running_said, CliDebugPaneCtx, .root = args->root);
    }
    int changed = follows;
    if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "output", .cap = 32ULL}))
    {
        EMBED_CALL(pane_output, DebugPaneCtx, .json = &json, .node = body);
        changed = 1;
    }
    else if (stop)
    {
        EMBED_CALL(pane_stopped, DebugPaneCtx, .json = &json, .node = body, .root = args->root);
        changed = 1;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "continued", .cap = 32ULL}) && (follows || followed))
    {
        g_cli_debug_pane.paused = 0;
        EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = &g_cli_debug_pane.frames);
        EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
        EMBED_CALL(cli_debug_pane_internal.running_said, CliDebugPaneCtx, .root = args->root);
        changed = 1;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "exited", .cap = 32ULL}))
    {
        EMBED_CALL(pane_exited, DebugPaneCtx, .json = &json, .node = body);
        changed = 1;
    }
    else if ((cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "terminated", .cap = 32ULL}) ||
              cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "adapterStopped", .cap = 32ULL})) &&
             (follows || followed))
    {
        EMBED_CALL(cli_debug_pane_internal.ended, CliDebugPaneCtx, .text = PANE_ENDED,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = PANE_ENDED, .cap = 256ULL}));
        changed = 1;
    }
    g_platform_guard->buf_release(json.node, g_cli_debug_pane_owner);
    EMBED_CALL(cli_debug_pane_internal.bar_settle, CliDebugPaneCtx, .root = args->root);
    return changed;
}

// An event that a session's adapter reports, in a movable cell of its own. The adapter's thread pushes it on the ring
// under the next ticket. The adapter waits while the place of the ticket holds the ticket of one lap before. Then
// the view's thread wakes. The code passes over an event that the cells cannot meet, whole
static void pane_emitted(const CliDebugEventCfg *args)
{
    const char *const event = (args->event != NULL) ? args->event : "";
    const PaneEventHead head = {args->session, cellul.len(&(CatenaFinitaCfg){.src = event, .cap = 64ULL}),
                                (args->body != NULL) ? args->size : 0ULL};
    const unsigned long long bytes = sizeof(head) + head.name_length + 1ULL + head.body_length + 1ULL;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_cli_debug_pane_owner);
    static const char s_end = '\0';
    const int written =
        (cell != NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = sizeof(head)}) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = sizeof(head), .src = event, .bytes = head.name_length}) &&
        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = cell, .offset = sizeof(head) + head.name_length, .src = &s_end, .bytes = sizeof(s_end)}) &&
        ((head.body_length == 0ULL) ||
         g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                 .offset = sizeof(head) + head.name_length + 1ULL,
                                                                 .src = args->body,
                                                                 .bytes = head.body_length})) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = bytes - 1ULL, .src = &s_end, .bytes = sizeof(s_end)});
    if (!written)
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_debug_pane_owner);
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_event_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(cli_wake_internal.wake_read, CliWakeCtx, .wake = &s_event_wake);
        if (ticket_order_room(&s_events, ticket))
        {
            break;
        }
        EMBED_CALL(cli_wake_internal.wake_wait_seen, CliWakeCtx, .wake = &s_event_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_event_turnstiles, address, &s_events,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_event_turnstiles, address, &s_events,
                     stamp, (void *)(embed_word)cell, &found);
    if (g_cli_debug_pane.woken != NULL)
    {
        g_cli_debug_pane.woken();
    }
}

// The cell of the next event on the ring, which the step pops, and its place released. The cell, or NULL where no
// event waits. The caller gives the cell back
static const CarcerMovableEntry *pane_event_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_events, s_event_taken, &stamp))
    {
        return NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = NULL;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_pop, EmbedTicketRingPassPopCfg, &s_event_turnstiles, address, &s_events,
                     stamp, &popped, &found);
    (void)EMBED_CALL(embed_ticket_ring_drain_release, EmbedTicketRingDrainReleaseCfg, &s_event_turnstiles, &s_events,
                     stamp, &found);
    s_event_taken += 1u;
    // the adapter that waits for the room of its place
    EMBED_CALL(cli_wake_internal.wake_all, CliWakeCtx, .wake = &s_event_wake);
    // Explicit cast reads the job of the place as the token of the cell that the adapter pushed
    return (const CarcerMovableEntry *)popped;
}

void cli_debug_pane_begin(const CliDebugPaneViewCfg *args)
{
    CliDebugPaneStore *const stores[5] = {&g_cli_debug_pane.frames, &g_cli_debug_pane.variables,
                                          &g_cli_debug_pane.console, &g_cli_debug_pane.watches,
                                          &g_cli_debug_pane.flipped};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = stores[at]);
    }
    cli_debug_pane_commands_reset();
    // the events of a session before this one go back unread
    for (const CarcerMovableEntry *cell = pane_event_taken(); cell != NULL; cell = pane_event_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_cli_debug_pane_owner);
    }
    EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = &g_cli_debug_pane.watch_typed, .owner = g_cli_debug_pane_owner);
    EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = &g_cli_debug_pane.console_typed,
               .owner = g_cli_debug_pane_owner);
    if (g_cli_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(g_cli_debug_pane.session_texts, g_cli_debug_pane_owner);
    }
    g_cli_debug_pane.session_texts = NULL;
    g_cli_debug_pane.view = CLI_DEBUG_VIEW_FRAMES;
    g_cli_debug_pane.has_session = 0;
    g_cli_debug_pane.paused = 0;
    g_cli_debug_pane.has_thread = 0;
    g_cli_debug_pane.step_back = 0;
    g_cli_debug_pane.frame_at = 0u;
    g_cli_debug_pane.woken = args->woken;
    g_cli_debug_pane.requests = (args->requests != NULL) ? args->requests : &cli_debug_pane_requests;
    // the opening sentence names the keys that the catalog gives Debug File
    CliItem row;
    const int listed = cli_menus_named(&(CliMenusCfg){.name = PANE_OPENING_COMMAND, .item = &row});
    char opening[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea opening_line = {opening, sizeof(opening), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "debug-pane.opening",
                                     .out = &opening_line,
                                     .names = (const char *const[]){"keys"},
                                     .values = (const char *const[]){(listed && (row.keys != NULL)) ? row.keys : ""},
                                     .count = 1u});
    EMBED_CALL(cli_debug_pane_internal.status_set, CliDebugPaneCtx, .text = opening,
               .length = mmgr_line_finish(&opening_line));
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
    EMBED_CALL(cli_debug_pane_internal.bar_settle, CliDebugPaneCtx, .root = args->root);
}

CliDebugSink cli_debug_pane_sink(const CliDebugPaneViewCfg *args)
{
    (void)args;
    return (CliDebugSink){pane_emitted, &g_cli_debug_pane};
}

int cli_debug_pane_step(const CliDebugPaneViewCfg *args)
{
    int changed = 0;
    for (const CarcerMovableEntry *cell = pane_event_taken(); cell != NULL; cell = pane_event_taken())
    {
        // the event's head read first, then the cell whole into one cell of this call, its name and body with their
        // ends
        PaneEventHead head = {0ULL, 0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
        const unsigned long long bytes = sizeof(head) + head.name_length + 1ULL + head.body_length + 1ULL;
        char *const read = g_platform_guard->temporary_buf_alloc(bytes, g_cli_debug_pane_owner);
        if ((read != NULL) && g_platform_guard->movable_buf_read(
                                  &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = read, .bytes = bytes}))
        {
            changed = EMBED_CALL(pane_event, DebugPaneCtx, .session = head.session, .event = read + sizeof(head),
                                 .body = read + sizeof(head) + head.name_length + 1ULL, .size = head.body_length,
                                 .root = args->root) ||
                      changed;
        }
        g_platform_guard->buf_release(read, g_cli_debug_pane_owner);
        (void)g_platform_guard->movable_buf_release(cell, g_cli_debug_pane_owner);
    }
    return changed;
}

unsigned long long cli_debug_pane_deadline_ms(const CliDebugPaneViewCfg *args)
{
    // an event that waits at the next ticket that the step pops
    embed_word stamp = 0u;
    return ticket_order_pushed(&s_events, s_event_taken, &stamp) ? args->now_ms : 0ULL;
}

unsigned int cli_debug_pane_displayed(const CliDebugPaneViewCfg *args)
{
    (void)args;
    return g_cli_debug_pane.view;
}

void cli_debug_pane_view_set(const CliDebugPaneViewCfg *args)
{
    if (args->view < CLI_DEBUG_VIEWS)
    {
        g_cli_debug_pane.view = args->view;
    }
}

const char *cli_debug_pane_label(const CliDebugPaneViewCfg *args)
{
    const char *const label = (args->view < CLI_DEBUG_VIEWS) ? cli_message(s_labels[args->view]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}
