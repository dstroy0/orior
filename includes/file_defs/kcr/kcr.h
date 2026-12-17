// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr.h: the crystal's type and its head, the words after the k-file head in their order
#ifndef KCR_H
#define KCR_H

#define KREP_TYPE_CRYSTAL "KCR\0"

#define KREP_CRYSTAL_HEAD_WORDS 14u

// The roots of the seal of a crystal in a shard: the sample root and the stream root. These are the first two roots of
// the seal (EngineSealRoot). A crystal file of its own holds all four (ENGINE_SEAL_ROOTS)
#define KREP_CRYSTAL_SHARD_ROOTS 2u

// The bits of one chunk of the stream, the span that the seal hashes as one leaf. The last chunk is shorter. Chunk k
// starts at bit k times this. The crystal thus holds no offset of a chunk, and its reader gives each one again
#define KREP_CRYSTAL_CHUNK_BITS 32768ULL

// The crystal holds the samples alone. What rebuilds the parent's file around them is its construction set (kcs.h), a
// file of its own beside it. The leaves word counts the parent's members that the construction set rebuilds, 0 where
// the crystal has none. The seal's side and members roots are the construction set's, and the sample root seals them.
// A construction set thus verifies against its crystal, and the crystal's samples verify without it
typedef enum
{
    KREP_HEAD_EXTENT = 0,
    KREP_HEAD_CHUNKS = 4,
    KREP_HEAD_BITS = 5,
    KREP_HEAD_LANE_OFFSET = 6,
    KREP_HEAD_LEAVES = 7,
    KREP_HEAD_LANE_NODES = 8,
    KREP_HEAD_PARENT = 9,
    KREP_HEAD_PARENT_ELEMENT = 10,
    KREP_HEAD_PARENT_AXES = 11,
    KREP_HEAD_PARENT_CHANNELS = 12,
    KREP_HEAD_PARENT_CHANNEL = 13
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

// The parent's element word: its bytes in the low byte and its type above them, 0 unsigned, 1 signed and 2 float, as
// the engine's EngineElementType counts them. The lanes widen and offset an element of a byte or two. They spread a
// wider one over planes of 16-bit words along t, the most significant first. A bridge needs the word to undo it
#define KREP_PARENT_ELEMENT_BYTES(word) ((unsigned int)((word) & 0xFFULL))
#define KREP_PARENT_ELEMENT_TYPE(word) ((unsigned int)(((word) >> 8u) & 0xFFULL))
#define KREP_PARENT_ELEMENT(bytes, type) ((unsigned long long)(bytes) | ((unsigned long long)(type) << 8u))

// The parent's axes word holds the letter of each of its axes in its own order, the first in the low byte, at most 8.
// Its rank is the count of letters. The channels word holds the size of its c axis, 1 where it has none. The channel
// word names the channel of the lanes
#define KREP_PARENT_AXES_MAX 8u

#endif
