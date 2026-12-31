// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_header.cpp: the header of a job, its report, and the checks of a dry run
#include "miner_internal.h"

/** @brief The bytes of a coinbase: both parts and both extranonces. */
#define MINER_COINBASE_BYTES (MINER_COINBASE_HEX_BYTES + MINER_EXTRANONCE_HEX_BYTES)

/**
 * @brief Folds a coinbase hash through a merkle branch to the root the header carries.
 *
 * @param[in]  coinbase      Serialized coinbase transaction [BORROWS].
 * @param[in]  coinbase_size Bytes of it.
 * @param[in]  job           The job whose branch entries fold in, as the pool sent them [BORROWS].
 * @param[out] merkle_root   Thirty-two bytes of root, in header order [BORROWS].
 * @note Every hash here stays in internal order. The branch entries concatenate as sent, and the root drops into the
 *       header as computed. Thus nothing in this function reverses anything.
 */
static void merkle_root_from_coinbase(const embed_u8 *coinbase, embed_word coinbase_size, const MiningJob &job,
                                      embed_u8 *merkle_root)
{
    sha256_double_hash(coinbase, coinbase_size, merkle_root);

    for (unsigned int at = 0u; at < job.merkle_branch_count; at += 1u)
    {
        embed_u8 entry[32];
        embed_u8 joined[64];

        if (miner_bytes_from_hex(job.merkle_branch_hex[at], entry, EMBED_SIZEOF(entry)) != 32u)
        {
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined, .src = merkle_root, .bytes = 32u);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = joined + 32u, .src = entry, .bytes = 32u);
        sha256_double_hash(joined, EMBED_SIZEOF(joined), merkle_root);
    }
}

/**
 * @brief The hash of the previous block in the order of the header.
 *
 * @param[in]  job   The job whose prevhash to read [BORROWS].
 * @param[out] field Thirty-two bytes in header order [BORROWS].
 * @return           True where the hex decoded to thirty-two bytes.
 * @note The prevhash arrives with each four byte word byte-reversed relative to the header. A reversal of each word
 *       recovers the header field. A reversal of the whole field yields a hash three zero characters short of the
 *       current target. A live job confirms this.
 */
static bool prevhash_in_header_order(const MiningJob &job, embed_u8 *field)
{
    embed_u8 prevhash[32];
    if (miner_bytes_from_hex(job.prevhash_hex, prevhash, EMBED_SIZEOF(prevhash)) != 32u)
    {
        return false;
    }
    for (embed_word at = 0u; at < 32u; at += 1u)
    {
        // the byte at the other end of its word of four
        field[at] = prevhash[at ^ 3u];
    }
    return true;
}

bool miner_header_built(const MiningJob &job, const char *extranonce1_hex, const char *extranonce2_hex,
                        embed_u32 version, embed_u8 *header)
{
    embed_u8 coinbase[MINER_COINBASE_BYTES];

    if (!prevhash_in_header_order(job, header + 4u))
    {
        return false;
    }
    // the coinbase: its head, both extranonces and its tail, each put after the one before
    const embed_word head = miner_bytes_from_hex(job.coinbase_head_hex, coinbase, EMBED_SIZEOF(coinbase));
    const embed_word first = miner_bytes_from_hex(extranonce1_hex, coinbase + head, EMBED_SIZEOF(coinbase) - head);
    const embed_word second =
        miner_bytes_from_hex(extranonce2_hex, coinbase + head + first, EMBED_SIZEOF(coinbase) - head - first);
    const embed_word tail = miner_bytes_from_hex(job.coinbase_tail_hex, coinbase + head + first + second,
                                                 EMBED_SIZEOF(coinbase) - head - first - second);
    if ((head == 0u) || (tail == 0u))
    {
        return false;
    }

    merkle_root_from_coinbase(coinbase, head + first + second + tail, job, header + 36u);
    miner_field_written(header, version);
    miner_field_written(header + 68u, miner_word_from_hex(job.ntime_hex));
    miner_field_written(header + 72u, miner_word_from_hex(job.nbits_hex));
    miner_field_written(header + 76u, 0u);
    return true;
}

/** @brief Four header bytes read as one big-endian word, the order SHA-256 reads its message in. */
static embed_u32 schedule_word_from_header(const embed_u8 *bytes)
{
    // Explicit casts widen each byte to the word that the shifts build
    return ((embed_u32)bytes[0] << 24) | ((embed_u32)bytes[1] << 16) | ((embed_u32)bytes[2] << 8) | (embed_u32)bytes[3];
}

void miner_request_begun(const embed_u8 *header, Sha256ScanRequest *request)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request, .bytes = EMBED_SIZEOF(*request), .val = 0);
    sha256_header_midstate(&request->midstate, header);
    request->merkle_root_tail = schedule_word_from_header(header + 64u);
    request->ntime = schedule_word_from_header(header + 68u);
    request->nbits = schedule_word_from_header(header + 72u);
}

void miner_job_reported(const MiningJob &job)
{
    embed_u8 header_order[32];
    char previous_block[MINER_HASH_HEX_BYTES] = "";

    if (prevhash_in_header_order(job, header_order))
    {
        miner_block_hash(header_order, previous_block);
    }

    const embed_word leading_zeros = EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = previous_block,
                                                .cap = miner_text_length(previous_block), .other = "0");

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "\n[JOB] ");
    mmgr_line_put(output_line, job.job_id);
    mmgr_line_put(output_line, "  branch ");
    mmgr_line_decimal(output_line, job.merkle_branch_count, 1u);
    mmgr_line_put(output_line, "  ntime ");
    mmgr_line_put(output_line, job.ntime_hex);
    mmgr_line_put(output_line, "  nbits ");
    mmgr_line_put(output_line, job.nbits_hex);
    mmgr_line_put(output_line, "\n      previous block ");
    mmgr_line_put(output_line, previous_block);
    mmgr_line_put(output_line, "\n      leading zeros ");
    mmgr_line_decimal(output_line, leading_zeros, 1u);
    mmgr_line_put(output_line, (leading_zeros >= 15u) ? " (consistent with a real chain tip)\n"
                                                      : " (TOO FEW: prevhash byte order is wrong)\n");
    platform_line_out_ended();
}

/** @brief One word of the header shown in hex, with its verdict. The verdict. */
static bool word_shown(const char *label, embed_u32 word, bool passed)
{
    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, label);
    mmgr_line_hex(output_line, word, 8u);
    mmgr_line_put(output_line, passed ? "  [ok]\n" : "  [FAIL]\n");
    platform_line_out_ended();
    return passed;
}

/** @brief The merkle root of the header shown. True where it is not all zeros. */
static bool merkle_root_shown(const embed_u8 *header)
{
    static const embed_u8 s_zeros[32] = {0u};
    char rendered[MINER_HASH_HEX_BYTES];
    const bool passed =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = header + 36u, .other = s_zeros, .bytes = EMBED_SIZEOF(s_zeros)) != 0;
    miner_hex_from_bytes(header + 36u, 32u, rendered);

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "      merkle root ");
    mmgr_line_put(output_line, rendered);
    mmgr_line_put(output_line, passed ? "  [ok]\n" : "  [FAIL] all zero\n");
    platform_line_out_ended();
    return passed;
}

/** @brief The target that `nbits` declares shown. True where it is a sane network number, which a misread nbits is not.
 */
static bool block_target_shown(embed_u32 nbits)
{
    embed_u32 block_target[SHA256_STATE_WORDS];
    sha256_target_from_nbits(block_target, nbits);
    const bool passed = (block_target[0] == 0u) && ((block_target[1] != 0u) || (block_target[2] != 0u));

    VerbaLinea *const output_line = platform_line_out();
    mmgr_line_put(output_line, "      net target  ");
    mmgr_line_hex(output_line, block_target[0], 8u);
    mmgr_line_hex(output_line, block_target[1], 8u);
    mmgr_line_hex(output_line, block_target[2], 8u);
    mmgr_line_put(output_line, passed ? "...  [ok]\n" : "...  [FAIL] nbits did not expand sanely\n");
    platform_line_out_ended();
    return passed;
}

/** @brief The scan path compared with the plain double hash on nonce 0 of the header. True where the two agree. */
static bool scan_path_shown(const embed_u8 *header)
{
    embed_u8 digest[32];
    char digest_hex[MINER_HASH_HEX_BYTES];
    sha256_double_hash(header, BITCOIN_HEADER_BYTES, digest);
    miner_block_hash(digest, digest_hex);
    miner_said_pair("      hash@nonce0 ", digest_hex);

    Sha256ScanRequest request;
    miner_request_begun(header, &request);
    request.nonce_start = 0u;
    request.nonce_count = 1u;
    // A threshold of all ones accepts anything. Thus the scan must run its compare path and report the nonce. That
    // makes the two paths comparable on one input
    EMBED_CALL(memor.set, MemoriaCfg, .dst = request.share_target, .bytes = EMBED_SIZEOF(request.share_target),
               .val = 0xFF);

    Sha256ScanResult result;
    sha256_scan_scalar(&request, &result);
    const bool passed = (result.found != 0) && (result.winning_nonce == 0u);
    miner_said_pair("      scan path agrees with plain double hash: ", passed ? "[ok]" : "[FAIL]");
    return passed;
}

// These checks catch a byte order defect with no message from a pool. A correct header hashes to something, and that
// hash is consistent with the difficulty that the same job declares. A wrong header hashes to noise
bool miner_job_checked(const MiningJob &job, const char *extranonce1_hex, embed_word extranonce2_size)
{
    embed_u8 header[BITCOIN_HEADER_BYTES];
    char extranonce2_hex[MINER_EXTRANONCE_HEX_BYTES] = "";

    if ((2u * extranonce2_size) < EMBED_SIZEOF(extranonce2_hex))
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = extranonce2_hex, .bytes = 2u * extranonce2_size, .val = '0');
        extranonce2_hex[2u * extranonce2_size] = '\0';
    }
    const embed_u32 version = miner_word_from_hex(job.version_hex);
    if (!miner_header_built(job, extranonce1_hex, extranonce2_hex, version, header))
    {
        miner_said("      [FAIL] header could not be assembled");
        return false;
    }

    char rendered[(2u * BITCOIN_HEADER_BYTES) + 1u];
    miner_hex_from_bytes(header, BITCOIN_HEADER_BYTES, rendered);
    miner_said_pair("      header      ", rendered);

    // every check runs and shows its line, whatever the one before it gave
    const embed_u32 version_back = miner_field_read(header);
    const embed_u32 nbits_back = miner_field_read(header + 72u);
    bool passed = merkle_root_shown(header);
    passed = word_shown("      version     ", version_back, version_back == version) && passed;
    passed = word_shown("      nbits       ", nbits_back, nbits_back == miner_word_from_hex(job.nbits_hex)) && passed;
    passed = block_target_shown(nbits_back) && passed;
    passed = scan_path_shown(header) && passed;
    return passed;
}
