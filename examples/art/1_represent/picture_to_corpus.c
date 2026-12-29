// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// Catalog: ART-1-002
//
// A picture as a corpus with one byte of gray for each pixel, row after row.
//
//   Usage:  examples/art/build_art.sh picture_to_corpus picture.jpg corpus.sym [more pairs ...]
//
// The other examples of this folder read such a corpus. It has no width in it, and some of them test if the width comes
// back from the bytes alone. The program prints the size of each picture for the ones that need it.
#include "../picture_file.h"

#define CORPUS_PLACE platform_place_g_program_owner
#define CORPUS_PIXELS (4096ULL * 4096ULL)

// the numbers of one picture, the colors that its file gives, and its bytes
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return (CORPUS_PIXELS * 16ULL) + (1ULL << 28u);
}

static int corpus_written(VerbaLinea *line, const char *from, const char *to, int *values)
{
    Picture picture = {.channels = 1u, .bits = 8u, .values = values};
    if (picture_read(from, &picture, CORPUS_PIXELS) != PICTURE_MADE)
    {
        mmgr_line_put(line, "  no picture reads at ");
        mmgr_line_put(line, from);
        mmgr_line_ch(line, '\n');
        return 0;
    }
    const unsigned long long pixels = (unsigned long long)picture.width * picture.height;
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(pixels, CORPUS_PLACE, PLATFORM_TIER_TEMPORARY);
    for (unsigned long long at = 0ULL; (bytes != EMBED_NULL) && (at < pixels); at += 1ULL)
    {
        // Explicit cast of a gray from 0 to 255
        bytes[at] = (unsigned char)values[at];
    }
    const int ok = (bytes != EMBED_NULL) && platform_file_written(to, bytes, pixels);
    platform_cell_released(bytes, CORPUS_PLACE);
    mmgr_line_put(line, "  ");
    mmgr_line_put(line, to);
    mmgr_line_put(line, ok ? ": width " : " did not go to its file: width ");
    mmgr_line_decimal(line, picture.width, 1u);
    mmgr_line_put(line, ", height ");
    mmgr_line_decimal(line, picture.height, 1u);
    mmgr_line_ch(line, '\n');
    return ok;
}

int program_main(int argc, char **argv)
{
    VerbaLinea *const line = platform_line_out();
    if ((argc < 3) || ((argc % 2) == 0))
    {
        mmgr_line_put(line, "usage: picture_to_corpus picture corpus.sym [more pairs ...]\n");
        return 1;
    }
    int *const values =
        (int *)platform_cell_taken(CORPUS_PIXELS * EMBED_SIZEOF(int), CORPUS_PLACE, PLATFORM_TIER_TEMPORARY);
    int ok = values != EMBED_NULL;
    for (int at = 1; ok && ((at + 1) < argc); at += 2)
    {
        ok = corpus_written(line, argv[at], argv[at + 1], values);
    }
    platform_cell_released(values, CORPUS_PLACE);
    return ok ? 0 : 1;
}
