// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr.h: the crystal's type and its head, the words after the k-file head in their order
#ifndef KCR_H
#define KCR_H

#define KREP_TYPE_CRYSTAL "KCR\0"

#define KREP_CRYSTAL_HEAD_WORDS 17u

typedef enum
{
    KREP_HEAD_EXTENT = 0,
    KREP_HEAD_CHUNKS = 4,
    KREP_HEAD_BITS = 5,
    KREP_HEAD_LANE_OFFSET = 6,
    KREP_HEAD_LEAVES = 7,
    KREP_HEAD_SIDE_BYTES = 8,
    KREP_HEAD_PACKED_BYTES = 9,
    KREP_HEAD_NAMES_BYTES = 10,
    KREP_HEAD_LANE_NODES = 11,
    KREP_HEAD_PARENT = 12,
    KREP_HEAD_PARENT_ELEMENT = 13,
    KREP_HEAD_PARENT_AXES = 14,
    KREP_HEAD_PARENT_CHANNELS = 15,
    KREP_HEAD_PARENT_CHANNEL = 16
} KrepCrystalHead;

// The format of the file that the crystal came from. A bridge writes that file again from the crystal, byte for byte.
// The crystal thus names it. Every crystal comes from a file, and 0 names no format
typedef enum
{
    KREP_PARENT_ZARR = 1,
    KREP_PARENT_TIFF = 2,
    KREP_PARENT_HDF5 = 3,
    KREP_PARENT_NPY = 4,
    KREP_PARENT_NRRD = 5,
    KREP_PARENT_NIFTI = 6,
    KREP_PARENT_STACK = 7,
    KREP_PARENT_DICOM = 8,
    KREP_PARENT_PARQUET = 9,
    KREP_PARENT_FITS = 10,
    KREP_PARENT_LAST = 10
} KrepParent;

// The parent's element word: its bytes in the low byte and its type above them, 0 unsigned and 1 signed, as the
// engine's EngineElementType counts them. The lanes widen and offset the elements, and a bridge needs both to undo it
#define KREP_PARENT_ELEMENT_BYTES(word) ((unsigned int)((word) & 0xFFULL))
#define KREP_PARENT_ELEMENT_TYPE(word) ((unsigned int)(((word) >> 8u) & 0xFFULL))
#define KREP_PARENT_ELEMENT(bytes, type) ((unsigned long long)(bytes) | ((unsigned long long)(type) << 8u))

// The parent's axes word holds the letter of each of its axes in its own order, the first in the low byte, at most 8.
// Its rank is the count of letters. The channels word holds the size of its c axis, 1 where it has none. The channel
// word names the channel of the lanes
#define KREP_PARENT_AXES_MAX 8u

#endif
