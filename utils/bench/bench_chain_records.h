// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_chain_records.h
 * @brief The block records of utils/maint/chain/blocks.bin, which utils/maint/chain/fetch_blocks.py writes.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note A record is BENCH_CHAIN_RECORD_BYTES bytes: the height as four bytes, least significant first, then the 80
 *       bytes of the header as the chain holds them. Then the 32 bytes of the block hash that the explorer reports, in
 *       the order that SHA256d gives them. The records come newest first.
 * @warning A file past BENCH_CHAIN_BLOCKS_MAX records writes its reason to the error stream, and the read gives no
 *          records. A file that ends inside a record does the same.
 */

#ifndef BENCH_CHAIN_RECORDS_H
#define BENCH_CHAIN_RECORDS_H

#include "../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "verba_scribo/verba_linea.h"

#include "embed_types.h"

/** @brief The bytes of one record of the file. */
#define BENCH_CHAIN_RECORD_BYTES 116u

/** @brief The records of a file at max: the blocks that fetch_blocks.py asks for. */
#define BENCH_CHAIN_BLOCKS_MAX 1000u

/** @brief One block: its height, its header, and the hash that the explorer reports for it. */
typedef struct
{
    embed_u32 height;
    embed_u8 header[80];
    embed_u8 id[32];
} BenchChainBlock;

/**
 * @brief Returns the word of a header at `offset`, least significant byte first, as the chain holds it.
 *
 * @param[in] header The 80 bytes [BORROWS].
 * @param[in] offset The place of the word: 0 the version, 68 the time, 72 the bits, 76 the nonce.
 * @return           The word.
 */
static inline embed_u32 bench_chain_word(const embed_u8 *header, unsigned offset)
{
    return (embed_u32)header[offset] | ((embed_u32)header[offset + 1u] << 8u) |
           ((embed_u32)header[offset + 2u] << 16u) | ((embed_u32)header[offset + 3u] << 24u);
}

/**
 * @brief Reads the records of a file into `blocks`.
 *
 * @param[in]  path   The file [BORROWS].
 * @param[out] blocks Room for BENCH_CHAIN_BLOCKS_MAX blocks [BORROWS].
 * @return            The blocks read, or 0 where the read fails or the file holds no whole run of records.
 */
static inline embed_word bench_chain_read(const char *path, BenchChainBlock *blocks)
{
    // the bytes of the file, one more than the records at max, so that a longer file shows
    static embed_u8 bytes[(BENCH_CHAIN_BLOCKS_MAX * BENCH_CHAIN_RECORD_BYTES) + 1u];
    unsigned long long read = 0ULL;
    if (platform_file_read(path, bytes, EMBED_SIZEOF(bytes), &read) == 0)
    {
        return 0u;
    }
    if ((read == EMBED_SIZEOF(bytes)) || ((read % BENCH_CHAIN_RECORD_BYTES) != 0u))
    {
        char error_text[256];
        VerbaLinea error_line = mmgr_line_over(error_text, EMBED_SIZEOF(error_text));
        mmgr_line_put(&error_line, "bench_chain_records: ");
        mmgr_line_put(&error_line, path);
        mmgr_line_put(&error_line, " holds ");
        mmgr_line_decimal(&error_line, read, 1u);
        mmgr_line_put(&error_line, " bytes, not a whole run of at most ");
        mmgr_line_decimal(&error_line, BENCH_CHAIN_BLOCKS_MAX, 1u);
        mmgr_line_put(&error_line, " records of ");
        mmgr_line_decimal(&error_line, BENCH_CHAIN_RECORD_BYTES, 1u);
        mmgr_line_put(&error_line, "\n");
        platform_terminal_write(1, error_text, mmgr_line_finish(&error_line));
        return 0u;
    }
    const embed_word count = read / BENCH_CHAIN_RECORD_BYTES;
    for (embed_word at = 0u; at < count; at += 1u)
    {
        const embed_u8 *const record = &bytes[at * BENCH_CHAIN_RECORD_BYTES];
        blocks[at].height = bench_chain_word(record, 0u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = blocks[at].header, .src = record + 4u, .bytes = 80u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = blocks[at].id, .src = record + 84u, .bytes = 32u);
    }
    return count;
}

#endif
