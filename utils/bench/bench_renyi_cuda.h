// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file bench_renyi_cuda.h
 * @brief The counting half of the Renyi enumeration, moved to the device.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Only the count moves. Every statistic, every prediction, every control and every report stays
 *       in bench_renyi.cpp, and bench_renyi.cpp computes each exactly once. Failure mode fifteen in
 *       theory/workbooks/orior/failure-modes.md is a formula written twice. A device that filled in
 *       its own histograms, and then computed its own deficits, would be that mode by construction.
 * @note Thus the contract here is narrow. Hand it a job and a domain, and get back the same three
 *       histograms that the host threads would produce, bit for bit. Agreement with the host at a
 *       small domain is the acceptance test. It is exact, and not statistical, because both arms
 *       enumerate the same nonces and count the same events.
 * @note The host machine runs a desktop. An enumeration of 2^32 nonces on it takes tens of minutes of
 *       twelve threads and a four gigabyte working set. On the device it takes seconds, and the host
 *       stays idle. This file exists for that, more than for the speed itself.
 */

#ifndef BENCH_RENYI_CUDA_H
#define BENCH_RENYI_CUDA_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "embed_types.h"

    /** @brief The midstate and header tail for the hash of a nonce, as the device needs them. */
    typedef struct
    {
        embed_u32 midstate[8];      /**< Chaining value after header bytes 0 through 63. */
        embed_u32 merkle_root_tail; /**< Header bytes 64 through 67, big-endian. */
        embed_u32 ntime;            /**< Header bytes 68 through 71, big-endian. */
        embed_u32 nbits;            /**< Header bytes 72 through 75, big-endian. */
    } RenyiCudaJob;

    /**
     * @brief Reports whether a usable device is present.
     *
     * @param[out] text      Receives a one-line description, or null [BORROWS].
     * @param[in]  text_size Bytes available at text.
     * @return               Nonzero where the device is usable.
     */
    int renyi_cuda_available(char *text, embed_word text_size);

    /**
     * @brief Enumerates a nonce range on the device and fills the same histograms the host would.
     *
     * @param[in]     job          Midstate and header tail [BORROWS].
     * @param[in]     source       0 for SHA256d, 1 for a fixed digest, 2 for the nonce repeated,
     *                             3 for a splitmix64 chain. Same numbering as the host enum.
     * @param[in]     domain       How many nonces, enumerated from zero.
     * @param[in]     phase        Bit offset every window starts at.
     * @param[in,out] byte_window  32 by 256 counters, added to [BORROWS].
     * @param[in,out] word_window  16 by 65536 counters, added to [BORROWS].
     * @param[in,out] leading_zero 257 counters, added to [BORROWS].
     * @param[in,out] wide_window  2^32 bytes of preimage counts, or null to skip [BORROWS].
     * @return                     Nonzero on success.
     * @note The call adds to the counters, and does not overwrite them, as the host does. A caller
     *       may accumulate several calls into one set.
     * @warning wide_window costs four gigabytes on the device and four on the host. Where the
     *          device cannot allocate it, the call fails, and does not silently skip it. A family
     *          that the call silently skips reads as an absent one.
     */
    int renyi_cuda_count(const RenyiCudaJob *job, int source, embed_u64 domain, unsigned phase, embed_u64 *byte_window,
                         embed_u64 *word_window, embed_u64 *leading_zero, unsigned char *wide_window);

#ifdef __cplusplus
}
#endif

#endif
