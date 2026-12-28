// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file scan_avx512.c
 * @brief The steering scan under AVX-512, sixty-four alignments per compare.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * THE SAME QUESTION THAT AVX2 ANSWERS, AT TWICE THE WIDTH. At one fixed needle offset, does
 * `corpus[at + offset]` equal `needle[offset]` for consecutive `at`? The needle byte broadcasts
 * once, and the corpus side is a window that moves at unit stride. The survivor mask enters as the
 * alignments that are still truthy. AVX-512 answers sixty-four of those in one compare.
 *
 * WHAT THIS ARM MUST NOT DO. It returns the count of the portable arm, or it has a defect. The
 * value is an integer count of alignments, and the two arms agree exactly or one is wrong. That
 * is the contract that OriorSteerEngine carries, the same one that the exact arms carry in
 * deps/base/includes/base/exact_types/integers/arm.h.
 *
 * @note No machine in this project has AVX-512, and this arm never ran. The build compiles it for
 *       the target, and utils/maint/engine/verify_arm_asm.sh reads its emitted instructions. That
 *       script confirms zmm registers and vpcmpeqb against a mask, which rules out a silent
 *       fallback to scalar code. It states nothing about behavior, thus the name reads
 *       avx512-unrun.
 * @note An AVX-512 comparison writes a mask register, one bit for each lane. The count is a
 *       population count over the AND of two masks: where the corpus agrees, and where the
 *       alignment is. That is a different instruction shape from the AVX2 movemask, and not a
 *       wider form of it.
 * @note The test asks for AVX-512F and AVX-512BW together. The byte compare and the byte test are
 *       BW instructions, and a part with F alone would fault on them.
 * @note The tail below sixty-four ends scalar, in the same code that the portable arm runs. A
 *       masked tail is cheap on this instruction set. The scalar one keeps every scan arm the same
 *       shape, because an unrun arm is for correctness and not for the cost of the tail.
 */

#include "embed_types.h"
#include "orior.h"

#include <immintrin.h>

#if defined(_MSC_VER)
#include <intrin.h>
/** @brief Set where this translation unit can query the processor about AVX-512. */
#define ORIOR_STEER_AVX512_CAN_DETECT 1
#elif defined(__GNUC__) || defined(__clang__)
#define ORIOR_STEER_AVX512_CAN_DETECT 1
#else
#define ORIOR_STEER_AVX512_CAN_DETECT 0
#endif

/** @brief Alignments one AVX-512 register answers at once. */
#define ORIOR_STEER_LANES 64u

/**
 * @brief Set bits in a 64-bit mask.
 *
 * @param[in] bits Mask returned by a byte compare.
 * @return         How many lanes agreed.
 * @note Both arms defined. MSVC defines the intrinsic __popcnt64 and GCC and Clang define it
 *       __builtin_popcountll, and neither name exists on the other compiler.
 */
static embed_word steer_popcount64(embed_u64 bits)
{
#if defined(_MSC_VER)
    return (embed_word)__popcnt64(bits);
#else
    return (embed_word)__builtin_popcountll(bits);
#endif
}

/**
 * @brief Whether this processor carries the AVX-512 subsets this arm issues.
 *
 * @return 1 where AVX-512F and AVX-512BW are both present, 0 where they are not.
 * @note Leaf 7 subleaf 0, EBX: bit 16 is AVX-512F and bit 30 is AVX-512BW. The leaf exists only
 *       where leaf 0 reports a max of at least 7. The call checks that before it reads the leaf.
 */
static int steer_avx512_present(void)
{
#if !ORIOR_STEER_AVX512_CAN_DETECT
    return 0;
#elif defined(_MSC_VER)
    int leaves[4] = {0, 0, 0, 0};

    __cpuid(leaves, 0);
    if (leaves[0] < 7)
    {
        return 0;
    }
    __cpuidex(leaves, 7, 0);

    const int foundation = (leaves[1] & (1 << 16)) != 0;
    const int byte_word = (leaves[1] & (1 << 30)) != 0;
    return (foundation && byte_word) ? 1 : 0;
#else
    return (__builtin_cpu_supports("avx512f") && __builtin_cpu_supports("avx512bw")) ? 1 : 0;
#endif
}

embed_word orior_steer_truthy_after_avx512(const embed_u8 *corpus, embed_word alignments, const embed_u8 *alive,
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

    const __m512i broadcast = _mm512_set1_epi8((char)wanted);
    embed_word located = 0u;
    embed_word at = 0u;

    for (; (at + ORIOR_STEER_LANES) <= alignments; at += ORIOR_STEER_LANES)
    {
        /* Unaligned loads. The corpus window starts at an arbitrary offset, and a forced
         * alignment would need a copy, which costs more than the load does. */
        const __m512i window = _mm512_loadu_si512((const void *)(corpus + at + offset));
        const __m512i located_bytes = _mm512_loadu_si512((const void *)(alive + at));

        const __mmask64 agrees = _mm512_cmpeq_epi8_mask(window, broadcast);

        /* An alive flag is zero or not zero. The mask of the alignments that are still truthy is
         * the lanes whose byte ANDs with itself to a value that is not zero. That is every lane
         * that is not zero. A test in this way, and not against one, keeps it correct if a caller
         * stores a flag other than one. */
        const __mmask64 alive_mask = _mm512_test_epi8_mask(located_bytes, located_bytes);

        located += steer_popcount64((embed_u64)(agrees & alive_mask));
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

const OriorSteerEngine *orior_steer_avx512_engine(void)
{
    static const OriorSteerEngine engine = {"avx512-unrun", orior_steer_truthy_after_avx512};

    if (steer_avx512_present() == 0)
    {
        return EMBED_NULL;
    }
    return &engine;
}
