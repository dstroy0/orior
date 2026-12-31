// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// A parquet file's double columns read as the bytes they are stored as, each byte pair one 16-bit lane: lifted by the
// tower on the device, coded and decoded by the crystal's code on the host, lowered, and the lowered lanes checked
// against the stored bytes lane for lane. The lowered lanes are then the records a record program reads on the device,
// two limbs to a double, with no host step between: the program reads the mantissa, exponent and sign fields in place
// and writes x = M 2^(E - E_min) on the column's one unit, and the device's records are checked word for word against
// the host reference and against x worked out apart from the record machine. Each column is positioned two ways, as
// one line of lanes and as rows of a double's four lanes, and the coded bits of each are printed against the raw bits.
// The run is one job on the device's tessera daemon.
#include "base/exact_types/integerfloats/edouble/edouble_record.h"
#include "base/exact_types/integers/exact_integer.h"
#include "base/exact_types/integers/exact_record/exact_record.h"
#include "codecs/kcr/compression.h"
#include "platform/platform.h"
#include "../../../../../src/cu/engine/analysis/cycle/cycle.h"
#include "../../../../../src/cu/engine/analysis/key_schedule/key_schedule.h"
#include "../../../../../src/cu/engine/analysis/keymath/keymath.h"
#include "../../../../../src/cu/engine/analysis/tower/tower.h"
#include "../../../../../src/cu/engine/runtime/radix_keys/radix_keys.h"
#include "../parquet/parquet.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"
#include "sim.h"
#include "verba_scribo/verba_linea.h"

#include "platform/platform_device.h"

#define LANE_CHECK_COLUMNS 3u

#define LANE_CHECK_LAYOUTS 2u

// a double's 64 bits, as IEEE 754 binary64 positions them
#define LANE_CHECK_MANTISSA_BITS 52u
#define LANE_CHECK_EXPONENT_BITS 11u
#define LANE_CHECK_SIGN_OFFSET 63u
#define LANE_CHECK_EXPONENT_ALL 0x7FFULL

// the decimal places tried, 0 to 21, each one floor of the places program, and the unit's exponent: on 2^(E - 1077) a
// double is 4M with its preimage's ends whole
#define LANE_CHECK_PLACES 22u
#define LANE_CHECK_PLACES_LIFT 1077ULL

// the powers of ten below 2^64, 10^0 to 10^19, and the greatest of them
#define LANE_CHECK_TENS 20u
#define LANE_CHECK_TEN_MAX 10000000000000000000ULL

static unsigned long long lane_ten(unsigned int power)
{
    unsigned long long ten = 1ULL;
    for (unsigned int each = 0u; each < power; each += 1u)
    {
        ten *= 10ULL;
    }
    return ten;
}

// a base B from 1 to 2^53: its biased exponent 1023 to 1075, and the 0 to 52 low mantissa bits a whole B leaves 0
#define LANE_CHECK_BASE_BIASED_LEAST 1023ULL
#define LANE_CHECK_BASE_BIASED_MAX 1075ULL
#define LANE_CHECK_BASE_DROP_BITS 7u

// a plane's lanes as a tower edge's index: every 16-bit lane is one entry
#define LANE_CHECK_EDGE_BITS 16u
#define LANE_CHECK_EDGE_ENTRIES (1u << LANE_CHECK_EDGE_BITS)

// lanes and limbs of one double
#define LANE_CHECK_LANES_PER_VALUE 4ULL
#define LANE_CHECK_LIMBS_PER_VALUE 2u

// the limbs Σx is stored in: x is below 2^(53 + 2^11) at the very max, and the count of values is below 2^40
#define LANE_CHECK_SUM_LIMBS 72u

static const char *const LANE_CHECK_COLUMN_PATH[LANE_CHECK_COLUMNS] = {"precursor_mz", "ms2_mzs.list.element",
                                                                       "ms2_normalized_intensities.list.element"};

static const char *const LANE_CHECK_LAYOUT_NAME[LANE_CHECK_LAYOUTS] = {"one line of lanes", "rows of four lanes"};

static CasmiParquetFooter s_footer;

// the leading records the host reference runs and is checked against, 0 for every one
static unsigned long long s_host_lanes = 0ULL;

// the column run, LANE_CHECK_COLUMNS for every one
static unsigned int s_column = LANE_CHECK_COLUMNS;

// a column's values, and row r's values from row_start[r] up to row_start[r + 1]
typedef struct
{
    unsigned long long values;
    unsigned char *bytes;
    unsigned long long rows;
    unsigned long long *row_start;
} LaneColumn;

typedef struct
{
    EngineRecordKey key;
    EngineRecordLayout layout;
    CycleRecord *record;
} LaneLoaded;

static void lane_line_decimal(SimResults *results, const char *before, unsigned long long value)
{
    mmgr_line_put(&results->line, before);
    mmgr_line_decimal(&results->line, value, 1u);
}

// the share of `part` in `whole`, in thousandths with the rest cut, and 0 of an empty whole
static unsigned long long lane_per_mille(unsigned long long part, unsigned long long whole)
{
    return (whole != 0ULL) ? ((part * 1000ULL) / whole) : 0ULL;
}

static void lane_line_end(SimResults *results)
{
    mmgr_line_ch(&results->line, '\n');
    sim_flush(results);
}

static void lane_error_line(SimResults *results, const char *what, const EngineError *error)
{
    mmgr_line_put(&results->line, "  ");
    mmgr_line_put(&results->line, what);
    lane_line_decimal(results, ": module ", (unsigned long long)error->module);
    lane_line_decimal(results, ", site ", (unsigned long long)error->site);
    lane_line_decimal(results, ", type ", (unsigned long long)error->type);
    lane_line_end(results);
}

// every value of one double column over every row group, as the stored bytes, eight to a value
static int lane_column_read(const char *path, const char *leaf_path, LaneColumn *out)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = out, .bytes = EMBED_SIZEOF(*out), .val = 0);
    const CasmiParquetLeafFind find = {&s_footer, leaf_path};
    const long long leaf = casmi_parquet_leaf_find(&find);
    if ((leaf < 0LL) || (s_footer.leaf[leaf].physical != CASMI_PARQUET_DOUBLE))
    {
        return 0;
    }
    unsigned long long room = 0ULL;
    for (unsigned int group = 0u; group < s_footer.row_group_count; group += 1u)
    {
        room += s_footer.row_group[group].chunk[leaf].level_count;
    }
    // The column lasts past this call until program_main gives it back. No call below the caller holds that life: the
    // persistent tier
    out->bytes = (unsigned char *)platform_cell_taken((embed_word)(room * 8ULL) + 8u, platform_place_g_program_owner,
                                                      PLATFORM_TIER_PERSISTENT);
    out->row_start = (unsigned long long *)platform_cell_taken(
        (embed_word)(room * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = (out->bytes != EMBED_NULL) && (out->row_start != EMBED_NULL);
    for (unsigned int group = 0u; ok && (group < s_footer.row_group_count); group += 1u)
    {
        CasmiParquetColumn column;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &column, .bytes = EMBED_SIZEOF(column), .val = 0);
        // the leaf is below CASMI_PARQUET_LEAVES_MAX
        const CasmiParquetColumnRead read = {path, &s_footer, group, (unsigned int)leaf, &column};
        ok = casmi_parquet_column_bound(&read) >= 0LL;
        column.row_start =
            ok ? (unsigned long long *)platform_cell_taken((embed_word)(column.row_start_room * 8ULL) + 8u,
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        column.value_bytes =
            ok ? (unsigned char *)platform_cell_taken((embed_word)column.value_bytes_room + 8u,
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        column.value_offset =
            ok ? (unsigned long long *)platform_cell_taken((embed_word)(column.value_offset_room * 8ULL) + 8u,
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        column.value_length =
            ok ? (unsigned long long *)platform_cell_taken((embed_word)(column.value_offset_room * 8ULL) + 8u,
                                                           platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        column.scratch =
            ok ? (unsigned char *)platform_cell_taken((embed_word)column.scratch_room + 8u,
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
               : EMBED_NULL;
        ok = ok && (column.row_start != EMBED_NULL) && (column.value_bytes != EMBED_NULL) &&
             (column.value_offset != EMBED_NULL) && (column.value_length != EMBED_NULL) &&
             (column.scratch != EMBED_NULL) && (casmi_parquet_column_read(&read) >= 0LL) &&
             ((out->values + column.values) <= room) && ((out->rows + column.rows) <= room);
        if (ok)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out->bytes + (out->values * 8ULL), .src = column.value_bytes,
                       .bytes = (embed_word)(column.values * 8ULL));
            for (unsigned long long row = 0ULL; row < column.rows; row += 1ULL)
            {
                out->row_start[out->rows + row] = out->values + column.row_start[row];
            }
            out->rows += column.rows;
            out->values += column.values;
        }
        platform_cell_released(column.row_start, platform_place_g_program_owner);
        platform_cell_released(column.value_bytes, platform_place_g_program_owner);
        platform_cell_released(column.value_offset, platform_place_g_program_owner);
        platform_cell_released(column.value_length, platform_place_g_program_owner);
        platform_cell_released(column.scratch, platform_place_g_program_owner);
    }
    if (ok)
    {
        out->row_start[out->rows] = out->values;
    }
    return ok;
}

// lifted and coded, then decoded and lowered: the coded bits, and the lanes where the lowered lattice and a host copy
// of it differ from the stored lanes
static int lane_round_trip(SimResults *results, const unsigned short *device_lanes, const unsigned short *host_lanes,
                           const unsigned long long extent[4], unsigned long long *bits,
                           const unsigned short **device_rebuilt, const TowerEdge *edges, unsigned int edge_count,
                           int quiet)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long lanes = extent[0] * extent[1] * extent[2] * extent[3];
    const int *coefficients = EMBED_NULL;
    unsigned int *scratch = EMBED_NULL;
    unsigned int floors = 0u;
    TowerLiftRequest lift;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = EMBED_SIZEOF(lift), .val = 0);
    lift.device_lanes = device_lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = extent, .bytes = EMBED_SIZEOF(lift.extent));
    lift.coefficients = &coefficients;
    lift.scratch = &scratch;
    lift.floors = &floors;
    lift.edges = edges;
    lift.edge_count = edge_count;
    lift.error = &error;
    EngineStream stream;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &stream, .bytes = EMBED_SIZEOF(stream), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = stream.extent, .src = extent, .bytes = EMBED_SIZEOF(stream.extent));
    // the crystal's code runs on the host: the coefficients cross out, and the decoded ones cross back in
    int *const host_coefficients = (int *)platform_cell_taken((embed_word)lanes * EMBED_SIZEOF(int),
                                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    CompressionContextEncodeRequest code;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &code, .bytes = EMBED_SIZEOF(code), .val = 0);
    code.coefficients = host_coefficients;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = code.extent, .src = extent, .bytes = EMBED_SIZEOF(code.extent));
    code.chunks = &stream.chunks;
    code.bits = &stream.bits;
    code.offsets = &stream.offsets;
    code.stream = &stream.stream;
    code.error = &error;
    code.planes = 1u;
    // the stream lies in these cells until the decode reads it back
    CompressionCells cells;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &cells, .bytes = EMBED_SIZEOF(cells), .val = 0);
    code.cells = &cells;
    const unsigned long long lift_start = engine_clock_microseconds();
    int ok =
        (host_coefficients != EMBED_NULL) && (tower_lift(&lift) == 0L) &&
        (platform_device_crossed_out(host_coefficients, coefficients, (embed_word)lanes * EMBED_SIZEOF(int)) != 0) &&
        (compression_context_encode(&code) == 0L);
    const unsigned long long coded = engine_clock_microseconds();
    if (!ok)
    {
        lane_error_line(results, "lift and code", &error);
        compression_cells_release(&cells);
        platform_cell_released(host_coefficients, platform_place_g_program_owner);
        return 0;
    }
    int *decoded = EMBED_NULL;
    ok = tower_capacity(extent, &decoded, &error) == 0L;
    CompressionContextDecodeRequest decode;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &decode, .bytes = EMBED_SIZEOF(decode), .val = 0);
    decode.stream = stream.stream;
    decode.bits = stream.bits;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = decode.extent, .src = extent, .bytes = EMBED_SIZEOF(decode.extent));
    decode.coefficients = host_coefficients;
    decode.error = &error;
    decode.planes = 1u;
    ok = ok && (compression_context_decode(&decode) == 0L) &&
         (platform_device_crossed_into(decoded, host_coefficients, (embed_word)lanes * EMBED_SIZEOF(int)) != 0);
    compression_cells_release(&cells);
    platform_cell_released(host_coefficients, platform_place_g_program_owner);
    unsigned short *const rebuilt = (unsigned short *)platform_cell_taken(
        (embed_word)(lanes * 2ULL) + 2u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long mismatches = ~0ULL;
    TowerLowerRequest lower;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = EMBED_SIZEOF(lower), .val = 0);
    lower.device_lanes = device_lanes;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = extent, .bytes = EMBED_SIZEOF(lower.extent));
    lower.mismatches = &mismatches;
    lower.device_rebuilt = device_rebuilt;
    lower.rebuilt = rebuilt;
    lower.edges = edges;
    lower.edge_count = edge_count;
    lower.error = &error;
    ok = ok && (rebuilt != EMBED_NULL) && (tower_lower(&lower) == 0L);
    const unsigned long long lowered = engine_clock_microseconds();
    if (!ok)
    {
        lane_error_line(results, "decode and lower", &error);
        platform_cell_released(rebuilt, platform_place_g_program_owner);
        return 0;
    }
    const int same = EMBED_CALL(memor.cmp, MemoriaCfg, .src = rebuilt, .other = host_lanes,
                                .bytes = (embed_word)(lanes * 2ULL)) == 0;
    platform_cell_released(rebuilt, platform_place_g_program_owner);
    *bits = stream.bits;
    sim_check(results, (mismatches == 0ULL) && same, "the lowered lanes are the stored lanes");
    if (quiet != 0)
    {
        return (mismatches == 0ULL) && same;
    }
    lane_line_decimal(results, "    floors ", (unsigned long long)floors);
    lane_line_decimal(results, ", chunks ", stream.chunks);
    lane_line_decimal(results, ", coded bits ", stream.bits);
    lane_line_decimal(results, " of raw ", lanes * 16ULL);
    lane_line_decimal(results, ", that is ", lane_per_mille(stream.bits, lanes * 16ULL));
    mmgr_line_put(&results->line, " per mille, floored");
    lane_line_decimal(results, "; lift and code ", coded - lift_start);
    lane_line_decimal(results, " us, decode and lower ", lowered - coded);
    lane_line_decimal(results, " us; lanes the device's lowering counts unlike the stored ", mismatches);
    mmgr_line_put(&results->line, same ? "; the host copy equals the stored bytes" : "; the host copy DIFFERS");
    lane_line_end(results);
    return 1;
}

static int lane_load(ExactRecordProgram *program, const unsigned int *outputs, unsigned int output_count,
                     unsigned int in_limbs, unsigned int members, LaneLoaded *loaded, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = error, .bytes = EMBED_SIZEOF(*error), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    const KeymathRecordRequest encode = {
        program->steps, program->count,  program->field_bits,  program->fields, members, outputs,
        output_count,   program->tables, program->table_count, &loaded->key,    error};
    if ((program->failed != 0) || (keymath_record_encode(&encode) == KEYMATH_ERROR))
    {
        return 0;
    }
    // every member's records are doubles, `in_limbs` limbs each
    const unsigned int limbs[ENGINE_RECORD_MEMBERS_MAX] = {in_limbs, (members > 1u) ? in_limbs : 0u,
                                                           (members > 2u) ? in_limbs : 0u};
    const KeyScheduleRecordRequest layout = {
        &loaded->key, program->field_offset, program->fields, limbs, 1, &loaded->layout, error};
    if (key_schedule_record_layout(&layout) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (cycle_record_load(&loaded->layout, &loaded->record, error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        return 0;
    }
    return 1;
}

static void lane_release(LaneLoaded *loaded)
{
    cycle_record_release(loaded->record);
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
}

// the least and the max biased exponent over the column's nonzero finite values, read from the bits, and how many
// values are zero and how many are not finite
static void lane_exponents(const LaneColumn *column, unsigned long long *least, unsigned long long *max,
                           unsigned long long *zero, unsigned long long *unfinite)
{
    *least = LANE_CHECK_EXPONENT_ALL;
    *max = 0ULL;
    *zero = 0ULL;
    *unfinite = 0ULL;
    for (unsigned long long value = 0ULL; value < column->values; value += 1ULL)
    {
        unsigned long long word = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &word, .src = column->bytes + (value * 8ULL), .bytes = 8u);
        const unsigned long long biased = (word >> LANE_CHECK_MANTISSA_BITS) & LANE_CHECK_EXPONENT_ALL;
        const unsigned long long fraction = word & ((1ULL << LANE_CHECK_MANTISSA_BITS) - 1ULL);
        if (biased == LANE_CHECK_EXPONENT_ALL)
        {
            *unfinite += 1ULL;
            continue;
        }
        if ((biased == 0ULL) && (fraction == 0ULL))
        {
            *zero += 1ULL;
            continue;
        }
        // a subnormal's place is that of biased exponent 1
        const unsigned long long placed = (biased == 0ULL) ? 1ULL : biased;
        *least = (placed < *least) ? placed : *least;
        *max = (placed > *max) ? placed : *max;
    }
}

// what the column contains, read and never summarized: its distinct values as 64-bit words, and for each of its four
// planes the distinct 16-bit lanes and how many times the usual one occurs
static int lane_reading(SimResults *results, const LaneColumn *column)
{
    const unsigned long long values = column->values;
    unsigned long long *const words = (unsigned long long *)platform_cell_taken(
        (embed_word)(values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned long long *const tally = (unsigned long long *)platform_cell_cleared(
        65536u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if ((words == EMBED_NULL) || (tally == EMBED_NULL) || (values == 0ULL))
    {
        platform_cell_released(words, platform_place_g_program_owner);
        platform_cell_released(tally, platform_place_g_program_owner);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = words, .src = column->bytes, .bytes = (embed_word)(values * 8ULL));
    const int sorted = radix_sort_keys(words, (embed_word)values);
    unsigned long long distinct = (sorted != 0) ? 1ULL : 0ULL;
    unsigned long long run = 1ULL;
    unsigned long long longest = 1ULL;
    for (unsigned long long at = 1ULL; (sorted != 0) && (at < values); at += 1ULL)
    {
        run = (words[at] == words[at - 1ULL]) ? (run + 1ULL) : 1ULL;
        distinct += (words[at] != words[at - 1ULL]) ? 1ULL : 0ULL;
        longest = (run > longest) ? run : longest;
    }
    lane_line_decimal(results, "    distinct values ", distinct);
    lane_line_decimal(results, " of ", values);
    lane_line_decimal(results, "; the usual value occurs ", longest);
    mmgr_line_put(&results->line, " times");
    lane_line_end(results);
    const unsigned short *const lanes = (const unsigned short *)column->bytes;
    for (unsigned long long plane = 0ULL; plane < LANE_CHECK_LANES_PER_VALUE; plane += 1ULL)
    {
        EMBED_CALL(memor.set, MemoriaCfg, .dst = tally, .bytes = 65536u * EMBED_SIZEOF(unsigned long long), .val = 0);
        for (unsigned long long value = 0ULL; value < values; value += 1ULL)
        {
            tally[lanes[(value * LANE_CHECK_LANES_PER_VALUE) + plane]] += 1ULL;
        }
        unsigned long long reading_value = 0ULL;
        unsigned long long max = 0ULL;
        for (unsigned int lane_index = 0u; lane_index < 65536u; lane_index += 1u)
        {
            reading_value += (tally[lane_index] != 0ULL) ? 1ULL : 0ULL;
            max = (tally[lane_index] > max) ? tally[lane_index] : max;
        }
        lane_line_decimal(results, "    plane ", plane);
        lane_line_decimal(results, ": distinct lanes ", reading_value);
        lane_line_decimal(results, " of 65536; the usual occurs ", max);
        mmgr_line_put(&results->line, " times");
        lane_line_end(results);
    }
    platform_cell_released(words, platform_place_g_program_owner);
    platform_cell_released(tally, platform_place_g_program_owner);
    return sorted;
}

// a plane's lanes ranked by how often each occurs, the usual first and a tie in lane order: forward[lane] is its
// rank, a permutation of the 2^16 lanes, every lane the plane never contains ranked after every one it does
static int lane_rank_edge(const unsigned short *plane, unsigned long long values, unsigned int *forward)
{
    unsigned long long *const keys =
        (unsigned long long *)platform_cell_cleared(LANE_CHECK_EDGE_ENTRIES, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (keys == EMBED_NULL)
    {
        return 0;
    }
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        keys[plane[value]] += 1ULL;
    }
    // the key: the count's complement below 2^40 above the lane; the order is the usual first, then the lane
    for (unsigned int lane_index = 0u; lane_index < LANE_CHECK_EDGE_ENTRIES; lane_index += 1u)
    {
        keys[lane_index] =
            ((((1ULL << 40u) - 1ULL) - keys[lane_index]) << LANE_CHECK_EDGE_BITS) | (unsigned long long)lane_index;
    }
    const int sorted = radix_sort_keys(keys, LANE_CHECK_EDGE_ENTRIES);
    for (unsigned int rank = 0u; (sorted != 0) && (rank < LANE_CHECK_EDGE_ENTRIES); rank += 1u)
    {
        forward[keys[rank] & (LANE_CHECK_EDGE_ENTRIES - 1u)] = rank;
    }
    platform_cell_released(keys, platform_place_g_program_owner);
    return sorted;
}

// x = (-1)^s M 2^(E - E_min), from the fields of the record in place: M the fraction with the hidden bit where the
// exponent is not 0, E the biased exponent, or 1 for a subnormal; a zero is x = 0 whatever its exponent reads
static unsigned int lane_program(ExactRecordProgram *program, unsigned long long least, unsigned int shift_bits)
{
    const unsigned int fraction_field = exact_record_member_field(program, LANE_CHECK_MANTISSA_BITS, 0u);
    const unsigned int exponent_field =
        exact_record_member_field(program, LANE_CHECK_EXPONENT_BITS, LANE_CHECK_MANTISSA_BITS);
    const unsigned int sign_field = exact_record_member_field(program, 1u, LANE_CHECK_SIGN_OFFSET);
    const unsigned int fraction = exact_record_read_unsigned(program, fraction_field, 0u);
    const unsigned int biased = exact_record_read_unsigned(program, exponent_field, 0u);
    const unsigned int sign = exact_record_read_unsigned(program, sign_field, 0u);
    const unsigned int zero = exact_record_constant(program, 0ULL);
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int normal = exact_record_above(program, biased, zero);
    const unsigned int mantissa = exact_record_sum(
        program, fraction,
        exact_record_product(program, normal, exact_record_power_two(program, LANE_CHECK_MANTISSA_BITS)));
    const unsigned int placed = exact_record_sum(program, biased, exact_record_difference(program, one, normal));
    const unsigned int above = exact_record_above(program, mantissa, zero);
    const unsigned int shift = exact_record_product(
        program, above, exact_record_difference(program, placed, exact_record_constant(program, least)));
    const unsigned int lifted =
        exact_record_product(program, mantissa, exact_record_two_to(program, shift, shift_bits));
    const unsigned int signed_one = exact_record_difference(
        program, one, exact_record_product(program, exact_record_constant(program, 2ULL), sign));
    return exact_record_product(program, lifted, signed_one);
}

static void lane_field(const unsigned int *record, unsigned int offset, unsigned int bits, OriorExactInteger *value);

// the bits of an exact integer's magnitude, 0 for 0
static unsigned long long lane_bits(const OriorExactInteger *value)
{
    for (unsigned int limb = ORIOR_EXACT_LIMBS; limb > 0u; limb -= 1u)
    {
        if (value->limb[limb - 1u] != 0u)
        {
            return (32ULL * (limb - 1u)) + exact_record_bits_of(value->limb[limb - 1u]);
        }
    }
    return 0ULL;
}

// a double's preimage on the unit 2^(E - 1077): its ends `low` and `high`, `odd_low` and `odd_high` 1 where each end is
// open, and `divisor` 2^(1077 - E); a real r rounds to the double exactly where r 2^(1077 - E) lies between the ends
typedef struct
{
    unsigned int low;
    unsigned int high;
    unsigned int odd_low;
    unsigned int odd_high;
    unsigned int divisor;
} LanePreimage;

// a double's mantissa M, its exponent as placed, and its preimage's lower gap: 2 quarters of its last place, 1 where M
// is 2^52 above the least normal exponent
static void lane_double_read(ExactRecordProgram *program, unsigned int fraction, unsigned int biased,
                             unsigned int *mantissa, unsigned int *placed, unsigned int *gap)
{
    const unsigned int zero = exact_record_constant(program, 0ULL);
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int two = exact_record_constant(program, 2ULL);
    const unsigned int normal = exact_record_above(program, biased, zero);
    *mantissa = exact_record_sum(
        program, fraction,
        exact_record_product(program, normal, exact_record_power_two(program, LANE_CHECK_MANTISSA_BITS)));
    *placed = exact_record_sum(program, biased, exact_record_difference(program, one, normal));
    const unsigned int narrow = exact_record_product(program, exact_record_equal(program, fraction, zero),
                                                     exact_record_above(program, biased, one));
    *gap = exact_record_difference(program, two, narrow);
}

// 1 where an integer is odd: v - 2 floor(v / 2)
static unsigned int lane_odd(ExactRecordProgram *program, unsigned int value)
{
    const unsigned int two = exact_record_constant(program, 2ULL);
    return exact_record_difference(program, value,
                                   exact_record_product(program, two, exact_record_quotient(program, value, two)));
}

static void lane_preimage(ExactRecordProgram *program, unsigned int fraction, unsigned int biased,
                          unsigned long long max_placed, unsigned int shift_bits, LanePreimage *preimage)
{
    const unsigned int two = exact_record_constant(program, 2ULL);
    const unsigned int four = exact_record_constant(program, 4ULL);
    unsigned int mantissa = 0u;
    unsigned int placed = 0u;
    unsigned int gap = 0u;
    lane_double_read(program, fraction, biased, &mantissa, &placed, &gap);
    const unsigned int centre = exact_record_product(program, four, mantissa);
    preimage->low = exact_record_difference(program, centre, gap);
    preimage->high = exact_record_sum(program, centre, two);
    // closed where M is even
    preimage->odd_low = lane_odd(program, mantissa);
    preimage->odd_high = preimage->odd_low;
    const unsigned int shift = exact_record_difference(program, exact_record_constant(program, max_placed), placed);
    preimage->divisor = exact_record_two_to(
        program, exact_record_sum(program, shift, exact_record_constant(program, LANE_CHECK_PLACES_LIFT - max_placed)),
        shift_bits);
}

// the integers k with k / divisor inside the preimage scaled by `scale`: the least of them, and 1 where there is one
static void lane_preimage_integer(ExactRecordProgram *program, const LanePreimage *preimage, unsigned int scale,
                                  unsigned int *least, unsigned int *fit)
{
    const unsigned int one = exact_record_constant(program, 1ULL);
    unsigned int low_floor = 0u;
    unsigned int low_ceiling = 0u;
    unsigned int high_floor = 0u;
    unsigned int high_ceiling = 0u;
    edouble_record_floor_ceiling(program, exact_record_product(program, scale, preimage->low), preimage->divisor,
                                 &low_floor, &low_ceiling);
    edouble_record_floor_ceiling(program, exact_record_product(program, scale, preimage->high), preimage->divisor,
                                 &high_floor, &high_ceiling);
    // closed: ceil(low) to floor(high); open: floor(low) + 1 to ceil(high) - 1
    *least = exact_record_select(program, preimage->odd_low, exact_record_sum(program, low_floor, one), low_ceiling);
    const unsigned int max = exact_record_select(program, preimage->odd_high,
                                                 exact_record_difference(program, high_ceiling, one), high_floor);
    *fit = exact_record_difference(program, one, exact_record_above(program, *least, max));
}

// The least decimal places p at which an integer k has k 10^-p inside the preimage, and the least such k. Each p is one
// floor; `least` counts the floors before the first that contains one, LANE_CHECK_PLACES where none does
static void lane_places_search(ExactRecordProgram *program, const LanePreimage *preimage, unsigned int *least,
                               unsigned int *chosen)
{
    const unsigned int zero = exact_record_constant(program, 0ULL);
    const unsigned int one = exact_record_constant(program, 1ULL);
    unsigned int none = one;
    unsigned int counted = zero;
    unsigned int picked = zero;
    unsigned long long power = 1ULL;
    for (unsigned int place = 0u; place < LANE_CHECK_PLACES; place += 1u)
    {
        // 10^p as one constant below 2^64, and past it as 10^19 times the rest
        const unsigned int scale =
            (place < LANE_CHECK_TENS)
                ? exact_record_constant(program, power)
                : exact_record_product(program, exact_record_constant(program, LANE_CHECK_TEN_MAX),
                                       exact_record_constant(program, lane_ten(place - (LANE_CHECK_TENS - 1u))));
        unsigned int k_least = 0u;
        unsigned int fit_count = 0u;
        lane_preimage_integer(program, preimage, scale, &k_least, &fit_count);
        const unsigned int first = exact_record_product(program, none, fit_count);
        picked = exact_record_sum(program, picked, exact_record_product(program, first, k_least));
        none = exact_record_product(program, none, exact_record_difference(program, one, fit_count));
        counted = exact_record_sum(program, counted, none);
        power = (place + 1u < LANE_CHECK_TENS) ? (power * 10ULL) : power;
    }
    *least = counted;
    *chosen = picked;
}

// The places program: the reals rounding to nearest, ties to even, store as this double. On the unit u = 2^(E - 1077)
// the double is 4M, its preimage runs from 4M - 2 (4M - 1 where M is 2^52 above the least exponent) to 4M + 2, closed
// where M is even and open where it is odd; k 10^-p lies in it exactly where k 2^s lies between 10^p times its ends,
// s = 1077 - E
static void lane_places_program(ExactRecordProgram *program, unsigned long long max_placed, unsigned int shift_bits,
                                unsigned int *least, unsigned int *chosen)
{
    const unsigned int fraction_field = exact_record_member_field(program, LANE_CHECK_MANTISSA_BITS, 0u);
    const unsigned int exponent_field =
        exact_record_member_field(program, LANE_CHECK_EXPONENT_BITS, LANE_CHECK_MANTISSA_BITS);
    const unsigned int fraction = exact_record_read_unsigned(program, fraction_field, 0u);
    const unsigned int biased = exact_record_read_unsigned(program, exponent_field, 0u);
    LanePreimage preimage;
    lane_preimage(program, fraction, biased, max_placed, shift_bits, &preimage);
    lane_places_search(program, &preimage, least, chosen);
}

// The double nearest an end of an interval, on the end's side: the least double at or above `value` where `above` is
// 1, the greatest at or below it where `above` is 0, strictly past it where `open` is 1. `value` is an integer of
// `bits_least` to `bits_least` + 2 bits on some unit, and the double comes out as M 2^s on that unit, M from 2^52 to
// 2^53 - 1
static void lane_double_at(ExactRecordProgram *program, unsigned int value, unsigned int bits_least, int above,
                           unsigned int open, unsigned int *mantissa, unsigned int *shift)
{
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int two = exact_record_constant(program, 2ULL);
    const unsigned int least_mantissa = exact_record_power_two(program, LANE_CHECK_MANTISSA_BITS);
    const unsigned int width = LANE_CHECK_MANTISSA_BITS + 1u;
    // s = bits(value) - 53
    unsigned int s = exact_record_constant(program, (unsigned long long)(bits_least - width));
    for (unsigned int more = 0u; more < 2u; more += 1u)
    {
        const unsigned int edge =
            exact_record_difference(program, exact_record_power_two(program, bits_least + more), one);
        s = exact_record_sum(program, s, exact_record_above(program, value, edge));
    }
    unsigned int floor = 0u;
    unsigned int ceiling = 0u;
    edouble_record_floor_ceiling(program, value, exact_record_two_to(program, s, LANE_CHECK_BASE_DROP_BITS), &floor,
                                 &ceiling);
    if (above)
    {
        // closed: ceil(v / 2^s); open: floor(v / 2^s) + 1; 2^53 carries into the next binade
        const unsigned int raw = exact_record_select(program, open, exact_record_sum(program, floor, one), ceiling);
        const unsigned int over = exact_record_equal(program, raw, exact_record_power_two(program, width));
        *mantissa = exact_record_select(program, over, least_mantissa, raw);
        *shift = exact_record_sum(program, s, over);
    }
    else
    {
        // closed: floor(v / 2^s); open: ceil(v / 2^s) - 1; below 2^52 it falls into the binade under
        const unsigned int raw =
            exact_record_select(program, open, exact_record_difference(program, ceiling, one), floor);
        const unsigned int under = exact_record_difference(
            program, one, exact_record_above(program, raw, exact_record_difference(program, least_mantissa, one)));
        *mantissa = exact_record_select(program, under,
                                        exact_record_sum(program, exact_record_product(program, two, raw), one), raw);
        *shift = exact_record_difference(program, s, under);
    }
}

// The divided program: x = fl(fl(d) / B), d a decimal k 10^-p and B the constant `base`. The doubles D with
// fl(D / B) = x are those in B times x's preimage, and the reals rounding to one of them run from the lower end of the
// least one's preimage to the upper end of the greatest one's, each end closed where its D's mantissa is even. On the
// unit u / 4 those ends are (4 M_least - gap) 2^s_least and (4 M_max + 2) 2^s_max, and the places search runs on them.
// `exists` is 1 where some double D divides to x
static void lane_divided_program(ExactRecordProgram *program, unsigned long long base, unsigned long long max_placed,
                                 unsigned int shift_bits, unsigned int *least, unsigned int *chosen,
                                 unsigned int *exists)
{
    const unsigned int fraction_field = exact_record_member_field(program, LANE_CHECK_MANTISSA_BITS, 0u);
    const unsigned int exponent_field =
        exact_record_member_field(program, LANE_CHECK_EXPONENT_BITS, LANE_CHECK_MANTISSA_BITS);
    const unsigned int fraction = exact_record_read_unsigned(program, fraction_field, 0u);
    const unsigned int biased = exact_record_read_unsigned(program, exponent_field, 0u);
    const unsigned int one = exact_record_constant(program, 1ULL);
    const unsigned int two = exact_record_constant(program, 2ULL);
    const unsigned int four = exact_record_constant(program, 4ULL);
    LanePreimage x;
    lane_preimage(program, fraction, biased, max_placed, shift_bits, &x);
    const unsigned int scale = exact_record_constant(program, base);
    // B x's preimage ends on u: from B (2^54 - 2) to B (2^55 + 2), bits(B) + 53 to bits(B) + 55 bits
    const unsigned int base_bits = exact_record_bits_of(base);
    unsigned int least_mantissa = 0u;
    unsigned int least_shift = 0u;
    unsigned int max_mantissa = 0u;
    unsigned int max_shift = 0u;
    lane_double_at(program, exact_record_product(program, scale, x.low), base_bits + LANE_CHECK_MANTISSA_BITS + 1u, 1,
                   x.odd_low, &least_mantissa, &least_shift);
    lane_double_at(program, exact_record_product(program, scale, x.high), base_bits + LANE_CHECK_MANTISSA_BITS + 1u, 0,
                   x.odd_high, &max_mantissa, &max_shift);
    const unsigned int least_two = exact_record_two_to(program, least_shift, LANE_CHECK_BASE_DROP_BITS);
    const unsigned int max_two = exact_record_two_to(program, max_shift, LANE_CHECK_BASE_DROP_BITS);
    *exists =
        exact_record_difference(program, one,
                                exact_record_above(program, exact_record_product(program, least_mantissa, least_two),
                                                   exact_record_product(program, max_mantissa, max_two)));
    const unsigned int narrow =
        exact_record_equal(program, least_mantissa, exact_record_power_two(program, LANE_CHECK_MANTISSA_BITS));
    LanePreimage decimal;
    decimal.low =
        exact_record_product(program,
                             exact_record_difference(program, exact_record_product(program, four, least_mantissa),
                                                     exact_record_difference(program, two, narrow)),
                             least_two);
    decimal.high = exact_record_product(
        program, exact_record_sum(program, exact_record_product(program, four, max_mantissa), two), max_two);
    decimal.odd_low = lane_odd(program, least_mantissa);
    decimal.odd_high = lane_odd(program, max_mantissa);
    decimal.divisor = exact_record_product(program, four, x.divisor);
    unsigned int counted = 0u;
    unsigned int picked = 0u;
    lane_places_search(program, &decimal, &counted, &picked);
    // where no D exists the places read as none
    *least = exact_record_select(program, *exists, counted, exact_record_constant(program, LANE_CHECK_PLACES));
    *chosen = exact_record_product(program, *exists, picked);
}

// each value's least places, LANE_CHECK_PLACES where none contains one, and its k, into `places_of` and `k_of`: of the
// value itself where `base` is 0, and of the decimal the value is that decimal over `base` where it is not. A k past 64
// bits reads as contained by none
static int lane_places(SimResults *results, const LaneColumn *column, const unsigned short *device_rebuilt,
                       unsigned long long base, unsigned char *places_of, unsigned long long *k_of)
{
    unsigned long long least_placed = 0ULL;
    unsigned long long max_placed = 0ULL;
    unsigned long long zero = 0ULL;
    unsigned long long unfinite = 0ULL;
    lane_exponents(column, &least_placed, &max_placed, &zero, &unfinite);
    if ((unfinite != 0ULL) || (zero != 0ULL) || (max_placed >= LANE_CHECK_PLACES_LIFT))
    {
        sim_check(results, 0, "the column contains no zero, no value past 2^53 and none that is not finite");
        return 0;
    }
    const unsigned int shift_bits = exact_record_bits_of(LANE_CHECK_PLACES_LIFT - least_placed) + 1u;
    ExactRecordProgram program;
    exact_record_open(&program);
    unsigned int outputs[2] = {0u, 0u};
    unsigned int exists = 0u;
    if (base == 0ULL)
    {
        lane_places_program(&program, max_placed, shift_bits, &outputs[0], &outputs[1]);
    }
    else
    {
        lane_divided_program(&program, base, max_placed, shift_bits, &outputs[0], &outputs[1], &exists);
    }
    LaneLoaded loaded;
    EngineError error;
    if (lane_load(&program, outputs, 2u, LANE_CHECK_LIMBS_PER_VALUE, 1u, &loaded, &error) == 0)
    {
        lane_error_line(results, "the places program did not load", &error);
        exact_record_close(&program);
        return 0;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    const DeviceRecordStep least_place = loaded.layout.step_table[outputs[0]];
    const DeviceRecordStep k_place = loaded.layout.step_table[outputs[1]];
    const unsigned long long values = column->values;
    const unsigned long long checked = ((s_host_lanes != 0ULL) && (s_host_lanes < values)) ? s_host_lanes : values;
    const embed_word words = (embed_word)(values * out_limbs);
    unsigned int *device_out = EMBED_NULL;
    unsigned int *const device = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int) + 4u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host =
        (unsigned int *)platform_cell_taken((embed_word)(checked * out_limbs) * EMBED_SIZEOF(unsigned int) + 4u,
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (device != EMBED_NULL) && (host != EMBED_NULL) &&
             (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&device_out));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long run_start = engine_clock_microseconds();
    if (ok)
    {
        const CycleRecordRunRequest run = {loaded.record,
                                           {(const unsigned int *)device_rebuilt, EMBED_NULL, EMBED_NULL},
                                           {values, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           values,
                                           device_out,
                                           &error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
    }
    const unsigned long long run_end = engine_clock_microseconds();
    ok = ok && (platform_device_crossed_out(device, device_out, words * EMBED_SIZEOF(unsigned int)));
    if (ok)
    {
        const CycleRecordHostRequest run = {&loaded.layout,
                                            {(const unsigned int *)column->bytes, EMBED_NULL, EMBED_NULL},
                                            {values, 0ULL, 0ULL},
                                            EMBED_NULL,
                                            checked,
                                            host,
                                            &error,
                                            0ULL};
        ok = cycle_record_run_host(&run) != CYCLE_ERROR;
    }
    if (!ok)
    {
        lane_error_line(results, "the places program's run errored", &error);
    }
    const int same = ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device, .other = host,
                                       .bytes = (embed_word)(checked * out_limbs) * EMBED_SIZEOF(unsigned int)) == 0);
    // the readings: the least places the column needs over every value, the values no p below LANE_CHECK_PLACES
    // represents, the bits of k summed, and the bits of k at the column's max places, the place every value can be
    // read at
    unsigned long long max = 0ULL;
    unsigned long long unfit = 0ULL;
    unsigned long long k_bits = 0ULL;
    unsigned long long apart = 0ULL;
    unsigned long long at_places[LANE_CHECK_PLACES + 1u];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = at_places, .bytes = EMBED_SIZEOF(at_places), .val = 0);
    unsigned long long wide = 0ULL;
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        OriorExactInteger read;
        lane_field(&device[value * out_limbs], k_place.out_offset, k_place.out_bits, &read);
        const unsigned long long k = ((unsigned long long)read.limb[1] << 32u) | read.limb[0];
        const int narrow_k = lane_bits(&read) <= 64ULL;
        wide += narrow_k ? 0ULL : 1ULL;
        lane_field(&device[value * out_limbs], least_place.out_offset, least_place.out_bits, &read);
        const unsigned long long places = narrow_k ? read.limb[0] : LANE_CHECK_PLACES;
        max = ((places < LANE_CHECK_PLACES) && (places > max)) ? places : max;
        unfit += (places >= LANE_CHECK_PLACES) ? 1ULL : 0ULL;
        at_places[(places < LANE_CHECK_PLACES) ? places : LANE_CHECK_PLACES] += 1ULL;
        places_of[value] = (unsigned char)((places < LANE_CHECK_PLACES) ? places : LANE_CHECK_PLACES);
        k_of[value] = (places < LANE_CHECK_PLACES) ? k : 0ULL;
        // strtod, correctly rounded, reads "k e-p" back, and over the base binary64 divides it, to the stored bits
        if (places < LANE_CHECK_PLACES)
        {
            k_bits += exact_record_bits_of(k);
            char text[64];
            {
                VerbaLinea buffer_line = mmgr_line_over(text, EMBED_SIZEOF(text));
                mmgr_line_decimal(&buffer_line, k, 1u);
                mmgr_line_put(&buffer_line, "e-");
                mmgr_line_decimal(&buffer_line, places, 1u);
                (void)mmgr_line_finish(&buffer_line);
            }
            double read_back = EMBED_CALL(cellul.to_double, TransfiguroCfg, .src = text, .end = EMBED_NULL);
            read_back = (base == 0ULL) ? read_back : (read_back / (double)base);
            apart += (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &read_back, .other = column->bytes + (value * 8ULL),
                                 .bytes = 8u) == 0)
                         ? 0ULL
                         : 1ULL;
        }
    }
    lane_line_decimal(results, "    places over ", (base == 0ULL) ? 1ULL : base);
    lane_line_decimal(results, ": ", program.count);
    lane_line_decimal(results, " steps, record ", (unsigned long long)loaded.layout.out_bits);
    lane_line_decimal(results, " bits; device ", run_end - run_start);
    lane_line_decimal(results, " us over ", values);
    mmgr_line_put(&results->line, " lanes; device and host records ");
    mmgr_line_put(&results->line, same ? "equal" : "DIFFER");
    lane_line_decimal(results, " over the leading ", checked);
    lane_line_end(results);
    lane_line_decimal(results, "    the max places any value needs ", max);
    lane_line_decimal(results, "; values no place below ", (unsigned long long)LANE_CHECK_PLACES);
    lane_line_decimal(results, " represents ", unfit);
    lane_line_decimal(results, "; bits of k over the column ", k_bits);
    lane_line_decimal(results, " of raw ", values * 64ULL);
    lane_line_decimal(results, ", that is ", lane_per_mille(k_bits, values * 64ULL));
    mmgr_line_put(&results->line, " per mille, floored");
    lane_line_decimal(results, "; strtod of k e-p unlike the stored bits ", apart);
    lane_line_end(results);
    mmgr_line_put(&results->line, "    values at each least places, 0 up, and none:");
    for (unsigned int place = 0u; place <= LANE_CHECK_PLACES; place += 1u)
    {
        lane_line_decimal(results, " ", at_places[place]);
    }
    lane_line_decimal(results, "; k past 64 bits, read as none ", wide);
    lane_line_end(results);
    sim_check(results, same, "the places records equal the host reference's word for word");
    sim_check(results, ok && (apart == 0ULL),
              "every represented k e-p reads back, correctly rounded, to the stored double");
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_cell_released(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    lane_release(&loaded);
    exact_record_close(&program);
    return ok;
}

// the output field at `offset`, `bits` wide, of `limbs`-limb records, as an exact integer
static void lane_field(const unsigned int *record, unsigned int offset, unsigned int bits, OriorExactInteger *value)
{
    orior_exact_zero(value);
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int from = offset + bit;
        value->limb[bit / 32u] |= ((record[from / 32u] >> (from % 32u)) & 1u) << (bit % 32u);
    }
    if (bits == 0u)
    {
        return;
    }
    const unsigned int top = bits - 1u;
    const unsigned int negative = (value->limb[top / 32u] >> (top % 32u)) & 1u;
    const unsigned int limbs = (bits + 31u) / 32u;
    if (negative != 0u)
    {
        if ((bits % 32u) != 0u)
        {
            value->limb[limbs - 1u] |= ~0u << (bits % 32u);
        }
        unsigned long long carry = 1ULL;
        for (unsigned int at = 0u; at < limbs; at += 1u)
        {
            carry += (unsigned long long)(unsigned int)~value->limb[at];
            value->limb[at] = (unsigned int)carry;
            carry >>= 32u;
        }
    }
    int any = 0;
    for (unsigned int at = 0u; at < limbs; at += 1u)
    {
        any = any || (value->limb[at] != 0u);
    }
    value->sign = any ? ((negative != 0u) ? -1 : 1) : 0;
}

// x worked out apart from the record machine, from the stored bits on the host
static void lane_expected(unsigned long long word, unsigned long long least, OriorExactInteger *value)
{
    orior_exact_zero(value);
    const unsigned long long biased = (word >> LANE_CHECK_MANTISSA_BITS) & LANE_CHECK_EXPONENT_ALL;
    const unsigned long long fraction = word & ((1ULL << LANE_CHECK_MANTISSA_BITS) - 1ULL);
    const unsigned long long mantissa = fraction | ((biased != 0ULL) ? (1ULL << LANE_CHECK_MANTISSA_BITS) : 0ULL);
    if (mantissa == 0ULL)
    {
        return;
    }
    const unsigned long long shift = ((biased == 0ULL) ? 1ULL : biased) - least;
    for (unsigned int bit = 0u; bit <= LANE_CHECK_MANTISSA_BITS; bit += 1u)
    {
        if (((mantissa >> bit) & 1ULL) != 0ULL)
        {
            const unsigned long long to = bit + shift;
            value->limb[to / 32u] |= 1u << (to % 32u);
        }
    }
    value->sign = ((word >> LANE_CHECK_SIGN_OFFSET) != 0ULL) ? -1 : 1;
}

static int lane_records(SimResults *results, const LaneColumn *column, const unsigned short *device_rebuilt)
{
    unsigned long long least = 0ULL;
    unsigned long long max = 0ULL;
    unsigned long long zero = 0ULL;
    unsigned long long unfinite = 0ULL;
    lane_exponents(column, &least, &max, &zero, &unfinite);
    lane_line_decimal(results, "    biased exponents ", least);
    lane_line_decimal(results, " to ", max);
    lane_line_decimal(results, ", zero values ", zero);
    lane_line_decimal(results, ", values not finite ", unfinite);
    lane_line_end(results);
    if ((unfinite != 0ULL) || (max < least))
    {
        sim_check(results, 0, "every value of the column is finite, and one is nonzero");
        return 0;
    }
    const unsigned int shift_bits = exact_record_bits_of(max - least) + 1u;
    ExactRecordProgram program;
    exact_record_open(&program);
    const unsigned int output = lane_program(&program, least, shift_bits);
    LaneLoaded loaded;
    EngineError error;
    if (lane_load(&program, &output, 1u, LANE_CHECK_LIMBS_PER_VALUE, 1u, &loaded, &error) == 0)
    {
        lane_error_line(results, "the program did not load", &error);
        exact_record_close(&program);
        return 0;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    const unsigned int out_offset = loaded.layout.step_table[output].out_offset;
    const unsigned int out_bits = loaded.layout.step_table[output].out_bits;
    const unsigned long long values = column->values;
    const embed_word words = (embed_word)(values * out_limbs);
    unsigned int *device_out = EMBED_NULL;
    unsigned int *const device = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int) + 4u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int) + 4u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (device != EMBED_NULL) && (host != EMBED_NULL) &&
             (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                         (void **)&device_out));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    // the lowered lanes are the program's records where they lie: four lanes, two limbs, one double
    const unsigned long long run_start = engine_clock_microseconds();
    if (ok)
    {
        const CycleRecordRunRequest run = {loaded.record,
                                           {(const unsigned int *)device_rebuilt, EMBED_NULL, EMBED_NULL},
                                           {values, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           values,
                                           device_out,
                                           &error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
    }
    const unsigned long long run_end = engine_clock_microseconds();
    // the host reference runs the leading `checked` records, and the device's sum over the same records is checked
    // against the host's. The device also sums every record
    const unsigned long long checked = ((s_host_lanes != 0ULL) && (s_host_lanes < values)) ? s_host_lanes : values;
    unsigned int device_sum[LANE_CHECK_SUM_LIMBS];
    unsigned int checked_sum[LANE_CHECK_SUM_LIMBS];
    unsigned int host_sum[LANE_CHECK_SUM_LIMBS];
    const unsigned int sum_limbs = ((out_bits + 40u + 31u) / 32u) + 1u;
    if (ok)
    {
        const CycleRecordSumRequest every = {device_out, values,    values,     out_limbs, out_offset,
                                             out_bits,   sum_limbs, device_sum, &error};
        const CycleRecordSumRequest leading = {device_out, checked,   checked,     out_limbs, out_offset,
                                               out_bits,   sum_limbs, checked_sum, &error};
        ok = (sum_limbs <= LANE_CHECK_SUM_LIMBS) && (cycle_record_sum(&every) != CYCLE_ERROR) &&
             (cycle_record_sum(&leading) != CYCLE_ERROR);
    }
    ok = ok && (platform_device_crossed_out(device, device_out, words * EMBED_SIZEOF(unsigned int)));
    const unsigned long long host_start = engine_clock_microseconds();
    if (ok)
    {
        const CycleRecordHostRequest run = {&loaded.layout,
                                            {(const unsigned int *)column->bytes, EMBED_NULL, EMBED_NULL},
                                            {values, 0ULL, 0ULL},
                                            EMBED_NULL,
                                            checked,
                                            host,
                                            &error,
                                            0ULL};
        ok = cycle_record_run_host(&run) != CYCLE_ERROR;
    }
    const unsigned long long host_end = engine_clock_microseconds();
    if (ok)
    {
        const CycleRecordSumRequest sum = {host,     checked,   checked,  out_limbs, out_offset,
                                           out_bits, sum_limbs, host_sum, &error};
        ok = cycle_record_sum_host(&sum) != CYCLE_ERROR;
    }
    if (!ok)
    {
        lane_error_line(results, "the program's run or sum errored", &error);
    }
    const int same = ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device, .other = host,
                                       .bytes = (embed_word)(checked * out_limbs) * EMBED_SIZEOF(unsigned int)) == 0);
    const int sums_same = ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = checked_sum, .other = host_sum,
                                            .bytes = sum_limbs * EMBED_SIZEOF(unsigned int)) == 0);
    unsigned long long apart = 0ULL;
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        unsigned long long word = 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &word, .src = column->bytes + (value * 8ULL), .bytes = 8u);
        OriorExactInteger read;
        OriorExactInteger wanted;
        lane_field(&device[value * out_limbs], out_offset, out_bits, &read);
        lane_expected(word, least, &wanted);
        apart += (orior_exact_equal(&read, &wanted) != 0) ? 0ULL : 1ULL;
    }
    lane_line_decimal(results, "    x: ", program.count);
    lane_line_decimal(results, " steps, record ", out_bits);
    lane_line_decimal(results, " bits in ", out_limbs);
    lane_line_decimal(results, " limbs; device ", run_end - run_start);
    lane_line_decimal(results, " us over ", values);
    lane_line_decimal(results, " lanes, host ", host_end - host_start);
    lane_line_decimal(results, " us over the leading ", checked);
    mmgr_line_put(&results->line, "; device and host records ");
    mmgr_line_put(&results->line, same ? "equal" : "DIFFER");
    mmgr_line_put(&results->line, ", sums ");
    mmgr_line_put(&results->line, sums_same ? "equal" : "DIFFER");
    lane_line_decimal(results, "; records unlike x from the bits ", apart);
    lane_line_end(results);
    mmgr_line_put(&results->line, "    sum of x, hexadecimal, high limb first: ");
    for (unsigned int limb = sum_limbs; limb > 0u; limb -= 1u)
    {
        mmgr_line_hex(&results->line, device_sum[limb - 1u], 8u);
    }
    lane_line_end(results);
    sim_check(results, same, "the device's x records equal the host reference's word for word");
    sim_check(results, sums_same, "the device's sum of x equals the host's");
    sim_check(results, ok && (apart == 0ULL), "every x equals M 2^(E - E_min) worked out from the stored bits");
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_cell_released(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    lane_release(&loaded);
    exact_record_close(&program);
    return ok;
}

// the form a value takes on its column's units: the integer on the first unit, a decimal on the second, a decimal
// divided by one of the LANE_CHECK_DIVISORS bases, or its stored lanes retained
#define LANE_CHECK_FORM_UNIT 0u
#define LANE_CHECK_FORM_DECIMAL 1u
#define LANE_CHECK_FORM_DIVIDED 2u
#define LANE_CHECK_FORM_RETAINED (LANE_CHECK_FORM_DIVIDED + LANE_CHECK_DIVISORS)

// a form plane's lane where each value is on its own places: its form, and LANE_CHECK_FORMS times its places
#define LANE_CHECK_FORMS (LANE_CHECK_FORM_RETAINED + 1u)

// the bases a decimal is divided by in binary64 before it is stored, as the libraries that write percentages and
// per-mille scales divide
#define LANE_CHECK_DIVISORS 2u
static const unsigned long long LANE_CHECK_DIVISOR[LANE_CHECK_DIVISORS] = {100ULL, 999ULL};

// the column each intensity's row base is read from, and the intensities' column
#define LANE_CHECK_BASE_PATH "base_peak_intensity"
#define LANE_CHECK_INTENSITIES 2u

// A column on a unit: `unit` stores each value's integer on it, and a value `forms` flags is retained as its stored
// lanes besides, its integer located among the others so their run is not broken. Each 16-bit plane of the integers,
// the flags, and the retained lanes as rows of four go through the tower and compression and back, each checked against
// what went in, and the coded bits of all of them are summed into `coded` and printed against the column's raw bits
static int lane_unit_code(SimResults *results, const LaneColumn *column, const unsigned long long *unit,
                          const unsigned char *forms, unsigned long long *coded)
{
    const unsigned long long values = column->values;
    const unsigned long long raw = values * 64ULL;
    unsigned short *const plane = (unsigned short *)platform_cell_taken(
        (embed_word)(values * 2ULL) + 2u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *const codes = (unsigned short *)platform_cell_taken(
        (embed_word)(values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned short *device = EMBED_NULL;
    int ok =
        (plane != EMBED_NULL) && (codes != EMBED_NULL) &&
        (platform_device_room_taken((embed_word)(values * 8ULL), platform_place_g_program_owner, 1, (void **)&device));
    unsigned long long coded_values = 0ULL;
    unsigned long long widest = 0ULL;
    unsigned int formed = 0u;
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        widest |= unit[value];
        formed |= forms[value];
        if (forms[value] == LANE_CHECK_FORM_RETAINED)
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = codes + (coded_values * LANE_CHECK_LANES_PER_VALUE),
                       .src = column->bytes + (value * 8ULL), .bytes = 8u);
            coded_values += 1ULL;
        }
    }
    const unsigned int plane_count = (widest == 0ULL) ? 1u : ((exact_record_bits_of(widest) + 15u) / 16u);
    const unsigned long long line[4] = {1ULL, 1ULL, 1ULL, values};
    unsigned long long plane_bits[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    *coded = 0ULL;
    for (unsigned int each = 0u; ok && (each < plane_count); each += 1u)
    {
        for (unsigned long long value = 0ULL; value < values; value += 1ULL)
        {
            plane[value] = (unsigned short)(unit[value] >> (16u * each));
        }
        const unsigned short *rebuilt = EMBED_NULL;
        ok = (platform_device_crossed_into(device, plane, (embed_word)(values * 2ULL))) &&
             lane_round_trip(results, device, plane, line, &plane_bits[each], &rebuilt, EMBED_NULL, 0u, 1);
        *coded += plane_bits[each];
    }
    unsigned long long flag_bits = 0ULL;
    unsigned long long coded_bits = 0ULL;
    if (ok && (formed != 0u))
    {
        for (unsigned long long value = 0ULL; value < values; value += 1ULL)
        {
            plane[value] = forms[value];
        }
        const unsigned short *rebuilt = EMBED_NULL;
        ok = (platform_device_crossed_into(device, plane, (embed_word)(values * 2ULL))) &&
             lane_round_trip(results, device, plane, line, &flag_bits, &rebuilt, EMBED_NULL, 0u, 1);
        *coded += flag_bits;
    }
    if (ok && (coded_values != 0ULL))
    {
        const unsigned short *rebuilt = EMBED_NULL;
        const unsigned long long rows[4] = {1ULL, 1ULL, coded_values, LANE_CHECK_LANES_PER_VALUE};
        ok = (platform_device_crossed_into(device, codes, (embed_word)(coded_values * 8ULL))) &&
             lane_round_trip(results, device, codes, rows, &coded_bits, &rebuilt, EMBED_NULL, 0u, 1);
        *coded += coded_bits;
    }
    if (ok)
    {
        lane_line_decimal(results, " planes ", plane_count);
        mmgr_line_put(&results->line, " coded");
        for (unsigned int each = 0u; each < plane_count; each += 1u)
        {
            lane_line_decimal(results, " ", plane_bits[each]);
        }
        lane_line_decimal(results, " bits; retained values ", coded_values);
        lane_line_decimal(results, ", forms coded ", flag_bits);
        lane_line_decimal(results, " bits, retained lanes coded ", coded_bits);
        lane_line_decimal(results, " bits; all ", *coded);
        lane_line_decimal(results, " of raw ", raw);
        lane_line_decimal(results, ", that is ", lane_per_mille(*coded, raw));
        mmgr_line_put(&results->line, " per mille, floored");
        lane_line_end(results);
    }
    platform_device_given(device, platform_place_g_program_owner);
    platform_cell_released(plane, platform_place_g_program_owner);
    platform_cell_released(codes, platform_place_g_program_owner);
    return ok;
}

// One unit for the column, 10^-P. A value of P places or fewer is the integer k 10^(P - p) on it; a value of more
// places, or of none below LANE_CHECK_PLACES, is retained, and positioned among the integers at its floor on the unit
static int lane_decimal_trips(SimResults *results, const LaneColumn *column, const unsigned char *places_of,
                              const unsigned long long *k_of)
{
    unsigned long long ten[LANE_CHECK_TENS];
    ten[0] = 1ULL;
    for (unsigned int power = 1u; power < LANE_CHECK_TENS; power += 1u)
    {
        ten[power] = ten[power - 1u] * 10ULL;
    }
    const unsigned long long values = column->values;
    unsigned long long *const unit = (unsigned long long *)platform_cell_taken(
        (embed_word)(values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const forms = (unsigned char *)platform_cell_taken(
        (embed_word)values + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = (unit != EMBED_NULL) && (forms != EMBED_NULL);
    unsigned int max = 0u;
    for (unsigned long long value = 0ULL; value < values; value += 1ULL)
    {
        max = ((places_of[value] < LANE_CHECK_PLACES) && (places_of[value] > max)) ? places_of[value] : max;
    }
    unsigned long long fewest = ~0ULL;
    unsigned int fewest_unit = 0u;
    for (unsigned int unit_places = 0u; ok && (unit_places <= max) && (unit_places < LANE_CHECK_TENS);
         unit_places += 1u)
    {
        int fits = 1;
        for (unsigned long long value = 0ULL; fits && (value < values); value += 1ULL)
        {
            const unsigned int places = places_of[value];
            forms[value] = (places > unit_places) ? LANE_CHECK_FORM_RETAINED : LANE_CHECK_FORM_UNIT;
            if (places <= unit_places)
            {
                const unsigned long long scale = ten[unit_places - places];
                fits = k_of[value] <= (~0ULL / scale);
                unit[value] = k_of[value] * scale;
            }
            else if (places < LANE_CHECK_PLACES)
            {
                const unsigned int down = places - unit_places;
                unit[value] = (down < LANE_CHECK_TENS) ? (k_of[value] / ten[down]) : 0ULL;
            }
            else
            {
                double x = 0.0;
                EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &x, .src = column->bytes + (value * 8ULL), .bytes = 8u);
                const double on_unit = x * (double)ten[unit_places];
                fits = (on_unit >= 0.0) && (on_unit < 1.8e19);
                unit[value] = fits ? (unsigned long long)on_unit : 0ULL;
            }
        }
        if (!fits)
        {
            break;
        }
        lane_line_decimal(results, "    on 10^-", unit_places);
        mmgr_line_ch(&results->line, ':');
        unsigned long long coded = 0ULL;
        ok = lane_unit_code(results, column, unit, forms, &coded);
        if (ok && (coded < fewest))
        {
            fewest = coded;
            fewest_unit = unit_places;
        }
    }
    if (fewest != ~0ULL)
    {
        lane_line_decimal(results, "    the fewest bits on one unit: 10^-", fewest_unit);
        lane_line_decimal(results, ", ", fewest);
        lane_line_decimal(results, " bits, that is ", lane_per_mille(fewest, values * 64ULL));
        mmgr_line_put(&results->line, " per mille of raw, floored");
        lane_line_end(results);
    }
    // each value on its own places: k at its own p, and p beside the form in the form plane
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        const unsigned int places = places_of[value];
        const int places_fit = places < LANE_CHECK_PLACES;
        unit[value] = places_fit ? k_of[value] : 0ULL;
        forms[value] =
            places_fit ? (unsigned char)(LANE_CHECK_FORM_UNIT + (LANE_CHECK_FORMS * places)) : LANE_CHECK_FORM_RETAINED;
    }
    if (ok)
    {
        mmgr_line_put(&results->line, "    on each value's own places:");
        unsigned long long own = 0ULL;
        ok = lane_unit_code(results, column, unit, forms, &own);
    }
    sim_check(results, ok, "every unit's planes, flags and retained lanes lift, code, decode and lower");
    platform_cell_released(unit, platform_place_g_program_owner);
    platform_cell_released(forms, platform_place_g_program_owner);
    return ok;
}

// The counts program: x = c / B correctly rounded, B the row's base, an integer of member 1 read as its stored double,
// and c the integer in B times x's preimage. `outputs` is 1 where B is a whole number from 1 to 2^53 and such a c
// exists, and `count` is c there and 0 elsewhere
static void lane_counts_program(ExactRecordProgram *program, unsigned long long max_placed, unsigned int shift_bits,
                                unsigned int *outputs, unsigned int *count)
{
    const unsigned int fraction_field = exact_record_member_field(program, LANE_CHECK_MANTISSA_BITS, 0u);
    const unsigned int exponent_field =
        exact_record_member_field(program, LANE_CHECK_EXPONENT_BITS, LANE_CHECK_MANTISSA_BITS);
    const unsigned int fraction = exact_record_read_unsigned(program, fraction_field, 0u);
    const unsigned int biased = exact_record_read_unsigned(program, exponent_field, 0u);
    const unsigned int base_fraction = exact_record_read_unsigned(program, fraction_field, 1u);
    const unsigned int base_biased = exact_record_read_unsigned(program, exponent_field, 1u);
    const unsigned int zero = exact_record_constant(program, 0ULL);
    const unsigned int one = exact_record_constant(program, 1ULL);
    LanePreimage preimage;
    lane_preimage(program, fraction, biased, max_placed, shift_bits, &preimage);
    // B is 1 to 2^53 where its biased exponent is 1023 to 1075, and whole where 2^(1075 - E) divides its mantissa
    const unsigned int base_least = exact_record_constant(program, LANE_CHECK_BASE_BIASED_LEAST - 1ULL);
    const unsigned int base_max = exact_record_constant(program, LANE_CHECK_BASE_BIASED_MAX);
    const unsigned int in_range =
        exact_record_product(program, exact_record_above(program, base_biased, base_least),
                             exact_record_difference(program, one, exact_record_above(program, base_biased, base_max)));
    const unsigned int base_mantissa =
        exact_record_sum(program, base_fraction, exact_record_power_two(program, LANE_CHECK_MANTISSA_BITS));
    const unsigned int drop =
        exact_record_select(program, in_range, exact_record_difference(program, base_max, base_biased), zero);
    const unsigned int step = exact_record_two_to(program, drop, LANE_CHECK_BASE_DROP_BITS);
    const unsigned int base = exact_record_quotient(program, base_mantissa, step);
    const unsigned int whole = exact_record_equal(program, exact_record_product(program, base, step), base_mantissa);
    unsigned int least = 0u;
    unsigned int found = 0u;
    lane_preimage_integer(program, &preimage, base, &least, &found);
    *outputs = exact_record_product(program, exact_record_product(program, in_range, whole), found);
    *count = exact_record_product(program, *outputs, least);
}

// Each intensity read against its row's base: the counts program runs on the device over every value, member 0 the
// lowered lanes and member 1 the base column's stored doubles, the index naming each value's own row's base, and a
// row with no base reads a 0 positioned past the column's end. The host reference runs the leading values, every
// represented c is read back through c / B in binary64 against the stored double, and the counts go through
// lane_unit_code
static int lane_counts(SimResults *results, const LaneColumn *column, const LaneColumn *bases,
                       const unsigned short *device_rebuilt, const unsigned char *const *places_of,
                       const unsigned long long *const *k_of)
{
    if (bases->rows != column->rows)
    {
        sim_check(results, 0, "the base column has the intensities' rows");
        return 0;
    }
    unsigned long long least_placed = 0ULL;
    unsigned long long max_placed = 0ULL;
    unsigned long long zero = 0ULL;
    unsigned long long unfinite = 0ULL;
    lane_exponents(column, &least_placed, &max_placed, &zero, &unfinite);
    const unsigned int shift_bits = exact_record_bits_of(LANE_CHECK_PLACES_LIFT - least_placed) + 1u;
    ExactRecordProgram program;
    exact_record_open(&program);
    unsigned int outputs[2] = {0u, 0u};
    lane_counts_program(&program, max_placed, shift_bits, &outputs[0], &outputs[1]);
    LaneLoaded loaded;
    EngineError error;
    if (lane_load(&program, outputs, 2u, LANE_CHECK_LIMBS_PER_VALUE, 2u, &loaded, &error) == 0)
    {
        lane_error_line(results, "the counts program did not load", &error);
        exact_record_close(&program);
        return 0;
    }
    const unsigned int out_limbs = loaded.layout.out_limbs;
    const DeviceRecordStep output_place = loaded.layout.step_table[outputs[0]];
    const DeviceRecordStep count_place = loaded.layout.step_table[outputs[1]];
    const unsigned long long values = column->values;
    const unsigned long long checked = ((s_host_lanes != 0ULL) && (s_host_lanes < values)) ? s_host_lanes : values;
    // the bases, and a 0 past them for a row with none; each value's index pair, its own record and its row's base
    const unsigned long long base_records = bases->values + 1ULL;
    unsigned char *const base_bytes = (unsigned char *)platform_cell_cleared(
        (embed_word)(base_records * 8ULL), 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const index =
        (unsigned int *)platform_cell_taken((embed_word)(values * 2ULL) * EMBED_SIZEOF(unsigned int) + 8u,
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    const embed_word words = (embed_word)(values * out_limbs);
    unsigned int *const device = (unsigned int *)platform_cell_taken(
        words * EMBED_SIZEOF(unsigned int) + 4u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host =
        (unsigned int *)platform_cell_taken((embed_word)(checked * out_limbs) * EMBED_SIZEOF(unsigned int) + 4u,
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *device_out = EMBED_NULL;
    unsigned int *device_bases = EMBED_NULL;
    unsigned int *device_index = EMBED_NULL;
    int ok = (base_bytes != EMBED_NULL) && (index != EMBED_NULL) && (device != EMBED_NULL) && (host != EMBED_NULL);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = base_bytes, .src = bases->bytes,
                   .bytes = (embed_word)(bases->values * 8ULL));
        for (unsigned long long row = 0ULL; row < column->rows; row += 1ULL)
        {
            const int present = bases->row_start[row + 1ULL] > bases->row_start[row];
            const unsigned int base_record = (unsigned int)(present ? bases->row_start[row] : bases->values);
            for (unsigned long long value = column->row_start[row]; value < column->row_start[row + 1ULL];
                 value += 1ULL)
            {
                index[value * 2ULL] = (unsigned int)value;
                index[(value * 2ULL) + 1ULL] = base_record;
            }
        }
    }
    ok = ok &&
         (platform_device_room_taken(words * EMBED_SIZEOF(unsigned int), platform_place_g_program_owner, 1,
                                     (void **)&device_out)) &&
         (platform_device_room_taken((embed_word)(base_records * 8ULL), platform_place_g_program_owner, 1,
                                     (void **)&device_bases)) &&
         (platform_device_room_taken((embed_word)(values * 2ULL) * EMBED_SIZEOF(unsigned int),
                                     platform_place_g_program_owner, 1, (void **)&device_index)) &&
         (platform_device_crossed_into(device_bases, base_bytes, (embed_word)(base_records * 8ULL))) &&
         (platform_device_crossed_into(device_index, index, (embed_word)(values * 2ULL) * EMBED_SIZEOF(unsigned int)));
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long run_start = engine_clock_microseconds();
    if (ok)
    {
        const CycleRecordRunRequest run = {loaded.record,
                                           {(const unsigned int *)device_rebuilt, device_bases, EMBED_NULL},
                                           {values, base_records, 0ULL},
                                           device_index,
                                           values,
                                           device_out,
                                           &error};
        ok = cycle_record_run(&run) != CYCLE_ERROR;
    }
    const unsigned long long run_end = engine_clock_microseconds();
    ok = ok && (platform_device_crossed_out(device, device_out, words * EMBED_SIZEOF(unsigned int)));
    if (ok)
    {
        const CycleRecordHostRequest run = {
            &loaded.layout,
            {(const unsigned int *)column->bytes, (const unsigned int *)base_bytes, EMBED_NULL},
            {values, base_records, 0ULL},
            index,
            checked,
            host,
            &error,
            0ULL};
        ok = cycle_record_run_host(&run) != CYCLE_ERROR;
    }
    if (!ok)
    {
        lane_error_line(results, "the counts program's run errored", &error);
    }
    const int same = ok && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device, .other = host,
                                       .bytes = (embed_word)(checked * out_limbs) * EMBED_SIZEOF(unsigned int)) == 0);
    unsigned long long *const unit = (unsigned long long *)platform_cell_taken(
        (embed_word)(values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const forms = (unsigned char *)platform_cell_taken(
        (embed_word)values + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (unit != EMBED_NULL) && (forms != EMBED_NULL);
    unsigned long long count = 0ULL;
    unsigned long long apart = 0ULL;
    unsigned long long count_bits = 0ULL;
    unsigned long long widest = 0ULL;
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        OriorExactInteger read;
        lane_field(&device[value * out_limbs], output_place.out_offset, output_place.out_bits, &read);
        const int nonzero = read.limb[0] != 0u;
        lane_field(&device[value * out_limbs], count_place.out_offset, count_place.out_bits, &read);
        const unsigned long long c = ((unsigned long long)read.limb[1] << 32u) | read.limb[0];
        unit[value] = c;
        forms[value] = nonzero ? LANE_CHECK_FORM_UNIT : LANE_CHECK_FORM_RETAINED;
        if (nonzero)
        {
            count += 1ULL;
            count_bits += lane_bits(&read);
            widest = (c > widest) ? c : widest;
            double x = 0.0;
            double base = 0.0;
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &x, .src = column->bytes + (value * 8ULL), .bytes = 8u);
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = &base,
                       .src = base_bytes + ((unsigned long long)index[(value * 2ULL) + 1ULL] * 8ULL), .bytes = 8u);
            const double read_back = (double)c / base;
            apart +=
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &read_back, .other = &x, .bytes = 8u) == 0) ? 0ULL : 1ULL;
        }
    }
    lane_line_decimal(results, "    counts: ", program.count);
    lane_line_decimal(results, " steps, record ", (unsigned long long)loaded.layout.out_bits);
    lane_line_decimal(results, " bits; device ", run_end - run_start);
    lane_line_decimal(results, " us over ", values);
    mmgr_line_put(&results->line, " values; device and host records ");
    mmgr_line_put(&results->line, same ? "equal" : "DIFFER");
    lane_line_decimal(results, " over the leading ", checked);
    lane_line_end(results);
    lane_line_decimal(results, "    rows with a base ", bases->values);
    lane_line_decimal(results, " of ", bases->rows);
    lane_line_decimal(results, "; values a whole c over the base represents ", count);
    lane_line_decimal(results, " of ", values);
    lane_line_decimal(results, "; the widest c ", widest);
    lane_line_decimal(results, ", bits of c over them ", count_bits);
    lane_line_decimal(results, "; c / B unlike the stored double ", apart);
    lane_line_end(results);
    sim_check(results, same, "the counts records equal the host reference's word for word");
    sim_check(results, ok && (apart == 0ULL), "every represented c over its base reads back to the stored double");
    unsigned long long coded = 0ULL;
    if (ok)
    {
        mmgr_line_put(&results->line, "    on each row's 1 / B:");
        ok = lane_unit_code(results, column, unit, forms, &coded);
        sim_check(results, ok, "the counts' planes, flags and retained lanes lift, code, decode and lower");
    }
    if (ok)
    {
        const unsigned long long base_raw = bases->values * 64ULL;
        lane_line_decimal(results, "    with the bases at their raw ", base_raw);
        lane_line_decimal(results, " bits: ", coded + base_raw);
        lane_line_decimal(results, ", that is ", lane_per_mille(coded + base_raw, values * 64ULL));
        mmgr_line_put(&results->line, " per mille of the intensities' raw, floored");
        lane_line_end(results);
    }
    // a value no whole c over a base represents, read on 10^-P where P places represent it
    unsigned long long ten[LANE_CHECK_TENS];
    ten[0] = 1ULL;
    for (unsigned int power = 1u; power < LANE_CHECK_TENS; power += 1u)
    {
        ten[power] = ten[power - 1u] * 10ULL;
    }
    unsigned long long *const second = (unsigned long long *)platform_cell_taken(
        (embed_word)(values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const form = (unsigned char *)platform_cell_taken(
        (embed_word)values + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    ok = ok && (second != EMBED_NULL) && (form != EMBED_NULL);
    unsigned long long fewest = ~0ULL;
    unsigned int fewest_unit = 0u;
    for (unsigned int unit_places = 0u; ok && (unit_places < LANE_CHECK_TENS); unit_places += 1u)
    {
        // the value itself as a decimal first, then the decimal it is over each divisor in turn
        unsigned long long taken[1u + LANE_CHECK_DIVISORS];
        EMBED_CALL(memor.set, MemoriaCfg, .dst = taken, .bytes = EMBED_SIZEOF(taken), .val = 0);
        for (unsigned long long value = 0ULL; value < values; value += 1ULL)
        {
            second[value] = unit[value];
            form[value] = forms[value];
            for (unsigned int each = 0u; (form[value] == LANE_CHECK_FORM_RETAINED) && (each <= LANE_CHECK_DIVISORS);
                 each += 1u)
            {
                const unsigned int places = places_of[each][value];
                if ((places <= unit_places) && (k_of[each][value] <= (~0ULL / ten[unit_places - places])))
                {
                    second[value] = k_of[each][value] * ten[unit_places - places];
                    form[value] = (each == 0u) ? LANE_CHECK_FORM_DECIMAL : (LANE_CHECK_FORM_DIVIDED + each - 1u);
                    taken[each] += 1ULL;
                }
            }
        }
        lane_line_decimal(results, "    on 1 / B, else 10^-", unit_places);
        lane_line_decimal(results, " for ", taken[0]);
        for (unsigned int each = 0u; each < LANE_CHECK_DIVISORS; each += 1u)
        {
            lane_line_decimal(results, ", over ", LANE_CHECK_DIVISOR[each]);
            lane_line_decimal(results, " for ", taken[1u + each]);
        }
        mmgr_line_put(&results->line, ":");
        unsigned long long both = 0ULL;
        ok = lane_unit_code(results, column, second, form, &both);
        if (ok && (both < fewest))
        {
            fewest = both;
            fewest_unit = unit_places;
        }
    }
    if (ok && (fewest != ~0ULL))
    {
        const unsigned long long base_raw = bases->values * 64ULL;
        lane_line_decimal(results, "    the fewest: on 1 / B, else 10^-", fewest_unit);
        lane_line_decimal(results, ", with the bases at their raw: ", fewest + base_raw);
        lane_line_decimal(results, " bits, that is ", lane_per_mille(fewest + base_raw, values * 64ULL));
        mmgr_line_put(&results->line, " per mille of the intensities' raw, floored");
        lane_line_end(results);
    }
    // each value on its own places: c over its base, else the first decimal form that represents it at its own p, and p
    // beside the form in the form plane
    for (unsigned long long value = 0ULL; ok && (value < values); value += 1ULL)
    {
        second[value] = unit[value];
        form[value] = forms[value];
        for (unsigned int each = 0u; (form[value] == LANE_CHECK_FORM_RETAINED) && (each <= LANE_CHECK_DIVISORS);
             each += 1u)
        {
            const unsigned int places = places_of[each][value];
            if (places < LANE_CHECK_PLACES)
            {
                second[value] = k_of[each][value];
                form[value] =
                    (unsigned char)(((each == 0u) ? LANE_CHECK_FORM_DECIMAL : (LANE_CHECK_FORM_DIVIDED + each - 1u)) +
                                    (LANE_CHECK_FORMS * places));
            }
        }
    }
    if (ok)
    {
        mmgr_line_put(&results->line, "    on 1 / B, else each value's own places:");
        unsigned long long own = 0ULL;
        ok = lane_unit_code(results, column, second, form, &own);
        const unsigned long long base_raw = bases->values * 64ULL;
        lane_line_decimal(results, "    on its own places, with the bases at their raw: ", own + base_raw);
        lane_line_decimal(results, " bits, that is ", lane_per_mille(own + base_raw, values * 64ULL));
        mmgr_line_put(&results->line, " per mille of the intensities' raw, floored");
        lane_line_end(results);
    }
    sim_check(results, ok, "the counts and decimals' planes, forms and retained lanes lift, code, decode and lower");
    platform_cell_released(second, platform_place_g_program_owner);
    platform_cell_released(form, platform_place_g_program_owner);
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_device_given(device_bases, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    platform_cell_released(base_bytes, platform_place_g_program_owner);
    platform_cell_released(index, platform_place_g_program_owner);
    platform_cell_released(device, platform_place_g_program_owner);
    platform_cell_released(host, platform_place_g_program_owner);
    platform_cell_released(unit, platform_place_g_program_owner);
    platform_cell_released(forms, platform_place_g_program_owner);
    lane_release(&loaded);
    exact_record_close(&program);
    return ok;
}

int program_main(int count, char **arguments)
{
    char capacity[SIM_LINE_CAPACITY];
    SimResults results;
    sim_open(&results, capacity);
    if (count < 2)
    {
        mmgr_line_put(&results.line, "usage: lane_check FILE.parquet [HOST_LANES [COLUMN]]\n"
                                     "  HOST_LANES: the leading records the host reference checks, every one where it"
                                     " is not given or is 0\n"
                                     "  COLUMN: 0 precursor_mz, 1 ms2_mzs, 2 the intensities; every column where it"
                                     " is not given\n");
        sim_flush(&results);
        return 2;
    }
    s_host_lanes = (count > 2) ? (unsigned long long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg, .src = arguments[2],
                                                                .end = EMBED_NULL, .base = 10)
                               : 0ULL;
    s_column = (count > 3) ? (unsigned int)(unsigned long)EMBED_CALL(cellul.to_ulong_in, TransfiguroCfg,
                                                                     .src = arguments[3], .end = EMBED_NULL, .base = 10)
                           : LANE_CHECK_COLUMNS;
    const CasmiParquetFooterRead footer = {arguments[1], &s_footer};
    if (casmi_parquet_footer_read(&footer) < 0LL)
    {
        mmgr_line_put(&results.line, "  the parquet footer did not read\n");
        sim_flush(&results);
        return 1;
    }
    LaneColumn columns[LANE_CHECK_COLUMNS];
    unsigned long long widest = 0ULL;
    for (unsigned int each = 0u; each < LANE_CHECK_COLUMNS; each += 1u)
    {
        if (lane_column_read(arguments[1], LANE_CHECK_COLUMN_PATH[each], &columns[each]) == 0)
        {
            mmgr_line_put(&results.line, "  a column did not read: ");
            mmgr_line_put(&results.line, LANE_CHECK_COLUMN_PATH[each]);
            lane_line_end(&results);
            return 1;
        }
        widest = (columns[each].values > widest) ? columns[each].values : widest;
    }
    LaneColumn bases;
    if (lane_column_read(arguments[1], LANE_CHECK_BASE_PATH, &bases) == 0)
    {
        mmgr_line_put(&results.line, "  a column did not read: " LANE_CHECK_BASE_PATH);
        lane_line_end(&results);
        return 1;
    }
    const unsigned long long widest_lanes = widest * LANE_CHECK_LANES_PER_VALUE;
    const unsigned long long declared = (2ULL * widest_lanes * EMBED_SIZEOF(unsigned short)) +
                                        tower_reserve_bytes(widest_lanes) +
                                        (widest * 4ULL * EMBED_SIZEOF(unsigned int));
    if (sim_job_submit(&results, "lane_check", count, arguments, declared) == 0)
    {
        return sim_close(&results, "lane check");
    }
    // the tower's pool, taken once for the widest column before the columns run
    EngineError reserve_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &reserve_error, .bytes = EMBED_SIZEOF(reserve_error), .val = 0);
    sim_check(&results, tower_reserve(widest_lanes, 0u, &reserve_error),
              "the tower reserves its pool once, for the widest column");
    for (unsigned int each = 0u; each < LANE_CHECK_COLUMNS; each += 1u)
    {
        if ((s_column < LANE_CHECK_COLUMNS) && (each != s_column))
        {
            platform_cell_released(columns[each].bytes, platform_place_g_program_owner);
            platform_cell_released(columns[each].row_start, platform_place_g_program_owner);
            continue;
        }
        const LaneColumn *const column = &columns[each];
        const unsigned long long lanes = column->values * LANE_CHECK_LANES_PER_VALUE;
        mmgr_line_put(&results.line, "  ");
        mmgr_line_put(&results.line, LANE_CHECK_COLUMN_PATH[each]);
        lane_line_decimal(&results, ": ", column->values);
        lane_line_decimal(&results, " values, ", lanes);
        mmgr_line_put(&results.line, " lanes");
        lane_line_end(&results);
        sim_check(&results, lane_reading(&results, column), "the column's values sort");
        unsigned short *device_lanes = EMBED_NULL;
        const int placed = (platform_device_room_taken((embed_word)(lanes * 2ULL), platform_place_g_program_owner, 1,
                                                       (void **)&device_lanes)) &&
                           (platform_device_crossed_into(device_lanes, column->bytes, (embed_word)(lanes * 2ULL)));
        sim_check(&results, placed, "the stored lanes reach the device");
        // the places of each value itself, then, for the intensities, of the decimal it is over each divisor
        unsigned char *places_of[1u + LANE_CHECK_DIVISORS];
        unsigned long long *k_of[1u + LANE_CHECK_DIVISORS];
        int allocated = 1;
        for (unsigned int form = 0u; form <= LANE_CHECK_DIVISORS; form += 1u)
        {
            places_of[form] = (unsigned char *)platform_cell_taken(
                (embed_word)column->values + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            k_of[form] = (unsigned long long *)platform_cell_taken(
                (embed_word)(column->values * 8ULL) + 8u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            allocated = allocated && (places_of[form] != EMBED_NULL) && (k_of[form] != EMBED_NULL);
        }
        int places_read = 0;
        for (unsigned int layout = 0u; placed && (layout < LANE_CHECK_LAYOUTS); layout += 1u)
        {
            const unsigned long long line[4] = {1ULL, 1ULL, 1ULL, lanes};
            const unsigned long long rows[4] = {1ULL, 1ULL, column->values, LANE_CHECK_LANES_PER_VALUE};
            const unsigned long long *const extent = (layout == 0u) ? line : rows;
            mmgr_line_put(&results.line, "   ");
            mmgr_line_put(&results.line, LANE_CHECK_LAYOUT_NAME[layout]);
            lane_line_end(&results);
            unsigned long long bits = 0ULL;
            const unsigned short *device_rebuilt = EMBED_NULL;
            const int tripped = lane_round_trip(&results, device_lanes, (const unsigned short *)column->bytes, extent,
                                                &bits, &device_rebuilt, EMBED_NULL, 0u, 0);
            sim_check(&results, tripped, "the lattice lifts, codes, decodes and lowers");
            if (tripped && (layout == (LANE_CHECK_LAYOUTS - 1u)))
            {
                (void)lane_records(&results, column, device_rebuilt);
                places_read = allocated && lane_places(&results, column, device_rebuilt, 0ULL, places_of[0], k_of[0]);
                if (places_read && (each == LANE_CHECK_INTENSITIES))
                {
                    for (unsigned int divisor = 0u; places_read && (divisor < LANE_CHECK_DIVISORS); divisor += 1u)
                    {
                        places_read = lane_places(&results, column, device_rebuilt, LANE_CHECK_DIVISOR[divisor],
                                                  places_of[1u + divisor], k_of[1u + divisor]);
                    }
                    (void)(places_read && lane_counts(&results, column, &bases, device_rebuilt,
                                                      (const unsigned char *const *)places_of,
                                                      (const unsigned long long *const *)k_of));
                }
            }
        }
        if (places_read)
        {
            mmgr_line_put(&results.line, "   the values on one decimal unit");
            lane_line_end(&results);
            (void)lane_decimal_trips(&results, column, places_of[0], k_of[0]);
        }
        for (unsigned int form = 0u; form <= LANE_CHECK_DIVISORS; form += 1u)
        {
            platform_cell_released(places_of[form], platform_place_g_program_owner);
            platform_cell_released(k_of[form], platform_place_g_program_owner);
        }
        // the same lanes as planes: plane j contains lane j of every value, in value order. Each significance lies
        // beside its own type; positioned once as four rows and once as four lattices of their own
        unsigned short *const planes = (unsigned short *)platform_cell_taken(
            (embed_word)(lanes * 2ULL) + 2u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned short *device_planes = EMBED_NULL;
        int planar = placed && (planes != EMBED_NULL) &&
                     (platform_device_room_taken((embed_word)(lanes * 2ULL), platform_place_g_program_owner, 1,
                                                 (void **)&device_planes));
        const unsigned short *const stored = (const unsigned short *)column->bytes;
        for (unsigned long long value = 0ULL; planar && (value < column->values); value += 1ULL)
        {
            for (unsigned long long plane = 0ULL; plane < LANE_CHECK_LANES_PER_VALUE; plane += 1ULL)
            {
                planes[(plane * column->values) + value] = stored[(value * LANE_CHECK_LANES_PER_VALUE) + plane];
            }
        }
        planar = planar && (platform_device_crossed_into(device_planes, planes, (embed_word)(lanes * 2ULL)));
        if (planar)
        {
            const unsigned long long four_rows[4] = {1ULL, 1ULL, LANE_CHECK_LANES_PER_VALUE, column->values};
            mmgr_line_put(&results.line, "   planes as four rows");
            lane_line_end(&results);
            unsigned long long bits = 0ULL;
            const unsigned short *device_rebuilt = EMBED_NULL;
            sim_check(
                &results,
                lane_round_trip(&results, device_planes, planes, four_rows, &bits, &device_rebuilt, EMBED_NULL, 0u, 0),
                "the planes lift, code, decode and lower");
            unsigned long long plane_bits = 0ULL;
            unsigned long long better_bits = 0ULL;
            unsigned int *const forward =
                (unsigned int *)platform_cell_taken(LANE_CHECK_EDGE_ENTRIES * EMBED_SIZEOF(unsigned int),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
            for (unsigned long long plane = 0ULL; plane < LANE_CHECK_LANES_PER_VALUE; plane += 1ULL)
            {
                const unsigned long long alone[4] = {1ULL, 1ULL, 1ULL, column->values};
                lane_line_decimal(&results, "   plane ", plane);
                mmgr_line_put(&results.line, " alone");
                lane_line_end(&results);
                bits = 0ULL;
                sim_check(&results,
                          lane_round_trip(&results, device_planes + (plane * column->values),
                                          planes + (plane * column->values), alone, &bits, &device_rebuilt, EMBED_NULL,
                                          0u, 0),
                          "a plane alone lifts, codes, decodes and lowers");
                plane_bits += bits;
                unsigned long long ranked_bits = ~0ULL;
                if ((forward != EMBED_NULL) &&
                    lane_rank_edge(planes + (plane * column->values), column->values, forward))
                {
                    const TowerEdge edge = {0u, LANE_CHECK_EDGE_BITS, forward};
                    lane_line_decimal(&results, "   plane ", plane);
                    mmgr_line_put(&results.line, " alone, its lanes ranked by count at floor 0, the ranking's ");
                    mmgr_line_decimal(&results.line, LANE_CHECK_EDGE_ENTRIES * LANE_CHECK_EDGE_BITS, 1u);
                    mmgr_line_put(&results.line, " bits charged to it");
                    lane_line_end(&results);
                    unsigned long long edged = 0ULL;
                    sim_check(&results,
                              lane_round_trip(&results, device_planes + (plane * column->values),
                                              planes + (plane * column->values), alone, &edged, &device_rebuilt, &edge,
                                              1u, 0),
                              "a ranked plane lifts, codes, decodes and lowers");
                    ranked_bits = edged + (LANE_CHECK_EDGE_ENTRIES * LANE_CHECK_EDGE_BITS);
                }
                better_bits += (ranked_bits < bits) ? ranked_bits : bits;
            }
            platform_cell_released(forward, platform_place_g_program_owner);
            lane_line_decimal(&results, "   the four planes alone: coded bits ", plane_bits);
            lane_line_decimal(&results, " of raw ", lanes * 16ULL);
            lane_line_decimal(&results, ", that is ", lane_per_mille(plane_bits, lanes * 16ULL));
            mmgr_line_put(&results.line, " per mille, floored");
            lane_line_end(&results);
            lane_line_decimal(&results, "   each plane at the fewer bits of the two: coded bits ", better_bits);
            lane_line_decimal(&results, ", that is ", lane_per_mille(better_bits, lanes * 16ULL));
            mmgr_line_put(&results.line, " per mille, floored");
            lane_line_end(&results);
        }
        platform_device_given(device_planes, platform_place_g_program_owner);
        platform_cell_released(planes, platform_place_g_program_owner);
        platform_device_given(device_lanes, platform_place_g_program_owner);
        for (unsigned int form = 0u; form <= LANE_CHECK_DIVISORS; form += 1u)
        {
            platform_cell_released(k_of[form], platform_place_g_program_owner);
            platform_cell_released(places_of[form], platform_place_g_program_owner);
        }
        platform_cell_released(columns[each].bytes, platform_place_g_program_owner);
        platform_cell_released(columns[each].row_start, platform_place_g_program_owner);
    }
    platform_cell_released(bases.bytes, platform_place_g_program_owner);
    platform_cell_released(bases.row_start, platform_place_g_program_owner);
    return sim_close(&results, "lane check");
}
