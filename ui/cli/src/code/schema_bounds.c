// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_bounds.c: a number checked against `minimum`, `max`, `exclusiveMinimum`, `exclusiveMaximum` and
// `multipleOf`, with draft 4's boolean exclusive bounds read beside them. The call reports the last bound that it
// passes. Also a string checked against `minLength` and `maxLength`, counted in characters, and `pattern`
#include "../../../../includes/base/arith/arith.h"
#include "../../../../includes/text/messages/messages.h"
#include "schema_internal.h"

typedef struct
{
    VerbaLinea *msg;
    double number;
    const char *message;
    double bound;
    struct CliSchemaWork *work;
} SchemaBoundsCtx;

// a bound that the number passes: the message of the ID `message`, with the number in its place {number} and the
// bound in its place {bound}
EMBED_INLINE void bounds_msg_write(const SchemaBoundsCtx *args)
{
    char number[64];
    char bound[64];
    VerbaLinea number_line = {number, EMBED_SIZEOF(number), 0ULL};
    VerbaLinea bound_line = {bound, EMBED_SIZEOF(bound), 0ULL};
    EMBED_CALL(cli_schema_out_internal.number_show, CliSchemaOutCtx, .work = args->work, .value_f64 = args->number,
               .out = &number_line);
    EMBED_CALL(cli_schema_out_internal.number_show, CliSchemaOutCtx, .work = args->work, .value_f64 = args->bound,
               .out = &bound_line);
    (void)mmgr_line_finish(&number_line);
    (void)mmgr_line_finish(&bound_line);
    args->msg->at = 0ULL;
    command_line_message_put(&(MessageCfg){.id = args->message,
                                           .out = args->msg,
                                           .names = (const char *const[]){"number", "bound"},
                                           .values = (const char *const[]){number, bound},
                                           .count = 2u});
}

void cli_schema_number_check(const CliSchemaBaseMapCtx *args)
{
    const Json *const json = &args->check->store->json;
    const CliSchemaNode *const one = &args->check->read->node[args->node];
    const double number = one->number;
    const int draft4_min =
        EMBED_CALL(cli_schema_json_node_internal.schema_true, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "exclusiveMinimum"));
    const int draft4_max =
        EMBED_CALL(cli_schema_json_node_internal.schema_true, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "exclusiveMaximum"));
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    double bound = 0.0;
    if (EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "minimum"),
                   .value_f64s = &bound) &&
        ((number < bound) || (draft4_min && (number == bound))))
    {
        EMBED_CALL(bounds_msg_write, SchemaBoundsCtx, .work = args->work, .msg = &msg, .number = number,
                   .message = draft4_min ? "schema-bounds.below-minimum-exclusive" : "schema-bounds.below-minimum",
                   .bound = bound);
    }
    if (EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "max"),
                   .value_f64s = &bound) &&
        ((number > bound) || (draft4_max && (number == bound))))
    {
        EMBED_CALL(bounds_msg_write, SchemaBoundsCtx, .work = args->work, .msg = &msg, .number = number,
                   .message = draft4_max ? "schema-bounds.above-maximum-exclusive" : "schema-bounds.above-maximum",
                   .bound = bound);
    }
    if (EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "exclusiveMinimum"),
                   .value_f64s = &bound) &&
        (number <= bound))
    {
        EMBED_CALL(bounds_msg_write, SchemaBoundsCtx, .work = args->work, .msg = &msg, .number = number,
                   .message = "schema-bounds.not-above", .bound = bound);
    }
    if (EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "exclusiveMaximum"),
                   .value_f64s = &bound) &&
        (number >= bound))
    {
        EMBED_CALL(bounds_msg_write, SchemaBoundsCtx, .work = args->work, .msg = &msg, .number = number,
                   .message = "schema-bounds.not-below", .bound = bound);
    }
    if (EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "multipleOf"),
                   .value_f64s = &bound) &&
        (bound > 0.0))
    {
        const double ratio = number / bound;
        if (arith_abs(ratio - arith_round(ratio)) > 1e-9)
        {
            EMBED_CALL(bounds_msg_write, SchemaBoundsCtx, .work = args->work, .msg = &msg, .number = number,
                       .message = "schema-bounds.not-multiple", .bound = bound);
        }
    }
    if (msg.at > 0u)
    {
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = one->from, .to = one->to,
                         .severity = CLI_BUILD_WARNING, .code = "schema-range");
    }
}

void cli_schema_text_check(const CliSchemaBaseMapCtx *args)
{
    const Json *const json = &args->check->store->json;
    const CliSchemaNode *const one = &args->check->read->node[args->node];
    const char *const text = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                        .read = args->check->read, .at = one->text_at);
    const unsigned long long length =
        EMBED_CALL(text_size_byte.characters, TextSizeByteCfg, .text = text, .size = one->text_size);
    unsigned long long bound = 0ULL;
    if (EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "minLength"),
                   .value_u64s = &bound) &&
        (length < bound))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(&(MessageCfg){
            .id = "schema-bounds.string-long-shorter-than",
            .out = &msg,
            .number_names = (const char *const[]){"length", "bound"},
            .numbers = (const unsigned long long[]){(unsigned long long)(length), (unsigned long long)(bound)},
            .number_count = 2u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = one->from, .to = one->to,
                         .severity = CLI_BUILD_WARNING, .code = "schema-length");
    }
    if (EMBED_CALL(cli_schema_json_node_value_u_64s_internal.u64, CliSchemaJsonNodeValueU64sCtx, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->map, .name = "maxLength"),
                   .value_u64s = &bound) &&
        (length > bound))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        command_line_message_put(&(MessageCfg){
            .id = "schema-bounds.string-long-longer-than",
            .out = &msg,
            .number_names = (const char *const[]){"length", "bound"},
            .numbers = (const unsigned long long[]){(unsigned long long)(length), (unsigned long long)(bound)},
            .number_count = 2u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = one->from, .to = one->to,
                         .severity = CLI_BUILD_WARNING, .code = "schema-length");
    }
    unsigned long long size = 0ULL;
    const char *const pattern = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                           .json = json, .map = args->map, .name = "pattern", .size_pointer = &size);
    if ((pattern != EMBED_NULL) &&
        (EMBED_CALL(cli_schema_text_internal.matches, CliSchemaTextCtx, .work = args->work, .pattern = pattern,
                    .pattern_size = size, .text = text, .size = one->text_size) == 0))
    {
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        mmgr_line_put(&msg, command_line_message("schema-bounds.string-does-not-match"));
        mmgr_line_put_n(&msg, pattern, size);
        mmgr_line_ch(&msg, '`');
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = one->from, .to = one->to,
                         .severity = CLI_BUILD_WARNING, .code = "schema-pattern");
    }
}
