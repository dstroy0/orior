// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_dicom.c: one slice of a DICOM series, and the series as one volume, through each of the coders
#include "exact_counts_dicom.h"

// the platform's file read, as the zip module reads an archive
long long exact_dicom_read(const EngineFileRange *range)
{
    unsigned long long got = 0ULL;
    if (!platform_file_read_at(range->path, range->offset, range->out, range->bytes, &got))
    {
        return -1LL;
    }
    return (long long)got;
}

long long exact_dicom_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    return platform_file_size(path, &bytes) ? (long long)bytes : -1LL;
}

// a stored member's bytes, copied as they are
long long exact_dicom_raw(const EngineBytesRequest *request)
{
    if ((request == 0) || (request->in_bytes > request->out_capacity))
    {
        return ENGINE_BYTES_ERROR;
    }
    for (unsigned long long at = 0ULL; at < request->in_bytes; at += 1ULL)
    {
        request->out[at] = request->in[at];
    }
    return (long long)request->in_bytes;
}

// One slice through kcr's context coder on the same 5/3 coefficients, its model mixed as bench_kcr runs it, then
// decoded and lowered against its samples. The bytes, or 0 where the coder refuses the slice or it does not read back
unsigned long long exact_dicom_kcr(ExactDicomWork *work, unsigned long long rows, unsigned long long columns)
{
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 0ULL;
    }
    const KcrContextSource source = {0};
    KcrRange range;
    kcr_model_reset(work->model, 1u);
    kcr_range_start(&range, KCR_ROLE_ENCODE, work->bytes, work->bytes_capacity);
    kcr_context_code(tower.extent, tower.plan.count, work->values, &source, work->model, &range);
    const unsigned long long length = kcr_range_finish(&range);
    if (range.overflow != 0)
    {
        return 0ULL;
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = 0;
    }
    kcr_model_reset(work->model, 1u);
    kcr_range_start(&range, KCR_ROLE_DECODE, work->bytes, length);
    kcr_context_code(tower.extent, tower.plan.count, work->values, &source, work->model, &range);
    exact_tower_lower(&tower, work->values, work->line);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        if (work->values[i] != work->original[i])
        {
            return 0ULL;
        }
    }
    return length;
}

// The visit of F3's walk. Before the code, the visit keeps each value's context and index. After the decode, it takes
// the next decoded value of its context, as a decoder does. The context reads only values that the walk put before it
static void exact_dicom_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    ExactDicomContexts *walk = (ExactDicomContexts *)user;
    const unsigned int context = (contexts->class_at * KCR_BUCKETS) + contexts->bucket;
    if (walk->placing == 0)
    {
        walk->context[walk->turns] = context;
        walk->turn_at[walk->turns] = at;
        walk->turns += 1ULL;
        return;
    }
    if (walk->cursor[context] >= walk->starts[context + 1u])
    {
        walk->wrong = 1;
        values[at] = 0;
        return;
    }
    values[at] = walk->pool[walk->cursor[context]];
    walk->cursor[context] += 1ULL;
}

// The starts of the contexts' groups from their sizes, and each cursor at its start
static void exact_dicom_starts(ExactDicomContexts *walk, const unsigned long long *sizes)
{
    walk->starts[0] = 0ULL;
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        walk->starts[context + 1u] = walk->starts[context] + sizes[context];
        walk->cursor[context] = walk->starts[context];
    }
}

// One slice's F3 in kcr's contexts, in one arithmetic stream. The stream holds the contexts' sizes as stars and bars,
// then each context's group as F2 codes a level. Its bound is the groups' C0 bits, their counts', their heads' and the
// sizes'. The decode places each value by the walk, and the slice lowers against its samples. 0, 1 where it does not
// read back or passes its bound, or 2 where a step does not fit
int exact_dicom_f3(ExactDicomWork *work, unsigned long long rows, unsigned long long columns, ExactDicomTotals *series)
{
    ExactDicomContexts *walk = work->contexts;
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 2;
    }
    const KcrContextSource source = {0};
    walk->turns = 0ULL;
    walk->placing = 0;
    walk->wrong = 0;
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_visit, walk);
    if (walk->turns != pixels)
    {
        return 2;
    }
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        walk->sizes[context] = 0ULL;
    }
    for (unsigned long long turn = 0ULL; turn < pixels; turn += 1ULL)
    {
        walk->sizes[walk->context[turn]] += 1ULL;
    }
    exact_dicom_starts(walk, walk->sizes);
    for (unsigned long long turn = 0ULL; turn < pixels; turn += 1ULL)
    {
        const unsigned int context = walk->context[turn];
        walk->order[walk->cursor[context]] = walk->turn_at[turn];
        walk->cursor[context] += 1ULL;
    }
    // the sizes over the contexts cost ceil(log2 C(n + K - 1, K - 1)) bits, the multinomial of n and K - 1
    ExactCountsBound bound = {0ULL, 0ULL};
    const unsigned long long parts[2] = {pixels, EXACT_DICOM_CONTEXTS - 1ULL};
    if (!exact_counts_multinomial_bits(work->arith.counts, pixels + EXACT_DICOM_CONTEXTS - 1ULL, parts, 2ULL,
                                       &bound.count_bits))
    {
        return 2;
    }
    unsigned long long heads = 0ULL;
    exact_arith_encode_start(work->arith.arith, work->bytes, work->bytes_capacity);
    if (!exact_arith_encode_counts(work->arith.arith, walk->sizes, EXACT_DICOM_CONTEXTS, pixels))
    {
        return 2;
    }
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        const unsigned long long n = walk->sizes[context];
        if (n == 0ULL)
        {
            continue;
        }
        heads += 64ULL;
        if (!exact_frames_arith_group(&work->arith, work->values, &walk->order[walk->starts[context]], n, &bound))
        {
            return 2;
        }
    }
    unsigned long long bits = 0ULL;
    unsigned long long totals = 0ULL;
    if (!exact_arith_encode_finish(work->arith.arith, &bits, &totals))
    {
        return 2;
    }
    const unsigned long long ideal = bound.bits + bound.count_bits + heads;
    if (bits > (ideal + 1ULL + (totals >> 55) + 1ULL))
    {
        exact_frames_say("exact_counts: a slice's F3 code passes its bound\n");
        return 1;
    }
    // the decode knows only the stream: the sizes, each context's values in the walk's order, then the walk places
    // them
    exact_arith_decode_start(work->arith.arith, work->bytes, bits);
    if (!exact_arith_decode_counts(work->arith.arith, EXACT_DICOM_CONTEXTS, pixels, walk->decoded_sizes))
    {
        return 1;
    }
    exact_dicom_starts(walk, walk->decoded_sizes);
    for (unsigned int context = 0u; context < EXACT_DICOM_CONTEXTS; context += 1u)
    {
        const unsigned long long n = walk->decoded_sizes[context];
        if ((n != 0ULL) &&
            !exact_frames_arith_ungroup(&work->arith, walk->pool, &walk->identity[walk->starts[context]], n))
        {
            return 1;
        }
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = 0;
    }
    walk->placing = 1;
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_visit, walk);
    exact_tower_lower(&tower, work->values, work->line);
    if (walk->wrong != 0)
    {
        return 1;
    }
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        if (work->values[i] != work->original[i])
        {
            return 1;
        }
    }
    series->f3.bits += bound.bits;
    series->f3.count_bits += bound.count_bits;
    series->f3_heads += heads;
    series->f3_bits += bits;
    series->f3_bytes += (bits + 7ULL) / 8ULL;
    return 0;
}

// One decision of each candidate from `first`, `count` of them, at its key's context and `tail` within it
static void exact_dicom_candidates(ExactDicomTokens *tokens, unsigned int first, unsigned int count,
                                   const unsigned long long *keys, unsigned long long tail_size,
                                   unsigned long long tail, unsigned int bit)
{
    for (unsigned int candidate = 0u; candidate < count; candidate += 1u)
    {
        const unsigned long long context = tokens->first[first + candidate] + (keys[candidate] * tail_size) + tail;
        tokens->candidate_decisions[context] += 1ULL;
        tokens->candidate_ones[context] += bit;
    }
}

// The visit of the token walk: one value's decisions, as kcr_value_code makes them, each counted in its context
static void exact_dicom_token_visit(void *user, int *values, unsigned long long at, const KcrContexts *contexts)
{
    ExactDicomTokens *tokens = (ExactDicomTokens *)user;
    const unsigned int class_at = contexts->class_at;
    const unsigned long long by_bucket = ((unsigned long long)class_at * KCR_BUCKETS) + contexts->bucket;
    const unsigned long long by_lengths = ((unsigned long long)class_at * KCR_THIRD_CONTEXTS) + contexts->third;
    const unsigned long long step_keys[EXACT_STEP_CANDIDATES] = {
        (by_bucket * KCR_THIRD_CONTEXTS) + contexts->third, by_lengths,
        (by_bucket * KCR_PARENT_LENGTHS) + contexts->parent, (by_lengths * KCR_PARENT_LENGTHS) + contexts->parent,
        ((unsigned long long)class_at * KCR_SECOND_CONTEXTS) + contexts->second};
    const unsigned long long mantissa_keys[EXACT_MANTISSA_CANDIDATES] = {
        by_bucket, by_lengths, ((unsigned long long)class_at * KCR_PARENT_LENGTHS) + contexts->parent};
    const int value = values[at];
    const unsigned long long magnitude =
        (value >= 0) ? (unsigned long long)value : (unsigned long long)(-(long long)value);
    unsigned int length_in = 0u;
    while ((magnitude >> length_in) != 0ULL)
    {
        length_in += 1u;
    }
    // the unary steps stop at the first 0, or at 32 with none
    unsigned int length = 0u;
    while (length < 32u)
    {
        const unsigned int step = (length < (KCR_TOKENS - 1u)) ? length : (KCR_TOKENS - 1u);
        const unsigned int context = (((class_at * KCR_BUCKETS) + contexts->bucket) * KCR_TOKENS) + step;
        const unsigned int bit = (length_in > length) ? 1u : 0u;
        tokens->decisions[context] += 1ULL;
        tokens->ones[context] += bit;
        exact_dicom_candidates(tokens, 0u, EXACT_STEP_CANDIDATES, step_keys, KCR_TOKENS, step, bit);
        if (bit == 0u)
        {
            break;
        }
        length += 1u;
    }
    if (length == 0u)
    {
        return;
    }
    const unsigned int mantissa = EXACT_TOKEN_STEPS + (((class_at * KCR_TOKENS) + length) * 3u);
    if (length >= 2u)
    {
        const unsigned int first = (unsigned int)((magnitude >> (length - 2u)) & 1ULL);
        tokens->decisions[mantissa] += 1ULL;
        tokens->ones[mantissa] += first;
        exact_dicom_candidates(tokens, EXACT_STEP_CANDIDATES, EXACT_MANTISSA_CANDIDATES, mantissa_keys,
                               KCR_TOKENS * 3ULL, length * 3ULL, first);
        if (length >= 3u)
        {
            const unsigned int context = mantissa + 1u + first;
            const unsigned int second = (unsigned int)((magnitude >> (length - 3u)) & 1ULL);
            tokens->decisions[context] += 1ULL;
            tokens->ones[context] += second;
            exact_dicom_candidates(tokens, EXACT_STEP_CANDIDATES, EXACT_MANTISSA_CANDIDATES, mantissa_keys,
                                   KCR_TOKENS * 3ULL, (length * 3ULL) + 1ULL + first, second);
            tokens->even += (unsigned long long)(length - 3u);
            const unsigned int evens =
                EXACT_TOKEN_EVEN_FIRST + (((class_at * KCR_TOKENS) + length) * EXACT_TOKEN_BIT_POSITIONS);
            for (unsigned int position = 0u; (position + 3u) < length; position += 1u)
            {
                tokens->decisions[evens + position] += 1ULL;
                tokens->ones[evens + position] += (magnitude >> position) & 1ULL;
            }
        }
    }
    const unsigned int sign =
        EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + (class_at * KCR_SIGN_CONTEXTS) + contexts->sign;
    tokens->decisions[sign] += 1ULL;
    tokens->ones[sign] += (value < 0) ? 1ULL : 0ULL;
}

// A context of n decisions costs under n + 26 bits. The batch takes contexts while their sum of that stays under this.
// Thus each batch's product stays under the limbs of the counts. A context past it takes a batch of its own
#define EXACT_DICOM_BATCH_BITS (1ULL << 25)

// The bits of `count` contexts by Laplace's rule, in batches whose products fit. Each batch rounds up once. Thus the
// sum stays a code length: the batches' codes put end to end
static int exact_dicom_laplace(ExactDicomWork *work, const unsigned long long *decisions,
                               const unsigned long long *ones, unsigned long long count, unsigned long long *bits)
{
    unsigned long long start = 0ULL;
    while (start < count)
    {
        unsigned long long end = start;
        unsigned long long budget = 0ULL;
        while ((end < count) && ((end == start) || ((budget + decisions[end] + 26ULL) <= EXACT_DICOM_BATCH_BITS)))
        {
            budget += decisions[end] + 26ULL;
            end += 1ULL;
        }
        unsigned long long part = 0ULL;
        if (!exact_counts_laplace_bits(work->arith.counts, &decisions[start], &ones[start], end - start, &part))
        {
            return 0;
        }
        *bits += part;
        start = end;
    }
    return 1;
}

// The bits of one part of the token contexts, from `first`, `count` of them
static int exact_dicom_token_part(ExactDicomWork *work, unsigned int first, unsigned int count,
                                  unsigned long long *bits)
{
    return exact_dicom_laplace(work, &work->tokens->decisions[first], &work->tokens->ones[first], count, bits);
}

// The bits of one part of the carried contexts, from `first`, `count` of them
int exact_dicom_carried_part(ExactDicomWork *work, unsigned int first, unsigned int count, unsigned long long *bits)
{
    return exact_dicom_laplace(work, &work->tokens->carried_decisions[first], &work->tokens->carried_ones[first], count,
                               bits);
}

// One slice's decisions in kcr's first model, counted by Laplace's rule. The steps, the mantissas and the signs are
// each a product over their contexts. The bits at even odds count as they are. The slice lifts as
// kcr's does, and the walk is kcr's own. 1, or 0 where the lift or a count does not fit
int exact_dicom_tokens(ExactDicomWork *work, unsigned long long rows, unsigned long long columns,
                       ExactDicomTotals *series)
{
    ExactDicomTokens *tokens = work->tokens;
    const unsigned long long pixels = rows * columns;
    const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
    {
        work->values[i] = work->original[i];
    }
    if (!exact_tower_lift(&tower, work->values, work->line))
    {
        return 0;
    }
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        tokens->decisions[context] = 0ULL;
        tokens->ones[context] = 0ULL;
    }
    tokens->even = 0ULL;
    for (unsigned long long context = 0ULL; context < tokens->first[EXACT_CANDIDATES]; context += 1ULL)
    {
        tokens->candidate_decisions[context] = 0ULL;
        tokens->candidate_ones[context] = 0ULL;
    }
    const KcrContextSource source = {0};
    kcr_context_walk(tower.extent, tower.plan.count, work->values, &source, exact_dicom_token_visit, tokens);
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        const unsigned long long first = tokens->first[candidate];
        unsigned long long bits = 0ULL;
        if (!exact_counts_laplace_bits(work->arith.counts, &tokens->candidate_decisions[first],
                                       &tokens->candidate_ones[first], tokens->first[candidate + 1u] - first, &bits))
        {
            return 0;
        }
        series->candidate_bits[candidate] += bits;
    }
    if (!exact_dicom_token_part(work, 0u, EXACT_TOKEN_STEPS, &series->token_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series->mantissa_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                &series->sign_bits) ||
        !exact_dicom_token_part(work, EXACT_TOKEN_EVEN_FIRST, EXACT_TOKEN_EVENS, &series->even_context_bits))
    {
        return 0;
    }
    series->even_bits += tokens->even;
    for (unsigned int sign = 0u; sign < EXACT_TOKEN_SIGNS; sign += 1u)
    {
        series->sign_decisions += tokens->decisions[EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS + sign];
    }
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        tokens->carried_decisions[context] += tokens->decisions[context];
        tokens->carried_ones[context] += tokens->ones[context];
    }
    return 1;
}

// The series' sample at `at` from the read volume, as the slices take it
static int exact_dicom_sample(const unsigned char *volume, unsigned long long at, int is_signed)
{
    const int word = (int)volume[2ULL * at] | ((int)volume[(2ULL * at) + 1ULL] << 8);
    return (is_signed && (word >= 32768)) ? (word - 65536) : word;
}

// The series lifted as one volume of `slices` x `rows` x `columns`, as the engine's ingest lifts it, and coded once
// with one model. Laplace's rule counts kcr's first model over it. kcr then codes it, decodes it and lowers it
// against the series' samples. 1, or 0 where a cell, the lift or a count does not fit or the volume does not read back
int exact_dicom_volume(ExactDicomWork *work, unsigned long long slices, unsigned long long rows,
                       unsigned long long columns, int is_signed, ExactDicomTotals *series)
{
    ExactDicomTokens *tokens = work->tokens;
    const unsigned long long count = slices * rows * columns;
    const unsigned long long capacity = (count * 3ULL) + 4096ULL;
    // the volume's values and its code end with this call: cells of the temporary tier
    int *values = (int *)platform_cell_taken(count * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    unsigned char *bytes = (unsigned char *)platform_cell_taken(capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    const unsigned long long frame[4] = {1ULL, slices, rows, columns};
    ExactTower tower;
    exact_tower_plan(frame, &tower);
    int good = (values != 0) && (bytes != 0);
    for (unsigned long long at = 0ULL; good && (at < count); at += 1ULL)
    {
        values[at] = exact_dicom_sample(work->volume, at, is_signed);
    }
    good = good && exact_tower_lift(&tower, values, work->line);
    for (unsigned int context = 0u; good && (context < EXACT_TOKEN_CONTEXTS); context += 1u)
    {
        tokens->decisions[context] = 0ULL;
        tokens->ones[context] = 0ULL;
    }
    tokens->even = 0ULL;
    const KcrContextSource source = {0};
    if (good)
    {
        kcr_context_walk(tower.extent, tower.plan.count, values, &source, exact_dicom_token_visit, tokens);
    }
    good = good && exact_dicom_token_part(work, 0u, EXACT_TOKEN_STEPS, &series->volume_steps) &&
           exact_dicom_token_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series->volume_mantissas) &&
           exact_dicom_token_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                  &series->volume_signs);
    series->volume_even_bits += good ? tokens->even : 0ULL;
    KcrRange range;
    unsigned long long length = 0ULL;
    if (good)
    {
        kcr_model_reset(work->model, 1u);
        kcr_range_start(&range, KCR_ROLE_ENCODE, bytes, capacity);
        kcr_context_code(tower.extent, tower.plan.count, values, &source, work->model, &range);
        length = kcr_range_finish(&range);
        good = (range.overflow == 0);
    }
    if (good)
    {
        for (unsigned long long at = 0ULL; at < count; at += 1ULL)
        {
            values[at] = 0;
        }
        kcr_model_reset(work->model, 1u);
        kcr_range_start(&range, KCR_ROLE_DECODE, bytes, length);
        kcr_context_code(tower.extent, tower.plan.count, values, &source, work->model, &range);
        exact_tower_lower(&tower, values, work->line);
        for (unsigned long long at = 0ULL; good && (at < count); at += 1ULL)
        {
            good = (values[at] == exact_dicom_sample(work->volume, at, is_signed));
        }
    }
    series->volume_kcr_bytes += good ? length : 0ULL;
    platform_cell_released(bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(values, EXACT_FRAMES_PLACE);
    return good;
}
