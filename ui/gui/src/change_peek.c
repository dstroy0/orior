// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// change_peek.c: the change peek, laid out under the change's line as the editor draws it. Its head has the sentence
// over the change, and the controls from the right. Its rows are the change's lines as the store answers them. The box
// and the controls are for the press that follows.
//
// The CLI holds the key and the place of the change on display (editor/change_shown.h). Every read of the change itself
// is one pass of the store's diff
#include "change_peek.h"

#include "../../../includes/command_line/command_line_base.h"
#include "../../../includes/messages/messages.h"
#include "../../../includes/window/frame.h"
#include "../../../includes/window/panel.h"
#include "../../cli/src/editor/change_shown.h"

// The peek as last positioned: its box, empty for none, and each control's square, revert first
typedef struct
{
    Rect box;
    Rect control[GUI_CHANGE_PEEK_CONTROLS];
} ChangePeekPlaces;

static ChangePeekPlaces s_places;

typedef struct
{
    const GuiChangePeekCfg *peek;
    int pixels;
    Rect rect;
    unsigned int which;
    Color color;
    const CliChange *change;
} ChangePeekCtx;

// `pixels` of the page at the peek's scale
EMBED_INLINE int peek_scaled(const ChangePeekCtx *args)
{
    return EMBED_CALL(window_frame_pixels.scale, FramePixelsCfg, .pixels = args->pixels, .scale = args->peek->scale);
}

// the control `which` drawn in its square `rect`: revert and close by their icons, the change before and after as a
// chevron up and down
EMBED_INLINE void peek_control_draw(const ChangePeekCtx *args)
{
    const GuiChangePeekCfg *const peek = args->peek;
    const Rect square = args->rect;
    if ((args->which == GUI_CHANGE_PEEK_PREVIOUS) || (args->which == GUI_CHANGE_PEEK_NEXT))
    {
        const int half = EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = peek, .pixels = 4);
        const int middle_x = square.x + (square.width / 2);
        const int middle_y = square.y + (square.height / 2);
        const int tip = (args->which == GUI_CHANGE_PEEK_PREVIOUS) ? middle_y - (half / 2) : middle_y + (half / 2);
        const int foot = (args->which == GUI_CHANGE_PEEK_PREVIOUS) ? middle_y + (half / 2) : middle_y - (half / 2);
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = peek->raster, .x0 = middle_x - half, .y0 = foot,
                   .x1 = middle_x, .y1 = tip, .color = args->color, .clip = peek->bounds);
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = peek->raster, .x0 = middle_x, .y0 = tip,
                   .x1 = middle_x + half, .y1 = foot, .color = args->color, .clip = peek->bounds);
        return;
    }
    if (peek->icons == NULL)
    {
        return;
    }
    // the icon's side is a few page pixels at the scale, far inside what an unsigned int and an int represent
    const unsigned int side =
        (unsigned int)EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = peek, .pixels = GUI_CHANGE_PEEK_ICON);
    const RasterMask *const mask_bits = EMBED_CALL(window_icons.icon, IconsCfg, .icons = peek->icons,
                                                   .name = (args->which == GUI_CHANGE_PEEK_REVERT) ? "undo" : "close",
                                                   .size = side, .stroke = ICON_STROKE * (float)side / ICON_UNITS);
    if (mask_bits != NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = peek->raster, .mask_bits = mask_bits,
                   .x = square.x + ((square.width - (int)side) / 2), .y = square.y + ((square.height - (int)side) / 2),
                   .color = args->color, .clip = peek->bounds);
    }
}

// the line the peek is under: the change's last newer line, or the line above lines taken out
EMBED_INLINE unsigned long long peek_under(const ChangePeekCtx *args)
{
    return (args->change->now_to > args->change->now_from)
               ? (unsigned long long)args->change->now_to - 1ULL
               : (unsigned long long)EMBED_CALL(cli_document_change.marked_from, CliChangeCfg, .change = args->change);
}

void gui_change_peek_draw(const GuiChangePeekCfg *args)
{
    s_places = (ChangePeekPlaces){{0, 0, 0, 0}, {{0, 0, 0, 0}}};
    CliChange change;
    unsigned int count = 0u;
    if (!cli_change_shown_read(&change, &count))
    {
        return;
    }
    const CliChangeShown *const shown = cli_change_shown();
    const unsigned int removed = change.then_to - change.then_from;
    const unsigned int rows = removed + (change.now_to - change.now_from);
    Rect anchor;
    if ((rows == 0u) ||
        !EMBED_CALL(gui_editor_position_cell.position_rect, GuiEditorPositionCellCfg, .editor_read = args->editor_read,
                    .place = args->place, .cell = args->cell, .scale = args->scale,
                    .line = EMBED_CALL(peek_under, ChangePeekCtx, .change = &change), .col = 0ULL, .rect = &anchor))
    {
        return;
    }
    const Palette *const palette = args->palette;
    const int pad = EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = GUI_CHANGE_PEEK_PAD);
    const int head = EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = GUI_CHANGE_PEEK_HEAD);
    const int row_height = EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = GUI_CHANGE_PEEK_ROW);
    const unsigned int displayed = (rows < GUI_CHANGE_PEEK_ROWS) ? rows : GUI_CHANGE_PEEK_ROWS;
    // the rows displayed are at max GUI_CHANGE_PEEK_ROWS, far inside an int
    const int pixel_height = head + ((int)displayed * row_height);
    const int right = args->place.x + args->place.width - pad;
    // under the change's line where the bounds reach, else above it, inside the bounds
    int top = anchor.y + anchor.height;
    if (top + pixel_height > args->bounds.y + args->bounds.height)
    {
        top = anchor.y - pixel_height;
    }
    top = (top < args->bounds.y) ? args->bounds.y : top;
    const Rect box = {anchor.x, top, right - anchor.x, pixel_height};
    if ((box.width <= 0) || (box.height <= 0))
    {
        return;
    }
    s_places.box = box;
    EMBED_CALL(window_panel.box_draw, PanelCfg, .raster = args->raster, .palette = palette, .rect = box,
               .scale = args->scale);
    // the head: the sentence from the left, the controls from the right, a line under them
    const unsigned int text_size =
        (unsigned int)EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = (int)GUI_CHANGE_PEEK_TEXT_SIZE);
    const Rect head_rect = {box.x, box.y, box.width, head};
    const Rect clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = box, .other = args->bounds);
    char title[64];
    VerbaLinea title_line = {title, sizeof(title), 0ULL};
    mmgr_line_put(&title_line, "Change ");
    mmgr_line_decimal(&title_line, shown->at + 1u, 1u);
    mmgr_line_put(&title_line, " of ");
    mmgr_line_decimal(&title_line, count, 1u);
    (void)mmgr_line_finish(&title_line);
    (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                     .face = FACE_HEAD, .size = text_size, .x_f32 = (float)(box.x + pad),
                     .y =
                         EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs, .face = FACE_HEAD,
                                    .size = text_size, .top = head_rect.y, .pixel_height = head_rect.height),
                     .text = title, .length = title_line.at, .color = palette->text, .clip = clip);
    const int control = EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = GUI_CHANGE_PEEK_CONTROL);
    for (unsigned int which = GUI_CHANGE_PEEK_CLOSE; which >= GUI_CHANGE_PEEK_REVERT; which -= 1u)
    {
        // the controls are four, far inside an int
        const int x = box.x + box.width - pad - ((int)(GUI_CHANGE_PEEK_CLOSE - which + 1u) * control);
        const Rect square = {x, box.y + ((head - control) / 2), control, control};
        s_places.control[which - 1u] = square;
        EMBED_CALL(peek_control_draw, ChangePeekCtx, .peek = args, .rect = square, .which = which,
                   .color = palette->text_2);
    }
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = args->raster,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg,
                                  .one = (Rect){box.x, box.y + head - 1, box.width, 1}, .other = clip),
               .color = palette->widget_line);
    // The change's lines, a sign then the text, as many as the box shows. The older lines come first, read off the file
    // as the last commit has it. Then the newer lines come, read off the text
    const unsigned int code_size =
        (unsigned int)EMBED_CALL(peek_scaled, ChangePeekCtx, .peek = args, .pixels = (int)GUI_CODE_SIZE);
    for (unsigned int at = 0u; at < displayed; at += 1u)
    {
        const int is_removed = at < removed;
        unsigned short units[GUI_CHANGE_PEEK_LINE_UNITS];
        unsigned long long units_count = 0ULL;
        if (is_removed)
        {
            (void)EMBED_CALL(document_line.head_line_units, DocumentLineUnitsCfg, .key = shown->key,
                             .line = change.then_from + at, .count = &units_count, .dst = units,
                             .capacity = GUI_CHANGE_PEEK_LINE_UNITS);
        }
        else
        {
            (void)EMBED_CALL(document_line.line_units, DocumentLineUnitsCfg, .key = shown->key,
                             .line = change.now_from + (at - removed), .count = &units_count, .dst = units,
                             .capacity = GUI_CHANGE_PEEK_LINE_UNITS);
        }
        // the row's place is below GUI_CHANGE_PEEK_ROWS, far inside an int
        const int row_y = box.y + head + ((int)at * row_height);
        const int baseline = EMBED_CALL(glyphs_face.baseline, GlyphsFaceCfg, .glyphs_read = args->glyphs,
                                        .face = FACE_CODE, .size = code_size, .top = row_y, .pixel_height = row_height);
        const Color color = is_removed ? palette->mark[0] : palette->mark[1];
        const float after_sign =
            EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                       .face = FACE_CODE_BOLD, .size = code_size, .x_f32 = (float)(box.x + pad), .y = baseline,
                       .text = is_removed ? "-" : "+", .length = 1ULL, .color = color, .clip = clip);
        char text[GUI_CHANGE_PEEK_LINE_BYTES];
        VerbaLinea out = {text, sizeof(text), 0ULL};
        EMBED_CALL(document_units_count.units_utf8, DocumentUnitsCountCfg, .units = units,
                   .count = (units_count < GUI_CHANGE_PEEK_LINE_UNITS) ? units_count : GUI_CHANGE_PEEK_LINE_UNITS,
                   .out = &out);
        (void)EMBED_CALL(glyphs_face_size.text_draw, GlyphsFaceSizeCfg, .raster = args->raster, .glyphs = args->glyphs,
                         .face = FACE_CODE, .size = code_size, .x_f32 = after_sign + args->cell, .y = baseline,
                         .text = text, .length = out.at, .color = color, .clip = clip);
    }
}

int gui_change_peek_hit(const GuiChangePeekCfg *args)
{
    // a change closed since the last place of the box leaves no box to press
    if ((cli_change_shown()->at == CLI_CHANGE_NONE) ||
        !EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_places.box, .x = args->x, .y = args->y))
    {
        return 0;
    }
    *args->action_out = GUI_CHANGE_PEEK_BOX;
    for (unsigned int at = 0u; at < GUI_CHANGE_PEEK_CONTROLS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = s_places.control[at], .x = args->x,
                       .y = args->y))
        {
            *args->action_out = GUI_CHANGE_PEEK_REVERT + at;
        }
    }
    return 1;
}

Rect gui_change_peek_box(const GuiChangePeekCfg *args)
{
    (void)args;
    return s_places.box;
}

int gui_change_peek_key(const GuiChangePeekCfg *args)
{
    if ((cli_change_shown()->at == CLI_CHANGE_NONE) ||
        !cellul.eq(&(CatenaFinitaCfg){.src = args->name, .other = "Escape", .cap = 16ULL}))
    {
        return 0;
    }
    cli_change_shown_close();
    return 1;
}

int gui_change_peek_settled(const GuiChangePeekCfg *args)
{
    (void)args;
    return (cli_change_shown()->at == CLI_CHANGE_NONE) ||
           (clock_milliseconds() >= cli_change_shown()->shown_ms + GUI_CHANGE_PEEK_SETTLE_MS);
}
