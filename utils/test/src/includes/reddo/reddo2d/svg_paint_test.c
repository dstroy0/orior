// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_paint_test.c: the check of the paint of SVG into a raster. A fill covers its shape, a stroke covers its line, and
// each goes over what the raster holds at its opacity. A linear and a radial gradient run from their first stop to
// their last, and a url that names nothing takes the paint after it.
//
// A group at an opacity goes down as one, and an inner svg clips to its viewport unless its overflow is visible. The
// transform of the call scales the document, and a run of shapes paints alone. A bad value of a gradient is a refusal
// at its shape, and so is a clip inside itself.
//
// A clip keeps what lies inside its shapes, at their clip rule, in the units of its element or of its box. A mask keeps
// what lies under its light, or under its alpha, inside its box. A pattern repeats its tile, in the units of the shape
// or of its box, through its href, its viewBox and patternTransform. A marker goes at each vertex of its shape, turned
// by its orient, scaled by its units, and clipped to its viewport
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"
#include "svg_reach_check.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 128u
#define CHECK_RULES 4u
#define CHECK_TABLE 16u
#define CHECK_SIDE 20u

static Reddo2dXmlNode s_nodes[CHECK_NODES];
static Reddo2dXmlAttribute s_attributes[CHECK_ATTRIBUTES];
static Reddo2dXml s_xml;
static Reddo2dSvgRule s_rules[CHECK_RULES];
static unsigned int s_rules_count;
static Reddo2dSvgShape s_shapes[CHECK_TABLE];
static Reddo2dSvgLayer s_layers[CHECK_TABLE];
static Reddo2dSvgResource s_resources[CHECK_TABLE];
static Reddo2dSvgGroup s_groups[CHECK_TABLE];
static Reddo2dNameKey s_names[CHECK_TABLE];
static Reddo2dSvgId s_ids[CHECK_TABLE];
static Reddo2dSvgDocument s_document;
static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
static Raster s_raster;
static unsigned int s_shape;

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text read as a document. The answer is the first refusal
static unsigned int document_of(const char *text)
{
    s_xml.nodes = s_nodes;
    s_xml.nodes_room = CHECK_NODES;
    s_xml.attributes = s_attributes;
    s_xml.attributes_room = CHECK_ATTRIBUTES;
    unsigned int line = 0u;
    unsigned int counts[5] = {0u, 0u, 0u, 0u, 0u};
    unsigned int answer = EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = text, .length = length_of(text),
                                     .xml = &s_xml, .line_out = &line);
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_svg_style.sheet_read, Reddo2dSvgStyleCfg, .xml_read = &s_xml, .rules = s_rules,
                              .rules_room = CHECK_RULES, .count_out = &s_rules_count, .owner = g_view_owner)
                 : answer;
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_svg_document.counted, Reddo2dSvgDocumentCfg, .xml_read = &s_xml,
                              .rules_read = s_rules, .rules_count = s_rules_count, .shapes_out = &counts[0],
                              .layers_out = &counts[1], .groups_out = &counts[2], .ids_out = &counts[3],
                              .resources_out = &counts[4], .owner = g_view_owner)
                 : answer;
    s_document = (Reddo2dSvgDocument){.shapes = s_shapes,
                                      .shapes_room = CHECK_TABLE,
                                      .layers = s_layers,
                                      .layers_room = CHECK_TABLE,
                                      .resources = s_resources,
                                      .resources_room = CHECK_TABLE,
                                      .groups = s_groups,
                                      .groups_room = CHECK_TABLE,
                                      .names = s_names,
                                      .ids = s_ids,
                                      .ids_room = CHECK_TABLE};
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_svg_document.read, Reddo2dSvgDocumentCfg, .xml_read = &s_xml, .rules_read = s_rules,
                            .rules_count = s_rules_count, .document = &s_document, .owner = g_view_owner)
               : answer;
}

// each pixel of the raster set to `ground`
static void ground_put(Color ground)
{
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        s_pixels[at] = ground;
    }
    s_raster = (Raster){.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
}

// The text painted over a raster of `ground`, through `scale`. The answer is the first refusal
static unsigned int painted(const char *text, Color ground, float scale)
{
    ground_put(ground);
    const unsigned int read = document_of(text);
    const unsigned int answer = (read == REDDO2D_READ)
                                    ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document,
                                                 .raster = &s_raster, .transform = {.scale_x = scale, .scale_y = scale},
                                                 .first_shape = 0u, .shapes = s_document.shapes_drawn,
                                                 .owner = g_view_owner, .shape_out = &s_shape, .reach_out = s_reach)
                                    : read;
    if (answer == REDDO2D_READ)
    {
        svg_reach_seen(&s_raster, ground);
    }
    return answer;
}

// the pixel x, y of the raster
static Color pixel(unsigned int x, unsigned int y)
{
    return s_pixels[(y * CHECK_SIDE) + x];
}

// whether each channel of the pixel x, y lies within `slack` of the channel of `color`
static int near(unsigned int x, unsigned int y, Color color, unsigned int slack)
{
    const Color had = pixel(x, y);
    int each = 1;
    for (unsigned int shift = 0u; shift < 32u; shift += 8u)
    {
        const unsigned int one = (had >> shift) & 0xffu;
        const unsigned int other = (color >> shift) & 0xffu;
        each = each && (((one > other) ? (one - other) : (other - one)) <= slack);
    }
    return each;
}

static void fills_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect x=\"5\" y=\"5\" width=\"10\" height=\"10\" "
                       "fill=\"#ff0000\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(10u, 10u) == 0xffff0000u) && (pixel(5u, 5u) == 0xffff0000u) && (pixel(2u, 2u) == 0u) &&
                  (pixel(15u, 10u) == 0u),
              "a fill covers its rect, and the raster outside it keeps its pixels");
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"red\" "
                       "fill-opacity=\"0.5\"/></svg>",
                       0xff0000ffu, 1.0f) == REDDO2D_READ) &&
                  near(3u, 3u, 0xff80007fu, 1u),
              "a fill at half its opacity goes over what the raster holds");
    cli_check((painted("<svg width=\"20\" height=\"20\"><circle cx=\"10\" cy=\"10\" r=\"7.5\" fill=\"#00ff00\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(10u, 10u) == 0xff00ff00u) && (pixel(1u, 1u) == 0u) && ((pixel(10u, 2u) >> 24u) > 64u) &&
                  ((pixel(10u, 2u) >> 24u) < 192u),
              "a circle covers its middle and not the corners, and its edge takes a share");
    cli_check((painted("<svg width=\"20\" height=\"20\"><path fill-rule=\"evenodd\" fill=\"blue\" "
                       "d=\"M0 0H20V20H0Z M5 5H15V15H5Z\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0xff0000ffu) && (pixel(10u, 10u) == 0u),
              "evenodd leaves a hole where two contours lie");
    cli_check((painted("<svg width=\"20\" height=\"20\"><line x1=\"0\" y1=\"10\" x2=\"20\" y2=\"10\" stroke=\"lime\" "
                       "stroke-width=\"4\" fill=\"red\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(10u, 9u) == 0xff00ff00u) && (pixel(10u, 5u) == 0u),
              "a stroke covers its line, and a line takes no fill");
    cli_check((painted("<svg width=\"10\" height=\"10\"><rect x=\"5\" width=\"5\" height=\"5\" fill=\"red\"/></svg>",
                       0u, 2.0f) == REDDO2D_READ) &&
                  (pixel(15u, 5u) == 0xffff0000u) && (pixel(5u, 5u) == 0u) && (pixel(15u, 12u) == 0u),
              "the transform of the call scales the document");
}

static void paints_checked(void)
{
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><linearGradient id=\"g\"><stop offset=\"0\" stop-color=\"#000\"/>"
                 "<stop offset=\"100%\" stop-color=\"#fff\"/></linearGradient>"
                 "<rect width=\"20\" height=\"20\" fill=\"url(#g)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            near(0u, 10u, 0xff060606u, 2u) && near(19u, 10u, 0xfff9f9f9u, 2u) && near(10u, 3u, 0xff868686u, 3u),
        "a linear gradient runs from its first stop to its last across its box");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><radialGradient id=\"g\" xlink:href=\"#s\"/>"
                 "<linearGradient id=\"s\"><stop offset=\"0\" stop-color=\"red\"/><stop offset=\"1\" "
                 "stop-color=\"blue\"/></linearGradient><rect width=\"20\" height=\"20\" fill=\"url(#g)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            near(10u, 10u, 0xfff8000au, 12u) && (pixel(0u, 0u) == 0xff0000ffu),
        "a radial gradient takes its stops through its href, and pads past its circle");
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"url(#none) #00f\"/>"
                       "<rect y=\"10\" width=\"20\" height=\"10\" fill=\"url(#none)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xff0000ffu) && (pixel(5u, 15u) == 0xff0000ffu),
              "a url that names nothing takes the paint after it, or paints nothing");
    cli_check((painted("<svg width=\"20\" height=\"20\" color=\"#123456\"><rect width=\"20\" height=\"20\" "
                       "fill=\"currentColor\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xff123456u),
              "currentColor paints the color of the color property");
}

static void layers_checked(void)
{
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><g opacity=\"0.5\"><rect width=\"20\" height=\"20\" fill=\"red\"/>"
                 "<rect width=\"20\" height=\"20\" fill=\"red\"/></g></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (s_document.layers_count == 1u) && near(5u, 5u, 0x80ff0000u, 1u),
        "a group at an opacity goes down as one layer");
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"red\" stroke=\"red\" "
                       "stroke-width=\"4\" opacity=\"0.5\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (s_document.layers_count == 1u) && near(0u, 5u, 0x80ff0000u, 1u),
              "a shape with a fill and a stroke at an opacity goes down as one layer");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><svg width=\"10\" height=\"20\"><rect width=\"20\" height=\"20\" "
                 "fill=\"red\"/></svg></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (pixel(5u, 10u) == 0xffff0000u) && (pixel(15u, 10u) == 0u),
        "an inner svg clips to its viewport");
    cli_check((painted("<svg width=\"20\" height=\"20\"><svg width=\"10\" height=\"20\" overflow=\"visible\">"
                       "<rect width=\"20\" height=\"20\" fill=\"red\"/></svg></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (s_document.layers_count == 0u) && (pixel(15u, 10u) == 0xffff0000u),
              "an inner svg whose overflow is visible does not clip");
    ground_put(0u);
    cli_check((document_of("<svg width=\"20\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"red\"/><g id=\"a\">"
                           "<rect x=\"10\" width=\"10\" height=\"20\" fill=\"blue\"/></g></svg>") == REDDO2D_READ) &&
                  (EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document,
                              .raster = &s_raster, .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = 1u,
                              .shapes = 1u, .owner = g_view_owner, .shape_out = &s_shape) == REDDO2D_READ) &&
                  (pixel(15u, 5u) == 0xff0000ffu) && (pixel(5u, 5u) == 0u),
              "a run of shapes paints alone");
}

static void refusals_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect width=\"5\" height=\"5\" fill=\"red\"/><linearGradient "
                       "id=\"g\" gradientUnits=\"pages\"><stop/></linearGradient><rect width=\"20\" height=\"20\" "
                       "fill=\"url(#g)\"/></svg>",
                       0u, 1.0f) == REDDO2D_UNKNOWN) &&
                  (s_shape == 1u),
              "a word that a gradient does not hold is a refusal at its shape");
    cli_check(painted("<svg width=\"20\" height=\"20\"><clipPath id=\"c\"><rect width=\"10\" height=\"20\" "
                      "clip-path=\"url(#c)\"/></clipPath><rect width=\"20\" height=\"20\" fill=\"red\" "
                      "clip-path=\"url(#c)\"/></svg>",
                      0u, 1.0f) == REDDO2D_RANGE,
              "a clip inside itself is a refusal");
}

static void clips_checked(void)
{
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><clipPath id=\"c\"><rect width=\"10\" height=\"20\"/></clipPath>"
                 "<rect width=\"20\" height=\"20\" fill=\"red\" clip-path=\"url(#c)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (s_document.shapes_drawn == 1u) && (s_document.shapes_count == 2u) && (s_document.resources_count == 1u) &&
            (pixel(5u, 5u) == 0xffff0000u) && (pixel(15u, 5u) == 0u),
        "a clip keeps what lies inside its shapes, and its shapes do not draw");
    cli_check((painted("<svg width=\"20\" height=\"20\"><defs><clipPath id=\"c\" clipPathUnits=\"objectBoundingBox\">"
                       "<rect width=\"0.5\" height=\"1\"/></clipPath></defs><rect x=\"4\" width=\"16\" height=\"20\" "
                       "fill=\"blue\" clip-path=\"url(#c)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(8u, 5u) == 0xff0000ffu) && (pixel(14u, 5u) == 0u) && (pixel(2u, 5u) == 0u),
              "a clip in the units of the box of its shape");
    cli_check((painted("<svg width=\"20\" height=\"20\"><clipPath id=\"c\"><rect width=\"5\" height=\"20\"/></clipPath>"
                       "<g transform=\"translate(10 0)\" clip-path=\"url(#c)\"><rect x=\"-10\" width=\"20\" "
                       "height=\"20\" fill=\"lime\"/></g></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(12u, 5u) == 0xff00ff00u) && (pixel(5u, 5u) == 0u) && (pixel(17u, 5u) == 0u),
              "a clip of a group lies in the units of the group");
    cli_check((painted("<svg width=\"20\" height=\"20\"><clipPath id=\"c\"><path clip-rule=\"evenodd\" "
                       "d=\"M0 0H20V20H0Z M5 5H15V15H5Z\"/></clipPath><rect width=\"20\" height=\"20\" fill=\"red\" "
                       "clip-path=\"url(#c)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0xffff0000u) && (pixel(10u, 10u) == 0u),
              "a clip takes the clip rule of its shapes");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><clipPath id=\"a\"><rect width=\"10\" height=\"20\"/></clipPath>"
                 "<clipPath id=\"c\" clip-path=\"url(#a)\"><rect width=\"20\" height=\"10\"/></clipPath>"
                 "<rect width=\"20\" height=\"20\" fill=\"red\" clip-path=\"url(#c)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (pixel(5u, 5u) == 0xffff0000u) && (pixel(15u, 5u) == 0u) && (pixel(5u, 15u) == 0u),
        "the clip of a clip cuts what the clip keeps");
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"red\" "
                       "clip-path=\"url(#none)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(15u, 15u) == 0xffff0000u),
              "a url that names no clip clips nothing");
}

static void masks_checked(void)
{
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><mask id=\"m\"><rect width=\"20\" height=\"20\" fill=\"white\"/>"
                 "<rect width=\"10\" height=\"20\" fill=\"black\"/></mask><rect width=\"20\" height=\"20\" "
                 "fill=\"red\" mask=\"url(#m)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (pixel(5u, 5u) == 0u) && (pixel(15u, 5u) == 0xffff0000u),
        "a mask keeps what lies under its light, and hides what lies under its dark");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><mask id=\"m\"><rect width=\"20\" height=\"20\" "
                 "fill=\"#808080\"/></mask><rect width=\"20\" height=\"20\" fill=\"red\" mask=\"url(#m)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            near(5u, 5u, 0x80ff0000u, 1u),
        "a gray mask keeps half");
    cli_check((painted("<svg width=\"20\" height=\"20\"><mask id=\"m\" style=\"mask-type: alpha\"><rect width=\"20\" "
                       "height=\"20\" fill=\"black\" fill-opacity=\"0.5\"/></mask><rect width=\"20\" height=\"20\" "
                       "fill=\"red\" mask=\"url(#m)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  near(5u, 5u, 0x80ff0000u, 1u),
              "a mask of the alpha type takes the alpha of what it holds");
    cli_check((painted("<svg width=\"20\" height=\"20\"><mask id=\"m\" maskUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" "
                       "width=\"10\" height=\"20\"><rect width=\"20\" height=\"20\" fill=\"white\"/></mask>"
                       "<rect width=\"20\" height=\"20\" fill=\"red\" mask=\"url(#m)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xffff0000u) && (pixel(15u, 5u) == 0u),
              "a mask hides what lies outside its box");
}

static void patterns_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\"><pattern id=\"p\" width=\"10\" height=\"10\" "
                       "patternUnits=\"userSpaceOnUse\"><rect width=\"5\" height=\"5\" fill=\"red\"/></pattern>"
                       "<rect width=\"20\" height=\"20\" fill=\"url(#p)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (s_document.shapes_drawn == 1u) && (pixel(2u, 2u) == 0xffff0000u) && (pixel(7u, 7u) == 0u) &&
                  (pixel(12u, 12u) == 0xffff0000u) && (pixel(12u, 2u) == 0xffff0000u) && (pixel(17u, 2u) == 0u),
              "a pattern repeats its tile across the shape");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><pattern id=\"p\" width=\"0.5\" height=\"0.5\"><rect width=\"5\" "
                 "height=\"5\" fill=\"blue\"/></pattern><rect width=\"20\" height=\"20\" fill=\"url(#p)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (pixel(2u, 2u) == 0xff0000ffu) && (pixel(7u, 7u) == 0u) && (pixel(12u, 12u) == 0xff0000ffu),
        "a tile in the box of the shape");
    cli_check(
        (painted("<svg width=\"20\" height=\"20\"><pattern id=\"a\" width=\"10\" height=\"10\" "
                 "patternUnits=\"userSpaceOnUse\"><rect width=\"5\" height=\"5\" fill=\"lime\"/></pattern>"
                 "<pattern id=\"p\" href=\"#a\" x=\"5\"/><rect width=\"20\" height=\"20\" fill=\"url(#p)\"/></svg>",
                 0u, 1.0f) == REDDO2D_READ) &&
            (pixel(7u, 2u) == 0xff00ff00u) && (pixel(2u, 2u) == 0u),
        "a pattern takes its children and its attributes through its href");
    cli_check((painted("<svg width=\"20\" height=\"20\"><pattern id=\"p\" width=\"10\" height=\"10\" "
                       "patternUnits=\"userSpaceOnUse\" viewBox=\"0 0 1 1\"><rect width=\"0.5\" height=\"0.5\" "
                       "fill=\"red\"/></pattern><rect width=\"20\" height=\"20\" fill=\"url(#p)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0xffff0000u) && (pixel(7u, 2u) == 0u),
              "a viewBox maps the children of a pattern into its tile");
    cli_check((painted("<svg width=\"20\" height=\"20\"><pattern id=\"p\" width=\"10\" height=\"10\" "
                       "patternUnits=\"userSpaceOnUse\" patternTransform=\"translate(5 0)\"><rect width=\"5\" "
                       "height=\"5\" fill=\"red\"/></pattern><rect width=\"20\" height=\"20\" fill=\"url(#p)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(7u, 2u) == 0xffff0000u) && (pixel(2u, 2u) == 0u),
              "patternTransform moves the tiles");
    cli_check((painted("<svg width=\"20\" height=\"20\"><pattern id=\"p\" width=\"10\" height=\"10\"/>"
                       "<rect width=\"20\" height=\"20\" fill=\"url(#p) red\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0u),
              "a pattern with no children paints nothing");
}

// the markers of the checks: m is 4 by 4 at its middle with a rect of `color`, and has the attributes of `more`
#define MARKER(id_, more_, color_)                                                                                     \
    "<marker id=\"" id_ "\" markerUnits=\"userSpaceOnUse\" markerWidth=\"4\" markerHeight=\"4\" refX=\"2\" "           \
    "refY=\"2\" " more_ "><rect width=\"4\" height=\"4\" fill=\"" color_ "\"/></marker>"

static void markers_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\">" MARKER("s", "", "red") MARKER("m", "", "lime")
                           MARKER("e", "", "blue") "<path d=\"M 3 3 L 10 3 L 17 3\" fill=\"none\" "
                                                   "marker-start=\"url(#s)\" marker-mid=\"url(#m)\" "
                                                   "marker-end=\"url(#e)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(3u, 3u) == 0xffff0000u) && (pixel(10u, 3u) == 0xff00ff00u) &&
                  (pixel(17u, 3u) == 0xff0000ffu) && (pixel(6u, 3u) == 0u) && (pixel(3u, 10u) == 0u),
              "the start, the middle and the end of a path take their markers");
    cli_check((painted("<svg width=\"20\" height=\"20\">" MARKER("s", "", "red") MARKER("m", "", "lime")
                           MARKER("e", "", "blue") "<path d=\"M 4 4 L 16 4 L 16 16 Z\" fill=\"none\" "
                                                   "marker-start=\"url(#s)\" marker-mid=\"url(#m)\" "
                                                   "marker-end=\"url(#e)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(16u, 4u) == 0xff00ff00u) && (pixel(16u, 16u) == 0xff00ff00u) && (pixel(4u, 4u) == 0xff0000ffu),
              "a close is the last vertex, and its marker goes over the first");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerUnits=\"userSpaceOnUse\" "
                       "markerWidth=\"6\" markerHeight=\"2\" refY=\"1\" orient=\"auto\"><rect width=\"6\" "
                       "height=\"2\" fill=\"red\"/></marker><path d=\"M 10 2 L 10 18\" marker-start=\"url(#a)\"/>"
                       "</svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(10u, 5u) == 0xffff0000u) && (pixel(13u, 2u) == 0u),
              "orient auto turns a marker to the way of the path");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerUnits=\"userSpaceOnUse\" "
                       "markerWidth=\"6\" markerHeight=\"2\" refY=\"1\" orient=\"auto-start-reverse\"><rect "
                       "width=\"6\" height=\"2\" fill=\"red\"/></marker><path d=\"M 10 8 L 10 18\" "
                       "marker-start=\"url(#a)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(10u, 4u) == 0xffff0000u) && (pixel(10u, 12u) == 0u),
              "auto-start-reverse turns the first marker back");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerWidth=\"3\" markerHeight=\"3\">"
                       "<rect width=\"3\" height=\"3\" fill=\"lime\"/></marker><path d=\"M 5 5 L 15 5\" "
                       "stroke-width=\"2\" marker-start=\"url(#a)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(9u, 9u) == 0xff00ff00u) && (pixel(12u, 12u) == 0u),
              "a marker in strokeWidth units scales by the stroke width");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerUnits=\"userSpaceOnUse\" "
                       "markerWidth=\"2\" markerHeight=\"2\"><rect width=\"6\" height=\"6\" fill=\"red\"/>"
                       "</marker><path d=\"M 5 5 L 15 15\" marker-start=\"url(#a)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(6u, 6u) == 0xffff0000u) && (pixel(9u, 9u) == 0u),
              "a marker clips to its viewport");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerUnits=\"userSpaceOnUse\" "
                       "markerWidth=\"2\" markerHeight=\"2\" overflow=\"visible\"><rect width=\"6\" height=\"6\" "
                       "fill=\"red\"/></marker><path d=\"M 5 5 L 15 15\" marker-start=\"url(#a)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(9u, 9u) == 0xffff0000u),
              "a marker with overflow visible draws past its viewport");
    cli_check((painted("<svg width=\"20\" height=\"20\"><marker id=\"a\" markerUnits=\"userSpaceOnUse\" "
                       "markerWidth=\"4\" markerHeight=\"4\" viewBox=\"0 0 1 1\" refX=\"0.5\" refY=\"0.5\"><rect "
                       "width=\"1\" height=\"1\" fill=\"red\"/></marker><path d=\"M 5 5 L 15 15\" "
                       "marker-start=\"url(#a)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(3u, 3u) == 0xffff0000u) && (pixel(6u, 6u) == 0xffff0000u) && (pixel(8u, 8u) == 0u),
              "a viewBox maps the children of a marker, with its ref on the vertex");
    cli_check((painted("<svg width=\"20\" height=\"20\">" MARKER("e", "", "red") "<line x1=\"5\" y1=\"5\" x2=\"15\" "
                                                                                 "y2=\"5\" opacity=\"0.5\" "
                                                                                 "marker-end=\"url(#e)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  near(15u, 5u, 0x80ff0000u, 2u) && (pixel(5u, 5u) == 0u),
              "a line takes its markers at the opacity of the line");
    cli_check((painted("<svg width=\"20\" height=\"20\">" MARKER("e", "", "red") "<polygon points=\"4 4 16 4 16 16\" "
                                                                                 "fill=\"none\" "
                                                                                 "marker-end=\"url(#e)\"/></svg>",
                       0u, 1.0f) == REDDO2D_READ) &&
                  (pixel(4u, 4u) == 0xffff0000u) && (pixel(16u, 16u) == 0u),
              "the end of a polygon is its first point");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    fills_checked();
    paints_checked();
    layers_checked();
    refusals_checked();
    clips_checked();
    masks_checked();
    patterns_checked();
    markers_checked();
    svg_reach_checked();
    return cli_on_check();
}
