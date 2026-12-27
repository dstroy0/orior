// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// sequence_test.c: the check of the sequence of an attachment. Its keys read, and a wrong count, setup frame, mode or
// delay is a refusal. The pose gives the image of each mode, as SequenceTimeline of Spine does. A bake draws the image
// that the pose shows, from the numbered files of the art, for a region, a mesh and a linked mesh. An image of a
// sequence draws its own mask
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check at the alignment of a double, and the room of the regions and of a page
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_REGIONS 8u
#define CHECK_ATLAS_PAGES 4u
#define CHECK_PAGE_PIXELS (64u * 64u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dPose s_pose;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlas s_atlas;
static Color s_page[CHECK_PAGE_PIXELS];
static Color s_mask_page[CHECK_PAGE_PIXELS];
static unsigned int s_page_width;

// the head of a skeleton of one `slot` in a frame of 16 by 16, and the body of a mesh of 8 by 8
#define CHECK_HEAD                                                                                                     \
    "skeleton band\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\nslot root.body attachment walk\nskin default\n"
#define CHECK_BODY "uvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\nvertices -4 -4 4 -4 4 4 -4 4\nend\n"
// a region with three images, and an animation of three frames that plays them
#define CHECK_REGION "attachment root.body.walk region path walk_ width 8 height 8 count 3 digits 2\nend\n"
#define CHECK_KEYS "animation go\ntime 0\nroot.body.sequence(walk loop 1 1)\ntime 3\nroot.body.attachment(walk)\nend\n"

// the images of the art, walk_01 to walk_03, each of one color, and the masks of the first and the third
#define CHECK_PARTS 5u
#define CHECK_MASK 0xff204060u
static Color s_red[4] = {0xffff0000u, 0xffff0000u, 0xffff0000u, 0xffff0000u};
static Color s_green[4] = {0xff00ff00u, 0xff00ff00u, 0xff00ff00u, 0xff00ff00u};
static Color s_blue[4] = {0xff0000ffu, 0xff0000ffu, 0xff0000ffu, 0xff0000ffu};
static const Raster s_red_raster = {.width = 2u, .height = 2u, .pixels = s_red};
static const Raster s_green_raster = {.width = 2u, .height = 2u, .pixels = s_green};
static const Raster s_blue_raster = {.width = 2u, .height = 2u, .pixels = s_blue};
static Color s_mask[4] = {CHECK_MASK, CHECK_MASK, CHECK_MASK, CHECK_MASK};
static const Raster s_mask_raster = {.width = 2u, .height = 2u, .pixels = s_mask};
static const Raster *const s_rasters[4] = {&s_red_raster, &s_green_raster, &s_blue_raster, &s_mask_raster};
static const Reddo2dPngPart s_parts[CHECK_PARTS] = {{.name = "walk", .index = 1, .file = 0u},
                                                    {.name = "walk", .index = 2, .file = 1u},
                                                    {.name = "walk", .index = 3, .file = 2u},
                                                    {.name = "walk_01_m", .index = -1, .file = 3u},
                                                    {.name = "walk_03_m", .index = -1, .file = 3u}};

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// The text read into the skeleton of the check, with the line of a refusal into `line`. The answer is the answer of
// the read
static unsigned int read_of(const char *text, unsigned int *line)
{
    Reddo2dSkeletonCounts counts;
    const unsigned int counted = EMBED_CALL(reddo2d_skeleton.counted, Reddo2dSkeletonCfg, .text = text,
                                            .length = length_of(text), .counts_out = &counts);
    if (counted != REDDO2D_READ)
    {
        return counted;
    }
    if (EMBED_CALL(reddo2d_skeleton.bytes, Reddo2dSkeletonCfg, .counts = &counts) > EMBED_SIZEOF(s_cell))
    {
        return REDDO2D_NO_CELL;
    }
    EMBED_CALL(reddo2d_skeleton.laid, Reddo2dSkeletonCfg, .counts = &counts, .cell = s_cell, .skeleton = &s_skeleton);
    return EMBED_CALL(reddo2d_skeleton.read, Reddo2dSkeletonCfg, .text = text, .length = length_of(text),
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = line);
}

// whether the text `text` is the refusal `answer` at the line `at`
static int refused_as(const char *text, unsigned int answer, unsigned int at)
{
    unsigned int line = 0u;
    return (read_of(text, &line) == answer) && (line == at);
}

static void read_checked(void)
{
    unsigned int line = 0u;
    cli_check(read_of(CHECK_HEAD CHECK_REGION CHECK_KEYS, &line) == REDDO2D_READ, "a sequence and its key read");
    const double *const value = s_skeleton.attachments[0].value;
    cli_check((value[REDDO2D_ATTACHMENT_SEQUENCE_COUNT] == 3.0) && (value[REDDO2D_ATTACHMENT_SEQUENCE_START] == 1.0) &&
                  (value[REDDO2D_ATTACHMENT_SEQUENCE_DIGITS] == 2.0) &&
                  (value[REDDO2D_ATTACHMENT_SEQUENCE_SETUP] == 0.0),
              "the first number is 1 and the setup frame is 0 where the text gives none");
    cli_check(
        refused_as(CHECK_HEAD "attachment root.body.walk region path walk_ start 2\nend\n", REDDO2D_WORD_COUNT, 9u),
        "a key of a sequence with no count is a refusal");
    cli_check(
        refused_as(CHECK_HEAD "attachment root.body.walk region path walk_ count 3 setup 3\nend\n", REDDO2D_RANGE,
                   9u) &&
            refused_as(CHECK_HEAD "attachment root.body.walk region path walk_ count 1025\nend\n", REDDO2D_RANGE, 9u),
        "a setup frame past the images is a refusal, and so are too many images");
    cli_check(refused_as(CHECK_HEAD CHECK_REGION "animation go\ntime 0\nroot.body.sequence(walk loop 0)\nend\n",
                         REDDO2D_RANGE, 13u),
              "a mode that plays needs the seconds of an image");
    cli_check(refused_as(CHECK_HEAD "attachment root.body.walk region\nend\n"
                                    "animation go\ntime 0\nroot.body.sequence(walk hold 0)\nend\n",
                         REDDO2D_NAME_UNKNOWN, 13u),
              "a key of an attachment with no sequence is a refusal");
}

// The images that a sequence of `count` images shows at the first eight steps of a key of the mode `mode` from its
// image 1. The image of the step 0 is the highest digit of the answer
static unsigned int shown_of(const char *count, const char *mode)
{
    char text[1024];
    unsigned int line = 0u;
    VerbaLinea out = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&out, CHECK_HEAD "attachment root.body.walk region path walk_ count ");
    mmgr_line_put(&out, count);
    mmgr_line_put(&out, "\nend\nanimation go\ntime 1\nroot.body.sequence(walk ");
    mmgr_line_put(&out, mode);
    mmgr_line_put(&out, " 1 0.1)\nend\n");
    (void)mmgr_line_finish(&out);
    if (read_of(text, &line) != REDDO2D_READ)
    {
        return REDDO2D_NONE;
    }
    unsigned int shown = 0u;
    for (unsigned int step = 0u; step < 8u; step += 1u)
    {
        EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose,
                   .skin = REDDO2D_NONE);
        EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u,
                   .time = 1.0 + ((double)step * 0.1));
        shown = (shown * 10u) + s_pose.slots[0].sequence;
    }
    return shown;
}

static void modes_checked(void)
{
    cli_check((shown_of("4", "hold") == 11111111u) && (shown_of("4", "once") == 12333333u) &&
                  (shown_of("4", "loop") == 12301230u) && (shown_of("4", "pingpong") == 12321012u),
              "hold, once, loop and pingpong show the images of Spine");
    cli_check((shown_of("4", "onceReverse") == 21000000u) && (shown_of("4", "loopReverse") == 21032103u) &&
                  (shown_of("4", "pingpongReverse") == 21012321u),
              "each reverse mode goes from the last image");
    cli_check((shown_of("1", "pingpong") == 0u) && (shown_of("1", "pingpongReverse") == 0u) &&
                  (shown_of("1", "loop") == 0u),
              "a sequence of one image shows it in each mode");
    EMBED_CALL(reddo2d_pose.setup, Reddo2dPoseCfg, .skeleton_read = &s_skeleton, .pose = &s_pose, .skin = REDDO2D_NONE);
    EMBED_CALL(reddo2d_pose.animated, Reddo2dPoseCfg, .pose = &s_pose, .animation = 0u, .time = 0.5);
    cli_check(s_pose.slots[0].sequence == REDDO2D_NONE, "the setup frame shows before the first key");
}

// the pixels of `raster` into `kept`, where they fit the check
static void raster_kept(Color *kept, const Raster *raster)
{
    const unsigned long long pixels = (unsigned long long)raster->width * raster->height;
    if (pixels <= CHECK_PAGE_PIXELS)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = raster->pixels,
                   .bytes = (embed_word)pixels * EMBED_SIZEOF(Color));
    }
}

// the masks of the page that the bake gives
static void mask_kept(void *context, unsigned int kind, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    if (kind == REDDO2D_COMPANION_MASK)
    {
        raster_kept(s_mask_page, raster);
    }
}

// the page that the bake gives
static void page_kept(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    s_page_width = raster->width;
    raster_kept(s_page, raster);
}

// The bake of the text `text`, with its setup pose first and `count` parts of the art. The line of a refusal goes into
// `refused`. The answer is the answer of the read, or of the bake
static unsigned int baked(const char *text, unsigned int count, unsigned int *refused)
{
    const unsigned int answer = read_of(text, refused);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    s_atlas = (Reddo2dAtlas){
        .pages = s_atlas_pages, .pages_room = CHECK_ATLAS_PAGES, .regions = s_regions, .regions_room = CHECK_REGIONS};
    return EMBED_CALL(reddo2d_bake.baked, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .parts_read = s_parts,
                      .parts_count = count, .rasters = s_rasters, .skin = REDDO2D_NONE, .page_side = 64u, .setup = 1u,
                      .atlas = &s_atlas, .page_put = page_kept,
                      .companion_put = (count == CHECK_PARTS) ? mask_kept : EMBED_NULL, .owner = g_view_owner,
                      .refused_out = refused);
}

// The color on `page` of the middle of the frame `index` of the animation go, or of the setup pose for REDDO2D_NONE.
// The setup pose has the name of the skeleton
static Color frame_color(const Color *page, unsigned int index)
{
    const char *const name = (index == REDDO2D_NONE) ? "band" : "band.go";
    for (unsigned int at = 0u; at < s_atlas.regions_count; at += 1u)
    {
        const Reddo2dAtlasRegion *const region = &s_regions[at];
        const int same = EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = region->name, .other = name,
                                    .cap = REDDO2D_CHAIN_BYTES) != EMBED_FALSE;
        // the check has a few frames
        if (same && ((index == REDDO2D_NONE) || (region->index == (embed_i32)index)))
        {
            return page[((region->y + (region->height / 2u)) * s_page_width) + region->x + (region->width / 2u)];
        }
    }
    return 0u;
}

// whether the setup pose shows the first image, and the three frames of the animation show the second, the third and
// the first
static int frames_played(void)
{
    return (frame_color(s_page, REDDO2D_NONE) == s_red[0]) && (frame_color(s_page, 0u) == s_green[0]) &&
           (frame_color(s_page, 1u) == s_blue[0]) && (frame_color(s_page, 2u) == s_red[0]);
}

static void bake_checked(void)
{
    unsigned int refused = 0u;
    cli_check((baked(CHECK_HEAD CHECK_REGION CHECK_KEYS, 3u, &refused) == REDDO2D_READ) && frames_played(),
              "the frames of a region show the images of its sequence");
    cli_check(
        (baked(CHECK_HEAD "attachment root.body.walk mesh path walk_ count 3 digits 2\n" CHECK_BODY "end\n" CHECK_KEYS,
               3u, &refused) == REDDO2D_READ) &&
            frames_played(),
        "the frames of a mesh show the images of its sequence");
    cli_check((baked(CHECK_HEAD "attachment root.body.square mesh path walk_ count 3 digits 2\n" CHECK_BODY
                                "attachment root.body.walk linkedmesh parent square path walk_ count 3 digits 2\nend\n"
                                "animation go\ntime 0\nroot.body.sequence(square loop 1 1)\n"
                                "time 3\nroot.body.attachment(walk)\nend\n",
                     3u, &refused) == REDDO2D_READ) &&
                  frames_played(),
              "a linked mesh plays its images with the keys of its parent");
    cli_check((baked(CHECK_HEAD CHECK_REGION CHECK_KEYS, 2u, &refused) == REDDO2D_NAME_UNKNOWN) && (refused == 9u),
              "a sequence with an image that the art does not have refuses the bake at its line");
}

// the bake of `text` with the masks of the art. The second image has no mask, and thus its frame has white
static void masks_checked(const char *text, const char *said)
{
    unsigned int refused = 0u;
    cli_check((baked(text, CHECK_PARTS, &refused) == REDDO2D_READ) && frames_played() &&
                  (frame_color(s_mask_page, REDDO2D_NONE) == CHECK_MASK) &&
                  (frame_color(s_mask_page, 0u) == 0xffffffffu) && (frame_color(s_mask_page, 1u) == CHECK_MASK),
              said);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    read_checked();
    modes_checked();
    bake_checked();
    masks_checked(CHECK_HEAD CHECK_REGION CHECK_KEYS, "each image of a region draws its own mask");
    masks_checked(CHECK_HEAD "attachment root.body.walk mesh path walk_ count 3 digits 2\n" CHECK_BODY
                             "end\n" CHECK_KEYS,
                  "each image of a mesh draws its own mask");
    return cli_on_check();
}
