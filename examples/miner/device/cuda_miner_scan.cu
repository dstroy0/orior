// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file cuda_miner_scan.cu
 * @brief The scan arms of the device, one nonce per thread, and the choice between them.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note The anchor is worth more here than on the CPU, for a reason that is about the machine and
 *       not about the mathematics. A warp is thirty-two threads on one instruction pointer, a
 *       branch only costs what its taken lanes cost. The anchor clears every lane in a warp with
 *       probability near one, which turns the exact compare from a per-nonce cost into a per-warp
 *       one. The anchor rule still only promises soundness. The gain comes from the hardware.
 */
#include "cuda_miner_device.h"

/**
 * @brief The golden-spiral step through the nonce space: 2^32 divided by the golden ratio, floored.
 * @note Odd. Thus k -> salt + k * GOLDEN_STEP is a bijection on the 32-bit words. A salted sweep
 *       of all 2^32 positions visits every nonce exactly once, in golden-spiral order from the salt.
 */
#define GOLDEN_STEP 0x9E3779B9u

/**
 * @brief Scans a nonce range, one nonce per thread.
 *
 * @tparam        Salted       False: position k is nonce k. True: position k is the nonce
 *                             salt + k * GOLDEN_STEP. False compiles to the unsalted kernel exactly.
 * @param[in]     parameters   Header tail, midstate and threshold [BORROWS].
 * @param[in]     nonce_base   First position this launch covers.
 * @param[in]     nonce_count  How many positions this launch covers.
 * @param[in]     salt         Where the golden spiral starts. Unread where Salted is false.
 * @param[in,out] found_count  Count of winners written so far [BORROWS].
 * @param[out]    found_nonces Where winners land, as nonces and not as positions [BORROWS].
 * @param[in]     found_limit  How many winners the buffer holds.
 */
#if defined(__CUDACC__)
template <bool Salted>
static __device__ void scan_nonces(CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                                   embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                                   embed_u32 found_limit, unsigned long long *anchor_survivors)
{
    const embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x;

    if (index >= nonce_count)
    {
        return;
    }
    // Unsigned arithmetic wraps mod 2^32: the space that the spiral walks.
    const embed_u32 nonce = Salted ? (salt + ((nonce_base + index) * GOLDEN_STEP)) : (nonce_base + index);

    embed_u32 schedule[64];
    embed_u32 state[8];

    schedule[0] = parameters.merkle_root_tail;
    schedule[1] = parameters.ntime;
    schedule[2] = parameters.nbits;
    // The header stores the nonce little-endian, and SHA-256 reads its message big-endian. Thus the
    // scheduled word is the nonce byte-reversed. __byte_perm does that in one instruction.
    schedule[3] = __byte_perm(nonce, 0u, 0x0123u);
    schedule[4] = 0x80000000u;
#pragma unroll
    for (int slot = 5; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;

    // The first block, resumed past the rounds and schedule words that no nonce reaches. The host
    // computes those once, and no thread repeats them.
    schedule[16] = parameters.shared_schedule[0];
    schedule[17] = parameters.shared_schedule[1];

#pragma unroll
    for (int slot = SHARED_SCHEDULE; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 first_a = parameters.shared_state[0];
    embed_u32 first_b = parameters.shared_state[1];
    embed_u32 first_c = parameters.shared_state[2];
    embed_u32 first_d = parameters.shared_state[3];
    embed_u32 first_e = parameters.shared_state[4];
    embed_u32 first_f = parameters.shared_state[5];
    embed_u32 first_g = parameters.shared_state[6];
    embed_u32 first_h = parameters.shared_state[7];

#pragma unroll
    for (int round = SHARED_ROUNDS; round < 64; round += 1)
    {
        DEVICE_ROUND(first_a, first_b, first_c, first_d, first_e, first_f, first_g, first_h, round, schedule[round]);
    }

    // Davies-Meyer adds the value that the block started from: the midstate, and not the state
    // after the shared rounds. An addition of the advanced state would give a wrong digest, equally
    // wrong for almost every nonce. The anchor could not see that error.
    state[0] = parameters.midstate[0] + first_a;
    state[1] = parameters.midstate[1] + first_b;
    state[2] = parameters.midstate[2] + first_c;
    state[3] = parameters.midstate[3] + first_d;
    state[4] = parameters.midstate[4] + first_e;
    state[5] = parameters.midstate[5] + first_f;
    state[6] = parameters.midstate[6] + first_g;
    state[7] = parameters.midstate[7] + first_h;

    // The first hash's chaining value becomes the second hash's message, in place.
#pragma unroll
    for (int slot = 0; slot < 8; slot += 1)
    {
        schedule[slot] = state[slot];
        state[slot] = d_initial_state[slot];
    }
    schedule[8] = 0x80000000u;
#pragma unroll
    for (int slot = 9; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000100u;

    // The second block, stopped where the code can already read the anchor. The round moves e to f
    // to g to h. Thus the final word seven is the e of ANCHOR_ROUNDS rounds, and the last three
    // rounds cannot change it. They run only for a nonce that survives, one in four billion.
    //
    // Round r reads schedule[r]. Thus rounds 0 through ANCHOR_ROUNDS-1 need the schedule expanded to
    // ANCHOR_ROUNDS-1, and no further.
#pragma unroll
    for (int slot = 16; slot < ANCHOR_ROUNDS; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 pass_a = state[0];
    embed_u32 pass_b = state[1];
    embed_u32 pass_c = state[2];
    embed_u32 pass_d = state[3];
    embed_u32 pass_e = state[4];
    embed_u32 pass_f = state[5];
    embed_u32 pass_g = state[6];
    embed_u32 pass_h = state[7];

#pragma unroll
    for (int round = 0; round < ANCHOR_ROUNDS; round += 1)
    {
        DEVICE_ROUND(pass_a, pass_b, pass_c, pass_d, pass_e, pass_f, pass_g, pass_h, round, schedule[round]);
    }

    // The anchor. This refusal is exact and final. A warp whose thirty-two lanes all refuse skips
    // the compare entirely, and does not serialize through it.
    if (parameters.anchor_is_sound != 0u)
    {
        if ((state[7] + pass_e) != 0u)
        {
            return;
        }

        // This count lets the device report the same diagnostic as the CPU arm. A survivor is a one
        // in four billion event. Thus this atomic fires about once per four billion nonces, and costs
        // nothing measurable. Without it, the client must report the winner count under the name of
        // the anchor. That is a different quantity, and the device would seem to find no survivors.
        if (anchor_survivors != nullptr)
        {
            atomicAdd(anchor_survivors, 1ULL);
        }
    }

    // Only a survivor gets here. Thus the code finishes now the three rounds that the anchor could
    // not read, and not for every nonce. From here on, the code needs the whole digest.
#pragma unroll
    for (int slot = ANCHOR_ROUNDS; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }
#pragma unroll
    for (int round = ANCHOR_ROUNDS; round < 64; round += 1)
    {
        DEVICE_ROUND(pass_a, pass_b, pass_c, pass_d, pass_e, pass_f, pass_g, pass_h, round, schedule[round]);
    }

    state[0] += pass_a;
    state[1] += pass_b;
    state[2] += pass_c;
    state[3] += pass_d;
    state[4] += pass_e;
    state[5] += pass_f;
    state[6] += pass_g;
    state[7] += pass_h;

    // A survivor proves nothing. Thus order the whole digest against the threshold.
#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        const embed_u32 digest_word = __byte_perm(state[7 - rank], 0u, 0x0123u);

        if (digest_word != parameters.share_target[rank])
        {
            if (digest_word > parameters.share_target[rank])
            {
                return;
            }
            break;
        }
    }

    const embed_u32 slot = atomicAdd(found_count, 1u);
    if (slot < found_limit)
    {
        found_nonces[slot] = nonce;
    }
}
#endif

// the scan with the salt and the scan with none
PLATFORM_DEVICE_KERNEL(scan_nonces_salted_kernel, CudaScanParameters parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                       embed_u32 found_limit, unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    scan_nonces<true>(parameters, nonce_base, nonce_count, salt, found_count, found_nonces, found_limit,
                      anchor_survivors);
}
#endif

PLATFORM_DEVICE_KERNEL(scan_nonces_plain_kernel, CudaScanParameters parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, embed_u32 *found_count, embed_u32 *found_nonces,
                       embed_u32 found_limit, unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    scan_nonces<false>(parameters, nonce_base, nonce_count, salt, found_count, found_nonces, found_limit,
                       anchor_survivors);
}
#endif

/**
 * @brief Scans a nonce range, one nonce per thread, with every probe unconditional: the free arm.
 *
 * @param[in]     parameters       Header tail, midstate and threshold [BORROWS].
 * @param[in]     nonce_base       First nonce this launch covers.
 * @param[in]     nonce_count      How many nonces this launch covers.
 * @param[in,out] found_count      Count of winners written so far [BORROWS].
 * @param[out]    found_nonces     Where winners land [BORROWS].
 * @param[in]     found_limit      How many winners the buffer holds.
 * @param[in,out] anchor_survivors Count of nonces that pass the anchor [BORROWS].
 *
 * @note The free arm of the anchor sift, on the device. scan_nonces exits at round 61 where the anchor
 *       refuses. This kernel runs all 64 rounds of the second block for every nonce. It then evaluates the
 *       anchor word and the eight digest word compares without a branch, and branches one time on the
 *       combined result. A second branch counts the survivors of the anchor, one nonce in four billion.
 * @note It must return exactly the winners of scan_nonces and of the raw arm.
 */
PLATFORM_DEVICE_KERNEL(scan_nonces_free, CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                       embed_u32 *found_count, embed_u32 *found_nonces, embed_u32 found_limit,
                       unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    const embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x;

    if (index >= nonce_count)
    {
        return;
    }
    const embed_u32 nonce = nonce_base + index;

    embed_u32 schedule[64];
    embed_u32 state[8];

    schedule[0] = parameters.merkle_root_tail;
    schedule[1] = parameters.ntime;
    schedule[2] = parameters.nbits;
    schedule[3] = __byte_perm(nonce, 0u, 0x0123u);
    schedule[4] = 0x80000000u;
#pragma unroll
    for (int slot = 5; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000280u;
    schedule[16] = parameters.shared_schedule[0];
    schedule[17] = parameters.shared_schedule[1];

#pragma unroll
    for (int slot = SHARED_SCHEDULE; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 first_a = parameters.shared_state[0];
    embed_u32 first_b = parameters.shared_state[1];
    embed_u32 first_c = parameters.shared_state[2];
    embed_u32 first_d = parameters.shared_state[3];
    embed_u32 first_e = parameters.shared_state[4];
    embed_u32 first_f = parameters.shared_state[5];
    embed_u32 first_g = parameters.shared_state[6];
    embed_u32 first_h = parameters.shared_state[7];

#pragma unroll
    for (int round = SHARED_ROUNDS; round < 64; round += 1)
    {
        DEVICE_ROUND(first_a, first_b, first_c, first_d, first_e, first_f, first_g, first_h, round, schedule[round]);
    }

    state[0] = parameters.midstate[0] + first_a;
    state[1] = parameters.midstate[1] + first_b;
    state[2] = parameters.midstate[2] + first_c;
    state[3] = parameters.midstate[3] + first_d;
    state[4] = parameters.midstate[4] + first_e;
    state[5] = parameters.midstate[5] + first_f;
    state[6] = parameters.midstate[6] + first_g;
    state[7] = parameters.midstate[7] + first_h;

#pragma unroll
    for (int slot = 0; slot < 8; slot += 1)
    {
        schedule[slot] = state[slot];
        state[slot] = d_initial_state[slot];
    }
    schedule[8] = 0x80000000u;
#pragma unroll
    for (int slot = 9; slot < 15; slot += 1)
    {
        schedule[slot] = 0u;
    }
    schedule[15] = 0x00000100u;

    // All 64 schedule words and all 64 rounds, for every nonce. No round waits on the anchor.
#pragma unroll
    for (int slot = 16; slot < 64; slot += 1)
    {
        schedule[slot] = spread_high(schedule[slot - 2]) + schedule[slot - 7] + spread_low(schedule[slot - 15]) +
                         schedule[slot - 16];
    }

    embed_u32 pass_a = state[0];
    embed_u32 pass_b = state[1];
    embed_u32 pass_c = state[2];
    embed_u32 pass_d = state[3];
    embed_u32 pass_e = state[4];
    embed_u32 pass_f = state[5];
    embed_u32 pass_g = state[6];
    embed_u32 pass_h = state[7];

#pragma unroll
    for (int round = 0; round < 64; round += 1)
    {
        DEVICE_ROUND(pass_a, pass_b, pass_c, pass_d, pass_e, pass_f, pass_g, pass_h, round, schedule[round]);
    }

    state[0] += pass_a;
    state[1] += pass_b;
    state[2] += pass_c;
    state[3] += pass_d;
    state[4] += pass_e;
    state[5] += pass_f;
    state[6] += pass_g;
    state[7] += pass_h;

    // State word seven is the most significant digest word, byte-reversed. The anchor passes where it is
    // zero. Where the anchor is not sound, it passes every nonce.
    const embed_u32 anchor_hit = (embed_u32)(state[7] == 0u);
    const embed_u32 anchor_pass = anchor_hit | (embed_u32)(parameters.anchor_is_sound == 0u);

    // The order of the digest against the threshold, most significant word first, with no branch. The
    // first word that differs decides. Where no word differs, the digest equals the threshold and wins.
    embed_u32 decided = 0u;
    embed_u32 within = 1u;
#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        const embed_u32 digest_word = __byte_perm(state[7 - rank], 0u, 0x0123u);
        const embed_u32 below = (embed_u32)(digest_word < parameters.share_target[rank]);
        const embed_u32 above = (embed_u32)(digest_word > parameters.share_target[rank]);
        const embed_u32 open = decided ^ 1u;
        within = within & ((open & above) ^ 1u);
        decided = decided | (open & (below | above));
    }

    if ((anchor_hit & parameters.anchor_is_sound) != 0u)
    {
        if (anchor_survivors != nullptr)
        {
            atomicAdd(anchor_survivors, 1ULL);
        }
    }

    if ((anchor_pass & within) != 0u)
    {
        const embed_u32 slot = atomicAdd(found_count, 1u);
        if (slot < found_limit)
        {
            found_nonces[slot] = nonce;
        }
    }
}
#endif

/**
 * @brief Scans a nonce range with none of the savings, one nonce per thread. The raw search.
 *
 * @param[in]     parameters       Header tail, midstate and threshold [BORROWS].
 * @param[in]     nonce_base       First nonce this launch covers.
 * @param[in]     nonce_count      How many nonces this launch covers.
 * @param[in,out] found_count      Count of winners written so far [BORROWS].
 * @param[out]    found_nonces     Where winners land [BORROWS].
 * @param[in]     found_limit      How many winners the buffer holds.
 * @param[in]     anchor_survivors Unread. Its presence makes the kernel name the only difference
 *                                 between this launch and scan_nonces.
 *
 * @note THE REFERENCE FOR THE MEASUREMENT OF THE SAVINGS. Both compressions run whole from the
 *       midstate through digest_for_nonce, the same code that the survey reads. The kernel orders
 *       the whole digest against the threshold. No round moves to the host, and no anchor refuses
 *       anything early. scan_nonces must return exactly the winners that this returns. The bench
 *       checks both against the same published blocks before it times either.
 */
PLATFORM_DEVICE_KERNEL(scan_nonces_raw, CudaScanParameters parameters, embed_u32 nonce_base, embed_u32 nonce_count,
                       embed_u32 *found_count, embed_u32 *found_nonces, embed_u32 found_limit,
                       unsigned long long *anchor_survivors)
#if defined(__CUDACC__)
{
    (void)anchor_survivors;
    const embed_u32 index = (blockIdx.x * blockDim.x) + threadIdx.x;

    if (index >= nonce_count)
    {
        return;
    }
    const embed_u32 nonce = nonce_base + index;

    embed_u32 ordered[8];
    digest_for_nonce(parameters, nonce, ordered);

#pragma unroll
    for (int rank = 0; rank < 8; rank += 1)
    {
        if (ordered[rank] != parameters.share_target[rank])
        {
            if (ordered[rank] > parameters.share_target[rank])
            {
                return;
            }
            break;
        }
    }

    const embed_u32 slot = atomicAdd(found_count, 1u);
    if (slot < found_limit)
    {
        found_nonces[slot] = nonce;
    }
}
#endif

// -------------------------------------------------------------------------------------------
// The launches
// -------------------------------------------------------------------------------------------

/** @brief The blocks of a launch over `count` nonces. No sum here can wrap, for a count near 2^32 too. */
static embed_u32 scan_blocks(embed_u32 count)
{
    return (count / SCAN_THREADS) + (((count % SCAN_THREADS) != 0u) ? 1u : 0u);
}

/** @brief The counters of the last scan cleared on the device. Zero where the call has no context or no parameters. */
static int scan_cleared(const CudaMinerContext *context, const CudaScanParameters *parameters)
{
    return ((context != EMBED_NULL) && (parameters != EMBED_NULL) &&
            platform_device_filled(context->found_count, 0u, EMBED_SIZEOF(embed_u32)) &&
            platform_device_filled(context->anchor_survivors, 0u, EMBED_SIZEOF(unsigned long long)))
               ? 1
               : 0;
}

/**
 * @brief The winners and the survivors of a launch, copied to the host.
 *
 * @param[in]  context      Device buffers [BORROWS].
 * @param[out] found_nonces Where winners land [BORROWS].
 * @param[out] found_count  How many winners the scan wrote [BORROWS].
 * @return                  Nonzero on success.
 * @note Every arm collects through this one call. Thus the kernel is the only difference that a timed comparison
 *       of two arms can see.
 */
static int scan_collected(CudaMinerContext *context, embed_u32 *found_nonces, embed_u32 *found_count)
{
    embed_u32 counted = 0u;
    context->last_anchor_survivors = 0u;
    if ((!platform_device_crossed_out(&counted, context->found_count, EMBED_SIZEOF(embed_u32))) ||
        (!platform_device_crossed_out(&context->last_anchor_survivors, context->anchor_survivors,
                                      EMBED_SIZEOF(unsigned long long))) ||
        (!platform_device_waited()))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "[cuda] kernel failed\n");
        platform_line_out_ended();
        return 0;
    }
    const embed_u32 copied = (counted < context->found_limit) ? counted : context->found_limit;
    if ((copied > 0u) &&
        (!platform_device_crossed_out(found_nonces, context->found_nonces, copied * EMBED_SIZEOF(embed_u32))))
    {
        return 0;
    }
    *found_count = copied;
    return 1;
}

int cuda_miner_scan(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                    embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
{
    if (!scan_cleared(context, parameters))
    {
        return 0;
    }
    CudaScanParameters launched = *parameters;
    miner_shared_front(&launched);
    PLATFORM_DEVICE_LAUNCH(scan_nonces_plain_kernel, scan_blocks(nonce_count), SCAN_THREADS, 0u, launched, nonce_base,
                           nonce_count, 0u, context->found_count, context->found_nonces, context->found_limit,
                           context->anchor_survivors);
    return scan_collected(context, found_nonces, found_count);
}

int cuda_miner_scan_salted(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 salt,
                           embed_u32 position_base, embed_u32 position_count, embed_u32 *found_nonces,
                           embed_u32 *found_count)
{
    if (!scan_cleared(context, parameters))
    {
        return 0;
    }
    CudaScanParameters launched = *parameters;
    miner_shared_front(&launched);
    PLATFORM_DEVICE_LAUNCH(scan_nonces_salted_kernel, scan_blocks(position_count), SCAN_THREADS, 0u, launched,
                           position_base, position_count, salt, context->found_count, context->found_nonces,
                           context->found_limit, context->anchor_survivors);
    return scan_collected(context, found_nonces, found_count);
}

int cuda_miner_scan_free(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                         embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
{
    if (!scan_cleared(context, parameters))
    {
        return 0;
    }
    CudaScanParameters launched = *parameters;
    miner_shared_front(&launched);
    PLATFORM_DEVICE_LAUNCH(scan_nonces_free, scan_blocks(nonce_count), SCAN_THREADS, 0u, launched, nonce_base,
                           nonce_count, context->found_count, context->found_nonces, context->found_limit,
                           context->anchor_survivors);
    return scan_collected(context, found_nonces, found_count);
}

// The raw kernel reads no shared front, and thus this launch computes none
int cuda_miner_scan_raw(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                        embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count)
{
    if (!scan_cleared(context, parameters))
    {
        return 0;
    }
    PLATFORM_DEVICE_LAUNCH(scan_nonces_raw, scan_blocks(nonce_count), SCAN_THREADS, 0u, *parameters, nonce_base,
                           nonce_count, context->found_count, context->found_nonces, context->found_limit,
                           context->anchor_survivors);
    return scan_collected(context, found_nonces, found_count);
}

// The anchor is sound only where the threshold leaves the top word of the digest at zero, as every real share target
// does. There the anchored arm returns early at round 61. Where it is not sound, the raw arm is the only right choice.
//
// The free arm finds the same winners. bench_cuda_v2 measures it at 0.93 times the anchored arm on sm_86, and thus the
// call does not choose it
CudaScanArm cuda_miner_choose(const CudaScanParameters *parameters)
{
    const bool sound = (parameters != EMBED_NULL) && (parameters->anchor_is_sound != 0u);
    return sound ? cuda_miner_scan : cuda_miner_scan_raw;
}

const char *cuda_miner_arm_name(CudaScanArm arm)
{
    if (arm == cuda_miner_scan_raw)
    {
        return "raw";
    }
    if (arm == cuda_miner_scan)
    {
        return "anchor_inorder";
    }
    return (arm == cuda_miner_scan_free) ? "anchor_free" : "unknown";
}
