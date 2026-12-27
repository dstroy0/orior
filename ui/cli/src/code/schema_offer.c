// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_offer.c: what completes the word before the cursor in a JSON file, from the schemas that apply where it is. At
// a key, it is each key that they give the object and that it does not contain yet. Inside a string that is the rest of
// its name, and outside one its name written with what its type opens. At a value, it is each value that their `enum`,
// `const`, `default` and `examples` allow. Also the booleans and null that their types take, and inside a string only
// the strings
#include "../../../../includes/base/callback_cfg/callback_cfg.h"
#include "schema_internal.h"

// the max keys and values offered, and the bytes they take

// whether a character goes in the word the cursor completes
static int offer_character(const EachLetterCfg *args)
{
    unsigned int character = args->character;
    return EMBED_CALL(text_table.alphanumeric, TextCfg, .character = character) || (character == '_') ||
           (character == '$') || (character == '-') || (character == '.') || (character == '@') || (character == '/');
}

typedef struct
{
    const char *text;
    const char *name;
    unsigned long long size;
    unsigned long long token;
    unsigned long long at;
    Completions *items;
    const Json *json;
    unsigned int value;
    const char *detail;
    unsigned long long detail_size;
    unsigned int schema;
    const char *type;
    const char *token_text;
    unsigned long long token_size;
    struct CliSchemaWork *work;
} SchemaOfferCtx;
// whether the object the cursor is in contains the key `name` before it, by its raw text
EMBED_INLINE int offer_has_key(const SchemaOfferCtx *args)
{
    const CliSchemaSpot *const spot = &args->work->spot;
    for (unsigned int at = spot->keys_first; at < spot->keys_first + spot->keys; at += 1u)
    {
        CliSchemaOpenKey key = {0ULL, 0ULL};
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->work->key.cell,
                                                                     .offset = (embed_word)at * EMBED_SIZEOF(key),
                                                                     .dst = &key,
                                                                     .bytes = EMBED_SIZEOF(key)});
        if ((key.to - key.from == args->size) &&
            (memor.cmp(&(MemoriaCfg){
                 .src = args->text + key.from, .other = args->name, .bytes = (embed_word)args->size}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// the keys the schemas reached give the object that it does not contain yet, each once, put after the token
EMBED_INLINE void offer_keys(const SchemaOfferCtx *args)
{
    const char *text = args->text;
    Completions *items = args->items;
    const Json *const json = &args->work->store.json;
    const unsigned long long base =
        EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg, .text = text + args->token,
                   .at = args->at - args->token, .of = cli_build_word_character) +
        args->token;
    static const char *s_offered[CLI_SCHEMA_OFFERED];
    unsigned int offered = 0u;
    for (unsigned int reached = 0u; reached < args->work->reached.count; reached += 1u)
    {
        unsigned int map = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->work->reached.cell,
                                                                     .offset = (embed_word)reached * EMBED_SIZEOF(map),
                                                                     .dst = &map,
                                                                     .bytes = EMBED_SIZEOF(map)});
        const unsigned int properties = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                   .json = json, .map = map, .name = "properties");
        for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                           .node = properties, .type = CFG_JSON_OBJECT)
                                    ? json->node[properties].first
                                    : JSON_NONE;
             one != JSON_NONE; one = json->node[one].next)
        {
            const char *const name = json->text + json->node[one].key;
            const unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = POOL_BYTES});
            int seen =
                EMBED_CALL(offer_has_key, SchemaOfferCtx, .work = args->work, .text = text, .name = name, .size = size);
            unsigned int earlier = 0u;
            while (!seen && (earlier < offered))
            {
                seen = (cellul.eq(&(CatenaFinitaCfg){.src = s_offered[earlier], .other = name, .cap = POOL_BYTES}));
                earlier += 1u;
            }
            if (seen || (offered == CLI_SCHEMA_OFFERED) || (size < base - args->token) ||
                (memor.cmp(&(MemoriaCfg){
                     .src = name, .other = text + args->token, .bytes = (embed_word)(base - args->token)}) != 0))
            {
                continue;
            }
            s_offered[offered] = name;
            offered += 1u;
            VerbaLinea detail = {args->work->texts.offer_keys_detail, EMBED_SIZEOF(args->work->texts.offer_keys_detail),
                                 0ULL};
            EMBED_CALL(cli_schema_json_out_internal.detail, CliSchemaJsonOutCtx, .work = args->work, .json = json,
                       .schema = one, .out = &detail);
            if (args->work->spot.in_string)
            {
                const unsigned long long typed = base - args->token;
                (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = items, .label = name + typed,
                                 .label_size = size - typed, .type = "field",
                                 .detail = args->work->texts.offer_keys_detail, .detail_size = detail.at,
                                 .insert = name + typed, .insert_size = size - typed, .snippet = 0);
                continue;
            }
            unsigned long long type_size = 0ULL;
            const char *const type = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                                .json = json, .map = one, .name = "type", .size_pointer = &type_size);
            const char *shape = "$0";
            if ((type != EMBED_NULL) && (type_size == 6u) &&
                (memor.cmp(&(MemoriaCfg){.src = type, .other = "string", .bytes = 6u}) == 0))
            {
                shape = "\"$0\"";
            }
            else if ((type != EMBED_NULL) && (type_size == 6u) &&
                     (memor.cmp(&(MemoriaCfg){.src = type, .other = "object", .bytes = 6u}) == 0))
            {
                shape = "{$0}";
            }
            else if ((type != EMBED_NULL) && (type_size == 5u) &&
                     (memor.cmp(&(MemoriaCfg){.src = type, .other = "array", .bytes = 5u}) == 0))
            {
                shape = "[$0]";
            }
            VerbaLinea quoted = {args->work->texts.offer_keys_quoted, EMBED_SIZEOF(args->work->texts.offer_keys_quoted),
                                 0ULL};
            EMBED_CALL(json_tree_text_length.json_quote, JsonTreeTextLengthCfg, .out = &quoted, .text = name,
                       .length = size);
            VerbaLinea insert = {args->work->texts.offer_keys_insert, EMBED_SIZEOF(args->work->texts.offer_keys_insert),
                                 0ULL};
            for (unsigned long long character = 0ULL; character < quoted.at; character += 1u)
            {
                const int dollar = args->work->texts.offer_keys_quoted[character] == '$';
                mmgr_line_put_n(&insert, dollar ? "\\$" : (args->work->texts.offer_keys_quoted + character),
                                dollar ? 2u : 1u);
            }
            mmgr_line_put(&insert, ": ");
            mmgr_line_put(&insert, shape);
            (void)EMBED_CALL(edits_items.completion_append, EditsItemsCfg, .items = items, .label = name,
                             .label_size = size, .type = "field", .detail = args->work->texts.offer_keys_detail,
                             .detail_size = detail.at, .insert = args->work->texts.offer_keys_insert,
                             .insert_size = insert.at, .snippet = 1);
        }
    }
}

// a value to offer, as a string's characters inside a string and as its JSON outside one, with `detail`. The call skips
// a value that it offered already
static void offer_value(const SchemaOfferCtx *args)
{
    const Json *json = args->json;
    VerbaLinea line = {args->work->texts.offer_value_text, EMBED_SIZEOF(args->work->texts.offer_value_text), 0ULL};
    if (args->work->spot.in_string)
    {
        unsigned long long size = 0ULL;
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = args->value, .length_pointer = &size);
        if (text == EMBED_NULL)
        {
            return;
        }
        mmgr_line_put_n(&line, text, size);
    }
    else
    {
        EMBED_CALL(json_tree_node_out.json_write, JsonTreeNodeOutCfg, .json_read = json, .node = args->value,
                   .out = &line, .indent = 0u, .sorted = 1);
    }
    if (!mmgr_line_ok(&line) || (args->work->texts.values.count == CLI_SCHEMA_OFFERED) ||
        (line.at + args->detail_size > CLI_SCHEMA_OFFERED_TEXT - args->work->texts.values.used))
    {
        return;
    }
    for (unsigned int at = 0u; at < args->work->texts.values.count; at += 1u)
    {
        if ((args->work->texts.values.size[at] == line.at) &&
            (memor.cmp(&(MemoriaCfg){.src = args->work->texts.values.text + args->work->texts.values.at[at],
                                     .other = args->work->texts.offer_value_text,
                                     .bytes = line.at}) == 0))
        {
            return;
        }
    }
    args->work->texts.values.at[args->work->texts.values.count] = args->work->texts.values.used;
    args->work->texts.values.size[args->work->texts.values.count] = (unsigned int)line.at;
    memor.cpy(&(MemoriaCfg){.dst = args->work->texts.values.text + args->work->texts.values.used,
                            .src = args->work->texts.offer_value_text,
                            .bytes = line.at});
    args->work->texts.values.used += (unsigned int)line.at;
    args->work->texts.values.detail_at[args->work->texts.values.count] = args->work->texts.values.used;
    args->work->texts.values.detail_size[args->work->texts.values.count] = (unsigned int)args->detail_size;
    memor.cpy(&(MemoriaCfg){.dst = args->work->texts.values.text + args->work->texts.values.used,
                            .src = args->detail,
                            .bytes = (embed_word)args->detail_size});
    args->work->texts.values.used += (unsigned int)args->detail_size;
    args->work->texts.values.count += 1u;
}

// whether a schema's `type` names `type`
EMBED_INLINE int offer_type(const SchemaOfferCtx *args)
{
    const Json *json = args->json;
    const char *type = args->type;
    const unsigned int types = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                          .json = json, .map = args->schema, .name = "type");
    unsigned long long size = 0ULL;
    const char *const single = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                          .node = types, .length_pointer = &size);
    if (single != EMBED_NULL)
    {
        return (cellul.len(&(CatenaFinitaCfg){.src = type, .cap = POOL_BYTES}) == size) &&
               (memor.cmp(&(MemoriaCfg){.src = single, .other = type, .bytes = (embed_word)size}) == 0);
    }
    for (unsigned int one = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                       .node = types, .type = CFG_JSON_ARRAY)
                                ? json->node[types].first
                                : JSON_NONE;
         one != JSON_NONE; one = json->node[one].next)
    {
        const char *const text = EMBED_CALL(json_tree_node_length.json_string, JsonTreeNodeLengthCfg, .json_read = json,
                                            .node = one, .length_pointer = &size);
        if ((text != EMBED_NULL) && (cellul.len(&(CatenaFinitaCfg){.src = type, .cap = POOL_BYTES}) == size) &&
            (memor.cmp(&(MemoriaCfg){.src = text, .other = type, .bytes = (embed_word)size}) == 0))
        {
            return 1;
        }
    }
    return 0;
}

// the values the schemas reached allow, put after `token`
EMBED_INLINE void offer_values(const SchemaOfferCtx *args)
{
    const char *token = args->token_text;
    unsigned long long token_size = args->token_size;
    Completions *items = args->items;
    Json *const json = &args->work->store.json;
    args->work->texts.values.count = 0u;
    args->work->texts.values.used = 0u;
    for (unsigned int reached = 0u; reached < args->work->reached.count; reached += 1u)
    {
        unsigned int one = 0u;
        (void)g_platform_guard->movable_buf_read(&(CarcerMovableCfg){.cell = args->work->reached.cell,
                                                                     .offset = (embed_word)reached * EMBED_SIZEOF(one),
                                                                     .dst = &one,
                                                                     .bytes = EMBED_SIZEOF(one)});
        VerbaLinea detail = {args->work->texts.offer_values_detail, EMBED_SIZEOF(args->work->texts.offer_values_detail),
                             0ULL};
        EMBED_CALL(cli_schema_json_out_internal.detail, CliSchemaJsonOutCtx, .work = args->work, .json = json,
                   .schema = one, .out = &detail);
        const unsigned int choices = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                .json = json, .map = one, .name = "enum");
        for (unsigned int at = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = choices, .type = CFG_JSON_ARRAY)
                                   ? json->node[choices].first
                                   : JSON_NONE;
             at != JSON_NONE; at = json->node[at].next)
        {
            EMBED_CALL(offer_value, SchemaOfferCtx, .work = args->work, .json = json, .value = at,
                       .detail = args->work->texts.offer_values_detail, .detail_size = detail.at);
        }
        static const char *const s_input[2] = {"const", "default"};
        for (unsigned int word_text = 0u; word_text < 2u; word_text += 1u)
        {
            const unsigned int supplied = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                     .json = json, .map = one, .name = s_input[word_text]);
            if (supplied != JSON_NONE)
            {
                EMBED_CALL(offer_value, SchemaOfferCtx, .work = args->work, .json = json, .value = supplied,
                           .detail = args->work->texts.offer_values_detail, .detail_size = detail.at);
            }
        }
        const unsigned int examples = EMBED_CALL(cli_schema_json_internal.get, CliSchemaJsonCtx, .work = args->work,
                                                 .json = json, .map = one, .name = "examples");
        for (unsigned int at = EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = json,
                                          .node = examples, .type = CFG_JSON_ARRAY)
                                   ? json->node[examples].first
                                   : JSON_NONE;
             at != JSON_NONE; at = json->node[at].next)
        {
            EMBED_CALL(offer_value, SchemaOfferCtx, .work = args->work, .json = json, .value = at,
                       .detail = args->work->texts.offer_values_detail, .detail_size = detail.at);
        }
        static const CfgJsonType s_types[3] = {CFG_JSON_TRUE, CFG_JSON_FALSE, CFG_JSON_NULL};
        for (unsigned int word_text = 0u; word_text < 3u; word_text += 1u)
        {
            if (!EMBED_CALL(offer_type, SchemaOfferCtx, .work = args->work, .json = json, .schema = one,
                            .type = (word_text < 2u) ? "boolean" : "null") ||
                args->work->spot.in_string)
            {
                continue;
            }
            const unsigned int made =
                EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = s_types[word_text]);
            if (made != JSON_NONE)
            {
                EMBED_CALL(offer_value, SchemaOfferCtx, .work = args->work, .json = json, .value = made,
                           .detail = args->work->texts.offer_values_detail, .detail_size = detail.at);
            }
        }
    }
    for (unsigned int at = 0u; at < args->work->texts.values.count; at += 1u)
    {
        EMBED_CALL(cli_builds_items.build_relative, CliBuildsItemsCfg, .items = items, .token = token,
                   .token_size = token_size, .value = args->work->texts.values.text + args->work->texts.values.at[at],
                   .value_size = args->work->texts.values.size[at], .type = "value",
                   .detail = args->work->texts.values.text + args->work->texts.values.detail_at[at],
                   .detail_size = args->work->texts.values.detail_size[at]);
    }
}

void cli_schema_complete(const CliSchemaLineCfg *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    unsigned int line = args->line;
    unsigned int col = args->col;
    const unsigned long long at = EMBED_CALL(cli_builds_path.build_byte_at, CliBuildsPathCfg, .text = text,
                                             .size = size, .line = line, .col = col);
    CliSchemaWork *const work = cli_schema_work_taken();
    if (work == EMBED_NULL)
    {
        return;
    }
    if (!EMBED_CALL(cli_schema_read_text_internal.spot, CliSchemaReadTextCtx, .work = work, .text = text, .size = at))
    {
        cli_schema_free(work);
        return;
    }
    EMBED_CALL(cli_schema_read_text_internal.read, CliSchemaReadTextCtx, .work = work, .text = text, .size = size,
               .read_out = (&work->read));
    char key[PATH_MAX_LEN];
    int named = 0;
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (EMBED_CALL(cli_schema_read_internal.get, CliSchemaReadCtx, .work = work, .path = args->path,
                   .read = (&work->read), .key = key, .named = &named, .from = &from, .to = &to))
    {
        EMBED_CALL(cli_schema_store_internal.store_begin, CliSchemaStoreCtx, .work = work, .store = (&work->store));
        const unsigned int schema = EMBED_CALL(cli_schema_store_internal.load, CliSchemaStoreCtx, .work = work,
                                               .store = (&work->store), .key_read = key);
        if (schema != CLI_SCHEMA_NONE)
        {
            const unsigned long long token = EMBED_CALL(cli_builds_text_at.build_run_before, CliBuildsTextAtCfg,
                                                        .text = text, .at = at, .of = offer_character);
            EMBED_CALL(cli_schema_text_base_internal.reached_get, CliSchemaTextBaseCtx, .work = work, .text = text,
                       .schema = schema, .base = key);
            if (work->spot.at_key)
            {
                EMBED_CALL(offer_keys, SchemaOfferCtx, .work = work, .text = text, .token = token, .at = at,
                           .items = args->items);
            }
            else
            {
                EMBED_CALL(offer_values, SchemaOfferCtx, .work = work, .token_text = text + token,
                           .token_size = at - token, .items = args->items);
            }
        }
    }
    cli_schema_free(work);
}
