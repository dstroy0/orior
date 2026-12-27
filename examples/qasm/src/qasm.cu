// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm.cu: the kernels, probabilities and outcomes
#include "../../../includes/platform/platform.h"
#include "../../../includes/platform/platform_device.h"
#include "memoria_operor/memoria_operor.h"
#include "qasm_device_internal.h"

unsigned int qasm_blocks(unsigned long long count)
{
    const unsigned long long needed = (count + QASM_BLOCK - 1ULL) / QASM_BLOCK;
    return (unsigned int)((needed < QASM_BLOCKS_MAX) ? needed : QASM_BLOCKS_MAX);
}

// ---------------------------------------------------------------------------------------------------------------
// gate records

static void qasm_put_word(unsigned int *limbs, long long value)
{
    limbs[0] = (unsigned int)((unsigned long long)value & 0xFFFFFFFFULL);
    limbs[1] = (unsigned int)((unsigned long long)value >> 32u);
}

void qasm_gate_records(const QasmGate *gate, unsigned int *records)
{
    const long long one = 1LL << QASM_FRACTION_BITS;
    if (gate->type == QASM_GATE_PAIR)
    {
        // row r is (u, v) = (m_r0, m_r1); rows 2 and 3 are the identity's
        // each row is u re, u im, v re, v im
        const long long rows[QASM_PAIR_ROWS][4] = {
            {gate->entries[0], gate->entries[1], gate->entries[2], gate->entries[3]},
            {gate->entries[4], gate->entries[5], gate->entries[6], gate->entries[7]},
            {one, 0, 0, 0},
            {0, 0, one, 0}};
        for (unsigned int row = 0u; row < QASM_PAIR_ROWS; row += 1u)
        {
            for (unsigned int word = 0u; word < 4u; word += 1u)
            {
                qasm_put_word(&records[(row * QASM_PAIR_ROW_LIMBS) + (2u * word)], rows[row][word]);
            }
        }
        return;
    }
    if (gate->type == QASM_GATE_DIAGONAL)
    {
        const long long entries[QASM_DIAGONAL_ENTRIES][2] = {
            {gate->entries[0], gate->entries[1]}, {gate->entries[2], gate->entries[3]}, {one, 0}};
        for (unsigned int entry = 0u; entry < QASM_DIAGONAL_ENTRIES; entry += 1u)
        {
            qasm_put_word(&records[entry * QASM_DIAGONAL_ENTRY_LIMBS], entries[entry][0]);
            qasm_put_word(&records[(entry * QASM_DIAGONAL_ENTRY_LIMBS) + 2u], entries[entry][1]);
        }
        return;
    }
    // i^q as (c, s) in two bits of two's complement: 1 = 01, -1 = 11
    const unsigned int phases[QASM_PHASES][QASM_PHASE_LIMBS] = {{1u, 0u}, {0u, 1u}, {3u, 0u}, {0u, 3u}};
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = records, .src = phases, .bytes = EMBED_SIZEOF(phases));
}

unsigned long long qasm_gate_bodies(const QasmGate *gate)
{
    return (gate->type == QASM_GATE_PAIR) ? QASM_PAIR_ROWS
                                          : ((gate->type == QASM_GATE_DIAGONAL) ? QASM_DIAGONAL_ENTRIES : QASM_PHASES);
}

static void qasm_wide_add(QasmWide *sum, const QasmWide *value)
{
    const unsigned long long low = sum->low + value->low;
    sum->high += value->high + ((low < sum->low) ? 1ULL : 0ULL);
    sum->low = low;
}

static int qasm_wide_greater(const QasmWide *left, const QasmWide *right)
{
    return (left->high > right->high) || ((left->high == right->high) && (left->low > right->low));
}

static void qasm_wide_units(const QasmWide *value, unsigned int units[QASM_WIDE_LIMBS])
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = units, .bytes = QASM_WIDE_LIMBS * EMBED_SIZEOF(unsigned int), .val = 0);
    units[0] = (unsigned int)(value->low & 0xFFFFFFFFULL);
    units[1] = (unsigned int)(value->low >> 32u);
    units[2] = (unsigned int)(value->high & 0xFFFFFFFFULL);
    units[3] = (unsigned int)(value->high >> 32u);
}

// the probability output, read from its limbs: never negative, below 2^126
static QasmWide qasm_probability(const unsigned int *record, unsigned int bits)
{
    QasmWide value;
    value.low = (unsigned long long)record[0] | ((unsigned long long)record[1] << 32u);
    value.high = (unsigned long long)record[2] | ((unsigned long long)record[3] << 32u);
    if (bits < 128u)
    {
        value.high &= (1ULL << (bits - 64u)) - 1ULL;
    }
    return value;
}

void qasm_top_two(QasmTopTwo *top, const QasmWide *value, unsigned long long key)
{
    if ((top->seen == 0u) || qasm_wide_greater(value, &top->best))
    {
        top->second = top->best;
        top->second_key = top->best_key;
        top->best = *value;
        top->best_key = key;
        top->seen += 1u;
        return;
    }
    if ((top->seen == 1u) || qasm_wide_greater(value, &top->second))
    {
        top->second = *value;
        top->second_key = key;
        top->seen += 1u;
    }
}

static unsigned long long qasm_lane_bin(const QasmResults *results, unsigned long long lane)
{
    unsigned long long bin = 0ULL;
    for (unsigned int at = 0u; at < results->measured_count; at += 1u)
    {
        bin |= ((lane >> results->measured_qubit[at]) & 1ULL) << at;
    }
    return bin;
}

static unsigned long long qasm_bin_outcome(const QasmResults *results, unsigned long long bin)
{
    unsigned long long outcome = 0ULL;
    for (unsigned int at = 0u; at < results->measured_count; at += 1u)
    {
        const unsigned int clbit = results->circuit->measure[results->measured_qubit[at]] - 1u;
        outcome |= ((bin >> at) & 1ULL) << clbit;
    }
    return outcome;
}

void qasm_results_lanes(QasmResults *results, const unsigned int *records, unsigned int limbs, unsigned int bits,
                        unsigned long long first, unsigned long long count)
{
    for (unsigned long long at = 0ULL; at < count; at += 1ULL)
    {
        const QasmWide value = qasm_probability(&records[at * limbs], bits);
        const unsigned long long lane = first + at;
        if (results->full != 0)
        {
            qasm_top_two(&results->top, &value, lane);
        }
        else
        {
            qasm_wide_add(&results->bins[qasm_lane_bin(results, lane)], &value);
        }
    }
}

// the slack 2E + E^2 and whether the peak is proved
void qasm_outcome_close(const QasmResults *results, QasmOutcome *outcome)
{
    const QasmCircuit *const circuit = results->circuit;
    outcome->peak = qasm_bin_outcome(results, results->full ? qasm_lane_bin(results, results->top.best_key)
                                                            : results->top.best_key);
    outcome->runner_up = qasm_bin_outcome(results, results->full ? qasm_lane_bin(results, results->top.second_key)
                                                                 : results->top.second_key);
    qasm_wide_units(&results->top.best, outcome->peak_units);
    qasm_wide_units(&results->top.second, outcome->runner_up_units);
    OriorExactInteger bound;
    OriorExactInteger square;
    OriorExactInteger scale;
    OriorExactInteger rest;
    OriorExactInteger slack;
    OriorExactInteger one;
    orior_exact_zero(&bound);
    orior_exact_zero(&scale);
    orior_exact_zero(&one);
    int any = 0;
    for (unsigned int limb = 0u; limb < QASM_WIDE_LIMBS; limb += 1u)
    {
        bound.limb[limb] = circuit->bound[limb];
        any |= (circuit->bound[limb] != 0u);
    }
    bound.sign = any ? 1 : 0;
    scale.limb[(2u * QASM_FRACTION_BITS) / 32u] = 1u << ((2u * QASM_FRACTION_BITS) % 32u);
    scale.sign = 1;
    one.limb[0] = 1u;
    one.sign = 1;
    // E^2 / 2^2F rounded up, then 2E added
    orior_exact_multiply(&bound, &bound, &square);
    orior_exact_divide(&square, &scale, &slack, &rest);
    if (rest.sign != 0)
    {
        orior_exact_add(&slack, &one, &slack);
    }
    orior_exact_add(&slack, &bound, &slack);
    orior_exact_add(&slack, &bound, &slack);
    for (unsigned int limb = 0u; limb < QASM_WIDE_LIMBS; limb += 1u)
    {
        outcome->slack_units[limb] = slack.limb[limb];
    }
    // proved when p'(peak) - p'(runner-up) > 2 slack
    OriorExactInteger best;
    OriorExactInteger second;
    OriorExactInteger gap;
    OriorExactInteger twice;
    orior_exact_zero(&best);
    orior_exact_zero(&second);
    for (unsigned int limb = 0u; limb < QASM_WIDE_LIMBS; limb += 1u)
    {
        best.limb[limb] = outcome->peak_units[limb];
        second.limb[limb] = outcome->runner_up_units[limb];
    }
    best.sign = ((results->top.best.low | results->top.best.high) != 0ULL) ? 1 : 0;
    second.sign = ((results->top.second.low | results->top.second.high) != 0ULL) ? 1 : 0;
    orior_exact_subtract(&best, &second, &gap);
    orior_exact_add(&slack, &slack, &twice);
    outcome->proved = (orior_exact_compare(&gap, &twice) > 0) ? 1u : 0u;
}

// ---------------------------------------------------------------------------------------------------------------
// the run

// The seven cells of the space of a run over `lanes`, each cell as platform_cell_bytes counts it. They are the state,
// the widest program's outputs, the widest index, the three gate records and the overflow word
static unsigned long long qasm_space_bytes(unsigned long long lanes)
{
    return platform_cell_bytes(lanes * QASM_STATE_LIMBS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(lanes * QASM_WIDE_LIMBS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(lanes * ENGINE_RECORD_MEMBERS_MAX * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(QASM_PAIR_ROWS * QASM_PAIR_ROW_LIMBS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(QASM_DIAGONAL_ENTRIES * QASM_DIAGONAL_ENTRY_LIMBS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(QASM_PHASES * QASM_PHASE_LIMBS * EMBED_SIZEOF(unsigned int)) +
           platform_cell_bytes(EMBED_SIZEOF(unsigned int));
}

static void qasm_most(unsigned long long *most, unsigned long long bytes)
{
    *most = (bytes > *most) ? bytes : *most;
}

unsigned long long qasm_device_bytes(const QasmCircuit *circuit)
{
    if ((circuit == EMBED_NULL) || (circuit->qubits == 0u) || (circuit->qubits > QASM_QUBITS_MAX))
    {
        return 0ULL;
    }
    const unsigned long long lanes = 1ULL << circuit->qubits;
    // The programs as qasm_run makes them, built on the host. The host build gives the layouts and loads no record
    QasmProgram programs[QASM_PROGRAMS];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = programs, .bytes = EMBED_SIZEOF(programs), .val = 0);
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    int ok = 1;
    for (unsigned int which = 0u; ok && (which < QASM_PROGRAMS); which += 1u)
    {
        ok = qasm_program_load(&programs[which], which, 1, &error);
    }
    unsigned long long most = 0ULL;
    // The loads in the order that qasm_run makes them, each beside the records before it
    unsigned long long held = 0ULL;
    for (unsigned int which = 0u; ok && (which < QASM_PROGRAMS); which += 1u)
    {
        qasm_most(&most, held + cycle_record_load_bytes(&programs[which].layout));
        held += cycle_record_bytes(&programs[which].layout);
    }
    held += qasm_space_bytes(lanes);
    qasm_most(&most, held);
    // each sweep and the probabilities, one run over the lanes beside the records and the space
    for (unsigned int which = 0u; ok && (which < QASM_PROGRAMS); which += 1u)
    {
        qasm_most(&most, held + cycle_record_run_bytes(programs[which].layout.out_limbs, lanes));
    }
    for (unsigned int which = 0u; which < QASM_PROGRAMS; which += 1u)
    {
        qasm_program_release(&programs[which]);
    }
    return (ok != 0) ? most : 0ULL;
}

void qasm_space_release(QasmSpace *space)
{
    if (space->lanes == 0ULL)
    {
        return;
    }
    if (space->on_host != 0)
    {
        platform_cell_released(space->state, platform_place_g_program_owner);
        platform_cell_released(space->out, platform_place_g_program_owner);
        platform_cell_released(space->index, platform_place_g_program_owner);
        platform_cell_released(space->pair_rows, platform_place_g_program_owner);
        platform_cell_released(space->diagonal_entries, platform_place_g_program_owner);
        platform_cell_released(space->phases, platform_place_g_program_owner);
        platform_cell_released(space->overflow, platform_place_g_program_owner);
    }
    else
    {
        platform_device_given(space->state, platform_place_g_program_owner);
        platform_device_given(space->out, platform_place_g_program_owner);
        platform_device_given(space->index, platform_place_g_program_owner);
        platform_device_given(space->pair_rows, platform_place_g_program_owner);
        platform_device_given(space->diagonal_entries, platform_place_g_program_owner);
        platform_device_given(space->phases, platform_place_g_program_owner);
        platform_device_given(space->overflow, platform_place_g_program_owner);
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = space, .bytes = EMBED_SIZEOF(*space), .val = 0);
}

int qasm_space_reserve(QasmSpace *space, const QasmCircuit *circuit, int on_host, EngineError *error)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = space, .bytes = EMBED_SIZEOF(*space), .val = 0);
    space->on_host = on_host;
    space->lanes = 1ULL << circuit->qubits;
    const embed_word sizes[7] = {(embed_word)(space->lanes * QASM_STATE_LIMBS * EMBED_SIZEOF(unsigned int)),
                                 (embed_word)(space->lanes * QASM_WIDE_LIMBS * EMBED_SIZEOF(unsigned int)),
                                 (embed_word)(space->lanes * ENGINE_RECORD_MEMBERS_MAX * EMBED_SIZEOF(unsigned int)),
                                 QASM_PAIR_ROWS * QASM_PAIR_ROW_LIMBS * EMBED_SIZEOF(unsigned int),
                                 QASM_DIAGONAL_ENTRIES * QASM_DIAGONAL_ENTRY_LIMBS * EMBED_SIZEOF(unsigned int),
                                 QASM_PHASES * QASM_PHASE_LIMBS * EMBED_SIZEOF(unsigned int),
                                 EMBED_SIZEOF(unsigned int)};
    unsigned int **const buffers[7] = {
        &space->state,  &space->out,     &space->index, &space->pair_rows, &space->diagonal_entries,
        &space->phases, &space->overflow};
    if (on_host == 0)
    {
        unsigned long long free_bytes = 0ULL;
        if (!QASM_STATUS_CHECK(!platform_device_free_read(&free_bytes), space, error) ||
            !QASM_CHECK(qasm_space_bytes(space->lanes) <= free_bytes, space, error, ENGINE_ERROR_RESOURCE))
        {
            return 0;
        }
    }
    for (unsigned int at = 0u; at < 7u; at += 1u)
    {
        if (on_host != 0)
        {
            // The space lasts past this call until qasm_space_release. No call below the caller holds that life: the
            // persistent tier
            *buffers[at] = (unsigned int *)platform_cell_cleared(1u, sizes[at], platform_place_g_program_owner,
                                                                 PLATFORM_TIER_PERSISTENT);
            if (!QASM_CHECK(*buffers[at] != EMBED_NULL, buffers[at], error, ENGINE_ERROR_RESOURCE))
            {
                qasm_space_release(space);
                return 0;
            }
        }
        else if (!QASM_STATUS_CHECK(
                     !platform_device_room_taken(sizes[at], platform_place_g_program_owner, 1, (void **)(buffers[at])),
                     buffers[at], error) ||
                 !QASM_STATUS_CHECK(!platform_device_filled(*buffers[at], (unsigned char)(0), sizes[at]), buffers[at],
                                    error))
        {
            qasm_space_release(space);
            return 0;
        }
    }
    // |0...0>: amplitude 1 at lane 0
    const long long one[2] = {1LL << QASM_FRACTION_BITS, 0};
    unsigned int phases[QASM_PHASES * QASM_PHASE_LIMBS];
    QasmGate permute;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &permute, .bytes = EMBED_SIZEOF(permute), .val = 0);
    permute.type = QASM_GATE_PERMUTE;
    qasm_gate_records(&permute, phases);
    if (on_host != 0)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = space->state, .src = one, .bytes = EMBED_SIZEOF(one));
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = space->phases, .src = phases, .bytes = EMBED_SIZEOF(phases));
        return 1;
    }
    if (!QASM_STATUS_CHECK(!platform_device_crossed_into(space->state, one, EMBED_SIZEOF(one)), space->state, error) ||
        !QASM_STATUS_CHECK(!platform_device_crossed_into(space->phases, phases, EMBED_SIZEOF(phases)), space->phases,
                           error))
    {
        qasm_space_release(space);
        return 0;
    }
    return 1;
}
