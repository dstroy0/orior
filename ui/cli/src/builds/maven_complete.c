// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// maven_complete.c: what completes the word before the cursor in a POM. After `${`, it is the properties that the POM,
// its parents and Maven set. After `</`, it is the element left open. After `<`, it is the elements that the open one
// may contain, each written with its closing tag where no `>` follows. In an element's text, it is the values that it
// takes, the local repository's groups, artifacts and versions among them. The call offers no more folders of the
// repository than CLI_MAVEN_FOLDERS
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "../../../../includes/base/sort/sort.h"
#include "maven_internal.h"

#include "../../../../includes/text/messages/messages.h"
#include "../../../../includes/text/text.h"

// the packagings of a POM
static const char *const s_packagings[8] = {"jar", "war", "ear", "pom", "maven-plugin", "ejb", "rar", "bundle"};

// the types of a dependency
static const char *const s_types[7] = {"jar", "war", "pom", "test-jar", "ejb-client", "zip", "maven-plugin"};

// the two values of an element that is on or off
static const char *const s_booleans[2] = {"true", "false"};

// the properties that the `<properties>` of a POM usually sets
static const char *const s_common_properties[6] = {"maven.compiler.release",
                                                   "maven.compiler.source",
                                                   "maven.compiler.target",
                                                   "project.build.sourceEncoding",
                                                   "project.reporting.outputEncoding",
                                                   "maven.compiler.encoding"};

// the properties of its project that a POM can name
static const char *const s_project_properties[11] = {"project.groupId",         "project.artifactId",
                                                     "project.version",         "project.name",
                                                     "project.basedir",         "project.baseUri",
                                                     "project.build.directory", "project.build.outputDirectory",
                                                     "project.build.finalName", "project.build.sourceDirectory",
                                                     "project.parent.version"};

// the max folders of the local repository offered, and the bytes their names take
#define CLI_MAVEN_FOLDERS 4096u
#define CLI_MAVEN_FOLDERS_TEXT (1u << 20u)

// the properties that Maven gives, which the call offers a POM
static const char *const s_maven_input[6] = {
    "basedir", "maven.build.timestamp", "env.", "settings.localRepository", "java.version", "user.home"};

// whether a character goes in an element's name, and in a word
static int complete_name_character(const EachLetterCfg *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(cli_maven_internal.xml_name_character, CliMavenCtx, .character = character);
}

typedef struct
{
    const char *path;
    const char *text;
    unsigned long long size;
    const char *token;
    unsigned long long token_size;
    Completions *items;
    unsigned long long end;
    int follows;
    const char *folder;
    const char *base;
    unsigned long long base_size;
    const char *repository;
    const char *group;
    char *out;
    unsigned long long tag_end;
    const char *name;
    CliXml *xml;
} MavenCompleteCtx;
// What one call of complete_properties works in, a cell of the temporary tier that the call takes and gives back
typedef struct
{
    CliMavenModel model;
} CliCompletePropertiesCell;

// complete_properties, working in `cell`
EMBED_INLINE void complete_properties_with(const MavenCompleteCtx *args, CliCompletePropertiesCell *cell)
{
    const char *path = args->path;
    const char *text = args->text;
    unsigned long long size = args->size;
    const char *token = args->token;
    unsigned long long token_size = args->token_size;
    Completions *items = args->items;
    EMBED_CALL(cli_maven_text_size_model_internal.model_get, CliMavenTextSizeModelCtx, .path = path, .text = text,
               .size = size, .model = &cell->model);
    for (unsigned int at = 0u; at < cell->model.properties; at += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = cell->model.text + cell->model.name_at[at],
                   .value_size = cell->model.name_size[at], .type = "constant",
                   .detail = cell->model.text + cell->model.value_at[at], .detail_size = cell->model.value_size[at]);
    }
    g_platform_guard->buf_release(cell->model.name_at, g_maven_model_owner);
    cell->model = (CliMavenModel){EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, 0u, 0u, EMBED_NULL, EMBED_NULL, 0u,
                                  0u,         0,          0,          EMBED_NULL, 0u, 0u};
    for (unsigned int at = 0u; at < 11u; at += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = s_project_properties[at],
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = s_project_properties[at], .cap = POOL_BYTES}),
                   .type = "constant", .detail = "Maven", .detail_size = 5u);
    }
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = s_maven_input[at],
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = s_maven_input[at], .cap = POOL_BYTES}),
                   .type = "constant", .detail = "Maven", .detail_size = 5u);
    }
}

// the properties a POM may name, put after `token`
EMBED_INLINE void complete_properties(const MavenCompleteCtx *args)
{
    CliCompletePropertiesCell *const cell =
        g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*cell), g_maven_model_owner);
    if (cell == EMBED_NULL)
    {
        return;
    }
    // the record starts zero, as the statics that it holds did
    memor.set(&(MemoriaCfg){.dst = cell, .val = 0, .bytes = EMBED_SIZEOF(*cell)});
    complete_properties_with(args, cell);
    g_platform_guard->buf_release(cell, g_maven_model_owner);
}

// the elements the element left open before `end` may contain, put after `token`, each written with its closing tag
// where no `>` follows the cursor
EMBED_INLINE void complete_elements(const MavenCompleteCtx *args)
{
    const char *text = args->text;
    const char *token = args->token;
    unsigned long long token_size = args->token_size;
    Completions *items = args->items;
    g_platform_guard->buf_release(args->xml->element, g_xml_owner);
    *args->xml = (CliXml){args->xml->text, 0ULL, EMBED_NULL, 0u,         0u, EMBED_NULL, EMBED_NULL, 0u, 0u,
                          EMBED_NULL,      0u,   0u,         EMBED_NULL, 0u};
    EMBED_CALL(cli_maven_xml_text_internal.xml_parse, CliMavenXmlTextCtx, .text = text, .size = args->end,
               .xml_out = args->xml);
    if (args->xml->opens == 0u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = "project", .value_size = 7u, .type = "keyword", .detail = "POM",
                   .detail_size = 3u);
        return;
    }
    const unsigned int open = args->xml->open[args->xml->opens - 1u];
    const CliXmlElement *const parent = &args->xml->element[open];
    const char *const name = text + parent->from;
    const unsigned long long name_size = parent->to - parent->from;
    const char *const *names = EMBED_NULL;
    unsigned int count = 0u;
    char detail_text[1u << 12u];
    VerbaLinea detail = {detail_text, EMBED_SIZEOF(detail_text), 0ULL};
    if (EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = args->xml, .element = open,
                   .name = "properties"))
    {
        names = s_common_properties;
        count = 6u;
        mmgr_line_put(&detail, "property");
    }
    else if (EMBED_CALL(cli_maven_xml_at_internal.xml_inside_free, CliMavenXmlAtCtx, .xml = args->xml, .at = open) ||
             EMBED_CALL(cli_maven_xml_name_internal.xml_by_name, CliMavenXmlNameCtx, .xml = args->xml, .element = open,
                        .name = "configuration"))
    {
        return;
    }
    else
    {
        names = EMBED_CALL(cli_maven_size_name_internal.schema, CliMavenSizeNameCtx, .name = name, .size = name_size,
                           .count_pointer = &count);
        mmgr_line_put(&detail, "in <");
        mmgr_line_put_n(&detail, name, name_size);
        mmgr_line_ch(&detail, '>');
    }
    const unsigned long long base = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg, .text = token,
                                               .at = token_size, .of = cli_build_word_character);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const unsigned int first = items->count;
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = names[at],
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = names[at], .cap = POOL_BYTES}), .type = "keyword",
                   .detail = detail_text, .detail_size = detail.at);
        if ((items->count == first) || args->follows)
        {
            continue;
        }
        const Completion *const item = &items->item[first];
        char insert_text[1u << 13u];
        VerbaLinea insert = {insert_text, EMBED_SIZEOF(insert_text), 0ULL};
        mmgr_line_put_n(&insert, items->text + item->insert_at, item->insert_size);
        mmgr_line_put(&insert, ">$0</");
        mmgr_line_put_n(&insert, token, base);
        mmgr_line_put_n(&insert, items->text + item->insert_at, item->insert_size);
        mmgr_line_ch(&insert, '>');
        const Completion pivot = *item;
        items->count = first;
        (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = items,
                         .label = items->text + pivot.label_at, .label_size = pivot.label_size, .type = pivot.type,
                         .detail = items->text + pivot.detail_at, .detail_size = pivot.detail_size,
                         .insert = insert_text, .insert_size = insert.at, .snippet = 1);
    }
}

// a folder of the local repository recorded by its name, which `at` points to in `text`
typedef struct
{
    const char *at[CLI_MAVEN_FOLDERS];
    unsigned int size[CLI_MAVEN_FOLDERS];
    unsigned int count;
    char text[CLI_MAVEN_FOLDERS_TEXT];
    unsigned int used;
    const char *base;
    unsigned long long base_size;
    const char *folder;
} CliMavenFolders;

// a folder of the repository recorded, its name after the base
static void complete_folder_visit(const EachNameIsFolderCfg *args)
{
    CliMavenFolders *const folders = args->context;
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES});
    if (!args->is_folder || (folders->count == CLI_MAVEN_FOLDERS) ||
        (folders->base_size + length + 1u > CLI_MAVEN_FOLDERS_TEXT - folders->used))
    {
        return;
    }
    char *const at = folders->text + folders->used;
    memor.cpy(&(MemoriaCfg){.dst = at, .src = folders->base, .bytes = (embed_word)folders->base_size});
    memor.cpy(&(MemoriaCfg){.dst = at + folders->base_size, .src = args->name, .bytes = length});
    at[folders->base_size + length] = '\0';
    folders->at[folders->count] = at;
    folders->size[folders->count] = (unsigned int)(folders->base_size + length);
    folders->count += 1u;
    folders->used += (unsigned int)(folders->base_size + length + 1u);
}

// two folders in the order of their names
static int complete_folder_order(const void *one, const void *other)
{
    return EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = *(const char *const *)one,
                      .other_pointer = *(const char *const *)other);
}

// the folders of `folder` in the local repository, each after `base`, put after `token`
EMBED_INLINE void complete_repository(const MavenCompleteCtx *args)
{
    const char *base = args->base;
    unsigned long long base_size = args->base_size;
    const char *token = args->token;
    unsigned long long token_size = args->token_size;
    Completions *items = args->items;
    // the folders, a cell of this call that starts zero
    CliMavenFolders *const folders = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*folders), g_maven_model_owner);
    if (folders == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = folders, .val = 0, .bytes = EMBED_SIZEOF(*folders)});
    folders->base = base;
    folders->base_size = base_size;
    (void)EMBED_CALL(query_folder_each_internal.folder_each, QueryFolderEachCtx, .folder = args->folder,
                     .each = complete_folder_visit, .context_bytess = folders);
    EMBED_CALL(sort_records, SortRecordsCfg, .base = folders->at, .count = folders->count,
               .size = EMBED_SIZEOF(folders->at[0]), .order = complete_folder_order);
    for (unsigned int at = 0u; at < folders->count; at += 1u)
    {
        const char *const value = folders->at[at];
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = value,
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = value, .cap = POOL_BYTES}), .type = "module",
                   .detail = command_line_message("maven-complete.local-repository"), .detail_size = 16u);
    }
    g_platform_guard->buf_release(folders, g_maven_model_owner);
}

// `size` bytes of a group joined to `repository` with its dots as slashes into `out`
EMBED_INLINE void complete_group_path(const MavenCompleteCtx *args)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    for (unsigned long long at = 0ULL; at < args->size; at += 1u)
    {
        mmgr_line_ch(&line, (args->group[at] == '.') ? '/' : args->group[at]);
    }
    (void)mmgr_line_finish(&line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = args->repository, .relative = path, .joined = args->out);
}

// the groups, artifacts or versions of the local repository an element `name` of the POM takes, put after `token`
EMBED_INLINE void complete_coordinates(const MavenCompleteCtx *args)
{
    const char *text = args->text;
    const char *name = args->name;
    char repository[PATH_MAX_LEN];
    if (!EMBED_CALL(cli_maven_out_internal.local_repository, CliMavenOutCtx, .out_capacity = repository))
    {
        return;
    }
    g_platform_guard->buf_release(args->xml->element, g_xml_owner);
    *args->xml = (CliXml){args->xml->text, 0ULL, EMBED_NULL, 0u,         0u, EMBED_NULL, EMBED_NULL, 0u, 0u,
                          EMBED_NULL,      0u,   0u,         EMBED_NULL, 0u};
    EMBED_CALL(cli_maven_xml_text_internal.xml_parse, CliMavenXmlTextCtx, .text = text, .size = args->tag_end,
               .xml_out = args->xml);
    const unsigned int open = (args->xml->opens > 0u) ? args->xml->open[args->xml->opens - 1u] : CLI_XML_NONE;
    char group_text[1u << 12u];
    char artifact_text[1u << 12u];
    VerbaLinea group = {group_text, EMBED_SIZEOF(group_text), 0ULL};
    VerbaLinea artifact = {artifact_text, EMBED_SIZEOF(artifact_text), 0ULL};
    const int has_group = EMBED_CALL(cli_maven_xml_out_internal.xml_text_get, CliMavenXmlOutCtx, .xml = args->xml,
                                     .of = open, .name = "groupId", .out = &group) &&
                          mmgr_line_ok(&group);
    const int has_artifact = EMBED_CALL(cli_maven_xml_out_internal.xml_text_get, CliMavenXmlOutCtx, .xml = args->xml,
                                        .of = open, .name = "artifactId", .out = &artifact) &&
                             mmgr_line_ok(&artifact);
    char folder[PATH_MAX_LEN];
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "groupId", .cap = POOL_BYTES}))
    {
        unsigned long long typed = args->token_size;
        typed = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->token, .at = typed,
                           .set = ".");
        EMBED_CALL(complete_group_path, MavenCompleteCtx, .repository = repository, .group = args->token, .size = typed,
                   .out = folder);
        EMBED_CALL(complete_repository, MavenCompleteCtx, .folder = folder, .base = args->token, .base_size = typed,
                   .token = args->token, .token_size = args->token_size, .items = args->items);
        return;
    }
    if (!has_group ||
        ((cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "version", .cap = POOL_BYTES})) && !has_artifact))
    {
        return;
    }
    EMBED_CALL(complete_group_path, MavenCompleteCtx, .repository = repository, .group = group_text, .size = group.at,
               .out = folder);
    if (cellul.eq(&(CatenaFinitaCfg){.src = name, .other = "version", .cap = POOL_BYTES}))
    {
        char version_folder[PATH_MAX_LEN];
        (void)mmgr_line_finish(&artifact);
        EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = artifact_text,
                   .joined = version_folder);
        EMBED_CALL(complete_repository, MavenCompleteCtx, .folder = version_folder, .base = "", .base_size = 0ULL,
                   .token = args->token, .token_size = args->token_size, .items = args->items);
        return;
    }
    EMBED_CALL(complete_repository, MavenCompleteCtx, .folder = folder, .base = "", .base_size = 0ULL,
               .token = args->token, .token_size = args->token_size, .items = args->items);
}

// the values an element of `size` bytes of `name` takes, put after `token`: 1, or 0 where it takes none of these
EMBED_INLINE int complete_values(const MavenCompleteCtx *args)
{
    const char *name = args->name;
    const char *token = args->token;
    unsigned long long token_size = args->token_size;
    Completions *items = args->items;
    static const char *const s_version[1] = {"4.0.0"};
    static const char *const s_update[4] = {"always", "daily", "never", "interval:"};
    static const char *const s_checksum[3] = {"fail", "warn", "ignore"};
    static const char *const s_layout[2] = {"default", "legacy"};
    static const char *const s_boolean_names[8] = {"optional", "activeByDefault", "filtering",       "inherited",
                                                   "enabled",  "uniqueVersion",   "excludeDefaults", "offline"};
    const char *const *list = EMBED_NULL;
    unsigned int count = 0u;
    static const struct
    {
        const char *name;
        const char *const *list;
        unsigned int count;
    } s_lists[8] = {{"scope", cli_maven_scopes, 6u},    {"phase", cli_maven_phases, 29u},
                    {"packaging", s_packagings, 8u},    {"type", s_types, 7u},
                    {"modelVersion", s_version, 1u},    {"updatePolicy", s_update, 4u},
                    {"checksumPolicy", s_checksum, 3u}, {"layout", s_layout, 2u}};
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_lists[at].name, .cap = POOL_BYTES}) == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = s_lists[at].name, .other = name, .bytes = (embed_word)args->size}) == 0))
        {
            list = s_lists[at].list;
            count = s_lists[at].count;
        }
        if ((cellul.len(&(CatenaFinitaCfg){.src = s_boolean_names[at], .cap = POOL_BYTES}) == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = s_boolean_names[at], .other = name, .bytes = (embed_word)args->size}) == 0))
        {
            list = s_booleans;
            count = 2u;
        }
    }
    if (list == EMBED_NULL)
    {
        return 0;
    }
    char detail_text[1u << 12u];
    VerbaLinea detail = {detail_text, EMBED_SIZEOF(detail_text), 0ULL};
    mmgr_line_ch(&detail, '<');
    mmgr_line_put_n(&detail, name, args->size);
    mmgr_line_ch(&detail, '>');
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = list[at],
                   .value_size = cellul.len(&(CatenaFinitaCfg){.src = list[at], .cap = POOL_BYTES}), .type = "value",
                   .detail = detail_text, .detail_size = detail.at);
    }
    return 1;
}

// cli_maven_complete, with its state in the cell `xml`
static void cli_maven_complete_with(const CliMavenTextSizeCtx *args, CliXml *xml)
{
    const unsigned long long token = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg,
                                                .text = args->text, .at = args->at_u64, .of = complete_name_character);
    unsigned long long line_start = token;
    line_start = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = args->text, .at = line_start,
                            .set = "\n");
    const char *const lead = args->text + line_start;
    const unsigned long long comment_prefix_size = token - line_start;
    const char *const typed = args->text + token;
    const unsigned long long typed_size = args->at_u64 - token;
    if (EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = lead, .size = comment_prefix_size, .suffix = "${"))
    {
        EMBED_CALL(complete_properties, MavenCompleteCtx, .path = args->path, .text = args->text, .size = args->size,
                   .token = typed, .token_size = typed_size, .items = args->items);
    }
    else if (EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = lead, .size = comment_prefix_size,
                        .suffix = "</"))
    {
        g_platform_guard->buf_release(xml->element, g_xml_owner);
        *xml = (CliXml){xml->text, 0ULL, EMBED_NULL, 0u, 0u, EMBED_NULL, EMBED_NULL,
                        0u,        0u,   EMBED_NULL, 0u, 0u, EMBED_NULL, 0u};
        EMBED_CALL(cli_maven_xml_text_internal.xml_parse, CliMavenXmlTextCtx, .text = args->text, .size = token - 2u,
                   .xml_out = xml);
        if (xml->opens > 0u)
        {
            const CliXmlElement *const open = &xml->element[xml->open[xml->opens - 1u]];
            char insert_text[1u << 12u];
            VerbaLinea insert = {insert_text, EMBED_SIZEOF(insert_text), 0ULL};
            mmgr_line_put_n(&insert, args->text + open->from, open->to - open->from);
            mmgr_line_ch(&insert, '>');
            (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = args->items,
                             .label = args->text + open->from, .label_size = open->to - open->from, .type = "keyword",
                             .detail = "close", .detail_size = 5u, .insert = insert_text, .insert_size = insert.at,
                             .snippet = 0);
        }
    }
    else if (EMBED_CALL(text_size_suffix.ends, TextSizeSuffixCfg, .text = lead, .size = comment_prefix_size,
                        .suffix = "<"))
    {
        EMBED_CALL(complete_elements, MavenCompleteCtx, .xml = xml, .text = args->text, .end = token - 1u,
                   .token = typed, .token_size = typed_size,
                   .follows = (args->at_u64 < args->size) && (args->text[args->at_u64] == '>'), .items = args->items);
    }
    else
    {
        unsigned long long tag = comment_prefix_size;
        tag = EMBED_CALL(text_at_size_classes.back_any, TextAtSizeClassesCfg, .text = lead, .at = tag, .set = "<");
        if ((tag > 0u) && (tag < comment_prefix_size) && (lead[tag] != '/') &&
            (memor.chr(&(MemoriaCfg){
                 .src = lead + tag, .val = '>', .bytes = (embed_word)(comment_prefix_size - tag)}) != EMBED_NULL))
        {
            unsigned long long name_end = tag;
            for (int lettered = 1; lettered && (name_end < comment_prefix_size);)
            {
                unsigned long long length = 0ULL;
                lettered =
                    EMBED_CALL(cli_maven_internal.xml_name_character, CliMavenCtx,
                               .character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = lead,
                                                       .size = comment_prefix_size, .at = name_end, .length = &length));
                name_end += lettered ? length : 0ULL;
            }
            char name_text[1u << 12u];
            const unsigned long long name_size = (name_end - tag < EMBED_SIZEOF(name_text)) ? name_end - tag : 0ULL;
            memor.cpy(&(MemoriaCfg){.dst = name_text, .src = lead + tag, .bytes = (embed_word)name_size});
            name_text[name_size] = '\0';
            if (!EMBED_CALL(complete_values, MavenCompleteCtx, .name = name_text, .size = name_size, .token = typed,
                            .token_size = typed_size, .items = args->items) &&
                ((cellul.eq(&(CatenaFinitaCfg){.src = name_text, .other = "groupId", .cap = POOL_BYTES})) ||
                 (cellul.eq(&(CatenaFinitaCfg){.src = name_text, .other = "artifactId", .cap = POOL_BYTES})) ||
                 (cellul.eq(&(CatenaFinitaCfg){.src = name_text, .other = "version", .cap = POOL_BYTES}))))
            {
                EMBED_CALL(complete_coordinates, MavenCompleteCtx, .xml = xml, .text = args->text,
                           .tag_end = line_start + tag - 1u, .name = name_text, .token = typed,
                           .token_size = typed_size, .items = args->items);
            }
        }
    }
    g_platform_guard->buf_release(xml->element, g_xml_owner);
    *xml = (CliXml){xml->text, 0ULL, EMBED_NULL, 0u, 0u, EMBED_NULL, EMBED_NULL,
                    0u,        0u,   EMBED_NULL, 0u, 0u, EMBED_NULL, 0u};
}

void cli_maven_complete(const CliMavenTextSizeCtx *args)
{
    CliXml *const xml = g_platform_guard->temporary_buf_alloc(EMBED_SIZEOF(*xml), g_xml_owner);
    if (xml == EMBED_NULL)
    {
        return;
    }
    // the cell starts zero, as the static did
    memor.set(&(MemoriaCfg){.dst = xml, .val = 0, .bytes = EMBED_SIZEOF(*xml)});
    cli_maven_complete_with(args, xml);
    // the call gives back the lists of its last parse, then the cell
    g_platform_guard->buf_release(xml->element, g_xml_owner);
    g_platform_guard->buf_release(xml, g_xml_owner);
}
