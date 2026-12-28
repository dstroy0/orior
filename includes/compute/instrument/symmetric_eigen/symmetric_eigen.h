// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// symmetric_eigen.h: the eigenvalues of a symmetric matrix of real numbers, by the rotations of Jacobi (1846)
#ifndef SYMMETRIC_EIGEN_H
#define SYMMETRIC_EIGEN_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The eigenvalues of the `size` x `size` values of `matrix` into `values`, in no order. The rotations write over the
// matrix. 1, or 0 where the values off the diagonal do not go to zero, as they do for each finite matrix
int symmetric_eigen_values(double *matrix, unsigned int size, double *values);

EMBED_END_DECLS
#endif
