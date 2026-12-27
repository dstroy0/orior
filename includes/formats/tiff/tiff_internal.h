// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// What the tiff_*.c pieces share: its includes, types and the functions one piece calls in another
#ifndef TIFF_INTERNAL_H
#define TIFF_INTERNAL_H

#include "../../codecs/deflate/deflate.h"
#include "../../codecs/ljpeg/ljpeg.h"
#include "../../platform/platform.h"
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

// The bytes of the file that a strip or tile holds. `held_before` is the bytes of every hole before it, where a
// file reads from its kept bytes (tiff_open_kept)
typedef struct
{
    unsigned long long offset;
    unsigned long long bytes;
    unsigned long long held_before;
} TiffHole;

typedef struct
{
    const char *path;
    const EngineIngestTools *tools;
    // the whole file in memory, where it is not EMBED_NULL, in place of `path` and `tools`. The bridge parses the file
    // it writes again from it, and writes the strips and tiles into it
    unsigned char *image;
    // The file less its chunks, where it is not EMBED_NULL, in place of the others. The bridge of a grid parses the
    // file's tags from the side bytes and holds no whole file. The holes lie in the order of their offsets, and
    // a fetch inside one fails
    const unsigned char *kept;
    const TiffHole *holes;
    unsigned long long hole_count;
    unsigned long long held;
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

// The offsets of the pages of the IFD chain, `count` of them, and the highest. The table grows with each page of a walk
// whose count no header gives, and so it is on the movable tier. A zeroed chain begins it at its first page
typedef struct
{
    PlatformArray offsets;
    unsigned long long count;
    unsigned long long highest;
} TiffChain;

// The rules of a derived page (tiff_derived.c). PAIRS takes the mean of rows 2y to 2y+1 and columns 2x to 2x+1 of the
// image above. THREES takes the mean of rows 2y-1 to 2y+1 and columns 2x-1 to 2x+1
#define TIFF_DERIVED_PAIRS 1u
#define TIFF_DERIVED_THREES 2u
// the derived pages a file may have, each half the sides of the one above, and thus past any 64-bit side
#define TIFF_DERIVED_PAGES_MAX 64u
// a LEB128 number holds 7 bits a byte, and thus 64 bits take 10 bytes
#define TIFF_NUMBER_BYTES 10ULL
// the head of the derived pages: their count, then a rule and a no-data value for each
#define TIFF_DERIVED_HEAD_MAX (TIFF_NUMBER_BYTES * ((2ULL * TIFF_DERIVED_PAGES_MAX) + 1ULL))

// The reduced-resolution pages after the array's page that a rule rebuilds from the image above them, in the order of
// the chain. `nodata` holds each page's no-data value plus 1, or 0 where it has none. `head` holds them as the side
// bytes do.
//
// Where `building` is 1, a walk of the array's page adds each chunk to `level`, the first derived page's samples. A
// level holds the page's samples in C order, least byte first
typedef struct
{
    unsigned int count;
    unsigned int rule[TIFF_DERIVED_PAGES_MAX];
    unsigned long long nodata[TIFF_DERIVED_PAGES_MAX];
    unsigned char head[TIFF_DERIVED_HEAD_MAX];
    unsigned long long head_bytes;
    unsigned int building;
    unsigned int element_bytes;
    unsigned long long source_width;
    unsigned long long source_height;
    unsigned char *level;
    unsigned long long level_width;
    unsigned long long level_height;
    // the next derived page's IFD, and the place of its page in the order of the chain
    unsigned long long ifd;
    unsigned int at;
    // the bytes of the two largest levels, which the walk holds at once
    unsigned long long working;
} TiffDerived;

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
    // The holes as TiffHole records, and the parts as one run of bytes. Both grow chunk by chunk across the read, and
    // so they are on the movable tier. A zeroed scratch begins each at its first write (tiff_bridge.c)
    PlatformArray holes;
    PlatformText parts;
    unsigned char *recipe;
    unsigned long long recipe_capacity;
    // A Deflate chunk's bytes as its stream holds them, before the read undid its Predictor and byte order. The
    // record writes them again as zlib 1.3.1 does, first under the settings of the chunk before (tiff_bridge.c)
    unsigned char *inflated;
    unsigned long long inflated_capacity;
    DeflateZlibRecipe deflate_recipe;
    // Where `recipe_known` is 1, a search on the workers found `deflate_recipe` for the chunk (tiff_deflate_searched).
    // The record then takes it and writes no stream to check it
    unsigned int recipe_known;
    // Where `write` is 1, the walk goes the other way. It takes each chunk's samples from the array and its part
    // from `parts_in`, and writes the chunk into the file's image
    unsigned int write;
    const unsigned char *parts_in;
    unsigned long long parts_in_at;
    unsigned long long parts_in_bytes;
    // The pages the read rebuilds from the array, where not EMBED_NULL. The side bytes hold their head ahead of the
    // parts
    TiffDerived *derived;
} TiffScratch;

#define TIFF_CHECK(condition_, evacaddr_, error_, type_)                                                               \
    engine_error_check((condition_), (type_), ENGINE_MODULE_TIFF, (unsigned int)__LINE__, (const void *)(evacaddr_),   \
                       (error_))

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

// tiff_open over the file's kept bytes, `whole` bytes less the `count` holes of `holes`, which `held` bytes fill
int tiff_open_kept(TiffFile *file, const unsigned char *kept, const TiffHole *holes, unsigned long long count,
                   unsigned long long held, unsigned long long whole);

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

// The decoder of a chunk's stream under `compression`: LZW, PackBits, zstd or Deflate. EMBED_NULL where the file's
// tools give none. Each decoder holds no state between calls, and so many threads can run one at once
EngineBytesDecode tiff_chunk_decoder(const TiffFile *file, unsigned long long compression);

// The decoded samples of a chunk's first `rows` rows turned to the read's order. The call swaps their bytes where the
// file is big-endian, and undoes the differences of Predictor 2
void tiff_chunk_turned(const TiffFile *file, const TiffPage *page, unsigned char *chunk, unsigned long long rows);

// the bytes of a packed row of the page's chunks
unsigned long long tiff_packed_row_bytes(const TiffPage *page);

// `rows` packed rows of `width` samples of `bits` bits, high bit first and each row from a new byte, unpacked to
// samples of 2 bytes, low byte first
void tiff_unpack_rows(const unsigned char *packed, unsigned long long rows, unsigned long long width, unsigned int bits,
                      unsigned char *out);

// The rows from `row_first` to `row_end` of the page, decoded into `out`. Where the scratch writes, `in` gives the
// rows instead, and the walk writes the page's chunks into the file's image
int tiff_page_rows(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long row_first,
                   unsigned long long row_end, unsigned char *out, const unsigned char *in);

// The chain of the file's pages up to the last that the planes below `end` take, from `first_page` at the first
// IFD
int tiff_plane_chain(TiffFile *file, const TiffPage *first_page, const TiffLayout *layout, unsigned long long end,
                     TiffChain *chain);

// the place in the chain of the page that holds `plane`, as the layout's strides order the planes
unsigned long long tiff_plane_page(const TiffLayout *layout, unsigned long long plane);

// The planes from `first` to `end` of the array, page after page as the layout orders them, into `out` or from `in`
// as tiff_page_rows takes them
int tiff_planes(TiffFile *file, const TiffPage *first_page, const TiffLayout *layout, TiffScratch *scratch,
                unsigned long long first, unsigned long long end, unsigned char *out, const unsigned char *in);

// the array's extent: the layout's leading axes, then y and x of a page
void tiff_extent(const TiffPage *page, const TiffLayout *layout, EngineArrayExtent *extent);

// The name of the file in the crystal: its path past the last separator
const char *tiff_leaf_name(const char *path);

// The layout of the array from the first page's description and the count of its pages, and its bytes in `total`
int tiff_layout(TiffFile *file, const TiffPage *page, const char *text, unsigned long long pages,
                unsigned int pages_known, TiffLayout *layout);

// 1 where the bridge writes chunks of `compression` again from their samples: uncompressed, lossless JPEG and Deflate
int tiff_compression_bridged(unsigned long long compression);

// The part of the chunk that the last decode gave, kept where the scratch records (tiff_bridge.c). A Deflate chunk
// that zlib 1.3.1 did not write sets `record` to 0, and the file then keeps no side bytes
int tiff_chunk_record(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned long long offset,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns);

// The zlib settings that write a Deflate chunk's stream, `bytes` of them at `packed`, from its `inflated` bytes. The
// search tries `hint` first. Many threads can run it at once. 1 with the settings in `recipe`, or 0 where no setting
// writes the stream
int tiff_deflate_searched(const TiffPage *page, const unsigned char *inflated, unsigned long long inflated_bytes,
                          const unsigned char *packed, unsigned long long bytes, const DeflateZlibRecipe *hint,
                          DeflateZlibRecipe *recipe);

// The chunk whose image samples the walk put in the scratch, with its part, written into `target`, its `bytes`
int tiff_chunk_encode(TiffFile *file, const TiffPage *page, TiffScratch *scratch, unsigned char *target,
                      unsigned long long bytes, unsigned long long rows, unsigned long long columns);

void tiff_scratch_release(TiffScratch *scratch);

// The reason the file failed, as a note of the engine
void tiff_report(const TiffFile *file);

// The side bytes of the file from the holes and parts that a read recorded. One leaf named `name`: the file less its
// chunks. Chunks that share bytes leave the side bytes empty, and the crystal without a bridge. A grid's `record`
// of `record_bytes` leads the leaf, and its leaf's stored word names it (TIFF_STORED_GRID). A whole read gives
// EMBED_NULL and 0
int tiff_side_fill(TiffFile *file, TiffScratch *scratch, const char *name, const unsigned char *record,
                   unsigned long long record_bytes, EngineSideBytes *side);

// `value` as a LEB128 number into `out`, which holds TIFF_NUMBER_BYTES. Returns its bytes
unsigned long long tiff_number_put(unsigned char *out, unsigned long long value);

// The number at `*at` in `bytes`, and `*at` past it. 0 where it runs past `end` or past 64 bits
int tiff_number_get(const unsigned char *bytes, unsigned long long end, unsigned long long *at,
                    unsigned long long *value);

// The IFD after `ifd` in its chain where it is a reduced-resolution version of the image (NewSubfileType bit 0, or
// SubfileType 2), and not a mask. 0 otherwise
int tiff_ifd_overview(TiffFile *file, unsigned long long ifd, unsigned long long *next);

// The derived pages begun for the array's page `first` at the IFD `ifd`. The IFD after it may be an overview that a
// rule may rebuild. `derived` then builds its first level as the walk of `first` goes (tiff_derived_chunk). Otherwise
// it holds none
int tiff_derived_begun(TiffFile *file, const TiffPage *first, unsigned long long ifd, TiffDerived *derived);

// The samples of chunk `index` of the array's page `page`, `rows` by `columns` of them inside the image, added to the
// level that `derived` builds
void tiff_derived_chunk(TiffDerived *derived, const TiffPage *page, const unsigned char *chunk,
                        unsigned long long index, unsigned long long rows, unsigned long long columns);

// The overviews after the array's page that a rule rebuilds, recorded: their chunks' holes and parts after the array's,
// and their rules in the head. The first overview no rule rebuilds ends them. Its chunks and those after it stay in
// the file's kept bytes
int tiff_derived_record(TiffFile *file, TiffScratch *scratch, TiffDerived *derived);

// The head of the derived pages at `*at` in `in`, which ends at `end`, and `*at` past it. It serves the array's page
// `first` at the IFD `ifd`, and the bridge reads it only where the leaf's stored word names it. `derived` builds the
// first level as the walk of `first` goes
int tiff_derived_head_read(TiffFile *file, const unsigned char *in, unsigned long long end, unsigned long long *at,
                           const TiffPage *first, unsigned long long ifd, TiffDerived *derived);

// The next derived page parsed into `page`, and its level made from the one above it. The walk of the array's page
// builds the first before this call
int tiff_derived_next(TiffFile *file, TiffDerived *derived, TiffPage *page);

// The samples of chunk `index` of the derived page `page`, `rows` by `columns` of them inside the image, from its
// level into the scratch's chunk
int tiff_derived_fill(TiffFile *file, const TiffDerived *derived, const TiffPage *page, TiffScratch *scratch,
                      unsigned long long index, unsigned long long rows, unsigned long long columns);

void tiff_derived_release(TiffDerived *derived);

// `*at` moved past one chunk's part in `in`, which ends at `end`: the chunk of `rows` rows and `columns` columns inside
// the image on `page`. A bridge that takes the parts out of their order thus finds each
int tiff_part_skipped(TiffFile *file, const TiffPage *page, const unsigned char *in, unsigned long long end,
                      unsigned long long *at, unsigned long long rows, unsigned long long columns);

// The table of holes at `*at` in the side bytes, `length` of them, of a file of `whole` bytes. `*holes` takes a cell
// of `*count` holes in the order of their offsets, each with the bytes kept out before it, and `*held` all of them.
// `*at` moves past the table
int tiff_holes_read(TiffFile *file, const unsigned char *bytes, unsigned long long length, unsigned long long whole,
                    unsigned long long *at, TiffHole **holes, unsigned long long *count, unsigned long long *held);

int tiff_chain_add(TiffFile *file, TiffChain *chain, unsigned long long offset);

// the offset of page `at` of the chain, or 0 where the chain holds no such page
unsigned long long tiff_chain_at(const TiffChain *chain, unsigned long long at);

char *tiff_description(TiffFile *file, const TiffEntry *entry);

void tiff_layout_axis(TiffLayout *layout, char axis, unsigned long long extent, unsigned long long stride);

int tiff_imagej(TiffFile *file, const char *text, unsigned long long pages, unsigned int pages_known,
                TiffLayout *layout);

int tiff_ome(TiffFile *file, const TiffPage *page, const char *text, unsigned long long pages, unsigned int pages_known,
             TiffLayout *layout);

const char *tiff_ome_start(const char *text);

#endif
