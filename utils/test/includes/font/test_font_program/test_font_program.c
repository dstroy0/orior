// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_program.c: the read of a font program. A program with a component, an order, a locale layer and the
// facts of its characters reads whole. Each check refuses a program that breaks it, with the line
#include "includes/font/font_program.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static FontProgram s_program;

// a program with two glyphs, a component, an order, a layer, the categories of characters and a kern pair
static const char s_whole[] = "; a remark\n"
                              "font sample\n"
                              "em 1000\n"
                              "baseline 800\n"
                              "pen 90\n"
                              "category wide U+4E00..U+9FFF\n"
                              "width 2\n"
                              "end\n"
                              "category letter.hebrew U+05D0..U+05EA\n"
                              "step w\n"
                              "end\n"
                              "category mark U+0300..U+0302\n"
                              "onto w\n"
                              "end\n"
                              "category mark.above U+0303..U+036F\n"
                              "end\n"
                              "category letter.arabic.dual U+0628\n"
                              "step w\n"
                              "joins e w\n"
                              "end\n"
                              "kern U+0041 U+0056 -60\n"
                              "glyph dot-top\n"
                              "dot 250 200 w 120\n"
                              "end\n"
                              "glyph i U+0069\n"
                              "use dot-top 0 0\n"
                              "line 250 400 250 800 w 90 60 tip sweep\n"
                              "order 2 1 source \"a teacher\"\n"
                              "end\n"
                              "glyph ten U+5341\n"
                              "line 100 450 900 450\n"
                              "line 500 100 500 900 tip hook\n"
                              "end\n"
                              "rule last dot-top\n"
                              "layer ja-JP source \"the ministry's guide\"\n"
                              "step s w\n"
                              "order ten 2 1\n"
                              "form i\n"
                              "line 250 400 250 800\n"
                              "end\n"
                              "end\n";

// the program at `text` read into s_program: the answer, with its line into `line`
static unsigned int read_text(const char *text, unsigned int *line)
{
    const unsigned long long size = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 1u << 16u);
    return EMBED_CALL(font_program.read, FontProgramCfg, .text = text, .size = size, .owner = g_checks_owner,
                      .program_out = &s_program, .line_out = line);
}

void setUp(void)
{
}

void tearDown(void)
{
    EMBED_CALL(font_program.release, FontProgramCfg, .program = &s_program);
}

void test_a_whole_program_reads_with_its_head_and_tables(void)
{
    unsigned int line = 99u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(0u, line);
    TEST_ASSERT_EQUAL_STRING("sample", s_program.name);
    TEST_ASSERT_EQUAL_INT(1000, s_program.em);
    TEST_ASSERT_EQUAL_INT(90, s_program.pen);
    TEST_ASSERT_EQUAL_UINT(4u, s_program.glyphs);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.strokes);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.uses);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.orders);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.ranges);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.kerns);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.layers);
    TEST_ASSERT_EQUAL_UINT(1u, s_program.rules);
    TEST_ASSERT_EQUAL_UINT(5u, s_program.categories);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_program.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_program.line);
}

void test_a_glyph_holds_its_strokes_after_its_components(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    const FontGlyph *const glyph = &s_program.glyph[1];
    TEST_ASSERT_EQUAL_STRING("i", glyph->name);
    TEST_ASSERT_EQUAL_UINT(0x69u, glyph->code);
    TEST_ASSERT_EQUAL_UINT(1u, glyph->stroke_count);
    TEST_ASSERT_EQUAL_UINT(2u, glyph->strokes);
    TEST_ASSERT_EQUAL_UINT(1u, glyph->depth);
    const FontStroke *const stroke = &s_program.stroke[glyph->stroke_first];
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_LINE, stroke->kind);
    TEST_ASSERT_EQUAL_INT(90, stroke->width_from);
    TEST_ASSERT_EQUAL_INT(60, stroke->width_to);
    TEST_ASSERT_EQUAL_UINT(FONT_TIP_SWEEP, stroke->tip);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.use[glyph->use_first].component);
}

void test_an_order_and_a_layer_keep_their_sources(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(1u, s_program.order[0].glyph);
    TEST_ASSERT_EQUAL_UINT(FONT_BASE, s_program.order[0].layer);
    TEST_ASSERT_EQUAL_UINT8(2u, s_program.order[0].piece[0]);
    TEST_ASSERT_EQUAL_STRING("a teacher", s_program.order[0].source);
    TEST_ASSERT_EQUAL_STRING("ja-JP", s_program.layer[0].tag);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_program.layer[0].step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, s_program.layer[0].line);
    TEST_ASSERT_EQUAL_STRING("the ministry's guide", s_program.layer[0].source);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.order[1].glyph);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.order[1].layer);
    const FontGlyph *const form = &s_program.glyph[3];
    TEST_ASSERT_EQUAL_UINT(1u, form->base);
    TEST_ASSERT_EQUAL_UINT(0u, form->layer);
    TEST_ASSERT_EQUAL_UINT(0x69u, form->code);
}

void test_the_glyphs_go_by_character_and_the_ranges_by_first(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.coded);
    TEST_ASSERT_EQUAL_UINT(2u, font_program_coded(&s_program, 0x5341u));
    TEST_ASSERT_EQUAL_UINT(FONT_BASE, font_program_coded(&s_program, 0x41u));
    TEST_ASSERT_EQUAL_UINT(0x300u, s_program.range[0].first);
    TEST_ASSERT_EQUAL_UINT(0x4E00u, s_program.range[4].first);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.category[s_program.range[4].category].width);
}

void test_a_category_takes_the_facts_it_leaves_out_from_its_chain(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    const FontCategory *const above = &s_program.category[s_program.range[1].category];
    TEST_ASSERT_EQUAL_STRING("mark.above", above->name);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, above->onto);
    TEST_ASSERT_EQUAL_UINT(1u, above->width);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NONE, above->step);
    const FontCategory *const dual = &s_program.category[s_program.range[3].category];
    TEST_ASSERT_EQUAL_UINT((1u << FONT_DIRECTION_E) | (1u << FONT_DIRECTION_W), dual->joins);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, dual->step);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\ncategory a.b.c U+41\nend\ncategory a\nwidth 2\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.category[s_program.range[0].category].width);
}

void test_a_broken_chain_a_fact_twice_and_a_step_on_one_axis_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a..b\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a.\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory A\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\ncategory a\nwidth 1\nwidth 2\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(4u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\ncategory a\nend\ncategory a\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\ncategory a\nstep up\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nstep e w\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nstep ne ne\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nstep ne se\ncompose hangul\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NE, s_program.step);
    TEST_ASSERT_EQUAL_INT(1, s_program.hangul);
}

void test_a_program_with_no_head_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_NO_HEAD, read_text("em 1000\nfont late\n", &line));
    TEST_ASSERT_EQUAL_UINT(1u, line);
    TEST_ASSERT_NULL(s_program.cell);
}

void test_an_unknown_statement_is_refused_at_its_line(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\n\nspin 3\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
}

void test_an_order_that_is_no_permutation_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_ORDER,
                           read_text("font a\nglyph x\nline 0 0 1 1\nline 1 1 2 2\norder 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_ORDER, read_text("font a\nglyph x\nline 0 0 1 1\norder 1 2\nend\n", &line));
}

void test_a_join_of_two_pieces_is_one_stroke_of_the_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nglyph x\nline 0 0 1 1\nline 1 1 2 2\norder 2+1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.order[0].count);
    TEST_ASSERT_EQUAL_UINT8(0u, s_program.order[0].joined[0]);
    TEST_ASSERT_EQUAL_UINT8(1u, s_program.order[0].joined[1]);
}

void test_a_component_after_its_glyph_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_LATER, read_text("font a\nglyph x\nuse y 0 0\nend\nglyph y\ndot 0 0\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_NAME_UNKNOWN, read_text("font a\nglyph x\nuse z 0 0\nend\n", &line));
}

void test_a_component_takes_one_scale_for_both_or_a_scale_across_and_a_scale_down(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 10 20 50 200\nend\n"
                                                "glyph z\nuse y 0 0 40\nend\nglyph w\nuse y 0 0\nend\n",
                                                &line));
    TEST_ASSERT_EQUAL_INT(10, s_program.use[0].dx);
    TEST_ASSERT_EQUAL_INT(20, s_program.use[0].dy);
    TEST_ASSERT_EQUAL_INT(50, s_program.use[0].scale_x);
    TEST_ASSERT_EQUAL_INT(200, s_program.use[0].scale_y);
    TEST_ASSERT_EQUAL_INT(40, s_program.use[1].scale_x);
    TEST_ASSERT_EQUAL_INT(40, s_program.use[1].scale_y);
    TEST_ASSERT_EQUAL_INT(100, s_program.use[2].scale_x);
    TEST_ASSERT_EQUAL_INT(100, s_program.use[2].scale_y);
    TEST_ASSERT_EQUAL_UINT(FONT_WORDS,
                           read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 0 0 50 50 50\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE,
                           read_text("font a\nglyph y\ndot 0 0\nend\nglyph x\nuse y 0 0 50 0\nend\n", &line));
}

void test_the_edges_after_a_stroke_are_its_outline(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph x\nline 0 0 9 0\nline 0 5 9 5\n"
                                                "edge line 0 4 9 4\nedge quad 9 4 12 5 9 6\n"
                                                "edge cubic 9 6 6 7 3 7 0 6\nedge line 0 6 0 4\nend\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(4u, s_program.edges);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.stroke[0].edges);
    TEST_ASSERT_EQUAL_UINT(4u, s_program.stroke[1].edges);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.stroke[1].edge_first);
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_QUAD, s_program.edge[1].kind);
    TEST_ASSERT_EQUAL_INT(12, s_program.edge[1].x[1]);
    TEST_ASSERT_EQUAL_UINT(FONT_STROKE_CUBIC, s_program.edge[2].kind);
    TEST_ASSERT_EQUAL_INT(7, s_program.edge[2].y[2]);
}

// the edge of one line, eight times
#define TEST_EDGES_EIGHT                                                                                               \
    "edge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\n"                  \
    "edge line 0 0 1 1\nedge line 0 0 1 1\nedge line 0 0 1 1\n"

void test_an_edge_with_no_stroke_an_unknown_edge_and_too_many_edges_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_EDGE_ALONE, read_text("font a\nglyph x\nedge line 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_UNKNOWN, read_text("font a\nglyph x\nline 0 0 9 9\nedge arc 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_WORDS, read_text("font a\nglyph x\nline 0 0 9 9\nedge quad 0 0 1 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(
        FONT_STROKES_MANY,
        read_text("font a\nglyph x\nline 0 0 9 9\n" TEST_EDGES_EIGHT TEST_EDGES_EIGHT TEST_EDGES_EIGHT TEST_EDGES_EIGHT
                  "edge line 0 0 1 1\nend\n",
                  &line));
}

void test_two_glyphs_of_one_name_or_one_character_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x\nend\nglyph x\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x U+41\nend\nglyph y U+41\nend\n", &line));
}

void test_two_ranges_that_overlap_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE,
                           read_text("font a\ncategory one U+4E00..U+4E10\nend\ncategory two U+4E10\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(4u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\ncategory one U+4E00..U+4E10\nend\ncategory two U+4E11\nend\n", &line));
}

void test_a_layer_replaces_only_what_the_base_has(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_LAYER_ONLY, read_text("font a\nlayer zh-TW\nform q\nend\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(3u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_LAYER_ONLY, read_text("font a\nlayer zh-TW\norder q 1\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nlayer zh-TW\nend\nlayer zh-TW\nend\n", &line));
}

void test_a_text_past_its_bound_and_a_number_past_its_range_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TEXT_LONG,
                           read_text("font a\nglyph a-name-past-the-bound-of-thirty-two-bytes\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nem 8\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_NUMBER, read_text("font a\nem ten\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, read_text("font a\nkern U+110000 U+41 3\n", &line));
}

void test_a_block_left_open_or_an_end_at_the_top_is_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_BLOCK, read_text("font a\nglyph x\ndot 0 0\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_BLOCK, read_text("font a\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(2u, line);
}

// the program s_whole baked at 32 pixels for the locale `tag` into s_sheet: the answer
static FontSheet s_sheet;
static unsigned int bake_whole(const char *tag, unsigned long long budget)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    return EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 32u, .tag = tag,
                      .budget = budget, .owner = g_checks_owner, .sheet_out = &s_sheet);
}

// one frame of `code` from the program at 32 pixels for `tag` into s_frame, with the pen at `pen` percent and
// `room_bytes` of room: the answer
static unsigned char s_frame[32u * 32u];
static unsigned char s_room[1u << 20u];
static FontSheetGlyph s_frame_glyph;
static unsigned int frame_drawn(unsigned int code, const char *tag, unsigned int stroke, unsigned int share,
                                unsigned int pen, unsigned long long room_bytes)
{
    return EMBED_CALL(font_bake_table.frame, FontBakeCfg, .program = &s_program, .pixels = 32u, .tag = tag, .pen = pen,
                      .code = code, .stroke = stroke, .share = share, .glyph_out = &s_frame_glyph, .cover_out = s_frame,
                      .room = s_room, .room_bytes = room_bytes);
}
static unsigned int frame_of(unsigned int code, const char *tag, unsigned int stroke, unsigned int share)
{
    return frame_drawn(code, tag, stroke, share, 100u, sizeof(s_room));
}

void test_a_bake_keeps_a_record_for_each_character(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(2u, s_sheet.glyphs);
    TEST_ASSERT_EQUAL_UINT(32u, s_sheet.height);
    TEST_ASSERT_EQUAL_UINT(16u, s_sheet.column);
    TEST_ASSERT_EQUAL_UINT(26u, s_sheet.baseline);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_sheet.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_sheet.line);
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x5341u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.width);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_NONE, glyph.step);
    TEST_ASSERT_EQUAL_UINT(0u, glyph.joins);
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    TEST_ASSERT_EQUAL_INT(
        0, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x41u, .glyph = &glyph));
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
    TEST_ASSERT_NULL(s_sheet.cell);
}

void test_a_bake_keeps_the_kern_pairs_in_pixels(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("", 1ULL << 20u));
    TEST_ASSERT_EQUAL_INT(-2,
                          EMBED_CALL(font_sheet.kern, FontSheetCfg, .sheet = &s_sheet, .code = 0x41u, .right = 0x56u));
    TEST_ASSERT_EQUAL_INT(0,
                          EMBED_CALL(font_sheet.kern, FontSheetCfg, .sheet = &s_sheet, .code = 0x56u, .right = 0x41u));
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_layer_gives_its_forms_its_orders_and_its_step(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("ja-JP", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_S, s_sheet.step);
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_W, s_sheet.line);
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x5341u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT8(2u, glyph.piece[0]);
    TEST_ASSERT_EQUAL_UINT8(1u, glyph.piece[1]);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x69u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(1u, glyph.pieces);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("xx-XX", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(FONT_DIRECTION_E, s_sheet.step);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x69u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_frame_draws_the_strokes_before_it_and_part_of_its_own(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    // the base order of ten: the bar, then the stem
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 0u, 0u));
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 0u, 500u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 24u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 0u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 24u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    // the order of the layer: the stem, then the bar
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "ja-JP", 0u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_EQUAL_UINT(FONT_NAME_UNKNOWN, frame_of(0x41u, "", 0u, 0u));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, frame_of(0x5341u, "", 0u, 1001u));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, frame_drawn(0x5341u, "", 0u, 0u, 0u, sizeof(s_room)));
    const unsigned long long needed =
        EMBED_CALL(font_bake_table.frame_bytes, FontBakeCfg, .program = &s_program, .pixels = 32u);
    TEST_ASSERT_EQUAL_UINT(FONT_NO_CELL, frame_drawn(0x5341u, "", 0u, 0u, 100u, needed - 1ULL));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_drawn(0x5341u, "", 0u, 0u, 100u, needed));
}

// the pixels of s_frame with at least half their cover, and the pixels with all of it
static unsigned int frame_covered(unsigned char least)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < sizeof(s_frame); at += 1u)
    {
        count += (s_frame[at] >= least) ? 1u : 0u;
    }
    return count;
}

void test_a_whole_stroke_with_an_outline_fills_its_exact_shape_and_a_part_draws_its_pen(void)
{
    unsigned int line = 0u;
    // a square of 16 pixels at 32 pixels, its corners sharp, on a stroke of a thin pen
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nem 1000\nbaseline 1000\ncategory wide U+4E00..U+9FFF\nwidth 2\nend\n"
                                     "glyph box U+53E3\nline 250 500 750 500 w 10\nedge line 250 250 750 250\n"
                                     "edge line 750 250 750 750\nedge line 750 750 250 750\n"
                                     "edge line 250 750 250 250\nend\n",
                                     &line));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = sizeof(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", FONT_PROGRAM_STROKES, 0u));
    TEST_ASSERT_UINT_WITHIN(16u, 256u, frame_covered(128u));
    TEST_ASSERT_GREATER_OR_EQUAL_UINT(196u, frame_covered(255u));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = sizeof(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", 0u, 500u));
    TEST_ASSERT_LESS_THAN_UINT(16u, frame_covered(128u));
}

void test_the_edge_of_one_outline_inside_another_leaves_no_seam(void)
{
    unsigned int line = 0u;
    // the square of 16 pixels, and a bar whose left edge runs through the centers of column 16 inside the square
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           read_text("font a\nem 1000\nbaseline 1000\ncategory wide U+4E00..U+9FFF\nwidth 2\nend\n"
                                     "glyph box U+53E3\nline 250 500 750 500 w 10\nedge line 250 250 750 250\n"
                                     "edge line 750 250 750 750\nedge line 750 750 250 750\n"
                                     "edge line 250 750 250 250\nline 516 500 875 500 w 10\n"
                                     "edge line 516 375 875 375\nedge line 875 375 875 625\n"
                                     "edge line 875 625 516 625\nedge line 516 625 516 375\nend\n",
                                     &line));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_frame, .val = 0, .bytes = sizeof(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x53e3u, "", FONT_PROGRAM_STROKES, 0u));
    for (unsigned int row = 9u; row < 23u; row += 1u)
    {
        for (unsigned int column = 9u; column < 23u; column += 1u)
        {
            TEST_ASSERT_EQUAL_UINT8(255u, s_frame[(row * 32u) + column]);
        }
    }
    // the bar past the square
    TEST_ASSERT_EQUAL_UINT8(255u, s_frame[(16u * 32u) + 26u]);
}

void test_a_frame_past_the_last_stroke_draws_the_whole_glyph(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    static unsigned char s_last[sizeof(s_frame)];
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", 1u, 1000u));
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_last, .src = s_frame, .bytes = sizeof(s_frame));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x5341u, "", FONT_PROGRAM_STROKES, 0u));
    TEST_ASSERT_EQUAL_UINT8_ARRAY(s_last, s_frame, sizeof(s_frame));
    // the cross of ten, two columns wide: its bar at row 14, its stem at column 16, and nothing at the corner
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(14u * 32u) + 8u]);
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(30u * 32u) + 1u]);
}

void test_pieces_that_the_order_joins_sweep_as_one_stroke(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph l U+6C\nline 100 200 100 600\nline 100 600 400 600\n"
                                                "order 1+2\nend\n",
                                                &line));
    // the two pieces are 400 and 300 units long: half of 700 is 350 units along the first, and the second has not
    // begun. The glyph is one column wide, 16 pixels a row
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x6Cu, "", 0u, 500u));
    TEST_ASSERT_EQUAL_UINT(2u, s_frame_glyph.pieces);
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(15u * 16u) + 3u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_frame[(19u * 16u) + 10u]);
    TEST_ASSERT_EQUAL_UINT(FONT_READ, frame_of(0x6Cu, "", 0u, 1000u));
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_frame[(19u * 16u) + 10u]);
}

void test_each_neighbor_moves_one_cell_and_none_moves_nothing(void)
{
    static const int s_across[FONT_DIRECTIONS] = {0, 1, 1, 1, 0, -1, -1, -1};
    static const int s_down[FONT_DIRECTIONS] = {-1, -1, 0, 1, 1, 1, 0, -1};
    int across = 9;
    int down = 9;
    for (unsigned int direction = 0u; direction < FONT_DIRECTIONS; direction += 1u)
    {
        TEST_ASSERT_EQUAL_INT(1, EMBED_CALL(font_sheet.move, FontSheetCfg, .direction = direction,
                                            .across_out = &across, .down_out = &down));
        TEST_ASSERT_EQUAL_INT(s_across[direction], across);
        TEST_ASSERT_EQUAL_INT(s_down[direction], down);
    }
    TEST_ASSERT_EQUAL_INT(0, EMBED_CALL(font_sheet.move, FontSheetCfg, .direction = FONT_DIRECTION_NONE,
                                        .across_out = &across, .down_out = &down));
    TEST_ASSERT_EQUAL_INT(0, across);
    TEST_ASSERT_EQUAL_INT(0, down);
}

void test_a_component_that_a_rule_puts_last_goes_last_in_the_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph dot\ndot 0 0\nend\nglyph j U+6A\nuse dot 0 0\n"
                                                "line 0 0 0 9\nline 0 9 5 9\nend\nrule last dot\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ,
                           EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 16u,
                                      .budget = 1ULL << 20u, .owner = g_checks_owner, .sheet_out = &s_sheet));
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x6Au, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(3u, glyph.pieces);
    TEST_ASSERT_EQUAL_UINT8(2u, glyph.piece[0]);
    TEST_ASSERT_EQUAL_UINT8(3u, glyph.piece[1]);
    TEST_ASSERT_EQUAL_UINT8(1u, glyph.piece[2]);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_bake_past_its_budget_or_its_size_is_refused(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_BUDGET, bake_whole("", 64ULL));
    TEST_ASSERT_NULL(s_sheet.cell);
    TEST_ASSERT_EQUAL_UINT(FONT_PIXELS,
                           EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 3u,
                                      .budget = 1ULL << 20u, .owner = g_checks_owner, .sheet_out = &s_sheet));
}

void test_strokes_past_the_bound_of_a_glyph_are_refused(void)
{
    static char s_many[4096];
    VerbaLinea text = {s_many, sizeof(s_many), 0ULL};
    mmgr_line_put(&text, "font a\nglyph x\n");
    for (unsigned int stroke = 0u; stroke <= FONT_PROGRAM_STROKES; stroke += 1u)
    {
        mmgr_line_put(&text, "dot 0 0\n");
    }
    mmgr_line_put(&text, "end\n");
    (void)mmgr_line_finish(&text);
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_STROKES_MANY, read_text(s_many, &line));
    TEST_ASSERT_EQUAL_UINT(3u + FONT_PROGRAM_STROKES, line);
}
