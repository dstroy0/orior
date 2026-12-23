// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icons_test.c: the check of the icons. The draw puts an icon on a square of pixels as its path says. It covers the
// pixels of a line and leaves the rest clear. The middle of a square stays clear, and the dots cover their pixels. An
// arc makes a ring, and a curve of relative steps gets to its end. The teeth of the cog are at its rim.
//
// Each line stays inside its square, and the close icon makes a cross. An icon that the call asks for again comes from
// the cache. A name that no icon has draws nothing. The search by names finds each shape of the table
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/icons.h"
#include "../../../../../includes/window/icons_internal.h"
#include "../cli/cli_check.h"

// the cover of the pixel at x, y of a mask of `size` a side
static unsigned int at(const RasterMask *mask, unsigned int x, unsigned int y)
{
    return (mask != NULL) ? mask->cover[(y * mask->width) + x] : 0u;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    cli_check(EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = &g_gui_pages, .width = CLI_CHECK_MONITOR_WIDTH,
                         .height = CLI_CHECK_MONITOR_HEIGHT),
              "the block is reserved for the monitor");
    Icons icons;
    EMBED_CALL(window_icons.init, IconsCfg, .icons = &icons);
    cli_check(EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = "folder") &&
                  EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = "gear") &&
                  !EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = "nothing"),
              "the icons are known by their names");
    cli_check(EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "nothing", .size = 16u,
                         .stroke = 2.0f) == NULL,
              "a name no icon has draws nothing");

    const RasterMask *const line =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "minimize", .size = 16u, .stroke = 2.0f);
    cli_check((line != NULL) && (line->width == 16u) && (line->height == 16u) && (line->left == 0) && (line->top == 0),
              "an icon is drawn on a square of its size");
    cli_check((at(line, 8u, 7u) == 255u) && (at(line, 8u, 8u) == 255u),
              "a line two pixels wide covers the two rows it runs on");
    cli_check((at(line, 8u, 5u) == 0u) && (at(line, 8u, 10u) == 0u), "the rows away from it are clear");
    cli_check((at(line, 0u, 7u) == 0u) && (at(line, 15u, 7u) == 0u), "the pixels past its round ends are clear");
    cli_check((at(line, 2u, 7u) > 60u) && (at(line, 2u, 7u) < 200u),
              "its round end covers the pixel it ends in by a share");
    cli_check(EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "minimize", .size = 16u,
                         .stroke = 2.0f) == line,
              "the icon asked again is the one retained");
    cli_check(EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "minimize", .size = 32u,
                         .stroke = 2.0f) != line,
              "the icon at another size is drawn anew");

    const RasterMask *const square =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "maximize", .size = 16u, .stroke = 2.0f);
    cli_check((at(square, 8u, 8u) == 0u) && (at(square, 4u, 8u) == 255u) && (at(square, 8u, 11u) == 255u),
              "a square's middle is clear and its sides are covered");

    // the eye on its own box: its strokes drawn, its iris filled whole at its middle, and the square's corners clear
    const RasterMask *const logo =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "eye", .size = 64u, .stroke = 1.0f);
    cli_check((logo != NULL) && (logo->width == 64u), "the eye is drawn on its square");
    cli_check(at(logo, 31u, 43u) > 200u, "the iris is filled at its middle");
    cli_check((at(logo, 0u, 0u) == 0u) && (at(logo, 63u, 63u) == 0u), "the square's corners outside the eye are clear");
    unsigned int covered = 0u;
    for (unsigned int y = 0u; y < 64u; y += 1u)
    {
        for (unsigned int x = 0u; x < 64u; x += 1u)
        {
            covered += (at(logo, x, y) != 0u) ? 1u : 0u;
        }
    }
    cli_check((covered > 300u) && (covered < 3000u), "the eye's strokes cover a part of the square and no more");

    const RasterMask *const dots =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "more", .size = 16u, .stroke = 2.0f);
    cli_check((at(dots, 8u, 8u) > 200u) && (at(dots, 3u, 8u) > 200u) && (at(dots, 12u, 8u) > 200u) &&
                  (at(dots, 5u, 8u) == 0u),
              "the filled dots are covered and the gaps between them clear");

    const RasterMask *const ring =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "commit", .size = 16u, .stroke = 2.0f);
    cli_check((at(ring, 8u, 8u) == 0u) && (at(ring, 8u, 5u) > 200u) && (at(ring, 10u, 8u) > 200u) &&
                  (at(ring, 2u, 7u) > 200u),
              "an arc draws a ring, clear inside, with the lines each side");

    const RasterMask *const wave =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "sim", .size = 16u, .stroke = 2.0f);
    cli_check((at(wave, 1u, 8u) > 200u) && (at(wave, 14u, 6u) > 200u),
              "a curve of relative steps runs from its start to its end");

    const RasterMask *const cog =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "gear", .size = 16u, .stroke = 2.0f);
    cli_check((at(cog, 14u, 8u) > 200u) && (at(cog, 8u, 8u) < 40u) && (at(cog, 0u, 0u) == 0u),
              "the cog's tooth is at its rim, its hub about its middle, and its corner is clear");

    // Each line of an icon stays inside its square. A line to a point past the square crosses its border, and so the
    // pixels of the border stay clear of any line
    static const char *const s_inside[] = {"debug", "terminal", "comms", "close", "protocol", "launch", "wrench"};
    int inside = 1;
    for (unsigned int icon = 0u; icon < (sizeof(s_inside) / sizeof(s_inside[0])); icon += 1u)
    {
        const RasterMask *const drawn = EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = s_inside[icon],
                                                   .size = 16u, .stroke = ICON_STROKE);
        for (unsigned int edge = 0u; (drawn != NULL) && (edge < 16u); edge += 1u)
        {
            inside = inside && (at(drawn, edge, 0u) < 128u) && (at(drawn, edge, 15u) < 128u) &&
                     (at(drawn, 0u, edge) < 128u) && (at(drawn, 15u, edge) < 128u);
        }
        inside = inside && (drawn != NULL);
    }
    cli_check(inside, "each line of an icon stays inside its square, and the border of the square is clear");
    const RasterMask *const cross =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "close", .size = 16u, .stroke = 2.0f);
    cli_check((at(cross, 4u, 4u) > 200u) && (at(cross, 11u, 11u) > 200u) && (at(cross, 11u, 4u) > 200u) &&
                  (at(cross, 4u, 11u) > 200u) && (at(cross, 8u, 2u) == 0u),
              "the close glyph is a cross, its two lines corner to corner");

    const RasterMask *const large =
        EMBED_CALL(window_icons.icon, IconsCfg, .icons = &icons, .name = "folder", .size = 29u, .stroke = 2.0f);
    cli_check((large != NULL) && (large->width == 29u) && (at(large, 14u, 23u) > 200u) && (at(large, 14u, 2u) == 0u),
              "an icon at the side_menu's size covers its folder's foot and not the space above it");
    for (unsigned int at = 0u; at < ICON_CACHE_ENTRIES; at += 1u)
    {
        if (icons.entry[at].used)
        {
            icons.entry[at].mask_bits.cover = NULL;
            icons.entry[at].used = 0;
        }
    }
    icons.count = 0u;

    // A shape of straight sides fills a cover of its own width and height. Each pixel takes its share inside the shape.
    // Where the outline of the shape goes over itself, the overlap is inside, as the nonzero fill of SVG has it
    float cover[6u * 4u] = {0.0f};
    const float box[8] = {1.0f, 1.0f, 3.5f, 1.0f, 3.5f, 3.0f, 1.0f, 3.0f};
    EMBED_CALL(icons_cover.polygon_fill, IconsCoverCfg, .cover = cover, .width = 6u, .height = 4u, .corner = box,
               .corners = 4u);
    cli_check((cover[(1u * 6u) + 1u] == 1.0f) && (cover[(2u * 6u) + 2u] == 1.0f),
              "a pixel inside the shape is covered whole");
    cli_check((cover[(1u * 6u) + 3u] > 0.4f) && (cover[(1u * 6u) + 3u] < 0.6f),
              "a pixel its side halves is covered by half");
    cli_check((cover[(1u * 6u) + 4u] == 0.0f) && (cover[0] == 0.0f) && (cover[(3u * 6u) + 1u] == 0.0f),
              "a pixel outside is clear");
    float folded[6u * 4u] = {0.0f};
    const float twice[16] = {0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f,
                             0.0f, 0.0f, 4.0f, 0.0f, 4.0f, 4.0f, 0.0f, 4.0f};
    EMBED_CALL(icons_cover.polygon_fill, IconsCoverCfg, .cover = folded, .width = 6u, .height = 4u, .corner = twice,
               .corners = 8u);
    cli_check(folded[(1u * 6u) + 1u] == 1.0f, "an outline that goes round twice is inside, not out");
    float offset[6u * 4u] = {0.0f};
    const float end[8] = {4.0f, 2.0f, 9.0f, 2.0f, 9.0f, 9.0f, 4.0f, 9.0f};
    EMBED_CALL(icons_cover.polygon_fill, IconsCoverCfg, .cover = offset, .width = 6u, .height = 4u, .corner = end,
               .corners = 4u);
    cli_check((offset[(3u * 6u) + 5u] == 1.0f) && (offset[(3u * 6u) + 3u] == 0.0f),
              "a shape past the cover fills what lies on it");
    int named = 1;
    for (unsigned int row = 0u; row < icons_shapes_count; row += 1u)
    {
        named = named && EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = icons_shapes[row].name);
    }
    cli_check(named, "the search by names finds each shape of the table, and thus the table is in the order of names");
    // the name of an icon in a cell that holds other bytes after the name
    int copied = 1;
    for (unsigned int row = 0u; row < icons_shapes_count; row += 1u)
    {
        char name[40];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .val = 'x', .bytes = sizeof(name));
        EMBED_CALL(cellul.copy, CatenaFinitaCfg, .dst = name, .src = icons_shapes[row].name, .cap = sizeof(name));
        copied = copied && EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = name);
    }
    cli_check(copied, "the search reads a name to its end and no further");
    cli_check(!EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = "bone_") &&
                  !EMBED_CALL(window_icons.icon_by_name, IconsCfg, .name = "bone_arrowsBB"),
              "the start of a name and a longer name are no icons");
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return cli_on_check();
}
