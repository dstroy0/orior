// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#include "../../../includes/codecs/obsignatio/obsignatio.h"
#include "../../../includes/platform/platform.h"
#include "qasm.h"

#define QASM_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_QASM, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

long qasm_dense_alloc(QasmDense *state, unsigned int qubits, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    if (QASM_CHECK((state != EMBED_NULL) && (qubits <= QASM_DENSE_QUBITS_MAX), state, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    const unsigned long long count = 1ULL << qubits;
    // the count is at max 2^30. It fits in an embed_word on every target the capacity test admits
    const int fits = (count <= ((~(embed_word)0) / EMBED_SIZEOF(QasmNumber)));
    // The amplitudes last past this call until qasm_dense_release. No call below the caller holds that life: the
    // persistent tier
    QasmNumber *const amplitudes =
        fits ? (QasmNumber *)platform_cell_taken((embed_word)count * EMBED_SIZEOF(QasmNumber),
                                                 platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT)
             : EMBED_NULL;
    if (QASM_CHECK(amplitudes != EMBED_NULL, state, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return QASM_ERROR;
    }
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        amplitudes[index] = qasm_number_zero;
    }
    amplitudes[0] = qasm_number_one;
    state->qubits = qubits;
    state->amplitudes = amplitudes;
    return 0L;
}

void qasm_dense_release(QasmDense *state)
{
    if (state != EMBED_NULL)
    {
        platform_cell_released(state->amplitudes, platform_place_g_program_owner);
        state->amplitudes = EMBED_NULL;
        state->qubits = 0u;
    }
}

static void qasm_dense_swap(QasmNumber *first, QasmNumber *second)
{
    const QasmNumber temporary = *first;
    *first = *second;
    *second = temporary;
}

static void qasm_dense_x(QasmDense *state, unsigned long long bit)
{
    const unsigned long long count = 1ULL << state->qubits;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        if ((index & bit) == 0ULL)
        {
            qasm_dense_swap(&state->amplitudes[index], &state->amplitudes[index | bit]);
        }
    }
}

static void qasm_dense_z(QasmDense *state, unsigned long long bits)
{
    const unsigned long long count = 1ULL << state->qubits;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        if ((index & bits) == bits)
        {
            qasm_number_negate(&state->amplitudes[index], &state->amplitudes[index]);
        }
    }
}

static void qasm_dense_s(QasmDense *state, unsigned long long bit)
{
    const unsigned long long count = 1ULL << state->qubits;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        if ((index & bit) != 0ULL)
        {
            qasm_number_i_times(&state->amplitudes[index], &state->amplitudes[index]);
        }
    }
}

static long qasm_dense_h(QasmDense *state, unsigned long long bit, EngineError *error)
{
    const unsigned long long count = 1ULL << state->qubits;
    long status = 0L;
    for (unsigned long long index = 0ULL; (status == 0L) && (index < count); index += 1ULL)
    {
        if ((index & bit) == 0ULL)
        {
            QasmNumber *const low = &state->amplitudes[index];
            QasmNumber *const high = &state->amplitudes[index | bit];
            QasmNumber sum;
            QasmNumber difference;
            const int ok = (qasm_number_add(low, high, &sum, error) == 0L) &&
                           (qasm_number_subtract(low, high, &difference, error) == 0L) &&
                           (qasm_number_half_sqrt2_times(&sum, low, error) == 0L) &&
                           (qasm_number_half_sqrt2_times(&difference, high, error) == 0L);
            status = (ok != 0) ? 0L : QASM_ERROR;
        }
    }
    return status;
}

static long qasm_dense_cnot(QasmDense *state, unsigned long long control, unsigned long long target)
{
    const unsigned long long count = 1ULL << state->qubits;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        if (((index & control) != 0ULL) && ((index & target) == 0ULL))
        {
            qasm_dense_swap(&state->amplitudes[index], &state->amplitudes[index | target]);
        }
    }
    return 0L;
}

static long qasm_dense_phase(QasmDense *state, unsigned long long bits, const QasmNumber *phase, EngineError *error)
{
    const unsigned long long count = 1ULL << state->qubits;
    long status = 0L;
    for (unsigned long long index = 0ULL; (status == 0L) && (index < count); index += 1ULL)
    {
        if ((index & bits) == bits)
        {
            status = qasm_number_multiply(&state->amplitudes[index], phase, &state->amplitudes[index], error);
        }
    }
    return status;
}

// out = row . in over `width` entries: the sum of matrix[row][column] in[column], from zero upward
static long qasm_dense_row(const QasmNumber *matrix, unsigned int width, unsigned int row, const QasmNumber *in,
                           QasmNumber *out, EngineError *error)
{
    QasmNumber sum = qasm_number_zero;
    long status = 0L;
    for (unsigned int column = 0u; (status == 0L) && (column < width); column += 1u)
    {
        QasmNumber term;
        status = qasm_number_multiply(&matrix[(row * width) + column], &in[column], &term, error);
        status = (status == 0L) ? qasm_number_add(&sum, &term, &sum, error) : status;
    }
    if (status == 0L)
    {
        *out = sum;
    }
    return status;
}

static long qasm_dense_one_qubit(QasmDense *state, unsigned long long bit, const QasmNumber *matrix, EngineError *error)
{
    const unsigned long long count = 1ULL << state->qubits;
    long status = 0L;
    for (unsigned long long index = 0ULL; (status == 0L) && (index < count); index += 1ULL)
    {
        if ((index & bit) == 0ULL)
        {
            const QasmNumber in[2] = {state->amplitudes[index], state->amplitudes[index | bit]};
            status = qasm_dense_row(matrix, 2u, 0u, in, &state->amplitudes[index], error);
            status =
                (status == 0L) ? qasm_dense_row(matrix, 2u, 1u, in, &state->amplitudes[index | bit], error) : status;
        }
    }
    return status;
}

// the local index is 2 s0 + s1, s0 the bit of the first qubit and s1 the bit of the next
static long qasm_dense_two_qubit(QasmDense *state, unsigned int first, const QasmNumber *matrix, EngineError *error)
{
    const unsigned long long count = 1ULL << state->qubits;
    const unsigned long long low_bit = 1ULL << first;
    const unsigned long long high_bit = 1ULL << (first + 1u);
    long status = 0L;
    for (unsigned long long base = 0ULL; (status == 0L) && (base < count); base += 1ULL)
    {
        if ((base & (low_bit | high_bit)) == 0ULL)
        {
            const unsigned long long at[4] = {base, base | high_bit, base | low_bit, base | low_bit | high_bit};
            const QasmNumber in[4] = {state->amplitudes[at[0]], state->amplitudes[at[1]], state->amplitudes[at[2]],
                                      state->amplitudes[at[3]]};
            for (unsigned int row = 0u; (status == 0L) && (row < 4u); row += 1u)
            {
                status = qasm_dense_row(matrix, 4u, row, in, &state->amplitudes[at[row]], error);
            }
        }
    }
    return status;
}

long qasm_dense_apply(QasmDense *state, const QasmExactGate *gate, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    const int present = (state != EMBED_NULL) && (state->amplitudes != EMBED_NULL) && (gate != EMBED_NULL);
    const int pair = present && ((gate->type == QASM_EXACT_GATE_CNOT) || (gate->type == QASM_EXACT_GATE_CZ) ||
                                 (gate->type == QASM_EXACT_GATE_CONTROLLED_PHASE));
    const int numbered =
        present && ((gate->type == QASM_EXACT_GATE_CONTROLLED_PHASE) || (gate->type == QASM_EXACT_GATE_ONE_QUBIT) ||
                    (gate->type == QASM_EXACT_GATE_TWO_QUBIT));
    const int ok = present && (gate->type >= QASM_EXACT_GATE_X) && (gate->type <= QASM_EXACT_GATE_TWO_QUBIT) &&
                   (gate->first < state->qubits) && (!pair || (gate->second < state->qubits)) &&
                   (!numbered || (gate->numbers != EMBED_NULL)) &&
                   ((gate->type != QASM_EXACT_GATE_TWO_QUBIT) || ((gate->first + 1u) < state->qubits));
    if (QASM_CHECK(ok, gate, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    const unsigned long long first = 1ULL << gate->first;
    const unsigned long long second = pair ? (1ULL << gate->second) : 0ULL;
    long status = 0L;
    switch (gate->type)
    {
    case QASM_EXACT_GATE_X:
        qasm_dense_x(state, first);
        break;
    case QASM_EXACT_GATE_Y:
        qasm_dense_z(state, first);
        qasm_dense_x(state, first);
        qasm_dense_s(state, first);
        break;
    case QASM_EXACT_GATE_Z:
        qasm_dense_z(state, first);
        break;
    case QASM_EXACT_GATE_S:
        qasm_dense_s(state, first);
        break;
    case QASM_EXACT_GATE_H:
        status = qasm_dense_h(state, first, error);
        break;
    case QASM_EXACT_GATE_CNOT:
        status = qasm_dense_cnot(state, first, second);
        break;
    case QASM_EXACT_GATE_CZ:
        qasm_dense_z(state, first | second);
        break;
    case QASM_EXACT_GATE_CONTROLLED_PHASE:
        status = qasm_dense_phase(state, first | second, gate->numbers, error);
        break;
    case QASM_EXACT_GATE_ONE_QUBIT:
        status = qasm_dense_one_qubit(state, first, gate->numbers, error);
        break;
    default:
        status = qasm_dense_two_qubit(state, gate->first, gate->numbers, error);
        break;
    }
    return status;
}

long qasm_dense_norm(const QasmDense *state, QasmNumber *norm, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    if (QASM_CHECK((state != EMBED_NULL) && (state->amplitudes != EMBED_NULL) && (norm != EMBED_NULL), state, error,
                   ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    const unsigned long long count = 1ULL << state->qubits;
    QasmNumber total = qasm_number_zero;
    long status = 0L;
    for (unsigned long long index = 0ULL; (status == 0L) && (index < count); index += 1ULL)
    {
        QasmNumber square;
        status = qasm_number_norm(&state->amplitudes[index], &square, error);
        status = (status == 0L) ? qasm_number_add(&total, &square, &total, error) : status;
    }
    if (status == 0L)
    {
        *norm = total;
    }
    return status;
}

int qasm_dense_equal(const QasmDense *left, const QasmDense *right)
{
    if ((left->qubits != right->qubits) || (left->amplitudes == EMBED_NULL) || (right->amplitudes == EMBED_NULL))
    {
        return 0;
    }
    const unsigned long long count = 1ULL << left->qubits;
    int equal = 1;
    for (unsigned long long index = 0ULL; (equal != 0) && (index < count); index += 1ULL)
    {
        equal = qasm_number_equal(&left->amplitudes[index], &right->amplitudes[index]);
    }
    return equal;
}

long qasm_dense_seal(const QasmDense *state, unsigned char *signum, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    if (QASM_CHECK((state != EMBED_NULL) && (state->amplitudes != EMBED_NULL) && (signum != EMBED_NULL), state, error,
                   ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    const unsigned long long count = 1ULL << state->qubits;
    embed_word total = 0u;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        total += qasm_number_bytes(&state->amplitudes[index], EMBED_NULL);
    }
    unsigned char *const bytes =
        (unsigned char *)platform_cell_taken(total, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (QASM_CHECK(bytes != EMBED_NULL, state, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return QASM_ERROR;
    }
    embed_word at = 0u;
    for (unsigned long long index = 0ULL; index < count; index += 1ULL)
    {
        at += qasm_number_bytes(&state->amplitudes[index], &bytes[at]);
    }
    const ObsignatioSealRequest request = {bytes, total, signum, error};
    const long sealed = obsignatio_seal(&request);
    platform_cell_released(bytes, platform_place_g_program_owner);
    return (sealed == 0L) ? 0L : QASM_ERROR;
}
