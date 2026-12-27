// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_image_test.c: the check of the images of SVG. An image of a data url in base64 reads as a PNG, and an image of
// another href takes the raster of the caller. A width and a height of auto take the size of the image, and
// preserveAspectRatio places it in its viewport. A pixelated image takes the nearest pixel, and a smooth one mixes the
// pixels round each place. An image with no raster, a data url of another type, and base64 that does not read are
// each a refusal
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"
#include "svg_reach_check.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 128u
#define CHECK_RULES 4u
#define CHECK_TABLE 16u
#define CHECK_SIDE 20u

// a PNG of 2 by 2 pixels in base64: red and lime on its top row, blue and white on its bottom row
#define CHECK_PNG                                                                                                      \
    "data:image/"                                                                                                      \
    "png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAE0lEQVR4nGP4z8DwHwwZGP6DAQBJyAn3FGMynQAAAABJ"          \
    "RU5ErkJggg=="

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
static Color s_image_pixels[4] = {0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu};
static const Raster s_image = {.width = 2u, .height = 2u, .pixels = s_image_pixels};
static const Raster *s_images[CHECK_TABLE];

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

// The text painted over a clear raster, with the raster of the check for its first shape where `given` is 1. The
// answer is the first refusal
static unsigned int painted(const char *text, unsigned int given)
{
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        s_pixels[at] = 0u;
    }
    s_images[0] = (given == 1u) ? &s_image : EMBED_NULL;
    s_raster = (Raster){.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int read = document_of(text);
    const unsigned int answer =
        (read == REDDO2D_READ) ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document,
                                            .raster = &s_raster, .transform = {.scale_x = 1.0f, .scale_y = 1.0f},
                                            .first_shape = 0u, .shapes = s_document.shapes_drawn, .images = s_images,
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

static void images_checked(void)
{
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" width=\"4\" height=\"4\" "
                       "image-rendering=\"pixelated\" href=\"" CHECK_PNG "\"/></svg>",
                       0u) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xffff0000u) && (pixel(8u, 5u) == 0xff00ff00u) && (pixel(5u, 8u) == 0xff0000ffu) &&
                  (pixel(8u, 8u) == 0xffffffffu) && (pixel(4u, 4u) == 0u) && (pixel(9u, 9u) == 0u),
              "an image of a data url reads its PNG and fills its viewport");
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" width=\"4\" height=\"4\" "
                       "image-rendering=\"pixelated\" href=\"a.png\"/></svg>",
                       1u) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xffff0000u) && (pixel(8u, 8u) == 0xffffffffu),
              "an image of another href takes the raster of the caller");
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" href=\"a.png\"/></svg>", 1u) ==
               REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xffff0000u) && (pixel(6u, 6u) == 0xffffffffu) && (pixel(7u, 7u) == 0u),
              "an image with no width and no height takes the size of its raster");
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" width=\"4\" href=\"a.png\" "
                       "image-rendering=\"pixelated\"/></svg>",
                       1u) == REDDO2D_READ) &&
                  (pixel(8u, 8u) == 0xffffffffu) && (pixel(8u, 9u) == 0u),
              "an image with a width alone keeps the shape of its raster");
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" width=\"8\" height=\"4\" "
                       "image-rendering=\"pixelated\" href=\"a.png\"/></svg>",
                       1u) == REDDO2D_READ) &&
                  (pixel(6u, 6u) == 0u) && (pixel(7u, 5u) == 0xffff0000u) && (pixel(10u, 8u) == 0xffffffffu) &&
                  (pixel(11u, 6u) == 0u),
              "preserveAspectRatio places the image in the middle of its viewport");
    cli_check((painted("<svg width=\"20\" height=\"20\"><image x=\"5\" y=\"5\" width=\"8\" height=\"8\" "
                       "href=\"a.png\"/></svg>",
                       1u) == REDDO2D_READ) &&
                  (pixel(5u, 5u) == 0xffff0000u) && (pixel(8u, 5u) != 0xffff0000u) && (pixel(8u, 5u) != 0xff00ff00u),
              "a smooth image mixes the pixels round each place");
    cli_check(painted("<svg width=\"20\" height=\"20\"><image width=\"4\" height=\"4\" href=\"b.png\"/></svg>", 0u) ==
                  REDDO2D_NAME_UNKNOWN,
              "an image with no raster is a refusal");
    cli_check(painted("<svg width=\"20\" height=\"20\"><image width=\"4\" height=\"4\" "
                      "href=\"data:image/jpeg;base64,AAAA\"/></svg>",
                      0u) == REDDO2D_UNKNOWN,
              "a data url that is not a PNG in base64 is a refusal");
    cli_check(painted("<svg width=\"20\" height=\"20\"><image width=\"4\" height=\"4\" "
                      "href=\"data:image/png;base64,!!!!\"/></svg>",
                      0u) == REDDO2D_NUMBER,
              "base64 that does not read is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    images_checked();
    svg_reach_checked();
    return cli_on_check();
}
