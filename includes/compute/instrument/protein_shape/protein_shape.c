// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// protein_shape.c: the terms of each point, the walk back, and the best rotation by the quaternion of Horn (1987)
#include "protein_shape.h"
#include "../symmetric_eigen/symmetric_eigen.h"
#include "base/arith/arith.h"

#define SHAPE_PI 3.14159265358979323846
#define SHAPE_HALF_TURN 180.0
// the sides of the matrix of a quaternion
#define SHAPE_QUATERNION 4u

static ProteinPoint shape_less(const ProteinPoint *one, const ProteinPoint *other)
{
    return (ProteinPoint){
        {one->along[0] - other->along[0], one->along[1] - other->along[1], one->along[2] - other->along[2]}};
}

static ProteinPoint shape_cross(const ProteinPoint *one, const ProteinPoint *other)
{
    return (ProteinPoint){{(one->along[1] * other->along[2]) - (one->along[2] * other->along[1]),
                           (one->along[2] * other->along[0]) - (one->along[0] * other->along[2]),
                           (one->along[0] * other->along[1]) - (one->along[1] * other->along[0])}};
}

static double shape_dot(const ProteinPoint *one, const ProteinPoint *other)
{
    return (one->along[0] * other->along[0]) + (one->along[1] * other->along[1]) + (one->along[2] * other->along[2]);
}

static ProteinPoint shape_unit(const ProteinPoint *step)
{
    const double length = protein_length(step);
    return (ProteinPoint){{step->along[0] / length, step->along[1] / length, step->along[2] / length}};
}

void protein_terms(const ProteinPoint *points, unsigned int count, ProteinTerms *terms)
{
    ProteinPoint steps[PROTEIN_SEED] = {{{0.0}}};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        terms[at] = (ProteinTerms){0};
        if (at == 0u)
        {
            continue;
        }
        steps[0] = steps[1];
        steps[1] = steps[2];
        steps[2] = shape_less(&points[at], &points[at - 1u]);
        terms[at].length = protein_length(&steps[2]);
        if (at >= 2u)
        {
            const double cosine = -shape_dot(&steps[1], &steps[2]) / (protein_length(&steps[1]) * terms[at].length);
            terms[at].angle = arith_acos(arith_clamp(cosine, -1.0, 1.0));
        }
        if (at >= PROTEIN_SEED)
        {
            const ProteinPoint first = shape_cross(&steps[0], &steps[1]);
            const ProteinPoint second = shape_cross(&steps[1], &steps[2]);
            const ProteinPoint middle = shape_unit(&steps[1]);
            const ProteinPoint turned = shape_cross(&first, &middle);
            terms[at].torsion = -arith_atan2(shape_dot(&turned, &second), shape_dot(&first, &second));
        }
    }
}

void protein_built(const ProteinPoint *points, const ProteinTerms *terms, unsigned int count, ProteinPoint *built)
{
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        if (at < PROTEIN_SEED)
        {
            built[at] = points[at];
            continue;
        }
        const ProteinPoint last = shape_less(&built[at - 1u], &built[at - 2u]);
        const ProteinPoint before = shape_less(&built[at - 2u], &built[at - 3u]);
        const ProteinPoint axis = shape_unit(&last);
        const ProteinPoint across = shape_cross(&before, &axis);
        const ProteinPoint normal = shape_unit(&across);
        const ProteinPoint side = shape_cross(&normal, &axis);
        const double off = terms[at].length * arith_sin(terms[at].angle);
        const double parts[PROTEIN_AXES] = {-terms[at].length * arith_cos(terms[at].angle),
                                            off * arith_cos(terms[at].torsion), off * arith_sin(terms[at].torsion)};
        for (unsigned int along = 0u; along < PROTEIN_AXES; along += 1u)
        {
            built[at].along[along] = built[at - 1u].along[along] + (axis.along[along] * parts[0]) +
                                     (side.along[along] * parts[1]) + (normal.along[along] * parts[2]);
        }
    }
}

static ProteinPoint shape_mean(const ProteinPoint *points, unsigned int count)
{
    ProteinPoint sum = {{0.0}};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        for (unsigned int along = 0u; along < PROTEIN_AXES; along += 1u)
        {
            sum.along[along] += points[at].along[along];
        }
    }
    for (unsigned int along = 0u; along < PROTEIN_AXES; along += 1u)
    {
        sum.along[along] /= (double)count;
    }
    return sum;
}

// the determinant of the three rows and columns of a matrix past `row` and `column`, in turn, with its sign
static double shape_cofactor(const double *matrix, unsigned int row, unsigned int column)
{
    double rest[PROTEIN_AXES][PROTEIN_AXES];
    for (unsigned int down = 0u; down < PROTEIN_AXES; down += 1u)
    {
        for (unsigned int over = 0u; over < PROTEIN_AXES; over += 1u)
        {
            const unsigned int from = (down < row) ? down : (down + 1u);
            const unsigned int at = (over < column) ? over : (over + 1u);
            rest[down][over] = matrix[(from * SHAPE_QUATERNION) + at];
        }
    }
    const double value = (rest[0][0] * ((rest[1][1] * rest[2][2]) - (rest[1][2] * rest[2][1]))) -
                         (rest[0][1] * ((rest[1][0] * rest[2][2]) - (rest[1][2] * rest[2][0]))) +
                         (rest[0][2] * ((rest[1][0] * rest[2][1]) - (rest[1][1] * rest[2][0])));
    return (((row + column) % 2u) != 0u) ? -value : value;
}

// The eigenvector of the largest eigenvalue of a symmetric matrix, with a length of 1. Each row of the cofactors of the
// matrix less that value is a multiple of it, and the longest row has the least error
static void shape_quaternion(const double matrix[SHAPE_QUATERNION * SHAPE_QUATERNION], double turn[SHAPE_QUATERNION])
{
    double room[SHAPE_QUATERNION * SHAPE_QUATERNION];
    double values[SHAPE_QUATERNION];
    double longest = 0.0;
    for (unsigned int at = 0u; at < (SHAPE_QUATERNION * SHAPE_QUATERNION); at += 1u)
    {
        room[at] = matrix[at];
    }
    (void)symmetric_eigen_values(room, SHAPE_QUATERNION, values);
    double most = values[0];
    for (unsigned int at = 1u; at < SHAPE_QUATERNION; at += 1u)
    {
        most = (values[at] > most) ? values[at] : most;
    }
    for (unsigned int at = 0u; at < (SHAPE_QUATERNION * SHAPE_QUATERNION); at += 1u)
    {
        room[at] = matrix[at] - (((at % (SHAPE_QUATERNION + 1u)) == 0u) ? most : 0.0);
    }
    for (unsigned int row = 0u; row < SHAPE_QUATERNION; row += 1u)
    {
        double line[SHAPE_QUATERNION];
        double squares = 0.0;
        for (unsigned int column = 0u; column < SHAPE_QUATERNION; column += 1u)
        {
            line[column] = shape_cofactor(room, row, column);
            squares += line[column] * line[column];
        }
        const double length = arith_root(squares);
        for (unsigned int column = 0u; (length > longest) && (column < SHAPE_QUATERNION); column += 1u)
        {
            turn[column] = line[column] / length;
        }
        longest = (length > longest) ? length : longest;
    }
}

void protein_superposed(ProteinPoint *moved, const ProteinPoint *target, unsigned int count)
{
    const ProteinPoint from = shape_mean(moved, count);
    const ProteinPoint to = shape_mean(target, count);
    double sums[PROTEIN_AXES][PROTEIN_AXES] = {{0.0}};
    double turn[SHAPE_QUATERNION] = {1.0, 0.0, 0.0, 0.0};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ProteinPoint one = shape_less(&moved[at], &from);
        const ProteinPoint other = shape_less(&target[at], &to);
        for (unsigned int row = 0u; row < PROTEIN_AXES; row += 1u)
        {
            for (unsigned int column = 0u; column < PROTEIN_AXES; column += 1u)
            {
                sums[row][column] += one.along[row] * other.along[column];
            }
        }
    }
    const double yz = sums[1][2] - sums[2][1];
    const double zx = sums[2][0] - sums[0][2];
    const double xy = sums[0][1] - sums[1][0];
    const double matrix[SHAPE_QUATERNION * SHAPE_QUATERNION] = {sums[0][0] + sums[1][1] + sums[2][2],
                                                                yz,
                                                                zx,
                                                                xy, //
                                                                yz,
                                                                sums[0][0] - sums[1][1] - sums[2][2],
                                                                sums[0][1] + sums[1][0],
                                                                sums[2][0] + sums[0][2], //
                                                                zx,
                                                                sums[0][1] + sums[1][0],
                                                                sums[1][1] - sums[0][0] - sums[2][2],
                                                                sums[1][2] + sums[2][1], //
                                                                xy,
                                                                sums[2][0] + sums[0][2],
                                                                sums[1][2] + sums[2][1],
                                                                sums[2][2] - sums[0][0] - sums[1][1]};
    shape_quaternion(matrix, turn);
    const double w = turn[0];
    const double x = turn[1];
    const double y = turn[2];
    const double z = turn[3];
    const double rotation[PROTEIN_AXES][PROTEIN_AXES] = {
        {(w * w) + (x * x) - (y * y) - (z * z), 2.0 * ((x * y) - (w * z)), 2.0 * ((x * z) + (w * y))},
        {2.0 * ((x * y) + (w * z)), (w * w) - (x * x) + (y * y) - (z * z), 2.0 * ((y * z) - (w * x))},
        {2.0 * ((x * z) - (w * y)), 2.0 * ((y * z) + (w * x)), (w * w) - (x * x) - (y * y) + (z * z)}};
    for (unsigned int at = 0u; at < count; at += 1u)
    {
        const ProteinPoint one = shape_less(&moved[at], &from);
        for (unsigned int row = 0u; row < PROTEIN_AXES; row += 1u)
        {
            moved[at].along[row] = (rotation[row][0] * one.along[0]) + (rotation[row][1] * one.along[1]) +
                                   (rotation[row][2] * one.along[2]) + to.along[row];
        }
    }
}

double protein_angle_binned(double radians, double degrees)
{
    const double turned = (radians * (SHAPE_HALF_TURN / SHAPE_PI)) + SHAPE_HALF_TURN;
    // Explicit casts of a count of cells: an angle here is from -180 to 180 degrees
    const long long cells = (long long)((2.0 * SHAPE_HALF_TURN) / degrees);
    const long long cell = (long long)arith_floor(turned / degrees) % cells;
    const double center = -SHAPE_HALF_TURN + (degrees * (double)cell) + (degrees / 2.0);
    return center * (SHAPE_PI / SHAPE_HALF_TURN);
}
