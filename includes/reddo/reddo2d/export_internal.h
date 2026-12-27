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
// mesh shows it. Then `uvs` is the box of the UVs of its meshes: the left, the top, the right and the foot.
//
// `plain` is 1 where an attachment of the skin `default` shows it, and `skins` has a bit for each other skin that does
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
    unsigned int plain;
    unsigned long long skins;
} ExportImage;

// the images of an export in one cell, in the order of their names, each name once
typedef struct
{
    ExportImage *images;
    unsigned int count;
} ExportImages;

// The triangles that meshes show of the images of a pack. The records grow on the text, and then the table has them in
// the order of the images
typedef struct
{
    PlatformText text;
    Reddo2dTextureTriangle *table;
    unsigned int count;
} ExportTriangles;

// 1 where the name `one` of the image of an attachment is that of the image `other` of a pack
typedef int (*ExportMeet)(const char *one, const Reddo2dAtlasImage *other);

// The bytes of the name `one` of the image of an attachment that the name of the image `other` can have. With an index,
// they are the bytes before the `_` of that index, and 0 where `one` has some other index
embed_word export_name_length(const char *one, const Reddo2dAtlasImage *other);
// The boxes and the triangles of the meshes of each skeleton of `args` put on the `count` images at `images`. An image
// is that of a mesh where the two paths have the same end. The answer is REDDO2D_READ, or a refusal with the path of
// the skeleton in `refused_out` of `args` (export_folder.c)
unsigned int export_projects_boxed(const Reddo2dExportCfg *args, Reddo2dAtlasImage *images, unsigned int count,
                                   ExportTriangles *triangles);

// 1 where a group of the `count` groups at `groups` packs by Polygons
int export_groups_masked(const Reddo2dAtlasGroup *groups, unsigned int count);
// the triangles begun with none, and their cells given back
void export_triangles_begun(const Reddo2dExportCfg *args, ExportTriangles *triangles);
void export_triangles_ended(const Reddo2dExportCfg *args, ExportTriangles *triangles);
// The triangles of each mesh of the sheet of `args` added for the `count` images at `images` whose names meet. The
// answer is REDDO2D_READ, REDDO2D_TEXT_LONG or REDDO2D_TOO_LARGE
unsigned int export_triangles_put(const Reddo2dExportCfg *args, const Reddo2dAtlasImage *images, unsigned int count,
                                  ExportMeet meets, ExportTriangles *triangles);
// the table of the triangles made. The answer is REDDO2D_READ or REDDO2D_NO_CELL
unsigned int export_triangles_sorted(const Reddo2dExportCfg *args, ExportTriangles *triangles);

// The count of the images that `attachment` shows, and the name of its image `index` into `image`, 0 where it does not
// fit (export_pack.c)
unsigned int export_images_of(const Reddo2dExportCfg *args, const Reddo2dAttachment *attachment);
int export_image_named(const Reddo2dAttachment *attachment, unsigned int index, ExportImage *image);
// The mesh with the UVs of `attachment`. A linked mesh gives its parent, and a region or a mesh with no UVs gives
// EMBED_NULL
const Reddo2dAttachment *export_mesh_of(const Reddo2dSkeleton *skeleton, const Reddo2dAttachment *attachment);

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
