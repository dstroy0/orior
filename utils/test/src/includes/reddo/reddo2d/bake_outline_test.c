// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_outline_test.c: the check of the outlines of a frame. A skeleton has a path, a `boundingbox`, a clip, a region,
// and a `slot` with a path in its skin and no attachment on show. Each `slot` with an outline takes one record, in the
// order of the `slot` records, and a region has the four corners of its image. The room of each `slot` is the most
// vertices of its outlines.
//
// The vertices are the world places at the scale of the bake. A path, a `boundingbox` and a clip that give no color
// take the colors of Spine
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../../../../includes/reddo/reddo2d/svg_file.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;

// The skeleton of the check. The root stands ten units across. The path has two knots and closes, the `boundingbox` is
// a square of four units, and the clip a triangle of one unit. The path of the hidden `slot` has three knots
static const char s_text[] = "skeleton outline\n"
                             "bone root x 10\n"
                             "slot root.line attachment line\n"
                             "slot root.box attachment box\n"
                             "slot root.cut attachment cut\n"
                             "slot root.body attachment square\n"
                             "slot root.hidden\n"
                             "slot root.net attachment net\n"
                             "slot root.copy attachment copy\n"
                             "skin default\n"
                             "attachment root.line.line path closed true\n"
                             "vertices 0 0 1 0 2 0\n"
                             "vertices 3 0 4 0 5 0\n"
                             "end\n"
                             "attachment root.box.box boundingbox color 112233ff\n"
                             "vertices 0 0 4 0 4 4 0 4\n"
                             "end\n"
                             "attachment root.cut.cut clipping\n"
                             "vertices 0 0 1 0 1 1\n"
                             "end\n"
                             "attachment root.body.square region\n"
                             "rect -4 -4 8 8 color ff0000ff\n"
                             "end\n"
                             "attachment root.hidden.ghost path\n"
                             "vertices 0 0 0 1 0 2 0 3 0 4 0 5 0 6 0 7 0 8\n"
                             "end\n"
                             "attachment root.net.net mesh width 2 height 2 hull 3\n"
                             "uvs 0 0 1 0 0 1\ntriangles 0 1 2\nvertices 0 0 2 0 0 2\n"
                             "end\n"
                             "attachment root.copy.copy linkedmesh parent net slot root.net\n"
                             "end\n";

// The text of the check read into its skeleton, then its setup pose put in the world. The answer is the answer of the
// read
static unsigned int posed(void)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    // the text of the check is a few hundred bytes
    const unsigned int length = (unsigned int)(EMBED_SIZEOF(s_text) - 1u);
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = s_text,
                                            .length = length, .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    const unsigned int answer = EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = s_text, .length = length,
                                           .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
    if (answer == REDDO2D_READ)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = 0u);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &s_pose);
    }
    return answer;
}

// whether the `count` places at `places` are those of `expected`, x and y of each
static int places_are(const float *places, const float *expected, unsigned int count)
{
    int same = 1;
    for (unsigned int at = 0u; at < (2u * count); at += 1u)
    {
        same = same && (places[at] == expected[at]);
    }
    return same;
}

static void outlines_checked(void)
{
    cli_check(posed() == REDDO2D_READ, "a skeleton with a path, a `boundingbox` and a clip reads");
    unsigned int count = 0u;
    const unsigned int room =
        EMBED_CALL(reddo2d_bake.outline_room, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .count_out = &count);
    cli_check((count == 7u) && (room == 32u),
              "each `slot` with an outline takes a record, and its room is the most vertices of its outlines");
    Reddo2dBakeOutline outlines[7];
    float places[64];
    EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose, .scale = 2u,
               .outlines_out = outlines, .places_out = places);
    cli_check((outlines[0].slot == 0u) && (outlines[0].type == REDDO2D_ATTACHMENT_PATH) && (outlines[0].closed == 1u) &&
                  (outlines[0].color == 0xff7f00ffu) && (outlines[0].first == 0u) && (outlines[0].count == 6u),
              "the path takes the first record, closed, in the color of a path of Spine");
    static const float line[12] = {20.0f, 0.0f, 22.0f, 0.0f, 24.0f, 0.0f, 26.0f, 0.0f, 28.0f, 0.0f, 30.0f, 0.0f};
    cli_check(places_are(places, line, 6u), "the vertices of the path are its world places at the scale");
    cli_check((outlines[1].slot == 1u) && (outlines[1].type == REDDO2D_ATTACHMENT_BOUNDINGBOX) &&
                  (outlines[1].color == 0x112233ffu) && (outlines[1].first == 6u) && (outlines[1].count == 4u),
              "the `boundingbox` keeps its own color, and its vertices follow those of the path");
    static const float box[8] = {20.0f, 0.0f, 28.0f, 0.0f, 28.0f, 8.0f, 20.0f, 8.0f};
    cli_check(places_are(places + 12u, box, 4u), "the vertices of the `boundingbox` are at the scale");
    cli_check((outlines[2].slot == 2u) && (outlines[2].type == REDDO2D_ATTACHMENT_CLIPPING) &&
                  (outlines[2].color == 0xce3a3affu) && (outlines[2].first == 10u) && (outlines[2].count == 3u),
              "the clip takes the color of a clip of Spine");
    cli_check((outlines[3].slot == 3u) && (outlines[3].type == REDDO2D_ATTACHMENT_REGION) &&
                  (outlines[3].first == 13u) && (outlines[3].count == 0u),
              "a region whose image has no size keeps its record and its room, with no corners");
    cli_check((outlines[4].slot == 4u) && (outlines[4].attachment == REDDO2D_NONE) && (outlines[4].first == 17u) &&
                  (outlines[4].count == 0u),
              "a `slot` that shows no outline keeps its record and its room, with no vertices");
    static const float net[6] = {20.0f, 0.0f, 24.0f, 0.0f, 20.0f, 4.0f};
    cli_check((outlines[5].type == REDDO2D_ATTACHMENT_MESH) && (outlines[5].first == 26u) &&
                  (outlines[5].count == 3u) && places_are(places + 52u, net, 3u),
              "the outline of a mesh has each of its vertices");
    cli_check((outlines[6].slot == 6u) && (outlines[6].count == 3u) && places_are(places + 58u, net, 3u),
              "a linked mesh in another `slot` has the vertices of its mesh");
    static Reddo2dBakeImage images[8];
    for (unsigned int at = 0u; (at < s_skeleton.count.attachments) && (at < 8u); at += 1u)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = images[at].name, .src = s_skeleton.attachments[at].path,
                   .bytes = REDDO2D_CHAIN_BYTES);
        images[at].width = 8u;
        images[at].height = 4u;
    }
    EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose, .scale = 2u,
               .images_read = images, .images = 8u, .outlines_out = outlines, .places_out = places);
    static const float corners[8] = {12.0f, -4.0f, 28.0f, -4.0f, 28.0f, 4.0f, 12.0f, 4.0f};
    cli_check((outlines[3].count == 4u) && places_are(places + 26u, corners, 4u),
              "the outline of a region is the corners of its image round its place");
    images[3].width = 0u;
    images[3].height = 0u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = images[3].box, .src = ((const float[4]){1.0f, -3.0f, 4.0f, 2.0f}),
               .bytes = EMBED_SIZEOF(images[3].box));
    EMBED_CALL(reddo2d_bake.outlined, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .pose_read = &s_pose, .scale = 2u,
               .images_read = images, .images = 8u, .outlines_out = outlines, .places_out = places);
    static const float drawing[8] = {22.0f, -6.0f, 30.0f, -6.0f, 30.0f, -2.0f, 22.0f, -2.0f};
    cli_check((outlines[3].count == 4u) && places_are(places + 26u, drawing, 4u),
              "the outline of inline shapes is the corners of their box, where they are drawn");
}

// The box of a run of shapes. The first group has a square and a line with a stroke, and the second has nothing to draw
static void boxes_checked(void)
{
    static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\">"
                                "<g id=\"drawn\"><rect x=\"1\" y=\"2\" width=\"4\" height=\"4\"/>"
                                "<line x1=\"5\" y1=\"8\" x2=\"9\" y2=\"8\" stroke=\"#fff\" stroke-width=\"2\"/></g>"
                                "<g id=\"none\"><rect x=\"1\" y=\"2\" width=\"4\" height=\"4\" fill=\"none\"/></g>"
                                "</svg>";
    static Reddo2dSvgFile s_file;
    unsigned int line = 0u;
    // the text of the check is a few hundred bytes
    const unsigned int answer = EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = s_art,
                                           .length = (unsigned int)EMBED_SIZEOF(s_art) - 1u, .file = &s_file,
                                           .owner = g_view_owner, .line_out = &line);
    cli_check((answer == REDDO2D_READ) && (s_file.document.groups_count == 2u), "the art of two groups reads");
    if (answer != REDDO2D_READ)
    {
        return;
    }
    float box[2][4];
    unsigned int read = REDDO2D_READ;
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const Reddo2dSvgGroup *const group = &s_file.document.groups[at];
        const unsigned int boxed =
            EMBED_CALL(reddo2d_svg_boxed, Reddo2dSvgPaintCfg, .document_read = &s_file.document,
                       .transform = {.scale_x = 2.0f, .scale_y = 1.0f}, .first_shape = group->first_shape,
                       .shapes = group->shapes, .owner = g_view_owner, .box_out = box[at]);
        read = (read == REDDO2D_READ) ? boxed : read;
    }
    static const float drawn[4] = {2.0f, 2.0f, 16.0f, 7.0f};
    static const float none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    cli_check((read == REDDO2D_READ) && places_are(box[0], drawn, 2u),
              "the box of a run holds its fills and the width of its strokes, through the transform");
    cli_check(places_are(box[1], none, 2u), "a run that draws nothing has an empty box");
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &s_file, .owner = g_view_owner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    outlines_checked();
    boxes_checked();
    return cli_on_check();
}
