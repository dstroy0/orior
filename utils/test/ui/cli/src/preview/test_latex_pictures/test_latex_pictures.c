// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex_pictures.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/latex_pictures.c
//
// The picture is a PNG of a research paper of the tree. The cases show its size and its opaque pixels, the size that a
// place gives it, and when the table lets it go
#include "ui/cli/src/preview/latex_pictures.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the suite runs in build/cli_unit, two folders under the tree's top
#define PICTURE_PATH "../../theory/theory/cryptography/twiddle_constants/twiddle_group_in_field.png"

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_a_picture_reads_at_the_size_of_its_file_with_no_clear_pixel(void)
{
    Raster picture = {0};
    TEST_ASSERT_EQUAL_INT(1, latex_picture_read(PICTURE_PATH, &picture));
    TEST_ASSERT_TRUE((picture.width > 0u) && (picture.height > 0u));
    unsigned int clear = 0u;
    for (unsigned int at = 0u; at < picture.width * picture.height; at += 1u)
    {
        clear += (ALPHA_OF(picture.pixels[at]) != 0xffu) ? 1u : 0u;
    }
    TEST_ASSERT_EQUAL_UINT(0u, clear);
    latex_picture_released(&picture);
    TEST_ASSERT_NULL(picture.pixels);
}

void test_a_jpeg_reads_as_a_picture_and_fits_its_place(void)
{
    static const char s_photograph[] = "../../theory/figures/theory/boundary/state-deformation/round-01.jpg";
    JpegHead head = {0};
    TEST_ASSERT_EQUAL_INT(1, latex_picture_jpeg(s_photograph, &head));
    TEST_ASSERT_EQUAL_INT(0, latex_picture_jpeg(PICTURE_PATH, &head));
    Raster picture = {0};
    TEST_ASSERT_EQUAL_INT(1, latex_picture_read(s_photograph, &picture));
    TEST_ASSERT_EQUAL_UINT(438u, picture.width);
    TEST_ASSERT_EQUAL_UINT(316u, picture.height);
    latex_picture_released(&picture);
    const Raster *const small = latex_picture_shown(s_photograph, 0u, 219u, 158u);
    TEST_ASSERT_NOT_NULL(small);
    TEST_ASSERT_EQUAL_UINT(219u, small->width);
    TEST_ASSERT_EQUAL_UINT(158u, small->height);
}

void test_a_page_of_a_pdf_draws_at_the_size_of_its_place(void)
{
    static const char s_paper[] = "../../theory/theory/quantum/quantum.pdf";
    PdfHead head = {0};
    TEST_ASSERT_EQUAL_INT(1, latex_picture_page(s_paper, 9u, &head));
    TEST_ASSERT_EQUAL_UINT(20u, head.pages);
    TEST_ASSERT_EQUAL_INT(0, latex_picture_page(s_paper, 20u, &head));
    TEST_ASSERT_EQUAL_INT(0, latex_picture_page(PICTURE_PATH, 0u, &head));
    const Raster *const sheet = latex_picture_shown(s_paper, 9u, 300u, 424u);
    TEST_ASSERT_NOT_NULL(sheet);
    TEST_ASSERT_EQUAL_UINT(300u, sheet->width);
    TEST_ASSERT_EQUAL_UINT(424u, sheet->height);
    const Color *const pixels = sheet->pixels;
    // each page of a file has a row of its own
    const unsigned int kept = latex_pictures_kept();
    TEST_ASSERT_TRUE(latex_picture_shown(s_paper, 10u, 300u, 424u)->pixels != pixels);
    TEST_ASSERT_EQUAL_UINT(kept + 1u, latex_pictures_kept());
    TEST_ASSERT_EQUAL_PTR(pixels, latex_picture_shown(s_paper, 9u, 300u, 424u)->pixels);
}

void test_a_file_that_is_no_png_gives_no_picture(void)
{
    Raster picture = {0};
    TEST_ASSERT_EQUAL_INT(0, latex_picture_read("../../README.md", &picture));
    TEST_ASSERT_NULL(picture.pixels);
    TEST_ASSERT_NULL(latex_picture_shown("no_such_picture.png", 0u, 20u, 20u));
}

void test_a_shown_picture_fits_its_place_and_goes_when_no_draw_takes_it(void)
{
    const Raster *const small = latex_picture_shown(PICTURE_PATH, 0u, 40u, 40u);
    TEST_ASSERT_NOT_NULL(small);
    TEST_ASSERT_TRUE((small->width <= 40u) && (small->height <= 40u));
    TEST_ASSERT_TRUE((small->width == 40u) || (small->height == 40u));
    const Color *const pixels = small->pixels;
    // the same place takes the same pixels, and another place reads the file again
    TEST_ASSERT_EQUAL_PTR(pixels, latex_picture_shown(PICTURE_PATH, 0u, 40u, 40u)->pixels);
    TEST_ASSERT_TRUE(latex_picture_shown(PICTURE_PATH, 0u, 60u, 60u)->width > 40u);
    // the first layout keeps what a draw took, and the next lets go of what no draw took since
    latex_pictures_followed();
    TEST_ASSERT_NOT_EQUAL_UINT(0u, latex_pictures_kept());
    latex_pictures_followed();
    TEST_ASSERT_EQUAL_UINT(0u, latex_pictures_kept());
}
