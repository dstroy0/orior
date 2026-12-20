// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_document_test.c: the check of the document of SVG. The count gives the tables that the read fills. The read gives
// the shapes in the order that they draw, with their transforms, their numbers and their groups. A `use` draws what it
// names with its own style and its own name, and a `symbol` and a `switch` draw as SVG gives.
//
// A viewBox maps into its viewport as preserveAspectRatio gives. A chain finds its group, and an id finds its element.
// An href that names nothing, a `use` inside what it names, and an id or a name that comes twice are refusals. So are a
// chain past its bound, a size below 0, a bad viewBox, and a table with no room
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_NODES 96u
#define CHECK_ATTRIBUTES 160u
#define CHECK_RULES 8u
#define CHECK_SHAPES 16u
#define CHECK_GROUPS 16u
#define CHECK_IDS 16u

static Reddo2dXmlNode s_nodes[CHECK_NODES];
static Reddo2dXmlAttribute s_attributes[CHECK_ATTRIBUTES];
static Reddo2dXml s_xml;
static Reddo2dSvgRule s_rules[CHECK_RULES];
static unsigned int s_rules_count;
static Reddo2dSvgShape s_shapes[CHECK_SHAPES];
static Reddo2dSvgGroup s_groups[CHECK_GROUPS];
static Reddo2dNameKey s_names[CHECK_GROUPS];
static Reddo2dSvgId s_ids[CHECK_IDS];
static Reddo2dSvgDocument s_document;
static unsigned int s_counts[5];
static Reddo2dSvgResource s_resources[CHECK_SHAPES];
static Reddo2dSvgLayer s_layers[CHECK_SHAPES];

// the art of the check
static const char s_art[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"200\" height=\"100\" viewBox=\"0 0 100 50\">\n"
    "<defs>\n"
    "<symbol id=\"dot\" viewBox=\"0 0 10 10\"><circle id=\"core\" cx=\"5\" cy=\"5\" r=\"5\"/></symbol>\n"
    "<rect id=\"block\" width=\"4\" height=\"2\"/>\n"
    "</defs>\n"
    "<g id=\"hero\" transform=\"translate(10 5)\">\n"
    "<g id=\"arm\"><rect id=\"sleeve\" x=\"1\" y=\"2\" width=\"10\" height=\"20\" rx=\"3\"/><path d=\"M0 0 L1 "
    "1\"/></g>\n"
    "<circle cx=\"50%\" cy=\"50%\" r=\"10%\" style=\"display: none\"/>\n"
    "<ellipse cx=\"1\" cy=\"2\" ry=\"4\"/>\n"
    "</g>\n"
    "<use id=\"left\" xlink:href=\"#dot\" x=\"5\" y=\"5\" width=\"20\" height=\"20\" fill=\"red\"/>\n"
    "<use href=\"#block\" x=\"1\"/>\n"
    "<switch><foo/><line x1=\"0\" y1=\"0\" x2=\"1\" y2=\"1\"/><rect width=\"1\" height=\"1\"/></switch>\n"
    "<polygon points=\"\"/><rect width=\"0\" height=\"5\"/>\n"
    "<text x=\"3\" y=\"4\">hi<tspan>there</tspan></text>\n"
    "<image href=\"a.png\" width=\"8\" height=\"8\"/>\n"
    "</svg>\n";

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text read as XML with its sheet, then counted, then read as a document with room for `shapes` shapes. The
// answer is the first refusal, with its line into `line`
static unsigned int document_of(const char *text, unsigned int shapes, unsigned int *line)
{
    s_xml.nodes = s_nodes;
    s_xml.nodes_room = CHECK_NODES;
    s_xml.attributes = s_attributes;
    s_xml.attributes_room = CHECK_ATTRIBUTES;
    *line = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = text, .length = length_of(text),
                                     .xml = &s_xml, .line_out = line);
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_svg_style.sheet_read, Reddo2dSvgStyleCfg, .xml_read = &s_xml, .rules = s_rules,
                              .rules_room = CHECK_RULES, .count_out = &s_rules_count, .owner = g_view_owner,
                              .line_out = line)
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_svg_document.counted, Reddo2dSvgDocumentCfg, .xml_read = &s_xml,
                              .rules_read = s_rules, .rules_count = s_rules_count, .shapes_out = &s_counts[0],
                              .layers_out = &s_counts[3], .resources_out = &s_counts[4], .groups_out = &s_counts[1],
                              .ids_out = &s_counts[2], .owner = g_view_owner, .line_out = line)
                 : answer;
    s_document = (Reddo2dSvgDocument){.shapes = s_shapes,
                                      .shapes_room = shapes,
                                      .groups = s_groups,
                                      .groups_room = CHECK_GROUPS,
                                      .layers = s_layers,
                                      .layers_room = CHECK_SHAPES,
                                      .resources = s_resources,
                                      .resources_room = CHECK_SHAPES,
                                      .names = s_names,
                                      .ids = s_ids,
                                      .ids_room = CHECK_IDS};
    return (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_svg_document.read, Reddo2dSvgDocumentCfg, .xml_read = &s_xml,
                                                 .rules_read = s_rules, .rules_count = s_rules_count,
                                                 .document = &s_document, .owner = g_view_owner, .line_out = line)
                                    : answer;
}

// whether two floats lie within a thousandth of each other
static int near(float one, float other)
{
    const float gap = one - other;
    return (gap < 0.001f) && (gap > -0.001f);
}

// whether the transform of the shape `shape` scales by `scale_x` and `scale_y` and moves by `move_x` and `move_y`
static int moved(unsigned int shape, float scale_x, float scale_y, float move_x, float move_y)
{
    const VectorTransform *const transform = &s_shapes[shape].transform;
    return near(transform->scale_x, scale_x) && near(transform->scale_y, scale_y) && near(transform->skew_x, 0.0f) &&
           near(transform->skew_y, 0.0f) && near(transform->move_x, move_x) && near(transform->move_y, move_y);
}

// the group whose name is `name`
static unsigned int group_of(const char *name)
{
    return EMBED_CALL(reddo2d_svg_document.group, Reddo2dSvgDocumentCfg, .document_read = &s_document, .name = name);
}

static void walk_checked(void)
{
    unsigned int line = 0u;
    cli_check(document_of(s_art, CHECK_SHAPES, &line) == REDDO2D_READ, "the art reads as a document");
    cli_check((s_counts[0] == 9u) && (s_counts[1] == 5u) && (s_counts[2] == 7u) && (s_document.shapes_count == 9u) &&
                  (s_document.groups_count == 5u) && (s_document.ids_count == 7u),
              "the count gives the shapes, the groups and the ids that the read fills");
    cli_check(near(s_document.width, 200.0f) && near(s_document.height, 100.0f),
              "the top svg gives the size of the document");
    const unsigned int kinds[9] = {REDDO2D_SVG_RECT,   REDDO2D_SVG_PATH, REDDO2D_SVG_ELLIPSE,
                                   REDDO2D_SVG_CIRCLE, REDDO2D_SVG_RECT, REDDO2D_SVG_LINE,
                                   REDDO2D_SVG_TEXT,   REDDO2D_SVG_TEXT, REDDO2D_SVG_IMAGE};
    int each = 1;
    for (unsigned int at = 0u; at < 9u; at += 1u)
    {
        each = each && (s_shapes[at].kind == kinds[at]);
    }
    cli_check(each, "the shapes draw in the order of the file, past defs, display none, a size of 0 and no points");
    cli_check(moved(0u, 2.0f, 2.0f, 20.0f, 10.0f) && near(s_shapes[0].numbers[4], 3.0f) &&
                  near(s_shapes[0].numbers[5], 3.0f) && near(s_shapes[0].viewport_width, 100.0f),
              "the viewBox scales, the group moves, and a radius that a rect does not give takes the other");
    cli_check(near(s_shapes[2].numbers[2], 4.0f) && near(s_shapes[2].numbers[3], 4.0f),
              "a radius that an ellipse does not give takes the other");
    cli_check(moved(3u, 4.0f, 4.0f, 10.0f, 10.0f) && (s_shapes[3].style.fill.color == 0xffff0000u) &&
                  near(s_shapes[3].viewport_width, 10.0f),
              "a use draws its symbol at its place and size, and the symbol takes the style of the use");
    cli_check(moved(4u, 2.0f, 2.0f, 2.0f, 0.0f) && near(s_shapes[4].numbers[2], 4.0f),
              "a use draws an element of defs at its place");
    const VectorTransform *const text_place = &s_shapes[6].transform;
    const float *const first = s_shapes[6].numbers;
    const float *const second = s_shapes[7].numbers;
    cli_check(near(text_place->scale_x, 2.0f) && (s_shapes[6].data.length == 2u) && near(first[0], 3.0f) &&
                  near(first[1], 4.0f) && near(first[4], 2.0f) && (s_shapes[7].data.length == 5u) &&
                  near(second[4], 0.0f) && (s_shapes[8].data.length == 5u) && near(s_shapes[8].numbers[2], 8.0f),
              "a switch draws its first child that SVG draws, each run of a text is a shape, and so is an image");
}

static void groups_checked(void)
{
    const unsigned int hero = group_of("hero");
    const unsigned int arm = group_of("hero.arm");
    const unsigned int sleeve = group_of("hero.arm.sleeve");
    const unsigned int left = group_of("left");
    const unsigned int core = group_of("left.core");
    cli_check((hero != REDDO2D_NONE) && (arm != REDDO2D_NONE) && (sleeve != REDDO2D_NONE) && (left != REDDO2D_NONE) &&
                  (core != REDDO2D_NONE) && (group_of("dot") == REDDO2D_NONE) && (group_of("block") == REDDO2D_NONE),
              "a group takes the chain of its ids, and what a use names takes the name of the use");
    cli_check((s_groups[hero].first_shape == 0u) && (s_groups[hero].shapes == 3u) && (s_groups[arm].shapes == 2u) &&
                  (s_groups[sleeve].shapes == 1u) && (s_groups[core].first_shape == 3u) &&
                  (s_groups[left].shapes == 1u),
              "a group holds the run of its shapes");
    cli_check((s_groups[sleeve].parent == arm) && (s_groups[arm].parent == hero) &&
                  (s_groups[hero].parent == REDDO2D_NONE) && (s_shapes[0].group == sleeve) &&
                  (s_shapes[1].group == arm),
              "a group and a shape know their group");
    const unsigned int node = EMBED_CALL(reddo2d_svg_document.id, Reddo2dSvgDocumentCfg, .document_read = &s_document,
                                         .id = "sleeve", .length = 6u);
    cli_check((node == s_shapes[0].node) &&
                  (EMBED_CALL(reddo2d_svg_document.id, Reddo2dSvgDocumentCfg, .document_read = &s_document,
                              .id = "none", .length = 4u) == REDDO2D_NONE),
              "an id finds its element");
}

static void viewports_checked(void)
{
    unsigned int line = 0u;
    cli_check((document_of("<svg width=\"100\" height=\"100\"><svg x=\"10\" y=\"10\" width=\"20\" height=\"40\" "
                           "viewBox=\"0 0 10 10\" preserveAspectRatio=\"xMinYMax\"><rect width=\"10\" height=\"10\"/>"
                           "</svg></svg>",
                           CHECK_SHAPES, &line) == REDDO2D_READ) &&
                  moved(0u, 2.0f, 2.0f, 10.0f, 30.0f),
              "a viewBox meets its viewport at its alignment");
    cli_check((document_of("<svg width=\"100\" height=\"100\"><svg width=\"20\" height=\"40\" viewBox=\"0 0 10 10\" "
                           "preserveAspectRatio=\"xMidYMid slice\"><rect width=\"10\" height=\"10\"/></svg></svg>",
                           CHECK_SHAPES, &line) == REDDO2D_READ) &&
                  moved(0u, 4.0f, 4.0f, -10.0f, 0.0f),
              "a viewBox with slice fills its viewport");
    cli_check((document_of("<svg width=\"20\" height=\"40\" viewBox=\"0 0 10 10\" preserveAspectRatio=\"none\">"
                           "<rect width=\"10\" height=\"10\"/></svg>",
                           CHECK_SHAPES, &line) == REDDO2D_READ) &&
                  moved(0u, 2.0f, 4.0f, 0.0f, 0.0f) && near(s_document.width, 20.0f),
              "a viewBox with none scales each side alone");
    cli_check((document_of("<svg viewBox=\"0 0 30 15\"><rect width=\"1\" height=\"1\"/></svg>", CHECK_SHAPES, &line) ==
               REDDO2D_READ) &&
                  near(s_document.width, 30.0f) && near(s_document.height, 15.0f),
              "a top svg with no size takes the size of its viewBox");
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((document_of("<g/>", CHECK_SHAPES, &line) == REDDO2D_UNKNOWN) &&
                  (document_of("<svg>\n<use href=\"#nope\"/></svg>", CHECK_SHAPES, &line) == REDDO2D_NAME_UNKNOWN) &&
                  (line == 2u) &&
                  (document_of("<svg><use href=\"a.svg#b\"/></svg>", CHECK_SHAPES, &line) == REDDO2D_UNKNOWN),
              "a top that is not svg, and an href that names nothing or another file, are refusals");
    cli_check((document_of("<svg><g id=\"a\"><use href=\"#a\"/></g></svg>", CHECK_SHAPES, &line) == REDDO2D_RANGE) &&
                  (document_of("<svg><defs><g id=\"a\"><use href=\"#b\"/></g><g id=\"b\"><use href=\"#a\"/></g></defs>"
                               "<use href=\"#a\"/></svg>",
                               CHECK_SHAPES, &line) == REDDO2D_RANGE),
              "a use inside what it names is a refusal");
    cli_check((document_of("<svg><g id=\"a\"/>\n<g id=\"a\"/></svg>", CHECK_SHAPES, &line) == REDDO2D_TWICE) &&
                  (line == 2u) &&
                  (document_of("<svg><defs><g id=\"p\"><rect id=\"q\" width=\"1\" height=\"1\"/></g></defs>"
                               "<use href=\"#p\"/><use href=\"#p\"/></svg>",
                               CHECK_SHAPES, &line) == REDDO2D_TWICE),
              "an id or a name that comes twice is a refusal");
    cli_check(
        document_of(
            "<svg><g id=\"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\">"
            "<g id=\"bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\">"
            "<g id=\"cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc\"/>"
            "</g></g></svg>",
            CHECK_SHAPES, &line) == REDDO2D_TEXT_LONG,
        "a chain past its bound is a refusal");
    cli_check((document_of("<svg><rect width=\"-1\" height=\"1\"/></svg>", CHECK_SHAPES, &line) == REDDO2D_RANGE) &&
                  (document_of("<svg viewBox=\"0 0 10\"/>", CHECK_SHAPES, &line) == REDDO2D_WORD_COUNT) &&
                  (document_of("<svg viewBox=\"0 0 1 1\" preserveAspectRatio=\"xMidYMid fit\"/>", CHECK_SHAPES,
                               &line) == REDDO2D_UNKNOWN),
              "a size below 0, a viewBox of three numbers and a word that the alignment does not hold are refusals");
    cli_check(document_of(s_art, 2u, &line) == REDDO2D_TABLE_FULL, "a table of shapes with no room is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    walk_checked();
    groups_checked();
    viewports_checked();
    refusals_checked();
    return cli_on_check();
}
