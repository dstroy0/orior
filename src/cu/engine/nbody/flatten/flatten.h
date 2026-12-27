// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef FLATTEN_H
#define FLATTEN_H

#include "../max_tree/max_tree.h"

// the orders of one sample, as those of EngineResidualRequest: every background order even, and a smooth order odd or
// even. Then the length of the comb on each axis, 0 or 1 where there is none
typedef struct
{
    unsigned int smooth[ENGINE_AXES];
    unsigned int background[ENGINE_AXES];
    unsigned int comb[ENGINE_AXES];
} FlattenOrders;

// `orders` gives each of the `count` samples its own orders. Where it is EMBED_NULL, every sample takes `smooth_orders`
// and `background_orders`.
typedef struct
{
    const char *set;
    char *const *names;
    unsigned int count;
    unsigned int smooth_orders[ENGINE_AXES];
    unsigned int background_orders[ENGINE_AXES];
    const FlattenOrders *orders;
    EngineError *error;
    // The bodies of a frame that the max tree's room holds, taken once before the frames run. 0 holds one body at each
    // voxel of the largest view, which every frame fits. The call refuses a frame that counts more than a smaller room
    unsigned long long body_room;
} FlattenSetRequest;

int flatten_set(const FlattenSetRequest *request);

// The device bytes that flatten_set holds at max for the request. They are the load of its largest lattice, and the
// residual and the max tree of its largest view with the room of its bodies. They are also the magnitudes of a frame
// that fills that room. The call reads the heads of the samples. 0 where a head or the orders do not read, with
// request->error set
unsigned long long flatten_set_bytes(const FlattenSetRequest *request);

// A flattened set. `orders` holds the orders of each sample. `offset_halves` holds the residual place of each sample
// for each axis in half voxels, three for each sample, as engine_residual gives it. That is -1 on an axis whose smooth
// order and the `n - 1` of its comb sum to an odd number, and 0 on the others. The sums of a body sit on the residual
// grid of its own sample.
typedef struct
{
    MaxTreeLayout layout;
    unsigned int samples;
    char **names;
    FlattenOrders *orders;
    int *offset_halves;
    unsigned long long bodies;
    unsigned int *magnitudes;
} FlattenResident;

int flatten_read(const char *set, FlattenResident *resident, EngineError *error);

void flatten_release(FlattenResident *resident);

#endif
