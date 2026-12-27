// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree_calls.h: the part of json_tree.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef JSON_TREE_CALLS_H
#define JSON_TREE_CALLS_H
#include "../../base/pool/pool.h"
#include "../../base/system_calls/system_calls.h"
#include "../../formats/cfg_json/cfg_json.h"
#include "embed_dispatch_layout.h"

typedef struct JsonTreeStoredCfg JsonTreeStoredCfg;
typedef struct JsonTreeTextSizeErrMsgCfg JsonTreeTextSizeErrMsgCfg;
typedef struct JsonTreeErrMsgCfg JsonTreeErrMsgCfg;
typedef struct JsonTreeTextSizeTokensCfg JsonTreeTextSizeTokensCfg;
typedef struct JsonTreeNodeNodeCfg JsonTreeNodeNodeCfg;
typedef struct JsonTreeOutCfg JsonTreeOutCfg;
typedef struct JsonTreeNodesMaxCfg JsonTreeNodesMaxCfg;
typedef struct JsonTreeNodeOutCfg JsonTreeNodeOutCfg;
typedef struct JsonTreeNodeNodesCfg JsonTreeNodeNodesCfg;
typedef struct JsonTreeOneCfg JsonTreeOneCfg;
typedef struct JsonTreeObjectNameCfg JsonTreeObjectNameCfg;
typedef struct JsonTreeLengthCfg JsonTreeLengthCfg;
typedef struct JsonTreeArrayCfg JsonTreeArrayCfg;
typedef struct JsonTreeTextCfg JsonTreeTextCfg;
typedef struct JsonTreeNodeCfg JsonTreeNodeCfg;
typedef struct JsonTreeLengthOutCfg JsonTreeLengthOutCfg;
typedef struct JsonTreeNodeTypeCfg JsonTreeNodeTypeCfg;
typedef struct JsonTreeArrayIndexCfg JsonTreeArrayIndexCfg;
typedef struct JsonTreeObjectCfg JsonTreeObjectCfg;
typedef struct JsonTreeTextLengthCfg JsonTreeTextLengthCfg;
typedef struct JsonTreeNodesCfg JsonTreeNodesCfg;
typedef struct JsonTreeNodeLengthCfg JsonTreeNodeLengthCfg;
typedef struct JsonTreeTextLengthTypeCfg JsonTreeTextLengthTypeCfg;
typedef struct JsonTreeTextSizeCfg JsonTreeTextSizeCfg;
typedef struct JsonTreeCfg JsonTreeCfg;
typedef struct JsonTreeOutValueCfg JsonTreeOutValueCfg;
typedef struct JsonTreeTypeCfg JsonTreeTypeCfg;
typedef struct JsonTreeSizeCfg JsonTreeSizeCfg;

// One node: its type, as cfg_json names types, and its key in the text where it is an object's member. Also its text, a
// string's characters or a number as written, `length` bytes. Last, its children from `first` to `last`, `count` of
// them, and the node after it among its parent's
typedef struct
{
    CfgJsonType type;
    unsigned long long key;
    unsigned long long text;
    unsigned long long length;
    unsigned int first;
    unsigned int last;
    unsigned int next;
    unsigned int count;
} JsonTreeJsonNode;

// A tree: its nodes and its texts in the storage passed to it, and 1 in `full` where a node or a text did not fit. A
// tree that takes a cell stores both in one cell of its own
typedef struct
{
    JsonTreeJsonNode *node;
    unsigned int nodes;
    unsigned int nodes_max;
    char *text;
    unsigned long long used;
    unsigned long long text_max;
    int full;
} Json;

// A tree stored past the call that made it, in one movable cell that its holder reaches by the cell's token. Its nodes
// are at the cell's start and its texts after them, `nodes` of them and `used` bytes. `cell` is EMBED_NULL where the
// store holds none
typedef struct
{
    const CarcerMovableEntry *cell;
    const CellOwner *owner;
    unsigned int nodes;
    unsigned long long used;
} JsonStored;

// the nodes and texts of `json_read`, written into a movable cell of `owner` as `stored`. The one stored there before
// goes back. 1, or 0 where the cells refuse the cell
int json_tree_json_stored(const JsonTreeStoredCfg *args);
// `stored_read` read into `json`, a tree in a cell of the call's own that buf_release gives back. Its
// capacity is what the store holds. 1, or 0 where the cells refuse the cell
int json_tree_json_pinned(const JsonTreeStoredCfg *args);
typedef struct
{
    JsonStored *stored;
} JsonStoredCfg;
// a stored tree's cell given back
void json_stored_release(const JsonStoredCfg *args);
// the nodes that a node and all under it take, and the bytes of their texts and keys, added to `nodes` and `text`. That
// is the capacity that a copy of it takes in another tree
void json_tree_json_extent(const JsonTreeNodeNodesCfg *args);
// the file at `path`, read mapped into a tree as json_tree_json_alloc reads one, and let go as the read ends. Its root,
// or JSON_NONE with why, with the tree empty where the call could not read the file
unsigned int json_tree_json_file_alloc(const JsonTreeErrMsgCfg *args);
// a node made of `type` with no children; a string made of `length` bytes of `text`; a number made as `text` writes it
unsigned int json_tree_json_init(const JsonTreeTypeCfg *args);
unsigned int json_tree_json_string_init(const JsonTreeTextLengthTypeCfg *args);
unsigned int json_tree_json_number_init(const JsonTreeTextLengthTypeCfg *args);
// the member `name` of the object `object`, or the `index`th item of the array `array`: JSON_NONE where none is,
// or the node is not of that type
unsigned int json_tree_json_member(const JsonTreeObjectCfg *args);
unsigned int json_tree_json_item(const JsonTreeArrayIndexCfg *args);
// the characters of a string node, EMBED_NULL where the node is none or no string. Its length goes into `length` where
// the caller gives it
const char *json_tree_json_string(const JsonTreeNodeLengthCfg *args);
// whether a node is of `type`, none never is
int json_tree_json_is(const JsonTreeNodeTypeCfg *args);
// `value` put as the member `name` of `object`, in the place of one it had, else after its last
void json_tree_json_set(const JsonTreeObjectNameCfg *args);
// the member `name` taken out of `object`
void json_tree_json_remove(const JsonTreeObjectNameCfg *args);
// `value` put after the last item of `array`
void json_tree_json_append(const JsonTreeArrayCfg *args);
// the members of `object` put in the order of their keys, by their bytes
void json_tree_json_sort(const JsonTreeObjectNameCfg *args);
// a node and all under it made again as a node of its own, its key not retained
unsigned int json_tree_json_copy(const JsonTreeCfg *args);
// a node of `from` and all under it made in `to`, its key not retained
unsigned int json_tree_json_copy_from(const JsonTreeNodeCfg *args);
// whether two nodes contain the same value, an object's members compared by key whatever their order
int json_tree_json_same(const JsonTreeOneCfg *args);
// the node written as JSON into `out`. It goes on one line, or where `indent` is not 0, as serde_json's pretty writer
// sets it out with `indent` spaces to a level. Every object's keys go in order where `sorted` is 1 (json_tree_write.c)
void json_tree_json_write(const JsonTreeNodeOutCfg *args);
// the max bytes that any node of the tree writes to on one line, with its 0 after them counted. A line of this capacity
// holds what json_tree_json_write writes of it with no indent, and what goes from its strings as they are
unsigned long long json_tree_json_write_capacity(const JsonTreeNodeOutCfg *args);
// the same with `indent` spaces to a level, for a tree no deeper than JSON_PRETTY_DEPTH
unsigned long long json_tree_json_pretty_capacity(const JsonTreeNodeOutCfg *args);
// `length` bytes of `text` written as a JSON string, quotes about them, as serde_json escapes it
void json_tree_json_quote(const JsonTreeTextLengthCfg *args);
// `length` bytes written as a JSON string as json_tree_json_quote writes them. Each byte that starts no whole UTF-8
// character goes as U+FFFD, as Rust's from_utf8_lossy reads it
void json_tree_json_quoted_lossy(const JsonTreeLengthOutCfg *args);
// A JSON string in its write into `out` from a line that passes it its bytes as it fills. Also the bytes of a character
// that the last piece ended inside of
typedef struct
{
    VerbaLinea *out;
    unsigned char pending[4];
    unsigned int count;
} JsonQuoting;
// the string opened in `out`, and `line` made a line over `piece`, sized for `piece_size`. Every byte of the line goes
// into the string, escaped as json_tree_json_quoted_lossy escapes it (json_quoting.c)
void json_tree_json_quoting_begin(const JsonTreeOutCfg *args);
// what `line` contains passed on, and the string closed
void json_tree_json_quoting_end(const JsonTreeOutCfg *args);
// the same written with no quotes about it, and texts read apart join in one string
void json_tree_json_escaped_lossy(const JsonTreeLengthOutCfg *args);
// `length` bytes written as json_tree_json_quoted_lossy reads them, with no quotes and nothing escaped
void json_tree_lossy(const JsonTreeLengthOutCfg *args);
// the character at `at` of `length` bytes as json_tree_lossy reads it into `character`, U+FFFD for a byte that starts
// no whole character: the bytes it takes
unsigned long long json_tree_lossy_character(const JsonTreeLengthCfg *args);
// `value` written as serde_json writes a 64-bit float: the fewest digits that read back as it, `100000.0`, `-0.62`,
// `1e-7`, `1.5e300`, and `null` where it is not finite (json_number.c)
void json_tree_json_double(const JsonTreeOutValueCfg *args);
// `size` bytes of JSON written again into `out` as serde_json writes the Value that it reads them as, on one line, with
// no tree made. 1, or 0 with nothing written where serde_json reads them as no Value (json_compact.c)
int json_tree_json_compact(const JsonTreeTextCfg *args);
// where the JSON value at `at` of `size` bytes of `text`, past the spaces before it, ends: past it, or `at` where no
// whole value is there (json_compact.c)
unsigned long long json_tree_json_value_end(const JsonTreeTextSizeCfg *args);
// whether `size` bytes are UTF-8 whole, as Rust's str reads them (json_compact.c)
int json_tree_utf8_valid(const JsonTreeSizeCfg *args);

struct JsonTreeErrMsgCfg
{
    Json *json;
    VerbaLinea *err_msg;
    const CellOwner *owner;
    unsigned int nodes_more;
    unsigned long long text_more;
    const char *path;
};

struct JsonTreeOutCfg
{
    VerbaLinea *out;
    JsonQuoting *quoting;
    VerbaLinea *line;
    char *piece;
    unsigned long long piece_size;
};

struct JsonTreeStoredCfg
{
    const Json *json_read;
    Json *json;
    JsonStored *stored;
    const JsonStored *stored_read;
    const CellOwner *owner;
};

struct JsonTreeNodeOutCfg
{
    const Json *json_read;
    unsigned int node;
    VerbaLinea *out;
    unsigned int indent;
    int sorted;
};

struct JsonTreeNodeNodesCfg
{
    const Json *json_read;
    unsigned int node;
    unsigned int *nodes_pointer;
    unsigned long long *text_u64s;
};

struct JsonTreeOneCfg
{
    const Json *json_read;
    unsigned int one;
    const Json *other_json;
    unsigned int other;
};

struct JsonTreeObjectNameCfg
{
    Json *json;
    unsigned int object;
    const char *name;
    unsigned int value;
};

struct JsonTreeLengthCfg
{
    unsigned long long length;
    const unsigned char *text_bytes;
    unsigned long long at;
    unsigned int *character;
};

struct JsonTreeArrayCfg
{
    Json *json;
    unsigned int array;
    unsigned int value;
};

struct JsonTreeTextCfg
{
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
};

struct JsonTreeNodeCfg
{
    unsigned int node;
    Json *to;
    const Json *from;
};

struct JsonTreeLengthOutCfg
{
    unsigned long long length;
    VerbaLinea *out;
    const unsigned char *text_bytes;
};

struct JsonTreeNodeTypeCfg
{
    const Json *json_read;
    unsigned int node;
    CfgJsonType type;
};

struct JsonTreeArrayIndexCfg
{
    const Json *json_read;
    unsigned int array;
    unsigned int index;
};

struct JsonTreeObjectCfg
{
    const Json *json_read;
    unsigned int object;
    const char *name;
};

struct JsonTreeTextLengthCfg
{
    const char *text;
    unsigned long long length;
    VerbaLinea *out;
};

struct JsonTreeNodeLengthCfg
{
    const Json *json_read;
    unsigned int node;
    unsigned long long *length_pointer;
};

struct JsonTreeTextLengthTypeCfg
{
    Json *json;
    const char *text;
    unsigned long long length;
};

struct JsonTreeTextSizeCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
};

struct JsonTreeCfg
{
    Json *json;
    unsigned int node;
};

struct JsonTreeOutValueCfg
{
    VerbaLinea *out;
    double value_f64;
};

struct JsonTreeTypeCfg
{
    Json *json;
    CfgJsonType type;
};

struct JsonTreeSizeCfg
{
    unsigned long long size;
    const char *bytes;
};

typedef struct
{
    void (*json_quoted_lossy)(const JsonTreeLengthOutCfg *args);
    void (*json_escaped_lossy)(const JsonTreeLengthOutCfg *args);
    void (*lossy)(const JsonTreeLengthOutCfg *args);
} JsonTreeLengthOutNs;
EMBED_TABLE_LAYOUT(JsonTreeLengthOutNs, json_quoted_lossy, json_escaped_lossy, lossy);
EMBED_TABLE_STORAGE JsonTreeLengthOutNs json_tree_length_out EMBED_UNUSED = {
    .json_quoted_lossy = json_tree_json_quoted_lossy,
    .json_escaped_lossy = json_tree_json_escaped_lossy,
    .lossy = json_tree_lossy,
};

#endif
