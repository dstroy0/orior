// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_array.c: an array checked. That is how many items it contains, against `minItems` and `maxItems`, and each
// item once where `uniqueItems` requires. Each item goes against its place in `prefixItems`, or in draft 7's array
// `items`. Those past them go against `items` or `additionalItems`, where `false` allows none. Last, how many fit
// `contains`, against `minContains`, one where it gives none, and `maxContains`
#include "../../../../includes/messages/messages.h"
#include "schema_internal.h"

typedef struct
{
    CliSchemaCheck *check;
    unsigned long long from;
    const char *message;
    unsigned long long count;
    unsigned long long bound;
    const char *code;
    unsigned int node;
    unsigned int map;
    const char *base;
    unsigned int depth;
    struct CliSchemaWork *work;
} SchemaArrayCtx;

// a finding over the opening bracket of an array. Its text is the message of the ID `message`. The count of the array
// goes in its place {count}, and the bound in its place {bound}
EMBED_INLINE void array_finding_append(const SchemaArrayCtx *args)
{
    unsigned long long from = args->from;
    const char *code = args->code;
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    cli_message_put(&(CliMessageCfg){.id = args->message,
                                     .out = &msg,
                                     .number_names = (const char *const[]){"count", "bound"},
                                     .numbers = (const unsigned long long[]){args->count, args->bound},
                                     .number_count = 2u});
    (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                     .lines = args->check->lines, .from = from, .to = from + 1u, .severity = CLI_BUILD_WARNING,
                     .code = code);
}

// each item that is in the array above it, where the schema requires each once
EMBED_INLINE void array_unique(const SchemaArrayCtx *args)
{
    const CliSchemaRead *const read = args->check->read;
    for (unsigned int item = read->node[args->node].first; item != CLI_SCHEMA_NONE; item = read->node[item].next)
    {
        for (unsigned int earlier = read->node[args->node].first; earlier != item; earlier = read->node[earlier].next)
        {
            if (EMBED_CALL(cli_schema_read_one_internal.same_values, CliSchemaReadOneCtx, .work = args->work,
                           .read = read, .one = earlier, .other = item))
            {
                VerbaLinea msg =
                    EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
                mmgr_line_put(&msg, cli_message("schema-array.item-array-above-where"));
                (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                                 .message = &msg, .lines = args->check->lines, .from = read->node[item].from,
                                 .to = read->node[item].to, .severity = CLI_BUILD_WARNING, .code = "schema-unique");
                break;
            }
        }
    }
}

// each item checked against its place in the tuple, and those past it against the rest
EMBED_INLINE void array_items(const SchemaArrayCtx *args)
{
    CliSchemaCheck *check = args->check;
    unsigned int node = args->node;
    unsigned int map = args->map;
    const char *base = args->base;
    unsigned int depth = args->depth;
    const CliJson *const json = &check->store->json;
    const CliSchemaRead *const read = check->read;
    const unsigned int prefix = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                           .json = json, .map = map, .name = "prefixItems");
    const unsigned int items = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                          .json = json, .map = map, .name = "items");
    unsigned int tuple = CLI_JSON_NONE;
    if ((prefix != CLI_JSON_NONE) && EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                .json_read = json, .node = prefix, .type = CFG_JSON_ARRAY))
    {
        tuple = prefix;
    }
    else if ((prefix == CLI_JSON_NONE) && (items != CLI_JSON_NONE) &&
             EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = items,
                        .type = CFG_JSON_ARRAY))
    {
        tuple = items;
    }
    unsigned int rest = items;
    if (prefix == CLI_JSON_NONE)
    {
        rest = (tuple != CLI_JSON_NONE) ? EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                     .json = json, .map = map, .name = "additionalItems")
                                        : items;
    }
    unsigned int place = (tuple != CLI_JSON_NONE) ? json->node[tuple].first : CLI_JSON_NONE;
    const CliSchemaKey none = {0, 0ULL, 0ULL};
    for (unsigned int item = read->node[node].first; item != CLI_SCHEMA_NONE; item = read->node[item].next)
    {
        if (place != CLI_JSON_NONE)
        {
            EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = check,
                       .node = item, .schema = place, .base = base, .key_schema_key = none, .depth = depth + 1u);
            place = json->node[place].next;
            continue;
        }
        if (rest == CLI_JSON_NONE)
        {
            continue;
        }
        if (EMBED_CALL(cli_schema_json_node_internal.schema_false, CliSchemaJsonNodeCtx, .work = args->work,
                       .json = json, .node = rest))
        {
            VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
            cli_message_put(
                &(CliMessageCfg){.id = "schema-array.schema-allows-items-here",
                                 .out = &msg,
                                 .number_names = (const char *const[]){"u"},
                                 .numbers = (const unsigned long long[]){(
                                     unsigned long long)((tuple != CLI_JSON_NONE) ? json->node[tuple].count : 0u)},
                                 .number_count = 1u});
            (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                             .lines = check->lines, .from = read->node[item].from, .to = read->node[item].to,
                             .severity = CLI_BUILD_WARNING, .code = "schema-items");
            continue;
        }
        EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = check, .node = item,
                   .schema = rest, .base = base, .key_schema_key = none, .depth = depth + 1u);
    }
}

void cli_schema_array_check(const CliSchemaBaseMapCtx *args)
{
    const CliJson *const json = &args->check->store->json;
    const CliSchemaRead *const read = args->check->read;
    const unsigned long long from = read->node[args->node].from;
    const unsigned long long count = read->node[args->node].count;
    unsigned long long bound = 0ULL;
    if (EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "minItems"),
                   .value_u64s = &bound) &&
        (count < bound))
    {
        EMBED_CALL(array_finding_append, SchemaArrayCtx, .work = args->work, .check = args->check, .from = from,
                   .message = "schema-array.too-few-items", .count = count, .bound = bound, .code = "schema-items");
    }
    if (EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "maxItems"),
                   .value_u64s = &bound) &&
        (count > bound))
    {
        EMBED_CALL(array_finding_append, SchemaArrayCtx, .work = args->work, .check = args->check, .from = from,
                   .message = "schema-array.too-many-items", .count = count, .bound = bound, .code = "schema-items");
    }
    if (EMBED_CALL(cli_schema_json_node_internal.schema_true, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "uniqueItems")))
    {
        EMBED_CALL(array_unique, SchemaArrayCtx, .work = args->work, .check = args->check, .node = args->node);
    }
    EMBED_CALL(array_items, SchemaArrayCtx, .work = args->work, .check = args->check, .node = args->node,
               .map = args->map, .base = args->base, .depth = args->depth);
    const unsigned int contains = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                             .json = json, .map = args->map, .name = "contains");
    if (contains == CLI_JSON_NONE)
    {
        return;
    }
    unsigned long long matched = 0ULL;
    for (unsigned int item = read->node[args->node].first; item != CLI_SCHEMA_NONE; item = read->node[item].next)
    {
        matched += EMBED_CALL(cli_schema_base_internal.fits, CliSchemaBaseCtx, .work = args->work, .check = args->check,
                              .node = item, .schema = contains, .base = args->base, .depth = args->depth)
                       ? 1u
                       : 0u;
    }
    unsigned long long min = 1ULL;
    (void)EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                     .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                        .json = json, .map = args->map, .name = "minContains"),
                     .value_u64s = &min);
    if (matched < min)
    {
        EMBED_CALL(array_finding_append, SchemaArrayCtx, .work = args->work, .check = args->check, .from = from,
                   .message = "schema-array.too-few-contains", .count = matched, .bound = min,
                   .code = "schema-contains");
    }
    if (EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "maxContains"),
                   .value_u64s = &bound) &&
        (matched > bound))
    {
        EMBED_CALL(array_finding_append, SchemaArrayCtx, .work = args->work, .check = args->check, .from = from,
                   .message = "schema-array.too-many-contains", .count = matched, .bound = bound,
                   .code = "schema-contains");
    }
}
