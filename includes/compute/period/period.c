// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// period.c: the lattice, the fundamental, the null axis, selection, the read and the printed lines. Each body gives the
// count of a pass and the shuffle of a line (period_device.cu, period_host.c)
#include "memoria_operor/memoria_operor.h"
#include "period_internal.h"

static PeriodWide period_wide_product(unsigned long long left, unsigned long long right)
{
    const unsigned long long left_low = left & PERIOD_LOW_HALF;
    const unsigned long long left_high = left >> 32u;
    const unsigned long long right_low = right & PERIOD_LOW_HALF;
    const unsigned long long right_high = right >> 32u;
    const unsigned long long low_low = left_low * right_low;
    const unsigned long long high_low = left_high * right_low;
    const unsigned long long low_high = left_low * right_high;
    const unsigned long long middle = (low_low >> 32u) + (high_low & PERIOD_LOW_HALF) + (low_high & PERIOD_LOW_HALF);
    PeriodWide product;
    product.low = (middle << 32u) | (low_low & PERIOD_LOW_HALF);
    product.high = (left_high * right_high) + (high_low >> 32u) + (low_high >> 32u) + (middle >> 32u);
    return product;
}

static int period_wide_order(PeriodWide one, PeriodWide other)
{
    if (one.high != other.high)
    {
        return (one.high > other.high) ? 1 : -1;
    }
    if (one.low != other.low)
    {
        return (one.low > other.low) ? 1 : -1;
    }
    return 0;
}

static int period_margin_order(const PeriodMargin *one, const PeriodMargin *other)
{
    return period_wide_order(period_wide_product(one->numerator, other->denominator),
                             period_wide_product(other->numerator, one->denominator));
}

int period_margin_compare(const void *one, const void *other)
{
    return period_margin_order((const PeriodMargin *)one, (const PeriodMargin *)other);
}

static unsigned long long period_mix(unsigned long long word)
{
    unsigned long long mixed = word + 0x9E3779B97F4A7C15ULL;
    mixed = (mixed ^ (mixed >> 30u)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27u)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31u);
}

void period_shuffle_fill(PeriodShuffle *shuffle, const EngineSignum *content, unsigned long long counter)
{
    unsigned long long words[PERIOD_SEED_WORDS];
    for (unsigned int word = 0u; word < PERIOD_SEED_WORDS; word += 1u)
    {
        unsigned long long word_value = 0ULL;
        for (unsigned int byte = 0u; byte < 8u; byte += 1u)
        {
            word_value |= (unsigned long long)content->bytes[(word * 8u) + byte] << (8u * byte);
        }
        words[word] = word_value;
    }
    for (unsigned int round = 0u; round < PERIOD_ROUNDS; round += 1u)
    {
        const unsigned long long mixed =
            period_mix(words[round % PERIOD_SEED_WORDS] ^ period_mix((counter * PERIOD_ROUNDS) + round));
        // the key is the low 32 bits of the mixed word
        shuffle->keys[round] = (unsigned int)(mixed & PERIOD_LOW_HALF);
    }
}

static unsigned long long period_beside(const unsigned long long *same, unsigned long long lag)
{
    const unsigned long long before = same[lag - 2ULL];
    const unsigned long long after = same[lag];
    return (before > after) ? before : after;
}

static int period_peak(const unsigned long long *same, unsigned long long candidate, PeriodPeak *peak)
{
    const unsigned long long at = same[candidate - 1ULL];
    const unsigned long long beside = period_beside(same, candidate);
    const unsigned long long doubled = same[(2ULL * candidate) - 1ULL];
    const unsigned long long beside_double = period_beside(same, 2ULL * candidate);
    if ((at <= beside) || (doubled <= beside_double))
    {
        return 0;
    }
    const unsigned long long rise = at - beside;
    const unsigned long long rise_double = doubled - beside_double;
    peak->candidate = candidate;
    peak->at = at;
    peak->beside = beside;
    peak->doubled = doubled;
    peak->beside_double = beside_double;
    peak->height = (rise < rise_double) ? rise : rise_double;
    return 1;
}

static void period_axis_set(PeriodAxis *axis, const PeriodPeak *peak)
{
    axis->candidate = peak->candidate;
    axis->agreement_at_candidate = peak->at;
    axis->agreement_beside_candidate = peak->beside;
    axis->agreement_at_double = peak->doubled;
    axis->agreement_beside_double = peak->beside_double;
    axis->margin.numerator = peak->height;
    axis->margin.denominator = axis->pairs_per_lag;
}

// The strongest peak (the largest height, the smallest period on a tie): the display candidate when
// no peak clears the null band.
void period_strongest(const unsigned long long *same, PeriodAxis *axis)
{
    const unsigned long long lags = axis->lags;
    for (unsigned long long candidate = 2ULL; ((2ULL * candidate) + 1ULL) <= lags; candidate += 1ULL)
    {
        PeriodPeak peak;
        if ((period_peak(same, candidate, &peak) != 0) &&
            ((axis->candidate == 0ULL) || (peak.height > axis->margin.numerator)))
        {
            period_axis_set(axis, &peak);
        }
    }
}

// The fundamental: the smallest candidate whose peak clears the null band top. It answers both the
// harmonic (a period P also peaks at 2P, 3P, whose heights match P's. The strongest rule picked a
// multiple) and, with the per-axis null, the axis that carries no period (A12).
int period_fundamental(const unsigned long long *same, const PeriodMargin *top, PeriodAxis *axis)
{
    const unsigned long long lags = axis->lags;
    int found = 0;
    for (unsigned long long candidate = 2ULL; (found == 0) && (((2ULL * candidate) + 1ULL) <= lags); candidate += 1ULL)
    {
        PeriodPeak peak;
        if (period_peak(same, candidate, &peak) != 0)
        {
            const PeriodMargin here = {peak.height, axis->pairs_per_lag};
            if (period_margin_order(&here, top) > 0)
            {
                period_axis_set(axis, &peak);
                found = 1;
            }
        }
    }
    return found;
}

unsigned long long period_agreement_entries(unsigned int rank, const unsigned long long *extent)
{
    unsigned long long entries = 0ULL;
    for (unsigned int axis = 0u; (extent != EMBED_NULL) && (axis < rank) && (axis < ENGINE_ARRAY_RANK); axis += 1u)
    {
        entries += extent[axis] / 2ULL;
    }
    return entries;
}

int period_lattice_fill(const PeriodRequest *request, PeriodLattice *lattice, unsigned long long *voxels)
{
    EngineError *const error = request->error;
    const unsigned int rank = request->rank;
    if (!PERIOD_CHECK((rank >= 1u) && (rank <= ENGINE_ARRAY_RANK), &request->rank, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    unsigned long long count = 1ULL;
    int ok = 1;
    for (unsigned int axis = 0u; (ok != 0) && (axis < rank); axis += 1u)
    {
        const unsigned long long extent = request->extent[axis];
        ok = PERIOD_CHECK((extent >= 1ULL) && (extent <= (PERIOD_VOXELS_MAX / count)), &request->extent[axis], error,
                          ENGINE_ERROR_REQUEST);
        count *= (ok != 0) ? extent : 1ULL;
    }
    if (ok == 0)
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = lattice, .bytes = EMBED_SIZEOF(*lattice), .val = 0);
    lattice->rank = rank;
    unsigned long long stride = 1ULL;
    for (unsigned int axis = rank; axis > 0u; axis -= 1u)
    {
        const unsigned long long extent = request->extent[axis - 1u];
        const unsigned long long lags = extent / 2ULL;
        // every count here is at max the voxel count, which the request bounds below 2^32. Each narrows exactly
        lattice->extent[axis - 1u] = (unsigned int)extent;
        lattice->stride[axis - 1u] = (unsigned int)stride;
        lattice->usable[axis - 1u] = (unsigned int)(extent - lags);
        lattice->pairs[axis - 1u] = (unsigned int)((extent - lags) * (count / extent));
        stride *= extent;
    }
    unsigned long long first = 0ULL;
    for (unsigned int axis = 0u; axis < rank; axis += 1u)
    {
        lattice->first[axis] = first;
        first += request->extent[axis] / 2ULL;
    }
    lattice->lag_total = first;
    lattice->voxels = count;
    *voxels = count;
    return 1;
}

int period_request_valid(const PeriodRequest *request, unsigned long long entries)
{
    EngineError *const error = request->error;
    const unsigned long long band_needed = request->draws * request->rank;
    const int drawn = (request->null_top == EMBED_NULL)
                          ? ((request->draws >= 1ULL) && (request->draws <= (PERIOD_VOXELS_MAX / ENGINE_ARRAY_RANK)))
                          : (request->draws == 0ULL);
    return PERIOD_CHECK(drawn, &request->draws, error, ENGINE_ERROR_REQUEST) &&
           PERIOD_CHECK((request->agreement == EMBED_NULL) || (request->agreement_capacity >= entries),
                        &request->agreement_capacity, error, ENGINE_ERROR_REQUEST) &&
           PERIOD_CHECK((request->band == EMBED_NULL) || (request->band_capacity >= band_needed),
                        &request->band_capacity, error, ENGINE_ERROR_REQUEST);
}

void period_axis_open(const PeriodLattice *lattice, unsigned int axis, PeriodAxis *result)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = result, .bytes = EMBED_SIZEOF(*result), .val = 0);
    result->extent = lattice->extent[axis];
    result->lags = lattice->extent[axis] / 2u;
    result->pairs_per_lag = lattice->pairs[axis];
}

// The one axis's null: shuffle each line along the axis, count agreement, and read the strongest peak
// the shuffle reaches. That best height is one draw of the band.
static int period_null_axis(const PeriodRequest *request, const PeriodLattice *lattice, unsigned long long counter,
                            unsigned int axis, PeriodPass *shuffled_pass, const unsigned int *histogram,
                            PeriodMargin *height, EngineError *error)
{
    PeriodShuffle shuffle;
    period_shuffle_fill(&shuffle, &request->content, counter);
    shuffled_pass->lanes = period_shuffled_lanes();
    // the count takes only this axis's lags, and the code reads the strongest peak from them alone
    const unsigned long long begin = lattice->first[axis];
    const unsigned long long end = begin + (lattice->extent[axis] / 2u);
    const int ok = period_shuffled(request, lattice, &shuffle, axis, error) &&
                   period_count(shuffled_pass, lattice, begin, end, error) &&
                   PERIOD_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = histogram, .other = shuffled_pass->histogram,
                                           .bytes = PERIOD_VALUES * EMBED_SIZEOF(unsigned int)) == 0,
                                shuffled_pass->histogram, error, ENGINE_ERROR_LOGIC);
    if (ok != 0)
    {
        PeriodAxis drawn;
        period_axis_open(lattice, axis, &drawn);
        period_strongest(&shuffled_pass->agreement[lattice->first[axis]], &drawn);
        height->numerator = (drawn.candidate != 0ULL) ? drawn.margin.numerator : 0ULL;
        height->denominator = drawn.pairs_per_lag;
    }
    return ok;
}

// The period is the smallest candidate whose height clears the band top. An empty band, or a given
// top of zero, lets any peak through. The smallest peak wins; when nothing clears, the period is
// zero and the display candidate is the strongest peak.
void period_select(const unsigned long long *same, const PeriodLattice *lattice, unsigned int axis, PeriodMargin *band,
                   unsigned long long count, const PeriodMargin *given_top, PeriodAxis *result)
{
    period_axis_open(lattice, axis, result);
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room = platform_cell_taken((unsigned long long)((embed_word)count) *
                                                        (unsigned long long)(EMBED_SIZEOF(PeriodMargin)),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = band, .bytes = EMBED_SIZEOF(PeriodMargin), .scratch = sort_room,
                         .count = (embed_word)count, .order = period_margin_compare);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    result->band_count = count;
    PeriodMargin top = {0ULL, result->pairs_per_lag};
    if (count != 0ULL)
    {
        result->band_bottom = band[0];
        result->band_top = band[count - 1ULL];
        top = band[count - 1ULL];
    }
    if (given_top != EMBED_NULL)
    {
        result->band_bottom = *given_top;
        result->band_top = *given_top;
        top = *given_top;
    }
    if (period_fundamental(same, &top, result) != 0)
    {
        result->period = result->candidate;
    }
    else
    {
        period_strongest(same, result);
        result->period = 0ULL;
    }
}

long period_read(const PeriodRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return PERIOD_ERROR;
    }
    EngineError *const error = request->error;
    if (!PERIOD_CHECK((request->lanes != EMBED_NULL) && (request->measurement != EMBED_NULL), request, error,
                      ENGINE_ERROR_REQUEST))
    {
        return PERIOD_ERROR;
    }
    PeriodLattice lattice;
    unsigned long long voxels = 0ULL;
    if (period_lattice_fill(request, &lattice, &voxels) == 0)
    {
        return PERIOD_ERROR;
    }
    const unsigned long long entries = lattice.lag_total;
    if (period_request_valid(request, entries) == 0)
    {
        return PERIOD_ERROR;
    }
    const unsigned int columns = period_columns(&lattice, error);
    if (columns == 0u)
    {
        return PERIOD_ERROR;
    }
    const unsigned long long draws = request->draws;
    const embed_word agreement_entries = (embed_word)((entries != 0ULL) ? entries : 1ULL);
    unsigned int *const histogram =
        (unsigned int *)platform_cell_taken((unsigned long long)(PERIOD_VALUES * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const shuffled_histogram =
        (unsigned int *)platform_cell_taken((unsigned long long)(PERIOD_VALUES * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const agreement = (unsigned long long *)platform_cell_cleared(
        (unsigned long long)(agreement_entries), (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const shuffled_agreement = (unsigned long long *)platform_cell_cleared(
        (unsigned long long)(agreement_entries), (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word band_count = (embed_word)((draws != 0ULL) ? (draws * lattice.rank) : 1ULL);
    PeriodMargin *const bands = (PeriodMargin *)platform_cell_cleared(
        (unsigned long long)(band_count), (unsigned long long)(EMBED_SIZEOF(PeriodMargin)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long band_counts[ENGINE_ARRAY_RANK] = {0ULL};
    int ok = PERIOD_CHECK((histogram != EMBED_NULL) && (shuffled_histogram != EMBED_NULL) &&
                              (agreement != EMBED_NULL) && (shuffled_agreement != EMBED_NULL) && (bands != EMBED_NULL),
                          request, error, ENGINE_ERROR_RESOURCE) &&
             period_reserve(voxels, agreement_entries, error);
    const PeriodPass pass = {request->lanes, voxels, columns, histogram, agreement, agreement_entries};
    ok = ok && period_count(&pass, &lattice, 0ULL, lattice.lag_total, error);
    unsigned long long collisions = 0ULL;
    if (ok != 0)
    {
        unsigned long long counted = 0ULL;
        for (unsigned int value = 0u; value < PERIOD_VALUES; value += 1u)
        {
            counted += histogram[value];
            collisions += (unsigned long long)histogram[value] * histogram[value];
        }
        ok = PERIOD_CHECK(counted == voxels, histogram, error, ENGINE_ERROR_LOGIC);
    }
    PeriodMeasurement *const measurement = request->measurement;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = measurement, .bytes = EMBED_SIZEOF(*measurement), .val = 0);
    measurement->rank = lattice.rank;
    measurement->voxels = voxels;
    measurement->collisions = collisions;
    measurement->draws = draws;
    PeriodPass shuffled_pass = {EMBED_NULL, voxels, columns, shuffled_histogram, shuffled_agreement, agreement_entries};
    for (unsigned long long draw = 0ULL; (ok != 0) && (voxels >= 2ULL) && (draw < draws); draw += 1ULL)
    {
        for (unsigned int axis = 0u; (ok != 0) && (axis < lattice.rank); axis += 1u)
        {
            PeriodMargin height;
            ok = period_null_axis(request, &lattice, (draw * lattice.rank) + axis, axis, &shuffled_pass, histogram,
                                  &height, error);
            if ((ok != 0) && (height.numerator != 0ULL))
            {
                bands[(axis * draws) + band_counts[axis]] = height;
                band_counts[axis] += 1ULL;
            }
        }
    }
    for (unsigned int axis = 0u; (ok != 0) && (axis < lattice.rank); axis += 1u)
    {
        period_select(&agreement[lattice.first[axis]], &lattice, axis, &bands[axis * draws], band_counts[axis],
                      (request->null_top != EMBED_NULL) ? &request->null_top[axis] : EMBED_NULL,
                      &measurement->axis[axis]);
    }
    if ((ok != 0) && (request->agreement != EMBED_NULL) && (entries != 0ULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->agreement, .src = agreement,
                   .bytes = (embed_word)entries * EMBED_SIZEOF(unsigned long long));
    }
    if ((ok != 0) && (request->band != EMBED_NULL))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request->band, .src = bands,
                   .bytes = (embed_word)(draws * lattice.rank) * EMBED_SIZEOF(PeriodMargin));
    }
    platform_cell_released(histogram, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(shuffled_histogram, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(agreement, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(shuffled_agreement, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(bands, (unsigned int)platform_place_g_engine_owner);
    return (ok != 0) ? 0L : PERIOD_ERROR;
}

long period_draw(const PeriodRequest *request, unsigned long long draw, PeriodMargin *heights)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return PERIOD_ERROR;
    }
    EngineError *const error = request->error;
    if (!PERIOD_CHECK((request->lanes != EMBED_NULL) && (heights != EMBED_NULL), request, error, ENGINE_ERROR_REQUEST))
    {
        return PERIOD_ERROR;
    }
    PeriodLattice lattice;
    unsigned long long voxels = 0ULL;
    if (period_lattice_fill(request, &lattice, &voxels) == 0)
    {
        return PERIOD_ERROR;
    }
    const unsigned int columns = period_columns(&lattice, error);
    if (columns == 0u)
    {
        return PERIOD_ERROR;
    }
    const unsigned long long entries = lattice.lag_total;
    const embed_word agreement_entries = (embed_word)((entries != 0ULL) ? entries : 1ULL);
    unsigned int *const histogram =
        (unsigned int *)platform_cell_taken((unsigned long long)(PERIOD_VALUES * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const shuffled_histogram =
        (unsigned int *)platform_cell_taken((unsigned long long)(PERIOD_VALUES * EMBED_SIZEOF(unsigned int)),
                                            (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const shuffled_agreement = (unsigned long long *)platform_cell_cleared(
        (unsigned long long)(agreement_entries), (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
        (unsigned int)platform_place_g_engine_owner, PLATFORM_TIER_TEMPORARY);
    int ok = PERIOD_CHECK((histogram != EMBED_NULL) && (shuffled_histogram != EMBED_NULL) &&
                              (shuffled_agreement != EMBED_NULL),
                          request, error, ENGINE_ERROR_RESOURCE) &&
             period_reserve(voxels, agreement_entries, error);
    const PeriodPass pass = {request->lanes, voxels, columns, histogram, shuffled_agreement, agreement_entries};
    PeriodPass shuffled_pass = {EMBED_NULL, voxels, columns, shuffled_histogram, shuffled_agreement, agreement_entries};
    ok = ok && period_count(&pass, &lattice, 0ULL, 0ULL, error);
    for (unsigned int axis = 0u; (ok != 0) && (axis < lattice.rank); axis += 1u)
    {
        PeriodAxis open;
        period_axis_open(&lattice, axis, &open);
        heights[axis].numerator = 0ULL;
        heights[axis].denominator = open.pairs_per_lag;
        if (voxels >= 2ULL)
        {
            ok = period_null_axis(request, &lattice, (draw * lattice.rank) + axis, axis, &shuffled_pass, histogram,
                                  &heights[axis], error);
        }
    }
    platform_cell_released(histogram, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(shuffled_histogram, (unsigned int)platform_place_g_engine_owner);
    platform_cell_released(shuffled_agreement, (unsigned int)platform_place_g_engine_owner);
    return (ok != 0) ? 0L : PERIOD_ERROR;
}

static void period_margin_text(VerbaLinea *line, const PeriodMargin *margin)
{
    mmgr_line_decimal(line, margin->numerator, 1u);
    mmgr_line_ch(line, '/');
    mmgr_line_decimal(line, margin->denominator, 1u);
}

int period_print(const PeriodMeasurement *measurement, VerbaLinea *out)
{
    if ((measurement == EMBED_NULL) || (out == EMBED_NULL))
    {
        return 0;
    }
    VerbaLinea line;
    line.capacity = PERIOD_ROW_TEXT * ((unsigned long long)measurement->rank + 1ULL);
    line.out =
        (char *)platform_cell_taken((embed_word)line.capacity, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    line.at = 0ULL;
    if (line.out == EMBED_NULL)
    {
        return 0;
    }
    mmgr_line_put(&line, "  period over ");
    mmgr_line_decimal(&line, measurement->voxels, 1u);
    mmgr_line_put(&line, " voxels, ");
    mmgr_line_decimal(&line, measurement->collisions, 1u);
    mmgr_line_put(&line, " colliding pairs, a null band of ");
    mmgr_line_decimal(&line, measurement->draws, 1u);
    mmgr_line_put(&line, " shuffles\n");
    for (unsigned int axis = 0u; axis < measurement->rank; axis += 1u)
    {
        const PeriodAxis *const result = &measurement->axis[axis];
        mmgr_line_put(&line, "    axis ");
        mmgr_line_decimal(&line, axis, 1u);
        mmgr_line_put(&line, ": extent ");
        mmgr_line_decimal(&line, result->extent, 1u);
        mmgr_line_put(&line, ", lags 1 to ");
        mmgr_line_decimal(&line, result->lags, 1u);
        mmgr_line_put(&line, " over ");
        mmgr_line_decimal(&line, result->pairs_per_lag, 1u);
        mmgr_line_put(&line, " pairs each; period ");
        mmgr_line_decimal(&line, result->period, 1u);
        mmgr_line_put(&line, " (candidate ");
        mmgr_line_decimal(&line, result->candidate, 1u);
        mmgr_line_put(&line, ", agreeing ");
        mmgr_line_decimal(&line, result->agreement_at_candidate, 1u);
        mmgr_line_put(&line, " against ");
        mmgr_line_decimal(&line, result->agreement_beside_candidate, 1u);
        mmgr_line_put(&line, " beside it, ");
        mmgr_line_decimal(&line, result->agreement_at_double, 1u);
        mmgr_line_put(&line, " against ");
        mmgr_line_decimal(&line, result->agreement_beside_double, 1u);
        mmgr_line_put(&line, " beside twice it; height ");
        period_margin_text(&line, &result->margin);
        mmgr_line_put(&line, "; ");
        mmgr_line_decimal(&line, result->band_count, 1u);
        mmgr_line_put(&line, " shuffles reached a peak");
        if (result->band_count != 0ULL)
        {
            mmgr_line_put(&line, ", from ");
            period_margin_text(&line, &result->band_bottom);
            mmgr_line_put(&line, " to ");
            period_margin_text(&line, &result->band_top);
        }
        mmgr_line_put(&line, ")\n");
    }
    const int written = (mmgr_line_ok(&line) && (mmgr_line_put_n(out, line.out, mmgr_line_finish(&line)) == line.at));
    platform_cell_released(line.out, platform_place_g_program_owner);
    return written;
}
