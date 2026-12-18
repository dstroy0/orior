// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_bar.c: the Debug pane's bar and field. These are the bar's steps, each with the state that it acts in:
//
// - Continue and the steps forward, while the followed session waits at a stop.
// - Pause, while it runs.
// - the steps backward, while it waits at a stop and steps back. They show only for a session that steps back.
// - Restart, once the pane holds a start.
// - Stop, while the pane follows a session.
//
// Each runs on the stopped thread, and a Python session's Step Into goes through the step across. The field takes a
// watch's expression in Variables, and an expression to evaluate in the chosen frame in Console.
#include "../../../../includes/command_line/commands.h"
#include "../../../../includes/messages/messages.h"
#include "debug_internal.h"
#include "../../../../includes/debug/debug_pane_internal.h"

// what a step needs to act: the session stopped, running, stopped and stepping back, a start remembered, or followed
#define BAR_PAUSED 0u
#define BAR_RUNNING 1u
#define BAR_BACK 2u
#define BAR_LAST 3u
#define BAR_SESSION 4u

// the bytes of a scratch that an evaluation's answer goes into, and the sentence of an evaluation with no session.
// Last, the placeholders of the fields
#define BAR_ANSWER (1ULL << 20u)
#define BAR_NONE cli_message("debug-pane-commands.nothing-debugged")
#define BAR_WATCH cli_message("debug-pane-bar.watch")
#define BAR_EVALUATE cli_message("debug-pane-bar.evaluate")
#define BAR_ENDED cli_message("debug-pane.ended")

// A step: its command as the catalog lists it, and what it needs to act. Also the request it sends, NULL for Restart
// and Stop. The step's label and keys are its catalog row's
typedef struct
{
    const char *command;
    unsigned int need;
    const char *how;
} BarStep;

static const BarStep s_steps[CLI_DEBUG_STEPS] = {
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

void cli_debug_pane_bar_settle(const CliDebugPaneCtx *args)
{
    (void)args;
    const int session = g_cli_debug_pane.has_session;
    const int paused = session && g_cli_debug_pane.paused;
    const int back = paused && g_cli_debug_pane.step_back;
    for (unsigned int at = 0u; at < CLI_DEBUG_STEPS; at += 1u)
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
            enabled = g_cli_debug_pane.start[0] != '\0';
            break;
        default:
            enabled = 0;
            break;
        }
        g_cli_debug_pane.enabled[at] = enabled ? 1u : 0u;
        // the steps backward show only for a session that takes them
        g_cli_debug_pane.displayed[at] =
            ((s_steps[at].need != BAR_BACK) || (session && g_cli_debug_pane.step_back)) ? 1u : 0u;
    }
}

int cli_debug_pane_item(const CliDebugPaneBarCfg *args)
{
    if (args->at >= CLI_DEBUG_STEPS)
    {
        return 0;
    }
    const BarStep *const step = &s_steps[args->at];
    // the label and the keys of the step's row in the catalog, which every way to the command shares
    CliItem row;
    const int listed = cli_menus_named(&(CliMenusCfg){.name = step->command, .item = &row});
    const char *const label = (listed && (row.label != NULL)) ? cli_message(row.label) : step->command;
    *args->item = (CliDebugBarItem){step->command,
                                    label,
                                    cellul.len(&(CatenaFinitaCfg){.src = label, .cap = CLI_LABEL_MAX_LEN}),
                                    step->command,
                                    (listed && (row.keys != NULL)) ? row.keys : "",
                                    g_cli_debug_pane.enabled[args->at],
                                    g_cli_debug_pane.displayed[args->at]};
    return 1;
}

// the request's refusal, `length` bytes of `text`, written to the console as an error line
EMBED_INLINE void bar_refused(const DebugPaneBarCtx *args)
{
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = args->text, .length = args->length,
               .type = CLI_DEBUG_LINE_STDERR);
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL,
               .type = CLI_DEBUG_LINE_STDERR);
}

// whether the session followed is a Python one, whose Step Into goes through the step across
EMBED_INLINE int bar_python(const DebugPaneBarCtx *args)
{
    (void)args;
    return (g_cli_debug_pane.session_texts != NULL) && (g_cli_debug_pane.language_length == 6ULL) &&
           (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){.cell = g_cli_debug_pane.session_texts,
                                                                      .offset = g_cli_debug_pane.language_at,
                                                                      .src = "python",
                                                                      .bytes = 7ULL}) == 0);
}

int cli_debug_pane_run(const CliDebugPaneBarCfg *args)
{
    if ((args->at >= CLI_DEBUG_STEPS) || !g_cli_debug_pane.enabled[args->at])
    {
        return 0;
    }
    const BarStep *const step = &s_steps[args->at];
    if (args->at == CLI_DEBUG_STEP_STOP)
    {
        g_cli_debug_pane.requests->stop(&(CliDebugCfg){.id = g_cli_debug_pane.session});
        EMBED_CALL(cli_debug_pane_internal.ended, CliDebugPaneCtx, .text = BAR_ENDED,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = BAR_ENDED, .cap = 256ULL}), .root = args->root);
        EMBED_CALL(cli_debug_pane_internal.bar_settle, CliDebugPaneCtx, .root = args->root);
        return 1;
    }
    if (step->how == NULL)
    {
        return 0;
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    char answer[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea out = {answer, sizeof(answer), 0ULL};
    if (!g_cli_debug_pane.has_thread && (args->at == CLI_DEBUG_STEP_PAUSE))
    {
        // a program that did not stop yet pauses on the first thread that the adapter lists
        char *const scratch = g_platform_guard->temporary_buf_alloc(BAR_ANSWER, g_cli_debug_pane_owner);
        VerbaLinea threads_out = {scratch, (scratch != NULL) ? BAR_ANSWER : 0ULL, 0ULL};
        CliJson json = {0};
        const unsigned int threads =
            ((scratch != NULL) &&
             g_cli_debug_pane.requests->threads(&(CliDebugOutErrMsgIdStepCfg){
                 .out = &threads_out, .err_msg = &err_msg, .id = g_cli_debug_pane.session}) &&
             mmgr_line_ok(&threads_out))
                ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                             .text = scratch, .size = threads_out.at, .err_msg = &err_msg,
                             .owner = g_cli_debug_pane_owner)
                : CLI_JSON_NONE;
        long long thread = 0LL;
        g_cli_debug_pane.has_thread =
            (threads != CLI_JSON_NONE) &&
            EMBED_CALL(
                cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = &json,
                .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                   .object = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                                        .json_read = &json, .array = threads, .index = 0u),
                                   .name = "id"),
                .value = &thread);
        g_cli_debug_pane.thread = thread;
        g_platform_guard->buf_release(json.node, g_cli_debug_pane_owner);
        g_platform_guard->buf_release(scratch, g_cli_debug_pane_owner);
        if (!g_cli_debug_pane.has_thread)
        {
            return 0;
        }
    }
    const int across = (args->at == CLI_DEBUG_STEP_INTO) && EMBED_CALL(bar_python, DebugPaneBarCtx, .root = args->root);
    const int stepped =
        across ? g_cli_debug_pane.requests->step_across(&(CliDebugRootOutErrMsgCfg){.root = args->root,
                                                                                    .out = &out,
                                                                                    .err_msg = &err_msg,
                                                                                    .id = g_cli_debug_pane.session,
                                                                                    .thread = g_cli_debug_pane.thread})
               : g_cli_debug_pane.requests->step(&(CliDebugOutErrMsgIdThreadHowCfg){.out = &out,
                                                                                    .err_msg = &err_msg,
                                                                                    .id = g_cli_debug_pane.session,
                                                                                    .thread = g_cli_debug_pane.thread,
                                                                                    .how = step->how});
    if (!stepped)
    {
        EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why, .length = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
        return 0;
    }
    if (args->at != CLI_DEBUG_STEP_PAUSE)
    {
        // the program runs on: its frames go until it stops again
        g_cli_debug_pane.paused = 0;
        EMBED_CALL(cli_debug_pane_internal.store_empty, CliDebugPaneCtx, .store = &g_cli_debug_pane.frames);
        EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
        EMBED_CALL(cli_debug_pane_internal.running_said, CliDebugPaneCtx, .root = args->root);
    }
    EMBED_CALL(cli_debug_pane_internal.bar_settle, CliDebugPaneCtx, .root = args->root);
    return 1;
}

unsigned int cli_debug_pane_named(const CliDebugPaneBarCfg *args)
{
    unsigned int at = 0u;
    while ((at < CLI_DEBUG_STEPS) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_steps[at].command, .other = args->name, .cap = CLI_LABEL_MAX_LEN}))
    {
        at += 1u;
    }
    return at;
}

int cli_debug_pane_step_run(const CliDebugPaneBarCfg *args)
{
    const unsigned int at = EMBED_CALL(cli_debug_pane_named, CliDebugPaneBarCfg, .name = args->name);
    if ((at < CLI_DEBUG_STEPS) && g_cli_debug_pane.enabled[at])
    {
        return EMBED_CALL(cli_debug_pane_run, CliDebugPaneBarCfg, .root = args->root, .at = at);
    }
    // Why the step cannot act now. With no session followed the debugger has no program, and Restart has no start. A
    // step backward needs a recorded run that waits at a stop, and a step forward needs a stop. Pause, on a session
    // that waits at a stop, gives the status line that tells where it stopped
    const int session = g_cli_debug_pane.has_session;
    const unsigned int need = (at < CLI_DEBUG_STEPS) ? s_steps[at].need : BAR_SESSION;
    const char *const why =
        (!session || (need == BAR_LAST))
            ? BAR_NONE
            : ((need == BAR_BACK) ? cli_message("debug-pane-commands.step-back-run-backward")
                                  : ((need == BAR_PAUSED) ? cli_message("debug-pane-commands.program-runs")
                                                          : g_cli_debug_pane.status));
    EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why,
               .length = cellul.len(&(CatenaFinitaCfg){.src = why, .cap = CLI_ERR_MSG_MAX_LEN}));
    return 0;
}

void cli_debug_pane_started(const CliDebugPaneBarCfg *args)
{
    VerbaLinea start = {g_cli_debug_pane.start, sizeof(g_cli_debug_pane.start), 0ULL};
    mmgr_line_put(&start, args->start);
    // a start longer than the pane keeps is no start for Restart
    g_cli_debug_pane.start[(mmgr_line_finish(&start) != 0ULL) ? start.at : 0ULL] = '\0';
    EMBED_CALL(cli_debug_pane_internal.bar_settle, CliDebugPaneCtx, .root = args->root);
}

const char *cli_debug_pane_start(const CliDebugPaneBarCfg *args)
{
    (void)args;
    return g_cli_debug_pane.start;
}

void cli_debug_pane_status(const CliDebugPaneBarCfg *args)
{
    *args->status_out =
        (CliDebugPaneStatus){g_cli_debug_pane.status, g_cli_debug_pane.status_length, g_cli_debug_pane.status_failed};
}

// the field's text of the view displayed, NULL where the view has no field
EMBED_INLINE CliTyped *bar_typed(const DebugPaneBarCtx *args)
{
    (void)args;
    switch (g_cli_debug_pane.view)
    {
    case CLI_DEBUG_VIEW_VARIABLES:
        return &g_cli_debug_pane.watch_typed;
    case CLI_DEBUG_VIEW_CONSOLE:
        return &g_cli_debug_pane.console_typed;
    default:
        return NULL;
    }
}

void cli_debug_pane_field(const CliDebugPaneInputCfg *args)
{
    const CliTyped *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    const char *const placeholder = (g_cli_debug_pane.view == CLI_DEBUG_VIEW_VARIABLES) ? BAR_WATCH
                                    : (typed != NULL)                                   ? BAR_EVALUATE
                                                                                        : "";
    // the field's text copied out of the typed text's cell into the bar's own buffer, which the caller reads before the
    // next field read
    static char s_field_text[CLI_DEBUG_FIELD_MAX];
    const unsigned long long length = (typed != NULL)
                                          ? EMBED_CALL(cli_typed.copy, CliTypedCfg, .typed_read = typed,
                                                       .dst = s_field_text, .capacity = sizeof(s_field_text))
                                          : 0ULL;
    s_field_text[length] = '\0';
    *args->field_out =
        (CliDebugPaneField){s_field_text, length, placeholder,
                            cellul.len(&(CatenaFinitaCfg){.src = placeholder, .cap = 64ULL}), typed != NULL};
}

void cli_debug_pane_type(const CliDebugPaneInputCfg *args)
{
    CliTyped *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == NULL)
    {
        return;
    }
    EMBED_CALL(cli_typed.put, CliTypedCfg, .typed = typed, .text = args->text, .size = args->size,
               .max = CLI_DEBUG_FIELD_MAX, .owner = g_cli_debug_pane_owner);
}

// an expression evaluated in the chosen frame, or with no frame where the session runs, and written to the console. The
// expression goes as an input line, then its value as a result line, or the refusal as an error line. Where the session
// waits at a stop, the call reads the variables again
EMBED_INLINE void bar_evaluated(const DebugPaneBarCtx *args)
{
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "> ", .length = 2ULL,
               .type = CLI_DEBUG_LINE_INPUT);
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = args->text, .length = args->length,
               .type = CLI_DEBUG_LINE_INPUT);
    EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL,
               .type = CLI_DEBUG_LINE_INPUT);
    if (!g_cli_debug_pane.has_session)
    {
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = BAR_NONE,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = BAR_NONE, .cap = CLI_ERR_MSG_MAX_LEN}),
                   .type = CLI_DEBUG_LINE_STDERR);
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = CLI_DEBUG_LINE_STDERR);
        return;
    }
    const CliDebugPaneStore *const frames = &g_cli_debug_pane.frames;
    const int framed = g_cli_debug_pane.paused && (g_cli_debug_pane.frame_at < frames->count);
    char *const scratch = g_platform_guard->temporary_buf_alloc(BAR_ANSWER, g_cli_debug_pane_owner);
    if (scratch == NULL)
    {
        return;
    }
    VerbaLinea out = {scratch, BAR_ANSWER, 0ULL};
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliDebugPaneEntry chosen = {0};
    if (framed)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = frames->entry,
                                .offset = CLI_DEBUG_PANE_ENTRY_AT(g_cli_debug_pane.frame_at),
                                .dst = &chosen,
                                .bytes = sizeof(CliDebugPaneEntry)});
    }
    const int evaluated =
        g_cli_debug_pane.requests->evaluate(&(CliDebugOutErrMsgCfg){.out = &out,
                                                                    .err_msg = &err_msg,
                                                                    .id = g_cli_debug_pane.session,
                                                                    .frame = framed ? chosen.reference : 0LL,
                                                                    .expression = args->text,
                                                                    .has_frame = framed,
                                                                    .context_text = "repl"});
    CliJson json = {0};
    const unsigned int root =
        (evaluated && mmgr_line_ok(&out))
            ? EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                         .text = scratch, .size = out.at, .err_msg = &err_msg, .owner = g_cli_debug_pane_owner)
            : CLI_JSON_NONE;
    unsigned long long value_length = 0ULL;
    const char *const value =
        (root != CLI_JSON_NONE)
            ? EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = &json,
                         .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = &json,
                                            .object = root, .name = "value"),
                         .length_pointer = &value_length)
            : NULL;
    if (value != NULL)
    {
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = value, .length = value_length,
                   .type = CLI_DEBUG_LINE_RESULT);
        EMBED_CALL(cli_debug_pane_internal.line_write, CliDebugPaneCtx, .text = "\n", .length = 1ULL,
                   .type = CLI_DEBUG_LINE_RESULT);
    }
    else
    {
        EMBED_CALL(bar_refused, DebugPaneBarCtx, .text = why, .length = mmgr_line_ok(&err_msg) ? err_msg.at : 0ULL);
    }
    g_platform_guard->buf_release(json.node, g_cli_debug_pane_owner);
    g_platform_guard->buf_release(scratch, g_cli_debug_pane_owner);
    if (g_cli_debug_pane.paused)
    {
        EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
    }
}

// the field's text, its blanks at either end let go, put as a watch after the watches, the variables read again
EMBED_INLINE void bar_watched(const DebugPaneBarCtx *args)
{
    CliDebugPaneStore *const watches = &g_cli_debug_pane.watches;
    const unsigned int at = EMBED_CALL(cli_debug_pane_internal.entry_put, CliDebugPaneCtx, .store = watches);
    if (at == CLI_DEBUG_PANE_NO_ENTRY)
    {
        return;
    }
    const unsigned long long text = EMBED_CALL(cli_debug_pane_internal.text_put, CliDebugPaneCtx, .store = watches,
                                               .text = args->text, .length = args->length);
    if (text == CLI_DEBUG_PANE_NONE)
    {
        watches->count -= 1u;
        return;
    }
    CliDebugPaneEntry entry = {0};
    entry.type = CLI_DEBUG_ROW_WATCH;
    entry.text = text;
    entry.text_length = args->length;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){.cell = watches->entry,
                                                                  .offset = CLI_DEBUG_PANE_ENTRY_AT(at),
                                                                  .src = &entry,
                                                                  .bytes = sizeof(CliDebugPaneEntry)});
    EMBED_CALL(cli_debug_pane_internal.variables_read, CliDebugPaneCtx, .root = args->root);
}

int cli_debug_pane_key(const CliDebugPaneInputCfg *args)
{
    CliTyped *const typed = EMBED_CALL(bar_typed, DebugPaneBarCtx, .root = args->root);
    if (typed == NULL)
    {
        return 0;
    }
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Backspace", .cap = 16ULL}))
    {
        EMBED_CALL(cli_typed.erase, CliTypedCfg, .typed = typed, .owner = g_cli_debug_pane_owner);
        return 1;
    }
    if (!cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Enter", .cap = 16ULL}))
    {
        return 0;
    }
    // the text copied out of the typed text's cell, with its blanks at either end let go, and its end after it
    char bytes[CLI_DEBUG_FIELD_MAX];
    unsigned long long first = 0ULL;
    unsigned long long last =
        EMBED_CALL(cli_typed.copy, CliTypedCfg, .typed = typed, .dst = bytes, .capacity = sizeof(bytes));
    if (first < last)
    {
        first += cellul.span(&(CatenaFinitaCfg){.src = &bytes[first], .cap = last - first, .other = " \t"});
    }
    last -= cellul.span_last(&(CatenaFinitaCfg){.src = &bytes[first], .cap = last - first, .other = " \t"});
    if (last == first)
    {
        return 1;
    }
    char expression[CLI_DEBUG_FIELD_MAX];
    const unsigned long long length = last - first;
    memor.cpy(&(MemoriaCfg){.dst = expression, .src = bytes + first, .bytes = length});
    expression[length] = '\0';
    EMBED_CALL(cli_typed.release, CliTypedCfg, .typed = typed, .owner = g_cli_debug_pane_owner);
    if (g_cli_debug_pane.view == CLI_DEBUG_VIEW_VARIABLES)
    {
        EMBED_CALL(bar_watched, DebugPaneBarCtx, .text = expression, .length = length, .root = args->root);
    }
    else
    {
        EMBED_CALL(bar_evaluated, DebugPaneBarCtx, .text = expression, .length = length, .root = args->root);
    }
    return 1;
}
