// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// rank_machine.cu: the record machine as the ranker reaches it. A built program loaded, a sweep of it run on the
// device over records the host stores. A record's fields read and written as exact integers
#include "rank_internal.h"

#include "../../../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"

int rank_machine_load(SimResults *results, const char *name, ExactRecordProgram *program, const unsigned int *outputs,
                      unsigned int output_count, unsigned int members, const unsigned int *limbs, RankMachine *machine)
{
    machine->loaded = 0;
    machine->record = EMBED_NULL;
    machine->members = members;
    machine->output_count = 0u;
    if (output_count > RANK_OUTPUTS_MAX)
    {
        mmgr_line_put(&results->line, "  program ");
        mmgr_line_put(&results->line, name);
        rank_line_decimal(results, " lists more outputs than a machine holds: ", (unsigned long long)output_count);
        rank_line_end(results);
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = machine->outputs, .src = outputs,
               .bytes = output_count * EMBED_SIZEOF(unsigned int));
    machine->output_count = output_count;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        machine->limbs[member] = (member < members) ? limbs[member] : 0u;
    }
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const KeymathRecordRequest encode = {
        program->steps, program->count,  program->field_bits,  program->fields, members, outputs,
        output_count,   program->tables, program->table_count, &machine->key,   &error};
    if ((program->failed != 0) || (keymath_record_encode(&encode) == KEYMATH_ERROR))
    {
        mmgr_line_put(&results->line, "  program ");
        mmgr_line_put(&results->line, name);
        rank_error_line(results, "did not imprint", &error);
        return 0;
    }
    const KeyScheduleRecordRequest layout = {
        &machine->key, program->field_offset, program->fields, machine->limbs, 1, &machine->layout, &error};
    if (key_schedule_record_layout(&layout) == KEY_SCHEDULE_ERROR)
    {
        keymath_record_release(&machine->key);
        mmgr_line_put(&results->line, "  program ");
        mmgr_line_put(&results->line, name);
        rank_error_line(results, "did not arrange", &error);
        return 0;
    }
    if (cycle_record_load(&machine->layout, &machine->record, &error) == CYCLE_ERROR)
    {
        key_schedule_record_release(&machine->layout);
        keymath_record_release(&machine->key);
        mmgr_line_put(&results->line, "  program ");
        mmgr_line_put(&results->line, name);
        rank_error_line(results, "did not load", &error);
        return 0;
    }
    machine->loaded = 1;
    mmgr_line_put(&results->line, "  program ");
    mmgr_line_put(&results->line, name);
    rank_line_decimal(results, ": ", program->count);
    rank_line_decimal(results, " steps, record ", (unsigned long long)machine->layout.out_bits);
    rank_line_decimal(results, " bits, ", (unsigned long long)machine->layout.out_limbs);
    mmgr_line_put(&results->line, " limbs");
    rank_line_end(results);
    return 1;
}

void rank_machine_release(RankMachine *machine)
{
    if (machine->loaded)
    {
        cycle_record_release(machine->record);
        key_schedule_record_release(&machine->layout);
        keymath_record_release(&machine->key);
    }
    machine->loaded = 0;
}

RankField rank_output(const RankMachine *machine, unsigned int output)
{
    const DeviceRecordStep place = machine->layout.step_table[machine->outputs[output]];
    const RankField field = {place.out_offset, place.out_bits};
    return field;
}

int rank_device_taken(void **buffer, embed_word *room, embed_word bytes)
{
    if (*buffer != EMBED_NULL)
    {
        return bytes <= *room;
    }
    *room = 0u;
    if (!platform_device_room_taken(bytes, platform_place_g_program_owner, 1, buffer))
    {
        *buffer = EMBED_NULL;
        return 0;
    }
    *room = bytes;
    return 1;
}

// The facts of one sweep that every piece reads. `same` names each member's first member of the same records. A lane
// takes lane_bytes on the device. `whole` is 1 where every record goes at once through an index. own_lanes is the lanes
// of a piece with no index
typedef struct
{
    const RankMachine *machine;
    const unsigned long long *bodies;
    const unsigned int *index;
    unsigned long long lanes;
    unsigned int count;
    unsigned int same[ENGINE_RECORD_MEMBERS_MAX];
    unsigned long long lane_bytes;
    unsigned long long own_lanes;
    int whole;
} RankSweepPlan;

// one piece of a sweep: its lanes, and of each member the least and the max record that they read
typedef struct
{
    unsigned long long lanes;
    unsigned long long least[ENGINE_RECORD_MEMBERS_MAX];
    unsigned long long max[ENGINE_RECORD_MEMBERS_MAX];
} RankPiece;

// The piece of a sweep that starts at lane `start`. With no index lane i reads record i, and a piece is the lanes that
// one lane's bytes fill. Through an index every record goes at once where every lane fits beside them. Otherwise the
// call reads each lane's records to find where the piece ends
static void rank_sweep_piece(const RankSweepPlan *plan, unsigned long long start, RankPiece *piece)
{
    const unsigned int count = plan->count;
    const unsigned long long lanes = plan->lanes;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        piece->least[member] = ~0ULL;
        piece->max[member] = 0ULL;
    }
    piece->lanes = 0ULL;
    if ((plan->index == EMBED_NULL) || plan->whole)
    {
        unsigned long long lanes_of = (plan->index == EMBED_NULL) ? (lanes - start) : lanes;
        lanes_of = ((plan->index == EMBED_NULL) && (plan->own_lanes < lanes_of))
                       ? ((plan->own_lanes == 0ULL) ? 1ULL : plan->own_lanes)
                       : lanes_of;
        piece->lanes = lanes_of;
        for (unsigned int member = 0u; member < count; member += 1u)
        {
            const int own = (plan->index == EMBED_NULL) && (plan->bodies[member] != 1ULL);
            piece->least[member] = own ? start : 0ULL;
            piece->max[member] = own ? (start + lanes_of - 1ULL) : (plan->bodies[member] - 1ULL);
        }
        return;
    }
    while ((start + piece->lanes) < lanes)
    {
        unsigned long long low[ENGINE_RECORD_MEMBERS_MAX] = {piece->least[0], piece->least[1], piece->least[2]};
        unsigned long long high[ENGINE_RECORD_MEMBERS_MAX] = {piece->max[0], piece->max[1], piece->max[2]};
        for (unsigned int member = 0u; member < count; member += 1u)
        {
            const unsigned long long record = plan->index[((start + piece->lanes) * count) + member];
            const unsigned int same_member = plan->same[member];
            low[same_member] = (record < low[same_member]) ? record : low[same_member];
            high[same_member] = (record > high[same_member]) ? record : high[same_member];
        }
        unsigned long long bytes = (piece->lanes + 1ULL) * plan->lane_bytes;
        for (unsigned int member = 0u; member < count; member += 1u)
        {
            bytes +=
                (plan->same[member] == member)
                    ? ((high[member] - low[member] + 1ULL) * plan->machine->limbs[member] * EMBED_SIZEOF(unsigned int))
                    : 0ULL;
        }
        if ((piece->lanes != 0ULL) && (bytes > RANK_SWEEP_BYTES))
        {
            break;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece->least, .src = low, .bytes = EMBED_SIZEOF(low));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = piece->max, .src = high, .bytes = EMBED_SIZEOF(high));
        piece->lanes += 1ULL;
    }
}

// the bytes on the device of the records of member `member` that a piece reads, 0 where an earlier member holds them
static unsigned long long rank_piece_member_bytes(const RankSweepPlan *plan, const RankPiece *piece,
                                                  unsigned int member)
{
    return (plan->same[member] == member) ? ((piece->max[member] - piece->least[member] + 1ULL) *
                                             plan->machine->limbs[member] * EMBED_SIZEOF(unsigned int))
                                          : 0ULL;
}

int rank_sweep(SimResults *results, const char *name, const RankMachine *machine, const unsigned int *const *members,
               const unsigned long long *bodies, const unsigned int *index, unsigned long long lanes, unsigned int *out,
               unsigned long long *microseconds)
{
    if (lanes == 0ULL)
    {
        return 1;
    }
    // A piece of lanes at a time, as many as fit in RANK_SWEEP_BYTES on the device and at least one. Of each member,
    // the records from the least that a piece's lanes read to the max go to the device. They go once for every member
    // that names the same records, and the piece's index counts from that least
    RankSweepPlan plan;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &plan, .bytes = EMBED_SIZEOF(plan), .val = 0);
    plan.machine = machine;
    plan.bodies = bodies;
    plan.index = index;
    plan.lanes = lanes;
    plan.count = machine->members;
    const unsigned int count = plan.count;
    const unsigned int out_limbs = machine->layout.out_limbs;
    for (unsigned int member = 0u; member < ENGINE_RECORD_MEMBERS_MAX; member += 1u)
    {
        plan.same[member] = member;
    }
    for (unsigned int member = 0u; member < count; member += 1u)
    {
        for (unsigned int earlier = 0u; (plan.same[member] == member) && (earlier < member); earlier += 1u)
        {
            plan.same[member] = ((members[earlier] == members[member]) && (bodies[earlier] == bodies[member]) &&
                                 (machine->limbs[earlier] == machine->limbs[member]))
                                    ? plan.same[earlier]
                                    : member;
        }
    }
    plan.lane_bytes =
        (unsigned long long)(((index != EMBED_NULL) ? count : 0u) + out_limbs) * EMBED_SIZEOF(unsigned int);
    unsigned long long whole_bytes = lanes * plan.lane_bytes;
    unsigned long long one_bytes = 0ULL;
    unsigned long long own_bytes = plan.lane_bytes;
    for (unsigned int member = 0u; member < count; member += 1u)
    {
        const unsigned long long record_bytes =
            (plan.same[member] == member) ? (machine->limbs[member] * EMBED_SIZEOF(unsigned int)) : 0ULL;
        whole_bytes += bodies[member] * record_bytes;
        one_bytes += (bodies[member] == 1ULL) ? record_bytes : 0ULL;
        own_bytes += (bodies[member] == 1ULL) ? 0ULL : record_bytes;
    }
    plan.whole = (index != EMBED_NULL) && (whole_bytes <= RANK_SWEEP_BYTES);
    plan.own_lanes = (one_bytes < RANK_SWEEP_BYTES) ? ((RANK_SWEEP_BYTES - one_bytes) / own_bytes) : 0ULL;
    // The first walk of the pieces finds the most bytes of each cell. Each cell then comes from the pool once, at that
    // bound, and goes back newest first as the sweep ends
    unsigned long long in_most[ENGINE_RECORD_MEMBERS_MAX] = {0ULL, 0ULL, 0ULL};
    unsigned long long piece_most = 0ULL;
    RankPiece piece;
    for (unsigned long long start = 0ULL; start < lanes; start += piece.lanes)
    {
        rank_sweep_piece(&plan, start, &piece);
        for (unsigned int member = 0u; member < count; member += 1u)
        {
            const unsigned long long bytes = rank_piece_member_bytes(&plan, &piece, member);
            in_most[member] = (bytes > in_most[member]) ? bytes : in_most[member];
        }
        piece_most = (piece.lanes > piece_most) ? piece.lanes : piece_most;
    }
    const unsigned long long index_most = (index == EMBED_NULL) ? 0ULL : (plan.whole ? lanes : piece_most);
    // a piece's index where every record does not fit at once, a cell of the temporary tier that the sweep gives back
    unsigned int *const piece_index = ((index != EMBED_NULL) && !plan.whole)
                                          ? (unsigned int *)rank_cell(piece_most * count, EMBED_SIZEOF(unsigned int), 1)
                                          : EMBED_NULL;
    if ((index != EMBED_NULL) && !plan.whole && (piece_index == EMBED_NULL))
    {
        return 0;
    }
    unsigned int *device_in[ENGINE_RECORD_MEMBERS_MAX] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
    embed_word in_room[ENGINE_RECORD_MEMBERS_MAX] = {0u, 0u, 0u};
    unsigned int *device_index = EMBED_NULL;
    embed_word index_room = 0u;
    unsigned int *device_out = EMBED_NULL;
    embed_word out_room = 0u;
    int ok = 1;
    for (unsigned int member = 0u; ok && (member < count); member += 1u)
    {
        ok = (plan.same[member] != member) ||
             rank_device_taken((void **)&device_in[member], &in_room[member], (embed_word)in_most[member] + 4u);
    }
    ok = ok &&
         ((index == EMBED_NULL) || rank_device_taken((void **)&device_index, &index_room,
                                                     (embed_word)(index_most * count) * EMBED_SIZEOF(unsigned int)));
    ok = ok && rank_device_taken((void **)&device_out, &out_room,
                                 (embed_word)(piece_most * out_limbs) * EMBED_SIZEOF(unsigned int));
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long started = engine_clock_microseconds();
    for (unsigned long long start = 0ULL; ok && (start < lanes); start += piece.lanes)
    {
        rank_sweep_piece(&plan, start, &piece);
        const unsigned int *run_in[ENGINE_RECORD_MEMBERS_MAX] = {EMBED_NULL, EMBED_NULL, EMBED_NULL};
        unsigned long long piece_bodies[ENGINE_RECORD_MEMBERS_MAX] = {0ULL, 0ULL, 0ULL};
        for (unsigned int member = 0u; ok && (member < count); member += 1u)
        {
            const unsigned int same_member = plan.same[member];
            piece_bodies[member] = piece.max[same_member] - piece.least[same_member] + 1ULL;
            if (same_member == member)
            {
                ok = platform_device_crossed_into(device_in[member],
                                                  members[member] + (piece.least[member] * machine->limbs[member]),
                                                  rank_piece_member_bytes(&plan, &piece, member));
            }
            run_in[member] = device_in[same_member];
        }
        if (ok && plan.whole)
        {
            ok = platform_device_crossed_into(device_index, index, (lanes * count) * EMBED_SIZEOF(unsigned int));
        }
        if (ok && (piece_index != EMBED_NULL))
        {
            for (unsigned long long lane = 0ULL; lane < piece.lanes; lane += 1ULL)
            {
                for (unsigned int member = 0u; member < count; member += 1u)
                {
                    piece_index[(lane * count) + member] =
                        (unsigned int)(index[((start + lane) * count) + member] - piece.least[plan.same[member]]);
                }
            }
            ok = platform_device_crossed_into(device_index, piece_index,
                                              (piece.lanes * count) * EMBED_SIZEOF(unsigned int));
        }
        const unsigned long long out_bytes = (piece.lanes * out_limbs) * EMBED_SIZEOF(unsigned int);
        if (ok)
        {
            const CycleRecordRunRequest run = {machine->record,
                                               {run_in[0], run_in[1], run_in[2]},
                                               {piece_bodies[0], piece_bodies[1], piece_bodies[2]},
                                               device_index,
                                               piece.lanes,
                                               device_out,
                                               &error};
            ok = cycle_record_run(&run) != CYCLE_ERROR;
            if (!ok)
            {
                mmgr_line_put(&results->line, "  sweep ");
                mmgr_line_put(&results->line, name);
                rank_error_line(results, "errored", &error);
            }
        }
        ok = ok && (platform_device_crossed_out(out + (start * out_limbs), device_out, out_bytes));
    }
    *microseconds += engine_clock_microseconds() - started;
    platform_device_given(device_out, platform_place_g_program_owner);
    platform_device_given(device_index, platform_place_g_program_owner);
    for (unsigned int member = ENGINE_RECORD_MEMBERS_MAX; member > 0u; member -= 1u)
    {
        platform_device_given(device_in[member - 1u], platform_place_g_program_owner);
    }
    rank_cell_released(piece_index);
    return ok;
}

void rank_field_read(const unsigned int *record, RankField field, OriorExactInteger *value)
{
    // the field's bits as a magnitude, then two's complement where its top bit is 1
    orior_exact_zero(value);
    OriorExactInteger raw;
    orior_exact_zero(&raw);
    for (unsigned int bit = 0u; bit < field.bits; bit += 1u)
    {
        const unsigned int at = field.offset + bit;
        if ((record[at / 32u] >> (at % 32u)) & 1u)
        {
            raw.limb[bit / 32u] |= 1u << (bit % 32u);
        }
    }
    const int negative = (field.bits != 0u) && ((raw.limb[(field.bits - 1u) / 32u] >> ((field.bits - 1u) % 32u)) & 1u);
    raw.sign = 0;
    for (unsigned int limb = 0u; limb < ORIOR_EXACT_LIMBS; limb += 1u)
    {
        raw.sign = (raw.limb[limb] != 0u) ? 1 : raw.sign;
    }
    if (!negative)
    {
        *value = raw;
        return;
    }
    // the magnitude 2^bits - raw, its sign below zero
    OriorExactInteger power;
    orior_exact_zero(&power);
    power.limb[field.bits / 32u] = 1u << (field.bits % 32u);
    power.sign = 1;
    (void)orior_exact_subtract(&power, &raw, value);
    value->sign = -value->sign;
}

int rank_field_sign(const unsigned int *record, RankField field)
{
    // the top bit is the sign; any bit set otherwise makes the value above zero
    if (field.bits == 0u)
    {
        return 0;
    }
    const unsigned int top = field.offset + field.bits - 1u;
    if ((record[top / 32u] >> (top % 32u)) & 1u)
    {
        return -1;
    }
    // the bits below the top, a limb at a time, each limb masked to the part of it the field occupies
    for (unsigned int at = field.offset; at < top;)
    {
        const unsigned int low = at % 32u;
        const unsigned int span = ((top - at) < (32u - low)) ? (top - at) : (32u - low);
        const unsigned int mask = (span == 32u) ? 0xFFFFFFFFu : (((1u << span) - 1u) << low);
        if ((record[at / 32u] & mask) != 0u)
        {
            return 1;
        }
        at += span;
    }
    return 0;
}

void rank_bits_copy(unsigned int *record, unsigned int offset, const unsigned int *limbs, unsigned int bits)
{
    // a limb's bits at a time: each source limb shifted into the one or two record limbs it lands across
    for (unsigned int done = 0u; done < bits; done += 32u)
    {
        const unsigned int span = ((bits - done) < 32u) ? (bits - done) : 32u;
        const unsigned int word = (span == 32u) ? limbs[done / 32u] : (limbs[done / 32u] & ((1u << span) - 1u));
        const unsigned int at = offset + done;
        const unsigned int shift = at % 32u;
        record[at / 32u] |= word << shift;
        if ((shift != 0u) && ((shift + span) > 32u))
        {
            record[(at / 32u) + 1u] |= word >> (32u - shift);
        }
    }
}

void rank_field_put(unsigned int *record, unsigned int offset, unsigned int bits, const OriorExactInteger *value)
{
    // two's complement: the magnitude, or 2^bits less it below zero
    OriorExactInteger written = *value;
    if (value->sign < 0)
    {
        OriorExactInteger power;
        orior_exact_zero(&power);
        power.limb[bits / 32u] = 1u << (bits % 32u);
        power.sign = 1;
        OriorExactInteger magnitude = *value;
        magnitude.sign = 1;
        (void)orior_exact_subtract(&power, &magnitude, &written);
    }
    for (unsigned int bit = 0u; bit < bits; bit += 1u)
    {
        const unsigned int at = offset + bit;
        const unsigned int set = (written.limb[bit / 32u] >> (bit % 32u)) & 1u;
        record[at / 32u] = (record[at / 32u] & ~(1u << (at % 32u))) | (set << (at % 32u));
    }
}

void rank_put_unsigned(unsigned int *record, unsigned int offset, unsigned int bits, unsigned long long value)
{
    // into a record whose field is 0, a value below 2^bits
    const unsigned int limbs[2] = {(unsigned int)(value & 0xFFFFFFFFULL), (unsigned int)(value >> 32u)};
    rank_bits_copy(record, offset, limbs, (bits < 64u) ? bits : 64u);
}

unsigned int rank_bits(const OriorExactInteger *value)
{
    for (unsigned int limb = ORIOR_EXACT_LIMBS; limb > 0u; limb -= 1u)
    {
        if (value->limb[limb - 1u] != 0u)
        {
            return (32u * (limb - 1u)) + exact_record_bits_of(value->limb[limb - 1u]);
        }
    }
    return 0u;
}

void rank_exact_of(unsigned long long value, OriorExactInteger *out)
{
    orior_exact_zero(out);
    out->limb[0] = (unsigned int)(value & 0xFFFFFFFFULL);
    out->limb[1] = (unsigned int)(value >> 32u);
    out->sign = (value != 0ULL) ? 1 : 0;
}
