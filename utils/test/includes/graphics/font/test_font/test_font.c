// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_font.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// includes/graphics/font/font.c
//
// Its cases come from the first suite test_font.
//
// test_font.c: the rasterizer covers a square fully inside and by half on its edge, and a system monospace font draws
// its glyphs
#include "includes/develop/coverage/coverage.h"
#include "includes/graphics/font/font.h"
#include "includes/graphics/font/font_families.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

static FontContours s_contours;

static char s_paths[4][PATH_MAX_LEN];

static unsigned char s_bytes[FONT_BYTES];

static unsigned int s_ranges[FONT_RANGES][3];

static Font s_font;

// the system's monospace font read into s_font, the test ignored where the system has none
static void system_font_read(void)
{
    EMBED_CALL(font_families.monospace, FontFamiliesCfg, .paths = s_paths);
    if (s_paths[0][0] == '\0')
    {
        TEST_IGNORE_MESSAGE("the system has no monospace font");
    }
    const unsigned long long size = qry_member_file_read(s_paths[0], s_bytes, EMBED_SIZEOF(s_bytes));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = size,
                                .ranges = s_ranges));
}

// the outline of `glyph` at 32 pixels into the contours
static void outlined(unsigned int glyph)
{
    const float scale = 32.0f / s_font.units;
    const float matrix[6] = {scale, 0.0f, 0.0f, scale, 0.0f, 0.0f};
    s_contours.points = 0u;
    s_contours.contours = 0u;
    s_contours.matrices = 0u;
    EMBED_CALL(font_glyph_matrix.outline, FontGlyphMatrixCfg, .font = &s_font, .glyph = glyph, .matrix = matrix,
               .depth = 0u, .out = &s_contours);
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_system_font_has_a_glyph_for_h(void)
{
    system_font_read();
    TEST_ASSERT_GREATER_THAN_UINT(0u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H'));
}

void test_the_system_font_is_monospace(void)
{
    system_font_read();
    TEST_ASSERT_EQUAL_FLOAT(
        EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = &s_font,
                   .glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'H')),
        EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = &s_font,
                   .glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 'i')));
}

void test_a_character_the_font_lacks_has_no_glyph(void)
{
    system_font_read();
    TEST_ASSERT_EQUAL_UINT(0u, EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 0x10FFFFu));
}

void test_an_accented_character_has_an_outline(void)
{
    system_font_read();
    outlined(EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = 0xE9u));
    TEST_ASSERT_GREATER_THAN_UINT(0u, s_contours.contours);
}

// the math font of the preview, read by the same reader, has its letters, its alphabets and its symbols
void test_the_math_font_reads_with_each_alphabet_and_symbol_drawn(void)
{
    char tree[PATH_MAX_LEN];
    char path[PATH_MAX_LEN];
    char why[256];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    TEST_ASSERT_TRUE(EMBED_CALL(tree_internal.tree_find, TreeCtx, .tree = tree));
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = tree, .err_msg = &err_msg,
               .relative = "ui/fonts/orior_math.ttf", .joined = path);
    const unsigned long long size = qry_member_file_read(path, s_bytes, EMBED_SIZEOF(s_bytes));
    TEST_ASSERT_NOT_EQUAL(QRY_MEMBER_UNREAD, size);
    TEST_ASSERT_TRUE(EMBED_CALL(font_data.read, FontDataCfg, .font_out = &s_font, .data = s_bytes, .size = size,
                                .ranges = s_ranges));
    TEST_ASSERT_EQUAL_FLOAT(1000.0f, s_font.units);
    static const unsigned int characters[6] = {0x41u, 0x1D434u, 0x210Eu, 0x3B1u, 0x2207u, 0x222Bu};
    for (unsigned int at = 0u; at < 6u; at++)
    {
        const unsigned int glyph =
            EMBED_CALL(font_character.glyph, FontCfg, .font = &s_font, .character = characters[at]);
        TEST_ASSERT_GREATER_THAN_UINT(0u, glyph);
        outlined(glyph);
        TEST_ASSERT_GREATER_THAN_UINT(0u, s_contours.contours);
    }
}
