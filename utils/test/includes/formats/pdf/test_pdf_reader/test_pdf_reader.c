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
