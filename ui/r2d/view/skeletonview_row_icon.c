// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// skeletonview_row_icon.c: the icon of a constraint in the tree, and the warning of a row, as in Spine. Each kind of
// constraint has its icon. That of a path constraint has the color of its first bone, as its position handle does. The
// icon of a constraint that moves nothing is dim, with a slash over it.
//
// A warning stands between the icon and the name. A file under Images or Audio has the icon of its kind, which is green
// where the skeleton uses the file. Else the icon of an image has the color orange, and that of a sound the color red.
//
// A row of the Dopesheet or of the Graph has the icon of its bone or of the type of its keys, as in Spine
#include "../skeleton/skeleton_key_type.h"
#include "skeletonview_internal.h"

// the icon of each kind of constraint, in the order of REDDO2D_CONSTRAINT_*
#define ROW_ICON_KINDS REDDO2D_CONSTRAINT_KINDS
static const char *const s_row_icons[ROW_ICON_KINDS] = {"bone_ik", "move", "path", "spring", "slider"};
_Static_assert((REDDO2D_CONSTRAINT_IK == 0u) && (REDDO2D_CONSTRAINT_TRANSFORM == 1u) &&
                   (REDDO2D_CONSTRAINT_PATH == 2u) && (REDDO2D_CONSTRAINT_PHYSICS == 3u) &&
                   (REDDO2D_CONSTRAINT_SLIDER == 4u),
               "skeletonview_row_icon.c: the icons stand in the order of the kinds");

// the icon of each type of key, EMBED_NULL for keys of several types
static const char *const s_key_icons[R2D_SKELETON_KEY_TYPES] = {
    [R2D_SKELETON_KEY_ROTATE] = "rotate",   [R2D_SKELETON_KEY_TRANSLATE] = "move",
    [R2D_SKELETON_KEY_SCALE] = "scale",     [R2D_SKELETON_KEY_SHEAR] = "shear",
    [R2D_SKELETON_KEY_INHERIT] = "link",    [R2D_SKELETON_KEY_ATTACH] = "paperclip",
    [R2D_SKELETON_KEY_SEQUENCE] = "render", [R2D_SKELETON_KEY_DEFORM] = "rect",
    [R2D_SKELETON_KEY_RGBA] = "colors",     [R2D_SKELETON_KEY_RGB] = "colors",
    [R2D_SKELETON_KEY_ALPHA] = "colors",    [R2D_SKELETON_KEY_EVENT] = "review",
    [R2D_SKELETON_KEY_DRAWORDER] = "stage", [R2D_SKELETON_KEY_IK] = "bone_ik",
    [R2D_SKELETON_KEY_TRANSFORM] = "move",  [R2D_SKELETON_KEY_PATH] = "path",
    [R2D_SKELETON_KEY_PHYSICS] = "spring",  [R2D_SKELETON_KEY_SLIDER] = "slider",
    [R2D_SKELETON_KEY_MIXED] = EMBED_NULL};

// The icon `name` in the color `color` at `x` of the row. The answer is the place after it
static int row_icon_put(const SkeletonviewCtx *args, int x, const char *name, Color color)
{
    const WorkCfg *const work = args->work;
    const int side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = (int)R2D_SKELETONVIEW_ICON);
    const RasterMask *const icon =
        (EMBED_CALL(window_icons.ready, IconsCfg))
            ? EMBED_CALL(window_icons.icon, IconsCfg, .name = name,
                         // the side of an icon is far inside an int and stays positive at any scale
                         .size = (unsigned int)side, .stroke = ICON_STROKE * (float)side / ICON_UNITS)
            : EMBED_NULL;
    if (icon != EMBED_NULL)
    {
        EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = work->raster, .mask_bits = icon, .x = x,
                   .y = args->rect.y + ((args->rect.height - side) / 2), .color = color,
                   .clip = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = work->rect));
    }
    return x + side + EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = work, .pixels = R2D_SKELETONVIEW_GAP);
}

int skeletonview_record_icon_draw(const SkeletonviewCtx *args)
{
    const Palette *const palette = args->work->palette;
    return (args->at < ROW_ICON_KINDS) ? row_icon_put(args, args->x, s_row_icons[args->at], palette->text_2)
                                       : row_icon_put(args, args->x, "alert", palette->dot_stopping);
}

int skeletonview_item_icon_draw(const SkeletonviewCtx *args, unsigned int target, unsigned int type)
{
    const char *const name = (type < R2D_SKELETON_KEY_TYPES) ? s_key_icons[type] : EMBED_NULL;
    SkeletonviewCtx clipped = *args;
    clipped.rect = EMBED_CALL(raster_one.rect_intersect, RasterOneCfg, .one = args->rect, .other = args->work->rect);
    // the icon stands in the middle of its row, and the foot of the names clips it
    WorkCfg inside = *args->work;
    inside.rect = clipped.rect;
    const int side =
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = (int)R2D_SKELETONVIEW_ICON);
    const int after =
        args->x + side +
        EMBED_CALL(skeletonview_scaled, SkeletonviewCtx, .work = args->work, .pixels = R2D_SKELETONVIEW_GAP);
    if (name != EMBED_NULL)
    {
        const RasterMask *const icon =
            (EMBED_CALL(window_icons.ready, IconsCfg))
                ? EMBED_CALL(window_icons.icon, IconsCfg, .name = name,
                             // the side of an icon is far inside an int and stays positive at any scale
                             .size = (unsigned int)side, .stroke = ICON_STROKE * (float)side / ICON_UNITS)
                : EMBED_NULL;
        if (icon != EMBED_NULL)
        {
            EMBED_CALL(raster_xy_color.mask_bits, RasterXYColorCfg, .raster = args->work->raster, .mask_bits = icon,
                       .x = args->x, .y = args->rect.y + ((args->rect.height - side) / 2),
                       .color = skeletonview_key_color(args->work->palette, type), .clip = clipped.rect);
        }
        return after;
    }
    const unsigned int bone = REDDO2D_SKELETON_INDEX(target);
    if ((REDDO2D_SKELETON_KIND(target) != REDDO2D_SKELETON_BONE) || (bone >= args->shown->bone_look_count))
    {
        return args->x;
    }
    const R2dSkeletonBoneLook *const look = &args->shown->bone_looks[bone];
    EMBED_CALL(skeletonview_bone_icon_draw, SkeletonviewCtx, .work = &inside,
               .rect = (Rect){args->x, args->rect.y, side, args->rect.height}, .text = look->icon,
               .color = 0xff000000u | (look->color >> 8u));
    return after;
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
        const int start = x;
        const int dims = row->inactive != 0u;
        x = row_icon_put(args, x, s_row_icons[row->constraint], dims ? palette->text_3 : color);
        if (dims)
        {
            // the mark of a constraint that moves nothing
            (void)row_icon_put(args, start, "slash", palette->dot_failed);
        }
    }
    if (row->kind == REDDO2D_TREE_FOLDER)
    {
        x = row_icon_put(args, x, "folder", palette->text_2);
    }
    if (row->media != 0u)
    {
        const int image = row->kind == REDDO2D_TREE_IMAGE;
        const Color unused = image ? palette->dot_stopping : palette->dot_failed;
        // an image of a PSD file has the icon of its layers
        const char *const pictured = (row->media_psd != 0u) ? "layers" : "render";
        x = row_icon_put(args, x, image ? pictured : "runs", (row->media == 2u) ? palette->dot_up : unused);
    }
    return (row->warned != 0u) ? row_icon_put(args, x, "alert", palette->dot_stopping) : x;
}
