// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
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

// a pair of values has the level bin of its sum shifted down 4, its mean in bins of 8 lane units. The last bin contains
// every mean from 1024 up
#define NOISE_LEVEL_BIN_SHIFT 4u

#define NOISE_LEVEL_BINS 129u

// the lane units of a level bin
#define NOISE_LEVEL_GRAIN (1u << (NOISE_LEVEL_BIN_SHIFT - 1u))

    // What the detector reads by, which the caller takes from its camera and its data. A voxel is quiet where the mean
    // square of its frame differences is at max `quiet_slope` times its mean plus `quiet_floor`. The static voxels are
    // the dimmest 1 / `static_share` of the voxels that pass.
    //
    // A reading pools the levels from `level_least` to below `level_past`, in lane units. Each of the two is a whole
    // number of level bins
    typedef struct
    {
        unsigned long long quiet_slope;
        unsigned long long quiet_floor;
        unsigned long long static_share;
        unsigned int level_least;
        unsigned int level_past;
    } NoiseSettings;

    // 1 where the settings have a share and a range of whole bins, else 0
    int noise_settings_valid(const NoiseSettings *settings);

    // Marks the static voxels of `volume`, `frames` frames of `voxels` voxels each, into `mask`, 1 a static voxel.
    // They change, and they never touch either end of the lane. Where `quiet` is 1, each is quiet by the settings. Of
    // those, the call marks the dimmest share of the settings by their mean over
    // the frames, rounded down. `ceiling` gets the highest mean that it keeps.
    //
    // The work takes cells for the owner at `place`. 1, or 0 where the volume has no frame, the pool cannot hold the
    // work, or `quiet` is 1 past 65536 frames
    int noise_static_mask(const unsigned short *volume, unsigned long long frames, unsigned long long voxels,
                          const NoiseSettings *settings, unsigned int quiet, unsigned char *mask,
                          unsigned long long *ceiling, unsigned int place);

#ifdef __cplusplus
}
#endif

#endif
