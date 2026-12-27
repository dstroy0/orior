// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_pdf_test.c: the PDF that export-as-pdf writes has the pages that the preview draws. Each page of the preview
// draws on a raster as the window draws it. The same page of the PDF draws at the same size, from the bytes of its
// file. The two agree where each pixel of one stands within a pixel of its like in the other. The window also draws the
// page scrolled to its middle, and the part that shows agrees too.
//
// A sample goes out through the command of the CLI. It has text, math, rules, frames, pictures, a drawing and
// characters that its faces do not hold. Each research paper of the tree goes out into the folder of the check, and the
// PDF beside the paper stays as it is
#include "../../../../../includes/base/arith/arith.h"
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/formats/pdf/pdf.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/faces.h"
#include "../../../../../ui/cli/src/preview/latex_export.h"
#include "../../../../../ui/cli/src/preview/latex_pdf.h"
#include "../../../../../ui/gui/src/page_faces.h"
#include "../../../../../ui/gui/src/preview.h"
#include "../cli/cli_check.h"

// the width of a page in pixels, the pad of the preview on each side of it, and the height of the raster
#define SHEET_WIDTH 1000u
#define SHEET_PAD 20u
#define SHEET_HEIGHT 1440u
// the most that a channel moves on a flat place, and the most past the range of the pixels about it on an edge. A
// hairline of a page fills part of two rows, and the window fills one row whole. The thinnest is the rule of a fraction
// in the least script, 0.2pt, which is 0.33 of a pixel. Each of its two rows is 213 from the black of the window
#define FLAT_MOST 10
#define EDGE_MOST 215
// the pages that a paper compares: each page up to this count, then one page of this many
#define PAPER_PAGES 12u
#define PAPER_STRIDE 9u
// the folders of one depth that a listing gathers, and how deep the papers are
#define PAPER_FOLDERS 64u
#define PAPER_DEPTHS 4u

// a PNG of 8 by 8 pixels, its left half red and its right half blue
static const unsigned char s_picture[] = {
    0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au, 0x00u, 0x00u, 0x00u, 0x0du, 0x49u, 0x48u, 0x44u, 0x52u,
    0x00u, 0x00u, 0x00u, 0x08u, 0x00u, 0x00u, 0x00u, 0x08u, 0x08u, 0x02u, 0x00u, 0x00u, 0x00u, 0x4bu, 0x6du, 0x29u,
    0xdcu, 0x00u, 0x00u, 0x00u, 0x14u, 0x49u, 0x44u, 0x41u, 0x54u, 0x78u, 0xdau, 0x63u, 0xf8u, 0xcfu, 0xc0u, 0x00u,
    0x47u, 0x48u, 0xccu, 0xffu, 0x0cu, 0x43u, 0x4bu, 0x02u, 0x00u, 0xe9u, 0x30u, 0x3fu, 0xc1u, 0xc8u, 0x38u, 0x46u,
    0xb3u, 0x00u, 0x00u, 0x00u, 0x00u, 0x49u, 0x45u, 0x4eu, 0x44u, 0xaeu, 0x42u, 0x60u, 0x82u};

static const char s_sample[] =
    "\\documentclass[a4paper]{article}\n\\usepackage{graphicx,xcolor,tikz,hyperref}\n\\begin{document}\n"
    "\\section{Text}\nOffice \\textbf{bold} \\emph{italic} \\texttt{code} \\textsc{Small} \\textcolor{red}{red} "
    "and \\href{https://example.org}{a link}.\\footnote{A note at the foot.}\n\n"
    "\\fbox{a frame} \\rule{40pt}{4pt} \\colorbox{yellow}{a ground}\n\n"
    "\\[ \\sum_{k=1}^{n} \\frac{k^2}{\\sqrt{1+x}} = \\int_0^1 f(t)\\,dt \\]\n"
    "\\begin{tabular}{|l|r|}\\hline a & 1 \\\\ \\hline b & 22 \\\\ \\hline\\end{tabular}\n\n"
    "\\includegraphics[width=80pt]{halves} \\includegraphics[width=60pt,height=40pt]{broken}\n\n"
    "\\begin{tikzpicture}\\draw (0,0) -- (2,1); \\draw (0,0) rectangle (2,1); \\node at (1,0.5) {box};"
    "\\end{tikzpicture}\n\n"
    "\\fcolorbox{red}{lime}{both} \\begin{tikzpicture}\\coordinate (a) at (0,0);"
    " \\node[draw=blue, fill=yellow] (b) at (4,1) {node}; \\fill[teal] (0,1) rectangle (1,2);"
    " \\draw[->, red] (a) -| (b); \\draw[<->] (b.west) -- node[above] {label} (1,1.5);\\end{tikzpicture}\n\n"
    "\\newpage\n\\section{Characters}\nSnow \xe2\x98\x83 and star \xe2\x98\x85 and check \xe2\x9c\x93 and "
    "\xe4\xb8\xad\xe6\x96\x87 end, and $a + \xe2\x98\x83 = b$.\n\n\\begin{verbatim}\ntree \xe2\x94\x9c\xe2\x94\x80 "
    "\xe2\x94\x94\xe2\x94\x80 "
    "\xe2\x98\x83 \xe4\xb8\xad end\n\\end{verbatim}\n\\end{document}\n";

// the folder of the check, the page of the PDF, and the drawing of the window with its glyphs and its frame
static char s_root[PATH_MAX_LEN];
static Color s_sheet[SHEET_WIDTH * SHEET_HEIGHT];
static Raster s_raster;
static WindowFrame s_frame;
static unsigned long long s_now_ms = 1000ULL;
// the row of the raster that the page last drawn whole starts at
static int s_first;

// the `size` bytes of `bytes` written as the file `relative` of the folder of the check
static void bytes_written(const char *relative, const char *bytes, unsigned long long size)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = bytes,
                         .size = size),
              relative);
}

// the channel `shift` bits up of the pixels about the place `x`, `y`: their least and their most, no further than the
// sides of the page
static void about(const Color *pixels, unsigned int stride, const unsigned int side[2], const unsigned int place[2],
                  unsigned int shift, int range[2])
{
    const unsigned int left = (place[0] > 0u) ? place[0] - 1u : 0u;
    const unsigned int top = (place[1] > 0u) ? place[1] - 1u : 0u;
    range[0] = 255;
    range[1] = 0;
    for (unsigned int y = top; (y <= place[1] + 1u) && (y < side[1]); y += 1u)
    {
        for (unsigned int x = left; (x <= place[0] + 1u) && (x < side[0]); x += 1u)
        {
            // a channel is a byte
            const int one = (int)((pixels[(y * stride) + x] >> shift) & 0xffu);
            range[0] = (one < range[0]) ? one : range[0];
            range[1] = (one > range[1]) ? one : range[1];
        }
    }
}

// 1 where the pixel at `place` of the two pages differs past what the grid of the pixels moves
static int pixel_differs(const Color *drawn, const Color *sheet, const unsigned int side[2],
                         const unsigned int place[2])
{
    for (unsigned int shift = 0u; shift < 24u; shift += 8u)
    {
        // a channel is a byte
        const int one = (int)((drawn[(place[1] * s_raster.width) + place[0]] >> shift) & 0xffu);
        const int other = (int)((sheet[(place[1] * SHEET_WIDTH) + place[0]] >> shift) & 0xffu);
        const int apart = (one > other) ? one - other : other - one;
        if (apart <= FLAT_MOST)
        {
            continue;
        }
        int about_one[2];
        int about_other[2];
        about(drawn, s_raster.width, side, place, shift, about_one);
        about(sheet, SHEET_WIDTH, side, place, shift, about_other);
        const int flat =
            ((about_one[1] - about_one[0]) <= FLAT_MOST) && ((about_other[1] - about_other[0]) <= FLAT_MOST);
        if (flat || (one < about_other[0] - EDGE_MOST) || (one > about_other[1] + EDGE_MOST) ||
            (other < about_one[0] - EDGE_MOST) || (other > about_one[1] + EDGE_MOST))
        {
            return 1;
        }
    }
    return 0;
}

// The two pages side by side as a BMP file, the drawing of the window left, for a person to look at
static void pages_shown(const char *name, unsigned int page, int half, const Color *drawn, const Color *shown,
                        const unsigned int side[2])
{
    const unsigned long long row = 2ULL * SHEET_WIDTH * 3ULL;
    const unsigned long long size = 54ULL + (row * side[1]);
    unsigned char *const bytes = g_platform_guard->temporary_buf_alloc(size, g_preview_owner);
    if (bytes == EMBED_NULL)
    {
        return;
    }
    memor.set(&(MemoriaCfg){.dst = bytes, .val = 0, .bytes = 54ULL});
    bytes[0] = 'B';
    bytes[1] = 'M';
    bytes[10] = 54u;
    bytes[14] = 40u;
    bytes[26] = 1u;
    bytes[28] = 24u;
    const unsigned int head[3][2] = {{2u, (unsigned int)size}, {18u, 2u * SHEET_WIDTH}, {22u, side[1]}};
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        // each word goes in a byte at a time, the low byte first
        bytes[head[at / 4u][0] + (at % 4u)] = (unsigned char)((head[at / 4u][1] >> (8u * (at % 4u))) & 0xffu);
    }
    for (unsigned int y = 0u; y < side[1]; y += 1u)
    {
        for (unsigned int x = 0u; x < (2u * SHEET_WIDTH); x += 1u)
        {
            const Color color =
                (x < SHEET_WIDTH) ? drawn[(y * s_raster.width) + x] : shown[(y * SHEET_WIDTH) + (x - SHEET_WIDTH)];
            unsigned char *const pixel = bytes + 54u + (row * (side[1] - 1u - y)) + (3ULL * x);
            // each channel is a byte
            pixel[0] = (unsigned char)BLUE_OF(color);
            pixel[1] = (unsigned char)GREEN_OF(color);
            pixel[2] = (unsigned char)RED_OF(color);
        }
    }
    char path[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    mmgr_line_ch(&line, '_');
    mmgr_line_decimal(&line, page + 1u, 1u);
    mmgr_line_put(&line, half ? "_middle.bmp" : ".bmp");
    if (mmgr_line_finish(&line) != 0ULL)
    {
        (void)EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path,
                         .bytes = (const char *)bytes, .size = size);
    }
    g_platform_guard->buf_release(bytes, g_preview_owner);
}

// The page `page` of the preview, scrolled to its middle where `half`, against the page of the PDF. The page of the PDF
// in `bytes` draws first where not `half`. The result is how many pixels differ, and all of them where one side has no
// such page
static unsigned int page_differs(const char *name, unsigned int page, int half, const unsigned char *bytes,
                                 unsigned long long size)
{
    CliPreviewPages pages = {0};
    EMBED_CALL(cli_preview_item.pages, CliPreviewItemCfg, .pages_out = &pages);
    const float zoom = (float)pages.zoom / (float)pages.unit;
    const int page_top = pages.page_gap + ((int)page * (pages.page_height + pages.page_gap));
    const int before = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    // a page column of a few hundred pages is far inside an int
    (void)EMBED_CALL(cli_preview_scroll.by, CliPreviewScrollCfg,
                     // the middle is whole pixels down from the page's top, thus each item keeps its rounding
                     .delta_px = half ? (int)((float)(pages.page_height / 2) * zoom)
                                      : (int)arith_floor_f32((float)(page_top - before) * zoom));
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = &s_raster,
               .palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK), .frame = &s_frame);
    const int top = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    // A scroll to the middle moves each row by the same whole pixels. A round of the page's top over the raster would
    // go the other way at a half
    const int whole = (int)arith_round_f32((float)(page_top - top) * zoom);
    const int first = half ? s_first - (int)arith_round_f32((float)(top - before) * zoom) : whole;
    const int last = first + (int)arith_round_f32((float)pages.page_height * zoom);
    s_first = half ? s_first : first;
    const unsigned int height = (last > first) ? (unsigned int)(last - first) : 0u;
    Raster sheet = {.pixels = s_sheet, .width = SHEET_WIDTH, .height = height};
    if (((first < 0) && !half) || (height == 0u) || (last > (int)SHEET_HEIGHT) || (pages.zoom != (int)SHEET_WIDTH) ||
        (!half && EMBED_CALL(formats_pdf.page, PdfCfg, .bytes = bytes, .size = size, .page = page, .raster = &sheet,
                             .owner = g_preview_owner) != PDF_READ))
    {
        return SHEET_WIDTH * SHEET_HEIGHT;
    }
    // the rows of the page over the top of the raster do not show, and the two start at the first that does
    const unsigned int over = (first < 0) ? (unsigned int)(-first) : 0u;
    const Color *const drawn =
        s_raster.pixels + (((first > 0) ? (unsigned int)first : 0u) * s_raster.width) + SHEET_PAD;
    const Color *const shown = s_sheet + (over * SHEET_WIDTH);
    const unsigned int side[2] = {SHEET_WIDTH, height - over};
    unsigned int count = 0u;
    unsigned int from[2] = {SHEET_WIDTH, SHEET_HEIGHT};
    unsigned int to[2] = {0u, 0u};
    // a cut row at the top has no row over it to stand within a pixel of
    for (unsigned int y = (over != 0u) ? 2u : 0u; y < side[1]; y += 1u)
    {
        for (unsigned int x = 0u; x < SHEET_WIDTH; x += 1u)
        {
            const unsigned int place[2] = {x, y};
            if (pixel_differs(drawn, shown, side, place))
            {
                count += 1u;
                from[0] = (x < from[0]) ? x : from[0];
                from[1] = (y < from[1]) ? y : from[1];
                to[0] = (x > to[0]) ? x : to[0];
                to[1] = (y > to[1]) ? y : to[1];
            }
        }
    }
    if (count != 0u)
    {
        char text[ERR_MSG_MAX_LEN];
        VerbaLinea line = {text, EMBED_SIZEOF(text), 0ULL};
        mmgr_line_put(&line, "  ");
        mmgr_line_put(&line, name);
        const unsigned int numbers[6] = {page + 1u, count, from[0], from[1], to[0], to[1]};
        const char *const words[6] = {half ? " middle of page " : " page ", " pixels ", " from ", ",", " to ", ","};
        for (unsigned int at = 0u; at < 6u; at += 1u)
        {
            mmgr_line_put(&line, words[at]);
            mmgr_line_decimal(&line, numbers[at], 1u);
        }
        mmgr_line_ch(&line, '\n');
        EMBED_CALL(query_errors_internal.terminal_write, QueryErrorsCtx, .errors = 0, .text = text,
                   .length = mmgr_line_finish(&line));
        pages_shown(name, page, half, drawn, shown, side);
    }
    return count;
}

// The LaTeX file `path` of the tree at `root` opened, laid out by the preview, and compared with its PDF. The command
// of the CLI writes the PDF of the sample beside it. The PDF of a paper goes into the folder of the check as `name`
static void file_compared(const char *root, const char *path, const char *name, int sample)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    const int place = view_file_open(root, path, 40u, 120u, EMBED_NULL, &err_msg);
    char key[NAME_MAX_LEN];
    if ((place < 0) || !editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key}))
    {
        cli_check(0, path);
        return;
    }
    s_now_ms += CLI_PREVIEW_LOOK_MS;
    (void)EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = key, .root = root, .now_ms = s_now_ms,
                     .width_px = s_frame.preview.width, .height_px = s_frame.preview.height, .scale = s_frame.scale);
    char pdf[PATH_MAX_LEN];
    int written = 0;
    err_msg.at = 0ULL;
    if (sample)
    {
        written = EMBED_CALL(cli_latex_export.file, CliLatexExportCfg, .root = root, .file = path, .pdf_out = pdf,
                             .err_msg = &err_msg);
    }
    else
    {
        char folder[PATH_MAX_LEN];
        VerbaLinea folder_line = {folder, EMBED_SIZEOF(folder), 0ULL};
        mmgr_line_put(&folder_line, root);
        mmgr_line_ch(&folder_line, '/');
        (void)mmgr_line_put_n(&folder_line, path,
                              cellul.len(&(CatenaFinitaCfg){.src = path, .cap = PATH_MAX_LEN}) -
                                  EMBED_SIZEOF("/main.tex") + 1u);
        VerbaLinea pdf_line = {pdf, EMBED_SIZEOF(pdf), 0ULL};
        mmgr_line_put(&pdf_line, s_root);
        mmgr_line_ch(&pdf_line, '/');
        mmgr_line_put(&pdf_line, name);
        mmgr_line_put(&pdf_line, ".pdf");
        written = (mmgr_line_finish(&folder_line) != 0ULL) && (mmgr_line_finish(&pdf_line) != 0ULL) &&
                  EMBED_CALL(cli_latex_pdf.exported, CliLatexPdfCfg, .key = key, .path = pdf, .folder = folder,
                             .plugin = "tex", .title = path, .err_msg = &err_msg);
    }
    (void)mmgr_line_finish(&err_msg);
    unsigned long long size = 0ULL;
    unsigned char *const bytes = (written && platform_file_size(pdf, &size))
                                     ? g_platform_guard->temporary_buf_alloc(size, g_preview_owner)
                                     : EMBED_NULL;
    unsigned long long got = 0ULL;
    PdfHead head = {0};
    CliPreviewPages pages = {0};
    EMBED_CALL(cli_preview_item.pages, CliPreviewItemCfg, .pages_out = &pages);
    const int read = (bytes != EMBED_NULL) && platform_file_read(pdf, bytes, size, &got) &&
                     (EMBED_CALL(formats_pdf.head, PdfCfg, .bytes = bytes, .size = got, .page = 0u, .head = &head,
                                 .owner = g_preview_owner) == PDF_READ);
    cli_check(read && (pages.pages != 0u) && (head.pages == pages.pages), written ? path : why);
    unsigned int differ = 0u;
    for (unsigned int page = 0u; read && (page < pages.pages); page += ((page + 1u) < PAPER_PAGES) ? 1u : PAPER_STRIDE)
    {
        differ += page_differs(name, page, 0, bytes, got);
        differ += page_differs(name, page, 1, bytes, got);
    }
    cli_check(differ == 0u, name);
    g_platform_guard->buf_release(bytes, g_preview_owner);
    view_close(&(ViewCfg){.key = key});
}

typedef struct
{
    char name[PAPER_FOLDERS][128];
    unsigned int count;
} PaperFolders;

// a folder of a listing kept, where it fits
static void paper_folder_heard(void *context, const char *name, int folder)
{
    PaperFolders *const folders = (PaperFolders *)context;
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = name, .cap = 256ULL});
    if (folder && (folders->count < PAPER_FOLDERS) && (length < EMBED_SIZEOF(folders->name[0])))
    {
        memor.cpy(&(MemoriaCfg){.dst = folders->name[folders->count], .src = name, .bytes = length + 1ULL});
        folders->count += 1u;
    }
}

// each paper of the folder `under` of the tree at `root`, itself `depth` folders deep, compared. Its name joins the
// folders to it with _
static void papers_compared(const char *root, const char *under, const char *name, unsigned int depth)
{
    static PaperFolders s_folders[PAPER_DEPTHS];
    char path[PATH_MAX_LEN];
    char full[PATH_MAX_LEN];
    VerbaLinea line = {path, EMBED_SIZEOF(path), 0ULL};
    mmgr_line_put(&line, under);
    mmgr_line_put(&line, (depth > 0u) ? "/main.tex" : "main.tex");
    (void)mmgr_line_finish(&line);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = path, .joined = full);
    unsigned long long size = 0ULL;
    if (platform_file_size(full, &size))
    {
        file_compared(root, path, name, 0);
        return;
    }
    if (depth >= PAPER_DEPTHS)
    {
        return;
    }
    PaperFolders *const folders = &s_folders[depth];
    folders->count = 0u;
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = under, .joined = full);
    (void)platform_folder_listed((depth > 0u) ? full : root, paper_folder_heard, folders);
    for (unsigned int at = 0u; at < folders->count; at += 1u)
    {
        char below[PATH_MAX_LEN];
        char joined[PATH_MAX_LEN];
        VerbaLinea below_line = {below, EMBED_SIZEOF(below), 0ULL};
        VerbaLinea joined_line = {joined, EMBED_SIZEOF(joined), 0ULL};
        mmgr_line_put(&below_line, under);
        mmgr_line_put(&below_line, (depth > 0u) ? "/" : "");
        mmgr_line_put(&below_line, folders->name[at]);
        mmgr_line_put(&joined_line, name);
        mmgr_line_put(&joined_line, (depth > 0u) ? "_" : "");
        mmgr_line_put(&joined_line, folders->name[at]);
        if ((mmgr_line_finish(&below_line) != 0ULL) && (mmgr_line_finish(&joined_line) != 0ULL))
        {
            papers_compared(root, below, joined, depth + 1u);
        }
    }
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    char error_text[1024];
    VerbaLinea why = {error_text, EMBED_SIZEOF(error_text), 0ULL};
    window_glyph_faces_pages(gui_page_face_path);
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const unsigned int width = SHEET_WIDTH + (2u * SHEET_PAD);
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &s_frame, .width = width, .height = SHEET_HEIGHT,
               .scale = 100);
    s_frame.preview = (Rect){0, 0, (int)width, (int)SHEET_HEIGHT};
    cli_check(
        EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &s_raster, .width = width, .height = SHEET_HEIGHT),
        "the raster is taken");
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");

    cli_check_folder("preview_pdf_tree", s_root);
    bytes_written("halves.png", (const char *)(const void *)s_picture, EMBED_SIZEOF(s_picture));
    // the head of the picture with no pixels after it: its size reads, and its pixels do not
    bytes_written("broken.png", (const char *)(const void *)s_picture, 45ULL);
    bytes_written("sample.tex", s_sample, EMBED_SIZEOF(s_sample) - 1u);
    file_compared(s_root, "sample.tex", "sample", 1);

    char theory[PATH_MAX_LEN];
    cli_check(EMBED_CALL(query_capacity_path_internal.path_full, QueryCapacityPathCtx, .path = "../../theory",
                         .full = theory, .capacity = EMBED_SIZEOF(theory)),
              "the papers of the tree are there");
    papers_compared(theory, "", "", 0u);

    s_raster.pixels = EMBED_NULL;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
