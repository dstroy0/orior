// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// image_file.h: an image file at its path, a PNG or a JPEG. The end of its name gives which one it is. The packer of
// folders and the unpacker of an atlas read their images through this (image_file.c)
#ifndef REDDO2D_IMAGE_FILE_H
#define REDDO2D_IMAGE_FILE_H
#include "../../graphics/raster/raster.h"
#include "embed_dispatch_layout.h"
#include "locus_carcerum/locus_carcerum.h"
#include "reddo2d.h"

typedef struct Reddo2dImageFileCfg Reddo2dImageFileCfg;

// the bytes of the end of the name of an image file, such as `.png` or `.jpeg`, 0 for a name that is of no image file
unsigned int reddo2d_image_file_end(const Reddo2dImageFileCfg *args);
// The size of the image at `path` in pixels, into `width_out` and `height_out`. The answer is REDDO2D_READ, or:
// - REDDO2D_NAME_UNKNOWN for a file that does not open.
// - REDDO2D_UNREAD for a file that is no PNG and no JPEG.
// - REDDO2D_RANGE for a side of 0 or past REDDO2D_PNG_SIDE, and REDDO2D_NO_CELL
unsigned int reddo2d_image_file_sized(const Reddo2dImageFileCfg *args);
// The image at `path` read over the whole of `raster`, which has the size of the image. The colors are straight, or
// carry their alpha where `premultiplied` is 1. The cell of the file comes from `owner` on the temporary tier, and goes
// back before the call returns. The answer is REDDO2D_READ, or one of the refusals of the size. It is REDDO2D_RANGE for
// an image of another size
unsigned int reddo2d_image_file_read(const Reddo2dImageFileCfg *args);

struct Reddo2dImageFileCfg
{
    const char *path;
    unsigned int *width_out;
    unsigned int *height_out;
    Raster *raster;
    unsigned int premultiplied;
    const CellOwner *owner;
};

typedef struct
{
    unsigned int (*end)(const Reddo2dImageFileCfg *args);
    unsigned int (*sized)(const Reddo2dImageFileCfg *args);
    unsigned int (*read)(const Reddo2dImageFileCfg *args);
} Reddo2dImageFileNs;
EMBED_TABLE_LAYOUT(Reddo2dImageFileNs, end, sized, read);
EMBED_TABLE_STORAGE Reddo2dImageFileNs reddo2d_image_file EMBED_UNUSED = {
    .end = reddo2d_image_file_end,
    .sized = reddo2d_image_file_sized,
    .read = reddo2d_image_file_read,
};

#endif
