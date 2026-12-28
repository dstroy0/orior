// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_archive.c: the zip reader of base with the reads of the platform and the decoder of deflate. One walk of the
// directory counts the texts, and a second keeps them
#include "text_archive.h"
#include "codecs/inflate/inflate.h"
#include "memoria_operor/memoria_operor.h"
#include "platform/platform.h"

#define TEXT_ARCHIVE_SUFFIX ".txt"
#define TEXT_ARCHIVE_SUFFIX_BYTES 4u

static long long text_archive_bytes(const EngineFileRange *range)
{
    unsigned long long bytes = 0ULL;
    const int read = platform_file_read_at(range->path, range->offset, range->out, range->bytes, &bytes);
    // Explicit cast of a size of a file, which a long long holds
    return read ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static long long text_archive_size(const char *path)
{
    unsigned long long bytes = 0ULL;
    // Explicit cast of a size of a file, which a long long holds
    return platform_file_size(path, &bytes) ? (long long)bytes : ENGINE_BYTES_ERROR;
}

static const EngineIngestTools s_text_archive_tools = {
    .decode = {[ENGINE_CODEC_DEFLATE] = inflate_raw_decode}, .read = text_archive_bytes, .size = text_archive_size};

// The name of an entry with its folder and its suffix off, into `name`. 1 for a text, 0 for another member, or -1 where
// the name does not fit
static int text_archive_name(const ZipEntry *entry, char *name)
{
    if ((entry->name_length < TEXT_ARCHIVE_SUFFIX_BYTES) ||
        (EMBED_CALL(memor.cmp, MemoriaCfg, .src = &entry->name[entry->name_length - TEXT_ARCHIVE_SUFFIX_BYTES],
                    .other = TEXT_ARCHIVE_SUFFIX, .bytes = TEXT_ARCHIVE_SUFFIX_BYTES) != 0))
    {
        return 0;
    }
    const embed_word end = (embed_word)entry->name_length - TEXT_ARCHIVE_SUFFIX_BYTES;
    embed_word start = end;
    while ((start > 0u) && (entry->name[start - 1u] != '/'))
    {
        start -= 1u;
    }
    if ((end - start) >= TEXT_CORPUS_NAME)
    {
        return -1;
    }
    EMBED_CALL(memor.set, MemoriaCfg, .dst = name, .bytes = TEXT_CORPUS_NAME, .val = 0u);
    EMBED_CALL(memor.cpy, MemoriaCfg, .dst = name, .src = &entry->name[start], .bytes = end - start);
    return 1;
}

// The texts of the directory, counted, and kept where there are `members`. 1, or 0 where an entry does not read
static int text_archive_walked(TextArchive *archive, TextArchiveMember *members)
{
    EngineError error = {0};
    unsigned long long at = 0ULL;
    archive->member_count = 0u;
    for (unsigned long long entry = 0ULL; entry < archive->zip.entries; entry += 1ULL)
    {
        TextArchiveMember member;
        if (!zip_entry_next(&archive->zip, &at, &member.entry, &error))
        {
            return 0;
        }
        const int text = text_archive_name(&member.entry, member.name);
        if (text < 0)
        {
            return 0;
        }
        if ((text == 1) && (members != EMBED_NULL))
        {
            members[archive->member_count] = member;
        }
        archive->member_count += (text == 1) ? 1u : 0u;
    }
    return 1;
}

void text_archive_closed(TextArchive *archive)
{
    platform_cell_released(archive->members, archive->place);
    archive->members = EMBED_NULL;
    archive->member_count = 0u;
    zip_archive_release(&archive->zip);
}

int text_archive_opened(const char *path, unsigned int place, TextArchive *archive)
{
    EngineError error = {0};
    EMBED_CALL(memor.set, MemoriaCfg, .dst = archive, .bytes = EMBED_SIZEOF(*archive), .val = 0u);
    archive->place = place;
    VerbaLinea line = mmgr_line_over(archive->path, TEXT_CORPUS_PATH);
    mmgr_line_put(&line, path);
    const int formed = mmgr_line_ok(&line);
    (void)mmgr_line_finish(&line);
    if (!formed || !zip_archive_open(&s_text_archive_tools, archive->path, &archive->zip, &error))
    {
        return 0;
    }
    int ok = text_archive_walked(archive, EMBED_NULL);
    if (ok)
    {
        // The members last as long as the archive, past this call: the persistent tier. One more keeps a cell of no
        // members from no bytes
        archive->members = (TextArchiveMember *)platform_cell_cleared(
            (unsigned long long)archive->member_count + 1ULL, EMBED_SIZEOF(TextArchiveMember), place,
            PLATFORM_TIER_PERSISTENT);
        ok = (archive->members != EMBED_NULL) && text_archive_walked(archive, archive->members);
    }
    if (!ok)
    {
        text_archive_closed(archive);
    }
    return ok;
}

unsigned int text_archive_read(const TextArchive *archive, unsigned int member, unsigned int *symbols,
                               unsigned int cap)
{
    EngineError error = {0};
    const ZipEntry *const entry = &archive->members[member].entry;
    // one byte more keeps a cell of an empty member from no bytes
    unsigned char *const bytes = (unsigned char *)platform_cell_taken(entry->uncompressed + 1ULL, archive->place,
                                                                      PLATFORM_TIER_TEMPORARY);
    unsigned int count = TEXT_ARCHIVE_UNREAD;
    if ((bytes != EMBED_NULL) && (zip_member_read(&s_text_archive_tools, archive->path, &archive->zip, entry, bytes,
                                                  entry->uncompressed, &error) != ZIP_ERROR))
    {
        count = text_corpus_symbols(bytes, entry->uncompressed, symbols, cap);
    }
    platform_cell_released(bytes, archive->place);
    return count;
}
