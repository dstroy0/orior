// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// runner_test.c: the check of the picture that a runner makes for its window. The check writes a game with a room
// larger than its view into a folder, and shows it in windows of more than one size.
//
// The fit of each crop comes from its numbers alone. Then the check draws the frame of a window as the game compositor
// does, and it reads the pixels. The view of a window box has the same pixels inside the open crops. A frame that takes
// only the changed box has the pixels of a frame made whole. No crop changes a step. Then Stretch Fill puts the
// picture with its texts over the largest part of a window that has the shape of the view.
//
// Last, a view of another size fills the same picture. Its things, its tiles, its lights and its shadows have the
// pixels of a game whose own view has that size. A larger view takes larger cells, and a view with no room in the pool
// shows the part that fits
#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/reddo/reddo2d/png_write.h"
#include "../../../../../../includes/reddo/reddo2d/runner.h"
#include "../../../ui/cli/cli_check.h"

// the view of the game of the check
#define FIT_VIEW_WIDTH 320u
#define FIT_VIEW_HEIGHT 180u

// the largest window of the check
#define FIT_WIDTH 1100u
#define FIT_HEIGHT 760u

#define FIT_RED 0xffff0000u
#define FIT_CLEAR 0xff000000u

// The most that a channel of a lit pixel differs between two views. The places of a lamp are floats of the window, and
// thus their last bits move with the view
#define FIT_NEAR 2

static char s_root[PATH_MAX_LEN];
static Reddo2dGame s_game;
static Reddo2dRunner s_runner;
static unsigned char s_png[4096];

// the frame of the window, and a frame that the check keeps
static Color s_pixels[FIT_WIDTH * FIT_HEIGHT];
static Color s_kept[FIT_WIDTH * FIT_HEIGHT];
static Raster s_frame = {.pixels = s_pixels};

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

// The files of the game. Its page has 4 by 4 red pixels. Its room has 640 by 360 pixels, with a tile at the bottom left
// of some of its cells. Its layer moves at half the way of the view. One instance stands still at 10, 10. The other one
// moves, and the amount of the health bar is its place
static void game_written(void)
{
    Color pixels[16];
    for (unsigned int at = 0u; at < 16u; at += 1u)
    {
        pixels[at] = FIT_RED;
    }
    const Raster raster = {4u, 4u, pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    unsigned long long size = 0ULL;
    (void)EMBED_CALL(reddo2d_png_written, Reddo2dPngCfg, .width = 4u, .height = 4u, .raster = &raster, .out = s_png,
                     .room = EMBED_SIZEOF(s_png), .size_out = &size, .owner = g_view_owner);
    char path[PATH_MAX_LEN];
    path_of("a.png", path);
    (void)platform_file_written(path, s_png, size);
    text_written("a.atlas", "a.png\nsize: 4, 4\nhero\n  bounds: 0, 0, 4, 4\n  pivot: 0, 0\n");
    text_written("one.tmx", "<map orientation=\"orthogonal\" width=\"10\" height=\"6\" tilewidth=\"64\" "
                            "tileheight=\"60\">\n"
                            " <tileset firstgid=\"1\" name=\"t\" tilewidth=\"4\" tileheight=\"4\" tilecount=\"1\" "
                            "columns=\"1\">\n"
                            "  <image source=\"a.png\" width=\"4\" height=\"4\"/>\n"
                            " </tileset>\n"
                            " <layer name=\"back\" parallaxx=\"0.5\" width=\"10\" height=\"6\"><data encoding=\"csv\">"
                            "1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,0,1,0,1,1,0,1,0,1,0,1,0,1,0,"
                            "1,1,1,1,1,1,1,1,1,1,0,1,0,1,0,1,0,1,0,1,1,1,1,1,1,1,1,1,1,1</data></layer>\n"
                            "</map>\n");
    text_written("game.game", "game page\nview 320 180\natlas a a.atlas\nmap one one.tmx\n"
                              "object hero sprite_index a.hero\nobject mover sprite_index a.hero\n"
                              "instance hero 10 10\ninstance mover 40 60\ninstance hero 96 50\n"
                              "create mover.hspeed.set(1.5)\n"
                              "draw_gui draw_healthbar(mover.x px 100 150 220 158)\n");
    text_written("zoom.game", "game zoom\nview 32 18\natlas a a.atlas\nobject hero sprite_index a.hero\n"
                              "instance hero 8 4\nkey.A.pressed view.size.set(px 16 9)\n"
                              "key.B.pressed view.size.set(px 64 36)\nkey.C.pressed view.size.set(px 32 18)\n");
}

// the fit of the view of the check with the crop `crop` in a window of `width` by `height`
static Reddo2dFit fit_in(unsigned int crop, unsigned int snapping, unsigned int width, unsigned int height)
{
    s_game.view_width = FIT_VIEW_WIDTH;
    s_game.view_height = FIT_VIEW_HEIGHT;
    s_game.crop_frame = crop;
    s_game.grid_snapping = snapping;
    Reddo2dFit fit;
    EMBED_CALL(reddo2d_runner.fitted, Reddo2dRunnerCfg, .game_read = &s_game, .scale = 3u, .window_width = width,
               .window_height = height, .fit_out = &fit);
    return fit;
}

// that fit in a window of 1000 by 700
static Reddo2dFit fit_of(unsigned int crop, unsigned int snapping)
{
    return fit_in(crop, snapping, 1000u, 700u);
}

// The fits of each crop. The whole scale is 3. The bands of a window of 1000 by 700 are 20 pixels at each side and 80
// at the top and the bottom
static void fits_checked(void)
{
    const Reddo2dFit box = fit_of(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE);
    cli_check((box.width == 960u) && (box.height == 540u) && (box.margin_x == 0u) && (box.margin_y == 0u) &&
                  (box.pictured == 0u) && (box.drawn == 3u),
              "a window box is the view at its whole scale, with no picture of its own");
    const Reddo2dFit letter = fit_of(REDDO2D_CROP_LETTERBOX, REDDO2D_SNAPPING_NONE);
    cli_check((letter.width == 1000u) && (letter.height == 540u) && (letter.margin_x == 7u) &&
                  (letter.margin_y == 0u) && (letter.left == 1u) && (letter.top == 0u) && (letter.pictured == 1u),
              "a letter box is open across, by 20 pixels of the window at each side");
    const Reddo2dFit pillar = fit_of(REDDO2D_CROP_PILLARBOX, REDDO2D_SNAPPING_NONE);
    cli_check((pillar.width == 960u) && (pillar.height == 700u) && (pillar.margin_y == 27u) && (pillar.top == 1u) &&
                  (pillar.margin_x == 0u) && (pillar.left == 0u),
              "a pillar box is open down, by 80 pixels of the window at each side");
    const Reddo2dFit open = fit_of(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_UPSCALE);
    cli_check((open.width == 1000u) && (open.height == 700u) && (open.drawn == 1u) && (open.pictured == 1u),
              "no crop fills the window, and the upscale draws at the scale 1");
    const Reddo2dFit odd = fit_in(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 1003u, 700u);
    cli_check((odd.margin_x == 8u) && (odd.left == 3u) && (((320u + 16u) * 3u) >= (odd.left + odd.width)),
              "the margin reaches the last pixel of a window with an odd band");
    const Reddo2dFit none = fit_in(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 0u, 0u);
    cli_check((none.width == 960u) && (none.height == 540u) && (none.pictured == 0u),
              "a caller with no window takes the window box");
    const Reddo2dFit fill = fit_of(REDDO2D_CROP_STRETCH_FILL, REDDO2D_SNAPPING_NONE);
    cli_check((fill.width == 960u) && (fill.height == 540u) && (fill.margin_x == 0u) && (fill.margin_y == 0u) &&
                  (fill.drawn == 3u) && (fill.pictured == 1u),
              "Stretch Fill has a picture of its own at the whole scale of the view");
}

// the place in a window of `width` by `height` that a picture of `across` by `down` fills
static Rect filled_of(unsigned int width, unsigned int height, unsigned int across, unsigned int down)
{
    return EMBED_CALL(reddo2d_runner.filled, Reddo2dRunnerCfg, .window_width = width, .window_height = height,
                      .width = across, .height = down);
}

// The places that Stretch Fill fills. 1000 * 540 / 960 is 562.5, and a place takes whole pixels
static void fills_checked(void)
{
    const Rect fill = filled_of(1000u, 700u, 960u, 540u);
    cli_check((fill.x == 0) && (fill.y == 69) && (fill.width == 1000) && (fill.height == 562),
              "a view of 16 by 9 fills a window of 1000 by 700 across");
    const Rect tall = filled_of(2000u, 540u, 960u, 540u);
    cli_check((tall.x == 520) && (tall.y == 0) && (tall.width == 960) && (tall.height == 540),
              "a wide window has its bands at the sides");
}

// the game of the check begun in a window of 1000 by 700. 1, or 0 for a refusal, which fails the check
static int begun(const char *path)
{
    const char *refused = "";
    unsigned int line = 0u;
    const int began =
        EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = path, .owner = g_view_owner,
                   .width = 1000u, .height = 700u, .window_width = 1000u, .window_height = 700u, .width_max = FIT_WIDTH,
                   .height_max = FIT_HEIGHT, .path_out = &refused, .line_out = &line) == REDDO2D_READ;
    cli_check(began, "the game begins");
    if (began)
    {
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    }
    return began;
}

// the runner put into a window of `width` by `height` with the crop `crop` and the snap `snapping`. 1, or 0
static int windowed(unsigned int crop, unsigned int snapping, unsigned int width, unsigned int height)
{
    s_runner.play.game.crop_frame = crop;
    s_runner.play.game.grid_snapping = snapping;
    s_frame.width = width;
    s_frame.height = height;
    const unsigned int scale =
        EMBED_CALL(reddo2d_runner.scale, Reddo2dRunnerCfg, .runner_read = &s_runner, .width = width, .height = height);
    return EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_runner, .scale = scale,
                      .window_width = width, .window_height = height, .width_max = FIT_WIDTH,
                      .height_max = FIT_HEIGHT) == REDDO2D_READ;
}

// The frame of a window with Stretch Fill, drawn as the game compositor does it. The texts go over the picture of the
// runner, and the picture then fills the frame. Where `whole` is 0, only the box that the runner made changes
static void frame_filled(unsigned int whole)
{
    // each side of a picture is far below 32768 pixels
    const CompositorRect clip = {0, 0, (int)s_runner.picture.width, (int)s_runner.picture.height};
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner, .clip = clip, .whole = whole,
               .box_out = &box, .made_out = &made);
    if ((made.width <= 0) || (made.height <= 0))
    {
        return;
    }
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &s_runner.play.scene,
                     .compositor = &s_runner.compositor, .raster = &s_runner.picture, .clip = made);
    (void)EMBED_CALL(reddo2d_runner.stretched, Reddo2dRunnerCfg, .runner_read = &s_runner, .raster = &s_frame,
                     .clip = made, .whole = whole);
}

// The frame of the window drawn as the game compositor does it. The picture of the runner goes to the middle of the
// frame, and the texts go over it. Where `whole` is 0, only the box that the runner made changes
static void frame_drawn(unsigned int whole)
{
    const Raster *const shown = s_runner.shown;
    if (s_runner.play.game.crop_frame == REDDO2D_CROP_STRETCH_FILL)
    {
        frame_filled(whole);
        return;
    }
    // each side of a window is far below 32768 pixels
    const CompositorRect clip = {(int)(s_frame.width - shown->width) / 2, (int)(s_frame.height - shown->height) / 2,
                                 (int)shown->width, (int)shown->height};
    const int left = clip.x + ((int)(shown->width - (FIT_VIEW_WIDTH * s_runner.scale)) / 2);
    const int top = clip.y + ((int)(shown->height - (FIT_VIEW_HEIGHT * s_runner.scale)) / 2);
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner, .left = left, .top = top, .clip = clip,
               .whole = whole, .box_out = &box, .made_out = &made);
    if ((whole == 0u) && ((made.width <= 0) || (made.height <= 0)))
    {
        return;
    }
    Rect written = {0, 0, 0, 0};
    const Rect part = {made.x, made.y, made.width, made.height};
    (void)EMBED_CALL(raster_scale.scaled, RasterScaledCfg, .target = &s_frame, .source = shown, .clear = FIT_CLEAR,
                     .part = (whole != 0u) ? EMBED_NULL : &part, .written_out = &written);
    (void)EMBED_CALL(reddo2d_scene.shown, Reddo2dSceneCfg, .scene = &s_runner.play.scene,
                     .compositor = &s_runner.compositor, .raster = &s_frame,
                     .clip =
                         (whole != 0u) ? clip : (CompositorRect){written.x, written.y, written.width, written.height});
}

// the frame of the window kept
static void frame_kept(void)
{
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kept, .src = s_pixels,
               .bytes = (embed_word)s_frame.width * s_frame.height * EMBED_SIZEOF(Color));
}

// The pixels of the rectangle `place` of the kept frame, `kept` pixels wide, that the frame does not have at `left`,
// `top`. Two pixels differ where a channel of one is more than `near` from that of the other
static unsigned int frame_apart(Rect place, unsigned int kept, int left, int top, int near)
{
    unsigned int apart = 0u;
    for (int y = 0; y < place.height; y += 1)
    {
        for (int x = 0; x < place.width; x += 1)
        {
            // each place is inside its frame
            const Color one = s_kept[((unsigned int)(place.y + y) * kept) + (unsigned int)(place.x + x)];
            const Color other = s_pixels[((unsigned int)(top + y) * s_frame.width) + (unsigned int)(left + x)];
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

// the pixels of the whole kept frame that the frame does not have
static unsigned int frames_apart(void)
{
    return frame_apart((Rect){0, 0, (int)s_frame.width, (int)s_frame.height}, s_frame.width, 0, 0, 0);
}

// the pixel `x`, `y` of the raster that the runner shows
static Color shown_at(unsigned int x, unsigned int y)
{
    return s_runner.shown->pixels[(y * s_runner.shown->width) + x];
}

// 1 where the corners of the instance of 4 by 4 at 10, 10 stand at `left`, `top` of the raster that the runner shows
static int hero_stands(unsigned int left, unsigned int top)
{
    return (shown_at(left, top) == FIT_RED) && (shown_at(left + 11u, top + 11u) == FIT_RED) &&
           (shown_at(left - 1u, top) == FIT_CLEAR) && (shown_at(left, top - 1u) == FIT_CLEAR) &&
           (shown_at(left + 12u, top) == FIT_CLEAR) && (shown_at(left, top + 12u) == FIT_CLEAR);
}

// the view of the world put at `x`, `y` whole pixels of the room
static void view_put(embed_i32 x, embed_i32 y)
{
    s_runner.world.view_x = REDDO2D_FIXED(x);
    s_runner.world.view_xprevious = REDDO2D_FIXED(x);
    s_runner.world.view_y = REDDO2D_FIXED(y);
    s_runner.world.view_yprevious = REDDO2D_FIXED(y);
}

// The places of the instances and the pixels of each crop. The view of a window box starts at 20, 80 of the window, and
// each open crop has its pixels there
static void crops_checked(void)
{
    cli_check(windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u) &&
                  (s_runner.shown == &s_runner.view),
              "a window box shows the view of the runner");
    frame_drawn(1u);
    cli_check(hero_stands(30u, 30u), "an instance at 10, 10 shows at 30, 30 of a window box at the scale 3");
    view_put(100, 40);
    frame_drawn(1u);
    frame_kept();
    const Rect view = {20, 80, 960, 540};
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 1000u, 700u) && (s_runner.shown == &s_runner.picture),
              "an open crop shows a picture of its own");
    frame_drawn(1u);
    cli_check(frame_apart(view, 1000u, 20, 80, 0) == 0u,
              "with no crop the view of the game has the pixels of the window box, its layer and its bar too");
    // the instance at 96, 50 is 4 pixels at the left of the view
    cli_check((shown_at(8u, 110u) == FIT_RED) && (shown_at(19u, 121u) == FIT_RED) && (shown_at(7u, 110u) == FIT_CLEAR),
              "an instance past the side of the view shows in the margin");
    cli_check(windowed(REDDO2D_CROP_LETTERBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the letter box begins");
    frame_drawn(1u);
    cli_check((frame_apart(view, 1000u, 20, 80, 0) == 0u) && (shown_at(8u, 30u) == FIT_RED) &&
                  (s_runner.shown->height == 540u),
              "a letter box shows the same and crops at the top and the bottom");
    cli_check(windowed(REDDO2D_CROP_PILLARBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the pillar box begins");
    frame_drawn(1u);
    cli_check((frame_apart(view, 1000u, 20, 80, 0) == 0u) && (s_runner.shown->width == 960u) &&
                  (s_runner.shown->height == 700u),
              "a pillar box shows the same and crops at the sides");
    view_put(0, 0);
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the open crop begins again");
    frame_drawn(1u);
    cli_check(hero_stands(50u, 110u), "an instance at 10, 10 shows at 50, 110 with no crop");
}

// The upscale draws at the scale 1. Each pixel of its picture is a square of the zoom, and the texts stay at the zoom
static void upscale_checked(void)
{
    static const unsigned int crops[4] = {REDDO2D_CROP_WINDOWBOX, REDDO2D_CROP_NONE, REDDO2D_CROP_LETTERBOX,
                                          REDDO2D_CROP_PILLARBOX};
    unsigned int apart = 0u;
    int began = 1;
    view_put(100, 40);
    for (unsigned int at = 0u; at < 4u; at += 1u)
    {
        // the bands of this window are odd on both axes
        began = began && windowed(crops[at], REDDO2D_SNAPPING_NONE, 1003u, 701u);
        frame_drawn(1u);
        frame_kept();
        began = began && windowed(crops[at], REDDO2D_SNAPPING_UPSCALE, 1003u, 701u);
        frame_drawn(1u);
        apart += frames_apart();
    }
    cli_check(began && (apart == 0u), "where each thing is at a whole pixel, the upscale has the same pixels");
    cli_check((s_runner.scale == 3u) && (s_runner.play.scene.drawn_scale == 1u) &&
                  (s_runner.play.scene.text_scale == 3u) && (s_runner.view.height == (180u + (2u * 27u))),
              "the view draws at the scale 1, and the texts bake at the scale of the window");
    view_put(0, 0);
    s_runner.world.x[0] = REDDO2D_FIXED(10) + (REDDO2D_FIXED(1) / 2);
    s_runner.world.xprevious[0] = s_runner.world.x[0];
    began = windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u);
    frame_drawn(1u);
    const Color drawn = shown_at(30u, 30u);
    began = began && windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_UPSCALE, 1000u, 700u);
    frame_drawn(1u);
    cli_check(began && (drawn == FIT_CLEAR) && hero_stands(30u, 30u),
              "a place between two pixels of the view goes to a whole pixel in the upscale alone");
    s_runner.world.x[0] = REDDO2D_FIXED(10);
    s_runner.world.xprevious[0] = REDDO2D_FIXED(10);
}

// A frame that takes the changed boxes of some steps has the pixels of a frame made whole. The mover and the bar change
// in each step
static void parts_checked(void)
{
    static const unsigned int crops[3] = {REDDO2D_CROP_NONE, REDDO2D_CROP_NONE, REDDO2D_CROP_WINDOWBOX};
    static const unsigned int snaps[3] = {REDDO2D_SNAPPING_NONE, REDDO2D_SNAPPING_UPSCALE, REDDO2D_SNAPPING_UPSCALE};
    unsigned int apart = 0u;
    int began = 1;
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        began = began && windowed(crops[at], snaps[at], 1003u, 701u);
        frame_drawn(1u);
        for (unsigned int step = 0u; step < 5u; step += 1u)
        {
            (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
            frame_drawn(0u);
        }
        frame_kept();
        began = began && windowed(crops[at], snaps[at], 1003u, 701u);
        frame_drawn(1u);
        apart += frames_apart();
    }
    cli_check(began && (s_runner.world.x[1] > REDDO2D_FIXED(60)), "the mover moves in the steps");
    cli_check(apart == 0u, "a frame made part by part has the pixels of a frame made whole");
}

// the count of the pixels of the frame that do not have the red of an instance or the clear color
static unsigned int frame_blended(void)
{
    unsigned int blended = 0u;
    for (unsigned int at = 0u; at < (s_frame.width * s_frame.height); at += 1u)
    {
        blended += ((s_pixels[at] != FIT_RED) && (s_pixels[at] != FIT_CLEAR)) ? 1u : 0u;
    }
    return blended;
}

// the pixel `x`, `y` of the frame
static Color frame_at(unsigned int x, unsigned int y)
{
    return s_pixels[(y * s_frame.width) + x];
}

// the rule of the health bar of the game of the runner
static Reddo2dAction *bar_action(void)
{
    const Reddo2dGame *const game = &s_runner.play.game;
    unsigned int rule = 0u;
    while (((rule + 1u) < game->count.rules) && (game->rules[rule].action.verb != REDDO2D_VERB_DRAW_HEALTHBAR))
    {
        rule += 1u;
    }
    return &game->rules[rule].action;
}

// Stretch Fill in a window of 1000 by 700. The picture of 960 by 540 fills 1000 by 562 pixels at 0, 69. The instance at
// 10, 10 covers the pixels from 31 to 44 of the window across and from 100 to 113 down
static void stretch_checked(void)
{
    static const unsigned int snaps[3] = {REDDO2D_SNAPPING_NONE, REDDO2D_SNAPPING_UPSCALE, REDDO2D_SNAPPING_NONE};
    static const unsigned int filters[3] = {REDDO2D_FILTER_RETRO_AA, REDDO2D_FILTER_RETRO_AA, REDDO2D_FILTER_POINT};
    unsigned int apart = 0u;
    int began = 1;
    view_put(0, 0);
    for (unsigned int at = 0u; at < 3u; at += 1u)
    {
        s_runner.play.game.filter_mode = filters[at];
        began = began && windowed(REDDO2D_CROP_STRETCH_FILL, snaps[at], 1000u, 700u);
        // a pixel of an earlier frame must go from the bands
        s_pixels[0] = FIT_RED;
        frame_drawn(1u);
        for (unsigned int step = 0u; step < 5u; step += 1u)
        {
            (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
            frame_drawn(0u);
        }
        frame_kept();
        began = began && windowed(REDDO2D_CROP_STRETCH_FILL, snaps[at], 1000u, 700u);
        frame_drawn(1u);
        apart += frames_apart();
    }
    cli_check(began && (apart == 0u), "a filled frame made part by part has the pixels of a frame made whole");
    cli_check((frame_at(0u, 0u) == FIT_CLEAR) && (frame_at(37u, 106u) == FIT_RED) &&
                  (frame_at(29u, 106u) == FIT_CLEAR) && (frame_at(46u, 106u) == FIT_CLEAR) &&
                  (frame_at(37u, 98u) == FIT_CLEAR),
              "the instance stands at its place in the filled part of the window");
    // the bar stands at 100, 150 of the view, and its black back and its fill cover no pixel of the instances
    Reddo2dAction *const bar = bar_action();
    const Color filled = frame_at((101u * 3u * 1000u) / 960u, 69u + ((154u * 3u * 562u) / 540u));
    cli_check((filled != FIT_CLEAR) && (filled != FIT_RED), "the bar stretches with the picture");
    bar->box[1] = REDDO2D_FIXED(100);
    bar->box[3] = REDDO2D_FIXED(108);
    frame_drawn(1u);
    cli_check((frame_at((101u * 3u * 1000u) / 960u, 69u + ((154u * 3u * 562u) / 540u)) == FIT_CLEAR) &&
                  (frame_at((101u * 3u * 1000u) / 960u, 69u + ((104u * 3u * 562u) / 540u)) == filled),
              "a whole frame leaves no text of the frame before it in the picture");
    // with no bar, each pixel of a frame of the point filter is a pixel of the picture
    bar->box[0] = REDDO2D_FIXED(-200);
    bar->box[2] = REDDO2D_FIXED(-100);
    frame_drawn(1u);
    const unsigned int sharp = frame_blended();
    s_runner.play.game.filter_mode = REDDO2D_FILTER_RETRO_AA;
    frame_drawn(1u);
    cli_check((sharp == 0u) && (frame_blended() > 0u) && (frame_at(37u, 106u) == FIT_RED),
              "the point filter keeps each pixel sharp, and the retro_aa filter blends the edges");
    cli_check(windowed(REDDO2D_CROP_STRETCH_FILL, REDDO2D_SNAPPING_NONE, 200u, 100u) && (s_runner.scale == 1u),
              "a window smaller than the view takes the scale 1");
    frame_drawn(1u);
    cli_check((frame_at(17u, 6u) == FIT_RED) && (frame_at(5u, 50u) == FIT_CLEAR),
              "and it shows the whole view between two bands");
}

// the view of an editor has no picture, and the game takes its picture again after it
static void editor_checked(void)
{
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_UPSCALE, 1000u, 700u), "the game shows with no crop");
    frame_drawn(1u);
    frame_kept();
    const Reddo2dRunnerSeen seen = {0, 0, 400u, 300u, FIT_CLEAR};
    cli_check((EMBED_CALL(reddo2d_runner.rescaled, Reddo2dRunnerCfg, .runner = &s_runner, .seen = &seen, .scale = 3u,
                          .width_max = ~0u, .height_max = ~0u) == REDDO2D_READ) &&
                  (s_runner.shown == &s_runner.view) && (s_runner.play.scene.drawn_scale == 3u),
              "the view of an editor draws at its scale and has no picture");
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner, .clip = {0, 0, 400, 300}, .whole = 1u,
               .box_out = &box, .made_out = &made);
    cli_check(hero_stands(30u, 30u), "the instance stands at its place in that view");
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_UPSCALE, 1000u, 700u), "the game shows again");
    frame_drawn(1u);
    cli_check(frames_apart() == 0u, "and its picture has the same pixels");
}

// the digest of the world after 60 steps in a window with the crop `crop`
static void digest_of(const char *path, unsigned int crop, unsigned int snapping, unsigned char *digest)
{
    if (!begun(path) || !windowed(crop, snapping, 1000u, 700u))
    {
        cli_check(0, "the game begins with its crop");
        return;
    }
    for (unsigned int step = 0u; step < 60u; step += 1u)
    {
        (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
        frame_drawn(0u);
    }
    EMBED_CALL(reddo2d_world.digest, Reddo2dWorldCfg, .world_read = &s_runner.world, .digest_out = digest);
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// each crop and the upscale leave the steps of the world as they are
static void digests_checked(const char *path)
{
    unsigned char box[REDDO2D_DIGEST_BYTES] = {0u};
    unsigned char open[REDDO2D_DIGEST_BYTES] = {1u};
    unsigned char fill[REDDO2D_DIGEST_BYTES] = {2u};
    digest_of(path, REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, box);
    digest_of(path, REDDO2D_CROP_NONE, REDDO2D_SNAPPING_UPSCALE, open);
    digest_of(path, REDDO2D_CROP_STRETCH_FILL, REDDO2D_SNAPPING_NONE, fill);
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = box, .other = open, .bytes = EMBED_SIZEOF(box)) == 0,
              "60 steps give one digest with a window box and with no crop");
    cli_check(EMBED_CALL(memor.cmp, MemoriaCfg, .src = box, .other = fill, .bytes = EMBED_SIZEOF(box)) == 0,
              "60 steps give that digest with Stretch Fill too");
}

// the lights and the shadows of the lights example stand at the same places with no crop
static void lights_checked(void)
{
    if (!begun("../../examples/reddo2d/lights.game") ||
        !windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u))
    {
        cli_check(0, "the lights example begins");
        return;
    }
    frame_drawn(1u);
    frame_kept();
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the example shows with no crop");
    frame_drawn(1u);
    const Rect view = {20, 80, 960, 540};
    cli_check(frame_apart(view, 1000u, 20, 80, FIT_NEAR) == 0u, "the lit room has the same pixels with no crop");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// a press of the key `name`, then two steps, after which the view has its new size with no way left to it
static void pressed(const char *name)
{
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_runner.world, .name = name, .down = 1u);
    (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
    EMBED_CALL(reddo2d_world.keyed, Reddo2dWorldCfg, .world = &s_runner.world, .name = name, .down = 0u);
    (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
}

// The view of the runner drawn into its picture as a caller with no texts does it. Where `whole` is 0, only the box
// that the runner made changes, and the answer is 1 where there is such a box
static int shown_drawn(unsigned int whole)
{
    const CompositorRect clip = {0, 0, (int)s_runner.shown->width, (int)s_runner.shown->height};
    CompositorRect box = {0, 0, 0, 0};
    CompositorRect made = {0, 0, 0, 0};
    EMBED_CALL(reddo2d_runner.drawn, Reddo2dRunnerCfg, .runner = &s_runner, .clip = clip, .whole = whole,
               .box_out = &box, .made_out = &made);
    return (made.width > 0) && (made.height > 0);
}

// 1 where the red square of `side` pixels has its top left at `x`, `y` of the picture. The blend of the filter touches
// one pixel at each side of an edge, and the reads keep off it
static int square_stands(unsigned int x, unsigned int y, unsigned int side)
{
    return (shown_at(x + 1u, y + 1u) == FIT_RED) && (shown_at(x + side - 2u, y + side - 2u) == FIT_RED) &&
           (shown_at(x - 2u, y + 1u) == FIT_CLEAR) && (shown_at(x + side + 1u, y + 1u) == FIT_CLEAR) &&
           (shown_at(x + 1u, y - 2u) == FIT_CLEAR) && (shown_at(x + 1u, y + side + 1u) == FIT_CLEAR);
}

// The game of the zoom begun at the scale 2. 1, or 0 for a refusal, which fails the check
static int zoom_begun(const char *path)
{
    const char *refused = "";
    unsigned int line = 0u;
    const int began =
        EMBED_CALL(reddo2d_runner.begun, Reddo2dRunnerCfg, .runner = &s_runner, .path = path, .owner = g_view_owner,
                   .width = 64u, .height = 36u, .window_width = 64u, .window_height = 36u, .width_max = FIT_WIDTH,
                   .height_max = FIT_HEIGHT, .path_out = &refused, .line_out = &line) == REDDO2D_READ;
    cli_check(began, "the game of the zoom begins");
    if (began)
    {
        EMBED_CALL(reddo2d_runner.held, Reddo2dRunnerCfg, .runner = &s_runner);
    }
    return began;
}

// A game with a rule for the size of its view, at the scale 2. The instance of 4 by 4 pixels stands at 8, 4
static void zoom_checked(const char *path)
{
    if (!zoom_begun(path))
    {
        return;
    }
    cli_check((s_runner.scale == 2u) && (s_runner.shown == &s_runner.picture) && (s_runner.shown->width == 64u) &&
                  (s_runner.shown->height == 36u),
              "a game with a rule for the size of its view shows a picture of its own");
    (void)shown_drawn(1u);
    cli_check((shown_at(16u, 8u) == FIT_RED) && (shown_at(23u, 15u) == FIT_RED) && (shown_at(15u, 8u) == FIT_CLEAR) &&
                  (shown_at(24u, 8u) == FIT_CLEAR),
              "the view at its own size has a pixel of the room as a square of 2");
    pressed("A");
    cli_check(shown_drawn(0u) && square_stands(32u, 16u, 16u),
              "a view of half the size shows a pixel of the room as a square of 4");
    cli_check((s_runner.view.width == 32u) && (s_runner.view.height == 18u), "it draws the smaller view alone");
    cli_check(!shown_drawn(0u), "a view that stands still makes nothing again");
    // the mark of a grown view whose texts found no cell for their bake
    s_runner.texts_open = 1u;
    cli_check(shown_drawn(0u) && (s_runner.texts_open == 0u) && !shown_drawn(0u),
              "a bake of texts that waited for a cell makes the whole picture once");
    const Color *const cell = s_runner.view.pixels;
    pressed("B");
    cli_check(shown_drawn(0u) && square_stands(8u, 4u, 4u),
              "a view of two times the size shows a pixel of the room as one pixel");
    cli_check((s_runner.view.width == 128u) && (s_runner.view.height == 72u) && (s_runner.view.pixels != cell),
              "and the view takes larger cells");
    const Color *const grown = s_runner.view.pixels;
    pressed("C");
    (void)shown_drawn(0u);
    cli_check((shown_at(16u, 8u) == FIT_RED) && (shown_at(23u, 15u) == FIT_RED) && (shown_at(15u, 8u) == FIT_CLEAR) &&
                  (s_runner.view.pixels == grown),
              "the first size has sharp pixels again in the cells that the view has");
    pressed("B");
    cli_check(shown_drawn(0u) && (s_runner.view.pixels == grown), "a size that the cells hold takes no new cell");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

// the bytes that the owner of the runner has in the pool
static unsigned long long owned(void)
{
    return mmgr_owner_in_use(g_view_owner);
}

// the size of the view of the world put at `width` by `height` whole pixels, with no way to it
static void size_put(int width, int height)
{
    s_runner.world.view_width = REDDO2D_FIXED(width);
    s_runner.world.view_wprevious = REDDO2D_FIXED(width);
    s_runner.world.view_height = REDDO2D_FIXED(height);
    s_runner.world.view_hprevious = REDDO2D_FIXED(height);
}

// The filter of the game softens a zoom, and it leaves the squares of the upscale sharp. The view has a size that no
// whole scale brings to the window
static void zoom_sharp_checked(void)
{
    static const unsigned int snaps[2] = {REDDO2D_SNAPPING_NONE, REDDO2D_SNAPPING_UPSCALE};
    unsigned int apart[2];
    int began = 1;
    view_put(20, 10);
    s_runner.play.game.view_sized = 1u;
    size_put(200, 113);
    for (unsigned int at = 0u; at < 2u; at += 1u)
    {
        s_runner.play.game.filter_mode = REDDO2D_FILTER_POINT;
        began = began && windowed(REDDO2D_CROP_WINDOWBOX, snaps[at], 1003u, 701u);
        frame_drawn(1u);
        frame_kept();
        s_runner.play.game.filter_mode = REDDO2D_FILTER_RETRO_AA;
        began = began && windowed(REDDO2D_CROP_WINDOWBOX, snaps[at], 1003u, 701u);
        frame_drawn(1u);
        apart[at] = frames_apart();
    }
    size_put(FIT_VIEW_WIDTH, FIT_VIEW_HEIGHT);
    cli_check(began && (apart[0] != 0u), "the filter of the game softens the pixels of a zoom");
    cli_check(began && (apart[1] == 0u), "a zoom of the upscale keeps each pixel sharp with each filter");
}

// A frame made part by part has the pixels of a frame made whole. So it is while the view changes its size, and while
// it has another size than its own. The bar moves in each step, and the frame has no pixel of its last place
static void zoom_parts_checked(void)
{
    static const unsigned int crops[4] = {REDDO2D_CROP_WINDOWBOX, REDDO2D_CROP_NONE, REDDO2D_CROP_NONE,
                                          REDDO2D_CROP_STRETCH_FILL};
    static const unsigned int snaps[4] = {REDDO2D_SNAPPING_NONE, REDDO2D_SNAPPING_NONE, REDDO2D_SNAPPING_UPSCALE,
                                          REDDO2D_SNAPPING_NONE};
    static const unsigned int filters[4] = {REDDO2D_FILTER_RETRO_AA, REDDO2D_FILTER_POINT, REDDO2D_FILTER_RETRO_AA,
                                            REDDO2D_FILTER_RETRO_AA};
    static const int widths[3] = {200, 451, 320};
    static const int heights[3] = {113, 250, 180};
    unsigned int apart = 0u;
    int began = 1;
    view_put(20, 10);
    s_runner.play.game.view_sized = 1u;
    Reddo2dAction *const bar = bar_action();
    bar->box[0] = REDDO2D_FIXED(30);
    bar->box[2] = REDDO2D_FIXED(80);
    for (unsigned int at = 0u; at < 12u; at += 1u)
    {
        const unsigned int crop = at / 3u;
        s_runner.play.game.filter_mode = filters[crop];
        size_put(widths[at % 3u], heights[at % 3u]);
        began = began && windowed(crops[crop], snaps[crop], 1003u, 701u);
        frame_drawn(1u);
        for (unsigned int step = 0u; step < 6u; step += 1u)
        {
            (void)EMBED_CALL(reddo2d_runner.stepped, Reddo2dRunnerCfg, .runner = &s_runner);
            // the size changes by a part of a pixel in the first three steps
            s_runner.world.view_width += (step < 3u) ? (REDDO2D_FIXED(3) / 2) : 0;
            s_runner.world.view_height += (step < 3u) ? (REDDO2D_FIXED(5) / 4) : 0;
            s_runner.clock.remaining = s_runner.clock.step * 0.25F;
            bar->box[0] += REDDO2D_FIXED(1);
            bar->box[2] += REDDO2D_FIXED(1);
            frame_drawn(0u);
        }
        frame_kept();
        began = began && windowed(crops[crop], snaps[crop], 1003u, 701u);
        frame_drawn(1u);
        apart += frames_apart();
    }
    const Color filled = frame_at(((1003u - 960u) / 2u) + (103u * 3u), ((701u - 540u) / 2u) + (104u * 3u));
    s_runner.clock.remaining = 0.0F;
    s_runner.play.game.filter_mode = REDDO2D_FILTER_RETRO_AA;
    size_put(FIT_VIEW_WIDTH, FIT_VIEW_HEIGHT);
    bar->box[0] = REDDO2D_FIXED(-200);
    bar->box[2] = REDDO2D_FIXED(-100);
    cli_check((filled != FIT_CLEAR) && (filled != FIT_RED), "the bar keeps its place in the window");
    cli_check(began && (apart == 0u), "a frame of a zoom made part by part has the pixels of a frame made whole");
}

// The open sides of a crop show the room round a view of another size. The view of the game itself has the pixels that
// it has in a window box
static void zoom_margins_checked(void)
{
    const Rect view = {20, 80, 960, 540};
    view_put(100, 40);
    size_put(160, 90);
    s_runner.play.game.filter_mode = REDDO2D_FILTER_POINT;
    cli_check(windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the window box of a zoom begins");
    frame_drawn(1u);
    frame_kept();
    cli_check(windowed(REDDO2D_CROP_NONE, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the open crop of a zoom begins");
    frame_drawn(1u);
    cli_check(frame_apart(view, 1000u, 20, 80, 0) == 0u, "with no crop a zoom has the pixels of its window box");
    // the instance at 96, 50 is 4 pixels of the room at the left of the view, and a pixel of the room is a square of 6
    cli_check((shown_at(0u, 150u) == FIT_RED) && (shown_at(19u, 150u) == FIT_RED) &&
                  (shown_at(20u, 150u) == FIT_CLEAR) && (shown_at(19u, 139u) == FIT_CLEAR) &&
                  (shown_at(19u, 164u) == FIT_CLEAR),
              "and the margin shows the room at the size of the zoom");
    s_runner.play.game.filter_mode = REDDO2D_FILTER_RETRO_AA;
}

// A size whose drawn view the pool cannot hold shows the part that fits, and the game goes on
static void zoom_most_checked(void)
{
    view_put(0, 0);
    size_put(FIT_VIEW_WIDTH, FIT_VIEW_HEIGHT);
    cli_check(windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, 1000u, 700u), "the view at its own size begins");
    frame_drawn(1u);
    frame_kept();
    size_put(REDDO2D_VIEW_MOST, REDDO2D_VIEW_MOST);
    frame_drawn(0u);
    cli_check((s_runner.view.width < (3u * REDDO2D_VIEW_MOST)) && (s_runner.view.pixels != EMBED_NULL),
              "the pool has no cell for the view at the most of its size");
    cli_check(shown_at(959u, 539u) == FIT_CLEAR, "and the picture has no pixel of the frame before it past that view");
    size_put(FIT_VIEW_WIDTH, FIT_VIEW_HEIGHT);
    frame_drawn(0u);
    cli_check(frames_apart() == 0u, "the view at its own size has the same pixels again");
    size_put(REDDO2D_VIEW_MOST, REDDO2D_VIEW_MOST);
    Reddo2dAction *const bar = bar_action();
    const embed_i32 box[2] = {bar->box[0], bar->box[2]};
    bar->box[0] = REDDO2D_FIXED(100);
    bar->box[2] = REDDO2D_FIXED(220);
    frame_drawn(1u);
    frame_kept();
    bar->box[0] = REDDO2D_FIXED(60);
    bar->box[2] = REDDO2D_FIXED(180);
    frame_drawn(0u);
    const unsigned int moved = frames_apart();
    frame_kept();
    frame_drawn(1u);
    cli_check((moved != 0u) && (frames_apart() == 0u),
              "a bar that moves where the picture has no pixel of the view leaves none of its last place");
    bar->box[0] = box[0];
    bar->box[2] = box[1];
    s_runner.play.game.view_sized = 0u;
}

// The lights example with the view `width` by `height` as a size of the world, drawn at the scale `scale` into the view
// of the runner. Then the same with a game whose own view has that size. The count of the pixels of the two that differ
static unsigned int lights_apart(int width, int height, unsigned int scale)
{
    const Reddo2dGame *const game = &s_runner.play.game;
    const unsigned int own_width = game->view_width;
    const unsigned int own_height = game->view_height;
    s_runner.play.game.view_sized = 1u;
    size_put(width, height);
    if (!windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, own_width * scale, own_height * scale))
    {
        return ~0u;
    }
    (void)shown_drawn(1u);
    const Raster *const view = &s_runner.view;
    const unsigned int pixels = view->width * view->height;
    if (((int)view->width != (width * (int)scale)) || (pixels > (FIT_WIDTH * FIT_HEIGHT)))
    {
        return ~0u;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_kept, .src = view->pixels,
               .bytes = (embed_word)pixels * EMBED_SIZEOF(Color));
    s_runner.play.game.view_sized = 0u;
    // the sizes of the check are above 0
    s_runner.play.game.view_width = (unsigned int)width;
    s_runner.play.game.view_height = (unsigned int)height;
    const int plain = windowed(REDDO2D_CROP_WINDOWBOX, REDDO2D_SNAPPING_NONE, (unsigned int)width * scale,
                               (unsigned int)height * scale);
    (void)shown_drawn(1u);
    unsigned int apart = 0u;
    for (unsigned int at = 0u; at < pixels; at += 1u)
    {
        apart += (s_kept[at] != s_runner.view.pixels[at]) ? 1u : 0u;
    }
    s_runner.play.game.view_width = own_width;
    s_runner.play.game.view_height = own_height;
    return plain ? apart : ~0u;
}

// the lights, the shadows and the tiles of a zoom are those of a view of that size
static void zoom_lights_checked(void)
{
    if (!begun("../../examples/reddo2d/lights.game"))
    {
        cli_check(0, "the lights example begins for the zoom");
        return;
    }
    cli_check(lights_apart(160, 90, 2u) == 0u, "a smaller view has the lights and the shadows of its size");
    cli_check(lights_apart(480, 270, 2u) == 0u, "a larger view has the lights and the shadows of its size");
    EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    fits_checked();
    fills_checked();
    cli_check_folder("runner_tree", s_root);
    game_written();
    char path[PATH_MAX_LEN];
    path_of("game.game", path);
    if (begun(path))
    {
        crops_checked();
        upscale_checked();
        parts_checked();
        editor_checked();
        stretch_checked();
        zoom_sharp_checked();
        zoom_parts_checked();
        zoom_margins_checked();
        zoom_most_checked();
        EMBED_CALL(reddo2d_runner.ended, Reddo2dRunnerCfg, .runner = &s_runner);
    }
    digests_checked(path);
    lights_checked();
    zoom_lights_checked();
    path_of("zoom.game", path);
    const unsigned long long before = owned();
    zoom_checked(path);
    cli_check(owned() == before, "the end of the runner gives back each cell that the zoom took");
    return cli_on_check();
}
