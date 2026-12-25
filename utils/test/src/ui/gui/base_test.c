// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// base_test.c: the base's check. The base places its map for a frame, and places it again only as the frame changes.
// One pass draws the frame's start through the map. The grounds of the editor and of the tabs row are the blend of the
// fill. The sheet and a pane are the ink with the grain. The lines' ring and the map's column are the lattice, and a
// hole is the sheet
#include "../../../../../includes/window/base.h"
#include "../../../../../includes/window/block.h"
#include "../cli/cli_check.h"

// the pixel of `raster` at x, y
static Color pixel(const Raster *raster, int x, int y)
{
    return raster->pixels[((unsigned int)y * raster->width) + (unsigned int)x];
}

// `color` over `under` by the color's alpha, each channel rounded, as a check reads a blend
static Color over(Color under, Color color)
{
    const unsigned int share = ALPHA_OF(color);
    const unsigned int rest = 255u - share;
    return FORMATS_RGB(((RED_OF(color) * share) + (RED_OF(under) * rest) + 127u) / 255u,
                   ((GREEN_OF(color) * share) + (GREEN_OF(under) * rest) + 127u) / 255u,
                   ((BLUE_OF(color) * share) + (BLUE_OF(under) * rest) + 127u) / 255u);
}

// whether two colors are within a level of each other on every channel
static int adjacent(Color one, Color other)
{
    const int red = (int)RED_OF(one) - (int)RED_OF(other);
    const int green = (int)GREEN_OF(one) - (int)GREEN_OF(other);
    const int blue = (int)BLUE_OF(one) - (int)BLUE_OF(other);
    return (red >= -1) && (red <= 1) && (green >= -1) && (green <= 1) && (blue >= -1) && (blue <= 1);
}

// the frame positioned for the claim's numbers, each lagged number its reveal's: the panes unstretched
static void claimed(WindowFrame *frame, AutohideNumbers *numbers)
{
    numbers->lag_top = numbers->reveal_top;
    numbers->lag_bottom = numbers->reveal_bottom;
    numbers->lag_left = numbers->reveal_left;
    numbers->lag_down = numbers->reveal_down;
    EMBED_CALL(window_frame.claim, FrameCfg, .frame = frame, .numbers = numbers);
}

// the grain's alpha at x, y as the window positions it
static unsigned int grain_at(int x, int y)
{
    return glass_grain()[(((unsigned int)y % GRAIN_TILE) * GRAIN_TILE) + ((unsigned int)x % GRAIN_TILE)];
}

// the sheet's pixel over `background_fill` at x, y: the glass's tint with the grain's white over it
static Color sheet_at(const Palette *palette, Color background_fill, int x, int y)
{
    return over(over(background_fill, palette->glass), RGBA(0xffu, 0xffu, 0xffu, grain_at(x, y)));
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(),
                         .width = CLI_CHECK_MONITOR_WIDTH, .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    const Palette *const palette = EMBED_CALL(palette_scheme.palette, PaletteCfg, .scheme = SCHEME_DARK);
    WindowFrame frame = {0};
    EMBED_CALL(frame_scale.layout, FrameScaleCfg, .frame = &frame, .width = 800u, .height = 600u, .scale = 100);
    Base base;
    cli_check(EMBED_CALL(base_width.init, BaseWidthCfg, .base = &base, .width = 800u, .height = 600u),
              "a base for a window of eight hundred by six hundred is made");
    cli_check(!base.positioned && (base.positioned_count == 0u), "a base made is positioned for nothing yet");
    cli_check(EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                         .controls_steady = 0),
              "the map is positioned for the frame");
    cli_check(!EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                          .controls_steady = 0) &&
                  (base.positioned_count == 1u),
              "positioned again for the same frame it is");
    cli_check(BASE_GRAIN_LEVELS == (unsigned int)((GRAIN_ALPHA * 255.0) + 0.5) + 1u,
              "the grain's levels run to its max alpha");

    Raster raster;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &raster, .width = 800u, .height = 600u),
              "a raster for the frame is made");
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    const int editor_x = frame.editor.x + (frame.editor.width / 2);
    const int editor_y = frame.editor.y + (frame.editor.height / 2);
    // a map made of the base's own bands and runs draws the pixels the base draws through its own
    const Color own_editor = pixel(&raster, editor_x, editor_y);
    const Color own_tabs = pixel(&raster, frame.tabs.x + 10, frame.tabs.y + 10);
    const BaseMap own_map = {base.bands, base.band_from, base.run_first, base.run};
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &raster, .rect = (Rect){0, 0, 800, 600},
               .color = 0u);
    EMBED_CALL(base_raster.map_draw, BaseRasterCfg, .base_read = &base, .raster = &raster,
               .background_fill = NULL, .color = palette->background_fill, .map = &own_map);
    cli_check((pixel(&raster, editor_x, editor_y) == own_editor) &&
                  (pixel(&raster, frame.tabs.x + 10, frame.tabs.y + 10) == own_tabs),
              "a map of the base's own bands and runs draws the pixels the base draws");
    cli_check(pixel(&raster, editor_x, editor_y) == EMBED_CALL(raster_color.over, RasterCfg,
                                                               .background_color = palette->background_fill,
                                                               .color = palette->editor_background),
              "a pixel of the editor is its ground over the lattice, the fill's own blend");
    cli_check(pixel(&raster, frame.tabs.x + 10, frame.tabs.y + 10) == palette->surface,
              "a pixel of the tabs row is the row's surface");
    cli_check(pixel(&raster, frame.map.x + 10, frame.map.y + 100) == palette->background_fill,
              "a pixel of the map's column is the lattice");
    cli_check(pixel(&raster, frame.work.x, frame.work.y + 100) == palette->background_fill,
              "a pixel of the lines' ring is the lattice");
    const int gap_x = frame.gap.x + (frame.gap.width / 2);
    const int gap_y = frame.gap.y + (frame.gap.height / 2);
    cli_check(adjacent(pixel(&raster, gap_x, gap_y), sheet_at(palette, palette->background_fill, gap_x, gap_y)),
              "a pixel of the frame's gap is the sheet, the glass with the grain");
    const int top_menu_x = frame.top_menu.x + (frame.top_menu.width / 2);
    const int top_menu_y = frame.top_menu.y + (frame.top_menu.height / 2);
    const Color pane = EMBED_CALL(glass_glass.pane_tint, GlassCfg, .glass = palette->glass);
    cli_check(ALPHA_OF(pane) < ALPHA_OF(palette->glass), "a pane's tint is thinner than the glass's");
    cli_check(adjacent(pixel(&raster, top_menu_x, top_menu_y),
                       over(over(palette->background_fill, pane),
                            RGBA(0xffu, 0xffu, 0xffu, grain_at(top_menu_x, top_menu_y)))),
              "a pixel of the bar's pane is the pane's tint with the grain");
    cli_check(pixel(&raster, top_menu_x, top_menu_y) != pixel(&raster, gap_x, gap_y) ||
                  (grain_at(top_menu_x, top_menu_y) != grain_at(gap_x, gap_y)),
              "the pane reads apart from the sheet");

    // the check reads the lattice pixel for pixel, as a raster of the window's size
    Raster background_fill;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &background_fill, .width = 800u,
                         .height = 600u, .part = BLOCK_FRAMES, .segment = 1u),
              "a lattice raster is made");
    EMBED_CALL(raster_rect_color.fill, RasterRectColorCfg, .raster = &background_fill,
               .rect = (Rect){0, 0, 800, 600}, .color = FORMATS_RGB(0x20u, 0x40u, 0x60u));
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster,
               .background_fill = &background_fill, .color = palette->background_fill);
    cli_check(pixel(&raster, editor_x, editor_y) == EMBED_CALL(raster_color.over, RasterCfg,
                                                               .background_color = FORMATS_RGB(0x20u, 0x40u, 0x60u),
                                                               .color = palette->editor_background),
              "with a lattice raster the editor's ground lies over the lattice's pixel");
    cli_check(pixel(&raster, frame.map.x + 10, frame.map.y + 100) == FORMATS_RGB(0x20u, 0x40u, 0x60u),
              "and the map's column is the lattice's pixel");
    Raster small;
    cli_check(EMBED_CALL(block_raster.init, BlockRasterCfg, .raster = &small, .width = 8u, .height = 4u,
                         .part = BLOCK_BACKGROUND),
              "a raster of another size is made");
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &small, .background_fill = NULL,
               .color = palette->background_fill);
    cli_check(small.pixels[0] == 0u, "a raster not the base's size is left alone");
    small.pixels = NULL;
    small.width = 0u;
    small.height = 0u;

    // the claim holds with the bar in: its slat makes a hole in the work, the sheet, with the slat's pane in it
    AutohideNumbers numbers = frame.claim;
    numbers.claim = FIXED_ONE;
    numbers.reveal_top = FIXED_ONE;
    numbers.grown_top = FIXED_ONE;
    claimed(&frame, &numbers);
    Rect holes[4];
    cli_check(EMBED_CALL(frame_holes_table.holes, FrameHolesCfg, .frame_read = &frame, .holes = holes) >= 1u,
              "the bar's slat makes a hole in the work");
    cli_check(EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                         .controls_steady = 0) &&
                  (base.positioned_count == 2u),
              "the map is positioned again for the claim's frame");
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    const int hole_x = holes[0].x + (holes[0].width / 2);
    const int below_band = frame.top_menu_band.y + frame.top_menu_band.height + 4;
    cli_check(
        adjacent(pixel(&raster, hole_x, below_band), sheet_at(palette, palette->background_fill, hole_x, below_band)),
        "a pixel of the hole under the slat is the sheet");
    const int band_y = frame.top_menu_band.y + (frame.top_menu_band.height / 2);
    cli_check(adjacent(pixel(&raster, hole_x, band_y), over(over(palette->background_fill, pane),
                                                            RGBA(0xffu, 0xffu, 0xffu, grain_at(hole_x, band_y)))),
              "a pixel of the slat in the hole is the pane");
    cli_check(!EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                          .controls_steady = 0),
              "positioned again for the claim's frame it is");
    // The bar shows a quarter of its height. It is a quarter of the gap down, less three quarters of its height, half a
    // pixel past a row's edge. Its foot thus falls in the middle of a row. That row takes the ink at an alpha halfway
    // between the pane's and the sheet's
    numbers.reveal_top = FIXED_ONE / 4;
    claimed(&frame, &numbers);
    const int foot_row = (FRAME_GAP / 4) + TOP_MENU_HEIGHT - (((3 * TOP_MENU_HEIGHT) + 2) / 4);
    cli_check((frame.bar_edges.bottom == (foot_row * FIXED_ONE) + (FIXED_ONE / 2)),
              "the bar's foot falls in the middle of a row");
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    const Color between =
        (pane & 0x00ffffffu) | (((ALPHA_OF(palette->glass) + ALPHA_OF(pane) + 1u) / 2u) << 24u);
    cli_check(
        adjacent(pixel(&raster, hole_x, foot_row), over(over(palette->background_fill, between),
                                                        RGBA(0xffu, 0xffu, 0xffu, grain_at(hole_x, foot_row)))),
        "the row the foot falls in is the ink at the alpha between");
    cli_check(adjacent(pixel(&raster, hole_x, foot_row - 1),
                       over(over(palette->background_fill, pane),
                            RGBA(0xffu, 0xffu, 0xffu, grain_at(hole_x, foot_row - 1)))),
              "the row above it is the pane whole");
    cli_check(adjacent(pixel(&raster, hole_x, foot_row + 1),
                       sheet_at(palette, palette->background_fill, hole_x, foot_row + 1)),
              "and the row below it the sheet");
    numbers.reveal_top = FIXED_ONE;
    claimed(&frame, &numbers);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    cli_check(EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                         .controls_steady = 1) &&
                  (base.positioned_count == 5u),
              "the controls' pane located positions the map again");
    // The controls' tab is halfway down with the bar away. The base places its pane at the part halfway from the
    // sheet's tint to a pane's, as a slat's edge is
    numbers.reveal_top = 0;
    numbers.inset_top = 0;
    numbers.reveal_down = FIXED_ONE / 2;
    claimed(&frame, &numbers);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    cli_check((frame.controls_pane_share == FIXED_ONE / 2) &&
                  (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base,
                              .x = frame.controls_pane.x + (frame.controls_pane.width / 2),
                              .y = frame.controls_pane.y + (frame.controls_pane.height / 2)) ==
                   BASE_PANE_PART + (((BASE_PARTS / 2u) - 1u) * BASE_GRAIN_LEVELS)),
              "the controls' pane coming down is positioned by the base at its share's part");
    numbers.reveal_down = 0;
    // halfway through the claim's slide with the head not revealed, the tabs row's surface lies at half its alpha
    numbers.claim = FIXED_ONE / 2;
    numbers.reveal_top = 0;
    numbers.inset_top = 0;
    claimed(&frame, &numbers);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    EMBED_CALL(base_raster.draw, BaseRasterCfg, .base_read = &base, .raster = &raster, .background_fill = NULL,
               .color = palette->background_fill);
    const Color half_surface =
        (palette->surface & 0x00ffffffu) | ((((ALPHA_OF(palette->surface) * 8u) + 8u) / 16u) << 24u);
    cli_check(pixel(&raster, frame.tabs.x + 10, frame.tabs.y + (frame.tabs.height / 2)) ==
                  EMBED_CALL(raster_color.over, RasterCfg, .background_color = palette->background_fill,
                             .color = half_surface),
              "halfway through the claim a pixel of the tabs row is its surface at half its alpha over the lattice");
    // the side pane halfway gone: its ground where it is at the part halfway, and the side it left the lattice
    numbers.claim = 0;
    claimed(&frame, &numbers);
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 1,
               .away = FIXED_ONE / 2);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    cli_check(
        (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base, .x = frame.side.x + 2,
                    .y = frame.side.y + 2) == BASE_SIDE_PART + ((BASE_PARTS / 2u) - 1u)) &&
            (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base,
                        .x = frame.side.x + frame.side.width - 2,
                        .y = frame.side.y + frame.side.height - 2) == BASE_CLEAR),
        "the side pane halfway gone lies at its halfway part where it is, and the side it has left is the lattice");
    // The terminal's panel is halfway through its arrival. Its ground and the ground of its views are where they are,
    // each at the part halfway. The band above it, which it has yet to come up to, is the lattice
    EMBED_CALL(frame_displayed.side, FrameDisplayedCfg, .frame = &frame, .displayed = 0);
    EMBED_CALL(frame_displayed.terminal, FrameDisplayedCfg, .frame = &frame, .height = 240,
               .away = FIXED_ONE / 2);
    (void)EMBED_CALL(base_frame.layout, BaseFrameCfg, .base = &base, .frame = &frame, .palette = palette,
                     .controls_steady = 0);
    cli_check((frame.terminal_drawn.y > frame.terminal.y) &&
                  (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base, .x = frame.terminal_drawn.x + 2,
                              .y = frame.terminal_drawn.y + 2) == BASE_SIDE_PART + ((BASE_PARTS / 2u) - 1u)) &&
                  (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base,
                              .x = frame.terminal_views_drawn.x + 2, .y = frame.terminal_views_drawn.y + 2) ==
                   BASE_EDITOR_PART + ((BASE_PARTS / 2u) - 1u)) &&
                  (EMBED_CALL(base_table.layer_at, BaseCfg, .base_read = &base, .x = frame.terminal.x + 2,
                              .y = frame.terminal.y + 2) == BASE_CLEAR),
              "the panel halfway through its arrival lies at its halfway part where it is, its views at the editor's, "
              "and the band above it is the lattice");

    background_fill.pixels = NULL;
    background_fill.width = 0u;
    background_fill.height = 0u;
    raster.pixels = NULL;
    raster.width = 0u;
    raster.height = 0u;
    base.tile_red_blue = NULL;
    base.tile_green = NULL;
    base.tile_remainder = NULL;
    base.width = 0u;
    base.height = 0u;
    base.positioned = 0;
    cli_check((base.tile_red_blue == NULL) && !base.positioned, "a base given back holds no tables");
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
