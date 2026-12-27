// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// The self run against the dense port: every circuit's lanes on the host, from each basis state and from general
// states, each lane equal to the dense port's run from the same start amplitude for amplitude; then the same programs
// on the device inside one tessera job, their records equal to the host's word for word; then the errors.
#include "../../../includes/platform/platform.h"
#include "../src/qasm.h"

#include "memoria_operor/memoria_operor.h"

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} QasmResults;

static void qasm_test_check(QasmResults *results, int passed, const char *claim)
{
    results->checks += 1u;
    if (passed == 0)
    {
        results->failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL ");
            mmgr_line_put(output_line, claim);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ok   ");
        mmgr_line_put(output_line, claim);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static int qasm_test_error_here(long status, const EngineError *error)
{
    return (status == QASM_ERROR) && (error->type == ENGINE_ERROR_REQUEST) && (error->module == ENGINE_MODULE_QASM);
}

// the matrix gates: [out][in], and [2 t0 + t1][2 s0 + s1]
static QasmNumber qasm_test_hadamard[4];
static QasmNumber qasm_test_rotation[4];
static QasmNumber qasm_test_cnot[16];
static QasmNumber qasm_test_controlled_t[16];

static int qasm_test_gates(EngineError *error)
{
    QasmNumber minus_half_sqrt2;
    qasm_number_negate(&qasm_number_half_sqrt2, &minus_half_sqrt2);
    qasm_test_hadamard[0] = qasm_number_half_sqrt2;
    qasm_test_hadamard[1] = qasm_number_half_sqrt2;
    qasm_test_hadamard[2] = qasm_number_half_sqrt2;
    qasm_test_hadamard[3] = minus_half_sqrt2;
    for (unsigned int entry = 0u; entry < 16u; entry += 1u)
    {
        qasm_test_cnot[entry] = qasm_number_zero;
        qasm_test_controlled_t[entry] = qasm_number_zero;
    }
    // 00 -> 00, 01 -> 01, 11 -> 10, 10 -> 11: the control is the left qubit
    qasm_test_cnot[0] = qasm_number_one;
    qasm_test_cnot[5] = qasm_number_one;
    qasm_test_cnot[11] = qasm_number_one;
    qasm_test_cnot[14] = qasm_number_one;
    for (unsigned int diagonal = 0u; diagonal < 3u; diagonal += 1u)
    {
        qasm_test_controlled_t[5u * diagonal] = qasm_number_one;
    }
    qasm_test_controlled_t[15] = qasm_number_eighth_turn;
    // [[3/5, 4/5], [4/5, -3/5]]: a real rotation and reflection whose entries are rationals, not powers of sqrt2
    for (unsigned int entry = 0u; entry < 4u; entry += 1u)
    {
        qasm_test_rotation[entry] = qasm_number_zero;
    }
    return (qasm_rational_set(&qasm_test_rotation[0].real.rational, 3LL, 5LL, error) == 0L) &&
           (qasm_rational_set(&qasm_test_rotation[1].real.rational, 4LL, 5LL, error) == 0L) &&
           (qasm_rational_set(&qasm_test_rotation[2].real.rational, 4LL, 5LL, error) == 0L) &&
           (qasm_rational_set(&qasm_test_rotation[3].real.rational, -3LL, 5LL, error) == 0L);
}

typedef struct
{
    const char *name;
    unsigned int qubits;
    const QasmExactGate *gates;
    unsigned int gate_count;
} QasmTestCircuit;

static const QasmExactGate qasm_test_bell[] = {{QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
                                               {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL}};

static const QasmExactGate qasm_test_ghz3[] = {{QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
                                               {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL},
                                               {QASM_EXACT_GATE_CNOT, 0u, 2u, EMBED_NULL}};

static const QasmExactGate qasm_test_phased[] = {{QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
                                                 {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL},
                                                 {QASM_EXACT_GATE_CONTROLLED_PHASE, 0u, 1u, &qasm_number_eighth_turn}};

static const QasmExactGate qasm_test_five[] = {{QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
                                               {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL},
                                               {QASM_EXACT_GATE_CONTROLLED_PHASE, 0u, 1u, &qasm_number_eighth_turn},
                                               {QASM_EXACT_GATE_CNOT, 1u, 2u, EMBED_NULL},
                                               {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL}};

static const QasmExactGate qasm_test_paulis[] = {
    {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL}, {QASM_EXACT_GATE_H, 1u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_Y, 0u, 0u, EMBED_NULL}, {QASM_EXACT_GATE_Z, 1u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_S, 0u, 0u, EMBED_NULL}, {QASM_EXACT_GATE_CZ, 0u, 1u, EMBED_NULL},
    {QASM_EXACT_GATE_S, 1u, 0u, EMBED_NULL}, {QASM_EXACT_GATE_X, 0u, 0u, EMBED_NULL}};

static const QasmExactGate qasm_test_rational[] = {{QASM_EXACT_GATE_ONE_QUBIT, 1u, 0u, qasm_test_rotation},
                                                   {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
                                                   {QASM_EXACT_GATE_ONE_QUBIT, 0u, 0u, qasm_test_rotation},
                                                   {QASM_EXACT_GATE_CNOT, 1u, 0u, EMBED_NULL}};

static const QasmExactGate qasm_test_matrices[] = {{QASM_EXACT_GATE_ONE_QUBIT, 0u, 0u, qasm_test_hadamard},
                                                   {QASM_EXACT_GATE_TWO_QUBIT, 0u, 0u, qasm_test_cnot},
                                                   {QASM_EXACT_GATE_TWO_QUBIT, 1u, 0u, qasm_test_controlled_t},
                                                   {QASM_EXACT_GATE_X, 2u, 0u, EMBED_NULL}};

// |+...+>, a brick of controlled-T, H on every wire, the other brick, H on every wire
static const QasmExactGate qasm_test_scrambler[] = {
    {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 1u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 3u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_CONTROLLED_PHASE, 0u, 1u, &qasm_number_eighth_turn},
    {QASM_EXACT_GATE_CONTROLLED_PHASE, 2u, 3u, &qasm_number_eighth_turn},
    {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 1u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 3u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_CONTROLLED_PHASE, 1u, 2u, &qasm_number_eighth_turn},
    {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 1u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL},
    {QASM_EXACT_GATE_H, 3u, 0u, EMBED_NULL}};

static const QasmExactGate qasm_test_ghz5[] = {
    {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL},    {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL},
    {QASM_EXACT_GATE_CNOT, 1u, 2u, EMBED_NULL}, {QASM_EXACT_GATE_CNOT, 2u, 3u, EMBED_NULL},
    {QASM_EXACT_GATE_CNOT, 3u, 4u, EMBED_NULL}, {QASM_EXACT_GATE_CONTROLLED_PHASE, 3u, 4u, &qasm_number_eighth_turn},
    {QASM_EXACT_GATE_H, 4u, 0u, EMBED_NULL}};

// a circuit's gate count is a handful, represented by an unsigned int
#define QASM_TEST_GATES(gates_) (unsigned int)(EMBED_SIZEOF(gates_) / EMBED_SIZEOF((gates_)[0]))

static const QasmTestCircuit qasm_test_circuits[] = {
    {"Bell", 2u, qasm_test_bell, QASM_TEST_GATES(qasm_test_bell)},
    {"GHZ3", 3u, qasm_test_ghz3, QASM_TEST_GATES(qasm_test_ghz3)},
    {"Bell + controlled-T", 2u, qasm_test_phased, QASM_TEST_GATES(qasm_test_phased)},
    {"five gates", 3u, qasm_test_five, QASM_TEST_GATES(qasm_test_five)},
    {"Y, Z, S, CZ, X", 2u, qasm_test_paulis, QASM_TEST_GATES(qasm_test_paulis)},
    {"rational rotation", 2u, qasm_test_rational, QASM_TEST_GATES(qasm_test_rational)},
    {"matrix gates", 3u, qasm_test_matrices, QASM_TEST_GATES(qasm_test_matrices)},
    {"scrambler", 4u, qasm_test_scrambler, QASM_TEST_GATES(qasm_test_scrambler)},
    {"GHZ5 + controlled-T", 5u, qasm_test_ghz5, QASM_TEST_GATES(qasm_test_ghz5)}};

#define QASM_TEST_CIRCUITS (EMBED_SIZEOF(qasm_test_circuits) / EMBED_SIZEOF(qasm_test_circuits[0]))

// the general states: lanes of signed rationals in every part over the common denominator 12, none of them a basis
// state
#define QASM_TEST_GENERAL_LANES 3u

static int qasm_test_general(unsigned int qubits, QasmNumber *inputs, EngineError *error)
{
    const unsigned int amplitudes = 1u << qubits;
    int built = 1;
    for (unsigned int lane = 0u; built && (lane < QASM_TEST_GENERAL_LANES); lane += 1u)
    {
        for (unsigned int amplitude = 0u; built && (amplitude < amplitudes); amplitude += 1u)
        {
            QasmNumber *const number = &inputs[(lane * amplitudes) + amplitude];
            // the lane and the amplitude are below 2^5. Each fits in a long long
            const long long k = (long long)lane;
            const long long t = (long long)amplitude;
            built = (qasm_rational_set(&number->real.rational, k + 1LL - t, 2LL, error) == 0L) &&
                    (qasm_rational_set(&number->real.sqrt2, t - k, 3LL, error) == 0L) &&
                    (qasm_rational_set(&number->imaginary.rational, (2LL * k) - t, 4LL, error) == 0L) &&
                    (qasm_rational_set(&number->imaginary.sqrt2, -1LL - k, 6LL, error) == 0L);
        }
    }
    return built;
}

// every lane against the dense port run from the same start: the lane's input, or |lane> without inputs
static int qasm_test_matches_dense(const QasmTestCircuit *circuit, const QasmNumber *inputs, unsigned long long lanes,
                                   const QasmNumber *outputs, EngineError *error)
{
    const unsigned int amplitudes = 1u << circuit->qubits;
    QasmDense dense = {0u, EMBED_NULL};
    int agree = (qasm_dense_alloc(&dense, circuit->qubits, error) == 0L);
    for (unsigned long long lane = 0ULL; agree && (lane < lanes); lane += 1ULL)
    {
        for (unsigned int amplitude = 0u; amplitude < amplitudes; amplitude += 1u)
        {
            const QasmNumber *const basis = (amplitude == lane) ? &qasm_number_one : &qasm_number_zero;
            dense.amplitudes[amplitude] = (inputs != EMBED_NULL) ? inputs[(lane * amplitudes) + amplitude] : *basis;
        }
        for (unsigned int gate = 0u; agree && (gate < circuit->gate_count); gate += 1u)
        {
            agree = (qasm_dense_apply(&dense, &circuit->gates[gate], error) == 0L);
        }
        for (unsigned int amplitude = 0u; agree && (amplitude < amplitudes); amplitude += 1u)
        {
            agree = qasm_number_equal(&dense.amplitudes[amplitude], &outputs[(lane * amplitudes) + amplitude]);
        }
    }
    qasm_dense_release(&dense);
    return agree;
}

static int qasm_test_run(const QasmTestCircuit *circuit, const QasmNumber *inputs, unsigned long long lanes,
                         int on_host, QasmNumber *outputs, unsigned int *records, unsigned long long capacity,
                         QasmSelfMeasurement *measurement)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const QasmSelfRequest request = {
        circuit->qubits, circuit->gates, circuit->gate_count, inputs, lanes, on_host, outputs, records,
        capacity,        &error};
    if (qasm_self_run(&request, measurement) == QASM_ERROR)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, circuit->name);
            mmgr_line_put(output_line, " errored on the ");
            mmgr_line_put(output_line, (on_host != 0) ? "host" : "device");
            mmgr_line_put(output_line, ": error type ");
            mmgr_line_decimal_signed(output_line, (int)error.type);
            mmgr_line_put(output_line, ", module ");
            mmgr_line_decimal_signed(output_line, (int)error.module);
            mmgr_line_put(output_line, ", site ");
            mmgr_line_decimal(output_line, error.site, 1u);
            mmgr_line_put(output_line, ", status ");
            mmgr_line_decimal_signed(output_line, error.status);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        return 0;
    }
    return 1;
}

// the host against the dense port; the widest run's device bytes, which the job declares
static unsigned long long qasm_test_host(QasmResults *results)
{
    unsigned long long widest = 0ULL;
    char claim[256];
    for (unsigned int which = 0u; which < QASM_TEST_CIRCUITS; which += 1u)
    {
        const QasmTestCircuit *const circuit = &qasm_test_circuits[which];
        const unsigned int amplitudes = 1u << circuit->qubits;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        // widening: at max 2^10 numbers
        QasmNumber *const outputs =
            (QasmNumber *)platform_cell_cleared((embed_word)amplitudes * amplitudes, EMBED_SIZEOF(QasmNumber),
                                                platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        QasmNumber *const general = (QasmNumber *)platform_cell_cleared(
            (embed_word)QASM_TEST_GENERAL_LANES * amplitudes, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        QasmSelfMeasurement measurement;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &measurement, .bytes = EMBED_SIZEOF(measurement), .val = 0);
        const int basis = (outputs != EMBED_NULL) && (general != EMBED_NULL) &&
                          qasm_test_run(circuit, EMBED_NULL, amplitudes, 1, outputs, EMBED_NULL, 0ULL, &measurement) &&
                          qasm_test_matches_dense(circuit, EMBED_NULL, amplitudes, outputs, &error);
        {
            VerbaLinea buffer_line = mmgr_line_over(claim, EMBED_SIZEOF(claim));
            mmgr_line_put(&buffer_line, "self: ");
            mmgr_line_put(&buffer_line, circuit->name);
            mmgr_line_put(&buffer_line, ", ");
            mmgr_line_decimal(&buffer_line, circuit->qubits, 1u);
            mmgr_line_put(&buffer_line, " qubits, ");
            mmgr_line_decimal(&buffer_line, circuit->gate_count, 1u);
            mmgr_line_put(&buffer_line, " gates: each of the ");
            mmgr_line_decimal(&buffer_line, amplitudes, 1u);
            mmgr_line_put(&buffer_line, " basis lanes on the host equals the dense port");
            (void)mmgr_line_finish(&buffer_line);
        }
        qasm_test_check(results, basis, claim);
        if (basis)
        {
            {
                VerbaLinea *const output_line = platform_line_out();
                mmgr_line_put(output_line, "         ");
                mmgr_line_decimal(output_line, measurement.steps, 1u);
                mmgr_line_put(output_line, " steps, ");
                mmgr_line_decimal(output_line, measurement.file_limbs, 1u);
                mmgr_line_put(output_line, " file limbs, ");
                mmgr_line_decimal(output_line, measurement.in_limbs, 1u);
                mmgr_line_put(output_line, " in limbs, ");
                mmgr_line_decimal(output_line, measurement.out_limbs, 1u);
                mmgr_line_put(output_line, " out limbs, ");
                mmgr_line_decimal(output_line, measurement.device_bytes, 1u);
                mmgr_line_put(output_line, " device bytes, ");
                mmgr_line_decimal(output_line, measurement.microseconds, 1u);
                mmgr_line_put(output_line, " us");
                mmgr_line_ch(output_line, '\n');
                platform_line_out_ended();
            }
            widest = (measurement.device_bytes > widest) ? measurement.device_bytes : widest;
        }
        const int moved =
            (outputs != EMBED_NULL) && (general != EMBED_NULL) && qasm_test_general(circuit->qubits, general, &error) &&
            qasm_test_run(circuit, general, QASM_TEST_GENERAL_LANES, 1, outputs, EMBED_NULL, 0ULL, &measurement) &&
            qasm_test_matches_dense(circuit, general, QASM_TEST_GENERAL_LANES, outputs, &error);
        {
            VerbaLinea buffer_line = mmgr_line_over(claim, EMBED_SIZEOF(claim));
            mmgr_line_put(&buffer_line, "self: ");
            mmgr_line_put(&buffer_line, circuit->name);
            mmgr_line_put(&buffer_line, ": ");
            mmgr_line_decimal(&buffer_line, QASM_TEST_GENERAL_LANES, 1u);
            mmgr_line_put(&buffer_line, " general lanes on the host equal the dense port from the same states");
            (void)mmgr_line_finish(&buffer_line);
        }
        qasm_test_check(results, moved, claim);
        platform_cell_released(outputs, platform_place_g_program_owner);
        platform_cell_released(general, platform_place_g_program_owner);
    }
    return widest;
}

// One launch on the device against the same lanes on the host: every record limb and every state equal. The host's
// first run arranges the program and gives the record's limbs.
static void qasm_test_agree(QasmResults *results, const QasmTestCircuit *circuit, const QasmNumber *inputs,
                            unsigned long long lanes, const char *which)
{
    const unsigned int amplitudes = 1u << circuit->qubits;
    // the lanes are at max 2^5: the numbers are at max 2^10, represented by an embed_word
    const embed_word numbers = (embed_word)(lanes * amplitudes);
    QasmNumber *const host_outputs = (QasmNumber *)platform_cell_cleared(
        numbers, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    QasmNumber *const device_outputs = (QasmNumber *)platform_cell_cleared(
        numbers, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    QasmSelfMeasurement host;
    QasmSelfMeasurement device;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &host, .bytes = EMBED_SIZEOF(host), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &device, .bytes = EMBED_SIZEOF(device), .val = 0);
    int agree = (host_outputs != EMBED_NULL) && (device_outputs != EMBED_NULL) &&
                qasm_test_run(circuit, inputs, lanes, 1, host_outputs, EMBED_NULL, 0ULL, &host);
    // widening: the out limbs are an unsigned int
    const unsigned long long capacity = lanes * (unsigned long long)host.out_limbs;
    // at max 2^5 records of a layout the host just arranged, represented by an embed_word
    unsigned int *const host_records =
        agree ? (unsigned int *)platform_cell_cleared((embed_word)capacity, EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
              : EMBED_NULL;
    unsigned int *const device_records =
        agree ? (unsigned int *)platform_cell_cleared((embed_word)capacity, EMBED_SIZEOF(unsigned int),
                                                      platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY)
              : EMBED_NULL;
    agree = agree && (host_records != EMBED_NULL) && (device_records != EMBED_NULL) &&
            qasm_test_run(circuit, inputs, lanes, 1, host_outputs, host_records, capacity, &host) &&
            qasm_test_run(circuit, inputs, lanes, 0, device_outputs, device_records, capacity, &device) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = host_records, .other = device_records,
                        .bytes = (embed_word)capacity * EMBED_SIZEOF(unsigned int)) == 0);
    for (embed_word number = 0u; agree && (number < numbers); number += 1u)
    {
        agree = qasm_number_equal(&host_outputs[number], &device_outputs[number]);
    }
    char claim[256];
    {
        VerbaLinea buffer_line = mmgr_line_over(claim, EMBED_SIZEOF(claim));
        mmgr_line_put(&buffer_line, "self: ");
        mmgr_line_put(&buffer_line, circuit->name);
        mmgr_line_put(&buffer_line, ", ");
        mmgr_line_decimal(&buffer_line, lanes, 1u);
        mmgr_line_put(&buffer_line, " ");
        mmgr_line_put(&buffer_line, which);
        mmgr_line_put(&buffer_line, " lanes in one launch on the device: ");
        mmgr_line_decimal(&buffer_line, capacity, 1u);
        mmgr_line_put(&buffer_line, " record limbs equal the host's word for word");
        (void)mmgr_line_finish(&buffer_line);
    }
    qasm_test_check(results, agree, claim);
    if (agree)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "         device ");
        mmgr_line_decimal(output_line, device.microseconds, 1u);
        mmgr_line_put(output_line, " us, host ");
        mmgr_line_decimal(output_line, host.microseconds, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    platform_cell_released(host_outputs, platform_place_g_program_owner);
    platform_cell_released(device_outputs, platform_place_g_program_owner);
    platform_cell_released(host_records, platform_place_g_program_owner);
    platform_cell_released(device_records, platform_place_g_program_owner);
}

static void qasm_test_device(QasmResults *results)
{
    for (unsigned int which = 0u; which < QASM_TEST_CIRCUITS; which += 1u)
    {
        const QasmTestCircuit *const circuit = &qasm_test_circuits[which];
        const unsigned int amplitudes = 1u << circuit->qubits;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        qasm_test_agree(results, circuit, EMBED_NULL, amplitudes, "basis");
        // widening: at max 2^5 amplitudes a lane
        QasmNumber *const general = (QasmNumber *)platform_cell_cleared(
            (embed_word)QASM_TEST_GENERAL_LANES * amplitudes, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner,
            PLATFORM_TIER_TEMPORARY);
        if ((general != EMBED_NULL) && qasm_test_general(circuit->qubits, general, &error))
        {
            qasm_test_agree(results, circuit, general, QASM_TEST_GENERAL_LANES, "general");
        }
        else
        {
            qasm_test_check(results, 0, "self: the general lanes build for the device");
        }
        platform_cell_released(general, platform_place_g_program_owner);
    }
}

static void qasm_test_errors(QasmResults *results)
{
    QasmNumber outputs[4];
    unsigned int records[1];
    QasmSelfMeasurement measurement;
    const QasmExactGate over_limit = {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL};
    const QasmSelfRequest none = {0u, qasm_test_bell, 2u, EMBED_NULL, 1ULL, 1, outputs, EMBED_NULL, 0ULL, EMBED_NULL};
    const QasmSelfRequest cases[5] = {
        {0u, qasm_test_bell, 2u, EMBED_NULL, 1ULL, 1, outputs, EMBED_NULL, 0ULL, EMBED_NULL},
        {QASM_SELF_QUBITS_MAX + 1u, qasm_test_bell, 2u, EMBED_NULL, 1ULL, 1, outputs, EMBED_NULL, 0ULL, EMBED_NULL},
        {2u, qasm_test_bell, 2u, EMBED_NULL, 3ULL, 1, outputs, EMBED_NULL, 0ULL, EMBED_NULL},
        {2u, &over_limit, 1u, EMBED_NULL, 4ULL, 1, outputs, EMBED_NULL, 0ULL, EMBED_NULL},
        {2u, qasm_test_bell, 2u, EMBED_NULL, 4ULL, 1, outputs, records, 1ULL, EMBED_NULL}};
    static const char *const claims[5] = {
        "self: no qubits errors, a request error from qasm",
        "self: qubits past QASM_SELF_QUBITS_MAX error, a request error from qasm",
        "self: basis lanes other than 2^qubits error, a request error from qasm",
        "self: a gate on a qubit past the state errors, a request error from qasm",
        "self: record capacity short of the lanes' records errors, a request error from qasm"};
    for (unsigned int at = 0u; at < 5u; at += 1u)
    {
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        QasmSelfRequest request = cases[at];
        request.error = &error;
        qasm_test_check(results, qasm_test_error_here(qasm_self_run(&request, &measurement), &error), claims[at]);
    }
    qasm_test_check(results, qasm_self_run(&none, &measurement) == QASM_ERROR, "self: a request with no error errors");
    // A state whose fields are 201 bits wide: 128 of them take 7 limbs each, past the register file's 256, and the
    // layout errors on the program before any lane runs.
    const unsigned int amplitudes = 1u << QASM_SELF_QUBITS_MAX;
    QasmNumber *const wide = (QasmNumber *)platform_cell_cleared(
        amplitudes, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    QasmNumber *const landed = (QasmNumber *)platform_cell_cleared(
        amplitudes, EMBED_SIZEOF(QasmNumber), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int errored = 0;
    if ((wide != EMBED_NULL) && (landed != EMBED_NULL))
    {
        for (unsigned int amplitude = 0u; amplitude < amplitudes; amplitude += 1u)
        {
            wide[amplitude] = qasm_number_zero;
        }
        orior_exact_zero(&wide[0].real.rational.numerator);
        wide[0].real.rational.numerator.limb[6] = 1u << 8u;
        wide[0].real.rational.numerator.sign = 1;
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        const QasmSelfRequest request = {QASM_SELF_QUBITS_MAX,
                                         qasm_test_ghz5,
                                         QASM_TEST_GATES(qasm_test_ghz5),
                                         wide,
                                         1ULL,
                                         1,
                                         landed,
                                         EMBED_NULL,
                                         0ULL,
                                         &error};
        errored = (qasm_self_run(&request, &measurement) == QASM_ERROR) && (error.type == ENGINE_ERROR_REQUEST) &&
                  (error.module == ENGINE_MODULE_KEY_SCHEDULE);
    }
    qasm_test_check(
        results, errored,
        "self: 2^200 in a 5-qubit lane is past the register file, and the layout errors on it before any run");
    platform_cell_released(wide, platform_place_g_program_owner);
    platform_cell_released(landed, platform_place_g_program_owner);
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    QasmResults results = {0u, 0u};
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    qasm_test_check(&results, qasm_test_gates(&error), "self: the matrix gates build");
    const unsigned long long widest = qasm_test_host(&results);
    qasm_test_errors(&results);
    QasmJob *job = EMBED_NULL;
    static const unsigned char named[] = "qasm_self_test";
    if (qasm_job_submit(named, EMBED_SIZEOF(named) - 1u, (widest != 0ULL) ? widest : 1ULL, &job, &error) == QASM_ERROR)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL the device's tessera daemon did not admit the test (error type ");
            mmgr_line_decimal_signed(output_line, (int)error.type);
            mmgr_line_put(output_line, ", module ");
            mmgr_line_decimal_signed(output_line, (int)error.module);
            mmgr_line_put(output_line, ", site ");
            mmgr_line_decimal(output_line, error.site, 1u);
            mmgr_line_put(output_line, ")");
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        results.failed += 1u;
    }
    else
    {
        qasm_test_device(&results);
        EngineError released;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &released, .bytes = EMBED_SIZEOF(released), .val = 0);
        qasm_job_release(job, &released);
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  qasm self test: ");
        mmgr_line_decimal(output_line, results.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, results.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (results.failed == 0u) ? 0 : 1;
}
