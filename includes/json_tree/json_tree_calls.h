// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// json_tree_calls.h: the part of json_tree.h that the platform and the shared headers under includes/ use. The
// module of the command line includes it too
#ifndef JSON_TREE_CALLS_H
#define JSON_TREE_CALLS_H
#include "../formats/cfg_json/cfg_json.h"
#include "../pool/pool.h"
#include "../system_calls/system_calls.h"
#include "embed_dispatch_layout.h"

typedef struct CliJsonTreeStoredCfg CliJsonTreeStoredCfg;
typedef struct CliJsonTreeTextSizeErrMsgCfg CliJsonTreeTextSizeErrMsgCfg;
typedef struct CliJsonTreeErrMsgCfg CliJsonTreeErrMsgCfg;
typedef struct CliJsonTreeTextSizeTokensCfg CliJsonTreeTextSizeTokensCfg;
typedef struct CliJsonTreeNodeNodeCfg CliJsonTreeNodeNodeCfg;
typedef struct CliJsonTreeOutCfg CliJsonTreeOutCfg;
typedef struct CliJsonTreeNodesMaxCfg CliJsonTreeNodesMaxCfg;
typedef struct CliJsonTreeNodeOutCfg CliJsonTreeNodeOutCfg;
typedef struct CliJsonTreeNodeNodesCfg CliJsonTreeNodeNodesCfg;
typedef struct CliJsonTreeOneCfg CliJsonTreeOneCfg;
typedef struct CliJsonTreeObjectNameCfg CliJsonTreeObjectNameCfg;
typedef struct CliJsonTreeLengthCfg CliJsonTreeLengthCfg;
typedef struct CliJsonTreeArrayCfg CliJsonTreeArrayCfg;
typedef struct CliJsonTreeTextCfg CliJsonTreeTextCfg;
typedef struct CliJsonTreeNodeCfg CliJsonTreeNodeCfg;
typedef struct CliJsonTreeLengthOutCfg CliJsonTreeLengthOutCfg;
typedef struct CliJsonTreeNodeTypeCfg CliJsonTreeNodeTypeCfg;
typedef struct CliJsonTreeArrayIndexCfg CliJsonTreeArrayIndexCfg;
typedef struct CliJsonTreeObjectCfg CliJsonTreeObjectCfg;
typedef struct CliJsonTreeTextLengthCfg CliJsonTreeTextLengthCfg;
typedef struct CliJsonTreeNodesCfg CliJsonTreeNodesCfg;
typedef struct CliJsonTreeNodeLengthCfg CliJsonTreeNodeLengthCfg;
typedef struct CliJsonTreeTextLengthTypeCfg CliJsonTreeTextLengthTypeCfg;
typedef struct CliJsonTreeTextSizeCfg CliJsonTreeTextSizeCfg;
typedef struct CliJsonTreeCfg CliJsonTreeCfg;
typedef struct CliJsonTreeOutValueCfg CliJsonTreeOutValueCfg;
typedef struct CliJsonTreeTypeCfg CliJsonTreeTypeCfg;
typedef struct CliJsonTreeSizeCfg CliJsonTreeSizeCfg;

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
} CliJsonNode;

// A tree: its nodes and its texts in the storage passed to it, and 1 in `full` where a node or a text did not fit. A
// tree that takes a cell stores both in one cell of its own
typedef struct
{
    CliJsonNode *node;
    unsigned int nodes;
    unsigned int nodes_max;
    char *text;
    unsigned long long used;
    unsigned long long text_max;
    int full;
} CliJson;

// A tree stored past the call that made it, in one movable cell that its holder reaches by the cell's token. Its nodes
// are at the cell's start and its texts after them, `nodes` of them and `used` bytes. `cell` is NULL where the store
// holds none
typedef struct
{
    const CarcerMovableEntry *cell;
    const CellOwner *owner;
    unsigned int nodes;
    unsigned long long used;
} CliJsonStored;

// the nodes and texts of `json_read`, written into a movable cell of `owner` as `stored`. The one stored there before
// goes back. 1, or 0 where the cells refuse the cell
int cli_json_stored(const CliJsonTreeStoredCfg *args);
// `stored_read` read into `json`, a tree in a cell of the call's own that buf_release gives back. Its
// capacity is what the store holds. 1, or 0 where the cells refuse the cell
int cli_json_pinned(const CliJsonTreeStoredCfg *args);
typedef struct
{
    CliJsonStored *stored;
} CliJsonStoredCfg;
// a stored tree's cell given back
void cli_json_stored_release(const CliJsonStoredCfg *args);
// the nodes that a node and all under it take, and the bytes of their texts and keys, added to `nodes` and `text`. That
// is the capacity that a copy of it takes in another tree
void cli_json_extent(const CliJsonTreeNodeNodesCfg *args);
// the file at `path`, read mapped into a tree as cli_json_alloc reads one, and let go as the read ends. Its root, or
// CLI_JSON_NONE with why, with the tree empty where the call could not read the file
unsigned int cli_json_file_alloc(const CliJsonTreeErrMsgCfg *args);
// a node made of `type` with no children; a string made of `length` bytes of `text`; a number made as `text` writes it
unsigned int cli_json_init(const CliJsonTreeTypeCfg *args);
unsigned int cli_json_string_init(const CliJsonTreeTextLengthTypeCfg *args);
unsigned int cli_json_number_init(const CliJsonTreeTextLengthTypeCfg *args);
// the member `name` of the object `object`, or the `index`th item of the array `array`: CLI_JSON_NONE where none is,
// or the node is not of that type
unsigned int cli_json_member(const CliJsonTreeObjectCfg *args);
unsigned int cli_json_item(const CliJsonTreeArrayIndexCfg *args);
// the characters of a string node, NULL where the node is none or no string. Its length goes into `length` where the
// caller gives it
const char *cli_json_string(const CliJsonTreeNodeLengthCfg *args);
// whether a node is of `type`, none never is
int cli_json_is(const CliJsonTreeNodeTypeCfg *args);
// `value` put as the member `name` of `object`, in the place of one it had, else after its last
void cli_json_set(const CliJsonTreeObjectNameCfg *args);
// the member `name` taken out of `object`
void cli_json_remove(const CliJsonTreeObjectNameCfg *args);
// `value` put after the last item of `array`
void cli_json_append(const CliJsonTreeArrayCfg *args);
// the members of `object` put in the order of their keys, by their bytes
void cli_json_sort(const CliJsonTreeObjectNameCfg *args);
// a node and all under it made again as a node of its own, its key not retained
unsigned int cli_json_copy(const CliJsonTreeCfg *args);
// a node of `from` and all under it made in `to`, its key not retained
unsigned int cli_json_copy_from(const CliJsonTreeNodeCfg *args);
// whether two nodes contain the same value, an object's members compared by key whatever their order
int cli_json_same(const CliJsonTreeOneCfg *args);
// the node written as JSON into `out`. It goes on one line, or where `indent` is not 0, as serde_json's pretty writer
// sets it out with `indent` spaces to a level. Every object's keys go in order where `sorted` is 1 (json_tree_write.c)
void cli_json_write(const CliJsonTreeNodeOutCfg *args);
// the max bytes that any node of the tree writes to on one line, with its 0 after them counted. A line of this capacity
// holds what cli_json_write writes of it with no indent, and what goes from its strings as they are
unsigned long long cli_json_write_capacity(const CliJsonTreeNodeOutCfg *args);
// the same with `indent` spaces to a level, for a tree no deeper than CLI_JSON_PRETTY_DEPTH
unsigned long long cli_json_pretty_capacity(const CliJsonTreeNodeOutCfg *args);
// `length` bytes of `text` written as a JSON string, quotes about them, as serde_json escapes it
void cli_json_quote(const CliJsonTreeTextLengthCfg *args);
// `length` bytes written as a JSON string as cli_json_quote writes them. Each byte that starts no whole UTF-8 character
// goes as U+FFFD, as Rust's from_utf8_lossy reads it
void cli_json_quoted_lossy(const CliJsonTreeLengthOutCfg *args);
// A JSON string in its write into `out` from a line that passes it its bytes as it fills. Also the bytes of a character
// that the last piece ended inside of
typedef struct
{
    VerbaLinea *out;
    unsigned char pending[4];
    unsigned int count;
} CliJsonQuoting;
// the string opened in `out`, and `line` made a line over `piece`, sized for `piece_size`. Every byte of the line goes
// into the string, escaped as cli_json_quoted_lossy escapes it (json_quoting.c)
void cli_json_quoting_begin(const CliJsonTreeOutCfg *args);
// what `line` contains passed on, and the string closed
void cli_json_quoting_end(const CliJsonTreeOutCfg *args);
// the same written with no quotes about it, and texts read apart join in one string
void cli_json_escaped_lossy(const CliJsonTreeLengthOutCfg *args);
// `length` bytes written as cli_json_quoted_lossy reads them, with no quotes and nothing escaped
void cli_lossy(const CliJsonTreeLengthOutCfg *args);
// the character at `at` of `length` bytes as cli_lossy reads it into `character`, U+FFFD for a byte that starts no
// whole character: the bytes it takes
unsigned long long cli_lossy_character(const CliJsonTreeLengthCfg *args);
// `value` written as serde_json writes a 64-bit float: the fewest digits that read back as it, `100000.0`, `-0.62`,
// `1e-7`, `1.5e300`, and `null` where it is not finite (json_number.c)
void cli_json_double(const CliJsonTreeOutValueCfg *args);
// `size` bytes of JSON written again into `out` as serde_json writes the Value that it reads them as, on one line, with
// no tree made. 1, or 0 with nothing written where serde_json reads them as no Value (json_compact.c)
int cli_json_compact(const CliJsonTreeTextCfg *args);
// where the JSON value at `at` of `size` bytes of `text`, past the spaces before it, ends: past it, or `at` where no
// whole value is there (json_compact.c)
unsigned long long cli_json_value_end(const CliJsonTreeTextSizeCfg *args);
// whether `size` bytes are UTF-8 whole, as Rust's str reads them (json_compact.c)
int cli_utf8_valid(const CliJsonTreeSizeCfg *args);

struct CliJsonTreeErrMsgCfg
{
    CliJson *json;
    VerbaLinea *err_msg;
    const CellOwner *owner;
    unsigned int nodes_more;
    unsigned long long text_more;
    const char *path;
};

struct CliJsonTreeOutCfg
{
    VerbaLinea *out;
    CliJsonQuoting *quoting;
    VerbaLinea *line;
    char *piece;
    unsigned long long piece_size;
};

struct CliJsonTreeStoredCfg
{
    const CliJson *json_read;
    CliJson *json;
    CliJsonStored *stored;
    const CliJsonStored *stored_read;
    const CellOwner *owner;
};

struct CliJsonTreeNodeOutCfg
{
    const CliJson *json_read;
    unsigned int node;
    VerbaLinea *out;
    unsigned int indent;
    int sorted;
};

struct CliJsonTreeNodeNodesCfg
{
    const CliJson *json_read;
    unsigned int node;
    unsigned int *nodes_pointer;
    unsigned long long *text_u64s;
};

struct CliJsonTreeOneCfg
{
    const CliJson *json_read;
    unsigned int one;
    const CliJson *other_json;
    unsigned int other;
};

struct CliJsonTreeObjectNameCfg
{
    CliJson *json;
    unsigned int object;
    const char *name;
    unsigned int value;
};

struct CliJsonTreeLengthCfg
{
    unsigned long long length;
    const unsigned char *text_bytes;
    unsigned long long at;
    unsigned int *character;
};

struct CliJsonTreeArrayCfg
{
    CliJson *json;
    unsigned int array;
    unsigned int value;
};

struct CliJsonTreeTextCfg
{
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
};

struct CliJsonTreeNodeCfg
{
    unsigned int node;
    CliJson *to;
    const CliJson *from;
};

struct CliJsonTreeLengthOutCfg
{
    unsigned long long length;
    VerbaLinea *out;
    const unsigned char *text_bytes;
};

struct CliJsonTreeNodeTypeCfg
{
    const CliJson *json_read;
    unsigned int node;
    CfgJsonType type;
};

struct CliJsonTreeArrayIndexCfg
{
    const CliJson *json_read;
    unsigned int array;
    unsigned int index;
};

struct CliJsonTreeObjectCfg
{
    const CliJson *json_read;
    unsigned int object;
    const char *name;
};

struct CliJsonTreeTextLengthCfg
{
    const char *text;
    unsigned long long length;
    VerbaLinea *out;
};

struct CliJsonTreeNodeLengthCfg
{
    const CliJson *json_read;
    unsigned int node;
    unsigned long long *length_pointer;
};

struct CliJsonTreeTextLengthTypeCfg
{
    CliJson *json;
    const char *text;
    unsigned long long length;
};

struct CliJsonTreeTextSizeCfg
{
    const char *text;
    unsigned long long size;
    unsigned long long at;
};

struct CliJsonTreeCfg
{
    CliJson *json;
    unsigned int node;
};

struct CliJsonTreeOutValueCfg
{
    VerbaLinea *out;
    double value_f64;
};

struct CliJsonTreeTypeCfg
{
    CliJson *json;
    CfgJsonType type;
};

struct CliJsonTreeSizeCfg
{
    unsigned long long size;
    const char *bytes;
};

typedef struct
{
    void (*json_quoted_lossy)(const CliJsonTreeLengthOutCfg *args);
    void (*json_escaped_lossy)(const CliJsonTreeLengthOutCfg *args);
    void (*lossy)(const CliJsonTreeLengthOutCfg *args);
} CliJsonTreeLengthOutNs;
EMBED_TABLE_LAYOUT(CliJsonTreeLengthOutNs, json_quoted_lossy, json_escaped_lossy, lossy);
EMBED_TABLE_STORAGE CliJsonTreeLengthOutNs cli_json_tree_length_out EMBED_UNUSED = {
    .json_quoted_lossy = cli_json_quoted_lossy,
    .json_escaped_lossy = cli_json_escaped_lossy,
    .lossy = cli_lossy,
};

#endif
