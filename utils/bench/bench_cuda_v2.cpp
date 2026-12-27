// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_cuda_v2.cpp
 * @brief Checks the v2 device arms against the same published blocks as the CPU arm, then times
 *        them. The v2 twin of bench_cuda.cpp, with the arms named as v2 exposes them.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note v2 exposes three sound arms. The raw arm hashes every nonce in full, the pure search. The
 *       anchor arm reaches the identical condition to win through the round-61 early-out. The free arm
 *       runs every probe unconditionally, and branches one time on the combined result.
 * @note The bench checks every arm against the recorded nonces and the CPU arm before it reports a
 *       rate. A device arm that is fast and wrong is worth less than no device arm.
 */

#include "../../includes/platform/platform.h"
#include "bench_hex.h"
#include "bench_tally.h"
#include "cuda_miner.h"
#include "memoria_operor/memoria_operor.h"
#include "sha256_core.h"
#include "verba_scribo/verba_linea.h"

#include "embed_turnstile.h"
#include "embed_types.h"

namespace
{

int g_tests_run = 0;
int g_tests_failed = 0;

/** @brief Block 125552, whose header and nonce the chain recorded. */
const char *const BENCH_HEADER_HEX =
    "0100000081cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000e320b6c2fffc8d750423"
    "db8b1eb942ae710e951ed797f7affc8892b0f1fc122bc7f5d74df2b9441a42a14695";

/** @brief The nonce of block 125552. */
const embed_u32 BENCH_EXPECTED_NONCE = 0x9546a142u;

/** @brief The genesis block header. */
const char *const GENESIS_HEADER_HEX =
    "0100000000000000000000000000000000000000000000000000000000000000000000003ba3edfd7a7b12b27ac7"
    "2c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a29ab5f49ffff001d1dac2b7c";

/** @brief The nonce of the genesis block. */
const embed_u32 GENESIS_EXPECTED_NONCE = 0x7c2bac1du;

/**
 * @brief One way to search a range. The bench checks it against the record, and then times it.
 *
 * @note Each of the first three arms adds one gain to the arm before it. Thus a difference in rate
 *       between neighbors is that gain alone. From raw to shared front, the gain is the rounds and
 *       schedule words that no nonce reaches, which move to the host. From shared front to shared
 *       front with anchor, the gain is the round-61 early-out.
 * @note The naive arm hashes each nonce in full. The inorder arm carries the shared front, and the
 *       anchor too where anchor_is_sound stays on. The free arm carries the shared front and runs every
 *       probe. Its neighbor is the anchored arm, and their ratio is the cost of no early-out.
 */
struct BenchArm
{
    const char *name; /**< What to print in a row. */
    int (*scan)(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                embed_u32 nonce_count, embed_u32 *found_nonces,
                embed_u32 *found_count); /**< The entry that searches. */
    int anchor;                          /**< Zero forces the anchor off. Nonzero leaves it as the target allows. */
};

/** @brief The arms, in the order in which each adds one gain to the last, then the free arm. */
const BenchArm BENCH_ARMS[] = {
    {"raw", cuda_miner_scan_naive, 0},
    {"shared front", cuda_miner_scan_inorder, 0},
    {"shared front + anchor", cuda_miner_scan_inorder, 1},
    {"free, all probes", cuda_miner_scan_free, 1},
};

/** @brief How many arms BENCH_ARMS holds. */
const embed_word BENCH_ARM_COUNT = EMBED_SIZEOF(BENCH_ARMS) / EMBED_SIZEOF(BENCH_ARMS[0]);

/**
 * @brief Timed rounds per arm, interleaved across arms.
 *
 * @note Interleaved. Thus a drift in the temperature or clock of the card over the run lands on every
 *       arm alike, and not on the last arm. The bench prints every round and compares the medians.
 *       Thus one disturbed round shows as an outlier, and does not move the comparison.
 */
const int BENCH_ROUNDS = 5;

/**
 * @brief Reads a header field as the number it encodes, little-endian on the wire.
 *
 * @param[in] header Header bytes [BORROWS].
 * @param[in] offset Byte offset of the field.
 * @return           The number the four bytes encode.
 */
embed_u32 header_field_value(const embed_u8 *header, embed_word offset)
{
    return (embed_u32)header[offset] | ((embed_u32)header[offset + 1u] << 8) | ((embed_u32)header[offset + 2u] << 16) |
           ((embed_u32)header[offset + 3u] << 24);
}

/**
 * @brief Reads four header bytes as the big-endian word SHA-256 schedules.
 *
 * @param[in] bytes Four bytes [BORROWS].
 * @return          The schedule word.
 */
embed_u32 schedule_word_from_header(const embed_u8 *bytes)
{
    return ((embed_u32)bytes[0] << 24) | ((embed_u32)bytes[1] << 16) | ((embed_u32)bytes[2] << 8) | (embed_u32)bytes[3];
}

/**
 * @brief Records one test outcome and prints it.
 *
 * @param[in] name   The name of the test.
 * @param[in] passed Nonzero where the test passed.
 * @param[in] detail The observed result, printed on failure.
 */
void report(const char *name, bool passed, const char *detail = "")
{
    g_tests_run += 1;
    if (passed)
    {
        mmgr_line_put(platform_line_out(), "  [PASS] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
    }
    else
    {
        g_tests_failed += 1;
        mmgr_line_put(platform_line_out(), "  [FAIL] ");
        mmgr_line_put(platform_line_out(), name);
        mmgr_line_put(platform_line_out(), "\n");
        if (detail[0] != '\0')
        {
            mmgr_line_put(platform_line_out(), "         ");
            mmgr_line_put(platform_line_out(), detail);
            mmgr_line_put(platform_line_out(), "\n");
        }
    }
}

/** @brief The bytes of the name of a test at max, its end with it. */
const embed_word REPORT_NAME_BYTES = 192u;

/**
 * @brief Builds device parameters from a published header.
 *
 * @param[out] parameters Where they land [BORROWS].
 * @param[in]  header     Eighty header bytes [BORROWS].
 */
void parameters_from_header(CudaScanParameters *parameters, const embed_u8 *header)
{
    Sha256State midstate;

    EMBED_CALL(memor.set, MemoriaCfg, .dst = parameters, .bytes = EMBED_SIZEOF(*parameters), .val = 0);
    sha256_header_midstate(&midstate, header);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parameters->midstate, .src = midstate.word,
               .bytes = EMBED_SIZEOF(parameters->midstate));

    parameters->merkle_root_tail = schedule_word_from_header(header + 64u);
    parameters->ntime = schedule_word_from_header(header + 68u);
    parameters->nbits = schedule_word_from_header(header + 72u);
    sha256_target_from_nbits(parameters->share_target, header_field_value(header, 72u));
    parameters->anchor_is_sound = (parameters->share_target[0] == 0u) ? 1u : 0u;
}

/**
 * @brief Requires the device to recover a nonce the chain recorded.
 *
 * @param[in] context     Device buffers [BORROWS].
 * @param[in] arm         The arm to hold to the record [BORROWS].
 * @param[in] header_hex  The published header.
 * @param[in] expected    The nonce on the record.
 * @param[in] description What to call it.
 */
void test_device_finds_nonce(CudaMinerContext *context, const BenchArm &arm, const char *header_hex, embed_u32 expected,
                             const char *description)
{
    const BenchHexBytes header = bench_hex_bytes(header_hex);
    CudaScanParameters parameters;
    parameters_from_header(&parameters, header.at);
    if (arm.anchor == 0)
    {
        parameters.anchor_is_sound = 0u;
    }

    const embed_u32 window = 1u << 20;
    const embed_u32 base = expected - (window / 2u);

    embed_u32 found_nonces[16];
    embed_u32 found_count = 0u;

    if (arm.scan(context, &parameters, base, window, found_nonces, &found_count) == 0)
    {
        char name[REPORT_NAME_BYTES];
        {
            VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&text_line, arm.name);
            mmgr_line_put(&text_line, ": device scan of ");
            mmgr_line_put(&text_line, description);
            (void)mmgr_line_finish(&text_line);
        }
        report(name, false, "launch failed");
        return;
    }

    bool matched = false;
    for (embed_u32 at = 0u; at < found_count; at += 1u)
    {
        if (found_nonces[at] == expected)
        {
            matched = true;
        }
    }
    char name[REPORT_NAME_BYTES];
    char detail[REPORT_NAME_BYTES];
    {
        VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&text_line, arm.name);
        mmgr_line_put(&text_line, ": finds nonce of ");
        mmgr_line_put(&text_line, description);
        (void)mmgr_line_finish(&text_line);
    }
    if (found_count != 0u)
    {
        {
            VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
            mmgr_line_put(&text_line, "found ");
            mmgr_line_decimal(&text_line, (embed_u64)(unsigned)((unsigned)found_count), 1u);
            mmgr_line_put(&text_line, " winner(s), none matching");
            (void)mmgr_line_finish(&text_line);
        }
    }
    else
    {
        {
            VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
            mmgr_line_put(&text_line, "FALSE NEGATIVE: no nonce found in a window containing one");
            (void)mmgr_line_finish(&text_line);
        }
    }
    report(name, matched, detail);
}

/**
 * @brief Requires the device and the CPU to agree nonce for nonce over a range with many winners.
 *
 * @param[in] context Device buffers [BORROWS].
 * @param[in] arm     The arm to hold to the CPU arm [BORROWS].
 */
void test_device_agrees_with_cpu(CudaMinerContext *context, const BenchArm &arm)
{
    const BenchHexBytes header = bench_hex_bytes(BENCH_HEADER_HEX);
    CudaScanParameters parameters;
    parameters_from_header(&parameters, header.at);

    // A target loose enough that both arms find many winners, agreement is a real claim. Sixteen
    // leading zero bits puts the top word above zero, which also exercises the unsound-anchor path
    // on both sides.
    EMBED_CALL(memor.set, MemoriaCfg, .dst = parameters.share_target, .bytes = EMBED_SIZEOF(parameters.share_target),
               .val = 0xFF);
    parameters.share_target[0] = 0x0000FFFFu;
    parameters.anchor_is_sound = 0u;

    const embed_u32 window = 1u << 20;
    embed_u32 found_nonces[4096];
    embed_u32 found_count = 0u;

    if (arm.scan(context, &parameters, 0u, window, found_nonces, &found_count) == 0)
    {
        char name[REPORT_NAME_BYTES];
        {
            VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
            mmgr_line_put(&text_line, arm.name);
            mmgr_line_put(&text_line, ": device and CPU agree at an easy target");
            (void)mmgr_line_finish(&text_line);
        }
        report(name, false, "launch failed");
        return;
    }

    Sha256ScanRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    Sha256State midstate;
    sha256_header_midstate(&midstate, header.at);
    request.midstate = midstate;
    request.merkle_root_tail = parameters.merkle_root_tail;
    request.ntime = parameters.ntime;
    request.nbits = parameters.nbits;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.share_target, .src = parameters.share_target,
               .bytes = EMBED_SIZEOF(request.share_target));

    // Walk the CPU arm across the same window. Collect every winner, and not only the first.
    // the winners of the CPU arm, as many at max as the device arm reports
    embed_u32 cpu_winners[4096];
    embed_word cpu_count = 0u;
    embed_u32 cursor = 0u;
    while ((cursor < window) && (cpu_count < 4096u))
    {
        request.nonce_start = cursor;
        request.nonce_count = window - cursor;

        Sha256ScanResult result;
        sha256_scan_avx2(&request, &result);
        if (result.found == 0)
        {
            break;
        }
        cpu_winners[cpu_count] = result.winning_nonce;
        cpu_count += 1u;
        cursor = result.winning_nonce + 1u;
    }

    embed_u32 device_winners[4096];
    embed_u32 sort_room[4096];
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = device_winners, .src = found_nonces,
               .bytes = found_count * EMBED_SIZEOF(embed_u32));
    bench_tally_sorted(device_winners, sort_room, found_count);
    bench_tally_sorted(cpu_winners, sort_room, cpu_count);
    const bool same_winners =
        (found_count == cpu_count) && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_winners, .other = cpu_winners,
                                                  .bytes = cpu_count * EMBED_SIZEOF(embed_u32)) == 0);
    char name[REPORT_NAME_BYTES];
    char detail[REPORT_NAME_BYTES];

    {
        VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&text_line, arm.name);
        mmgr_line_put(&text_line, ": device and CPU find the same winner count");
        (void)mmgr_line_finish(&text_line);
    }
    {
        VerbaLinea text_line = mmgr_line_over(detail, EMBED_SIZEOF(detail));
        mmgr_line_put(&text_line, "device ");
        mmgr_line_decimal(&text_line, (embed_u64)(unsigned)((unsigned)found_count), 1u);
        mmgr_line_put(&text_line, ", cpu ");
        mmgr_line_decimal(&text_line, (embed_u64)(cpu_count), 1u);
        (void)mmgr_line_finish(&text_line);
    }
    report(name, found_count == cpu_count, detail);
    {
        VerbaLinea text_line = mmgr_line_over(name, EMBED_SIZEOF(name));
        mmgr_line_put(&text_line, arm.name);
        mmgr_line_put(&text_line, ": device and CPU find the same winners");
        (void)mmgr_line_finish(&text_line);
    }
    report(name, same_winners, "the two arms disagree on which nonces win");
    mmgr_line_put(platform_line_out(), "         (");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(cpu_count), 1u);
    mmgr_line_put(platform_line_out(), " winners over ");
    mmgr_line_decimal(platform_line_out(), (embed_u64)(unsigned)(window), 1u);
    mmgr_line_put(platform_line_out(), " nonces at a 2^-16 target)\n");
}

/**
 * @brief Times one arm over one round of launches large enough to hide launch overhead.
 *
 * @param[in]  context Device buffers [BORROWS].
 * @param[in]  arm     The arm to time [BORROWS].
 * @param[out] hashes  Nonces the round covered [BORROWS].
 * @return             Seconds the round took, or a negative value where a launch failed.
 * @note Every arm covers the same nonces of the same header in every round. Thus the work is
 *       identical, and only the arm differs.
 */
double time_arm_round(CudaMinerContext *context, const BenchArm &arm, double *hashes)
{
    const BenchHexBytes header = bench_hex_bytes(BENCH_HEADER_HEX);
    CudaScanParameters parameters;
    parameters_from_header(&parameters, header.at);
    if (arm.anchor == 0)
    {
        parameters.anchor_is_sound = 0u;
    }

    const embed_u32 batch = 1u << 24;
    const int batches = 64;
    embed_u32 found_nonces[16];
    embed_u32 found_count = 0u;

    const auto started = embed_clock_ns();
    for (int index = 0; index < batches; index += 1)
    {
        if (arm.scan(context, &parameters, (embed_u32)index * batch, batch, found_nonces, &found_count) == 0)
        {
            return -1.0;
        }
    }
    const auto finished = embed_clock_ns();

    *hashes = (double)batch * (double)batches;
    return ((double)(finished - started) / 1.0e9);
}

/**
 * @brief Returns the order of two rates, lowest first, for memor.sort.
 *
 * @param[in] left  One rate [BORROWS].
 * @param[in] right The other rate [BORROWS].
 * @return          -1, 0 or 1 as the first is below, equal to or above the second.
 */
int rate_order(const void *left, const void *right)
{
    const double one = *(const double *)left;
    const double other = *(const double *)right;
    return (one < other) ? -1 : ((other < one) ? 1 : 0);
}

/**
 * @brief Times every arm, interleaved, and prints every round with its parts and each median.
 *
 * @param[in]  context Device buffers [BORROWS].
 * @param[out] medians One median rate per arm, hashes per second [BORROWS].
 * @return             Nonzero where every launch succeeded.
 */
int measure_arm_rates(CudaMinerContext *context, double *medians)
{
    // the rate of each round of each arm
    double rates[BENCH_ARM_COUNT][BENCH_ROUNDS];
    double warm_hashes = 0.0;

    // One untimed round per arm. Thus the first timed round measures the kernel, and not the setup.
    for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
    {
        if (time_arm_round(context, BENCH_ARMS[which], &warm_hashes) < 0.0)
        {
            return 0;
        }
    }

    for (int round = 0; round < BENCH_ROUNDS; round += 1)
    {
        for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
        {
            double hashes = 0.0;
            const double seconds = time_arm_round(context, BENCH_ARMS[which], &hashes);
            if (seconds <= 0.0)
            {
                return 0;
            }
            rates[which][round] = hashes / seconds;
            mmgr_line_put(platform_line_out(), "  round ");
            mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(round + 1));
            mmgr_line_put(platform_line_out(), "  ");
            mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[which].name, 22u);
            mmgr_line_put(platform_line_out(), " ");
            mmgr_line_fixed(platform_line_out(), (double)(hashes), 0u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " hashes in ");
            mmgr_line_fixed(platform_line_out(), (double)(seconds), 4u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " s = ");
            mmgr_line_fixed(platform_line_out(), (double)(hashes / seconds / 1.0e6), 2u, 0u, EMBED_FALSE);
            mmgr_line_put(platform_line_out(), " MH/s\n");
        }
    }

    for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
    {
        double sorted[BENCH_ROUNDS];
        double sorted_room[BENCH_ROUNDS];
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = sorted, .src = rates[which], .bytes = EMBED_SIZEOF(sorted));
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = sorted, .bytes = EMBED_SIZEOF(double), .scratch = sorted_room,
                         .count = BENCH_ROUNDS, .order = rate_order);
        medians[which] = sorted[BENCH_ROUNDS / 2];
    }
    return 1;
}

} // namespace

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    char device_text[256];
    const int multiprocessors = cuda_miner_device_report(device_text, EMBED_SIZEOF(device_text));

    mmgr_line_put(platform_line_out(), "================================================================\n");
    mmgr_line_put(platform_line_out(), "  CUDA v2 arm validation and benchmark\n");
    mmgr_line_put(platform_line_out(), "  device: ");
    mmgr_line_put(platform_line_out(), device_text);
    mmgr_line_put(platform_line_out(), "\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    if (multiprocessors == 0)
    {
        mmgr_line_put(platform_line_out(), "\nNo CUDA device. Nothing to test.\n");
        return 1;
    }

    CudaMinerContext *const context = cuda_miner_create(4096u);
    if (context == nullptr)
    {
        mmgr_line_put(platform_line_out(), "\nCould not allocate device buffers.\n");
        return 1;
    }

    mmgr_line_put(platform_line_out(), "\n[1] Recovering nonces the chain recorded, every arm\n");
    for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
    {
        test_device_finds_nonce(context, BENCH_ARMS[which], GENESIS_HEADER_HEX, GENESIS_EXPECTED_NONCE,
                                "genesis block, height 0");
        test_device_finds_nonce(context, BENCH_ARMS[which], BENCH_HEADER_HEX, BENCH_EXPECTED_NONCE, "block 125552");
    }

    mmgr_line_put(platform_line_out(), "\n[2] Agreement with the CPU arm, every arm\n");
    for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
    {
        test_device_agrees_with_cpu(context, BENCH_ARMS[which]);
    }

    if (g_tests_failed != 0)
    {
        mmgr_line_put(platform_line_out(), "\n");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_tests_failed));
        mmgr_line_put(platform_line_out(), " of ");
        mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_tests_run));
        mmgr_line_put(platform_line_out(), " checks failed. Not reporting a rate for an arm that is wrong.\n");
        cuda_miner_destroy(context);
        return 1;
    }

    mmgr_line_put(platform_line_out(), "\n[3] Measured rates, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(BENCH_ROUNDS));
    mmgr_line_put(platform_line_out(), " interleaved rounds, block 125552's header\n");
    double medians[BENCH_ARM_COUNT];
    if (measure_arm_rates(context, medians) == 0)
    {
        mmgr_line_put(platform_line_out(), "  a timed launch failed, so no rate is reported\n");
        cuda_miner_destroy(context);
        return 1;
    }

    mmgr_line_put(platform_line_out(), "\n[4] Medians, and what each saving buys\n");
    for (embed_word which = 0u; which < BENCH_ARM_COUNT; which += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[which].name, 22u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(medians[which] / 1.0e6), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " MH/s\n");
    }
    for (embed_word which = 1u; which < BENCH_ARM_COUNT; which += 1u)
    {
        mmgr_line_put(platform_line_out(), "  ");
        mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[which].name, 22u);
        mmgr_line_put(platform_line_out(), " over ");
        mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[which - 1u].name, 22u);
        mmgr_line_put(platform_line_out(), " ");
        mmgr_line_fixed(platform_line_out(), (double)(medians[which] / 1.0e6), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " / ");
        mmgr_line_fixed(platform_line_out(), (double)(medians[which - 1u] / 1.0e6), 2u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), " MH/s = ");
        mmgr_line_fixed(platform_line_out(), (double)(medians[which] / medians[which - 1u]), 4u, 0u, EMBED_FALSE);
        mmgr_line_put(platform_line_out(), "\n");
    }
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[BENCH_ARM_COUNT - 1u].name, 22u);
    mmgr_line_put(platform_line_out(), " over ");
    mmgr_line_put_columns(platform_line_out(), BENCH_ARMS[0].name, 22u);
    mmgr_line_put(platform_line_out(), " ");
    mmgr_line_fixed(platform_line_out(), (double)(medians[BENCH_ARM_COUNT - 1u] / 1.0e6), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " / ");
    mmgr_line_fixed(platform_line_out(), (double)(medians[0] / 1.0e6), 2u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), " MH/s = ");
    mmgr_line_fixed(platform_line_out(), (double)(medians[BENCH_ARM_COUNT - 1u] / medians[0]), 4u, 0u, EMBED_FALSE);
    mmgr_line_put(platform_line_out(), "\n");

    mmgr_line_put(platform_line_out(), "\n================================================================\n");
    mmgr_line_put(platform_line_out(), "  ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_tests_run));
    mmgr_line_put(platform_line_out(), " run, ");
    mmgr_line_decimal_signed(platform_line_out(), (embed_i64)(int)(g_tests_failed));
    mmgr_line_put(platform_line_out(), " failed\n");
    mmgr_line_put(platform_line_out(), "================================================================\n");

    cuda_miner_destroy(context);
    return 0;
}
