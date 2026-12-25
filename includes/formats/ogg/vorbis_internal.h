// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// vorbis_internal.h: the setup and the blocks of a Vorbis stream, between ogg.c, vorbis_setup.c and vorbis_block.c. The
// names of the parts are those of the Vorbis I specification: codebook, floor, residue, mapping and mode
#ifndef VORBIS_INTERNAL_H
#define VORBIS_INTERNAL_H

#include "ogg.h"

// the bounds that the specification gives the parts of a setup
#define VORBIS_BOOKS 256u
#define VORBIS_FLOORS 64u
#define VORBIS_FLOOR_PLACES 65u
#define VORBIS_FLOOR_PARTS 31u
#define VORBIS_CLASSES 16u
#define VORBIS_RESIDUES 64u
#define VORBIS_RESIDUE_CLASSES 64u
#define VORBIS_PASSES 8u
#define VORBIS_MAPPINGS 64u
#define VORBIS_SUBMAPS 16u
#define VORBIS_COUPLES 256u
#define VORBIS_MODES 64u
// the samples of the largest block, and the lines of it
#define VORBIS_BLOCK 8192u
#define VORBIS_LINES (VORBIS_BLOCK / 2u)
// the bytes of a packet at most, and the bytes at 0 after it that a read of bits can reach
#define VORBIS_PACKET 262144u
#define VORBIS_PAST 16u
// the bits of a code that one look finds
#define VORBIS_FAST_BITS 9u
#define VORBIS_FAST (1u << VORBIS_FAST_BITS)
// no book, no code
#define VORBIS_NONE 0xffffffffu
#define VORBIS_BOOK_NONE 0xffffu

// the bits of a packet, low bit first: its bytes, the next bit and the bit after the last one
typedef struct
{
    const unsigned char *text;
    unsigned long long at;
    unsigned long long end;
} VorbisBits;

// one code of a codebook: its bits with the first one highest, and its entry with the count of its bits in the low 8
typedef struct
{
    unsigned int code;
    unsigned int entry;
} VorbisCode;

// A codebook. First come the values of a vector, the entries, and those with a code. Next is the bit of the packet
// where the lengths of its codes start. Then come the vectors: their form, their numbers, where those start in the
// packet, and what turns a number into a value. The tables come last: the codes in order, the look of the first bits,
// and the vector of each code
typedef struct
{
    unsigned int dimensions;
    unsigned int entries;
    unsigned int used;
    unsigned int ordered;
    unsigned int sparse;
    unsigned long long lengths_at;
    unsigned int lookup;
    unsigned int numbers;
    unsigned int number_bits;
    unsigned int sequence;
    unsigned long long numbers_at;
    float least;
    float step;
    VorbisCode *codes;
    unsigned int *fast;
    float *vectors;
} VorbisBook;

// A floor of type 1. Each of its parts has a class. A class has its places, the bits of the choice of a book, the book
// of the choice and the books. Then come the places of the curve, their order, and the two neighbors of each
typedef struct
{
    unsigned int parts;
    unsigned char part_class[VORBIS_FLOOR_PARTS];
    unsigned char class_places[VORBIS_CLASSES];
    unsigned char class_bits[VORBIS_CLASSES];
    unsigned char class_book[VORBIS_CLASSES];
    unsigned short books[VORBIS_CLASSES][8];
    unsigned int multiplier;
    unsigned int count;
    unsigned short place[VORBIS_FLOOR_PLACES];
    unsigned char order[VORBIS_FLOOR_PLACES];
    unsigned char below[VORBIS_FLOOR_PLACES];
    unsigned char above[VORBIS_FLOOR_PLACES];
} VorbisFloor;

// a residue: its form, the lines that it covers, the lines of a part, and the book of each class at each pass
typedef struct
{
    unsigned int form;
    unsigned int begin;
    unsigned int end;
    unsigned int part;
    unsigned int classes;
    unsigned int class_book;
    unsigned short books[VORBIS_RESIDUE_CLASSES][VORBIS_PASSES];
} VorbisResidue;

// a mapping: the submap of each channel, the floor and the residue of each submap, and the channels that couple
typedef struct
{
    unsigned int submaps;
    unsigned char submap[OGG_CHANNELS];
    unsigned char floors[VORBIS_SUBMAPS];
    unsigned char residues[VORBIS_SUBMAPS];
    unsigned int couples;
    unsigned char magnitude[VORBIS_COUPLES];
    unsigned char angle[VORBIS_COUPLES];
} VorbisMapping;

// a mode: 1 for a long block, and its mapping
typedef struct
{
    unsigned char is_long;
    unsigned char mapping;
} VorbisMode;

// The setup of a stream, from its first and third packets. `tables` is the bytes that vorbis_tables_made takes
typedef struct
{
    unsigned int rate;
    unsigned int channels;
    unsigned int block[2];
    unsigned int books;
    unsigned int floors;
    unsigned int residues;
    unsigned int mappings;
    unsigned int modes;
    unsigned long long tables;
    VorbisBook book[VORBIS_BOOKS];
    VorbisFloor floor[VORBIS_FLOORS];
    VorbisResidue residue[VORBIS_RESIDUES];
    VorbisMapping mapping[VORBIS_MAPPINGS];
    VorbisMode mode[VORBIS_MODES];
} VorbisSetup;

// The work of the blocks, in the tables. First come the slopes of the two windows, the turns of the transform and its
// two twists for each size. Next are the 256 steps of a floor, the lines of each channel, and the second half of the
// block before. Last are the samples of a block, the residue of coupled channels, the classes, and the places of the
// floors
typedef struct
{
    float slope[2][VORBIS_LINES];
    float turns[VORBIS_LINES / 2u][2];
    float before[2][VORBIS_LINES / 2u][2];
    float after[2][VORBIS_LINES / 2u][2];
    float steps[256];
    float lines[OGG_CHANNELS][VORBIS_LINES];
    float halves[OGG_CHANNELS][VORBIS_LINES];
    float block[VORBIS_BLOCK];
    float turned[VORBIS_LINES / 2u][2];
    float joined[OGG_CHANNELS * VORBIS_LINES];
    unsigned char classes[OGG_CHANNELS * VORBIS_LINES];
    int heights[OGG_CHANNELS][VORBIS_FLOOR_PLACES];
    unsigned char sounds[OGG_CHANNELS];
    unsigned int half;
} VorbisWork;

// The head of a block: its mode, its size, the sizes of the blocks that its two slopes meet, and the samples that it
// ends
typedef struct
{
    unsigned int mode;
    unsigned int size;
    unsigned int left;
    unsigned int right;
} VorbisHead;

// The next 57 bits of `bits`, low bit first. A bit past the last one is 0
static inline unsigned long long vorbis_peek(const VorbisBits *bits)
{
    const unsigned long long last = bits->end >> 3u;
    const unsigned long long byte = bits->at >> 3u;
    const unsigned char *const text = bits->text + ((byte < last) ? byte : last);
    const unsigned long long low = (unsigned long long)text[0] | ((unsigned long long)text[1] << 8u) |
                                   ((unsigned long long)text[2] << 16u) | ((unsigned long long)text[3] << 24u);
    const unsigned long long high = (unsigned long long)text[4] | ((unsigned long long)text[5] << 8u) |
                                    ((unsigned long long)text[6] << 16u) | ((unsigned long long)text[7] << 24u);
    return (low | (high << 32u)) >> (bits->at & 7u);
}

// the next `count` bits of `bits`, 32 at most
static inline unsigned int vorbis_taken(VorbisBits *bits, unsigned int count)
{
    // the mask leaves 32 bits at most
    const unsigned int value = (unsigned int)(vorbis_peek(bits) & ((1ULL << count) - 1ULL));
    bits->at += count;
    return value;
}

// the bits of `value` in the other order
static inline unsigned int vorbis_reversed(unsigned int value)
{
    unsigned int turned = ((value >> 1u) & 0x55555555u) | ((value & 0x55555555u) << 1u);
    turned = ((turned >> 2u) & 0x33333333u) | ((turned & 0x33333333u) << 2u);
    turned = ((turned >> 4u) & 0x0f0f0f0fu) | ((turned & 0x0f0f0f0fu) << 4u);
    turned = ((turned >> 8u) & 0x00ff00ffu) | ((turned & 0x00ff00ffu) << 8u);
    return (turned >> 16u) | (turned << 16u);
}

// the bits that the number `value` takes: 0 for 0, 1 for 1, 2 for 2 and 3, and so on
static inline unsigned int vorbis_width(unsigned int value)
{
    unsigned int width = 0u;
    for (; value != 0u; value >>= 1u)
    {
        width += 1u;
    }
    return width;
}

// the first packet of a stream into `setup`: OGG_READ, or OGG_NOT for one that the read does not take
unsigned int vorbis_begun(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup);
// The third packet of a stream into `setup`, with the bytes of its tables, and no table yet. VORBIS_PAST bytes at 0 are
// after the packet
unsigned int vorbis_setup_read(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup);
// The tables of the codebooks of `setup` made in the `setup->tables` bytes at `room`, from the same packet. The answer
// is OGG_READ, or OGG_NOT where the codes of a book do not fit in a tree
unsigned int vorbis_tables_made(const unsigned char *packet, unsigned int bytes, VorbisSetup *setup, void *room);

// the slopes, the turns and the steps of `work` made for the blocks of `setup`
void vorbis_work_begun(const VorbisSetup *setup, VorbisWork *work);
// the head of the block of the packet at `bits` into `head`: 1, or 0 for a packet with no block
int vorbis_head_read(const VorbisSetup *setup, VorbisBits *bits, VorbisHead *head);
// the samples that a block of `size` ends after a block of `before`, which is 0 for the first block
static inline unsigned int vorbis_samples_ended(unsigned int before, unsigned int size)
{
    return (before != 0u) ? ((before + size) / 4u) : 0u;
}
// The block of the packet at `bits` after its head `head`. The samples that it ends go into work->lines, for each
// channel, and the answer is their count
unsigned int vorbis_block_read(const VorbisSetup *setup, VorbisWork *work, VorbisBits *bits, const VorbisHead *head);

#endif
