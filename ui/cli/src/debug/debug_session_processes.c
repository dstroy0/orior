// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_processes.c: the calls of debug_session_processes.h, with the steps that only they take
#include "debug_session_processes.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/job_ring/job_ring.h"
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/develop/debug/debug.h"
#include "../../../../includes/develop/executables/executables.h"
#include "../../../../includes/develop/toolchains/toolchains.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../builds/compile_db.h"
#include "../tests/cargo_tests.h"
#include "../tests/test_runs.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "debug_internal.h"
#include "debug_session_launch.h"
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

EMBED_INLINE unsigned long long processes_text_store(const DebugProcessesCtx *args);
EMBED_INLINE int processes_before(const DebugProcessesCtx *args);

// the session put in its place and listed, as a job of the sessions
void debug_session_listed_job(void *context)
{
    // Explicit cast reads the context as the session that the start lists
    const CliDebugListing *const listing = (const CliDebugListing *)context;
    listing->place->info = *listing->info;
    listing->place->list_entries = 1;
}

// The start of the clear of a step across, as a job of the sessions: 1 where a clear starts, its use taken
void debug_session_across_clearing_job(void *context)
{
    // Explicit cast reads the context as the session and whether its clear starts
    CliDebugClearing *const clearing = (CliDebugClearing *)context;
    CliDebugSession *const session = clearing->session;
    clearing->clears = session->has_across && !session->clearing;
    if (clearing->clears)
    {
        session->has_across = 0;
        session->cleared = session->across;
        session->clearing = 1;
        session->users += 1u;
    }
}

// the last line of what the shim wrote to its errors, with the whole trimmed first, into `err_msg`. Where it wrote
// none, a note that the call could not read the bytecode
void debug_session_bytecode_fail(const DebugBytecodeCtx *args)
{
    unsigned long long start = 0ULL;
    unsigned long long end = args->run_result->err_size;
    // Explicit cast reads the character as the byte that the search takes
    while (
        (start < end) &&
        (cellul.chr(&(CatenaFinitaCfg){
             .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (embed_u8)args->run_result->err[start]}) != EMBED_NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\n\r\f\v",
                                          .cap = POOL_BYTES,
                                          .byte = (embed_u8)args->run_result->err[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    if (end == start)
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-bytecode.cannot-read-bytecode"));
        return;
    }
    unsigned long long last = end;
    last = (start + EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg,
                               .text = args->run_result->err + start, .at = last - start, .set = "\n"));
    const unsigned long long stop = ((end > last) && (args->run_result->err[end - 1ULL] == '\r')) ? end - 1ULL : end;
    EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = args->err_msg,
               .text_bytes = (const unsigned char *)args->run_result->err + last, .length = stop - last);
}

// an instruction the shim wrote, written as the window reads one
void debug_session_bytecode_instruction(const DebugBytecodeCtx *args)
{
    const Json *json = args->json;
    VerbaLinea *out = args->out;
    unsigned long long line = 0ULL;
    unsigned long long name_size = 0ULL;
    unsigned long long argument_size = 0ULL;
    const char *const name = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = args->one, .name = "name"),
                                        .length_pointer = &name_size);
    const char *const argument =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->one, .name = "argument"),
                   .length_pointer = &argument_size);
    char text[NAME_MAX_LEN * 4u];
    VerbaLinea joined = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put_n(&joined, (name != EMBED_NULL) ? name : "", name_size);
    mmgr_line_ch(&joined, ' ');
    mmgr_line_put_n(&joined, (argument != EMBED_NULL) ? argument : "", argument_size);
    unsigned long long start = 0ULL;
    unsigned long long end = joined.at;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (embed_u8)text[start]}) !=
            EMBED_NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = " \t\n\r\f\v", .cap = POOL_BYTES, .byte = (embed_u8)text[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    mmgr_line_put(out, "{\"address\":");
    // the offset as JSON writes it, quoted as the window reads an address
    char offset[64];
    VerbaLinea offset_line = {offset, EMBED_SIZEOF(offset), 0ULL};
    const unsigned int offset_node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = args->one, .name = "offset");
    if (offset_node != JSON_NONE)
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = offset_node,
                   .out = &offset_line, .indent = 0u, .sorted = 0);
    }
    else
    {
        mmgr_line_put(&offset_line, "null");
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)offset_line.out, .length = offset_line.at);
    mmgr_line_put(out, ",\"text\":");
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)text + start, .length = end - start);
    mmgr_line_put(out, ",\"bytes\":\"\",\"symbol\":\"\",\"line\":");
    if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->one, .name = "line"),
                   .value_u64s = &line))
    {
        mmgr_line_decimal(out, ((line > 0ULL) ? line - 1ULL : 0ULL) & 0xffffffffULL, 1u);
    }
    else
    {
        mmgr_line_put(out, "null");
    }
    mmgr_line_ch(out, '}');
}

// a text stored in the listing's text: where it starts, or where an empty one does where it does not fit
EMBED_INLINE unsigned long long processes_text_store(const DebugProcessesCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES}) + 1ULL;
    if (args->listing->used + size > args->listing->text_capacity)
    {
        return 0ULL;
    }
    const unsigned long long at = args->listing->used;
    memor.cpy(&(MemoriaCfg){.dst = args->listing->text + at, .src = args->text, .bytes = size});
    args->listing->used += size;
    return at;
}

void debug_session_processes_list(const EachPidNameCommandCfg *args)
{
    CliDebugProcessListing *const listing = args->context;
    if ((args->pid == 0u) || (args->pid == listing->own) || (listing->count >= CLI_DEBUG_PROCESSES))
    {
        return;
    }
    listing->process[listing->count] = (CliDebugProcess){
        args->pid, EMBED_CALL(processes_text_store, DebugProcessesCtx, .listing = listing, .text = args->name),
        EMBED_CALL(processes_text_store, DebugProcessesCtx, .listing = listing, .text = args->command)};
    listing->count += 1u;
}

// whether process `one` comes before `other`: by name, case aside, then by number
EMBED_INLINE int processes_before(const DebugProcessesCtx *args)
{
    const char *left = args->text + args->one->name;
    const char *right = args->text + args->other->name;
    for (;; left += 1, right += 1)
    {
        // Explicit cast reads the byte as its code point
        const char a = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)*left});
        // Explicit cast reads the byte as its code point
        const char b = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)*right});
        if ((a != b) || (a == '\0'))
        {
            return (a != b) ? ((unsigned char)a < (unsigned char)b) : (args->one->pid < args->other->pid);
        }
    }
}

// the processes from `from` to `to` sorted, by halves merged through the sorting capacity
void debug_session_processes_sort(const DebugProcessesCtx *args)
{
    if (args->to - args->from < 2u)
    {
        return;
    }
    const unsigned int middle = args->from + ((args->to - args->from) / 2u);
    EMBED_CALL(debug_session_processes_sort, DebugProcessesCtx, .listing = args->listing, .from = args->from,
               .to = middle);
    EMBED_CALL(debug_session_processes_sort, DebugProcessesCtx, .listing = args->listing, .from = middle,
               .to = args->to);
    CliDebugProcess *const process = args->listing->process;
    unsigned int left = args->from;
    unsigned int right = middle;
    for (unsigned int at = args->from; at < args->to; at += 1u)
    {
        const int allocs_left =
            (left < middle) &&
            ((right >= args->to) || !EMBED_CALL(processes_before, DebugProcessesCtx, .text = args->listing->text,
                                                .one = &process[right], .other = &process[left]));
        args->listing->sorted[at] = allocs_left ? process[left] : process[right];
        left += allocs_left ? 1u : 0u;
        right += allocs_left ? 0u : 1u;
    }
    memor.cpy(&(MemoriaCfg){.dst = &process[args->from],
                            .src = &args->listing->sorted[args->from],
                            .bytes = (embed_word)(args->to - args->from) * EMBED_SIZEOF(process[0])});
}

// both sessions marked with the step across of the native one, which their next stop ends, as a job of the sessions
void debug_session_step_across_marked_job(void *context)
{
    // Explicit cast reads the context as the two sessions of the step across
    const CliDebugAcross *const across = (const CliDebugAcross *)context;
    across->python->has_across = 1;
    across->python->across = across->native->info.id;
    across->native->has_across = 1;
    across->native->across = across->native->info.id;
}

// the watchpoint's number lldb names in what it answers, "Watchpoint created: Watchpoint 1: addr = ...", into
// `number`: 1, or 0 where it names none
int debug_session_watch_number(const DebugWatchCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int *number = args->number;
    static const char s_mark[] = "Watchpoint ";
    const unsigned long long mark = EMBED_SIZEOF(s_mark) - 1u;
    // each piece of the text between the marks, the first before any, read to its first colon
    for (unsigned long long start = 0ULL; start <= size;)
    {
        // the next mark from `start`, or the text's end where none stays
        const char *const found = cellul.find(
            &(CatenaFinitaCfg){.src = text + start, .cap = size - start, .other = s_mark, .other_cap = mark});
        const unsigned long long end = (found != EMBED_NULL) ? (unsigned long long)(found - text) : size;
        const unsigned long long colon = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = start, .size = end, .set = ":");
        // the piece before the colon, the spaces at either end left off
        const unsigned long long first = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = text,
                                                    .at = start, .size = colon, .set = s_spaces);
        const unsigned long long last = (first < colon)
                                            ? EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg,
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
