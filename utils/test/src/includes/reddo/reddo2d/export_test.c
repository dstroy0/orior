// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_test.c: the check of the data export of a skeleton. The JSON and the binary go to the names of the skeleton.
// A region with no size takes that of its image. The atlas holds each image of the attachments once, with the name that
// the JSON gives it, and its page holds its pixels. Clean Up takes out a key that changes no pose.
//
// A refusal gives its line in the text of the caller, and leaves no file
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/export.h"
#include "../../../ui/cli/cli_check.h"

#define CHECK_FILE (1u << 16u)
#define CHECK_REGIONS 8u

static char s_root[PATH_MAX_LEN];
static Reddo2dSheet s_sheet;
static char s_file[CHECK_FILE];
static Reddo2dAtlasPage s_pages[2];
static Reddo2dAtlasRegion s_regions[CHECK_REGIONS];
static Reddo2dAtlas s_atlas;
static unsigned int s_line;
static unsigned int s_step;

// the art: a red group of 12 by 8 pixels, and a blue one of 6 by 6
static const char s_art[] = "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"40\" height=\"40\">"
                            "<g id=\"body\"><rect x=\"3\" y=\"5\" width=\"12\" height=\"8\" fill=\"#ff0000\"/></g>"
                            "<g id=\"arm.left\"><rect x=\"20\" y=\"20\" width=\"6\" height=\"6\" "
                            "fill=\"#0000ff\"/></g></svg>";

// two attachments show one image, and the key at 0.5 is on the line between the two others
static const char s_text[] = "skeleton hero\nsize 40 40\nfps 10\nimages art.svg\nbone root\nbone root.arm x 4\n"
                             "slot root.torso attachment body\nslot root.arm.hand attachment hand\n"
                             "slot root.arm.other attachment hand\nskin default\n"
                             "attachment root.torso.body region\n"
                             "attachment root.arm.hand.hand region path arm.left\n"
                             "attachment root.arm.other.hand region path arm.left width 3 height 9\nend\n"
                             "animation walk\ntime 0\nroot.arm.rotate(deg 10)\ntime 0.5\nroot.arm.rotate(deg 10)\n"
                             "time 1\nroot.arm.rotate(deg 10)\nend\n";

// the image of the attachment at line 8 is not in the art
static const char s_lost[] = "skeleton lost\nsize 40 40\nfps 10\nimages art.svg\nbone root\n"
                             "slot root.torso attachment gone\nskin default\nattachment root.torso.gone region\nend\n";

// inline shapes at line 14 are not an image of Spine. Clean Up takes out a key before them
static const char s_shapes[] = "skeleton shapes\nsize 40 40\nfps 10\nbone root\nslot root.a attachment dot\n"
                               "animation turn\ntime 0\nroot.rotate(deg 0)\ntime 1\nroot.rotate(deg 0)\nend\n"
                               "skin default\n; the shapes follow\nattachment root.a.dot region\n"
                               "circle 0 0 4 color ff0000ff\nend\nend\n";

// the path of `relative` in the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the text `text` of `length` bytes exported into the folder `out` of the check
static unsigned int exported(const char *text, embed_word length, const char *out, unsigned int form,
                             unsigned int clean, unsigned int pack)
{
    char folder[PATH_MAX_LEN];
    path_of(out, folder);
    (void)platform_folder_made(folder);
    // a text of the check is a few hundred bytes
    return EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .text = text, .length = (unsigned int)length,
                      .folder = s_root, .out = folder, .form = form, .clean = clean, .pack = pack, .sheet = &s_sheet,
                      .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
}

// The same export from the tables of a skeleton: 1 where its JSON file has the bytes of the file `out`
static int tables_exported(const char *text, unsigned int length, const char *out, unsigned int clean)
{
    static char s_said[CHECK_FILE];
    char path[PATH_MAX_LEN];
    char folder[PATH_MAX_LEN];
    path_of(out, path);
    path_of("tables", folder);
    (void)platform_folder_made(folder);
    unsigned long long size = 0ULL;
    unsigned long long own = 0ULL;
    static Reddo2dSheet s_read;
    const int read = platform_file_read(path, s_said, EMBED_SIZEOF(s_said) - 1u, &size) &&
                     (EMBED_CALL(reddo2d_sheet.read, Reddo2dSheetCfg, .text = text, .length = length, .sheet = &s_read,
                                 .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step) == REDDO2D_READ);
    const int went =
        read && (EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .skeleton_read = &s_read.skeleton, .folder = s_root,
                            .out = folder, .form = REDDO2D_EXPORT_JSON, .clean = clean, .sheet = &s_sheet,
                            .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step) == REDDO2D_READ);
    if (read)
    {
        EMBED_CALL(reddo2d_sheet.ended, Reddo2dSheetCfg, .sheet = &s_read, .owner = g_view_owner);
    }
    path_of("tables/hero.json", path);
    return went && platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &own) && (own == size) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_file, .other = s_said, .bytes = (embed_word)size) == 0);
}

// the file `relative` of the check read into the file of the check, 0 bytes for one that is not there
static unsigned long long file_read(const char *relative)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    unsigned long long size = 0ULL;
    const int whole = platform_file_read(path, s_file, EMBED_SIZEOF(s_file) - 1u, &size);
    s_file[whole ? size : 0ULL] = '\0';
    return whole ? size : 0ULL;
}

// 1 where the last file read holds `part`
static int file_has(const char *part)
{
    return EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = s_file, .cap = CHECK_FILE, .other = part,
                      .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_FILE)) !=
           EMBED_NULL;
}

// the place of the region `name` of the atlas of the check, REDDO2D_NONE for none
static unsigned int region_at(const char *name)
{
    return EMBED_CALL(reddo2d_atlas.found, Reddo2dAtlasCfg, .atlas_read = &s_atlas, .name = name,
                      .index = REDDO2D_ATLAS_NO_INDEX);
}

static void data_checked(void)
{
    cli_check(exported(s_text, EMBED_SIZEOF(s_text) - 1u, "json", REDDO2D_EXPORT_JSON, 0u, 0u) == REDDO2D_READ,
              "a skeleton exports as a JSON");
    const unsigned long long whole = file_read("json/hero.json");
    cli_check((whole != 0ULL) && file_has("\"width\":12,\"height\":8") && file_has("\"path\":\"arm/left\""),
              "a region with no size takes the size of its image");
    cli_check(file_has("\"width\":3,\"height\":9") && file_has("\"width\":6,\"height\":6"),
              "a region with a size keeps it");
    cli_check(file_read("json/hero.atlas") == 0ULL, "with no Pack, the export writes no atlas");
    cli_check((exported(s_text, EMBED_SIZEOF(s_text) - 1u, "clean", REDDO2D_EXPORT_JSON, 1u, 0u) == REDDO2D_READ) &&
                  (file_read("clean/hero.json") != 0ULL) && (file_read("clean/hero.json") < whole),
              "Clean Up takes keys out of the export");
    // a text of the check is a few hundred bytes
    const unsigned int length = (unsigned int)EMBED_SIZEOF(s_text) - 1u;
    cli_check(tables_exported(s_text, length, "json/hero.json", 0u) &&
                  tables_exported(s_text, length, "clean/hero.json", 1u),
              "an export from the tables of a skeleton gives the bytes of that from its text");
    cli_check((exported(s_text, EMBED_SIZEOF(s_text) - 1u, "binary", REDDO2D_EXPORT_BINARY, 0u, 0u) == REDDO2D_READ) &&
                  (file_read("binary/hero.skel") != 0ULL),
              "a skeleton exports as a binary");
}

// an animation, a skin and two attachments have `Export` off. The mesh takes its linked mesh with it. The attachment
// `both` of the skin `kept` stays, and so does the key that names it
static const char s_partly[] =
    "skeleton partly\nsize 40 40\nfps 10\nbone root\nslot root.a attachment gone\nslot root.b attachment both\n"
    "slot root.m\nskin default\nattachment root.a.gone region export false path x width 4 height 4\n"
    "attachment root.b.both region width 4 height 4 export false\n"
    "attachment root.m.net mesh width 4 height 4 hull 3 export false\nuvs 0 0 1 0 0 1\ntriangles 0 1 2\n"
    "vertices 0 0 4 0 0 4\nend\nend\n"
    "skin aside export false bones root\nattachment root.a.side region width 4 height 4\nend\n"
    "skin kept\nattachment root.b.both region width 4 height 4\n"
    "attachment root.m.link linkedmesh parent net width 4 height 4\nend\n"
    "animation behind export false\ntime 0\nroot.rotate(deg 5)\nend\n"
    "animation walk\ntime 0\nroot.a.attachment(gone)\ntime 1\nroot.a.attachment(side)\nend\n"
    "animation run\ntime 0\nroot.b.attachment(both)\nroot.rotate(deg 7)\n"
    "root.m.deform(net offset 0 1 1)\ntime 1\nroot.a.attachment(gone)\nend\n";

// the skeleton above exported with Export all at `every`
static unsigned int partly_exported(unsigned int every)
{
    char folder[PATH_MAX_LEN];
    path_of("partly", folder);
    (void)platform_folder_made(folder);
    return EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .text = s_partly, .length = EMBED_SIZEOF(s_partly) - 1u,
                      .folder = s_root, .out = folder, .form = REDDO2D_EXPORT_JSON, .every = every, .sheet = &s_sheet,
                      .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
}

static void partly_checked(void)
{
    cli_check((partly_exported(0u) == REDDO2D_READ) && (file_read("partly/partly.json") != 0ULL),
              "a skeleton with records that stay out exports");
    cli_check(!file_has("behind") && file_has("\"walk\"") && file_has("\"run\"") && !file_has("aside") &&
                  file_has("\"kept\""),
              "an animation and a skin with Export off stay out");
    cli_check(!file_has("gone") && !file_has("side") && file_has("both"),
              "an attachment with Export off stays out with its keys, and a name that another skin has stays");
    cli_check(!file_has("\"net\"") && !file_has("link"), "the linked meshes of a mesh stay out with it");
    cli_check((partly_exported(1u) == REDDO2D_READ) && (file_read("partly/partly.json") != 0ULL) &&
                  file_has("behind") && file_has("aside") && file_has("gone") && file_has("\"net\"") &&
                  file_has("linkedmesh"),
              "Export all takes each record");
}

static void pack_checked(void)
{
    cli_check((exported(s_text, EMBED_SIZEOF(s_text) - 1u, "pack", REDDO2D_EXPORT_JSON, 0u, 1u) == REDDO2D_READ) &&
                  (file_read("pack/hero.json") != 0ULL),
              "with Pack, the export writes the data too");
    const unsigned long long size = file_read("pack/hero.atlas");
    s_atlas = (Reddo2dAtlas){.pages = s_pages, .pages_room = 2u, .regions = s_regions, .regions_room = CHECK_REGIONS};
    // the atlas of the check is a few hundred bytes
    const int read =
        (size != 0ULL) && (EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = s_file, .length = (unsigned int)size,
                                      .atlas = &s_atlas, .line_out = &s_line, .owner = g_view_owner) == REDDO2D_READ);
    const unsigned int body = region_at("body");
    const unsigned int arm = region_at("arm/left");
    cli_check(read && (s_atlas.regions_count == 2u) && (body != REDDO2D_NONE) && (arm != REDDO2D_NONE),
              "the atlas has each image once, under the name of the JSON");
    cli_check((s_atlas.pages_count == 1u) && (s_pages[0].pma == 1u) &&
                  EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = s_pages[0].name, .other = "hero.png",
                             .cap = REDDO2D_CHAIN_BYTES),
              "the page has the name of the skeleton, and its colors carry their alpha");
    const Reddo2dAtlasRegion red = (body != REDDO2D_NONE) ? s_regions[body] : (Reddo2dAtlasRegion){0};
    const Reddo2dAtlasRegion blue = (arm != REDDO2D_NONE) ? s_regions[arm] : (Reddo2dAtlasRegion){0};
    cli_check((red.width == 12u) && (red.height == 8u) && (blue.width == 6u) && (blue.original_height == 6u),
              "a region has the size of the covered pixels of its group");
    Raster page = {0};
    const unsigned long long bytes = file_read("pack/hero.png");
    const int drawn =
        (bytes != 0ULL) && (EMBED_CALL(reddo2d_png_art.read, Reddo2dPngArtCfg, .bytes = (const unsigned char *)s_file,
                                       .size = bytes, .raster_out = &page, .owner = g_view_owner) == REDDO2D_READ);
    cli_check(drawn && (page.pixels[((embed_word)red.y * page.width) + red.x] == 0xffff0000u) &&
                  (page.pixels[((embed_word)blue.y * page.width) + blue.x] == 0xff0000ffu),
              "the page holds the pixels of each image at its place");
    if (page.pixels != EMBED_NULL)
    {
        g_platform_guard->buf_release(page.pixels, g_view_owner);
    }
}

// a mesh over the left half of the art of the body, 6 of its 12 pixels, and a region of the arm
static const char s_meshed[] =
    "skeleton meshed\nsize 40 40\nfps 10\nimages art.svg\nbone root\nslot root.torso attachment body\n"
    "slot root.hand attachment arm\nskin default\nattachment root.torso.body mesh path body width 12 height 8\n"
    "uvs 0 0 0.5 0 0.5 1 0 1\ntriangles 0 1 2 0 2 3\nvertices 0 0 6 0 6 8 0 8\nend\n"
    "attachment root.hand.arm region path arm.left\nend\n";

// the atlas `relative` of the check read into the tables of the check: the count of its regions
static unsigned int atlas_read_of(const char *relative)
{
    const unsigned long long size = file_read(relative);
    s_atlas = (Reddo2dAtlas){.pages = s_pages, .pages_room = 2u, .regions = s_regions, .regions_room = CHECK_REGIONS};
    // the atlas of the check is a few hundred bytes
    return ((size != 0ULL) &&
            (EMBED_CALL(reddo2d_atlas.read, Reddo2dAtlasCfg, .text = s_file, .length = (unsigned int)size,
                        .atlas = &s_atlas, .line_out = &s_line, .owner = g_view_owner) == REDDO2D_READ))
               ? s_atlas.regions_count
               : 0u;
}

// the skeleton with a mesh exported into `out` by the settings of the packer `packer`
static unsigned int packed_by(const char *out, const Reddo2dPackSettings *packer)
{
    char folder[PATH_MAX_LEN];
    path_of(out, folder);
    (void)platform_folder_made(folder);
    return EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .text = s_meshed, .length = EMBED_SIZEOF(s_meshed) - 1u,
                      .folder = s_root, .out = folder, .form = REDDO2D_EXPORT_JSON, .pack = 1u, .packer_read = packer,
                      .sheet = &s_sheet, .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
}

static void packer_checked(void)
{
    Reddo2dExportSettings settings;
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .settings = &settings);
    Reddo2dPackSettings *const packer = &settings.packer;
    packer->rotation = 0u;
    cli_check((packed_by("meshed", packer) == REDDO2D_READ) && (atlas_read_of("meshed/meshed.atlas") == 2u) &&
                  (s_regions[region_at("body")].width == 6u) && (s_regions[region_at("body")].height == 8u) &&
                  (s_regions[region_at("body")].original_width == 12u) &&
                  (s_regions[region_at("arm/left")].width == 6u),
              "an image that a mesh alone shows keeps the box of its UVs");
    packer->scales_count = 2u;
    packer->scales[1] = 0.5;
    packer->premultiply = 0u;
    packer->pretty = 1u;
    cli_check((packed_by("scales", packer) == REDDO2D_READ) && (atlas_read_of("scales/1/meshed.atlas") == 2u) &&
                  (s_pages[0].pma == 0u) && (atlas_read_of("scales/0.5/meshed.atlas") == 2u) &&
                  (s_pages[0].scale == 0.5f) && (s_regions[region_at("body")].width == 3u) &&
                  (s_regions[region_at("body")].original_height == 4u) && (file_read("scales/0.5/meshed.png") != 0ULL),
              "each scale has its atlas in a folder of its own");
    packer->suffixes_count = 2u;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = packer->suffixes[1], .src = "-half", .bytes = EMBED_SIZEOF("-half"));
    packer->output_format = REDDO2D_PACK_JPG;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = packer->atlas_extension, .src = ".txt", .bytes = EMBED_SIZEOF(".txt"));
    cli_check((packed_by("suffix", packer) == REDDO2D_READ) && (atlas_read_of("suffix/meshed-half.txt") == 2u) &&
                  (file_read("suffix/meshed-half.jpg") != 0ULL) && (file_read("suffix/1/meshed.jpg") != 0ULL),
              "a scale with a suffix has its files beside the data, and the pages can be JPG");
    packer->most[0] = 16.0;
    packer->least[0] = 1.0;
    packer->scales_count = 1u;
    packer->strip_x = 0u;
    packer->output_format = REDDO2D_PACK_PNG;
    packer->most[1] = 11.0;
    packer->least[1] = 1.0;
    cli_check((packed_by("small", packer) == REDDO2D_TOO_LARGE) && (s_line == 9u),
              "an image past the most size of a page is a refusal at its attachment");
}

// three regions of two images, with the image of the first one in the third one again
static const char s_twice[] =
    "skeleton twice\nsize 40 40\nfps 10\nimages art.svg\nbone root\nslot root.a\nslot root.b\n"
    "slot root.c\nskin default\nattachment root.a.one region path body\n"
    "attachment root.b.two region path arm.left\n"
    "attachment root.c.three region path body\nend\n";

static void names_checked(void)
{
    cli_check((exported(s_twice, EMBED_SIZEOF(s_twice) - 1u, "twice", REDDO2D_EXPORT_JSON, 0u, 1u) == REDDO2D_READ) &&
                  (atlas_read_of("twice/twice.atlas") == 2u) && (file_read("twice/twice.atlas") != 0ULL) &&
                  EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = s_file, .cap = 256u,
                             .other = "twice.png\nsize:16,20\nfilter:Linear,Linear\npma:true\narm/left\n"),
              "an image that two attachments show goes in once, and the images go by their names");
}

// The image body of the skin default, which the skin red shows too. Both skins show the image arm.left, and the skin
// green shows the image of the skin default alone
static const char s_dressed[] =
    "skeleton dressed\nsize 40 40\nfps 10\nimages art.svg\nbone root\nslot root.a\nslot root.b\n"
    "skin default\nattachment root.a.one region path body\nend\n"
    "skin red\nattachment root.a.two region path body\nattachment root.b.three region path arm.left\nend\n"
    "skin hair/blue\nattachment root.b.three region path arm.left\nend\n"
    "skin green\nattachment root.b.three region path body\nend\n";

static void skins_checked(void)
{
    char folder[PATH_MAX_LEN];
    path_of("dressed", folder);
    (void)platform_folder_made(folder);
    const unsigned int answer =
        EMBED_CALL(reddo2d_export.data, Reddo2dExportCfg, .text = s_dressed, .length = EMBED_SIZEOF(s_dressed) - 1u,
                   .folder = s_root, .out = folder, .form = REDDO2D_EXPORT_JSON, .pack = 1u, .pack_skins = 1,
                   .sheet = &s_sheet, .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
    cli_check((answer == REDDO2D_READ) && (atlas_read_of("dressed/dressed.atlas") == 1u) &&
                  (region_at("body") != REDDO2D_NONE),
              "the atlas of the skeleton has the images of the skin default");
    cli_check((atlas_read_of("dressed/dressed-red.atlas") == 1u) && (region_at("arm/left") != REDDO2D_NONE) &&
                  (file_read("dressed/dressed-red.png") != 0ULL),
              "a skin has an atlas of its images, with no image of the skin default");
    cli_check((atlas_read_of("dressed/dressed-hair-blue.atlas") == 1u) && (region_at("arm/left") != REDDO2D_NONE),
              "two skins with one image have it in both atlases, and a folder of a skin is in the name");
    cli_check(file_read("dressed/dressed-green.atlas") == 0ULL, "a skin with no image of its own has no atlas");
}

static void refused_checked(void)
{
    cli_check(
        (exported(s_lost, EMBED_SIZEOF(s_lost) - 1u, "lost", REDDO2D_EXPORT_JSON, 0u, 1u) == REDDO2D_NAME_UNKNOWN) &&
            (s_line == 8u) && (file_read("lost/lost.json") == 0ULL),
        "an image that the art does not have is a refusal at its attachment, with no file");
    cli_check(
        (exported(s_shapes, EMBED_SIZEOF(s_shapes) - 1u, "shapes", REDDO2D_EXPORT_JSON, 1u, 0u) != REDDO2D_READ) &&
            (s_line == 14u) && (file_read("shapes/shapes.json") == 0ULL),
        "a refusal after Clean Up gives the line in the text of the caller");
}

// Inline shapes on a region that turns them by 90 degrees. The rect is 10 by 4 at 2, 3
static const char s_drawn[] =
    "skeleton drawn\nsize 40 40\nfps 10\nbone root\nslot root.a attachment dot\nskin default\n"
    "attachment root.a.dot region x 20 y 5 rotation 90\nrect 2 3 10 4 color 00ff00ff\nend\nend\n";

static void shapes_checked(void)
{
    cli_check(exported(s_drawn, EMBED_SIZEOF(s_drawn) - 1u, "drawn", REDDO2D_EXPORT_JSON, 0u, 1u) == REDDO2D_READ,
              "with Pack, inline shapes go out as an image");
    // the middle of the rect is 7, 5, and the turn puts it at -5, 7 from the place. The y of Spine goes up
    cli_check((file_read("drawn/drawn.json") != 0ULL) && file_has("\"path\":\"default/root/a/dot\"") &&
                  file_has("\"x\":15,\"y\":-12,\"rotation\":-90,\"width\":10,\"height\":4"),
              "the region of the image stands at the middle of the shapes, with their turn");
    cli_check((file_read("drawn/drawn.atlas") != 0ULL) && file_has("default/root/a/dot\nbounds:2,2,10,4"),
              "the atlas has the box of the shapes");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("export", s_root);
    char path[PATH_MAX_LEN];
    path_of("art.svg", path);
    cli_check(platform_file_written(path, s_art, EMBED_SIZEOF(s_art) - 1u), "the art of the check is written");
    data_checked();
    partly_checked();
    pack_checked();
    packer_checked();
    shapes_checked();
    names_checked();
    skins_checked();
    refused_checked();
    return cli_on_check();
}
