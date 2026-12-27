// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icon_file.c: the write of the icon files of the programs. The run's writer puts them into the folder it runs in.
// The first, orior.ico, holds the eye that the window of tab draws as its icon. The second, reddo.ico, holds the prism
// of the windows of r2d and reddo2d. Each file has every size at which the system shows an icon. Each image is a
// 32-bit bitmap with its alpha and an empty mask
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/reddo/icon/reddo_icon.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/pages.h"
#include "../../../../../includes/window/path_icon.h"
#include "../../../../../ui/gui/src/gui_icons.h"
#include "../../../../../ui/gui/src/window.h"

// the sizes the file holds, the system's own from the list's smallest to the largest it shows
static const unsigned int s_sizes[] = {16u, 24u, 32u, 48u, 64u, 128u, 256u};
#define ICON_SIZES (EMBED_SIZEOF(s_sizes) / EMBED_SIZEOF(s_sizes[0]))
// the file's head and one image's entry, and a bitmap's header, in bytes as the format positions them
#define ICON_HEAD 6u
#define ICON_ENTRY 16u
#define ICON_BITMAP_HEADER 40u

// a file of icons: its name, and the draw of its icon at `size` into the pixels of the program, 1 or 0
typedef struct
{
    const char *name;
    int (*drawn)(unsigned int size);
} IconFile;

// the window that the draw of the eye reads its icons and its colors from
static WindowWindow s_window;
// the pixels of one icon, at the largest side
static Color s_pixels[PATH_ICON_SIDE * PATH_ICON_SIDE];

static void put_line(const char *name, const char *text)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, name);
    mmgr_line_put(output_line, text);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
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

// The eye of tab at `size`, as its window draws it. The pixels of its raster lie in the block of the window, and thus
// no release goes to the pool
static int eye_drawn(unsigned int size)
{
    Raster icon;
    memor.set(&(MemoriaCfg){.dst = &icon, .val = 0, .bytes = EMBED_SIZEOF(icon)});
    if (!EMBED_CALL(cli_window_icon.icon, GuiWindowIconCfg, .window = &s_window, .icon = &icon, .size = size))
    {
        return 0;
    }
    memor.cpy(
        &(MemoriaCfg){.dst = s_pixels, .src = icon.pixels, .bytes = (embed_word)size * size * EMBED_SIZEOF(Color)});
    return 1;
}

// the prism of reddo at `size`, as its windows draw it
static int prism_drawn(unsigned int size)
{
    const Raster icon = {.width = size, .height = size, .pixels = s_pixels};
    return EMBED_CALL(path_icon.drawn, PathIconCfg, .icon = &s_reddo_icon, .raster = &icon, .owner = g_raster_owner);
}

// the pixels of the program put on the line as one image of the file at `size`
static void image_put(VerbaLinea *file, unsigned int size)
{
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
            put(file, s_pixels[(row - 1u) * size + column], 4u);
        }
    }
    const unsigned int mask_row = ((size + 31u) / 32u) * 4u;
    for (unsigned int byte = 0u; byte < mask_row * size; byte += 1u)
    {
        put(file, 0u, 1u);
    }
}

// The file `icons` written: 1, or 0 with the reason put. The file goes in one cell of the temporary tier, at the count
// of its bytes, as krep_file_begun takes a k-file. The cell has one more byte for the terminator of the line. The run's
// writer then takes the file whole
static int file_written(const IconFile *icons)
{
    unsigned long long count = ICON_HEAD + (ICON_ENTRY * (unsigned long long)ICON_SIZES);
    for (unsigned int at = 0u; at < ICON_SIZES; at += 1u)
    {
        count += image_bytes(s_sizes[at]);
    }
    char *const cell =
        (char *)platform_cell_taken(count + 1ULL, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        put_line(icons->name, " could not be written");
        return 0;
    }
    // a cell that the process holds has a size that an embed_word counts
    VerbaLinea line = mmgr_line_over(cell, (embed_word)(count + 1ULL));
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
    int drawn = 1;
    for (unsigned int at = 0u; (at < ICON_SIZES) && drawn; at += 1u)
    {
        drawn = icons->drawn(s_sizes[at]);
        if (drawn)
        {
            image_put(file, s_sizes[at]);
        }
    }
    const int written = drawn && (mmgr_line_ok(file) != 0) && (line.at == count) &&
                        (qry_member_written(icons->name, cell, line.at) != 0ULL);
    platform_cell_released(cell, platform_place_g_program_owner);
    put_line(icons->name, written ? " written, 16 to 256" : (drawn ? " could not be written" : " was not drawn"));
    return written;
}

int program_main(int word_count, char **words)
{
    (void)word_count;
    (void)words;
    (void)pool_made(POOL_BYTES);
    // the eye takes three parts of the window of tab: the block, the icons and the dark colors
    if (!EMBED_CALL(window_block_size.init, BlockSizeCfg, .pages = window_block_pages(), .width = 1440u,
                    .height = 920u))
    {
        put_line("icon_file: ", "the block of the window is not there");
        return 1;
    }
    EMBED_CALL(window_icons.init, IconsCfg, .shapes = gui_icons, .shapes_count = GUI_ICONS_COUNT);
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_window.palette_own, .scheme = SCHEME_DARK);
    s_window.palette = &s_window.palette_own.colors;
    static const IconFile s_files[] = {{"orior.ico", eye_drawn}, {"reddo.ico", prism_drawn}};
    int written = 1;
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_files) / EMBED_SIZEOF(s_files[0])); at += 1u)
    {
        written = file_written(&s_files[at]) && written;
    }
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return written ? 0 : 1;
}
