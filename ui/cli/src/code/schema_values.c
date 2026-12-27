// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_values.c: a schema's values read: its members, strings, booleans and numbers. Also two values compared as
// JSON's values are, a number by its value. Then values shown in a message as serde_json writes them, an object's keys
// in order, cut short past forty characters. Also a pattern matched as ECMAScript reads one. Last, a number and a
// string checked against the keywords that bound them
#include "../../../../includes/base/arith/arith.h"
#include "../../../../includes/text/regexp/regexp.h"
#include "embed_types.h"
#include "schema_internal.h"

#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the max characters of a string that the call matches a pattern against, and the max bytes of a pattern. Also the
// bytes that the call writes a value in before it cuts it short
#define CLI_SCHEMA_MATCHED (1u << 20u)
#define CLI_SCHEMA_PATTERN (1u << 14u)
#define CLI_SCHEMA_DISPLAYED_CAPACITY (1ULL << 20u)

const char *cli_schema_text(const CliSchemaReadAtCtx *args)
{
    return (args->at < args->read->used) ? args->read->pool + args->at : "";
}

const char *cli_schema_type(const CliSchemaCtx *args)
{
    static const char *const s_types[7] = {"", "object", "array", "string", "number", "boolean", "null"};
    if ((args->node_schema_node_pointer->type == CLI_SCHEMA_NUMBER) &&
        arith_finite(args->node_schema_node_pointer->number) &&
        (arith_floor(args->node_schema_node_pointer->number) == args->node_schema_node_pointer->number))
    {
        return "integer";
    }
    return s_types[args->node_schema_node_pointer->type];
}

unsigned int cli_schema_get(const CliSchemaJsonCtx *args)
{
    return ((args->map != JSON_NONE) && EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                   .json_read = args->json, .node = args->map, .type = CFG_JSON_OBJECT))
               ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->json,
                            .object = args->map, .name = args->name)
               : JSON_NONE;
}

const char *cli_schema_string(const CliSchemaJsonCtx *args)
{
    return EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = args->json,
                      .node = cli_schema_json_internal.get(args), .length_pointer = args->size_pointer);
}

int cli_schema_true(const CliSchemaJsonNodeCtx *args)
{
    return (args->node != JSON_NONE) && EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                   .json_read = args->json, .node = args->node, .type = CFG_JSON_TRUE);
}

int cli_schema_false(const CliSchemaJsonNodeCtx *args)
{
    return (args->node != JSON_NONE) && EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                   .json_read = args->json, .node = args->node, .type = CFG_JSON_FALSE);
}

int cli_schema_number(const CliSchemaJsonNodeCtx *args)
{
    double *value = args->value_f64s;
    if ((args->node == JSON_NONE) || !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                 .json_read = args->json, .node = args->node, .type = CFG_JSON_NUMBER))
    {
        return 0;
    }
    char raw[512];
    const JsonTreeJsonNode *const one = &args->json->node[args->node];
    const unsigned long long size = (one->length < EMBED_SIZEOF(raw)) ? one->length : EMBED_SIZEOF(raw) - 1u;
    memor.cpy(&(MemoriaCfg){.dst = raw, .src = args->json->text + one->text, .bytes = (embed_word)size});
    raw[size] = '\0';
    *value = cellul.to_double(&(TransfiguroCfg){.src = raw});
    return 1;
}

int cli_schema_u64(const CliSchemaJsonNodeValueU64sCtx *args)
{
    unsigned long long *value = args->value_u64s;
    if ((args->node == JSON_NONE) || !EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg,
                                                 .json_read = args->json, .node = args->node, .type = CFG_JSON_NUMBER))
    {
        return 0;
    }
    const JsonTreeJsonNode *const one = &args->json->node[args->node];
    const char *const text = args->json->text + one->text;
    unsigned long long read = 0ULL;
    for (unsigned long long at = 0ULL; at < one->length; at += 1u)
    {
        // Explicit cast reads the byte as its code point
        if (!(ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)text[at]})) || (read > (~0ULL - 9u) / 10u))
        {
            return 0;
        }
        read = (read * 10u) + (unsigned long long)(text[at] - '0');
    }
    *value = read;
    return one->length > 0u;
}

typedef struct
{
    const CliSchemaRead *read;
    unsigned int object;
    const char *key;
    unsigned long long size;
    const CliSchemaNode *node;
    const char *text;
    VerbaLinea *out;
    unsigned int node_u32;
    struct CliSchemaWork *work;
} SchemaValuesCtx;
// the last member of the file's object `object` keyed as `key` that contains a value, CLI_SCHEMA_NONE where none does
EMBED_INLINE unsigned int values_member(const SchemaValuesCtx *args)
{
    const CliSchemaRead *read = args->read;
    unsigned int found = CLI_SCHEMA_NONE;
    for (unsigned int at = read->node[args->object].first; at != CLI_SCHEMA_NONE; at = read->member[at].next)
    {
        const CliSchemaMember *const member = &read->member[at];
        if ((member->value != CLI_SCHEMA_NONE) && (member->key_size == args->size) &&
            (memor.cmp(&(MemoriaCfg){.src = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                       .work = args->work, .read = read, .at = member->key_at),
                                     .other = args->key,
                                     .bytes = (embed_word)args->size}) == 0))
        {
            found = at;
        }
    }
    return found;
}

// how many keys of the file's object `object` contain values, each counted once
EMBED_INLINE unsigned int values_keys(const SchemaValuesCtx *args)
{
    const CliSchemaRead *read = args->read;
    unsigned int count = 0u;
    for (unsigned int at = read->node[args->object].first; at != CLI_SCHEMA_NONE; at = read->member[at].next)
    {
        const CliSchemaMember *const member = &read->member[at];
        count += ((member->value != CLI_SCHEMA_NONE) &&
                  (EMBED_CALL(values_member, SchemaValuesCtx, .work = args->work, .read = read, .object = args->object,
                              .key = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                .work = args->work, .read = read, .at = member->key_at),
                              .size = member->key_size) == at))
                     ? 1u
                     : 0u;
    }
    return count;
}

// the type of a file's value as JSON's values compare, a number that is not finite read as null
EMBED_INLINE unsigned char values_type(const SchemaValuesCtx *args)
{
    return ((args->node->type == CLI_SCHEMA_NUMBER) && !arith_finite(args->node->number)) ? CLI_SCHEMA_NULL
                                                                                          : args->node->type;
}

int cli_schema_same(const CliSchemaReadJsonCtx *args)
{
    const CliSchemaNode *const one = &args->read->node[args->node];
    const CfgJsonType type = args->json->node[args->value].type;
    const unsigned char own = EMBED_CALL(values_type, SchemaValuesCtx, .work = args->work, .node = one);
    if (own == CLI_SCHEMA_NUMBER)
    {
        double other = 0.0;
        return EMBED_CALL(cli_schema_json_node_internal.number, CliSchemaJsonNodeCtx, .work = args->work,
                          .json = args->json, .node = args->value, .value_f64s = &other) &&
               (one->number == other);
    }
    if (own == CLI_SCHEMA_TEXT)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg,
                                            .json_read = args->json, .node = args->value, .length_pointer = &size);
        return (text != EMBED_NULL) && (size == one->text_size) &&
               (memor.cmp(&(MemoriaCfg){.src = text,
                                        .other = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                            .work = args->work, .read = args->read, .at = one->text_at),
                                        .bytes = (embed_word)size}) == 0);
    }
    if (own == CLI_SCHEMA_BOOL)
    {
        return (type == (one->truth ? CFG_JSON_TRUE : CFG_JSON_FALSE));
    }
    if (own == CLI_SCHEMA_NULL)
    {
        return type == CFG_JSON_NULL;
    }
    if (own == CLI_SCHEMA_ARRAY)
    {
        if ((type != CFG_JSON_ARRAY) || (args->json->node[args->value].count != one->count))
        {
            return 0;
        }
        unsigned int theirs = args->json->node[args->value].first;
        for (unsigned int at = one->first; at != CLI_SCHEMA_NONE; at = args->read->node[at].next)
        {
            // Each list's count is the items it links, and the counts are equal. Thus the lists end together
            if ((theirs == JSON_NONE) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                !EMBED_CALL(cli_schema_read_json_internal.same, CliSchemaReadJsonCtx, .work = args->work,
                            .read = args->read, .node = at, .json = args->json, .value = theirs))
            {
                return 0;
            }
            theirs = args->json->node[theirs].next;
        }
        return 1;
    }
    if ((type != CFG_JSON_OBJECT) || (EMBED_CALL(values_keys, SchemaValuesCtx, .work = args->work, .read = args->read,
                                                 .object = args->node) != args->json->node[args->value].count))
    {
        return 0;
    }
    for (unsigned int at = args->json->node[args->value].first; at != JSON_NONE; at = args->json->node[at].next)
    {
        const char *const name = args->json->text + args->json->node[at].key;
        const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
        const unsigned int member = EMBED_CALL(values_member, SchemaValuesCtx, .work = args->work, .read = args->read,
                                               .object = args->node, .key = name, .size = size);
        if ((member == CLI_SCHEMA_NONE) ||
            !EMBED_CALL(cli_schema_read_json_internal.same, CliSchemaReadJsonCtx, .work = args->work,
                        .read = args->read, .node = args->read->member[member].value, .json = args->json, .value = at))
        {
            return 0;
        }
    }
    return 1;
}

int cli_schema_same_values(const CliSchemaReadOneCtx *args)
{
    unsigned int other = args->other;
    const CliSchemaNode *const left = &args->read->node[args->one];
    const CliSchemaNode *const right = &args->read->node[other];
    const unsigned char type = EMBED_CALL(values_type, SchemaValuesCtx, .work = args->work, .node = left);
    if (type != EMBED_CALL(values_type, SchemaValuesCtx, .work = args->work, .node = right))
    {
        return 0;
    }
    if (type == CLI_SCHEMA_NUMBER)
    {
        return left->number == right->number;
    }
    if (type == CLI_SCHEMA_TEXT)
    {
        return (left->text_size == right->text_size) &&
               (memor.cmp(
                    &(MemoriaCfg){.src = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                    .work = args->work, .read = args->read, .at = left->text_at),
                                  .other = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                      .work = args->work, .read = args->read, .at = right->text_at),
                                  .bytes = left->text_size}) == 0);
    }
    if (type == CLI_SCHEMA_BOOL)
    {
        return left->truth == right->truth;
    }
    if (type == CLI_SCHEMA_NULL)
    {
        return 1;
    }
    if (type == CLI_SCHEMA_ARRAY)
    {
        if (left->count != right->count)
        {
            return 0;
        }
        unsigned int theirs = right->first;
        for (unsigned int at = left->first; at != CLI_SCHEMA_NONE; at = args->read->node[at].next)
        {
            // Each list's count is the items it links, and the counts are equal. Thus the lists end together
            if ((theirs == CLI_SCHEMA_NONE) || // GCOVR_EXCL_BR_WITHOUT_HIT: 1/4
                !EMBED_CALL(cli_schema_read_one_internal.same_values, CliSchemaReadOneCtx, .work = args->work,
                            .read = args->read, .one = at, .other = theirs))
            {
                return 0;
            }
            theirs = args->read->node[theirs].next;
        }
        return 1;
    }
    if (EMBED_CALL(values_keys, SchemaValuesCtx, .work = args->work, .read = args->read, .object = args->one) !=
        EMBED_CALL(values_keys, SchemaValuesCtx, .work = args->work, .read = args->read, .object = other))
    {
        return 0;
    }
    for (unsigned int at = left->first; at != CLI_SCHEMA_NONE; at = args->read->member[at].next)
    {
        const CliSchemaMember *const member = &args->read->member[at];
        const char *const key = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                           .read = args->read, .at = member->key_at);
        if ((member->value == CLI_SCHEMA_NONE) ||
            (EMBED_CALL(values_member, SchemaValuesCtx, .work = args->work, .read = args->read, .object = args->one,
                        .key = key, .size = member->key_size) != at))
        {
            continue;
        }
        const unsigned int match = EMBED_CALL(values_member, SchemaValuesCtx, .work = args->work, .read = args->read,
                                              .object = other, .key = key, .size = member->key_size);
        if ((match == CLI_SCHEMA_NONE) ||
            !EMBED_CALL(cli_schema_read_one_internal.same_values, CliSchemaReadOneCtx, .work = args->work,
                        .read = args->read, .one = member->value, .other = args->read->member[match].value))
        {
            return 0;
        }
    }
    return 1;
}

// `size` bytes of a value written between backticks, cut short past forty characters
EMBED_INLINE void values_cut(const SchemaValuesCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    mmgr_line_ch(args->out, '`');
    unsigned long long characters = 0ULL;
    unsigned long long at = 0ULL;
    while ((at < size) && (characters < 40u))
    {
        unsigned long long length = 0ULL;
        (void)EMBED_CALL(platform_text_at.character, TextAtCfg, .text = text, .size = size, .at = at,
                         .length = &length);
        at += length;
        characters += 1u;
    }
    mmgr_line_put_n(args->out, text, at);
    mmgr_line_put(args->out, (at < size) ? "\xe2\x80\xa6`" : "`");
}

void cli_schema_show(const CliSchemaJsonValueCtx *args)
{
    PlatformText written;
    platform_text_begun(&written, CLI_SCHEMA_DISPLAYED_CAPACITY, platform_place_g_schema_owner,
                        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = args->json, .node = args->value,
               .out = &written.line, .indent = 0u, .sorted = 1);
    EMBED_CALL(values_cut, SchemaValuesCtx, .work = args->work, .text = written.cell,
               .size = mmgr_line_ok(&written.line) ? platform_text_size(&written) : 0u, .out = args->out);
    platform_text_ended(&written);
}

// the member of the object `node_u32`, `node` in `read`, whose key comes first after the key `text`. Where `text` is
// EMBED_NULL, the first of all. The last of a key counts. CLI_SCHEMA_NONE past the last
EMBED_INLINE unsigned int values_key_next(const SchemaValuesCtx *args)
{
    const CliSchemaRead *const read = args->read;
    unsigned int next = CLI_SCHEMA_NONE;
    for (unsigned int at = args->node->first; at != CLI_SCHEMA_NONE; at = read->member[at].next)
    {
        const CliSchemaMember *const member = &read->member[at];
        const char *const key = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                           .read = read, .at = member->key_at);
        if ((member->value == CLI_SCHEMA_NONE) ||
            (EMBED_CALL(values_member, SchemaValuesCtx, .work = args->work, .read = read, .object = args->node_u32,
                        .key = key, .size = member->key_size) != at))
        {
            continue;
        }
        const int after = (args->text == EMBED_NULL) || (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = key,
                                                                    .other_pointer = args->text) > 0);
        const int before = (next == CLI_SCHEMA_NONE) ||
                           (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = key,
                                       .other_pointer = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                                   .work = args->work, .read = read,
                                                                   .at = read->member[next].key_at)) < 0);
        next = (after && before) ? at : next;
    }
    return next;
}

// a file's value written as serde_json writes the value it reads it as, an object's keys in order, the last of a key
static void values_write(const SchemaValuesCtx *args)
{
    const CliSchemaRead *read = args->read;
    VerbaLinea *out = args->out;
    const CliSchemaNode *const one = &read->node[args->node_u32];
    const unsigned char type = EMBED_CALL(values_type, SchemaValuesCtx, .work = args->work, .node = one);
    switch (type)
    {
    case CLI_SCHEMA_NUMBER: {
        EMBED_CALL(json_tree_out_value.json_double, JsonTreeOutValueCfg, .out = out, .value_f64 = one->number);
        break;
    }
    case CLI_SCHEMA_TEXT: {
        EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out,
                   .text = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                      .read = read, .at = one->text_at),
                   .length = one->text_size);
        break;
    }
    case CLI_SCHEMA_BOOL: {
        mmgr_line_put(out, one->truth ? "true" : "false");
        break;
    }
    case CLI_SCHEMA_NULL: {
        mmgr_line_put(out, "null");
        break;
    }
    case CLI_SCHEMA_ARRAY: {
        mmgr_line_ch(out, '[');
        for (unsigned int at = one->first; at != CLI_SCHEMA_NONE; at = read->node[at].next)
        {
            mmgr_line_put(out, (at != one->first) ? "," : "");
            EMBED_CALL(values_write, SchemaValuesCtx, .work = args->work, .read = read, .node_u32 = at, .out = out);
        }
        mmgr_line_ch(out, ']');
        break;
    }
    default: {
        mmgr_line_ch(out, '{');
        const char *previous = EMBED_NULL;
        unsigned int previous_size = 0u;
        for (int first = 1;; first = 0)
        {
            const unsigned int next = EMBED_CALL(values_key_next, SchemaValuesCtx, .work = args->work, .read = read,
                                                 .node_u32 = args->node_u32, .node = one, .text = previous);
            if (next == CLI_SCHEMA_NONE)
            {
                break;
            }
            const CliSchemaMember *const member = &read->member[next];
            previous = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                  .read = read, .at = member->key_at);
            previous_size = member->key_size;
            mmgr_line_put(out, first ? "" : ",");
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = out, .text = previous,
                       .length = previous_size);
            mmgr_line_ch(out, ':');
            EMBED_CALL(values_write, SchemaValuesCtx, .work = args->work, .read = read, .node_u32 = member->value,
                       .out = out);
        }
        mmgr_line_ch(out, '}');
        break;
    }
    }
}

void cli_schema_displayed_value(const CliSchemaReadNodeCtx *args)
{
    PlatformText written;
    platform_text_begun(&written, CLI_SCHEMA_DISPLAYED_CAPACITY, platform_place_g_schema_owner,
                        PLATFORM_TIER_TEMPORARY);
    EMBED_CALL(values_write, SchemaValuesCtx, .work = args->work, .read = args->read, .node_u32 = args->node,
               .out = &written.line);
    EMBED_CALL(values_cut, SchemaValuesCtx, .work = args->work, .text = written.cell,
               .size = mmgr_line_ok(&written.line) ? platform_text_size(&written) : 0u, .out = args->out);
    platform_text_ended(&written);
}

void cli_schema_number_show(const CliSchemaOutCtx *args)
{
    char raw[64];
    VerbaLinea line = {raw, EMBED_SIZEOF(raw), 0ULL};
    EMBED_CALL(json_tree_out_value.json_double, JsonTreeOutValueCfg, .out = &line, .value_f64 = args->value_f64);
    unsigned long long size = line.at;
    while ((size >= 2u) && (memor.cmp(&(MemoriaCfg){.src = raw + size - 2u, .other = ".0", .bytes = 2u}) == 0))
    {
        size -= 2u;
    }
    mmgr_line_put_n(args->out, raw, size);
}

void cli_schema_type_write(const CliSchemaSizeOutCtx *args)
{
    const int an =
        ((args->size == 6u) && (memor.cmp(&(MemoriaCfg){.src = args->type, .other = "object", .bytes = 6u}) == 0)) ||
        ((args->size == 5u) && (memor.cmp(&(MemoriaCfg){.src = args->type, .other = "array", .bytes = 5u}) == 0)) ||
        ((args->size == 7u) && (memor.cmp(&(MemoriaCfg){.src = args->type, .other = "integer", .bytes = 7u}) == 0));
    if ((args->size == 4u) && (memor.cmp(&(MemoriaCfg){.src = args->type, .other = "null", .bytes = 4u}) == 0))
    {
        mmgr_line_put(args->out, "`null`");
        return;
    }
    mmgr_line_put(args->out, an ? "an " : "a ");
    mmgr_line_put_n(args->out, args->type, args->size);
}

int cli_schema_matches(const CliSchemaTextCtx *args)
{
    if (args->pattern_size >= CLI_SCHEMA_PATTERN)
    {
        return -1;
    }
    // the string's characters, each at least one of its bytes, and the pattern with a terminator after it
    const unsigned long long capacity = (args->size < CLI_SCHEMA_MATCHED) ? args->size : CLI_SCHEMA_MATCHED;
    unsigned int *const characters =
        g_platform_guard->temporary_buf_alloc((capacity + 1ULL) * EMBED_SIZEOF(*characters), g_schema_owner);
    char *const source = g_platform_guard->temporary_buf_alloc(args->pattern_size + 1ULL, g_schema_owner);
    int found = -1;
    if ((characters != EMBED_NULL) && (source != EMBED_NULL))
    {
        memor.cpy(&(MemoriaCfg){.dst = source, .src = args->pattern, .bytes = (embed_word)args->pattern_size});
        source[args->pattern_size] = '\0';
        EMBED_CALL(regexp_capacity.capacity, RegexpWorkStateCfg,
                   .regexp_out = &args->work->texts.cli_schema_matches_regexp,
                   .work_state = &args->work->texts.cli_schema_matches_work_state);
        VerbaLinea err_msg = {args->work->texts.cli_schema_matches_err_buf,
                              EMBED_SIZEOF(args->work->texts.cli_schema_matches_err_buf), 0ULL};
        if (EMBED_CALL(regexp_source.read, RegexpSourceCfg, .regexp_out = &args->work->texts.cli_schema_matches_regexp,
                       .source = source, .flags = "u", .err_msg = &err_msg))
        {
            const unsigned long long length =
                EMBED_CALL(regexp_text.characters, RegexpTextCfg, .text = args->text, .size = args->size,
                           .characters = characters, .capacity_u64 = capacity);
            found = 0;
            unsigned long long at = 0ULL;
            while (!found && (at <= length))
            {
                found = EMBED_CALL(regexp_text_u_32s.match_into, RegexpTextU32sCfg,
                                   .regexp = &args->work->texts.cli_schema_matches_regexp, .text_u32s = characters,
                                   .length = length, .at = at, .groups = args->work->texts.cli_schema_matches_groups);
                at += 1u;
            }
        }
    }
    g_platform_guard->buf_release(source, g_schema_owner);
    g_platform_guard->buf_release(characters, g_schema_owner);
    return found;
}
