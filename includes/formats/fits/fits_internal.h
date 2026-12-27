// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the FITS pieces share: the cards of a header, a unit, the bytes a walk reads, and the calls between the
// pieces. The units walk and the plain image read are in fits.c. The tile-compressed image (FITS Standard 4.0,
// Sect. 10.1) reads and writes in fits_tiles.c
#ifndef FITS_INTERNAL_H
#define FITS_INTERNAL_H

#include "../../codecs/zip/zip.h"
#include "../../platform/platform.h"
#include "endian/endian.h"
#include "fits.h"
#include "memoria_operor/memoria_operor.h"

#define FITS_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_FITS, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

// Every structure is whole blocks of 2880 bytes, and a header block is 36 records of 80 (Sect. 3.1, 3.3.1)
#define FITS_BLOCK 2880ULL
#define FITS_CARD 80u
#define FITS_CARDS 36u
// NAXIS is at most 999 (Sect. 4.4.1)
#define FITS_AXES_MAX 999LL
#define FITS_BYTES_LIMIT 9223372036854775807ULL
// the columns of a binary table the reader keeps; a tile-compressed image names at most seven (Sect. 10.1.3)
#define FITS_COLUMNS_MAX 16u
// the ZNAMEn and ZVALn pairs kept, more than any algorithm names (Sect. 10.4)
#define FITS_ZVALS 4u

// the algorithm of a tile-compressed image, ZCMPTYPE (Table 36)
typedef enum
{
    FITS_CODEC_NONE = 0,
    FITS_CODEC_RICE = 1,
    FITS_CODEC_GZIP = 2,
    FITS_CODEC_GZIP_SHUFFLED = 3,
    FITS_CODEC_PLIO = 4,
    FITS_CODEC_HCOMPRESS = 5,
    FITS_CODEC_UNCOMPRESSED = 6,
    FITS_CODEC_OTHER = 7
} FitsCodec;

// the reserved columns of a tile-compressed image, by TTYPEn (Sect. 10.1.3)
typedef enum
{
    FITS_COLUMN_OTHER = 0,
    FITS_COLUMN_COMPRESSED = 1,
    FITS_COLUMN_GZIP = 2,
    FITS_COLUMN_UNCOMPRESSED = 3,
    FITS_COLUMN_SCALE = 4,
    FITS_COLUMN_ZERO = 5,
    FITS_COLUMN_BLANK = 6,
    FITS_COLUMN_MASK = 7
} FitsColumnName;

// the ZNAMEn of an algorithm's parameter (Table 37, Sect. 10.4.4)
typedef enum
{
    FITS_ZNAME_NONE = 0,
    FITS_ZNAME_BLOCKSIZE = 1,
    FITS_ZNAME_BYTEPIX = 2,
    FITS_ZNAME_SCALE = 3,
    FITS_ZNAME_SMOOTH = 4,
    FITS_ZNAME_OTHER = 5
} FitsZname;

// one column of a binary table from its TFORMn: the repeat count, the type letter, its bytes in a row and its start.
// The `descriptor` is 4 for a P column and 8 for a Q, the bytes of each heap integer (Sect. 7.3.5). It
// is 0 for any other column
typedef struct
{
    unsigned int has_form;
    unsigned long long repeat;
    char type;
    unsigned int descriptor;
    unsigned long long bytes;
    unsigned long long at;
    unsigned int name;
    // the type letter and bytes of each element of the array a P or Q column points to
    char array_type;
    unsigned long long array_bytes;
} FitsColumn;

// What a header says, gathered card by card until END
typedef struct
{
    unsigned int primary;
    unsigned int image;
    unsigned int table;
    unsigned int groups;
    unsigned int has_bitpix;
    unsigned int has_naxis;
    unsigned int has_pcount;
    unsigned int has_gcount;
    unsigned int scaled;
    long long bitpix;
    long long naxis;
    long long axes_seen;
    long long pcount;
    long long gcount;
    long long zero;
    long long scale;
    unsigned long long first_size;
    unsigned long long rest;
    unsigned int overflow;
    unsigned long long sizes[ENGINE_ARRAY_RANK];
    // a binary table's columns and heap (Sect. 7.3)
    unsigned int has_tfields;
    long long tfields;
    unsigned int has_theap;
    long long theap;
    unsigned int columns_over;
    FitsColumn columns[FITS_COLUMNS_MAX];
    // a tile-compressed image's keywords (Sect. 10.1.1, 10.1.2)
    unsigned int zimage;
    unsigned int has_zbitpix;
    long long zbitpix;
    unsigned int has_znaxis;
    long long znaxis;
    long long zaxes_seen;
    unsigned long long zsizes[ENGINE_ARRAY_RANK];
    unsigned long long ztile[ENGINE_ARRAY_RANK];
    unsigned int ztile_bad;
    unsigned int codec;
    unsigned int zname[FITS_ZVALS];
    long long zval[FITS_ZVALS];
    unsigned int zval_whole[FITS_ZVALS];
} FitsCards;

typedef struct
{
    // where the unit's header starts
    unsigned long long at;
    unsigned long long data_at;
    unsigned long long data_bytes;
    unsigned long long next_at;
    FitsCards cards;
} FitsUnit;

// The form a unit takes as a lattice. An image is its elements, a tile-compressed image the elements its tiles
// give. Random groups are rows of one group each, the parameters first. A table, or any other unit of data, is rows
// of bytes, its heap left in the side bytes. A unit of no data is its header, rows of 80 bytes. Every unit of a
// file that reads thus has a form, and a reader's own choice prefers an image, then data, then a header
typedef enum
{
    FITS_FORM_NONE = 0,
    FITS_FORM_IMAGE = 1,
    FITS_FORM_TILED = 2,
    FITS_FORM_GROUPS = 3,
    FITS_FORM_TABLE = 4,
    FITS_FORM_HEADER = 5
} FitsForm;

// The bytes the walk reads: a file through the ingest's tools, or a file rebuilt in memory, which the bridge parses.
// The memory holds `memory_bytes` of the file's bytes from `base`. The bridge rebuilds one image's span at a time.
// The walk thus reads a window of the file and never past it
typedef struct
{
    const EngineIngestTools *tools;
    const char *path;
    const unsigned char *memory;
    unsigned long long length;
    unsigned long long base;
    unsigned long long memory_bytes;
} FitsSource;

unsigned int fits_multiply(unsigned long long left, unsigned long long right, unsigned long long *product);

unsigned int fits_fetch(const FitsSource *source, unsigned long long offset, unsigned long long bytes,
                        unsigned char *out);

unsigned int fits_unit(const FitsSource *source, unsigned long long at, FitsUnit *unit);

// the element of an image of `bitpix` under the unit's BZERO and BSCALE, with the bit each element flips
unsigned int fits_element(const FitsCards *cards, long long bitpix, EngineArrayExtent *extent, unsigned int *flip);

// elements turned between the file's words and the engine's, `to_file` 1 toward the file
void fits_turn(unsigned char *bytes, unsigned long long total, unsigned int element_bytes, unsigned int flip,
               unsigned int to_file);

// The side bytes' cells taken for `leaves` leaves and `bytes` of them. The first leaf carries the file's name and
// the others none, since every leaf is a unit of that file. 0 with the error set where a cell fails
unsigned int fits_side_taken(const FitsSource *source, unsigned long long bytes, unsigned long long leaves,
                             EngineSideBytes *side, EngineError *error);

void fits_side_release(EngineSideBytes *side);

// a run of the file's bytes that the lattice gives back, which the side bytes leave out
typedef struct
{
    unsigned long long offset;
    unsigned long long bytes;
} FitsRegion;

// 1 where the unit is a tile-compressed image whose keywords the reader takes (fits_tiles.c)
unsigned int fits_tiled(const FitsUnit *unit);

// the rows of a tile-compressed unit's table, one a tile, or 0 where the unit is not one the reader takes
unsigned long long fits_tiled_rows(const FitsUnit *unit);

// the tile-compressed image's extent: its ZNAXISn in C order and its element from ZBITPIX
unsigned int fits_tiled_extent(const FitsUnit *unit, EngineArrayExtent *extent, unsigned int *flip);

// The whole image of a tile-compressed unit into `out`, little-endian elements in C order. Where `kinds` is not
// EMBED_NULL it takes a byte per tile, how each comes back. `holes` takes the bytes of the kind 0 tiles in file order,
// `count` of them. Both have room for the unit's rows. Gives the image's bytes, or -1 with the error set
long long fits_tiled_decoded(const FitsSource *source, const FitsUnit *unit, const EngineArrayExtent *extent,
                             unsigned int flip, unsigned char *out, unsigned long long capacity, unsigned char *kinds,
                             FitsRegion *holes, unsigned long long *count, EngineError *error);

// The data of a tile-compressed unit written again into `out` from the elements, the tiles' record and the side
// bytes' file less the holes, `literal`. `out` holds the file's bytes from `base` to `end`, a window the bridge
// writes one image at a time. `*file_at` stands at the unit's data and `*literal_at` at the bytes that follow there;
// both move past the last tile the coder writes. 1, or 0 with the error set
unsigned int fits_tiled_written(const unsigned char *kinds, const FitsUnit *unit, const EngineArrayExtent *extent,
                                unsigned int flip, const unsigned char *pixels, unsigned long long pixel_bytes,
                                unsigned char *out, unsigned long long base, unsigned long long end,
                                const unsigned char *literal, unsigned long long literal_bytes,
                                unsigned long long *file_at, unsigned long long *literal_at, EngineError *error);

#endif
