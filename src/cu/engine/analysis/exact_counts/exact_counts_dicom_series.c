// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// exact_counts_dicom_series.c: the DICOM series of a zip, each slice read, coded and summed into its row
#include "exact_counts_dicom.h"

// The counted columns of a row, after its raw bytes, and the row's end
static void exact_dicom_columns(const ExactDicomTotals *sums)
{
    const unsigned long long columns_out[27] = {sums->f1.bits,
                                                sums->f1.count_bits,
                                                sums->f2.bits,
                                                sums->f2.count_bits,
                                                sums->heads,
                                                sums->code_bits,
                                                sums->code_bytes,
                                                sums->kcr_bytes,
                                                sums->f3.bits,
                                                sums->f3.count_bits,
                                                sums->f3_heads,
                                                sums->f3_bits,
                                                sums->f3_bytes,
                                                sums->token_bits,
                                                sums->mantissa_bits,
                                                sums->even_bits,
                                                sums->sign_bits,
                                                sums->even_context_bits,
                                                sums->sign_decisions,
                                                sums->carried_steps,
                                                sums->carried_mantissas,
                                                sums->carried_signs,
                                                sums->volume_kcr_bytes,
                                                sums->volume_steps,
                                                sums->volume_mantissas,
                                                sums->volume_even_bits,
                                                sums->volume_signs};
    for (unsigned int part = 0u; part < 27u; part += 1u)
    {
        exact_frames_say("\t");
        exact_frames_number(columns_out[part]);
    }
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        exact_frames_say("\t");
        exact_frames_number(sums->candidate_bits[candidate]);
    }
    exact_frames_say("\n");
}

// One series' row: its slices, rows and columns and its raw bytes. Each slice is a frame of its own. The row sums F1,
// F2 by level and its arithmetic code, kcr's bytes, and F3 in kcr's contexts and its arithmetic code over the slices.
// Each slice reads back sample for sample through each coder. A series is its folder in the zip, the series' UID. 0,
// or the exit code of the failure
static int exact_dicom_series(const EngineIngestTools *tools, const char *zip, const char *member, ExactDicomWork *work,
                              ExactDicomTotals *totals)
{
    EngineError error;
    EngineArrayExtent extent;
    EngineDescribeRequest describe = {zip, member, tools, &extent, &error};
    error.type = ENGINE_ERROR_NONE;
    if (dicom_describe(&describe) != 0L)
    {
        exact_frames_say("exact_counts: the series does not open: ");
        exact_frames_say(member);
        exact_frames_say(", error type ");
        exact_frames_number((unsigned long long)error.type);
        exact_frames_say(" of module ");
        exact_frames_number((unsigned long long)error.module);
        exact_frames_say(" at line ");
        exact_frames_number(error.site);
        exact_frames_say(", status ");
        exact_frames_number((unsigned long long)(unsigned int)error.status);
        exact_frames_say("\n");
        return 2;
    }
    const unsigned long long slices = extent.sizes[1];
    const unsigned long long rows = extent.sizes[2];
    const unsigned long long columns = extent.sizes[3];
    const unsigned long long pixels = rows * columns;
    const unsigned long long bytes = slices * pixels * extent.element_bytes;
    if ((extent.element_bytes != 2u) || (bytes > work->capacity) || (pixels > EXACT_COUNTS_TOTAL_MAX) ||
        (((pixels * 3ULL) + 4096ULL) > work->bytes_capacity))
    {
        exact_frames_say("exact_counts: the series is not 16-bit samples that fit: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    EngineArrayRead read = {zip,          member,         tools, &extent, 0ULL, extent.sizes[0],
                            work->volume, work->capacity, 0,     &error};
    if (dicom_read(&read) < 0LL)
    {
        exact_frames_say("exact_counts: the series does not read: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    const int is_signed = (extent.element_type == ENGINE_ELEMENT_SIGNED);
    ExactDicomTotals series = {{0ULL, 0ULL}, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL, 0ULL, {0ULL, 0ULL}, 0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, 0ULL,         0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, {0ULL},       0ULL};
    series.raw = bytes;
    for (unsigned int context = 0u; context < EXACT_TOKEN_CONTEXTS; context += 1u)
    {
        work->tokens->carried_decisions[context] = 0ULL;
        work->tokens->carried_ones[context] = 0ULL;
    }
    for (unsigned long long slice = 0ULL; slice < slices; slice += 1ULL)
    {
        const unsigned char *at = &work->volume[slice * pixels * 2ULL];
        for (unsigned long long i = 0ULL; i < pixels; i += 1ULL)
        {
            const int word = (int)at[2ULL * i] | ((int)at[(2ULL * i) + 1ULL] << 8);
            work->original[i] = (is_signed && (word >= 32768)) ? (word - 65536) : word;
            work->values[i] = work->original[i];
        }
        if (!exact_counts_group(work->arith.counts, work->values, 0, pixels, &series.f1))
        {
            exact_frames_say("exact_counts: a slice's values do not fit\n");
            return 2;
        }
        const unsigned long long frame[4] = {1ULL, 1ULL, rows, columns};
        ExactTower tower;
        exact_tower_plan(frame, &tower);
        if (!exact_tower_lift(&tower, work->values, work->line))
        {
            exact_frames_say("exact_counts: the tower refuses a slice\n");
            return 2;
        }
        ExactFramesArithFrame one = {
            work->bytes, work->bytes_capacity, work->index, work->line, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL};
        const int status = exact_frames_arith_frame(&work->arith, &tower, work->values, work->original, &one);
        if (status != 0)
        {
            exact_frames_say("exact_counts: a slice of the series fails: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return status;
        }
        series.f2.bits += one.bound.bits;
        series.f2.count_bits += one.bound.count_bits;
        series.heads += one.heads;
        series.code_bits += one.bits;
        series.code_bytes += (one.bits + 7ULL) / 8ULL;
        const unsigned long long kcr = exact_dicom_kcr(work, rows, columns);
        if (kcr == 0ULL)
        {
            exact_frames_say("exact_counts: kcr refuses a slice or it does not read back: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return 1;
        }
        series.kcr_bytes += kcr;
        const int f3 = exact_dicom_f3(work, rows, columns, &series);
        if (f3 != 0)
        {
            exact_frames_say("exact_counts: a slice's F3 code fails: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return f3;
        }
        if (!exact_dicom_tokens(work, rows, columns, &series))
        {
            exact_frames_say("exact_counts: a slice's token count does not fit: ");
            exact_frames_say(member);
            exact_frames_say("\n");
            return 2;
        }
    }
    if (!exact_dicom_carried_part(work, 0u, EXACT_TOKEN_STEPS, &series.carried_steps) ||
        !exact_dicom_carried_part(work, EXACT_TOKEN_STEPS, EXACT_TOKEN_MANTISSAS, &series.carried_mantissas) ||
        !exact_dicom_carried_part(work, EXACT_TOKEN_STEPS + EXACT_TOKEN_MANTISSAS, EXACT_TOKEN_SIGNS,
                                  &series.carried_signs))
    {
        exact_frames_say("exact_counts: the series' carried count does not fit: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 2;
    }
    if (!exact_dicom_volume(work, slices, rows, columns, is_signed, &series))
    {
        exact_frames_say("exact_counts: the series as one volume does not fit or does not read back: ");
        exact_frames_say(member);
        exact_frames_say("\n");
        return 1;
    }
    exact_frames_say(member);
    exact_frames_say("\t");
    exact_frames_number(slices);
    exact_frames_say("\t");
    exact_frames_number(rows);
    exact_frames_say("\t");
    exact_frames_number(columns);
    exact_frames_say(is_signed ? "\tsigned\t" : "\tunsigned\t");
    exact_frames_number(bytes);
    exact_dicom_columns(&series);
    totals->f1.bits += series.f1.bits;
    totals->f1.count_bits += series.f1.count_bits;
    totals->f2.bits += series.f2.bits;
    totals->f2.count_bits += series.f2.count_bits;
    totals->heads += series.heads;
    totals->code_bits += series.code_bits;
    totals->code_bytes += series.code_bytes;
    totals->kcr_bytes += series.kcr_bytes;
    totals->f3.bits += series.f3.bits;
    totals->f3.count_bits += series.f3.count_bits;
    totals->f3_heads += series.f3_heads;
    totals->f3_bits += series.f3_bits;
    totals->f3_bytes += series.f3_bytes;
    totals->token_bits += series.token_bits;
    totals->mantissa_bits += series.mantissa_bits;
    totals->even_bits += series.even_bits;
    totals->sign_bits += series.sign_bits;
    totals->even_context_bits += series.even_context_bits;
    totals->sign_decisions += series.sign_decisions;
    totals->carried_steps += series.carried_steps;
    totals->carried_mantissas += series.carried_mantissas;
    totals->carried_signs += series.carried_signs;
    totals->volume_kcr_bytes += series.volume_kcr_bytes;
    totals->volume_steps += series.volume_steps;
    totals->volume_mantissas += series.volume_mantissas;
    totals->volume_even_bits += series.volume_even_bits;
    totals->volume_signs += series.volume_signs;
    for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
    {
        totals->candidate_bits[candidate] += series.candidate_bits[candidate];
    }
    totals->raw += bytes;
    return 0;
}

// Each series that a list file names, one folder of the zip a line, counted and coded. 0, or 1 where any failed
int exact_frames_dicom(char **argv)
{
    unsigned long long list_bytes = 0ULL;
    if (!platform_file_size(argv[3], &list_bytes))
    {
        exact_frames_say("exact_counts dicom <archive.zip> <series list>\n");
        return 2;
    }
    // each cell of a command ends with the command: the temporary tier
    char *list = (char *)platform_cell_taken(list_bytes + 1ULL, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // the largest series of the knee set is near 318 MB, and a slice at max 960 x 960
    const unsigned long long pixels_max = 1ULL << 21;
    ExactDicomWork work;
    work.capacity = 1ULL << 29;
    work.bytes_capacity = (pixels_max * 3ULL) + 4096ULL;
    work.volume = (unsigned char *)platform_cell_taken(work.capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.values =
        (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.original =
        (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // the tower's scratch is at most two ints a pixel of the lattice it lifts (tower_host_scratch_ints)
    work.line =
        (int *)platform_cell_taken(2ULL * pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.index = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.bytes = (unsigned char *)platform_cell_taken(work.bytes_capacity, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    // a series' decisions in one context run past a slice's, and the sieve then runs to the series' cap
    work.arith.counts = exact_counts_open(EXACT_COUNTS_SIEVE_MAX);
    work.arith.arith = exact_arith_open(EXACT_COUNTS_SPAN_MAX);
    work.arith.symbols = (unsigned int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned int),
                                                             EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.arith.histogram = (unsigned long long *)platform_cell_taken(
        EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.arith.decoded = (unsigned long long *)platform_cell_taken(
        EXACT_COUNTS_SPAN_MAX * EMBED_SIZEOF(unsigned long long), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.model = (KcrModel *)platform_cell_taken(EMBED_SIZEOF(KcrModel), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    ExactDicomContexts *walk = (ExactDicomContexts *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactDicomContexts),
                                                                           EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    work.contexts = walk;
    work.tokens = (ExactDicomTokens *)platform_cell_cleared(1ULL, EMBED_SIZEOF(ExactDicomTokens), EXACT_FRAMES_PLACE,
                                                            PLATFORM_TIER_TEMPORARY);
    if (work.tokens != 0)
    {
        const unsigned long long sizes[EXACT_CANDIDATES] = {EXACT_STEP_KEYS_BUCKET_LENGTHS * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_LENGTHS * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_BUCKET_PARENT * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_LENGTHS_PARENT * KCR_TOKENS,
                                                            EXACT_STEP_KEYS_SECOND * KCR_TOKENS,
                                                            EXACT_MANTISSA_KEYS_BUCKET * KCR_TOKENS * 3ULL,
                                                            EXACT_MANTISSA_KEYS_LENGTHS * KCR_TOKENS * 3ULL,
                                                            EXACT_MANTISSA_KEYS_PARENT * KCR_TOKENS * 3ULL};
        work.tokens->first[0] = 0ULL;
        for (unsigned int candidate = 0u; candidate < EXACT_CANDIDATES; candidate += 1u)
        {
            work.tokens->first[candidate + 1u] = work.tokens->first[candidate] + sizes[candidate];
        }
        const unsigned long long cells = work.tokens->first[EXACT_CANDIDATES] * EMBED_SIZEOF(unsigned long long);
        work.tokens->candidate_decisions =
            (unsigned long long *)platform_cell_taken(cells, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        work.tokens->candidate_ones =
            (unsigned long long *)platform_cell_taken(cells, EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    }
    if (walk != 0)
    {
        walk->context = (unsigned int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned int), EXACT_FRAMES_PLACE,
                                                            PLATFORM_TIER_TEMPORARY);
        walk->turn_at = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                  EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->order = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->identity = (unsigned long long *)platform_cell_taken(pixels_max * EMBED_SIZEOF(unsigned long long),
                                                                   EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
        walk->pool =
            (int *)platform_cell_taken(pixels_max * EMBED_SIZEOF(int), EXACT_FRAMES_PLACE, PLATFORM_TIER_TEMPORARY);
    }
    unsigned long long got = 0ULL;
    int status = 0;
    if ((list == 0) || (work.volume == 0) || (work.values == 0) || (work.original == 0) || (work.line == 0) ||
        (work.index == 0) || (work.bytes == 0) || (work.arith.counts == 0) || (work.arith.arith == 0) ||
        (work.arith.symbols == 0) || (work.arith.histogram == 0) || (work.arith.decoded == 0) || (work.model == 0) ||
        (walk == 0) || (work.tokens == 0) || (work.tokens->candidate_decisions == 0) ||
        (work.tokens->candidate_ones == 0) || (walk->context == 0) || (walk->turn_at == 0) || (walk->order == 0) ||
        (walk->identity == 0) || (walk->pool == 0) || !platform_file_read(argv[3], list, list_bytes, &got) ||
        (got != list_bytes))
    {
        exact_frames_say("exact_counts: the list or the work does not fit\n");
        status = 2;
    }
    // the decode of F3 writes each context's values to their place in the pool, the place its own index
    for (unsigned long long i = 0ULL; (status == 0) && (i < pixels_max); i += 1ULL)
    {
        walk->identity[i] = i;
    }
    EngineIngestTools tools;
    for (unsigned int codec = 0u; codec < ENGINE_CODECS; codec += 1u)
    {
        tools.decode[codec] = 0;
    }
    tools.decode[ENGINE_CODEC_RAW] = exact_dicom_raw;
    tools.decode[ENGINE_CODEC_DEFLATE] = inflate_raw_decode;
    tools.read = exact_dicom_read;
    tools.size = exact_dicom_size;
    tools.each = 0;
    ExactDicomTotals totals = {{0ULL, 0ULL}, {0ULL, 0ULL}, 0ULL, 0ULL, 0ULL, 0ULL, {0ULL, 0ULL}, 0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, 0ULL,         0ULL, 0ULL,
                               0ULL,         0ULL,         0ULL, 0ULL, 0ULL, 0ULL, {0ULL},       0ULL};
    unsigned long long series = 0ULL;
    unsigned long long failed = 0ULL;
    if (status == 0)
    {
        list[list_bytes] = '\0';
        exact_frames_say("series\tslices\trows\tcolumns\tsign\traw bytes\tF1\tF1 counts\tF2 by level\tF2 counts"
                         "\theads\tcode bits\tcode bytes\tkcr bytes\tF3 kcr contexts\tF3 counts\tF3 heads"
                         "\tF3 code bits\tF3 code bytes\tkcr steps\tkcr mantissas\tkcr even bits\tkcr signs"
                         "\tkcr even bits in contexts\tkcr sign decisions\tcarried steps\tcarried mantissas"
                         "\tcarried signs\tvolume kcr bytes\tvolume steps\tvolume mantissas\tvolume even bits"
                         "\tvolume signs\tsteps by bucket and lengths"
                         "\tsteps by lengths\tsteps by bucket and parent\tsteps by lengths and parent"
                         "\tsteps by second\tmantissas by bucket\tmantissas by lengths\tmantissas by parent\n");
    }
    // a series that fails names its error and counts, and the rest still run: the totals hold the series that passed
    for (unsigned long long at = 0ULL; (status == 0) && (at < list_bytes);)
    {
        unsigned long long end = at;
        while ((end < list_bytes) && (list[end] != '\n'))
        {
            end += 1ULL;
        }
        list[end] = '\0';
        if (end > at)
        {
            if (exact_dicom_series(&tools, argv[2], &list[at], &work, &totals) == 0)
            {
                series += 1ULL;
            }
            else
            {
                failed += 1ULL;
            }
        }
        at = end + 1ULL;
    }
    if (status == 0)
    {
        status = (failed == 0ULL) ? 0 : 1;
        exact_frames_say("failed\t");
        exact_frames_number(failed);
        exact_frames_say("\ntotal\t");
        exact_frames_number(series);
        exact_frames_say("\t\t\t\t");
        exact_frames_number(totals.raw);
        exact_dicom_columns(&totals);
    }
    exact_counts_close(work.arith.counts);
    exact_arith_close(work.arith.arith);
    if (walk != 0)
    {
        platform_cell_released(walk->pool, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->identity, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->order, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->turn_at, EXACT_FRAMES_PLACE);
        platform_cell_released(walk->context, EXACT_FRAMES_PLACE);
        platform_cell_released(walk, EXACT_FRAMES_PLACE);
    }
    if (work.tokens != 0)
    {
        platform_cell_released(work.tokens->candidate_ones, EXACT_FRAMES_PLACE);
        platform_cell_released(work.tokens->candidate_decisions, EXACT_FRAMES_PLACE);
    }
    platform_cell_released(work.tokens, EXACT_FRAMES_PLACE);
    platform_cell_released(work.model, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.decoded, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.histogram, EXACT_FRAMES_PLACE);
    platform_cell_released(work.arith.symbols, EXACT_FRAMES_PLACE);
    platform_cell_released(work.bytes, EXACT_FRAMES_PLACE);
    platform_cell_released(work.index, EXACT_FRAMES_PLACE);
    platform_cell_released(work.line, EXACT_FRAMES_PLACE);
    platform_cell_released(work.original, EXACT_FRAMES_PLACE);
    platform_cell_released(work.values, EXACT_FRAMES_PLACE);
    platform_cell_released(work.volume, EXACT_FRAMES_PLACE);
    platform_cell_released(list, EXACT_FRAMES_PLACE);
    return status;
}
