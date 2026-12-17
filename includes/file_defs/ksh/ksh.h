// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// ksh.h: the shard's type and its head. A shard is a container. Its format word, first after the k-file's head, tells a
// flattened set of samples from a shard of a parent's crystals. Each reader refuses the other's format
#ifndef KSH_H
#define KSH_H

#define KREP_TYPE_SHARD "KSH\0"

// The flattened file's format word, first in its head. Format 3 records each sample's orders after its name, the
// smooth, the background and the comb, and a file of any other format errors on read.
#define FLATTEN_FORMAT 3u

#define FLATTEN_HEAD_LIMBS 5u

// A shard of one parent's crystals. A parent of many images keeps each image as a lattice of its own. A lift across
// two images of other scenes costs bytes and gains none. The shard holds a crystal for each image in the
// parent's order, then the parent's construction set. A start tag, the part's kind and its bytes, opens each part.
//
// An image over the ingest's memory budget goes as a grid of square tiles, a crystal for each tile in row order. A
// tile of one value throughout has no crystal: the construction set's grid record holds its value (fits.h,
// tiff.h).
//
// An end tag stops the shard. The writer thus puts each part on the disk as it comes, and holds one part at a time.
// The head names the parent's format after the format word. A grid whose tiles are all constant has no crystal,
// and the head alone then tells the bridge which format to write.
//
// The seal of a crystal in a shard holds its sample root and its stream root alone (KREP_CRYSTAL_SHARD_ROOTS). The
// side root and the members root are the roots of the shard's one construction set. A reader computes them from the
// last part before it checks the sample root, which seals them. Thus the shard holds no copy of them
#define KSH_FORMAT_PARTS 6u

// the limbs of the head after the k-file's: the format word and the parent's format (KrepParent)
#define KSH_HEAD_LIMBS 2u

// the kinds of a shard's parts, and the end tag's kind
#define KSH_PART_END 0u
#define KSH_PART_CRYSTAL 1u
#define KSH_PART_CONSTRUCTION 2u

// the words of a tag: the part's kind and its bytes, 0 in the end tag
#define KSH_TAG_WORDS 2u

#endif
