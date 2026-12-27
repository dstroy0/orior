// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_bone_keys.c: the properties of a bone in the Inspector, under the name of the bone, as Spine lays them
// out. A row has Rotation, Scale and Reflection of Inherit. The next row has the field of Length, and the one after it
// has the icon, Name and Select. The last row has the color. The icon and the color open their panes
// (skeletonview_bone_pane.c). In animate mode the row of Inherit has its key button at the right, and a row above it
// has the checks of Separate.
//
// A property that is on stands on the ground of the selection. A property with a lock stands in the second text color,
// and a press on it changes nothing
#include "skeletonview_internal.h"

#define BONE_KEYS_ROWS 4
// the width of the field of Length
#define BONE_KEYS_FIELD 72

// the word before each row, and the word of each property
static const char *const s_bone_rows[BONE_KEYS_ROWS] = {"Inherit", "Length", "Icon", "Color"};
// the word before the row of Separate, and the words of its checks in the order of the tools from Translate on
#define BONE_KEYS_SEPARATES 3u
static const char s_bone_separate[] = "Separate";
static const char *const s_bone_separates[BONE_KEYS_SEPARATES] = {"Translate", "Scale", "Shear"};
_Static_assert(((R2D_SKELETONVIEW_BONE_SEPARATE + BONE_KEYS_SEPARATES) == R2D_SKELETONVIEW_BONE_PARTS) &&
                   (REDDO2D_TOOL_SCALE == (REDDO2D_TOOL_TRANSLATE + 1u)) &&
                   (REDDO2D_TOOL_SHEAR == (REDDO2D_TOOL_TRANSLATE + 2u)),
               "skeletonview_bone_keys.c: the checks of Separate are the last parts, in the order of the tools");
static const char *const s_bone_words[R2D_SKELETON_BONE_TURNS] = {"Rotation", "Scale", "Reflection", "Name", "Select"};
static const int s_bone_row_of[R2D_SKELETON_BONE_TURNS] = {0, 0, 0, 2, 2};
_Static_assert((R2D_SKELETON_BONE_ROTATION == 0u) && (R2D_SKELETON_BONE_SCALE == 1u) &&
                   (R2D_SKELETON_BONE_REFLECTION == 2u) && (R2D_SKELETON_BONE_NAME == 3u) &&
                   (R2D_SKELETON_BONE_SELECT == 4u) && (R2D_SKELETONVIEW_BONE_LENGTH == R2D_SKELETON_BONE_TURNS),
               "skeletonview_bone_keys.c: the words are in the order of the properties, and Length comes after them");

// the count of the rows, with the row of Separate where it shows
static int bone_keys_rows(const R2dSkeletonEditorShown *shown)
{
    return BONE_KEYS_ROWS + ((shown->bone.separating != 0) ? 1 : 0);
}

int skeletonview_bone_keys_height(const SkeletonviewCtx *args)
{
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    // an Inspector with no room for the name and the rows shows none of them
    const int rows = bone_keys_rows(args->shown);
    const int fits = args->shown->bone.offered && (args->laid->inspector.height >= ((rows + 1) * bar));
    return fits ? (rows * bar) : 0;
}

// The width of the widest word before a row. The word of Separate counts in each mode, and thus the rows keep their
// places
static int bone_keys_column(const WorkCfg *work)
{
    int most = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_bone_separate);
    for (unsigned int row = 0u; row < BONE_KEYS_ROWS; row += 1u)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_bone_rows[row]);
        most = (own > most) ? own : most;
    }
    return most;
}

void skeletonview_bone_keys_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int height =
        skeletonview_bone_keys_height(&(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = laid});
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int first = laid->inspector.y + bar;
    const int separating = (height != 0) && (args->shown->bone.separating != 0);
    const int top = first + (separating ? bar : 0);
    const int left = laid->inspector.x + pad + bone_keys_column(work) + gap;
    // the button of the icon is a square before Name
    const int high = bar - (2 * gap);
    int places[BONE_KEYS_ROWS] = {left, left, left + high + gap, left};
    for (unsigned int at = 0u; at < R2D_SKELETON_BONE_TURNS; at += 1u)
    {
        const int row = s_bone_row_of[at];
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_bone_words[at]);
        laid->bone_keys[at] =
            (height != 0) ? (Rect){places[row], top + (row * bar) + gap, width, bar - (2 * gap)} : (Rect){0, 0, 0, 0};
        places[row] += width + gap;
    }
    const int field = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = BONE_KEYS_FIELD);
    const Rect none = {0, 0, 0, 0};
    laid->bone_keys[R2D_SKELETONVIEW_BONE_LENGTH] = (height != 0) ? (Rect){left, top + bar + gap, field, high} : none;
    laid->bone_keys[R2D_SKELETONVIEW_BONE_ICON] =
        (height != 0) ? (Rect){left, top + (2 * bar) + gap, high, high} : none;
    laid->bone_keys[R2D_SKELETONVIEW_BONE_COLOR] =
        (height != 0) ? (Rect){left, top + (3 * bar) + gap, field, high} : none;
    int across = left;
    for (unsigned int at = 0u; at < BONE_KEYS_SEPARATES; at += 1u)
    {
        const int width =
            EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_bone_separates[at]);
        laid->bone_keys[R2D_SKELETONVIEW_BONE_SEPARATE + at] =
            separating ? (Rect){across, first + gap, width, high} : none;
        across += width + gap;
    }
    const int keying = (height != 0) && (args->shown->bone.inherit_state != R2D_SKELETON_EDITOR_KEY_OFF);
    laid->bone_keys[R2D_SKELETONVIEW_BONE_KEYING] =
        keying ? (Rect){laid->inspector.x + laid->inspector.width - pad - high, top + gap, high, high} : none;
}

int skeletonview_bone_keys_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_BONE_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->bone_keys[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_BONE_KEYS + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_bone_keys_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_BONE_KEYS) || (index >= (R2D_SKELETONVIEW_BONE_KEYS + R2D_SKELETONVIEW_BONE_PARTS)))
    {
        return WORK_PASSED;
    }
    const unsigned int at = index - R2D_SKELETONVIEW_BONE_KEYS;
    if (at == R2D_SKELETONVIEW_BONE_LENGTH)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_LENGTH);
        return WORK_TAKEN;
    }
    if (at >= R2D_SKELETONVIEW_BONE_SEPARATE)
    {
        return EMBED_CALL(r2d_skeleton_bone_keys.separated, R2dSkeletonEditorCfg,
                          .tool = (at - R2D_SKELETONVIEW_BONE_SEPARATE) + REDDO2D_TOOL_TRANSLATE)
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (at == R2D_SKELETONVIEW_BONE_KEYING)
    {
        return EMBED_CALL(r2d_skeleton_bone_keys.keyed, R2dSkeletonEditorCfg, .key = EMBED_NULL) ? WORK_EDITED
                                                                                                 : WORK_TAKEN;
    }
    if ((at == R2D_SKELETONVIEW_BONE_ICON) || (at == R2D_SKELETONVIEW_BONE_COLOR))
    {
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg,
                   .at =
                       (at == R2D_SKELETONVIEW_BONE_ICON) ? R2D_SKELETON_BONE_PANE_ICON : R2D_SKELETON_BONE_PANE_COLOR);
        return WORK_TAKEN;
    }
    return EMBED_CALL(r2d_skeleton_bone_keys.turned, R2dSkeletonEditorCfg, .at = at) ? WORK_EDITED : WORK_TAKEN;
}

void skeletonview_bone_keys_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    const Rect field = laid->bone_keys[R2D_SKELETONVIEW_BONE_LENGTH];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = field))
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    int top = laid->inspector.y + bar;
    const int separating = shown->bone.separating != 0;
    const int rows = bone_keys_rows(shown);
    for (int row = 0; row < rows; row += 1)
    {
        const Rect rect = {laid->inspector.x, top, laid->inspector.width, bar};
        // the row of Separate comes first where it shows
        const char *const word = (separating && (row == 0)) ? s_bone_separate : s_bone_rows[row - (separating ? 1 : 0)];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){rect.x, rect.y, rect.width, 1},
                   .color = palette->line);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + pad, .text = word,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES),
                   .color = palette->text_2);
        top += bar;
    }
    for (unsigned int at = 0u; separating && (at < BONE_KEYS_SEPARATES); at += 1u)
    {
        // a check is on or off, and so 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = laid->bone_keys[R2D_SKELETONVIEW_BONE_SEPARATE + at], .text = s_bone_separates[at],
                   .lit = (unsigned long long)((shown->bone.separate >> (REDDO2D_TOOL_TRANSLATE + at)) & 1u));
    }
    for (unsigned int at = 0u; at < R2D_SKELETON_BONE_TURNS; at += 1u)
    {
        const Rect rect = laid->bone_keys[at];
        const int on = ((shown->bone.on >> at) & 1u) != 0u;
        const int locked = ((shown->bone.locked >> at) & 1u) != 0u;
        if (!locked)
        {
            // a property is on or off, and so 1 or 0
            EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = rect, .text = s_bone_words[at],
                       .lit = (unsigned long long)on);
            continue;
        }
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect,
                   .color = on ? palette->selection_idle : palette->surface);
        EMBED_CALL(
            skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + pad, .text = s_bone_words[at],
            .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_bone_words[at], .cap = REDDO2D_CHAIN_BYTES),
            .color = palette->text_3);
    }
    if (shown->bone.inherit_state != R2D_SKELETON_EDITOR_KEY_OFF)
    {
        EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work,
                   .rect = laid->bone_keys[R2D_SKELETONVIEW_BONE_KEYING], .at = shown->bone.inherit_state);
    }
    // the button of the open pane is lit
    const Rect icon = laid->bone_keys[R2D_SKELETONVIEW_BONE_ICON];
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = icon,
               .color = (shown->picker.pane == R2D_SKELETON_BONE_PANE_ICON) ? palette->selection : palette->well);
    EMBED_CALL(skeletonview_bone_icon_draw, SkeletonviewCtx, .work = work, .rect = icon, .text = shown->bone.icon,
               .color = palette->text);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = laid->bone_keys[R2D_SKELETONVIEW_BONE_COLOR],
               .color = 0xff000000u | (shown->bone.color >> 8u));
    const int open = shown->field_open && (shown->field == R2D_SKELETON_FIELD_LENGTH);
    const char *const text = open ? shown->field_text : shown->bone.length;
    const unsigned long long length =
        open ? (unsigned long long)shown->field_length
             : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown, .rect = field, .text = text,
               .length = length, .lit = (unsigned long long)open);
}
