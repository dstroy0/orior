// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// clustering.h: items joined by their distances, the two closest groups first, until one group stays.
//
// The distance of two groups is the mean of the distances between their members. The order of the joins is the tree,
// and the distances are its heights. Any matrix of distances gives a tree. The cophenetic correlation says whether the
// heights follow the distances that the tree came from. A low one says that the tree puts in a structure of its own
#ifndef CLUSTERING_H
#define CLUSTERING_H
#include "embed_compiler_directives.h"

EMBED_BEGIN_DECLS

// The most items of one tree
#define CLUSTERING_MOST 64u

// A join: its height, and the members of the left group and then those of the right. `left` and `right` are the joins
// that made the two groups, or CLUSTERING_ITEM where a group is one item
#define CLUSTERING_ITEM 0xFFFFFFFFu
typedef struct
{
    double height;
    unsigned int members[CLUSTERING_MOST];
    unsigned int left_count;
    unsigned int count;
    unsigned int left;
    unsigned int right;
} ClusteringJoin;

// The joins of `count` items by the `count` x `count` distances of `apart`, `count` - 1 of them in their order. Where
// two pairs are as close, the pair that comes first joins. 1, or 0 where the items pass CLUSTERING_MOST
int clustering_joined(const double *apart, unsigned int count, ClusteringJoin *joins);

// the correlation of the distances with the heights of the joins that first put each pair in one group
double clustering_cophenetic(const double *apart, unsigned int count, const ClusteringJoin *joins);

// Each of `width` columns of `values`, a row for each of `count` items, less its mean and over its deviation. A column
// with no deviation goes over 1. Without that, the column of the largest numbers decides every distance
void clustering_standardized(double *values, unsigned int count, unsigned int width);

EMBED_END_DECLS
#endif
