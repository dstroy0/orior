// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// svg_style_test.c: the check of the cascade of the style of SVG. The sheet reads its rules, goes by a comment and a
// rule at a keyword, and sorts the rules by weight and place. A node takes its presentation attributes, then the rules
// it matches, then its `style` attribute.
//
// A property that inherits comes from the parent, and one that does not starts again. `inherit` takes the parent's
// value. A bad value is a refusal at its line, and a property that SVG does not hold goes by. A selector with a part
// past a type, a class and an id is a refusal, and so is a rule that does not close
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/svg.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_NODES 64u
#define CHECK_ATTRIBUTES 64u
#define CHECK_RULES 16u

static Reddo2dXmlNode s_nodes[CHECK_NODES];
static Reddo2dXmlAttribute s_attributes[CHECK_ATTRIBUTES];
static Reddo2dXml s_xml;
static Reddo2dSvgRule s_rules[CHECK_RULES];
static unsigned int s_rules_count;
static Reddo2dSvgStyle s_styles[CHECK_NODES];

// the art of the check
static const char s_art[] = "<svg fill=\"red\" stroke-width=\"2\" font-size=\"20\">\n"
                            "<style><![CDATA[\n"
                            "  /* the sheet */\n"
                            "  @media print { path { fill: blue } }\n"
                            "  path { stroke: #00f }\n"
                            "  .hot, #star { fill: orange !important; stroke-dasharray: 1 2 3 }\n"
                            "  path.hot.big { stroke-width: 50% }\n"
                            "  #star { opacity: 50% }\n"
                            "]]></style>\n"
                            "<g opacity=\"0.5\" color=\"#102030\" style=\"stroke-linecap: round; display: none\">\n"
                            "<path class=\"hot big\" fill=\"green\" stroke-linejoin=\"bevel\" font-size=\"2em\"/>\n"
                            "<path id=\"star\" style=\"fill: currentColor; stroke-opacity: 0.25; marker: url(#dot); "
                            "paint-order: normal\" stroke-miterlimit=\"8\"/>\n"
                            "<rect fill=\"inherit\" visibility=\"hidden\" stroke=\"url(#shine) none\" "
                            "font-weight=\"bolder\" font-family=\" 'Sans' \"/>\n"
                            "</g>\n"
                            "</svg>\n";

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text read as XML, its sheet read with room for `room` rules, and the style of each node. The answer is the
// first refusal, with its line into `line`
static unsigned int styled_of(const char *text, unsigned int room, unsigned int *line)
{
    s_xml.nodes = s_nodes;
    s_xml.nodes_room = CHECK_NODES;
    s_xml.attributes = s_attributes;
    s_xml.attributes_room = CHECK_ATTRIBUTES;
    *line = 0u;
    unsigned int answer = EMBED_CALL(reddo2d_xml.read, Reddo2dXmlCfg, .text = text, .length = length_of(text),
                                     .xml = &s_xml, .line_out = line);
    answer = (answer == REDDO2D_READ) ? EMBED_CALL(reddo2d_svg_style.sheet_read, Reddo2dSvgStyleCfg, .xml_read = &s_xml,
                                                   .rules = s_rules, .rules_room = room, .count_out = &s_rules_count,
                                                   .owner = g_cli_view_owner, .line_out = line)
                                      : answer;
    return (answer == REDDO2D_READ)
               ? EMBED_CALL(reddo2d_svg_style.styled, Reddo2dSvgStyleCfg, .xml_read = &s_xml, .rules_read = s_rules,
                            .rules_count = s_rules_count, .styles = s_styles, .reference = 100.0f, .line_out = line)
               : answer;
}

// whether the piece of the art is the terminated `word`
static int piece_is(Reddo2dXmlPiece piece, const char *word)
{
    return EMBED_CALL(reddo2d_xml.is, Reddo2dXmlCfg, .xml_read = &s_xml, .piece = piece, .name = word);
}

// whether two floats lie within a thousandth of each other
static int near(float one, float other)
{
    const float gap = one - other;
    return (gap < 0.001f) && (gap > -0.001f);
}

static void sheet_checked(void)
{
    unsigned int line = 0u;
    cli_check(styled_of(s_art, CHECK_RULES, &line) == REDDO2D_READ, "the art reads and takes its style");
    unsigned int most = 0u;
    EMBED_CALL(reddo2d_svg_style.rules_counted, Reddo2dSvgStyleCfg, .xml_read = &s_xml, .count_out = &most);
    cli_check((most >= s_rules_count) && (s_rules_count == 5u),
              "the sheet gives a rule for each selector, the rule at a keyword gone by, inside the count");
    cli_check(piece_is(s_rules[0].type, "path") && piece_is(s_rules[1].classes[0], "hot") &&
                  piece_is(s_rules[2].type, "path") && (s_rules[2].class_count == 2u) &&
                  piece_is(s_rules[3].id, "star") && piece_is(s_rules[4].id, "star") &&
                  (s_rules[3].order < s_rules[4].order),
              "the rules sort by weight, a type, then classes, then an id, and then by place");
}

static void cascade_checked(void)
{
    const Reddo2dSvgStyle *const top = &s_styles[0];
    const Reddo2dSvgStyle *const group = &s_styles[3];
    const Reddo2dSvgStyle *const hot = &s_styles[4];
    const Reddo2dSvgStyle *const star = &s_styles[5];
    const Reddo2dSvgStyle *const box = &s_styles[6];
    cli_check((top->fill.color == 0xffff0000u) && near(top->stroke_width, 2.0f) && near(top->font_size, 20.0f) &&
                  (top->stroke.kind == REDDO2D_SVG_PAINT_NONE) && near(top->miter_limit, 4.0f),
              "the top takes its presentation attributes over the first values");
    cli_check(near(group->opacity, 0.5f) && (group->color == 0xff102030u) && (group->cap == VECTOR_CAP_ROUND) &&
                  (group->shown == 0u) && (group->fill.color == 0xffff0000u),
              "a group takes its attributes and its style attribute, and inherits the fill");
    cli_check((hot->fill.color == 0xffffa500u) && (hot->stroke.color == 0xff0000ffu) &&
                  near(hot->stroke_width, 50.0f) && (hot->join == VECTOR_JOIN_BEVEL) && near(hot->font_size, 40.0f),
              "the rules go over the presentation attributes, the heavier rule last, and an em is of the parent");
    cli_check((hot->dash_count == 6u) && near(hot->dashes[3], 1.0f) && near(hot->dashes[5], 3.0f),
              "an odd count of dashes goes twice");
    cli_check((hot->cap == VECTOR_CAP_ROUND) && near(hot->opacity, 1.0f) && (hot->shown == 1u),
              "a property that inherits comes down, and opacity and display start again");
    cli_check((star->fill.kind == REDDO2D_SVG_PAINT_CURRENT) && near(star->opacity, 0.5f) &&
                  near(star->stroke_opacity, 0.25f) && near(star->miter_limit, 8.0f) &&
                  piece_is(star->marker_start, "dot") && piece_is(star->marker_mid, "dot") &&
                  piece_is(star->marker_end, "dot"),
              "the style attribute goes last, the marker sets all three, and paint-order goes by");
    cli_check((box->fill.color == 0xffff0000u) && (box->visible == 0u) && (box->stroke.kind == REDDO2D_SVG_PAINT_URL) &&
                  piece_is(box->stroke.url, "shine") && (box->stroke.fallback == REDDO2D_SVG_PAINT_NONE) &&
                  (box->font_weight == 700u) && piece_is(box->font_family, "'Sans'"),
              "inherit takes the parent's fill, and a url, bolder and a family read");
    cli_check((s_styles[2].fill.color == s_styles[1].fill.color) && (s_styles[2].shown == s_styles[1].shown),
              "a run of text takes the style of its element");
}

static void refusals_checked(void)
{
    unsigned int line = 0u;
    cli_check((styled_of("<svg>\n<path fill=\"#12\"/></svg>", CHECK_RULES, &line) == REDDO2D_NUMBER) && (line == 2u),
              "a bad color is a refusal at its line");
    cli_check(
        (styled_of("<svg><path stroke-linecap=\"pointy\"/></svg>", CHECK_RULES, &line) == REDDO2D_UNKNOWN) &&
            (styled_of("<svg><path style=\"fill red\"/></svg>", CHECK_RULES, &line) == REDDO2D_UNKNOWN) &&
            (styled_of("<svg><path stroke-width=\"-1\"/></svg>", CHECK_RULES, &line) == REDDO2D_RANGE) &&
            (styled_of("<svg><path style=\"stroke-dasharray: 1 -2\"/></svg>", CHECK_RULES, &line) == REDDO2D_NUMBER),
        "a word that a property does not hold, a declaration with no colon, and a length below 0 are refusals");
    cli_check(styled_of("<svg><path style=\"foo: bar; fill: blue\"/></svg>", CHECK_RULES, &line) == REDDO2D_READ,
              "a property that SVG does not hold goes by");
    cli_check(
        (styled_of("<svg><style>\ng > path { fill: red }</style></svg>", CHECK_RULES, &line) == REDDO2D_UNKNOWN) &&
            (line == 2u),
        "a selector with a part past a type, a class and an id is a refusal at its line");
    cli_check((styled_of("<svg><style>path { fill: red </style></svg>", CHECK_RULES, &line) == REDDO2D_BLOCK) &&
                  (styled_of("<svg><style>/* open</style></svg>", CHECK_RULES, &line) == REDDO2D_BLOCK) &&
                  (styled_of("<svg><style>@media x { a { } </style></svg>", CHECK_RULES, &line) == REDDO2D_BLOCK),
              "a rule, a comment and a block at a keyword that do not close are refusals");
    cli_check(styled_of("<svg><style>a, b { }</style></svg>", 1u, &line) == REDDO2D_TABLE_FULL,
              "a sheet past the room of its table is a refusal");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    sheet_checked();
    cascade_checked();
    refusals_checked();
    return cli_on_check();
}
