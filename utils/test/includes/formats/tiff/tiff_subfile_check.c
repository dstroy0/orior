// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_subfile_check.c: the TIFF reader takes the pages of the array and steps over the images that are not (TIFF
// 6.0, Section 8). A reduced-resolution image has NewSubfileType bit 0, and a transparency mask bit 2. SubfileType 2
// is the older mark of a reduced image. Each case writes a small little-endian TIFF of 16-bit gray strips, with
// unpacked data. Every full page holds known words, and every other image a fill word the read must never give.
//
// One case is a cloud-optimized layout: the image, then its overviews and a mask. Another leads with a preview, as a
// DNG does. One marks its overview by SubfileType. A stack keeps an overview after each page, and NewSubfileType bit 1
// marks pages of a stack that stay. A file of reduced images only has no page.
//
//     utils/test/includes/formats/tiff/tiff_subfile_check.sh
#include "../../../../../includes/formats/tiff/tiff.h"
#include "../../../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"

#define CHECK_WIDTH 6u
#define CHECK_HEIGHT 4u
#define CHECK_FILE_BYTES 4096u
#define CHECK_PAGES_MAX 3u
#define CHECK_FILL 0xA5A5u

// one IFD of a case: whether it is a full page, and the subfile fields it carries (0 for none)
typedef struct
{
    unsigned int full;
    unsigned int new_subfile;
    unsigned int has_new_subfile;
    unsigned int old_subfile;
} CheckImage;

typedef struct
{
    const char *name;
    unsigned int images;
    CheckImage image[6];
    // the full pages the read must give, 0 where the reader must refuse the file
    unsigned int pages;
} CheckCase;

static const CheckCase s_cases[] = {
    {"cog", 4u, {{1u, 0u, 0u, 0u}, {0u, 1u, 1u, 0u}, {0u, 1u, 1u, 0u}, {0u, 4u, 1u, 0u}}, 1u},
    {"preview_first", 2u, {{0u, 1u, 1u, 0u}, {1u, 0u, 1u, 0u}}, 1u},
    {"old_subfile", 2u, {{1u, 0u, 0u, 1u}, {0u, 0u, 0u, 2u}}, 1u},
    {"stack",
     6u,
     {{1u, 0u, 0u, 0u}, {0u, 1u, 1u, 0u}, {1u, 0u, 0u, 0u}, {0u, 1u, 1u, 0u}, {1u, 0u, 0u, 0u}, {0u, 5u, 1u, 0u}},
     3u},
    {"stack_bit1", 2u, {{1u, 2u, 1u, 0u}, {1u, 2u, 1u, 0u}}, 2u},
    {"reduced_only", 2u, {{0u, 1u, 1u, 0u}, {0u, 1u, 1u, 0u}}, 0u}};

static unsigned char s_file[CHECK_FILE_BYTES];
static unsigned long long s_at;
static unsigned char s_out[CHECK_PAGES_MAX * CHECK_WIDTH * CHECK_HEIGHT * 2u];
static unsigned int s_passed;
static unsigned int s_failed;

static void check_line(const char *name, const char *what, int passed)
{
    s_passed += passed ? 1u : 0u;
    s_failed += passed ? 0u : 1u;
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, passed ? "  pass  " : "  FAIL  ");
    mmgr_line_put(out, name);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static void put_word(unsigned long long at, unsigned long long value, unsigned int bytes)
{
    for (unsigned int place = 0u; place < bytes; place += 1u)
    {
        s_file[at + place] = (unsigned char)((value >> (8u * place)) & 0xFFULL);
    }
}

// the word of pixel `index` of full page `page`, its top bit set in every other pixel
static unsigned int check_word(unsigned int page, unsigned int index)
{
    return ((page * 1000u) + (index * 37u) + 11u) ^ (((index & 1u) != 0u) ? 0x8000u : 0u);
}

static void put_entry(unsigned long long *entry, unsigned int tag, unsigned int type, unsigned long long value)
{
    put_word(*entry, tag, 2u);
    put_word(*entry + 2ULL, type, 2u);
    put_word(*entry + 4ULL, 1ULL, 4u);
    put_word(*entry + 8ULL, value, (type == 3u) ? 2u : 4u);
    *entry += 12ULL;
}

// One IFD and its strip. A full page takes the words of its place among the full pages. A reduced image is half the
// size and holds the fill word. Returns where the IFD's next offset sits
static unsigned long long put_image(const CheckImage *image, unsigned int page)
{
    const unsigned int width = (image->full != 0u) ? CHECK_WIDTH : (CHECK_WIDTH / 2u);
    const unsigned int height = (image->full != 0u) ? CHECK_HEIGHT : (CHECK_HEIGHT / 2u);
    const unsigned int entries = 9u + image->has_new_subfile + ((image->old_subfile != 0u) ? 1u : 0u);
    const unsigned long long ifd = s_at;
    const unsigned long long data = ifd + 2ULL + (12ULL * entries) + 4ULL;
    put_word(ifd, entries, 2u);
    unsigned long long entry = ifd + 2ULL;
    // the entries sort by tag (Section 2)
    if (image->has_new_subfile != 0u)
    {
        put_entry(&entry, 254u, 4u, image->new_subfile);
    }
    if (image->old_subfile != 0u)
    {
        put_entry(&entry, 255u, 3u, image->old_subfile);
    }
    put_entry(&entry, 256u, 3u, width);
    put_entry(&entry, 257u, 3u, height);
    put_entry(&entry, 258u, 3u, 16u);
    put_entry(&entry, 259u, 3u, 1u);
    put_entry(&entry, 262u, 3u, 1u);
    put_entry(&entry, 273u, 4u, data);
    put_entry(&entry, 277u, 3u, 1u);
    put_entry(&entry, 278u, 3u, height);
    put_entry(&entry, 279u, 4u, 2ULL * width * height);
    const unsigned long long next_at = entry;
    put_word(next_at, 0ULL, 4u);
    for (unsigned int index = 0u; index < (width * height); index += 1u)
    {
        put_word(data + (2ULL * index), (image->full != 0u) ? check_word(page, index) : CHECK_FILL, 2u);
    }
    s_at = data + (2ULL * width * height);
    s_at += s_at & 1ULL;
    return next_at;
}

static long long check_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    return platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got) ? (long long)got : -1LL;
}

static long long check_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
}

static void check_case(const CheckCase *one, const char *folder)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = s_file, .bytes = EMBED_SIZEOF(s_file), .val = 0);
    s_file[0] = 'I';
    s_file[1] = 'I';
    put_word(2ULL, 42ULL, 2u);
    s_at = 8ULL;
    unsigned long long link = 4ULL;
    unsigned int page = 0u;
    for (unsigned int at = 0u; at < one->images; at += 1u)
    {
        put_word(link, s_at, 4u);
        link = put_image(&one->image[at], page);
        page += one->image[at].full;
    }
    char path[512];
    VerbaLinea line = mmgr_line_over(path, EMBED_SIZEOF(path));
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, one->name);
    mmgr_line_put(&line, ".tif");
    (void)mmgr_line_finish(&line);
    if (!platform_file_written(path, s_file, s_at))
    {
        check_line(one->name, "the file was not written", 0);
        return;
    }
    EngineIngestTools tools;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &tools, .bytes = EMBED_SIZEOF(tools), .val = 0);
    tools.read = check_read;
    tools.size = check_size;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    EngineArrayExtent extent;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &extent, .bytes = EMBED_SIZEOF(extent), .val = 0);
    const EngineDescribeRequest describe = {path, EMBED_NULL, &tools, &extent, &error};
    const long described = tiff_describe(&describe);
    if (one->pages == 0u)
    {
        check_line(one->name, "a file of reduced images only is refused", described != 0L);
        return;
    }
    const unsigned int stacked = (one->pages > 1u) ? 1u : 0u;
    const unsigned int rank = 2u + stacked;
    check_line(one->name, "the describe gives the full pages and their size",
               (described == 0L) && (extent.rank == rank) && (extent.sizes[rank - 2u] == CHECK_HEIGHT) &&
                   (extent.sizes[rank - 1u] == CHECK_WIDTH) && ((stacked == 0u) || (extent.sizes[0] == one->pages)));
    if (described != 0L)
    {
        return;
    }
    const EngineArrayRead read = {path,  EMBED_NULL,          &tools,     &extent, 0ULL, extent.sizes[0],
                                  s_out, EMBED_SIZEOF(s_out), EMBED_NULL, &error};
    const long long got = tiff_read(&read);
    const unsigned int per_page = CHECK_WIDTH * CHECK_HEIGHT;
    unsigned int same = (got == (long long)(2u * per_page * one->pages)) ? 1u : 0u;
    for (unsigned int at = 0u; (same != 0u) && (at < (per_page * one->pages)); at += 1u)
    {
        const unsigned int word = (unsigned int)s_out[2u * at] | ((unsigned int)s_out[(2u * at) + 1u] << 8u);
        same = (word == check_word(at / per_page, at % per_page)) ? 1u : 0u;
    }
    check_line(one->name, "the read gives every full page's words and no reduced image", same != 0u);
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        VerbaLinea *const out = platform_line_out();
        mmgr_line_put(out, "usage: tiff_subfile_check <folder>\n");
        platform_line_out_ended();
        return 2;
    }
    for (unsigned int at = 0u; at < (EMBED_SIZEOF(s_cases) / EMBED_SIZEOF(s_cases[0])); at += 1u)
    {
        check_case(&s_cases[at], words[1]);
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  tiff_subfile_check: ");
    mmgr_line_decimal(out, s_passed + s_failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_failed == 0u) ? 0 : 1;
}
