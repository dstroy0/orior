// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_parse.c: the parse of a file and the gather of a series
#include "../../platform/platform.h"
#include "cellularum_laboro/cellularum_laboro.h"
#include "dicom_internal.h"
#include "memoria_operor/memoria_operor.h"

static const char dicom_explicit_little[] = "1.2.840.10008.1.2.1";

static const char dicom_implicit_little[] = "1.2.840.10008.1.2";

// lossless JPEG, process 14, and its first-order prediction (PS3.5 A.4.3), in explicit VR little endian
static const char dicom_lossless[] = "1.2.840.10008.1.2.4.57";

static const char dicom_lossless_first_order[] = "1.2.840.10008.1.2.4.70";

static int dicom_syntax_is(const unsigned char *value, unsigned long long end, const char *syntax, size_t bytes)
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
    *encapsulated = (dicom_syntax_is(value, end, dicom_lossless, sizeof(dicom_lossless)) ||
                     dicom_syntax_is(value, end, dicom_lossless_first_order, sizeof(dicom_lossless_first_order)))
                        ? 1u
                        : 0u;
    if ((*encapsulated != 0u) || dicom_syntax_is(value, end, dicom_explicit_little, sizeof(dicom_explicit_little)))
    {
        *explicit_vr = 1;
        return 1;
    }
    if (dicom_syntax_is(value, end, dicom_implicit_little, sizeof(dicom_implicit_little)))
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
    if (!DICOM_CHECK((side != NULL) && (out != NULL) && (found != NULL) && (leaf < side->leaves) && (want != 0u), side,
                     error, ENGINE_ERROR_REQUEST))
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

int dicom_parse(DicomSlice *slice, EngineError *error)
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

int dicom_fragments(DicomSlice *slice, EngineError *error)
{
    // items of a defined length stay within it
    DicomWalk walk = {slice->member, (slice->pixel_end != 0ULL) ? slice->pixel_end : slice->member_bytes,
                      slice->pixel_at};
    unsigned long long fragments = 0ULL;
    slice->stream_bytes = 0ULL;
    for (;;)
    {
        if ((slice->pixel_end != 0ULL) && (walk.at == slice->pixel_end))
        {
            break;
        }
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

void dicom_fragments_joined(const DicomSlice *slice, unsigned char *out)
{
    // each fragment after the first starts with its item header of 8 bytes, the item tag and the value's length
    unsigned long long at = slice->stream_at;
    unsigned long long put = 0ULL;
    while (at < slice->stream_end)
    {
        const unsigned long long length =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = slice->member + at - 4ULL, .width = MMGR_ENDIAN_32);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = slice->member + at, .bytes = (size_t)length);
        put += length;
        at += length + 8ULL;
    }
}

void dicom_resident_release(void)
{
    DicomResident *const resident = &g_dicom_resident;
    for (unsigned long long at = 0ULL; (resident->slices != NULL) && (at < resident->count); at += 1ULL)
    {
        platform_cell_released(resident->slices[at].member, platform_place_g_program_owner);
        platform_cell_released(resident->slices[at].name, platform_place_g_program_owner);
        platform_cell_released(resident->slices[at].recipe, platform_place_g_program_owner);
    }
    platform_cell_released(resident->slices, platform_place_g_program_owner);
    platform_cell_released(resident->order, platform_place_g_program_owner);
    platform_cell_released(resident->path, platform_place_g_program_owner);
    platform_cell_released(resident->member, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = resident, .bytes = sizeof(*resident), .val = 0);
}

static int dicom_prefix_length(const unsigned char *name, unsigned long long length, unsigned long long *prefix)
{
    // Explicit casts read the name's bytes as its text, and its length as a count in memory
    const unsigned long long last = length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg,
                                                        .src = (const char *)name, .cap = (size_t)length, .other = "/");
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
int dicom_gather(const EngineIngestTools *tools, const char *path, const ZipArchive *archive, unsigned long long first,
                 unsigned long long count, EngineError *error)
{
    DicomResident *const resident = &g_dicom_resident;
    // The describe keeps the resident for the read of the same series after it, across both calls. No call holds that
    // life, and so the resident goes on the persistent tier. The entries and the errors end with this call: cells of
    // the temporary tier
    resident->slices = (DicomSlice *)platform_cell_cleared((size_t)count + 1u, sizeof(DicomSlice),
                                                           platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    resident->order = (unsigned long long *)platform_cell_cleared((size_t)count + 1u, sizeof(unsigned long long),
                                                                  platform_place_g_program_owner,
                                                                  PLATFORM_TIER_PERSISTENT);
    ZipEntry *const entries = (ZipEntry *)platform_cell_cleared(
        (size_t)count + 1u, sizeof(ZipEntry), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    EngineError *const errors = (EngineError *)platform_cell_cleared(
        (size_t)count + 1u, sizeof(EngineError), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!DICOM_CHECK((resident->slices != NULL) && (resident->order != NULL) && (entries != NULL) && (errors != NULL),
                     &resident->slices, error, ENGINE_ERROR_RESOURCE))
    {
        platform_cell_released(entries, platform_place_g_program_owner);
        platform_cell_released(errors, platform_place_g_program_owner);
        return 0;
    }
    const unsigned char *series = NULL;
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
        if (series == NULL)
        {
            series = entry.name;
            series_length = prefix;
        }
        ok = DICOM_CHECK(
            named && (prefix == series_length) &&
                (EMBED_CALL(memor.cmp, MemoriaCfg, .src = entry.name, .other = series, .bytes = (size_t)prefix) == 0),
            entry.name, error, ENGINE_ERROR_REQUEST);
        DicomSlice *const slice = ok ? &resident->slices[resident->count] : NULL;
        if (!ok)
        {
            continue;
        }
        slice->member = (unsigned char *)platform_cell_taken(
            (size_t)entry.uncompressed + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
        slice->name = (char *)platform_cell_taken((size_t)entry.name_length + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT);
        entries[resident->count] = entry;
        resident->count += 1ULL;
        ok = DICOM_CHECK((slice->member != NULL) && (slice->name != NULL), &entry, error, ENGINE_ERROR_RESOURCE);
        if (!ok)
        {
            continue;
        }
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slice->name, .src = entry.name, .bytes = (size_t)entry.name_length);
        slice->name[entry.name_length] = '\0';
        slice->name_length = entry.name_length;
        slice->member_crc = entry.crc;
        slice->member_bytes = entry.uncompressed;
    }
    ok = ok && DICOM_CHECK(resident->count != 0ULL, archive, error, ENGINE_ERROR_REQUEST);
    ZipSpan span;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &span, .bytes = sizeof(span), .val = 0);
    ok = ok && zip_span_read(tools, path, archive, entries, resident->count, &span, error);
    DicomGatherWork work = {tools, &span, entries, resident->slices, errors};
    if (ok && (tools->each != NULL))
    {
        ok = tools->each(resident->count, dicom_gather_slice, &work);
    }
    for (unsigned long long item = 0ULL; ok && (tools->each == NULL) && (item < resident->count); item += 1ULL)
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

int dicom_gather_file(const EngineIngestTools *tools, const char *path, EngineError *error)
{
    DicomResident *const resident = &g_dicom_resident;
    const long long size = tools->size(path);
    const size_t length = EMBED_CALL(cellul.len, CatenaFinitaCfg, .src = path, .cap = PLATFORM_TEXT_TO_TERMINATOR);
    // the name starts after the path's last slash or backslash
    const size_t name_at =
        length - EMBED_CALL(cellul.span_not_last, CatenaFinitaCfg, .src = path, .cap = length, .other = "/\\");
    // The describe keeps the resident for the read of the same file after it, across both calls. No call holds that
    // life, and so the resident goes on the persistent tier
    resident->slices = (DicomSlice *)platform_cell_cleared(2u, sizeof(DicomSlice), platform_place_g_program_owner,
                                                           PLATFORM_TIER_PERSISTENT);
    resident->order = (unsigned long long *)platform_cell_cleared(2u, sizeof(unsigned long long),
                                                                  platform_place_g_program_owner,
                                                                  PLATFORM_TIER_PERSISTENT);
    int ok = DICOM_CHECK(size >= (long long)(DICOM_PREAMBLE + 4ULL), path, error, ENGINE_ERROR_REQUEST) &&
             DICOM_CHECK((resident->slices != NULL) && (resident->order != NULL), &resident->slices, error,
                         ENGINE_ERROR_RESOURCE);
    DicomSlice *const slice = ok ? &resident->slices[0] : NULL;
    if (ok)
    {
        resident->count = 1ULL;
        slice->member_bytes = (unsigned long long)size;
        slice->name_length = (unsigned long long)(length - name_at);
        slice->member = (unsigned char *)platform_cell_taken((size_t)size + 1u, platform_place_g_program_owner,
                                                             PLATFORM_TIER_PERSISTENT);
        slice->name = (char *)platform_cell_taken((size_t)slice->name_length + 1u, platform_place_g_program_owner,
                                                  PLATFORM_TIER_PERSISTENT);
        ok = DICOM_CHECK((slice->member != NULL) && (slice->name != NULL), slice, error, ENGINE_ERROR_RESOURCE);
    }
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = slice->name, .src = path + name_at,
                   .bytes = (size_t)slice->name_length);
        slice->name[slice->name_length] = '\0';
        EngineFileRange range;
        range.path = path;
        range.offset = 0ULL;
        range.bytes = slice->member_bytes;
        range.out = slice->member;
        ok = DICOM_CHECK(tools->read(&range) == size, path, error, ENGINE_ERROR_REQUEST);
    }
    // the bridge holds the member it writes to this CRC, as it holds a zip's member to the zip's
    slice->member_crc = ok ? zip_crc32(slice->member, slice->member_bytes) : 0ULL;
    return ok && dicom_parse(slice, error) && ((slice->encapsulated == 0u) || dicom_fragments(slice, error));
}

int dicom_agree(EngineError *error)
{
    DicomResident *const resident = &g_dicom_resident;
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

int dicom_sort(EngineError *error)
{
    DicomResident *const resident = &g_dicom_resident;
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
    g_dicom_sorting = resident->slices;
    g_dicom_keyed = resident->keyed;
    {
        // the room of the sort, on the temporary tier, which goes back as the sort ends
        void *const sort_room = platform_cell_taken((unsigned long long)((size_t)resident->count) *
                                                        (unsigned long long)(sizeof(unsigned long long)),
                                                    platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
        (void)EMBED_CALL(memor.sort, MemoriaCfg, .dst = resident->order, .bytes = sizeof(unsigned long long),
                         .scratch = sort_room, .count = (size_t)resident->count, .order = dicom_order_slices);
        platform_cell_released(sort_room, platform_place_g_program_owner);
    }
    g_dicom_sorting = NULL;
    return 1;
}
