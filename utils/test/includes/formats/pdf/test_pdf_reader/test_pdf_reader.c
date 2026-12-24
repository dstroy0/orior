// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_pdf_reader.c: the cases of the reader of PDF pages, named below.
// Each function of the sources gets a case that shows what it does. The sources are the pdf_*.c files of:
// includes/formats/pdf
// The suite writes small files of its own, whose pixels follow from their content. Then it draws pages of the research
// papers, and puts each into build/cli_unit/pdf_pages for a look
#include "includes/formats/pdf/pdf.h"
#include "includes/platform/owners.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the side of the page of the small files, in points and in pixels
#define SIDE 100u

static unsigned char s_file[1u << 24u];
static unsigned long long s_size;
static Color s_pixels[1u << 21u];
static Raster s_raster;
static char s_text[1u << 14u];

void setUp(void)
{
    cli_unity_begun();
    s_size = 0ULL;
    s_raster = (Raster){.pixels = s_pixels, .width = SIDE, .height = SIDE};
}

void tearDown(void)
{
}

// A file of one page of 100 points a side that holds `content`, with `resources` in its resources and `objects` after
// it. The file has no table of its objects, thus the reader finds them by their headers
static void file_made(const char *resources, const char *content, const char *objects)
{
    VerbaLinea line = {s_text, sizeof(s_text), 0ULL};
    mmgr_line_put(&line, "%PDF-1.4\n1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n"
                         "2 0 obj << /Type /Pages /Kids [3 0 R] /Count 1 /MediaBox [0 0 100 100] >> endobj\n"
                         "3 0 obj << /Type /Page /Parent 2 0 R /Contents 4 0 R /Resources << ");
    mmgr_line_put(&line, resources);
    mmgr_line_put(&line, " >> >> endobj\n4 0 obj << /Length ");
    mmgr_line_decimal(&line, cellul.len(&(CatenaFinitaCfg){.src = content, .cap = sizeof(s_text)}), 1u);
    mmgr_line_put(&line, " >> stream\n");
    mmgr_line_put(&line, content);
    mmgr_line_put(&line, "\nendstream endobj\n");
    mmgr_line_put(&line, objects);
    mmgr_line_put(&line, "trailer << /Root 1 0 R >>\n%%EOF\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    s_size = line.at;
    memor.cpy(&(MemoriaCfg){.dst = s_file, .src = s_text, .bytes = s_size});
}

static unsigned int page_drawn(unsigned int page)
{
    return EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = s_file, .size = s_size, .page = page, .raster = &s_raster,
                      .owner = g_checks_owner);
}

// the pixel at `x` and `y` is `color` within `within` in each channel
static void pixel_is(unsigned int x, unsigned int y, unsigned int color, int within)
{
    const Color found = s_pixels[((unsigned long long)y * s_raster.width) + x];
    char place[64];
    VerbaLinea line = {place, sizeof(place), 0ULL};
    mmgr_line_put(&line, "pixel ");
    mmgr_line_decimal(&line, x, 1u);
    mmgr_line_put(&line, ",");
    mmgr_line_decimal(&line, y, 1u);
    (void)mmgr_line_finish(&line);
    TEST_ASSERT_INT_WITHIN_MESSAGE(within, (int)((color >> 16u) & 0xffu), (int)RED_OF(found), place);
    TEST_ASSERT_INT_WITHIN_MESSAGE(within, (int)((color >> 8u) & 0xffu), (int)GREEN_OF(found), place);
    TEST_ASSERT_INT_WITHIN_MESSAGE(within, (int)(color & 0xffu), (int)BLUE_OF(found), place);
}

void test_a_box_fills_its_pixels_and_a_part_of_a_pixel_mixes(void)
{
    file_made("", "1 0 0 rg 10 20 30 40 re f 0 0 1 rg 60.5 60 20 20 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // the page counts up from its foot
    pixel_is(10u, 40u, 0xff0000u, 0);
    pixel_is(39u, 79u, 0xff0000u, 0);
    pixel_is(40u, 79u, 0xffffffu, 0);
    pixel_is(9u, 40u, 0xffffffu, 0);
    pixel_is(39u, 39u, 0xffffffu, 0);
    pixel_is(39u, 80u, 0xffffffu, 0);
    // half of the pixels at the two sides
    pixel_is(60u, 30u, 0x8080ffu, 2);
    pixel_is(61u, 30u, 0x0000ffu, 0);
    pixel_is(80u, 30u, 0x8080ffu, 2);
}

void test_the_two_rules_of_a_fill_differ_where_a_path_goes_round_twice(void)
{
    file_made("", "10 10 80 80 re 30 30 40 40 re f*", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(20u, 50u, 0x000000u, 0);
    pixel_is(50u, 50u, 0xffffffu, 0);
    file_made("", "10 10 80 80 re 30 30 40 40 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(50u, 50u, 0x000000u, 0);
}

void test_a_curve_fills_as_a_circle(void)
{
    file_made("", "50 90 m 72.09 90 90 72.09 90 50 c 90 27.91 72.09 10 50 10 c 27.91 10 10 27.91 10 50 c "
                  "10 72.09 27.91 90 50 90 c f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    float cover = 0.0f;
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        cover += 1.0f - ((float)RED_OF(s_pixels[at]) / 255.0f);
    }
    // a circle of 40 points covers 5026.5 of them
    TEST_ASSERT_FLOAT_WITHIN(8.0f, 5026.5f, cover);
    pixel_is(50u, 50u, 0x000000u, 0);
    pixel_is(18u, 18u, 0xffffffu, 0);
}

void test_a_stroke_covers_its_width_its_joins_its_caps_and_its_dashes(void)
{
    file_made("", "4 w 20 50 m 80 50 l S", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(50u, 47u, 0xffffffu, 0);
    pixel_is(50u, 48u, 0x000000u, 1);
    pixel_is(50u, 51u, 0x000000u, 1);
    pixel_is(50u, 52u, 0xffffffu, 0);
    pixel_is(19u, 50u, 0xffffffu, 0);
    // a square cap goes out by half the width, and a miter fills the corner
    file_made("", "4 w 2 J 20 50 m 80 50 l S 10 w 0 J 20 10 m 20 30 l 40 30 l S", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(18u, 50u, 0x000000u, 1);
    pixel_is(17u, 50u, 0xffffffu, 0);
    pixel_is(15u, 65u, 0x000000u, 1);
    // a bevel cuts the corner
    file_made("", "10 w 2 j 20 10 m 20 30 l 40 30 l S", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(15u, 65u, 0xffffffu, 0);
    pixel_is(19u, 69u, 0x000000u, 1);
    file_made("", "4 w [10 5] 0 d 20 50 m 80 50 l S", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(29u, 50u, 0x000000u, 1);
    pixel_is(32u, 50u, 0xffffffu, 0);
    pixel_is(36u, 50u, 0x000000u, 1);
    pixel_is(47u, 50u, 0xffffffu, 0);
    // two parts that cross count as one shape
    file_made("", "10 w 20 50 m 80 50 l 50 80 m 50 20 l S 1 0 0 RG 1 w 5 5 10 10 re S", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(50u, 50u, 0x000000u, 1);
    pixel_is(10u, 90u, 0xffffffu, 0);
}

void test_a_clip_cuts_and_goes_with_its_state(void)
{
    file_made("", "q 20 20 30 30 re W n 0 0 100 100 re f Q 1 0 0 rg 60 60 10 10 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(25u, 60u, 0x000000u, 0);
    pixel_is(55u, 60u, 0xffffffu, 0);
    pixel_is(65u, 35u, 0xff0000u, 0);
    // a clip that is a triangle, then one more inside it
    file_made("", "q 0 0 m 100 0 l 0 100 l h W n 0 0 100 100 re f q 0 0 50 100 re W n 20 10 m 80 10 l 20 70 l h W n "
                  "1 0 0 rg 0 0 100 100 re f Q Q 0 1 0 rg 80 80 10 10 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(5u, 90u, 0x000000u, 0);
    pixel_is(30u, 80u, 0xff0000u, 0);
    pixel_is(60u, 95u, 0x000000u, 0);
    pixel_is(70u, 85u, 0x000000u, 0);
    pixel_is(70u, 20u, 0xffffffu, 0);
    pixel_is(85u, 15u, 0x00ff00u, 0);
}

void test_the_color_spaces_and_the_functions_give_their_colors(void)
{
    file_made("/ColorSpace << /T [/Separation /Ink /DeviceRGB 5 0 R] /X [/Indexed /DeviceRGB 1 <ff000000ff00>] "
              "/P [/Separation /Two /DeviceRGB 6 0 R] /J [/Separation /Three /DeviceGray 7 0 R] "
              "/L [/Lab << /WhitePoint [0.9505 1 1.089] >>] >>",
              "0 1 0 0 k 0 0 10 10 re f 0.5 g 10 0 10 10 re f /T cs 0.5 scn 20 0 10 10 re f /X cs 1 sc 30 0 10 10 re f "
              "/P cs 0.25 scn 40 0 10 10 re f /J cs 0.75 scn 50 0 10 10 re f /L cs 100 0 0 sc 60 0 10 10 re f "
              "0 0 0 sc 70 0 10 10 re f",
              "5 0 obj << /FunctionType 2 /Domain [0 1] /C0 [1 1 1] /C1 [1 0 0] /N 1 >> endobj\n"
              "6 0 obj << /FunctionType 4 /Domain [0 1] /Range [0 1 0 1 0 1] /Length 45 >> stream\n"
              "{ dup 0.5 lt { 2 mul } { pop 1 } ifelse 0 1 }\nendstream endobj\n"
              "7 0 obj << /FunctionType 3 /Domain [0 1] /Bounds [0.5] /Encode [0 1 0 1] /Functions "
              "[<< /FunctionType 2 /Domain [0 1] /C0 [0] /C1 [0] /N 1 >> "
              "<< /FunctionType 2 /Domain [0 1] /C0 [0] /C1 [1] /N 1 >>] >> endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(5u, 95u, 0xff00ffu, 0);
    pixel_is(15u, 95u, 0x808080u, 0);
    pixel_is(25u, 95u, 0xff8080u, 1);
    pixel_is(35u, 95u, 0x00ff00u, 0);
    pixel_is(45u, 95u, 0x8000ffu, 1);
    pixel_is(55u, 95u, 0x808080u, 1);
    pixel_is(65u, 95u, 0xffffffu, 1);
    pixel_is(75u, 95u, 0x000000u, 1);
}

void test_an_alpha_and_a_blend_mode_mix_with_the_ground(void)
{
    file_made("/ExtGState << /A << /ca 0.5 >> /M << /ca 1 /BM /Multiply >> >>",
              "1 1 0 rg 0 0 100 50 re f /A gs 0 0 1 rg 0 0 50 50 re f /M gs 0 1 1 rg 50 0 50 50 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(25u, 75u, 0x808080u, 1);
    pixel_is(75u, 75u, 0x00ff00u, 0);
}

void test_a_form_and_an_image_draw_in_their_places(void)
{
    file_made("/XObject << /F 5 0 R /I 6 0 R >>",
              "q 1 0 0 1 50 0 cm /F Do Q q 40 0 0 40 0 60 cm /I Do Q 0 0 1 rg "
              "q 20 0 0 20 60 60 cm BI /W 2 /H 2 /IM true /BPC 1 ID \x40\x80 EI Q 0 0 10 10 re f",
              "5 0 obj << /Type /XObject /Subtype /Form /BBox [0 0 20 20] /Matrix [2 0 0 2 0 0] /Length 30 >> stream\n"
              "0 1 0 rg 0 0 100 100 re f     \nendstream endobj\n"
              "6 0 obj << /Type /XObject /Subtype /Image /Width 2 /Height 2 /BitsPerComponent 8 /ColorSpace /DeviceRGB "
              "/Filter /ASCIIHexDecode /Length 25 >> stream\n"
              "ff000000ff000000ffffff00>\nendstream endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // its box cuts the form at twice its size
    pixel_is(52u, 98u, 0x00ff00u, 0);
    pixel_is(89u, 61u, 0x00ff00u, 0);
    pixel_is(91u, 90u, 0xffffffu, 0);
    pixel_is(60u, 58u, 0xffffffu, 0);
    // the image's first row is at its top
    pixel_is(10u, 10u, 0xff0000u, 0);
    pixel_is(30u, 10u, 0x00ff00u, 0);
    pixel_is(10u, 30u, 0x0000ffu, 0);
    pixel_is(30u, 30u, 0xffff00u, 0);
    // the stencil paints where its samples are 0
    pixel_is(65u, 25u, 0x0000ffu, 0);
    pixel_is(75u, 25u, 0xffffffu, 0);
    pixel_is(65u, 35u, 0xffffffu, 0);
    pixel_is(75u, 35u, 0x0000ffu, 0);
    // the content goes on after the image inside it
    pixel_is(5u, 95u, 0x0000ffu, 0);
}

void test_an_image_of_fax_data_draws_its_rows(void)
{
    // The runs of each row of a picture of 60 by 12 pixels, white first. The fax encoder of Windows wrote both forms of it
    static const unsigned char s_runs[12][7] = {{60u},
                                                {5u, 50u, 5u},
                                                {5u, 50u, 5u},
                                                {5u, 3u, 44u, 3u, 5u},
                                                {5u, 3u, 10u, 20u, 14u, 3u, 5u},
                                                {5u, 3u, 9u, 22u, 13u, 3u, 5u},
                                                {5u, 3u, 8u, 24u, 12u, 3u, 5u},
                                                {5u, 3u, 44u, 3u, 5u},
                                                {0u, 60u},
                                                {0u, 1u, 58u, 1u},
                                                {20u, 1u, 1u, 1u, 37u},
                                                {60u}};
    static const char *const s_options[4] = {"/K 0 /Columns 60", "/K -1 /Columns 60",
                                             "/K -1 /Columns 60 /Rows 12 /BlackIs1 true", "/K -1 /Columns 60"};
    static const char s_lengths[] = "0014b001c052c001c052c001c8b6c001c8e1a34b00072a0370ec001ca605c8b000722db0004d40b0004d52"
                                    "da001108742c00296002002002>";
    static const char s_changes[] = "9c052f98b7c9c347d3fa7f1e4d40b252dc48c4474c46002002>";
    for (unsigned int form = 0u; form < 4u; form += 1u)
    {
        const char *const data = (form == 0u) ? s_lengths : s_changes;
        const int turned = form == 2u;
        // the last form is a stencil, whose black pixels take the color of the fill
        const int stencil = form == 3u;
        char objects[1024];
        VerbaLinea line = {objects, sizeof(objects), 0ULL};
        mmgr_line_put(&line, "5 0 obj << /Type /XObject /Subtype /Image /Width 60 /Height 12 /BitsPerComponent 1 ");
        mmgr_line_put(&line, stencil ? "/ImageMask true " : "/ColorSpace /DeviceGray ");
        mmgr_line_put(&line, turned ? "/Decode [1 0] " : "");
        mmgr_line_put(&line, "/Filter [/ASCIIHexDecode /CCITTFaxDecode] /DecodeParms [null << ");
        mmgr_line_put(&line, s_options[form]);
        mmgr_line_put(&line, " >>] /Length ");
        mmgr_line_decimal(&line, cellul.len(&(CatenaFinitaCfg){.src = data, .cap = 512u}), 1u);
        mmgr_line_put(&line, " >> stream\n");
        mmgr_line_put(&line, data);
        mmgr_line_put(&line, "\nendstream endobj\n");
        TEST_ASSERT_TRUE(mmgr_line_finish(&line));
        file_made("/XObject << /I 5 0 R >>", "1 0 0 rg q 60 0 0 12 20 40 cm /I Do Q", objects);
        TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
        const unsigned int dark = stencil ? 0xff0000u : 0x000000u;
        for (unsigned int row = 0u; row < 12u; row += 1u)
        {
            unsigned int x = 20u;
            for (unsigned int run = 0u; run < 7u; run += 1u)
            {
                for (unsigned int one = 0u; one < s_runs[row][run]; one += 1u)
                {
                    pixel_is(x, 48u + row, ((run & 1u) != 0u) ? dark : 0xffffffu, 0);
                    x += 1u;
                }
            }
            TEST_ASSERT_EQUAL_UINT(80u, x);
        }
    }
}

void test_a_glyph_that_is_a_content_takes_the_color_and_the_width_of_the_text(void)
{
    file_made("/Font << /T 5 0 R >>", "1 0 0 rg BT /T 20 Tf 10 10 Td (ab) Tj 0 40 Td [(a) -1000 (a)] TJ ET",
              "5 0 obj << /Type /Font /Subtype /Type3 /FontBBox [0 0 1000 1000] /FontMatrix [0.001 0 0 0.001 0 0] "
              "/FirstChar 97 /LastChar 98 /Widths [1000 1000] /Encoding << /Differences [97 /one /two] >> "
              "/CharProcs << /one 6 0 R /two 7 0 R >> >> endobj\n"
              "6 0 obj << /Length 50 >> stream\n1000 0 0 0 1000 1000 d1 0 1 0 rg 0 0 500 1000 re f\nendstream endobj\n"
              "7 0 obj << /Length 33 >> stream\n1000 0 d0 0 0 1 rg 0 0 500 500 re\nendstream endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    pixel_is(15u, 80u, 0xff0000u, 0);
    pixel_is(25u, 80u, 0xffffffu, 0);
    pixel_is(35u, 85u, 0xffffffu, 0);
    pixel_is(15u, 40u, 0xff0000u, 0);
    pixel_is(35u, 40u, 0xffffffu, 0);
    pixel_is(55u, 40u, 0xff0000u, 0);
}

// The font of Type 1 that the case below draws. An operator of a program stands here as OP, and one after the byte 12 as
// OP_ESCAPED. Any smaller value is a number. A program ends with -OP
#define OP 100000
#define OP_ESCAPED 200000
#define PROGRAM_BYTES 384u

// the byte `plain` under the cipher of Type 1, with the key moved on
static unsigned int ciphered(unsigned int *key, unsigned int plain)
{
    const unsigned int cipher = (plain ^ (*key >> 8u)) & 0xffu;
    *key = (((cipher + *key) * 52845u) + 22719u) & 0xffffu;
    return cipher;
}

// the program `program`, up to its end, put under its cipher after the `at` bytes of `out`
static unsigned int program_put(const int *program, unsigned char *out, unsigned int at)
{
    unsigned char plain[PROGRAM_BYTES] = {0u};
    // four bytes that say nothing come first
    unsigned int count = 4u;
    for (unsigned int one = 0u; program[one] != -OP; one += 1u)
    {
        const int value = program[one];
        if (value >= OP)
        {
            // an operator is one byte, and the byte 12 comes before one of the second kind
            plain[count] = 12u;
            count += (value >= OP_ESCAPED) ? 1u : 0u;
            plain[count] = (unsigned char)(value % OP);
            count += 1u;
        }
        else if ((value >= -107) && (value <= 107))
        {
            // the form of one byte
            plain[count] = (unsigned char)(value + 139);
            count += 1u;
        }
        else
        {
            // the forms of two bytes, a sign and a magnitude over 107
            const unsigned int size = (unsigned int)((value > 0) ? value : -value) - 108u;
            plain[count] = (unsigned char)(((value > 0) ? 247u : 251u) + (size >> 8u));
            plain[count + 1u] = (unsigned char)(size & 0xffu);
            count += 2u;
        }
    }
    unsigned int key = 4330u;
    for (unsigned int byte = 0u; byte < count; byte += 1u)
    {
        out[at + byte] = (unsigned char)ciphered(&key, plain[byte]);
    }
    return count;
}

// `lead`, the count of the program `program`, the word RD and that program put after the `at` bytes of `out`. The
// result is the count of bytes after them
static unsigned int part_put(const char *lead, const int *program, unsigned char *out, unsigned int at)
{
    unsigned char bytes[PROGRAM_BYTES];
    char text[64];
    const unsigned int count = program_put(program, bytes, 0u);
    VerbaLinea line = {text, sizeof(text), 0ULL};
    mmgr_line_put(&line, lead);
    mmgr_line_decimal(&line, count, 1u);
    mmgr_line_put(&line, " RD ");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    // the lead and the program are far inside an unsigned int
    const unsigned int length = (unsigned int)line.at;
    memor.cpy(&(MemoriaCfg){.dst = out + at, .src = text, .bytes = length});
    memor.cpy(&(MemoriaCfg){.dst = out + at + length, .src = bytes, .bytes = count});
    memor.cpy(&(MemoriaCfg){.dst = out + at + length + count, .src = " ND\n", .bytes = 4u});
    return at + length + count + 4u;
}

void test_a_font_of_type_1_draws_its_glyphs_its_flex_and_its_accents(void)
{
    // the subroutines 0 to 3 are those of a flex and of new hints, and 4 is the box of 500 by 500
    static const int s_subrs[5][24] = {
        {3, 0, OP_ESCAPED + 16, OP_ESCAPED + 17, OP_ESCAPED + 17, OP_ESCAPED + 33, OP + 11, -OP},
        {0, 1, OP_ESCAPED + 16, OP + 11, -OP},
        {0, 2, OP_ESCAPED + 16, OP + 11, -OP},
        {OP + 11, -OP},
        {500, OP + 6, 500, OP + 7, -500, OP + 6, OP + 9, OP + 11, -OP},
    };
    // the letter a: its left side is at 100, and its box starts there. It asks for new hints on its way
    static const int s_letter[] = {100, 600, OP + 13, 0, OP + 22, 3, 1, 3, OP_ESCAPED + 16, OP_ESCAPED + 17, OP + 10,
                                   4, OP + 10, OP + 14, -OP};
    // the accent: a box of 200 by 200 whose left side is at 50
    static const int s_accent[] = {50, 300, OP + 13, 0, OP + 4, 200, OP + 6, 200, OP + 7, -200, OP + 6, OP + 9,
                                   OP + 14, -OP};
    // the letter with the accent over it, whose left side goes to 300 across and 700 up
    static const int s_accented[] = {100, 600, OP + 13, 50, 200, 700, 97, 193, OP_ESCAPED + 6, -OP};
    // a box of 800 by 400 whose top is a flex that goes up to 500 in its middle
    static const int s_flexed[] = {0, 1000, OP + 13, 0, OP + 22, 400, OP + 7, 1, OP + 10,
                                   400, 0, OP + 21, 2, OP + 10, -200, 0, OP + 21, 2, OP + 10,
                                   0, 100, OP + 21, 2, OP + 10, 200, 0, OP + 21, 2, OP + 10,
                                   200, 0, OP + 21, 2, OP + 10, 0, -100, OP + 21, 2, OP + 10,
                                   200, 0, OP + 21, 2, OP + 10, 50, 800, 400, 0, OP + 10,
                                   -400, OP + 7, OP + 9, OP + 14, -OP};
    static unsigned char s_private[4096];
    static char s_objects[1u << 13u];
    static const char s_lead[] = "xxxxdup /Private 9 dict dup begin /RD {string currentfile exch readstring pop} def\n"
                                 "/lenIV 4 def /Subrs 5 array\n";
    static const char *const s_numbers[5] = {"dup 0 ", "dup 1 ", "dup 2 ", "dup 3 ", "dup 4 "};
    unsigned int size = sizeof(s_lead) - 1u;
    memor.cpy(&(MemoriaCfg){.dst = s_private, .src = s_lead, .bytes = size});
    for (unsigned int subr = 0u; subr < 5u; subr += 1u)
    {
        size = part_put(s_numbers[subr], s_subrs[subr], s_private, size);
    }
    size = part_put("ND 2 index /CharStrings 4 dict dup begin\n/a ", s_letter, s_private, size);
    size = part_put("/grave ", s_accent, s_private, size);
    size = part_put("/agrave ", s_accented, s_private, size);
    size = part_put("/bump ", s_flexed, s_private, size);
    memor.cpy(&(MemoriaCfg){.dst = s_private + size, .src = "end end\n", .bytes = 8u});
    size += 8u;
    // the clear part gives the codes b and c, and the private part goes under its cipher as hex digits
    static const char s_clear[] = "%!PS-AdobeFont-1.0: Boxes\n/FontMatrix [0.001 0 0 0.001 0 0] readonly def\n"
                                  "/Encoding 256 array 0 1 255 {1 index exch /.notdef put} for\ndup 97 /a put\n"
                                  "dup 98 /agrave put\ndup 99 /bump put\nreadonly def\ncurrentfile eexec\n";
    VerbaLinea line = {s_objects, sizeof(s_objects), 0ULL};
    mmgr_line_put(&line, "5 0 obj << /Type /Font /Subtype /Type1 /FirstChar 97 /LastChar 99 /Widths [600 600 1000] "
                         "/FontDescriptor 6 0 R >> endobj\n6 0 obj << /Type /FontDescriptor /Flags 4 /FontFile 7 0 R >> "
                         "endobj\n7 0 obj << /Length ");
    mmgr_line_decimal(&line, (sizeof(s_clear) - 1u) + (2u * size), 1u);
    mmgr_line_put(&line, " >> stream\n");
    mmgr_line_put(&line, s_clear);
    unsigned int key = 55665u;
    for (unsigned int byte = 0u; byte < size; byte += 1u)
    {
        static const char s_digits[] = "0123456789abcdef";
        const unsigned int cipher = ciphered(&key, s_private[byte]);
        mmgr_line_ch(&line, s_digits[cipher >> 4u]);
        mmgr_line_ch(&line, s_digits[cipher & 0xfu]);
    }
    mmgr_line_put(&line, "\nendstream endobj\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file_made("/Font << /T 5 0 R >>", "1 0 0 rg BT /T 50 Tf 0 10 Td (ab) Tj ET 0 0 1 rg BT /T 100 Tf 10 50 Td (c) Tj ET",
              s_objects);
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // the letter a goes from 5 to 30 across, and from 10 to 35 up
    pixel_is(3u, 80u, 0xffffffu, 0);
    pixel_is(6u, 80u, 0xff0000u, 0);
    pixel_is(28u, 66u, 0xff0000u, 0);
    pixel_is(32u, 80u, 0xffffffu, 0);
    // its second place starts at 30, thus its box starts at 35
    pixel_is(36u, 80u, 0xff0000u, 0);
    pixel_is(58u, 80u, 0xff0000u, 0);
    pixel_is(62u, 80u, 0xffffffu, 0);
    // the accent starts at 45 across and at 45 up, with 10 on a side
    pixel_is(43u, 53u, 0xffffffu, 0);
    pixel_is(46u, 53u, 0xff0000u, 0);
    pixel_is(58u, 53u, 0xffffffu, 0);
    // the top of the box is 90 up at its sides, and 100 up in its middle
    pixel_is(12u, 5u, 0xffffffu, 0);
    pixel_is(12u, 12u, 0x0000ffu, 0);
    pixel_is(50u, 3u, 0x0000ffu, 0);
}

void test_a_shading_goes_along_its_axis_between_its_circles_and_by_its_place(void)
{
    static const char s_ramp[] = "/Function << /FunctionType 2 /Domain [0 1] /C0 [1 0 0] /C1 [0 0 1] /N 1 >> ";
    char resources[2048];
    VerbaLinea line = {resources, sizeof(resources), 0ULL};
    // the shading A goes from 20 to 80 across and past its last end alone, and B is two circles on one middle
    mmgr_line_put(&line, "/Shading << /A << /ShadingType 2 /ColorSpace /DeviceRGB /Coords [20 0 80 0] "
                         "/Extend [false true] ");
    mmgr_line_put(&line, s_ramp);
    mmgr_line_put(&line, ">> /B << /ShadingType 3 /ColorSpace /DeviceRGB /Coords [25 75 5 25 75 20] ");
    mmgr_line_put(&line, s_ramp);
    mmgr_line_put(&line, ">> /C << /ShadingType 1 /ColorSpace /DeviceRGB /Matrix [40 0 0 40 55 55] /Function 5 0 R >> >> "
                         "/Pattern << /P << /PatternType 2 /Matrix [1 0 0 1 10 0] /Shading << /ShadingType 2 "
                         "/ColorSpace /DeviceRGB /Background [0 1 0] /Coords [0 0 50 0] ");
    mmgr_line_put(&line, s_ramp);
    mmgr_line_put(&line, ">> >> >>");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    file_made(resources,
              "q 0 0 100 20 re W n /A sh Q /B sh /C sh q 1 0 0 1 0 1 cm /Pattern cs /P scn 5 30 80 10 re f Q",
              "5 0 obj << /FunctionType 4 /Domain [0 1 0 1] /Range [0 1 0 1 0 1] /Length 13 >> stream\n"
              "{ 0 exch }   \nendstream endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // nothing before the axis, its colors along it, and the last color past it
    pixel_is(10u, 90u, 0xffffffu, 0);
    pixel_is(20u, 90u, 0xfd0002u, 2);
    pixel_is(50u, 90u, 0x7d0082u, 2);
    pixel_is(95u, 90u, 0x0000ffu, 0);
    // a ring from 5 to 20 around 25 and 75, and nothing in its middle or past it
    pixel_is(25u, 25u, 0xffffffu, 0);
    pixel_is(37u, 25u, 0x7f0080u, 6);
    pixel_is(48u, 25u, 0xffffffu, 0);
    // the place gives its first input as red and its second as blue
    pixel_is(65u, 15u, 0x4300bcu, 6);
    pixel_is(85u, 35u, 0xc3003cu, 6);
    pixel_is(53u, 25u, 0xffffffu, 0);
    // the matrix of a pattern goes over that of the page, and its ground shows past both ends
    pixel_is(7u, 65u, 0x00ff00u, 0);
    pixel_is(35u, 65u, 0x7d0082u, 2);
    pixel_is(70u, 65u, 0x00ff00u, 0);
    pixel_is(90u, 65u, 0xffffffu, 0);
}

void test_a_mesh_shades_its_triangles_its_lattice_and_its_patches(void)
{
    // the number of a coordinate is its place in points, and each stream is in hex digits
    file_made("/Shading << /T 5 0 R /L 6 0 R /P 7 0 R >>", "/T sh /L sh /P sh",
              "5 0 obj << /ShadingType 4 /ColorSpace /DeviceRGB /BitsPerCoordinate 8 /BitsPerComponent 8 /BitsPerFlag 8 "
              "/Decode [0 255 0 255 0 1 0 1 0 1] /Filter /ASCIIHexDecode /Length 52 >> stream\n"
              "000A0AFF0000 00320AFF0000 000A32FF0000 0132320000FF>\nendstream endobj\n"
              "6 0 obj << /ShadingType 5 /ColorSpace /DeviceRGB /BitsPerCoordinate 8 /BitsPerComponent 8 "
              "/VerticesPerRow 2 /Decode [0 255 0 255 0 1] /Function << /FunctionType 2 /Domain [0 1] /C0 [1 0 0] "
              "/C1 [0 0 1] /N 1 >> /Filter /ASCIIHexDecode /Length 28 >> stream\n"
              "0A3C00 323CFF 0A5A00 325AFF>\nendstream endobj\n"
              "7 0 obj << /ShadingType 6 /ColorSpace /DeviceRGB /BitsPerCoordinate 8 /BitsPerComponent 8 /BitsPerFlag 8 "
              "/Decode [0 255 0 255 0 1 0 1 0 1] /Filter /ASCIIHexDecode /Length 75 >> stream\n"
              "003C0A3C143C1E3C28462850285A285A1E5A145A0A500A460AFF000000FF000000FFFFFFFF>\nendstream endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // the second triangle goes on from the last edge of the first one, to its blue corner
    pixel_is(15u, 84u, 0xff0000u, 1);
    pixel_is(45u, 55u, 0x4000bfu, 4);
    pixel_is(55u, 70u, 0xffffffu, 0);
    // no pixel is empty on the edge between the two
    pixel_is(30u, 70u, 0xf90006u, 8);
    // the lattice takes its colors through its function
    pixel_is(30u, 25u, 0x7c0083u, 3);
    pixel_is(30u, 5u, 0xffffffu, 0);
    // the patch mixes the colors of its four corners
    pixel_is(61u, 88u, 0xf2180du, 4);
    pixel_is(75u, 75u, 0x848084u, 6);
    pixel_is(58u, 75u, 0xffffffu, 0);
}

void test_the_tiles_of_a_pattern_fill_and_stroke_a_path(void)
{
    file_made("/ColorSpace << /U [/Pattern /DeviceRGB] >> /Pattern << /T 5 0 R /S 6 0 R >>",
              "/Pattern cs /T scn 10 10 40 40 re f /U cs 0 0 1 /S scn 60 10 30 40 re f "
              "/U CS 1 0 1 /S SCN 10 w 10 80 m 90 80 l S",
              "5 0 obj << /PatternType 1 /PaintType 1 /TilingType 1 /BBox [0 0 5 5] /XStep 10 /YStep 10 /Resources << >> "
              "/Length 26 >> stream\n1 0 0 rg 0 0 100 100 re f \nendstream endobj\n"
              "6 0 obj << /PatternType 1 /PaintType 2 /TilingType 1 /BBox [0 0 10 10] /XStep 10 /YStep 10 "
              "/Resources << >> /Length 26 >> stream\n0 1 0 rg 5 0 5 10 re f    \nendstream endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    // each tile of 10 paints its lower left quarter, as its box cuts the rest
    pixel_is(12u, 87u, 0xff0000u, 0);
    pixel_is(17u, 87u, 0xffffffu, 0);
    pixel_is(12u, 82u, 0xffffffu, 0);
    pixel_is(42u, 57u, 0xff0000u, 0);
    pixel_is(52u, 87u, 0xffffffu, 0);
    pixel_is(7u, 87u, 0xffffffu, 0);
    // a pattern with no colors of its own takes that of the fill, and that of the stroke
    pixel_is(62u, 70u, 0xffffffu, 0);
    pixel_is(67u, 70u, 0x0000ffu, 0);
    pixel_is(87u, 55u, 0x0000ffu, 0);
    pixel_is(17u, 22u, 0xff00ffu, 0);
    pixel_is(12u, 22u, 0xffffffu, 0);
    pixel_is(17u, 30u, 0xffffffu, 0);
}

// the styles that the pages of the case below asked for, and the face that each took
static unsigned int s_styles[8];
static unsigned int s_asked;
static unsigned char s_face[1u << 22u];
static unsigned long long s_face_size;

static const unsigned char *face_given(unsigned int style, unsigned long long *size)
{
    s_styles[s_asked & 7u] = style;
    s_asked += 1u;
    *size = s_face_size;
    return s_face;
}

// how many pixels from the column `left` to before `right` are not white
static unsigned int inked(unsigned int left, unsigned int right)
{
    unsigned int count = 0u;
    for (unsigned int y = 0u; y < SIDE; y += 1u)
    {
        for (unsigned int x = left; x < right; x += 1u)
        {
            count += ((s_pixels[((unsigned long long)y * SIDE) + x] & 0xffffffu) != 0xffffffu) ? 1u : 0u;
        }
    }
    return count;
}

void test_a_font_that_the_file_does_not_hold_draws_with_a_face_of_the_caller(void)
{
    // the suite runs in build/cli_unit, two folders under the tree's top
    TEST_ASSERT_TRUE(platform_file_read("../../ui/fonts/orior_math.ttf", s_face, sizeof(s_face), &s_face_size));
    file_made("/Font << /H 5 0 R /S 6 0 R /N 7 0 R >>",
              "BT /H 40 Tf 5 30 Td (A) Tj ET BT /S 40 Tf 40 30 Td (a) Tj ET BT /N 40 Tf 75 30 Td (M) Tj ET",
              "5 0 obj << /Type /Font /Subtype /Type1 /BaseFont /Times-BoldItalic >> endobj\n"
              "6 0 obj << /Type /Font /Subtype /Type1 /BaseFont /Symbol >> endobj\n"
              "7 0 obj << /Type /Font /Subtype /TrueType /BaseFont /Other /Encoding /WinAnsiEncoding /FirstChar 77 "
              "/LastChar 77 /Widths [250] /FontDescriptor << /Type /FontDescriptor /Flags 33 >> >> endobj\n");
    // with no face to take, the text does not draw
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    TEST_ASSERT_EQUAL_UINT(0u, inked(0u, SIDE));
    s_asked = 0u;
    TEST_ASSERT_EQUAL_UINT(PDF_READ,
                           EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                                      .face = face_given, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(3u, s_asked);
    TEST_ASSERT_EQUAL_UINT(PDF_FACE_BOLD | PDF_FACE_ITALIC | PDF_FACE_SERIF, s_styles[0]);
    TEST_ASSERT_EQUAL_UINT(PDF_FACE_MATH, s_styles[1]);
    TEST_ASSERT_EQUAL_UINT(PDF_FACE_FIXED, s_styles[2]);
    TEST_ASSERT_TRUE(inked(5u, 40u) > 100u);
    TEST_ASSERT_TRUE(inked(40u, 70u) > 60u);
    // the width of 250 thousandths holds the letter in 10 pixels from 75
    TEST_ASSERT_TRUE(inked(75u, 85u) > 60u);
    TEST_ASSERT_EQUAL_UINT(0u, inked(86u, SIDE));
}

void test_the_disc_of_the_dingbats_has_its_own_size_in_any_face(void)
{
    file_made("/Font << /F 5 0 R >>", "BT /F 40 Tf 30 30 Td (l) Tj ET",
              "5 0 obj << /Type /Font /Subtype /Type1 /BaseFont /ZapfDingbats >> endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ,
                           EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                                      .face = face_given, .owner = g_checks_owner));
    // the middle is 45.8 from the left and 56.1 from the top, and the radius 14.4
    pixel_is(33u, 56u, 0x000000u, 0);
    pixel_is(58u, 56u, 0x000000u, 0);
    pixel_is(46u, 43u, 0x000000u, 0);
    pixel_is(46u, 68u, 0x000000u, 0);
    pixel_is(36u, 47u, 0x000000u, 0);
    pixel_is(29u, 56u, 0xffffffu, 0);
    pixel_is(62u, 56u, 0xffffffu, 0);
    pixel_is(46u, 39u, 0xffffffu, 0);
    pixel_is(46u, 72u, 0xffffffu, 0);
    pixel_is(33u, 44u, 0xffffffu, 0);
}

void test_the_head_gives_the_pages_and_a_file_that_is_no_pdf_refuses(void)
{
    PdfHead head = {0};
    file_made("", "0 0 1 1 re f", "");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = s_file, .size = s_size,
                                                .head = &head, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(1u, head.pages);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, head.width);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 100.0f, head.height);
    TEST_ASSERT_EQUAL_UINT(PDF_NO_PAGE, page_drawn(1u));
    memor.cpy(&(MemoriaCfg){.dst = s_file, .src = "no file of pages", .bytes = 16u});
    s_size = 16ULL;
    TEST_ASSERT_EQUAL_UINT(PDF_UNREAD, page_drawn(0u));
}

// The objects of a form begin in the text of the case, each noted by its place
static unsigned long long s_begun[16];
static unsigned int s_begun_count;
static VerbaLinea s_form;
static char s_form_text[1u << 14u];
static void object_begun(void *context, unsigned int number)
{
    VerbaLinea *const line = context;
    TEST_ASSERT_TRUE(s_begun_count < 16u);
    s_begun[s_begun_count] = number;
    s_begun_count += 1u;
    mmgr_line_decimal(line, number, 1u);
    mmgr_line_put(line, " 0 obj\n");
}

void test_a_page_copied_as_a_form_draws_the_same_in_another_pdf(void)
{
    static Color s_known[SIDE * SIDE];
    unsigned int objects = 99u;
    file_made("/XObject << /F 5 0 R >> /ExtGState << /A 7 0 R >>", "0 1 0 rg 0 0 50 50 re f /A gs /F Do",
              "5 0 obj << /Type /XObject /Subtype /Form /BBox [0 0 100 100] /Resources << /ColorSpace << /T 6 0 R >> >> "
              "/Length 33 >> stream\n/T cs 1 scn 20 20 60 60 re f     \nendstream endobj\n"
              "6 0 obj [/Separation /Ink /DeviceRGB << /FunctionType 2 /Domain [0 1] /C0 [1 1 1] /C1 [1 0 0] /N 1 >>] "
              "endobj\n7 0 obj << /ca 0.5 >> endobj\n");
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    memor.cpy(&(MemoriaCfg){.dst = s_known, .src = s_pixels, .bytes = sizeof(s_known)});
    TEST_ASSERT_EQUAL_UINT(PDF_READ, EMBED_CALL(formats_pdf.form, PdfCfg, .bytes = s_file, .size = s_size,
                                                .number = 5u, .first = 6u, .objects = &objects,
                                                .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(3u, objects);
    s_begun_count = 0u;
    s_form = (VerbaLinea){s_form_text, sizeof(s_form_text), 0ULL};
    TEST_ASSERT_EQUAL_UINT(PDF_READ, EMBED_CALL(formats_pdf.form, PdfCfg, .bytes = s_file, .size = s_size,
                                                .number = 5u, .first = 6u, .objects = &objects, .out = &s_form,
                                                .begun = object_begun, .context = &s_form, .owner = g_checks_owner));
    TEST_ASSERT_EQUAL_UINT(4u, s_begun_count);
    TEST_ASSERT_EQUAL_UINT64(5ULL, s_begun[0]);
    TEST_ASSERT_EQUAL_UINT64(8ULL, s_begun[3]);
    TEST_ASSERT_TRUE(mmgr_line_finish(&s_form));
    // the form fills the unit square, thus the matrix of the page's side draws it over the page
    file_made("/XObject << /I 5 0 R >>", "q 100 0 0 100 0 0 cm /I Do Q", s_form_text);
    memor.set(&(MemoriaCfg){.dst = s_pixels, .val = 0, .bytes = sizeof(s_known)});
    TEST_ASSERT_EQUAL_UINT(PDF_READ, page_drawn(0u));
    for (unsigned int at = 0u; at < (SIDE * SIDE); at += 1u)
    {
        TEST_ASSERT_INT_WITHIN(1, (int)RED_OF(s_known[at]), (int)RED_OF(s_pixels[at]));
        TEST_ASSERT_INT_WITHIN(1, (int)GREEN_OF(s_known[at]), (int)GREEN_OF(s_pixels[at]));
    }
    pixel_is(70u, 40u, 0xff8080u, 1);
}

// One page of a file of the tree: its path, its page from 0, and the name of its picture
typedef struct
{
    const char *path;
    unsigned int page;
    const char *name;
} Known;

// the picture of the raster written as a portable pixel map
static void picture_put(const char *name)
{
    char path[256];
    char head[64];
    VerbaLinea line = {path, sizeof(path), 0ULL};
    mmgr_line_put(&line, "pdf_pages/");
    mmgr_line_put(&line, name);
    mmgr_line_put(&line, ".ppm");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line));
    VerbaLinea first = {head, sizeof(head), 0ULL};
    mmgr_line_put(&first, "P6 ");
    mmgr_line_decimal(&first, s_raster.width, 1u);
    mmgr_line_put(&first, " ");
    mmgr_line_decimal(&first, s_raster.height, 1u);
    mmgr_line_put(&first, " 255\n");
    TEST_ASSERT_TRUE(mmgr_line_finish(&first));
    unsigned long long size = first.at;
    memor.cpy(&(MemoriaCfg){.dst = s_file, .src = head, .bytes = size});
    const unsigned long long pixels = (unsigned long long)s_raster.width * s_raster.height;
    for (unsigned long long at = 0ULL; at < pixels; at += 1ULL)
    {
        // a channel is a byte
        s_file[size] = (unsigned char)RED_OF(s_pixels[at]);
        s_file[size + 1ULL] = (unsigned char)GREEN_OF(s_pixels[at]);
        s_file[size + 2ULL] = (unsigned char)BLUE_OF(s_pixels[at]);
        size += 3ULL;
    }
    (void)platform_folder_made("pdf_pages");
    TEST_ASSERT_TRUE(platform_file_written(path, s_file, size));
}

void test_pages_of_the_research_papers_draw(void)
{
    static const Known s_known[] = {
        {"../../theory/theory/Salishan/chapters/corpus-derivation.pdf", 0u, "corpus"},
        {"../../theory/theory/crystallography/crystallography.pdf", 0u, "crystal_0"},
        {"../../theory/theory/crystallography/crystallography.pdf", 8u, "crystal_8"},
        {"../../theory/theory/boundary/boundary.pdf", 11u, "boundary_11"},
        {"../../theory/theory/Salishan/Salishan.pdf", 20u, "salishan_20"},
        {"../../theory/theory/quantum/quantum.pdf", 9u, "quantum_9"},
    };
    for (unsigned int at = 0u; at < (sizeof(s_known) / sizeof(s_known[0])); at += 1u)
    {
        const Known *const known = &s_known[at];
        PdfHead head = {0};
        TEST_ASSERT_TRUE_MESSAGE(platform_file_read(known->path, s_file, sizeof(s_file), &s_size), known->path);
        TEST_ASSERT_EQUAL_UINT_MESSAGE(PDF_READ,
                                       EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = s_file, .size = s_size,
                                                  .page = known->page, .head = &head, .owner = g_checks_owner),
                                       known->path);
        // the sizes of the pages are small whole numbers
        s_raster.width = (unsigned int)((head.width * 1.5f) + 0.5f);
        s_raster.height = (unsigned int)((head.height * 1.5f) + 0.5f);
        TEST_ASSERT_TRUE(((unsigned long long)s_raster.width * s_raster.height) <= (1ULL << 21u));
        TEST_ASSERT_EQUAL_UINT_MESSAGE(PDF_READ, page_drawn(known->page), known->path);
        unsigned long long dark = 0ULL;
        for (unsigned long long pixel = 0ULL; pixel < ((unsigned long long)s_raster.width * s_raster.height);
             pixel += 1ULL)
        {
            dark += (GREEN_OF(s_pixels[pixel]) < 128u) ? 1ULL : 0ULL;
        }
        picture_put(known->name);
        TEST_ASSERT_TRUE_MESSAGE(dark > 1000ULL, known->path);
    }
}
