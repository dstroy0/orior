// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// noise_detector_static.h: the static voxels of a volume, in C. The noise detector's passes on the device and
// exact_counts on the host share the one mask
#ifndef NOISE_DETECTOR_STATIC_H
#define NOISE_DETECTOR_STATIC_H

#ifdef __cplusplus
extern "C"
{
#endif

// the top of the lane. The program clamped a value past it to it
#define NOISE_LANE_TOP 65535u

#define NOISE_VALUES 65536u

    // Marks the static voxels of `volume`, `frames` frames of `voxels` voxels each, into `mask`, 1 a static voxel.
    // They change, and they never touch either end of the lane. Where `quiet` is 1, the mean square of their frame
    // differences is at max 4 times their mean plus 32. Of those, the call marks the dimmest quarter by their mean over
    // the frames, rounded down. `ceiling` gets the highest mean that it keeps.
    //
    // The work takes cells for the owner at `place`. 1, or 0 where the volume has no frame, the pool cannot hold the
    // work, or `quiet` is 1 past 65536 frames
    int noise_static_mask(const unsigned short *volume, unsigned long long frames, unsigned long long voxels,
                          unsigned int quiet, unsigned char *mask, unsigned long long *ceiling, unsigned int place);

#ifdef __cplusplus
}
#endif

#endif
