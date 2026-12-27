// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr_bytes_check.c: kcr's byte coder over one file, in the blocks of the byte form of a crystal. Each block codes on
// its own, as compression_bytes_encode codes it, and then decodes. The check gives the coded bytes, the time of the
// encode and of the decode, and whether each block comes back byte for byte. Each block then codes again with no out,
// and that count must equal the bytes of its code.
//
//     utils/test/includes/codecs/kcr/kcr_bytes_check.sh <file>
#include "../../../../../includes/codecs/kcr/compression.h"
#include "../../../../../includes/file_defs/kcr/kcr_codec.h"
#include "../../../../../includes/platform/platform.h"

#define KCR_BYTES_CHECK_PLACE platform_place_g_program_owner

// The pool of the check: the file, its codes and its decode, each up to a file of 300 MiB, and the work of the coder
unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 30;
}

// The cells of one check: the file, the codes of its blocks, the blocks decoded back and the work of the coder. Each
// lives for the call of program_main, and it gives each back before it returns. Thus each is on the temporary tier
typedef struct
{
    unsigned char *source;
    unsigned char *codes;
    unsigned char *back;
    unsigned char *work;
} KcrBytesCheckCells;

static void kcr_bytes_check_released(const KcrBytesCheckCells *cells)
{
    platform_cell_released(cells->work, KCR_BYTES_CHECK_PLACE);
    platform_cell_released(cells->back, KCR_BYTES_CHECK_PLACE);
    platform_cell_released(cells->codes, KCR_BYTES_CHECK_PLACE);
    platform_cell_released(cells->source, KCR_BYTES_CHECK_PLACE);
}

// the bytes of block `block` of a file of `count` bytes
static unsigned long long kcr_bytes_check_block_bytes(unsigned long long count, unsigned long long block)
{
    const unsigned long long from = block * COMPRESSION_BYTES_BLOCK;
    return ((count - from) < COMPRESSION_BYTES_BLOCK) ? (count - from) : COMPRESSION_BYTES_BLOCK;
}

static void kcr_bytes_check_said(const char *path, unsigned long long count, unsigned long long coded,
                                 unsigned long long encode_ns, unsigned long long decode_ns, int whole, int counted)
{
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  ");
    mmgr_line_put(out, path);
    mmgr_line_put(out, ": ");
    mmgr_line_decimal(out, coded, 1u);
    mmgr_line_put(out, " bytes of ");
    mmgr_line_decimal(out, count, 1u);
    mmgr_line_put(out, ", the encode ");
    mmgr_line_decimal(out, encode_ns / 1000000ULL, 1u);
    mmgr_line_put(out, " ms, the decode ");
    mmgr_line_decimal(out, decode_ns / 1000000ULL, 1u);
    mmgr_line_put(out, whole ? " ms, every block back byte for byte" : " ms, a block DIFFERS");
    mmgr_line_put(out, counted ? ", every count equal to its code\n" : ", a count DIFFERS\n");
    platform_line_out_ended();
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        return 2;
    }
    const char *const path = words[1];
    unsigned long long bytes = 0ULL;
    if (platform_file_size(path, &bytes) == 0)
    {
        return 2;
    }
    const unsigned long long blocks = (bytes + COMPRESSION_BYTES_BLOCK - 1ULL) / COMPRESSION_BYTES_BLOCK;
    const unsigned long long room = blocks * kcr_bytes_bound(COMPRESSION_BYTES_BLOCK);
    const unsigned long long most = (bytes < COMPRESSION_BYTES_BLOCK) ? bytes : COMPRESSION_BYTES_BLOCK;
    const KcrBytesCheckCells cells = {
        platform_cell_taken(bytes, KCR_BYTES_CHECK_PLACE, PLATFORM_TIER_TEMPORARY),
        platform_cell_taken(room, KCR_BYTES_CHECK_PLACE, PLATFORM_TIER_TEMPORARY),
        platform_cell_taken(bytes, KCR_BYTES_CHECK_PLACE, PLATFORM_TIER_TEMPORARY),
        platform_cell_taken(kcr_bytes_work_bytes(most), KCR_BYTES_CHECK_PLACE, PLATFORM_TIER_TEMPORARY)};
    unsigned long long read = 0ULL;
    int ok = (cells.source != EMBED_NULL) && (cells.codes != EMBED_NULL) && (cells.back != EMBED_NULL) &&
             (cells.work != EMBED_NULL) && platform_file_read(path, cells.source, bytes, &read) && (read == bytes);
    unsigned long long coded = 0ULL;
    unsigned long long encode_ns = 0ULL;
    unsigned long long decode_ns = 0ULL;
    int whole = 1;
    int counted = 1;
    for (unsigned long long block = 0ULL; ok && (block < blocks); block += 1ULL)
    {
        const unsigned long long from = block * COMPRESSION_BYTES_BLOCK;
        const unsigned long long block_bytes = kcr_bytes_check_block_bytes(bytes, block);
        unsigned char *const code = cells.codes + (block * kcr_bytes_bound(COMPRESSION_BYTES_BLOCK));
        const unsigned long long encode_begun = platform_clock_ns();
        const unsigned long long length =
            kcr_bytes_encode_in(cells.source + from, block_bytes, code, kcr_bytes_bound(block_bytes), cells.work);
        const unsigned long long decode_begun = platform_clock_ns();
        ok = (length != ~0ULL) && kcr_bytes_decode_in(code, length, cells.back + from, block_bytes, cells.work);
        const unsigned long long decode_ended = platform_clock_ns();
        encode_ns += decode_begun - encode_begun;
        decode_ns += decode_ended - decode_begun;
        coded += ok ? length : 0ULL;
        whole = whole && ok &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = cells.back + from, .other = cells.source + from,
                            .bytes = (embed_word)block_bytes) == 0);
        counted = counted && ok &&
                  (kcr_bytes_encode_in(cells.source + from, block_bytes, EMBED_NULL, 0ULL, cells.work) == length);
    }
    if (ok)
    {
        kcr_bytes_check_said(path, bytes, coded, encode_ns, decode_ns, whole, counted);
    }
    kcr_bytes_check_released(&cells);
    return (ok && whole && counted) ? 0 : 1;
}
