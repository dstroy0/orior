// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_companion_test.c: the check of the normal maps and the masks of a bake. The part `face_n` gives the normals of
// the image `face`, and `face_m` gives its mask. A normal turns with its region, its bone and each triangle of its
// mesh. A mirror turns it over. A mask keeps its four channels as its file has them.
//
// The companion of a pixel that one image alone covers is whole, as a lamp blends it by the cover of the pixel. Two
// images blend theirs by their shares of the color. A clear texel of a mesh keeps the normal under it. An image with no
// companion gives the flat normal or white.
//
// A group of the SVG art gives a companion too. Two frames with the same colors and other normals take two places. A
// bake with no companion takes the bytes of a bake that asks for none
#include "../../../../../../includes/base/arith/arith.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../../../../includes/reddo/reddo2d/svg_file.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check, at the alignment of a double
#define CHECK_CELL_DOUBLES (1u << 16u)
// the regions and the pages of the atlas of the check
#define CHECK_REGIONS 16u
#define CHECK_ATLAS_PAGES 4u
// the most pixels of a page that the check keeps
#define CHECK_PAGE_PIXELS (64u * 64u)

// the flat normal, a normal to the right across its image, and a mask with an alpha below 255
#define CHECK_FLAT 0xff8080ffu
#define CHECK_RIGHT 0xffff8080u
#define CHECK_MASK 0x40806020u
#define CHECK_WHITE 0xffffffffu

static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlas s_atlas;
static Color s_page[CHECK_PAGE_PIXELS];
static Color s_companion_page[REDDO2D_COMPANIONS][CHECK_PAGE_PIXELS];
static unsigned int s_page_width;
static unsigned int s_pages;
static unsigned int s_companions[REDDO2D_COMPANIONS];

// the head of a skeleton of one `slot`, and the end of a skeleton whose animation holds still
#define CHECK_HEAD                                                                                                     \
    "skeleton face\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\nslot root.body attachment face\nskin default\n"
#define CHECK_STILL "end\nanimation still\ntime 0\nend\n"

// the image `face` at 4 by 4 pixels, then the same region turned by 90 degrees, mirrored, and moved by half a pixel
static const char s_face[] = CHECK_HEAD "attachment root.body.face region width 4 height 4\n" CHECK_STILL;
static const char s_turned[] = CHECK_HEAD "attachment root.body.face region width 4 height 4 rotation 90\n" CHECK_STILL;
static const char s_mirrored[] = CHECK_HEAD "attachment root.body.face region width 4 height 4 scaleX -1\n" CHECK_STILL;
static const char s_between[] = CHECK_HEAD "attachment root.body.face region width 4 height 4 x 0.5\n" CHECK_STILL;
// the image `face` in a `slot` of half alpha and half red
static const char s_faint[] = "skeleton faint\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\n"
                              "slot root.body attachment face color 80ffff80\nskin default\n"
                              "attachment root.body.face region width 4 height 4\n" CHECK_STILL;
// The image `plain`, which has no companion, over the image `face`
static const char s_over[] = "skeleton over\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\n"
                             "slot root.body attachment face\nslot root.front attachment plain\nskin default\n"
                             "attachment root.body.face region width 4 height 4\n"
                             "attachment root.front.plain region width 4 height 4\n" CHECK_STILL;
// The image `plain` at half alpha over the image `face`, then the same with the two at half alpha. Last, `plain` adds
// its color to that of `face`
#define CHECK_PAIR(BODY, FRONT)                                                                                        \
    "skeleton pair\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\n"                                                        \
    "slot root.body attachment face" BODY "\nslot root.front attachment plain" FRONT "\nskin default\n"                \
    "attachment root.body.face region width 4 height 4\n"                                                              \
    "attachment root.front.plain region width 4 height 4\n" CHECK_STILL
static const char s_over_half[] = CHECK_PAIR("", " color ffffff80");
static const char s_half_both[] = CHECK_PAIR(" color ffffff80", " color ffffff80");
static const char s_over_added[] = CHECK_PAIR("", " blend additive");
// the image `face` under a clip whose right side cuts its third column in half
static const char s_clipped[] = "skeleton cut\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\n"
                                "slot root.mask attachment half\nslot root.body attachment face\nskin default\n"
                                "attachment root.mask.half clipping end root.body\n"
                                "vertices -8 -8 0.5 -8 0.5 8 -8 8\nend\n"
                                "attachment root.body.face region width 4 height 4\n" CHECK_STILL;
// two images with the same colors and other normals, a frame of each
static const char s_two[] = "skeleton two\nx -8\ny -8\nsize 16 16\nfps 2\nbone root\nslot root.body attachment face\n"
                            "skin default\n"
                            "attachment root.body.face region width 4 height 4\n"
                            "attachment root.body.twin region width 4 height 4\n"
                            "end\nanimation move\ntime 0\nroot.body.attachment(face)\n"
                            "time 0.5\nroot.body.attachment(twin)\n"
                            "time 1\nroot.body.attachment(twin)\nend\n";
// the image `face` on a bone that turns by 90 degrees in 8 frames
static const char s_rolled[] = "skeleton rolled\nx -8\ny -8\nsize 16 16\nfps 8\nbone root\n"
                               "slot root.body attachment face\nskin default\n"
                               "attachment root.body.face region width 4 height 4\n"
                               "end\nanimation roll\ntime 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 90)\nend\n";
// a square of inline shapes, which has no image
static const char s_shapes[] = CHECK_HEAD "attachment root.body.face region\nrect -2 -2 4 4 color ff0000ff\n"
                                          "end\n" CHECK_STILL;
// A mesh of the image `face` on a square of 8 by 8 pixels, then the same square with its image turned by 90 degrees.
// The third covers its first triangle again
#define CHECK_MESH CHECK_HEAD "attachment root.body.face mesh\nuvs 0 0 1 0 1 1 0 1\n"
static const char s_mesh[] = CHECK_MESH "triangles 0 1 2 0 2 3\nvertices -4 -4 4 -4 4 4 -4 4\nend\n" CHECK_STILL;
static const char s_mesh_turned[] = CHECK_MESH "triangles 0 1 2 0 2 3\nvertices 4 -4 4 4 -4 4 -4 -4\nend\n" CHECK_STILL;
static const char s_mesh_twice[] =
    CHECK_MESH "triangles 0 1 2 0 2 3 0 1 2\nvertices -4 -4 4 -4 4 4 -4 4\nend\n" CHECK_STILL;
// A mesh of two squares of 8 by 8 pixels at one place. The first shows the left column of its image, and the second
// shows the right column over it
static const char s_mesh_fold[] = CHECK_HEAD "attachment root.body.face mesh\n"
                                             "uvs 0 0 0.25 0 0.25 1 0 1 0.75 0 1 0 1 1 0.75 1\n"
                                             "triangles 0 1 2 0 2 3 4 5 6 4 6 7\n"
                                             "vertices -4 -4 4 -4 4 4 -4 4 -4 -4 4 -4 4 4 -4 4\nend\n" CHECK_STILL;

// The art of SVG: a green box, its normals to the right, and its mask at two times its size. Each lies at a place of
// its own on the file
static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                            "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g>"
                            "<g id=\"face_n\"><rect x=\"1\" y=\"1\" width=\"6\" height=\"4\" fill=\"#ff8080\"/></g>"
                            "<g id=\"face_m\"><rect x=\"18\" y=\"20\" width=\"12\" height=\"8\" fill=\"#406020\"/></g>"
                            "</svg>";
// a group of half alpha that is the normal map of one mesh and the image of another
static const char s_art_shared[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
    "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g>"
    "<g id=\"face_n\"><rect x=\"1\" y=\"1\" width=\"6\" height=\"4\" fill=\"#ff8080\" fill-opacity=\"0.5\"/></g></svg>";
static const char s_mesh_shared[] =
    "skeleton pair\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\nslot root.back attachment face_n\n"
    "slot root.body attachment face\nskin default\n"
    "attachment root.back.face_n mesh\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"
    "vertices -8 -8 -4 -8 -4 -4 -8 -4\nend\n"
    "attachment root.body.face mesh\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"
    "vertices -4 -4 4 -4 4 4 -4 4\nend\n" CHECK_STILL;
// the green box alone
static const char s_art_alone[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
    "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g></svg>";

// The rasters of the parts of the check. The image `face` is blue at its left and red at its right
static Color s_colors[4] = {0xff0000ffu, 0xffff0000u, 0xff0000ffu, 0xffff0000u};
static Color s_right[4] = {CHECK_RIGHT, CHECK_RIGHT, CHECK_RIGHT, CHECK_RIGHT};
static Color s_up[4] = {0xff80ff80u, 0xff80ff80u, 0xff80ff80u, 0xff80ff80u};
static Color s_mask[4] = {CHECK_MASK, CHECK_MASK, CHECK_MASK, CHECK_MASK};
static const Raster s_color_raster = {.width = 2u, .height = 2u, .pixels = s_colors};
static const Raster s_right_raster = {.width = 2u, .height = 2u, .pixels = s_right};
static const Raster s_up_raster = {.width = 2u, .height = 2u, .pixels = s_up};
static const Raster s_mask_raster = {.width = 2u, .height = 2u, .pixels = s_mask};
static const Raster *const s_rasters[4] = {&s_color_raster, &s_right_raster, &s_up_raster, &s_mask_raster};

// the parts of the check in the order of their names. The first alone is an art with no companion
static const Reddo2dPngPart s_parts[] = {
    {.name = "face", .index = -1, .file = 0u},   {.name = "face_m", .index = -1, .file = 3u},
    {.name = "face_n", .index = -1, .file = 1u}, {.name = "plain", .index = -1, .file = 0u},
    {.name = "twin", .index = -1, .file = 0u},   {.name = "twin_n", .index = -1, .file = 2u}};
#define CHECK_PARTS 6u

// the length of a terminated text of the check, a few hundred bytes at most
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the text read into the skeleton of the check. The answer is the answer of the read
static unsigned int read_of(const char *text)
{
    Reddo2dSkeletonCounts counts;
    unsigned int line = 0u;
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
                      .skeleton = &s_skeleton, .owner = g_view_owner, .line_out = &line);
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

static void page_kept(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    s_pages += 1u;
    s_page_width = raster->width;
    raster_kept(s_page, raster);
}

static void companion_kept(void *context, unsigned int kind, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    s_companions[kind] += 1u;
    raster_kept(s_companion_page[kind], raster);
}

// The call of a bake of the skeleton of the check, from `art` and from `parts` parts of the check
static Reddo2dBakeCfg call_of(const Reddo2dSvgDocument *art, const Reddo2dPngPart *parts, unsigned int count,
                              Reddo2dBakeCompanionPut put, unsigned int *refused)
{
    s_pages = 0u;
    s_companions[REDDO2D_COMPANION_NORMALS] = 0u;
    s_companions[REDDO2D_COMPANION_MASK] = 0u;
    s_atlas = (Reddo2dAtlas){
        .pages = s_atlas_pages, .pages_room = CHECK_ATLAS_PAGES, .regions = s_regions, .regions_room = CHECK_REGIONS};
    return (Reddo2dBakeCfg){.skeleton_read = &s_skeleton,
                            .art_read = art,
                            .parts_read = parts,
                            .parts_count = count,
                            .rasters = s_rasters,
                            .skin = REDDO2D_NONE,
                            .page_side = 64u,
                            .atlas = &s_atlas,
                            .page_put = page_kept,
                            .companion_put = put,
                            .owner = g_view_owner,
                            .refused_out = refused};
}

// the text `text` baked from each part of the check, with its companions. The answer is that of the read or the bake
static unsigned int baked(const char *text)
{
    unsigned int refused = 0u;
    const unsigned int answer = read_of(text);
    const Reddo2dBakeCfg call = call_of(EMBED_NULL, s_parts, CHECK_PARTS, companion_kept, &refused);
    return (answer == REDDO2D_READ) ? reddo2d_bake.baked(&call) : answer;
}

// the pixel of `page` at x, y of the region `at`
static Color pixel_of(const Color *page, unsigned int at, unsigned int x, unsigned int y)
{
    const Reddo2dAtlasRegion *const region = &s_regions[at];
    return page[((region->y + y) * s_page_width) + region->x + x];
}

// the pixel of the normals at x, y of the first region, and that of the masks
static Color normal_of(unsigned int x, unsigned int y)
{
    return pixel_of(s_companion_page[REDDO2D_COMPANION_NORMALS], 0u, x, y);
}

static Color mask_of(unsigned int x, unsigned int y)
{
    return pixel_of(s_companion_page[REDDO2D_COMPANION_MASK], 0u, x, y);
}

// whether each pixel of the companion `kind` in the first region is `color`
static int companion_is(unsigned int kind, Color color)
{
    int same = (s_regions[0].width > 1u) && (s_regions[0].height > 1u);
    for (unsigned int at = 0u; same && (at < (s_regions[0].width * s_regions[0].height)); at += 1u)
    {
        same = pixel_of(s_companion_page[kind], 0u, at % s_regions[0].width, at / s_regions[0].width) == color;
    }
    return same;
}

// whether `share` is within 2 of `middle`
static int near(unsigned int share, unsigned int middle)
{
    return ((share + 2u) >= middle) && (share <= (middle + 2u));
}

static void normals_checked(void)
{
    cli_check(baked(s_face) == REDDO2D_READ, "an image with a normal map and a mask bakes");
    cli_check((s_pages == 1u) && (s_companions[REDDO2D_COMPANION_NORMALS] == 1u) &&
                  (s_companions[REDDO2D_COMPANION_MASK] == 1u),
              "the bake gives a page of normals and a page of masks for its page");
    cli_check(normal_of(1u, 1u) == CHECK_RIGHT, "a region with no turn keeps the normals of its file");
    cli_check(companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT), "each pixel of the region has its normal");
    cli_check((pixel_of(s_page, 0u, 0u, 1u) == 0xff0000ffu) && (pixel_of(s_page, 0u, 3u, 1u) == 0xffff0000u),
              "the page of the colors has the colors alone");
    cli_check(baked(s_turned) == REDDO2D_READ, "a turned region bakes");
    cli_check((pixel_of(s_page, 0u, 1u, 0u) == 0xff0000ffu) && (pixel_of(s_page, 0u, 1u, 3u) == 0xffff0000u),
              "a rotation of 90 puts the step to the right down the page");
    cli_check(companion_is(REDDO2D_COMPANION_NORMALS, 0xff800180u), "the normal to the right then points down");
    cli_check(baked(s_mirrored) == REDDO2D_READ, "a mirrored region bakes");
    cli_check(companion_is(REDDO2D_COMPANION_NORMALS, 0xff018080u), "a mirror points the normal to the left");
}

// A normal up the image stays up in a mirror across, and it points to the right after a turn of 90 degrees
static void upward_checked(void)
{
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_right[at] = 0xff80ff80u;
    }
    cli_check((baked(s_mirrored) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, 0xff80ff80u),
              "a mirror across keeps a normal up the image");
    cli_check((baked(s_turned) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, 0xffff8080u),
              "a normal up the image points to the right after a turn of 90 degrees");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_right[at] = 0x00007f00u;
    }
    cli_check((baked(s_face) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, 0xff007f00u),
              "a normal with no turn keeps each byte of its file, and its alpha is whole");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_right[at] = CHECK_RIGHT;
    }
}

static void mask_checked(void)
{
    cli_check((baked(s_face) == REDDO2D_READ) && (mask_of(1u, 1u) == CHECK_MASK) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a mask with an alpha below 255 keeps its four channels");
    cli_check((baked(s_turned) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a turn does not change the channels of a mask");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_mask[at] = CHECK_MASK & 0x00ffffffu;
    }
    cli_check((baked(s_face) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_MASK, 0x00806020u),
              "a mask with an alpha of 0 keeps its red, its green and its blue");
    cli_check((baked(s_mesh) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_MASK, 0x00806020u),
              "a mesh keeps them too");
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_mask[at] = CHECK_MASK;
    }
}

// whether each channel of `color` is within 2 of that of `middle`
static int color_near(Color color, Color middle)
{
    return near(RED_OF(color), RED_OF(middle)) && near(GREEN_OF(color), GREEN_OF(middle)) &&
           near(BLUE_OF(color), BLUE_OF(middle)) && near(ALPHA_OF(color), ALPHA_OF(middle));
}

// The colors of the image `face` at the alpha `left` in its left column and at `right` in its right column
static void face_alphas(embed_u32 left, embed_u32 right)
{
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        s_colors[at] = (s_colors[at] & 0x00ffffffu) | ((((at % 2u) == 0u) ? left : right) << 24u);
    }
}

// The companion of a pixel that one image covers is whole. The cases are a soft edge, a `slot` of half alpha, an image
// of half alpha and a clip. Two images take their shares. Half of the way from the flat normal to the right is a red
// of 0xc0
static void covers_checked(void)
{
    cli_check((baked(s_between) == REDDO2D_READ) && (s_regions[0].width == 5u) &&
                  near(ALPHA_OF(pixel_of(s_page, 0u, 0u, 1u)), 0x80u),
              "a region between two pixels bakes with soft edges");
    cli_check((normal_of(0u, 1u) == CHECK_RIGHT) && (normal_of(4u, 1u) == CHECK_RIGHT) &&
                  (normal_of(1u, 1u) == CHECK_RIGHT) && (mask_of(0u, 1u) == CHECK_MASK),
              "a soft edge has the whole normal and the whole mask of its image");
    cli_check((baked(s_faint) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a slot of half alpha keeps the whole normal and the whole mask");
    face_alphas(0x80u, 0x80u);
    cli_check((baked(s_face) == REDDO2D_READ) && near(ALPHA_OF(pixel_of(s_page, 0u, 1u, 1u)), 0x80u) &&
                  companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "an image of half alpha keeps the whole normal and the whole mask");
    face_alphas(0xffu, 0xffu);
    cli_check((baked(s_clipped) == REDDO2D_READ) && (s_regions[0].width == 3u) &&
                  near(ALPHA_OF(pixel_of(s_page, 0u, 2u, 1u)), 0x80u) && (normal_of(1u, 1u) == CHECK_RIGHT) &&
                  (normal_of(2u, 1u) == CHECK_RIGHT) && (mask_of(2u, 1u) == CHECK_MASK),
              "a pixel that a clip cuts in half keeps the whole normal and the whole mask");
    cli_check((baked(s_over_half) == REDDO2D_READ) && color_near(normal_of(1u, 1u), 0xffc080c0u) &&
                  color_near(mask_of(1u, 1u), 0xa0c0b090u),
              "an image of half alpha over another takes half of the normal and of the mask");
    cli_check((baked(s_half_both) == REDDO2D_READ) && color_near(normal_of(1u, 1u), 0xffaa80d5u),
              "two images of half alpha give the upper one two thirds");
    cli_check((baked(s_over_added) == REDDO2D_READ) && color_near(normal_of(1u, 1u), 0xffc080c0u),
              "an image that adds its color takes half, as the color under it stays whole");
    cli_check((baked(s_over) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, CHECK_FLAT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_WHITE),
              "an image with no companion puts the flat normal and white over the image under it");
}

static void frames_checked(void)
{
    cli_check((baked(s_two) == REDDO2D_READ) && (s_atlas.regions_count == 2u), "two images of the same colors bake");
    cli_check((s_regions[0].x != s_regions[1].x) || (s_regions[0].y != s_regions[1].y),
              "two frames with the same colors and other normals take two places");
    const Color *const normals = s_companion_page[REDDO2D_COMPANION_NORMALS];
    cli_check((pixel_of(normals, 0u, 1u, 1u) == CHECK_RIGHT) && (pixel_of(normals, 1u, 1u, 1u) == 0xff80ff80u) &&
                  (pixel_of(s_companion_page[REDDO2D_COMPANION_MASK], 1u, 1u, 1u) == CHECK_WHITE),
              "each frame has the normals and the mask of its own image");
    cli_check((s_page_width == 10u) && (normals[4] == CHECK_FLAT) && (normals[5] == CHECK_FLAT),
              "a pixel between two frames has the flat normal");
    cli_check((baked(s_rolled) == REDDO2D_READ) && (s_atlas.regions_count == 8u), "a bone that turns bakes");
    int turned = 1;
    for (unsigned int at = 0u; turned && (at < 8u); at += 1u)
    {
        const Color normal = pixel_of(normals, at, s_regions[at].width / 2u, s_regions[at].height / 2u);
        // the place of a frame is a small whole number that a float holds
        const float radians = (float)s_regions[at].index * (float)(ARITH_PI / 16.0);
        // each share is inside a byte
        turned = near(RED_OF(normal), (unsigned int)(128.0f + (127.0f * arith_cos_f32(radians)))) &&
                 near(GREEN_OF(normal), (unsigned int)(128.0f - (127.0f * arith_sin_f32(radians)))) &&
                 (BLUE_OF(normal) == 0x80u) && (ALPHA_OF(normal) == 0xffu);
    }
    cli_check(turned, "the normals of each frame turn with the bone of that frame");
}

static void meshes_checked(void)
{
    cli_check((baked(s_mesh) == REDDO2D_READ) && (s_regions[0].width == 8u), "a mesh with companions bakes");
    cli_check(companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) && companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a mesh draws its normals and its mask on its triangles");
    cli_check((baked(s_mesh_turned) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, 0xff800180u) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "the normals turn with each triangle of the mesh");
    cli_check((baked(s_mesh_twice) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a triangle over another one takes the place of its normals and its mask");
    s_right[1] = 0xff80ff80u;
    s_right[3] = 0xff80ff80u;
    s_mask[1] = CHECK_WHITE;
    s_mask[3] = CHECK_WHITE;
    face_alphas(0xffu, 0u);
    cli_check((baked(s_mesh_fold) == REDDO2D_READ) && companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a clear texel of a triangle keeps the normal and the mask of the triangle under it");
    face_alphas(0xffu, 0x80u);
    cli_check((baked(s_mesh_fold) == REDDO2D_READ) && color_near(normal_of(4u, 4u), 0xffbfc080u) &&
                  color_near(mask_of(4u, 4u), 0xa0c0b090u),
              "a texel of half alpha takes half of the normal and of the mask under it");
    face_alphas(0x80u, 0xffu);
    cli_check((baked(s_mesh) == REDDO2D_READ) && color_near(normal_of(0u, 4u), CHECK_RIGHT) &&
                  color_near(mask_of(0u, 4u), CHECK_MASK),
              "a mesh of half alpha keeps the whole normal and the whole mask");
    face_alphas(0xffu, 0xffu);
    s_right[1] = CHECK_RIGHT;
    s_right[3] = CHECK_RIGHT;
    s_mask[1] = CHECK_MASK;
    s_mask[3] = CHECK_MASK;
}

// the art `text` read, and the skeleton `skeleton` baked from it and from `count` parts at `parts`
static unsigned int art_baked(const char *text, const char *skeleton, const Reddo2dPngPart *parts, unsigned int count)
{
    unsigned int refused = 0u;
    Reddo2dSvgFile file;
    if (EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = text, .length = length_of(text), .file = &file,
                   .owner = g_view_owner, .line_out = &refused) != REDDO2D_READ)
    {
        return REDDO2D_UNKNOWN;
    }
    unsigned int answer = read_of(skeleton);
    const Reddo2dBakeCfg call = call_of(&file.document, parts, count, companion_kept, &refused);
    answer = (answer == REDDO2D_READ) ? reddo2d_bake.baked(&call) : answer;
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &file, .owner = g_view_owner);
    return answer;
}

static void art_checked(void)
{
    static const char s_group[] = CHECK_HEAD "attachment root.body.face region\n" CHECK_STILL;
    cli_check((art_baked(s_art, s_group, EMBED_NULL, 0u) == REDDO2D_READ) && (s_regions[0].width == 6u) &&
                  (s_regions[0].height == 4u),
              "a group of the art with companions bakes");
    cli_check(companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) && companion_is(REDDO2D_COMPANION_MASK, 0xff406020u),
              "the box of a companion group goes over the box of its image, with an alpha of 255");
    cli_check((art_baked(s_art, s_mesh, EMBED_NULL, 0u) == REDDO2D_READ) && (s_regions[0].width == 8u) &&
                  companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, 0xff406020u),
              "a mesh takes the companion groups of its group");
    cli_check((art_baked(s_art_shared, s_mesh_shared, EMBED_NULL, 0u) == REDDO2D_READ) && (s_regions[0].width == 12u) &&
                  near(ALPHA_OF(pixel_of(s_page, 0u, 1u, 1u)), 0x80u) && (normal_of(1u, 1u) != CHECK_RIGHT) &&
                  near(RED_OF(normal_of(8u, 8u)), 0xfeu) && near(GREEN_OF(normal_of(8u, 8u)), 0x80u) &&
                  (ALPHA_OF(normal_of(8u, 8u)) == 0xffu) && (normal_of(1u, 8u) == CHECK_FLAT),
              "a group is the image of one mesh and the normal map of another");
    cli_check((art_baked(s_art_alone, s_group, s_parts, CHECK_PARTS) == REDDO2D_READ) &&
                  companion_is(REDDO2D_COMPANION_NORMALS, CHECK_RIGHT) &&
                  companion_is(REDDO2D_COMPANION_MASK, CHECK_MASK),
              "a group of the art takes the companions of a folder of parts");
}

// A bake with no call for its companions gives the page of the colors alone, and so does a bake whose art has none. The
// two take the same bytes
static void none_checked(void)
{
    static Color s_first[CHECK_PAGE_PIXELS];
    unsigned int refused = 0u;
    cli_check(baked(s_face) == REDDO2D_READ, "the image with companions bakes again");
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_first, .src = s_page, .bytes = EMBED_SIZEOF(s_first));
    const Reddo2dAtlasRegion region = s_regions[0];
    const Reddo2dBakeCfg given = call_of(EMBED_NULL, s_parts, CHECK_PARTS, companion_kept, &refused);
    const Reddo2dBakeCfg alone = call_of(EMBED_NULL, s_parts, 1u, companion_kept, &refused);
    const Reddo2dBakeCfg none = call_of(EMBED_NULL, s_parts, CHECK_PARTS, EMBED_NULL, &refused);
    cli_check((reddo2d_bake.bytes(&none) == reddo2d_bake.bytes(&alone)) &&
                  (reddo2d_bake.bytes(&given) > reddo2d_bake.bytes(&none)),
              "an art with no companion takes the bytes of a bake that asks for none");
    cli_check(
        (reddo2d_bake.baked(&none) == REDDO2D_READ) && (s_companions[REDDO2D_COMPANION_NORMALS] == 0u) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_first, .other = s_page, .bytes = EMBED_SIZEOF(s_first)) == 0) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &region, .other = &s_regions[0], .bytes = EMBED_SIZEOF(region)) ==
             0),
        "a bake that asks for no companion gives the same page and the same region");
    const Reddo2dBakeCfg again = call_of(EMBED_NULL, s_parts, 1u, companion_kept, &refused);
    cli_check((reddo2d_bake.baked(&again) == REDDO2D_READ) && (s_companions[REDDO2D_COMPANION_NORMALS] == 0u) &&
                  (s_companions[REDDO2D_COMPANION_MASK] == 0u),
              "an art with no companion gives no page of one");
    const Reddo2dPngPart normals[2] = {s_parts[0], s_parts[2]};
    const Reddo2dBakeCfg one = call_of(EMBED_NULL, normals, 2u, companion_kept, &refused);
    cli_check((reddo2d_bake.baked(&one) == REDDO2D_READ) && (s_companions[REDDO2D_COMPANION_NORMALS] == 1u) &&
                  (s_companions[REDDO2D_COMPANION_MASK] == 0u) && (normal_of(1u, 1u) == CHECK_RIGHT),
              "an art with a normal map and no mask gives the page of the normals alone");
    cli_check((baked(s_shapes) == REDDO2D_READ) && (s_companions[REDDO2D_COMPANION_NORMALS] == 0u),
              "a region of inline shapes has no image, and it takes no companion");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    normals_checked();
    upward_checked();
    mask_checked();
    covers_checked();
    frames_checked();
    meshes_checked();
    art_checked();
    none_checked();
    return cli_on_check();
}
