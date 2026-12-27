// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree.c: a JSON tree read from its text, its nodes made, found, put, taken out, copied and compared
#include "json_tree.h"
#include "../messages/messages.h"
#include "../text.h"

// no key: a node that is no object's member
#define JSON_NO_KEY 0xffffffffffffffffULL

void json_tree_json_begin(const JsonTreeNodeNodeCfg *args)
{
    JsonTreeJsonNode *node = args->node_json_node_pointer;
    unsigned int nodes_max = args->nodes_max;
    char *text = args->text_out;
    unsigned long long text_max = args->text_max;
    args->json->node = node;
    args->json->nodes = 0u;
    args->json->nodes_max = nodes_max;
    args->json->text = text;
    args->json->used = 0ULL;
    args->json->text_max = text_max;
    args->json->full = 0;
}

typedef struct
{
    Json *json;
    const char *text;
    unsigned long long length;
    const Json *json_read;
    unsigned int parent;
    const char *name;
    unsigned int *before;
    unsigned int value;
    unsigned int object;
    unsigned long long key;
    const CfgJsonToken *tokens;
    unsigned int token;
} JsonTreeCtx;
// `length` bytes of `text` stored among the tree's texts, a NUL after them: where they start, or 0 where they do not
// fit
EMBED_INLINE unsigned long long json_tree_text_store(const JsonTreeCtx *args)
{
    Json *json = args->json;
    const char *text = args->text;
    if (!EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = json, .nodes = 0u,
                    .text_u64 = args->length + 1ULL))
    {
        return 0ULL;
    }
    const unsigned long long at = json->used;
    memor.cpy(&(MemoriaCfg){.dst = json->text + at, .src = text, .bytes = args->length});
    json->text[at + args->length] = '\0';
    json->used += args->length + 1ULL;
    return at;
}

unsigned int json_tree_json_init(const JsonTreeTypeCfg *args)
{
    if (!EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = args->json, .nodes = 1u, .text_u64 = 0ULL))
    {
        return JSON_NONE;
    }
    const unsigned int made = args->json->nodes;
    const JsonTreeJsonNode node = {args->type, JSON_NO_KEY, 0ULL, 0ULL, JSON_NONE, JSON_NONE, JSON_NONE, 0u};
    args->json->node[made] = node;
    args->json->nodes += 1u;
    return made;
}

unsigned int json_tree_json_string_init(const JsonTreeTextLengthTypeCfg *args)
{
    const char *text = args->text;
    unsigned long long length = args->length;
    const unsigned int made =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json, .type = CFG_JSON_STRING);
    if (made != JSON_NONE)
    {
        args->json->node[made].text =
            EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = args->json, .text = text, .length = length);
        args->json->node[made].length = args->json->full ? 0ULL : length;
    }
    return made;
}

unsigned int json_tree_json_number_init(const JsonTreeTextLengthTypeCfg *args)
{
    const char *text = args->text;
    const unsigned int made =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json, .type = CFG_JSON_NUMBER);
    if (made != JSON_NONE)
    {
        const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES});
        args->json->node[made].text =
            EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = args->json, .text = text, .length = length);
        args->json->node[made].length = args->json->full ? 0ULL : length;
    }
    return made;
}

// the child of `parent` whose key is `name`, and the child before it into `before`, JSON_NONE where it is first
EMBED_INLINE unsigned int json_tree_on_key(const JsonTreeCtx *args)
{
    unsigned int *before = args->before;
    *before = JSON_NONE;
    if ((args->parent == JSON_NONE) || (args->json_read->node[args->parent].type != CFG_JSON_OBJECT))
    {
        return JSON_NONE;
    }
    for (unsigned int child = args->json_read->node[args->parent].first; child != JSON_NONE;
         child = args->json_read->node[child].next)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->json_read->text + args->json_read->node[child].key,
                                         .other = args->name,
                                         .cap = POOL_BYTES}))
        {
            return child;
        }
        *before = child;
    }
    return JSON_NONE;
}

unsigned int json_tree_json_member(const JsonTreeObjectCfg *args)
{
    unsigned int before = JSON_NONE;
    return EMBED_CALL(json_tree_on_key, JsonTreeCtx, .json_read = args->json_read, .parent = args->object,
                      .name = args->name, .before = &before);
}

unsigned int json_tree_json_item(const JsonTreeArrayIndexCfg *args)
{
    if ((args->array == JSON_NONE) || (args->json_read->node[args->array].type != CFG_JSON_ARRAY))
    {
        return JSON_NONE;
    }
    unsigned int child = args->json_read->node[args->array].first;
    for (unsigned int at = 0u; (child != JSON_NONE) && (at < args->index); at += 1u)
    {
        child = args->json_read->node[child].next;
    }
    return child;
}

const char *json_tree_json_string(const JsonTreeNodeLengthCfg *args)
{
    unsigned long long *length = args->length_pointer;
    if ((args->node == JSON_NONE) || (args->json_read->node[args->node].type != CFG_JSON_STRING))
    {
        return EMBED_NULL;
    }
    if (length != EMBED_NULL)
    {
        *length = args->json_read->node[args->node].length;
    }
    return args->json_read->text + args->json_read->node[args->node].text;
}

int json_tree_json_is(const JsonTreeNodeTypeCfg *args)
{
    return (args->node != JSON_NONE) && (args->json_read->node[args->node].type == args->type);
}

// `value` put after the last child of `parent`
EMBED_INLINE void append_last(const JsonTreeCtx *args)
{
    JsonTreeJsonNode *const node = &args->json->node[args->parent];
    args->json->node[args->value].next = JSON_NONE;
    if (node->last == JSON_NONE)
    {
        node->first = args->value;
    }
    else
    {
        args->json->node[node->last].next = args->value;
    }
    node->last = args->value;
    node->count += 1u;
}

// `value` put as the member of `object` whose key starts at `key` in the tree's texts
EMBED_INLINE void append_key(const JsonTreeCtx *args)
{
    unsigned long long key = args->key;
    if ((args->object == JSON_NONE) || (args->value == JSON_NONE) ||
        (args->json->node[args->object].type != CFG_JSON_OBJECT))
    {
        return;
    }
    unsigned int before = JSON_NONE;
    const unsigned int had = EMBED_CALL(json_tree_on_key, JsonTreeCtx, .json_read = args->json, .parent = args->object,
                                        .name = args->json->text + key, .before = &before);
    args->json->node[args->value].key = key;
    if (had == JSON_NONE)
    {
        EMBED_CALL(append_last, JsonTreeCtx, .json = args->json, .parent = args->object, .value = args->value);
        return;
    }
    args->json->node[args->value].next = args->json->node[had].next;
    if (before == JSON_NONE)
    {
        args->json->node[args->object].first = args->value;
    }
    else
    {
        args->json->node[before].next = args->value;
    }
    if (args->json->node[args->object].last == had)
    {
        args->json->node[args->object].last = args->value;
    }
}

void json_tree_json_set(const JsonTreeObjectNameCfg *args)
{
    unsigned int before = JSON_NONE;
    const unsigned int had = EMBED_CALL(json_tree_on_key, JsonTreeCtx, .json_read = args->json, .parent = args->object,
                                        .name = args->name, .before = &before);
    const unsigned long long key =
        (had != JSON_NONE) ? args->json->node[had].key
                           : EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = args->json, .text = args->name,
                                        .length = cellul.len(&(CatenaFinitaCfg){.src = args->name, .cap = POOL_BYTES}));
    if (!args->json->full)
    {
        EMBED_CALL(append_key, JsonTreeCtx, .json = args->json, .object = args->object, .key = key,
                   .value = args->value);
    }
}

void json_tree_json_remove(const JsonTreeObjectNameCfg *args)
{
    unsigned int before = JSON_NONE;
    const unsigned int had = EMBED_CALL(json_tree_on_key, JsonTreeCtx, .json_read = args->json, .parent = args->object,
                                        .name = args->name, .before = &before);
    if (had == JSON_NONE)
    {
        return;
    }
    if (before == JSON_NONE)
    {
        args->json->node[args->object].first = args->json->node[had].next;
    }
    else
    {
        args->json->node[before].next = args->json->node[had].next;
    }
    if (args->json->node[args->object].last == had)
    {
        args->json->node[args->object].last = before;
    }
    args->json->node[args->object].count -= 1u;
}

void json_tree_json_append(const JsonTreeArrayCfg *args)
{
    if ((args->array != JSON_NONE) && (args->value != JSON_NONE) &&
        (args->json->node[args->array].type == CFG_JSON_ARRAY))
    {
        args->json->node[args->value].key = JSON_NO_KEY;
        EMBED_CALL(append_last, JsonTreeCtx, .json = args->json, .parent = args->array, .value = args->value);
    }
}

void json_tree_json_sort(const JsonTreeObjectNameCfg *args)
{
    if (!EMBED_CALL(json_tree_node_type.json_is, JsonTreeNodeTypeCfg, .json_read = args->json, .node = args->object,
                    .type = CFG_JSON_OBJECT))
    {
        return;
    }
    // each member taken off the list in turn and put back in its place by key, a list sorted in order
    unsigned int sorted = JSON_NONE;
    unsigned int child = args->json->node[args->object].first;
    while (child != JSON_NONE)
    {
        const unsigned int next = args->json->node[child].next;
        const char *const key = args->json->text + args->json->node[child].key;
        if ((sorted == JSON_NONE) || (EMBED_CALL(text_size_one.order, TextSizeOneCfg, .one = key,
                                                 .other_pointer = args->json->text + args->json->node[sorted].key) < 0))
        {
            args->json->node[child].next = sorted;
            sorted = child;
        }
        else
        {
            unsigned int before = sorted;
            while ((args->json->node[before].next != JSON_NONE) &&
                   (EMBED_CALL(text_size_one.order, TextSizeOneCfg,
                               .one = args->json->text + args->json->node[args->json->node[before].next].key,
                               .other_pointer = key) <= 0))
            {
                before = args->json->node[before].next;
            }
            args->json->node[child].next = args->json->node[before].next;
            args->json->node[before].next = child;
        }
        child = next;
    }
    args->json->node[args->object].first = sorted;
    unsigned int last = sorted;
    while ((last != JSON_NONE) && (args->json->node[last].next != JSON_NONE))
    {
        last = args->json->node[last].next;
    }
    args->json->node[args->object].last = last;
}

unsigned int json_tree_json_copy(const JsonTreeCfg *args)
{
    if (args->node == JSON_NONE)
    {
        return JSON_NONE;
    }
    const unsigned int made = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->json,
                                         .type = args->json->node[args->node].type);
    if (made == JSON_NONE)
    {
        return made;
    }
    // a stored text does not change. Thus the copy and the node share one text
    args->json->node[made].text = args->json->node[args->node].text;
    args->json->node[made].length = args->json->node[args->node].length;
    for (unsigned int child = args->json->node[args->node].first; child != JSON_NONE;
         child = args->json->node[child].next)
    {
        const unsigned int copied = EMBED_CALL(json_tree.json_copy, JsonTreeCfg, .json = args->json, .node = child);
        if (copied == JSON_NONE)
        {
            return JSON_NONE;
        }
        EMBED_CALL(append_last, JsonTreeCtx, .json = args->json, .parent = made, .value = copied);
        args->json->node[copied].key = args->json->node[child].key;
    }
    return made;
}

unsigned int json_tree_json_copy_from(const JsonTreeNodeCfg *args)
{
    if (args->node == JSON_NONE)
    {
        return JSON_NONE;
    }
    const JsonTreeJsonNode *const src_node = &args->from->node[args->node];
    const unsigned int made =
        EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = args->to, .type = src_node->type);
    if (made == JSON_NONE)
    {
        return made;
    }
    if ((src_node->type == CFG_JSON_STRING) || (src_node->type == CFG_JSON_NUMBER))
    {
        args->to->node[made].text = EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = args->to,
                                               .text = args->from->text + src_node->text, .length = src_node->length);
        args->to->node[made].length = args->to->full ? 0ULL : src_node->length;
    }
    for (unsigned int child = src_node->first; child != JSON_NONE; child = args->from->node[child].next)
    {
        const unsigned int copied = EMBED_CALL(json_tree_node.json_copy_from, JsonTreeNodeCfg, .to = args->to,
                                               .from = args->from, .node = child);
        if (copied == JSON_NONE)
        {
            return JSON_NONE;
        }
        if (src_node->type == CFG_JSON_OBJECT)
        {
            const char *const key = args->from->text + args->from->node[child].key;
            const unsigned long long at =
                EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = args->to, .text = key,
                           .length = cellul.len(&(CatenaFinitaCfg){.src = key, .cap = POOL_BYTES}));
            if (args->to->full)
            {
                return JSON_NONE;
            }
            EMBED_CALL(append_key, JsonTreeCtx, .json = args->to, .object = made, .key = at, .value = copied);
        }
        else
        {
            EMBED_CALL(append_last, JsonTreeCtx, .json = args->to, .parent = made, .value = copied);
        }
    }
    return made;
}

int json_tree_json_same(const JsonTreeOneCfg *args)
{
    unsigned int other = args->other;
    if ((args->one == JSON_NONE) || (other == JSON_NONE))
    {
        return args->one == other;
    }
    const JsonTreeJsonNode *const left = &args->json_read->node[args->one];
    const JsonTreeJsonNode *const right = &args->other_json->node[other];
    if ((left->type != right->type) || (left->count != right->count))
    {
        return 0;
    }
    if ((left->type == CFG_JSON_STRING) || (left->type == CFG_JSON_NUMBER))
    {
        return (left->length == right->length) &&
               (memor.cmp(&(MemoriaCfg){.src = args->json_read->text + left->text,
                                        .other = args->other_json->text + right->text,
                                        .bytes = left->length}) == 0);
    }
    unsigned int pair = right->first;
    for (unsigned int child = left->first; child != JSON_NONE; child = args->json_read->node[child].next)
    {
        const unsigned int match =
            (left->type == CFG_JSON_OBJECT)
                ? EMBED_CALL(json_tree_object.json_member, JsonTreeObjectCfg, .json_read = args->other_json,
                             .object = other, .name = args->json_read->text + args->json_read->node[child].key)
                : pair;
        if (!EMBED_CALL(json_tree_one.json_same, JsonTreeOneCfg, .json_read = args->json_read, .one = child,
                        .other_json = args->other_json, .other = match))
        {
            return 0;
        }
        pair = (pair != JSON_NONE) ? args->other_json->node[pair].next : pair;
    }
    return 1;
}

// the value at token `token` of `text` made a node, all under it with it
static unsigned int convert(const JsonTreeCtx *args)
{
    Json *json = args->json;
    const char *text = args->text;
    const CfgJsonToken *const at = &args->tokens[args->token];
    const unsigned int made = EMBED_CALL(json_tree_type.json_init, JsonTreeTypeCfg, .json = json, .type = at->type);
    if (made == JSON_NONE)
    {
        return made;
    }
    switch (at->type)
    {
    case CFG_JSON_STRING: {
        // a string's characters as stored are at max its characters as written
        if (!EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg, .json = json, .nodes = 0u,
                        .text_u64 = (unsigned long long)(at->end - at->start) + 1ULL))
        {
            return JSON_NONE;
        }
        const unsigned long long capacity = json->text_max - json->used;
        if (!cfg_json_string(text, at, json->text + json->used, (embed_word)capacity))
        {
            json->full = 1;
            return JSON_NONE;
        }
        const unsigned long long length =
            cellul.len(&(CatenaFinitaCfg){.src = json->text + json->used, .cap = POOL_BYTES});
        json->node[made].text = json->used;
        json->node[made].length = length;
        json->used += length + 1ULL;
        break;
    }
    case CFG_JSON_NUMBER: {
        json->node[made].text = EMBED_CALL(json_tree_text_store, JsonTreeCtx, .json = json, .text = text + at->start,
                                           .length = at->end - at->start);
        json->node[made].length = at->end - at->start;
        break;
    }
    case CFG_JSON_OBJECT: {
        unsigned int key = args->token + 1u;
        for (unsigned int member = 0u; member < at->count; member += 1u)
        {
            const unsigned int value =
                EMBED_CALL(convert, JsonTreeCtx, .json = json, .text = text, .tokens = args->tokens, .token = key + 1u);
            const unsigned int named =
                EMBED_CALL(convert, JsonTreeCtx, .json = json, .text = text, .tokens = args->tokens, .token = key);
            if ((value == JSON_NONE) || (named == JSON_NONE))
            {
                return JSON_NONE;
            }
            // the key's node is for its text alone, and the call lets it go
            EMBED_CALL(append_key, JsonTreeCtx, .json = json, .object = made, .key = json->node[named].text,
                       .value = value);
            json->nodes -= (named == (json->nodes - 1u)) ? 1u : 0u;
            key = args->tokens[key + 1u].next;
        }
        break;
    }
    case CFG_JSON_ARRAY: {
        unsigned int item = args->token + 1u;
        for (unsigned int each = 0u; each < at->count; each += 1u)
        {
            const unsigned int value =
                EMBED_CALL(convert, JsonTreeCtx, .json = json, .text = text, .tokens = args->tokens, .token = item);
            if (value == JSON_NONE)
            {
                return JSON_NONE;
            }
            EMBED_CALL(append_last, JsonTreeCtx, .json = json, .parent = made, .value = value);
            item = args->tokens[item].next;
        }
        break;
    }
    default: {
        break;
    }
    }
    return made;
}

unsigned int json_tree_json_read(const JsonTreeTextSizeTokensCfg *args)
{
    CfgJsonParse parse = {0u, 0u, 0u, EMBED_NULL};
    if (!cfg_json_parse_metadata(args->text, (embed_word)args->size, args->tokens, args->tokens_max, &parse))
    {
        command_line_message_put(
            &(MessageCfg){.id = "json-tree.line-column",
                          .out = args->err_msg,
                          .names = (const char *const[]){"reason"},
                          .values = (const char *const[]){(parse.reason != EMBED_NULL)
                                                              ? parse.reason
                                                              : command_line_message("devcontainer-plan.not-json")},
                          .count = 1u,
                          .number_names = (const char *const[]){"line", "column"},
                          .numbers = (const unsigned long long[]){(unsigned long long)(parse.line),
                                                                  (unsigned long long)(parse.column)},
                          .number_count = 2u});
        return JSON_NONE;
    }
    const unsigned int root =
        EMBED_CALL(convert, JsonTreeCtx, .json = args->json, .text = args->text, .tokens = args->tokens, .token = 0u);
    if ((root == JSON_NONE) || args->json->full)
    {
        mmgr_line_put(args->err_msg, command_line_message("json-tree.contains-more-than-tree"));
        return JSON_NONE;
    }
    return root;
}
