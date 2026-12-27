// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// version_catalog_check.c: a version catalog checked against itself: the faults that stopped its read, and a
// section that it has no place for. Also an alias that is none, or whose accessor another above it has. Then a
// library's alias that starts with a section of the catalog's accessor.
//
// Then each version, library, plugin and bundle written in its form, with its table's keys known. Also the versions
// that it names by `version.ref`, and the libraries that a bundle lists there. Last, each snapshot, with the line that
// refreshes the build's dependencies. The call does not store the accessors of more versions or libraries than
// CLI_VERSIONS_NAMES
#include "../../../../includes/text/messages/messages.h"
#include "version_catalog_internal.h"

// the bytes of a key that a fault names
#define VERSION_CATALOG_KEY_TEXT 1024u

// the keys of a version's table
static const char *const s_version_keys[5] = {"strictly", "require", "prefer", "reject", "rejectAll"};

// the accessors of the section `name`'s entries into `names`, each as long as its key. Thus a cell of as many as the
// section's entries, and one of their keys' bytes, fit them
int cli_versions_names_get(const CliVersionCatalogNameCtx *args)
{
    args->names_out->count = 0u;
    args->names_out->used = 0u;
    unsigned long long count = 0ULL;
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < args->versions->parsed.sections; at += 1u)
    {
        const CliVersionsSection *const section = &args->versions->parsed.section[at];
        if (!cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                     .versions = args->versions, .at = section->name_at),
                                   .other = args->name,
                                   .cap = POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int entry = section->first; entry != CLI_VERSIONS_NONE;
             entry = args->versions->parsed.field[entry].next)
        {
            count += 1ULL;
            bytes += args->versions->parsed.field[entry].key_size;
        }
    }
    // each is under its maximum. Thus it fits an unsigned int
    args->names_out->max = (unsigned int)((count < CLI_VERSIONS_NAMES) ? count : CLI_VERSIONS_NAMES);
    args->names_out->capacity =
        (unsigned int)((bytes < CLI_VERSIONS_NAMES_TEXT) ? bytes : CLI_VERSIONS_NAMES_TEXT) + 1u;
    args->names_out->at = g_platform_guard->temporary_buf_alloc(
        2ULL * (args->names_out->max + 1ULL) * EMBED_SIZEOF(unsigned int), g_versions_owner);
    args->names_out->text = g_platform_guard->temporary_buf_alloc(args->names_out->capacity, g_versions_owner);
    if ((args->names_out->at == EMBED_NULL) || (args->names_out->text == EMBED_NULL))
    {
        g_platform_guard->buf_release(args->names_out->text, g_versions_owner);
        g_platform_guard->buf_release(args->names_out->at, g_versions_owner);
        args->names_out->at = EMBED_NULL;
        args->names_out->size = EMBED_NULL;
        args->names_out->text = EMBED_NULL;
        args->names_out->max = 0u;
        args->names_out->capacity = 0u;
        return 0;
    }
    args->names_out->size = args->names_out->at + args->names_out->max + 1u;
    for (unsigned int at = 0u; at < args->versions->parsed.sections; at += 1u)
    {
        const CliVersionsSection *const section = &args->versions->parsed.section[at];
        if (!cellul.eq(
                &(CatenaFinitaCfg){.src = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                     .versions = args->versions, .at = section->name_at),
                                   .other = args->name,
                                   .cap = POOL_BYTES}))
        {
            continue;
        }
        for (unsigned int entry = section->first; entry != CLI_VERSIONS_NONE;
             entry = args->versions->parsed.field[entry].next)
        {
            const CliVersionsField *const field = &args->versions->parsed.field[entry];
            VerbaLinea line = {args->names_out->text + args->names_out->used,
                               args->names_out->capacity - args->names_out->used, 0ULL};
            EMBED_CALL(cli_version_catalog_size_out_alias_internal.versions_accessor, CliVersionCatalogSizeOutAliasCtx,
                       .versions = args->versions,
                       .alias = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                           .versions = args->versions, .at = field->key_at),
                       .size = field->key_size, .out = &line);
            if ((args->names_out->count < args->names_out->max) && mmgr_line_ok(&line))
            {
                args->names_out->at[args->names_out->count] = args->names_out->used;
                args->names_out->size[args->names_out->count] = (unsigned int)line.at;
                args->names_out->count += 1u;
                args->names_out->used += (unsigned int)line.at;
            }
        }
    }
    return 1;
}

// the accessor of `size` bytes of `name` into `out`, and whether `names` contains it
int cli_versions_contains(const CliVersionCatalogSizeOutCtx *args)
{
    EMBED_CALL(cli_version_catalog_size_out_alias_internal.versions_accessor, CliVersionCatalogSizeOutAliasCtx,
               .versions = args->versions, .alias = args->name, .size = args->size, .out = args->out);
    for (unsigned int at = 0u; at < args->names->count; at += 1u)
    {
        if ((args->names->size[at] == args->out->at) &&
            (memor.cmp(&(MemoriaCfg){.src = args->names->text + args->names->at[at],
                                     .other = args->out->out,
                                     .bytes = args->out->at}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    CliVersionsCheck *check;
    unsigned int finding;
    const char *coordinates;
    unsigned long long size;
    const CliVersionsField *field;
    const char *const *known;
    unsigned int count;
    const char *of;
    CliVersionsRead *versions;
} VersionCatalogCheckCtx;
// the fix that refreshes the build's dependencies, for the snapshot `coordinates`
EMBED_INLINE void check_update(const VersionCatalogCheckCtx *args)
{
    unsigned int finding = args->finding;
    VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    command_line_message_put(&(MessageCfg){.id = "maven-check.update-snapshot",
                                           .out = &title,
                                           .names = (const char *const[]){"coordinates"},
                                           .values = (const char *const[]){args->coordinates},
                                           .sizes = (const unsigned long long[]){(unsigned long long)(args->size)},
                                           .count = 1u});
    char line[PATH_MAX_LEN + 64u];
    VerbaLinea command = {line, EMBED_SIZEOF(line), 0ULL};
    mmgr_line_put(&command, args->check->program);
    mmgr_line_put(&command, " --refresh-dependencies dependencies");
    EMBED_CALL(cli_builds_found.build_run_fix, CliBuildsFoundCfg, .found = args->check->found, .finding = finding,
               .title = &title, .folder = args->check->folder,
               .folder_size = cellul.len(&(CatenaFinitaCfg){.src = args->check->folder, .cap = POOL_BYTES}),
               .line_text = line, .line_size = command.at);
}

// a finding that `text` over `from` to `to` is a snapshot, with the fix that refreshes it
void cli_versions_snapshot(const CliVersionCatalogTextSizeCtx *args)
{
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    mmgr_line_ch(&msg, '`');
    mmgr_line_put_n(&msg, args->text, args->size);
    mmgr_line_put(&msg, command_line_message("gradle-check.snapshot-whose-newest-build"));
    const unsigned int finding =
        EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                   .lines = args->check->lines, .from = from, .to = to, .severity = CLI_BUILD_NOTE, .code = "snapshot");
    EMBED_CALL(check_update, VersionCatalogCheckCtx, .versions = args->versions, .check = args->check,
               .finding = finding, .coordinates = args->text, .size = args->size);
}

// an error over the key of the entry `field`: the message `message`, with the key as `{name}`
void cli_versions_entry_error(const CliVersionCatalogFieldCtx *args)
{
    const char *code = args->code;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    command_line_message_put(&(MessageCfg){
        .id = args->message,
        .out = &msg,
        .names = (const char *const[]){"name"},
        .values = (const char *const[]){EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                   .versions = args->versions, .at = args->field->key_at)},
        .sizes = (const unsigned long long[]){args->field->key_size},
        .count = 1u});
    (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                     .lines = args->check->lines, .from = args->field->from, .to = args->field->to,
                     .severity = CLI_BUILD_ERROR, .code = code);
}

// the fixes that change the span `from` to `to` to each name of `known` near `name`
void cli_versions_adjacent(const CliVersionCatalogSizeCtx *args)
{
    unsigned int finding = args->finding;
    const char *name = args->name;
    unsigned long long size = args->size;
    unsigned long long from = args->from;
    unsigned long long to = args->to;
    CliBuildAdjacent adjacent;
    EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent, .name = name,
               .size = size);
    for (unsigned int at = 0u; at < args->count; at += 1u)
    {
        EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                   .one = args->known[at],
                   .size = cellul.len(&(CatenaFinitaCfg){.src = args->known[at], .cap = POOL_BYTES}));
    }
    for (unsigned int at = 0u; (args->names != EMBED_NULL) && (at < args->names->count); at += 1u)
    {
        EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                   .one = args->names->text + args->names->at[at], .size = args->names->size[at]);
    }
    for (unsigned int at = 0u; at < adjacent.count; at += 1u)
    {
        VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(&(MessageCfg){.id = "version-catalog-check.change",
                                               .out = &title,
                                               .names = (const char *const[]){"open"},
                                               .values = (const char *const[]){args->open},
                                               .count = 1u});
        mmgr_line_put_n(&title, adjacent.adjacent[at], adjacent.adjacent_size[at]);
        mmgr_line_put(&title, args->close);
        EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = args->check->found, .finding = finding,
                   .title = &title, .lines = args->check->lines, .from = from, .to = to, .text = adjacent.adjacent[at],
                   .size = adjacent.adjacent_size[at]);
    }
}

// a finding of a key `field` a table of `of` does not know, its keys `known`
EMBED_INLINE void check_unknown_key(const VersionCatalogCheckCtx *args)
{
    CliVersionsCheck *check = args->check;
    const char *const *known = args->known;
    unsigned int count = args->count;
    const char *const key = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                       .versions = args->versions, .at = args->field->key_at);
    // the key without its backticks, which would end the mark around it
    char key_text[VERSION_CATALOG_KEY_TEXT];
    VerbaLinea key_line = {key_text, EMBED_SIZEOF(key_text), 0ULL};
    for (unsigned int at = 0u; at < args->field->key_size; at += 1u)
    {
        if (key[at] != '`')
        {
            mmgr_line_ch(&key_line, key[at]);
        }
    }
    (void)mmgr_line_finish(&key_line);
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
    command_line_message_put(&(MessageCfg){.id = "version-catalog-check.no-key",
                                           .out = &msg,
                                           .names = (const char *const[]){"of", "key"},
                                           .values = (const char *const[]){args->of, key_text},
                                           .count = 2u});
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        mmgr_line_put(&msg, (at > 0u) ? ", `" : "`");
        mmgr_line_put(&msg, known[at]);
        mmgr_line_ch(&msg, '`');
    }
    const unsigned int finding =
        EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                   .lines = check->lines, .from = args->field->from, .to = args->field->to,
                   .severity = CLI_BUILD_WARNING, .code = "catalog-key");
    EMBED_CALL(cli_version_catalog_size_internal.versions_adjacent, CliVersionCatalogSizeCtx,
               .versions = args->versions, .check = check, .finding = finding, .name = key,
               .size = args->field->key_size, .known = known, .count = count, .names = EMBED_NULL,
               .from = args->field->from, .to = args->field->to, .open = "", .close = "");
}

// the keys of a table no table of its type knows, each a finding
void cli_versions_keys(const CliVersionCatalogCheckCtx *args)
{
    for (unsigned int at = args->table->first; at != CLI_VERSIONS_NONE; at = args->versions->parsed.field[at].next)
    {
        const CliVersionsField *const field = &args->versions->parsed.field[at];
        int found = 0;
        for (unsigned int one = 0u; one < args->count; one += 1u)
        {
            found |= (cellul.len(&(CatenaFinitaCfg){.src = args->known[one], .cap = POOL_BYTES}) == field->key_size) &&
                     (memor.cmp(&(MemoriaCfg){.src = args->known[one],
                                              .other = EMBED_CALL(cli_version_catalog_internal.versions_text,
                                                                  CliVersionCatalogCtx, .versions = args->versions,
                                                                  .at = field->key_at),
                                              .bytes = field->key_size}) == 0);
        }
        if (!found)
        {
            EMBED_CALL(check_unknown_key, VersionCatalogCheckCtx, .versions = args->versions, .check = args->check,
                       .field = field, .known = args->known, .count = args->count, .of = args->of);
        }
    }
}

// a version: a snapshot noted, a table's keys known, any other value an error
void cli_versions_check_version(const CliVersionCatalogCheckEntryCtx *args)
{
    if (args->entry->shape == CLI_VERSIONS_TEXT)
    {
        const char *const text = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                            .versions = args->versions, .at = args->entry->text_at);
        if (EMBED_CALL(cli_builds_size_version.build_snapshot, CliBuildsSizeVersionCfg, .version = text,
                       .size = args->entry->text_size))
        {
            EMBED_CALL(cli_version_catalog_text_size_internal.versions_snapshot, CliVersionCatalogTextSizeCtx,
                       .versions = args->versions, .check = args->check, .from = args->entry->value_from,
                       .to = args->entry->value_to, .text = text, .size = args->entry->text_size);
        }
        return;
    }
    if (args->entry->shape == CLI_VERSIONS_TABLE)
    {
        EMBED_CALL(cli_version_catalog_check_internal.versions_keys, CliVersionCatalogCheckCtx,
                   .versions = args->versions, .check = args->check, .table = args->entry, .known = s_version_keys,
                   .count = 5u, .of = command_line_message("version-catalog-check.version-table"));
        return;
    }
    EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
               .versions = args->versions, .check = args->check, .field = args->entry, .code = "catalog-version",
               .message = "version-catalog-check.version-shape");
}

// the version a library's or a plugin's table names, by `version` or `version.ref`, of the thing at `coordinates`
void cli_versions_version(const CliVersionCatalogCheckTableCtx *args)
{
    for (unsigned int at = args->table->first; at != CLI_VERSIONS_NONE; at = args->versions->parsed.field[at].next)
    {
        const CliVersionsField *const field = &args->versions->parsed.field[at];
        const char *const key = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                           .versions = args->versions, .at = field->key_at);
        const CliVersionsField *named = EMBED_NULL;
        if ((cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "version.ref", .cap = POOL_BYTES})) &&
            (field->shape == CLI_VERSIONS_TEXT))
        {
            named = field;
        }
        else if ((cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "version", .cap = POOL_BYTES})) &&
                 (field->shape == CLI_VERSIONS_TABLE))
        {
            const unsigned int inner =
                EMBED_CALL(cli_version_catalog_first_internal.versions_get, CliVersionCatalogFirstCtx,
                           .versions = args->versions, .first = field->first, .key = "ref");
            named = ((inner != CLI_VERSIONS_NONE) && (args->versions->parsed.field[inner].shape == CLI_VERSIONS_TEXT))
                        ? &args->versions->parsed.field[inner]
                        : EMBED_NULL;
        }
        else if ((cellul.eq(&(CatenaFinitaCfg){.src = key, .other = "version", .cap = POOL_BYTES})) &&
                 (field->shape == CLI_VERSIONS_TEXT) &&
                 EMBED_CALL(cli_builds_size_version.build_snapshot, CliBuildsSizeVersionCfg,
                            .version = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                  .versions = args->versions, .at = field->text_at),
                            .size = field->text_size))
        {
            VerbaLinea full = {args->check->full, 2u * args->check->capacity, 0ULL};
            mmgr_line_put_n(&full, args->coordinates, args->coordinates_size);
            mmgr_line_ch(&full, ':');
            mmgr_line_put_n(&full,
                            EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                       .versions = args->versions, .at = field->text_at),
                            field->text_size);
            EMBED_CALL(cli_version_catalog_text_size_internal.versions_snapshot, CliVersionCatalogTextSizeCtx,
                       .versions = args->versions, .check = args->check, .from = field->value_from,
                       .to = field->value_to, .text = args->check->full, .size = full.at);
        }
        if (named == EMBED_NULL)
        {
            continue;
        }
        const char *const name = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                            .versions = args->versions, .at = named->text_at);
        char accessor[1u << 12u];
        VerbaLinea line = {accessor, EMBED_SIZEOF(accessor), 0ULL};
        if (EMBED_CALL(cli_version_catalog_size_out_internal.versions_contains, CliVersionCatalogSizeOutCtx,
                       .versions = args->versions, .names = &args->versions->known, .name = name,
                       .size = named->text_size, .out = &line))
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(&(MessageCfg){.id = "version-catalog-check.version-ref-unknown",
                                               .out = &msg,
                                               .names = (const char *const[]){"name"},
                                               .values = (const char *const[]){name},
                                               .sizes = (const unsigned long long[]){named->text_size},
                                               .count = 1u});
        const unsigned int finding =
            EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                       .lines = args->check->lines, .from = named->value_from, .to = named->value_to,
                       .severity = CLI_BUILD_ERROR, .code = "catalog-reference");
        EMBED_CALL(cli_version_catalog_size_internal.versions_adjacent, CliVersionCatalogSizeCtx,
                   .versions = args->versions, .check = args->check, .finding = finding, .name = accessor,
                   .size = line.at, .known = EMBED_NULL, .count = 0u, .names = &args->versions->known,
                   .from = named->value_from, .to = named->value_to, .open = "", .close = "");
    }
}
