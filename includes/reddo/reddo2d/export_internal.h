// orior - Copyright (C) 2026 Douglas Quigg (dstroy0) <dquigg123@gmail.com>
// SPDX-License-Identifier: AGPL-3.0-or-later WITH AdditionRef-Game-exception OR LicenseRef-Commercial OR LicenseRef-Educational
// export_internal.h: what the sources of the export share: the images of the attachments, and the write of a file
// (export.c, export_pack.c, export_atlas.c)
#ifndef REDDO2D_EXPORT_INTERNAL_H
#define REDDO2D_EXPORT_INTERNAL_H
#include "atlas_pack.h"
#include "export.h"
#include "folder_images.h"

// An image of the export. It holds its name with a `/` for each dot, its attachment, and 1 where the attachment shows
// it in its setup pose. Then come its kind of the bake, and its place among the groups or the parts of the art. Last
// come the left and the top of its pixels in the art or in the units of its inline shapes, and its size.
//
// `covered` is 1 where an attachment shows the covered pixels of the image, as a region does. `meshed` is 1 where a
// mesh shows it. Then `uvs` is the box of the UVs of its meshes: the left, the top, the right and the foot
typedef struct
{
    char name[REDDO2D_CHAIN_BYTES];
    unsigned int attachment;
    unsigned int setup;
    unsigned int kind;
    unsigned int source;
    int left;
    int top;
    unsigned int width;
    unsigned int height;
    unsigned int covered;
    unsigned int meshed;
    float uvs[4];
} ExportImage;

// the images of an export in one cell, in the order of their names, each name once
typedef struct
{
    ExportImage *images;
    unsigned int count;
} ExportImages;

// 1 where a region of `skeleton` leaves out its width or its height, and thus needs its image
int export_sizes_open(const Reddo2dSkeleton *skeleton);
// The images of the attachments of the sheet of `args` found in its art into `found`, each with its size. The regions
// of the skeleton then take the sizes that they leave out. With Pack, a region of inline shapes is an image too. The
// pose bake of the sheet then opens for its paint, and the caller ends it. The answer is REDDO2D_READ, REDDO2D_NO_CELL,
// the refusal of a paint, or REDDO2D_NAME_UNKNOWN for an image that the art does not have. The line goes into
// `line_out`
unsigned int export_images_found(const Reddo2dExportCfg *args, ExportImages *found);
// The image `image` drawn into `raster`, which is clear, with its left and its top at the top left. A group of the art
// and inline shapes paint at `scale`, and a PNG goes at its own size. The answer is REDDO2D_READ, or the refusal of the
// paint
unsigned int export_image_drawn(const Reddo2dExportCfg *args, const ExportImage *image, float scale, Raster *raster);
// The images `found` packed on pages by the packer of `args`, and each page and each atlas written into the folder of
// `args` (export_atlas.c). The answer is REDDO2D_READ, a refusal of the pack, or the refusal of a write
unsigned int export_packed(const Reddo2dExportCfg *args, const ExportImages *found);

// A note on `notes` for each mesh of `skeleton` that has an internal vertex outside of its hull (export_note.c)
void export_meshes_noted(const Reddo2dSkeleton *skeleton, PlatformText *notes);
// The `size` bytes at `bytes` written as the file `name` and then `end` in the folder of `args`. The answer is
// REDDO2D_READ, REDDO2D_TEXT_LONG for a path past REDDO2D_ART_PATH, or REDDO2D_UNWRITTEN
unsigned int export_file_written(const Reddo2dExportCfg *args, const char *name, const char *end, const void *bytes,
                                 unsigned long long size);

#endif
