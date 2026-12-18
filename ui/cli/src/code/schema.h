// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema.h: JSON by its schema. The code reads a JSON file with the place of each of its values. It checks it against
// the schema that its `$schema` names, or the one that its file name maps to, and completes it from that schema. That
// gives each key that the schema gives an object, and each value that it allows. The code checks a schema against its
// own schema in turn: the meta-schemas of drafts 4, 6 and 7, 2019-09 and 2020-12 come with orior.
//
// The code finds a schema by its path beside the file, or by its URL among those that impero bundles. Else it looks in
// `schemas/` of orior's own folder, which stores a fetched schema. The code notes one that a URL names and that is in
// none of these. Its note offers the line that fetches it with curl, run in the terminal. Nothing fetches it without
// that press.
//
// The code reads the keywords of the drafts from 4 to 2020-12 that define what a value is. These are `type`, `enum`,
// `const`, the bounds of numbers, strings, arrays and objects, `pattern`, `required`, `properties`,
// `patternProperties`, `additionalProperties`, `propertyNames`, `dependencies`, `dependentRequired`,
// `dependentSchemas`, `items`, `prefixItems`, `additionalItems`, `contains`, `uniqueItems`, `allOf`, `anyOf`, `oneOf`,
// `not`, `if`, `then`, `else`, `$ref` within a schema and across files, and `deprecated`. The code passes over a line
// comment or a block comment, as a JSON file with comments writes one (schema_*.c)
#ifndef SCHEMA_H
#define SCHEMA_H
#include "../../../../includes/text/edits.h"
#include "embed_dispatch_layout.h"

typedef struct CliSchemaLineCfg CliSchemaLineCfg;
typedef struct CliSchemaCfg CliSchemaCfg;

// whether the file at `path` is JSON this reader reads, by its extension, `json` or `jsonc`
int cli_schema_reads(const CliSchemaCfg *args);

// the diagnostics of the JSON file at `path` of the tree at `root`, `size` bytes of its text. That is the cause that
// stopped its read, and the findings of its schema, written as the protocol's array of them into `out`
void cli_schema_check(const CliSchemaCfg *args);

// what completes the word before `line`, `col` of the JSON file at `path`, `size` bytes of its text, into `items`. That
// is the keys that its schema gives the object that the cursor is in and that it does not contain yet. Or the values
// that the schema allows the value that the cursor is at
void cli_schema_complete(const CliSchemaLineCfg *args);

struct CliSchemaLineCfg
{
    const char *path;
    const char *text;
    unsigned long long size;
    unsigned int line;
    unsigned int col;
    CliCompletions *items;
};

struct CliSchemaCfg
{
    const char *path;
    const char *root;
    const char *text;
    unsigned long long size;
    VerbaLinea *out;
};

typedef struct
{
    int (*reads)(const CliSchemaCfg *args);
    void (*check)(const CliSchemaCfg *args);
} CliSchemaNs;
EMBED_TABLE_LAYOUT(CliSchemaNs, reads, check);
EMBED_TABLE_STORAGE CliSchemaNs cli_schema EMBED_UNUSED = {
    .reads = cli_schema_reads,
    .check = cli_schema_check,
};

typedef struct
{
    void (*complete)(const CliSchemaLineCfg *args);
} CliSchemaLineNs;
EMBED_TABLE_LAYOUT(CliSchemaLineNs, complete);
EMBED_TABLE_STORAGE CliSchemaLineNs cli_schema_line EMBED_UNUSED = {
    .complete = cli_schema_complete,
};

#endif
