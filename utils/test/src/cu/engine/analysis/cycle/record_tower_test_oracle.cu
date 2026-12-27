// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// record_tower_test_oracle.cu: samples, the oracle, loading, running and building
#include "../../../../../../../includes/platform/platform_device.h"
#include "record_tower_test_internal.h"

static unsigned long long s_tower_test_state = 0x243F6A8885A308D3ULL;

// The count pass. While it is set, the kernels, the loads and the runs take no cell of the device. They add what the
// device would take to the most bytes. The pass reads no answer, and the kernels and the runs give none.
// s_tower_test_volume is the bytes of the room of the kernels' volume, and s_tower_test_lanes the lanes that the test
// reserves the tower's cells for, once, before the blocks
static int s_tower_test_counting = 0;
static unsigned long long s_tower_test_counted = 0ULL;
static unsigned long long s_tower_test_volume = 0ULL;
static unsigned long long s_tower_test_lanes = 0ULL;

void tower_test_counting_set(int counting, unsigned long long volume, unsigned long long lanes)
{
    s_tower_test_counting = counting;
    s_tower_test_volume = volume;
    s_tower_test_lanes = lanes;
    s_tower_test_state = 0x243F6A8885A308D3ULL;
}

unsigned long long tower_test_counted(void)
{
    return s_tower_test_counted;
}

// the bytes that the test holds on the device beside a load or a run: the kernels' volume and the cells of the tower
static unsigned long long tower_test_held(void)
{
    return platform_cell_bytes(s_tower_test_volume) +
           ((s_tower_test_lanes != 0ULL) ? tower_reserve_bytes(s_tower_test_lanes) : 0ULL);
}

static void tower_test_count(unsigned long long bytes)
{
    s_tower_test_counted = (bytes > s_tower_test_counted) ? bytes : s_tower_test_counted;
}

unsigned int tower_test_random(void)
{
    s_tower_test_state ^= s_tower_test_state << 13u;
    s_tower_test_state ^= s_tower_test_state >> 7u;
    s_tower_test_state ^= s_tower_test_state << 17u;
    // the state's high half is its best mixed, and it is exactly 32 bits
    return (unsigned int)(s_tower_test_state >> 32u);
}

// a volume's sample at a position: all 0, all at the lane's top, the two alternating, a ramp, or drawn
unsigned short tower_test_sample(unsigned int volume, unsigned int position)
{
    const unsigned int type = volume % 8u;
    unsigned int value = tower_test_random() & 0xFFFFu;
    if (type == 0u)
    {
        value = 0u;
    }
    else if (type == 1u)
    {
        value = 0xFFFFu;
    }
    else if (type == 2u)
    {
        value = ((position & 1u) != 0u) ? 0xFFFFu : 0u;
    }
    else if (type == 3u)
    {
        value = (position * 977u) & 0xFFFFu;
    }
    // the mask leaves 16 bits, which an unsigned short represents exactly
    return (unsigned short)value;
}

// `bits` of a field's word read back signed
long long tower_test_signed(unsigned int word, unsigned int bits)
{
    const unsigned long long raw = (bits < 32u) ? ((unsigned long long)word & ((1ULL << bits) - 1ULL)) : word;
    const unsigned long long top = 1ULL << (bits - 1u);
    // the raw value is below 2^32. It and 2 top widen to long long exactly
    return ((raw & top) != 0ULL) ? ((long long)raw - (long long)(2ULL * top)) : (long long)raw;
}

// one output's value from a lane's record: its out_bits of two's complement, the top written bit the sign; every
// output here is narrower than 64 bits
long long tower_test_take(const unsigned int *record, const DeviceRecordStep *step)
{
    unsigned long long word = 0ULL;
    for (unsigned int bit = 0u; bit < step->out_bits; bit += 1u)
    {
        const unsigned int from = step->out_offset + bit;
        word |= (unsigned long long)((record[from / 32u] >> (from % 32u)) & 1u) << bit;
    }
    if ((step->out_bits < 64u) && (((word >> (step->out_bits - 1u)) & 1ULL) != 0ULL))
    {
        word |= ~0ULL << step->out_bits;
    }
    // the word is the value's two's complement. The conversion reads it back signed
    return (long long)word;
}

// the oracle's floor of value / 2^shift: C's quotient toward zero, one less where a negative value leaves a remainder
static long long tower_test_floor(long long value, unsigned int shift)
{
    const long long divisor = 1LL << shift;
    const long long quotient = value / divisor;
    return ((value % divisor) != 0LL) && (value < 0LL) ? (quotient - 1LL) : quotient;
}

// The most levels of a block. Each halves every extent, and an extent below 2^64 thus reaches 1 in 64
#define TOWER_TEST_LEVELS 65u

// The oracle runs a ruleset on the host over a block of long long values. It goes level by level and axis by axis, as
// the tower walks them. It splits each line into its evens and odds, or joins them
void tower_test_oracle(const unsigned long long extent[4], const TowerLiftingStep *rules, unsigned int rule_count,
                       long long *values, int inverse)
{
    const unsigned long long stride[4] = {extent[1] * extent[2] * extent[3], extent[2] * extent[3], extent[3], 1ULL};
    unsigned long long levels[TOWER_TEST_LEVELS][4];
    unsigned int level_count = 0u;
    unsigned long long active[4] = {extent[0], extent[1], extent[2], extent[3]};
    while (((active[0] > 1ULL) || (active[1] > 1ULL) || (active[2] > 1ULL) || (active[3] > 1ULL)) &&
           (level_count < TOWER_TEST_LEVELS))
    {
        for (unsigned int axis = 0u; axis < 4u; axis += 1u)
        {
            levels[level_count][axis] = active[axis];
            active[axis] = (active[axis] + 1ULL) / 2ULL;
        }
        level_count += 1u;
    }
    // each band of a line holds at max half the longest line, and one more
    long long band[2][(TOWER_TEST_LINE_MAX / 2u) + 1u];
    for (unsigned int walked = 0u; walked < level_count; walked += 1u)
    {
        const unsigned long long *const level = levels[(inverse != 0) ? (level_count - 1u - walked) : walked];
        for (unsigned int turn = 0u; turn < 4u; turn += 1u)
        {
            const unsigned int axis = (inverse != 0) ? (3u - turn) : turn;
            const unsigned long long length = level[axis];
            if (length < 2ULL)
            {
                continue;
            }
            const unsigned long long lows = (length + 1ULL) / 2ULL;
            for (unsigned long long first = 0ULL; first < (level[0] * level[1] * level[2] * level[3]); first += 1ULL)
            {
                unsigned long long rest = first;
                unsigned long long line = 0ULL;
                int on_start = 1;
                for (unsigned int each = 4u; each > 0u; each -= 1u)
                {
                    const unsigned long long digit = rest % level[each - 1u];
                    rest /= level[each - 1u];
                    line += digit * stride[each - 1u];
                    on_start = on_start && (((each - 1u) != axis) || (digit == 0ULL));
                }
                if (on_start == 0)
                {
                    continue;
                }
                unsigned long long band_count[2] = {0ULL, 0ULL};
                for (unsigned long long along = 0ULL; along < length; along += 1ULL)
                {
                    const long long value = values[line + (along * stride[axis])];
                    const int odd = (inverse != 0) ? (along >= lows) : ((along % 2ULL) == 1ULL);
                    band[odd][band_count[odd]] = value;
                    band_count[odd] += 1ULL;
                }
                for (unsigned int step = 0u; step < rule_count; step += 1u)
                {
                    const TowerLiftingStep &rule = rules[(inverse != 0) ? (rule_count - 1u - step) : step];
                    const unsigned int target_band = (rule.target == TOWER_BAND_HIGH) ? 1u : 0u;
                    long long *const target = band[target_band];
                    const long long *const other = band[1u - target_band];
                    // a band's count is at max a line's length, far below 2^63
                    const long long last = (long long)band_count[1u - target_band] - 1LL;
                    for (unsigned long long at = 0ULL; at < band_count[target_band]; at += 1ULL)
                    {
                        long long sum = (long long)rule.rounding;
                        for (unsigned int tap = 0u; tap < rule.taps; tap += 1u)
                        {
                            long long taken = (long long)at + rule.offset[tap];
                            taken = (taken < 0LL) ? 0LL : ((taken > last) ? last : taken);
                            sum += (long long)rule.weight[tap] * other[taken];
                        }
                        const long long moved = tower_test_floor(sum, rule.shift);
                        target[at] += ((rule.sign > 0) != (inverse != 0)) ? moved : -moved;
                    }
                }
                for (unsigned long long along = 0ULL; along < length; along += 1ULL)
                {
                    long long value = 0LL;
                    if (inverse != 0)
                    {
                        value = band[along % 2ULL][along / 2ULL];
                    }
                    else
                    {
                        value = (along < lows) ? band[0][along] : band[1][along - lows];
                    }
                    values[line + (along * stride[axis])] = value;
                }
            }
        }
    }
}

// encode, arrange with register reuse, and load: one field a 32-bit word, one member
int tower_test_load(const TowerTestSteps *steps, const unsigned int *outputs, unsigned int output_count,
                    const unsigned int *field_bits, unsigned int fields, TowerTestLoaded *loaded)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
    // a program's steps are far below 2^32
    const KeymathRecordRequest encode_request = {steps->step, steps->count, field_bits,    fields,
                                                 1u,          outputs,      output_count,  EMBED_NULL,
                                                 0u,          &loaded->key, &loaded->error};
    if (keymath_record_encode(&encode_request) == KEYMATH_ERROR)
    {
        return 0;
    }
    // a field for each sample of a block, at max TOWER_TEST_LANES_MAX
    unsigned int field_offset[TOWER_TEST_LANES_MAX];
    for (unsigned int field = 0u; field < fields; field += 1u)
    {
        field_offset[field] = 32u * field;
    }
    const unsigned int in_limbs[ENGINE_RECORD_MEMBERS_MAX] = {fields, 0u, 0u};
    const KeyScheduleRecordRequest layout_request = {&loaded->key,    field_offset,  fields, in_limbs, 1,
                                                     &loaded->layout, &loaded->error};
    const int laid = key_schedule_record_layout(&layout_request) != KEY_SCHEDULE_ERROR;
    if (!laid)
    {
        keymath_record_release(&loaded->key);
        return 0;
    }
    if (s_tower_test_counting != 0)
    {
        tower_test_count(tower_test_held() + cycle_record_load_bytes(&loaded->layout));
        loaded->record = EMBED_NULL;
        return 1;
    }
    if (cycle_record_load(&loaded->layout, &loaded->record, &loaded->error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&loaded->layout);
        keymath_record_release(&loaded->key);
        return 0;
    }
    return 1;
}

void tower_test_free(TowerTestLoaded *loaded)
{
    if (loaded->record != EMBED_NULL)
    {
        cycle_record_release(loaded->record);
    }
    key_schedule_record_release(&loaded->layout);
    keymath_record_release(&loaded->key);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = loaded, .bytes = EMBED_SIZEOF(*loaded), .val = 0);
}

// Run a loaded program over the volumes' records on the host and on the device. 1 where both ran and agree word for
// word, with the device's records left in `out`, which the caller gives with room for `volumes` records
int tower_test_run(TowerTestLoaded *loaded, const unsigned int *atoms, unsigned int volumes, unsigned int *out)
{
    const unsigned int in_limbs = loaded->layout.in_limbs[0];
    const unsigned int out_limbs = loaded->layout.out_limbs;
    if (s_tower_test_counting != 0)
    {
        // the record, the volumes' fields and records, and the cells of the run
        tower_test_count(tower_test_held() + cycle_record_bytes(&loaded->layout) +
                         platform_cell_bytes((unsigned long long)volumes * in_limbs * EMBED_SIZEOF(unsigned int)) +
                         platform_cell_bytes((unsigned long long)volumes * out_limbs * EMBED_SIZEOF(unsigned int)) +
                         cycle_record_run_bytes(out_limbs, volumes));
        return 1;
    }
    // the host's records are ephemeral, on the temporary tier, and go back before the call returns
    unsigned int *const host_out = tower_test_words((unsigned long long)volumes * out_limbs);
    if (host_out == EMBED_NULL)
    {
        return 0;
    }
    const CycleRecordHostRequest host = {
        &loaded->layout, {atoms, EMBED_NULL, EMBED_NULL}, {volumes, 0ULL, 0ULL}, EMBED_NULL, volumes, host_out,
        &loaded->error};
    const int host_ran = cycle_record_run_host(&host) != CYCLE_ERROR;
    unsigned int *device_atoms = EMBED_NULL;
    unsigned int *device_record = EMBED_NULL;
    int ok = (platform_device_room_taken((embed_word)volumes * in_limbs * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device_atoms)) &&
             (platform_device_room_taken((embed_word)volumes * out_limbs * EMBED_SIZEOF(unsigned int),
                                         platform_place_g_program_owner, 1, (void **)&device_record)) &&
             (platform_device_crossed_into(device_atoms, atoms,
                                           (embed_word)volumes * in_limbs * EMBED_SIZEOF(unsigned int)));
    if (ok != 0)
    {
        const CycleRecordRunRequest run = {loaded->record,
                                           {device_atoms, EMBED_NULL, EMBED_NULL},
                                           {volumes, 0ULL, 0ULL},
                                           EMBED_NULL,
                                           volumes,
                                           device_record,
                                           &loaded->error};
        ok = (cycle_record_run(&run) != CYCLE_ERROR) &&
             (platform_device_crossed_out(out, device_record,
                                          (embed_word)volumes * out_limbs * EMBED_SIZEOF(unsigned int)));
    }
    platform_device_given(device_atoms, platform_place_g_program_owner);
    platform_device_given(device_record, platform_place_g_program_owner);
    const int same = (host_ran != 0) && (ok != 0) &&
                     (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_out, .other = out,
                                 .bytes = (embed_word)volumes * out_limbs * EMBED_SIZEOF(unsigned int)) == 0);
    platform_cell_released(host_out, platform_place_g_program_owner);
    return same;
}

// one volume through the kernels: tower_lift's crystal read back, then tower_lower's rebuilt samples; 1 where both ran
// and no lane of the source was missed
int tower_test_kernels(const unsigned long long extent[4], const unsigned short *source, unsigned short *device_volume,
                       int *crystal, unsigned short *rebuilt, unsigned int lanes)
{
    if (s_tower_test_counting != 0)
    {
        tower_test_count(tower_test_held());
        return 1;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const int *coefficients = EMBED_NULL;
    unsigned int *scratch = EMBED_NULL;
    unsigned int floors = 0u;
    TowerLiftRequest lift;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lift, .bytes = EMBED_SIZEOF(lift), .val = 0);
    lift.device_lanes = device_volume;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lift.extent, .src = extent, .bytes = EMBED_SIZEOF(lift.extent));
    lift.coefficients = &coefficients;
    lift.scratch = &scratch;
    lift.floors = &floors;
    lift.error = &error;
    int ok = (platform_device_crossed_into(device_volume, source, (embed_word)lanes * EMBED_SIZEOF(unsigned short))) &&
             (tower_lift(&lift) == 0L) &&
             (platform_device_crossed_out(crystal, coefficients, (embed_word)lanes * EMBED_SIZEOF(int)));
    unsigned long long mismatches = 1ULL;
    const unsigned short *device_rebuilt = EMBED_NULL;
    TowerLowerRequest lower;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &lower, .bytes = EMBED_SIZEOF(lower), .val = 0);
    lower.device_lanes = device_volume;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = lower.extent, .src = extent, .bytes = EMBED_SIZEOF(lower.extent));
    lower.mismatches = &mismatches;
    lower.device_rebuilt = &device_rebuilt;
    lower.rebuilt = rebuilt;
    lower.error = &error;
    ok = ok && (tower_lower(&lower) == 0L) && (mismatches == 0ULL);
    return ok && (error.type == ENGINE_ERROR_NONE);
}

// the operation read through T^-1: the block's sum, and its energy along x, the sum of the squared differences of x
// neighbors, on the host from a block's samples
void tower_test_operation(const unsigned long long extent[4], const unsigned short *samples, unsigned int lanes,
                          long long *sum, long long *energy)
{
    *sum = 0LL;
    *energy = 0LL;
    for (unsigned int position = 0u; position < lanes; position += 1u)
    {
        *sum += (long long)samples[position];
        if ((position % extent[3]) < (extent[3] - 1ULL))
        {
            const long long difference = (long long)samples[position + 1u] - (long long)samples[position];
            *energy += difference * difference;
        }
    }
}

// Emit T or T^-1 under a ruleset onto `steps` from the `in_count` registers `in`, into `out`. The first call sizes it
// with no steps written, then the second writes it into a capacity of exactly that size. 1 where both calls ran and
// wrote as many steps as the first counted
int tower_test_build(const unsigned long long extent[4], const TowerTestRuleset *ruleset, int inverse,
                     const unsigned int *in, unsigned int in_count, unsigned int *out, TowerTestSteps *steps)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned int start = steps->count;
    unsigned int count = start;
    TowerRecordRequest request;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &request, .bytes = EMBED_SIZEOF(request), .val = 0);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = request.extent, .src = extent, .bytes = EMBED_SIZEOF(request.extent));
    request.rules = ruleset->rules;
    request.rule_count = ruleset->rule_count;
    request.in_registers = in;
    request.out_registers = out;
    request.count = &count;
    request.error = &error;
    int ok = ((inverse != 0) ? tower_record_lower(&request) : tower_record_lift(&request)) == 0L;
    const unsigned int sized = count;
    ok = ok && (sized <= TOWER_TEST_STEPS_MAX);
    count = start;
    request.steps = steps->step;
    request.step_capacity = sized;
    ok =
        ok && (((inverse != 0) ? tower_record_lower(&request) : tower_record_lift(&request)) == 0L) && (count == sized);
    steps->count = (ok != 0) ? sized : start;
    return ok && (error.type == ENGINE_ERROR_NONE);
}

// A program's opening onto `steps`, which the call empties first: one field for each position of the block, unsigned
// or signed. 1, or 0 where the steps cannot hold them
int tower_test_fields(unsigned int lanes, EngineRecordOperation field, TowerTestSteps *steps)
{
    steps->count = 0u;
    if (lanes > TOWER_TEST_STEPS_MAX)
    {
        return 0;
    }
    for (unsigned int position = 0u; position < lanes; position += 1u)
    {
        const EngineRecordStep step = {field, position, 0u, 0u};
        steps->step[position] = step;
    }
    steps->count = lanes;
    return 1;
}
