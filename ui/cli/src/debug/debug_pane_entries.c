// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// debug_pane_entries.c: the calls of debug_pane_entries.h, with the steps that only they take
#include "debug_pane_entries.h"
#include "../../../../includes/develop/debug/debug_pane.h"
#include "../../../../includes/develop/debug/debug_pane_internal.h"
#include "../../../../includes/program/command_line/commands.h"
#include "../../../../includes/program/command_line/rings.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../../../../includes/text/typed.h"
#include "debug_internal.h"
#include "debug_pane_answers.h"
#include "embed_atomic.h"
#include "memoria_anularis/memoria_anularis.h"

// the views' labels, in the order of DEBUG_VIEW_FRAMES and the rest
static const char *const s_labels[DEBUG_VIEWS] = {"debug-pane.frames", "debug-pane.variables", "debug-pane.console"};

unsigned long long debug_pane_text_put(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    const unsigned long long needed = store->used + args->length + 1ULL;
    if (needed > store->size)
    {
        // the old cell rides as the body, the live bytes as the session
        const unsigned long long size = (needed * 2ULL > 256ULL) ? needed * 2ULL : 256ULL;
        const CarcerMovableEntry *const grown = EMBED_CALL(debug_pane_cell_grown, DebugPaneCtx, .size = size,
                                                           .body = (const char *)store->text, .session = store->used);
        if (grown == EMBED_NULL)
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

unsigned int debug_pane_entry_put(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    if (store->count == store->capacity)
    {
        const unsigned int capacity = (store->capacity != 0u) ? store->capacity * 2u : 16u;
        const CarcerMovableEntry *const grown =
            EMBED_CALL(debug_pane_cell_grown, DebugPaneCtx, .size = DEBUG_PANE_ENTRY_AT(capacity),
                       .body = (const char *)store->entry, .session = DEBUG_PANE_ENTRY_AT(store->count));
        if (grown == EMBED_NULL)
        {
            return DEBUG_PANE_NO_ENTRY;
        }
        store->entry = grown;
        store->capacity = capacity;
    }
    const DebugPaneEntry empty = {0};
    const unsigned int at = store->count;
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = store->entry, .offset = DEBUG_PANE_ENTRY_AT(at), .src = &empty, .bytes = EMBED_SIZEOF(DebugPaneEntry)});
    store->count += 1u;
    return at;
}

void debug_pane_text_read(const DebugDebugPaneCtx *args)
{
    const unsigned long long copied = (args->length < args->capacity) ? args->length : (args->capacity - 1ULL);
    if (copied != 0ULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->store->text, .offset = args->offset, .dst = args->text_out, .bytes = copied});
    }
    args->text_out[copied] = '\0';
}

void debug_pane_store_empty(const DebugDebugPaneCtx *args)
{
    DebugPaneStore *const store = args->store;
    if (store->entry != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->entry, g_debug_pane_owner);
    }
    if (store->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(store->text, g_debug_pane_owner);
    }
    *store = (DebugPaneStore){0};
}

const char *debug_pane_label(const DebugPaneViewCfg *args)
{
    const char *const label = (args->view < DEBUG_VIEWS) ? command_line_message(s_labels[args->view]) : "";
    *args->length_out = cellul.len(&(CatenaFinitaCfg){.src = label, .cap = 256ULL});
    return label;
}

void debug_pane_path_written(const DebugPathWrittenCfg *args)
{
    const char *const root = (const char *)args->context;
    const unsigned long long path_length = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = PATH_MAX_LEN});
    const unsigned long long root_length =
        (root != EMBED_NULL) ? cellul.len(&(CatenaFinitaCfg){.src = root, .cap = PATH_MAX_LEN}) : 0ULL;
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

int debug_pane_command_is(const DebugPaneCommandCfg *args)
{
    return EMBED_CALL(debug_pane_commands_named_at, CommandsCtx, .name = args->name) <
           (EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]));
}

unsigned int debug_pane_command_least(const DebugPaneCommandCfg *args)
{
    const unsigned int at = EMBED_CALL(debug_pane_commands_named_at, CommandsCtx, .name = args->name);
    return (at < (EMBED_SIZEOF(s_named) / EMBED_SIZEOF(s_named[0]))) ? s_named[at].least : 0u;
}
