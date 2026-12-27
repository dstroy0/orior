// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sheet_test.c: the check of the sheet of a skeleton. A sheet makes from its text with a region for each frame. A
// sheet written to a folder gives each page as a PNG and its atlas. The atlas reads back to its regions, and the page
// reads back to the red of the square. A sheet with bones holds each bone of each frame. A sheet with the setup pose
// bakes it first, under the name of the skeleton
//
// A pose bake draws one pose at a time, and a new pose clears the old one.
//
// A written sheet has a file for the normals and a file for the mask of each page where its art gives them.
//
// A refusal of the read gives its line and its step. A refusal of the art names its step. A folder that is not there
// is a file that does not write
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/sheet.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_REGIONS 8u
// the pages of the atlas of the check at most
#define CHECK_ATLAS_PAGES 4u
#define CHECK_FILE (1u << 16u)

static char s_root[PATH_MAX_LEN];
static Reddo2dSheet s_sheet;
static unsigned int s_pages;
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlas s_atlas;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static unsigned char s_file[CHECK_FILE];

// the square of the bake check, in an animation of two frames
static const char s_square[] = "skeleton dot\n"
                               "x -8\n"
                               "y -8\n"
                               "size 16 16\n"
                               "fps 2\n"
                               "bone root\n"
                               "slot root.body attachment square\n"
                               "skin default\n"
                               "attachment root.body.square region\n"
                               "rect -4 -4 8 8 color ff0000ff\n"
                               "end\n"
                               "end\n"
                               "animation move\n"
                               "time 0\n"
                               "root.translate(px 0 0)\n"
                               "time 1\n"
                               "root.translate(px 4 0)\n"
                               "end\n";

// the square on a bone of length 4 at the middle of the frame, in an animation of two frames
static const char s_long[] = "skeleton dot\n"
                             "x -8\n"
                             "y -8\n"
                             "size 16 16\n"
                             "fps 2\n"
                             "bone root length 4\n"
                             "slot root.body attachment square\n"
                             "skin default\n"
                             "attachment root.body.square region\n"
                             "rect -4 -4 8 8 color ff0000ff\n"
                             "end\n"
                             "end\n"
                             "animation move\n"
                             "time 0\n"
                             "root.translate(px 0 0)\n"
                             "time 1\n"
                             "root.translate(px 4 0)\n"
                             "end\n";

// a skeleton with a word that the grammar does not hold at its line 2, and one whose art is not there
static const char s_bad[] = "skeleton bad\nwobble 3\n";
static const char s_lost[] = "skeleton lost\nsize 16 16\nfps 2\nimages gone.svg\n";

// a skeleton with an image of 4 by 4 pixels from the folder `faces`
static const char s_faces[] = "skeleton face\nx -4\ny -4\nsize 8 8\nfps 1\nimages faces\nbone root\n"
                              "slot root.body attachment face\nskin default\n"
                              "attachment root.body.face region width 4 height 4\n"
                              "end\nanimation still\ntime 0\nend\n";
// a normal to the right, and a mask with an alpha below 255
#define CHECK_RIGHT 0xffff8080u
#define CHECK_MASK 0x40806020u

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = {path, PATH_MAX_LEN, 0ULL};
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// a page of the bake counted
static void page_counted(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    (void)raster;
    s_pages += 1u;
}

// The sheet of `text` made, or written into `out` where it is not EMBED_NULL. The answer is the answer of the call
static unsigned int sheet_of(const char *text, const char *out, unsigned int *line, unsigned int *step)
{
    s_pages = 0u;
    if (out == EMBED_NULL)
    {
        return EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = text, .length = length_of(text),
                          .folder = s_root, .page_side = 64u, .page_put = page_counted, .sheet = &s_sheet,
                          .owner = g_view_owner, .line_out = line, .step_out = step);
    }
    return EMBED_CALL(reddo2d_sheet.written, Reddo2dSheetCfg, .text = text, .length = length_of(text), .folder = s_root,
                      .page_side = 64u, .sheet = &s_sheet, .owner = g_view_owner, .line_out = line, .step_out = step,
                      .out = out);
}

// 1 where the bone `bone` is at `x0`, `y0` with its tip at `x1`, `y1`, inside a hundredth of a pixel
static int bone_at(const Reddo2dBakeBone *bone, float x0, float y0, float x1, float y1)
{
    const float far = arith_abs_f32(bone->x0 - x0) + arith_abs_f32(bone->y0 - y0) + arith_abs_f32(bone->x1 - x1) +
                      arith_abs_f32(bone->y1 - y1);
    return far < 0.01f;
}

// The bones of each frame of a sheet that asks for them. The second frame is half a second on, and the bone is two
// pixels across from the first
static void bones_checked(void)
{
    unsigned int line = 0u;
    unsigned int step = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = s_long, .length = length_of(s_long), .folder = s_root,
                   .page_side = 64u, .bones = 1u, .page_put = page_counted, .sheet = &s_sheet, .owner = g_view_owner,
                   .line_out = &line, .step_out = &step);
    const Reddo2dAtlasRegion *const regions = s_sheet.atlas.regions;
    const int made = (answer == REDDO2D_READ) && (s_sheet.bones != EMBED_NULL) && (s_sheet.atlas.regions_count == 2u);
    const Reddo2dBakeBone *const first = made ? &s_sheet.bones[regions[0].frame] : EMBED_NULL;
    const Reddo2dBakeBone *const second = made ? &s_sheet.bones[regions[1].frame] : EMBED_NULL;
    cli_check(made && (regions[0].index == 0) && (regions[1].index == 1) && bone_at(first, 8.0f, 8.0f, 12.0f, 8.0f) &&
                  bone_at(second, 10.0f, 8.0f, 14.0f, 8.0f),
              "a sheet with bones holds the origin and the tip of each bone of each frame");
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    cli_check(s_sheet.bones == EMBED_NULL, "the end of a sheet gives back the cell of its bones");
    cli_check((sheet_of(s_long, EMBED_NULL, &line, &step) == REDDO2D_READ) && (s_sheet.bones == EMBED_NULL),
              "a sheet that asks for no bones takes no cell for them");
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
}

static void setup_checked(void)
{
    unsigned int line = 0u;
    unsigned int step = 0u;
    const unsigned int answer =
        EMBED_CALL(reddo2d_sheet.made, Reddo2dSheetCfg, .text = s_long, .length = length_of(s_long), .folder = s_root,
                   .page_side = 64u, .bones = 1u, .setup = 1u, .page_put = page_counted, .sheet = &s_sheet,
                   .owner = g_view_owner, .line_out = &line, .step_out = &step);
    const Reddo2dAtlasRegion *const regions = s_sheet.atlas.regions;
    const int made = (answer == REDDO2D_READ) && (s_sheet.atlas.regions_count == 3u);
    cli_check(made &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = regions[0].name, .other = "dot",
                              .cap = REDDO2D_CHAIN_BYTES) != 0) &&
                  (regions[0].index == 0) && (regions[0].frame == 0u),
              "a sheet with the setup pose bakes it first, as a region of the name of the skeleton");
    cli_check(made && bone_at(&s_sheet.bones[0], 8.0f, 8.0f, 12.0f, 8.0f),
              "the bone of the setup pose stands at the place of its statement");
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
}

// the pixel at `x`, `y` of the frame of the pose bake of the sheet
static Color posed_pixel(unsigned int x, unsigned int y)
{
    const Raster *const frame = &s_sheet.pose_bake.frame;
    return frame->pixels[((embed_word)y * frame->width) + x];
}

// The pose bake of the square. The setup pose draws the square in the middle of the frame, and its box holds it. The
// root two units across moves the square and its box, and the old place goes clear. The end gives back each cell. A
// refusal of the art names its step, and leaves the pose bake closed
static void pose_bake_checked(void)
{
    unsigned int line = 0u;
    unsigned int step = 0u;
    const unsigned int begun =
        EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = s_square, .length = length_of(s_square),
                   .folder = s_root, .sheet = &s_sheet, .owner = g_view_owner, .line_out = &line, .step_out = &step);
    const Reddo2dSkeleton *const skeleton = &s_sheet.skeleton;
    static Reddo2dPose pose;
    // the place of the box of the square is far inside the range of a float
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = skeleton, .pose = &pose, .skin = REDDO2D_NONE,
               .x = (float)-skeleton->x, .y = (float)-skeleton->y);
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &pose);
    const unsigned int *const box = s_sheet.pose_bake.box;
    cli_check((begun == REDDO2D_READ) && (s_sheet.pose_bake.cell != EMBED_NULL) &&
                  (EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_sheet, .pose_read = &pose,
                              .line_out = &line) == REDDO2D_READ) &&
                  (box[0] == 4u) && (box[1] == 4u) && (box[2] == 8u) && (box[3] == 8u) &&
                  (posed_pixel(8u, 8u) == 0xffff0000u),
              "a pose_bake draws the setup pose, and its box holds the square");
    // the square of 8 by 8 from 4, 4 stands at 11, 13 of a view of 40 by 30 at the scale 3, and the pose bake stays
    const Reddo2dBakeView view = {.width = 40u, .height = 30u, .scale = 3.0f, .x = -1.0f, .y = 1.0f};
    const unsigned int *const seen = s_sheet.view_bake.box;
    cli_check((EMBED_CALL(reddo2d_sheet.viewed, Reddo2dSheetCfg, .sheet = &s_sheet, .pose_read = &pose,
                          .view_read = &view, .owner = g_view_owner, .line_out = &line) == REDDO2D_READ) &&
                  (seen[0] == 11u) && (seen[1] == 13u) && (seen[2] == 24u) && (seen[3] == 17u) &&
                  (s_sheet.view_bake.frame.width == 40u) && (box[0] == 4u) && (box[2] == 8u),
              "a view of a pose bake draws the pose at its scale and place, cut at its edge");
    // a second pose bake takes a copy of the skeleton, and draws the same square with no text
    static Reddo2dSheet s_copy;
    const unsigned int *const other = s_copy.pose_bake.box;
    cli_check(
        (EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .skeleton_read = skeleton, .folder = s_root,
                    .sheet = &s_copy, .owner = g_view_owner, .line_out = &line, .step_out = &step) == REDDO2D_READ) &&
            (s_copy.skeleton.bones != skeleton->bones) &&
            (s_copy.skeleton.count.attachments == skeleton->count.attachments) &&
            (EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_copy, .pose_read = &pose,
                        .line_out = &line) == REDDO2D_READ) &&
            (other[0] == box[0]) && (other[1] == box[1]) && (other[2] == box[2]) && (other[3] == box[3]),
        "a pose_bake of a skeleton draws what that of its text does");
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_copy, .owner = g_view_owner);
    pose.bones[0].local.x += 2.0f;
    EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &pose);
    cli_check((EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_sheet, .pose_read = &pose,
                          .line_out = &line) == REDDO2D_READ) &&
                  (box[0] == 6u) && (box[2] == 8u) && (posed_pixel(4u, 8u) == 0u) &&
                  (posed_pixel(13u, 8u) == 0xffff0000u),
              "a new pose moves the square, and the old place goes clear");
    EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    cli_check((s_sheet.pose_bake.cell == EMBED_NULL) && (s_sheet.skeleton_cell == EMBED_NULL),
              "the end of a pose_bake gives back each cell");
    cli_check((EMBED_CALL(reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = s_lost, .length = length_of(s_lost),
                          .folder = s_root, .sheet = &s_sheet, .owner = g_view_owner, .line_out = &line,
                          .step_out = &step) == REDDO2D_NAME_UNKNOWN) &&
                  (step == REDDO2D_SHEET_ART) && (s_sheet.pose_bake.cell == EMBED_NULL),
              "a refusal of the art names its step, and the pose_bake stays closed");
}

// the file `relative` of the folder of the check read into the file of the check, with its bytes into `size`
static int file_read(const char *relative, unsigned long long *size)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    return platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, size);
}

// the count of the pixels `color` of the pose bake
static unsigned int posed_count(Color color)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < (16u * 16u); at += 1u)
    {
        count += (posed_pixel(at % 16u, at / 16u) == color) ? 1u : 0u;
    }
    return count;
}

// a skeleton whose art is not on the disk: a sheet with `missing` draws the image in red or in black
static void missing_checked(void)
{
    static const char s_gone[] = "skeleton gone\n"
                                 "size 16 16\n"
                                 "images gone\n"
                                 "bone root x 8 y 8\n"
                                 "slot root.one attachment one\n"
                                 "skin default\n"
                                 "attachment root.one.one region width 8 height 8\n"
                                 "end\n";
    static const unsigned int s_ways[2] = {REDDO2D_MISSING_SHOWN, REDDO2D_MISSING_BLACK};
    static const Color s_colors[2] = {0xffb01c2cu, 0xff000000u};
    unsigned int line = 0u;
    unsigned int step = 0u;
    cli_check(sheet_of(s_gone, EMBED_NULL, &line, &step) == REDDO2D_NAME_UNKNOWN, "missing art refuses a build");
    for (unsigned int way = 0u; way < 2u; way += 1u)
    {
        const unsigned int begun = EMBED_CALL(
            reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = s_gone, .length = length_of(s_gone), .folder = s_root,
            .sheet = &s_sheet, .owner = g_view_owner, .line_out = &line, .step_out = &step, .missing = s_ways[way]);
        cli_check(begun == REDDO2D_READ, "a sheet that draws missing images makes with no art");
        if (begun != REDDO2D_READ)
        {
            continue;
        }
        static Reddo2dPose pose;
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_sheet.skeleton, .pose = &pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &pose);
        const unsigned int drawn =
            EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_sheet, .pose_read = &pose, .line_out = &line);
        const unsigned int pixels = posed_count(s_colors[way]);
        cli_check((drawn == REDDO2D_READ) && ((way == 0u) ? ((pixels > 16u) && (pixels < 64u)) : (pixels == 64u)),
                  "a missing image is red with a cross, or black, at the size of the image");
        EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    }
}

// a mirrored square: a sheet with `culled` does not draw it, and one with no `culled` does
static void culled_checked(void)
{
    static const char s_back[] = "skeleton back\n"
                                 "size 16 16\n"
                                 "bone root x 8 y 8 scaleX -1\n"
                                 "slot root.one attachment one\n"
                                 "skin default\n"
                                 "attachment root.one.one region\n"
                                 "rect -4 -4 8 8 color ff0000ff\n"
                                 "end\n"
                                 "end\n";
    unsigned int line = 0u;
    unsigned int step = 0u;
    for (unsigned int culled = 0u; culled < 2u; culled += 1u)
    {
        static Reddo2dPose pose;
        const unsigned int begun = EMBED_CALL(
            reddo2d_sheet.pose_begun, Reddo2dSheetCfg, .text = s_back, .length = length_of(s_back), .folder = s_root,
            .sheet = &s_sheet, .owner = g_view_owner, .line_out = &line, .step_out = &step, .culled = culled);
        cli_check(begun == REDDO2D_READ, "the mirrored square begins its pose_bake");
        if (begun != REDDO2D_READ)
        {
            continue;
        }
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_sheet.skeleton, .pose = &pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.world, Reddo2dPoseCfg, .pose = &pose);
        const unsigned int drawn =
            EMBED_CALL(reddo2d_sheet.posed, Reddo2dSheetCfg, .sheet = &s_sheet, .pose_read = &pose, .line_out = &line);
        cli_check((drawn == REDDO2D_READ) && (posed_count(0xffff0000u) == ((culled == 1u) ? 0u : 64u)),
                  "a mirrored region draws only where the sheet has no `culled`");
        EMBED_CALL(reddo2d_sheet.pose_ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    }
}

static void made_checked(void)
{
    unsigned int line = 0u;
    unsigned int step = 0u;
    cli_check((sheet_of(s_square, EMBED_NULL, &line, &step) == REDDO2D_READ) && (s_sheet.atlas.regions_count == 2u) &&
                  (s_pages == 1u),
              "a sheet makes with a region for each frame, and its page goes to the caller");
    EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_sheet, .owner = g_view_owner);
    cli_check((sheet_of(s_bad, EMBED_NULL, &line, &step) == REDDO2D_UNKNOWN) && (line == 2u) &&
                  (step == REDDO2D_SHEET_SKELETON),
              "a refusal of the read gives its line and its step");
    cli_check((sheet_of(s_lost, EMBED_NULL, &line, &step) == REDDO2D_NAME_UNKNOWN) && (step == REDDO2D_SHEET_ART) &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_sheet.skeleton.images, .other = "gone.svg",
                              .cap = REDDO2D_CHAIN_BYTES) != 0),
              "a refusal of the art names its step, and the skeleton still names its art");
}

static void written_checked(void)
{
    char out[PATH_MAX_LEN];
    path_of("out", out);
    cli_check(platform_folder_made(out), "the folder of the sheet is made");
    unsigned int line = 0u;
    unsigned int step = 0u;
    cli_check(sheet_of(s_square, out, &line, &step) == REDDO2D_READ, "a sheet writes to its folder");
    unsigned long long size = 0ULL;
    const int atlas_read = file_read("out/dot.atlas", &size);
    s_file[size] = '\0';
    s_atlas = (Reddo2dAtlas){
        .pages = s_atlas_pages, .pages_room = CHECK_ATLAS_PAGES, .regions = s_regions, .regions_room = CHECK_REGIONS};
    // the atlas of the check is a few hundred bytes
    cli_check(
        atlas_read &&
            (EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = (const char *)s_file, .length = (unsigned int)size,
                        .atlas = &s_atlas, .line_out = &line, .owner = g_view_owner) == REDDO2D_READ) &&
            (s_atlas.regions_count == 2u) && (s_atlas.pages_count == 1u),
        "the atlas reads back to a region for each frame on one page");
    Raster page = {0};
    const int page_read = file_read("out/dot.png", &size);
    cli_check(page_read &&
                  (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = s_file, .size = size,
                              .raster_out = &page, .owner = g_view_owner) == REDDO2D_READ) &&
                  (page.pixels[0] == 0xffff0000u),
              "the page reads back to the red of the square");
    if (page.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(page.pixels, g_view_owner);
    }
    path_of("missing", out);
    cli_check((sheet_of(s_square, out, &line, &step) == REDDO2D_UNWRITTEN) && (step == REDDO2D_SHEET_BAKE),
              "a folder that is not there is a file that does not write");
}

// the image `relative` of 4 by 4 pixels of `color` written into the folder of the check
static void image_written(const char *relative, Color color)
{
    static Color s_pixels[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        s_pixels[at] = color;
    }
    const Raster raster = {.width = 4u, .height = 4u, .pixels = s_pixels};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = 4u, .height = 4u, .raster = &raster, .out = s_file,
                     .room = EMBED_SIZEOF(s_file), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, s_file, size);
}

// whether the file `relative` is an image of the size of the one page of the sheet, with the pixel `color` at its
// middle
static int image_is(const char *relative, Color color)
{
    unsigned long long size = 0ULL;
    Raster image = {0};
    const int read =
        file_read(relative, &size) && (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = s_file, .size = size,
                                                  .raster_out = &image, .owner = g_view_owner) == REDDO2D_READ);
    const int same = read && (image.width == 4u) && (image.height == 4u) && (image.pixels[5] == color);
    if (image.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(image.pixels, g_view_owner);
    }
    return same;
}

// the sheet of the image `face` written into the folder `folder` of the check: the answer
static unsigned int faces_written(const char *folder)
{
    char out[PATH_MAX_LEN];
    unsigned int line = 0u;
    unsigned int step = 0u;
    path_of(folder, out);
    (void)platform_folder_made(out);
    return sheet_of(s_faces, out, &line, &step);
}

// The normals and the mask of a page go into files beside it, under the names that a game reads. A sheet whose art has
// neither writes neither. One that does not write stops the sheet
static void companions_checked(void)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    path_of("faces", path);
    (void)platform_folder_made(path);
    image_written("faces/face.png", 0xff0000ffu);
    cli_check((faces_written("plain") == REDDO2D_READ) && image_is("plain/face.png", 0xff0000ffu) &&
                  !file_read("plain/face_n.png", &size) && !file_read("plain/face_m.png", &size),
              "a sheet whose art has no companion writes its page alone");
    image_written("faces/face_n.png", CHECK_RIGHT);
    image_written("faces/face_m.png", CHECK_MASK);
    cli_check((faces_written("lit") == REDDO2D_READ) && image_is("lit/face.png", 0xff0000ffu),
              "a sheet whose art has companions writes its page");
    cli_check(image_is("lit/face_n.png", CHECK_RIGHT), "the normals of the page go into the file with _n");
    cli_check(image_is("lit/face_m.png", CHECK_MASK), "the mask goes into the file with _m, with its four channels");
    path_of("closed/face_n.png", path);
    char folder[PATH_MAX_LEN];
    path_of("closed", folder);
    (void)platform_folder_made(folder);
    (void)platform_folder_made(path);
    cli_check(faces_written("closed") == REDDO2D_UNWRITTEN, "normals that do not write stop the sheet");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("sheet_tree", s_root);
    made_checked();
    missing_checked();
    culled_checked();
    bones_checked();
    setup_checked();
    pose_bake_checked();
    written_checked();
    companions_checked();
    return cli_on_check();
}
