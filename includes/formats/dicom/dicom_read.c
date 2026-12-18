// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_read.c: the cache, the description and the read of a series
#include "../../codecs/ljpeg/ljpeg.h"
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "dicom_internal.h"
#include "memoria_operor/memoria_operor.h"

// The series of `path`: the folder `member` of a zip, or the file alone where `member` is NULL. The resident keeps an
// empty member for a file
static int dicom_open(const EngineIngestTools *tools, const char *path, const char *member_or_none, EngineError *error)
{
    DicomResident *const resident = &g_dicom_resident;
    if (!DICOM_CHECK((tools != NULL) && (path != NULL), &path, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const char *const member = (member_or_none != NULL) ? member_or_none : "";
    if ((resident->valid != 0) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->path, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = path, .ci = EMBED_FALSE)) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->member, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = member, .ci = EMBED_FALSE)))
    {
        return 1;
    }
    dicom_resident_release();
    const ZipArchive *const archive = (member_or_none != NULL) ? zip_archive_cached(tools, path, error) : NULL;
    unsigned long long first = 0ULL;
    unsigned long long count = 0ULL;
    const int gathered = (member_or_none == NULL)
                             ? dicom_gather_file(tools, path, error)
                             : ((archive != NULL) && zip_folder_find(archive, member, &first, &count) &&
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
    if (!DICOM_CHECK((resident->path != NULL) && (resident->member != NULL), resident, error, ENGINE_ERROR_RESOURCE))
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
    const DicomResident *const resident = &g_dicom_resident;
    const DicomSlice *const lead = &resident->slices[0];
    EMBED_CALL(memor.set, MemoriaCfg, .dst = extent, .bytes = sizeof(*extent), .val = 0);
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
    const DicomResident *const resident = &g_dicom_resident;
    if ((resident->valid != 0) && (path != NULL) && (member != NULL) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->path, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = path, .ci = EMBED_FALSE)) &&
        (EMBED_CALL(cellul.eq, CatenaFinitaCfg, .src = resident->member, .cap = PLATFORM_TEXT_TO_TERMINATOR,
                    .other = member, .ci = EMBED_FALSE)))
    {
        return 1;
    }
    EngineError probe;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &probe, .bytes = sizeof(probe), .val = 0);
    const ZipArchive *const archive = (member != NULL) ? zip_archive_cached(tools, path, &probe) : NULL;
    unsigned long long first = 0ULL;
    unsigned long long count = 0ULL;
    if ((archive == NULL) || !zip_folder_find(archive, member, &first, &count))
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
            (size_t)entry.uncompressed + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        const int read = (member_bytes != NULL) && (zip_member_read(tools, path, archive, &entry, member_bytes,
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
    if ((request == NULL) || (request->error == NULL))
    {
        return -1L;
    }
    if (!DICOM_CHECK(request->extent != NULL, request, request->error, ENGINE_ERROR_REQUEST) ||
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
// Returns the bytes; `out` NULL counts them only
static unsigned long long dicom_number_put(unsigned char *out, unsigned long long value)
{
    unsigned long long bytes = 0ULL;
    do
    {
        const unsigned long long low = value & 0x7FULL;
        value >>= 7u;
        if (out != NULL)
        {
            // seven bits and the flag of more fit one byte
            out[bytes] = (unsigned char)(low | ((value != 0ULL) ? 0x80ULL : 0ULL));
        }
        bytes += 1ULL;
    } while (value != 0ULL);
    return bytes;
}

// The part of an encapsulated member's side bytes that stands for its fragments. The rebuild (dicom_write.c) reads it
// back. It holds its own length, then the bytes of a sample in the stream, the count of fragments and each one's
// length, then the recipe. Returns its bytes; `out` NULL counts them only
static unsigned long long dicom_frame_part(const DicomSlice *slice, unsigned char *out)
{
    unsigned long long fragments = 0ULL;
    unsigned long long lengths = 0ULL;
    for (unsigned long long at = slice->stream_at; at < slice->stream_end;)
    {
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = slice->member + at - 4ULL, .width = MMGR_ENDIAN_32);
        fragments += 1ULL;
        lengths += dicom_number_put(NULL, length);
        at += length + 8ULL;
    }
    const unsigned long long body = 1ULL + dicom_number_put(NULL, fragments) + lengths + slice->recipe_bytes;
    if (out == NULL)
    {
        return dicom_number_put(NULL, body) + body;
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = slice->recipe, .bytes = (size_t)slice->recipe_bytes);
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
        (size_t)slice->stream_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    unsigned char *const narrow = (unsigned char *)platform_cell_taken((size_t)slice_bytes + 1u,
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
    // A recipe holds the stream's bytes outside its segments, and its exceptions. Twice the stream and a page give the
    // record room for any stream of a frame. The slice keeps it as long as the resident: the persistent tier
    const unsigned long long recipe_capacity = (2ULL * slice->stream_bytes) + 4096ULL;
    slice->recipe = (unsigned char *)platform_cell_taken((size_t)recipe_capacity, platform_place_g_program_owner,
                                                         PLATFORM_TIER_PERSISTENT);
    int ok = DICOM_CHECK((stream != NULL) && (narrow != NULL) && (slice->recipe != NULL), slice, error,
                         ENGINE_ERROR_RESOURCE);
    if (ok)
    {
        dicom_fragments_joined(slice, stream);
    }
    const EngineBytesRequest decode = {stream, slice->stream_bytes, narrow, slice_bytes};
    const LjpegRules rules = {0u};
    const char *reason = NULL;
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
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
}

static int dicom_side_fill(EngineSideBytes *side, EngineError *error)
{
    const DicomResident *const resident = &g_dicom_resident;
    unsigned long long byte_total = 0ULL;
    unsigned long long named = 0ULL;
    for (unsigned long long at = 0ULL; at < resident->count; at += 1ULL)
    {
        const DicomSlice *const slice = &resident->slices[at];
        byte_total +=
            (slice->pixel_stored == DICOM_STORED_LJPEG)
                ? ((slice->member_bytes - (slice->stream_end - slice->stream_at)) + dicom_frame_part(slice, NULL))
                : (slice->member_bytes - ((slice->pixel_stored != 0ULL) ? 0ULL : slice->pixel_bytes));
        named += slice->name_length;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = side, .bytes = sizeof(*side), .val = 0);
    // the ingest that asks for the side gives it back before its call returns: cells of the temporary tier
    side->pixel_at = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                 sizeof(unsigned long long),
                                                                 platform_place_g_program_owner,
                                                                 PLATFORM_TIER_TEMPORARY);
    side->pixel_stored = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                     sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    side->byte_start = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                   sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->bytes = (unsigned char *)platform_cell_taken((size_t)byte_total + 1u, platform_place_g_program_owner,
                                                       PLATFORM_TIER_TEMPORARY);
    side->name_start = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                   sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->names =
        (char *)platform_cell_taken((size_t)named + 1u, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    side->member_crc = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                   sizeof(unsigned long long),
                                                                   platform_place_g_program_owner,
                                                                   PLATFORM_TIER_TEMPORARY);
    side->member_bytes = (unsigned long long *)platform_cell_cleared((size_t)resident->count + 1u,
                                                                     sizeof(unsigned long long),
                                                                     platform_place_g_program_owner,
                                                                     PLATFORM_TIER_TEMPORARY);
    if (!DICOM_CHECK((side->pixel_at != NULL) && (side->pixel_stored != NULL) && (side->byte_start != NULL) &&
                         (side->bytes != NULL) && (side->name_start != NULL) && (side->names != NULL) &&
                         (side->member_crc != NULL) && (side->member_bytes != NULL),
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
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + byte_at, .src = slice->member, .bytes = (size_t)split);
        byte_at += split;
        byte_at += framed ? dicom_frame_part(slice, side->bytes + byte_at) : 0ULL;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->bytes + byte_at, .src = slice->member + after,
                   .bytes = (size_t)(slice->member_bytes - after));
        byte_at += slice->member_bytes - after;
        side->name_start[place] = name_at;
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = side->names + name_at, .src = slice->name,
                   .bytes = (size_t)slice->name_length);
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
    if ((request == NULL) || (request->error == NULL))
    {
        return -1LL;
    }
    EngineError *const error = request->error;
    if (!DICOM_CHECK((request->extent != NULL) && (request->out != NULL), request, error, ENGINE_ERROR_REQUEST) ||
        !dicom_open(request->tools, request->path, request->member, error))
    {
        return -1LL;
    }
    EngineArrayExtent found;
    dicom_extent(&found);
    const DicomResident *const resident = &g_dicom_resident;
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
                       .bytes = (size_t)slice_bytes);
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
    const int sided = (request->side == NULL) || dicom_side_fill(request->side, error);
    dicom_resident_release();
    // the total fits the caller's capacity, a size in memory, and so fits a long long
    return sided ? (long long)total : -1LL;
}
