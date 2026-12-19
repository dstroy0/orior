// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// settings_parts.c: the parts of a settings file, each with where it is. That is its own settings and its system's, and
// on the reader's own settings.json its machine's. Also a type of file's settings, each set aside
#include "../../../../includes/machine/settings_internal.h"
#include "../../../../includes/messages/messages.h"

typedef struct
{
    Layers *layers;
    const char *file;
    const char *first;
    const char *second;
    const char *third;
    unsigned int parts;
    const MachineChain *chain;
    unsigned int file_u32;
    const char *part;
    unsigned int first_u32;
    unsigned int values;
    unsigned int rank;
    const char *key;
    unsigned int value;
    const Json *json;
    unsigned int object;
    const MachineSettingsPartsCtx *lists;
} SettingsPartsCtx;

// the members of the object `object` of `json`: how many
EMBED_INLINE unsigned int cli_members_counted(const SettingsPartsCtx *args)
{
    unsigned int count = 0u;
    for (unsigned int member = args->json->node[args->object].first; member != JSON_NONE;
         member = args->json->node[member].next)
    {
        count += 1u;
    }
    return count;
}

unsigned int settings_file_members(const MachineSettingsLayersCtx *args)
{
    const Json *const json = &args->chain->json;
    const unsigned int object = args->chain->values[args->file];
    unsigned int count =
        EMBED_CALL(cli_members_counted, SettingsPartsCtx, .lists = args->lists, .json = json, .object = object);
    const unsigned int set = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = object, .name = args->layers->system);
    const unsigned int machine = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = object, .name = "machine");
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = set,
                   .type = CFG_JSON_OBJECT))
    {
        count += EMBED_CALL(cli_members_counted, SettingsPartsCtx, .lists = args->lists, .json = json, .object = set);
    }
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = machine,
                   .type = CFG_JSON_OBJECT))
    {
        count +=
            EMBED_CALL(cli_members_counted, SettingsPartsCtx, .lists = args->lists, .json = json, .object = machine);
    }
    return count;
}

// a problem of a file put after the layers', its file first
EMBED_INLINE void cli_file_problem(const SettingsPartsCtx *args)
{
    Layers *layers = args->layers;
    // `first` is the catalog ID of the problem, with the file as `{file}`, `second` as `{key}` and `third` as `{part}`
    char problem[PATH_MAX_LEN * 2u];
    VerbaLinea line = {problem, sizeof(problem), 0ULL};
    command_line_message_put(&(MessageCfg){
        .id = args->first,
        .out = &line,
        .names = (const char *const[]){"file", "key", "part"},
        .values = (const char *const[]){args->file, args->second, (args->third != NULL) ? args->third : ""},
        .count = 3u});
    mmgr_line_finish(&line);
    EMBED_CALL(settings_layers_problem_internal.problem, SettingsLayersProblemCtx, .layers = layers,
               .problem = problem);
}

// a part of a file put after the parts, its values from `first`
EMBED_INLINE unsigned int cli_part_append(const SettingsPartsCtx *args)
{
    if (args->parts < args->lists->parts_capacity)
    {
        args->lists->parts[args->parts] = (Part){
            args->chain, args->file_u32, args->part, args->first_u32, args->values - args->first_u32, args->rank};
        return args->parts + 1u;
    }
    return args->parts;
}

// a value a part sets put after the values: the count after
EMBED_INLINE unsigned int cli_value_append(const SettingsPartsCtx *args)
{
    if (args->values < args->lists->values_capacity)
    {
        args->lists->values[args->values] = (PartValue){args->key, args->value};
        return args->values + 1u;
    }
    return args->values;
}

// the parts of one file put after the parts: its own settings, its system's, and on the reader's own settings.json its
// machine's. Also a type's settings put after the types
unsigned int settings_file_parts(const MachineSettingsLayersCtx *args)
{
    unsigned int parts = args->parts_u32;
    unsigned int *values = args->values_u32s;
    unsigned int *types = args->types_u32s;
    const Json *const json = &args->chain->json;
    const char *const name = args->chain->file[args->file];
    const unsigned int object = args->chain->values[args->file];
    const unsigned int first = *values;
    for (unsigned int member = json->node[object].first; member != JSON_NONE; member = json->node[member].next)
    {
        const char *const key = json->text + json->node[member].key;
        const char *type = NULL;
        unsigned long long length = 0ULL;
        if (EMBED_CALL(settings_key_internal.type_get, SettingsKeyCtx, .key = key, .type = &type,
                       .length_pointer = &length))
        {
            if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                           .type = CFG_JSON_OBJECT) &&
                (*types < args->lists->types_capacity))
            {
                args->lists->types[*types] = (TypeSet){args->chain, args->file, key, member};
                *types += 1u;
            }
            else if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = member,
                                 .type = CFG_JSON_OBJECT))
            {
                EMBED_CALL(cli_file_problem, SettingsPartsCtx, .lists = args->lists, .layers = args->layers,
                           .file = name, .first = "settings-parts.key-is-object", .second = key);
            }
        }
        else if (args->of_tree && EMBED_CALL(settings_key_internal.tree_scope, SettingsKeyCtx, .key = key))
        {
            EMBED_CALL(cli_file_problem, SettingsPartsCtx, .lists = args->lists, .layers = args->layers, .file = name,
                       .first = "settings-parts.user-setting-in-project", .second = key);
        }
        else if (!EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = key))
        {
            *values = EMBED_CALL(cli_value_append, SettingsPartsCtx, .lists = args->lists, .values = *values,
                                 .key = key, .value = member);
        }
    }
    unsigned int rank;
    if (args->of_tree)
    {
        rank = RANK_OVER;
    }
    else if (args->own)
    {
        rank = RANK_OWN;
    }
    else
    {
        rank = RANK_UNDER;
    }
    parts = EMBED_CALL(cli_part_append, SettingsPartsCtx, .lists = args->lists, .parts = parts, .chain = args->chain,
                       .file_u32 = args->file, .part = NULL, .first_u32 = first, .values = *values, .rank = rank);
    const unsigned int set = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                        .object = object, .name = args->layers->system);
    if (EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = set,
                   .type = CFG_JSON_OBJECT))
    {
        const unsigned int system_first = *values;
        for (unsigned int member = json->node[set].first; member != JSON_NONE; member = json->node[member].next)
        {
            const char *const key = json->text + json->node[member].key;
            if (EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = key))
            {
                EMBED_CALL(cli_file_problem, SettingsPartsCtx, .lists = args->lists, .layers = args->layers,
                           .file = name, .first = "settings-parts.file-key-in-part", .second = key,
                           .third = args->layers->system);
            }
            else if (args->of_tree && EMBED_CALL(settings_key_internal.tree_scope, SettingsKeyCtx, .key = key))
            {
                EMBED_CALL(cli_file_problem, SettingsPartsCtx, .lists = args->lists, .layers = args->layers,
                           .file = name, .first = "settings-parts.user-setting-in-project", .second = key);
            }
            else
            {
                *values = EMBED_CALL(cli_value_append, SettingsPartsCtx, .lists = args->lists, .values = *values,
                                     .key = key, .value = member);
            }
        }
        parts =
            EMBED_CALL(cli_part_append, SettingsPartsCtx, .lists = args->lists, .parts = parts, .chain = args->chain,
                       .file_u32 = args->file, .part = args->layers->system, .first_u32 = system_first,
                       .values = *values, .rank = (rank == RANK_UNDER) ? RANK_UNDER : RANK_OVER);
    }
    else if (set != JSON_NONE)
    {
        EMBED_CALL(cli_file_problem, SettingsPartsCtx, .lists = args->lists, .layers = args->layers, .file = name,
                   .first = "settings-parts.key-is-object", .second = args->layers->system);
    }
    const unsigned int machine = EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = json,
                                            .object = object, .name = "machine");
    if (args->own && EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json, .node = machine,
                                .type = CFG_JSON_OBJECT))
    {
        const unsigned int machine_first = *values;
        for (unsigned int member = json->node[machine].first; member != JSON_NONE; member = json->node[member].next)
        {
            const char *const key = json->text + json->node[member].key;
            if (!EMBED_CALL(settings_key.is_file_key, SettingsKeyCfg, .key = key))
            {
                *values = EMBED_CALL(cli_value_append, SettingsPartsCtx, .lists = args->lists, .values = *values,
                                     .key = key, .value = member);
            }
        }
        parts = EMBED_CALL(cli_part_append, SettingsPartsCtx, .lists = args->lists, .parts = parts,
                           .chain = args->chain, .file_u32 = args->file, .part = "machine", .first_u32 = machine_first,
                           .values = *values, .rank = RANK_OVER);
    }
    return parts;
}
