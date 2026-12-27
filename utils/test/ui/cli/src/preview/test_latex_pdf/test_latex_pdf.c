// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_latex_pdf.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/preview/latex_pdf.c
//
// A LaTeX text goes out as a PDF with a page for each page of its layout. Its faces go in as embedded TrueType subsets,
// and a ToUnicode CMap maps them back to the text. Its links go in as link annotations. The PDF closes with its
// cross-reference table and its end
#include "includes/formats/pdf/pdf.h"
#include "includes/graphics/font/font_families.h"
#include "ui/cli/src/editor/archive.h"
#include "ui/cli/src/preview/latex_pdf.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the folder of the suite, and the bytes of the last PDF read back
static char s_folder[PATH_MAX_LEN];
static char s_pdf[1u << 23u];
static unsigned long long s_pdf_bytes;

void setUp(void)
{
    cli_unity_begun();
    cli_unity_folder("latex_pdf", s_folder);
}

void tearDown(void)
{
}

// `text` written as a PDF named `name` in the suite's folder, its pages counted, and its bytes read back
static unsigned int pdf_read(const char *text, unsigned long long length, const char *name)
{
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int pages = 0u;
    const int written = EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = text, .length = length, .path = path,
                                   .title = name, .plugin = "tex", .pages_out = &pages, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    s_pdf_bytes = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, s_pdf, EMBED_SIZEOF(s_pdf) - 1u, &s_pdf_bytes));
    s_pdf[s_pdf_bytes] = '\0';
    return pages;
}

// The place of `needle` in the `size` bytes `bytes`, or EMBED_NULL. The bytes of a stream can be zero, and no zero ends
// the search
static const char *bytes_found(const char *bytes, unsigned long long size, const char *needle)
{
    const embed_word length = cellul.len(&(CatenaFinitaCfg){.src = needle, .cap = PLATFORM_TEXT_TO_TERMINATOR});
    const char *at = bytes;
    const char *const end = bytes + size;
    while ((at != EMBED_NULL) && ((embed_word)(end - at) >= length))
    {
        if (memor.cmp(&(MemoriaCfg){.src = at, .other = needle, .bytes = length}) == 0)
        {
            return at;
        }
        // Explicit cast reads the first byte of the needle as a byte
        at = memor.chr(&(MemoriaCfg){.src = at + 1, .val = (embed_u8)needle[0], .bytes = (embed_word)(end - at) - 1u});
    }
    return EMBED_NULL;
}

// whether the PDF holds `needle`
static int pdf_holds(const char *needle)
{
    return bytes_found(s_pdf, s_pdf_bytes, needle) != EMBED_NULL;
}

// Whether a stream of the PDF holds `needle` once it inflates. The content of a page is such a stream. A stream of a
// face gives its length after its filter, and it stays out
static int page_holds(const char *needle)
{
    static const char s_open[] = " /Filter /FlateDecode >>\nstream\n";
    static char s_content[1u << 20u];
    const char *at = bytes_found(s_pdf, s_pdf_bytes, s_open);
    while (at != EMBED_NULL)
    {
        const char *const from = at + EMBED_SIZEOF(s_open) - 1u;
        const unsigned long long left = s_pdf_bytes - (unsigned long long)(from - s_pdf);
        const char *const end = bytes_found(from, left, "\nendstream\n");
        TEST_ASSERT_NOT_NULL(end);
        // a zlib header of 2 bytes is before the deflated bytes, and a sum of 4 bytes is after them
        unsigned long long size = 0ULL;
        unsigned long long used = 0ULL;
        char why[ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
        // the casts read the chars of the PDF and of the content as bytes
        const int inflated =
            EMBED_CALL(cli_archive_size.inflate, CliArchiveSizeCfg, .data = (const unsigned char *)from + 2,
                       .size = (unsigned long long)(end - from) - 6ULL, .out = (unsigned char *)s_content,
                       .capacity = EMBED_SIZEOF(s_content), .out_size = &size, .used = &used, .err_msg = &err_msg);
        (void)mmgr_line_finish(&err_msg);
        TEST_ASSERT_EQUAL_INT_MESSAGE(1, inflated, why);
        if (bytes_found(s_content, size, needle) != EMBED_NULL)
        {
            return 1;
        }
        at = bytes_found(from, left, s_open);
    }
    return 0;
}

void test_a_text_goes_out_as_a_pdf_with_its_faces_embedded_and_its_link_annotated(void)
{
    static const char s_text[] = "\\documentclass{article}\n\\begin{document}\nThe \\href{https://example.org/a(b)}"
                                 "{example} shows $x^2 + y_1$.\n\\end{document}\n";
    TEST_ASSERT_EQUAL_UINT(1u, pdf_read(s_text, CLI_UNITY_LENGTH(s_text), "one.pdf"));
    TEST_ASSERT_TRUE(
        cellul.starts(&(CatenaFinitaCfg){.src = s_pdf, .cap = (embed_word)s_pdf_bytes, .other = "%PDF-1.4\n"}));
    TEST_ASSERT_TRUE(s_pdf_bytes > 6ULL);
    TEST_ASSERT_TRUE(cellul.eq(&(CatenaFinitaCfg){.src = s_pdf + s_pdf_bytes - 6u, .cap = 7u, .other = "%%EOF\n"}));
    // a letter page is 8.5 by 11 inches, 612 by 792 PDF points to a hundredth of a TeX point
    TEST_ASSERT_TRUE(pdf_holds("/MediaBox [0 0 612.0"));
    TEST_ASSERT_TRUE(pdf_holds(" 792.0"));
    TEST_ASSERT_TRUE(pdf_holds("/Count 1 "));
    // the text face and the math face each go in as a Type 0 font over an embedded subset
    TEST_ASSERT_TRUE(pdf_holds("/Subtype /Type0"));
    TEST_ASSERT_TRUE(pdf_holds("/Encoding /Identity-H"));
    TEST_ASSERT_TRUE(pdf_holds("/CIDToGIDMap /Identity"));
    TEST_ASSERT_TRUE(pdf_holds("/FontFile2 "));
    TEST_ASSERT_TRUE(pdf_holds("/ToUnicode "));
    TEST_ASSERT_TRUE(pdf_holds("/F8 "));
    TEST_ASSERT_TRUE(pdf_holds("/Filter /FlateDecode"));
    // the link's address, its brackets after a backslash
    TEST_ASSERT_TRUE(pdf_holds("/Subtype /Link"));
    TEST_ASSERT_TRUE(pdf_holds("/URI (https://example.org/a\\(b\\))"));
    TEST_ASSERT_TRUE(pdf_holds("\nxref\n0 "));
}

void test_a_text_longer_than_a_page_goes_out_on_as_many_pages(void)
{
    static const char s_head[] = "\\documentclass{article}\n\\begin{document}\n";
    static const char s_paragraph[] = "A paragraph long enough to fill some lines of the page, so that sixty of them "
                                      "pass the foot of the first page and go on to the next.\n\n";
    static char s_text[1u << 15u];
    VerbaLinea line = {s_text, EMBED_SIZEOF(s_text), 0ULL};
    mmgr_line_put(&line, s_head);
    for (unsigned int at = 0u; at < 60u; at += 1u)
    {
        mmgr_line_put(&line, s_paragraph);
    }
    mmgr_line_put(&line, "\\end{document}\n");
    const unsigned long long length = mmgr_line_finish(&line);
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, length);
    const unsigned int pages = pdf_read(s_text, length, "pages.pdf");
    TEST_ASSERT_TRUE(pages > 1u);
    char count[32];
    VerbaLinea counted = {count, EMBED_SIZEOF(count), 0ULL};
    mmgr_line_put(&counted, "/Count ");
    mmgr_line_decimal(&counted, pages, 1u);
    mmgr_line_ch(&counted, ' ');
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&counted));
    TEST_ASSERT_TRUE(pdf_holds(count));
}

void test_a_research_paper_goes_out_on_as_many_pages_as_its_shipped_pdf(void)
{
    // the letters' widths set the lines, and so the count of the pages is that of this serif alone
    static const char *const s_serif[1][4] = {{"LinLibertine_R_G.ttf", "", "", ""}};
    static char s_faces[4][PATH_MAX_LEN];
    EMBED_CALL(font_families.find, FontFamiliesCfg, .families = s_serif, .count = 1u, .paths = s_faces);
    if (s_faces[0][0] == '\0')
    {
        TEST_IGNORE_MESSAGE("no Linux Libertine on this machine");
    }
    // the suite runs in build/cli_unit, two folders under the tree's top
    static const char s_paper[] = "../../theory/theory/crystallography";
    char source[PATH_MAX_LEN];
    VerbaLinea named = {source, EMBED_SIZEOF(source), 0ULL};
    mmgr_line_put(&named, s_paper);
    mmgr_line_put(&named, "/main.tex");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&named));
    static char s_text[1u << 16u];
    unsigned long long got = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(source, s_text, EMBED_SIZEOF(s_text) - 1u, &got));
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/crystallography.pdf");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int pages = 0u;
    const int written = EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = s_text, .length = got, .path = path,
                                   .title = "crystallography", .folder = s_paper, .plugin = "tex", .pages_out = &pages,
                                   .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    // the shipped crystallography.pdf has 21 pages
    TEST_ASSERT_EQUAL_UINT(21u, pages);
}

void test_a_tikz_picture_goes_out_with_its_boxes_its_lines_and_its_labels(void)
{
    static const char s_text[] =
        "\\documentclass{article}\n\\begin{document}\n\\begin{center}\n\\begin{tikzpicture}[\n"
        "    node distance = 11mm and 14mm,\n    every node/.style = {font=\\small},\n"
        "    box/.style = {draw, align=center, inner sep=4pt},\n"
        "    final/.style = {draw, align=center, inner sep=4pt, fill=black!75, text=white},\n"
        "    edge/.style = {-latex, thin},\n    lab/.style = {font=\\footnotesize, inner sep=2pt}\n  ]\n"
        "  \\node[box] (pos) {position \\(s\\)};\n"
        "  \\node[box, right=of pos] (anc) {probe \\(a \\in A\\)\\\\[-2pt] \\(x(s+a) = x(t+a)\\)?};\n"
        "  \\node[final, below=of anc] (ref) {ruled out\\\\[-2pt] exact, final};\n"
        "  \\node[box, below left=11mm and 1mm of ref] (occ) {match};\n"
        "  \\draw[edge] (pos) -- (anc);\n"
        "  \\draw[edge] (anc) -- node[lab, left] {differs} (ref);\n"
        "  \\draw[edge] (ref) -- node[lab, left] {agrees} (occ);\n"
        "\\end{tikzpicture}\n\\end{center}\n\\end{document}\n";
    TEST_ASSERT_EQUAL_UINT(1u, pdf_read(s_text, CLI_UNITY_LENGTH(s_text), "tikz.pdf"));
    // the nodes go out as stroked boxes, and the edges and their tips as stroked lines
    TEST_ASSERT_TRUE(page_holds(" re S\n"));
    TEST_ASSERT_TRUE(page_holds(" l S\n"));
    TEST_ASSERT_TRUE(page_holds(" re f\n"));
}

void test_a_png_goes_out_as_an_image_once_for_each_file(void)
{
    // the suite runs in build/cli_unit, two folders under the tree's top
    static const char s_folder_of[] = "../../theory/theory/cryptography/twiddle_constants";
    static const char s_text[] = "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\n"
                                 "\\includegraphics[width=100pt]{twiddle_group_in_field.png}\n\n"
                                 "\\includegraphics[width=50pt]{twiddle_group_in_field.png}\n\\end{document}\n";
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/picture.pdf");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int written =
        EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = s_text, .length = CLI_UNITY_LENGTH(s_text),
                   .path = path, .title = "picture", .folder = s_folder_of, .plugin = "tex", .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    s_pdf_bytes = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, s_pdf, EMBED_SIZEOF(s_pdf) - 1u, &s_pdf_bytes));
    s_pdf[s_pdf_bytes] = '\0';
    const char *const image = bytes_found(s_pdf, s_pdf_bytes, "/Subtype /Image /Width ");
    TEST_ASSERT_NOT_NULL(image);
    TEST_ASSERT_NULL(bytes_found(image + 1, s_pdf_bytes - (unsigned long long)(image + 1 - s_pdf), "/Subtype /Image "));
    TEST_ASSERT_TRUE(pdf_holds("/XObject << /I0 "));
    TEST_ASSERT_FALSE(pdf_holds("/I1 "));
    TEST_ASSERT_TRUE(page_holds(" cm /I0 Do Q\n"));
}

void test_a_jpeg_goes_out_as_the_bytes_of_its_file(void)
{
    static const char s_folder_of[] = "../../theory/figures/theory/boundary/state-deformation";
    static const char s_text[] = "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\n"
                                 "\\includegraphics[width=200pt]{round-01}\n\\end{document}\n";
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_folder);
    mmgr_line_put(&line, "/photograph.pdf");
    TEST_ASSERT_NOT_EQUAL_UINT64(0ULL, mmgr_line_finish(&line));
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int written =
        EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = s_text, .length = CLI_UNITY_LENGTH(s_text),
                   .path = path, .title = "photograph", .folder = s_folder_of, .plugin = "tex", .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    static char s_photograph[1u << 16u];
    unsigned long long bytes = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read("../../theory/figures/theory/boundary/state-deformation/round-01.jpg",
                                        s_photograph, EMBED_SIZEOF(s_photograph), &bytes));
    s_pdf_bytes = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, s_pdf, EMBED_SIZEOF(s_pdf) - 1u, &s_pdf_bytes));
    s_pdf[s_pdf_bytes] = '\0';
    static const char s_head[] = "/Filter /DCTDecode /Length 12039 >>\nstream\n";
    const char *const image = bytes_found(s_pdf, s_pdf_bytes, s_head);
    TEST_ASSERT_NOT_NULL(image);
    TEST_ASSERT_EQUAL_UINT64(12039ULL, bytes);
    TEST_ASSERT_EQUAL_MEMORY(s_photograph, image + EMBED_SIZEOF(s_head) - 1u, bytes);
    TEST_ASSERT_TRUE(page_holds(" cm /I0 Do Q\n"));
}

void test_a_page_of_a_pdf_goes_out_as_a_form_that_draws(void)
{
    static const char s_text[] = "\\documentclass{article}\n\\usepackage{graphicx}\n\\pagestyle{empty}\n"
                                 "\\begin{document}\n\\noindent\\includegraphics[width=300pt]{corpus-derivation}\n"
                                 "\\end{document}\n";
    // the file stands beside the suite's folder, which the next case empties
    static const char s_path[] = "sheet.pdf";
    static Color s_pixels[1224u * 1584u];
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int written = EMBED_CALL(
        cli_latex_pdf.written, CliLatexPdfCfg, .text = s_text, .length = CLI_UNITY_LENGTH(s_text), .path = s_path,
        .title = "sheet", .folder = "../../theory/theory/Salishan/chapters", .plugin = "tex", .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    s_pdf_bytes = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(s_path, s_pdf, EMBED_SIZEOF(s_pdf) - 1u, &s_pdf_bytes));
    s_pdf[s_pdf_bytes] = '\0';
    TEST_ASSERT_TRUE(pdf_holds("/Subtype /Form /BBox [ 0.000000000 0.000000000 972.000000000 "));
    TEST_ASSERT_TRUE(page_holds(" cm /I0 Do Q\n"));
    // the PDF reads back, and the plot on its page has its inks: the green, the red and the blue of its marks
    Raster raster = {.pixels = s_pixels, .width = 1224u, .height = 1584u};
    TEST_ASSERT_EQUAL_UINT(PDF_READ, EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = (const unsigned char *)s_pdf,
                                                .size = s_pdf_bytes, .raster = &raster, .owner = g_preview_owner));
    unsigned int inks[3] = {0u};
    for (unsigned int at = 0u; at < (1224u * 1584u); at += 1u)
    {
        const unsigned int red = RED_OF(s_pixels[at]);
        const unsigned int green = GREEN_OF(s_pixels[at]);
        const unsigned int blue = BLUE_OF(s_pixels[at]);
        inks[0] += ((green > (red + 60u)) && (green > (blue + 30u))) ? 1u : 0u;
        inks[1] += ((red > (green + 90u)) && (red > (blue + 90u))) ? 1u : 0u;
        inks[2] += ((blue > (red + 80u)) && (blue > (green + 30u))) ? 1u : 0u;
    }
    TEST_ASSERT_TRUE(inks[0] > 40u);
    TEST_ASSERT_TRUE(inks[1] > 40u);
    TEST_ASSERT_TRUE(inks[2] > 40u);
}

// The paper in `folder` written as a PDF in the suite's folder. Its name is its folder under theory/, with each / as _
static void paper_written(void *context, const char *folder)
{
    unsigned int *const papers = (unsigned int *)context;
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, folder);
    mmgr_line_put(&line, "/main.tex");
    TEST_ASSERT_TRUE(mmgr_line_finish(&line) != 0ULL);
    unsigned long long size = 0ULL;
    TEST_ASSERT_TRUE(platform_file_size(path, &size));
    char *const text = g_platform_guard->temporary_buf_alloc(size + 1ULL, g_preview_owner);
    TEST_ASSERT_NOT_NULL(text);
    unsigned long long got = 0ULL;
    TEST_ASSERT_TRUE(platform_file_read(path, text, size + 1ULL, &got));
    char out[PATH_MAX_LEN];
    VerbaLinea named = {out, EMBED_SIZEOF(out), 0ULL};
    mmgr_line_put(&named, s_folder);
    mmgr_line_ch(&named, '/');
    const unsigned long long from = named.at;
    mmgr_line_put(&named, folder + EMBED_SIZEOF("../../theory/") - 1u);
    mmgr_line_put(&named, ".pdf");
    const unsigned long long to = named.at;
    TEST_ASSERT_TRUE(mmgr_line_finish(&named) != 0ULL);
    for (const char *at = memor.chr(&(MemoriaCfg){.src = out + from, .val = '/', .bytes = to - from}); at != EMBED_NULL;
         at = memor.chr(&(MemoriaCfg){.src = at, .val = '/', .bytes = to - (unsigned long long)(at - out)}))
    {
        out[at - out] = '_';
    }
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    unsigned int pages = 0u;
    const int written =
        EMBED_CALL(cli_latex_pdf.written, CliLatexPdfCfg, .text = text, .length = got, .path = out, .folder = folder,
                   .title = folder, .plugin = "tex", .pages_out = &pages, .err_msg = &err_msg);
    (void)mmgr_line_finish(&err_msg);
    TEST_ASSERT_EQUAL_INT_MESSAGE(1, written, why);
    TEST_ASSERT_TRUE_MESSAGE(pages > 0u, folder);
    g_platform_guard->buf_release(text, g_preview_owner);
    *papers += 1u;
}

void test_each_research_paper_of_the_tree_goes_out_as_a_pdf(void)
{
    unsigned int papers = 0u;
    cli_unity_papers(paper_written, &papers);
    TEST_ASSERT_TRUE(papers > 0u);
}
