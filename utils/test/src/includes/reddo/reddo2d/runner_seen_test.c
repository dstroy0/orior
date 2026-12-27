// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_seen_test.c: the check of a runner that shows the view of an editor in place of the view of its game. The
// check writes a game with a room larger than its view into a folder, and draws it with each view.
//
// Each thing of the game has the same pixels in both views, moved by the way from one view to the other. The view of
// the editor also shows an instance outside the view of the game. The lights example draws with both views. Last, the
// runner takes room for the light of each set of rendering layers that its game names
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/runner.h"
#include "../../../ui/cli/cli_check.h"

// the scale of the window, and the view of the game in the pixels of the window
#define SEEN_SCALE 8u
#define SEEN_WIDTH (8u * SEEN_SCALE)
#define SEEN_HEIGHT (4u * SEEN_SCALE)

#define SEEN_RED 0xffff0000u
#define SEEN_CLEAR 0xff000000u

// the pixels of the largest frame that the check keeps
#define SEEN_KEPT (320u * 180u)

// the ground of an editor
#define PAGE_GROUND 0xff102030u

// The most that a channel of a lit pixel differs between the two views. The places of a lamp are floats of the window,
// and thus their last bits move with the view
#define SEEN_NEAR 2

static char s_root[PATH_MAX_LEN];
static Reddo2dRunner s_runner;
static Color s_kept[SEEN_KEPT];
static unsigned char s_png[4096];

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

// The files of the game. Its page has 2 by 2 red pixels. Its map has 16 by 8 pixels, and the layer of the map
// moves at half the way of the view. The game has one hero in its view and one outside it
static void game_written(void)
{
    Color pixels[4] = {SEEN_RED, SEEN_RED, SEEN_RED, SEEN_RED};
    const Raster raster = {2u, 2u, pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = 2u, .height = 2u, .raster = &raster, .out = s_png,
                     .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of("a.png", path);
    (void)platform_file_written(path, s_png, size);
    text_written("a.atlas", "a.png\nsize: 2, 2\nhero\n  bounds: 0, 0, 2, 2\n  pivot: 0, 2\n");
    text_written("one.tmx", "<map orientation=\"orthogonal\" width=\"8\" height=\"4\" tilewidth=\"2\" "
                            "tileheight=\"2\">\n"
                            " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"2\" tileheight=\"2\" tilecount=\"1\" "
                            "columns=\"1\">\n"
                            "  <image source=\"a.png\" width=\"2\" height=\"2\"/>\n"
                            " </tileset>\n"
                            " <layer name=\"back\" parallaxx=\"0.5\" width=\"8\" height=\"4\"><data encoding=\"csv\">"
                            "0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0</data></layer>\n"
                            "</map>\n");
    text_written("game.game", "game page\nview 8 4\natlas a a.atlas\nmap one one.tmx\n"
                              "object hero sprite_index a.hero\ninstance hero 6 3\ninstance hero 14 7\n"
                              "draw_gui draw_healthbar(50 0 0 3 0)\n");
}

// the runner begun on the game at `path` at `width` by `height` pixels. 1, or 0 for a refusal
static int begun(const char *path, unsigned int width, unsigned int height)
{
    const char *refused = "";
    unsigned int line = 0u;
    if (EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = path, .owner = g_view_owner,
                   .width = width, .height = height, .width_max = ~0u, .height_max = ~0u, .path_out = &refused,
                   .line_out = &line) != REDDO2D_READ)
    {
        return 0;
    }
    EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    return 1;
}

// the frame of the runner drawn without what `hidden` hides, EMBED_NULL for nothing
static void drawn_without(const Reddo2dSceneHidden *hidden)
{
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    // each side of a view is far below 32768 pixels
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner,
               .clip = {0, 0, (int)s_runner.view.width, (int)s_runner.view.height}, .whole = 1u, .box_out = &box,
               .made_out = &made, .hidden = hidden);
}

// the whole frame of the runner drawn
static void drawn(void)
{
    drawn_without(EMBED_NULL);
}

// the view of the runner at `x`, `y` whole pixels of the room, `width` by `height` pixels of the window at `scale`
static unsigned int seen(embed_i32 x, embed_i32 y, unsigned int width, unsigned int height, unsigned int scale)
{
    const Reddo2dRunnerSeen view = {REDDO2D_FIXED(x), REDDO2D_FIXED(y), width, height, SEEN_CLEAR};
    return EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_runner, .seen = &view, .scale = scale,
                      .width_max = ~0u, .height_max = ~0u);
}

// the frame of the runner kept, its rows with no gap
static void frame_kept(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kept, .src = s_runner.view.pixels,
               .bytes = (embed_word)s_runner.view.width * s_runner.view.height * EMBED_SIZEOF(Color));
}

// The pixels of the kept frame of `width` by `height` that the frame of the runner does not have at `left`, `top`. Two
// pixels differ where a channel of one is more than `near` from that of the other
static unsigned int frame_apart(unsigned int left, unsigned int top, unsigned int width, unsigned int height, int near)
{
    unsigned int apart = 0u;
    for (unsigned int y = 0u; y < height; y += 1u)
    {
        for (unsigned int x = 0u; x < width; x += 1u)
        {
            const Color one = s_kept[(y * width) + x];
            const Color other = s_runner.view.pixels[((top + y) * s_runner.view.width) + left + x];
            int far = 0;
            for (unsigned int shift = 0u; shift < 32u; shift += 8u)
            {
                // a channel is a byte
                const int way = (int)((one >> shift) & 0xffu) - (int)((other >> shift) & 0xffu);
                far = far || (way > near) || (way < -near);
            }
            apart += far ? 1u : 0u;
        }
    }
    return apart;
}

static Color pixel_at(unsigned int x, unsigned int y)
{
    return s_runner.view.pixels[(y * s_runner.view.width) + x];
}

// The view of the game stands 4 pixels across in its room. The view of the editor then shows the same, with its health
// bar and its layer of half the way
static void views_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("game.game", path);
    const int began = begun(path, SEEN_WIDTH, SEEN_HEIGHT);
    cli_check(began && (s_runner.scale == SEEN_SCALE), "the game begins at the scale of its window");
    if (!began)
    {
        return;
    }
    s_runner.world.view_x = REDDO2D_FIXED(4);
    s_runner.world.view_xprevious = REDDO2D_FIXED(4);
    drawn();
    frame_kept();
    const CompositorRect bar = s_runner.play.scene.laid_bars[0].back;
    cli_check((pixel_at(16u, 8u) == SEEN_RED) && (pixel_at(32u, 8u) == SEEN_RED) && (pixel_at(8u, 8u) == SEEN_CLEAR) &&
                  (s_runner.play.scene.laid_bars_count == 1u) && (bar.x == 0),
              "the view of the game shows its hero, its layer and its bar");
    cli_check((seen(-4, -2, 200u, 96u, SEEN_SCALE) == REDDO2D_READ) && (s_runner.view.width == 200u) &&
                  (s_runner.view.height == 96u),
              "an editor gives the runner a view of its own size");
    drawn();
    cli_check(frame_apart(64u, 16u, SEEN_WIDTH, SEEN_HEIGHT, 0) == 0u,
              "the view of the editor has the pixels of the view of the game at its place in the room");
    cli_check((pixel_at(144u, 56u) == SEEN_RED) && (pixel_at(159u, 71u) == SEEN_RED) &&
                  (pixel_at(160u, 71u) == SEEN_CLEAR) && (pixel_at(143u, 71u) == SEEN_CLEAR),
              "it shows the hero outside the view of the game");
    const CompositorRect moved = s_runner.play.scene.laid_bars[0].back;
    cli_check((moved.x == (bar.x + 64)) && (moved.y == (bar.y + 16)) && (moved.width == bar.width),
              "the bar of the game stands at its place in the view of the game");
    cli_check(s_runner.world.view_x == REDDO2D_FIXED(4), "the world keeps its own view");
    const void *const block = s_runner.compositor_block;
    cli_check((seen(0, 0, 200u, 96u, SEEN_SCALE) == REDDO2D_READ) && (s_runner.compositor_block == block),
              "a view that only moves takes no new cell");
    drawn();
    cli_check(frame_apart(32u, 0u, SEEN_WIDTH, SEEN_HEIGHT, 0) == 0u, "the moved view has the same pixels moved");
    cli_check((seen(0, 0, 230u, 70u, SEEN_SCALE) == REDDO2D_READ) && (s_runner.compositor_block == block) &&
                  (s_runner.view.width == 230u) && (s_runner.view.height == 70u),
              "a view that grows by a few pixels keeps its cells too");
    drawn();
    cli_check(frame_apart(32u, 0u, SEEN_WIDTH, SEEN_HEIGHT, 0) == 0u, "the view of the new size has the same pixels");
    cli_check((seen(0, 0, 230u, 70u, 2u) == REDDO2D_READ) && (s_runner.scale == 2u), "the view takes another scale");
    drawn();
    cli_check((pixel_at(12u, 2u) == SEEN_RED) && (pixel_at(15u, 5u) == SEEN_RED) && (pixel_at(28u, 10u) == SEEN_RED) &&
                  (pixel_at(16u, 6u) == SEEN_CLEAR),
              "the heroes stand at their places at that scale");
    // 10 pixels of the window at the scale 3 are no whole pixels of the room, and the start of the view rounds down
    const Reddo2dRunnerSeen third = {-((10 * REDDO2D_FIXED(1)) / 3) - 1, 0, 230u, 70u, PAGE_GROUND};
    cli_check(EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_runner, .seen = &third, .scale = 3u,
                         .width_max = ~0u, .height_max = ~0u) == REDDO2D_READ,
              "the view takes a start between two pixels of the room");
    drawn();
    cli_check((pixel_at(28u, 3u) == SEEN_RED) && (pixel_at(27u, 3u) == PAGE_GROUND) &&
                  (s_runner.play.scene.laid_bars[0].back.x == 22),
              "the hero and the bar stand at whole pixels of the window over the ground of the editor");
    // a view at the far end of the numbers of a room shows nothing
    cli_check(seen(-32767, 32767, 230u, 70u, 2u) == REDDO2D_READ, "the view goes to the far corner of the numbers");
    drawn();
    cli_check((pixel_at(0u, 0u) == SEEN_CLEAR) && (pixel_at(229u, 69u) == SEEN_CLEAR), "and no hero wraps into it");
    // a far larger view takes larger cells, and a small view after it gives them back
    cli_check((seen(0, 0, 1500u, 1100u, 2u) == REDDO2D_READ) && (s_runner.compositor.limits.width_max >= 1500u) &&
                  (seen(0, 0, 230u, 70u, 2u) == REDDO2D_READ) && (s_runner.compositor.limits.width_max < 1500u),
              "a small view does not keep the cells of a far larger one");
    const unsigned int room = s_runner.compositor.limits.width_max;
    cli_check(EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_runner, .scale = SEEN_SCALE,
                         .width_max = ~0u, .height_max = ~0u) == REDDO2D_READ,
              "the runner goes back to the view of the game");
    drawn();
    cli_check((s_runner.view.width == SEEN_WIDTH) && (frame_apart(0u, 0u, SEEN_WIDTH, SEEN_HEIGHT, 0) == 0u),
              "the view of the game has its pixels again");
    cli_check((s_runner.compositor.limits.width_max == room) && (room > SEEN_WIDTH),
              "a view that fits the cells of the last one keeps them, at another scale too");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// The lamps, the shadows and the volumes of the lights example stand at the same places in both views
static void lights_checked(void)
{
    const int began = begun("../../examples/reddo2d/lights.game", 320u, 180u);
    cli_check(began && (s_runner.scale == 1u), "the lights example begins");
    if (!began)
    {
        return;
    }
    drawn();
    frame_kept();
    cli_check(seen(-37, -21, 400u, 230u, 1u) == REDDO2D_READ, "an editor sees the lights example");
    drawn();
    cli_check(frame_apart(37u, 21u, 320u, 180u, SEEN_NEAR) == 0u, "the lit room has the same pixels in both views");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// An editor hides a layer or an instance in its own view alone. An instance keeps its placement where the rows of the
// world move
static void hidden_checked(void)
{
    char path[PATH_MAX_LEN];
    path_of("game.game", path);
    if (!begun(path, SEEN_WIDTH, SEEN_HEIGHT))
    {
        cli_check(0, "the game begins again");
        return;
    }
    const unsigned char layers[1] = {1u};
    unsigned char placements[2] = {REDDO2D_HIDES_SPRITE, 0u};
    const Reddo2dSceneHidden layer = {.layers = layers};
    const Reddo2dSceneHidden first = {.placements = placements};
    drawn_without(&layer);
    cli_check((pixel_at(48u, 0u) == SEEN_RED) && (pixel_at(48u, 20u) == SEEN_RED),
              "the view of the game hides nothing");
    (void)seen(0, 0, 200u, 96u, SEEN_SCALE);
    drawn_without(&layer);
    cli_check((pixel_at(48u, 0u) == SEEN_CLEAR) && (pixel_at(48u, 20u) == SEEN_RED) &&
                  (pixel_at(112u, 40u) == SEEN_RED),
              "a hidden layer draws no tile, and the instances stay");
    drawn_without(&first);
    cli_check((pixel_at(48u, 0u) == SEEN_RED) && (pixel_at(48u, 20u) == SEEN_CLEAR) &&
                  (pixel_at(112u, 40u) == SEEN_RED),
              "a hidden instance does not draw, and the layer and the other instance stay");
    s_runner.world.flags[0] &= ~REDDO2D_ALIVE;
    (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
    cli_check((s_runner.world.count == 1u) && (s_runner.world.placement[0] == 1u),
              "the row of an instance keeps its placement after another one is gone");
    drawn_without(&first);
    cli_check(pixel_at(112u, 40u) == SEEN_RED, "and the hidden placement hides no other instance");
    placements[0] = 0u;
    placements[1] = REDDO2D_HIDES_SPRITE;
    drawn_without(&first);
    cli_check(pixel_at(112u, 40u) == SEEN_CLEAR, "its own placement hides it");
    s_runner.world.placement[0] = REDDO2D_NONE;
    drawn_without(&first);
    cli_check(pixel_at(112u, 40u) == SEEN_RED, "an instance that the play made is never hidden");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// Hidden things give no light and no shadow. They are the lights of the room and of an instance, the sprite of an
// instance, and the tiles of a layer
static void hidden_lights_checked(void)
{
    if (!begun("../../examples/reddo2d/lights.game", 320u, 180u) || (seen(0, 0, 320u, 180u, 1u) != REDDO2D_READ))
    {
        cli_check(0, "the lights example begins again");
        return;
    }
    const Reddo2dGame *const game = &s_runner.play.game;
    static unsigned char s_hides[1024];
    cli_check((game->count.placements < 1024u) && (game->count.lights < 1024u), "the example fits the table");
    drawn();
    frame_kept();
    const CompositorSurface *const surface = &s_runner.compositor.surface[0];
    const embed_u32 lamps = surface->lamps;
    const embed_u32 edges = surface->edges;
    unsigned int globals = 0u;
    unsigned int carried = 0u;
    for (unsigned int light = 0u; light < game->count.lights; light += 1u)
    {
        globals += (game->lights[light].kind == REDDO2D_LIGHT_GLOBAL) ? 1u : 0u;
    }
    for (unsigned int at = 0u; at < game->count.placements; at += 1u)
    {
        carried += (game->objects[game->placements[at].object].lamp != REDDO2D_NONE) ? 1u : 0u;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_hides, .val = REDDO2D_HIDES_SPRITE, .bytes = EMBED_SIZEOF(s_hides));
    drawn_without(&(Reddo2dSceneHidden){.lights = s_hides});
    cli_check((globals != 0u) && (surface->lamps == (lamps - globals)), "a hidden global light gives no light");
    drawn_without(&(Reddo2dSceneHidden){.placements = s_hides});
    cli_check((surface->lamps == lamps) && (surface->edges < edges) && (surface->edges != 0u),
              "a hidden sprite casts no shadow, and its light and the tiles stay");
    const embed_u32 tiles = surface->edges;
    drawn_without(&(Reddo2dSceneHidden){.placements = s_hides, .layers = s_hides});
    cli_check((tiles != 0u) && (surface->edges == 0u), "a hidden layer casts no shadow");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_hides, .val = REDDO2D_HIDES_LIGHT, .bytes = EMBED_SIZEOF(s_hides));
    drawn_without(&(Reddo2dSceneHidden){.placements = s_hides});
    cli_check((carried != 0u) && (surface->lamps == (lamps - carried)), "a hidden light of an instance gives no light");
    drawn();
    cli_check(frame_apart(0u, 0u, 320u, 180u, 0) == 0u, "with nothing hidden the room has its first pixels again");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// the count of sets of rendering layers that the runner keeps for a lit game with the lines `lines`, 0 for a refusal
static unsigned int sets_of(const char *lines)
{
    static char text[1024];
    char path[PATH_MAX_LEN];
    VerbaLinea line = mmgr_line_over(text, EMBED_SIZEOF(text));
    mmgr_line_put(&line, "game sets\nview 8 4\natlas a a.atlas\nmap one one.tmx\nmap two one.tmx\n"
                         "light torch spot outer_radius 8\nobject hero sprite_index a.hero light torch\n"
                         "instance hero 6 3\n");
    mmgr_line_put(&line, lines);
    (void)mmgr_line_finish(&line);
    text_written("sets.game", text);
    path_of("sets.game", path);
    if (!begun(path, SEEN_WIDTH, SEEN_HEIGHT))
    {
        return 0u;
    }
    const unsigned int sets = s_runner.compositor.limits.lit;
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
    return sets;
}

// A lit tile keeps the light of each set of rendering layers that the objects and the tilemaps name. The hero and a
// tile with no tilemap are on the Default layer
static void sets_checked(void)
{
    cli_check((sets_of("") == 1u) && (sets_of("tilemap one back\n") == 1u),
              "a game whose tiles are all on the Default layer keeps the light of one set");
    cli_check((sets_of("tilemap one back rendering_layers 1\n") == 2u) &&
                  (sets_of("tilemap one back rendering_layers 1\ntilemap two back rendering_layers 0,1\n") == 3u),
              "a tilemap on other rendering layers adds its set");
    cli_check(sets_of("object rock rendering_layers 2\ntilemap one back rendering_layers 2\n"
                      "tilemap two back rendering_layers 2\n") == 2u,
              "a set that an object and two tilemaps share counts one time");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check_folder("runner_seen_tree", s_root);
    game_written();
    views_checked();
    lights_checked();
    hidden_checked();
    hidden_lights_checked();
    sets_checked();
    return cli_on_check();
}
