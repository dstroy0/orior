// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icon_file.c: the program's icon file, orior.ico, which goes through the run's writer into the folder it runs in.
// It holds the eye that the window draws as its icon, at every size the system shows an icon. Each image is a 32-bit
// bitmap with its alpha and an empty mask
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../ui/cli/src/command_line/cli_internal.h"
#include "../../../../../ui/gui/src/window.h"

// the sizes the file holds, the system's own from the list's smallest to the largest it shows
static const unsigned int s_sizes[] = {16u, 24u, 32u, 48u, 64u, 128u, 256u};
#define ICON_SIZES (sizeof(s_sizes) / sizeof(s_sizes[0]))
// the file's head and one image's entry, and a bitmap's header, in bytes as the format positions them
#define ICON_HEAD 6u
#define ICON_ENTRY 16u
#define ICON_BITMAP_HEADER 40u

static void woken(void *context)
{
    (void)context;
}

// `value`'s low `bytes` put on the line little-endian
static void put(VerbaLinea *file, unsigned int value, unsigned int bytes)
{
    for (unsigned int byte = 0u; byte < bytes; byte += 1u)
    {
        // the mask keeps one byte, which a char holds
        mmgr_line_ch(file, (char)((value >> (8u * byte)) & 0xffu));
    }
}

// the bytes of one image: the bitmap header, the pixels, and the mask of one bit a pixel with rows padded to a word
static unsigned int image_bytes(unsigned int size)
{
    const unsigned int mask_row = ((size + 31u) / 32u) * 4u;
    return ICON_BITMAP_HEADER + size * size * 4u + mask_row * size;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)cli_pool_made(CLI_POOL_BYTES);
    char why_text[1024];
    VerbaLinea why = {why_text, sizeof(why_text), 0ULL};
    static GuiWindow window;
    if (!EMBED_CALL(gui_window_woken.begin, GuiWindowWokenCfg, .window = &window, .err_msg = &why))
    {
        mmgr_line_finish(&why);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "the window did not begin: ");
            mmgr_line_put(output_line, why_text);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    // The file goes in one cell of the temporary tier, at the count of its bytes, as krep_file_begun takes a k-file.
    // The cell has one more byte for the terminator of the line. The run's writer then takes the file whole
    unsigned long long count = ICON_HEAD + (ICON_ENTRY * (unsigned long long)ICON_SIZES);
    for (unsigned int at = 0u; at < ICON_SIZES; at += 1u)
    {
        count += image_bytes(s_sizes[at]);
    }
    char *const cell =
        (char *)platform_cell_taken(count + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "orior.ico could not be written");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 1;
    }
    // a cell that the process holds has a size that a size_t counts
    VerbaLinea line = mmgr_line_over(cell, (size_t)(count + 1ULL));
    VerbaLinea *const file = &line;
    put(file, 0u, 2u);
    put(file, 1u, 2u);
    put(file, (unsigned int)ICON_SIZES, 2u);
    unsigned int offset = ICON_HEAD + ICON_ENTRY * (unsigned int)ICON_SIZES;
    for (unsigned int at = 0u; at < ICON_SIZES; at += 1u)
    {
        const unsigned int size = s_sizes[at];
        // the file holds a side of 256 as 0, the byte's wrap that the format reads as 256
        put(file, size & 0xffu, 1u);
        put(file, size & 0xffu, 1u);
        put(file, 0u, 2u);
        put(file, 1u, 2u);
        put(file, 32u, 2u);
        put(file, image_bytes(size), 4u);
        put(file, offset, 4u);
        offset += image_bytes(size);
    }
    for (unsigned int at = 0u; at < ICON_SIZES; at += 1u)
    {
        const unsigned int size = s_sizes[at];
        GuiRaster icon;
        memor.set(&(MemoriaCfg){.dst = &icon, .val = 0, .bytes = sizeof(icon)});
        if (!EMBED_CALL(cli_window_icon.icon, GuiWindowIconCfg, .window = &window, .icon = &icon, .size = size))
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "the icon at ");
                mmgr_line_decimal(output_line, size, 1u);
                mmgr_line_put(output_line, " was not drawn");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_cell_released(cell, platform_place_g_program_owner);
            return 1;
        }
        put(file, ICON_BITMAP_HEADER, 4u);
        put(file, size, 4u);
        // the header's height counts the pixels and the mask both
        put(file, size * 2u, 4u);
        put(file, 1u, 2u);
        put(file, 32u, 2u);
        put(file, 0u, 4u);
        put(file, size * size * 4u, 4u);
        put(file, 0u, 4u);
        put(file, 0u, 4u);
        put(file, 0u, 4u);
        put(file, 0u, 4u);
        // the rows bottom up, a pixel's blue, green, red and alpha bytes in that order, which a color's word holds
        for (unsigned int row = size; row > 0u; row -= 1u)
        {
            for (unsigned int column = 0u; column < size; column += 1u)
            {
                put(file, icon.pixels[(row - 1u) * size + column], 4u);
            }
        }
        const unsigned int mask_row = ((size + 31u) / 32u) * 4u;
        for (unsigned int byte = 0u; byte < mask_row * size; byte += 1u)
        {
            put(file, 0u, 1u);
        }
        g_platform_guard->buf_release(icon.pixels, g_gui_raster_owner);
        icon.pixels = NULL;
        icon.width = 0u;
        icon.height = 0u;
    }
    const int written =
        (mmgr_line_ok(file) != 0) && (line.at == count) && (qry_member_written("orior.ico", cell, line.at) != 0ULL);
    platform_cell_released(cell, platform_place_g_program_owner);
    EMBED_CALL(gui_window_table.end, GuiWindowCfg, .window = &window);
    if (!written)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior.ico could not be written");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
        return 1;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "orior.ico written with ");
        mmgr_line_decimal(output_line, (unsigned int)ICON_SIZES, 1u);
        mmgr_line_put(output_line, " sizes, ");
        mmgr_line_decimal(output_line, s_sizes[0], 1u);
        mmgr_line_put(output_line, " to ");
        mmgr_line_decimal(output_line, s_sizes[ICON_SIZES - 1u], 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return 0;
}
