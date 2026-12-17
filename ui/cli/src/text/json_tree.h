// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree.h: JSON values as a tree that the command line reads, changes and writes (json_tree.c, json_tree_write.c).
// An object stores its members in the order of their puts, one to a key, and a key put again takes the place it had.
// The call stores every node and every text of a tree in the storage that its caller passes it. Thus a make, a read and
// a write of a tree take no allocation.
#ifndef JSON_TREE_H
#define JSON_TREE_H
#include "../../../../includes/json_tree/json_tree_calls.h"
#include "../../../../includes/formats/cfg_json/cfg_json.h"
#include "../command_line/cli_internal.h"
#include "../../../../includes/pool/pool.h"
#include "embed_dispatch_layout.h"

// no node: a member or item not found, or a tree too full to make one
#define CLI_JSON_NONE 0xffffffffu

// a tree made empty over `node`, sized for `nodes_max`, and `text`, sized for `text_max`
void cli_json_begin(const CliJsonTreeNodeNodeCfg *args);
// the JSON `size` bytes of `text` contain read into the tree, `tokens` sized for `tokens_max` of them: its root, or
// CLI_JSON_NONE with why given
unsigned int cli_json_read(const CliJsonTreeTextSizeTokensCfg *args);
// the tokens that cfg_json makes of `size` bytes of `text`, counted without the make. The count is exact where the text
// is JSON. Where it is not, the read then refuses the count (json_allocated.c)
unsigned int cli_json_tokens_count(const CliJsonTreeTextCfg *args);
// a tree made empty in a cell of the call's own, on the temporary tier, sized for `nodes_max` nodes and `text_max`
// bytes of texts. 1, or 0 with the cell refused and reported, and the tree with nothing in it.
//
// Every take below counts the tree's cell to `owner`. The tree goes back for the owner that its cell counts to. A tree
// that outlives the call goes into the store with cli_json_stored
int cli_json_reserve(const CliJsonTreeNodesMaxCfg *args);
// room on the tree for `nodes` nodes and `text` bytes more. 1, or 0 with the tree full
int cli_json_capacity(const CliJsonTreeNodesCfg *args);
// a tree emptied, with its capacity kept
void cli_json_clear(const CliJsonTreeCfg *args);
// `size` bytes of `text` read into a tree in a cell of the call's own, sized to the tokens they contain and to their
// bytes. It keeps `nodes_more` nodes and `text_more` bytes over for what comes after. Its root, or CLI_JSON_NONE with
// why
unsigned int cli_json_alloc(const CliJsonTreeTextSizeErrMsgCfg *args);

struct CliJsonTreeTextSizeErrMsgCfg
{
    CliJson *json;
    const char *text;
    unsigned long long size;
    VerbaLinea *err_msg;
    const CellOwner *owner;
    unsigned int nodes_more;
    unsigned long long text_more;
};

struct CliJsonTreeTextSizeTokensCfg
{
    CliJson *json;
    const char *text;
    unsigned long long size;
    CfgJsonToken *tokens;
    unsigned int tokens_max;
    VerbaLinea *err_msg;
};

struct CliJsonTreeNodeNodeCfg
{
    CliJson *json;
    CliJsonNode *node_json_node_pointer;
    unsigned int nodes_max;
    char *text_out;
    unsigned long long text_max;
};

struct CliJsonTreeNodesMaxCfg
{
    CliJson *json;
    unsigned int nodes_max;
    unsigned long long text_max;
    const CellOwner *owner;
};

struct CliJsonTreeNodesCfg
{
    CliJson *json;
    unsigned int nodes;
    unsigned long long text_u64;
};

typedef struct
{
    void (*json_begin)(const CliJsonTreeNodeNodeCfg *args);
} CliJsonTreeNodeNodeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeNodeNs, json_begin);
EMBED_TABLE_STORAGE CliJsonTreeNodeNodeNs cli_json_tree_node_node EMBED_UNUSED = {
    .json_begin = cli_json_begin,
};

typedef struct
{
    unsigned int (*json_read)(const CliJsonTreeTextSizeTokensCfg *args);
} CliJsonTreeTextSizeTokensNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextSizeTokensNs, json_read);
EMBED_TABLE_STORAGE CliJsonTreeTextSizeTokensNs cli_json_tree_text_size_tokens EMBED_UNUSED = {
    .json_read = cli_json_read,
};

typedef struct
{
    unsigned int (*json_tokens_count)(const CliJsonTreeTextCfg *args);
    int (*json_compact)(const CliJsonTreeTextCfg *args);
} CliJsonTreeTextNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextNs, json_tokens_count, json_compact);
EMBED_TABLE_STORAGE CliJsonTreeTextNs cli_json_tree_text EMBED_UNUSED = {
    .json_tokens_count = cli_json_tokens_count,
    .json_compact = cli_json_compact,
};

typedef struct
{
    int (*json_reserve)(const CliJsonTreeNodesMaxCfg *args);
} CliJsonTreeNodesMaxNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodesMaxNs, json_reserve);
EMBED_TABLE_STORAGE CliJsonTreeNodesMaxNs cli_json_tree_nodes_max EMBED_UNUSED = {
    .json_reserve = cli_json_reserve,
};

typedef struct
{
    int (*json_stored)(const CliJsonTreeStoredCfg *args);
    int (*json_pinned)(const CliJsonTreeStoredCfg *args);
} CliJsonTreeStoredNs;
EMBED_TABLE_LAYOUT(CliJsonTreeStoredNs, json_stored, json_pinned);
EMBED_TABLE_STORAGE CliJsonTreeStoredNs cli_json_tree_stored EMBED_UNUSED = {
    .json_stored = cli_json_stored,
    .json_pinned = cli_json_pinned,
};

typedef struct
{
    int (*json_capacity)(const CliJsonTreeNodesCfg *args);
} CliJsonTreeNodesNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodesNs, json_capacity);
EMBED_TABLE_STORAGE CliJsonTreeNodesNs cli_json_tree_nodes EMBED_UNUSED = {
    .json_capacity = cli_json_capacity,
};

typedef struct
{
    void (*json_clear)(const CliJsonTreeCfg *args);
    unsigned int (*json_copy)(const CliJsonTreeCfg *args);
} CliJsonTreeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNs, json_clear, json_copy);
EMBED_TABLE_STORAGE CliJsonTreeNs cli_json_tree EMBED_UNUSED = {
    .json_clear = cli_json_clear,
    .json_copy = cli_json_copy,
};

typedef struct
{
    unsigned int (*json_alloc)(const CliJsonTreeTextSizeErrMsgCfg *args);
} CliJsonTreeTextSizeErrMsgNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextSizeErrMsgNs, json_alloc);
EMBED_TABLE_STORAGE CliJsonTreeTextSizeErrMsgNs cli_json_tree_text_size_err_msg EMBED_UNUSED = {
    .json_alloc = cli_json_alloc,
};

typedef struct
{
    void (*json_extent)(const CliJsonTreeNodeNodesCfg *args);
} CliJsonTreeNodeNodesNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeNodesNs, json_extent);
EMBED_TABLE_STORAGE CliJsonTreeNodeNodesNs cli_json_tree_node_nodes EMBED_UNUSED = {
    .json_extent = cli_json_extent,
};

typedef struct
{
    unsigned int (*json_file_alloc)(const CliJsonTreeErrMsgCfg *args);
} CliJsonTreeErrMsgNs;
EMBED_TABLE_LAYOUT(CliJsonTreeErrMsgNs, json_file_alloc);
EMBED_TABLE_STORAGE CliJsonTreeErrMsgNs cli_json_tree_err_msg EMBED_UNUSED = {
    .json_file_alloc = cli_json_file_alloc,
};

typedef struct
{
    unsigned int (*json_init)(const CliJsonTreeTypeCfg *args);
} CliJsonTreeTypeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTypeNs, json_init);
EMBED_TABLE_STORAGE CliJsonTreeTypeNs cli_json_tree_type EMBED_UNUSED = {
    .json_init = cli_json_init,
};

typedef struct
{
    unsigned int (*json_string_init)(const CliJsonTreeTextLengthTypeCfg *args);
    unsigned int (*json_number_init)(const CliJsonTreeTextLengthTypeCfg *args);
} CliJsonTreeTextLengthTypeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextLengthTypeNs, json_string_init, json_number_init);
EMBED_TABLE_STORAGE CliJsonTreeTextLengthTypeNs cli_json_tree_text_length_type EMBED_UNUSED = {
    .json_string_init = cli_json_string_init,
    .json_number_init = cli_json_number_init,
};

typedef struct
{
    unsigned int (*json_member)(const CliJsonTreeObjectCfg *args);
} CliJsonTreeObjectNs;
EMBED_TABLE_LAYOUT(CliJsonTreeObjectNs, json_member);
EMBED_TABLE_STORAGE CliJsonTreeObjectNs cli_json_tree_object EMBED_UNUSED = {
    .json_member = cli_json_member,
};

typedef struct
{
    unsigned int (*json_item)(const CliJsonTreeArrayIndexCfg *args);
} CliJsonTreeArrayIndexNs;
EMBED_TABLE_LAYOUT(CliJsonTreeArrayIndexNs, json_item);
EMBED_TABLE_STORAGE CliJsonTreeArrayIndexNs cli_json_tree_array_index EMBED_UNUSED = {
    .json_item = cli_json_item,
};

typedef struct
{
    const char *(*json_string)(const CliJsonTreeNodeLengthCfg *args);
} CliJsonTreeNodeLengthNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeLengthNs, json_string);
EMBED_TABLE_STORAGE CliJsonTreeNodeLengthNs cli_json_tree_node_length EMBED_UNUSED = {
    .json_string = cli_json_string,
};

typedef struct
{
    int (*json_is)(const CliJsonTreeNodeTypeCfg *args);
} CliJsonTreeNodeTypeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeTypeNs, json_is);
EMBED_TABLE_STORAGE CliJsonTreeNodeTypeNs cli_json_tree_node_type EMBED_UNUSED = {
    .json_is = cli_json_is,
};

typedef struct
{
    void (*json_set)(const CliJsonTreeObjectNameCfg *args);
    void (*json_remove)(const CliJsonTreeObjectNameCfg *args);
    void (*json_sort)(const CliJsonTreeObjectNameCfg *args);
} CliJsonTreeObjectNameNs;
EMBED_TABLE_LAYOUT(CliJsonTreeObjectNameNs, json_set, json_remove, json_sort);
EMBED_TABLE_STORAGE CliJsonTreeObjectNameNs cli_json_tree_object_name EMBED_UNUSED = {
    .json_set = cli_json_set,
    .json_remove = cli_json_remove,
    .json_sort = cli_json_sort,
};

typedef struct
{
    void (*json_append)(const CliJsonTreeArrayCfg *args);
} CliJsonTreeArrayNs;
EMBED_TABLE_LAYOUT(CliJsonTreeArrayNs, json_append);
EMBED_TABLE_STORAGE CliJsonTreeArrayNs cli_json_tree_array EMBED_UNUSED = {
    .json_append = cli_json_append,
};

typedef struct
{
    unsigned int (*json_copy_from)(const CliJsonTreeNodeCfg *args);
} CliJsonTreeNodeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeNs, json_copy_from);
EMBED_TABLE_STORAGE CliJsonTreeNodeNs cli_json_tree_node EMBED_UNUSED = {
    .json_copy_from = cli_json_copy_from,
};

typedef struct
{
    int (*json_same)(const CliJsonTreeOneCfg *args);
} CliJsonTreeOneNs;
EMBED_TABLE_LAYOUT(CliJsonTreeOneNs, json_same);
EMBED_TABLE_STORAGE CliJsonTreeOneNs cli_json_tree_one EMBED_UNUSED = {
    .json_same = cli_json_same,
};

typedef struct
{
    void (*json_write)(const CliJsonTreeNodeOutCfg *args);
    unsigned long long (*json_write_capacity)(const CliJsonTreeNodeOutCfg *args);
    unsigned long long (*json_pretty_capacity)(const CliJsonTreeNodeOutCfg *args);
} CliJsonTreeNodeOutNs;
EMBED_TABLE_LAYOUT(CliJsonTreeNodeOutNs, json_write, json_write_capacity, json_pretty_capacity);
EMBED_TABLE_STORAGE CliJsonTreeNodeOutNs cli_json_tree_node_out EMBED_UNUSED = {
    .json_write = cli_json_write,
    .json_write_capacity = cli_json_write_capacity,
    .json_pretty_capacity = cli_json_pretty_capacity,
};

typedef struct
{
    void (*json_quote)(const CliJsonTreeTextLengthCfg *args);
} CliJsonTreeTextLengthNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextLengthNs, json_quote);
EMBED_TABLE_STORAGE CliJsonTreeTextLengthNs cli_json_tree_text_length EMBED_UNUSED = {
    .json_quote = cli_json_quote,
};

typedef struct
{
    void (*json_quoting_begin)(const CliJsonTreeOutCfg *args);
    void (*json_quoting_end)(const CliJsonTreeOutCfg *args);
} CliJsonTreeOutNs;
EMBED_TABLE_LAYOUT(CliJsonTreeOutNs, json_quoting_begin, json_quoting_end);
EMBED_TABLE_STORAGE CliJsonTreeOutNs cli_json_tree_out EMBED_UNUSED = {
    .json_quoting_begin = cli_json_quoting_begin,
    .json_quoting_end = cli_json_quoting_end,
};

typedef struct
{
    unsigned long long (*lossy_character)(const CliJsonTreeLengthCfg *args);
} CliJsonTreeLengthNs;
EMBED_TABLE_LAYOUT(CliJsonTreeLengthNs, lossy_character);
EMBED_TABLE_STORAGE CliJsonTreeLengthNs cli_json_tree_length EMBED_UNUSED = {
    .lossy_character = cli_lossy_character,
};

typedef struct
{
    void (*json_double)(const CliJsonTreeOutValueCfg *args);
} CliJsonTreeOutValueNs;
EMBED_TABLE_LAYOUT(CliJsonTreeOutValueNs, json_double);
EMBED_TABLE_STORAGE CliJsonTreeOutValueNs cli_json_tree_out_value EMBED_UNUSED = {
    .json_double = cli_json_double,
};

typedef struct
{
    unsigned long long (*json_value_end)(const CliJsonTreeTextSizeCfg *args);
} CliJsonTreeTextSizeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeTextSizeNs, json_value_end);
EMBED_TABLE_STORAGE CliJsonTreeTextSizeNs cli_json_tree_text_size EMBED_UNUSED = {
    .json_value_end = cli_json_value_end,
};

typedef struct
{
    int (*utf8_valid)(const CliJsonTreeSizeCfg *args);
} CliJsonTreeSizeNs;
EMBED_TABLE_LAYOUT(CliJsonTreeSizeNs, utf8_valid);
EMBED_TABLE_STORAGE CliJsonTreeSizeNs cli_json_tree_size EMBED_UNUSED = {
    .utf8_valid = cli_utf8_valid,
};

#endif
