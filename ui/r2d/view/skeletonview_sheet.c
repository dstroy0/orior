// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_sheet.c: the rows and the keys of the Dopesheet of the skeleton editor, as Spine docks it under the
// viewport. The ruler of the frames stands over the room of the keys, and the names of the rows stand at its left. A
// frame of the ruler is a column, and each key stands in the middle of the column of its frame
// (skeletonview_sheet_view.c).
//
// A line joins two keys of a row of a timeline, as its curve gives it. The line is straight for linear, dotted for
// stepped, and bent for bezier
#include "skeletonview_internal.h"
#include "skeletonview_slides.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/develop/editor/view.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/input_event.h"

void skeletonview_sheet_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect sheet = laid->sheet;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int wide =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_NAMES_WIDTH);
    // Toolbar and Rows of the Dopesheet hide its bar and its foot, and its names. The Graph keeps each, but while Sync
    // is on, Rows hides the names of each half, and so their columns agree
    const int sheet_tab = args->shown->tab == R2D_SKELETON_EDITOR_DOPESHEET;
    const int synced = args->shown->view_settings[R2D_SKELETON_SETTING_SYNC];
    const int toolbar = !sheet_tab || args->shown->view_settings[R2D_SKELETON_SETTING_TOOLBAR];
    const int named = (!sheet_tab && !synced) || args->shown->view_settings[R2D_SKELETON_SETTING_ROWS];
    // the names take half of a narrow Dopesheet at most
    const int names = named ? ((sheet.width > (2 * wide)) ? wide : (sheet.width / 2)) : 0;
    const int head = toolbar ? ((sheet.height < bar) ? sheet.height : bar) : 0;
    const int ruler = (sheet.height - head < laid->row) ? (sheet.height - head) : laid->row;
    // the Graph and the Dopesheet each keep a strip at the foot for their buttons
    const int room = sheet.height - head - ruler;
    const int foot = toolbar ? ((room < bar) ? room : bar) : 0;
    const int rows = room - foot;
    laid->head = (Rect){sheet.x, sheet.y, sheet.width, head};
    laid->ruler = (Rect){sheet.x + names, sheet.y + head, sheet.width - names, ruler};
    laid->names = (Rect){sheet.x, laid->ruler.y + ruler, names, rows};
    laid->keys = (Rect){laid->ruler.x, laid->names.y, laid->ruler.width, rows};
    laid->foot = (Rect){sheet.x, laid->names.y + rows, sheet.width, foot};
    // the columns across the ruler are 2 at least, and a few thousand at most
    laid->step = (float)laid->ruler.width / arith_max_f32(args->shown->sheet_across, 1.0f);
    laid->from = args->shown->sheet_from;
}

// the row of the Dopesheet at the place `y` of the rows, from the first row on show, and the count of rows past the
// last
EMBED_INLINE unsigned int sheet_row_at(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // the place is inside the rows, and the row under it is not negative
    const unsigned int row = args->shown->sheet_first +
                             (unsigned int)((args->y - laid->names.y) / ((laid->foot_row > 0) ? laid->foot_row : 1));
    return (row < args->shown->sheet_rows) ? row : args->shown->sheet_rows;
}

// The frame and the row of the Dopesheet under the place `x`, `y`. A frame counts from the middle of the column of
// frame 0, and a row from the top of row 0
typedef struct
{
    float frame;
    float row;
} SheetPlace;

EMBED_INLINE SheetPlace sheet_place(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a place in the view and a row of the Dopesheet are far inside the places of a float
    return (SheetPlace){EMBED_CALL(skeletonview_sheet_column, SkeletonviewCtx, .laid = laid, .x = args->x) - 0.5f,
                        (float)args->shown->sheet_first +
                            ((float)(args->y - laid->names.y) / (float)((laid->foot_row > 0) ? laid->foot_row : 1))};
}

// The key of the row `at` nearest to the place `x`, within half a key and the reach of a press. R2D_SKELETONVIEW_SHEET
// where none is so near, else its number from R2D_SKELETONVIEW_KEYS
EMBED_INLINE unsigned int sheet_key_at(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonSheetRow *const row = &shown->sheet[args->at];
    const int reach =
        (EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY) / 2) +
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GRIP);
    int nearest = reach + 1;
    unsigned int found = R2D_SKELETONVIEW_SHEET;
    for (unsigned int at = row->first; at < row->first + row->keys; at += 1u)
    {
        const int x = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid,
                                 .place = r2d_skeleton_key_frames(&shown->keys[at]));
        const int apart = (x > args->x) ? (x - args->x) : (args->x - x);
        const int nearer = apart < nearest;
        nearest = nearer ? apart : nearest;
        found = nearer ? (R2D_SKELETONVIEW_KEYS + at) : found;
    }
    return found;
}

int skeletonview_sheet_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->ruler, .x = work->x, .y = work->y))
    {
        *work->index_out = R2D_SKELETONVIEW_RULER;
        return 1;
    }
    const int on_names =
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->names, .x = work->x, .y = work->y);
    const int on_keys =
        EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y);
    if (!on_names && !on_keys)
    {
        return 0;
    }
    const unsigned int row = EMBED_CALL(sheet_row_at, SkeletonviewCtx, .shown = shown, .laid = laid, .y = work->y);
    *work->index_out = R2D_SKELETONVIEW_SHEET;
    if (row == shown->sheet_rows)
    {
        return 1;
    }
    if (on_keys)
    {
        *work->index_out = EMBED_CALL(sheet_key_at, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid,
                                      .at = row, .x = work->x);
        // a key takes the press first, and an edge of a kept box takes it in the room between the keys
        if (*work->index_out == R2D_SKELETONVIEW_SHEET)
        {
            (void)EMBED_CALL(skeletonview_boxes_hit, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
        }
        return 1;
    }
    const int mark = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_INDENT) +
                     EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int marked = (shown->sheet[row].expands != 0u) && (work->x < laid->names.x + mark);
    *work->index_out = (marked ? R2D_SKELETONVIEW_MARKS : R2D_SKELETONVIEW_NAMES) + row;
    return 1;
}

// the tool of the toolbar whose timeline the row `at` shows, R2D_SKELETONVIEW_TOOLS where none has it
EMBED_INLINE unsigned int sheet_tool(const SkeletonviewCtx *args)
{
    const R2dSkeletonSheetRow *const row = &args->shown->sheet[args->at];
    const unsigned int tool = (row->kind == REDDO2D_DOPESHEET_TIMELINE)
                                  ? EMBED_CALL(reddo2d_dopesheet.tool, Reddo2dDopesheetCfg, .timeline = row->timeline)
                                  : REDDO2D_NONE;
    return (tool < R2D_SKELETONVIEW_TOOLS) ? tool : R2D_SKELETONVIEW_TOOLS;
}

// the cursor of the text of the view `key` put on the line `line`, from 1
EMBED_INLINE void sheet_cursor_put(const SkeletonviewCtx *args)
{
    const ViewInput placed = {.type = VIEW_POSITION, .row = args->line - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &placed, .err_msg = &err_msg);
}

// A press on the name of a row selects its item in the tree. The name of a timeline picks its tool too
EMBED_INLINE unsigned int sheet_name_pressed(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const unsigned int tool = EMBED_CALL(sheet_tool, SkeletonviewCtx, .shown = shown, .at = args->at);
    if (tool != R2D_SKELETONVIEW_TOOLS)
    {
        EMBED_CALL(r2d_skeleton_editor.picked, R2dSkeletonEditorCfg, .tool = tool, .axes = shown->axes);
    }
    const unsigned int answer = EMBED_CALL(skeletonview_item_held, SkeletonviewCtx, .work = args->work, .shown = shown,
                                           .laid = args->laid, .at = args->at, .line = shown->sheet[args->at].item);
    return (answer == WORK_PASSED) ? WORK_TAKEN : answer;
}

unsigned int skeletonview_sheet_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const unsigned int index = work->index;
    const SheetPlace place =
        EMBED_CALL(sheet_place, SkeletonviewCtx, .shown = shown, .laid = laid, .x = work->x, .y = work->y);
    if ((index >= R2D_SKELETONVIEW_BOX_EDGES) && (index < R2D_SKELETONVIEW_BOX_EDGES + (2u * R2D_SKELETON_SHEET_BOXES)))
    {
        (void)EMBED_CALL(r2d_skeleton_sheet.edged, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_BOX_EDGES,
                         .place = place.frame);
        return WORK_TAKEN;
    }
    if ((index < R2D_SKELETONVIEW_SHEET) || (index >= R2D_SKELETONVIEW_KEYS + shown->key_count))
    {
        return WORK_PASSED;
    }
    if (index == R2D_SKELETONVIEW_RULER)
    {
        (void)EMBED_CALL(r2d_skeleton_timeline.held, R2dSkeletonEditorCfg, .at = R2D_SKELETON_TIMELINE_SHEET,
                         .place = EMBED_CALL(skeletonview_sheet_column, SkeletonviewCtx, .laid = laid, .x = work->x),
                         .on = (work->mods & MOD_SHIFT) != 0u);
        return WORK_TAKEN;
    }
    const int control = (work->mods & MOD_CONTROL) != 0u;
    const int shift = (work->mods & MOD_SHIFT) != 0u;
    if ((index >= R2D_SKELETONVIEW_KEYS) && (work->clicks >= 2u))
    {
        return EMBED_CALL(r2d_skeleton_sheet.deleted, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (index >= R2D_SKELETONVIEW_KEYS)
    {
        // with the lock on, a press on a key selects its item, and the rows stay
        const unsigned int item = shown->keys[index - R2D_SKELETONVIEW_KEYS].item;
        const unsigned int picked = (shown->locked && !control)
                                        ? EMBED_CALL(skeletonview_item_press, SkeletonviewCtx, .work = work,
                                                     .shown = shown, .laid = laid, .line = item)
                                        : WORK_PASSED;
        const unsigned long long line = EMBED_CALL(r2d_skeleton_sheet.keyed, R2dSkeletonEditorCfg,
                                                   .at = index - R2D_SKELETONVIEW_KEYS, .adds = control && !shift);
        if (!control || shift)
        {
            (void)EMBED_CALL(r2d_skeleton_sheet.held, R2dSkeletonEditorCfg, .place = place.frame,
                             .copies = control && shift);
        }
        else
        {
            // Ctrl before a drag begins a box on top of the key, and it keeps the selection
            EMBED_CALL(r2d_skeleton_sheet.boxed, R2dSkeletonEditorCfg, .place = place.frame, .row_place = place.row,
                       .adds = 1);
        }
        if (picked == WORK_PASSED)
        {
            EMBED_CALL(sheet_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        }
        return WORK_CURSOR;
    }
    if ((index >= R2D_SKELETONVIEW_MARKS) && (index < R2D_SKELETONVIEW_MARKS + shown->sheet_rows))
    {
        EMBED_CALL(r2d_skeleton_sheet.expanded, R2dSkeletonEditorCfg, .at = index - R2D_SKELETONVIEW_MARKS);
        return WORK_TAKEN;
    }
    if ((index >= R2D_SKELETONVIEW_NAMES) && (index < R2D_SKELETONVIEW_NAMES + shown->sheet_rows))
    {
        return EMBED_CALL(sheet_name_pressed, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid,
                          .at = index - R2D_SKELETONVIEW_NAMES);
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        EMBED_CALL(r2d_skeleton_sheet.boxed, R2dSkeletonEditorCfg, .place = place.frame, .row_place = place.row,
                   .adds = control);
        const int jumps = !control && shown->view_settings[R2D_SKELETON_SETTING_SHEET_FRAME];
        skeletonview_click_held(&(SkeletonviewCtx){.work = work}, jumps ? SKELETONVIEW_CLICK_SHEET : 0u);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_sheet_swept(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SheetPlace place =
        EMBED_CALL(sheet_place, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .x = work->x, .y = work->y);
    const int written = EMBED_CALL(
        r2d_skeleton_sheet.swept, R2dSkeletonEditorCfg, .place = place.frame, .row_place = place.row,
        .free = (work->mods & MOD_SHIFT) != 0u, .carries = (work->mods & (MOD_ALT | MOD_CONTROL)) == MOD_ALT,
        .offsets = (work->mods & (MOD_ALT | MOD_CONTROL)) == (MOD_ALT | MOD_CONTROL), .now_ms = clock_milliseconds());
    // the window takes the view anew after a move of a box. Thus it draws the box again
    return written ? WORK_EDITED : (args->shown->boxing ? WORK_CURSOR : WORK_PASSED);
}

// The line from the key `at` to the next key of its row, in the middle of the row `rect`. It is straight for linear,
// dotted for stepped, and bent up for bezier. The line of a selected key has the signal color
EMBED_INLINE void sheet_curve_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonSheetKey *const keys = args->shown->keys;
    const Color color = (keys[args->at].selected != 0u) ? palette->signal : palette->text_2;
    const int half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY) / 2;
    const int from = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid,
                                .place = r2d_skeleton_key_frames(&keys[args->at])) +
                     half;
    const int to = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid,
                              .place = r2d_skeleton_key_frames(&keys[args->at + 1u])) -
                   half;
    const int y = args->rect.y + (args->rect.height / 2);
    const Rect clip = args->laid->keys;
    if (to <= from)
    {
        return;
    }
    // the line goes no further than the room of the keys at either side
    const int left = (from > clip.x) ? from : clip.x;
    const int right = (to < clip.x + clip.width) ? to : (clip.x + clip.width);
    if (keys[args->at].curve == REDDO2D_CURVE_STEPPED)
    {
        for (int x = from + ((left > from) ? (((left - from) + 2) / 3 * 3) : 0); x < right; x += 3)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, y, 1, 1}, .color = color);
        }
        return;
    }
    if (keys[args->at].curve != REDDO2D_CURVE_BEZIER)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){left, y, right - left, 1},
                   .color = color);
        return;
    }
    // the bend is a parabola over eight lines, as high as a third of the row
    const float rise = (float)args->rect.height / 3.0f;
    int x0 = from;
    int y0 = y;
    for (unsigned int part = 1u; part <= 8u; part += 1u)
    {
        const float share = (float)part / 8.0f;
        // a place inside the row is a few thousand pixels, far inside an int
        const int x1 = from + (int)arith_round_f32(share * (float)(to - from));
        const int y1 = y - (int)arith_round_f32(4.0f * rise * share * (1.0f - share));
        EMBED_CALL(raster_color_x_0.line, RasterColorX0Cfg, .raster = work->raster, .x0 = x0, .y0 = y0, .x1 = x1,
                   .y1 = y1, .color = color, .clip = clip);
        x0 = x1;
        y0 = y1;
    }
}

// The name of the row `at` in `rect`: the mark of a record that can expand, down for an expanded one, then its icon and
// its name. A timeline steps in and stands in the second text color
EMBED_INLINE void sheet_name_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonSheetRow *const row = &args->shown->sheet[args->at];
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_INDENT);
    const int timeline = row->kind == REDDO2D_DOPESHEET_TIMELINE;
    if (row->expands != 0u)
    {
        // an icon's side is far inside an int and stays positive at any scale
        const unsigned int icon = (unsigned int)indent;
        const RasterMask *const mask_bits =
            (EMBED_CALL(window_icons.ready, IconsCfg))
                ? EMBED_CALL(window_icons.icon, IconsCfg, .name = (row->expanded != 0u) ? "down" : "chevron",
                             .size = icon, .stroke = ICON_STROKE * (float)icon / ICON_UNITS)
                : NULL;
        if (mask_bits != NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                       .x = args->rect.x + (pad / 2), .y = args->rect.y + ((args->rect.height - indent) / 2),
                       .color = palette->text_2, .clip = args->laid->names);
        }
    }
    const int depth = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? 0 : (timeline ? 2 : 1);
    const SkeletonviewCtx icon = {
        .work = work, .shown = args->shown, .rect = args->rect, .x = args->rect.x + (pad / 2) + (depth * indent)};
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = args->rect,
               .x = skeletonview_item_icon_draw(&icon, row->target, row->type), .text = row->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}),
               .color = timeline ? palette->text_2 : palette->text);
}

// The square of `pixels` a side round the place `x` of the keys, in the middle of `rect`, in the color `color`
EMBED_INLINE void sheet_square_draw(const SkeletonviewCtx *args)
{
    const int side = args->pixels;
    const Rect square = {args->x - (side / 2), args->rect.y + ((args->rect.height - side) / 2), side, side};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = args->work,
               .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = square, .other = args->laid->keys),
               .color = args->color);
}

// The keys of the row `at` in `rect`, each a square in the column of its frame, after the lines of a timeline's curves.
// The type of a key gives its color, and a selected key has a ring of the signal color round it
EMBED_INLINE void sheet_keys_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonSheetRow *const row = &shown->sheet[args->at];
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_KEY);
    const unsigned int last = row->first + row->keys;
    for (unsigned int at = row->first; at + 1u < last; at += 1u)
    {
        if (shown->keys[at].joins == 0u)
        {
            continue;
        }
        EMBED_CALL(sheet_curve_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid, .at = at,
                   .rect = args->rect);
    }
    for (unsigned int at = row->first; at < last; at += 1u)
    {
        const R2dSkeletonSheetKey *const key = &shown->keys[at];
        const int x = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = args->laid,
                                 .place = r2d_skeleton_key_frames(key));
        const Color color = skeletonview_key_color(palette, key->type);
        if (key->selected != 0u)
        {
            // the ground between the ring and the key keeps the two apart, as the ring can have the color of the key
            EMBED_CALL(sheet_square_draw, SkeletonviewCtx, .work = work, .laid = args->laid, .rect = args->rect, .x = x,
                       .pixels = side + 6, .color = palette->signal);
            EMBED_CALL(sheet_square_draw, SkeletonviewCtx, .work = work, .laid = args->laid, .rect = args->rect, .x = x,
                       .pixels = side + 2, .color = palette->well);
        }
        EMBED_CALL(sheet_square_draw, SkeletonviewCtx, .work = work, .laid = args->laid, .rect = args->rect, .x = x,
                   .pixels = side, .color = color);
    }
}

// The box of a drag in the room of the keys, as an outline of the link color from its corners
EMBED_INLINE void sheet_box_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const float *const box = shown->box;
    // a corner of a box is a few thousand pixels from the ruler at most, far inside an int
    const int one_x = laid->ruler.x + (int)arith_floor_f32((box[0] + 0.5f - laid->from) * laid->step);
    const int other_x = laid->ruler.x + (int)arith_floor_f32((box[2] + 0.5f - laid->from) * laid->step);
    const int one_y =
        laid->names.y + (int)arith_floor_f32((box[1] - (float)shown->sheet_first) * (float)laid->foot_row);
    const int other_y =
        laid->names.y + (int)arith_floor_f32((box[3] - (float)shown->sheet_first) * (float)laid->foot_row);
    const int left = (one_x < other_x) ? one_x : other_x;
    const int top = (one_y < other_y) ? one_y : other_y;
    const int width = ((one_x < other_x) ? (other_x - one_x) : (one_x - other_x)) + 1;
    const int height = ((one_y < other_y) ? (other_y - one_y) : (one_y - other_y)) + 1;
    const Rect sides[4] = {{left, top, width, 1},
                           {left, top + height - 1, width, 1},
                           {left, top, 1, height},
                           {left + width - 1, top, 1, height}};
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = sides[at], .other = laid->keys),
                   .color = work->palette->link);
    }
}

void skeletonview_sheet_rows_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->ruler))
    {
        return;
    }
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->keys, .color = palette->well);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->ruler.x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
               .color = palette->line);
    EMBED_CALL(skeletonview_sheet_ruler_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    const int bottom = laid->names.y + laid->names.height;
    // a row that the foot of the names cuts stays above it
    WorkCfg listed = *work;
    listed.rect = (Rect){laid->names.x, laid->names.y, laid->names.width + laid->keys.width, laid->names.height};
    const R2dSkeletonSlidePlace slide = EMBED_CALL(skeletonview_slides.place, SkeletonviewSlidesCfg,
                                                   .at = SKELETONVIEW_SLIDE_SHEET, .row = laid->foot_row);
    // the rows of a Dopesheet are far fewer than an int counts, and the row at the top is not negative
    const int top = (int)shown->sheet_first + slide.steps;
    const unsigned int first = (top > 0) ? (unsigned int)top : 0u;
    Rect rect = {laid->names.x, laid->names.y - slide.up, laid->names.width + laid->keys.width, laid->foot_row};
    for (unsigned int at = first; (at < shown->sheet_rows) && (rect.y < bottom); at += 1u)
    {
        const Rect name = {rect.x, rect.y, laid->names.width, rect.height};
        if ((unsigned long long)shown->sheet[at].line == args->lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &listed, .rect = name,
                       .color = palette->selection_idle);
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &listed,
                   .rect = (Rect){laid->keys.x, rect.y + rect.height - 1, laid->keys.width, 1}, .color = palette->line);
        EMBED_CALL(sheet_name_draw, SkeletonviewCtx, .work = &listed, .shown = shown, .laid = laid, .at = at,
                   .rect = name);
        EMBED_CALL(sheet_keys_draw, SkeletonviewCtx, .work = &listed, .shown = shown, .laid = laid, .at = at,
                   .rect = (Rect){laid->keys.x, rect.y, laid->keys.width, rect.height});
        rect.y += laid->foot_row;
    }
    // the frame on show is a line of the signal color down the ruler and the keys, where its column is on show
    const int x = EMBED_CALL(skeletonview_sheet_place_x, SkeletonviewCtx, .laid = laid, .place = shown->moment);
    if ((x >= laid->ruler.x) && (x < laid->ruler.x + laid->ruler.width))
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
                   .color = palette->signal);
    }
    if (shown->boxing)
    {
        EMBED_CALL(sheet_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    }
    EMBED_CALL(skeletonview_boxes_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
}
