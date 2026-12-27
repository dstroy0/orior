// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// validate_messages.c: the prover's messages as `lean --json` writes them, and the barrier that a message shows stopped
// the check. Also the axioms that a theorem rests on, and the copy of a file that the call checks
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "validate_internal.h"

// the max bytes of the lines of a check's output that are no message, recorded as one error
#define CLI_VALIDATE_LOOSE (1u << 20u)

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned long long *at;
    unsigned long long *start;
    unsigned long long *length_pointer;
    const Json *json;
    unsigned int object;
    const char *key;
    const char *part;
    unsigned long long *value;
    CliProverMessages *messages;
    unsigned long long length;
    CliProverMessage *message;
    unsigned long long text_size;
    const char *type;
    unsigned long long type_size;
    unsigned int array;
    const char *line;
    unsigned long long number;
    const char *const *names;
    const unsigned long long *values;
    unsigned int count;
    VerbaLinea *out;
    VerbaLinea *changed;
    CliValidateWorkState *work;
} ValidateMessagesCtx;
// the next line of `size` bytes from `at`, split at "\n", with a "\r" before it taken off. 1 with its start and size,
// or 0 where none remains
EMBED_INLINE int messages_line(const ValidateMessagesCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned long long *at = args->at;
    unsigned long long *start = args->start;
    unsigned long long *length = args->length_pointer;
    if (*at >= size)
    {
        return 0;
    }
    *start = *at;
    const TextLine bounds = EMBED_CALL(platform_text_at.line_at, TextAtCfg, .text = text, .at = *at, .size = size);
    unsigned long long end = bounds.stop;
    *at = bounds.next;
    end -= bounds.stop - bounds.cut;
    *length = end - *start;
    return 1;
}

// `length` bytes from `start` trimmed of ASCII whitespace, as their start and length
EMBED_INLINE void messages_trim(const ValidateMessagesCtx *args)
{
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = args->text + *args->start,
               .size = *args->length_pointer, .from_u64s = &from, .to_u64s = &to);
    *args->start += from;
    *args->length_pointer = to - from;
}

// the whole number `part` of the member `key` of `object`, as serde reads a u64: 1, or 0 where there is none
EMBED_INLINE int messages_position(const ValidateMessagesCtx *args)
{
    const Json *json = args->json;
    unsigned int object = args->object;
    unsigned long long *value = args->value;
    const unsigned int member = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                           .object = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg,
                                                                .json_read = json, .object = object, .name = args->key),
                                           .name = args->part);
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0;
    }
    const char *const text = json->text + json->node[member].text;
    const unsigned long long length = json->node[member].length;
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]})) ||
            (sum > (~0ULL - digit) / 10ULL))
        {
            return 0;
        }
        sum = (sum * 10ULL) + digit;
    }
    *value = sum;
    return length > 0ULL;
}

// a text put in the messages' texts: its place, or CLI_VALIDATE_NONE where it does not fit
EMBED_INLINE unsigned long long messages_write(const ValidateMessagesCtx *args)
{
    if (args->messages->used + args->length > CLI_VALIDATE_MESSAGE_TEXT)
    {
        return CLI_VALIDATE_NONE;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = args->messages->text + args->messages->used, .src = args->text, .bytes = args->length});
    args->messages->used += args->length;
    return args->messages->used - args->length;
}

// a message put with its text and type, where it and they fit
EMBED_INLINE void messages_append(const ValidateMessagesCtx *args)
{
    const char *text = args->text;
    unsigned long long text_size = args->text_size;
    const char *type = args->type;
    unsigned long long type_size = args->type_size;
    args->message->text = EMBED_CALL(messages_write, ValidateMessagesCtx, .work = args->work,
                                     .messages = args->messages, .text = text, .length = text_size);
    args->message->text_size = text_size;
    args->message->type = EMBED_CALL(messages_write, ValidateMessagesCtx, .work = args->work,
                                     .messages = args->messages, .text = type, .length = type_size);
    args->message->type_size = type_size;
    if ((args->messages->count < CLI_VALIDATE_MESSAGES) && (args->message->text != CLI_VALIDATE_NONE) &&
        (args->message->type != CLI_VALIDATE_NONE))
    {
        args->messages->message[args->messages->count] = *args->message;
        args->messages->count += 1u;
    }
}

// What one call of cli_validate_messages_get works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    char loose[CLI_VALIDATE_LOOSE];
} CliValidateMessagesGetCell;

// cli_validate_messages_get, working in `cell`
static void cli_validate_messages_get_with(const CliValidateSizeCtx *args, CliValidateMessagesGetCell *cell)
{
    VerbaLinea loose = {cell->loose, EMBED_SIZEOF(cell->loose), 0ULL};
    args->messages->count = 0u;
    args->messages->used = 0ULL;
    Json json;
    unsigned long long at = 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    while (EMBED_CALL(messages_line, ValidateMessagesCtx, .work = args->work, .text = args->output, .size = args->size,
                      .at = &at, .start = &start, .length_pointer = &length))
    {
        EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json,
                   .node_json_node_pointer = args->work->line_nodes, .nodes_max = CLI_VALIDATE_LINE_NODES,
                   .text_out = args->work->line_text, .text_max = CLI_VALIDATE_LINE_TEXT);
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea unread = {why, EMBED_SIZEOF(why), 0ULL};
        const unsigned int value =
            EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &json,
                       .text = args->output + start, .size = length, .tokens = args->work->line_tokens,
                       .tokens_max = CLI_VALIDATE_LINE_NODES, .err_msg = &unread);
        if (value == JSON_NONE)
        {
            EMBED_CALL(messages_trim, ValidateMessagesCtx, .work = args->work, .text = args->output, .start = &start,
                       .length_pointer = &length);
            if (length > 0ULL)
            {
                mmgr_line_put(&loose, (loose.at > 0ULL) ? "\n" : "");
                mmgr_line_put_n(&loose, args->output + start, length);
            }
            continue;
        }
        unsigned long long line = 1ULL;
        unsigned long long col = 0ULL;
        unsigned long long end_line = 0ULL;
        unsigned long long end_col = 0ULL;
        (void)EMBED_CALL(messages_position, ValidateMessagesCtx, .work = args->work, .json = &json, .object = value,
                         .key = "pos", .part = "line", .value = &line);
        (void)EMBED_CALL(messages_position, ValidateMessagesCtx, .work = args->work, .json = &json, .object = value,
                         .key = "pos", .part = "column", .value = &col);
        // the call reads lines from 1 as lines from 0, with a 32-bit number's wrapping as Rust's has it
        CliProverMessage message;
        message.line = (unsigned int)((line > 1ULL) ? line : 1ULL) - 1u;
        message.col = (unsigned int)col;
        if (EMBED_CALL(messages_position, ValidateMessagesCtx, .work = args->work, .json = &json, .object = value,
                       .key = "endPos", .part = "line", .value = &end_line))
        {
            message.end_line = (unsigned int)((end_line > 1ULL) ? end_line : 1ULL) - 1u;
        }
        else
        {
            message.end_line = message.line;
        }
        message.end_col = EMBED_CALL(messages_position, ValidateMessagesCtx, .work = args->work, .json = &json,
                                     .object = value, .key = "endPos", .part = "column", .value = &end_col)
                              ? (unsigned int)end_col
                              : message.col + 1u;
        const char *const severity =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = value, .name = "severity"),
                       .length_pointer = EMBED_NULL);
        if (severity == EMBED_NULL)
        {
            message.severity = 3u;
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = severity, .other = "error", .cap = POOL_BYTES}))
        {
            message.severity = 1u;
        }
        else if (cellul.eq(&(CatenaFinitaCfg){.src = severity, .other = "warning", .cap = POOL_BYTES}))
        {
            message.severity = 2u;
        }
        else
        {
            message.severity = 3u;
        }
        unsigned long long text_size = 0ULL;
        unsigned long long type_size = 0ULL;
        const char *const text =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = value, .name = "data"),
                       .length_pointer = &text_size);
        const char *const type =
            EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = &json,
                       .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = &json,
                                          .object = value, .name = "type"),
                       .length_pointer = &type_size);
        EMBED_CALL(messages_append, ValidateMessagesCtx, .work = args->work, .messages = args->messages,
                   .message = &message, .text = (text != EMBED_NULL) ? text : "", .text_size = text_size,
                   .type = (type != EMBED_NULL) ? type : "", .type_size = type_size);
    }
    if (loose.at > 0ULL)
    {
        CliProverMessage message = {1u, 0u, 0u, 0u, 1u, 0ULL, 0ULL, 0ULL, 0ULL};
        EMBED_CALL(messages_append, ValidateMessagesCtx, .work = args->work, .messages = args->messages,
                   .message = &message, .text = cell->loose, .text_size = loose.at, .type = "", .type_size = 0ULL);
    }
}

void cli_validate_messages_get(const CliValidateSizeCtx *args)
{
    CliValidateMessagesGetCell *const cell =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_plugins_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_validate_messages_get_with(args, cell);
    g_platform_guard->buf_release(cell, g_plugins_owner);
}

// whether the JSON array `array` contains a string `text` contains
EMBED_INLINE int messages_any_in(const ValidateMessagesCtx *args)
{
    const Json *json = args->json;
    unsigned int array = args->array;
    const char *text = args->text;
    unsigned long long length = args->length;
    for (unsigned int index = 0u; EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                             .array = array, .index = index) != JSON_NONE;
         index += 1u)
    {
        const char *const part = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg,
                                                               .json_read = json, .array = array, .index = index),
                                            .length_pointer = EMBED_NULL);
        if ((part != EMBED_NULL) && EMBED_CALL(cli_validate_text_length_internal.contains, CliValidateTextLengthCtx,
                                               .work = args->work, .text = text, .length = length, .part = part))
        {
            return 1;
        }
    }
    return 0;
}

int cli_validate_barrier_get(const CliValidateMessagesCtx *args)
{
    const Json *const json = &args->work->json;
    const Tool *const tool = &args->work->tool;
    const char *const text = args->messages_read->text + args->message->text;
    for (unsigned int at = 0u; at < tool->barrier_count; at += 1u)
    {
        const CliBarrier *const barrier = &tool->barriers[at];
        const int stopped =
            EMBED_CALL(cli_validate_json_internal.in_array, CliValidateJsonCtx, .work = args->work, .json = json,
                       .array = barrier->types, .text = args->messages_read->text + args->message->type,
                       .length = args->message->type_size) ||
            EMBED_CALL(messages_any_in, ValidateMessagesCtx, .work = args->work, .json = json,
                       .array = barrier->phrases, .text = text, .length = args->message->text_size);
        if (stopped && !EMBED_CALL(messages_any_in, ValidateMessagesCtx, .work = args->work, .json = json,
                                   .array = barrier->unless, .text = text, .length = args->message->text_size))
        {
            return (int)at;
        }
    }
    return -1;
}

int cli_validate_axioms_get(const CliValidateTextCtx *args)
{
    unsigned long long *name = args->name;
    unsigned long long *name_size = args->name_size;
    unsigned long long *list = args->list;
    unsigned long long *list_size = args->list_size;
    if ((args->size == 0ULL) || (args->text[0] != '\''))
    {
        return 0;
    }
    const char *const closed = memor.chr(&(MemoriaCfg){.src = args->text + 1, .val = '\'', .bytes = args->size - 1ULL});
    *name = 1ULL;
    *name_size = ((closed != EMBED_NULL) ? (unsigned long long)(closed - args->text) : args->size) - 1ULL;
    *list = 0ULL;
    *list_size = 0ULL;
    if (EMBED_CALL(cli_validate_text_length_internal.contains, CliValidateTextLengthCtx, .work = args->work,
                   .text = args->text, .length = args->size, .part = "does not depend on any axioms"))
    {
        return 1;
    }
    static const char s_mark[] = "depends on axioms:";
    const char *const marked = cellul.find(
        &(CatenaFinitaCfg){.src = args->text, .cap = args->size, .other = s_mark, .other_cap = EMBED_SIZEOF(s_mark)});
    if (marked == EMBED_NULL)
    {
        return 0;
    }
    // a mark that find finds lies inside the text
    unsigned long long start = (unsigned long long)(marked - args->text) + EMBED_SIZEOF(s_mark) - 1ULL;
    unsigned long long length = args->size - start;
    EMBED_CALL(messages_trim, ValidateMessagesCtx, .work = args->work, .text = args->text, .start = &start,
               .length_pointer = &length);
    const unsigned long long lead = EMBED_CALL(text_at_size_classes.end_any, TextAtSizeClassesCfg, .text = args->text,
                                               .at = start, .size = start + length, .set = "[") -
                                    start;
    start += lead;
    length -= lead;
    length = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = args->text + start, .at = length,
                        .set = "]");
    *list = start;
    *list_size = length;
    return 1;
}

// one line of the copy, written into `out` with "\n" after it. Each grown option that it sets goes to its grown value,
// where that is larger, and the call reports each change
EMBED_INLINE void copy_line(const ValidateMessagesCtx *args)
{
    char line_buf[8192];
    VerbaLinea work_line = {line_buf, EMBED_SIZEOF(line_buf), 0ULL};
    mmgr_line_put_n(&work_line, args->line, args->length);
    if (!mmgr_line_ok(&work_line))
    {
        mmgr_line_put_n(args->out, args->line, args->length);
        mmgr_line_ch(args->out, '\n');
        return;
    }
    for (unsigned int option = 0u; option < args->count; option += 1u)
    {
        char set[512];
        VerbaLinea set_line = {set, EMBED_SIZEOF(set), 0ULL};
        mmgr_line_put(&set_line, "set_option ");
        mmgr_line_put(&set_line, args->names[option]);
        mmgr_line_ch(&set_line, ' ');
        const unsigned long long set_size = set_line.at;
        unsigned long long at = 0ULL;
        while ((at + set_size <= work_line.at) &&
               (memor.cmp(&(MemoriaCfg){.src = line_buf + at, .other = set, .bytes = set_size}) != 0))
        {
            at += 1ULL;
        }
        if (at + set_size > work_line.at)
        {
            continue;
        }
        const unsigned long long digits_at = at + set_size;
        unsigned long long digits = 0ULL;
        unsigned long long own = 0ULL;
        int fits = 1;
        unsigned long long end = digits_at;
        own = EMBED_CALL(text_at_size.number, TextAtSizeCfg, .text = line_buf, .at = digits_at, .size = work_line.at,
                         .end = &end);
        digits = end - digits_at;
        fits = digits <= 19ULL;
        if ((digits == 0ULL) || !fits || (own == 0ULL) || (own >= args->values[option]))
        {
            continue;
        }
        char value[24];
        VerbaLinea value_line = {value, EMBED_SIZEOF(value), 0ULL};
        mmgr_line_decimal(&value_line, args->values[option], 1u);
        if (work_line.at - digits + value_line.at > EMBED_SIZEOF(line_buf))
        {
            continue;
        }
        ((value_line.at > digits) ? memor.move_up
                                  : memor.move_down)(&(MemoriaCfg){.dst = line_buf + digits_at + value_line.at,
                                                                   .src = line_buf + digits_at + digits,
                                                                   .bytes = work_line.at - digits_at - digits});
        memor.cpy(&(MemoriaCfg){.dst = line_buf + digits_at, .src = value, .bytes = value_line.at});
        work_line.at = work_line.at - digits + value_line.at;
        mmgr_line_put(args->changed, (args->changed->at > 0ULL) ? "; " : "");
        command_line_message_put(&(MessageCfg){.id = "validate-messages.option-raised",
                                               .out = args->changed,
                                               .names = (const char *const[]){"option", "value"},
                                               .values = (const char *const[]){args->names[option], value},
                                               .sizes = (const unsigned long long[]){MESSAGE_WHOLE, value_line.at},
                                               .count = 2u,
                                               .number_names = (const char *const[]){"line", "own"},
                                               .numbers = (const unsigned long long[]){args->number, own},
                                               .number_count = 2u});
    }
    mmgr_line_put_n(args->out, line_buf, work_line.at);
    mmgr_line_ch(args->out, '\n');
}

unsigned long long cli_validate_copy_get(const CliValidateTextSizeCtx *args)
{
    VerbaLinea out = {args->work->copy, CLI_VALIDATE_COPY, 0ULL};
    unsigned long long at = 0ULL;
    unsigned long long start = 0ULL;
    unsigned long long length = 0ULL;
    unsigned long long number = 0ULL;
    while (EMBED_CALL(messages_line, ValidateMessagesCtx, .work = args->work, .text = args->text, .size = args->size,
                      .at = &at, .start = &start, .length_pointer = &length))
    {
        number += 1ULL;
        EMBED_CALL(copy_line, ValidateMessagesCtx, .work = args->work, .line = args->text + start, .length = length,
                   .number = number, .names = args->names, .values = args->values, .count = args->count, .out = &out,
                   .changed = args->changed);
    }
    if (number == 0ULL)
    {
        mmgr_line_ch(&out, '\n');
    }
    const Tool *const tool = &args->work->tool;
    for (unsigned int theorem = 0u; tool->audited && (theorem < args->work->theorem_count); theorem += 1u)
    {
        const char *const name = args->work->names + args->work->theorems[theorem];
        EMBED_CALL(text_out_name.append_fill, TextOutNameCfg, .out = &out, .text = tool->print, .name = "{name}",
                   .value = name);
        mmgr_line_ch(&out, '\n');
    }
    return mmgr_line_ok(&out) ? out.at : CLI_VALIDATE_COPY + 1ULL;
}
