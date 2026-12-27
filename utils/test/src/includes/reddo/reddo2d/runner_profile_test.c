// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_profile_test.c: the check of the counts of the profile of a frame. The check writes two atlases and a map into
// a folder, and draws a game over them.
//
// A sprite, an atlas and a layer of tiles count where the frame draws them, and an instance outside the view does not
// count. Two instances of one sprite count one time. The textures of the lights count for each group of layers with
// the same lights, where a layer of the group draws
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/runner.h"
#include "../../../ui/cli/cli_check.h"

// the view of the game in pixels, at the scale 1
#define VIEW_WIDTH 8u
#define VIEW_HEIGHT 4u

#define PAGE_RED 0xffff0000u

static char s_root[PATH_MAX_LEN];
static Reddo2dRunner s_runner;
static Reddo2dProfile s_profile;
static unsigned char s_png[4096];

// the head of each game of the check. Its atlas `a` has two sprites, and its atlas `b` has one
static const char s_head[] = "game profile\nview 8 4\natlas a a.atlas\natlas b b.atlas\nmap one one.tmx\n";

// the objects and the instances of a game with no light: two heroes in the view and one crate outside it
static const char s_dark[] = "object hero sprite_index a.hero\nobject crate sprite_index b.crate\n"
                             "instance hero 2 3\ninstance hero 5 3\ninstance crate 14 7\n";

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
    (void)platform_file_written(path, text, EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = 4096u));
}

// The atlases, their pages of 2 by 2 red pixels, and the map. The layer `back` has a tile in the view. The layer `away`
// has its one tile outside it
static void files_written(void)
{
    Color pixels[4] = {PAGE_RED, PAGE_RED, PAGE_RED, PAGE_RED};
    const Raster raster = {2u, 2u, pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = 2u, .height = 2u, .raster = &raster, .out = s_png,
                     .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of("a.png", path);
    (void)platform_file_written(path, s_png, size);
    path_of("b.png", path);
    (void)platform_file_written(path, s_png, size);
    text_written("a.atlas", "a.png\nsize: 2, 2\nhero\n  bounds: 0, 0, 2, 2\n  pivot: 0, 2\n"
                            "coin\n  bounds: 0, 0, 1, 1\n");
    text_written("b.atlas", "b.png\nsize: 2, 2\ncrate\n  bounds: 0, 0, 2, 2\n  pivot: 0, 2\n");
    text_written("one.tmx", "<map orientation=\"orthogonal\" width=\"8\" height=\"4\" tilewidth=\"2\" "
                            "tileheight=\"2\">\n"
                            " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"2\" tileheight=\"2\" tilecount=\"1\" "
                            "columns=\"1\">\n"
                            "  <image source=\"a.png\" width=\"2\" height=\"2\"/>\n"
                            " </tileset>\n"
                            " <layer name=\"back\" width=\"8\" height=\"4\"><data encoding=\"csv\">"
                            "1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0</data></layer>\n"
                            " <layer name=\"away\" width=\"8\" height=\"4\"><data encoding=\"csv\">"
                            "0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1</data></layer>\n"
                            "</map>\n");
}

// the runner begun on the game of the head and `lines`. 1, or 0 for a refusal, which fails the check
static int begun(const char *lines)
{
    static char text[2048];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, s_head);
    mmgr_line_put(&line, lines);
    (void)mmgr_line_finish(&line);
    text_written("profile.game", text);
    char path[PATH_MAX_LEN];
    path_of("profile.game", path);
    const char *refused = "";
    unsigned int at = 0u;
    const int began = EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = path,
                                 .owner = g_view_owner, .width = VIEW_WIDTH, .height = VIEW_HEIGHT, .width_max = ~0u,
                                 .height_max = ~0u, .path_out = &refused, .line_out = &at) == REDDO2D_READ;
    cli_check(began, "the game begins");
    if (began)
    {
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    }
    return began;
}

// a frame of the runner drawn into the profile of the check
static void drawn(void)
{
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    s_profile = (Reddo2dProfile){.ns = {0ULL}, .count = {0u}};
    s_runner.profile = &s_profile;
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner,
               .clip = {0, 0, (int)VIEW_WIDTH, (int)VIEW_HEIGHT}, .whole = 1u, .box_out = &box, .made_out = &made);
    s_runner.profile = EMBED_NULL;
}

static void ended(void)
{
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// the instance at the row `row` put at `x`, `y` of the room, in whole pixels
static void instance_put(unsigned int row, embed_i32 x, embed_i32 y)
{
    s_runner.world.x[row] = REDDO2D_FIXED(x);
    s_runner.world.xprevious[row] = REDDO2D_FIXED(x);
    s_runner.world.y[row] = REDDO2D_FIXED(y);
    s_runner.world.yprevious[row] = REDDO2D_FIXED(y);
}

// the counts of the sprites, the atlases and the tilemaps
static void sprites_checked(void)
{
    if (!begun(s_dark))
    {
        return;
    }
    const unsigned int *const count = s_profile.count;
    drawn();
    cli_check((count[REDDO2D_PROFILE_SPRITES] == 3u) && (count[REDDO2D_PROFILE_ATLASES] == 2u),
              "each sprite and each atlas that the game loads counts, drawn or not");
    cli_check((count[REDDO2D_PROFILE_SPRITES_RENDERED] == 1u) && (count[REDDO2D_PROFILE_ATLASES_RENDERED] == 1u),
              "two instances of one sprite count one time, and an instance outside the view does not count");
    cli_check(count[REDDO2D_PROFILE_TILEMAPS_RENDERED] == 1u,
              "a layer whose tiles are all outside the view is no count");
    cli_check((count[REDDO2D_PROFILE_NORMAL_TEXTURES] == 0u) && (count[REDDO2D_PROFILE_LIGHT_TEXTURES] == 0u) &&
                  (count[REDDO2D_PROFILE_SHADOW_TEXTURES] == 0u),
              "a game with no light has no texture of a light");
    instance_put(2u, 4, 3);
    drawn();
    cli_check((count[REDDO2D_PROFILE_SPRITES_RENDERED] == 2u) && (count[REDDO2D_PROFILE_ATLASES_RENDERED] == 2u),
              "the crate in the view counts with its atlas");
    s_runner.world.image_xscale[2] = REDDO2D_FIXED(2);
    drawn();
    cli_check(count[REDDO2D_PROFILE_SPRITES_RENDERED] == 2u, "a crate with a scale counts as it did");
    instance_put(2u, 14, 7);
    drawn();
    cli_check(count[REDDO2D_PROFILE_SPRITES_RENDERED] == 1u, "a crate with a scale outside the view does not count");
    instance_put(0u, -20, 3);
    instance_put(1u, 5, 30);
    drawn();
    cli_check((count[REDDO2D_PROFILE_SPRITES_RENDERED] == 0u) && (count[REDDO2D_PROFILE_ATLASES_RENDERED] == 0u) &&
                  (count[REDDO2D_PROFILE_SPRITES] == 3u),
              "with each instance outside the view the frame draws no sprite and no atlas");
    ended();
}

// The counts of the textures of a lit game. The light `torch` of a hero in the view has the keys `keys`, and a global
// light goes on each layer. The answer is 1 where the counts are `normals`, `lights` and `shadows`, else 0
static int textures_are(const char *keys, unsigned int normals, unsigned int lights, unsigned int shadows)
{
    static char text[1024];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "light sun global intensity 0.5\nlight torch spot outer_radius 8 ");
    mmgr_line_put(&line, keys);
    mmgr_line_put(&line, "\nobject hero sprite_index a.hero light torch\ninstance hero 2 3\n");
    (void)mmgr_line_finish(&line);
    if (!begun(text))
    {
        return 0;
    }
    drawn();
    const unsigned int *const count = s_profile.count;
    const int same = (count[REDDO2D_PROFILE_NORMAL_TEXTURES] == normals) &&
                     (count[REDDO2D_PROFILE_LIGHT_TEXTURES] == lights) &&
                     (count[REDDO2D_PROFILE_SHADOW_TEXTURES] == shadows);
    ended();
    return same;
}

// the textures of the groups of layers. The near layer and the layer of the instances draw, and the other two are empty
static void textures_checked(void)
{
    cli_check(textures_are("layers instances", 0u, 2u, 1u),
              "a spot on one of two layers parts them, and each has a light texture");
    cli_check(textures_are("layers near,instances", 0u, 1u, 1u),
              "two layers with the same lights are one group with one light texture");
    cli_check(textures_are("layers near,instances blend_style 1", 0u, 2u, 1u),
              "a group has a light texture for each blend style in use");
    cli_check(textures_are("layers near,instances normals accurate", 1u, 1u, 1u),
              "a group with a light that reads normals has one normal texture");
    cli_check(textures_are("layers near,instances shadows false", 0u, 1u, 0u),
              "a light with no shadows has no shadow texture");
    cli_check(textures_are("layers near,instances shadows false volume 1", 0u, 1u, 0u),
              "and so has a volumetric light with no shadows");
    cli_check(textures_are("layers front", 0u, 1u, 0u), "a light on an empty layer has no texture");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("runner_profile_tree", s_root);
    files_written();
    sprites_checked();
    textures_checked();
    return cli_on_check();
}
