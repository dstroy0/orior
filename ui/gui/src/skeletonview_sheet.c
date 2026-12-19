// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_sheet.c: the rows and the keys of the Dopesheet of the skeleton editor, as Spine docks it under the
// viewport. The ruler of the frames stands over the room of the keys, and the names of the rows stand at its left. A
// frame of the ruler is a column, and each key stands in the middle of the column of its frame.
//
// A line joins two keys of a row of a timeline, as its curve gives it. The line is straight for linear, dotted for
// stepped, and bent for bezier
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "../../../includes/window/icons.h"
#include "../../../includes/window/input_event.h"

// the steps between two numbers of the ruler, in frames, from the least
#define SHEET_STEPS 9u
static const unsigned int s_steps[SHEET_STEPS] = {1u, 2u, 5u, 10u, 20u, 50u, 100u, 200u, 500u};

// the words of the timelines of the tools, in the order of the tools of the toolbar
static const char *const s_tools[GUI_SKELETONVIEW_TOOLS] = {"rotate", "translate", "scale", "shear"};

void skeletonview_sheet_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const Rect sheet = laid->sheet;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
    const int wide =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_NAMES_WIDTH);
    // the names take half of a narrow Dopesheet at most
    const int names = (sheet.width > (2 * wide)) ? wide : (sheet.width / 2);
    const int head = (sheet.height < bar) ? sheet.height : bar;
    const int ruler = (sheet.height - head < laid->row) ? (sheet.height - head) : laid->row;
    // the Graph keeps a strip at its foot for its buttons
    const int room = sheet.height - head - ruler;
    const int foot = (args->shown->tab == CLI_SKELETON_EDITOR_GRAPH) ? ((room < bar) ? room : bar) : 0;
    const int rows = room - foot;
    laid->head = (Rect){sheet.x, sheet.y, sheet.width, head};
    laid->ruler = (Rect){sheet.x + names, sheet.y + head, sheet.width - names, ruler};
    laid->names = (Rect){sheet.x, laid->ruler.y + ruler, names, rows};
    laid->keys = (Rect){laid->ruler.x, laid->names.y, laid->ruler.width, rows};
    laid->foot = (Rect){sheet.x, laid->names.y + rows, sheet.width, foot};
    // the ruler shows each frame and the end of the last, a few thousand at most, far inside a float
    laid->step = (float)laid->ruler.width / (float)(args->shown->frames + 1u);
}

// the middle of the column of the frame `at` of the ruler
EMBED_INLINE int sheet_frame_x(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a frame's place is inside the ruler, a few thousand pixels, far inside an int
    return laid->ruler.x + (int)arith_floor_f32(((float)args->at + 0.5f) * laid->step);
}

// the row of the Dopesheet at the place `y` of the rows, from the first row on show, and the count of rows past the
// last
EMBED_INLINE unsigned int sheet_row_at(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // the place is inside the rows, and the row under it is not negative
    const unsigned int row =
        args->shown->sheet_first + (unsigned int)((args->y - laid->names.y) / ((laid->row > 0) ? laid->row : 1));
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
    return (SheetPlace){((float)(args->x - laid->ruler.x) / ((laid->step > 0.0f) ? laid->step : 1.0f)) - 0.5f,
                        (float)args->shown->sheet_first +
                            ((float)(args->y - laid->names.y) / (float)((laid->row > 0) ? laid->row : 1))};
}

// The key of the row `at` nearest to the place `x`, within half a key and the reach of a press. GUI_SKELETONVIEW_SHEET
// where none is so near, else its number from GUI_SKELETONVIEW_KEYS
EMBED_INLINE unsigned int sheet_key_at(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSkeletonSheetRow *const row = &shown->sheet[args->at];
    const int reach =
        (EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY) / 2) +
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GRIP);
    int nearest = reach + 1;
    unsigned int found = GUI_SKELETONVIEW_SHEET;
    for (unsigned int at = row->first; at < row->first + row->keys; at += 1u)
    {
        const int x = EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = args->laid, .at = shown->keys[at].frame);
        const int apart = (x > args->x) ? (x - args->x) : (args->x - x);
        const int nearer = apart < nearest;
        nearest = nearer ? apart : nearest;
        found = nearer ? (GUI_SKELETONVIEW_KEYS + at) : found;
    }
    return found;
}

int skeletonview_sheet_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->ruler, .x = work->x, .y = work->y))
    {
        *work->index_out = GUI_SKELETONVIEW_RULER;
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
    *work->index_out = GUI_SKELETONVIEW_SHEET;
    if (row == shown->sheet_rows)
    {
        return 1;
    }
    if (on_keys)
    {
        *work->index_out = EMBED_CALL(sheet_key_at, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid,
                                      .at = row, .x = work->x);
        return 1;
    }
    const int mark = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_INDENT) +
                     EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int marked = (shown->sheet[row].kind == REDDO2D_DOPESHEET_RECORD) && (work->x < laid->names.x + mark);
    *work->index_out = (marked ? GUI_SKELETONVIEW_MARKS : GUI_SKELETONVIEW_NAMES) + row;
    return 1;
}

// the tool of the toolbar whose timeline the row `at` shows, GUI_SKELETONVIEW_TOOLS where none has it
EMBED_INLINE unsigned int sheet_tool(const SkeletonviewCtx *args)
{
    const CliSkeletonSheetRow *const row = &args->shown->sheet[args->at];
    unsigned int tool = GUI_SKELETONVIEW_TOOLS;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_TOOLS; at += 1u)
    {
        tool =
            EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = row->name, .other = s_tools[at], .cap = REDDO2D_CHAIN_BYTES)
                ? at
                : tool;
    }
    return (row->kind == REDDO2D_DOPESHEET_TIMELINE) ? tool : GUI_SKELETONVIEW_TOOLS;
}

// the cursor of the text of the view `key` put on the line `line`, from 1
EMBED_INLINE void sheet_cursor_put(const SkeletonviewCtx *args)
{
    const ViewInput placed = {.type = VIEW_POSITION, .row = args->line - 1ULL, .column = 0ULL};
    char why[ERR_MSG_MAX_LEN];
    VerbaLinea err_msg = {why, sizeof(why), 0ULL};
    (void)EMBED_CALL(view_input_table.input, ViewInputCfg, .key = args->key, .input = &placed, .err_msg = &err_msg);
}

// A press on the name of a row of a timeline picks its tool. A press on the name of another row puts the cursor of the
// text on its statement
EMBED_INLINE unsigned int sheet_name_pressed(const SkeletonviewCtx *args)
{
    const CliSkeletonEditorShown *const shown = args->shown;
    const unsigned int tool = EMBED_CALL(sheet_tool, SkeletonviewCtx, .shown = shown, .at = args->at);
    if (tool != GUI_SKELETONVIEW_TOOLS)
    {
        EMBED_CALL(cli_skeleton_editor.picked, CliSkeletonEditorCfg, .tool = tool, .axes = shown->axes);
        return WORK_TAKEN;
    }
    EMBED_CALL(sheet_cursor_put, SkeletonviewCtx, .key = shown->key, .line = shown->sheet[args->at].line);
    return WORK_CURSOR;
}

unsigned int skeletonview_sheet_press(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const CliSkeletonEditorShown *const shown = args->shown;
    const SkeletonviewLaid *const laid = args->laid;
    const unsigned int index = work->index;
    if ((index < GUI_SKELETONVIEW_SHEET) || (index >= GUI_SKELETONVIEW_KEYS + shown->key_count))
    {
        return WORK_PASSED;
    }
    if (index == GUI_SKELETONVIEW_RULER)
    {
        // the place is inside the ruler, and the column under it is not negative
        const float column =
            arith_floor_f32((float)(work->x - laid->ruler.x) / ((laid->step > 0.0f) ? laid->step : 1.0f));
        // a column of the ruler is a few thousand at most, far inside an unsigned int
        (void)EMBED_CALL(cli_skeleton_sheet.framed, CliSkeletonEditorCfg,
                         .at = (column > 0.0f) ? (unsigned int)column : 0u);
        return WORK_TAKEN;
    }
    const int control = (work->mods & MOD_CONTROL) != 0u;
    const int shift = (work->mods & MOD_SHIFT) != 0u;
    const SheetPlace place =
        EMBED_CALL(sheet_place, SkeletonviewCtx, .shown = shown, .laid = laid, .x = work->x, .y = work->y);
    if ((index >= GUI_SKELETONVIEW_KEYS) && (work->clicks >= 2u))
    {
        return EMBED_CALL(cli_skeleton_sheet.deleted, CliSkeletonEditorCfg, .at = index - GUI_SKELETONVIEW_KEYS)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (index >= GUI_SKELETONVIEW_KEYS)
    {
        const unsigned long long line = EMBED_CALL(cli_skeleton_sheet.keyed, CliSkeletonEditorCfg,
                                                   .at = index - GUI_SKELETONVIEW_KEYS, .adds = control && !shift);
        if (!control || shift)
        {
            (void)EMBED_CALL(cli_skeleton_sheet.held, CliSkeletonEditorCfg, .place = place.frame,
                             .copies = control && shift);
        }
        EMBED_CALL(sheet_cursor_put, SkeletonviewCtx, .key = shown->key, .line = line);
        return WORK_CURSOR;
    }
    if ((index >= GUI_SKELETONVIEW_MARKS) && (index < GUI_SKELETONVIEW_MARKS + shown->sheet_rows))
    {
        EMBED_CALL(cli_skeleton_sheet.expanded, CliSkeletonEditorCfg, .at = index - GUI_SKELETONVIEW_MARKS);
        return WORK_TAKEN;
    }
    if ((index >= GUI_SKELETONVIEW_NAMES) && (index < GUI_SKELETONVIEW_NAMES + shown->sheet_rows))
    {
        return EMBED_CALL(sheet_name_pressed, SkeletonviewCtx, .shown = shown, .at = index - GUI_SKELETONVIEW_NAMES);
    }
    if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = laid->keys, .x = work->x, .y = work->y))
    {
        EMBED_CALL(cli_skeleton_sheet.boxed, CliSkeletonEditorCfg, .place = place.frame, .row_place = place.row,
                   .adds = control);
    }
    return WORK_TAKEN;
}

unsigned int skeletonview_sheet_swept(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SheetPlace place =
        EMBED_CALL(sheet_place, SkeletonviewCtx, .shown = args->shown, .laid = args->laid, .x = work->x, .y = work->y);
    const int written =
        EMBED_CALL(cli_skeleton_sheet.swept, CliSkeletonEditorCfg, .place = place.frame, .row_place = place.row,
                   .free = (work->mods & MOD_SHIFT) != 0u, .carries = (work->mods & (MOD_ALT | MOD_CONTROL)) == MOD_ALT,
                   .offsets = (work->mods & (MOD_ALT | MOD_CONTROL)) == (MOD_ALT | MOD_CONTROL));
    // the window takes the view anew after a move of a box. Thus it draws the box again
    return written ? WORK_EDITED : (args->shown->boxing ? WORK_CURSOR : WORK_PASSED);
}

int skeletonview_sheet_wheel(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const Rect rows = {laid->names.x, laid->names.y, laid->names.width + laid->keys.width, laid->names.height};
    if (!EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = rows, .x = work->x, .y = work->y))
    {
        return 0;
    }
    // the rows of a Dopesheet are far fewer than an int counts
    const long long asked = (long long)args->shown->sheet_first + (long long)work->rows;
    // the first row lies between 0 and the last row, inside an unsigned int
    EMBED_CALL(cli_skeleton_sheet.scrolled, CliSkeletonEditorCfg, .at = (asked < 0LL) ? 0u : (unsigned int)asked);
    return 1;
}

// The ruler drawn: a tick at each frame where the columns have room for it. The number of each frame at a step of
// the ruler stands over its tick. The step is the least of s_steps whose numbers stand GUI_SKELETONVIEW_TICKS apart
EMBED_INLINE void sheet_ruler_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const int apart = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_TICKS);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_GAP);
    unsigned int step = s_steps[SHEET_STEPS - 1u];
    for (unsigned int at = SHEET_STEPS; at > 0u; at -= 1u)
    {
        // a step of frames is a few hundred, far inside a float
        step = (((float)s_steps[at - 1u] * laid->step) >= (float)apart) ? s_steps[at - 1u] : step;
    }
    const int ticks = laid->step >= (float)gap;
    const int foot = laid->ruler.y + laid->ruler.height;
    for (unsigned int frame = 0u; frame <= args->shown->frames; frame += 1u)
    {
        const int x = EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = laid, .at = frame);
        const int numbered = (frame % step) == 0u;
        if (ticks || numbered)
        {
            const int high = numbered ? (laid->ruler.height / 2) : (laid->ruler.height / 4);
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, foot - high, 1, high},
                       .color = palette->line);
        }
        if (!numbered)
        {
            continue;
        }
        char number[24];
        VerbaLinea line = {number, sizeof(number), 0u, NULL, NULL, 0u};
        mmgr_line_decimal(&line, frame, 1u);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->ruler.x, laid->ruler.y, laid->ruler.width, laid->ruler.height / 2}, .x = x + 2,
                   .text = number, .length = line.at, .color = palette->text_2);
    }
}

// The line from the key `at` to the next key of its row, in the middle of the row `rect`. It is straight for linear,
// dotted for stepped, and bent up for bezier
EMBED_INLINE void sheet_curve_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliSkeletonSheetKey *const keys = args->shown->keys;
    const int half = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY) / 2;
    const int from = EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = args->laid, .at = keys[args->at].frame) + half;
    const int to =
        EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = args->laid, .at = keys[args->at + 1u].frame) - half;
    const int y = args->rect.y + (args->rect.height / 2);
    const Rect clip = args->laid->keys;
    if (to <= from)
    {
        return;
    }
    if (keys[args->at].curve == REDDO2D_CURVE_STEPPED)
    {
        for (int x = from; x < to; x += 3)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){x, y, 1, 1},
                       .color = palette->text_2);
        }
        return;
    }
    if (keys[args->at].curve != REDDO2D_CURVE_BEZIER)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){from, y, to - from, 1},
                   .color = palette->text_2);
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
                   .y1 = y1, .color = palette->text_2, .clip = clip);
        x0 = x1;
        y0 = y1;
    }
}

// The name of the row `at` in `rect`: the mark of a record, which points down for an expanded record, then its name. A
// timeline steps in and stands in the second text color
EMBED_INLINE void sheet_name_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliSkeletonSheetRow *const row = &args->shown->sheet[args->at];
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_INDENT);
    const int timeline = row->kind == REDDO2D_DOPESHEET_TIMELINE;
    if (row->kind == REDDO2D_DOPESHEET_RECORD)
    {
        // an icon's side is far inside an int and stays positive at any scale
        const unsigned int icon = (unsigned int)indent;
        const RasterMask *const mask_bits =
            (work->icons != NULL) ? EMBED_CALL(window_icons.icon, IconsCfg, .icons = work->icons,
                                               .name = (row->expanded != 0u) ? "down" : "chevron", .size = icon,
                                               .stroke = ICON_STROKE * (float)icon / ICON_UNITS)
                                  : NULL;
        if (mask_bits != NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask_bits,
                       .x = args->rect.x + (pad / 2), .y = args->rect.y + ((args->rect.height - indent) / 2),
                       .color = palette->text_2, .clip = args->laid->names);
        }
    }
    const int depth = (row->kind == REDDO2D_DOPESHEET_OVERVIEW) ? 0 : (timeline ? 2 : 1);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = args->rect,
               .x = args->rect.x + (pad / 2) + (depth * indent), .text = row->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}),
               .color = timeline ? palette->text_2 : palette->text);
}

// The keys of the row `at` in `rect`, each a square in the column of its frame, after the lines of a timeline's curves.
// Each selected key stands in the signal color, and each other in the link color
EMBED_INLINE void sheet_keys_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSkeletonSheetRow *const row = &shown->sheet[args->at];
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_KEY);
    const unsigned int last = row->first + row->keys;
    for (unsigned int at = row->first; (row->kind == REDDO2D_DOPESHEET_TIMELINE) && (at + 1u < last); at += 1u)
    {
        EMBED_CALL(sheet_curve_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = args->laid, .at = at,
                   .rect = args->rect);
    }
    for (unsigned int at = row->first; at < last; at += 1u)
    {
        const CliSkeletonSheetKey *const key = &shown->keys[at];
        const int x = EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = args->laid, .at = key->frame);
        const Rect square = {x - (side / 2), args->rect.y + ((args->rect.height - side) / 2), side, side};
        EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = work->raster,
                   .rect =
                       EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = square, .other = args->laid->keys),
                   .color = (key->selected != 0u) ? palette->signal : palette->link);
    }
}

// The box of a drag in the room of the keys, as an outline of the link color from its corners
EMBED_INLINE void sheet_box_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    const float *const box = shown->box;
    // a corner of a box is a few thousand pixels from the ruler at most, far inside an int
    const int one_x = laid->ruler.x + (int)arith_floor_f32((box[0] + 0.5f) * laid->step);
    const int other_x = laid->ruler.x + (int)arith_floor_f32((box[2] + 0.5f) * laid->step);
    const int one_y = laid->names.y + (int)arith_floor_f32((box[1] - (float)shown->sheet_first) * (float)laid->row);
    const int other_y = laid->names.y + (int)arith_floor_f32((box[3] - (float)shown->sheet_first) * (float)laid->row);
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
    const CliSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->ruler))
    {
        return;
    }
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->keys, .color = palette->well);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->ruler.x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height},
               .color = palette->line);
    EMBED_CALL(sheet_ruler_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    const int bottom = laid->names.y + laid->names.height;
    Rect rect = {laid->names.x, laid->names.y, laid->names.width + laid->keys.width, laid->row};
    for (unsigned int at = shown->sheet_first; (at < shown->sheet_rows) && (rect.y < bottom); at += 1u)
    {
        const Rect name = {rect.x, rect.y, laid->names.width, rect.height};
        if ((unsigned long long)shown->sheet[at].line == args->lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = name, .color = palette->hover);
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->keys.x, rect.y + rect.height - 1, laid->keys.width, 1}, .color = palette->line);
        EMBED_CALL(sheet_name_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at,
                   .rect = name);
        EMBED_CALL(sheet_keys_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at,
                   .rect = (Rect){laid->keys.x, rect.y, laid->keys.width, rect.height});
        rect.y += laid->row;
    }
    // the frame on show is a line of the signal color down the ruler and the keys
    const int x = EMBED_CALL(sheet_frame_x, SkeletonviewCtx, .laid = laid, .at = shown->at);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){x, laid->ruler.y, 1, laid->ruler.height + laid->keys.height}, .color = palette->signal);
    if (shown->boxing)
    {
        EMBED_CALL(sheet_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    }
}
