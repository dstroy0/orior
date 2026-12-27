// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// play_test.c: the check of the play of a game from its files. The check writes a game, an atlas with its PNG page, a
// skeleton, and a map in a folder. It also writes a tileset of its own file with its PNG. The play reads each file,
// bakes the skeleton, and reads each image once with its colors multiplied by their alpha. Then the compositor takes
// each image, and the drawn set comes again at the scale 2 and at the scale 1.
//
// The normal map and the mask of the image of a skeleton come with its bake, at the handles of its page. At a
// larger scale they come with the bake at that scale, and a page past those of the scale 1 names its own.
//
// A tileset with an SVG image paints it once at each scale. A sprite caster on an SVG page traces that page painted at
// the scale 1. The JSON or the binary of a skeleton of Spine imports, its atlas cuts into its art, then it bakes. Last,
// a file that is not there and a line that does not read each stop the play at the path and the line. A sound reads
// from its WAV file, and a sound that does not read stops the play at its path
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/play.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../ui/cli/cli_check.h"

// the colors of the pages of the check: red at half its alpha, gray, and red
#define CHECK_RED_HALF 0x80ff0000u
#define CHECK_GRAY 0xff808080u
#define CHECK_RED 0xffff0000u
// a normal to the right and one to the left, the flat normal, and a mask with an alpha below 255
#define CHECK_RIGHT 0xffff8080u
#define CHECK_LEFT 0xff018080u
#define CHECK_FLAT 0xff8080ffu
#define CHECK_MASK 0x40806020u

static char s_root[PATH_MAX_LEN];
static Reddo2dPlay s_play;
static Compositor s_compositor;
static unsigned char s_block[1u << 20u];
static Color s_pixels[64];
static unsigned char s_png[4096];

static const char s_game[] = "game play\n"
                             "view 32 24\n"
                             "atlas a a.atlas\n"
                             "atlas dot dot.skeleton\n"
                             "map one maps/one.tmx\n"
                             "object hero sprite_index a.hero\n"
                             "object ball sprite_index dot.dot.move\n";

static const char s_atlas[] = "a.png\nsize: 8, 4\nhero\n  bounds: 0, 0, 4, 4\n";

static const char s_skeleton[] = "skeleton dot\n"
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

static const char s_map[] =
    "<map orientation=\"orthogonal\" width=\"2\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" source=\"../tiles.tsx\"/>\n"
    " <layer name=\"ground\" width=\"2\" height=\"1\"><data encoding=\"csv\">1,1</data></layer>\n"
    "</map>\n";

// an isometric map with a solid tile in its layer, at the line 4
static const char s_isometric_map[] =
    "<map orientation=\"isometric\" width=\"2\" height=\"1\" tilewidth=\"8\" tileheight=\"8\">\n"
    " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\" columns=\"1\"><tile "
    "id=\"0\">\n"
    "  <properties><property name=\"solid\" type=\"bool\" value=\"true\"/></properties></tile></tileset>\n"
    " <layer name=\"ground\" width=\"2\" height=\"1\"><data encoding=\"csv\">1,1</data></layer>\n"
    "</map>\n";

static const char s_tileset[] = "<tileset name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">\n"
                                " <image source=\"tiles.png\" width=\"8\" height=\"8\"/>\n"
                                "</tileset>\n";

// the JSON of a skeleton of Spine: a square of side 8 on its root, which moves 4 to the right in one second
static const char s_spine[] =
    "{\"skeleton\":{\"spine\":\"4.2.11\",\"x\":-4,\"y\":-4,\"width\":8,\"height\":8,\"images\":\"./art/\"},\n"
    "\"bones\":[{\"name\":\"root\"}],\n"
    "\"slots\":[{\"name\":\"body\",\"bone\":\"root\",\"attachment\":\"square\"}],\n"
    "\"skins\":[{\"name\":\"default\",\"attachments\":{\"body\":{\"square\":{\"width\":8,\"height\":8}}}}],\n"
    "\"animations\":{\"move\":{\"bones\":{\"root\":{\"translate\":[{},{\"time\":1,\"x\":4}]}}}}}\n";

// that skeleton as a binary of Spine of version 4.2
static const unsigned char s_spine_binary[] = {
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x34, 0x2e, 0x32, 0x2e, 0x31, 0x31, 0xc0, 0x80, 0x00, 0x00,
    0xc0, 0x80, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00, 0x42, 0xc8, 0x00, 0x00, 0x01, 0x41, 0xf0,
    0x00, 0x00, 0x07, 0x2e, 0x2f, 0x61, 0x72, 0x74, 0x2f, 0x01, 0x01, 0x07, 0x73, 0x71, 0x75, 0x61, 0x72, 0x65, 0x01,
    0x05, 0x72, 0x6f, 0x6f, 0x74, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80,
    0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x9b, 0x9b, 0x9b, 0xff, 0x00, 0x01, 0x01, 0x05, 0x62, 0x6f, 0x64, 0x79, 0x00, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0xff, 0xff, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x41, 0x00, 0x00, 0x00, 0x41, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x01, 0x05, 0x6d, 0x6f, 0x76, 0x65, 0x01, 0x00, 0x01, 0x00, 0x01, 0x01, 0x02, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x3f, 0x80, 0x00, 0x00, 0x40, 0x80, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

// the length of a terminated text of the check
static unsigned int length_of(const char *text)
{
    return (unsigned int)EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u);
}

// the path `relative` of the folder of the check into `path`
static void path_of(const char *relative, char *path)
{
    VerbaLinea line = mmgr_line_over(path, PATH_MAX_LEN);
    mmgr_line_put(&line, s_root);
    mmgr_line_put(&line, "/");
    mmgr_line_put(&line, relative);
    (void)mmgr_line_finish(&line);
}

// the text `text` written to the file `relative` of the folder of the check
static void text_written(const char *relative, const char *text)
{
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, text, length_of(text));
}

// a PNG of `width` by `height` in `color` written to the file `relative` of the folder of the check
static void png_file_put(const char *relative, unsigned int width, unsigned int height, Color color)
{
    for (unsigned int at = 0u; at < width * height; at += 1u)
    {
        s_pixels[at] = color;
    }
    const Raster raster = {width, height, s_pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = width, .height = height, .raster = &raster,
                     .out = s_png, .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of(relative, path);
    (void)platform_file_written(path, s_png, size);
}

// the play of the game of the check made: the answer
static unsigned int play_of(void)
{
    char path[PATH_MAX_LEN];
    path_of("game.game", path);
    return EMBED_CALL(reddo2d_play.made, Reddo2dPlayCfg, .play = &s_play, .path = path, .owner = g_view_owner,
                      .scale = 1u);
}

// The drawn set of the play made at the scale 2, then at the scale 1 again. The PNG of a tileset takes each pixel as a
// square of side 2. A frame of an atlas doubles, and a frame of the skeleton bakes again at twice its size
static void scaled_checked(unsigned int tiles)
{
    const unsigned int last = s_play.scene.frames_count - 1u;
    const Reddo2dSceneFrame *const read = &s_play.scene.frames[0];
    const Reddo2dSceneFrame *const baked = &s_play.scene.frames[last];
    const unsigned int answer =
        EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &s_play, .scale = 2u, .owner = g_view_owner);
    const Reddo2dSceneFrame *const drawn = &s_play.scene.drawn_frames[last];
    cli_check((answer == REDDO2D_READ) && (s_play.scene.drawn_scale == 2u) && (s_play.drawn[tiles].width == 16u) &&
                  (s_play.drawn[tiles].pixels[(15u * 16u) + 15u] == CHECK_GRAY),
              "at the scale 2 the PNG of a tileset takes each pixel as a square of side 2");
    cli_check((s_play.scene.drawn_frames[0].width == (2u * read->width)) &&
                  (s_play.scene.drawn_frames[0].left == (2 * read->left)),
              "at the scale 2 a frame of an atlas doubles");
    cli_check((drawn->width + 1u >= 2u * baked->width) && (drawn->width <= (2u * baked->width) + 1u) &&
                  (s_play.drawn[drawn->image].pixels != s_play.images[baked->image].pixels),
              "at the scale 2 the skeleton bakes again at twice its size, onto a page of its own");
    const unsigned int again =
        EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &s_play, .scale = 1u, .owner = g_view_owner);
    cli_check((again == REDDO2D_READ) && (s_play.scene.drawn_scale == 1u) &&
                  (s_play.drawn[tiles].pixels == s_play.images[tiles].pixels) &&
                  (s_play.scene.drawn_frames[last].width == baked->width),
              "at the scale 1 again the drawn set is the set that the play read");
}

// whether the path of the refusal of the play ends in `end`
static int refused_at(const char *end)
{
    const embed_word length =
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = s_play.path, .cap = REDDO2D_MAP_PATH_BYTES);
    const embed_word end_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = 64u);
    return (length >= end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.path + length - end_length,
                                                 .other = end, .bytes = end_length) == 0);
}

// the image of the scene whose path ends in `end`, REDDO2D_NONE where none
static unsigned int image_of(const char *end)
{
    const embed_word end_length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = end, .cap = 64u);
    for (unsigned int image = 0u; image < s_play.scene.images_count; image += 1u)
    {
        const char *const path = s_play.scene.images[image].path;
        const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = REDDO2D_MAP_PATH_BYTES);
        if ((length >= end_length) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = path + length - end_length,
                                                  .other = end, .bytes = end_length) == 0))
        {
            return image;
        }
    }
    return REDDO2D_NONE;
}

static void made_checked(void)
{
    cli_check_folder("play_tree", s_root);
    char maps[PATH_MAX_LEN];
    path_of("maps", maps);
    (void)platform_folder_made(maps);
    text_written("game.game", s_game);
    text_written("a.atlas", s_atlas);
    text_written("dot.skeleton", s_skeleton);
    text_written("maps/one.tmx", s_map);
    text_written("tiles.tsx", s_tileset);
    png_file_put("a.png", 8u, 4u, CHECK_RED_HALF);
    png_file_put("tiles.png", 8u, 8u, CHECK_GRAY);
    cli_check(play_of() == REDDO2D_READ, "the play reads its game, its atlases, its skeleton and its map");
    cli_check((s_play.scene.sprites_count == 2u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.scene.sprites[1].name, .other = "dot.dot.move",
                              .bytes = 13u) == 0),
              "the bake of the skeleton gives its sprite, the atlas then the skeleton and its animation");
    const unsigned int page = image_of("a.png");
    const unsigned int tiles = image_of("tiles.png");
    cli_check((page != REDDO2D_NONE) && (s_play.images[page].pixels[0] == 0x80800000u),
              "a page whose colors do not hold their alpha takes the multiply by it");
    cli_check((tiles != REDDO2D_NONE) && (s_play.images[tiles].width == 8u) &&
                  (s_play.images[tiles].pixels[0] == CHECK_GRAY),
              "the image of a tileset of its own file reads from beside that file");
    cli_check((s_play.scene.bases == 3u) && (s_play.baked[1] == 1u),
              "the page of the bake is an image of the scene, with no file");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u};
    (void)EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                     .block = s_block, .bytes = EMBED_SIZEOF(s_block));
    const unsigned int shown = EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &s_play,
                                          .compositor = &s_compositor, .owner = g_view_owner);
    cli_check((shown == REDDO2D_READ) && (s_compositor.image[tiles].width == 8u) &&
                  (s_compositor.image[tiles].pixels == s_play.images[tiles].pixels),
              "the compositor takes each image at its handle");
    scaled_checked(tiles);
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
}

// A skeleton whose image `face` is 4 by 4 pixels, from the folder `faces`
static const char s_face_skeleton[] = "skeleton face\nx -4\ny -4\nsize 8 8\nfps 1\nimages faces\nbone root\n"
                                      "slot root.body attachment face\nskin default\n"
                                      "attachment root.body.face region width 4 height 4\n"
                                      "end\nanimation still\ntime 0\nend\n";
// a game of that skeleton and of a skeleton with no image
static const char s_face_game[] = "game play\nview 32 24\natlas dot dot.skeleton\natlas face face.skeleton\n"
                                  "object ball sprite_index dot.dot.move\nobject hero sprite_index face.face.still\n";

// A skeleton of two frames of 520 by 520 pixels. Both are on one page at the scale 1. At the scale 2 each takes a page
// of its own
static const char s_wide_skeleton[] = "skeleton wide\nx -260\ny -260\nsize 520 520\nfps 2\nimages faces\nbone root\n"
                                      "slot root.body attachment face\nskin default\n"
                                      "attachment root.body.face region width 520 height 520\n"
                                      "attachment root.body.twin region width 520 height 520\n"
                                      "end\nanimation move\ntime 0\nroot.body.attachment(face)\n"
                                      "time 0.5\nroot.body.attachment(twin)\n"
                                      "time 1\nroot.body.attachment(twin)\nend\n";

// the texel of `raster` at the middle of the rectangle of `frame`
static Color frame_texel(const Raster *raster, const Reddo2dSceneFrame *frame)
{
    const unsigned int column = frame->source_x + (frame->width / 2u);
    const unsigned int row = frame->source_y + (frame->height / 2u);
    return raster->pixels[((embed_word)row * raster->width) + column];
}

// the drawn companion `kind` of the page of the drawn frame `frame`, EMBED_NULL where it has none
static const Raster *drawn_companion(unsigned int kind, const Reddo2dSceneFrame *frame)
{
    const unsigned int companion = s_play.scene.companion[kind][frame->image];
    const Raster *const raster = (companion != REDDO2D_NONE) ? &s_play.drawn[companion] : EMBED_NULL;
    return ((raster != EMBED_NULL) && (raster->pixels != EMBED_NULL)) ? raster : EMBED_NULL;
}

// the drawn set of the play made again at the scale `scale`: the answer
static unsigned int scaled_to(unsigned int scale)
{
    return EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &s_play, .scale = scale, .owner = g_view_owner);
}

// The drawn companions of the skeleton of the image `face` at the scales 2 and 3, then at the scale 1 again. A bake at
// a larger scale gives them, at the size of its page and with the normals of the art
static void companions_scaled_checked(unsigned int page, unsigned int normals)
{
    const unsigned int hero = s_play.scene.first[1];
    const Reddo2dSceneFrame *const frame = &s_play.scene.drawn_frames[hero];
    const Raster *const drawn = &s_play.drawn[normals];
    for (unsigned int scale = 2u; scale < 4u; scale += 1u)
    {
        cli_check((scaled_to(scale) == REDDO2D_READ) && (frame->image == page) && (drawn->pixels != EMBED_NULL) &&
                      (drawn->width == s_play.drawn[page].width) && (drawn->height == s_play.drawn[page].height) &&
                      (s_play.scene.companion[REDDO2D_COMPANION_NORMALS][page] == normals) &&
                      (frame_texel(drawn, frame) == CHECK_RIGHT),
                  "a skeleton with a normal map bakes it again at the scale of the window");
        cli_check(drawn_companion(REDDO2D_COMPANION_MASK, frame) == EMBED_NULL, "its page has no mask at that scale");
    }
    cli_check((scaled_to(1u) == REDDO2D_READ) && (drawn->pixels != EMBED_NULL) &&
                  (drawn->pixels == s_play.images[normals].pixels),
              "at the scale 1 again the drawn normal map is the one that the play read");
}

// The normal map `face_n.png` beside `face.png` bakes with the image, and the play reads it at the handle of the normal
// map of its page. A mask does the same and keeps its four channels. A page of flat normals takes no cell, and neither
// does a page of a skeleton with no companion. The end of the play gives back each cell
static void companions_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("faces", path);
    (void)platform_folder_made(path);
    text_written("game.game", s_face_game);
    text_written("dot.skeleton", s_skeleton);
    text_written("face.skeleton", s_face_skeleton);
    png_file_put("faces/face.png", 4u, 4u, CHECK_GRAY);
    png_file_put("faces/face_n.png", 4u, 4u, CHECK_RIGHT);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    cli_check((play_of() == REDDO2D_READ) && (s_play.companions_count == 1u),
              "a play keeps the page of normals that a bake gives, and no page of masks");
    const unsigned int bases = s_play.scene.bases;
    const unsigned int page = s_play.scene.page_image[1][0];
    const unsigned int normals = page + bases;
    const unsigned int mask = page + (2u * bases);
    const Raster *const read = &s_play.images[normals];
    cli_check((read->pixels != EMBED_NULL) && (read->width == s_play.images[page].width) &&
                  (read->height == s_play.images[page].height) &&
                  (frame_texel(read, &s_play.scene.frames[s_play.scene.first[1]]) == CHECK_RIGHT),
              "the normal map of a baked page is an image of the size of the page, with the normals of the art");
    cli_check((s_play.images[mask].pixels == EMBED_NULL) &&
                  (s_play.images[s_play.scene.page_image[0][0] + bases].pixels == EMBED_NULL),
              "a page whose art has no mask has none, and a skeleton with no companion has no normals");
    const CompositorLimitsCfg limits = {64u, 64u, 64u, 4u, 8u, 64u, 1u, 64u, 64u};
    (void)EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                     .block = s_block, .bytes = EMBED_SIZEOF(s_block));
    (void)EMBED_CALL(reddo2d_play.shown, Reddo2dPlayCfg, .play = &s_play, .compositor = &s_compositor,
                     .owner = g_view_owner);
    cli_check((read->pixels != EMBED_NULL) && (s_compositor.image[normals].pixels == read->pixels),
              "the compositor takes the baked normal map at its handle");
    companions_scaled_checked(page, normals);
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    cli_check((s_play.companions_count == 0u) && (mmgr_owner_in_use(g_view_owner) == before),
              "the end of the play gives back each companion");
    png_file_put("faces/face_n.png", 4u, 4u, CHECK_FLAT);
    png_file_put("faces/face_m.png", 4u, 4u, CHECK_MASK);
    const unsigned int masked = play_of();
    cli_check((masked == REDDO2D_READ) && (s_play.companions_count == 1u) &&
                  (s_play.images[normals].pixels == EMBED_NULL) && (s_play.images[mask].pixels != EMBED_NULL) &&
                  (frame_texel(&s_play.images[mask], &s_play.scene.frames[s_play.scene.first[1]]) == CHECK_MASK),
              "a baked mask keeps its four channels, and a page of flat normals takes no cell");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    path_of("faces/face_n.png", path);
    (void)platform_file_removed(path);
    path_of("faces/face_m.png", path);
    (void)platform_file_removed(path);
    cli_check((play_of() == REDDO2D_READ) && (s_play.companions_count == 0u) &&
                  (s_play.images[mask].pixels == EMBED_NULL),
              "an art with no companion gives none");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of these plays goes back");
}

// A page past those of the scale 1 takes a handle past the images of the scene, and its normal map takes one more. A
// page with no normal map takes none more. At the scale 1 again no handle past the images names one. An atlas that a
// game names two times keeps no cell of its first bake
static void companion_pages_checked(void)
{
    text_written("game.game", "game play\nview 32 24\natlas wide wide.skeleton\n"
                              "object hero sprite_index wide.wide.move\n");
    text_written("wide.skeleton", s_wide_skeleton);
    png_file_put("faces/face_n.png", 4u, 4u, CHECK_RIGHT);
    png_file_put("faces/twin.png", 4u, 4u, CHECK_RED);
    png_file_put("faces/twin_n.png", 4u, 4u, CHECK_LEFT);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    const Color normal[2] = {CHECK_RIGHT, CHECK_LEFT};
    const Reddo2dScene *const scene = &s_play.scene;
    cli_check((play_of() == REDDO2D_READ) && (s_play.atlases[0].pages_count == 1u) && (scene->frames_count == 2u),
              "two frames of 520 pixels share a page at the scale 1");
    cli_check((scaled_to(2u) == REDDO2D_READ) && (s_play.drawn_count == (scene->images_count + 2u)) &&
                  (scene->drawn_frames[0].image != scene->drawn_frames[1].image),
              "at the scale 2 the second page takes a handle past the images, and so does its normal map");
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        const Reddo2dSceneFrame *const frame = &scene->drawn_frames[at];
        const Raster *const normals = drawn_companion(REDDO2D_COMPANION_NORMALS, frame);
        cli_check((normals != EMBED_NULL) && (normals->width == s_play.drawn[frame->image].width) &&
                      (normals->height == s_play.drawn[frame->image].height) &&
                      (frame_texel(normals, frame) == normal[at]) &&
                      (drawn_companion(REDDO2D_COMPANION_MASK, frame) == EMBED_NULL),
                  "each page names the normal map of its own frames");
    }
    const unsigned int past = scene->images_count;
    cli_check((scaled_to(1u) == REDDO2D_READ) && (s_play.drawn_count == past) &&
                  (scene->companion[REDDO2D_COMPANION_NORMALS][past] == REDDO2D_NONE),
              "at the scale 1 again no handle past the images names a normal map");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of("faces/twin_n.png", path);
    (void)platform_file_removed(path);
    cli_check((play_of() == REDDO2D_READ) && (scaled_to(2u) == REDDO2D_READ) &&
                  (drawn_companion(REDDO2D_COMPANION_NORMALS, &scene->drawn_frames[0]) != EMBED_NULL) &&
                  (drawn_companion(REDDO2D_COMPANION_NORMALS, &scene->drawn_frames[1]) == EMBED_NULL),
              "a page whose art has no normal map names none");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    text_written("game.game", "game play\nview 32 24\natlas one face.skeleton\natlas two face.skeleton\n"
                              "object hero sprite_index one.face.still\n");
    cli_check((play_of() == REDDO2D_READ) && (scaled_to(2u) == REDDO2D_READ) &&
                  (drawn_companion(REDDO2D_COMPANION_NORMALS, &scene->drawn_frames[0]) != EMBED_NULL),
              "a skeleton that two atlases name bakes at the scale 2");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of the drawn companions goes back");
    path_of("faces/face_n.png", path);
    (void)platform_file_removed(path);
}

// the atlases of a game that names one skeleton more times than a scene has images of files
#define CHECK_SHARED (REDDO2D_SCENE_BASES + 1u)

// A game that names one skeleton in CHECK_SHARED atlases. Each of them has the same page, and the scene has one image
// for them all. Thus the play keeps one normal map and one mask, and the page draws with both at each scale
static void companions_shared_checked(void)
{
    char game[2048];
    VerbaLinea line = mmgr_line_over(game, EMBED_SIZEOF(game));
    mmgr_line_put(&line, "game play\nview 32 24\n");
    for (unsigned int at = 0u; at < CHECK_SHARED; at += 1u)
    {
        mmgr_line_put(&line, "atlas face");
        mmgr_line_decimal(&line, at, 1u);
        mmgr_line_put(&line, " face.skeleton\n");
    }
    mmgr_line_put(&line, "object hero sprite_index face0.face.still\n");
    cli_check(mmgr_line_finish(&line) != 0u, "the text of the game fits the check");
    text_written("game.game", game);
    png_file_put("faces/face_n.png", 4u, 4u, CHECK_RIGHT);
    png_file_put("faces/face_m.png", 4u, 4u, CHECK_MASK);
    const embed_word before = mmgr_owner_in_use(g_view_owner);
    const unsigned int made = play_of();
    cli_check((made == REDDO2D_READ) && (s_play.scene.bases == 1u) && (s_play.companions_count == 2u),
              "a skeleton that many atlases name gives its normal map and its mask once");
    for (unsigned int scale = 1u; (made == REDDO2D_READ) && (scale < 3u); scale += 1u)
    {
        const unsigned int answer = scaled_to(scale);
        const Reddo2dSceneFrame *const frame = &s_play.scene.drawn_frames[0];
        const Raster *const normals = drawn_companion(REDDO2D_COMPANION_NORMALS, frame);
        const Raster *const mask = drawn_companion(REDDO2D_COMPANION_MASK, frame);
        cli_check((answer == REDDO2D_READ) && (normals != EMBED_NULL) && (mask != EMBED_NULL) &&
                      (frame_texel(normals, frame) == CHECK_RIGHT) && (frame_texel(mask, frame) == CHECK_MASK),
                  "the page of these atlases draws with its normal map and its mask at each scale");
    }
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    cli_check(mmgr_owner_in_use(g_view_owner) == before, "each cell of the shared skeleton goes back");
    char path[PATH_MAX_LEN];
    path_of("faces/face_n.png", path);
    (void)platform_file_removed(path);
    path_of("faces/face_m.png", path);
    (void)platform_file_removed(path);
}

// A tileset whose image is an SVG file paints the file once at its own size, with its colors multiplied by their
// alpha. An SVG with no size stops the play at its path
static void painted_checked(void)
{
    text_written("game.game", s_game);
    text_written("a.atlas", s_atlas);
    text_written("tiles.tsx", "<tileset name=\"t\" tilewidth=\"8\" tileheight=\"8\" tilecount=\"1\" columns=\"1\">\n"
                              " <image source=\"tiles.svg\" width=\"8\" height=\"8\"/>\n"
                              "</tileset>\n");
    text_written("tiles.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"8\">\n"
                              " <rect x=\"0\" y=\"0\" width=\"4\" height=\"8\" fill=\"#808080\"/>\n"
                              "</svg>\n");
    const unsigned int answer = play_of();
    const unsigned int tiles = image_of("tiles.svg");
    cli_check((answer == REDDO2D_READ) && (tiles != REDDO2D_NONE) && (s_play.drawn[tiles].width == 8u) &&
                  (s_play.drawn[tiles].height == 8u) && (s_play.drawn[tiles].pixels[0] == CHECK_GRAY) &&
                  (s_play.drawn[tiles].pixels[7] == 0u),
              "the SVG image of a tileset paints once at its own size, clear where it draws nothing");
    const unsigned int scaled =
        EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &s_play, .scale = 3u, .owner = g_view_owner);
    cli_check((scaled == REDDO2D_READ) && (s_play.drawn[tiles].width == 24u) &&
                  (s_play.drawn[tiles].pixels[11u] == CHECK_GRAY) && (s_play.drawn[tiles].pixels[12u] == 0u),
              "at the scale 3 the SVG paints again at three times its size");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    text_written("tiles.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"0\" height=\"8\"/>\n");
    cli_check((play_of() == REDDO2D_RANGE) && refused_at("tiles.svg"), "an SVG image with no size stops the play");
}

// Whether each corner of the outline of the first frame of the first sprite is a corner of the square of side 4 at the
// origin. The outline is at the alpha cutoff of the object `object`
static int square_outlined(unsigned int object)
{
    const Reddo2dScene *const scene = &s_play.scene;
    const Reddo2dSceneOutline *const outline =
        (scene->outlines != EMBED_NULL)
            ? &scene->outlines[(scene->caster_cutoff[object] * scene->frames_count) + scene->first[0]]
            : EMBED_NULL;
    int square = (outline != EMBED_NULL) && (outline->count == 4u);
    for (unsigned int point = 0u; square && (point < 4u); point += 1u)
    {
        const embed_i32 *const corner = scene->outline_points[outline->first + point];
        square = ((corner[0] == 0) || (corner[0] == 4)) && ((corner[1] == 0) || (corner[1] == 4));
    }
    return square;
}

// A sprite caster whose page is an SVG traces the page painted at the scale 1. At the scale 1 the drawn page is that
// paint, and at the scale 2 the page paints again
static void svg_outlined_checked(void)
{
    text_written("game.game", "game play\nview 32 24\natlas s s.atlas\n"
                              "object hero sprite_index s.hero shadow_caster sprite_renderer\n");
    text_written("s.atlas", "s.svg\nsize: 8, 4\nhero\n  bounds: 0, 0, 4, 4\n");
    text_written("s.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"8\" height=\"4\">\n"
                          " <rect x=\"0\" y=\"0\" width=\"4\" height=\"4\" fill=\"#808080\"/>\n"
                          "</svg>\n");
    const unsigned int answer = play_of();
    const unsigned int hero =
        REDDO2D_GAME_INDEX(EMBED_CALL(reddo2d_game.found, Reddo2dGameCfg, .game_read = &s_play.game, .name = "hero"));
    const unsigned int page = image_of("s.svg");
    cli_check((answer == REDDO2D_READ) && (page != REDDO2D_NONE) && (s_play.images[page].width == 8u) &&
                  (s_play.images[page].pixels[0] == CHECK_GRAY) && (s_play.images[page].pixels[4] == 0u),
              "the SVG page of a sprite caster paints once at the scale 1");
    cli_check((answer == REDDO2D_READ) && square_outlined(hero),
              "a sprite caster on an SVG page traces the outline of its frame");
    cli_check((answer == REDDO2D_READ) && (s_play.drawn[page].pixels == s_play.images[page].pixels),
              "at the scale 1 the drawn SVG page is the paint at the scale 1");
    const unsigned int scaled =
        EMBED_CALL(reddo2d_play.scaled, Reddo2dPlayCfg, .play = &s_play, .scale = 2u, .owner = g_view_owner);
    cli_check((scaled == REDDO2D_READ) && (s_play.drawn[page].width == 16u) &&
                  (s_play.drawn[page].pixels != s_play.images[page].pixels) && square_outlined(hero),
              "at the scale 2 the SVG page paints again, and the outline stays");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
}

// The JSON of a skeleton of Spine imports as the play reads it. The atlas beside it cuts into the folder of its art,
// and then the skeleton bakes as a skeleton does. Its sprite takes the name of the file. A JSON that does not import
// stops the play at its path and at its line in the JSON. An atlas whose page is not there stops the play at that page
static void spine_checked(void)
{
    char art[PATH_MAX_LEN];
    path_of("art", art);
    (void)platform_folder_made(art);
    char square[PATH_MAX_LEN];
    path_of("art/square.png", square);
    (void)platform_file_removed(square);
    png_file_put("hero.png", 8u, 8u, CHECK_GRAY);
    text_written("hero.atlas", "hero.png\nsize: 8, 8\nsquare\n  bounds: 0, 0, 8, 8\n");
    text_written("hero.json", s_spine);
    text_written("game.game", "game play\nview 32 24\natlas hero hero.json\n"
                              "object runner sprite_index hero.hero.move\n");
    const unsigned int answer = play_of();
    unsigned long long size = 0ULL;
    cli_check((answer == REDDO2D_READ) && (s_play.baked[0u] == 1u) && platform_file_size(square, &size) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.scene.sprites[0u].name, .other = "hero.hero.move",
                              .bytes = 15u) == 0),
              "the JSON of a skeleton of Spine imports as the play reads it, its atlas cuts into the folder of its "
              "art, and it bakes as a skeleton does");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    text_written("hero.atlas", "gone.png\nsize: 8, 8\nsquare\n  bounds: 0, 0, 8, 8\n");
    cli_check((play_of() == REDDO2D_NAME_UNKNOWN) && refused_at("gone.png"),
              "an atlas beside the JSON whose page is not there stops the play at that page");
    text_written("hero.json", "{\"skeleton\":{\"spine\":\"3.8.99\"},\n\"bones\":[{\"name\":\"root\"},\n"
                              "{\"name\":\"arm\",\"parent\":\"hand\"}]}\n");
    cli_check((play_of() == REDDO2D_NAME_UNKNOWN) && refused_at("hero.json") && (s_play.line == 3u),
              "a skeleton of Spine that does not import stops the play at its path and its line in the JSON");
}

// A JSON of version 3.7 with no box and no folder of images, with two atlases beside it. The play takes the box of the
// setup pose. The atlas that has the image of the skeleton cuts into ./images/, as in an import of r2d
static void spine_beside_checked(void)
{
    char folder[PATH_MAX_LEN];
    path_of("beside", folder);
    (void)platform_folder_made(folder);
    png_file_put("beside/a.png", 8u, 8u, CHECK_GRAY);
    text_written("beside/a.atlas", "a.png\nsize: 8, 8\nsquare\n  bounds: 0, 0, 8, 8\n");
    text_written("beside/b.atlas", "b.png\nsize: 8, 8\nother\n  bounds: 0, 0, 8, 8\n");
    text_written("beside/hero.json",
                 "{\"skeleton\":{\"spine\":\"3.7.94\"},\n\"bones\":[{\"name\":\"root\"}],\n"
                 "\"slots\":[{\"name\":\"body\",\"bone\":\"root\",\"attachment\":\"square\"}],\n"
                 "\"skins\":{\"default\":{\"body\":{\"square\":{\"width\":8,\"height\":8}}}},\n"
                 "\"animations\":{\"move\":{\"bones\":{\"root\":{\"translate\":[{},{\"time\":1,\"x\":4}]}}}}}\n");
    text_written("game.game", "game play\nview 32 24\natlas hero beside/hero.json\n"
                              "object runner sprite_index hero.hero.move\n");
    const unsigned int answer = play_of();
    cli_check(answer == REDDO2D_READ, "a skeleton of Spine with no box and with two atlases beside it plays");
    const Reddo2dSceneFrame *const frame = (answer == REDDO2D_READ) ? &s_play.scene.frames[0] : EMBED_NULL;
    const Raster *const page = (frame != EMBED_NULL) ? &s_play.images[frame->image] : EMBED_NULL;
    cli_check((frame != EMBED_NULL) && (frame->width >= 8u) && (frame->height >= 8u) && (frame->left <= -4) &&
                  (frame->top <= -4) &&
                  (page->pixels[((frame->source_y + (frame->height / 2u)) * page->width) + frame->source_x + 4u] ==
                   CHECK_GRAY),
              "its frame has the box of its setup pose and the image of the atlas that has it");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
}

// The binary of a skeleton of Spine imports and bakes as its JSON does. A binary that ends too early stops the play at
// its path, with no line
static void spine_binary_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("art/square.png", path);
    (void)platform_file_removed(path);
    text_written("hero.atlas", "hero.png\nsize: 8, 8\nsquare\n  bounds: 0, 0, 8, 8\n");
    text_written("game.game", "game play\nview 32 24\natlas hero hero.skel\n"
                              "object runner sprite_index hero.hero.move\n");
    char binary[PATH_MAX_LEN];
    path_of("hero.skel", binary);
    (void)platform_file_written(binary, s_spine_binary, EMBED_SIZEOF(s_spine_binary));
    const unsigned int answer = play_of();
    unsigned long long size = 0ULL;
    cli_check((answer == REDDO2D_READ) && (s_play.baked[0u] == 1u) && platform_file_size(path, &size) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = s_play.scene.sprites[0u].name, .other = "hero.hero.move",
                              .bytes = 15u) == 0),
              "the binary of a skeleton of Spine imports and bakes as its JSON does");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    (void)platform_file_written(binary, s_spine_binary, EMBED_SIZEOF(s_spine_binary) / 2u);
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("hero.skel") && (s_play.line == 0u),
              "a binary of Spine that ends too early stops the play at its path");
}

static void refusals_checked(void)
{
    text_written("game.game", "game play\nview 32 24\natlas a gone.atlas\n");
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("gone.atlas") && (s_play.line == 0u),
              "an atlas that is not there stops the play at its path");
    text_written("game.game", "game play\nview 32 24\natlas a a.atlas\n");
    text_written("a.atlas", "a.png\nsize: 8, 4\nhero\n  bounds: 0, 0\n");
    cli_check((play_of() == REDDO2D_WORD_COUNT) && refused_at("a.atlas") && (s_play.line == 4u),
              "a line of an atlas that does not read stops the play at its path and its line");
    text_written("a.atlas", "gone.png\nsize: 8, 4\nhero\n  bounds: 0, 0, 4, 4\n");
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("gone.png"),
              "a page that is not there stops the play at its path");
    text_written("game.game", "game play\nview 32 24\nobject hero\nobject hero\n");
    cli_check((play_of() == REDDO2D_TWICE) && refused_at("game.game") && (s_play.line == 4u),
              "a line of the game that does not read stops the play at its line");
    text_written("game.game", "game play\nview 32 24\nmap one maps/one.tmx\n");
    text_written("maps/one.tmx", s_isometric_map);
    cli_check((play_of() == REDDO2D_UNKNOWN) && refused_at("one.tmx") && (s_play.line == 4u),
              "a solid tile on an isometric map stops the play at the path of the map and the line of its layer");
}

// A WAV file of PCM in 16 bits, one channel at 48000 frames a second, with the samples 100, -100 and 7
static const unsigned char s_wave[] = {'R', 'I', 'F', 'F',  42u, 0u,   0u, 0u,   'W',  'A', 'V', 'E',  'f',
                                       'm', 't', ' ', 16u,  0u,  0u,   0u, 1u,   0u,   1u,  0u,  0x80, 0xbb,
                                       0u,  0u,  0u,  0x77, 1u,  0u,   2u, 0u,   16u,  0u,  'd', 'a',  't',
                                       'a', 6u,  0u,  0u,   0u,  100u, 0u, 0x9c, 0xff, 7u,  0u};

// Each sound of the game reads from its WAV file into frames of two channels at 48000 a second. A file that is not a
// WAV file, and a file that is not there, each stop the play at its path
static void sounds_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("hit.wav", path);
    (void)platform_file_written(path, s_wave, EMBED_SIZEOF(s_wave));
    text_written("game.game", "game play\nview 32 24\nsound hit hit.wav\n");
    const unsigned int answer = play_of();
    const embed_i16 *const frames = s_play.sounds[0].frames;
    cli_check((answer == REDDO2D_READ) && (s_play.sounds_read == 1u) && (s_play.sounds[0].count == 3u) &&
                  (frames[0] == 100) && (frames[1] == 100) && (frames[2] == -100) && (frames[5] == 7),
              "a sound reads into frames of two channels, its one channel in both");
    EMBED_CALL(reddo2d_play.ended, Reddo2dPlayCfg, .play = &s_play, .owner = g_view_owner);
    cli_check((s_play.sounds_read == 0u) && (s_play.sound_cells[0] == EMBED_NULL),
              "the end of the play gives back each sound");
    text_written("hit.wav", "not a sound\n");
    cli_check((play_of() == REDDO2D_SOUND_FORMAT) && refused_at("hit.wav"),
              "a sound that is not a WAV file stops the play at its path");
    text_written("game.game", "game play\nview 32 24\nsound hit gone.wav\n");
    cli_check((play_of() == REDDO2D_UNREAD) && refused_at("gone.wav"),
              "a sound that is not there stops the play at its path");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    made_checked();
    companions_checked();
    companion_pages_checked();
    companions_shared_checked();
    painted_checked();
    svg_outlined_checked();
    spine_checked();
    spine_beside_checked();
    spine_binary_checked();
    refusals_checked();
    sounds_checked();
    return cli_on_check();
}
