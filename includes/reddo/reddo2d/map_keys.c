// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// map_keys.c: the place of each key of a layer in the text of its file, and the place of each layer. An editor writes
// the key or moves the layer at these places. The parse is the parse of the read, and the walk finds the layer in the
// order of the read. A key of TMX is an attribute of the element of the layer. A key of TMJ is a member of the object
// of the layer
#include "map_internal.h"

// the names of the keys, in the order of REDDO2D_MAP_KEYS, and the place of the tint, whose value in TMJ is a string
static const char *const s_key_names[REDDO2D_MAP_KEYS] = {"offsetx", "offsety", "parallaxx", "parallaxy",
                                                          "opacity", "visible", "tintcolor"};
#define KEYS_TINT 6u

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

// The key at `place` of s_key_names of the object `node` of `source` into `key`. A removal of a member before the last
// takes it and its comma, up to the name of the next member. A removal of the last member takes the comma before it. A
// write goes after the open brace of the object, with a comma after it, since a layer always has members
static void keys_tmj_place(const MapSource *source, unsigned int node, unsigned int place, Reddo2dMapKey *key)
{
    const CfgJsonToken *const tokens = source->tokens;
    const char *const name = s_key_names[place];
    // a token of a map file lies inside its text, whose length is an unsigned int
    const unsigned int open = (unsigned int)tokens[node].start + 1u;
    const unsigned int quoted = (place == KEYS_TINT) ? 1u : 0u;
    *key = (Reddo2dMapKey){.key = name, .from = open, .to = open, .json = 1u, .quoted = quoted};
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
                                   .json = 1u,
                                   .quoted = (quote == 0u) ? quoted : 0u};
        }
        before = value;
        name_token = next;
    }
}

// The node of the layer `layer` of the parse into `node_out`, REDDO2D_NONE past the last layer, and its parent into
// `parent_out`. The answer is REDDO2D_READ or REDDO2D_NO_CELL
static unsigned int keys_layer_node(const MapParse *parse, unsigned int layer, const CellOwner *owner,
                                    unsigned int *node_out, unsigned int *parent_out)
{
    if (parse->source.kind != REDDO2D_MAP_TMX)
    {
        return map_tmj_layer_node(&parse->source, layer, owner, node_out, parent_out);
    }
    const unsigned int node = map_tmx_layer_node(&parse->xml, layer);
    *node_out = node;
    *parent_out = (node == REDDO2D_NONE) ? REDDO2D_NONE : parse->xml.nodes[node].parent;
    return REDDO2D_READ;
}

// The place of the layer `layer` at the node `node` of the parse into `places`, after each layer before it. The walk
// goes back to the last layer with the same parent, and the place is one past the place of that layer
static void keys_place_put(const MapParse *parse, unsigned int node, unsigned int parent, Reddo2dMapLayerPlace *places,
                           unsigned int layer)
{
    unsigned int after = layer;
    while ((after > 0u) && (places[after - 1u].parent != parent))
    {
        after -= 1u;
    }
    const unsigned int before = (after == 0u) ? REDDO2D_NONE : (after - 1u);
    const unsigned int place = (before == REDDO2D_NONE) ? 0u : (places[before].place + 1u);
    // a token of a map file lies inside its text, whose length is an unsigned int
    places[layer] = (parse->source.kind == REDDO2D_MAP_TMX)
                        ? (Reddo2dMapLayerPlace){.from = parse->xml.nodes[node].at,
                                                 .to = parse->xml.nodes[node].end_at,
                                                 .parent = parent,
                                                 .place = place,
                                                 .before = before}
                        : (Reddo2dMapLayerPlace){.from = (unsigned int)parse->source.tokens[node].start,
                                                 .to = (unsigned int)parse->source.tokens[node].end,
                                                 .parent = parent,
                                                 .place = place,
                                                 .before = before};
}

unsigned int reddo2d_map_keys(const Reddo2dMapCfg *args)
{
    MapParse parse;
    unsigned int line = 0u;
    unsigned int answer = map_parsed(args->text, args->length, &parse, args->owner, &line);
    const int tmx = parse.source.kind == REDDO2D_MAP_TMX;
    unsigned int layers = 0u;
    unsigned int parent = REDDO2D_NONE;
    unsigned int node = REDDO2D_NONE;
    answer = (answer == REDDO2D_READ) ? keys_layer_node(&parse, 0u, args->owner, &node, &parent) : answer;
    while ((node != REDDO2D_NONE) && (layers < REDDO2D_MAP_LAYERS))
    {
        keys_place_put(&parse, node, parent, args->places_out, layers);
        Reddo2dMapKey *const keys = &args->keys_out[layers * REDDO2D_MAP_KEYS];
        for (unsigned int key = 0u; key < REDDO2D_MAP_KEYS; key += 1u)
        {
            if (tmx)
            {
                keys_tmx_place(&parse.xml, node, s_key_names[key], &keys[key]);
            }
            else
            {
                keys_tmj_place(&parse.source, node, key, &keys[key]);
            }
        }
        layers += 1u;
        answer = keys_layer_node(&parse, layers, args->owner, &node, &parent);
    }
    map_parse_ended(&parse, args->owner);
    *args->layers_out = ((answer == REDDO2D_READ) && (node == REDDO2D_NONE)) ? layers : 0u;
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    return (node == REDDO2D_NONE) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
}
