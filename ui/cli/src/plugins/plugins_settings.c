// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_settings.c: the settings of each plugin, its plugin.json read once into a tree and kept in memory. Every
// reader of a plugin gets the kept tree, and a dotted key reaches a setting. A change of a setting changes the kept
// tree in place (plugins.h)
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/command_line/command_line_base.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"

// One plugin as the table keeps it. The record holds the plugin's id, whether it is the reader's, and its folder. It
// holds the place of its text among the plugins that come with orior, or the cell of the reader's text. It also holds
// the size of the text, the tree and the root of the tree. The tree's cell is EMBED_NULL where the text is no JSON
typedef struct
{
    char id[NAME_MAX_LEN];
    int user;
    char folder[PATH_MAX_LEN];
    unsigned int bundled;
    const CarcerMovableEntry *text;
    unsigned long long size;
    JsonStored tree;
    unsigned int root;
} PluginsEntry;

// The head of the table's cell: the count of plugins after it
typedef struct
{
    unsigned int count;
} PluginsTableHead;

// the offset in the table's cell of the plugin `at`
#define PLUGINS_ENTRY_AT(at) (EMBED_SIZEOF(PluginsTableHead) + ((unsigned long long)(at) * EMBED_SIZEOF(PluginsEntry)))

// The table as the build fills it: a cell of the temporary tier of `capacity` plugins, `count` of them kept
typedef struct
{
    PluginsEntry *retained;
    unsigned int count;
    unsigned int capacity;
} PluginsBuilt;

typedef struct
{
    const CarcerMovableEntry *table;
    unsigned int at;
    PluginsEntry *retained;
    Json *json;
    char **text_out;
    const char *id;
    void (*each)(const EachPluginCfg *args);
    void *context;
} PluginsSettingsCtx;

// The token of the table's cell, the integer of its address. A reader copies one plugin out inside a pass of the
// turnstiles, and never reads the plugin there. A writer swaps the token, drains the passes that began before the
// swap, and only then gives back what the old token led to
static embed_atomic_word s_table_token;
static EmbedTurnstiles s_table_turnstiles;

// each plugin of the files counted
static void plugins_count(const EachPluginCfg *args)
{
    PluginsBuilt *const built = (PluginsBuilt *)args->context;
    built->capacity += 1u;
}

// the place among the plugins that come with orior of the one whose text is `text`, or the count of them where none is
EMBED_INLINE unsigned int plugins_bundled_place(const char *text)
{
    unsigned int at = 0u;
    while ((at < bundled_plugins_count()) && ((const char *)bundled_plugins()[at].text != text))
    {
        at += 1u;
    }
    return at;
}

// a text copied into `out`, sized for `capacity` bytes, with its end
EMBED_INLINE void plugins_text_copy(char *out, unsigned long long capacity, const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = capacity - 1ULL});
    memor.cpy(&(MemoriaCfg){.dst = out, .src = text, .bytes = length});
    out[length] = '\0';
}

// one plugin of the files kept: its names, its text where it is the reader's, and its text read into a stored tree
static void plugins_entry_add(const EachPluginCfg *args)
{
    PluginsBuilt *const built = (PluginsBuilt *)args->context;
    if (built->count >= built->capacity)
    {
        return;
    }
    PluginsEntry *const retained = &built->retained[built->count];
    memor.set(&(MemoriaCfg){.dst = retained, .val = 0, .bytes = EMBED_SIZEOF(*retained)});
    plugins_text_copy(retained->id, EMBED_SIZEOF(retained->id), args->plugin->id);
    retained->user = args->plugin->folder != EMBED_NULL;
    plugins_text_copy(retained->folder, EMBED_SIZEOF(retained->folder), retained->user ? args->plugin->folder : "");
    retained->bundled = retained->user ? bundled_plugins_count() : plugins_bundled_place(args->plugin->text);
    retained->size = args->plugin->size;
    retained->root = JSON_NONE;
    if (retained->user)
    {
        // the reader's text goes into a cell of its own with its end, and the module does not read its file again
        retained->text = g_platform_guard->movable_buf_alloc(args->plugin->size + 1ULL, g_plugins_owner);
        if (retained->text == EMBED_NULL)
        {
            return;
        }
        const char end = '\0';
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = retained->text, .offset = 0ULL, .src = args->plugin->text, .bytes = args->plugin->size});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = retained->text, .offset = args->plugin->size, .src = &end, .bytes = 1ULL});
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int root = EMBED_CALL(
        json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json, .text = args->plugin->text,
        .size = args->plugin->size, .nodes_more = 0u, .text_more = 0ULL, .err_msg = &err_msg, .owner = g_plugins_owner);
    if ((root != JSON_NONE) && EMBED_CALL(json_tree_stored.json_stored, JsonTreeStoredCfg, .json_read = &json,
                                          .stored = &retained->tree, .owner = g_plugins_owner))
    {
        retained->root = root;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    built->count += 1u;
}

// the cells of one kept plugin given back
EMBED_INLINE void plugins_entry_release(PluginsEntry *retained)
{
    json_stored_release(&(JsonStoredCfg){.stored = &retained->tree});
    if (retained->text != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(retained->text, g_plugins_owner);
        retained->text = EMBED_NULL;
    }
}

// every plugin of the files kept in a new table's cell: the token of the cell, or EMBED_NULL where the pool refuses a
// cell
static const CarcerMovableEntry *plugins_table_build(void)
{
    PluginsBuilt built = {EMBED_NULL, 0u, 0u};
    plugins_files_each(&(PluginsEachCfg){.each = plugins_count, .context = &built});
    built.retained = (built.capacity != 0u)
                         ? g_platform_guard->temporary_buf_alloc(
                               (unsigned long long)built.capacity * EMBED_SIZEOF(PluginsEntry), g_plugins_owner)
                         : EMBED_NULL;
    if ((built.retained == EMBED_NULL) && (built.capacity != 0u))
    {
        return EMBED_NULL;
    }
    plugins_files_each(&(PluginsEachCfg){.each = plugins_entry_add, .context = &built});
    const CarcerMovableEntry *const table =
        g_platform_guard->movable_buf_alloc(PLUGINS_ENTRY_AT(built.count), g_plugins_owner);
    if (table == EMBED_NULL)
    {
        for (unsigned int at = 0u; at < built.count; at += 1u)
        {
            plugins_entry_release(&built.retained[at]);
        }
        g_platform_guard->buf_release(built.retained, g_plugins_owner);
        return EMBED_NULL;
    }
    const PluginsTableHead head = {built.count};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .src = &head, .bytes = EMBED_SIZEOF(head)});
    if (built.count != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = table,
                                .offset = PLUGINS_ENTRY_AT(0u),
                                .src = built.retained,
                                .bytes = (unsigned long long)built.count * EMBED_SIZEOF(PluginsEntry)});
    }
    g_platform_guard->buf_release(built.retained, g_plugins_owner);
    return table;
}

// the count of plugins of the table `table`, 0 where the table is none
EMBED_INLINE unsigned int plugins_table_count(const CarcerMovableEntry *table)
{
    PluginsTableHead head = {0u};
    if (table != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .dst = &head, .bytes = EMBED_SIZEOF(head)});
    }
    return head.count;
}

// the table `table` given back: each kept plugin's cells, then the table's own cell
EMBED_INLINE void plugins_table_release(const CarcerMovableEntry *table)
{
    const unsigned int count = plugins_table_count(table);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        PluginsEntry retained;
        if (g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = table, .offset = PLUGINS_ENTRY_AT(at), .dst = &retained, .bytes = EMBED_SIZEOF(retained)}))
        {
            plugins_entry_release(&retained);
        }
    }
    if (table != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_release(table, g_plugins_owner);
    }
}

// the token of the table, inside a pass. EMBED_NULL before the first build and after the end of the settings
EMBED_INLINE const CarcerMovableEntry *plugins_table_held(void)
{
    // the token goes through the atomic word as the integer of its address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_table_token);
}

// The table built where no call built it before, before a reader enters its pass. One compare-and-swap from 0 puts
// the first table in. A build that finds a table there first gives its own back, which no reader saw
EMBED_INLINE void plugins_table_ready(void)
{
    if (EMBED_CALL(embed_atomic_word_load, EmbedAtomicWordLoadCfg, .word = &s_table_token) != 0u)
    {
        return;
    }
    const CarcerMovableEntry *const built = plugins_table_build();
    embed_atomic_word_value none = 0u;
    // the token goes through the atomic word as the integer of its address
    if (!EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_table_token,
                    .expected = &none, .value = (embed_atomic_word_value)(embed_word)built))
    {
        plugins_table_release(built);
    }
}

// the token exchanged for `table`, the passes before the exchange drained, and the old table given back whole
static void plugins_table_swapped(const CarcerMovableEntry *table)
{
    // the token goes through the atomic word as the integer of its address
    const CarcerMovableEntry *const before = (const CarcerMovableEntry *)(embed_word)EMBED_CALL(
        embed_atomic_word_exchange, EmbedAtomicWordExchangeCfg, .word = &s_table_token,
        .value = (embed_atomic_word_value)(embed_word)table);
    EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_table_turnstiles);
    plugins_table_release(before);
}

// The plugin `at` of the table copied out, inside a pass. Its record goes into `retained`, and its tree into `json`, a
// tree in a cell of the call's own. The reader's text goes into a cell of the call's own at `text_out`. 1, or 0 where
// the table has no plugin `at` or the pool refuses a cell
EMBED_INLINE int plugins_entry_copy(const PluginsSettingsCtx *args)
{
    PluginsEntry *const retained = args->retained;
    if ((args->at >= plugins_table_count(args->table)) ||
        !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->table,
                                                                .offset = PLUGINS_ENTRY_AT(args->at),
                                                                .dst = retained,
                                                                .bytes = EMBED_SIZEOF(*retained)}))
    {
        return 0;
    }
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = args->json,
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    if ((retained->tree.cell != EMBED_NULL) && !EMBED_CALL(json_tree_stored.json_pinned, JsonTreeStoredCfg,
                                                           .stored_read = &retained->tree, .json = args->json))
    {
        return 0;
    }
    *args->text_out = EMBED_NULL;
    if (retained->user)
    {
        *args->text_out = g_platform_guard->temporary_buf_alloc(retained->size + 1ULL, g_plugins_owner);
        if ((*args->text_out == EMBED_NULL) ||
            !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = retained->text, .offset = 0ULL, .dst = *args->text_out, .bytes = retained->size + 1ULL}))
        {
            g_platform_guard->buf_release(*args->text_out, g_plugins_owner);
            g_platform_guard->buf_release(args->json->node, retained->tree.owner);
            return 0;
        }
    }
    return 1;
}

// The plugin `at` of the table passed to `each`, with its tree. The call copies the plugin out inside a pass, and
// `each` reads the copy after the pass ends. 1, or 0 where the table has no plugin `at`
EMBED_INLINE int plugins_entry_pass(const PluginsSettingsCtx *args)
{
    PluginsEntry retained;
    Json json;
    char *text = EMBED_NULL;
    plugins_table_ready();
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_table_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&retained);
    const int copied = EMBED_CALL(plugins_entry_copy, PluginsSettingsCtx, .table = plugins_table_held(), .at = args->at,
                                  .retained = &retained, .json = &json, .text_out = &text);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_table_turnstiles, place);
    if (!copied)
    {
        return 0;
    }
    const char *const body = retained.user ? text
                                           : ((retained.bundled < bundled_plugins_count())
                                                  ? (const char *)bundled_plugins()[retained.bundled].text
                                                  : "");
    const Plugin plugin = {retained.id,
                           retained.user ? "user" : "bundled",
                           retained.user ? retained.folder : EMBED_NULL,
                           body,
                           retained.size,
                           (retained.tree.cell != EMBED_NULL) ? &json : EMBED_NULL,
                           retained.root};
    args->each(&(EachPluginCfg){.context = args->context, .plugin = &plugin});
    if (retained.tree.cell != EMBED_NULL)
    {
        g_platform_guard->buf_release(json.node, retained.tree.owner);
    }
    g_platform_guard->buf_release(text, g_plugins_owner);
    return 1;
}

void plugins_settings_each(const PluginsEachCfg *args)
{
    unsigned int at = 0u;
    while (EMBED_CALL(plugins_entry_pass, PluginsSettingsCtx, .at = at, .each = args->each, .context = args->context))
    {
        at += 1u;
    }
}

// the place of the last plugin of the id `id` in the table `table`, or the count of the table's plugins where none is
EMBED_INLINE unsigned int plugins_entry_last(const PluginsSettingsCtx *args)
{
    const unsigned int count = plugins_table_count(args->table);
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = NAME_MAX_LEN}) + 1ULL;
    unsigned int found = count;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (g_platform_guard->movable_buf_compare(&(CarcerMovableCfg){
                .cell = args->table, .offset = PLUGINS_ENTRY_AT(at), .src = args->id, .bytes = bytes}) == 0)
        {
            found = at;
        }
    }
    return found;
}

int plugins_settings_of(const PluginsSettingsOfCfg *args)
{
    // the plugin's id, before the colon of a language that the plugin makes for a folder
    char plugin_id[NAME_MAX_LEN];
    VerbaLinea split = {plugin_id, EMBED_SIZEOF(plugin_id), 0ULL};
    const unsigned long long id_length =
        EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = args->id, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = POOL_BYTES}), .set = ":");
    mmgr_line_put_n(&split, args->id, id_length);
    if (mmgr_line_finish(&split) == 0ULL)
    {
        return 0;
    }
    plugins_table_ready();
    unsigned int at = 0u;
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_table_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&at);
    const CarcerMovableEntry *const table = plugins_table_held();
    at = EMBED_CALL(plugins_entry_last, PluginsSettingsCtx, .table = table, .id = plugin_id);
    const int known = at < plugins_table_count(table);
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_table_turnstiles, place);
    return known &&
           EMBED_CALL(plugins_entry_pass, PluginsSettingsCtx, .at = at, .each = args->each, .context = args->context);
}

// the length of the member name `name` where the key `key` starts with it and ends there or at a dot, else 0
EMBED_INLINE unsigned long long plugins_key_fits(const char *key, const char *name)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = NAME_MAX_LEN});
    if ((length == 0ULL) || !cellul.starts(&(CatenaFinitaCfg){.src = key, .other = name, .cap = NAME_MAX_LEN}) ||
        ((key[length] != '\0') && (key[length] != '.')))
    {
        return 0ULL;
    }
    return length;
}

unsigned int plugins_setting(const PluginsSettingCfg *args)
{
    const Json *const json = args->json;
    unsigned int node = args->node;
    const char *key = args->key;
    while ((key[0] != '\0') && (node != JSON_NONE))
    {
        unsigned long long taken = 0ULL;
        unsigned int next = JSON_NONE;
        if (json->node[node].type == CFG_JSON_OBJECT)
        {
            // the longest member name the key starts with: a name can carry dots
            for (unsigned int member = json->node[node].first; member != JSON_NONE; member = json->node[member].next)
            {
                const unsigned long long length = plugins_key_fits(key, json->text + json->node[member].key);
                if (length > taken)
                {
                    taken = length;
                    next = member;
                }
            }
        }
        else if (json->node[node].type == CFG_JSON_ARRAY)
        {
            unsigned int index = 0u;
            // Explicit cast reads the byte as its code point
            while (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)key[taken]}))
            {
                index = (index * 10u) + (unsigned int)(key[taken] - '0');
                taken += 1ULL;
            }
            next = ((taken != 0ULL) && ((key[taken] == '\0') || (key[taken] == '.')))
                       ? EMBED_CALL(json_tree_array_index.json_item, JsonTreeArrayIndexCfg, .json_read = json,
                                    .array = node, .index = index)
                       : JSON_NONE;
        }
        if (next == JSON_NONE)
        {
            return JSON_NONE;
        }
        node = next;
        key += taken;
        key += (key[0] == '.') ? 1u : 0u;
    }
    return node;
}

// What a change of one setting leaves to give back after its drain: the old table's own cell and the old tree
typedef struct
{
    const CarcerMovableEntry *table;
    JsonStored tree;
} PluginsSettingOld;

// The change of one setting, inside the caller's pass. The call copies the plugin's tree into a tree with room for the
// new value and puts the value. It copies the table, puts the new tree in the copy, and swaps the copy in with one
// compare-and-swap from the table it read. 1 where the swap landed, with what to give back in `old`. 0 where a step
// failed, and -1 where another writer swapped first. Each of the two gives back what it took
EMBED_INLINE int plugins_setting_put(const PluginsSettingSetCfg *args, PluginsSettingOld *old)
{
    const CarcerMovableEntry *const table = plugins_table_held();
    const unsigned int at = EMBED_CALL(plugins_entry_last, PluginsSettingsCtx, .table = table, .id = args->id);
    PluginsEntry retained;
    Json from;
    char *text = EMBED_NULL;
    if (!EMBED_CALL(plugins_entry_copy, PluginsSettingsCtx, .table = table, .at = at, .retained = &retained,
                    .json = &from, .text_out = &text))
    {
        return 0;
    }
    g_platform_guard->buf_release(text, g_plugins_owner);
    if (retained.tree.cell == EMBED_NULL)
    {
        return 0;
    }
    const unsigned long long value_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = PLUGIN_TEXT_CAPACITY});
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = NAME_MAX_LEN});
    Json to;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &to, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    int put =
        EMBED_CALL(json_tree_nodes_max.json_reserve, JsonTreeNodesMaxCfg, .json = &to, .nodes_max = from.nodes + 2u,
                   .text_max = from.used + value_length + name_length + 2ULL, .owner = g_plugins_owner);
    const unsigned int root = put ? EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .node = retained.root,
                                               .to = &to, .from = &from)
                                  : JSON_NONE;
    g_platform_guard->buf_release(from.node, retained.tree.owner);
    const unsigned int object = (root != JSON_NONE) ? EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg,
                                                                 .json = &to, .node = root, .key = args->object)
                                                    : JSON_NONE;
    put = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = &to, .node = object,
                     .type = CFG_JSON_OBJECT);
    const unsigned int value = put ? EMBED_CALL(json_tree_text_length_type.json_string_init, JsonTreeTextLengthTypeCfg,
                                                .json = &to, .text = args->value, .length = value_length)
                                   : JSON_NONE;
    put = (value != JSON_NONE);
    // the old tree stays until the passes that may read it drain, and the store takes a tree of its own
    JsonStored old_tree = retained.tree;
    retained.tree = (JsonStored){0};
    if (put)
    {
        EMBED_CALL(json_tree_object_name.json_set, JsonTreeObjectNameCfg, .json = &to, .object = object,
                   .name = args->name, .value = value);
        put = !to.full && EMBED_CALL(json_tree_stored.json_stored, JsonTreeStoredCfg, .json_read = &to,
                                     .stored = &retained.tree, .owner = g_plugins_owner);
    }
    g_platform_guard->buf_release(to.node, mmgr_owner_of_buf(platform_pool_series(), to.node));
    // the copy of the table, with the new tree's cell and root in place of the kept ones
    const unsigned long long bytes = PLUGINS_ENTRY_AT(plugins_table_count(table));
    const CarcerMovableEntry *const copy =
        put ? g_platform_guard->movable_buf_alloc(bytes, g_plugins_owner) : EMBED_NULL;
    char *const moved =
        (copy != EMBED_NULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_plugins_owner) : EMBED_NULL;
    put = (moved != EMBED_NULL) &&
          g_platform_guard->movable_buf_read(
              &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .dst = moved, .bytes = (embed_word)bytes}) &&
          g_platform_guard->movable_buf_write(
              &(CarcerMovableCfg){.cell = copy, .offset = 0ULL, .src = moved, .bytes = (embed_word)bytes});
    g_platform_guard->buf_release(moved, g_plugins_owner);
    retained.root = root;
    put = put && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                     .cell = copy, .offset = PLUGINS_ENTRY_AT(at), .src = &retained, .bytes = EMBED_SIZEOF(retained)});
    if (!put)
    {
        // a change that failed leaves the table as it was, and gives back what it took
        json_stored_release(&(JsonStoredCfg){.stored = &retained.tree});
        if (copy != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_release(copy, g_plugins_owner);
        }
        return 0;
    }
    // the token goes through the atomic word as the integer of its address
    embed_atomic_word_value expected = (embed_atomic_word_value)(embed_word)table;
    if (!EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_table_token,
                    .expected = &expected, .value = (embed_atomic_word_value)(embed_word)copy))
    {
        json_stored_release(&(JsonStoredCfg){.stored = &retained.tree});
        (void)g_platform_guard->movable_buf_release(copy, g_plugins_owner);
        return -1;
    }
    // the old table shares every other plugin's cells with the copy, and so only its own cell goes back
    old->table = table;
    old->tree = old_tree;
    return 1;
}

int plugins_setting_set(const PluginsSettingSetCfg *args)
{
    plugins_table_ready();
    PluginsSettingOld old = {EMBED_NULL, {0}};
    int put = -1;
    while (put < 0)
    {
        // Explicit cast carries the address of a local of this thread as the place that the pass enters at
        const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_table_turnstiles,
                                              (embed_atomic_uptr_value)(embed_word)&old);
        put = plugins_setting_put(args, &old);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_table_turnstiles, place);
    }
    if (put == 1)
    {
        // the passes that began before the swap end before the old table's own cell and the old tree go back
        EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_table_turnstiles);
        (void)g_platform_guard->movable_buf_release(old.table, g_plugins_owner);
        json_stored_release(&(JsonStoredCfg){.stored = &old.tree});
    }
    return put == 1;
}

void plugins_settings_changed(void)
{
    // the build reads the files on the thread of the caller, and the exchange puts the new table in whole
    plugins_table_swapped(plugins_table_build());
}

void plugins_settings_end(void)
{
    plugins_table_swapped(EMBED_NULL);
}
