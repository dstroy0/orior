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
// `lines`. `names` has the chain of each of them, EMBED_NULL where they are the slots of `skeleton`
void draw_order_put(const Reddo2dSkeleton *skeleton, const unsigned int *order, const char *const *names,
                    unsigned int count, VerbaLinea *out, unsigned int *lines);
// 1 where `order` holds each of the `slots` slots once
int draw_order_whole(const unsigned int *order, unsigned int slots);

// The slots of a folder in the order of their key `key`: the first of them, then the set of them, from the slots that
// `name` lists. 1, or 0 where `name` lists a `slot` twice
int draw_order_folder_made(Reddo2dKey *key);
// The order of the folders of two keys: the larger one first, then by their slots, and 0 where they have the same
// slots. Thus the pose puts a folder in a folder on after the outer one. A renumber of the slots that keeps their order
// keeps this order too
int draw_order_folder_order(const Reddo2dKey *one, const Reddo2dKey *other);
// The slots of the folder of `key` put into the draw order `order` of `slots` slots. They take the places that they
// have now, in the order of the key, and each other `slot` stays
void draw_order_folder_put(const Reddo2dKey *key, unsigned int slots, unsigned int *order);
// The `draworder` statement of the `count` slots at `order` onto `out`, as one line. `names` has the chain of each
// `slot`, and a `slot` whose chain is EMBED_NULL stays out
void draw_order_folder_written(const unsigned char *order, unsigned int count, const char *const *names,
                               VerbaLinea *out);

#endif
