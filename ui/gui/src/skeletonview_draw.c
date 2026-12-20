// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_draw.c: the draw of the skeleton editor. The viewport comes first, then the mode switch over it, then
// the toolbar, the Dopesheet or the Graph, and the tree. The draw reads the cursor of the text once, and lights the
// bone and the row of its statement
#include "skeletonview_internal.h"

#include "../../../includes/arith/arith.h"
#include "../../../includes/editor/view.h"
#include "preview.h"

// The key button `rect` of the state `at`, CLI_SKELETON_EDITOR_KEY_*: a square of half its side in its middle. It is
// green for no key, red for a key, and yellow for a change that no key holds. A button with no lit bone stands in the
// line color
EMBED_INLINE void skeletonview_key_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const Color colors[4] = {palette->line, palette->dot_up, palette->dot_failed, palette->dot_stopping};
    const int side = args->rect.width / 2;
    const int inset = (args->rect.width - side) / 2;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){args->rect.x + inset, args->rect.y + inset, side, side}, .color = colors[args->at & 3u]);
}

// The visibility dot of a skin in `rect`: a square in the line color, filled in the text color where `at` is 1
EMBED_INLINE void skeletonview_dot_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const int side = args->rect.width / 2;
    const int inset = (args->rect.width - side) / 2;
    const Rect dot = {args->rect.x + inset, args->rect.y + inset, side, side};
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = dot, .color = palette->line);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){dot.x + 1, dot.y + 1, dot.width - 2, dot.height - 2},
               .color = (args->at != 0u) ? palette->text : palette->surface);
}

// The toolbar drawn: its ground and the line over it, then each word. The picked tool and axes stand on the hover's
// ground. In animate mode a key button follows each tool, and Auto Key stands on the hover's ground where it is on
EMBED_INLINE void skeletonview_bar_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->bar, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->bar.x, laid->bar.y, laid->bar.width, 1}, .color = palette->line);
    // a pick is 1 or 0
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->posing,
               .text = gui_skeletonview_pose, .lit = (unsigned long long)(args->shown->tool == CLI_SKELETON_TOOL_POSE));
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_WORDS; at += 1u)
    {
        const int picked = (at == args->shown->tool) || (at == GUI_SKELETONVIEW_TOOLS + args->shown->axes);
        // a pick is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->words[at],
                   .text = gui_skeletonview_words[at], .lit = (unsigned long long)picked);
    }
    if (args->shown->mode != CLI_SKELETON_EDITOR_ANIMATE)
    {
        return;
    }
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_TOOLS; at += 1u)
    {
        EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work, .rect = laid->keying[at],
                   .at = args->shown->key_states[at]);
    }
    // Auto Key is on or off, and so 1 or 0
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->automatic,
               .text = gui_skeletonview_auto, .lit = (unsigned long long)(args->shown->auto_key != 0));
}

// the mode switch drawn at the top left of the viewport, each word on the surface and the mode on the hover's ground
EMBED_INLINE void skeletonview_modes_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_MODES; at += 1u)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->laid->modes[at],
                   .color = work->palette->surface);
        // a pick is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = args->laid->modes[at],
                   .text = gui_skeletonview_modes[at], .lit = (unsigned long long)(at == args->shown->mode));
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
    const CliSkeletonEditorShown *const shown = args->shown;
    const CliSheetHead *const head = shown->head;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->viewport, .color = palette->well);
    if (head->refusal_length != 0u)
    {
        const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
        const int line = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_BAR);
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
    const CliSheetFrame *const frame = shown->frame;
    // the offsets and the sizes of a frame are a few thousand pixels, far inside a float
    const float top = (float)head->height - (float)frame->offset_y - (float)frame->height;
    const Rect place = {
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->offset_x,
                   .start = laid->box.x),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = top, .start = laid->box.y),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->width, .start = 0),
        EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = (float)frame->height, .start = 0)};
    EMBED_CALL(gui_preview_image.draw, GuiPreviewImageCfg, .raster = work->raster, .place = place,
               .clip = laid->viewport,
               .source = (CliPreviewImage){frame->page, frame->x, frame->y, frame->width, frame->height},
               .row = cli_skeleton_editor_row);
    EMBED_CALL(skeletonview_outlines_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid);
    for (unsigned int at = 0u; at < head->bones; at += 1u)
    {
        const Reddo2dBakeBone *const bone = &shown->bones[at];
        // the line of the cursor is the line of a statement, from 1, and 0 for none
        const int picked =
            (shown->bone_picks != NULL) && (((shown->bone_picks[at / 64u] >> (at % 64u)) & 1ULL) != 0ULL);
        const int lit = ((unsigned long long)head->bone_lines[at] == args->lit) || picked;
        EMBED_CALL(
            raster_color_x_0.line, RasterColorX0Cfg, .raster = work->raster,
            .x0 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x0, .start = laid->box.x),
            .y0 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y0, .start = laid->box.y),
            .x1 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->x1, .start = laid->box.x),
            .y1 =
                EMBED_CALL(skeletonview_placed, SkeletonviewCtx, .laid = laid, .place = bone->y1, .start = laid->box.y),
            .color = lit ? palette->signal : palette->link, .clip = laid->viewport);
    }
}

// The Favor group of the Graph: the mode button with the word of the mode, then the slider. The slider is a line
// with a mark at its middle and a knob at its place, kept inside the line. The knob is lit while a drag holds it.
// The heart comes last. Lock, Refresh and Select follow the controls of the playback
EMBED_INLINE void skeletonview_favor_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliSkeletonEditorShown *const shown = args->shown;
    const Rect *const favoring = args->laid->favoring;
    const unsigned int mode = (shown->graph_favor_mode < GUI_SKELETONVIEW_FAVOR_WORDS) ? shown->graph_favor_mode : 0u;
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = favoring[0],
               .text = gui_skeletonview_favor_words[mode], .lit = 0ULL);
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

// The field `at` of the bar, CLI_SKELETON_FIELD_*, on the well's ground. It shows its number, or the digits typed while
// it is open. The digits stand on the hover's ground while they are whole as the selection. A caret follows the digits
// of the open field
EMBED_INLINE void skeletonview_field_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const CliSkeletonEditorShown *const shown = args->shown;
    const Rect rect = args->laid->fields[args->at];
    if (rect.width <= 0)
    {
        return;
    }
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int open = shown->field_open && (shown->field == args->at);
    const unsigned int number =
        (args->at == CLI_SKELETON_FIELD_FRAME) ? shown->at : shown->loop_ends[args->at - CLI_SKELETON_FIELD_START];
    char digits[24];
    VerbaLinea line = {digits, sizeof(digits), 0u, NULL, NULL, 0u};
    if (!open && (number != REDDO2D_NONE))
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    const char *const text = open ? shown->field_text : digits;
    const unsigned long long length = open ? (unsigned long long)shown->field_length : line.at;
    const float wide =
        ((work->glyphs != NULL) && (length != 0ULL))
            ? EMBED_CALL(glyphs_face_size.text_width, GlyphsFaceSizeCfg, .glyphs = work->glyphs, .face = FACE_HEAD,
                         .size = EMBED_CALL(skeletonview_size, SkeletonviewCtx, .work = work), .text = text,
                         .length = length)
            : 0.0f;
    // the width of a few digits is a few dozen pixels, far inside an int
    const int across = (int)arith_ceil_f32(wide);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = palette->well);
    if (open && shown->field_selected && (length != 0ULL))
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){rect.x + pad, rect.y, across, rect.height}, .color = palette->hover);
    }
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + pad, .text = text,
               .length = length, .color = palette->text);
    if (open)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){rect.x + pad + across, rect.y + (pad / 2), 1, rect.height - pad},
                   .color = palette->text);
    }
}

// The Dopesheet drawn in animate mode: its ground and the line over it, then each control of the playback. A control
// that plays, and the loop where it is on, stand on the hover's ground. Then come the lock and its words, the frame on
// show and the name of the active animation. The rows and the keys under them draw in skeletonview_sheet.c
EMBED_INLINE void skeletonview_sheet_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->sheet))
    {
        return;
    }
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->sheet, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->sheet.x, laid->sheet.y, laid->sheet.width, 1}, .color = palette->line);
    const int lit[GUI_SKELETONVIEW_CONTROLS] = {0, 0, shown->playing < 0, shown->playing > 0, 0, 0, shown->loop};
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_CONTROLS; at += 1u)
    {
        // a lit control is 1 or 0
        EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = laid->controls[at],
                   .text = gui_skeletonview_icons[at], .lit = (unsigned long long)(lit[at] != 0));
    }
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_TABS; at += 1u)
    {
        // a tab on show is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->tabs[at],
                   .text = gui_skeletonview_tabs[at], .lit = (unsigned long long)(at == shown->tab));
    }
    const int plotted = shown->tab == CLI_SKELETON_EDITOR_GRAPH;
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_PLOT_WORDS); at += 1u)
    {
        // Auto is on or off, and so 1 or 0. Frame is a press, and never lit
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->plotting[at],
                   .text = gui_skeletonview_plot_words[at],
                   .lit = (unsigned long long)((at == 1u) && shown->graph_auto));
    }
    // A curve button stands lit where each selected key of the Graph has its curve. A curve past bezier marks keys of
    // more than one curve
    unsigned int curve = REDDO2D_NONE;
    // Automatic and Separate stand lit where each selected key has the state, and a selection lights them
    unsigned int states[2] = {1u, 1u};
    unsigned int selected = 0u;
    for (unsigned int at = 0u; plotted && (at < shown->graph_key_count); at += 1u)
    {
        const CliSkeletonGraphKey *const key = &shown->graph_keys[at];
        const unsigned int first = (curve == REDDO2D_NONE) ? key->curve : curve;
        curve = (key->selected == 0u) ? curve : ((key->curve == first) ? first : (REDDO2D_CURVE_BEZIER + 1u));
        states[0] &= (key->selected == 0u) || (key->automatic != 0u);
        states[1] &= (key->selected == 0u) || (key->separate != 0u);
        selected |= key->selected;
    }
    if (laid->foot.height != 0)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = (Rect){laid->foot.x, laid->foot.y, laid->foot.width, 1}, .color = palette->line);
    }
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_CURVE_WORDS); at += 1u)
    {
        // a lit curve button is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->curving[at],
                   .text = gui_skeletonview_curve_words[at], .lit = (unsigned long long)(at == curve));
    }
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_PRESET_WORDS); at += 1u)
    {
        // the states light, 1 or 0, and the other presets are presses that never light
        const unsigned int lit = (at < 2u) && (selected != 0u) && (states[(at < 2u) ? at : 0u] != 0u);
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->shaping[at],
                   .text = gui_skeletonview_preset_words[at], .lit = (unsigned long long)lit);
    }
    // an axis on, and Snapping on, light
    const unsigned int snaps[GUI_SKELETONVIEW_SNAP_WORDS] = {shown->graph_axes & CLI_SKELETON_GRAPH_LEFT_RIGHT,
                                                             shown->graph_axes & CLI_SKELETON_GRAPH_UP_DOWN,
                                                             (unsigned int)shown->graph_snapping};
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_SNAP_WORDS); at += 1u)
    {
        // a lit button is 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->snapping[at],
                   .text = gui_skeletonview_snap_words[at], .lit = (unsigned long long)(snaps[at] != 0u));
    }
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_HANDLE_WORDS); at += 1u)
    {
        // the handle mode in use is lit, 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->handling[at],
                   .text = gui_skeletonview_handle_words[at], .lit = (unsigned long long)(at == shown->graph_shape));
    }
    for (unsigned int at = 0u; plotted && (at < GUI_SKELETONVIEW_STORE_WORDS); at += 1u)
    {
        // Store is lit, 1 or 0, while the store holds, and Swap is a press that never lights
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->storing[at],
                   .text = gui_skeletonview_store_words[at],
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
    const int toggles[GUI_SKELETONVIEW_SHIFT_WORDS] = {shown->sheet_shift, shown->sheet_offset, shown->sheet_adjust};
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_SHIFT_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->shifting[at],
                   .text = gui_skeletonview_shift_words[at], .lit = (unsigned long long)(toggles[at] != 0));
    }
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_CLIP_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->clipping[at],
                   .text = gui_skeletonview_clip_words[at], .lit = 0ULL);
    }
    // the lock is lit, 1 or 0, and shut while it holds
    const Rect *const locking = laid->locking;
    EMBED_CALL(skeletonview_control_draw, SkeletonviewCtx, .work = work, .rect = locking[0],
               .text = shown->locked ? "lock" : "unlock", .lit = (unsigned long long)(shown->locked != 0));
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_LOCK_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = locking[at + 1u],
                   .text = gui_skeletonview_lock_words[at], .lit = 0ULL);
    }
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->current, .text = "Current",
               .lit = (unsigned long long)(shown->sheet_current != 0));
    for (unsigned int at = 0u; at < GUI_SKELETONVIEW_LOOP_WORDS; at += 1u)
    {
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->looping[at],
                   .text = gui_skeletonview_loop_words[at],
                   .lit = (unsigned long long)(shown->loop_ends[at] != REDDO2D_NONE));
    }
    for (unsigned int at = 0u; at < CLI_SKELETON_FIELDS; at += 1u)
    {
        EMBED_CALL(skeletonview_field_draw, SkeletonviewCtx, .work = work, .shown = shown, .laid = laid, .at = at);
    }
    // the name of the animation follows the last field on show
    const Rect end = laid->fields[CLI_SKELETON_FIELD_END];
    const Rect last = (end.width > 0) ? end : laid->fields[CLI_SKELETON_FIELD_FRAME];
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = laid->head,
               .x = last.x + last.width + (2 * pad), .text = shown->span->name,
               .length = cellul.len(&(CatenaFinitaCfg){.src = shown->span->name, .cap = REDDO2D_CHAIN_BYTES}),
               .color = palette->text_2);
}

// the row `at` of the tree, from the first row on show
EMBED_INLINE Rect skeletonview_row_rect(const SkeletonviewCtx *args)
{
    const SkeletonviewLaid *const laid = args->laid;
    // a tree holds a few thousand rows at most, and the place of a row is far inside an int
    const int down = ((int)args->at - (int)laid->first) * laid->row;
    return (Rect){laid->tree.x, laid->tree.y + down, laid->tree.width, laid->row};
}

// The tree drawn: its ground and the line at its left, then each row on show, stepped in by its depth. A group stands
// in the second text color. The picked group stands on the hover's ground. With no group picked, each record whose
// statement holds the cursor of the text stands there
EMBED_INLINE void skeletonview_tree_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const CliSkeletonEditorShown *const shown = args->shown;
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->tree, .color = palette->surface);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = (Rect){laid->tree.x, laid->tree.y, 1, laid->tree.height}, .color = palette->line);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_PAD);
    const int indent =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = GUI_SKELETONVIEW_INDENT);
    const int bottom = laid->tree.y + laid->tree.height;
    Rect rect = EMBED_CALL(skeletonview_row_rect, SkeletonviewCtx, .laid = laid, .at = laid->first);
    for (unsigned int at = laid->first; (at < shown->rows) && (rect.y < bottom); at += 1u)
    {
        const CliSkeletonTreeRow *const row = &shown->tree[at];
        // a group shares the line of its first record. Thus only a press on the group lights it
        const int lit = (shown->picked_row != REDDO2D_NONE) ? (at == shown->picked_row)
                                                            : ((row->kind != REDDO2D_TREE_GROUP) && (row->line != 0u) &&
                                                               ((unsigned long long)row->line == args->lit));
        if (lit)
        {
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = palette->hover);
        }
        // a depth is CLI_SKELETON_EDITOR_TREE_DEEPEST at most
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect,
                   .x = rect.x + pad + ((int)row->depth * indent), .text = row->name,
                   .length = cellul.len(&(CatenaFinitaCfg){.src = row->name, .cap = REDDO2D_CHAIN_BYTES}),
                   .color = (row->kind == REDDO2D_TREE_GROUP) ? palette->text_2 : palette->text);
        const Rect button = EMBED_CALL(skeletonview_row_key, SkeletonviewCtx, .rect = rect);
        if (row->key_state != CLI_SKELETON_EDITOR_KEY_OFF)
        {
            EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work, .rect = button, .at = row->key_state);
        }
        if (row->dot != CLI_SKELETON_TREE_DOT_NONE)
        {
            EMBED_CALL(skeletonview_dot_draw, SkeletonviewCtx, .work = work, .rect = button,
                       .at = row->dot == CLI_SKELETON_TREE_DOT_ON);
        }
        rect.y += laid->row;
    }
}

void skeletonview_drawn(const WorkCfg *args)
{
    CliSkeletonEditorShown shown;
    SkeletonviewLaid laid;
    EMBED_CALL(skeletonview_read, SkeletonviewCtx, .work = args, .shown_out = &shown, .laid_out = &laid);
    // the lines of a skeleton count from 1, and the line of the cursor from 0
    Position cursor = {0ULL, 0ULL};
    const unsigned long long lit =
        EMBED_CALL(view_cursor_table.cursor, ViewCursorCfg, .key = shown.key, .cursor = &cursor) ? (cursor.line + 1ULL)
                                                                                                 : 0ULL;
    EMBED_CALL(skeletonview_viewport_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_bones_box_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_modes_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_paths_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_bar_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_sheet_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    const int graph = (shown.tab == CLI_SKELETON_EDITOR_GRAPH) &&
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
    CliSkeletonEditorShown other = shown;
    SkeletonviewLaid other_laid = laid;
    const int synced = !EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.other);
    if (synced)
    {
        EMBED_CALL(skeletonview_other_read, SkeletonviewCtx, .work = args, .shown = &shown, .shown_out = &other,
                   .laid_out = &other_laid);
        EMBED_CALL(skeletonview_sheet_draw, SkeletonviewCtx, .work = args, .shown = &other, .laid = &other_laid);
        if (other.tab == CLI_SKELETON_EDITOR_GRAPH)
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
    EMBED_CALL(skeletonview_tree_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid, .lit = lit);
    EMBED_CALL(skeletonview_properties_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    if (!EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid.sheet))
    {
        EMBED_CALL(skeletonview_filter_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    }
    if (synced)
    {
        EMBED_CALL(skeletonview_filter_draw, SkeletonviewCtx, .work = args, .shown = &other, .laid = &other_laid);
    }
    EMBED_CALL(skeletonview_preview_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
    EMBED_CALL(skeletonview_preferences_draw, SkeletonviewCtx, .work = args, .shown = &shown, .laid = &laid);
}
