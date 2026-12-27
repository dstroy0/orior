// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../../../includes/compute/tessera/tessera_job.h"
#include "../../../../../includes/platform/platform.h"
#include "marginal.h"
#include "memoria_operor/memoria_operor.h"

#include "../../../../../includes/platform/platform_device.h"
#define MARGINAL_BLOCK 128u

static_assert(MARGINAL_TARGETS_MAX <= 64u, "marginal: the targets taken must fit one 64 bit mask");

static_assert(EMBED_SIZEOF(unsigned int) == 4u, "marginal: unsigned int must be 32 bits, a limb");

static_assert(MARGINAL_ARRANGEMENTS_MAX <= (1ULL << 32u),
              "marginal: a sum of arrangements must grow by one limb at max");

typedef struct
{
    const MarginalQuestion *questions;
    unsigned int question_count;
    const MarginalSource *sources;
    const MarginalOption *options;
    unsigned int *question_sums;
    unsigned int *option_sums;
} MarginalLaunch;

#if defined(__CUDACC__)
__device__ static void marginal_scale(const unsigned int *from, unsigned int limbs, unsigned int weight,
                                      unsigned int *to)
{
    unsigned long long carry = 0ULL;
    for (unsigned int limb = 0u; limb < limbs; limb += 1u)
    {
        const unsigned long long total = ((unsigned long long)from[limb] * (unsigned long long)weight) + carry;
        to[limb] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
    to[limbs] = (unsigned int)carry;
}

__device__ static void marginal_gather(unsigned int *sum, const unsigned int *product, unsigned int limbs)
{
    unsigned long long carry = 0ULL;
    for (unsigned int limb = 0u; limb < MARGINAL_LIMBS; limb += 1u)
    {
        const unsigned long long total =
            (unsigned long long)sum[limb] + (unsigned long long)((limb < limbs) ? product[limb] : 0u) + carry;
        sum[limb] = (unsigned int)(total & 0xFFFFFFFFULL);
        carry = total >> 32u;
    }
}
#endif

PLATFORM_DEVICE_KERNEL(marginal_kernel, MarginalLaunch launch)
#if defined(__CUDACC__)
{
    const unsigned int question = (blockIdx.x * blockDim.x) + threadIdx.x;
    if (question >= launch.question_count)
    {
        return;
    }
    const MarginalQuestion one = launch.questions[question];
    const MarginalSource *const sources = &launch.sources[one.source_first];
    unsigned int *const sums = &launch.question_sums[(unsigned long long)question * MARGINAL_SUMS * MARGINAL_LIMBS];
    for (unsigned int word = 0u; word < (MARGINAL_SUMS * MARGINAL_LIMBS); word += 1u)
    {
        sums[word] = 0u;
    }
    for (unsigned int option = 0u; option < sources[0].options; option += 1u)
    {
        unsigned int *const sum =
            &launch.option_sums[(unsigned long long)(sources[0].option_first + option) * MARGINAL_LIMBS];
        for (unsigned int limb = 0u; limb < MARGINAL_LIMBS; limb += 1u)
        {
            sum[limb] = 0u;
        }
    }
    unsigned int product[MARGINAL_SOURCES_MAX + 1u][MARGINAL_LIMBS];
    unsigned long long taken[MARGINAL_SOURCES_MAX + 1u];
    unsigned int choice[MARGINAL_SOURCES_MAX + 1u];
    for (unsigned int limb = 0u; limb < MARGINAL_LIMBS; limb += 1u)
    {
        product[0][limb] = 0u;
    }
    product[0][0] = 1u;
    taken[0] = 0ULL;
    choice[0] = 0u;
    unsigned int depth = 0u;
    for (;;)
    {
        if (depth == one.sources)
        {
            marginal_gather(&sums[MARGINAL_TOTAL * MARGINAL_LIMBS], product[depth], depth + 1u);
            unsigned int *const outcome =
                (choice[0] == 0u) ? &sums[MARGINAL_ABSENT * MARGINAL_LIMBS]
                                  : &launch.option_sums[(unsigned long long)(sources[0].option_first + choice[0] - 1u) *
                                                        MARGINAL_LIMBS];
            marginal_gather(outcome, product[depth], depth + 1u);
            depth -= 1u;
            choice[depth] += 1u;
            continue;
        }
        const MarginalSource source = sources[depth];
        if (choice[depth] > source.options)
        {
            if (depth == 0u)
            {
                break;
            }
            depth -= 1u;
            choice[depth] += 1u;
            continue;
        }
        unsigned int weight = source.absent;
        unsigned long long mark = 0ULL;
        if (choice[depth] != 0u)
        {
            const MarginalOption option = launch.options[source.option_first + choice[depth] - 1u];
            weight = option.weight;
            mark = 1ULL << option.target;
        }
        if ((taken[depth] & mark) != 0ULL)
        {
            choice[depth] += 1u;
            continue;
        }
        marginal_scale(product[depth], depth + 1u, weight, product[depth + 1u]);
        taken[depth + 1u] = taken[depth] | mark;
        depth += 1u;
        choice[depth] = 0u;
    }
}
#endif

extern "C" long marginal_run(const MarginalRequest *request)
{
    if ((request == EMBED_NULL) || (request->questions == EMBED_NULL) || (request->sources == EMBED_NULL) ||
        (request->options == EMBED_NULL) || (request->question_sums == EMBED_NULL) ||
        (request->option_sums == EMBED_NULL))
    {
        return MARGINAL_ERROR;
    }
    for (unsigned int question = 0u; question < request->question_count; question += 1u)
    {
        if (marginal_arrangements(request, &request->questions[question]) == MARGINAL_ERROR)
        {
            return MARGINAL_ERROR;
        }
    }
    const embed_word question_words = (embed_word)request->question_count * MARGINAL_SUMS * MARGINAL_LIMBS;
    const embed_word option_words = (embed_word)request->option_count * MARGINAL_LIMBS;
    // The questions, the sources and the options cross in. The sums are temporary cells of the pool of the device,
    // every byte 0 at the take. The call gives them back last first before it returns
    TesseraJobCells cells;
    tessera_job_cells_begun(&cells, (unsigned int)platform_place_g_engine_owner);
    void *cell[5] = {EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL, EMBED_NULL};
    int ok =
        tessera_job_cells_in(&cells, request->questions,
                             (unsigned long long)request->question_count * EMBED_SIZEOF(MarginalQuestion), &cell[0]) &&
        tessera_job_cells_in(&cells, request->sources,
                             (unsigned long long)request->source_count * EMBED_SIZEOF(MarginalSource), &cell[1]) &&
        tessera_job_cells_in(&cells, request->options,
                             (unsigned long long)request->option_count * EMBED_SIZEOF(MarginalOption), &cell[2]) &&
        tessera_job_cells_room(&cells, ((unsigned long long)question_words + 1ULL) * EMBED_SIZEOF(unsigned int),
                               &cell[3]) &&
        tessera_job_cells_room(&cells, ((unsigned long long)option_words + 1ULL) * EMBED_SIZEOF(unsigned int),
                               &cell[4]);
    // Explicit casts read each cell as the records and the limbs that it holds
    const MarginalQuestion *const questions = (const MarginalQuestion *)cell[0];
    const MarginalSource *const sources = (const MarginalSource *)cell[1];
    const MarginalOption *const options = (const MarginalOption *)cell[2];
    unsigned int *const question_sums = (unsigned int *)cell[3];
    unsigned int *const option_sums = (unsigned int *)cell[4];
    if (ok && (request->question_count != 0u))
    {
        MarginalLaunch launch;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &launch, .bytes = EMBED_SIZEOF(launch), .val = 0);
        launch.questions = questions;
        launch.question_count = request->question_count;
        launch.sources = sources;
        launch.options = options;
        launch.question_sums = question_sums;
        launch.option_sums = option_sums;
        const unsigned int blocks = (request->question_count + MARGINAL_BLOCK - 1u) / MARGINAL_BLOCK;
        PLATFORM_DEVICE_LAUNCH(marginal_kernel, blocks, MARGINAL_BLOCK, 0u, launch);
        ok = (platform_device_waited()) && (platform_device_waited());
    }
    ok = ok &&
         tessera_job_crossed_out(request->question_sums, question_sums,
                                 (unsigned long long)question_words * EMBED_SIZEOF(unsigned int)) &&
         tessera_job_crossed_out(request->option_sums, option_sums,
                                 (unsigned long long)option_words * EMBED_SIZEOF(unsigned int));
    tessera_job_cells_given(&cells);
    return ok ? (long)request->question_count : MARGINAL_ERROR;
}
