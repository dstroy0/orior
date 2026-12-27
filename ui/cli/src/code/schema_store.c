// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// schema_store.c: the schemas that a check reaches, each read once. The call finds one by its URL among the
// meta-schemas that impero bundles or those stored from a fetch, or by its path. It maps its file where it lies, and
// takes its comments out in a cell of its size. It reads it in a cell of the tokens that it contains, into one tree.
// The call cannot read a document larger than CLI_SCHEMA_DOCUMENT_TEXT, or of more tokens than CLI_SCHEMA_TOKENS. Nor
// can it read one whose values the tree cannot represent
#include "../../../../includes/base/pool/pool.h"
#include "embed_types.h"
#include "schema_internal.h"

#include "../../../../includes/text/text.h"
#include "ascii_persona_bitorum/ascii_persona_bitorum.h"

// the texts of `schemas/2020-12.json`, `schemas/draft-04.json` and `schemas/draft-07.json` as they are
static const char s_2020_12[] =
    "{\n  \"$schema\": \"https://json-schema.org/draft/2020-12/schema\",\n  \"$id\": \"https://json-schem"
    "a.org/draft/2020-12/schema\",\n  \"title\": \"Core and Validation specifications meta-schema\",\n  "
    "\"$defs\": {\n    \"schemaArray\": {\"type\": \"array\", \"minItems\": 1, \"items\": {\"$ref\": \"#"
    "\"}},\n    \"nonNegativeInteger\": {\"type\": \"integer\", \"minimum\": 0},\n    \"nonNegativeIntege"
    "rDefault0\": {\"$ref\": \"#/$defs/nonNegativeInteger\", \"default\": 0},\n    \"simpleTypes\": {\"en"
    "um\": [\"array\", \"boolean\", \"integer\", \"null\", \"number\", \"object\", \"string\"]},\n    \"s"
    "tringArray\": {\"type\": \"array\", \"items\": {\"type\": \"string\"}, \"uniqueItems\": true, \"defa"
    "ult\": []},\n    \"anchorString\": {\"type\": \"string\", \"pattern\": \"^[A-Za-z_][-A-Za-z0-9._]*$"
    "\"},\n    \"uriString\": {\"type\": \"string\", \"format\": \"uri\"},\n    \"uriReferenceString\": {"
    "\"type\": \"string\", \"format\": \"uri-reference\"}\n  },\n  \"type\": [\"object\", \"boolean\"],\n"
    "  \"properties\": {\n    \"$id\": {\"$ref\": \"#/$defs/uriReferenceString\", \"pattern\": \"^[^#]*#"
    "\?$\"},\n    \"$schema\": {\"$ref\": \"#/$defs/uriString\"},\n    \"$ref\": {\"$ref\": \"#/$defs/uri"
    "ReferenceString\"},\n    \"$anchor\": {\"$ref\": \"#/$defs/anchorString\"},\n    \"$dynamicRef\": {"
    "\"$ref\": \"#/$defs/uriReferenceString\"},\n    \"$dynamicAnchor\": {\"$ref\": \"#/$defs/anchorStrin"
    "g\"},\n    \"$vocabulary\": {\"type\": \"object\", \"propertyNames\": {\"$ref\": \"#/$defs/uriString"
    "\"}, \"additionalProperties\": {\"type\": \"boolean\"}},\n    \"$comment\": {\"type\": \"string\"},"
    "\n    \"$defs\": {\"type\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}},\n    \"definit"
    "ions\": {\"type\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}, \"deprecated\": true, \""
    "default\": {}},\n    \"dependencies\": {\"type\": \"object\", \"additionalProperties\": {\"anyOf\": "
    "[{\"$ref\": \"#\"}, {\"$ref\": \"#/$defs/stringArray\"}]}, \"deprecated\": true, \"default\": {}},\n"
    "    \"$recursiveAnchor\": {\"$ref\": \"#/$defs/anchorString\", \"deprecated\": true},\n    \"$recurs"
    "iveRef\": {\"$ref\": \"#/$defs/uriReferenceString\", \"deprecated\": true},\n    \"prefixItems\": {"
    "\"$ref\": \"#/$defs/schemaArray\"},\n    \"items\": {\"$ref\": \"#\"},\n    \"contains\": {\"$ref\":"
    " \"#\"},\n    \"additionalProperties\": {\"$ref\": \"#\"},\n    \"properties\": {\"type\": \"object"
    "\", \"additionalProperties\": {\"$ref\": \"#\"}, \"default\": {}},\n    \"patternProperties\": {\"ty"
    "pe\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}, \"propertyNames\": {\"format\": \"reg"
    "ex\"}, \"default\": {}},\n    \"dependentSchemas\": {\"type\": \"object\", \"additionalProperties\":"
    " {\"$ref\": \"#\"}, \"default\": {}},\n    \"propertyNames\": {\"$ref\": \"#\"},\n    \"if\": {\"$re"
    "f\": \"#\"},\n    \"then\": {\"$ref\": \"#\"},\n    \"else\": {\"$ref\": \"#\"},\n    \"allOf\": {\""
    "$ref\": \"#/$defs/schemaArray\"},\n    \"anyOf\": {\"$ref\": \"#/$defs/schemaArray\"},\n    \"oneOf"
    "\": {\"$ref\": \"#/$defs/schemaArray\"},\n    \"not\": {\"$ref\": \"#\"},\n    \"unevaluatedItems\":"
    " {\"$ref\": \"#\"},\n    \"unevaluatedProperties\": {\"$ref\": \"#\"},\n    \"type\": {\"anyOf\": [{"
    "\"$ref\": \"#/$defs/simpleTypes\"}, {\"type\": \"array\", \"items\": {\"$ref\": \"#/$defs/simpleType"
    "s\"}, \"minItems\": 1, \"uniqueItems\": true}]},\n    \"const\": true,\n    \"enum\": {\"type\": \"a"
    "rray\", \"items\": true},\n    \"multipleOf\": {\"type\": \"number\", \"exclusiveMinimum\": 0},\n   "
    " \"max\": {\"type\": \"number\"},\n    \"exclusiveMaximum\": {\"type\": \"number\"},\n    \"mini"
    "mum\": {\"type\": \"number\"},\n    \"exclusiveMinimum\": {\"type\": \"number\"},\n    \"maxLength\""
    ": {\"$ref\": \"#/$defs/nonNegativeInteger\"},\n    \"minLength\": {\"$ref\": \"#/$defs/nonNegativeIn"
    "tegerDefault0\"},\n    \"pattern\": {\"type\": \"string\", \"format\": \"regex\"},\n    \"maxItems\""
    ": {\"$ref\": \"#/$defs/nonNegativeInteger\"},\n    \"minItems\": {\"$ref\": \"#/$defs/nonNegativeInt"
    "egerDefault0\"},\n    \"uniqueItems\": {\"type\": \"boolean\", \"default\": false},\n    \"maxContai"
    "ns\": {\"$ref\": \"#/$defs/nonNegativeInteger\"},\n    \"minContains\": {\"$ref\": \"#/$defs/nonNega"
    "tiveInteger\", \"default\": 1},\n    \"maxProperties\": {\"$ref\": \"#/$defs/nonNegativeInteger\"},"
    "\n    \"minProperties\": {\"$ref\": \"#/$defs/nonNegativeIntegerDefault0\"},\n    \"required\": {\"$"
    "ref\": \"#/$defs/stringArray\"},\n    \"dependentRequired\": {\"type\": \"object\", \"additionalProp"
    "erties\": {\"$ref\": \"#/$defs/stringArray\"}},\n    \"title\": {\"type\": \"string\"},\n    \"descr"
    "iption\": {\"type\": \"string\"},\n    \"default\": true,\n    \"deprecated\": {\"type\": \"boolean"
    "\", \"default\": false},\n    \"readOnly\": {\"type\": \"boolean\", \"default\": false},\n    \"writ"
    "eOnly\": {\"type\": \"boolean\", \"default\": false},\n    \"examples\": {\"type\": \"array\", \"ite"
    "ms\": true},\n    \"format\": {\"type\": \"string\"},\n    \"contentEncoding\": {\"type\": \"string"
    "\"},\n    \"contentMediaType\": {\"type\": \"string\"},\n    \"contentSchema\": {\"$ref\": \"#\"}\n "
    " }\n}\n";

static const char s_draft_04[] =
    "{\n  \"id\": \"http://json-schema.org/draft-04/schema#\",\n  \"$schema\": \"http://json-schema.org/d"
    "raft-04/schema#\",\n  \"description\": \"Core schema meta-schema\",\n  \"definitions\": {\n    \"sch"
    "emaArray\": {\"type\": \"array\", \"minItems\": 1, \"items\": {\"$ref\": \"#\"}},\n    \"positiveInt"
    "eger\": {\"type\": \"integer\", \"minimum\": 0},\n    \"positiveIntegerDefault0\": {\"allOf\": [{\"$"
    "ref\": \"#/definitions/positiveInteger\"}, {\"default\": 0}]},\n    \"simpleTypes\": {\"enum\": [\"a"
    "rray\", \"boolean\", \"integer\", \"null\", \"number\", \"object\", \"string\"]},\n    \"stringArray"
    "\": {\"type\": \"array\", \"items\": {\"type\": \"string\"}, \"minItems\": 1, \"uniqueItems\": true}"
    "\n  },\n  \"type\": \"object\",\n  \"properties\": {\n    \"id\": {\"type\": \"string\"},\n    \"$sc"
    "hema\": {\"type\": \"string\"},\n    \"title\": {\"type\": \"string\"},\n    \"description\": {\"typ"
    "e\": \"string\"},\n    \"default\": {},\n    \"multipleOf\": {\"type\": \"number\", \"minimum\": 0, "
    "\"exclusiveMinimum\": true},\n    \"max\": {\"type\": \"number\"},\n    \"exclusiveMaximum\": {"
    "\"type\": \"boolean\", \"default\": false},\n    \"minimum\": {\"type\": \"number\"},\n    \"exclusi"
    "veMinimum\": {\"type\": \"boolean\", \"default\": false},\n    \"maxLength\": {\"$ref\": \"#/definit"
    "ions/positiveInteger\"},\n    \"minLength\": {\"$ref\": \"#/definitions/positiveIntegerDefault0\"},"
    "\n    \"pattern\": {\"type\": \"string\", \"format\": \"regex\"},\n    \"additionalItems\": {\"anyOf"
    "\": [{\"type\": \"boolean\"}, {\"$ref\": \"#\"}], \"default\": {}},\n    \"items\": {\"anyOf\": [{\""
    "$ref\": \"#\"}, {\"$ref\": \"#/definitions/schemaArray\"}], \"default\": {}},\n    \"maxItems\": {\""
    "$ref\": \"#/definitions/positiveInteger\"},\n    \"minItems\": {\"$ref\": \"#/definitions/positiveIn"
    "tegerDefault0\"},\n    \"uniqueItems\": {\"type\": \"boolean\", \"default\": false},\n    \"maxPrope"
    "rties\": {\"$ref\": \"#/definitions/positiveInteger\"},\n    \"minProperties\": {\"$ref\": \"#/defin"
    "itions/positiveIntegerDefault0\"},\n    \"required\": {\"$ref\": \"#/definitions/stringArray\"},\n  "
    "  \"additionalProperties\": {\"anyOf\": [{\"type\": \"boolean\"}, {\"$ref\": \"#\"}], \"default\": {"
    "}},\n    \"definitions\": {\"type\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}, \"defa"
    "ult\": {}},\n    \"properties\": {\"type\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"},"
    " \"default\": {}},\n    \"patternProperties\": {\"type\": \"object\", \"additionalProperties\": {\"$"
    "ref\": \"#\"}, \"default\": {}},\n    \"dependencies\": {\"type\": \"object\", \"additionalPropertie"
    "s\": {\"anyOf\": [{\"$ref\": \"#\"}, {\"$ref\": \"#/definitions/stringArray\"}]}},\n    \"enum\": {"
    "\"type\": \"array\", \"minItems\": 1, \"uniqueItems\": true},\n    \"type\": {\"anyOf\": [{\"$ref\":"
    " \"#/definitions/simpleTypes\"}, {\"type\": \"array\", \"items\": {\"$ref\": \"#/definitions/simpleT"
    "ypes\"}, \"minItems\": 1, \"uniqueItems\": true}]},\n    \"format\": {\"type\": \"string\"},\n    \""
    "allOf\": {\"$ref\": \"#/definitions/schemaArray\"},\n    \"anyOf\": {\"$ref\": \"#/definitions/schem"
    "aArray\"},\n    \"oneOf\": {\"$ref\": \"#/definitions/schemaArray\"},\n    \"not\": {\"$ref\": \"#\""
    "}\n  },\n  \"dependencies\": {\"exclusiveMaximum\": [\"max\"], \"exclusiveMinimum\": [\"minimum"
    "\"]},\n  \"default\": {}\n}\n";

static const char s_draft_07[] =
    "{\n  \"$schema\": \"http://json-schema.org/draft-07/schema#\",\n  \"$id\": \"http://json-schema.org/"
    "draft-07/schema#\",\n  \"title\": \"Core schema meta-schema\",\n  \"definitions\": {\n    \"schemaAr"
    "ray\": {\"type\": \"array\", \"minItems\": 1, \"items\": {\"$ref\": \"#\"}},\n    \"nonNegativeInteg"
    "er\": {\"type\": \"integer\", \"minimum\": 0},\n    \"nonNegativeIntegerDefault0\": {\"allOf\": [{\""
    "$ref\": \"#/definitions/nonNegativeInteger\"}, {\"default\": 0}]},\n    \"simpleTypes\": {\"enum\": "
    "[\"array\", \"boolean\", \"integer\", \"null\", \"number\", \"object\", \"string\"]},\n    \"stringA"
    "rray\": {\"type\": \"array\", \"items\": {\"type\": \"string\"}, \"uniqueItems\": true, \"default\":"
    " []}\n  },\n  \"type\": [\"object\", \"boolean\"],\n  \"properties\": {\n    \"$id\": {\"type\": \"s"
    "tring\", \"format\": \"uri-reference\"},\n    \"$schema\": {\"type\": \"string\", \"format\": \"uri"
    "\"},\n    \"$ref\": {\"type\": \"string\", \"format\": \"uri-reference\"},\n    \"$comment\": {\"typ"
    "e\": \"string\"},\n    \"title\": {\"type\": \"string\"},\n    \"description\": {\"type\": \"string"
    "\"},\n    \"default\": true,\n    \"readOnly\": {\"type\": \"boolean\", \"default\": false},\n    \""
    "writeOnly\": {\"type\": \"boolean\", \"default\": false},\n    \"examples\": {\"type\": \"array\", "
    "\"items\": true},\n    \"multipleOf\": {\"type\": \"number\", \"exclusiveMinimum\": 0},\n    \"maxim"
    "um\": {\"type\": \"number\"},\n    \"exclusiveMaximum\": {\"type\": \"number\"},\n    \"minimum\": {"
    "\"type\": \"number\"},\n    \"exclusiveMinimum\": {\"type\": \"number\"},\n    \"maxLength\": {\"$re"
    "f\": \"#/definitions/nonNegativeInteger\"},\n    \"minLength\": {\"$ref\": \"#/definitions/nonNegati"
    "veIntegerDefault0\"},\n    \"pattern\": {\"type\": \"string\", \"format\": \"regex\"},\n    \"additi"
    "onalItems\": {\"$ref\": \"#\"},\n    \"items\": {\"anyOf\": [{\"$ref\": \"#\"}, {\"$ref\": \"#/defin"
    "itions/schemaArray\"}], \"default\": true},\n    \"maxItems\": {\"$ref\": \"#/definitions/nonNegativ"
    "eInteger\"},\n    \"minItems\": {\"$ref\": \"#/definitions/nonNegativeIntegerDefault0\"},\n    \"uni"
    "queItems\": {\"type\": \"boolean\", \"default\": false},\n    \"contains\": {\"$ref\": \"#\"},\n    "
    "\"maxProperties\": {\"$ref\": \"#/definitions/nonNegativeInteger\"},\n    \"minProperties\": {\"$ref"
    "\": \"#/definitions/nonNegativeIntegerDefault0\"},\n    \"required\": {\"$ref\": \"#/definitions/str"
    "ingArray\"},\n    \"additionalProperties\": {\"$ref\": \"#\"},\n    \"definitions\": {\"type\": \"ob"
    "ject\", \"additionalProperties\": {\"$ref\": \"#\"}, \"default\": {}},\n    \"properties\": {\"type"
    "\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}, \"default\": {}},\n    \"patternPropert"
    "ies\": {\"type\": \"object\", \"additionalProperties\": {\"$ref\": \"#\"}, \"propertyNames\": {\"for"
    "mat\": \"regex\"}, \"default\": {}},\n    \"dependencies\": {\"type\": \"object\", \"additionalPrope"
    "rties\": {\"anyOf\": [{\"$ref\": \"#\"}, {\"$ref\": \"#/definitions/stringArray\"}]}},\n    \"proper"
    "tyNames\": {\"$ref\": \"#\"},\n    \"const\": true,\n    \"enum\": {\"type\": \"array\", \"items\": "
    "true},\n    \"type\": {\"anyOf\": [{\"$ref\": \"#/definitions/simpleTypes\"}, {\"type\": \"array\", "
    "\"items\": {\"$ref\": \"#/definitions/simpleTypes\"}, \"minItems\": 1, \"uniqueItems\": true}]},\n  "
    "  \"format\": {\"type\": \"string\"},\n    \"contentMediaType\": {\"type\": \"string\"},\n    \"cont"
    "entEncoding\": {\"type\": \"string\"},\n    \"if\": {\"$ref\": \"#\"},\n    \"then\": {\"$ref\": \"#"
    "\"},\n    \"else\": {\"$ref\": \"#\"},\n    \"allOf\": {\"$ref\": \"#/definitions/schemaArray\"},\n "
    "   \"anyOf\": {\"$ref\": \"#/definitions/schemaArray\"},\n    \"oneOf\": {\"$ref\": \"#/definitions/"
    "schemaArray\"},\n    \"not\": {\"$ref\": \"#\"}\n  },\n  \"default\": true\n}\n";

// The meta-schemas that impero bundles, each its URL with no scheme and no `#`, and its text. The call reads draft 6
// as draft 7, and 2019-09 as 2020-12
static const char *const s_bundled[5][2] = {{"json-schema.org/draft-07/schema", s_draft_07},
                                            {"json-schema.org/draft-06/schema", s_draft_07},
                                            {"json-schema.org/draft-04/schema", s_draft_04},
                                            {"json-schema.org/draft/2020-12/schema", s_2020_12},
                                            {"json-schema.org/draft/2019-09/schema", s_2020_12}};

// the max bytes of a schema that the call reads, and the max tokens that it reads it in
#define CLI_SCHEMA_DOCUMENT_TEXT (1u << 22u)
#define CLI_SCHEMA_TOKENS (1u << 18u)

void cli_schema_store_begin(const CliSchemaStoreCtx *args)
{
    EMBED_CALL(json_tree.json_clear, JsonTreeCfg, .json = &args->store->json);
    args->store->documents = 0u;
    args->store->missings = 0u;
}

typedef struct
{
    const char *url;
    VerbaLinea *out;
    const char *text;
    unsigned long long size;
    char *stripped;
    const CliSchemaStore *store_read;
    const char *key;
    CliSchemaStore *store;
    unsigned long long *size_pointer;
    int *mapped;
    struct CliSchemaWork *work;
} SchemaStoreCtx;
// a URL as a key among those impero bundles, no scheme and no `#` and no `/` at its end, into `out`
EMBED_INLINE void store_url_key(const SchemaStoreCtx *args)
{
    const char *const scheme =
        cellul.find(&(CatenaFinitaCfg){.src = args->url, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES});
    const char *const rest = (scheme != EMBED_NULL) ? scheme + 3 : args->url;
    unsigned long long size = cellul.len(&(CatenaFinitaCfg){.src = rest, .cap = POOL_BYTES});
    size = EMBED_CALL(text_at_size_classes.back_end, TextAtSizeClassesCfg, .text = rest, .at = size, .set = "#/");
    mmgr_line_put_n(args->out, rest, size);
}

int cli_schema_cache_path(const CliSchemaUrlCtx *args)
{
    char folder[PATH_MAX_LEN];
    char schemas[PATH_MAX_LEN];
    char key[PATH_MAX_LEN];
    VerbaLinea line = {key, EMBED_SIZEOF(key), 0ULL};
    EMBED_CALL(store_url_key, SchemaStoreCtx, .work = args->work, .url = args->url, .out = &line);
    if (!EMBED_CALL(folder_internal.home_folder, FolderCtx, .folder_out = folder) || !mmgr_line_ok(&line))
    {
        return 0;
    }
    char name[PATH_MAX_LEN];
    VerbaLinea named = {name, EMBED_SIZEOF(name), 0ULL};
    for (unsigned long long at = 0ULL; at < line.at;)
    {
        unsigned long long length = 0ULL;
        const unsigned int character = EMBED_CALL(platform_text_at.character, TextAtCfg, .text = key, .size = line.at,
                                                  .at = at, .length = &length);
        // Explicit cast reads the byte as its code point
        const int allowed =
            ((character < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_ALPHA, .byte = (embed_u8)character})) ||
            ((character < 0x80u) && ascii.in(&(AsciiCfg){.type = MMGR_ASCII_NUM, .byte = (embed_u8)character})) ||
            (character == '.') || (character == '-');
        mmgr_line_ch(&named, allowed ? (char)character : '_');
        at += length;
    }
    mmgr_line_put(&named, ".json");
    if (mmgr_line_finish(&named) == 0u)
    {
        return 0;
    }
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = folder, .relative = "schemas", .joined = schemas);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = schemas, .relative = name, .joined = args->out_capacity);
    return 1;
}

// `size` bytes of JSON with their comments taken out, each by spaces, with a block's lines kept, into `stripped`, which
// has room for `size` bytes
EMBED_INLINE void store_strip(const SchemaStoreCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    int quoted = 0;
    for (unsigned long long at = 0ULL; at < size;)
    {
        if (quoted)
        {
            args->stripped[at] = text[at];
            if ((text[at] == '\\') && (at + 1u < size))
            {
                args->stripped[at + 1u] = text[at + 1u];
                at += 2u;
                continue;
            }
            quoted = (text[at] != '"');
            at += 1u;
            continue;
        }
        unsigned long long end = 0ULL;
        if (EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = text + at, .size = size - at,
                       .prefix = "//"))
        {
            end = EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = text + at, .length_value = size - at,
                             .required = "\n", .size = 1u, .at_pointer = &end)
                      ? at + end
                      : size;
            memor.set(&(MemoriaCfg){.dst = args->stripped + at, .val = ' ', .bytes = (embed_word)(end - at)});
            at = end;
            continue;
        }
        if (EMBED_CALL(text_size_prefix.starts, TextSizePrefixCfg, .text = text + at, .size = size - at,
                       .prefix = "/*"))
        {
            end = EMBED_CALL(text_size_at.find, TextSizeAtCfg, .text = text + at + 2u, .length_value = size - at - 2u,
                             .required = "*/", .size = 2u, .at_pointer = &end)
                      ? at + 2u + end + 2u
                      : size;
            for (unsigned long long one = at; one < end; one += 1u)
            {
                args->stripped[one] = (text[one] == '\n') ? '\n' : ' ';
            }
            at = end;
            continue;
        }
        quoted = (text[at] == '"');
        args->stripped[at] = text[at];
        at += 1u;
    }
}

// whether the store could not find `key` before
EMBED_INLINE int store_missing(const SchemaStoreCtx *args)
{
    for (unsigned int at = 0u; at < args->store_read->missings; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->store_read->missing[at], .other = args->key, .cap = POOL_BYTES}))
        {
            return 1;
        }
    }
    return 0;
}

// `key` recorded among those the store could not find
EMBED_INLINE void store_missed(const SchemaStoreCtx *args)
{
    if (args->store->missings < CLI_SCHEMA_MISSING)
    {
        VerbaLinea line = {args->store->missing[args->store->missings], PATH_MAX_LEN, 0ULL};
        mmgr_line_put(&line, args->key);
        (void)mmgr_line_finish(&line);
        args->store->missings += 1u;
    }
}

// the text of the document at `key`: the bundled meta-schemas first for a URL, and otherwise its file mapped where it
// lies, with 1 in `mapped`. Its bytes and size, EMBED_NULL where none is or its file is larger than
// CLI_SCHEMA_DOCUMENT_TEXT
EMBED_INLINE const char *store_text_get(const SchemaStoreCtx *args)
{
    unsigned long long *size = args->size_pointer;
    int *mapped = args->mapped;
    *mapped = 0;
    const char *path = args->key;
    char path_buf[PATH_MAX_LEN];
    if (cellul.find(&(CatenaFinitaCfg){.src = args->key, .cap = POOL_BYTES, .other = "://", .other_cap = POOL_BYTES}) !=
        EMBED_NULL)
    {
        char required[PATH_MAX_LEN];
        VerbaLinea line = {required, EMBED_SIZEOF(required), 0ULL};
        EMBED_CALL(store_url_key, SchemaStoreCtx, .work = args->work, .url = args->key, .out = &line);
        for (unsigned int at = 0u; at < 5u; at += 1u)
        {
            if ((cellul.len(&(CatenaFinitaCfg){.src = s_bundled[at][0], .cap = POOL_BYTES}) == line.at) &&
                (memor.cmp(&(MemoriaCfg){.src = s_bundled[at][0], .other = required, .bytes = line.at}) == 0))
            {
                *size = cellul.len(&(CatenaFinitaCfg){.src = s_bundled[at][1], .cap = POOL_BYTES});
                return s_bundled[at][1];
            }
        }
        if (!EMBED_CALL(cli_schema_url_internal.cache_path, CliSchemaUrlCtx, .work = args->work, .url = args->key,
                        .out_capacity = path_buf))
        {
            return EMBED_NULL;
        }
        path = path_buf;
    }
    const unsigned char *const bytes = EMBED_CALL(path_internal.file_alloc, CommandLinePathCtx, .path = path,
                                                  .size_pointer = size, .owner = g_schema_owner);
    if ((bytes != EMBED_NULL) && (*size > CLI_SCHEMA_DOCUMENT_TEXT))
    {
        g_platform_guard->buf_release((void *)(embed_word)bytes, g_schema_owner);
        return EMBED_NULL;
    }
    *mapped = (bytes != EMBED_NULL);
    return (const char *)bytes;
}

// `size` bytes of a schema's `text` read into the store's tree. The call takes its comments out in a cell of its size,
// and its tokens in a cell of their count. It gives both back after. Its root, JSON_NONE where the call could not
// read it
EMBED_INLINE unsigned int store_read(const SchemaStoreCtx *args)
{
    const char *text = args->text;
    unsigned long long size = args->size;
    char *const stripped = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_schema_owner);
    if (stripped == EMBED_NULL)
    {
        return JSON_NONE;
    }
    EMBED_CALL(store_strip, SchemaStoreCtx, .work = args->work, .text = text, .size = size, .stripped = stripped);
    const unsigned int tokens_max =
        EMBED_CALL(json_tree_text.json_tokens_count, JsonTreeTextCfg, .text = stripped, .size = size) + 1u;
    CfgJsonToken *const tokens = (tokens_max <= CLI_SCHEMA_TOKENS)
                                     ? g_platform_guard->temporary_buf_alloc(
                                           (unsigned long long)tokens_max * EMBED_SIZEOF(CfgJsonToken), g_schema_owner)
                                     : EMBED_NULL;
    unsigned int root = JSON_NONE;
    if ((tokens != EMBED_NULL) && EMBED_CALL(json_tree_nodes.json_capacity, JsonTreeNodesCfg,
                                             .json = &args->store->json, .nodes = tokens_max, .text_u64 = size))
    {
        char why[256];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        root =
            EMBED_CALL(json_tree_text_size_tokens.json_read, JsonTreeTextSizeTokensCfg, .json = &args->store->json,
                       .text = stripped, .size = size, .tokens = tokens, .tokens_max = tokens_max, .err_msg = &err_msg);
        root = args->store->json.full ? JSON_NONE : root;
    }
    g_platform_guard->buf_release(tokens, g_schema_owner);
    g_platform_guard->buf_release(stripped, g_schema_owner);
    return root;
}

unsigned int cli_schema_load(const CliSchemaStoreCtx *args)
{
    for (unsigned int at = 0u; at < args->store->documents; at += 1u)
    {
        if (cellul.eq(&(CatenaFinitaCfg){.src = args->store->key[at], .other = args->key_read, .cap = POOL_BYTES}))
        {
            return args->store->root[at];
        }
    }
    if ((args->store->documents >= CLI_SCHEMA_DOCUMENTS) ||
        EMBED_CALL(store_missing, SchemaStoreCtx, .work = args->work, .store_read = args->store, .key = args->key_read))
    {
        return CLI_SCHEMA_NONE;
    }
    unsigned long long size = 0ULL;
    int mapped = 0;
    const char *const text = EMBED_CALL(store_text_get, SchemaStoreCtx, .work = args->work, .key = args->key_read,
                                        .size_pointer = &size, .mapped = &mapped);
    const unsigned int root =
        ((text != EMBED_NULL) && EMBED_CALL(json_tree_size.utf8_valid, JsonTreeSizeCfg, .bytes = text, .size = size))
            ? EMBED_CALL(store_read, SchemaStoreCtx, .work = args->work, .store = args->store, .text = text,
                         .size = size)
            : JSON_NONE;
    if (mapped)
    {
        g_platform_guard->buf_release((void *)(embed_word)((const unsigned char *)text), g_schema_owner);
    }
    if (root == JSON_NONE)
    {
        EMBED_CALL(store_missed, SchemaStoreCtx, .work = args->work, .store = args->store, .key = args->key_read);
        return CLI_SCHEMA_NONE;
    }
    VerbaLinea line = {args->store->key[args->store->documents], PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, args->key_read);
    (void)mmgr_line_finish(&line);
    args->store->root[args->store->documents] = root;
    args->store->documents += 1u;
    return root;
}
