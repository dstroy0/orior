// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// version_catalog_complete.c: what completes the word before the cursor in a version catalog. That is a section's name
// after `[`. In a string, it is the versions' aliases after `version.ref =` or `ref =`, and in a bundle the libraries'.
// Also a table's keys after its `{` or a `,`, by the section that the cursor's line is under
#include "../../../../includes/callback_cfg/callback_cfg.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "version_catalog_internal.h"

// the sections a catalog contains, and the keys of a library's, a plugin's and a version's tables
static const char *const s_sections[5] = {"versions", "libraries", "bundles", "plugins", "metadata"};
static const char *const s_library_keys[5] = {"module", "group", "name", "version", "version.ref"};
static const char *const s_plugin_keys[3] = {"id", "version", "version.ref"};
static const char *const s_version_keys[5] = {"strictly", "require", "prefer", "reject", "rejectAll"};

// whether a character is of a section's name, of an alias, and of a table's key
static int complete_alphanumeric(const CliEachLetterCfg *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = character);
}

static int complete_alias_character(const CliEachLetterCfg *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = character) || (character == '_') ||
           (character == '.') || (character == '-');
}

static int complete_key_character(const CliEachLetterCfg *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(cli_text_table.alphanumeric, CliTextCfg, .character = character) || (character == '.');
}

typedef struct
{
    const char *text;
    unsigned long long line_start;
    unsigned long long *size;
    unsigned long long size_value;
    const char *chosen;
    const char *token;
    unsigned long long token_size;
    CliCompletions *items;
    CliVersionsRead *versions;
} VersionCatalogCompleteCtx;
// the section that the line at `line_start` is under, the last line above it that starts with `[`, into `name`, `*size`
// bytes
EMBED_INLINE const char *complete_section(const VersionCatalogCompleteCtx *args)
{
    const char *text = args->text;
    unsigned long long *size = args->size;
    unsigned long long end = args->line_start;
    while (end > 0u)
    {
        const unsigned long long line_end = (end > 0u) ? end - 1u : 0u;
        unsigned long long start = line_end;
        start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = text, .at = start,
                           .set = "\n");
        if ((start < line_end) && (text[start] == '['))
        {
            const char *const close = memor.chr(
                &(MemoriaCfg){.src = text + start + 1u, .val = ']', .bytes = (embed_word)(line_end - start - 1u)});
            unsigned long long stop = (close != NULL) ? (unsigned long long)(close - text) : line_end;
            stop = ((stop > start + 1u) && (close == NULL) && (text[stop - 1u] == '\r')) ? stop - 1u : stop;
            unsigned long long from = 0ULL;
            unsigned long long to = 0ULL;
            EMBED_CALL(cli_text_size_from_u_64s.trim, CliTextSizeFromU64sCfg, .text = text + start + 1u,
                       .size = stop - start - 1u, .from_u64s = &from, .to_u64s = &to);
            *size = to - from;
            return text + start + 1u + from;
        }
        end = start;
    }
    *size = 0ULL;
    return "";
}

// the aliases of the catalog's section `chosen` put as items after `token`, each with what it is for
EMBED_INLINE void complete_names(const VersionCatalogCompleteCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size_value;
    const char *token = args->token;
    unsigned long long token_size = args->token_size;
    CliCompletions *items = args->items;
    // a description names texts of the catalog's, with a few bytes between them and two a string of a list
    const int read = EMBED_CALL(cli_version_catalog_text_internal.versions_parse, CliVersionCatalogTextCtx,
                                .versions = args->versions, .text = text, .size = size);
    const unsigned long long capacity = args->versions->parsed.used + 16ULL + (2ULL * args->versions->parsed.items);
    char *const about_text = read ? g_platform_guard->temporary_buf_alloc(capacity, g_cli_versions_owner) : NULL;
    for (unsigned int at = 0u; (about_text != NULL) && (at < args->versions->parsed.sections); at += 1u)
    {
        const CliVersionsSection *const section = &args->versions->parsed.section[at];
        if (!cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                     .versions = args->versions, .at = section->name_at),
                                   .other = args->chosen,
                                   .cap = CLI_POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int entry = section->first; entry != CLI_VERSIONS_NONE;
             entry = args->versions->parsed.field[entry].next)
        {
            const CliVersionsField *const field = &args->versions->parsed.field[entry];
            VerbaLinea about = {about_text, capacity, 0ULL};
            EMBED_CALL(cli_version_catalog_field_out_internal.versions_describe, CliVersionCatalogFieldOutCtx,
                       .versions = args->versions, .field = field, .out = &about);
            EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                       .token_size = token_size,
                       .value = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                           .versions = args->versions, .at = field->key_at),
                       .value_size = field->key_size, .type = "constant", .detail = about_text,
                       .detail_size = about.at);
        }
    }
    g_platform_guard->buf_release(about_text, g_cli_versions_owner);
    cli_versions_free(args->versions);
}

// cli_versions_complete, its context names the call's catalog
static void cli_versions_complete_read(const CliVersionCatalogTextSizeAtCtx *args)
{
    CliCompletions *items = args->items;
    unsigned long long line_start = args->at_u64;
    line_start = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->text,
                            .at = line_start, .set = "\n");
    const char *const before = args->text + line_start;
    const unsigned long long before_size = args->at_u64 - line_start;
    unsigned long long section_size = 0ULL;
    const char *const section = EMBED_CALL(complete_section, VersionCatalogCompleteCtx, .versions = args->versions,
                                           .text = args->text, .line_start = line_start, .size = &section_size);
    const unsigned long long lead =
        EMBED_CALL(cli_text_size_from_u_64s.lead, CliTextSizeFromU64sCfg, .text = before, .size = before_size);
    if ((lead < before_size) && (before[lead] == '[') &&
        (memor.chr(&(MemoriaCfg){.src = before, .val = ']', .bytes = (embed_word)before_size}) == NULL))
    {
        const unsigned long long start =
            EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg, .text = args->text, .at = args->at_u64,
                       .of = complete_alphanumeric);
        for (unsigned int one = 0u; one < 5u; one += 1u)
        {
            EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = args->text + start,
                       .token_size = args->at_u64 - start, .value = s_sections[one],
                       .value_size = cellul.len(&(CatenaFinitaCfg){.src = s_sections[one], .cap = CLI_POOL_BYTES}),
                       .type = "module", .detail = "section", .detail_size = 7u);
        }
        return;
    }
    unsigned int quotes = 0u;
    for (unsigned long long one = 0ULL; one < before_size; one += 1u)
    {
        quotes += ((before[one] == '"') || (before[one] == '\'')) ? 1u : 0u;
    }
    const unsigned long long token = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg,
                                                .text = args->text, .at = args->at_u64, .of = complete_alias_character);
    if ((quotes % 2u) == 1u)
    {
        unsigned long long opened = token - line_start;
        opened = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = before, .at = opened,
                            .set = "\"'");
        opened = EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = before, .size = opened);
        if ((opened > 0u) && (before[opened - 1u] == '='))
        {
            unsigned long long named = opened;
            named = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = before, .at = named,
                               .set = "=");
            named = EMBED_CALL(cli_text_size_byte.trimmed_end, CliTextSizeByteCfg, .text = before, .size = named);
            if (EMBED_CALL(cli_text_size_suffix.ends, CliTextSizeSuffixCfg, .text = before, .size = named,
                           .suffix = "ref"))
            {
                EMBED_CALL(complete_names, VersionCatalogCompleteCtx, .versions = args->versions, .text = args->text,
                           .size_value = args->size, .chosen = "versions", .token = args->text + token,
                           .token_size = args->at_u64 - token, .items = items);
                return;
            }
        }
        if ((section_size == 7u) && (memor.cmp(&(MemoriaCfg){.src = section, .other = "bundles", .bytes = 7u}) == 0))
        {
            EMBED_CALL(complete_names, VersionCatalogCompleteCtx, .versions = args->versions, .text = args->text,
                       .size_value = args->size, .chosen = "libraries", .token = args->text + token,
                       .token_size = args->at_u64 - token, .items = items);
        }
        return;
    }
    const char *open = NULL;
    for (unsigned long long one = before_size; one > 0u; one -= 1u)
    {
        if (before[one - 1u] == '{')
        {
            open = before + one - 1u;
            break;
        }
    }
    if ((open == NULL) ||
        (memor.chr(&(MemoriaCfg){.src = open, .val = '}', .bytes = (embed_word)(before + before_size - open)}) != NULL))
    {
        return;
    }
    char last = '\0';
    {
        unsigned long long one = before_size;
        while ((last == '\0') && (one > 0u))
        {
            last = ((before[one - 1u] == '{') || (before[one - 1u] == ',') || (before[one - 1u] == '='))
                       ? before[one - 1u]
                       : '\0';
            one -= 1u;
        }
    }
    if ((last != '{') && (last != ','))
    {
        return;
    }
    const char *const *keys = NULL;
    unsigned int count = 0u;
    if ((section_size == 9u) && (memor.cmp(&(MemoriaCfg){.src = section, .other = "libraries", .bytes = 9u}) == 0))
    {
        keys = s_library_keys;
        count = 5u;
    }
    else if ((section_size == 7u) && (memor.cmp(&(MemoriaCfg){.src = section, .other = "plugins", .bytes = 7u}) == 0))
    {
        keys = s_plugin_keys;
        count = 3u;
    }
    else if ((section_size == 8u) && (memor.cmp(&(MemoriaCfg){.src = section, .other = "versions", .bytes = 8u}) == 0))
    {
        keys = s_version_keys;
        count = 5u;
    }
    char detail_text[1u << 12u];
    VerbaLinea detail = {detail_text, sizeof(detail_text), 0ULL};
    cli_message_put(&(CliMessageCfg){.id = "version-catalog-complete.key-of-section",
                                     .out = &detail,
                                     .names = (const char *const[]){"section"},
                                     .values = (const char *const[]){section},
                                     .sizes = (const unsigned long long[]){section_size},
                                     .count = 1u});
    const unsigned long long start = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg,
                                                .text = args->text, .at = args->at_u64, .of = complete_key_character);
    for (unsigned int one = 0u; one < count; one += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = args->text + start,
                   .token_size = args->at_u64 - start, .value = keys[one],
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = keys[one], .cap = CLI_POOL_BYTES}),
                   .type = "field", .detail = detail_text, .detail_size = detail.at);
    }
}

void cli_versions_complete(const CliVersionCatalogTextSizeAtCtx *args)
{
    CliVersionsRead *const versions = g_platform_guard->temporary_buf_alloc(sizeof(*versions), g_cli_versions_owner);
    if (versions == NULL)
    {
        return;
    }
    // the catalog of this call starts zero
    memor.set(&(MemoriaCfg){.dst = versions, .val = 0, .bytes = sizeof(*versions)});
    CliVersionCatalogTextSizeAtCtx named = *args;
    named.versions = versions;
    cli_versions_complete_read(&named);
    g_platform_guard->buf_release(versions, g_cli_versions_owner);
}
