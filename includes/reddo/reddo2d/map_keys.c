// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_keys.c: the place of each key of a layer in the text of its file, for an editor that writes the key. The parse
// is the parse of the read, and the walk finds the layer in the order of the read. A key of TMX is an attribute of the
// element of the layer. A key of TMJ is a member of the object of the layer
#include "map_internal.h"

// the names of the keys, in the order of REDDO2D_MAP_KEYS
static const char *const s_key_names[REDDO2D_MAP_KEYS] = {"offsetx",   "offsety", "parallaxx",
                                                          "parallaxy", "opacity", "visible"};

// The key `name` of the element `node` of `xml` into `key`. A removal takes the attribute and the blank before it. A
// write goes after the last attribute, or after the name of an element with none
static void keys_tmx_place(const Reddo2dXml *xml, unsigned int node, const char *name, Reddo2dMapKey *key)
{
    const Reddo2dXmlNode *const element = &xml->nodes[node];
    const unsigned int attribute =
        EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = xml, .node = node, .name = name);
    if (attribute == REDDO2D_NONE)
    {
        const Reddo2dXmlPiece last = (element->attributes == 0u)
                                         ? element->name
                                         : xml->attributes[element->first_attribute + element->attributes - 1u].value;
        const unsigned int quote = (element->attributes == 0u) ? 0u : 1u;
        *key = (Reddo2dMapKey){.key = name, .from = last.at + last.length + quote, .to = last.at + last.length + quote};
        return;
    }
    const Reddo2dXmlAttribute *const found = &xml->attributes[attribute];
    *key = (Reddo2dMapKey){.key = name,
                           .given = 1u,
                           .at = found->value.at,
                           .length = found->value.length,
                           .from = found->name.at - 1u,
                           .to = found->value.at + found->value.length + 1u};
}

// the byte past the value token `value` of `source`, past the close quote of a string
static unsigned int keys_tmj_end(const MapSource *source, unsigned int value)
{
    const unsigned int quote = (source->tokens[value].type == CFG_JSON_STRING) ? 1u : 0u;
    // a token of a map file lies inside its text, whose length is an unsigned int
    return (unsigned int)source->tokens[value].end + quote;
}

// The key `name` of the object `node` of `source` into `key`. A removal of a member before the last takes it and its
// comma, up to the name of the next member. A removal of the last member takes the comma before it. A write goes after
// the open brace of the object, with a comma after it, since a layer always has members
static void keys_tmj_place(const MapSource *source, unsigned int node, const char *name, Reddo2dMapKey *key)
{
    const CfgJsonToken *const tokens = source->tokens;
    // a token of a map file lies inside its text, whose length is an unsigned int
    const unsigned int open = (unsigned int)tokens[node].start + 1u;
    *key = (Reddo2dMapKey){.key = name, .from = open, .to = open, .json = 1u};
    unsigned int name_token = node + 1u;
    unsigned int before = 0u;
    for (unsigned int member = 0u; member < tokens[node].count; member += 1u)
    {
        const unsigned int value = name_token + 1u;
        const unsigned int next = tokens[value].next;
        const int last = (member + 1u) == tokens[node].count;
        if (cfg_json_names(source->text, &tokens[name_token], name))
        {
            const unsigned int quote = (tokens[value].type == CFG_JSON_STRING) ? 1u : 0u;
            // a token of a map file lies inside its text, whose length is an unsigned int
            const unsigned int at = (unsigned int)tokens[value].start;
            const unsigned int name_at = (unsigned int)tokens[name_token].start - 1u;
            const unsigned int next_at = last ? 0u : ((unsigned int)tokens[next].start - 1u);
            const unsigned int first = (last && (member > 0u)) ? keys_tmj_end(source, before) : name_at;
            *key = (Reddo2dMapKey){.key = name,
                                   .given = 1u,
                                   .at = at,
                                   .length = keys_tmj_end(source, value) - quote - at,
                                   .from = first,
                                   .to = last ? keys_tmj_end(source, value) : next_at,
                                   .json = 1u};
        }
        before = value;
        name_token = next;
    }
}

unsigned int reddo2d_map_keys(const Reddo2dMapCfg *args)
{
    MapParse parse;
    unsigned int line = 0u;
    const unsigned int answer = map_parsed(args->text, args->length, &parse, args->owner, &line);
    const int tmx = parse.source.kind == REDDO2D_MAP_TMX;
    unsigned int layers = 0u;
    unsigned int node = (answer != REDDO2D_READ)
                            ? REDDO2D_NONE
                            : (tmx ? map_tmx_layer_node(&parse.xml, 0u) : map_tmj_layer_node(&parse.source, 0u));
    while ((node != REDDO2D_NONE) && (layers < REDDO2D_MAP_LAYERS))
    {
        Reddo2dMapKey *const keys = &args->keys_out[layers * REDDO2D_MAP_KEYS];
        for (unsigned int key = 0u; key < REDDO2D_MAP_KEYS; key += 1u)
        {
            if (tmx)
            {
                keys_tmx_place(&parse.xml, node, s_key_names[key], &keys[key]);
            }
            else
            {
                keys_tmj_place(&parse.source, node, s_key_names[key], &keys[key]);
            }
        }
        layers += 1u;
        node = tmx ? map_tmx_layer_node(&parse.xml, layers) : map_tmj_layer_node(&parse.source, layers);
    }
    map_parse_ended(&parse, args->owner);
    *args->layers_out = (node == REDDO2D_NONE) ? layers : 0u;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    return (node == REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
}
