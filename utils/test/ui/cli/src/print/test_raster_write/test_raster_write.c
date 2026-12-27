// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// test_raster_write.c: the cases of one source, named below.
// Each function of the source gets a case that shows what it does. The source:
// ui/cli/src/print/raster_write.c
//
// Its cases come from the first suite test_raster.
//
// test_raster.c: the compression restores each pixel, and a listing draws ink where its text is and writes both raster
// formats
#include "ui/cli/src/print/print.h"
#include "utils/test/src/ui/cli/unit/support/cli_unity.h"

// the max bytes of a page drawn here, and of a raster written
#define RASTER_PAGE (1240ULL * 1754ULL * 3ULL)

#define RASTER_OUT (16ULL << 20u)

static unsigned char s_page[RASTER_PAGE];

static unsigned char s_back[RASTER_PAGE];

static char s_out[RASTER_OUT];

// the pixels decompressed into `back`: each line's repeat, then its runs; their count
static unsigned long long decompressed(const unsigned char *data, unsigned long long size, unsigned long long width,
                                       unsigned long long height, unsigned long long channels, unsigned char *back)
{
    unsigned long long out = 0ULL;
    unsigned long long at = 0ULL;
    const unsigned long long line_size = width * channels;
    while ((out < width * height * channels) && (at < size))
    {
        const unsigned long long repeat = (unsigned long long)data[at] + 1ULL;
        at += 1ULL;
        const unsigned long long start = out;
        while ((out - start < line_size) && (at < size))
        {
            const unsigned int control = data[at];
            at += 1ULL;
            if (control < 128u)
            {
                for (unsigned int each = 0u; each <= control; each += 1u)
                {
                    memor.cpy(&(MemoriaCfg){.dst = back + out, .src = data + at, .bytes = channels});
                    out += channels;
                }
                at += channels;
            }
            else
            {
                const unsigned long long count = 257ULL - control;
                memor.cpy(&(MemoriaCfg){.dst = back + out, .src = data + at, .bytes = count * channels});
                out += count * channels;
                at += count * channels;
            }
        }
        for (unsigned long long again = 1ULL; again < repeat; again += 1ULL)
        {
            memor.cpy(&(MemoriaCfg){.dst = back + out, .src = back + start, .bytes = line_size});
            out += line_size;
        }
    }
    return out;
}

// a small page of mostly white with one patterned line, compressed: the compressed size
static unsigned long long small_page_compressed(void)
{
    CliPixels page = {300ULL, 7ULL, 3ULL, s_page};
    memor.set(&(MemoriaCfg){.dst = s_page, .val = 255, .bytes = 300u * 7u * 3u});
    for (unsigned int across = 0u; across < 300u; across += 1u)
    {
        // the pattern's value is below 7
        s_page[(3u * 300u + across) * 3u] = (unsigned char)(across % 7u);
    }
    s_page[5u * 900u + 10u] = 0u;
    VerbaLinea out = {s_out, EMBED_SIZEOF(s_out), 0ULL};
    EMBED_CALL(cli_print_layout.compress, CliPrintLayoutCfg, .page = &page, .out = &out);
    return out.at;
}

void setUp(void)
{
    cli_unity_begun();
}

void tearDown(void)
{
}

void test_the_compression_is_smaller_than_the_page(void)
{
    TEST_ASSERT_LESS_THAN_UINT64(300ULL * 7ULL * 3ULL, small_page_compressed());
}

void test_the_compression_restores_each_pixel(void)
{
    const unsigned long long size = small_page_compressed();
    TEST_ASSERT_EQUAL_UINT64(300ULL * 7ULL * 3ULL,
                             decompressed((const unsigned char *)s_out, size, 300ULL, 7ULL, 3ULL, s_back));
    TEST_ASSERT_EQUAL_MEMORY(s_page, s_back, 300u * 7u * 3u);
}
