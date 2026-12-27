// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_picture_test.c: the check of the image of one attachment alone. Each image comes in the middle of the raster
// of the check. The regions are of a PNG part, of a group of the SVG art and of inline shapes, and one mesh stands
// beside them
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../../../../includes/reddo/reddo2d/svg_file.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check at the alignment of a double, and the side of the raster
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_SIDE 16u
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPoseBake s_pose_bake;
static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
static unsigned int s_box[4];

// The attachments sort by their names. The first has a place, a turn and a scale, which its picture leaves out. The
// shapes stand far off the root
static const char s_parts_text[] =
    "skeleton t\nsize 8 8\nfps 1\nbone root\nslot root.body attachment a\nskin default\n"
    "attachment root.body.a region path face x 20 y 9 rotation 90 scaleX 3 width 8 height 4\n"
    "attachment root.body.b region path face width 64 height 32\n"
    "attachment root.body.c mesh path wide\n"
    "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices -4 -4 4 -4 4 4\nend\n"
    "attachment root.body.d region\nrect 40 -2 20 4 color ff0000ff\nend\n"
    "attachment root.body.e boundingbox\nvertices 0 0 4 0 4 4\nend\n"
    "end\n";
static const char s_group_text[] = "skeleton t\nsize 8 8\nfps 1\nbone root\nslot root.body attachment a\nskin default\n"
                                   "attachment root.body.a region path face x 5 rotation 45\n"
                                   "end\n";

// the art of SVG: a green box of 6 by 4 in the group `face`, away from the top left of the file
static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                            "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g>"
                            "</svg>";

// the parts of the check, in the order of their names: a blue part of 2 by 2 and a red part of 4 by 2
static Color s_blue[4] = {0xff0000ffu, 0xff0000ffu, 0xff0000ffu, 0xff0000ffu};
static Color s_red[8] = {0xffff0000u, 0xffff0000u, 0xffff0000u, 0xffff0000u,
                         0xffff0000u, 0xffff0000u, 0xffff0000u, 0xffff0000u};
static const Raster s_blue_raster = {.width = 2u, .height = 2u, .pixels = s_blue};
static const Raster s_red_raster = {.width = 4u, .height = 2u, .pixels = s_red};
static const Raster *const s_rasters[2] = {&s_blue_raster, &s_red_raster};
static const Reddo2dPngPart s_parts[2] = {{.name = "face", .index = -1, .file = 0u},
                                          {.name = "wide", .index = -1, .file = 1u}};

// the text of the check read, and its pose bake begun from the parts, or from the art `art` where it is not EMBED_NULL
static int begun(const char *text, const Reddo2dSvgDocument *art)
{
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = REDDO2D_FILE_BYTES);
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
    if ((EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text, .length = length,
                    .counts_out = &counts) != REDDO2D_READ) ||
        (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell)))
    {
        return 0;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return (EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length,
                       .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
           (EMBED_CALL(reddo2d_bake.pose_begun, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .art_read = art,
                       .parts_read = (art == EMBED_NULL) ? s_parts : EMBED_NULL,
                       .parts_count = (art == EMBED_NULL) ? 2u : 0u,
                       .rasters = (art == EMBED_NULL) ? s_rasters : EMBED_NULL, .scale = 1u, .pose_bake = &s_pose_bake,
                       .owner = g_view_owner, .refused_out = &line) == REDDO2D_READ);
}

static void ended(void)
{
    EMBED_CALL(reddo2d_bake.pose_ended, Reddo2dBakeCfg, .pose_bake = &s_pose_bake, .owner = g_view_owner);
}

// 1 where the picture of the attachment `at` covers `width` by `height` in the middle, in the color `color`
static int pictures(unsigned int at, unsigned int width, unsigned int height, Color color)
{
    Raster raster = {.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int answer = EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &s_pose_bake,
                                           .attachment = at, .image_out = &raster, .box_out = s_box);
    return (answer == REDDO2D_READ) && (s_box[2] == width) && (s_box[3] == height) &&
           (s_box[0] == ((CHECK_SIDE - width) / 2u)) && (s_box[1] == ((CHECK_SIDE - height) / 2u)) &&
           (s_pixels[((CHECK_SIDE / 2u) * CHECK_SIDE) + (CHECK_SIDE / 2u)] == color);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(begun(s_parts_text, EMBED_NULL), "the pose bake of the parts begins");
    cli_check(pictures(0u, 8u, 4u, 0xff0000ffu),
              "a region gives its image at its size, with no move, no turn and no scale");
    cli_check(pictures(1u, 16u, 8u, 0xff0000ffu), "an image past the raster gets smaller until it fits");
    cli_check(pictures(2u, 4u, 2u, 0xffff0000u), "a mesh gives its whole image");
    Raster raster = {.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int answer = EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &s_pose_bake,
                                           .attachment = 3u, .image_out = &raster, .box_out = s_box);
    cli_check((answer == REDDO2D_READ) && (s_box[2] >= 12u) && (s_box[3] >= 2u) && (s_box[3] <= 6u) &&
                  (ALPHA_OF(s_pixels[((CHECK_SIDE / 2u) * CHECK_SIDE) + (CHECK_SIDE / 2u)]) == 0xffu),
              "inline shapes far off the root fill the raster, with their middle in its middle");
    (void)EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &s_pose_bake, .attachment = 4u,
                     .image_out = &raster, .box_out = s_box);
    cli_check((s_box[2] == 0u) && (s_box[3] == 0u) && (s_pixels[0] == 0u), "a boundingbox has no image");
    cli_check(EMBED_CALL(reddo2d_bake.pictured, Reddo2dBakeCfg, .pose_bake = &s_pose_bake, .attachment = 5u,
                         .image_out = &raster, .box_out = s_box) == REDDO2D_RANGE,
              "an attachment past the last one is a refusal");
    ended();
    Reddo2dSvgFile file;
    unsigned int line = 0u;
    static char s_text[EMBED_SIZEOF(s_art)];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_text, .src = s_art, .bytes = EMBED_SIZEOF(s_art));
    const int read =
        EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = s_text, .length = EMBED_SIZEOF(s_art) - 1u,
                   .file = &file, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ;
    cli_check(read && begun(s_group_text, &file.document) && pictures(0u, 6u, 4u, 0xff00ff00u),
              "a group of the art gives its covered box");
    ended();
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &file, .owner = g_view_owner);
    return cli_on_check();
}
