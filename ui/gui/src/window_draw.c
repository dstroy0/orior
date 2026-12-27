// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// window_draw.c: the draw of the main window (window_draw.h)
#include "window_draw.h"
#include "gui_chrome.h"
#include "gui_preferences.h"
#include "gui_work.h"
#include "window_bars.h"
#include "window_frame.h"
#include "window_hits.h"
#include "wordmark.h"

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
    if ((hover != EMBED_NULL) &&
        EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .place = frame->editor,
                   .cell = cell, .scale = frame->scale, .line = hover->line, .col = hover->from, .rect = &anchor))
    {
        EMBED_CALL(gui_hover_raster.draw, GuiHoverRasterCfg, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    const CompletionPanel *const completions = EMBED_CALL(gui_suggest.shown, GuiSuggestCfg);
    EMBED_CALL(gui_suggest.box_clear, GuiSuggestCfg);
    if ((completions != EMBED_NULL) && EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg,
                                                  .place = frame->editor, .cell = cell, .scale = frame->scale,
                                                  .line = completions->line, .col = completions->from, .rect = &anchor))
    {
        EMBED_CALL(gui_suggest_raster.draw, GuiSuggestRasterCfg, .raster = args->window_read->raster,
                   .palette = args->window_read->palette, .anchor = anchor, .bounds = frame->inside,
                   .scale = frame->scale);
    }
    EMBED_CALL(gui_signature.box_clear, GuiSignatureCfg);
    if ((EMBED_CALL(gui_signature.shown, GuiSignatureCfg) != EMBED_NULL) &&
        (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL) &&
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
    const Work *const work = gui_work.here();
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
        if (EMBED_CALL(gui_editor_table.state, GuiEditorCfg, .split = GUI_EDITOR_SECOND)->frame != EMBED_NULL)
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
                   .tree = (args->window_read->title != EMBED_NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // the Definitions pane in its column at the right, where the column shows
    const GuiPaneTable *const definitions =
        EMBED_CALL(window_definitions_table, GuiWindowCtx, .window_read = args->window_read);
    if (definitions != EMBED_NULL)
    {
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = definitions, .pane_number = GUI_PANE_DEFINITIONS, .frame = frame,
                   .raster = raster, .palette = palette, .title = command_line_message("tool.definitions"),
                   .tree = (args->window_read->title != EMBED_NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // the pane of the tool docked at the right, in the side at the right
    const GuiPaneTable *const right = EMBED_CALL(window_right_table, GuiWindowCtx, .window_read = args->window_read);
    if (right != EMBED_NULL)
    {
        // the tool at the right is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = right,
                   .pane_number = EMBED_CALL(window_right_pane_number, GuiWindowCtx, .window_read = args->window_read),
                   .frame = frame, .raster = raster, .palette = palette,
                   .title =
                       command_line_message(cli_view_tools[gui_chrome_record.state()->side_menu.panes->right].label),
                   .tree = (args->window_read->title != EMBED_NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL)
                                      ? EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame->cursor.line
                                      : 0ULL);
    }
    // The panel drawn where it is as it arrives, its rectangle and its views' moved down by its way left. It is the
    // footer tool's pane where one is in it, else the terminal
    WindowFrame arriving = *frame;
    arriving.terminal = frame->terminal_drawn;
    arriving.terminal_views = frame->terminal_views_drawn;
    const GuiPaneTable *const foot = EMBED_CALL(window_foot_table, GuiWindowCtx, .window_read = args->window_read);
    if (foot != EMBED_NULL)
    {
        // the footer tool is among the tools
        EMBED_CALL(gui_pane.draw, GuiPaneCfg, .table = foot,
                   .pane_number = EMBED_CALL(window_foot_pane_number, GuiWindowCtx, .window_read = args->window_read),
                   .frame = &arriving, .raster = raster, .palette = palette,
                   .title =
                       command_line_message(cli_view_tools[gui_chrome_record.state()->side_menu.panes->foot].label),
                   .tree = (args->window_read->title != EMBED_NULL) ? args->window_read->title : "",
                   .cursor_line = (EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->frame != EMBED_NULL)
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

void window_base_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const Palette *const palette = args->window_read->palette;
    Raster *const raster = args->window_read->raster;
    const unsigned long long now_ms = args->time_ms;
    const int view_displayed = !EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists;
    // The base: the lattice, the glass sheet about the work, the grounds of the work's parts and the panes that slid
    // in. While the large name is there, the view does not draw and the lattice shows through the work
    const int based_anew = EMBED_CALL(gui_chrome.ground, WindowChromeCfg, .frame_read = frame, .palette = palette,
                                      .raster = raster, .work_hidden = !view_displayed, .time_ms = now_ms);
    // the theme's image over the editor's ground, where the base drew anew and the view shows
    if (view_displayed && based_anew)
    {
        EMBED_CALL(window_theme_image_draw, GuiWindowCtx, .window_read = args->window_read);
    }
    // the base of a whole frame kept, and the corners of the panes rounded on the glass table
    EMBED_CALL(gui_chrome.panes, WindowChromeCfg, .frame_read = frame, .palette = palette, .raster = raster,
               .time_ms = now_ms);
}

int window_parts_draw(const GuiWindowCtx *args)
{
    const WindowFrame *const frame = &args->window_read->frame;
    const Palette *const palette = args->window_read->palette;
    Raster *const raster = args->window_read->raster;
    const unsigned long long now_ms = args->time_ms;
    const int view_displayed = !EMBED_CALL(wordmark_still_table.state, WordmarkStillCfg)->exists;
    // a frame with a clip draws again only the frame's changes, and the caret and the circle are as they were outside
    // it
    const Rect clip = raster->clip;
    const int clipped = (clip.width > 0) && (clip.height > 0);
    int caret_drawn = 0;
    // The work's outline, the strip, the bar with its title and tools, the controls and the status bar. While
    // Preferences' window holds the focus, the signal is on its sheet's outline and the work's head and left take the
    // right's line
    const WindowStatus status = EMBED_CALL(window_status_read, GuiWindowCtx, .window_read = args->window_read);
    EMBED_CALL(gui_chrome.parts, WindowChromeCfg, .frame_read = frame, .palette = palette, .raster = raster,
               .title = args->window_read->title, .top_tools = args->top_tools,
               .marked = ((notices_waiting() != 0u) || notice_displayed(&(NoticesCfg){.text_out = EMBED_NULL}))
                             ? TOP_MENU_TOOL_NOTIFICATIONS
                             : TOP_MENU_TOOL_NONE,
               .focused = !(gui_preferences_record.state()->preferences.displayed &&
                            gui_preferences_record.state()->preferences.focused),
               .status = &status, .work_hidden = !view_displayed, .time_ms = now_ms);
    EMBED_CALL(gui_reader_bar.draw, GuiReaderBarCfg, .frame = frame, .raster = raster, .palette = palette,
               .pointed = args->window_read->reader_bar_pointed);
    EMBED_CALL(gui_chrome_menubar.titles_draw, WindowMenubarGlyphsFrameCfg, .raster = raster, .palette = palette,
               .frame = frame);
    // the large name as it is or goes, the funnel over the whole window, and the eye over the bar and the side_menu
    EMBED_CALL(wordmark_frame.draw, WordmarkFrameCfg, .raster = raster, .palette = palette, .frame = frame,
               .now_ms = now_ms);
    EMBED_CALL(wordmark_frame.logo_draw, WordmarkFrameCfg, .raster = raster, .palette = palette, .frame = frame,
               .now_ms = now_ms);
    // the menus open go over every part, and the tip over them
    EMBED_CALL(gui_chrome_menubar.menus_draw, WindowMenubarGlyphsFrameCfg, .raster = raster, .palette = palette,
               .frame = frame);
    // the frame's size is pixels, well inside an int
    EMBED_CALL(tip_raster.draw, TipRasterCfg, .raster = raster, .palette = palette,
               .bounds = (Rect){0, 0, (int)frame->width, (int)frame->height}, .scale = frame->scale);
    // The caret last, at the ink its blink is at, where no panel or menu lies over it. It draws over the frame whole,
    // and its blink's flips draw it again alone. No caret shows while the view does not draw
    const Rect caret =
        EMBED_CALL(gui_editor_position.caret_rect, GuiEditorPositionCfg, .place = frame->editor, .scale = frame->scale);
    // A clipped frame draws the caret only where the clip holds the caret and the caret drawn last. The caret writes
    // its pixels itself and saves those under it, and outside the clip it is as it was
    const Rect caret_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = caret, .other = clip);
    const Rect drawn = EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->caret_rect;
    const Rect drawn_in = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = drawn, .other = clip);
    const int caret_held = (caret_in.width == caret.width) && (caret_in.height == caret.height);
    const int drawn_held = !EMBED_CALL(gui_editor_table.state, GuiEditorCfg)->caret_saved ||
                           ((drawn_in.width == drawn.width) && (drawn_in.height == drawn.height));
    const int caret_reached = !clipped || (caret_held && drawn_held);
    if (caret_reached && view_displayed && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = caret) &&
        !EMBED_CALL(window_caret_cover, GuiWindowCtx, .window_read = args->window_read, .caret = caret))
    {
        (void)EMBED_CALL(gui_editor_raster.caret_draw, GuiEditorRasterCfg, .raster = raster, .palette = palette,
                         .caret = caret);
        caret_drawn = 1;
    }
    else if (!clipped)
    {
        EMBED_CALL(gui_editor_set.caret_dropped, GuiEditorSetCfg);
    }
    // The busy circle over all of it, the pixels under it saved for its stages' steps. A clipped frame draws it only
    // where the clip holds it
    if (!clipped ||
        !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg,
                    .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                       .one = EMBED_CALL(window_busy.state, BusyCfg)->under_rect, .other = clip)))
    {
        EMBED_CALL(busy_frame.draw, BusyFrameCfg, .now_ms = clock_milliseconds(), .raster = raster, .palette = palette,
                   .frame = frame);
    }
    return caret_drawn;
}
