// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_render_test.c: the check of the export of images and of video. A red square of 10 by 10 moves 20 units across
// in one second. The files have the names, the sizes and the frames that the settings ask for, and their pixels are
// those of the square
#include "../../../../../../includes/formats/png/png.h"
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_pool.h"
#include "../../../../../../includes/reddo/reddo2d/export.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

#include "memoria_operor/memoria_operor.h"

#define CHECK_FILE (1u << 18u)
#define CHECK_PIXELS (64u * 64u)
#define CHECK_RED 0xffff0000u

static char s_root[PATH_MAX_LEN];
static Reddo2dSheet s_sheet;
static Reddo2dExportSettings s_settings;
static unsigned char s_file[CHECK_FILE];
static unsigned long long s_size;
static Color s_pixels[CHECK_PIXELS];
static Raster s_raster = {.pixels = s_pixels};
static unsigned int s_line;
static unsigned int s_step;

static const char s_text[] = "skeleton box\nsize 40 40\nfps 10\nbone root\nbone root.box\n"
                             "slot root.box.a attachment square\nskin default\nattachment root.box.a.square region\n"
                             "rect 0 0 10 10 color ff0000ff\nend\nend\nskin half\n"
                             "attachment root.box.a.square region\nrect 0 0 10 10 color 0000ff80\nend\nend\n"
                             "animation move\ntime 0\nroot.box.translate(px 0 0)\ntime 1\n"
                             "root.box.translate(px 20 0)\nend\n"
                             "animation still\ntime 0\nroot.box.translate(px 0 0)\ntime 0.5\n"
                             "root.box.translate(px 0 0)\nend\n";

// the skeleton of the check with `Export` off for its second animation, its second skin and a second attachment
static const char s_partly[] =
    "skeleton box\nsize 40 40\nfps 10\nbone root\nbone root.box\n"
    "slot root.box.a attachment square\nslot root.box.b attachment behind\nskin default\n"
    "attachment root.box.a.square region\nrect 0 0 10 10 color ff0000ff\nend\n"
    "attachment root.box.b.behind region export false\nrect 0 0 30 30 color 00ff00ff\nend\nend\n"
    "skin half export false\nattachment root.box.a.square region\n"
    "rect 0 0 10 10 color 0000ff80\nend\nend\n"
    "animation move\ntime 0\nroot.box.translate(px 0 0)\ntime 1\n"
    "root.box.translate(px 20 0)\nend\n"
    "animation still export false\ntime 0\nroot.box.translate(px 0 0)\ntime 0.5\n"
    "root.box.translate(px 0 0)\nend\n";
// the text that the check draws
static const char *s_drawn = s_text;

// the path of `relative` in the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the defaults of `format` put into the settings of the check, for the animation `move` at 10 frames a second
static void settings_begun(unsigned int format)
{
    EMBED_CALL(reddo2d_export_settings.begun, Reddo2dExportSettingsCfg, .format = format, .settings = &s_settings);
    s_settings.fps = 10.0;
}

// The skeleton of the check drawn by its settings to `out` in the folder of the check, with the current skin `skin`
static unsigned int drawn(const char *out, unsigned int skin)
{
    char path[PATH_MAX_LEN];
    path_of(out, path);
    // a text of the check is a few hundred bytes
    const unsigned int length =
        (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_drawn, .cap = CHECK_FILE);
    return EMBED_CALL(reddo2d_export.rendered, Reddo2dExportCfg, .text = s_drawn, .length = length, .folder = s_root,
                      .out = path, .settings_read = &s_settings, .animation = 0u, .skin = skin, .sheet = &s_sheet,
                      .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
}

// the file `relative` of the check read, 0 bytes for one that is not there
static unsigned long long file_read(const char *relative)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    s_size = 0ULL;
    s_size = platform_file_read(path, s_file, EMBED_SIZEOF(s_file), &s_size) ? s_size : 0ULL;
    return s_size;
}

// the PNG file `relative` read into the raster of the check: 1 where it reads and is `width` by `height`
static int png_is(const char *relative, unsigned int width, unsigned int height)
{
    const int whole =
        (file_read(relative) != 0ULL) &&
        (EMBED_CALL(formats_png.read, PngCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                    .capacity = CHECK_PIXELS, .width_max = 64u, .height_max = 64u, .owner = g_view_owner) == PNG_READ);
    return whole && (s_raster.width == width) && (s_raster.height == height);
}

static Color pixel(unsigned int x, unsigned int y)
{
    return s_pixels[((embed_word)y * s_raster.width) + x];
}

// how many times the last file has the `bytes` bytes at `part`
static unsigned int counted(const char *part, embed_word bytes)
{
    unsigned int count = 0u;
    const unsigned char *from = s_file;
    // the file of the check fits a size
    embed_word left = (embed_word)s_size;
    while (left >= bytes)
    {
        // a file holds bytes of 0, and so the find goes from one first byte to the next
        const unsigned char *const found =
            EMBED_CALL(memor.chr, MemoriaCfg, .src = from, .val = (unsigned char)part[0], .bytes = left - bytes + 1u);
        if (found == EMBED_NULL)
        {
            break;
        }
        count += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = found, .other = part, .bytes = bytes) == 0) ? 1u : 0u;
        left -= (embed_word)(found - from) + 1u;
        from = found + 1;
    }
    return count;
}

static void frames_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    cli_check((drawn("png/", REDDO2D_NONE) == REDDO2D_READ) && png_is("png/move_0.png", 10u, 10u) &&
                  (pixel(5u, 5u) == CHECK_RED) && png_is("png/move_9.png", 10u, 10u),
              "a sequence of PNG files has a file for each frame, in the box of that frame");
    cli_check((file_read("png/move_10.png") == 0ULL) && (file_read("png/still_0.png") == 0ULL),
              "the last frame stays out, and the other animations do too");
    s_settings.max_bounds = 1u;
    s_settings.last_frame = 1u;
    s_settings.animation_type = REDDO2D_EXPORT_ALL;
    cli_check((drawn("bounds/", REDDO2D_NONE) == REDDO2D_READ) && png_is("bounds/move_03.png", 30u, 10u) &&
                  (pixel(6u, 5u) == CHECK_RED) && (pixel(5u, 5u) == 0u) && (pixel(16u, 5u) == 0u),
              "with Maximum bounds, each frame has the box of all the frames");
    cli_check(png_is("bounds/move_10.png", 30u, 10u) && (pixel(29u, 5u) == CHECK_RED) && (pixel(19u, 5u) == 0u) &&
                  png_is("bounds/still_5.png", 30u, 10u),
              "with Include last frame, the end of the animation goes out too");
    s_settings.range[0] = 2.0;
    s_settings.range[1] = 3.0;
    s_settings.animation_type = REDDO2D_EXPORT_CURRENT;
    cli_check((drawn("range/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("range/move_01.png") == 0ULL) &&
                  (file_read("range/move_02.png") != 0ULL) && (file_read("range/move_03.png") != 0ULL) &&
                  (file_read("range/move_04.png") == 0ULL),
              "a range keeps its frames alone");
}

static void partly_checked(void)
{
    s_drawn = s_partly;
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.animation_type = REDDO2D_EXPORT_ALL;
    s_settings.skin_type = REDDO2D_EXPORT_ALL;
    cli_check((drawn("partly/", REDDO2D_NONE) == REDDO2D_READ) && png_is("partly/move_0.png", 10u, 10u) &&
                  (pixel(5u, 5u) == CHECK_RED) && (file_read("partly/still_0.png") == 0ULL),
              "with Export off, an attachment does not show, and All leaves out an animation and a skin");
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.animation_type = REDDO2D_EXPORT_SINGLE;
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_settings.animation, .src = "still",
                     .cap = REDDO2D_CHAIN_BYTES);
    cli_check((drawn("partly/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("partly/still_0.png") != 0ULL),
              "an animation that the settings name goes out with Export off too");
    s_drawn = s_text;
}

// 1 where the last file read has the text `part`
static int file_has(const char *part)
{
    return EMBED_CALL(cellul.has, CatenaFinitaCfg, .src = (const char *)s_file, .cap = (embed_word)s_size,
                      .other = part,
                      .other_len = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = part, .cap = CHECK_FILE)) != 0;
}

static Reddo2dExportPreview s_preview;

// The frame `frame` of the export of the settings previewed, with its picture in the raster of the check
static unsigned int previewed(unsigned int frame)
{
    PlatformText pixels;
    platform_text_begun(&pixels, EMBED_SIZEOF(s_pixels), platform_owner_place(g_view_owner), PLATFORM_TIER_MOVABLE);
    const unsigned int answer =
        EMBED_CALL(reddo2d_export.previewed, Reddo2dExportCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                   .folder = s_root, .settings_read = &s_settings, .animation = 0u, .skin = REDDO2D_NONE,
                   .sheet = &s_sheet, .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step, .frame = frame,
                   .preview_out = &s_preview, .pixels_out = &pixels);
    s_raster.width = s_preview.shown[0];
    s_raster.height = s_preview.shown[1];
    const int whole = (answer == REDDO2D_READ) &&
                      platform_text_read(&pixels, 0ULL, s_pixels,
                                         (unsigned long long)s_raster.width * s_raster.height * EMBED_SIZEOF(Color));
    platform_text_ended(&pixels);
    return whole ? REDDO2D_READ : ((answer == REDDO2D_READ) ? REDDO2D_NO_CELL : answer);
}

static void previewed_checked(void)
{
    const unsigned long long before = mmgr_owner_in_use(g_view_owner);
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.max_bounds = 1u;
    s_settings.scale = 200.0;
    cli_check((previewed(3u) == REDDO2D_READ) && (s_preview.frame == 3u) && (s_preview.frames == 10u) &&
                  (s_preview.width == 56u) && (s_preview.height == 20u) && (s_preview.shown[0] == 56u) &&
                  (pixel(12u, 5u) == CHECK_RED) && (pixel(11u, 5u) == 0u) && (pixel(32u, 5u) == 0u),
              "a preview gives a frame of the export, at the size of its file");
    const int drew = drawn("preview/", REDDO2D_NONE) == REDDO2D_READ;
    unsigned long long bytes = 0ULL;
    for (unsigned int at = 0u; at < 10u; at += 1u)
    {
        char name[] = "preview/move_0.png";
        // the number of a frame is one digit
        name[EMBED_SIZEOF("preview/move_") - 1u] = (char)('0' + (int)at);
        bytes += file_read(name);
    }
    cli_check(drew && (s_preview.bytes >= (bytes - (bytes / 5ULL))) && (s_preview.bytes <= (bytes + (bytes / 5ULL))),
              "the bytes of a preview are about those of the files");
    s_settings.fit[0] = 60.0;
    s_settings.fit[1] = 60.0;
    s_settings.enlarge = 1u;
    s_settings.pad = 1u;
    s_settings.crop_place[0] = 5.0;
    s_settings.crop_place[1] = -10.0;
    s_settings.crop_size[0] = 20.0;
    s_settings.crop_size[1] = 10.0;
    cli_check((previewed(99u) == REDDO2D_READ) && (s_preview.frame == 9u) && (s_preview.width == 60u) &&
                  (s_preview.height == 60u) && (s_preview.box[0] == 0u) && (s_preview.box[1] == 15u) &&
                  (s_preview.box[2] == 60u) && (s_preview.box[3] == 30u) && (s_preview.scale == 3.0f) &&
                  (s_preview.place[0] == 5.0f) && (s_preview.place[1] == 0.0f),
              "a preview has the box of Crop in the frame, with its place in the world");
    static const unsigned int s_kinds[6] = {REDDO2D_FORMAT_GIF,  REDDO2D_FORMAT_APNG, REDDO2D_FORMAT_PSD,
                                            REDDO2D_FORMAT_JPEG, REDDO2D_FORMAT_AVI,  REDDO2D_FORMAT_MOV};
    int each = 1;
    for (unsigned int at = 0u; at < 6u; at += 1u)
    {
        settings_begun(s_kinds[at]);
        const int own = (previewed(0u) == REDDO2D_READ) && (s_preview.bytes != 0ULL) && (pixel(5u, 5u) != 0u) &&
                        ((pixel(5u, 5u) & 0x00c00000u) == 0x00c00000u);
        each = each && own;
    }
    cli_check(each, "each format of images has a preview");
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a preview goes back");
}

static void packed_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.pack = 1u;
    s_settings.max_bounds = 1u;
    s_settings.last_frame = 1u;
    s_settings.packer.use_indexes = 1u;
    s_settings.packer.edge_padding = 0u;
    const unsigned long long before = mmgr_owner_in_use(g_view_owner);
    cli_check((drawn("packed/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("packed/move_00.png") == 0ULL) &&
                  (file_read("packed/box.atlas") != 0ULL) && (counted("\nmove\n", 6u) == 11u) &&
                  (counted("index:", 6u) == 11u) && file_has("index:10") && file_has("offsets:20,0,30,10"),
              "with Pack, the frames go into an atlas with their indexes, and no frame has a file");
    // the squares have the same pixels, and one place has them all
    cli_check(png_is("packed/box.png", 16u, 16u) && (pixel(0u, 0u) == CHECK_RED) && (pixel(9u, 9u) == CHECK_RED) &&
                  (pixel(10u, 9u) == 0u),
              "the page has the pixels of the frames");
    s_settings.packer.use_indexes = 0u;
    s_settings.packer.scales[0] = 0.5;
    cli_check((drawn("packed/halves.png", REDDO2D_NONE) == REDDO2D_READ) &&
                  (file_read("packed/halves.atlas") != 0ULL) && (counted("index:", 6u) == 0u) &&
                  file_has("\nmove_10\n") && file_has("offsets:10,0,15,5"),
              "the atlas has the name after the folder, and a scale of the packer goes over each frame");
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of a pack of frames goes back");
}

static void sizes_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    s_settings.scale = 200.0;
    cli_check((drawn("pose.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("pose.png", 20u, 20u) &&
                  (pixel(19u, 19u) == CHECK_RED),
              "the current pose at a scale of 200 percent goes to the one file");
    s_settings.fit[0] = 40.0;
    s_settings.fit[1] = 30.0;
    cli_check((drawn("small.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("small.png", 10u, 10u),
              "Fit does not enlarge a smaller image");
    s_settings.enlarge = 1u;
    s_settings.pad = 1u;
    cli_check((drawn("fit.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("fit.png", 40u, 30u) &&
                  (pixel(20u, 15u) == CHECK_RED) && (pixel(2u, 15u) == 0u) && (pixel(37u, 15u) == 0u),
              "with Enlarge and Pad, the image has the size of Fit with room beside it");
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    s_settings.crop_place[0] = -2.0;
    s_settings.crop_place[1] = -12.0;
    s_settings.crop_size[0] = 8.0;
    s_settings.crop_size[1] = 6.0;
    // the box of the crop is -2 to 6 across, and 6 to 12 down. The square ends at 10
    cli_check((drawn("crop.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("crop.png", 8u, 6u) &&
                  (pixel(2u, 3u) == CHECK_RED) && (pixel(1u, 3u) == 0u) && (pixel(2u, 4u) == 0u),
              "Crop takes its box, with the y of Spine");
}

// a bone of 20 units to the right with a `boundingbox` of 10 by 10 under it, and no image
static const char s_bones[] = "skeleton rig\nsize 40 40\nfps 10\nbone root length 20 color 00ff00ff\n"
                              "slot root.b attachment hit\nskin default\n"
                              "attachment root.b.hit boundingbox color ff00ffff\nvertices 0 10 10 10 10 20 0 20\nend\n"
                              "end\n";

static void overlay_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    s_settings.bones = 1u;
    s_settings.scale = 200.0;
    char path[PATH_MAX_LEN];
    path_of("bones.png", path);
    Reddo2dExportCfg rig = {.text = s_bones,
                            .length = EMBED_SIZEOF(s_bones) - 1u,
                            .folder = s_root,
                            .out = path,
                            .settings_read = &s_settings,
                            .skin = REDDO2D_NONE,
                            .sheet = &s_sheet,
                            .owner = g_view_owner,
                            .line_out = &s_line,
                            .step_out = &s_step};
    // the sides are 12 hundredths of the length from the middle line, 2.4 units
    cli_check((reddo2d_export.rendered(&rig) == REDDO2D_READ) && png_is("bones.png", 40u, 10u) &&
                  (pixel(8u, 5u) == 0xff00ff00u) && (pixel(20u, 5u) == 0xff00ff00u),
              "with Bones, a bone draws in its color and gives its box");
    s_settings.others = 1u;
    s_settings.bones = 0u;
    cli_check((reddo2d_export.rendered(&rig) == REDDO2D_READ) && png_is("bones.png", 20u, 20u) &&
                  (pixel(0u, 10u) == 0xffff00ffu) && (pixel(10u, 10u) == 0u),
              "with Others, a box draws its lines in its color");
    s_settings.others = 0u;
    cli_check((reddo2d_export.rendered(&rig) == REDDO2D_READ) && png_is("bones.png", 1u, 1u) && (pixel(0u, 0u) == 0u),
              "a pose with nothing on show is one clear pixel");
}

static void colors_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    cli_check((drawn("half.png", 1u) == REDDO2D_READ) && png_is("half.png", 10u, 10u) && (pixel(5u, 5u) == 0x800000ffu),
              "a PNG holds straight colors, and the current skin draws");
    s_settings.has_background = 1u;
    s_settings.background = 0xffffffffu;
    cli_check((drawn("ground.png", 1u) == REDDO2D_READ) && png_is("ground.png", 10u, 10u) &&
                  (pixel(5u, 5u) == 0xff7f7fffu),
              "a background goes under the image");
    s_settings.skin_type = REDDO2D_EXPORT_ALL;
    s_settings.skin_none = 1u;
    cli_check((drawn("skins/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("skins/half-box.png") != 0ULL) &&
                  (file_read("skins/none-box.png") != 0ULL),
              "each skin and no skin have a file of their own");
}

static void moving_checked(void)
{
    settings_begun(REDDO2D_FORMAT_GIF);
    s_settings.pause = 0.5;
    cli_check((drawn("move.gif", REDDO2D_NONE) == REDDO2D_READ) && (file_read("move.gif") != 0ULL) &&
                  (s_file[6] == 30u - 2u) && (s_file[8] == 10u) && (counted("\x21\xf9\x04", 3u) == 10u),
              "a GIF has one frame for each frame of the animation, in the box of all of them");
    settings_begun(REDDO2D_FORMAT_APNG);
    s_settings.pause = 0.5;
    cli_check((drawn("move.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("move.png", 28u, 10u) &&
                  (pixel(5u, 5u) == CHECK_RED) && (counted("fcTL", 4u) == 10u) && (counted("fdAT", 4u) == 9u) &&
                  (counted("acTL", 4u) == 1u),
              "an APNG reads as its first frame and has the chunks of the others");
    settings_begun(REDDO2D_FORMAT_AVI);
    s_settings.repeat = 2.0;
    s_settings.pause = 0.5;
    cli_check((drawn("move.avi", REDDO2D_NONE) == REDDO2D_READ) && (file_read("move.avi") != 0ULL) &&
                  (counted("RIFF", 4u) == 1u) && (counted("IHDR", 4u) == 25u),
              "an AVI plays the animation twice, and then has the frames of the pause");
    settings_begun(REDDO2D_FORMAT_MOV);
    s_settings.encoding = REDDO2D_ENCODING_RAW;
    cli_check((drawn("move.mov", REDDO2D_NONE) == REDDO2D_READ) &&
                  (file_read("move.mov") > (10ULL * 28ULL * 10ULL * 4ULL)) && (counted("moov", 4u) == 1u),
              "a MOV has the pixels of each frame");
    settings_begun(REDDO2D_FORMAT_GIF);
    s_settings.animation_type = REDDO2D_EXPORT_ALL;
    s_settings.output_type = REDDO2D_OUTPUT_ANIMATIONS;
    cli_check((drawn("each/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("each/move.gif") != 0ULL) &&
                  (file_read("each/still.gif") != 0ULL) && (s_file[6] == 10u) && (counted("\x21\xf9\x04", 3u) == 5u),
              "a file for each animation has the name and the box of its animation");
    settings_begun(REDDO2D_FORMAT_JPEG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    cli_check((drawn("jpeg/", REDDO2D_NONE) == REDDO2D_READ) && (file_read("jpeg/box.jpg") != 0ULL) &&
                  (s_file[0] == 0xffu) && (s_file[1] == 0xd8u),
              "one file in a folder has the name of the skeleton");
    char path[PATH_MAX_LEN];
    path_of("jpeg", path);
    settings_begun(REDDO2D_FORMAT_JSON);
    s_settings.pretty = 1u;
    s_settings.pack = 1u;
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_settings.extension, .src = ".txt",
                     .cap = REDDO2D_SETTING_BYTES);
    cli_check((EMBED_CALL(reddo2d_export.ran, Reddo2dExportCfg, .text = s_text, .length = EMBED_SIZEOF(s_text) - 1u,
                          .folder = s_root, .out = path, .settings_read = &s_settings, .skin = REDDO2D_NONE,
                          .sheet = &s_sheet, .owner = g_view_owner, .line_out = &s_line,
                          .step_out = &s_step) == REDDO2D_READ) &&
                  (file_read("jpeg/box.txt") != 0ULL) && (counted("\n\t\"bones\": [\n\t\t{\n", 14u) == 1u),
              "the data format goes out by its settings, with its extension and with Pretty print");
}

// The PSD of the animation, then those of the current pose with a layer for each attachment and with one layer
static void layers_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PSD);
    cli_check((drawn("move.psd", REDDO2D_NONE) == REDDO2D_READ) && (file_read("move.psd") != 0ULL) &&
                  (s_file[42] == 0xffu) && (s_file[43] == 0xf6u) && (s_file[17] == 10u) && (s_file[21] == 28u) &&
                  (counted("8BIMnorm", 8u) == 10u) && (counted("\x06move_0", 7u) == 1u) &&
                  (counted("\x06move_9", 7u) == 1u),
              "a PSD has a layer for each frame, with the name of the frame");
    settings_begun(REDDO2D_FORMAT_PSD);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    s_settings.encoding = REDDO2D_ENCODING_RAW;
    s_settings.bones = 1u;
    s_settings.has_background = 1u;
    s_settings.background = 0xff00ff00u;
    cli_check((drawn("pose.psd", REDDO2D_NONE) == REDDO2D_READ) && (file_read("pose.psd") != 0ULL) &&
                  (s_file[42] == 0xffu) && (s_file[43] == 0xfdu) &&
                  (counted("\x0a"
                           "background",
                           11u) == 1u) &&
                  (counted("\x0a"
                           "root.box.a",
                           11u) == 1u) &&
                  (counted("\x05"
                           "bones",
                           6u) == 1u),
              "a PSD of the pose has a layer for each attachment, over the background and under the bones");
    s_settings.output_type = REDDO2D_OUTPUT_FRAME;
    cli_check((drawn("flat.psd", REDDO2D_NONE) == REDDO2D_READ) && (file_read("flat.psd") != 0ULL) &&
                  (s_file[43] == 0xffu) && (counted("8BIMnorm", 8u) == 1u),
              "a PSD of one frame has one layer");
}

// A skeleton whose one attachment is the image `pair` of a black pixel beside a white one, at 8 by 8. The first text
// has a region, and the second one a mesh with a turn
static const char s_region[] = "skeleton soft\nx -8\ny -8\nsize 16 16\nimages pair\nbone root\n"
                               "slot root.a attachment pair\nskin default\n"
                               "attachment root.a.pair region path pair width 8 height 8\nend\n";
static const char s_mesh[] = "skeleton soft\nx -8\ny -8\nsize 16 16\nimages pair\nbone root rotation 10\n"
                             "slot root.a attachment pair\nskin default\n"
                             "attachment root.a.pair mesh path pair\nuvs 0 0 1 0 1 1 0 1\ntriangles 0 1 2 0 2 3\n"
                             "vertices -20 -20 20 -20 20 20 -20 20\nend\nend\n";

// The pose of `text` drawn as a PNG with the Smoothing `smoothing` and the samples `msaa`: 1 where it reads back
static int smoothed(const char *text, double smoothing, double msaa)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.export_type = REDDO2D_EXPORT_POSE;
    s_settings.smoothing = smoothing;
    s_settings.msaa = msaa;
    char path[PATH_MAX_LEN];
    path_of("smooth.png", path);
    // the text is a short one of the check
    const unsigned int length = (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
    const unsigned int answer =
        EMBED_CALL(reddo2d_export.rendered, Reddo2dExportCfg, .text = text, .length = length, .folder = s_root,
                   .out = path, .settings_read = &s_settings, .skin = REDDO2D_NONE, .sheet = &s_sheet,
                   .owner = g_view_owner, .line_out = &s_line, .step_out = &s_step);
    return (answer == REDDO2D_READ) && (file_read("smooth.png") != 0ULL) &&
           (EMBED_CALL(formats_png.read, PngCfg, .bytes = s_file, .size = s_size, .raster = &s_raster,
                       .capacity = CHECK_PIXELS, .width_max = 64u, .height_max = 64u,
                       .owner = g_view_owner) == PNG_READ);
}

// the pixels of the last PNG that have a part of an alpha
static unsigned int softened(void)
{
    unsigned int count = 0u;
    for (unsigned int at = 0u; at < (s_raster.width * s_raster.height); at += 1u)
    {
        const unsigned int alpha = ALPHA_OF(s_pixels[at]);
        count += ((alpha != 0u) && (alpha != 255u)) ? 1u : 0u;
    }
    return count;
}

// Smoothing reaches the images of the regions, and Multisample AA reaches the edges of the meshes
static void smoothing_checked(void)
{
    static Color s_pair[2] = {0xff000000u, 0xffffffffu};
    const Raster pair = {.width = 2u, .height = 1u, .pixels = s_pair};
    char path[PATH_MAX_LEN];
    path_of("pair/pair.png", path);
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png.written, Reddo2dPngCfg, .width = 2u, .height = 1u, .raster = &pair, .out = s_file,
                     .room = EMBED_SIZEOF(s_file), .size_out = &size, .owner = g_view_owner);
    (void)platform_file_written(path, s_file, size);
    const int sharp = smoothed(s_region, 0.0, 0.0) && (pixel(3u, 4u) == 0xff000000u) && (pixel(4u, 4u) == 0xffffffffu);
    const int half = smoothed(s_region, 5.0, 0.0) && (RED_OF(pixel(3u, 4u)) == 48u);
    const int whole = smoothed(s_region, 10.0, 0.0) && (RED_OF(pixel(3u, 4u)) == 96u);
    const int cubic = smoothed(s_region, 11.0, 0.0) && (RED_OF(pixel(3u, 4u)) == 88u);
    cli_check(sharp && half && whole && cubic, "Smoothing goes from sharp pixels through the mix to the cubic");
    const int none = smoothed(s_mesh, 10.0, 0.0) && (softened() == 0u);
    const int four = smoothed(s_mesh, 10.0, 4.0) && (softened() > 40u);
    const Color middle = pixel(s_raster.width / 2u, s_raster.height / 2u);
    const int most = smoothed(s_mesh, 10.0, 16.0) && (softened() > 60u);
    cli_check(none && four && most && (pixel(s_raster.width / 2u, s_raster.height / 2u) == middle),
              "Multisample AA softens the edges of a mesh, and leaves the colors inside it");
}

// The bytes of a PNG go down as Compression goes up, and each one reads back to the same pixels
static void compression_checked(void)
{
    unsigned long long bytes[3] = {0ULL, 0ULL, 0ULL};
    static const double s_levels[3] = {0.0, 1.0, 9.0};
    int whole = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        settings_begun(REDDO2D_FORMAT_PNG);
        s_settings.export_type = REDDO2D_EXPORT_POSE;
        s_settings.scale = 400.0;
        s_settings.compression = s_levels[at];
        whole = whole && (drawn("level.png", REDDO2D_NONE) == REDDO2D_READ) && png_is("level.png", 40u, 40u) &&
                (pixel(20u, 20u) == CHECK_RED);
        bytes[at] = s_size;
    }
    cli_check(whole && (bytes[0] > (40ULL * 40ULL * 4ULL)) && (bytes[1] < bytes[0]) && (bytes[2] <= bytes[1]),
              "Compression 0 packs nothing, and a higher one gives fewer bytes");
}

static void refused_checked(void)
{
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.animation_type = REDDO2D_EXPORT_SINGLE;
    (void)EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = s_settings.animation, .src = "gone",
                     .cap = REDDO2D_CHAIN_BYTES);
    cli_check(drawn("gone/", REDDO2D_NONE) == REDDO2D_NAME_UNKNOWN,
              "an animation that the skeleton does not have refuses");
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.range[0] = 40.0;
    cli_check(drawn("gone/", REDDO2D_NONE) == REDDO2D_RANGE, "a range past the animation refuses");
    settings_begun(REDDO2D_FORMAT_PNG);
    s_settings.scale = 1.0e6;
    cli_check(drawn("gone/", REDDO2D_NONE) == REDDO2D_TOO_LARGE, "an image past the most of a side refuses");
    settings_begun(REDDO2D_FORMAT_JSON);
    cli_check(drawn("gone/", REDDO2D_NONE) == REDDO2D_UNKNOWN, "the data formats do not draw");
}

int program_main(int word_count, char **words)
{
    static const char *const s_folders[] = {"png",  "bounds", "range",  "skins",   "each",  "jpeg",
                                            "pair", "gone",   "packed", "preview", "partly"};
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("export_render", s_root);
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_folders) / EMBED_SIZEOF(s_folders[0])); at += 1u)
    {
        char path[PATH_MAX_LEN];
        path_of(s_folders[at], path);
        (void)platform_folder_made(path);
    }
    frames_checked();
    partly_checked();
    packed_checked();
    previewed_checked();
    sizes_checked();
    colors_checked();
    overlay_checked();
    moving_checked();
    layers_checked();
    compression_checked();
    smoothing_checked();
    refused_checked();
    return cli_on_check();
}
