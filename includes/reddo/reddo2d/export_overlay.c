// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_overlay.c: the bones and the other attachments of a pose over its images. The call writes them as one SVG
// document in the pixels of the file, and the paint of the regions draws it (svg.h). Thus their edges are as smooth as
// those of the images.
//
// A bone is a point at its origin, wide a short way along, and a point at its tip. A bone that a constraint moves has
// the lines of the shape and no fill
#include "export_overlay.h"

#include "../../base/arith/arith.h"
#include "../../platform/platform_pool.h"
#include "svg_file.h"
#include "verba_scribo/verba_linea.h"

// the corners of the shape of a bone
#define OVERLAY_CORNERS 4u
// The most units from the middle line of a bone to a side, and from its origin to the sides. A short bone has each as a
// share of its length. Last is the reach of the mark of a bone with no length
#define OVERLAY_SIDE 5.0f
#define OVERLAY_AHEAD 12.0f
#define OVERLAY_SIDE_SHARE 0.12f
#define OVERLAY_AHEAD_SHARE 0.2f
#define OVERLAY_MARK 3.0f
// the most bytes of the element of a bone, of the element of an outline with no vertex, and of a vertex. Then the
// digits of a number
#define OVERLAY_BONE_BYTES 256u
#define OVERLAY_OUTLINE_BYTES 128u
#define OVERLAY_VERTEX_BYTES 128u
#define OVERLAY_DIGITS 7u

int reddo2d_export_overlay_other(const Reddo2dExportOverlayCfg *args)
{
    const Reddo2dBakeOutline *const outline = args->outline_read;
    return (outline->attachment != REDDO2D_NONE) && (outline->count != 0u) &&
           ((outline->type == REDDO2D_ATTACHMENT_PATH) || (outline->type == REDDO2D_ATTACHMENT_BOUNDINGBOX) ||
            (outline->type == REDDO2D_ATTACHMENT_CLIPPING));
}

int reddo2d_export_overlay_corners(const Reddo2dExportOverlayCfg *args)
{
    const Reddo2dPose *const pose = args->pose_read;
    const Reddo2dPoseBone *const bone = &pose->bones[args->bone];
    float *const corners = args->corners_out;
    const int active = ((pose->bones_active[args->bone / 64u] >> (args->bone % 64u)) & 1ULL) != 0ULL;
    if (!active || (pose->skeleton->bones[args->bone].value[REDDO2D_BONE_VISIBLE] == 0.0))
    {
        return 0;
    }
    const float across = bone->a * bone->applied.length;
    const float down = bone->c * bone->applied.length;
    const float length = arith_hypot_f32(across, down);
    const int marked = length < 1.0f;
    const float side = marked ? 0.0f : (arith_min_f32(OVERLAY_SIDE, OVERLAY_SIDE_SHARE * length) / length);
    const float ahead = marked ? 0.0f : (arith_min_f32(OVERLAY_AHEAD, OVERLAY_AHEAD_SHARE * length) / length);
    const float shape[2u * OVERLAY_CORNERS] = {
        0.0f,   0.0f, (ahead * across) - (side * down), (ahead * down) + (side * across),
        across, down, (ahead * across) + (side * down), (ahead * down) - (side * across)};
    const float mark[2u * OVERLAY_CORNERS] = {-OVERLAY_MARK, 0.0f, 0.0f, -OVERLAY_MARK,
                                              OVERLAY_MARK,  0.0f, 0.0f, OVERLAY_MARK};
    for (unsigned int at = 0u; at < (2u * OVERLAY_CORNERS); at += 1u)
    {
        corners[at] = (marked ? mark[at] : shape[at]) + (((at % 2u) == 0u) ? bone->world_x : bone->world_y);
    }
    return 1;
}

// the place at `place`, x and y in the world, put on `line` in the pixels of the view
static void overlay_place_put(VerbaLinea *line, const Reddo2dBakeView *view, const float *place)
{
    mmgr_line_ch(line, ' ');
    mmgr_line_general(line, (double)((place[0] * view->scale) + view->x), OVERLAY_DIGITS, 0u, EMBED_FALSE);
    mmgr_line_ch(line, ' ');
    mmgr_line_general(line, (double)((place[1] * view->scale) + view->y), OVERLAY_DIGITS, 0u, EMBED_FALSE);
}

// The end of the element of a path in the color `color`, 0xRRGGBBAA. It has a line one unit wide, and a fill where
// `filled` is 1
static void overlay_paint_put(VerbaLinea *line, const Reddo2dBakeView *view, unsigned int color, int filled)
{
    mmgr_line_put(line, filled ? "\" fill=\"#" : "\" fill=\"none");
    if (filled)
    {
        mmgr_line_hex(line, color, 8u);
    }
    mmgr_line_put(line, "\" stroke=\"#");
    mmgr_line_hex(line, color, 8u);
    mmgr_line_put(line, "\" stroke-linejoin=\"round\" stroke-linecap=\"round\" stroke-width=\"");
    mmgr_line_general(line, (double)view->scale, OVERLAY_DIGITS, 0u, EMBED_FALSE);
    mmgr_line_put(line, "\"/>");
}

// the bones that a constraint moves, as a bit for each into `moved`
static void overlay_moved_found(const Reddo2dSkeleton *skeleton, unsigned long long *moved)
{
    for (unsigned int at = 0u; at < skeleton->count.constraints; at += 1u)
    {
        const Reddo2dConstraint *const constraint = &skeleton->constraints[at];
        for (unsigned int link = 0u; link < constraint->links; link += 1u)
        {
            const unsigned int bone = REDDO2D_SKELETON_INDEX(skeleton->links[constraint->first_link + link]);
            moved[(bone % REDDO2D_BONES) / 64u] |= (bone < skeleton->count.bones) ? (1ULL << (bone % 64u)) : 0ULL;
        }
    }
}

static void overlay_bones_put(const Reddo2dExportOverlayCfg *args, VerbaLinea *line)
{
    const Reddo2dSkeleton *const skeleton = args->pose_read->skeleton;
    unsigned long long moved[REDDO2D_POSE_BONE_WORDS] = {0ULL};
    overlay_moved_found(skeleton, moved);
    for (unsigned int bone = 0u; bone < skeleton->count.bones; bone += 1u)
    {
        float corners[2u * OVERLAY_CORNERS];
        if (!EMBED_CALL(reddo2d_export_overlay_corners, Reddo2dExportOverlayCfg, .pose_read = args->pose_read,
                        .bone = bone, .corners_out = corners))
        {
            continue;
        }
        mmgr_line_put(line, "<path d=\"M");
        for (unsigned int corner = 0u; corner < OVERLAY_CORNERS; corner += 1u)
        {
            mmgr_line_put(line, (corner == 1u) ? " L" : "");
            overlay_place_put(line, args->view_read, &corners[2u * corner]);
        }
        mmgr_line_put(line, " Z");
        // a color of eight digits fits an unsigned int
        overlay_paint_put(line, args->view_read, (unsigned int)skeleton->bones[bone].value[REDDO2D_BONE_COLOR],
                          ((moved[bone / 64u] >> (bone % 64u)) & 1ULL) == 0ULL);
    }
}

// The outline `outline` put as a path. A knot of a path has three vertices: the handle before it, the knot, and the
// handle after it. A curve goes from a knot to the next one through the two handles between them
static void overlay_outline_put(const Reddo2dExportOverlayCfg *args, VerbaLinea *line,
                                const Reddo2dBakeOutline *outline)
{
    const float *const own = args->places_read + (2u * outline->first);
    const int path = outline->type == REDDO2D_ATTACHMENT_PATH;
    const unsigned int knots = path ? (outline->count / 3u) : outline->count;
    const int closed = !path || (outline->closed != 0u);
    if (knots == 0u)
    {
        return;
    }
    mmgr_line_put(line, "<path d=\"M");
    overlay_place_put(line, args->view_read, &own[path ? 2u : 0u]);
    const unsigned int steps = (path && closed) ? knots : (knots - 1u);
    for (unsigned int at = 0u; at < steps; at += 1u)
    {
        const unsigned int next = ((at + 1u) < knots) ? (at + 1u) : 0u;
        mmgr_line_put(line, path ? " C" : " L");
        if (path)
        {
            overlay_place_put(line, args->view_read, &own[2u * ((3u * at) + 2u)]);
            overlay_place_put(line, args->view_read, &own[2u * (3u * next)]);
        }
        overlay_place_put(line, args->view_read, &own[2u * (path ? ((3u * next) + 1u) : next)]);
    }
    mmgr_line_put(line, closed ? " Z" : "");
    overlay_paint_put(line, args->view_read, outline->color, 0);
}

unsigned int reddo2d_export_overlay_drawn(const Reddo2dExportOverlayCfg *args)
{
    embed_word room = OVERLAY_BONE_BYTES;
    room += (args->bones != 0u) ? ((embed_word)args->pose_read->skeleton->count.bones * OVERLAY_BONE_BYTES) : 0u;
    for (unsigned int at = 0u; (args->others != 0u) && (at < args->outlines); at += 1u)
    {
        // the numbers of a skeleton bound its vertices, and their bytes fit a size
        room += OVERLAY_OUTLINE_BYTES + OVERLAY_BONE_BYTES +
                ((embed_word)args->outlines_read[at].count * OVERLAY_VERTEX_BYTES);
    }
    char *const text = g_platform_guard->temporary_buf_alloc(room, args->owner);
    if (text == EMBED_NULL)
    {
        return REDDO2D_NO_CELL;
    }
    VerbaLinea line = mmgr_line_over(text, room);
    mmgr_line_put(&line, "<svg xmlns=\"http://www.w3.org/2000/svg\">");
    for (unsigned int at = 0u; (args->others != 0u) && (at < args->outlines); at += 1u)
    {
        if (EMBED_CALL(reddo2d_export_overlay_other, Reddo2dExportOverlayCfg, .outline_read = &args->outlines_read[at]))
        {
            overlay_outline_put(args, &line, &args->outlines_read[at]);
        }
    }
    if (args->bones != 0u)
    {
        overlay_bones_put(args, &line);
    }
    mmgr_line_put(&line, "</svg>");
    unsigned int refused = 0u;
    unsigned int answer = (mmgr_line_finish(&line) != 0u) ? REDDO2D_READ : REDDO2D_TOO_LARGE;
    if (answer == REDDO2D_READ)
    {
        Reddo2dSvgFile file;
        // the text is inside its room, which the bounds of a skeleton keep under 4 GiB
        answer = EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = text, .length = (unsigned int)line.at,
                            .file = &file, .owner = args->owner, .line_out = &refused);
        if (answer == REDDO2D_READ)
        {
            answer = EMBED_CALL(reddo2d_svg_painted, Reddo2dSvgPaintCfg, .document_read = &file.document,
                                .raster = args->raster, .transform = {.scale_x = 1.0f, .scale_y = 1.0f},
                                .shapes = file.document.shapes_count, .owner = args->owner, .shape_out = &refused,
                                .premultiplied = 1u);
            EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &file, .owner = args->owner);
        }
    }
    g_platform_guard->buf_release(text, args->owner);
    return answer;
}
