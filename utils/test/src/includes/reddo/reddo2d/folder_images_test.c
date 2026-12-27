// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// folder_images_test.c: the check of the pack of a folder of images, and of the unpack of its atlas. The check writes a
// tree of PNG files with some `pack.json` files. Each folder has pages of its own, and a folder takes the settings of
// the folder above it. The settings that change the names and the groups each have a case, and so do a ninepatch and
// the refusals
#include "../../../../../../includes/platform/platform.h"

#include "../../../../../../includes/reddo/reddo2d/atlas.h"
#include "../../../../../../includes/reddo/reddo2d/atlas_unpack.h"
#include "../../../../../../includes/reddo/reddo2d/export.h"

#include "../../../../../../includes/reddo/reddo2d/image_file.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_FILE 65536u
#define CHECK_REGIONS 16u
#define CHECK_SIDE 32u

static char s_root[PATH_MAX_LEN];
static char s_file[CHECK_FILE];
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlasPage s_pages[CHECK_REGIONS];
static Reddo2dAtlas s_atlas;
static Reddo2dSheet s_sheet;
static Reddo2dPackSettings s_packer;
static char s_refused[REDDO2D_ART_PATH];
static unsigned int s_line;
static unsigned int s_step;

// the path `relative` in the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

static void folder_made(const char *relative)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_folders_made(path, 0755u);
}

static void text_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = CHECK_FILE));
}

// the raster `raster` written as the PNG `relative`
static void raster_written(const char *relative, const Raster *raster)
{
    static unsigned char s_bytes[CHECK_FILE];
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    path_of(relative, path);
    const unsigned int answer = EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = raster->width,
                                           .height = raster->height, .raster = raster, .out = s_bytes,
                                           .room = EMBED_SIZEOF(s_bytes), .size_out = &size, .owner = g_view_owner);
    (void)((answer == REDDO2D_READ) && platform_file_written(path, s_bytes, size));
}

// a PNG `relative` of `width` by `height` pixels of the color `color`
static void image_written(const char *relative, unsigned int width, unsigned int height, Color color)
{
    static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
    for (unsigned int at = 0u; at < (width * height); at += 1u)
    {
        s_pixels[at] = color;
    }
    const Raster raster = {.width = width, .height = height, .pixels = s_pixels};
    raster_written(relative, &raster);
}

// the folder `images` of the check packed into the folder `out` as the atlas `ui`, with the skeleton `project`,
// EMBED_NULL for none
static unsigned int packed(const char *images, const char *out, const char *project)
{
    char folder[PATH_MAX_LEN];
    char into[PATH_MAX_LEN];
    char skeleton[PATH_MAX_LEN];
    path_of(images, folder);
    path_of(out, into);
    path_of((project != EMBED_NULL) ? project : "", skeleton);
    folder_made(out);
    const char *const projects[] = {skeleton};
    return EMBED_CALL(reddo2d_export.folder, Reddo2dExportCfg, .folder = folder, .out = into, .project = "ui",
                      .packer_read = &s_packer, .projects_read = projects,
                      .projects = (project != EMBED_NULL) ? 1u : 0u, .refused_out = s_refused, .sheet = &s_sheet,
                      .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
}

// the atlas `relative` read into the tables of the check: the count of its regions
static unsigned int atlas_read(const char *relative)
{
    char path[PATH_MAX_LEN];
    unsigned long long size = 0ULL;
    unsigned int line = 0u;
    path_of(relative, path);
    s_atlas = (Reddo2dAtlas){
        .pages = s_pages, .pages_room = CHECK_REGIONS, .regions = s_regions, .regions_room = CHECK_REGIONS};
    // the atlas of the check is a few hundred bytes
    return (platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &size) &&
            (EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = s_file, .length = (unsigned int)size,
                        .atlas = &s_atlas, .line_out = &line, .owner = g_view_owner) == REDDO2D_READ))
               ? s_atlas.regions_count
               : 0u;
}

// the region `name` at `index` of the atlas of the check, an empty one where it has none
static Reddo2dAtlasRegion region_of(const char *name, embed_i32 index)
{
    const unsigned int at =
        EMBED_CALL(reddo2d_atlas.found, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .name = name, .index = index);
    return (at != REDDO2D_NONE) ? s_regions[at] : (Reddo2dAtlasRegion){.page = REDDO2D_NONE};
}

static void packer_begun(void)
{
    Reddo2dExportSettings settings;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &settings);
    s_packer = settings.packer;
}

static void folders_checked(void)
{
    folder_made("tree/menu/deep");
    folder_made("tree/lost");
    image_written("tree/hero.png", 8u, 6u, 0xffff0000u);
    image_written("tree/walk_2.png", 4u, 4u, 0xff00ff00u);
    image_written("tree/menu/button.png", 6u, 4u, 0xff0000ffu);
    image_written("tree/menu/deep/icon.png", 5u, 5u, 0xffffff00u);
    image_written("tree/lost/old.png", 5u, 5u, 0xffffffffu);
    text_written("tree/lost/pack.json", "{\nignore: true\n}\n");
    packer_begun();
    cli_check((packed("tree", "plain", EMBED_NULL) == REDDO2D_READ) && (atlas_read("plain/ui.atlas") == 4u) &&
                  (s_atlas.pages_count == 3u) &&
                  EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_file, .cap = 256u,
                             .other = "ui.png\nsize:16,16\nfilter:Linear,Linear\npma:true\nhero\n"),
              "each folder has pages of its own, and ignore leaves out the images of a folder");
    const Reddo2dAtlasRegion hero = region_of("hero", REDDO2D_ATLAS_NO_INDEX);
    const Reddo2dAtlasRegion button = region_of("menu/button", REDDO2D_ATLAS_NO_INDEX);
    cli_check((hero.original_width == 8u) && (button.original_width == 6u) && (hero.page != button.page) &&
                  (region_of("menu/deep/icon", REDDO2D_ATLAS_NO_INDEX).page < 3u) &&
                  (region_of("walk_2", REDDO2D_ATLAS_NO_INDEX).page == hero.page),
              "the name of an image is its path in the folder");
    s_packer.combine_folders = 1u;
    s_packer.flatten_paths = 1u;
    s_packer.use_indexes = 1u;
    cli_check((packed("tree", "one", EMBED_NULL) == REDDO2D_READ) && (atlas_read("one/ui.atlas") == 4u) &&
                  (s_atlas.pages_count == 1u) && (region_of("button", REDDO2D_ATLAS_NO_INDEX).page == 0u) &&
                  (region_of("walk", 2).page == 0u),
              "Combine subdirectories, Flatten paths and Indexes give one page, plain names and an index");
    text_written("tree/menu/pack.json", "{ filterMin: Nearest, filterMag: Nearest }");
    cli_check(
        (packed("tree", "own", EMBED_NULL) == REDDO2D_READ) && (atlas_read("own/ui.atlas") == 4u) &&
            (s_atlas.pages_count == 2u) &&
            (s_pages[region_of("button", REDDO2D_ATLAS_NO_INDEX).page].filter_min == REDDO2D_ATLAS_NEAREST) &&
            (region_of("icon", REDDO2D_ATLAS_NO_INDEX).page == region_of("button", REDDO2D_ATLAS_NO_INDEX).page) &&
            (s_pages[region_of("hero", REDDO2D_ATLAS_NO_INDEX).page].filter_min == REDDO2D_ATLAS_LINEAR),
        "a folder with a pack.json is a group, and the folder below it takes its settings");
}

static void scales_checked(void)
{
    folder_made("scaled/half");
    image_written("scaled/a.png", 8u, 8u, 0xffff0000u);
    image_written("scaled/half/b.png", 8u, 8u, 0xff00ff00u);
    text_written("scaled/half/pack.json", "{scale:[1,0.5],scaleSuffix:[\"\",-half]}");
    packer_begun();
    s_packer.scales_count = 2u;
    s_packer.scales[1] = 0.5;
    s_packer.suffixes_count = 2u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_packer.suffixes[1], .src = "-half", .bytes = EMBED_SIZEOF("-half"));
    cli_check((packed("scaled", "scales", EMBED_NULL) == REDDO2D_READ) && (atlas_read("scales/ui-half.atlas") == 2u) &&
                  (region_of("a", REDDO2D_ATLAS_NO_INDEX).original_width == 4u) &&
                  (region_of("half/b", REDDO2D_ATLAS_NO_INDEX).original_width == 4u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pages[1].name, .other = "ui-half2.png", .cap = 32u) &&
                  (atlas_read("scales/1/ui.atlas") == 2u),
              "the pages of all folders at one scale go into one atlas");
}

// Auto scale puts two images of 32 by 32 on one page of 48 by 48, and also an image that is larger than the page
static void reduced_checked(void)
{
    folder_made("reduced");
    folder_made("wide");
    image_written("reduced/a.png", 32u, 32u, 0xffff0000u);
    image_written("reduced/b.png", 32u, 32u, 0xff00ff00u);
    image_written("wide/c.png", 60u, 8u, 0xff0000ffu);
    packer_begun();
    s_packer.most[0] = 48.0;
    s_packer.most[1] = 48.0;
    const unsigned int plain = packed("reduced", "two", EMBED_NULL);
    (void)atlas_read("two/ui.atlas");
    const unsigned int pages = s_atlas.pages_count;
    const unsigned int large = packed("wide", "large", EMBED_NULL);
    s_packer.auto_scale = 1u;
    const unsigned int reduced = packed("reduced", "less", EMBED_NULL);
    const unsigned int regions = atlas_read("less/ui.atlas");
    const unsigned int side = region_of("a", REDDO2D_ATLAS_NO_INDEX).original_width;
    cli_check((plain == REDDO2D_READ) && (pages == 2u) && (reduced == REDDO2D_READ) && (regions == 2u) &&
                  (s_atlas.pages_count == 1u) && (side >= 20u) && (side < 24u) && (s_pages[0].scale > 0.6f) &&
                  (s_pages[0].scale < 0.75f),
              "Auto scale reduces the scale until the images fit on one page");
    // the scale is a whole count of hundredths, and its text has two digits after the point at most
    cli_check(
        EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_file, .cap = 128u, .other = "\nscale:0.6", .other_len = 10u) &&
            !EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_file, .cap = 128u, .other = "99", .other_len = 2u),
        "the atlas gives the scale with the fewest digits");
    cli_check((large == REDDO2D_TOO_LARGE) && (packed("wide", "less", EMBED_NULL) == REDDO2D_READ) &&
                  (atlas_read("less/ui.atlas") == 1u) && (s_pages[0].width <= 48u),
              "Auto scale reduces an image that is larger than a page");
    s_packer.most[0] = 4096.0;
    s_packer.most[1] = 4096.0;
    cli_check((packed("reduced", "less", EMBED_NULL) == REDDO2D_READ) && (atlas_read("less/ui.atlas") == 2u) &&
                  (region_of("a", REDDO2D_ATLAS_NO_INDEX).original_width == 32u) && (s_pages[0].scale == 0.0f),
              "with room on one page, Auto scale keeps the scale");
}

static void patches_checked(void)
{
    // 8 by 7 pixels with the edge. The split is from 2 to 4 across and from 1 to 2 down, and the pad is at the foot
    static Color s_patch[56];
    for (unsigned int line = 1u; line < 6u; line += 1u)
    {
        for (unsigned int at = 1u; at < 7u; at += 1u)
        {
            s_patch[(line * 8u) + at] = 0xff336699u;
        }
    }
    s_patch[3] = 0xff000000u;
    s_patch[4] = 0xff000000u;
    s_patch[2u * 8u] = 0xff000000u;
    s_patch[(6u * 8u) + 2u] = 0xff000000u;
    folder_made("patch");
    const Raster raster = {.width = 8u, .height = 7u, .pixels = s_patch};
    raster_written("patch/panel.9.png", &raster);
    packer_begun();
    const unsigned int answer = packed("patch", "patched", EMBED_NULL);
    const unsigned int count = atlas_read("patched/ui.atlas");
    const Reddo2dAtlasRegion panel = region_of("panel", REDDO2D_ATLAS_NO_INDEX);
    cli_check((answer == REDDO2D_READ) && (count == 1u) && (panel.width == 6u) && (panel.height == 5u) &&
                  (panel.rotate == 0.0f),
              "a ninepatch goes in with no edge");
    cli_check((panel.has_split == 1u) && (panel.split[0] == 2) && (panel.split[1] == 2) && (panel.split[2] == 1) &&
                  (panel.split[3] == 3) && (panel.has_pad == 1u) && (panel.pad[0] == 1) && (panel.pad[1] == 4) &&
                  (panel.pad[2] == -1) && (panel.pad[3] == -1),
              "the lines of a ninepatch are its split and its pad");
    s_patch[6] = 0xff000000u;
    folder_made("wrongpatch");
    raster_written("wrongpatch/panel.9.png", &raster);
    cli_check((packed("wrongpatch", "refused", EMBED_NULL) == REDDO2D_UNREAD) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_refused, .cap = REDDO2D_ART_PATH,
                             .other = "wrongpatch/panel.9.png", .other_len = 22u),
              "a second line at one side refuses with the path of the file");
}

// a skeleton whose mesh shows the left half of `body`, which is clear
static const char s_meshed[] = "skeleton meshed\nsize 40 40\nfps 10\nimages images\nbone root\n"
                               "slot root.torso attachment body\nskin default\n"
                               "attachment root.torso.body mesh path body width 8 height 8\n"
                               "uvs 0 0 0.5 0 0.5 1 0 1\ntriangles 0 1 2 0 2 3\nvertices 0 0 4 0 4 8 0 8\nend\nend\n";

// the same mesh, which shows the image with the index 7
static const char s_indexed[] = "skeleton indexed\nsize 40 40\nfps 10\nimages images\nbone root\n"
                                "slot root.torso attachment body\nskin default\n"
                                "attachment root.torso.body mesh path body_7 width 8 height 8\n"
                                "uvs 0 0 0.5 0 0.5 1 0 1\ntriangles 0 1 2 0 2 3\nvertices 0 0 4 0 4 8 0 8\nend\nend\n";

static void meshes_checked(void)
{
    static Color s_pixels[64];
    for (unsigned int line = 0u; line < 8u; line += 1u)
    {
        s_pixels[(line * 8u) + 3u] = 0xffff0000u;
    }
    folder_made("project/images");
    const Raster raster = {.width = 8u, .height = 8u, .pixels = s_pixels};
    raster_written("project/images/body.png", &raster);
    text_written("project/meshed.skeleton", s_meshed);
    packer_begun();
    cli_check((packed("project/images", "bare", EMBED_NULL) == REDDO2D_READ) && (atlas_read("bare/ui.atlas") == 1u) &&
                  (region_of("body", REDDO2D_ATLAS_NO_INDEX).width == 1u),
              "with no skeleton, the whitespace goes");
    cli_check((packed("project/images", "kept", "project/meshed.skeleton") == REDDO2D_READ) &&
                  (atlas_read("kept/ui.atlas") == 1u) && (region_of("body", REDDO2D_ATLAS_NO_INDEX).width == 4u),
              "with a skeleton, an image keeps the box of its mesh");
    raster_written("project/images/body_7.png", &raster);
    text_written("project/indexed.skeleton", s_indexed);
    s_packer.use_indexes = 1u;
    cli_check((packed("project/images", "indexed", "project/indexed.skeleton") == REDDO2D_READ) &&
                  (atlas_read("indexed/ui.atlas") == 2u) && (region_of("body", 7).width == 4u) &&
                  (region_of("body", REDDO2D_ATLAS_NO_INDEX).width == 1u),
              "with Indexes, an image with the index of a mesh keeps its box");
}

// Two images of 32 by 32 whose meshes are the two halves of a box, and one that a region shows too
static const char s_halved[] = "skeleton halved\nsize 80 80\nfps 10\nimages images\nbone root\n"
                               "slot root.a attachment low\nslot root.b attachment high\n"
                               "slot root.c attachment both\nslot root.d attachment both\nskin default\n"
                               "attachment root.a.low mesh path low width 32 height 32\n"
                               "uvs 0 0 1 1 0 1\ntriangles 0 1 2\nvertices 0 0 32 32 0 32\nend\n"
                               "attachment root.b.high mesh path high width 32 height 32\n"
                               "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 32 0 32 32\nend\n"
                               "attachment root.c.both mesh path both width 32 height 32\n"
                               "uvs 0 0 1 0 1 1\ntriangles 0 1 2\nvertices 0 0 32 0 32 32\nend\n"
                               "attachment root.d.both region path both width 32 height 32\nend\n";

static void polygons_checked(void)
{
    folder_made("halved/images");
    image_written("halved/images/low.png", 32u, 32u, 0xffff0000u);
    image_written("halved/images/high.png", 32u, 32u, 0xff00ff00u);
    image_written("halved/images/both.png", 32u, 32u, 0xff0000ffu);
    text_written("halved/halved.skeleton", s_halved);
    packer_begun();
    const unsigned int boxes = packed("halved/images", "halves", "halved/halved.skeleton");
    (void)atlas_read("halves/ui.atlas");
    const unsigned int whole = s_pages[0].width * s_pages[0].height;
    s_packer.packing = REDDO2D_PACKING_POLYGONS;
    const unsigned int polygons = packed("halved/images", "polygons", "halved/halved.skeleton");
    const unsigned int regions = atlas_read("polygons/ui.atlas");
    const Reddo2dAtlasRegion low = region_of("low", REDDO2D_ATLAS_NO_INDEX);
    const Reddo2dAtlasRegion high = region_of("high", REDDO2D_ATLAS_NO_INDEX);
    const Reddo2dAtlasRegion both = region_of("both", REDDO2D_ATLAS_NO_INDEX);
    const int joined = (low.x < (high.x + high.width)) && (high.x < (low.x + low.width)) &&
                       (low.y < (high.y + high.height)) && (high.y < (low.y + low.height));
    const int apart = (both.x >= (low.x + low.width)) || (low.x >= (both.x + both.width)) ||
                      (both.y >= (low.y + low.height)) || (low.y >= (both.y + both.height));
    cli_check((boxes == REDDO2D_READ) && (polygons == REDDO2D_READ) && (regions == 3u) && joined && apart &&
                  ((s_pages[0].width * s_pages[0].height) < whole),
              "with Polygons, two meshes share a box, and an image that a region shows has its own");
}

// A folder of the art with an image that no attachment shows, one in a folder with its own pack.json, and inline shapes
static const char s_exported[] = "skeleton puppet\nsize 40 40\nfps 10\nimages art\nbone root\n"
                                 "slot root.a attachment left\nslot root.b attachment dot\nskin default\n"
                                 "attachment root.a.left region path arm.left\nattachment root.b.dot region\n"
                                 "rect 0 0 4 4 color 00ff00ff\nend\nend\n";

static void source_checked(void)
{
    char folder[PATH_MAX_LEN];
    char into[PATH_MAX_LEN];
    folder_made("puppet/art/other");
    folder_made("puppet/out");
    image_written("puppet/art/arm.left.png", 8u, 6u, 0xffff0000u);
    image_written("puppet/art/spare.png", 4u, 4u, 0xff00ff00u);
    image_written("puppet/art/other/back.png", 5u, 5u, 0xff0000ffu);
    text_written("puppet/art/other/pack.json", "{ filterMin: Nearest }");
    path_of("puppet", folder);
    path_of("puppet/out", into);
    Reddo2dExportSettings settings;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &settings);
    settings.pack = 1u;
    settings.pack_source = REDDO2D_PACK_FOLDERS;
    const Reddo2dExportCfg call = {.text = s_exported,
                                   .length = EMBED_SIZEOF(s_exported) - 1u,
                                   .folder = folder,
                                   .out = into,
                                   .settings_read = &settings,
                                   .project = "stage",
                                   .skin = REDDO2D_NONE,
                                   .sheet = &s_sheet,
                                   .owner = g_view_owner,
                                   .line_out = &s_line,
                                   .step_out = &s_step};
    cli_check((reddo2d_export.ran(&call) == REDDO2D_READ) && (atlas_read("puppet/out/stage.atlas") == 4u) &&
                  (region_of("arm/left", REDDO2D_ATLAS_NO_INDEX).original_width == 8u) &&
                  (region_of("spare", REDDO2D_ATLAS_NO_INDEX).original_width == 4u) &&
                  (region_of("default/root/b/dot", REDDO2D_ATLAS_NO_INDEX).original_width == 4u) &&
                  (s_pages[region_of("other/back", REDDO2D_ATLAS_NO_INDEX).page].filter_min == REDDO2D_ATLAS_NEAREST),
              "Image folders packs each file of the art, by its pack.json, with the inline shapes");
    settings.pack_source = REDDO2D_PACK_ATTACHMENTS;
    settings.pack_target = REDDO2D_PACK_SKELETONS;
    cli_check((reddo2d_export.ran(&call) == REDDO2D_READ) && (atlas_read("puppet/out/puppet.atlas") == 2u),
              "Attachments packs the images on show alone, and an atlas for each skeleton has its name");
}

// the atlas `relative` of the check unpacked into the folder `out` of the check, with the skeleton `project`,
// EMBED_NULL for none
static unsigned int unpacked(const char *relative, const char *out, const char *project, unsigned int *count)
{
    char path[PATH_MAX_LEN];
    char into[PATH_MAX_LEN];
    char skeleton[PATH_MAX_LEN];
    path_of((project != EMBED_NULL) ? project : "", skeleton);
    const char *const projects[] = {skeleton};
    path_of(relative, path);
    path_of(out, into);
    return EMBED_CALL(reddo2d_atlas_unpack.unpacked, Reddo2dAtlasUnpackCfg, .path = path, .out = into,
                      .projects_read = projects, .projects = (project != EMBED_NULL) ? 1u : 0u, .sheet = &s_sheet,
                      .count_out = count, .refused_out = s_refused, .line_out = &s_line, .owner = g_view_owner);
}

// 1 where no channel of the `count` pixels at `one` and `other` differs by more than 1. A color that goes through its
// alpha and back is that near to itself
static int pixels_near(const Color *one, const Color *other, unsigned int count)
{
    int near = 1;
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int shift = 0u; shift < 32u; shift += 8u)
        {
            // a channel is a byte, and the difference of two fits an int
            const int apart = (int)((one[at] >> shift) & 0xffu) - (int)((other[at] >> shift) & 0xffu);
            near = near && (apart >= -1) && (apart <= 1);
        }
    }
    return near;
}

// 1 where the image files `one` and `other` of the check have the same size and the same pixels, within a rounding
static int images_same(const char *one, const char *other)
{
    static Color s_pixels[2][CHECK_SIDE * CHECK_SIDE];
    const char *const names[2] = {one, other};
    Raster rasters[2] = {{.pixels = s_pixels[0]}, {.pixels = s_pixels[1]}};
    int read = 1;
    for (unsigned int at = 0u; read && (at < 2u); at += 1u)
    {
        char path[PATH_MAX_LEN];
        path_of(names[at], path);
        read = (EMBED_CALL(reddo2d_image_file.sized, Reddo2dImageFileCfg, .path = path, .width_out = &rasters[at].width,
                           .height_out = &rasters[at].height, .owner = g_view_owner) == REDDO2D_READ) &&
               ((rasters[at].width * rasters[at].height) <= (CHECK_SIDE * CHECK_SIDE)) &&
               (EMBED_CALL(reddo2d_image_file.read, Reddo2dImageFileCfg, .path = path, .raster = &rasters[at],
                           .owner = g_view_owner) == REDDO2D_READ);
    }
    return read && (rasters[0].width == rasters[1].width) && (rasters[0].height == rasters[1].height) &&
           pixels_near(s_pixels[0], s_pixels[1], rasters[0].width * rasters[0].height);
}

// the count of the pixels of the image file `relative` with the color `color`, and the pixel `x`, `y` into `one`
static unsigned int pixels_counted(const char *relative, Color color, unsigned int x, unsigned int y, Color *one)
{
    static Color s_pixels[CHECK_SIDE * CHECK_SIDE];
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    Raster raster = {.width = CHECK_SIDE, .height = CHECK_SIDE, .pixels = s_pixels};
    const unsigned int answer = EMBED_CALL(reddo2d_image_file.read, Reddo2dImageFileCfg, .path = path,
                                           .raster = &raster, .owner = g_view_owner);
    unsigned int count = 0u;
    for (unsigned int at = 0u; (answer == REDDO2D_READ) && (at < (CHECK_SIDE * CHECK_SIDE)); at += 1u)
    {
        count += (s_pixels[at] == color) ? 1u : 0u;
    }
    *one = s_pixels[(y * CHECK_SIDE) + x];
    return count;
}

static void cleared_checked(void)
{
    const Color red = 0xffff0000u;
    const Color green = 0xff00ff00u;
    unsigned int count = 0u;
    Color corner = 0u;
    Color inside = 0u;
    cli_check((unpacked("polygons/ui.atlas", "joined", EMBED_NULL, &count) == REDDO2D_READ) && (count == 3u) &&
                  (pixels_counted("joined/low.png", green, 0u, 0u, &corner) != 0u),
              "with no skeleton, an image from Polygons has parts of the other images");
    cli_check((unpacked("polygons/ui.atlas", "cleared", "halved/halved.skeleton", &count) == REDDO2D_READ) &&
                  (count == 3u) && (pixels_counted("cleared/low.png", green, 31u, 0u, &corner) == 0u) &&
                  (corner == 0u) && (pixels_counted("cleared/low.png", red, 0u, 31u, &inside) > 512u) &&
                  (inside == red) &&
                  (pixels_counted("cleared/both.png", 0xff0000ffu, 0u, 31u, &inside) == (CHECK_SIDE * CHECK_SIDE)),
              "with a skeleton, the pixels outside the meshes are clear, and an image of a region is whole");
}

static void unpack_checked(void)
{
    // three bars, which a page of 16 pixels across takes with a turn. No two pixels of one have the same color
    static Color s_bar[56];
    folder_made("bars/deep");
    for (unsigned int bar = 0u; bar < 3u; bar += 1u)
    {
        static const char *const s_names[] = {"bars/one_1.png", "bars/one_2.png", "bars/deep/three.png"};
        for (unsigned int at = 0u; at < 56u; at += 1u)
        {
            // the first column and the last line are clear, and the alpha of the others is 255 or 128
            const int clear = ((at % 14u) == 0u) || (at >= 42u);
            s_bar[at] = clear ? 0u : ((((at % 2u) == 0u) ? 0xff000000u : 0x80000000u) | (at * 0x040000u) | (bar * 60u));
        }
        const Raster raster = {.width = 14u, .height = 4u, .pixels = s_bar};
        raster_written(s_names[bar], &raster);
    }
    packer_begun();
    s_packer.combine_folders = 1u;
    s_packer.use_indexes = 1u;
    s_packer.premultiply = 0u;
    s_packer.bleed = 0u;
    s_packer.most[0] = 16.0;
    s_packer.most[1] = 32.0;
    unsigned int count = 0u;
    const unsigned int answer = packed("bars", "barred", EMBED_NULL);
    cli_check((answer == REDDO2D_READ) && (atlas_read("barred/ui.atlas") == 3u) &&
                  ((s_regions[0].rotate + s_regions[1].rotate + s_regions[2].rotate) > 0.0f),
              "a bar turns on a page that is not wide");
    cli_check((unpacked("barred/ui.atlas", "unbarred", EMBED_NULL, &count) == REDDO2D_READ) && (count == 3u) &&
                  images_same("bars/one_1.png", "unbarred/one_1.png") &&
                  images_same("bars/one_2.png", "unbarred/one_2.png") &&
                  images_same("bars/deep/three.png", "unbarred/deep/three.png"),
              "the unpack gives each image back, with no turn and with its whitespace");
    s_packer.premultiply = 1u;
    cli_check((packed("bars", "carried", EMBED_NULL) == REDDO2D_READ) &&
                  (unpacked("carried/ui.atlas", "uncarried", EMBED_NULL, &count) == REDDO2D_READ) &&
                  images_same("bars/deep/three.png", "uncarried/deep/three.png"),
              "the colors of a page with pma go back to straight ones");
    cli_check((unpacked("patched/ui.atlas", "unpatched", EMBED_NULL, &count) == REDDO2D_READ) && (count == 1u) &&
                  images_same("patch/panel.9.png", "unpatched/panel.9.png"),
              "a ninepatch comes back with its lines");
    text_written("barred/out.atlas", "ui.png\nsize:16,16\na\nbounds:0,0,2,2\n../../b\nbounds:0,0,2,2\n");
    cli_check((unpacked("barred/out.atlas", "unsafe", EMBED_NULL, &count) == REDDO2D_UNKNOWN) && (s_line == 5u),
              "a name that goes out of the folder refuses at its line");
    text_written("barred/past.atlas", "ui.png\nsize:16,16\na\nbounds:10,0,20,2\n");
    cli_check((unpacked("barred/past.atlas", "unsafe", EMBED_NULL, &count) == REDDO2D_RANGE) && (s_line == 3u),
              "a region past its page refuses at its line");
}

static void refused_checked(void)
{
    packer_begun();
    cli_check((packed("none", "refused", EMBED_NULL) == REDDO2D_NAME_UNKNOWN) && (s_refused[0] != '\0'),
              "a folder that is not there refuses");
    folder_made("wrong");
    text_written("wrong/pack.json", "{\npaddingX: 1\nfilterMin: Wrong\n}");
    cli_check((packed("wrong", "refused", EMBED_NULL) == REDDO2D_UNKNOWN) && (s_line == 3u) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_refused, .cap = REDDO2D_ART_PATH,
                             .other = "wrong/pack.json", .other_len = 15u),
              "a wrong word in a pack.json refuses at its line");
    text_written("wrong/pack.json", "{}");
    text_written("wrong/image.png", "this is no image of any kind");
    cli_check((packed("wrong", "refused", EMBED_NULL) == REDDO2D_UNREAD) &&
                  EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = s_refused, .cap = REDDO2D_ART_PATH,
                             .other = "wrong/image.png", .other_len = 15u),
              "a file that is no image refuses");
}

int program_main(int argument_count, char **argument_values)
{
    (void)argument_count;
    (void)argument_values;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("folder_images", s_root);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    folders_checked();
    scales_checked();
    reduced_checked();
    patches_checked();
    meshes_checked();
    polygons_checked();
    source_checked();
    unpack_checked();
    cleared_checked();
    refused_checked();
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack goes back, after a refusal too");
    return cli_on_check();
}
