// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
/*
 *
 * Every use falls under AGPL-3.0-or-later unless you have explicit permission. That permission is either a
 * negotiated commercial licensing contract or an educator's license issued to you personally.
 */
/**
 * @file orior_scan.cu
 * @brief The steering scan on a CUDA device, one alignment per thread over the whole object.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * THE SAME QUESTION THAT EVERY SCAN ARM ANSWERS, MAPPED OVER THE DEVICE. At one fixed needle
 * offset, count the truthy alignments whose corpus byte equals the needle byte. The vector arms
 * widen one compare. This one gives one alignment to each thread, and adds a one where that
 * alignment agrees and is truthy. The reduction is a single atomic increment for each thread that
 * agrees. The exact device arm does that, and it needs no tune at this size.
 *
 * WHAT THIS ARM MUST NOT DO. It returns the count of the portable arm, or it has a defect. The
 * value is an integer count of alignments, and the two arms agree exactly or one is wrong. That
 * is the contract that OriorSteerEngine carries, the same one that the exact arms carry in
 * no_rounding.
 *
 * @note NOT SHARED SOURCE WITH THE HOST ARMS. A device function carries __global__ or __device__ on
 *       every declaration. The kernel cannot be the portable loop compiled twice, and the two can
 *       drift. The GPU build grades every count that this arm returns against the portable host
 *       arm on the same data, which catches a drift.
 * @note THE WHOLE OBJECT CROSSES THE BUS ON EACH CALL. The call copies the corpus and the survivor
 *       vector to the device. This arm pays a transfer that a host arm does not. It wins only where
 *       the object is large enough to amortize that. The suite grades it and times it, and it is
 *       not in orior_steer_best_engine.
 * @note A device error falls back to a host count, and does not return a sentinel into a table of
 *       counts, as arm.cu does. A driver that compares arms would else read the sentinel as a
 *       disagreement, and blame the scan for what was an allocation failure.
 */

#include "compute/tessera/tessera_job.h"
#include "embed_types.h"
#include "orior.h"
#include "platform/platform.h"

#include "platform/platform_device.h"
/** @brief Threads for each block. 256 suits every device that this builds for, with no tune. */
#define ORIOR_STEER_GPU_BLOCK 256u

/* * @brief One thread for each alignment: add one where it is truthy and its corpus byte is the needle byte.
 *
 * @param[in]     corpus     Bytes under examination [BORROWS].
 * @param[in]     alignments How many alignments the object has.
 * @param[in]     alive      One flag for each alignment, not zero where it is truthy [BORROWS].
 * @param[in]     wanted     The needle byte under test.
 * @param[in]     offset     The needle offset that the probe sits at.
 * @param[in,out] located   Where the call sums the count [BORROWS].
 */
PLATFORM_DEVICE_KERNEL(scan_kernel, const unsigned char *corpus, embed_word alignments, const unsigned char *alive,
                       unsigned char wanted, embed_word offset, unsigned long long *located)
#if defined(__CUDACC__)
{
    const embed_word at = (embed_word)blockIdx.x * (embed_word)blockDim.x + (embed_word)threadIdx.x;
    if (at >= alignments)
    {
        return;
    }
    if (alive[at] == 0u)
    {
        return;
    }
    if (corpus[at + offset] == wanted)
    {
        atomicAdd(located, 1ULL);
    }
}
#endif

extern "C" int orior_steer_cuda_available(void)
{
    int devices = 0;
    if (!platform_device_counted(&devices))
    {
        return 0;
    }
    return (devices > 0) ? 1 : 0;
}

extern "C" int orior_steer_cuda_describe(char *text, embed_word capacity)
{
    int devices = 0;
    if ((!platform_device_counted(&devices)) || (devices <= 0))
    {
        return 0;
    }
    PlatformDeviceFacts facts;
    if (!platform_device_facts_read(&facts))
    {
        return 0;
    }
    VerbaLinea formed_line_1 = mmgr_line_over(text, capacity);
    mmgr_line_put(&formed_line_1, "compute ");
    mmgr_line_decimal_signed(&formed_line_1, facts.major);
    mmgr_line_put(&formed_line_1, ".");
    mmgr_line_decimal_signed(&formed_line_1, facts.minor);
    mmgr_line_put(&formed_line_1, ", ");
    mmgr_line_decimal_signed(&formed_line_1, facts.processors);
    mmgr_line_put(&formed_line_1, " SMs");
    (void)mmgr_line_finish(&formed_line_1);
    (void)(int)formed_line_1.at;
    return 1;
}

/**
 * @brief Counts on the host, with no touch of the scan counters, for the device fallback.
 *
 * @note orior_steer_truthy_after_cuda already counted the call. The fallback must not reach
 *       orior_steer_truthy_after_portable, which would count it a second time. The loop is the same
 *       one that the portable arm runs.
 */
static embed_word scan_host_fallback(const unsigned char *corpus, embed_word alignments, const unsigned char *alive,
                                     unsigned char wanted, embed_word offset)
{
    embed_word located = 0u;
    for (embed_word at = 0u; at < alignments; at += 1u)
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

extern "C" embed_word orior_steer_truthy_after_cuda(const embed_u8 *corpus, embed_word alignments,
                                                    const embed_u8 *alive, embed_u8 wanted, embed_word offset,
                                                    unsigned int place)
{
    /* Counted before the argument check. A caller that passes nothing still records that this arm
     * was the one requested. The claim that the counters carry is which arm RAN, and not what it
     * returned. */
    orior_steer_scan_counted(1);

    if ((corpus == EMBED_NULL) || (alive == EMBED_NULL) || (alignments == 0u))
    {
        return 0u;
    }

    const unsigned char *host_corpus = (const unsigned char *)corpus;
    const unsigned char *host_alive = (const unsigned char *)alive;
    const embed_word corpus_bytes = alignments + offset;

    // The corpus and the survivors cross in. The count is a temporary cell of the pool of the device, 0 at the take.
    // The call gives the cells back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, place);
    void *cell[3] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    int ok = tessera_job_cells_in(&cells, host_corpus, (unsigned long long)corpus_bytes, &cell[0]) &&
             tessera_job_cells_in(&cells, host_alive, (unsigned long long)alignments, &cell[1]) &&
             tessera_job_cells_room(&cells, EMBED_SIZEOF(unsigned long long), &cell[2]);
    // Explicit casts read each cell as the bytes and the count that it holds
    const unsigned char *const device_corpus = (const unsigned char *)cell[0];
    const unsigned char *const device_alive = (const unsigned char *)cell[1];
    unsigned long long *const device_located = (unsigned long long *)cell[2];
    if (ok != 0)
    {
        const unsigned int blocks =
            (unsigned int)((alignments + (embed_word)ORIOR_STEER_GPU_BLOCK - 1u) / (embed_word)ORIOR_STEER_GPU_BLOCK);
        PLATFORM_DEVICE_LAUNCH(scan_kernel, blocks, ORIOR_STEER_GPU_BLOCK, 0u, device_corpus, alignments, device_alive,
                               (unsigned char)wanted, offset, device_located);
        ok = (platform_device_waited()) && (platform_device_waited());
    }
    // the count is as wide as that of a host arm
    unsigned long long host_count = 0ULL;
    ok = ok && tessera_job_crossed_out(&host_count, device_located, EMBED_SIZEOF(unsigned long long));
    tessera_job_cells_given(&cells);
    const embed_word answer = (ok != 0) ? (embed_word)host_count : (embed_word)-1;

    if (answer == (embed_word)-1)
    {
        return scan_host_fallback(host_corpus, alignments, host_alive, (unsigned char)wanted, offset);
    }
    return answer;
}

extern "C" const OriorSteerEngine *orior_steer_cuda_engine(void)
{
    static const OriorSteerEngine engine = {"cuda", orior_steer_truthy_after_cuda};

    return orior_steer_cuda_available() ? &engine : EMBED_NULL;
}
