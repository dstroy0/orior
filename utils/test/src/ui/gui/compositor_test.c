// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// compositor_test.c: the check of the compositor, with no window. The compositor takes its place in a block.
//
// A surface opens all dirty. A compose makes the dirty tiles alone, and the same commands again change nothing. A fill
// covers each edge pixel by its 16.16 share, and the layers go in their order. The clip ring folds. A list that one
// surface records gives the same pixels on another surface. An image goes in, the retained tiles go back, and the
// vector blend gives the pixels of the scalar blend.
//
// Then the atlas. A reserved range finds its glyph by its place, and the hash finds a glyph past it. A run draws at
// its pens, and the same run again changes nothing. The contrast bands lift the text. A full atlas lets its oldest
// page go, and keeps the page that a range holds
#include "../../../../../includes/graphics/compositor/compositor.h"
#include "../cli/cli_check.h"

#define TEST_WIDTH 200u
#define TEST_HEIGHT 130u
#define TEST_CLEAR FORMATS_RGB(0x10u, 0x10u, 0x10u)
#define TEST_BACKDROP FORMATS_RGB(0x20u, 0x40u, 0x60u)
#define TEST_CONTENT FORMATS_RGB(0xc0u, 0x30u, 0x30u)
#define TEST_CURSOR FORMATS_RGB(0xf0u, 0xf0u, 0xf0u)
#define TEST_SENTINEL FORMATS_RGB(0x01u, 0x02u, 0x03u)
#define TEST_BLEND_PIXELS 1027u

static unsigned char s_block[1u << 20u];
static Compositor s_compositor;
static embed_u32 s_first[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_second[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_straight[TEST_WIDTH * TEST_HEIGHT];
static embed_u32 s_target[TEST_BLEND_PIXELS];
static embed_u32 s_scalar[TEST_BLEND_PIXELS];
static embed_u32 s_source[TEST_BLEND_PIXELS];
static unsigned char s_letter[4u * 5u];
static unsigned char s_half[1];
static unsigned char s_quarter[1] = {64u};
static unsigned char s_large[60u * 60u];
static const embed_u32 s_image[6] = {FORMATS_RGB(1u, 2u, 3u),    FORMATS_RGB(4u, 5u, 6u),
                                     FORMATS_RGB(7u, 8u, 9u),    FORMATS_RGB(10u, 11u, 12u),
                                     FORMATS_RGB(13u, 14u, 15u), FORMATS_RGB(16u, 17u, 18u)};

// the pixel at x, y of `pixels`, a raster of the check's width
static embed_u32 pixel(const embed_u32 *pixels, embed_u32 x, embed_u32 y)
{
    return pixels[(y * TEST_WIDTH) + x];
}

// `source` put over `target`, one pixel, by the scalar blend
static embed_u32 over(embed_u32 target, embed_u32 source)
{
    embed_u32 made = target;
    EMBED_CALL(compositor_blend.over_scalar, CompositorOverCfg, .target = &made, .source = &source, .count = 1u);
    return made;
}

// the layer `layer` of surface 0 recorded with one fill, 16.16 place and size, and ended: the tiles it marked
static embed_u32 filled(embed_u32 layer, embed_i32 x, embed_i32 y, embed_i32 width, embed_i32 height, embed_u32 color)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = layer);
    (void)EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = layer, .x = x, .y = y, .width = width, .height = height, .color = color);
    return EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                      .layer = layer);
}

// the dirty tiles of `surface` made into `pixels`
static embed_u32 composed(embed_u32 surface, embed_u32 *pixels)
{
    Raster raster = {TEST_WIDTH, TEST_HEIGHT, pixels, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    return EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor,
                      .surface = surface, .raster = &raster);
}

// the rectangle pushed on surface 0's clip ring
static void damaged(embed_i32 x, embed_i32 y, embed_i32 width, embed_i32 height)
{
    EMBED_CALL(compositor_compositor.damage, CompositorDamageCfg, .compositor = &s_compositor, .surface = 0u,
               .rect = (CompositorRect){x, y, width, height});
}

// whether the vector blend and the scalar blend give the same pixels over pixels of every alpha
static int blends_same(void)
{
    embed_u32 seed = 0x2545f491u;
    for (embed_u32 at = 0u; at < TEST_BLEND_PIXELS; at += 1u)
    {
        seed = (seed * 1664525u) + 1013904223u;
        const embed_u32 alpha = (seed >> 24u) & 0xffu;
        // a pixel multiplied by its alpha has no channel above its alpha
        const embed_u32 red = ((seed >> 16u) & 0xffu) % (alpha + 1u);
        const embed_u32 green = ((seed >> 8u) & 0xffu) % (alpha + 1u);
        const embed_u32 blue = (seed & 0xffu) % (alpha + 1u);
        s_source[at] = (alpha << 24u) | (red << 16u) | (green << 8u) | blue;
        seed = (seed * 1664525u) + 1013904223u;
        s_target[at] = seed | 0xff000000u;
        s_scalar[at] = s_target[at];
    }
    EMBED_CALL(compositor_blend.over, CompositorOverCfg, .target = s_target, .source = s_source,
               .count = TEST_BLEND_PIXELS);
    EMBED_CALL(compositor_blend.over_scalar, CompositorOverCfg, .target = s_scalar, .source = s_source,
               .count = TEST_BLEND_PIXELS);
    int same = 1;
    for (embed_u32 at = 0u; at < TEST_BLEND_PIXELS; at += 1u)
    {
        same &= (s_target[at] == s_scalar[at]);
    }
    return same;
}

// `color` with each channel scaled by `cover` of 256, as the compositor scales a covered pixel
static embed_u32 covered(embed_u32 color, embed_u32 cover)
{
    const embed_u32 red_blue = (((color & 0x00ff00ffu) * cover) >> 8u) & 0x00ff00ffu;
    const embed_u32 alpha_green = ((((color >> 8u) & 0x00ff00ffu) * cover) >> 8u) & 0x00ff00ffu;
    return (cover >= 256u) ? color : (red_blue | (alpha_green << 8u));
}

// the glyph layer of surface 0 recorded with the run `glyphs` in `color`, and ended: the tiles it marked
static embed_u32 ran(const CompositorGlyph *glyphs, embed_u32 count, embed_u32 color)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_GLYPHS);
    (void)EMBED_CALL(compositor_compositor_record.glyphs, CompositorGlyphsCfg, .compositor = &s_compositor,
                     .surface = 0u, .layer = COMPOSITOR_GLYPHS, .color = color, .glyphs = glyphs, .count = count);
    return EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                      .layer = COMPOSITOR_GLYPHS);
}

// the glyph `glyph` of face 0 at size 12 baked at `phase` from `coverage`: its entry
static embed_u32 baked(embed_u32 face, embed_u32 glyph, embed_u32 phase, const unsigned char *coverage, embed_u32 width,
                       embed_u32 height)
{
    return EMBED_CALL(compositor_atlas.bake, CompositorGlyphBakeCfg, .compositor = &s_compositor, .face = face,
                      .size = 12u, .glyph = glyph, .phase = phase, .coverage = coverage, .width = width,
                      .height = height, .left = 1, .top = 5, .advance = COMPOSITOR_FIXED(6));
}

// the atlas's range, hash, runs and contrast bands, on surface 0 over its backdrop
static void glyphs_checked(void)
{
    for (embed_u32 at = 0u; at < EMBED_SIZEOF(s_letter); at += 1u)
    {
        s_letter[at] = 255u;
    }
    s_half[0] = 128u;
    const CompositorGlyphFindCfg first = {&s_compositor, 0u, 12u, 'A', 0u};
    cli_check(EMBED_CALL(compositor_atlas.range, CompositorGlyphRangeCfg, .compositor = &s_compositor, .face = 0u,
                         .size = 12u, .first = 'A', .count = 4u) &&
                  (compositor_atlas.find(&first) == COMPOSITOR_NO_GLYPH),
              "a range is reserved, and a glyph of it not yet baked is found as none");
    const embed_u32 letter = baked(0u, 'A', 0u, s_letter, 4u, 5u);
    const embed_u32 second = baked(0u, 'B', 2u, s_letter, 4u, 5u);
    const CompositorGlyphFindCfg second_find = {&s_compositor, 0u, 12u, 'B', 2u};
    cli_check((letter == 0u) && (second == ((1u * COMPOSITOR_PHASES) + 2u)) &&
                  (compositor_atlas.find(&first) == letter) && (compositor_atlas.find(&second_find) == second),
              "a range's glyph takes the entry at its place in the range, four places a glyph");
    const embed_u32 hashed = baked(1u, 1000u, 0u, s_half, 1u, 1u);
    const CompositorGlyphFindCfg hashed_find = {&s_compositor, 1u, 12u, 1000u, 0u};
    cli_check((hashed >= (4u * COMPOSITOR_PHASES)) && (compositor_atlas.find(&hashed_find) == hashed),
              "a glyph past the ranges takes an entry after them and is found by the hash");
    // the same glyph baked again with other coverage: it keeps its box, and the page's skyline does not grow
    const CompositorGlyphEntry kept = s_compositor.entry[hashed];
    const embed_u32 segments_kept = s_compositor.page[kept.page].skyline.segments;
    const embed_u32 side = s_compositor.limits.atlas_side;
    const unsigned char *const kept_byte =
        s_compositor.coverage + ((embed_u64)kept.page * side * side) + ((embed_u64)kept.y * side) + kept.x;
    const embed_u32 again = baked(1u, 1000u, 0u, s_quarter, 1u, 1u);
    const CompositorGlyphEntry rebaked = s_compositor.entry[hashed];
    cli_check((again == hashed) && (rebaked.page == kept.page) && (rebaked.x == kept.x) && (rebaked.y == kept.y) &&
                  (s_compositor.page[kept.page].skyline.segments == segments_kept) && (*kept_byte == 64u) &&
                  (compositor_atlas.find(&hashed_find) == hashed),
              "a glyph baked again writes its new coverage over its own box, and takes no new room");
    (void)baked(1u, 1000u, 0u, s_half, 1u, 1u);

    const CompositorGlyph run[2] = {{COMPOSITOR_FIXED(10), COMPOSITOR_FIXED(40), letter},
                                    {COMPOSITOR_FIXED(16), COMPOSITOR_FIXED(40), second}};
    cli_check((ran(run, 2u, TEST_CURSOR) == 1u) && (composed(0u, s_first) == 1u) &&
                  (pixel(s_first, 11u, 35u) == TEST_CURSOR) && (pixel(s_first, 14u, 39u) == TEST_CURSOR) &&
                  (pixel(s_first, 17u, 35u) == TEST_CURSOR) && (pixel(s_first, 10u, 35u) == TEST_BACKDROP) &&
                  (pixel(s_first, 11u, 40u) == TEST_BACKDROP),
              "a run draws each glyph's box from its pen: left of it by its left, up from the baseline by its top");
    const CompositorGlyph other[2] = {{COMPOSITOR_FIXED(10), COMPOSITOR_FIXED(40), letter},
                                      {COMPOSITOR_FIXED(16), COMPOSITOR_FIXED(40), letter}};
    cli_check((ran(run, 2u, TEST_CURSOR) == 0u) && (ran(other, 2u, TEST_CURSOR) == 1u),
              "a run recorded again marks nothing, and a run with another glyph in it marks its tile");
    Raster made_into = {TEST_WIDTH, TEST_HEIGHT, s_first, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    CompositorRect made = {0, 0, 0, 0};
    damaged(130, 70, 2, 2);
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &made_into, .made_out = &made);
    cli_check((made.x == 0) && (made.y == 0) && (made.width == 192) && (made.height == 128),
              "a compose gives the box of the tiles that it made");
    (void)EMBED_CALL(compositor_compositor.compose, CompositorComposeCfg, .compositor = &s_compositor, .surface = 0u,
                     .raster = &made_into, .made_out = &made);
    cli_check((made.width == 0) && (made.height == 0), "a compose that makes no tile gives an empty box");

    for (embed_u32 at = 0u; at < (TEST_WIDTH * TEST_HEIGHT); at += 1u)
    {
        s_straight[at] = TEST_BACKDROP;
    }
    Raster straight = {TEST_WIDTH, TEST_HEIGHT, s_straight, EMBED_NULL, 0ULL, 0ULL, {0, 0, 0, 0}};
    const CompositorRect all = {0, 0, TEST_WIDTH, TEST_HEIGHT};
    cli_check(EMBED_CALL(compositor_atlas.over, CompositorGlyphsCfg, .compositor = &s_compositor, .color = TEST_CURSOR,
                         .glyphs = other, .count = 2u, .raster = &straight, .clip = all) &&
                  (pixel(s_straight, 11u, 35u) == pixel(s_first, 11u, 35u)) &&
                  (pixel(s_straight, 17u, 35u) == pixel(s_first, 17u, 35u)) &&
                  (pixel(s_straight, 10u, 35u) == TEST_BACKDROP),
              "a run drawn straight over a raster gives the pixels of the compose");
    s_straight[(35u * TEST_WIDTH) + 11u] = TEST_BACKDROP;
    s_straight[(35u * TEST_WIDTH) + 17u] = TEST_BACKDROP;
    cli_check(EMBED_CALL(compositor_atlas.over, CompositorGlyphsCfg, .compositor = &s_compositor, .color = TEST_CURSOR,
                         .glyphs = other, .count = 2u, .raster = &straight,
                         .clip = (CompositorRect){0, 0, 16, TEST_HEIGHT}) &&
                  (pixel(s_straight, 11u, 35u) == pixel(s_first, 11u, 35u)) &&
                  (pixel(s_straight, 17u, 35u) == TEST_BACKDROP),
              "a run drawn straight puts nothing outside its clip");
    const CompositorGlyph unknown[1] = {{0, 0, s_compositor.limits.glyphs_max}};
    cli_check(!EMBED_CALL(compositor_atlas.over, CompositorGlyphsCfg, .compositor = &s_compositor, .color = TEST_CURSOR,
                          .glyphs = unknown, .count = 1u, .raster = &straight, .clip = all),
              "a run drawn straight refuses an entry that the atlas does not hold");

    const CompositorGlyph half_run[1] = {{COMPOSITOR_FIXED(30), COMPOSITOR_FIXED(40), hashed}};
    const embed_u32 white = FORMATS_RGB(0xffu, 0xffu, 0xffu);
    (void)ran(half_run, 1u, white);
    (void)composed(0u, s_first);
    const embed_u32 far = pixel(s_first, 31u, 35u);
    const embed_u32 near_color = FORMATS_RGB(0x28u, 0x48u, 0x68u);
    (void)ran(half_run, 1u, near_color);
    (void)composed(0u, s_first);
    const embed_u32 near = pixel(s_first, 31u, 35u);
    const embed_u32 lift_far = s_compositor.contrast[0][128];
    const embed_u32 lift_near = s_compositor.contrast[3][128];
    cli_check((lift_far > 128u) && (lift_near > lift_far) &&
                  (far == over(TEST_BACKDROP, covered(white, lift_far + (lift_far >> 7u)))) &&
                  (near == over(TEST_BACKDROP, covered(near_color, lift_near + (lift_near >> 7u)))),
              "text far from its ground's brightness is lifted as the window's text is, and text near it more");
    (void)ran(run, 2u, TEST_CURSOR);
    (void)composed(0u, s_first);
}

// the layer `layer` of surface 0 recorded with a fill 4 by 4 pixels at each place of `places`, `count` of them, and
// ended: the tiles it marked
static embed_u32 fills_recorded(embed_u32 layer, const embed_i32 (*places)[2], embed_u32 count)
{
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = layer);
    for (embed_u32 at = 0u; at < count; at += 1u)
    {
        (void)EMBED_CALL(compositor_compositor_record.fill, CompositorFillCfg, .compositor = &s_compositor,
                         .surface = 0u, .layer = layer, .x = COMPOSITOR_FIXED(places[at][0]),
                         .y = COMPOSITOR_FIXED(places[at][1]), .width = COMPOSITOR_FIXED(4),
                         .height = COMPOSITOR_FIXED(4), .color = TEST_CURSOR);
    }
    return EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                      .layer = layer);
}

// A command put in among others, and taken out again, marks its own tile alone, and not the tile of each command
// after it. The cursor's layer holds the fills, each in a tile of its own, and is empty again at the end
static void inserted_checked(void)
{
    static const embed_i32 s_three[3][2] = {{5, 70}, {70, 70}, {140, 70}};
    static const embed_i32 s_four[4][2] = {{5, 70}, {195, 5}, {70, 70}, {140, 70}};
    cli_check(fills_recorded(COMPOSITOR_CURSOR, s_three, 3u) == 3u, "three fills in three tiles mark three tiles");
    (void)composed(0u, s_first);
    cli_check(fills_recorded(COMPOSITOR_CURSOR, s_four, 4u) == 1u,
              "a fill put in after the first marks its own tile, and not the tiles of the fills after it");
    (void)composed(0u, s_first);
    cli_check(fills_recorded(COMPOSITOR_CURSOR, s_three, 3u) == 1u,
              "the fill taken out again marks its own tile alone");
    (void)composed(0u, s_first);
    (void)fills_recorded(COMPOSITOR_CURSOR, s_three, 0u);
    (void)composed(0u, s_first);
}

// A page cut into one-pixel segments of two heights, as many as the page is wide. A glyph put on it adds a segment
// before the segments that it covers go, one more than the page has pixels. The skyline after it still spans the page,
// each segment after the last, and no height is past the glyph's top
static void fragmented_checked(void)
{
    Skyline *const skyline = &s_compositor.page[0].skyline;
    const embed_u32 side = s_compositor.limits.atlas_side;
    const embed_u16 next_page_x = s_compositor.page[1].skyline.segment_x[0];
    skyline->segments = side;
    for (embed_u32 at = 0u; at < side; at += 1u)
    {
        // a page's places are at most 4096, inside 16 bits
        skyline->segment_x[at] = (embed_u16)at;
        skyline->segment_width[at] = 1u;
        skyline->segment_y[at] = (embed_u16)(((at & 1u) != 0u) ? 11u : 10u);
    }
    const embed_u32 entry = baked(3u, 7u, 0u, s_half, 1u, 1u);
    embed_u32 total = 0u;
    embed_u32 highest = 0u;
    int contiguous = 1;
    for (embed_u32 at = 0u; at < skyline->segments; at += 1u)
    {
        contiguous &= (skyline->segment_x[at] == total);
        total += skyline->segment_width[at];
        highest = (skyline->segment_y[at] > highest) ? skyline->segment_y[at] : highest;
    }
    cli_check((entry != COMPOSITOR_NO_GLYPH) && (s_compositor.entry[entry].page == 0u) && (skyline->segments < side) &&
                  contiguous && (total == side) && (highest <= 13u) &&
                  (s_compositor.page[1].skyline.segment_x[0] == next_page_x),
              "a glyph put on a page of as many segments as pixels keeps its skyline whole and writes past no array");
}

// a full atlas: a glyph that fits no page lets the page drawn from least recently go, and never the page a range holds
static void evictions_checked(void)
{
    for (embed_u32 at = 0u; at < EMBED_SIZEOF(s_large); at += 1u)
    {
        s_large[at] = 200u;
    }
    const embed_u32 one = baked(2u, 1u, 0u, s_large, 60u, 60u);
    const embed_u32 two = baked(2u, 2u, 0u, s_large, 60u, 60u);
    const CompositorGlyphFindCfg one_find = {&s_compositor, 2u, 12u, 1u, 0u};
    const CompositorGlyphFindCfg two_find = {&s_compositor, 2u, 12u, 2u, 0u};
    const CompositorGlyphFindCfg letter_find = {&s_compositor, 0u, 12u, 'A', 0u};
    cli_check(
        (one != COMPOSITOR_NO_GLYPH) && (two != COMPOSITOR_NO_GLYPH) &&
            (compositor_atlas.find(&one_find) == COMPOSITOR_NO_GLYPH) && (compositor_atlas.find(&two_find) == two) &&
            (compositor_atlas.find(&letter_find) == 0u) && s_compositor.page[0].pinned,
        "a glyph too large for the room left lets the other page go, its glyphs with it, and the range's page stays");
}

// A compositor of one surface has a block with room for that surface alone. Its first surface opens, and no other does
static void single_checked(void)
{
    static Compositor single;
    const CompositorLimitsCfg all = {256u, 192u, 64u, 4u, 32u, 64u, 2u, 64u, 64u};
    CompositorLimitsCfg one = all;
    one.surfaces = 1u;
    CompositorLimitsCfg past = all;
    past.surfaces = COMPOSITOR_SURFACES + 1u;
    const embed_u64 bytes = compositor_compositor.bytes(&one);
    const embed_u64 commands = 64ULL * COMPOSITOR_LAYERS * 2ULL * EMBED_SIZEOF(CompositorCommand);
    cli_check((bytes != 0ULL) &&
                  ((bytes + ((COMPOSITOR_SURFACES - 1ULL) * commands)) <= compositor_compositor.bytes(&all)) &&
                  (compositor_compositor.bytes(&past) == compositor_compositor.bytes(&all)),
              "a compositor of one surface has no room for the commands of the others");
    cli_check(EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &single, .limits = one,
                         .block = s_block, .bytes = bytes) &&
                  EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &single, .surface = 0u,
                             .width = 64u, .height = 64u, .clear = TEST_CLEAR) &&
                  !EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &single, .surface = 1u,
                              .width = 64u, .height = 64u, .clear = TEST_CLEAR),
              "a surface past the count does not open");
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    single_checked();
    const CompositorLimitsCfg limits = {256u, 192u, 64u, 4u, 32u, 64u, 2u, 64u, 64u};
    const embed_u64 bytes = compositor_compositor.bytes(&limits);
    CompositorLimitsCfg none = limits;
    none.tiles_max = 0u;
    CompositorLimitsCfg uneven = limits;
    uneven.atlas_side = 100u;
    cli_check((bytes != 0ULL) && (bytes <= EMBED_SIZEOF(s_block)) && (compositor_compositor.bytes(&none) == 0ULL) &&
                  (compositor_compositor.bytes(&uneven) == 0ULL),
              "a block is sized for its limits, and a limit of 0 or a page side not a power of 2 sizes none");
    // each bit of the block is on, as a block that comes back from the pool can have them
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_block, .val = 0xff, .bytes = EMBED_SIZEOF(s_block));
    cli_check(!EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor, .limits = limits,
                          .block = s_block, .bytes = bytes - 1ULL) &&
                  EMBED_CALL(compositor_compositor.init, CompositorInitCfg, .compositor = &s_compositor,
                             .limits = limits, .block = s_block, .bytes = EMBED_SIZEOF(s_block)),
              "a block a byte short places nothing, and one of the size places the compositor");

    const embed_u32 retained = 1u << COMPOSITOR_BACKDROP;
    cli_check(EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u,
                         .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_CLEAR, .retained = retained) &&
                  (s_compositor.surface[0].columns == 4u) && (s_compositor.surface[0].rows == 3u) &&
                  !EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 1u,
                              .width = 257u, .height = 10u, .clear = TEST_CLEAR),
              "a surface opens over a grid of 64-pixel tiles, and one wider than the limits does not");
    cli_check(s_compositor.surface[0].dirty[0] == 0xfffULL,
              "a surface that opens in a block with old bytes has its own twelve tiles dirty, and no tile past them");
    cli_check((composed(0u, s_first) == 12u) && (pixel(s_first, 0u, 0u) == TEST_CLEAR) &&
                  (pixel(s_first, TEST_WIDTH - 1u, TEST_HEIGHT - 1u) == TEST_CLEAR),
              "a surface opened is all dirty: the first compose makes every tile, each in the clear color");
    s_first[0] = TEST_SENTINEL;
    cli_check((composed(0u, s_first) == 0u) && (pixel(s_first, 0u, 0u) == TEST_SENTINEL),
              "a compose with nothing dirty makes no tile and writes no pixel");

    cli_check(filled(COMPOSITOR_BACKDROP, 0, 0, COMPOSITOR_FIXED(TEST_WIDTH), COMPOSITOR_FIXED(TEST_HEIGHT),
                     TEST_BACKDROP) == 12u,
              "a fill over the whole surface marks every tile of its layer");
    cli_check((composed(0u, s_first) == 12u) && (pixel(s_first, 5u, 5u) == TEST_BACKDROP) &&
                  (s_compositor.free_count == (32u - 12u)),
              "the backdrop is composed, and its retained layer takes a tile from the pool for each cell");
    cli_check((filled(COMPOSITOR_BACKDROP, 0, 0, COMPOSITOR_FIXED(TEST_WIDTH), COMPOSITOR_FIXED(TEST_HEIGHT),
                      TEST_BACKDROP) == 0u) &&
                  (composed(0u, s_first) == 0u),
              "the same commands recorded again mark nothing, and the compose makes nothing");

    // a fill from 70.5 to 90.5 across and 10 to 20 down: its left pixel half covered, all of it inside tile 1, 0
    cli_check(filled(COMPOSITOR_CONTENT, COMPOSITOR_FIXED(70) + 32768, COMPOSITOR_FIXED(10), COMPOSITOR_FIXED(20),
                     COMPOSITOR_FIXED(10), TEST_CONTENT) == 1u,
              "a fill inside one tile marks that tile alone");
    s_first[(12u * TEST_WIDTH) + 10u] = TEST_SENTINEL;
    const embed_u32 half = ((TEST_CONTENT & 0x00ff00ffu) >> 1u) & 0x00ff00ffu;
    const embed_u32 half_color = half | (((((TEST_CONTENT >> 8u) & 0x00ff00ffu) >> 1u) & 0x00ff00ffu) << 8u);
    cli_check((composed(0u, s_first) == 1u) && (pixel(s_first, 75u, 12u) == TEST_CONTENT) &&
                  (pixel(s_first, 70u, 12u) == over(TEST_BACKDROP, half_color)) &&
                  (pixel(s_first, 10u, 12u) == TEST_SENTINEL),
              "the content's tile alone is composed: a full pixel its color, the half-covered edge half of it");

    cli_check((filled(COMPOSITOR_CURSOR, COMPOSITOR_FIXED(75), COMPOSITOR_FIXED(12), COMPOSITOR_FIXED(2),
                      COMPOSITOR_FIXED(2), TEST_CURSOR) == 1u) &&
                  (composed(0u, s_first) == 1u) && (pixel(s_first, 75u, 12u) == TEST_CURSOR),
              "the cursor's layer is composed over the content's");
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_CURSOR);
    cli_check((EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor,
                          .surface = 0u, .layer = COMPOSITOR_CURSOR) == 1u) &&
                  (composed(0u, s_first) == 1u) && (pixel(s_first, 75u, 12u) == TEST_CONTENT),
              "the cursor's layer recorded empty marks the tile it left, and the content shows there again");

    s_first[(100u * TEST_WIDTH) + 150u] = TEST_SENTINEL;
    damaged(150, 100, 1, 1);
    cli_check((composed(0u, s_first) == 1u) && (pixel(s_first, 150u, 100u) == TEST_BACKDROP),
              "a rectangle pushed on the clip ring makes its tile again");
    damaged(0, 0, 1, 1);
    damaged(64, 0, 1, 1);
    damaged(128, 0, 1, 1);
    damaged(192, 0, 1, 1);
    damaged(0, 64, 1, 1);
    damaged(64, 64, 1, 1);
    cli_check(composed(0u, s_first) == 6u, "a ring of four that takes six rectangles folds and loses none");

    cli_check(EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor, .image = 0u,
                         .pixels = s_image, .width = 3u, .height = 2u) &&
                  !EMBED_CALL(compositor_compositor.image, CompositorImageCfg, .compositor = &s_compositor,
                              .image = COMPOSITOR_IMAGES, .pixels = s_image, .width = 3u, .height = 2u),
              "an image is named by its handle, and a handle past the table names none");
    EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
               .layer = COMPOSITOR_OVERLAY);
    (void)EMBED_CALL(compositor_compositor_record.put, CompositorPutCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_OVERLAY, .x = COMPOSITOR_FIXED(100) + 40000, .y = COMPOSITOR_FIXED(100),
                     .image = 0u);
    (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor, .surface = 0u,
                     .layer = COMPOSITOR_OVERLAY);
    cli_check((composed(0u, s_first) == 1u) && (pixel(s_first, 100u, 100u) == s_image[0]) &&
                  (pixel(s_first, 102u, 101u) == s_image[5]) && (pixel(s_first, 103u, 101u) == TEST_BACKDROP),
              "an image is put with its top left at the place's pixel, the fraction dropped");

    inserted_checked();
    glyphs_checked();
    (void)EMBED_CALL(compositor_surface.open, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 1u,
                     .width = TEST_WIDTH, .height = TEST_HEIGHT, .clear = TEST_CLEAR, .retained = retained);
    for (embed_u32 layer = 0u; layer < COMPOSITOR_LAYERS; layer += 1u)
    {
        const CompositorLayer *const shown = &s_compositor.surface[0].layer[layer];
        EMBED_CALL(compositor_compositor_record.begin, CompositorLayerCfg, .compositor = &s_compositor, .surface = 1u,
                   .layer = layer);
        (void)EMBED_CALL(compositor_compositor_record.replay, CompositorReplayCfg, .compositor = &s_compositor,
                         .surface = 1u, .layer = layer, .commands = shown->shown, .count = shown->shown_count,
                         .glyphs = shown->glyphs_shown, .glyph_count = shown->glyphs_shown_count);
        (void)EMBED_CALL(compositor_compositor_record.end, CompositorLayerCfg, .compositor = &s_compositor,
                         .surface = 1u, .layer = layer);
    }
    (void)composed(1u, s_second);
    int same = 1;
    for (embed_u32 at = 0u; at < (TEST_WIDTH * TEST_HEIGHT); at += 1u)
    {
        same &= (s_first[at] == s_second[at]);
    }
    cli_check(same, "every layer's list replayed on a second surface makes the same pixels");

    EMBED_CALL(compositor_surface.shut, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 0u);
    EMBED_CALL(compositor_surface.shut, CompositorSurfaceCfg, .compositor = &s_compositor, .surface = 1u);
    cli_check(s_compositor.free_count == 32u, "the surfaces shut give every retained tile back to the pool");

    cli_check(blends_same(), "the vector blend gives the same pixels as the scalar blend over every alpha");
    evictions_checked();
    fragmented_checked();
    return cli_on_check();
}
