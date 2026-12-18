// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// kcr.h: the crystal's type and its head, the words after the k-file head in their order
#ifndef KCR_H
#define KCR_H

#define KREP_TYPE_CRYSTAL "KCR\0"

#define KREP_CRYSTAL_HEAD_WORDS 15u

// The roots of the seal of a crystal in a shard: the sample root and the stream root. These are the first two roots of
// the seal (EngineSealRoot). A crystal file of its own holds all four (ENGINE_SEAL_ROOTS)
#define KREP_CRYSTAL_SHARD_ROOTS 2u

// The bits of one chunk of the stream, the span that the seal hashes as one leaf. The last chunk is shorter. Chunk k
// starts at bit k times this. The crystal thus holds no offset of a chunk, and its reader gives each one again
#define KREP_CRYSTAL_CHUNK_BITS 32768ULL

// The crystal holds the samples alone. What rebuilds the parent's file around them is its construction set (kcs.h), a
// file of its own beside it. The leaves word counts the parent's members that the construction set rebuilds, 0 where
// the crystal has none. The seal's side and members roots are the construction set's, and the sample root seals them.
// A construction set thus verifies against its crystal, and the crystal's samples verify without it.
//
// The head holds no word that the others give. The bits give the count of chunks, and the extent gives the count of
// the seal's lane nodes. Each word is a length of 7 bits a byte. A mask goes first: it sets bit k where word k differs
// from the base's word k. The words that differ follow in their order.
//
// A crystal file's base is all 0. A shard's first crystal also takes a base of all 0, and each later crystal takes
// the first one's head. The words that each crystal of a shard repeats thus take no byte
typedef enum
{
    KREP_HEAD_EXTENT = 0,
    KREP_HEAD_BITS = 4,
    KREP_HEAD_LANE_OFFSET = 5,
    KREP_HEAD_LEAVES = 6,
    KREP_HEAD_PARENT = 7,
    KREP_HEAD_PARENT_ELEMENT = 8,
    KREP_HEAD_PARENT_AXES = 9,
    KREP_HEAD_PARENT_CHANNELS = 10,
    KREP_HEAD_PARENT_CHANNEL = 11,
    KREP_HEAD_BASIS = 12,
    KREP_HEAD_RANKS = 13,
    KREP_HEAD_RANK_BITS = 14
} KrepCrystalHead;

// The ranks words. A wide element of few distinct values codes far smaller as its rank among them than as its words.
// A TESS frame of 32-bit samples takes 3,889,546 bytes so, and 7,712,143 as its words (the ledger).
//
// The ranks word is 0 where the stream codes the lanes. Otherwise it counts the element's distinct values, at most
// KREP_RANKS_MOST. The stream then codes the rank of each element as one plane, in its first rank-bits bits. The table
// of the distinct values follows from the next 32-bit limb, as kcr's own code (entry_listing.c). The lanes stay the
// element's words in each case. The seal thus holds the same lanes in either form
#define KREP_RANKS_MOST 65536ULL

// The bytes of a head at most: the mask and each word in 10 bytes. A reader of one crystal in a shard reads this
// much of the first crystal for its base
#define KREP_CRYSTAL_HEAD_BYTES_MAX (10u * (KREP_CRYSTAL_HEAD_WORDS + 1u))

// The basis word: 0 where the stream codes the lanes, lifted. Otherwise its low byte names a rule of tower_level.h, and
// its high 32 bits the crystal of the same shard that the rule reads. The stream then codes the lanes less the rule's
// level of that crystal's lanes, as one band with no floor. The seal holds the lanes in each case
#define KREP_BASIS_RULE(word) ((unsigned int)((word) & 0xFFULL))
#define KREP_BASIS_CRYSTAL(word) ((unsigned long long)((word) >> 32u))
#define KREP_BASIS(rule, crystal) ((unsigned long long)(rule) | ((unsigned long long)(crystal) << 32u))

// The form of the stream, in bits 8 to 15 of the basis word. A crystal of a rule takes the tower form alone. The
// encode codes the lanes in each form and keeps the least. Thus no crystal passes its lanes' bytes and its head
#define KREP_BASIS_FORM(word) ((unsigned int)(((word) >> 8u) & 0xFFULL))
#define KREP_BASIS_FORMED(word, form) (((word) & ~0xFF00ULL) | ((unsigned long long)(form) << 8u))
typedef enum
{
    // the tower lifts the lanes, and kcr codes the coefficients
    KREP_FORM_TOWER = 0,
    // kcr codes the lanes with no floor lifted
    KREP_FORM_FLAT = 1,
    // the byte coder of kcr codes the lanes' bytes, two a lane, the low byte first, in blocks (compression.h)
    KREP_FORM_BYTES = 2,
    // the stream holds the lanes' bytes, two a lane, the low byte first
    KREP_FORM_RAW = 3,
    KREP_FORM_LAST = 3
} KrepCrystalForm;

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
