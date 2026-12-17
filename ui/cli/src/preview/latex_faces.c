// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// latex_faces.c: the LaTeX preview's font files, found as the window finds its faces and read whole once. cli_raster.c
// gives the shape of the read: the file's bytes in a cell of its size and the slack, and the ranges of its cmap in a
// cell of their own. A file past FONT_BYTES goes unread
#include "latex_faces.h"

#include "preview.h"

#include "../print/font_families.h"

// One file: whether the call looked for its path, the path, its bytes and their count, the ranges of its cmap, and the
// font read from them. `has` is 1 where the read succeeded
typedef struct
{
    int looked;
    char path[CLI_PATH_MAX_LEN];
    const unsigned char *data;
    unsigned long long size;
    unsigned int (*ranges)[3];
    Font font;
    int has;
    int read;
} LatexFile;

static LatexFile s_files[LATEX_FILES];

// the paths of the family that holds `file` found, each of its four styles, where the call did not look before
static void faces_paths(unsigned int file)
{
    if (s_files[file].looked)
    {
        return;
    }
    if (file == LATEX_FILE_MATH)
    {
        // the math face is a file of the tree, the same on every system
        char tree[CLI_PATH_MAX_LEN];
        char why[CLI_ERR_MSG_MAX_LEN];
        VerbaLinea err_msg = {why, sizeof(why), 0ULL};
        s_files[file].path[0] = '\0';
        if (EMBED_CALL(cli_tree_internal.tree_find, CliTreeCtx, .tree = tree))
        {
            EMBED_CALL(cli_root_internal.full, CliRootCtx, .root = tree, .err_msg = &err_msg,
                       .relative = LATEX_MATH_FACE_PATH, .joined = s_files[file].path);
        }
        s_files[file].looked = 1;
        return;
    }
    char paths[4][CLI_PATH_MAX_LEN];
    const unsigned int first = (file < LATEX_FILE_CODE) ? LATEX_FILE_SANS : LATEX_FILE_CODE;
    if (first == LATEX_FILE_SANS)
    {
        EMBED_CALL(cli_font_families.sans, CliFontFamiliesCfg, .paths = paths);
    }
    else
    {
        EMBED_CALL(cli_font_families.monospace, CliFontFamiliesCfg, .paths = paths);
    }
    for (unsigned int style = 0u; style < 4u; style += 1u)
    {
        memor.cpy(&(MemoriaCfg){.dst = s_files[first + style].path, .src = paths[style], .bytes = sizeof(paths[0])});
        s_files[first + style].looked = 1;
    }
}

// The file `file` read whole, where the call did not read it before. The program keeps it on the persistent tier: each
// layout and each PDF of the program reads from it, and no call holds its lifetime
static void faces_read(unsigned int file)
{
    LatexFile *const one = &s_files[file];
    if (one->read)
    {
        return;
    }
    one->read = 1;
    faces_paths(file);
    unsigned long long size = 0ULL;
    unsigned char *data =
        ((one->path[0] != '\0') &&
         EMBED_CALL(cli_path_size_internal.file_size, CliPathSizeCtx, .path = one->path, .size_pointer = &size) &&
         (size <= FONT_BYTES))
            ? g_platform_guard->persistent_buf_alloc(size + CLI_FILE_SLACK, g_cli_preview_owner)
            : NULL;
    if ((data == NULL) || !EMBED_CALL(cli_path_from_internal.file_read_at, CliPathFromCtx, .path = one->path,
                                      .from = 0ULL, .bytes_bytes = data, .count_u64 = size, .got = &size))
    {
        g_platform_guard->buf_release(data, g_cli_preview_owner);
        return;
    }
    memor.set(&(MemoriaCfg){.dst = data + size, .val = 0, .bytes = CLI_FILE_SLACK});
    unsigned int (*const ranges)[3] =
        g_platform_guard->persistent_buf_alloc(FONT_RANGES * sizeof(unsigned int[3]), g_cli_preview_owner);
    if (ranges == NULL)
    {
        g_platform_guard->buf_release(data, g_cli_preview_owner);
        return;
    }
    one->data = data;
    one->size = size;
    one->ranges = ranges;
    one->has = EMBED_CALL(font_data.read, FontDataCfg, .font_out = &one->font, .data = data, .size = size,
                          .ranges = ranges);
}

// 1 where the file `file` holds a font
static int faces_has(unsigned int file)
{
    if (file >= LATEX_FILES)
    {
        return 0;
    }
    faces_read(file);
    return s_files[file].has;
}

unsigned int latex_file_of(unsigned int face, unsigned int flags)
{
    if (face == CLI_PREVIEW_FACE_MATH)
    {
        return faces_has(LATEX_FILE_MATH) ? LATEX_FILE_MATH : LATEX_FILES;
    }
    const unsigned int first = (face == CLI_PREVIEW_FACE_CODE) ? LATEX_FILE_CODE : LATEX_FILE_SANS;
    const unsigned int style =
        (((flags & CLI_PREVIEW_BOLD) != 0u) ? 1u : 0u) + (((flags & CLI_PREVIEW_ITALIC) != 0u) ? 2u : 0u);
    if (faces_has(first + style))
    {
        return first + style;
    }
    // the window's faces fall back so: bold italic to bold, and every style to the regular
    if ((style == 3u) && faces_has(first + 1u))
    {
        return first + 1u;
    }
    return faces_has(first) ? first : LATEX_FILES;
}

const Font *latex_file_font(unsigned int file)
{
    return faces_has(file) ? &s_files[file].font : NULL;
}

const unsigned char *latex_file_bytes(unsigned int file, unsigned long long *size_out)
{
    *size_out = faces_has(file) ? s_files[file].size : 0ULL;
    return faces_has(file) ? s_files[file].data : NULL;
}

int latex_file_advance(unsigned int file, unsigned int code, unsigned int size, int *advance_out)
{
    const Font *const font = latex_file_font(file);
    if (font == NULL)
    {
        return 0;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    if ((glyph == 0u) && (code != 0u))
    {
        return 0;
    }
    // an advance in font units is below 65536, and a size is a few hundred, far inside a long long
    const float advance = EMBED_CALL(font_glyph_table.advance, FontGlyphCfg, .font = font, .glyph = glyph);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    const long long thousandths = ((long long)advance * 1000LL * (long long)size) + (units / 2LL);
    // the advance of one glyph is far inside an int
    *advance_out = (int)(thousandths / units);
    return 1;
}

void latex_file_ink(unsigned int file, unsigned int code, unsigned int size, int *top_out, int *foot_out)
{
    *top_out = 0;
    *foot_out = 0;
    const Font *const font = latex_file_font(file);
    if (font == NULL)
    {
        return;
    }
    const unsigned int glyph = EMBED_CALL(font_character.glyph, FontCfg, .font = font, .character = code);
    unsigned long long from = 0ULL;
    unsigned long long to = 0ULL;
    if (!EMBED_CALL(font_glyph_table.glyph_range, FontGlyphCfg, .font = font, .glyph = glyph, .from = &from,
                    .to = &to) ||
        (to <= from + 10ULL))
    {
        return;
    }
    // a glyph's header holds its contours, then its least x and y, then its most x and y
    const int least_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 4ULL);
    const int most_y = EMBED_CALL(font_at.i16, FontAtCfg, .font = font, .at = from + 8ULL);
    const long long units = (font->units > 0.0f) ? (long long)font->units : 1000LL;
    // a coordinate in font units is a 16 bit number, and a size is a few hundred, far inside a long long
    *top_out = (int)(((long long)most_y * 1000LL * (long long)size) / units);
    *foot_out = (int)(((long long)least_y * 1000LL * (long long)size) / units);
}
