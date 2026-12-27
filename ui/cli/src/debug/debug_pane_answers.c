// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_answers.c: the calls of debug_pane_answers.h, with the steps that only they take
#include "debug_pane_answers.h"
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/debug/debug_pane_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// a movable cell of `size` bytes, taken with the first `length` bytes of `text`'s cell copied in through a cell of this
// call. The code releases the old cell. The new cell, or EMBED_NULL where the cells cannot meet it, with the old left
// as it is
const CarcerMovableEntry *debug_pane_cell_grown(const DebugPaneCtx *args)
{
    const CarcerMovableEntry *const old = (const CarcerMovableEntry *)args->body;
    const CarcerMovableEntry *const grown = g_platform_guard->movable_buf_alloc(args->size, g_debug_pane_owner);
    if (grown == EMBED_NULL)
    {
        return EMBED_NULL;
    }
    if (args->session != 0ULL)
    {
        unsigned char *const copied = g_platform_guard->temporary_buf_alloc(args->session, g_debug_pane_owner);
        if (copied == EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(grown, g_debug_pane_owner);
            return EMBED_NULL;
        }
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = old, .offset = 0ULL, .dst = copied, .bytes = args->session});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = grown, .offset = 0ULL, .src = copied, .bytes = args->session});
        g_platform_guard->buf_release(copied, g_debug_pane_owner);
    }
    if (old != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(old, g_debug_pane_owner);
    }
    return grown;
}

// the string member `name` of `node`, its bytes into `length_out`: EMBED_NULL where it has none
const char *debug_pane_member(const DebugPaneCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
int debug_pane_number(const DebugPaneCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .value = args->value);
}

// the words a stop's reason reads as in the status line, the reason itself where it is none of the adapters' own
const char *debug_pane_why(const DebugPaneCtx *args)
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

// whether `length` bytes of `text` start a path outside any tree: a root, a drive or a share
int debug_pane_rows_absolute(const DebugPaneRowsCtx *args)
{
    // The call reads the top from the first three bytes of the text, with a terminator. The read stays inside the text.
    // A drive with no separator after it is no root
    char head[4] = {0};
    memor.cpy(&(MemoriaCfg){.dst = head, .src = args->text, .bytes = (args->length < 3ULL) ? args->length : 3ULL});
    const unsigned long long top = EMBED_CALL(path_internal.top, CommandLinePathCtx, .path = head);
    return (top != 0ULL) && (top != 2ULL);
}

// the string member `name` of `node`, its bytes into `length_out`: EMBED_NULL where it has none
const char *debug_pane_rows_member(const DebugPaneRowsCtx *args)
{
    *args->length_out = 0ULL;
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .length_pointer = args->length_out);
}

// the number member `name` of `node` into `value`: 1, or 0 where it has none
int debug_pane_rows_number(const DebugPaneRowsCtx *args)
{
    return EMBED_CALL(cli_debug_json_node_internal.debug_sign, CliDebugJsonNodeCtx, .json = args->json,
                      .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                         .object = args->node, .name = args->name),
                      .value = args->value);
}

// the request's answer, `length` bytes of `text`, read into `tree` in a cell sized to it, the caller's to release:
// its root, JSON_NONE where it is not JSON
unsigned int debug_pane_rows_answer_read(const DebugPaneRowsCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = args->tree,
                      .text = args->text, .size = args->length, .err_msg = &err_msg, .owner = g_debug_pane_owner);
}

// a number of `text`, decimal or with a 0x before it, into `reference_out`. 1, or 0 where the text is no number
int debug_pane_commands_number(const CommandsCtx *args)
{
    const char *end = args->text;
    const unsigned long long value = cellul.to_ulong_in(&(TransfiguroCfg){.src = args->text, .end = &end, .base = 0u});
    // a count of bytes or a frame's place is far inside a long long
    *args->reference_out = (long long)value;
    return (end != args->text) && (*end == '\0');
}

// the answer of `length` bytes at `text` read as JSON into the tree `out` holds. Its root, JSON_NONE where it is no
// JSON
unsigned int debug_pane_commands_answer_read(const CommandsCtx *args)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    return EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = (Json *)args->json,
                      .text = args->text, .size = args->length, .err_msg = &err_msg, .owner = g_debug_pane_owner);
}

// the string member `name` of `node` of `json` copied into `value_out` of `capacity` bytes. 1, or 0 where it has none
int debug_pane_commands_member(const CommandsCtx *args)
{
    unsigned long long length = 0ULL;
    const char *const text =
        EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                   .node = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                                      .object = args->node, .name = args->name),
                   .length_pointer = &length);
    if ((text == EMBED_NULL) || (length >= args->capacity))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = args->value_out, .src = text, .bytes = length});
    args->value_out[length] = '\0';
    return 1;
}

// the place of `name` among the pane's commands, the count where it is none of them
unsigned int debug_pane_commands_named_at(const CommandsCtx *args)
{
    unsigned int at = 0u;
    while ((at < (EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]))) &&
           !cellul.eq(&(CatenaFinitaCfg){.src = s_named[at].name, .other = args->name, .cap = 32ULL}))
    {
        at += 1u;
    }
    return at;
}
