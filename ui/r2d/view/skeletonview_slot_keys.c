// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_slot_keys.c: the properties of a `slot` in the Inspector, under the name of the `slot`, as Spine lays
// them out. The row of Color has the button of the color, and that of the dark color with Tint Black on. The
// key button follows in animate mode, and Tint Black stands at the right end. The row of Blending has the blend. The
// buttons of the colors and of the blend open their panes (skeletonview_bone_pane.c).
//
// The left half of the button of the color shows it with its alpha, over the squares of a clear ground. The right half
// shows it with no alpha. In animate mode a row above has the check Alpha of Separate. With the check on, the two
// halves are two buttons, and each has its own key button.
//
// Tint Black and Blending belong to the setup pose. In animate mode they stand in the second text color, and a press on
// them changes nothing
#include "skeletonview_internal.h"

#define SLOT_KEYS_ROWS 2
// the width of a button of a color, and the side of a square of the clear ground
#define SLOT_KEYS_COLOR 26
#define SLOT_KEYS_SQUARE 4

static const char s_slot_separate[] = "Separate";
static const char s_slot_alpha[] = "Alpha";
static const char s_slot_tint[] = "Tint Black";
static const char *const s_slot_rows[SLOT_KEYS_ROWS] = {"Color", "Blending"};
// the names of the blends as Spine shows them, in the order of their codes
static const char *const s_slot_blends[R2D_SKELETON_SLOT_BLENDS] = {"Normal", "Additive", "Multiply", "Screen"};

const char *skeletonview_slot_blend(const SkeletonviewCtx *args)
{
    return s_slot_blends[(args->at < R2D_SKELETON_SLOT_BLENDS) ? args->at : 0u];
}

// the count of the rows, with the row of Separate where it shows
static int slot_keys_rows(const R2dSkeletonEditorShown *shown)
{
    return SLOT_KEYS_ROWS + ((shown->slot.animates != 0) ? 1 : 0);
}

int skeletonview_slot_keys_height(const SkeletonviewCtx *args)
{
    const int bar =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_BAR);
    const int rows = slot_keys_rows(args->shown);
    // an Inspector with no room for the name and the rows shows none of them
    const int fits = args->shown->slot.offered && (args->laid->inspector.height >= ((rows + 1) * bar));
    return fits ? (rows * bar) : 0;
}

// the width of the widest word before a row
static int slot_keys_column(const WorkCfg *work)
{
    int most = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_slot_separate);
    for (unsigned int row = 0u; row < SLOT_KEYS_ROWS; row += 1u)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_slot_rows[row]);
        most = (own > most) ? own : most;
    }
    return most;
}

void skeletonview_slot_keys_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const R2dSkeletonSlotShown *const slot = &args->shown->slot;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_SLOT_PARTS; at += 1u)
    {
        laid->slot_keys[at] = (Rect){0, 0, 0, 0};
    }
    if (skeletonview_slot_keys_height(&(SkeletonviewCtx){.work = work, .shown = args->shown, .laid = laid}) == 0)
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int wide = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SLOT_KEYS_COLOR);
    const int high = bar - (2 * gap);
    const int left = laid->inspector.x + pad + slot_keys_column(work) + gap;
    int top = laid->inspector.y + bar + gap;
    if (slot->animates)
    {
        const int width = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_slot_alpha);
        laid->slot_keys[R2D_SKELETONVIEW_SLOT_SEPARATE] = (Rect){left, top, width, high};
        top += bar;
    }
    // The parts of the row of the color from the left, each with its width, 0 where it does not show. With Separate
    // off, the one key button comes after the dark color
    const int dark = slot->tinted ? wide : 0;
    const int key = slot->animates ? high : 0;
    const unsigned int parts[5] = {R2D_SKELETONVIEW_SLOT_COLOR, R2D_SKELETONVIEW_SLOT_KEYING,
                                   R2D_SKELETONVIEW_SLOT_OPAQUE, R2D_SKELETONVIEW_SLOT_DARK,
                                   slot->separate ? R2D_SKELETONVIEW_SLOT_KEYING_COLOR : R2D_SKELETONVIEW_SLOT_KEYING};
    const int widths[5] = {slot->separate ? wide : (2 * wide), slot->separate ? key : 0, slot->separate ? wide : 0,
                           dark, key};
    int across = left;
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        if (widths[at] != 0)
        {
            laid->slot_keys[parts[at]] = (Rect){across, top, widths[at], high};
            across += widths[at] + gap;
        }
    }
    // Tint Black keeps its place at the right end, or comes after the last part in a narrow Inspector
    const int tint = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_slot_tint);
    const int right = (laid->inspector.x + laid->inspector.width) - pad - tint;
    laid->slot_keys[R2D_SKELETONVIEW_SLOT_TINT] = (Rect){(right > across) ? right : across, top, tint, high};
    top += bar;
    int blend = 0;
    for (unsigned int at = 0u; at < R2D_SKELETON_SLOT_BLENDS; at += 1u)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = s_slot_blends[at]);
        blend = (own > blend) ? own : blend;
    }
    laid->slot_keys[R2D_SKELETONVIEW_SLOT_BLEND] = (Rect){left, top, blend, high};
}

int skeletonview_slot_keys_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_SLOT_PARTS; at += 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->slot_keys[at], .x = work->x,
                       .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_SLOT_KEYS + at;
            return 1;
        }
    }
    return 0;
}

unsigned int skeletonview_slot_keys_press(const SkeletonviewCtx *args)
{
    const unsigned int index = args->work->index;
    if ((index < R2D_SKELETONVIEW_SLOT_KEYS) || (index >= (R2D_SKELETONVIEW_SLOT_KEYS + R2D_SKELETONVIEW_SLOT_PARTS)))
    {
        return WORK_PASSED;
    }
    const R2dSkeletonSlotShown *const slot = &args->shown->slot;
    const unsigned int at = index - R2D_SKELETONVIEW_SLOT_KEYS;
    int edited = 0;
    switch (at)
    {
    case R2D_SKELETONVIEW_SLOT_SEPARATE:
        edited = EMBED_CALL(r2d_skeleton_slot.separated, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        break;
    case R2D_SKELETONVIEW_SLOT_KEYING:
        // the button beside the color with its alpha keys the alpha while Separate is on
        edited = EMBED_CALL(r2d_skeleton_slot.keyed, R2dSkeletonEditorCfg,
                            .at = slot->separate ? R2D_SKELETON_SLOT_ALPHA : R2D_SKELETON_SLOT_COLOR);
        break;
    case R2D_SKELETONVIEW_SLOT_KEYING_COLOR:
        edited = EMBED_CALL(r2d_skeleton_slot.keyed, R2dSkeletonEditorCfg, .at = R2D_SKELETON_SLOT_COLOR);
        break;
    case R2D_SKELETONVIEW_SLOT_TINT:
        edited = EMBED_CALL(r2d_skeleton_slot.tinted, R2dSkeletonEditorCfg, .key = EMBED_NULL);
        break;
    case R2D_SKELETONVIEW_SLOT_BLEND:
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg,
                   .at = slot->locked ? R2D_SKELETON_BONE_PANE_NONE : R2D_SKELETON_BONE_PANE_BLEND);
        break;
    case R2D_SKELETONVIEW_SLOT_DARK:
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_BONE_PANE_DARK);
        break;
    default:
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_BONE_PANE_SLOT);
        break;
    }
    return edited ? WORK_EDITED : WORK_TAKEN;
}

void skeletonview_clear_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Rect rect = args->rect;
    // the two grays of the squares that stand for a clear ground
    static const unsigned int s_grays[2] = {0x99u, 0x66u};
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = SLOT_KEYS_SQUARE);
    const unsigned int alpha = args->at & 0xffu;
    Color colors[2] = {0xff000000u, 0xff000000u};
    for (unsigned int ground = 0u; ground < 2u; ground += 1u)
    {
        for (unsigned int channel = 0u; channel < 3u; channel += 1u)
        {
            const unsigned int light = (args->color >> (8u * channel)) & 0xffu;
            // the two products of bytes stay under 2^17
            const unsigned int mixed = ((light * alpha) + (s_grays[ground] * (255u - alpha)) + 127u) / 255u;
            colors[ground] |= mixed << (8u * channel);
        }
    }
    for (int y = 0; y < rect.height; y += side)
    {
        const int high = ((y + side) < rect.height) ? side : (rect.height - y);
        for (int x = 0; x < rect.width; x += side)
        {
            const int wide = ((x + side) < rect.width) ? side : (rect.width - x);
            // the squares go by their places in the window, and thus rows of them join
            const int odd = (((rect.x + x) / side) + ((rect.y + y) / side)) & 1;
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                       .rect = (Rect){rect.x + x, rect.y + y, wide, high}, .color = colors[odd]);
        }
    }
}

void skeletonview_word_locked_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = args->rect,
               .color = (args->lit != 0ULL) ? palette->selection_idle : palette->surface);
    EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = args->rect, .x = args->rect.x + pad,
               .text = args->text,
               .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = args->text, .cap = REDDO2D_CHAIN_BYTES),
               .color = palette->text_3);
}

// the word `text` of a property in `rect`, lit where it is on. A property with a lock stands in the third text color
static void slot_word_draw(const SkeletonviewCtx *args)
{
    if (args->shown->slot.locked)
    {
        skeletonview_word_locked_draw(args);
        return;
    }
    skeletonview_word_draw(args);
}

void skeletonview_slot_keys_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonSlotShown *const slot = &args->shown->slot;
    const Rect color = laid->slot_keys[R2D_SKELETONVIEW_SLOT_COLOR];
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = color))
    {
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int rows = slot_keys_rows(args->shown);
    int top = laid->inspector.y + bar;
    for (int row = 0; row < rows; row += 1)
    {
        const Rect rect = {laid->inspector.x, top, laid->inspector.width, bar};
        // the row of Separate comes first where it shows
        const int own = row - (rows - SLOT_KEYS_ROWS);
        const char *const word = (own < 0) ? s_slot_separate : s_slot_rows[own];
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){rect.x, rect.y, rect.width, 1},
                   .color = palette->line);
        EMBED_CALL(skeletonview_text, SkeletonviewCtx, .work = work, .rect = rect, .x = rect.x + pad, .text = word,
                   .length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = word, .cap = REDDO2D_CHAIN_BYTES),
                   .color = palette->text_2);
        top += bar;
    }
    if (slot->animates)
    {
        // a check is on or off, and so 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work,
                   .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_SEPARATE], .text = s_slot_alpha,
                   .lit = (unsigned long long)(slot->separate != 0));
        EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work,
                   .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_KEYING],
                   .at = slot->states[slot->separate ? R2D_SKELETON_SLOT_ALPHA : R2D_SKELETON_SLOT_COLOR]);
    }
    const Color opaque = 0xff000000u | (slot->color >> 8u);
    // with Separate off, the right half of the one button has no alpha
    const int half = slot->separate ? color.width : (color.width / 2);
    EMBED_CALL(skeletonview_clear_draw, SkeletonviewCtx, .work = work,
               .rect = (Rect){color.x, color.y, half, color.height}, .color = opaque, .at = slot->color & 0xffu);
    EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
               .rect = slot->separate ? laid->slot_keys[R2D_SKELETONVIEW_SLOT_OPAQUE]
                                      : (Rect){color.x + half, color.y, color.width - half, color.height},
               .color = opaque);
    if (slot->separate)
    {
        EMBED_CALL(skeletonview_key_draw, SkeletonviewCtx, .work = work,
                   .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_KEYING_COLOR],
                   .at = slot->states[R2D_SKELETON_SLOT_COLOR]);
    }
    if (slot->tinted)
    {
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_DARK], .color = 0xff000000u | slot->dark);
    }
    // the button of the open pane is lit
    EMBED_CALL(slot_word_draw, SkeletonviewCtx, .work = work, .shown = args->shown,
               .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_BLEND],
               .text = EMBED_CALL(skeletonview_slot_blend, SkeletonviewCtx, .at = slot->blend),
               .lit = (unsigned long long)(args->shown->picker.pane == R2D_SKELETON_BONE_PANE_BLEND));
    EMBED_CALL(slot_word_draw, SkeletonviewCtx, .work = work, .shown = args->shown,
               .rect = laid->slot_keys[R2D_SKELETONVIEW_SLOT_TINT], .text = s_slot_tint,
               .lit = (unsigned long long)(slot->tinted != 0));
}
