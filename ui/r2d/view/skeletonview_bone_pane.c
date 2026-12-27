// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_bone_pane.c: the panes of Icon and Color of a bone, and of the colors and Blending of a `slot`. A pane
// stands over the viewport, beside its button in the Inspector. The icons stand in the order of Spine, and the icon of
// the bone is lit. The picker of a color has the square, the bar of the hue, and the field of the digits under them.
// The color of a `slot` has a bar of the alpha too. The blends stand in a column, and the blend of the `slot` is lit.
//
// A press on an icon gives it to each selected bone. A press outside the pane closes it, and the press then goes on
#include "skeletonview_internal.h"

#define PANE_COLUMNS 6
#define PANE_ROWS 4
// the side of the square, the width of the bar, and the side of a cell of one color
#define PANE_SQUARE 144
#define PANE_BAR 20
#define PANE_CELL 4

static const char *const s_pane_icons[R2D_SKELETONVIEW_BONE_ICONS] = {
    "",        "circle",      "square",   "triangle",  "diamond", "romanII",     "ik",        "gear",  "arrowLeftRight",
    "arrows",  "arrowUpDown", "handLeft", "handRight", "eye",     "muzzleFlash", "particles", "mouth", "warning",
    "arrowsB", "diamondB",    "spiral",   "star",      "asterisk"};
_Static_assert((R2D_SKELETONVIEW_BONE_ICONS <= (PANE_COLUMNS * PANE_ROWS)) &&
                   (R2D_SKELETONVIEW_BONE_PANE_PARTS == (R2D_SKELETONVIEW_BONE_ICONS + 1u)) &&
                   (R2D_SKELETONVIEW_BONE_PANE_FIELD < R2D_SKELETONVIEW_BONE_PANE_PARTS),
               "skeletonview_bone_pane.c: the icons fill the grid, and the ground stands before them");

// the pane of a color or of a select of `Ghosting` is open
static int pane_ghosting(unsigned int pane)
{
    return pane >= R2D_SKELETON_BONE_PANE_GHOST_COLOR;
}

// the open pane is a list of words: Blending, or a select of `Ghosting`
static int pane_listing(unsigned int pane)
{
    return (pane == R2D_SKELETON_BONE_PANE_BLEND) || (pane >= R2D_SKELETON_BONE_PANE_GHOST_LOOK);
}

// the word `at` of the list of the pane `pane`, and the count of its words
static const char *pane_word(unsigned int pane, unsigned int at)
{
    return pane_ghosting(pane) ? skeletonview_ghosts_way(pane - R2D_SKELETON_BONE_PANE_GHOST_LOOK, at)
                               : EMBED_CALL(skeletonview_slot_blend, SkeletonviewCtx, .at = at);
}

static unsigned int pane_words(unsigned int pane)
{
    return pane_ghosting(pane) ? R2D_SKELETON_GHOST_WAYS : R2D_SKELETON_SLOT_BLENDS;
}

// The place of a pane `width` by `height` beside its button `button`. A pane of the Inspector stands before it, and a
// pane of `Ghosting` stands under its button. Each one stays inside the view
static Rect pane_placed(const SkeletonviewCtx *args, Rect button, int width, int height)
{
    const Rect view = args->work->rect;
    const int pad =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_PAD);
    const int ghosts = pane_ghosting(args->shown->picker.pane);
    const int right = view.x + view.width - width;
    const int foot = view.y + view.height - height;
    const int wanted = ghosts ? button.x : (args->laid_out->inspector.x - width - pad);
    const int down = ghosts ? (button.y + button.height) : button.y;
    const int x = (wanted < right) ? wanted : right;
    const int y = (ghosts && (down > foot)) ? foot : down;
    return (Rect){(x > view.x) ? x : view.x, (y > view.y) ? y : view.y, width, height};
}

// the button of the open pane, or an empty rectangle
static Rect pane_button(const SkeletonviewCtx *args)
{
    const unsigned int pane = args->shown->picker.pane;
    if (pane_ghosting(pane))
    {
        return args->laid->panes[R2D_SKELETON_PANE_GHOSTING]
                                [R2D_SKELETONVIEW_GHOST_COLOR + (pane - R2D_SKELETON_BONE_PANE_GHOST_COLOR)];
    }
    const Rect buttons[R2D_SKELETON_BONE_PANE_BLEND + 1u] = {
        [R2D_SKELETON_BONE_PANE_ICON] = args->laid->bone_keys[R2D_SKELETONVIEW_BONE_ICON],
        [R2D_SKELETON_BONE_PANE_COLOR] = args->laid->bone_keys[R2D_SKELETONVIEW_BONE_COLOR],
        [R2D_SKELETON_BONE_PANE_SLOT] = args->laid->slot_keys[R2D_SKELETONVIEW_SLOT_COLOR],
        [R2D_SKELETON_BONE_PANE_DARK] = args->laid->slot_keys[R2D_SKELETONVIEW_SLOT_DARK],
        [R2D_SKELETON_BONE_PANE_BLEND] = args->laid->slot_keys[R2D_SKELETONVIEW_SLOT_BLEND]};
    return buttons[pane];
}

// whether the part `index` of the view is a button that opens a pane
static int pane_opener(unsigned int index)
{
    return (index == (R2D_SKELETONVIEW_BONE_KEYS + R2D_SKELETONVIEW_BONE_ICON)) ||
           (index == (R2D_SKELETONVIEW_BONE_KEYS + R2D_SKELETONVIEW_BONE_COLOR)) ||
           (index == (R2D_SKELETONVIEW_SLOT_KEYS + R2D_SKELETONVIEW_SLOT_COLOR)) ||
           (index == (R2D_SKELETONVIEW_SLOT_KEYS + R2D_SKELETONVIEW_SLOT_OPAQUE)) ||
           (index == (R2D_SKELETONVIEW_SLOT_KEYS + R2D_SKELETONVIEW_SLOT_DARK)) ||
           (index == (R2D_SKELETONVIEW_SLOT_KEYS + R2D_SKELETONVIEW_SLOT_BLEND)) ||
           ((index >= (R2D_SKELETONVIEW_GHOSTS + R2D_SKELETONVIEW_GHOST_COLOR)) &&
            (index < (R2D_SKELETONVIEW_GHOSTS + R2D_SKELETONVIEW_GHOST_SLIDER)));
}

// the words of the open list laid in a column beside the button `button`
static void pane_words_laid(const SkeletonviewCtx *args, Rect button)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const unsigned int pane = args->shown->picker.pane;
    const unsigned int words = pane_words(pane);
    int wide = button.width;
    for (unsigned int at = 0u; at < words; at += 1u)
    {
        const int own = EMBED_CALL(skeletonview_word_width, SkeletonviewCtx, .work = work, .text = pane_word(pane, at));
        wide = (own > wide) ? own : wide;
    }
    // the count of the words is a small number, far inside an int
    const Rect ground = pane_placed(args, button, wide + (2 * pad), ((int)words * bar) + (2 * pad));
    laid->bone_pane[0] = ground;
    for (unsigned int at = 0u; at < words; at += 1u)
    {
        laid->bone_pane[at + 1u] = (Rect){ground.x + pad, ground.y + pad + ((int)at * bar), wide, bar};
    }
}

void skeletonview_bone_pane_laid(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    SkeletonviewLaid *const laid = args->laid_out;
    for (unsigned int at = 0u; at < R2D_SKELETONVIEW_BONE_PANE_PARTS; at += 1u)
    {
        laid->bone_pane[at] = (Rect){0, 0, 0, 0};
    }
    const Rect button = pane_button(&(SkeletonviewCtx){.shown = args->shown, .laid = laid});
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = button))
    {
        return;
    }
    if (pane_listing(args->shown->picker.pane))
    {
        pane_words_laid(args, button);
        return;
    }
    const int bar = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_BAR);
    const int pad = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_PAD);
    const int gap = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
    const int square = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PANE_SQUARE);
    const int hue = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PANE_BAR);
    const int icons = args->shown->picker.pane == R2D_SKELETON_BONE_PANE_ICON;
    const int alphas = args->shown->picker.alphas;
    // the bars of the picker with the gap before each
    const int bars = (alphas ? 2 : 1) * (gap + hue);
    const int high = bar - (2 * gap);
    const int width = (icons ? (PANE_COLUMNS * bar) : (square + bars)) + (2 * pad);
    const int height = (icons ? (PANE_ROWS * bar) : (square + gap + high)) + (2 * pad);
    laid->bone_pane[0] = pane_placed(args, button, width, height);
    const int x = laid->bone_pane[0].x;
    const int y = laid->bone_pane[0].y;
    for (unsigned int at = 0u; icons && (at < R2D_SKELETONVIEW_BONE_ICONS); at += 1u)
    {
        // a place in the grid is a small count, far inside an int
        const int column = (int)(at % PANE_COLUMNS);
        const int row = (int)(at / PANE_COLUMNS);
        laid->bone_pane[at + 1u] = (Rect){x + pad + (column * bar), y + pad + (row * bar), bar, bar};
    }
    if (!icons)
    {
        laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_SQUARE] = (Rect){x + pad, y + pad, square, square};
        laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_HUE] = (Rect){x + pad + square + gap, y + pad, hue, square};
        laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_FIELD] =
            (Rect){x + pad, y + pad + square + gap, square + bars, high};
        laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_ALPHA] =
            alphas ? (Rect){x + pad + square + (2 * gap) + hue, y + pad, hue, square} : (Rect){0, 0, 0, 0};
    }
}

int skeletonview_bone_pane_hit(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    // a part stands over the ground, and thus the search goes from the last part to the ground
    for (unsigned int at = R2D_SKELETONVIEW_BONE_PANE_PARTS; at > 0u; at -= 1u)
    {
        if (EMBED_CALL(glass_raster_rect.rect_holds, RasterRectCfg, .rect = args->laid->bone_pane[at - 1u],
                       .x = work->x, .y = work->y))
        {
            *work->index_out = R2D_SKELETONVIEW_BONE_PANE + at - 1u;
            return 1;
        }
    }
    return 0;
}

// the color of the place of the pointer in the part `at` of the picker, given to the bones
static unsigned int pane_dragged(const SkeletonviewCtx *args)
{
    const Rect rect = args->laid->bone_pane[args->at];
    // a place in the window and a side are far inside a float. The last pixel of a side is the end of its range
    const float x = (float)(args->work->x - rect.x) / (float)((rect.width > 1) ? (rect.width - 1) : 1);
    const float y = (float)(args->work->y - rect.y) / (float)((rect.height > 1) ? (rect.height - 1) : 1);
    return EMBED_CALL(r2d_skeleton_bone_color.dragged, R2dSkeletonEditorCfg, .x = x, .y = y) ? WORK_EDITED : WORK_TAKEN;
}

unsigned int skeletonview_bone_pane_press(const SkeletonviewCtx *args)
{
    const unsigned int pane = args->shown->picker.pane;
    const unsigned int index = args->work->index;
    if (pane == R2D_SKELETON_BONE_PANE_NONE)
    {
        return WORK_PASSED;
    }
    if ((index < R2D_SKELETONVIEW_BONE_PANE) ||
        (index >= (R2D_SKELETONVIEW_BONE_PANE + R2D_SKELETONVIEW_BONE_PANE_PARTS)))
    {
        // the buttons of the panes turn them, and each other press closes the open one
        if (!pane_opener(index))
        {
            EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_BONE_PANE_NONE);
        }
        return WORK_PASSED;
    }
    const unsigned int part = index - R2D_SKELETONVIEW_BONE_PANE;
    if (part == 0u)
    {
        return WORK_TAKEN;
    }
    if (pane == R2D_SKELETON_BONE_PANE_ICON)
    {
        return EMBED_CALL(r2d_skeleton_bone_color.iconed, R2dSkeletonEditorCfg, .name = s_pane_icons[part - 1u])
                   ? WORK_EDITED
                   : WORK_TAKEN;
    }
    if (pane_listing(pane))
    {
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_BONE_PANE_NONE);
        if (pane_ghosting(pane))
        {
            EMBED_CALL(r2d_skeleton_ghosts.looked, R2dSkeletonEditorCfg, .at = pane - R2D_SKELETON_BONE_PANE_GHOST_LOOK,
                       .to = part - 1u);
            return WORK_TAKEN;
        }
        return EMBED_CALL(r2d_skeleton_slot.blended, R2dSkeletonEditorCfg, .at = part - 1u) ? WORK_EDITED : WORK_TAKEN;
    }
    if (part == R2D_SKELETONVIEW_BONE_PANE_FIELD)
    {
        EMBED_CALL(r2d_skeleton_field.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_FIELD_COLOR);
        return WORK_TAKEN;
    }
    const unsigned int barred =
        (part == R2D_SKELETONVIEW_BONE_PANE_ALPHA) ? R2D_SKELETON_BONE_COLOR_ALPHA : R2D_SKELETON_BONE_COLOR_SQUARE;
    EMBED_CALL(r2d_skeleton_bone_color.pressed, R2dSkeletonEditorCfg,
               .at = (part == R2D_SKELETONVIEW_BONE_PANE_HUE) ? R2D_SKELETON_BONE_COLOR_HUE : barred);
    return pane_dragged(&(SkeletonviewCtx){.work = args->work, .laid = args->laid, .at = part});
}

unsigned int skeletonview_bone_pane_moved(const SkeletonviewCtx *args)
{
    if (!EMBED_CALL(r2d_skeleton_bone_color.held, R2dSkeletonEditorCfg, .key = EMBED_NULL))
    {
        return WORK_PASSED;
    }
    const unsigned int held = args->shown->picker.held;
    const unsigned int barred =
        (held == R2D_SKELETON_BONE_COLOR_ALPHA) ? R2D_SKELETONVIEW_BONE_PANE_ALPHA : R2D_SKELETONVIEW_BONE_PANE_SQUARE;
    return pane_dragged(
        &(SkeletonviewCtx){.work = args->work,
                           .laid = args->laid,
                           .at = (held == R2D_SKELETON_BONE_COLOR_HUE) ? R2D_SKELETONVIEW_BONE_PANE_HUE : barred});
}

unsigned int skeletonview_bone_pane_key(const SkeletonviewCtx *args)
{
    R2dSkeletonEditorShown shown;
    EMBED_CALL(r2d_skeleton_editor.view, R2dSkeletonEditorCfg, .shown_out = &shown);
    if ((shown.picker.pane != R2D_SKELETON_BONE_PANE_NONE) &&
        EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = args->work->name, .other = "Escape", .cap = 16ULL))
    {
        EMBED_CALL(r2d_skeleton_bone_color.opened, R2dSkeletonEditorCfg, .at = R2D_SKELETON_BONE_PANE_NONE);
        return WORK_TAKEN;
    }
    return WORK_PASSED;
}

void skeletonview_bone_icon_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    if (!EMBED_CALL(window_icons.ready, IconsCfg))
    {
        return;
    }
    const int own_side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)R2D_SKELETONVIEW_ICON);
    // an icon's side is far inside an int and stays positive at any scale
    const unsigned int side = (unsigned int)((args->pixels > 0) ? args->pixels : own_side);
    char name[REDDO2D_CHAIN_BYTES + 8u];
    VerbaLinea line = mmgr_line_over(name, EMBED_SIZEOF(name));
    mmgr_line_put(&line, "bone_");
    mmgr_line_put(&line, args->text);
    (void)mmgr_line_finish(&line);
    const float stroke = ICON_STROKE * (float)side / ICON_UNITS;
    const RasterMask *const own = EMBED_CALL(window_icons.icon, IconsCfg, .name = name, .size = side, .stroke = stroke);
    // a name with no shape shows the shape of a bone, and the text keeps the name
    const RasterMask *const mask = (own != EMBED_NULL) ? own
                                                       : EMBED_CALL(window_icons.icon, IconsCfg, .name = "bone_bone",
                                                                    .size = side, .stroke = stroke);
    if (mask != EMBED_NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = mask,
                   .x = args->rect.x + ((args->rect.width - (int)side) / 2),
                   .y = args->rect.y + ((args->rect.height - (int)side) / 2), .color = args->color, .clip = work->rect);
    }
}

// The bar of the alpha of the picker. The color has a whole alpha at the top and is clear at the foot. A line stands
// at the alpha of the color
static void pane_alpha_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPickerShown *const picker = &args->shown->picker;
    const Rect bar = args->laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_ALPHA];
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PANE_CELL);
    const Color color =
        EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg,
                   .pick = {.hue = picker->hue, .saturation = picker->saturation, .value = picker->value});
    for (int y = 0; y < bar.height; y += 2 * side)
    {
        const int high = ((y + (2 * side)) < bar.height) ? (2 * side) : (bar.height - y);
        // a share from 0 to 1 gives a byte
        const unsigned int alpha = (unsigned int)((1.0f - ((float)y / (float)bar.height)) * 255.0f);
        EMBED_CALL(skeletonview_clear_draw, SkeletonviewCtx, .work = work,
                   .rect = (Rect){bar.x, bar.y + y, bar.width, high}, .color = color, .at = alpha);
    }
    // a share of a side is inside the side, far inside an int
    const int place = bar.y + (int)((1.0f - picker->alpha) * (float)(bar.height - 1));
    const Color marks[2] = {0xff000000u, 0xffffffffu};
    for (int at = 0; at < 2; at += 1)
    {
        const Rect line = {bar.x, place - 1 + at, bar.width, 3 - (2 * at)};
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = bar),
                   .color = marks[at]);
    }
}

// The square and the bar of the picker as cells of one color each, and a frame round the place of the color
static void pane_picker_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const R2dSkeletonPickerShown *const picker = &args->shown->picker;
    const Rect square = args->laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_SQUARE];
    const Rect hue = args->laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_HUE];
    const int side = EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = PANE_CELL);
    for (int y = 0; y < square.height; y += side)
    {
        const int high = ((y + side) < square.height) ? side : (square.height - y);
        // a place in the square is far inside a float
        const float down = (float)y / (float)square.height;
        for (int x = 0; x < square.width; x += side)
        {
            const int wide = ((x + side) < square.width) ? side : (square.width - x);
            const Color color = 0xff000000u | EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg,
                                                         .pick = {.hue = picker->hue,
                                                                  .saturation = (float)x / (float)square.width,
                                                                  .value = 1.0f - down});
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                       .rect = (Rect){square.x + x, square.y + y, wide, high}, .color = color);
        }
        const Color turned = 0xff000000u | EMBED_CALL(r2d_skeleton_color.rgb, R2dSkeletonColorCfg,
                                                      .pick = {.hue = down, .saturation = 1.0f, .value = 1.0f});
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = (Rect){hue.x, hue.y + y, hue.width, high},
                   .color = turned);
    }
    // a share of a side is inside the side, far inside an int
    const int x = square.x + (int)(picker->saturation * (float)(square.width - 1));
    const int y = square.y + (int)((1.0f - picker->value) * (float)(square.height - 1));
    const int turn = hue.y + (int)(picker->hue * (float)(hue.height - 1));
    // a light mark on a dark one shows on each color
    const Color marks[2] = {0xff000000u, 0xffffffffu};
    for (int at = 0; at < 2; at += 1)
    {
        const int reach = side - at;
        const int size = (2 * reach) + 1;
        const Rect sides[4] = {{x - reach, y - reach, size, 1},
                               {x - reach, y + reach, size, 1},
                               {x - reach, y - reach, 1, size},
                               {x + reach, y - reach, 1, size}};
        for (unsigned int edge = 0u; edge < 4u; edge += 1u)
        {
            const Rect inside =
                EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = sides[edge], .other = square);
            EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = inside, .color = marks[at]);
        }
        const Rect line = {hue.x, turn - 1 + at, hue.width, 3 - (2 * at)};
        EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work,
                   .rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = line, .other = hue),
                   .color = marks[at]);
    }
}

void skeletonview_bone_pane_draw(const SkeletonviewCtx *args)
{
    const WorkCfg *const work = args->work;
    const Palette *const palette = work->palette;
    const SkeletonviewLaid *const laid = args->laid;
    const R2dSkeletonEditorShown *const shown = args->shown;
    if (EMBED_CALL(glass_raster_rect.rect_empty, RasterRectCfg, .rect = laid->bone_pane[0]))
    {
        return;
    }
    EMBED_CALL(skeletonview_panel_draw, SkeletonviewCtx, .work = work, .rect = laid->bone_pane[0]);
    const unsigned int pane = shown->picker.pane;
    const int listing = pane_listing(pane);
    const unsigned int look = pane - R2D_SKELETON_BONE_PANE_GHOST_LOOK;
    const unsigned int picked =
        (listing && pane_ghosting(pane)) ? shown->ghosts.looks[look % R2D_SKELETON_GHOST_LOOKS] : shown->slot.blend;
    for (unsigned int at = 0u; listing && (at < pane_words(pane)); at += 1u)
    {
        // a word is on or off, and so 1 or 0
        EMBED_CALL(skeletonview_word_draw, SkeletonviewCtx, .work = work, .rect = laid->bone_pane[at + 1u],
                   .text = pane_word(pane, at), .lit = (unsigned long long)(picked == at));
    }
    if (listing)
    {
        return;
    }
    if (shown->picker.pane == R2D_SKELETON_BONE_PANE_ICON)
    {
        for (unsigned int at = 0u; at < R2D_SKELETONVIEW_BONE_ICONS; at += 1u)
        {
            const Rect rect = laid->bone_pane[at + 1u];
            if (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = shown->bone.icon, .other = s_pane_icons[at],
                           .cap = REDDO2D_CHAIN_BYTES))
            {
                EMBED_CALL(skeletonview_fill, SkeletonviewCtx, .work = work, .rect = rect, .color = palette->selection);
            }
            EMBED_CALL(skeletonview_bone_icon_draw, SkeletonviewCtx, .work = work, .rect = rect,
                       .text = s_pane_icons[at], .color = palette->text);
        }
        return;
    }
    pane_picker_draw(args);
    if (shown->picker.alphas)
    {
        pane_alpha_draw(args);
    }
    const int open = shown->field_open && (shown->field == R2D_SKELETON_FIELD_COLOR);
    const char *const text = open ? shown->field_text : shown->picker.text;
    const unsigned long long length =
        open ? (unsigned long long)shown->field_length
             : EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = R2D_SKELETON_FIELD_BYTES);
    // an open field is 1 or 0
    EMBED_CALL(skeletonview_box_draw, SkeletonviewCtx, .work = work, .shown = shown,
               .rect = laid->bone_pane[R2D_SKELETONVIEW_BONE_PANE_FIELD], .text = text, .length = length,
               .lit = (unsigned long long)open);
}
