// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// qasm_chain_matrix.c: matrices and one-qubit application
#include "../../../includes/platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "qasm_chain_internal.h"

unsigned char *qasm_matrix_at(const QasmMatrix *matrix, unsigned int row, unsigned int column)
{
    // the row is widened to embed_word so the index cannot wrap an unsigned int
    const embed_word index = ((embed_word)row * matrix->columns) + column;
    return &matrix->elements[index * matrix->field->element_bytes];
}

const void *qasm_element_at(const QasmField *field, const void *elements, embed_word index)
{
    return &((const unsigned char *)elements)[index * field->element_bytes];
}

void qasm_matrix_release(QasmMatrix *matrix)
{
    if (matrix->elements != EMBED_NULL)
    {
        // the rows widen to embed_word exactly. The product cannot wrap an unsigned int
        const embed_word count = (embed_word)matrix->rows * matrix->columns;
        for (embed_word index = 0u; index < count; index += 1u)
        {
            matrix->field->release(&matrix->elements[index * matrix->field->element_bytes]);
        }
        platform_cell_released(matrix->elements, platform_place_g_program_owner);
        matrix->elements = EMBED_NULL;
    }
}

// rows x columns zeros; on an error the matrix is still one qasm_matrix_release takes
long qasm_matrix_alloc(const QasmField *field, unsigned int rows, unsigned int columns, QasmMatrix *matrix,
                       EngineError *error)
{
    // the rows widen to embed_word exactly. The product cannot wrap an unsigned int
    const embed_word count = (embed_word)rows * columns;
    matrix->field = field;
    matrix->rows = rows;
    matrix->columns = columns;
    // An empty matrix still contains one zero-byte element. Its storage is never a zero-byte allocation. The elements
    // last past this call until qasm_matrix_release. No call below the caller holds that life: the persistent tier
    matrix->elements = (unsigned char *)platform_cell_cleared((count > 0u) ? count : 1u, field->element_bytes,
                                                              platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (QASM_CHECK(matrix->elements != EMBED_NULL, matrix, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return QASM_ERROR;
    }
    long status = 0L;
    for (embed_word index = 0u; (status == 0L) && (index < count); index += 1u)
    {
        status = field->copy(field->zero, &matrix->elements[index * field->element_bytes], error);
    }
    return status;
}

long qasm_matrix_copy(const QasmMatrix *from, QasmMatrix *to, EngineError *error)
{
    long status = qasm_matrix_alloc(from->field, from->rows, from->columns, to, error);
    for (unsigned int row = 0u; (status == 0L) && (row < from->rows); row += 1u)
    {
        for (unsigned int column = 0u; (status == 0L) && (column < from->columns); column += 1u)
        {
            status = from->field->copy(qasm_matrix_at(from, row, column), qasm_matrix_at(to, row, column), error);
        }
    }
    return status;
}

// product = left right, skipping a zero entry of `left` as mat_mul does
long qasm_matrix_multiply(const QasmMatrix *left, const QasmMatrix *right, QasmMatrix *product, EngineError *error)
{
    const QasmField *const field = left->field;
    long status = qasm_matrix_alloc(field, left->rows, right->columns, product, error);
    QasmElement term;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &term, .bytes = EMBED_SIZEOF(term), .val = 0);
    for (unsigned int row = 0u; (status == 0L) && (row < left->rows); row += 1u)
    {
        for (unsigned int inner = 0u; (status == 0L) && (inner < left->columns); inner += 1u)
        {
            const unsigned char *const entry = qasm_matrix_at(left, row, inner);
            const unsigned int columns = field->is_zero(entry) ? 0u : right->columns;
            for (unsigned int column = 0u; (status == 0L) && (column < columns); column += 1u)
            {
                unsigned char *const out = qasm_matrix_at(product, row, column);
                status = field->multiply(entry, qasm_matrix_at(right, inner, column), &term, error);
                status = (status == 0L) ? field->add(out, &term, out, error) : status;
            }
        }
    }
    field->release(&term);
    return status;
}

// accumulated += scalar matrix, entry by entry; a zero scalar adds nothing
static long qasm_matrix_scaled_add(const QasmMatrix *accumulated, const void *scalar, const QasmMatrix *matrix,
                                   EngineError *error)
{
    const QasmField *const field = matrix->field;
    if (field->is_zero(scalar))
    {
        return 0L;
    }
    QasmElement term;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &term, .bytes = EMBED_SIZEOF(term), .val = 0);
    long status = 0L;
    for (unsigned int row = 0u; (status == 0L) && (row < matrix->rows); row += 1u)
    {
        for (unsigned int column = 0u; (status == 0L) && (column < matrix->columns); column += 1u)
        {
            unsigned char *const out = qasm_matrix_at(accumulated, row, column);
            status = field->multiply(scalar, qasm_matrix_at(matrix, row, column), &term, error);
            status = (status == 0L) ? field->add(out, &term, out, error) : status;
        }
    }
    field->release(&term);
    return status;
}

long qasm_matrix_conjugate_transpose(const QasmMatrix *matrix, QasmMatrix *dagger, EngineError *error)
{
    const QasmField *const field = matrix->field;
    long status = qasm_matrix_alloc(field, matrix->columns, matrix->rows, dagger, error);
    for (unsigned int row = 0u; (status == 0L) && (row < matrix->rows); row += 1u)
    {
        for (unsigned int column = 0u; (status == 0L) && (column < matrix->columns); column += 1u)
        {
            status = field->conjugate(qasm_matrix_at(matrix, row, column), qasm_matrix_at(dagger, column, row), error);
        }
    }
    return status;
}

static void qasm_matrix_swap_rows(const QasmMatrix *matrix, unsigned int first, unsigned int second,
                                  unsigned char *swap_row)
{
    // the columns widen to embed_word exactly
    const embed_word row_bytes = (embed_word)matrix->columns * matrix->field->element_bytes;
    // moving an element's bytes moves the element whole, whatever it owns
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = swap_row, .src = qasm_matrix_at(matrix, first, 0u), .bytes = row_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qasm_matrix_at(matrix, first, 0u),
               .src = qasm_matrix_at(matrix, second, 0u), .bytes = row_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = qasm_matrix_at(matrix, second, 0u), .src = swap_row, .bytes = row_bytes);
}

// Row `pivot` scaled to a leading one at `column`, and that column cleared from every other row.
static long qasm_matrix_eliminate(const QasmMatrix *rows, unsigned int pivot, unsigned int column, EngineError *error)
{
    const QasmField *const field = rows->field;
    QasmElement inverse;
    QasmElement factor;
    QasmElement term;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &inverse, .bytes = EMBED_SIZEOF(inverse), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &factor, .bytes = EMBED_SIZEOF(factor), .val = 0);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &term, .bytes = EMBED_SIZEOF(term), .val = 0);
    long status = field->invert(qasm_matrix_at(rows, pivot, column), &inverse, error);
    for (unsigned int entry = 0u; (status == 0L) && (entry < rows->columns); entry += 1u)
    {
        unsigned char *const at = qasm_matrix_at(rows, pivot, entry);
        status = field->multiply(at, &inverse, at, error);
    }
    for (unsigned int other = 0u; (status == 0L) && (other < rows->rows); other += 1u)
    {
        const int clear = (other != pivot) && !field->is_zero(qasm_matrix_at(rows, other, column));
        status = clear ? field->copy(qasm_matrix_at(rows, other, column), &factor, error) : 0L;
        for (unsigned int entry = 0u; clear && (status == 0L) && (entry < rows->columns); entry += 1u)
        {
            unsigned char *const at = qasm_matrix_at(rows, other, entry);
            status = field->multiply(&factor, qasm_matrix_at(rows, pivot, entry), &term, error);
            status = (status == 0L) ? field->subtract(at, &term, at, error) : status;
        }
    }
    field->release(&inverse);
    field->release(&factor);
    field->release(&term);
    return status;
}

// The exact rank factorization M = C F: C the pivot columns of M, F the nonzero rows of M's reduced echelon form, the
// inner dimension the rank. Gaussian elimination over the field, rank_factorization's pivot order.
long qasm_matrix_factor(const QasmMatrix *matrix, QasmMatrix *pivot_columns, QasmMatrix *reduced_rows,
                        EngineError *error)
{
    const QasmField *const field = matrix->field;
    const unsigned int height = matrix->rows;
    const unsigned int width = matrix->columns;
    QasmMatrix rows = QASM_MATRIX_EMPTY;
    unsigned int *const pivots =
        (unsigned int *)platform_cell_taken(((width > 0u) ? width : 1u) * EMBED_SIZEOF(unsigned int),
                                            platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const swap_row = (unsigned char *)platform_cell_taken(
        ((width > 0u) ? width : 1u) * field->element_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    long status =
        (QASM_CHECK((pivots != EMBED_NULL) && (swap_row != EMBED_NULL), matrix, error, ENGINE_ERROR_RESOURCE) != 0)
            ? qasm_matrix_copy(matrix, &rows, error)
            : QASM_ERROR;
    unsigned int rank = 0u;
    for (unsigned int column = 0u; (status == 0L) && (rank < height) && (column < width); column += 1u)
    {
        unsigned int chosen = rank;
        while ((chosen < height) && field->is_zero(qasm_matrix_at(&rows, chosen, column)))
        {
            chosen += 1u;
        }
        if (chosen < height)
        {
            if (chosen != rank)
            {
                qasm_matrix_swap_rows(&rows, rank, chosen, swap_row);
            }
            status = qasm_matrix_eliminate(&rows, rank, column, error);
            pivots[rank] = column;
            rank += 1u;
        }
    }
    status = (status == 0L) ? qasm_matrix_alloc(field, height, rank, pivot_columns, error) : status;
    for (unsigned int row = 0u; (status == 0L) && (row < height); row += 1u)
    {
        for (unsigned int inner = 0u; (status == 0L) && (inner < rank); inner += 1u)
        {
            status = field->copy(qasm_matrix_at(matrix, row, pivots[inner]), qasm_matrix_at(pivot_columns, row, inner),
                                 error);
        }
    }
    status = (status == 0L) ? qasm_matrix_alloc(field, rank, width, reduced_rows, error) : status;
    for (unsigned int row = 0u; (status == 0L) && (row < rank); row += 1u)
    {
        for (unsigned int column = 0u; (status == 0L) && (column < width); column += 1u)
        {
            status = field->copy(qasm_matrix_at(&rows, row, column), qasm_matrix_at(reduced_rows, row, column), error);
        }
    }
    qasm_matrix_release(&rows);
    platform_cell_released(pivots, platform_place_g_program_owner);
    platform_cell_released(swap_row, platform_place_g_program_owner);
    return status;
}

void qasm_chain_release(QasmChain *chain)
{
    if ((chain != EMBED_NULL) && (chain->tensors != EMBED_NULL))
    {
        for (unsigned int tensor = 0u; tensor < (2u * chain->sites); tensor += 1u)
        {
            qasm_matrix_release(&chain->tensors[tensor]);
        }
        platform_cell_released(chain->tensors, platform_place_g_program_owner);
        chain->tensors = EMBED_NULL;
        chain->sites = 0u;
    }
}

long qasm_chain_alloc(QasmChain *chain, const QasmField *field, unsigned int sites, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    const int ok = (chain != EMBED_NULL) && (field != EMBED_NULL) &&
                   (field->element_bytes <= EMBED_SIZEOF(QasmElement)) && (sites >= 1u) &&
                   (sites <= (0xFFFFFFFFu / 2u));
    if (QASM_CHECK(ok, chain, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    // the sites widen to embed_word exactly
    // The tensors last past this call until qasm_chain_release. No call below the caller holds that life: the
    // persistent tier
    QasmMatrix *const tensors = (QasmMatrix *)platform_cell_cleared(
        2u * (embed_word)sites, EMBED_SIZEOF(QasmMatrix), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (QASM_CHECK(tensors != EMBED_NULL, chain, error, ENGINE_ERROR_RESOURCE) == 0)
    {
        return QASM_ERROR;
    }
    chain->field = field;
    chain->sites = sites;
    chain->tensors = tensors;
    long status = 0L;
    for (unsigned int site = 0u; (status == 0L) && (site < sites); site += 1u)
    {
        status = qasm_matrix_alloc(field, 1u, 1u, &tensors[2u * site], error);
        status = (status == 0L) ? field->copy(field->one, qasm_matrix_at(&tensors[2u * site], 0u, 0u), error) : status;
        status = (status == 0L) ? qasm_matrix_alloc(field, 1u, 1u, &tensors[(2u * site) + 1u], error) : status;
    }
    if (status != 0L)
    {
        qasm_chain_release(chain);
    }
    return status;
}

long qasm_chain_apply_one(QasmChain *chain, const void *gate, unsigned int site, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return QASM_ERROR;
    }
    if (QASM_CHECK((chain != EMBED_NULL) && (chain->tensors != EMBED_NULL) && (gate != EMBED_NULL) &&
                       (site < chain->sites),
                   chain, error, ENGINE_ERROR_REQUEST) == 0)
    {
        return QASM_ERROR;
    }
    const QasmField *const field = chain->field;
    QasmMatrix *const sigma = &chain->tensors[2u * site];
    QasmMatrix fresh[2] = {QASM_MATRIX_EMPTY, QASM_MATRIX_EMPTY};
    long status = 0L;
    for (unsigned int out = 0u; (status == 0L) && (out < 2u); out += 1u)
    {
        status = qasm_matrix_alloc(field, sigma[0].rows, sigma[0].columns, &fresh[out], error);
        for (unsigned int in = 0u; (status == 0L) && (in < 2u); in += 1u)
        {
            status =
                qasm_matrix_scaled_add(&fresh[out], qasm_element_at(field, gate, (2u * out) + in), &sigma[in], error);
        }
    }
    for (unsigned int out = 0u; out < 2u; out += 1u)
    {
        if (status == 0L)
        {
            qasm_matrix_release(&sigma[out]);
            sigma[out] = fresh[out];
        }
        else
        {
            qasm_matrix_release(&fresh[out]);
        }
    }
    return status;
}
