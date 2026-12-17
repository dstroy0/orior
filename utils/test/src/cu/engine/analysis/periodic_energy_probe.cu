// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
//
// Calls the functions of src/sims/cu/engine/analysis/art/periodic_energy.h on the sequences a file contains and prints
// each result in full, every exact integer in hexadecimal with its sign. It is the engine's side of
// archive/utils/test/src/python/engine/analysis/periodic_energy_test.py, which writes the file and reads these lines
// against measure/periodic_energy.py.
//
//   periodic_energy_probe <requests file>
//
// The file contains records one after another. Every field is little endian. A record holds these fields:
//
// - u32 magic 0x314E4550, u32 has_target.
// - u64 length, u64 reach, u64 draws, u64 key, u64 period, u64 places.
// - i64 values[length], and i64 target[length] where has_target is 1.
//
// For each record it prints these, in this order:
//
// - energy_recover over the reach.
// - energy_ratio at every period that the recover scanned, from the phase sums of the recover.
// - energy_reduction at the period against the target, and energy_welford at the period.
// - energy_shuffle with the key of the record, and energy_band_top over the draws.
// - energy_above for the measurement of the recover against the top of the band.
//
// energy_print also prints each measurement, at `places` decimals where the probe calls sim_ratio_print itself. The
// results' own lines, where a device call failed, start with "results", and
// archive/utils/test/src/python/engine/analysis/periodic_energy_test.py leaves them out of the comparison.
//
// The probe is a job on the device's tessera daemon (sims/cu/sim_job.cu). It reads the file once to size its
// declaration, submits the job, and then runs the records. Its exit status is that of the file and the job. A device
// call that fails is a "results" line that the test grades.

#include "../../../../../../includes/platform/platform.h"
#include "../../../../../../includes/platform/platform_device.h"
#include "../../../../../../src/cu/engine/runtime/device_pool/device_pool.h"
#include "periodic_energy.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

#define PROBE_MAGIC 0x314E4550u

typedef struct
{
    unsigned int magic;
    unsigned int has_target;
    unsigned long long length;
    unsigned long long reach;
    unsigned long long draws;
    unsigned long long key;
    unsigned long long period;
    unsigned long long places;
} ProbeRecord;

// one byte past the results' capacity stores the end of its text
static char s_results_text[SIM_LINE_CAPACITY + 1ULL];

// the fixed fields of the record in the order of the file. 0 at the end of the file, -1 where they break the format
static int probe_header(PlatformFile *file, ProbeRecord *record)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = record, .bytes = sizeof(*record), .val = 0);
    if (platform_file_read_items(&record->magic, sizeof(record->magic), 1u, file) != 1u)
    {
        return 0;
    }
    const int ok = (record->magic == PROBE_MAGIC) &&
                   (platform_file_read_items(&record->has_target, sizeof(unsigned int), 1u, file) == 1u) &&
                   (platform_file_read_items(&record->length, sizeof(unsigned long long), 6u, file) == 6u);
    return ok ? 1 : -1;
}

static unsigned long long probe_pages(unsigned long long bytes)
{
    return (bytes + DEVICE_POOL_PAGE_BYTES - 1ULL) / DEVICE_POOL_PAGE_BYTES;
}

// The bytes that the job declares. That is the max that any one call places on the device, with each of its cells
// rounded up to pages. The call energy_phase_sums stores the values and the phase sums. The call energy_welford
// stores the values and two arrays of one entry for each phase. Each gives them back before it returns. 0 where a
// record breaks the format.
static unsigned long long probe_declared(PlatformFile *file)
{
    unsigned long long pages_max = 1ULL;
    for (;;)
    {
        ProbeRecord record;
        const int read = probe_header(file, &record);
        if (read == 0)
        {
            break;
        }
        if (read < 0)
        {
            return 0ULL;
        }
        const unsigned long long sequences = (record.has_target != 0u) ? 2ULL : 1ULL;
        for (unsigned long long at = 0ULL; at < (record.length * sequences); at += 1ULL)
        {
            long long value = 0LL;
            if (platform_file_read_items(&value, sizeof(value), 1u, file) != 1u)
            {
                return 0ULL;
            }
        }
        const unsigned long long value_pages = probe_pages(record.length * sizeof(long long));
        // energy_recover's own bound: a range below 2 or fewer than 4 values never reaches the device
        if ((record.length >= 4ULL) && (record.reach >= 2ULL))
        {
            const unsigned long long top =
                (record.reach < (record.length - 1ULL)) ? record.reach : (record.length - 1ULL);
            const unsigned long long phase_count = energy_phase_base(top + 1ULL);
            const unsigned long long pages = value_pages + probe_pages(phase_count * sizeof(long long));
            pages_max = (pages > pages_max) ? pages : pages_max;
        }
        if ((record.period != 0ULL) && (record.length != 0ULL))
        {
            const unsigned long long pages = value_pages + (2ULL * probe_pages(record.period * sizeof(long long)));
            pages_max = (pages > pages_max) ? pages : pages_max;
        }
    }
    return pages_max * DEVICE_POOL_PAGE_BYTES;
}

static void probe_exact(const OriorExactInteger *value)
{
    if (value->sign == 0)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "0");
            platform_line_out_ended();
        }
        return;
    }
    unsigned int top = ORIOR_EXACT_LIMBS;
    while ((top > 1u) && (value->limb[top - 1u] == 0u))
    {
        top -= 1u;
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, (value->sign < 0) ? "-" : "");
        mmgr_line_hex(output_line, (unsigned int)value->limb[top - 1u], 1u);
        platform_line_out_ended();
    }
    for (unsigned int limb = top - 1u; limb > 0u; limb -= 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_hex(output_line, (unsigned int)value->limb[limb - 1u], 8u);
        platform_line_out_ended();
    }
}

static void probe_ratio(const OriorExactInteger *numerator, const OriorExactInteger *denominator)
{
    probe_exact(numerator);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "/");
        platform_line_out_ended();
    }
    probe_exact(denominator);
}

static void probe_measurement(const char *name, int status, const EnergyMeasurement *measurement, unsigned int places)
{
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, name);
        mmgr_line_put(output_line, " status ");
        mmgr_line_decimal_signed(output_line, status);
        mmgr_line_put(output_line, " found ");
        mmgr_line_decimal_signed(output_line, (status != 0) ? measurement->found : 0);
        platform_line_out_ended();
    }
    if ((status != 0) && (measurement->found != 0))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " period ");
            mmgr_line_decimal(output_line, measurement->period, 1u);
            mmgr_line_put(output_line, " ratio ");
            platform_line_out_ended();
        }
        probe_ratio(&measurement->numerator, &measurement->denominator);
        char text[256];
        VerbaLinea line;
        line.out = text;
        line.capacity = sizeof(text) - 1u;
        line.at = 0ULL;
        energy_print(&line, measurement);
        text[line.at] = '\0';
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " print ");
            mmgr_line_put(output_line, text);
            platform_line_out_ended();
        }
        line.at = 0ULL;
        sim_ratio_print(&line, &measurement->numerator, &measurement->denominator, places);
        text[line.at] = '\0';
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " places ");
            mmgr_line_put(output_line, text);
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void probe_results(SimResults *results)
{
    // the results' failed checks, one "results" line each
    results->line.out[results->line.at] = '\0';
    char *at = results->line.out;
    while (*at != '\0')
    {
        // the line end reached through the line itself, which the loop writes
        const char *const end_found =
            EMBED_CALL(cellul.chr, CatenaFinitaCfg, .src = at, .cap = PLATFORM_TEXT_TO_TERMINATOR, .byte = '\n');
        char *end = (end_found != NULL) ? &at[end_found - at] : NULL;
        if (end != NULL)
        {
            *end = '\0';
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "results ");
            mmgr_line_put(output_line, at);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (end == NULL)
        {
            break;
        }
        at = end + 1;
    }
    results->line.at = 0ULL;
}

static void probe_run(SimResults *results, const ProbeRecord *record, const long long *values, const long long *target,
                      unsigned long long number)
{
    const unsigned long long length = record->length;
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "case ");
        mmgr_line_decimal(output_line, number, 1u);
        mmgr_line_put(output_line, " length ");
        mmgr_line_decimal(output_line, length, 1u);
        mmgr_line_put(output_line, " reach ");
        mmgr_line_decimal(output_line, record->reach, 1u);
        mmgr_line_put(output_line, " draws ");
        mmgr_line_decimal(output_line, record->draws, 1u);
        mmgr_line_put(output_line, " period ");
        mmgr_line_decimal(output_line, record->period, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long top =
        (length >= 1ULL) ? ((record->reach < (length - 1ULL)) ? record->reach : (length - 1ULL)) : 0ULL;
    const unsigned long long phase_count = (top >= 2ULL) ? energy_phase_base(top + 1ULL) : 1ULL;
    long long *const sums =
        (long long *)platform_cell_cleared((size_t)phase_count, sizeof(long long), platform_place_g_program_owner, 0);
    long long *const shuffled = (long long *)platform_cell_cleared((size_t)(length + 1ULL), sizeof(long long),
                                                                   platform_place_g_program_owner, 0);
    const unsigned long long phases = (record->period != 0ULL) ? record->period : 1ULL;
    long long *const welford_numerator =
        (long long *)platform_cell_cleared((size_t)phases, sizeof(long long), platform_place_g_program_owner, 0);
    unsigned long long *const welford_denominator = (unsigned long long *)platform_cell_cleared(
        (size_t)phases, sizeof(unsigned long long), platform_place_g_program_owner, 0);
    if ((sums == NULL) || (shuffled == NULL) || (welford_numerator == NULL) || (welford_denominator == NULL))
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "host memory not allocated\nend");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_cell_released(sums, platform_place_g_program_owner);
        platform_cell_released(shuffled, platform_place_g_program_owner);
        platform_cell_released(welford_numerator, platform_place_g_program_owner);
        platform_cell_released(welford_denominator, platform_place_g_program_owner);
        return;
    }
    const unsigned int places = (unsigned int)record->places;

    EnergyMeasurement live;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &live, .bytes = sizeof(live), .val = 0);
    (void)platform_device_waited();
    const int recovered = energy_recover(results, values, length, record->reach, sums, &live);
    probe_measurement("recover", recovered, &live, places);
    probe_results(results);

    for (unsigned long long period = 2ULL; (recovered != 0) && (period <= top); period += 1ULL)
    {
        OriorExactInteger numerator;
        OriorExactInteger denominator;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "ratio ");
            mmgr_line_decimal(output_line, period, 1u);
            mmgr_line_put(output_line, " ");
            platform_line_out_ended();
        }
        if (energy_ratio(values, length, sums, period, &numerator, &denominator) != 0)
        {
            probe_ratio(&numerator, &denominator);
        }
        else
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "none");
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    if ((record->has_target != 0u) && (recovered != 0) && (record->period >= 2ULL) && (record->period <= top))
    {
        OriorExactInteger numerator;
        OriorExactInteger denominator;
        const int reduced = energy_reduction(values, target, length, record->period,
                                             &sums[energy_phase_base(record->period)], &numerator, &denominator);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "reduction status ");
            mmgr_line_decimal_signed(output_line, reduced);
            mmgr_line_put(output_line, " ");
            platform_line_out_ended();
        }
        probe_ratio(&numerator, &denominator);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }

    if ((record->period != 0ULL) && (length != 0ULL))
    {
        (void)platform_device_waited();
        const int averaged =
            energy_welford(results, values, length, record->period, welford_numerator, welford_denominator);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "welford status ");
            mmgr_line_decimal_signed(output_line, averaged);
            platform_line_out_ended();
        }
        for (unsigned long long phase = 0ULL; (averaged != 0) && (phase < record->period); phase += 1ULL)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, welford_numerator[phase]);
            mmgr_line_put(output_line, "/");
            mmgr_line_decimal(output_line, welford_denominator[phase], 1u);
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        probe_results(results);
    }

    if (length != 0ULL)
    {
        energy_shuffle(values, shuffled, length, record->key);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "shuffle");
            platform_line_out_ended();
        }
        for (unsigned long long at = 0ULL; at < length; at += 1ULL)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, " ");
            mmgr_line_decimal_signed(output_line, shuffled[at]);
            platform_line_out_ended();
        }
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }

        EnergyMeasurement band;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &band, .bytes = sizeof(band), .val = 0);
        unsigned long long reached = 0ULL;
        (void)platform_device_waited();
        const int banded = energy_band_top(results, values, length, record->reach, record->draws, record->key, shuffled,
                                           sums, &band, &reached);
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "reached ");
            mmgr_line_decimal(output_line, (banded != 0) ? reached : 0ULL, 1u);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        probe_measurement("band", banded, &band, places);
        probe_results(results);
        if ((recovered != 0) && (banded != 0))
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "above ");
            mmgr_line_decimal_signed(output_line, energy_above(&live, &band));
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "end");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(sums, platform_place_g_program_owner);
    platform_cell_released(shuffled, platform_place_g_program_owner);
    platform_cell_released(welford_numerator, platform_place_g_program_owner);
    platform_cell_released(welford_denominator, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    if (count != 2)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "usage: periodic_energy_probe <requests file>");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    PlatformFile *const file = platform_file_open(arguments[1], "rb");
    if (file == NULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "periodic_energy_probe: ");
            mmgr_line_put(output_line, arguments[1]);
            mmgr_line_put(output_line, " not opened");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 2;
    }
    const unsigned long long declared = probe_declared(file);
    (void)platform_file_seek(file, 0LL, PLATFORM_FILE_FROM_START);
    if (declared == 0ULL)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "periodic_energy_probe: a record in ");
            mmgr_line_put(output_line, arguments[1]);
            mmgr_line_put(output_line, " is malformed");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        platform_file_close(file);
        return 2;
    }
    SimResults results;
    sim_open(&results, s_results_text);
    if (sim_job_submit(&results, "periodic_energy_probe", count, arguments, declared) == 0)
    {
        platform_file_close(file);
        return sim_close(&results, "periodic energy probe");
    }
    int ok = 1;
    unsigned long long number = 0ULL;
    for (;;)
    {
        ProbeRecord record;
        const int header = probe_header(file, &record);
        if (header == 0)
        {
            break;
        }
        long long *const values =
            (header > 0) ? (long long *)platform_cell_cleared((size_t)(record.length + 1ULL), sizeof(long long),
                                                              platform_place_g_program_owner, 0)
                         : NULL;
        long long *const target =
            (header > 0) ? (long long *)platform_cell_cleared((size_t)(record.length + 1ULL), sizeof(long long),
                                                              platform_place_g_program_owner, 0)
                         : NULL;
        const int body =
            (values != NULL) && (target != NULL) &&
            (platform_file_read_items(values, sizeof(long long), (size_t)record.length, file) ==
             (size_t)record.length) &&
            ((record.has_target == 0u) || (platform_file_read_items(target, sizeof(long long), (size_t)record.length,
                                                                    file) == (size_t)record.length));
        if (!body)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "periodic_energy_probe: record ");
                mmgr_line_decimal(output_line, number, 1u);
                mmgr_line_put(output_line, " is malformed");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            platform_cell_released(values, platform_place_g_program_owner);
            platform_cell_released(target, platform_place_g_program_owner);
            ok = 0;
            break;
        }
        probe_run(&results, &record, values, target, number);
        platform_cell_released(values, platform_place_g_program_owner);
        platform_cell_released(target, platform_place_g_program_owner);
        number += 1ULL;
        platform_line_flushed();
    }
    platform_file_close(file);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "records ");
        mmgr_line_decimal(output_line, number, 1u);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    const unsigned long long failures = results.failures;
    sim_job_release(&results);
    const int released = results.failures == failures;
    probe_results(&results);
    return (ok && released) ? 0 : 1;
}
