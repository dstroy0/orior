// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree.h: JSON values as a tree that the command line reads, changes and writes (json_tree.c, json_tree_write.c).
// An object stores its members in the order of their puts, one to a key, and a key put again takes the place it had.
// The call stores every node and every text of a tree in the storage that its caller passes it. Thus a make, a read and
// a write of a tree take no allocation.
#ifndef JSON_TREE_H
#define JSON_TREE_H
#include "../../base/pool/pool.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "../../program/command_line/command_line_base.h"
#include "embed_dispatch_layout.h"
#include "json_tree_calls.h"

// no node: a member or item not found, or a tree too full to make one
#define JSON_NONE 0xffffffffu

// a tree made empty over `node`, sized for `nodes_max`, and `text`, sized for `text_max`
void json_tree_json_begin(const JsonTreeNodeNodeCfg *args);
// the JSON `size` bytes of `text` contain read into the tree, `tokens` sized for `tokens_max` of them: its root, or
// JSON_NONE with why given
unsigned int json_tree_json_read(const JsonTreeTextSizeTokensCfg *args);
// the tokens that cfg_json makes of `size` bytes of `text`, counted without the make. The count is exact where the text
// is JSON. Where it is not, the read then refuses the count (json_allocated.c)
unsigned int json_tree_json_tokens_count(const JsonTreeTextCfg *args);
// a tree made empty in a cell of the call's own, on the temporary tier, sized for `nodes_max` nodes and `text_max`
// bytes of texts. 1, or 0 with the cell refused and reported, and the tree with nothing in it.
//
// Every take below counts the tree's cell to `owner`. The tree goes back for the owner that its cell counts to. A tree
// that outlives the call goes into the store with json_tree_json_stored
int json_tree_json_reserve(const JsonTreeNodesMaxCfg *args);
// room on the tree for `nodes` nodes and `text` bytes more. 1, or 0 with the tree full
int json_tree_json_capacity(const JsonTreeNodesCfg *args);
// a tree emptied, with its capacity kept
void json_tree_json_clear(const JsonTreeCfg *args);
// `size` bytes of `text` read into a tree in a cell of the call's own, sized to the tokens they contain and to their
// bytes. It keeps `nodes_more` nodes and `text_more` bytes over for what comes after. Its root, or JSON_NONE with
// why
unsigned int json_tree_json_alloc(const JsonTreeTextSizeErrMsgCfg *args);

struct JsonTreeTextSizeErrMsgCfg
{
    Json *json;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
    const CellOwner *owner;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct JsonTreeTextSizeTokensCfg
{
    Json *json;
    const char *text;
    unsigned long long size;
    CfgJsonToken *tokens;
    unsigned int tokens_max;
    VerbaLinea *err_msg;
};

struct JsonTreeNodeNodeCfg
{
    Json *json;
    JsonTreeJsonNode *node_json_node_pointer;
    unsigned int nodes_max;
    char *text_out;
    unsigned long long text_max;
};

struct JsonTreeNodesMaxCfg
{
    Json *json;
    unsigned int nodes_max;
    unsigned long long text_max;
    const CellOwner *owner;
};

struct JsonTreeNodesCfg
{
    Json *json;
    unsigned int nodes;
    unsigned long long text_u64;
};

typedef struct
{
    void (*json_begin)(const JsonTreeNodeNodeCfg *args);
} JsonTreeNodeNodeNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeNodeNs, json_begin);
EMBED_TABLE_STORAGE JsonTreeNodeNodeNs json_tree_node_node EMBED_UNUSED = {
    .json_begin = json_tree_json_begin,
};

typedef struct
{
    unsigned int (*json_read)(const JsonTreeTextSizeTokensCfg *args);
} JsonTreeTextSizeTokensNs;
EMBED_TABLE_LAYOUT(JsonTreeTextSizeTokensNs, json_read);
EMBED_TABLE_STORAGE JsonTreeTextSizeTokensNs json_tree_text_size_tokens EMBED_UNUSED = {
    .json_read = json_tree_json_read,
};

typedef struct
{
    unsigned int (*json_tokens_count)(const JsonTreeTextCfg *args);
    int (*json_compact)(const JsonTreeTextCfg *args);
} JsonTreeTextNs;
EMBED_TABLE_LAYOUT(JsonTreeTextNs, json_tokens_count, json_compact);
EMBED_TABLE_STORAGE JsonTreeTextNs json_tree_text EMBED_UNUSED = {
    .json_tokens_count = json_tree_json_tokens_count,
    .json_compact = json_tree_json_compact,
};

typedef struct
{
    int (*json_reserve)(const JsonTreeNodesMaxCfg *args);
} JsonTreeNodesMaxNs;
EMBED_TABLE_LAYOUT(JsonTreeNodesMaxNs, json_reserve);
EMBED_TABLE_STORAGE JsonTreeNodesMaxNs json_tree_nodes_max EMBED_UNUSED = {
    .json_reserve = json_tree_json_reserve,
};

typedef struct
{
    int (*json_stored)(const JsonTreeStoredCfg *args);
    int (*json_pinned)(const JsonTreeStoredCfg *args);
} JsonTreeStoredNs;
EMBED_TABLE_LAYOUT(JsonTreeStoredNs, json_stored, json_pinned);
EMBED_TABLE_STORAGE JsonTreeStoredNs json_tree_stored EMBED_UNUSED = {
    .json_stored = json_tree_json_stored,
    .json_pinned = json_tree_json_pinned,
};

typedef struct
{
    int (*json_capacity)(const JsonTreeNodesCfg *args);
} JsonTreeNodesNs;
EMBED_TABLE_LAYOUT(JsonTreeNodesNs, json_capacity);
EMBED_TABLE_STORAGE JsonTreeNodesNs json_tree_nodes EMBED_UNUSED = {
    .json_capacity = json_tree_json_capacity,
};

typedef struct
{
    void (*json_clear)(const JsonTreeCfg *args);
    unsigned int (*json_copy)(const JsonTreeCfg *args);
} JsonTreeNs;
EMBED_TABLE_LAYOUT(JsonTreeNs, json_clear, json_copy);
EMBED_TABLE_STORAGE JsonTreeNs json_tree EMBED_UNUSED = {
    .json_clear = json_tree_json_clear,
    .json_copy = json_tree_json_copy,
};

typedef struct
{
    unsigned int (*json_alloc)(const JsonTreeTextSizeErrMsgCfg *args);
} JsonTreeTextSizeErrMsgNs;
EMBED_TABLE_LAYOUT(JsonTreeTextSizeErrMsgNs, json_alloc);
EMBED_TABLE_STORAGE JsonTreeTextSizeErrMsgNs json_tree_text_size_err_msg EMBED_UNUSED = {
    .json_alloc = json_tree_json_alloc,
};

typedef struct
{
    void (*json_extent)(const JsonTreeNodeNodesCfg *args);
} JsonTreeNodeNodesNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeNodesNs, json_extent);
EMBED_TABLE_STORAGE JsonTreeNodeNodesNs json_tree_node_nodes EMBED_UNUSED = {
    .json_extent = json_tree_json_extent,
};

typedef struct
{
    unsigned int (*json_file_alloc)(const JsonTreeErrMsgCfg *args);
} JsonTreeErrMsgNs;
EMBED_TABLE_LAYOUT(JsonTreeErrMsgNs, json_file_alloc);
EMBED_TABLE_STORAGE JsonTreeErrMsgNs json_tree_err_msg EMBED_UNUSED = {
    .json_file_alloc = json_tree_json_file_alloc,
};

typedef struct
{
    unsigned int (*json_init)(const JsonTreeTypeCfg *args);
} JsonTreeTypeNs;
EMBED_TABLE_LAYOUT(JsonTreeTypeNs, json_init);
EMBED_TABLE_STORAGE JsonTreeTypeNs json_tree_type EMBED_UNUSED = {
    .json_init = json_tree_json_init,
};

typedef struct
{
    unsigned int (*json_string_init)(const JsonTreeTextLengthTypeCfg *args);
    unsigned int (*json_number_init)(const JsonTreeTextLengthTypeCfg *args);
} JsonTreeTextLengthTypeNs;
EMBED_TABLE_LAYOUT(JsonTreeTextLengthTypeNs, json_string_init, json_number_init);
EMBED_TABLE_STORAGE JsonTreeTextLengthTypeNs json_tree_text_length_type EMBED_UNUSED = {
    .json_string_init = json_tree_json_string_init,
    .json_number_init = json_tree_json_number_init,
};

typedef struct
{
    unsigned int (*json_member)(const JsonTreeObjectCfg *args);
} JsonTreeObjectNs;
EMBED_TABLE_LAYOUT(JsonTreeObjectNs, json_member);
EMBED_TABLE_STORAGE JsonTreeObjectNs json_tree_object EMBED_UNUSED = {
    .json_member = json_tree_json_member,
};

typedef struct
{
    unsigned int (*json_item)(const JsonTreeArrayIndexCfg *args);
} JsonTreeArrayIndexNs;
EMBED_TABLE_LAYOUT(JsonTreeArrayIndexNs, json_item);
EMBED_TABLE_STORAGE JsonTreeArrayIndexNs json_tree_array_index EMBED_UNUSED = {
    .json_item = json_tree_json_item,
};

typedef struct
{
    const char *(*json_string)(const JsonTreeNodeLengthCfg *args);
} JsonTreeNodeLengthNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeLengthNs, json_string);
EMBED_TABLE_STORAGE JsonTreeNodeLengthNs json_tree_node_length EMBED_UNUSED = {
    .json_string = json_tree_json_string,
};

typedef struct
{
    int (*json_is)(const JsonTreeNodeTypeCfg *args);
} JsonTreeNodeTypeNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeTypeNs, json_is);
EMBED_TABLE_STORAGE JsonTreeNodeTypeNs json_tree_node_type EMBED_UNUSED = {
    .json_is = json_tree_json_is,
};

typedef struct
{
    void (*json_set)(const JsonTreeObjectNameCfg *args);
    void (*json_remove)(const JsonTreeObjectNameCfg *args);
    void (*json_sort)(const JsonTreeObjectNameCfg *args);
} JsonTreeObjectNameNs;
EMBED_TABLE_LAYOUT(JsonTreeObjectNameNs, json_set, json_remove, json_sort);
EMBED_TABLE_STORAGE JsonTreeObjectNameNs json_tree_object_name EMBED_UNUSED = {
    .json_set = json_tree_json_set,
    .json_remove = json_tree_json_remove,
    .json_sort = json_tree_json_sort,
};

typedef struct
{
    void (*json_append)(const JsonTreeArrayCfg *args);
} JsonTreeArrayNs;
EMBED_TABLE_LAYOUT(JsonTreeArrayNs, json_append);
EMBED_TABLE_STORAGE JsonTreeArrayNs json_tree_array EMBED_UNUSED = {
    .json_append = json_tree_json_append,
};

typedef struct
{
    unsigned int (*json_copy_from)(const JsonTreeNodeCfg *args);
} JsonTreeNodeNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeNs, json_copy_from);
EMBED_TABLE_STORAGE JsonTreeNodeNs json_tree_node EMBED_UNUSED = {
    .json_copy_from = json_tree_json_copy_from,
};

typedef struct
{
    int (*json_same)(const JsonTreeOneCfg *args);
} JsonTreeOneNs;
EMBED_TABLE_LAYOUT(JsonTreeOneNs, json_same);
EMBED_TABLE_STORAGE JsonTreeOneNs json_tree_one EMBED_UNUSED = {
    .json_same = json_tree_json_same,
};

typedef struct
{
    void (*json_write)(const JsonTreeNodeOutCfg *args);
    unsigned long long (*json_write_capacity)(const JsonTreeNodeOutCfg *args);
    unsigned long long (*json_pretty_capacity)(const JsonTreeNodeOutCfg *args);
} JsonTreeNodeOutNs;
EMBED_TABLE_LAYOUT(JsonTreeNodeOutNs, json_write, json_write_capacity, json_pretty_capacity);
EMBED_TABLE_STORAGE JsonTreeNodeOutNs json_tree_node_out EMBED_UNUSED = {
    .json_write = json_tree_json_write,
    .json_write_capacity = json_tree_json_write_capacity,
    .json_pretty_capacity = json_tree_json_pretty_capacity,
};

typedef struct
{
    void (*json_quote)(const JsonTreeTextLengthCfg *args);
} JsonTreeTextLengthNs;
EMBED_TABLE_LAYOUT(JsonTreeTextLengthNs, json_quote);
EMBED_TABLE_STORAGE JsonTreeTextLengthNs json_tree_text_length EMBED_UNUSED = {
    .json_quote = json_tree_json_quote,
};

typedef struct
{
    void (*json_quoting_begin)(const JsonTreeOutCfg *args);
    void (*json_quoting_end)(const JsonTreeOutCfg *args);
} JsonTreeOutNs;
EMBED_TABLE_LAYOUT(JsonTreeOutNs, json_quoting_begin, json_quoting_end);
EMBED_TABLE_STORAGE JsonTreeOutNs json_tree_out EMBED_UNUSED = {
    .json_quoting_begin = json_tree_json_quoting_begin,
    .json_quoting_end = json_tree_json_quoting_end,
};

typedef struct
{
    unsigned long long (*lossy_character)(const JsonTreeLengthCfg *args);
} JsonTreeLengthNs;
EMBED_TABLE_LAYOUT(JsonTreeLengthNs, lossy_character);
EMBED_TABLE_STORAGE JsonTreeLengthNs json_tree_length EMBED_UNUSED = {
    .lossy_character = json_tree_lossy_character,
};

typedef struct
{
    void (*json_double)(const JsonTreeOutValueCfg *args);
} JsonTreeOutValueNs;
EMBED_TABLE_LAYOUT(JsonTreeOutValueNs, json_double);
EMBED_TABLE_STORAGE JsonTreeOutValueNs json_tree_out_value EMBED_UNUSED = {
    .json_double = json_tree_json_double,
};

typedef struct
{
    unsigned long long (*json_value_end)(const JsonTreeTextSizeCfg *args);
} JsonTreeTextSizeNs;
EMBED_TABLE_LAYOUT(JsonTreeTextSizeNs, json_value_end);
EMBED_TABLE_STORAGE JsonTreeTextSizeNs json_tree_text_size EMBED_UNUSED = {
    .json_value_end = json_tree_json_value_end,
};

typedef struct
{
    int (*utf8_valid)(const JsonTreeSizeCfg *args);
} JsonTreeSizeNs;
EMBED_TABLE_LAYOUT(JsonTreeSizeNs, utf8_valid);
EMBED_TABLE_STORAGE JsonTreeSizeNs json_tree_size EMBED_UNUSED = {
    .utf8_valid = json_tree_utf8_valid,
};

#endif
