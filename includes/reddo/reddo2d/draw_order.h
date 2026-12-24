// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// draw_order.h: the draw order of the slots at a key, as DrawOrderTimeline of Spine has it. A key moves some of the
// slots from their place in the setup pose, and each other `slot` keeps its order among the rest. The pose makes the
// order of the moves, and the Dopesheet makes the moves of an order. Both use the two calls here
#ifndef REDDO2D_DRAW_ORDER_H
#define REDDO2D_DRAW_ORDER_H
#include "skeleton.h"
#include "statement.h"

// the place of a `slot` that no key moves
#define DRAW_ORDER_UNMOVED (-1LL)

// The order of `slots` slots into `order_out`, the `slot` at each place. `places` has the place that a key gives each
// `slot`, or DRAW_ORDER_UNMOVED. The other slots fill the places left, in their order. So does a `slot` with the
// place of another one, or with a place past the last
void draw_order_made(const long long *places, unsigned int slots, unsigned int *order_out);
// The least slots that a key moves for the order `order` of `slots` slots. `places_out` takes the place of each moved
// `slot`, and DRAW_ORDER_UNMOVED for each other one. The answer is the count of the moved slots
unsigned int draw_order_moves(const unsigned int *order, unsigned int slots, long long *places_out);
// The `draworder` statements that give the order `order` of `count` slots onto `out`, and the count of their lines into
// `lines`. `slots` has the place of each of them in the table of `skeleton`, NULL where the places are the same
void draw_order_put(const Reddo2dSkeleton *skeleton, const unsigned int *order, const unsigned int *slots,
                    unsigned int count, VerbaLinea *out, unsigned int *lines);
// 1 where `order` holds each of the `slots` slots once
int draw_order_whole(const unsigned int *order, unsigned int slots);

#endif
