// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_test.cu: the circuits of OpenQASM read, run and measured, on the device and on the host
#include "../../../includes/base/exact_types/integers/exact_integer.h"
#include "../../../includes/platform/platform.h"
#include "../src/qasm.h"

#include "cellularum_laboro/cellularum_laboro.h"
#include "memoria_operor/memoria_operor.h"

// usage: qasm_test <fixture directory>. The test checks the errors by line and column, and the known answers on the
// device and on the host. It checks the formula of the bound, and the probabilities within the proved slack of their
// true values. Then it compares the device with the host word for word

#define TEXT_CAPACITY (1u << 20u)

static void check(int passed, const char *what);

static const char HEADER[] = "OPENQASM 2.0;\ninclude \"qelib1.inc\";\n";

typedef struct
{
    char *text;
    embed_word length;
} Text;

static void text_add(Text *text, const char *piece);

static int read_text(const char *name, const char *text, QasmCircuit *circuit, char *reason, embed_word capacity);

static int run(const QasmCircuit *circuit, int on_host, QasmOutcome *outcome, unsigned int *state);

static int within(const unsigned int units[QASM_WIDE_LIMBS], unsigned int num, unsigned int shift,
                  const unsigned int slack_units[QASM_WIDE_LIMBS]);

static int units_are_power(const unsigned int units[QASM_WIDE_LIMBS], unsigned int shift);

// ---------------------------------------------------------------------------------------------------------------

typedef struct
{
    const char *body;
    unsigned int qubits;
    const char *expected;
} KnownAnswer;

static void known_answers(void);

// ---------------------------------------------------------------------------------------------------------------

typedef struct
{
    const char *body;
    const char *prefix;
    const char *fragment;
} Error;

static void errors(void);

static void ties(void);

static void bound_formula(void);

static unsigned int s_passed = 0u;

static unsigned int s_failed = 0u;

// exact gates alone: E = 0 and the peak's probability is 1 exactly
static void exact_only(void)
{
    char reason[QASM_REASON_CAPACITY];
    QasmCircuit circuit;
    const char *const text = "OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[4];\ncreg c[4];\nx q[0];\ncx q[0],q[1];\n"
                             "swap q[1],q[2];\ns q[2];\ny q[3];\nccx q[2],q[3],q[0];\ncz q[2],q[3];\nmeasure q -> c;\n";
    QasmOutcome outcome;
    const int ran =
        read_text("exact.qasm", text, &circuit, reason, EMBED_SIZEOF(reason)) && run(&circuit, 0, &outcome, EMBED_NULL);
    char bitstring[QASM_CLBITS_MAX + 1u];
    qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, bitstring, EMBED_SIZEOF(bitstring));
    const unsigned int zero[QASM_WIDE_LIMBS] = {0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u};
    {
        char formed[1024];
        VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
        mmgr_line_put(&formed_line, "exact gates only: E = 0, p(");
        mmgr_line_put(&formed_line, bitstring);
        mmgr_line_put(&formed_line, ") = 1 exactly, proved");
        (void)mmgr_line_finish(&formed_line);
        check(ran && (circuit.rounded_gates == 0u) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = circuit.bound, .other = zero,
                              .bytes = EMBED_SIZEOF(zero)) == 0) &&
                  units_are_power(outcome.peak_units, 2u * QASM_FRACTION_BITS) && (outcome.proved != 0u) &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bitstring, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "1100", .ci = EMBED_FALSE)),
              formed);
    }
    if (ran)
    {
        qasm_release(&circuit);
    }
}

// rxx(2 pi / 3) on |00>: cos(pi/3)|00> - i sin(pi/3)|11>. P(11) = 3/4 and p(00) = 1/4
static void rxx_split(void)
{
    char reason[QASM_REASON_CAPACITY];
    QasmCircuit circuit;
    const char *const text = "OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[2];\nrxx(2*pi/3) q[0],q[1];\n"
                             "measure q -> c;\n";
    QasmOutcome outcome;
    const int ran =
        read_text("rxx.qasm", text, &circuit, reason, EMBED_SIZEOF(reason)) && run(&circuit, 0, &outcome, EMBED_NULL);
    char peak[QASM_CLBITS_MAX + 1u];
    char second[QASM_CLBITS_MAX + 1u];
    qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, peak, EMBED_SIZEOF(peak));
    qasm_bitstring(&circuit, ran ? outcome.runner_up : 0ULL, second, EMBED_SIZEOF(second));
    {
        char formed[1024];
        VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
        mmgr_line_put(&formed_line, "rxx(2 pi/3): p(");
        mmgr_line_put(&formed_line, peak);
        mmgr_line_put(&formed_line, ") = 3/4 and p(");
        mmgr_line_put(&formed_line, second);
        mmgr_line_put(&formed_line, ") = 1/4 within the slack, proved");
        (void)mmgr_line_finish(&formed_line);
        check(ran &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = peak, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "11", .ci = EMBED_FALSE)) &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = "00", .ci = EMBED_FALSE)) &&
                  (outcome.proved != 0u) &&
                  within(outcome.peak_units, 3u, (2u * QASM_FRACTION_BITS) - 2u, outcome.slack_units) &&
                  within(outcome.runner_up_units, 1u, (2u * QASM_FRACTION_BITS) - 2u, outcome.slack_units),
              formed);
    }
    if (ran)
    {
        qasm_release(&circuit);
    }
}

// the inverse quantum Fourier transform of the Fourier state of k returns k
static void inverse_fourier(void)
{
    const unsigned int n = 12u;
    const unsigned int k = 2741u;
    const unsigned int size = 1u << n;
    char *const text =
        (char *)platform_cell_taken(TEXT_CAPACITY, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    Text built = {text, 0u};
    {
        VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
        mmgr_line_put(&formed_line, HEADER);
        mmgr_line_put(&formed_line, "qreg q[");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, "];\ncreg c[");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, "];\n");
        built.length += mmgr_line_finish(&formed_line);
    }
    // (|0> + e^{2 pi i k 2^j / N}|1>) / sqrt 2 on qubit j is the Fourier state of k, bit j of x on qubit j
    for (unsigned int j = 0u; j < n; j += 1u)
    {
        {
            VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
            mmgr_line_put(&formed_line, "h q[");
            mmgr_line_decimal(&formed_line, j, 1u);
            mmgr_line_put(&formed_line, "];\nu1(2*pi*");
            mmgr_line_decimal(&formed_line, (k << j) % size, 1u);
            mmgr_line_put(&formed_line, "/");
            mmgr_line_decimal(&formed_line, size, 1u);
            mmgr_line_put(&formed_line, ") q[");
            mmgr_line_decimal(&formed_line, j, 1u);
            mmgr_line_put(&formed_line, "];\n");
            built.length += mmgr_line_finish(&formed_line);
        }
    }
    // the inverse of Qiskit's QFT: the swaps, then for each j its controlled phases and its h
    for (unsigned int i = 0u; i < (n / 2u); i += 1u)
    {
        {
            VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
            mmgr_line_put(&formed_line, "swap q[");
            mmgr_line_decimal(&formed_line, i, 1u);
            mmgr_line_put(&formed_line, "],q[");
            mmgr_line_decimal(&formed_line, n - 1u - i, 1u);
            mmgr_line_put(&formed_line, "];\n");
            built.length += mmgr_line_finish(&formed_line);
        }
    }
    for (unsigned int j = 0u; j < n; j += 1u)
    {
        for (unsigned int m = 0u; m < j; m += 1u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, "cp(-pi/");
                mmgr_line_decimal(&formed_line, 1u << (j - m), 1u);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, j, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, m, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        {
            VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
            mmgr_line_put(&formed_line, "h q[");
            mmgr_line_decimal(&formed_line, j, 1u);
            mmgr_line_put(&formed_line, "];\n");
            built.length += mmgr_line_finish(&formed_line);
        }
    }
    text_add(&built, "measure q -> c;\n");
    char reason[QASM_REASON_CAPACITY];
    QasmCircuit circuit;
    QasmOutcome outcome;
    const int read = read_text("fourier.qasm", text, &circuit, reason, EMBED_SIZEOF(reason));
    const int ran = read && run(&circuit, 0, &outcome, EMBED_NULL);
    char bitstring[QASM_CLBITS_MAX + 1u];
    char wanted[QASM_CLBITS_MAX + 1u];
    qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, bitstring, EMBED_SIZEOF(bitstring));
    qasm_bitstring(&circuit, k, wanted, EMBED_SIZEOF(wanted));
    {
        char formed[1024];
        VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
        mmgr_line_put(&formed_line, "inverse QFT over ");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, " qubits returns k = ");
        mmgr_line_decimal(&formed_line, k, 1u);
        mmgr_line_put(&formed_line, " as ");
        mmgr_line_put(&formed_line, bitstring);
        mmgr_line_put(&formed_line, " (");
        mmgr_line_decimal(&formed_line, read ? circuit.gate_count : 0u, 1u);
        mmgr_line_put(&formed_line, " gates, ");
        mmgr_line_decimal(&formed_line, read ? circuit.rounded_gates : 0u, 1u);
        mmgr_line_put(&formed_line, " rounded), p = 1 within the slack, proved");
        (void)mmgr_line_finish(&formed_line);
        check(ran &&
                  (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bitstring, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                              .other = wanted, .ci = EMBED_FALSE)) &&
                  (outcome.proved != 0u) &&
                  within(outcome.peak_units, 1u, 2u * QASM_FRACTION_BITS, outcome.slack_units),
              formed);
    }
    if (!read)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, reason);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (read)
    {
        qasm_release(&circuit);
    }
    platform_cell_released(text, platform_place_g_program_owner);
}

// the clbits of a measure, a measure of a part of the register, and no measure at all
static void measurement(void)
{
    static const struct
    {
        const char *text;
        const char *expected;
        const char *what;
    } CASES[] = {
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[3];\ncreg c[3];\nx q[0];\nmeasure q[0] -> c[2];\n"
         "measure q[1] -> c[0];\nmeasure q[2] -> c[1];\n",
         "100", "q[0] measured into c[2]"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[1];\nh q[0];\nx q[1];\nmeasure q[1] -> c[0];\n",
         "1", "q[1] alone measured, q[0] summed over"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\nx q[1];\n", "10",
         "no measure: every qubit into its own clbit"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg a[2];\nqreg b[2];\ncreg c[4];\nx a;\ncx a, b;\n"
         "measure a[0] -> c[0];\nmeasure a[1] -> c[1];\nmeasure b[0] -> c[2];\nmeasure b[1] -> c[3];\n",
         "1111", "two registers broadcast together"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg a[2];\nqreg b[1];\ncreg c[2];\ncreg d[1];\nx b[0];\n"
         "measure a -> c;\nmeasure b -> d;\n",
         "100", "registers flattened in declaration order"},
    };
    char reason[QASM_REASON_CAPACITY];
    for (embed_word at = 0u; at < (EMBED_SIZEOF(CASES) / EMBED_SIZEOF(CASES[0])); at += 1u)
    {
        QasmCircuit circuit;
        QasmOutcome outcome;
        const int read = read_text("measure.qasm", CASES[at].text, &circuit, reason, EMBED_SIZEOF(reason));
        const int ran = read && run(&circuit, 0, &outcome, EMBED_NULL);
        char bitstring[QASM_CLBITS_MAX + 1u];
        qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, bitstring, EMBED_SIZEOF(bitstring));
        {
            char formed[1024];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, CASES[at].what);
            mmgr_line_put(&formed_line, ": ");
            mmgr_line_put(&formed_line, bitstring);
            mmgr_line_put(&formed_line, " (wanted ");
            mmgr_line_put(&formed_line, CASES[at].expected);
            mmgr_line_put(&formed_line, "), p = 1 within the slack, proved");
            (void)mmgr_line_finish(&formed_line);
            check(ran &&
                      (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bitstring, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = CASES[at].expected, .ci = EMBED_FALSE)) &&
                      (outcome.proved != 0u) &&
                      within(outcome.peak_units, 1u, 2u * QASM_FRACTION_BITS, outcome.slack_units),
                  formed);
        }
        if (!read)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, reason);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (read)
        {
            qasm_release(&circuit);
        }
    }
}

// the fixtures, read by path
static void fixtures(const char *directory)
{
    static const struct
    {
        const char *file;
        const char *expected;
        unsigned int proved;
    } FIXTURES[] = {
        {"bernstein_vazirani.qasm", "101101001101", 1u},
        {"bell.qasm", EMBED_NULL, 0u},
    };
    for (embed_word at = 0u; at < (EMBED_SIZEOF(FIXTURES) / EMBED_SIZEOF(FIXTURES[0])); at += 1u)
    {
        char path[4096];
        {
            VerbaLinea buffer_line = mmgr_line_over(path, EMBED_SIZEOF(path));
            mmgr_line_put(&buffer_line, directory);
            mmgr_line_put(&buffer_line, "/");
            mmgr_line_put(&buffer_line, FIXTURES[at].file);
            (void)mmgr_line_finish(&buffer_line);
        }
        char reason[QASM_REASON_CAPACITY];
        reason[0] = '\0';
        EngineError error;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
        QasmCircuit circuit;
        const QasmReadRequest request = {path, EMBED_NULL, 0u, reason, EMBED_SIZEOF(reason), &error};
        const int read = qasm_read(&request, &circuit) != QASM_ERROR;
        QasmOutcome outcome;
        const int ran = read && run(&circuit, 0, &outcome, EMBED_NULL);
        char bitstring[QASM_CLBITS_MAX + 1u];
        qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, bitstring, EMBED_SIZEOF(bitstring));
        {
            char formed[1024];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "fixture ");
            mmgr_line_put(&formed_line, FIXTURES[at].file);
            mmgr_line_put(&formed_line, ": ");
            mmgr_line_put(&formed_line, bitstring);
            mmgr_line_put(&formed_line, ", ");
            mmgr_line_put(&formed_line, (ran && outcome.proved) ? "proved" : "not proved");
            (void)mmgr_line_finish(&formed_line);
            check(ran && (outcome.proved == FIXTURES[at].proved) &&
                      ((FIXTURES[at].expected == EMBED_NULL) ||
                       (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bitstring, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                   .other = FIXTURES[at].expected, .ci = EMBED_FALSE))),
                  formed);
        }
        if (!read)
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ");
            mmgr_line_put(output_line, reason);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
        if (read)
        {
            qasm_release(&circuit);
        }
    }
}

// a random circuit on the device and on the host: the same state word for word
static unsigned long long g_seed = 0x9E3779B97F4A7C15ULL;

static unsigned int next_random(unsigned int below)
{
    g_seed = (g_seed * 6364136223846793005ULL) + 1442695040888963407ULL;
    return (unsigned int)((g_seed >> 33u) % below);
}

static void random_angle(char *angle, embed_word capacity)
{
    const unsigned int form = next_random(3u);
    if (form == 0u)
    {
        VerbaLinea buffer_line = mmgr_line_over(angle, capacity);
        mmgr_line_decimal_signed(&buffer_line, (int)next_random(17u) - 8);
        mmgr_line_put(&buffer_line, "*pi/");
        mmgr_line_decimal(&buffer_line, 1u + next_random(12u), 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
    else if (form == 1u)
    {
        VerbaLinea buffer_line = mmgr_line_over(angle, capacity);
        mmgr_line_put(&buffer_line, "0.");
        mmgr_line_decimal(&buffer_line, next_random(1000000u), 6u);
        (void)mmgr_line_finish(&buffer_line);
    }
    else
    {
        VerbaLinea buffer_line = mmgr_line_over(angle, capacity);
        mmgr_line_put(&buffer_line, "-");
        mmgr_line_decimal(&buffer_line, next_random(4u), 1u);
        mmgr_line_put(&buffer_line, ".");
        mmgr_line_decimal(&buffer_line, next_random(1000u), 3u);
        mmgr_line_put(&buffer_line, " + pi/");
        mmgr_line_decimal(&buffer_line, 1u + next_random(7u), 1u);
        (void)mmgr_line_finish(&buffer_line);
    }
}

static void device_against_host(void)
{
    static const char *const ONE[] = {"h", "x", "y", "z", "s", "sdg", "t", "tdg", "sx", "sxdg"};
    static const char *const ONE_ANGLE[] = {"rx", "ry", "rz", "u1", "p"};
    static const char *const TWO[] = {"cx", "cz", "cy", "ch", "swap", "csx"};
    static const char *const TWO_ANGLE[] = {"crx", "cry", "crz", "cu1", "cp", "rzz", "rxx", "ryy"};
    const unsigned int n = 8u;
    const unsigned int gates = 200u;
    char *const text =
        (char *)platform_cell_taken(TEXT_CAPACITY, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    Text built = {text, 0u};
    {
        VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
        mmgr_line_put(&formed_line, HEADER);
        mmgr_line_put(&formed_line, "qreg q[");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, "];\ncreg c[");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, "];\n");
        built.length += mmgr_line_finish(&formed_line);
    }
    for (unsigned int gate = 0u; gate < gates; gate += 1u)
    {
        const unsigned int a = next_random(n);
        const unsigned int b = (a + 1u + next_random(n - 1u)) % n;
        unsigned int c = next_random(n);
        while ((c == a) || (c == b))
        {
            c = (c + 1u) % n;
        }
        char one[64];
        char two[64];
        char three[64];
        random_angle(one, EMBED_SIZEOF(one));
        random_angle(two, EMBED_SIZEOF(two));
        random_angle(three, EMBED_SIZEOF(three));
        const unsigned int type = next_random(8u);
        if (type == 0u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, ONE[next_random(10u)]);
                mmgr_line_put(&formed_line, " q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 1u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, ONE_ANGLE[next_random(5u)]);
                mmgr_line_put(&formed_line, "(");
                mmgr_line_put(&formed_line, one);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 2u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, "u3(");
                mmgr_line_put(&formed_line, one);
                mmgr_line_put(&formed_line, ",");
                mmgr_line_put(&formed_line, two);
                mmgr_line_put(&formed_line, ",");
                mmgr_line_put(&formed_line, three);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 3u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, "u2(");
                mmgr_line_put(&formed_line, one);
                mmgr_line_put(&formed_line, ",");
                mmgr_line_put(&formed_line, two);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 4u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, TWO[next_random(6u)]);
                mmgr_line_put(&formed_line, " q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, b, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 5u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, TWO_ANGLE[next_random(8u)]);
                mmgr_line_put(&formed_line, "(");
                mmgr_line_put(&formed_line, one);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, b, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else if (type == 6u)
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, "cu3(");
                mmgr_line_put(&formed_line, one);
                mmgr_line_put(&formed_line, ",");
                mmgr_line_put(&formed_line, two);
                mmgr_line_put(&formed_line, ",");
                mmgr_line_put(&formed_line, three);
                mmgr_line_put(&formed_line, ") q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, b, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
        else
        {
            {
                VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
                mmgr_line_put(&formed_line, (next_random(2u) == 0u) ? "ccx" : "cswap");
                mmgr_line_put(&formed_line, " q[");
                mmgr_line_decimal(&formed_line, a, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, b, 1u);
                mmgr_line_put(&formed_line, "],q[");
                mmgr_line_decimal(&formed_line, c, 1u);
                mmgr_line_put(&formed_line, "];\n");
                built.length += mmgr_line_finish(&formed_line);
            }
        }
    }
    text_add(&built, "measure q -> c;\n");
    char reason[QASM_REASON_CAPACITY];
    QasmCircuit circuit;
    const int read = read_text("random.qasm", text, &circuit, reason, EMBED_SIZEOF(reason));
    const unsigned long long lanes = 1ULL << n;
    unsigned int *const device_state =
        (unsigned int *)platform_cell_cleared((embed_word)(lanes * QASM_STATE_LIMBS), EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned int *const host_state =
        (unsigned int *)platform_cell_cleared((embed_word)(lanes * QASM_STATE_LIMBS), EMBED_SIZEOF(unsigned int),
                                              platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    QasmOutcome device;
    QasmOutcome host;
    const int ran = read && run(&circuit, 0, &device, device_state) && run(&circuit, 1, &host, host_state);
    {
        char formed[1024];
        VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
        mmgr_line_put(&formed_line, "random circuit, ");
        mmgr_line_decimal(&formed_line, n, 1u);
        mmgr_line_put(&formed_line, " qubits, ");
        mmgr_line_decimal(&formed_line, read ? circuit.gate_count : 0u, 1u);
        mmgr_line_put(&formed_line, " gates (");
        mmgr_line_decimal(&formed_line, read ? circuit.rounded_gates : 0u, 1u);
        mmgr_line_put(&formed_line, " rounded): device and host agree word for word");
        (void)mmgr_line_finish(&formed_line);
        check(ran &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_state, .other = host_state,
                              .bytes = (embed_word)(lanes * QASM_STATE_LIMBS * EMBED_SIZEOF(unsigned int))) == 0) &&
                  (device.peak == host.peak) && (device.runner_up == host.runner_up) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device.peak_units, .other = host.peak_units,
                              .bytes = EMBED_SIZEOF(device.peak_units)) == 0) &&
                  (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device.slack_units, .other = host.slack_units,
                              .bytes = EMBED_SIZEOF(device.slack_units)) == 0) &&
                  (device.proved == host.proved),
              formed);
    }
    if (!read)
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "  ");
        mmgr_line_put(output_line, reason);
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    if (read)
    {
        qasm_release(&circuit);
    }
    platform_cell_released(device_state, platform_place_g_program_owner);
    platform_cell_released(host_state, platform_place_g_program_owner);
    platform_cell_released(text, platform_place_g_program_owner);
}

int program_main(int count, char **arguments)
{
    const char *const directory = (count > 1) ? arguments[1] : ".";
    // the job reserves the widest run here: 13 qubits
    QasmCircuit widest;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &widest, .bytes = EMBED_SIZEOF(widest), .val = 0);
    widest.qubits = 13u;
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    QasmJob *job = EMBED_NULL;
    static const unsigned char named[] = "qasm_test";
    if (qasm_job_submit(named, EMBED_SIZEOF(named) - 1u, qasm_device_bytes(&widest), &job, &error) == QASM_ERROR)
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
        return 1;
    }
    errors();
    bound_formula();
    known_answers();
    ties();
    exact_only();
    rxx_split();
    inverse_fourier();
    measurement();
    fixtures(directory);
    device_against_host();
    EngineError released;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &released, .bytes = EMBED_SIZEOF(released), .val = 0);
    qasm_job_release(job, &released);
    {
        VerbaLinea *const output_line = platform_line_out();
        mmgr_line_put(output_line, "qasm_test: ");
        mmgr_line_decimal(output_line, s_passed, 1u);
        mmgr_line_put(output_line, " passed, ");
        mmgr_line_decimal(output_line, s_failed, 1u);
        mmgr_line_put(output_line, " failed");
        mmgr_line_ch(output_line, '\n');
        platform_line_out_ended();
    }
    return (s_failed == 0u) ? 0 : 1;
}

// Text, runs, known answers, errors, ties and bounds

static void check(int passed, const char *what)
{
    if (passed != 0)
    {
        s_passed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  ok   ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
    else
    {
        s_failed += 1u;
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  FAIL ");
            mmgr_line_put(output_line, what);
            mmgr_line_ch(output_line, '\n');
            platform_line_out_ended();
        }
    }
}

static void text_add(Text *text, const char *piece)
{
    VerbaLinea line = mmgr_line_over(text->text + text->length, TEXT_CAPACITY - text->length);
    mmgr_line_put(&line, piece);
    text->length += mmgr_line_finish(&line);
}

static int read_text(const char *name, const char *text, QasmCircuit *circuit, char *reason, embed_word capacity)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    reason[0] = '\0';
    const QasmReadRequest request = {
        name,   text,     EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = text, .cap = PLATFORM_TEXT_TO_TERMINATOR),
        reason, capacity, &error};
    return qasm_read(&request, circuit) != QASM_ERROR;
}

static int run(const QasmCircuit *circuit, int on_host, QasmOutcome *outcome, unsigned int *state)
{
    EngineError error;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &error, .bytes = EMBED_SIZEOF(error), .val = 0);
    const QasmRunRequest request = {circuit, on_host, state, &error};
    if (qasm_run(&request, outcome) == QASM_ERROR)
    {
        {
            VerbaLinea *const output_line = platform_line_out();
            mmgr_line_put(output_line, "  run errored on the ");
            mmgr_line_put(output_line, on_host ? "host" : "device");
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

static void units_exact(const unsigned int units[QASM_WIDE_LIMBS], OriorExactInteger *value)
{
    orior_exact_zero(value);
    int any = 0;
    for (unsigned int limb = 0u; limb < QASM_WIDE_LIMBS; limb += 1u)
    {
        value->limb[limb] = units[limb];
        any |= (units[limb] != 0u);
    }
    value->sign = any ? 1 : 0;
}

// |units - num 2^shift| <= slack, all in units of 2^-2F
static int within(const unsigned int units[QASM_WIDE_LIMBS], unsigned int num, unsigned int shift,
                  const unsigned int slack_units[QASM_WIDE_LIMBS])
{
    OriorExactInteger value;
    OriorExactInteger target;
    OriorExactInteger slack;
    OriorExactInteger gap;
    units_exact(units, &value);
    units_exact(slack_units, &slack);
    orior_exact_zero(&target);
    target.limb[shift / 32u] = num << (shift % 32u);
    if ((shift % 32u) != 0u)
    {
        target.limb[(shift / 32u) + 1u] = (unsigned int)((unsigned long long)num >> (32u - (shift % 32u)));
    }
    target.sign = (num != 0u) ? 1 : 0;
    orior_exact_subtract(&value, &target, &gap);
    gap.sign = (gap.sign < 0) ? 1 : gap.sign;
    return orior_exact_compare(&gap, &slack) <= 0;
}

static int units_are_power(const unsigned int units[QASM_WIDE_LIMBS], unsigned int shift)
{
    for (unsigned int limb = 0u; limb < QASM_WIDE_LIMBS; limb += 1u)
    {
        const unsigned int wanted = (limb == (shift / 32u)) ? (1u << (shift % 32u)) : 0u;
        if (units[limb] != wanted)
        {
            return 0;
        }
    }
    return 1;
}

static const KnownAnswer KNOWN[] = {
    {"x q[0];", 3u, "001"},
    {"u3(pi,0,pi) q[0];", 1u, "1"},
    {"U(pi,0,pi) q[0];", 1u, "1"},
    {"u(pi,0,pi) q[0];", 1u, "1"},
    {"rx(pi) q[0];", 1u, "1"},
    {"ry(pi/2) q[0]; ry(pi/2) q[0];", 1u, "1"},
    {"sx q[0]; sx q[0];", 1u, "1"},
    {"sxdg q[0]; sxdg q[0];", 1u, "1"},
    {"h q[0]; t q[0]; t q[0]; t q[0]; t q[0]; h q[0];", 1u, "1"},
    {"h q[0]; tdg q[0]; tdg q[0]; tdg q[0]; tdg q[0]; h q[0];", 1u, "1"},
    {"h q[0]; rz(pi) q[0]; h q[0];", 1u, "1"},
    {"h q[0]; u1(pi/2) q[0]; u1(pi/2) q[0]; h q[0];", 1u, "1"},
    {"h q[0]; p(0.5) q[0]; p(pi-0.5) q[0]; h q[0];", 1u, "1"},
    {"u2(0,pi) q[0]; u2(0,pi) q[0];", 1u, "0"},
    {"h q[0]; s q[0]; s q[0]; h q[0];", 1u, "1"},
    {"h q[0]; sdg q[0]; sdg q[0]; h q[0];", 1u, "1"},
    {"h q[0]; z q[0]; h q[0];", 1u, "1"},
    {"y q[0];", 1u, "1"},
    {"x q[0]; cy q[0],q[1];", 2u, "11"},
    {"x q[0]; h q[1]; cz q[0],q[1]; h q[1];", 2u, "11"},
    {"x q[0]; h q[1]; ch q[0],q[1];", 2u, "01"},
    {"h q[1]; ch q[0],q[1]; h q[1];", 2u, "00"},
    {"x q[0]; crx(pi) q[0],q[1];", 2u, "11"},
    {"crx(pi) q[0],q[1];", 2u, "00"},
    {"x q[0]; cry(pi) q[0],q[1];", 2u, "11"},
    {"x q[0]; h q[1]; crz(pi) q[0],q[1]; h q[1];", 2u, "11"},
    {"x q[0]; h q[1]; cu1(pi) q[0],q[1]; h q[1];", 2u, "11"},
    {"x q[0]; h q[1]; cp(pi/3) q[0],q[1]; cp(2*pi/3) q[0],q[1]; h q[1];", 2u, "11"},
    {"x q[0]; cu3(pi,0,pi) q[0],q[1];", 2u, "11"},
    {"x q[0]; cu(pi,0,pi,pi/2) q[0],q[1];", 2u, "11"},
    {"x q[0]; csx q[0],q[1]; csx q[0],q[1];", 2u, "11"},
    {"x q[0]; swap q[0],q[1];", 2u, "10"},
    {"x q[0]; x q[1]; cswap q[0],q[1],q[2];", 3u, "101"},
    {"x q[1]; cswap q[0],q[1],q[2];", 3u, "010"},
    {"x q[0]; x q[1]; ccx q[0],q[1],q[2];", 3u, "111"},
    {"x q[0]; ccx q[0],q[1],q[2];", 3u, "001"},
    {"x q[0]; x q[1]; x q[2]; c3x q[0],q[1],q[2],q[3];", 4u, "1111"},
    {"rxx(pi) q[0],q[1];", 2u, "11"},
    {"ryy(pi) q[0],q[1];", 2u, "11"},
    {"h q[0]; h q[1]; rzz(pi) q[0],q[1]; h q[0]; h q[1];", 2u, "11"},
    {"id q[0]; u0(1) q[0]; x q[1];", 2u, "10"},
    {"x q[1]; barrier q; x q[2];", 3u, "110"},
    {"x q;", 3u, "111"},
    {"gate g(t) a { ry(t) a; } g(pi) q;", 3u, "111"},
    {"gate f(t) a,b { ry(t) a; cx a,b; } f(pi) q[0],q[1];", 2u, "11"},
    {"gate f(t) a,b { ry(t) a; cx a,b; } gate g(t) b,a { f(2*t) a,b; } g(pi/2) q[1],q[0];", 3u, "011"},
    {"gate h a { x a; } h q[0];", 1u, "1"},
    {"rx(-(-pi)) q[0];", 1u, "1"},
    {"rx(pi*1) q[0]; rx(2*pi/2 - 0) q[0]; rx(1e0*pi) q[0];", 1u, "1"},
    {"rx(pi + 100*pi) q[0];", 1u, "1"},
    {"ry(3.14159265358979323846264338327950288) q[0];", 1u, "1"},
    {"ry(-3.14159265358979323846264338327950288e0) q[0];", 1u, "1"},
    {"/* a comment */ x q[0]; // and another\n", 1u, "1"},
};

static void known_answers(void)
{
    char *const text =
        (char *)platform_cell_taken(TEXT_CAPACITY, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    char reason[QASM_REASON_CAPACITY];
    for (embed_word at = 0u; at < (EMBED_SIZEOF(KNOWN) / EMBED_SIZEOF(KNOWN[0])); at += 1u)
    {
        const KnownAnswer *const known = &KNOWN[at];
        Text built = {text, 0u};
        {
            VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
            mmgr_line_put(&formed_line, HEADER);
            mmgr_line_put(&formed_line, "qreg q[");
            mmgr_line_decimal(&formed_line, known->qubits, 1u);
            mmgr_line_put(&formed_line, "];\ncreg c[");
            mmgr_line_decimal(&formed_line, known->qubits, 1u);
            mmgr_line_put(&formed_line, "];\n");
            mmgr_line_put(&formed_line, known->body);
            mmgr_line_put(&formed_line, "\nmeasure q -> c;\n");
            built.length += mmgr_line_finish(&formed_line);
        }
        QasmCircuit circuit;
        if (!read_text("known.qasm", text, &circuit, reason, EMBED_SIZEOF(reason)))
        {
            {
                char formed[1024];
                VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
                mmgr_line_put(&formed_line, "known answer '");
                mmgr_line_put(&formed_line, known->body);
                mmgr_line_put(&formed_line, "' reads (");
                mmgr_line_put(&formed_line, reason);
                mmgr_line_put(&formed_line, ")");
                (void)mmgr_line_finish(&formed_line);
                check(0, formed);
            }
            continue;
        }
        QasmOutcome device;
        QasmOutcome host;
        const unsigned long long lanes = 1ULL << circuit.qubits;
        unsigned int *const device_state =
            (unsigned int *)platform_cell_cleared((embed_word)(lanes * QASM_STATE_LIMBS), EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        unsigned int *const host_state =
            (unsigned int *)platform_cell_cleared((embed_word)(lanes * QASM_STATE_LIMBS), EMBED_SIZEOF(unsigned int),
                                                  platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const int ran = run(&circuit, 0, &device, device_state) && run(&circuit, 1, &host, host_state);
        char bitstring[QASM_CLBITS_MAX + 1u];
        qasm_bitstring(&circuit, ran ? device.peak : 0ULL, bitstring, EMBED_SIZEOF(bitstring));
        {
            char formed[1024];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "known answer ");
            mmgr_line_put_columns(&formed_line, known->body, 78u);
            mmgr_line_put(&formed_line, " -> ");
            mmgr_line_put(&formed_line, bitstring);
            mmgr_line_put(&formed_line, " (wanted ");
            mmgr_line_put(&formed_line, known->expected);
            mmgr_line_put(&formed_line, ", ");
            mmgr_line_put(&formed_line, (ran && device.proved) ? "proved" : "not proved");
            mmgr_line_put(&formed_line, ", device = host)");
            (void)mmgr_line_finish(&formed_line);
            check(ran && (device.proved != 0u) &&
                      (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = bitstring, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = known->expected, .ci = EMBED_FALSE)) &&
                      (EMBED_CALL(memor.cmp, MemoriaCfg, .src = device_state, .other = host_state,
                                  .bytes = (embed_word)(lanes * QASM_STATE_LIMBS * EMBED_SIZEOF(unsigned int))) == 0) &&
                      (host.peak == device.peak) && (host.proved == device.proved),
                  formed);
        }
        platform_cell_released(device_state, platform_place_g_program_owner);
        platform_cell_released(host_state, platform_place_g_program_owner);
        qasm_release(&circuit);
    }
    platform_cell_released(text, platform_place_g_program_owner);
}

static void errors(void)
{
    static const Error ERRORS[] = {
        {"OPENQASM 3.0;\n", "r.qasm:1:10:", "only OpenQASM 2.0"},
        {"OPENQASM 2.0;\ninclude \"other.inc\";\n", "r.qasm:2:9:", "qelib1.inc"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\nreset q[0];\n", "r.qasm:4:1:", "'reset' is not read"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[2];\nmeasure q[0] -> c[0];\nh q[0];\n",
         "r.qasm:6:1:", "follows the measure"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nrx(sin(1)) q[0];\n", "r.qasm:4:4:", "sin()"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nfoo q[0];\n", "r.qasm:4:1:", "not defined"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[31];\n", "r.qasm:3:6:", "past 30 qubits"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\ncreg c[1];\nif (c==1) x q[0];\n",
         "r.qasm:5:1:", "'if' is not read"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nopaque g a;\n", "r.qasm:4:1:", "'opaque' is not read"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncx q[0],q[0];\n", "r.qasm:4:1:", "names qubit 0 twice"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nrx(pi*pi) q[0];\n", "r.qasm:4:6:", "pi times pi"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nrx(1/pi) q[0];\n",
         "r.qasm:4:5:", "division by a multiple of pi"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nrx(2^3) q[0];\n", "r.qasm:4:5:", "'^'"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\nh q[2];\n", "r.qasm:4:5:", "past the register"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\nrx(pi) q[0], q[1];\n",
         "r.qasm:4:1:", "takes 1 parameters and 1 qubits"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[2];\nmeasure q[0] -> c[0];\nmeasure q[0] -> "
         "c[1];\n",
         "r.qasm:6:9:", "measured twice"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[1];\nx q[0]\n", "r.qasm:5:1:", "';' was expected"},
        {"OPENQASM 2.0;\ninclude \"qelib1.inc\";\ngate g a { measure a -> a; }\nqreg q[1];\ng q[0];\n",
         "r.qasm:3:12:", "inside a gate definition"},
    };
    char reason[QASM_REASON_CAPACITY];
    for (embed_word at = 0u; at < (EMBED_SIZEOF(ERRORS) / EMBED_SIZEOF(ERRORS[0])); at += 1u)
    {
        QasmCircuit circuit;
        const int read = read_text("r.qasm", ERRORS[at].body, &circuit, reason, EMBED_SIZEOF(reason));
        if (read)
        {
            qasm_release(&circuit);
        }
        {
            char formed[1024];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "errored: ");
            mmgr_line_put(&formed_line, read ? "(it was read)" : reason);
            (void)mmgr_line_finish(&formed_line);
            check(!read &&
                      (EMBED_CALL(cellul.starts, CatenaFinitaCfg, .src = reason, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = ERRORS[at].prefix, .ci = EMBED_FALSE)) &&
                      (EMBED_CALL(cellul.find, CatenaFinitaCfg, .src = reason, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .other = ERRORS[at].fragment, .other_cap = PLATFORM_TEXT_TO_TERMINATOR,
                                  .ci = EMBED_FALSE) != EMBED_NULL),
                  formed);
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------

// a tie at 1/2: not proved, and each p' within the slack of 1/2
static void ties(void)
{
    static const struct
    {
        const char *body;
        unsigned int qubits;
        const char *one;
        const char *other;
    } TIES[] = {
        {"h q[0]; cx q[0],q[1];", 2u, "00", "11"},
        {"h q[0]; cx q[0],q[1]; cx q[1],q[2]; cx q[2],q[3]; cx q[3],q[4];", 5u, "00000", "11111"},
    };
    char *const text =
        (char *)platform_cell_taken(TEXT_CAPACITY, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    char reason[QASM_REASON_CAPACITY];
    for (embed_word at = 0u; at < (EMBED_SIZEOF(TIES) / EMBED_SIZEOF(TIES[0])); at += 1u)
    {
        Text built = {text, 0u};
        {
            VerbaLinea formed_line = mmgr_line_over(built.text + built.length, TEXT_CAPACITY - built.length);
            mmgr_line_put(&formed_line, HEADER);
            mmgr_line_put(&formed_line, "qreg q[");
            mmgr_line_decimal(&formed_line, TIES[at].qubits, 1u);
            mmgr_line_put(&formed_line, "];\ncreg c[");
            mmgr_line_decimal(&formed_line, TIES[at].qubits, 1u);
            mmgr_line_put(&formed_line, "];\n");
            mmgr_line_put(&formed_line, TIES[at].body);
            mmgr_line_put(&formed_line, "\nmeasure q -> c;\n");
            built.length += mmgr_line_finish(&formed_line);
        }
        QasmCircuit circuit;
        QasmOutcome outcome;
        const int ran = read_text("tie.qasm", text, &circuit, reason, EMBED_SIZEOF(reason)) &&
                        run(&circuit, 0, &outcome, EMBED_NULL);
        char peak[QASM_CLBITS_MAX + 1u];
        char second[QASM_CLBITS_MAX + 1u];
        qasm_bitstring(&circuit, ran ? outcome.peak : 0ULL, peak, EMBED_SIZEOF(peak));
        qasm_bitstring(&circuit, ran ? outcome.runner_up : 0ULL, second, EMBED_SIZEOF(second));
        const int pair = ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = peak, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = TIES[at].one, .ci = EMBED_FALSE)) &&
                          (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = TIES[at].other, .ci = EMBED_FALSE))) ||
                         ((EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = peak, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = TIES[at].other, .ci = EMBED_FALSE)) &&
                          (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = second, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                                      .other = TIES[at].one, .ci = EMBED_FALSE)));
        {
            char formed[1024];
            VerbaLinea formed_line = mmgr_line_over(formed, EMBED_SIZEOF(formed));
            mmgr_line_put(&formed_line, "tie ");
            mmgr_line_put(&formed_line, peak);
            mmgr_line_put(&formed_line, " / ");
            mmgr_line_put(&formed_line, second);
            mmgr_line_put(&formed_line, " at 1/2 within the slack, not proved");
            (void)mmgr_line_finish(&formed_line);
            check(ran && pair && (outcome.proved == 0u) &&
                      within(outcome.peak_units, 1u, (2u * QASM_FRACTION_BITS) - 1u, outcome.slack_units) &&
                      within(outcome.runner_up_units, 1u, (2u * QASM_FRACTION_BITS) - 1u, outcome.slack_units),
                  formed);
        }
        if (ran)
        {
            qasm_release(&circuit);
        }
    }
    platform_cell_released(text, platform_place_g_program_owner);
}

// the bound's formula: a Bell pair has one rounded gate at n = 2. E' = (3 + 2^ceil(3/2)) 2^F = 7 2^60
static void bound_formula(void)
{
    char reason[QASM_REASON_CAPACITY];
    QasmCircuit circuit;
    const char *const text = "OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[2];\nh q[0];\ncx q[0],q[1];\n"
                             "measure q -> c;\n";
    const int read = read_text("bell.qasm", text, &circuit, reason, EMBED_SIZEOF(reason));
    unsigned int wanted[QASM_WIDE_LIMBS] = {0u, 7u << 28u, 0u, 0u, 0u, 0u, 0u, 0u};
    check(read && (circuit.rounded_gates == 1u) && (circuit.exact_gates == 1u) &&
              (EMBED_CALL(memor.cmp, MemoriaCfg, .src = circuit.bound, .other = wanted,
                          .bytes = EMBED_SIZEOF(wanted)) == 0),
          "bound after one rounded gate on 2 qubits is exactly 7 * 2^60 units");
    if (read)
    {
        qasm_release(&circuit);
    }
    // a second rounded gate grows it by ceil(3 E / 2^F) and adds the same local term: 7 2^60 + 21 + 7 2^60
    const char *const twice = "OPENQASM 2.0;\ninclude \"qelib1.inc\";\nqreg q[2];\ncreg c[2];\nh q[0];\nh q[0];\n"
                              "measure q -> c;\n";
    const int again = read_text("twice.qasm", twice, &circuit, reason, EMBED_SIZEOF(reason));
    unsigned int grown[QASM_WIDE_LIMBS] = {21u, 14u << 28u, 0u, 0u, 0u, 0u, 0u, 0u};
    check(again && (EMBED_CALL(memor.cmp, MemoriaCfg, .src = circuit.bound, .other = grown,
                               .bytes = EMBED_SIZEOF(grown)) == 0),
          "bound after two rounded gates is (1 + 3 / 2^F) 7 2^60 + 7 2^60, rounded up");
    if (again)
    {
        qasm_release(&circuit);
    }
}
