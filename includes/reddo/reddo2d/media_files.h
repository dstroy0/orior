// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// media_files.h: the files of the Images node and of the Audio node of Spine's tree. The skeleton names a folder for
// each, and the node lists the files of that folder and of its folders.
//
// The name of a file is its path in the folder, with `/` between its links. The names stand in the order of their
// bytes. A file whose name passes REDDO2D_CHAIN_BYTES stays out, as no skeleton can name it. Where `images` names an
// SVG file, its groups are the files of the node (media_files.c)
#ifndef REDDO2D_MEDIA_FILES_H
#define REDDO2D_MEDIA_FILES_H
#include "skeleton.h"

typedef struct Reddo2dMediaFilesCfg Reddo2dMediaFilesCfg;

// The kinds of media: PNG files, and the WAV, MP3 and OGG files
#define REDDO2D_MEDIA_IMAGES 0u
#define REDDO2D_MEDIA_AUDIO 1u
#define REDDO2D_MEDIA_KINDS 2u
// the files that a node lists with Limit scanning on, and the most of any list
#define REDDO2D_MEDIA_LIMIT 2000u
#define REDDO2D_MEDIA_MOST 16384u
// the words of the bits of the events
#define REDDO2D_MEDIA_EVENT_WORDS (REDDO2D_EVENTS / 64u)
_Static_assert((REDDO2D_EVENTS % 64u) == 0u, "media_files.h: the events fill each word of their bits");

// The files of a node: their names in one cell, and their count. `more` is 1 where the folder has files past the count
typedef struct
{
    char (*names)[REDDO2D_CHAIN_BYTES];
    unsigned int count;
    unsigned int more;
} Reddo2dMediaFiles;

// The files of the kind `kind` in the folder that `path` names, from the folder `folder`, into `files`. The list stops
// at `most` files, REDDO2D_MEDIA_MOST at most. An empty `path` gives no file. The cell comes from `owner` on the
// persistent tier, as the files show from one read of a folder to the next. The answer is REDDO2D_READ, a refusal of
// the read of an SVG file, or one of these refusals, which leave no file:
// - REDDO2D_TEXT_LONG for a path past the bound of a path.
// - REDDO2D_NAME_UNKNOWN for a folder that does not list.
// - REDDO2D_NO_CELL
unsigned int reddo2d_media_files_read(const Reddo2dMediaFilesCfg *args);
// the cell of `files` given back to `owner`
void reddo2d_media_files_ended(const Reddo2dMediaFilesCfg *args);
// The place of the file that the `length` bytes at `name` name among `files_read`, REDDO2D_NONE where none. The files
// of the kind `kind` have the ends of that kind, which the name can leave out. The first end wins, and then the name
// as it is
unsigned int reddo2d_media_files_found(const Reddo2dMediaFilesCfg *args);
// A bit for each file of `files_read` that an event of `skeleton_read` plays, into the words at `used_out`. The words
// hold a bit for each file. Where `missing_out` is not EMBED_NULL, it takes a bit for each event whose sound is no file
// of `files_read`, in REDDO2D_MEDIA_EVENT_WORDS words
void reddo2d_media_files_sounded(const Reddo2dMediaFilesCfg *args);

struct Reddo2dMediaFilesCfg
{
    unsigned int kind;
    const char *folder;
    const char *path;
    unsigned int most;
    Reddo2dMediaFiles *files;
    const Reddo2dMediaFiles *files_read;
    const Reddo2dSkeleton *skeleton_read;
    const char *name;
    unsigned int length;
    unsigned long long *used_out;
    unsigned long long *missing_out;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dMediaFilesCfg *args);
    void (*ended)(const Reddo2dMediaFilesCfg *args);
    unsigned int (*found)(const Reddo2dMediaFilesCfg *args);
    void (*sounded)(const Reddo2dMediaFilesCfg *args);
} Reddo2dMediaFilesNs;
EMBED_TABLE_LAYOUT(Reddo2dMediaFilesNs, read, ended, found, sounded);
EMBED_TABLE_STORAGE Reddo2dMediaFilesNs reddo2d_media_files EMBED_UNUSED = {
    .read = reddo2d_media_files_read,
    .ended = reddo2d_media_files_ended,
    .found = reddo2d_media_files_found,
    .sounded = reddo2d_media_files_sounded,
};

#endif
