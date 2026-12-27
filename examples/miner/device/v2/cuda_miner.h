// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
/**
 * @file cuda_miner.h
 * @brief The interface from host to device, with a dynamic choice of scan arm and a structural sift.
 * @author dstroy0 (Douglas Quigg) <dquigg123@gmail.com>
 *
 * @note Every scan arm has the same signature and returns the same count. Thus a driver can call
 *       them through one pointer. A disagreement between two of them is a defect.
 */
#ifndef CUDA_MINER_H
#define CUDA_MINER_H

#include "embed_types.h"

/** @brief Everything one launch needs, copied to the device by value. */
struct CudaScanParameters
{
    embed_u32 midstate[8];      /**< Chaining value after header bytes 0 through 63. */
    embed_u32 merkle_root_tail; /**< Header bytes 64 through 67, as a schedule word. */
    embed_u32 ntime;            /**< Header bytes 68 through 71, as a schedule word. */
    embed_u32 nbits;            /**< Header bytes 72 through 75, as a schedule word. */
    embed_u32 share_target[8];  /**< Share threshold, most significant word first. */
    embed_u32 anchor_is_sound;  /**< Nonzero where the target leaves the top word at zero. */

    embed_u32 shared_state[8];    /**< Chaining value through rounds untouched by the nonce. */
    embed_u32 shared_schedule[2]; /**< Pre-computed schedule words W16 and W17. */
};

struct CudaMinerContext;

/**
 * @brief One scan arm: evaluate a nonce range on the device with its own sift logic.
 *
 * @param[in]  context      Device buffers [BORROWS].
 * @param[in]  parameters   Header tail, midstate and threshold [BORROWS].
 * @param[in]  nonce_base   First nonce to evaluate.
 * @param[in]  nonce_count  How many to evaluate.
 * @param[out] found_nonces Where winners land, at most found_limit [BORROWS].
 * @param[out] found_count  How many winners the scan wrote [BORROWS].
 * @return                  Nonzero on success. Zero means the launch failed.
 */
typedef int (*CudaScanArm)(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                           embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count);

#ifdef __cplusplus
extern "C"
{
#endif

    /**
     * @brief Scans a nonce range with naive brute-force evaluation.
     */
    int cuda_miner_scan_naive(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                              embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count);

    /**
     * @brief Scans with the round-61 anchor early-out, the sound advantage. Finds the same winners as
     *        the raw arm. It refuses all but one nonce in four billion before the last three rounds.
     */
    int cuda_miner_scan_inorder(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                                embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count);

    /**
     * @brief Scans with every probe unconditional: all 64 rounds, then one branch on the anchor and the
     *        threshold together. Finds the same winners as the raw arm. On sm_86 it measures 0.93 times
     *        the inorder arm, and cuda_miner_choose does not choose it.
     */
    int cuda_miner_scan_free(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                             embed_u32 nonce_count, embed_u32 *found_nonces, embed_u32 *found_count);

    /**
     * @brief Returns the scan arm to run for these parameters: the anchored arm where the anchor is
     *        sound, the raw arm otherwise. The choice affects speed, and never correctness.
     */
    CudaScanArm cuda_miner_choose(const CudaScanParameters *parameters);

#ifdef __cplusplus
}
#endif

/**
 * @brief Names the scan arm the dispatcher would choose, for reporting.
 */
const char *cuda_miner_arm_name(CudaScanArm arm);

/** @brief Allocates the device buffers one miner needs. */
CudaMinerContext *cuda_miner_create(embed_u32 found_limit);

/** @brief Releases a context. */
void cuda_miner_destroy(CudaMinerContext *context);

/** @brief How many nonces cleared the anchor in the last scan on this context. */
unsigned long long cuda_miner_anchor_survivors(const CudaMinerContext *context);

/** @brief What a device survey accumulates. No early exit, every nonce counted. */
struct CudaSurvey
{
    unsigned long long nonces_evaluated;       /**< How many nonces the survey hashed. */
    unsigned long long bit_one_count[256];     /**< How often each digest bit position came out as one. */
    unsigned long long leading_zero_count[33]; /**< How many digests carried at least k zero bits. */
};

/** @brief Surveys a nonce range on the device, and accumulates bit statistics. */
int cuda_miner_survey(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                      embed_u32 nonce_count, CudaSurvey *survey);

/** @brief Salts the nonce and counts which output bits respond (Keyhole scan). */
int cuda_miner_keyhole(CudaMinerContext *context, const CudaScanParameters *parameters, embed_u32 nonce_base,
                       embed_u32 nonce_count, embed_u32 salt, unsigned long long *difference_one_count);

/** @brief Describes the device, for a caller that wants to print it. */
int cuda_miner_device_report(char *text, embed_word text_size);

#endif