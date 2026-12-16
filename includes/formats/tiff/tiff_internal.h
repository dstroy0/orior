// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// What the tiff_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef TIFF_INTERNAL_H
#define TIFF_INTERNAL_H

#include "../../codecs/ljpeg/ljpeg.h"
#include "tiff.h"

#define TIFF_LEADING_AXES 3u
#define TIFF_TAG_SUB_IFDS 330ULL
#define TIFF_TAG_DNG_VERSION 50706ULL
#define TIFF_SUB_IFDS_MAX 64ULL
// The recipe of a lossless JPEG chunk holds the bytes outside its entropy-coded segments and a few codes. It thus
// fits in twice the chunk and a margin for its tables (ljpeg.h)
#define TIFF_RECIPE_MARGIN 4096ULL
#define TIFF_ENTRIES_MAX 65535ULL
#define TIFF_TILE_SAMPLES_MAX 16777216ULL
#define TIFF_LZW_CODES 4096u
#define TIFF_LZW_CLEAR 256u
#define TIFF_LZW_END 257u
#define TIFF_LZW_FIRST 258u
#define TIFF_LZW_WIDTH_FIRST 9u
#define TIFF_LZW_WIDTH_LAST 12u

typedef enum
{
    TIFF_TAG_WIDTH = 0,
    TIFF_TAG_LENGTH = 1,
    TIFF_TAG_BITS_PER_SAMPLE = 2,
    TIFF_TAG_COMPRESSION = 3,
    TIFF_TAG_FILL_ORDER = 4,
    TIFF_TAG_DESCRIPTION = 5,
    TIFF_TAG_STRIP_OFFSETS = 6,
    TIFF_TAG_SAMPLES_PER_PIXEL = 7,
    TIFF_TAG_ROWS_PER_STRIP = 8,
    TIFF_TAG_STRIP_BYTE_COUNTS = 9,
    TIFF_TAG_PLANAR_CONFIGURATION = 10,
    TIFF_TAG_PREDICTOR = 11,
    TIFF_TAG_TILE_WIDTH = 12,
    TIFF_TAG_TILE_LENGTH = 13,
    TIFF_TAG_TILE_OFFSETS = 14,
    TIFF_TAG_TILE_BYTE_COUNTS = 15,
    TIFF_TAG_SAMPLE_FORMAT = 16,
    TIFF_TAG_SUB_TILE_BLOCK_SIZE = 17,
    TIFF_TAG_ROW_INTERLEAVE_FACTOR = 18,
    TIFF_TAGS = 19
} TiffTag;

typedef struct
{
    const char *path;
    const EngineIngestTools *tools;
    // the whole file in memory, where it is not NULL, in place of `path` and `tools`. The bridge parses the file it
    // writes again from it, and writes the strips and tiles into it
    unsigned char *image;
    // the deviations from T.81 that the file's lossless JPEG chunks follow, from the DNGVersion of its first IFD
    LjpegRules rules;
    unsigned long long file_bytes;
    unsigned long long first_ifd;
    unsigned int bigtiff;
    unsigned int big_endian;
    const char *reason;
    char detail[160u];
} TiffFile;

typedef struct
{
    unsigned int present;
    unsigned int type;
    unsigned long long count;
    unsigned char value[8u];
} TiffEntry;

typedef struct
{
    unsigned long long width;
    unsigned long long height;
    unsigned long long page_bytes;
    unsigned int element_bytes;
    EngineElementType element_type;
    unsigned long long compression;
    unsigned long long predictor;
    // the bits of a sample. Uncompressed samples of 9 to 15 bits sit packed, high bit first, each row from a new byte
    unsigned long long bits;
    unsigned long long chunk_width;
    unsigned long long chunk_height;
    unsigned long long chunks_across;
    unsigned long long chunks_down;
    TiffEntry offsets;
    TiffEntry byte_counts;
    TiffEntry description;
    unsigned long long next;
} TiffPage;

typedef struct
{
    unsigned int leading;
    unsigned long long extent[TIFF_LEADING_AXES];
    unsigned long long stride[TIFF_LEADING_AXES];
    char axes[TIFF_LEADING_AXES];
} TiffLayout;

typedef struct
{
    unsigned long long *offsets;
    unsigned long long count;
    unsigned long long capacity;
    unsigned long long highest;
} TiffChain;

// The bytes of the file that a strip or tile holds
typedef struct
{
    unsigned long long offset;
    unsigned long long bytes;
} TiffHole;

typedef struct
{
    unsigned char *packed;
    unsigned long long packed_capacity;
    unsigned char *chunk;
    unsigned long long chunk_capacity;
    // the bytes of the chunk that the last decode gave
    unsigned long long chunk_bytes;
    // Where `record` is 1, the read keeps what the bridge needs to write each chunk again: the hole it leaves in the
    // file, and its part. A part holds the chunk's samples outside the image, and the chunk's bytes that its samples
    // do not give (tiff_bridge.c)
    unsigned int record;
    // the holes as TiffHole records, hole_count of them in hole_capacity bytes
    unsigned char *holes;
    unsigned long long hole_count;
    unsigned long long hole_capacity;
    unsigned char *parts;
    unsigned long long parts_bytes;
    unsigned long long parts_capacity;
    unsigned char *recipe;
    unsigned long long recipe_capacity;
    // Where `write` is 1, the walk goes the other way. It takes each chunk's samples from the array and its part
    // from `parts_in`, and writes the chunk into the file's image
    unsigned int write;
    const unsigned char *parts_in;
    unsigned long long parts_in_at;
    unsigned long long parts_in_bytes;
} TiffScratch;

int tiff_fail(TiffFile *file, const char *reason);

int tiff_fail_number(TiffFile *file, const char *before, unsigned long long number, const char *after);

int tiff_fail_named(TiffFile *file, const char *before, const char *name);

int tiff_multiply(TiffFile *file, unsigned long long left, unsigned long long right, unsigned long long *product);

int tiff_reserve(TiffFile *file, unsigned char **buffer, unsigned long long *capacity, unsigned long long needed);

int tiff_fetch(TiffFile *file, unsigned long long offset, unsigned long long bytes, unsigned char *out);

unsigned long long tiff_unpack(const TiffFile *file, const unsigned char *raw, unsigned int width);

int tiff_open(TiffFile *file, const char *path, const char *member, const EngineIngestTools *tools);

// tiff_open over a whole file in memory
int tiff_open_image(TiffFile *file, unsigned char *image, unsigned long long bytes);

// The entry of tag `tag` in the IFD at `ifd`, not present where the IFD has none
int tiff_ifd_tag(TiffFile *file, unsigned long long ifd, unsigned long long tag, TiffEntry *entry);

unsigned int tiff_type_bytes(unsigned int type);

int tiff_entry_bytes(TiffFile *file, const TiffEntry *entry, unsigned long long total, unsigned char *out);

int tiff_entry_integers(TiffFile *file, const TiffEntry *entry, unsigned long long *values, unsigned long long count);

int tiff_entry_scalar(TiffFile *file, const TiffEntry *entry, unsigned long long fallback, unsigned long long *value);

// The next IFD that is a page of the array, past reduced-resolution images and masks: 0 where none follows
int tiff_ifd_next(TiffFile *file, unsigned long long ifd, unsigned long long *next);

// `ifd` moved past reduced-resolution images and masks to the first page of the array at or after it
int tiff_ifd_full(TiffFile *file, unsigned long long *ifd);

int tiff_page(TiffFile *file, unsigned long long ifd, TiffPage *page);

int tiff_page_same(const TiffPage *first, const TiffPage *page);

int tiff_page_chunks(TiffFile *file, const TiffPage *page, unsigned long long **offsets, unsigned long long **counts);

int tiff_chunk_decode(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                      unsigned long long bytes, unsigned long long rows);

// the bytes of a packed row of the page's chunks
unsigned long long tiff_packed_row_bytes(const TiffPage *page);

// `rows` packed rows of `width` samples of `bits` bits, high bit first and each row from a new byte, unpacked to
// samples of 2 bytes, low byte first
void tiff_unpack_rows(const unsigned char *packed, unsigned long long rows, unsigned long long width,
                      unsigned int bits, unsigned char *out);

// The rows from `row_first` to `row_end` of the page, decoded into `out`. Where the scratch writes, `in` gives the
// rows instead, and the walk writes the page's chunks into the file's image
int tiff_page_rows(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long row_first,
                   unsigned long long row_end, unsigned char *out, const unsigned char *in);

// The planes from `first` to `end` of the array, page after page as the layout orders them, into `out` or from `in`
// as tiff_page_rows takes them
int tiff_planes(TiffFile *file, const TiffPage *first_page, const TiffLayout *layout, TiffScratch *scratch,
                unsigned long long first, unsigned long long end, unsigned char *out, const unsigned char *in);

// The layout of the array from the first page's description and the count of its pages, and its bytes in `total`
int tiff_layout(TiffFile *file, const TiffPage *page, const char *text, unsigned long long pages,
                unsigned int pages_known, TiffLayout *layout);

// The part of the chunk that the last decode gave, kept where the scratch records (tiff_bridge.c)
int tiff_chunk_record(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns);

// The chunk whose image samples the walk put in the scratch, with its part, written into the file's image
int tiff_chunk_encode(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns);

void tiff_scratch_release(TiffScratch *scratch);

// The reason the file failed, as a note of the engine
void tiff_report(const TiffFile *file);

// The side bytes of the file from the holes and parts that a read recorded. One leaf named `name`: the file less its
// chunks. Chunks that share bytes leave the side bytes empty, and the crystal without a bridge
int tiff_side_fill(TiffFile *file, TiffScratch *scratch, const char *name, EngineSideBytes *side);

int tiff_chain_add(TiffFile *file, TiffChain *chain, unsigned long long offset);

char *tiff_description(TiffFile *file, const TiffEntry *entry);

void tiff_layout_axis(TiffLayout *layout, char axis, unsigned long long extent, unsigned long long stride);

int tiff_imagej(TiffFile *file, const char *text, unsigned long long pages, unsigned int pages_known,
                TiffLayout *layout);

int tiff_ome(TiffFile *file, const TiffPage *page, const char *text, unsigned long long pages, unsigned int pages_known,
             TiffLayout *layout);

const char *tiff_ome_start(const char *text);

#endif
