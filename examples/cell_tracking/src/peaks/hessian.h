// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
#ifndef HESSIAN_H
#define HESSIAN_H

#include "../../../../src/cu/engine/engine_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

#define HESSIAN_ERROR (-1L)

// the six second differences at a point, in this order: zz, yy, xx, zy, zx, yx. A pure one is R(+1) + R(-1) - 2R(0)
// along its axis; a mixed one is the numerator R(++) - R(+-) - R(-+) + R(--), with no division by 4
#define HESSIAN_ENTRIES 6u

// the faces that cut a point's 26-neighborhood, one bit each: the point lies on that face's plane
#define HESSIAN_FACE_Z_LOW 0x01u
#define HESSIAN_FACE_Z_HIGH 0x02u
#define HESSIAN_FACE_Y_LOW 0x04u
#define HESSIAN_FACE_Y_HIGH 0x08u
#define HESSIAN_FACE_X_LOW 0x10u
#define HESSIAN_FACE_X_HIGH 0x20u

    // The device defines a difference where no face of an axis that it reads cuts the point's neighborhood. It writes
    // each other difference as zero limbs, and the point's faces specify which ones they are
    typedef struct
    {
        const unsigned int *device_residual;
        unsigned int depth;
        unsigned int height;
        unsigned int width;
        unsigned int limbs;
        unsigned int count;
        const unsigned int *voxels;
        unsigned int *faces;
        unsigned int *differences;
    } HessianRequest;

    // each difference is limbs + 1 limbs wide, two's complement; `differences` contains count * HESSIAN_ENTRIES of
    // them, point-major, then entry, then limb. Returns the count, or HESSIAN_ERROR
    long hessian_find(const HessianRequest *request);

    // the device bytes that `count` points take with a residual of `limbs` limbs
    unsigned long long hessian_bytes(unsigned long long count, unsigned int limbs);

    // The cells of hessian_bytes, taken once for `count` points. hessian_find takes them at its own count where they
    // hold fewer. A job of several frames calls this first, with its most points. 1, or 0 where the pool refuses them
    int hessian_points_taken(unsigned long long count, unsigned int limbs);

    // gives back the cells that hessian_find keeps between calls
    void hessian_release(void);

#ifdef __cplusplus
}
#endif

#endif
