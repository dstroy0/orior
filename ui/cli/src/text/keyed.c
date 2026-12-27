// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// keyed.c: texts stored by a key, every store's entries in the modules' shared cells. Each entry holds its key, the
// text beside it, and its text, each ended by a 0. They go one after another in a movable cell of its own. The entries
// themselves go in pages, each a movable cell. The call finds an entry by its key's hash and then its key
#include "../../../../includes/text/keyed.h"
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/text/messages/messages.h"

// the bytes of a text that crosses from one cell to another at a time
#define KEYED_WINDOW 1024u

// the hash of a key, FNV-1a over its bytes
unsigned int keyed_hash(const KeyedKeyAdjacentCfg *args)
{
    unsigned int hash = 2166136261u;
    for (const char *at = args->key; *at != '\0'; at += 1)
    {
        hash = (hash ^ (unsigned char)*at) * 16777619u;
    }
    return hash;
}

typedef struct
{
    const Keyed *keyed;
    const char *key;
    unsigned int hash;
    const char *why;
    Keyed *keyed_out;
    unsigned int at;
    const KeyedEntry *entry;
    unsigned long long needed;
    unsigned long long *capacity_out;
} KeyedCtx;

// a record of the order: the hash and the size of an entry's key, and the entry's place
typedef struct
{
    unsigned int hash;
    unsigned int key_size;
    unsigned int place;
} KeyedOrder;

// the order of two records: by the hash of the key, then by its size. Records of one hash and one size keep the order
// that their entries have
static int keyed_order_of(const void *left, const void *right)
{
    const KeyedOrder *const one = (const KeyedOrder *)left;
    const KeyedOrder *const other = (const KeyedOrder *)right;
    if (one->hash != other->hash)
    {
        return (one->hash < other->hash) ? -1 : 1;
    }
    if (one->key_size != other->key_size)
    {
        return (one->key_size < other->key_size) ? -1 : 1;
    }
    return 0;
}

// the record at `at` of the order of `keyed`
static KeyedOrder keyed_order_at(const Keyed *keyed, unsigned int at)
{
    KeyedOrder record = {0u, 0u, 0u};
    (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = keyed->order,
                                                                 .offset = (embed_word)at * EMBED_SIZEOF(record),
                                                                 .dst = &record,
                                                                 .bytes = EMBED_SIZEOF(record)});
    return record;
}

// The order of the store written again from its entries in use. Their records go in one temporary cell, with the room
// that the sort's merges write. The call sorts them once, and then puts them into one movable cell at their count. The
// cell before goes back. Where the call takes no cell, the order is empty, and a find reports no entry
EMBED_INLINE void keyed_ordered(const KeyedCtx *args)
{
    Keyed *const keyed = args->keyed_out;
    if (keyed->order != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(keyed->order, g_text_owner);
    }
    keyed->order = EMBED_NULL;
    keyed->ordered = 0u;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < keyed->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        count += one.used ? 1u : 0u;
    }
    if (count == 0u)
    {
        return;
    }
    KeyedOrder *const records =
        g_platform_guard->temporary_buf_alloc(2ULL * count * EMBED_SIZEOF(KeyedOrder), g_text_owner);
    if (records == EMBED_NULL)
    {
        return;
    }
    unsigned int filled = 0u;
    for (unsigned int at = 0u; at < keyed->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.used)
        {
            records[filled] = (KeyedOrder){one.hash, one.key_size, at};
            filled += 1u;
        }
    }
    const int sorted = memor.sort(&(MemoriaCfg){.dst = records,
                                                .scratch = records + count,
                                                .count = count,
                                                .bytes = EMBED_SIZEOF(KeyedOrder),
                                                .order = keyed_order_of});
    keyed->order =
        sorted ? g_platform_guard->movable_buf_alloc((unsigned long long)count * EMBED_SIZEOF(KeyedOrder), g_text_owner)
               : EMBED_NULL;
    if (keyed->order != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = keyed->order, .offset = 0u, .src = records, .bytes = (embed_word)count * EMBED_SIZEOF(KeyedOrder)});
        keyed->ordered = count;
    }
    g_platform_guard->buf_release(records, g_text_owner);
}

// The entry stored under `key`, whose hash is `hash`, `entries` where none is. A binary search of the order finds the
// first record of the key's hash and size. The call then reads each record of that hash and size against the key. An
// entry's key is the same where its size and its bytes, 0 and all, are the same
EMBED_INLINE unsigned int keyed_find(const KeyedCtx *args)
{
    const Keyed *keyed = args->keyed;
    // Explicit cast takes the size of a key, a path's, which an unsigned int counts
    const KeyedOrder wanted = {args->hash,
                               (unsigned int)cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES}), 0u};
    unsigned int low = 0u;
    unsigned int high = keyed->ordered;
    while (low < high)
    {
        const unsigned int middle = low + ((high - low) / 2u);
        const KeyedOrder record = keyed_order_at(keyed, middle);
        if (keyed_order_of(&record, &wanted) < 0)
        {
            low = middle + 1u;
        }
        else
        {
            high = middle;
        }
    }
    for (unsigned int at = low; at < keyed->ordered; at += 1u)
    {
        const KeyedOrder record = keyed_order_at(keyed, at);
        if (keyed_order_of(&record, &wanted) != 0)
        {
            break;
        }
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = keyed->page[record.place / KEYED_PAGE],
                                .offset = (embed_word)(record.place % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.used && (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                             .cell = one.cell, .offset = 0u, .src = args->key, .bytes = wanted.key_size + 1u}) == 0))
        {
            return record.place;
        }
    }
    return keyed->entries;
}

// that `keyed` could not store `key`, and why, reported on the standard error
EMBED_INLINE void keyed_reject(const KeyedCtx *args)
{
    char msg_buf[PATH_MAX_LEN + 256u];
    VerbaLinea line = {msg_buf, EMBED_SIZEOF(msg_buf), 0ULL};
    command_line_message_put(&(MessageCfg){.id = "keyed.not-stored",
                                           .out = &line,
                                           .names = (const char *const[]){"store", "key", "reason"},
                                           .values = (const char *const[]){args->keyed->name, args->key, args->why},
                                           .count = 3u});
    mmgr_line_ch(&line, '\n');
    EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 1, .text = msg_buf, .length = line.at);
}

void keyed_begin(const KeyedNameCfg *args)
{
    const char *name = args->name;
    unsigned int entries_max = args->entries_max;
    memor.set(&(MemoriaCfg){.dst = args->keyed_out, .val = 0, .bytes = EMBED_SIZEOF(*args->keyed_out)});
    args->keyed_out->name = name;
    args->keyed_out->entries_max =
        (entries_max < (KEYED_PAGE * KEYED_PAGES)) ? entries_max : (KEYED_PAGE * KEYED_PAGES);
}

// the pages from `at` on given back
EMBED_INLINE void keyed_pages_release(const KeyedCtx *args)
{
    for (unsigned int page = args->at; page < KEYED_PAGES; page += 1u)
    {
        if (args->keyed_out->page[page] != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(args->keyed_out->page[page], g_text_owner);
        }
        args->keyed_out->page[page] = EMBED_NULL;
    }
}

// the entries that contain one moved down together, in the order they are, the pages they leave given back
EMBED_INLINE void keyed_compact(const KeyedCtx *args)
{
    Keyed *keyed = args->keyed_out;
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < keyed->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.used)
        {
            (void)g_platform_guard->movable_buf_write(
                &(CarcerMovableCfg){.cell = keyed->page[count / KEYED_PAGE],
                                    .offset = (embed_word)(count % KEYED_PAGE) * EMBED_SIZEOF(KeyedEntry),
                                    .src = &one,
                                    .bytes = EMBED_SIZEOF(KeyedEntry)});
            count += 1u;
        }
    }
    keyed->entries = count;
    EMBED_CALL(keyed_pages_release, KeyedCtx, .keyed_out = keyed, .at = (count + KEYED_PAGE - 1u) / KEYED_PAGE);
    EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = keyed);
}

// The cell of the key's entry before, where that cell holds `needed` bytes. The entry's place goes empty and the cell
// stays for the new entry. Else the entry before goes, and its cell goes back. Returns the cell kept, or EMBED_NULL for
// none
EMBED_INLINE const CarcerMovableEntry *keyed_cell_reused(const KeyedCtx *args)
{
    Keyed *const keyed = args->keyed_out;
    const unsigned int at = EMBED_CALL(keyed_find, KeyedCtx, .keyed = keyed, .key = args->key, .hash = args->hash);
    if (at >= keyed->entries)
    {
        return EMBED_NULL;
    }
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                            .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                            .dst = &one,
                            .bytes = EMBED_SIZEOF(one)});
    if (!one.used || (one.cell == EMBED_NULL) || (one.size < args->needed))
    {
        EMBED_CALL(keyed_table.remove_at, KeyedCfg, .keyed_out = keyed, .at = at);
        return EMBED_NULL;
    }
    const CarcerMovableEntry *const retained = one.cell;
    one.used = 0;
    one.cell = EMBED_NULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                            .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(KeyedEntry),
                            .src = &one,
                            .bytes = EMBED_SIZEOF(KeyedEntry)});
    *args->capacity_out = one.size;
    return retained;
}

int keyed_append(const KeyedKeyAdjacentCfg *args)
{
    const embed_word key_size = cellul.len(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES});
    const embed_word adjacent_size = cellul.len(&(CatenaFinitaCfg){.src = args->adjacent_value, .cap = POOL_BYTES});
    const unsigned long long text_at = key_size + 1u + adjacent_size + 1u;
    const unsigned long long needed = text_at + args->size_value + 1u;
    // a key put again keeps its cell where the cell holds the new texts. A new cell has half its bytes again as room,
    // and a text that grows a little goes into the same cell
    unsigned long long capacity = needed + (needed / 2ULL);
    const CarcerMovableEntry *const retained =
        EMBED_CALL(keyed_cell_reused, KeyedCtx, .keyed_out = args->keyed_out, .key = args->key,
                   .hash = keyed_key_adjacent.hash(args), .needed = needed, .capacity_out = &capacity);
    if (args->keyed_out->entries == args->keyed_out->entries_max)
    {
        EMBED_CALL(keyed_compact, KeyedCtx, .keyed_out = args->keyed_out);
    }
    const unsigned int page = args->keyed_out->entries / KEYED_PAGE;
    if ((args->keyed_out->entries < args->keyed_out->entries_max) && (args->keyed_out->page[page] == EMBED_NULL))
    {
        args->keyed_out->page[page] =
            g_platform_guard->movable_buf_alloc(KEYED_PAGE * EMBED_SIZEOF(KeyedEntry), g_text_owner);
    }
    if ((args->keyed_out->entries == args->keyed_out->entries_max) || (args->keyed_out->page[page] == EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_release(retained, g_text_owner);
        EMBED_CALL(keyed_reject, KeyedCtx, .keyed = args->keyed_out, .key = args->key,
                   .why = command_line_message("keyed.every-entry-taken"));
        EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = args->keyed_out);
        return 0;
    }
    const CarcerMovableEntry *const place =
        (retained != EMBED_NULL) ? retained : g_platform_guard->movable_buf_alloc(capacity, g_text_owner);
    if (place == EMBED_NULL)
    {
        EMBED_CALL(keyed_reject, KeyedCtx, .keyed = args->keyed_out, .key = args->key,
                   .why = command_line_message("keyed.not-enough-memory"));
        EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = args->keyed_out);
        return 0;
    }
    static const char s_zero = '\0';
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = place, .offset = 0u, .src = args->key, .bytes = key_size + 1u});
    (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
        .cell = place, .offset = key_size + 1u, .src = args->adjacent_value, .bytes = adjacent_size + 1u});
    // a size the cell allocated fits an embed_word; a text out of a cell crosses in windows
    if (args->text_cell == EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = place, .offset = (embed_word)text_at, .src = args->text, .bytes = (embed_word)args->size_value});
    }
    for (unsigned long long at = 0ULL; (args->text_cell != EMBED_NULL) && (at < args->size_value);)
    {
        char window[KEYED_WINDOW];
        const unsigned long long left = args->size_value - at;
        const unsigned long long bytes = (left < EMBED_SIZEOF(window)) ? left : EMBED_SIZEOF(window);
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->text_cell,
                                                                     .offset = (embed_word)(args->text_at + at),
                                                                     .dst = window,
                                                                     .bytes = (embed_word)bytes});
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = place, .offset = (embed_word)(text_at + at), .src = window, .bytes = (embed_word)bytes});
        at += bytes;
    }
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = place, .offset = (embed_word)(needed - 1ULL), .src = &s_zero, .bytes = 1u});
    // a key's and a second text's sizes are a path's and a URI's, far inside what an unsigned int represents
    const KeyedEntry entry = {1,
                              keyed_key_adjacent.hash(args),
                              place,
                              capacity,
                              (unsigned int)key_size,
                              (unsigned int)adjacent_size,
                              text_at,
                              args->size_value};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->keyed_out->page[(args->keyed_out->entries) / KEYED_PAGE],
                            .offset = (embed_word)((args->keyed_out->entries) % KEYED_PAGE) * EMBED_SIZEOF(KeyedEntry),
                            .src = &entry,
                            .bytes = EMBED_SIZEOF(KeyedEntry)});
    args->keyed_out->entries += 1u;
    EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = args->keyed_out);
    return 1;
}

unsigned int keyed_find_hash(const KeyedKeyCfg *args)
{
    const unsigned int at =
        EMBED_CALL(keyed_find, KeyedCtx, .keyed = args->keyed, .key = args->key, .hash = args->hash);
    return (at == args->keyed->entries) ? KEYED_NONE : at;
}

unsigned int text_keyed_find(const KeyedKeyAdjacentCfg *args)
{
    return EMBED_CALL(keyed_key.find_hash, KeyedKeyCfg, .keyed = args->keyed, .key = args->key,
                      .hash = keyed_key_adjacent.hash(args));
}

void keyed_remove_at(const KeyedCfg *args)
{
    KeyedEntry one = {0};
    (void)g_platform_guard->movable_buf_read(
        &(CarcerMovableCfg){.cell = args->keyed_out->page[(args->at) / KEYED_PAGE],
                            .offset = (embed_word)((args->at) % KEYED_PAGE) * EMBED_SIZEOF(one),
                            .dst = &one,
                            .bytes = EMBED_SIZEOF(one)});
    if (one.used && (one.cell != EMBED_NULL))
    {
        (void)g_platform_guard->movable_buf_release(one.cell, g_text_owner);
    }
    one.used = 0;
    one.cell = EMBED_NULL;
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = args->keyed_out->page[(args->at) / KEYED_PAGE],
                            .offset = (embed_word)((args->at) % KEYED_PAGE) * EMBED_SIZEOF(KeyedEntry),
                            .src = &one,
                            .bytes = EMBED_SIZEOF(KeyedEntry)});
    EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = args->keyed_out);
}

void keyed_remove(const KeyedKeyAdjacentCfg *args)
{
    const unsigned int at = EMBED_CALL(keyed_find, KeyedCtx, .keyed = args->keyed_out, .key = args->key,
                                       .hash = keyed_key_adjacent.hash(args));
    if (at < args->keyed_out->entries)
    {
        EMBED_CALL(keyed_table.remove_at, KeyedCfg, .keyed_out = args->keyed_out, .at = at);
    }
}

void keyed_clear(const KeyedNameCfg *args)
{
    for (unsigned int at = 0u; at < args->keyed_out->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->keyed_out->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.used && (one.cell != EMBED_NULL))
        {
            (void)g_platform_guard->movable_buf_release(one.cell, g_text_owner);
        }
    }
    args->keyed_out->entries = 0u;
    EMBED_CALL(keyed_pages_release, KeyedCtx, .keyed_out = args->keyed_out, .at = 0u);
    EMBED_CALL(keyed_ordered, KeyedCtx, .keyed_out = args->keyed_out);
}

void keyed_each(const KeyedEachCfg *args)
{
    const Keyed *keyed = args->keyed;
    for (unsigned int at = 0u; at < keyed->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = keyed->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        if (one.used)
        {
            EMBED_CALL(args->each, EachKeyedEntryCfg, .context = args->context, .entry = one);
        }
    }
}

unsigned long long keyed_listing_size(const KeyedCfg *args)
{
    unsigned long long size = 0ULL;
    for (unsigned int at = 0u; at < args->keyed->entries; at += 1u)
    {
        KeyedEntry one = {0};
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = args->keyed->page[at / KEYED_PAGE],
                                .offset = (embed_word)(at % KEYED_PAGE) * EMBED_SIZEOF(one),
                                .dst = &one,
                                .bytes = EMBED_SIZEOF(one)});
        size += one.used ? ((unsigned long long)one.key_size + one.adjacent_size + 2ULL) : 0ULL;
    }
    return size;
}
