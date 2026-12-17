// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_check.c: a value checked against a schema. The check reads these keywords:
//
// - `true` allows the value, and `false` allows none.
// - `$id` sets the base that its references come from, and the check follows `$ref`.
// - `deprecated` puts a note on the key.
// - `type`, `enum` and `const` apply too, and the value's own bounds apply by its type.
// - `allOf` needs each choice, `anyOf` one, and `oneOf` exactly one. Where none fits, the check gives the findings of
//   the nearest choice.
// - `not`, and `if` with `then` or `else`.
//
// A trial's findings are those that are no note. The check goes CLI_SCHEMA_DEEPEST deep at max. It keeps the bases that
// it reads from on a stack of pieces. It takes a piece as it goes deeper, and gives it back as it ends. A base that the
// cells refuse reads as the one before.
#include "../../../../includes/pool/pool.h"
#include "../../../../includes/messages/messages.h"
#include "../../../../includes/text/text.h"
#include "schema_internal.h"

// A mark on the stack: the newest piece and its bytes used, the stack cut back to it as a level of the check ends
typedef struct
{
    SchemaBasesPiece *piece;
    unsigned int used;
} SchemaBasesMark;

// the bytes a piece of the stack holds at least. The newest piece is `bases` of the work, NULL where a check holds
// none
#define CLI_SCHEMA_BASES_PIECE 4096u

typedef struct
{
    const CliSchemaCheck *check_read;
    unsigned int node;
    CliSchemaKey key;
    unsigned long long *from;
    unsigned long long *to;
    CliBuildFindings *found;
    unsigned int count;
    unsigned int fixes;
    CliSchemaCheck *check;
    unsigned int choices;
    const char *base;
    unsigned int depth;
    int exactly;
    unsigned int map;
    const CliJson *json;
    unsigned int finding;
    unsigned int size;
    SchemaBasesMark mark;
    struct CliSchemaWork *work;
} SchemaCheckCtx;

// `size` bytes taken on the stack, a new piece taken where the newest lacks them: where they start, NULL where the
// cells refuse the piece
EMBED_INLINE char *bases_alloc(const SchemaCheckCtx *args)
{
    if ((args->work->bases == NULL) || (args->work->bases->capacity - args->work->bases->used < args->size))
    {
        const unsigned int capacity = (args->size > CLI_SCHEMA_BASES_PIECE) ? args->size : CLI_SCHEMA_BASES_PIECE;
        SchemaBasesPiece *const piece = g_platform_guard->temporary_buf_alloc(
            sizeof(SchemaBasesPiece) + (unsigned long long)capacity, g_cli_schema_owner);
        if (piece == NULL)
        {
            return NULL;
        }
        *piece = (SchemaBasesPiece){args->work->bases, capacity, 0u};
        args->work->bases = piece;
    }
    char *const at = (char *)(void *)(args->work->bases + 1) + args->work->bases->used;
    args->work->bases->used += args->size;
    return at;
}

// the stack as it stands, to cut it back to
EMBED_INLINE SchemaBasesMark bases_mark(const CliSchemaWork *work)
{
    return (SchemaBasesMark){work->bases, (work->bases != NULL) ? work->bases->used : 0u};
}

// the stack cut back to `mark`, the pieces taken past it given back
EMBED_INLINE void bases_release(const SchemaCheckCtx *args)
{
    while (args->work->bases != args->mark.piece)
    {
        SchemaBasesPiece *const before = args->work->bases->before;
        g_platform_guard->buf_release(args->work->bases, g_cli_schema_owner);
        args->work->bases = before;
    }
    if (args->work->bases != NULL)
    {
        args->work->bases->used = args->mark.used;
    }
}

void cli_schema_bases_free(CliSchemaWork *work)
{
    EMBED_CALL(bases_release, SchemaCheckCtx, .work = work, .mark = (SchemaBasesMark){NULL, 0u});
}

// the span a finding about a value is on: its key's where it has one, its own where it has none
EMBED_INLINE void check_span(const SchemaCheckCtx *args)
{
    unsigned long long *from = args->from;
    unsigned long long *to = args->to;
    *from = args->key.has_key ? args->key.from : args->check_read->read->node[args->node].from;
    *to = args->key.has_key ? args->key.to : args->check_read->read->node[args->node].to;
}

// the findings from `count` and the fixes from `fixes` that are notes taken out, the rest retained in their order
EMBED_INLINE void check_notes_drop(const SchemaCheckCtx *args)
{
    unsigned int count = args->count;
    unsigned int fixes = args->fixes;
    unsigned int remaining = count;
    for (unsigned int at = count; at < args->found->count; at += 1u)
    {
        args->work->texts.check_notes_drop_moved[at] = CLI_BUILD_NONE;
        if (args->found->finding[at].severity != CLI_BUILD_NOTE)
        {
            args->found->finding[remaining] = args->found->finding[at];
            args->work->texts.check_notes_drop_moved[at] = remaining;
            remaining += 1u;
        }
    }
    unsigned int fix_count = fixes;
    for (unsigned int at = fixes; at < args->found->fixes; at += 1u)
    {
        const unsigned int finding = args->found->fix[at].finding;
        const unsigned int moved = (finding >= count) ? args->work->texts.check_notes_drop_moved[finding] : finding;
        if (moved != CLI_BUILD_NONE)
        {
            args->found->fix[fix_count] = args->found->fix[at];
            args->found->fix[fix_count].finding = moved;
            fix_count += 1u;
        }
    }
    args->found->count = remaining;
    args->found->fixes = fix_count;
}

unsigned int cli_schema_trial(const CliSchemaBaseNodeCtx *args)
{
    CliBuildFindings *const found = args->check->found;
    const unsigned int count = found->count;
    const unsigned int fixes = found->fixes;
    const unsigned int used = found->used;
    const CliSchemaKey none = {0, 0ULL, 0ULL};
    EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = args->check,
               .node = args->node, .schema = args->schema, .base = args->base, .key_schema_key = none,
               .depth = args->depth + 1u);
    unsigned int tried = 0u;
    for (unsigned int at = count; at < found->count; at += 1u)
    {
        tried += (found->finding[at].severity != CLI_BUILD_NOTE) ? 1u : 0u;
    }
    if (args->record)
    {
        EMBED_CALL(check_notes_drop, SchemaCheckCtx, .work = args->work, .found = found, .count = count,
                   .fixes = fixes);
        return tried;
    }
    found->count = count;
    found->fixes = fixes;
    found->used = used;
    return tried;
}

int cli_schema_fits(const CliSchemaBaseCtx *args)
{
    return EMBED_CALL(cli_schema_base_node_internal.trial, CliSchemaBaseNodeCtx, .work = args->work,
                      .check = args->check, .node = args->node, .schema = args->schema, .base = args->base,
                      .depth = args->depth, .record = 0) == 0u;
}

// `anyOf` and `oneOf`: the value fits one of the choices, or exactly one. Where it fits none, the check gives the
// findings of the choice that it comes nearest
EMBED_INLINE void check_choose(const SchemaCheckCtx *args)
{
    CliSchemaCheck *check = args->check;
    unsigned int node = args->node;
    const char *base = args->base;
    unsigned int depth = args->depth;
    const CliJson *const json = &check->store->json;
    unsigned int fitting = 0u;
    unsigned int nearest = CLI_JSON_NONE;
    unsigned int min = 0u;
    for (unsigned int choice = json->node[args->choices].first; choice != CLI_JSON_NONE;
         choice = json->node[choice].next)
    {
        const unsigned int tried =
            EMBED_CALL(cli_schema_base_node_internal.trial, CliSchemaBaseNodeCtx, .work = args->work, .check = check,
                       .node = node, .schema = choice, .base = base, .depth = depth, .record = 0);
        fitting += (tried == 0u) ? 1u : 0u;
        if ((nearest == CLI_JSON_NONE) || (tried < min))
        {
            nearest = choice;
            min = tried;
        }
    }
    if ((fitting == 0u) && (nearest != CLI_JSON_NONE))
    {
        (void)EMBED_CALL(cli_schema_base_node_internal.trial, CliSchemaBaseNodeCtx, .work = args->work, .check = check,
                         .node = node, .schema = nearest, .base = base, .depth = depth, .record = 1);
    }
    else if (args->exactly && (fitting > 1u))
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(check_span, SchemaCheckCtx, .work = args->work, .check_read = check, .node = node, .key = args->key,
                   .from = &from, .to = &to);
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = check->found);
        cli_message_put(&(CliMessageCfg){.id = "schema-check.value-fits-shapes-schema",
                                         .out = &msg,
                                         .number_names = (const char *const[]){"fitting"},
                                         .numbers = (const unsigned long long[]){(unsigned long long)(fitting)},
                                         .number_count = 1u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = check->found, .message = &msg,
                         .lines = check->lines, .from = from, .to = to, .severity = CLI_BUILD_WARNING,
                         .code = "schema-one-of");
    }
}

// the value checked against the schema's `type`. 1 where it fits, 0 where the check made a finding
EMBED_INLINE int check_type(const SchemaCheckCtx *args)
{
    unsigned int node = args->node;
    unsigned int map = args->map;
    const CliJson *const json = &args->check->store->json;
    const unsigned int types = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                          .json = json, .map = map, .name = "type");
    if (types == CLI_JSON_NONE)
    {
        return 1;
    }
    const char *const type = EMBED_CALL(cli_schema_internal.type, CliSchemaCtx, .work = args->work,
                                        .node_schema_node_pointer = &args->check->read->node[node]);
    const unsigned int single = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                           .node = types, .type = CFG_JSON_STRING)
                                    ? types
                                    : CLI_JSON_NONE;
    const unsigned int first = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                          .node = types, .type = CFG_JSON_ARRAY)
                                   ? json->node[types].first
                                   : single;
    int any = 0;
    int fits = 0;
    for (unsigned int one = first; one != CLI_JSON_NONE;
         one = (single != CLI_JSON_NONE) ? CLI_JSON_NONE : json->node[one].next)
    {
        unsigned long long size = 0ULL;
        const char *const allowed = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                               .json_read = json, .node = one, .length_pointer = &size);
        if (allowed == NULL)
        {
            continue;
        }
        any = 1;
        fits |= ((cellul.len(&(CatenaFinitaCfg){.src = type, .cap = CLI_POOL_BYTES}) == size) &&
                 (memor.cmp(&(MemoriaCfg){.src = allowed, .other = type, .bytes = (embed_word)size}) == 0)) ||
                ((size == 6u) && (memor.cmp(&(MemoriaCfg){.src = allowed, .other = "number", .bytes = 6u}) == 0) &&
                 (cellul.eq(&(CatenaFinitaCfg){.src = type, .other = "integer", .cap = CLI_POOL_BYTES})));
    }
    if (!any || fits)
    {
        return 1;
    }
    const CliSchemaNode *const value = &args->check->read->node[node];
    char found_text[CLI_SCHEMA_NAME_TEXT];
    char expected_text[CLI_SCHEMA_NAME_TEXT];
    VerbaLinea found_line = {found_text, sizeof(found_text), 0ULL};
    VerbaLinea expected = {expected_text, sizeof(expected_text), 0ULL};
    EMBED_CALL(cli_schema_size_out_internal.type_write, CliSchemaSizeOutCtx, .work = args->work, .type = type,
               .size = cellul.len(&(CatenaFinitaCfg){.src = type, .cap = CLI_POOL_BYTES}), .out = &found_line);
    int first_listing = 1;
    for (unsigned int one = first; one != CLI_JSON_NONE;
         one = (single != CLI_JSON_NONE) ? CLI_JSON_NONE : json->node[one].next)
    {
        unsigned long long size = 0ULL;
        const char *const allowed = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                               .json_read = json, .node = one, .length_pointer = &size);
        if (allowed != NULL)
        {
            mmgr_line_put(&expected, first_listing ? "" : cli_message("list.or"));
            EMBED_CALL(cli_schema_size_out_internal.type_write, CliSchemaSizeOutCtx, .work = args->work,
                       .type = allowed, .size = size, .out = &expected);
            first_listing = 0;
        }
    }
    (void)mmgr_line_finish(&found_line);
    (void)mmgr_line_finish(&expected);
    VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
    cli_message_put(&(CliMessageCfg){.id = "schema-check.type-incorrect",
                                     .out = &msg,
                                     .names = (const char *const[]){"type", "expected"},
                                     .values = (const char *const[]){found_text, expected_text},
                                     .count = 2u});
    (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found, .message = &msg,
                     .lines = args->check->lines, .from = value->from, .to = value->to, .severity = CLI_BUILD_WARNING,
                     .code = "schema-type");
    return 0;
}

// a fix on `finding` for each string among the schema's `enum` values `choices` near the text value at `node`
EMBED_INLINE void check_values_adjacent(const SchemaCheckCtx *args)
{
    const CliJson *const json = args->json;
    const CliSchemaNode *const value = &args->check->read->node[args->node];
    CliBuildAdjacent adjacent;
    EMBED_CALL(cli_builds_size.build_adjacent_begin, CliBuildsSizeCfg, .adjacent = &adjacent,
               .name = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                  .read = args->check->read, .at = value->text_at),
               .size = value->text_size);
    for (unsigned int one = json->node[args->choices].first; one != CLI_JSON_NONE; one = json->node[one].next)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(cli_json_tree_node_length.json_string, CliJsonTreeNodeLengthCfg,
                                            .json_read = json, .node = one, .length_pointer = &size);
        if (text != NULL)
        {
            EMBED_CALL(cli_builds_size_adjacent.build_adjacent_offer, CliBuildsSizeAdjacentCfg, .adjacent = &adjacent,
                       .one = text, .size = size);
        }
    }
    for (unsigned int at = 0u; at < adjacent.count; at += 1u)
    {
        VerbaLinea title = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        cli_message_put(&(CliMessageCfg){.id = "schema-check.change-to-value",
                                         .out = &title,
                                         .names = (const char *const[]){"value"},
                                         .values = (const char *const[]){adjacent.adjacent[at]},
                                         .sizes = (const unsigned long long[]){adjacent.adjacent_size[at]},
                                         .count = 1u});
        VerbaLinea quoted = {args->work->texts.check_values_adjacent_quoted,
                             sizeof(args->work->texts.check_values_adjacent_quoted), 0ULL};
        EMBED_CALL(cli_json_tree_text_length.json_quote, CliJsonTreeTextLengthCfg, .out = &quoted,
                   .text = adjacent.adjacent[at], .length = adjacent.adjacent_size[at]);
        EMBED_CALL(cli_builds_text.build_edit_fix, CliBuildsTextCfg, .found = args->check->found,
                   .finding = args->finding, .title = &title, .lines = args->check->lines, .from = value->from,
                   .to = value->to, .text = args->work->texts.check_values_adjacent_quoted, .size = quoted.at);
    }
}

// the value checked against the schema's `enum` and `const`
EMBED_INLINE void check_values(const SchemaCheckCtx *args)
{
    unsigned int node = args->node;
    unsigned int map = args->map;
    const CliJson *const json = &args->check->store->json;
    const CliSchemaNode *const value = &args->check->read->node[node];
    const unsigned int choices = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                            .json = json, .map = map, .name = "enum");
    if ((choices != CLI_JSON_NONE) && EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg,
                                                 .json_read = json, .node = choices, .type = CFG_JSON_ARRAY))
    {
        int any = 0;
        for (unsigned int one = json->node[choices].first; !any && (one != CLI_JSON_NONE); one = json->node[one].next)
        {
            any = EMBED_CALL(cli_schema_read_json_internal.same, CliSchemaReadJsonCtx, .work = args->work,
                             .read = args->check->read, .node = node, .json = json, .value = one);
        }
        if (!any)
        {
            char value_text[CLI_SCHEMA_NAME_TEXT];
            VerbaLinea value_line = {value_text, sizeof(value_text), 0ULL};
            EMBED_CALL(cli_schema_read_node_internal.displayed_value, CliSchemaReadNodeCtx, .work = args->work,
                       .read = args->check->read, .node = node, .out = &value_line);
            (void)mmgr_line_finish(&value_line);
            VerbaLinea msg =
                EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
            cli_message_put(&(CliMessageCfg){.id = "schema-check.value-not-accepted",
                                             .out = &msg,
                                             .names = (const char *const[]){"value"},
                                             .values = (const char *const[]){value_text},
                                             .count = 1u});
            unsigned int displayed = 0u;
            for (unsigned int one = json->node[choices].first; (one != CLI_JSON_NONE) && (displayed < 12u);
                 one = json->node[one].next)
            {
                mmgr_line_put(&msg, (displayed > 0u) ? ", " : "");
                EMBED_CALL(cli_schema_json_value_internal.show, CliSchemaJsonValueCtx, .work = args->work, .json = json,
                           .value = one, .out = &msg);
                displayed += 1u;
            }
            const unsigned int finding =
                EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                           .message = &msg, .lines = args->check->lines, .from = value->from, .to = value->to,
                           .severity = CLI_BUILD_WARNING, .code = "schema-enum");
            if (value->type == CLI_SCHEMA_TEXT)
            {
                EMBED_CALL(check_values_adjacent, SchemaCheckCtx, .work = args->work, .check = args->check,
                           .node = node, .json = json, .choices = choices, .finding = finding);
            }
        }
    }
    const unsigned int required = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                             .json = json, .map = map, .name = "const");
    if ((required != CLI_JSON_NONE) &&
        !EMBED_CALL(cli_schema_read_json_internal.same, CliSchemaReadJsonCtx, .work = args->work,
                    .read = args->check->read, .node = node, .json = json, .value = required))
    {
        char value_text[CLI_SCHEMA_NAME_TEXT];
        VerbaLinea value_line = {value_text, sizeof(value_text), 0ULL};
        EMBED_CALL(cli_schema_json_value_internal.show, CliSchemaJsonValueCtx, .work = args->work, .json = json,
                   .value = required, .out = &value_line);
        (void)mmgr_line_finish(&value_line);
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        cli_message_put(&(CliMessageCfg){.id = "schema-check.value-must-be",
                                         .out = &msg,
                                         .names = (const char *const[]){"value"},
                                         .values = (const char *const[]){value_text},
                                         .count = 1u});
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = value->from, .to = value->to,
                         .severity = CLI_BUILD_WARNING, .code = "schema-const");
    }
}

// the base a schema's `$id` sets, stored on the stack of bases: it, or `base` where it sets none
EMBED_INLINE const char *check_base(const SchemaCheckCtx *args)
{
    const CliJson *json = args->json;
    unsigned int map = args->map;
    unsigned long long size = 0ULL;
    const char *const id = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                      .json = json, .map = map, .name = "$id", .size_pointer = &size);
    unsigned long long found = 0ULL;
    if ((id == NULL) || !EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = id, .length_value = size,
                                    .required = "://", .size = 3u, .at_pointer = &found))
    {
        return args->base;
    }
    size = EMBED_CALL(cli_text_at_size_classes.back_end, CliTextAtSizeClassesCfg, .text = id, .at = size, .set = "#");
    // a base is at most a path long, which an unsigned int counts
    char *const base_at = (size < CLI_PATH_MAX_LEN) ? EMBED_CALL(bases_alloc, SchemaCheckCtx, .work = args->work,
                                                                 .size = (unsigned int)size + 1u)
                                                    : NULL;
    if (base_at == NULL)
    {
        return args->base;
    }
    memor.cpy(&(MemoriaCfg){.dst = base_at, .src = id, .bytes = (embed_word)size});
    base_at[size] = '\0';
    return base_at;
}

void cli_schema_node(const CliSchemaBaseCtx *args)
{
    const CliJson *const json = &args->check->store->json;
    if ((args->depth > CLI_SCHEMA_DEEPEST) || (args->schema == CLI_SCHEMA_NONE) ||
        EMBED_CALL(cli_schema_json_node_internal.schema_true, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = args->schema))
    {
        return;
    }
    if (EMBED_CALL(cli_schema_json_node_internal.schema_false, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = args->schema))
    {
        unsigned long long from = 0ULL;
        unsigned long long to = 0ULL;
        EMBED_CALL(check_span, SchemaCheckCtx, .work = args->work, .check_read = args->check, .node = args->node,
                   .key = args->key_schema_key, .from = &from, .to = &to);
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        mmgr_line_put(&msg, cli_message("schema-check.schema-allows-no-value"));
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = from, .to = to,
                         .severity = CLI_BUILD_WARNING, .code = "schema");
        return;
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = args->schema,
                    .type = CFG_JSON_OBJECT))
    {
        return;
    }
    const SchemaBasesMark mark = bases_mark(args->work);
    const char *const here = EMBED_CALL(check_base, SchemaCheckCtx, .work = args->work, .json = json,
                                        .map = args->schema, .base = args->base);
    unsigned long long size = 0ULL;
    const char *const reference = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                             .json = json, .map = args->schema, .name = "$ref", .size_pointer = &size);
    char *const doc = (reference != NULL)
                          ? EMBED_CALL(bases_alloc, SchemaCheckCtx, .work = args->work, .size = CLI_PATH_MAX_LEN)
                          : NULL;
    if (doc != NULL)
    {
        const unsigned int found =
            EMBED_CALL(cli_schema_size_internal.resolve, CliSchemaSizeCtx, .work = args->work,
                       .store = args->check->store, .base = here, .reference = reference, .size = size, .key = doc);
        if (found != CLI_SCHEMA_NONE)
        {
            EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = args->check,
                       .node = args->node, .schema = found, .base = doc, .key_schema_key = args->key_schema_key,
                       .depth = args->depth + 1u);
        }
    }
    if (EMBED_CALL(cli_schema_json_node_internal.schema_true, CliSchemaJsonNodeCtx, .work = args->work, .json = json,
                   .node = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json,
                                      .map = args->schema, .name = "deprecated")) &&
        args->key_schema_key.has_key)
    {
        unsigned long long message_size = 0ULL;
        const char *const message =
            EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work, .json = json,
                       .map = args->schema, .name = "deprecationMessage", .size_pointer = &message_size);
        VerbaLinea msg = EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
        cli_message_put(&(CliMessageCfg){.id = "schema-check.deprecated",
                                         .out = &msg,
                                         .names = (const char *const[]){"from"},
                                         .values = (const char *const[]){args->check->text + args->key_schema_key.from},
                                         .sizes = (const unsigned long long[]){(
                                             unsigned long long)(args->key_schema_key.to - args->key_schema_key.from)},
                                         .count = 1u});
        if (message != NULL)
        {
            mmgr_line_put(&msg, ": ");
            mmgr_line_put_n(&msg, message, message_size);
        }
        (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                         .message = &msg, .lines = args->check->lines, .from = args->key_schema_key.from,
                         .to = args->key_schema_key.to, .severity = CLI_BUILD_NOTE, .code = "schema-deprecated");
    }
    if (EMBED_CALL(check_type, SchemaCheckCtx, .work = args->work, .check = args->check, .node = args->node,
                   .map = args->schema))
    {
        EMBED_CALL(check_values, SchemaCheckCtx, .work = args->work, .check = args->check, .node = args->node,
                   .map = args->schema);
        const unsigned char type = args->check->read->node[args->node].type;
        switch (type)
        {
        case CLI_SCHEMA_NUMBER: {
            EMBED_CALL(cli_schema_base_map_internal.number_check, CliSchemaBaseMapCtx, .work = args->work,
                       .check = args->check, .node = args->node, .map = args->schema);
            break;
        }
        case CLI_SCHEMA_TEXT: {
            EMBED_CALL(cli_schema_base_map_internal.text_check, CliSchemaBaseMapCtx, .work = args->work,
                       .check = args->check, .node = args->node, .map = args->schema);
            break;
        }
        case CLI_SCHEMA_ARRAY: {
            EMBED_CALL(cli_schema_base_map_internal.array_check, CliSchemaBaseMapCtx, .work = args->work,
                       .check = args->check, .node = args->node, .map = args->schema, .base = here,
                       .depth = args->depth);
            break;
        }
        case CLI_SCHEMA_OBJECT: {
            EMBED_CALL(cli_schema_base_map_internal.object_check, CliSchemaBaseMapCtx, .work = args->work,
                       .check = args->check, .node = args->node, .map = args->schema, .base = here,
                       .key_schema_key = args->key_schema_key, .depth = args->depth);
            break;
        }
        default: {
            break;
        }
        }
        const unsigned int all = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                            .json = json, .map = args->schema, .name = "allOf");
        for (unsigned int one = EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json,
                                           .node = all, .type = CFG_JSON_ARRAY)
                                    ? json->node[all].first
                                    : CLI_JSON_NONE;
             one != CLI_JSON_NONE; one = json->node[one].next)
        {
            EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = args->check,
                       .node = args->node, .schema = one, .base = here, .key_schema_key = args->key_schema_key,
                       .depth = args->depth + 1u);
        }
        static const char *const s_words[2] = {"anyOf", "oneOf"};
        for (unsigned int word_text = 0u; word_text < 2u; word_text += 1u)
        {
            const unsigned int choices = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                    .json = json, .map = args->schema, .name = s_words[word_text]);
            if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = choices,
                           .type = CFG_JSON_ARRAY))
            {
                EMBED_CALL(check_choose, SchemaCheckCtx, .work = args->work, .check = args->check, .node = args->node,
                           .choices = choices, .base = here, .key = args->key_schema_key, .depth = args->depth,
                           .exactly = word_text == 1u);
            }
        }
        const unsigned int not_one = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                .json = json, .map = args->schema, .name = "not");
        if ((not_one != CLI_JSON_NONE) &&
            EMBED_CALL(cli_schema_base_internal.fits, CliSchemaBaseCtx, .work = args->work, .check = args->check,
                       .node = args->node, .schema = not_one, .base = here, .depth = args->depth))
        {
            const CliSchemaNode *const value = &args->check->read->node[args->node];
            VerbaLinea msg =
                EMBED_CALL(cli_builds_lines.build_msg_line, CliBuildsLinesCfg, .found = args->check->found);
            mmgr_line_put(&msg, cli_message("schema-check.schema-rules-value-out"));
            (void)EMBED_CALL(cli_builds_lines.build_finding, CliBuildsLinesCfg, .found = args->check->found,
                             .message = &msg, .lines = args->check->lines, .from = value->from, .to = value->to,
                             .severity = CLI_BUILD_WARNING, .code = "schema-not");
        }
        const unsigned int condition = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                  .json = json, .map = args->schema, .name = "if");
        if (condition != CLI_JSON_NONE)
        {
            const unsigned int branch = EMBED_CALL(
                cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work, .json = json, .map = args->schema,
                .name = EMBED_CALL(cli_schema_base_internal.fits, CliSchemaBaseCtx, .work = args->work,
                                   .check = args->check, .node = args->node, .schema = condition, .base = here,
                                   .depth = args->depth)
                            ? "then"
                            : "else");
            if (branch != CLI_JSON_NONE)
            {
                EMBED_CALL(cli_schema_base_internal.node, CliSchemaBaseCtx, .work = args->work, .check = args->check,
                           .node = args->node, .schema = branch, .base = here, .key_schema_key = args->key_schema_key,
                           .depth = args->depth + 1u);
            }
        }
    }
    EMBED_CALL(bases_release, SchemaCheckCtx, .work = args->work, .mark = mark);
}
