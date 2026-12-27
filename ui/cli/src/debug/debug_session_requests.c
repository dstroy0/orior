// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_session_requests.c: the calls of debug_session_requests.h, with the steps that only they take
#include "debug_session_requests.h"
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
#include "debug_session_processes.h"
#include "debug_start.h"
#include "embed_dispatch_layout.h"
#include "embed_types.h"
#include "recording.h"

// the longest pattern that a breakpoint's path matches
#define CLI_DEBUG_FILLED (1u << 16u)

// a string member of a node written as JSON, `fallback` where it is none, or null where `fallback` is EMBED_NULL
void debug_session_requests_text(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    unsigned long long length = 0ULL;
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                           .json_read = json, .object = node, .name = name),
                                        .length_pointer = &length);
    if ((text == EMBED_NULL) && (args->fallback == EMBED_NULL))
    {
        mmgr_line_put(out, "null");
        return;
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)((text != EMBED_NULL) ? text : args->fallback),
               .length = (text != EMBED_NULL)
                             ? length
                             : cellul.len(&(CatenaFinitaCfg){.src = args->fallback, .cap = POOL_BYTES}));
}

// a signed member of a node written, 0 where it is none
void debug_session_requests_sign(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    long long value = 0LL;
    (void)EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = node, .name = name),
                     .value = &value);
    mmgr_line_decimal_signed(args->out, value);
}

// a line counted from 1 written counted from 0, `fallback` where it is none, its low 32 bits retained as the window's
void debug_session_requests_line(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    unsigned long long line = args->fallback_u64;
    (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                     .json = json,
                     .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = node, .name = name),
                     .value_u64s = &line);
    mmgr_line_decimal(args->out, ((line > 0ULL) ? line - 1ULL : 0ULL) & 0xffffffffULL, 1u);
}

// a path written by `named`, or as it came where the caller gives none
void debug_session_requests_path(const DebugRequestsCtx *args)
{
    VerbaLinea *out = args->out;
    if (args->named != EMBED_NULL)
    {
        EMBED_CALL(args->named, DebugPathWrittenCfg, .context = args->context, .path = args->path, .out = out);
        return;
    }
    EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
               .text_bytes = (const unsigned char *)args->path,
               .length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = POOL_BYTES}));
}

// a variable that an adapter wrote, its name `name` where the caller gives that
void debug_session_requests_variable(const DebugRequestsCtx *args)
{
    const Json *json = args->json;
    const char *name = args->name;
    VerbaLinea *out = args->out;
    mmgr_line_put(out, "{\"name\":");
    if (name != EMBED_NULL)
    {
        EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = out,
                   .text_bytes = (const unsigned char *)name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}));
    }
    else
    {
        EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = "name",
                   .fallback = "", .out = out);
    }
    mmgr_line_put(out, ",\"value\":");
    const int has_value = (EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                         .json_read = json, .object = args->one, .name = "value"),
                                      .length_pointer = EMBED_NULL) != EMBED_NULL);
    EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = json, .node = args->one,
               .name = has_value ? "value" : "result", .fallback = "", .out = out);
    mmgr_line_put(out, ",\"type\":");
    EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = json, .node = args->one, .name = "type",
               .fallback = "", .out = out);
    mmgr_line_put(out, ",\"reference\":");
    EMBED_CALL(debug_session_requests_sign, DebugRequestsCtx, .json = json, .node = args->one,
               .name = "variablesReference", .out = out);
    mmgr_line_put(out, ",\"memory\":");
    EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = json, .node = args->one,
               .name = "memoryReference", .fallback = EMBED_NULL, .out = out);
    mmgr_line_ch(out, '}');
}

void cli_debug_frame_write(const CliDebugOutCtx *args)
{
    const char *const path = EMBED_CALL(
        json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
        .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                .json_read = args->json, .object = args->frame, .name = "source"),
                           .name = "path"),
        .length_pointer = EMBED_NULL);
    mmgr_line_put(args->out, "{\"id\":");
    EMBED_CALL(debug_session_requests_sign, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "id",
               .out = args->out);
    mmgr_line_put(args->out, ",\"name\":");
    EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "name",
               .fallback = "", .out = args->out);
    mmgr_line_put(args->out, ",\"path\":");
    if (path != EMBED_NULL)
    {
        EMBED_CALL(debug_session_requests_path, DebugRequestsCtx, .named = args->named, .context = args->context,
                   .path = path, .out = args->out);
    }
    else
    {
        mmgr_line_put(args->out, "null");
    }
    mmgr_line_put(args->out, ",\"line\":");
    EMBED_CALL(debug_session_requests_line, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "line",
               .fallback_u64 = 1ULL, .out = args->out);
    mmgr_line_put(args->out, ",\"col\":");
    EMBED_CALL(debug_session_requests_line, DebugRequestsCtx, .json = args->json, .node = args->frame, .name = "column",
               .fallback_u64 = 1ULL, .out = args->out);
    mmgr_line_put(args->out, ",\"ip\":");
    EMBED_CALL(debug_session_requests_text, DebugRequestsCtx, .json = args->json, .node = args->frame,
               .name = "instructionPointerReference", .fallback = EMBED_NULL, .out = args->out);
    mmgr_line_ch(args->out, '}');
}

int cli_debug_sign(const CliDebugJsonNodeCtx *args)
{
    long long *value = args->value;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->node, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->node].text
                                 : EMBED_NULL;
    const unsigned long long length = (text != EMBED_NULL) ? args->json->node[args->node].length : 0ULL;
    const int negative = (length > 0ULL) && (text[0] == '-');
    const unsigned long long first = negative ? 1ULL : 0ULL;
    unsigned long long whole = 0ULL;
    int read = (length > first) && (length - first <= 19ULL);
    unsigned long long at = first;
    while (read && (at < length))
    {
        // Explicit cast reads the byte as its code point
        read = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]});
        whole = (whole * 10ULL) + (unsigned long long)(text[at] - '0');
        at += 1ULL;
    }
    read = read && (whole <= (negative ? 9223372036854775808ULL : 9223372036854775807ULL));
    // the least number is its own negative's bits, as two's complement writes it
    if (read)
    {
        if (negative)
        {
            *value = (long long)(0ULL - whole);
        }
        else
        {
            *value = (long long)whole;
        }
    }
    else
    {
        *value = 0LL;
    }
    return read;
}

int cli_debug_unsigned(const CliDebugJsonNodeValueU64sCtx *args)
{
    unsigned long long *value = args->value_u64s;
    const char *const text = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json,
                                        .node = args->node, .type = CFG_JSON_NUMBER)
                                 ? args->json->text + args->json->node[args->node].text
                                 : EMBED_NULL;
    const unsigned long long length = (text != EMBED_NULL) ? args->json->node[args->node].length : 0ULL;
    unsigned long long whole = 0ULL;
    int read = (length > 0ULL) && (length <= 20ULL);
    unsigned long long at = 0ULL;
    while (read && (at < length))
    {
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        // Explicit cast reads the byte as its code point
        read = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]}) &&
               (whole <= (18446744073709551615ULL - digit) / 10ULL);
        whole = (whole * 10ULL) + digit;
        at += 1ULL;
    }
    *value = read ? whole : 0ULL;
    return read;
}

int cli_debug_true(const CliDebugJsonNodeCtx *args)
{
    return EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->node,
                      .type = CFG_JSON_TRUE);
}

const char *cli_debug_text(const CliDebugJsonNodeFallbackCtx *args)
{
    const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                        .json_read = args->json, .node = args->node, .length_pointer = EMBED_NULL);
    return (text != EMBED_NULL) ? text : args->fallback;
}

unsigned long long cli_debug_base64(const CliDebugTextCtx *args)
{
    unsigned long long count = 0ULL;
    unsigned int accum = 0u;
    unsigned int bits = 0u;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        const char one = args->text[at];
        int value;
        // Explicit cast reads the byte as its code point
        if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_UPPER, .byte = (embed_u8)one}))
        {
            value = one - 'A';
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)one}))
        {
            value = one - 'a' + 26;
        }
        // Explicit cast reads the byte as its code point
        else if (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one}))
        {
            value = one - '0' + 52;
        }
        else if ((one == '+') || (one == '-'))
        {
            value = 62;
        }
        else if ((one == '/') || (one == '_'))
        {
            value = 63;
        }
        else
        {
            value = -1;
        }
        if (value < 0)
        {
            continue;
        }
        accum = (accum << 6u) | (unsigned int)value;
        bits += 6u;
        if (bits >= 8u)
        {
            bits -= 8u;
            if (count < args->capacity)
            {
                args->out_bytes[count] = (unsigned char)((accum >> bits) & 0xffu);
                count += 1ULL;
            }
            accum &= (1u << bits) - 1u;
        }
    }
    return count;
}

void cli_debug_step_arguments(const CliDebugJsonLanguageCtx *args)
{
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->to, .node = args->arguments,
                    .type = CFG_JSON_OBJECT))
    {
        return;
    }
    const unsigned int skip = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->stepping, .name = "skip");
    const unsigned int ours_index = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                               .object = args->stepping, .name = "mine_only");
    if (cellul.eq(&(CatenaFinitaCfg){.src = args->language, .other = "python", .cap = POOL_BYTES}))
    {
        const int ours_only =
            (ours_index == JSON_NONE) || EMBED_CALL(cli_debug_json_node_internal.debug_true, CliDebugJsonNodeCtx,
                                                    .json = args->json, .node = ours_index);
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = args->arguments,
                   .name = "justMyCode",
                   .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to,
                                       .type = ours_only ? CFG_JSON_TRUE : CFG_JSON_FALSE));
        const unsigned int rules =
            EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_ARRAY);
        unsigned int count = 0u;
        for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = args->json, .array = skip, .index = at) != JSON_NONE;
             at += 1u)
        {
            const char *const one =
                EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx, .json = args->json,
                           .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                              .json_read = args->json, .array = skip, .index = at),
                           .fallback = "");
            unsigned long long length = 0ULL;
            const char *const trimmed =
                EMBED_CALL(debug_session_arguments_trim, DebugArgumentsCtx, .text = one, .length_pointer = &length);
            if (length == 0ULL)
            {
                continue;
            }
            const unsigned int rule =
                EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_OBJECT);
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = rule,
                       .name = EMBED_CALL(debug_session_arguments_names_path, DebugArgumentsCtx, .one = one) ? "path"
                                                                                                             : "module",
                       .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                           .json = args->to, .text = trimmed, .length = length));
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = rule,
                       .name = "include",
                       .value = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to,
                                           .type = CFG_JSON_FALSE));
            EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->to, .array = rules, .value = rule);
            count += 1u;
        }
        if (count > 0u)
        {
            EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to,
                       .object = args->arguments, .name = "rules", .value = rules);
        }
        return;
    }
    char patterns[CLI_DEBUG_FILLED];
    VerbaLinea joined = {patterns, EMBED_SIZEOF(patterns), 0ULL};
    mmgr_line_put(&joined, "settings set target.process.thread.step-avoid-regexp ");
    unsigned int count = 0u;
    for (unsigned int at = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = skip, .index = at) != JSON_NONE;
         at += 1u)
    {
        unsigned long long length = 0ULL;
        const char *const trimmed =
            EMBED_CALL(debug_session_arguments_trim, DebugArgumentsCtx,
                       .text = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                          .json = args->json,
                                          .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                             .json_read = args->json, .array = skip, .index = at),
                                          .fallback = ""),
                       .length_pointer = &length);
        if (length > 0ULL)
        {
            mmgr_line_put(&joined, (count > 0u) ? "|" : "");
            mmgr_line_put_n(&joined, trimmed, length);
            count += 1u;
        }
    }
    if (count == 0u)
    {
        return;
    }
    const unsigned int had = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->to,
                                        .object = args->arguments, .name = "initCommands");
    const unsigned int commands =
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->to, .node = had,
                   .type = CFG_JSON_ARRAY)
            ? EMBED_CALL(json_tree.json_copy, JsonTreeCfg, .json = args->to, .node = had)
            : EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = CFG_JSON_ARRAY);
    EMBED_CALL(json_tree_array.json_append, JsonTreeArrayCfg, .json = args->to, .array = commands,
               .value = EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                   .json = args->to, .text = joined.out, .length = joined.at));
    EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = args->to, .object = args->arguments,
               .name = "initCommands", .value = commands);
}

void cli_debug_breakpoints_write(const CliDebugSessionCtx *args)
{
    static const char *const s_keys[3] = {"condition", "hitCondition", "logMessage"};
    static const char *const s_fields[3] = {"condition", "hits", "log"};
    mmgr_line_ch(args->out, '[');
    for (unsigned int at = 0u;
         EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = args->json,
                    .array = args->breakpoints, .index = at) != JSON_NONE;
         at += 1u)
    {
        const unsigned int one = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                            .json_read = args->json, .array = args->breakpoints, .index = at);
        unsigned long long line = 0ULL;
        (void)EMBED_CALL(cli_debug_json_node_value_u_64s_internal.debug_unsigned, CliDebugJsonNodeValueU64sCtx,
                         .json = args->json,
                         .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                            .object = one, .name = "line"),
                         .value_u64s = &line);
        mmgr_line_put(args->out, (at > 0u) ? ",{\"line\":" : "{\"line\":");
        mmgr_line_decimal(args->out, (line & 0xffffffffULL) + 1ULL, 1u);
        for (unsigned int field = 0u; field < 3u; field += 1u)
        {
            unsigned long long length = 0ULL;
            const char *const trimmed = EMBED_CALL(
                debug_session_arguments_trim, DebugArgumentsCtx,
                .text = EMBED_CALL(cli_debug_json_node_fallback_internal.text, CliDebugJsonNodeFallbackCtx,
                                   .json = args->json,
                                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                      .json_read = args->json, .object = one, .name = s_fields[field]),
                                   .fallback = ""),
                .length_pointer = &length);
            if (length > 0ULL)
            {
                mmgr_line_put(args->out, ",\"");
                mmgr_line_put(args->out, s_keys[field]);
                mmgr_line_put(args->out, "\":");
                EMBED_CALL(json_tree_length_out.json_quoted_lossy, JsonTreeLengthOutCfg, .out = args->out,
                           .text_bytes = (const unsigned char *)trimmed, .length = length);
            }
        }
        mmgr_line_ch(args->out, '}');
    }
    mmgr_line_ch(args->out, ']');
}
