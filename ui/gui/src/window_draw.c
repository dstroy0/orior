// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_draw.c: the draw of the view of the main window (window_draw.h)
#include "window_draw.h"
#include "gui_chrome.h"
#include "window_bars.h"
#include "window_frame.h"
#include "window_hits.h"

// The panels over the editor drawn inside the work's inside. The hover goes under its word, and nothing shows where
// the word's line left the rows. The completion goes under the prefix's first cell, and the signature over the
// cursor's row
EMBED_INLINE void window_panels_draw(const GuiWindowCtx *args)
{
    const GuiRename *const symbol_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_SYMBOL);
    const GuiRename *const remote_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_REMOTE);
    const GuiRename *const words_box = EMBED_CALL(gui_rename.state, GuiRenameCfg, .box = GUI_RENAME_WORDS);
    const WindowFrame *const frame = &args->window_read->frame;
    const unsigned int size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                       .pixels = GUI_CODE_SIZE, .scale = frame->scale);
    const float cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = size);
    Rect anchor;
    const HoverPanel *const hover = EMBED_CALL(gui_hover.shown, GuiHoverCfg);
    EMBED_CALL(gui_hover.box_clear, GuiHoverCfg);
    if ((hover != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .place = frame->editor,
                   .cell = cell, .scale = frame->scale, .line = hover->line, .col = hover->from, .rect = &anchor))
    {
        EMBED_CALL(gui_hover_raster.draw, GuiHoverRasterCfg, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    const CompletionPanel *const completions = EMBED_CALL(gui_suggest.shown, GuiSuggestCfg);
    EMBED_CALL(gui_suggest.box_clear, GuiSuggestCfg);
    if ((completions != NULL) && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                            .place = frame->editor, .cell = cell, .scale = frame->scale,
                                            .line = completions->line, .col = completions->from, .rect = &anchor))
    {
        EMBED_CALL(gui_suggest_raster.draw, GuiSuggestRasterCfg, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    EMBED_CALL(gui_signature.box_clear, GuiSignatureCfg);
    if ((EMBED_CALL(gui_signature.shown, GuiSignatureCfg) != NULL) &&
        (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .place = frame->editor,
                   .cell = cell, .scale = frame->scale,
                   .line = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line,
                   .col = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.col, .rect = &anchor))
    {
        EMBED_CALL(gui_signature_raster.draw, GuiSignatureRasterCfg, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    // the rename box over the name's cell, where the name's line is among the rows
    if (symbol_box->open && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                       .place = frame->editor, .cell = cell, .scale = frame->scale,
                                       .line = symbol_box->from.line, .col = symbol_box->from.col, .rect = &anchor))
    {
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .box = GUI_RENAME_SYMBOL, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    // The box of the far tree at the top of the work, a quarter of its width in. Its line is as tall as a line of code
    if (remote_box->open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .box = GUI_RENAME_REMOTE, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = top, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    // the box of a command's words where the far tree's box goes
    if (words_box->open)
    {
        const int line =
            EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = GUI_CODE_LINE, .scale = frame->scale);
        const Rect top = {frame->inside.x + (frame->inside.width / 4), frame->inside.y + line, 0, line};
        EMBED_CALL(gui_rename.draw, GuiRenameCfg, .box = GUI_RENAME_WORDS, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = top, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    // the quick open over every part, near the top of the work
    EMBED_CALL(gui_quick.draw, GuiQuickCfg, .raster = args->window_read->raster, .palette = args->window_read->palette,
               .frame = frame, .pointed = -1);
}

// The view drawn: the editor with the map beside it, and the side where one is on display. Each goes on the ground
// where the base put it, and the panels go over them. `key` is the key of the view on display, and `name` the key of
// the second split's view
void window_view_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const Palette *const palette = args->window_read->palette;
    Raster *const raster = args->window_read->raster;
    // The view over the editor drawn in its place, else the editor. The displayed file's diagnostics get a line under
    // them on the rows drawn, and the map goes beside it
    const Work *const work = EMBED_CALL(window_work_read, GuiWindowCtx, .window_read = args->window_read);
    if (EMBED_CALL(window_work.is_open, WorkCfg, .work_read = work))
    {
        EMBED_CALL(window_work.draw, WorkCfg, .work_read = work, .frame = frame, .raster = raster, .palette = palette);
    }
    else
    {
        // the token names' colors retained for the editor's text and the map, read again only where the names change
        EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .palette = palette);
        EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .raster = raster, .palette = palette,
                   .place = frame->editor,
                   .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                   .radius = frame->radius, .scale = frame->scale, .key = args->key);
        // the second split's view in its half, with no caret and no scrollbars
        if (EMBED_CALL(gui_editor_table.state, GuiEditorCfg, .split = GUI_EDITOR_SECOND)->frame != NULL)
        {
            EMBED_CALL(gui_editor_palette.colors_retain, GuiEditorPaletteCfg, .split = GUI_EDITOR_SECOND,
                       .palette = palette);
            EMBED_CALL(gui_editor_position_scale.draw, GuiEditorPositionScaleCfg, .split = GUI_EDITOR_SECOND,
                       .raster = raster, .palette = palette, .place = frame->split,
                       .notch = (frame->controls_pane_share > 0) ? frame->controls_pane : (Rect){0, 0, 0, 0},
                       .radius = frame->radius, .scale = frame->scale, .key = args->name);
        }
        const unsigned int code_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_problems_path_raster.underlined, GuiProblemsPathRasterCfg, .raster = raster, .palette = palette,
                   .place = frame->editor,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = code_size),
                   .scale = frame->scale);
        EMBED_CALL(gui_minimap_position.draw, GuiMinimapPositionCfg, .raster = raster, .palette = palette,
                   .place = frame->map_whole, .clip = frame->map, .scale = frame->scale,
                   .on_screen = EMBED_CALL(window_on_screen, GuiWindowCtx, .window_read = args->window_read));
        // the editor's scrollbars, down its right side and across its foot, each where the view is on the grid
        for (int across = 0; across <= 1; across += 1)
        {
            unsigned long long total = 0ULL;
            unsigned long long displayed = 0ULL;
            unsigned long long first = 0ULL;
            EMBED_CALL(window_editor_bar_numbers, GuiWindowCtx, .window_read = args->window_read, .on = across,
                       .total_out = &total, .displayed_out = &displayed, .first_out = &first);
            EMBED_CALL(window_bars.draw, WindowBarsCfg, .bar = across ? WINDOW_BARS_ACROSS : WINDOW_BARS_DOWN,
                       .raster = raster, .palette = palette, .total = total, .displayed = displayed, .first = first);
        }
    }
    // the preview beside the text or over the editor's rectangle, as its mode positions the frame
    EMBED_CALL(gui_preview.draw, GuiPreviewCfg, .raster = raster, .palette = palette, .frame = frame);
    // The tabs row's scrollbar hangs over the editor's top while the row holds more tabs than it shows. It is
    // only while the row is whole
    if (frame->tabs_share >= FIXED_ONE)
    {
        unsigned long long whole = 0ULL;
        unsigned long long width = 0ULL;
        unsigned long long left = 0ULL;
        EMBED_CALL(window_tabs_bar_numbers, GuiWindowCtx, .window_read = args->window_read, .total_out = &whole,
                   .displayed_out = &width, .first_out = &left);
        // the band the row grows down by takes the row's own ground, as the page's row does
        if (EMBED_CALL(window_scrollbar.needed, ScrollbarCfg, .total = whole, .displayed = width))
        {
            EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = raster,
                       .rect = EMBED_CALL(window_bars.rect, WindowBarsCfg, .bar = WINDOW_BARS_TABS),
                       .color = palette->surface);
        }
        EMBED_CALL(window_bars.draw, WindowBarsCfg, .bar = WINDOW_BARS_TABS, .raster = raster, .palette = palette,
                   .total = whole, .displayed = width, .first = left);
    }
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = frame->side) &&
        (gui_chrome_record.state()->side_menu.panes->displayed >= 0))
    {
        // the tool displayed is among the tools; its pane drawn where it is as it slides, the side its rectangle moved
        // by its way gone
        const Tool *const tool = EMBED_CALL(window_tool, GuiWindowCtx, .window_read = args->window_read);
        WindowFrame slid = *frame;
        slid.side = frame->side_pane;
        EMBED_CALL(gui_pane.draw, GuiPaneCfg,
                   .table = EMBED_CALL(window_pane_table, GuiWindowCtx, .window_read = args->window_read),
                   .pane_number = EMBED_CALL(window_pane_number, GuiWindowCtx, .window_read = args->window_read),
                   .frame = &slid, .raster = raster, .palette = palette, .title = command_line_message(tool->label),
                   .tree = (args->window_read->title != NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // the Definitions pane in its column at the right, where the column shows
    const GuiPaneTable *const definitions =
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window_read);
    if (definitions != NULL)
    {
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = definitions, .pane_number = GUI_PANE_DEFINITIONS, .frame = frame,
                   .raster = raster, .palette = palette, .title = command_line_message("tool.definitions"),
                   .tree = (args->window_read->title != NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // the pane of the tool docked at the right, in the side at the right
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window_read);
    if (right != NULL)
    {
        // the tool at the right is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = right,
                   .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = args->window_read),
                   .frame = frame, .raster = raster, .palette = palette,
                   .title =
                       command_line_message(cli_view_tools[gui_chrome_record.state()->side_menu.panes->right].label),
                   .tree = (args->window_read->title != NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // The panel drawn where it is as it arrives, its rectangle and its views' moved down by its way left. It is the
    // footer tool's pane where one is in it, else the terminal
    WindowFrame arriving = *frame;
    arriving.terminal = frame->terminal_drawn;
    arriving.terminal_views = frame->terminal_views_drawn;
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window_read);
    if (foot != NULL)
    {
        // the footer tool is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = foot,
                   .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = args->window_read),
                   .frame = &arriving, .raster = raster, .palette = palette,
                   .title =
                       command_line_message(cli_view_tools[gui_chrome_record.state()->side_menu.panes->foot].label),
                   .tree = (args->window_read->title != NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    else
    {
        EMBED_CALL(gui_terminal.draw, GuiTerminalCfg, .frame = &arriving, .raster = raster, .palette = palette);
    }
    // the change peek over the editor, under the lines of the change the CLI shows
    {
        const unsigned int peek_size = (unsigned int)EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg,
                                                                .pixels = GUI_CODE_SIZE, .scale = frame->scale);
        EMBED_CALL(gui_change_peek.draw, GuiChangePeekCfg, .raster = raster, .palette = palette, .place = frame->editor,
                   .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = peek_size),
                   .scale = frame->scale);
        // the reference peek over the editor, under the line it opened on
        EMBED_CALL(gui_reference_peek.draw, GuiReferencePeekCfg, .raster = raster, .palette = palette,
                   .place = frame->editor, .bounds = frame->inside,
                   .cell = EMBED_CALL(glyphs_face_character.cell, GlyphsFaceLetterCfg, .size = peek_size),
                   .scale = frame->scale, .key = args->key);
    }
    window_panels_draw(args);
}
