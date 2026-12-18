// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_settings.c: the settings of each plugin, its plugin.json read once into a tree and kept in memory. Every
// reader of a plugin gets the kept tree, and a dotted key reaches a setting. A change of a setting changes the kept
// tree in place (plugins.h)
#include "../../../../includes/command_line/cli_internal.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "../../../../includes/plugins/plugins.h"

// One plugin as the table keeps it. The record holds the plugin's id, whether it is the reader's, and its folder. It
// holds the place of its text among the plugins that come with orior, or the cell of the reader's text. It also holds
// the size of the text, the tree and the root of the tree. The tree's cell is NULL where the text is no JSON
typedef struct
{
    char id[CLI_NAME_MAX_LEN];
    int user;
    char folder[CLI_PATH_MAX_LEN];
    unsigned int bundled;
    const CarcerMovableEntry *text;
    unsigned long long size;
    CliJsonStored tree;
    unsigned int root;
} PluginsEntry;

// The head of the table's cell: the count of plugins after it
typedef struct
{
    unsigned int count;
} PluginsTableHead;

// the offset in the table's cell of the plugin `at`
#define PLUGINS_ENTRY_AT(at) (sizeof(PluginsTableHead) + ((unsigned long long)(at) * sizeof(PluginsEntry)))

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
    CliJson *json;
    char **text_out;
    const char *id;
    void (*each)(const CliEachPluginCfg *args);
    void *context;
} PluginsSettingsCtx;

// The token of the table's cell, the integer of its address. A reader copies one plugin out inside a pass of the
// turnstiles, and never reads the plugin there. A writer swaps the token, drains the passes that began before the
// swap, and only then gives back what the old token led to
static embed_atomic_word s_table_token;
static EmbedTurnstiles s_table_turnstiles;

// each plugin of the files counted
static void plugins_count(const CliEachPluginCfg *args)
{
    PluginsBuilt *const built = (PluginsBuilt *)args->context;
    built->capacity += 1u;
}

// the place among the plugins that come with orior of the one whose text is `text`, or the count of them where none is
EMBED_INLINE unsigned int plugins_bundled_place(const char *text)
{
    unsigned int at = 0u;
    while ((at < g_cli_bundled_count) && ((const char *)g_cli_bundled[at].text != text))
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
static void plugins_entry_add(const CliEachPluginCfg *args)
{
    PluginsBuilt *const built = (PluginsBuilt *)args->context;
    if (built->count >= built->capacity)
    {
        return;
    }
    PluginsEntry *const retained = &built->retained[built->count];
    memor.set(&(MemoriaCfg){.dst = retained, .val = 0, .bytes = sizeof(*retained)});
    plugins_text_copy(retained->id, sizeof(retained->id), args->plugin->id);
    retained->user = args->plugin->folder != NULL;
    plugins_text_copy(retained->folder, sizeof(retained->folder), retained->user ? args->plugin->folder : "");
    retained->bundled = retained->user ? g_cli_bundled_count : plugins_bundled_place(args->plugin->text);
    retained->size = args->plugin->size;
    retained->root = CLI_JSON_NONE;
    if (retained->user)
    {
        // the reader's text goes into a cell of its own with its end, and the module does not read its file again
        retained->text = g_platform_guard->movable_buf_alloc(args->plugin->size + 1ULL, g_cli_plugins_owner);
        if (retained->text == NULL)
        {
            return;
        }
        const char end = '\0';
        (void)g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
            .cell = retained->text, .offset = 0ULL, .src = args->plugin->text, .bytes = args->plugin->size});
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = retained->text, .offset = args->plugin->size, .src = &end, .bytes = 1ULL});
    }
    char why[CLI_ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    CliJson json;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    const unsigned int root =
        EMBED_CALL(cli_json_tree_text_size_err_msg.json_alloc, CliJsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = args->plugin->text, .size = args->plugin->size, .nodes_more = 0u, .text_more = 0ULL,
                   .err_msg = &err_msg, .owner = g_cli_plugins_owner);
    if ((root != CLI_JSON_NONE) &&
        EMBED_CALL(cli_json_tree_stored.json_stored, CliJsonTreeStoredCfg, .json_read = &json,
                   .stored = &retained->tree, .owner = g_cli_plugins_owner))
    {
        retained->root = root;
    }
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    built->count += 1u;
}

// the cells of one kept plugin given back
EMBED_INLINE void plugins_entry_release(PluginsEntry *retained)
{
    cli_json_stored_release(&(CliJsonStoredCfg){.stored = &retained->tree});
    if (retained->text != NULL)
    {
        (void)g_platform_guard->movable_buf_release(retained->text, g_cli_plugins_owner);
        retained->text = NULL;
    }
}

// every plugin of the files kept in a new table's cell: the token of the cell, or NULL where the pool refuses a cell
static const CarcerMovableEntry *plugins_table_build(void)
{
    PluginsBuilt built = {NULL, 0u, 0u};
    cli_plugins_files_each(&(CliPluginsEachCfg){.each = plugins_count, .context = &built});
    built.retained = (built.capacity != 0u)
                         ? g_platform_guard->temporary_buf_alloc(
                               (unsigned long long)built.capacity * sizeof(PluginsEntry), g_cli_plugins_owner)
                         : NULL;
    if ((built.retained == NULL) && (built.capacity != 0u))
    {
        return NULL;
    }
    cli_plugins_files_each(&(CliPluginsEachCfg){.each = plugins_entry_add, .context = &built});
    const CarcerMovableEntry *const table =
        g_platform_guard->movable_buf_alloc(PLUGINS_ENTRY_AT(built.count), g_cli_plugins_owner);
    if (table == NULL)
    {
        for (unsigned int at = 0u; at < built.count; at += 1u)
        {
            plugins_entry_release(&built.retained[at]);
        }
        g_platform_guard->buf_release(built.retained, g_cli_plugins_owner);
        return NULL;
    }
    const PluginsTableHead head = {built.count};
    (void)g_platform_guard->movable_buf_write(
        &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .src = &head, .bytes = sizeof(head)});
    if (built.count != 0u)
    {
        (void)g_platform_guard->movable_buf_write(
            &(CarcerMovableCfg){.cell = table,
                                .offset = PLUGINS_ENTRY_AT(0u),
                                .src = built.retained,
                                .bytes = (unsigned long long)built.count * sizeof(PluginsEntry)});
    }
    g_platform_guard->buf_release(built.retained, g_cli_plugins_owner);
    return table;
}

// the count of plugins of the table `table`, 0 where the table is none
EMBED_INLINE unsigned int plugins_table_count(const CarcerMovableEntry *table)
{
    PluginsTableHead head = {0u};
    if (table != NULL)
    {
        (void)g_platform_guard->movable_buf_read(
            &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .dst = &head, .bytes = sizeof(head)});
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
                .cell = table, .offset = PLUGINS_ENTRY_AT(at), .dst = &retained, .bytes = sizeof(retained)}))
        {
            plugins_entry_release(&retained);
        }
    }
    if (table != NULL)
    {
        (void)g_platform_guard->movable_buf_release(table, g_cli_plugins_owner);
    }
}

// the token of the table, inside a pass. NULL before the first build and after the end of the settings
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
        !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = args->table, .offset = PLUGINS_ENTRY_AT(args->at), .dst = retained, .bytes = sizeof(*retained)}))
    {
        return 0;
    }
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = args->json,
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    if ((retained->tree.cell != NULL) && !EMBED_CALL(cli_json_tree_stored.json_pinned, CliJsonTreeStoredCfg,
                                                     .stored_read = &retained->tree, .json = args->json))
    {
        return 0;
    }
    *args->text_out = NULL;
    if (retained->user)
    {
        *args->text_out = g_platform_guard->temporary_buf_alloc(retained->size + 1ULL, g_cli_plugins_owner);
        if ((*args->text_out == NULL) ||
            !g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
                .cell = retained->text, .offset = 0ULL, .dst = *args->text_out, .bytes = retained->size + 1ULL}))
        {
            g_platform_guard->buf_release(*args->text_out, g_cli_plugins_owner);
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
    CliJson json;
    char *text = NULL;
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
    const char *const body =
        retained.user
            ? text
            : ((retained.bundled < g_cli_bundled_count) ? (const char *)g_cli_bundled[retained.bundled].text : "");
    const CliPlugin plugin = {retained.id,
                              retained.user ? "user" : "bundled",
                              retained.user ? retained.folder : NULL,
                              body,
                              retained.size,
                              (retained.tree.cell != NULL) ? &json : NULL,
                              retained.root};
    args->each(&(CliEachPluginCfg){.context = args->context, .plugin = &plugin});
    if (retained.tree.cell != NULL)
    {
        g_platform_guard->buf_release(json.node, retained.tree.owner);
    }
    g_platform_guard->buf_release(text, g_cli_plugins_owner);
    return 1;
}

void cli_plugins_settings_each(const CliPluginsEachCfg *args)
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
    const unsigned long long bytes = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_NAME_MAX_LEN}) + 1ULL;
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

int cli_plugins_settings_of(const CliPluginsSettingsOfCfg *args)
{
    // the plugin's id, before the colon of a language that the plugin makes for a folder
    char plugin_id[CLI_NAME_MAX_LEN];
    VerbaLinea split = {plugin_id, sizeof(plugin_id), 0ULL};
    const unsigned long long id_length =
        EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->id, .at = 0ULL,
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->id, .cap = CLI_POOL_BYTES}), .set = ":");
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
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_NAME_MAX_LEN});
    if ((length == 0ULL) || !cellul.starts(&(CatenaFinitaCfg){.src = key, .other = name, .cap = CLI_NAME_MAX_LEN}) ||
        ((key[length] != '\0') && (key[length] != '.')))
    {
        return 0ULL;
    }
    return length;
}

unsigned int cli_plugins_setting(const CliPluginsSettingCfg *args)
{
    const CliJson *const json = args->json;
    unsigned int node = args->node;
    const char *key = args->key;
    while ((key[0] != '\0') && (node != CLI_JSON_NONE))
    {
        unsigned long long taken = 0ULL;
        unsigned int next = CLI_JSON_NONE;
        if (json->node[node].type == CFG_JSON_OBJECT)
        {
            // the longest member name the key starts with: a name can carry dots
            for (unsigned int member = json->node[node].first; member != CLI_JSON_NONE;
                 member = json->node[member].next)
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
                       ? EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json,
                                    .array = node, .index = index)
                       : CLI_JSON_NONE;
        }
        if (next == CLI_JSON_NONE)
        {
            return CLI_JSON_NONE;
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
    CliJsonStored tree;
} PluginsSettingOld;

// The change of one setting, inside the caller's pass. The call copies the plugin's tree into a tree with room for the
// new value and puts the value. It copies the table, puts the new tree in the copy, and swaps the copy in with one
// compare-and-swap from the table it read. 1 where the swap landed, with what to give back in `old`. 0 where a step
// failed, and -1 where another writer swapped first. Each of the two gives back what it took
EMBED_INLINE int plugins_setting_put(const CliPluginsSettingSetCfg *args, PluginsSettingOld *old)
{
    const CarcerMovableEntry *const table = plugins_table_held();
    const unsigned int at = EMBED_CALL(plugins_entry_last, PluginsSettingsCtx, .table = table, .id = args->id);
    PluginsEntry retained;
    CliJson from;
    char *text = NULL;
    if (!EMBED_CALL(plugins_entry_copy, PluginsSettingsCtx, .table = table, .at = at, .retained = &retained,
                    .json = &from, .text_out = &text))
    {
        return 0;
    }
    g_platform_guard->buf_release(text, g_cli_plugins_owner);
    if (retained.tree.cell == NULL)
    {
        return 0;
    }
    const unsigned long long value_length =
        cellul.len(&(CatenaFinitaCfg){.src = args->value, .cap = CLI_PLUGIN_TEXT_CAPACITY});
    const unsigned long long name_length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = CLI_NAME_MAX_LEN});
    CliJson to;
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = &to, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    int put = EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg, .json = &to,
                         .nodes_max = from.nodes + 2u, .text_max = from.used + value_length + name_length + 2ULL,
                         .owner = g_cli_plugins_owner);
    const unsigned int root = put ? EMBED_CALL(cli_json_tree_node.json_copy_from, CliJsonTreeNodeCfg,
                                               .node = retained.root, .to = &to, .from = &from)
                                  : CLI_JSON_NONE;
    g_platform_guard->buf_release(from.node, retained.tree.owner);
    const unsigned int object = (root != CLI_JSON_NONE)
                                    ? EMBED_CALL(cli_plugins_setting_table.setting, CliPluginsSettingCfg, .json = &to,
                                                 .node = root, .key = args->object)
                                    : CLI_JSON_NONE;
    put = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = &to, .node = object,
                     .type = CFG_JSON_OBJECT);
    const unsigned int value =
        put ? EMBED_CALL(cli_json_tree_text_length_type.json_string_init, CliJsonTreeTextLengthTypeCfg, .json = &to,
                         .text = args->value, .length = value_length)
            : CLI_JSON_NONE;
    put = (value != CLI_JSON_NONE);
    // the old tree stays until the passes that may read it drain, and the store takes a tree of its own
    CliJsonStored old_tree = retained.tree;
    retained.tree = (CliJsonStored){0};
    if (put)
    {
        EMBED_CALL(cli_json_tree_object_name.json_set, CliJsonTreeObjectNameCfg, .json = &to, .object = object,
                   .name = args->name, .value = value);
        put = !to.full && EMBED_CALL(cli_json_tree_stored.json_stored, CliJsonTreeStoredCfg, .json_read = &to,
                                     .stored = &retained.tree, .owner = g_cli_plugins_owner);
    }
    g_platform_guard->buf_release(to.node, mmgr_owner_of_buf(platform_pool_series(), to.node));
    // the copy of the table, with the new tree's cell and root in place of the kept ones
    const unsigned long long bytes = PLUGINS_ENTRY_AT(plugins_table_count(table));
    const CarcerMovableEntry *const copy = put ? g_platform_guard->movable_buf_alloc(bytes, g_cli_plugins_owner) : NULL;
    char *const moved = (copy != NULL) ? g_platform_guard->temporary_buf_alloc(bytes, g_cli_plugins_owner) : NULL;
    put = (moved != NULL) &&
          g_platform_guard->movable_buf_read(
              &(CarcerMovableCfg){.cell = table, .offset = 0ULL, .dst = moved, .bytes = (embed_word)bytes}) &&
          g_platform_guard->movable_buf_write(
              &(CarcerMovableCfg){.cell = copy, .offset = 0ULL, .src = moved, .bytes = (embed_word)bytes});
    g_platform_guard->buf_release(moved, g_cli_plugins_owner);
    retained.root = root;
    put = put && g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                     .cell = copy, .offset = PLUGINS_ENTRY_AT(at), .src = &retained, .bytes = sizeof(retained)});
    if (!put)
    {
        // a change that failed leaves the table as it was, and gives back what it took
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &retained.tree});
        if (copy != NULL)
        {
            (void)g_platform_guard->movable_buf_release(copy, g_cli_plugins_owner);
        }
        return 0;
    }
    // the token goes through the atomic word as the integer of its address
    embed_atomic_word_value expected = (embed_atomic_word_value)(embed_word)table;
    if (!EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_table_token,
                    .expected = &expected, .value = (embed_atomic_word_value)(embed_word)copy))
    {
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &retained.tree});
        (void)g_platform_guard->movable_buf_release(copy, g_cli_plugins_owner);
        return -1;
    }
    // the old table shares every other plugin's cells with the copy, and so only its own cell goes back
    old->table = table;
    old->tree = old_tree;
    return 1;
}

int cli_plugins_setting_set(const CliPluginsSettingSetCfg *args)
{
    plugins_table_ready();
    PluginsSettingOld old = {NULL, {0}};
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
        (void)g_platform_guard->movable_buf_release(old.table, g_cli_plugins_owner);
        cli_json_stored_release(&(CliJsonStoredCfg){.stored = &old.tree});
    }
    return put == 1;
}

void cli_plugins_settings_changed(void)
{
    // the build reads the files on the thread of the caller, and the exchange puts the new table in whole
    plugins_table_swapped(plugins_table_build());
}

void cli_plugins_settings_end(void)
{
    plugins_table_swapped(NULL);
}
