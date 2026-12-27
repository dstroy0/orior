// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_lamp_test.c: the check of the lamps of the compositor, the 2D lights of Unity. The falloff curve is the
// curve of Unity. A lamp with a field past its table changes nothing. A global lamp scales the color of its layer, and
// an additive style adds light that the color does not scale. A mask scales the light of its style.
//
// A spot lights its disc and not past it. A freeform lamp is whole inside its polygon and fades over its band. A sprite
// lamp takes the color of its cookie. Overlaps add or blend.
//
// A caster blocks the light behind it, and the passes of Unity's Shadow2D shader decide which pixels take the shadow.
// The renderer of a caster without self shadows stays lit, and the renderer of a caster with self shadows is dark.
// Shadows join by their greatest.
//
// A normal map turned from a lamp takes less of it. A volume lights empty space. A lamp set the same again draws
// nothing, and a surface with no lamp draws its layers unlit again
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../cli/cli_check.h"

#define TEST_WIDTH 64u
#define TEST_HEIGHT 64u
#define TEST_CLEAR FORMATS_RGB(0x10u, 0x10u, 0x10u)
#define TEST_GRAY 0xff808080u
#define TEST_ALL (1u << COMPOSITOR_CONTENT)

static unsigned char s_block[1u << 22u];
// two rooms of the lamps: the first that the compositor takes, and the room that it moves into
static unsigned char s_room[2][1u << 16u];
static Compositor s_compositor;
static embed_u32 s_raster[TEST_WIDTH * TEST_HEIGHT];
static const embed_u32 s_image[4] = {0xff404040u, 0xff404040u, 0xff404040u, 0xff404040u};
static const embed_u32 s_flat[4] = {COMPOSITOR_FLAT, COMPOSITOR_FLAT, COMPOSITOR_FLAT, COMPOSITOR_FLAT};
static const embed_u32 s_black[4] = {0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u};
static const embed_u32 s_red[4] = {0xffff0000u, 0xffff0000u, 0xffff0000u, 0xffff0000u};
static const embed_u32 s_half[4] = {0x80202020u, 0x80202020u, 0x80202020u, 0x80202020u};
static const embed_u32 s_split[4] = {0xffff0000u, 0xffff0000u, 0xff00ff00u, 0xff00ff00u};

// the dirty tiles of surface 0 made into the check's raster
static embed_u32 composed(void)
{
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, s_raster, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    return EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                      .raster = &raster);
}

// the pixel at x, y of the raster
static embed_u32 at_raster(embed_u32 x, embed_u32 y)
{
    return s_raster[(y * TEST_WIDTH) + x];
}

// the red of the pixel at x, y of the raster
static embed_u32 red_at(embed_u32 x, embed_u32 y)
{
    return (at_raster(x, y) >> 16u) & 0xffu;
}

// the content layer recorded as a fill of the whole surface in `color`
static void filled(embed_u32 color)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    (void)EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT, .x = 0, .y = 0, .width = COMPOSITOR_FIXED(TEST_WIDTH),
                     .height = COMPOSITOR_FIXED(TEST_HEIGHT), .color = color);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
}

// The content layer recorded as the image 0, 2 by 2, at 8, 8, with the normals of `normals` and the mask of `mask`,
// each the handle plus 1, or 0 for none
static int region_recorded(embed_u32 normals, embed_u32 mask)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    const int recorded =
        EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor, .surface = 0u,
                   .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(8), .y = COMPOSITOR_FIXED(8), .image = 0u,
                   .width = 2u, .height = 2u, .light = COMPOSITOR_LIGHT_NONE, .lit = normals != 0u,
                   .normals = (normals != 0u) ? (normals - 1u) : 0u, .masked = mask != 0u,
                   .mask = (mask != 0u) ? (mask - 1u) : 0u);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    return recorded;
}

// the lamps of surface 0 set to the `count` of `lamps`, with the points of `points` and the default styles
static int lamps_set(const CompositorLamp *lamps, embed_u32 count, const CompositorPoint *points, embed_u32 point_count)
{
    return EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                      .lamps = lamps, .count = count, .points = points, .point_count = point_count,
                      .styles = EMBED_NULL);
}

// a white global lamp of the content layer, in `style`, at `intensity`
static CompositorLamp global_lamp(embed_u32 style, float intensity)
{
    return (CompositorLamp){.kind = COMPOSITOR_LAMP_GLOBAL,
                            .layers = TEST_ALL,
                            .style = style,
                            .color = 0xffffffffu,
                            .intensity = intensity};
}

// a white spot of the content layer at x, y, all round, of the radius `radius`, with its falloff linear
static CompositorLamp spot_lamp(float x, float y, float radius)
{
    return (CompositorLamp){.kind = COMPOSITOR_LAMP_SPOT,
                            .layers = TEST_ALL,
                            .color = 0xffffffffu,
                            .intensity = 1.0f,
                            .x = x,
                            .y = y,
                            .outer_radius = radius,
                            .inner_angle = 360.0f,
                            .outer_angle = 360.0f,
                            .falloff_strength = 0.5f};
}

static int near(float value, float expected)
{
    return (value > (expected - 0.01f)) && (value < (expected + 0.01f));
}

static void falloff_checked(void)
{
    cli_check((compositor_lamp.falloff(0.0f, 0.3f) == 0.0f) && (compositor_lamp.falloff(1.0f, 0.3f) == 1.0f),
              "the falloff curve runs from 0 to 1");
    cli_check(near(compositor_lamp.falloff(0.5f, 0.5f), 0.504f),
              "the falloff curve at a strength of a half is near a line, as Unity's row 63 of 128 gives it");
    cli_check(compositor_lamp.falloff(0.5f, 0.0f) > compositor_lamp.falloff(0.5f, 1.0f),
              "a greater falloff strength falls off faster");
}

static void placed_checked(void)
{
    const CompositorLimitsCfg limits = {TEST_WIDTH, TEST_HEIGHT, 64u, 4u, 16u, 64u, 2u, 64u, 64u, 1u};
    const embed_u64 bytes = compositor_compositor.bytes(&limits);
    cli_check((bytes != 0ULL) && (bytes <= EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor,
                             .limits = limits, .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_CLEAR) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                             .pixels = s_image, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 1u,
                             .pixels = s_flat, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 2u,
                             .pixels = s_black, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 3u,
                             .pixels = s_red, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 4u,
                             .pixels = s_half, .width = 2u, .height = 2u) &&
                  EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 5u,
                             .pixels = s_split, .width = 2u, .height = 2u),
              "the compositor with lamps is placed, a surface opens, and the images are named");
    const CompositorRoomCfg room = {&s_compositor, s_room[0], EMBED_SIZEOF(s_room[0]), 8u, 16u, 16u};
    const CompositorRoomCfg short_room = {&s_compositor, s_room[0], 64u, 8u, 16u, 16u};
    CompositorLamp none = global_lamp(0u, 1.0f);
    cli_check(!lamps_set(&none, 1u, EMBED_NULL, 0u) && (compositor_lamp.room_bytes(&room) <= EMBED_SIZEOF(s_room[0])) &&
                  !compositor_lamp.roomed(&short_room) && compositor_lamp.roomed(&room) &&
                  (s_compositor.lamps_room == 8u) && (s_compositor.edges_room == 16u),
              "a compositor with no room sets no lamp, a short block is no room, and a whole one is");
    CompositorLamp lamp = global_lamp(0u, 1.0f);
    lamp.kind = COMPOSITOR_LAMP_KINDS;
    const CompositorPoint points[3] = {{0.0f, 0.0f}, {8.0f, 0.0f}, {0.0f, 8.0f}};
    CompositorLamp freeform = global_lamp(0u, 1.0f);
    freeform.kind = COMPOSITOR_LAMP_FREEFORM;
    freeform.first_point = 1u;
    freeform.point_count = 3u;
    CompositorLamp lamps[9];
    for (embed_u32 at = 0u; at < 9u; at += 1u)
    {
        lamps[at] = global_lamp(0u, 1.0f);
    }
    cli_check(!lamps_set(&lamp, 1u, EMBED_NULL, 0u) && !lamps_set(&freeform, 1u, points, 3u) &&
                  !lamps_set(lamps, 9u, EMBED_NULL, 0u) && (s_compositor.surface[0].lamp_layers == 0u),
              "a lamp of no kind, points past those given, or more lamps than the limit change nothing");
}

// The lamps of a surface go over into a new room, and the light stays. A room below the lamps that a surface holds
// changes nothing
static void moved_checked(void)
{
    filled(TEST_GRAY);
    (void)composed();
    CompositorLamp lamp = global_lamp(0u, 0.5f);
    const int set = lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u);
    const embed_u32 before = at_raster(9u, 9u);
    const CompositorRoomCfg small = {&s_compositor, s_room[1], EMBED_SIZEOF(s_room[1]), 0u, 16u, 16u};
    const CompositorRoomCfg larger = {&s_compositor, s_room[1], EMBED_SIZEOF(s_room[1]), 12u, 24u, 24u};
    const int moved = !compositor_lamp.roomed(&small) && compositor_lamp.roomed(&larger) &&
                      (s_compositor.surface[0].lamps == 1u) &&
                      ((void *)s_compositor.surface[0].lamp >= (void *)s_room[1]) &&
                      (s_compositor.surface[0].lamp[0].intensity == 0.5f);
    const unsigned int still = composed();
    cli_check(
        set && moved && (still == 0u),
        "the lamps of a surface go over into a larger room with no change of light, and a smaller room is refused");
    lamp.intensity = 0.25f;
    const int dimmed = lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) != before);
    lamp.intensity = 0.5f;
    cli_check(dimmed && lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == before),
              "the lamps in the larger room light as before");
}

static void globals_checked(void)
{
    filled(TEST_GRAY);
    (void)composed();
    CompositorLamp lamp = global_lamp(0u, 1.0f);
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == TEST_GRAY),
              "a white global lamp of the multiply style leaves its layer as it is");
    lamp.intensity = 0.5f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "a global lamp at half its intensity halves the color");
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 0u), "a lamp set the same again draws no tile");
    lamp = global_lamp(1u, 0.25f);
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "an additive style alone adds its light, and no multiply style keeps the color");
    CompositorLamp pair[2] = {global_lamp(0u, 1.0f), global_lamp(0u, 1.0f)};
    pair[1].color = 0xffff0000u;
    pair[1].overlap = COMPOSITOR_OVERLAP_ALPHA_BLEND;
    cli_check(lamps_set(pair, 2u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff800000u),
              "a lamp that blends by its share puts its light in place of the light under it");
    pair[1].overlap = COMPOSITOR_OVERLAP_ADDITIVE;
    cli_check(lamps_set(pair, 2u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xffff8080u),
              "lamps that add sum their light");
}

static void masks_checked(void)
{
    CompositorLamp lamp = global_lamp(2u, 1.0f);
    cli_check(region_recorded(0u, 3u) && lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) &&
                  (at_raster(9u, 9u) == 0xff000000u),
              "a style with the red mask gives no light where the mask has no red");
    cli_check(region_recorded(0u, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "a region with no mask reads a white mask");
    cli_check(region_recorded(0u, 4u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "a red mask gives the style its whole light");
    // the red of the mask is 32 of 255 and its alpha is 128. An eighth of the gray 64 is 8
    cli_check(region_recorded(0u, 5u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff080808u),
              "a mask gives its red as the image has it, and its alpha does not change that share");
    cli_check(!EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                          .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u, .width = 2u, .height = 2u,
                          .masked = 1, .mask = 9u),
              "a region refuses a mask that names no image");
}

// A spot of the content layer, whole over its disc, with the cookie of the image 5 over the box from 8.5 to 56.5. The
// top row of the cookie has the color red and its bottom row the color green. The lamp faces up and then right, and the
// cookie turns with it
static void cookies_checked(void)
{
    CompositorLamp lamp = spot_lamp(32.5f, 32.5f, 24.0f);
    lamp.inner_radius = 24.0f;
    lamp.cookie = 1u;
    lamp.image = 5u;
    lamp.width = 2u;
    lamp.height = 2u;
    lamp.left = 8.5f;
    lamp.top = 8.5f;
    lamp.wide = 48.0f;
    lamp.high = 48.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(32u, 24u) == 0xff800000u) &&
                  (at_raster(32u, 40u) == 0xff008000u) && (at_raster(32u, 60u) == 0xff000000u),
              "a spot with a cookie takes the top row of its cookie ahead of it and the bottom row behind it");
    lamp.facing_x = 1.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(40u, 32u) == 0xff800000u) &&
                  (at_raster(24u, 32u) == 0xff008000u),
              "the cookie of a spot turns with the way that the spot faces");
    const CompositorPoint square[4] = {{16.0f, 16.0f}, {48.0f, 16.0f}, {48.0f, 48.0f}, {16.0f, 48.0f}};
    lamp.kind = COMPOSITOR_LAMP_FREEFORM;
    lamp.point_count = 4u;
    lamp.facing_x = 0.0f;
    cli_check(lamps_set(&lamp, 1u, square, 4u) && (composed() == 1u) && (at_raster(32u, 24u) == 0xff800000u) &&
                  (at_raster(32u, 40u) == 0xff008000u),
              "a freeform lamp with a cookie takes its cookie over its box");
    lamp.kind = COMPOSITOR_LAMP_SPRITE;
    lamp.left = 16.0f;
    lamp.top = 24.0f;
    lamp.wide = 32.0f;
    lamp.high = 16.0f;
    lamp.facing_x = 1.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(36u, 18u) == 0xff800000u) &&
                  (at_raster(28u, 45u) == 0xff008000u) && (at_raster(20u, 32u) == 0xff000000u) &&
                  (at_raster(44u, 32u) == 0xff000000u) && (at_raster(36u, 14u) == 0xff000000u),
              "a sprite lamp with a turned box lights the turned box alone, its top row ahead");
    lamp.wide = 0.0f;
    cli_check(!lamps_set(&lamp, 1u, square, 4u), "a cookie over an empty box is refused");
}

static void shapes_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(32.5f, 32.5f, 16.0f);
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(32u, 32u) == TEST_GRAY) &&
                  (red_at(40u, 32u) < 0x80u) && (red_at(40u, 32u) > red_at(44u, 32u)) &&
                  (at_raster(32u, 52u) == 0xff000000u),
              "a spot lights its center whole, falls off over its radius, and gives no light past it");
    lamp.inner_angle = 90.0f;
    lamp.outer_angle = 90.0f;
    lamp.facing_x = 1.0f;
    lamp.facing_y = 0.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(38u, 32u) > 0u) &&
                  (at_raster(26u, 32u) == 0xff000000u) && (at_raster(32u, 38u) == 0xff000000u),
              "a cone of a quarter turn lights the way that it faces and not the other ways");
    const CompositorPoint square[4] = {{16.0f, 16.0f}, {48.0f, 16.0f}, {48.0f, 48.0f}, {16.0f, 48.0f}};
    lamp = global_lamp(0u, 1.0f);
    lamp.kind = COMPOSITOR_LAMP_FREEFORM;
    lamp.point_count = 4u;
    lamp.falloff = 8.0f;
    lamp.falloff_strength = 0.5f;
    cli_check(lamps_set(&lamp, 1u, square, 4u) && (composed() == 1u) && (at_raster(32u, 32u) == TEST_GRAY) &&
                  (red_at(51u, 32u) > 0u) && (red_at(51u, 32u) < 0x80u) && (at_raster(58u, 32u) == 0xff000000u),
              "a freeform lamp is whole in its polygon, fades over its band, and gives no light past it");
    lamp = global_lamp(0u, 1.0f);
    lamp.kind = COMPOSITOR_LAMP_SPRITE;
    lamp.image = 3u;
    lamp.width = 2u;
    lamp.height = 2u;
    lamp.left = 8.0f;
    lamp.top = 8.0f;
    lamp.wide = 16.0f;
    lamp.high = 16.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(12u, 12u) == 0xff800000u) &&
                  (at_raster(30u, 12u) == 0xff000000u),
              "a sprite lamp takes the color of its cookie over its box");
    lamp.kind = COMPOSITOR_LAMP_GLOBAL;
    lamp.cookie = 1u;
    cli_check(!lamps_set(&lamp, 1u, EMBED_NULL, 0u), "a global lamp with a cookie is refused");
    cookies_checked();
}

// A mesh lamp of two triangles: one with its long side on x + y = 64, and one from 40, 40. A band of 8 pixels on the
// lamp gives no light, as a Light2DProvider mesh of Unity has no falloff. Then the cookie of the image 5 over the box
// of the first triangle, red on its top half and green on its bottom half
static void meshes_checked(void)
{
    filled(TEST_GRAY);
    (void)composed();
    const CompositorPoint mesh[6] = {{16.0f, 16.0f}, {48.0f, 16.0f}, {16.0f, 48.0f},
                                     {40.0f, 40.0f}, {56.0f, 40.0f}, {40.0f, 56.0f}};
    CompositorLamp lamp = global_lamp(0u, 1.0f);
    lamp.kind = COMPOSITOR_LAMP_MESH;
    lamp.point_count = 6u;
    lamp.falloff = 8.0f;
    lamp.falloff_strength = 0.5f;
    cli_check(lamps_set(&lamp, 1u, mesh, 6u) && (composed() == 1u) && (at_raster(20u, 20u) == TEST_GRAY) &&
                  (at_raster(44u, 44u) == TEST_GRAY) && (at_raster(36u, 36u) == 0xff000000u) &&
                  (at_raster(10u, 20u) == 0xff000000u),
              "a mesh lamp is whole in each of its triangles and gives no light outside them, with no band");
    lamp.point_count = 4u;
    cli_check(!lamps_set(&lamp, 1u, mesh, 6u), "a mesh lamp whose points are not whole triangles is refused");
    lamp.point_count = 3u;
    lamp.cookie = 1u;
    lamp.image = 5u;
    lamp.width = 2u;
    lamp.height = 2u;
    lamp.left = 16.0f;
    lamp.top = 16.0f;
    lamp.wide = 32.0f;
    lamp.high = 32.0f;
    cli_check(lamps_set(&lamp, 1u, mesh, 6u) && (composed() == 1u) && (at_raster(20u, 20u) == 0xff800000u) &&
                  (at_raster(18u, 40u) == 0xff008000u) && (at_raster(44u, 44u) == 0xff000000u),
              "a mesh lamp with a cookie takes the pattern of its cookie over its box");
}

// the caster edges of the surface set to the `count` edges at `edges`: the answer of the call
static int casters_set(const CompositorEdge *edges, embed_u32 count)
{
    return EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                      .edges = edges, .count = count);
}

static void casters_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    // A box from 24 to 32 across and 24 to 40 down, its outside at the right of each edge's way. It casts, and its
    // shape fills the planes, as the mesh of a caster with no renderer does
    const CompositorEdge box[4] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {32.0f, 40.0f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u}};
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) &&
                  EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                             .edges = box, .count = 4u) &&
                  (composed() == 1u) && (at_raster(48u, 32u) == 0xff000000u) && (red_at(48u, 8u) > 0u) &&
                  (red_at(28u, 32u) > 0u),
              "a caster blocks the light behind it, lights what is beside it, and keeps its own shape lit");
    CompositorEdge self[4];
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        self[at] = box[at];
        self[at].self = 1u;
    }
    cli_check(EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                         .edges = self, .count = 4u) &&
                  (composed() == 1u) && (at_raster(28u, 32u) == 0xff000000u),
              "a caster with self shadows shadows its own shape");
    CompositorEdge still[4];
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        still[at] = box[at];
        still[at].cast = 0u;
    }
    cli_check(EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                         .edges = still, .count = 4u) &&
                  (composed() == 1u) && (red_at(48u, 32u) > 0u),
              "a caster that does not cast lets the light fall behind it");
    lamp.shadow_strength = 0.5f;
    cli_check(casters_set(box, 4u) && lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) &&
                  (red_at(48u, 32u) > 0u) && (red_at(48u, 32u) < red_at(48u, 8u)),
              "a shadow strength of a half lets half the light through");
    lamp.shadow_strength = 1.0f;
    lamp.shadow_color = 0x0000ff00u;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(48u, 32u) == 0u) &&
                  (((at_raster(48u, 32u) >> 8u) & 0xffu) > 0u) && ((at_raster(48u, 32u) & 0xffu) == 0u) &&
                  (red_at(48u, 8u) > 0u),
              "a green shadow color keeps the green of the light in the shadow, and leaves the light outside it");
    lamp.shadow_color = 0u;
    lamp.shadow_softness = 0.25f;
    // The edge of the hard shadow is the way from the lamp through the corner at 24, 24. It crosses the column 48 at
    // 10.6, and the fin lies above it
    cli_check(EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                         .edges = box, .count = 4u) &&
                  lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (at_raster(48u, 32u) == 0xff000000u) &&
                  (red_at(48u, 9u) > 0u) && (red_at(48u, 9u) < red_at(48u, 2u)),
              "a soft shadow keeps its core and fades at its edge");
    cli_check(EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                         .edges = EMBED_NULL, .count = 0u) &&
                  (composed() == 1u) && (red_at(48u, 32u) > 0u),
              "with no caster the light falls behind the box again");
}

// what the lamp `lamp` of the surface `surface` reaches on `layer`, into `reached`
static int reached_read(embed_u32 surface, embed_u32 lamp, embed_u32 layer, CompositorReached *reached)
{
    return EMBED_CALL(compositor_lamp.reached, CompositorReachedCfg, .compositor = &s_compositor, .surface = surface,
                      .lamp = lamp, .layer = layer, .reached_out = reached);
}

// A spot at 8.5, 32.5 of radius 20 with shadows, and a global lamp. The spot lights the box from 0, 12 to 29, 53. The
// box caster stands at the right of the spot, and each of its four sides casts into that box. A side on the line of the
// lamp casts nothing. The surface is one tile
static void reached_checked(void)
{
    CompositorLamp lamps[2] = {spot_lamp(8.5f, 32.5f, 20.0f), global_lamp(0u, 1.0f)};
    lamps[0].shadow_strength = 1.0f;
    lamps[1].shadow_strength = 1.0f;
    const CompositorEdge edges[5] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                     {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                     {32.0f, 40.0f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                     {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                     {12.0f, 32.5f, 16.0f, 32.5f, TEST_ALL, 1u, 0u, 0u, 0u, 0u}};
    cli_check(lamps_set(lamps, 2u, EMBED_NULL, 0u) && casters_set(edges, 5u), "the lamps and the casters are set");
    CompositorReached reached = {{0, 0, 0, 0}, {0, 0, 0, 0}, 9u};
    cli_check(reached_read(0u, 0u, COMPOSITOR_CONTENT, &reached) && (reached.box.x == 0) && (reached.box.y == 12) &&
                  (reached.box.width == 29) && (reached.box.height == 41) && (reached.tiles.x == 0) &&
                  (reached.tiles.y == 0) && (reached.tiles.width == 1) && (reached.tiles.height == 1),
              "a spot reaches the tile that its box covers");
    cli_check((reached.edges == 3u) && (s_compositor.lane[0].edge_reaching[0] == 0u) &&
                  (s_compositor.lane[0].edge_reaching[1] == 1u) && (s_compositor.lane[0].edge_reaching[2] == 3u),
              "a spot reaches the edges that cast into its box, and no edge past the box or on its own line");
    cli_check(reached_read(0u, 1u, COMPOSITOR_CONTENT, &reached) && (reached.box.width == (embed_i32)TEST_WIDTH) &&
                  (reached.tiles.width == 1) && (reached.edges == 0u),
              "a global lamp reaches the whole surface and no edge");
    cli_check(!reached_read(0u, 2u, COMPOSITOR_CONTENT, &reached) &&
                  !reached_read(0u, 0u, COMPOSITOR_CONTENT + 1u, &reached) &&
                  !reached_read(COMPOSITOR_SURFACES, 0u, COMPOSITOR_CONTENT, &reached),
              "a lamp past the count, a layer that the lamp does not light and a surface past the table give 0");
    cli_check(casters_set(EMBED_NULL, 0u), "the casters go");
}

// The Shadow2D material on the box of casters_checked under the same lamp. A shadow 8 pixels long ends before the
// column 48. A back band of the whole length makes the shadow fall to 0 along it. An aim down sends the shadow of the
// box below it, and the light falls behind the box again
static void shadow_material_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    lamp.shadow_length = 8.0f;
    const CompositorEdge box[4] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {32.0f, 40.0f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u},
                                   {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 1u, 0u, 4u}};
    cli_check(casters_set(box, 4u) && lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) &&
                  (at_raster(36u, 32u) == 0xff000000u) && (red_at(48u, 32u) > 0u),
              "a shadow length of 8 pixels ends the shadow 8 pixels past the box");
    lamp.shadow_back = 1.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(34u, 32u) > 0u) &&
                  (red_at(38u, 32u) > red_at(34u, 32u)),
              "a back softness of the whole length fades the shadow along it");
    lamp.shadow_length = 0.0f;
    lamp.shadow_back = 0.0f;
    lamp.shadow_way_y = 1.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(48u, 32u) > 0u) &&
                  (at_raster(28u, 48u) == 0xff000000u) && (red_at(20u, 48u) > 0u) && (red_at(36u, 48u) > 0u),
              "a shadow way down sends the shadow of the box down, whatever the place of the lamp");
    cli_check(EMBED_CALL(compositor_lamp.casters, CompositorCastersCfg, .compositor = &s_compositor, .surface = 0u,
                         .edges = EMBED_NULL, .count = 0u),
              "the casters go");
}

// A caster that bends: a U, open at the top, from 24 to 32 across and 24 to 40 down. Its outside is at the right of
// each edge's way. The lamp at the left shines through the left arm onto the right arm. The shape fills the stencil,
// and so the whole shape stays lit, as Unity keeps a caster's sprite lit without self shadows. The gap between the arms
// is not in the shape, and the left arm shadows it.
//
// Then the right side of a box goes in two edges. They meet on the way from the lamp to the center of a pixel behind
// the box
static void outlines_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    const float cup_ends[8][4] = {{24.0f, 24.0f, 24.0f, 40.0f}, {24.0f, 40.0f, 32.0f, 40.0f},
                                  {32.0f, 40.0f, 32.0f, 24.0f}, {32.0f, 24.0f, 30.0f, 24.0f},
                                  {30.0f, 24.0f, 30.0f, 36.0f}, {30.0f, 36.0f, 26.0f, 36.0f},
                                  {26.0f, 36.0f, 26.0f, 24.0f}, {26.0f, 24.0f, 24.0f, 24.0f}};
    CompositorEdge cup[8];
    for (embed_u32 at = 0u; at < 8u; at += 1u)
    {
        cup[at] = (CompositorEdge){
            cup_ends[at][0], cup_ends[at][1], cup_ends[at][2], cup_ends[at][3], TEST_ALL, 1u, 0u, 1u, 0u, 8u};
    }
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(cup, 8u) && (composed() == 1u) &&
                  (at_raster(48u, 32u) == 0xff000000u) && (red_at(31u, 32u) > 0u) &&
                  (at_raster(28u, 30u) == 0xff000000u),
              "a caster that bends shadows what is behind it and its gap, and keeps its whole shape lit");
    cup[7].first = 4u;
    cli_check(!casters_set(cup, 8u), "an edge whose shape runs past the edges given is refused");
    const CompositorEdge split[5] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                     {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                     {32.0f, 40.0f, 32.0f, 32.5f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                     {32.0f, 32.5f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                     {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u}};
    cli_check(casters_set(split, 5u) && (composed() == 1u) && (at_raster(48u, 32u) == 0xff000000u),
              "a hard shadow has no line of light where two edges of a shape meet");
    cli_check(casters_set(EMBED_NULL, 0u), "the casters go");
}

// The soft shadow of Unity: each edge gives a hard shadow, and a corner gives a fin outside it. The fin starts at the
// corner and fades over the angle of the softness. First the box of the casters check, with the lamp at its left. The
// pixel at 23, 23 is nearer the lamp than the corner at 24, 24. The pixel at 48, 11 is just inside the hard shadow.
//
// Then a box with its top right corner cut, under a lamp above it at the left. The cut and the right side both face
// away from the lamp and meet at 32, 30. The pixel at 31, 28 is past the cut on a way through the box, near that corner
static void penumbras_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    lamp.shadow_softness = 0.25f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(EMBED_NULL, 0u) && (composed() == 1u),
              "the lamp of the soft shadows lights the surface");
    const embed_u32 open = red_at(23u, 23u);
    const CompositorEdge box[4] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {32.0f, 40.0f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u}};
    cli_check(casters_set(box, 4u) && (composed() == 1u) && (red_at(23u, 23u) == open) &&
                  (at_raster(48u, 11u) == 0xff000000u),
              "a soft shadow starts at the corner of its caster and keeps its core to the edge of the hard shadow");
    lamp.x = 8.5f;
    lamp.y = 20.5f;
    const CompositorEdge cut[5] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                   {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                   {32.0f, 40.0f, 32.0f, 30.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                   {32.0f, 30.0f, 28.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u},
                                   {28.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 5u}};
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(cut, 5u) && (composed() == 1u) &&
                  (at_raster(31u, 28u) == 0xff000000u),
              "a soft shadow lets no light through where two edges that face away from the lamp meet");
    cli_check(casters_set(EMBED_NULL, 0u), "the casters of the soft shadows go");
}

// The content layer recorded as a gray fill of the whole surface and the image `image`, 2 by 2, at `x`, `y`. The image
// has the shadow role `shadow` and the cutoff `cutoff`
static int role_recorded(embed_u32 image, embed_i32 x, embed_i32 y, embed_u32 shadow, embed_u32 cutoff)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    const int filled_in =
        EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor, .surface = 0u,
                   .layer = COMPOSITOR_CONTENT, .x = 0, .y = 0, .width = COMPOSITOR_FIXED(TEST_WIDTH),
                   .height = COMPOSITOR_FIXED(TEST_HEIGHT), .color = TEST_GRAY);
    const int recorded =
        EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor, .surface = 0u,
                   .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(x), .y = COMPOSITOR_FIXED(y), .image = image,
                   .width = 2u, .height = 2u, .light = COMPOSITOR_LIGHT_NONE, .shadow = shadow, .cutoff = cutoff);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    return filled_in && recorded;
}

// The passes of Unity's Shadow2D shader, with the lamp at the left of a box caster with no fill. A command behind the
// box at 44, 30 takes the shadow, unless it is the renderer of a caster without self shadows. A self command is dark
// in the open light too. The shadow of a caster with self shadows does not fall on the stencil. A cutoff above the
// alpha of an unshadowed command leaves its pixels in the shadow. A cutoff at its alpha or below takes them out, less
// the share that the unshadow plane does not cover
static void roles_checked(void)
{
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    const CompositorEdge box[4] = {{24.0f, 24.0f, 24.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {24.0f, 40.0f, 32.0f, 40.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {32.0f, 40.0f, 32.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u},
                                   {32.0f, 24.0f, 24.0f, 24.0f, TEST_ALL, 1u, 0u, 0u, 0u, 4u}};
    cli_check(role_recorded(0u, 44, 30, COMPOSITOR_SHADOW_TAKES, 0u) && lamps_set(&lamp, 1u, EMBED_NULL, 0u) &&
                  casters_set(box, 4u) && (composed() == 1u) && (at_raster(44u, 30u) == 0xff000000u),
              "a command that is no caster's renderer takes the shadow");
    cli_check(role_recorded(0u, 44, 30, COMPOSITOR_SHADOW_UNSHADOWED, 26u) && casters_set(EMBED_NULL, 0u) &&
                  (composed() == 1u) && (red_at(44u, 30u) > 0u),
              "the renderer of a caster draws in the light of the lamp with no casters");
    const embed_u32 open = red_at(44u, 30u);
    cli_check(casters_set(box, 4u) && (composed() == 1u) && (red_at(44u, 30u) == open) &&
                  (at_raster(48u, 32u) == 0xff000000u),
              "the renderer of a caster without self shadows stays lit in the shadow, and the fill beside it does not");
    cli_check(role_recorded(0u, 44, 8, COMPOSITOR_SHADOW_SELF, 26u) && (composed() == 1u) &&
                  (at_raster(44u, 8u) == 0xff000000u) && (red_at(48u, 8u) > 0u),
              "the renderer of a caster with self shadows is dark in the open light");
    CompositorEdge self[4];
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        self[at] = box[at];
        self[at].self = 1u;
    }
    cli_check(role_recorded(0u, 44, 30, COMPOSITOR_SHADOW_UNSHADOWED, 26u) && casters_set(self, 4u) &&
                  (composed() == 1u) && (red_at(44u, 30u) == open),
              "the shadow of a caster with self shadows does not fall on the stencil");
    cli_check(role_recorded(4u, 44, 30, COMPOSITOR_SHADOW_UNSHADOWED, 0x90u) && casters_set(box, 4u) &&
                  (composed() == 1u) && (at_raster(44u, 30u) == 0xff000000u),
              "a cutoff above the alpha of an unshadowed command leaves its pixels in the shadow");
    cli_check(role_recorded(4u, 44, 30, COMPOSITOR_SHADOW_UNSHADOWED, 0x40u) && (composed() == 1u) &&
                  (red_at(44u, 30u) > 0u) && (red_at(44u, 30u) < open),
              "a cutoff at the alpha of an unshadowed command lets through the light that its cover holds back");
    cli_check(!EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                          .surface = 0u, .layer = COMPOSITOR_CONTENT, .image = 0u, .width = 2u, .height = 2u,
                          .shadow = COMPOSITOR_SHADOW_SELF + 1u) &&
                  !EMBED_CALL(compositor_compositor_record.capsule, CompositorCapsuleCfg, .compositor = &s_compositor,
                              .surface = 0u, .layer = COMPOSITOR_CONTENT, .cutoff = 256u),
              "a region or a capsule refuses a shadow role or a cutoff past its table");
    cli_check(casters_set(EMBED_NULL, 0u), "the casters of the roles go");
}

// Two edges with no shape, one above and one below the way from the lamp to the pixel at 48, 32. The pixel lies in
// the fin of each, at about 0.6 of a shadow. The shadows join by their greatest, and so some light comes through
static void greatest_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = spot_lamp(8.5f, 32.5f, 80.0f);
    lamp.falloff_strength = 0.0f;
    lamp.shadow_strength = 1.0f;
    lamp.shadow_softness = 1.0f;
    const CompositorEdge pair[2] = {{24.0f, 31.0f, 24.0f, 22.0f, TEST_ALL, 1u, 0u, 0u, 0u, 0u},
                                    {24.0f, 43.0f, 24.0f, 34.0f, TEST_ALL, 1u, 0u, 0u, 0u, 0u}};
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(pair, 2u) && (composed() == 1u) &&
                  (red_at(48u, 32u) > 0u),
              "the shadows of two casters join by their greatest, not by their sum");
    cli_check(casters_set(EMBED_NULL, 0u), "the casters of the greatest go");
}

static void normals_checked(void)
{
    CompositorLamp lamp = spot_lamp(40.5f, 8.5f, 64.0f);
    lamp.falloff_strength = 0.0f;
    cli_check(region_recorded(2u, 0u) && lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u),
              "a region with a normal map draws in the light of a spot");
    const embed_u32 whole = red_at(9u, 9u);
    lamp.normals = COMPOSITOR_NORMALS_ACCURATE;
    lamp.normal_distance = 4.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(9u, 9u) < whole) &&
                  (red_at(9u, 9u) > 0u),
              "a flat normal takes less of a low lamp off to its side");
    // A lamp over the pixel 9, 9, of the radius 16. Its whole box runs from -6.5 to 25.5 on each axis. From each
    // corner, the way to the lamp points 16 across, 16 down and 4 out. Thus its unit part out of the plane is 4
    // over 22.98
    lamp = spot_lamp(9.5f, 9.5f, 16.0f);
    lamp.falloff_strength = 0.0f;
    lamp.normals = COMPOSITOR_NORMALS_ACCURATE;
    lamp.normal_distance = 4.0f;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u), "an accurate lamp over a flat normal draws");
    const embed_u32 over = red_at(9u, 9u);
    lamp.normals = COMPOSITOR_NORMALS_FAST;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u), "a fast lamp over a flat normal draws");
    const float share = (float)red_at(9u, 9u) / (float)over;
    cli_check((over > 0x30u) && (share > 0.15f) && (share < 0.20f),
              "a fast lamp blends the ways at the corners of its whole box, not cut to the surface, as Unity's "
              "vertices give them");
}

static void volumes_checked(void)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    CompositorLamp lamp = spot_lamp(32.5f, 32.5f, 16.0f);
    lamp.volume = 0.5f;
    lamp.volume_color = 0x00ffffffu;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(32u, 32u) > 0x10u) &&
                  (at_raster(32u, 60u) == TEST_CLEAR),
              "a volume lights the empty space of its top layer, and not past its radius");
    lamp.volume_color = 0x000000ffu;
    cli_check(lamps_set(&lamp, 1u, EMBED_NULL, 0u) && (composed() == 1u) && (red_at(32u, 32u) == 0x10u) &&
                  ((at_raster(32u, 32u) & 0xffu) > 0x10u),
              "a volume takes its volume color and not the color of its lamp");
    cli_check(lamps_set(EMBED_NULL, 0u, EMBED_NULL, 0u) && (s_compositor.surface[0].lamp_layers == 0u) &&
                  (composed() == 1u) && (at_raster(32u, 32u) == TEST_CLEAR),
              "with no lamp the surface draws its layers unlit");
    cli_check(region_recorded(0u, 0u) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "a layer with no lamp draws a region as it is");
}

// The content layer recorded as the image 0, 2 by 2, at 8, 20, 32, 44 and 50 across and 8 down. The first and the third
// have the rendering layer 1, and the second has the rendering layer 2. The fourth is unlit, and the fifth has each
// rendering layer
static int renderings_recorded(void)
{
    static const embed_i32 across[5] = {8, 20, 32, 44, 50};
    static const embed_u32 rendering[5] = {1u, 2u, 1u, 1u, 0u};
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    int recorded = 1;
    for (embed_u32 at = 0u; at < 5u; at += 1u)
    {
        recorded = recorded &&
                   EMBED_CALL(compositor_compositor_record.region, CompositorRegionCfg, .compositor = &s_compositor,
                              .surface = 0u, .layer = COMPOSITOR_CONTENT, .x = COMPOSITOR_FIXED(across[at]),
                              .y = COMPOSITOR_FIXED(8), .image = 0u, .width = 2u, .height = 2u,
                              .light = COMPOSITOR_LIGHT_NONE, .rendering = rendering[at], .unlit = at == 3u);
    }
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    return recorded;
}

// A lamp lights a region only where they share a rendering layer, as the light of Unity 6 tests its rendering layer
// mask. The compositor of the check keeps the light of one set. Thus the third region makes the light of its set again.
// An unlit region keeps its own color under each lamp
static void renderings_checked(void)
{
    CompositorLamp pair[2] = {global_lamp(0u, 0.5f), global_lamp(0u, 0.25f)};
    pair[0].rendering = 1u;
    pair[1].rendering = 2u;
    cli_check(renderings_recorded() && lamps_set(pair, 2u, EMBED_NULL, 0u) && (composed() == 1u) &&
                  (at_raster(9u, 9u) == 0xff202020u) && (at_raster(21u, 9u) == 0xff101010u) &&
                  (at_raster(33u, 9u) == 0xff202020u),
              "each region takes the light of the lamps of its rendering layers alone, in the order of the layer");
    cli_check((at_raster(45u, 9u) == 0xff404040u) && (at_raster(51u, 9u) == 0xff303030u),
              "an unlit region keeps its color, and a region of each rendering layer takes the light of both lamps");
    const CompositorLimitsCfg limits = {TEST_WIDTH, TEST_HEIGHT, 64u, 4u,  16u,
                                        64u,        2u,          64u, 64u, COMPOSITOR_LIGHT_SETS + 1u};
    cli_check(compositor_compositor.bytes(&limits) == 0ULL,
              "a compositor that keeps the light of more sets than COMPOSITOR_LIGHT_SETS has no size");
    cli_check(lamps_set(EMBED_NULL, 0u, EMBED_NULL, 0u) && region_recorded(0u, 0u), "the lamps of the check go");
}

// the lamps of surface 0 set to `lamp` alone, with the default styles and the HDR emulation scale `scale`
static int scaled_set(const CompositorLamp *lamp, float scale)
{
    return EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                      .lamps = lamp, .count = 1u, .hdr_scale = scale);
}

// The HDR emulation scale of Unity keeps the light of a style at the scale at most, in 255 steps of it. Without a
// scale, the light is whole. A gray of 0x40 under a light of 2 is 0x80 whole, and 0x40 under a scale of 1
static void hdrs_checked(void)
{
    CompositorLamp lamp = global_lamp(0u, 2.0f);
    cli_check(region_recorded(0u, 0u) && scaled_set(&lamp, 0.0f) && (composed() == 1u) &&
                  (at_raster(9u, 9u) == 0xff808080u),
              "with no HDR emulation scale, a light of 2 doubles the color");
    cli_check(scaled_set(&lamp, 1.0f) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff404040u),
              "an HDR emulation scale of 1 keeps the light of the style at 1");
    lamp.intensity = 0.25f;
    cli_check(scaled_set(&lamp, 32767.0f) && (composed() == 1u) && (at_raster(9u, 9u) == 0xff000000u),
              "the light steps in 255 levels of the scale: a light of 0.25 is below half of the first level");
    cli_check(!scaled_set(&lamp, 0.5f) && (s_compositor.surface[0].hdr_scale == 32767.0f),
              "an HDR emulation scale below 1 is a refusal, and the scale before it stays");
    cli_check(lamps_set(EMBED_NULL, 0u, EMBED_NULL, 0u) && (s_compositor.surface[0].hdr_scale == 0.0f),
              "the lamps of the check go, and the scale with them");
}

// the lamps of surface 0 set to `lamp` alone, with the default styles and the light render scale `scale`
static int texels_set(const CompositorLamp *lamp, float scale)
{
    return EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                      .lamps = lamp, .count = 1u, .light_scale = scale);
}

// The light render scale of Unity makes the light at the centers of the texels of a smaller light texture. Each pixel
// blends the four texels about it. At 1/16, the 64 pixels of a side have 4 texels of 16 pixels. A spot of radius 8 at
// 8, 8 lights the first texel whole and no other. The corner of the surface reads that texel alone. The pixel 16, 8
// lies 0.53125 of a texel across and 0.03125 down from its center: 0x80 times 0.46875 times 0.96875 is 58
static void texels_checked(void)
{
    filled(TEST_GRAY);
    CompositorLamp lamp = global_lamp(0u, 1.0f);
    cli_check(texels_set(&lamp, 0.5f) && (composed() == 1u) && (at_raster(0u, 0u) == TEST_GRAY) &&
                  (at_raster(37u, 50u) == TEST_GRAY) && (at_raster(63u, 63u) == TEST_GRAY),
              "a global lamp at a light render scale of a half lights each pixel as it does whole");
    lamp = spot_lamp(8.0f, 8.0f, 8.0f);
    cli_check(texels_set(&lamp, 1.0f) && (composed() == 1u) && (at_raster(0u, 0u) == 0xff000000u) &&
                  (at_raster(16u, 8u) == 0xff000000u),
              "a whole light gives no light past the radius of a spot");
    cli_check(texels_set(&lamp, 0.0625f) && (composed() == 1u) && (at_raster(0u, 0u) == TEST_GRAY) &&
                  (red_at(16u, 8u) >= 57u) && (red_at(16u, 8u) <= 59u) && (at_raster(40u, 40u) == 0xff000000u),
              "at a light render scale of 1/16, each pixel blends the texels about it, and a corner reads its texel");
    cli_check(!texels_set(&lamp, 0.05f) && !texels_set(&lamp, 1.5f) && (s_compositor.surface[0].light_scale == 0.0625f),
              "a light render scale below 1/16 or past 1 is a refusal, and the scale before it stays");
    cli_check(lamps_set(EMBED_NULL, 0u, EMBED_NULL, 0u) && (s_compositor.surface[0].light_scale == 1.0f),
              "the lamps of the check go, and the light is whole again");
}

static unsigned long long s_clock;

// a clock that moves one nanosecond at each read
static unsigned long long clock_read(void)
{
    s_clock += 1ULL;
    return s_clock;
}

// A profile takes the time of each step of the light of a lit layer. The clock of the check moves at each read. Thus
// a step that reads it at its start and at its end takes one. The field inside the color takes none of the color
static void profiles_checked(void)
{
    CompositorProfile profile = {.clock_ns = clock_read};
    s_compositor.profile = &profile;
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
               .rect = {0, 0, (embed_i32)TEST_WIDTH, (embed_i32)TEST_HEIGHT});
    const CompositorLamp lamp = global_lamp(0u, 1.0f);
    const int lit = lamps_set(&lamp, 1u, EMBED_NULL, 0u);
    filled(TEST_GRAY);
    const embed_u32 made = composed();
    cli_check(lit && (made == 1u) && (profile.ns[COMPOSITOR_PROFILE_PLANES] == 1ULL) &&
                  (profile.ns[COMPOSITOR_PROFILE_FIELD] == 1ULL) && (profile.ns[COMPOSITOR_PROFILE_COLOR] == 2ULL) &&
                  (profile.ns[COMPOSITOR_PROFILE_VOLUME] == 1ULL),
              "a profile takes the time of each step of a lit tile, and the color holds no time of the field");
    const unsigned long long reads = s_clock;
    s_compositor.profile = EMBED_NULL;
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
               .rect = {0, 0, (embed_i32)TEST_WIDTH, (embed_i32)TEST_HEIGHT});
    (void)composed();
    cli_check(s_clock == reads, "a compositor with no profile reads no clock");
}

// The side of the wide surface in pixels, and its tiles
#define WIDE 256u
#define WIDE_TILES 16u

static embed_u32 s_wide[2][WIDE * WIDE];

// the dirty tiles of the wide surface made into the raster `at` of the two
static embed_u32 wide_composed(embed_u32 at)
{
    Raster raster = {WIDE, WIDE, s_wide[at], EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    return EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                      .raster = &raster);
}

// every tile of the wide surface drawn again into the raster `at`, where no lamp reads a light that it kept
static void wide_whole(embed_u32 at)
{
    const embed_u32 light_tiles = s_compositor.limits.light_tiles;
    s_compositor.limits.light_tiles = 0u;
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
               .rect = {0, 0, (embed_i32)WIDE, (embed_i32)WIDE});
    (void)wide_composed(at);
    s_compositor.limits.light_tiles = light_tiles;
}

// a box of 12 by 12 at x, y whose edges cast, put at the place `first` of `edges`. Its shape fills the planes
static void wide_box(CompositorEdge *edges, embed_u32 first, float x, float y)
{
    const float across[5] = {x, x, x + 12.0f, x + 12.0f, x};
    const float down[5] = {y, y + 12.0f, y + 12.0f, y, y};
    for (embed_u32 at = 0u; at < 4u; at += 1u)
    {
        edges[first + at] = (CompositorEdge){.x0 = across[at],
                                             .y0 = down[at],
                                             .x1 = across[at + 1u],
                                             .y1 = down[at + 1u],
                                             .layers = TEST_ALL,
                                             .cast = 1u,
                                             .fills = 1u,
                                             .first = first,
                                             .count = 4u};
    }
}

// The count of the pixels of the two rasters that differ by more than `most` on a channel. The second raster is `moved`
// pixels to the right of the first
static embed_u32 wide_apart(embed_u32 moved, embed_u32 most)
{
    embed_u32 apart = 0u;
    for (embed_u32 y = 0u; y < WIDE; y += 1u)
    {
        for (embed_u32 x = 0u; (x + moved) < WIDE; x += 1u)
        {
            const embed_u32 one = s_wide[0][(y * WIDE) + x];
            const embed_u32 other = s_wide[1][(y * WIDE) + x + moved];
            int differs = 0;
            for (embed_u32 shift = 0u; shift < 24u; shift += 8u)
            {
                const embed_u32 low = (one >> shift) & 0xffu;
                const embed_u32 high = (other >> shift) & 0xffu;
                differs |= ((low > high) ? (low - high) : (high - low)) > most;
            }
            apart += differs ? 1u : 0u;
        }
    }
    return apart;
}

static int wide_lamp_set(const CompositorLamp *lamp, float light_scale)
{
    return EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                      .lamps = lamp, .count = 1u, .points = EMBED_NULL, .point_count = 0u, .styles = EMBED_NULL,
                      .light_scale = light_scale);
}

// The lamps of the check of the changed casters. A hard spot, a soft spot, a soft spot with a shadow length, an aimed
// lamp, and a soft aimed lamp with a shadow length
static CompositorLamp wide_lamp(embed_u32 at)
{
    CompositorLamp lamp = spot_lamp(20.5f, 40.5f, 400.0f);
    lamp.shadow_strength = 1.0f;
    lamp.shadow_softness = ((at == 1u) || (at == 2u) || (at == 4u)) ? 0.3f : 0.0f;
    lamp.shadow_length = ((at == 2u) || (at == 4u)) ? 50.0f : 0.0f;
    lamp.shadow_back = (at == 4u) ? 1.0f : 0.0f;
    lamp.shadow_way_x = (at >= 3u) ? 0.4f : 0.0f;
    lamp.shadow_way_y = (at >= 3u) ? 0.9f : 0.0f;
    return lamp;
}

// A caster that moves draws again the tiles that its shadow leaves and enters, and no other tile. The pixels are those
// of a whole draw. The same scene 17 pixels to the right falls on other tiles and gives the same pixels
static void changes_checked(void)
{
    const CompositorLimitsCfg limits = {WIDE, WIDE, 64u, 4u, 16u, 64u, 2u, 64u, 64u, 1u, 20u};
    const CompositorRoomCfg room = {&s_compositor, s_room[1], EMBED_SIZEOF(s_room[1]), 8u, 16u, 16u};
    s_compositor = (Compositor){0};
    cli_check((compositor_compositor.bytes(&limits) <= EMBED_SIZEOF(s_block)) &&
                  EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor,
                             .limits = limits, .block = s_block, .bytes = EMBED_SIZEOF(s_block)) &&
                  compositor_lamp.roomed(&room) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                             .width = WIDE, .height = WIDE, .clear = TEST_CLEAR),
              "a surface of sixteen tiles opens");
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CONTENT);
    (void)EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT, .x = 0, .y = 0, .width = COMPOSITOR_FIXED(WIDE),
                     .height = COMPOSITOR_FIXED(WIDE), .color = 0xffffffffu);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_CONTENT);
    int fewer = 1;
    int same = 1;
    int drawn = 1;
    int shifted = 1;
    for (embed_u32 at = 0u; at < 10u; at += 1u)
    {
        CompositorLamp lamp = wide_lamp(at % 5u);
        const float light_scale = (at < 5u) ? 1.0f : 0.5f;
        CompositorEdge edges[12];
        // the box in the middle moves, and the box before it and the box after it stay
        wide_box(edges, 0u, 30.0f, 200.0f);
        wide_box(edges, 4u, 150.0f, 100.0f);
        wide_box(edges, 8u, 60.0f, 90.0f);
        drawn &= wide_lamp_set(&lamp, light_scale) && casters_set(edges, 12u);
        wide_whole(0u);
        for (embed_u32 step = 0u; step < 6u; step += 1u)
        {
            wide_box(edges, 4u, 150.0f + (7.0f * (float)step), 101.0f + (3.0f * (float)step));
            drawn &= casters_set(edges, 12u);
            const embed_u32 made = wide_composed(0u);
            fewer &= (made > 0u) && (made < WIDE_TILES);
            wide_whole(1u);
            same &= wide_apart(0u, 0u) == 0u;
        }
        // the box in the middle goes, and the shape after it has another first edge
        wide_box(edges, 4u, 60.0f, 90.0f);
        drawn &= casters_set(edges, 8u);
        const embed_u32 left = wide_composed(0u);
        fewer &= (left > 0u) && (left < WIDE_TILES);
        wide_whole(1u);
        same &= wide_apart(0u, 0u) == 0u;
        if (at < 5u)
        {
            wide_box(edges, 0u, 47.0f, 200.0f);
            wide_box(edges, 4u, 77.0f, 90.0f);
            lamp.x += 17.0f;
            drawn &= wide_lamp_set(&lamp, light_scale) && casters_set(edges, 8u);
            wide_whole(1u);
            shifted &= wide_apart(17u, 1u) == 0u;
        }
    }
    cli_check(drawn, "each lamp and each set of casters is taken");
    cli_check(fewer, "a caster that changes draws some tiles again, and not each tile that the lamp lights");
    cli_check(same, "the tiles that a changed caster draws again give the pixels of a whole draw");
    cli_check(shifted, "the shadows are the same where the tiles cut them at other places");
}

// The wide surface after changes_checked, with two lamps and two boxes, drawn whole four times. The first draw lights
// each tile, the second keeps the light, and the third reads it. A box that moves lights only the tiles of its shadow
// again. A color of the content that changes lights no tile again
static void kept_checked(void)
{
    CompositorProfile profile = {.clock_ns = clock_read};
    CompositorLamp lamps[2] = {wide_lamp(1u), wide_lamp(0u)};
    lamps[1].x = 240.5f;
    lamps[1].outer_radius = 60.0f;
    CompositorEdge edges[8];
    wide_box(edges, 0u, 60.0f, 90.0f);
    wide_box(edges, 4u, 200.0f, 200.0f);
    int drawn = lamps_set(lamps, 2u, EMBED_NULL, 0u) && casters_set(edges, 8u);
    s_compositor.profile = &profile;
    embed_u32 kept[3] = {0u, 0u, 0u};
    for (embed_u32 at = 0u; at < 3u; at += 1u)
    {
        profile.lamps_lit = 0u;
        profile.lamps_kept = 0u;
        EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
                   .rect = {0, 0, (embed_i32)WIDE, (embed_i32)WIDE});
        drawn &= wide_composed(0u) == WIDE_TILES;
        kept[at] = profile.lamps_kept;
    }
    const embed_u32 lit = profile.lamps_lit;
    s_compositor.profile = EMBED_NULL;
    wide_whole(1u);
    cli_check(drawn && (lit > WIDE_TILES) && (kept[0] == 0u) && (kept[1] == 0u) && (kept[2] == lit) &&
                  (wide_apart(0u, 0u) == 0u),
              "a tile keeps the light of a lamp from the second draw, and the third draw gives the same pixels");
    s_compositor.profile = &profile;
    profile.lamps_lit = 0u;
    profile.lamps_kept = 0u;
    wide_box(edges, 4u, 204.0f, 200.0f);
    drawn = casters_set(edges, 8u);
    (void)wide_composed(0u);
    s_compositor.profile = EMBED_NULL;
    wide_whole(1u);
    cli_check(drawn && (profile.lamps_kept > 0u) && (profile.lamps_kept < profile.lamps_lit) &&
                  (wide_apart(0u, 0u) == 0u),
              "a caster that moves lights its own shadows again, and the other lamps of the tile keep their light");
    lamps[1].intensity = 0.5f;
    drawn = lamps_set(lamps, 2u, EMBED_NULL, 0u);
    (void)wide_composed(0u);
    wide_whole(1u);
    cli_check(drawn && (wide_apart(0u, 0u) == 0u), "a lamp that changes gives its new light");
}

// A spot lights its cone and nothing out of it, for narrow and wide cones that face eight ways. A box that moves out of
// the cone draws only the tiles of its own shape again. The pixels are those of a whole draw, and those of the same
// scene on other tiles
static void cones_checked(void)
{
    int dark = 1;
    int still = 1;
    int same = 1;
    int drawn = 1;
    const float facing_x[8] = {1.0f, 0.7f, 0.0f, -0.7f, -1.0f, -0.7f, 0.0f, 0.7f};
    const float facing_y[8] = {0.0f, 0.7f, 1.0f, 0.7f, 0.0f, -0.7f, -1.0f, -0.7f};
    const float angle[3] = {70.0f, 178.0f, 250.0f};
    for (embed_u32 at = 0u; at < 24u; at += 1u)
    {
        CompositorLamp lamp = spot_lamp(127.5f, 129.5f, 120.0f);
        lamp.shadow_strength = 1.0f;
        lamp.shadow_softness = 0.3f;
        lamp.facing_x = facing_x[at % 8u];
        lamp.facing_y = facing_y[at % 8u];
        lamp.inner_angle = 0.0f;
        lamp.outer_angle = angle[at / 8u];
        // a box behind the lamp, out of the cone, and a box ahead of it
        const float behind_x = 121.5f - (lamp.facing_x * 50.0f);
        const float behind_y = 123.5f - (lamp.facing_y * 50.0f);
        CompositorEdge edges[8];
        wide_box(edges, 0u, 121.5f + (lamp.facing_x * 50.0f), 123.5f + (lamp.facing_y * 50.0f));
        wide_box(edges, 4u, behind_x, behind_y);
        drawn &= lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(edges, 8u);
        wide_whole(0u);
        // each pixel out of the cone and more than a pixel from its sides is dark, and one ahead of the lamp is lit
        const embed_u32 back_x = (embed_u32)(127.5f - (lamp.facing_x * 40.0f));
        const embed_u32 back_y = (embed_u32)(129.5f - (lamp.facing_y * 40.0f));
        const embed_u32 ahead_x = (embed_u32)(127.5f + (lamp.facing_x * 30.0f));
        const embed_u32 ahead_y = (embed_u32)(129.5f + (lamp.facing_y * 30.0f));
        dark &= ((s_wide[0][(back_y * WIDE) + back_x] & 0xffffffu) == 0u) &&
                ((s_wide[0][(ahead_y * WIDE) + ahead_x] & 0xffffffu) != 0u);
        // the box behind moves by a pixel. Its planes change its own tiles, and no other tile draws
        wide_box(edges, 4u, behind_x + 1.0f, behind_y);
        drawn &= casters_set(edges, 8u);
        still &= wide_composed(0u) <= 4u;
        wide_whole(1u);
        same &= wide_apart(0u, 0u) == 0u;
        // the scene 17 pixels to the right falls on other tiles
        lamp.x += 17.0f;
        wide_box(edges, 0u, 138.5f + (lamp.facing_x * 50.0f), 123.5f + (lamp.facing_y * 50.0f));
        wide_box(edges, 4u, behind_x + 18.0f, behind_y);
        drawn &= lamps_set(&lamp, 1u, EMBED_NULL, 0u) && casters_set(edges, 8u);
        wide_whole(1u);
        same &= wide_apart(17u, 1u) == 0u;
    }
    cli_check(drawn && dark, "a spot lights ahead of it in its cone, and is dark behind it");
    cli_check(still, "a caster out of the cone of a spot draws only its own tiles again");
    cli_check(same, "the light of a cone is the same where the tiles cut it at other places");
}

// The workers of the check, and the draws of its scene
#define LANES_WORKERS 8u
#define LANES_DRAWS 40u

static unsigned char s_lanes_block[1u << 25u];
static unsigned char s_lanes_room[1u << 18u];
static embed_u32 s_lanes_raster[LANES_DRAWS][WIDE * WIDE];

// The scene of the check of the workers, on a compositor of `workers` workers and `light_tiles` light tiles. Its boxes
// move and its lamps change from draw to draw, and some draws are whole. The first run writes the raster of each draw.
// Each other run compares its rasters with those. The answer is 1 where each call holds and each pixel is the same
static int lanes_run(embed_u32 workers, embed_u32 light_tiles, int first)
{
    const CompositorLimitsCfg limits = {.width_max = WIDE,
                                        .height_max = WIDE,
                                        .commands_max = 64u,
                                        .ring_max = 4u,
                                        .tiles_max = 32u,
                                        .atlas_side = 64u,
                                        .atlas_pages = 2u,
                                        .glyphs_max = 64u,
                                        .items_max = 64u,
                                        .lit = 1u,
                                        .light_tiles = light_tiles,
                                        .workers = workers};
    const CompositorRoomCfg room = {&s_compositor, s_lanes_room, EMBED_SIZEOF(s_lanes_room), 8u, 16u, 16u};
    s_compositor = (Compositor){0};
    // the pool has a tile for each cell of the backdrop, which is kept and which no lamp lights
    int same = (compositor_compositor.bytes(&limits) <= EMBED_SIZEOF(s_lanes_block)) &&
               EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                          .block = s_lanes_block, .bytes = EMBED_SIZEOF(s_lanes_block)) &&
               compositor_lamp.roomed(&room) &&
               EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                          .width = WIDE, .height = WIDE, .clear = TEST_CLEAR, .retained = 1u << COMPOSITOR_BACKDROP);
    cli_check(same, "the compositor of the workers opens in its block");
    for (embed_u32 at = 0u; (at < LANES_DRAWS) && same; at += 1u)
    {
        const float moved = (float)((at < 20u) ? at : (40u - at));
        // the backdrop changes at each fourth draw, and the content at each draw
        const embed_u32 layers[2] = {COMPOSITOR_BACKDROP, COMPOSITOR_CONTENT};
        const embed_u32 sides[2] = {WIDE, 160u + (at % 7u)};
        const embed_u32 colors[2] = {0xff000000u | ((at / 4u) * 0x040404u), 0xffc0a080u};
        for (embed_u32 layer = 0u; layer < 2u; layer += 1u)
        {
            EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor,
                       .surface = 0u, .layer = layers[layer]);
            same &= EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor,
                               .surface = 0u, .layer = layers[layer], .x = 0, .y = 0,
                               .width = COMPOSITOR_FIXED(sides[layer]), .height = COMPOSITOR_FIXED(WIDE),
                               .color = colors[layer]);
            (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor,
                             .surface = 0u, .layer = layers[layer]);
        }
        // the first lamp changes at each tenth draw, and the second stays
        CompositorLamp lamps[2] = {wide_lamp((at / 10u) % 5u), wide_lamp(1u)};
        lamps[0].volume = 0.3f;
        lamps[0].volume_shadow = 0.8f;
        lamps[1].x = 230.5f;
        CompositorEdge edges[8];
        wide_box(edges, 0u, 60.0f + (3.0f * moved), 100.0f);
        wide_box(edges, 4u, 190.0f, 180.0f);
        same &= EMBED_CALL(compositor_lamp.set, CompositorLampsCfg, .compositor = &s_compositor, .surface = 0u,
                           .lamps = lamps, .count = 2u, .points = EMBED_NULL, .point_count = 0u, .styles = EMBED_NULL,
                           .light_scale = ((at / 5u) % 4u == 3u) ? 0.5f : 1.0f) &&
                casters_set(edges, 8u);
        if ((at % 3u) == 0u)
        {
            EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
                       .rect = {0, 0, (embed_i32)WIDE, (embed_i32)WIDE});
        }
        (void)wide_composed(0u);
        embed_u32 *const kept = s_lanes_raster[at];
        if (first)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = kept, .src = s_wide[0], .bytes = EMBED_SIZEOF(s_wide[0]));
        }
        same &=
            EMBED_CALL(memor.cmp, MemoriaCfg, .src = kept, .other = s_wide[0], .bytes = EMBED_SIZEOF(s_wide[0])) == 0;
    }
    return same;
}

// Any count of workers gives the pixels of one, with light tiles for each lamp, with too few, and with none
static void lanes_checked(void)
{
    cli_check(lanes_run(1u, 0u, 1), "one worker draws the scene of the check, and no lamp keeps its light");
    cli_check(lanes_run(1u, 48u, 0), "one worker gives the same pixels where the lamps keep their light");
    int same = 1;
    for (embed_u32 round = 0u; round < 6u; round += 1u)
    {
        same &= lanes_run(2u + (round * 2u), 48u, 0);
    }
    cli_check(same, "several workers give the pixels of one");
    same = 1;
    for (embed_u32 round = 0u; round < 6u; round += 1u)
    {
        same &= lanes_run(LANES_WORKERS, 5u, 0);
    }
    cli_check(same, "several workers that contend for five light tiles give the pixels of one");
    cli_check(lanes_run(LANES_WORKERS, 0u, 0), "several workers with no light tiles give the pixels of one");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    falloff_checked();
    placed_checked();
    globals_checked();
    moved_checked();
    masks_checked();
    shapes_checked();
    meshes_checked();
    casters_checked();
    reached_checked();
    shadow_material_checked();
    renderings_checked();
    hdrs_checked();
    texels_checked();
    outlines_checked();
    penumbras_checked();
    roles_checked();
    greatest_checked();
    normals_checked();
    volumes_checked();
    profiles_checked();
    changes_checked();
    kept_checked();
    cones_checked();
    lanes_checked();
    return cli_on_check();
}
