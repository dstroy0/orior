// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// plugins_grammar.c: a language plugin's grammar stored for the colorer under `plugin:<id>`. The grammar comes from the
// kept settings of the plugin of that id. The reader's plugin takes the place of one that comes with orior. The tree's
// tables make the grammar whole, and the file stores it again only where the whole grammar changed. A language
// `<id>:<name>` is the language of the plugin `<id>` for the folder `<name>`
#include "../../../../includes/base/pool/pool.h"
#include "../../../../includes/program/plugins/plugins.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "../editor/highlight.h"

// the max plugins with a stored grammar, and the bytes for a whole grammar
#define CLI_PLUGIN_GRAMMARS_MAX 1024u
#define CLI_PLUGIN_GRAMMAR_CAPACITY (4ULL << 20u)

// A plugin with a stored grammar: its id, and the stamp of its whole grammar at the last store
typedef struct
{
    char id[NAME_MAX_LEN];
    unsigned long long stamp;
} CliPluginGrammar;

// The table of the plugins with a stored grammar: their count, then CLI_PLUGIN_GRAMMARS_MAX records
typedef struct
{
    unsigned int count;
    CliPluginGrammar grammar[CLI_PLUGIN_GRAMMARS_MAX];
} CliPluginGrammars;

// The token of the table, a movable cell of one CliPluginGrammars, and 0 before the first store. The atomic word
// holds the integer of the token's address. A reader reads the table inside a pass of these turnstiles, and no call
// writes a table after its swap
static embed_atomic_word s_grammars;
static EmbedTurnstiles s_grammars_turnstiles;

// the table of the plugins as the word holds it now, EMBED_NULL before the first store. The caller is in a pass
static const CarcerMovableEntry *grammars_table(void)
{
    // the atomic word holds the integer of the token's address
    return (const CarcerMovableEntry *)(embed_word)EMBED_CALL(embed_atomic_word_table.load, EmbedAtomicWordLoadCfg,
                                                              .word = &s_grammars);
}

// The plugin that the call looks for: its id, and the folder of its language, empty for none. The record holds the
// tree with the plugin's tables. It records whether the call found a plugin of that id and made its grammar whole in
// `whole`, and why where it did not
typedef struct
{
    const char *id;
    const char *name;
    const char *tree;
    int found;
    int made;
    PlatformText *whole;
    VerbaLinea *err_msg;
} CliGrammarNeedle;

typedef struct
{
    const char *text;
    unsigned long long size;
    const char *key;
    const PlatformText *whole;
    VerbaLinea *err_msg;
    const char *id;
    unsigned long long stamp;
} PluginsGrammarCtx;

// a text's stamp, FNV-1a over its bytes
EMBED_INLINE unsigned long long cli_grammar_stamp(const PluginsGrammarCtx *args)
{
    unsigned long long stamp = 0xcbf29ce484222325ULL;
    for (unsigned long long at = 0ULL; at < args->size; at += 1ULL)
    {
        stamp = (stamp ^ (unsigned char)args->text[at]) * 0x100000001b3ULL;
    }
    return stamp;
}

// the plugin of the id sought, its grammar made whole from the settings the plugins module keeps for it
static void cli_grammar_each(const EachPluginCfg *args)
{
    CliGrammarNeedle *const needle = (CliGrammarNeedle *)args->context;
    needle->found = 1;
    platform_text_reset(needle->whole);
    const Json *const json = args->plugin->json;
    const unsigned int root = (json != EMBED_NULL) ? args->plugin->root : JSON_NONE;
    if (root == JSON_NONE)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-grammar.plugin-s-plugin-json",
                                               .out = needle->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){needle->id},
                                               .count = 1u});
        return;
    }
    const unsigned int grammar =
        EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = json, .node = root, .key = "grammar");
    const int has_grammar = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                       .node = grammar, .type = CFG_JSON_OBJECT);
    if (!has_grammar)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-grammar.plugin-no-grammar",
                                               .out = needle->err_msg,
                                               .names = (const char *const[]){"id"},
                                               .values = (const char *const[]){needle->id},
                                               .count = 1u});
    }
    needle->made = has_grammar &&
                   EMBED_CALL(plugins_err_msg_json.grammar_resolved, PluginsErrMsgJsonCfg, .json = json,
                              .grammar = grammar, .tree = needle->tree, .name = needle->name,
                              .out = &needle->whole->line, .err_msg = needle->err_msg) &&
                   mmgr_line_ok(&needle->whole->line);
    // the plugin's pairs written into its grammar as the brackets the grammar's `@brackets` names, before its last
    // brace
    const unsigned int pairs =
        EMBED_CALL(plugins_setting_table.setting, PluginsSettingCfg, .json = json, .node = root, .key = "pairs");
    if (needle->made &&
        EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = pairs,
                   .type = CFG_JSON_ARRAY) &&
        (platform_text_size(needle->whole) > 2ULL) &&
        (needle->whole->cell[platform_text_size(needle->whole) - 1ULL] == '}'))
    {
        // the closing brace written as the comma before the brackets, the brackets after it, and a brace closes again
        needle->whole->cell[platform_text_size(needle->whole) - 1ULL] = ',';
        mmgr_line_put(&needle->whole->line, "\"brackets\":");
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = pairs,
                   .out = &needle->whole->line, .indent = 0u, .sorted = 0);
        mmgr_line_ch(&needle->whole->line, '}');
        needle->made = mmgr_line_ok(&needle->whole->line);
    }
}

// the whole grammar `whole` stored under `key`: 1, or 0 with why given
EMBED_INLINE int cli_grammar_resolved_store(const PluginsGrammarCtx *args)
{
    const char *key = args->key;
    VerbaLinea *err_msg = args->err_msg;
    Json json;
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = &json, .node_json_node_pointer = EMBED_NULL,
               .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    const unsigned int grammar =
        EMBED_CALL(json_tree_text_size_err_msg.json_alloc, JsonTreeTextSizeErrMsgCfg, .json = &json,
                   .text = args->whole->cell, .size = platform_text_size(args->whole), .nodes_more = 0u,
                   .text_more = 0ULL, .err_msg = err_msg, .owner = g_plugins_owner);
    const int stored =
        (grammar != JSON_NONE) && EMBED_CALL(cli_highlight_key_json.store, CliHighlightKeyJsonCfg, .key = key,
                                             .json = &json, .def = grammar, .err_msg = err_msg);
    g_platform_guard->buf_release(json.node, mmgr_owner_of_buf(platform_pool_series(), json.node));
    EMBED_CALL(json_tree_node_node.json_begin, JsonTreeNodeNodeCfg, .json = (&json),
               .node_json_node_pointer = EMBED_NULL, .nodes_max = 0u, .text_out = EMBED_NULL, .text_max = 0ULL);
    return stored;
}

// 1 where the table holds the plugin `id` with the stamp `stamp`, read inside a pass
static int grammar_stamp_same(const char *id, unsigned long long stamp)
{
    CliPluginGrammar listed;
    // Explicit cast carries the address of a local of this thread as the place that the pass enters at
    const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                          (embed_atomic_uptr_value)(embed_word)&listed);
    const CarcerMovableEntry *const table = grammars_table();
    unsigned int count = 0u;
    if (table != EMBED_NULL)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = table,
                                                                     .offset = EMBED_OFFSETOF(CliPluginGrammars, count),
                                                                     .dst = &count,
                                                                     .bytes = EMBED_SIZEOF(count)});
    }
    int same = 0;
    for (unsigned int at = 0u; !same && (at < count); at += 1u)
    {
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){
            .cell = table,
            .offset = EMBED_OFFSETOF(CliPluginGrammars, grammar) + ((embed_word)at * EMBED_SIZEOF(listed)),
            .dst = &listed,
            .bytes = EMBED_SIZEOF(listed)});
        same = cellul.eq(&(CatenaFinitaCfg){.src = listed.id, .other = id, .cap = NAME_MAX_LEN}) &&
               (listed.stamp == stamp);
    }
    EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
    return same;
}

// The stamp `stamp` of the plugin `id` put into the table, in the place of its record or after the others. One pass
// holds the read of the table, the new table and the compare-and-swap of the word. Thus no store's drain gives the
// table back while the swap compares against it. A swap that lands drains the passes before it, then gives back the
// old table. A swap that fails reads the new table again. Where the table is full or the cellblock cannot meet it,
// the next ask makes the grammar whole again
static void grammar_stamp_published(const char *id, unsigned long long stamp)
{
    // Explicit cast reads the temporary cell as the table that the store makes
    CliPluginGrammars *const grammars =
        (CliPluginGrammars *)g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(CliPluginGrammars), g_plugins_owner);
    const unsigned long long id_bytes = cellul.len(&(CatenaFinitaCfg){.src = id, .cap = NAME_MAX_LEN - 1u}) + 1ULL;
    int published = 0;
    int full = grammars == EMBED_NULL;
    while (!published && !full)
    {
        // Explicit cast carries the address of a local of this thread as the place that the pass enters at
        const unsigned int place = EMBED_CALL(embed_turnstile_enter, EmbedTurnstileEnterCfg, &s_grammars_turnstiles,
                                              (embed_atomic_uptr_value)(embed_word)&published);
        const CarcerMovableEntry *const old = grammars_table();
        if (old != EMBED_NULL)
        {
            (void)g_platform_guard->movable_buf_read(
                &(CarcerMovableCfg){.cell = old, .offset = 0ULL, .dst = grammars, .bytes = EMBED_SIZEOF(*grammars)});
        }
        else
        {
            memor.set(&(MemoriaCfg){.dst = grammars, .val = 0, .bytes = EMBED_SIZEOF(*grammars)});
        }
        unsigned int at = 0u;
        while ((at < grammars->count) &&
               !cellul.eq(&(CatenaFinitaCfg){.src = grammars->grammar[at].id, .other = id, .cap = NAME_MAX_LEN}))
        {
            at += 1u;
        }
        full = at == CLI_PLUGIN_GRAMMARS_MAX;
        const CarcerMovableEntry *table = EMBED_NULL;
        if (!full)
        {
            memor.cpy(&(MemoriaCfg){.dst = grammars->grammar[at].id, .src = id, .bytes = id_bytes});
            grammars->grammar[at].stamp = stamp;
            grammars->count = (at == grammars->count) ? (grammars->count + 1u) : grammars->count;
            table = g_platform_guard->movable_buf_alloc(EMBED_SIZEOF(*grammars), g_plugins_owner);
            full = (table == EMBED_NULL) ||
                   !g_platform_guard->movable_buf_write(&(CarcerMovableCfg){
                       .cell = table, .offset = 0ULL, .src = grammars, .bytes = EMBED_SIZEOF(*grammars)});
        }
        // the atomic word holds the integer of the token's address
        embed_atomic_word_value expected = (embed_atomic_word_value)(embed_word)old;
        published = !full && EMBED_CALL(embed_atomic_word_table.swap_if, EmbedAtomicWordSwapIfCfg, .word = &s_grammars,
                                        .expected = &expected, .value = (embed_atomic_word_value)(embed_word)table);
        EMBED_CALL(embed_turnstile_leave, EmbedTurnstileLeaveCfg, &s_grammars_turnstiles, place);
        if (!published)
        {
            (void)g_platform_guard->movable_buf_release(table, g_plugins_owner);
            continue;
        }
        // the passes that began before the swap end before the old table goes back
        EMBED_CALL(embed_turnstiles_drain, EmbedTurnstilesDrainCfg, &s_grammars_turnstiles);
        (void)g_platform_guard->movable_buf_release(old, g_plugins_owner);
    }
    g_platform_guard->buf_release(grammars, g_plugins_owner);
}

int plugins_grammar_store(const PluginsIdKeyCfg *args)
{
    VerbaLinea named = {args->key, NAME_MAX_LEN, 0ULL};
    mmgr_line_put(&named, "plugin:");
    mmgr_line_put(&named, args->id);
    // the plugin's id, and the folder its language is for after a colon
    char plugin_id[NAME_MAX_LEN];
    VerbaLinea split = {plugin_id, EMBED_SIZEOF(plugin_id), 0ULL};
    const char *name = args->id;
    name += EMBED_CALL(text_at_size_classes.to_any, TextAtSizeClassesCfg, .text = name, .at = 0ULL,
                       .size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES}), .set = ":");
    // the colon lies at or after the id's first character
    mmgr_line_put_n(&split, args->id, (unsigned long long)(name - args->id));
    name = (*name == ':') ? (name + 1) : name;
    if ((mmgr_line_finish(&named) == 0ULL) || (mmgr_line_finish(&split) == 0ULL))
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-grammar.plugin-s-id-longer"));
        return 0;
    }
    PlatformText whole;
    platform_text_begun(&whole, CLI_PLUGIN_GRAMMAR_CAPACITY, platform_place_g_plugins_owner, PLATFORM_TIER_TEMPORARY);
    if (whole.cell == EMBED_NULL)
    {
        mmgr_line_put(args->err_msg, command_line_message("plugins-grammar.not-enough-memory-grammar"));
        return 0;
    }
    char tree[PATH_MAX_LEN];
    if (!EMBED_CALL(plugins_tree_table.tree, PluginsTreeCfg, .tree_out = tree))
    {
        tree[0] = '\0';
    }
    CliGrammarNeedle needle = {plugin_id, name, tree, 0, 0, &whole, args->err_msg};
    (void)EMBED_CALL(plugins_settings_of_table.of, PluginsSettingsOfCfg, .id = plugin_id, .each = cli_grammar_each,
                     .context = &needle);
    const unsigned long long stamp =
        EMBED_CALL(cli_grammar_stamp, PluginsGrammarCtx, .text = whole.cell, .size = platform_text_size(&whole));
    int stored = needle.made && grammar_stamp_same(args->id, stamp);
    if (needle.made && !stored)
    {
        stored = EMBED_CALL(cli_grammar_resolved_store, PluginsGrammarCtx, .key = args->key, .whole = &whole,
                            .err_msg = args->err_msg);
        if (stored)
        {
            grammar_stamp_published(args->id, stamp);
        }
    }
    platform_text_ended(&whole);
    if (!needle.found)
    {
        command_line_message_put(&(MessageCfg){.id = "plugins-grammar.no-plugin-named",
                                               .out = args->err_msg,
                                               .names = (const char *const[]){"plugin_id"},
                                               .values = (const char *const[]){plugin_id},
                                               .count = 1u});
    }
    return stored;
}
