// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// recent.c: the files opened last and the commands run last. A list is one cell of its entries, each ended by a 0, with
// the offset that each starts at beside it. The call reads it from the entry that orior's folder stores it under, the
// first time a caller asks. It writes it back there as a push changes it, a line an entry
#include "recent.h"

#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/machine/state.h"
#include "../../../../includes/text/text.h"

// the key each list has in orior's folder
static const char *const s_recent_keys[CLI_RECENT_LISTS] = {"recent.files", "recent.commands"};

// A list. It holds its entries in one movable cell, a 0 after each, EMBED_NULL where it has none, and the cell's bytes.
// It also holds the offset where each entry starts, how many, and whether the read from orior's folder ran
typedef struct
{
    const CarcerMovableEntry *text;
    unsigned long long bytes;
    unsigned int start[CLI_RECENT_MAX];
    unsigned int count;
    int read;
} RecentList;

static RecentList s_recent[CLI_RECENT_LISTS];

typedef struct
{
    unsigned int list;
    const char *text;
    unsigned long long length;
    const CellOwner *owner;
} RecentCtx;

// The list `list`'s entries read out of their cell into a temporary cell of `owner`, which the caller in this module
// gives back. EMBED_NULL where the list has none or the pool has no cell for it
EMBED_INLINE char *recent_text_copy(const RecentCtx *args)
{
    const RecentList *const list = &s_recent[args->list];
    char *const copy =
        (list->text != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(list->bytes, args->owner) : EMBED_NULL;
    if (copy != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list->text, .offset = 0ULL, .dst = copy, .bytes = list->bytes});
    }
    return copy;
}

// The list `list` positioned anew from `length` bytes of `text`. Each line is an entry and an empty line is none, at
// max CLI_RECENT_MAX of them, in a cell sized to them with their ends. The list stays as it was where the cells
// cannot meet it
EMBED_INLINE void recent_positioned(const RecentCtx *args)
{
    RecentList *const list = &s_recent[args->list];
    unsigned long long bytes = 0ULL;
    unsigned int count = 0u;
    for (unsigned long long at = 0ULL; (at < args->length) && (count < CLI_RECENT_MAX);)
    {
        // the entry's newline found a word at a time
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                                  .at = at, .size = args->length, .set = "\n");
        bytes += (end > at) ? (end - at) + 1ULL : 0ULL;
        count += (end > at) ? 1u : 0u;
        at = end + 1ULL;
    }
    // the entries positioned in a temporary cell, then written whole into a movable cell of the list's own
    char *const cell = (bytes != 0ULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_machine_owner) : EMBED_NULL;
    const CarcerMovableEntry *const retained =
        (cell != EMBED_NULL) ? g_platform_guard->movable_buf_alloc(bytes, g_machine_owner) : EMBED_NULL;
    if ((bytes != 0ULL) && (retained == EMBED_NULL))
    {
        g_platform_guard->buf_release(cell, g_machine_owner);
        return;
    }
    unsigned int positioned = 0u;
    unsigned long long used = 0ULL;
    for (unsigned long long at = 0ULL; (at < args->length) && (positioned < count);)
    {
        // the entry's newline found a word at a time
        const unsigned long long end = EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->text,
                                                  .at = at, .size = args->length, .set = "\n");
        if (end > at)
        {
            memor.cpy(&(MemoriaCfg){.dst = cell + used, .src = args->text + at, .bytes = end - at});
            cell[used + (end - at)] = '\0';
            // the cell is below CLI_RECENT_MAX entries of a path's length, far inside an unsigned int
            list->start[positioned] = (unsigned int)used;
            used += (end - at) + 1ULL;
            positioned += 1u;
        }
        at = end + 1ULL;
    }
    if (retained != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = retained, .offset = 0ULL, .src = cell, .bytes = bytes});
    }
    g_platform_guard->buf_release(cell, g_machine_owner);
    (void)g_platform_guard->movable_buf_release(list->text, g_machine_owner);
    list->text = retained;
    list->bytes = bytes;
    list->count = positioned;
}

// the list `list` read from orior's folder the first time a caller asks for it
EMBED_INLINE void recent_read(const RecentCtx *args)
{
    RecentList *const list = &s_recent[args->list];
    if (list->read)
    {
        return;
    }
    list->read = 1;
    char folder[PATH_MAX_LEN];
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        return;
    }
    StateEntries entries = state_entries_alloc(&(StateEntriesCfg){.folder = folder, .owner = g_machine_owner});
    // the list's text read out of the entries' cell into a cell of this call
    const unsigned long long size =
        state_entry_size(&(StateEntryCfg){.entries = &entries, .key = s_recent_keys[args->list]});
    char *const value =
        (size != STATE_NONE) ? g_platform_guard->temporary_buf_alloc(size + 1ULL, g_machine_owner) : EMBED_NULL;
    if ((value != EMBED_NULL) &&
        (state_entry_value(&(StateEntryCfg){
             .entries = &entries, .key = s_recent_keys[args->list], .out = value, .capacity = size + 1ULL}) !=
         EMBED_NULL))
    {
        EMBED_CALL(recent_positioned, RecentCtx, .list = args->list, .text = value, .length = size);
    }
    g_platform_guard->buf_release(value, g_machine_owner);
    state_entries_release(&(StateEntriesCfg){.entries = &entries});
}

void cli_recent_push(const CliRecentCfg *args)
{
    if ((args->list >= CLI_RECENT_LISTS) || (args->entry == EMBED_NULL))
    {
        return;
    }
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = args->entry, .cap = PATH_MAX_LEN});
    const int broken =
        cellul.find(&(CatenaFinitaCfg){.src = args->entry, .cap = length, .other = "\n", .other_cap = 1ULL}) !=
        EMBED_NULL;
    if ((length == 0ULL) || broken)
    {
        return;
    }
    EMBED_CALL(recent_read, RecentCtx, .list = args->list);
    const RecentList *const list = &s_recent[args->list];
    // the entries read out, then the entry first and every other entry of the list in its order, a line each, for
    // this push alone
    char *const text = EMBED_CALL(recent_text_copy, RecentCtx, .list = args->list, .owner = g_machine_owner);
    const unsigned int count = (text != EMBED_NULL) ? list->count : 0u;
    unsigned long long bytes = length + 1ULL;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        bytes += cellul.len(&(CatenaFinitaCfg){.src = text + list->start[at], .cap = PATH_MAX_LEN}) + 1ULL;
    }
    char *const joined = g_platform_guard->temporary_buf_alloc(bytes + ERR_MSG_MAX_LEN, g_machine_owner);
    if (joined == EMBED_NULL)
    {
        g_platform_guard->buf_release(text, g_machine_owner);
        return;
    }
    VerbaLinea line = {joined, bytes, 0ULL};
    mmgr_line_put(&line, args->entry);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *const one = text + list->start[at];
        if (!cellul.eq(&(CatenaFinitaCfg){.src = one, .other = args->entry, .cap = PATH_MAX_LEN}))
        {
            mmgr_line_ch(&line, '\n');
            mmgr_line_put(&line, one);
        }
    }
    const unsigned long long written = mmgr_line_finish(&line);
    EMBED_CALL(recent_positioned, RecentCtx, .list = args->list, .text = joined, .length = written);
    char folder[PATH_MAX_LEN];
    VerbaLinea err_msg = {joined + bytes, ERR_MSG_MAX_LEN, 0ULL};
    if ((written != 0ULL) && EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder))
    {
        (void)state_value_save(
            &(StateValueCfg){.folder = folder, .key = s_recent_keys[args->list], .value = joined, .err_msg = &err_msg});
    }
    g_platform_guard->buf_release(joined, g_machine_owner);
    g_platform_guard->buf_release(text, g_machine_owner);
}

unsigned long long cli_recent_bytes(const CliRecentCfg *args)
{
    if (args->list >= CLI_RECENT_LISTS)
    {
        return 0ULL;
    }
    EMBED_CALL(recent_read, RecentCtx, .list = args->list);
    const RecentList *const list = &s_recent[args->list];
    return (list->text != EMBED_NULL) ? list->bytes : 0ULL;
}

unsigned int cli_recent_read(const CliRecentCfg *args)
{
    const unsigned long long bytes = cli_recent_bytes(args);
    if ((bytes == 0ULL) || (bytes > args->capacity))
    {
        return 0u;
    }
    const RecentList *const list = &s_recent[args->list];
    // the entries read out of this module's cell into the caller's buffer, the rows located in it
    if (!g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = list->text, .offset = 0ULL, .dst = args->text_out, .bytes = bytes}))
    {
        return 0u;
    }
    const unsigned int count = (list->count < args->max) ? list->count : args->max;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        args->rows_out[at] = args->text_out + list->start[at];
    }
    return count;
}
