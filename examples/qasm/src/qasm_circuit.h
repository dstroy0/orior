// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_circuit.h: gates, circuits, reading, running and jobs (qasm.h includes the parts in order)
#ifndef QASM_CIRCUIT_H
#define QASM_CIRCUIT_H

#include "../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../includes/platform/platform.h"
#include "../../../src/cu/engine/engine_config.h"

#include "embed_types.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define QASM_ERROR (-1L)

// Every amplitude is a pair of exact integers, re and im, in units of 2^-QASM_FRACTION_BITS. A rounded gate's
// entries lie within one unit of the true entry in each component, and one division by 2^QASM_FRACTION_BITS
// ends each lane's arithmetic.
#define QASM_FRACTION_BITS 60u

// 2^QASM_FRACTION_BITS is written as one CONSTANT step whose right word contains 2^(QASM_FRACTION_BITS - 32), and
// 2^(2 QASM_FRACTION_BITS) as one limb of the exact scale: both are valid for 32 to 63 bits and no other
#if defined(__cplusplus)
    static_assert((QASM_FRACTION_BITS >= 32u) && (QASM_FRACTION_BITS <= 63u), "QASM_FRACTION_BITS lies from 32 to 63");
#else
_Static_assert((QASM_FRACTION_BITS >= 32u) && (QASM_FRACTION_BITS <= 63u), "QASM_FRACTION_BITS lies from 32 to 63");
#endif

// The index names a record by a 32-bit number, and a sweep has one lane per amplitude.
#define QASM_QUBITS_MAX 30u

// the widest register or bit count a circuit declares in all
#define QASM_CLBITS_MAX 64u

// how many limbs one amplitude takes in the state: re and im, 64 bits each, two's complement
#define QASM_STATE_LIMBS 4u

// the bound E and the probabilities are represented in units of 2^-(2 QASM_FRACTION_BITS), in this many 32-bit limbs
#define QASM_WIDE_LIMBS 8u

#define QASM_REASON_CAPACITY 512u

    typedef enum
    {
        QASM_GATE_PAIR = 1,     // a 2x2 matrix on the target, under its controls: rounded, one division per lane
        QASM_GATE_DIAGONAL = 2, // a diagonal phase: rounded, one division per lane
        QASM_GATE_PERMUTE = 3   // a permutation times a power of i: exact, no division
    } QasmGateType;

    typedef enum
    {
        QASM_DIAGONAL_BIT = 1,    // entry 0 or 1 by the target's bit
        QASM_DIAGONAL_PARITY = 2, // entry 0 or 1 by the parity of the target's and the second qubit's bits
    } QasmDiagonalLayout;

    typedef enum
    {
        QASM_PERMUTE_FLIP = 1,  // X: the target's bit flips
        QASM_PERMUTE_Y = 2,     // Y: the target's bit flips, then -i on a 0 and i on a 1
        QASM_PERMUTE_PHASE = 3, // Z, S, Sdg: i^phase where the target's bit is 1
        QASM_PERMUTE_SWAP = 4   // the target's and the second qubit's bits trade places
    } QasmPermuteLayout;

    typedef struct
    {
        unsigned int type;
        unsigned int pattern;
        unsigned int target;
        unsigned int second;
        unsigned long long controls;
        unsigned int control_count;
        // PAIR: m00 re, m00 im, m01 re, m01 im, m10 re, m10 im, m11 re, m11 im.
        // DIAGONAL: d0 re, d0 im, d1 re, d1 im. Units of 2^-QASM_FRACTION_BITS.
        long long entries[8];
        // the entries are the true entries exactly: the gate adds no entry error
        unsigned int exact_entries;
        // PERMUTE PHASE: the quarter turns i^phase
        unsigned int phase;
        unsigned int line;
        unsigned int column;
    } QasmGate;

    typedef struct
    {
        unsigned int qubits;
        unsigned int clbits;
        // The gates, a QasmGate each, in their order. The table grows across the read and outlasts it: the movable
        // tier
        PlatformArray gates;
        unsigned int gate_count;
        // for each qubit, the clbit it is measured into plus one, or 0 when it is not measured
        unsigned int measure[QASM_QUBITS_MAX];
        unsigned int measured;
        // no measure statement: the run reads every qubit into the clbit of its own number
        unsigned int measured_all_by_default;
        unsigned int rounded_gates;
        unsigned int exact_gates;
        // E, the proved bound on the 2-norm distance between the run's state and the true state, in units of
        // 2^-(2 QASM_FRACTION_BITS), rounded up: E_k = (1 + delta_k) E_(k-1) + local_k over the gates
        unsigned int bound[QASM_WIDE_LIMBS];
    } QasmCircuit;

    typedef struct
    {
        const char *path; // named in every error, and read when text is EMBED_NULL
        const char *text; // the program itself, or EMBED_NULL to read path
        embed_word length;
        char *reason; // path:line:column: why, on an error
        embed_word reason_capacity;
        EngineError *error;
    } QasmReadRequest;

    long qasm_read(const QasmReadRequest *request, QasmCircuit *circuit);

    void qasm_release(QasmCircuit *circuit);

    typedef struct
    {
        // the outcome over the clbits, c[0] in bit 0
        unsigned long long peak;
        unsigned long long runner_up;
        // p' of each, in units of 2^-(2 QASM_FRACTION_BITS)
        unsigned int peak_units[QASM_WIDE_LIMBS];
        unsigned int runner_up_units[QASM_WIDE_LIMBS];
        // 2E + E^2 in the same units: every p' lies within it of the true p
        unsigned int slack_units[QASM_WIDE_LIMBS];
        // p'(peak) - p'(runner-up) exceeds twice the slack: the peak is the true peak
        unsigned int proved;
        unsigned int sweeps;
        unsigned long long lanes;
        unsigned long long microseconds;
    } QasmOutcome;

    typedef struct
    {
        const QasmCircuit *circuit;
        int on_host;             // run the same programs through the exact integer library instead of the device
        unsigned int *state_out; // optional: the final state, QASM_STATE_LIMBS limbs per amplitude
        EngineError *error;
    } QasmRunRequest;

    long qasm_run(const QasmRunRequest *request, QasmOutcome *outcome);

    // The most bytes of the pool of the device that a run of this circuit holds at once, each cell as
    // platform_cell_bytes counts it. That is each load of a program beside the records before it, then the records and
    // the space with the run of each program beside them. 0 where the host build of a program fails
    unsigned long long qasm_device_bytes(const QasmCircuit *circuit);

    // the bitstring over the clbits in Qiskit's order, c[clbits - 1] first; capacity has room for clbits + 1
    void qasm_bitstring(const QasmCircuit *circuit, unsigned long long outcome, char *text, embed_word capacity);

    // units of 2^-(2 QASM_FRACTION_BITS) as a decimal with `places` digits after the point, truncated
    void qasm_units_decimal(const unsigned int units[QASM_WIDE_LIMBS], unsigned int places, char *text,
                            embed_word capacity);

    // the run as one tessera job on the current device; the request's bytes name it
    typedef struct QasmJob QasmJob;

    long qasm_job_submit(const unsigned char *request, unsigned long long bytes, unsigned long long declared,
                         QasmJob **job, EngineError *error);

    long qasm_job_release(QasmJob *job, EngineError *error);

    // The per-lane arithmetic the host port and the device share. Both sweep the same index.

#if defined(__CUDACC__)
#define QASM_BOTH __host__ __device__ static inline
#else
#define QASM_BOTH static inline
#endif

    // members each gate type's program reads
    QASM_BOTH unsigned int qasm_gate_members(const QasmGate *gate)
    {
        return (gate->type == QASM_GATE_PAIR) ? 3u : 2u;
    }

    // lane i's records: which amplitude each state member reads, and which gate record
    QASM_BOTH void qasm_lane_index(const QasmGate *gate, unsigned long long state_index, unsigned int *index)
    {
        const unsigned long long target = 1ULL << gate->target;
        const unsigned int on = ((state_index & gate->controls) == gate->controls) ? 1u : 0u;
        const unsigned int bit = ((state_index & target) != 0ULL) ? 1u : 0u;
        if (gate->type == QASM_GATE_PAIR)
        {
            index[0] = (unsigned int)(state_index & ~target);
            index[1] = (unsigned int)(state_index | target);
            // rows 0 and 1 are the gate's, rows 2 and 3 the identity's
            index[2] = (on != 0u) ? bit : (2u + bit);
            return;
        }
        if (gate->type == QASM_GATE_DIAGONAL)
        {
            const unsigned int second = (unsigned int)((state_index >> gate->second) & 1ULL);
            index[0] = (unsigned int)state_index;
            // entries 0 and 1 are the gate's, entry 2 is 1
            index[1] = (on == 0u) ? 2u : ((gate->pattern == QASM_DIAGONAL_PARITY) ? (bit ^ second) : bit);
            return;
        }
        unsigned long long source = state_index;
        unsigned int phase = 0u;
        if ((on != 0u) && ((gate->pattern == QASM_PERMUTE_FLIP) || (gate->pattern == QASM_PERMUTE_Y)))
        {
            source = state_index ^ target;
            // Y|0> = i|1> and Y|1> = -i|0>: the new amplitude at a 1 is i times the old at 0, at a 0 it is -i times
            phase = (gate->pattern == QASM_PERMUTE_Y) ? ((bit != 0u) ? 1u : 3u) : 0u;
        }
        if ((on != 0u) && (gate->pattern == QASM_PERMUTE_PHASE))
        {
            phase = (bit != 0u) ? gate->phase : 0u;
        }
        if ((on != 0u) && (gate->pattern == QASM_PERMUTE_SWAP))
        {
            const unsigned long long other = 1ULL << gate->second;
            const unsigned int other_bit = ((state_index & other) != 0ULL) ? 1u : 0u;
            source = (bit != other_bit) ? (state_index ^ target ^ other) : state_index;
        }
        index[0] = (unsigned int)source;
        index[1] = phase;
    }

    // One output of a record, `bits` wide at bit `offset`, as a 64-bit two's complement value. Returns 0 where the
    // value does not fit 64 bits.
    QASM_BOTH int qasm_output_read(const unsigned int *record, unsigned int offset, unsigned int bits, long long *value)
    {
        unsigned long long low = 0ULL;
        const unsigned int width_used = (bits < 64u) ? bits : 64u;
        for (unsigned int at = 0u; at < width_used; at += 1u)
        {
            const unsigned int place = offset + at;
            low |= (unsigned long long)((record[place >> 5u] >> (place & 31u)) & 1u) << at;
        }
        const unsigned int top = offset + bits - 1u;
        const unsigned int sign = (record[top >> 5u] >> (top & 31u)) & 1u;
        // every bit from 63 up to the top must repeat the sign
        for (unsigned int at = 63u; at < bits; at += 1u)
        {
            const unsigned int place = offset + at;
            if (((record[place >> 5u] >> (place & 31u)) & 1u) != sign)
            {
                return 0;
            }
        }
        if ((bits < 64u) && (sign != 0u))
        {
            low |= ~0ULL << bits;
        }
        *value = (long long)low;
        return 1;
    }

#ifdef __cplusplus
}
#endif

#endif
