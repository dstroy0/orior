// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// xml_test.c: the check of the read of XML. The first pass counts the most nodes and attributes, and a 0 byte is no
// text. The second pass puts the elements in the order of the file, each child after its parent, with the place past
// its last child. It passes over the declaration, comments and a DOCTYPE. It keeps CDATA as it is, and drops a run of
// blanks.
//
// An attribute takes either quote. A text gives its named and number entities back as their bytes. Markup that does not
// close, an end tag of another name, and an element left open are refusals at their line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/xml.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 32u

static Reddo2dXmlNode s_nodes[CHECK_NODES];
static Reddo2dXmlAttribute s_attributes[CHECK_ATTRIBUTES];
static Reddo2dXml s_xml;

// The art of the check. It has a declaration, a DOCTYPE with a `>` in its brackets, and a comment. Then it has an svg
// element with a group, a path that closes itself, a text with entities, and CDATA
static const char s_art[] = "<?xml version=\"1.0\"?>\n"
                            "<!DOCTYPE svg [ <!ENTITY e \"x>y\"> ]>\n"
                            "<!-- art of the check -->\n"
                            "<svg width='64' height=\"32\">\n"
                            "  <g id=\"arm\">\n"
                            "    <path d=\"M0 0L4 4\" fill = \"#c03030\"/>\n"
                            "  </g>\n"
                            "  <text>A &lt;b&gt; &#65;&#x263A;</text>\n"
                            "  <style><![CDATA[.a { fill: red; }]]></style>\n"
                            "</svg>\n";

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the text `text` read into the tables of the check: the answer, with the line of a refusal into `line`
static unsigned int read_of(const char *text, unsigned int *line)
{
    s_xml.nodes = s_nodes;
    s_xml.nodes_room = CHECK_NODES;
    s_xml.attributes = s_attributes;
    s_xml.attributes_room = CHECK_ATTRIBUTES;
    *line = 0u;
    return EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = text, .length = length_of(text), .xml = &s_xml,
                      .line_out = line);
}

// whether the piece of the check's file is the terminated `name`
static int piece_is(Reddo2dXmlPiece piece, const char *name)
{
    return EMBED_CALL(reddo2d_xml.is, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = piece, .name = name);
}

// the value of the attribute `name` of the node `node`, with its entities put back, into `out` of 64 bytes: 1 where
// the node has it and it fits
static int value_of(unsigned int node, const char *name, char *out)
{
    const unsigned int at =
        EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = &s_xml, .node = node, .name = name);
    return (at != REDDO2D_NONE) &&
           (EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = s_xml.attributes[at].value,
                       .out = out, .room = 64u) != REDDO2D_NONE);
}

// whether the terminated texts are the same
static int same(const char *one, const char *other)
{
    return EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = one, .other = other, .cap = 4096u);
}

static void art_checked(void)
{
    unsigned int nodes = 0u;
    unsigned int attributes = 0u;
    cli_check((EMBED_CALL(reddo2d_xml.counted, Reddo2dXmlCfg, .text = s_art, .length = length_of(s_art),
                          .nodes_out = &nodes, .attributes_out = &attributes) == REDDO2D_READ) &&
                  (nodes >= 8u) && (nodes <= CHECK_NODES) && (attributes >= 5u),
              "the first pass counts room for each node and each attribute");
    const char with_zero[4] = {'<', 'a', '\0', '>'};
    cli_check(EMBED_CALL(reddo2d_xml.counted, Reddo2dXmlCfg, .text = with_zero, .length = 4u, .nodes_out = &nodes,
                         .attributes_out = &attributes) == REDDO2D_NOT_TEXT,
              "a text that holds a 0 byte is no text");
    unsigned int line = 0u;
    cli_check(read_of(s_art, &line) == REDDO2D_READ, "the art reads whole");
    // the nodes in order: svg, g, path, text, its run, style, its CDATA
    cli_check((s_xml.nodes_count == 7u) && piece_is(s_nodes[0].name, "svg") && piece_is(s_nodes[1].name, "g") &&
                  piece_is(s_nodes[2].name, "path") && piece_is(s_nodes[3].name, "text") &&
                  (s_nodes[4].kind == REDDO2D_XML_TEXT) && piece_is(s_nodes[5].name, "style") &&
                  (s_nodes[6].kind == REDDO2D_XML_TEXT) && (s_nodes[6].cdata == 1u),
              "the elements and runs come in the order of the file, with no declaration, comment, DOCTYPE or blanks");
    cli_check((s_nodes[0].parent == REDDO2D_NONE) && (s_nodes[0].end == 7u) && (s_nodes[1].parent == 0u) &&
                  (s_nodes[1].end == 3u) && (s_nodes[2].parent == 1u) && (s_nodes[2].end == 3u) &&
                  (s_nodes[2].depth == 2u) && (s_nodes[4].parent == 3u),
              "each node knows its parent, its depth, and the place past its last child");
    char value[64];
    cli_check(value_of(0u, "width", value) && same(value, "64") && value_of(0u, "height", value) && same(value, "32") &&
                  value_of(2u, "fill", value) && same(value, "#c03030") &&
                  (EMBED_CALL(reddo2d_xml.attribute, Reddo2dXmlCfg, .xml_read = &s_xml, .node = 2u, .name = "stroke") ==
                   REDDO2D_NONE),
              "an attribute takes either quote and blanks round its =, and an element without it gives none");
    cli_check((EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = s_nodes[4].text,
                          .out = value, .room = 64u) == 10u) &&
                  same(value, "A <b> A\xe2\x98\xba"),
              "a text gives its named and number entities back as their bytes");
    cli_check((EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = s_nodes[6].text,
                          .cdata = 1u, .out = value, .room = 64u) != REDDO2D_NONE) &&
                  same(value, ".a { fill: red; }"),
              "CDATA stays as it is");
    cli_check(EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = s_nodes[4].text,
                         .out = value, .room = 8u) == REDDO2D_NONE,
              "a text past its room gives nothing");
    cli_check(EMBED_CALL(reddo2d_xml.line, Reddo2dXmlCfg, .xml_read = &s_xml, .at = s_nodes[2].at) == 6u,
              "a node knows the line of its file");
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((read_of("<a>\n<b>\n</a>", &line) == REDDO2D_MARKUP) && (line == 3u),
              "an end tag of another name is a refusal at its line");
    cli_check((read_of("<a>\n<b/>\n", &line) == REDDO2D_MARKUP) && (line == 1u),
              "an element left open at the end is a refusal at its own line");
    cli_check((read_of("<a>\n<!-- open\n</a>", &line) == REDDO2D_MARKUP) && (line == 2u),
              "a comment that does not close is a refusal");
    cli_check((read_of("<a b=c/>", &line) == REDDO2D_MARKUP) && (read_of("<a b/>", &line) == REDDO2D_MARKUP) &&
                  (read_of("<a b='c/>", &line) == REDDO2D_MARKUP) && (read_of("< a/>", &line) == REDDO2D_MARKUP) &&
                  (read_of("</a>", &line) == REDDO2D_MARKUP),
              "an attribute with no quote, no = or no close, a tag with no name, and a lone end tag are refusals");
    cli_check(read_of("<a>&bogus;</a>", &line) == REDDO2D_READ, "the read keeps entities as they are");
    char value[64];
    cli_check(EMBED_CALL(reddo2d_xml.unescaped, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = s_nodes[1].text,
                         .out = value, .room = 64u) == REDDO2D_NONE,
              "an entity with no meaning gives nothing");
    s_xml.nodes_room = 1u;
    cli_check(EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = "<a><b/></a>", .length = 11u, .xml = &s_xml,
                         .line_out = &line) == REDDO2D_TABLE_FULL,
              "a table with no room is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    art_checked();
    refusals_checked();
    return cli_on_check();
}
