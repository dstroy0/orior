// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// miner_worker.cpp: the workers, from the published work to a verified share
#include "miner_internal.h"

/** @brief Nonces one worker claims per trip to the shared counter. */
#define MINER_NONCE_CHUNK (1ULL << 21)

/**
 * @brief Nonces that one device launch claims. Sixty-four million is about thirty milliseconds at 2 GH/s. That keeps
 *        the launch overhead small, and the abandon flag still gets a check often enough for a prompt start on a new
 *        job.
 */
#define MINER_DEVICE_NONCE_CHUNK (1ULL << 26)

/** @brief The nonces of one header. */
#define MINER_NONCE_SPACE 0x100000000ULL

/** @brief Winners that one device launch may report. The launch drops the rest. */
#define MINER_DEVICE_FOUND_LIMIT 64u

/** @brief What one worker holds between its steps. Its address selects its lane of the turnstiles. */
struct WorkerState
{
    // the worker's own copy of the work, which it reads in a pass and keeps until the work changes
    MinerWork work;
    CudaMinerContext *device;
    embed_u64 generation;
    bool header_ready;
    embed_u32 version;
    char extranonce2_hex[MINER_EXTRANONCE_HEX_BYTES];
    embed_u8 header[BITCOIN_HEADER_BYTES];
    Sha256ScanRequest request;
    embed_u32 block_target[SHA256_STATE_WORDS];
};

/**
 * @brief The extranonce2 of a counter, as hex of the width the pool asked for, the low digits kept or zeros put first.
 */
static void extranonce2_of(embed_u64 counter, embed_word extranonce2_size, char *rendered)
{
    char counter_hex[9];
    // Explicit cast takes the low word of the counter, which the eight digits hold
    miner_hex_from_word((embed_u32)counter, counter_hex);
    const embed_word needed = extranonce2_size * 2u;
    const embed_word have = 8u;
    // a width that the field does not hold renders as the empty extranonce, which the header then refuses
    if (needed >= MINER_EXTRANONCE_HEX_BYTES)
    {
        rendered[0] = '\0';
        return;
    }
    if (have >= needed)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rendered, .src = counter_hex + (have - needed), .bytes = needed + 1u);
        return;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = rendered, .bytes = needed - have, .val = '0');
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = rendered + (needed - have), .src = counter_hex, .bytes = have + 1u);
}

/**
 * @brief Verifies a candidate independently of the scan that produced it.
 *
 * @param[in]  header        Eighty header bytes with the nonce already written [BORROWS].
 * @param[in]  share_target  Share threshold, most significant word first [BORROWS].
 * @param[out] digest        Thirty-two bytes of the hash that results [BORROWS].
 * @return                   True where the hash is at or below the share target.
 * @note This runs the plain double hash, and not the scan path. Thus a scan defect cannot smuggle a bad share past it.
 */
static bool verify_share(const embed_u8 *header, const embed_u32 *share_target, embed_u8 *digest)
{
    sha256_double_hash(header, BITCOIN_HEADER_BYTES, digest);
    return sha256_digest_within_target(digest, share_target) != 0;
}

/** @brief The published work read, and the header and the scan request built from it. header_ready says that they are.
 */
static void worker_header_built(WorkerState *worker)
{
    worker->header_ready = false;
    miner_work_read(&worker->work, worker);
    const MiningJob *const job = &worker->work.job;
    if (!job->valid)
    {
        return;
    }
    extranonce2_of(miner_counter_read(&g_miner.counters.extranonce2_counter), worker->work.extranonce2_size,
                   worker->extranonce2_hex);

    // With no mask granted, the version is that of the job. The header is then byte for byte the header of a client
    // with no roll
    worker->version = miner_version_from_index(miner_word_from_hex(job->version_hex), worker->work.version_mask,
                                               miner_counter_read(&g_miner.counters.version_index));
    if (!miner_header_built(*job, worker->work.extranonce1_hex, worker->extranonce2_hex, worker->version,
                            worker->header))
    {
        return;
    }
    miner_request_begun(worker->header, &worker->request);
    worker->request.abandon = &g_miner.counters.abandon;
    sha256_share_target_from_difficulty(worker->request.share_target, worker->work.difficulty);
    sha256_target_from_nbits(worker->block_target, miner_word_from_hex(job->nbits_hex));
    worker->header_ready = true;
}

/**
 * @brief The next header for all workers, where this version and extranonce2 have no nonce space left.
 *
 * @note The version rolls first, because that only changes the midstate of the first block. Where the version space
 *       runs out, the extranonce2 rolls, which rebuilds the coinbase and the merkle root. Every worker then rebuilds
 *       from the new generation. The worker whose swap sets the cursor back to 0 rolls, and a worker whose swap finds
 *       another value leaves the roll to it.
 */
static void nonce_space_rolled(const MinerWork *work)
{
    MinerCounters *const counters = &g_miner.counters;
    embed_u64 seen = miner_counter_read(&counters->nonce_cursor);
    if ((seen < MINER_NONCE_SPACE) || !EMBED_CALL(embed_atomic_u64_swap_if, EmbedAtomicU64SwapIfCfg,
                                                  .word = &counters->nonce_cursor, .expected = &seen, .value = 0u))
    {
        return;
    }
    // with no mask the space is one version, and the next index is past it
    const embed_u64 next = miner_counter_read(&counters->version_index) + 1u;
    if (next < miner_version_space(work->version_mask))
    {
        miner_counter_set(&counters->version_index, next);
    }
    else
    {
        (void)miner_counter_added(&counters->extranonce2_counter, 1u);
        miner_counter_set(&counters->version_index, 0u);
    }
    (void)miner_counter_added(&counters->generation, 1u);
}

/**
 * @brief The range of the request scanned on the device.
 *
 * @return True where the launch ran. A failed launch is not a scanned range, and a count of it would inflate the rate.
 */
static bool range_scanned_on_device(WorkerState *worker, Sha256ScanResult *result)
{
    const Sha256ScanRequest *const request = &worker->request;
    CudaScanParameters parameters;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &parameters, .bytes = EMBED_SIZEOF(parameters), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parameters.midstate, .src = request->midstate.word,
               .bytes = EMBED_SIZEOF(parameters.midstate));
    parameters.merkle_root_tail = request->merkle_root_tail;
    parameters.ntime = request->ntime;
    parameters.nbits = request->nbits;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = parameters.share_target, .src = request->share_target,
               .bytes = EMBED_SIZEOF(parameters.share_target));
    parameters.anchor_is_sound = (request->share_target[0] == 0u) ? 1u : 0u;

    embed_u32 found_nonces[MINER_DEVICE_FOUND_LIMIT];
    embed_u32 found_count = 0u;
    if (g_miner.settings.program.scan(worker->device, &parameters, request->nonce_start, request->nonce_count,
                                      found_nonces, &found_count) == 0)
    {
        return false;
    }

    result->nonces_evaluated = request->nonce_count;
    // The anchor count of the device, and not its winner count. A winner count here would make the device seem to find
    // no survivors
    result->anchors_survived = cuda_miner_anchor_survivors(worker->device);
    result->found = (found_count > 0u) ? 1 : 0;
    result->winning_nonce = 0u;

    // Winners come back in no order. Submit the lowest. The launch counts winners past the ones that it can report
    const embed_u32 reported = (found_count < MINER_DEVICE_FOUND_LIMIT) ? found_count : MINER_DEVICE_FOUND_LIMIT;
    for (embed_u32 at = 0u; at < reported; at += 1u)
    {
        if ((at == 0u) || (found_nonces[at] < result->winning_nonce))
        {
            result->winning_nonce = found_nonces[at];
        }
    }
    return true;
}

/** @brief The nonce that a scan reports, verified and posted. A nonce that the plain double hash refuses is a defect.
 */
static void winner_posted(WorkerState *worker, embed_u32 nonce)
{
    embed_u8 digest[32];
    miner_field_written(worker->header + 76u, nonce);
    if (!verify_share(worker->header, worker->request.share_target, digest))
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "\n[DEFECT] scan reported nonce ");
        mmgr_line_decimal(output_line, nonce, 1u);
        mmgr_line_put(output_line, " which independent verification rejects. Not submitting.\n");
        platform_line_out_ended();
        return;
    }

    FoundShare share;
    (void)miner_text_set(share.job_id, EMBED_SIZEOF(share.job_id), worker->work.job.job_id);
    (void)miner_text_set(share.extranonce2_hex, EMBED_SIZEOF(share.extranonce2_hex), worker->extranonce2_hex);
    (void)miner_text_set(share.ntime_hex, EMBED_SIZEOF(share.ntime_hex), worker->work.job.ntime_hex);
    share.nonce = nonce;
    share.version = worker->version;
    miner_block_hash(digest, share.block_hash);
    share.meets_block_target = sha256_digest_within_target(digest, worker->block_target) != 0;
    miner_share_posted(&share, worker);
}

/** @brief One range of nonces claimed and scanned, and its winner posted. */
static void range_claimed(WorkerState *worker)
{
    // A device chunk must be much larger than a CPU chunk, or the launch overhead dominates. All workers share the
    // cursor, and a device worker claims more of it per turn
    const embed_u64 chunk = (worker->device != EMBED_NULL) ? MINER_DEVICE_NONCE_CHUNK : MINER_NONCE_CHUNK;
    const embed_u64 claimed = miner_counter_added(&g_miner.counters.nonce_cursor, chunk);
    if (claimed >= MINER_NONCE_SPACE)
    {
        nonce_space_rolled(&worker->work);
        return;
    }

    // Explicit casts: the claim is below the nonce space, and the count is at most a chunk
    worker->request.nonce_start = (embed_u32)claimed;
    worker->request.nonce_count =
        (embed_u32)((claimed + chunk > MINER_NONCE_SPACE) ? (MINER_NONCE_SPACE - claimed) : chunk);

    Sha256ScanResult result;
    if (worker->device == EMBED_NULL)
    {
        sha256_scan_avx2(&worker->request, &result);
    }
    else if (!range_scanned_on_device(worker, &result))
    {
        platform_paused(50u);
        return;
    }

    (void)miner_counter_added(&g_miner.counters.hashes_done, result.nonces_evaluated);
    (void)miner_counter_added(&g_miner.counters.anchor_survivors, result.anchors_survived);
    if (result.found != 0)
    {
        winner_posted(worker, result.winning_nonce);
    }
}

void miner_worker(void *context)
{
    static WorkerState s_workers[MINER_WORKERS_MAX];
    const int worker_index = *(const int *)context;
    // Explicit cast: an index is at or above 0
    WorkerState *const worker = &s_workers[(unsigned int)worker_index % MINER_WORKERS_MAX];

    // Worker zero takes the one device context, and the rest run the eight-lane arm. One feeder at 2 GH/s already
    // saturates the device. A second context would contend for the same SMs, and cost another set of buffers
    if (g_miner.settings.use_device && (worker_index == 0))
    {
        worker->device = cuda_miner_create(MINER_DEVICE_FOUND_LIMIT);
        if (worker->device == EMBED_NULL)
        {
            miner_said("device refused a context; worker 0 falls back to the eight-lane arm");
        }
    }

    worker->generation = 0xFFFFFFFFFFFFFFFFULL;
    while (miner_counter_read(&g_miner.counters.running) != 0u)
    {
        const embed_u64 generation = miner_counter_read(&g_miner.counters.generation);
        if (generation != worker->generation)
        {
            worker->generation = generation;
            worker_header_built(worker);
        }
        if (worker->header_ready)
        {
            range_claimed(worker);
        }
        else
        {
            platform_paused(50u);
        }
    }

    if (worker->device != EMBED_NULL)
    {
        cuda_miner_destroy(worker->device);
    }
}
