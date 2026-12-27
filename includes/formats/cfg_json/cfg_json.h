// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef CFG_JSON_H
#define CFG_JSON_H

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

// The most levels of objects and arrays that cfg_json_parse and cfg_json_parse_metadata take. A caller that calls
// itself for each level, as json_tree.c does, has its bound from it
#define CFG_JSON_DEPTH 32u

    typedef enum
    {
        CFG_JSON_OBJECT = 0,
        CFG_JSON_ARRAY = 1,
        CFG_JSON_STRING = 2,
        CFG_JSON_NUMBER = 3,
        CFG_JSON_TRUE = 4,
        CFG_JSON_FALSE = 5,
        CFG_JSON_NULL = 6
    } CfgJsonType;

    typedef struct
    {
        CfgJsonType type;
        embed_word start;
        embed_word end;
        unsigned int count;
        unsigned int next;
    } CfgJsonToken;

    typedef struct
    {
        unsigned int tokens;
        embed_word line;
        embed_word column;
        const char *reason;
    } CfgJsonParse;

    // The tokens of the `length` bytes of JSON at `text` at max, counted before a parse takes their table. The count
    // holds each string, object, array, number and literal. A text that does not parse counts no fewer than a parse
    // reaches
    unsigned int cfg_json_tokens_counted(const char *text, embed_word length);

    int cfg_json_parse(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                       CfgJsonParse *parse);

    int cfg_json_parse_metadata(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                                CfgJsonParse *parse);

    // The same as cfg_json_parse_metadata, with no bound on the levels. A caller must not call itself for each level.
    // The tokens of a text that does not parse are not for a read
    int cfg_json_parse_nested(const char *text, embed_word length, CfgJsonToken *tokens, unsigned int capacity,
                              CfgJsonParse *parse);

    int cfg_json_names(const char *text, const CfgJsonToken *token, const char *name);

    int cfg_json_unsigned(const char *text, const CfgJsonToken *token, unsigned long long *value);

    int cfg_json_string(const char *text, const CfgJsonToken *token, char *out, embed_word capacity);

    unsigned int cfg_json_member(const char *text, const CfgJsonToken *tokens, unsigned int object, const char *name);

#ifdef __cplusplus
}
#endif

#endif
