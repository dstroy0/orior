// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_read.c: the cache, the description and the read of a series
#include "../../base/exact_types/integers/exact_integer.h"
#include "../../codecs/ljpeg/ljpeg.h"
#include "../../codecs/zip/zip.h"
#include "../../platform/platform.h"
#include "dicom.h"

#include "ascii_persona_bitorum/ascii_persona_bitorum.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "embed_types.h"
#include "endian/endian.h"
#include "memoria_operor/memoria_operor.h"

#define DICOM_CHECK(condition_, evacaddr_, error_, type_)                                                              \
    engine_error_check((condition_), (type_), ENGINE_MODULE_DICOM, (unsigned int)__LINE__, (const void *)(evacaddr_),  \
                       (error_))

#define DICOM_PREAMBLE ((unsigned long long)DICOM_PREAMBLE_BYTES)
#define DICOM_UNDEFINED 0xFFFFFFFFULL
#define DICOM_ITEM_GROUP 0xFFFEu
#define DICOM_ITEM 0xE000u
#define DICOM_ITEM_END 0xE00Du
#define DICOM_SEQUENCE_END 0xE0DDu

// what a leaf's pixel_stored says. Its pixels go in the gap of its side bytes, or the side bytes keep the member
// whole. Else the side bytes keep the recipe of its lossless JPEG frame (dicom_read.c), and the pixels give the frame
#define DICOM_STORED_PIXELS 0ULL
#define DICOM_STORED_WHOLE 1ULL
#define DICOM_STORED_LJPEG 2ULL

typedef struct
{
    unsigned char *member;
    unsigned long long member_bytes;
    unsigned long long member_crc;
    char *name;
    unsigned long long name_length;
    unsigned long long pixel_at;
    unsigned long long pixel_bytes;
    unsigned int rows;
    unsigned int columns;
    unsigned int bits_allocated;
    unsigned int bits_stored;
    unsigned int high_bit;
    unsigned int has_stored;
    unsigned int has_high;
    unsigned int pixel_representation;
    unsigned int samples;
    unsigned long long pixel_stored;
    unsigned int has_position;
    unsigned int has_orientation;
    unsigned int has_instance;
    DicomDecimal position[3];
    DicomDecimal orientation[6];
    DicomDecimal instance;
    DicomDecimal key;
    const unsigned char *sop;
    unsigned long long sop_length;
    // an encapsulated member (PS3.5 A.4) of one lossless JPEG frame. Its fragments' values, with the item headers
    // between them, run from `stream_at` to `stream_end`. The read keeps the frame's recipe (ljpeg_record)
    unsigned int encapsulated;
    unsigned int frames_other;
    // the end of an encapsulated pixel data element of a defined length. Some writers give it one in place of the
    // undefined length and sequence delimiter of PS3.5 A.4. 0 where the element states no length
    unsigned long long pixel_end;
    unsigned long long stream_at;
    unsigned long long stream_end;
    unsigned long long stream_bytes;
    unsigned char *recipe;
    unsigned long long recipe_bytes;
    unsigned int stream_sample_bytes;
} DicomSlice;

typedef struct
{
    char *path;
    char *member;
    DicomSlice *slices;
    unsigned long long *order;
    unsigned long long count;
    unsigned int keyed;
    int valid;
} DicomResident;

typedef struct
{
    const unsigned char *bytes;
    unsigned long long length;
    unsigned long long at;
} DicomWalk;

typedef struct
{
    unsigned int group;
    unsigned int element;
    char vr[2];
    unsigned long long value_at;
    unsigned long long value_length;
    int undefined;
} DicomElement;

static const DicomSlice *s_dicom_sorting;

static int dicom_element(DicomWalk *walk, int explicit_vr, DicomElement *element, EngineError *error);

static int dicom_skip_sequence(DicomWalk *walk, int explicit_vr, EngineError *error);

// the end of the value from `from` to `end` before its padding of spaces and NULs
static unsigned long long dicom_padded_end(const unsigned char *value, unsigned long long from, unsigned long long end);

static int dicom_decimal_list(const unsigned char *text, unsigned long long length, unsigned int want,
                              DicomDecimal *out, EngineError *error);

static int dicom_decimal_align(DicomDecimal *value, long long exponent, EngineError *error);

static int dicom_slice_key(const DicomDecimal *orientation, DicomSlice *slice, EngineError *error);

// the slice's member parsed: its pixels' place and bytes, and the words of its image. The read and the rebuild of a
// member (dicom_read.c) both parse it, and so they find its pixels in one place
static int dicom_parse(DicomSlice *slice, EngineError *error);

// the items of an encapsulated member's pixel data (PS3.5 A.4): the offset table, then one or more fragments, then the
// sequence delimiter. Sets the slice's stream_at, stream_end and stream_bytes
static int dicom_fragments(DicomSlice *slice, EngineError *error);

// the fragments' values of an encapsulated member side by side in `out`, which holds stream_bytes
static void dicom_fragments_joined(const DicomSlice *slice, unsigned char *out);

static int dicom_order_slices(const void *left, const void *right);

static void dicom_resident_release(void);

static int dicom_gather(const EngineIngestTools *tools, const char *path, const ZipArchive *archive,
                        unsigned long long first, unsigned long long count, EngineError *error);

// a DICOM file alone, as a series of one member named by the file's name. 1, or 0 with the error set
static int dicom_gather_file(const EngineIngestTools *tools, const char *path, EngineError *error);

static int dicom_agree(EngineError *error);

static int dicom_sort(EngineError *error);

static DicomResident s_dicom_resident;

static unsigned int s_dicom_keyed;

// The series of `path`: the folder `member` of a zip, or the file alone where `member` is EMBED_NULL. The resident
// keeps an empty member for a file
static int dicom_open(const EngineIngestTools *tools, const char *path, const char *member_or_none, EngineError *error)
{
    DicomResident *const resident = &s_dicom_resident;
    if (!DICOM_CHECK((tools != EMBED_NULL) && (path != EMBED_NULL), &path, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const char *const member = (member_or_none != EMBED_NULL) ? member_or_none : "";
    if ((resident->valid != 0) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->path, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = path, .ci = EMBED_FALSE)) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->member, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = member, .ci = EMBED_FALSE)))
    {
        return 1;
    }
    dicom_resident_release();
    const ZipArchive *const archive =
        (member_or_none != EMBED_NULL) ? zip_archive_cached(tools, path, error) : EMBED_NULL;
    unsigned long long first = 0ULL;
    unsigned long long count = 0ULL;
    const int gathered = (member_or_none == EMBED_NULL)
                             ? dicom_gather_file(tools, path, error)
                             : ((archive != EMBED_NULL) && zip_folder_find(archive, member, &first, &count) &&
                                DICOM_CHECK(count != 0ULL, member, error, ENGINE_ERROR_REQUEST) &&
                                dicom_gather(tools, path, archive, first, count, error));
    if (!gathered || !dicom_agree(error) || !dicom_sort(error))
    {
        dicom_resident_release();
        return 0;
    }
    // the resident's names live as long as the resident, across the describe and the read: the persistent tier
    resident->path = (char *)platform_cell_taken(
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    resident->member = (char *)platform_cell_taken(
        EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u,
        platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!DICOM_CHECK((resident->path != EMBED_NULL) && (resident->member != EMBED_NULL), resident, error,
                     ENGINE_ERROR_RESOURCE))
    {
        dicom_resident_release();
        return 0;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->path, .src = path,
               .bytes = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = resident->member, .src = member,
               .bytes =
                   EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = member, .cap = PLATFORM_TEXT_TO_TERMINATOR) + 1u);
    resident->valid = 1;
    return 1;
}

static void dicom_extent(EngineArrayExtent *extent)
{
    const DicomResident *const resident = &s_dicom_resident;
    const DicomSlice *const lead = &resident->slices[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = extent, .bytes = EMBED_SIZEOF(*extent), .val = 0);
    extent->rank = 4u;
    extent->sizes[0] = 1ULL;
    extent->sizes[1] = resident->count;
    extent->sizes[2] = lead->rows;
    extent->sizes[3] = lead->columns;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = extent->axes, .src = "tzyx", .bytes = 4u);
    extent->element_bytes = lead->bits_allocated / 8u;
    extent->element_type = (lead->pixel_representation != 0u) ? ENGINE_ELEMENT_SIGNED : ENGINE_ELEMENT_UNSIGNED;
}

int dicom_zip_has_member(const EngineIngestTools *tools, const char *path, const char *member)
{
    // the module gathered and parsed a series that it already contains as DICOM whole, and the series is a member of
    // it
    const DicomResident *const resident = &s_dicom_resident;
    if ((resident->valid != 0) && (path != EMBED_NULL) && (member != EMBED_NULL) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->path, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = path, .ci = EMBED_FALSE)) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->member, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = member, .ci = EMBED_FALSE)))
    {
        return 1;
    }
    EngineError probe;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &probe, .bytes = EMBED_SIZEOF(probe), .val = 0);
    const ZipArchive *const archive = (member != EMBED_NULL) ? zip_archive_cached(tools, path, &probe) : EMBED_NULL;
    unsigned long long first = 0ULL;
    unsigned long long count = 0ULL;
    if ((archive == EMBED_NULL) || !zip_folder_find(archive, member, &first, &count))
    {
        return 0;
    }
    for (unsigned long long at = first; at < (first + count); at += 1ULL)
    {
        ZipEntry entry;
        if (!zip_entry_at(archive, at, &entry, &probe))
        {
            return 0;
        }
        if ((entry.name_length == 0ULL) || (entry.name[entry.name_length - 1ULL] == '/'))
        {
            continue;
        }
        // the member's bytes end with this pass of the loop: a cell of the temporary tier
        unsigned char *const member_bytes = (unsigned char *)platform_cell_taken(
            (embed_word)entry.uncompressed + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const int read = (member_bytes != EMBED_NULL) && (zip_member_read(tools, path, archive, &entry, member_bytes,
                                                                          entry.uncompressed, &probe) != ZIP_ERROR);
        const int preamble_valid = read && (entry.uncompressed >= (DICOM_PREAMBLE + 4ULL)) &&
                                   (EMBED_CALL(memor.cmp, MemoriaCfg, .src = member_bytes + DICOM_PREAMBLE,
                                               .other = "DICM", .bytes = 4u) == 0);
        platform_cell_released(member_bytes, platform_place_g_program_owner);
        return preamble_valid ? 1 : 0;
    }
    return 0;
}

long dicom_describe(const EngineDescribeRequest *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return -1L;
    }
    if (!DICOM_CHECK(request->extent != EMBED_NULL, request, request->error, ENGINE_ERROR_REQUEST) ||
        !dicom_open(request->tools, request->path, request->member, request->error))
    {
        return -1L;
    }
    dicom_extent(request->extent);
    return 0L;
}

static unsigned long long dicom_sign_extend(const DicomSlice *slice, unsigned char *pixels)
{
    const unsigned int element_bytes = slice->bits_allocated / 8u;
    const unsigned int width = 8u * element_bytes;
    const unsigned long long width_mask = (width >= 64u) ? ~0ULL : ((1ULL << width) - 1ULL);
    const unsigned int low = (slice->high_bit + 1u) - slice->bits_stored;
    const unsigned long long field = (slice->bits_stored >= 64u) ? ~0ULL : ((1ULL << slice->bits_stored) - 1ULL);
    const unsigned long long sign = 1ULL << (slice->bits_stored - 1u);
    const unsigned long long elements = slice->pixel_bytes / element_bytes;
    // a stored field as wide as the whole element is its own sign extension: the call leaves every element as it is
    if ((low == 0u) && (slice->bits_stored == width))
    {
        return 0ULL;
    }
    unsigned long long extended_any = 0ULL;
    if (element_bytes == 2u)
    {
        // the same extension on a little-endian 16-bit element, read and written as one word
        for (unsigned long long element = 0ULL; element < elements; element += 1ULL)
        {
            unsigned char *const at = pixels + (element * 2ULL);
            const unsigned long long word =
                EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = MMGR_ENDIAN_16);
            const unsigned long long stored = (word >> low) & field;
            const unsigned long long extended = ((stored & sign) != 0ULL) ? ((stored | ~field) & width_mask) : stored;
            extended_any |= (((extended << low) & width_mask) != word) ? 1ULL : 0ULL;
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = at, .val = extended, .width = MMGR_ENDIAN_16);
        }
        return extended_any;
    }
    for (unsigned long long element = 0ULL; element < elements; element += 1ULL)
    {
        unsigned char *const at = pixels + (element * element_bytes);
        // the parse holds an element to 8 bytes at most
        const unsigned long long word =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = (mmgr_endian_width)element_bytes);
        const unsigned long long stored = (word >> low) & field;
        const unsigned long long extended = ((stored & sign) != 0ULL) ? ((stored | ~field) & width_mask) : stored;
        const unsigned long long canonical = (extended << low) & width_mask;
        extended_any |= (canonical != word) ? 1ULL : 0ULL;
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = at, .val = extended,
                         .width = (mmgr_endian_width)element_bytes);
    }
    return extended_any;
}

// LEB128, as the recipe writes its numbers: seven bits to a byte, low first, the top bit set on each byte but the last.
// Returns the bytes; `out` EMBED_NULL counts them only
static unsigned long long dicom_number_put(unsigned char *out, unsigned long long value)
{
    unsigned long long bytes = 0ULL;
    do
    {
        const unsigned long long low = value & 0x7FULL;
        value >>= 7u;
        if (out != EMBED_NULL)
        {
            // seven bits and the flag of more fit one byte
            out[bytes] = (unsigned char)(low | ((value != 0ULL) ? 0x80ULL : 0ULL));
        }
        bytes += 1ULL;
    } while (value != 0ULL);
    return bytes;
}

// The part of an encapsulated member's side bytes that stands for its fragments. The rebuild (dicom_read.c) reads it
// back. It holds its own length, then the bytes of a sample in the stream, the count of fragments and each one's
// length, then the recipe. Returns its bytes; `out` EMBED_NULL counts them only
static unsigned long long dicom_frame_part(const DicomSlice *slice, unsigned char *out)
{
    unsigned long long fragments = 0ULL;
    unsigned long long lengths = 0ULL;
    for (unsigned long long at = slice->stream_at; at < slice->stream_end;)
    {
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = slice->member + at - 4ULL, .width = MMGR_ENDIAN_32);
        fragments += 1ULL;
        lengths += dicom_number_put(EMBED_NULL, length);
        at += length + 8ULL;
    }
    const unsigned long long body = 1ULL + dicom_number_put(EMBED_NULL, fragments) + lengths + slice->recipe_bytes;
    if (out == EMBED_NULL)
    {
        return dicom_number_put(EMBED_NULL, body) + body;
    }
    unsigned long long put = dicom_number_put(out, body);
    // a sample of the stream takes 1 or 2 bytes
    out[put] = (unsigned char)slice->stream_sample_bytes;
    put += 1ULL;
    put += dicom_number_put(out + put, fragments);
    for (unsigned long long at = slice->stream_at; at < slice->stream_end;)
    {
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = slice->member + at - 4ULL, .width = MMGR_ENDIAN_32);
        put += dicom_number_put(out + put, length);
        at += length + 8ULL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = slice->recipe, .bytes = (embed_word)slice->recipe_bytes);
    return put + slice->recipe_bytes;
}

// The frame of an encapsulated member decoded into `pixels`, and its recipe kept. A stream of samples of 8 bits or
// fewer gives one byte each. A slice of 16-bit words takes each such byte as the low byte of its word
static int dicom_frame_decoded(DicomSlice *slice, unsigned char *pixels, EngineError *error)
{
    const unsigned long long slice_bytes = slice->pixel_bytes;
    const unsigned int word_bytes = slice->bits_allocated / 8u;
    // the stream and the narrow words end with this call: cells of the temporary tier
    unsigned char *const stream = (unsigned char *)platform_cell_taken(
        (embed_word)slice->stream_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const narrow = (unsigned char *)platform_cell_taken(
        (embed_word)slice_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    // A recipe holds the stream's bytes outside its segments, and its exceptions. Twice the stream and a page give the
    // record room for any stream of a frame. The slice keeps it as long as the resident: the persistent tier
    const unsigned long long recipe_capacity = (2ULL * slice->stream_bytes) + 4096ULL;
    slice->recipe = (unsigned char *)platform_cell_taken((embed_word)recipe_capacity, platform_place_g_program_owner,
                                                         PLATFORM_TIER_PERSISTENT);
    int ok = DICOM_CHECK((stream != EMBED_NULL) && (narrow != EMBED_NULL) && (slice->recipe != EMBED_NULL), slice,
                         error, ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        dicom_fragments_joined(slice, stream);
    }
    const EngineBytesRequest decode = {stream, slice->stream_bytes, narrow, slice_bytes};
    const LjpegRules rules = {0u};
    const char *reason = EMBED_NULL;
    const long long decoded = ok ? ljpeg_decode_rules(&decode, &rules, &reason) : ENGINE_BYTES_ERROR;
    const unsigned long long samples = (unsigned long long)slice->rows * slice->columns * slice->samples;
    slice->stream_sample_bytes = (decoded == (long long)samples) ? 1u : 2u;
    ok = ok && DICOM_CHECK((decoded == (long long)(samples * slice->stream_sample_bytes)) &&
                               (slice->stream_sample_bytes <= word_bytes),
                           slice->member + slice->stream_at, error, ENGINE_ERROR_REQUEST);
    const EngineBytesRequest record = {stream, slice->stream_bytes, slice->recipe, recipe_capacity};
    const long long recipe = ok ? ljpeg_record(&record, narrow, (unsigned long long)decoded, &rules, &reason) : -1LL;
    ok = ok && DICOM_CHECK(recipe >= 0LL, slice->member + slice->stream_at, error, ENGINE_ERROR_LOGIC);
    slice->recipe_bytes = ok ? (unsigned long long)recipe : 0ULL;
    for (unsigned long long sample = 0ULL; ok && (sample < samples); sample += 1ULL)
    {
        for (unsigned int place = 0u; place < word_bytes; place += 1u)
        {
            pixels[(sample * word_bytes) + place] =
                (place < slice->stream_sample_bytes) ? narrow[(sample * slice->stream_sample_bytes) + place] : 0u;
        }
    }
    platform_cell_released(stream, platform_place_g_program_owner);
    platform_cell_released(narrow, platform_place_g_program_owner);
    return ok;
}

static void dicom_side_release(EngineSideBytes *side)
{
    platform_cell_released(side->pixel_at, platform_place_g_program_owner);
    platform_cell_released(side->pixel_stored, platform_place_g_program_owner);
    platform_cell_released(side->byte_start, platform_place_g_program_owner);
    platform_cell_released(side->bytes, platform_place_g_program_owner);
    platform_cell_released(side->name_start, platform_place_g_program_owner);
    platform_cell_released(side->names, platform_place_g_program_owner);
    platform_cell_released(side->member_crc, platform_place_g_program_owner);
    platform_cell_released(side->member_bytes, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
}

static int dicom_side_fill(EngineSideBytes *side, EngineError *error)
{
    const DicomResident *const resident = &s_dicom_resident;
    unsigned long long byte_total = 0ULL;
    unsigned long long named = 0ULL;
    for (unsigned long long at = 0ULL; at < resident->count; at += 1ULL)
    {
        const DicomSlice *const slice = &resident->slices[at];
        byte_total +=
            (slice->pixel_stored == DICOM_STORED_LJPEG)
                ? ((slice->member_bytes - (slice->stream_end - slice->stream_at)) + dicom_frame_part(slice, EMBED_NULL))
                : (slice->member_bytes - ((slice->pixel_stored != 0ULL) ? 0ULL : slice->pixel_bytes));
        named += slice->name_length;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = EMBED_SIZEOF(*side), .val = 0);
    // The ingest that asks for the side gives it back before its call returns. It outlasts this call, and so it is on
    // the persistent tier
    side->pixel_at =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->pixel_stored =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->byte_start =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->bytes = (unsigned char *)platform_cell_taken((embed_word)byte_total + 1u, platform_place_g_program_owner,
                                                       PLATFORM_TIER_PERSISTENT);
    side->name_start =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->names =
        (char *)platform_cell_taken((embed_word)named + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->member_crc =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    side->member_bytes =
        (unsigned long long *)platform_cell_cleared((embed_word)resident->count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!DICOM_CHECK((side->pixel_at != EMBED_NULL) && (side->pixel_stored != EMBED_NULL) &&
                         (side->byte_start != EMBED_NULL) && (side->bytes != EMBED_NULL) &&
                         (side->name_start != EMBED_NULL) && (side->names != EMBED_NULL) &&
                         (side->member_crc != EMBED_NULL) && (side->member_bytes != EMBED_NULL),
                     side, error, ENGINE_ERROR_RESOURCE))
    {
        dicom_side_release(side);
        return 0;
    }
    unsigned long long byte_at = 0ULL;
    unsigned long long name_at = 0ULL;
    for (unsigned long long place = 0ULL; place < resident->count; place += 1ULL)
    {
        const DicomSlice *const slice = &resident->slices[resident->order[place]];
        // an encapsulated member keeps its bytes up to its first fragment's value, its frame's part, and its bytes
        // after its last fragment
        const int framed = slice->pixel_stored == DICOM_STORED_LJPEG;
        const unsigned long long split = framed ? slice->stream_at : slice->pixel_at;
        const unsigned long long after = framed                          ? slice->stream_end
                                         : (slice->pixel_stored != 0ULL) ? slice->pixel_at
                                                                         : (slice->pixel_at + slice->pixel_bytes);
        side->pixel_at[place] = split;
        side->pixel_stored[place] = slice->pixel_stored;
        side->byte_start[place] = byte_at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + byte_at, .src = slice->member,
                   .bytes = (embed_word)split);
        byte_at += split;
        byte_at += framed ? dicom_frame_part(slice, side->bytes + byte_at) : 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + byte_at, .src = slice->member + after,
                   .bytes = (embed_word)(slice->member_bytes - after));
        byte_at += slice->member_bytes - after;
        side->name_start[place] = name_at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->names + name_at, .src = slice->name,
                   .bytes = (embed_word)slice->name_length);
        name_at += slice->name_length;
        side->member_crc[place] = slice->member_crc;
        side->member_bytes[place] = slice->member_bytes;
    }
    side->byte_start[resident->count] = byte_at;
    side->name_start[resident->count] = name_at;
    side->leaves = resident->count;
    return 1;
}

long long dicom_read(const EngineArrayRead *request)
{
    if ((request == EMBED_NULL) || (request->error == EMBED_NULL))
    {
        return -1LL;
    }
    EngineError *const error = request->error;
    if (!DICOM_CHECK((request->extent != EMBED_NULL) && (request->out != EMBED_NULL), request, error,
                     ENGINE_ERROR_REQUEST) ||
        !dicom_open(request->tools, request->path, request->member, error))
    {
        return -1LL;
    }
    EngineArrayExtent found;
    dicom_extent(&found);
    const DicomResident *const resident = &s_dicom_resident;
    const unsigned long long slice_bytes = resident->slices[0].pixel_bytes;
    const unsigned long long total = slice_bytes * resident->count;
    int agrees = (found.rank == request->extent->rank) && (found.element_bytes == request->extent->element_bytes) &&
                 (found.element_type == request->extent->element_type) && (request->first == 0ULL) &&
                 (request->end == 1ULL) && (total <= request->out_capacity);
    for (unsigned int axis = 0u; agrees && (axis < found.rank); axis += 1u)
    {
        agrees = (found.sizes[axis] == request->extent->sizes[axis]);
    }
    if (!DICOM_CHECK(agrees, request->extent, error, ENGINE_ERROR_REQUEST))
    {
        dicom_resident_release();
        return -1LL;
    }
    for (unsigned long long place = 0ULL; place < resident->count; place += 1ULL)
    {
        DicomSlice *const slice = &resident->slices[resident->order[place]];
        unsigned char *const pixels = request->out + (place * slice_bytes);
        if (slice->encapsulated != 0u)
        {
            if (!dicom_frame_decoded(slice, pixels, error))
            {
                dicom_resident_release();
                return -1LL;
            }
        }
        else
        {
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = pixels, .src = slice->member + slice->pixel_at,
                       .bytes = (embed_word)slice_bytes);
        }
        if (slice->pixel_representation != 0u)
        {
            slice->pixel_stored = dicom_sign_extend(slice, pixels);
        }
        // the rebuild undoes the sign extension of a frame's words before it codes them again. Thus the undo must
        // give back each word as the decoder gave it
        if ((slice->encapsulated != 0u) &&
            !DICOM_CHECK(slice->pixel_stored == DICOM_STORED_PIXELS, slice, error, ENGINE_ERROR_REQUEST))
        {
            dicom_resident_release();
            return -1LL;
        }
        slice->pixel_stored = (slice->encapsulated != 0u) ? DICOM_STORED_LJPEG : slice->pixel_stored;
    }
    const int sided = (request->side == EMBED_NULL) || dicom_side_fill(request->side, error);
    dicom_resident_release();
    // the total fits the caller's capacity, a size in memory, and so fits a long long
    return sided ? (long long)total : -1LL;
}

// Decimal strings and the order of slices

static unsigned long long dicom_padded_end(const unsigned char *value, unsigned long long from, unsigned long long end)
{
    // The padding is spaces and NULs in any order. Each pass takes the NULs at the end, then the spaces before them.
    // The trim ends at a pass that takes neither
    unsigned long long trimmed = 1ULL;
    while (trimmed != 0ULL)
    {
        // Explicit casts read the length of the value as a count in memory, and its bytes as text
        trimmed =
            EMBED_CALL(memor.run_last, MemoriaCfg, .src = value + from, .bytes = (embed_word)(end - from), .val = 0u);
        end -= trimmed;
        const unsigned long long spaces =
            EMBED_CALL(cellul.span_last, CatenaFinitaCfg, .src = (const char *)value + from,
                       .cap = (embed_word)(end - from), .other = " ");
        end -= spaces;
        trimmed += spaces;
    }
    return end;
}

static int dicom_decimal_parse(const unsigned char *text, unsigned long long length, DicomDecimal *out,
                               EngineError *error)
{
    // Explicit casts read the bytes of the element as its text, and its length as a count in memory
    unsigned long long at =
        EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = (const char *)text, .cap = (embed_word)length, .other = " ");
    const unsigned long long end = dicom_padded_end(text, at, length);
    int negative = 0;
    if ((at < end) && ((text[at] == '+') || (text[at] == '-')))
    {
        negative = (text[at] == '-') ? 1 : 0;
        at += 1ULL;
    }
    orior_exact_zero(&out->mantissa);
    unsigned long long count = 0ULL;
    long long fraction = 0LL;
    int seen_point = 0;
    while ((at < end) && (EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = text[at]) ||
                          ((text[at] == '.') && (seen_point == 0))))
    {
        if (text[at] == '.')
        {
            seen_point = 1;
        }
        else
        {
            // a decimal digit character fits in a char
            const char digit_text = (char)text[at];
            OriorExactInteger digit;
            OriorExactInteger next;
            if (!DICOM_CHECK((fraction < 0x7FFFFFFFFFFFFFFFLL) &&
                                 (orior_exact_scale_by_ten(&out->mantissa, 1u) == ORIOR_EXACT_OK) &&
                                 (orior_exact_from_decimal(&digit_text, 1u, 0u, &digit) == ORIOR_EXACT_OK) &&
                                 (orior_exact_add(&out->mantissa, &digit, &next) == ORIOR_EXACT_OK),
                             text, error, ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            out->mantissa = next;
            count += 1ULL;
            fraction += (seen_point != 0) ? 1LL : 0LL;
        }
        at += 1ULL;
    }
    long long exponent = 0LL;
    if ((at < end) && ((text[at] == 'e') || (text[at] == 'E')))
    {
        at += 1ULL;
        int exponent_negative = 0;
        if ((at < end) && ((text[at] == '+') || (text[at] == '-')))
        {
            exponent_negative = (text[at] == '-') ? 1 : 0;
            at += 1ULL;
        }
        unsigned long long exponent_digits = 0ULL;
        while ((at < end) && EMBED_CALL(ascii.in, AsciiCfg, .type = MMGR_ASCII_NUM, .byte = text[at]))
        {
            if (!DICOM_CHECK(exponent <= (((0x7FFFFFFFFFFFFFFFLL / 4LL) - 9LL) / 10LL), text, error,
                             ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            // one decimal digit's value, 0 to 9, fits a long long exactly
            exponent = (exponent * 10LL) + (long long)(text[at] - '0');
            exponent_digits += 1ULL;
            at += 1ULL;
        }
        if (!DICOM_CHECK(exponent_digits != 0ULL, text, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        exponent = (exponent_negative != 0) ? -exponent : exponent;
    }
    if (!DICOM_CHECK((count != 0ULL) && (at == end), text, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    out->mantissa.sign = ((negative != 0) && (out->mantissa.sign != 0)) ? -out->mantissa.sign : out->mantissa.sign;
    out->exponent = exponent - fraction;
    return 1;
}

static int dicom_decimal_list(const unsigned char *text, unsigned long long length, unsigned int want,
                              DicomDecimal *out, EngineError *error)
{
    unsigned long long start = 0ULL;
    unsigned int found = 0u;
    for (unsigned long long at = 0ULL; at <= length; at += 1ULL)
    {
        if ((at == length) || (text[at] == '\\'))
        {
            if (!DICOM_CHECK(found < want, text, error, ENGINE_ERROR_REQUEST) ||
                !dicom_decimal_parse(text + start, at - start, &out[found], error))
            {
                return 0;
            }
            found += 1u;
            start = at + 1ULL;
        }
    }
    return DICOM_CHECK(found == want, text, error, ENGINE_ERROR_REQUEST);
}

static int dicom_decimal_align(DicomDecimal *value, long long exponent, EngineError *error)
{
    if (!DICOM_CHECK((exponent <= value->exponent) && ((value->exponent - exponent) <= (long long)ORIOR_EXACT_DIGITS),
                     value, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // the gap is at max ORIOR_EXACT_DIGITS. It fits an embed_u32 exactly
    const embed_u32 power = (embed_u32)(value->exponent - exponent);
    if (!DICOM_CHECK(orior_exact_scale_by_ten(&value->mantissa, power) == ORIOR_EXACT_OK, value, error,
                     ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    value->exponent = exponent;
    return 1;
}

static int dicom_decimal_multiply(const DicomDecimal *left, const DicomDecimal *right, DicomDecimal *out,
                                  EngineError *error)
{
    out->exponent = left->exponent + right->exponent;
    return DICOM_CHECK(orior_exact_multiply(&left->mantissa, &right->mantissa, &out->mantissa) == ORIOR_EXACT_OK, left,
                       error, ENGINE_ERROR_REQUEST);
}

static int dicom_decimal_combine(const DicomDecimal *left, const DicomDecimal *right, int subtract, DicomDecimal *out,
                                 EngineError *error)
{
    DicomDecimal one = *left;
    DicomDecimal other = *right;
    const long long exponent = (one.exponent < other.exponent) ? one.exponent : other.exponent;
    if (!dicom_decimal_align(&one, exponent, error) || !dicom_decimal_align(&other, exponent, error))
    {
        return 0;
    }
    out->exponent = exponent;
    const OriorExactStatus status = (subtract != 0)
                                        ? orior_exact_subtract(&one.mantissa, &other.mantissa, &out->mantissa)
                                        : orior_exact_add(&one.mantissa, &other.mantissa, &out->mantissa);
    return DICOM_CHECK(status == ORIOR_EXACT_OK, left, error, ENGINE_ERROR_REQUEST);
}

static int dicom_cross_term(const DicomDecimal *orientation, unsigned int first, unsigned int second, DicomDecimal *out,
                            EngineError *error)
{
    DicomDecimal ahead;
    DicomDecimal behind;
    return dicom_decimal_multiply(&orientation[first], &orientation[3u + second], &ahead, error) &&
           dicom_decimal_multiply(&orientation[second], &orientation[3u + first], &behind, error) &&
           dicom_decimal_combine(&ahead, &behind, 1, out, error);
}

static int dicom_slice_key(const DicomDecimal *orientation, DicomSlice *slice, EngineError *error)
{
    DicomDecimal normal[3];
    if (!dicom_cross_term(orientation, 1u, 2u, &normal[0], error) ||
        !dicom_cross_term(orientation, 2u, 0u, &normal[1], error) ||
        !dicom_cross_term(orientation, 0u, 1u, &normal[2], error))
    {
        return 0;
    }
    DicomDecimal sum;
    if (!dicom_decimal_multiply(&normal[0], &slice->position[0], &sum, error))
    {
        return 0;
    }
    for (unsigned int axis = 1u; axis < 3u; axis += 1u)
    {
        DicomDecimal term;
        DicomDecimal next;
        if (!dicom_decimal_multiply(&normal[axis], &slice->position[axis], &term, error) ||
            !dicom_decimal_combine(&sum, &term, 0, &next, error))
        {
            return 0;
        }
        sum = next;
    }
    slice->key = sum;
    return 1;
}

// the end of the part of the UID `uid` that begins at `from`: the next dot, or `length` where none follows. Explicit
// casts take the bytes left as a count in memory, and read the found byte as a byte of the UID
static unsigned long long dicom_uid_part_end(const unsigned char *uid, unsigned long long from,
                                             unsigned long long length)
{
    const void *const dot =
        EMBED_CALL(memor.chr, MemoriaCfg, .src = &uid[from], .bytes = (embed_word)(length - from), .val = '.');
    return (dot != EMBED_NULL) ? (unsigned long long)((const unsigned char *)dot - uid) : length;
}

// the leading zeros of the part from `from` to `end`, with its last byte kept where every byte is a zero. Explicit
// casts read the bytes as text, and take the bytes of the part as a count in memory
static unsigned long long dicom_uid_zeros(const unsigned char *uid, unsigned long long from, unsigned long long end)
{
    const unsigned long long room = ((end - from) > 1ULL) ? ((end - from) - 1ULL) : 0ULL;
    return EMBED_CALL(cellul.span, CatenaFinitaCfg, .src = (const char *)&uid[from], .cap = (embed_word)room,
                      .other = "0");
}

static int dicom_uid_compare(const unsigned char *left, unsigned long long left_length, const unsigned char *right,
                             unsigned long long right_length)
{
    unsigned long long one = 0ULL;
    unsigned long long other = 0ULL;
    while ((one < left_length) || (other < right_length))
    {
        const unsigned long long one_end = dicom_uid_part_end(left, one, left_length);
        const unsigned long long other_end = dicom_uid_part_end(right, other, right_length);
        one += dicom_uid_zeros(left, one, one_end);
        other += dicom_uid_zeros(right, other, other_end);
        const unsigned long long one_span = one_end - one;
        const unsigned long long other_span = other_end - other;
        if (one_span != other_span)
        {
            return (one_span < other_span) ? -1 : 1;
        }
        const embed_iword differ = (one_span != 0ULL)
                                       ? EMBED_CALL(memor.cmp, MemoriaCfg, .src = left + one, .other = right + other,
                                                    .bytes = (embed_word)one_span)
                                       : 0;
        if (differ != 0)
        {
            return (differ < 0) ? -1 : 1;
        }
        one = (one_end < left_length) ? (one_end + 1ULL) : one_end;
        other = (other_end < right_length) ? (other_end + 1ULL) : other_end;
    }
    return 0;
}

static int dicom_order_slices(const void *left, const void *right)
{
    const DicomSlice *const one = &s_dicom_sorting[*(const unsigned long long *)left];
    const DicomSlice *const other = &s_dicom_sorting[*(const unsigned long long *)right];
    if (s_dicom_keyed != 0u)
    {
        const int keyed = orior_exact_compare(&one->key.mantissa, &other->key.mantissa);
        if (keyed != 0)
        {
            return keyed;
        }
    }
    if (one->has_instance != other->has_instance)
    {
        return (one->has_instance != 0u) ? -1 : 1;
    }
    if (one->has_instance != 0u)
    {
        const int instance = orior_exact_compare(&one->instance.mantissa, &other->instance.mantissa);
        if (instance != 0)
        {
            return instance;
        }
    }
    const int uid = dicom_uid_compare(one->sop, one->sop_length, other->sop, other->sop_length);
    if (uid != 0)
    {
        return uid;
    }
    const unsigned long long shorter = (one->name_length < other->name_length) ? one->name_length : other->name_length;
    const embed_iword named =
        EMBED_CALL(memor.cmp, MemoriaCfg, .src = one->name, .other = other->name, .bytes = (embed_word)shorter);
    if (named != 0)
    {
        return (named < 0) ? -1 : 1;
    }
    return (one->name_length < other->name_length) ? -1 : ((one->name_length > other->name_length) ? 1 : 0);
}

// Data elements, items and sequences

static int dicom_long_form(const char vr[2])
{
    static const char LONG_FORMS[13][2] = {{'O', 'B'}, {'O', 'D'}, {'O', 'F'}, {'O', 'L'}, {'O', 'V'},
                                           {'O', 'W'}, {'S', 'Q'}, {'U', 'C'}, {'U', 'N'}, {'U', 'R'},
                                           {'U', 'T'}, {'S', 'V'}, {'U', 'V'}};
    for (unsigned int form = 0u; form < 13u; form += 1u)
    {
        if ((vr[0] == LONG_FORMS[form][0]) && (vr[1] == LONG_FORMS[form][1]))
        {
            return 1;
        }
    }
    return 0;
}

static int dicom_element(DicomWalk *walk, int explicit_vr, DicomElement *element, EngineError *error)
{
    if (!DICOM_CHECK((walk->at <= walk->length) && ((walk->length - walk->at) >= 8ULL), &walk->at, error,
                     ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned char *const head = walk->bytes + walk->at;
    // a tag's group and element are 16 bit fields, and fit an unsigned int exactly
    element->group = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head, .width = MMGR_ENDIAN_16);
    // a tag's group and element are 16 bit fields, and fit an unsigned int exactly
    element->element =
        (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 2u, .width = MMGR_ENDIAN_16);
    element->vr[0] = ' ';
    element->vr[1] = ' ';
    unsigned long long length = 0ULL;
    unsigned long long header = 8ULL;
    if (element->group == DICOM_ITEM_GROUP)
    {
        length = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 4u, .width = MMGR_ENDIAN_32);
    }
    else if (explicit_vr != 0)
    {
        // a VR is two ASCII characters, each fits in a char
        element->vr[0] = (char)head[4];
        // a VR is two ASCII characters, each fits in a char
        element->vr[1] = (char)head[5];
        if (dicom_long_form(element->vr))
        {
            if (!DICOM_CHECK((walk->length - walk->at) >= 12ULL, head, error, ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            length = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 8u, .width = MMGR_ENDIAN_32);
            header = 12ULL;
        }
        else
        {
            length = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 6u, .width = MMGR_ENDIAN_16);
        }
    }
    else
    {
        length = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = head + 4u, .width = MMGR_ENDIAN_32);
    }
    element->value_at = walk->at + header;
    element->undefined = (length == DICOM_UNDEFINED) ? 1 : 0;
    element->value_length = (element->undefined != 0) ? 0ULL : length;
    if (!DICOM_CHECK((element->undefined != 0) || (element->value_length <= (walk->length - element->value_at)), head,
                     error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    walk->at = element->value_at;
    return 1;
}

static int dicom_skip_item(DicomWalk *walk, int explicit_vr, EngineError *error)
{
    for (;;)
    {
        DicomElement element;
        if (!dicom_element(walk, explicit_vr, &element, error))
        {
            return 0;
        }
        if ((element.group == DICOM_ITEM_GROUP) && (element.element == DICOM_ITEM_END))
        {
            return 1;
        }
        if (element.undefined != 0)
        {
            const int nested_explicit = ((element.vr[0] == 'U') && (element.vr[1] == 'N')) ? 0 : explicit_vr;
            if (!dicom_skip_sequence(walk, nested_explicit, error))
            {
                return 0;
            }
            continue;
        }
        walk->at = element.value_at + element.value_length;
    }
}

static int dicom_skip_sequence(DicomWalk *walk, int explicit_vr, EngineError *error)
{
    for (;;)
    {
        DicomElement element;
        if (!dicom_element(walk, explicit_vr, &element, error))
        {
            return 0;
        }
        if (!DICOM_CHECK(element.group == DICOM_ITEM_GROUP, walk->bytes + element.value_at, error,
                         ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        if (element.element == DICOM_SEQUENCE_END)
        {
            return 1;
        }
        if (!DICOM_CHECK(element.element == DICOM_ITEM, walk->bytes + element.value_at, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        if (element.undefined != 0)
        {
            if (!dicom_skip_item(walk, explicit_vr, error))
            {
                return 0;
            }
            continue;
        }
        walk->at = element.value_at + element.value_length;
    }
}

// The parse of a file and the gather of a series

static const char dicom_explicit_little[] = "1.2.840.10008.1.2.1";

static const char dicom_implicit_little[] = "1.2.840.10008.1.2";

// lossless JPEG, process 14, and its first-order prediction (PS3.5 A.4.3), in explicit VR little endian
static const char dicom_lossless[] = "1.2.840.10008.1.2.4.57";

static const char dicom_lossless_first_order[] = "1.2.840.10008.1.2.4.70";

static int dicom_syntax_is(const unsigned char *value, unsigned long long end, const char *syntax, embed_word bytes)
{
    return (end == (unsigned long long)(bytes - 1u)) &&
           (EMBED_CALL(memor.cmp, MemoriaCfg, .src = value, .other = syntax, .bytes = bytes - 1u) == 0);
}

static int dicom_us(const DicomWalk *walk, const DicomElement *element, unsigned int *out, EngineError *error)
{
    if (!DICOM_CHECK(element->value_length >= 2ULL, walk->bytes + element->value_at, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // a US value is 16 bits, and fits an unsigned int exactly
    *out = (unsigned int)EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk->bytes + element->value_at,
                                    .width = MMGR_ENDIAN_16);
    return 1;
}

static int dicom_transfer_syntax(const unsigned char *value, unsigned long long length, int *explicit_vr,
                                 unsigned int *encapsulated, EngineError *error)
{
    const unsigned long long end = dicom_padded_end(value, 0ULL, length);
    *encapsulated = (dicom_syntax_is(value, end, dicom_lossless, EMBED_SIZEOF(dicom_lossless)) ||
                     dicom_syntax_is(value, end, dicom_lossless_first_order, EMBED_SIZEOF(dicom_lossless_first_order)))
                        ? 1u
                        : 0u;
    if ((*encapsulated != 0u) ||
        dicom_syntax_is(value, end, dicom_explicit_little, EMBED_SIZEOF(dicom_explicit_little)))
    {
        *explicit_vr = 1;
        return 1;
    }
    if (dicom_syntax_is(value, end, dicom_implicit_little, EMBED_SIZEOF(dicom_implicit_little)))
    {
        *explicit_vr = 0;
        return 1;
    }
    return DICOM_CHECK(0, value, error, ENGINE_ERROR_REQUEST);
}

// the preamble and the group 0002 elements; leaves the walk on the first element of the data set
static int dicom_meta(DicomWalk *walk, int *explicit_vr, unsigned int *encapsulated, EngineError *error)
{
    const unsigned char *const bytes = walk->bytes;
    if (!DICOM_CHECK(
            (walk->length >= (DICOM_PREAMBLE + 4ULL)) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = bytes + DICOM_PREAMBLE, .other = "DICM", .bytes = 4u) == 0),
            bytes, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    walk->at = DICOM_PREAMBLE + 4ULL;
    *explicit_vr = -1;
    *encapsulated = 0u;
    while (((walk->length - walk->at) >= 8ULL) &&
           (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = bytes + walk->at, .width = MMGR_ENDIAN_16) == 0x0002ULL))
    {
        DicomElement element;
        if (!dicom_element(walk, 1, &element, error) ||
            !DICOM_CHECK(element.undefined == 0, bytes + element.value_at, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        if ((element.element == 0x0010u) &&
            !dicom_transfer_syntax(bytes + element.value_at, element.value_length, explicit_vr, encapsulated, error))
        {
            return 0;
        }
        walk->at = element.value_at + element.value_length;
    }
    return DICOM_CHECK(*explicit_vr >= 0, bytes, error, ENGINE_ERROR_REQUEST);
}

int dicom_side_decimal_list(const EngineSideBytes *side, unsigned long long leaf, unsigned int group, unsigned int tag,
                            unsigned int want, DicomDecimal *out, unsigned int *found, EngineError *error)
{
    if (!DICOM_CHECK((side != EMBED_NULL) && (out != EMBED_NULL) && (found != EMBED_NULL) && (leaf < side->leaves) &&
                         (want != 0u),
                     side, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    *found = 0u;
    // a leaf's bytes run up to the start of its pixel value; the elements wanted here all come before it
    const unsigned long long start = side->byte_start[leaf];
    const unsigned long long end = side->byte_start[leaf + 1ULL];
    const unsigned long long span_len = (side->pixel_at[leaf] <= (end - start)) ? side->pixel_at[leaf] : (end - start);
    DicomWalk walk = {side->bytes + start, span_len, 0ULL};
    int explicit_vr = -1;
    unsigned int encapsulated = 0u;
    if (!dicom_meta(&walk, &explicit_vr, &encapsulated, error))
    {
        return 0;
    }
    const unsigned long long wanted = ((unsigned long long)group << 16u) | (unsigned long long)tag;
    while ((walk.length - walk.at) >= 8ULL)
    {
        const unsigned long long seen =
            (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk.bytes + walk.at, .width = MMGR_ENDIAN_16) << 16u) |
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = walk.bytes + walk.at + 2u, .width = MMGR_ENDIAN_16);
        if ((seen > wanted) || (seen == 0x7FE00010ULL))
        {
            return 1;
        }
        DicomElement element;
        if (!dicom_element(&walk, explicit_vr, &element, error))
        {
            return 0;
        }
        if (element.undefined != 0)
        {
            const int nested_explicit = ((element.vr[0] == 'U') && (element.vr[1] == 'N')) ? 0 : explicit_vr;
            if (!dicom_skip_sequence(&walk, nested_explicit, error))
            {
                return 0;
            }
            continue;
        }
        if ((seen == wanted) && (element.value_length != 0ULL))
        {
            if (!dicom_decimal_list(walk.bytes + element.value_at, element.value_length, want, out, error))
            {
                return 0;
            }
            *found = 1u;
            return 1;
        }
        walk.at = element.value_at + element.value_length;
    }
    return 1;
}

static int dicom_parse(DicomSlice *slice, EngineError *error)
{
    const unsigned char *const bytes = slice->member;
    DicomWalk walk = {bytes, slice->member_bytes, 0ULL};
    int explicit_vr = -1;
    if (!dicom_meta(&walk, &explicit_vr, &slice->encapsulated, error))
    {
        return 0;
    }
    unsigned int seen_pixels = 0u;
    unsigned int seen_rows = 0u;
    unsigned int seen_columns = 0u;
    unsigned int seen_bits = 0u;
    unsigned int seen_samples = 0u;
    unsigned long long pixel_value_length = 0ULL;
    while ((seen_pixels == 0u) && (walk.at < walk.length))
    {
        DicomElement element;
        if (!dicom_element(&walk, explicit_vr, &element, error))
        {
            return 0;
        }
        const unsigned char *const value = bytes + element.value_at;
        const unsigned int tag_group = element.group;
        const unsigned int tag_element = element.element;
        if ((tag_group == 0x7FE0u) && (tag_element == 0x0010u))
        {
            // the pixel data of any other syntax is native, of the length it states
            if (!DICOM_CHECK((element.undefined == 0) || (slice->encapsulated != 0u), value, error,
                             ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            slice->pixel_end = (element.undefined != 0) ? 0ULL : (element.value_at + element.value_length);
            slice->pixel_at = element.value_at;
            pixel_value_length = element.value_length;
            seen_pixels = 1u;
            continue;
        }
        if (element.undefined != 0)
        {
            const int nested_explicit = ((element.vr[0] == 'U') && (element.vr[1] == 'N')) ? 0 : explicit_vr;
            if (!dicom_skip_sequence(&walk, nested_explicit, error))
            {
                return 0;
            }
            continue;
        }
        int ok = 1;
        if ((tag_group == 0x0028u) && (tag_element == 0x0008u))
        {
            // Number of Frames, an IS: the read takes an encapsulated member of exactly one frame
            unsigned long long first = 0ULL;
            const unsigned long long end = dicom_padded_end(value, 0ULL, element.value_length);
            while ((first < end) && (value[first] == ' '))
            {
                first += 1ULL;
            }
            slice->frames_other = (((end - first) == 1ULL) && (value[first] == '1')) ? 0u : 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0002u))
        {
            ok = dicom_us(&walk, &element, &slice->samples, error);
            seen_samples = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0010u))
        {
            ok = dicom_us(&walk, &element, &slice->rows, error);
            seen_rows = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0011u))
        {
            ok = dicom_us(&walk, &element, &slice->columns, error);
            seen_columns = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0100u))
        {
            ok = dicom_us(&walk, &element, &slice->bits_allocated, error);
            seen_bits = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0101u))
        {
            ok = dicom_us(&walk, &element, &slice->bits_stored, error);
            slice->has_stored = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0102u))
        {
            ok = dicom_us(&walk, &element, &slice->high_bit, error);
            slice->has_high = 1u;
        }
        else if ((tag_group == 0x0028u) && (tag_element == 0x0103u))
        {
            ok = dicom_us(&walk, &element, &slice->pixel_representation, error);
        }
        else if ((tag_group == 0x0020u) && (tag_element == 0x0032u) && (element.value_length != 0ULL))
        {
            ok = dicom_decimal_list(value, element.value_length, 3u, slice->position, error);
            slice->has_position = 1u;
        }
        else if ((tag_group == 0x0020u) && (tag_element == 0x0037u) && (element.value_length != 0ULL))
        {
            ok = dicom_decimal_list(value, element.value_length, 6u, slice->orientation, error);
            slice->has_orientation = 1u;
        }
        else if ((tag_group == 0x0020u) && (tag_element == 0x0013u) && (element.value_length != 0ULL))
        {
            ok = dicom_decimal_list(value, element.value_length, 1u, &slice->instance, error);
            slice->has_instance = 1u;
        }
        else if ((tag_group == 0x0008u) && (tag_element == 0x0018u))
        {
            const unsigned long long end = dicom_padded_end(value, 0ULL, element.value_length);
            slice->sop = value;
            slice->sop_length = end;
        }
        if (!ok)
        {
            return 0;
        }
        walk.at = element.value_at + element.value_length;
    }
    // DICOM puts no bound on Bits Allocated. The read sign-extends and raises each element in one 64-bit word. An
    // element of the engine is at most 8 bytes, as a zarr or TIFF one is
    if (!DICOM_CHECK((seen_pixels != 0u) && (seen_rows != 0u) && (seen_columns != 0u) && (seen_bits != 0u) &&
                         (seen_samples != 0u) && ((slice->bits_allocated % 8u) == 0u) &&
                         (slice->bits_allocated != 0u) && (slice->bits_allocated <= 64u),
                     bytes, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    slice->pixel_bytes =
        (unsigned long long)slice->rows * slice->columns * slice->samples * (slice->bits_allocated / 8u);
    const int representation_valid =
        (slice->pixel_representation == 0u) ||
        ((slice->has_stored != 0u) && (slice->has_high != 0u) && (slice->bits_stored != 0u) &&
         (slice->high_bit < slice->bits_allocated) && (slice->bits_stored <= (slice->high_bit + 1u)));
    return DICOM_CHECK((slice->encapsulated != 0u) ? (slice->frames_other == 0u)
                                                   : (slice->pixel_bytes <= pixel_value_length),
                       bytes + slice->pixel_at, error, ENGINE_ERROR_REQUEST) &&
           DICOM_CHECK(representation_valid, &slice->bits_stored, error, ENGINE_ERROR_REQUEST);
}

static int dicom_fragments(DicomSlice *slice, EngineError *error)
{
    // items of a defined length stay within it
    DicomWalk walk = {slice->member, (slice->pixel_end != 0ULL) ? slice->pixel_end : slice->member_bytes,
                      slice->pixel_at};
    unsigned long long fragments = 0ULL;
    slice->stream_bytes = 0ULL;
    while ((slice->pixel_end == 0ULL) || (walk.at != slice->pixel_end))
    {
        DicomElement item;
        if (!dicom_element(&walk, 1, &item, error) ||
            !DICOM_CHECK((item.group == DICOM_ITEM_GROUP) && (item.undefined == 0), walk.bytes + walk.at, error,
                         ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        if (item.element == DICOM_SEQUENCE_END)
        {
            break;
        }
        if (!DICOM_CHECK(item.element == DICOM_ITEM, walk.bytes + walk.at, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        // the first item is the basic offset table, and the fragments follow it
        if (fragments == 1ULL)
        {
            slice->stream_at = item.value_at;
        }
        if (fragments != 0ULL)
        {
            slice->stream_end = item.value_at + item.value_length;
            slice->stream_bytes += item.value_length;
        }
        fragments += 1ULL;
        walk.at = item.value_at + item.value_length;
    }
    return DICOM_CHECK(fragments >= 2ULL, slice->member + slice->pixel_at, error, ENGINE_ERROR_REQUEST);
}

static void dicom_fragments_joined(const DicomSlice *slice, unsigned char *out)
{
    // each fragment after the first starts with its item header of 8 bytes, the item tag and the value's length
    unsigned long long at = slice->stream_at;
    unsigned long long put = 0ULL;
    while (at < slice->stream_end)
    {
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = slice->member + at - 4ULL, .width = MMGR_ENDIAN_32);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = slice->member + at, .bytes = (embed_word)length);
        put += length;
        at += length + 8ULL;
    }
}

static void dicom_resident_release(void)
{
    DicomResident *const resident = &s_dicom_resident;
    for (unsigned long long at = 0ULL; (resident->slices != EMBED_NULL) && (at < resident->count); at += 1ULL)
    {
        platform_cell_released(resident->slices[at].member, platform_place_g_program_owner);
        platform_cell_released(resident->slices[at].name, platform_place_g_program_owner);
        platform_cell_released(resident->slices[at].recipe, platform_place_g_program_owner);
    }
    platform_cell_released(resident->slices, platform_place_g_program_owner);
    platform_cell_released(resident->order, platform_place_g_program_owner);
    platform_cell_released(resident->path, platform_place_g_program_owner);
    platform_cell_released(resident->member, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = EMBED_SIZEOF(*resident), .val = 0);
}

static int dicom_prefix_length(const unsigned char *name, unsigned long long length, unsigned long long *prefix)
{
    // Explicit casts read the name's bytes as its text, and its length as a count in memory
    const unsigned long long last =
        length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = (const char *)name, .cap = (embed_word)length,
                            .other = "/");
    *prefix = last;
    return (last != 0ULL) ? 1 : 0;
}

// one slice's work, run on a worker: its member unpacked from the series' span and parsed, its error its own
typedef struct
{
    const EngineIngestTools *tools;
    const ZipSpan *span;
    const ZipEntry *entries;
    DicomSlice *slices;
    EngineError *errors;
} DicomGatherWork;

static int dicom_gather_slice(void *context, unsigned long long item)
{
    const DicomGatherWork *const work = (const DicomGatherWork *)context;
    DicomSlice *const slice = &work->slices[item];
    EngineError *const error = &work->errors[item];
    return (zip_span_member(work->tools, work->span, &work->entries[item], slice->member, slice->member_bytes, error) !=
            ZIP_ERROR) &&
           dicom_parse(slice, error) && ((slice->encapsulated == 0u) || dicom_fragments(slice, error));
}

// The slices of the series. The call names their entries in order and reads their bytes in one fetch, as the span
// that they lie in. Then it unpacks each, checks it against its CRC and parses it on the workers that the tools hand
// over (`each`). Where they hand none, it does one at a time. The first slice in order that failed gives the error
static int dicom_gather(const EngineIngestTools *tools, const char *path, const ZipArchive *archive,
                        unsigned long long first, unsigned long long count, EngineError *error)
{
    DicomResident *const resident = &s_dicom_resident;
    // The describe keeps the resident for the read of the same series after it, across both calls. No call holds that
    // life, and so the resident goes on the persistent tier. The entries and the errors end with this call: cells of
    // the temporary tier
    resident->slices = (DicomSlice *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(DicomSlice),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    resident->order =
        (unsigned long long *)platform_cell_cleared((embed_word)count + 1u, EMBED_SIZEOF(unsigned long long),
                                                    platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    ZipEntry *const entries = (ZipEntry *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(ZipEntry), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EngineError *const errors = (EngineError *)platform_cell_cleared(
        (embed_word)count + 1u, EMBED_SIZEOF(EngineError), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!DICOM_CHECK((resident->slices != EMBED_NULL) && (resident->order != EMBED_NULL) && (entries != EMBED_NULL) &&
                         (errors != EMBED_NULL),
                     &resident->slices, error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(entries, platform_place_g_program_owner);
        platform_cell_released(errors, platform_place_g_program_owner);
        return 0;
    }
    const unsigned char *series = EMBED_NULL;
    unsigned long long series_length = 0ULL;
    int ok = 1;
    for (unsigned long long at = first; ok && (at < (first + count)); at += 1ULL)
    {
        ZipEntry entry;
        ok = zip_entry_at(archive, at, &entry, error);
        if (!ok || (entry.name_length == 0ULL) || (entry.name[entry.name_length - 1ULL] == '/'))
        {
            continue;
        }
        unsigned long long prefix = 0ULL;
        const int named = dicom_prefix_length(entry.name, entry.name_length, &prefix);
        if (series == EMBED_NULL)
        {
            series = entry.name;
            series_length = prefix;
        }
        ok = DICOM_CHECK(named && (prefix == series_length) &&
                             (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry.name, .other = series,
                                         .bytes = (embed_word)prefix) == 0),
                         entry.name, error, ENGINE_ERROR_REQUEST);
        DicomSlice *const slice = ok ? &resident->slices[resident->count] : EMBED_NULL;
        if (!ok)
        {
            continue;
        }
        slice->member = (unsigned char *)platform_cell_taken((embed_word)entry.uncompressed + 1u,
                                                             platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        slice->name = (char *)platform_cell_taken((embed_word)entry.name_length + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT);
        entries[resident->count] = entry;
        resident->count += 1ULL;
        ok = DICOM_CHECK((slice->member != EMBED_NULL) && (slice->name != EMBED_NULL), &entry, error,
                         ENGINE_ERROR_RESOURCE);
        if (!ok)
        {
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slice->name, .src = entry.name,
                   .bytes = (embed_word)entry.name_length);
        slice->name[entry.name_length] = '\0';
        slice->name_length = entry.name_length;
        slice->member_crc = entry.crc;
        slice->member_bytes = entry.uncompressed;
    }
    ok = ok && DICOM_CHECK(resident->count != 0ULL, archive, error, ENGINE_ERROR_REQUEST);
    ZipSpan span;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &span, .bytes = EMBED_SIZEOF(span), .val = 0);
    ok = ok && zip_span_read(tools, path, archive, entries, resident->count, &span, error);
    DicomGatherWork work = {tools, &span, entries, resident->slices, errors};
    if (ok && (tools->each != EMBED_NULL))
    {
        ok = tools->each(resident->count, dicom_gather_slice, &work);
    }
    for (unsigned long long item = 0ULL; ok && (tools->each == EMBED_NULL) && (item < resident->count); item += 1ULL)
    {
        ok = dicom_gather_slice(&work, item);
    }
    for (unsigned long long item = 0ULL; (item < resident->count) && (error->type == ENGINE_ERROR_NONE); item += 1ULL)
    {
        *error = (errors[item].type != ENGINE_ERROR_NONE) ? errors[item] : *error;
    }
    zip_span_release(&span);
    platform_cell_released(entries, platform_place_g_program_owner);
    platform_cell_released(errors, platform_place_g_program_owner);
    return ok;
}

static int dicom_gather_file(const EngineIngestTools *tools, const char *path, EngineError *error)
{
    DicomResident *const resident = &s_dicom_resident;
    const long long size = tools->size(path);
    const embed_word length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // the name starts after the path's last slash or backslash
    const embed_word name_at =
        length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = "/\\");
    // The describe keeps the resident for the read of the same file after it, across both calls. No call holds that
    // life, and so the resident goes on the persistent tier
    resident->slices = (DicomSlice *)platform_cell_cleared(2u, EMBED_SIZEOF(DicomSlice), platform_place_g_program_owner,
                                                           PLATFORM_TIER_PERSISTENT);
    resident->order = (unsigned long long *)platform_cell_cleared(
        2u, EMBED_SIZEOF(unsigned long long), platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    int ok = DICOM_CHECK(size >= (long long)(DICOM_PREAMBLE + 4ULL), path, error, ENGINE_ERROR_REQUEST) &&
             DICOM_CHECK((resident->slices != EMBED_NULL) && (resident->order != EMBED_NULL), &resident->slices, error,
                         ENGINE_ERROR_RESOURCE);
    DicomSlice *const slice = ok ? &resident->slices[0] : EMBED_NULL;
    if (ok)
    {
        resident->count = 1ULL;
        slice->member_bytes = (unsigned long long)size;
        slice->name_length = (unsigned long long)(length - name_at);
        slice->member = (unsigned char *)platform_cell_taken((embed_word)size + 1u, platform_place_g_program_owner,
                                                             PLATFORM_TIER_PERSISTENT);
        slice->name = (char *)platform_cell_taken((embed_word)slice->name_length + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT);
        ok = DICOM_CHECK((slice->member != EMBED_NULL) && (slice->name != EMBED_NULL), slice, error,
                         ENGINE_ERROR_RESOURCE);
    }
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slice->name, .src = path + name_at,
                   .bytes = (embed_word)slice->name_length);
        slice->name[slice->name_length] = '\0';
        EngineFileRange range;
        range.path = path;
        range.offset = 0ULL;
        range.bytes = slice->member_bytes;
        range.out = slice->member;
        ok = DICOM_CHECK(tools->read(&range) == size, path, error, ENGINE_ERROR_REQUEST);
    }
    // the bridge holds the member it writes to this CRC, as it holds a zip's member to the zip's. A refused take of the
    // slices leaves no slice to mark.
    if (slice != EMBED_NULL)
    {
        slice->member_crc = ok ? zip_crc32(slice->member, slice->member_bytes) : 0ULL;
    }
    return ok && dicom_parse(slice, error) && ((slice->encapsulated == 0u) || dicom_fragments(slice, error));
}

static int dicom_agree(EngineError *error)
{
    DicomResident *const resident = &s_dicom_resident;
    const DicomSlice *const lead = &resident->slices[0];
    unsigned int keyed = 1u;
    for (unsigned long long at = 0ULL; at < resident->count; at += 1ULL)
    {
        const DicomSlice *const slice = &resident->slices[at];
        if (!DICOM_CHECK((slice->rows == lead->rows) && (slice->columns == lead->columns) &&
                             (slice->bits_allocated == lead->bits_allocated) && (slice->samples == lead->samples) &&
                             (slice->pixel_representation == lead->pixel_representation),
                         slice, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        keyed = ((keyed != 0u) && (slice->has_position != 0u) && (lead->has_orientation != 0u)) ? 1u : 0u;
    }
    resident->keyed = keyed;
    return DICOM_CHECK(lead->samples == 1u, lead, error, ENGINE_ERROR_REQUEST);
}

static int dicom_sort(EngineError *error)
{
    DicomResident *const resident = &s_dicom_resident;
    long long key_floor = 0LL;
    long long instance_floor = 0LL;
    for (unsigned long long at = 0ULL; at < resident->count; at += 1ULL)
    {
        DicomSlice *const slice = &resident->slices[at];
        resident->order[at] = at;
        if ((resident->keyed != 0u) && !dicom_slice_key(resident->slices[0].orientation, slice, error))
        {
            return 0;
        }
        key_floor = ((at == 0ULL) || (slice->key.exponent < key_floor)) ? slice->key.exponent : key_floor;
        instance_floor =
            ((at == 0ULL) || (slice->instance.exponent < instance_floor)) ? slice->instance.exponent : instance_floor;
    }
    for (unsigned long long at = 0ULL; at < resident->count; at += 1ULL)
    {
        DicomSlice *const slice = &resident->slices[at];
        if (((resident->keyed != 0u) && !dicom_decimal_align(&slice->key, key_floor, error)) ||
            ((slice->has_instance != 0u) && !dicom_decimal_align(&slice->instance, instance_floor, error)))
        {
            return 0;
        }
    }
    s_dicom_sorting = resident->slices;
    s_dicom_keyed = resident->keyed;
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room = platform_cell_taken((unsigned long long)((embed_word)resident->count) *
                                                        (unsigned long long)(EMBED_SIZEOF(unsigned long long)),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = resident->order, .bytes = EMBED_SIZEOF(unsigned long long),
                         .scratch = sort_room, .count = (embed_word)resident->count, .order = dicom_order_slices);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    s_dicom_sorting = EMBED_NULL;
    return 1;
}

// A member of a series written again from a crystal, byte for byte: the bridge from the crystal to its
// DICOM parent

// The read sign-extended a signed slice's stored field and moved it down to bit 0 (dicom_sign_extend). Where that
// changed a word, the side bytes kept the member whole. In any other member, each word was its field moved up. The
// rebuild thus moves each field back up to its high bit
static void dicom_fields_raised(const DicomSlice *slice, unsigned char *pixels)
{
    const unsigned int element_bytes = slice->bits_allocated / 8u;
    const unsigned int width = 8u * element_bytes;
    const unsigned long long width_mask = (width >= 64u) ? ~0ULL : ((1ULL << width) - 1ULL);
    const unsigned int low = (slice->high_bit + 1u) - slice->bits_stored;
    const unsigned long long elements = slice->pixel_bytes / element_bytes;
    for (unsigned long long element = 0ULL; (low != 0u) && (element < elements); element += 1ULL)
    {
        unsigned char *const at = pixels + (element * element_bytes);
        // the parse holds an element to 8 bytes at most
        const unsigned long long word =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = at, .width = (mmgr_endian_width)element_bytes);
        const unsigned long long raised = (word << low) & width_mask;
        (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = at, .val = raised,
                         .width = (mmgr_endian_width)element_bytes);
    }
}

// a LEB128 number of the frame's part (dicom_read.c), within `end`
static int dicom_number_get(const unsigned char *bytes, unsigned long long end, unsigned long long *at,
                            unsigned long long *value)
{
    *value = 0ULL;
    for (unsigned int shift = 0u; (shift < 64u) && (*at < end); shift += 7u)
    {
        const unsigned int byte = bytes[*at];
        *at += 1ULL;
        *value |= (unsigned long long)(byte & 0x7Fu) << shift;
        if ((byte & 0x80u) == 0u)
        {
            return 1;
        }
    }
    return 0;
}

// The frame's stream coded again from the pixels and the recipe (ljpeg_replay), then cut into the fragments it came
// in. Each fragment after the first takes its item header again: the item tag (FFFE,E000) and its value's length.
// The pixels first go back to the words that the decoder gave. A signed slice raises its fields again. Where the
// stream's samples take one byte, each takes its word's low byte. `part` is the frame's part of the side bytes, after
// its own length
static int dicom_frame_written(const DicomSlice *head, const unsigned char *part, unsigned long long part_bytes,
                               const unsigned char *pixels, unsigned long long pixel_bytes, unsigned char *out,
                               unsigned long long room, unsigned long long *written, EngineError *error)
{
    unsigned long long at = 1ULL;
    unsigned long long fragments = 0ULL;
    const unsigned int sample_bytes = (part_bytes != 0ULL) ? part[0u] : 0u;
    const unsigned int word_bytes = head->bits_allocated / 8u;
    if (!DICOM_CHECK(((sample_bytes == 1u) || (sample_bytes == 2u)) && (sample_bytes <= word_bytes) &&
                         dicom_number_get(part, part_bytes, &at, &fragments) && (fragments != 0ULL),
                     part, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long lengths_at = at;
    unsigned long long stream_bytes = 0ULL;
    unsigned long long region = 0ULL;
    for (unsigned long long fragment = 0ULL; fragment < fragments; fragment += 1ULL)
    {
        unsigned long long length = 0ULL;
        if (!DICOM_CHECK(dicom_number_get(part, part_bytes, &at, &length) && (length <= 0xFFFFFFFEULL), part, error,
                         ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        stream_bytes += length;
        region += length + ((fragment != 0ULL) ? 8ULL : 0ULL);
    }
    const unsigned long long element_bytes = pixel_bytes / word_bytes;
    // the words and the stream end with this call: cells of the temporary tier
    unsigned char *const words = (unsigned char *)platform_cell_taken(
        (embed_word)pixel_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const stream = (unsigned char *)platform_cell_taken(
        (embed_word)stream_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    int ok = DICOM_CHECK((words != EMBED_NULL) && (stream != EMBED_NULL), part, error, ENGINE_ERROR_RESOURCE) &&
             DICOM_CHECK(region <= room, part, error, ENGINE_ERROR_REQUEST);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = words, .src = pixels, .bytes = (embed_word)pixel_bytes);
        if (head->pixel_representation != 0u)
        {
            dicom_fields_raised(head, words);
        }
        // the stream's samples side by side, each the low bytes of its word
        for (unsigned long long element = 0ULL; (sample_bytes != word_bytes) && (element < element_bytes);
             element += 1ULL)
        {
            words[element] = words[element * word_bytes];
        }
        const EngineBytesRequest replay = {part + at, part_bytes - at, stream, stream_bytes};
        const char *reason = EMBED_NULL;
        const long long replayed = ljpeg_replay(&replay, words, element_bytes * sample_bytes, &reason);
        ok = DICOM_CHECK(replayed == (long long)stream_bytes, part + at, error, ENGINE_ERROR_LOGIC);
    }
    unsigned long long put = 0ULL;
    unsigned long long taken = 0ULL;
    at = lengths_at;
    for (unsigned long long fragment = 0ULL; ok && (fragment < fragments); fragment += 1ULL)
    {
        unsigned long long length = 0ULL;
        (void)dicom_number_get(part, part_bytes, &at, &length);
        if (fragment != 0ULL)
        {
            static const unsigned char item[4u] = {0xFEu, 0xFFu, 0x00u, 0xE0u};
            EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = item, .bytes = 4u);
            // the item's length is 32 bits, low byte first
            (void)EMBED_CALL(parva_extremitas.wr, EndianCfg, .dst = out + put + 4ULL, .val = length,
                             .width = MMGR_ENDIAN_32);
            put += 8ULL;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = stream + taken, .bytes = (embed_word)length);
        put += length;
        taken += length;
    }
    platform_cell_released(words, platform_place_g_program_owner);
    platform_cell_released(stream, platform_place_g_program_owner);
    *written = put;
    return ok;
}

// A member whose side bytes keep its frame's recipe. Its bytes up to its first fragment's value come first. Then
// come the fragments coded again, then its bytes after its last fragment
static long long dicom_member_framed(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                                     unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                                     EngineError *error)
{
    const unsigned long long start = side->byte_start[leaf];
    const unsigned long long kept = side->byte_start[leaf + 1ULL] - start;
    const unsigned long long before = side->pixel_at[leaf];
    const unsigned long long whole = side->member_bytes[leaf];
    const unsigned char *const bytes = side->bytes + start;
    unsigned long long at = before;
    unsigned long long part_bytes = 0ULL;
    if (!DICOM_CHECK((pixels != EMBED_NULL) && (before <= kept) && (before <= whole) && (whole <= capacity) &&
                         dicom_number_get(bytes, kept, &at, &part_bytes) && (part_bytes <= (kept - at)),
                     side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned long long after_at = at + part_bytes;
    const unsigned long long after = kept - after_at;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (embed_word)before);
    // the words of the slice come from the elements before its pixel data, which the bytes before the frame hold.
    // The parse stops at the pixel data element's header. It measures a stated length against the member's whole
    // bytes, the room that `out` holds
    DicomSlice head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = EMBED_SIZEOF(head), .val = 0);
    head.member = out;
    head.member_bytes = whole;
    unsigned long long region = 0ULL;
    if (!dicom_parse(&head, error) ||
        !DICOM_CHECK((head.encapsulated != 0u) && (head.pixel_bytes == pixel_bytes) && (after <= (whole - before)), out,
                     error, ENGINE_ERROR_REQUEST) ||
        !dicom_frame_written(&head, bytes + at, part_bytes, pixels, pixel_bytes, out + before, whole - before - after,
                             &region, error))
    {
        return -1LL;
    }
    if (!DICOM_CHECK((before + region + after) == whole, out, error, ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before + region, .src = bytes + after_at,
               .bytes = (embed_word)after);
    // the parse of the member gives its fragments again where the read found them
    DicomSlice slice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &slice, .bytes = EMBED_SIZEOF(slice), .val = 0);
    slice.member = out;
    slice.member_bytes = whole;
    if (!dicom_parse(&slice, error) || !dicom_fragments(&slice, error) ||
        !DICOM_CHECK((slice.stream_at == before) && (slice.stream_end == (before + region)), out, error,
                     ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    return (long long)whole;
}

long long dicom_member_write(const EngineSideBytes *side, unsigned long long leaf, const unsigned char *pixels,
                             unsigned long long pixel_bytes, unsigned char *out, unsigned long long capacity,
                             EngineError *error)
{
    if (!DICOM_CHECK((side != EMBED_NULL) && (out != EMBED_NULL) && (leaf < side->leaves), side, error,
                     ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned long long start = side->byte_start[leaf];
    const unsigned long long kept = side->byte_start[leaf + 1ULL] - start;
    const unsigned long long before = side->pixel_at[leaf];
    const unsigned long long whole = side->member_bytes[leaf];
    if (side->pixel_stored[leaf] == DICOM_STORED_LJPEG)
    {
        return dicom_member_framed(side, leaf, pixels, pixel_bytes, out, capacity, error);
    }
    const int stored = side->pixel_stored[leaf] == DICOM_STORED_WHOLE;
    // a member kept whole is its side bytes alone; any other is its side bytes split at its pixels, which go between
    const unsigned long long placed = stored ? 0ULL : pixel_bytes;
    if (!DICOM_CHECK((before <= kept) && ((kept + placed) == whole) && (whole <= capacity) &&
                         (stored || (pixels != EMBED_NULL)),
                     side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned char *const bytes = side->bytes + start;
    if (stored)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (embed_word)whole);
        return (long long)whole;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (embed_word)before);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before, .src = pixels, .bytes = (embed_word)pixel_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before + pixel_bytes, .src = bytes + before,
               .bytes = (embed_word)(kept - before));
    // The parse of the member gives its words again, from the side bytes before its pixels. Its pixels must lie where
    // the read found them and be as many as the slice's
    DicomSlice slice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &slice, .bytes = EMBED_SIZEOF(slice), .val = 0);
    slice.member = out;
    slice.member_bytes = whole;
    if (!dicom_parse(&slice, error) ||
        !DICOM_CHECK((slice.pixel_at == before) && (slice.pixel_bytes == pixel_bytes), out, error, ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    if (slice.pixel_representation != 0u)
    {
        dicom_fields_raised(&slice, out + before);
    }
    return (long long)whole;
}
