// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symmetric_eigen.c: sweeps of rotations, each of which makes one pair of values off the diagonal zero. For the
// vectors, the matrix with three diagonals and then its values one by one
#include "symmetric_eigen.h"
#include "base/arith/arith.h"

// The sweeps converge as squares, and a matrix of some hundreds of rows takes about ten
#define EIGEN_SWEEPS 64u
// the part of the sum of the squares below which the values off the diagonal are nothing in a double
#define EIGEN_NOTHING 1e-30
// the part of a value that a double cannot tell from it, and the most steps for one value
#define EIGEN_ROUND 2.220446049250313e-16
#define EIGEN_STEPS 64u

// the rotation in the plane of two rows that makes the value at their crossing zero
static void eigen_rotated(double *matrix, unsigned int size, unsigned int one, unsigned int other)
{
    const double crossing = matrix[((unsigned long long)one * size) + other];
    const double first = matrix[((unsigned long long)one * size) + one];
    const double second = matrix[((unsigned long long)other * size) + other];
    const double ratio = (second - first) / (2.0 * crossing);
    const double tangent = arith_copysign(1.0, ratio) / (arith_abs(ratio) + arith_hypot(ratio, 1.0));
    const double cosine = 1.0 / arith_hypot(tangent, 1.0);
    const double sine = tangent * cosine;
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        double *const left = &matrix[((unsigned long long)at * size) + one];
        double *const right = &matrix[((unsigned long long)at * size) + other];
        const double held = *left;
        *left = (cosine * held) - (sine * *right);
        *right = (sine * held) + (cosine * *right);
    }
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        double *const left = &matrix[((unsigned long long)one * size) + at];
        double *const right = &matrix[((unsigned long long)other * size) + at];
        const double held = *left;
        *left = (cosine * held) - (sine * *right);
        *right = (sine * held) + (cosine * *right);
    }
    matrix[((unsigned long long)one * size) + other] = 0.0;
    matrix[((unsigned long long)other * size) + one] = 0.0;
}

int symmetric_eigen_values(double *matrix, unsigned int size, double *values)
{
    int settled = 0;
    for (unsigned int sweep = 0u; !settled && (sweep < EIGEN_SWEEPS); sweep += 1u)
    {
        double apart = 0.0;
        double whole = 0.0;
        for (unsigned int row = 0u; row < size; row += 1u)
        {
            for (unsigned int column = 0u; column < size; column += 1u)
            {
                const double value = matrix[((unsigned long long)row * size) + column];
                whole += value * value;
                apart += (row != column) ? (value * value) : 0.0;
            }
        }
        settled = apart <= (whole * EIGEN_NOTHING);
        for (unsigned int one = 0u; !settled && (one < size); one += 1u)
        {
            for (unsigned int other = one + 1u; other < size; other += 1u)
            {
                if (matrix[((unsigned long long)one * size) + other] != 0.0)
                {
                    eigen_rotated(matrix, size, one, other);
                }
            }
        }
    }
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        values[at] = matrix[((unsigned long long)at * size) + at];
    }
    return settled;
}

// The matrix to three diagonals by reflections. `values` gets the middle one and `beside` the one next to it. The rows
// of the matrix get the product of the reflections. The matrix is symmetric, and a column here is a row in memory
static void eigen_tridiagonal(double *matrix, unsigned int size, double *values, double *beside)
{
    const double *const last = &matrix[0];
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        values[at] = last[((unsigned long long)at * size) + size - 1u];
    }
    for (unsigned int row = size - 1u; row > 0u; row -= 1u)
    {
        double scale = 0.0;
        double squares = 0.0;
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            scale += arith_abs(values[at]);
        }
        if (scale == 0.0)
        {
            beside[row] = values[row - 1u];
            for (unsigned int at = 0u; at < row; at += 1u)
            {
                values[at] = matrix[((unsigned long long)at * size) + row - 1u];
                matrix[((unsigned long long)at * size) + row] = 0.0;
                matrix[((unsigned long long)row * size) + at] = 0.0;
            }
            values[row] = 0.0;
            continue;
        }
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            values[at] /= scale;
            squares += values[at] * values[at];
        }
        const double first = values[row - 1u];
        const double length = (first > 0.0) ? -arith_root(squares) : arith_root(squares);
        beside[row] = scale * length;
        squares -= first * length;
        values[row - 1u] = first - length;
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            beside[at] = 0.0;
        }
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            const double *const column = &matrix[(unsigned long long)at * size];
            const double value = values[at];
            double sum = beside[at] + (column[at] * value);
            matrix[((unsigned long long)row * size) + at] = value;
            for (unsigned int below = at + 1u; below < row; below += 1u)
            {
                sum += column[below] * values[below];
                beside[below] += column[below] * value;
            }
            beside[at] = sum;
        }
        double product = 0.0;
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            beside[at] /= squares;
            product += beside[at] * values[at];
        }
        const double half = product / (squares + squares);
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            beside[at] -= half * values[at];
        }
        for (unsigned int at = 0u; at < row; at += 1u)
        {
            double *const column = &matrix[(unsigned long long)at * size];
            const double value = values[at];
            const double other = beside[at];
            for (unsigned int below = at; below < row; below += 1u)
            {
                column[below] -= (value * beside[below]) + (other * values[below]);
            }
            values[at] = column[row - 1u];
            column[row] = 0.0;
        }
        values[row] = squares;
    }
}

// the product of the reflections, one row more each time
static void eigen_reflected(double *matrix, unsigned int size, double *values, double *beside)
{
    for (unsigned int row = 0u; (row + 1u) < size; row += 1u)
    {
        double *const next = &matrix[(unsigned long long)(row + 1u) * size];
        matrix[((unsigned long long)row * size) + size - 1u] = matrix[((unsigned long long)row * size) + row];
        matrix[((unsigned long long)row * size) + row] = 1.0;
        const double squares = values[row + 1u];
        for (unsigned int at = 0u; (squares != 0.0) && (at <= row); at += 1u)
        {
            values[at] = next[at] / squares;
        }
        for (unsigned int column = 0u; (squares != 0.0) && (column <= row); column += 1u)
        {
            double *const changed = &matrix[(unsigned long long)column * size];
            double sum = 0.0;
            for (unsigned int at = 0u; at <= row; at += 1u)
            {
                sum += next[at] * changed[at];
            }
            for (unsigned int at = 0u; at <= row; at += 1u)
            {
                changed[at] -= sum * values[at];
            }
        }
        for (unsigned int at = 0u; at <= row; at += 1u)
        {
            next[at] = 0.0;
        }
    }
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        double *const end = &matrix[((unsigned long long)at * size) + size - 1u];
        values[at] = *end;
        *end = 0.0;
    }
    matrix[((unsigned long long)size * size) - 1ULL] = 1.0;
    beside[0] = 0.0;
}

// one step QL from `last` down to `at`, with the same rotations on the rows of the vectors
static void eigen_step(double *matrix, unsigned int size, double *values, double *beside, unsigned int at,
                       unsigned int last, double *shift)
{
    const double value = values[at];
    const double ratio = (values[at + 1u] - value) / (2.0 * beside[at]);
    const double root = arith_copysign(arith_hypot(ratio, 1.0), (ratio < 0.0) ? -1.0 : 1.0);
    const double next = beside[at] * (ratio + root);
    const double moved = value - (beside[at] / (ratio + root));
    const double held = beside[at + 1u];
    values[at] = beside[at] / (ratio + root);
    values[at + 1u] = next;
    for (unsigned int below = at + 2u; below < size; below += 1u)
    {
        values[below] -= moved;
    }
    *shift += moved;
    double turned = values[last];
    double cosine = 1.0;
    double cosine_before = 1.0;
    double cosine_first = 1.0;
    double sine = 0.0;
    double sine_before = 0.0;
    for (unsigned int row = last; row > at; row -= 1u)
    {
        double *const one = &matrix[(unsigned long long)(row - 1u) * size];
        double *const other = &matrix[(unsigned long long)row * size];
        cosine_first = cosine_before;
        cosine_before = cosine;
        sine_before = sine;
        const double across = cosine * beside[row - 1u];
        const double along = cosine * turned;
        const double length = arith_hypot(turned, beside[row - 1u]);
        beside[row] = sine * length;
        sine = beside[row - 1u] / length;
        cosine = turned / length;
        turned = (cosine * values[row - 1u]) - (sine * across);
        values[row] = along + (sine * ((cosine * across) + (sine * values[row - 1u])));
        for (unsigned int column = 0u; column < size; column += 1u)
        {
            const double kept = other[column];
            other[column] = (sine * one[column]) + (cosine * kept);
            one[column] = (cosine * one[column]) - (sine * kept);
        }
    }
    turned = (-sine * sine_before * cosine_first * held * beside[at]) / next;
    beside[at] = sine * turned;
    values[at] = cosine * turned;
}

int symmetric_eigen_vectors(double *matrix, unsigned int size, double *values, double *spare)
{
    double shift = 0.0;
    double largest = 0.0;
    int settled = 1;
    if (size == 0u)
    {
        return 0;
    }
    eigen_tridiagonal(matrix, size, values, spare);
    eigen_reflected(matrix, size, values, spare);
    for (unsigned int at = 1u; at < size; at += 1u)
    {
        spare[at - 1u] = spare[at];
    }
    spare[size - 1u] = 0.0;
    for (unsigned int at = 0u; at < size; at += 1u)
    {
        const double here = arith_abs(values[at]) + arith_abs(spare[at]);
        unsigned int last = at;
        unsigned int steps = 0u;
        largest = (here > largest) ? here : largest;
        while (arith_abs(spare[last]) > (EIGEN_ROUND * largest))
        {
            last += 1u;
        }
        while ((last > at) && (steps < EIGEN_STEPS) &&
               ((steps == 0u) || (arith_abs(spare[at]) > (EIGEN_ROUND * largest))))
        {
            eigen_step(matrix, size, values, spare, at, last, &shift);
            steps += 1u;
        }
        settled = settled && (steps < EIGEN_STEPS);
        values[at] += shift;
        spare[at] = 0.0;
    }
    return settled;
}
