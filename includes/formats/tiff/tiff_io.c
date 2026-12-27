// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// tiff_io.c: errors, file access and directory entries
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "tiff_internal.h"

int tiff_fail(TiffFile *file, const char *reason)
{
    file->reason = (file->reason == EMBED_NULL) ? reason : file->reason;
    return file->reason == EMBED_NULL;
}

int tiff_fail_number(TiffFile *file, const char *before, unsigned long long number, const char *after)
{
    if (file->reason == EMBED_NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(file->detail, EMBED_SIZEOF(file->detail));
            mmgr_line_put(&buffer_line, before);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_decimal(&buffer_line, number, 1u);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, after);
            (void)mmgr_line_finish(&buffer_line);
        }
        file->reason = file->detail;
    }
    return file->reason == EMBED_NULL;
}

int tiff_fail_named(TiffFile *file, const char *before, const char *name)
{
    if (file->reason == EMBED_NULL)
    {
        {
            VerbaLinea buffer_line = mmgr_line_over(file->detail, EMBED_SIZEOF(file->detail));
            mmgr_line_put(&buffer_line, before);
            mmgr_line_put(&buffer_line, " ");
            mmgr_line_put(&buffer_line, name);
            (void)mmgr_line_finish(&buffer_line);
        }
        file->reason = file->detail;
    }
    return file->reason == EMBED_NULL;
}

int tiff_multiply(TiffFile *file, unsigned long long left, unsigned long long right, unsigned long long *product)
{
    if ((left != 0ULL) && (right > (~0ULL / left)))
    {
        return tiff_fail(file, "a size that does not fit in 64 bits");
    }
    *product = left * right;
    return file->reason == EMBED_NULL;
}

int tiff_reserve(TiffFile *file, unsigned char **buffer, unsigned long long *capacity, unsigned long long needed)
{
    if ((file->reason != EMBED_NULL) || ((*buffer != EMBED_NULL) && (needed <= *capacity)))
    {
        return file->reason == EMBED_NULL;
    }
    const unsigned long long requested = (needed == 0ULL) ? 1ULL : needed;
    if ((unsigned long long)(embed_word)requested != requested)
    {
        return tiff_fail(file, "a buffer larger than this machine can address");
    }
    platform_cell_released(*buffer, platform_place_g_program_owner);
    // the file keeps the buffer until its read ends, within one call: a cell of the temporary tier
    *buffer = (unsigned char *)platform_cell_taken((embed_word)requested, platform_place_g_program_owner,
                                                   PLATFORM_TIER_TEMPORARY);
    *capacity = (*buffer != EMBED_NULL) ? requested : 0ULL;
    return (*buffer != EMBED_NULL) ? (file->reason == EMBED_NULL) : tiff_fail(file, "out of memory");
}

// The bytes from `offset` read from the kept bytes, a run between two holes at a time. The tags of a file never lie
// in its chunks, and a fetch that reaches a hole fails
static int tiff_fetch_kept(TiffFile *file, unsigned long long offset, unsigned long long bytes, unsigned char *out)
{
    // the first hole that ends past `offset`
    unsigned long long hole = 0ULL;
    unsigned long long high = file->hole_count;
    while (hole < high)
    {
        const unsigned long long middle = hole + ((high - hole) / 2ULL);
        const unsigned int before = (file->holes[middle].offset + file->holes[middle].bytes) <= offset;
        hole = before ? (middle + 1ULL) : hole;
        high = before ? high : middle;
    }
    unsigned long long at = offset;
    unsigned long long put = 0ULL;
    while ((file->reason == EMBED_NULL) && (put < bytes))
    {
        if ((hole < file->hole_count) && (file->holes[hole].offset <= at))
        {
            return tiff_fail(file, "a tag points into a strip or tile");
        }
        const unsigned long long run_end = (hole < file->hole_count) ? file->holes[hole].offset : file->file_bytes;
        const unsigned long long held = (hole < file->hole_count) ? file->holes[hole].held_before : file->held;
        const unsigned long long run = ((run_end - at) < (bytes - put)) ? (run_end - at) : (bytes - put);
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out + put, .src = file->kept + (at - held), .bytes = (embed_word)run);
        put += run;
        at += run;
    }
    return file->reason == EMBED_NULL;
}

int tiff_fetch(TiffFile *file, unsigned long long offset, unsigned long long bytes, unsigned char *out)
{
    if ((file->reason != EMBED_NULL) || (bytes == 0ULL))
    {
        return file->reason == EMBED_NULL;
    }
    if ((offset > file->file_bytes) || (bytes > (file->file_bytes - offset)))
    {
        return tiff_fail(file, "the file ends before data it points to");
    }
    if (file->image != EMBED_NULL)
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = file->image + offset, .bytes = (embed_word)bytes);
        return file->reason == EMBED_NULL;
    }
    if (file->kept != EMBED_NULL)
    {
        return tiff_fetch_kept(file, offset, bytes, out);
    }
    const EngineFileRange range = {file->path, offset, bytes, out};
    const long long got = file->tools->read(&range);
    if ((got < 0LL) || ((unsigned long long)got != bytes))
    {
        return tiff_fail(file, "the reader could not read the file");
    }
    return file->reason == EMBED_NULL;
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

// The lossless JPEG rules of the file. A DNG file names its version in its first IFD. Writers of a version under
// 1.1.0.0 coded difference category 16 with 16 extra bits (DNG 1.7.1.0, Compatibility Issue 2)
static int tiff_rules(TiffFile *file, unsigned long long ifd)
{
    TiffEntry version;
    if (!tiff_ifd_tag(file, ifd, TIFF_TAG_DNG_VERSION, &version) || !version.present)
    {
        return file->reason == EMBED_NULL;
    }
    unsigned char bytes[4u] = {0u};
    if ((version.type != 1u) || (version.count != 4ULL))
    {
        return tiff_fail(file, "a DNGVersion that is not 4 bytes");
    }
    tiff_entry_bytes(file, &version, 4ULL, bytes);
    file->rules.category_16_bits = ((bytes[0u] == 1u) && (bytes[1u] == 0u)) ? 16u : 0u;
    return file->reason == EMBED_NULL;
}

static int tiff_header(TiffFile *file)
{
    unsigned char header[16u] = {0u};
    if (!tiff_fetch(file, 0ULL, 8ULL, header))
    {
        return file->reason == EMBED_NULL;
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
            return file->reason == EMBED_NULL;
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
    tiff_rules(file, file->first_ifd);
    tiff_ifd_full(file, &file->first_ifd);
    return (file->first_ifd == 0ULL) ? tiff_fail(file, "the file has no pages") : (file->reason == EMBED_NULL);
}

int tiff_open(TiffFile *file, const char *path, const char *member, const EngineIngestTools *tools)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
    file->path = path;
    file->tools = tools;
    if (member != EMBED_NULL)
    {
        return tiff_fail(file, "a TIFF contains one array, so member must be NULL");
    }
    const long long size = tools->size(path);
    if (size < 8LL)
    {
        return tiff_fail(file, "the file is too short to be a TIFF");
    }
    file->file_bytes = (unsigned long long)size;
    return tiff_header(file);
}

int tiff_open_image(TiffFile *file, unsigned char *image, unsigned long long bytes)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
    file->image = image;
    file->file_bytes = bytes;
    if (bytes < 8ULL)
    {
        return tiff_fail(file, "the file is too short to be a TIFF");
    }
    return tiff_header(file);
}

int tiff_open_kept(TiffFile *file, const unsigned char *kept, const TiffHole *holes, unsigned long long count,
                   unsigned long long held, unsigned long long whole)
{
    EMBED_CALL(memor.set, MemoriaCfg, .dst = file, .bytes = EMBED_SIZEOF(*file), .val = 0);
    file->kept = kept;
    file->holes = holes;
    file->hole_count = count;
    file->held = held;
    file->file_bytes = whole;
    if (whole < 8ULL)
    {
        return tiff_fail(file, "the file is too short to be a TIFF");
    }
    return tiff_header(file);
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
    if ((file->reason == EMBED_NULL) && (total <= inline_bytes))
    {
        EMBED_CALL(memor.cpy, MemoriaCfg, .dst = out, .src = entry->value, .bytes = (embed_word)total);
        return file->reason == EMBED_NULL;
    }
    return tiff_fetch(file, tiff_unpack(file, entry->value, inline_bytes), total, out);
}

int tiff_entry_integers(TiffFile *file, const TiffEntry *entry, unsigned long long *values, unsigned long long count)
{
    if (file->reason != EMBED_NULL)
    {
        return file->reason == EMBED_NULL;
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
        return file->reason == EMBED_NULL;
    }
    for (unsigned long long position = count; position > 0ULL; position -= 1ULL)
    {
        const unsigned long long element = position - 1ULL;
        values[element] = tiff_unpack(file, &raw[element * width], width);
    }
    return file->reason == EMBED_NULL;
}

int tiff_entry_scalar(TiffFile *file, const TiffEntry *entry, unsigned long long fallback, unsigned long long *value)
{
    *value = fallback;
    return entry->present ? tiff_entry_integers(file, entry, value, 1ULL) : (file->reason == EMBED_NULL);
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
        return file->reason == EMBED_NULL;
    }
    const unsigned long long entries = tiff_unpack(file, raw, count_bytes);
    if ((entries == 0ULL) || (entries > TIFF_ENTRIES_MAX))
    {
        return tiff_fail(file, "an IFD with no tags, or more tags than any image has");
    }
    if (!tiff_fetch(file, ifd + count_bytes + (entries * entry_bytes), value_bytes, raw))
    {
        return file->reason == EMBED_NULL;
    }
    *next = tiff_unpack(file, raw, value_bytes);
    return file->reason == EMBED_NULL;
}

// The entries of the tags `tags` in the IFD at `ifd`, each not present where the IFD lacks it. TIFF 6.0 (Section 2)
// sorts an IFD's entries by tag, but some writers do not: a MADV camera puts EXIF tags first. The walk thus reads the
// whole table, in one fetch, and takes no order
static int tiff_ifd_find(TiffFile *file, unsigned long long ifd, const unsigned long long *tags, unsigned int count,
                         TiffEntry *found)
{
    const unsigned int count_bytes = file->bigtiff ? 8u : 2u;
    const unsigned int value_bytes = file->bigtiff ? 8u : 4u;
    const unsigned long long entry_bytes = 4ULL + (2ULL * value_bytes);
    unsigned char head[8u] = {0u};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = found, .bytes = count * EMBED_SIZEOF(*found), .val = 0);
    if (!tiff_fetch(file, ifd, count_bytes, head))
    {
        return file->reason == EMBED_NULL;
    }
    const unsigned long long entries = tiff_unpack(file, head, count_bytes);
    if ((entries == 0ULL) || (entries > TIFF_ENTRIES_MAX))
    {
        return tiff_fail(file, "an IFD with no tags, or more tags than any image has");
    }
    unsigned char *const table = (unsigned char *)platform_cell_taken(
        (embed_word)(entries * entry_bytes), platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (table == EMBED_NULL)
    {
        return tiff_fail(file, "out of memory");
    }
    if (tiff_fetch(file, ifd + count_bytes, entries * entry_bytes, table))
    {
        for (unsigned long long at = 0ULL; at < entries; at += 1ULL)
        {
            const unsigned char *const raw = &table[at * entry_bytes];
            const unsigned long long tag = tiff_unpack(file, raw, 2u);
            for (unsigned int wanted = 0u; wanted < count; wanted += 1u)
            {
                if ((tag == tags[wanted]) && !found[wanted].present)
                {
                    found[wanted].present = 1u;
                    found[wanted].type = (unsigned int)tiff_unpack(file, &raw[2u], 2u);
                    found[wanted].count = tiff_unpack(file, &raw[4u], value_bytes);
                    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = found[wanted].value, .src = &raw[4u + value_bytes],
                               .bytes = value_bytes);
                }
            }
        }
    }
    platform_cell_released(table, platform_place_g_program_owner);
    return file->reason == EMBED_NULL;
}

int tiff_ifd_tag(TiffFile *file, unsigned long long ifd, unsigned long long tag, TiffEntry *entry)
{
    return tiff_ifd_find(file, ifd, &tag, 1u, entry);
}

// 1 where the IFD is no page of the array: a reduced-resolution version of another image (NewSubfileType bit 0), or
// a transparency mask (bit 2). SubfileType 2, the field NewSubfileType replaces, also marks a reduced image (TIFF 6.0,
// Section 8). A cloud-optimized GeoTIFF keeps its overviews thus, and a DNG its preview. An IFD with no ImageWidth
// holds no image at all: some DNG writers chain their EXIF IFD after the raw image
static int tiff_ifd_reduced(TiffFile *file, unsigned long long ifd, unsigned int *reduced)
{
    static const unsigned long long tags[3u] = {254ULL, 255ULL, 256ULL};
    TiffEntry found[3u];
    unsigned long long new_kind = 0ULL;
    unsigned long long old_kind = 0ULL;
    *reduced = 0u;
    if (!tiff_ifd_find(file, ifd, tags, 3u, found) || !tiff_entry_scalar(file, &found[0u], 0ULL, &new_kind) ||
        !tiff_entry_scalar(file, &found[1u], 0ULL, &old_kind))
    {
        return file->reason == EMBED_NULL;
    }
    *reduced = (((new_kind & 5ULL) != 0ULL) || (old_kind == 2ULL) || !found[2u].present) ? 1u : 0u;
    return file->reason == EMBED_NULL;
}

// The first SubIFD (tag 330) of the IFD at `ifd` whose NewSubfileType is 0, or 0. A DNG file keeps a preview as its
// first IFD, and its raw image in a SubIFD of it. The raw image of the highest resolution has NewSubFileType 0. A
// depth map (8) or an enhanced image (16) is no reduced image, but no raw image either (DNG 1.7.1.0, Chapter 2,
// "SubIFD Trees", and Chapter 3, "NewSubFileType")
static int tiff_ifd_sub_full(TiffFile *file, unsigned long long ifd, unsigned long long *sub)
{
    TiffEntry entry;
    TiffEntry kind_entry;
    *sub = 0ULL;
    if (!tiff_ifd_tag(file, ifd, TIFF_TAG_SUB_IFDS, &entry) || !entry.present)
    {
        return file->reason == EMBED_NULL;
    }
    if ((entry.count == 0ULL) || (entry.count > TIFF_SUB_IFDS_MAX))
    {
        return tiff_fail_number(file, "a SubIFDs tag of", entry.count, "IFDs");
    }
    unsigned long long offsets[TIFF_SUB_IFDS_MAX];
    tiff_entry_integers(file, &entry, offsets, entry.count);
    for (unsigned long long at = 0ULL; (file->reason == EMBED_NULL) && (at < entry.count); at += 1ULL)
    {
        unsigned long long kind = 1ULL;
        if (tiff_ifd_tag(file, offsets[at], 254ULL, &kind_entry) && tiff_entry_scalar(file, &kind_entry, 0ULL, &kind) &&
            (kind == 0ULL))
        {
            *sub = offsets[at];
            break;
        }
    }
    return file->reason == EMBED_NULL;
}

int tiff_ifd_full(TiffFile *file, unsigned long long *ifd)
{
    // a chain of reduced IFDs as long as an IFD's tag count bound is broken, or it loops
    for (unsigned long long skipped = 0ULL; (file->reason == EMBED_NULL) && (*ifd != 0ULL); skipped += 1ULL)
    {
        unsigned int reduced = 0u;
        unsigned long long sub = 0ULL;
        if (skipped > TIFF_ENTRIES_MAX)
        {
            return tiff_fail(file, "a chain of reduced-resolution pages that does not end");
        }
        if (!tiff_ifd_reduced(file, *ifd, &reduced) || (reduced == 0u) || !tiff_ifd_sub_full(file, *ifd, &sub))
        {
            return file->reason == EMBED_NULL;
        }
        if (sub != 0ULL)
        {
            *ifd = sub;
            return file->reason == EMBED_NULL;
        }
        tiff_ifd_link(file, *ifd, ifd);
    }
    return file->reason == EMBED_NULL;
}

int tiff_ifd_next(TiffFile *file, unsigned long long ifd, unsigned long long *next)
{
    return tiff_ifd_link(file, ifd, next) && tiff_ifd_full(file, next);
}

int tiff_ifd_overview(TiffFile *file, unsigned long long ifd, unsigned long long *next)
{
    static const unsigned long long tags[3u] = {254ULL, 255ULL, 256ULL};
    TiffEntry found[3u];
    unsigned long long new_kind = 0ULL;
    unsigned long long old_kind = 0ULL;
    if (!tiff_ifd_link(file, ifd, next) || (*next == 0ULL) || !tiff_ifd_find(file, *next, tags, 3u, found) ||
        !tiff_entry_scalar(file, &found[0u], 0ULL, &new_kind) || !tiff_entry_scalar(file, &found[1u], 0ULL, &old_kind))
    {
        *next = 0ULL;
        return file->reason == EMBED_NULL;
    }
    // a mask (bit 2) is no overview, though it may also carry the reduced bit (TIFF 6.0, Section 8)
    const unsigned int reduced = ((new_kind & 1ULL) != 0ULL) || (old_kind == 2ULL);
    *next = (reduced && ((new_kind & 4ULL) == 0ULL) && found[2u].present) ? *next : 0ULL;
    return file->reason == EMBED_NULL;
}
