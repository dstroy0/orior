// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_exact_test.cu: the exact port against the values of its models: the gates, the MPS qubits, the symbols and the
// lens
#include "../../../includes/platform/platform.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// The four Python models' demonstrations, run on the port, each result checked against the value the Python printed
// (exact_qubits.py, mps_qubits.py, symbolic_qubits.py and boundary_lens.py 13 13 8 6 2024 1 16 30).
#include "../src/qasm.h"

typedef struct
{
    unsigned int checks;
    unsigned int failed;
} QasmResults;

static void qasm_test_check(QasmResults *results, int passed, const char *claim);

static int qasm_test_short_is(const QasmNumber *value, const char *expected, EngineError *error);

static int qasm_test_function_is(const QasmRationalFunction *value, const char *expected, EngineError *error);

static int qasm_test_clean(const EngineError *error);

static int qasm_test_error_here(long status, const EngineError *error);

static void qasm_test_gates(void);

// one build runs on the chain or on the dense state. A check can compare the two amplitude for amplitude
typedef struct
{
    QasmChain *chain;
    QasmDense *dense;
} QasmTestTarget;

static long qasm_test_one(const QasmTestTarget *target, const QasmNumber *gate, unsigned int site, EngineError *error);

static long qasm_test_two(const QasmTestTarget *target, const QasmNumber *gate, unsigned int site, EngineError *error);

static long qasm_test_ghz(const QasmTestTarget *target, unsigned int sites, EngineError *error);

static long qasm_test_ghz_t(const QasmTestTarget *target, unsigned int sites, EngineError *error);

static long qasm_test_scrambler(const QasmTestTarget *target, unsigned int sites, unsigned int depth,
                                EngineError *error);

static long qasm_test_scrambler_six(const QasmTestTarget *target, unsigned int sites, EngineError *error);

static int qasm_test_bonds_are(const QasmChain *chain, const unsigned int *bonds);

static void qasm_test_bits(unsigned long long index, unsigned int sites, unsigned char *bits);

static int qasm_test_amplitude_is(const QasmChain *chain, unsigned int value, const char *expected, EngineError *error);

static int qasm_test_norm_is_one(const QasmChain *chain, EngineError *error);

static void qasm_test_exact_qubits(QasmResults *results);

typedef long (*QasmTestBuild)(const QasmTestTarget *target, unsigned int sites, EngineError *error);

static int qasm_test_cross(QasmTestBuild build, EngineError *error);

// the symbolic gates and observables, as symbolic_qubits.py builds them over a field
typedef struct
{
    QasmRationalFunction hadamard[4];
    QasmRationalFunction cnot[16];
    QasmRationalFunction cphase[16];
    QasmRationalFunction identity[4];
    QasmRationalFunction pauli_x[4];
    QasmRationalFunction pauli_z[4];
    QasmRationalFunction local_phase[4];
    QasmRationalFunction omega;
} QasmTestSymbols;

// the gates, as mps_qubits.py builds them: [out][in], and [2 t0 + t1][2 s0 + s1]
static QasmNumber qasm_test_hadamard[4];

static QasmNumber qasm_test_cnot[16];

static QasmNumber qasm_test_controlled_t[16];

static QasmNumber qasm_test_controlled_t_back[16];

static void qasm_test_mps_qubits(QasmResults *results)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long start = engine_clock_microseconds();

    // Bell
    QasmChain bell = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_bell = {&bell, EMBED_NULL};
    const unsigned int bell_bonds[1] = {2u};
    const int bell_built = (qasm_chain_alloc(&bell, qasm_field_of_numbers(), 2u, &error) == 0L) &&
                           (qasm_test_ghz(&on_bell, 2u, &error) == 0L);
    qasm_test_check(results,
                    bell_built && qasm_test_bonds_are(&bell, bell_bonds) && (qasm_chain_elements(&bell) == 8ULL) &&
                        qasm_test_norm_is_one(&bell, &error) &&
                        qasm_test_amplitude_is(&bell, 0u, "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_amplitude_is(&bell, 1u, "1/2*sqrt2 + 0 i", &error),
                    "mps: Bell, bond [2], 8 elements, <psi|psi> exactly 1, <00| = <11| = 1/2*sqrt2 + 0 i");

    // GHZ-6
    QasmChain ghz_six = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_ghz_six = {&ghz_six, EMBED_NULL};
    const unsigned int ghz_six_bonds[5] = {2u, 2u, 2u, 2u, 2u};
    const int ghz_six_built = (qasm_chain_alloc(&ghz_six, qasm_field_of_numbers(), 6u, &error) == 0L) &&
                              (qasm_test_ghz(&on_ghz_six, 6u, &error) == 0L);
    qasm_test_check(results,
                    ghz_six_built && qasm_test_bonds_are(&ghz_six, ghz_six_bonds) &&
                        (qasm_chain_elements(&ghz_six) == 40ULL) && qasm_test_norm_is_one(&ghz_six, &error) &&
                        qasm_test_amplitude_is(&ghz_six, 0u, "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_amplitude_is(&ghz_six, 1u, "1/2*sqrt2 + 0 i", &error),
                    "mps: GHZ-6, bonds [2, 2, 2, 2, 2], 40 elements, <psi|psi> exactly 1");

    // GHZ-4, then a controlled-T on the last pair
    QasmChain ghz_t = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_ghz_t = {&ghz_t, EMBED_NULL};
    const unsigned int ghz_t_bonds[3] = {2u, 2u, 2u};
    const int ghz_t_built = (qasm_chain_alloc(&ghz_t, qasm_field_of_numbers(), 4u, &error) == 0L) &&
                            (qasm_test_ghz_t(&on_ghz_t, 4u, &error) == 0L);
    qasm_test_check(results,
                    ghz_t_built && qasm_test_bonds_are(&ghz_t, ghz_t_bonds) && (qasm_chain_elements(&ghz_t) == 24ULL) &&
                        qasm_test_norm_is_one(&ghz_t, &error) &&
                        qasm_test_amplitude_is(&ghz_t, 0u, "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_amplitude_is(&ghz_t, 1u, "1/2 + 1/2 i", &error),
                    "mps: GHZ-4 + controlled-T, bonds [2, 2, 2], 24 elements, <1111| = 1/2 + 1/2 i");

    // GHZ-100
    const unsigned long long hundred_start = engine_clock_microseconds();
    QasmChain ghz_hundred = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_ghz_hundred = {&ghz_hundred, EMBED_NULL};
    const int hundred_built = (qasm_chain_alloc(&ghz_hundred, qasm_field_of_numbers(), 100u, &error) == 0L) &&
                              (qasm_test_ghz(&on_ghz_hundred, 100u, &error) == 0L);
    unsigned int widest = 0u;
    for (unsigned int site = 0u; (hundred_built != 0) && ((site + 1u) < 100u); site += 1u)
    {
        const unsigned int bond = qasm_chain_bond(&ghz_hundred, site);
        widest = (bond > widest) ? bond : widest;
    }
    qasm_test_check(results,
                    hundred_built && (widest == 2u) && (qasm_chain_elements(&ghz_hundred) == 792ULL) &&
                        qasm_test_norm_is_one(&ghz_hundred, &error) &&
                        qasm_test_amplitude_is(&ghz_hundred, 0u, "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_amplitude_is(&ghz_hundred, 1u, "1/2*sqrt2 + 0 i", &error),
                    "mps: GHZ-100, widest bond 2, 792 elements, <psi|psi> exactly 1, both ends 1/2*sqrt2 + 0 i");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  GHZ-100: ");
        mmgr_line_decimal(output_line, qasm_chain_elements(&ghz_hundred), 1u);
        mmgr_line_put(output_line, " field elements, ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - hundred_start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // the scrambler: 10 qubits, depth 6
    const unsigned long long scrambler_start = engine_clock_microseconds();
    QasmChain scrambled = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_scrambled = {&scrambled, EMBED_NULL};
    const unsigned int scrambled_bonds[9] = {2u, 3u, 6u, 8u, 8u, 8u, 6u, 3u, 2u};
    const int scrambled_built = (qasm_chain_alloc(&scrambled, qasm_field_of_numbers(), 10u, &error) == 0L) &&
                                (qasm_test_scrambler(&on_scrambled, 10u, 6u, &error) == 0L);
    qasm_test_check(results,
                    scrambled_built && qasm_test_bonds_are(&scrambled, scrambled_bonds) &&
                        (qasm_chain_elements(&scrambled) == 552ULL) && qasm_test_norm_is_one(&scrambled, &error),
                    "mps: scrambler 10 x 6, bonds [2, 3, 6, 8, 8, 8, 6, 3, 2], 552 elements, <psi|psi> exactly 1");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  scrambler: bonds");
        platform_line_out_ended();
    }
    for (unsigned int site = 0u; (scrambled_built != 0) && ((site + 1u) < 10u); site += 1u)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, " ");
        mmgr_line_decimal(output_line, qasm_chain_bond(&scrambled, site), 1u);
        platform_line_out_ended();
    }
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, ", ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - scrambler_start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }

    // reversibility on the compact form
    QasmChain round_trip = {EMBED_NULL, 0u, EMBED_NULL};
    QasmChain ground = {EMBED_NULL, 0u, EMBED_NULL};
    const QasmTestTarget on_round_trip = {&round_trip, EMBED_NULL};
    int turned = (qasm_chain_alloc(&round_trip, qasm_field_of_numbers(), 5u, &error) == 0L) &&
                 (qasm_chain_alloc(&ground, qasm_field_of_numbers(), 5u, &error) == 0L) &&
                 (qasm_test_one(&on_round_trip, qasm_test_hadamard, 0u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 0u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 1u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_controlled_t, 2u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 3u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 3u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_controlled_t_back, 2u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 1u, &error) == 0L) &&
                 (qasm_test_two(&on_round_trip, qasm_test_cnot, 0u, &error) == 0L) &&
                 (qasm_test_one(&on_round_trip, qasm_test_hadamard, 0u, &error) == 0L);
    for (unsigned long long index = 0ULL; (turned != 0) && (index < 32ULL); index += 1ULL)
    {
        unsigned char bits[5];
        QasmNumber returned = qasm_number_zero;
        QasmNumber expected = qasm_number_zero;
        qasm_test_bits(index, 5u, bits);
        turned = (qasm_chain_amplitude(&round_trip, bits, &returned, &error) == 0L) &&
                 (qasm_chain_amplitude(&ground, bits, &expected, &error) == 0L) &&
                 qasm_number_equal(&returned, &expected);
    }
    qasm_test_check(results, turned, "mps: a five-qubit circuit, then its exact inverse, returns |00000> to the bit");

    // compact against dense
    qasm_test_check(results, qasm_test_cross(qasm_test_ghz, &error),
                    "mps: cross-check GHZ chain, compact against dense on 6 qubits, all 64 amplitudes agree");
    qasm_test_check(results, qasm_test_cross(qasm_test_ghz_t, &error),
                    "mps: cross-check GHZ + controlled-T, compact against dense on 6 qubits, all 64 agree");
    qasm_test_check(results, qasm_test_cross(qasm_test_scrambler_six, &error),
                    "mps: cross-check scrambler depth 6, compact against dense on 6 qubits, all 64 agree");

    // the chain's seal repeats and distinguishes GHZ-6 from GHZ-4 + controlled-T
    unsigned char six_root[ENGINE_SIGNUM_BYTES];
    unsigned char six_again[ENGINE_SIGNUM_BYTES];
    unsigned char t_root[ENGINE_SIGNUM_BYTES];
    const int sealed = ghz_six_built && ghz_t_built && (qasm_chain_seal(&ghz_six, six_root, &error) == 0L) &&
                       (qasm_chain_seal(&ghz_six, six_again, &error) == 0L) &&
                       (qasm_chain_seal(&ghz_t, t_root, &error) == 0L);
    qasm_test_check(
        results,
        sealed &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = six_root, .other = six_again, .bytes = EMBED_SIZEOF(six_root)) ==
             0) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = six_root, .other = t_root, .bytes = EMBED_SIZEOF(six_root)) != 0),
        "mps: the chain's seal repeats, and two different states seal differently");

    EngineError engine_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &engine_error, .bytes = EMBED_SIZEOF(engine_error), .val = 0);
    qasm_test_check(results,
                    qasm_test_error_here(qasm_chain_apply_two(&bell, qasm_test_cnot, 1u, &engine_error), &engine_error),
                    "mps: a two-site gate on the last site errors, a request error from qasm");
    // site + 1 wraps here and reads past the tensors
    qasm_test_check(results, (qasm_chain_bond(&bell, 1u) == 0u) && (qasm_chain_bond(&bell, 0xFFFFFFFFu) == 0u),
                    "mps: the bond past the last cut is 0, the widest site index included");
    qasm_test_check(results, qasm_test_clean(&error), "mps: no error was raised on the paths that succeeded");
    qasm_chain_release(&bell);
    qasm_chain_release(&ghz_six);
    qasm_chain_release(&ghz_t);
    qasm_chain_release(&ghz_hundred);
    qasm_chain_release(&scrambled);
    qasm_chain_release(&round_trip);
    qasm_chain_release(&ground);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  mps qubits: ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static long qasm_test_symbol(QasmRationalFunction *function, const QasmNumber *coefficient, int exponent,
                             EngineError *error)
{
    return qasm_rational_function_set(function, coefficient, exponent, error);
}

static long qasm_test_symbols(QasmTestSymbols *symbols, EngineError *error)
{
    QasmNumber minus_half_sqrt2;
    qasm_number_negate(&qasm_number_half_sqrt2, &minus_half_sqrt2);
    long status = qasm_test_symbol(&symbols->omega, &qasm_number_one, 1, error);
    for (unsigned int entry = 0u; (status == 0L) && (entry < 16u); entry += 1u)
    {
        const int cnot_one = (entry == 0u) || (entry == 5u) || (entry == 11u) || (entry == 14u);
        const int diagonal = (entry == 0u) || (entry == 5u) || (entry == 10u);
        status = qasm_test_symbol(&symbols->cnot[entry], cnot_one ? &qasm_number_one : &qasm_number_zero, 0, error);
        status = (status == 0L) ? qasm_test_symbol(&symbols->cphase[entry],
                                                   diagonal ? &qasm_number_one : &qasm_number_zero, 0, error)
                                : status;
    }
    status = (status == 0L) ? qasm_rational_function_copy(&symbols->omega, &symbols->cphase[15], error) : status;
    for (unsigned int entry = 0u; (status == 0L) && (entry < 4u); entry += 1u)
    {
        const int diagonal = (entry == 0u) || (entry == 3u);
        status = qasm_test_symbol(&symbols->hadamard[entry],
                                  (entry == 3u) ? &minus_half_sqrt2 : &qasm_number_half_sqrt2, 0, error);
        status = (status == 0L) ? qasm_test_symbol(&symbols->identity[entry],
                                                   diagonal ? &qasm_number_one : &qasm_number_zero, 0, error)
                                : status;
        status = (status == 0L) ? qasm_test_symbol(&symbols->pauli_x[entry],
                                                   diagonal ? &qasm_number_zero : &qasm_number_one, 0, error)
                                : status;
        status = (status == 0L)
                     ? qasm_test_symbol(&symbols->pauli_z[entry],
                                        (entry == 0u) ? &qasm_number_one
                                                      : ((entry == 3u) ? &qasm_number_minus_one : &qasm_number_zero),
                                        0, error)
                     : status;
        status = (status == 0L) ? qasm_test_symbol(&symbols->local_phase[entry],
                                                   diagonal ? &qasm_number_one : &qasm_number_zero, 0, error)
                                : status;
    }
    status = (status == 0L) ? qasm_rational_function_copy(&symbols->omega, &symbols->local_phase[3], error) : status;
    return status;
}

static void qasm_test_symbols_release(QasmTestSymbols *symbols)
{
    for (unsigned int entry = 0u; entry < 16u; entry += 1u)
    {
        qasm_rational_function_release(&symbols->cnot[entry]);
        qasm_rational_function_release(&symbols->cphase[entry]);
    }
    for (unsigned int entry = 0u; entry < 4u; entry += 1u)
    {
        qasm_rational_function_release(&symbols->hadamard[entry]);
        qasm_rational_function_release(&symbols->identity[entry]);
        qasm_rational_function_release(&symbols->pauli_x[entry]);
        qasm_rational_function_release(&symbols->pauli_z[entry]);
        qasm_rational_function_release(&symbols->local_phase[entry]);
    }
    qasm_rational_function_release(&symbols->omega);
}

// <psi|O|psi> with one site's operator per site, copied into a run of entries the chain reads
static long qasm_test_lens(const QasmChain *chain, const QasmRationalFunction *const *each, QasmRationalFunction *value,
                           EngineError *error)
{
    QasmRationalFunction operators[12];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = operators, .bytes = EMBED_SIZEOF(operators), .val = 0);
    long status = 0L;
    for (unsigned int site = 0u; (status == 0L) && (site < chain->sites); site += 1u)
    {
        for (unsigned int entry = 0u; (status == 0L) && (entry < 4u); entry += 1u)
        {
            status = qasm_rational_function_copy(&each[site][entry], &operators[(4u * site) + entry], error);
        }
    }
    status = (status == 0L) ? qasm_chain_expectation(chain, operators, value, error) : status;
    for (unsigned int entry = 0u; entry < 12u; entry += 1u)
    {
        qasm_rational_function_release(&operators[entry]);
    }
    return status;
}

static void qasm_test_symbolic_qubits(QasmResults *results)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long start = engine_clock_microseconds();
    QasmTestSymbols symbols;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &symbols, .bytes = EMBED_SIZEOF(symbols), .val = 0);
    const int symbols_built = (qasm_test_symbols(&symbols, &error) == 0L);
    qasm_test_check(results, symbols_built, "symbolic: the gates and observables build over Q(sqrt2)[i](w)");

    // the delta-Bell state (|00> + w|11>)/sqrt2
    QasmChain bell = {EMBED_NULL, 0u, EMBED_NULL};
    const unsigned int bell_bonds[1] = {2u};
    const int bell_built = symbols_built && (qasm_chain_alloc(&bell, qasm_field_of_functions(), 2u, &error) == 0L) &&
                           (qasm_chain_apply_one(&bell, symbols.hadamard, 0u, &error) == 0L) &&
                           (qasm_chain_apply_two(&bell, symbols.cnot, 0u, &error) == 0L) &&
                           (qasm_chain_apply_two(&bell, symbols.cphase, 0u, &error) == 0L);
    QasmRationalFunction value;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &value, .bytes = EMBED_SIZEOF(value), .val = 0);
    const unsigned char zeros[2] = {0u, 0u};
    const unsigned char ones[2] = {1u, 1u};
    qasm_test_check(results,
                    bell_built && qasm_test_bonds_are(&bell, bell_bonds) &&
                        (qasm_chain_amplitude(&bell, zeros, &value, &error) == 0L) &&
                        qasm_test_function_is(&value, "1/2sqrt2", &error) &&
                        (qasm_chain_amplitude(&bell, ones, &value, &error) == 0L) &&
                        qasm_test_function_is(&value, "(1/2sqrt2)w", &error),
                    "symbolic: delta-Bell, bond [2], <00| = 1/2sqrt2, <11| = (1/2sqrt2)w");

    QasmRationalFunction norm;
    QasmRationalFunction xx;
    QasmRationalFunction zz;
    QasmRationalFunction x0;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &norm, .bytes = EMBED_SIZEOF(norm), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &xx, .bytes = EMBED_SIZEOF(xx), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &zz, .bytes = EMBED_SIZEOF(zz), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &x0, .bytes = EMBED_SIZEOF(x0), .val = 0);
    const QasmRationalFunction *const identities[2] = {symbols.identity, symbols.identity};
    const QasmRationalFunction *const both_x[3] = {symbols.pauli_x, symbols.pauli_x, symbols.pauli_x};
    const QasmRationalFunction *const both_z[2] = {symbols.pauli_z, symbols.pauli_z};
    const QasmRationalFunction *const first_x[2] = {symbols.pauli_x, symbols.identity};
    const int norm_read = bell_built && (qasm_test_lens(&bell, identities, &norm, &error) == 0L);
    qasm_test_check(
        results,
        norm_read && qasm_test_function_is(&norm, "1", &error) &&
            qasm_rational_function_equal(&norm, (const QasmRationalFunction *)qasm_field_of_functions()->one),
        "symbolic: <psi|psi> = 1 exactly, w cancels");
    const int lens_read = bell_built && (qasm_test_lens(&bell, both_x, &xx, &error) == 0L) &&
                          (qasm_test_lens(&bell, both_z, &zz, &error) == 0L) &&
                          (qasm_test_lens(&bell, first_x, &x0, &error) == 0L);
    qasm_test_check(results, lens_read && qasm_test_function_is(&xx, "(1/2 + (1/2)w^2) / (w)", &error),
                    "symbolic: the boundary lens reads <X0 X1> = (1/2 + (1/2)w^2) / (w)");
    qasm_test_check(results,
                    lens_read && qasm_test_function_is(&zz, "1", &error) && qasm_test_function_is(&x0, "0", &error),
                    "symbolic: <Z0 Z1> = 1 and <X0> = 0");

    // delta-GHZ3
    QasmChain ghz = {EMBED_NULL, 0u, EMBED_NULL};
    const unsigned int ghz_bonds[2] = {2u, 2u};
    QasmRationalFunction xxx;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &xxx, .bytes = EMBED_SIZEOF(xxx), .val = 0);
    const int ghz_read = symbols_built && (qasm_chain_alloc(&ghz, qasm_field_of_functions(), 3u, &error) == 0L) &&
                         (qasm_chain_apply_one(&ghz, symbols.hadamard, 0u, &error) == 0L) &&
                         (qasm_chain_apply_two(&ghz, symbols.cnot, 0u, &error) == 0L) &&
                         (qasm_chain_apply_two(&ghz, symbols.cnot, 1u, &error) == 0L) &&
                         (qasm_chain_apply_two(&ghz, symbols.cphase, 1u, &error) == 0L) &&
                         (qasm_test_lens(&ghz, both_x, &xxx, &error) == 0L);
    qasm_test_check(results,
                    ghz_read && qasm_test_bonds_are(&ghz, ghz_bonds) &&
                        qasm_test_function_is(&xxx, "(1/2 + (1/2)w^2) / (w)", &error),
                    "symbolic: delta-GHZ3, bonds [2, 2], <X0 X1 X2> = (1/2 + (1/2)w^2) / (w)");

    // a single-qubit phase couples nothing: the product stays rank 1
    QasmChain product = {EMBED_NULL, 0u, EMBED_NULL};
    const unsigned int product_bonds[2] = {1u, 1u};
    int product_built = symbols_built && (qasm_chain_alloc(&product, qasm_field_of_functions(), 3u, &error) == 0L);
    for (unsigned int site = 0u; (product_built != 0) && (site < 3u); site += 1u)
    {
        product_built = (qasm_chain_apply_one(&product, symbols.hadamard, site, &error) == 0L);
    }
    product_built = product_built && (qasm_chain_apply_one(&product, symbols.local_phase, 0u, &error) == 0L);
    qasm_test_check(results, product_built && qasm_test_bonds_are(&product, product_bonds),
                    "symbolic: |+++> with a phase on wire 0 retains bonds [1, 1]");

    // host against host: w = e^{i pi/4} specializes the symbolic reading to the controlled-T one
    QasmChain numeric = {EMBED_NULL, 0u, EMBED_NULL};
    QasmNumber symbolic_xx = qasm_number_zero;
    QasmNumber numeric_xx = qasm_number_zero;
    QasmNumber symbolic_norm = qasm_number_zero;
    QasmNumber numeric_x[4];
    QasmNumber both_numeric_x[8];
    numeric_x[0] = qasm_number_zero;
    numeric_x[1] = qasm_number_one;
    numeric_x[2] = qasm_number_one;
    numeric_x[3] = qasm_number_zero;
    for (unsigned int entry = 0u; entry < 8u; entry += 1u)
    {
        both_numeric_x[entry] = numeric_x[entry % 4u];
    }
    const int crossed =
        lens_read && norm_read &&
        (qasm_rational_function_evaluate(&xx, &qasm_number_eighth_turn, &symbolic_xx, &error) == 0L) &&
        (qasm_rational_function_evaluate(&norm, &qasm_number_eighth_turn, &symbolic_norm, &error) == 0L) &&
        (qasm_chain_alloc(&numeric, qasm_field_of_numbers(), 2u, &error) == 0L) &&
        (qasm_chain_apply_one(&numeric, qasm_test_hadamard, 0u, &error) == 0L) &&
        (qasm_chain_apply_two(&numeric, qasm_test_cnot, 0u, &error) == 0L) &&
        (qasm_chain_apply_two(&numeric, qasm_test_controlled_t, 0u, &error) == 0L) &&
        (qasm_chain_expectation(&numeric, both_numeric_x, &numeric_xx, &error) == 0L);
    qasm_test_check(results,
                    crossed && qasm_number_equal(&symbolic_xx, &numeric_xx) &&
                        qasm_test_short_is(&symbolic_xx, "1/2sqrt2", &error),
                    "symbolic: <X0 X1> at w = e^{i pi/4} equals the controlled-T reading, 1/2sqrt2");
    qasm_test_check(results, crossed && qasm_number_equal(&symbolic_norm, &qasm_number_one),
                    "symbolic: the norm at w = e^{i pi/4} is exactly 1");

    // The evaluation forms one power past the highest. w^(bits - 1) at w = 2 is
    // 2^(bits - 1), which the width represents; the power past it, 2^bits, does not.
    QasmRationalFunction widest;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
    QasmNumber two = qasm_number_zero;
    QasmNumber evaluated = qasm_number_zero;
    OriorExactInteger top_bit;
    orior_exact_zero(&top_bit);
    top_bit.limb[ORIOR_EXACT_LIMBS - 1u] = 0x80000000u;
    top_bit.sign = 1;
    OriorExactInteger unit;
    orior_exact_zero(&unit);
    unit.limb[0] = 1u;
    unit.sign = 1;
    // the width's bits are a power of two far below 2^31. Bits - 1 fits in an int
    const int widest_power = (int)(ORIOR_EXACT_BITS - 1ULL);
    const int widest_read = (qasm_rational_set(&two.real.rational, 2LL, 1LL, &error) == 0L) &&
                            (qasm_rational_function_set(&widest, &qasm_number_one, widest_power, &error) == 0L) &&
                            (qasm_rational_function_evaluate(&widest, &two, &evaluated, &error) == 0L);
    qasm_test_check(results,
                    widest_read && orior_exact_equal(&evaluated.real.rational.numerator, &top_bit) &&
                        orior_exact_equal(&evaluated.real.rational.denominator, &unit) &&
                        qasm_rational_is_zero(&evaluated.real.sqrt2) &&
                        qasm_rational_is_zero(&evaluated.imaginary.rational) &&
                        qasm_rational_is_zero(&evaluated.imaginary.sqrt2),
                    "symbolic: w^(bits - 1) at w = 2 evaluates to 2^(bits - 1), the widest power the width represents");
    qasm_rational_function_release(&widest);

    EngineError engine_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &engine_error, .bytes = EMBED_SIZEOF(engine_error), .val = 0);
    QasmRationalFunction zero_function;
    QasmRationalFunction inverse;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &zero_function, .bytes = EMBED_SIZEOF(zero_function), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &inverse, .bytes = EMBED_SIZEOF(inverse), .val = 0);
    const int zero_set = (qasm_rational_function_set(&zero_function, &qasm_number_zero, 0, &error) == 0L);
    qasm_test_check(
        results,
        zero_set &&
            qasm_test_error_here(qasm_rational_function_invert(&zero_function, &inverse, &engine_error), &engine_error),
        "symbolic: inverting zero errors, a request error from qasm");
    qasm_test_check(results, qasm_test_clean(&error), "symbolic: no error was raised on the paths that succeeded");
    qasm_rational_function_release(&value);
    qasm_rational_function_release(&norm);
    qasm_rational_function_release(&xx);
    qasm_rational_function_release(&zz);
    qasm_rational_function_release(&x0);
    qasm_rational_function_release(&xxx);
    qasm_rational_function_release(&zero_function);
    qasm_rational_function_release(&inverse);
    qasm_test_symbols_release(&symbols);
    qasm_chain_release(&bell);
    qasm_chain_release(&ghz);
    qasm_chain_release(&product);
    qasm_chain_release(&numeric);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  symbolic qubits: ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

static void qasm_test_boundary_lens(QasmResults *results)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const unsigned long long start = engine_clock_microseconds();
    // lens_counts: every round from 16 to 30 read 126, 130, 0, 30, 14, 64, 64, True, True
    int every = 1;
    for (unsigned int rounds = 16u; rounds <= 30u; rounds += 1u)
    {
        const QasmLensRequest request = {13u, 13u, 8u, 6u, 2024ULL, 0ULL, rounds};
        QasmLensMeasurement measurement;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &measurement, .bytes = EMBED_SIZEOF(measurement), .val = 0);
        const int read = (qasm_lens_read(&request, &measurement, &error) == 0L);
        const int ok = read && (measurement.raw_rank == 126u) && (measurement.complement == 130u) &&
                       (measurement.lift_extra_rank == 0u) && (measurement.forward_vanish == 30u) &&
                       (measurement.backward_vanish == 14u) && (measurement.forward_fiber == 64ULL) &&
                       (measurement.backward_fiber == 64ULL) && (measurement.reversible != 0) &&
                       (measurement.root_stable != 0);
        if (ok == 0)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  round ");
            mmgr_line_decimal(output_line, rounds, 1u);
            mmgr_line_put(output_line, ": rank ");
            mmgr_line_decimal(output_line, measurement.raw_rank, 1u);
            mmgr_line_put(output_line, ", complement ");
            mmgr_line_decimal(output_line, measurement.complement, 1u);
            mmgr_line_put(output_line, ", lift ");
            mmgr_line_decimal(output_line, measurement.lift_extra_rank, 1u);
            mmgr_line_put(output_line, ", vanish ");
            mmgr_line_decimal(output_line, measurement.forward_vanish, 1u);
            mmgr_line_put(output_line, " and ");
            mmgr_line_decimal(output_line, measurement.backward_vanish, 1u);
            mmgr_line_put(output_line, ", fibers ");
            mmgr_line_decimal(output_line, measurement.forward_fiber, 1u);
            mmgr_line_put(output_line, " and ");
            mmgr_line_decimal(output_line, measurement.backward_fiber, 1u);
            mmgr_line_put(output_line, ", clock ");
            mmgr_line_decimal_signed(output_line, measurement.reversible);
            mmgr_line_put(output_line, ", root ");
            mmgr_line_decimal_signed(output_line, measurement.root_stable);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        every = every && ok;
    }
    qasm_test_check(results, every,
                    "lens: rounds 16 to 30 each read rank 126, complement 130, lift 0, vanish 30 and 14 of 400, "
                    "fibers 64 and 64, the clock closed and the root stable, as the Python did");
    unsigned char clean[ENGINE_SIGNUM_BYTES];
    unsigned char flipped[ENGINE_SIGNUM_BYTES];
    const QasmLensRequest seal_request = {13u, 13u, 8u, 6u, 2024ULL, 0ULL, 30u};
    qasm_test_check(
        results,
        (qasm_lens_seal_check(&seal_request, clean, flipped, &error) == 0L) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = clean, .other = flipped, .bytes = EMBED_SIZEOF(clean)) != 0),
        "lens: one flipped generator bit changes the seal");
    EngineError engine_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &engine_error, .bytes = EMBED_SIZEOF(engine_error), .val = 0);
    QasmLensMeasurement measurement;
    const QasmLensRequest too_wide = {13u, 13u, 8u, QASM_LENS_BITS_MAX + 1u, 2024ULL, 0ULL, 30u};
    qasm_test_check(results,
                    qasm_test_error_here(qasm_lens_read(&too_wide, &measurement, &engine_error), &engine_error),
                    "lens: an aperture past the widest errors, a request error from qasm");
    qasm_test_check(results, qasm_test_clean(&error), "lens: no error was raised on the paths that succeeded");
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  boundary lens: ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

int program_main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    QasmResults results = {0u, 0u};
    qasm_test_gates();
    qasm_test_exact_qubits(&results);
    qasm_test_mps_qubits(&results);
    qasm_test_symbolic_qubits(&results);
    qasm_test_boundary_lens(&results);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  qasm exact test: ");
        mmgr_line_decimal(output_line, results.checks, 1u);
        mmgr_line_put(output_line, " checks, ");
        mmgr_line_decimal(output_line, results.failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (results.failed == 0u) ? 0 : 1;
}

// Numbers, functions, gates, GHZ, scramblers, bonds, amplitudes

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
}

static char qasm_test_text[QASM_NUMBER_TEXT_CAPACITY];

// f_str's text of a number, without the float the Python printed beside it
static int qasm_test_number_is(const QasmNumber *value, const char *expected, EngineError *error)
{
    return (qasm_number_text(value, qasm_test_text, EMBED_SIZEOF(qasm_test_text), error) == 0L) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qasm_test_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = expected, .ci = EMBED_FALSE));
}

static int qasm_test_short_is(const QasmNumber *value, const char *expected, EngineError *error)
{
    return (qasm_number_short_text(value, qasm_test_text, EMBED_SIZEOF(qasm_test_text), error) == 0L) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qasm_test_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = expected, .ci = EMBED_FALSE));
}

static int qasm_test_function_is(const QasmRationalFunction *value, const char *expected, EngineError *error)
{
    return (qasm_rational_function_text(value, qasm_test_text, EMBED_SIZEOF(qasm_test_text), error) == 0L) &&
           (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = qasm_test_text, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                       .other = expected, .ci = EMBED_FALSE));
}

static int qasm_test_clean(const EngineError *error)
{
    return error->type == ENGINE_ERROR_NONE;
}

static int qasm_test_error_here(long status, const EngineError *error)
{
    return (status == QASM_ERROR) && (error->type == ENGINE_ERROR_REQUEST) && (error->module == ENGINE_MODULE_QASM);
}

static void qasm_test_gates(void)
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
        qasm_test_controlled_t_back[entry] = qasm_number_zero;
    }
    // 00 -> 00, 01 -> 01, 11 -> 10, 10 -> 11: the control is the left qubit
    qasm_test_cnot[0] = qasm_number_one;
    qasm_test_cnot[5] = qasm_number_one;
    qasm_test_cnot[11] = qasm_number_one;
    qasm_test_cnot[14] = qasm_number_one;
    for (unsigned int diagonal = 0u; diagonal < 3u; diagonal += 1u)
    {
        qasm_test_controlled_t[5u * diagonal] = qasm_number_one;
        qasm_test_controlled_t_back[5u * diagonal] = qasm_number_one;
    }
    qasm_test_controlled_t[15] = qasm_number_eighth_turn;
    qasm_test_controlled_t_back[15] = qasm_number_eighth_turn_back;
}

static long qasm_test_one(const QasmTestTarget *target, const QasmNumber *gate, unsigned int site, EngineError *error)
{
    if (target->chain != EMBED_NULL)
    {
        return qasm_chain_apply_one(target->chain, gate, site, error);
    }
    const QasmExactGate apply = {QASM_EXACT_GATE_ONE_QUBIT, site, 0u, gate};
    return qasm_dense_apply(target->dense, &apply, error);
}

static long qasm_test_two(const QasmTestTarget *target, const QasmNumber *gate, unsigned int site, EngineError *error)
{
    if (target->chain != EMBED_NULL)
    {
        return qasm_chain_apply_two(target->chain, gate, site, error);
    }
    const QasmExactGate apply = {QASM_EXACT_GATE_TWO_QUBIT, site, 0u, gate};
    return qasm_dense_apply(target->dense, &apply, error);
}

// build_ghz: H on 0, then a cascade of adjacent CNOTs
static long qasm_test_ghz(const QasmTestTarget *target, unsigned int sites, EngineError *error)
{
    long status = qasm_test_one(target, qasm_test_hadamard, 0u, error);
    for (unsigned int site = 0u; (status == 0L) && ((site + 1u) < sites); site += 1u)
    {
        status = qasm_test_two(target, qasm_test_cnot, site, error);
    }
    return status;
}

// nc_build: the GHZ chain, then a controlled-T on sites 2 and 3
static long qasm_test_ghz_t(const QasmTestTarget *target, unsigned int sites, EngineError *error)
{
    const long status = qasm_test_ghz(target, sites, error);
    return (status == 0L) ? qasm_test_two(target, qasm_test_controlled_t, 2u, error) : status;
}

// build_scrambler: |+..+>, then bricks of controlled-T, H on every wire between bricks
static long qasm_test_scrambler(const QasmTestTarget *target, unsigned int sites, unsigned int depth,
                                EngineError *error)
{
    long status = 0L;
    for (unsigned int site = 0u; (status == 0L) && (site < sites); site += 1u)
    {
        status = qasm_test_one(target, qasm_test_hadamard, site, error);
    }
    for (unsigned int layer = 0u; (status == 0L) && (layer < depth); layer += 1u)
    {
        for (unsigned int site = layer % 2u; (status == 0L) && ((site + 1u) < sites); site += 2u)
        {
            status = qasm_test_two(target, qasm_test_controlled_t, site, error);
        }
        for (unsigned int site = 0u; (status == 0L) && (site < sites); site += 1u)
        {
            status = qasm_test_one(target, qasm_test_hadamard, site, error);
        }
    }
    return status;
}

static long qasm_test_scrambler_six(const QasmTestTarget *target, unsigned int sites, EngineError *error)
{
    return qasm_test_scrambler(target, sites, 6u, error);
}

static int qasm_test_bonds_are(const QasmChain *chain, const unsigned int *bonds)
{
    int equal = 1;
    for (unsigned int site = 0u; (equal != 0) && ((site + 1u) < chain->sites); site += 1u)
    {
        equal = (qasm_chain_bond(chain, site) == bonds[site]);
    }
    return equal;
}

static void qasm_test_bits(unsigned long long index, unsigned int sites, unsigned char *bits)
{
    for (unsigned int site = 0u; site < sites; site += 1u)
    {
        // one bit of the index, 0 or 1
        bits[site] = (unsigned char)((index >> site) & 1ULL);
    }
}

static int qasm_test_amplitude_is(const QasmChain *chain, unsigned int value, const char *expected, EngineError *error)
{
    unsigned char bits[128];
    QasmNumber amplitude = qasm_number_zero;
    for (unsigned int site = 0u; site < chain->sites; site += 1u)
    {
        // the value is 0 or 1, which an unsigned char represents exactly
        bits[site] = (unsigned char)value;
    }
    return (qasm_chain_amplitude(chain, bits, &amplitude, error) == 0L) &&
           qasm_test_number_is(&amplitude, expected, error);
}

static int qasm_test_norm_is_one(const QasmChain *chain, EngineError *error)
{
    QasmNumber norm = qasm_number_zero;
    return (qasm_chain_norm(chain, &norm, error) == 0L) && qasm_number_equal(&norm, &qasm_number_one);
}

static void qasm_test_exact_qubits(QasmResults *results)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    QasmNumber norm = qasm_number_zero;
    const unsigned long long start = engine_clock_microseconds();

    // Bell: H0, CNOT 0 -> 1
    QasmDense bell = {0u, EMBED_NULL};
    const QasmExactGate hadamard_zero = {QASM_EXACT_GATE_H, 0u, 0u, EMBED_NULL};
    const QasmExactGate cnot_zero_one = {QASM_EXACT_GATE_CNOT, 0u, 1u, EMBED_NULL};
    const int bell_built = (qasm_dense_alloc(&bell, 2u, &error) == 0L) &&
                           (qasm_dense_apply(&bell, &hadamard_zero, &error) == 0L) &&
                           (qasm_dense_apply(&bell, &cnot_zero_one, &error) == 0L);
    qasm_test_check(results, bell_built, "exact: the Bell pair builds");
    qasm_test_check(results,
                    bell_built && qasm_test_number_is(&bell.amplitudes[0], "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_number_is(&bell.amplitudes[3], "1/2*sqrt2 + 0 i", &error) &&
                        qasm_number_is_zero(&bell.amplitudes[1]) && qasm_number_is_zero(&bell.amplitudes[2]),
                    "exact: Bell |00> = |11> = 1/2*sqrt2 + 0 i, |01> = |10> = 0");
    qasm_test_check(results,
                    bell_built && (qasm_dense_norm(&bell, &norm, &error) == 0L) &&
                        qasm_number_equal(&norm, &qasm_number_one),
                    "exact: Bell <psi|psi> is exactly 1");

    // GHZ3: H0, CNOT 0 -> 1, CNOT 0 -> 2
    QasmDense ghz = {0u, EMBED_NULL};
    const QasmExactGate cnot_zero_two = {QASM_EXACT_GATE_CNOT, 0u, 2u, EMBED_NULL};
    const int ghz_built = (qasm_dense_alloc(&ghz, 3u, &error) == 0L) &&
                          (qasm_dense_apply(&ghz, &hadamard_zero, &error) == 0L) &&
                          (qasm_dense_apply(&ghz, &cnot_zero_one, &error) == 0L) &&
                          (qasm_dense_apply(&ghz, &cnot_zero_two, &error) == 0L);
    int ghz_rest_zero = ghz_built;
    for (unsigned int index = 1u; (ghz_rest_zero != 0) && (index < 7u); index += 1u)
    {
        ghz_rest_zero = qasm_number_is_zero(&ghz.amplitudes[index]);
    }
    qasm_test_check(results,
                    ghz_rest_zero && qasm_test_number_is(&ghz.amplitudes[0], "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_number_is(&ghz.amplitudes[7], "1/2*sqrt2 + 0 i", &error) &&
                        (qasm_dense_norm(&ghz, &norm, &error) == 0L) && qasm_number_equal(&norm, &qasm_number_one),
                    "exact: GHZ3 |000> = |111> = 1/2*sqrt2 + 0 i, the rest 0, <psi|psi> exactly 1");

    // Bell, then the controlled-T: an exact e^{i pi/4} phase on |11>
    QasmDense phased = {0u, EMBED_NULL};
    const QasmExactGate controlled_t = {QASM_EXACT_GATE_CONTROLLED_PHASE, 0u, 1u, &qasm_number_eighth_turn};
    const int phased_built = (qasm_dense_alloc(&phased, 2u, &error) == 0L) &&
                             (qasm_dense_apply(&phased, &hadamard_zero, &error) == 0L) &&
                             (qasm_dense_apply(&phased, &cnot_zero_one, &error) == 0L) &&
                             (qasm_dense_apply(&phased, &controlled_t, &error) == 0L);
    qasm_test_check(results,
                    phased_built && qasm_test_number_is(&phased.amplitudes[0], "1/2*sqrt2 + 0 i", &error) &&
                        qasm_test_number_is(&phased.amplitudes[3], "1/2 + 1/2 i", &error) &&
                        (qasm_dense_norm(&phased, &norm, &error) == 0L) && qasm_number_equal(&norm, &qasm_number_one),
                    "exact: Bell + controlled-T, |11> = 1/2 + 1/2 i, <psi|psi> exactly 1");

    // reversibility: a unitary run, then its exact inverse, back to |000>
    QasmDense round_trip = {0u, EMBED_NULL};
    QasmDense ground = {0u, EMBED_NULL};
    const QasmExactGate cnot_one_two = {QASM_EXACT_GATE_CNOT, 1u, 2u, EMBED_NULL};
    const QasmExactGate hadamard_two = {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL};
    const QasmExactGate controlled_t_back = {QASM_EXACT_GATE_CONTROLLED_PHASE, 0u, 1u, &qasm_number_eighth_turn_back};
    const QasmExactGate forward[5] = {hadamard_zero, cnot_zero_one, controlled_t, cnot_one_two, hadamard_two};
    const QasmExactGate inverse[5] = {hadamard_two, cnot_one_two, controlled_t_back, cnot_zero_one, hadamard_zero};
    int turned = (qasm_dense_alloc(&round_trip, 3u, &error) == 0L) && (qasm_dense_alloc(&ground, 3u, &error) == 0L);
    for (unsigned int gate = 0u; (turned != 0) && (gate < 5u); gate += 1u)
    {
        turned = (qasm_dense_apply(&round_trip, &forward[gate], &error) == 0L);
    }
    const int moved = turned && !qasm_dense_equal(&round_trip, &ground);
    for (unsigned int gate = 0u; (turned != 0) && (gate < 5u); gate += 1u)
    {
        turned = (qasm_dense_apply(&round_trip, &inverse[gate], &error) == 0L);
    }
    qasm_test_check(results, moved && turned && qasm_dense_equal(&round_trip, &ground),
                    "exact: five gates, then their exact inverse, return |000> to the bit");

    // the seal: the same state seals the same, and one rational moved by 1/10^9 changes it
    unsigned char clean[ENGINE_SIGNUM_BYTES];
    unsigned char again[ENGINE_SIGNUM_BYTES];
    unsigned char tampered[ENGINE_SIGNUM_BYTES];
    QasmRational nudge;
    const int sealed =
        bell_built && (qasm_dense_seal(&bell, clean, &error) == 0L) && (qasm_dense_seal(&bell, again, &error) == 0L) &&
        (qasm_rational_set(&nudge, 1LL, 1000000000LL, &error) == 0L) &&
        (qasm_rational_add(&bell.amplitudes[0].real.rational, &nudge, &bell.amplitudes[0].real.rational, &error) ==
         0L) &&
        (qasm_dense_seal(&bell, tampered, &error) == 0L);
    qasm_test_check(
        results,
        sealed &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = clean, .other = again, .bytes = EMBED_SIZEOF(clean)) == 0) &&
            (EMBED_CALL(memor.cmp, MemoriaCfg, .src = clean, .other = tampered, .bytes = EMBED_SIZEOF(clean)) != 0),
        "exact: the seal repeats, and one rational moved by 1/10^9 changes it");

    // errors: a qubit past the state, and a division by zero
    EngineError engine_error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &engine_error, .bytes = EMBED_SIZEOF(engine_error), .val = 0);
    const QasmExactGate over_limit = {QASM_EXACT_GATE_H, 2u, 0u, EMBED_NULL};
    qasm_test_check(results, qasm_test_error_here(qasm_dense_apply(&phased, &over_limit, &engine_error), &engine_error),
                    "exact: a gate on a qubit past the state errors, a request error from qasm");
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &engine_error, .bytes = EMBED_SIZEOF(engine_error), .val = 0);
    QasmRational quotient;
    const QasmRational zero_rational = QASM_RATIONAL_ZERO_INITIALIZER;
    qasm_test_check(
        results,
        qasm_test_error_here(qasm_rational_divide(&nudge, &zero_rational, &quotient, &engine_error), &engine_error),
        "exact: a division by zero errors, a request error from qasm");
    qasm_test_check(results, qasm_test_clean(&error), "exact: no error was raised on the paths that succeeded");
    qasm_dense_release(&bell);
    qasm_dense_release(&ghz);
    qasm_dense_release(&phased);
    qasm_dense_release(&round_trip);
    qasm_dense_release(&ground);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  exact qubits: ");
        mmgr_line_decimal(output_line, engine_clock_microseconds() - start, 1u);
        mmgr_line_put(output_line, " us");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
}

// compact against dense on six qubits, all 64 amplitudes
static int qasm_test_cross(QasmTestBuild build, EngineError *error)
{
    QasmChain chain = {EMBED_NULL, 0u, EMBED_NULL};
    QasmDense dense = {0u, EMBED_NULL};
    const QasmTestTarget on_chain = {&chain, EMBED_NULL};
    const QasmTestTarget on_dense = {EMBED_NULL, &dense};
    int agree = (qasm_chain_alloc(&chain, qasm_field_of_numbers(), 6u, error) == 0L) &&
                (qasm_dense_alloc(&dense, 6u, error) == 0L) && (build(&on_chain, 6u, error) == 0L) &&
                (build(&on_dense, 6u, error) == 0L);
    for (unsigned long long index = 0ULL; (agree != 0) && (index < 64ULL); index += 1ULL)
    {
        unsigned char bits[6];
        QasmNumber amplitude = qasm_number_zero;
        qasm_test_bits(index, 6u, bits);
        agree = (qasm_chain_amplitude(&chain, bits, &amplitude, error) == 0L) &&
                qasm_number_equal(&amplitude, &dense.amplitudes[index]);
    }
    qasm_chain_release(&chain);
    qasm_dense_release(&dense);
    return agree;
}
