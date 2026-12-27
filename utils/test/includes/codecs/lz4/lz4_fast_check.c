// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// lz4_fast_check.c: lz4_block_fast against the blocks that liblz4 writes (lz4_fast_vectors.py), and the parse of each
// block replayed back to it.
//
//     lz4_fast_check <folder>
//
// The fast compressor must write each block of <folder>/blocks.bin byte for byte from its input and acceleration. The
// decoder must give the input back from it. The parse's record, with the input, must give the block back through the
// replay. A record with one length off, a block cut short and an offset of 0 must each fail.
#include "../../../../../includes/codecs/lz4/lz4.h"
#include "../../../../../includes/platform/platform.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

unsigned long long program_pool_bytes(int count, char **words)
{
    (void)count;
    (void)words;
    return 1ULL << 28;
}

#define CHECK_PATH 1024u
#define CHECK_INPUTS 64u
#define CHECK_INPUT_BYTES (1u << 18)
#define CHECK_BLOCKS_BYTES (1u << 26)

typedef struct
{
    unsigned int passed;
    unsigned int failed;
    unsigned char inputs[CHECK_INPUTS][CHECK_INPUT_BYTES];
    unsigned long long input_bytes[CHECK_INPUTS];
    unsigned char blocks[CHECK_BLOCKS_BYTES];
    unsigned char out[CHECK_INPUT_BYTES * 2u];
    unsigned char plain[CHECK_INPUT_BYTES];
    unsigned char record[CHECK_INPUT_BYTES * 4u];
} CheckCtx;

static CheckCtx s_check;

static void check_line(const char *what, unsigned long long index, unsigned long long acceleration, int passed)
{
    s_check.passed += passed ? 1u : 0u;
    s_check.failed += passed ? 0u : 1u;
    if (passed)
    {
        return;
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  FAIL  input ");
    mmgr_line_decimal(out, index, 1u);
    mmgr_line_put(out, " at acceleration ");
    mmgr_line_decimal(out, acceleration, 1u);
    mmgr_line_put(out, ": ");
    mmgr_line_put(out, what);
    mmgr_line_ch(out, '\n');
    platform_line_out_ended();
}

static int check_same(const unsigned char *one, const unsigned char *other, unsigned long long count)
{
    return (count == 0ULL) ||
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = one, .other = other, .bytes = (embed_word)count) == 0);
}

// One block against its input: the fast compressor, the decode, the parse and replay, and the failures they must give
static void check_block(unsigned long long index, unsigned int acceleration, const unsigned char *block,
                        unsigned long long block_bytes)
{
    const unsigned char *const data = s_check.inputs[index];
    const unsigned long long data_bytes = s_check.input_bytes[index];
    const Lz4FastRequest fast = {data, data_bytes, acceleration, s_check.out, EMBED_SIZEOF(s_check.out)};
    const long long written = lz4_block_fast(&fast);
    check_line("lz4_block_fast writes liblz4's block", index, acceleration,
               (written == (long long)block_bytes) && check_same(s_check.out, block, block_bytes));
    const EngineBytesRequest decode = {block, block_bytes, s_check.plain, EMBED_SIZEOF(s_check.plain)};
    check_line("the block decodes to its input", index, acceleration,
               (lz4_block_decode(&decode) == (long long)data_bytes) && check_same(s_check.plain, data, data_bytes));
    const Lz4ParseRequest parse = {block, block_bytes, data_bytes, s_check.record, EMBED_SIZEOF(s_check.record)};
    const long long recorded = lz4_block_parse(&parse);
    const Lz4ParseRequest sized = {block, block_bytes, data_bytes, EMBED_NULL, 0ULL};
    check_line("the parse sizes its record", index, acceleration,
               (recorded > 0LL) && (lz4_block_parse(&sized) == recorded));
    unsigned long long used = 0ULL;
    const Lz4ReplayRequest replay = {data,  data_bytes,  s_check.record,           (unsigned long long)recorded,
                                     &used, s_check.out, EMBED_SIZEOF(s_check.out)};
    const long long replayed = (recorded > 0LL) ? lz4_block_replay(&replay) : -1LL;
    check_line("the replay writes the block again", index, acceleration,
               (replayed == (long long)block_bytes) && check_same(s_check.out, block, block_bytes) &&
                   (used == (unsigned long long)recorded));
    // The record's second number is the first literal length. One more moves every byte after it
    if ((recorded > 2LL) && (s_check.record[1] < 0x7Fu) && (data_bytes > 0ULL))
    {
        s_check.record[1] = (unsigned char)(s_check.record[1] + 1u);
        const long long shifted = lz4_block_replay(&replay);
        check_line("a literal length off by one gives no block", index, acceleration,
                   (shifted < 0LL) || !check_same(s_check.out, block, block_bytes));
        s_check.record[1] = (unsigned char)(s_check.record[1] - 1u);
    }
    const Lz4ParseRequest short_block = {block, block_bytes - 1ULL, data_bytes, EMBED_NULL, 0ULL};
    check_line("a block cut short has no parse", index, acceleration,
               (block_bytes < 2ULL) || (lz4_block_parse(&short_block) < 0LL));
    const Lz4ParseRequest wrong_size = {block, block_bytes, data_bytes + 1ULL, EMBED_NULL, 0ULL};
    check_line("a block of other decoded bytes has no parse", index, acceleration, lz4_block_parse(&wrong_size) < 0LL);
}

static void check_path(char *path, const char *folder, const char *name, unsigned long long number, int numbered)
{
    VerbaLinea line = mmgr_line_over(path, CHECK_PATH);
    mmgr_line_put(&line, folder);
    mmgr_line_ch(&line, '/');
    mmgr_line_put(&line, name);
    if (numbered)
    {
        mmgr_line_decimal(&line, number, 1u);
    }
    (void)mmgr_line_finish(&line);
}

int program_main(int count, char **words)
{
    if (count != 2)
    {
        return 2;
    }
    char path[CHECK_PATH];
    unsigned int inputs = 0u;
    for (; inputs < CHECK_INPUTS; inputs += 1u)
    {
        check_path(path, words[1], "in_", inputs, 1);
        unsigned long long bytes = 0ULL;
        if (!platform_file_size(path, &bytes) ||
            !platform_file_read(path, s_check.inputs[inputs], CHECK_INPUT_BYTES, &s_check.input_bytes[inputs]))
        {
            break;
        }
    }
    check_path(path, words[1], "blocks.bin", 0ULL, 0);
    unsigned long long total = 0ULL;
    const int read = platform_file_read(path, s_check.blocks, EMBED_SIZEOF(s_check.blocks), &total);
    check_line("the vectors read", 0ULL, 0ULL, read && (inputs != 0u) && (total != 0ULL));
    unsigned long long at = 0ULL;
    unsigned long long blocks = 0ULL;
    while (read && ((total - at) >= 16ULL))
    {
        const unsigned long long index =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.blocks + at, .width = MMGR_ENDIAN_32);
        const unsigned long long acceleration =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.blocks + at + 4u, .width = MMGR_ENDIAN_32);
        const unsigned long long bytes =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.blocks + at + 8u, .width = MMGR_ENDIAN_64);
        at += 16ULL;
        if ((index >= inputs) || (bytes > (total - at)))
        {
            check_line("a vector names its input and fits the file", index, acceleration, 0);
            break;
        }
        check_block(index, (unsigned int)acceleration, s_check.blocks + at, bytes);
        at += bytes;
        blocks += 1ULL;
    }
    // a block whose first match has an offset of 0 is corrupt (lz4_Block_format.md)
    const unsigned char zero_offset[] = {0x14u, 'a', 0x00u, 0x00u, 0x50u, 'a', 'a', 'a', 'a', 'a'};
    const Lz4ParseRequest corrupt = {zero_offset, EMBED_SIZEOF(zero_offset), 10ULL, EMBED_NULL, 0ULL};
    check_line("an offset of 0 has no parse", 0ULL, 0ULL, lz4_block_parse(&corrupt) < 0LL);
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  lz4_fast_check: ");
    mmgr_line_decimal(out, blocks, 1u);
    mmgr_line_put(out, " blocks, ");
    mmgr_line_decimal(out, s_check.passed + s_check.failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_check.failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_check.failed == 0u) ? 0 : 1;
}
