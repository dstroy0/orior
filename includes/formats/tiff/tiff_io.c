// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_io.c: errors, file access and directory entries
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

int tiff_fail(TiffFile *file, const char *reason)
{
    file->reason = (file->reason == NULL) ? reason : file->reason;
    return file->reason == NULL;
}

int tiff_fail_number(TiffFile *file, const char *before, unsigned long long number, const char *after)
{
    if (file->reason == NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(file->detail, sizeof(file->detail));
            mmgr_line_put(&buffer_line, before);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, number, 1u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, after);
            (void)mmgr_line_finish(&buffer_line);
        }
        file->reason = file->detail;
    }
    return file->reason == NULL;
}

int tiff_fail_named(TiffFile *file, const char *before, const char *name)
{
    if (file->reason == NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(file->detail, sizeof(file->detail));
            mmgr_line_put(&buffer_line, before);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, name);
            (void)mmgr_line_finish(&buffer_line);
        }
        file->reason = file->detail;
    }
    return file->reason == NULL;
}

int tiff_multiply(TiffFile *file, unsigned long long left, unsigned long long right, unsigned long long *product)
{
    if ((left != 0ULL) && (right > (~0ULL / left)))
    {
        return tiff_fail(file, "a size that does not fit in 64 bits");
    }
    *product = left * right;
    return file->reason == NULL;
}

int tiff_reserve(TiffFile *file, unsigned char **buffer, unsigned long long *capacity, unsigned long long needed)
{
    if ((file->reason != NULL) || ((*buffer != NULL) && (needed <= *capacity)))
    {
        return file->reason == NULL;
    }
    const unsigned long long requested = (needed == 0ULL) ? 1ULL : needed;
    if ((unsigned long long)(size_t)requested != requested)
    {
        return tiff_fail(file, "a buffer larger than this machine can address");
    }
    platform_cell_released(*buffer, platform_place_g_program_owner);
    *buffer = (unsigned char *)platform_cell_taken((size_t)requested, platform_place_g_program_owner, 0);
    *capacity = (*buffer != NULL) ? requested : 0ULL;
    return (*buffer != NULL) ? (file->reason == NULL) : tiff_fail(file, "out of memory");
}

int tiff_fetch(TiffFile *file, unsigned long long offset, unsigned long long bytes, unsigned char *out)
{
    if ((file->reason != NULL) || (bytes == 0ULL))
    {
        return file->reason == NULL;
    }
    if ((offset > file->file_bytes) || (bytes > (file->file_bytes - offset)))
    {
        return tiff_fail(file, "the file ends before data it points to");
    }
    const EngineFileRange range = {file->path, offset, bytes, out};
    const long long got = file->tools->read(&range);
    if ((got < 0LL) || ((unsigned long long)got != bytes))
    {
        return tiff_fail(file, "the reader could not read the file");
    }
    return file->reason == NULL;
}

unsigned long long tiff_unpack(const TiffFile *file, const unsigned char *raw, unsigned int width)
{
    unsigned long long value = 0ULL;
    for (unsigned int position = 0u; position < width; position += 1u)
    {
        const unsigned int shift = file->big_endian ? (8u * (width - 1u - position)) : (8u * position);
        value |= ((unsigned long long)raw[position]) << shift;
    }
    return value;
}

int tiff_open(TiffFile *file, const char *path, const char *member, const EngineIngestTools *tools)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = sizeof(*file), .val = 0);
    file->path = path;
    file->tools = tools;
    if (member != NULL)
    {
        return tiff_fail(file, "a TIFF contains one array, so member must be NULL");
    }
    const long long size = tools->size(path);
    if (size < 8LL)
    {
        return tiff_fail(file, "the file is too short to be a TIFF");
    }
    file->file_bytes = (unsigned long long)size;
    unsigned char header[16u] = {0u};
    if (!tiff_fetch(file, 0ULL, 8ULL, header))
    {
        return file->reason == NULL;
    }
    const unsigned int little = (header[0u] == 'I') && (header[1u] == 'I');
    const unsigned int big = (header[0u] == 'M') && (header[1u] == 'M');
    if (!little && !big)
    {
        return tiff_fail(file, "the file does not begin with a TIFF byte order mark");
    }
    file->big_endian = big;
    const unsigned long long version = tiff_unpack(file, &header[2u], 2u);
    if (version == 42ULL)
    {
        file->first_ifd = tiff_unpack(file, &header[4u], 4u);
    }
    else if (version == 43ULL)
    {
        file->bigtiff = 1u;
        if (!tiff_fetch(file, 0ULL, 16ULL, header))
        {
            return file->reason == NULL;
        }
        if ((tiff_unpack(file, &header[4u], 2u) != 8ULL) || (tiff_unpack(file, &header[6u], 2u) != 0ULL))
        {
            return tiff_fail(file, "a BigTIFF header with an offset size other than 8");
        }
        file->first_ifd = tiff_unpack(file, &header[8u], 8u);
    }
    else
    {
        return tiff_fail_number(file, "TIFF version", version, "is not supported");
    }
    tiff_ifd_full(file, &file->first_ifd);
    return (file->first_ifd == 0ULL) ? tiff_fail(file, "the file has no pages") : (file->reason == NULL);
}

unsigned int tiff_type_bytes(unsigned int type)
{
    return ((type == 1u) || (type == 2u) || (type == 6u) || (type == 7u))                                        ? 1u
           : ((type == 3u) || (type == 8u))                                                                      ? 2u
           : ((type == 4u) || (type == 9u) || (type == 11u) || (type == 13u))                                    ? 4u
           : ((type == 5u) || (type == 10u) || (type == 12u) || (type == 16u) || (type == 17u) || (type == 18u)) ? 8u
                                                                                                                 : 0u;
}

int tiff_entry_bytes(TiffFile *file, const TiffEntry *entry, unsigned long long total, unsigned char *out)
{
    const unsigned int inline_bytes = file->bigtiff ? 8u : 4u;
    if ((file->reason == NULL) && (total <= inline_bytes))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = entry->value, .bytes = (size_t)total);
        return file->reason == NULL;
    }
    return tiff_fetch(file, tiff_unpack(file, entry->value, inline_bytes), total, out);
}

int tiff_entry_integers(TiffFile *file, const TiffEntry *entry, unsigned long long *values, unsigned long long count)
{
    if (file->reason != NULL)
    {
        return file->reason == NULL;
    }
    const unsigned int type = entry->type;
    const unsigned int width = (type == 1u)                       ? 1u
                               : (type == 3u)                     ? 2u
                               : ((type == 4u) || (type == 13u))  ? 4u
                               : ((type == 16u) || (type == 18u)) ? 8u
                                                                  : 0u;
    if (width == 0u)
    {
        return tiff_fail_number(file, "a tag of type", type, "where an integer belongs");
    }
    if (entry->count != count)
    {
        return tiff_fail(file, "a tag contains a different number of values than the image needs");
    }
    if (count > file->file_bytes)
    {
        return tiff_fail(file, "a tag contains more values than the file has bytes");
    }
    unsigned char *const raw = (unsigned char *)values;
    if (!tiff_entry_bytes(file, entry, count * width, raw))
    {
        return file->reason == NULL;
    }
    for (unsigned long long position = count; position > 0ULL; position -= 1ULL)
    {
        const unsigned long long element = position - 1ULL;
        values[element] = tiff_unpack(file, &raw[element * width], width);
    }
    return file->reason == NULL;
}

int tiff_entry_scalar(TiffFile *file, const TiffEntry *entry, unsigned long long fallback, unsigned long long *value)
{
    *value = fallback;
    return entry->present ? tiff_entry_integers(file, entry, value, 1ULL) : (file->reason == NULL);
}

// The offset of the IFD after `ifd`, whatever it holds
static int tiff_ifd_link(TiffFile *file, unsigned long long ifd, unsigned long long *next)
{
    const unsigned int count_bytes = file->bigtiff ? 8u : 2u;
    const unsigned int value_bytes = file->bigtiff ? 8u : 4u;
    const unsigned long long entry_bytes = 4ULL + (2ULL * value_bytes);
    unsigned char raw[8u] = {0u};
    *next = 0ULL;
    if (!tiff_fetch(file, ifd, count_bytes, raw))
    {
        return file->reason == NULL;
    }
    const unsigned long long entries = tiff_unpack(file, raw, count_bytes);
    if ((entries == 0ULL) || (entries > TIFF_ENTRIES_MAX))
    {
        return tiff_fail(file, "an IFD with no tags, or more tags than any image has");
    }
    if (!tiff_fetch(file, ifd + count_bytes + (entries * entry_bytes), value_bytes, raw))
    {
        return file->reason == NULL;
    }
    *next = tiff_unpack(file, raw, value_bytes);
    return file->reason == NULL;
}

// 1 where the IFD is no page of the array: a reduced-resolution version of another image (NewSubfileType bit 0), or
// a transparency mask (bit 2). SubfileType 2, the field NewSubfileType replaces, also marks a reduced image (TIFF 6.0,
// Section 8). A cloud-optimized GeoTIFF keeps its overviews thus, and a DNG its preview
static int tiff_ifd_reduced(TiffFile *file, unsigned long long ifd, unsigned int *reduced)
{
    const unsigned int count_bytes = file->bigtiff ? 8u : 2u;
    const unsigned int value_bytes = file->bigtiff ? 8u : 4u;
    const unsigned long long entry_bytes = 4ULL + (2ULL * value_bytes);
    unsigned char raw[20u] = {0u};
    *reduced = 0u;
    if (!tiff_fetch(file, ifd, count_bytes, raw))
    {
        return file->reason == NULL;
    }
    const unsigned long long entries = tiff_unpack(file, raw, count_bytes);
    if ((entries == 0ULL) || (entries > TIFF_ENTRIES_MAX))
    {
        return tiff_fail(file, "an IFD with no tags, or more tags than any image has");
    }
    // The entries of an IFD sort by tag (TIFF 6.0, Section 2). The walk thus stops at the first tag past 255
    for (unsigned long long entry = 0ULL; entry < entries; entry += 1ULL)
    {
        if (!tiff_fetch(file, ifd + count_bytes + (entry * entry_bytes), entry_bytes, raw))
        {
            return file->reason == NULL;
        }
        const unsigned long long tag = tiff_unpack(file, raw, 2u);
        if (tag > 255ULL)
        {
            break;
        }
        TiffEntry value;
        EMBED_CALL(memor.set, MemoriaCfg, .dst = &value, .bytes = sizeof(value), .val = 0);
        value.present = 1u;
        value.type = (unsigned int)tiff_unpack(file, &raw[2u], 2u);
        value.count = tiff_unpack(file, &raw[4u], value_bytes);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = value.value, .src = &raw[4u + value_bytes], .bytes = value_bytes);
        unsigned long long kind = 0ULL;
        if (((tag == 254ULL) || (tag == 255ULL)) && !tiff_entry_scalar(file, &value, 0ULL, &kind))
        {
            return file->reason == NULL;
        }
        *reduced |= ((tag == 254ULL) && ((kind & 5ULL) != 0ULL)) ? 1u : 0u;
        *reduced |= ((tag == 255ULL) && (kind == 2ULL)) ? 1u : 0u;
    }
    return file->reason == NULL;
}

int tiff_ifd_full(TiffFile *file, unsigned long long *ifd)
{
    // a chain of reduced IFDs as long as an IFD's tag count bound is broken, or it loops
    for (unsigned long long skipped = 0ULL; (file->reason == NULL) && (*ifd != 0ULL); skipped += 1ULL)
    {
        unsigned int reduced = 0u;
        if (skipped > TIFF_ENTRIES_MAX)
        {
            return tiff_fail(file, "a chain of reduced-resolution pages that does not end");
        }
        if (!tiff_ifd_reduced(file, *ifd, &reduced) || (reduced == 0u))
        {
            return file->reason == NULL;
        }
        tiff_ifd_link(file, *ifd, ifd);
    }
    return file->reason == NULL;
}

int tiff_ifd_next(TiffFile *file, unsigned long long ifd, unsigned long long *next)
{
    return tiff_ifd_link(file, ifd, next) && tiff_ifd_full(file, next);
}
