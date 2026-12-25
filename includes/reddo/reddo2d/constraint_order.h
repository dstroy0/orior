// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// constraint_order.h: the order in which the constraints of a skeleton apply. The pose applies them in this order, the
// tree shows them in it, and the edits change it. All of them use the calls here
#ifndef REDDO2D_CONSTRAINT_ORDER_H
#define REDDO2D_CONSTRAINT_ORDER_H
#include "skeleton.h"

// The constraint at each place into `order_out`: by `order`, then by the place in the file. `order_out` has room for
// REDDO2D_CONSTRAINTS
void constraint_order_read(const Reddo2dSkeleton *skeleton, unsigned int *order_out);
// The order that Reset gives. A constraint goes after each one that moves its target, or a bone over one of its bones.
// Constraints with no such tie keep their order
void constraint_order_settled(const Reddo2dSkeleton *skeleton, unsigned int *order_out);
// The order that Reset gives to the constraints of the folder `folder`, a path with its last slash. They share the
// places that they have now, and each other constraint keeps its place
void constraint_order_foldered(const Reddo2dSkeleton *skeleton, const char *folder, unsigned int *order_out);
// The constraint `moved` put before the constraint `before` in the `count` ones of `order`, at the end for one that is
// not there. 1, or 0 where `order` does not hold `moved`
int constraint_order_moved(unsigned int *order, unsigned int count, unsigned int moved, unsigned int before);

#endif
