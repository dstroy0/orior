// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// lattice_test.c: the lattice's check. A lattice over a box has as many points as the box holds. The offsets of each
// point come from a seed, the same every time and wherever the box ends. The checks then read the stage of the loop at
// each moment, and the shades that the pens blend. A point on the ordered side lies at its origin. A point on the
// disordered side moves by the share of the reach that its offset gives.
//
// The loop shows no change through the rest and a change through the spread, and the check finds the soonest change. A
// segment of the block that goes back commits again with each byte 0. A lattice that goes back arranges again with the
// same offsets. The window's ground lies at a scale, with a dot at the origin of a point. It is due when the loop next
// shows, and draws again on a tick past that. It stays still while it is off the screen
#include "../../../../includes/arith/arith.h"
#include "../../../../includes/window/block.h"
#include "../../../../includes/window/ground.h"
#include "../../ui/cli/support/cli_check.h"
#include "embed_types.h"
#include "../../ui/gui/test_clock.h"

// the `entry` of the lattice that the checks use, past those that the grounds take
#define CHECK_ENTRY 7u

static int adjacent(double value, double required, double within)
{
    return arith_abs(value - required) <= within;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    cli_check(EMBED_CALL(gui_block_size.init, GuiBlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    const double step = 22.0 / arith_root(3.0) / arith_root(8.0);

    // arranged
    cli_check(lattice_position(CHECK_ENTRY, 100.0, 50.0) == 242u, "a lattice over 100 by 50 has 22 columns of 11 rows");
    LatticeSlot *const lattice = lattice_slot(CHECK_ENTRY);
    cli_check((lattice->columns == 22u) && (lattice->rows == 11u) && (lattice->count == 242u) &&
                  adjacent(lattice->step, step, 1e-9) && adjacent(lattice->half, step / 2.0, 1e-9),
              "the points are a step apart from half a step in");
    const embed_i8 first_across = lattice->offsets[0];
    const embed_i8 first_down = lattice->offsets[1];
    const embed_i8 last_across = lattice->offsets[241u * 2u];
    cli_check(lattice_position(CHECK_ENTRY, 100.0, 50.0) == 242u, "the lattice positioned again has the same count");
    cli_check((lattice->offsets[0] == first_across) && (lattice->offsets[1] == first_down) &&
                  (lattice->offsets[241u * 2u] == last_across),
              "the offsets are seeded and the same every time");
    cli_check((lattice_position(CHECK_ENTRY, 200.0, 100.0) == 45u * 22u) && (lattice->offsets[0] == first_across) &&
                  (lattice->offsets[1] == first_down),
              "a point's offsets stay its own wherever the box ends");
    cli_check(lattice_position(LATTICE_SLOTS, 100.0, 50.0) == 0u, "a slot past the last positions nothing");
    cli_check(lattice_position(CHECK_ENTRY, 1.0, 1.0) == 1u, "a box smaller than a step holds one point");

    // given back: a segment's pages go back, and the next span commits them again with each byte 0
    unsigned char *const span =
        EMBED_CALL(gui_block_part.span, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES, .segment = 0u, .bytes = 4096u);
    cli_check(span != NULL, "a segment of the preferences part commits");
    if (span != NULL)
    {
        span[0] = 0x5au;
        span[4095] = 0xa5u;
        EMBED_CALL(gui_block_part.given, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES, .segment = 0u);
        unsigned char *const again = EMBED_CALL(gui_block_part.span, GuiBlockPartCfg, .part = GUI_BLOCK_PREFERENCES,
                                                .segment = 0u, .bytes = 4096u);
        cli_check((again == span) && (again[0] == 0u) && (again[4095] == 0u),
                  "a segment given back commits again at the same place, each byte 0");
    }
    lattice_given(CHECK_ENTRY);
    cli_check((lattice->count == 0u) && (lattice->capacity == 0u) && (lattice->offsets == 0),
              "a lattice given back holds no points and no cells");
    cli_check((lattice_position(CHECK_ENTRY, 100.0, 50.0) == 242u) && (lattice->offsets[0] == first_across) &&
                  (lattice->offsets[1] == first_down),
              "a lattice given back arranges again with the same seeded offsets");

    // the loop's stages
    const LatticeStageAt *at = lattice_stage(0.0);
    cli_check((at->type == LATTICE_SIDED) && (at->angle == 0.0) && (at->part == 0.0),
              "the loop begins at rest, the left side ordered");
    at = lattice_stage(36.0);
    cli_check((at->type == LATTICE_SPREAD) && adjacent(at->front, 0.55, 1e-9) && adjacent(at->part, 0.5, 1e-9),
              "halfway through the spread the front is halfway across the ramp, eased");
    at = lattice_stage(66.0);
    cli_check((at->type == LATTICE_WHOLE) && adjacent(at->part, 0.5, 1e-9),
              "halfway through the inversion the whole lattice is half loose");
    at = lattice_stage(90.0);
    cli_check((at->type == LATTICE_GATHER) && adjacent(at->angle, LATTICE_PI / 2.0, 1e-9),
              "the gathering orders from the top");
    at = lattice_stage(120.0);
    cli_check((at->type == LATTICE_SIDED) && adjacent(at->angle, LATTICE_PI * 0.75, 1e-9),
              "halfway through the first turn the side is at three eighths");
    at = lattice_stage(152.0);
    cli_check((at->type == LATTICE_SIDED) && adjacent(at->angle, LATTICE_PI * 1.25, 1e-9),
              "the second turn counts the first");
    at = lattice_stage(200.0);
    cli_check((at->type == LATTICE_SIDED) && (at->angle == 0.0) && (at->part == 0.0),
              "the loop comes round after two hundred seconds");

    // the shades
    LatticePens pens;
    for (unsigned int level = 0u; level < LATTICE_LEVELS; level += 1u)
    {
        const float share = (float)level / (float)(LATTICE_LEVELS - 1);
        pens.color[level * 4u] = 1.0f - share;
        pens.color[level * 4u + 1u] = 0.0f;
        pens.color[level * 4u + 2u] = share;
        pens.color[level * 4u + 3u] = 0.5f;
        pens.radius[level] = 1.0f + share;
    }
    LatticeShades shades;
    lattice_shaded(&pens, &shades);
    cli_check(shades.color[0] == 0x800000ffu, "the first shade is the first pen, red first in memory and the ink last");
    cli_check(shades.color[LATTICE_SHADES - 1u] == 0x80ff0000u, "the last shade is the last pen");
    cli_check(adjacent(shades.radius[0], 1.0 * LATTICE_FITS, 1e-6) &&
                  adjacent(shades.radius[LATTICE_SHADES - 1u], 2.0 * LATTICE_FITS, 1e-6),
              "a shade's radius is the pen's at the share that fits");
    cli_check((shades.color[128] & 0xffu) < 0xffu && (shades.color[128] & 0xffu) > 0u,
              "a shade between two pens blends them");

    // moved
    cli_check(lattice_position(CHECK_ENTRY, 100.0, 50.0) == 242u, "the lattice is positioned over 100 by 50 again");
    cli_check(lattice_dots_moved(lattice, 100.0, 50.0, 0.0, &shades), "the dots are moved at the loop's start");
    cli_check(adjacent(lattice->dots[0].across, step / 2.0, 1e-5) &&
                  adjacent(lattice->dots[0].down, step / 2.0, 1e-5) &&
                  ((lattice->dots[0].color & 0x00ffffffu) == (shades.color[0] & 0x00ffffffu)),
              "a point on the ordered side is at its origin in the first shade's color");
    cli_check((lattice->dots[0].color >> 24u) == 0u,
              "a point at its origin among neighbors at theirs has no ink: it fades into the ground");
    const LatticeDot *const last = &lattice->dots[241];
    const double reach = LATTICE_REACH / LATTICE_OFFSET_MAX;
    cli_check(adjacent(last->across, step / 2.0 + 21.0 * step + lattice->offsets[241u * 2u] * reach, 1e-4) &&
                  (last->color == shades.color[LATTICE_SHADES - 1u]),
              "a point on the disordered side is moved by its offset's share of the reach in the last shade");

    // displayed
    cli_check(!lattice_shows(0.0, 15.0), "the loop shows no change through the rest");
    cli_check(lattice_shows(0.0, 30.0), "the loop shows a change through the spread");
    const double after = lattice_displayed_after(0.0, 0.0);
    cli_check((after >= 16.0) && (after <= 20.0), "the first change shows soon after the spread begins");
    cli_check(lattice_displayed_after(0.0, after + 0.1) >= after + 0.1,
              "the soonest moment is never before the moment asked from");

    // the ground
    const GuiPalette *const palette = EMBED_CALL(gui_palette_scheme.palette, GuiPaletteCfg, .scheme = GUI_SCHEME_DARK);
    GuiBackground background_fill;
    g_test_clock_ms = 1000ULL;
    cli_check(EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &background_fill,
                         .now_ms = cli_clock_milliseconds()),
              "a ground takes its own lattice instance");
    GuiRaster background_raster;
    cli_check(EMBED_CALL(gui_block_raster.init, GuiBlockRasterCfg, .raster = &background_raster,
                         .width = EMBED_CALL(gui_raster_width.pitch, GuiRasterWidthCfg, .width = 200u), .height = 100u),
              "a raster for the ground is made at the pitch");
    g_test_clock_ms = 1000ULL;
    cli_check(EMBED_CALL(gui_background_raster.layout, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                         .background_fill = &background_fill, .raster = &background_raster, .width = 200u,
                         .height = 100u, .scale = 200, .palette = palette),
              "the ground is arranged at twice the scale");
    cli_check((background_fill.raster.width == EMBED_CALL(gui_raster_width.pitch, GuiRasterWidthCfg, .width = 200u)) &&
                  (background_fill.raster.height == 100u) &&
                  (lattice_slot(background_fill.lattice_index)->count == 242u),
              "the lattice is positioned in the page's pixels, half the window's");
    cli_check(background_fill.frames == 1u, "the ground positioned is drawn once");
    const GuiColor origin = background_fill.raster.pixels[(4u * 200u) + 4u];
    cli_check(origin != palette->deep, "a dot is at the first point's origin");
    cli_check(background_fill.raster.pixels[(99u * 200u) + 0u] == palette->deep,
              "the corner clear of every dot is the deep color");
    g_test_clock_ms = 1000ULL;
    const unsigned long long wait_ms =
        EMBED_CALL(gui_background_clock.next_deadline_ms, GuiBackgroundClockCfg, .background_fill = &background_fill,
                   .now_ms = cli_clock_milliseconds()) -
        1000ULL;
    cli_check(((double)wait_ms >= 16000.0 * GUI_LATTICE_SLOWING) && ((double)wait_ms <= 20000.0 * GUI_LATTICE_SLOWING),
              "the next draw's deadline falls as the first change shows");
    g_test_clock_ms = 6000ULL;
    cli_check(!EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                          .background_fill = &background_fill, .palette = palette) &&
                  (background_fill.frames == 1u),
              "a tick through the rest draws nothing");
    // the lattice runs GUI_LATTICE_SLOWING times slower: its spread and every time after it shift by the same
    const unsigned long long shift = (unsigned long long)(30000.0 * GUI_LATTICE_SLOWING) - 30000ULL;
    g_test_clock_ms = 31000ULL + shift;
    cli_check(EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                         .background_fill = &background_fill, .palette = palette) &&
                  (background_fill.frames == 2u),
              "a tick through the spread draws the ground again");
    cli_check(background_fill.next_draw_ms > 30000ULL, "the next draw falls after this one");
    g_test_clock_ms = 32000ULL + shift;
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &background_fill, .paused = 1,
               .now_ms = cli_clock_milliseconds());
    g_test_clock_ms = 40000ULL + shift;
    cli_check(EMBED_CALL(gui_background_clock.next_deadline_ms, GuiBackgroundClockCfg,
                         .background_fill = &background_fill, .now_ms = cli_clock_milliseconds()) == 0ULL,
              "the ground off screen has no deadline");
    g_test_clock_ms = 40000ULL + shift;
    cli_check(EMBED_CALL(gui_background_clock.elapsed_ms, GuiBackgroundClockCfg, .background_fill = &background_fill,
                         .now_ms = cli_clock_milliseconds()) == 31000ULL + shift,
              "the clock is while the ground is lattice");
    g_test_clock_ms = 40000ULL + shift;
    cli_check(!EMBED_CALL(gui_background_raster.tick, GuiBackgroundRasterCfg, .now_ms = cli_clock_milliseconds(),
                          .background_fill = &background_fill, .palette = palette),
              "a tick while lattice draws nothing");
    g_test_clock_ms = 40000ULL + shift;
    EMBED_CALL(gui_background.pause, GuiBackgroundCfg, .background_fill = &background_fill, .paused = 0,
               .now_ms = cli_clock_milliseconds());
    g_test_clock_ms = 41000ULL + shift;
    cli_check(EMBED_CALL(gui_background_clock.elapsed_ms, GuiBackgroundClockCfg, .background_fill = &background_fill,
                         .now_ms = cli_clock_milliseconds()) == 32000ULL + shift,
              "the clock takes up where it was");
    GuiBackground other;
    g_test_clock_ms = 0ULL;
    cli_check(EMBED_CALL(gui_background.init, GuiBackgroundCfg, .background_fill = &other,
                         .now_ms = cli_clock_milliseconds()) &&
                  (other.lattice_index != background_fill.lattice_index),
              "another ground takes another lattice instance");
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &other, .now_ms = cli_clock_milliseconds());
    EMBED_CALL(gui_background.free, GuiBackgroundCfg, .background_fill = &background_fill,
               .now_ms = cli_clock_milliseconds());
    cli_check((background_fill.raster.pixels == NULL) && !background_fill.positioned,
              "the ground given holds no raster");
    background_raster.pixels = NULL;
    background_raster.width = 0u;
    background_raster.height = 0u;
    lattice_given(CHECK_ENTRY);
    EMBED_CALL(gui_block_size.free, GuiBlockSizeCfg);
    return cli_on_check();
}
