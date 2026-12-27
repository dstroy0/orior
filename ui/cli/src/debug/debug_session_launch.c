// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_launch.c: the calls of debug_session_launch.h, with the steps that only they take
#include "debug_session_launch.h"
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
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

#define CLI_DEBUG_TAIL 12u

// a string member `name` of the object `object` of `json`, into `out`, sized for `capacity`. 1, or 0 with the member
// named as absent where it is not a string, or as too long where it passes `capacity`
int debug_session_start_field(const DebugStartCtx *args)
{
    const Json *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = object, .name = name),
                                        .length_pointer = EMBED_NULL);
    if (text == EMBED_NULL)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-start.missing-field",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    // a field cut short would name another program, file, host or language
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = args->capacity});
    if (length >= args->capacity)
    {
        command_line_message_put(&(MessageCfg){.id = "debug-start.field-too-long",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .count = 1u});
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->out, .src = text, .bytes = length + 1u});
    return 1;
}

// the attach to a debugger that listens at an address, and to the child that a session's program started
int debug_session_start_reach(const DebugStartCtx *args)
{
    const Json *json = args->json;
    Json *const to = args->to;
    args->plan->request = "attach";
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->plan->type, .other = "child", .cap = POOL_BYTES}))
    {
        const unsigned int config = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = args->start, .name = "config");
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = args->start, .name = "parent"),
                         .value_u64s = &args->plan->parent);
        args->plan->has_parent = 1;
        args->plan->arguments =
            (config != JSON_NONE)
                ? EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = to, .from = json, .node = config)
                : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_NULL);
        const char *const named =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = config, .name = "name"),
                       .length_pointer = EMBED_NULL);
        unsigned long long sub = 0ULL;
        VerbaLinea name = {args->plan->name, EMBED_SIZEOF(args->plan->name), 0ULL};
        if (named != EMBED_NULL)
        {
            mmgr_line_put(&name, named);
        }
        else if (EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                            .json = json,
                            .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = config, .name = "subProcessId"),
                            .value_u64s = &sub))
        {
            mmgr_line_put(&name, "process ");
            mmgr_line_decimal(&name, sub, 1u);
        }
        else
        {
            mmgr_line_put(&name, "child");
        }
        mmgr_line_finish(&name);
        const unsigned int connect = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                .object = config, .name = "connect");
        unsigned long long port = 0ULL;
        args->plan->listening = EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned,
                                           CliDebugJsonNodeValueU64sCtx, .json = json,
                                           .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                              .json_read = json, .object = connect, .name = "port"),
                                           .value_u64s = &port);
        // a port retains its low 16 bits, as the protocol's ports are
        args->plan->port = (unsigned int)(port & 0xffffULL);
        const char *const host =
            EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                          .object = connect, .name = "host"),
                       .fallback = "127.0.0.1");
        // a host cut short would reach another machine
        const embed_word host_length =
            cellul.len(&(CatenaFinitaCfg){.src = host, .cap = EMBED_SIZEOF(args->plan->host)});
        if (host_length >= EMBED_SIZEOF(args->plan->host))
        {
            command_line_message_put(&(MessageCfg){.id = "debug-start.field-too-long",
                                                   .out = args->err_msg,
                                                   .names = (const char *const[]){"name"},
                                                   .values = (const char *const[]){"host"},
                                                   .count = 1u});
            return 0;
        }
        memor.cpy(&(MemoriaCfg){.dst = args->plan->host, .src = host, .bytes = host_length + 1u});
        args->plan->ends_program = 1;
        return 1;
    }
    unsigned long long port = 0ULL;
    if (!EMBED_CALL(debug_session_start_field, DebugStartCtx, .json = json, .object = args->start, .name = "host",
                    .out = args->plan->host, .capacity = EMBED_SIZEOF(args->plan->host), .err_msg = args->err_msg))
    {
        return 0;
    }
    if (!EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx, .json = json,
                    .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                       .object = args->start, .name = "port"),
                    .value_u64s = &port) ||
        (port > 0xffffULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("debug-start.missing-field-port"));
        return 0;
    }
    args->plan->port = (unsigned int)port;
    args->plan->listening = 1;
    args->plan->ends_program = 0;
    args->plan->arguments = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
    const unsigned int connect =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = connect, .name = "host",
               .value =
                   EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg, .json = to,
                              .text = args->plan->host,
                              .length = cellul.len(&(CatenaFinitaCfg){.src = args->plan->host, .cap = POOL_BYTES})));
    char number[32];
    VerbaLinea port_line = {number, EMBED_SIZEOF(number), 0ULL};
    mmgr_line_decimal(&port_line, port, 1u);
    mmgr_line_finish(&port_line);
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = connect, .name = "port",
               .value = EMBED_CALL(json_tree_text_length_type.json_number_init, JsonTreeTextLengthTypeCfg, .json = to,
                                   .text = number));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
               .name = "connect", .value = connect);
    const char *const remote =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                      .object = args->start, .name = "remote"),
                   .length_pointer = EMBED_NULL);
    if ((remote != EMBED_NULL) && (remote[0] != '\0'))
    {
        const unsigned int mappings =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_ARRAY);
        const unsigned int mapping =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = to, .type = CFG_JSON_OBJECT);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = mapping,
                   .name = "localRoot",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = args->root,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = args->root, .cap = POOL_BYTES})));
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = mapping,
                   .name = "remoteRoot",
                   .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                       .json = to, .text = remote,
                                       .length = cellul.len(&(CatenaFinitaCfg){.src = remote, .cap = POOL_BYTES})));
        EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = to, .array = mappings, .value = mapping);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = to, .object = args->plan->arguments,
                   .name = "pathMappings", .value = mappings);
    }
    VerbaLinea name = {args->plan->name, EMBED_SIZEOF(args->plan->name), 0ULL};
    mmgr_line_put(&name, args->plan->host);
    mmgr_line_ch(&name, ':');
    mmgr_line_put(&name, number);
    mmgr_line_finish(&name);
    return 1;
}

// what the session is, as the adapter's capabilities report what it can do, read into `info`
void debug_session_launch_info(const DebugLaunchCtx *args)
{
    const Json *json = args->json;
    const Json *const reply = &args->answer->json;
    const unsigned int capabilities = args->answer->root;
    const unsigned int exceptions = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                               .object = args->options, .name = "exceptions");
    const unsigned int filters = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                            .object = capabilities, .name = "exceptionBreakpointFilters");
    memor.set(&(MemoriaCfg){.dst = args->info, .val = 0, .bytes = EMBED_SIZEOF(*args->info)});
    args->info->id = args->position_read->info.id;
    memor.cpy(&(MemoriaCfg){.dst = args->info->name,
                            .src = args->plan->name,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->name, .cap = POOL_BYTES}) + 1u});
    memor.cpy(&(MemoriaCfg){.dst = args->info->tool,
                            .src = args->plan->tool,
                            .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->tool, .cap = POOL_BYTES}) + 1u});
    memor.cpy(
        &(MemoriaCfg){.dst = args->info->language,
                      .src = args->plan->language,
                      .bytes = cellul.len(&(CatenaFinitaCfg){.src = args->plan->language, .cap = POOL_BYTES}) + 1u});
    args->info->has_parent = args->plan->has_parent;
    args->info->parent = args->plan->parent;
    for (unsigned int at = 0u; (EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                           .array = filters, .index = at) != JSON_NONE) &&
                               (args->info->filter_count < CLI_DEBUG_FILTERS);
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = reply,
                                            .array = filters, .index = at);
        const char *const filter =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = reply,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                          .object = one, .name = "filter"),
                       .length_pointer = EMBED_NULL);
        // a filter is the adapter's own id for it, and one cut short names none. The read skips it, as one with none
        if ((filter == EMBED_NULL) ||
            (cellul.len(&(CatenaFinitaCfg){.src = filter, .cap = NAME_MAX_LEN}) == NAME_MAX_LEN))
        {
            continue;
        }
        CliDebugFilter *const session_at = &args->info->filters[args->info->filter_count];
        (void)cellul.copy(
            &(CatenaFinitaCfg){.dst = session_at->filter, .src = filter, .cap = EMBED_SIZEOF(session_at->filter)});
        // the label is for display alone, and one past its room shows cut to it
        (void)cellul.copy(&(CatenaFinitaCfg){
            .dst = session_at->label,
            .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = reply,
                              .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                                 .object = one, .name = "label"),
                              .fallback = filter),
            .cap = EMBED_SIZEOF(session_at->label)});
        session_at->on = 0;
        for (unsigned int on = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = exceptions, .index = on) != JSON_NONE;
             on += 1u)
        {
            const char *const named =
                EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                              .array = exceptions, .index = on),
                           .length_pointer = EMBED_NULL);
            session_at->on =
                session_at->on || ((named != EMBED_NULL) &&
                                   (cellul.eq(&(CatenaFinitaCfg){.src = named, .other = filter, .cap = POOL_BYTES})));
        }
        args->info->filter_count += 1u;
    }
    args->info->conditions =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsConditionalBreakpoints"));
    args->info->hits =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsHitConditionalBreakpoints"));
    args->info->logs =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsLogPoints"));
    args->info->memory =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsReadMemoryRequest"));
    args->info->disassembly =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsDisassembleRequest"));
    args->info->data =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsDataBreakpoints"));
    args->info->exception_info =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsExceptionInfoRequest"));
    args->info->step_back =
        EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx, .json = reply,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = reply,
                                      .object = capabilities, .name = "supportsStepBack"));
    args->info->recorded = args->plan->recording;
    args->info->has_process = args->plan->has_pid;
    args->info->process = args->plan->pid;
}

// whether `text` ends with `ending`, case aside
int debug_session_arguments_ends_with(const DebugArgumentsCtx *args)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    const embed_word size = cellul.len(&(CatenaFinitaCfg){.src = args->ending, .cap = POOL_BYTES});
    for (embed_word at = 0u; (size <= length) && (at < size); at += 1u)
    {
        char one = args->text[length - size + at];
        // Explicit cast reads the byte as its code point
        one = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)one});
        if (one != args->ending[at])
        {
            return 0;
        }
    }
    return size <= length;
}

// how many times `mark`, `mark_size` bytes, occurs in `size` bytes of `text`, each occurrence past the one before
unsigned long long debug_session_arguments_marks_counted(const DebugArgumentsCtx *args)
{
    unsigned long long count = 0ULL;
    for (unsigned long long at = 0ULL; at + args->mark_size <= args->size_value;)
    {
        const int marked =
            memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->mark, .bytes = args->mark_size}) == 0;
        count += marked ? 1ULL : 0ULL;
        at += marked ? args->mark_size : 1ULL;
    }
    return count;
}

// whether a string is digits alone, its number into `value`: a number past 64 bits stays a string
int debug_session_arguments_digits(const DebugArgumentsCtx *args)
{
    unsigned long long *value = args->value;
    unsigned long long whole = 0ULL;
    int digits = (args->length > 0ULL);
    for (unsigned long long at = 0ULL; digits && (at < args->length); at += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(args->text[at] - '0');
        // Explicit cast reads the byte as its code point
        digits = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)args->text[at]}) &&
                 (whole <= (18446744073709551615ULL - digit) / 10ULL);
        whole = (whole * 10ULL) + digit;
    }
    *value = whole;
    return digits;
}

// a text trimmed of spaces at both ends: its start, its length into `length`
const char *debug_session_arguments_trim(const DebugArgumentsCtx *args)
{
    unsigned long long *length = args->length_pointer;
    unsigned long long end = cellul.len(&(CatenaFinitaCfg){.src = args->text, .cap = POOL_BYTES});
    unsigned long long start = 0ULL;
    // Explicit cast reads the character as the byte that the search takes
    while ((start < end) &&
           (cellul.chr(&(CatenaFinitaCfg){.src = s_spaces, .cap = POOL_BYTES, .byte = (embed_u8)args->text[start]}) !=
            EMBED_NULL))
    {
        start += 1ULL;
    }
    // Explicit cast reads the character as the byte that the search takes
    while ((end > start) &&
           (cellul.chr(&(CatenaFinitaCfg){
                .src = s_spaces, .cap = POOL_BYTES, .byte = (embed_u8)args->text[end - 1ULL]}) != EMBED_NULL))
    {
        end -= 1ULL;
    }
    *length = end - start;
    return args->text + start;
}

// whether a pattern names a path, as one with a slash, a star or a dot that is not a module's dotted name does
int debug_session_arguments_names_path(const DebugArgumentsCtx *args)
{
    int marked = 0;
    int dotted = 1;
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->one, .cap = POOL_BYTES});
    marked = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->one, .at = 0ULL, .size = size,
                        .set = "/\\*.") < size;
    dotted = EMBED_CALL(text_at_size_classes.end_class, TextAtSizeClassesCfg, .text = args->one, .at = 0ULL,
                        .size = size, .classes = TEXT_CHARACTERS | TEXT_DIGITS | TEXT_END_ASCII, .set = "_.") == size;
    return marked && !dotted;
}

// whether the array `array` of `json` contains the string `text`
int debug_session_find_contains(const DebugFindCtx *args)
{
    const Json *json = args->json;
    unsigned int array = args->array;
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                          .array = array, .index = at) != JSON_NONE;
         at += 1u)
    {
        const char *const one = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                              .json_read = json, .array = array, .index = at),
                                           .length_pointer = EMBED_NULL);
        if ((one != EMBED_NULL) && (cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->text, .cap = POOL_BYTES})))
        {
            return 1;
        }
    }
    return 0;
}

// the names of the toolchains `named`, `count` of them, joined by the word "or" of the locale into `out`
void debug_session_find_names_join(const DebugFindCtx *args)
{
    const Json *json = args->json;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        mmgr_line_put(args->out, (at > 0u) ? command_line_message("list.or") : "");
        mmgr_line_put(args->out,
                      EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                 .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                    .object = args->named[at], .name = "name"),
                                 .fallback = ""));
    }
}

// the toolchains `named`, `count` of them, with the one of id `ahead` put first, the others in their order
void debug_session_find_ahead_first(const DebugFindCtx *args)
{
    const Json *json = args->json;
    unsigned int first = 0u;
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        if (!cellul.eq(&(CatenaFinitaCfg){
                .src = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = json,
                                  .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                                     .object = args->named_out[at], .name = "id"),
                                  .fallback = ""),
                .other = args->ahead,
                .cap = POOL_BYTES}))
        {
            continue;
        }
        const unsigned int tool = args->named_out[at];
        const unsigned int word_text = args->words[at];
        for (unsigned int moved = at; moved > first; moved -= 1u)
        {
            args->named_out[moved] = args->named_out[moved - 1u];
            args->words[moved] = args->words[moved - 1u];
        }
        args->named_out[first] = tool;
        args->words[first] = word_text;
        first += 1u;
    }
}

// the last lines of what a build wrote that are not blank, CLI_DEBUG_TAIL of them at max, joined by "\n" into `out`
void debug_session_find_tail(const DebugFindCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    VerbaLinea *out = args->out;
    unsigned long long starts[CLI_DEBUG_TAIL];
    unsigned long long ends[CLI_DEBUG_TAIL];
    unsigned int count = 0u;
    for (unsigned long long start = 0ULL; start < size;)
    {
        const TextLine bounds =
            EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = start, .size = size);
        const unsigned long long next = bounds.next;
        unsigned long long end = bounds.stop;
        end = ((end > start) && (text[end - 1ULL] == '\r')) ? end - 1ULL : end;
        int blank = 1;
        {
            unsigned long long at = start;
            while (blank && (at < end))
            {
                // Explicit cast reads the character as the byte that the search takes
                blank = (cellul.chr(&(CatenaFinitaCfg){
                             .src = " \t\f\v\r", .cap = POOL_BYTES, .byte = (embed_u8)text[at]}) != EMBED_NULL);
                at += 1ULL;
            }
        }
        if (!blank)
        {
            const unsigned int place = (count < CLI_DEBUG_TAIL) ? count : CLI_DEBUG_TAIL - 1u;
            for (unsigned int moved = 0u; (count >= CLI_DEBUG_TAIL) && (moved + 1u < CLI_DEBUG_TAIL); moved += 1u)
            {
                starts[moved] = starts[moved + 1u];
                ends[moved] = ends[moved + 1u];
            }
            starts[place] = start;
            ends[place] = end;
            count = (count < CLI_DEBUG_TAIL) ? count + 1u : count;
        }
        start = next;
    }
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(out, (at > 0u) ? "\n" : "");
        EMBED_CALL(json_tree_length_out.lossy, JsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)text + starts[at], .length = ends[at] - starts[at]);
    }
}

// the extension that the file `path` names, lowercase, into `out`, sized for NAME_MAX_LEN. It is empty where the
// file has none. Also its name without its extension into `stem`, sized for PATH_MAX_LEN
void debug_session_find_name_parts(const DebugFindCtx *args)
{
    char *out = args->out_capacity;
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    const char *const dot =
        EMBED_CALL(text_byte.last, TextByteCfg, .text = name,
                   .length_value = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .byte = '.');
    const int has = (dot != EMBED_NULL) && (dot != name);
    VerbaLinea extension = {out, NAME_MAX_LEN, 0ULL};
    EMBED_CALL(text_out_name.append_lower, TextOutNameCfg, .out = &extension, .text = has ? (dot + 1) : "");
    mmgr_line_finish(&extension);
    VerbaLinea stem_line = {args->stem, PATH_MAX_LEN, 0ULL};
    mmgr_line_put_n(&stem_line, name,
                    has ? (unsigned long long)(dot - name)
                        : cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    mmgr_line_finish(&stem_line);
}
