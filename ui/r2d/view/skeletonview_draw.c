// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_draw.c: the draw of the skeleton editor. The viewport comes first, then the mode switch over it, then
// the toolbar, the Dopesheet or the Graph, and the tree. The draw reads the cursor of the text once, and lights the
// bone and the row of its statement
#include "../r2d_text.h"
#include "../skeleton/skeleton_plot.h"
#include "skeletonview_internal.h"
#include "skeletonview_slides.h"

#include "../../../includes/base/arith/arith.h"
#include "../../../includes/window/image.h"

// the square of the length in the pose under which a bone has none, and the reach of the crosshair of such a bone
#define BONE_MARK_SMALL 0.0001f
#define BONE_MARK_REACH 5

// the word `text` in `rect` on the orange ground, in the color of the well
EMBED_INLINE void skeletonview_orange_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->rect,
               .color = work->palette->dot_stopping);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = args->rect, .x = args->rect.x + pad,
               .text = args->text, .length = EMBED_CALL(skeletonview_word_length, SkeletonviewCtx, .text = args->text),
               .color = work->palette->well);
}

// A tool of the toolbar in `rect`: its icon `key`, with its text label `text` after it where the toolbar shows them. It
// stands on the ground of the selection where it is `lit`
EMBED_INLINE void skeletonview_tool_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect rect = args->rect;
    if (!args->laid->labels)
    {
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = args->key,
                   .lit = args->lit);
        return;
    }
    // the label keeps its pads, and the icon stands in the square before it
    const Rect word = {rect.x + rect.height, rect.y, rect.width - rect.height, rect.height};
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = "", .lit = args->lit);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work,
               .rect = (Rect){rect.x, rect.y, (rect.width != 0) ? rect.height : 0, rect.height}, .text = args->key,
               .lit = args->lit);
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = word, .text = args->text,
               .lit = args->lit);
}

// The toolbar drawn: its ground and the line over it, then each word. The picked tool and axes stand on the ground of
// the selection. In animate mode a key button follows each tool, and Auto Key stands on the ground of the selection
// where it is on
EMBED_INLINE void skeletonview_bar_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->bar, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->bar.x, laid->bar.y, laid->bar.width, 1}, .color = palette->line);
    // a pick is 1 or 0
    EMBED_CALL(skeletonview_tool_draw, SkeletonviewCtx, .work = work, .laid = laid, .rect = laid->posing,
               .key = R2D_SKELETONVIEW_POSE_ICON, .text = r2d_skeletonview_pose,
               .lit = (unsigned long long)(args->shown->tool == R2D_SKELETON_TOOL_POSE));
    EMBED_CALL(skeletonview_tool_draw, SkeletonviewCtx, .work = work, .laid = laid, .rect = laid->creating,
               .key = R2D_SKELETONVIEW_CREATE_ICON, .text = r2d_skeletonview_create,
               .lit = (unsigned long long)(args->shown->tool == R2D_SKELETON_TOOL_CREATE));
    EMBED_CALL(skeletonview_tool_draw, SkeletonviewCtx, .work = work, .laid = laid, .rect = laid->weighing,
               .key = R2D_SKELETONVIEW_WEIGHTS_ICON, .text = R2D_SKELETONVIEW_WEIGHTS_WORD,
               .lit = (unsigned long long)(args->shown->tool == R2D_SKELETON_TOOL_WEIGHTS));
    // While a field of Rotate is open in World, World reminds of it. A field of Scale in World works on the scale of
    // the bone, and Local reminds of that
    const int typing = args->shown->field_open && (args->shown->axes == REDDO2D_AXES_WORLD);
    const unsigned int typed = typing ? (args->shown->field - R2D_SKELETON_FIELD_VALUES) : R2D_SKELETON_VALUES;
    const unsigned int scaled = (typed == 3u) || (typed == 4u) ? REDDO2D_AXES_LOCAL : REDDO2D_AXES;
    const unsigned int reminds = (typed == 0u) ? REDDO2D_AXES_WORLD : scaled;

    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_WORDS; at += 1u)
    {
        // Pose and Create have numbers past the tools of this row, and light no word of it
        const int picked = ((at < R2D_SKELETONVIEW_TOOLS) && (at == args->shown->tool)) ||
                           ((at == R2D_SKELETONVIEW_TOOLS + args->shown->axes) && (args->shown->axes != reminds));
        if ((reminds != REDDO2D_AXES) && (at == R2D_SKELETONVIEW_TOOLS + reminds))
        {
            EMBED_CALL(skeletonview_orange_draw, SkeletonviewCtx, .work = work, .rect = laid->words[at],
                       .text = r2d_skeletonview_words[at]);
            continue;
        }
        // a pick is 1 or 0
        if (at < R2D_SKELETONVIEW_TOOLS)
        {
            EMBED_CALL(skeletonview_tool_draw, SkeletonviewCtx, .work = work, .laid = laid, .rect = laid->words[at],
                       .key = r2d_skeletonview_tool_icons[at], .text = r2d_skeletonview_words[at],
                       .lit = (unsigned long long)picked);
            continue;
        }
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->words[at],
                   .text = r2d_skeletonview_words[at], .lit = (unsigned long long)picked);
    }
    EMBED_CALL(skeletonview_values_draw, SkeletonviewCtx, .work = work, .shown = args->shown, .laid = laid);
    // a flag is 1 or 0
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->pixels,
               .text = r2d_skeletonview_pixels, .lit = (unsigned long long)args->shown->pixels);
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_COMPENSATE_WORDS; at += 1u)
    {
        const int acts = ((args->shown->compensated >> at) & 1u) != 0u;
        const Rect rect = laid->compensating[at];
        // the ground of a word that acts is the color of a change that no key holds
        if (acts)
        {
            EMBED_CALL(skeletonview_orange_draw, SkeletonviewCtx, .work = work, .rect = rect,
                       .text = r2d_skeletonview_compensate[at]);
            continue;
        }
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect,
                   .text = r2d_skeletonview_compensate[at],
                   .lit = (unsigned long long)((args->shown->compensate >> at) & 1u));
    }
    if (args->shown->mode != R2D_SKELETON_EDITOR_ANIMATE)
    {
        return;
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TOOLS; at += 1u)
    {
        EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work, .rect = laid->keying[at],
                   .at = args->shown->key_states[at]);
    }
    // Auto Key is on or off, and so 1 or 0
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->automatic,
               .text = r2d_skeletonview_auto, .lit = (unsigned long long)(args->shown->auto_key != 0));
}

// the mode switch drawn at the top left of the viewport, each word on the surface and the mode on the ground of the
// selection
EMBED_INLINE void skeletonview_modes_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_MODES; at += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->laid->modes[at],
                   .color = work->palette->surface);
        // a pick is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->laid->modes[at],
                   .text = r2d_skeletonview_modes[at], .lit = (unsigned long long)(at == args->shown->mode));
    }
    if (args->laid->problems.width > 0)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->laid->problems,
                   .color = work->palette->surface);
        // the icon stands in the middle of its box
        const int side =
            EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)R2D_SKELETONVIEW_ICON);
        (void)EMBED_CALL(skeletonview_record_icon_draw, SkeletonviewCtx, .work = work, .rect = args->laid->problems,
                         .x = args->laid->problems.x + ((args->laid->problems.width - side) / 2), .at = REDDO2D_NONE);
    }
}

// The mark at the origin of the bone `at`: its icon `text`, or a crosshair for a bone with no icon and no length
EMBED_INLINE void skeletonview_bone_mark_draw(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    const Reddo2dBakeBone *const bone = &args->shown->bones[args->at];
    const int x =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x0, .start = laid->box.x);
    const int y =
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y0, .start = laid->box.y);
    // a mark that the edge of the viewport cuts stays inside it
    WorkCfg inside = *args->work;
    inside.rect = laid->viewport;
    if (args->text[0] != '\0')
    {
        EMBED_CALL(skeletonview_bone_icon_draw, SkeletonviewCtx, .work = &inside, .rect = (Rect){x, y, 0, 0},
                   .text = args->text, .color = args->color,
                   .pixels = EMBED_CALL(skeletonview_bone_scaled, SkeletonviewCtx, .work = args->work,
                                        .pixels = (int)R2D_SKELETONVIEW_ICON));
        return;
    }
    const float across = bone->x1 - bone->x0;
    const float down = bone->y1 - bone->y0;
    if (((across * across) + (down * down)) > BONE_MARK_SMALL)
    {
        return;
    }
    const int reach =
        EMBED_CALL(skeletonview_bone_scaled, SkeletonviewCtx, .work = args->work, .pixels = BONE_MARK_REACH);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &inside, .rect = (Rect){x - reach, y, (2 * reach) + 1, 1},
               .color = args->color);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = &inside, .rect = (Rect){x, y - reach, 1, (2 * reach) + 1},
               .color = args->color);
}

void skeletonview_frame_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSheetFrame *const frame = shown->frame;
    const int ghosts = args->at != 0u;
    // the offsets and the sizes of a frame are a few thousand pixels, far inside a float
    const float top = (float)shown->head->height - (float)frame->offset_y - (float)frame->height;
    const Rect place = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->offset_x,
                   .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = top, .start = laid->box.y),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->width, .start = 0),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->height, .start = 0)};
    if (ghosts)
    {
        EMBED_CALL(skeletonview_ghosts_layer_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid,
                   .at = 0u);
    }
    const Rect port = laid->viewport;
    const int ported = ghosts && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = port);
    // the sides of a viewport are above 0, and the place of the frame in it is a few thousand pixels at most
    const Reddo2dBakeView view = {.width = ported ? (unsigned int)port.width : 1u,
                                  .height = ported ? (unsigned int)port.height : 1u,
                                  .scale = laid->units,
                                  .x = (float)(laid->box.x - port.x),
                                  .y = (float)(laid->box.y - port.y)};
    R2dSheetFrame sharp = {0};
    const int sharpened = ported && EMBED_CALL(r2d_skeleton_sharp.drawn, R2dSkeletonEditorCfg, .view_read = &view,
                                               .now_ms = clock_milliseconds(), .frame_out = &sharp);
    if (sharpened && (sharp.width != 0u) && (sharp.height != 0u))
    {
        // the frame lies inside the viewport, a pixel of it for each pixel of the window
        EMBED_CALL(window_image.draw, WindowImageCfg, .raster = work->raster,
                   .place = {port.x + (int)sharp.x, port.y + (int)sharp.y, (int)sharp.width, (int)sharp.height},
                   .clip = port, .source = {sharp.page, sharp.x, sharp.y, sharp.width, sharp.height},
                   .row = r2d_skeleton_editor_row);
    }
    if (!sharpened && !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = place))
    {
        skeletonview_image_draw(
            (WindowImageCfg){.raster = work->raster,
                             .place = place,
                             .clip = laid->viewport,
                             .source = {frame->page, frame->x, frame->y, frame->width, frame->height},
                             .row = r2d_skeleton_editor_row});
    }
    if (ghosts)
    {
        EMBED_CALL(skeletonview_ghosts_layer_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid,
                   .at = 1u);
    }
}

// The viewport drawn: its ground, then the frame on show in its box, then each bone over it. The bone whose statement
// holds the cursor of the text is lit, and so is each selected bone. The outlines draw under the bones. A refusal shows
// in place of the frame
EMBED_INLINE void skeletonview_viewport_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSheetHead *const head = shown->head;
    EMBED_CALL(skeletonview_ground_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    if (head->refusal_length != 0u)
    {
        const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
        const int line = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
        const int top = laid->modes[0].y + laid->modes[0].height + pad;
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->viewport.x, top, laid->viewport.width, line}, .x = laid->viewport.x + pad,
                   .text = head->refusal, .length = head->refusal_length, .color = palette->signal);
        return;
    }
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->box))
    {
        return;
    }
    EMBED_CALL(skeletonview_frame_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = 1u);
    EMBED_CALL(skeletonview_weights_overlay_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    EMBED_CALL(skeletonview_outlines_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    const unsigned int option = (R2D_SKELETON_OPTION_BONES * R2D_SKELETON_OPTION_COLUMNS) + R2D_SKELETON_OPTION_SHOW;
    const int hidden = ((shown->options >> option) & 1u) == 0u;
    for (unsigned int at = 0u; at < head->bones; at += 1u)
    {
        if ((shown->bones_shown != EMBED_NULL) && (((shown->bones_shown[at >> 6u] >> (at & 63u)) & 1ULL) == 0ULL))
        {
            continue;
        }
        // the line of the cursor is the line of a statement, from 1, and 0 for none
        const int picked =
            (shown->bone_picks != EMBED_NULL) && (((shown->bone_picks[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
        const int lit = ((unsigned long long)head->bone_lines[at] == args->lit) || picked;
        // a hidden bone shows as the selection, and while the pointer is on it
        if (hidden && !lit && ((unsigned long long)head->bone_lines[at] != shown->bone_hovered))
        {
            continue;
        }
        const R2dSkeletonBoneLook *const look = (at < shown->bone_look_count) ? &shown->bone_looks[at] : EMBED_NULL;
        const Color own = (look != EMBED_NULL) ? (0xff000000u | (look->color >> 8u)) : palette->link;
        // while the Weights tool is on, a bone of the list has its color there
        const unsigned int listed = (shown->weights.bone_at != EMBED_NULL) ? shown->weights.bone_at[at] : 0u;
        const Color color = (listed != 0u) ? skeletonview_weights_color(listed - 1u) : (lit ? palette->signal : own);
        EMBED_CALL(skeletonview_bone_mark_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at,
                   .text = (look != EMBED_NULL) ? look->icon : "", .color = color);
        // a bone that a constraint moves is hollow
        EMBED_CALL(skeletonview_bone_shape_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at,
                   .color = color, .lit = (look != EMBED_NULL) ? look->constrained : 0ULL);
    }
    // the handles of a path take a press before the bones, and thus stand over them
    EMBED_CALL(skeletonview_position_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    EMBED_CALL(skeletonview_weights_pies_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
}

// The Favor group of the Graph: the mode button with the word of the mode, then the slider. The slider is a line
// with a mark at its middle and a knob at its place, kept inside the line. The knob is lit while a drag holds it.
// The heart comes last. Lock, Refresh and Select follow the controls of the playback
EMBED_INLINE void skeletonview_favor_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect *const favoring = args->laid->favoring;
    const unsigned int mode = (shown->graph_favor_mode < R2D_SKELETONVIEW_FAVOR_WORDS) ? shown->graph_favor_mode : 0u;
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = favoring[0],
               .text = r2d_skeletonview_favor_words[mode], .lit = 0ULL);
    const Rect track = favoring[1];
    const int half = track.width / 2;
    const int middle = track.y + (track.height / 2);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){track.x, middle, track.width, 1},
               .color = palette->line);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){track.x + half, track.y + (track.height / 4), 1, track.height / 2},
               .color = palette->line);
    const float held = (shown->graph_favor < -1.0f) ? -1.0f : ((shown->graph_favor > 1.0f) ? 1.0f : shown->graph_favor);
    const int knob = (track.height / 3) + 1;
    // the knob is inside the track, whose half is far inside an int
    const int center = track.x + half + (int)(held * (float)half);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){center - (knob / 2), track.y + (track.height / 4), knob, track.height / 2},
               .color = shown->graph_favoring ? palette->text : palette->text_2);
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = favoring[2], .text = "heart",
               .lit = 0ULL);
}

// The field `at` of the bar, R2D_SKELETON_FIELD_*, on the well's ground. It shows its number, or the digits typed while
// it is open. The digits stand on the ground of the selection while they are whole as the selection. A caret follows
// the digits of the open field
EMBED_INLINE void skeletonview_field_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect rect = args->laid->fields[args->at];
    if (rect.width <= 0)
    {
        return;
    }
    const int open = shown->field_open && (shown->field == args->at);
    const unsigned int number =
        (args->at == R2D_SKELETON_FIELD_FRAME) ? shown->at : shown->loop_ends[args->at - R2D_SKELETON_FIELD_START];
    char digits[24];
    VerbaLinea line = {digits, EMBED_SIZEOF(digits), 0u, EMBED_NULL, EMBED_NULL, 0u};
    if (!open && (number != REDDO2D_NONE))
    {
        r2d_skeleton_frames_put(&line, number, (args->at == R2D_SKELETON_FIELD_FRAME) ? shown->part : 0u);
    }
    const char *const text = open ? shown->field_text : digits;
    const unsigned long long length = open ? (unsigned long long)shown->field_length : line.at;
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = rect, .text = text,
               .length = length, .lit = (unsigned long long)open);
}

// The Dopesheet drawn in animate mode: its ground and the line over it, then each control of the playback. A control
// that plays, and the loop where it is on, stand on the ground of the selection. Then come the lock and its words, the
// frame on show and the name of the active animation. The rows and the keys under them draw in skeletonview_sheet.c
EMBED_INLINE void skeletonview_sheet_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->sheet))
    {
        return;
    }
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->sheet, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->sheet.x, laid->sheet.y, laid->sheet.width, 1}, .color = palette->line);
    const int lit[R2D_SKELETONVIEW_CONTROLS] = {0, 0, shown->playing < 0, shown->playing > 0, 0, 0, shown->loop};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CONTROLS; at += 1u)
    {
        // a lit control is 1 or 0
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = laid->controls[at],
                   .text = r2d_skeletonview_icons[at], .lit = (unsigned long long)(lit[at] != 0));
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_TABS; at += 1u)
    {
        // a tab on show is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->tabs[at],
                   .text = r2d_skeletonview_tabs[at], .lit = (unsigned long long)(at == shown->tab));
    }
    const int plotted = shown->tab == R2D_SKELETON_EDITOR_GRAPH;
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_PLOT_WORDS); at += 1u)
    {
        // Auto is on or off, and so 1 or 0. Frame is a press, and never lit
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->plotting[at],
                   .text = r2d_skeletonview_plot_words[at],
                   .lit = (unsigned long long)((at == 1u) && shown->graph_auto));
    }
    // a curve button stands lit where it has the curve that the buttons change
    const unsigned int curve = plotted ? EMBED_CALL(r2d_skeleton_plot.curve, R2dSkeletonPlotCfg, .rows = shown->graph,
                                                    .rows_count = shown->graph_rows, .keys = shown->graph_keys)
                                       : REDDO2D_NONE;
    // Automatic and Separate stand lit where each selected key has the state, and a selection lights them
    unsigned int states[2] = {1u, 1u};
    unsigned int selected = 0u;
    for (unsigned int at = 0u; plotted && (at < shown->graph_key_count); at += 1u)
    {
        const R2dSkeletonGraphKey *const key = &shown->graph_keys[at];
        states[0] &= (key->selected == 0u) || (key->automatic != 0u);
        states[1] &= (key->selected == 0u) || (key->separate != 0u);
        selected |= key->selected;
    }
    if (laid->foot.height != 0)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->foot.x, laid->foot.y, laid->foot.width, 1}, .color = palette->line);
    }
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_CURVE_WORDS); at += 1u)
    {
        // a lit curve button is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->curving[at],
                   .text = r2d_skeletonview_curve_words[at], .lit = (unsigned long long)(at == curve));
    }
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_PRESET_WORDS); at += 1u)
    {
        // the states light, 1 or 0, and the other presets are presses that never light
        const unsigned int lit = (at < 2u) && (selected != 0u) && (states[(at < 2u) ? at : 0u] != 0u);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->shaping[at],
                   .text = r2d_skeletonview_preset_words[at], .lit = (unsigned long long)lit);
    }
    // an axis on, and Snapping on, light
    const unsigned int snaps[R2D_SKELETONVIEW_SNAP_WORDS] = {shown->graph_axes & R2D_SKELETON_GRAPH_LEFT_RIGHT,
                                                             shown->graph_axes & R2D_SKELETON_GRAPH_UP_DOWN,
                                                             (unsigned int)shown->graph_snapping};
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_SNAP_WORDS); at += 1u)
    {
        // a lit button is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->snapping[at],
                   .text = r2d_skeletonview_snap_words[at], .lit = (unsigned long long)(snaps[at] != 0u));
    }
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_HANDLE_WORDS); at += 1u)
    {
        // the handle mode in use is lit, 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->handling[at],
                   .text = r2d_skeletonview_handle_words[at], .lit = (unsigned long long)(at == shown->graph_shape));
    }
    for (unsigned int at = 0u; plotted && (at < R2D_SKELETONVIEW_STORE_WORDS); at += 1u)
    {
        // Store is lit, 1 or 0, while the store holds, and Swap is a press that never lights
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->storing[at],
                   .text = r2d_skeletonview_store_words[at],
                   .lit = (unsigned long long)((at == 0u) && shown->graph_storing));
    }
    if (plotted)
    {
        EMBED_CALL(skeletonview_favor_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    }
    if (shown->span->frames == 0u)
    {
        return;
    }
    // Shift, Offset and Adjust are lit, 1 or 0, while each is on
    const int toggles[R2D_SKELETONVIEW_SHIFT_WORDS] = {shown->sheet_shift, shown->sheet_offset, shown->sheet_adjust};
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_SHIFT_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->shifting[at],
                   .text = r2d_skeletonview_shift_words[at], .lit = (unsigned long long)(toggles[at] != 0));
    }
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_CLIP_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->clipping[at],
                   .text = r2d_skeletonview_clip_words[at], .lit = 0ULL);
    }
    // the lock is lit, 1 or 0, and shut while it holds
    const Rect *const locking = laid->locking;
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = locking[0],
               .text = shown->locked ? "lock" : "unlock", .lit = (unsigned long long)(shown->locked != 0));
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOCK_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = locking[at + 1u],
                   .text = r2d_skeletonview_lock_words[at], .lit = 0ULL);
    }
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->current, .text = "Current",
               .lit = (unsigned long long)(shown->sheet_current != 0));
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_LOOP_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->looping[at],
                   .text = r2d_skeletonview_loop_words[at],
                   .lit = (unsigned long long)(shown->loop_ends[at] != REDDO2D_NONE));
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_FIELDS; at += 1u)
    {
        EMBED_CALL(skeletonview_field_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at);
    }
    // the name of the animation follows the last field on show
    const Rect end = laid->fields[R2D_SKELETON_FIELD_END];
    const Rect last = (end.width > 0) ? end : laid->fields[R2D_SKELETON_FIELD_FRAME];
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = laid->head,
               .x = last.x + last.width + (2 * pad), .text = shown->span->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = shown->span->name, .cap = REDDO2D_CHAIN_BYTES}),
               .color = palette->text_2);
}

// The lines and the arrow of the row `at` of the tree, with the arrow of tree_rows.h. A line comes down from the arrow
// of each parent. A row with rows under it has an arrow, which points down for an open row and to the right for a
// closed one
EMBED_INLINE void skeletonview_row_guides_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect rect = args->rect;
    const R2dSkeletonTreeRow *const row = &args->shown->tree[args->at];
    const int one = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = 1);
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = TREE_ROW_ARROW);
    for (unsigned int level = 0u; level < row->indent; level += 1u)
    {
        const Rect over = EMBED_CALL(skeletonview_row_arrow, SkeletonviewCtx, .work = work, .rect = rect, .at = level);
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){over.x + ((over.width - one) / 2), rect.y, one, rect.height},
                   .color = work->palette->line);
    }
    if (row->leads == 0u)
    {
        return;
    }
    const Rect box = EMBED_CALL(skeletonview_row_arrow, SkeletonviewCtx, .work = work, .rect = rect, .at = row->indent);
    EMBED_CALL(window_tree_rows.arrow, TreeRowsCfg, .raster = work->raster, .x = box.x + ((box.width - side) / 2),
               .y = box.y + ((box.height - side) / 2), .side = side, .open = row->closed == 0u,
               .color = work->palette->text_2, .clip = work->rect);
}

int r2d_skeletonview_row_lit(const R2dSkeletonEditorShown *shown, unsigned int at, unsigned long long lit)
{
    const R2dSkeletonTreeRow *const row = &shown->tree[at];
    // a group shares the line of its first record. Thus only a press on the group lights it
    // a press on a skin icon lights the record under each of its skins
    return (row->picked != 0u) || (row->selected != 0u) || (row->media_lit != 0u) ||
           ((shown->picked_row != REDDO2D_NONE)
                ? (at == shown->picked_row)
                : ((row->kind != REDDO2D_TREE_GROUP) && (row->line != 0u) && (shown->rows_taken == 0u) &&
                   ((unsigned long long)row->line == lit)));
}

// The tree drawn: its ground, then each row on show, stepped in by its depth. A group stands
// in the second text color. The picked group stands on the ground of the current row of the explorer. With no
// group picked, each record whose statement holds the cursor of the text stands there
EMBED_INLINE void skeletonview_tree_draw(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a row that slides in stays inside the tree
    WorkCfg listed = *args->work;
    listed.rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = laid->tree, .other = args->work->rect);
    const WorkCfg *const work = &listed;
    const Palette *const palette = work->palette;
    const R2dSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->tree, .color = palette->surface);
    const int bottom = laid->tree.y + laid->tree.height;
    const R2dSkeletonSlidePlace slide =
        EMBED_CALL(skeletonview_slides.place, SkeletonviewSlidesCfg, .at = SKELETONVIEW_SLIDE_TREE, .row = laid->row);
    // a tree holds a few thousand rows at most, far inside an int, and the row at the top is not negative
    const int top = (int)laid->first + slide.steps;
    const unsigned int first = (top > 0) ? (unsigned int)top : 0u;
    Rect rect = EMBED_CALL(skeletonview_row_rect, SkeletonviewCtx, .laid = laid, .at = laid->first);
    rect.y -= slide.up;
    for (unsigned int place = first; (place < shown->seen) && (rect.y < bottom); place += 1u)
    {
        const unsigned int at = shown->tree_seen[place];
        const R2dSkeletonTreeRow *const row = &shown->tree[at];
        const int lit = r2d_skeletonview_row_lit(shown, at, args->lit);
        if (lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect,
                       .color = palette->selection_idle);
        }
        EMBED_CALL(skeletonview_row_guides_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = rect, .at = at);
        // a search dims each node that does not match, and a constraint that moves nothing is dim too
        const int dims = (shown->searching && (row->matched == 0u)) || (row->inactive != 0u);
        const Rect arrow =
            EMBED_CALL(skeletonview_row_arrow, SkeletonviewCtx, .work = work, .rect = rect, .at = row->indent);
        const int name_x = EMBED_CALL(skeletonview_row_skin_draw, SkeletonviewCtx, .work = work, .shown = shown,
                                      .rect = rect, .at = at, .x = arrow.x + arrow.width);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = name_x,
                   .text = row->name + row->hidden,
                   .length = cellul.len(
                       &(CatenaFinitaCfg){.src = row->name + row->hidden, .cap = REDDO2D_CHAIN_BYTES - row->hidden}),
                   .color =
                       dims ? palette->text_3 : ((row->kind == REDDO2D_TREE_GROUP) ? palette->text_2 : palette->text));
        const Rect button = EMBED_CALL(skeletonview_row_key, SkeletonviewCtx, .rect = rect);
        if (row->key_state != R2D_SKELETON_EDITOR_KEY_OFF)
        {
            EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work, .rect = button, .at = row->key_state);
        }
        if (row->clip != R2D_SKELETON_TREE_CLIP_NONE)
        {
            EMBED_CALL(skeletonview_clip_draw, SkeletonviewCtx, .work = work,
                       .rect = EMBED_CALL(skeletonview_row_clip, SkeletonviewCtx, .rect = rect), .at = row->clip);
        }
        EMBED_CALL(skeletonview_notes_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = rect, .at = at);
        if (row->viewport != R2D_SKELETON_TREE_DOT_NONE)
        {
            EMBED_CALL(skeletonview_dot_draw, SkeletonviewCtx, .work = work,
                       .rect = EMBED_CALL(skeletonview_row_clip, SkeletonviewCtx, .rect = rect), .at = row->viewport);
        }
        if (row->dot != R2D_SKELETON_TREE_DOT_NONE)
        {
            EMBED_CALL(skeletonview_dot_draw, SkeletonviewCtx, .work = work, .rect = button, .at = row->dot);
        }
        rect.y += laid->row;
    }
}

void skeletonview_drawn(const WorkCfg *args)
{
    R2dSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    Position cursor = {0ULL, 0ULL};
    const unsigned long long lit =
        EMBED_CALL(r2d_text.cursor, R2dTextCfg, .key = shown.key, .cursor = &cursor) ? (cursor.line + 1ULL) : 0ULL;
    EMBED_CALL(r2d_view_panels.draw, R2dViewPanelsCfg, .work = args, .laid = &laid.panels);
    r2d_consoleview_draw(args, &laid.panels);
    EMBED_CALL(skeletonview_tree_bar_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_viewport_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.box))
    {
        EMBED_CALL(skeletonview_handles_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    }
    EMBED_CALL(skeletonview_bones_box_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_event_names_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_options_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_camera_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_rulers_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_modes_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_toast_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_paths_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_bar_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_sheet_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    const int graph = (shown.tab == R2D_SKELETON_EDITOR_GRAPH) &&
                      !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.ruler);
    if (graph)
    {
        EMBED_CALL(skeletonview_graph_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    }
    else
    {
        EMBED_CALL(skeletonview_sheet_rows_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid,
                   .lit = lit);
    }
    // while Sync is on, the other view draws in the other half of the foot
    R2dSkeletonEditorShown other = shown;
    SkeletonviewLaid other_laid = laid;
    const int synced = !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.other);
    if (synced)
    {
        EMBED_CALL(skeletonview_other_read, SkeletonviewCtx, .work = args, .shown = &shown, .shown_out = &other,
                   .laid_out = &other_laid);
        EMBED_CALL(skeletonview_sheet_draw, SkeletonviewCtx, .work = args, .shown = &other, .laid = &other_laid);
        if (other.tab == R2D_SKELETON_EDITOR_GRAPH)
        {
            EMBED_CALL(skeletonview_graph_draw, SkeletonviewCtx, .work = args, .shown = &other, .laid = &other_laid,
                       .lit = lit);
        }
        else
        {
            EMBED_CALL(skeletonview_sheet_rows_draw, SkeletonviewCtx, .work = args, .shown = &other,
                       .laid = &other_laid, .lit = lit);
        }
    }
    // a row that the foot of the Hierarchy cuts stays inside it
    WorkCfg hierarchy = *args;
    hierarchy.rect = laid.tree;
    EMBED_CALL(skeletonview_tree_draw, SkeletonviewCtx, .work = &hierarchy, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_parent_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_drawn_draw, SkeletonviewCtx, .work = &hierarchy, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_properties_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_bone_keys_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_slot_keys_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_event_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_constraint_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_choose_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.sheet))
    {
        EMBED_CALL(skeletonview_filter_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    }
    if (synced)
    {
        EMBED_CALL(skeletonview_filter_draw, SkeletonviewCtx, .work = args, .shown = &other, .laid = &other_laid);
    }
    EMBED_CALL(skeletonview_panes_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_bone_pane_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_duplicate_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_split_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_tree_edit_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_replace_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_picture_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_search_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_tree_filter_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_resize_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_paste_draw, SkeletonviewCtx, .work = args, .laid = &laid);
}
