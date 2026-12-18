// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// gradle_complete.c: what completes the word before the cursor in a Gradle script. After a catalog's accessor, it is
// its libraries' aliases, and its versions', plugins' and bundles' under their sections. At the head of a statement, it
// is what the block it is in takes. That is a settings script's own words, or a build script's at the top. In
// `dependencies`, it is the configurations, what the block calls beside them, and those that the script declares.
// Nothing completes in a string or a comment
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/json_tree/json_tree.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "embed_types.h"
#include "gradle_internal.h"
#include "version_catalog_internal.h"

// the max lines of a script indexed for its statements, and the max bytes of a catalog read
#define CLI_GRADLE_LINES (1u << 20u)
#define CLI_GRADLE_CATALOG_TEXT (1u << 22u)

// what a settings script names at its top
static const char *const s_settings_top[9] = {"rootProject",
                                              "include",
                                              "includeBuild",
                                              "pluginManagement",
                                              "dependencyResolutionManagement",
                                              "enableFeaturePreview",
                                              "buildCache",
                                              "plugins",
                                              "gradle"};

// whether a character goes in a catalog's accessor chain
static int complete_chain_character(const CliEachLetterCfg *args)
{
    return cli_each_character.build_word_character(args) || (args->character == '.');
}

typedef struct
{
    const char *root;
    const char *path;
    const char *first;
    unsigned long long first_size;
    const char *rest;
    unsigned long long remainder_size;
    CliCompletions *items;
    const CliGradleScript *script;
} GradleCompleteCtx;
// the aliases of the catalog `first` of the build of the script at `path`, put after `rest`
EMBED_INLINE void complete_catalog(const GradleCompleteCtx *args)
{
    const char *root = args->root;
    const char *path = args->path;
    CliCompletions *items = args->items;
    char value_text[1u << 12u];
    char folder[CLI_PATH_MAX_LEN];
    EMBED_CALL(cli_gradle_root_internal.build_root, CliGradleRootCtx, .root = root, .path = path, .out = folder);
    // the catalogs of the build, a cell of this call, given back once the call has the path of the chosen one
    CliGradleCatalogs *const catalogs = g_platform_guard->temporary_buf_alloc(sizeof(*catalogs), g_cli_gradle_owner);
    if (catalogs == NULL)
    {
        return;
    }
    EMBED_CALL(cli_gradle_folder_internal.catalogs, CliGradleFolderCtx, .folder = folder, .catalogs = catalogs);
    unsigned int chosen = catalogs->count;
    for (unsigned int at = 0u; (chosen == catalogs->count) && (at < catalogs->count); at += 1u)
    {
        chosen =
            ((cellul.len(&(CatenaFinitaCfg){.src = catalogs->name[at], .cap = CLI_POOL_BYTES}) == args->first_size) &&
             (memor.cmp(&(MemoriaCfg){.src = catalogs->name[at], .other = args->first, .bytes = args->first_size}) ==
              0))
                ? at
                : chosen;
    }
    char chosen_path[CLI_PATH_MAX_LEN];
    chosen_path[0] = '\0';
    if (chosen < catalogs->count)
    {
        memor.cpy(&(MemoriaCfg){.dst = chosen_path, .src = catalogs->path[chosen], .bytes = CLI_PATH_MAX_LEN});
    }
    const int found = chosen < catalogs->count;
    g_platform_guard->buf_release(catalogs, g_cli_gradle_owner);
    if (!found)
    {
        return;
    }
    // the catalog read where it lies, mapped while the call reads its aliases, and let go after
    unsigned long long read = 0ULL;
    const unsigned char *const catalog = EMBED_CALL(cli_path_internal.file_alloc, CliPathCtx, .path = chosen_path,
                                                    .size_pointer = &read, .owner = g_cli_gradle_owner);
    CliVersionsAliases aliases;
    const int whole =
        (catalog != NULL) && (read <= CLI_GRADLE_CATALOG_TEXT) &&
        EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = (const char *)catalog, .size = read) &&
        EMBED_CALL(cli_version_catalog_text_size_aliases_internal.versions_aliases, CliVersionCatalogTextSizeAliasesCtx,
                   .text = (const char *)catalog, .size = read, .aliases = &aliases);
    g_platform_guard->buf_release((void *)(embed_word)catalog, g_cli_gradle_owner);
    if (!whole)
    {
        return;
    }
    static const unsigned int s_order[4] = {CLI_VERSIONS_LIBRARIES, CLI_VERSIONS_VERSIONS, CLI_VERSIONS_PLUGINS,
                                            CLI_VERSIONS_BUNDLES};
    static const char *const s_leads[4] = {"", "versions.", "plugins.", "bundles."};
    static const char *const s_types[4] = {"module", "constant", "module", "module"};
    for (unsigned int one = 0u; one < 4u; one += 1u)
    {
        for (unsigned int at = 0u; at < aliases.count; at += 1u)
        {
            const CliVersionsAlias *const alias = &aliases.alias[at];
            if (alias->section != s_order[one])
            {
                continue;
            }
            VerbaLinea value = {value_text, sizeof(value_text), 0ULL};
            mmgr_line_put(&value, s_leads[one]);
            EMBED_CALL(cli_version_catalog_size_out_alias_internal.versions_accessor, CliVersionCatalogSizeOutAliasCtx,
                       .alias = aliases.text + alias->alias_at, .size = alias->alias_size, .out = &value);
            if (mmgr_line_ok(&value))
            {
                EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = args->rest,
                           .token_size = args->remainder_size, .value = value_text, .value_size = value.at,
                           .type = s_types[one], .detail = aliases.text + alias->about_at,
                           .detail_size = alias->about_size);
            }
        }
    }
    g_platform_guard->buf_release(aliases.text, g_cli_versions_owner);
    g_platform_guard->buf_release(aliases.alias, g_cli_versions_owner);
    aliases.alias = NULL;
    aliases.text = NULL;
    aliases.count = 0u;
    aliases.used = 0u;
    aliases.capacity = 0u;
}

// whether the file at `path` is a settings script, by its name in lower case
EMBED_INLINE int complete_settings(const GradleCompleteCtx *args)
{
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    static const char s_settings[] = "settings.gradle";
    for (unsigned int at = 0u; at < sizeof(s_settings) - 1u; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        const char one = (char)ascii.lower(&(AsciiCfg){.byte = (embed_u8)name[at]});
        if (one != s_settings[at])
        {
            return 0;
        }
    }
    return 1;
}

// a configuration the script declares put as an item
EMBED_INLINE void complete_declare(const GradleCompleteCtx *args)
{
    CliCompletions *items = args->items;
    for (unsigned int at = 0u; at < args->script->declares; at += 1u)
    {
        (void)EMBED_CALL(cli_edits_items.completion_append, CliEditsItemsCfg, .items = items,
                         .label = args->script->declared[at], .label_size = args->script->declared_size[at],
                         .type = "function", .detail = cli_message("gradle-complete.declared-configuration"),
                         .detail_size = 22u, .insert = args->script->declared[at],
                         .insert_size = args->script->declared_size[at], .snippet = 0);
    }
}

void cli_gradle_complete(const CliGradleTextCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    CliCompletions *items = args->items;
    if (args->at > CLI_GRADLE_TEXT)
    {
        return;
    }
    // the bytes before the cursor, classed in a cell of their own, given back once the call reads the last of them
    unsigned char *const before = g_platform_guard->temporary_buf_alloc(args->at + 1ULL, g_cli_gradle_owner);
    if (before == NULL)
    {
        return;
    }
    EMBED_CALL(cli_gradle_text_size_class_of_internal.classes, CliGradleTextSizeClassOfCtx, .text = text,
               .size = args->at, .class_of = before);
    const int open = (args->at > 0u) && (before[args->at - 1u] != CLI_GRADLE_CODE) && (text[args->at - 1u] != '\n');
    g_platform_guard->buf_release(before, g_cli_gradle_owner);
    const unsigned long long token = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg, .text = text,
                                                .at = args->at, .of = complete_chain_character);
    const char *const dot =
        memor.chr(&(MemoriaCfg){.src = text + token, .val = '.', .bytes = (embed_word)(args->at - token)});
    if (open)
    {
        return;
    }
    if (dot != NULL)
    {
        const unsigned long long first = (unsigned long long)(dot - text);
        EMBED_CALL(complete_catalog, GradleCompleteCtx, .root = args->root, .path = args->path, .first = text + token,
                   .first_size = first - token, .rest = dot + 1, .remainder_size = args->at - first - 1u,
                   .items = items);
        return;
    }
    unsigned long long line_start = token;
    line_start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = text, .at = line_start,
                            .set = "\n");
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = text + line_start,
               .size = token - line_start, .from_u64s = &from, .to_u64s = &to);
    const char last = (to > from) ? text[line_start + to - 1u] : '\0';
    if ((to > from) && (last != '{') && (last != ';'))
    {
        return;
    }
    CliGradleScript *const script =
        EMBED_CALL(cli_gradle_text_size_internal.read, CliGradleTextSizeCtx, .text = text, .size = size);
    if (script == NULL)
    {
        return;
    }
    const unsigned int inner =
        EMBED_CALL(cli_gradle_text_internal.block_at, CliGradleTextCtx, .at = args->at, .script = script);
    if (inner == CLI_GRADLE_BLOCKS)
    {
        if (EMBED_CALL(complete_settings, GradleCompleteCtx, .path = args->path))
        {
            EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items,
                       .words = s_settings_top, .count = 9u, .type = "keyword", .detail = "settings");
        }
        else
        {
            unsigned int count = 0u;
            const char *const *const words = EMBED_CALL(cli_gradle_size_internal.block_words, CliGradleSizeCtx,
                                                        .name = "allprojects", .size = 11u, .count = &count);
            EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items, .words = words,
                       .count = count, .type = "keyword", .detail = "Gradle");
        }
    }
    else if (EMBED_CALL(cli_gradle_internal.block_by_name, CliGradleCtx, .script = script,
                        .block = &script->block[inner], .name = "dependencies"))
    {
        EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items,
                   .words = g_cli_gradle_configurations, .count = 30u, .type = "function", .detail = "configuration");
        EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items,
                   .words = g_cli_gradle_helpers, .count = 12u, .type = "function", .detail = "dependencies");
        // the script's lines: a cell of their count with each line's start, given back once the call reads the declared
        // ones
        unsigned long long count =
            1ULL + EMBED_CALL(cli_text_size_byte.count, CliTextSizeByteCfg, .text = text, .size = size, .byte = '\n');
        count = (count < CLI_GRADLE_LINES) ? count : CLI_GRADLE_LINES;
        unsigned int *const starts =
            g_platform_guard->temporary_buf_alloc(count * sizeof(unsigned int), g_cli_gradle_owner);
        if (starts != NULL)
        {
            CliBuildLines lines;
            // a count no more than CLI_GRADLE_LINES, which an unsigned int stores
            EMBED_CALL(cli_builds_text_size.build_lines_get, CliBuildsTextSizeCfg, .text = text, .size = size,
                       .starts = starts, .max = (unsigned int)count, .lines_out = &lines);
            EMBED_CALL(cli_gradle_lines_internal.declare, CliGradleLinesCtx, .script = script, .lines = &lines);
            EMBED_CALL(complete_declare, GradleCompleteCtx, .script = script, .items = items);
        }
        g_platform_guard->buf_release(starts, g_cli_gradle_owner);
    }
    else
    {
        const CliGradleBlock *const block = &script->block[inner];
        char block_name[1u << 12u];
        const unsigned long long name_size = (block->name_size < sizeof(block_name)) ? block->name_size : 0ULL;
        memor.cpy(&(MemoriaCfg){.dst = block_name, .src = text + block->name, .bytes = (embed_word)name_size});
        block_name[name_size] = '\0';
        unsigned int count = 0u;
        const char *const *const words = EMBED_CALL(cli_gradle_size_internal.block_words, CliGradleSizeCtx,
                                                    .name = block_name, .size = name_size, .count = &count);
        EMBED_CALL(cli_builds_items_type.build_items, CliBuildsItemsTypeCfg, .items = items, .words = words,
                   .count = count, .type = "keyword", .detail = block_name);
    }
    cli_gradle_release(script);
}
