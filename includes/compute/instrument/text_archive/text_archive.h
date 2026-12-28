// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-Commercial OR LicenseRef-Educational
// text_archive.h: the texts of a zip archive, each read as symbols on a line, as text_corpus.h reads a file
#ifndef TEXT_ARCHIVE_H
#define TEXT_ARCHIVE_H
#include "../text_corpus/text_corpus.h"
#include "codecs/zip/zip.h"

EMBED_BEGIN_DECLS

// a text of the archive: its name with no folder before it and no suffix, and its entry
typedef struct
{
    char name[TEXT_CORPUS_NAME];
    ZipEntry entry;
} TextArchiveMember;

// The members whose names end in ".txt", in the order of the archive. The cells are of the owner at `place`, which
// text_archive_closed gives back
typedef struct
{
    char path[TEXT_CORPUS_PATH];
    ZipArchive zip;
    TextArchiveMember *members;
    unsigned int member_count;
    unsigned int place;
} TextArchive;

// The archive at `path`. 1, or 0 where it does not read as a zip, a name does not fit, or the pool cannot meet a cell.
// At 0 the archive holds no cell
int text_archive_opened(const char *path, unsigned int place, TextArchive *archive);
void text_archive_closed(TextArchive *archive);

// The first `cap` symbols of a member into `symbols`, which has room for them. The count of them, or
// TEXT_ARCHIVE_UNREAD where the member does not read or the pool cannot meet its bytes
#define TEXT_ARCHIVE_UNREAD 0xFFFFFFFFu
unsigned int text_archive_read(const TextArchive *archive, unsigned int member, unsigned int *symbols,
                               unsigned int cap);

EMBED_END_DECLS
#endif
