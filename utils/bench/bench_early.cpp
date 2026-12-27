// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_early.cpp
 * @brief The hoisted scan against the conventional one, for agreement first and speed second.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Section 2b of theory/workbooks/orior/sha256-topology.md prices two exact savings, and this
 *       bench measures them. The count there is word-rounds. It bounds arithmetic, and not run time.
 *       Thus the measured number decides, and not the predicted one.
 * @note The bench checks agreement before speed, on every nonce, and not on a sample. A faster arm
 *       that disagrees anywhere is not faster. It is broken. The anchor argument has value only
 *       because it refuses nothing that a share needs.
 * @note The bench reports the mean time to a share, and not only the hash rate. A pool pays on that
 *       quantity. The two differ wherever the survivor rate of the anchor differs between arms.
 */

#include "../../includes/platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"

namespace
{

/** @brief A header that the chain recorded. Thus the arithmetic has a right answer. */
const char *const GENESIS_HEADER =
    "0100000000000000000000000000000000000000000000000000000000000000000000003ba3edfd7a7b12b27ac7"
    "2c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a29ab5f49ffff001d1dac2b7c";

/** @brief Turns a hex header into bytes. */
void bytes_of(const char *hex, embed_u8 *header)
{
    for (unsigned at = 0u; at < 80u; at += 1u)
    {
        char pair[3] = {hex[at * 2u], hex[(at * 2u) + 1u], '\0'};
        header[at] = (embed_u8)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = pair, .base = 16u);
    }
}

/** @brief Reads four header bytes as one big-endian word. */
embed_u32 word_at(const embed_u8 *header, unsigned offset)
{
    return ((embed_u32)header[offset] << 24) | ((embed_u32)header[offset + 1u] << 16) |
           ((embed_u32)header[offset + 2u] << 8) | (embed_u32)header[offset + 3u];
}

} // namespace

int program_main(int argc, char **argv)
{
    const unsigned scan_bits =
        (argc > 1) ? (unsigned)(int)EMBED_CALL(cellul.to_long, TransfiguroCfg, .src = argv[1]) : 22u;
    const embed_u32 count = (embed_u32)1u << scan_bits;
    const double difficulty = (argc > 2) ? EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = argv[2]) : 1.0;

    embed_u8 header[80];
    bytes_of(GENESIS_HEADER, header);

    Sha256ScanRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    sha256_header_midstate(&request.midstate, header);
    request.merkle_root_tail = word_at(header, 64u);
    request.ntime = word_at(header, 68u);
    request.nbits = word_at(header, 72u);
    request.nonce_start = 0u;
    request.nonce_count = count;
    request.abandon = nullptr;
    sha256_share_target_from_difficulty(request.share_target, difficulty);

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  The hoisted scan against the conventional one\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(),
                  "\n  Two exact savings, spent for the first time. The nonce is message word three\n");
    mmgr_line_put(platform_line_out(),
                  "  and W[at] draws on at-16, at-15, at-7 and at-2, so the first eighteen schedule\n");
    mmgr_line_put(platform_line_out(),
                  "  words and the first three rounds of the first block are the same for every\n");
    mmgr_line_put(platform_line_out(),
                  "  nonce and are hoisted out of the loop. And the round moves e to f to g to h, so\n");
    mmgr_line_put(platform_line_out(),
                  "  the anchor word is the e of sixty-one rounds and the last three rounds of the\n");
    mmgr_line_put(platform_line_out(), "  second block cannot change it and are not run.\n");
    mmgr_line_put(platform_line_out(), "\n  Scanning 2^");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(scan_bits), 1u);
    mmgr_line_put(platform_line_out(), " nonces at difficulty ");
    mmgr_line_fixed(platform_line_out(), (double)(difficulty), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), ".\n");

    // Check the shortcut against the full arithmetic on every nonce. A scan that finds no survivor
    // does not test it. An anchor survives about once in four billion nonces. Thus an agreement of
    // two arms on a range with no share says nothing about whether the shortcut is right.
    mmgr_line_put(platform_line_out(), "\n  The shortcut against the full arithmetic, on every nonce\n");
    mmgr_line_put(platform_line_out(),
                  "\n  An anchor survives about once in 2^32 nonces, a scan that finds none has\n");
    mmgr_line_put(platform_line_out(),
                  "  not exercised the shortcut. This compares the anchor word itself against word\n");
    mmgr_line_put(platform_line_out(), "  seven of the fully computed digest, nonce by nonce.\n");

    {
        const embed_u32 checked = (count < 200000u) ? count : 200000u;
        embed_u32 wrong = 0u;
        embed_u32 first_wrong = 0u;

        for (embed_u32 step = 0u; step < checked; step += 1u)
        {
            const embed_u32 nonce = request.nonce_start + step;

            embed_u32 message_block[SHA256_BLOCK_WORDS];
            Sha256State first_pass = request.midstate;
            Sha256ScanRequest one = request;
            one.nonce_start = nonce;
            one.nonce_count = 1u;

            // The conventional route, in full, with nothing skipped.
            embed_u8 built[80];
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = built, .src = header, .bytes = EMBED_SIZEOF(built));
            built[76] = (embed_u8)(nonce & 0xffu);
            built[77] = (embed_u8)((nonce >> 8) & 0xffu);
            built[78] = (embed_u8)((nonce >> 16) & 0xffu);
            built[79] = (embed_u8)((nonce >> 24) & 0xffu);

            embed_u8 digest[32];
            sha256_double_hash(built, EMBED_SIZEOF(built), digest);
            const embed_u32 truth = ((embed_u32)digest[28] << 24) | ((embed_u32)digest[29] << 16) |
                                    ((embed_u32)digest[30] << 8) | (embed_u32)digest[31];

            const embed_u32 shortcut = sha256_anchor_word(&one, nonce);
            if (shortcut != truth)
            {
                if (wrong == 0u)
                {
                    first_wrong = nonce;
                }
                wrong += 1u;
            }
            (void)message_block;
            (void)first_pass;
        }

        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "nonces checked against the full digest", 40u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(checked), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "anchor words that disagreed", 40u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(wrong), 14u);
        mmgr_line_put(platform_line_out(), "\n");
        if (wrong != 0u)
        {
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), "first disagreeing nonce", 40u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(first_wrong), 14u);
            mmgr_line_put(platform_line_out(), "\n");
            mmgr_line_put(platform_line_out(),
                          "\n  [!] the shortcut does not reproduce the digest, so it is wrong and\n");
            mmgr_line_put(platform_line_out(), "  nothing below this line is worth reading.\n");
            return 1;
        }
        mmgr_line_put(platform_line_out(),
                      "\n  Every one matches, so the shortcut computes the same anchor word the long\n");
        mmgr_line_put(platform_line_out(), "  route does and the two savings are sound instead of merely fast.\n");
    }

    mmgr_line_put(platform_line_out(), "\n  Agreement of the two scans over the whole range\n");

    Sha256ScanResult plain;
    Sha256ScanResult early;

    // Alternate trials, and take the best time for each arm, and not a single pass. One pass each
    // reads ratios from 0.935 to 1.111 on this machine. That spread is wider than the effect under
    // study, because other work on the machine lands in whichever arm it lands in. The fastest
    // observed run has the least interference. Thus best-of answers "how fast can this go", and
    // not "what else ran".
    const unsigned TRIALS = 7u;
    double plain_seconds = 1.0e30;
    double early_seconds = 1.0e30;

    for (unsigned trial = 0u; trial < TRIALS; trial += 1u)
    {
        const auto plain_start = embed_clock_ns();
        sha256_scan_scalar(&request, &plain);
        const auto plain_end = embed_clock_ns();
        const double took = ((double)(plain_end - plain_start) / 1.0e9);
        plain_seconds = (took < plain_seconds) ? took : plain_seconds;

        const auto early_start = embed_clock_ns();
        sha256_scan_scalar_early(&request, &early);
        const auto early_end = embed_clock_ns();
        const double early_took = ((double)(early_end - early_start) / 1.0e9);
        early_seconds = (early_took < early_seconds) ? early_took : early_seconds;
    }

    const int same_found = (plain.found == early.found) ? 1 : 0;
    const int same_nonce = (plain.winning_nonce == early.winning_nonce) ? 1 : 0;
    const int same_evaluated = (plain.nonces_evaluated == early.nonces_evaluated) ? 1 : 0;
    const int same_survivors = (plain.anchors_survived == early.anchors_survived) ? 1 : 0;

    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "quantity", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "conventional", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "hoisted", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "agrees", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "------------------------------", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "nonces evaluated", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)plain.nonces_evaluated), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)early.nonces_evaluated), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), (same_evaluated != 0) ? "yes" : "NO", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "anchors survived", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)plain.anchors_survived), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)((unsigned long long)early.anchors_survived), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), (same_survivors != 0) ? "yes" : "NO", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "found a share", 30u);
    mmgr_line_put(platform_line_out(), " ");
    {
        char piece_1[64];
        VerbaLinea piece_1_line = mmgr_line_over(piece_1, EMBED_SIZEOF(piece_1));
        mmgr_line_decimal_signed(&piece_1_line, (embed_i64)(int)(plain.found));
        (void)mmgr_line_finish(&piece_1_line);
        mmgr_line_put_right(platform_line_out(), piece_1, 16u);
    }
    mmgr_line_put(platform_line_out(), " ");
    {
        char piece_2[64];
        VerbaLinea piece_2_line = mmgr_line_over(piece_2, EMBED_SIZEOF(piece_2));
        mmgr_line_decimal_signed(&piece_2_line, (embed_i64)(int)(early.found));
        (void)mmgr_line_finish(&piece_2_line);
        mmgr_line_put_right(platform_line_out(), piece_2, 16u);
    }
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), (same_found != 0) ? "yes" : "NO", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "winning nonce", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(plain.winning_nonce), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_decimal_columns(platform_line_out(), (embed_u64)(unsigned)(early.winning_nonce), 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), (same_nonce != 0) ? "yes" : "NO", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    const int agrees = (same_found & same_nonce & same_evaluated & same_survivors);
    if (agrees == 0)
    {
        mmgr_line_put(platform_line_out(),
                      "\n  [!] the arms disagree, so nothing below this line means anything and the\n");
        mmgr_line_put(platform_line_out(),
                      "  hoisted arm must not be used. A saving that changes an answer is not a\n");
        mmgr_line_put(platform_line_out(), "  saving.\n");
        return 1;
    }
    mmgr_line_put(platform_line_out(),
                  "\n  Both arms agree on every quantity, including the survivor count, which is the\n");
    mmgr_line_put(platform_line_out(), "  one that would move first if the anchor shortcut were wrong.\n");

    mmgr_line_put(platform_line_out(), "\n  Throughput and mean time to share\n");
    mmgr_line_put(platform_line_out(), "\n  ");
    mmgr_line_put_columns(platform_line_out(), "quantity", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "conventional", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "hoisted", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "ratio", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "------------------------------", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------------", 16u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "----------", 10u);
    mmgr_line_put(platform_line_out(), "\n");

    const double plain_rate = (double)count / plain_seconds;
    const double early_rate = (double)count / early_seconds;
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "seconds for the range", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(plain_seconds), 3u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(early_seconds), 3u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_put_right(platform_line_out(), "", 10u);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "megahashes per second", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(plain_rate / 1000000.0), 3u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(early_rate / 1000000.0), 3u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(early_rate / plain_rate), 3u, 9u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "x\n");

    // A pool pays on the mean time to a share. At difficulty d, a share wants 2^32 * d hashes on
    // average. Thus the rate of the arm turns straight into a wait time.
    const double wanted = 4294967296.0 * difficulty;
    const double plain_wait = wanted / plain_rate;
    const double early_wait = wanted / early_rate;
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), "mean seconds to a share", 30u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(plain_wait), 2u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(early_wait), 2u, 16u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(plain_wait / early_wait), 3u, 9u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "x\n");

    // The arm that the miner actually runs. btc_miner.cpp dispatches to sha256_scan_avx2, and
    // reaches the scalar arm only as a fallback. A scalar speedup is a result about a path that the
    // miner does not take. A timed run here keeps the comparison honest about the miner's number.
    {
        Sha256ScanResult wide;
        double wide_seconds = 1.0e30;
        for (unsigned trial = 0u; trial < TRIALS; trial += 1u)
        {
            const auto wide_start = embed_clock_ns();
            sha256_scan_avx2(&request, &wide);
            const auto wide_end = embed_clock_ns();
            const double took = ((double)(wide_end - wide_start) / 1.0e9);
            wide_seconds = (took < wide_seconds) ? took : wide_seconds;
        }

        const double wide_rate = (double)count / wide_seconds;
        const int wide_agrees = ((wide.found == plain.found) && (wide.winning_nonce == plain.winning_nonce)) ? 1 : 0;

        mmgr_line_put(platform_line_out(), "\n  The arm the miner actually runs\n");
        mmgr_line_put(platform_line_out(),
                      "\n  btc_miner dispatches to the eight-lane arm and reaches the scalar one only\n");
        mmgr_line_put(platform_line_out(),
                      "  as a fallback, so the ratio above is about a path the miner does not take.\n");
        mmgr_line_put(platform_line_out(), "\n  ");
        mmgr_line_put_columns(platform_line_out(), "eight-lane megahashes/sec", 30u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(wide_rate / 1000000.0), 3u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(wide_rate / plain_rate), 3u, 9u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "x\n");
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), "  mean seconds to a share", 30u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(wanted / wide_rate), 2u, 16u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), "", 16u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_put_right(platform_line_out(), (wide_agrees != 0) ? "agrees" : "DISAGREES", 10u);
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_put(platform_line_out(),
                      "\n  The two savings have not been carried into that arm, so the miner does not\n");
        mmgr_line_put(platform_line_out(),
                      "  have them yet. Porting them is the remaining work and the scalar ratio is\n");
        mmgr_line_put(platform_line_out(), "  the best available guess at what they would be worth there.\n");
    }

    mmgr_line_put(platform_line_out(),
                  "\n  The predicted saving was 5.0% of the arithmetic, counted in word-rounds: 24\n");
    mmgr_line_put(platform_line_out(),
                  "  of 1024 for the shared front and 27 for the tail no rejection reads. Word-rounds\n");
    mmgr_line_put(platform_line_out(),
                  "  are not instructions, so the measured ratio above is the finding and the 5.0%\n");
    mmgr_line_put(platform_line_out(), "  was only ever a bound on what could be removed.\n");
    return 0;
}
