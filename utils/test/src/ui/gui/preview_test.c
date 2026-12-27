// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// preview_test.c: the preview part's check on a tree of its own, with a Markdown file open as a view. With the mode off
// the frame has no preview, and the part draws nothing. Beside the text, the items go in the editor's right half, and
// the editor retains its left. Alone, the preview fills the editor's rectangle.
//
// The wheel moves the top by whole rows until the last item fills the rectangle, and no further. The draw starts at the
// item that the CLI finds for the top, and it draws nothing outside the rectangle. A press on a link passes the CLI's
// answer on, and a press elsewhere does nothing.
//
// The cursor's line draws its block's mark. A scroll of the editor moves the preview's top, and no scroll goes back to
// the editor. A picture of a LaTeX text draws its pixels, whole and cut by the rectangle
#include "../../../../../includes/develop/editor/view.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/faces.h"
#include "../../../../../ui/gui/src/page_faces.h"
#include "../../../../../ui/gui/src/preview.h"
#include "../cli/cli_check.h"

static char s_root[PATH_MAX_LEN];

// a PNG of 8 by 8 pixels, its left half red and its right half blue
static const unsigned char s_picture[] = {
    0x89u, 0x50u, 0x4eu, 0x47u, 0x0du, 0x0au, 0x1au, 0x0au, 0x00u, 0x00u, 0x00u, 0x0du, 0x49u, 0x48u, 0x44u, 0x52u,
    0x00u, 0x00u, 0x00u, 0x08u, 0x00u, 0x00u, 0x00u, 0x08u, 0x08u, 0x02u, 0x00u, 0x00u, 0x00u, 0x4bu, 0x6du, 0x29u,
    0xdcu, 0x00u, 0x00u, 0x00u, 0x14u, 0x49u, 0x44u, 0x41u, 0x54u, 0x78u, 0xdau, 0x63u, 0xf8u, 0xcfu, 0xc0u, 0x00u,
    0x47u, 0x48u, 0xccu, 0xffu, 0x0cu, 0x43u, 0x4bu, 0x02u, 0x00u, 0xe9u, 0x30u, 0x3fu, 0xc1u, 0xc8u, 0x38u, 0x46u,
    0xb3u, 0x00u, 0x00u, 0x00u, 0x00u, 0x49u, 0x45u, 0x4eu, 0x44u, 0xaeu, 0x42u, 0x60u, 0x82u};

// the file `relative` of the tree written with `text`
static void file_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 1ULL << 20u})),
              relative);
}

// how many pixels of `raster` in the rectangle `rect` are not the empty pixel
static unsigned int drawn_in(const Raster *raster, Rect rect)
{
    unsigned int count = 0u;
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rectangle is inside the raster
            count += (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] != 0u) ? 1u : 0u;
        }
    }
    return count;
}

// how many pixels of `raster` in the rectangle `rect` have the color `color`
static unsigned int colored_in(const Raster *raster, Rect rect, Color color)
{
    unsigned int count = 0u;
    for (int y = rect.y; y < rect.y + rect.height; y += 1)
    {
        for (int x = rect.x; x < rect.x + rect.width; x += 1)
        {
            // the rectangle is inside the raster
            count += (raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x] == color) ? 1u : 0u;
        }
    }
    return count;
}

// the raster cleared and the preview drawn on it in `frame`
static void drawn(Raster *raster, const Palette *palette, const WindowFrame *frame)
{
    memor.set(&(MemoriaCfg){.dst = raster->pixels,
                            .val = 0,
                            .bytes = (unsigned long long)raster->width * raster->height * EMBED_SIZEOF(Color)});
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .palette = palette, .frame = frame);
}

// the preview stepped for the view `key` in `frame` at `now_ms`
static int stepped(const char *key, const WindowFrame *frame, unsigned long long now_ms)
{
    return EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = key, .now_ms = now_ms, .width_px = frame->preview.width,
                      .height_px = frame->preview.height, .scale = frame->scale);
}

// the same for the view of a PDF file, which the preview reads from the tree
static int sheet_stepped(const char *key, const WindowFrame *frame, unsigned long long now_ms)
{
    return EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = key, .root = s_root, .now_ms = now_ms,
                      .width_px = frame->preview.width, .height_px = frame->preview.height, .scale = frame->scale);
}

// a PDF file of two pages, each with a box of the color `ink_` on it
#define SHEET_OF(ink_)                                                                                                 \
    "%PDF-1.4\n1 0 obj << /Type /Catalog /Pages 2 0 R >> endobj\n2 0 obj << /Type /Pages /Kids [3 0 R 3 0 R] "         \
    "/Count 2 /MediaBox [0 0 400 600] >> endobj\n3 0 obj << /Type /Page /Parent 2 0 R /Contents 4 0 R >> endobj\n"     \
    "4 0 obj << /Length 32 >> stream\n" ink_ " rg 50 50 300 500 re f      \nendstream endobj\n"                        \
    "trailer << /Root 1 0 R >>\n%%EOF\n"

// the item reading `text` whole: its row, or the count where none does
static unsigned int run_reading(const char *text)
{
    const unsigned long long length = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = 256ULL});
    const unsigned int count = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const char *read = EMBED_NULL;
        const CliPreviewItem *const item =
            EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at, .text_out = &read);
        if ((item->type == CLI_PREVIEW_ITEM_TEXT) && (item->length == length) &&
            (memor.cmp(&(MemoriaCfg){.src = read, .other = text, .bytes = length}) == 0))
        {
            return at;
        }
    }
    return count;
}

// the view `key`'s input `input` taken
static void view_input(const char *key, const ViewInput *input)
{
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, EMBED_SIZEOF(why), 0ULL};
    cli_check(EMBED_CALL(view_input_table.input, ViewInputCfg, .key = key, .input = input, .err_msg = &err_msg),
              "the view takes the input");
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
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 1440u, .height = 920u, .scale = 100);
    const Rect whole = frame.editor;
    // the editor's scrollbar and its standoff take their room from the rectangle the editor and the preview share,
    // whose right end the map starts at
    const int between = frame.map.x - frame.editor.x - whole.width;
    const int shared = whole.width + between;
    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 1440u, .height = 920u),
              "the raster is taken");

    cli_check_folder("preview_tree", s_root);
    char notes[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "notes", .joined = notes);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = notes);
    char text[8192];
    VerbaLinea written = {text, EMBED_SIZEOF(text), 0ULL};
    mmgr_line_put(&written, "# Notes\n\nSee [next](other.md) for more.\n\n");
    for (unsigned int at = 0u; at < 80u; at += 1u)
    {
        mmgr_line_put(&written, "Paragraph ");
        mmgr_line_decimal(&written, at, 1u);
        mmgr_line_put(&written, " of the notes.\n\n");
    }
    (void)mmgr_line_finish(&written);
    file_written("notes/readme.md", text);
    why.at = 0ULL;
    const int place = view_file_open(s_root, "notes/readme.md", 40u, 120u, EMBED_NULL, &why);
    cli_check(place >= 0, "the notes open as a view");
    // the view's place is not negative, as checked
    char key_text[NAME_MAX_LEN];
    const char *const key =
        ((place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)place, .key_out = key_text})) ? key_text
                                                                                                        : EMBED_NULL;
    unsigned long long now_ms = 1000ULL;

    // off: no rectangle, nothing drawn
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "off");
    EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    (void)stepped(key, &frame, now_ms);
    drawn(&raster, palette, &frame);
    cli_check(EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame.preview) &&
                  (drawn_in(&raster, whole) == 0u),
              "with the mode off the frame has no preview and nothing is drawn");

    // beside: the right half drawn, the left half the editor's
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(stepped(key, &frame, now_ms), "the step positions the notes as the preview shows");
    cli_check(run_reading("Notes") < EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u),
              "the heading is among the items");
    drawn(&raster, palette, &frame);
    cli_check((frame.editor.width + between == shared - (shared / 2)) && (frame.preview.width == shared / 2) &&
                  (frame.preview.x == frame.editor.x + frame.editor.width + between),
              "beside, the preview is in the editor's right half, the editor's scrollbar between them");
    cli_check((drawn_in(&raster, frame.preview) != 0u) && (drawn_in(&raster, frame.editor) == 0u),
              "the items are drawn in the right half and the left half is left to the text");
    const Rect over = {frame.preview.x, frame.preview.y - 1, frame.preview.width, 1};
    const Rect under = {frame.preview.x, frame.preview.y + frame.preview.height, frame.preview.width, 1};
    cli_check((drawn_in(&raster, over) == 0u) && (drawn_in(&raster, under) == 0u),
              "nothing is drawn above or below the rectangle");

    // alone: the whole rectangle
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "alone");
    EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)stepped(key, &frame, now_ms);
    drawn(&raster, palette, &frame);
    cli_check((frame.preview.x == whole.x) && (frame.preview.width == shared) && (frame.editor.width == 0) &&
                  (drawn_in(&raster, (Rect){whole.x, whole.y, 40, 40}) != 0u),
              "alone, the preview fills the editor's rectangle");
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "beside");
    EMBED_CALL(frame_displayed.preview, FrameDisplayedCfg, .frame = &frame,
               .displayed = (int)EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms));
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)stepped(key, &frame, now_ms);

    // the wheel moves by whole rows, and stops where the last item fills the rectangle
    cli_check(EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &frame, .rows = 1) &&
                  (EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0) == GUI_PREVIEW_ROW),
              "a wheel row moves the top by a row");
    (void)EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &frame, .rows = 100000);
    const int extent = EMBED_CALL(cli_preview_item.extent, CliPreviewItemCfg, .at = 0u);
    cli_check(EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0) == extent - frame.preview.height,
              "the top ends where the last item fills the rectangle");
    cli_check(!EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &frame, .rows = 1),
              "a wheel past the end moves nothing");
    const int top = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    const unsigned int first = EMBED_CALL(cli_preview_item.first, CliPreviewItemCfg, .top_px = top);
    const CliPreviewItem started = *EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = first);
    cli_check((started.type == CLI_PREVIEW_ITEM_BLOCK) && (started.y <= top) && (first > 0u),
              "the draw starts at the block located at the top, past the items above it");
    drawn(&raster, palette, &frame);
    cli_check((drawn_in(&raster, over) == 0u) && (drawn_in(&raster, under) == 0u) &&
                  (drawn_in(&raster, frame.preview) != 0u),
              "scrolled, the items still stay inside the rectangle");

    // a press on the link opens the file it names; one elsewhere does nothing
    (void)EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &frame, .rows = -100000);
    // the next read of a row replaces the row before it, thus the check copies each row before the next read
    const CliPreviewItem *const link_row =
        EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = run_reading("next"));
    const CliPreviewItem link = (link_row != EMBED_NULL) ? *link_row : (CliPreviewItem){0};
    CliPreviewOpen open;
    cli_check((link_row != EMBED_NULL) &&
                  (EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &frame, .x = frame.preview.x + link.x + 1,
                              .y = frame.preview.y + link.y + 1, .open_out = &open) == CLI_PREVIEW_OPEN_FILE) &&
                  cellul.eq(&(CatenaFinitaCfg){.src = open.path, .other = "notes/other.md", .cap = PATH_MAX_LEN}),
              "a press on the link answers the file of the tree it goes to");
    cli_check(EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &frame, .x = frame.preview.x + 2,
                         .y = frame.preview.y + 2, .open_out = &open) == CLI_PREVIEW_OPEN_NONE,
              "a press away from a link does nothing");
    cli_check(EMBED_CALL(gui_preview.press, GuiPreviewCfg, .frame = &frame, .x = frame.editor.x + 2,
                         .y = frame.editor.y + 2, .open_out = &open) == CLI_PREVIEW_OPEN_NONE,
              "a press on the text is not the preview's");

    // the cursor's line marks its block in the signal
    const ViewInput placed = {.type = VIEW_POSITION, .row = 2ULL, .column = 0ULL};
    view_input(key, &placed);
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(stepped(key, &frame, now_ms), "the cursor's line moved draws anew");
    unsigned int marked = EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u);
    for (unsigned int at = 0u; at < EMBED_CALL(cli_preview_item.count, CliPreviewItemCfg, .at = 0u); at += 1u)
    {
        const CliPreviewItem *const item = EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = at);
        marked = ((item->flags & CLI_PREVIEW_HERE) != 0u) ? at : marked;
    }
    const CliPreviewItem *const mark_row = EMBED_CALL(cli_preview_item.item, CliPreviewItemCfg, .at = marked);
    const CliPreviewItem mark = (mark_row != EMBED_NULL) ? *mark_row : (CliPreviewItem){0};
    cli_check((mark_row != EMBED_NULL) && (mark.type == CLI_PREVIEW_ITEM_BLOCK) && (mark.line == 2u),
              "the block of the cursor's line is marked");
    drawn(&raster, palette, &frame);
    const int top_now = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    // the mark is inside the raster, at the block's left less its reach
    const unsigned int edge_x = (unsigned int)(frame.preview.x + mark.x - GUI_PREVIEW_MARK_OUT);
    const unsigned int edge_y = (unsigned int)(frame.preview.y + mark.y - top_now + (mark.height / 2));
    cli_check(raster.pixels[(edge_y * raster.width) + edge_x] != raster.pixels[(edge_y * raster.width) + edge_x - 2u],
              "the mark is drawn in the signal beside the block");

    // a scroll of the editor moves the preview and none goes back
    const ViewInput scrolled = {.type = VIEW_SCROLL, .top = 30ULL};
    view_input(key, &scrolled);
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(stepped(key, &frame, now_ms) &&
                  (EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0) ==
                   EMBED_CALL(cli_preview_scroll.top_of, CliPreviewScrollCfg, .line = 30ULL)),
              "a scroll of the editor moves the preview's top to the same line");
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)stepped(key, &frame, now_ms);
    cli_check(editor_view_top(&(ViewAtCfg){.key = key}) == 30ULL, "and no scroll goes back to the editor");

    // a PNG of a LaTeX text draws its own pixels on its place
    char picture_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "notes/halves.png",
               .joined = picture_path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = picture_path,
                         .bytes = (const char *)(const void *)s_picture, .size = EMBED_SIZEOF(s_picture)),
              "the picture is written");
    file_written("notes/picture.tex",
                 "\\documentclass{article}\n\\usepackage{graphicx}\n\\begin{document}\n"
                 "\\includegraphics[width=200pt]{halves}\n\\newpage\nSecond\n\\newpage\nThird\n\\end{document}\n");
    why.at = 0ULL;
    const int tex_place = view_file_open(s_root, "notes/picture.tex", 40u, 120u, EMBED_NULL, &why);
    char tex_key[NAME_MAX_LEN];
    cli_check((tex_place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)tex_place, .key_out = tex_key}),
              "the LaTeX text opens as a view");
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)EMBED_CALL(cli_preview.step, CliPreviewCfg, .key = tex_key, .root = s_root, .now_ms = now_ms,
                     .width_px = frame.preview.width, .height_px = frame.preview.height, .scale = frame.scale);
    drawn(&raster, palette, &frame);
    const Color red = FORMATS_RGB(0xffu, 0u, 0u);
    const Color blue = FORMATS_RGB(0u, 0u, 0xffu);
    const unsigned int reds = colored_in(&raster, frame.preview, red);
    const unsigned int blues = colored_in(&raster, frame.preview, blue);
    cli_check((reds > 1000u) && (blues > 1000u), "a picture of a LaTeX text draws both of its halves");
    cli_check(((reds > blues) ? reds - blues : blues - reds) <= reds / 20u, "and its halves are of one size");
    // the picture scrolled over the top of the rectangle draws the part that shows, and nothing over the top
    unsigned int rows = 0u;
    while ((colored_in(&raster, frame.preview, red) > ((reds / 4u) * 3u)) && (rows < 40u))
    {
        (void)EMBED_CALL(gui_preview.wheel, GuiPreviewCfg, .frame = &frame, .rows = 1);
        drawn(&raster, palette, &frame);
        rows += 1u;
    }
    const unsigned int left = colored_in(&raster, frame.preview, red);
    cli_check((left > 0u) && (left <= ((reds / 4u) * 3u)) && (drawn_in(&raster, over) == 0u),
              "a picture cut by the top of the rectangle draws the rest of it");

    // A PDF file opens as its pages alone in any mode, and follows its file
    static const char s_red_sheet[] = SHEET_OF("1 0 0");
    static const char s_blue_sheet[] = SHEET_OF("0 0 1");
    file_written("notes/sheet.pdf", s_red_sheet);
    EMBED_CALL(cli_preview.mode_set, CliPreviewCfg, .mode_word = "off");
    why.at = 0ULL;
    const int pdf_place = view_file_open(s_root, "notes/sheet.pdf", 40u, 120u, EMBED_NULL, &why);
    char pdf_key[NAME_MAX_LEN];
    cli_check((pdf_place >= 0) && editor_view_key(&(ViewAtCfg){.at = (unsigned int)pdf_place, .key_out = pdf_key}),
              "a PDF file opens as a view");
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(sheet_stepped(pdf_key, &frame, now_ms) &&
                  (EMBED_CALL(cli_preview.mode_get, CliPreviewCfg, .now_ms = now_ms) == CLI_PREVIEW_ALONE),
              "and shows its pages alone where the mode is off");
    drawn(&raster, palette, &frame);
    cli_check(colored_in(&raster, frame.preview, red) > 10000u, "its page draws");
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(!sheet_stepped(pdf_key, &frame, now_ms), "a file that does not change draws nothing anew");
    const ViewInput typed = {.type = VIEW_TEXT, .text = "x", .length = 1ULL};
    view_input(pdf_key, &typed);
    char sheet_path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "notes/sheet.pdf", .joined = sheet_path);
    unsigned long long sheet_size = 0ULL;
    cli_check(EMBED_CALL(view_save_table.save, ViewSaveCfg, .key = pdf_key, .full = sheet_path, .err_msg = &why) &&
                  platform_file_size(sheet_path, &sheet_size) && (sheet_size == EMBED_SIZEOF(s_red_sheet) - 1u) &&
                  !view_modified(&(ViewCfg){.key = pdf_key}),
              "text typed on its view goes nowhere, and a save leaves the file as it is");
    // a write that stops half way keeps the pages that show, and the whole file then takes their place
    file_written("notes/sheet.pdf", "%PDF-1.4\n1 0 obj << /Type");
    now_ms += CLI_PREVIEW_LOOK_MS;
    (void)sheet_stepped(pdf_key, &frame, now_ms);
    drawn(&raster, palette, &frame);
    cli_check(colored_in(&raster, frame.preview, red) > 10000u, "a file that does not read yet keeps the pages");
    file_written("notes/sheet.pdf", s_blue_sheet);
    now_ms += CLI_PREVIEW_LOOK_MS;
    cli_check(sheet_stepped(pdf_key, &frame, now_ms), "a file written anew draws anew");
    drawn(&raster, palette, &frame);
    cli_check((colored_in(&raster, frame.preview, blue) > 10000u) && (colored_in(&raster, frame.preview, red) == 0u),
              "with its new page");
    const int sheet_top = EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0);
    cli_check(EMBED_CALL(cli_preview_scroll.key, CliPreviewScrollCfg, .name = "End") &&
                  (EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0) > sheet_top) &&
                  EMBED_CALL(cli_preview_scroll.key, CliPreviewScrollCfg, .name = "Home") &&
                  (EMBED_CALL(cli_preview_scroll.top, CliPreviewScrollCfg, .delta_px = 0) == 0) &&
                  !EMBED_CALL(cli_preview_scroll.key, CliPreviewScrollCfg, .name = "Tab"),
              "the keys move its pages");

    raster.pixels = EMBED_NULL;
    EMBED_CALL(window_glyphs.free, GlyphsCfg);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
