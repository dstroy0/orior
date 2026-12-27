// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// bake_mesh_test.c: the check of the bake of a mesh. A mesh of a PNG part draws the part on its triangles, through its
// UVs. A deform key moves a vertex, and the frame grows with it. A mesh of a group of the SVG art draws the covered box
// of the group. A linked mesh draws its own image on the triangles of its parent. A mesh whose image no art has refuses
// the bake at its line
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/bake.h"
#include "../../../../../../includes/reddo/reddo2d/svg_file.h"
#include "../../../ui/cli/cli_check.h"

// the cell of the tables of the check at the alignment of a double, and the room of the regions and of a page
#define CHECK_CELL_DOUBLES (1u << 16u)
#define CHECK_REGIONS 8u
// the pages of the atlas of the check at most
#define CHECK_ATLAS_PAGES 4u
#define CHECK_PAGE_PIXELS (64u * 64u)
static double s_cell[CHECK_CELL_DOUBLES];
static Reddo2dSkeleton s_skeleton;
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_atlas_pages[CHECK_ATLAS_PAGES];
static Reddo2dAtlas s_atlas;
static Color s_page[CHECK_PAGE_PIXELS];
static unsigned int s_page_width;

// the head of a skeleton of one mesh of 8 by 8 at the middle of a frame of 16 by 16
#define CHECK_HEAD                                                                                                     \
    "skeleton quad\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\nslot root.body attachment quad\nskin default\n"
// the body of the mesh, its square in two triangles
#define CHECK_BODY "uvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\nvertices -4 -4 4 -4 4 4 -4 4\nend\n"

// a mesh of the part `face`
static const char s_part[] = CHECK_HEAD "attachment root.body.quad mesh path face\n" CHECK_BODY "end\n"
                                        "animation still\ntime 0\nend\n";
// the same mesh, with a key that moves the vertex at its top right 4 across
static const char s_deformed[] = CHECK_HEAD "attachment root.body.quad mesh path face\n" CHECK_BODY "end\n"
                                            "animation bent\ntime 0\nroot.body.deform(quad offset 2)\nvertices 4 0\n"
                                            "end\n";
// a linked mesh of the part `red` on the triangles of the mesh `square`
static const char s_linked[] = "skeleton quad\nx -8\ny -8\nsize 16 16\nfps 1\nbone root\n"
                               "slot root.body attachment quad\nskin default\n"
                               "attachment root.body.square mesh path face\n" CHECK_BODY
                               "attachment root.body.quad linkedmesh parent square path red\n"
                               "end\n"
                               "animation still\ntime 0\nend\n";
// a mesh whose image no art has
static const char s_lost[] = CHECK_HEAD "attachment root.body.quad mesh path gone\n" CHECK_BODY "end\n"
                                        "animation still\ntime 0\nend\n";

// the art of SVG: a green box of 6 by 4 in the group `face`, away from the top left of the file
static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"32\" height=\"32\">"
                            "<g id=\"face\"><rect x=\"10\" y=\"12\" width=\"6\" height=\"4\" fill=\"#00ff00\"/></g>"
                            "</svg>";

// the parts of the check, in the order of their names: a blue part and a red part
static Color s_blue[4] = {0xff0000ffu, 0xff0000ffu, 0xff0000ffu, 0xff0000ffu};
static Color s_red[4] = {0xffff0000u, 0xffff0000u, 0xffff0000u, 0xffff0000u};
static const Raster s_blue_raster = {.width = 2u, .height = 2u, .pixels = s_blue};
static const Raster s_red_raster = {.width = 2u, .height = 2u, .pixels = s_red};
static const Raster *const s_rasters[2] = {&s_blue_raster, &s_red_raster};
static const Reddo2dPngPart s_parts[2] = {{.name = "face", .index = -1, .file = 0u},
                                          {.name = "red", .index = -1, .file = 1u}};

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

// the page that the bake gives, kept where it fits the check
static void page_kept(void *context, unsigned int page, const Raster *raster)
{
    (void)context;
    (void)page;
    s_page_width = raster->width;
    const unsigned long long pixels = (unsigned long long)raster->width * raster->height;
    if (pixels <= CHECK_PAGE_PIXELS)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_page, .src = raster->pixels,
                   .bytes = (embed_word)pixels * EMBED_SIZEOF(Color));
    }
}

// The bake of the text `text` from the parts of the check, or from the art `art` where it is not EMBED_NULL. The line
// of a refusal goes into `refused`. The answer is the answer of the read, or of the bake
static unsigned int baked(const char *text, const Reddo2dSvgDocument *art, unsigned int *refused)
{
    const unsigned int answer = read_of(text);
    if (answer != REDDO2D_READ)
    {
        return answer;
    }
    s_atlas = (Reddo2dAtlas){
        .pages = s_atlas_pages, .pages_room = CHECK_ATLAS_PAGES, .regions = s_regions, .regions_room = CHECK_REGIONS};
    return EMBED_CALL(reddo2d_bake.baked, Reddo2dBakeCfg, .skeleton_read = &s_skeleton, .art_read = art,
                      .parts_read = (art == EMBED_NULL) ? s_parts : EMBED_NULL,
                      .parts_count = (art == EMBED_NULL) ? 2u : 0u, .rasters = s_rasters, .skin = REDDO2D_NONE,
                      .page_side = 64u, .atlas = &s_atlas, .page_put = page_kept, .owner = g_view_owner,
                      .refused_out = refused);
}

// whether each pixel of the first region is `color`
static int region_is(Color color)
{
    const Reddo2dAtlasRegion *const region = &s_regions[0];
    int same = (region->width > 0u) && (region->height > 0u);
    for (unsigned int y = 0u; same && (y < region->height); y += 1u)
    {
        for (unsigned int x = 0u; same && (x < region->width); x += 1u)
        {
            same = s_page[((region->y + y) * s_page_width) + region->x + x] == color;
        }
    }
    return same;
}

static void parts_checked(void)
{
    unsigned int refused = 0u;
    cli_check(baked(s_part, EMBED_NULL, &refused) == REDDO2D_READ, "a mesh of a PNG part bakes");
    cli_check((s_regions[0].width == 8u) && (s_regions[0].height == 8u) && (s_regions[0].offset_x == 4) &&
                  (s_regions[0].offset_y == 4),
              "the triangles of a mesh cover its square in the frame");
    cli_check(region_is(0xff0000ffu), "the mesh draws the blue of its part on each pixel");
    cli_check(baked(s_deformed, EMBED_NULL, &refused) == REDDO2D_READ, "a deformed mesh bakes");
    cli_check((s_regions[0].width == 12u) && (s_regions[0].height == 8u),
              "a deform key moves its vertex, and the frame grows with it");
    cli_check(baked(s_linked, EMBED_NULL, &refused) == REDDO2D_READ, "a linked mesh bakes");
    cli_check((s_regions[0].width == 8u) && region_is(0xffff0000u),
              "a linked mesh draws its own part on the triangles of its parent");
    cli_check((baked(s_lost, EMBED_NULL, &refused) == REDDO2D_NAME_UNKNOWN) && (refused == 9u),
              "a mesh whose image no art has refuses the bake at its line");
}

static void art_checked(void)
{
    unsigned int refused = 0u;
    Reddo2dSvgFile file;
    cli_check(EMBED_CALL(reddo2d_svg_file.read, Reddo2dSvgFileCfg, .text = s_art, .length = length_of(s_art),
                         .file = &file, .owner = g_view_owner, .line_out = &refused) == REDDO2D_READ,
              "the file of the art reads");
    const unsigned int answer = baked(s_part, &file.document, &refused);
    EMBED_CALL(reddo2d_svg_file.ended, Reddo2dSvgFileCfg, .file = &file, .owner = g_view_owner);
    cli_check(answer == REDDO2D_READ, "a mesh of a group of the art bakes");
    cli_check((s_regions[0].width == 8u) && region_is(0xff00ff00u),
              "the mesh draws the covered box of the group over its triangles");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    parts_checked();
    art_checked();
    return cli_on_check();
}
