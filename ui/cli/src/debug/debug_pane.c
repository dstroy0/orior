// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane.c: the Debug pane's sink and step. The sink puts each event, its name and body, in a movable cell of its
// own, and pushes the cell on a ticket ring. Then it wakes the view's thread. The step pops each event in order and
// reads it on the view's thread. Output goes into the console, and a stop into the frames and variables with
// the status line. A continue, an exit and an end go into the rows and the status line.
//
// Here too are the stores' cells, the status line's, and the shown view
#include "../../../../includes/debug/debug_pane.h"
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/command_line/rings.h"
#include "../../../../includes/debug/debug_pane_internal.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"

#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// `length` bytes of `text` put at the end of the store's text cell with an end after them. The code takes the cell anew
// at twice the live bytes where they outgrow it. Their offset, DEBUG_PANE_NONE where the cells cannot meet them
// (debug_pane.c)
static unsigned long long debug_pane_text_put(const DebugDebugPaneCtx *args);
// an entry put after the store's last, all zero. The code takes the cell anew at twice its count where the entries
// outgrow it. Its place, DEBUG_PANE_NO_ENTRY where the cells cannot meet it
static unsigned int debug_pane_entry_put(const DebugDebugPaneCtx *args);
// `length` bytes of the store's text at `offset` copied into `text_out` of `capacity` bytes with an end, cut to the
// capacity
static void debug_pane_text_read(const DebugDebugPaneCtx *args);
// the store's cells released, with the store empty
static void debug_pane_store_empty(const DebugDebugPaneCtx *args);
// the status line set to `length` bytes of `text`, a failure's where `failed`, in a cell sized to it (debug_pane.c)
static void debug_pane_status_set(const DebugDebugPaneCtx *args);
// the status line set to the sentence of the followed session that runs, with its name and its tool
static void debug_pane_running_said(const DebugDebugPaneCtx *args);
// the bar's flags set from the followed session: whether each step can act, and whether the bar shows it
// (debug_pane.c)
static void debug_pane_bar_settle(const DebugDebugPaneCtx *args);
// `length` bytes of `text` written to the console as `type`. A piece runs on into the last line of its type where that
// has no line end, and each line end ends a line. The oldest line goes once the console holds more than
// DEBUG_CONSOLE_LINES (debug_pane.c)
static void debug_pane_line_write(const DebugDebugPaneCtx *args);
// the chosen frame's variables read again into the store of Variables, each watch evaluated in it, for the tree at
// `root`
static void debug_pane_variables_read(const DebugDebugPaneCtx *args);
// the frames of the stopped thread read into the store of Frames
static void debug_pane_frames_read(const DebugDebugPaneCtx *args);
// the followed session let go, with `text` the status line, and every view's rows of it empty
static void debug_pane_ended(const DebugDebugPaneCtx *args);
// a path that the adapter wrote, as the JSON string that the pane reads it as. It goes from the tree's top where it is
// under the tree that `context` carries, else as it came (debug_pane.c)
static void debug_pane_path_written(const DebugPathWrittenCfg *args);
struct DebugDebugPaneCtx
{
    DebugPaneStore *store;
    const char *text;
    unsigned long long length;
    unsigned int type;
    int failed;
    const char *root;
    unsigned int at;
    DebugPaneEntry *entry_out;
    const DebugPaneEntry *entry;
    unsigned long long offset;
    char *text_out;
    unsigned long long capacity;
};

typedef struct
{
    unsigned long long (*text_put)(const DebugDebugPaneCtx *args);
    unsigned int (*entry_put)(const DebugDebugPaneCtx *args);
    void (*text_read)(const DebugDebugPaneCtx *args);
    void (*store_empty)(const DebugDebugPaneCtx *args);
    void (*status_set)(const DebugDebugPaneCtx *args);
    void (*running_said)(const DebugDebugPaneCtx *args);
    void (*bar_settle)(const DebugDebugPaneCtx *args);
    void (*line_write)(const DebugDebugPaneCtx *args);
    void (*variables_read)(const DebugDebugPaneCtx *args);
    void (*frames_read)(const DebugDebugPaneCtx *args);
    void (*ended)(const DebugDebugPaneCtx *args);
} DebugPaneNs;
EMBED_TABLE_LAYOUT(DebugPaneNs, text_put, entry_put, text_read, store_empty, status_set, running_said, bar_settle,
                   line_write, variables_read, frames_read, ended);
EMBED_TABLE_STORAGE DebugPaneNs debug_pane_internal EMBED_UNUSED = {
    .text_put = debug_pane_text_put,
    .entry_put = debug_pane_entry_put,
    .text_read = debug_pane_text_read,
    .store_empty = debug_pane_store_empty,
    .status_set = debug_pane_status_set,
    .running_said = debug_pane_running_said,
    .bar_settle = debug_pane_bar_settle,
    .line_write = debug_pane_line_write,
    .variables_read = debug_pane_variables_read,
    .frames_read = debug_pane_frames_read,
    .ended = debug_pane_ended,
};

static DebugPaneState s_debug_pane;

// the command whose keys the opening sentence names. Then the status line once the followed session ends, and the
// bytes of a scratch that the code writes a session's answer into
#define PANE_OPENING_COMMAND "debug"
#define PANE_ENDED command_line_message("debug-pane.ended")
#define PANE_ANSWER (1ULL << 20u)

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

// the views' labels, in the order of DEBUG_VIEW_FRAMES and the rest
static const char *const s_labels[DEBUG_VIEWS] = {"debug-pane.frames", "debug-pane.variables", "debug-pane.console"};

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
static Wake s_event_wake = WAKE_INIT;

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
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(args->size, g_debug_pane_owner);
    if (grown == NULL)
    {
        return NULL;
    }
    if (args->session != 0ULL)
    {
        unsigned char *const copied = g_platform_guard->temporary_buf_alloc(args->session, g_debug_pane_owner);
        if (copied == NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_debug_pane_owner);
            return NULL;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = old, .offset = 0ULL, .dst = copied, .bytes = args->session});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = args->session});
        g_platform_guard->buf_release(copied, g_debug_pane_owner);
    }
    if (old != NULL)
    {
        (void)g_platform_guard->movable_buf_release(old, g_debug_pane_owner);
    }
    return grown;
}

static unsigned long long debug_pane_text_put(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    const unsigned long long needed = store->used + args->length + 1ULL;
    if (needed > store->size)
    {
        // the old cell rides as the body, the live bytes as the session
        const unsigned long long size = (needed * 2ULL > 256ULL) ? needed * 2ULL : 256ULL;
        const CarcerMovableEntry *const grown = EMBED_CALL(pane_cell_grown, DebugPaneCtx, .size = size,
                                                           .body = (const char *)store->text, .session = store->used);
        if (grown == NULL)
        {
            return DEBUG_PANE_NONE;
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

static unsigned int debug_pane_entry_put(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    if (store->count == store->capacity)
    {
        const unsigned int capacity = (store->capacity != 0u) ? store->capacity * 2u : 16u;
        const CarcerMovableEntry *const grown =
            EMBED_CALL(pane_cell_grown, DebugPaneCtx, .size = DEBUG_PANE_ENTRY_AT(capacity),
                       .body = (const char *)store->entry, .session = DEBUG_PANE_ENTRY_AT(store->count));
        if (grown == NULL)
        {
            return DEBUG_PANE_NO_ENTRY;
        }
        store->entry = grown;
        store->capacity = capacity;
    }
    const DebugPaneEntry empty = {0};
    const unsigned int at = store->count;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = store->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .src = &empty, .bytes = sizeof(DebugPaneEntry)});
    store->count += 1u;
    return at;
}

static void debug_pane_text_read(const DebugDebugPaneCtx *args)
{
    const unsigned long long copied = (args->length < args->capacity) ? args->length : (args->capacity - 1ULL);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->store->text, .offset = args->offset, .dst = args->text_out, .bytes = copied});
    }
    args->text_out[copied] = '\0';
}

static void debug_pane_store_empty(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    if (store->entry != NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->entry, g_debug_pane_owner);
    }
    if (store->text != NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->text, g_debug_pane_owner);
    }
    *store = (DebugPaneStore){0};
}

static void debug_pane_status_set(const DebugDebugPaneCtx *args)
{
    // the line is its first bytes where it passes the status' size
    const unsigned long long length =
        (args->length < sizeof(s_debug_pane.status)) ? args->length : (sizeof(s_debug_pane.status) - 1ULL);
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_debug_pane.status, .src = args->text, .bytes = length});
    }
    s_debug_pane.status[length] = '\0';
    s_debug_pane.status_length = length;
    s_debug_pane.status_failed = args->failed;
}

// the string member `name` of `node`, its bytes into `length_out`: NULL where it has none
EMBED_INLINE const char *pane_member(const DebugPaneCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
EMBED_INLINE int pane_number(const DebugPaneCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .value = args->value);
}

// `session` bytes of the session's texts at `size` copied into `body`, a buffer of PATH_MAX_LEN bytes, with an end,
// cut to the buffer; empty with no session texts
EMBED_INLINE void pane_session_text(const DebugPaneCtx *args)
{
    char *const out = (char *)(embed_word)args->body;
    const unsigned long long copied =
        (args->session < PATH_MAX_LEN) ? args->session : (unsigned long long)(PATH_MAX_LEN - 1u);
    if ((s_debug_pane.session_texts != NULL) && (copied != 0ULL))
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = s_debug_pane.session_texts, .offset = args->size, .dst = out, .bytes = copied});
        out[copied] = '\0';
        return;
    }
    out[0] = '\0';
}

static void debug_pane_running_said(const DebugDebugPaneCtx *args)
{
    (void)args;
    char sentence[(2u * PATH_MAX_LEN) + 32u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    // the session's name and tool read out of their cell into this call's bytes, each cut to a path's
    char name[PATH_MAX_LEN];
    char tool[PATH_MAX_LEN];
    EMBED_CALL(pane_session_text, DebugPaneCtx, .size = 0ULL, .session = s_debug_pane.name_length, .body = name);
    EMBED_CALL(pane_session_text, DebugPaneCtx, .size = s_debug_pane.tool_at, .session = s_debug_pane.tool_length,
               .body = tool);
    mmgr_line_put(&line, "Running ");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, " under ");
    mmgr_line_put(&line, tool);
    EMBED_CALL(debug_pane_internal.status_set, DebugDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// the session `session` followed. The code reads its name, tool and language, and whether it steps back, from the
// running sessions into a cell sized to them. None where the list does not hold it
EMBED_INLINE void pane_followed(const DebugPaneCtx *args)
{
    s_debug_pane.session = args->session;
    s_debug_pane.has_session = 1;
    s_debug_pane.paused = 0;
    s_debug_pane.has_thread = 0;
    s_debug_pane.step_back = 0;
    if (s_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = NULL;
    s_debug_pane.name_length = 0ULL;
    s_debug_pane.tool_at = 0ULL;
    s_debug_pane.tool_length = 0ULL;
    s_debug_pane.language_at = 0ULL;
    s_debug_pane.language_length = 0ULL;
    char *const scratch = g_platform_guard->temporary_buf_alloc(PANE_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, PANE_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    s_debug_pane.requests->sessions(&(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg});
    Json json = {0};
    const unsigned int root =
        mmgr_line_ok(&out)
            ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = scratch, .size = out.at, .err_msg = &err_msg, .owner = g_debug_pane_owner)
            : JSON_NONE;
    for (unsigned int at = 0u; root != JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        long long id = 0LL;
        // a session's number is far inside what a signed number counts
        if ((one == JSON_NONE) ||
            (EMBED_CALL(pane_number, DebugPaneCtx, .json = &json, .node = one, .name = "id", .value = &id) &&
             (id == (long long)args->session)))
        {
            unsigned long long name_length = 0ULL;
            unsigned long long tool_length = 0ULL;
            unsigned long long language_length = 0ULL;
            const char *const name = (one != JSON_NONE)
                                         ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "name", .length_out = &name_length)
                                         : NULL;
            const char *const tool = (one != JSON_NONE)
                                         ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "tool", .length_out = &tool_length)
                                         : NULL;
            const char *const language = (one != JSON_NONE)
                                             ? EMBED_CALL(pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                          .name = "language", .length_out = &language_length)
                                             : NULL;
            s_debug_pane.step_back =
                (one != JSON_NONE) &&
                EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = one, .name = "step_back"));
            // the three texts one after another, each with its end, laid out in a cell of this call. The code writes
            // them whole into a movable cell of their size
            const unsigned long long bytes = name_length + tool_length + language_length + 3ULL;
            char *const texts =
                (one != JSON_NONE) ? g_platform_guard->temporary_buf_alloc(bytes, g_debug_pane_owner) : NULL;
            const CarcerMovableEntry *const stored =
                (texts != NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_debug_pane_owner) : NULL;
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
                s_debug_pane.session_texts = stored;
                s_debug_pane.name_length = name_length;
                s_debug_pane.tool_at = name_length + 1ULL;
                s_debug_pane.tool_length = tool_length;
                s_debug_pane.language_at = name_length + tool_length + 2ULL;
                s_debug_pane.language_length = language_length;
            }
            break;
        }
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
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
            return command_line_message(s_reasons[at][1]);
        }
    }
    return args->name;
}

// a stop of the followed session: its thread, the thread's frames, the first chosen, and the status line, Stopped, why
// and where. Also the chosen frame's variables, and an exception's text written to the console
EMBED_INLINE void pane_stopped(const DebugPaneCtx *args)
{
    const Json *const json = args->json;
    long long thread = 0LL;
    s_debug_pane.has_thread =
        EMBED_CALL(pane_number, DebugPaneCtx, .json = json, .node = args->node, .name = "threadId", .value = &thread);
    s_debug_pane.thread = thread;
    s_debug_pane.paused = 1;
    s_debug_pane.frame_at = 0u;
    EMBED_CALL(debug_pane_internal.frames_read, DebugDebugPaneCtx, .root = args->root);
    unsigned long long reason_length = 0ULL;
    const char *const reason = EMBED_CALL(pane_member, DebugPaneCtx, .json = json, .node = args->node, .name = "reason",
                                          .length_out = &reason_length);
    const char *const why = EMBED_CALL(pane_why, DebugPaneCtx, .name = (reason != NULL) ? reason : "pause");
    char sentence[PATH_MAX_LEN + 96u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    mmgr_line_put(&line, "Stopped ");
    mmgr_line_put(&line, why);
    DebugPaneStore *const frames = &s_debug_pane.frames;
    if (frames->count != 0u)
    {
        DebugPaneEntry top;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = frames->entry, .offset = DEBUG_PANE_ENTRY_AT(0u), .dst = &top, .bytes = sizeof(DebugPaneEntry)});
        mmgr_line_put(&line, ", ");
        // the code places a frame with no file by its function, with the text read into this call's bytes
        const int placed = top.second_length != 0ULL;
        char where[PATH_MAX_LEN + 16u];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = frames,
                   .offset = placed ? top.second : top.text, .length = placed ? top.second_length : top.text_length,
                   .text_out = where, .capacity = sizeof(where));
        mmgr_line_put(&line, where);
    }
    EMBED_CALL(debug_pane_internal.status_set, DebugDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
    unsigned long long raised_length = 0ULL;
    const char *const raised = EMBED_CALL(pane_member, DebugPaneCtx, .json = json, .node = args->node, .name = "text",
                                          .length_out = &raised_length);
    if ((reason != NULL) && cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "exception", .cap = 16ULL}) &&
        (raised != NULL))
    {
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = raised, .length = raised_length,
                   .type = DEBUG_LINE_STDERR);
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = DEBUG_LINE_STDERR);
    }
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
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
    unsigned int line_type = DEBUG_LINE_STDOUT;
    if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "stderr", .cap = 16ULL}))
    {
        line_type = DEBUG_LINE_STDERR;
    }
    else if (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "console", .cap = 16ULL}) ||
             cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "important", .cap = 16ULL}))
    {
        line_type = DEBUG_LINE_CONSOLE;
    }
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = output, .length = output_length,
               .type = line_type);
}

// an exit written to the console as the debugger's words: the session's name, ended with exit code, the code
EMBED_INLINE void pane_exited(const DebugPaneCtx *args)
{
    long long code = 0LL;
    const int coded = EMBED_CALL(pane_number, DebugPaneCtx, .json = args->json, .node = args->node, .name = "exitCode",
                                 .value = &code);
    char sentence[PATH_MAX_LEN + 64u];
    VerbaLinea line = {sentence, sizeof(sentence), 0ULL};
    char name[PATH_MAX_LEN];
    const int named = (s_debug_pane.session_texts != NULL) && (s_debug_pane.name_length != 0ULL);
    if (named)
    {
        EMBED_CALL(pane_session_text, DebugPaneCtx, .size = 0ULL, .session = s_debug_pane.name_length, .body = name);
    }
    char number[32];
    VerbaLinea number_line = {number, sizeof(number), 0ULL};
    mmgr_line_decimal_signed(&number_line, code);
    (void)mmgr_line_finish(&number_line);
    command_line_message_put(&(MessageCfg){
        .id = coded ? "debug-pane.exited-code" : "debug-pane.exited-unknown",
        .out = &line,
        .names = (const char *const[]){"name", "code"},
        .values = (const char *const[]){named ? name : command_line_message("debug-pane.program"), number},
        .count = 2u});
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL, .type = DEBUG_LINE_CONSOLE);
}

// the event `event` of session `session` with `size` bytes of `body`, read on the view's thread for the tree at `root`.
// 1 where a row, the bar or the status line changed
EMBED_INLINE int pane_event(const DebugPaneCtx *args)
{
    Json json = {0};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const unsigned int body =
        (args->size != 0ULL)
            ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = args->body, .size = args->size, .err_msg = &err_msg, .owner = g_debug_pane_owner)
            : JSON_NONE;
    const char *const event = args->event;
    // a session's first event follows it while the pane follows none, and a stop in any session follows it
    const int stop = cellul.eq(&(CatenaFinitaCfg){.src = event, .other = "stopped", .cap = 32ULL});
    const int followed = s_debug_pane.has_session && (s_debug_pane.session == args->session);
    const int follows = !followed && (stop || !s_debug_pane.has_session);
    if (follows)
    {
        EMBED_CALL(pane_followed, DebugPaneCtx, .session = args->session);
        EMBED_CALL(debug_pane_internal.running_said, DebugDebugPaneCtx, .root = args->root);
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
        s_debug_pane.paused = 0;
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
        EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
        EMBED_CALL(debug_pane_internal.running_said, DebugDebugPaneCtx, .root = args->root);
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
        EMBED_CALL(debug_pane_internal.ended, DebugDebugPaneCtx, .text = PANE_ENDED,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = PANE_ENDED, .cap = 256ULL}));
        changed = 1;
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
    return changed;
}

// An event that a session's adapter reports, in a movable cell of its own. The adapter's thread pushes it on the ring
// under the next ticket. The adapter waits while the place of the ticket holds the ticket of one lap before. Then
// the view's thread wakes. The code passes over an event that the cells cannot meet, whole
static void pane_emitted(const DebugEventCfg *args)
{
    const char *const event = (args->event != NULL) ? args->event : "";
    const PaneEventHead head = {args->session, cellul.len(&(CatenaFinitaCfg){.src = event, .cap = 64ULL}),
                                (args->body != NULL) ? args->size : 0ULL};
    const unsigned long long bytes = sizeof(head) + head.name_length + 1ULL + head.body_length + 1ULL;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_debug_pane_owner);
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
        (void)g_platform_guard->movable_buf_release(cell, g_debug_pane_owner);
        return;
    }
    const embed_u32 ticket = EMBED_ATOMIC_ADD_32(&s_event_ticket, 1u);
    for (;;)
    {
        const unsigned int seen = EMBED_CALL(wake_internal.wake_read, WakeCtx, .wake = &s_event_wake);
        if (ticket_order_room(&s_events, ticket))
        {
            break;
        }
        EMBED_CALL(wake_internal.wake_wait_seen, WakeCtx, .wake = &s_event_wake, .seen = seen);
    }
    const embed_u64 stamp = EMBED_CALL(embed_ticket_stamp, EmbedTicketStampCfg, ticket_order_epoch(), ticket);
    // Explicit cast carries the token of the cell as the place that the passes enter at, and as the job of the place
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)cell;
    embed_u64 found = 0u;
    (void)EMBED_CALL(embed_ticket_ring_pass_grant, EmbedTicketRingPassGrantCfg, &s_event_turnstiles, address, &s_events,
                     stamp, &found);
    (void)EMBED_CALL(embed_ticket_ring_pass_push, EmbedTicketRingPassPushCfg, &s_event_turnstiles, address, &s_events,
                     stamp, (void *)(embed_word)cell, &found);
    if (s_debug_pane.woken != NULL)
    {
        s_debug_pane.woken();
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
    EMBED_CALL(wake_internal.wake_all, WakeCtx, .wake = &s_event_wake);
    // Explicit cast reads the job of the place as the token of the cell that the adapter pushed
    return (const CarcerMovableEntry *)popped;
}

void debug_pane_begin(const DebugPaneViewCfg *args)
{
    DebugPaneStore *const stores[5] = {&s_debug_pane.frames, &s_debug_pane.variables, &s_debug_pane.console,
                                       &s_debug_pane.watches, &s_debug_pane.flipped};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = stores[at]);
    }
    debug_pane_commands_reset();
    // the events of a session before this one go back unread
    for (const CarcerMovableEntry *cell = pane_event_taken(); cell != NULL; cell = pane_event_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_debug_pane_owner);
    }
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &s_debug_pane.watch_typed, .owner = g_debug_pane_owner);
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &s_debug_pane.console_typed, .owner = g_debug_pane_owner);
    if (s_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = NULL;
    s_debug_pane.view = DEBUG_VIEW_FRAMES;
    s_debug_pane.has_session = 0;
    s_debug_pane.paused = 0;
    s_debug_pane.has_thread = 0;
    s_debug_pane.step_back = 0;
    s_debug_pane.frame_at = 0u;
    s_debug_pane.woken = args->woken;
    s_debug_pane.requests = (args->requests != NULL) ? args->requests : &debug_pane_requests;
    // the opening sentence names the keys that the catalog gives Debug File
    CommandLineItem row;
    const int listed = menus_named(&(MenusCfg){.name = PANE_OPENING_COMMAND, .item = &row});
    char opening[ERR_MSG_MAX_LEN];
    VerbaLinea opening_line = {opening, sizeof(opening), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = "debug-pane.opening",
                      .out = &opening_line,
                      .names = (const char *const[]){"keys"},
                      .values = (const char *const[]){(listed && (row.keys != NULL)) ? row.keys : ""},
                      .count = 1u});
    EMBED_CALL(debug_pane_internal.status_set, DebugDebugPaneCtx, .text = opening,
               .length = mmgr_line_finish(&opening_line));
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
}

DebugSink debug_pane_sink(const DebugPaneViewCfg *args)
{
    (void)args;
    return (DebugSink){pane_emitted, &s_debug_pane};
}

int debug_pane_step(const DebugPaneViewCfg *args)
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
        char *const read = g_platform_guard->temporary_buf_alloc(bytes, g_debug_pane_owner);
        if ((read != NULL) && g_platform_guard->movable_buf_read(
                                  &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = read, .bytes = bytes}))
        {
            changed = EMBED_CALL(pane_event, DebugPaneCtx, .session = head.session, .event = read + sizeof(head),
                                 .body = read + sizeof(head) + head.name_length + 1ULL, .size = head.body_length,
                                 .root = args->root) ||
                      changed;
        }
        g_platform_guard->buf_release(read, g_debug_pane_owner);
        (void)g_platform_guard->movable_buf_release(cell, g_debug_pane_owner);
    }
    return changed;
}

unsigned long long debug_pane_deadline_ms(const DebugPaneViewCfg *args)
{
    // an event that waits at the next ticket that the step pops
    embed_word stamp = 0u;
    return ticket_order_pushed(&s_events, s_event_taken, &stamp) ? args->now_ms : 0ULL;
}

unsigned int debug_pane_displayed(const DebugPaneViewCfg *args)
{
    (void)args;
    return s_debug_pane.view;
}

void debug_pane_view_set(const DebugPaneViewCfg *args)
{
    if (args->view < DEBUG_VIEWS)
    {
        s_debug_pane.view = args->view;
    }
}

const char *debug_pane_label(const DebugPaneViewCfg *args)
{
    const char *const label = (args->view < DEBUG_VIEWS) ? command_line_message(s_labels[args->view]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}

// The Debug pane's rows.
//
// Frames: the call reads the stopped thread's stack once a stop. Each frame holds its function, its file's name and
// line, and its path. The path goes from the tree's top where the file is in the tree.
//
// Variables: each watch evaluated in the chosen frame, then the chosen frame's scopes. The first scope is open until a
// close, and the rest stay shut until an open. Then the variables of each open scope, and under each open variable its
// own, to DEBUG_DEPTH levels. The call reads them again whole as the reader chooses a frame, or as a row opens or
// closes. A row's key is its path of labels. The open set keeps, in byte order for a binary search, the keys whose rows
// are the reverse of how they first show.
//
// Console: a ring of lines over one movable text cell. A piece of output with no line end runs on into the last line of
// its type. Past DEBUG_CONSOLE_LINES lines, the oldest line goes, and its bytes go with the next compaction. The
// call reads every entry and text out of its cell by copy where it uses it.

// the bytes of a scratch that a session's answer goes into, and the max bytes of a row's key. Also the first size of
// the console's text cell, and the notices of the views with no rows of their own
#define ROWS_ANSWER (1ULL << 20u)
#define ROWS_KEY 4096u
#define ROWS_CONSOLE_TEXT 4096ULL
#define ROWS_FRAMES_NONE command_line_message("debug-pane-rows.frames-none")
#define ROWS_FRAMES_RUNNING command_line_message("debug-pane-rows.frames-running")
#define ROWS_VARIABLES_NONE command_line_message("debug-pane-rows.variables-none")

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

// whether `length` bytes of `text` start a path outside any tree: a root, a drive or a share
EMBED_INLINE int rows_absolute(const DebugPaneRowsCtx *args)
{
    // The call reads the top from the first three bytes of the text, with a terminator. The read stays inside the text.
    // A drive with no separator after it is no root
    char head[4] = {0};
    memor.cpy(&(MemoriaCfg){.dst = head, .src = args->text, .bytes = (args->length < 3ULL) ? args->length : 3ULL});
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = head);
    return (top != 0ULL) && (top != 2ULL);
}

static void debug_pane_path_written(const DebugPathWrittenCfg *args)
{
    const char *const root = (const char *)args->context;
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const unsigned long long root_length =
        (root != NULL) ? cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}) : 0ULL;
    int under = (root_length != 0ULL) && (path_length > root_length + 1ULL);
    for (unsigned long long at = 0ULL; under && (at < root_length); at += 1ULL)
    {
        const char path_byte = (args->path[at] == '\\') ? '/' : args->path[at];
        const char root_byte = (root[at] == '\\') ? '/' : root[at];
        under = path_byte == root_byte;
    }
    under = under && ((args->path[root_length] == '/') || (args->path[root_length] == '\\'));
    const unsigned long long from = under ? root_length + 1ULL : 0ULL;
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)(args->path + from), .length = path_length - from);
}

// the string member `name` of `node`, its bytes into `length_out`: NULL where it has none
EMBED_INLINE const char *rows_member(const DebugPaneRowsCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
EMBED_INLINE int rows_number(const DebugPaneRowsCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .value = args->value);
}

// the order of `length` bytes of `text` against the key of the open set's entry `at`: below 0, 0 or above 0; the key
// read into this call's bytes
EMBED_INLINE int rows_key_order(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const flipped = &s_debug_pane.flipped;
    DebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                 .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(DebugPaneEntry)});
    char key[ROWS_KEY];
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = flipped, .offset = entry.text,
               .length = entry.text_length, .text_out = key, .capacity = sizeof(key));
    const unsigned long long shorter = (args->length < entry.text_length) ? args->length : entry.text_length;
    const unsigned long long differs = cellul.diff(
        &(CatenaFinitaCfg){.src = args->text, .cap = (size_t)shorter, .other = key, .other_cap = (size_t)shorter});
    if (differs < shorter)
    {
        // a byte read as unsigned carries its eight bits, the order the keys sort by
        return ((unsigned char)args->text[differs] < (unsigned char)key[differs]) ? -1 : 1;
    }
    if (args->length == entry.text_length)
    {
        return 0;
    }
    return (args->length < entry.text_length) ? -1 : 1;
}

// the first entry of the open set whose key is at least `length` bytes of `text`, by a binary search over the sorted
// keys
EMBED_INLINE unsigned int rows_key_place(const DebugPaneRowsCtx *args)
{
    unsigned int low = 0u;
    unsigned int high = s_debug_pane.flipped.count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = middle) > 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    return low;
}

// whether the key of `length` bytes of `text` is in the open set
EMBED_INLINE int rows_flipped(const DebugPaneRowsCtx *args)
{
    const unsigned int place = EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .text = args->text, .length = args->length);
    return (place < s_debug_pane.flipped.count) &&
           (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = place) == 0);
}

// a row's texts put into the store, with `length` bytes of `text` as its first. The entry is zero but for the text. The
// call returns its place, DEBUG_PANE_NO_ENTRY where the cells cannot meet it, and writes the entry into `entry_out`
EMBED_INLINE unsigned int rows_entry(const DebugPaneRowsCtx *args)
{
    const unsigned int at = EMBED_CALL(debug_pane_internal.entry_put, DebugDebugPaneCtx, .store = args->store);
    if (at == DEBUG_PANE_NO_ENTRY)
    {
        return at;
    }
    DebugPaneEntry *const entry = args->entry_out;
    *entry = (DebugPaneEntry){0};
    entry->text = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store, .text = args->text,
                             .length = args->length);
    entry->text_length = (entry->text != DEBUG_PANE_NONE) ? args->length : 0ULL;
    entry->text = (entry->text != DEBUG_PANE_NONE) ? entry->text : 0ULL;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = args->store->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .src = entry, .bytes = sizeof(DebugPaneEntry)});
    return at;
}

// the key of `length` bytes of `text` put into the open set where it is not there, else taken out. The call takes the
// set's cells anew, to fit the keys left, as one goes
EMBED_INLINE void rows_flip(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const flipped = &s_debug_pane.flipped;
    const unsigned int place = EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .text = args->text, .length = args->length);
    if ((place < flipped->count) &&
        (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .text = args->text, .length = args->length, .at = place) == 0))
    {
        DebugPaneStore left = {0};
        for (unsigned int at = 0u; at < flipped->count; at += 1u)
        {
            if (at == place)
            {
                continue;
            }
            DebugPaneEntry entry;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                         .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                         .dst = &entry,
                                                                         .bytes = sizeof(DebugPaneEntry)});
            char key[ROWS_KEY];
            EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = flipped, .offset = entry.text,
                       .length = entry.text_length, .text_out = key, .capacity = sizeof(key));
            DebugPaneEntry retained;
            if (EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = &left, .text = key, .length = entry.text_length,
                           .entry_out = &retained) == DEBUG_PANE_NO_ENTRY)
            {
                break;
            }
        }
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = flipped);
        *flipped = left;
        return;
    }
    const unsigned long long text = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = flipped,
                                               .text = args->text, .length = args->length);
    const unsigned int last = (text != DEBUG_PANE_NONE)
                                  ? EMBED_CALL(debug_pane_internal.entry_put, DebugDebugPaneCtx, .store = flipped)
                                  : DEBUG_PANE_NO_ENTRY;
    if (last == DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    // the entries from the place on moved up one, from the last down, the new key's entry written at the place
    for (unsigned int at = last; at > place; at -= 1u)
    {
        DebugPaneEntry moved;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                     .offset = DEBUG_PANE_ENTRY_AT(at - 1u),
                                                                     .dst = &moved,
                                                                     .bytes = sizeof(DebugPaneEntry)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = flipped->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .src = &moved, .bytes = sizeof(DebugPaneEntry)});
    }
    DebugPaneEntry entry = {0};
    entry.text = text;
    entry.text_length = args->length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = flipped->entry, .offset = DEBUG_PANE_ENTRY_AT(place), .src = &entry, .bytes = sizeof(DebugPaneEntry)});
}

// the request's answer, `length` bytes of `text`, read into `tree` in a cell sized to it, the caller's to release:
// its root, JSON_NONE where it is not JSON
EMBED_INLINE unsigned int rows_answer_read(const DebugPaneRowsCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->tree,
                      .text = args->text, .size = args->length, .err_msg = &err_msg, .owner = g_debug_pane_owner);
}

// the variables of `reference` put after the store's rows at `depth`. Each key is `length` bytes of `text`, a slash and
// its name. Under each open one go its own, to DEBUG_DEPTH levels
EMBED_INLINE void rows_variables_under(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered = s_debug_pane.requests->variables(
        &(DebugOutCfg){.out = &out, .err_msg = &err_msg, .id = s_debug_pane.session, .reference = args->reference});
    Json json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    for (unsigned int at = 0u; root != JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        if (one == JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        unsigned long long value_length = 0ULL;
        unsigned long long type_length = 0ULL;
        long long reference = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        const char *const value = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "value",
                                             .length_out = &value_length);
        const char *const type = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "type",
                                            .length_out = &type_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put_n(&key_line, args->text, args->length);
        mmgr_line_ch(&key_line, '/');
        mmgr_line_put_n(&key_line, (name != NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        const int opens = reference != 0LL;
        const int open =
            opens && keyed && EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .text = key, .length = key_line.at);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = DEBUG_ROW_VARIABLE;
        entry.depth = args->depth;
        entry.opens = opens ? 1u : 0u;
        entry.open = open ? 1u : 0u;
        entry.reference = reference;
        entry.second = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                                  .text = (value != NULL) ? value : "", .length = value_length);
        entry.second_length = value_length;
        entry.third = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                                 .text = (type != NULL) ? type : "", .length = type_length);
        entry.third_length = type_length;
        entry.key = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store, .text = key,
                               .length = keyed ? key_line.at : 0ULL);
        entry.key_length = keyed ? key_line.at : 0ULL;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                      .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(DebugPaneEntry)});
        if (open && (args->depth < DEBUG_DEPTH))
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .store = args->store, .reference = reference,
                       .depth = args->depth + 1u, .text = key, .length = key_line.at);
        }
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
}

// a watch's row put into the store. Its expression is `length` bytes of `text`, with its end after them. The call
// evaluates it in the frame `reference` where one is `framed`. The row holds its value and type, or why the evaluation
// failed as its value
EMBED_INLINE void rows_watch(const DebugPaneRowsCtx *args)
{
    DebugPaneEntry entry;
    const unsigned int place = EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = args->text,
                                          .length = args->length, .entry_out = &entry);
    if (place == DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    entry.type = DEBUG_ROW_WATCH;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(DebugPaneEntry)});
    if (!args->framed)
    {
        return;
    }
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = s_debug_pane.session,
                                                                               .frame = args->reference,
                                                                               .expression = args->text,
                                                                               .has_frame = 1,
                                                                               .context_text = "watch"});
    Json json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    unsigned long long value_length = 0ULL;
    unsigned long long type_length = 0ULL;
    const char *const value = (root != JSON_NONE)
                                  ? EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = root,
                                               .name = "value", .length_out = &value_length)
                                  : NULL;
    const char *const type = (root != JSON_NONE) ? EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json,
                                                              .node = root, .name = "type", .length_out = &type_length)
                                                 : NULL;
    const int failed = value == NULL;
    const unsigned long long refused = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL;
    entry.failed = failed ? 1u : 0u;
    entry.second = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                              .text = failed ? why : value, .length = failed ? refused : value_length);
    entry.second_length = failed ? refused : value_length;
    entry.third = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                             .text = (type != NULL) ? type : "", .length = type_length);
    entry.third_length = type_length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(DebugPaneEntry)});
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
}

// the chosen frame's scopes put into the store, each open one's variables under it
EMBED_INLINE void rows_scopes(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered = s_debug_pane.requests->scopes(&(DebugOutErrMsgCfg){
        .out = &out, .err_msg = &err_msg, .id = s_debug_pane.session, .frame = args->reference, .has_frame = 1});
    Json json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    for (unsigned int at = 0u; root != JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        if (one == JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        long long reference = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        const int expensive = EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = one, .name = "expensive"));
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, sizeof(key), 0ULL};
        mmgr_line_put(&key_line, "scope:");
        mmgr_line_put_n(&key_line, (name != NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        // the first scope, a frame's own variables, is open until a close. The rest, and one that the adapter reports
        // as slow to read, stay shut until an open
        const int first = (at == 0u) && !expensive;
        const int flipped = keyed && EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .text = key, .length = key_line.at);
        const int opens = reference != 0LL;
        const int open = opens && (first != flipped);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = DEBUG_ROW_SCOPE;
        entry.opens = opens ? 1u : 0u;
        entry.open = open ? 1u : 0u;
        entry.reference = reference;
        entry.key = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store, .text = key,
                               .length = keyed ? key_line.at : 0ULL);
        entry.key_length = keyed ? key_line.at : 0ULL;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                      .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(DebugPaneEntry)});
        if (open)
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .store = args->store, .reference = reference,
                       .depth = 1u, .text = key, .length = key_line.at);
        }
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
}

static void debug_pane_variables_read(const DebugDebugPaneCtx *args)
{
    (void)args;
    DebugPaneStore built = {0};
    const DebugPaneStore *const frames = &s_debug_pane.frames;
    const int framed = s_debug_pane.has_session && s_debug_pane.paused && (s_debug_pane.frame_at < frames->count);
    DebugPaneEntry chosen = {0};
    if (framed)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = frames->entry,
                                .offset = DEBUG_PANE_ENTRY_AT(s_debug_pane.frame_at),
                                .dst = &chosen,
                                .bytes = sizeof(DebugPaneEntry)});
    }
    const long long frame = framed ? chosen.reference : 0LL;
    DebugPaneStore *const watches = &s_debug_pane.watches;
    for (unsigned int at = 0u; at < watches->count; at += 1u)
    {
        DebugPaneEntry watch;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = watches->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .dst = &watch, .bytes = sizeof(DebugPaneEntry)});
        char expression[DEBUG_FIELD_MAX];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = watches, .offset = watch.text,
                   .length = watch.text_length, .text_out = expression, .capacity = sizeof(expression));
        EMBED_CALL(rows_watch, DebugPaneRowsCtx, .store = &built, .text = expression,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = sizeof(expression)}),
                   .reference = frame, .framed = framed);
    }
    if (framed)
    {
        EMBED_CALL(rows_scopes, DebugPaneRowsCtx, .store = &built, .reference = frame);
    }
    EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.variables);
    s_debug_pane.variables = built;
}

static void debug_pane_frames_read(const DebugDebugPaneCtx *args)
{
    EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    Json json = {0};
    // a stop that carries no thread stops the first the adapter lists
    if (!s_debug_pane.has_thread &&
        s_debug_pane.requests->threads(
            &(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = &err_msg, .id = s_debug_pane.session}) &&
        mmgr_line_ok(&out))
    {
        const unsigned int threads =
            EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at);
        long long thread = 0LL;
        s_debug_pane.has_thread = (threads != JSON_NONE) &&
                                  EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json,
                                             .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                                .json_read = &json, .array = threads, .index = 0u),
                                             .name = "id", .value = &thread);
        s_debug_pane.thread = thread;
        g_platform_guard->buf_release(json.node, g_debug_pane_owner);
        json = (Json){0};
        out.at = 0ULL;
    }
    // the tree's root rides the request's context, which the path writer reads and never writes
    const int answered = s_debug_pane.has_thread &&
                         s_debug_pane.requests->stack(&(DebugOutErrMsgIdThreadCfg){.out = &out,
                                                                                   .err_msg = &err_msg,
                                                                                   .id = s_debug_pane.session,
                                                                                   .thread = s_debug_pane.thread,
                                                                                   .named = debug_pane_path_written,
                                                                                   .context = args->root});
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(rows_answer_read, DebugPaneRowsCtx, .tree = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    DebugPaneStore *const frames = &s_debug_pane.frames;
    for (unsigned int at = 0u; root != JSON_NONE; at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        if (one == JSON_NONE)
        {
            break;
        }
        unsigned long long name_length = 0ULL;
        unsigned long long path_length = 0ULL;
        long long id = 0LL;
        long long line = 0LL;
        const char *const name = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "name",
                                            .length_out = &name_length);
        const char *const path = EMBED_CALL(rows_member, DebugPaneRowsCtx, .json = &json, .node = one, .name = "path",
                                            .length_out = &path_length);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "id", .value = &id);
        (void)EMBED_CALL(rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "line", .value = &line);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = frames, .text = (name != NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = DEBUG_ROW_FRAME;
        entry.reference = id;
        // the request writes a line counted from 0 in its low 32 bits
        entry.line = (unsigned int)(line & 0xffffffffLL);
        if (path != NULL)
        {
            // the file's name, the last part of its path, and its line counted from 1
            unsigned long long base = 0ULL;
            for (unsigned long long each = 0ULL; each < path_length; each += 1ULL)
            {
                base = ((path[each] == '/') || (path[each] == '\\')) ? each + 1ULL : base;
            }
            char where[PATH_MAX_LEN + 16u];
            VerbaLinea where_line = {where, sizeof(where), 0ULL};
            mmgr_line_put_n(&where_line, path + base, path_length - base);
            mmgr_line_ch(&where_line, ':');
            mmgr_line_decimal(&where_line, (unsigned long long)entry.line + 1ULL, 1u);
            const unsigned long long where_length = mmgr_line_ok(&where_line) ? where_line.at : 0ULL;
            entry.second = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = frames, .text = where,
                                      .length = where_length);
            entry.second_length = where_length;
            entry.third = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = frames, .text = path,
                                     .length = path_length);
            entry.third_length = path_length;
        }
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = frames->entry,
                                                                      .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = sizeof(DebugPaneEntry)});
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
}

static void debug_pane_ended(const DebugDebugPaneCtx *args)
{
    EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
    if (s_debug_pane.session_texts != NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = NULL;
    s_debug_pane.has_session = 0;
    s_debug_pane.paused = 0;
    s_debug_pane.has_thread = 0;
    s_debug_pane.step_back = 0;
    s_debug_pane.frame_at = 0u;
    EMBED_CALL(debug_pane_internal.status_set, DebugDebugPaneCtx, .text = args->text, .length = args->length);
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
}

// the console's line `at` past its oldest, the segment that far past the ring's front
EMBED_INLINE DebugPaneEntry *rows_console_at(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const console = &s_debug_pane.console;
    size_t front = 0u;
    (void)anularis.seg_front(&(AnularisCfg){.ring = &console->ring, .out_index = &front});
    return &console->ring_entry[MMGR_RING_WRAP(front + args->at, DEBUG_CONSOLE_RING)];
}

// the console's text cell fit to carry `extra` bytes more. Where the lines outgrow the cell, the call copies the live
// lines' texts, in their order, into a new movable cell. The new cell is twice the bytes that they and the extra take.
// The copy goes through a cell of this call, and the call releases the old cell. 1, or 0 where the cells cannot meet it
EMBED_INLINE int rows_console_fit(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const console = &s_debug_pane.console;
    if (console->used + args->extra <= console->size)
    {
        return 1;
    }
    unsigned long long live = 0ULL;
    for (unsigned int at = 0u; at < console->count; at += 1u)
    {
        live += EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = at)->text_length + 1ULL;
    }
    const unsigned long long wanted = (live + args->extra) * 2ULL;
    const unsigned long long size = (wanted > ROWS_CONSOLE_TEXT) ? wanted : ROWS_CONSOLE_TEXT;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(size, g_debug_pane_owner);
    char *const copied =
        (grown != NULL) ? g_platform_guard->temporary_buf_alloc(live + 1ULL, g_debug_pane_owner) : NULL;
    if (copied == NULL)
    {
        if (grown != NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_debug_pane_owner);
        }
        return 0;
    }
    unsigned long long used = 0ULL;
    for (unsigned int at = 0u; at < console->count; at += 1u)
    {
        DebugPaneEntry *const line = EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = at);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = console->text, .offset = line->text, .dst = copied + used, .bytes = line->text_length + 1ULL});
        line->text = used;
        used += line->text_length + 1ULL;
    }
    if (used != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = used});
    }
    g_platform_guard->buf_release(copied, g_debug_pane_owner);
    if (console->text != NULL)
    {
        (void)g_platform_guard->movable_buf_release(console->text, g_debug_pane_owner);
    }
    console->text = grown;
    console->size = size;
    console->used = used;
    return 1;
}

// a line put after the console's last. The ring sits over its segments at the first line. Past DEBUG_CONSOLE_LINES,
// the call releases the oldest line. The line, NULL where the cells cannot meet it
EMBED_INLINE DebugPaneEntry *rows_console_line(const DebugPaneRowsCtx *args)
{
    (void)args;
    DebugPaneStore *const console = &s_debug_pane.console;
    if (console->ring_entry == NULL)
    {
        // the ring borrows its bytes from the console's part of the rings block. Thus they stay fixed, outside the
        // pool, where they punch no hole in the persistent tier
        console->ring_entry =
            (DebugPaneEntry *)(void *)EMBED_CALL(command_line_rings.part, RingsPartCfg, .part = RINGS_DEBUG_CONSOLE);
        console->capacity = DEBUG_CONSOLE_RING;
        (void)anularis.init(&(AnularisCfg){.ring = &console->ring,
                                           .buf = (embed_u8 *)(void *)console->ring_entry,
                                           .capacity = DEBUG_CONSOLE_RING_BYTES,
                                           .segment_count = DEBUG_CONSOLE_RING,
                                           .segment_bytes = sizeof(DebugPaneEntry)});
    }
    if (anularis.seg_inflight(&(AnularisCfg){.ring = &console->ring}) == DEBUG_CONSOLE_LINES)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &console->ring});
    }
    size_t segment = 0u;
    (void)anularis.seg_next(&(AnularisCfg){.ring = &console->ring, .out_index = &segment});
    DebugPaneEntry *const line = &console->ring_entry[segment];
    *line = (DebugPaneEntry){0};
    anularis.seg_publish(&(AnularisCfg){.ring = &console->ring});
    // the lines in flight are at max DEBUG_CONSOLE_LINES, inside an unsigned int
    console->count = (unsigned int)anularis.seg_inflight(&(AnularisCfg){.ring = &console->ring});
    return line;
}

static void debug_pane_line_write(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const console = &s_debug_pane.console;
    const char end = '\0';
    unsigned long long from = 0ULL;
    while (from < args->length)
    {
        // the line's newline found a word at a time
        const unsigned long long stop = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg,
                                                   .text = args->text, .at = from, .size = args->length, .set = "\n");
        const int ended = stop < args->length;
        const unsigned long long piece = stop - from;
        const DebugPaneEntry *const last =
            (console->count != 0u) ? EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = console->count - 1u) : NULL;
        const int runs_on = (last != NULL) && (last->line_type == args->type) && !last->ended;
        if (runs_on)
        {
            // the last line's text is at the end of the cell, its end the cell's last byte used
            if (!EMBED_CALL(rows_console_fit, DebugPaneRowsCtx, .extra = piece))
            {
                return;
            }
            DebugPaneEntry *const line = EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = console->count - 1u);
            if (piece != 0ULL)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = console->text, .offset = console->used - 1ULL, .src = args->text + from, .bytes = piece});
            }
            console->used += piece;
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = console->text, .offset = console->used - 1ULL, .src = &end, .bytes = 1ULL});
            line->text_length += piece;
            line->ended = ended ? 1u : 0u;
        }
        else
        {
            if (!EMBED_CALL(rows_console_fit, DebugPaneRowsCtx, .extra = piece + 1ULL))
            {
                return;
            }
            DebugPaneEntry *const line = EMBED_CALL(rows_console_line, DebugPaneRowsCtx, .extra = 0ULL);
            if (line == NULL)
            {
                return;
            }
            line->type = DEBUG_ROW_LINE;
            line->line_type = args->type;
            line->failed = (args->type == DEBUG_LINE_STDERR) ? 1u : 0u;
            line->text = console->used;
            line->text_length = piece;
            line->ended = ended ? 1u : 0u;
            if (piece != 0ULL)
            {
                (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                    .cell = console->text, .offset = console->used, .src = args->text + from, .bytes = piece});
            }
            (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                .cell = console->text, .offset = console->used + piece, .src = &end, .bytes = 1ULL});
            console->used += piece + 1ULL;
        }
        from = stop + (ended ? 1ULL : 0ULL);
    }
}

// the store a view's rows are in
EMBED_INLINE DebugPaneStore *rows_store(const DebugPaneRowsCtx *args)
{
    switch (args->at)
    {
    case DEBUG_VIEW_FRAMES:
        return &s_debug_pane.frames;
    case DEBUG_VIEW_VARIABLES:
        return &s_debug_pane.variables;
    default:
        return &s_debug_pane.console;
    }
}

unsigned int debug_pane_rows(const DebugPaneViewCfg *args)
{
    const DebugPaneStore *const store = EMBED_CALL(rows_store, DebugPaneRowsCtx, .at = args->view);
    return ((store->count == 0u) && (args->view != DEBUG_VIEW_CONSOLE)) ? 1u : store->count;
}

// the entry of a store positioned into the row: its texts copied out of the store's text cell into the row's own bytes
EMBED_INLINE void rows_positioned(const DebugPaneRowsCtx *args)
{
    const DebugPaneEntry *const entry = args->entry_out;
    DebugPaneRow *const row = args->row;
    row->type = entry->type;
    row->depth = entry->depth;
    row->opens = entry->opens;
    row->open = entry->open;
    row->failed = entry->failed;
    row->line_type = entry->line_type;
    row->line = entry->line;
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->store, .offset = entry->text,
               .length = entry->text_length, .text_out = row->text_copied, .capacity = sizeof(row->text_copied));
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->store, .offset = entry->second,
               .length = entry->second_length, .text_out = row->second_copied, .capacity = sizeof(row->second_copied));
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->store, .offset = entry->third,
               .length = entry->third_length, .text_out = row->third_copied, .capacity = sizeof(row->third_copied));
    row->text = row->text_copied;
    row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text_copied, .cap = sizeof(row->text_copied)});
    row->second = row->second_copied;
    row->second_length = cellul.len(&(CatenaFinitaCfg){.src = row->second_copied, .cap = sizeof(row->second_copied)});
    row->third = row->third_copied;
    row->third_length = cellul.len(&(CatenaFinitaCfg){.src = row->third_copied, .cap = sizeof(row->third_copied)});
}

int debug_pane_row(const DebugPaneViewCfg *args)
{
    DebugPaneStore *const store = EMBED_CALL(rows_store, DebugPaneRowsCtx, .at = args->view);
    DebugPaneRow *const row = args->row;
    *row = (DebugPaneRow){0};
    row->text = "";
    row->second = "";
    row->third = "";
    if ((store->count == 0u) && (args->view != DEBUG_VIEW_CONSOLE) && (args->at == 0u))
    {
        const char *const notice = (args->view == DEBUG_VIEW_VARIABLES) ? ROWS_VARIABLES_NONE
                                   : s_debug_pane.has_session           ? ROWS_FRAMES_RUNNING
                                                                        : ROWS_FRAMES_NONE;
        row->type = DEBUG_ROW_NOTICE;
        row->text = notice;
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = notice, .cap = 64ULL});
        return 1;
    }
    if (args->at >= store->count)
    {
        return 0;
    }
    DebugPaneEntry entry;
    if (args->view == DEBUG_VIEW_CONSOLE)
    {
        entry = *EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = args->at);
    }
    else
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->entry,
                                                                     .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                     .dst = &entry,
                                                                     .bytes = sizeof(DebugPaneEntry)});
    }
    EMBED_CALL(rows_positioned, DebugPaneRowsCtx, .store = store, .entry_out = &entry, .row = row);
    row->current = (args->view == DEBUG_VIEW_FRAMES) && (args->at == s_debug_pane.frame_at);
    return 1;
}

int debug_pane_toggle(const DebugPaneViewCfg *args)
{
    DebugPaneStore *const variables = &s_debug_pane.variables;
    if ((args->view != DEBUG_VIEW_VARIABLES) || (args->at >= variables->count))
    {
        return 0;
    }
    DebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = variables->entry,
                                                                 .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(DebugPaneEntry)});
    if (entry.type == DEBUG_ROW_WATCH)
    {
        // the watches are first, the row's place the watch's
        DebugPaneStore *const watches = &s_debug_pane.watches;
        DebugPaneStore left = {0};
        for (unsigned int at = 0u; at < watches->count; at += 1u)
        {
            if (at == args->at)
            {
                continue;
            }
            DebugPaneEntry watch;
            (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = watches->entry,
                                                                         .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                         .dst = &watch,
                                                                         .bytes = sizeof(DebugPaneEntry)});
            char expression[DEBUG_FIELD_MAX];
            EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = watches, .offset = watch.text,
                       .length = watch.text_length, .text_out = expression, .capacity = sizeof(expression));
            DebugPaneEntry retained;
            (void)EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = &left, .text = expression,
                             .length = cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = sizeof(expression)}),
                             .entry_out = &retained);
        }
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = watches);
        *watches = left;
    }
    else if (entry.opens && (entry.key_length != 0ULL))
    {
        char key[ROWS_KEY];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = variables, .offset = entry.key,
                   .length = entry.key_length, .text_out = key, .capacity = sizeof(key));
        EMBED_CALL(rows_flip, DebugPaneRowsCtx, .text = key,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = sizeof(key)}));
    }
    else
    {
        return 0;
    }
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
    return 1;
}

int debug_pane_press(const DebugPaneViewCfg *args)
{
    DebugPaneStore *const frames = &s_debug_pane.frames;
    if ((args->view != DEBUG_VIEW_FRAMES) || (args->at >= frames->count))
    {
        return 0;
    }
    s_debug_pane.frame_at = args->at;
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
    DebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                 .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = sizeof(DebugPaneEntry)});
    // the path outlives the call, read into the pane's own bytes
    static char s_pressed_path[PATH_MAX_LEN];
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = frames, .offset = entry.third,
               .length = entry.third_length, .text_out = s_pressed_path, .capacity = sizeof(s_pressed_path));
    if ((entry.third_length == 0ULL) ||
        EMBED_CALL(rows_absolute, DebugPaneRowsCtx, .text = s_pressed_path, .length = entry.third_length))
    {
        return 0;
    }
    *args->open_out = (DebugPaneOpen){s_pressed_path, entry.line, 1};
    return 1;
}

// The Debug pane's bar and field. These are the bar's steps, each with the state that it acts in:
//
// - Continue and the steps forward, while the followed session waits at a stop.
// - Pause, while it runs.
// - the steps backward, while it waits at a stop and steps back. They show only for a session that steps back.
// - Restart, once the pane holds a start.
// - Stop, while the pane follows a session.
//
// Each runs on the stopped thread, and a Python session's Step Into goes through the step across. The field takes a
// watch's expression in Variables, and an expression to evaluate in the chosen frame in Console.

// what a step needs to act: the session stopped, running, stopped and stepping back, a start remembered, or followed
#define BAR_PAUSED 0u
#define BAR_RUNNING 1u
#define BAR_BACK 2u
#define BAR_LAST 3u
#define BAR_SESSION 4u

// the bytes of a scratch that an evaluation's answer goes into, and the sentence of an evaluation with no session.
// Last, the placeholders of the fields
#define BAR_ANSWER (1ULL << 20u)
#define BAR_NONE command_line_message("debug-pane-commands.nothing-debugged")
#define BAR_WATCH command_line_message("debug-pane-bar.watch")
#define BAR_EVALUATE command_line_message("debug-pane-bar.evaluate")
#define BAR_ENDED command_line_message("debug-pane.ended")

// A step: its command as the catalog lists it, and what it needs to act. Also the request it sends, NULL for Restart
// and Stop. The step's label and keys are its catalog row's
typedef struct
{
    const char *command;
    unsigned int need;
    const char *how;
} BarStep;

static const BarStep s_steps[DEBUG_STEPS] = {
    {"continue", BAR_PAUSED, "continue"},
    {"pause", BAR_RUNNING, "pause"},
    {"step-over", BAR_PAUSED, "next"},
    {"step-into", BAR_PAUSED, "stepIn"},
    {"step-out", BAR_PAUSED, "stepOut"},
    {"step-back", BAR_BACK, "stepBack"},
    {"reverse-continue", BAR_BACK, "reverseContinue"},
    {"restart-debug", BAR_LAST, NULL},
    {"stop-debug", BAR_SESSION, NULL},
};

typedef struct
{
    const char *text;
    unsigned long long length;
    const char *root;
} DebugPaneBarCtx;

static void debug_pane_bar_settle(const DebugDebugPaneCtx *args)
{
    (void)args;
    const int session = s_debug_pane.has_session;
    const int paused = session && s_debug_pane.paused;
    const int back = paused && s_debug_pane.step_back;
    for (unsigned int at = 0u; at < DEBUG_STEPS; at += 1u)
    {
        int enabled = 0;
        switch (s_steps[at].need)
        {
        case BAR_PAUSED:
            enabled = paused;
            break;
        case BAR_RUNNING:
            enabled = session && !paused;
            break;
        case BAR_BACK:
            enabled = back;
            break;
        case BAR_SESSION:
            enabled = session;
            break;
        case BAR_LAST:
            enabled = s_debug_pane.start[0] != '\0';
            break;
        default:
            enabled = 0;
            break;
        }
        s_debug_pane.enabled[at] = enabled ? 1u : 0u;
        // the steps backward show only for a session that takes them
        s_debug_pane.displayed[at] = ((s_steps[at].need != BAR_BACK) || (session && s_debug_pane.step_back)) ? 1u : 0u;
    }
}

int debug_pane_item(const DebugPaneBarCfg *args)
{
    if (args->at >= DEBUG_STEPS)
    {
        return 0;
    }
    const BarStep *const step = &s_steps[args->at];
    // the label and the keys of the step's row in the catalog, which every way to the command shares
    CommandLineItem row;
    const int listed = menus_named(&(MenusCfg){.name = step->command, .item = &row});
    const char *const label = (listed && (row.label != NULL)) ? command_line_message(row.label) : step->command;
    *args->item = (DebugBarItem){step->command,
                                 label,
                                 cellul.len(&(CatenaFinitaCfg){.src = label, .cap = LABEL_MAX_LEN}),
                                 step->command,
                                 (listed && (row.keys != NULL)) ? row.keys : "",
                                 s_debug_pane.enabled[args->at],
                                 s_debug_pane.displayed[args->at]};
    return 1;
}

// the request's refusal, `length` bytes of `text`, written to the console as an error line
EMBED_INLINE void bar_refused(const DebugPaneBarCtx *args)
{
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = args->text, .length = args->length,
               .type = DEBUG_LINE_STDERR);
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL,
               .type = DEBUG_LINE_STDERR);
}

// whether the session followed is a Python one, whose Step Into goes through the step across
EMBED_INLINE int bar_python(const DebugPaneBarCtx *args)
{
    (void)args;
    return (s_debug_pane.session_texts != NULL) && (s_debug_pane.language_length == 6ULL) &&
           (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = s_debug_pane.session_texts,
                                                                      .offset = s_debug_pane.language_at,
                                                                      .src = "python",
                                                                      .bytes = 7ULL}) == 0);
}

int debug_pane_run(const DebugPaneBarCfg *args)
{
    if ((args->at >= DEBUG_STEPS) || !s_debug_pane.enabled[args->at])
    {
        return 0;
    }
    const BarStep *const step = &s_steps[args->at];
    if (args->at == DEBUG_STEP_STOP)
    {
        s_debug_pane.requests->stop(&(DebugCfg){.id = s_debug_pane.session});
        EMBED_CALL(debug_pane_internal.ended, DebugDebugPaneCtx, .text = BAR_ENDED,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = BAR_ENDED, .cap = 256ULL}), .root = args->root);
        EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
        return 1;
    }
    if (step->how == NULL)
    {
        return 0;
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    if (!s_debug_pane.has_thread && (args->at == DEBUG_STEP_PAUSE))
    {
        // a program that did not stop yet pauses on the first thread that the adapter lists
        char *const scratch = g_platform_guard->temporary_buf_alloc(BAR_ANSWER, g_debug_pane_owner);
        VerbaLinea threads_out = {scratch, (scratch != NULL) ? BAR_ANSWER : 0ULL, 0ULL};
        Json json = {0};
        const unsigned int threads =
            ((scratch != NULL) &&
             s_debug_pane.requests->threads(
                 &(DebugOutErrMsgIdStepCfg){.out = &threads_out, .err_msg = &err_msg, .id = s_debug_pane.session}) &&
             mmgr_line_ok(&threads_out))
                ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                             .text = scratch, .size = threads_out.at, .err_msg = &err_msg, .owner = g_debug_pane_owner)
                : JSON_NONE;
        long long thread = 0LL;
        s_debug_pane.has_thread =
            (threads != JSON_NONE) &&
            EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = &json, .array = threads, .index = 0u),
                                          .name = "id"),
                       .value = &thread);
        s_debug_pane.thread = thread;
        g_platform_guard->buf_release(json.node, g_debug_pane_owner);
        g_platform_guard->buf_release(scratch, g_debug_pane_owner);
        if (!s_debug_pane.has_thread)
        {
            return 0;
        }
    }
    const int across = (args->at == DEBUG_STEP_INTO) && EMBED_CALL(bar_python, DebugPaneBarCtx, .root = args->root);
    const int stepped =
        across ? s_debug_pane.requests->step_across(&(DebugRootOutErrMsgCfg){.root = args->root,
                                                                             .out = &out,
                                                                             .err_msg = &err_msg,
                                                                             .id = s_debug_pane.session,
                                                                             .thread = s_debug_pane.thread})
               : s_debug_pane.requests->step(&(DebugOutErrMsgIdThreadHowCfg){.out = &out,
                                                                             .err_msg = &err_msg,
                                                                             .id = s_debug_pane.session,
                                                                             .thread = s_debug_pane.thread,
                                                                             .how = step->how});
    if (!stepped)
    {
        EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why, .length = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return 0;
    }
    if (args->at != DEBUG_STEP_PAUSE)
    {
        // the program runs on: its frames go until it stops again
        s_debug_pane.paused = 0;
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
        EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
        EMBED_CALL(debug_pane_internal.running_said, DebugDebugPaneCtx, .root = args->root);
    }
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
    return 1;
}

unsigned int debug_pane_named(const DebugPaneBarCfg *args)
{
    unsigned int at = 0u;
    while ((at < DEBUG_STEPS) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_steps[at].command, .other = args->name, .cap = LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    return at;
}

int debug_pane_step_run(const DebugPaneBarCfg *args)
{
    const unsigned int at = EMBED_CALL(debug_pane_named, DebugPaneBarCfg, .name = args->name);
    if ((at < DEBUG_STEPS) && s_debug_pane.enabled[at])
    {
        return EMBED_CALL(debug_pane_run, DebugPaneBarCfg, .root = args->root, .at = at);
    }
    // Why the step cannot act now. With no session followed the debugger has no program, and Restart has no start. A
    // step backward needs a recorded run that waits at a stop, and a step forward needs a stop. Pause, on a session
    // that waits at a stop, gives the status line that tells where it stopped
    const int session = s_debug_pane.has_session;
    const unsigned int need = (at < DEBUG_STEPS) ? s_steps[at].need : BAR_SESSION;
    const char *const why =
        (!session || (need == BAR_LAST))
            ? BAR_NONE
            : ((need == BAR_BACK) ? command_line_message("debug-pane-commands.step-back-run-backward")
                                  : ((need == BAR_PAUSED) ? command_line_message("debug-pane-commands.program-runs")
                                                          : s_debug_pane.status));
    EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why,
               .length = cellul.len(&(CatenaFinitaCfg){.src = why, .cap = ERR_MSG_MAX_LEN}));
    return 0;
}

void debug_pane_started(const DebugPaneBarCfg *args)
{
    VerbaLinea start = {s_debug_pane.start, sizeof(s_debug_pane.start), 0ULL};
    mmgr_line_put(&start, args->start);
    // a start longer than the pane keeps is no start for Restart
    s_debug_pane.start[(mmgr_line_finish(&start) != 0ULL) ? start.at : 0ULL] = '\0';
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
}

const char *debug_pane_start(const DebugPaneBarCfg *args)
{
    (void)args;
    return s_debug_pane.start;
}

void debug_pane_status(const DebugPaneBarCfg *args)
{
    *args->status_out = (DebugPaneStatus){s_debug_pane.status, s_debug_pane.status_length, s_debug_pane.status_failed};
}

// the field's text of the view displayed, NULL where the view has no field
EMBED_INLINE Typed *bar_typed(const DebugPaneBarCtx *args)
{
    (void)args;
    switch (s_debug_pane.view)
    {
    case DEBUG_VIEW_VARIABLES:
        return &s_debug_pane.watch_typed;
    case DEBUG_VIEW_CONSOLE:
        return &s_debug_pane.console_typed;
    default:
        return NULL;
    }
}

void debug_pane_field(const DebugPaneInputCfg *args)
{
    const Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    const char *const placeholder = (s_debug_pane.view == DEBUG_VIEW_VARIABLES) ? BAR_WATCH
                                    : (typed != NULL)                           ? BAR_EVALUATE
                                                                                : "";
    // the field's text copied out of the typed text's cell into the bar's own buffer, which the caller reads before the
    // next field read
    static char s_field_text[DEBUG_FIELD_MAX];
    const unsigned long long length = (typed != NULL)
                                          ? EMBED_CALL(text_typed.copy, TypedCfg, .typed_read = typed,
                                                       .dst = s_field_text, .capacity = sizeof(s_field_text))
                                          : 0ULL;
    s_field_text[length] = '\0';
    *args->field_out =
        (DebugPaneField){s_field_text, length, placeholder,
                         cellul.len(&(CatenaFinitaCfg){.src = placeholder, .cap = 64ULL}), typed != NULL};
}

void debug_pane_type(const DebugPaneInputCfg *args)
{
    Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == NULL)
    {
        return;
    }
    EMBED_CALL(text_typed.put, TypedCfg, .typed = typed, .text = args->text, .size = args->size, .max = DEBUG_FIELD_MAX,
               .owner = g_debug_pane_owner);
}

// an expression evaluated in the chosen frame, or with no frame where the session runs, and written to the console. The
// expression goes as an input line, then its value as a result line, or the refusal as an error line. Where the session
// waits at a stop, the call reads the variables again
EMBED_INLINE void bar_evaluated(const DebugPaneBarCtx *args)
{
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "> ", .length = 2ULL,
               .type = DEBUG_LINE_INPUT);
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = args->text, .length = args->length,
               .type = DEBUG_LINE_INPUT);
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL,
               .type = DEBUG_LINE_INPUT);
    if (!s_debug_pane.has_session)
    {
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = BAR_NONE,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = BAR_NONE, .cap = ERR_MSG_MAX_LEN}),
                   .type = DEBUG_LINE_STDERR);
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = DEBUG_LINE_STDERR);
        return;
    }
    const DebugPaneStore *const frames = &s_debug_pane.frames;
    const int framed = s_debug_pane.paused && (s_debug_pane.frame_at < frames->count);
    char *const scratch = g_platform_guard->temporary_buf_alloc(BAR_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, BAR_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    DebugPaneEntry chosen = {0};
    if (framed)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = frames->entry,
                                .offset = DEBUG_PANE_ENTRY_AT(s_debug_pane.frame_at),
                                .dst = &chosen,
                                .bytes = sizeof(DebugPaneEntry)});
    }
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = s_debug_pane.session,
                                                                               .frame = framed ? chosen.reference : 0LL,
                                                                               .expression = args->text,
                                                                               .has_frame = framed,
                                                                               .context_text = "repl"});
    Json json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = scratch, .size = out.at, .err_msg = &err_msg, .owner = g_debug_pane_owner)
            : JSON_NONE;
    unsigned long long value_length = 0ULL;
    const char *const value =
        (root != JSON_NONE) ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = root, .name = "value"),
                                         .length_pointer = &value_length)
                            : NULL;
    if (value != NULL)
    {
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = value, .length = value_length,
                   .type = DEBUG_LINE_RESULT);
        EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = DEBUG_LINE_RESULT);
    }
    else
    {
        EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why, .length = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (s_debug_pane.paused)
    {
        EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
    }
}

// the field's text, its blanks at either end let go, put as a watch after the watches, the variables read again
EMBED_INLINE void bar_watched(const DebugPaneBarCtx *args)
{
    DebugPaneStore *const watches = &s_debug_pane.watches;
    const unsigned int at = EMBED_CALL(debug_pane_internal.entry_put, DebugDebugPaneCtx, .store = watches);
    if (at == DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    const unsigned long long text = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = watches,
                                               .text = args->text, .length = args->length);
    if (text == DEBUG_PANE_NONE)
    {
        watches->count -= 1u;
        return;
    }
    DebugPaneEntry entry = {0};
    entry.type = DEBUG_ROW_WATCH;
    entry.text = text;
    entry.text_length = args->length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = watches->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .src = &entry, .bytes = sizeof(DebugPaneEntry)});
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
}

int debug_pane_key(const DebugPaneInputCfg *args)
{
    Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == NULL)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        EMBED_CALL(text_typed.erase, TypedCfg, .typed = typed, .owner = g_debug_pane_owner);
        return 1;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        return 0;
    }
    // the text copied out of the typed text's cell, with its blanks at either end let go, and its end after it
    char bytes[DEBUG_FIELD_MAX];
    unsigned long long first = 0ULL;
    unsigned long long last =
        EMBED_CALL(text_typed.copy, TypedCfg, .typed = typed, .dst = bytes, .capacity = sizeof(bytes));
    if (first < last)
    {
        first += cellul.span(&(CatenaFinitaCfg){.src = &bytes[first], .cap = last - first, .other = " \t"});
    }
    last -= cellul.span_last(&(CatenaFinitaCfg){.src = &bytes[first], .cap = last - first, .other = " \t"});
    if (last == first)
    {
        return 1;
    }
    char expression[DEBUG_FIELD_MAX];
    const unsigned long long length = last - first;
    memor.cpy(&(MemoriaCfg){.dst = expression, .src = bytes + first, .bytes = length});
    expression[length] = '\0';
    EMBED_CALL(text_typed.release, TypedCfg, .typed = typed, .owner = g_debug_pane_owner);
    if (s_debug_pane.view == DEBUG_VIEW_VARIABLES)
    {
        EMBED_CALL(bar_watched, DebugPaneBarCtx, .text = expression, .length = length, .root = args->root);
    }
    else
    {
        EMBED_CALL(bar_evaluated, DebugPaneBarCtx, .text = expression, .length = length, .root = args->root);
    }
    return 1;
}

// The Run menu's and the Variables menu's commands that act on the followed session. Each writes
// what it did, or why it did not, to the console.
//
// - Step Back and Reverse act as the bar's steps do.
// - Toggle Exception Breakpoints adds a filter of the adapter's to the set, or takes it out, and sends the set.
// - Stepping sets whether a step stays in the reader's own code, and the patterns of the files that it skips. They act
//   from the next start.
// - View Binary Data writes the bytes at an address, and Add Data Breakpoint at Address stops where they change.
// - Open Disassembly View writes the code of the chosen frame, or of a Python file's line with no session.
// - Retain Value keeps a variable's value, and Compare with Retained writes it beside the value now.
// - Break on Value Change, View Binary Data and Values Through the Run act on a variable by its name.

// the bytes of a scratch that an answer goes into, the bytes that a memory view reads, and the bytes of a row of it.
// Then the instructions that a view of code reads, and how many come before the frame's own. Then the bytes that a
// memory stop watches where the words name no count
#define COMMANDS_ANSWER (1ULL << 20u)
#define COMMANDS_MEMORY_BYTES 256ULL
#define COMMANDS_ROW_BYTES 16u
#define COMMANDS_INSTRUCTIONS 32LL
#define COMMANDS_INSTRUCTIONS_BEFORE 8LL
#define COMMANDS_WATCH_BYTES 8ULL
// the max values that Retain Value keeps, and the max patterns of the files that a step skips
#define COMMANDS_RETAINED 16u
#define COMMANDS_SKIPS 16u

#define COMMANDS_NONE command_line_message("debug-pane-commands.nothing-debugged")
#define COMMANDS_RUNNING command_line_message("debug-pane-commands.program-runs")

// A value kept: the variable's name and its value as the adapter wrote it
typedef struct
{
    char name[NAME_MAX_LEN];
    char value[DEBUG_ROW_TEXT];
} CommandsRetained;

// What the commands keep across sessions. The exceptions that a session stops on, and how many. Whether a step stays in
// the reader's own code, the patterns of the files that a step skips, and how many. The values kept, and how many
typedef struct
{
    char exception[CLI_DEBUG_FILTERS][NAME_MAX_LEN];
    unsigned int exceptions;
    int others_too;
    char skip[COMMANDS_SKIPS][NAME_MAX_LEN];
    unsigned int skips;
    CommandsRetained retained[COMMANDS_RETAINED];
    unsigned int retained_count;
} CommandsState;
static CommandsState s_commands;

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
} CommandsCtx;

// `text` with a line end after it written to the console as `type`
EMBED_INLINE void commands_said(const CommandsCtx *args)
{
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = args->text,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = DEBUG_ROW_TEXT}), .type = args->type);
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL, .type = args->type);
}

// the command and its words written to the console as an input line, as the field's evaluations are
EMBED_INLINE void commands_asked(const CommandsCtx *args)
{
    char text[DEBUG_ROW_TEXT];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, "> ");
    mmgr_line_put(&line, args->name);
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_INPUT);
}

// the refusal `text` written as an error line: 0
EMBED_INLINE int commands_refused(const CommandsCtx *args)
{
    EMBED_CALL(commands_said, CommandsCtx, .text = args->text, .type = DEBUG_LINE_STDERR);
    return 0;
}

// the error of a request, else `text`, written as an error line: 0
EMBED_INLINE int commands_failed(const CommandsCtx *args)
{
    const unsigned long long length = mmgr_line_finish(args->out);
    return EMBED_CALL(commands_refused, CommandsCtx, .text = (length != 0ULL) ? args->out->out : args->text);
}

// whether the pane follows a session that waits at a stop. Where it does not, the reason goes to the console
EMBED_INLINE int commands_paused(const CommandsCtx *args)
{
    (void)args;
    if (!s_debug_pane.has_session)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .text = COMMANDS_NONE);
    }
    if (!s_debug_pane.paused)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .text = COMMANDS_RUNNING);
    }
    return 1;
}

// the frame `at`'s entry into `entry_out`, and whether the pane holds one
EMBED_INLINE int commands_frame(const CommandsCtx *args)
{
    const DebugPaneStore *const frames = &s_debug_pane.frames;
    if (args->at >= frames->count)
    {
        return 0;
    }
    return g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                  .dst = args->entry_out,
                                                                  .bytes = sizeof(DebugPaneEntry)});
}

// a number of `text`, decimal or with a 0x before it, into `reference_out`. 1, or 0 where the text is no number
EMBED_INLINE int commands_number(const CommandsCtx *args)
{
    const char *end = args->text;
    const unsigned long long value = cellul.to_ulong_in(&(TransfiguroCfg){.src = args->text, .end = &end, .base = 0u});
    // a count of bytes or a frame's place is far inside a long long
    *args->reference_out = (long long)value;
    return (end != args->text) && (*end == '\0');
}

// the answer of `length` bytes at `text` read as JSON into the tree `out` holds. Its root, JSON_NONE where it is no
// JSON
EMBED_INLINE unsigned int commands_answer_read(const CommandsCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = (Json *)args->json,
                      .text = args->text, .size = args->length, .err_msg = &err_msg, .owner = g_debug_pane_owner);
}

// the string member `name` of `node` of `json` copied into `value_out` of `capacity` bytes. 1, or 0 where it has none
EMBED_INLINE int commands_member(const CommandsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    if ((text == NULL) || (length >= args->capacity))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->value_out, .src = text, .bytes = length});
    args->value_out[length] = '\0';
    return 1;
}

// `name` evaluated in the chosen frame. Its value goes into `value_out`, and the address of its bytes into `path` where
// that is not NULL, empty where it has none. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_evaluated(const CommandsCtx *args)
{
    DebugPaneEntry chosen = {0};
    const int framed = EMBED_CALL(commands_frame, CommandsCtx, .at = s_debug_pane.frame_at, .entry_out = &chosen);
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = s_debug_pane.session,
                                                                               .frame = chosen.reference,
                                                                               .expression = args->name,
                                                                               .has_frame = framed,
                                                                               .context_text = "hover"});
    Json json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    const int valued =
        (root != JSON_NONE) && EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "value",
                                          .value_out = args->value_out, .capacity = args->capacity);
    if (valued && (args->path != NULL) &&
        !EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "memory",
                    .value_out = args->path, .capacity = NAME_MAX_LEN))
    {
        args->path[0] = '\0';
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!valued)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-cannot-evaluate-name"));
    }
    return 1;
}

// the `count` bytes at the address `text` written to the console, a row of COMMANDS_ROW_BYTES a line with its address
EMBED_INLINE int commands_memory(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int read =
        s_debug_pane.requests->memory(&(DebugOutErrMsgIdReferenceOffsetCfg){.out = &out,
                                                                            .err_msg = &err_msg,
                                                                            .id = s_debug_pane.session,
                                                                            .reference_text = args->text,
                                                                            .offset = 0LL,
                                                                            .count = COMMANDS_MEMORY_BYTES});
    Json json = {0};
    const unsigned int root =
        (read && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    long long base = 0LL;
    char address[NAME_MAX_LEN];
    const int addressed = (root != JSON_NONE) &&
                          EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = root, .name = "address",
                                     .value_out = address, .capacity = sizeof(address)) &&
                          EMBED_CALL(commands_number, CommandsCtx, .text = address, .reference_out = &base);
    const unsigned int bytes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "bytes");
    unsigned int at = 0u;
    char text[DEBUG_ROW_TEXT];
    VerbaLinea line = {text, sizeof(text), 0ULL};
    for (; (root != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = &json, .array = bytes, .index = at) != JSON_NONE);
         at += 1u)
    {
        if ((at % COMMANDS_ROW_BYTES) == 0u)
        {
            line.at = 0ULL;
            mmgr_line_put(&line, "0x");
            // an address is the bits of the place in memory
            mmgr_line_hex(&line, (unsigned long long)base + at, 16u);
            mmgr_line_ch(&line, ' ');
        }
        unsigned long long value = 0ULL;
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = &json,
                         .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = bytes, .index = at),
                         .value_u64s = &value);
        mmgr_line_ch(&line, ' ');
        mmgr_line_hex(&line, value & 0xffULL, 2u);
        if ((at % COMMANDS_ROW_BYTES) == (COMMANDS_ROW_BYTES - 1u))
        {
            (void)mmgr_line_finish(&line);
            EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
        }
    }
    if ((at % COMMANDS_ROW_BYTES) != 0u)
    {
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!addressed || (at == 0u))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-reads-no-memory"));
    }
    return 1;
}

// each instruction of the array of the answer at `text`, `length` bytes, written as its address and its text. Where
// the answer holds the name of its function first, that goes first. 1, or 0 where the answer holds none
EMBED_INLINE int commands_code_written(const CommandsCtx *args)
{
    Json json = {0};
    const unsigned int root =
        EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = args->text, .length = args->length);
    unsigned int listed = root;
    char text[DEBUG_ROW_TEXT];
    // a Python function's bytecode is its name, then its instructions
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &json,
                   .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                      .array = root, .index = 0u),
                   .type = CFG_JSON_STRING))
    {
        unsigned long long length = 0ULL;
        const char *const name =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                          .array = root, .index = 0u),
                       .length_pointer = &length);
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put_n(&line, name, length);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_CONSOLE);
        listed = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json, .array = root,
                            .index = 1u);
    }
    unsigned int at = 0u;
    for (; (root != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = &json, .array = listed, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = listed, .index = at);
        char address[NAME_MAX_LEN];
        char instruction[NAME_MAX_LEN * 4u];
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "address",
                        .value_out = address, .capacity = sizeof(address)))
        {
            address[0] = '\0';
        }
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "text",
                        .value_out = instruction, .capacity = sizeof(instruction)))
        {
            instruction[0] = '\0';
        }
        VerbaLinea line = {text, sizeof(text), 0ULL};
        mmgr_line_put(&line, address);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, instruction);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    return at != 0u;
}

// The code of the frame `at` of the stopped thread. For a Python file, that is the bytecode of its line. Else it is the
// instructions about the place that it runs. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_frame_code(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    // the stack read again for the place each frame runs at, which the rows do not keep
    const int stacked = s_debug_pane.has_thread &&
                        s_debug_pane.requests->stack(&(DebugOutErrMsgIdThreadCfg){.out = &out,
                                                                                  .err_msg = &err_msg,
                                                                                  .id = s_debug_pane.session,
                                                                                  .thread = s_debug_pane.thread,
                                                                                  .named = debug_pane_path_written,
                                                                                  .context = args->root}) &&
                        mmgr_line_ok(&out);
    Json json = {0};
    const unsigned int root =
        stacked ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
                : JSON_NONE;
    const unsigned int frame = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                          .array = root, .index = args->at);
    char path[PATH_MAX_LEN];
    char place[NAME_MAX_LEN];
    long long line = 0LL;
    const int pathed = (frame != JSON_NONE) && EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = frame,
                                                          .name = "path", .value_out = path, .capacity = sizeof(path));
    const int placed = (frame != JSON_NONE) && EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = frame,
                                                          .name = "ip", .value_out = place, .capacity = sizeof(place));
    (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = frame, .name = "line"),
                     .value = &line);
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    out.at = 0ULL;
    err_msg.at = 0ULL;
    const unsigned long long path_length =
        pathed ? cellul.len(&(CatenaFinitaCfg){.src = path, .cap = sizeof(path)}) : 0ULL;
    const int python = (path_length > 3ULL) &&
                       cellul.eq(&(CatenaFinitaCfg){.src = path + path_length - 3ULL, .other = ".py", .cap = 4ULL});
    int answered = 0;
    if (python)
    {
        // a frame's line counts from 1, and the bytecode's from 0
        answered =
            s_debug_pane.requests->bytecode(&(DebugRootOutCfg){.root = args->root,
                                                               .out = &out,
                                                               .err_msg = &err_msg,
                                                               .path = path,
                                                               .line = (line > 0LL) ? (unsigned int)(line - 1LL) : 0u});
    }
    else if (placed)
    {
        answered =
            s_debug_pane.requests->instructions(&(DebugOutErrMsgIdReferenceCfg){.out = &out,
                                                                                .err_msg = &err_msg,
                                                                                .id = s_debug_pane.session,
                                                                                .reference_text = place,
                                                                                .offset = -COMMANDS_INSTRUCTIONS_BEFORE,
                                                                                .count_i64 = COMMANDS_INSTRUCTIONS});
    }
    const int written = answered && mmgr_line_ok(&out) &&
                        EMBED_CALL(commands_code_written, CommandsCtx, .text = scratch, .length = out.at);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!written)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-gives-no-code"));
    }
    return 1;
}

// the place of the variable `name` in the store of Variables, and the reference of the scope or variable that holds
// it into `reference_out`. DEBUG_PANE_NO_ENTRY where no variable shows by that name
EMBED_INLINE unsigned int commands_variable(const CommandsCtx *args)
{
    const DebugPaneStore *const store = &s_debug_pane.variables;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    long long holder = 0LL;
    for (unsigned int at = 0u; at < store->count; at += 1u)
    {
        DebugPaneEntry entry;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = store->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .dst = &entry, .bytes = sizeof(entry)});
        // a row of depth 0 holds the variables at depth 1 under it, and so down: the last row above at each depth
        if (entry.type == DEBUG_ROW_SCOPE)
        {
            holder = entry.reference;
        }
        if ((entry.type != DEBUG_ROW_VARIABLE) || (entry.text_length != length))
        {
            continue;
        }
        char text[NAME_MAX_LEN];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = (DebugPaneStore *)store,
                   .offset = entry.text, .length = entry.text_length, .text_out = text, .capacity = sizeof(text));
        if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->name, .cap = sizeof(text)}))
        {
            // the holder of a variable deeper than the first level is the nearest row above it one level up
            for (unsigned int up = at; (entry.depth > 1u) && (up > 0u); up -= 1u)
            {
                DebugPaneEntry above;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->entry,
                                                                             .offset = DEBUG_PANE_ENTRY_AT(up - 1u),
                                                                             .dst = &above,
                                                                             .bytes = sizeof(above)});
                if (above.depth + 1u == entry.depth)
                {
                    holder = above.reference;
                    break;
                }
            }
            *args->reference_out = holder;
            return at;
        }
    }
    return DEBUG_PANE_NO_ENTRY;
}

// the place of the value kept for `name`, COMMANDS_RETAINED where none is
EMBED_INLINE unsigned int commands_retained_at(const CommandsCtx *args)
{
    for (unsigned int at = 0u; at < s_commands.retained_count; at += 1u)
    {
        if (cellul.eq(
                &(CatenaFinitaCfg){.src = s_commands.retained[at].name, .other = args->name, .cap = NAME_MAX_LEN}))
        {
            return at;
        }
    }
    return COMMANDS_RETAINED;
}

// the set of exceptions written as a JSON array of their names
EMBED_INLINE void commands_exceptions_written(const CommandsCtx *args)
{
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u; at < s_commands.exceptions; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)s_commands.exception[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_commands.exception[at], .cap = NAME_MAX_LEN}));
    }
    mmgr_line_ch(args->out, ']');
}

// Toggle Exception Breakpoints: the filter `name` in the set where `on`, else out of it. The followed session gets the
// set
EMBED_INLINE int commands_exception(const CommandsCtx *args)
{
    unsigned int at = 0u;
    while ((at < s_commands.exceptions) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_commands.exception[at], .other = args->name, .cap = NAME_MAX_LEN}))
    {
        at += 1u;
    }
    if (args->on && (at == s_commands.exceptions))
    {
        if ((at >= CLI_DEBUG_FILTERS) ||
            (cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN}) >= NAME_MAX_LEN))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.set-exceptions-full"));
        }
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_commands.exception[at], .src = args->name, .cap = NAME_MAX_LEN});
        s_commands.exceptions = at + 1u;
    }
    else if (!args->on && (at < s_commands.exceptions))
    {
        s_commands.exceptions -= 1u;
        memor.move_down(&(MemoriaCfg){.dst = s_commands.exception[at],
                                      .src = s_commands.exception[at + 1u],
                                      .bytes = (unsigned long long)(s_commands.exceptions - at) * NAME_MAX_LEN});
    }
    char text[DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = (args->on) ? "debug-pane-commands.session-stops"
                                                            : "debug-pane-commands.session-does-not-stop",
                                           .out = &said,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&said);
    if (!s_debug_pane.has_session)
    {
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_CONSOLE);
        return 1;
    }
    char listed[(CLI_DEBUG_FILTERS * (NAME_MAX_LEN + 3u)) + 2u];
    VerbaLinea list = {listed, sizeof(listed), 0ULL};
    EMBED_CALL(commands_exceptions_written, CommandsCtx, .out = &list);
    Json json = {0};
    const unsigned int root = mmgr_line_ok(&list) ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json,
                                                               .text = listed, .length = list.at)
                                                  : JSON_NONE;
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int sent = (root != JSON_NONE) &&
                     s_debug_pane.requests->exceptions(&(DebugJsonCfg){
                         .json = &json, .out = &out, .err_msg = &err_msg, .id = s_debug_pane.session, .on = root});
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    if (!sent)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-refused-set-exceptions"));
    }
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_CONSOLE);
    return 1;
}

// Stepping: `mine` or `all` first, then the patterns of the files that a step skips, which take the place of the last
// ones. With no words, the call writes how a step goes now
EMBED_INLINE int commands_stepping(const CommandsCtx *args)
{
    const char *const *const words = args->words;
    if (args->at != 0u)
    {
        const int mine = cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "mine", .cap = 8ULL});
        if (!mine && !cellul.eq(&(CatenaFinitaCfg){.src = words[0], .other = "all", .cap = 8ULL}))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.stepping-takes-mine-all"));
        }
        if ((args->at - 1u) > COMMANDS_SKIPS)
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.stepping-skips-16-patterns"));
        }
        for (unsigned int at = 1u; at < args->at; at += 1u)
        {
            if (cellul.len(&(CatenaFinitaCfg){.src = words[at], .cap = NAME_MAX_LEN}) >= NAME_MAX_LEN)
            {
                return EMBED_CALL(commands_refused, CommandsCtx,
                                  .text = command_line_message("debug-pane-commands.pattern-too-long"));
            }
        }
        s_commands.others_too = !mine;
        for (unsigned int at = 1u; at < args->at; at += 1u)
        {
            (void)cellul.copy(
                &(CatenaFinitaCfg){.dst = s_commands.skip[at - 1u], .src = words[at], .cap = NAME_MAX_LEN});
        }
        s_commands.skips = args->at - 1u;
    }
    char text[DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    mmgr_line_put(&said, (s_commands.others_too) ? command_line_message("debug-pane-commands.step-goes-into-all")
                                                 : command_line_message("debug-pane-commands.step-stays-your-own"));
    if (s_commands.skips != 0u)
    {
        // the skipped patterns as one list, then the sentence that names them
        char skips[DEBUG_ROW_TEXT];
        VerbaLinea skips_line = {skips, sizeof(skips), 0ULL};
        for (unsigned int at = 0u; at < s_commands.skips; at += 1u)
        {
            mmgr_line_put(&skips_line, (at == 0u) ? "" : ", ");
            mmgr_line_put(&skips_line, s_commands.skip[at]);
        }
        (void)mmgr_line_finish(&skips_line);
        command_line_message_put(&(MessageCfg){.id = "debug-pane-commands.step-skips",
                                               .out = &said,
                                               .names = (const char *const[]){"patterns"},
                                               .values = (const char *const[]){skips},
                                               .count = 1u});
    }
    mmgr_line_put(&said, command_line_message("debug-pane-commands.next-start"));
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_CONSOLE);
    return 1;
}

// Retain Value and Compare with Retained. A value kept takes the place of the last one kept for the same name
EMBED_INLINE int commands_retain(const CommandsCtx *args)
{
    const char *const *const words = args->words;
    char value[DEBUG_ROW_TEXT];
    if ((cellul.len(&(CatenaFinitaCfg){.src = words[0], .cap = NAME_MAX_LEN}) >= NAME_MAX_LEN) ||
        !EMBED_CALL(commands_evaluated, CommandsCtx, .name = words[0], .value_out = value, .capacity = sizeof(value)))
    {
        return 0;
    }
    char text[DEBUG_ROW_TEXT * 2u];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    if (args->on)
    {
        unsigned int at = EMBED_CALL(commands_retained_at, CommandsCtx, .name = words[0]);
        if (at == COMMANDS_RETAINED)
        {
            if (s_commands.retained_count == COMMANDS_RETAINED)
            {
                // the oldest value kept goes for the new one
                s_commands.retained_count -= 1u;
                memor.move_down(&(MemoriaCfg){.dst = &s_commands.retained[0],
                                              .src = &s_commands.retained[1],
                                              .bytes = s_commands.retained_count * sizeof(CommandsRetained)});
            }
            at = s_commands.retained_count;
            s_commands.retained_count += 1u;
        }
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.retained[at].name, .src = words[0], .cap = NAME_MAX_LEN});
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.retained[at].value, .src = value, .cap = DEBUG_ROW_TEXT});
        mmgr_line_put(&said, "Retained ");
        mmgr_line_put(&said, words[0]);
        mmgr_line_put(&said, " = ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
        return 1;
    }
    const char *const kept_name = (args->at > 1u) ? words[1] : words[0];
    const unsigned int kept = EMBED_CALL(commands_retained_at, CommandsCtx, .name = kept_name);
    if (kept == COMMANDS_RETAINED)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.no-value-name-retained"));
    }
    const int same =
        cellul.eq(&(CatenaFinitaCfg){.src = value, .other = s_commands.retained[kept].value, .cap = DEBUG_ROW_TEXT});
    command_line_message_put(&(MessageCfg){
        .id = same ? "debug-pane-commands.value-same-as-retained" : "debug-pane-commands.value-and-retained",
        .out = &said,
        .names = (const char *const[]){"name", "value", "retained"},
        .values = (const char *const[]){words[0], value, s_commands.retained[kept].value},
        .count = 3u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
    return 1;
}

// Break on Value Change: a stop where the variable `name` changes, by the scope or variable that holds it
EMBED_INLINE int commands_variable_watch(const CommandsCtx *args)
{
    long long holder = 0LL;
    if (EMBED_CALL(commands_variable, CommandsCtx, .name = args->name, .reference_out = &holder) == DEBUG_PANE_NO_ENTRY)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.no-variable-name-shows"));
    }
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    if (!s_debug_pane.requests->watch_data(&(DebugOutCfg){.out = &out,
                                                          .err_msg = &err_msg,
                                                          .id = s_debug_pane.session,
                                                          .reference = holder,
                                                          .name = args->name,
                                                          .has_reference = 1}))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-cannot-watch"));
    }
    char text[DEBUG_ROW_TEXT];
    VerbaLinea said = {text, sizeof(text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "debug-pane-commands.program-stops-where-changes",
                                           .out = &said,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_CONSOLE);
    return 1;
}

// Values Through the Run: each value that `name` of the chosen frame took through a recorded run, with its step and
// line
EMBED_INLINE int commands_history(const CommandsCtx *args)
{
    DebugPaneEntry chosen = {0};
    (void)EMBED_CALL(commands_frame, CommandsCtx, .at = s_debug_pane.frame_at, .entry_out = &chosen);
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    const int answered = s_debug_pane.requests->history(&(DebugOutErrMsgIdCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = s_debug_pane.session,
                                                                               .named = debug_pane_path_written,
                                                                               .context = args->root,
                                                                               .frame = chosen.reference,
                                                                               .name = args->name});
    Json json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    unsigned int at = 0u;
    for (; (root != JSON_NONE) && (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = &json, .array = root, .index = at) != JSON_NONE);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                            .array = root, .index = at);
        long long step = 0LL;
        long long line = 0LL;
        (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = one, .name = "step"),
                         .value = &step);
        (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                            .object = one, .name = "line"),
                         .value = &line);
        char value[DEBUG_ROW_TEXT];
        if (!EMBED_CALL(commands_member, CommandsCtx, .json = &json, .node = one, .name = "value", .value_out = value,
                        .capacity = sizeof(value)))
        {
            value[0] = '\0';
        }
        char text[DEBUG_ROW_TEXT * 2u];
        VerbaLinea said = {text, sizeof(text), 0ULL};
        mmgr_line_put(&said, "step ");
        mmgr_line_decimal_signed(&said, step);
        mmgr_line_put(&said, ", line ");
        mmgr_line_decimal_signed(&said, line);
        mmgr_line_put(&said, ": ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (root == JSON_NONE)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.values-through-run-acts"));
    }
    if (at == 0u)
    {
        EMBED_CALL(commands_said, CommandsCtx, .text = command_line_message("debug-pane-commands.run-gave-name-no"),
                   .type = DEBUG_LINE_CONSOLE);
    }
    return 1;
}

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

// the place of `name` among the pane's commands, the count where it is none of them
EMBED_INLINE unsigned int commands_named_at(const CommandsCtx *args)
{
    unsigned int at = 0u;
    while ((at < (sizeof(s_named) / sizeof(s_named[0]))) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_named[at].name, .other = args->name, .cap = 32ULL}))
    {
        at += 1u;
    }
    return at;
}

int debug_pane_command_is(const DebugPaneCommandCfg *args)
{
    return EMBED_CALL(commands_named_at, CommandsCtx, .name = args->name) < (sizeof(s_named) / sizeof(s_named[0]));
}

unsigned int debug_pane_command_least(const DebugPaneCommandCfg *args)
{
    const unsigned int at = EMBED_CALL(commands_named_at, CommandsCtx, .name = args->name);
    return (at < (sizeof(s_named) / sizeof(s_named[0]))) ? s_named[at].least : 0u;
}

int debug_pane_command(const DebugPaneCommandCfg *args)
{
    const char *const name = args->name;
    const unsigned int at = EMBED_CALL(commands_named_at, CommandsCtx, .name = name);
    if (at >= (sizeof(s_named) / sizeof(s_named[0])))
    {
        return 0;
    }
    EMBED_CALL(commands_asked, CommandsCtx, .name = name, .at = args->count, .words = args->words);
    if (args->count < s_named[at].least)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.command-needs-word-act"));
    }
    const char *const first = (args->count != 0u) ? args->words[0] : NULL;
    switch (at)
    {
    case 0u:
    case 1u:
        return EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = args->root, .name = name);
    case 2u:
        return EMBED_CALL(commands_exception, CommandsCtx, .name = first,
                          .on = (args->count < 2u) ||
                                !cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "off", .cap = 4ULL}));
    case 3u:
        return EMBED_CALL(commands_stepping, CommandsCtx, .at = args->count, .words = args->words);
    case 4u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_memory, CommandsCtx, .text = first);
    case 5u: {
        long long bytes = (long long)COMMANDS_WATCH_BYTES;
        if ((args->count > 1u) &&
            (!EMBED_CALL(commands_number, CommandsCtx, .text = args->words[1], .reference_out = &bytes) ||
             (bytes <= 0LL)))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.count-bytes-no-number"));
        }
        if (!EMBED_CALL(commands_paused, CommandsCtx, .root = args->root))
        {
            return 0;
        }
        char answer[ERR_MSG_MAX_LEN];
        VerbaLinea out = {answer, sizeof(answer), 0ULL};
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        // the count is a count of bytes over 0
        if (!s_debug_pane.requests->watch_data(&(DebugOutCfg){.out = &out,
                                                              .err_msg = &err_msg,
                                                              .id = s_debug_pane.session,
                                                              .name = first,
                                                              .has_bytes = 1,
                                                              .bytes = (unsigned long long)bytes}))
        {
            return EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                              .text = command_line_message("debug-pane-commands.adapter-cannot-watch"));
        }
        EMBED_CALL(commands_said, CommandsCtx,
                   .text = command_line_message("debug-pane-commands.program-stops-where-those"),
                   .type = DEBUG_LINE_CONSOLE);
        return 1;
    }
    case 6u:
    case 7u: {
        if (!s_debug_pane.has_session && (args->path != NULL) && (at == 6u))
        {
            // with no session, the bytecode of the cursor's line of the Python file on display
            char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
            if (scratch == NULL)
            {
                return EMBED_CALL(commands_refused, CommandsCtx,
                                  .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
            }
            VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
            char why[ERR_MSG_MAX_LEN];
            VerbaLinea err_msg = {why, sizeof(why), 0ULL};
            const int written =
                s_debug_pane.requests->bytecode(&(DebugRootOutCfg){
                    .root = args->root, .out = &out, .err_msg = &err_msg, .path = args->path, .line = args->line}) &&
                mmgr_line_ok(&out) && EMBED_CALL(commands_code_written, CommandsCtx, .text = scratch, .length = out.at);
            g_platform_guard->buf_release(scratch, g_debug_pane_owner);
            return written ? 1
                           : EMBED_CALL(commands_failed, CommandsCtx, .out = &err_msg,
                                        .text = command_line_message("debug-pane-commands.line-no-bytecode"));
        }
        long long frame = (long long)s_debug_pane.frame_at;
        if ((first != NULL) && !EMBED_CALL(commands_number, CommandsCtx, .text = first, .reference_out = &frame))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.frame-no-number"));
        }
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               // a frame's place is far inside an unsigned int
               EMBED_CALL(commands_frame_code, CommandsCtx, .root = args->root, .at = (unsigned int)frame);
    }
    case 8u:
    case 9u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_retain, CommandsCtx, .at = args->count, .words = args->words, .on = (at == 8u));
    case 10u:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_variable_watch, CommandsCtx, .name = first);
    case 11u: {
        if (!EMBED_CALL(commands_paused, CommandsCtx, .root = args->root))
        {
            return 0;
        }
        char value[DEBUG_ROW_TEXT];
        char address[NAME_MAX_LEN];
        if (!EMBED_CALL(commands_evaluated, CommandsCtx, .name = first, .value_out = value, .capacity = sizeof(value),
                        .path = address))
        {
            return 0;
        }
        if (address[0] == '\0')
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.adapter-gives-variable-no"));
        }
        return EMBED_CALL(commands_memory, CommandsCtx, .text = address);
    }
    default:
        return EMBED_CALL(commands_paused, CommandsCtx, .root = args->root) &&
               EMBED_CALL(commands_history, CommandsCtx, .root = args->root, .name = first);
    }
}

void debug_pane_options(const DebugPaneCommandCfg *args)
{
    mmgr_line_put(args->out, ",\"exceptions\":");
    EMBED_CALL(commands_exceptions_written, CommandsCtx, .out = args->out);
    mmgr_line_put(args->out, s_commands.others_too ? ",\"stepping\":{\"mine_only\":false,\"skip\":["
                                                   : ",\"stepping\":{\"mine_only\":true,\"skip\":[");
    for (unsigned int at = 0u; at < s_commands.skips; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? "," : "");
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                   .text_bytes = (const unsigned char *)s_commands.skip[at],
                   .length = cellul.len(&(CatenaFinitaCfg){.src = s_commands.skip[at], .cap = NAME_MAX_LEN}));
    }
    mmgr_line_put(args->out, "]}");
}

void debug_pane_commands_reset(void)
{
    memor.set(&(MemoriaCfg){.dst = &s_commands, .val = 0, .bytes = sizeof(s_commands)});
}
