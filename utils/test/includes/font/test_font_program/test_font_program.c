// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font_program.c: the read of a font program. A program with a component, an order, a locale layer and the
// facts of its characters reads whole. Each check refuses a program that breaks it, with the line
#include "includes/font/font_program.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static FontProgram s_program;

// a program with two glyphs, a component, an order, a layer, the facts of characters and a kern pair
static const char s_whole[] = "; a remark\n"
                              "font sample\n"
                              "em 1000\n"
                              "baseline 800\n"
                              "pen 90\n"
                              "width 2 U+4E00..U+9FFF\n"
                              "class L U+0041..U+005A\n"
                              "class R U+05D0..U+05EA\n"
                              "cluster mark U+0300..U+036F\n"
                              "join dual U+0628\n"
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
                              "step ttb\n"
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
    TEST_ASSERT_EQUAL_UINT(FONT_STEP_TTB, s_program.layer[0].step);
    TEST_ASSERT_EQUAL_STRING("the ministry's guide", s_program.layer[0].source);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.order[1].glyph);
    TEST_ASSERT_EQUAL_UINT(0u, s_program.order[1].layer);
    const FontGlyph *const form = &s_program.glyph[3];
    TEST_ASSERT_EQUAL_UINT(1u, form->base);
    TEST_ASSERT_EQUAL_UINT(0u, form->layer);
    TEST_ASSERT_EQUAL_UINT(0x69u, form->code);
}

void test_the_glyphs_go_by_character_and_the_ranges_by_fact(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    TEST_ASSERT_EQUAL_UINT(2u, s_program.coded);
    TEST_ASSERT_EQUAL_UINT(2u, font_program_coded(&s_program, 0x5341u));
    TEST_ASSERT_EQUAL_UINT(FONT_BASE, font_program_coded(&s_program, 0x41u));
    TEST_ASSERT_EQUAL_UINT(FONT_FACT_WIDTH, s_program.range[0].fact);
    TEST_ASSERT_EQUAL_UINT(2u, s_program.range[0].value);
    TEST_ASSERT_EQUAL_UINT(FONT_CLASS_R, s_program.range[2].value);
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

void test_two_glyphs_of_one_name_or_one_character_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x\nend\nglyph x\nend\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nglyph x U+41\nend\nglyph y U+41\nend\n", &line));
}

void test_two_ranges_of_one_fact_that_overlap_are_refused(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_TWICE, read_text("font a\nwidth 2 U+4E00..U+4E10\nwidth 1 U+4E10\n", &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nwidth 2 U+4E00..U+4E10\nclass L U+4E10\n", &line));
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
static unsigned char s_cover[32u * 32u];
static unsigned int bake_whole(const char *tag, unsigned long long budget)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text(s_whole, &line));
    return EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program, .pixels = 32u, .tag = tag, .pen = 100u,
                      .budget = budget, .owner = g_checks_owner, .sheet_out = &s_sheet);
}

void test_a_bake_keeps_a_record_and_a_cell_for_each_character(void)
{
    TEST_ASSERT_EQUAL_UINT(FONT_READ, bake_whole("", 1ULL << 20u));
    TEST_ASSERT_EQUAL_UINT(2u, s_sheet.glyphs);
    TEST_ASSERT_EQUAL_UINT(32u, s_sheet.height);
    TEST_ASSERT_EQUAL_UINT(16u, s_sheet.column);
    TEST_ASSERT_EQUAL_UINT(26u, s_sheet.baseline);
    TEST_ASSERT_EQUAL_UINT(FONT_STEP_LTR, s_sheet.step);
    FontSheetGlyph glyph;
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x5341u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.width);
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.cover, FontSheetCfg, .sheet = &s_sheet, .glyph = &glyph, .cover = s_cover));
    // the cross of ten: its bar at row 14, its stem at column 16, and nothing at the corner
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_cover[(14u * 32u) + 8u]);
    TEST_ASSERT_GREATER_THAN_UINT8(200u, s_cover[(24u * 32u) + 16u]);
    TEST_ASSERT_EQUAL_UINT8(0u, s_cover[(30u * 32u) + 1u]);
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
    TEST_ASSERT_EQUAL_UINT(FONT_STEP_TTB, s_sheet.step);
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
    TEST_ASSERT_EQUAL_UINT(FONT_STEP_LTR, s_sheet.step);
    TEST_ASSERT_EQUAL_INT(
        1, EMBED_CALL(font_sheet.glyph, FontSheetCfg, .sheet = &s_sheet, .code = 0x69u, .glyph = &glyph));
    TEST_ASSERT_EQUAL_UINT(2u, glyph.pieces);
    EMBED_CALL(font_sheet.release, FontSheetCfg, .sheet_out = &s_sheet);
}

void test_a_component_that_a_rule_puts_last_goes_last_in_the_order(void)
{
    unsigned int line = 0u;
    TEST_ASSERT_EQUAL_UINT(FONT_READ, read_text("font a\nglyph dot\ndot 0 0\nend\nglyph j U+6A\nuse dot 0 0\n"
                                                "line 0 0 0 9\nline 0 9 5 9\nend\nrule last dot\n",
                                                &line));
    TEST_ASSERT_EQUAL_UINT(FONT_READ, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program,
                                                 .pixels = 16u, .pen = 100u, .budget = 1ULL << 20u,
                                                 .owner = g_checks_owner, .sheet_out = &s_sheet));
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
    TEST_ASSERT_EQUAL_UINT(FONT_PIXELS, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program,
                                                   .pixels = 3u, .pen = 100u, .budget = 1ULL << 20u,
                                                   .owner = g_checks_owner, .sheet_out = &s_sheet));
    TEST_ASSERT_EQUAL_UINT(FONT_RANGE, EMBED_CALL(font_bake_table.bake, FontBakeCfg, .program = &s_program,
                                                  .pixels = 16u, .pen = 0u, .budget = 1ULL << 20u,
                                                  .owner = g_checks_owner, .sheet_out = &s_sheet));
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
