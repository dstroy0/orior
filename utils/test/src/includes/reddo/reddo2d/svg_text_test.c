// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_text_test.c: the check of the text of SVG. A character comes from the pen program that the font-family names,
// then from the code face. A run continues from the run before it, and a `tspan` places it and paints it with its own
// style. A text anchor moves a chunk by its length. Blanks fold into one space.
//
// An italic slants a glyph, a weight widens the pen, and a stroke outlines the glyphs. A character that no font holds
// is a refusal
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"
#include "svg_reach_check.h"
#include "svg_text_face.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 128u
#define CHECK_RULES 4u
#define CHECK_TABLE 16u
#define CHECK_SIDE 40u

// A pen program named box: the letter I is one stroke 200 units wide down the middle of its cell, from 100 to the
// baseline at 800. At a font-size of 20 its bar lies 2 pixels each side of the middle of its cell
static const char s_program_text[] = "font box\n"
                                     "em 1000\n"
                                     "baseline 800\n"
                                     "glyph letter-i U+0049\n"
                                     "line 250 100 250 800 w 200\n"
                                     "end\n";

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
static FontProgram s_program;
static const FontProgram *s_programs[1];
static Font s_face;
static unsigned int s_face_ranges[FONT_RANGES][3];
static const Font *s_face_given;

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

// The text painted over a clear raster, with the program box and the code face where `face` is 1. The answer is the
// first refusal
static unsigned int painted(const char *text, unsigned int face)
{
    for (unsigned int at = 0u; at < (CHECK_SIDE * CHECK_SIDE); at += 1u)
    {
        s_pixels[at] = 0u;
    }
    s_raster = (Raster){.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int read = document_of(text);
    const unsigned int answer =
        (read == REDDO2D_READ)
            ? EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &s_document, .raster = &s_raster,
                         .transform = {.scale_x = 1.0f, .scale_y = 1.0f}, .first_shape = 0u,
                         .shapes = s_document.shapes_drawn, .programs = s_programs, .programs_count = 1u,
                         .face = (face == 1u) ? s_face_given : EMBED_NULL, .owner = g_view_owner, .shape_out = &s_shape,
                         .reach_out = s_reach)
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

// the head of an svg of the check, and the head of a text in the program box at a font-size of 20
#define CHECK_SVG "<svg width=\"40\" height=\"40\">"
#define CHECK_TEXT "<text y=\"20\" font-family=\"box\" font-size=\"20\" "

static void runs_checked(void)
{
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\">II</text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0xff000000u) && (pixel(12u, 12u) == 0u) && (pixel(17u, 12u) == 0xff000000u),
              "a glyph of a program draws its stroke, and steps half an em for its cell");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"22\" text-anchor=\"end\">II</text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0xff000000u) && (pixel(17u, 12u) == 0xff000000u) && (pixel(27u, 12u) == 0u),
              "a text anchor of end moves the chunk back by its length");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"12\" text-anchor=\"middle\">II</text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0xff000000u) && (pixel(17u, 12u) == 0xff000000u),
              "a text anchor of middle moves the chunk back by half its length");
    cli_check(
        (painted(CHECK_SVG CHECK_TEXT "x=\"2\">I<tspan fill=\"#f00\">I</tspan></text></svg>", 0u) == REDDO2D_READ) &&
            (pixel(7u, 12u) == 0xff000000u) && (pixel(17u, 12u) == 0xffff0000u),
        "a tspan continues from the run before it and paints with its own style");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\">I<tspan x=\"22\">I</tspan></text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(17u, 12u) == 0u) && (pixel(27u, 12u) == 0xff000000u),
              "a tspan with an x places its run there");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\">  I \n  I  </text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0xff000000u) && (pixel(17u, 12u) == 0u) && (pixel(27u, 12u) == 0xff000000u),
              "blanks fold into one space, and the blanks at the ends of a text draw nothing");
}

static void fonts_checked(void)
{
    cli_check((painted(CHECK_SVG "<text x=\"2\" y=\"20\" font-size=\"20\">T</text></svg>", 1u) == REDDO2D_READ) &&
                  (pixel(8u, 12u) == 0xff000000u) && (pixel(11u, 12u) == 0u) && (pixel(8u, 4u) == 0u),
              "a character that no program holds comes from the code face");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\">IT</text></svg>", 1u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0xff000000u) && (pixel(18u, 12u) == 0xff000000u) && (pixel(15u, 12u) == 0u),
              "a run takes the program first and the code face after it");
    cli_check(painted(CHECK_SVG CHECK_TEXT "x=\"2\">Q</text></svg>", 1u) == REDDO2D_NAME_UNKNOWN,
              "a character that no font holds is a refusal");
    cli_check(painted(CHECK_SVG CHECK_TEXT "x=\"2\">\xff</text></svg>", 0u) == REDDO2D_UNKNOWN,
              "a text that is not UTF-8 is a refusal");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\" font-style=\"italic\">I</text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(10u, 7u) == 0xff000000u) && (pixel(4u, 7u) == 0u),
              "an italic slants the glyph to the right above the baseline");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\" font-weight=\"800\">I</text></svg>", 0u) == REDDO2D_READ) &&
                  (pixel(10u, 12u) == 0xff000000u) && (pixel(3u, 12u) == 0xff000000u),
              "a weight of 800 draws the pen at twice its width");
    cli_check((painted(CHECK_SVG CHECK_TEXT "x=\"2\" fill=\"none\" stroke=\"#f00\" stroke-width=\"2\">I</text></svg>",
                       0u) == REDDO2D_READ) &&
                  (pixel(7u, 12u) == 0u) && ((pixel(4u, 12u) & 0x00ff0000u) == 0x00ff0000u),
              "a stroke outlines the glyph");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    unsigned int line = 0u;
    const unsigned int read =
        EMBED_CALL(font_program.read, FontProgramCfg, .text = s_program_text, .size = EMBED_SIZEOF(s_program_text) - 1u,
                   .owner = g_view_owner, .program_out = &s_program, .line_out = &line);
    s_programs[0] = &s_program;
    const int face = EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_face, .data = s_face_bytes,
                                .size = SVG_TEXT_FACE_BYTES, .ranges = s_face_ranges);
    s_face_given = (face != 0) ? &s_face : EMBED_NULL;
    cli_check((read == FONT_READ) && (face != 0), "the program box and the code face read");
    runs_checked();
    fonts_checked();
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_program);
    svg_reach_checked();
    return cli_on_check();
}
