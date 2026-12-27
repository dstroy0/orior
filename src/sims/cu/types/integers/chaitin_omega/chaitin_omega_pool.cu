// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// chaitin_omega_pool.cu: the pool's program, its kernels and admission
#include "../../../../../../includes/platform/platform_device.h"
#include "chaitin_omega_internal.h"
#include "memoria_operor/memoria_operor.h"

static void omega_program_step(EngineRecordStep *steps, unsigned int *count, EngineRecordOperation operation,
                               unsigned int left, unsigned int right, unsigned int member)
{
    steps[*count].operation = operation;
    steps[*count].left = left;
    steps[*count].right = right;
    steps[*count].member = member;
    *count += 1u;
}

int omega_program_load(OmegaProgram *program, EngineError *error)
{
    EngineRecordStep steps[OMEGA_PROGRAM_OUT + 1u];
    unsigned int count = 0u;
    omega_program_step(steps, &count, ENGINE_RECORD_FIELD_SIGNED, 0u, 0u, 0u); // 0) s
    omega_program_step(steps, &count, ENGINE_RECORD_FIELD, 1u, 0u, 1u);        // 1) p
    omega_program_step(steps, &count, ENGINE_RECORD_FIELD, 2u, 0u, 1u);        // 2) b
    omega_program_step(steps, &count, ENGINE_RECORD_FIELD, 3u, 0u, 1u);        // 3) body
    omega_program_step(steps, &count, ENGINE_RECORD_FIELD, 4u, 0u, 1u);        // 4) argument
    omega_program_step(steps, &count, ENGINE_RECORD_CONSTANT, 1u, 0u, 0u);     // 5) 1
    omega_program_step(steps, &count, ENGINE_RECORD_SUM, 1u, 5u, 0u);          // 6) p + 1
    omega_program_step(steps, &count, ENGINE_RECORD_COMPARE, 0u, 6u, 0u);      // 7) sign(s - p - 1)
    omega_program_step(steps, &count, ENGINE_RECORD_ABSOLUTE, 7u, 0u, 0u);     // 8)
    omega_program_step(steps, &count, ENGINE_RECORD_SUM, 7u, 8u, 0u);          // 9) 2 [s > p + 1]
    omega_program_step(steps, &count, ENGINE_RECORD_CONSTANT, 2u, 0u, 0u);     // 10) 2
    omega_program_step(steps, &count, ENGINE_RECORD_QUOTIENT, 9u, 10u, 0u);    // 11) [s > p + 1]
    omega_program_step(steps, &count, ENGINE_RECORD_PRODUCT, 3u, 11u, 0u);     // 12) the body's move in
    omega_program_step(steps, &count, ENGINE_RECORD_COMPARE, 0u, 2u, 0u);      // 13) sign(s - b)
    omega_program_step(steps, &count, ENGINE_RECORD_ABSOLUTE, 13u, 0u, 0u);    // 14)
    omega_program_step(steps, &count, ENGINE_RECORD_SUM, 13u, 14u, 0u);        // 15) 2 [s > b]
    omega_program_step(steps, &count, ENGINE_RECORD_QUOTIENT, 15u, 10u, 0u);   // 16) [s > b]
    omega_program_step(steps, &count, ENGINE_RECORD_PRODUCT, 16u, 1u, 0u);     // 17) [s > b] p
    omega_program_step(steps, &count, ENGINE_RECORD_PRODUCT, 4u, 17u, 0u);     // 18) the argument's move out
    omega_program_step(steps, &count, ENGINE_RECORD_DIFFERENCE, 0u, 12u, 0u);  // 19)
    omega_program_step(steps, &count, ENGINE_RECORD_SUM, 19u, 18u, 0u);        // 20) the reduct's token
    const unsigned int field_bits[5] = {program->token_bits, program->depth_bits, program->bound_bits, 1u, 1u};
    const unsigned int field_offset[5] = {0u, 0u, program->depth_bits, program->depth_bits + program->bound_bits,
                                          program->depth_bits + program->bound_bits + 1u};
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {
        (program->token_bits + 31u) / 32u, (program->depth_bits + program->bound_bits + 2u + 31u) / 32u, 0u};
    const unsigned int outputs[1] = {OMEGA_PROGRAM_OUT};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program->key, .bytes = EMBED_SIZEOF(program->key), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &program->layout, .bytes = EMBED_SIZEOF(program->layout), .val = 0);
    program->record = EMBED_NULL;
    const KeymathRecordRequest encode_request = {steps,      count, field_bits,    5u,   2u, outputs, 1u,
                                                 EMBED_NULL, 0u,    &program->key, error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return 0;
    }
    const KeyScheduleRecordRequest layout_request = {&program->key,    field_offset, 5u, in_limbs, 1,
                                                     &program->layout, error};
    if (key_schedule_record_layout(&layout_request) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&program->key);
        return 0;
    }
    if (cycle_record_load(&program->layout, &program->record, error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&program->layout);
        keymath_record_release(&program->key);
        return 0;
    }
    program->out_offset = program->layout.step_table[OMEGA_PROGRAM_OUT].out_offset;
    program->out_bits = program->layout.step_table[OMEGA_PROGRAM_OUT].out_bits;
    return 1;
}

void omega_program_free(OmegaProgram *program)
{
    cycle_record_release(program->record);
    key_schedule_record_release(&program->layout);
    keymath_record_release(&program->key);
}

// every index of [0, count) once across the launch's threads
#define OMEGA_POOL_EACH(at_, count_)                                                                                   \
    for (unsigned long long at_ = ((unsigned long long)blockIdx.x * blockDim.x) + threadIdx.x; at_ < (count_);         \
         at_ += (unsigned long long)gridDim.x * blockDim.x)

// phase one of a round, a thread a term: the redex, what the reduct contains, and the widths its values need; a normal
// form settles. A settled term reduces to nothing. Its out size is 0.
PLATFORM_DEVICE_KERNEL(omega_pool_survey, OmegaTerm *terms, unsigned long long live, const OmegaToken *tokens,
                       unsigned char *frames, unsigned long long *out_sizes, OmegaRoundTotals *totals)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, live)
    {
        OmegaTerm *const term = &terms[at];
        const OmegaToken *const text = &tokens[term->base];
        const unsigned long long size = term->size;
        atomicMax(&totals->max_tokens, size);
        term->head = omega_pool_head(text, size);
        term->redex = OMEGA_ENGINE_NONE;
        term->out_size = 0ULL;
        out_sizes[at] = 0ULL;
        unsigned long long max_token = 1ULL;
        for (unsigned long long token = 0ULL; token < size; token += 1ULL)
        {
            const unsigned long long magnitude = (unsigned long long)((text[token] < 0) ? -text[token] : text[token]);
            max_token = (magnitude > max_token) ? magnitude : max_token;
            if ((term->redex == OMEGA_ENGINE_NONE) && ((token + 1ULL) < size) && (text[token] == OMEGA_APPLY) &&
                (text[token + 1ULL] == OMEGA_LAMBDA))
            {
                term->redex = token;
            }
        }
        if (term->redex == OMEGA_ENGINE_NONE)
        {
            unsigned long long bits = 0ULL;
            for (unsigned long long token = 0ULL; token < size; token += 1ULL)
            {
                bits += (text[token] <= 0) ? 2ULL : ((unsigned long long)text[token] + 1ULL);
            }
            term->fate = OMEGA_HALTS;
            term->bits = bits;
            continue;
        }
        term->argument = omega_pool_end(text, term->redex + 1ULL);
        term->after = omega_pool_end(text, term->argument);
        OmegaWalk walk = {&frames[term->base], 0ULL, 0ULL};
        unsigned long long uses = 0ULL;
        unsigned long long max_depth = 0ULL;
        for (unsigned long long token = term->redex + 2ULL; token < term->argument; token += 1ULL)
        {
            omega_walk_open(&walk, text[token]);
            max_depth = (walk.depth > max_depth) ? walk.depth : max_depth;
            if (text[token] > 0)
            {
                uses += (text[token] == (OmegaToken)(walk.depth + 1ULL)) ? 1ULL : 0ULL;
                omega_walk_close(&walk);
            }
        }
        walk.top = 0ULL;
        walk.depth = 0ULL;
        unsigned long long max_bound = 0ULL;
        for (unsigned long long token = term->argument; token < term->after; token += 1ULL)
        {
            omega_walk_open(&walk, text[token]);
            max_bound = (walk.depth > max_bound) ? walk.depth : max_bound;
            if (text[token] > 0)
            {
                omega_walk_close(&walk);
            }
        }
        const unsigned long long body = term->argument - (term->redex + 2ULL);
        const unsigned long long argument = term->after - term->argument;
        term->out_size = term->redex + (body - uses) + (uses * argument) + (size - term->after);
        out_sizes[at] = term->out_size;
        atomicMax(&totals->max_token, max_token);
        atomicMax(&totals->max_depth, max_depth);
        atomicMax(&totals->max_bound, max_bound);
    }
}
#endif

// phase two: the round's records. Every token of the pool becomes a record of member 0, and each reduct token a
// plan record of member 1 with the source it gathers.
PLATFORM_DEVICE_KERNEL(omega_pool_pack, const OmegaToken *tokens, unsigned long long count, OmegaRoundWidths widths,
                       unsigned int *packed)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, count)
    {
        unsigned int *const record = &packed[at * widths.token_limbs];
        for (unsigned int limb = 0u; limb < widths.token_limbs; limb += 1u)
        {
            record[limb] = 0u;
        }
        omega_pool_put(record, 0u, widths.token_bits, tokens[at]);
    }
}
#endif

// A reduct token's plan and the index pair that gathers it. The source is below OMEGA_ENGINE_INDEX_MAX, which the
// host checks before the round, and the plan's place restarts at each sweep. Both fit the engine's 32-bit index.
#if defined(__CUDACC__)
static __device__ void omega_pool_plan(const OmegaRoundWidths *widths, unsigned int *plans, unsigned int *index,
                                       unsigned long long out, unsigned long long source, unsigned long long depth,
                                       unsigned long long bound, unsigned int body, unsigned int argument)
{
    unsigned int *const plan = &plans[out * widths->plan_limbs];
    for (unsigned int limb = 0u; limb < widths->plan_limbs; limb += 1u)
    {
        plan[limb] = 0u;
    }
    omega_pool_put(plan, 0u, widths->depth_bits, (OmegaToken)depth);
    omega_pool_put(plan, widths->depth_bits, widths->bound_bits, (OmegaToken)bound);
    omega_pool_put(plan, widths->depth_bits + widths->bound_bits, 1u, (OmegaToken)body);
    omega_pool_put(plan, widths->depth_bits + widths->bound_bits + 1u, 1u, (OmegaToken)argument);
    index[2ULL * out] = (unsigned int)source;
    index[(2ULL * out) + 1ULL] = (unsigned int)(out % OMEGA_ENGINE_SWEEP);
}
#endif

// a thread a stepping term arranges its reduct's plans at the term's out base
PLATFORM_DEVICE_KERNEL(omega_pool_place, const OmegaTerm *terms, unsigned long long live, const OmegaToken *tokens,
                       const unsigned long long *out_bases, unsigned char *frames, unsigned char *inner_frames,
                       OmegaRoundWidths widths, unsigned int *plans, unsigned int *index)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, live)
    {
        const OmegaTerm *const term = &terms[at];
        if (term->fate >= 0)
        {
            continue;
        }
        const OmegaToken *const text = &tokens[term->base];
        unsigned long long out = out_bases[at];
        for (unsigned long long token = 0ULL; token < term->redex; token += 1ULL)
        {
            omega_pool_plan(&widths, plans, index, out, term->base + token, 0ULL, 0ULL, 0u, 0u);
            out += 1ULL;
        }
        OmegaWalk walk = {&frames[term->base], 0ULL, 0ULL};
        for (unsigned long long token = term->redex + 2ULL; token < term->argument; token += 1ULL)
        {
            omega_walk_open(&walk, text[token]);
            if ((text[token] > 0) && (text[token] == (OmegaToken)(walk.depth + 1ULL)))
            {
                OmegaWalk inner = {&inner_frames[term->base], 0ULL, 0ULL};
                for (unsigned long long copy = term->argument; copy < term->after; copy += 1ULL)
                {
                    omega_walk_open(&inner, text[copy]);
                    omega_pool_plan(&widths, plans, index, out, term->base + copy, walk.depth, inner.depth, 0u, 1u);
                    out += 1ULL;
                    if (text[copy] > 0)
                    {
                        omega_walk_close(&inner);
                    }
                }
            }
            else
            {
                omega_pool_plan(&widths, plans, index, out, term->base + token, walk.depth, 0ULL, 1u, 0u);
                out += 1ULL;
            }
            if (text[token] > 0)
            {
                omega_walk_close(&walk);
            }
        }
        for (unsigned long long token = term->after; token < term->size; token += 1ULL)
        {
            omega_pool_plan(&widths, plans, index, out, term->base + token, 0ULL, 0ULL, 0u, 0u);
            out += 1ULL;
        }
    }
}
#endif

// a sweep's reduct tokens read back out of the machine's records. The call marks one that does not fit a token as
// unread
PLATFORM_DEVICE_KERNEL(omega_pool_unpack, const unsigned int *out, unsigned long long lanes, unsigned int out_limbs,
                       unsigned int offset, unsigned int bits, OmegaToken *reducts, OmegaRoundTotals *totals)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(lane, lanes)
    {
        if (omega_pool_take(&out[lane * out_limbs], offset, bits, &reducts[lane]) == 0)
        {
            atomicExch(&totals->unread, 1u);
        }
    }
}
#endif

// Phase three, a thread a term that steps: its reduct watched as omega_run watches it. The spine ends of the reduct
// go to `ends` at the term's out base plus its place in the pool. Each term thus has out_size + 1 of them.
PLATFORM_DEVICE_KERNEL(omega_pool_watch, OmegaTerm *terms, unsigned long long live, const OmegaToken *reducts,
                       const unsigned long long *out_bases, const OmegaToken *stored,
                       const unsigned long long *stored_ends, unsigned long long *ends)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, live)
    {
        OmegaTerm *const term = &terms[at];
        if (term->fate >= 0)
        {
            continue;
        }
        term->out_base = out_bases[at];
        term->stored_again = 0u;
        const OmegaToken *const text = &reducts[term->out_base];
        const unsigned long long size = term->out_size;
        term->least = ((term->head == OMEGA_ENGINE_NONE) || (term->least == OMEGA_ENGINE_NONE))
                          ? OMEGA_ENGINE_NONE
                          : ((term->head < term->least) ? term->head : term->least);
        term->steps += 1ULL;
        if ((size == term->stored_size) && (omega_pool_same(text, &stored[term->stored_base], size) != 0))
        {
            term->fate = OMEGA_LOOPS;
            continue;
        }
        if ((term->least != OMEGA_ENGINE_NONE) &&
            (omega_pool_grows(&stored[term->stored_base], &stored_ends[term->ends_base], term->stored_range, text, size,
                              term->least, &ends[term->out_base + at]) != 0))
        {
            term->fate = OMEGA_DIVERGES;
            continue;
        }
        term->since += 1ULL;
        if (term->since == term->power)
        {
            term->stored_again = 1u;
            term->least = OMEGA_ENGINE_NONE - 1ULL;
            term->power *= 2ULL;
            term->since = 0ULL;
        }
    }
}
#endif

// every settled term as one record for the host, in no fixed order
PLATFORM_DEVICE_KERNEL(omega_pool_settled, const OmegaTerm *terms, unsigned long long live, OmegaSettled *settled,
                       OmegaRoundTotals *totals)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, live)
    {
        const OmegaTerm *const term = &terms[at];
        if (term->fate < 0)
        {
            continue;
        }
        const unsigned long long index = atomicAdd(&totals->settled, 1ULL);
        settled[index].length = term->length;
        settled[index].job = term->job;
        settled[index].index = term->index;
        settled[index].fate = term->fate;
        settled[index].steps = term->steps;
        settled[index].bits = term->bits;
    }
}
#endif

// the sizes each retained term takes in the next round's buffers: its place, its tokens, its watcher's copy and that
// copy's spine ends. A settled term takes none
PLATFORM_DEVICE_KERNEL(omega_pool_retained_sizes, const OmegaTerm *terms, unsigned long long live,
                       unsigned long long *places, unsigned long long *token_sizes, unsigned long long *stored_sizes,
                       unsigned long long *end_sizes)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, live)
    {
        const OmegaTerm *const term = &terms[at];
        const unsigned long long retained = (term->fate < 0) ? 1ULL : 0ULL;
        const unsigned long long stored_count = (term->stored_again != 0u) ? term->out_size : term->stored_size;
        places[at] = retained;
        token_sizes[at] = retained * term->out_size;
        stored_sizes[at] = retained * stored_count;
        end_sizes[at] = retained * (stored_count + 1ULL);
    }
}
#endif

// a block a retained term moves its reduct, its watcher's copy and that copy's spine ends into the next round's buffers
PLATFORM_DEVICE_KERNEL(omega_pool_retain, const OmegaTerm *terms, unsigned long long live, const OmegaToken *reducts,
                       const OmegaToken *stored, const unsigned long long *stored_ends,
                       const unsigned long long *places, const unsigned long long *token_bases,
                       const unsigned long long *stored_bases, const unsigned long long *end_bases, OmegaTerm *retained,
                       OmegaToken *retained_tokens, OmegaToken *retained_stored, unsigned long long *retained_ends)
#if defined(__CUDACC__)
{
    for (unsigned long long at = blockIdx.x; at < live; at += gridDim.x)
    {
        const OmegaTerm *const term = &terms[at];
        if (term->fate >= 0)
        {
            continue;
        }
        const OmegaToken *const reduct = &reducts[term->out_base];
        const OmegaToken *const copy = (term->stored_again != 0u) ? reduct : &stored[term->stored_base];
        const unsigned long long copy_size = (term->stored_again != 0u) ? term->out_size : term->stored_size;
        for (unsigned long long token = threadIdx.x; token < term->out_size; token += blockDim.x)
        {
            retained_tokens[token_bases[at] + token] = reduct[token];
        }
        for (unsigned long long token = threadIdx.x; token < copy_size; token += blockDim.x)
        {
            retained_stored[stored_bases[at] + token] = copy[token];
        }
        if (term->stored_again == 0u)
        {
            for (unsigned long long end = threadIdx.x; end <= term->stored_range; end += blockDim.x)
            {
                retained_ends[end_bases[at] + end] = stored_ends[term->ends_base + end];
            }
        }
        if (threadIdx.x == 0u)
        {
            OmegaTerm moved = *term;
            moved.base = token_bases[at];
            moved.size = term->out_size;
            moved.stored_base = stored_bases[at];
            moved.stored_size = copy_size;
            moved.ends_base = end_bases[at];
            if (term->stored_again != 0u)
            {
                // read from the reduct. The block's other threads still copy out of it, not into it
                moved.stored_range = omega_pool_spine(reduct, term->out_size, &retained_ends[end_bases[at]]);
            }
            retained[places[at]] = moved;
        }
    }
}
#endif

// the sizes of a job's terms, each unranked into the thread's own buffer; a term of L bits has fewer than L tokens
PLATFORM_DEVICE_KERNEL(omega_pool_insert_sizes, const unsigned long long *counts, unsigned int length,
                       unsigned long long from, unsigned long long count, unsigned long long *sizes)
#if defined(__CUDACC__)
{
    OmegaToken term[OMEGA_LENGTH_MAX];
    OMEGA_POOL_EACH(at, count)
    {
        sizes[at] = omega_device_unrank(counts, length, from + at, term);
    }
}
#endif

// a job's terms admitted after the pool's `live` terms, their tokens, copies and spine ends after the buffers' ends
PLATFORM_DEVICE_KERNEL(omega_pool_insert, const unsigned long long *counts, unsigned int length, unsigned int job,
                       unsigned long long from, unsigned long long count, const unsigned long long *offsets,
                       unsigned long long live, unsigned long long token_end, unsigned long long stored_end,
                       unsigned long long ends_end, OmegaTerm *terms, OmegaToken *tokens, OmegaToken *stored,
                       unsigned long long *stored_ends)
#if defined(__CUDACC__)
{
    OMEGA_POOL_EACH(at, count)
    {
        const unsigned long long offset = offsets[at];
        OmegaToken *const text = &tokens[token_end + offset];
        const unsigned int size = omega_device_unrank(counts, length, from + at, text);
        for (unsigned int token = 0u; token < size; token += 1u)
        {
            stored[stored_end + offset + token] = text[token];
        }
        OmegaTerm term;
        term.index = from + at;
        term.steps = 0ULL;
        term.power = 1ULL;
        term.since = 0ULL;
        term.least = OMEGA_ENGINE_NONE - 1ULL;
        term.base = token_end + offset;
        term.size = size;
        term.stored_base = stored_end + offset;
        term.stored_size = size;
        term.ends_base = ends_end + offset + at;
        term.stored_range = omega_pool_spine(text, size, &stored_ends[term.ends_base]);
        term.head = OMEGA_ENGINE_NONE;
        term.redex = OMEGA_ENGINE_NONE;
        term.argument = 0ULL;
        term.after = 0ULL;
        term.out_size = 0ULL;
        term.out_base = 0ULL;
        term.bits = 0ULL;
        term.length = length;
        term.job = job;
        term.fate = -1;
        term.stored_again = 0u;
        terms[live + at] = term;
    }
}
#endif
