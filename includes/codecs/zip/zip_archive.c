// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// zip_archive.c: the open of an archive and the walk of its entries
#include "../../platform/platform.h"
#include "memoria_operor/memoria_operor.h"
#include "zip_internal.h"

static const unsigned char zip_central[4u] = {'P', 'K', 0x01u, 0x02u};

static const unsigned char zip_end[4u] = {'P', 'K', 0x05u, 0x06u};

static const unsigned char zip_wide_end[4u] = {'P', 'K', 0x06u, 0x06u};

static const unsigned char zip_wide_locator[4u] = {'P', 'K', 0x06u, 0x07u};

int zip_fits_memory(unsigned long long bytes)
{
    // narrowing to embed_word and widening back is the test: the count survives only when it fits memory
    return ((unsigned long long)(embed_word)bytes == bytes) ? 1 : 0;
}

int zip_fetch(const EngineIngestTools *tools, const char *path, unsigned long long offset, unsigned long long bytes,
              unsigned char *out)
{
    if (bytes == 0ULL)
    {
        return 1;
    }
    const EngineFileRange range = {path, offset, bytes, out};
    const long long got = tools->read(&range);
    // a non-negative long long count converts to unsigned long long exactly
    return ((got >= 0LL) && ((unsigned long long)got == bytes)) ? 1 : 0;
}

int zip_archive_open(const EngineIngestTools *tools, const char *path, ZipArchive *archive, EngineError *error)
{
    if (error == EMBED_NULL)
    {
        return 0;
    }
    if (!ZIP_CHECK((tools != EMBED_NULL) && (tools->read != EMBED_NULL) && (tools->size != EMBED_NULL) &&
                       (path != EMBED_NULL) && (archive != EMBED_NULL),
                   &archive, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = archive, .bytes = EMBED_SIZEOF(*archive), .val = 0);
    const long long size = tools->size(path);
    if (!ZIP_IO(size >= 0LL, path, error) || !ZIP_CHECK(size >= 22LL, path, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    // a non-negative long long size converts to unsigned long long exactly
    const unsigned long long file_bytes = (unsigned long long)size;
    const unsigned long long tail_bytes = (file_bytes < ZIP_TAIL_CAPACITY) ? file_bytes : ZIP_TAIL_CAPACITY;
    unsigned char *const tail =
        platform_cell_taken((embed_word)tail_bytes, platform_place_g_program_owner, PLATFORM_TIER_TEMPORARY);
    if (!ZIP_CHECK(tail != EMBED_NULL, &tail_bytes, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    const unsigned long long tail_start = file_bytes - tail_bytes;
    unsigned long long record = tail_bytes;
    if (!ZIP_IO(zip_fetch(tools, path, tail_start, tail_bytes, tail), tail, error))
    {
        platform_cell_released(tail, platform_place_g_program_owner);
        return 0;
    }
    for (unsigned long long at = tail_bytes - 21ULL; (record == tail_bytes) && (at > 0ULL); at -= 1ULL)
    {
        const unsigned char *const candidate = tail + at - 1ULL;
        const int signed_here = (EMBED_CALL(memor.cmp, MemoriaCfg, .src = candidate, .other = zip_end,
                                            .bytes = EMBED_SIZEOF(zip_end)) == 0);
        record = (signed_here && ((at - 1ULL + 22ULL +
                                   EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = candidate + 20u,
                                              .width = MMGR_ENDIAN_16)) == tail_bytes))
                     ? (at - 1ULL)
                     : record;
    }
    if (!ZIP_CHECK(record != tail_bytes, path, error, ENGINE_ERROR_REQUEST))
    {
        platform_cell_released(tail, platform_place_g_program_owner);
        return 0;
    }
    const unsigned char *const end = tail + record;
    unsigned long long disk = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 4u, .width = MMGR_ENDIAN_16);
    unsigned long long directory_disk =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 6u, .width = MMGR_ENDIAN_16);
    unsigned long long disk_entries =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 8u, .width = MMGR_ENDIAN_16);
    unsigned long long entries = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 10u, .width = MMGR_ENDIAN_16);
    unsigned long long directory_bytes =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 12u, .width = MMGR_ENDIAN_32);
    unsigned long long directory_offset =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = end + 16u, .width = MMGR_ENDIAN_32);
    const unsigned long long end_offset = tail_start + record;
    platform_cell_released(tail, platform_place_g_program_owner);
    unsigned char locator[20u];
    const int located = (end_offset >= 20ULL) && zip_fetch(tools, path, end_offset - 20ULL, 20ULL, locator) &&
                        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = locator, .other = zip_wide_locator,
                                    .bytes = EMBED_SIZEOF(zip_wide_locator)) == 0);
    if (located)
    {
        const unsigned long long record_offset =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = locator + 8u, .width = MMGR_ENDIAN_64);
        unsigned char wide[56u];
        if (!ZIP_CHECK(
                (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = locator + 4u, .width = MMGR_ENDIAN_32) == 0ULL) &&
                    (EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = locator + 16u, .width = MMGR_ENDIAN_32) <=
                     1ULL) &&
                    (record_offset <= end_offset) && ((end_offset - record_offset) >= 56ULL),
                locator, error, ENGINE_ERROR_REQUEST) ||
            !ZIP_IO(zip_fetch(tools, path, record_offset, 56ULL, wide), wide, error) ||
            !ZIP_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = wide, .other = zip_wide_end,
                                  .bytes = EMBED_SIZEOF(zip_wide_end)) == 0,
                       wide, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        disk = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 16u, .width = MMGR_ENDIAN_32);
        directory_disk = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 20u, .width = MMGR_ENDIAN_32);
        disk_entries = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 24u, .width = MMGR_ENDIAN_64);
        entries = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 32u, .width = MMGR_ENDIAN_64);
        directory_bytes = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 40u, .width = MMGR_ENDIAN_64);
        directory_offset = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = wide + 48u, .width = MMGR_ENDIAN_64);
    }
    else if (!ZIP_CHECK((entries != ZIP_HALF) && (directory_bytes != ZIP_WORD) && (directory_offset != ZIP_WORD), path,
                        error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    if (!ZIP_CHECK((disk == 0ULL) && (directory_disk == 0ULL) && (disk_entries == entries) &&
                       (directory_offset <= file_bytes) && (directory_bytes <= (file_bytes - directory_offset)) &&
                       (entries <= (directory_bytes / 46ULL)),
                   path, error, ENGINE_ERROR_REQUEST) ||
        !ZIP_CHECK(zip_fits_memory(directory_bytes + 1ULL), &directory_bytes, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    // The cache of the archive keeps its directory across the calls that read its members, and no call holds that life.
    // The directory thus goes on the persistent tier
    unsigned char *const directory =
        platform_cell_taken((embed_word)directory_bytes + 1u, platform_place_g_program_owner, PLATFORM_TIER_PERSISTENT);
    if (!ZIP_CHECK(directory != EMBED_NULL, &directory_bytes, error, ENGINE_ERROR_RESOURCE))
    {
        return 0;
    }
    if (!ZIP_IO(zip_fetch(tools, path, directory_offset, directory_bytes, directory), directory, error))
    {
        platform_cell_released(directory, platform_place_g_program_owner);
        return 0;
    }
    archive->directory = directory;
    archive->directory_bytes = directory_bytes;
    archive->entries = entries;
    archive->file_bytes = file_bytes;
    return 1;
}

void zip_archive_release(ZipArchive *archive)
{
    platform_cell_released(archive->directory, platform_place_g_program_owner);
    platform_cell_released(archive->entry_at, platform_place_g_program_owner);
    EMBED_CALL(memor.set, MemoriaCfg, .dst = archive, .bytes = EMBED_SIZEOF(*archive), .val = 0);
}

int zip_entry_next(const ZipArchive *archive, unsigned long long *at, ZipEntry *entry, EngineError *error)
{
    const unsigned long long start = *at;
    if (!ZIP_CHECK((start <= archive->directory_bytes) && ((archive->directory_bytes - start) >= 46ULL), at, error,
                   ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned char *const fixed = archive->directory + start;
    if (!ZIP_CHECK(EMBED_CALL(memor.cmp, MemoriaCfg, .src = fixed, .other = zip_central,
                              .bytes = EMBED_SIZEOF(zip_central)) == 0,
                   fixed, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    const unsigned long long name_length =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 28u, .width = MMGR_ENDIAN_16);
    const unsigned long long extra_length =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 30u, .width = MMGR_ENDIAN_16);
    const unsigned long long comment_length =
        EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 32u, .width = MMGR_ENDIAN_16);
    const unsigned long long total = 46ULL + name_length + extra_length + comment_length;
    if (!ZIP_CHECK(total <= (archive->directory_bytes - start), fixed, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    ZipEntry parsed = zip_empty_entry;
    parsed.name = fixed + 46u;
    parsed.name_length = name_length;
    parsed.flags = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 8u, .width = MMGR_ENDIAN_16);
    parsed.method = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 10u, .width = MMGR_ENDIAN_16);
    parsed.crc = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 16u, .width = MMGR_ENDIAN_32);
    parsed.compressed = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 20u, .width = MMGR_ENDIAN_32);
    parsed.uncompressed = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 24u, .width = MMGR_ENDIAN_32);
    parsed.local_offset = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 42u, .width = MMGR_ENDIAN_32);
    unsigned long long disk = EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = fixed + 34u, .width = MMGR_ENDIAN_16);
    const int wide_uncompressed = (parsed.uncompressed == ZIP_WORD);
    const int wide_compressed = (parsed.compressed == ZIP_WORD);
    const int wide_offset = (parsed.local_offset == ZIP_WORD);
    const int wide_disk = (disk == ZIP_HALF);
    unsigned int widened = 0u;
    const unsigned char *const extra = fixed + 46u + name_length;
    unsigned long long walk = 0ULL;
    while ((extra_length - walk) >= 4ULL)
    {
        const unsigned long long identity =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = extra + walk, .width = MMGR_ENDIAN_16);
        const unsigned long long size =
            EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = extra + walk + 2u, .width = MMGR_ENDIAN_16);
        if (!ZIP_CHECK(size <= (extra_length - walk - 4ULL), extra, error, ENGINE_ERROR_REQUEST))
        {
            return 0;
        }
        if ((identity == 1ULL) && (widened == 0u))
        {
            const unsigned char *const field = extra + walk + 4u;
            const unsigned long long needed = (wide_uncompressed ? 8ULL : 0ULL) + (wide_compressed ? 8ULL : 0ULL) +
                                              (wide_offset ? 8ULL : 0ULL) + (wide_disk ? 4ULL : 0ULL);
            if (!ZIP_CHECK(needed <= size, field, error, ENGINE_ERROR_REQUEST))
            {
                return 0;
            }
            unsigned long long place = 0ULL;
            parsed.uncompressed = wide_uncompressed ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = field + place,
                                                                 .width = MMGR_ENDIAN_64)
                                                    : parsed.uncompressed;
            place += wide_uncompressed ? 8ULL : 0ULL;
            parsed.compressed = wide_compressed ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = field + place,
                                                             .width = MMGR_ENDIAN_64)
                                                : parsed.compressed;
            place += wide_compressed ? 8ULL : 0ULL;
            parsed.local_offset =
                wide_offset ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = field + place, .width = MMGR_ENDIAN_64)
                            : parsed.local_offset;
            place += wide_offset ? 8ULL : 0ULL;
            disk = wide_disk ? EMBED_CALL(parva_extremitas.rd, EndianCfg, .src = field + place, .width = MMGR_ENDIAN_32)
                             : disk;
            widened = 1u;
        }
        walk += 4ULL + size;
    }
    if (!ZIP_CHECK(((!wide_uncompressed && !wide_compressed && !wide_offset && !wide_disk) || (widened != 0u)) &&
                       (disk == 0ULL),
                   fixed, error, ENGINE_ERROR_REQUEST))
    {
        return 0;
    }
    *at = start + total;
    *entry = parsed;
    return 1;
}
