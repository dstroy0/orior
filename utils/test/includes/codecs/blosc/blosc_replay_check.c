// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// blosc_replay_check.c: blosc_parse and blosc_replay against the chunks that c-blosc writes (blosc_replay_vectors.py).
//
//     blosc_replay_check <folder>
//
// Each chunk of <folder>/chunks.bin must decode to its input. Its parse, with the input, must write it again byte for
// byte. The parse of an lz4 chunk must be the size the vectors give, which holds no stream's sequences. A record cut
// short, data with every byte inverted, and a chunk with a byte past its blocks must each fail.
#include "../../../../../includes/codecs/blosc/blosc.h"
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
#define CHECK_INPUTS 16u
#define CHECK_INPUT_BYTES (1u << 18)
#define CHECK_CHUNKS_BYTES (1u << 27)
#define CHECK_RECORD_BYTES (1u << 20)

typedef struct
{
    unsigned int passed;
    unsigned int failed;
    unsigned long long chunk_bytes;
    unsigned long long record_bytes;
    unsigned char inputs[CHECK_INPUTS][CHECK_INPUT_BYTES];
    unsigned long long input_bytes[CHECK_INPUTS];
    unsigned char chunks[CHECK_CHUNKS_BYTES];
    unsigned char plain[CHECK_INPUT_BYTES];
    unsigned char out[CHECK_INPUT_BYTES + 64u];
    unsigned char record[CHECK_RECORD_BYTES];
    unsigned char changed[CHECK_INPUT_BYTES + 64u];
} CheckCtx;

static CheckCtx s_check;

static void check_line(const char *what, unsigned long long chunk, int passed)
{
    s_check.passed += passed ? 1u : 0u;
    s_check.failed += passed ? 0u : 1u;
    if (passed)
    {
        return;
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  FAIL  chunk ");
    mmgr_line_decimal(out, chunk, 1u);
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

static long long check_replay(const unsigned char *data, unsigned long long data_bytes, unsigned long long record_bytes)
{
    const BloscReplayRequest replay = {data,         data_bytes,  s_check.record,
                                       record_bytes, s_check.out, EMBED_SIZEOF(s_check.out)};
    return blosc_replay(&replay);
}

// One chunk against its input: the decode, the parse and replay, and the failures they must give
static void check_chunk(unsigned long long number, unsigned long long index, unsigned int acceleration,
                        const unsigned char *chunk, unsigned long long chunk_bytes, unsigned long long expected)
{
    EngineBytesDecode decode_table[ENGINE_CODECS] = {0};
    decode_table[ENGINE_CODEC_LZ4] = lz4_block_decode;
    const unsigned char *const data = s_check.inputs[index];
    const unsigned long long data_bytes = s_check.input_bytes[index];
    const BloscDecodeRequest decode = {{chunk, chunk_bytes, s_check.plain, EMBED_SIZEOF(s_check.plain)}, decode_table};
    check_line("the chunk decodes to its input", number,
               (blosc_decode(&decode) == (long long)data_bytes) && check_same(s_check.plain, data, data_bytes));
    const BloscParseRequest parse = {chunk, chunk_bytes, acceleration, s_check.record, EMBED_SIZEOF(s_check.record)};
    const long long recorded = blosc_parse(&parse);
    const BloscParseRequest sized = {chunk, chunk_bytes, acceleration, EMBED_NULL, 0ULL};
    check_line("the parse sizes its record", number, (recorded >= 16LL) && (blosc_parse(&sized) == recorded));
    check_line("an lz4 chunk's parse holds no stream's sequences", number,
               (expected == 0ULL) || (recorded == (long long)expected));
    if (recorded < 16LL)
    {
        return;
    }
    s_check.chunk_bytes += chunk_bytes;
    s_check.record_bytes += (unsigned long long)recorded;
    const long long written = check_replay(data, data_bytes, (unsigned long long)recorded);
    check_line("the replay writes the chunk again", number,
               (written == (long long)chunk_bytes) && check_same(s_check.out, chunk, chunk_bytes));
    check_line("a record cut short gives no chunk", number,
               check_replay(data, data_bytes, (unsigned long long)recorded - 1ULL) < 0LL);
    // A replay copies each match from the bytes it wrote. It thus never reads a byte under a match. Every LZ4 block
    // opens with a literal, and a raw stream reads all its data. Data with every byte inverted must thus give another
    // chunk or none
    for (unsigned long long at = 0ULL; at < data_bytes; at += 1ULL)
    {
        s_check.plain[at] = (unsigned char)(data[at] ^ 0xFFu);
    }
    const long long other = check_replay(s_check.plain, data_bytes, (unsigned long long)recorded);
    check_line("inverted data gives another chunk", number,
               (other != (long long)chunk_bytes) || !check_same(s_check.out, chunk, chunk_bytes));
    // A byte past the last block, with the header's size grown by one, leaves a byte that no block covers. A copied
    // chunk has no blocks, and its extra byte breaks its size instead
    if ((chunk_bytes + 1ULL) <= EMBED_SIZEOF(s_check.changed))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = s_check.changed, .src = chunk, .bytes = (embed_word)chunk_bytes);
        s_check.changed[chunk_bytes] = 0u;
        const unsigned long long grown =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = chunk + 12u, .width = MMGR_ENDIAN_32) + 1ULL;
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = s_check.changed + 12u, .val = grown,
                         .width = MMGR_ENDIAN_32);
        const BloscParseRequest gap = {s_check.changed, chunk_bytes + 1ULL, acceleration, EMBED_NULL, 0ULL};
        check_line("a byte past the blocks has no parse", number, blosc_parse(&gap) < 0LL);
    }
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
    check_path(path, words[1], "chunks.bin", 0ULL, 0);
    unsigned long long total = 0ULL;
    const int read = platform_file_read(path, s_check.chunks, EMBED_SIZEOF(s_check.chunks), &total);
    check_line("the vectors read", 0ULL, read && (inputs != 0u) && (total != 0ULL));
    unsigned long long at = 0ULL;
    unsigned long long chunks = 0ULL;
    while (read && ((total - at) >= 24ULL))
    {
        const unsigned long long index =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.chunks + at, .width = MMGR_ENDIAN_32);
        const unsigned long long acceleration =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.chunks + at + 4u, .width = MMGR_ENDIAN_32);
        const unsigned long long bytes =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.chunks + at + 8u, .width = MMGR_ENDIAN_64);
        const unsigned long long expected =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = s_check.chunks + at + 16u, .width = MMGR_ENDIAN_64);
        at += 24ULL;
        if ((index >= inputs) || (bytes > (total - at)))
        {
            check_line("a vector names its input and fits the file", chunks, 0);
            break;
        }
        check_chunk(chunks, index, (unsigned int)acceleration, s_check.chunks + at, bytes, expected);
        at += bytes;
        chunks += 1ULL;
    }
    VerbaLinea *const out = platform_line_out();
    mmgr_line_put(out, "  blosc_replay_check: ");
    mmgr_line_decimal(out, chunks, 1u);
    mmgr_line_put(out, " chunks of ");
    mmgr_line_decimal(out, s_check.chunk_bytes, 1u);
    mmgr_line_put(out, " bytes in records of ");
    mmgr_line_decimal(out, s_check.record_bytes, 1u);
    mmgr_line_put(out, ", ");
    mmgr_line_decimal(out, s_check.passed + s_check.failed, 1u);
    mmgr_line_put(out, " checks, ");
    mmgr_line_decimal(out, s_check.failed, 1u);
    mmgr_line_put(out, " failed\n");
    platform_line_out_ended();
    return (s_check.failed == 0u) ? 0 : 1;
}
