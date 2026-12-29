// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// shift_agreement_run.cu: the axis, volumes and the run
#include "platform/platform.h"
#include "platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "shift_agreement_internal.h"

static int agreement_axis(unsigned int *values, AgreementLayout layout, unsigned int axis, int inverse)
{
    const unsigned int length = layout.padded[axis];
    if (length < 2u)
    {
        return 1;
    }
    const unsigned int stride = layout.padded_strides[axis];
    const unsigned int blocks = (layout.total + SHIFT_AGREEMENT_BLOCK - 1u) / SHIFT_AGREEMENT_BLOCK;
    const AxisTables *const tables = axis_tables(length);
    int ok = (tables != EMBED_NULL) ? 1 : 0;
    unsigned int logarithm = 0u;
    while ((1u << logarithm) < length)
    {
        logarithm += 1u;
    }
    if (inverse == 0)
    {
        for (unsigned int level = 0u; (ok != 0) && (level < logarithm); level += 2u)
        {
            const unsigned int levels = ((level + 1u) < logarithm) ? 2u : 1u;
            PLATFORM_DEVICE_LAUNCH(forward_kernel, blocks, SHIFT_AGREEMENT_BLOCK, 0u, values, tables->roots[0], level,
                                   levels, length, stride, layout.total);
            ok = agreement_launched();
        }
        return ok;
    }
    unsigned int remaining = logarithm;
    while ((ok != 0) && (remaining > 0u))
    {
        const unsigned int levels = (((remaining % 2u) == 1u) && (remaining == logarithm)) ? 1u : 2u;
        const unsigned int level = remaining - levels;
        PLATFORM_DEVICE_LAUNCH(inverse_kernel, blocks, SHIFT_AGREEMENT_BLOCK, 0u, values, tables->roots[1], level,
                               levels, length, stride, layout.total);
        ok = agreement_launched();
        remaining = level;
    }
    return ok;
}

// The layout for `axes` extents, `weights` EMBED_NULL for none. The layout pads each axis to the power of two at or
// above 2e - 1. That is the length that a cyclic transform needs to hold every lag without wrap. The answer is 0 for
// extents that the run errors. Those are an extent of 0 or past half the longest axis, a voxel count at the prime or
// past it, or a padded total past 2^31 - 1.
static int agreement_layout(unsigned int axes, const unsigned int *extents, const unsigned int *weights,
                            AgreementLayout *layout)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = layout, .bytes = EMBED_SIZEOF(*layout), .val = 0);
    layout->axes = axes;
    unsigned long long voxels = 1ULL;
    unsigned long long padded_total = 1ULL;
    for (unsigned int axis = 0u; axis < axes; axis += 1u)
    {
        if ((extents[axis] == 0u) || (extents[axis] > (SHIFT_AGREEMENT_LONGEST_AXIS / 2u)))
        {
            return 0;
        }
        layout->extents[axis] = extents[axis];
        layout->weights[axis] = (weights != EMBED_NULL) ? weights[axis] : 0u;
        voxels *= (unsigned long long)extents[axis];
        unsigned long long power = 1ULL;
        while (power < ((2ULL * (unsigned long long)extents[axis]) - 1ULL))
        {
            power <<= 1u;
        }
        // the extent is at max 2^22, and its power at max 2^23
        layout->padded[axis] = (unsigned int)power;
        padded_total *= power;
        if ((voxels >= (unsigned long long)SHIFT_AGREEMENT_PRIME) || (padded_total > 0x7FFFFFFFULL))
        {
            return 0;
        }
    }
    // the voxel count is below the prime, under 2^30, and the padded total at max 2^31 - 1
    layout->voxels = (unsigned int)voxels;
    layout->total = (unsigned int)padded_total;
    unsigned int stride = layout->total;
    unsigned int table_offset = 0u;
    for (unsigned int axis = 0u; axis < axes; axis += 1u)
    {
        stride /= layout->padded[axis];
        layout->padded_strides[axis] = stride;
        layout->table_offsets[axis] = table_offset;
        table_offset += layout->padded[axis];
    }
    return 1;
}

#define SHIFT_AGREEMENT_NONE_CACHED SHIFT_AGREEMENT_VOLUMES

static VolumesResident s_volumes_resident;

#define SHIFT_AGREEMENT_SLICES (2u + SHIFT_AGREEMENT_VOLUMES)

// The bytes of the cells for `total` padded elements and `words` bit words: the before and after words, then the four
// volumes. Each is a cell with its header and its owner word
static unsigned long long volumes_bytes(embed_word total, embed_word words)
{
    const unsigned long long bytes[SHIFT_AGREEMENT_SLICES] = {
        (unsigned long long)words * EMBED_SIZEOF(unsigned long long),
        (unsigned long long)words * EMBED_SIZEOF(unsigned long long),
        (unsigned long long)total * EMBED_SIZEOF(unsigned int),
        (unsigned long long)total * EMBED_SIZEOF(unsigned int),
        (unsigned long long)total * EMBED_SIZEOF(unsigned int),
        (unsigned long long)total * EMBED_SIZEOF(unsigned int)};
    unsigned long long sum = 0ULL;
    for (unsigned int at = 0u; at < SHIFT_AGREEMENT_SLICES; at += 1u)
    {
        sum += platform_cell_bytes(bytes[at]);
    }
    return sum;
}

// the six cells of the volumes given back to the pool of the device, the newest first, and the record empty
static void release_volumes(VolumesResident *resident)
{
    for (unsigned int at = SHIFT_AGREEMENT_VOLUMES; at > 0u; at -= 1u)
    {
        agreement_cell_given((void **)&resident->volumes[at - 1u]);
    }
    agreement_cell_given((void **)&resident->after);
    agreement_cell_given((void **)&resident->before);
    platform_cell_released(resident->cached_words, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    resident->cached = SHIFT_AGREEMENT_NONE_CACHED;
}

static int reserve_volumes(embed_word total, embed_word words)
{
    VolumesResident *const resident = &s_volumes_resident;
    if ((resident->total == total) && (resident->words == words) && (total != 0u))
    {
        return 1;
    }
    release_volumes(resident);
    // the words and the volumes, persistent cells of the pool of the device until the next size of the run
    const unsigned long long word_bytes = (unsigned long long)words * EMBED_SIZEOF(unsigned long long);
    const unsigned long long volume_bytes = (unsigned long long)total * EMBED_SIZEOF(unsigned int);
    int ok = agreement_cell_taken((void **)&resident->before, word_bytes) &&
             agreement_cell_taken((void **)&resident->after, word_bytes);
    for (unsigned int at = 0u; (ok != 0) && (at < SHIFT_AGREEMENT_VOLUMES); at += 1u)
    {
        ok = agreement_cell_taken((void **)&resident->volumes[at], volume_bytes);
    }
    // The cached words last past this call until release_volumes. No call below the caller holds that life: the
    // persistent tier
    resident->cached_words = (unsigned long long *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ok = ok && (resident->cached_words != EMBED_NULL);
    if (ok == 0)
    {
        release_volumes(resident);
        return 0;
    }
    resident->total = total;
    resident->words = words;
    return 1;
}

static NegationResident s_negation_resident;

static int reserve_negation(const AgreementLayout *layout)
{
    NegationResident *const resident = &s_negation_resident;
    if ((resident->negation != EMBED_NULL) && (resident->axes == layout->axes) &&
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->padded, .other = layout->padded,
                    .bytes = EMBED_SIZEOF(resident->padded)) == 0))
    {
        return 1;
    }
    s_volumes_resident.cached = SHIFT_AGREEMENT_NONE_CACHED;
    agreement_cell_given((void **)&resident->negation);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
    embed_word entries = 0u;
    for (unsigned int axis = 0u; axis < layout->axes; axis += 1u)
    {
        entries += (embed_word)layout->padded[axis];
    }
    unsigned int *const host = (unsigned int *)platform_cell_taken(
        (entries + 1u) * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (host != EMBED_NULL) ? 1 : 0;
    for (unsigned int axis = 0u; (ok != 0) && (axis < layout->axes); axis += 1u)
    {
        if (layout->padded[axis] < 2u)
        {
            host[layout->table_offsets[axis]] = 0u;
            continue;
        }
        const AxisTables *const tables = axis_tables(layout->padded[axis]);
        ok = (tables != EMBED_NULL) ? 1 : 0;
        if (ok != 0)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &host[layout->table_offsets[axis]], .src = tables->negation,
                       .bytes = (embed_word)layout->padded[axis] * EMBED_SIZEOF(unsigned int));
        }
    }
    ok = ok &&
         agreement_cell_taken((void **)&resident->negation,
                              ((unsigned long long)entries + 1ULL) * EMBED_SIZEOF(unsigned int)) &&
         tessera_job_crossed_into(resident->negation, host, (unsigned long long)entries * EMBED_SIZEOF(unsigned int));
    platform_cell_released(host, platform_place_g_program_owner);
    if (ok == 0)
    {
        agreement_cell_given((void **)&resident->negation);
        EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
        return 0;
    }
    resident->axes = layout->axes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->padded, .src = layout->padded,
               .bytes = EMBED_SIZEOF(resident->padded));
    return 1;
}

extern "C" unsigned long long shift_agreement_reserve_bytes(unsigned int axes, const unsigned int *extents)
{
    AgreementLayout layout;
    if ((extents == EMBED_NULL) || (axes == 0u) || (axes > SHIFT_AGREEMENT_AXES) ||
        (agreement_layout(axes, extents, EMBED_NULL, &layout) == 0))
    {
        return 0ULL;
    }
    const unsigned long long volumes = volumes_bytes((embed_word)layout.total, ((embed_word)layout.voxels + 63u) / 64u);
    // The tables are cells beside the volumes. They are the two root tables of each distinct length, and the negation
    // table, one entry past every padded coordinate
    unsigned long long tables = 0ULL;
    unsigned long long entries = 1ULL;
    for (unsigned int axis = 0u; axis < axes; axis += 1u)
    {
        entries += layout.padded[axis];
        unsigned int earlier = 0u;
        while ((earlier < axis) && (layout.padded[earlier] != layout.padded[axis]))
        {
            earlier += 1u;
        }
        tables +=
            ((earlier == axis) && (layout.padded[axis] >= 2u))
                ? (2ULL * platform_cell_bytes((unsigned long long)layout.padded[axis] * EMBED_SIZEOF(unsigned int)))
                : 0ULL;
    }
    return volumes + tables + platform_cell_bytes(entries * EMBED_SIZEOF(unsigned int));
}

extern "C" void shift_agreement_release(void)
{
    release_volumes(&s_volumes_resident);
}

extern "C" long shift_agreement_run(ShiftAgreementRequest *args)
{
    if (args == EMBED_NULL)
    {
        return SHIFT_AGREEMENT_ERROR;
    }
    AgreementLayout layout;
    const int valid = (args->before != EMBED_NULL) && (args->after != EMBED_NULL) && (args->axes != 0u) &&
                      (args->axes <= SHIFT_AGREEMENT_AXES) &&
                      (agreement_layout(args->axes, args->extents, args->weights, &layout) != 0);
    int devices = 0;
    if (!AGREEMENT_CHECK(valid, args, args->error, ENGINE_ERROR_REQUEST) ||
        !AGREEMENT_CHECK(platform_device_counted(&devices) && (devices >= 1), args, args->error, ENGINE_ERROR_RESOURCE))
    {
        return SHIFT_AGREEMENT_ERROR;
    }

    const embed_word total = (embed_word)layout.total;
    const embed_word words = ((embed_word)layout.voxels + 63u) / 64u;
    unsigned int *const host_counts =
        (args->counts != EMBED_NULL)
            ? (unsigned int *)platform_cell_taken(total * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner,
                                                  PLATFORM_TIER_TEMPORARY)
            : EMBED_NULL;
    int ok = ((args->counts == EMBED_NULL) || (host_counts != EMBED_NULL)) ? 1 : 0;
    ok = ok && reserve_volumes(total, words) && reserve_negation(&layout);
    ok = AGREEMENT_CHECK(ok, args, args->error, ENGINE_ERROR_RESOURCE);
    VolumesResident *const resident = &s_volumes_resident;
    unsigned long long *const device_before = resident->before;
    unsigned long long *const device_after = resident->after;
    // the kept transform has its own extents. One padding and one word count cover several extents
    const int reuse = (ok != 0) && (resident->cached != SHIFT_AGREEMENT_NONE_CACHED) &&
                      (resident->cached_axes == layout.axes) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->cached_extents, .other = layout.extents,
                                  .bytes = EMBED_SIZEOF(resident->cached_extents)) == 0) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = resident->cached_words, .other = args->before,
                                  .bytes = words * EMBED_SIZEOF(unsigned long long)) == 0);
    unsigned int *roles[SHIFT_AGREEMENT_VOLUMES - 1u] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    unsigned int filled = 0u;
    for (unsigned int at = 0u; (ok != 0) && (at < SHIFT_AGREEMENT_VOLUMES); at += 1u)
    {
        if (((reuse != 0) && (at == resident->cached)) || (filled == (SHIFT_AGREEMENT_VOLUMES - 1u)))
        {
            continue;
        }
        roles[filled] = resident->volumes[at];
        filled += 1u;
    }
    unsigned int *reflected = roles[0];
    unsigned int *moved = roles[1];
    unsigned int *spare = roles[2];
    const unsigned int blocks = (layout.total + SHIFT_AGREEMENT_BLOCK - 1u) / SHIFT_AGREEMENT_BLOCK;
    const unsigned long long word_bytes = (unsigned long long)words * EMBED_SIZEOF(unsigned long long);
    const unsigned long long volume_bytes = (unsigned long long)total * EMBED_SIZEOF(unsigned int);
    ok = ok && ((reuse != 0) || tessera_job_crossed_into(device_before, args->before, word_bytes));
    ok = ok && tessera_job_crossed_into(device_after, args->after, word_bytes);
    ok = ok && ((reuse != 0) || tessera_job_cleared(reflected, volume_bytes));
    ok = ok && tessera_job_cleared(moved, volume_bytes);
    ok = AGREEMENT_CHECK(ok, args, args->error, ENGINE_ERROR_RESOURCE);
    const unsigned int voxel_blocks = (layout.voxels + SHIFT_AGREEMENT_BLOCK - 1u) / SHIFT_AGREEMENT_BLOCK;
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(scatter_kernel, voxel_blocks, SHIFT_AGREEMENT_BLOCK, 0u, device_before, device_after,
                               (reuse != 0) ? 0u : 1u, layout, reflected, moved);
        ok = AGREEMENT_CHECK(agreement_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    if ((ok != 0) && (reuse != 0))
    {
        PLATFORM_DEVICE_LAUNCH(negate_kernel, blocks, SHIFT_AGREEMENT_BLOCK, 0u, resident->volumes[resident->cached],
                               s_negation_resident.negation, layout, reflected);
        ok = AGREEMENT_CHECK(agreement_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }

    for (unsigned int axis = 0u; (axis < layout.axes) && (ok != 0); axis += 1u)
    {
        ok = (reuse != 0) || (agreement_axis(reflected, layout, axis, 0) != 0);
        ok = AGREEMENT_CHECK(ok && agreement_axis(moved, layout, axis, 0), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(multiply_kernel, blocks, SHIFT_AGREEMENT_BLOCK, 0u, reflected, moved,
                               device_agreement_power(layout.total, SHIFT_AGREEMENT_PRIME - 2u), layout.total);
        ok = AGREEMENT_CHECK(agreement_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    for (unsigned int axis = 0u; (axis < layout.axes) && (ok != 0); axis += 1u)
    {
        ok = AGREEMENT_CHECK(agreement_axis(reflected, layout, axis, 1), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    if ((ok != 0) && (host_counts != EMBED_NULL))
    {
        ok = AGREEMENT_CHECK(tessera_job_crossed_out(host_counts, reflected, volume_bytes), args, args->error,
                             ENGINE_ERROR_RESOURCE);
    }

    if (ok != 0)
    {
        PLATFORM_DEVICE_LAUNCH(choice_kernel, blocks, SHIFT_AGREEMENT_BLOCK, 0u, layout.total, spare);
        ok = AGREEMENT_CHECK(agreement_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    for (unsigned int stride = 1u; (stride < layout.total) && (ok != 0); stride <<= 1u)
    {
        const unsigned int pairs = (layout.total + (2u * stride) - 1u) / (2u * stride);
        const unsigned int pair_blocks = (pairs + SHIFT_AGREEMENT_BLOCK - 1u) / SHIFT_AGREEMENT_BLOCK;
        PLATFORM_DEVICE_LAUNCH(tournament_kernel, pair_blocks, SHIFT_AGREEMENT_BLOCK, 0u, reflected, spare, stride,
                               pairs, layout);
        ok = AGREEMENT_CHECK(agreement_launched(), args, args->error, ENGINE_ERROR_RESOURCE);
    }
    unsigned int winner = 0u;
    unsigned int winner_count = 0u;
    ok = ok && tessera_job_crossed_out(&winner, spare, EMBED_SIZEOF(unsigned int));
    ok = ok && tessera_job_crossed_out(&winner_count, &reflected[winner], EMBED_SIZEOF(unsigned int));
    ok = AGREEMENT_CHECK(ok, args, args->error, ENGINE_ERROR_RESOURCE);

    long answer = SHIFT_AGREEMENT_ERROR;
    if (ok != 0)
    {
        const embed_word best = (embed_word)winner;
        embed_word rest = best;
        for (unsigned int axis = layout.axes; axis > 0u; axis -= 1u)
        {
            const long long coordinate = (long long)(rest % layout.padded[axis - 1u]);
            rest /= layout.padded[axis - 1u];
            args->lag[axis - 1u] = (int)((coordinate < (long long)(layout.padded[axis - 1u] / 2u))
                                             ? coordinate
                                             : (coordinate - (long long)layout.padded[axis - 1u]));
        }
        for (unsigned int axis = 0u; axis < SHIFT_AGREEMENT_AXES; axis += 1u)
        {
            args->padded[axis] = (axis < layout.axes) ? layout.padded[axis] : 0u;
            if (axis >= layout.axes)
            {
                args->lag[axis] = 0;
            }
        }
        args->agreement = winner_count;
        if (args->counts != EMBED_NULL)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = args->counts, .src = host_counts,
                       .bytes = total * EMBED_SIZEOF(unsigned int));
        }
        answer = 0L;
    }
    resident->cached = SHIFT_AGREEMENT_NONE_CACHED;
    for (unsigned int at = 0u; (answer == 0L) && (at < SHIFT_AGREEMENT_VOLUMES); at += 1u)
    {
        if (resident->volumes[at] == moved)
        {
            resident->cached = at;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->cached_words, .src = args->after,
                       .bytes = words * EMBED_SIZEOF(unsigned long long));
            resident->cached_axes = layout.axes;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->cached_extents, .src = layout.extents,
                       .bytes = EMBED_SIZEOF(resident->cached_extents));
        }
    }
    platform_cell_released(host_counts, platform_place_g_program_owner);
    return answer;
}
