// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// icon_file.c: the write of the icon file of tab. The writer of the run puts it into the folder it runs in. The file
// orior.ico has the eye that the window of tab draws as its icon. It has every size at which the system shows an icon
// (formats/ico/ico_write.h)
#include "../../../../../includes/file_defs/qry/writer/qry_member.h"
#include "../../../../../includes/formats/ico/ico_write.h"
#include "../../../../../includes/platform/platform.h"
#include "../../../../../includes/window/block.h"
#include "../../../../../includes/window/pages.h"
#include "../../../../../ui/gui/src/gui_icons.h"
#include "../../../../../ui/gui/src/window.h"

// the sizes the file has, the system's own from the list's smallest to the largest it shows
static const unsigned int s_sizes[] = {16u, 24u, 32u, 48u, 64u, 128u, 256u};
#define ICON_SIZES (EMBED_SIZEOF(s_sizes) / EMBED_SIZEOF(s_sizes[0]))

// the window that the draw of the eye reads its icons and its colors from, and its colors
static WindowWindow s_window;
static PaletteOwn s_palette;
// the pixels of one icon, at the largest side
static Color s_pixels[ICO_WRITE_SIDE * ICO_WRITE_SIDE];

static void put_line(const char *name, const char *text)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, name);
    mmgr_line_put(output_line, text);
    mmgr_line_ch(output_line, '\n');
    platform_line_out_ended();
}

// The eye of tab at `size`, as its window draws it. The pixels of its raster lie in the block of the window, and thus
// no release goes to the pool
static int eye_drawn(unsigned int size, Color *pixels)
{
    Raster icon;
    memor.set(&(MemoriaCfg){.dst = &icon, .val = 0, .bytes = EMBED_SIZEOF(icon)});
    if (!EMBED_CALL(cli_window_icon.icon, GuiWindowIconCfg, .window = &s_window, .icon = &icon, .size = size))
    {
        return 0;
    }
    memor.cpy(&(MemoriaCfg){.dst = pixels, .src = icon.pixels, .bytes = (embed_word)size * size * EMBED_SIZEOF(Color)});
    return 1;
}

// The icon that `drawn` draws written as the file `name`: 1, or 0 with the reason put. The file goes in one cell of the
// temporary tier at the count of its bytes. The writer of the run then takes the file whole
static int file_written(const char *name, IcoWriteDrawn *drawn)
{
    const IcoWriteCfg sizes = {.sizes = s_sizes, .count = (unsigned int)ICON_SIZES};
    const unsigned long long count = formats_ico_write.bound(&sizes);
    char *const cell = (char *)platform_cell_taken(count, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (cell == EMBED_NULL)
    {
        put_line(name, " could not be written");
        return 0;
    }
    unsigned long long size = 0ULL;
    // Explicit cast takes the cell as bytes with no sign
    const unsigned int answer =
        EMBED_CALL(formats_ico_write.written, IcoWriteCfg, .sizes = s_sizes, .count = (unsigned int)ICON_SIZES,
                   .drawn = drawn, .pixels = s_pixels, .out = (unsigned char *)cell, .room = count, .size_out = &size);
    const int written = (answer == ICO_WRITTEN) && (qry_member_written(name, cell, size) != 0ULL);
    platform_cell_released(cell, platform_place_g_program_owner);
    put_line(name, written ? " written, 16 to 256"
                           : ((answer == ICO_WRITE_UNDRAWN) ? " was not drawn" : " could not be written"));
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
    EMBED_CALL(palette_scheme.own_init, PaletteCfg, .own = &s_palette, .scheme = SCHEME_DARK);
    s_window.palette = &s_palette.colors;
    const int written = file_written("orior.ico", eye_drawn);
    EMBED_CALL(window_block_size.free, BlockSizeCfg);
    return written ? 0 : 1;
}
