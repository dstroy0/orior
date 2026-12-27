// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// version_catalog_entries.c: the check of the sections and entries of a version catalog. It finds the faults that
// stopped the read, and a section that it has no place for, with the sections near its name. Also each alias's form and
// accessor. Then each library, plugin and bundle in its form, against the versions and libraries that the catalog
// contains. A catalog belongs to the build above its `gradle` folder
#include "../../../../includes/program/command_line/command_line_base_calls.h"
#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "builds_internal.h"
#include "embed_types.h"
#include "version_catalog_internal.h"

// the sections that a catalog contains, and the keys of a library's and a plugin's tables. Also the first words of a
// library's alias that name the catalog's other sections
static const char *const s_sections[5] = {"versions", "libraries", "bundles", "plugins", "metadata"};
static const char *const s_library_keys[5] = {"module", "group", "name", "version", "version.ref"};
static const char *const s_plugin_keys[3] = {"id", "version", "version.ref"};
static const char *const s_reserved[6] = {"bundles", "versions", "plugins", "extensions", "class", "convention"};

typedef struct
{
    const char *text;
    unsigned long long size;
    unsigned int count;
    CliVersionsCheck *check;
    const CliVersionsField *field;
    const char *code;
    const char *message;
    const CliVersionsField *table;
    const char *key;
    int *present;
    const CliVersionsField *entry;
    const char *section;
    unsigned int first;
    const CliVersionsSection *section_versions_section_pointer;
    CliVersionsRead *versions;
} VersionCatalogEntriesCtx;
// whether `size` bytes of `text` split at `:` are `count` parts, none of them blank
EMBED_INLINE int entries_parts(const VersionCatalogEntriesCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int parts = 0u;
    unsigned long long start = 0ULL;
    for (unsigned long long at = 0ULL; at <= size; at += 1u)
    {
        if ((at < size) && (text[at] != ':'))
        {
            continue;
        }
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(text_size_from_u_64s.trim, TextSizeFromU64sCfg, .text = text + start, .size = at - start,
                   .from_u64s = &from, .to_u64s = &to);
        if (to == from)
        {
            return 0;
        }
        parts += 1u;
        start = at + 1u;
    }
    return parts == args->count;
}

// an error over the span inside the quotes of a string: the message `message`, with the string as `{name}`
EMBED_INLINE void entries_text_error(const VersionCatalogEntriesCtx *args)
{
    const char *code = args->code;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    command_line_message_put(&(MessageCfg){
        .id = args->message,
        .out = &msg,
        .names = (const char *const[]){"name"},
        .values = (const char *const[]){EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                   .versions = args->versions, .at = args->field->text_at)},
        .sizes = (const unsigned long long[]){args->field->text_size},
        .count = 1u});
    (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                     .lines = args->check->lines, .from = args->field->value_from, .to = args->field->value_to,
                     .severity = CLI_BUILD_ERROR, .code = code);
}

// the string a table's field keyed `key` contains, EMBED_NULL where it contains none or the field is none
EMBED_INLINE const CliVersionsField *entries_text_get(const VersionCatalogEntriesCtx *args)
{
    const char *key = args->key;
    int *present = args->present;
    const unsigned int at = EMBED_CALL(cli_version_catalog_first_internal.versions_get, CliVersionCatalogFirstCtx,
                                       .versions = args->versions, .first = args->table->first, .key = key);
    *present = (at != CLI_VERSIONS_NONE);
    return (*present && (args->versions->parsed.field[at].shape == CLI_VERSIONS_TEXT))
               ? &args->versions->parsed.field[at]
               : EMBED_NULL;
}

// a library: a string of `group:name:version`, or a table naming its module and its version
EMBED_INLINE void entries_library(const VersionCatalogEntriesCtx *args)
{
    CliVersionsCheck *check = args->check;
    if (args->entry->shape == CLI_VERSIONS_TEXT)
    {
        const char *const text = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                            .versions = args->versions, .at = args->entry->text_at);
        unsigned long long last = args->entry->text_size;
        last = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = text, .at = last, .set = ":");
        if (!EMBED_CALL(entries_parts, VersionCatalogEntriesCtx, .versions = args->versions, .text = text,
                        .size = args->entry->text_size, .count = 3u))
        {
            EMBED_CALL(entries_text_error, VersionCatalogEntriesCtx, .versions = args->versions, .check = check,
                       .field = args->entry, .code = "catalog-library",
                       .message = "version-catalog-entries.library-invalid");
        }
        else if (EMBED_CALL(cli_builds_size_version.build_snapshot, CliBuildsSizeVersionCfg, .version = text + last,
                            .size = args->entry->text_size - last))
        {
            EMBED_CALL(cli_version_catalog_text_size_internal.versions_snapshot, CliVersionCatalogTextSizeCtx,
                       .versions = args->versions, .check = check, .from = args->entry->value_from,
                       .to = args->entry->value_to, .text = text, .size = args->entry->text_size);
        }
        return;
    }
    if (args->entry->shape != CLI_VERSIONS_TABLE)
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-library",
                   .message = "version-catalog-entries.library-shape");
        return;
    }
    EMBED_CALL(cli_version_catalog_check_internal.versions_keys, CliVersionCatalogCheckCtx, .versions = args->versions,
               .check = check, .table = args->entry, .known = s_library_keys, .count = 5u,
               .of = command_line_message("version-catalog-entries.library-table"));
    int module_present = 0;
    int group_present = 0;
    int name_present = 0;
    const CliVersionsField *const module =
        EMBED_CALL(entries_text_get, VersionCatalogEntriesCtx, .versions = args->versions, .table = args->entry,
                   .key = "module", .present = &module_present);
    const CliVersionsField *const group =
        EMBED_CALL(entries_text_get, VersionCatalogEntriesCtx, .versions = args->versions, .table = args->entry,
                   .key = "group", .present = &group_present);
    const CliVersionsField *const name =
        EMBED_CALL(entries_text_get, VersionCatalogEntriesCtx, .versions = args->versions, .table = args->entry,
                   .key = "name", .present = &name_present);
    VerbaLinea coordinates = {check->coordinates, check->capacity, 0ULL};
    if (module != EMBED_NULL)
    {
        if (!EMBED_CALL(entries_parts, VersionCatalogEntriesCtx, .versions = args->versions,
                        .text = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                           .versions = args->versions, .at = module->text_at),
                        .size = module->text_size, .count = 2u))
        {
            EMBED_CALL(entries_text_error, VersionCatalogEntriesCtx, .versions = args->versions, .check = check,
                       .field = module, .code = "catalog-library", .message = "version-catalog-entries.module-invalid");
        }
        mmgr_line_put_n(&coordinates,
                        EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                   .versions = args->versions, .at = module->text_at),
                        module->text_size);
    }
    else if (!module_present && (group != EMBED_NULL) && (name != EMBED_NULL))
    {
        mmgr_line_put_n(&coordinates,
                        EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                   .versions = args->versions, .at = group->text_at),
                        group->text_size);
        mmgr_line_ch(&coordinates, ':');
        mmgr_line_put_n(&coordinates,
                        EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                   .versions = args->versions, .at = name->text_at),
                        name->text_size);
    }
    else
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-library",
                   .message = "version-catalog-entries.library-coordinates");
    }
    EMBED_CALL(cli_version_catalog_check_table_internal.versions_version, CliVersionCatalogCheckTableCtx,
               .versions = args->versions, .check = check, .table = args->entry, .coordinates = check->coordinates,
               .coordinates_size = coordinates.at);
}

// a plugin: a string of `id:version`, or a table naming its id and its version
EMBED_INLINE void entries_plugin(const VersionCatalogEntriesCtx *args)
{
    CliVersionsCheck *check = args->check;
    if (args->entry->shape == CLI_VERSIONS_TEXT)
    {
        if (!EMBED_CALL(entries_parts, VersionCatalogEntriesCtx, .versions = args->versions,
                        .text = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                           .versions = args->versions, .at = args->entry->text_at),
                        .size = args->entry->text_size, .count = 2u))
        {
            EMBED_CALL(entries_text_error, VersionCatalogEntriesCtx, .versions = args->versions, .check = check,
                       .field = args->entry, .code = "catalog-plugin",
                       .message = "version-catalog-entries.plugin-invalid");
        }
        return;
    }
    if (args->entry->shape != CLI_VERSIONS_TABLE)
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-plugin",
                   .message = "version-catalog-entries.plugin-shape");
        return;
    }
    EMBED_CALL(cli_version_catalog_check_internal.versions_keys, CliVersionCatalogCheckCtx, .versions = args->versions,
               .check = check, .table = args->entry, .known = s_plugin_keys, .count = 3u,
               .of = command_line_message("version-catalog-entries.plugin-table"));
    int present = 0;
    const CliVersionsField *const id =
        EMBED_CALL(entries_text_get, VersionCatalogEntriesCtx, .versions = args->versions, .table = args->entry,
                   .key = "id", .present = &present);
    if (id == EMBED_NULL)
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-plugin",
                   .message = "version-catalog-entries.plugin-id");
        return;
    }
    EMBED_CALL(cli_version_catalog_check_table_internal.versions_version, CliVersionCatalogCheckTableCtx,
               .versions = args->versions, .check = check, .table = args->entry,
               .coordinates = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                         .versions = args->versions, .at = id->text_at),
               .coordinates_size = id->text_size);
}

// a bundle: a list of the libraries' aliases, each one the catalog's
EMBED_INLINE void entries_bundle(const VersionCatalogEntriesCtx *args)
{
    CliVersionsCheck *check = args->check;
    if (args->entry->shape != CLI_VERSIONS_LIST)
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-bundle",
                   .message = "version-catalog-entries.bundle-shape");
        return;
    }
    for (unsigned int at = 0u; at < args->entry->count; at += 1u)
    {
        const CliVersionsItem *const member = &args->versions->parsed.item[args->entry->first + at];
        const char *const text = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                            .versions = args->versions, .at = member->text_at);
        char accessor[1u << 12u];
        VerbaLinea line = {accessor, EMBED_SIZEOF(accessor), 0ULL};
        if (EMBED_CALL(cli_version_catalog_size_out_internal.versions_contains, CliVersionCatalogSizeOutCtx,
                       .versions = args->versions, .names = &args->versions->libraries, .name = text,
                       .size = member->text_size, .out = &line))
        {
            continue;
        }
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
        mmgr_line_put(&msg, command_line_message("version-catalog-entries.catalog-s-libraries-no"));
        mmgr_line_put_n(&msg, text, member->text_size);
        mmgr_line_ch(&msg, '`');
        const unsigned int finding =
            EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                       .lines = check->lines, .from = member->from, .to = member->to, .severity = CLI_BUILD_ERROR,
                       .code = "catalog-reference");
        EMBED_CALL(cli_version_catalog_size_internal.versions_adjacent, CliVersionCatalogSizeCtx,
                   .versions = args->versions, .check = check, .finding = finding, .name = accessor, .size = line.at,
                   .known = EMBED_NULL, .count = 0u, .names = &args->versions->libraries, .from = member->from,
                   .to = member->to, .open = "", .close = "");
    }
}

// an entry's alias checked against its form and the aliases above it in its section, `seen` of them from `first`
EMBED_INLINE void entries_alias(const VersionCatalogEntriesCtx *args)
{
    CliVersionsCheck *check = args->check;
    const char *const alias = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                         .versions = args->versions, .at = args->entry->key_at);
    char named[1u << 12u];
    VerbaLinea line = {named, EMBED_SIZEOF(named), 0ULL};
    EMBED_CALL(cli_version_catalog_size_out_alias_internal.versions_accessor, CliVersionCatalogSizeOutAliasCtx,
               .versions = args->versions, .alias = alias, .size = args->entry->key_size, .out = &line);
    unsigned int above = args->first;
    int going = 1;
    while (going && (above != CLI_VERSIONS_NONE))
    {
        const CliVersionsField *const other = &args->versions->parsed.field[above];
        if (other == args->entry)
        {
            going = 0;
            continue;
        }
        char other_named[1u << 12u];
        VerbaLinea other_line = {other_named, EMBED_SIZEOF(other_named), 0ULL};
        EMBED_CALL(cli_version_catalog_size_out_alias_internal.versions_accessor, CliVersionCatalogSizeOutAliasCtx,
                   .versions = args->versions,
                   .alias = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                       .versions = args->versions, .at = other->key_at),
                   .size = other->key_size, .out = &other_line);
        if ((other_line.at == line.at) &&
            (memor.cmp(&(MemoriaCfg){.src = other_named, .other = named, .bytes = line.at}) == 0))
        {
            VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
            command_line_message_put(
                &(MessageCfg){.id = "version-catalog-entries.accessor-alias-above",
                              .out = &msg,
                              .names = (const char *const[]){"alias", "named"},
                              .values = (const char *const[]){alias, named},
                              .sizes = (const unsigned long long[]){(unsigned long long)(args->entry->key_size),
                                                                    (unsigned long long)(line.at)},
                              .count = 2u});
            (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                             .lines = check->lines, .from = args->entry->from, .to = args->entry->to,
                             .severity = CLI_BUILD_ERROR, .code = "catalog-alias");
            going = 0;
            continue;
        }
        above = args->versions->parsed.field[above].next;
    }
    // Explicit cast reads the byte as its code point
    int shaped =
        (args->entry->key_size > 1u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_LOWER, .byte = (embed_u8)alias[0]});
    for (unsigned int at = 0u; shaped && (at < args->entry->key_size); at += 1u)
    {
        const char one = alias[at];
        // Explicit cast reads the byte as its code point
        shaped = ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)one}) ||
                 (ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)one})) || (one == '_') ||
                 (one == '.') || (one == '-');
    }
    if (!shaped)
    {
        EMBED_CALL(cli_version_catalog_field_internal.versions_entry_error, CliVersionCatalogFieldCtx,
                   .versions = args->versions, .check = check, .field = args->entry, .code = "catalog-alias",
                   .message = "version-catalog-entries.alias-invalid");
    }
    const char *const dot = memor.chr(&(MemoriaCfg){.src = named, .val = '.', .bytes = line.at});
    const unsigned long long head = (dot != EMBED_NULL) ? (unsigned long long)(dot - named) : line.at;
    for (unsigned int at = 0u;
         (cellul.eq(&(CatenaFinitaCfg){.src = args->section, .other = "libraries", .cap = POOL_BYTES})) && (at < 6u);
         at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_reserved[at], .cap = POOL_BYTES}) == head) &&
            (memor.cmp(&(MemoriaCfg){.src = s_reserved[at], .other = named, .bytes = (embed_word)head}) == 0))
        {
            VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
            mmgr_line_put(&msg, command_line_message("version-catalog-entries.library-s-alias-cannot"));
            mmgr_line_put_n(&msg, named, head);
            mmgr_line_put(&msg, command_line_message("version-catalog-entries.name-section-catalog-s"));
            (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                             .lines = check->lines, .from = args->entry->from, .to = args->entry->to,
                             .severity = CLI_BUILD_ERROR, .code = "catalog-alias");
        }
    }
}

// a section no catalog contains, with the sections near its name
EMBED_INLINE void entries_unknown_section(const VersionCatalogEntriesCtx *args)
{
    CliVersionsCheck *check = args->check;
    const char *const name =
        EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx, .versions = args->versions,
                   .at = args->section_versions_section_pointer->name_at);
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
    command_line_message_put(&(MessageCfg){
        .id = "version-catalog-entries.catalog-no-section-sections",
        .out = &msg,
        .names = (const char *const[]){"name"},
        .values = (const char *const[]){name},
        .sizes = (const unsigned long long[]){(unsigned long long)(args->section_versions_section_pointer->name_size)},
        .count = 1u});
    const unsigned int finding = EMBED_CALL(
        cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
        .lines = check->lines, .from = args->section_versions_section_pointer->from,
        .to = args->section_versions_section_pointer->to, .severity = CLI_BUILD_WARNING, .code = "catalog-section");
    EMBED_CALL(cli_version_catalog_size_internal.versions_adjacent, CliVersionCatalogSizeCtx,
               .versions = args->versions, .check = check, .finding = finding, .name = name,
               .size = args->section_versions_section_pointer->name_size, .known = s_sections, .count = 5u,
               .names = EMBED_NULL, .from = args->section_versions_section_pointer->from,
               .to = args->section_versions_section_pointer->to, .open = "[", .close = "]");
}

// What one call of cli_versions_check works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliVersionsCheck check;
} CliVersionsCheckCell;

// cli_versions_check, working in `cell`
static void cli_versions_check_with(const CliVersionCatalogTextCtx *args, CliVersionsCheckCell *cell)
{
    const char *root = args->root;
    const CliBuildLines *lines = args->lines;
    CliBuildFindings *found = args->found;
    if (!cli_version_catalog_text_internal.versions_parse(args))
    {
        cli_versions_free(args->versions);
        return;
    }
    cell->check.lines = lines;
    cell->check.found = found;
    char folder[PATH_MAX_LEN];
    char above[PATH_MAX_LEN];
    if (!EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = args->path, .out = above) ||
        !EMBED_CALL(path_out_type_internal.path_parent, PathOutTypeCtx, .path = above, .out = folder))
    {
        VerbaLinea copy = {folder, EMBED_SIZEOF(folder), 0ULL};
        mmgr_line_put(&copy, root);
        (void)mmgr_line_finish(&copy);
    }
    EMBED_CALL(cli_builds_root.build_inside, CliBuildsRootCfg, .root = root, .folder = folder,
               .out_capacity = cell->check.folder);
    char build[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = cell->check.folder, .joined = build);
    EMBED_CALL(cli_builds_internal.gradle_program, CliBuildsCtx, .folder = build, .out = cell->check.program);
    for (unsigned int at = 0u; at < args->versions->parsed.errors; at += 1u)
    {
        const CliVersionsError *const error = &args->versions->parsed.error[at];
        const VerbaLinea msg = {(char *)EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                                   .versions = args->versions, .at = error->message_at),
                                error->message_size + 1u, error->message_size};
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = found, .message = &msg,
                         .lines = lines, .from = error->from, .to = error->to, .severity = CLI_BUILD_ERROR,
                         .code = "catalog-syntax");
    }
    // a dependency's coordinates are a module, or a group and a name, of the catalog's texts. With its version, they
    // are twice that. The call checks the entries only where it gets these cells and the accessors
    cell->check.capacity = args->versions->parsed.used + 2ULL;
    cell->check.coordinates = g_platform_guard->temporary_buf_alloc(3ULL * cell->check.capacity, g_versions_owner);
    cell->check.full =
        (cell->check.coordinates != EMBED_NULL) ? cell->check.coordinates + cell->check.capacity : EMBED_NULL;
    const int met =
        (cell->check.coordinates != EMBED_NULL) &&
        EMBED_CALL(cli_version_catalog_name_internal.versions_names_get, CliVersionCatalogNameCtx,
                   .versions = args->versions, .name = "versions", .names_out = &args->versions->known) &&
        EMBED_CALL(cli_version_catalog_name_internal.versions_names_get, CliVersionCatalogNameCtx,
                   .versions = args->versions, .name = "libraries", .names_out = &args->versions->libraries);
    for (unsigned int at = 0u; met && (at < args->versions->parsed.sections); at += 1u)
    {
        const CliVersionsSection *const section = &args->versions->parsed.section[at];
        const char *const name = EMBED_CALL(cli_version_catalog_internal.versions_text, CliVersionCatalogCtx,
                                            .versions = args->versions, .at = section->name_at);
        unsigned int type = 5u;
        for (unsigned int one = 0u; one < 5u; one += 1u)
        {
            type =
                (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_sections[one], .cap = POOL_BYTES})) ? one : type;
        }
        if (type == 5u)
        {
            EMBED_CALL(entries_unknown_section, VersionCatalogEntriesCtx, .versions = args->versions,
                       .check = &cell->check, .section_versions_section_pointer = section);
            continue;
        }
        for (unsigned int entry = section->first; (type < 4u) && (entry != CLI_VERSIONS_NONE);
             entry = args->versions->parsed.field[entry].next)
        {
            const CliVersionsField *const field = &args->versions->parsed.field[entry];
            EMBED_CALL(entries_alias, VersionCatalogEntriesCtx, .versions = args->versions, .check = &cell->check,
                       .entry = field, .section = name, .first = section->first);
            if (type == 0u)
            {
                EMBED_CALL(cli_version_catalog_check_entry_internal.versions_check_version,
                           CliVersionCatalogCheckEntryCtx, .versions = args->versions, .check = &cell->check,
                           .entry = field);
            }
            else if (type == 1u)
            {
                EMBED_CALL(entries_library, VersionCatalogEntriesCtx, .versions = args->versions, .check = &cell->check,
                           .entry = field);
            }
            else if (type == 2u)
            {
                EMBED_CALL(entries_bundle, VersionCatalogEntriesCtx, .versions = args->versions, .check = &cell->check,
                           .entry = field);
            }
            else
            {
                EMBED_CALL(entries_plugin, VersionCatalogEntriesCtx, .versions = args->versions, .check = &cell->check,
                           .entry = field);
            }
        }
    }
    g_platform_guard->buf_release(cell->check.coordinates, g_versions_owner);
    cell->check.coordinates = EMBED_NULL;
    cell->check.full = EMBED_NULL;
    cli_versions_free(args->versions);
}

// cli_versions_check, its context names the call's catalog
static void cli_versions_check_read(const CliVersionCatalogTextCtx *args)
{
    CliVersionsCheckCell *const cell = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_versions_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    cli_versions_check_with(args, cell);
    g_platform_guard->buf_release(cell, g_versions_owner);
}

void cli_versions_check(const CliVersionCatalogTextCtx *args)
{
    CliVersionsRead *const versions = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*versions), g_versions_owner);
    if (versions == EMBED_NULL)
    {
        return;
    }
    // the catalog of this call starts zero
    memor.set(&(MemoriaCfg){.dst = versions, .val = 0, .bytes = EMBED_SIZEOF(*versions)});
    CliVersionCatalogTextCtx named = *args;
    named.versions = versions;
    cli_versions_check_read(&named);
    g_platform_guard->buf_release(versions, g_versions_owner);
}
