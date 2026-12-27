// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// art.h: the art of a skeleton, read from the disk once. The `images` of a skeleton names an SVG file or a folder of
// PNG files, from the folder of the skeleton. An SVG file reads into one cell at its size, and then through svg_file.h.
// A folder lists its PNG files and the PNG files of its folders, counted first. Each names a part (png_art.h), and each
// reads into a raster, and then the parts sort once.
//
// The preview, the Build job and each program read art through this (art.c)
#ifndef REDDO2D_ART_H
#define REDDO2D_ART_H
#include "png_art.h"
#include "skeleton.h"
#include "svg_file.h"

typedef struct Reddo2dArtCfg Reddo2dArtCfg;

// the kinds of art: none, an SVG file, and a folder of PNG files
#define REDDO2D_ART_NONE 0u
#define REDDO2D_ART_SVG 1u
#define REDDO2D_ART_PNG 2u

// the bytes of a path of the art at most, its end among them
#define REDDO2D_ART_PATH 1024u

// Art as the read gives it. It holds its kind. An SVG holds its text in a cell and its file. A folder holds its parts
// sorted, and the raster of each file at the place of the file, with their counts. Last come the cells
typedef struct
{
    unsigned int kind;
    char *text;
    Reddo2dSvgFile svg;
    Reddo2dPngPart *parts;
    unsigned int parts_count;
    Raster *rasters;
    const Raster **raster_list;
    void *cell;
} Reddo2dArt;

// The art that `images` names, from the folder `folder`, into `art`. An empty `images` reads no art. The cells come
// from `owner` on the temporary tier, or on the persistent tier where `persistent` is 1. The answer is REDDO2D_READ,
// or one of these refusals:
// - REDDO2D_TEXT_LONG for a path past REDDO2D_ART_PATH.
// - REDDO2D_NAME_UNKNOWN for a file that does not read, or a folder that does not list.
// - REDDO2D_BUDGET for a PNG file with more bytes than the most pixels of a PNG take.
// - the refusal of the read of the SVG at the line in `line_out`, or of the name or the read of a PNG.
// - REDDO2D_NO_CELL where the pool has no cell.
// A refusal gives back each cell that the read took
unsigned int reddo2d_art_read(const Reddo2dArtCfg *args);
// the cells of `art` given back to `owner`
void reddo2d_art_ended(const Reddo2dArtCfg *args);

// The stamp of art: the newest time of change of its files in microseconds, and the count of its files. A change of
// a file, a new file and a file that goes each change the stamp
typedef struct
{
    unsigned long long newest;
    unsigned int count;
} Reddo2dArtStamp;

// The stamp of the art that `images` names, from the folder `folder`, into `stamp_out`. It reads no file and takes no
// cell. An empty `images` has the stamp 0. The answer is REDDO2D_READ, REDDO2D_TEXT_LONG for a path past
// REDDO2D_ART_PATH, or REDDO2D_NAME_UNKNOWN for a file or a folder that the disk does not give
unsigned int reddo2d_art_stamp(const Reddo2dArtCfg *args);

// The images of a sequence that the art of `images` holds, from the folder `folder`, into `sequence_out`. The name of
// each is `name` and a number. The least number of them is the first, and the sequence goes on while the art holds
// the next number. Its setup frame is the first image.
//
// The read decodes no PNG file. An SVG file reads whole, through cells from `owner`. The answer is REDDO2D_READ,
// REDDO2D_NAME_UNKNOWN where the art has no such image, or a refusal of the read of the art
unsigned int reddo2d_art_sequence(const Reddo2dArtCfg *args);

// The attachments of `skeleton_read` whose image the art of its `images` does not have, from the folder `folder`, a bit
// for each of them in `missing_out`. An attachment with a sequence looks for the image of its setup frame. The read
// decodes no PNG file. The answer is REDDO2D_READ, or a refusal of the read of the art, which then has no image
unsigned int reddo2d_art_missing(const Reddo2dArtCfg *args);

// A bit for each of the `count` files at `names_read` that an attachment of `skeleton_read` draws, into the words at
// `used_out`. The files are those of its `images`, as media_files.h names them. A sequence draws each of its images.
// Where `missing_out` is not EMBED_NULL, it takes a bit for each attachment whose image is not among those files. The
// answer is REDDO2D_READ, or REDDO2D_NO_CELL where the pool of `owner` has no cell
unsigned int reddo2d_art_used(const Reddo2dArtCfg *args);

// 1 where the path `images` begins at the root of a drive or of the file system. Such a path takes no folder before it
int reddo2d_art_rooted(const Reddo2dArtCfg *args);

// the words of the bits of the attachments
#define REDDO2D_ART_WORDS (REDDO2D_ATTACHMENTS / 64u)
_Static_assert((REDDO2D_ATTACHMENTS % 64u) == 0u, "art.h: the attachments fill each word of their bits");

struct Reddo2dArtCfg
{
    const char *folder;
    const char *images;
    Reddo2dArt *art;
    const CellOwner *owner;
    unsigned int *line_out;
    Reddo2dArtStamp *stamp_out;
    unsigned int persistent;
    const char *name;
    Reddo2dSequence *sequence_out;
    const Reddo2dSkeleton *skeleton_read;
    unsigned long long *missing_out;
    const char (*names_read)[REDDO2D_CHAIN_BYTES];
    unsigned int count;
    unsigned long long *used_out;
};

typedef struct
{
    unsigned int (*read)(const Reddo2dArtCfg *args);
    void (*ended)(const Reddo2dArtCfg *args);
    unsigned int (*stamp)(const Reddo2dArtCfg *args);
    unsigned int (*sequence)(const Reddo2dArtCfg *args);
    unsigned int (*missing)(const Reddo2dArtCfg *args);
    unsigned int (*used)(const Reddo2dArtCfg *args);
    int (*rooted)(const Reddo2dArtCfg *args);
} Reddo2dArtNs;
EMBED_TABLE_LAYOUT(Reddo2dArtNs, read, ended, stamp, sequence, missing, used, rooted);
EMBED_TABLE_STORAGE Reddo2dArtNs reddo2d_art EMBED_UNUSED = {
    .read = reddo2d_art_read,
    .ended = reddo2d_art_ended,
    .stamp = reddo2d_art_stamp,
    .sequence = reddo2d_art_sequence,
    .missing = reddo2d_art_missing,
    .used = reddo2d_art_used,
    .rooted = reddo2d_art_rooted,
};

#endif
