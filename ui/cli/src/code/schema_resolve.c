// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_resolve.c: where a schema's reference leads, and which schema a file names. A `$ref` resolves by its document
// and its fragment: a JSON pointer with its `%XX` escapes read, or an anchor. A reference reads beside its base, a
// URL's or a file's. Also a file's schema, found by its `$schema` or by the name that it goes by
#include "embed_types.h"
#include "schema_internal.h"

#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the schema files of these names follow where they name none, by the SchemaStore's URL
static const char *const s_known[8][2] = {
    {"package.json", "https://json.schemastore.org/package.json"},
    {"tsconfig.json", "https://json.schemastore.org/tsconfig.json"},
    {"jsconfig.json", "https://json.schemastore.org/jsconfig.json"},
    {".eslintrc.json", "https://json.schemastore.org/eslintrc.json"},
    {".prettierrc.json", "https://json.schemastore.org/prettierrc.json"},
    {"composer.json", "https://getcomposer.org/schema.json"},
    {".babelrc.json", "https://json.schemastore.org/babelrc.json"},
    {"devcontainer.json",
     "https://raw.githubusercontent.com/devcontainers/spec/main/schemas/devContainer.schema.json"}};

typedef struct
{
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
    const CliJson *json;
    unsigned int node;
    const char *pointer;
    const char *name;
    const char *base;
    const char *target;
    char *out_capacity;
    struct CliSchemaWork *work;
} SchemaResolveCtx;
// a fragment of a reference with its `%XX` escapes read into `out`
EMBED_INLINE void resolve_percent_decode(const SchemaResolveCtx *args)
{
    for (unsigned long long at = 0ULL; at < args->size;)
    {
        if ((args->text[at] == '%') && (at + 2u < args->size))
        {
            unsigned long long end = 0ULL;
            const unsigned long long value = EMBED_CALL(cli_text_at_size.hex, CliTextAtSizeCfg, .text = args->text,
                                                        .at = at + 1ULL, .size = at + 3ULL, .end = &end);
            if (end == at + 3ULL)
            {
                mmgr_line_ch(args->out, (char)value);
                at += 3u;
                continue;
            }
        }
        mmgr_line_ch(args->out, args->text[at]);
        at += 1u;
    }
}

// the node at the JSON pointer `pointer` from `node`, CLI_JSON_NONE where none is there
EMBED_INLINE unsigned int resolve_pointer(const SchemaResolveCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    unsigned long long size = args->size;
    if (size == 0u)
    {
        return node;
    }
    if (args->pointer[0] != '/')
    {
        return CLI_JSON_NONE;
    }
    unsigned int at = node;
    for (unsigned long long start = 1ULL; (at != CLI_JSON_NONE) && (start <= size);)
    {
        unsigned long long end = start;
        end = EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = args->pointer, .at = end,
                         .size = size, .set = "/");
        char token[1u << 12u];
        VerbaLinea line = {token, sizeof(token), 0ULL};
        unsigned long long one = start;
        while (one < end)
        {
            if ((args->pointer[one] == '~') && (one + 1u < end) &&
                ((args->pointer[one + 1u] == '0') || (args->pointer[one + 1u] == '1')))
            {
                mmgr_line_ch(&line, (args->pointer[one + 1u] == '1') ? '/' : '~');
                one += 1u;
                one += 1u;
                continue;
            }
            mmgr_line_ch(&line, args->pointer[one]);
            one += 1u;
        }
        if (mmgr_line_finish(&line) == 0u && (end > start))
        {
            return CLI_JSON_NONE;
        }
        if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = at,
                       .type = CFG_JSON_OBJECT))
        {
            at = EMBED_CALL(cli_json_tree_object.json_member, CliJsonTreeObjectCfg, .json_read = json, .object = at,
                            .name = token);
        }
        else if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = at,
                            .type = CFG_JSON_ARRAY))
        {
            const char *stop = NULL;
            const unsigned long long index = cellul.to_ulong(&(TransfiguroCfg){.src = token, .end = &stop});
            // Explicit cast reads the byte as its code point
            const int digits = (line.at > 0u) &&
                               ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)token[0]}) &&
                               (*stop == '\0') && !((line.at > 1u) && (token[0] == '0'));
            at = digits ? EMBED_CALL(cli_json_tree_array_index.json_item, CliJsonTreeArrayIndexCfg, .json_read = json,
                                     .array = at, .index = (unsigned int)index)
                        : CLI_JSON_NONE;
        }
        else
        {
            return CLI_JSON_NONE;
        }
        start = end + 1u;
    }
    return at;
}

// the schema in `node` whose `$anchor`, or whose `$id` or `id` of `#name`, is `name`, CLI_JSON_NONE where none is
static unsigned int resolve_anchor(const SchemaResolveCtx *args)
{
    const CliJson *json = args->json;
    unsigned int node = args->node;
    const char *name = args->name;
    unsigned long long size = args->size;
    if (EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = node,
                   .type = CFG_JSON_OBJECT))
    {
        unsigned long long length = 0ULL;
        const char *const anchor = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                              .json = json, .map = node, .name = "$anchor", .size_pointer = &length);
        if ((anchor != NULL) && (length == size) &&
            (memor.cmp(&(MemoriaCfg){.src = anchor, .other = name, .bytes = (embed_word)size}) == 0))
        {
            return node;
        }
        const char *id = EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work, .json = json,
                                    .map = node, .name = "$id", .size_pointer = &length);
        id = (id != NULL) ? id
                          : EMBED_CALL(cli_schema_json_internal.string, CliSchemaJsonCtx, .work = args->work,
                                       .json = json, .map = node, .name = "id", .size_pointer = &length);
        if ((id != NULL) && (length == size + 1u) && (id[0] == '#') &&
            (memor.cmp(&(MemoriaCfg){.src = id + 1, .other = name, .bytes = (embed_word)size}) == 0))
        {
            return node;
        }
    }
    if (!EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = node,
                    .type = CFG_JSON_OBJECT) &&
        !EMBED_CALL(cli_json_tree_node_type.json_is, CliJsonTreeNodeTypeCfg, .json_read = json, .node = node,
                    .type = CFG_JSON_ARRAY))
    {
        return CLI_JSON_NONE;
    }
    for (unsigned int child = json->node[node].first; child != CLI_JSON_NONE; child = json->node[child].next)
    {
        const unsigned int found = EMBED_CALL(resolve_anchor, SchemaResolveCtx, .work = args->work, .json = json,
                                              .node = child, .name = name, .size = size);
        if (found != CLI_JSON_NONE)
        {
            return found;
        }
    }
    return CLI_JSON_NONE;
}

// `target` read from `base` into `out`, sized for CLI_PATH_MAX_LEN: a URL as it is, and otherwise beside the
// base, a URL's or a file's, its `.` and `..` read
static void resolve_join(const SchemaResolveCtx *args)
{
    unsigned long long size = args->size;
    VerbaLinea line = {args->out_capacity, CLI_PATH_MAX_LEN, 0ULL};
    unsigned long long found = 0ULL;
    if (EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = args->target, .length_value = size,
                   .required = "://", .size = 3u, .at_pointer = &found))
    {
        mmgr_line_put_n(&line, args->target, size);
        (void)mmgr_line_finish(&line);
        return;
    }
    const int url =
        (cellul.find(&(CatenaFinitaCfg){
             .src = args->base, .cap = CLI_POOL_BYTES, .other = "://", .other_cap = CLI_POOL_BYTES}) != NULL);
    const char *const slash = EMBED_CALL(
        cli_text_byte.last, CliTextByteCfg, .text = args->base,
        .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = CLI_POOL_BYTES}), .byte = '/');
    const char *const back =
        url ? NULL
            : EMBED_CALL(cli_text_byte.last, CliTextByteCfg, .text = args->base,
                         .length_value = cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = CLI_POOL_BYTES}),
                         .byte = '\\');
    const char *const cut = ((back != NULL) && ((slash == NULL) || (back > slash))) ? back : slash;
    const char *rest = args->target;
    unsigned long long remainder_size = size;
    if (!url && EMBED_CALL(cli_text_size_prefix.starts, CliTextSizePrefixCfg, .text = args->target, .size = size,
                           .prefix = "file://"))
    {
        rest += 7;
        remainder_size -= 7u;
    }
    // The call reads the top from the first three bytes of the rest, with a terminator. The read stays inside the rest
    char head[4] = {0};
    memor.cpy(&(MemoriaCfg){.dst = head, .src = rest, .bytes = (remainder_size < 3u) ? remainder_size : 3u});
    const int absolute = !url && (EMBED_CALL(cli_path_internal.top, CliPathCtx, .path = head) != 0ULL);
    if (absolute)
    {
        mmgr_line_put_n(&line, rest, remainder_size);
        (void)mmgr_line_finish(&line);
        return;
    }
    const unsigned long long whole_base =
        url ? cellul.len(&(CatenaFinitaCfg){.src = args->base, .cap = CLI_POOL_BYTES}) : 0u;
    mmgr_line_put_n(&line, args->base, (cut != NULL) ? (unsigned long long)(cut - args->base) : whole_base);
    unsigned int parts = 0u;
    for (unsigned long long at = 0ULL; at < line.at; at += 1u)
    {
        parts += (args->out_capacity[at] == '/') ? 1u : 0u;
    }
    for (unsigned long long start = 0ULL; start <= remainder_size;)
    {
        const unsigned long long end =
            EMBED_CALL(cli_text_at_size_classes.to_any, CliTextAtSizeClassesCfg, .text = rest, .at = start,
                       .size = remainder_size, .set = url ? "/" : "/\\");
        const unsigned long long part = end - start;
        if ((part == 2u) && (memor.cmp(&(MemoriaCfg){.src = rest + start, .other = "..", .bytes = 2u}) == 0))
        {
            if (!url || (parts + 1u > 3u))
            {
                line.at = EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg,
                                     .text = args->out_capacity, .at = line.at, .set = "/\\");
                line.at -= (line.at > 0u) ? 1u : 0u;
                parts -= (parts > 0u) ? 1u : 0u;
            }
        }
        else if (!((part == 1u) && (rest[start] == '.')) && (url || (part > 0u)))
        {
            mmgr_line_put(&line, (url || (line.at > 0u)) ? "/" : "");
            mmgr_line_put_n(&line, rest + start, part);
            parts += 1u;
        }
        start = end + 1u;
    }
    (void)mmgr_line_finish(&line);
}

unsigned int cli_schema_resolve(const CliSchemaSizeCtx *args)
{
    unsigned long long hash = args->size;
    (void)EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = args->reference, .length_value = args->size,
                     .required = "#", .size = 1u, .at_pointer = &hash);
    VerbaLinea line = {args->key, CLI_PATH_MAX_LEN, 0ULL};
    if (hash == 0u)
    {
        mmgr_line_put(&line, args->base);
        (void)mmgr_line_finish(&line);
    }
    else
    {
        EMBED_CALL(resolve_join, SchemaResolveCtx, .work = args->work, .base = args->base, .target = args->reference,
                   .size = hash, .out_capacity = args->key);
    }
    const unsigned int doc = EMBED_CALL(cli_schema_store_internal.load, CliSchemaStoreCtx, .work = args->work,
                                        .store = args->store, .key_read = args->key);
    if (doc == CLI_SCHEMA_NONE)
    {
        return CLI_SCHEMA_NONE;
    }
    const char *const fragment = (hash < args->size) ? args->reference + hash + 1u : "";
    const unsigned long long fragment_size = (hash < args->size) ? args->size - hash - 1u : 0u;
    if (fragment_size == 0u)
    {
        return doc;
    }
    if (fragment[0] == '/')
    {
        VerbaLinea decoded = {args->work->texts.cli_schema_resolve_decoded,
                              sizeof(args->work->texts.cli_schema_resolve_decoded), 0ULL};
        EMBED_CALL(resolve_percent_decode, SchemaResolveCtx, .work = args->work, .text = fragment,
                   .size = fragment_size, .out = &decoded);
        const unsigned int found =
            EMBED_CALL(resolve_pointer, SchemaResolveCtx, .work = args->work, .json = &args->store->json, .node = doc,
                       .pointer = args->work->texts.cli_schema_resolve_decoded, .size = decoded.at);
        return (found != CLI_JSON_NONE) ? found : CLI_SCHEMA_NONE;
    }
    const unsigned int found =
        EMBED_CALL(resolve_anchor, SchemaResolveCtx, .work = args->work, .json = &args->store->json, .node = doc,
                   .name = fragment, .size = fragment_size);
    return (found != CLI_JSON_NONE) ? found : CLI_SCHEMA_NONE;
}

int cli_schema_on_get(const CliSchemaReadCtx *args)
{
    int *named = args->named;
    unsigned long long *from = args->from;
    unsigned long long *to = args->to;
    *named = 0;
    const CliSchemaNode *const root =
        (args->read->root != CLI_SCHEMA_NONE) ? &args->read->node[args->read->root] : NULL;
    for (unsigned int at = ((root != NULL) && (root->type == CLI_SCHEMA_OBJECT)) ? root->first : CLI_SCHEMA_NONE;
         at != CLI_SCHEMA_NONE; at = args->read->member[at].next)
    {
        const CliSchemaMember *const member = &args->read->member[at];
        if ((member->key_size != 7u) ||
            (memor.cmp(&(MemoriaCfg){.src = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx,
                                                       .work = args->work, .read = args->read, .at = member->key_at),
                                     .other = "$schema",
                                     .bytes = 7u}) != 0))
        {
            continue;
        }
        const CliSchemaNode *const value = (member->value != CLI_SCHEMA_NONE) ? &args->read->node[member->value] : NULL;
        if ((value == NULL) || (value->type != CLI_SCHEMA_TEXT))
        {
            break;
        }
        const char *const text = EMBED_CALL(cli_schema_read_at_internal.text, CliSchemaReadAtCtx, .work = args->work,
                                            .read = args->read, .at = value->text_at);
        unsigned long long found = 0ULL;
        if (EMBED_CALL(cli_text_size_at.find, CliTextSizeAtCfg, .text = text, .length_value = value->text_size,
                       .required = "://", .size = 3u, .at_pointer = &found) &&
            !EMBED_CALL(cli_text_size_prefix.starts, CliTextSizePrefixCfg, .text = text, .size = value->text_size,
                        .prefix = "file://"))
        {
            VerbaLinea line = {args->key, CLI_PATH_MAX_LEN, 0ULL};
            mmgr_line_put_n(&line, text, value->text_size);
            (void)mmgr_line_finish(&line);
        }
        else
        {
            EMBED_CALL(resolve_join, SchemaResolveCtx, .work = args->work, .base = args->path, .target = text,
                       .size = value->text_size, .out_capacity = args->key);
        }
        *named = 1;
        *from = value->from;
        *to = value->to;
        return 1;
    }
    const char *name = args->path;
    const unsigned long long name_end =
        EMBED_CALL(cli_text_at_size_classes.back_any, CliTextAtSizeClassesCfg, .text = args->path,
                   .at = cellul.len(&(CatenaFinitaCfg){.src = args->path, .cap = CLI_POOL_BYTES}), .set = "/\\");
    name = (name_end != 0ULL) ? (args->path + name_end) : name;
    for (unsigned int at = 0u; at < 8u; at += 1u)
    {
        int same = (cellul.len(&(CatenaFinitaCfg){.src = s_known[at][0], .cap = CLI_POOL_BYTES}) ==
                    cellul.len(&(CatenaFinitaCfg){.src = name, .cap = CLI_POOL_BYTES}));
        same =
            same && cellul.eq(&(CatenaFinitaCfg){.src = name, .other = s_known[at][0], .cap = CLI_POOL_BYTES, .ci = 1});
        if (same)
        {
            VerbaLinea line = {args->key, CLI_PATH_MAX_LEN, 0ULL};
            mmgr_line_put(&line, s_known[at][1]);
            (void)mmgr_line_finish(&line);
            return 1;
        }
    }
    return 0;
}
