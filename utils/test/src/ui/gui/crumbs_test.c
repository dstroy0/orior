// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// crumbs_test.c: the check of the status bar's crumbs. A view on src/code/a.py has its cursor inside a method. The bar
// places the folders, the file and the declarations around the cursor, in that order, with the CLI's texts. Their
// rectangles are in the order of x. A press finds the crumb under it, and none in a gap. A short row leaves out the
// crumbs that do not fit whole.
//
// A folder's crumb lists its entries, and each opens its path. A declaration's crumb lists its neighbors, and each goes
// to its line. With the setting off the bar places nothing
#include "../../../../../includes/program/command_line/commands.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/frame.h"
#include "../../../../../ui/gui/src/crumbs.h"
#include "../cli/cli_check.h"

// The row `at` of the part's own rows. Its label, command and args go into `text`, with the three pointers into it. The
// text has room for LABEL_MAX_LEN, LABEL_MAX_LEN and PATH_MAX_LEN. 1, or 0 past the rows
static int own_row(unsigned int at, CommandLineItem *item, char *text)
{
    if (!menus_own_read(&(MenusCfg){.at = at, .item = item}))
    {
        return 0;
    }
    char *const label = text;
    char *const command = text + LABEL_MAX_LEN;
    char *const args = command + LABEL_MAX_LEN;
    VerbaLinea label_line = {label, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&label_line, (item->label != EMBED_NULL) ? item->label : "");
    (void)mmgr_line_finish(&label_line);
    VerbaLinea command_line = {command, LABEL_MAX_LEN, 0ULL};
    mmgr_line_put(&command_line, (item->command != EMBED_NULL) ? item->command : "");
    (void)mmgr_line_finish(&command_line);
    VerbaLinea args_line = {args, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&args_line, (item->args != EMBED_NULL) ? item->args : "");
    (void)mmgr_line_finish(&args_line);
    item->label = label;
    item->command = command;
    item->args = args;
    return 1;
}
#define OWN_ROW_TEXT (2u * LABEL_MAX_LEN + PATH_MAX_LEN)

static const char s_key[] = "crumbs_check";
static const char s_path[] = "src/code/a.py";
static const char s_text[] = "import os\n"
                             "\n"
                             "class Box:\n"
                             "    def put(self):\n"
                             "        return 1\n"
                             "\n"
                             "    def take(self):\n"
                             "        return 2\n";

// the file `relative` of the tree at `root` written with `text`
static void file_written(const char *root, const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = root, .relative = relative, .joined = path);
    cli_check(EMBED_CALL(query_path_bytes_size_internal.file_write, QueryPathBytesSizeCtx, .path = path, .bytes = text,
                         .size = cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})),
              relative);
}

// the crumb `at` is of `type` and reads `text`
static int crumb_is(unsigned int at, unsigned int type, const char *text)
{
    CliCrumbRow row;
    return EMBED_CALL(cli_crumbs.row, CliCrumbsCfg, .at = at, .row = &row) && (row.type == type) &&
           (row.length == cellul.len(&(CatenaFinitaCfg){.src = text, .cap = POOL_BYTES})) &&
           (memor.cmp(&(MemoriaCfg){.src = row.text, .other = text, .bytes = row.length}) == 0);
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
    if (!EMBED_CALL(window_glyphs.init, GlyphsCfg, .faces = window_glyph_faces(), .err_msg = &why))
    {
        (void)mmgr_line_finish(&why);
        cli_check(0, error_text);
        return cli_on_check();
    }
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    static char s_root[PATH_MAX_LEN];
    cli_check_folder("crumbs_tree", s_root);
    char folder[PATH_MAX_LEN];
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "src", .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    EMBED_CALL(root_internal.full, JupyterRootCtx, .root = s_root, .relative = "src/code", .joined = folder);
    (void)EMBED_CALL(query_folder_context_internal.folder_init, QueryFolderContextCtx, .folder = folder);
    file_written(s_root, s_path, s_text);
    file_written(s_root, "src/code/b.py", "x = 1\n");

    EditorShape shape;
    cli_check(EMBED_CALL(document_text.store, DocumentTextCfg, .key = s_key, .text = s_text,
                         .size = EMBED_SIZEOF(s_text) - 1u, .shape = &shape),
              "the text is stored");
    EMBED_CALL(cli_crumbs.begin, CliCrumbsCfg, .entries = EMBED_NULL);
    EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .key = s_key, .path = s_path, .line = 4ULL);
    cli_check(EMBED_CALL(cli_crumbs.rows, CliCrumbsCfg, .at = 0u) == 5u, "five crumbs are");
    cli_check(crumb_is(0u, CLI_CRUMB_FOLDER, "src") && crumb_is(1u, CLI_CRUMB_FOLDER, "code") &&
                  crumb_is(2u, CLI_CRUMB_FILE, "a.py") && crumb_is(3u, CLI_CRUMB_SYMBOL, "Box") &&
                  crumb_is(4u, CLI_CRUMB_SYMBOL, "put"),
              "the folders, the file and the declarations are in order with the CLI's texts");

    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 900u, .height = 40u),
              "the raster is taken");
    const unsigned int size =
        (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = 12, .scale = 100);
    const Rect wide = {0, 0, 900, 40};
    const float after = EMBED_CALL(gui_crumbs.draw, GuiCrumbsCfg, .raster = &raster, .palette = palette, .size = size,
                                   .x_f32 = 10.0f, .baseline = 26, .clip = wide, .scale = 100);
    cli_check((EMBED_CALL(gui_crumbs.count, GuiCrumbsCfg, .index = 0u) == 5u) && (after > 10.0f),
              "every crumb is positioned in a wide row");
    int ordered = 1;
    for (unsigned int at = 1u; at < 5u; at += 1u)
    {
        const Rect before = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = at - 1u);
        const Rect each = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = at);
        ordered = ordered && (each.x > before.x + before.width);
    }
    cli_check(ordered, "the crumbs' rectangles are in the order of x with a gap between each");
    const Rect file = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = 2u);
    unsigned int index = 99u;
    cli_check(EMBED_CALL(gui_crumbs.hit, GuiCrumbsCfg, .x = file.x + 2, .y = 20, .index_out = &index) && (index == 2u),
              "a press on the file's crumb finds it");
    const Rect folder_rect = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = 0u);
    cli_check(!EMBED_CALL(gui_crumbs.hit, GuiCrumbsCfg, .x = folder_rect.x + folder_rect.width + 2, .y = 20,
                          .index_out = &index),
              "a press in the gap after a crumb finds none");

    // a row cut short: the crumbs that fit whole, none drawn in part
    const Rect second = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = 1u);
    const Rect narrow = {0, 0, second.x + second.width + 4, 40};
    (void)EMBED_CALL(gui_crumbs.draw, GuiCrumbsCfg, .raster = EMBED_NULL, .palette = palette, .size = size,
                     .x_f32 = 10.0f, .baseline = 26, .clip = narrow, .scale = 100);
    const Rect last = EMBED_CALL(gui_crumbs.place, GuiCrumbsCfg, .index = 1u);
    cli_check((EMBED_CALL(gui_crumbs.count, GuiCrumbsCfg, .index = 0u) == 2u) &&
                  (last.x + last.width <= narrow.x + narrow.width),
              "a crumb that does not fit whole is left out");

    // what is beside a folder and a declaration
    CommandLineItem own_first;
    CommandLineItem own_second;
    char own_first_text[OWN_ROW_TEXT];
    char own_second_text[OWN_ROW_TEXT];
    cli_check(EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = 1u, .root = s_root) && (menus_own_count() == 2u) &&
                  own_row(0u, &own_first, own_first_text) && own_row(1u, &own_second, own_second_text) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.command, .cap = POOL_BYTES, .other = "file-open", .other_cap = 10u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_first.args, .cap = POOL_BYTES, .other = "src/code/a.py", .other_cap = 14u}) &&
                  cellul.eq(&(CatenaFinitaCfg){
                      .src = own_second.args, .cap = POOL_BYTES, .other = "src/code/b.py", .other_cap = 14u}),
              "a folder's crumb lists its entries, each opening its path");
    cli_check(
        EMBED_CALL(cli_crumbs.menu, CliCrumbsCfg, .at = 4u, .root = s_root) && (menus_own_count() == 2u) &&
            own_row(0u, &own_first, own_first_text) && own_row(1u, &own_second, own_second_text) &&
            cellul.eq(&(CatenaFinitaCfg){
                .src = own_first.command, .cap = POOL_BYTES, .other = "symbol-go", .other_cap = 10u}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = own_first.label, .cap = POOL_BYTES, .other = "put", .other_cap = 4u}) &&
            cellul.eq(
                &(CatenaFinitaCfg){.src = own_second.label, .cap = POOL_BYTES, .other = "take", .other_cap = 5u}) &&
            cellul.eq(&(CatenaFinitaCfg){.src = own_second.args, .cap = POOL_BYTES, .other = "6", .other_cap = 2u}),
        "a declaration's crumb lists those beside it, each going to its line");

    // the setting off: nothing positioned and the row's x unmoved
    EMBED_CALL(cli_crumbs.displayed_set, CliCrumbsCfg, .on = 0);
    const float bare = EMBED_CALL(gui_crumbs.draw, GuiCrumbsCfg, .raster = &raster, .palette = palette, .size = size,
                                  .x_f32 = 10.0f, .baseline = 26, .clip = wide, .scale = 100);
    cli_check((EMBED_CALL(gui_crumbs.count, GuiCrumbsCfg, .index = 0u) == 0u) && (bare == 10.0f) &&
                  (EMBED_CALL(cli_crumbs.rows, CliCrumbsCfg, .at = 0u) == 0u),
              "with the setting off no crumb is positioned");
    EMBED_CALL(cli_crumbs.displayed_set, CliCrumbsCfg, .on = 1);
    EMBED_CALL(cli_crumbs.read, CliCrumbsCfg, .path = EMBED_NULL);
    EMBED_CALL(editor_document.release, DocumentCfg, .key = s_key);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
