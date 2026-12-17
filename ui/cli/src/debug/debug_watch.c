// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_watch.c: a stop where the bytes of a name change, as the adapter takes data breakpoints. The call sets each
// again whole with each one added. Where lldb-dap ends at the report of the stop of one, as on Windows, it goes through
// lldb's own watchpoints
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "debug_internal.h"
#include "embed_types.h"

typedef struct
{
    CliDebugSession *session;
    const char *data;
    VerbaLinea *err_msg;
    const char *text;
    unsigned long long size;
    unsigned int *number;
} DebugWatchCtx;

// the spaces that the call trims off a text
static const char s_spaces[] = " \t\n\r\f\v";

// the watchpoint's number lldb names in what it answers, "Watchpoint created: Watchpoint 1: addr = ...", into
// `number`: 1, or 0 where it names none
EMBED_INLINE int watch_number(const DebugWatchCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int *number = args->number;
    static const char s_mark[] = "Watchpoint ";
    const unsigned long long mark = sizeof(s_mark) - 1u;
    // each piece of the text between the marks, the first before any, read to its first colon
    for (unsigned long long start = 0ULL; start <= size;)
    {
        // the next mark from `start`, or the text's end where none stays
        const char *const found = cellul.find(
            &(CatenaFinitaCfg){.src = text + start, .cap = size - start, .other = s_mark, .other_cap = mark});
        const unsigned long long end = (found != NULL) ? (unsigned long long)(found - text) : size;
        const unsigned long long colon = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg,
                                                    .text = text, .at = start, .size = end, .set = ":");
        // the piece before the colon, the spaces at either end left off
        const unsigned long long first = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                    .text = text, .at = start, .size = colon, .set = s_spaces);
        const unsigned long long last = (first < colon)
                                            ? EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                                                         .text = text, .at = colon, .set = s_spaces)
                                            : first;
        unsigned long long value = 0ULL;
        int digits = (last > first) && (last - first <= 10ULL);
        for (unsigned long long at = first; digits && (at < last); at += 1ULL)
        {
            // Explicit cast reads the byte as its code point
            digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
            value = (value * 10ULL) + (unsigned long long)(text[at] - '0');
        }
        if (digits && (value <= 0xffffffffULL))
        {
            *number = (unsigned int)value;
            return 1;
        }
        if (end == size)
        {
            break;
        }
        start = end + mark;
    }
    return 0;
}

// the bytes that lldb names as "address/size", watched by a watchpoint of lldb's own. Then orior's script turns its
// stop into a stop at the next instruction that the program runs. 1, or 0 with why
EMBED_INLINE int watch_by_lldb(const DebugWatchCtx *args)
{
    CliDebugSession *session = args->session;
    VerbaLinea *err_msg = args->err_msg;
    const char *const slash = cellul.chr(&(CatenaFinitaCfg){.src = args->data, .cap = CLI_POOL_BYTES, .byte = '/'});
    if (slash == NULL)
    {
        cli_message_put(&(CliMessageCfg){.id = "debug-watch.lldb-named-bytes",
                                         .out = err_msg,
                                         .names = (const char *const[]){"data"},
                                         .values = (const char *const[]){args->data},
                                         .count = 1u});
        return 0;
    }
    const char *address = args->data;
    while ((address < slash) && (address[0] == '0') && ((address[1] == 'x') || (address[1] == 'X')))
    {
        address += 2;
    }
    char command[CLI_NAME_MAX_LEN * 2u];
    VerbaLinea line = {command, sizeof(command), 0ULL};
    mmgr_line_put(&line, "watchpoint set expression -w write -s ");
    mmgr_line_put(&line, slash + 1);
    mmgr_line_put(&line, " -- 0x");
    mmgr_line_put_n(&line, address, (unsigned long long)(slash - address));
    mmgr_line_finish(&line);
    char answer_buf[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea answer = {answer_buf, sizeof(answer_buf), 0ULL};
    unsigned int number = 0u;
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_script, CliDebugSessionErrMsgCtx, .session = session,
                    .err_msg = err_msg) ||
        !EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = session,
                    .text = command, .out = &answer, .err_msg = err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(watch_number, DebugWatchCtx, .text = answer.out, .size = answer.at, .number = &number))
    {
        // lldb's answer, the spaces at either end left off
        const unsigned long long start = EMBED_CALL(cli_text_at_size_classes.end_any, CliTextAtSizeClassesCfg,
                                                    .text = answer.out, .at = 0ULL, .size = answer.at, .set = s_spaces);
        const unsigned long long end = (start < answer.at)
                                           ? EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg,
                                                        .text = answer.out, .at = answer.at, .set = s_spaces)
                                           : start;
        mmgr_line_put_n(err_msg, answer.out + start, end - start);
        return 0;
    }
    line.at = 0ULL;
    mmgr_line_put(&line, "watchpoint command add -F orior_lldb.changed ");
    mmgr_line_decimal(&line, number, 1u);
    mmgr_line_finish(&line);
    answer.at = 0ULL;
    if (!EMBED_CALL(cli_debug_session_err_msg_internal.lldb_command, CliDebugSessionErrMsgCtx, .session = session,
                    .text = command, .out = &answer, .err_msg = err_msg))
    {
        return 0;
    }
    EMBED_ATOMIC_STORE(&session->watching, 1u);
    return 1;
}

// A data breakpoint added: the session, the breakpoint, the answer its request goes in, and whether the session had
// room for it
typedef struct
{
    CliDebugSession *session;
    const char *data;
    CliDebugAnswer *answer;
    int capacity;
} CliDebugWatching;

// the data breakpoint put after the session's where it has room, and each of them written into the answer, as a job
// of the sessions
static void watch_listed_job(void *context)
{
    // Explicit cast reads the context as the data breakpoint added
    CliDebugWatching *const listing = (CliDebugWatching *)context;
    CliDebugSession *const session = listing->session;
    listing->capacity = (session->data_count < session->data_capacity);
    if (listing->capacity)
    {
        // the breakpoint's text with its end written into its place of the data cell, cut to the place
        char placed[CLI_NAME_MAX_LEN];
        VerbaLinea line = {placed, sizeof(placed), 0ULL};
        mmgr_line_put_max(&line, listing->data, CLI_NAME_MAX_LEN - 1u);
        (void)mmgr_line_finish(&line);
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = session->data_cell,
                                .offset = (unsigned long long)session->data_count * CLI_NAME_MAX_LEN,
                                .src = placed,
                                .bytes = CLI_NAME_MAX_LEN});
        session->data_count += 1u;
    }
    mmgr_line_put(&listing->answer->args.line, "{\"breakpoints\":[");
    for (unsigned int at = 0u; at < session->data_count; at += 1u)
    {
        char placed[CLI_NAME_MAX_LEN];
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = session->data_cell,
                                .offset = (unsigned long long)at * CLI_NAME_MAX_LEN,
                                .dst = placed,
                                .bytes = CLI_NAME_MAX_LEN});
        mmgr_line_put(&listing->answer->args.line, (at > 0u) ? ",{\"dataId\":" : "{\"dataId\":");
        EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg,
                   .out = &listing->answer->args.line, .text_bytes = (const unsigned char *)placed,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = placed, .cap = CLI_NAME_MAX_LEN}));
        mmgr_line_put(&listing->answer->args.line, ",\"accessType\":\"write\"}");
    }
}

// the data breakpoint `data` added to the session's and all of them set again
EMBED_INLINE int watch_set(const DebugWatchCtx *args)
{
    CliDebugSession *session = args->session;
    VerbaLinea *err_msg = args->err_msg;
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    CliDebugWatching watching = {session, args->data, answer, 0};
    cli_debug_run(watch_listed_job, &watching);
    const int capacity = watching.capacity;
    mmgr_line_put(&answer->args.line, "]}");
    if (!capacity)
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        mmgr_line_put(err_msg, cli_message("debug-watch.session-already-watches-maximum"));
        return 0;
    }
    const int set = EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx,
                               .session = session, .command = "setDataBreakpoints", .answer = answer,
                               .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS, .err_msg = err_msg);
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    return set;
}

int cli_debug_watch_data(const CliDebugOutCfg *args)
{
    CliDebugSession *const session =
        EMBED_CALL(cli_debug_err_msg_id_internal.take, CliDebugErrMsgIdCtx, .id = args->id, .err_msg = args->err_msg);
    if (session == NULL)
    {
        return 0;
    }
    CliDebugAnswer *const answer = cli_debug_answer_alloc();
    mmgr_line_put(&answer->args.line, "{\"name\":");
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = &answer->args.line,
               .text_bytes = (const unsigned char *)args->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_POOL_BYTES}));
    if (args->has_reference)
    {
        mmgr_line_put(&answer->args.line, ",\"variablesReference\":");
        mmgr_line_decimal_signed(&answer->args.line, args->reference);
    }
    if (args->has_bytes)
    {
        mmgr_line_put(&answer->args.line, ",\"asAddress\":true,\"bytes\":");
        mmgr_line_decimal(&answer->args.line, args->bytes, 1u);
    }
    mmgr_line_ch(&answer->args.line, '}');
    if (!EMBED_CALL(cli_debug_session_command_internal.request, CliDebugSessionCommandCtx, .session = session,
                    .command = "dataBreakpointInfo", .answer = answer, .wait = CLI_DEBUG_REQUEST_TIMEOUT_MS,
                    .err_msg = args->err_msg))
    {
        EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    const CliJson *const info = &answer->json;
    char data[CLI_NAME_MAX_LEN];
    char description[CLI_ERR_MSG_MAX_LEN];
    const char *const named =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = info,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = info,
                                      .object = answer->root, .name = "dataId"),
                   .length_pointer = NULL);
    const char *const described =
        EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = info,
                   .node = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = info,
                                      .object = answer->root, .name = "description"),
                   .length_pointer = NULL);
    // an id cut short would watch other data, or none
    const int named_long =
        (named != NULL) && (cellul.len(&(CatenaFinitaCfg){.src = named, .cap = sizeof(data)}) == sizeof(data));
    (void)cellul.copy(&(CatenaFinitaCfg){.dst = data, .src = (named != NULL) ? named : "", .cap = sizeof(data)});
    (void)cellul.copy(&(CatenaFinitaCfg){
        .dst = description, .src = (described != NULL) ? described : args->name, .cap = sizeof(description)});
    EMBED_CALL(cli_debug_session_command_internal.answer_free, CliDebugSessionCommandCtx, .answer = answer);
    if (named_long)
    {
        mmgr_line_put(args->err_msg, cli_message("debug-watch.data-id-too-long"));
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    if (named == NULL)
    {
        mmgr_line_put(args->err_msg,
                      (described != NULL) ? description : cli_message("debug-watch.adapter-cannot-watch"));
        EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
        return 0;
    }
    int watched = 0;
    // Where lldb-dap ends as it reports a stop at a watchpoint, the watchpoint is lldb's own. Its script stops the
    // program at the next instruction the program runs
    if (g_cli_system_facts.lldb_watch_by_script &&
        cellul.eq(&(CatenaFinitaCfg){.src = session->program, .other = "lldb-dap", .cap = CLI_POOL_BYTES}))
    {
        watched = EMBED_CALL(watch_by_lldb, DebugWatchCtx, .session = session, .data = data, .err_msg = args->err_msg)
                      ? 1
                      : -1;
    }
    if (watched == 0)
    {
        watched =
            EMBED_CALL(watch_set, DebugWatchCtx, .session = session, .data = data, .err_msg = args->err_msg) ? 1 : -1;
    }
    EMBED_CALL(cli_debug_session_err_msg_internal.let_go, CliDebugSessionErrMsgCtx, .session = session);
    if (watched < 0)
    {
        return 0;
    }
    EMBED_CALL(cli_json_tree_length_out.json_quoted_lossy, CliJsonTreeLengthOutCfg, .out = args->out,
               .text_bytes = (const unsigned char *)description,
               .length = cellul.len(&(CatenaFinitaCfg){.src = description, .cap = CLI_POOL_BYTES}));
    return 1;
}
