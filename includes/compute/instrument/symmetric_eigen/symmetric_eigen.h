// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symmetric_eigen.h: the eigenvalues and the eigenvectors of a symmetric matrix of real numbers. The values alone come
// by the rotations of Jacobi (1846). The vectors come by the reflections of Householder and the steps QL of EISPACK
// (tred2 and tql2)
#ifndef SYMMETRIC_EIGEN_H
#define SYMMETRIC_EIGEN_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The eigenvalues of the `size` x `size` values of `matrix` into `values`, in no order. The rotations write over the
// matrix. 1, or 0 where the values off the diagonal do not go to zero, as they do for each finite matrix
int symmetric_eigen_values(double *matrix, unsigned int size, double *values);

// The eigenvalues of the matrix, in no order, and its eigenvectors with a length of 1 over it. Row `at` is the
// eigenvector of value `at`, and its sign says nothing. `spare` has room for `size` values. 1, or 0 where a value
// does not settle
int symmetric_eigen_vectors(double *matrix, unsigned int size, double *values, double *spare);

EMBED_END_DECLS
#endif
