// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane.c: the Debug pane's sink and step. The sink puts each event, its name and body, in a movable cell of its
// own, and pushes the cell on a ticket ring. Then it wakes the view's thread. The step pops each event in order and
// reads it on the view's thread. Output goes into the console, and a stop into the frames and variables with
// the status line. A continue, an exit and an end go into the rows and the status line.
//
// A debugger can take seconds to answer, or give no answer. No request thus goes out on the view's thread. The pane
// puts each one in a queue, and a thread sends them one after the other, as the servers' work goes. The step takes what
// came of it. A step of the bar shows the program as running at once, and a refusal brings the stop back. The end of a
// session waits for no request before it, and has a thread of its own.
//
// Here too are the stores' cells, the status line's, and the shown view
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/debug/debug_pane_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"

#include "debug_pane_answers.h"
#include "debug_pane_entries.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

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
// The chosen frame's variables, and each watch evaluated in it, read again on the thread for the tree at `root`. With
// no stop, the store of Variables has the watches alone at once
static void debug_pane_variables_read(const DebugDebugPaneCtx *args);
// the followed session let go, with `text` the status line, and every view's rows of it empty
static void debug_pane_ended(const DebugDebugPaneCtx *args);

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
    void (*ended)(const DebugDebugPaneCtx *args);
} DebugPaneNs;
EMBED_TABLE_LAYOUT(DebugPaneNs, text_put, entry_put, text_read, store_empty, status_set, running_said, bar_settle,
                   line_write, variables_read, ended);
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
    .ended = debug_pane_ended,
};

static DebugPaneState s_debug_pane;
// the stores of a read given back
static void pane_read_freed(DebugPaneRead *read);
// the work that ended taken: 1, or 0 where none ended
static int pane_work_ended(void);
// each session that ended let go
static void pane_stops_ended(void);

// the work that waits for the thread at max, the ends of sessions at one time, and the bytes of the lines of one work
#define PANE_ACTS 16u
#define PANE_STOPS 4u
#define PANE_LINES (4ULL << 20u)

// The work of the thread, one at a time: an act of the reader, or a read of the frames and the variables. The thread
// alone has `act`, `text`, `read`, `lines` and `done` until `ended` is 1. `lines` are what the act writes to the
// console
static struct
{
    Thread thread;
    embed_atomic_u32 ended;
    int going;
    int reads;
    DebugPaneAct act;
    DebugPaneRead read;
    PlatformText lines;
    int done;
} s_pane_work;

// The acts that wait in their order, `count` of them from `first`
static struct
{
    DebugPaneAct act[PANE_ACTS];
    unsigned int first;
    unsigned int count;
} s_pane_acts;

// What the thread must read after the acts: the frames with the variables of the first, or the variables alone. The
// tree is at `root`
static struct
{
    int frames;
    int variables;
    char root[PATH_MAX_LEN];
} s_pane_wanted;

// The count of the stops and the runs of the followed session, which moves at each of them. A read of an older one is
// stale. Then why the program last stopped, in the words of the status line
static unsigned int s_pane_run;
static char s_pane_why[NAME_MAX_LEN];

// the sessions that end, each on a thread of its own
typedef struct
{
    Thread thread;
    embed_atomic_u32 ended;
    int going;
    unsigned long long session;
} PaneStop;
static PaneStop s_pane_stops[PANE_STOPS];

// the next work given to the thread, where the thread has none
static void pane_work_next(void);
// `act` put after the acts that wait, with `length` bytes of `text`. 1, or 0 with a line in the console where the queue
// is full or the cells cannot meet the text
static int pane_act_put(const DebugPaneAct *act, const char *text, unsigned long long length, const char *root);
// `length` bytes of `text` and a line end written as `type`: into `lines` on the thread, or to the console where it is
// EMBED_NULL
static void pane_said(PlatformText *lines, const char *text, unsigned long long length, unsigned int type);

// the command whose keys the opening sentence names. Then the status line once the followed session ends, and the
// bytes of a scratch that the code writes a session's answer into
#define PANE_OPENING_COMMAND "debug"
#define PANE_ENDED command_line_message("debug-pane.ended")
#define PANE_ANSWER (1ULL << 20u)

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

static void debug_pane_status_set(const DebugDebugPaneCtx *args)
{
    // the line is its first bytes where it passes the status' size
    const unsigned long long length =
        (args->length < EMBED_SIZEOF(s_debug_pane.status)) ? args->length : (EMBED_SIZEOF(s_debug_pane.status) - 1ULL);
    if (length != 0ULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_debug_pane.status, .src = args->text, .bytes = length});
    }
    s_debug_pane.status[length] = '\0';
    s_debug_pane.status_length = length;
    s_debug_pane.status_failed = args->failed;
}

// `session` bytes of the session's texts at `size` copied into `body`, a buffer of PATH_MAX_LEN bytes, with an end,
// cut to the buffer; empty with no session texts
EMBED_INLINE void pane_session_text(const DebugPaneCtx *args)
{
    char *const out = (char *)(embed_word)args->body;
    const unsigned long long copied =
        (args->session < PATH_MAX_LEN) ? args->session : (unsigned long long)(PATH_MAX_LEN - 1u);
    if ((s_debug_pane.session_texts != EMBED_NULL) && (copied != 0ULL))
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
    VerbaLinea line = {sentence, EMBED_SIZEOF(sentence), 0ULL};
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
    s_pane_run += 1u;
    s_debug_pane.paused = 0;
    s_debug_pane.has_thread = 0;
    s_debug_pane.step_back = 0;
    if (s_debug_pane.session_texts != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = EMBED_NULL;
    s_debug_pane.name_length = 0ULL;
    s_debug_pane.tool_at = 0ULL;
    s_debug_pane.tool_length = 0ULL;
    s_debug_pane.language_at = 0ULL;
    s_debug_pane.language_length = 0ULL;
    char *const scratch = g_platform_guard->temporary_buf_alloc(PANE_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, PANE_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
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
            (EMBED_CALL(debug_pane_number, DebugPaneCtx, .json = &json, .node = one, .name = "id", .value = &id) &&
             (id == (long long)args->session)))
        {
            unsigned long long name_length = 0ULL;
            unsigned long long tool_length = 0ULL;
            unsigned long long language_length = 0ULL;
            const char *const name = (one != JSON_NONE)
                                         ? EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "name", .length_out = &name_length)
                                         : EMBED_NULL;
            const char *const tool = (one != JSON_NONE)
                                         ? EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                      .name = "tool", .length_out = &tool_length)
                                         : EMBED_NULL;
            const char *const language = (one != JSON_NONE)
                                             ? EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = &json, .node = one,
                                                          .name = "language", .length_out = &language_length)
                                             : EMBED_NULL;
            s_debug_pane.step_back =
                (one != JSON_NONE) &&
                EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                              .object = one, .name = "step_back"));
            // the three texts one after another, each with its end, laid out in a cell of this call. The code writes
            // them whole into a movable cell of their size
            const unsigned long long bytes = name_length + tool_length + language_length + 3ULL;
            char *const texts =
                (one != JSON_NONE) ? g_platform_guard->temporary_buf_alloc(bytes, g_debug_pane_owner) : EMBED_NULL;
            const CarcerMovableEntry *const stored =
                (texts != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_debug_pane_owner) : EMBED_NULL;
            if (stored != EMBED_NULL)
            {
                memor.cpy(&(MemoriaCfg){.dst = texts, .src = (name != EMBED_NULL) ? name : "", .bytes = name_length});
                texts[name_length] = '\0';
                memor.cpy(&(MemoriaCfg){
                    .dst = texts + name_length + 1ULL, .src = (tool != EMBED_NULL) ? tool : "", .bytes = tool_length});
                texts[name_length + 1ULL + tool_length] = '\0';
                memor.cpy(&(MemoriaCfg){.dst = texts + name_length + tool_length + 2ULL,
                                        .src = (language != EMBED_NULL) ? language : "",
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

// The status line of a stop: Stopped, why, and where once the frames are in
static void pane_stopped_said(void)
{
    char sentence[PATH_MAX_LEN + NAME_MAX_LEN + 32u];
    VerbaLinea line = {sentence, EMBED_SIZEOF(sentence), 0ULL};
    mmgr_line_put(&line, "Stopped ");
    mmgr_line_put(&line, s_pane_why);
    DebugPaneStore *const frames = &s_debug_pane.frames;
    if (frames->count != 0u)
    {
        DebugPaneEntry top;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = frames->entry,
                                                                     .offset = DEBUG_PANE_ENTRY_AT(0u),
                                                                     .dst = &top,
                                                                     .bytes = EMBED_SIZEOF(DebugPaneEntry)});
        mmgr_line_put(&line, ", ");
        // the code places a frame with no file by its function, with the text read into this call's bytes
        const int placed = top.second_length != 0ULL;
        char where[PATH_MAX_LEN + 16u];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = frames,
                   .offset = placed ? top.second : top.text, .length = placed ? top.second_length : top.text_length,
                   .text_out = where, .capacity = EMBED_SIZEOF(where));
        mmgr_line_put(&line, where);
    }
    EMBED_CALL(debug_pane_internal.status_set, DebugDebugPaneCtx, .text = sentence,
               .length = mmgr_line_ok(&line) ? line.at : 0ULL);
}

// The frames of the stopped thread asked for, with the variables of the first, for the tree at `root`. Until they come,
// the views have no frames and no values
static void pane_frames_wanted(const char *root)
{
    EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
    s_debug_pane.frame_at = 0u;
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = root);
    s_pane_wanted.frames = 1;
    pane_work_next();
}

// A stop of the followed session: its thread, the status line, Stopped and why, and an exception's text written to the
// console. The thread then reads the frames, and the chosen frame's variables
EMBED_INLINE void pane_stopped(const DebugPaneCtx *args)
{
    const Json *const json = args->json;
    long long thread = 0LL;
    s_debug_pane.has_thread = EMBED_CALL(debug_pane_number, DebugPaneCtx, .json = json, .node = args->node,
                                         .name = "threadId", .value = &thread);
    s_debug_pane.thread = thread;
    s_debug_pane.paused = 1;
    s_pane_run += 1u;
    unsigned long long reason_length = 0ULL;
    const char *const reason = EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = json, .node = args->node,
                                          .name = "reason", .length_out = &reason_length);
    const char *const why = EMBED_CALL(debug_pane_why, DebugPaneCtx, .name = (reason != EMBED_NULL) ? reason : "pause");
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_pane_why, .src = why, .cap = EMBED_SIZEOF(s_pane_why)});
    pane_frames_wanted(args->root);
    pane_stopped_said();
    unsigned long long raised_length = 0ULL;
    const char *const raised = EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = json, .node = args->node,
                                          .name = "text", .length_out = &raised_length);
    if ((reason != EMBED_NULL) && cellul.eq(&(CatenaFinitaCfg){.src = reason, .other = "exception", .cap = 16ULL}) &&
        (raised != EMBED_NULL))
    {
        pane_said(EMBED_NULL, raised, raised_length, DEBUG_LINE_STDERR);
    }
}

// an output event's text written to the console: an error's as an error line, and the debugger's own as its. The
// adapter's telemetry is not the program's, and the code passes over it
EMBED_INLINE void pane_output(const DebugPaneCtx *args)
{
    unsigned long long category_length = 0ULL;
    unsigned long long output_length = 0ULL;
    const char *const category = EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = args->json, .node = args->node,
                                            .name = "category", .length_out = &category_length);
    const char *const output = EMBED_CALL(debug_pane_member, DebugPaneCtx, .json = args->json, .node = args->node,
                                          .name = "output", .length_out = &output_length);
    const char *const type = (category != EMBED_NULL) ? category : "stdout";
    if ((output == EMBED_NULL) || cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "telemetry", .cap = 16ULL}))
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
    const int coded = EMBED_CALL(debug_pane_number, DebugPaneCtx, .json = args->json, .node = args->node,
                                 .name = "exitCode", .value = &code);
    char sentence[PATH_MAX_LEN + 64u];
    VerbaLinea line = {sentence, EMBED_SIZEOF(sentence), 0ULL};
    char name[PATH_MAX_LEN];
    const int named = (s_debug_pane.session_texts != EMBED_NULL) && (s_debug_pane.name_length != 0ULL);
    if (named)
    {
        EMBED_CALL(pane_session_text, DebugPaneCtx, .size = 0ULL, .session = s_debug_pane.name_length, .body = name);
    }
    char number[32];
    VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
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
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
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
        s_pane_run += 1u;
        s_pane_wanted.frames = 0;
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
    const char *const event = (args->event != EMBED_NULL) ? args->event : "";
    const PaneEventHead head = {args->session, cellul.len(&(CatenaFinitaCfg){.src = event, .cap = 64ULL}),
                                (args->body != EMBED_NULL) ? args->size : 0ULL};
    const unsigned long long bytes = EMBED_SIZEOF(head) + head.name_length + 1ULL + head.body_length + 1ULL;
    const CarcerMovableEntry *const cell = g_platform_guard->movable_buf_alloc(bytes, g_debug_pane_owner);
    static const char s_end = '\0';
    const int written =
        (cell != EMBED_NULL) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)}) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = EMBED_SIZEOF(head), .src = event, .bytes = head.name_length}) &&
        g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                .offset = EMBED_SIZEOF(head) + head.name_length,
                                                                .src = &s_end,
                                                                .bytes = EMBED_SIZEOF(s_end)}) &&
        ((head.body_length == 0ULL) ||
         g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = cell,
                                                                 .offset = EMBED_SIZEOF(head) + head.name_length + 1ULL,
                                                                 .src = args->body,
                                                                 .bytes = head.body_length})) &&
        g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = bytes - 1ULL, .src = &s_end, .bytes = EMBED_SIZEOF(s_end)});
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
    if (s_debug_pane.woken != EMBED_NULL)
    {
        s_debug_pane.woken();
    }
}

// The cell of the next event on the ring, which the step pops, and its place released. The cell, or EMBED_NULL where no
// event waits. The caller gives the cell back
static const CarcerMovableEntry *pane_event_taken(void)
{
    embed_word stamp = 0u;
    if (!ticket_order_pushed(&s_events, s_event_taken, &stamp))
    {
        return EMBED_NULL;
    }
    // Explicit cast carries the address of a local of this thread as the place that the passes enter at
    const embed_atomic_uptr_value address = (embed_atomic_uptr_value)(embed_word)&stamp;
    void *popped = EMBED_NULL;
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

// the work of the thread waited for and let go, and the work that waits let go
static void pane_work_reset(void)
{
    if (s_pane_work.going)
    {
        EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_pane_work.thread);
        pane_read_freed(&s_pane_work.read);
        platform_text_ended(&s_pane_work.lines);
        (void)g_platform_guard->movable_buf_release(s_pane_work.act.text, g_debug_pane_owner);
        s_pane_work.going = 0;
    }
    for (unsigned int at = 0u; at < s_pane_acts.count; at += 1u)
    {
        DebugPaneAct *const act = &s_pane_acts.act[(s_pane_acts.first + at) % PANE_ACTS];
        (void)g_platform_guard->movable_buf_release(act->text, g_debug_pane_owner);
        act->text = EMBED_NULL;
    }
    s_pane_acts.first = 0u;
    s_pane_acts.count = 0u;
    s_pane_wanted.frames = 0;
    s_pane_wanted.variables = 0;
}

void debug_pane_begin(const DebugPaneViewCfg *args)
{
    pane_work_reset();
    DebugPaneStore *const stores[5] = {&s_debug_pane.frames, &s_debug_pane.variables, &s_debug_pane.console,
                                       &s_debug_pane.watches, &s_debug_pane.flipped};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = stores[at]);
    }
    debug_pane_commands_reset();
    // the events of a session before this one go back unread
    for (const CarcerMovableEntry *cell = pane_event_taken(); cell != EMBED_NULL; cell = pane_event_taken())
    {
        (void)g_platform_guard->movable_buf_release(cell, g_debug_pane_owner);
    }
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &s_debug_pane.watch_typed, .owner = g_debug_pane_owner);
    EMBED_CALL(text_typed.release, TypedCfg, .typed = &s_debug_pane.console_typed, .owner = g_debug_pane_owner);
    if (s_debug_pane.session_texts != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = EMBED_NULL;
    s_debug_pane.view = DEBUG_VIEW_FRAMES;
    s_debug_pane.has_session = 0;
    s_debug_pane.paused = 0;
    s_debug_pane.has_thread = 0;
    s_debug_pane.step_back = 0;
    s_debug_pane.frame_at = 0u;
    s_debug_pane.woken = args->woken;
    s_debug_pane.requests = (args->requests != EMBED_NULL) ? args->requests : &debug_pane_requests;
    // the opening sentence names the keys that the catalog gives Debug File
    CommandLineItem row;
    const int listed = menus_named(&(MenusCfg){.name = PANE_OPENING_COMMAND, .item = &row});
    char opening[ERR_MSG_MAX_LEN];
    VerbaLinea opening_line = {opening, EMBED_SIZEOF(opening), 0ULL};
    command_line_message_put(
        &(MessageCfg){.id = "debug-pane.opening",
                      .out = &opening_line,
                      .names = (const char *const[]){"keys"},
                      .values = (const char *const[]){(listed && (row.keys != EMBED_NULL)) ? row.keys : ""},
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

// whether the events wait for the end of a start. The view's thread alone reads and writes it
static int s_events_held;

void debug_pane_hold(const DebugPaneViewCfg *args)
{
    s_events_held = args->on;
}

int debug_pane_step(const DebugPaneViewCfg *args)
{
    int changed = 0;
    pane_stops_ended();
    // the work that this thread ran itself ends at once, and the next can too
    while (pane_work_ended())
    {
        changed = 1;
    }
    if (s_events_held)
    {
        return changed;
    }
    for (const CarcerMovableEntry *cell = pane_event_taken(); cell != EMBED_NULL; cell = pane_event_taken())
    {
        // the event's head read first, then the cell whole into one cell of this call, its name and body with their
        // ends
        PaneEventHead head = {0ULL, 0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
        const unsigned long long bytes = EMBED_SIZEOF(head) + head.name_length + 1ULL + head.body_length + 1ULL;
        char *const read = g_platform_guard->temporary_buf_alloc(bytes, g_debug_pane_owner);
        if ((read != EMBED_NULL) && g_platform_guard->movable_buf_read(
                                        &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .dst = read, .bytes = bytes}))
        {
            changed = EMBED_CALL(pane_event, DebugPaneCtx, .session = head.session, .event = read + EMBED_SIZEOF(head),
                                 .body = read + EMBED_SIZEOF(head) + head.name_length + 1ULL, .size = head.body_length,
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
    // an event that waits at the next ticket that the step pops, or work that ended
    embed_word stamp = 0u;
    const int event = !s_events_held && ticket_order_pushed(&s_events, s_event_taken, &stamp);
    const int ended = s_pane_work.going && (EMBED_ATOMIC_LOAD(&s_pane_work.ended) != 0u);
    return (event || ended) ? args->now_ms : 0ULL;
}

int debug_pane_waits(const DebugPaneViewCfg *args)
{
    (void)args;
    int stops = 0;
    for (unsigned int at = 0u; at < PANE_STOPS; at += 1u)
    {
        stops = stops || s_pane_stops[at].going;
    }
    return stops || s_pane_work.going || (s_pane_acts.count != 0u) || s_pane_wanted.frames || s_pane_wanted.variables;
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

// the order of `length` bytes of `text` against the key of the open set's entry `at`: below 0, 0 or above 0; the key
// read into this call's bytes
EMBED_INLINE int rows_key_order(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const flipped = args->flipped;
    DebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                 .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    char key[ROWS_KEY];
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = flipped, .offset = entry.text,
               .length = entry.text_length, .text_out = key, .capacity = EMBED_SIZEOF(key));
    const unsigned long long shorter = (args->length < entry.text_length) ? args->length : entry.text_length;
    const unsigned long long differs = cellul.diff(&(CatenaFinitaCfg){
        .src = args->text, .cap = (embed_word)shorter, .other = key, .other_cap = (embed_word)shorter});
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
    unsigned int high = args->flipped->count;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        if (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .flipped = args->flipped, .text = args->text,
                       .length = args->length, .at = middle) > 0)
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
    const unsigned int place = EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .flipped = args->flipped,
                                          .text = args->text, .length = args->length);
    return (place < args->flipped->count) && (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .flipped = args->flipped,
                                                         .text = args->text, .length = args->length, .at = place) == 0);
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
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                  .src = entry,
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    return at;
}

// the key of `length` bytes of `text` put into the open set where it is not there, else taken out. The call takes the
// set's cells anew, to fit the keys left, as one goes
EMBED_INLINE void rows_flip(const DebugPaneRowsCtx *args)
{
    DebugPaneStore *const flipped = &s_debug_pane.flipped;
    const unsigned int place =
        EMBED_CALL(rows_key_place, DebugPaneRowsCtx, .flipped = flipped, .text = args->text, .length = args->length);
    if ((place < flipped->count) && (EMBED_CALL(rows_key_order, DebugPaneRowsCtx, .flipped = flipped,
                                                .text = args->text, .length = args->length, .at = place) == 0))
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
                                                                         .bytes = EMBED_SIZEOF(DebugPaneEntry)});
            char key[ROWS_KEY];
            EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = flipped, .offset = entry.text,
                       .length = entry.text_length, .text_out = key, .capacity = EMBED_SIZEOF(key));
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
                                                                     .bytes = EMBED_SIZEOF(DebugPaneEntry)});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                      .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                      .src = &moved,
                                                                      .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    }
    DebugPaneEntry entry = {0};
    entry.text = text;
    entry.text_length = args->length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = flipped->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
}

// the variables of `reference` put after the store's rows at `depth`. Each key is `length` bytes of `text`, a slash and
// its name. Under each open one go its own, to DEBUG_DEPTH levels
EMBED_INLINE void rows_variables_under(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int answered = s_debug_pane.requests->variables(
        &(DebugOutCfg){.out = &out, .err_msg = &err_msg, .id = args->read->session, .reference = args->reference});
    Json json = {0};
    const unsigned int root = (answered && mmgr_line_ok(&out))
                                  ? EMBED_CALL(debug_pane_rows_answer_read, DebugPaneRowsCtx, .tree = &json,
                                               .text = scratch, .length = out.at)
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
        const char *const name = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                            .name = "name", .length_out = &name_length);
        const char *const value = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                             .name = "value", .length_out = &value_length);
        const char *const type = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                            .name = "type", .length_out = &type_length);
        (void)EMBED_CALL(debug_pane_rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put_n(&key_line, args->text, args->length);
        mmgr_line_ch(&key_line, '/');
        mmgr_line_put_n(&key_line, (name != EMBED_NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        const int opens = reference != 0LL;
        const int open = opens && keyed &&
                         EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .flipped = &args->read->flipped, .text = key,
                                    .length = key_line.at);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != EMBED_NULL) ? name : "",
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
                                  .text = (value != EMBED_NULL) ? value : "", .length = value_length);
        entry.second_length = value_length;
        entry.third = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                                 .text = (type != EMBED_NULL) ? type : "", .length = type_length);
        entry.third_length = type_length;
        entry.key = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store, .text = key,
                               .length = keyed ? key_line.at : 0ULL);
        entry.key_length = keyed ? key_line.at : 0ULL;
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                      .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                      .src = &entry,
                                                                      .bytes = EMBED_SIZEOF(DebugPaneEntry)});
        if (open && (args->depth < DEBUG_DEPTH))
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .read = args->read, .store = args->store,
                       .reference = reference, .depth = args->depth + 1u, .text = key, .length = key_line.at);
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
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    if (!args->framed)
    {
        return;
    }
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = args->read->session,
                                                                               .frame = args->reference,
                                                                               .expression = args->text,
                                                                               .has_frame = 1,
                                                                               .context_text = "watch"});
    Json json = {0};
    const unsigned int root = (evaluated && mmgr_line_ok(&out))
                                  ? EMBED_CALL(debug_pane_rows_answer_read, DebugPaneRowsCtx, .tree = &json,
                                               .text = scratch, .length = out.at)
                                  : JSON_NONE;
    unsigned long long value_length = 0ULL;
    unsigned long long type_length = 0ULL;
    const char *const value = (root != JSON_NONE)
                                  ? EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = root,
                                               .name = "value", .length_out = &value_length)
                                  : EMBED_NULL;
    const char *const type = (root != JSON_NONE) ? EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json,
                                                              .node = root, .name = "type", .length_out = &type_length)
                                                 : EMBED_NULL;
    const int failed = value == EMBED_NULL;
    const unsigned long long refused = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL;
    entry.failed = failed ? 1u : 0u;
    entry.second = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                              .text = failed ? why : value, .length = failed ? refused : value_length);
    entry.second_length = failed ? refused : value_length;
    entry.third = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                             .text = (type != EMBED_NULL) ? type : "", .length = type_length);
    entry.third_length = type_length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
}

// the chosen frame's scopes put into the store, each open one's variables under it
EMBED_INLINE void rows_scopes(const DebugPaneRowsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int answered = s_debug_pane.requests->scopes(&(DebugOutErrMsgCfg){
        .out = &out, .err_msg = &err_msg, .id = args->read->session, .frame = args->reference, .has_frame = 1});
    Json json = {0};
    const unsigned int root = (answered && mmgr_line_ok(&out))
                                  ? EMBED_CALL(debug_pane_rows_answer_read, DebugPaneRowsCtx, .tree = &json,
                                               .text = scratch, .length = out.at)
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
        const char *const name = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                            .name = "name", .length_out = &name_length);
        (void)EMBED_CALL(debug_pane_rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "reference",
                         .value = &reference);
        const int expensive = EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = one, .name = "expensive"));
        char key[ROWS_KEY];
        VerbaLinea key_line = {key, EMBED_SIZEOF(key), 0ULL};
        mmgr_line_put(&key_line, "scope:");
        mmgr_line_put_n(&key_line, (name != EMBED_NULL) ? name : "", name_length);
        const int keyed = mmgr_line_ok(&key_line);
        // the first scope, a frame's own variables, is open until a close. The rest, and one that the adapter reports
        // as slow to read, stay shut until an open
        const int first = (at == 0u) && !expensive;
        const int flipped = keyed && EMBED_CALL(rows_flipped, DebugPaneRowsCtx, .flipped = &args->read->flipped,
                                                .text = key, .length = key_line.at);
        const int opens = reference != 0LL;
        const int open = opens && (first != flipped);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = args->store, .text = (name != EMBED_NULL) ? name : "",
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
                                                                      .bytes = EMBED_SIZEOF(DebugPaneEntry)});
        if (open)
        {
            EMBED_CALL(rows_variables_under, DebugPaneRowsCtx, .read = args->read, .store = args->store,
                       .reference = reference, .depth = 1u, .text = key, .length = key_line.at);
        }
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
}

// the watches of `read` and then, where a frame is `framed`, its scopes, put into the variables of `read`. With no
// frame it sends no request
EMBED_INLINE void rows_variables_built(const DebugPaneRowsCtx *args)
{
    DebugPaneRead *const read = args->read;
    DebugPaneStore *const watches = &read->watches;
    for (unsigned int at = 0u; at < watches->count; at += 1u)
    {
        DebugPaneEntry watch;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = watches->entry,
                                                                     .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                     .dst = &watch,
                                                                     .bytes = EMBED_SIZEOF(DebugPaneEntry)});
        char expression[DEBUG_FIELD_MAX];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = watches, .offset = watch.text,
                   .length = watch.text_length, .text_out = expression, .capacity = EMBED_SIZEOF(expression));
        EMBED_CALL(rows_watch, DebugPaneRowsCtx, .read = read, .store = &read->variables, .text = expression,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = EMBED_SIZEOF(expression)}),
                   .reference = read->frame, .framed = read->framed);
    }
    if (read->framed)
    {
        EMBED_CALL(rows_scopes, DebugPaneRowsCtx, .read = read, .store = &read->variables, .reference = read->frame);
    }
}

// the entry `at` of the store `flipped` put after the store `store` with its texts. 1, or 0 where the cells cannot meet
// it
EMBED_INLINE int rows_entry_copied(const DebugPaneRowsCtx *args)
{
    DebugPaneEntry entry;
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->flipped->entry,
                                                                 .offset = DEBUG_PANE_ENTRY_AT(args->at),
                                                                 .dst = &entry,
                                                                 .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    unsigned long long *const offsets[4] = {&entry.text, &entry.second, &entry.third, &entry.key};
    const unsigned long long lengths[4] = {entry.text_length, entry.second_length, entry.third_length,
                                           entry.key_length};
    int copied = 1;
    for (unsigned int each = 0u; copied && (each < 4u); each += 1u)
    {
        char *const bytes = g_platform_guard->temporary_buf_alloc(lengths[each] + 1ULL, g_debug_pane_owner);
        copied = bytes != EMBED_NULL;
        if (copied)
        {
            EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->flipped,
                       .offset = *offsets[each], .length = lengths[each], .text_out = bytes,
                       .capacity = lengths[each] + 1ULL);
            *offsets[each] = EMBED_CALL(debug_pane_internal.text_put, DebugDebugPaneCtx, .store = args->store,
                                        .text = bytes, .length = lengths[each]);
            copied = *offsets[each] != DEBUG_PANE_NONE;
        }
        g_platform_guard->buf_release(bytes, g_debug_pane_owner);
    }
    const unsigned int place = copied
                                   ? EMBED_CALL(debug_pane_internal.entry_put, DebugDebugPaneCtx, .store = args->store)
                                   : DEBUG_PANE_NO_ENTRY;
    if (place == DEBUG_PANE_NO_ENTRY)
    {
        return 0;
    }
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = args->store->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(place),
                                                                  .src = &entry,
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    return 1;
}

// the entries of the store `from` but the one at `skip` copied into `into`, which holds none
static void pane_store_copied(DebugPaneStore *from, DebugPaneStore *into, unsigned int skip)
{
    int copied = 1;
    for (unsigned int at = 0u; copied && (at < from->count); at += 1u)
    {
        copied =
            (at == skip) || EMBED_CALL(rows_entry_copied, DebugPaneRowsCtx, .flipped = from, .store = into, .at = at);
    }
}

static void debug_pane_variables_read(const DebugDebugPaneCtx *args)
{
    const int paused = s_debug_pane.has_session && s_debug_pane.paused;
    // the thread reads the values of a stop, and the rows of the store stay until they come
    s_pane_wanted.variables = paused;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_pane_wanted.root,
                                         .src = (args->root != EMBED_NULL) ? args->root : "",
                                         .cap = EMBED_SIZEOF(s_pane_wanted.root)});
    if (!paused || (s_debug_pane.frames.count == 0u))
    {
        // the watches with no value, which need no request. The record borrows the store of the watches
        DebugPaneRead read = {0};
        read.watches = s_debug_pane.watches;
        EMBED_CALL(rows_variables_built, DebugPaneRowsCtx, .read = &read);
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.variables);
        s_debug_pane.variables = read.variables;
    }
    if (paused)
    {
        pane_work_next();
    }
}

// the first thread that the adapter of `session` lists, into `thread`. 1, or 0 with why given where it lists none
static int pane_thread_first(unsigned long long session, long long *thread, VerbaLinea *err_msg)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return 0;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    Json json = {0};
    const int answered =
        s_debug_pane.requests->threads(&(DebugOutErrMsgIdStepCfg){.out = &out, .err_msg = err_msg, .id = session});
    const unsigned int threads = (answered && mmgr_line_ok(&out))
                                     ? EMBED_CALL(debug_pane_rows_answer_read, DebugPaneRowsCtx, .tree = &json,
                                                  .text = scratch, .length = out.at)
                                     : JSON_NONE;
    const int found =
        (threads != JSON_NONE) && EMBED_CALL(debug_pane_rows_number, DebugPaneRowsCtx, .json = &json,
                                             .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                                .json_read = &json, .array = threads, .index = 0u),
                                             .name = "id", .value = thread);
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    return found;
}

// the frames of the stopped thread read into the frames of `read`
EMBED_INLINE void rows_frames_read(const DebugPaneRowsCtx *args)
{
    DebugPaneRead *const read = args->read;
    char *const scratch = g_platform_guard->temporary_buf_alloc(ROWS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, ROWS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // a stop that carries no thread stops the first the adapter lists
    if (!read->has_thread)
    {
        read->has_thread = pane_thread_first(read->session, &read->thread, &err_msg);
    }
    Json json = {0};
    // the tree's root rides the request's context, which the path writer reads and never writes
    const int answered =
        read->has_thread && s_debug_pane.requests->stack(&(DebugOutErrMsgIdThreadCfg){.out = &out,
                                                                                      .err_msg = &err_msg,
                                                                                      .id = read->session,
                                                                                      .thread = read->thread,
                                                                                      .named = debug_pane_path_written,
                                                                                      .context = read->root});
    const unsigned int root = (answered && mmgr_line_ok(&out))
                                  ? EMBED_CALL(debug_pane_rows_answer_read, DebugPaneRowsCtx, .tree = &json,
                                               .text = scratch, .length = out.at)
                                  : JSON_NONE;
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    DebugPaneStore *const frames = &read->frames;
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
        const char *const name = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                            .name = "name", .length_out = &name_length);
        const char *const path = EMBED_CALL(debug_pane_rows_member, DebugPaneRowsCtx, .json = &json, .node = one,
                                            .name = "path", .length_out = &path_length);
        (void)EMBED_CALL(debug_pane_rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "id",
                         .value = &id);
        (void)EMBED_CALL(debug_pane_rows_number, DebugPaneRowsCtx, .json = &json, .node = one, .name = "line",
                         .value = &line);
        DebugPaneEntry entry;
        const unsigned int place =
            EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = frames, .text = (name != EMBED_NULL) ? name : "",
                       .length = name_length, .entry_out = &entry);
        if (place == DEBUG_PANE_NO_ENTRY)
        {
            break;
        }
        entry.type = DEBUG_ROW_FRAME;
        entry.reference = id;
        // the request writes a line counted from 0 in its low 32 bits
        entry.line = (unsigned int)(line & 0xffffffffLL);
        if (path != EMBED_NULL)
        {
            // the file's name, the last part of its path, and its line counted from 1
            unsigned long long base = 0ULL;
            for (unsigned long long each = 0ULL; each < path_length; each += 1ULL)
            {
                base = ((path[each] == '/') || (path[each] == '\\')) ? each + 1ULL : base;
            }
            char where[PATH_MAX_LEN + 16u];
            VerbaLinea where_line = {where, EMBED_SIZEOF(where), 0ULL};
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
                                                                      .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
}

static void debug_pane_ended(const DebugDebugPaneCtx *args)
{
    s_pane_run += 1u;
    s_pane_wanted.frames = 0;
    EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
    if (s_debug_pane.session_texts != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(s_debug_pane.session_texts, g_debug_pane_owner);
    }
    s_debug_pane.session_texts = EMBED_NULL;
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
    embed_word front = 0u;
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
        (grown != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(live + 1ULL, g_debug_pane_owner) : EMBED_NULL;
    if (copied == EMBED_NULL)
    {
        if (grown != EMBED_NULL)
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
    if (console->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(console->text, g_debug_pane_owner);
    }
    console->text = grown;
    console->size = size;
    console->used = used;
    return 1;
}

// a line put after the console's last. The ring sits over its segments at the first line. Past DEBUG_CONSOLE_LINES,
// the call releases the oldest line. The line, EMBED_NULL where the cells cannot meet it
EMBED_INLINE DebugPaneEntry *rows_console_line(const DebugPaneRowsCtx *args)
{
    (void)args;
    DebugPaneStore *const console = &s_debug_pane.console;
    if (console->ring_entry == EMBED_NULL)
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
                                           .segment_bytes = EMBED_SIZEOF(DebugPaneEntry)});
    }
    if (anularis.seg_inflight(&(AnularisCfg){.ring = &console->ring}) == DEBUG_CONSOLE_LINES)
    {
        anularis.seg_release(&(AnularisCfg){.ring = &console->ring});
    }
    embed_word segment = 0u;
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
            (console->count != 0u) ? EMBED_CALL(rows_console_at, DebugPaneRowsCtx, .at = console->count - 1u)
                                   : EMBED_NULL;
        const int runs_on = (last != EMBED_NULL) && (last->line_type == args->type) && !last->ended;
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
            if (line == EMBED_NULL)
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
               .length = entry->text_length, .text_out = row->text_copied, .capacity = EMBED_SIZEOF(row->text_copied));
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->store, .offset = entry->second,
               .length = entry->second_length, .text_out = row->second_copied,
               .capacity = EMBED_SIZEOF(row->second_copied));
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = args->store, .offset = entry->third,
               .length = entry->third_length, .text_out = row->third_copied,
               .capacity = EMBED_SIZEOF(row->third_copied));
    row->text = row->text_copied;
    row->text_length = cellul.len(&(CatenaFinitaCfg){.src = row->text_copied, .cap = EMBED_SIZEOF(row->text_copied)});
    row->second = row->second_copied;
    row->second_length =
        cellul.len(&(CatenaFinitaCfg){.src = row->second_copied, .cap = EMBED_SIZEOF(row->second_copied)});
    row->third = row->third_copied;
    row->third_length =
        cellul.len(&(CatenaFinitaCfg){.src = row->third_copied, .cap = EMBED_SIZEOF(row->third_copied)});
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
        // at a stop whose rows did not come yet, the notice is the status line, which tells why the program stopped
        const char *const notice = s_debug_pane.paused                    ? s_debug_pane.status
                                   : (args->view == DEBUG_VIEW_VARIABLES) ? ROWS_VARIABLES_NONE
                                   : s_debug_pane.has_session             ? ROWS_FRAMES_RUNNING
                                                                          : ROWS_FRAMES_NONE;
        row->type = DEBUG_ROW_NOTICE;
        row->text = notice;
        row->text_length = cellul.len(&(CatenaFinitaCfg){.src = notice, .cap = ERR_MSG_MAX_LEN});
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
                                                                     .bytes = EMBED_SIZEOF(DebugPaneEntry)});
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
                                                                 .bytes = EMBED_SIZEOF(DebugPaneEntry)});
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
                                                                         .bytes = EMBED_SIZEOF(DebugPaneEntry)});
            char expression[DEBUG_FIELD_MAX];
            EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = watches, .offset = watch.text,
                       .length = watch.text_length, .text_out = expression, .capacity = EMBED_SIZEOF(expression));
            DebugPaneEntry retained;
            (void)EMBED_CALL(rows_entry, DebugPaneRowsCtx, .store = &left, .text = expression,
                             .length =
                                 cellul.len(&(CatenaFinitaCfg){.src = expression, .cap = EMBED_SIZEOF(expression)}),
                             .entry_out = &retained);
        }
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = watches);
        *watches = left;
        // the row goes at once, because the place of a watch's row is the place of the watch
        DebugPaneStore rows = {0};
        pane_store_copied(variables, &rows, args->at);
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = variables);
        *variables = rows;
    }
    else if (entry.opens && (entry.key_length != 0ULL))
    {
        char key[ROWS_KEY];
        EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = variables, .offset = entry.key,
                   .length = entry.key_length, .text_out = key, .capacity = EMBED_SIZEOF(key));
        EMBED_CALL(rows_flip, DebugPaneRowsCtx, .text = key,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = EMBED_SIZEOF(key)}));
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
                                                                 .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    // the path outlives the call, read into the pane's own bytes
    static char s_pressed_path[PATH_MAX_LEN];
    EMBED_CALL(debug_pane_internal.text_read, DebugDebugPaneCtx, .store = frames, .offset = entry.third,
               .length = entry.third_length, .text_out = s_pressed_path, .capacity = EMBED_SIZEOF(s_pressed_path));
    if ((entry.third_length == 0ULL) ||
        EMBED_CALL(debug_pane_rows_absolute, DebugPaneRowsCtx, .text = s_pressed_path, .length = entry.third_length))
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

// the bytes of a scratch that an evaluation's answer goes into, and the sentence of an evaluation with no session.
// Last, the placeholders of the fields
#define BAR_ANSWER (1ULL << 20u)
#define BAR_NONE command_line_message("debug-pane-commands.nothing-debugged")
#define BAR_WATCH command_line_message("debug-pane-bar.watch")
#define BAR_EVALUATE command_line_message("debug-pane-bar.evaluate")
#define BAR_ENDED command_line_message("debug-pane.ended")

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
    const char *const label = (listed && (row.label != EMBED_NULL)) ? command_line_message(row.label) : step->command;
    *args->item = (DebugBarItem){step->command,
                                 label,
                                 cellul.len(&(CatenaFinitaCfg){.src = label, .cap = LABEL_MAX_LEN}),
                                 step->command,
                                 (listed && (row.keys != EMBED_NULL)) ? row.keys : "",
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
    return (s_debug_pane.session_texts != EMBED_NULL) && (s_debug_pane.language_length == 6ULL) &&
           (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = s_debug_pane.session_texts,
                                                                      .offset = s_debug_pane.language_at,
                                                                      .src = "python",
                                                                      .bytes = 7ULL}) == 0);
}

// the end of a session as a job of the jobs' ring. The run holds a pass of the pool
static void pane_stop_run(void *context)
{
    PaneStop *const stop = context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    s_debug_pane.requests->stop(&(DebugCfg){.id = stop->session});
    void (*const woken)(void) = s_debug_pane.woken;
    EMBED_ATOMIC_STORE(&stop->ended, 1u);
    if (woken != EMBED_NULL)
    {
        woken();
    }
    platform_pool_pass_left(&pass);
}

// The session `session` ended on a thread of its own, because an adapter can take seconds to end. It waits for no
// request of the pane, which the end of the adapter ends
static void pane_stop_sent(unsigned long long session)
{
    PaneStop *stop = EMBED_NULL;
    for (unsigned int at = 0u; (stop == EMBED_NULL) && (at < PANE_STOPS); at += 1u)
    {
        stop = s_pane_stops[at].going ? EMBED_NULL : &s_pane_stops[at];
    }
    if (stop == EMBED_NULL)
    {
        s_debug_pane.requests->stop(&(DebugCfg){.id = session});
        return;
    }
    stop->session = session;
    stop->going = 1;
    EMBED_ATOMIC_STORE(&stop->ended, 0u);
    stop->thread = (Thread){pane_stop_run, stop, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &stop->thread))
    {
        pane_stop_run(stop);
    }
}

static void pane_stops_ended(void)
{
    for (unsigned int at = 0u; at < PANE_STOPS; at += 1u)
    {
        PaneStop *const stop = &s_pane_stops[at];
        if (stop->going && (EMBED_ATOMIC_LOAD(&stop->ended) != 0u))
        {
            EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &stop->thread);
            stop->going = 0;
        }
    }
}

unsigned long long debug_pane_session(const DebugPaneBarCfg *args)
{
    (void)args;
    return s_debug_pane.has_session ? s_debug_pane.session : 0ULL;
}

void debug_pane_let_go(const DebugPaneBarCfg *args)
{
    EMBED_CALL(debug_pane_internal.ended, DebugDebugPaneCtx, .text = BAR_ENDED,
               .length = cellul.len(&(CatenaFinitaCfg){.src = BAR_ENDED, .cap = 256ULL}), .root = args->root);
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
}

// a step forward that did not go: the followed session at its stop again, with its frames read again
static void pane_step_refused(const char *root)
{
    s_debug_pane.paused = 1;
    pane_frames_wanted(root);
    pane_stopped_said();
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = root);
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
        pane_stop_sent(s_debug_pane.session);
        debug_pane_let_go(args);
        return 1;
    }
    if (step->how == EMBED_NULL)
    {
        return 0;
    }
    DebugPaneAct act = {0};
    act.type = DEBUG_ACT_STEP;
    act.at = args->at;
    act.across = (args->at == DEBUG_STEP_INTO) && EMBED_CALL(bar_python, DebugPaneBarCtx, .root = args->root);
    if (args->at != DEBUG_STEP_PAUSE)
    {
        // The program runs on: its frames go until it stops again. The pane shows that at once, because a stop can come
        // before the step takes the answer. A refusal brings the stop back (pane_act_landed)
        s_debug_pane.paused = 0;
        s_pane_run += 1u;
        s_pane_wanted.frames = 0;
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
        EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
        EMBED_CALL(debug_pane_internal.running_said, DebugDebugPaneCtx, .root = args->root);
    }
    const int put = pane_act_put(&act, "", 0ULL, args->root);
    if (!put)
    {
        pane_step_refused(args->root);
    }
    EMBED_CALL(debug_pane_internal.bar_settle, DebugDebugPaneCtx, .root = args->root);
    return put;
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
    VerbaLinea start = {s_debug_pane.start, EMBED_SIZEOF(s_debug_pane.start), 0ULL};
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

// the field's text of the view displayed, EMBED_NULL where the view has no field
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
        return EMBED_NULL;
    }
}

void debug_pane_field(const DebugPaneInputCfg *args)
{
    const Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    const char *const placeholder = (s_debug_pane.view == DEBUG_VIEW_VARIABLES) ? BAR_WATCH
                                    : (typed != EMBED_NULL)                     ? BAR_EVALUATE
                                                                                : "";
    // the field's text copied out of the typed text's cell into the bar's own buffer, which the caller reads before the
    // next field read
    static char s_field_text[DEBUG_FIELD_MAX];
    const unsigned long long length = (typed != EMBED_NULL)
                                          ? EMBED_CALL(text_typed.copy, TypedCfg, .typed_read = typed,
                                                       .dst = s_field_text, .capacity = EMBED_SIZEOF(s_field_text))
                                          : 0ULL;
    s_field_text[length] = '\0';
    *args->field_out =
        (DebugPaneField){s_field_text, length, placeholder,
                         cellul.len(&(CatenaFinitaCfg){.src = placeholder, .cap = 64ULL}), typed != EMBED_NULL};
}

void debug_pane_type(const DebugPaneInputCfg *args)
{
    Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == EMBED_NULL)
    {
        return;
    }
    EMBED_CALL(text_typed.put, TypedCfg, .typed = typed, .text = args->text, .size = args->size, .max = DEBUG_FIELD_MAX,
               .owner = g_debug_pane_owner);
}

// an expression evaluated in the chosen frame, or with no frame where the session runs, and written to the console. The
// expression goes as an input line at once. As the answer comes, its value goes as a result line, or the refusal as an
// error line. Where the session waits at a stop, the thread then reads the variables again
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
    DebugPaneAct act = {0};
    act.type = DEBUG_ACT_EVALUATE;
    (void)pane_act_put(&act, args->text, args->length, args->root);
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
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = watches->entry,
                                                                  .offset = DEBUG_PANE_ENTRY_AT(at),
                                                                  .src = &entry,
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = args->root);
}

int debug_pane_key(const DebugPaneInputCfg *args)
{
    Typed *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == EMBED_NULL)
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
        EMBED_CALL(text_typed.copy, TypedCfg, .typed = typed, .dst = bytes, .capacity = EMBED_SIZEOF(bytes));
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

// `text` with a line end after it written as `type`: into the lines of the act, or to the console
EMBED_INLINE void commands_said(const CommandsCtx *args)
{
    pane_said(args->lines, args->text, cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = DEBUG_ROW_TEXT}),
              args->type);
}

// the command and its words written to the console as an input line, as the field's evaluations are
EMBED_INLINE void commands_asked(const CommandsCtx *args)
{
    char text[DEBUG_ROW_TEXT];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&line, "> ");
    mmgr_line_put(&line, args->name);
    for (unsigned int at = 0u; at < args->at; at += 1u)
    {
        mmgr_line_ch(&line, ' ');
        mmgr_line_put(&line, args->words[at]);
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_INPUT);
}

// the refusal `text` written as an error line: 0
EMBED_INLINE int commands_refused(const CommandsCtx *args)
{
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = args->text, .type = DEBUG_LINE_STDERR);
    return 0;
}

// the error of a request, else `text`, written as an error line: 0
EMBED_INLINE int commands_failed(const CommandsCtx *args)
{
    const unsigned long long length = mmgr_line_finish(args->out);
    return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                      .text = (length != 0ULL) ? args->out->out : args->text);
}

// whether the pane follows a session that waits at a stop. Where it does not, the reason goes to the console
EMBED_INLINE int commands_paused(const CommandsCtx *args)
{
    (void)args;
    if (!s_debug_pane.has_session)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines, .text = COMMANDS_NONE);
    }
    if (!s_debug_pane.paused)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines, .text = COMMANDS_RUNNING);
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
                                                                  .bytes = EMBED_SIZEOF(DebugPaneEntry)});
}

// `name` evaluated in the frame of the act. Its value goes into `value_out`, and the address of its bytes into `path`
// where that is not EMBED_NULL, empty where it has none. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_evaluated(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = args->act->session,
                                                                               .frame = args->act->reference,
                                                                               .expression = args->name,
                                                                               .has_frame = args->act->framed,
                                                                               .context_text = "hover"});
    Json json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    const int valued =
        (root != JSON_NONE) && EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = root,
                                          .name = "value", .value_out = args->value_out, .capacity = args->capacity);
    if (valued && (args->path != EMBED_NULL) &&
        !EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = root, .name = "memory",
                    .value_out = args->path, .capacity = NAME_MAX_LEN))
    {
        args->path[0] = '\0';
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!valued)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-cannot-evaluate-name"));
    }
    return 1;
}

// the `count` bytes at the address `text` written to the console, a row of COMMANDS_ROW_BYTES a line with its address
EMBED_INLINE int commands_memory(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int read =
        s_debug_pane.requests->memory(&(DebugOutErrMsgIdReferenceOffsetCfg){.out = &out,
                                                                            .err_msg = &err_msg,
                                                                            .id = args->act->session,
                                                                            .reference_text = args->text,
                                                                            .offset = 0LL,
                                                                            .count = COMMANDS_MEMORY_BYTES});
    Json json = {0};
    const unsigned int root =
        (read && mmgr_line_ok(&out))
            ? EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    long long base = 0LL;
    char address[NAME_MAX_LEN];
    const int addressed = (root != JSON_NONE) &&
                          EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = root,
                                     .name = "address", .value_out = address, .capacity = EMBED_SIZEOF(address)) &&
                          EMBED_CALL(debug_pane_commands_number, CommandsCtx, .text = address, .reference_out = &base);
    const unsigned int bytes = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = root, .name = "bytes");
    unsigned int at = 0u;
    char text[DEBUG_ROW_TEXT];
    VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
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
            EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
        }
    }
    if ((at % COMMANDS_ROW_BYTES) != 0u)
    {
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!addressed || (at == 0u))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-reads-no-memory"));
    }
    return 1;
}

// each instruction of the array of the answer at `text`, `length` bytes, written as its address and its text. Where
// the answer holds the name of its function first, that goes first. 1, or 0 where the answer holds none
EMBED_INLINE int commands_code_written(const CommandsCtx *args)
{
    Json json = {0};
    const unsigned int root = EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json,
                                         .text = args->text, .length = args->length);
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
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put_n(&line, name, length);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_CONSOLE);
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
        if (!EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = one, .name = "address",
                        .value_out = address, .capacity = EMBED_SIZEOF(address)))
        {
            address[0] = '\0';
        }
        if (!EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = one, .name = "text",
                        .value_out = instruction, .capacity = EMBED_SIZEOF(instruction)))
        {
            instruction[0] = '\0';
        }
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, address);
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, instruction);
        (void)mmgr_line_finish(&line);
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    return at != 0u;
}

// The code of the frame `at` of the stopped thread. For a Python file, that is the bytecode of its line. Else it is the
// instructions about the place that it runs. 1, or 0 with the refusal on the console
EMBED_INLINE int commands_frame_code(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    // the stack read again for the place each frame runs at, which the rows do not keep
    const int stacked = args->act->has_thread &&
                        s_debug_pane.requests->stack(&(DebugOutErrMsgIdThreadCfg){.out = &out,
                                                                                  .err_msg = &err_msg,
                                                                                  .id = args->act->session,
                                                                                  .thread = args->act->thread,
                                                                                  .named = debug_pane_path_written,
                                                                                  .context = args->root}) &&
                        mmgr_line_ok(&out);
    Json json = {0};
    const unsigned int root = stacked ? EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json,
                                                   .text = scratch, .length = out.at)
                                      : JSON_NONE;
    const unsigned int frame = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = &json,
                                          .array = root, .index = args->at);
    char path[PATH_MAX_LEN];
    char place[NAME_MAX_LEN];
    long long line = 0LL;
    const int pathed =
        (frame != JSON_NONE) && EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = frame,
                                           .name = "path", .value_out = path, .capacity = EMBED_SIZEOF(path));
    const int placed =
        (frame != JSON_NONE) && EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = frame,
                                           .name = "ip", .value_out = place, .capacity = EMBED_SIZEOF(place));
    (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                        .object = frame, .name = "line"),
                     .value = &line);
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    out.at = 0ULL;
    err_msg.at = 0ULL;
    const unsigned long long path_length =
        pathed ? cellul.len(&(CatenaFinitaCfg){.src = path, .cap = EMBED_SIZEOF(path)}) : 0ULL;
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
                                                                                .id = args->act->session,
                                                                                .reference_text = place,
                                                                                .offset = -COMMANDS_INSTRUCTIONS_BEFORE,
                                                                                .count_i64 = COMMANDS_INSTRUCTIONS});
    }
    const int written =
        answered && mmgr_line_ok(&out) &&
        EMBED_CALL(commands_code_written, CommandsCtx, .lines = args->lines, .text = scratch, .length = out.at);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (!written)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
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
            .cell = store->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .dst = &entry, .bytes = EMBED_SIZEOF(entry)});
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
                   .offset = entry.text, .length = entry.text_length, .text_out = text, .capacity = EMBED_SIZEOF(text));
        if (cellul.eq(&(CatenaFinitaCfg){.src = text, .other = args->name, .cap = EMBED_SIZEOF(text)}))
        {
            // the holder of a variable deeper than the first level is the nearest row above it one level up
            for (unsigned int up = at; (entry.depth > 1u) && (up > 0u); up -= 1u)
            {
                DebugPaneEntry above;
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = store->entry,
                                                                             .offset = DEBUG_PANE_ENTRY_AT(up - 1u),
                                                                             .dst = &above,
                                                                             .bytes = EMBED_SIZEOF(above)});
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

// the sentence that the session stops on the exception `name`, or not, into `value_out`
EMBED_INLINE void commands_exception_said(const CommandsCtx *args)
{
    VerbaLinea said = {args->value_out, args->capacity, 0ULL};
    command_line_message_put(&(MessageCfg){.id = (args->on) ? "debug-pane-commands.session-stops"
                                                            : "debug-pane-commands.session-does-not-stop",
                                           .out = &said,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&said);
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
            return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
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
    EMBED_CALL(commands_exception_said, CommandsCtx, .name = args->name, .on = args->on, .value_out = text,
               .capacity = EMBED_SIZEOF(text));
    if (!s_debug_pane.has_session)
    {
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_CONSOLE);
        return 1;
    }
    char listed[(CLI_DEBUG_FILTERS * (NAME_MAX_LEN + 3u)) + 2u];
    VerbaLinea list = {listed, EMBED_SIZEOF(listed), 0ULL};
    EMBED_CALL(commands_exceptions_written, CommandsCtx, .out = &list);
    DebugPaneAct act = {0};
    act.type = DEBUG_ACT_EXCEPTIONS;
    act.on = args->on;
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = act.second, .src = args->name, .cap = EMBED_SIZEOF(act.second)});
    return pane_act_put(&act, listed, mmgr_line_ok(&list) ? list.at : 0ULL, args->root);
}

// the set of exceptions of the act, a JSON array at `text`, sent to its session. The console then names the filter that
// went in or out
EMBED_INLINE int commands_exceptions_sent(const CommandsCtx *args)
{
    Json json = {0};
    const unsigned int root = EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json,
                                         .text = args->text, .length = args->length);
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, EMBED_SIZEOF(answer), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int sent = (root != JSON_NONE) &&
                     s_debug_pane.requests->exceptions(&(DebugJsonCfg){
                         .json = &json, .out = &out, .err_msg = &err_msg, .id = args->act->session, .on = root});
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    if (!sent)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-refused-set-exceptions"));
    }
    char text[DEBUG_ROW_TEXT];
    EMBED_CALL(commands_exception_said, CommandsCtx, .name = args->act->second, .on = args->act->on, .value_out = text,
               .capacity = EMBED_SIZEOF(text));
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_CONSOLE);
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
            return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                              .text = command_line_message("debug-pane-commands.stepping-takes-mine-all"));
        }
        if ((args->at - 1u) > COMMANDS_SKIPS)
        {
            return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                              .text = command_line_message("debug-pane-commands.stepping-skips-16-patterns"));
        }
        for (unsigned int at = 1u; at < args->at; at += 1u)
        {
            if (cellul.len(&(CatenaFinitaCfg){.src = words[at], .cap = NAME_MAX_LEN}) >= NAME_MAX_LEN)
            {
                return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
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
    VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&said, (s_commands.others_too) ? command_line_message("debug-pane-commands.step-goes-into-all")
                                                 : command_line_message("debug-pane-commands.step-stays-your-own"));
    if (s_commands.skips != 0u)
    {
        // the skipped patterns as one list, then the sentence that names them
        char skips[DEBUG_ROW_TEXT];
        VerbaLinea skips_line = {skips, EMBED_SIZEOF(skips), 0ULL};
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
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_CONSOLE);
    return 1;
}

// Retain Value and Compare with Retained. A value kept takes the place of the last one kept for the same name
EMBED_INLINE int commands_retain(const CommandsCtx *args)
{
    const char *const name = args->name;
    char value[DEBUG_ROW_TEXT];
    if (!EMBED_CALL(commands_evaluated, CommandsCtx, .lines = args->lines, .act = args->act, .name = name,
                    .value_out = value, .capacity = EMBED_SIZEOF(value)))
    {
        return 0;
    }
    char text[DEBUG_ROW_TEXT * 2u];
    VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
    if (args->on)
    {
        unsigned int at = EMBED_CALL(commands_retained_at, CommandsCtx, .name = name);
        if (at == COMMANDS_RETAINED)
        {
            if (s_commands.retained_count == COMMANDS_RETAINED)
            {
                // the oldest value kept goes for the new one
                s_commands.retained_count -= 1u;
                memor.move_down(&(MemoriaCfg){.dst = &s_commands.retained[0],
                                              .src = &s_commands.retained[1],
                                              .bytes = s_commands.retained_count * EMBED_SIZEOF(CommandsRetained)});
            }
            at = s_commands.retained_count;
            s_commands.retained_count += 1u;
        }
        (void)cellul.copy(&(CatenaFinitaCfg){.dst = s_commands.retained[at].name, .src = name, .cap = NAME_MAX_LEN});
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = s_commands.retained[at].value, .src = value, .cap = DEBUG_ROW_TEXT});
        mmgr_line_put(&said, "Retained ");
        mmgr_line_put(&said, name);
        mmgr_line_put(&said, " = ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
        return 1;
    }
    const char *const kept_name = (args->act->second[0] != '\0') ? args->act->second : name;
    const unsigned int kept = EMBED_CALL(commands_retained_at, CommandsCtx, .name = kept_name);
    if (kept == COMMANDS_RETAINED)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.no-value-name-retained"));
    }
    const int same =
        cellul.eq(&(CatenaFinitaCfg){.src = value, .other = s_commands.retained[kept].value, .cap = DEBUG_ROW_TEXT});
    command_line_message_put(&(MessageCfg){
        .id = same ? "debug-pane-commands.value-same-as-retained" : "debug-pane-commands.value-and-retained",
        .out = &said,
        .names = (const char *const[]){"name", "value", "retained"},
        .values = (const char *const[]){name, value, s_commands.retained[kept].value},
        .count = 3u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
    return 1;
}

// a stop of the act where data changes: the variable `name` of the scope or variable that holds it, or the bytes at an
// address
EMBED_INLINE int commands_data_watched(const CommandsCtx *args)
{
    const DebugPaneAct *const act = args->act;
    const int variable = act->type == DEBUG_ACT_WATCH_VARIABLE;
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, EMBED_SIZEOF(answer), 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    if (!s_debug_pane.requests->watch_data(&(DebugOutCfg){.out = &out,
                                                          .err_msg = &err_msg,
                                                          .id = act->session,
                                                          .reference = variable ? act->reference : 0LL,
                                                          .name = args->name,
                                                          .has_reference = variable,
                                                          .has_bytes = !variable,
                                                          .bytes = act->bytes}))
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.adapter-cannot-watch"));
    }
    if (!variable)
    {
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines,
                   .text = command_line_message("debug-pane-commands.program-stops-where-those"),
                   .type = DEBUG_LINE_CONSOLE);
        return 1;
    }
    char text[DEBUG_ROW_TEXT];
    VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "debug-pane-commands.program-stops-where-changes",
                                           .out = &said,
                                           .names = (const char *const[]){"name"},
                                           .values = (const char *const[]){args->name},
                                           .count = 1u});
    (void)mmgr_line_finish(&said);
    EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_CONSOLE);
    return 1;
}

// Values Through the Run: each value that `name` of the chosen frame took through a recorded run, with its step and
// line
EMBED_INLINE int commands_history(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int answered = s_debug_pane.requests->history(&(DebugOutErrMsgIdCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = args->act->session,
                                                                               .named = debug_pane_path_written,
                                                                               .context = args->root,
                                                                               .frame = args->act->reference,
                                                                               .name = args->name});
    Json json = {0};
    const unsigned int root =
        (answered && mmgr_line_ok(&out))
            ? EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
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
        if (!EMBED_CALL(debug_pane_commands_member, CommandsCtx, .json = &json, .node = one, .name = "value",
                        .value_out = value, .capacity = EMBED_SIZEOF(value)))
        {
            value[0] = '\0';
        }
        char text[DEBUG_ROW_TEXT * 2u];
        VerbaLinea said = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&said, "step ");
        mmgr_line_decimal_signed(&said, step);
        mmgr_line_put(&said, ", line ");
        mmgr_line_decimal_signed(&said, line);
        mmgr_line_put(&said, ": ");
        mmgr_line_put(&said, value);
        (void)mmgr_line_finish(&said);
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines, .text = text, .type = DEBUG_LINE_RESULT);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    if (root == JSON_NONE)
    {
        return EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                          .text = command_line_message("debug-pane-commands.values-through-run-acts"));
    }
    if (at == 0u)
    {
        EMBED_CALL(commands_said, CommandsCtx, .lines = args->lines,
                   .text = command_line_message("debug-pane-commands.run-gave-name-no"), .type = DEBUG_LINE_CONSOLE);
    }
    return 1;
}

// the expression `name` evaluated in the frame of the act for the field, `length` bytes. Its value goes as a result
// line, or the refusal as an error line
EMBED_INLINE int commands_field_evaluated(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int evaluated = s_debug_pane.requests->evaluate(&(DebugOutErrMsgCfg){.out = &out,
                                                                               .err_msg = &err_msg,
                                                                               .id = args->act->session,
                                                                               .frame = args->act->reference,
                                                                               .expression = args->name,
                                                                               .has_frame = args->act->framed,
                                                                               .context_text = "repl"});
    Json json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(debug_pane_commands_answer_read, CommandsCtx, .json = &json, .text = scratch, .length = out.at)
            : JSON_NONE;
    unsigned long long length = 0ULL;
    const char *const value =
        (root != JSON_NONE) ? EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                            .json_read = &json, .object = root, .name = "value"),
                                         .length_pointer = &length)
                            : EMBED_NULL;
    if (value != EMBED_NULL)
    {
        pane_said(args->lines, value, length, DEBUG_LINE_RESULT);
    }
    else
    {
        pane_said(args->lines, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL, DEBUG_LINE_STDERR);
    }
    g_platform_guard->buf_release(json.node, g_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    return value != EMBED_NULL;
}

// the bytecode of the line of the act in the Python file at `text`, with no session
EMBED_INLINE int commands_line_code(const CommandsCtx *args)
{
    char *const scratch = g_platform_guard->temporary_buf_alloc(COMMANDS_ANSWER, g_debug_pane_owner);
    if (scratch == EMBED_NULL)
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.pane-cannot-get-memory"));
    }
    VerbaLinea out = {scratch, COMMANDS_ANSWER, 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int written =
        s_debug_pane.requests->bytecode(&(DebugRootOutCfg){
            .root = args->root, .out = &out, .err_msg = &err_msg, .path = args->text, .line = args->act->line}) &&
        mmgr_line_ok(&out) &&
        EMBED_CALL(commands_code_written, CommandsCtx, .lines = args->lines, .text = scratch, .length = out.at);
    g_platform_guard->buf_release(scratch, g_debug_pane_owner);
    return written ? 1
                   : EMBED_CALL(commands_failed, CommandsCtx, .lines = args->lines, .out = &err_msg,
                                .text = command_line_message("debug-pane-commands.line-no-bytecode"));
}

// the bytes at the address of the variable `name` in the frame of the act
EMBED_INLINE int commands_variable_memory(const CommandsCtx *args)
{
    char value[DEBUG_ROW_TEXT];
    char address[NAME_MAX_LEN];
    if (!EMBED_CALL(commands_evaluated, CommandsCtx, .lines = args->lines, .act = args->act, .name = args->name,
                    .value_out = value, .capacity = EMBED_SIZEOF(value), .path = address))
    {
        return 0;
    }
    if (address[0] == '\0')
    {
        return EMBED_CALL(commands_refused, CommandsCtx, .lines = args->lines,
                          .text = command_line_message("debug-pane-commands.adapter-gives-variable-no"));
    }
    return EMBED_CALL(commands_memory, CommandsCtx, .lines = args->lines, .act = args->act, .text = address);
}

// ---- the work of the thread ----

// One line of an act in its text: what the line is, and its bytes after this head
typedef struct
{
    unsigned int type;
    unsigned long long length;
} PaneLineHead;

static void pane_said(PlatformText *lines, const char *text, unsigned long long length, unsigned int type)
{
    if (lines != EMBED_NULL)
    {
        const PaneLineHead head = {type, length};
        // Explicit cast reads the head as its bytes, which pane_lines_landed reads back as a head
        mmgr_line_put_n(&lines->line, (const char *)&head, EMBED_SIZEOF(head));
        mmgr_line_put_n(&lines->line, text, length);
        return;
    }
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = text, .length = length, .type = type);
    EMBED_CALL(debug_pane_internal.line_write, DebugDebugPaneCtx, .text = "\n", .length = 1ULL, .type = type);
}

static int pane_act_put(const DebugPaneAct *act, const char *text, unsigned long long length, const char *root)
{
    const CarcerMovableEntry *const cell = (s_pane_acts.count < PANE_ACTS)
                                               ? g_platform_guard->movable_buf_alloc(length + 1ULL, g_debug_pane_owner)
                                               : EMBED_NULL;
    if (cell == EMBED_NULL)
    {
        const char *const why = command_line_message("debug-pane-commands.pane-cannot-get-memory");
        pane_said(EMBED_NULL, why, cellul.len(&(CatenaFinitaCfg){.src = why, .cap = ERR_MSG_MAX_LEN}),
                  DEBUG_LINE_STDERR);
        return 0;
    }
    static const char s_end = '\0';
    if (length != 0ULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = cell, .offset = 0ULL, .src = text, .bytes = (embed_word)length});
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = cell, .offset = length, .src = &s_end, .bytes = EMBED_SIZEOF(s_end)});
    DebugPaneAct *const put = &s_pane_acts.act[(s_pane_acts.first + s_pane_acts.count) % PANE_ACTS];
    *put = *act;
    put->text = cell;
    put->length = length;
    put->session = s_debug_pane.session;
    put->thread = s_debug_pane.thread;
    put->has_thread = s_debug_pane.has_thread;
    put->run = s_pane_run;
    if (put->type != DEBUG_ACT_WATCH_VARIABLE)
    {
        // the frame that the reader chose, for an act that evaluates in it
        DebugPaneEntry chosen = {0};
        put->framed = s_debug_pane.paused &&
                      EMBED_CALL(commands_frame, CommandsCtx, .at = s_debug_pane.frame_at, .entry_out = &chosen);
        put->reference = put->framed ? chosen.reference : 0LL;
    }
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = put->root, .src = (root != EMBED_NULL) ? root : "", .cap = EMBED_SIZEOF(put->root)});
    s_pane_acts.count += 1u;
    pane_work_next();
    return 1;
}

// the step of the act sent to its session. A program that did not stop yet pauses on the first thread that the adapter
// lists
static int pane_step_sent(DebugPaneAct *act, PlatformText *lines)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    char answer[ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, EMBED_SIZEOF(answer), 0ULL};
    if (!act->has_thread && (act->at == DEBUG_STEP_PAUSE))
    {
        act->has_thread = pane_thread_first(act->session, &act->thread, &err_msg);
        if (!act->has_thread)
        {
            return 0;
        }
    }
    const int stepped =
        act->across
            ? s_debug_pane.requests->step_across(&(DebugRootOutErrMsgCfg){
                  .root = act->root, .out = &out, .err_msg = &err_msg, .id = act->session, .thread = act->thread})
            : s_debug_pane.requests->step(&(DebugOutErrMsgIdThreadHowCfg){.out = &out,
                                                                          .err_msg = &err_msg,
                                                                          .id = act->session,
                                                                          .thread = act->thread,
                                                                          .how = s_steps[act->at].how});
    if (!stepped)
    {
        pane_said(lines, why, mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL, DEBUG_LINE_STDERR);
    }
    return stepped;
}

// the act sent, with its text at `text`, and what came of it written into `lines`: 1, or 0 where the debugger refused
// it
static int pane_act_sent(DebugPaneAct *act, const char *text, PlatformText *lines)
{
    const CommandsCtx call = {.root = act->root,
                              .text = text,
                              .length = act->length,
                              .name = text,
                              .at = act->at,
                              .on = act->type == DEBUG_ACT_RETAIN,
                              .lines = lines,
                              .act = act};
    switch (act->type)
    {
    case DEBUG_ACT_STEP:
        return pane_step_sent(act, lines);
    case DEBUG_ACT_EVALUATE:
        return commands_field_evaluated(&call);
    case DEBUG_ACT_EXCEPTIONS:
        return commands_exceptions_sent(&call);
    case DEBUG_ACT_MEMORY:
        return commands_memory(&call);
    case DEBUG_ACT_WATCH_BYTES:
    case DEBUG_ACT_WATCH_VARIABLE:
        return commands_data_watched(&call);
    case DEBUG_ACT_FRAME_CODE:
        return commands_frame_code(&call);
    case DEBUG_ACT_LINE_CODE:
        return commands_line_code(&call);
    case DEBUG_ACT_RETAIN:
    case DEBUG_ACT_COMPARE:
        return commands_retain(&call);
    case DEBUG_ACT_VARIABLE_MEMORY:
        return commands_variable_memory(&call);
    default:
        return commands_history(&call);
    }
}

// The work of the thread, a job of the jobs' ring of threads.c. It holds a pass of the pool. A close of the pool ends
// each adapter first (dap.c), and the end of an adapter ends the request that waits on it
static void pane_work_run(void *context)
{
    (void)context;
    PlatformPoolPass pass;
    if (!platform_pool_pass_entered(&pass))
    {
        return;
    }
    if (s_pane_work.reads)
    {
        DebugPaneRead *const read = &s_pane_work.read;
        if (read->reads_frames)
        {
            EMBED_CALL(rows_frames_read, DebugPaneRowsCtx, .read = read);
            DebugPaneEntry top = {0};
            read->framed = read->frames.count != 0u;
            if (read->framed)
            {
                (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = read->frames.entry,
                                                                             .offset = DEBUG_PANE_ENTRY_AT(0u),
                                                                             .dst = &top,
                                                                             .bytes = EMBED_SIZEOF(top)});
            }
            read->frame = top.reference;
        }
        EMBED_CALL(rows_variables_built, DebugPaneRowsCtx, .read = read);
    }
    else
    {
        DebugPaneAct *const act = &s_pane_work.act;
        const embed_word bytes = (embed_word)act->length + 1u;
        char *const words = g_platform_guard->temporary_buf_alloc(bytes, g_debug_pane_owner);
        if (words != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = act->text, .offset = 0ULL, .dst = words, .bytes = bytes});
            s_pane_work.done = pane_act_sent(act, words, &s_pane_work.lines);
        }
        g_platform_guard->buf_release(words, g_debug_pane_owner);
    }
    void (*const woken)(void) = s_debug_pane.woken;
    EMBED_ATOMIC_STORE(&s_pane_work.ended, 1u);
    if (woken != EMBED_NULL)
    {
        woken();
    }
    platform_pool_pass_left(&pass);
}

static void pane_read_freed(DebugPaneRead *read)
{
    DebugPaneStore *const stores[4] = {&read->flipped, &read->watches, &read->frames, &read->variables};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = stores[at]);
    }
}

// the read that the pane wants put in the record of the work, with copies of what the thread reads. 1, or 0 where no
// frame is there to read
static int pane_read_begun(void)
{
    DebugPaneRead *const read = &s_pane_work.read;
    memor.set(&(MemoriaCfg){.dst = read, .val = 0, .bytes = EMBED_SIZEOF(*read)});
    DebugPaneEntry chosen = {0};
    read->reads_frames = s_pane_wanted.frames;
    read->framed = !read->reads_frames && s_debug_pane.paused &&
                   EMBED_CALL(commands_frame, CommandsCtx, .at = s_debug_pane.frame_at, .entry_out = &chosen);
    s_pane_wanted.frames = 0;
    s_pane_wanted.variables = 0;
    if (!read->reads_frames && !read->framed)
    {
        return 0;
    }
    read->frame = chosen.reference;
    read->frame_at = s_debug_pane.frame_at;
    read->session = s_debug_pane.session;
    read->thread = s_debug_pane.thread;
    read->has_thread = s_debug_pane.has_thread;
    read->run = s_pane_run;
    (void)cellul.copy(
        &(CatenaFinitaCfg){.dst = read->root, .src = s_pane_wanted.root, .cap = EMBED_SIZEOF(read->root)});
    pane_store_copied(&s_debug_pane.flipped, &read->flipped, DEBUG_PANE_NO_ENTRY);
    pane_store_copied(&s_debug_pane.watches, &read->watches, DEBUG_PANE_NO_ENTRY);
    return 1;
}

static void pane_work_next(void)
{
    if (s_pane_work.going)
    {
        return;
    }
    const int acts = s_pane_acts.count != 0u;
    if (acts)
    {
        s_pane_work.act = s_pane_acts.act[s_pane_acts.first];
        s_pane_acts.act[s_pane_acts.first].text = EMBED_NULL;
        s_pane_acts.first = (s_pane_acts.first + 1u) % PANE_ACTS;
        s_pane_acts.count -= 1u;
        platform_text_begun(&s_pane_work.lines, PANE_LINES, platform_place_g_debug_pane_owner, PLATFORM_TIER_MOVABLE);
    }
    else if ((!s_pane_wanted.frames && !s_pane_wanted.variables) || !pane_read_begun())
    {
        return;
    }
    s_pane_work.reads = !acts;
    s_pane_work.done = 0;
    s_pane_work.going = 1;
    EMBED_ATOMIC_STORE(&s_pane_work.ended, 0u);
    s_pane_work.thread = (Thread){pane_work_run, EMBED_NULL, PLATFORM_PRIORITY_WORK, {0}, 0u};
    if (!EMBED_CALL(thread_internal.job_start, ThreadCtx, .thread = &s_pane_work.thread))
    {
        pane_work_run(EMBED_NULL);
    }
}

// the lines that the act wrote put in the console in their order
static void pane_lines_landed(void)
{
    PlatformText *const lines = &s_pane_work.lines;
    const unsigned long long size = platform_text_size(lines);
    unsigned long long at = 0ULL;
    PaneLineHead head;
    while (((at + EMBED_SIZEOF(head)) <= size) && platform_text_read(lines, at, &head, EMBED_SIZEOF(head)))
    {
        at += EMBED_SIZEOF(head);
        char *const line = (head.length <= (size - at))
                               ? g_platform_guard->temporary_buf_alloc(head.length + 1ULL, g_debug_pane_owner)
                               : EMBED_NULL;
        if ((line == EMBED_NULL) || ((head.length != 0ULL) && !platform_text_read(lines, at, line, head.length)))
        {
            g_platform_guard->buf_release(line, g_debug_pane_owner);
            break;
        }
        pane_said(EMBED_NULL, line, head.length, head.type);
        g_platform_guard->buf_release(line, g_debug_pane_owner);
        at += head.length;
    }
    platform_text_ended(lines);
}

// The act that ended taken: its lines in the console. A step that the debugger refused brings back the stop that it
// left, where the session did not go on in the meantime. An expression can change values, and the thread reads them
// again
static void pane_act_landed(void)
{
    DebugPaneAct *const act = &s_pane_work.act;
    const int followed = s_debug_pane.has_session && (s_debug_pane.session == act->session);
    pane_lines_landed();
    if (followed && !s_debug_pane.has_thread && act->has_thread)
    {
        s_debug_pane.thread = act->thread;
        s_debug_pane.has_thread = 1;
    }
    if ((act->type == DEBUG_ACT_STEP) && !s_pane_work.done)
    {
        s_debug_pane.view = DEBUG_VIEW_CONSOLE;
        if (followed && (act->at != DEBUG_STEP_PAUSE) && (act->run == s_pane_run))
        {
            pane_step_refused(act->root);
        }
    }
    if ((act->type == DEBUG_ACT_EVALUATE) && followed && s_debug_pane.paused)
    {
        EMBED_CALL(debug_pane_internal.variables_read, DebugDebugPaneCtx, .root = act->root);
    }
    (void)g_platform_guard->movable_buf_release(act->text, g_debug_pane_owner);
    act->text = EMBED_NULL;
}

// The read that ended taken: its frames with the place of the stop in the status line, and its variables. A read of an
// older stop goes, and so do the variables where the pane wants them again already
static void pane_read_landed(void)
{
    DebugPaneRead *const read = &s_pane_work.read;
    const int fresh = read->run == s_pane_run;
    if (fresh && read->reads_frames)
    {
        if (!s_debug_pane.has_thread && read->has_thread)
        {
            s_debug_pane.thread = read->thread;
            s_debug_pane.has_thread = 1;
        }
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.frames);
        s_debug_pane.frames = read->frames;
        read->frames = (DebugPaneStore){0};
        pane_stopped_said();
    }
    if (fresh && !s_pane_wanted.variables && (read->frame_at == s_debug_pane.frame_at))
    {
        EMBED_CALL(debug_pane_internal.store_empty, DebugDebugPaneCtx, .store = &s_debug_pane.variables);
        s_debug_pane.variables = read->variables;
        read->variables = (DebugPaneStore){0};
    }
    pane_read_freed(read);
}

static int pane_work_ended(void)
{
    if (!s_pane_work.going || (EMBED_ATOMIC_LOAD(&s_pane_work.ended) == 0u))
    {
        return 0;
    }
    // the work ended as its last act but the wake, and its ticket ends at once after
    EMBED_CALL(thread_internal.job_waited, ThreadCtx, .thread = &s_pane_work.thread);
    // what the work brings can ask for more work, which begins after it
    if (s_pane_work.reads)
    {
        pane_read_landed();
    }
    else
    {
        pane_act_landed();
    }
    s_pane_work.going = 0;
    pane_work_next();
    return 1;
}

int debug_pane_command(const DebugPaneCommandCfg *args)
{
    const char *const name = args->name;
    const unsigned int at = EMBED_CALL(debug_pane_commands_named_at, CommandsCtx, .name = name);
    if (at >= (EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0])))
    {
        return 0;
    }
    EMBED_CALL(commands_asked, CommandsCtx, .name = name, .at = args->count, .words = args->words);
    if (args->count < s_named[at].least)
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.command-needs-word-act"));
    }
    const char *const first = (args->count != 0u) ? args->words[0] : EMBED_NULL;
    // the act of a command that sends a request, which its case fills
    DebugPaneAct act = {0};
    switch (at)
    {
    case 0u:
    case 1u:
        return EMBED_CALL(debug_pane_bar.step_run, DebugPaneBarCfg, .root = args->root, .name = name);
    case 2u:
        return EMBED_CALL(commands_exception, CommandsCtx, .root = args->root, .name = first,
                          .on = (args->count < 2u) ||
                                !cellul.eq(&(CatenaFinitaCfg){.src = args->words[1], .other = "off", .cap = 4ULL}));
    case 3u:
        return EMBED_CALL(commands_stepping, CommandsCtx, .at = args->count, .words = args->words);
    case 4u:
        act.type = DEBUG_ACT_MEMORY;
        break;
    case 5u: {
        long long bytes = (long long)COMMANDS_WATCH_BYTES;
        if ((args->count > 1u) &&
            (!EMBED_CALL(debug_pane_commands_number, CommandsCtx, .text = args->words[1], .reference_out = &bytes) ||
             (bytes <= 0LL)))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.count-bytes-no-number"));
        }
        act.type = DEBUG_ACT_WATCH_BYTES;
        // the count is a count of bytes over 0
        act.bytes = (unsigned long long)bytes;
        break;
    }
    case 6u:
    case 7u: {
        if (!s_debug_pane.has_session && (args->path != EMBED_NULL) && (at == 6u))
        {
            // with no session, the bytecode of the cursor's line of the Python file on display
            act.type = DEBUG_ACT_LINE_CODE;
            act.line = args->line;
            return pane_act_put(&act, args->path,
                                cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN}), args->root);
        }
        long long frame = (long long)s_debug_pane.frame_at;
        if ((first != EMBED_NULL) &&
            !EMBED_CALL(debug_pane_commands_number, CommandsCtx, .text = first, .reference_out = &frame))
        {
            return EMBED_CALL(commands_refused, CommandsCtx,
                              .text = command_line_message("debug-pane-commands.frame-no-number"));
        }
        act.type = DEBUG_ACT_FRAME_CODE;
        // a frame's place is far inside an unsigned int
        act.at = (unsigned int)frame;
        break;
    }
    case 8u:
    case 9u:
        if (cellul.len(&(CatenaFinitaCfg){.src = first, .cap = NAME_MAX_LEN}) >= NAME_MAX_LEN)
        {
            return 0;
        }
        act.type = (at == 8u) ? DEBUG_ACT_RETAIN : DEBUG_ACT_COMPARE;
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = act.second, .src = (args->count > 1u) ? args->words[1] : "", .cap = EMBED_SIZEOF(act.second)});
        break;
    case 10u:
        act.type = DEBUG_ACT_WATCH_VARIABLE;
        break;
    case 11u:
        act.type = DEBUG_ACT_VARIABLE_MEMORY;
        break;
    default:
        act.type = DEBUG_ACT_HISTORY;
        break;
    }
    if (!EMBED_CALL(commands_paused, CommandsCtx, .root = args->root))
    {
        return 0;
    }
    // the scope or variable that holds the variable, by the rows on display
    if ((act.type == DEBUG_ACT_WATCH_VARIABLE) && (EMBED_CALL(commands_variable, CommandsCtx, .name = first,
                                                              .reference_out = &act.reference) == DEBUG_PANE_NO_ENTRY))
    {
        return EMBED_CALL(commands_refused, CommandsCtx,
                          .text = command_line_message("debug-pane-commands.no-variable-name-shows"));
    }
    const char *const words = (first != EMBED_NULL) ? first : "";
    return pane_act_put(&act, words, cellul.len(&(CatenaFinitaCfg){.src = words, .cap = DEBUG_FIELD_MAX}), args->root);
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
    memor.set(&(MemoriaCfg){.dst = &s_commands, .val = 0, .bytes = EMBED_SIZEOF(s_commands)});
}
