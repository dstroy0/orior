// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// validate_tool.c: the tool plugins, those that come with orior and the reader's, each read from its plugin.json as
// serde reads a Tool. The call passes over a plugin of type "tool" that is not one. Of two of one id, the later stays
#include "embed_types.h"
#include "plugins.h"
#include "validate_internal.h"

#include "../text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the max tool plugins looked over

int cli_validate_in_array(const CliValidateJsonCtx *args)
{
    for (unsigned int index = 0u;
         EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = args->json,
                    .array = args->array, .index = index) != CLI_JSON_NONE;
         index += 1u)
    {
        unsigned long long size = 0ULL;
        const char *const one =
            EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg, .json_read = args->json,
                       .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                          .json_read = args->json, .array = args->array, .index = index),
                       .length_pointer = &size);
        if ((one != NULL) && (size == args->length) &&
            (memor.cmp(&(MemoriaCfg){.src = one, .other = args->text, .bytes = args->length}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

int cli_validate_contains(const CliValidateTextLengthCtx *args)
{
    const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = args->part, .cap = CLI_POOL_BYTES});
    for (unsigned long long at = 0ULL; at + size <= args->length; at += 1ULL)
    {
        if (memor.cmp(&(MemoriaCfg){.src = args->text + at, .other = args->part, .bytes = size}) == 0)
        {
            return 1;
        }
    }
    return 0;
}

typedef struct
{
    const CliJson *json;
    unsigned int object;
    const char *name;
    int needed;
    const char **value;
    unsigned int *array_pointer;
    const unsigned long long *fallback;
    unsigned long long max;
    unsigned long long *value_u64s;
    unsigned int array;
    GuiTool *tool;
    unsigned int audit;
    unsigned int root;
    const char *language;
    CliValidateWorkState *work;
} ValidateToolCtx;
// the string member `name` of `object` into `value`: 1, or 0 where it is no string, or absent and `needed`; "" where
// it is absent and not needed
EMBED_INLINE int tool_string(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    const char **value = args->value;
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    *value = (member == CLI_JSON_NONE) ? ""
                                       : EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                                    .json_read = json, .node = member, .length_pointer = NULL);
    return (member == CLI_JSON_NONE) ? !args->needed : (*value != NULL);
}

// the array of strings `name` of `object` into `array`. 1, or 0 where it is no array of strings, or absent and
// `needed`. An absent array where `needed` is 0 gives CLI_JSON_NONE, an array with no items
EMBED_INLINE int tool_strings(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    unsigned int *array = args->array_pointer;
    *array = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json, .object = object,
                        .name = name);
    if (*array == CLI_JSON_NONE)
    {
        return !args->needed;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = *array,
                    .type = CFG_JSON_ARRAY))
    {
        return 0;
    }
    for (unsigned int index = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = json, .array = *array, .index = index) != CLI_JSON_NONE;
         index += 1u)
    {
        if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                        .node = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                           .json_read = json, .array = *array, .index = index),
                        .type = CFG_JSON_STRING))
        {
            return 0;
        }
    }
    return 1;
}

// the whole number `name` of `object`, no greater than `max`, into `value`. 1, or 0 where it is no unsigned integer as
// serde reads one, or where it is absent with no `fallback`. An absent number gives `*fallback`
EMBED_INLINE int tool_count(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    unsigned int object = args->object;
    const char *name = args->name;
    unsigned long long *value = args->value_u64s;
    const unsigned int member = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                           .object = object, .name = name);
    if (member == CLI_JSON_NONE)
    {
        *value = (args->fallback != NULL) ? *args->fallback : 0ULL;
        return args->fallback != NULL;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = member,
                    .type = CFG_JSON_NUMBER))
    {
        return 0;
    }
    const char *const text = json->text + json->node[member].text;
    const unsigned long long length = json->node[member].length;
    unsigned long long sum = 0ULL;
    for (unsigned long long at = 0ULL; at < length; at += 1ULL)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]})))
        {
            return 0;
        }
        const unsigned long long digit = (unsigned long long)(text[at] - '0');
        if (sum > (args->max - digit) / 10ULL)
        {
            return 0;
        }
        sum = (sum * 10ULL) + digit;
    }
    *value = sum;
    return length > 0ULL;
}

// the barriers of a tool read: 1, or 0 where one is not a Barrier
EMBED_INLINE int tool_barriers(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    unsigned int array = args->array;
    args->tool->barrier_count = 0u;
    for (unsigned int index = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = json, .array = array, .index = index) != CLI_JSON_NONE;
         index += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = array, .index = index);
        if ((args->tool->barrier_count == CLI_VALIDATE_BARRIERS) ||
            !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = one,
                        .type = CFG_JSON_OBJECT))
        {
            return 0;
        }
        CliBarrier *const barrier = &args->tool->barriers[args->tool->barrier_count];
        if (!EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "name",
                        .needed = 1, .value = &barrier->name) ||
            !EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "about",
                        .needed = 0, .value = &barrier->about) ||
            !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "types",
                        .needed = 0, .array_pointer = &barrier->types) ||
            !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = one,
                        .name = "phrases", .needed = 0, .array_pointer = &barrier->phrases) ||
            !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "not",
                        .needed = 0, .array_pointer = &barrier->unless) ||
            !EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "lift",
                        .needed = 1, .value = &barrier->lift) ||
            !EMBED_CALL(tool_count, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "default",
                        .fallback = NULL, .max = ~0ULL, .value_u64s = &barrier->start) ||
            !EMBED_CALL(tool_count, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "grow",
                        .fallback = NULL, .max = ~0ULL, .value_u64s = &barrier->grow) ||
            !EMBED_CALL(tool_count, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "ceiling",
                        .fallback = NULL, .max = ~0ULL, .value_u64s = &barrier->ceiling))
        {
            return 0;
        }
        args->tool->barrier_count += 1u;
    }
    return 1;
}

// the flags of a tool read: 1, or 0 where one is not a Flag
EMBED_INLINE int tool_flags(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    unsigned int array = args->array;
    args->tool->flag_count = 0u;
    for (unsigned int index = 0u; EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                             .json_read = json, .array = array, .index = index) != CLI_JSON_NONE;
         index += 1u)
    {
        const unsigned int one = EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg,
                                            .json_read = json, .array = array, .index = index);
        CliFlag *const flag = &args->tool->flags[args->tool->flag_count];
        unsigned long long severity = 0ULL;
        if ((args->tool->flag_count == CLI_VALIDATE_FLAGS) ||
            !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = one,
                        .type = CFG_JSON_OBJECT) ||
            !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = one, .name = "words",
                        .needed = 1, .array_pointer = &flag->words) ||
            !EMBED_CALL(tool_count, ValidateToolCtx, .work = args->work, .json = json, .object = one,
                        .name = "severity", .fallback = NULL, .max = 255ULL, .value_u64s = &severity) ||
            !EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = one,
                        .name = "message", .needed = 1, .value = &flag->phrases))
        {
            return 0;
        }
        flag->severity = (unsigned int)severity;
        args->tool->flag_count += 1u;
    }
    return 1;
}

// a tool's audit read, none where it is absent or null: 1, or 0 where it is not an Audit
EMBED_INLINE int tool_audit(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    args->tool->audited =
        (args->audit != CLI_JSON_NONE) && !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                      .json_read = json, .node = args->audit, .type = CFG_JSON_NULL);
    args->tool->declarations = CLI_JSON_NONE;
    args->tool->trusted = CLI_JSON_NONE;
    args->tool->gaps = CLI_JSON_NONE;
    args->tool->explains = CLI_JSON_NONE;
    args->tool->repeats = CLI_JSON_NONE;
    args->tool->print = "";
    if (!args->tool->audited)
    {
        return 1;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->audit,
                    .type = CFG_JSON_OBJECT) ||
        !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = args->audit,
                    .name = "declarations", .needed = 1, .array_pointer = &args->tool->declarations) ||
        !EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = args->audit,
                    .name = "print", .needed = 1, .value = &args->tool->print) ||
        !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = args->audit,
                    .name = "trusted", .needed = 1, .array_pointer = &args->tool->trusted) ||
        !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = args->audit,
                    .name = "gaps", .needed = 0, .array_pointer = &args->tool->gaps) ||
        !EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = args->audit,
                    .name = "repeats", .needed = 0, .array_pointer = &args->tool->repeats))
    {
        return 0;
    }
    args->tool->explains = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                      .object = args->audit, .name = "explains");
    if (args->tool->explains == CLI_JSON_NONE)
    {
        return 1;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                    .node = args->tool->explains, .type = CFG_JSON_OBJECT))
    {
        return 0;
    }
    for (unsigned int member = json->node[args->tool->explains].first; member != CLI_JSON_NONE;
         member = json->node[member].next)
    {
        if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = member,
                        .type = CFG_JSON_STRING))
        {
            return 0;
        }
    }
    // the call finds an explanation by its key, in the order of a BTreeMap
    EMBED_CALL(cli_json_tree_object_name.json_sort, CliJsonTreeObjectNameCfg, .json = (CliJson *)json,
               .object = args->tool->explains);
    return 1;
}

// the tool `root` declares read into `tool`: 1, or 0 where it is no tool plugin, or not a Tool as serde reads one
EMBED_INLINE int tool_read(const ValidateToolCtx *args)
{
    const CliJson *json = args->json;
    const char *type = NULL;
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->root,
                    .type = CFG_JSON_OBJECT) ||
        !EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = args->root,
                    .name = "type", .needed = 1, .value = &type) ||
        (!cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "tool", .cap = CLI_POOL_BYTES})))
    {
        return 0;
    }
    const unsigned int run = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                        .object = args->root, .name = "run");
    const unsigned int barriers = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                             .object = args->root, .name = "barriers");
    const unsigned int flags = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->root, .name = "flags");
    static const unsigned long long s_patience = 600ULL;
    return EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = args->root,
                      .name = "id", .needed = 1, .value = &args->tool->id) &&
           EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = args->root,
                      .name = "name", .needed = 1, .value = &args->tool->name) &&
           EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = args->root,
                      .name = "languages", .needed = 0, .array_pointer = &args->tool->languages) &&
           EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = args->root,
                      .name = "toolchain", .needed = 1, .value = &args->tool->toolchain) &&
           EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = run,
                      .type = CFG_JSON_OBJECT) &&
           EMBED_CALL(tool_string, ValidateToolCtx, .work = args->work, .json = json, .object = run, .name = "program",
                      .needed = 1, .value = &args->tool->program) &&
           EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = run, .name = "args",
                      .needed = 1, .array_pointer = &args->tool->args) &&
           EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = run, .name = "project",
                      .needed = 0, .array_pointer = &args->tool->project) &&
           EMBED_CALL(tool_strings, ValidateToolCtx, .work = args->work, .json = json, .object = run,
                      .name = "inProject", .needed = 0, .array_pointer = &args->tool->in_project) &&
           EMBED_CALL(tool_count, ValidateToolCtx, .work = args->work, .json = json, .object = run, .name = "patience",
                      .fallback = &s_patience, .max = ~0ULL, .value_u64s = &args->tool->patience) &&
           ((barriers == CLI_JSON_NONE) || EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                      .json_read = json, .node = barriers, .type = CFG_JSON_ARRAY)) &&
           EMBED_CALL(tool_barriers, ValidateToolCtx, .work = args->work, .json = json, .array = barriers,
                      .tool = args->tool) &&
           ((flags == CLI_JSON_NONE) || EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                   .json_read = json, .node = flags, .type = CFG_JSON_ARRAY)) &&
           EMBED_CALL(tool_flags, ValidateToolCtx, .work = args->work, .json = json, .array = flags,
                      .tool = args->tool) &&
           EMBED_CALL(tool_audit, ValidateToolCtx, .work = args->work, .json = json,
                      .audit = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json,
                                          .object = args->root, .name = "audit"),
                      .tool = args->tool);
}

// a plugin that the look reaches: the call records a tool by its id. On a second read, the call reads the tool at the
// place that it looks for into the capacity
static void tool_look(const CliEachPluginCfg *args)
{
    // Explicit cast reads the context as the work of the validation, whose look this is
    CliValidateWorkState *const work = (CliValidateWorkState *)args->context;
    CliToolLook *const look = &work->look;
    const unsigned int place = look->seen;
    look->seen += 1u;
    if (look->loading && (place != look->needle))
    {
        return;
    }
    // the plugin's tree in a cell of its own sized to its text, the one before given back, retained until the capacity
    // is
    CliJson *const json = &work->json;
    g_platform_guard->persistent_buf_release(json->node, mmgr_owner_of_buf(platform_pool_series(), json->node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = json, .node_json_node_pointer = NULL,
               .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    // the copy comes from the tree the plugins module keeps for the plugin, and the call does not read the text again
    const CliJson *const retained = args->plugin->json;
    const int readable = (retained != NULL) && (args->plugin->root != CLI_JSON_NONE) &&
                         EMBED_CALL(cli_json_tree_size.utf8_valid, CliJsonTreeSizeCfg, .bytes = args->plugin->text,
                                    .size = args->plugin->size);
    const unsigned int root = (readable && EMBED_CALL(cli_json_tree_nodes_max.json_reserve, CliJsonTreeNodesMaxCfg,
                                                      .json = json, .nodes_max = retained->nodes, .text_max = retained->used,
                                                      .what = "a tool's plugin", .owner = g_cli_plugins_owner))
                                  ? EMBED_CALL(cli_json_tree_node.json_copy_from, CliJsonTreeNodeCfg,
                                               .node = args->plugin->root, .to = json, .from = retained)
                                  : CLI_JSON_NONE;
    GuiTool *const tool = &work->tool;
    if ((root == CLI_JSON_NONE) ||
        !EMBED_CALL(tool_read, ValidateToolCtx, .work = work, .json = json, .root = root, .tool = tool))
    {
        return;
    }
    if (look->loading)
    {
        look->loaded = 1;
        return;
    }
    unsigned int at = 0u;
    while ((at < look->count) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = look->ids[at], .other = tool->id, .cap = CLI_POOL_BYTES})))
    {
        at += 1u;
    }
    if ((at == look->count) &&
        ((look->count == CLI_VALIDATE_TOOLS) ||
         (cellul.len(&(CatenaFinitaCfg){.src = tool->id, .cap = CLI_POOL_BYTES}) >= CLI_NAME_MAX_LEN)))
    {
        return;
    }
    if (at == look->count)
    {
        memor.cpy(&(MemoriaCfg){.dst = look->ids[at],
                                .src = tool->id,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = tool->id, .cap = CLI_POOL_BYTES}) + 1u});
        look->count += 1u;
    }
    look->positions[at] = place;
    look->checks[at] =
        (look->language != NULL) &&
        EMBED_CALL(cli_validate_json_internal.in_array, CliValidateJsonCtx, .work = work, .json = json,
                   .array = tool->languages, .text = look->language,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = look->language, .cap = CLI_POOL_BYTES}));
}

// every tool plugin looked over, each id's last recorded, in the look of the work of the call
EMBED_INLINE void tool_looked_over(const ValidateToolCtx *args)
{
    const char *language = args->language;
    args->work->look.language = language;
    args->work->look.count = 0u;
    args->work->look.seen = 0u;
    args->work->look.loading = 0;
    EMBED_CALL(cli_plugins_each_table.each, CliPluginsEachCfg, .each = tool_look, .context = args->work);
}

int cli_validate_tool_for(const CliValidateCfg *args)
{
    // the look copies each plugin into the capacity of the validation, and keeps it as a validation keeps it
    CliValidateWorkState *const work = cli_validate_work_taken();
    if (work == NULL)
    {
        return 0;
    }
    EMBED_CALL(tool_looked_over, ValidateToolCtx, .work = work, .language = args->language);
    const char *min = NULL;
    for (unsigned int at = 0u; at < work->look.count; at += 1u)
    {
        if (work->look.checks[at] &&
            ((min == NULL) || (EMBED_CALL(cli_text_size_one.order, CliTextSizeOneCfg, .one = work->look.ids[at],
                                          .other_pointer = min) < 0)))
        {
            min = work->look.ids[at];
        }
    }
    if (min != NULL)
    {
        memor.cpy(&(MemoriaCfg){.dst = args->id,
                                .src = min,
                                .bytes = cellul.len(&(CatenaFinitaCfg){.src = min, .cap = CLI_POOL_BYTES}) + 1u});
    }
    g_platform_guard->persistent_buf_release(work->json.node,
                                             mmgr_owner_of_buf(platform_pool_series(), work->json.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&work->json),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(work->manifest.node,
                                             mmgr_owner_of_buf(platform_pool_series(), work->manifest.node));
    EMBED_CALL(cli_json_tree_node_node.json_begin, CliJsonTreeNodeNodeCfg, .json = (&work->manifest),
               .node_json_node_pointer = NULL, .nodes_max = 0u, .text_out = NULL, .text_max = 0ULL);
    g_platform_guard->persistent_buf_release(work->output, g_cli_plugins_owner);
    g_platform_guard->persistent_buf_release(work, g_cli_plugins_owner);
    return min != NULL;
}

int cli_validate_tool_read(const CliValidateIdCtx *args)
{
    EMBED_CALL(tool_looked_over, ValidateToolCtx, .work = args->work, .language = NULL);
    unsigned int at = 0u;
    while ((at < args->work->look.count) &&
           (!cellul.eq(&(CatenaFinitaCfg){.src = args->work->look.ids[at], .other = args->id, .cap = CLI_POOL_BYTES})))
    {
        at += 1u;
    }
    args->work->look.loaded = 0;
    if (at < args->work->look.count)
    {
        args->work->look.seen = 0u;
        args->work->look.loading = 1;
        args->work->look.needle = args->work->look.positions[at];
        EMBED_CALL(cli_plugins_each_table.each, CliPluginsEachCfg, .each = tool_look, .context = args->work);
    }
    const int loaded = args->work->look.loaded;
    return loaded;
}
