// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// unity_yaml.h: the read of a text file of Unity: a scene, a prefab, an asset, or a `.meta`. The file is a text of
// documents, one for each object. The read takes the part of YAML that Unity writes. That is maps and lists by
// indent, flow maps and lists between brackets, and scalars, plain or in quotes. A flow and a scalar can go on to the
// next line.
//
// The read keeps the text of the file where it is, and its tables hold the places of each piece in it. It is two
// passes. The first counts the most nodes and documents that the text can hold. The caller then takes one cell at that
// count, and the second pass fills its tables (unity_yaml.c, unity_yaml_scalar.c)
#ifndef REDDO2D_UNITY_YAML_H
#define REDDO2D_UNITY_YAML_H
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"
#include "verba_scribo/verba_linea.h"

typedef struct UnityYamlCfg UnityYamlCfg;

// what a node is: one value, a map of keys, or a list of items
#define UNITY_YAML_SCALAR 0u
#define UNITY_YAML_MAP 1u
#define UNITY_YAML_LIST 2u

// A node: what it is, and the place and the length of its key in the text, 0 for an item of a list. Then the place and
// the length of the value of a scalar, without its quotes. Its children come right after it. Thus it holds their count
// and the node past the last of them. Last is its line, 1 for the first line
typedef struct
{
    unsigned int type;
    unsigned int key_at;
    unsigned int key_length;
    unsigned int at;
    unsigned int length;
    unsigned int count;
    unsigned int next;
    unsigned int line;
} UnityYamlNode;

// A document: its file ID, its class, and 1 for a stripped one. Then the node of the map of its fields, and its line.
// The key of that node is the name of the class. A `.meta` and a settings file of JSON have no such name. Their one
// document has the class 0 and the file ID 0, and its node is the whole map
typedef struct
{
    embed_i64 file_id;
    unsigned int class_id;
    unsigned int stripped;
    unsigned int node;
    unsigned int line;
} UnityYamlDocument;

// The most nodes and documents that a text can hold
typedef struct
{
    unsigned int nodes;
    unsigned int documents;
} UnityYamlCounts;

// A level of the read: a map or a list that is open, and the column of its keys or of its dashes
typedef struct
{
    unsigned int node;
    unsigned int indent;
} UnityYamlLevel;

// A file as the read gives it. The caller holds the text while the file lasts. The documents are in the order of their
// file IDs, and two with one file ID are in the order of their lines. The nodes are in the order of the text. The
// levels serve the read alone. Each open level has a node of its own, and thus their room is that of the nodes
typedef struct
{
    const char *text;
    unsigned int length;
    UnityYamlDocument *documents;
    unsigned int documents_count;
    UnityYamlNode *nodes;
    unsigned int nodes_count;
    UnityYamlLevel *levels;
    UnityYamlCounts room;
} UnityYaml;

// The most nodes and documents that the `length` bytes at `text` can hold, into `counts_out`. The answer is
// REDDO2D_READ, REDDO2D_TOO_LARGE for a text past REDDO2D_FILE_BYTES, or REDDO2D_NOT_TEXT for a text with a 0 byte
unsigned int unity_yaml_counted(const UnityYamlCfg *args);
// the bytes of a cell that holds each table of `counts`
unsigned long long unity_yaml_bytes(const UnityYamlCfg *args);
// the tables of `yaml` laid in the cell at `cell` of the bytes of `counts`, each at the room of `counts`
void unity_yaml_laid(const UnityYamlCfg *args);
// The `length` bytes at `text` read into `yaml`, whose tables are laid. The sort takes its cell from `owner`. A refusal
// leaves each count 0, and its line goes into `line_out`, 0 where it names no line. The answer is REDDO2D_READ, or one
// of these:
// - REDDO2D_MARKUP for an indent that no open map or list has, and for a line with no key, as a merge conflict leaves.
//   It is also for a bracket or a quote that does not close, at the line that opens it.
// - REDDO2D_NUMBER for a class or a file ID that is no whole number of 64 bits.
// - REDDO2D_TABLE_FULL where a table has no room, and REDDO2D_NO_CELL.
unsigned int unity_yaml_read(const UnityYamlCfg *args);
// The document of `yaml_read` whose file ID is `file_id`, REDDO2D_NONE where it has none. Of two
// documents with one file ID, the call gives the first by its line
unsigned int unity_yaml_document(const UnityYamlCfg *args);
// The child of the map `node` of `yaml_read` whose key is the terminated `key`, or the child of `node` at the place
// `at`. The answer is REDDO2D_NONE where it has none, and for a `node` of REDDO2D_NONE
unsigned int unity_yaml_member(const UnityYamlCfg *args);
unsigned int unity_yaml_item(const UnityYamlCfg *args);
// The scalar `node` of `yaml_read` as a number into `number_out`. `0x` with 8 or 16 hex digits is the bits of a float
// or of a double, and the decimal between brackets after it has no effect. The answer is REDDO2D_READ, REDDO2D_NUMBER
// for a word that is no finite number, or REDDO2D_NAME_UNKNOWN for a `node` that is no scalar
unsigned int unity_yaml_number(const UnityYamlCfg *args);
// The scalar `node` as a whole number of 64 bits with a sign into `whole_out`. The answers are those of the number
unsigned int unity_yaml_whole(const UnityYamlCfg *args);
// The scalar `node` into `out` of `room` bytes, 1 or more, a 0 after its end. A line end in the scalar is a blank, and
// each empty line in it is a line end. The escapes go back to their bytes. The answer is REDDO2D_READ, or one of these:
// - REDDO2D_TEXT_LONG for a scalar past `room`, and REDDO2D_NAME_UNKNOWN for a `node` that is no scalar.
// - REDDO2D_MARKUP for an escape that YAML does not have, and REDDO2D_NOT_TEXT for the escape of a 0 byte.
unsigned int unity_yaml_text(const UnityYamlCfg *args);
// the scalar `node` onto the line `line`, at any length, with the answers of the text
unsigned int unity_yaml_text_put(const UnityYamlCfg *args);

struct UnityYamlCfg
{
    const char *text;
    unsigned int length;
    UnityYamlCounts *counts_out;
    const UnityYamlCounts *counts;
    void *cell;
    UnityYaml *yaml;
    const UnityYaml *yaml_read;
    const CellOwner *owner;
    unsigned int *line_out;
    embed_i64 file_id;
    unsigned int node;
    const char *key;
    unsigned int at;
    double *number_out;
    embed_i64 *whole_out;
    char *out;
    unsigned int room;
    VerbaLinea *line;
};

typedef struct
{
    unsigned int (*counted)(const UnityYamlCfg *args);
    unsigned long long (*bytes)(const UnityYamlCfg *args);
    void (*laid)(const UnityYamlCfg *args);
    unsigned int (*read)(const UnityYamlCfg *args);
    unsigned int (*document)(const UnityYamlCfg *args);
    unsigned int (*member)(const UnityYamlCfg *args);
    unsigned int (*item)(const UnityYamlCfg *args);
    unsigned int (*number)(const UnityYamlCfg *args);
    unsigned int (*whole)(const UnityYamlCfg *args);
    unsigned int (*text)(const UnityYamlCfg *args);
    unsigned int (*text_put)(const UnityYamlCfg *args);
} UnityYamlNs;
EMBED_TABLE_LAYOUT(UnityYamlNs, counted, bytes, laid, read, document, member, item, number, whole, text, text_put);
EMBED_TABLE_STORAGE UnityYamlNs unity_yaml EMBED_UNUSED = {
    .counted = unity_yaml_counted,
    .bytes = unity_yaml_bytes,
    .laid = unity_yaml_laid,
    .read = unity_yaml_read,
    .document = unity_yaml_document,
    .member = unity_yaml_member,
    .item = unity_yaml_item,
    .number = unity_yaml_number,
    .whole = unity_yaml_whole,
    .text = unity_yaml_text,
    .text_put = unity_yaml_text_put,
};

#endif
