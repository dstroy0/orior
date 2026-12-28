// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symmetric_eigen.c: sweeps of rotations, each of which makes one pair of values off the diagonal zero
#include "symmetric_eigen.h"
#include "base/arith/arith.h"

// The sweeps converge as squares, and a matrix of some hundreds of rows takes about ten
#define EIGEN_SWEEPS 64u
// the part of the sum of the squares below which the values off the diagonal are nothing in a double
#define EIGEN_NOTHING 1e-30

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
