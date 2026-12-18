// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_periodic.c: the reader of periodic interference. The period comes from includes/period, through the body that
// the program links. A program with a device reads it on the device, and arto on a host with no device reads it on the
// host. The profile and its depth are walks of the host, along the rows of each frame in the order of memory
#include "noise_periodic.h"
#include "../../period/period.h"
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"

// the axes of the lattice that period reads: the frames, the rows and the columns
#define NOISE_PERIODIC_RANK 3u

static int noise_periodic_empty(const NoiseField *field)
{
    return (field == (const NoiseField *)0) || (field->samples == (unsigned short *)0) || (field->frames == 0u) ||
           (field->rows == 0u) || (field->columns == 0u);
}

// The content that keys the shuffles of the null: a running hash of every 32nd sample, one byte for each start. The
// same field thus draws the same null on each run and on each body
static EngineSignum noise_periodic_content(const unsigned short *samples, unsigned long long count)
{
    EngineSignum content;
    unsigned long long running = 0xCBF29CE484222325ULL;
    for (unsigned int byte = 0u; byte < ENGINE_SIGNUM_BYTES; byte += 1u)
    {
        for (unsigned long long at = byte; at < count; at += ENGINE_SIGNUM_BYTES)
        {
            running = (running ^ samples[at]) * 0x100000001B3ULL;
        }
        // the byte is the top 8 bits of the running hash
        content.bytes[byte] = (unsigned char)(running >> 56u);
    }
    return content;
}

int noise_periods_read(const NoiseField *field, unsigned long long periods[2], EngineError *error)
{
    periods[0] = 0ULL;
    periods[1] = 0ULL;
    if (noise_periodic_empty(field))
    {
        return 0;
    }
    const unsigned long long extent[NOISE_PERIODIC_RANK] = {field->frames, field->rows, field->columns};
    const unsigned long long count = extent[0] * extent[1] * extent[2];
    const unsigned long long entries = period_agreement_entries(NOISE_PERIODIC_RANK, extent);
    // the cells that period keeps come first, then the lanes above them, which go back as the read ends
    const unsigned short *lanes = (const unsigned short *)0;
    int ok = period_reserve(count, entries, error) && period_lanes_crossed(field->samples, count, &lanes, error);
    if (ok != 0)
    {
        PeriodMeasurement measurement;
        PeriodRequest request;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = sizeof(request), .val = 0u);
        request.lanes = lanes;
        request.rank = NOISE_PERIODIC_RANK;
        for (unsigned int axis = 0u; axis < NOISE_PERIODIC_RANK; axis += 1u)
        {
            request.extent[axis] = extent[axis];
        }
        request.draws = NOISE_PERIODIC_DRAWS;
        request.content = noise_periodic_content(field->samples, count);
        request.measurement = &measurement;
        request.error = error;
        ok = period_read(&request) == 0L;
        periods[0] = (ok != 0) ? measurement.axis[1].period : 0ULL;
        periods[1] = (ok != 0) ? measurement.axis[2].period : 0ULL;
    }
    period_lanes_released(lanes);
    return ok;
}

int noise_profile_read(const NoiseField *field, unsigned int axis, unsigned long long period, unsigned short *profile,
                       unsigned int place)
{
    const int along_rows = axis == NOISE_AXIS_ROW;
    const unsigned long long length = along_rows ? field->rows : field->columns;
    if (noise_periodic_empty(field) || (profile == (unsigned short *)0) ||
        ((axis != NOISE_AXIS_ROW) && (axis != NOISE_AXIS_COLUMN)) || (period == 0ULL) || (period > length))
    {
        return 0;
    }
    unsigned long long *const sums = (unsigned long long *)platform_cell_cleared(period, sizeof(unsigned long long),
                                                                                 place, PLATFORM_TIER_TEMPORARY);
    if (sums == (unsigned long long *)0)
    {
        return 0;
    }
    const unsigned long long plane = (unsigned long long)field->rows * field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        const unsigned short *const samples = &field->samples[frame * plane];
        for (unsigned long long row = 0ULL; row < field->rows; row += 1ULL)
        {
            const unsigned short *const line = &samples[row * field->columns];
            if (along_rows)
            {
                unsigned long long row_sum = 0ULL;
                for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
                {
                    row_sum += line[column];
                }
                sums[row % period] += row_sum;
            }
            else
            {
                for (unsigned long long column = 0ULL; column < field->columns; column += 1ULL)
                {
                    sums[column % period] += line[column];
                }
            }
        }
    }
    // a phase holds the indexes below the length that fall at it, each across the other axis and every frame
    const unsigned long long across = (along_rows ? field->columns : field->rows) * (unsigned long long)field->frames;
    for (unsigned long long phase = 0ULL; phase < period; phase += 1ULL)
    {
        const unsigned long long indexes = ((length - phase) + period - 1ULL) / period;
        const unsigned long long samples = indexes * across;
        // a rounded mean of 16-bit samples is a 16-bit value
        profile[phase] = (unsigned short)((sums[phase] + (samples / 2ULL)) / samples);
    }
    platform_cell_released(sums, place);
    return 1;
}

void noise_profile_depth(const NoiseField *field, unsigned int axis, unsigned long long period,
                         const unsigned short *profile, unsigned short *values)
{
    const unsigned long long length = (axis == NOISE_AXIS_ROW) ? field->rows : field->columns;
    for (unsigned long long frame = 0ULL; frame < field->frames; frame += 1ULL)
    {
        for (unsigned long long index = 0ULL; index < length; index += 1ULL)
        {
            values[(frame * length) + index] = profile[index % period];
        }
    }
}
