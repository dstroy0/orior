// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_row_icon.c: the icon of a constraint in the tree, and the warning of a row, as in Spine. Each kind of
// constraint has its icon. That of a path constraint has the color of its first bone, as its position handle does. A
// warning stands between the icon and the name. A file under Images or Audio has the icon of its kind, which is green
// where the skeleton uses the file. Else the icon of an image has the color orange, and that of a sound the color red
#include "skeletonview_internal.h"

// the icon of each kind of constraint, in the order of REDDO2D_CONSTRAINT_*
#define ROW_ICON_KINDS 4u
static const char *const s_row_icons[ROW_ICON_KINDS] = {"bone_ik", "move", "path", "spring"};
_Static_assert((REDDO2D_CONSTRAINT_IK == 0u) && (REDDO2D_CONSTRAINT_TRANSFORM == 1u) &&
                   (REDDO2D_CONSTRAINT_PATH == 2u) && (REDDO2D_CONSTRAINT_PHYSICS == 3u),
               "skeletonview_row_icon.c: the icons stand in the order of the kinds");

// The icon `name` in the color `color` at `x` of the row. The answer is the place after it
static int row_icon_put(const SkeletonviewCtx *args, int x, const char *name, Color color)
{
    const WorkCfg *const work = args->work;
    const int side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)R2D_SKELETONVIEW_ICON);
    const RasterMask *const icon =
        (work->icons != NULL) ? EMBED_CALL(window_icons.icon, IconsCfg, .icons = work->icons, .name = name,
                                           // the side of an icon is far inside an int and stays positive at any scale
                                           .size = (unsigned int)side, .stroke = ICON_STROKE * (float)side / ICON_UNITS)
                              : NULL;
    if (icon != NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon, .x = x,
                   .y = args->rect.y + ((args->rect.height - side) / 2), .color = color, .clip = args->rect);
    }
    return x + side + EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
}

int skeletonview_row_icon_draw(const SkeletonviewCtx *args)
{
    const R2dSkeletonEditorShown *const shown = args->shown;
    const R2dSkeletonTreeRow *const row = &shown->tree[args->at];
    const Palette *const palette = args->work->palette;
    int x = args->x;
    if (row->constraint < ROW_ICON_KINDS)
    {
        const Color color = (row->constraint_bone < shown->bone_look_count)
                                ? (0xff000000u | (shown->bone_looks[row->constraint_bone].color >> 8u))
                                : palette->text_2;
        x = row_icon_put(args, x, s_row_icons[row->constraint], color);
    }
    if (row->kind == REDDO2D_TREE_FOLDER)
    {
        x = row_icon_put(args, x, "folder", palette->text_2);
    }
    if (row->media != 0u)
    {
        const int image = row->kind == REDDO2D_TREE_IMAGE;
        const Color unused = image ? palette->dot_stopping : palette->dot_failed;
        x = row_icon_put(args, x, image ? "render" : "runs", (row->media == 2u) ? palette->dot_up : unused);
    }
    return (row->warned != 0u) ? row_icon_put(args, x, "alert", palette->dot_stopping) : x;
}
