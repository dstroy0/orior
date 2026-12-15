// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// dicom_write.c: a member of a series written again from a crystal, byte for byte: the bridge from the crystal to its
// DICOM parent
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
        unsigned long long word = 0ULL;
        for (unsigned int place = element_bytes; place > 0u; place -= 1u)
        {
            word = (word << 8u) | (unsigned long long)at[place - 1u];
        }
        const unsigned long long raised = (word << low) & width_mask;
        for (unsigned int place = 0u; place < element_bytes; place += 1u)
        {
            // the call takes one byte of the raised word whole
            at[place] = (unsigned char)((raised >> (8u * place)) & 0xFFULL);
        }
    }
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
    const int stored = side->pixel_stored[leaf] != 0ULL;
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
        !DICOM_CHECK((slice.pixel_at == before) && (slice.pixel_bytes == pixel_bytes), out, error,
                     ENGINE_ERROR_LOGIC))
    {
        return -1LL;
    }
    if (slice.pixel_representation != 0u)
    {
        dicom_fields_raised(&slice, out + before);
    }
    return (long long)whole;
}
