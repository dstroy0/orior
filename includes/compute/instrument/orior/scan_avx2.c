// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file scan_avx2.c
 * @brief The steering scan under AVX2, thirty-two alignments per compare.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * WHY THIS SHAPE VECTORIZES AT ALL. Every hot loop in the steering engine tests the same question.
 * At one fixed needle offset, does `corpus[at + offset]` equal `needle[offset]`, for consecutive
 * `at`? The needle byte stays the same across the whole sweep, and it broadcasts once. The corpus
 * side is a window that moves at unit stride, thus one wide load against one broadcast register. It
 * answers thirty-two alignments in the instruction where the portable arm answers one.
 *
 * The survivor mask enters in the same way. An alignment already refuted adds nothing. The count is
 * a population count over the AND of two masks: where the corpus agrees, and where the alignment
 * was still truthy.
 *
 * WHAT THIS ARM MUST NOT DO. It returns the count of the portable arm, or it has a defect. There is
 * no tolerance, no reordering that changes an answer, and no fast path that is right most of the
 * time. The value is an integer count of alignments, and the two arms agree exactly or one is
 * wrong. That is the contract that deps/base/includes/base/exact_types/integers/arm.h states for the exact arms.
 * This arm keeps it for the same reason.
 *
 * @note Queries the processor at run time, and not the build. A binary compiled with AVX2
 *       available still runs on machines without it, and a call in would raise an illegal
 *       instruction.
 * @note Two detection paths, with both arms of the gate defined. MSVC has no
 *       __builtin_cpu_supports and takes __cpuidex. GCC and Clang have the builtin.
 * @note The tail below thirty-two finishes scalar, and not masked. A masked tail costs more to make
 *       right than it saves at this width. The scalar remainder is the same code that the portable
 *       arm runs.
 */

#include "embed_types.h"
#include "orior.h"

#include <immintrin.h>

#if defined(_MSC_VER)
#include <intrin.h>
/** @brief Set where this translation unit can query the processor about AVX2. */
#define ORIOR_STEER_AVX2_CAN_DETECT 1
#elif defined(__GNUC__) || defined(__clang__)
#define ORIOR_STEER_AVX2_CAN_DETECT 1
#else
#define ORIOR_STEER_AVX2_CAN_DETECT 0
#endif

/** @brief Alignments one AVX2 register answers at once. */
#define ORIOR_STEER_LANES 32u

/**
 * @brief Set bits in a 32-bit mask.
 *
 * @param[in] bits Mask returned by a movemask.
 * @return         How many lanes agreed.
 * @note Both arms defined. MSVC defines the intrinsic __popcnt and GCC and Clang define it
 *       __builtin_popcount, and neither name exists on the other compiler.
 */
static embed_word steer_popcount(unsigned int bits)
{
#if defined(_MSC_VER)
    return (embed_word)__popcnt(bits);
#else
    return (embed_word)__builtin_popcount(bits);
#endif
}

/**
 * @brief Whether this processor carries AVX2.
 *
 * @return 1 where AVX2 is present, 0 otherwise.
 */
static int steer_avx2_present(void)
{
#if !ORIOR_STEER_AVX2_CAN_DETECT
    return 0;
#elif defined(_MSC_VER)
    int leaves[4];

    __cpuid(leaves, 0);
    if (leaves[0] < 7)
    {
        return 0;
    }
    __cpuidex(leaves, 7, 0);

    /* Leaf 7 sub-leaf 0, EBX bit 5. */
    return ((leaves[1] & (1 << 5)) != 0) ? 1 : 0;
#else
    /* The builtin resolves against the processor at run time and needs no cpuid handling here. */
    return __builtin_cpu_supports("avx2") ? 1 : 0;
#endif
}

embed_word orior_steer_truthy_after_avx2(const embed_u8 *corpus, embed_word alignments, const embed_u8 *alive,
                                         embed_u8 wanted, embed_word offset, unsigned int place)
{
    // a host arm takes no cell, and leaves the owner unread
    (void)place;
    /* Counted before the argument check. A caller that passes nothing still records that this arm
     * was the one requested. The claim that the counters carry is which arm RAN, and not what it
     * returned. */
    orior_steer_scan_counted(1);

    if ((corpus == EMBED_NULL) || (alive == EMBED_NULL) || (alignments == 0u))
    {
        return 0u;
    }

    const __m256i broadcast = _mm256_set1_epi8((char)wanted);
    const __m256i zero = _mm256_setzero_si256();
    embed_word located = 0u;
    embed_word at = 0u;

    for (; (at + ORIOR_STEER_LANES) <= alignments; at += ORIOR_STEER_LANES)
    {
        /* Unaligned loads. The corpus window starts at an arbitrary offset, and a forced alignment
         * would need a copy, which costs more than the load does. */
        const __m256i window = _mm256_loadu_si256((const __m256i *)(corpus + at + offset));
        const __m256i located_bytes = _mm256_loadu_si256((const __m256i *)(alive + at));

        const __m256i agrees = _mm256_cmpeq_epi8(window, broadcast);

        /* An alive flag is zero or not zero. The mask of alignments that are still truthy is the
         * complement of "equals zero". A test against zero and a complement, and not against one,
         * keeps this correct if a caller ever stores a flag other than one. */
        const __m256i refuted = _mm256_cmpeq_epi8(located_bytes, zero);
        const __m256i alive_mask = _mm256_andnot_si256(refuted, _mm256_set1_epi8((char)0xFF));

        const unsigned int bits = (unsigned int)_mm256_movemask_epi8(_mm256_and_si256(agrees, alive_mask));
        located += steer_popcount(bits);
    }

    for (; at < alignments; at += 1u)
    {
        if (alive[at] == 0u)
        {
            continue;
        }
        if (corpus[at + offset] == wanted)
        {
            located += 1u;
        }
    }
    return located;
}

const OriorSteerEngine *orior_steer_avx2_engine(void)
{
    static const OriorSteerEngine engine = {"avx2", orior_steer_truthy_after_avx2};

    if (steer_avx2_present() == 0)
    {
        return EMBED_NULL;
    }
    return &engine;
}
