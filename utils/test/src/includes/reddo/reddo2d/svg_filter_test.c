// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_filter_test.c: the check of the filters of SVG. A filter works inside its region, 10% past the box of its shapes
// where it gives none. A flood fills, an offset moves a whole or a part of a pixel, and a blur spreads across and down
// apart. A color matrix takes its four types on the colors of sRGB or on linear colors.
//
// A composite takes the operators of Porter and Duff and arithmetic. A merge puts its nodes over each other, and a
// blend mixes by its mode. A drop shadow goes under its input. A subregion bounds the result of its primitive, and the
// units of the box take the lengths of a primitive. A filter with no primitive hides its shape, and a primitive that
// the paint does not hold is a refusal
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"
#include "svg_reach_check.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 128u
#define CHECK_RULES 4u
#define CHECK_TABLE 16u
#define CHECK_SIDE 20u
// a side whose paint fits in the pool of reddo, and in no pool with a large region of 65 MiB
#define LARGE_SIDE 2048u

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
static Color s_large[LARGE_SIDE * LARGE_SIDE];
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

// The text painted over a clear raster. The answer is the first refusal
static unsigned int painted(const char *text)
{
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        s_pixels[at] = 0u;
    }
    s_raster = (Raster){.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int read = document_of(text);
    const unsigned int answer = (read == REDDO2D_READ)
                                    ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document,
                                                 .raster = &s_raster, .transform = {.scale_x = 1.0f, .scale_y = 1.0f},
                                                 .first_shape = 0u, .shapes = s_document.shapes_drawn,
                                                 .owner = g_view_owner, .shape_out = &s_shape, .reach_out = s_reach)
                                    : read;
    if (answer == REDDO2D_READ)
    {
        svg_reach_seen(&s_raster, 0u);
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

// A document of the check: a filter `f` over the whole raster in the colors of sRGB, with the primitives `inner_`. Then
// a red rect from 5 to 10 that it filters
#define FILTERED(inner_)                                                                                               \
    "<svg width=\"20\" height=\"20\"><filter id=\"f\" filterUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" width=\"20\" "    \
    "height=\"20\" color-interpolation-filters=\"sRGB\">" inner_ "</filter><rect x=\"5\" y=\"5\" width=\"5\" "         \
    "height=\"5\" fill=\"red\" filter=\"url(#f)\"/></svg>"

static void regions_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\" x=\"0\" y=\"0\" width=\"1\" height=\"1\">"
                       "<feFlood flood-color=\"lime\"/></filter><rect x=\"5\" y=\"5\" width=\"10\" height=\"10\" "
                       "fill=\"red\" filter=\"url(#f)\"/></svg>") == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0xff00ff00u) && (pixel(14u, 14u) == 0xff00ff00u) && (pixel(2u, 2u) == 0u),
              "a flood fills the region of its filter in the box of the shape");
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\"><feFlood flood-color=\"lime\"/></filter>"
                       "<rect x=\"5\" y=\"5\" width=\"10\" height=\"10\" fill=\"red\" filter=\"url(#f)\"/></svg>") ==
               REDDO2D_READ) &&
                  (pixel(4u, 4u) == 0xff00ff00u) && (pixel(15u, 15u) == 0xff00ff00u) && (pixel(3u, 3u) == 0u),
              "the region of a filter lies 10% past the box of its shape where it gives none");
    cli_check((painted(FILTERED("<feFlood flood-color=\"lime\" x=\"0\" y=\"0\" width=\"5\" height=\"5\"/>")) ==
               REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0xff00ff00u) && (pixel(7u, 7u) == 0u),
              "a subregion bounds the result of its primitive");
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\"/><rect x=\"5\" y=\"5\" width=\"5\" "
                       "height=\"5\" fill=\"red\" filter=\"url(#f)\"/></svg>") == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0u),
              "a filter with no primitive hides its shape");
    cli_check((painted("<svg width=\"20\" height=\"20\"><rect x=\"5\" y=\"5\" width=\"5\" height=\"5\" fill=\"red\" "
                       "filter=\"url(#none)\"/></svg>") == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0xffff0000u),
              "a url that names no filter applies nothing");
    cli_check(painted(FILTERED("<feTurbulence/>")) == REDDO2D_UNKNOWN,
              "a primitive that the paint does not hold is a refusal");
}

static void moves_checked(void)
{
    cli_check((painted(FILTERED("<feOffset dx=\"3\"/>")) == REDDO2D_READ) && (pixel(11u, 7u) == 0xffff0000u) &&
                  (pixel(6u, 7u) == 0u),
              "an offset moves its input");
    cli_check((painted(FILTERED("<feOffset dx=\"0.5\"/>")) == REDDO2D_READ) && near(5u, 7u, 0x80ff0000u, 2u) &&
                  (pixel(7u, 7u) == 0xffff0000u),
              "an offset of a part of a pixel mixes the pixels round its place");
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\" filterUnits=\"userSpaceOnUse\" x=\"0\" "
                       "y=\"0\" width=\"20\" height=\"20\" primitiveUnits=\"objectBoundingBox\"><feOffset "
                       "dx=\"0.5\"/></filter><rect x=\"2\" y=\"5\" width=\"6\" height=\"5\" fill=\"red\" "
                       "filter=\"url(#f)\"/></svg>") == REDDO2D_READ) &&
                  (pixel(9u, 7u) == 0xffff0000u) && (pixel(3u, 7u) == 0u),
              "the lengths of a primitive in the units of the box scale by the box");
    cli_check((painted(FILTERED("<feGaussianBlur stdDeviation=\"1.5\"/>")) == REDDO2D_READ) &&
                  ((pixel(7u, 3u) >> 24u) > 0u) && ((pixel(3u, 7u) >> 24u) > 0u) && ((pixel(5u, 7u) >> 24u) < 255u) &&
                  ((pixel(4u, 7u) >> 24u) == (pixel(10u, 7u) >> 24u)),
              "a blur spreads its input the same way each side");
    cli_check((painted(FILTERED("<feGaussianBlur stdDeviation=\"1.5 0\"/>")) == REDDO2D_READ) &&
                  ((pixel(3u, 7u) >> 24u) > 0u) && (pixel(7u, 3u) == 0u),
              "a blur with a sigma down of 0 spreads its input across alone");
    cli_check((painted(FILTERED("<feDropShadow dx=\"4\" dy=\"4\" stdDeviation=\"0\" flood-color=\"blue\"/>")) ==
               REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0xffff0000u) && (pixel(12u, 12u) == 0xff0000ffu) && (pixel(3u, 3u) == 0u),
              "a drop shadow goes under its input, moved and in its color");
}

static void colors_checked(void)
{
    cli_check(
        (painted(FILTERED("<feColorMatrix values=\"0 1 0 0 0 1 0 0 0 0 0 0 1 0 0 0 0 0 1 0\"/>")) == REDDO2D_READ) &&
            (pixel(7u, 7u) == 0xff00ff00u),
        "a color matrix of values takes red into green");
    cli_check((painted(FILTERED("<feColorMatrix type=\"saturate\" values=\"0\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0xff363636u, 1u),
              "a saturate of 0 on the colors of sRGB takes red to its light");
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\"><feColorMatrix type=\"saturate\" "
                       "values=\"0\"/></filter><rect x=\"5\" y=\"5\" width=\"5\" height=\"5\" fill=\"red\" "
                       "filter=\"url(#f)\"/></svg>") == REDDO2D_READ) &&
                  near(7u, 7u, 0xff7f7f7fu, 2u),
              "a filter works on linear colors where it gives no color-interpolation-filters");
    cli_check((painted(FILTERED("<feColorMatrix type=\"hueRotate\" values=\"0\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0xffff0000u, 1u),
              "a hueRotate of 0 keeps each color");
    cli_check((painted(FILTERED("<feFlood flood-color=\"white\"/><feColorMatrix type=\"luminanceToAlpha\"/>")) ==
               REDDO2D_READ) &&
                  near(2u, 2u, 0xff000000u, 1u),
              "luminanceToAlpha takes the light of white into a whole alpha");
    cli_check(painted(FILTERED("<feColorMatrix values=\"1 2 3\"/>")) == REDDO2D_WORD_COUNT,
              "a color matrix with a wrong count of values is a refusal");
}

static void composites_checked(void)
{
    cli_check((painted(FILTERED("<feFlood flood-color=\"blue\" result=\"b\"/><feComposite in=\"b\" "
                                "in2=\"SourceGraphic\" operator=\"in\"/>")) == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0xff0000ffu) && (pixel(2u, 2u) == 0u),
              "a composite by in keeps its input inside the second");
    cli_check((painted(FILTERED("<feFlood flood-color=\"blue\" result=\"b\"/><feComposite in=\"b\" "
                                "in2=\"SourceGraphic\" operator=\"out\"/>")) == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0u) && (pixel(2u, 2u) == 0xff0000ffu),
              "a composite by out keeps its input outside the second");
    cli_check((painted(FILTERED("<feComposite in=\"SourceGraphic\" in2=\"SourceGraphic\" operator=\"arithmetic\" "
                                "k2=\"0.5\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0x80ff0000u, 2u),
              "a composite by arithmetic takes the sum of its products");
    cli_check((painted(FILTERED("<feFlood flood-color=\"blue\" result=\"b\"/><feMerge><feMergeNode in=\"b\"/>"
                                "<feMergeNode in=\"SourceGraphic\"/></feMerge>")) == REDDO2D_READ) &&
                  (pixel(2u, 2u) == 0xff0000ffu) && (pixel(7u, 7u) == 0xffff0000u),
              "a merge puts its nodes over each other in order");
    cli_check((painted(FILTERED("<feFlood flood-color=\"#808080\" result=\"g\"/><feBlend in=\"SourceGraphic\" "
                                "in2=\"g\" mode=\"multiply\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0xff800000u, 1u) && near(2u, 2u, 0xff808080u, 1u),
              "a blend by multiply takes the product of the colors");
    cli_check((painted(FILTERED("<feFlood flood-color=\"#808080\" result=\"g\"/><feBlend in=\"SourceGraphic\" "
                                "in2=\"g\" mode=\"screen\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0xffff8080u, 1u),
              "a blend by screen lightens the colors");
    cli_check((painted(FILTERED("<feFlood flood-color=\"#808080\" result=\"g\"/><feBlend in=\"SourceGraphic\" "
                                "in2=\"g\" mode=\"difference\"/>")) == REDDO2D_READ) &&
                  near(7u, 7u, 0xff7f8080u, 1u),
              "a blend by difference takes the difference of the colors");
    cli_check(painted(FILTERED("<feBlend in2=\"SourceGraphic\" mode=\"plus\"/>")) == REDDO2D_UNKNOWN,
              "a blend mode that SVG does not hold is a refusal");
}

// The results that a primitive reads after others work. Each keeps its pixels until its last reader
static void results_checked(void)
{
    cli_check((painted(FILTERED("<feGaussianBlur stdDeviation=\"1.5\"/><feOffset dx=\"5\"/><feMerge><feMergeNode/>"
                                "<feMergeNode in=\"SourceGraphic\"/></feMerge>")) == REDDO2D_READ) &&
                  (pixel(7u, 7u) == 0xffff0000u) && ((pixel(12u, 7u) >> 24u) > 0x80u) && (pixel(1u, 1u) == 0u),
              "the source is whole for a merge after a blur and an offset");
    cli_check((painted(FILTERED("<feOffset dx=\"5\" result=\"o\"/><feFlood flood-color=\"blue\"/><feFlood "
                                "flood-color=\"lime\"/><feComposite in2=\"o\" operator=\"in\"/><feMerge><feMergeNode/>"
                                "<feMergeNode in=\"SourceAlpha\"/></feMerge>")) == REDDO2D_READ) &&
                  (pixel(12u, 7u) == 0xff00ff00u) && (pixel(7u, 7u) == 0xff000000u) && (pixel(2u, 2u) == 0u),
              "a named result and the alpha of the source are whole for the primitives after two floods");
    cli_check((painted("<svg width=\"20\" height=\"20\"><filter id=\"f\" filterUnits=\"userSpaceOnUse\" x=\"0\" "
                       "y=\"0\" width=\"20\" height=\"20\"><feGaussianBlur in=\"SourceGraphic\" "
                       "stdDeviation=\"0\" result=\"a\"/><feGaussianBlur in=\"SourceGraphic\" stdDeviation=\"0\"/>"
                       "<feComposite in2=\"a\" operator=\"in\"/></filter><rect x=\"5\" y=\"5\" width=\"5\" "
                       "height=\"5\" fill=\"#804020\" filter=\"url(#f)\"/></svg>") == REDDO2D_READ) &&
                  near(7u, 7u, 0xff804020u, 2u) && (pixel(2u, 2u) == 0u),
              "the source goes to linear colors once for each of its two readers, and comes back");
}

// a blur and an offset over a raster of LARGE_SIDE
static void large_checked(void)
{
    static const char s_text[] =
        "<svg width=\"2048\" height=\"2048\"><filter id=\"f\" filterUnits=\"userSpaceOnUse\" x=\"0\" y=\"0\" "
        "width=\"2048\" height=\"2048\"><feGaussianBlur stdDeviation=\"4\"/><feOffset dx=\"100\"/></filter>"
        "<rect x=\"200\" y=\"200\" width=\"400\" height=\"400\" fill=\"red\" filter=\"url(#f)\"/></svg>";
    unsigned int answer = document_of(s_text);
    s_raster = (Raster){.width = LARGE_SIDE, .height = LARGE_SIDE, .pixels = s_large};
    answer = (answer == REDDO2D_READ)
                 ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document,
                              .raster = &s_raster, .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = 0u,
                              .shapes = s_document.shapes_drawn, .owner = g_view_owner, .shape_out = &s_shape)
                 : answer;
    cli_check((answer == REDDO2D_READ) && (s_large[(400u * LARGE_SIDE) + 500u] == 0xffff0000u) &&
                  (s_large[(400u * LARGE_SIDE) + 250u] == 0u),
              "a blur and an offset of a large layer fit in the pool");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    regions_checked();
    moves_checked();
    colors_checked();
    composites_checked();
    results_checked();
    large_checked();
    svg_reach_checked();
    return cli_on_check();
}
