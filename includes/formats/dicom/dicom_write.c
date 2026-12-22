// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_write.c: a member of a series written again from a crystal, byte for byte: the bridge from the crystal to its
// DICOM parent
#include "../../codecs/ljpeg/ljpeg.h"
#include "../../platform/platform.h"
#include "dicom_internal.h"
#include "memoria_operor/memoria_operor.h"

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
    unsigned char *const words = (unsigned char *)platform_cell_taken((size_t)pixel_bytes + 1u,
                                                                      platform_place_g_program_owner,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned char *const stream = (unsigned char *)platform_cell_taken((size_t)stream_bytes + 1u,
                                                                       platform_place_g_program_owner,
                                                                       PLATFORM_TIER_TEMPORARY);
    int ok = DICOM_CHECK((words != NULL) && (stream != NULL), part, error, ENGINE_ERROR_RESOURCE) &&
             DICOM_CHECK(region <= room, part, error, ENGINE_ERROR_REQUEST);
    if (ok)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = words, .src = pixels, .bytes = (size_t)pixel_bytes);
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
        const char *reason = NULL;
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
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = stream + taken, .bytes = (size_t)length);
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
    if (!DICOM_CHECK((pixels != NULL) && (before <= kept) && (before <= whole) && (whole <= capacity) &&
                         dicom_number_get(bytes, kept, &at, &part_bytes) && (part_bytes <= (kept - at)),
                     side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned long long after_at = at + part_bytes;
    const unsigned long long after = kept - after_at;
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (size_t)before);
    // the words of the slice come from the elements before its pixel data, which the bytes before the frame hold.
    // The parse stops at the pixel data element's header. It measures a stated length against the member's whole
    // bytes, the room that `out` holds
    DicomSlice head;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &head, .bytes = sizeof(head), .val = 0);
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
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before + region, .src = bytes + after_at, .bytes = (size_t)after);
    // the parse of the member gives its fragments again where the read found them
    DicomSlice slice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &slice, .bytes = sizeof(slice), .val = 0);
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
    if (!DICOM_CHECK((side != NULL) && (out != NULL) && (leaf < side->leaves), side, error, ENGINE_ERROR_REQUEST))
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
                         (stored || (pixels != NULL)),
                     side, error, ENGINE_ERROR_REQUEST))
    {
        return -1LL;
    }
    const unsigned char *const bytes = side->bytes + start;
    if (stored)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (size_t)whole);
        return (long long)whole;
    }
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = bytes, .bytes = (size_t)before);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before, .src = pixels, .bytes = (size_t)pixel_bytes);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + before + pixel_bytes, .src = bytes + before,
               .bytes = (size_t)(kept - before));
    // The parse of the member gives its words again, from the side bytes before its pixels. Its pixels must lie where
    // the read found them and be as many as the slice's
    DicomSlice slice;
    EMBED_CALL(memor.set, MemoriaCfg, .dst = &slice, .bytes = sizeof(slice), .val = 0);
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
